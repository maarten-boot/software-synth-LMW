// SPDX-License-Identifier: AGPL-3.0-or-later
// Spec S5.49 (Phase 102, 102-A … G): the Steps tab. On top Transport (Run, With SEQ, Mode) and Timing (Swing, Gate
// scale, Tempo, the length of new steps). Per track a row: name, Mute, Transpose, Target, its length, its four sockets
// (pitch, gate, velocity, cv: a click opens the cable menu) and its lane: each step a box as wide as its duration
// (1/16 = one unit), its notes and a velocity bar, the playing step lit (filled); the lanes scroll sideways. Below the
// editor of the selected step: 4 notes (type C#4, or play a key while a note field has focus), duration, Gate or Tie,
// Velocity, CV; Add after, Delete, Duplicate, move, Rest. Keys on the lanes: Left / Right select, Up / Down the track,
// Ctrl+Left / Right move, Delete removes, Insert adds. Every edit is one undo step.
// Phase 103 (103-A … G): a Rec button per track arms step record (the played keys become steps after the selected
// one; Rest, Tie and Backspace while armed); a Presets menu (built-ins and the user's own, as on the Drums tab).
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "app/BoxFrame.h"
#include "app/PluginProcessor.h"
#include "app/ThemeInk.h"
#include "app/ParamTag.h"
#include "app/StepsPresets.h"
#include "app/TabPresetMenu.h"
#include "dsp/Patch.h"
#include "dsp/PortUse.h"
#include "dsp/Steps.h"
#include <array>
#include <functional>
#include <memory>
#include <string>

class StepsView final : public juce::Component, private juce::Timer
{
public:
    explicit StepsView(LMWSynthProcessor& p) : proc(p), lanes(*this)
    {
        using SA = juce::AudioProcessorValueTreeState::SliderAttachment;
        using CA = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
        namespace P = lmw::param;
        namespace D = lmw::dsp;
        auto& st = proc.state();
        const auto choices = [&](juce::ComboBox& b, const char* id)
        {
            if (auto* c = dynamic_cast<juce::AudioParameterChoice*>(st.getParameter(id)))
            {
                b.addItemList(c->choices, 1);
            }
        };
        const auto slider = [&](juce::Slider& s, const char* id, std::unique_ptr<SA>& a, const juce::String& tip,
                                const juce::String& title)
        {
            s.setSliderStyle(juce::Slider::LinearHorizontal);
            s.setTextBoxStyle(juce::Slider::TextBoxRight, false, 56, 20);
            s.setTooltip(tip);
            s.setTitle(title);
            a = std::make_unique<SA>(st, id, s);
            lmw::app::tagParam(s, id);
            addAndMakeVisible(s);
        };
        lmw::app::tagModule(*this, "Steps tab");  // the panel is "STEPS" (Phase 108)
        run.setTooltip("Start or stop STEPS (9P /steps run | stop). With SEQ On, SEQ's Run (Space) starts it too");
        run.onClick = [this]
        {
            proc.setStepsRunning(!proc.stepsRunning());
        };
        addAndMakeVisible(run);
        choices(on, P::stepsOn);
        on.setTooltip("With SEQ: On lets SEQ's Run (the button, Space) start and stop STEPS too, in time with SEQ");
        on.setTitle("With SEQ");
        onA = std::make_unique<CA>(st, P::stepsOn, on);
        lmw::app::tagParam(on, P::stepsOn);
        addAndMakeVisible(on);
        choices(mode, P::stepsMode);
        mode.setTooltip(
            "Mode: Free plays the notes as written; Key plays while you hold a key, moved by it (C4 = as written)");
        mode.setTitle("Mode");
        modeA = std::make_unique<CA>(st, P::stepsMode, mode);
        lmw::app::tagParam(mode, P::stepsMode);
        addAndMakeVisible(mode);
        slider(swing, P::stepsSwing, swingA,
               "Swing: steps that start on the second 1/16 of an 1/8 come later (0 = straight)", "Swing");
        slider(gateScale, P::stepsGateScale, gateScaleA,
               "Gate scale: every step's gate times this (100 % = as written; lower = shorter, more staccato)",
               "Gate scale");
        slider(tempo, P::seqTempo, tempoA, "Tempo (SEQ's; in a DAW the host's)", "Tempo");
        for (std::size_t b = 0; b < D::stepsBaseNames.size(); ++b)
        {
            newBase.addItem(juce::String("1/") + D::stepsBaseNames[b], static_cast<int>(b) + 1);
        }
        newBase.setSelectedId(2, juce::dontSendNotification);  // 1/16
        newBase.setTooltip("The duration of new steps (Add after, a click after a lane's last step)");
        addAndMakeVisible(newBase);
        newKind.addItemList({"Plain", "Dotted", "Triplet"}, 1);
        newKind.setSelectedId(1, juce::dontSendNotification);
        newKind.setTooltip("New steps plain, dotted (x 1.5) or triplet (x 2/3)");
        addAndMakeVisible(newKind);
        newBase.onChange = newKind.onChange = [this]
        {  // 103-B: recorded steps take this duration too
            proc.setStepsNewDuration(std::max(0, newBase.getSelectedId() - 1),
                                     std::max(0, newKind.getSelectedId() - 1));
        };
        newBase.onChange();
        presets.setTooltip("Presets: a pattern with its swing, gate scale and per track transpose (not the tempo); "
                           "your own presets; Save as preset...");
        presets.onClick = [this]
        {
            showPresets();
        };
        addAndMakeVisible(presets);

        for (std::size_t t = 0; t < rows.size(); ++t)
        {
            auto& r = rows[t];
            const auto n = juce::String(static_cast<int>(t) + 1);
            r.mute.setClickingTogglesState(false);
            r.mute.setTooltip("Mute this track: its steps stay, it plays nothing");
            r.mute.setTitle("Track " + n + " Mute");
            r.mute.onClick = [this, t]
            {
                if (auto* m =
                        dynamic_cast<juce::RangedAudioParameter*>(proc.state().getParameter(lmw::param::stepsMute[t])))
                {
                    LMWSynthProcessor::setNormalised(*m, m->getValue() >= 0.5f ? 0.0f : 1.0f);
                }
            };
            lmw::app::tagParam(r.mute, P::stepsMute[t]);
            addAndMakeVisible(r.mute);
            r.rec.setClickingTogglesState(false);
            r.rec.setTooltip(
                "Record. Stopped: each key or chord you play becomes a step after the selected one, at the New "
                "step duration (a chord is written when all keys are up); Rest adds a rest, Tie ties the last "
                "step, Backspace removes it. Running (live, blinks): each key goes to the nearest step and "
                "replaces its notes (keys in the same step: a chord); hold Backspace or Erase to make the "
                "steps passed rests. Click again to stop. Not in Mode Key");
            r.rec.setTitle("Track " + n + " Rec");
            r.rec.onClick = [this, t]
            {
                const int tr = static_cast<int>(t);
                if (proc.stepsArmed() == tr)
                {
                    proc.setStepsArmed(-1, -1);
                    refresh();
                    return;
                }
                const int len = proc.stepsPattern().tracks[t].length;
                proc.setStepsArmed(tr, selTrack == tr && selStep >= 0 ? selStep : len - 1);
                refresh();
                lanes.grabKeyboardFocus();  // the QWERTY keys play (and record)
            };
            addAndMakeVisible(r.rec);
            slider(r.transpose, P::stepsTranspose[t], r.transposeA, "Transpose this track, in semitones (-24 to +24)",
                   "Track " + n + " Transpose");
            r.transpose.setTextBoxStyle(juce::Slider::TextBoxRight, false, 40, 20);
            choices(r.target, P::stepsTarget[t]);
            r.target.setTooltip(
                "Which sound this track plays: Main (Synth 1), Layer (Synth 2) or Both (as the keys do)");
            r.target.setTitle("Track " + n + " Target");
            r.targetA = std::make_unique<CA>(st, P::stepsTarget[t], r.target);
            lmw::app::tagParam(r.target, P::stepsTarget[t]);
            addAndMakeVisible(r.target);
            r.info.setInterceptsMouseClicks(false, false);
            r.info.setJustificationType(juce::Justification::topLeft);
            addAndMakeVisible(r.info);
            r.feeds.setJustificationType(juce::Justification::topLeft);
            r.feeds.setMinimumHorizontalScale(1.0f);
            r.feeds.setTooltip(
                "What this track's sockets feed: cable them on the STEPS panel (Synth tab) or the Schematic");
            addAndMakeVisible(r.feeds);
        }
        addAndMakeVisible(lanes);
        scroll.setAutoHide(true);
        scroll.addListener(&lanes);
        addAndMakeVisible(scroll);

        // The step editor.
        for (std::size_t k = 0; k < notes.size(); ++k)
        {
            auto& e = notes[k];
            e.setTooltip("Note " + juce::String(static_cast<int>(k) + 1) +
                         " of this step: type it (C4, F#3, Bb2; empty = none) and press "
                         "Enter, or play a key while this field has the focus. All empty: a rest");
            e.setTitle("Note " + juce::String(static_cast<int>(k) + 1));
            e.setSelectAllWhenFocused(true);
            e.onReturnKey = [this, k]
            {
                takeNote(k);
            };
            e.onFocusLost = [this, k]
            {
                takeNote(k);
            };
            e.onEscapeKey = [this]
            {
                refreshEditor();
            };
            addAndMakeVisible(e);
        }
        for (std::size_t b = 0; b < D::stepsBaseNames.size(); ++b)
        {
            base.addItem(juce::String("1/") + D::stepsBaseNames[b], static_cast<int>(b) + 1);
        }
        base.setTooltip("Duration of this step: 1/32 … 1 (a whole note = 4 beats)");
        base.onChange = [this]
        {
            editStep("Step duration",
                     [this](D::StepsStep& s)
                     {
                         s.base = static_cast<std::uint8_t>(base.getSelectedId() - 1);
                     });
        };
        addAndMakeVisible(base);
        kind.addItemList({"Plain", "Dotted", "Triplet"}, 1);
        kind.setTooltip("Plain, dotted (x 1.5: 1/8. = 3/16) or triplet (x 2/3: three 1/8t in a 1/4)");
        kind.onChange = [this]
        {
            editStep("Step duration",
                     [this](D::StepsStep& s)
                     {
                         s.kind = static_cast<D::StepsDurKind>(kind.getSelectedId() - 1);
                     });
        };
        addAndMakeVisible(kind);
        const auto stepSlider = [&](juce::Slider& s, double lo, double hi, double inc, const juce::String& tip,
                                    const char* what, std::function<void(D::StepsStep&, double)> set)
        {
            s.setSliderStyle(juce::Slider::LinearHorizontal);
            s.setTextBoxStyle(juce::Slider::TextBoxRight, false, 52, 20);
            s.setRange(lo, hi, inc);
            s.setTooltip(tip);
            s.setTitle(what);
            s.onDragStart = [this, what]
            {
                proc.beginStep(what);
                dragging = true;
            };
            s.onDragEnd = [this]
            {
                dragging = false;
                proc.endStep();
            };
            s.onValueChange = [this, &s, what, set]
            {
                if (filling)
                {
                    return;
                }
                editStep(what,
                         [&s, set](D::StepsStep& st)
                         {
                             set(st, s.getValue());
                         });
            };
            addAndMakeVisible(s);
        };
        stepSlider(gate, 1, 100, 1, "Gate: how long the notes sound, in % of the step's duration", "Step gate",
                   [](D::StepsStep& s, double v)
                   {
                       s.gate = static_cast<std::uint8_t>(v);
                   });
        gate.setTextValueSuffix(" %");
        stepSlider(velocity, 1, 127, 1, "Velocity of this step's notes (1 soft … 127 hard; on the velocity sockets)",
                   "Step velocity",
                   [](D::StepsStep& s, double v)
                   {
                       s.velocity = static_cast<std::uint8_t>(v);
                   });
        stepSlider(cv, 0, 1, 0.01, "CV: a value 0 … 1 for this step on the track's cv socket (cable it to any input)",
                   "Step CV",
                   [](D::StepsStep& s, double v)
                   {
                       s.cv = static_cast<float>(v);
                   });
        tie.setTooltip("Tie: the notes hold into the next step (the same note there is not struck again)");
        tie.onClick = [this]
        {
            if (proc.stepsArmed() >= 0 && !proc.stepsPlaying() && tie.getToggleState())
            {
                proc.stepsRecordTie();
                refresh();
                return;
            }  // 103-D
            editStep("Step tie",
                     [this](D::StepsStep& s)
                     {
                         s.tie = tie.getToggleState();
                     });
        };
        addAndMakeVisible(tie);
        const auto button = [this](juce::TextButton& b, const juce::String& tip, std::function<void()> f)
        {
            b.setTooltip(tip);
            b.onClick = std::move(f);
            addAndMakeVisible(b);
        };
        button(addB, "Add a step after the selected one (Insert), with its notes and the new-step duration",
               [this]
               {
                   addAfter();
               });
        button(deleteB, "Delete the selected step (Delete)",
               [this]
               {
                   deleteStep();
               });
        button(duplicateB, "Duplicate the selected step",
               [this]
               {
                   duplicate();
               });
        button(leftB, "Move the selected step one place left (Ctrl+Left)",
               [this]
               {
                   move(-1);
               });
        button(rightB, "Move the selected step one place right (Ctrl+Right)",
               [this]
               {
                   move(1);
               });
        button(restB,
               "Make the selected step a rest (no notes; its duration stays). While a track records: add a rest step",
               [this]
               {
                   if (proc.stepsArmed() >= 0 && !proc.stepsPlaying())
                   {
                       proc.stepsRecordRest();
                       refresh();
                       return;
                   }
                   editStep("Step rest",
                            [](D::StepsStep& s)
                            {
                                s.notes = {-1, -1, -1, -1};
                            });
               });
        // 104-D: held while recording live, each step passed becomes a rest (as Backspace held on the lanes).
        eraseB.setTooltip(
            "Erase: while a track records live (Rec while running), hold it: each step passed becomes a rest");
        eraseB.onStateChange = [this]
        {
            if (eraseB.isDown() && proc.stepsLiveRecording())
            {
                proc.setStepsErase(true);
            }
        };
        addAndMakeVisible(eraseB);
        for (auto* l : {&swingL, &gateScaleL, &tempoL, &newL, &notesL, &durL, &gateL, &velL, &cvL, &whereL, &laneHelpL,
                        &headL, &onL, &modeL})
        {
            l->setJustificationType(juce::Justification::centredLeft);
            l->setInterceptsMouseClicks(false, false);
            addAndMakeVisible(*l);
        }
        shownKey = proc.lastPlayedKey();
        startTimerHz(20);
        refresh();
        refreshFeeds();
    }

    ~StepsView() override
    {
        stopTimer();
    }

    // S3.2: a closed popup menu leaves the focus nowhere; the editor gives it back.
    std::function<void(juce::Component::SafePointer<juce::Component>)> refocus;

    int selectedTrack() const noexcept
    {
        return selTrack;
    }

    int selectedStep() const noexcept
    {
        return selStep;
    }

    // STEPS double-clicked on the Synth tab or the Schematic (Phase 108): this track, its first step.
    void selectTrack(int t)
    {
        selTrack = std::clamp(t, 0, lmw::dsp::stepsTracks - 1);
        selStep = proc.stepsPattern().tracks[static_cast<std::size_t>(selTrack)].length > 0 ? 0 : -1;
        selChanged();
        refreshEditor();
        lanes.repaint();
    }

    // 9P /view (102-G): "steps track 1 step 3 of 8 C4/16" (step 0 = none).
    std::string viewText() const
    {
        const auto& tr = proc.stepsPattern().tracks[static_cast<std::size_t>(selTrack)];
        std::string s = "steps track " + std::to_string(selTrack + 1) + " step " + std::to_string(selStep + 1) +
                        " of " + std::to_string(tr.length);
        if (selStep >= 0 && selStep < tr.length)
        {
            s += " " + lmw::dsp::stepsStepText(tr.steps[static_cast<std::size_t>(selStep)]);
        }
        if (proc.stepsArmed() >= 0)
        {
            s += " record " + std::to_string(proc.stepsArmed() + 1);
        }
        return s;
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced(8);
        auto topRow = r.removeFromTop(lmw::app::boxTitleH + 30 + lmw::app::boxPad);
        boxes.clear();
        juce::Rectangle<int> top;
        const auto take = [&](juce::Component& c, int w)
        {
            c.setBounds(top.removeFromLeft(w).reduced(2, 2));
            top.removeFromLeft(4);
        };
        const auto box = [&](juce::Rectangle<int>& from, int w, const char* title)
        {
            const auto area = from.removeFromLeft(w);
            from.removeFromLeft(6);
            boxes.push_back({area, title});
            top = lmw::app::boxInner(area);
        };
        box(topRow, 4 + 76 + 4 + 70 + 4 + 70 + 4 + 44 + 4 + 80 + 4 + 96 + 4 + 4, "Transport");
        take(run, 76);
        take(onL, 70);
        take(on, 70);
        take(modeL, 44);
        take(mode, 80);
        take(presets, 96);
        box(topRow, 4 + 48 + 4 + 150 + 4 + 76 + 4 + 150 + 4 + 52 + 4 + 170 + 4 + 72 + 4 + 72 + 4 + 84 + 4 + 4,
            "Timing");
        take(swingL, 48);
        take(swing, 150);
        take(gateScaleL, 76);
        take(gateScale, 150);
        take(tempoL, 52);
        take(tempo, 170);
        take(newL, 72);
        take(newBase, 72);
        take(newKind, 84);
        r.removeFromTop(6);

        // The lanes (a row per track), then the step editor right below them.
        auto head = r.removeFromTop(18);
        headL.setBounds(head.removeFromLeft(leftW));
        laneHelpL.setBounds(head);
        const int editH = lmw::app::boxTitleH + 2 * 30 + lmw::app::boxPad;
        // 108-F: a box per track around its controls and its lane, trackGap between them.
        const int rowH =
            std::clamp((r.getHeight() - editH - 12 - 12) / lmw::dsp::stepsTracks, 40 + trackExtra, 130 + trackExtra);
        auto lanesArea = r.removeFromTop(rowH * lmw::dsp::stepsTracks);
        lanes.pitch = rowH;
        lanes.setBounds(
            lanesArea.withTrimmedLeft(leftW).withTrimmedRight(lmw::app::boxPad).withTrimmedTop(lmw::app::boxTitleH));
        for (std::size_t t = 0; t < rows.size(); ++t)
        {
            trackBoxes[t] = lanesArea.removeFromTop(rowH).withTrimmedBottom(trackGap);
            boxes.push_back({trackBoxes[t], "Track " + juce::String(static_cast<int>(t) + 1)});
            auto row = lmw::app::boxInner(trackBoxes[t]).withTrimmedLeft(4).withWidth(leftW - 16);
            auto& w = rows[t];
            auto line1 = row.removeFromTop(std::min(26, row.getHeight() / 2));
            w.mute.setBounds(line1.removeFromLeft(50).reduced(0, 2));
            line1.removeFromLeft(4);
            w.rec.setBounds(line1.removeFromLeft(44).reduced(0, 2));
            line1.removeFromLeft(4);
            w.target.setBounds(line1.removeFromLeft(76).reduced(0, 2));
            line1.removeFromLeft(4);
            w.transpose.setBounds(line1.reduced(0, 2));
            w.info.setBounds(row.removeFromLeft(130).withHeight(std::min(22, row.getHeight())));
            w.feeds.setBounds(row);
        }
        scroll.setBounds(r.removeFromTop(12).withTrimmedLeft(leftW));
        r.removeFromTop(6);
        auto editArea = r.removeFromTop(editH);
        boxes.push_back({editArea, "Step"});
        auto inner = lmw::app::boxInner(editArea);
        top = inner.removeFromTop(30);
        take(whereL, 200);
        take(notesL, 44);
        for (auto& e : notes)
        {
            take(e, 56);
        }
        take(durL, 62);
        take(base, 70);
        take(kind, 84);
        take(tie, 56);
        top = inner.removeFromTop(30);
        take(gateL, 40);
        take(gate, 160);
        take(velL, 56);
        take(velocity, 170);
        take(cvL, 28);
        take(cv, 150);
        take(addB, 84);
        take(deleteB, 64);
        take(duplicateB, 84);
        take(leftB, 34);
        take(rightB, 34);
        take(restB, 52);
        take(eraseB, 60);
        updateScroll();
    }

    // The boxes in the page colour on the rack's background, as the panels on the Synth tab (user 2026-12-23).
    void paint(juce::Graphics& g) override
    {
        g.fillAll(lmw::app::toJuce(lmw::ui::theme::current().rack));
        g.setColour(lmw::app::kBg);
        for (const auto& b : boxes)
        {
            g.fillRect(b.area.withTrimmedTop(lmw::app::boxTitleH / 2));
        }
        lmw::app::drawBoxes(g, boxes, fontPx);
        g.setColour(lmw::app::kFg);  // 108-F: the selected track's frame 2 px (inside its 1 px frame)
        const auto sel = trackBoxes[static_cast<std::size_t>(selTrack)].withTrimmedTop(lmw::app::boxTitleH / 2);
        g.fillRect(sel.getX(), sel.getY(), 2, sel.getHeight());
        g.fillRect(sel.getRight() - 2, sel.getY(), 2, sel.getHeight());
        g.fillRect(sel.getX(), sel.getBottom() - 2, sel.getWidth(), 2);
    }

    void setFontSize(float px)
    {
        for (auto* l : {&swingL, &gateScaleL, &tempoL, &newL, &notesL, &durL, &gateL, &velL, &cvL, &whereL, &laneHelpL,
                        &headL, &onL, &modeL})
        {
            l->setFont(juce::FontOptions(px));
        }
        for (auto& r : rows)
        {
            r.info.setFont(juce::FontOptions(px));
            r.feeds.setFont(juce::FontOptions(px));
        }
        fontPx = px;
        repaint();
    }

private:
    static constexpr int leftW = 380;  // the rows' controls left of the lanes
    static constexpr int trackGap = 10, trackExtra = trackGap + lmw::app::boxTitleH +
                                                     lmw::app::boxPad;  // 108-F: per track besides its lane
    static constexpr float unitPx = 26.0f;                              // one 1/16 in the lanes

    // The four lanes: each step a box as wide as its duration; beats as ticks; the selected step framed (3 px), the
    // playing one filled. A click selects a step (after the last one: adds one).
    class Lanes final : public juce::Component, public juce::SettableTooltipClient, public juce::ScrollBar::Listener
    {
    public:
        explicit Lanes(StepsView& v) : view(v)
        {
            setWantsKeyboardFocus(true);
            setTitle("Steps lanes");
            setTooltip(
                "A click selects a step (after a lane's last step: adds one). Left / Right: the step, Up / Down: the track, "
                "Ctrl+Left / Right: move it, Delete: remove it, Insert: add one after it. Filled: the step playing");
        }

        void scrollBarMoved(juce::ScrollBar*, double start) override
        {
            offset = static_cast<float>(start);
            repaint();
        }

        float offset = 0.0f;  // pixels scrolled
        int pitch = 158;      // from one track box to the next (108-F)

        float laneH() const
        {
            return static_cast<float>(pitch - trackExtra);
        }

        void paint(juce::Graphics& g) override
        {
            using lmw::app::kFg;
            using lmw::app::kBg;
            const auto& p = view.proc.stepsPattern();
            const float rh = laneH();
            for (int t = 0; t < lmw::dsp::stepsTracks; ++t)
            {
                const auto& tr = p.tracks[static_cast<std::size_t>(t)];
                const float y = static_cast<float>(t * pitch);
                g.setColour(kFg);
                const double total = tr.totalBeats();
                for (int b = 0; b <= static_cast<int>(std::ceil(std::max(total, 4.0))) + 8; ++b)
                {  // beats: short ticks, bars long
                    const float x = b * 4.0f * unitPx - offset;
                    if (x < -1.0f || x > getWidth())
                    {
                        continue;
                    }
                    g.fillRect(x, y, 1.0f, b % 4 == 0 ? 8.0f : 4.0f);
                }
                double at = 0.0;
                const int playing = view.proc.stepsStep(t);
                for (int k = 0; k < tr.length; ++k)
                {
                    const auto& st = tr.steps[static_cast<std::size_t>(k)];
                    const float x = static_cast<float>(at * 4.0 * unitPx) - offset,
                                w = static_cast<float>(st.beats() * 4.0 * unitPx);
                    at += st.beats();
                    if (x + w < 0.0f || x > getWidth())
                    {
                        continue;
                    }
                    const auto box = juce::Rectangle<float>(x, y + 10.0f, w, rh - 14.0f).reduced(1.5f, 0.0f);
                    const bool lit = view.proc.stepsPlaying() && playing == k;
                    const bool sel = t == view.selTrack && k == view.selStep;
                    g.setColour(kFg);
                    if (lit)
                    {
                        g.fillRect(box);
                    }
                    g.drawRect(box, sel ? 3.0f : 1.0f);
                    if (sel && hasKeyboardFocus(false))
                    {
                        g.drawRect(box.reduced(4.0f), 1.0f);
                    }
                    g.setColour(lit ? juce::Colour(kBg) : juce::Colour(kFg));
                    // the velocity bar along the bottom, the gate (or ~ for a tie) as its length
                    const float vh = 4.0f;
                    const auto inner = box.reduced(4.0f, 4.0f);
                    if (!st.rest())
                    {
                        const float gw = st.tie ? inner.getWidth() : inner.getWidth() * st.gate / 100.0f;
                        g.fillRect(inner.getX(), inner.getBottom() - vh - 3.0f, gw, 2.0f);  // the gate
                        g.fillRect(inner.getX(), inner.getBottom() - vh + 1.0f, inner.getWidth() * st.velocity / 127.0f,
                                   vh);  // velocity
                    }
                    juce::String text;
                    for (const auto n : st.notes)
                    {
                        if (n >= 0)
                        {
                            text += (text.isEmpty() ? "" : "\n") + juce::String(lmw::dsp::stepsNoteName(n));
                        }
                    }
                    if (text.isEmpty())
                    {
                        text = "-";
                    }
                    if (st.tie)
                    {
                        text += "~";
                    }
                    g.setFont(lmw::app::smallFont(std::min(12.0f, (inner.getHeight() - 8.0f) / 4.0f + 3.0f)));
                    g.drawFittedText(text, inner.withTrimmedBottom(static_cast<int>(vh) + 4).toNearestInt(),
                                     juce::Justification::topLeft, 4, 0.7f);
                }
                if (view.proc.stepsArmed() == t)
                {                     // 103-A: where the next recorded step goes
                    double rx = 0.0;  // 104-J: live, the play point (the playing step)
                    const int after = view.proc.stepsPlaying()
                                          ? std::clamp(view.proc.stepsStep(t), 0, tr.length) - 1
                                          : std::clamp(view.proc.stepsRecordAfter(), -1, tr.length - 1);
                    for (int k = 0; k <= after; ++k)
                    {
                        rx += tr.steps[static_cast<std::size_t>(k)].beats();
                    }
                    const float x = static_cast<float>(rx * 4.0 * unitPx) - offset;
                    g.setColour(kFg);
                    g.fillRect(x - 2.0f, y + 2.0f, 4.0f, rh - 4.0f);
                    g.fillRect(x - 6.0f, y + 2.0f, 12.0f, 3.0f);
                }
                if (tr.length < lmw::dsp::stepsMaxSteps)
                {  // where a click adds a step
                    const float x = static_cast<float>(at * 4.0 * unitPx) - offset;
                    const auto plus = juce::Rectangle<float>(x + 4.0f, y + rh * 0.5f - 6.0f, 12.0f, 12.0f);
                    g.setColour(lmw::app::kQuiet);
                    g.fillRect(plus.withSizeKeepingCentre(12.0f, 2.0f));
                    g.fillRect(plus.withSizeKeepingCentre(2.0f, 12.0f));
                }
            }
        }

        void mouseDown(const juce::MouseEvent& e) override
        {
            grabKeyboardFocus();
            const int t = std::clamp(static_cast<int>(e.position.y) / std::max(1, pitch), 0, lmw::dsp::stepsTracks - 1);
            if (e.position.y - static_cast<float>(t * pitch) > laneH())
            {
                return;  // between two boxes
            }
            const auto& tr = view.proc.stepsPattern().tracks[static_cast<std::size_t>(t)];
            const double beat = (e.position.x + offset) / (4.0 * unitPx);
            double at = 0.0;
            view.selTrack = t;
            for (int k = 0; k < tr.length; ++k)
            {
                at += tr.steps[static_cast<std::size_t>(k)].beats();
                if (beat < at)
                {
                    view.selStep = k;
                    view.selChanged();
                    view.refreshEditor();
                    repaint();
                    return;
                }
            }
            view.selStep = tr.length - 1;
            view.addAfter();  // after the last step: a new one
        }

        bool keyPressed(const juce::KeyPress& k) override
        {
            const int code = k.getKeyCode();
            const auto mods = k.getModifiers();
            const bool ctrl = mods.isCommandDown();
            if (mods.isAltDown() || mods.isShiftDown())
            {
                return false;
            }
            if ((code == juce::KeyPress::leftKey || code == juce::KeyPress::rightKey) && ctrl)
            {
                view.move(code == juce::KeyPress::leftKey ? -1 : 1);
                return true;
            }
            if (ctrl)
            {
                return false;
            }
            const int len = view.proc.stepsPattern().tracks[static_cast<std::size_t>(view.selTrack)].length;
            if (code == juce::KeyPress::leftKey || code == juce::KeyPress::rightKey)
            {
                if (len > 0)
                {
                    view.selStep = std::clamp(view.selStep + (code == juce::KeyPress::leftKey ? -1 : 1), 0, len - 1);
                }
                view.selChanged();
                view.refreshEditor();
                view.showSelected();
                repaint();
                return true;
            }
            if (code == juce::KeyPress::upKey || code == juce::KeyPress::downKey)
            {
                view.selTrack =
                    std::clamp(view.selTrack + (code == juce::KeyPress::upKey ? -1 : 1), 0, lmw::dsp::stepsTracks - 1);
                const int l2 = view.proc.stepsPattern().tracks[static_cast<std::size_t>(view.selTrack)].length;
                view.selStep = l2 == 0 ? -1 : std::clamp(view.selStep, 0, l2 - 1);
                view.selChanged();
                view.refreshEditor();
                view.showSelected();
                repaint();
                return true;
            }
            if (code == juce::KeyPress::backspaceKey && view.proc.stepsLiveRecording())
            {
                view.proc.setStepsErase(true);
                return true;
            }  // 104-D: held
            if (code == juce::KeyPress::backspaceKey && view.proc.stepsArmed() >= 0)
            {
                view.proc.stepsRecordBack();
                view.refresh();
                return true;
            }  // 103-D
            if (code == juce::KeyPress::deleteKey || code == juce::KeyPress::backspaceKey)
            {
                view.deleteStep();
                return true;
            }
            if (code == juce::KeyPress::insertKey)
            {
                view.addAfter();
                return true;
            }
            return false;  // the QWERTY note keys, Space: the editor's
        }

        void focusGained(FocusChangeType) override
        {
            repaint();
        }

        void focusLost(FocusChangeType) override
        {
            repaint();
        }

    private:
        StepsView& view;
    };

    struct Row
    {
        juce::Label info, feeds;
        juce::TextButton mute{"Mute"}, rec{"Rec"};
        juce::Slider transpose;
        juce::ComboBox target;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> transposeA;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> targetA;
    };

    lmw::dsp::StepsTrack& trackOf(lmw::dsp::StepsPattern& p)
    {
        return p.tracks[static_cast<std::size_t>(selTrack)];
    }

    // One edit of the pattern as one undo step (a slider drag: one step for the drag).
    void edit(const juce::String& name, const std::function<bool(lmw::dsp::StepsPattern&)>& f)
    {
        auto p = proc.stepsPattern();
        if (!f(p) || p == proc.stepsPattern())
        {
            return;
        }
        if (dragging)
        {
            proc.setStepsPattern(p);
        }
        else
        {
            const LMWSynthProcessor::ScopedStep step(proc, name);
            proc.setStepsPattern(p);
        }
        selChanged();
        refresh();
    }

    // 103-B: while this track records, the next step goes after the selected one.
    void selChanged()
    {
        if (proc.stepsArmed() != selTrack)
        {
            return;
        }
        proc.setStepsRecordAfter(selStep);
        shownAfter = proc.stepsRecordAfter();
    }

    void editStep(const juce::String& name, const std::function<void(lmw::dsp::StepsStep&)>& f)
    {
        if (filling)
        {
            return;
        }
        edit(name,
             [&](lmw::dsp::StepsPattern& p)
             {
                 auto& tr = trackOf(p);
                 if (selStep < 0 || selStep >= tr.length)
                 {
                     return false;
                 }
                 f(tr.steps[static_cast<std::size_t>(selStep)]);
                 return true;
             });
    }

    void addAfter()
    {
        edit("Step added",
             [this](lmw::dsp::StepsPattern& p)
             {
                 auto& tr = trackOf(p);
                 if (tr.length >= lmw::dsp::stepsMaxSteps)
                 {
                     return false;
                 }
                 lmw::dsp::StepsStep st;
                 if (selStep >= 0 && selStep < tr.length)
                 {
                     st.notes = tr.steps[static_cast<std::size_t>(selStep)].notes;
                 }
                 else if (tr.length > 0)
                 {
                     st.notes = tr.steps[static_cast<std::size_t>(tr.length - 1)].notes;
                 }
                 else
                 {
                     st.notes = {60, -1, -1, -1};
                 }
                 st.base = static_cast<std::uint8_t>(std::max(0, newBase.getSelectedId() - 1));
                 st.kind = static_cast<lmw::dsp::StepsDurKind>(std::max(0, newKind.getSelectedId() - 1));
                 const int at = selStep < 0 || selStep >= tr.length ? tr.length : selStep + 1;
                 for (int k = tr.length; k > at; --k)
                 {
                     tr.steps[static_cast<std::size_t>(k)] = tr.steps[static_cast<std::size_t>(k - 1)];
                 }
                 tr.steps[static_cast<std::size_t>(at)] = st;
                 ++tr.length;
                 selStep = at;
                 return true;
             });
        showSelected();
    }

    void deleteStep()
    {
        edit("Step deleted",
             [this](lmw::dsp::StepsPattern& p)
             {
                 auto& tr = trackOf(p);
                 if (selStep < 0 || selStep >= tr.length)
                 {
                     return false;
                 }
                 for (int k = selStep; k + 1 < tr.length; ++k)
                 {
                     tr.steps[static_cast<std::size_t>(k)] = tr.steps[static_cast<std::size_t>(k + 1)];
                 }
                 tr.steps[static_cast<std::size_t>(tr.length - 1)] = {};
                 --tr.length;
                 selStep = std::min(selStep, tr.length - 1);
                 return true;
             });
    }

    void duplicate()
    {
        edit("Step duplicated",
             [this](lmw::dsp::StepsPattern& p)
             {
                 auto& tr = trackOf(p);
                 if (selStep < 0 || selStep >= tr.length || tr.length >= lmw::dsp::stepsMaxSteps)
                 {
                     return false;
                 }
                 for (int k = tr.length; k > selStep; --k)
                 {
                     tr.steps[static_cast<std::size_t>(k)] = tr.steps[static_cast<std::size_t>(k - 1)];
                 }
                 ++tr.length;
                 ++selStep;
                 return true;
             });
        showSelected();
    }

    void move(int by)
    {
        edit("Step moved",
             [this, by](lmw::dsp::StepsPattern& p)
             {
                 auto& tr = trackOf(p);
                 const int to = selStep + by;
                 if (selStep < 0 || selStep >= tr.length || to < 0 || to >= tr.length)
                 {
                     return false;
                 }
                 std::swap(tr.steps[static_cast<std::size_t>(selStep)], tr.steps[static_cast<std::size_t>(to)]);
                 selStep = to;
                 return true;
             });
        showSelected();
    }

    // A note field: its text (empty = none) into the step; a wrong one goes back.
    void takeNote(std::size_t k)
    {
        if (filling)
        {
            return;
        }
        const auto text = notes[k].getText().trim();
        std::int8_t n = -1;
        if (text.isNotEmpty())
        {
            const auto v = lmw::dsp::stepsParseNote(text.toStdString());
            if (!v)
            {
                refreshEditor();
                return;
            }
            n = static_cast<std::int8_t>(*v);
        }
        editStep("Step note",
                 [k, n](lmw::dsp::StepsStep& s)
                 {
                     s.notes[k] = n;
                 });
        notes[k].setText(n >= 0 ? juce::String(lmw::dsp::stepsNoteName(n)) : juce::String(),
                         false);  // as written: "c4" → C4
    }

    void showSelected()
    {  // scroll the lanes so the selected step shows
        const auto& tr = proc.stepsPattern().tracks[static_cast<std::size_t>(selTrack)];
        if (selStep < 0 || selStep >= tr.length)
        {
            return;
        }
        double at = 0.0;
        for (int k = 0; k < selStep; ++k)
        {
            at += tr.steps[static_cast<std::size_t>(k)].beats();
        }
        const double x0 = at * 4.0 * unitPx,
                     x1 = x0 + tr.steps[static_cast<std::size_t>(selStep)].beats() * 4.0 * unitPx;
        double start = scroll.getCurrentRangeStart();
        if (x0 < start)
        {
            start = x0;
        }
        else if (x1 > start + lanes.getWidth())
        {
            start = x1 - lanes.getWidth();
        }
        scroll.setCurrentRangeStart(std::max(0.0, start));
    }

    void updateScroll()
    {
        double most = 0.0;
        for (const auto& tr : proc.stepsPattern().tracks)
        {
            most = std::max(most, tr.totalBeats());
        }
        const double width = (most + 4.0) * 4.0 * unitPx;
        scroll.setRangeLimits(0.0, std::max(width, static_cast<double>(lanes.getWidth())));
        scroll.setCurrentRange(scroll.getCurrentRangeStart(), lanes.getWidth());
    }

    void refresh()
    {
        shownVersion = proc.stepsVersion();
        const auto& p = proc.stepsPattern();
        for (std::size_t t = 0; t < rows.size(); ++t)
        {
            const auto& tr = p.tracks[t];
            const double b = tr.totalBeats();
            rows[t].info.setText(juce::String(tr.length) + (tr.length == 1 ? " step, " : " steps, ") +
                                     juce::String(b, b == std::floor(b) ? 0 : 2) + (b == 1.0 ? " beat" : " beats"),
                                 juce::dontSendNotification);
        }
        const int len = p.tracks[static_cast<std::size_t>(selTrack)].length;
        if (selStep >= len)
        {
            selStep = len - 1;
        }
        if (selStep < 0 && len > 0)
        {
            selStep = 0;
        }
        refreshEditor();
        updateScroll();
        lanes.repaint();
    }

    // 108-E: per track what its sockets feed ("pitch → vco3.pitch").
    void refreshFeeds()
    {
        shownPatch = static_cast<std::uint32_t>(proc.patchVersion());
        const auto& patch = proc.currentPatch();
        for (std::size_t t = 0; t < rows.size(); ++t)
        {
            juce::String s;
            for (int k = 0; k < lmw::dsp::stepsOutputs; ++k)
            {
                const auto o = lmw::dsp::stepsOut(static_cast<int>(t), k);
                juce::String to;
                for (int i = 0; i < lmw::dsp::numInputs; ++i)
                {
                    if (patch.hasPin(static_cast<lmw::dsp::In>(i), o))
                    {
                        to += (to.isEmpty() ? "" : ", ") +
                              juce::String(std::string(lmw::dsp::inputNames[static_cast<std::size_t>(i)]));
                    }
                }
                if (to.isEmpty())
                {
                    continue;
                }
                const auto name = lmw::dsp::outputNames[static_cast<std::size_t>(o)];
                s += (s.isEmpty() ? "" : "\n") + juce::String(std::string(name.substr(name.find('.') + 1))) +
                     juce::String::fromUTF8(" \xe2\x86\x92 ") + to;
            }
            rows[t].feeds.setText(s, juce::dontSendNotification);
        }
    }

    void refreshEditor()
    {
        const struct Fill
        {
            bool& b;

            Fill(bool& x) : b(x)
            {
                b = true;
            }

            ~Fill()
            {
                b = false;
            }
        } fill{filling};

        const auto& tr = proc.stepsPattern().tracks[static_cast<std::size_t>(selTrack)];
        const bool has = selStep >= 0 && selStep < tr.length;
        whereL.setText("Track " + juce::String(selTrack + 1) +
                           (has ? ", step " + juce::String(selStep + 1) + " of " + juce::String(tr.length)
                                : juce::String(": no step (click the lane)")) +
                           (proc.stepsArmed() == selTrack ? juce::String(", recording") : juce::String()),
                       juce::dontSendNotification);
        const lmw::dsp::StepsStep st = has ? tr.steps[static_cast<std::size_t>(selStep)] : lmw::dsp::StepsStep{};
        for (std::size_t k = 0; k < notes.size(); ++k)
        {
            if (!notes[k].hasKeyboardFocus(false) || !has)
            {
                notes[k].setText(st.notes[k] >= 0 ? juce::String(lmw::dsp::stepsNoteName(st.notes[k])) : juce::String(),
                                 false);
            }
            notes[k].setEnabled(has);
        }
        base.setSelectedId(st.base + 1, juce::dontSendNotification);
        kind.setSelectedId(static_cast<int>(st.kind) + 1, juce::dontSendNotification);
        gate.setValue(st.gate, juce::dontSendNotification);
        velocity.setValue(st.velocity, juce::dontSendNotification);
        cv.setValue(st.cv, juce::dontSendNotification);
        tie.setToggleState(st.tie, juce::dontSendNotification);
        gate.setEnabled(has && !st.tie);
        for (juce::Component* c : {static_cast<juce::Component*>(&base), static_cast<juce::Component*>(&kind),
                                   static_cast<juce::Component*>(&velocity), static_cast<juce::Component*>(&cv),
                                   static_cast<juce::Component*>(&tie), static_cast<juce::Component*>(&deleteB),
                                   static_cast<juce::Component*>(&duplicateB), static_cast<juce::Component*>(&leftB),
                                   static_cast<juce::Component*>(&rightB), static_cast<juce::Component*>(&restB)})
        {
            c->setEnabled(has);
        }
    }

    // 103-G: the built-ins, the user's own (Documents/LMW-Synth Presets/STEPS), Save as preset...
    void showPresets()
    {
        namespace tp = lmw::tabpresets;
        juce::PopupMenu m;
        const auto& list = lmw::stepspresets::builtIn();
        for (const auto i : lmw::presetorder::sorted(list))  // S7.22: A–Z, Init first
        {
            m.addItem(static_cast<int>(i) + 1, juce::String(list[i].name));
        }
        const auto dir = tp::folder("STEPS");
        const auto own = tp::ownFiles(dir);
        tp::addOwnItems(m, own, dir);
        m.showMenuAsync(
            juce::PopupMenu::Options().withTargetComponent(&presets),
            [safe = juce::Component::SafePointer<StepsView>(this),
             back = juce::Component::SafePointer<juce::Component>(juce::Component::getCurrentlyFocusedComponent()), own,
             dir](int r)
            {
                if (safe == nullptr)
                {
                    return;
                }
                if (r > 0 && r <= static_cast<int>(lmw::stepspresets::builtIn().size()))
                {
                    safe->applyPreset(lmw::stepspresets::builtIn()[static_cast<std::size_t>(r - 1)]);
                }
                else if (r >= tp::ownBase && r < tp::ownBase + own.size())
                {
                    if (const auto p = tp::load(*safe, "steps", own[r - tp::ownBase]))
                    {
                        safe->applyOwn(*p);
                    }
                }
                else if (r == tp::saveId)
                {
                    tp::saveAs(*safe, "Steps", dir, "steps",
                               [safe](const std::string& name)
                               {
                                   return safe != nullptr ? safe->currentPreset(name) : tp::Preset{name, {}};
                               });
                    return;  // the dialog has the focus
                }
                else if (r == tp::showId)
                {
                    dir.revealToUser();
                }
                if (safe->refocus)
                {
                    safe->refocus(back);
                }
            });
    }

    // The steps.* settings but On and Mode, and the pattern lines t1 … t4.
    lmw::tabpresets::Preset currentPreset(const std::string& name)
    {
        lmw::tabpresets::Preset p{
            name, lmw::tabpresets::currentValues(proc, "steps.", {lmw::param::stepsOn, lmw::param::stepsMode})};
        const auto text = lmw::dsp::stepsPatternText(proc.stepsPattern());
        std::size_t at = 0;
        while (at < text.size())
        {
            const auto nl = text.find('\n', at);
            const auto line = text.substr(at, nl == std::string::npos ? std::string::npos : nl - at);
            at = nl == std::string::npos ? text.size() : nl + 1;
            const auto eq = line.find(" = ");
            if (eq != std::string::npos)
            {
                p.values.emplace_back(line.substr(0, eq), line.substr(eq + 3));
            }
        }
        return p;
    }

    void setParam(const char* id, const juce::String& text)
    {
        if (auto* p = dynamic_cast<juce::RangedAudioParameter*>(proc.state().getParameter(id)))
        {
            if (const auto v = LMWSynthProcessor::parseValue(*p, text))
            {
                LMWSynthProcessor::setNormalised(*p, *v);
            }
        }
    }

public:
    // 103-G: a built-in preset — the pattern, swing, gate scale, per track target (Both), mute (Off), transpose; one
    // undo step. Also 9P /preset "steps <name>".
    void applyPreset(const lmw::stepspresets::Preset& pr)
    {
        namespace P = lmw::param;
        const LMWSynthProcessor::ScopedStep step(proc, "Steps preset " + juce::String(pr.name));
        setParam(P::stepsSwing, juce::String(pr.swing));
        setParam(P::stepsGateScale, juce::String(pr.gateScale));
        for (std::size_t t = 0; t < 4; ++t)
        {
            setParam(P::stepsTarget[t], "Both");
            setParam(P::stepsMute[t], "Off");
            setParam(P::stepsTranspose[t], juce::String(pr.transpose[t]));
        }
        proc.setStepsPattern(lmw::dsp::stepsParsePattern(pr.pattern, {}).value_or(lmw::dsp::StepsPattern{}));
        selChanged();
        refresh();
    }

    // One of the user's files: its steps.* values (not On, Mode) and pattern; tracks it does not name are empty.
    void applyOwn(const lmw::tabpresets::Preset& p)
    {
        const LMWSynthProcessor::ScopedStep step(proc, "Steps preset " + juce::String::fromUTF8(p.name.c_str()));
        std::string pattern;
        for (const auto& [id, text] : p.values)
        {
            if (id.size() == 2 && id[0] == 't')
            {
                pattern += id + " = " + text + "\n";
                continue;
            }
            if (id.rfind("steps.", 0) != 0 || id == lmw::param::stepsOn || id == lmw::param::stepsMode)
            {
                continue;
            }
            setParam(id.c_str(), juce::String::fromUTF8(text.c_str()));
        }
        proc.setStepsPattern(lmw::dsp::stepsParsePattern(pattern, {}).value_or(lmw::dsp::StepsPattern{}));
        selChanged();
        refresh();
    }

private:
    void timerCallback() override
    {
        if (proc.stepsVersion() != shownVersion)
        {
            refresh();
        }
        if (static_cast<std::uint32_t>(proc.patchVersion()) != shownPatch)
        {
            refreshFeeds();
        }
        if (selTrack != shownTrack)
        {
            shownTrack = selTrack;
            repaint();
        }  // 108-F: the selected track's frame
        const auto runText = proc.stepsRunning() || proc.stepsPlaying() ? juce::String("Stop") : juce::String("Run");
        if (run.getButtonText() != runText)
        {
            run.setButtonText(runText);
        }
        for (std::size_t t = 0; t < rows.size(); ++t)
        {
            const bool muted = proc.state().getRawParameterValue(lmw::param::stepsMute[t])->load() >= 0.5f;
            if (rows[t].mute.getToggleState() != muted)
            {
                rows[t].mute.setToggleState(muted, juce::dontSendNotification);
            }
            // 104-J: lit while armed; blinking while recording live
            const bool armed = proc.stepsArmed() == static_cast<int>(t) &&
                               (!proc.stepsPlaying() || (juce::Time::getMillisecondCounter() / 400) % 2 == 0);
            if (rows[t].rec.getToggleState() != armed)
            {
                rows[t].rec.setToggleState(armed, juce::dontSendNotification);
            }
        }
        // 104-D: Erase ends when Backspace and the Erase button are both up (or live record ends)
        if (proc.stepsErasing() &&
            (!proc.stepsLiveRecording() ||
             (!eraseB.isDown() && !juce::KeyPress::isKeyCurrentlyDown(juce::KeyPress::backspaceKey))))
        {
            proc.setStepsErase(false);
        }
        // 103-B: the selection follows the record point (a recorded step, Backspace, an arm over 9P); not while live.
        if (const int arm = proc.stepsArmed(); arm >= 0 && proc.stepsPlaying())
        {
            if (arm != shownArm)
            {
                shownArm = arm;
                refreshEditor();
                lanes.repaint();
            }
        }
        else if (arm >= 0 && (arm != shownArm || proc.stepsRecordAfter() != shownAfter))
        {
            shownArm = arm;
            shownAfter = proc.stepsRecordAfter();
            selTrack = arm;
            selStep = shownAfter;
            refreshEditor();
            showSelected();
            lanes.repaint();
        }
        else if (arm < 0 && shownArm >= 0)
        {
            shownArm = -1;
            refreshEditor();
            lanes.repaint();
        }
        std::array<int, lmw::dsp::stepsTracks> now{};
        for (int t = 0; t < lmw::dsp::stepsTracks; ++t)
        {
            now[static_cast<std::size_t>(t)] = proc.stepsPlaying() ? proc.stepsStep(t) : -1;
        }
        if (now != shownSteps)
        {
            shownSteps = now;
            lanes.repaint();
        }
        // 102-D: a key played while a note field has the focus sets that note.
        const auto key = proc.lastPlayedKey();
        if (key != shownKey)
        {
            shownKey = key;
            for (std::size_t k = 0; k < notes.size() && proc.stepsArmed() < 0; ++k)
            {
                if (notes[k].hasKeyboardFocus(false))
                {
                    const int n = static_cast<int>(key & 0x7F);
                    if (n >= lmw::dsp::stepsNoteLowest && n <= lmw::dsp::stepsNoteHighest)
                    {
                        notes[k].setText(juce::String(lmw::dsp::stepsNoteName(n)), false);
                        takeNote(k);
                        notes[k].selectAll();
                    }
                }
            }
        }
    }

    LMWSynthProcessor& proc;
    std::vector<lmw::app::Box> boxes;
    float fontPx = 13.0f;
    juce::TextButton run{"Run"}, presets{juce::String::fromUTF8("Presets \xe2\x96\xbe")};
    juce::ComboBox on, mode, newBase, newKind;
    juce::Slider swing, gateScale, tempo;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> onA, modeA;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> swingA, gateScaleA, tempoA;
    std::array<Row, lmw::dsp::stepsTracks> rows;
    std::array<juce::Rectangle<int>, lmw::dsp::stepsTracks> trackBoxes;
    std::uint32_t shownPatch = 0;
    int shownTrack = -1;
    Lanes lanes;
    juce::ScrollBar scroll{false};
    std::array<juce::TextEditor, lmw::dsp::stepsMaxNotes> notes;
    juce::ComboBox base, kind;
    juce::Slider gate, velocity, cv;
    juce::ToggleButton tie{"Tie"};
    juce::TextButton addB{"Add after"}, deleteB{"Delete"}, duplicateB{"Duplicate"},
        leftB{juce::String::fromUTF8("\xe2\x97\x80")}, rightB{juce::String::fromUTF8("\xe2\x96\xb6")}, restB{"Rest"},
        eraseB{"Erase"};
    juce::Label swingL{{}, "Swing"}, gateScaleL{{}, "Gate scale"}, tempoL{{}, "Tempo"}, newL{{}, "New step"},
        notesL{{}, "Notes"}, durL{{}, "Duration"}, gateL{{}, "Gate"}, velL{{}, "Velocity"}, cvL{{}, "CV"}, whereL,
        headL{{}, "Mute, Rec, Target, Transpose"}, onL{{}, "With SEQ"}, modeL{{}, "Mode"},
        laneHelpL{
            {},
            "Steps (a box as wide as its duration; a click selects, after the last step adds; bars: gate above, velocity below)"};
    int selTrack = 0, selStep = -1;
    bool filling = false, dragging = false;
    std::uint32_t shownVersion = 0, shownKey = 0;
    int shownArm = -1, shownAfter = -2;
    std::array<int, lmw::dsp::stepsTracks> shownSteps{-2, -2, -2, -2};
};
