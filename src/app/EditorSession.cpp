// SPDX-License-Identifier: AGPL-3.0-or-later
// Spec S7.19 (Phase 92): the session recorder in the editor — Menu › Session, the "● Session m:ss" lamp, the replay bar
// (Phase 94, W–AD: Start, ±10 s, Play, Pause, Stop, previous / next change and file, Go to, Events, speed, Exit;
// the slider with load ticks; the file, the time of day, the last undo / redo step) and the cover that keeps
// the controls from being edited while a replay runs; PLAYER is greyed while the recorder is on.
#include "EditorShared.h"
#include "SessionRecorder.h"

namespace
{
juce::String mss(double ms)
{
    return juce::String(lmw::ui::session::clockText(ms));
}
}

LMWSynthEditor::ReplayBar::ReplayBar(LMWSynthEditor& e) : editor(e)
{
    setTitle("Replay");
    setWantsKeyboardFocus(true);  // AD a: the keys while the bar has the focus
    const auto u = [](const char* t)
    {
        return juce::String::fromUTF8(t);
    };
    const auto shift = []
    {
        return juce::ModifierKeys::currentModifiers.isShiftDown();
    };

    struct B
    {
        juce::TextButton& b;
        juce::String text, tip;
        std::function<void(SessionRecorder&)> f;
    };

    for (auto& [b, text, tip, f] :
         std::vector<B>{
             {startButton, u("|\xe2\x97\x80 Start"),
              "Back to 0:00 of the first file of the session (Home; 9P /session start)",
              [](SessionRecorder& s)
              {
                  s.toStart();
              }},
             {backButton, u("\xe2\x97\x80\xe2\x97\x80"), "Back 10 s, with Shift 1 min (Left; 9P /session back)",
              [shift](SessionRecorder& s)
              {
                  s.skip(shift() ? -60000.0 : -10000.0);
              }},
             {playButton, "Play", "Play the replay (Space; 9P /session play)",
              [](SessionRecorder& s)
              {
                  if (s.paused() && s.position() >= s.length())
                  {
                      s.seek(0.0);
                  }
                  s.setPaused(false);
              }},
             {pauseButton, "Pause", "Pause where it is (Space; 9P /session pause)",
              [](SessionRecorder& s)
              {
                  s.setPaused(true);
              }},
             {stopButton, "Stop",
              "Stop and go back to the start of the file; the replay stays open (Esc; 9P /session stop)",
              [](SessionRecorder& s)
              {
                  s.stop();
              }},
             {forwardButton, u("\xe2\x96\xb6\xe2\x96\xb6"),
              "Forward 10 s, with Shift 1 min (Right; 9P /session forward)",
              [shift](SessionRecorder& s)
              {
                  s.skip(shift() ? 60000.0 : 10000.0);
              }},
             {prevChangeButton, u("\xe2\x97\x80 Change"),
              "To the previous change of the sound (a fader, cable, load, undo; notes not counted)",
              [](SessionRecorder& s)
              {
                  s.jumpChange(false);
              }},
             {nextChangeButton, u("Change \xe2\x96\xb6"),
              "To the next change of the sound (a fader, cable, load, undo; notes not counted)",
              [](SessionRecorder& s)
              {
                  s.jumpChange(true);
              }},
             {prevFileButton, u("\xe2\x97\x80 File"), "To the file before this one in the session",
              [](SessionRecorder& s)
              {
                  s.otherFile(false);
              }},
             {nextFileButton, u("File \xe2\x96\xb6"), "To the file after this one in the session",
              [](SessionRecorder& s)
              {
                  s.otherFile(true);
              }},
         })
    {
        b.setButtonText(text);
        b.setTooltip(tip);
        b.setWantsKeyboardFocus(false);
        b.onClick = [this, f]
        {
            act(f);
        };
    }
    eventsButton.setTooltip("Jump to a load, a name change or an undo / redo step of this file");
    eventsButton.setWantsKeyboardFocus(false);
    eventsButton.onClick = [this]
    {
        showEvents();
    };
    exitButton.setTooltip(
        "Close the replay: the sound stays as replayed; Undo \"Replay\" brings back yours (9P /session exit)");
    exitButton.setWantsKeyboardFocus(false);
    exitButton.onClick = [this]
    {
        editor.sessionMenu(3);
    };
    goToLabel.setText("Go to", juce::dontSendNotification);
    goToLabel.setJustificationType(juce::Justification::centredRight);
    goToField.setTitle("Go to");
    goToField.setTooltip(
        "A moment: m:ss or h:mm:ss in the file, or @hh:mm the time of day; Return jumps (9P /session seek, at)");
    goToField.setTextToShowWhenEmpty("m:ss / @hh:mm", kFg.withAlpha(0.6f));
    goToField.onReturnKey = [this]
    {
        auto* s = editor.processor.session();
        if (s == nullptr)
        {
            return;
        }
        const auto error = s->goTo(goToField.getText());
        if (error.isNotEmpty())
        {
            info.setText(error, juce::dontSendNotification);
            return;
        }
        goToField.clear();
        grabKeyboardFocus();
    };
    goToField.onEscapeKey = [this]
    {
        goToField.clear();
        grabKeyboardFocus();
    };
    position.setSliderStyle(juce::Slider::LinearHorizontal);
    position.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
    position.setTitle("Replay position");
    position.setTooltip("Drag to a moment of the file (the sound and view as they were then); the ticks are loads");
    position.setWantsKeyboardFocus(false);
    position.textFromValueFunction = [](double v)
    {
        return mss(v);
    };
    position.setPopupDisplayEnabled(true, true, &editor);  // AB a: the time while dragged
    position.onDragEnd = [this]
    {
        if (auto* s = editor.processor.session())
        {
            s->seek(position.getValue());
        }
        grabKeyboardFocus();
    };
    position.onValueChange = [this]
    {
        if (position.isMouseButtonDown())
        {
            return;  // a drag jumps once, at its end
        }
        if (auto* s = editor.processor.session();
            s != nullptr && std::abs(position.getValue() - s->position()) > 1500.0)
        {
            s->seek(position.getValue());
        }
    };
    speedBox.setTitle("Replay speed");
    speedBox.setTooltip("Replay speed");
    speedBox.setWantsKeyboardFocus(false);
    speedBox.addItem(juce::String::fromUTF8("\xc2\xbd\xc3\x97"), 1);
    speedBox.addItem(juce::String::fromUTF8("1\xc3\x97"), 2);
    speedBox.addItem(juce::String::fromUTF8("2\xc3\x97"), 3);
    speedBox.setSelectedId(2, juce::dontSendNotification);
    speedBox.onChange = [this]
    {
        if (auto* s = editor.processor.session())
        {
            s->setSpeed(speedBox.getSelectedId() == 1 ? 0.5 : speedBox.getSelectedId() == 3 ? 2.0 : 1.0);
        }
    };
    info.setJustificationType(juce::Justification::centredLeft);
    for (juce::Component* c : std::initializer_list<juce::Component*>{
             &startButton, &backButton, &playButton, &pauseButton, &stopButton, &forwardButton, &prevChangeButton,
             &nextChangeButton, &prevFileButton, &nextFileButton, &goToLabel, &goToField, &eventsButton, &speedBox,
             &exitButton, &position, &info})
    {
        addAndMakeVisible(c);
    }
}

void LMWSynthEditor::ReplayBar::act(const std::function<void(SessionRecorder&)>& f)
{
    if (auto* s = editor.processor.session(); s != nullptr && s->replaying())
    {
        f(*s);
    }
    grabKeyboardFocus();
    refresh();
}

void LMWSynthEditor::ReplayBar::showEvents()
{
    auto* s = editor.processor.session();
    if (s == nullptr || !s->replaying())
    {
        return;
    }
    juce::PopupMenu menu;
    const auto list = s->marks();
    const std::size_t most = 400;  // a long file: the first ones (the slider reaches the rest)
    for (std::size_t i = 0; i < std::min(list.size(), most); ++i)
    {
        menu.addItem(static_cast<int>(i) + 1, mss(list[i].ms) + "  " + juce::String::fromUTF8(list[i].text.c_str()));
    }
    if (list.empty())
    {
        menu.addItem(-1, "(no events in this file)", false);
    }
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&eventsButton),
                       [safe = juce::Component::SafePointer<ReplayBar>(this), list](int r)
                       {
                           if (safe == nullptr || r <= 0 || static_cast<std::size_t>(r) > list.size())
                           {
                               return;
                           }
                           if (auto* rec = safe->editor.processor.session(); rec != nullptr && rec->replaying())
                           {
                               rec->seek(list[static_cast<std::size_t>(r) - 1].ms + 1.0);  // the event shown
                           }
                           safe->grabKeyboardFocus();
                       });
}

bool LMWSynthEditor::ReplayBar::keyPressed(const juce::KeyPress& key)
{
    auto* s = editor.processor.session();
    if (s == nullptr || !s->replaying())
    {
        return false;
    }
    const bool sh = key.getModifiers().isShiftDown();
    if (key.getKeyCode() == juce::KeyPress::spaceKey)
    {
        if (s->paused())
        {
            if (s->position() >= s->length())
            {
                s->seek(0.0);
            }
            s->setPaused(false);
        }
        else
        {
            s->setPaused(true);
        }
    }
    else if (key.getKeyCode() == juce::KeyPress::leftKey)
    {
        s->skip(sh ? -60000.0 : -10000.0);
    }
    else if (key.getKeyCode() == juce::KeyPress::rightKey)
    {
        s->skip(sh ? 60000.0 : 10000.0);
    }
    else if (key.getKeyCode() == juce::KeyPress::homeKey)
    {
        s->toStart();
    }
    else if (key.getKeyCode() == juce::KeyPress::escapeKey)
    {
        s->stop();  // Exit has no key (AD a)
    }
    else
    {
        return false;
    }
    refresh();
    return true;
}

void LMWSynthEditor::ReplayBar::resized()
{
    auto b = getLocalBounds().reduced(4, 2);
    auto top = b.removeFromTop(b.getHeight() / 2);
    b.removeFromTop(2);

    // Row 1: the transport (widths shrink together when the bar is narrow).
    struct W
    {
        juce::Component* c;
        int w;
    };

    const std::vector<W> row{{&startButton, 64},      {&backButton, 36},       {&playButton, 48},
                             {&pauseButton, 54},      {&stopButton, 48},       {&forwardButton, 36},
                             {&prevChangeButton, 74}, {&nextChangeButton, 74}, {&prevFileButton, 58},
                             {&nextFileButton, 58},   {&goToLabel, 46},        {&goToField, 104},
                             {&eventsButton, 62},     {&speedBox, 62},         {&exitButton, 50}};
    int total = 0;
    for (const auto& w : row)
    {
        total += w.w + 4;
    }
    const double k = std::min(1.0, top.getWidth() / static_cast<double>(std::max(1, total)));
    for (std::size_t i = 0; i < row.size(); ++i)
    {
        if (i + 1 == row.size())
        {
            row[i].c->setBounds(top.removeFromRight(juce::roundToInt(row[i].w * k)));
            break;
        }  // Exit at the right
        row[i].c->setBounds(top.removeFromLeft(juce::roundToInt(row[i].w * k)));
        top.removeFromLeft(4);
    }
    // Row 2: the slider (ticks under it, paint()) and the info.
    info.setBounds(b.removeFromRight(std::min(560, b.getWidth() / 2)));
    b.removeFromRight(6);
    position.setBounds(b.withTrimmedBottom(4));
}

void LMWSynthEditor::ReplayBar::paint(juce::Graphics& g)
{
    g.setColour(kFg);
    g.drawRect(getLocalBounds(), 1);
    // AB a: a tick under the slider for every dump (the file start, a load).
    const auto r = position.getBounds();
    for (const double t : ticks)
    {
        const float x = static_cast<float>(r.getX()) + static_cast<float>(position.getPositionOfValue(t));
        g.drawLine(x, static_cast<float>(r.getBottom() - 1), x, static_cast<float>(r.getBottom() + 4), 2.0f);
    }
}

void LMWSynthEditor::ReplayBar::refresh()
{
    auto* s = editor.processor.session();
    if (s == nullptr || !s->replaying())
    {
        return;
    }
    playButton.setEnabled(s->paused());  // Y a: the one without effect greyed
    pauseButton.setEnabled(!s->paused());
    const double before = position.getMaximum();
    position.setRange(0.0, std::max(1.0, s->length()), 1.0);
    if (!position.isMouseButtonDown())
    {
        position.setValue(s->position(), juce::dontSendNotification);
    }
    if (s->replayName() != filesFor || before != position.getMaximum())
    {  // a new file: its neighbours and ticks
        filesFor = s->replayName();
        prevFileButton.setEnabled(s->hasOtherFile(false));
        nextFileButton.setEnabled(s->hasOtherFile(true));
        ticks.clear();
        for (const auto& m : s->marks())
        {
            if (m.dump && m.ms > 0.5)
            {
                ticks.push_back(m.ms);
            }
        }
        repaint();
    }
    juce::String t = s->replayName() + "  " + mss(s->position()) + " / " + mss(s->length());
    if (s->replayClock().isNotEmpty())
    {
        t << "  (" << s->replayClock() << ")";
    }
    if (s->lastStep().isNotEmpty())
    {
        t << "  " << s->lastStep();
    }
    if (info.getText() != t && !(goToField.hasKeyboardFocus(false) && info.getText().startsWith("Go to")))
    {
        info.setText(t, juce::dontSendNotification);
    }
}

bool LMWSynthEditor::sessionReplaying() const
{
    return processor.session() != nullptr && processor.session()->replaying();
}

void LMWSynthEditor::updateSession()
{
    auto* s = processor.session();
    if (s == nullptr)
    {
        return;
    }
    const bool rec = s->recording() && !s->replaying(), rep = s->replaying();
    // Spec S7.19 AI–AN: the Session button, always shown (standalone). Off "○ Rec" as the other header buttons;
    // recording "● Rec m:ss" white on dark red (#B00020, 7.4:1); replaying "▶ Replay" in the same red; compact
    // view only the symbol (and the time); the ▾ marks the menu part (wide view).
    if (!sessionButton.isVisible())
    {
        sessionButton.setVisible(true);
        resized();
    }
    const bool compact = sessionButton.arrowW == 0;
    const auto u = [](const char* t)
    {
        return juce::String::fromUTF8(t);
    };
    auto text = rep   ? u(compact ? "\xe2\x96\xb6" : "\xe2\x96\xb6 Replay")                    // ▶
                : rec ? u(compact ? "\xe2\x97\x8f " : "\xe2\x97\x8f Rec ") + mss(s->fileMs())  // ●
                      : u(compact ? "\xe2\x97\x8b" : "\xe2\x97\x8b Rec");                      // ○
    if (!compact)
    {
        text += u(" \xe2\x96\xbe");  // ▾
    }
    if (sessionButton.getButtonText() != text)
    {
        sessionButton.setButtonText(text);
    }
    if (rec || rep)
    {
        const bool maxContrast = palette.minRatio >= 21.0;
        const juce::Colour red = maxContrast ? juce::Colour(kFg) : juce::Colour(0xffb00020);
        const juce::Colour onRed =
            maxContrast ? juce::Colour(kBg) : juce::Colour(0xffffffff);  // fixed on purpose (scan: allowed)
        sessionButton.setColour(juce::TextButton::buttonColourId, red);
        sessionButton.setColour(juce::TextButton::textColourOffId, onRed);
    }
    else
    {
        sessionButton.removeColour(juce::TextButton::buttonColourId);  // as the other header buttons
        sessionButton.removeColour(juce::TextButton::textColourOffId);
    }
    const juce::String tip =
        rep   ? "Replaying " + s->replayName() + ". Click for the Session menu (Exit replay)."
        : rec ? "Recording the session to " + s->currentFile().getFullPathName() +
                    ". Click to stop recording; right-click or the arrow for the Session menu."
              : juce::String("Session recorder: off. Click to record everything you play and change"
                             " (Menu > Session); right-click or the arrow for Replay and the folder.");
    if (sessionButton.getTooltip() != tip && !sessionButton.isMouseOver())
    {
        sessionButton.setTooltip(tip);
    }
    if (replayBar.isVisible() != rep)
    {
        replayBar.setVisible(rep);
        replayCover.setVisible(rep);
        if (rep)
        {
            replayBar.speedBox.setSelectedId(2, juce::dontSendNotification);
            replayCover.toFront(false);
            replayBar.toFront(false);
            replayBar.grabKeyboardFocus();  // S7.19 AD: the keys work at once
        }
        resized();
    }
    if (rep)
    {
        replayBar.refresh();
    }
    // O (decided): PLAYER off while the recorder is on.
    const bool off = processor.playerOff();
    if (off)
    {
        playerPlayButton.setEnabled(false);
        playerRecButton.setEnabled(false);
    }
    else if (!playerRecButton.isEnabled())
    {
        playerRecButton.setEnabled(true);
    }
    const juce::String playTip =
        off ? "Off while the session is recorded (Menu > Session)"
            : "Play or stop the MIDI file (9P /player). In a DAW it plays while the host plays.";
    if (playerPlayButton.getTooltip() != playTip)
    {
        playerPlayButton.setTooltip(playTip);
    }
}

// Spec S7.19 AI: the Session button's menu (the same items as Menu › Session).
void LMWSynthEditor::showSessionMenu()
{
    auto* s = processor.session();
    if (s == nullptr)
    {
        return;
    }
    juce::PopupMenu m;
    m.addItem(1, "Record sessions", !s->replaying(), s->enabled());
    m.addItem(5, s->thisSessionFile() != juce::File() ? "Replay this session" : "Replay last session",  // S7.19 AP / AQ
              s->replayCurrent() != juce::File());
    m.addItem(2, "Replay other...");
    m.addItem(3, "Exit replay", s->replaying());
    m.addItem(4, "Open sessions folder");
    m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&sessionButton),
                    [safe = juce::Component::SafePointer<LMWSynthEditor>(this)](int item)
                    {
                        if (safe != nullptr && item > 0)
                        {
                            safe->sessionMenu(item);
                        }
                    });
}

void LMWSynthEditor::sessionMenu(int item)
{
    auto* s = processor.session();
    if (s == nullptr)
    {
        return;
    }
    if (item == 1)
    {
        s->setEnabled(!s->enabled());
        settings.sessionRecord = s->enabled();
        updateSession();
        return;
    }
    if (item == 3)
    {
        s->stopReplay();
        updateSession();
        return;
    }
    if (item == 4)
    {
        s->folder().createDirectory();
        s->folder().revealToUser();
        return;
    }
    if (item == 5)
    {  // Spec S7.19 AP: this session (else the last), from the start
        const auto error = s->replayCurrent() == juce::File() ? juce::String("There is no session file yet.")
                                                              : s->startReplay(s->replayCurrent());
        if (error.isNotEmpty())
        {
            showError("Cannot replay the session", error);
        }
        updateSession();
        return;
    }
    s->folder().createDirectory();
    chooser = std::make_unique<juce::FileChooser>("Replay a session", s->folder(), "*.lmwsession;*.lmwsession.gz");
    chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                         [safe = juce::Component::SafePointer<LMWSynthEditor>(this)](const juce::FileChooser& fc)
                         {
                             if (safe == nullptr || fc.getResult() == juce::File() ||
                                 safe->processor.session() == nullptr)
                             {
                                 return;
                             }
                             const auto error = safe->processor.session()->startReplay(fc.getResult());
                             if (error.isNotEmpty())
                             {
                                 safe->showError("Cannot replay this file", error);
                             }
                             safe->updateSession();
                         });
}
