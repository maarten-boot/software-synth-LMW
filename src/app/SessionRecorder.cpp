// SPDX-License-Identifier: AGPL-3.0-or-later
// Spec S7.19 (Phase 92): the session recorder — see SessionRecorder.h.
#include "SessionRecorder.h"
#include "PluginEditor.h"
#include "LMWVersion.h"
#include <cstdio>
#include <fstream>

namespace ss = lmw::ui::session;
using K = ss::Event::Kind;

namespace
{
constexpr double idleMs = 2.0 * 60000.0;  // I a: idle for 2 minutes before compressing
constexpr double lookaheadMs = 40.0;      // replayed notes go to the audio thread this early
constexpr std::size_t dumpAtKeys = 40;    // M a: a change this large (a load) is written as a dump

// A file changed in the last 5 minutes may be another standalone's open file (it writes a clock line each minute):
// left alone by compression and cleanup (crosscheck 2026-12-16).
bool inUseElsewhere(const juce::File& f)
{
    return juce::Time::getCurrentTime() - f.getLastModificationTime() < juce::RelativeTime::minutes(5.0);
}

// I a: on Linux the 1-minute load below half the cores; elsewhere the synth's own idleness only.
bool machineAtRest()
{
#if JUCE_LINUX
    std::ifstream f("/proc/loadavg");
    double load = 0.0;
    if (!(f >> load))
    {
        return true;
    }
    return load < 0.5 * std::max(1, juce::SystemStats::getNumCpus());
#else
    return true;
#endif
}

// The view lines a session keeps (E a): the tab, the panel pop-up, the scroll position.
std::map<std::string, std::string> viewLines(const std::string& text)
{
    std::map<std::string, std::string> v;
    std::size_t at = 0;
    while (at < text.size())
    {
        auto nl = text.find('\n', at);
        if (nl == std::string::npos)
        {
            nl = text.size();
        }
        const auto line = text.substr(at, nl - at);
        at = nl + 1;
        const auto key = line.substr(0, line.find(' '));
        if (key == "tab" || key == "edit" || key == "scroll")
        {
            v[key] = line;
        }
    }
    return v;
}

bool compressFile(const juce::File& from)
{  // gzip into <name>.gz (written whole, then renamed)
    const auto target = from.getSiblingFile(from.getFileName() + ".gz");
    const auto tmp = from.getSiblingFile(from.getFileName() + ".gz.tmp");
    {
        juce::FileInputStream in(from);
        if (!in.openedOk())
        {
            return false;
        }
        tmp.deleteFile();
        auto os = std::make_unique<juce::FileOutputStream>(tmp);
        if (!os->openedOk())
        {
            return false;
        }
        juce::GZIPCompressorOutputStream gz(os.release(), 9, true, juce::GZIPCompressorOutputStream::windowBitsGZIP);
        if (gz.writeFromInputStream(in, -1) < 0)
        {
            return false;
        }
        gz.flush();
    }
    if (!tmp.moveFileTo(target))
    {
        tmp.deleteFile();
        return false;
    }
    return from.deleteFile();
}
}  // namespace

SessionRecorder::SessionRecorder(LMWSynthProcessor& p) : proc(p), dir(defaultFolder())
{
    startTimer(10);  // D a: the sound polled at most every 10 ms
}

SessionRecorder::~SessionRecorder()
{
    stopTimer();
    if (replay)
    {
        stopReplay();
    }
    closeFile();
    if (packer.joinable())
    {
        packer.join();
    }
    proc.setSessionFlags(false, false, false);
}

juce::File SessionRecorder::defaultFolder()
{
    return juce::File::getSpecialLocation(juce::File::userDocumentsDirectory).getChildFile("LMW-Synth Sessions");
}

void SessionRecorder::configure(const lmw::ui::Settings& s)
{
    dir = s.sessionFolder.empty() ? defaultFolder() : juce::File(juce::String::fromUTF8(s.sessionFolder.c_str()));
    minutes = s.sessionMinutes;
    fileBytesMax = static_cast<std::uint64_t>(s.sessionFileMB * 1024.0 * 1024.0);
    keepBytes = static_cast<std::uint64_t>(s.sessionKeepMB * 1024.0 * 1024.0);
    keepDays = s.sessionKeepDays;
    setEnabled(s.sessionRecord, false);
}

void SessionRecorder::setEnabled(bool enable, bool save)
{
    if (enable != on)
    {
        on = enable;
        if (!on)
        {
            closeFile();  // on: the next tick opens a file (not during a replay)
        }
        ++serial;
    }
    setFlags();
    if (!save)
    {
        return;
    }
    const auto cfg = LMWSynthEditor::configFile();  // B a: kept over restarts (the editor writes it too)
    auto settings = lmw::ui::parseConfig(cfg.loadFileAsString().toStdString());
    if (settings.sessionRecord == enable)
    {
        return;
    }
    settings.sessionRecord = enable;
    cfg.getParentDirectory().createDirectory();
    cfg.replaceWithText(juce::String(lmw::ui::writeConfig(settings)));
}

void SessionRecorder::setFlags()
{
    proc.setSessionFlags(out != nullptr && !replay, replay != nullptr, on || replay != nullptr);
}

double SessionRecorder::fileMs() const
{
    return out ? wallMs() - fileStart : 0.0;
}

juce::String SessionRecorder::nowText()
{
    return juce::Time::getCurrentTime().formatted("%Y-%m-%dT%H:%M:%S");
}

// ---- recording ----

void SessionRecorder::openFile(const juce::String& after)
{
    const auto t = juce::Time::getCurrentTime();
    if (!dir.createDirectory())
    {
        return;
    }
    juce::File f;
    for (int extra = 0; extra < 60; ++extra)
    {  // a name not taken (two starts in one second)
        const auto u = t + juce::RelativeTime::seconds(extra);
        f = dir.getChildFile(juce::String(ss::fileName(u.getYear(), u.getMonth() + 1, u.getDayOfMonth(), u.getHours(),
                                                       u.getMinutes(), u.getSeconds())));
        if (!f.exists() && !f.getSiblingFile(f.getFileName() + ".gz").exists())
        {
            break;
        }
    }
    auto os = std::make_unique<juce::FileOutputStream>(f);
    if (!os->openedOk())
    {
        return;
    }
    os->setPosition(0);
    os->truncate();
    out = std::move(os);
    file = f;
    if (runFirst == juce::File())
    {
        runFirst = f;  // S7.19 AP
    }
    bytes = 0;
    fileStart = wallMs();
    lastFlush = fileStart;
    nextClock = fileStart + 60000.0;
    const auto head = ss::format(ss::Header{nowText().toStdString(), LMW_VERSION, after.toStdString()});
    out->write(head.data(), head.size());
    bytes += head.size();
    writeDump(0.0);
    viewSeen.clear();
    pollView(fileStart);
    write(
        [&]
        {
            ss::Event c;
            c.ms = 0.0;
            c.kind = K::Clock;
            c.text = nowText().toStdString();
            return c;
        }());
    out->flush();
    cleanupDue = true;
    ++serial;
    setFlags();
}

void SessionRecorder::closeFile()
{
    if (!out)
    {
        return;
    }
    out->flush();
    out.reset();
    file = juce::File();
    ++serial;
    setFlags();
}

void SessionRecorder::write(const ss::Event& e)
{
    if (!out)
    {
        return;
    }
    const auto line = ss::format(e);
    out->write(line.data(), line.size());
    bytes += line.size();
}

lmw::ui::session::State SessionRecorder::soundNow() const
{
    auto s = proc.soundState();
    s["run:seq"] = proc.seqRunning() ? "1" : "0";  // C a: SEQ / DRUMS Run (not part of the sound)
    s["run:drums"] = proc.drumsRunning() ? "1" : "0";
    return s;
}

void SessionRecorder::writeDump(double ms)
{
    const auto s = soundNow();
    ss::Event e;
    e.ms = ms;
    e.kind = K::DumpBegin;
    write(e);
    e.kind = K::State;
    for (const auto& [k, v] : s)
    {
        e.key = k;
        e.text = v;
        write(e);
    }
    e.kind = K::DumpEnd;
    e.key.clear();
    e.text.clear();
    write(e);
    changes.reset(s, ms);
    seenLoads = proc.patchFileVersion();
}

void SessionRecorder::pollSound(double now, bool force)
{
    const auto count = proc.changeCount();
    const bool seq = proc.seqRunning(), drums = proc.drumsRunning();
    if (count == seenChanges && seq == seenSeq && drums == seenDrums)
    {
        return;
    }
    if (!force && now - lastPoll < ss::thinMs)
    {
        return;  // D a: at most every 10 ms (the change waits for the next tick)
    }
    lastPoll = now;
    seenChanges = count;
    seenSeq = seq;
    seenDrums = drums;
    const double ms = now - fileStart;
    const auto s = soundNow();
    if (proc.patchFileVersion() != seenLoads || ss::diff(changes.last(), s).size() >= dumpAtKeys)
    {
        writeDump(ms);
        lastActivity = now;
        return;
    }
    const auto d = ss::diff(changes.last(), s);
    changes.reset(s, ms);
    for (const auto& [k, v] : d)
    {
        ss::Event e;
        e.ms = ms;
        e.kind = K::State;
        e.key = k;
        e.text = v;
        write(e);
    }
    if (!d.empty())
    {
        lastActivity = now;
    }
}

void SessionRecorder::pollView(double now)
{
    if (!proc.sessionViewText)
    {
        return;
    }
    lastViewPoll = now;
    for (const auto& [k, line] : viewLines(proc.sessionViewText()))
    {
        auto& seen = viewSeen[k];
        if (seen == line)
        {
            continue;
        }
        seen = line;
        ss::Event e;
        e.ms = now - fileStart;
        e.kind = K::View;
        e.text = line;
        write(e);
    }
}

void SessionRecorder::drainNotes()
{
    LMWSynthProcessor::SessNote n;
    while (proc.popSessionNote(n))
    {
        if (!out)
        {
            continue;
        }
        ss::Event e;
        e.ms = std::max(0.0, n.ms - fileStart);
        if (n.kind == LMWSynthProcessor::SessNote::Midi)
        {
            e.kind = K::Midi;
            e.size = n.size;
            e.midi = {n.midi[0], n.midi[1], n.midi[2]};
        }
        else if (n.kind == LMWSynthProcessor::SessNote::Seq)
        {
            e.kind = K::Seq;
            e.part = n.part;
            e.step = n.step == 0 ? ss::Event::Step::On : n.step == 1 ? ss::Event::Step::Off : ss::Event::Step::Cv;
            e.note = n.note;
            e.velocity = n.velocity;
            e.pitch = n.pitch;
            e.gate = n.gate;
            e.accent = n.accent;
        }
        else if (n.kind == LMWSynthProcessor::SessNote::Hit)
        {
            e.kind = K::Hit;
            e.part = n.part;
            e.velocity = n.velocity;
        }
        else
        {
            continue;
        }
        write(e);
        lastActivity = wallMs();
    }
}

void SessionRecorder::stepDone(const std::string& name, bool redo)
{
    if (!out || replay)
    {
        return;
    }
    pollSound(wallMs(), true);  // the step's changes come before its name
    ss::Event e;
    e.ms = wallMs() - fileStart;
    e.kind = redo ? K::Redo : K::Undo;
    e.text = name;
    write(e);
}

void SessionRecorder::flushNow()
{
    if (!out)
    {
        return;
    }
    drainNotes();
    pollSound(wallMs(), true);
    pollView(wallMs());
    out->flush();
}

void SessionRecorder::timerCallback()
{
    const double now = wallMs();
    if (replay)
    {
        drainNotes();
        replayTick(now);
    }
    else if (on && !out)
    {
        openFile({});
    }
    if (out && !replay)
    {
        drainNotes();
        pollSound(now);
        if (now - lastViewPoll >= 100.0)
        {
            pollView(now);
        }
        if (now >= nextClock)
        {  // F a: a clock line each minute
            nextClock += 60000.0;
            ss::Event c;
            c.ms = now - fileStart;
            c.kind = K::Clock;
            c.text = nowText().toStdString();
            write(c);
        }
        if (now - lastFlush >= 2000.0)
        {
            out->flush();
            lastFlush = now;
        }  // N a
        if (ss::needsNewFile(now - fileStart, bytes, minutes, fileBytesMax))
        {  // K a: the next file
            const auto after = file.getFileName();
            closeFile();
            openFile(after);
        }
    }
    else if (!replay)
    {
        drainNotes();  // nothing recorded: keep the queue empty
    }
    if (const auto c = proc.changeCount(); c != activityChanges)
    {
        activityChanges = c;
        lastActivity = now;
    }
    if (now - lastMaintain >= 5000.0)
    {
        lastMaintain = now;
        maintain(now);
    }
}

// I a, L a: one closed file at a time compressed by a thread, once idle and at rest; then the cleanup.
void SessionRecorder::maintain(double now)
{
    if (packing.load())
    {
        return;
    }
    if (packer.joinable())
    {
        packer.join();
        cleanupDue = true;
    }
    if (cleanupDue)
    {
        cleanupDue = false;
        cleanup();
    }
    if (now - lastActivity < idleMs || !machineAtRest() || !dir.isDirectory())
    {
        return;
    }
    for (const auto& f : dir.findChildFiles(juce::File::findFiles, false, juce::String("session-*") + ss::extension))
    {
        if (f == file || (replay && f == replay->file) || inUseElsewhere(f))
        {
            continue;
        }
        packing = true;
        packer = std::thread(
            [this, f]
            {
                compressFile(f);
                packing = false;
            });
        return;
    }
}

void SessionRecorder::cleanup()
{
    if (!dir.isDirectory())
    {
        return;
    }
    std::vector<ss::Stored> files;
    const auto now = juce::Time::getCurrentTime();
    for (const auto& f : dir.findChildFiles(juce::File::findFiles, false, "session-*"))
    {
        if (!ss::isSessionFile(f.getFileName().toStdString()) || (f != file && inUseElsewhere(f)))
        {
            continue;
        }
        files.push_back({f.getFileName().toStdString(), static_cast<std::uint64_t>(f.getSize()),
                         (now - f.getLastModificationTime()).inDays()});
    }
    for (const auto& name : ss::toDelete(files, keepBytes, keepDays, file.getFileName().toStdString()))
    {
        if (!(replay && replay->file.getFileName().toStdString() == name))
        {
            dir.getChildFile(juce::String(name)).deleteFile();
        }
    }
}

// ---- replay ----

bool SessionRecorder::loadReplay(const juce::File& f, juce::String& error)
{
    juce::MemoryBlock data;
    if (f.getFileName().endsWithIgnoreCase(".gz"))
    {  // H a: read compressed, no unpacking first
        auto in = std::make_unique<juce::FileInputStream>(f);
        if (!in->openedOk())
        {
            error = "Cannot read " + f.getFullPathName();
            return false;
        }
        juce::GZIPDecompressorInputStream gz(in.release(), true, juce::GZIPDecompressorInputStream::gzipFormat);
        juce::MemoryOutputStream mo(data, false);
        mo.writeFromInputStream(gz, -1);
    }
    else if (!f.loadFileAsData(data))
    {
        error = "Cannot read " + f.getFullPathName();
        return false;
    }
    auto read = ss::read(std::string_view(static_cast<const char*>(data.getData()), data.getSize()));
    if (!read)
    {
        error = f.getFileName() + " is not a session file";
        return false;
    }
    std::stable_sort(read->events.begin(), read->events.end(),
                     [](const ss::Event& a, const ss::Event& b)
                     {
                         return a.ms < b.ms;
                     });
    auto r = std::make_unique<Replay>();
    r->file = f;
    r->data = std::move(*read);
    replay = std::move(r);
    return true;
}

juce::String SessionRecorder::startReplay(const juce::File& f)
{
    if (replay)
    {
        stopReplay();
    }
    if (out)
    {
        flushNow();
    }
    juce::String error;
    if (!loadReplay(f, error))
    {
        return error;
    }
    proc.beginStep("Replay");  // P a: one step brings back the sound from before
    replayPaused = false;
    replaySpeed = 1.0;
    clockOfDay = juce::String(replay->data.header.started).replace("T", " ");
    lastStepText.clear();
    setFlags();  // recording pauses; SEQ / DRUMS held; PLAYER off
    seek(0.0);
    ++serial;
    return {};
}

void SessionRecorder::stopReplay()
{
    if (!replay)
    {
        return;
    }
    allNotesOff();
    replay.reset();
    proc.endStep();
    setFlags();
    if (out)
    {  // recording goes on: the sound now, in full
        writeDump(wallMs() - fileStart);
        seenChanges = proc.changeCount();
        viewSeen.clear();
    }
    ++serial;
}

double SessionRecorder::position() const
{
    if (!replay)
    {
        return 0.0;
    }
    return replayPaused ? startPos : startPos + (wallMs() - startWall) * replaySpeed;
}

double SessionRecorder::length() const
{
    return replay && !replay->data.events.empty() ? replay->data.events.back().ms : 0.0;
}

juce::String SessionRecorder::replayName() const
{
    return replay ? replay->file.getFileName() : juce::String();
}

void SessionRecorder::setPaused(bool p)
{
    if (!replay || p == replayPaused)
    {
        return;
    }
    if (p)
    {
        startPos = position();
        allNotesOff();
    }
    else
    {
        startWall = wallMs();
    }
    replayPaused = p;
    ++serial;
}

void SessionRecorder::setSpeed(double s)
{
    if (!replay)
    {
        return;
    }
    startPos = position();
    startWall = wallMs();
    replaySpeed = std::clamp(s, 0.25, 4.0);
    allNotesOff();  // notes already sent were timed for the old speed
    replay->next = ss::indexAt(replay->data.events, startPos);
    ++serial;
}

void SessionRecorder::seek(double ms)
{
    if (!replay)
    {
        return;
    }
    allNotesOff();
    const auto& ev = replay->data.events;
    ms = std::clamp(ms, 0.0, length());
    const auto at = ss::indexAt(ev, ms);
    // The sound as it was then, the events at that very time included (Stop at 0:00: the file's first dump; W a),
    // from the dump before it, as one set of changes; then the view. Playing on starts at `at` (its notes; its state
    // lines once more, the same values).
    std::size_t upto = at;
    while (upto < ev.size() && ev[upto].ms <= ms)
    {
        ++upto;
    }
    const auto snap = ss::stateAt(ev, upto);
    if (!snap.state.empty())
    {
        applyKeys(snap.state);
    }
    for (const auto& [k, line] : snap.view)
    {
        applyView(line);
    }
    replay->next = at;
    startPos = ms;
    startWall = wallMs();
    ++serial;
}

void SessionRecorder::allNotesOff()
{
    LMWSynthProcessor::SessNote n;
    n.kind = LMWSynthProcessor::SessNote::AllOff;
    proc.pushSessionNote(n);
}

// A whole set of keys (a dump, a jump): only what differs from the sound now is put back.
void SessionRecorder::applyKeys(const ss::State& keys)
{
    const auto now = soundNow();
    lmw::ui::History::State changed;
    for (const auto& [k, v] : ss::diff(now, keys))
    {
        if (k == "run:seq")
        {
            proc.setSeqRunning(v == "1");
        }
        else if (k == "run:drums")
        {
            proc.setDrumsRunning(v == "1");
        }
        else
        {
            changed[k] = v;
        }
    }
    proc.applySoundKeys(changed);
}

void SessionRecorder::applyView(const std::string& line)
{
    if (proc.sessionApplyView)
    {
        proc.sessionApplyView(line);
    }
}

void SessionRecorder::replayTick(double now)
{
    if (replayPaused)
    {
        return;
    }
    const double pos = position();
    auto& ev = replay->data.events;
    lmw::ui::History::State keys;  // the state lines of this tick, as one set
    const auto flushKeys = [&]
    {
        if (keys.empty())
        {
            return;
        }
        lmw::ui::History::State changed;
        for (auto& [k, v] : keys)
        {
            if (k == "run:seq")
            {
                proc.setSeqRunning(v == "1");
            }
            else if (k == "run:drums")
            {
                proc.setDrumsRunning(v == "1");
            }
            else
            {
                changed[k] = v;
            }
        }
        proc.applySoundKeys(changed);
        keys.clear();
    };
    while (replay->next < ev.size())
    {
        const auto& e = ev[replay->next];
        const bool audio = e.kind == K::Midi || e.kind == K::Seq || e.kind == K::Hit;
        if (e.ms > pos + (audio ? lookaheadMs * replaySpeed : 0.0))
        {
            break;
        }
        ++replay->next;
        if (audio)
        {
            LMWSynthProcessor::SessNote n;
            n.ms = startWall + (e.ms - startPos) / replaySpeed;
            if (e.kind == K::Midi)
            {
                n.kind = LMWSynthProcessor::SessNote::Midi;
                n.size = static_cast<unsigned char>(e.size);
                n.midi = {e.midi[0], e.midi[1], e.midi[2]};
            }
            else if (e.kind == K::Seq)
            {
                n.kind = LMWSynthProcessor::SessNote::Seq;
                n.part = e.part;
                n.step = e.step == ss::Event::Step::On ? 0 : e.step == ss::Event::Step::Off ? 1 : 2;
                n.note = static_cast<unsigned char>(e.note);
                n.velocity = e.velocity;
                n.pitch = e.pitch;
                n.gate = e.gate;
                n.accent = e.accent;
            }
            else
            {
                n.kind = LMWSynthProcessor::SessNote::Hit;
                n.part = e.part;
                n.velocity = e.velocity;
            }
            proc.pushSessionNote(n);
            continue;
        }
        switch (e.kind)
        {
            case K::State: keys[e.key] = e.text; break;
            case K::DumpBegin:
            {  // a whole dump: only what differs
                flushKeys();
                ss::State dump;
                while (replay->next < ev.size() && ev[replay->next].kind == K::State)
                {
                    dump[ev[replay->next].key] = ev[replay->next].text;
                    ++replay->next;
                }
                applyKeys(dump);
                break;
            }
            case K::View:
                flushKeys();
                applyView(e.text);
                break;
            case K::Clock:
                clockOfDay = juce::String(e.text).replace("T", " ");
                ++serial;
                break;
            case K::Undo:
            case K::Redo:
                lastStepText = (e.kind == K::Undo ? "Undo " : "Redo ") + juce::String::fromUTF8(e.text.c_str());
                ++serial;
                break;
            default: break;
        }
    }
    flushKeys();
    if (replay->next < ev.size())
    {
        return;
    }
    // The end: the file that continues this one (its header names it), else stop at the end.
    if (openNextFile())
    {
        startPos = 0.0;
        startWall = now;
        ++serial;
        return;
    }
    if (pos >= length())
    {
        startPos = length();
        replayPaused = true;
        allNotesOff();
        ++serial;
    }
}

juce::File SessionRecorder::chainFile(const std::string& base) const
{
    if (!replay || base.empty())
    {
        return {};
    }
    const auto d = replay->file.getParentDirectory();
    for (const auto& name : {juce::String::fromUTF8(base.c_str()), juce::String::fromUTF8(base.c_str()) + ".gz"})
    {
        if (d.getChildFile(name).existsAsFile())
        {
            return d.getChildFile(name);
        }
    }
    return {};
}

std::string SessionRecorder::headerAfter(const juce::File& f)
{
    std::unique_ptr<juce::InputStream> in = std::make_unique<juce::FileInputStream>(f);
    if (!static_cast<juce::FileInputStream*>(in.get())->openedOk())
    {
        return {};
    }
    if (f.getFileName().endsWithIgnoreCase(".gz"))
    {
        in = std::make_unique<juce::GZIPDecompressorInputStream>(in.release(), true,
                                                                 juce::GZIPDecompressorInputStream::gzipFormat);
    }
    const auto head = ss::read(in->readNextLine().toStdString() + "\n");
    return head ? ss::baseName(head->header.after) : std::string();
}

juce::File SessionRecorder::nextFile() const
{
    if (!replay)
    {
        return {};
    }
    const auto base = ss::baseName(replay->file.getFileName().toStdString());
    auto files = replay->file.getParentDirectory().findChildFiles(juce::File::findFiles, false, "session-*");
    files.sort();  // by name = date-time: the nearest first
    for (const auto& f : files)
    {
        const auto name = f.getFileName().toStdString();
        if (ss::isSessionFile(name) && ss::baseName(name) > base && headerAfter(f) == base)
        {
            return f;
        }
    }
    return {};
}

bool SessionRecorder::openNextFile()
{
    const auto f = nextFile();
    if (f == juce::File())
    {
        return false;
    }
    juce::String error;
    auto keep = std::move(replay);
    if (loadReplay(f, error))
    {
        return true;
    }
    replay = std::move(keep);
    return false;
}

void SessionRecorder::stop()
{
    if (!replay)
    {
        return;
    }
    setPaused(true);
    seek(0.0);
}

void SessionRecorder::skip(double ms)
{
    if (replay)
    {
        seek(position() + ms);
    }
}

bool SessionRecorder::jumpChange(bool next)
{
    if (!replay)
    {
        return false;
    }
    const auto& ev = replay->data.events;
    const auto t = next ? ss::nextChange(ev, position()) : ss::prevChange(ev, position());
    if (!t)
    {
        return false;
    }
    seek(*t + 1.0);  // just after it: the change shown, also while paused
    return true;
}

juce::String SessionRecorder::goTo(const juce::String& text)
{
    if (!replay)
    {
        return "no replay running";
    }
    const auto g = ss::parseGoTo(text.toStdString());
    if (!g)
    {
        return "Go to: m:ss, h:mm:ss (in the file) or @hh:mm (time of day)";
    }
    if (!g->clock)
    {
        if (g->ms > length())
        {
            return "Go to: the file is " + juce::String(ss::clockText(length())) + " long";
        }
        seek(g->ms);
        return {};
    }
    const auto ms = ss::msAtClock(replay->data, g->hh, g->mm);
    if (!ms)
    {
        return "Go to: " + juce::String::formatted("%02d:%02d", g->hh, g->mm) + " is not in this file";
    }
    seek(*ms);
    return {};
}

void SessionRecorder::toStart()
{
    if (!replay)
    {
        return;
    }
    for (int guard = 0; guard < 10000; ++guard)
    {  // back along the "after" names
        const auto prev = chainFile(ss::baseName(replay->data.header.after));
        juce::String error;
        auto keep = std::move(replay);
        if (prev == juce::File() || !loadReplay(prev, error))
        {
            replay = std::move(keep);
            break;
        }
    }
    seek(0.0);
    ++serial;
}

bool SessionRecorder::hasOtherFile(bool next) const
{
    if (!replay)
    {
        return false;
    }
    if (!next)
    {
        return chainFile(ss::baseName(replay->data.header.after)) != juce::File();
    }
    return nextFile() != juce::File();
}

bool SessionRecorder::otherFile(bool next)
{
    if (!replay)
    {
        return false;
    }
    if (next)
    {
        if (!openNextFile())
        {
            return false;
        }
    }
    else
    {
        const auto prev = chainFile(ss::baseName(replay->data.header.after));
        juce::String error;
        auto keep = std::move(replay);
        if (prev == juce::File() || !loadReplay(prev, error))
        {
            replay = std::move(keep);
            return false;
        }
    }
    seek(0.0);
    ++serial;
    return true;
}

std::vector<ss::Mark> SessionRecorder::marks() const
{
    return replay ? ss::marks(replay->data.events) : std::vector<ss::Mark>{};
}

// ---- 9P ----

std::string SessionRecorder::statusText() const
{
    if (replay)
    {
        return "replaying " + replay->file.getFileName().toStdString() + " " + ss::clockText(position()) + " / " +
               ss::clockText(length()) + (replayPaused ? " paused" : "") + "\n";
    }
    if (out)
    {
        return "recording " + file.getFileName().toStdString() + " " + ss::clockText(fileMs()) + "\n";
    }
    return on ? "on\n" : "off\n";
}

juce::File SessionRecorder::thisSessionFile() const
{
    if (runFirst == juce::File())
    {
        return {};
    }
    if (runFirst.existsAsFile())
    {
        return runFirst;
    }
    const auto gz = runFirst.getSiblingFile(runFirst.getFileName() + ".gz");  // compressed since
    return gz.existsAsFile() ? gz : juce::File();
}

juce::File SessionRecorder::lastSessionFile() const
{
    juce::File best;  // the names sort by their date and time
    for (const auto& f : dir.findChildFiles(juce::File::findFiles, false, "session-*"))
    {
        const auto name = f.getFileName();
        const auto plain = name.endsWithIgnoreCase(".gz") ? name.dropLastCharacters(3) : name;
        if (!plain.endsWith(ss::extension))
        {
            continue;
        }
        if (best == juce::File() ||
            plain > (best.getFileName().endsWithIgnoreCase(".gz") ? best.getFileName().dropLastCharacters(3)
                                                                  : best.getFileName()))
        {
            best = f;
        }
    }
    return best;
}

std::string SessionRecorder::command(const std::string& t)
{
    if (t == "on")
    {
        setEnabled(true);
        return {};
    }
    if (t == "off")
    {
        setEnabled(false);
        return {};
    }
    if (t == "flush")
    {
        flushNow();
        return {};
    }
    if (t == "replay current" || t == "replay last")
    {  // S7.19 AT
        const auto f = t == "replay current" ? replayCurrent() : lastSessionFile();
        if (f == juce::File())
        {
            return "session: no session file to replay";
        }
        return startReplay(f).toStdString();
    }
    if (t.rfind("replay ", 0) == 0)
    {
        auto f = juce::File::isAbsolutePath(juce::String::fromUTF8(t.substr(7).c_str()))
                     ? juce::File(juce::String::fromUTF8(t.substr(7).c_str()))
                     : dir.getChildFile(juce::String::fromUTF8(t.substr(7).c_str()));
        return startReplay(f).toStdString();
    }
    const bool needs = t == "pause" || t == "play" || t == "stop" || t == "exit" || t == "start" || t == "back" ||
                       t == "forward" || t == "prev-change" || t == "next-change" || t == "prev-file" ||
                       t == "next-file" || t.rfind("seek ", 0) == 0 || t.rfind("at ", 0) == 0 ||
                       t.rfind("speed ", 0) == 0;
    if (!replay && needs)
    {
        return "session: no replay running";
    }
    if (t == "pause")
    {
        setPaused(true);
        return {};
    }
    if (t == "play")
    {
        if (replayPaused && position() >= length())
        {
            seek(0.0);  // at the end: from the start again
        }
        setPaused(false);
        return {};
    }
    if (t == "stop")
    {
        stop();
        return {};
    }
    if (t == "exit")
    {
        stopReplay();
        return {};
    }
    if (t == "start")
    {
        toStart();
        return {};
    }
    if (t == "back")
    {
        skip(-10000.0);
        return {};
    }
    if (t == "forward")
    {
        skip(10000.0);
        return {};
    }
    if (t == "prev-change" || t == "next-change")
    {
        return jumpChange(t == "next-change") ? std::string() : "session: no change there";
    }
    if (t == "prev-file" || t == "next-file")
    {
        return otherFile(t == "next-file") ? std::string() : "session: no file there";
    }
    if (t.rfind("seek ", 0) == 0 || t.rfind("at ", 0) == 0)
    {
        const auto error = goTo(juce::String::fromUTF8((t[0] == 'a' ? t : t.substr(5)).c_str()));
        return error.isEmpty() ? std::string() : "session: " + error.toStdString();
    }
    if (t.rfind("speed ", 0) == 0)
    {
        const double s = std::atof(t.c_str() + 6);
        if (s != 0.5 && s != 1.0 && s != 2.0)
        {
            return "session: speed 0.5, 1 or 2";
        }
        setSpeed(s);
        return {};
    }
    return "session: on, off, replay <file>|current|last, play, pause, stop, exit, start, back, forward, prev-change, next-change, "
           "prev-file, next-file, seek m:ss, at hh:mm, speed 0.5|1|2, flush";
}
