// SPDX-License-Identifier: AGPL-3.0-or-later
// Spec S7.19 (Phase 92): the session recorder (standalone). While switched on (Menu › Session › Record sessions,
// config.ini) it writes every note played, every change of the sound (the undo keys, S6.14, polled at most every
// 10 ms), SEQ / DRUMS Run, the view (tab, pop-up, scroll), undo / redo, and a clock line each minute to text files
// (src/ui/Session.h) in Documents/LMW-Synth Sessions: a full dump at each file start and after a load; a new file after
// session_minutes or session_file_mb; files compressed (gzip) once the synth has been idle for 2 minutes and the machine
// is at rest; the oldest deleted beyond session_keep_mb / session_keep_days. Replay drives the sound and the view from
// a file (.gz read directly), the next file of the same session following; one undo step "Replay" brings back the sound
// from before. Message thread, but the compression thread.
#pragma once
#include "PluginProcessor.h"
#include "ui/Config.h"
#include "ui/Session.h"
#include <atomic>
#include <memory>
#include <thread>

class SessionRecorder final : private juce::Timer {
public:
    explicit SessionRecorder(LMWSynthProcessor& p);
    ~SessionRecorder() override;

    void configure(const lmw::ui::Settings& s);          // folder, limits and the switch (config.ini)
    static juce::File defaultFolder();                    // Documents/LMW-Synth Sessions
    juce::File folder() const { return dir; }

    bool enabled() const noexcept { return on; }
    void setEnabled(bool enable, bool save = true);       // save: into config.ini as session_record
    bool recording() const noexcept { return out != nullptr; }
    juce::File currentFile() const { return file; }
    // Spec S7.19 AP / AQ: the first file written in this run (or its .gz), none before recording; the newest file in
    // the folder; replayCurrent() the first, else the newest (empty: nothing to replay).
    juce::File thisSessionFile() const;
    juce::File lastSessionFile() const;
    juce::File replayCurrent() const { const auto f = thisSessionFile(); return f != juce::File() ? f : lastSessionFile(); }
    double fileMs() const;                                // time in the file being written

    // Replay (P a).
    juce::String startReplay(const juce::File& f);        // error text, or empty
    void stopReplay();                                    // X a: Exit (the replayed sound kept; undo "Replay")
    void setPaused(bool p);
    // Transport (Phase 94, S7.19 W–AD).
    void stop();                                          // W a: halt and back to the start of the file (bar stays)
    void skip(double ms);                                 // Z a: ±10 s / ±1 min
    bool jumpChange(bool next);                           // Z a: the previous / next change; false: none
    juce::String goTo(const juce::String& text);          // AA a: m:ss, h:mm:ss or @hh:mm; error text or empty
    void toStart();                                       // AB a: 0:00 of the first file of the chain
    bool otherFile(bool next);                            // AC a: the previous / next file of the chain; false: none
    bool hasOtherFile(bool next) const;
    std::vector<lmw::ui::session::Mark> marks() const;    // AA a: the Events menu, the slider's ticks
    void seek(double ms);
    void setSpeed(double s);
    bool replaying() const noexcept { return replay != nullptr; }
    bool paused() const noexcept { return replayPaused; }
    double position() const;
    double length() const;
    double speed() const noexcept { return replaySpeed; }
    juce::String replayName() const;
    juce::String replayClock() const { return clockOfDay; }   // the last clock line passed
    juce::String lastStep() const { return lastStepText; }

    std::string statusText() const;                       // 9P /session
    std::string command(const std::string& text);         // 9P /session written; error text or empty
    void stepDone(const std::string& name, bool redo);    // from undo() / redo()
    std::uint32_t version() const noexcept { return serial; }   // changes with the state shown (the editor)
    void flushNow();                                      // the file written up to now (tests, 9P "flush")

private:
    void timerCallback() override;
    void openFile(const juce::String& after);
    void closeFile();
    void write(const lmw::ui::session::Event& e);
    void writeDump(double ms);
    lmw::ui::session::State soundNow() const;
    void pollSound(double now, bool force = false);
    void pollView(double now);
    void drainNotes();
    void maintain(double now);                            // compression, cleanup
    void cleanup();
    void replayTick(double now);
    bool loadReplay(const juce::File& f, juce::String& error);
    juce::File chainFile(const std::string& base) const;  // the file of that name (plain or .gz) beside the replayed one
    bool openNextFile();                                  // the file whose header names this one; false: none
    juce::File nextFile() const;                          // that file (only the headers read), or none
    static std::string headerAfter(const juce::File& f);  // the "after" name in a file's header (.gz too)
    void applyKeys(const lmw::ui::session::State& keys);
    void applyView(const std::string& line);
    void allNotesOff();
    void setFlags();
    double wallMs() const { return juce::Time::getMillisecondCounterHiRes(); }
    static juce::String nowText();

    LMWSynthProcessor& proc;
    juce::File dir;
    bool on = false;
    double minutes = lmw::ui::session::defaultMinutes;
    std::uint64_t fileBytesMax = lmw::ui::session::defaultMaxFileBytes;
    std::uint64_t keepBytes = lmw::ui::session::defaultKeepBytes;
    double keepDays = lmw::ui::session::defaultKeepDays;
    std::uint32_t serial = 0;

    // Recording.
    std::unique_ptr<juce::FileOutputStream> out;
    juce::File file;
    juce::File runFirst;                                  // S7.19 AP: the first file of this run
    double fileStart = 0.0, lastFlush = 0.0, lastPoll = 0.0, lastViewPoll = 0.0, nextClock = 0.0;
    std::uint64_t bytes = 0, seenChanges = ~0ull;
    std::uint32_t seenLoads = 0;
    bool seenSeq = false, seenDrums = false;
    lmw::ui::session::Changes changes;
    std::map<std::string, std::string> viewSeen;

    // Compression and cleanup (I a, L a).
    double lastActivity = 0.0, lastMaintain = 0.0;
    std::uint64_t activityChanges = 0;
    std::thread packer;
    std::atomic<bool> packing{false};
    bool cleanupDue = true;

    // Replay.
    struct Replay {
        juce::File file;
        lmw::ui::session::File data;
        std::size_t next = 0;
    };
    std::unique_ptr<Replay> replay;
    bool replayPaused = false;
    double replaySpeed = 1.0, startWall = 0.0, startPos = 0.0;
    juce::String clockOfDay, lastStepText;
};
