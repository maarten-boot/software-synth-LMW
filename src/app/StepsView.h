// SPDX-License-Identifier: AGPL-3.0-or-later
// Spec S5.49 (Phase 102, 102-A … G): the Steps tab. On top Transport (Run, With SEQ, Mode) and Timing (Swing, Gate
// scale, Tempo, the length of new steps). Per track a row: name, Mute, Transpose, Target, its length, its four sockets
// (pitch, gate, velocity, cv: a click opens the cable menu) and its lane: each step a box as wide as its duration
// (1/16 = one unit), its notes and a velocity bar, the playing step lit (filled); the lanes scroll sideways. Below the
// editor of the selected step: 4 notes (type C#4, or play a key while a note field has focus), duration, Gate or Tie,
// Velocity, CV; Add after, Delete, Duplicate, move, Rest. Keys on the lanes: Left / Right select, Up / Down the track,
// Ctrl+Left / Right move, Delete removes, Insert adds. Every edit is one undo step.
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "app/BoxFrame.h"
#include "app/PluginProcessor.h"
#include "app/ThemeInk.h"
#include "app/ParamTag.h"
#include "dsp/Patch.h"
#include "dsp/PortUse.h"
#include "dsp/Steps.h"
#include <array>
#include <functional>
#include <memory>
#include <string>

class StepsView final : public juce::Component, private juce::Timer {
public:
    explicit StepsView(LMWSynthProcessor& p) : proc(p), lanes(*this) {
        using SA = juce::AudioProcessorValueTreeState::SliderAttachment;
        using CA = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
        namespace P = lmw::param;
        namespace D = lmw::dsp;
        auto& st = proc.state();
        const auto choices = [&](juce::ComboBox& b, const char* id) {
            if (auto* c = dynamic_cast<juce::AudioParameterChoice*>(st.getParameter(id))) b.addItemList(c->choices, 1);
        };
        const auto slider = [&](juce::Slider& s, const char* id, std::unique_ptr<SA>& a, const juce::String& tip, const juce::String& title) {
            s.setSliderStyle(juce::Slider::LinearHorizontal);
            s.setTextBoxStyle(juce::Slider::TextBoxRight, false, 56, 20);
            s.setTooltip(tip);
            s.setTitle(title);
            a = std::make_unique<SA>(st, id, s);
            lmw::app::tagParam(s, id);
            addAndMakeVisible(s);
        };
        lmw::app::tagModule(*this, "STEPS");
        run.setTooltip("Start or stop STEPS (9P /steps run | stop). With SEQ On, SEQ's Run (Space) starts it too");
        run.onClick = [this] { proc.setStepsRunning(!proc.stepsRunning()); };
        addAndMakeVisible(run);
        choices(on, P::stepsOn);
        on.setTooltip("With SEQ: On lets SEQ's Run (the button, Space) start and stop STEPS too, in time with SEQ");
        on.setTitle("With SEQ");
        onA = std::make_unique<CA>(st, P::stepsOn, on);
        lmw::app::tagParam(on, P::stepsOn);
        addAndMakeVisible(on);
        choices(mode, P::stepsMode);
        mode.setTooltip("Mode: Free plays the notes as written; Key plays while you hold a key, moved by it (C4 = as written)");
        mode.setTitle("Mode");
        modeA = std::make_unique<CA>(st, P::stepsMode, mode);
        lmw::app::tagParam(mode, P::stepsMode);
        addAndMakeVisible(mode);
        slider(swing, P::stepsSwing, swingA, "Swing: steps that start on the second 1/16 of an 1/8 come later (0 = straight)", "Swing");
        slider(gateScale, P::stepsGateScale, gateScaleA, "Gate scale: every step's gate times this (100 % = as written; lower = shorter, more staccato)", "Gate scale");
        slider(tempo, P::seqTempo, tempoA, "Tempo (SEQ's; in a DAW the host's)", "Tempo");
        for (std::size_t b = 0; b < D::stepsBaseNames.size(); ++b) newBase.addItem(juce::String("1/") + D::stepsBaseNames[b], static_cast<int>(b) + 1);
        newBase.setSelectedId(2, juce::dontSendNotification);   // 1/16
        newBase.setTooltip("The duration of new steps (Add after, a click after a lane's last step)");
        addAndMakeVisible(newBase);
        newKind.addItemList({"Plain", "Dotted", "Triplet"}, 1);
        newKind.setSelectedId(1, juce::dontSendNotification);
        newKind.setTooltip("New steps plain, dotted (x 1.5) or triplet (x 2/3)");
        addAndMakeVisible(newKind);

        for (std::size_t t = 0; t < rows.size(); ++t) {
            auto& r = rows[t];
            const auto n = juce::String(static_cast<int>(t) + 1);
            r.name.setText("Track " + n, juce::dontSendNotification);
            r.name.setInterceptsMouseClicks(false, false);
            addAndMakeVisible(r.name);
            r.mute.setClickingTogglesState(false);
            r.mute.setTooltip("Mute this track: its steps stay, it plays nothing");
            r.mute.setTitle("Track " + n + " Mute");
            r.mute.onClick = [this, t] {
                if (auto* m = dynamic_cast<juce::RangedAudioParameter*>(proc.state().getParameter(lmw::param::stepsMute[t])))
                    LMWSynthProcessor::setNormalised(*m, m->getValue() >= 0.5f ? 0.0f : 1.0f);
            };
            lmw::app::tagParam(r.mute, P::stepsMute[t]);
            addAndMakeVisible(r.mute);
            slider(r.transpose, P::stepsTranspose[t], r.transposeA, "Transpose this track, in semitones (-24 to +24)", "Track " + n + " Transpose");
            r.transpose.setTextBoxStyle(juce::Slider::TextBoxRight, false, 40, 20);
            choices(r.target, P::stepsTarget[t]);
            r.target.setTooltip("Which sound this track plays: Main (Synth 1), Layer (Synth 2) or Both (as the keys do)");
            r.target.setTitle("Track " + n + " Target");
            r.targetA = std::make_unique<CA>(st, P::stepsTarget[t], r.target);
            lmw::app::tagParam(r.target, P::stepsTarget[t]);
            addAndMakeVisible(r.target);
            r.info.setInterceptsMouseClicks(false, false);
            addAndMakeVisible(r.info);
            for (int k = 0; k < D::stepsOutputs; ++k) {
                auto& s = r.sockets[static_cast<std::size_t>(k)];
                s = std::make_unique<Socket>(*this, static_cast<int>(D::stepsOut(static_cast<int>(t), k)));
                addAndMakeVisible(*s);
            }
        }
        addAndMakeVisible(lanes);
        scroll.setAutoHide(true);
        scroll.addListener(&lanes);
        addAndMakeVisible(scroll);

        // The step editor.
        for (std::size_t k = 0; k < notes.size(); ++k) {
            auto& e = notes[k];
            e.setTooltip("Note " + juce::String(static_cast<int>(k) + 1) + " of this step: type it (C4, F#3, Bb2; empty = none) and press "
                         "Enter, or play a key while this field has the focus. All empty: a rest");
            e.setTitle("Note " + juce::String(static_cast<int>(k) + 1));
            e.setSelectAllWhenFocused(true);
            e.onReturnKey = [this, k] { takeNote(k); };
            e.onFocusLost = [this, k] { takeNote(k); };
            e.onEscapeKey = [this] { refreshEditor(); };
            addAndMakeVisible(e);
        }
        for (std::size_t b = 0; b < D::stepsBaseNames.size(); ++b) base.addItem(juce::String("1/") + D::stepsBaseNames[b], static_cast<int>(b) + 1);
        base.setTooltip("Duration of this step: 1/32 … 1 (a whole note = 4 beats)");
        base.onChange = [this] { editStep("Step duration", [this](D::StepsStep& s) { s.base = static_cast<std::uint8_t>(base.getSelectedId() - 1); }); };
        addAndMakeVisible(base);
        kind.addItemList({"Plain", "Dotted", "Triplet"}, 1);
        kind.setTooltip("Plain, dotted (x 1.5: 1/8. = 3/16) or triplet (x 2/3: three 1/8t in a 1/4)");
        kind.onChange = [this] { editStep("Step duration", [this](D::StepsStep& s) { s.kind = static_cast<D::StepsDurKind>(kind.getSelectedId() - 1); }); };
        addAndMakeVisible(kind);
        const auto stepSlider = [&](juce::Slider& s, double lo, double hi, double inc, const juce::String& tip, const char* what,
                                    std::function<void(D::StepsStep&, double)> set) {
            s.setSliderStyle(juce::Slider::LinearHorizontal);
            s.setTextBoxStyle(juce::Slider::TextBoxRight, false, 52, 20);
            s.setRange(lo, hi, inc);
            s.setTooltip(tip);
            s.setTitle(what);
            s.onDragStart = [this, what] { proc.beginStep(what); dragging = true; };
            s.onDragEnd = [this] { dragging = false; proc.endStep(); };
            s.onValueChange = [this, &s, what, set] {
                if (filling) return;
                editStep(what, [&s, set](D::StepsStep& st) { set(st, s.getValue()); });
            };
            addAndMakeVisible(s);
        };
        stepSlider(gate, 1, 100, 1, "Gate: how long the notes sound, in % of the step's duration", "Step gate",
                   [](D::StepsStep& s, double v) { s.gate = static_cast<std::uint8_t>(v); });
        gate.setTextValueSuffix(" %");
        stepSlider(velocity, 1, 127, 1, "Velocity of this step's notes (1 soft … 127 hard; on the velocity sockets)", "Step velocity",
                   [](D::StepsStep& s, double v) { s.velocity = static_cast<std::uint8_t>(v); });
        stepSlider(cv, 0, 1, 0.01, "CV: a value 0 … 1 for this step on the track's cv socket (cable it to any input)", "Step CV",
                   [](D::StepsStep& s, double v) { s.cv = static_cast<float>(v); });
        tie.setTooltip("Tie: the notes hold into the next step (the same note there is not struck again)");
        tie.onClick = [this] { editStep("Step tie", [this](D::StepsStep& s) { s.tie = tie.getToggleState(); }); };
        addAndMakeVisible(tie);
        const auto button = [this](juce::TextButton& b, const juce::String& tip, std::function<void()> f) {
            b.setTooltip(tip);
            b.onClick = std::move(f);
            addAndMakeVisible(b);
        };
        button(addB, "Add a step after the selected one (Insert), with its notes and the new-step duration", [this] { addAfter(); });
        button(deleteB, "Delete the selected step (Delete)", [this] { deleteStep(); });
        button(duplicateB, "Duplicate the selected step", [this] { duplicate(); });
        button(leftB, "Move the selected step one place left (Ctrl+Left)", [this] { move(-1); });
        button(rightB, "Move the selected step one place right (Ctrl+Right)", [this] { move(1); });
        button(restB, "Make the selected step a rest (no notes; its duration stays)", [this] { editStep("Step rest", [](D::StepsStep& s) { s.notes = {-1, -1, -1, -1}; }); });
        for (auto* l : {&swingL, &gateScaleL, &tempoL, &newL, &notesL, &durL, &gateL, &velL, &cvL, &whereL, &laneHelpL, &headL, &onL, &modeL}) {
            l->setJustificationType(juce::Justification::centredLeft);
            l->setInterceptsMouseClicks(false, false);
            addAndMakeVisible(*l);
        }
        shownKey = proc.lastPlayedKey();
        startTimerHz(20);
        refresh();
    }
    ~StepsView() override { stopTimer(); }

    // S3.2: a closed popup menu leaves the focus nowhere; the editor gives it back.
    std::function<void(juce::Component::SafePointer<juce::Component>)> refocus;
    // 102-F: a socket's cable menu (the editor's showPortMenu, as for an output).
    std::function<void(int port, juce::Rectangle<int> screenArea)> portMenu;

    int selectedTrack() const noexcept { return selTrack; }
    int selectedStep() const noexcept { return selStep; }
    // A Schematic block STEPS n: this track, its first step.
    void selectTrack(int t) {
        selTrack = std::clamp(t, 0, lmw::dsp::stepsTracks - 1);
        selStep = proc.stepsPattern().tracks[static_cast<std::size_t>(selTrack)].length > 0 ? 0 : -1;
        refreshEditor();
        lanes.repaint();
    }
    // 9P /view (102-G): "steps track 1 step 3 of 8 C4/16" (step 0 = none).
    std::string viewText() const {
        const auto& tr = proc.stepsPattern().tracks[static_cast<std::size_t>(selTrack)];
        std::string s = "steps track " + std::to_string(selTrack + 1) + " step " + std::to_string(selStep + 1) + " of " + std::to_string(tr.length);
        if (selStep >= 0 && selStep < tr.length) s += " " + lmw::dsp::stepsStepText(tr.steps[static_cast<std::size_t>(selStep)]);
        return s;
    }

    void resized() override {
        auto r = getLocalBounds().reduced(8);
        auto topRow = r.removeFromTop(lmw::app::boxTitleH + 30 + lmw::app::boxPad);
        boxes.clear();
        juce::Rectangle<int> top;
        const auto take = [&](juce::Component& c, int w) { c.setBounds(top.removeFromLeft(w).reduced(2, 2)); top.removeFromLeft(4); };
        const auto box = [&](juce::Rectangle<int>& from, int w, const char* title) {
            const auto area = from.removeFromLeft(w);
            from.removeFromLeft(6);
            boxes.push_back({area, title});
            top = lmw::app::boxInner(area);
        };
        box(topRow, 4 + 76 + 4 + 70 + 4 + 70 + 4 + 44 + 4 + 80 + 4 + 4, "Transport");
        take(run, 76); take(onL, 70); take(on, 70); take(modeL, 44); take(mode, 80);
        box(topRow, 4 + 48 + 4 + 150 + 4 + 76 + 4 + 150 + 4 + 52 + 4 + 170 + 4 + 72 + 4 + 72 + 4 + 84 + 4 + 4, "Timing");
        take(swingL, 48); take(swing, 150);
        take(gateScaleL, 76); take(gateScale, 150);
        take(tempoL, 52); take(tempo, 170);
        take(newL, 72); take(newBase, 72); take(newKind, 84);
        r.removeFromTop(6);

        // The lanes (a row per track), then the step editor right below them.
        auto head = r.removeFromTop(18);
        headL.setBounds(head.removeFromLeft(leftW));
        laneHelpL.setBounds(head);
        const int editH = lmw::app::boxTitleH + 2 * 30 + lmw::app::boxPad;
        const int rowH = std::clamp((r.getHeight() - editH - 12 - 12) / lmw::dsp::stepsTracks, 40, 130);
        auto lanesArea = r.removeFromTop(rowH * lmw::dsp::stepsTracks);
        lanes.setBounds(lanesArea.withTrimmedLeft(leftW));
        for (std::size_t t = 0; t < rows.size(); ++t) {
            auto row = lanesArea.removeFromTop(rowH).withWidth(leftW - 8);
            auto& w = rows[t];
            auto line1 = row.removeFromTop(std::min(26, row.getHeight() / 2));
            w.name.setBounds(line1.removeFromLeft(62));
            w.mute.setBounds(line1.removeFromLeft(50).reduced(0, 2)); line1.removeFromLeft(4);
            w.target.setBounds(line1.removeFromLeft(76).reduced(0, 2)); line1.removeFromLeft(4);
            w.transpose.setBounds(line1.reduced(0, 2));
            auto line2 = row.removeFromTop(std::min(40, row.getHeight()));
            w.info.setBounds(line2.removeFromLeft(112));
            for (auto& s : w.sockets) s->setBounds(line2.removeFromLeft(40));
        }
        scroll.setBounds(r.removeFromTop(12).withTrimmedLeft(leftW));
        r.removeFromTop(6);
        auto editArea = r.removeFromTop(editH);
        boxes.push_back({editArea, "Step"});
        auto inner = lmw::app::boxInner(editArea);
        top = inner.removeFromTop(30);
        take(whereL, 200);
        take(notesL, 44);
        for (auto& e : notes) take(e, 56);
        take(durL, 62); take(base, 70); take(kind, 84);
        take(tie, 56);
        top = inner.removeFromTop(30);
        take(gateL, 40); take(gate, 160);
        take(velL, 56); take(velocity, 170);
        take(cvL, 28); take(cv, 150);
        take(addB, 84); take(deleteB, 64); take(duplicateB, 84); take(leftB, 34); take(rightB, 34); take(restB, 52);
        updateScroll();
    }
    void paint(juce::Graphics& g) override { g.fillAll(lmw::app::kBg); lmw::app::drawBoxes(g, boxes, fontPx); }
    void setFontSize(float px) {
        for (auto* l : {&swingL, &gateScaleL, &tempoL, &newL, &notesL, &durL, &gateL, &velL, &cvL, &whereL, &laneHelpL, &headL, &onL, &modeL})
            l->setFont(juce::FontOptions(px));
        for (auto& r : rows) { r.name.setFont(juce::FontOptions(px, juce::Font::bold)); r.info.setFont(juce::FontOptions(px)); }
        fontPx = px;
        repaint();
    }

private:
    static constexpr int leftW = 380;                    // the rows' controls and sockets left of the lanes
    static constexpr float unitPx = 26.0f;               // one 1/16 in the lanes

    // 102-F: a track's output socket (black, white ring, as the panels'); a click or Enter opens its cable menu.
    class Socket final : public juce::Component, public juce::TooltipClient {
    public:
        Socket(StepsView& v, int p) : view(v), port(p) {
            setWantsKeyboardFocus(true);
            setMouseCursor(juce::MouseCursor::PointingHandCursor);
            const auto n = lmw::dsp::outputNames[static_cast<std::size_t>(port)];
            const std::string full(n.data(), n.size());
            setTitle("Output " + juce::String(full));
            lmw::app::tagOutSocket(*this, port);
            label = juce::String(full.substr(full.find('.') + 1));
            if (label == "velocity") label = "vel";
        }
        void paint(juce::Graphics& g) override {
            const float d = 14.0f;
            const auto c = juce::Rectangle<float>(d, d).withCentre({getWidth() * 0.5f, 3.0f + d * 0.5f});
            if (hasKeyboardFocus(false) || isMouseOver()) { g.setColour(lmw::app::kFg); g.drawRect(getLocalBounds().toFloat(), 2.0f); }
            g.setColour(lmw::app::kFg);
            g.fillEllipse(c);
            g.setColour(lmw::app::kBg);
            g.drawEllipse(c.reduced(3.5f), 1.5f);
            g.setColour(lmw::app::kFg);
            g.setFont(lmw::app::smallFont(11.0f));
            g.drawText(label, getLocalBounds().withTrimmedTop(static_cast<int>(c.getBottom()) + 2), juce::Justification::centredTop, false);
        }
        juce::String getTooltip() override {
            return juce::String(std::string(lmw::dsp::useOf(static_cast<lmw::dsp::Out>(port)))) + "\nClick (or Enter): cable menu, to connect it to an input.";
        }
        void mouseDown(const juce::MouseEvent&) override { grabKeyboardFocus(); open(); }
        void mouseEnter(const juce::MouseEvent&) override { repaint(); }
        void mouseExit(const juce::MouseEvent&) override { repaint(); }
        void focusGained(FocusChangeType) override { repaint(); }
        void focusLost(FocusChangeType) override { repaint(); }
        bool keyPressed(const juce::KeyPress& k) override {
            if (k.getKeyCode() == juce::KeyPress::returnKey) { open(); return true; }
            return false;
        }
    private:
        void open() { if (view.portMenu) view.portMenu(port, getScreenBounds()); }
        StepsView& view;
        const int port;
        juce::String label;
    };

    // The four lanes: each step a box as wide as its duration; beats as ticks; the selected step framed (3 px), the
    // playing one filled. A click selects a step (after the last one: adds one).
    class Lanes final : public juce::Component, public juce::SettableTooltipClient, public juce::ScrollBar::Listener {
    public:
        explicit Lanes(StepsView& v) : view(v) {
            setWantsKeyboardFocus(true);
            setTitle("Steps lanes");
            setTooltip("A click selects a step (after a lane's last step: adds one). Left / Right: the step, Up / Down: the track, "
                       "Ctrl+Left / Right: move it, Delete: remove it, Insert: add one after it. Filled: the step playing");
        }
        void scrollBarMoved(juce::ScrollBar*, double start) override { offset = static_cast<float>(start); repaint(); }
        float offset = 0.0f;                              // pixels scrolled
        float rowH() const { return getHeight() / static_cast<float>(lmw::dsp::stepsTracks); }
        void paint(juce::Graphics& g) override {
            using lmw::app::kFg;
            using lmw::app::kBg;
            const auto& p = view.proc.stepsPattern();
            const float rh = rowH();
            for (int t = 0; t < lmw::dsp::stepsTracks; ++t) {
                const auto& tr = p.tracks[static_cast<std::size_t>(t)];
                const float y = t * rh;
                g.setColour(kFg);
                g.drawHorizontalLine(static_cast<int>(y + rh) - 1, 0.0f, static_cast<float>(getWidth()));
                const double total = tr.totalBeats();
                for (int b = 0; b <= static_cast<int>(std::ceil(std::max(total, 4.0))) + 8; ++b) {   // beats: short ticks, bars long
                    const float x = b * 4.0f * unitPx - offset;
                    if (x < -1.0f || x > getWidth()) continue;
                    g.fillRect(x, y, 1.0f, b % 4 == 0 ? 8.0f : 4.0f);
                }
                double at = 0.0;
                const int playing = view.proc.stepsStep(t);
                for (int k = 0; k < tr.length; ++k) {
                    const auto& st = tr.steps[static_cast<std::size_t>(k)];
                    const float x = static_cast<float>(at * 4.0 * unitPx) - offset, w = static_cast<float>(st.beats() * 4.0 * unitPx);
                    at += st.beats();
                    if (x + w < 0.0f || x > getWidth()) continue;
                    const auto box = juce::Rectangle<float>(x, y + 10.0f, w, rh - 14.0f).reduced(1.5f, 0.0f);
                    const bool lit = view.proc.stepsPlaying() && playing == k;
                    const bool sel = t == view.selTrack && k == view.selStep;
                    g.setColour(kFg);
                    if (lit) g.fillRect(box);
                    g.drawRect(box, sel ? 3.0f : 1.0f);
                    if (sel && hasKeyboardFocus(false)) g.drawRect(box.reduced(4.0f), 1.0f);
                    g.setColour(lit ? juce::Colour(kBg) : juce::Colour(kFg));
                    // the velocity bar along the bottom, the gate (or ~ for a tie) as its length
                    const float vh = 4.0f;
                    const auto inner = box.reduced(4.0f, 4.0f);
                    if (!st.rest()) {
                        const float gw = st.tie ? inner.getWidth() : inner.getWidth() * st.gate / 100.0f;
                        g.fillRect(inner.getX(), inner.getBottom() - vh - 3.0f, gw, 2.0f);   // the gate
                        g.fillRect(inner.getX(), inner.getBottom() - vh + 1.0f, inner.getWidth() * st.velocity / 127.0f, vh);   // velocity
                    }
                    juce::String text;
                    for (const auto n : st.notes) if (n >= 0) text += (text.isEmpty() ? "" : "\n") + juce::String(lmw::dsp::stepsNoteName(n));
                    if (text.isEmpty()) text = "-";
                    if (st.tie) text += "~";
                    g.setFont(lmw::app::smallFont(std::min(12.0f, (inner.getHeight() - 8.0f) / 4.0f + 3.0f)));
                    g.drawFittedText(text, inner.withTrimmedBottom(static_cast<int>(vh) + 4).toNearestInt(), juce::Justification::topLeft, 4, 0.7f);
                }
                if (tr.length < lmw::dsp::stepsMaxSteps) {           // where a click adds a step
                    const float x = static_cast<float>(at * 4.0 * unitPx) - offset;
                    const auto plus = juce::Rectangle<float>(x + 4.0f, y + rh * 0.5f - 6.0f, 12.0f, 12.0f);
                    g.setColour(lmw::app::kQuiet);
                    g.fillRect(plus.withSizeKeepingCentre(12.0f, 2.0f));
                    g.fillRect(plus.withSizeKeepingCentre(2.0f, 12.0f));
                }
            }
        }
        void mouseDown(const juce::MouseEvent& e) override {
            grabKeyboardFocus();
            const int t = std::clamp(static_cast<int>(e.position.y / rowH()), 0, lmw::dsp::stepsTracks - 1);
            const auto& tr = view.proc.stepsPattern().tracks[static_cast<std::size_t>(t)];
            const double beat = (e.position.x + offset) / (4.0 * unitPx);
            double at = 0.0;
            view.selTrack = t;
            for (int k = 0; k < tr.length; ++k) {
                at += tr.steps[static_cast<std::size_t>(k)].beats();
                if (beat < at) { view.selStep = k; view.refreshEditor(); repaint(); return; }
            }
            view.selStep = tr.length - 1;
            view.addAfter();                                 // after the last step: a new one
        }
        bool keyPressed(const juce::KeyPress& k) override {
            const int code = k.getKeyCode();
            const auto mods = k.getModifiers();
            const bool ctrl = mods.isCommandDown();
            if (mods.isAltDown() || mods.isShiftDown()) return false;
            if ((code == juce::KeyPress::leftKey || code == juce::KeyPress::rightKey) && ctrl) { view.move(code == juce::KeyPress::leftKey ? -1 : 1); return true; }
            if (ctrl) return false;
            const int len = view.proc.stepsPattern().tracks[static_cast<std::size_t>(view.selTrack)].length;
            if (code == juce::KeyPress::leftKey || code == juce::KeyPress::rightKey) {
                if (len > 0) view.selStep = std::clamp(view.selStep + (code == juce::KeyPress::leftKey ? -1 : 1), 0, len - 1);
                view.refreshEditor(); view.showSelected(); repaint();
                return true;
            }
            if (code == juce::KeyPress::upKey || code == juce::KeyPress::downKey) {
                view.selTrack = std::clamp(view.selTrack + (code == juce::KeyPress::upKey ? -1 : 1), 0, lmw::dsp::stepsTracks - 1);
                const int l2 = view.proc.stepsPattern().tracks[static_cast<std::size_t>(view.selTrack)].length;
                view.selStep = l2 == 0 ? -1 : std::clamp(view.selStep, 0, l2 - 1);
                view.refreshEditor(); view.showSelected(); repaint();
                return true;
            }
            if (code == juce::KeyPress::deleteKey || code == juce::KeyPress::backspaceKey) { view.deleteStep(); return true; }
            if (code == juce::KeyPress::insertKey) { view.addAfter(); return true; }
            return false;                                    // the QWERTY note keys, Space: the editor's
        }
        void focusGained(FocusChangeType) override { repaint(); }
        void focusLost(FocusChangeType) override { repaint(); }
    private:
        StepsView& view;
    };

    struct Row {
        juce::Label name, info;
        juce::TextButton mute{"Mute"};
        juce::Slider transpose;
        juce::ComboBox target;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> transposeA;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> targetA;
        std::array<std::unique_ptr<Socket>, lmw::dsp::stepsOutputs> sockets;
    };

    lmw::dsp::StepsTrack& trackOf(lmw::dsp::StepsPattern& p) { return p.tracks[static_cast<std::size_t>(selTrack)]; }
    // One edit of the pattern as one undo step (a slider drag: one step for the drag).
    void edit(const juce::String& name, const std::function<bool(lmw::dsp::StepsPattern&)>& f) {
        auto p = proc.stepsPattern();
        if (!f(p) || p == proc.stepsPattern()) return;
        if (dragging) proc.setStepsPattern(p);
        else { const LMWSynthProcessor::ScopedStep step(proc, name); proc.setStepsPattern(p); }
        refresh();
    }
    void editStep(const juce::String& name, const std::function<void(lmw::dsp::StepsStep&)>& f) {
        if (filling) return;
        edit(name, [&](lmw::dsp::StepsPattern& p) {
            auto& tr = trackOf(p);
            if (selStep < 0 || selStep >= tr.length) return false;
            f(tr.steps[static_cast<std::size_t>(selStep)]);
            return true;
        });
    }
    void addAfter() {
        edit("Step added", [this](lmw::dsp::StepsPattern& p) {
            auto& tr = trackOf(p);
            if (tr.length >= lmw::dsp::stepsMaxSteps) return false;
            lmw::dsp::StepsStep st;
            if (selStep >= 0 && selStep < tr.length) st.notes = tr.steps[static_cast<std::size_t>(selStep)].notes;
            else if (tr.length > 0) st.notes = tr.steps[static_cast<std::size_t>(tr.length - 1)].notes;
            else st.notes = {60, -1, -1, -1};
            st.base = static_cast<std::uint8_t>(std::max(0, newBase.getSelectedId() - 1));
            st.kind = static_cast<lmw::dsp::StepsDurKind>(std::max(0, newKind.getSelectedId() - 1));
            const int at = selStep < 0 || selStep >= tr.length ? tr.length : selStep + 1;
            for (int k = tr.length; k > at; --k) tr.steps[static_cast<std::size_t>(k)] = tr.steps[static_cast<std::size_t>(k - 1)];
            tr.steps[static_cast<std::size_t>(at)] = st;
            ++tr.length;
            selStep = at;
            return true;
        });
        showSelected();
    }
    void deleteStep() {
        edit("Step deleted", [this](lmw::dsp::StepsPattern& p) {
            auto& tr = trackOf(p);
            if (selStep < 0 || selStep >= tr.length) return false;
            for (int k = selStep; k + 1 < tr.length; ++k) tr.steps[static_cast<std::size_t>(k)] = tr.steps[static_cast<std::size_t>(k + 1)];
            tr.steps[static_cast<std::size_t>(tr.length - 1)] = {};
            --tr.length;
            selStep = std::min(selStep, tr.length - 1);
            return true;
        });
    }
    void duplicate() {
        edit("Step duplicated", [this](lmw::dsp::StepsPattern& p) {
            auto& tr = trackOf(p);
            if (selStep < 0 || selStep >= tr.length || tr.length >= lmw::dsp::stepsMaxSteps) return false;
            for (int k = tr.length; k > selStep; --k) tr.steps[static_cast<std::size_t>(k)] = tr.steps[static_cast<std::size_t>(k - 1)];
            ++tr.length;
            ++selStep;
            return true;
        });
        showSelected();
    }
    void move(int by) {
        edit("Step moved", [this, by](lmw::dsp::StepsPattern& p) {
            auto& tr = trackOf(p);
            const int to = selStep + by;
            if (selStep < 0 || selStep >= tr.length || to < 0 || to >= tr.length) return false;
            std::swap(tr.steps[static_cast<std::size_t>(selStep)], tr.steps[static_cast<std::size_t>(to)]);
            selStep = to;
            return true;
        });
        showSelected();
    }
    // A note field: its text (empty = none) into the step; a wrong one goes back.
    void takeNote(std::size_t k) {
        if (filling) return;
        const auto text = notes[k].getText().trim();
        std::int8_t n = -1;
        if (text.isNotEmpty()) {
            const auto v = lmw::dsp::stepsParseNote(text.toStdString());
            if (!v) { refreshEditor(); return; }
            n = static_cast<std::int8_t>(*v);
        }
        editStep("Step note", [k, n](lmw::dsp::StepsStep& s) { s.notes[k] = n; });
        notes[k].setText(n >= 0 ? juce::String(lmw::dsp::stepsNoteName(n)) : juce::String(), false);   // as written: "c4" → C4
    }
    void showSelected() {                                    // scroll the lanes so the selected step shows
        const auto& tr = proc.stepsPattern().tracks[static_cast<std::size_t>(selTrack)];
        if (selStep < 0 || selStep >= tr.length) return;
        double at = 0.0;
        for (int k = 0; k < selStep; ++k) at += tr.steps[static_cast<std::size_t>(k)].beats();
        const double x0 = at * 4.0 * unitPx, x1 = x0 + tr.steps[static_cast<std::size_t>(selStep)].beats() * 4.0 * unitPx;
        double start = scroll.getCurrentRangeStart();
        if (x0 < start) start = x0;
        else if (x1 > start + lanes.getWidth()) start = x1 - lanes.getWidth();
        scroll.setCurrentRangeStart(std::max(0.0, start));
    }
    void updateScroll() {
        double most = 0.0;
        for (const auto& tr : proc.stepsPattern().tracks) most = std::max(most, tr.totalBeats());
        const double width = (most + 4.0) * 4.0 * unitPx;
        scroll.setRangeLimits(0.0, std::max(width, static_cast<double>(lanes.getWidth())));
        scroll.setCurrentRange(scroll.getCurrentRangeStart(), lanes.getWidth());
    }
    void refresh() {
        shownVersion = proc.stepsVersion();
        const auto& p = proc.stepsPattern();
        for (std::size_t t = 0; t < rows.size(); ++t) {
            const auto& tr = p.tracks[t];
            const double b = tr.totalBeats();
            rows[t].info.setText(juce::String(tr.length) + (tr.length == 1 ? " step, " : " steps, ") + juce::String(b, b == std::floor(b) ? 0 : 2)
                                 + (b == 1.0 ? " beat" : " beats"), juce::dontSendNotification);
        }
        const int len = p.tracks[static_cast<std::size_t>(selTrack)].length;
        if (selStep >= len) selStep = len - 1;
        if (selStep < 0 && len > 0) selStep = 0;
        refreshEditor();
        updateScroll();
        lanes.repaint();
    }
    void refreshEditor() {
        const struct Fill { bool& b; Fill(bool& x) : b(x) { b = true; } ~Fill() { b = false; } } fill{filling};
        const auto& tr = proc.stepsPattern().tracks[static_cast<std::size_t>(selTrack)];
        const bool has = selStep >= 0 && selStep < tr.length;
        whereL.setText("Track " + juce::String(selTrack + 1) + (has ? ", step " + juce::String(selStep + 1) + " of " + juce::String(tr.length)
                                                                    : juce::String(": no step (click the lane)")), juce::dontSendNotification);
        const lmw::dsp::StepsStep st = has ? tr.steps[static_cast<std::size_t>(selStep)] : lmw::dsp::StepsStep{};
        for (std::size_t k = 0; k < notes.size(); ++k) {
            if (!notes[k].hasKeyboardFocus(false) || !has)
                notes[k].setText(st.notes[k] >= 0 ? juce::String(lmw::dsp::stepsNoteName(st.notes[k])) : juce::String(), false);
            notes[k].setEnabled(has);
        }
        base.setSelectedId(st.base + 1, juce::dontSendNotification);
        kind.setSelectedId(static_cast<int>(st.kind) + 1, juce::dontSendNotification);
        gate.setValue(st.gate, juce::dontSendNotification);
        velocity.setValue(st.velocity, juce::dontSendNotification);
        cv.setValue(st.cv, juce::dontSendNotification);
        tie.setToggleState(st.tie, juce::dontSendNotification);
        gate.setEnabled(has && !st.tie);
        for (juce::Component* c : {static_cast<juce::Component*>(&base), static_cast<juce::Component*>(&kind), static_cast<juce::Component*>(&velocity),
                                   static_cast<juce::Component*>(&cv), static_cast<juce::Component*>(&tie), static_cast<juce::Component*>(&deleteB),
                                   static_cast<juce::Component*>(&duplicateB), static_cast<juce::Component*>(&leftB), static_cast<juce::Component*>(&rightB),
                                   static_cast<juce::Component*>(&restB)})
            c->setEnabled(has);
    }
    void timerCallback() override {
        if (proc.stepsVersion() != shownVersion) refresh();
        const auto runText = proc.stepsRunning() || proc.stepsPlaying() ? juce::String("Stop") : juce::String("Run");
        if (run.getButtonText() != runText) run.setButtonText(runText);
        for (std::size_t t = 0; t < rows.size(); ++t) {
            const bool muted = proc.state().getRawParameterValue(lmw::param::stepsMute[t])->load() >= 0.5f;
            if (rows[t].mute.getToggleState() != muted) rows[t].mute.setToggleState(muted, juce::dontSendNotification);
        }
        std::array<int, lmw::dsp::stepsTracks> now{};
        for (int t = 0; t < lmw::dsp::stepsTracks; ++t) now[static_cast<std::size_t>(t)] = proc.stepsPlaying() ? proc.stepsStep(t) : -1;
        if (now != shownSteps) { shownSteps = now; lanes.repaint(); }
        // 102-D: a key played while a note field has the focus sets that note.
        const auto key = proc.lastPlayedKey();
        if (key != shownKey) {
            shownKey = key;
            for (std::size_t k = 0; k < notes.size(); ++k)
                if (notes[k].hasKeyboardFocus(false)) {
                    const int n = static_cast<int>(key & 0x7F);
                    if (n >= lmw::dsp::stepsNoteLowest && n <= lmw::dsp::stepsNoteHighest) {
                        notes[k].setText(juce::String(lmw::dsp::stepsNoteName(n)), false);
                        takeNote(k);
                        notes[k].selectAll();
                    }
                }
        }
    }

    LMWSynthProcessor& proc;
    std::vector<lmw::app::Box> boxes;
    float fontPx = 13.0f;
    juce::TextButton run{"Run"};
    juce::ComboBox on, mode, newBase, newKind;
    juce::Slider swing, gateScale, tempo;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> onA, modeA;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> swingA, gateScaleA, tempoA;
    std::array<Row, lmw::dsp::stepsTracks> rows;
    Lanes lanes;
    juce::ScrollBar scroll{false};
    std::array<juce::TextEditor, lmw::dsp::stepsMaxNotes> notes;
    juce::ComboBox base, kind;
    juce::Slider gate, velocity, cv;
    juce::ToggleButton tie{"Tie"};
    juce::TextButton addB{"Add after"}, deleteB{"Delete"}, duplicateB{"Duplicate"}, leftB{juce::String::fromUTF8("\xe2\x97\x80")},
        rightB{juce::String::fromUTF8("\xe2\x96\xb6")}, restB{"Rest"};
    juce::Label swingL{{}, "Swing"}, gateScaleL{{}, "Gate scale"}, tempoL{{}, "Tempo"}, newL{{}, "New step"}, notesL{{}, "Notes"},
        durL{{}, "Duration"}, gateL{{}, "Gate"}, velL{{}, "Velocity"}, cvL{{}, "CV"}, whereL,
        headL{{}, "Track, Mute, Target, Transpose (semitones); sockets"}, onL{{}, "With SEQ"}, modeL{{}, "Mode"},
        laneHelpL{{}, "Steps (a box as wide as its duration; a click selects, after the last step adds; bars: gate above, velocity below)"};
    int selTrack = 0, selStep = -1;
    bool filling = false, dragging = false;
    std::uint32_t shownVersion = 0, shownKey = 0;
    std::array<int, lmw::dsp::stepsTracks> shownSteps{-2, -2, -2, -2};
};
