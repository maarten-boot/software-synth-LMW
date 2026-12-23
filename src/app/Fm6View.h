// SPDX-License-Identifier: AGPL-3.0-or-later
// Spec S5.50 (Phase 110, choice M a): the FM 6 tab — on top On, Level, Feedback and Presets; the shared curves; left
// the algorithm drawn as boxes (carriers at the bottom with a thick frame, the feedback loop; a click selects an
// operator), Copy / Paste of the selected one; right a box per operator with its settings and its envelope. Scrolls
// when the window is smaller than the page.
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "app/PluginProcessor.h"
#include "app/BoxFrame.h"
#include "app/Fm6Presets.h"
#include "app/Fm6Text.h"
#include "app/ParamTag.h"  // Spec S7.18
#include "app/TabPresetMenu.h"
#include "app/ThemeInk.h"
#include "dsp/Fm6.h"
#include "ui/Fm6Drawing.h"
#include <algorithm>
#include <array>
#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>

class Fm6View final : public juce::Component, private juce::Timer
{
public:
    explicit Fm6View(LMWSynthProcessor& p) : proc(p), page(*this), plan(*this)
    {
        namespace P = lmw::param;
        lmw::app::tagModule(*this, "FM 6 tab");
        view.setViewedComponent(&page, false);
        view.setScrollBarsShown(true, true);
        addAndMakeVisible(view);

        choice(on, P::fm6On, "On",
               "On: six sine operators per voice. They sound through MIX 2 In 4 (raise MIX 2 Level 4) or a cable from "
               "FM 6 Out. Off: nothing is computed");
        slider(level, P::fm6Level, "Level", "Its level; the carriers together never above it");
        slider(feedback, P::fm6Feedback, "Feedback",
               "How much the plan's feedback operator bends itself: 0 a sine, up towards a saw-like buzz and noise");
        choice(algorithm, P::fm6Algorithm, "Algorithm",
               "The plan: which operators are heard (carriers) and which bend them (modulators), numbered 1 to 32 as "
               "on the classic six-operator synths");
        for (std::size_t c = 0; c < curves.size(); ++c)
        {
            const auto& t = lmw::app::fm6Texts[c];
            slider(curves[c], P::fm6Curve[c], t.label, t.tip);
        }
        for (int n = 0; n < lmw::dsp::fm6Ops; ++n)
        {
            for (std::size_t s = 0; s < settings; ++s)
            {
                const auto& t = lmw::app::fm6Texts[s + 3];
                const auto id = juce::String(t.id).replace("#", juce::String(n + 1));
                auto& o = operators[static_cast<std::size_t>(n)];
                if (isChoice(s))
                {
                    choice(o.choices[s == ratioAt ? 0 : 1], id, t.label, t.tip);
                }
                else
                {
                    slider(o.sliders[s], id, t.label, t.tip);
                }
                addLabel(o.labels[s], t.label);
            }
        }
        const auto stepButton = [this](juce::TextButton& b, int by, const char* tip)
        {
            b.setTooltip(tip);
            b.onClick = [this, by]
            {
                const int count = lmw::dsp::fm6Algorithms;
                algorithm.box.setSelectedId((algorithm.box.getSelectedId() - 1 + by + count) % count + 1,
                                            juce::sendNotificationSync);
            };
            page.addAndMakeVisible(b);
        };
        stepButton(previous, -1, "The algorithm before this one");
        stepButton(following, 1, "The next algorithm");
        presets.setTooltip("Presets: they set all of FM 6 (On stays as it is)");
        presets.onClick = [this]
        {
            showPresets();
        };
        page.addAndMakeVisible(presets);
        copy.setTooltip("Copy the selected operator's settings");
        copy.onClick = [this]
        {
            copyOperator();
        };
        page.addAndMakeVisible(copy);
        paste.setTooltip("Set the selected operator as the copied one (its place in the algorithm stays)");
        paste.onClick = [this]
        {
            pasteOperator();
        };
        page.addAndMakeVisible(paste);
        page.addAndMakeVisible(plan);
        addLabel(onL, "On");
        addLabel(levelL, "Level");
        addLabel(feedbackL, "Feedback");
        addLabel(curveL[0], "Attack");
        addLabel(curveL[1], "Decay");
        addLabel(curveL[2], "Release");
        select(0);
        startTimerHz(15);
    }

    ~Fm6View() override
    {
        stopTimer();
    }

    void resized() override
    {
        view.setBounds(getLocalBounds());
        const int bar = view.getScrollBarThickness();
        const bool tall = getHeight() < pageH, wide = getWidth() < pageW;
        page.setSize(std::max(pageW, getWidth() - (tall ? bar : 0)), std::max(pageH, getHeight() - (wide ? bar : 0)));
        layout();
    }

    void paint(juce::Graphics& g) override
    {
        g.fillAll(lmw::app::toJuce(lmw::ui::theme::current().rack));
    }

    void setFontSize(float px)
    {
        fontPx = px;
        for (auto* l : allLabels)
        {
            l->setFont(juce::FontOptions(px));
        }
        page.repaint();
    }

    int selectedOperator() const noexcept
    {
        return selected;
    }

    void select(int op)
    {
        if (op < 0 || op >= lmw::dsp::fm6Ops)
        {
            return;
        }
        selected = op;
        copy.setButtonText("Copy " + juce::String(op + 1));
        paste.setButtonText("Paste to " + juce::String(op + 1));
        paste.setEnabled(!clipboard().empty());
        page.repaint();
    }

    // Every FM 6 value but On to Init, then `values`; one undo step (built-in and the user's own presets, S7.5; also 9P
    // /preset "fm6 <name>").
    void applyValues(const juce::String& name, const std::vector<std::pair<std::string, std::string>>& values)
    {
        const LMWSynthProcessor::ScopedStep step(proc, "FM 6 preset " + name);
        for (auto* ap : proc.getParameters())
        {
            auto* p = dynamic_cast<juce::RangedAudioParameter*>(ap);
            if (p != nullptr && p->getParameterID().startsWith("fm6.") && p->getParameterID() != lmw::param::fm6On)
            {
                LMWSynthProcessor::setNormalised(*p, p->getDefaultValue());
            }
        }
        for (const auto& [id, text] : values)
        {
            auto* p = juce::String(id).startsWith("fm6.") && id != lmw::param::fm6On ? parameter(id) : nullptr;
            if (p != nullptr)
            {
                if (const auto v = LMWSynthProcessor::parseValue(*p, juce::String::fromUTF8(text.c_str())))
                {
                    LMWSynthProcessor::setNormalised(*p, *v);
                }
            }
        }
    }

    // S3.2: a closed popup menu leaves the focus nowhere; the editor gives it back (its restoreFocus).
    std::function<void(juce::Component::SafePointer<juce::Component>)> refocus;

private:
    using State = juce::AudioProcessorValueTreeState;
    static constexpr std::size_t settings = 12, ratioAt = 0, fixedAt = 2;  // fm6Texts from [3]
    static constexpr int pageW = 1200, pageH = 664;                        // smaller windows scroll

    static bool isChoice(std::size_t s) noexcept
    {
        return s == ratioAt || s == fixedAt;
    }

    struct Fader
    {
        juce::Slider slider;
        std::unique_ptr<State::SliderAttachment> attachment;
    };

    struct Choice
    {
        juce::ComboBox box;
        std::unique_ptr<State::ComboBoxAttachment> attachment;
    };

    struct Operator
    {
        std::array<Fader, settings> sliders;  // two of them unused (Ratio, Fixed are choices)
        std::array<Choice, 2> choices;
        std::array<juce::Label, settings> labels;
        juce::Rectangle<int> frame, envelope;
    };

    // The page the settings stand on: boxes, titles and the envelopes.
    struct Page final : juce::Component
    {
        explicit Page(Fm6View& v) : owner(v) {}

        void paint(juce::Graphics& g) override
        {
            owner.paintPage(g);
        }

        void mouseDown(const juce::MouseEvent& e) override
        {
            for (int n = 0; n < lmw::dsp::fm6Ops; ++n)
            {
                if (owner.operators[static_cast<std::size_t>(n)].frame.contains(e.getPosition()))
                {
                    owner.select(n);
                }
            }
        }

        Fm6View& owner;
    };

    // The algorithm as boxes.
    struct PlanDrawing final : juce::Component, juce::SettableTooltipClient
    {
        explicit PlanDrawing(Fm6View& v) : owner(v)
        {
            setTooltip("The algorithm: the thick boxes at the bottom are heard (carriers), the others bend the "
                       "operators below them; the loop is the feedback. Click a box to select that operator");
        }

        juce::Rectangle<float> boxOf(const lmw::ui::fm6::Drawing& d, int op) const
        {
            const auto area = getLocalBounds().toFloat().reduced(12.0f, 6.0f).withTrimmedBottom(16.0f);
            const float cw = std::min(58.0f, area.getWidth() / std::max(1.0f, d.columns));
            const float rh = std::min(62.0f, area.getHeight() / 4.0f);  // no plan has more than 4 rows
            const auto& at = d.place[static_cast<std::size_t>(op)];
            const float x = area.getCentreX() + (at.column - d.columns * 0.5f) * cw;
            const float y = area.getBottom() - (static_cast<float>(at.row) + 0.5f) * rh;
            return juce::Rectangle<float>(30.0f, 26.0f).withCentre({x, y});
        }

        void paint(juce::Graphics& g) override
        {
            using lmw::app::kFg;
            const auto& now = owner.planNow();
            const auto d = lmw::ui::fm6::draw(now);
            g.setColour(kFg);
            float out = 0.0f, left = 1e6f, right = 0.0f;
            for (int op = 0; op < lmw::dsp::fm6Ops; ++op)
            {
                const auto from = boxOf(d, op);
                if (lmw::dsp::fm6Carrier(now, op))
                {
                    out = from.getBottom() + 12.0f;
                    left = std::min(left, from.getCentreX());
                    right = std::max(right, from.getCentreX());
                    g.drawLine(from.getCentreX(), from.getBottom(), from.getCentreX(), out, 1.5f);
                    continue;
                }
                for (int to = 0; to < lmw::dsp::fm6Ops; ++to)
                {
                    if (((now.feeds[static_cast<std::size_t>(op)] >> to) & 1u) != 0)
                    {
                        const auto box = boxOf(d, to);
                        g.drawLine(from.getCentreX(), from.getBottom(), box.getCentreX(), box.getY(), 1.5f);
                    }
                }
            }
            g.drawLine(left - 1.0f, out, right + 1.0f, out, 1.5f);
            g.setFont(lmw::app::smallFont(owner.fontPx - 1.0f));
            g.drawText("Out", juce::Rectangle<float>(right + 6.0f, out - 8.0f, 40.0f, 16.0f),
                       juce::Justification::centredLeft);
            // The feedback: from the operator's bottom around its right side to the top.
            const auto from = boxOf(d, now.fbFrom - 1), to = boxOf(d, now.fbTo - 1);
            const float side = std::max(from.getRight(), to.getRight()) + 7.0f;
            juce::Path loop;
            loop.startNewSubPath(from.getCentreX() + 8.0f, from.getBottom());
            loop.lineTo(from.getCentreX() + 8.0f, from.getBottom() + 5.0f);
            loop.lineTo(side, from.getBottom() + 5.0f);
            loop.lineTo(side, to.getY() - 5.0f);
            loop.lineTo(to.getCentreX() + 8.0f, to.getY() - 5.0f);
            loop.lineTo(to.getCentreX() + 8.0f, to.getY());
            g.strokePath(loop, juce::PathStrokeType(1.0f));
            g.setFont(juce::FontOptions(owner.fontPx + 1.0f, juce::Font::bold));
            for (int op = 0; op < lmw::dsp::fm6Ops; ++op)
            {
                const auto box = boxOf(d, op);
                const bool chosen = op == owner.selected;
                g.setColour(chosen ? kFg : lmw::app::kBg);
                g.fillRect(box);
                g.setColour(kFg);
                g.drawRect(box, lmw::dsp::fm6Carrier(now, op) ? 3.0f : 1.0f);
                g.setColour(chosen ? lmw::app::kBg : kFg);
                g.drawText(juce::String(op + 1), box, juce::Justification::centred);
            }
        }

        void mouseDown(const juce::MouseEvent& e) override
        {
            const auto d = lmw::ui::fm6::draw(owner.planNow());
            for (int op = 0; op < lmw::dsp::fm6Ops; ++op)
            {
                if (boxOf(d, op).expanded(4.0f).contains(e.position))
                {
                    owner.select(op);
                }
            }
        }

        Fm6View& owner;
    };

    juce::RangedAudioParameter* parameter(const juce::String& id) const
    {
        return dynamic_cast<juce::RangedAudioParameter*>(proc.state().getParameter(id));
    }

    float value(const char* id) const
    {
        return proc.state().getRawParameterValue(id)->load();
    }

    const lmw::dsp::Fm6Plan& planNow() const
    {
        return lmw::dsp::fm6PlanOf(juce::roundToInt(value(lmw::param::fm6Algorithm)));
    }

    void slider(Fader& f, const juce::String& id, const juce::String& title, const juce::String& tip)
    {
        f.slider.setSliderStyle(juce::Slider::LinearHorizontal);
        f.slider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 56, 20);
        f.slider.setTooltip(tip);
        f.slider.setTitle(title);
        f.attachment = std::make_unique<State::SliderAttachment>(proc.state(), id, f.slider);
        lmw::app::tagParam(f.slider, id);
        page.addAndMakeVisible(f.slider);
    }

    void choice(Choice& c, const juce::String& id, const juce::String& title, const juce::String& tip)
    {
        if (auto* p = parameter(id))
        {
            c.box.addItemList(p->getAllValueStrings(), 1);
        }
        c.box.setTooltip(tip);
        c.box.setTitle(title);
        c.attachment = std::make_unique<State::ComboBoxAttachment>(proc.state(), id, c.box);
        lmw::app::tagParam(c.box, id);
        page.addAndMakeVisible(c.box);
    }

    void addLabel(juce::Label& l, const juce::String& text)
    {
        l.setText(text, juce::dontSendNotification);
        l.setJustificationType(juce::Justification::centredLeft);
        l.setInterceptsMouseClicks(false, false);  // a click there selects the operator
        l.setBorderSize({0, 2, 0, 0});
        page.addAndMakeVisible(l);
        allLabels.push_back(&l);
    }

    void layout()
    {
        const auto take = [](juce::Rectangle<int>& line, juce::Component& c, int w)
        {
            c.setBounds(line.removeFromLeft(w).reduced(2, 2));
            line.removeFromLeft(4);
        };
        auto r = page.getLocalBounds().reduced(8, 6);
        r = r.withWidth(std::min(r.getWidth(), 1500)).withHeight(std::min(r.getHeight(), 760));
        boxes.clear();
        const auto box = [&](juce::Rectangle<int> area, const juce::String& title)
        {
            boxes.push_back({area, title});
            return lmw::app::boxInner(area);
        };
        constexpr int topH = lmw::app::boxTitleH + 30 + lmw::app::boxPad;
        auto top = r.removeFromTop(topH);
        auto first = box(top.removeFromLeft(670), "FM 6");
        take(first, onL, 26);
        take(first, on.box, 68);
        take(first, levelL, 40);
        take(first, level.slider, 165);
        take(first, feedbackL, 62);
        take(first, feedback.slider, 165);
        take(first, presets, 96);
        top.removeFromLeft(6);
        auto second = box(top, "Curves (all six)");
        const int curveW = (second.getWidth() - 3 * 60) / 3;
        for (std::size_t c = 0; c < curves.size(); ++c)
        {
            take(second, curveL[c], 50);
            take(second, curves[c].slider, curveW);
        }
        r.removeFromTop(4);
        auto left = box(r.removeFromLeft(286), "Algorithm").reduced(4, 0);
        auto pick = left.removeFromTop(30);
        take(pick, previous, 36);
        take(pick, algorithm.box, 80);
        take(pick, following, 36);
        plan.setBounds(left.removeFromTop(std::min(left.getHeight() - 36, 290)));
        left.removeFromTop(6);
        auto buttons = left.removeFromTop(30);
        take(buttons, copy, 100);
        take(buttons, paste, 110);
        r.removeFromLeft(6);
        // Two columns of three: 1 2 / 3 4 / 5 6.
        const int w = (r.getWidth() - 6) / 2, h = (r.getHeight() - 8) / 3;
        for (int n = 0; n < lmw::dsp::fm6Ops; ++n)
        {
            auto& o = operators[static_cast<std::size_t>(n)];
            o.frame = {r.getX() + (n % 2) * (w + 6), r.getY() + (n / 2) * (h + 4), w, h};
            auto inner = lmw::app::boxInner(o.frame).reduced(2, 0);
            o.envelope = inner.removeFromRight(std::max(80, inner.getWidth() / 5)).reduced(4, 4);
            const int half = inner.getWidth() / 2,
                      line = std::min(34, inner.getHeight() / static_cast<int>(settings / 2));
            for (std::size_t s = 0; s < settings; ++s)
            {
                auto cell = juce::Rectangle<int>(inner.getX() + static_cast<int>(s % 2) * half,
                                                 inner.getY() + static_cast<int>(s / 2) * line, half, line);
                take(cell, o.labels[s], 62);
                juce::Component& c = isChoice(s) ? static_cast<juce::Component&>(o.choices[s == ratioAt ? 0 : 1].box)
                                                 : o.sliders[s].slider;
                c.setBounds(cell.withSizeKeepingCentre(cell.getWidth(), 26).reduced(2, 2));
            }
        }
        page.repaint();
    }

    void paintPage(juce::Graphics& g)
    {
        using lmw::app::kFg;
        g.fillAll(lmw::app::toJuce(lmw::ui::theme::current().rack));
        auto all = boxes;
        for (int n = 0; n < lmw::dsp::fm6Ops; ++n)
        {
            all.push_back({operators[static_cast<std::size_t>(n)].frame,
                           "Operator " + juce::String(n + 1) + ": " + juce::String(lmw::ui::fm6::role(planNow(), n))});
        }
        g.setColour(lmw::app::kBg);
        for (const auto& b : all)
        {
            g.fillRect(b.area.withTrimmedTop(lmw::app::boxTitleH / 2));
        }
        lmw::app::drawBoxes(g, all, fontPx);
        g.setColour(kFg);
        const auto& chosen = all[boxes.size() + static_cast<std::size_t>(selected)];
        auto frame = chosen.area.withTrimmedTop(lmw::app::boxTitleH / 2);
        g.fillRect(frame.removeFromLeft(3));  // the selected operator: three thick sides, its title stays free
        g.fillRect(frame.removeFromRight(3));
        g.fillRect(frame.removeFromBottom(3));
        for (int n = 0; n < lmw::dsp::fm6Ops; ++n)
        {
            paintEnvelope(g, static_cast<std::size_t>(n));
        }
    }

    // The operator's level over time with the real envelope code: the key held 1 s (the dashed line), then let go.
    void paintEnvelope(juce::Graphics& g, std::size_t n)
    {
        namespace P = lmw::param;
        const auto area = operators[n].envelope.toFloat();
        g.setColour(lmw::app::kFg);
        g.drawRect(area, 1.0f);
        constexpr double rate = 200.0;
        constexpr int held = 200, longest = held + 2000;
        lmw::dsp::Adsr e;
        e.setSampleRate(rate);
        e.setShape(value(P::fm6Delay[n]), 0.0f, value(P::fm6Curve[0]), value(P::fm6Curve[1]), value(P::fm6Curve[2]));
        e.setParameters(value(P::fm6Attack[n]), value(P::fm6Decay[n]), value(P::fm6Sustain[n]),
                        value(P::fm6Release[n]));
        e.noteOn();
        std::vector<float> c;
        for (int i = 0; i < longest && (i < held || e.isActive()); ++i)
        {
            if (i == held)
            {
                e.noteOff();
            }
            c.push_back(value(P::fm6OpLevel[n]) * e.next());
        }
        const auto inner = area.reduced(4.0f, 4.0f);
        const float sx = inner.getWidth() / static_cast<float>(c.size());
        const float up = inner.getX() + static_cast<float>(held) * sx;
        const float dash[] = {3.0f, 3.0f};
        g.drawDashedLine(juce::Line<float>(up, inner.getY(), up, inner.getBottom()), dash, 2, 1.0f);
        juce::Path p;
        for (std::size_t i = 0; i < c.size(); ++i)
        {
            const juce::Point<float> at{inner.getX() + static_cast<float>(i) * sx,
                                        inner.getBottom() - inner.getHeight() * c[i]};
            if (i == 0)
            {
                p.startNewSubPath(at);
            }
            else
            {
                p.lineTo(at);
            }
        }
        g.strokePath(p, juce::PathStrokeType(1.5f));
    }

    // Redraws the plan, the titles and the envelopes when a value they show changed (a host, 9P, a preset).
    void timerCallback() override
    {
        namespace P = lmw::param;
        if (!isShowing())
        {
            return;
        }
        std::vector<float> now{value(P::fm6Algorithm), value(P::fm6Curve[0]), value(P::fm6Curve[1]),
                               value(P::fm6Curve[2])};
        for (std::size_t n = 0; n < operators.size(); ++n)
        {
            for (const auto* id : {P::fm6OpLevel[n], P::fm6Delay[n], P::fm6Attack[n], P::fm6Decay[n], P::fm6Sustain[n],
                                   P::fm6Release[n]})
            {
                now.push_back(value(id));
            }
        }
        if (now != shown)
        {
            shown = std::move(now);
            page.repaint();
        }
    }

    // One operator's twelve values (0..1), shared by all FM 6 tabs of this program (main sound and LAYER).
    static std::vector<float>& clipboard()
    {
        static std::vector<float> values;
        return values;
    }

    static juce::String settingId(std::size_t s, int op)
    {
        return juce::String(lmw::app::fm6Texts[s + 3].id).replace("#", juce::String(op + 1));
    }

    void copyOperator()
    {
        clipboard().clear();
        for (std::size_t s = 0; s < settings; ++s)
        {
            const auto* p = parameter(settingId(s, selected));
            clipboard().push_back(p != nullptr ? p->getValue() : 0.0f);
        }
        paste.setEnabled(true);
    }

    void pasteOperator()
    {
        const auto values = clipboard();
        if (values.size() != settings)
        {
            return;
        }
        const LMWSynthProcessor::ScopedStep step(proc, "FM 6 paste to operator " + juce::String(selected + 1));
        for (std::size_t s = 0; s < settings; ++s)
        {
            if (auto* p = parameter(settingId(s, selected)))
            {
                LMWSynthProcessor::setNormalised(*p, values[s]);
            }
        }
    }

    void showPresets()
    {
        namespace tp = lmw::tabpresets;
        juce::PopupMenu m;
        const auto& list = lmw::fm6presets::presets();  // Phase 111
        for (std::size_t i = 0; i < list.size(); ++i)
        {
            m.addItem(static_cast<int>(i) + 1, juce::String(list[i].name));
        }
        const auto dir = tp::folder("FM 6");
        const auto own = tp::ownFiles(dir);
        tp::addOwnItems(m, own, dir);
        const juce::Component::SafePointer<juce::Component> back(juce::Component::getCurrentlyFocusedComponent());
        m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&presets),
                        [safe = juce::Component::SafePointer<Fm6View>(this), back, own, dir](int r)
                        {
                            if (safe == nullptr)
                            {
                                return;
                            }
                            const auto& builtIn = lmw::fm6presets::presets();
                            if (r > 0 && r <= static_cast<int>(builtIn.size()))
                            {
                                const auto& p = builtIn[static_cast<std::size_t>(r - 1)];
                                safe->applyValues(p.name, p.values);
                            }
                            else if (r >= tp::ownBase && r < tp::ownBase + own.size())
                            {
                                if (const auto p = tp::load(*safe, "fm6", own[r - tp::ownBase]))
                                {
                                    safe->applyValues(juce::String::fromUTF8(p->name.c_str()), p->values);
                                }
                            }
                            else if (r == tp::saveId)
                            {
                                tp::saveAs(*safe, "FM 6", dir, "fm6",
                                           [safe](const std::string& name)
                                           {
                                               tp::Preset p{name, {}};
                                               if (safe != nullptr)
                                               {
                                                   p.values = tp::currentValues(safe->proc, "fm6.", {"fm6.on"});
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
                                safe->refocus(back);  // S3.2: the computer keys keep playing
                            }
                        });
    }

    LMWSynthProcessor& proc;
    float fontPx = 13.0f;
    int selected = 0;
    std::vector<float> shown;
    std::vector<lmw::app::Box> boxes;
    std::vector<juce::Label*> allLabels;
    Page page;  // before its controls: they leave it when they are deleted
    PlanDrawing plan;
    Choice on, algorithm;
    Fader level, feedback;
    std::array<Fader, 3> curves;
    std::array<Operator, lmw::dsp::fm6Ops> operators;
    juce::Label onL, levelL, feedbackL;
    std::array<juce::Label, 3> curveL;
    juce::TextButton previous{juce::String::fromUTF8("\xe2\x97\x80")},
        following{juce::String::fromUTF8("\xe2\x96\xb6")};
    juce::TextButton copy, paste, presets{juce::String::fromUTF8("Presets \xe2\x96\xbe")};
    juce::Viewport view;  // last: lets go of the page first
};
