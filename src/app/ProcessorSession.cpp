// SPDX-License-Identifier: AGPL-3.0-or-later
// Spec S7.19 (Phase 92): the session recorder's side of the audio thread — the notes played (keys, QWERTY, wheels,
// MIDI in as MIDI bytes; SEQ / SEQ 2 steps; DRUMS pattern hits) timed and sent to the message thread while it records,
// and replayed notes taken in at their time (MIDI bytes through handleMidi, steps through applySeqEvent, hits as drum
// triggers). The files, the polling of the sound and the replay itself: SessionRecorder.cpp.
#include "PluginProcessor.h"
#include <cmath>

void LMWSynthProcessor::sessionNote(int offset, SessNote n) noexcept
{
    if (!sessRecord.load(std::memory_order_relaxed))
    {
        return;
    }
    const double sr = getSampleRate() > 0.0 ? getSampleRate() : 48000.0;
    n.ms = blockWallMs + static_cast<double>(offset) * 1000.0 / sr;
    sessFromAudio.push(n);  // full: dropped (4096 notes in 10 ms is not playing)
}

void LMWSynthProcessor::sessionMidi(int offset, const unsigned char* data, int size) noexcept
{
    if (!sessRecord.load(std::memory_order_relaxed) || size < 1 || size > 3 || data[0] < 0x80 || data[0] >= 0xF0)
    {
        return;
    }
    SessNote n;
    n.kind = SessNote::Midi;
    n.size = static_cast<unsigned char>(size);
    for (int i = 0; i < size; ++i)
    {
        n.midi[static_cast<std::size_t>(i)] = data[i];
    }
    sessionNote(offset, n);
}

void LMWSynthProcessor::sessionReplay(int n) noexcept
{
    SessNote x;
    while (sessPendingCount < static_cast<int>(sessPending.size()) && sessToAudio.pop(x))
    {
        if (x.kind == SessNote::AllOff)
        {  // a jump, Pause or Stop: nothing left sounding
            sessPendingCount = 0;
            lmw::dsp::NoteEvent off;
            off.kind = lmw::dsp::NoteEvent::Kind::AllOff;
            applyNoteEvent(off);
            engine.setSustain(false);
            layerEngine.setSustain(false);
            audioToGui.push(off);
            continue;
        }
        sessPending[static_cast<std::size_t>(sessPendingCount++)] = x;
    }
    if (sessPendingCount == 0)
    {
        return;
    }
    const double sr = getSampleRate() > 0.0 ? getSampleRate() : 48000.0;
    const double end = blockWallMs + static_cast<double>(n) * 1000.0 / sr;
    int count = 0, keep = 0;
    for (int i = 0; i < sessPendingCount; ++i)
    {
        const auto& p = sessPending[static_cast<std::size_t>(i)];
        if (p.ms >= end || count >= static_cast<int>(replayEvents.size()))
        {
            sessPending[static_cast<std::size_t>(keep++)] = p;
            continue;
        }
        const int offset = std::clamp(static_cast<int>((p.ms - blockWallMs) * sr / 1000.0), 0, std::max(0, n - 1));
        if (p.kind == SessNote::Hit)
        {
            if (drumTriggerCount < static_cast<int>(drumTriggers.size()) && p.part >= 0 &&
                p.part < lmw::dsp::drumTracks)
            {
                drumTriggers[static_cast<std::size_t>(drumTriggerCount++)] = {offset, p.part, -1, p.velocity};
            }
            continue;
        }
        lmw::dsp::SeqEvent e;
        e.offset = offset;
        if (p.kind == SessNote::Midi)
        {  // part 3: MIDI bytes for handleMidi (applySeqEvent)
            e.part = 3;
            e.channel = p.size;
            e.note = p.midi[0] | (p.midi[1] << 8) | (p.midi[2] << 16);
            e.kind = lmw::dsp::SeqEvent::Kind::On;
        }
        else
        {
            e.part = p.part;
            e.kind = p.step == 0   ? lmw::dsp::SeqEvent::Kind::On
                     : p.step == 1 ? lmw::dsp::SeqEvent::Kind::Off
                                   : lmw::dsp::SeqEvent::Kind::Cv;
            e.note = p.note;
            e.velocity = p.velocity;
            e.pitch = p.pitch;
            e.gate = p.gate;
            e.accent = p.accent;
        }
        replayEvents[static_cast<std::size_t>(count++)] = e;
    }
    sessPendingCount = keep;
    mergeSeqEvents(replayEvents.data(), count);
}
