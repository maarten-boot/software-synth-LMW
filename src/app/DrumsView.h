// SPDX-License-Identifier: AGPL-3.0-or-later
// Spec S5.39 (Phase 65, choice G a): the Drums tab — on top Run (S5.41: the drums' own) and Key start, On, Rate, Swing,
// Level, Tempo, the four pages and Presets (the classic rhythms); per track its Sound, Mute, Tune, Decay, Level, Pan,
// Length and the page's 16 steps (a click: off → on → accent → ghost → off; right-click: off); the step each track is
// at lit.
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "app/TabPresetMenu.h"
#include "app/BoxFrame.h"
#include "app/PluginProcessor.h"
#include "app/DrumPresets.h"
#include "app/ThemeInk.h"
#include "app/ParamTag.h"  // Spec S7.18
#include <array>
#include <functional>
#include <memory>

class DrumsView final : public juce::Component, private juce::Timer
{
public:
    explicit DrumsView(LMWSynthProcessor& p) : proc(p), grid(*this)
    {
        using SA = juce::AudioProcessorValueTreeState::SliderAttachment;
        using CA = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
        namespace P = lmw::param;
        auto& st = proc.state();
        juce::StringArray sounds, rates;
        for (const auto* s : lmw::dsp::drumSoundNames)
        {
            sounds.add(s);
        }
        for (const auto* r : lmw::dsp::seqRateNames)
        {
            rates.add(r);
        }
        const auto slider = [&](juce::Slider& s, const char* id, std::unique_ptr<SA>& a, const juce::String& tip)
        {
            s.setSliderStyle(juce::Slider::LinearHorizontal);
            s.setTextBoxStyle(juce::Slider::TextBoxRight, false, 56, 20);
            s.setTooltip(tip);
            a = std::make_unique<SA>(st, id, s);
            lmw::app::tagParam(s, id);  // Spec S7.18
            addAndMakeVisible(s);
        };
        for (std::size_t t = 0; t < 8; ++t)
        {
            auto& row = rows[t];
            row.sound.addItemList(sounds, 1);
            row.sound.setTooltip(
                "Track " + juce::String(static_cast<int>(t) + 1) +
                "'s drum sound: each has its own sound model (kick, snare, toms, hats, hand drums, cymbal, gong)");
            row.soundA = std::make_unique<CA>(st, P::drumSound[t], row.sound);
            lmw::app::tagParam(row.sound, P::drumSound[t]);
            lmw::app::tagParam(row.mute, P::drumMute[t]);
            addAndMakeVisible(row.sound);
            row.mute.setClickingTogglesState(false);
            row.mute.setTooltip("Mute this track: its steps stay, it plays nothing");
            row.mute.onClick = [this, t]
            {
                if (auto* r =
                        dynamic_cast<juce::RangedAudioParameter*>(proc.state().getParameter(lmw::param::drumMute[t])))
                {
                    LMWSynthProcessor::setNormalised(*r, r->getValue() >= 0.5f ? 0.0f : 1.0f);
                }
            };
            addAndMakeVisible(row.mute);
            slider(row.tune, P::drumTune[t], row.tuneA, "Tune: the sound higher or lower, in semitones");
            slider(row.decay, P::drumDecay[t], row.decayA,
                   "Decay: how long it sounds, times the sound's own (25 % short to 400 % long)");
            slider(row.level, P::drumLevel[t], row.levelA, "Level of this track");
            slider(row.pan, P::drumPan[t], row.panA, "Pan: where it sits, from left (-100 %) to right (+100 %)");
            for (int k = 1; k <= lmw::dsp::drumMaxSteps; ++k)
            {
                row.length.addItem(juce::String(k), k);
            }
            row.length.setTooltip(
                "Steps in this track (1 to 64): tracks of different lengths drift against each other");
            row.length.onChange = [this, t]
            {
                const int n = rows[t].length.getSelectedId();
                if (n < 1 || n == proc.drumPattern().length[t])
                {
                    return;
                }
                auto p = proc.drumPattern();
                p.length[t] = n;
                const LMWSynthProcessor::ScopedStep step(proc, "Drum length");
                proc.setDrumPattern(p);
            };
            addAndMakeVisible(row.length);
        }
        run.setTooltip("Start or stop the drums (Space on this tab, Shift+Space on any tab). SEQ has its own Run; "
                       "started while SEQ plays, the drums join at its next bar");  // Spec S5.41
        run.onClick = [this]
        {
            proc.setDrumsRunning(!proc.drumsRunning());
        };
        addAndMakeVisible(run);
        keyStart.setTooltip("Key start: Run arms the drums, the first note you play starts them");
        keyStartA =
            std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(st, P::drumsKeyStart, keyStart);
        addAndMakeVisible(keyStart);
        on.addItemList({"Off", "On"}, 1);
        on.setTooltip("On: the pattern plays while Run is on; Off: silent");
        onA = std::make_unique<CA>(st, P::drumsOn, on);
        lmw::app::tagParam(on, P::drumsOn);
        lmw::app::tagParam(keyStart, P::drumsKeyStart);
        lmw::app::tagModule(*this, "DRUMS");
        addAndMakeVisible(on);
        rate.addItemList(rates, 1);
        rate.setTooltip("Step length: eighths, sixteenths, thirty-seconds, or triplets (T)");
        rateA = std::make_unique<CA>(st, P::drumsRate, rate);
        lmw::app::tagParam(rate, P::drumsRate);
        addAndMakeVisible(rate);
        slider(swing, P::drumsSwing, swingA,
               "Swing: moves every second step later (0 = straight, 50 % = a triplet feel)");
        slider(level, P::drumsLevel, levelA, "The drums' level (added to the synth before the effects)");
        slider(tempo, P::seqTempo, tempoA, "Tempo (SEQ's; in a DAW the host's)");
        for (int k = 0; k < 4; ++k)
        {
            auto& b = pages[static_cast<std::size_t>(k)];
            b.setButtonText(juce::String(k * 16 + 1) + "-" + juce::String(k * 16 + 16));
            b.setRadioGroupId(77);
            b.setClickingTogglesState(true);
            b.setTooltip("Show steps " + b.getButtonText());
            b.onClick = [this, k]
            {
                if (pages[static_cast<std::size_t>(k)].getToggleState())
                {
                    page = k;
                    grid.repaint();
                }
            };
            addAndMakeVisible(b);
        }
        pages[0].setToggleState(true, juce::dontSendNotification);
        presets.setTooltip("Classic rhythms: they set the kit, the pattern, the tempo, rate and swing");
        presets.onClick = [this]
        {
            showPresets();
        };
        addAndMakeVisible(presets);
        for (auto* l : {&soundL, &muteL, &tuneL, &decayL, &levelL, &panL, &lengthL, &stepsL, &swingL, &levelTopL,
                        &tempoL, &rateL})
        {
            l->setJustificationType(juce::Justification::centredLeft);
            addAndMakeVisible(*l);
        }
        addAndMakeVisible(grid);
        startTimerHz(20);
        refresh();
    }

    ~DrumsView() override
    {
        stopTimer();
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced(8);
        // S6.43 (Phase 80): Transport (Run, Key start, On) and Timing (Rate, Swing, Level, Tempo) in boxes.
        auto topRow = r.removeFromTop(lmw::app::boxTitleH + 30 + lmw::app::boxPad);
        boxes.clear();
        juce::Rectangle<int> top;
        const auto take = [&](juce::Component& c, int w)
        {
            c.setBounds(top.removeFromLeft(w).reduced(2, 2));
            top.removeFromLeft(4);
        };
        const auto box = [&](int w, const char* title)
        {
            const auto area = topRow.removeFromLeft(w);
            topRow.removeFromLeft(6);
            boxes.push_back({area, title});
            top = lmw::app::boxInner(area);
        };
        box(4 + 76 + 4 + 100 + 4 + 70 + 4 + 4, "Transport");
        take(run, 76);
        take(keyStart, 100);
        take(on, 70);
        box(4 + 38 + 4 + 80 + 4 + 48 + 4 + 160 + 4 + 44 + 4 + 160 + 4 + 52 + 4 + 180 + 4 + 4, "Timing");
        take(rateL, 38);
        take(rate, 80);
        take(swingL, 48);
        take(swing, 160);
        take(levelTopL, 44);
        take(level, 160);
        take(tempoL, 52);
        take(tempo, 180);
        top = lmw::app::boxInner(topRow);  // pages and Presets beside the boxes, on the controls' line
        for (auto& b : pages)
        {
            take(b, 64);
        }
        take(presets, 100);
        r.removeFromTop(6);
        auto head = r.removeFromTop(20);
        const std::array<int, 7> widths{130, 54, 150, 150, 150, 150, 70};
        juce::Label* heads[] = {&soundL, &muteL, &tuneL, &decayL, &levelL, &panL, &lengthL};
        for (std::size_t i = 0; i < widths.size(); ++i)
        {
            heads[i]->setBounds(head.removeFromLeft(widths[i]));
            head.removeFromLeft(4);
        }
        stepsL.setBounds(head);
        const int rowH = std::min(44, r.getHeight() / 8);
        auto gridArea = r.withHeight(rowH * 8);
        for (std::size_t t = 0; t < 8; ++t)
        {
            auto row = r.removeFromTop(rowH);
            auto& w = rows[t];
            juce::Component* cs[] = {&w.sound, &w.mute, &w.tune, &w.decay, &w.level, &w.pan, &w.length};
            for (std::size_t i = 0; i < widths.size(); ++i)
            {
                cs[i]->setBounds(row.removeFromLeft(widths[i]).reduced(0, 6));
                row.removeFromLeft(4);
            }
            if (t == 0)
            {
                gridArea = gridArea.withLeft(row.getX());
            }
        }
        grid.setBounds(gridArea);
    }

    void paint(juce::Graphics& g) override
    {
        g.fillAll(lmw::app::kBg);
        lmw::app::drawBoxes(g, boxes, fontPx);
    }  // S6.43

    void setFontSize(float px)
    {
        for (auto* l : {&soundL, &muteL, &tuneL, &decayL, &levelL, &panL, &lengthL, &stepsL, &swingL, &levelTopL,
                        &tempoL, &rateL})
        {
            l->setFont(juce::FontOptions(px));
        }
        fontPx = px;
        repaint();
    }

    int currentPage() const noexcept
    {
        return page;
    }

private:
    // The steps of the current page for all 8 tracks.
    class StepGrid final : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        explicit StepGrid(DrumsView& v) : view(v)
        {
            setTooltip("A click: off, on, accent (louder), ghost (soft), off. Right-click: off. Lit: the step playing");
        }

        void paint(juce::Graphics& g) override
        {
            using lmw::app::kFg;
            const auto& p = view.proc.drumPattern();
            const float cw = getWidth() / 16.0f, rh = getHeight() / 8.0f;
            for (int t = 0; t < 8; ++t)
            {
                for (int c = 0; c < 16; ++c)
                {
                    const int k = view.page * 16 + c;
                    const auto ti = static_cast<std::size_t>(t);
                    auto cell = juce::Rectangle<float>(c * cw, t * rh, cw, rh).reduced(3.0f, 6.0f);
                    if (c % 4 == 0)
                    {
                        g.setColour(kFg);
                        g.fillRect(cell.getX() - 2.5f, cell.getY(), 1.0f, cell.getHeight());
                    }  // beats
                    const bool inside = k < p.length[ti];
                    g.setColour(kFg);
                    if (!inside)
                    {
                        g.drawRect(cell.reduced(cell.getWidth() * 0.35f, cell.getHeight() * 0.35f), 1.0f);
                        continue;
                    }
                    const auto v = p.steps[ti][static_cast<std::size_t>(k)];
                    g.drawRect(cell, view.proc.drumStep(t) == k ? 3.0f : 1.0f);
                    if (v == lmw::dsp::drumOn)
                    {
                        g.fillRect(cell.reduced(cell.getWidth() * 0.22f, cell.getHeight() * 0.22f));
                    }
                    else if (v == lmw::dsp::drumAccent)
                    {
                        g.fillRect(cell.reduced(3.0f));
                    }
                    else if (v == lmw::dsp::drumGhost)
                    {
                        g.drawEllipse(cell.withSizeKeepingCentre(cell.getHeight() * 0.4f, cell.getHeight() * 0.4f),
                                      1.5f);
                    }
                }
            }
        }

        void mouseDown(const juce::MouseEvent& e) override
        {
            const int c = std::clamp(static_cast<int>(e.position.x / (getWidth() / 16.0f)), 0, 15);
            const int t = std::clamp(static_cast<int>(e.position.y / (getHeight() / 8.0f)), 0, 7);
            const int k = view.page * 16 + c;
            auto p = view.proc.drumPattern();
            const auto ti = static_cast<std::size_t>(t);
            if (k >= p.length[ti])
            {
                return;
            }
            auto& v = p.steps[ti][static_cast<std::size_t>(k)];
            v = e.mods.isPopupMenu() ? lmw::dsp::drumOff : static_cast<std::uint8_t>((v + 1) % 4);
            const LMWSynthProcessor::ScopedStep step(view.proc, "Drum step");
            view.proc.setDrumPattern(p);
            repaint();
        }

    private:
        DrumsView& view;
    };

    struct Row
    {
        juce::ComboBox sound, length;
        juce::TextButton mute{"Mute"};
        juce::Slider tune, decay, level, pan;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> soundA;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> tuneA, decayA, levelA, panA;
    };

    void timerCallback() override
    {
        if (proc.drumVersion() != shownVersion)
        {
            refresh();
        }
        const int state = proc.drumsState();  // S5.41: stopped / armed / running
        const auto runText = state == 2   ? juce::String("Stop")
                             : state == 1 ? juce::String("Armed")
                                          : juce::String("Run");
        if (run.getButtonText() != runText)
        {
            run.setButtonText(runText);
        }
        for (std::size_t t = 0; t < 8; ++t)
        {
            const bool muted = proc.state().getRawParameterValue(lmw::param::drumMute[t])->load() >= 0.5f;
            if (rows[t].mute.getToggleState() != muted)
            {
                rows[t].mute.setToggleState(muted, juce::dontSendNotification);
            }
        }
        std::array<int, 8> now{};
        for (int t = 0; t < 8; ++t)
        {
            now[static_cast<std::size_t>(t)] = proc.drumStep(t);
        }
        if (now != shownSteps)
        {
            shownSteps = now;
            grid.repaint();
        }
    }

    void refresh()
    {
        shownVersion = proc.drumVersion();
        for (std::size_t t = 0; t < 8; ++t)
        {
            rows[t].length.setSelectedId(proc.drumPattern().length[t], juce::dontSendNotification);
        }
        grid.repaint();
    }

    void showPresets()
    {
        namespace tp = lmw::tabpresets;
        juce::PopupMenu m;
        const auto& list = lmw::drumpresets::rhythms();
        for (const auto i : lmw::presetorder::sorted(list))  // S7.22: A–Z, Init first
        {
            m.addItem(static_cast<int>(i) + 1, juce::String(list[i].name));
        }
        const auto dir = tp::folder("DRUMS");  // S7.5 (Phase 80): the user's own
        const auto own = tp::ownFiles(dir);
        tp::addOwnItems(m, own, dir);
        m.showMenuAsync(
            juce::PopupMenu::Options().withTargetComponent(&presets),
            [safe = juce::Component::SafePointer<DrumsView>(this),
             back = juce::Component::SafePointer<juce::Component>(juce::Component::getCurrentlyFocusedComponent()), own,
             dir](int r)
            {
                if (safe == nullptr)
                {
                    return;
                }
                if (r > 0 && r <= static_cast<int>(lmw::drumpresets::rhythms().size()))
                {
                    safe->applyRhythm(lmw::drumpresets::rhythms()[static_cast<std::size_t>(r - 1)]);
                }
                else if (r >= tp::ownBase && r < tp::ownBase + own.size())
                {
                    if (const auto p = tp::load(*safe, "drums", own[r - tp::ownBase]))
                    {
                        safe->applyOwn(*p);
                    }
                }
                else if (r == tp::saveId)
                {
                    tp::saveAs(*safe, "Drums", dir, "drums",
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
                    safe->refocus(back);  // S3.2: the computer keys keep playing (user 2026-12-13)
                }
            });
    }

    // S7.5 (Phase 80): the kit, the tracks' settings, rate, swing, level, the tempo and the pattern.
    lmw::tabpresets::Preset currentPreset(const std::string& name)
    {
        lmw::tabpresets::Preset p{
            name, lmw::tabpresets::currentValues(proc, "drums.", {lmw::param::drumsOn, lmw::param::drumsKeyStart})};
        if (auto* t = dynamic_cast<juce::RangedAudioParameter*>(proc.state().getParameter(lmw::param::seqTempo)))
        {
            p.values.emplace_back(lmw::param::seqTempo, proc.currentText(*t));
        }
        const auto text = lmw::dsp::drumPatternText(proc.drumPattern());
        std::size_t at = 0;
        while (at < text.size())
        {  // "t1 = x..." lines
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

public:
    // S3.2: a closed popup menu leaves the focus nowhere; the editor gives it back (its restoreFocus).
    std::function<void(juce::Component::SafePointer<juce::Component>)> refocus;

    // A classic rhythm: the kit, tempo, rate, swing, On and the pattern; one undo step.
    void applyRhythm(const lmw::drumpresets::Rhythm& r)
    {
        const LMWSynthProcessor::ScopedStep step(proc, "Rhythm " + juce::String(r.name));
        const auto set = [this](const char* id, const juce::String& text)
        {
            if (auto* p = dynamic_cast<juce::RangedAudioParameter*>(proc.state().getParameter(id)))
            {
                if (const auto v = LMWSynthProcessor::parseValue(*p, text))
                {
                    LMWSynthProcessor::setNormalised(*p, *v);
                }
            }
        };
        for (std::size_t t = 0; t < 8; ++t)
        {
            set(lmw::param::drumSound[t], r.kit[t]);
            set(lmw::param::drumTune[t], "0");
            set(lmw::param::drumDecay[t], "1");
            set(lmw::param::drumLevel[t], "0.8");
            set(lmw::param::drumPan[t], "0");
            set(lmw::param::drumMute[t], "Off");
        }
        if (r.name == "Teental")
        {
            set(lmw::param::drumTune[0], "-5");
            set(lmw::param::drumTune[1], "5");
        }  // bayan low, daya high
        set(lmw::param::seqTempo, juce::String(r.tempo));
        set(lmw::param::drumsRate, r.rate);
        set(lmw::param::drumsSwing, juce::String(r.swing));
        set(lmw::param::drumsOn, "On");
        proc.setDrumPattern(lmw::dsp::parseDrumPattern(r.pattern));
    }

    // S7.5 (Phase 80): one of the user's files; On as a rhythm; tracks it does not name are empty. One undo step.
    void applyOwn(const lmw::tabpresets::Preset& p)
    {
        const LMWSynthProcessor::ScopedStep step(proc, "Drums preset " + juce::String::fromUTF8(p.name.c_str()));
        std::string pattern;
        for (const auto& [id, text] : p.values)
        {
            if (id.size() >= 2 && id[0] == 't' && id.find('.') == std::string::npos)
            {
                pattern += id + " = " + text + "\n";
                continue;
            }
            if (id != lmw::param::seqTempo && id.rfind("drums.", 0) != 0)
            {
                continue;  // only the drums' own (and the tempo)
            }
            if (auto* r = dynamic_cast<juce::RangedAudioParameter*>(proc.state().getParameter(id)))
            {
                if (const auto v = LMWSynthProcessor::parseValue(*r, juce::String::fromUTF8(text.c_str())))
                {
                    LMWSynthProcessor::setNormalised(*r, *v);
                }
            }
        }
        if (auto* on = dynamic_cast<juce::RangedAudioParameter*>(proc.state().getParameter(lmw::param::drumsOn)))
        {
            if (const auto v = LMWSynthProcessor::parseValue(*on, "On"))
            {
                LMWSynthProcessor::setNormalised(*on, *v);
            }
        }
        proc.setDrumPattern(lmw::dsp::parseDrumPattern(pattern));
    }

private:
    LMWSynthProcessor& proc;
    std::vector<lmw::app::Box> boxes;  // S6.43
    float fontPx = 13.0f;
    std::array<Row, 8> rows;
    juce::ToggleButton keyStart{"Key start"};
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> keyStartA;
    juce::TextButton run{"Run"}, presets{juce::String::fromUTF8("Presets \xe2\x96\xbe")};
    std::array<juce::TextButton, 4> pages;
    juce::ComboBox on, rate;
    juce::Slider swing, level, tempo;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> onA, rateA;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> swingA, levelA, tempoA;
    juce::Label soundL{{}, "Sound"}, muteL{{}, "Mute"}, tuneL{{}, "Tune"}, decayL{{}, "Decay"}, levelL{{}, "Level"},
        panL{{}, "Pan"}, lengthL{{}, "Length"}, stepsL{{}, "Steps (a click: on, accent, ghost, off)"},
        swingL{{}, "Swing"}, levelTopL{{}, "Level"}, tempoL{{}, "Tempo"}, rateL{{}, "Rate"};
    StepGrid grid;
    int page = 0;
    std::uint32_t shownVersion = 0;
    std::array<int, 8> shownSteps{-2, -2, -2, -2, -2, -2, -2, -2};
};
