// SPDX-License-Identifier: AGPL-3.0-or-later
// Spec S7.19 (Phase 92): the session recorder in the editor — Menu › Session, the "● Session m:ss" lamp, the replay bar
// (Play / Pause, Stop, position, speed, the file, the time of day, the last undo / redo step) and the cover that keeps
// the controls from being edited while a replay runs; PLAYER is greyed while the recorder is on.
#include "EditorShared.h"
#include "SessionRecorder.h"

namespace {
juce::String mss(double ms) { return juce::String(lmw::ui::session::clockText(ms)); }
}

LMWSynthEditor::ReplayBar::ReplayBar(LMWSynthEditor& e) : editor(e) {
    setTitle("Replay");
    playButton.setTooltip("Pause or go on with the replay (9P /session pause, play)");
    playButton.onClick = [this] {
        if (auto* s = editor.processor.session()) {
            if (s->paused() && s->position() >= s->length()) s->seek(0.0);   // at the end: from the start again
            s->setPaused(!s->paused());
        }
    };
    stopButton.setTooltip("Stop the replay: the sound stays as replayed; Undo \"Replay\" brings back yours");
    stopButton.onClick = [this] { editor.sessionMenu(3); };
    position.setSliderStyle(juce::Slider::LinearHorizontal);
    position.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
    position.setTitle("Replay position");
    position.setTooltip("Jump in the session file (the sound and view as they were then)");
    position.onDragEnd = [this] { if (auto* s = editor.processor.session()) s->seek(position.getValue()); };
    position.onValueChange = [this] {
        if (position.isMouseButtonDown()) return;          // a drag jumps once, at its end
        if (auto* s = editor.processor.session(); s != nullptr && std::abs(position.getValue() - s->position()) > 1500.0) s->seek(position.getValue());
    };
    speedBox.setTitle("Replay speed");
    speedBox.setTooltip("Replay speed");
    speedBox.addItem(juce::String::fromUTF8("\xc2\xbd\xc3\x97"), 1);
    speedBox.addItem(juce::String::fromUTF8("1\xc3\x97"), 2);
    speedBox.addItem(juce::String::fromUTF8("2\xc3\x97"), 3);
    speedBox.setSelectedId(2, juce::dontSendNotification);
    speedBox.onChange = [this] {
        if (auto* s = editor.processor.session()) s->setSpeed(speedBox.getSelectedId() == 1 ? 0.5 : speedBox.getSelectedId() == 3 ? 2.0 : 1.0);
    };
    info.setJustificationType(juce::Justification::centredLeft);
    for (juce::Component* c : {static_cast<juce::Component*>(&playButton), static_cast<juce::Component*>(&stopButton),
                               static_cast<juce::Component*>(&position), static_cast<juce::Component*>(&speedBox),
                               static_cast<juce::Component*>(&info)})
        addAndMakeVisible(c);
}

void LMWSynthEditor::ReplayBar::resized() {
    auto b = getLocalBounds().reduced(4, 2);
    playButton.setBounds(b.removeFromLeft(70));
    b.removeFromLeft(4);
    stopButton.setBounds(b.removeFromLeft(60));
    b.removeFromLeft(4);
    speedBox.setBounds(b.removeFromRight(70));
    b.removeFromRight(4);
    info.setBounds(b.removeFromRight(std::min(560, b.getWidth() / 2)));
    position.setBounds(b);
}

void LMWSynthEditor::ReplayBar::paint(juce::Graphics& g) {
    g.setColour(kFg);
    g.drawRect(getLocalBounds(), 1);
}

void LMWSynthEditor::ReplayBar::refresh() {
    auto* s = editor.processor.session();
    if (s == nullptr || !s->replaying()) return;
    const auto text = s->paused() ? juce::String("Play") : juce::String("Pause");
    if (playButton.getButtonText() != text) playButton.setButtonText(text);
    position.setRange(0.0, std::max(1.0, s->length()), 1.0);
    if (!position.isMouseButtonDown()) position.setValue(s->position(), juce::dontSendNotification);
    juce::String t = s->replayName() + "  " + mss(s->position()) + " / " + mss(s->length());
    if (s->replayClock().isNotEmpty()) t << "  (" << s->replayClock() << ")";
    if (s->lastStep().isNotEmpty()) t << "  " << s->lastStep();
    if (info.getText() != t) info.setText(t, juce::dontSendNotification);
}

bool LMWSynthEditor::sessionReplaying() const {
    return processor.session() != nullptr && processor.session()->replaying();
}

void LMWSynthEditor::updateSession() {
    auto* s = processor.session();
    if (s == nullptr) return;
    const bool rec = s->recording() && !s->replaying(), rep = s->replaying();
    // Q a: "● Session m:ss" white on dark red (#B00020, 7.4:1) while recording; "▶ Replay" while replaying.
    if (sessionLamp.isVisible() != (rec || rep)) { sessionLamp.setVisible(rec || rep); resized(); }
    if (rec || rep) {
        const auto text = rep ? juce::String::fromUTF8("\xe2\x96\xb6 Replay")
                              : juce::String::fromUTF8("\xe2\x97\x8f Session ") + mss(s->fileMs());
        if (sessionLamp.getText() != text) sessionLamp.setText(text, juce::dontSendNotification);
        const bool maxContrast = palette.minRatio >= 21.0;
        const juce::Colour red = maxContrast ? juce::Colour(kFg) : juce::Colour(0xffb00020);
        const juce::Colour onRed = maxContrast ? juce::Colour(kBg) : juce::Colour(0xffffffff);   // fixed on purpose (scan: allowed)
        sessionLamp.setColour(juce::Label::backgroundColourId, red);
        sessionLamp.setColour(juce::Label::textColourId, onRed);
        sessionLamp.setColour(juce::Label::outlineColourId, red);
        const auto tip = rep ? "Replaying " + s->replayName() : "Recording the session to " + s->currentFile().getFullPathName()
                                                                    + " (Menu > Session)";
        if (sessionLamp.getTooltip() != tip) sessionLamp.setTooltip(tip);
    }
    if (replayBar.isVisible() != rep) {
        replayBar.setVisible(rep);
        replayCover.setVisible(rep);
        if (rep) { replayBar.speedBox.setSelectedId(2, juce::dontSendNotification); replayCover.toFront(false); replayBar.toFront(false); }
        resized();
    }
    if (rep) replayBar.refresh();
    // O (decided): PLAYER off while the recorder is on.
    const bool off = processor.playerOff();
    if (off) {
        playerPlayButton.setEnabled(false);
        playerRecButton.setEnabled(false);
    } else if (!playerRecButton.isEnabled()) {
        playerRecButton.setEnabled(true);
    }
    const juce::String playTip = off ? "Off while the session is recorded (Menu > Session)"
                                     : "Play or stop the MIDI file (9P /player). In a DAW it plays while the host plays.";
    if (playerPlayButton.getTooltip() != playTip) playerPlayButton.setTooltip(playTip);
}

void LMWSynthEditor::sessionMenu(int item) {
    auto* s = processor.session();
    if (s == nullptr) return;
    if (item == 1) { s->setEnabled(!s->enabled()); settings.sessionRecord = s->enabled(); updateSession(); return; }
    if (item == 3) { s->stopReplay(); updateSession(); return; }
    if (item == 4) { s->folder().createDirectory(); s->folder().revealToUser(); return; }
    s->folder().createDirectory();
    chooser = std::make_unique<juce::FileChooser>("Replay a session", s->folder(), "*.lmwsession;*.lmwsession.gz");
    chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
        [safe = juce::Component::SafePointer<LMWSynthEditor>(this)](const juce::FileChooser& fc) {
            if (safe == nullptr || fc.getResult() == juce::File() || safe->processor.session() == nullptr) return;
            const auto error = safe->processor.session()->startReplay(fc.getResult());
            if (error.isNotEmpty()) safe->showError("Cannot replay this file", error);
            safe->updateSession();
        });
}
