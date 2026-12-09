// SPDX-License-Identifier: AGPL-3.0-or-later
// Spec S5.37 (Phase 63): PLAYER — Standard MIDI files (type 0 and 1) read into one list of notes in seconds (the tempo
// map applied, all tracks merged, channel 10 — drums — left out), and played back in time: tempo %, transpose, loop,
// a jump, every note released at Stop or a jump. Pure C++, no JUCE. MidiPlayer runs on the audio thread (no
// allocation); readMidiFile on the message thread.
#pragma once
#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace lmw::dsp {

struct MidiNote {
    double time = 0.0;                 // seconds from the start (at 100 % tempo)
    bool on = true;
    std::uint8_t note = 60, channel = 1;   // channel 1..16
    float velocity = 0.0f;             // 0..1 (note-on)
};

struct MidiSong {
    std::vector<MidiNote> events;      // in time order; a note-off before a note-on at the same time
    double length = 0.0;               // seconds (the last event)
    int tracks = 0, notes = 0, maxAtOnce = 0, format = 0;
    int drumHits = 0;                  // Spec S5.39: channel 10 note-ons (played on DRUMS)
};

namespace midifile_detail {
struct Reader {
    std::string_view d;
    std::size_t p = 0;
    bool ok = true;
    std::uint8_t byte() { if (p >= d.size()) { ok = false; return 0; } return static_cast<std::uint8_t>(d[p++]); }
    std::uint32_t be(int n) { std::uint32_t v = 0; for (int i = 0; i < n; ++i) v = (v << 8) | byte(); return v; }
    std::uint32_t vlq() {
        std::uint32_t v = 0;
        for (int i = 0; i < 4; ++i) { const auto b = byte(); v = (v << 7) | (b & 0x7Fu); if ((b & 0x80u) == 0) return v; }
        ok = false;
        return v;
    }
};
} // namespace midifile_detail

// Reads a Standard MIDI file; nothing (and `error` set) when it is not one or uses SMPTE time.
inline std::optional<MidiSong> readMidiFile(std::string_view data, std::string* error = nullptr) {
    using midifile_detail::Reader;
    const auto fail = [error](const char* why) { if (error != nullptr) *error = why; return std::optional<MidiSong>(); };
    Reader r{data};
    if (data.substr(0, 4) != "MThd") return fail("Not a MIDI file (no MThd header).");
    r.p = 4;
    const auto headerLength = r.be(4);
    const int format = static_cast<int>(r.be(2)), tracks = static_cast<int>(r.be(2));
    const auto division = r.be(2);
    r.p = 8 + headerLength;
    if (!r.ok || format > 2) return fail("This MIDI file has an unknown format.");
    if ((division & 0x8000u) != 0 || division == 0) return fail("MIDI files timed in SMPTE frames are not supported.");
    struct Raw { std::uint64_t tick; int order; bool on; std::uint8_t note, channel, velocity; };
    std::vector<Raw> raw;
    std::vector<std::pair<std::uint64_t, std::uint32_t>> tempos{{0, 500000}};   // tick, microseconds per quarter
    int order = 0;
    for (int t = 0; t < tracks && r.ok && r.p + 8 <= data.size(); ++t) {
        if (data.substr(r.p, 4) != "MTrk") { r.p += 4; r.p += r.be(4); --t; continue; }   // an unknown chunk: skipped
        r.p += 4;
        const auto length = r.be(4);
        const auto end = std::min<std::size_t>(data.size(), r.p + length);
        std::uint64_t tick = 0;
        std::uint8_t status = 0;
        while (r.ok && r.p < end) {
            tick += r.vlq();
            auto b = r.byte();
            if (b == 0xFF) {                                         // meta: tempo, end of track, the rest skipped
                const auto type = r.byte();
                const auto len = r.vlq();
                if (type == 0x51 && len == 3) tempos.emplace_back(tick, r.be(3));
                else r.p += len;
                if (type == 0x2F) break;
                continue;
            }
            if (b == 0xF0 || b == 0xF7) { r.p += r.vlq(); continue; }   // SysEx
            if ((b & 0x80u) != 0) status = b; else --r.p;           // running status: b was data
            const std::uint8_t kind = status & 0xF0u, channel = static_cast<std::uint8_t>((status & 0x0Fu) + 1);
            if (kind == 0x80 || kind == 0x90) {
                const auto note = r.byte(), velocity = r.byte();
                const bool on = kind == 0x90 && velocity > 0;
                if (channel != 10 || on) raw.push_back({tick, order++, on, note, channel, velocity});   // S5.39: drum hits kept (no offs)
            } else if (kind == 0xA0 || kind == 0xB0 || kind == 0xE0) { r.byte(); r.byte(); }
            else if (kind == 0xC0 || kind == 0xD0) { r.byte(); }
            else { r.ok = false; }
        }
        r.p = end;
    }
    if (!r.ok && raw.empty()) return fail("The MIDI file is damaged.");
    std::stable_sort(tempos.begin(), tempos.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
    std::stable_sort(raw.begin(), raw.end(), [](const Raw& a, const Raw& b) {
        if (a.tick != b.tick) return a.tick < b.tick;
        if (a.on != b.on) return !a.on;                              // offs first at the same tick
        return a.order < b.order;
    });
    // Ticks to seconds over the tempo map.
    const auto seconds = [&](std::uint64_t tick) {
        double s = 0.0;
        std::uint64_t at = 0;
        std::uint32_t us = 500000;
        for (const auto& [t, tempo] : tempos) {
            if (t >= tick) break;
            s += static_cast<double>(t - at) * us / 1e6 / division;
            at = t;
            us = tempo;
        }
        return s + static_cast<double>(tick - at) * us / 1e6 / division;
    };
    MidiSong song;
    song.format = format;
    song.tracks = tracks;
    std::array<int, 16 * 128> held{};
    int sounding = 0;
    for (const auto& e : raw) {
        if (e.channel == 10) {                                       // S5.39: a drum hit (for DRUMS), not counted as a note
            song.events.push_back({seconds(e.tick), true, e.note, e.channel, static_cast<float>(e.velocity) / 127.0f});
            ++song.drumHits;
            continue;
        }
        auto& h = held[static_cast<std::size_t>((e.channel - 1) * 128 + e.note)];
        if (e.on) { ++h; ++sounding; ++song.notes; song.maxAtOnce = std::max(song.maxAtOnce, sounding); }
        else if (h > 0) { --h; --sounding; }
        else continue;                                               // an off without an on
        song.events.push_back({seconds(e.tick), e.on, e.note, e.channel, e.on ? static_cast<float>(e.velocity) / 127.0f : 0.0f});
    }
    song.length = song.events.empty() ? 0.0 : song.events.back().time;
    return song;
}

// A note the player sends at `offset` samples into the block.
struct PlayerEvent {
    int offset = 0;
    bool on = true;
    int note = 60, channel = 1;
    float velocity = 0.0f;
};

class MidiPlayer {
public:
    void prepare(double sr) noexcept { sampleRate = sr > 0.0 ? sr : 48000.0; }
    double position() const noexcept { return pos; }
    bool playing() const noexcept { return run; }
    void play() noexcept { run = true; }
    // Stops (or pauses at the position) and releases every sounding note at `offset`.
    template <typename Emit> void stop(const MidiSong* song, int offset, Emit&& emit) noexcept {
        releaseAll(offset, emit);
        run = false;
        (void)song;
    }
    // Jumps to `seconds` (also back to 0): the sounding notes end there.
    template <typename Emit> void seek(const MidiSong* song, double seconds, int offset, Emit&& emit) noexcept {
        releaseAll(offset, emit);
        pos = std::max(0.0, seconds);
        next = 0;
        if (song != nullptr)
            while (next < song->events.size() && song->events[next].time < pos) ++next;
    }
    // Plays `n` samples: tempo 0.25..2 (x the file's), transpose semitones; at the end, loops or stops.
    template <typename Emit> void process(const MidiSong* song, int n, double tempo, int transpose, bool loop, Emit&& emit) noexcept {
        if (!run || song == nullptr || song->events.empty()) return;
        const double step = std::clamp(tempo, 0.25, 2.0) / sampleRate;
        for (int i = 0; i < n; ++i) {
            while (next < song->events.size() && song->events[next].time <= pos) {
                const auto& e = song->events[next++];
                if (e.channel == 10) { emit(PlayerEvent{i, true, e.note, 10, e.velocity}); continue; }   // S5.39: a drum hit
                const auto k = static_cast<std::size_t>((e.channel - 1) * 128 + e.note);   // by the file's note: the off
                if (e.on) {                                                               // ends what its on played
                    const int note = std::clamp(static_cast<int>(e.note) + transpose, 0, 127);
                    ++sounding[k];
                    playedAs[k] = static_cast<std::uint8_t>(note);
                    emit(PlayerEvent{i, true, note, e.channel, e.velocity});
                } else if (sounding[k] > 0) {
                    --sounding[k];
                    emit(PlayerEvent{i, false, playedAs[k], e.channel, 0.0f});
                }
            }
            if (next >= song->events.size()) {                   // the end
                releaseAll(i, emit);
                if (loop) { pos = 0.0; next = 0; continue; }
                run = false;
                pos = 0.0;
                next = 0;
                return;
            }
            pos += step;
        }
    }

private:
    template <typename Emit> void releaseAll(int offset, Emit&& emit) noexcept {
        for (std::size_t k = 0; k < sounding.size(); ++k)
            while (sounding[k] > 0) {
                --sounding[k];
                emit(PlayerEvent{offset, false, playedAs[k], static_cast<int>(k / 128) + 1, 0.0f});
            }
    }
    double sampleRate = 48000.0, pos = 0.0;
    std::size_t next = 0;
    bool run = false;
    std::array<std::uint8_t, 16 * 128> sounding{}, playedAs{};
};

} // namespace lmw::dsp
