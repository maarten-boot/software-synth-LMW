// SPDX-License-Identifier: AGPL-3.0-or-later
// T-S9.2-host: loads the built LMW-Synth.vst3 through JUCE's VST3 hosting (as a DAW would) and
// checks scan, playing, state save/restore into a second instance, the reverb (S7.4), two instances with distinct 9P
// endpoints (S10.5), 9P changes answering "busy" while the message thread is blocked (S10.12), and - when a
// display exists - the editor. Usage: LMWHostTest <path to .vst3>
#include "ninep/Transport.h"
#include "ui/ViewSize.h"
#include "app/ModulePresets.h"
#include "app/InstrumentPresets.h"
#include "dsp/MidiFile.h"
#include "dsp/Loudness.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_events/juce_events.h>
#include <cmath>
#if JUCE_WINDOWS
#ifndef NOMINMAX
#define NOMINMAX  // keep std::max usable
#endif
#include <windows.h>
#else
#include <unistd.h>
#endif
#include <algorithm>
#include <array>
#include <atomic>
#include <cctype>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <initializer_list>
#include <map>
#include <string>
#include <sstream>
#include <set>
#include <thread>
#include <tuple>
#include <vector>

namespace
{
int failures = 0;
#define CHECK(cond)                                                                                                    \
    do                                                                                                                 \
    {                                                                                                                  \
        if (!(cond))                                                                                                   \
        {                                                                                                              \
            std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);                                                \
            ++failures;                                                                                                \
        }                                                                                                              \
    } while (0)

constexpr double sampleRate = 48000.0;
constexpr int blockSize = 512;

// Renders `blocks` blocks: note-on (60, 64, 67) in block 0, note-off in block `releaseAt`.
std::vector<float> render(juce::AudioPluginInstance& p, int blocks, int releaseAt)
{
    std::vector<float> out;
    juce::AudioBuffer<float> buffer(2, blockSize);
    for (int b = 0; b < blocks; ++b)
    {
        juce::MidiBuffer midi;
        for (int note : {60, 64, 67})
        {
            if (b == 0)
            {
                midi.addEvent(juce::MidiMessage::noteOn(1, note, static_cast<juce::uint8>(100)), 0);
            }
            if (b == releaseAt)
            {
                midi.addEvent(juce::MidiMessage::noteOff(1, note), 0);
            }
        }
        buffer.clear();
        p.processBlock(buffer, midi);
        for (int i = 0; i < blockSize; ++i)
        {
            out.push_back(buffer.getSample(0, i));
        }
    }
    return out;
}

double rms(const std::vector<float>& x, std::size_t from, std::size_t to)
{
    double s = 0;
    for (std::size_t i = from; i < to; ++i)
    {
        s += double(x[i]) * x[i];
    }
    return std::sqrt(s / double(to - from));
}

std::map<juce::String, float> parameterValues(juce::AudioPluginInstance& p)
{
    std::map<juce::String, float> v;
    for (auto* prm : p.getParameters())
    {
        v[prm->getName(100)] = prm->getValue();
    }
    return v;
}

juce::AudioProcessorParameter* findParameter(juce::AudioPluginInstance& p, const juce::String& name)
{
    for (auto* prm : p.getParameters())
    {
        if (prm->getName(100) == name)
        {
            return prm;
        }
    }
    return nullptr;
}

// The 9P sockets of this process's plugin instances: <socket directory>/<pid>-<n>.sock (NinePService).
std::vector<std::string> ourSockets()
{
    namespace fs = std::filesystem;
#if JUCE_WINDOWS
    const auto pid = static_cast<unsigned long>(GetCurrentProcessId());
#else
    const auto pid = static_cast<long>(getpid());
#endif
    const auto prefix = std::to_string(pid) + "-";
    std::vector<std::string> found;
    std::error_code ec;
    for (fs::directory_iterator it(fs::path(lmw::ninep::socketDirectory()), ec), end; !ec && it != end;
         it.increment(ec))
    {
        if (it->path().filename().string().rfind(prefix, 0) == 0)
        {
            found.push_back(it->path().string());
        }
    }
    return found;
}

int countOurSockets()
{
    return static_cast<int>(ourSockets().size());
}

// A minimal 9P2000 client for one file (as tools/lmw9p.cpp): connect, attach, walk, open.
struct File9P
{
    lmw::ninep::Client c;
    lmw::ninep::Writer w;
    std::uint16_t tag = 1;
    std::string error;  // the last Rerror text, or "no answer"

    bool ok(const std::vector<std::uint8_t>& rep, std::uint8_t want)
    {
        if (rep.size() >= 7 && rep[4] == want)
        {
            return true;
        }
        error = "no answer";
        if (rep.size() >= 7 && rep[4] == lmw::ninep::Rerror)
        {
            lmw::ninep::Reader r(rep.data(), rep.size());
            r.u32();
            r.u8();
            r.u16();
            error = r.str();
        }
        return false;
    }

    bool open(const std::string& socket, std::initializer_list<const char*> path, std::uint8_t mode)
    {
        using namespace lmw::ninep;
        if (!c.connectUnix(socket))
        {
            error = "cannot connect";
            return false;
        }
        if (!ok(c.call(w.start(Tversion, noTag).u32(8192).str("9P2000").take()), Rversion))
        {
            return false;
        }
        if (!ok(c.call(w.start(Tattach, tag++).u32(0).u32(noFid).str("host-test").str("").take()), Rattach))
        {
            return false;
        }
        w.start(Twalk, tag++).u32(0).u32(1).u16(static_cast<std::uint16_t>(path.size()));
        for (const char* p : path)
        {
            w.str(p);
        }
        if (!ok(c.call(w.take()), Rwalk))
        {
            return false;
        }
        return ok(c.call(w.start(Topen, tag++).u32(1).u8(mode).take()), Ropen);  // fails after a partial walk
    }

    // "" when written, else the error ("busy", ...). The server may wait 5 s before answering.
    std::string write(const std::string& text)
    {
        using namespace lmw::ninep;
        constexpr std::size_t chunk = 8192 - ioHeader;  // in pieces within msize (patches with a layer are larger)
        for (std::size_t off = 0; off < text.size() || off == 0; off += chunk)
        {
            const auto n = std::min(chunk, text.size() - off);
            w.start(Twrite, tag++).u32(1).u64(off).u32(static_cast<std::uint32_t>(n)).bytes(text.data() + off, n);
            if (!ok(c.call(w.take(), 20000), Rwrite))
            {
                return error;
            }
            if (text.empty())
            {
                break;
            }
        }
        return {};
    }

    // Closes the file: "" or the error (files like /notes and /patch apply a write here).
    std::string close()
    {
        using namespace lmw::ninep;
        return ok(c.call(w.start(Tclunk, tag++).u32(1).take(), 20000), Rclunk) ? std::string() : error;
    }

    std::string read()
    {
        using namespace lmw::ninep;
        std::string out;
        for (std::uint64_t offset = 0;;)
        {
            auto rep = c.call(w.start(Tread, tag++).u32(1).u64(offset).u32(4096).take());
            if (!ok(rep, Rread))
            {
                return "error: " + error;
            }
            Reader r(rep.data(), rep.size());
            r.u32();
            r.u8();
            r.u16();
            const auto n = r.u32();
            if (n == 0)
            {
                return out;
            }
            out += std::string(r.bytes(n));
            offset += n;
        }
    }
};

// Reads a whole file over 9P while this (message) thread runs the message loop (/patch and /cables
// are read on the message thread); "error: ..." on failure.
std::string read9P(const std::string& socket, std::initializer_list<const char*> path)
{
    std::string text;
    std::atomic<bool> done{false};
    std::thread t(
        [&]
        {
            File9P f;
            text = f.open(socket, path, 0) ? f.read() : "error: " + f.error;
            done = true;
        });
    for (int i = 0; i < 1000 && !done; ++i)
    {
        juce::MessageManager::getInstance()->runDispatchLoopUntil(5);
    }
    t.join();
    return text;
}

// Writes over 9P while this (message) thread runs the message loop, as a host does; the reply.
std::string write9P(const std::string& socket, const std::vector<std::string>& path, const std::string& text)
{
    std::string reply;
    std::atomic<bool> done{false};
    std::thread t(
        [&]
        {
            File9P f;
            std::vector<const char*> names;
            for (const auto& p : path)
            {
                names.push_back(p.c_str());
            }
            bool opened = false;
            if (names.size() == 1)
            {
                opened = f.open(socket, {names[0]}, 1);
            }
            else if (names.size() == 2)
            {
                opened = f.open(socket, {names[0], names[1]}, 1);
            }
            else if (names.size() == 3)
            {
                opened = f.open(socket, {names[0], names[1], names[2]}, 1);
            }
            reply = opened ? f.write(text) : "open: " + f.error;
            if (opened && reply.empty())
            {
                reply = f.close();
            }
            done = true;
        });
    for (int i = 0; i < 1000 && !done; ++i)
    {
        juce::MessageManager::getInstance()->runDispatchLoopUntil(5);
    }
    t.join();
    return reply;
}

// Reads params/vcf1/cutoff over 9P (a read needs no message thread).
double cutoffOver9P(const std::string& socket)
{
    File9P f;
    if (!f.open(socket, {"params", "vcf1", "cutoff"}, 0))
    {
        return -1;
    }
    return std::atof(f.read().c_str());
}
}  // namespace

// Measuring a sound while making it (S5.51), no test: "LMWHostTest <plugin> render <patch file> <out file> <seconds
// held> <seconds in all> <note>[:velocity[:mod wheel]] ..." plays each note from a fresh start; the out file gets them
// one after the other as raw 32-bit floats, left and right in turn, 48 kHz.
int renderPatch(juce::AudioPluginInstance& plugin, int argc, char* argv[])
{
    std::string sock;
    for (int k = 0; k < 50 && sock.empty(); ++k)
    {
        juce::MessageManager::getInstance()->runDispatchLoopUntil(20);
        const auto socks = ourSockets();
        sock = socks.empty() ? std::string() : socks.front();
    }
    const auto text = juce::File::getCurrentWorkingDirectory().getChildFile(argv[3]).loadFileAsString().toStdString();
    if (const auto e = write9P(sock, {"patch"}, text); !e.empty())
    {
        std::printf("%s\n", e.c_str());
        return 1;
    }
    std::ofstream out(argv[4], std::ios::binary);
    const int held = static_cast<int>(std::atof(argv[5]) * sampleRate / blockSize);
    const int blocks = static_cast<int>(std::atof(argv[6]) * sampleRate / blockSize);
    juce::AudioBuffer<float> buffer(2, blockSize);
    for (int k = 7; k < argc; ++k)
    {
        int note = 60, velocity = 100, wheel = 0;
        std::sscanf(argv[k], "%d:%d:%d", &note, &velocity, &wheel);
        plugin.releaseResources();
        plugin.prepareToPlay(sampleRate, blockSize);
        for (int b = 0; b < blocks; ++b)
        {
            juce::MidiBuffer midi;
            if (b == 0)
            {
                midi.addEvent(juce::MidiMessage::controllerEvent(1, 1, wheel), 0);
                midi.addEvent(juce::MidiMessage::noteOn(1, note, static_cast<juce::uint8>(velocity)), 1);
            }
            if (b == held)
            {
                midi.addEvent(juce::MidiMessage::noteOff(1, note), 0);
            }
            buffer.clear();
            plugin.processBlock(buffer, midi);
            for (int i = 0; i < blockSize; ++i)
            {
                const float lr[2]{buffer.getSample(0, i), buffer.getSample(1, i)};
                out.write(reinterpret_cast<const char*>(lr), sizeof lr);
            }
        }
    }
    return out.good() ? 0 : 1;
}

// Finding crashes (after a pluginval "Fuzz parameters" segfault in CI, 2027-01-02), no test: "LMWHostTest <plugin>
// fuzz <seed> <rounds>": every round sets every parameter to a random value (as pluginval does), then plays blocks
// with notes on and off.
int fuzzParameters(juce::AudioPluginInstance& plugin, int argc, char* argv[])
{
    juce::Random random(static_cast<juce::int64>(std::strtoll(argv[3], nullptr, 0)));
    const int rounds = argc > 4 ? std::atoi(argv[4]) : 20;
    plugin.prepareToPlay(sampleRate, blockSize);
    juce::AudioBuffer<float> buffer(2, blockSize);
    auto params = plugin.getParameters();
    for (int r = 0; r < rounds; ++r)
    {
        for (auto* p : params)
        {
            p->setValue(random.nextFloat());
        }
        for (int b = 0; b < 8; ++b)
        {
            juce::MidiBuffer midi;
            const int note = 24 + random.nextInt(72);
            midi.addEvent(juce::MidiMessage::noteOn(1, note, static_cast<juce::uint8>(1 + random.nextInt(127))), 0);
            if (b % 3 == 2)
            {
                midi.addEvent(juce::MidiMessage::allNotesOff(1), blockSize / 2);
            }
            buffer.clear();
            plugin.processBlock(buffer, midi);
        }
        std::printf("round %d ok\n", r);
        std::fflush(stdout);
    }
    plugin.releaseResources();
    return 0;
}

int main(int argc, char* argv[])
{
    if (argc < 2)
    {
        std::printf("usage: LMWHostTest <LMW-Synth.vst3>\n");
        return 2;
    }
#if defined(_WIN32)
    ::_putenv_s("LMW_SESSION_ANYWHERE", "1");  // Spec S7.19: the session recorder in the plugin too (4d-4)
#else
    ::setenv("LMW_SESSION_ANYWHERE", "1", 1);
#endif
    juce::ScopedJuceInitialiser_GUI juceInit;
    const juce::String path = juce::File::getCurrentWorkingDirectory().getChildFile(argv[1]).getFullPathName();

    // 1. Scan: one instrument type named LMW-Synth.
    juce::VST3PluginFormat vst3;
    juce::OwnedArray<juce::PluginDescription> types;
    vst3.findAllTypesForFile(types, path);
    CHECK(types.size() == 1);
    if (types.isEmpty())
    {
        std::printf("FAIL: no plugin found in %s\n", path.toRawUTF8());
        return 1;
    }
    const auto& desc = *types[0];
    CHECK(desc.name == "LMW-Synth");
    CHECK(desc.isInstrument);
    std::printf("found: %s %s by %s (%s)\n", desc.name.toRawUTF8(), desc.version.toRawUTF8(),
                desc.manufacturerName.toRawUTF8(), desc.category.toRawUTF8());

    juce::String error;
    auto a = vst3.createInstanceFromDescription(desc, sampleRate, blockSize, error);
    CHECK(a != nullptr);
    if (a == nullptr)
    {
        std::printf("FAIL: %s\n", error.toRawUTF8());
        return 1;
    }
    // The scan reads class info without loading the plugin; the channels come from the instance.
    std::printf("channels: %d in, %d out\n", a->getTotalNumInputChannels(), a->getTotalNumOutputChannels());
    CHECK(a->getTotalNumInputChannels() == 0 && a->getTotalNumOutputChannels() == 2);
    a->setPlayConfigDetails(0, 2, sampleRate, blockSize);
    a->prepareToPlay(sampleRate, blockSize);
    if (argc >= 4 && std::string(argv[2]) == "fuzz")
    {
        return fuzzParameters(*a, argc, argv);
    }
    if (argc >= 7 && std::string(argv[2]) == "render")
    {
        return renderPatch(*a, argc, argv);
    }
    // Ours, plus JUCE's hidden VST3 "MIDI CC" parameters (16 channels x 130: how VST3 delivers mod
    // wheel, sustain and pitch bend to a plugin).
    std::printf("parameters: %d\n", a->getParameters().size());
    CHECK(a->getParameters().size() >= 39);
    CHECK(findParameter(*a, "VCF 2 Cutoff") != nullptr && findParameter(*a, "Volume") != nullptr);

    // 2. Play: a C major chord sounds (finite, not clipping), and is silent again after release.
    {
        const auto x = render(*a, 160, 60);
        bool finite = true;
        float peak = 0;
        for (float v : x)
        {
            finite = finite && std::isfinite(v);
            peak = (std::max)(peak, std::fabs(v));
        }
        const double held = rms(x, 10 * blockSize, 50 * blockSize), tail = rms(x, 140 * blockSize, 160 * blockSize);
        std::printf("held rms %.4f, peak %.3f, tail rms %.6f\n", held, peak, tail);
        CHECK(finite);
        CHECK(held > 0.01);
        CHECK(peak < 1.0f);
        CHECK(tail < 1e-4);
    }

    // 3. State: change parameters, save, restore into a second instance: same values, same sound.
    auto* cutoff = findParameter(*a, "VCF 1 Cutoff");
    auto* wave = findParameter(*a, "VCO 1 Wave");
    auto* res = findParameter(*a, "VCF 1 Resonance");
    CHECK(cutoff != nullptr && wave != nullptr && res != nullptr);
    if (cutoff != nullptr)
    {
        cutoff->setValueNotifyingHost(0.35f);
    }
    if (wave != nullptr)
    {
        wave->setValueNotifyingHost(wave->getValueForText("Square"));
    }
    if (res != nullptr)
    {
        res->setValueNotifyingHost(0.6f);
    }
    juce::MemoryBlock state;
    a->getStateInformation(state);
    CHECK(state.getSize() > 100);

    auto b = vst3.createInstanceFromDescription(desc, sampleRate, blockSize, error);
    CHECK(b != nullptr);
    if (b == nullptr)
    {
        return 1;
    }
    b->setPlayConfigDetails(0, 2, sampleRate, blockSize);
    b->prepareToPlay(sampleRate, blockSize);
    b->setStateInformation(state.getData(), static_cast<int>(state.getSize()));
    const auto va = parameterValues(*a), vb = parameterValues(*b);
    int differing = 0;
    for (const auto& [name, value] : va)
    {
        if (std::fabs(vb.at(name) - value) > 1e-6f)
        {
            ++differing;
            std::printf("  differs: %s %f vs %f\n", name.toRawUTF8(), value, vb.at(name));
        }
    }
    CHECK(differing == 0);
    CHECK(wave == nullptr || wave->getCurrentValueAsText() == "Square");

    // Both instances render the same samples from the same MIDI (fresh voices in both).
    a->releaseResources();
    a->prepareToPlay(sampleRate, blockSize);
    b->releaseResources();
    b->prepareToPlay(sampleRate, blockSize);
    const auto ya = render(*a, 80, 40), yb = render(*b, 80, 40);
    double maxDiff = 0;
    for (std::size_t i = 0; i < ya.size(); ++i)
    {
        maxDiff = (std::max)(maxDiff, std::fabs(double(ya[i]) - yb[i]));
    }
    std::printf("restored instance: max sample difference %.3g, rms %.4f\n", maxDiff, rms(ya, 0, ya.size()));
    CHECK(maxDiff < 1e-6);
    CHECK(rms(ya, 0, ya.size()) > 0.005);

    // 3b. Reverb (Spec S7.4): the same note dry and with Mix 40 %: the reverb leaves a tail after the
    //     synth's own release has ended, and is stereo; back at Mix 0 the output is the dry synth again.
    {
        auto* mix = findParameter(*a, "Reverb Mix");
        CHECK(mix != nullptr);
        // One note, released at block 20; left and right channel.
        auto play = [&](std::vector<float>& left, std::vector<float>& right)
        {
            a->releaseResources();
            a->prepareToPlay(sampleRate, blockSize);
            juce::AudioBuffer<float> buffer(2, blockSize);
            for (int blk = 0; blk < 120; ++blk)
            {
                juce::MidiBuffer midi;
                if (blk == 0)
                {
                    midi.addEvent(juce::MidiMessage::noteOn(1, 60, static_cast<juce::uint8>(100)), 0);
                }
                if (blk == 20)
                {
                    midi.addEvent(juce::MidiMessage::noteOff(1, 60), 0);
                }
                buffer.clear();
                a->processBlock(buffer, midi);
                for (int i = 0; i < blockSize; ++i)
                {
                    left.push_back(buffer.getSample(0, i));
                    right.push_back(buffer.getSample(1, i));
                }
            }
        };
        if (mix != nullptr)
        {
            std::vector<float> dryL, dryR, wetL, wetR;
            play(dryL, dryR);
            mix->setValueNotifyingHost(0.4f);
            play(wetL, wetR);
            const std::size_t from = 60 * blockSize, to = 100 * blockSize;  // 0.43-0.85 s after release
            const double dryTail = rms(dryL, from, to), wetTail = rms(wetL, from, to),
                         held = rms(dryL, 5 * blockSize, 20 * blockSize);
            double side = 0;
            for (std::size_t i = 0; i < wetL.size(); ++i)
            {
                side += std::fabs(double(wetL[i]) - wetR[i]);
            }
            side /= double(wetL.size());
            std::printf(
                "reverb mix 40 %%: held %.5f; 0.43-0.85 s after release: dry %.7f, with reverb %.7f; left/right differ by %.6f\n",
                held, dryTail, wetTail, side);
            CHECK(dryL == dryR);  // the synth alone is mono
            CHECK(wetTail > 0.01 * held && wetTail > 100.0 * dryTail);
            CHECK(side > 1e-5);  // Width 100 %: stereo
            CHECK(a->getTailLengthSeconds() > 0.0);
            // S7.15: Hall at Size 50 %: its decay + 1 s (2.9 s); with DELAY on too the longer DELAY tail (10 s) wins.
            if (auto* dmix = findParameter(*a, "Delay Mix"))
            {
                const double hallTail = a->getTailLengthSeconds();
                dmix->setValueNotifyingHost(0.3f);
                const double both = a->getTailLengthSeconds();
                dmix->setValueNotifyingHost(0.0f);
                std::printf("tail: Hall Size 50 %% %.2f s, with DELAY %.2f s\n", hallTail, both);
                CHECK(hallTail > 2.5 && hallTail < 3.5);
                CHECK(both >= 10.0);
            }
            else
            {
                CHECK(false);
            }
            mix->setValueNotifyingHost(0.0f);
            std::vector<float> againL, againR;
            play(againL, againR);
            CHECK(againL == dryL);  // Mix 0: exactly the dry synth
            CHECK(a->getTailLengthSeconds() == 0.0);
        }
    }

    // 4. Two instances in one process: two distinct 9P sockets (S10.5).
    const int sockets = countOurSockets();
    std::printf("9P sockets of this process: %d\n", sockets);
    CHECK(sockets == 2);

    // 4b. Spec S10.12: a 9P change waits for the message thread, here this main thread. While it runs no
    //     message loop, a write answers "busy" after 5 s; the queued change is applied once the loop runs.
    //     With the loop running, a write is applied at once.
    if (const auto socks = ourSockets(); !socks.empty())
    {
        // Instance a's socket (created first: <pid>-1.sock), so that sound checks render the instance written to.
        std::string sock = socks.front();
        for (const auto& candidate : socks)
        {
            if (candidate.size() > 7 && candidate.compare(candidate.size() - 7, 7, "-1.sock") == 0)
            {
                sock = candidate;
            }
        }
        CHECK(sock.size() > 7 && sock.compare(sock.size() - 7, 7, "-1.sock") == 0);
        using clock = std::chrono::steady_clock;
        auto writeCutoff = [&](const char* value, std::string& reply, double& seconds, std::atomic<bool>& done)
        {
            return std::thread(
                [&reply, &seconds, &done, sock, value]
                {
                    const auto t0 = clock::now();
                    File9P f;
                    reply = f.open(sock, {"params", "vcf1", "cutoff"}, 1) ? f.write(value) : "open: " + f.error;
                    seconds = std::chrono::duration<double>(clock::now() - t0).count();
                    done = true;
                });
        };
        const double before = cutoffOver9P(sock);
        std::string reply;
        double seconds = 0;
        std::atomic<bool> done{false};
        writeCutoff("1234", reply, seconds, done).join();  // message loop not running
        std::printf("9P write with the message thread blocked: \"%s\" after %.2f s (cutoff stays %g)\n", reply.c_str(),
                    seconds, cutoffOver9P(sock));
        CHECK(reply == "busy");
        CHECK(seconds >= 4.9 && seconds < 10.0);
        CHECK(std::fabs(cutoffOver9P(sock) - before) < 1e-9);
        juce::MessageManager::getInstance()->runDispatchLoopUntil(300);
        std::printf("after the message loop ran: cutoff %g (the late change)\n", cutoffOver9P(sock));
        CHECK(std::fabs(cutoffOver9P(sock) - 1234.0) < 0.5);

        done = false;
        auto t = writeCutoff("2000", reply, seconds, done);
        for (int i = 0; i < 500 && !done; ++i)
        {
            juce::MessageManager::getInstance()->runDispatchLoopUntil(10);
        }
        t.join();
        std::printf("9P write with the message loop running: \"%s\" after %.3f s, cutoff %g\n", reply.c_str(), seconds,
                    cutoffOver9P(sock));
        CHECK(reply.empty());
        CHECK(seconds < 2.0);
        CHECK(std::fabs(cutoffOver9P(sock) - 2000.0) < 0.5);

        // 4c. /info (Spec S10.10): one JSON object per parameter, e.g. the cutoff exactly as Kukel expects.
        // /version (Spec S6.10): "<version> <commit>\n", the version from CMakeLists.txt.
        {  // Spec S6.28: /load, six lines; the blocks played above were timed
            const auto load = read9P(sock, {"load"});
            std::printf("/load:\n%s", load.c_str());
            CHECK(load.rfind("cpu ", 0) == 0 && load.find("\npeak ") != std::string::npos &&
                  load.find("\nvoices ") != std::string::npos && load.find("\noverruns ") != std::string::npos &&
                  load.find("\nxruns ") != std::string::npos && load.find("\nmemory ") != std::string::npos &&
                  load.find("\nlimit_out ") != std::string::npos && load.find("\nlimit_main ") != std::string::npos &&
                  std::count(load.begin(), load.end(), '\n') == 8);  // S5.31
        }
        const auto version = read9P(sock, {"version"});
        std::printf("/version: %s", version.c_str());
        const auto versionNumber = version.substr(0, version.find(' '));
        CHECK(!versionNumber.empty() && std::isdigit(static_cast<unsigned char>(versionNumber[0])) != 0 &&
              std::count(versionNumber.begin(), versionNumber.end(), '.') == 2 &&
              versionNumber.size() < version.size() - 2 && version.back() == '\n');
        const auto info = read9P(sock, {"info"});
        int objects = 0;
        for (std::size_t at = 0; (at = info.find("{\"id\": ", at)) != std::string::npos; ++at)
        {
            ++objects;
        }
        std::printf("/info: %zu bytes, %d parameters\n", info.size(), objects);
        CHECK(info.rfind("[\n", 0) == 0 && info.size() > 2 && info.substr(info.size() - 2) == "]\n");
        CHECK(
            objects ==
            583);  // 583 since S5.55 (keys.scale, root, a4), 580 since S5.54 (vca2.initial, tremolo, velocity for
                   // mvca4.level), 578 since S5.52 (fm6.route1-6, feedbackfrom, feedbackto), 570 since S5.53 (env3-4: 9
                   // each, mvca4.level), 551 since S5.50 (fm6.*: 7 + 6 x 12), 472 472 since S5.49 (steps.on, mode,
                   // swing, gatescale, target1-4, mute1-4, transpose1-4), 456 since S5.48 (vco1-3.ratio, fine, index,
                   // feedback), 444 since S5.47 (patch.modular), 443 since S5.45 (player.record, overdub, click,
                   // countin, bpm), 438 since S5.44 O (additive.custom, ratio1-9), 428 since S5.44 I (additive.breath,
                   // breathtone, breathwidth, breathattack, breathdecay, breathsustain, breathrelease, fill), 420 since
                   // S5.44 H (additive.spread, chiff, keytilt, velocity, vary, vibdepth, vibdelay, vibrate), 412 since
                   // S5.44 (additive.on, level, set, lforate, 3 curves, the 8 x 9 table), 333 since S5.43
                   // (env1-2.delay, vary, attackcurve, decaycurve, releasecurve), 323 since S5.42 (sines2 / sines3
                   // level1-9, set, chain, link), 299 since S5.41 (drums.keystart), 298 since S5.40 (mix2.level4,
                   // mix2.pan4), 296 since S5.39 (drums.sound / tune / decay / level / pan / mute 1-8, on, rate, swing,
                   // level), 244 since S5.38 (res.model, tune, key, decay, damping, spread, position, strike, hardness,
                   // level), 234 since S5.37 (player.tempo, loop, transpose, target), 230 since S5.36 (seq2.note1-16,
                   // gate1-16, accent1-16, length, rate, swing, gatelength, humanize, on, chain, seq.target,
                   // seq2.target), 173 since S5.35 (seq.note1-16, gate1-16, accent1-16, length, tempo, rate, swing,
                   // gatelength, mode, humanize), 118 since S5.34 (sines.level1-9, set, chain), 107 since S5.33
                   // (layer.level, transpose, detune, mode, split), 102 since S6.32 (scope.time), 101 since S5.32
                   // (mvca1-3.level), 98 since S5.30 (lfo1-2.polarity), 96 since S5.28 (vco1-3.shape, lfo1-2.shape),
                   // 91 since S7.15 (reverb.type, reverb.predelay), 89 since S7.14 (effects.order), 88 since S6.24
                   // (keys.glide, keys.glidemode, keys.bendrange), 85 since S5.26 (mix2.level1-3, mix2.pan1-3), 79
                   // since S5.25 (out.pan, out.spread, out.spreadmode), 76 since S5.24, 74 since S7.11 (ensemble.*),
                   // 70 with S5.22 (vca.velocity), 69 with S7.8 (delay.*), 64 with S7.6, 59 with S5.20
        CHECK(info.find(
                  "{\"id\": \"vcf1.cutoff\", \"name\": \"VCF 1 Cutoff\", \"kind\": \"float\", \"min\": 20.0, "
                  "\"max\": 18000.0, \"default\": 18000.0, \"unit\": \"Hz\", \"centre\": 600.0, \"scale\": \"log\"}") !=
              std::string::npos);
        CHECK(info.find(
                  "{\"id\": \"vco1.tune\", \"name\": \"VCO 1 Tune\", \"kind\": \"float\", \"min\": -7.0, \"max\": 7.0, "
                  "\"default\": 0.0, \"unit\": \"st\", \"step\": 0.01, \"scale\": \"pm\"}") != std::string::npos);
        CHECK(
            info.find(
                "{\"id\": \"voice.count\", \"name\": \"Voices\", \"kind\": \"int\", \"min\": 1, \"max\": 32, \"default\": 8}") !=
            std::string::npos);
        CHECK(info.find("\"choices\": [\"36 dB\", \"24 dB\", \"12 dB\", \"6 dB\"], \"default\": \"24 dB\"}") !=
              std::string::npos);
        CHECK(
            info.find(
                "{\"id\": \"mvca2.level\", \"name\": \"MVCA 2 Level\", \"kind\": \"float\", \"min\": 0.0, \"max\": 1.0, "
                "\"default\": 1.0") != std::string::npos);  // Phase 55b: Level default 100 %
        CHECK(
            info.find(
                "{\"id\": \"out.gain\", \"name\": \"Volume\", \"kind\": \"float\", \"min\": 0.0, \"max\": 4.0, "  // S5.31:
                                                                                                                  // +12
                                                                                                                  // dB
                "\"default\": 0.8, \"unit\": \"dB\", \"centre\": 0.14169, \"scale\": \"db\"}") != std::string::npos);

        // 4d. Exact round trip (Kukel request 2026-11-17): a value written within the range (on the step)
        //     reads back as written, for every float parameter: its ends, its default, round values and values
        //     with many digits that store the same float as a nearby text (Kukel 2026-11-18: 1234.5678 read
        //     back as 1234.5673, 20.000001 as 20.000002).
        int written = 0, exact = 0;
        for (std::size_t at = 0; (at = info.find("\"kind\": \"float\"", at)) != std::string::npos; ++at)
        {
            const auto open = info.rfind("{\"id\": \"", at) + 8;
            const auto id = info.substr(open, info.find('"', open) - open);
            auto number = [&](const char* key)
            {
                const auto k = info.find(std::string("\"") + key + "\": ", at);
                return std::atof(info.c_str() + k + std::strlen(key) + 4);
            };
            const double lo = number("min"), hi = number("max");
            const auto end = info.find('}', at);
            const auto stepAt = info.find("\"step\": ", at);
            const double step = stepAt < end ? number("step") : 0.0;
            const auto dot = id.find('.');
            const std::vector<std::string> path{"params", id.substr(0, dot), id.substr(dot + 1)};
            std::vector<std::string> values{"0",         "1",         "800",        "0.5",      "0.37",
                                            "0.123",     "2.5",       "1234.5",     "-3.27",    "0.01",
                                            "1234.5678", "20.000001", "0.33333333", "4.0000001"};
            char buf[32];
            for (double v : {lo, hi, lo + 0.3 * (hi - lo), lo + 0.71 * (hi - lo)})
            {
                std::snprintf(buf, sizeof buf, "%.2f", v);  // on the 0.01 step of the tunes
                values.push_back(buf);
            }
            for (auto text : values)
            {
                const double v = std::atof(text.c_str());
                if (v < lo || v > hi)
                {
                    continue;
                }
                if (step > 0 && std::fabs(v / step - std::round(v / step)) > 1e-6)
                {
                    continue;  // off the step
                }
                while (text.find('.') != std::string::npos && (text.back() == '0' || text.back() == '.'))
                {
                    const bool wasDot = text.back() == '.';
                    text.pop_back();
                    if (wasDot)
                    {
                        break;
                    }
                }
                if (text == "-0")
                {
                    text = "0";
                }
                const auto reply = write9P(sock, path, text);
                const auto back = read9P(sock, {path[0].c_str(), path[1].c_str(), path[2].c_str()});
                ++written;
                if (reply.empty() && back == text + "\n")
                {
                    ++exact;
                }
                else
                {
                    std::printf("  %s: wrote %s (%s), read back %s", id.c_str(), text.c_str(), reply.c_str(),
                                back.c_str());
                }
            }
        }
        std::printf("exact round trip: %d of %d float writes\n", exact, written);
        CHECK(written > 200 && exact == written);
        // The written text is kept only while it stores the current value; /patch shows it too (S7.1).
        CHECK(write9P(sock, {"params", "vcf1", "cutoff"}, "1234.5678").empty());
        CHECK(read9P(sock, {"patch"}).find("\nvcf1.cutoff = 1234.5678") != std::string::npos);
        CHECK(write9P(sock, {"params", "vcf1", "cutoff"}, "99999").empty());  // clipped
        CHECK(read9P(sock, {"params", "vcf1", "cutoff"}) == "18000\n");
        CHECK(write9P(sock, {"patch"}, "format = 1\n[parameters]\nvcf1.cutoff = 987.65432\n").empty());
        CHECK(read9P(sock, {"params", "vcf1", "cutoff"}) == "987.65432\n");

        // 4f. Module presets (Spec S7.5): every value of every built-in preset is valid for the real parameter:
        //     written over 9P (as the panel menu sets it) it is accepted and reads back as written.
        int presetValues = 0, presetExact = 0;
        for (const char* module : {"env2", "env3", "env4", "vcf2", "vco3", "reverb", "formant", "comb", "delay"})
        {
            const auto kind = *lmw::presets::kindOf(module);
            for (const auto& preset : lmw::presets::builtIn(kind))
            {
                for (const auto& [key, value] : preset.values)
                {
                    const auto presetReply = write9P(sock, {"params", module, key}, value);
                    const auto back = read9P(sock, {"params", module, key.c_str()});
                    ++presetValues;
                    if (presetReply.empty() && back == value + "\n")
                    {
                        ++presetExact;
                    }
                    else
                    {
                        std::printf("  preset %s %s: %s = %s (%s), read back %s", module, preset.name.c_str(),
                                    key.c_str(), value.c_str(), presetReply.c_str(), back.c_str());
                    }
                }
            }
        }
        std::printf("module presets: %d of %d values accepted and read back\n", presetExact, presetValues);
        CHECK(presetValues > 200 && presetExact == presetValues);

        // 4h. Instrument presets (Spec S7.7): every value of every built-in is valid for its parameter.
        int instrumentValues = 0, instrumentExact = 0;
        for (const auto& ins : lmw::instruments::builtIn())
        {
            for (const auto& [id, value] : ins.values)
            {
                const auto dot = id.find('.');
                const std::string module = id.substr(0, dot), key = id.substr(dot + 1);
                const auto reply = write9P(sock, {"params", module.c_str(), key.c_str()}, value);
                const auto back = read9P(sock, {"params", module.c_str(), key.c_str()});
                ++instrumentValues;
                if (reply.empty() && back == value + "\n")
                {
                    ++instrumentExact;
                }
                else
                {
                    std::printf("  instrument %s: %s = %s (%s), read back %s", ins.name.c_str(), id.c_str(),
                                value.c_str(), reply.c_str(), back.c_str());
                }
            }
        }
        std::printf("instrument presets: %d of %d values accepted and read back\n", instrumentExact, instrumentValues);
        CHECK(instrumentValues > 300 && instrumentExact == instrumentValues);
        CHECK(write9P(sock, {"effects"}, "comb ensemble delay reverb")
                  .empty());  // S7.16: Shimmer space changed the order

        // T-S5.55-scales: every module that plays the keys follows the scale, the Root and A4 (the note's frequency
        // against the same note without a scale); the pitch sockets; patch, state, undo; bad input.
        {
            const std::string empty = "# LMW-Synth patch\nformat = 1\nstate_version = 6\nname = Main\n\n[parameters]\n";
            const auto notePitch = [&](int note, double around)
            {  // Hz: the strongest partial within a semitone and a half of `around`, 0.2 to 1.2 s
                a->releaseResources();
                a->prepareToPlay(sampleRate, blockSize);
                std::vector<double> x;
                juce::AudioBuffer<float> buffer(2, blockSize);
                const int blocks = static_cast<int>(1.2 * sampleRate / blockSize);
                for (int blk = 0; blk < blocks; ++blk)
                {
                    juce::MidiBuffer midi;
                    if (blk == 0 && note >= 0)
                    {
                        midi.addEvent(juce::MidiMessage::noteOn(1, note, static_cast<juce::uint8>(100)), 0);
                    }
                    buffer.clear();
                    a->processBlock(buffer, midi);
                    for (int i = 0; i < blockSize && blk >= blocks / 6; ++i)
                    {
                        x.push_back(static_cast<double>(buffer.getSample(0, i) + buffer.getSample(1, i)));
                    }
                }
                const auto power = [&](double hz)
                {
                    const double w = 2.0 * juce::MathConstants<double>::pi * hz / sampleRate, c = 2.0 * std::cos(w);
                    double s1 = 0.0, s2 = 0.0;
                    for (std::size_t i = 0; i < x.size(); ++i)
                    {
                        const double hann =
                            0.5 - 0.5 * std::cos(2.0 * juce::MathConstants<double>::pi * static_cast<double>(i) /
                                                 static_cast<double>(x.size()));
                        const double s0 = x[i] * hann + c * s1 - s2;
                        s2 = s1;
                        s1 = s0;
                    }
                    return s1 * s1 + s2 * s2 - c * s1 * s2;
                };
                double best = 0.0, at = 0.0;
                for (double cents = -150.0; cents <= 150.0; cents += 2.0)
                {
                    const double hz = around * std::pow(2.0, cents / 1200.0);
                    if (const double p = power(hz); p > best)
                    {
                        best = p;
                        at = hz;
                    }
                }
                return at;
            };
            const auto cents = [](double hz, double from)
            {
                return hz > 0.0 && from > 0.0 ? 1200.0 * std::log2(hz / from) : 9999.0;
            };
            const double e4 = 329.6276;
            const std::string dry = "vcf1.cutoff = 18000\nenv1.sustain = 1\n";

            struct Source
            {
                const char* name;
                std::string values;
            };

            const std::vector<Source> sources{
                {"VCO 1", ""},
                {"SINES", "vco1.wave = Sines\n"},
                {"ADDITIVE", "additive.on = On\nmix2.level3 = 1\nmix.vco1 = 0\n"},
                {"FM 6", "fm6.on = On\nmix2.level4 = 1\nmix.vco1 = 0\n"},
            };
            const std::string rast = "Maqam Rast";
            for (const auto& s : sources)
            {
                CHECK(write9P(sock, {"patch"}, empty + dry + s.values).empty());
                const double plain = notePitch(64, e4);
                CHECK(write9P(sock, {"scale"}, rast).empty());
                const double tuned = notePitch(64, e4);
                std::printf("scale: %-9s E4 %.2f Hz, Rast %+.1f cents\n", s.name, plain, cents(tuned, plain));
                CHECK(std::fabs(cents(plain, e4)) < 6.0 && std::fabs(cents(tuned, plain) + 49.0) < 4.5);
            }
            // whole instruments: the RESONATOR, a filtered and a breath sound
            for (const char* name : {"Marimba (resonator)", "Flute", "Santur"})
            {
                std::string text = empty, cables;
                for (const auto& ins : lmw::instruments::builtIn())
                {
                    if (ins.name == name)
                    {
                        for (const auto& [id, value] : ins.values)
                        {
                            text += id + " = " + value + "\n";
                        }
                        cables = ins.cables;
                    }
                }
                for (auto& c : cables)
                {
                    c = c == ';' ? '\n' : c;
                }
                CHECK(write9P(sock, {"patch"}, text + "\n[cables]\n" + cables + "\n").empty());
                const double plain = notePitch(76, 2.0 * e4);
                CHECK(write9P(sock, {"scale"}, rast).empty());
                const double tuned = notePitch(76, 2.0 * e4);
                std::printf("scale: %-20s E5 %.2f Hz, Rast %+.1f cents\n", name, plain, cents(tuned, plain));
                CHECK(std::fabs(cents(tuned, plain) + 49.0) < 8.5);
            }
            // Root D: E is the second step (a whole tone of 204); A4 = 415 moves all, with the scale off too
            CHECK(write9P(sock, {"patch"}, empty + dry).empty());
            const double plain = notePitch(64, e4);
            CHECK(write9P(sock, {"scale"}, rast + "\nroot D").empty());
            CHECK(std::fabs(cents(notePitch(64, e4), plain) - 4.0) < 2.5);
            CHECK(write9P(sock, {"scale"}, "off\na4 415").empty());
            const double low = notePitch(64, e4);
            std::printf("scale: A4 = 415 Hz: %+.1f cents\n", cents(low, plain));
            CHECK(std::fabs(cents(low, plain) + 101.3) < 2.5);
            // the pitch socket of STEPS: VCO 1 from steps1.pitch, a STEPS track on E4
            CHECK(write9P(sock, {"patch"}, empty + dry).empty() && write9P(sock, {"scale"}, rast).empty());
            CHECK(write9P(sock, {"cables"}, "vco1.pitch=steps1.pitch").empty() &&
                  write9P(sock, {"steps"}, "t1 = E4/1").empty() && write9P(sock, {"steps"}, "run").empty());
            const double socket = notePitch(-1, e4);
            std::printf("scale: steps1.pitch E4 %+.1f cents\n", cents(socket, plain));
            CHECK(std::fabs(cents(socket, plain) + 49.0) < 4.5);
            CHECK(write9P(sock, {"steps"}, "stop").empty() && write9P(sock, {"steps"}, "clear").empty() &&
                  write9P(sock, {"cables"}, "clear").empty());
            // patch, state, undo
            CHECK(write9P(sock, {"scale"}, "Slendro").empty() && write9P(sock, {"scale"}, "a4 442").empty());
            const auto scale = read9P(sock, {"scale"}), patch = read9P(sock, {"patch"});
            CHECK(scale.rfind("on\nroot F#\na4 442\nname = Slendro\nkeys = by scale\nscl = ", 0) == 0 &&
                  patch.find("\n[scale]\nname = Slendro\n") != std::string::npos);
            juce::MemoryBlock kept;
            a->getStateInformation(kept);
            CHECK(write9P(sock, {"undo"}, "").empty() &&
                  read9P(sock, {"scale"}).rfind("on\nroot F#\na4 440\n", 0) == 0);
            CHECK(write9P(sock, {"undo"}, "").empty() &&
                  read9P(sock, {"scale"}).find("name = Maqam Rast") != std::string::npos);
            CHECK(write9P(sock, {"patch"}, empty).empty() && read9P(sock, {"scale"}) == "off\nroot C\na4 440\n");
            CHECK(read9P(sock, {"patch"}).find("[scale]") == std::string::npos);
            a->setStateInformation(kept.getData(), static_cast<int>(kept.getSize()));
            juce::MessageManager::getInstance()->runDispatchLoopUntil(50);
            CHECK(read9P(sock, {"scale"}) == scale);
            CHECK(write9P(sock, {"patch"}, empty).empty() && write9P(sock, {"patch"}, patch).empty() &&
                  read9P(sock, {"scale"}) == scale);
            // a Scala file as it is; bad ones change nothing; a patch with a bad scale loads, and says so
            CHECK(write9P(sock, {"scale"}, "! five.scl\nMy five\n 5\n!\n 200.0\n 400.0\n 3/2\n 900.\n 2/1\n").empty() &&
                  read9P(sock, {"scale"}).find("name = My five\n") != std::string::npos);
            CHECK(!write9P(sock, {"scale"}, "root H").empty() && !write9P(sock, {"scale"}, "a4 900").empty() &&
                  !write9P(sock, {"scale"}, "Kazoo").empty() &&
                  read9P(sock, {"scale"}).find("name = My five\n") != std::string::npos);
            CHECK(write9P(sock, {"patch"}, empty + "\n[scale]\nname = Bad\nscl = Bad\nscl = 2\nscl = x\n")
                          .find("equal temperament") != std::string::npos &&
                  read9P(sock, {"scale"}) == "off\nroot C\na4 440\n");
            CHECK(write9P(sock, {"patch"}, empty).empty());
        }

        // 4h-1b. T-S5.33-layer: LAYER over 9P. Off by default; a preset adds a second sound; Off again is bit-identical
        // to no layer; Split low leaves a note above the split key to the main sound alone (bit-identical); copy, swap
        // and undo; a patch file keeps the layer.
        {
            const auto renderNote = [&](int note)
            {
                a->releaseResources();
                a->prepareToPlay(sampleRate, blockSize);
                std::vector<float> out;
                juce::AudioBuffer<float> buffer(2, blockSize);
                for (int blk = 0; blk < 40; ++blk)
                {
                    juce::MidiBuffer midi;
                    if (blk == 0)
                    {
                        midi.addEvent(juce::MidiMessage::noteOn(1, note, static_cast<juce::uint8>(100)), 0);
                    }
                    if (blk == 30)
                    {
                        midi.addEvent(juce::MidiMessage::noteOff(1, note), 0);
                    }
                    buffer.clear();
                    a->processBlock(buffer, midi);
                    for (int i = 0; i < blockSize; ++i)
                    {
                        out.push_back(buffer.getSample(0, i));
                    }
                }
                return out;
            };
            CHECK(write9P(sock, {"patch"}, "# LMW-Synth patch\nformat = 1\nname = Main\n\n[parameters]\n").empty());
            CHECK(read9P(sock, {"layer"}) == "off\n");
            const auto main60 = renderNote(60), main72 = renderNote(72), main48 = renderNote(48);
            CHECK(write9P(sock, {"layer"}, "Flute").empty() && read9P(sock, {"layer"}) == "Flute\n");
            const auto layered = renderNote(60);
            const double r0 = rms(main60, 0, main60.size()), r1 = rms(layered, 0, layered.size());
            std::printf("layer: main alone rms %.4f, with the Flute layer %.4f\n", r0, r1);
            std::vector<float> diff(layered.size());
            for (std::size_t i = 0; i < diff.size(); ++i)
            {
                diff[i] = layered[i] - main60[i];
            }
            std::printf("layer: its own part rms %.4f\n", rms(diff, 0, diff.size()));
            CHECK(rms(diff, 0, diff.size()) > 0.005);  // the layer adds a sound of its own
            CHECK(write9P(sock, {"layer"}, "off").empty());
            // (Two renders of the same note are not sample-identical: the oscillators run freely. So: the loudness.)
            const auto sameLoudness = [&](const std::vector<float>& x, const std::vector<float>& ref)
            {
                const double rx = rms(x, 0, x.size()), rr = rms(ref, 0, ref.size());
                return std::fabs(rx - rr) <= 0.02 * rr;
            };
            CHECK(sameLoudness(renderNote(60), main60));  // Off: as without a layer
            CHECK(write9P(sock, {"layer"}, "Flute").empty());
            CHECK(write9P(sock, {"layer"}, "Kazoo").find("no instrument preset") != std::string::npos);
            CHECK(write9P(sock, {"params", "layer", "mode"}, "Split low").empty() &&
                  write9P(sock, {"params", "layer", "split"}, "C4").empty());
            CHECK(sameLoudness(renderNote(72), main72));  // above the split key: the main sound alone
            {
                const auto low = renderNote(48);
                CHECK(!sameLoudness(low, main48) && rms(low, 0, low.size()) > 0.001);
            }  // below: the layer alone
            CHECK(write9P(sock, {"params", "layer", "mode"}, "Layer").empty());
            const auto patchText = read9P(sock, {"patch"});
            CHECK(patchText.find("\n[layer]\nname = Flute\n") != std::string::npos &&
                  patchText.find("\n[layer cables]\n") != std::string::npos);
            CHECK(write9P(sock, {"layer"}, "swap").empty());
            CHECK(read9P(sock, {"layer"}) == "Main\n" &&
                  read9P(sock, {"patch"}).find("name = Flute\n") != std::string::npos);
            CHECK(write9P(sock, {"undo"}, "").empty() && read9P(sock, {"layer"}) == "Flute\n");  // the swap undone
            CHECK(write9P(sock, {"layer"}, "copy").empty() && read9P(sock, {"layer"}) == "Main\n");
            CHECK(write9P(sock, {"layer"}, "off").empty() && read9P(sock, {"layer"}) == "off\n");
            CHECK(write9P(sock, {"patch"}, patchText).empty() &&
                  read9P(sock, {"layer"}) == "Flute\n");  // from a patch file
            CHECK(write9P(sock, {"layer"}, "off").empty());
        }

        // 4h-1b2. T-S6.38-synth2: editing the LAYER as Synth 2 keeps what you hear — a held note goes on at the same
        // loudness when Synth 2 is entered and left (Layer with Level 70 %, and Split low: the layer alone); /layer
        // and the patch file stay in the true order while editing; undo across entering.
        {
            const auto heldNote = [&](int note, const std::function<void(int)>& at)
            {
                a->releaseResources();
                a->prepareToPlay(sampleRate, blockSize);
                std::vector<float> out;
                juce::AudioBuffer<float> buffer(2, blockSize);
                for (int blk = 0; blk < 48; ++blk)
                {
                    if (at)
                    {
                        at(blk);
                    }
                    juce::MidiBuffer midi;
                    if (blk == 0)
                    {
                        midi.addEvent(juce::MidiMessage::noteOn(1, note, static_cast<juce::uint8>(100)), 0);
                    }
                    buffer.clear();
                    a->processBlock(buffer, midi);
                    for (int i = 0; i < blockSize; ++i)
                    {
                        out.push_back(buffer.getSample(0, i));
                    }
                }
                juce::MidiBuffer off;
                off.addEvent(juce::MidiMessage::allNotesOff(1), 0);
                juce::AudioBuffer<float> buffer2(2, blockSize);
                for (int blk = 0; blk < 40; ++blk)
                {
                    a->processBlock(buffer2, off);
                    off.clear();
                }
                return out;
            };
            const auto segment = [&](const std::vector<float>& x, int from, int to)
            {
                return rms(x, static_cast<std::size_t>(from * blockSize), static_cast<std::size_t>(to * blockSize));
            };
            CHECK(write9P(sock, {"patch"}, "# LMW-Synth patch\nformat = 1\nname = Main\n\n[parameters]\n").empty());
            CHECK(write9P(sock, {"layer"}, "edit").find("Synth 2 sound first") != std::string::npos);  // none yet
            CHECK(write9P(sock, {"layer"}, "Flute").empty());
            for (const char* mode : {"Layer", "Split low"})
            {
                CHECK(write9P(sock, {"params", "layer", "mode"}, mode).empty());
                const int note = std::string(mode) == "Layer" ? 60 : 48;
                const auto ref = heldNote(note, {});
                const auto edited = heldNote(note,
                                             [&](int blk)
                                             {
                                                 if (blk == 16)
                                                 {
                                                     CHECK(write9P(sock, {"layer"}, "edit").empty());
                                                 }
                                                 if (blk == 32)
                                                 {
                                                     CHECK(write9P(sock, {"layer"}, "back").empty());
                                                 }
                                             });
                for (const auto [from, to] : {std::pair{18, 30}, std::pair{34, 46}})
                {
                    const double r = segment(ref, from, to), e = segment(edited, from, to);
                    std::printf("synth2 %s: blocks %d-%d rms %.4f, entering / leaving Synth 2 %.4f\n", mode, from, to,
                                r, e);
                    CHECK(r > 0.001 && std::fabs(e - r) <= 0.02 * r);
                }
            }
            CHECK(write9P(sock, {"params", "layer", "mode"}, "Layer").empty());
            CHECK(write9P(sock, {"layer"}, "edit").empty());
            CHECK(read9P(sock, {"layer"}) == "Flute\nediting Synth 2\n");
            const auto text = read9P(sock, {"patch"});  // the true order: Main first, Flute the layer
            CHECK(text.find("\nname = Main\n") != std::string::npos &&
                  text.find("\n[layer]\nname = Flute\n") != std::string::npos);
            CHECK(write9P(sock, {"undo"}, "").empty() && read9P(sock, {"layer"}) == "Flute\n");  // entering undone
            CHECK(write9P(sock, {"redo"}, "").empty() && read9P(sock, {"layer"}) == "Flute\nediting Synth 2\n");
            CHECK(write9P(sock, {"layer"}, "off").empty() && read9P(sock, {"layer"}) == "off\n");  // leaves first
            CHECK(read9P(sock, {"patch"}).find("\nname = Main\n") != std::string::npos);
        }

        // 4h-1c. T-S5.35-seq: SEQ over 9P — Run plays the pattern with no MIDI (the plugin's own clock: this host has
        // no transport), /seq names the step; Stop releases the note (silent after the release); presets apply.
        {
            CHECK(write9P(sock, {"patch"}, "# LMW-Synth patch\nformat = 1\nname = Seq\n\n[parameters]\n").empty());
            CHECK(read9P(sock, {"seq"}) == "stopped\n");
            const auto renderBlocks = [&](int blocks)
            {
                std::vector<float> out;
                juce::AudioBuffer<float> buffer(2, blockSize);
                for (int blk = 0; blk < blocks; ++blk)
                {
                    juce::MidiBuffer none;
                    buffer.clear();
                    a->processBlock(buffer, none);
                    for (int i = 0; i < blockSize; ++i)
                    {
                        out.push_back(buffer.getSample(0, i));
                    }
                }
                return out;
            };
            a->releaseResources();
            a->prepareToPlay(sampleRate, blockSize);
            CHECK(rms(renderBlocks(20), 0, 20 * blockSize) < 1e-6);  // nothing without Run
            CHECK(write9P(sock, {"seq"}, "run").empty());
            const auto played = renderBlocks(94);  // 1 s: 8 steps at 120 BPM, 1/16
            const auto state = read9P(sock, {"seq"});
            std::printf("seq: rms %.4f, %s", rms(played, 0, played.size()), state.c_str());
            CHECK(rms(played, 0, played.size()) > 0.01 && state.rfind("running step ", 0) == 0);
            CHECK(state.find("\nseq2 off\n") != std::string::npos);
            // T-S5.36-seq2: SEQ 2 side by side (on), then chained after SEQ 1 (16 + 4 steps).
            CHECK(write9P(sock, {"params", "seq2", "on"}, "On").empty());
            renderBlocks(12);
            const auto both = read9P(sock, {"seq"});
            std::printf("seq with seq2: %s", both.c_str());
            CHECK(both.find("\nseq2 step ") != std::string::npos);
            CHECK(write9P(sock, {"params", "seq2", "chain"}, "Chain").empty() &&
                  write9P(sock, {"params", "seq2", "length"}, "4").empty());
            CHECK(write9P(sock, {"seq"}, "stop").empty());
            renderBlocks(1);  // stopped (a block), then from step 1
            CHECK(write9P(sock, {"seq"}, "run").empty());
            renderBlocks(94 * 2 + 20);  // 2.2 s: 17.6 steps, into SEQ 2's part
            const auto chained = read9P(sock, {"seq"});
            std::printf("chained: %s", chained.c_str());
            CHECK(chained.find("(chained)") != std::string::npos &&
                  chained.find("running (waiting)") != std::string::npos &&
                  chained.find("seq2 step ") != std::string::npos);  // SEQ 1 waits while SEQ 2's part plays
            CHECK(write9P(sock, {"params", "seq2", "on"}, "Off").empty() &&
                  write9P(sock, {"params", "seq2", "chain"}, "Off").empty());
            CHECK(write9P(sock, {"seq"}, "stop").empty() && read9P(sock, {"seq"}) == "stopped\n");
            renderBlocks(2);
            const auto after = renderBlocks(94);                       // the release (0.3 s) is over
            CHECK(rms(after, after.size() / 2, after.size()) < 1e-4);  // no note left hanging
            CHECK(write9P(sock, {"seq"}, "jump").find("run, stop") != std::string::npos);
            CHECK(write9P(sock, {"params", "seq", "note1"}, "D#2").empty() &&
                  read9P(sock, {"params", "seq", "note1"}) == "D#2\n");
            CHECK(write9P(sock, {"params", "seq", "gate2"}, "Tie").empty() &&
                  read9P(sock, {"params", "seq", "gate2"}) == "Tie\n");
        }

        // 4h-1c2. T-S5.49-host: STEPS over 9P — the pattern written, read back, in the patch file and undo; Run plays
        // it without MIDI (no host transport: its own clock), /steps names each track's step; a cable from
        // steps1.pitch; Stop leaves no note; errors.
        {
            CHECK(write9P(sock, {"patch"}, "# LMW-Synth patch\nformat = 1\nname = Steps\n\n[parameters]\n").empty());
            const auto renderBlocks = [&](int blocks)
            {
                std::vector<float> out;
                juce::AudioBuffer<float> buffer(2, blockSize);
                for (int blk = 0; blk < blocks; ++blk)
                {
                    juce::MidiBuffer none;
                    buffer.clear();
                    a->processBlock(buffer, none);
                    for (int i = 0; i < blockSize; ++i)
                    {
                        out.push_back(buffer.getSample(0, i));
                    }
                }
                return out;
            };
            a->releaseResources();
            a->prepareToPlay(sampleRate, blockSize);
            CHECK(read9P(sock, {"steps"}) == "stopped\nt1 =\nt2 =\nt3 =\nt4 =\n");
            CHECK(write9P(sock, {"steps"}, "t1 = C4/8@100 E4+G4/16 -/16 C#3/8.~\nt3 = A2/4%90^0.5").empty());
            const auto pattern = read9P(sock, {"steps"});
            std::printf("steps: %s", pattern.c_str());
            CHECK(pattern == "stopped\nt1 = C4/8 E4+G4/16 -/16 C#3/8.~\nt2 =\nt3 = A2/4%90^0.5\nt4 =\n");
            const auto patchNow = read9P(sock, {"patch"});
            CHECK(patchNow.find("\n[steps]\nt1 = C4/8 E4+G4/16 -/16 C#3/8.~\n") != std::string::npos);
            CHECK(write9P(sock, {"steps"}, "t5 = C4/8").find("t1 to t4") != std::string::npos);
            CHECK(write9P(sock, {"steps"}, "t1 = C4/7").find("duration") != std::string::npos);
            CHECK(write9P(sock, {"steps"}, "jump").find("run, stop") != std::string::npos);
            CHECK(rms(renderBlocks(20), 0, 20 * blockSize) < 1e-6);  // nothing without Run
            CHECK(write9P(sock, {"steps"}, "run").empty());
            const auto played = renderBlocks(94);  // 1 s
            const auto state = read9P(sock, {"steps"});
            std::printf("steps run: rms %.4f, %s", rms(played, 0, played.size()),
                        state.substr(0, state.find('\n') + 1).c_str());
            CHECK(rms(played, 0, played.size()) > 0.01 && state.rfind("running ", 0) == 0 &&
                  state.find(" - ") != std::string::npos);
            // steps3.cv / steps1.pitch as sources: a cable is accepted (global CV outputs)
            CHECK(write9P(sock, {"cables"}, "vcf1.cutoff=steps3.cv@0.5\nvco2.pitch=steps1.pitch").empty());
            CHECK(read9P(sock, {"cables"}).find("vco2.pitch=steps1.pitch") != std::string::npos);
            renderBlocks(10);
            CHECK(write9P(sock, {"cables"}, "clear").empty());
            // Mute track 1 (track 3 plays on), then Stop: nothing left sounding.
            CHECK(write9P(sock, {"params", "steps", "mute1"}, "On").empty());
            renderBlocks(10);
            CHECK(read9P(sock, {"steps"}).rfind("running - - ", 0) == 0);
            CHECK(write9P(sock, {"params", "steps", "mute1"}, "Off").empty());
            CHECK(write9P(sock, {"steps"}, "stop").empty());
            renderBlocks(2);
            CHECK(read9P(sock, {"steps"}).rfind("stopped\n", 0) == 0);
            const auto after = renderBlocks(94);
            CHECK(rms(after, after.size() / 2, after.size()) < 1e-4);  // no note left hanging
            // steps.on: SEQ's Run starts STEPS too
            CHECK(write9P(sock, {"params", "steps", "on"}, "On").empty() && write9P(sock, {"seq"}, "run").empty());
            renderBlocks(4);
            CHECK(read9P(sock, {"steps"}).rfind("running ", 0) == 0);
            CHECK(write9P(sock, {"seq"}, "stop").empty() && write9P(sock, {"params", "steps", "on"}, "Off").empty());
            renderBlocks(2);
            // undo puts the pattern back as before the last write; clear empties it
            CHECK(write9P(sock, {"steps"}, "t2 = D4/4").empty() && write9P(sock, {"undo"}, "").empty());
            CHECK(read9P(sock, {"steps"}).find("\nt2 =\n") != std::string::npos);
            CHECK(write9P(sock, {"steps"}, "clear").empty() &&
                  read9P(sock, {"steps"}) == "stopped\nt1 =\nt2 =\nt3 =\nt4 =\n");
            CHECK(read9P(sock, {"patch"}).find("[steps]") == std::string::npos);

            // T-S5.49-rec (Phase 103): step record — record 1, keys over 9P (a chord: written when all keys are up),
            // tie, rest, back; Mode Key runs only while a key is held (/preset steps: T-S5.49-tab, with the editor).
            CHECK(write9P(sock, {"steps"}, "record 5").find("record 1") != std::string::npos);
            CHECK(write9P(sock, {"steps"}, "rest").find("armed") != std::string::npos);
            CHECK(write9P(sock, {"steps"}, "record 1").empty());
            const auto keys = [&](const char* t)
            {
                CHECK(write9P(sock, {"keys"}, t).empty());
                renderBlocks(2);
            };
            keys("on 60 90");
            keys("off 60");
            keys("on 64 80\non 67 120");
            keys("off 64");
            CHECK(read9P(sock, {"steps"}).find("t1 = C4/16@90\n") != std::string::npos);  // G4 still held: not yet
            keys("off 67");
            CHECK(write9P(sock, {"steps"}, "tie").empty() && write9P(sock, {"steps"}, "rest").empty());
            keys("on 72 100");
            keys("off 72");
            CHECK(write9P(sock, {"steps"}, "back").empty());
            const auto recorded = read9P(sock, {"steps"});
            std::printf("steps record: %s", recorded.c_str());
            CHECK(recorded == "stopped\nrecord 1 after 3\nt1 = C4/16@90 E4+G4/16@120~ -/16\nt2 =\nt3 =\nt4 =\n");
            CHECK(write9P(sock, {"undo"}, "").empty() &&
                  read9P(sock, {"steps"}).find("-/16 C5/16\n") != std::string::npos);  // back undone
            // T-S5.49-live (Phase 104): Run keeps the track armed (live); a key goes to the nearest step and replaces
            // it, a second key in the same step joins as a chord; erase makes the steps passed rests; rest / tie /
            // back refused while running; the take is one undo step; Mode Key refuses record.
            CHECK(write9P(sock, {"steps"}, "t1 = C4/4 C4/4 C4/4 C4/4").empty());  // 1 beat a step (120 BPM: 0.5 s)
            CHECK(write9P(sock, {"steps"}, "run").empty());
            renderBlocks(2);
            CHECK(read9P(sock, {"steps"}).find("\nrecord 1 live\n") != std::string::npos);
            CHECK(write9P(sock, {"steps"}, "rest").find("only while stopped") != std::string::npos);
            keys("on 67 100");
            keys("on 71 110");
            keys("off 67\noff 71");
            const auto live = read9P(sock, {"steps"});
            std::printf("steps live: %s", live.c_str());
            CHECK(live.find("t1 = G4+B4/4@110 C4/4 C4/4 C4/4\n") != std::string::npos);
            CHECK(write9P(sock, {"steps"}, "erase on").empty());
            renderBlocks(100);  // about 2 beats: steps 2 and 3 passed
            CHECK(read9P(sock, {"steps"}).find("record 1 live erase") != std::string::npos);
            CHECK(write9P(sock, {"steps"}, "erase off").empty());
            const auto erased = read9P(sock, {"steps"});
            std::printf("steps erased: %s", erased.c_str());
            CHECK(erased.find("t1 = G4+B4/4@110 -/4 ") != std::string::npos);
            CHECK(write9P(sock, {"steps"}, "stop").empty());
            renderBlocks(2);
            CHECK(read9P(sock, {"steps"}).find("record 1 after") !=
                  std::string::npos);                    // still armed, step record again
            CHECK(write9P(sock, {"undo"}, "").empty());  // the whole take
            CHECK(read9P(sock, {"steps"}).find("t1 = C4/4 C4/4 C4/4 C4/4\n") != std::string::npos);
            CHECK(write9P(sock, {"steps"}, "erase on").find("live") != std::string::npos);
            CHECK(write9P(sock, {"steps"}, "record 2").empty() && write9P(sock, {"steps"}, "record off").empty());
            CHECK(read9P(sock, {"steps"}).find("record") == std::string::npos);
            // Mode Key (S5.49 G): with Run, STEPS plays only while a key is held
            CHECK(write9P(sock, {"params", "steps", "mode"}, "Key").empty() && write9P(sock, {"steps"}, "run").empty());
            renderBlocks(4);
            CHECK(read9P(sock, {"steps"}).rfind("stopped\n", 0) == 0);
            CHECK(write9P(sock, {"keys"}, "on 62").empty());
            renderBlocks(4);
            CHECK(read9P(sock, {"steps"}).rfind("running ", 0) == 0);
            CHECK(write9P(sock, {"steps"}, "record 1").find("Mode Key") != std::string::npos);  // 104-H
            CHECK(write9P(sock, {"keys"}, "off 62").empty());
            renderBlocks(4);
            CHECK(read9P(sock, {"steps"}).rfind("stopped\n", 0) == 0);
            CHECK(write9P(sock, {"steps"}, "stop").empty() &&
                  write9P(sock, {"params", "steps", "mode"}, "Free").empty());
            CHECK(write9P(sock, {"steps"}, "clear").empty());
        }

        // 4h-1d. T-S5.37-player: /player — a small MIDI file (built here, in HOME), loaded, played without MIDI input,
        // stopped (silent after the release), refused when not a MIDI file.
        {
            const auto be = [](std::uint32_t v, int n)
            {
                std::string r;
                for (int i = n - 1; i >= 0; --i)
                {
                    r += static_cast<char>((v >> (8 * i)) & 0xFF);
                }
                return r;
            };
            std::string body;
            for (int k = 0; k < 8; ++k)
            {  // eight quarter notes C4 D4 ... at 120 BPM: 4 s
                body += std::string(1, '\0') +
                        std::string{static_cast<char>(0x90), static_cast<char>(60 + 2 * k), static_cast<char>(100)};
                body += std::string{static_cast<char>(0x83), static_cast<char>(0x60), static_cast<char>(0x80),
                                    static_cast<char>(60 + 2 * k), static_cast<char>(0)};
            }
            body += std::string(1, '\0') + "\xFF\x2F" + std::string(1, '\0');
            const auto file =
                juce::File::getSpecialLocation(juce::File::userHomeDirectory).getChildFile("lmw-host-test.mid");
            const std::string midi = std::string("MThd") + be(6, 4) + be(0, 2) + be(1, 2) + be(480, 2) + "MTrk" +
                                     be(static_cast<std::uint32_t>(body.size()), 4) + body;
            CHECK(file.replaceWithData(midi.data(), midi.size()));
            CHECK(read9P(sock, {"player"}) == "no file\n");
            CHECK(write9P(sock, {"player"}, "play").find("no file") != std::string::npos);
            CHECK(write9P(sock, {"player"}, "load " + file.getFullPathName().toStdString()).empty());
            CHECK(read9P(sock, {"player"}) == "stopped lmw-host-test\n");
            a->releaseResources();
            a->prepareToPlay(sampleRate, blockSize);
            const auto renderPlayer = [&](int blocks)
            {
                std::vector<float> out;
                juce::AudioBuffer<float> buffer(2, blockSize);
                for (int blk = 0; blk < blocks; ++blk)
                {
                    juce::MidiBuffer none;
                    buffer.clear();
                    a->processBlock(buffer, none);
                    for (int i = 0; i < blockSize; ++i)
                    {
                        out.push_back(buffer.getSample(0, i));
                    }
                }
                return out;
            };
            CHECK(write9P(sock, {"player"}, "play").empty());
            const auto played = renderPlayer(94);
            const auto state = read9P(sock, {"player"});
            std::printf("player: rms %.4f, %s", rms(played, 0, played.size()), state.c_str());
            CHECK(rms(played, 0, played.size()) > 0.01 && state.rfind("playing 0:01 / 0:04 lmw-host-test", 0) == 0);
            CHECK(write9P(sock, {"player"}, "stop").empty() && read9P(sock, {"player"}) == "stopped lmw-host-test\n");
            renderPlayer(2);
            const auto after = renderPlayer(94);
            CHECK(rms(after, after.size() / 2, after.size()) < 1e-4);  // every note released
            CHECK(write9P(sock, {"player"}, "loop on").empty() && read9P(sock, {"params", "player", "loop"}) == "On\n");
            CHECK(write9P(sock, {"player"}, "loop off").empty());
            CHECK(read9P(sock, {"patch"}).find("\nplayer_file = " + file.getFullPathName().toStdString() + "\n") !=
                  std::string::npos);
            const auto bad =
                juce::File::getSpecialLocation(juce::File::userHomeDirectory).getChildFile("lmw-host-test.txt");
            CHECK(bad.replaceWithText("not midi"));
            CHECK(write9P(sock, {"player"}, "load " + bad.getFullPathName().toStdString()).find("Not a MIDI file") !=
                  std::string::npos);
            CHECK(write9P(sock, {"patch"}, "# LMW-Synth patch\nformat = 1\nname = x\n\n[parameters]\n").empty() &&
                  read9P(sock, {"player"}) == "no file\n");  // a patch without a file unloads it
            file.deleteFile();
            bad.deleteFile();

            // T-S5.45-record: Rec arms, the first MIDI note starts the take, Stop makes it the PLAYER's song (not
            // saved, in a recovery file), save writes a .mid and makes it the player file; the recovery file is gone
            // then.
            const auto renderMidi = [&](int blocks, int noteOnAt, int noteOffAt)
            {
                juce::AudioBuffer<float> buffer(2, blockSize);
                for (int blk = 0; blk < blocks; ++blk)
                {
                    juce::MidiBuffer midi;
                    if (blk == noteOnAt)
                    {
                        midi.addEvent(juce::MidiMessage::noteOn(1, 64, static_cast<juce::uint8>(100)), 10);
                    }
                    if (blk == noteOffAt)
                    {
                        midi.addEvent(juce::MidiMessage::noteOff(1, 64), 10);
                    }
                    buffer.clear();
                    a->processBlock(buffer, midi);
                }
            };
            CHECK(write9P(sock, {"player"}, "record").empty());
            renderMidi(2, -1, -1);
            CHECK(read9P(sock, {"player"}) == "armed\n");
            renderMidi(60, 5, 50);  // the note from block 5 to 50
            const auto recording = read9P(sock, {"player"});
            CHECK(recording.rfind("recording 0:0", 0) == 0);
            CHECK(write9P(sock, {"player"}, "stop").empty());
            renderMidi(2, -1, -1);
            const auto taken = read9P(sock, {"player"});
            std::printf("record: %s -> %s", recording.c_str(), taken.c_str());
            CHECK(taken == "stopped take (not saved)\n");
#if JUCE_MAC
            const auto recoveryDir = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
                                         .getChildFile("Application Support/LMW-Synth/recovery");
#else
            const auto recoveryDir = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
                                         .getChildFile("LMW-Synth/recovery");
#endif  // as LMWSynthProcessor::recoveryFolder
            CHECK(recoveryDir.getNumberOfChildFiles(juce::File::findFiles, "take-*.mid") == 1);
            CHECK(write9P(sock, {"player"}, "quantise 1/16").empty() &&
                  read9P(sock, {"player"}) == "stopped take (not saved)\n");
            const auto saved =
                juce::File::getSpecialLocation(juce::File::userHomeDirectory).getChildFile("lmw-host-take.mid");
            CHECK(write9P(sock, {"player"}, "save " + saved.getFullPathName().toStdString()).empty());
            CHECK(read9P(sock, {"player"}) == "stopped lmw-host-take\n");
            CHECK(read9P(sock, {"patch"}).find("\nplayer_file = " + saved.getFullPathName().toStdString() + "\n") !=
                  std::string::npos);
            {
                juce::MemoryBlock data;
                CHECK(saved.loadFileAsData(data));
                const auto back =
                    lmw::dsp::readMidiFile(std::string(static_cast<const char*>(data.getData()), data.getSize()));
                CHECK(back && back->notes == 1 && back->events.size() == 2 && back->events[0].note == 64);
                if (back && back->events.size() == 2)
                {
                    CHECK(std::fabs(back->events[1].time - 45.0 * blockSize / sampleRate) < 0.01);  // 45 blocks long
                }
            }
            CHECK(recoveryDir.getNumberOfChildFiles(juce::File::findFiles, "take-*.mid") == 0);
            CHECK(write9P(sock, {"player"}, "bogus").find("record") != std::string::npos);
            CHECK(write9P(sock, {"patch"}, "# LMW-Synth patch\nformat = 1\nname = x\n\n[parameters]\n").empty());
            saved.deleteFile();
        }

        // 4h-1e. T-S5.39-drums: a snare on MIDI channel 10 sounds although no synth note plays (and no synth voice
        // starts); /drums reads and writes the pattern; with Run and On the pattern plays (louder than without).
        {
            CHECK(write9P(sock, {"patch"}, "# LMW-Synth patch\nformat = 1\nname = Drums\n\n[parameters]\n").empty());
            CHECK(read9P(sock, {"drums"}).rfind("off\nstopped\nt1 = ................\n", 0) ==
                  0);  // S5.41: the Run line
            a->releaseResources();
            a->prepareToPlay(sampleRate, blockSize);
            const auto renderMidi = [&](int blocks, bool snare)
            {
                std::vector<float> out;
                juce::AudioBuffer<float> buffer(2, blockSize);
                for (int blk = 0; blk < blocks; ++blk)
                {
                    juce::MidiBuffer midi;
                    if (snare && blk == 0)
                    {
                        midi.addEvent(juce::MidiMessage::noteOn(10, 38, static_cast<juce::uint8>(110)), 100);
                    }
                    buffer.clear();
                    a->processBlock(buffer, midi);
                    for (int i = 0; i < blockSize; ++i)
                    {
                        out.push_back(buffer.getSample(0, i));
                    }
                }
                return out;
            };
            const auto hit = renderMidi(20, true);
            std::printf("drums: channel 10 snare rms %.4f\n", rms(hit, 0, hit.size()));
            CHECK(rms(hit, 0, hit.size()) > 0.005 && rms(hit, 0, 100) == 0.0);  // from its sample, not before
            CHECK(write9P(sock, {"drums"}, "t1 = x...x...x...x...\nt2 = ....X.......X...\nt3 = xoxoxoxoxoxoxoxo")
                      .empty());
            CHECK(read9P(sock, {"drums"}).find("\nt2 = ....X.......X...\n") != std::string::npos);
            CHECK(write9P(sock, {"drums"}, "x").find("drums: run, stop, toggle, on, off") != std::string::npos);
            CHECK(read9P(sock, {"patch"}).find("\n[drums]\nt1 = x...x...x...x...\n") != std::string::npos);
            for (int k = 1; k <= 16; ++k)
            {
                CHECK(write9P(sock, {"params", "seq", "gate" + std::to_string(k)}, "Off").empty());  // SEQ silent
            }
            // T-S5.41-drumsrun: SEQ's Run no longer starts the drums (On or not); /drums run does, switches On on,
            // and leaves SEQ stopped (no synth notes); stop, toggle; Key start arms until a note is played.
            CHECK(write9P(sock, {"drums"}, "on").empty());
            CHECK(write9P(sock, {"seq"}, "run").empty());
            const auto seqRun = renderMidi(94, false);
            CHECK(write9P(sock, {"seq"}, "stop").empty() && write9P(sock, {"drums"}, "off").empty());
            CHECK(write9P(sock, {"drums"}, "run").empty());
            CHECK(read9P(sock, {"drums"}).rfind("on\nrunning\n", 0) == 0);  // Run switched On on
            CHECK(read9P(sock, {"seq"}) == "stopped\n");
            const auto drumRun = renderMidi(94, false);
            CHECK(write9P(sock, {"drums"}, "stop").empty() && read9P(sock, {"drums"}).rfind("on\nstopped\n", 0) == 0);
            CHECK(write9P(sock, {"drums"}, "toggle").empty() && read9P(sock, {"drums"}).rfind("on\nrunning\n", 0) == 0);
            CHECK(write9P(sock, {"drums"}, "toggle").empty() && read9P(sock, {"drums"}).rfind("on\nstopped\n", 0) == 0);
            std::printf("drums: SEQ Run rms %.5f, DRUMS Run %.4f\n", rms(seqRun, 0, seqRun.size()),
                        rms(drumRun, 0, drumRun.size()));
            CHECK(rms(seqRun, 0, seqRun.size()) < 1e-4 && rms(drumRun, 0, drumRun.size()) > 0.01);
            CHECK(write9P(sock, {"params", "drums", "keystart"}, "On").empty());
            CHECK(write9P(sock, {"drums"}, "run").empty() && read9P(sock, {"drums"}).rfind("on\narmed\n", 0) == 0);
            renderMidi(200, false);  // the last hits ring out
            const auto armed = renderMidi(20, false);
            std::printf("drums: armed rms %.6f\n", rms(armed, 0, armed.size()));
            CHECK(rms(armed, 0, armed.size()) < 1e-4);
            CHECK(read9P(sock, {"drums"}).rfind("on\narmed\n", 0) == 0);
            {
                juce::AudioBuffer<float> buffer(2, blockSize);
                juce::MidiBuffer midi;
                midi.addEvent(juce::MidiMessage::noteOn(1, 60, static_cast<juce::uint8>(100)), 200);
                buffer.clear();
                a->processBlock(buffer, midi);
                juce::MidiBuffer off;
                off.addEvent(juce::MidiMessage::noteOff(1, 60), 0);
                buffer.clear();
                a->processBlock(buffer, off);
            }
            CHECK(read9P(sock, {"drums"}).rfind("on\nrunning\n", 0) == 0);  // the note started them
            CHECK(write9P(sock, {"drums"}, "stop").empty() && write9P(sock, {"drums"}, "off").empty());
            CHECK(write9P(sock, {"params", "drums", "keystart"}, "Off").empty());
            // The PLAYER: a file with only drum hits (channel 10) plays them on DRUMS.
            const auto be = [](std::uint32_t v, int n)
            {
                std::string r;
                for (int i = n - 1; i >= 0; --i)
                {
                    r += static_cast<char>((v >> (8 * i)) & 0xFF);
                }
                return r;
            };
            std::string body;
            for (int k = 0; k < 4; ++k)
            {
                body += std::string{static_cast<char>(k == 0 ? 0 : 0x83), static_cast<char>(k == 0 ? 0 : 0x60)}.substr(
                            k == 0 ? 1 : 0) +
                        std::string{static_cast<char>(0x99), static_cast<char>(36), static_cast<char>(100)};
            }
            body += std::string(1, '\0') + "\xFF\x2F" + std::string(1, '\0');
            const auto file =
                juce::File::getSpecialLocation(juce::File::userHomeDirectory).getChildFile("lmw-drums-test.mid");
            const std::string midi = std::string("MThd") + be(6, 4) + be(0, 2) + be(1, 2) + be(480, 2) + "MTrk" +
                                     be(static_cast<std::uint32_t>(body.size()), 4) + body;
            CHECK(file.replaceWithData(midi.data(), midi.size()));
            CHECK(write9P(sock, {"player"}, "load " + file.getFullPathName().toStdString()).empty() &&
                  write9P(sock, {"player"}, "play").empty());
            const auto fromFile = renderMidi(94, false);
            std::printf("drums: the PLAYER's kicks rms %.4f\n", rms(fromFile, 0, fromFile.size()));
            CHECK(rms(fromFile, 0, fromFile.size()) > 0.005);
            CHECK(write9P(sock, {"player"}, "stop").empty());
            file.deleteFile();
        }

        // 4h-2. Spec S7.20 (was S7.16): perceptual loudness. Each instrument loaded as a patch (missing parameters:
        // their defaults); three notes at 1/4, 1/2 and 3/4 of its playing range, each held 2.5 s at velocity 100
        // through the whole plugin, effects included; K-weighted (BS.1770), the loudest 400 ms window, power-averaged
        // over the three; in dB against String section, within +-2 dB. The old measure (plain RMS, loudest 50 ms of C4)
        // printed beside.
        {
            struct Level
            {
                double old = -999.0, now = -999.0;
            };

            const auto patchTextOf = [](const lmw::instruments::Instrument& ins)
            {
                std::string text =
                    "# LMW-Synth patch\nformat = 1\nstate_version = 6\nname = " + ins.name + "\n\n[parameters]\n";
                for (const auto& [id, value] : ins.values)
                {
                    text += id + " = " + value + "\n";
                }
                text += "\n[cables]\n";
                std::string c = ins.cables;
                for (std::size_t at = 0; !c.empty();)
                {
                    at = c.find(';');
                    text += c.substr(0, at) + "\n";
                    c = at == std::string::npos ? std::string() : c.substr(at + 1);
                }
                text += "\n[notes]\n";
                return text;
            };
            auto loudness = [&](const lmw::instruments::Instrument& ins)
            {
                const std::string text = patchTextOf(ins);
                Level level;
                if (const auto e = write9P(sock, {"patch"}, text); !e.empty())
                {
                    std::printf("  %s: %s\n", ins.name.c_str(), e.c_str());
                    return level;
                }
                juce::AudioBuffer<float> buffer(2, blockSize);
                const int blocks = static_cast<int>(2.5 * sampleRate / blockSize);
                // One note held 2.5 s from a fresh start; `each` sees every stereo sample.
                const auto play = [&](int note, const std::function<void(double, double)>& each)
                {
                    a->releaseResources();
                    a->prepareToPlay(sampleRate, blockSize);
                    for (int blk = 0; blk < blocks; ++blk)
                    {
                        juce::MidiBuffer midi;
                        if (blk == 0)
                        {
                            midi.addEvent(juce::MidiMessage::noteOn(1, note, static_cast<juce::uint8>(100)), 0);
                        }
                        buffer.clear();
                        a->processBlock(buffer, midi);
                        for (int i = 0; i < blockSize; ++i)
                        {
                            each(buffer.getSample(0, i), buffer.getSample(1, i));
                        }
                    }
                    juce::MidiBuffer off;
                    off.addEvent(juce::MidiMessage::noteOff(1, note), 0);
                    buffer.clear();
                    a->processBlock(buffer, off);
                };
                {  // S7.16: the loudest 50 ms (RMS, both channels) of C4
                    const int window = static_cast<int>(0.05 * sampleRate);
                    double e = 0.0, best = 0.0;
                    long count = 0;
                    play(60,
                         [&](double l, double r)
                         {
                             e += l * l + r * r;
                             if (++count == window)
                             {
                                 best = std::max(best, e / (2.0 * window));
                                 e = 0.0;
                                 count = 0;
                             }
                         });
                    level.old = 10.0 * std::log10(best + 1e-12);
                }
                double power = 0.0;
                const auto notes = lmw::instruments::loudnessNotes(lmw::instruments::rangeOf(ins.name, ins.family));
                const double window = ins.family == "Percussion" ? 0.1 : 0.4;  // S7.20: a single hit over 100 ms
                for (const int n : notes)
                {
                    lmw::dsp::loudness::Meter meter(sampleRate, window);
                    play(n,
                         [&](double l, double r)
                         {
                             meter.add(l, r);
                         });
                    power += meter.maxPower() / static_cast<double>(notes.size());
                }
                level.now = lmw::dsp::loudness::Meter::lufs(power);
                return level;
            };
            // S7.20 (user 2026-12-18): the median instrument is the reference (String section sat 4.7 dB below it).
            std::vector<std::pair<const lmw::instruments::Instrument*, Level>> levels;
            for (const auto& ins : lmw::instruments::builtIn())
            {
                levels.emplace_back(&ins, loudness(ins));
            }
            std::vector<double> sorted;
            for (const auto& [ins, l] : levels)
            {
                sorted.push_back(l.now);
            }
            std::sort(sorted.begin(), sorted.end());
            const double median = sorted.size() % 2 ? sorted[sorted.size() / 2]
                                                    : 0.5 * (sorted[sorted.size() / 2 - 1] + sorted[sorted.size() / 2]);
            double oldReference = 0.0;
            for (const auto& [ins, l] : levels)
            {
                if (ins->name == "String section")
                {
                    oldReference = l.old;
                }
            }
            std::printf("loudness: median %.1f LUFS\n", median);
            int within = 0, total = 0;
            for (const auto& [ins, l] : levels)
            {
                const double d = l.now - median, dOld = l.old - oldReference;
                double gain = 0.8;
                for (const auto& [id, value] : ins->values)
                {
                    if (id == "out.gain")
                    {
                        gain = std::atof(value.c_str());
                    }
                }
                ++total;
                if (std::fabs(d) <= 2.0)
                {
                    ++within;
                }
                const auto r = lmw::instruments::rangeOf(ins->name, ins->family);
                std::printf("  loudness %-24s %+5.1f dB (old %+5.1f) notes %d-%d  out.gain %.3f -> %.3f%s\n",
                            ins->name.c_str(), d, dOld, r.low, r.high, gain, gain * std::pow(10.0, -d / 20.0),
                            std::fabs(d) <= 2.0 ? "" : "  (outside +-2 dB)");
            }
            std::printf("loudness: %d of %d instruments within +-2 dB of the median\n", within, total);
            CHECK(within == total);
            // T-S5.51-sounds: the sounds made of several modules, through the whole plugin.
            const auto playOf = [&](const char* name, int note, double held, double total)
            {
                std::vector<float> x;
                for (const auto& ins : lmw::instruments::builtIn())
                {
                    if (ins.name != name)
                    {
                        continue;
                    }
                    CHECK(write9P(sock, {"patch"}, patchTextOf(ins)).empty());
                    a->releaseResources();
                    a->prepareToPlay(sampleRate, blockSize);
                    juce::AudioBuffer<float> buffer(2, blockSize);
                    const int blocks = static_cast<int>(total * sampleRate / blockSize);
                    const int off = static_cast<int>(held * sampleRate / blockSize);
                    for (int k = 0; k < blocks; ++k)
                    {
                        juce::MidiBuffer midi;
                        if (k == 0 || k == off)
                        {
                            midi.addEvent(k == 0 ? juce::MidiMessage::noteOn(1, note, static_cast<juce::uint8>(100))
                                                 : juce::MidiMessage::noteOff(1, note),
                                          0);
                        }
                        buffer.clear();
                        a->processBlock(buffer, midi);
                        for (int i = 0; i < blockSize; ++i)
                        {
                            x.push_back(0.5f * (buffer.getSample(0, i) + buffer.getSample(1, i)));
                        }
                    }
                }
                CHECK(!x.empty());
                return x;
            };
            const auto hz = [](int note)
            {
                return 440.0 * std::exp2((note - 69) / 12.0);
            };
            // The level (Hann window) at f in 0.17 s from t; vibrato spreads it, so the best within 1 %.
            const auto levelAt = [&](const std::vector<float>& x, double t, double f)
            {
                double best = 0;
                const std::size_t from = static_cast<std::size_t>(t * sampleRate), n = 8192;
                for (double q = 0.99; q <= 1.0101; q += 0.0025)
                {
                    double re = 0, im = 0;
                    for (std::size_t i = 0; i < n && from + i < x.size(); ++i)
                    {
                        const double w = 0.5 - 0.5 * std::cos(6.283185307 * static_cast<double>(i) / n);
                        const double p = 6.283185307 * f * q * static_cast<double>(i) / sampleRate;
                        re += w * x[from + i] * std::cos(p);
                        im += w * x[from + i] * std::sin(p);
                    }
                    best = std::max(best, 4.0 / n * std::sqrt(re * re + im * im));
                }
                return best;
            };
            for (const int note : {59, 66, 73})  // Cor anglais: the strongest harmonics near 1 kHz at every key
            {
                const auto x = playOf("Cor anglais", note, 1.0, 1.2);
                double sum = 0, weighted = 0;
                for (int h = 1; h * hz(note) < 6000; ++h)
                {
                    const double e = std::pow(levelAt(x, 0.5, h * hz(note)), 2);
                    sum += e;
                    weighted += e * h * hz(note);
                }
                std::printf("Cor anglais, key %d: centre %.0f Hz\n", note, weighted / sum);
                CHECK(weighted / sum > 700 && weighted / sum < 1400);
            }
            {  // T-S7.23-combined: an "(all)" with three engines per voice, 8 notes held: the render time of 2 s
                const auto timeOf = [&](const char* name)
                {
                    for (const auto& ins : lmw::instruments::builtIn())
                    {
                        if (ins.name != name)
                        {
                            continue;
                        }
                        CHECK(write9P(sock, {"patch"}, patchTextOf(ins)).empty());
                        a->releaseResources();
                        a->prepareToPlay(sampleRate, blockSize);
                        juce::AudioBuffer<float> buffer(2, blockSize);
                        const int blocks = static_cast<int>(2.0 * sampleRate / blockSize);
                        const auto t0 = std::chrono::steady_clock::now();
                        for (int k = 0; k < blocks; ++k)
                        {
                            juce::MidiBuffer midi;
                            if (k == 0)
                            {
                                for (const int note : {55, 59, 62, 65, 67, 71, 74, 77})
                                {
                                    midi.addEvent(juce::MidiMessage::noteOn(1, note, static_cast<juce::uint8>(100)), 0);
                                }
                            }
                            buffer.clear();
                            a->processBlock(buffer, midi);
                        }
                        return std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count() / 2.0;
                    }
                    return 1.0;
                };
                double plain = 1e9, all = 1e9;
                for (int k = 0; k < 3; ++k)
                {
                    plain = std::min(plain, timeOf("Clarinet"));
                    all = std::min(all, timeOf("Clarinet (all)"));
                }
                std::printf("Clarinet, 8 notes: %.1f %% of real time; Clarinet (all): %.1f %%\n", 100 * plain,
                            100 * all);
                CHECK(all < 0.5);  // one core: half of it at most
            }
            {  // Santur: a strike with upper harmonics that rings on after key up, then ends
                const int note = 70;
                const auto x = playOf("Santur", note, 0.3, 6.0);
                const double start = levelAt(x, 0.01, hz(note)), third = levelAt(x, 0.01, 3 * hz(note)),
                             later = levelAt(x, 1.3, hz(note));
                std::printf("Santur: %.4f, 3rd %.4f, 1 s after key up %.4f\n", start, third, later);
                CHECK(third > 0.1 * start && later > 0.03 * start && later < start);
                CHECK(rms(x, x.size() - 4800, x.size()) < 0.01 * rms(x, 0, 4800));
            }
            {  // Timpani: the partials of the kettle
                const int note = 49;
                const auto x = playOf("Timpani", note, 1.0, 1.2);
                const double one = levelAt(x, 0.1, hz(note)), fifth = levelAt(x, 0.1, 1.5 * hz(note)),
                             two = levelAt(x, 0.1, 2 * hz(note));
                std::printf("Timpani: 1 %.4f, 1.5 %.4f, 2 %.4f\n", one, fifth, two);
                CHECK(one > fifth && fifth > two && two > 0.1 * one);
            }
            {  // Ney: air between the harmonics, a strong second one
                const int note = 76;
                const auto x = playOf("Ney", note, 1.0, 1.2);
                const double one = levelAt(x, 0.1, hz(note)), two = levelAt(x, 0.1, 2 * hz(note));
                double air = 0;
                for (double r = 1.6; r < 1.91; r += 0.1)
                {
                    air = std::max(air, levelAt(x, 0.1, r * hz(note)));
                }
                std::printf("Ney: 1 %.4f, 2 %.4f, air %.4f\n", one, two, air);
                CHECK(two > 0.4 * one && air > 0.02 * one && air < 0.3 * one);
            }
            CHECK(write9P(sock, {"patch"},
                          "# LMW-Synth patch\nformat = 1\nname = Default\n\n[parameters]\n\n[cables]\n\n[notes]\n")
                      .empty());
        }

#ifdef LMW_MCP_PATH
        // 4i. lmw-mcp end to end (Spec S11, T-S11-mcp-host): the real program against this instance, in a
        //     thread while this (message) thread runs the loop; its answers and the synth's state checked.
        {
            namespace fs = std::filesystem;
            const auto dir =
                fs::temp_directory_path() / ("lmw-host-mcp-" + std::to_string(juce::Time::currentTimeMillis()));
            fs::create_directories(dir);
            {
                std::ofstream req(dir / "req.jsonl");
                req << R"({"jsonrpc":"2.0","id":1,"method":"initialize","params":{"protocolVersion":"2025-06-18","capabilities":{},"clientInfo":{"name":"host","version":"1"}}})"
                       "\n"
                    << R"({"jsonrpc":"2.0","method":"notifications/initialized"})"
                       "\n"
                    << R"({"jsonrpc":"2.0","id":2,"method":"tools/call","params":{"name":"set_parameters","arguments":{"values":{"vcf1.cutoff":777,"formant.voice":"Bass","bad.x":1}}}})"
                       "\n"
                    << R"({"jsonrpc":"2.0","id":3,"method":"tools/call","params":{"name":"set_cables","arguments":{"clear_first":true,"cables":["vcf2.cutoff=lfo1.out@0.25"]}}})"
                       "\n"
                    << R"({"jsonrpc":"2.0","id":4,"method":"tools/call","params":{"name":"apply_module_preset","arguments":{"module":"delay","name":"Slapback"}}})"
                       "\n"
                    << R"({"jsonrpc":"2.0","id":5,"method":"tools/call","params":{"name":"play","arguments":{"notes":[62],"seconds":0.2}}})"
                       "\n"
                    << R"({"jsonrpc":"2.0","id":6,"method":"tools/call","params":{"name":"name_sound","arguments":{"name":"Host MCP","notes":"from lmw-mcp"}}})"
                       "\n";
            }
            const std::string cmd = std::string("\"") + LMW_MCP_PATH + "\" \"" + sock + "\" < \"" +
                                    (dir / "req.jsonl").string() + "\" > \"" + (dir / "out.jsonl").string() +
                                    "\" 2> \"" + (dir / "err.txt").string() + "\"";
#ifdef _WIN32
            const std::string run = "\"" + cmd + "\"";  // cmd /c strips one pair of outer quotes
#else
            const std::string& run = cmd;
#endif
            std::atomic<bool> mcpDone{false};
            int code = -1;
            std::thread mcpThread(
                [&]
                {
                    code = std::system(run.c_str());
                    mcpDone = true;
                });
            for (int i = 0; i < 4000 && !mcpDone; ++i)
            {
                juce::MessageManager::getInstance()->runDispatchLoopUntil(5);
            }
            mcpThread.join();
            std::string out;
            {  // closed before the folder is removed (Windows cannot delete an open file)
                std::ifstream in(dir / "out.jsonl");
                out.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
            }
            const auto has = [&](const char* part)
            {
                return out.find(part) != std::string::npos;
            };
            CHECK(code == 0);
            CHECK(has(R"("serverInfo":{"name":"lmw-mcp")"));
            CHECK(has("vcf1.cutoff = 777") && has("formant.voice = Bass") && has("bad.x"));
            CHECK(has("vcf2.cutoff=lfo1.out@0.25") && has("delay.time = 0.09") && has("Played 62"));
            CHECK(has(R"(\"Host MCP\")") && !has(R"("isError":true)"));
            CHECK(read9P(sock, {"params", "vcf1", "cutoff"}) == "777\n" &&
                  read9P(sock, {"params", "delay", "time"}) == "0.09\n");
            const auto cablesNow = read9P(sock, {"cables"}), notesNow = read9P(sock, {"notes"});
            CHECK(cablesNow == "vcf2.cutoff=lfo1.out@0.25\n");
            CHECK(notesNow.rfind("from lmw-mcp", 0) == 0);
            if (cablesNow != "vcf2.cutoff=lfo1.out@0.25\n" || notesNow.rfind("from lmw-mcp", 0) != 0)
            {
                std::printf("  cables [%s] notes [%s]\n", cablesNow.c_str(), notesNow.c_str());
            }
            std::printf("lmw-mcp end to end: exit %d, %zu bytes of answers\n", code, out.size());
            if (failures > 0)
            {
                std::printf("%s\n", out.c_str());
            }
            std::error_code ec;
            fs::remove_all(dir, ec);  // no exception: a leftover is harmless
            CHECK(write9P(sock, {"cables"}, "clear").empty());
        }
#endif

#if defined(LMW_PYTHON) && !defined(_WIN32)
        // 4j. Spec S10.15 (T-S10.15-py9p): the Python GUI's 9P client on this instance, without a window — reads /info,
        //     writes vcf1.cutoff 1234, reads it back, puts it back, reads /presets. Skipped below Python 3.11 (S10.15
        //     F).
        {
            const std::string py = std::string("\"") + LMW_PYTHON + "\" -I -B ";
            std::fflush(stdout);  // its lines after ours
            if (std::system((py + "-c \"import sys; sys.exit(sys.version_info < (3, 11))\"").c_str()) != 0)
            {
                std::printf("python gui check: skipped (Python 3.11 or newer needed)\n");
            }
            else
            {
                const std::string cmd =
                    py + "\"" LMW_SOURCE_DIR "/tools/lmw-gui/lmw-gui.py\" --check \"unix!" + sock + "\"";
                const auto cutoffBefore = read9P(sock, {"params", "vcf1", "cutoff"});
                std::atomic<bool> pyDone{false};
                int code = -1;
                std::thread pyThread(
                    [&]
                    {
                        code = std::system(cmd.c_str());
                        pyDone = true;
                    });
                for (int i = 0; i < 4000 && !pyDone; ++i)
                {
                    juce::MessageManager::getInstance()->runDispatchLoopUntil(5);
                }
                pyThread.join();
                CHECK(code == 0);
                CHECK(read9P(sock, {"params", "vcf1", "cutoff"}) == cutoffBefore);  // put back as it was
                const auto presets = read9P(sock, {"presets"});
                CHECK(presets.rfind("instrument\t\tDefault\n", 0) == 0 &&
                      presets.find("\nmodule\tvcf1\tDefault\n") != std::string::npos &&
                      presets.find("\ndrums\t\t") != std::string::npos);
                std::printf("python gui check: exit %d, /presets %zu lines\n", code,
                            static_cast<std::size_t>(std::count(presets.begin(), presets.end(), '\n')));
            }
        }
#endif

        // 4d-2. Spec S6.27 choice C: VCF 1 with no input (MIXER VCO 1 at 0) is silent at Res 50 % and rings on its own
        // at 100 %; its own output cabled into its input at 100 % takes the resonance below the threshold: silent
        // again.
        {
            const auto mixBefore = read9P(sock, {"params", "mix", "vco2"}),
                       mix3 = read9P(sock, {"params", "mix", "vco3"}),
                       noiseBefore = read9P(sock, {"params", "mix", "noise"});
            for (const char* m : {"vco1", "vco2", "vco3", "noise"})
            {
                CHECK(write9P(sock, {"params", "mix", m}, "0").empty());
            }
            const auto playLoop = [&]
            {
                a->releaseResources();
                a->prepareToPlay(sampleRate, blockSize);
                double e = 0.0;
                juce::AudioBuffer<float> buffer(2, blockSize);
                for (int blk = 0; blk < 60; ++blk)
                {
                    juce::MidiBuffer midi;
                    if (blk == 0)
                    {
                        midi.addEvent(juce::MidiMessage::noteOn(1, 60, static_cast<juce::uint8>(100)), 0);
                    }
                    buffer.clear();
                    a->processBlock(buffer, midi);
                    if (blk >= 30)  // after the glides (mix level, cutoff)
                    {
                        for (int i = 0; i < blockSize; ++i)
                        {
                            e += double(buffer.getSample(0, i)) * buffer.getSample(0, i);
                        }
                    }
                }
                return std::sqrt(e / (30.0 * blockSize));
            };
            CHECK(write9P(sock, {"params", "vcf1", "res"}, "0.5").empty());
            const double quiet = playLoop();
            CHECK(write9P(sock, {"params", "vcf1", "res"}, "1").empty());
            CHECK(write9P(sock, {"params", "vcf1", "cutoff"}, "1000").empty());
            const double rings = playLoop();
            CHECK(write9P(sock, {"cables"}, "vcf1.in=vcf1.out").empty());
            const double loop = playLoop();
            std::printf(
                "VCF 1 with no input: Res 50 %% rms %.6f, Res 100 %% (1 kHz) rms %.4f; vcf1.out -> vcf1.in at 100 %%: rms %.6f\n",
                quiet, rings, loop);
            CHECK(quiet < 1e-5 && rings > 0.002 && loop < 1e-5);
            CHECK(write9P(sock, {"cables"}, "vcf1.in=").empty());
            CHECK(write9P(sock, {"params", "mix", "vco1"}, "1").empty());
            CHECK(write9P(sock, {"params", "mix", "vco2"}, mixBefore).empty() &&
                  write9P(sock, {"params", "mix", "vco3"}, mix3).empty() &&
                  write9P(sock, {"params", "mix", "noise"}, noiseBefore).empty());
            CHECK(write9P(sock, {"params", "vcf1", "res"}, "0").empty());
            CHECK(write9P(sock, {"params", "vcf1", "cutoff"}, "18000").empty());
        }
        // 4d-3. Spec S5.47: modular mode over 9P — On turns the default paths that carry sound into cables (same
        // sound), an input without a cable then reads nothing; Off removes them again.
        {
            CHECK(write9P(sock, {"cables"}, "clear").empty());
            const auto play = [&]
            {
                a->releaseResources();
                a->prepareToPlay(sampleRate, blockSize);
                double e = 0.0;
                juce::AudioBuffer<float> buffer(2, blockSize);
                for (int blk = 0; blk < 40; ++blk)
                {
                    juce::MidiBuffer midi;
                    if (blk == 0)
                    {
                        midi.addEvent(juce::MidiMessage::noteOn(1, 60, static_cast<juce::uint8>(100)), 0);
                    }
                    buffer.clear();
                    a->processBlock(buffer, midi);
                    for (int i = 0; i < blockSize; ++i)
                    {
                        e += double(buffer.getSample(0, i)) * buffer.getSample(0, i);
                    }
                }
                juce::MidiBuffer off;
                off.addEvent(juce::MidiMessage::noteOff(1, 60), 0);
                buffer.clear();
                a->processBlock(buffer, off);
                return std::sqrt(e / (40.0 * blockSize));
            };
            const double before = play();
            CHECK(write9P(sock, {"params", "patch", "modular"}, "On").empty());
            const auto cables = read9P(sock, {"cables"});
            const double on = play();
            CHECK(read9P(sock, {"params", "patch", "modular"}) == "On\n");
            CHECK(cables.find("vca.in=mix2.out") != std::string::npos &&
                  cables.find("out.in=vca.out") != std::string::npos);
            CHECK(cables.find("vco2.pitch") == std::string::npos && cables.find("comb.in") == std::string::npos);
            CHECK(write9P(sock, {"cables"}, "vca.in=").empty());
            const double silent = play();
            CHECK(write9P(sock, {"params", "patch", "modular"}, "Off").empty());
            const auto after = read9P(sock, {"cables"});
            std::printf(
                "modular mode: rms off %.6f, on %.6f, vca.in removed %.6f; %zu cable lines; after Off cables [%s]\n",
                before, on, silent, static_cast<std::size_t>(std::count(cables.begin(), cables.end(), '\n')),
                after.c_str());
            CHECK(before > 0.01 && std::fabs(on - before) < 1e-3 * before &&
                  silent < 1e-6);  // bit-identity: test_modular
            CHECK(after.find("out.in") == std::string::npos && after.find("vca.in") == std::string::npos);
            CHECK(write9P(sock, {"cables"}, "clear").empty());
        }

        // 4d-4. T-S7.19-session: the session recorder over 9P — on, changes and notes written to the file, PLAYER off,
        // off, the file compressed (gzip), replayed from the .gz: the sound comes back as recorded and the notes play;
        // Stop (back to the start), the next change, Go to (T-S7.19-transport); Exit, then one undo step brings back
        // the sound from before the replay.
        {
            const auto pump = [&](int ms)
            {
                juce::AudioBuffer<float> buffer(2, blockSize);
                double e = 0.0;
                const auto end = juce::Time::getMillisecondCounterHiRes() + ms;
                while (juce::Time::getMillisecondCounterHiRes() < end)
                {
                    juce::MessageManager::getInstance()->runDispatchLoopUntil(2);
                    juce::MidiBuffer none;
                    buffer.clear();
                    a->processBlock(buffer, none);
                    for (int i = 0; i < blockSize; ++i)
                    {
                        e += double(buffer.getSample(0, i)) * buffer.getSample(0, i);
                    }
                }
                return e;
            };
            CHECK(read9P(sock, {"session"}) == "off\n");
            CHECK(write9P(sock, {"session"}, "on").empty());
            pump(100);
            const auto status = read9P(sock, {"session"});
            CHECK(status.rfind("recording session-", 0) == 0);
            CHECK(write9P(sock, {"player"}, "play").find("off while the session is recorded") != std::string::npos);
            CHECK(write9P(sock, {"params", "vcf1", "cutoff"}, "1500").empty());
            CHECK(write9P(sock, {"cables"}, "vcf1.cutoff=lfo2.out@0.5").empty());
            pump(50);
            {  // a note played (MIDI in), as a host sends it
                juce::AudioBuffer<float> buffer(2, blockSize);
                juce::MidiBuffer on;
                on.addEvent(juce::MidiMessage::noteOn(1, 60, static_cast<juce::uint8>(100)), 0);
                a->processBlock(buffer, on);
                pump(200);
                juce::MidiBuffer off;
                off.addEvent(juce::MidiMessage::noteOff(1, 60), 0);
                a->processBlock(buffer, off);
                pump(100);
            }
            CHECK(write9P(sock, {"session"}, "flush").empty());
            const auto dir =
                juce::File::getSpecialLocation(juce::File::userDocumentsDirectory).getChildFile("LMW-Synth Sessions");
            const auto name = juce::String(status.substr(10, status.find(' ', 10) - 10));
            const auto text = dir.getChildFile(name).loadFileAsString();
            CHECK(text.startsWith("LMW-Session 1 "));
            CHECK(text.contains(" S p:vcf1.cutoff ") && text.contains(" S c:vcf1.cutoff lfo2.out@0.5\n") &&
                  text.contains(" m 90 3c 64\n") && text.contains(" m 80 3c 00\n") && text.contains(" D\n") &&
                  text.contains(" E\n") && text.contains(" C 20"));
            CHECK(write9P(sock, {"session"}, "off").empty());
            CHECK(read9P(sock, {"session"}) == "off\n");
            CHECK(write9P(sock, {"player"}, "play").find("off while") == std::string::npos);
            {  // compressed as the recorder does it (gzip); the original goes
                juce::FileInputStream in(dir.getChildFile(name));
                juce::GZIPCompressorOutputStream gz(new juce::FileOutputStream(dir.getChildFile(name + ".gz")), 9, true,
                                                    juce::GZIPCompressorOutputStream::windowBitsGZIP);
                gz.writeFromInputStream(in, -1);
            }
            CHECK(dir.getChildFile(name).deleteFile());
            CHECK(write9P(sock, {"params", "vcf1", "cutoff"}, "3000").empty());
            CHECK(write9P(sock, {"cables"}, "vcf1.cutoff=").empty());
            CHECK(write9P(sock, {"session"}, ("replay " + name + ".gz").toStdString()).empty());
            const auto replaying = read9P(sock, {"session"});
            const double heard = pump(800);
            const auto cutoff = read9P(sock, {"params", "vcf1", "cutoff"});
            const auto cablesNow = read9P(sock, {"cables"});
            std::printf("session: %s replaying: %s heard %.4f, cutoff %s", status.c_str(), replaying.c_str(), heard,
                        cutoff.c_str());
            CHECK(replaying.rfind("replaying " + name.toStdString() + ".gz ", 0) == 0);
            CHECK(cutoff == "1500\n" && cablesNow.find("vcf1.cutoff=lfo2.out@0.5") != std::string::npos);
            CHECK(heard > 0.01);  // the replayed note sounds
            {  // T-S7.19-transport (S7.19 W–AD): Stop goes back to the start and stays; the next change; Go to; Exit
                CHECK(write9P(sock, {"session"}, "stop").empty());
                pump(50);
                const auto stopped = read9P(sock, {"session"});
                std::printf("session stopped: %s", stopped.c_str());
                CHECK(stopped.rfind("replaying " + name.toStdString() + ".gz 0:00 / ", 0) == 0 &&
                      stopped.find(" paused\n") != std::string::npos);
                CHECK(read9P(sock, {"cables"}).find("vcf1.cutoff=lfo2.out") ==
                      std::string::npos);  // the sound at the start
                CHECK(write9P(sock, {"session"}, "prev-change").find("no change there") != std::string::npos);
                CHECK(write9P(sock, {"session"}, "next-change").empty());  // its first line: the cutoff
                pump(50);
                CHECK(read9P(sock, {"params", "vcf1", "cutoff"}) == "1500\n");
                CHECK(read9P(sock, {"session"}).find(" paused\n") != std::string::npos);  // a jump keeps the pause
                CHECK(write9P(sock, {"session"}, "seek 9:00").find("long") != std::string::npos);
                CHECK(write9P(sock, {"session"}, "at 25:00").find("Go to") != std::string::npos);
                CHECK(write9P(sock, {"session"}, "next-file").find("no file there") != std::string::npos);
                CHECK(write9P(sock, {"session"}, "start").empty() && write9P(sock, {"session"}, "forward").empty());
                CHECK(write9P(sock, {"session"}, "back").empty() &&
                      read9P(sock, {"session"}).find(" 0:00 / ") != std::string::npos);
                CHECK(write9P(sock, {"session"}, "next-change").empty());
                // A session of two files (the header's "after"), with another session's file between them by name.
                const auto base = name.toStdString();
                dir.getChildFile("session-2099-01-01_00-00-00.lmwsession")
                    .replaceWithText(
                        "LMW-Session 1 2099-01-01T00:00:00 1.16.0\n0.0 D\n0.0 S p:vcf1.cutoff 0.11\n0.0 E\n");
                dir.getChildFile("session-2099-01-02_00-00-00.lmwsession")
                    .replaceWithText("LMW-Session 1 2099-01-02T00:00:00 1.16.0 after " + base +
                                     "\n0.0 D\n0.0 S p:vcf1.cutoff 0.123\n0.0 E\n500.0 C 2099-01-02T00:00:00\n");
                CHECK(write9P(sock, {"session"}, "prev-file").find("no file there") != std::string::npos);
                const auto cutoffFirst = read9P(sock, {"params", "vcf1", "cutoff"});
                CHECK(write9P(sock, {"session"}, "next-file").empty());
                pump(50);
                const auto cutoffNext = read9P(sock, {"params", "vcf1", "cutoff"});  // its dump: 0.123 (normalised)
                std::printf("session files: cutoff %s -> %s", cutoffFirst.c_str(), cutoffNext.c_str());
                CHECK(read9P(sock, {"session"}).rfind("replaying session-2099-01-02_00-00-00.lmwsession ", 0) == 0);
                CHECK(cutoffNext != cutoffFirst);
                CHECK(write9P(sock, {"session"}, "next-file").find("no file there") != std::string::npos);
                CHECK(write9P(sock, {"session"}, "start").empty());  // the first file of the chain
                CHECK(read9P(sock, {"session"}).rfind("replaying " + base + ".gz 0:00", 0) == 0);
                CHECK(read9P(sock, {"params", "vcf1", "cutoff"}) != cutoffNext);
                CHECK(write9P(sock, {"session"}, "next-file").empty() &&
                      write9P(sock, {"session"}, "prev-file").empty());
                CHECK(read9P(sock, {"session"}).rfind("replaying " + base + ".gz ", 0) == 0);
                CHECK(write9P(sock, {"session"}, "exit").empty());
            }
            CHECK(read9P(sock, {"session"}) == "off\n");
            CHECK(write9P(sock, {"undo"}, "").empty());  // "Replay": the sound from before
            CHECK(read9P(sock, {"params", "vcf1", "cutoff"}) == "3000\n" &&
                  read9P(sock, {"cables"}).find("vcf1.cutoff=") == std::string::npos);
            CHECK(write9P(sock, {"params", "vcf1", "cutoff"}, "18000").empty());
            dir.deleteRecursively();
        }

        // 4e. /serial goes up with every change (parameters, cables, notes); /keys plays notes (Spec S10.10).
        auto serial = [&]
        {
            return std::strtoull(read9P(sock, {"serial"}).c_str(), nullptr, 10);
        };
        const auto s0 = serial();
        CHECK(read9P(sock, {"serial"}).back() == '\n');
        CHECK(write9P(sock, {"params", "vcf1", "res"}, "0.25").empty());
        const auto s1 = serial();
        CHECK(write9P(sock, {"cables"}, "vcf1.cutoff=lfo2.out@0.5").empty());
        const auto s2 = serial();
        CHECK(write9P(sock, {"cables"}, "vcf1.cutoff=").empty());
        // Spec S7.6: effect ports connect only to effect ports; /ports lists the effect chain.
        CHECK(write9P(sock, {"cables"}, "vcf1.in=comb.out").find("not possible") != std::string::npos);
        CHECK(write9P(sock, {"cables"}, "main.in=vca.out").find("not possible") != std::string::npos);
        CHECK(write9P(sock, {"cables"}, "reverb.in=out.out").empty());
        CHECK(read9P(sock, {"cables"}).find("reverb.in=out.out") != std::string::npos);
        CHECK(write9P(sock, {"cables"}, "reverb.in=").empty());
        // T-S5.40-mix2in4: MIX 2 In 4 over 9P — its parameters and a cable.
        CHECK(read9P(sock, {"params", "mix2", "level4"}) == "0\n" && read9P(sock, {"params", "mix2", "pan4"}) == "0\n");
        CHECK(write9P(sock, {"cables"}, "mix2.in4=vcf1.out").empty());
        CHECK(read9P(sock, {"cables"}).find("mix2.in4=vcf1.out") != std::string::npos);
        CHECK(write9P(sock, {"cables"}, "mix2.in4=").empty());
        // T-S5.42-sinespervco: VCO 2's own registration. Defaults: Same as VCO 1 On, 8' at 100 %. VCO 2 alone, A4 (440
        // Hz): VCO 1's sines set to 16' only -> VCO 2 (Same as VCO 1) at 220 Hz; Same Off -> its own 8' at 440 Hz.
        CHECK(read9P(sock, {"params", "sines2", "link"}) == "On\n" &&
              read9P(sock, {"params", "sines3", "level3"}) == "1\n");
        {
            CHECK(write9P(sock, {"patch"}, "# LMW-Synth patch\nformat = 1\nname = Sines\n\n[parameters]\n").empty());
            for (const char* w : {"vco1", "vco2", "vco3"})
            {
                CHECK(write9P(sock, {"params", w, "wave"}, "Sines").empty());
            }
            CHECK(write9P(sock, {"params", "mix", "vco1"}, "0").empty() &&
                  write9P(sock, {"params", "mix", "vco3"}, "0").empty() &&
                  write9P(sock, {"params", "mix", "vco2"}, "0.8").empty());
            CHECK(write9P(sock, {"params", "sines", "level1"}, "1").empty() &&
                  write9P(sock, {"params", "sines", "level3"}, "0").empty());
            const auto play = [&]
            {
                a->releaseResources();
                a->prepareToPlay(sampleRate, blockSize);
                std::vector<float> out;
                juce::AudioBuffer<float> buffer(2, blockSize);
                for (int blk = 0; blk < 60; ++blk)
                {
                    juce::MidiBuffer midi;
                    if (blk == 0)
                    {
                        midi.addEvent(juce::MidiMessage::noteOn(1, 69, static_cast<juce::uint8>(100)), 0);
                    }
                    buffer.clear();
                    a->processBlock(buffer, midi);
                    if (blk >= 20)
                    {
                        for (int i = 0; i < blockSize; ++i)
                        {
                            out.push_back(buffer.getSample(0, i));
                        }
                    }
                }
                juce::AudioBuffer<float> buffer2(2, blockSize);
                juce::MidiBuffer off;
                off.addEvent(juce::MidiMessage::noteOff(1, 69), 0);
                a->processBlock(buffer2, off);
                return out;
            };
            const auto amp = [&](const std::vector<float>& x, double hz)
            {  // Hann-windowed component amplitude
                double re = 0, im = 0, w = 0;
                for (std::size_t i = 0; i < x.size(); ++i)
                {
                    const double h =
                        0.5 - 0.5 * std::cos(2.0 * juce::MathConstants<double>::pi * double(i) / double(x.size() - 1));
                    const double ph = 2.0 * juce::MathConstants<double>::pi * hz * double(i) / sampleRate;
                    re += x[i] * h * std::cos(ph);
                    im += x[i] * h * std::sin(ph);
                    w += h;
                }
                return 2.0 * std::sqrt(re * re + im * im) / w;
            };
            const auto linked = play();
            CHECK(write9P(sock, {"params", "sines2", "link"}, "Off").empty());
            const auto own = play();
            std::printf("sines per VCO: VCO 2 Same as VCO 1: 220 Hz %.4f, 440 Hz %.4f; own: 220 Hz %.4f, 440 Hz %.4f\n",
                        amp(linked, 220.0), amp(linked, 440.0), amp(own, 220.0), amp(own, 440.0));
            CHECK(amp(linked, 220.0) > 10.0 * amp(linked, 440.0) && amp(own, 440.0) > 10.0 * amp(own, 220.0));
            CHECK(write9P(sock, {"patch"}, "# LMW-Synth patch\nformat = 1\nname = Default\n\n[parameters]\n").empty());
            CHECK(read9P(sock, {"params", "sines2", "link"}) == "On\n");  // a patch without it: Same as VCO 1
            // T-S5.44-additive: defaults Off, sine 1 at 100 %, Harmonic; On with only sine 2 up, MIX 2 In 3 alone: A4
            // -> 880 Hz.
            CHECK(read9P(sock, {"params", "additive", "on"}) == "Off\n" &&
                  read9P(sock, {"params", "additive", "level1"}) == "1\n" &&
                  read9P(sock, {"params", "additive", "set"}) == "Harmonic\n");
            CHECK(read9P(sock, {"cables"}).find("mix2.in3=additive.out") ==
                  std::string::npos);  // normalled, not a cable
            CHECK(write9P(sock, {"params", "additive", "on"}, "On").empty() &&
                  write9P(sock, {"params", "mix2", "level1"}, "0").empty() &&
                  write9P(sock, {"params", "mix2", "level3"}, "1").empty() &&
                  write9P(sock, {"params", "additive", "level1"}, "0").empty() &&
                  write9P(sock, {"params", "additive", "level2"}, "1").empty());
            const auto add = play();
            std::printf("additive: 440 Hz %.4f, 880 Hz %.4f\n", amp(add, 440.0), amp(add, 880.0));
            CHECK(amp(add, 880.0) > 0.005 && amp(add, 880.0) > 10.0 * amp(add, 440.0));
            // T-S5.44-custom: defaults Off, ratio2 2; Custom On, ratio2 2.76: A4 -> 1214 Hz, nothing at 880 Hz.
            CHECK(read9P(sock, {"params", "additive", "custom"}) == "Off\n" &&
                  read9P(sock, {"params", "additive", "ratio2"}) == "2\n");
            CHECK(write9P(sock, {"params", "additive", "custom"}, "On").empty() &&
                  write9P(sock, {"params", "additive", "ratio2"}, "2.76").empty());
            const auto bar = play();
            std::printf("additive custom: 880 Hz %.4f, 1214 Hz %.4f\n", amp(bar, 880.0), amp(bar, 440.0 * 2.76));
            CHECK(amp(bar, 440.0 * 2.76) > 0.005 && amp(bar, 440.0 * 2.76) > 10.0 * amp(bar, 880.0));
            CHECK(write9P(sock, {"params", "additive", "custom"}, "Off").empty());
            CHECK(write9P(sock, {"params", "additive", "on"}, "Off").empty());
            const auto off = play();
            CHECK(amp(off, 880.0) < 1e-6);  // Off: nothing at all (MIX 2 In 1 at 0 too)
            CHECK(write9P(sock, {"patch"}, "# LMW-Synth patch\nformat = 1\nname = Default\n\n[parameters]\n").empty());
            CHECK(read9P(sock, {"params", "additive", "level2"}) == "0\n");  // a patch without it: Init
            CHECK(read9P(sock, {"params", "additive", "ratio2"}) == "2\n");  // S5.44 O: Init too
            // T-S5.50-host: defaults Off, plan 1, operator 1 alone at Ratio 1; On through MIX 2 In 4 alone: a sine at
            // A4; operator 2 up: harmonics; plan 32 with operator 2 alone at Ratio 2: 880 Hz.
            CHECK(read9P(sock, {"params", "fm6", "on"}) == "Off\n" &&
                  read9P(sock, {"params", "fm6", "algorithm"}) == "1\n" &&
                  read9P(sock, {"params", "fm6", "level1"}) == "1\n" &&
                  read9P(sock, {"params", "fm6", "level2"}) == "0\n" &&
                  read9P(sock, {"params", "fm6", "ratio6"}) == "1\n");
            CHECK(write9P(sock, {"params", "fm6", "on"}, "On").empty() &&
                  write9P(sock, {"params", "mix2", "level1"}, "0").empty() &&
                  write9P(sock, {"params", "mix2", "level4"}, "1").empty());
            const auto fmSine = play();
            CHECK(write9P(sock, {"params", "fm6", "level2"}, "0.3").empty());
            const auto fmBright = play();
            CHECK(write9P(sock, {"params", "fm6", "algorithm"}, "32").empty() &&
                  write9P(sock, {"params", "fm6", "level1"}, "0").empty() &&
                  write9P(sock, {"params", "fm6", "ratio2"}, "2").empty());
            const auto fmTwo = play();
            std::printf(
                "fm6: sine 440 Hz %.4f, 1320 Hz %.6f; modulated 1320 Hz %.4f; ratio 2: 440 Hz %.6f, 880 Hz %.4f\n",
                amp(fmSine, 440.0), amp(fmSine, 1320.0), amp(fmBright, 1320.0), amp(fmTwo, 440.0), amp(fmTwo, 880.0));
            CHECK(amp(fmSine, 440.0) > 0.005 && amp(fmSine, 440.0) > 100.0 * amp(fmSine, 1320.0) &&
                  amp(fmBright, 1320.0) > 20.0 * amp(fmSine, 1320.0));
            CHECK(amp(fmTwo, 880.0) > 0.005 && amp(fmTwo, 880.0) > 10.0 * amp(fmTwo, 440.0));
            CHECK(write9P(sock, {"patch"}, "# LMW-Synth patch\nformat = 1\nname = Default\n\n[parameters]\n").empty());
            CHECK(read9P(sock, {"params", "fm6", "on"}) == "Off\n" &&
                  read9P(sock, {"params", "fm6", "level1"}) == "1\n");
        }
        // T-S5.53-units: ENV 3, ENV 4 and VCA 2 (S5.54): start values, ports, and a sound through them.
        {
            for (const char* env : {"env3", "env4"})
            {
                CHECK(read9P(sock, {"params", env, "attack"}) == read9P(sock, {"params", "env2", "attack"}) &&
                      read9P(sock, {"params", env, "decay"}) == read9P(sock, {"params", "env2", "decay"}) &&
                      read9P(sock, {"params", env, "sustain"}) == "0\n" &&
                      read9P(sock, {"params", env, "release"}) == read9P(sock, {"params", "env2", "release"}) &&
                      read9P(sock, {"params", env, "delay"}).rfind("0", 0) == 0);
            }
            CHECK(read9P(sock, {"params", "vca2", "initial"}) == "0\n" &&
                  read9P(sock, {"params", "vca2", "tremolo"}) == "0\n" &&
                  read9P(sock, {"params", "vca2", "velocity"}) == "0\n");
            const auto units = read9P(sock, {"ports"});
            CHECK(units.find("input  keys.gate -> env3.gate  gate\n") != std::string::npos &&
                  units.find("input  keys.gate -> env4.gate  gate\n") != std::string::npos &&
                  units.find("input  env3.out -> vca2.cv") != std::string::npos &&
                  units.find("mvca4") == std::string::npos);
            const auto level = [&](const char* cables)
            {  // the level over the third fifth of a second of a held note
                CHECK(write9P(sock, {"patch"},
                              std::string("# LMW-Synth patch\nformat = 1\nname = Units\n\n[parameters]\n"
                                          "env3.decay = 0.1\nenv4.sustain = 1\n\n[cables]\n") +
                                  cables)
                          .empty());
                a->releaseResources();
                a->prepareToPlay(sampleRate, blockSize);
                juce::AudioBuffer<float> buffer(2, blockSize);
                float peak = 0.0f;
                const int blocks = static_cast<int>(0.6 * sampleRate / blockSize);
                for (int blk = 0; blk < blocks; ++blk)
                {
                    juce::MidiBuffer midi;
                    if (blk == 0)
                    {
                        midi.addEvent(juce::MidiMessage::noteOn(1, 60, static_cast<juce::uint8>(100)), 0);
                    }
                    buffer.clear();
                    a->processBlock(buffer, midi);
                    peak = 3 * blk >= 2 * blocks ? std::max(peak, buffer.getMagnitude(0, 0, blockSize)) : 0.0f;
                }
                return peak;
            };
            const float gone = level("vca2.in = mix2.out\nvca.in = vca2.out\n"),
                        held = level("vca2.in = mix2.out\nvca2.cv = env4.out\nvca.in = vca2.out\n");
            std::printf("VCA 2 by ENV 3 (its normal, decayed) %.6f, by ENV 4 (sustain 1) %.4f\n", gone, held);
            CHECK(gone < 1e-3f && held > 0.01f);
            CHECK(write9P(sock, {"patch"}, "# LMW-Synth patch\nformat = 1\nname = Default\n\n[parameters]\n").empty());
        }
        // T-S5.43-envshape: defaults 0; ENV 1 Delay 0.2 s: the first 0.15 s of a note silent, then sound; a key let go
        // in the delay: nothing.
        CHECK(read9P(sock, {"params", "env1", "delay"}).rfind("0", 0) == 0 &&
              read9P(sock, {"params", "env2", "attackcurve"}).rfind("0", 0) == 0);
        {
            CHECK(write9P(sock, {"patch"}, "# LMW-Synth patch\nformat = 1\nname = Delay\n\n[parameters]\n").empty());
            CHECK(write9P(sock, {"params", "env1", "delay"}, "0.2").empty());
            CHECK(write9P(sock, {"params", "env1", "attackcurve"}, "0.5").empty() &&
                  write9P(sock, {"params", "env1", "vary"}, "0.3").empty());
            const auto peak = [&](int holdBlocks, int blocks)
            {  // the loudest sample per block
                a->releaseResources();
                a->prepareToPlay(sampleRate, blockSize);
                std::vector<float> peaks;
                juce::AudioBuffer<float> buffer(2, blockSize);
                for (int blk = 0; blk < blocks; ++blk)
                {
                    juce::MidiBuffer midi;
                    if (blk == 0)
                    {
                        midi.addEvent(juce::MidiMessage::noteOn(1, 60, static_cast<juce::uint8>(100)), 0);
                    }
                    if (blk == holdBlocks)
                    {
                        midi.addEvent(juce::MidiMessage::noteOff(1, 60), 0);
                    }
                    buffer.clear();
                    a->processBlock(buffer, midi);
                    peaks.push_back(buffer.getMagnitude(0, 0, blockSize));
                }
                return peaks;
            };
            const int inDelay = static_cast<int>(0.15 * sampleRate / blockSize),
                      after = static_cast<int>(0.4 * sampleRate / blockSize);
            const auto held = peak(1000, after + 2);
            float early = 0.0f;
            for (int b = 0; b < inDelay; ++b)
            {
                early = std::max(early, held[static_cast<std::size_t>(b)]);
            }
            const auto released = peak(2, after + 2);
            float any = 0.0f;
            for (float v : released)
            {
                any = std::max(any, v);
            }
            std::printf("env delay: first 0.15 s peak %.6f, at 0.4 s %.4f; released in the delay: peak %.6f\n", early,
                        held.back(), any);
            CHECK(early < 1e-4f && held.back() > 0.01f && any < 1e-4f);
            CHECK(write9P(sock, {"patch"}, "# LMW-Synth patch\nformat = 1\nname = Default\n\n[parameters]\n").empty());
            CHECK(read9P(sock, {"params", "env1", "delay"}).rfind("0", 0) == 0);
        }
        {
            const auto ports = read9P(sock, {"ports"});
            CHECK(ports.find("input  out.out -> comb.in  audio\n") != std::string::npos &&
                  ports.find("input  comb.out -> ensemble.in  audio\n") != std::string::npos &&
                  ports.find("input  ensemble.out -> delay.in  audio\n") != std::string::npos &&
                  ports.find("input  delay.out -> reverb.in  audio\n") != std::string::npos &&
                  ports.find("input  reverb.out -> main.in  audio\n") != std::string::npos);
            // Spec S6.19: the type at the end of every line
            CHECK(ports.find("input  lfo1.out -> vco1.fm  cv+audio\n") != std::string::npos &&
                  ports.find("input  keys.gate -> env1.gate  gate\n") != std::string::npos &&
                  ports.find("output keys.gate  gate\n") != std::string::npos &&
                  ports.find("output lfo1.out  cv\n") != std::string::npos &&
                  ports.find("output vco1.out  audio\n") != std::string::npos);
            CHECK(ports.find("input  none -> scope.in  cv\n") != std::string::npos);  // Spec S6.32: a free CV socket
        }
        // T-S7.14-order: /effects, the chain follows the order, undo; reverb first sounds as the same chain made with
        // cables (one sample later: with cables in the old order COMB reads REVERB's previous sample).
        {
            CHECK(read9P(sock, {"effects"}) == "comb ensemble delay reverb\n");
            CHECK(!write9P(sock, {"effects"}, "comb comb delay reverb").empty());
            CHECK(!write9P(sock, {"effects"}, "comb ensemble delay").empty());
            CHECK(write9P(sock, {"params", "comb", "mix"}, "0.5").empty());
            CHECK(write9P(sock, {"params", "reverb", "mix"}, "0.4").empty());
            const auto playFx = [&]
            {
                a->releaseResources();
                a->prepareToPlay(sampleRate, blockSize);
                std::vector<float> out;
                juce::AudioBuffer<float> buffer(2, blockSize);
                for (int blk = 0; blk < 60; ++blk)
                {
                    juce::MidiBuffer midi;
                    if (blk == 0)
                    {
                        midi.addEvent(juce::MidiMessage::noteOn(1, 57, static_cast<juce::uint8>(100)), 0);
                    }
                    if (blk == 20)
                    {
                        midi.addEvent(juce::MidiMessage::noteOff(1, 57), 0);
                    }
                    buffer.clear();
                    a->processBlock(buffer, midi);
                    for (int i = 0; i < blockSize; ++i)
                    {
                        out.push_back(buffer.getSample(0, i));
                    }
                }
                return out;
            };
            CHECK(write9P(sock, {"effects"}, "Reverb, comb, ensemble, delay").empty());
            CHECK(read9P(sock, {"effects"}) == "reverb comb ensemble delay\n");
            const auto ports = read9P(sock, {"ports"});
            CHECK(ports.find("input  out.out -> reverb.in  audio\n") != std::string::npos &&
                  ports.find("input  reverb.out -> comb.in  audio\n") != std::string::npos &&
                  ports.find("input  delay.out -> main.in  audio\n") != std::string::npos);
            const auto ordered = playFx();
            {  // the patch file keeps the order and gives it back (S7.14)
                const auto patchText = read9P(sock, {"patch"});
                CHECK(patchText.find("effects.order = reverb, comb, ensemble, delay\n") != std::string::npos);
                CHECK(write9P(sock, {"effects"}, "comb ensemble delay reverb").empty());
                CHECK(write9P(sock, {"patch"}, patchText).empty());
                CHECK(read9P(sock, {"effects"}) == "reverb comb ensemble delay\n");
            }
            CHECK(write9P(sock, {"undo"}, "").empty());  // the patch load
            CHECK(write9P(sock, {"undo"}, "").empty());  // the order written
            CHECK(read9P(sock, {"effects"}) == "reverb comb ensemble delay\n");
            CHECK(write9P(sock, {"undo"}, "").empty());  // one step: back to the default order
            CHECK(read9P(sock, {"effects"}) == "comb ensemble delay reverb\n");
            CHECK(write9P(sock, {"cables"}, "reverb.in=out.out\ncomb.in=reverb.out\nmain.in=delay.out").empty());
            const auto cabled = playFx();
            CHECK(write9P(sock, {"cables"}, "reverb.in=\ncomb.in=\nmain.in=").empty());
            const auto plain = playFx();  // the default order, no cables
            // Not bit-exact: COMB's tuning and the Mix smoothing follow the clock, not the signal; so the cable chain
            // must be much closer to the moved order than the default order is.
            double toCables = 0, toDefault = 0, level = 0;
            for (std::size_t i = 0; i + 1 < ordered.size(); ++i)
            {
                toCables += std::fabs(double(ordered[i]) - cabled[i + 1]);
                toDefault += std::fabs(double(ordered[i]) - plain[i]);
                level = (std::max)(level, std::fabs(double(ordered[i])));
            }
            std::printf(
                "effects order: reverb first vs the cable chain %.3g, vs the default order %.3g (sum |difference|), peak %.4f\n",
                toCables, toDefault, level);
            CHECK(level > 0.001 && toCables < 0.25 * toDefault);  // measured 0.72 vs 3.8; 2.9 at no shift or two
            CHECK(write9P(sock, {"params", "comb", "mix"}, "0").empty());
            CHECK(write9P(sock, {"params", "reverb", "mix"}, "0").empty());
        }
        // T-S7.15-reverb: a patch file from before S7.15 (state_version 5, no reverb.type) loads as Classic; one of
        // version 6 without the line gets the default, Hall; the line is written.
        {
            CHECK(read9P(sock, {"params", "reverb", "type"}) == "Hall\n");
            auto text = read9P(sock, {"patch"});
            CHECK(text.find("reverb.type = Hall\n") != std::string::npos &&
                  text.find("state_version = 6\n") != std::string::npos);
            const auto drop = [](std::string t, const std::string& line)
            {
                const auto at = t.find(line);
                if (at != std::string::npos)
                {
                    t.erase(at, line.size());
                }
                return t;
            };
            auto old = drop(text, "reverb.type = Hall\n");
            old.replace(old.find("state_version = 6"), 17, "state_version = 5");
            CHECK(write9P(sock, {"patch"}, old).empty());
            CHECK(read9P(sock, {"params", "reverb", "type"}) == "Classic\n");
            CHECK(write9P(sock, {"patch"}, drop(text, "reverb.type = Hall\n")).empty());
            CHECK(read9P(sock, {"params", "reverb", "type"}) == "Hall\n");
        }
        CHECK(write9P(sock, {"notes"}, "serial test").empty());
        const auto s3 = serial();
        CHECK(serial() == s3);  // nothing changed: the same number
        std::printf("/serial: %llu -> %llu (parameter) -> %llu (cable) -> %llu (cable, notes)\n",
                    static_cast<unsigned long long>(s0), static_cast<unsigned long long>(s1),
                    static_cast<unsigned long long>(s2), static_cast<unsigned long long>(s3));
        CHECK(s1 > s0 && s2 > s1 && s3 > s2);

        // Spec S6.24: the wheels over /keys
        CHECK(write9P(sock, {"keys"}, "bend 0.5\nmod 0.3\n").empty() &&
              write9P(sock, {"keys"}, "bend 0\nmod 0\n").empty());
        CHECK(write9P(sock, {"keys"}, "bend 2").find("bend -1 .. 1") != std::string::npos);
        CHECK(write9P(sock, {"keys"}, "mod -0.1").find("mod 0 .. 1") != std::string::npos);
        for (const char* bad : {"on 200", "on 60 128", "press 60", "off", "on 60 100 7", "off 60 100", "on -1"})
        {
            CHECK(write9P(sock, {"keys"}, bad) == std::string("bad key line: ") + bad);
        }
        // Defaults again after 4d: a patch without parameters sets every one to its default (S7.1).
        CHECK(write9P(sock, {"patch"}, "format = 1\n[parameters]\n").empty());
        a->releaseResources();
        a->prepareToPlay(sampleRate, blockSize);
        auto level = [&](int blocks)
        {
            juce::AudioBuffer<float> buffer(2, blockSize);
            double sum = 0;
            for (int blk = 0; blk < blocks; ++blk)
            {
                juce::MidiBuffer midi;
                buffer.clear();
                a->processBlock(buffer, midi);
                for (int i = 0; i < blockSize; ++i)
                {
                    sum += double(buffer.getSample(0, i)) * buffer.getSample(0, i);
                }
            }
            return std::sqrt(sum / (blocks * blockSize));
        };
        const double silent = level(20);
        CHECK(write9P(sock, {"keys"}, "on 60 100\non 64\n").empty());
        const double playing = level(40);
        CHECK(write9P(sock, {"keys"}, "off 60\noff 64 \n").empty());
        level(100);  // release (Env 1 release 0.3 s)
        const double released = level(20);
        std::printf("/keys: rms %.6f before, %.4f with on 60 100 + on 64, %.6f after off\n", silent, playing, released);
        CHECK(silent < 1e-6 && playing > 0.01 && released < 1e-4);
        // T-S5.25-pan through the VST3: Pan -1 puts the sound on the left only, +1 on the right only.
        {
            auto sides = [&](int blocks)
            {
                juce::AudioBuffer<float> buffer(2, blockSize);
                double l = 0, r = 0;
                for (int blk = 0; blk < blocks; ++blk)
                {
                    juce::MidiBuffer midi;
                    buffer.clear();
                    a->processBlock(buffer, midi);
                    for (int i = 0; i < blockSize; ++i)
                    {
                        l += double(buffer.getSample(0, i)) * buffer.getSample(0, i);
                        r += double(buffer.getSample(1, i)) * buffer.getSample(1, i);
                    }
                }
                return std::pair<double, double>{std::sqrt(l / (blocks * blockSize)),
                                                 std::sqrt(r / (blocks * blockSize))};
            };
            for (const char* value : {"-1", "1"})
            {
                CHECK(write9P(sock, {"params", "out", "pan"}, value).empty());
                CHECK(write9P(sock, {"keys"}, "on 60 100\n").empty());
                sides(10);  // the 20 ms glide
                const auto [l, r] = sides(20);
                CHECK(write9P(sock, {"keys"}, "off 60\n").empty());
                sides(100);
                std::printf("pan %s: rms left %.5f, right %.5f\n", value, l, r);
                CHECK(value[0] == '-' ? (l > 0.01 && r == 0.0) : (r > 0.01 && l == 0.0));
            }
            CHECK(write9P(sock, {"params", "out", "pan"}, "0").empty());
        }
        // Spec S7.4 (2026-11-26): the reverb is about as loud at Size 95 % as at 50 % (it built up 6 dB more before),
        // Damping 100 % takes the highs out of the tail, and MAIN never goes over its ceiling.
        {
            auto played = [&](const char* size, const char* damping, double& peak)
            {
                CHECK(write9P(sock, {"params", "reverb", "size"}, size).empty());
                CHECK(write9P(sock, {"params", "reverb", "damping"}, damping).empty());
                CHECK(write9P(sock, {"keys"}, "on 48 127\non 55 127\non 60 127\non 64 127\n").empty());
                juce::AudioBuffer<float> buffer(2, blockSize);
                double sum = 0, diff = 0;
                float prev = 0;
                peak = 0;
                for (int blk = 0; blk < 300; ++blk)
                {
                    juce::MidiBuffer midi;
                    buffer.clear();
                    a->processBlock(buffer, midi);
                    for (int i = 0; i < blockSize; ++i)
                    {
                        const float x = buffer.getSample(0, i);
                        peak = std::max(peak, double(std::fabs(x)));
                        if (blk >= 100)
                        {
                            sum += double(x) * x;
                            diff += double(x - prev) * (x - prev);
                        }  // diff: the highs
                        prev = x;
                    }
                }
                CHECK(write9P(sock, {"keys"}, "off 48\noff 55\noff 60\noff 64\n").empty());
                for (int blk = 0; blk < 400; ++blk)
                {
                    juce::MidiBuffer midi;
                    buffer.clear();
                    a->processBlock(buffer, midi);
                }
                return std::pair<double, double>{std::sqrt(sum / (200.0 * blockSize)),
                                                 std::sqrt(diff / (200.0 * blockSize))};
            };
            CHECK(write9P(sock, {"params", "reverb", "mix"}, "1").empty());
            CHECK(write9P(sock, {"params", "vca", "velocity"}, "0").empty());
            for (const char* type : {"Classic", "Hall"})
            {  // S7.15: both engines
                CHECK(write9P(sock, {"params", "reverb", "type"}, type).empty());
                double p50 = 0, p95 = 0, pd = 0;
                const auto [r50, h50] = played("0.5", "0", p50);
                const auto [r95, h95] = played("0.95", "0", p95);
                const auto [rd, hd] = played("0.5", "1", pd);
                std::printf(
                    "%s reverb rms: size 50 %% %.4f, 95 %% %.4f (%.1f dB); highs damping 0 %.4f, 100 %% %.4f; peaks %.3f %.3f %.3f\n",
                    type, r50, r95, 20 * std::log10(r95 / r50), h50 / r50, hd / rd, p50, p95, pd);
                CHECK(std::fabs(20 * std::log10(r95 / r50)) < 2.5);
                CHECK(hd / rd < 0.5 * (h50 / r50));
                CHECK(p50 <= 0.995 && p95 <= 0.995 && pd <= 0.995);
            }
            CHECK(write9P(sock, {"params", "reverb", "type"}, "Hall").empty());
            for (const auto& [file, value] :
                 std::vector<std::pair<const char*, const char*>>{{"mix", "0"}, {"size", "0.5"}, {"damping", "0.5"}})
            {
                CHECK(write9P(sock, {"params", "reverb", file}, value).empty());
            }
            CHECK(write9P(sock, {"params", "vca", "velocity"}, "1").empty());
        }

        // 4j. Undo / redo over 9P (Spec S6.14, T-S6.14-9p): every write is a step; undo puts back only what
        // that step changed, so a value moved in between by the host (automation) stays.
        {
            auto* tune = findParameter(*a, "VCO 1 Tune");
            CHECK(tune != nullptr);
            const auto cutoffBefore = read9P(sock, {"params", "vcf1", "cutoff"});
            CHECK(write9P(sock, {"params", "vcf1", "cutoff"}, "800").empty());
            CHECK(write9P(sock, {"cables"}, "vcf1.cutoff=lfo2.out@0.5").empty());
            if (tune != nullptr)
            {
                tune->setValueNotifyingHost(0.75f);  // automation: not a step
            }
            const auto tuneMoved = read9P(sock, {"params", "vco1", "tune"});
            const auto endsWith = [](const std::string& s, const std::string& end)
            {
                return s.size() >= end.size() && s.compare(s.size() - end.size(), end.size(), end) == 0;
            };
            CHECK(endsWith(read9P(sock, {"history"}), "  VCF 1 Cutoff\n> cables\n"));
            CHECK(write9P(sock, {"undo"}, "").empty());
            CHECK(read9P(sock, {"cables"}).find("vcf1.cutoff=") == std::string::npos);
            CHECK(read9P(sock, {"params", "vcf1", "cutoff"}) == "800\n");
            CHECK(write9P(sock, {"undo"}, "").empty());
            CHECK(read9P(sock, {"params", "vcf1", "cutoff"}) == cutoffBefore);
            CHECK(read9P(sock, {"params", "vco1", "tune"}) == tuneMoved);  // automation left alone
            const auto history = read9P(sock, {"history"});                // "> " now on the step before
            CHECK(endsWith(history, "  VCF 1 Cutoff\n  cables\n") && history.find("> ") != std::string::npos);
            CHECK(write9P(sock, {"redo"}, "x").empty());
            CHECK(read9P(sock, {"params", "vcf1", "cutoff"}) == "800\n" &&
                  read9P(sock, {"cables"}).find("vcf1.cutoff=") == std::string::npos);
            CHECK(read9P(sock, {"history"}).find("> VCF 1 Cutoff\n  cables\n") != std::string::npos);
            // a new step drops the redo step
            CHECK(write9P(sock, {"params", "vcf1", "res"}, "0.5").empty());
            CHECK(write9P(sock, {"redo"}, "").find("nothing to redo") != std::string::npos);
            CHECK(write9P(sock, {"undo"}, "").empty());
            CHECK(write9P(sock, {"redo"}, "").empty());
            // T-S10.16-gesture (Phase 107): /gesture begin, 5 writes, end = one step; only the written parameter; a
            // write without begin one step; a gesture left open ends 2 s after its last write.
            {
                const auto cut0 = read9P(sock, {"params", "vcf1", "cutoff"});
                CHECK(read9P(sock, {"gesture"}) == "none\n");
                CHECK(write9P(sock, {"gesture"}, "begin").empty() && read9P(sock, {"gesture"}) == "open\n");
                for (const char* v : {"1000", "1200", "1400", "1600", "1800"})
                {
                    CHECK(write9P(sock, {"params", "vcf1", "cutoff"}, v).empty());
                }
                CHECK(read9P(sock, {"gesture"}) == "open vcf1.cutoff\n");
                if (tune != nullptr)
                {
                    tune->setValueNotifyingHost(0.25f);  // outside 9P meanwhile: not in the step
                }
                const auto tune2 = read9P(sock, {"params", "vco1", "tune"});
                CHECK(write9P(sock, {"gesture"}, "end").empty() && read9P(sock, {"gesture"}) == "none\n");
                const auto h = read9P(sock, {"history"});
                CHECK(endsWith(h, "  VCF 1 Resonance\n> VCF 1 Cutoff\n"));  // the 5 writes: one step
                CHECK(read9P(sock, {"params", "vcf1", "cutoff"}) == "1800\n");
                CHECK(write9P(sock, {"undo"}, "").empty());  // one undo: the whole drag
                CHECK(read9P(sock, {"params", "vcf1", "cutoff"}) == cut0);
                CHECK(read9P(sock, {"params", "vco1", "tune"}) == tune2);  // the outside change stays
                CHECK(write9P(sock, {"redo"}, "").empty() && read9P(sock, {"params", "vcf1", "cutoff"}) == "1800\n");
                CHECK(write9P(sock, {"params", "vcf1", "cutoff"}, "700").empty() &&
                      write9P(sock, {"undo"}, "").empty());
                CHECK(read9P(sock, {"params", "vcf1", "cutoff"}) == "1800\n");  // without begin: its own step
                CHECK(write9P(sock, {"gesture"}, "begin").empty() &&
                      write9P(sock, {"params", "vcf1", "cutoff"}, "650").empty());
                juce::MessageManager::getInstance()->runDispatchLoopUntil(2600);  // no end: the timeout closes it
                CHECK(read9P(sock, {"gesture"}) == "none\n");
                CHECK(write9P(sock, {"undo"}, "").empty() && read9P(sock, {"params", "vcf1", "cutoff"}) == "1800\n");
                CHECK(write9P(sock, {"gesture"}, "wave").find("begin or end") != std::string::npos);
                CHECK(write9P(sock, {"gesture"}, "end").empty());                   // none open: fine
                CHECK(write9P(sock, {"params", "vcf1", "cutoff"}, "800").empty());  // as the steps below expect
            }
            // a whole patch is one step
            CHECK(
                write9P(sock, {"patch"}, "format = 1\n[parameters]\nvcf1.cutoff = 300\n[cables]\nvcf1.res = lfo1.out\n")
                    .empty());
            CHECK(read9P(sock, {"history"}).find("> patch\n") != std::string::npos);
            CHECK(write9P(sock, {"undo"}, "").empty());
            CHECK(read9P(sock, {"params", "vcf1", "cutoff"}) == "800\n" &&
                  read9P(sock, {"params", "vcf1", "res"}) == "0.5\n" &&
                  read9P(sock, {"cables"}).find("vcf1.res=") == std::string::npos);
            std::printf("undo/redo over 9P: %zu steps\n",
                        static_cast<std::size_t>(std::count(history.begin(), history.end(), '\n')));
        }
    }

    // Instance a's 9P socket (<pid>-1.sock), for the window files of S7.12.
    std::string sockA;
    for (const auto& candidate : ourSockets())
    {
        if (candidate.size() > 7 && candidate.compare(candidate.size() - 7, 7, "-1.sock") == 0)
        {
            sockA = candidate;
        }
    }
    // T-S7.12-pictures: without a window /preset and /view say so.
    if (!sockA.empty())
    {
        CHECK(write9P(sockA, {"preset"}, "Flute").find("no window open") != std::string::npos);
        CHECK(read9P(sockA, {"view"}) == "no window\n");
    }

    // 5. Editor, only with a display (CI runners on Linux have none).
    if (juce::Desktop::getInstance().getDisplays().displays.size() > 0 && a->hasEditor())
    {
        std::unique_ptr<juce::AudioProcessorEditor> editor(a->createEditorAndMakeActive());
        CHECK(editor != nullptr);
        if (editor != nullptr)
        {
            std::printf("editor: %d x %d\n", editor->getWidth(), editor->getHeight());
            CHECK(editor->getWidth() > 600 && editor->getHeight() > 400);
            {  // T-S6.49-window: the first window fits the screen (at least 1280 x 720).
                const auto screen =
                    juce::Desktop::getInstance().getDisplays().getPrimaryDisplay()->userBounds.toNearestInt();
                CHECK(editor->getWidth() <= std::max(1280, screen.getWidth() * 9 / 10) &&
                      editor->getHeight() <= std::max(720, screen.getHeight() * 9 / 10));
                if (!sockA.empty())
                {  // a chosen size stays at a View size change and comes back with the project
                    // (1400 x 800, less on a small screen: the macOS CI runner)
                    const auto kept = lmw::ui::keptWindow({1400, 800}, {screen.getWidth(), screen.getHeight()});
                    const int w = editor->getWidth(), h = editor->getHeight();
                    CHECK(write9P(sockA, {"view"}, "size 1400 800\ncompact on\ngap 10").empty());
                    CHECK(editor->getWidth() == kept.w && editor->getHeight() == kept.h);
                    CHECK(write9P(sockA, {"view"}, "compact off\ngap 5").empty());
                    CHECK(editor->getWidth() == kept.w && editor->getHeight() == kept.h);
                    juce::MemoryBlock project;
                    a->getStateInformation(project);
                    auto c = vst3.createInstanceFromDescription(desc, sampleRate, blockSize, error);
                    CHECK(c != nullptr);
                    if (c != nullptr)
                    {
                        c->setStateInformation(project.getData(), static_cast<int>(project.getSize()));
                        juce::MessageManager::getInstance()->runDispatchLoopUntil(50);
                        std::unique_ptr<juce::AudioProcessorEditor> again(c->createEditorAndMakeActive());
                        CHECK(again != nullptr && again->getWidth() == kept.w && again->getHeight() == kept.h);
                        if (again != nullptr)
                        {
                            std::printf("editor after save and load: %d x %d\n", again->getWidth(), again->getHeight());
                        }
                        again.reset();
                        c.reset();
                    }
                    CHECK(write9P(sockA, {"view"}, "size " + std::to_string(w) + " " + std::to_string(h)).empty());
                }
            }
            // T-S6.16-window: in a host the editor opens at the size the rack needs (normal view, keyboard shown:
            // 1496 x 874 without the standalone title bar) and can be resized.
            std::printf("editor resizable: %d\n", editor->isResizable() ? 1 : 0);
            CHECK(editor->isResizable());
            // T-S7.12-pictures: /preset as the Presets menus, /view, /snapshot (a PNG of the editor's size).
            if (!sockA.empty())
            {
                CHECK(write9P(sockA, {"preset"}, "flute").empty());
                CHECK(read9P(sockA, {"params", "voice", "count"}) == "1\n" &&
                      read9P(sockA, {"params", "lfo1", "delay"}) == "0.4\n");
                // T-S5.55-scales: an instrument brings its scale, or Off; with Keep scale it leaves the user's
                CHECK(write9P(sockA, {"preset"}, "Santur (Shur)").empty() &&
                      read9P(sockA, {"scale"}).rfind("on\nroot D\na4 440\nname = Dastgah Shur\n", 0) == 0);
                CHECK(write9P(sockA, {"preset"}, "flute").empty() &&
                      read9P(sockA, {"scale"}) == "off\nroot C\na4 440\n");
                CHECK(write9P(sockA, {"preset"}, "scale rast").empty() &&
                      write9P(sockA, {"view"}, "keep_scale on").empty());
                CHECK(write9P(sockA, {"preset"}, "Santur (Shur)").empty() &&
                      read9P(sockA, {"scale"}).rfind("on\nroot C\na4 440\nname = Maqam Rast\n", 0) == 0);
                CHECK(write9P(sockA, {"view"}, "keep_scale off").empty() &&
                      write9P(sockA, {"preset"}, "flute").empty());
                CHECK(write9P(sockA, {"preset"}, "scale Kazoo").find("no scale named") != std::string::npos);
                CHECK(write9P(sockA, {"preset"}, "vcf2 Flute").empty());
                CHECK(write9P(sockA, {"preset"}, "Tutorial 3").empty() &&
                      read9P(sockA, {"params", "vcf1", "cutoff"}) == "1000\n");
                CHECK(write9P(sockA, {"preset"}, "Kazoo").find("no instrument preset named Kazoo") !=
                      std::string::npos);
                CHECK(write9P(sockA, {"preset"}, "vcf1 Nope").find("no vcf1 preset") != std::string::npos);
                const auto view = read9P(sockA, {"view"});
                CHECK(view.rfind("tab Synth\nsize ", 0) == 0);
                CHECK(view.find("\npanel ") != std::string::npos && view.find(" VCF 1\n") != std::string::npos);
                CHECK(view.find("keyboard off") != std::string::npos ||
                      view.find(" keyboard\n") != std::string::npos);  // "area x y w h keyboard"
                CHECK(view.find("\nscales ") != std::string::npos &&
                      view.find("\nrings ") != std::string::npos);  // S6.20 (not changed here: config)
                CHECK(view.find("\nlayout_default factory\n") !=
                      std::string::npos);  // T-S6.44-default: no own default in a new HOME
                CHECK(view.find("\nscroll ") != std::string::npos &&
                      write9P(sockA, {"view"}, "scroll 0 0").empty());  // S6.21
                CHECK(view.find("\nsines 1\n") != std::string::npos &&
                      view.find("\noperator 1\n") != std::string::npos);  // S5.42 / S5.48
                CHECK(write9P(sockA, {"view"}, "sines 2").empty() && write9P(sockA, {"view"}, "operator 3").empty());
                {
                    const auto v = read9P(sockA, {"view"});
                    CHECK(v.find("\nsines 2\n") != std::string::npos && v.find("\noperator 3\n") != std::string::npos);
                }
                CHECK(write9P(sockA, {"view"}, "sines 1").empty() && write9P(sockA, {"view"}, "operator 1").empty());
                {  // T-S6.46-header: Menu at the left, the tab box, Effects, Sound routing; no title / Hide / Reset
                   // button.
                    const auto headerOf = [&]
                    {
                        const auto v = read9P(sockA, {"view"});
                        const auto at = v.find("\nheader ");
                        return at == std::string::npos ? std::string()
                                                       : v.substr(at + 8, v.find('\n', at + 1) - at - 8);
                    };
                    const auto h = headerOf();
                    std::printf("header: %s\n", h.c_str());
                    CHECK(h.rfind("Menu Tab Effects Routing Patch ", 0) == 0 &&
                          h.find("Presets Load Save View") != std::string::npos);
                    CHECK(h.find("Patch Session CPU Undo") !=
                          std::string::npos);  // T-S7.19-header (LMW_SESSION_ANYWHERE)
                    CHECK(write9P(sockA, {"view"}, "tab matrix").empty());
                    CHECK(write9P(sockA, {"view"}, "press effects").empty());
                    CHECK(read9P(sockA, {"view"}).rfind("tab Effects\n", 0) == 0 &&
                          headerOf().find("Effects* ") != std::string::npos);
                    CHECK(write9P(sockA, {"view"}, "press routing").empty());
                    CHECK(read9P(sockA, {"view"}).rfind("tab Sound routing\n", 0) == 0 &&
                          headerOf().find("Routing* ") != std::string::npos);
                    CHECK(write9P(sockA, {"view"}, "press routing")
                              .empty());  // pressed: back to the tab before (Effects)
                    CHECK(read9P(sockA, {"view"}).rfind("tab Effects\n", 0) == 0);
                    CHECK(write9P(sockA, {"view"}, "press effects").empty());  // and from there back to the Matrix
                    CHECK(read9P(sockA, {"view"}).rfind("tab Matrix\n", 0) == 0);
                    CHECK(write9P(sockA, {"view"}, "press nothing").find("bad press") != std::string::npos);
                    {  // T-S6.50-striptabs: the strip's tab buttons on every tab, the shown one pressed
                        const auto stripOf = [&]
                        {
                            const auto v = read9P(sockA, {"view"});
                            const auto at = v.find("\nstrip_tabs ");
                            return at == std::string::npos ? std::string()
                                                           : v.substr(at + 12, v.find('\n', at + 1) - at - 12);
                        };
                        const auto s1 = stripOf();
                        CHECK(s1 == "Synth Schematic Matrix* Notes");
                        CHECK(write9P(sockA, {"view"}, "press strip Schematic").empty());
                        CHECK(read9P(sockA, {"view"}).rfind("tab Schematic\n", 0) == 0 &&
                              stripOf() == "Synth Schematic* Matrix Notes");
                        CHECK(write9P(sockA, {"view"}, "tab Drums").empty() &&
                              stripOf() == "Synth Schematic Matrix Notes");  // every tab
                        CHECK(write9P(sockA, {"view"}, "press strip Notes").empty() &&
                              read9P(sockA, {"view"}).rfind("tab Notes\n", 0) == 0);
                        CHECK(write9P(sockA, {"layer"}, "Flute").empty() &&
                              write9P(sockA, {"view"}, "tab Synth 2").empty());
                        const auto s2 = stripOf();
                        CHECK(s2 == "Synth_1 Synth_2* Schematic_2 Matrix_2 Notes");
                        CHECK(write9P(sockA, {"view"}, "press strip Schematic_2").empty() &&
                              read9P(sockA, {"view"}).rfind("tab Schematic 2\n", 0) == 0);
                        {  // T-S6.51-back: on Synth 2 the FM 6 tab edits Synth 2; Back to Schematic 2
                            CHECK(write9P(sockA, {"view"}, "tab FM 6").empty() &&
                                  read9P(sockA, {"view"}).rfind("tab FM 6\n", 0) == 0);
                            const auto v = read9P(sockA, {"view"});
                            CHECK(v.find("\nstrip_back Schematic_2\n") != std::string::npos);
                            CHECK(stripOf() == "Synth_1 Synth_2 Schematic_2 Matrix_2 Notes");  // still Synth 2
                            const auto before = read9P(sockA, {"params", "fm6", "level"});
                            CHECK(write9P(sockA, {"params", "fm6", "level"}, "0.37").empty());
                            CHECK(write9P(sockA, {"view"}, "press strip back").empty() &&
                                  read9P(sockA, {"view"}).rfind("tab Schematic 2\n", 0) == 0);
                            CHECK(write9P(sockA, {"view"}, "tab Synth").empty());  // Synth 1: its own level
                            const auto one = read9P(sockA, {"params", "fm6", "level"});
                            CHECK(one == before);
                            CHECK(write9P(sockA, {"view"}, "tab Synth 2").empty() &&
                                  read9P(sockA, {"params", "fm6", "level"}).rfind("0.37", 0) == 0);
                            CHECK(write9P(sockA, {"view"}, "tab Additive").empty() &&
                                  read9P(sockA, {"view"}).find("\nstrip_back Synth_2\n") != std::string::npos);
                            CHECK(write9P(sockA, {"view"}, "press strip back").empty() &&
                                  read9P(sockA, {"view"}).rfind("tab Synth 2\n", 0) == 0);
                            std::printf("fm6 level: Synth 1 %s, Synth 2 0.37\n", one.c_str());
                        }
                        CHECK(write9P(sockA, {"view"}, "press strip Synth_1").empty() &&
                              read9P(sockA, {"view"}).rfind("tab Synth\n", 0) == 0 &&
                              stripOf() == "Synth* Synth_2 Schematic Matrix Notes");  // a LAYER sound: Synth 2 too
                        CHECK(write9P(sockA, {"layer"}, "off").empty() &&
                              write9P(sockA, {"view"}, "tab matrix").empty());
                        CHECK(stripOf() == "Synth Schematic Matrix* Notes");  // no LAYER sound: no Synth 2
                        CHECK(write9P(sockA, {"view"}, "press strip Kazoo").find("bad press") != std::string::npos);
                        std::printf("strip tabs: %s / Synth 2: %s\n", s1.c_str(), s2.c_str());
                    }
                    // T-S6.48-matrix: collapsed groups over /view; a cable opens its group; one with a cable stays open
                    const auto collapsedNow = [&]
                    {
                        const auto v = read9P(sockA, {"view"});
                        const auto at = v.find("\nmatrix collapsed ");
                        return at == std::string::npos ? std::string("?")
                                                       : v.substr(at + 18, v.find('\n', at + 1) - at - 18);
                    };
                    std::printf("matrix collapsed: %s\n", collapsedNow().c_str());
                    CHECK(write9P(sockA, {"view"}, "matrix expand all").empty() && collapsedNow() == "none");
                    CHECK(write9P(sockA, {"view"}, "matrix collapse unused").empty());
                    CHECK(collapsedNow().find("steps1") != std::string::npos &&
                          collapsedNow().find("vcf1") == std::string::npos);
                    CHECK(write9P(sockA, {"view"}, "matrix expand steps1").empty() &&
                          collapsedNow().find("steps1") == std::string::npos);
                    CHECK(write9P(sockA, {"view"}, "matrix expand steps1").find("not collapsed") != std::string::npos);
                    CHECK(write9P(sockA, {"view"}, "matrix collapse steps1").empty() &&
                          collapsedNow().find("steps1") != std::string::npos);
                    CHECK(write9P(sockA, {"cables"}, "vcf1.cutoff=steps1.cv@0.5").empty());  // the cable opens steps1
                    for (int k = 0; k < 10 && collapsedNow().find("steps1") != std::string::npos; ++k)
                    {
                        juce::MessageManager::getInstance()->runDispatchLoopUntil(100);
                    }
                    CHECK(collapsedNow().find("steps1") == std::string::npos);
                    CHECK(write9P(sockA, {"view"}, "matrix collapse steps1").find("cannot collapse") !=
                          std::string::npos);
                    CHECK(write9P(sockA, {"cables"}, "clear").empty());
                    CHECK(write9P(sockA, {"view"}, "matrix shrink").find("bad matrix") != std::string::npos);
                    CHECK(write9P(sockA, {"view"}, "tab synth").empty());
                }
                {  // T-S5.50-tab (Phase 110): the FM 6 tab; /view names and sets the selected operator.
                    CHECK(write9P(sockA, {"view"}, "tab fm 6").empty());
                    auto v = read9P(sockA, {"view"});
                    CHECK(v.rfind("tab FM 6\n", 0) == 0 && v.find("\nfm6_operator 1\n") != std::string::npos);
                    CHECK(write9P(sockA, {"view"}, "fm6_operator 4").empty());
                    v = read9P(sockA, {"view"});
                    CHECK(v.find("\nfm6_operator 4\n") != std::string::npos);
                    CHECK(!write9P(sockA, {"view"}, "fm6_operator 7").empty());
                    // T-S5.50-columns (Phase 120): an ENV preset onto one operator's five times, one undo step.
                    CHECK(write9P(sockA, {"view"}, "fm6_env 2 piano").empty());
                    CHECK(read9P(sockA, {"params", "fm6", "attack2"}) == "0.002\n" &&
                          read9P(sockA, {"params", "fm6", "decay2"}) == "3\n" &&
                          read9P(sockA, {"params", "fm6", "sustain2"}) == "0\n" &&
                          read9P(sockA, {"params", "fm6", "release2"}) == "0.5\n" &&
                          read9P(sockA, {"params", "fm6", "attack1"}) != "0.002\n");
                    CHECK(write9P(sockA, {"undo"}, "").empty() && read9P(sockA, {"params", "fm6", "decay2"}) != "3\n");
                    CHECK(!write9P(sockA, {"view"}, "fm6_env 2 Nonsense").empty() &&
                          !write9P(sockA, {"view"}, "fm6_env 9 Piano").empty());
                    // T-S5.50-compact (Phase 121): the page follows View size; narrow fits a 1280 window's tab.
                    const auto fm6Page = [&]
                    {
                        const auto t = read9P(sockA, {"view"});
                        const auto at = t.find("\nfm6_page ");
                        int w = 0, h = 0;
                        if (at != std::string::npos)
                        {
                            std::sscanf(t.c_str() + at, "\nfm6_page %d %d", &w, &h);
                        }
                        return std::pair<int, int>{w, h};
                    };
                    const auto normalPage = fm6Page();
                    CHECK(write9P(sockA, {"view"}, "compact on").empty());
                    juce::MessageManager::getInstance()->runDispatchLoopUntil(200);
                    const auto compactPage = fm6Page();
                    std::printf("fm6 page: normal %d x %d, compact %d x %d\n", normalPage.first, normalPage.second,
                                compactPage.first, compactPage.second);
                    CHECK(normalPage == std::make_pair(1760, 664) && compactPage == std::make_pair(1236, 528));
                    CHECK(write9P(sockA, {"view"}, "compact off").empty());
                    juce::MessageManager::getInstance()->runDispatchLoopUntil(200);
                    // T-S5.50-feedback (Phase 124): /view says where the feedback goes, from -> to
                    const auto fm6Feedback = [&](const char* algorithmText)
                    {
                        CHECK(write9P(sockA, {"params", "fm6", "algorithm"}, algorithmText).empty());
                        const auto t = read9P(sockA, {"view"});
                        const auto at = t.find("\nfm6_feedback ");
                        return at == std::string::npos ? std::string()
                                                       : t.substr(at + 14, t.find('\n', at + 1) - at - 14);
                    };
                    const auto fb1 = fm6Feedback("1"), fb2 = fm6Feedback("2"), fb4 = fm6Feedback("4"),
                               fb6 = fm6Feedback("6"), fb32 = fm6Feedback("32");
                    std::printf("fm6 feedback: 1: %s, 2: %s, 4: %s, 6: %s, 32: %s\n", fb1.c_str(), fb2.c_str(),
                                fb4.c_str(), fb6.c_str(), fb32.c_str());
                    CHECK(fb1 == "6 6" && fb2 == "2 2" && fb4 == "4 6" && fb6 == "5 6" && fb32 == "6 6");
                    CHECK(fm6Feedback("1") == "6 6");
                    // T-S5.50-host (Phase 111): /preset "fm6 <name>" sets the plan and the operators, not On; one undo
                    // step; Init after it leaves nothing of it; /presets lists them.
                    CHECK(write9P(sockA, {"preset"}, "fm6 E-piano").empty());
                    CHECK(read9P(sockA, {"params", "fm6", "algorithm"}) == "5\n" &&
                          read9P(sockA, {"params", "fm6", "ratio4"}) == "14\n" &&
                          read9P(sockA, {"params", "fm6", "on"}) == "Off\n");
                    CHECK(write9P(sockA, {"undo"}, "").empty() &&
                          read9P(sockA, {"params", "fm6", "algorithm"}) == "1\n");
                    CHECK(write9P(sockA, {"preset"}, "fm6 log drum").empty() &&
                          read9P(sockA, {"params", "fm6", "fixed5"}) == "On\n");
                    CHECK(write9P(sockA, {"preset"}, "fm6 Init").empty() &&
                          read9P(sockA, {"params", "fm6", "fixed5"}) == "Off\n" &&
                          read9P(sockA, {"params", "fm6", "level2"}) == "0\n" &&
                          read9P(sockA, {"params", "fm6", "level1"}) == "1\n");
                    CHECK(write9P(sockA, {"preset"}, "fm6 No such").find("no fm6 preset") != std::string::npos);
                    CHECK(read9P(sockA, {"presets"}).find("fm6\t\tGlass pad\n") != std::string::npos);
                    // T-S5.52-host: the algorithm as connections, read and wired over /view; the parameters follow, one
                    // undo step; a preset carries its own.
                    {
                        const auto route = [&]
                        {
                            const auto now = read9P(sockA, {"view"});
                            const auto at = now.find("\nfm6 route ");
                            return at == std::string::npos ? std::string("?")
                                                           : now.substr(at + 11, now.find('\n', at + 1) - at - 11);
                        };
                        CHECK(route() == "6>5 5>4 4>3 3>out 2>1 1>out fb 6>6");
                        CHECK(write9P(sockA, {"view"}, "fm6 route 6>5 5>3 5>out 3>out fb 4>6").empty() &&
                              route() == "6>5 5>3 5>out 3>out fb 4>6");
                        CHECK(read9P(sockA, {"params", "fm6", "algorithm"}) == "Custom\n" &&
                              read9P(sockA, {"params", "fm6", "route5"}) == "to 3 Out\n" &&
                              read9P(sockA, {"params", "fm6", "route1"}) == "none\n" &&
                              read9P(sockA, {"params", "fm6", "feedbackfrom"}) == "4\n" &&
                              read9P(sockA, {"params", "fm6", "feedbackto"}) == "6\n");
                        CHECK(write9P(sockA, {"undo"}, "").empty() &&
                              read9P(sockA, {"params", "fm6", "algorithm"}) == "1\n" &&
                              read9P(sockA, {"params", "fm6", "route5"}) == "to 4\n");
                        CHECK(!write9P(sockA, {"view"}, "fm6 route 3>5").empty() &&
                              !write9P(sockA, {"view"}, "fm6 route").empty() && route().rfind("6>5 5>4", 0) == 0);
                        CHECK(write9P(sockA, {"params", "fm6", "algorithm"}, "Custom").empty() &&
                              write9P(sockA, {"params", "fm6", "route6"}, "to 1 2").empty() &&
                              route().rfind("6>2 6>1 5>4", 0) == 0);
                        CHECK(write9P(sockA, {"preset"}, "fm6 Init").empty() && route().rfind("6>5 5>4", 0) == 0);
                    }
                    // T-S7.21-range: the natural range above the notes; the notes stay the user's.
                    CHECK(write9P(sockA, {"preset"}, "Celesta").empty() &&
                          write9P(sockA, {"view"}, "tab notes").empty());
                    CHECK(read9P(sockA, {"view"}).find("\ninstrument Celesta: most natural from C4 to C8.") !=
                          std::string::npos);
                    CHECK(write9P(sockA, {"preset"}, "Acid bass").empty());
                    CHECK(read9P(sockA, {"view"}).find("\ninstrument ") == std::string::npos);
                    CHECK(write9P(sockA, {"preset"}, "Default").empty());
                    CHECK(read9P(sockA, {"view"}).find("\ninstrument ") == std::string::npos);
                }
                {  // T-S5.49-tab (Phase 102): the Steps tab shows the pattern; /view names the selected step.
                    CHECK(write9P(sockA, {"steps"}, "t1 = C4/8 E4+G4/16t").empty());
                    CHECK(write9P(sockA, {"view"}, "tab steps").empty());
                    juce::MessageManager::getInstance()->runDispatchLoopUntil(200);  // the tab's timer
                    const auto v = read9P(sockA, {"view"});
                    const auto at = v.find("\nsteps track ");
                    const auto line =
                        at == std::string::npos ? std::string() : v.substr(at + 1, v.find('\n', at + 1) - at - 1);
                    std::printf("steps tab: %s\n", line.c_str());
                    CHECK(v.rfind("tab Steps\n", 0) == 0 && v.find(" steps\n") != std::string::npos);
                    CHECK(line == "steps track 1 step 1 of 2 C4/8");
                    CHECK(write9P(sockA, {"steps"}, "clear").empty());
                    juce::MessageManager::getInstance()->runDispatchLoopUntil(200);  // the tab's timer
                    CHECK(read9P(sockA, {"view"}).find("\nsteps track 1 step 0 of 0\n") != std::string::npos);
                    // T-S5.49-rec (103-G): a preset sets the pattern and the gate scale; /presets lists them
                    CHECK(write9P(sockA, {"preset"}, "steps Berlin school").empty());
                    const auto berlin = read9P(sockA, {"steps"});
                    CHECK(berlin.find("t1 = C2/16@110 C3/16@70") != std::string::npos &&
                          berlin.find("\nt3 =\n") != std::string::npos);
                    CHECK(read9P(sockA, {"params", "steps", "gatescale"}) == "0.7\n");
                    CHECK(write9P(sockA, {"preset"}, "steps No such").find("no steps preset") != std::string::npos);
                    CHECK(read9P(sockA, {"presets"}).find("steps\t\tWalking bass\n") != std::string::npos);
                    // the tab follows step record (an arm over 9P): the selection is the record point
                    CHECK(write9P(sockA, {"steps"}, "record 2").empty());
                    juce::MessageManager::getInstance()->runDispatchLoopUntil(200);
                    const auto rv = read9P(sockA, {"view"});
                    std::printf("steps tab record: %s\n",
                                rv.substr(rv.find("\nsteps track ") + 1,
                                          rv.find('\n', rv.find("\nsteps track ") + 1) - rv.find("\nsteps track ") - 1)
                                    .c_str());
                    CHECK(rv.find("\nsteps track 2 step 4 of 4 D4/1%95 record 2\n") != std::string::npos);
                    CHECK(write9P(sockA, {"steps"}, "record off").empty() &&
                          write9P(sockA, {"steps"}, "clear").empty());
                    CHECK(write9P(sockA, {"undo"}, "").empty() &&
                          write9P(sockA, {"undo"}, "").empty());  // clear, preset
                    CHECK(read9P(sockA, {"params", "steps", "gatescale"}) == "1\n");
                    CHECK(write9P(sockA, {"view"}, "tab synth").empty());
                    // T-S5.49-panel (Phase 108): one STEPS panel on Synth, one block on the Schematic, no pop-up.
                    CHECK(read9P(sockA, {"view"}).find(" STEPS\n") != std::string::npos);
                    CHECK(write9P(sockA, {"view"}, "tab schematic").empty());
                    const auto sv = read9P(sockA, {"view"});
                    CHECK(sv.find(" STEPS\n") != std::string::npos && sv.find(" STEPS 1\n") == std::string::npos);
                    CHECK(write9P(sockA, {"view"}, "edit STEPS").find("its own tab") != std::string::npos);
                    CHECK(write9P(sockA, {"view"}, "tab synth").empty());
                }
                // T-S6.32-scope: the SCOPE panel; off by default, on and off over /view (also the config file).
                CHECK(view.find(" SCOPE\n") != std::string::npos && view.find("\nscope off\n") != std::string::npos);
                CHECK(write9P(sockA, {"view"}, "scope on").empty() &&
                      read9P(sockA, {"view"}).find("\nscope on\n") != std::string::npos);
                CHECK(write9P(sockA, {"view"}, "scope maybe").find("bad scope") != std::string::npos);
                CHECK(write9P(sockA, {"view"}, "scope off").empty() &&
                      read9P(sockA, {"view"}).find("\nscope off\n") != std::string::npos);
                CHECK(read9P(sockA, {"params", "scope", "time"}) == "20 ms\n");
                CHECK(write9P(sockA, {"view"}, "move NOISE sideways").find("bad move") != std::string::npos);
                CHECK(write9P(sockA, {"view"}, "move NOPE left").find("unknown panel") != std::string::npos);
                {  // T-S7.19-layout (S7.19 S–V): a rack move is one undo step "Rack layout", recorded as a "rack" line,
                    // replayed (the same order), and undone with "Replay" after Exit.
                    const auto wait = [](int ms)
                    {
                        juce::MessageManager::getInstance()->runDispatchLoopUntil(ms);
                    };
                    const auto noiseAt = [&]
                    {
                        const auto v = read9P(sockA, {"view"});
                        const auto e = v.find(" NOISE\n");
                        if (e == std::string::npos)
                        {
                            return -1;
                        }
                        const auto b = v.rfind("\npanel ", e) + 7;
                        return std::atoi(v.c_str() + b);
                    };
                    const int before = noiseAt();
                    CHECK(read9P(sockA, {"view"}).find("\nsession_button \xe2\x97\x8b") !=
                          std::string::npos);  // T-S7.19-header: ○ (off)
                    CHECK(write9P(sockA, {"session"}, "on").empty());
                    wait(150);
                    CHECK(read9P(sockA, {"view"}).find("\nsession_button \xe2\x97\x8f") !=
                          std::string::npos);  // ● m:ss (recording)
                    const auto status = read9P(sockA, {"session"});
                    CHECK(write9P(sockA, {"view"}, "move NOISE right").empty());  // as the title bar's Right key
                    wait(150);
                    const int moved = noiseAt();
                    const auto history = read9P(sockA, {"history"});
                    std::printf("rack layout: NOISE x %d -> %d\n", before, moved);
                    CHECK(before > 0 && moved > before && history.find("> Rack layout\n") != std::string::npos);
                    CHECK(write9P(sockA, {"undo"}, "").empty());
                    wait(150);
                    CHECK(noiseAt() == before);
                    CHECK(write9P(sockA, {"redo"}, "").empty());
                    wait(150);
                    CHECK(noiseAt() == moved);
                    CHECK(write9P(sockA, {"session"}, "flush").empty());
                    const auto dir = juce::File::getSpecialLocation(juce::File::userDocumentsDirectory)
                                         .getChildFile("LMW-Synth Sessions");
                    const auto name = juce::String(status.substr(10, status.find(' ', 10) - 10));
                    const auto text = dir.getChildFile(name).loadFileAsString();
                    CHECK(text.contains(" S rack \n") || text.contains(" S rack\n"));  // the dump: the default layout
                    CHECK(text.contains(" U Rack layout\n") && text.contains(" R Rack layout\n"));
                    CHECK(write9P(sockA, {"session"}, "off").empty());
                    CHECK(write9P(sockA, {"undo"}, "").empty());  // back to the default, then replayed
                    wait(150);
                    CHECK(noiseAt() == before);
                    CHECK(write9P(sockA, {"session"}, ("replay " + name).toStdString()).empty());
                    wait(1500);
                    const int replayed = noiseAt();
                    // T-S7.19-picture: the replay bar and the lamp as /view areas while replaying, gone after Exit.
                    CHECK(read9P(sockA, {"view"}).find(" replay\n") != std::string::npos);
                    CHECK(read9P(sockA, {"view"}).find(" session\n") != std::string::npos);
                    CHECK(read9P(sockA, {"view"}).find("\nsession_button \xe2\x96\xb6") !=
                          std::string::npos);  // T-S7.19-header: ▶ (Replay)
                    CHECK(write9P(sockA, {"session"}, "exit").empty());
                    wait(150);
                    CHECK(read9P(sockA, {"view"}).find(" replay\n") == std::string::npos);
                    std::printf("rack layout replayed: NOISE x %d\n", replayed);
                    CHECK(noiseAt() == moved);                    // Exit keeps the replayed layout
                    CHECK(write9P(sockA, {"undo"}, "").empty());  // "Replay": your own layout
                    wait(150);
                    CHECK(noiseAt() == before);
                    // T-S7.19-thisreplay: "replay current" = the first file of this run, "replay last" = the newest.
                    for (const char* which : {"replay current", "replay last"})
                    {
                        CHECK(write9P(sockA, {"session"}, which).empty());
                        wait(300);
                        const auto st = read9P(sockA, {"session"});
                        std::printf("%s: %s", which, st.c_str());
                        CHECK(st.rfind("replaying ", 0) == 0 && st.find(name.toStdString()) != std::string::npos);
                        CHECK(write9P(sockA, {"session"}, "exit").empty() && write9P(sockA, {"undo"}, "").empty());
                        wait(150);
                    }
                    CHECK(noiseAt() == before);
                    dir.deleteRecursively();
                    CHECK(write9P(sockA, {"session"}, "replay current").find("no session file") !=
                          std::string::npos);  // none left
                }
                // (keyboard and compact are not changed here: they are also written to the user's config file)
                CHECK(write9P(sockA, {"view"}, "tab schematic\nsize 1600 900\npointer away\nfocus none\n").empty());
                const auto view2 = read9P(sockA, {"view"});
                std::printf("view after a change: %s", view2.substr(0, view2.find("compact")).c_str());
                CHECK(view2.rfind("tab Schematic\nsize 1600 900\n", 0) == 0 &&
                      view2.find(" LFO 1\n") != std::string::npos && view2.find("area ") != std::string::npos &&
                      view2.find(" VCF 1\n") != std::string::npos);
                // T-S6.31-fxschematic: the Schematic tab has EFFECTS and no effect blocks; the Effects tab's switch.
                CHECK(view2.find(" EFFECTS\n") != std::string::npos && view2.find(" COMB\n") == std::string::npos);
                // Effects tab (user 2026-11-28: one view): the panels, the effects matrix and the effects Schematic
                // below them.
                CHECK(write9P(sockA, {"view"}, "tab effects\n").empty());
                const auto view3 = read9P(sockA, {"view"});
                CHECK(view3.find(" fxschematic\n") != std::string::npos &&
                      view3.find(" fxmatrix\n") != std::string::npos && view3.find(" SYNTH\n") != std::string::npos &&
                      view3.find(" MAIN\n") != std::string::npos && view3.find(" VCF 1\n") == std::string::npos);
                CHECK(write9P(sockA, {"view"}, "fxview schematic").find("bad view line") != std::string::npos);
                CHECK(write9P(sockA, {"view"}, "tab schematic\n").empty());
                CHECK(write9P(sockA, {"view"}, "tab Piano").find("unknown tab") != std::string::npos);
                CHECK(write9P(sockA, {"view"}, "zoom 2").find("bad view line") != std::string::npos);
                {  // T-S6.38-synth2 (editor): the 2-pages need a LAYER sound; entering edits the layer, another page
                   // leaves.
                    CHECK(write9P(sockA, {"layer"}, "off").empty());
                    CHECK(write9P(sockA, {"view"}, "tab Synth 2").find("Synth 2 sound first") != std::string::npos);
                    CHECK(write9P(sockA, {"layer"}, "Flute").empty() &&
                          write9P(sockA, {"view"}, "tab Matrix 2").empty());
                    CHECK(read9P(sockA, {"view"}).rfind("tab Matrix 2\n", 0) == 0 &&
                          read9P(sockA, {"layer"}) == "Flute\nediting Synth 2\n");
                    CHECK(write9P(sockA, {"view"}, "tab Schematic 2").empty() &&
                          read9P(sockA, {"layer"}) == "Flute\nediting Synth 2\n");
                    CHECK(write9P(sockA, {"undo"}, "").empty());  // entering undone: the editor follows
                    juce::MessageManager::getInstance()->runDispatchLoopUntil(400);  // its timer
                    CHECK(read9P(sockA, {"layer"}) == "Flute\n" &&
                          read9P(sockA, {"view"}).rfind("tab Schematic\n", 0) == 0);
                    CHECK(write9P(sockA, {"view"}, "tab Synth 2").empty() &&
                          write9P(sockA, {"view"}, "tab Effects").empty());
                    CHECK(read9P(sockA, {"layer"}) == "Flute\n");  // Effects: the true main sound
                    CHECK(write9P(sockA, {"layer"}, "off").empty() &&
                          write9P(sockA, {"view"}, "tab schematic").empty());
                }
                {  // T-S6.39-routing: the Sound routing page (also without Synth 2), its area; Effects without LAYER.
                    CHECK(write9P(sockA, {"view"}, "tab Sound routing").empty());
                    const auto rv = read9P(sockA, {"view"});
                    CHECK(rv.rfind("tab Sound routing\n", 0) == 0 && rv.find(" routing\n") != std::string::npos);
                    CHECK(read9P(sockA, {"layer"}) == "off\n");  // the page does not edit Synth 2
                    CHECK(write9P(sockA, {"layer"}, "Flute").empty() &&
                          write9P(sockA, {"view"}, "tab Sound routing").empty());
                    CHECK(read9P(sockA, {"layer"}) == "Flute\n");
                    CHECK(write9P(sockA, {"view"}, "tab Effects").empty());
                    const auto fx = read9P(sockA, {"view"});
                    CHECK(fx.find(" LAYER\n") == std::string::npos && fx.find(" COMB\n") != std::string::npos);
                    CHECK(write9P(sockA, {"layer"}, "off").empty() &&
                          write9P(sockA, {"view"}, "tab schematic").empty());
                }
                {  // T-S6.33-hide: the default patch with Hide unused — no-effect panels not listed, passing / KEYS /
                   // OUT kept.
                    CHECK(write9P(sockA, {"preset"}, "Default").empty() &&
                          write9P(sockA, {"view"}, "tab synth").empty());
                    CHECK(read9P(sockA, {"view"}).find("\nunused show\n") != std::string::npos);
                    CHECK(write9P(sockA, {"view"}, "unused hide").empty());
                    const auto hv = read9P(sockA, {"view"});
                    CHECK(hv.find("\nunused hide\n") != std::string::npos);
                    for (const char* gone :
                         {" VCO 2\n", " VCO 3\n", " NOISE\n", " LFO 1\n", " LFO 2\n", " MVCA 1\n", " SCOPE\n"})
                    {
                        CHECK(hv.find(gone) == std::string::npos);
                    }
                    for (const char* kept : {" VCO 1\n", " KEYS\n", " OUT\n", " FORMANT\n", " VCA\n", " MIXER\n"})
                    {
                        CHECK(hv.find(kept) != std::string::npos);
                    }
                    CHECK(write9P(sockA, {"params", "mix", "vco2"}, "0.5").empty());  // live: VCO 2 has an effect now
                    juce::MessageManager::getInstance()->runDispatchLoopUntil(
                        300);  // the editor timer: use, then hidden set
                    CHECK(read9P(sockA, {"view"}).find(" VCO 2\n") != std::string::npos);
                    // T-S5.49-panel (Phase 108): STEPS hidden while it has no effect; a cable or Run shows it.
                    CHECK(hv.find(" STEPS\n") == std::string::npos);
                    const auto stepsShown = [&]
                    {
                        juce::MessageManager::getInstance()->runDispatchLoopUntil(300);
                        return read9P(sockA, {"view"}).find(" STEPS\n") != std::string::npos;
                    };
                    CHECK(write9P(sockA, {"cables"}, "vco1.pitch=steps4.cv").empty() &&
                          stepsShown());  // the last track counts
                    CHECK(write9P(sockA, {"cables"}, "clear").empty() && !stepsShown());
                    CHECK(write9P(sockA, {"steps"}, "run").empty() && stepsShown());
                    CHECK(write9P(sockA, {"steps"}, "stop").empty() && !stepsShown());
                    CHECK(write9P(sockA, {"view"}, "unused maybe").find("bad unused") != std::string::npos);
                    CHECK(write9P(sockA, {"view"}, "unused show").empty() &&
                          read9P(sockA, {"view"}).find(" LFO 2\n") != std::string::npos);
                }
                {  // T-S6.34-view: the view size per direction and the panel gap (HOME is a scratch one: config writes
                   // are safe).
                    const auto panel = [&](const std::string& v, const std::string& title)
                    {
                        const auto at = v.find(" " + title + "\n");
                        std::array<int, 4> r{-1, -1, -1, -1};
                        if (at == std::string::npos)
                        {
                            return r;
                        }
                        const auto start = v.rfind("panel ", at);
                        std::sscanf(v.c_str() + start, "panel %d %d %d %d", &r[0], &r[1], &r[2], &r[3]);
                        return r;
                    };
                    CHECK(write9P(sockA, {"view"}, "tab synth").empty());
                    const auto n0 = read9P(sockA, {"view"});
                    CHECK(n0.find("\ncompact off\n") != std::string::npos && n0.find("\ngap 5\n") != std::string::npos);
                    const auto vcf = panel(n0, "VCF 1"), vcf2 = panel(n0, "VCF 2");
                    std::printf("normal: VCF 1 %d x %d, VCF 2 at %d\n", vcf[2], vcf[3], vcf2[0]);
                    CHECK(vcf[2] > 0 && vcf2[0] - (vcf[0] + vcf[2]) == 5);  // the gap between them
                    const int cols = vcf[2] / 80;
                    CHECK(vcf[2] == cols * 80 && vcf[3] == 222);
                    for (const auto& [mode, w, h] :
                         {std::tuple{"h", 60, 222}, {"v", 80, 170}, {"on", 60, 170}, {"large", 100, 278}})
                    {
                        CHECK(write9P(sockA, {"view"}, std::string("compact ") + mode).empty());
                        const auto v = read9P(sockA, {"view"});
                        const auto p = panel(v, "VCF 1");
                        std::printf("compact %s: VCF 1 %d x %d\n", mode, p[2], p[3]);
                        CHECK(v.find(std::string("\ncompact ") + mode + "\n") != std::string::npos);
                        CHECK(p[2] == cols * w && p[3] == h);
                    }
                    CHECK(write9P(sockA, {"view"}, "compact maybe").find("bad compact") != std::string::npos);
                    CHECK(write9P(sockA, {"view"}, "compact off\ngap 10").empty());
                    {
                        const auto v = read9P(sockA, {"view"});
                        const auto a1 = panel(v, "VCF 1"), a2 = panel(v, "VCF 2");
                        CHECK(v.find("\ngap 10\n") != std::string::npos && a2[0] - (a1[0] + a1[2]) == 10 &&
                              a1[3] == 222);
                    }
                    CHECK(write9P(sockA, {"view"}, "gap 7").find("bad gap") != std::string::npos);
                    CHECK(write9P(sockA, {"view"}, "gap 0").empty());  // user 2026-11-29: the panels touch
                    {
                        const auto v = read9P(sockA, {"view"});
                        const auto a1 = panel(v, "VCF 1"), a2 = panel(v, "VCF 2");
                        CHECK(v.find("\ngap 0\n") != std::string::npos && a2[0] == a1[0] + a1[2]);
                    }
                    CHECK(write9P(sockA, {"view"}, "gap 5").empty() &&
                          read9P(sockA, {"view"}).find("\ngap 5\n") != std::string::npos);
                }
                {  // T-S6.35-popup: a module's panel from the Schematic tab.
                    CHECK(read9P(sockA, {"view"}).find("\nedit none\n") != std::string::npos);
                    CHECK(write9P(sockA, {"view"}, "edit VCF 1").find("Schematic tab only") !=
                          std::string::npos);  // on Synth
                    CHECK(write9P(sockA, {"view"}, "tab schematic\nedit VCF 1").empty());
                    auto v = read9P(sockA, {"view"});
                    CHECK(v.find("\nedit VCF 1\n") != std::string::npos &&
                          v.find(" edit VCF 1\n") != std::string::npos);
                    {  // next to its block, inside the Schematic's area
                        int bx = 0, by = 0, bw = 0, bh = 0, px = 0, py = 0, pw = 0, ph = 0;
                        const auto blk = v.rfind("panel ", v.find(" VCF 1\n", v.find(" schematic\n")));
                        std::sscanf(v.c_str() + blk, "panel %d %d %d %d", &bx, &by, &bw, &bh);
                        std::sscanf(v.c_str() + v.rfind("area ", v.find(" edit VCF 1\n")), "area %d %d %d %d", &px, &py,
                                    &pw, &ph);
                        std::printf("edit VCF 1: block %d %d %d %d, pop-up %d %d %d %d\n", bx, by, bw, bh, px, py, pw,
                                    ph);
                        CHECK(bw > 0 && pw >= 5 * 80 &&
                              (px >= bx + bw || px + pw <= bx));  // beside the block, not over it
                    }
                    CHECK(write9P(sockA, {"params", "vcf1", "res"}, "0.4")
                              .empty());  // the same parameter as the Synth tab
                    CHECK(read9P(sockA, {"params", "vcf1", "res"}) == "0.4\n");
                    CHECK(write9P(sockA, {"view"}, "edit MIXER").empty() &&
                          read9P(sockA, {"view"}).find("\nedit MIXER\n") != std::string::npos);  // one at a time
                    {  // T-S6.45-popupbuttons: the title-bar buttons of the panel, Page one setting, Modular in step.
                        CHECK(read9P(sockA, {"view"}).find("\nedit_buttons none\n") !=
                              std::string::npos);  // MIXER: none
                        CHECK(write9P(sockA, {"view"}, "edit OUT").empty());
                        CHECK(read9P(sockA, {"view"}).find("\nedit_buttons modular=off\n") != std::string::npos);
                        CHECK(write9P(sockA, {"params", "patch", "modular"}, "On").empty());
                        CHECK(read9P(sockA, {"view"}).find("\nedit_buttons modular=on\n") != std::string::npos);
                        CHECK(write9P(sockA, {"params", "patch", "modular"}, "Off").empty());
                        CHECK(write9P(sockA, {"view"}, "edit ENV 2 \xe2\x86\x92 VCF").empty());
                        CHECK(read9P(sockA, {"view"}).find("\nedit_buttons presets page=Basic\n") != std::string::npos);
                        CHECK(write9P(sockA, {"view"}, "env 2 time")
                                  .empty());  // the Synth tab's page: the pop-up follows
                        juce::Thread::sleep(300);
                        const auto v2 = read9P(sockA, {"view"});
                        CHECK(v2.find("\nedit_buttons presets page=Time\n") != std::string::npos &&
                              v2.find("\nedit ENV 2 \xe2\x86\x92 VCF\n") != std::string::npos);
                        CHECK(write9P(sockA, {"view"}, "env 2 basic").empty());
                        // S5.53: ENV 3 / ENV 4 have the pages too
                        CHECK(write9P(sockA, {"view"}, "env 4 shape").empty() &&
                              write9P(sockA, {"view"}, "env 4 basic").empty() &&
                              !write9P(sockA, {"view"}, "env 5 basic").empty());
                    }
                    CHECK(write9P(sockA, {"view"}, "edit Piano").find("unknown panel") != std::string::npos);
                    CHECK(write9P(sockA, {"view"}, "edit none").empty() &&
                          read9P(sockA, {"view"}).find("\nedit none\n") != std::string::npos);
                    CHECK(write9P(sockA, {"view"}, "edit scope")
                              .empty());  // SCOPE with its screen; a tab change closes it
                    CHECK(write9P(sockA, {"view"}, "tab synth").empty() &&
                          read9P(sockA, {"view"}).find("\nedit none\n") != std::string::npos);
                    CHECK(write9P(sockA, {"params", "vcf1", "res"}, "0").empty());
                }
                const auto png = read9P(sockA, {"snapshot"});
                CHECK(png.size() > 1000 && png.compare(0, 8, "\x89PNG\r\n\x1a\n") == 0);
                std::printf("snapshot: %zu bytes\n", png.size());
                {  // T-S7.18-modules: /modules lists every parameter (/info) with a tooltip and every socket, as
                   // docs/modules.json.
                    const auto ids = [](const juce::var& doc)
                    {
                        std::set<std::string> params, sockets;
                        bool tips = true;
                        for (const auto* key : {"panels", "views"})
                        {
                            if (const auto* list = doc[key].getArray())
                            {
                                for (const auto& m : *list)
                                {
                                    if (const auto* st = m["settings"].getArray())
                                    {
                                        for (const auto& x : *st)
                                        {
                                            params.insert(x["id"].toString().toStdString());
                                            tips = tips && x["tip"].toString().trim().isNotEmpty();
                                        }
                                    }
                                    if (const auto* so = m["sockets"].getArray())
                                    {
                                        for (const auto& x : *so)
                                        {
                                            sockets.insert(x["name"].toString().toStdString());
                                        }
                                    }
                                }
                            }
                        }
                        return std::tuple{params, sockets, tips};
                    };
                    const auto live = juce::JSON::parse(juce::String(read9P(sockA, {"modules"})));
                    const auto [params, sockets, tips] = ids(live);
                    std::set<std::string> info;
                    const auto infoVar = juce::JSON::parse(juce::String(read9P(sockA, {"info"})));
                    if (const auto* list = infoVar.getArray())
                    {
                        for (const auto& x : *list)
                        {
                            info.insert(x["id"].toString().toStdString());
                        }
                    }
                    std::printf("modules: %zu settings, %zu sockets\n", params.size(), sockets.size());
                    CHECK(params == info && tips);
                    const auto saved = juce::JSON::parse(juce::File(LMW_SOURCE_DIR "/docs/modules.json"));
                    const auto [savedParams, savedSockets, savedTips] = ids(saved);
                    CHECK(savedParams == params &&
                          savedSockets == sockets);  // else: scripts/modules-doc.py fetch, write
                    (void)savedTips;
                }
            }
        }
    }
    else
    {
        std::printf("editor: skipped (no display)\n");
    }

    a->releaseResources();
    b->releaseResources();
    a.reset();
    b.reset();
    CHECK(countOurSockets() == 0);  // sockets removed with their instances

    std::printf(failures == 0 ? "T-S9.2-host: all passed\n" : "T-S9.2-host: %d failure(s)\n", failures);
    return failures == 0 ? 0 : 1;
}
