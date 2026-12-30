// SPDX-License-Identifier: AGPL-3.0-or-later
// Spec S5.44 (Phase 77, choice E a): the Additive tab — on top On, Level, Set, LFO rate and Presets; the shared curves;
// the row buttons (Level, Delay, Attack, Decay, Sustain, Release, LFO depth, LFO delay) and the shown row as 9 bars
// (drag across to draw, double-click resets a bar, the hover text gives its value); below, the 9 envelopes over time.
// Phase 78 (S5.44 H): two lines of macros — Spread, Chiff, Key tilt, Velocity, Vary; Vibrato depth, delay, rate.
// Phase 79 (S5.44 I): two lines more — Breath level, Tone, Width and Fill; the Breath envelope.
// Phase 83 (S5.44 O): Custom (Off / On) on the top line; a 9th row Ratio (log bars, 0.25-16) and "From Set".
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "app/PluginProcessor.h"
#include "app/AdditivePresets.h"
#include "app/TabPresetMenu.h"
#include "app/BoxFrame.h"
#include "app/ThemeInk.h"
#include "app/ParamTag.h"  // Spec S7.18
#include "dsp/Additive.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <memory>
#include <string>
#include <vector>

class AdditiveView final : public juce::Component, private juce::Timer
{
public:
    using Preset = lmw::additive::Preset;

    static const std::vector<Preset>& presetList()
    {
        return lmw::additive::presets();
    }

    explicit AdditiveView(LMWSynthProcessor& p) : proc(p), bars(*this), drawing(*this)
    {
        using SA = juce::AudioProcessorValueTreeState::SliderAttachment;
        using CA = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
        namespace P = lmw::param;
        auto& st = proc.state();
        const auto slider = [&](juce::Slider& s, const char* id, std::unique_ptr<SA>& a, const juce::String& tip)
        {
            s.setSliderStyle(juce::Slider::LinearHorizontal);
            s.setTextBoxStyle(juce::Slider::TextBoxRight, false, 64, 20);
            s.setTooltip(tip);
            a = std::make_unique<SA>(st, id, s);
            lmw::app::tagParam(s, id);  // Spec S7.18
            addAndMakeVisible(s);
        };
        on.addItemList({"Off", "On"}, 1);
        on.setTooltip("On: nine sines per voice. They sound through MIX 2 In 3 (raise MIX 2 Level 3) or a cable from "
                      "ADDITIVE Out. Off: nothing is computed");
        onA = std::make_unique<CA>(st, P::additiveOn, on);
        lmw::app::tagParam(on, P::additiveOn);
        lmw::app::tagModule(*this, "Additive tab");
        addAndMakeVisible(on);
        for (const auto* s : lmw::dsp::sinesSetNames)
        {
            set.addItem(s, set.getNumItems() + 1);
        }
        set.setTooltip("The sines' ratios to the note: Harmonic 1-9 (flutes, recorders), Organ (drawbar footages), "
                       "Odd 1, 3, 5 ... (clarinet-like), Bell (inharmonic)");
        setA = std::make_unique<CA>(st, P::additiveSet, set);
        lmw::app::tagParam(set, P::additiveSet);
        set.onChange = [this]
        {
            bars.repaint();
        };
        addAndMakeVisible(set);
        custom.addItemList({"Off", "On"}, 1);  // S5.44 O
        custom.setTooltip(
            "Custom ratios: On plays the sines at the Ratio row's values (0.25-16 x the note; inharmonic "
            "sounds such as gamelan bars, steel pan, kalimba tines) instead of the Set's. Fill adds nothing then");
        customA = std::make_unique<CA>(st, P::additiveCustom, custom);
        lmw::app::tagParam(custom, P::additiveCustom);
        custom.onChange = [this]
        {
            bars.repaint();
        };
        addAndMakeVisible(custom);
        fromSet.setTooltip("Copy the Set's nine ratios into the Ratio row (to start a Custom set from them)");
        fromSet.onClick = [this]
        {
            copySetRatios();
        };
        addAndMakeVisible(fromSet);
        slider(level, P::additiveLevel, levelA, "Its level: the nine sines together never above it");
        slider(lfoRate, P::additiveLfoRate, lfoRateA,
               "The LFO's rate, for all nine (each sine starts at its own phase)");
        const juce::String curveTip =
            " curve for all nine: 0 straight; + fast at first, then slow; - slow at first, then fast";
        slider(attackCurve, P::additiveCurve[0], curveA[0], "Attack" + curveTip);
        slider(decayCurve, P::additiveCurve[1], curveA[1], "Decay" + curveTip);
        slider(releaseCurve, P::additiveCurve[2], curveA[2], "Release" + curveTip);
        // S5.44 H: the macros.
        slider(spread, P::additiveSpread, spreadA,
               "Spread: the higher sines start later (sine 9 up to 0.25 s after sine 1), on top of each Delay");
        slider(chiff, P::additiveChiff, chiffA,
               "Chiff: a short burst on the upper sines at the start of each note (the 'tu' of a recorder)");
        slider(keyTilt, P::additiveKeyTilt, keyTiltA,
               "Key tilt: per octave above C4 the upper sines louder (+) or softer (-); below C4 the other way");
        slider(velocity, P::additiveVelocity, velocityA,
               "Velocity: soft notes darker and slower to start, hard notes brighter and faster");
        slider(vary, P::additiveVary, varyA,
               "Vary: each note a little different (attack, decay, release and each sine's level at random)");
        for (auto* m : {&spread, &chiff, &keyTilt, &velocity, &vary})
        {
            m->setTextBoxStyle(juce::Slider::TextBoxRight, false, 48, 20);  // a longer track on the short line
        }
        slider(vibDepth, P::additiveVibDepth, vibDepthA, "Vibrato depth: the pitch of all nine, 100 % = +-50 cents");
        slider(vibDelay, P::additiveVibDelay, vibDelayA,
               "Vibrato delay: none for the first half, then fading in up to this time after the note-on");
        slider(vibRate, P::additiveVibRate, vibRateA, "Vibrato rate: how many times a second the pitch swings");
        // S5.44 I: Breath and Fill.
        slider(breath, P::additiveBreath, breathA,
               "Breath: noise through a band filter that follows the pitch (the air of a flute), on its own envelope");
        slider(breathTone, P::additiveBreathTone, breathToneA,
               "Breath tone: the band's centre as a multiple of the note's pitch");
        slider(breathWidth, P::additiveBreathWidth, breathWidthA,
               "Breath width: the band's Q; low = wide and airy, high = narrow and whistling");
        slider(fill, P::additiveFill, fillA,
               "Fill: the harmonics above sine 9 (10-24; Odd: 19-47), softer the higher, on sine 9's envelope; "
               "ADDITIVE Bright moves it. For low reeds and organ pipes. Bell: none");
        slider(breathAttack, P::additiveBreathAttack, breathAttackA,
               "Breath attack: the time from the key until the air is at its full level");
        slider(breathDecay, P::additiveBreathDecay, breathDecayA,
               "Breath decay: the time from full air down to Breath sustain");
        slider(breathSustain, P::additiveBreathSustain, breathSustainA,
               "Breath sustain: the air that stays while the key is held");
        slider(breathRelease, P::additiveBreathRelease, breathReleaseA,
               "Breath release: the time the air takes to die away after the key is let go");
        for (auto* m :
             {&breath, &breathTone, &breathWidth, &fill, &breathAttack, &breathDecay, &breathSustain, &breathRelease})
        {
            m->setTextBoxStyle(juce::Slider::TextBoxRight, false, 52, 20);
        }
        for (int r = 0; r < viewRows; ++r)
        {
            auto& b = rowButtons[static_cast<std::size_t>(r)];
            b.setButtonText(rowName(r));
            b.setRadioGroupId(78);
            b.setClickingTogglesState(true);
            // Spec S7.18: what the row is (also the "what it does" of docs/Modules.md).
            static constexpr std::array<const char*, lmw::dsp::addRows> rowTips{
                "each sine's loudness",
                "each sine's wait from the key to the start of its envelope",
                "each sine's attack: the time from its start to full level",
                "each sine's decay: the time from full level down to its Sustain",
                "each sine's sustain: the level it holds while the key stays down",
                "each sine's release: the time from the key let go to silence",
                "how much the shared LFO swings each sine's level (a slow shimmer; each sine at its own phase)",
                "each sine's wait from the key before its LFO fades in"};
            b.setTooltip(
                r == ratioRow
                    ? juce::String("Show and draw each sine's ratio to the note (log scale), used while Custom is On")
                    : "Show and draw " + juce::String(rowTips[static_cast<std::size_t>(r)]));
            b.onClick = [this, r]
            {
                if (rowButtons[static_cast<std::size_t>(r)].getToggleState())
                {
                    row = r;
                    bars.repaint();
                }
            };
            lmw::app::tagParam(b, juce::String("additive.") +
                                      (r == ratioRow ? "ratio" : lmw::dsp::addRowKeys[static_cast<std::size_t>(r)]) +
                                      "#");  // S7.18
            addAndMakeVisible(b);
        }
        rowButtons[0].setToggleState(true, juce::dontSendNotification);
        presets.setTooltip("Presets: they set all of ADDITIVE (On stays as it is)");
        presets.onClick = [this]
        {
            showPresets();
        };
        addAndMakeVisible(presets);
        for (auto* l : labels())
        {
            l->setJustificationType(juce::Justification::centredLeft);
            addAndMakeVisible(*l);
        }
        addAndMakeVisible(bars);
        addAndMakeVisible(drawing);
        startTimerHz(15);
    }

    ~AdditiveView() override
    {
        stopTimer();
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced(8);
        auto top = r.removeFromTop(30);
        const auto take = [](juce::Rectangle<int>& line, juce::Component& c, int w)
        {
            c.setBounds(line.removeFromLeft(w).reduced(2, 2));
            line.removeFromLeft(4);
        };
        take(top, onL, 28);
        take(top, on, 70);
        take(top, levelL, 42);
        take(top, level, 180);
        take(top, setL, 30);
        take(top, set, 100);
        take(top, customL, 54);
        take(top, custom, 64);  // S5.44 O
        take(top, rateL, 62);
        take(top, lfoRate, 190);
        take(top, presets, 100);
        // User 2026-12-12: not the whole window — the bars and the drawing as wide as the top line, and lower.
        r = r.withWidth(std::min(r.getWidth(), presets.getRight() - r.getX()));
        // S6.43 (Phase 80): boxes around Curves, Macros, Vibrato, Fill and Breath (its two lines).
        constexpr int line = 30, boxH = lmw::app::boxTitleH + line + lmw::app::boxPad;
        r = r.withHeight(
            std::min(r.getHeight(), barsH + drawH + 3 * boxH + (boxH + line + 4) + 5 * 4 + line + 6 + 20 + 4));
        boxes.clear();
        const auto box = [&](juce::Rectangle<int> area, const char* title)
        {
            boxes.push_back({area, title});
            return lmw::app::boxInner(area);
        };
        r.removeFromTop(4);
        auto second = box(r.removeFromTop(boxH), "Curves (all nine)");
        take(second, attackL, 50);
        take(second, attackCurve, 150);
        take(second, decayL, 50);
        take(second, decayCurve, 150);
        take(second, releaseL, 60);
        take(second, releaseCurve, 150);
        r.removeFromTop(4);
        auto third = box(r.removeFromTop(boxH), "Macros");
        take(third, spreadL, 50);
        take(third, spread, 100);
        take(third, chiffL, 40);
        take(third, chiff, 100);
        take(third, keyTiltL, 54);
        take(third, keyTilt, 100);
        take(third, velocityL, 58);
        take(third, velocity, 100);
        take(third, varyL, 36);
        take(third, vary, 100);
        r.removeFromTop(4);
        auto fourthRow = r.removeFromTop(boxH);
        auto fillBox = fourthRow.removeFromRight(210);
        fourthRow.removeFromRight(6);
        auto fourth = box(fourthRow, "Vibrato");
        take(fourth, vibDepthL, 46);
        take(fourth, vibDepth, 140);
        take(fourth, vibDelayL, 44);
        take(fourth, vibDelay, 140);
        take(fourth, vibRateL, 36);
        take(fourth, vibRate, 140);
        auto fillLine = box(fillBox, "Fill");
        take(fillLine, fillL, 54);
        take(fillLine, fill, 136);
        r.removeFromTop(4);
        auto breathArea = box(r.removeFromTop(boxH + line + 4), "Breath");
        auto fifth = breathArea.removeFromTop(line);
        take(fifth, breathL, 50);
        take(fifth, breath, 130);
        take(fifth, breathToneL, 40);
        take(fifth, breathTone, 130);
        take(fifth, breathWidthL, 44);
        take(fifth, breathWidth, 130);
        breathArea.removeFromTop(4);
        auto sixth = breathArea.removeFromTop(line);
        take(sixth, breathAttackL, 50);
        take(sixth, breathAttack, 120);
        take(sixth, breathDecayL, 46);
        take(sixth, breathDecay, 120);
        take(sixth, breathSustainL, 56);
        take(sixth, breathSustain, 120);
        take(sixth, breathReleaseL, 56);
        take(sixth, breathRelease, 120);
        r.removeFromTop(4);
        auto buttons = r.removeFromTop(30);
        take(buttons, rowL, 40);
        for (auto& b : rowButtons)
        {
            take(buttons, b, 84);
        }
        take(buttons, fromSet, 90);  // S5.44 O
        r.removeFromTop(6);
        drawing.setBounds(r.removeFromBottom(std::max(80, std::min(drawH, r.getHeight() * 2 / 5))));
        drawL.setBounds(r.removeFromBottom(20));
        r.removeFromBottom(4);
        bars.setBounds(r);
    }

    void paint(juce::Graphics& g) override
    {
        g.fillAll(lmw::app::kBg);
        lmw::app::drawBoxes(g, boxes, fontPx);
    }  // S6.43

    void setFontSize(float px)
    {
        for (auto* l : labels())
        {
            l->setFont(juce::FontOptions(px));
        }
        fontPx = px;
        repaint();
    }

    int shownRow() const noexcept
    {
        return row;
    }

    void showRow(int r)
    {
        if (r >= 0 && r < viewRows)
        {
            rowButtons[static_cast<std::size_t>(r)].setToggleState(true, juce::sendNotification);
        }
    }

    void applyPreset(const Preset& p);
    void applyValues(const juce::String& name,
                     const std::vector<std::pair<std::string, std::string>>& values);  // S7.5: also the user's
    // S3.2: a closed popup menu leaves the focus nowhere; the editor gives it back (its restoreFocus).
    std::function<void(juce::Component::SafePointer<juce::Component>)> refocus;

    static juce::Component::SafePointer<juce::Component> focusNow()
    {
        return {juce::Component::getCurrentlyFocusedComponent()};
    }

    // The table's 8 rows and (S5.44 O) the Ratio row as a 9th.
    static constexpr int ratioRow = lmw::dsp::addRows, viewRows = lmw::dsp::addRows + 1;

    static const char* rowName(int r)
    {
        return r == ratioRow ? "Ratio" : lmw::dsp::addRowNames[static_cast<std::size_t>(r)];
    }

    static float initValue(int r, int k)
    {
        return r == ratioRow ? static_cast<float>(k + 1) : lmw::dsp::addInitValue(r, k);
    }

    static const char* cellId(int r, int k)
    {
        return r == ratioRow ? lmw::param::additiveRatio[static_cast<std::size_t>(k)]
                             : lmw::param::additiveTable[static_cast<std::size_t>(r)][static_cast<std::size_t>(k)];
    }

    juce::RangedAudioParameter* cellParam(int r, int k) const
    {
        return dynamic_cast<juce::RangedAudioParameter*>(proc.state().getParameter(cellId(r, k)));
    }

    // S5.44 O: the ratio sine k plays at (Custom's or the Set's).
    double ratioOf(int k) const
    {
        if (value(lmw::param::additiveCustom) >= 0.5f)
        {
            return value(lmw::param::additiveRatio[static_cast<std::size_t>(k)]);
        }
        const auto setNow =
            static_cast<std::size_t>(std::clamp(static_cast<int>(value(lmw::param::additiveSet) + 0.5f), 0, 3));
        return lmw::dsp::sinesRatios[setNow][static_cast<std::size_t>(k)];
    }

    // S5.44 O "From Set": the Set's ratios into the Ratio row, one undo step; the row shown.
    void copySetRatios()
    {
        const auto setNow =
            static_cast<std::size_t>(std::clamp(static_cast<int>(value(lmw::param::additiveSet) + 0.5f), 0, 3));
        {
            const LMWSynthProcessor::ScopedStep step(proc, "Additive ratios from Set");
            for (int k = 0; k < 9; ++k)
            {
                if (auto* p = cellParam(ratioRow, k))
                {
                    LMWSynthProcessor::setNormalised(
                        *p, p->convertTo0to1(
                                static_cast<float>(lmw::dsp::sinesRatios[setNow][static_cast<std::size_t>(k)])));
                }
            }
        }
        showRow(ratioRow);
        bars.repaint();
    }

    float value(const char* id) const
    {
        return proc.state().getRawParameterValue(id)->load();
    }

    float cell(int r, int k) const
    {
        return value(cellId(r, k));
    }

private:
    std::vector<juce::Label*> labels()
    {
        return {&onL,      &levelL,        &setL,         &customL,        &rateL,         &attackL,     &decayL,
                &releaseL, &rowL,          &drawL,        &spreadL,        &chiffL,        &keyTiltL,    &velocityL,
                &varyL,    &vibDepthL,     &vibDelayL,    &vibRateL,       &breathL,       &breathToneL, &breathWidthL,
                &fillL,    &breathAttackL, &breathDecayL, &breathSustainL, &breathReleaseL};
    }

    // The shown row as 9 bars (bar height = the parameter's travel, so times show on their skewed scale).
    class Bars final : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        explicit Bars(AdditiveView& v) : view(v)
        {
            setTooltip("Drag across the bars to draw; double-click a bar: back to its Init value");
        }

        void paint(juce::Graphics& g) override
        {
            using lmw::app::kFg;
            const float cw = getWidth() / 9.0f, bottom = static_cast<float>(getHeight()) - labelH;
            g.setFont(lmw::app::smallFont(view.fontPx));
            for (int k = 0; k < 9; ++k)
            {
                auto* p = view.cellParam(view.row, k);
                const float v = p != nullptr ? p->getValue() : 0.0f;
                auto col = juce::Rectangle<float>(k * cw, 0.0f, cw, bottom).reduced(6.0f, 2.0f);
                g.setColour(kFg);
                g.drawRect(col, 1.0f);
                g.fillRect(col.withTop(col.getBottom() - col.getHeight() * v));
                const auto ratio = view.ratioOf(k);  // S5.44 O: Custom's while On
                g.drawText(juce::String(k + 1) + juce::String::fromUTF8("  \xc3\x97") +
                               juce::String(ratio, std::abs(ratio - std::round(ratio)) < 0.005 ? 0 : 2),
                           juce::Rectangle<float>(k * cw, bottom, cw, labelH / 2), juce::Justification::centred);
                if (p != nullptr)
                {
                    g.drawText(p->getCurrentValueAsText(),
                               juce::Rectangle<float>(k * cw, bottom + labelH / 2, cw, labelH / 2),
                               juce::Justification::centred);
                }
            }
        }

        void mouseMove(const juce::MouseEvent& e) override
        {
            const int k = column(e.position.x);
            if (auto* p = view.cellParam(view.row, k))
            {
                setTooltip("Sine " + juce::String(k + 1) + " " + juce::String(rowName(view.row)) + ": " +
                           p->getCurrentValueAsText() +
                           "\nDrag across the bars to draw; double-click a bar: back to its Init value");
            }
        }

        void mouseDown(const juce::MouseEvent& e) override
        {
            step = std::make_unique<LMWSynthProcessor::ScopedStep>(view.proc,
                                                                   "Additive " + juce::String(rowName(view.row)));
            last = column(e.position.x);
            draw(e.position);
        }

        void mouseDrag(const juce::MouseEvent& e) override
        {
            draw(e.position);
        }

        void mouseUp(const juce::MouseEvent&) override
        {
            step.reset();
        }

        void mouseDoubleClick(const juce::MouseEvent& e) override
        {
            const int k = column(e.position.x);
            if (auto* p = view.cellParam(view.row, k))
            {
                const LMWSynthProcessor::ScopedStep s(view.proc, "Additive reset");
                LMWSynthProcessor::setNormalised(*p, p->convertTo0to1(initValue(view.row, k)));
            }
            repaint();
        }

    private:
        static constexpr float labelH = 34.0f;

        int column(float x) const
        {
            return std::clamp(static_cast<int>(x / (getWidth() / 9.0f)), 0, 8);
        }

        // Sets the bar under the mouse, and every bar passed since the last point (a fast drag skips none).
        void draw(juce::Point<float> at)
        {
            const float bottom = static_cast<float>(getHeight()) - labelH;
            const float v = std::clamp((bottom - 2.0f - at.y) / std::max(1.0f, bottom - 4.0f), 0.0f, 1.0f);
            const int k = column(at.x);
            for (int c = std::min(k, last); c <= std::max(k, last); ++c)
            {
                if (auto* p = view.cellParam(view.row, c))
                {
                    LMWSynthProcessor::setNormalised(*p, v);
                }
            }
            last = k;
            repaint();
        }

        AdditiveView& view;
        std::unique_ptr<LMWSynthProcessor::ScopedStep> step;
        int last = 0;
    };

    // The nine envelopes over time (a note held 1 s, then let go), each sine's level x its envelope; its number at
    // its peak.
    class Drawing final : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        explicit Drawing(AdditiveView& v) : view(v)
        {
            setTooltip("Each sine's level over time: the key held 1 s (the dashed line), then let go");
        }

        void paint(juce::Graphics& g) override;

    private:
        AdditiveView& view;
    };

    void timerCallback() override
    {
        std::array<float, shownCount> now{};
        std::size_t i = 0;
        for (int r = 0; r < viewRows; ++r)
        {
            for (int k = 0; k < 9; ++k)
            {
                now[i++] = cell(r, k);  // with the Ratio row (S5.44 O)
            }
        }
        now[i++] = value(lmw::param::additiveSet);
        now[i++] = value(lmw::param::additiveCustom);
        for (const auto* id : lmw::param::additiveCurve)
        {
            now[i++] = value(id);
        }
        now[i++] = value(lmw::param::additiveLevel);
        now[i++] = value(lmw::param::additiveSpread);  // S5.44 H: the drawing shows Spread's delays
        if (now != shown)
        {
            shown = now;
            bars.repaint();
            drawing.repaint();
        }
    }

    void showPresets()
    {
        namespace tp = lmw::tabpresets;
        juce::PopupMenu m;
        const auto& list = presetList();
        for (const auto i : lmw::presetorder::sorted(list))  // S7.22: A–Z, Init first
        {
            m.addItem(static_cast<int>(i) + 1, juce::String(list[i].name));
        }
        const auto dir = tp::folder("ADDITIVE");  // S7.5 (Phase 80): the user's own
        const auto own = tp::ownFiles(dir);
        tp::addOwnItems(m, own, dir);
        m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&presets),
                        [safe = juce::Component::SafePointer<AdditiveView>(this), back = focusNow(), own, dir](int r)
                        {
                            if (safe == nullptr)
                            {
                                return;
                            }
                            if (r > 0 && r <= static_cast<int>(presetList().size()))
                            {
                                safe->applyPreset(presetList()[static_cast<std::size_t>(r - 1)]);
                            }
                            else if (r >= tp::ownBase && r < tp::ownBase + own.size())
                            {
                                if (const auto p = tp::load(*safe, "additive", own[r - tp::ownBase]))
                                {
                                    safe->applyValues(juce::String::fromUTF8(p->name.c_str()), p->values);
                                }
                            }
                            else if (r == tp::saveId)
                            {
                                tp::saveAs(*safe, "Additive", dir, "additive",
                                           [safe](const std::string& name)
                                           {
                                               tp::Preset p{name, {}};
                                               if (safe != nullptr)
                                               {
                                                   p.values =
                                                       tp::currentValues(safe->proc, "additive.", {"additive.on"});
                                               }
                                               return p;
                                           });
                                return;  // the dialog has the focus
                            }
                            else if (r == tp::showId)
                            {
                                dir.revealToUser();
                            }
                            if (safe->refocus)
                            {
                                safe->refocus(back);  // S3.2: the computer keys keep playing (user 2026-12-13)
                            }
                        });
    }

    static constexpr int barsH = 240, drawH = 180;  // the bars (with their labels) and the drawing, at most
    LMWSynthProcessor& proc;
    int row = 0;
    float fontPx = 13.0f;
    static constexpr std::size_t shownCount = 9 * 9 + 7;  // 9 rows x 9 sines, Set, Custom, 3 curves, Level, Spread
    std::array<float, shownCount> shown{};
    std::vector<lmw::app::Box> boxes;  // S6.43
    juce::ComboBox on, set, custom;
    juce::Slider level, lfoRate, attackCurve, decayCurve, releaseCurve;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> onA, setA, customA;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> levelA, lfoRateA;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>, 3> curveA;
    juce::Slider spread, chiff, keyTilt, velocity, vary, vibDepth, vibDelay, vibRate;  // S5.44 H
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> spreadA, chiffA, keyTiltA, velocityA, varyA,
        vibDepthA, vibDelayA, vibRateA;
    juce::Slider breath, breathTone, breathWidth, fill, breathAttack, breathDecay, breathSustain,
        breathRelease;  // S5.44 I
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> breathA, breathToneA, breathWidthA, fillA,
        breathAttackA, breathDecayA, breathSustainA, breathReleaseA;
    std::array<juce::TextButton, viewRows> rowButtons;
    juce::TextButton fromSet{"From Set"};  // S5.44 O
    juce::TextButton presets{juce::String::fromUTF8("Presets \xe2\x96\xbe")};
    juce::Label onL{{}, "On"}, levelL{{}, "Level"}, setL{{}, "Set"}, customL{{}, "Custom"}, rateL{{}, "LFO rate"},
        attackL{{}, "Attack"}, decayL{{}, "Decay"}, releaseL{{}, "Release"}, rowL{{}, "Row"}, spreadL{{}, "Spread"},
        chiffL{{}, "Chiff"}, keyTiltL{{}, "Key tilt"}, velocityL{{}, "Velocity"}, varyL{{}, "Vary"},
        vibDepthL{{}, "Depth"}, vibDelayL{{}, "Delay"}, vibRateL{{}, "Rate"}, breathL{{}, "Level"},
        breathToneL{{}, "Tone"}, breathWidthL{{}, "Width"}, fillL{{}, "Amount"}, breathAttackL{{}, "Attack"},
        breathDecayL{{}, "Decay"}, breathSustainL{{}, "Sustain"}, breathReleaseL{{}, "Release"},
        drawL{
            {},
            "The nine envelopes: each sine's level over time (key held 1 s; square-root scale, so the soft ones show)"};
    Bars bars;
    Drawing drawing;
};

inline void AdditiveView::Drawing::paint(juce::Graphics& g)
{
    using lmw::app::kFg;
    namespace P = lmw::param;
    using lmw::dsp::AddRow;
    const auto area = getLocalBounds().toFloat().reduced(1.0f);
    g.setColour(kFg);
    g.drawRect(area, 1.0f);
    // Simulated at 400 Hz with the real envelope code (Delay, curves as played).
    constexpr double rate = 400.0;
    constexpr int held = 400;
    float longest = 0.0f;
    std::array<std::vector<float>, 9> curves;
    const auto c0 = view.value(P::additiveCurve[0]), c1 = view.value(P::additiveCurve[1]),
               c2 = view.value(P::additiveCurve[2]);
    for (int k = 0; k < 9; ++k)
    {
        const float level = view.cell(static_cast<int>(AddRow::Level), k);
        if (level <= 0.0f)
        {
            continue;
        }
        lmw::dsp::Adsr e;
        e.setSampleRate(rate);
        const float spread = view.value(P::additiveSpread) * lmw::dsp::AdditiveParams::spreadMax *
                             static_cast<float>(k) / 8.0f;  // S5.44 H
        e.setShape(view.cell(static_cast<int>(AddRow::Delay), k) + spread, 0.0f, c0, c1, c2);
        e.setParameters(view.cell(static_cast<int>(AddRow::Attack), k), view.cell(static_cast<int>(AddRow::Decay), k),
                        view.cell(static_cast<int>(AddRow::Sustain), k),
                        view.cell(static_cast<int>(AddRow::Release), k));
        e.noteOn();
        auto& c = curves[static_cast<std::size_t>(k)];
        for (int i = 0; i < held + 4000 && (i < held || e.isActive()); ++i)
        {
            if (i == held)
            {
                e.noteOff();
            }
            c.push_back(level * e.next());
        }
        longest = std::max(longest, static_cast<float>(c.size()));
    }
    if (longest <= 0.0f)
    {
        g.drawText("No sine has a Level above 0", area, juce::Justification::centred);
        return;
    }
    const auto inner = area.reduced(6.0f, 14.0f);
    const float sx = inner.getWidth() / longest;
    const auto y = [&](float v)
    {
        return inner.getBottom() - inner.getHeight() * std::sqrt(std::max(0.0f, v));
    };
    const float keyUp = inner.getX() + held * sx;
    const float dash[] = {4.0f, 4.0f};
    g.drawDashedLine(juce::Line<float>(keyUp, inner.getY(), keyUp, inner.getBottom()), dash, 2, 1.0f);
    g.setFont(lmw::app::smallFont(view.fontPx - 1.0f));
    g.drawText(juce::String(longest / rate, 1) + " s", area.withTop(area.getBottom() - 14.0f).reduced(4.0f, 0.0f),
               juce::Justification::centredRight);
    for (int k = 0; k < 9; ++k)
    {
        const auto& c = curves[static_cast<std::size_t>(k)];
        if (c.empty())
        {
            continue;
        }
        juce::Path p;
        p.startNewSubPath(inner.getX(), y(c[0]));
        std::size_t peakAt = 0;
        for (std::size_t i = 1; i < c.size(); ++i)
        {
            p.lineTo(inner.getX() + static_cast<float>(i) * sx, y(c[i]));
            if (c[i] > c[peakAt])
            {
                peakAt = i;
            }
        }
        g.strokePath(p, juce::PathStrokeType(1.5f));
        const float px = inner.getX() + static_cast<float>(peakAt) * sx;
        g.drawText(juce::String(k + 1), juce::Rectangle<float>(px - 8.0f, y(c[peakAt]) - 14.0f, 16.0f, 13.0f),
                   juce::Justification::centred);
    }
}

// A preset: every ADDITIVE value but On to Init, then the preset's; one undo step.
inline void AdditiveView::applyPreset(const Preset& pr)
{
    applyValues(juce::String(pr.name), pr.values);
}

inline void AdditiveView::applyValues(const juce::String& name,
                                      const std::vector<std::pair<std::string, std::string>>& values)
{
    const LMWSynthProcessor::ScopedStep step(proc, "Additive preset " + name);
    auto& st = proc.state();
    const auto set = [&st](const std::string& id, const juce::String& text)
    {
        if (auto* p = dynamic_cast<juce::RangedAudioParameter*>(st.getParameter(id)))
        {
            if (const auto v = LMWSynthProcessor::parseValue(*p, text))
            {
                LMWSynthProcessor::setNormalised(*p, *v);
            }
        }
    };
    for (const auto* id :
         {lmw::param::additiveLevel,         lmw::param::additiveSet,         lmw::param::additiveLfoRate,
          lmw::param::additiveCurve[0],      lmw::param::additiveCurve[1],    lmw::param::additiveCurve[2],
          lmw::param::additiveSpread,        lmw::param::additiveChiff,       lmw::param::additiveKeyTilt,  // S5.44 H
          lmw::param::additiveVelocity,      lmw::param::additiveVary,        lmw::param::additiveVibDepth,
          lmw::param::additiveVibDelay,      lmw::param::additiveVibRate,     lmw::param::additiveBreath,
          lmw::param::additiveBreathTone,    lmw::param::additiveBreathWidth,  // S5.44 I
          lmw::param::additiveBreathAttack,  lmw::param::additiveBreathDecay, lmw::param::additiveBreathSustain,
          lmw::param::additiveBreathRelease, lmw::param::additiveFill,        lmw::param::additiveCustom})  // S5.44 O
    {
        if (auto* p = dynamic_cast<juce::RangedAudioParameter*>(st.getParameter(id)))
        {
            LMWSynthProcessor::setNormalised(*p, p->getDefaultValue());
        }
    }
    for (int r = 0; r < viewRows; ++r)  // with the Ratio row (S5.44 O)
    {
        for (int k = 0; k < 9; ++k)
        {
            if (auto* p = cellParam(r, k))
            {
                LMWSynthProcessor::setNormalised(*p, p->getDefaultValue());
            }
        }
    }
    for (const auto& [id, text] : values)
    {
        if (id != lmw::param::additiveOn)
        {
            set(id, juce::String::fromUTF8(text.c_str()));  // On stays (a hand-edited file)
        }
    }
}
