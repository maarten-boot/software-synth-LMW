// SPDX-License-Identifier: AGPL-3.0-or-later
// Spec S5.45 (Phase 87): the PLAYER records. Audio thread: requests (Rec / Stop), the take clock, each event played
// (keys, MIDI in, SEQ) timed and sent to the message thread, the click. Message thread: the take built from the
// events (Overdub on top of the song), the take as the PLAYER's song (not saved: in the state and a recovery file),
// Save take, Quantise, recovery after a crash.
#include "PluginProcessor.h"
#include "ui/Recovery.h"
#if JUCE_WINDOWS
#include <windows.h>
#else
#include <cerrno>
#include <csignal>
#include <unistd.h>
#endif

namespace
{
long ownPid()
{
#if JUCE_WINDOWS
    return static_cast<long>(GetCurrentProcessId());
#else
    return static_cast<long>(::getpid());
#endif
}

bool pidAlive(long pid)
{
    if (pid == ownPid())
    {
        return true;  // another instance in this program (a DAW): not ours to take
    }
#if JUCE_WINDOWS
    HANDLE h = OpenProcess(SYNCHRONIZE, FALSE, static_cast<DWORD>(pid));
    if (h == nullptr)
    {
        return false;
    }
    const bool running = WaitForSingleObject(h, 0) == WAIT_TIMEOUT;
    CloseHandle(h);
    return running;
#else
    return ::kill(static_cast<pid_t>(pid), 0) == 0 || errno == EPERM;
#endif
}

std::atomic<int> instanceCounter{0};

std::string toStd(const juce::MemoryBlock& m)
{
    return std::string(static_cast<const char*>(m.getData()), m.getSize());
}
}  // namespace

// ---- audio thread ----

void LMWSynthProcessor::recorderBegin(int n) noexcept
{
    using S = lmw::dsp::TakeClock::State;
    const double bpm = hostClockNow ? hostBpmNow : static_cast<double>(raw.playerBpm->load());
    const int req = recRequest.exchange(0, std::memory_order_relaxed);
    if (req == 1 && takeClock.state() == S::Off)
    {
        recAll = raw.playerRecord->load() >= 0.5f;
        recOverdub = raw.playerOverdub->load() >= 0.5f && songForAudio.load(std::memory_order_acquire) != nullptr;
        const bool countIn = raw.playerCountIn->load() >= 0.5f && !hostClockNow;  // in a DAW the host counts in
        if (recOverdub)
        {
            playerSeekTo.store(0.0, std::memory_order_relaxed);
            if (!countIn)
            {
                playerWanted.store(true, std::memory_order_relaxed);
            }
        }
        else
        {
            playerWanted.store(false, std::memory_order_relaxed);  // Replace: the PLAYER stops
        }
        takeClock.arm(countIn, bpm, recOverdub && !countIn, 0.0);
        click.reset();
        RecMsg m;
        m.kind = RecMsg::Start;
        m.overdub = recOverdub;
        recToGui.push(m);
    }
    else if (req == 2 && takeClock.state() != S::Off)
    {
        RecMsg m;
        m.kind = RecMsg::Stop;
        m.end = takeClock.state() == S::Recording ? takeClock.time() : 0.0;
        recToGui.push(m);
        takeClock.stop();
        if (recOverdub)
        {
            playerWanted.store(false, std::memory_order_relaxed);
        }
    }
    const auto before = takeClock.state();
    takeClock.beginBlock(n);
    if (before == S::CountIn && takeClock.state() == S::Recording && recOverdub)
    {
        playerWanted.store(true, std::memory_order_relaxed);
    }
}

void LMWSynthProcessor::recorderSync() noexcept
{  // Overdub: the take's time is the player's
    if (recOverdub && takeClock.state() == lmw::dsp::TakeClock::State::Recording && player.playing())
    {
        takeClock.sync(playerBlockStart);
    }
}

void LMWSynthProcessor::recordEvent(int offset, lmw::dsp::MidiNote e) noexcept
{
    using S = lmw::dsp::TakeClock::State;
    const auto st = takeClock.state();
    if (st == S::Off || st == S::CountIn)
    {
        return;
    }
    // Record Normal: notes and the sustain pedal; All: also bend, the mod wheel and every controller.
    if (!recAll && e.kind != lmw::dsp::MidiNote::Note && !(e.kind == lmw::dsp::MidiNote::Control && e.note == 64))
    {
        return;
    }
    double t = 0.0;
    if (!takeClock.eventTime(offset, t))
    {
        return;
    }
    e.time = t;
    RecMsg m;
    m.ev = e;
    recToGui.push(m);
}

void LMWSynthProcessor::recorderEnd(float* left, float* right, int n) noexcept
{
    using S = lmw::dsp::TakeClock::State;
    const auto st = takeClock.state();
    const bool runs = !hostClockNow || hostPlayingNow;
    if (st != S::Off)
    {
        const double bpm = hostClockNow ? hostBpmNow : static_cast<double>(raw.playerBpm->load());
        if (raw.playerClick->load() >= 0.5f && (st == S::CountIn || (st == S::Recording && runs)))
        {
            click.render(left, right, n, takeClock.time(), bpm);
        }
        takeClock.endBlock(n, runs);
    }
    recShown.store(static_cast<int>(takeClock.state()), std::memory_order_relaxed);
    recTimeShown.store(takeClock.state() == S::Recording ? takeClock.time() : 0.0, std::memory_order_relaxed);
}

// ---- message thread ----

void LMWSynthProcessor::drainRecording()
{
    RecMsg m;
    while (recToGui.pop(m))
    {
        switch (m.kind)
        {
            case RecMsg::Start:
                recBuffer.clear();
                recBase = m.overdub && song != nullptr;
                overdubBase = recBase ? *song : lmw::dsp::MidiSong{};
                recDirty = false;
                break;
            case RecMsg::Event:
                recBuffer.push_back(m.ev);
                recDirty = true;
                break;
            case RecMsg::Stop:
            {
                recDirty = false;
                if (recBuffer.empty())
                {  // nothing played: no take (the one before stays)
                    if (unsavedTake)
                    {
                        writeRecovery(takeBytes());
                    }
                    else
                    {
                        removeRecovery();
                    }
                    break;
                }
                auto take = recBase ? lmw::dsp::mergeTake(overdubBase, recBuffer, m.end)
                                    : lmw::dsp::songFromEvents(recBuffer, m.end);
                recBuffer.clear();
                const ScopedStep step(*this, "Record");
                setTake(std::move(take));
                break;
            }
        }
    }
    // While recording: the take so far into the recovery file, every 2 s.
    const double now = juce::Time::getMillisecondCounterHiRes() / 1000.0;
    if (recDirty && now - recLastWrite >= 2.0)
    {
        recLastWrite = now;
        recDirty = false;
        const double end = recordTime();
        const auto partial =
            recBase ? lmw::dsp::mergeTake(overdubBase, recBuffer, end) : lmw::dsp::songFromEvents(recBuffer, end);
        writeRecovery(lmw::dsp::writeMidiFile(partial, static_cast<double>(raw.playerBpm->load())));
    }
}

void LMWSynthProcessor::setTake(lmw::dsp::MidiSong take)
{
    playerWanted.store(false, std::memory_order_relaxed);
    retiredSong = std::move(song);
    song = std::make_unique<lmw::dsp::MidiSong>(std::move(take));
    songForAudio.store(song.get(), std::memory_order_release);
    playerGeneration.fetch_add(1, std::memory_order_acq_rel);
    unsavedTake = true;
    const auto bytes = lmw::dsp::writeMidiFile(*song, static_cast<double>(raw.playerBpm->load()));
    apvts.state.removeProperty(playerProp, nullptr);
    juce::MemoryBlock block(bytes.data(), bytes.size());
    apvts.state.setProperty(takeProp, block.toBase64Encoding(), nullptr);
    ++playerSerial;
    writeRecovery(bytes);
}

std::string LMWSynthProcessor::takeBytes() const
{
    if (!unsavedTake || !song)
    {
        return {};
    }
    return lmw::dsp::writeMidiFile(*song, static_cast<double>(raw.playerBpm->load()));
}

bool LMWSynthProcessor::setTakeBytes(const std::string& bytes)
{
    auto read = lmw::dsp::readMidiFile(bytes);
    if (!read)
    {
        return false;
    }
    setTake(std::move(*read));
    return true;
}

bool LMWSynthProcessor::saveTake(const juce::File& f, juce::String& error)
{
    if (!song)
    {
        error = "There is no take to save.";
        return false;
    }
    const auto bytes = lmw::dsp::writeMidiFile(*song, static_cast<double>(raw.playerBpm->load()));
    f.getParentDirectory().createDirectory();
    if (!f.replaceWithData(bytes.data(), bytes.size()))
    {
        error = "Cannot write " + f.getFullPathName();
        return false;
    }
    return loadPlayerFile(f, error);  // now the PLAYER's file (player_file); the take is saved
}

bool LMWSynthProcessor::quantiseTake(int division)
{
    if (!song || (division != 8 && division != 16 && division != 32))
    {
        return false;
    }
    const double bpm = static_cast<double>(raw.playerBpm->load());
    const ScopedStep step(*this, "Quantise");
    setTake(lmw::dsp::quantise(*song, bpm, division));
    return true;
}

juce::File LMWSynthProcessor::recoveryFolder()
{
    const auto base = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory);
#if JUCE_MAC
    return base.getChildFile("Application Support/LMW-Synth/recovery");
#else
    return base.getChildFile("LMW-Synth/recovery");  // beside config.ini
#endif
}

std::vector<juce::File> LMWSynthProcessor::recoveryOrphans()
{
    std::vector<juce::File> out;
    for (const auto& f : lmw::recovery::orphans(recoveryFolder().getFullPathName().toStdString(), pidAlive))
    {
        out.emplace_back(juce::String(f.file.string()));
    }
    return out;
}

bool LMWSynthProcessor::recoverTake(const juce::File& f, juce::String& error)
{
    juce::MemoryBlock data;
    if (!f.loadFileAsData(data) || !lmw::dsp::readMidiFile(toStd(data)))
    {
        error = "The take " + f.getFileName() + " cannot be read.";
        return false;
    }
    const ScopedStep step(*this, "Recover take");
    setTakeBytes(toStd(data));  // written again as this program's recovery file
    lmw::recovery::remove(f.getFullPathName().toStdString());
    return true;
}

void LMWSynthProcessor::writeRecovery(const std::string& bytes)
{
    if (recoveryFile == juce::File())
    {
        recoveryFile = recoveryFolder().getChildFile(lmw::recovery::fileName(ownPid(), instanceCounter.fetch_add(1)));
    }
    lmw::recovery::writeWhole(recoveryFile.getFullPathName().toStdString(), bytes);
}

void LMWSynthProcessor::removeRecovery()
{
    if (recoveryFile != juce::File())
    {
        lmw::recovery::remove(recoveryFile.getFullPathName().toStdString());
    }
}
