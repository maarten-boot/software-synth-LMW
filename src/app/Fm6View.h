// SPDX-License-Identifier: AGPL-3.0-or-later
// Spec S5.50 (Phase 110, choice M a): the FM 6 tab — on top On, Level, Feedback and Presets; the shared curves; left
// the algorithm drawn as boxes (carriers at the bottom with a thick frame, the feedback loop; a click selects an
// operator), Copy / Paste of the selected one; right a box per operator with its settings and its envelope. Scrolls
// when the window is smaller than the page. Phase 120 (Plan L72): the six operators side by side as tall columns, each
// with a "Pitch" box (VCO colour), a "Level" box (VCA colour) and an "ENV" box (ENV colour: five vertical faders, the
// curve, the ENV presets).
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "app/PluginProcessor.h"
#include "app/BoxFrame.h"
#include "app/Fm6Presets.h"
#include "app/Fm6Text.h"
#include "app/ModulePresets.h"
#include "app/ParamTag.h"  // Spec S7.18
#include "app/TabPresetMenu.h"
#include "app/ThemeInk.h"
#include "dsp/Fm6.h"
#include "ui/Contrast.h"
#include "ui/Theme.h"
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
    explicit Fm6View(LMWSynthProcessor& p) : proc(p), page(*this), drawing(*this)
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
               "How much of one operator's own output goes back into its phase input (FB in the drawing, e.g. 6 "
               "-> 6): 0 a sine, up towards a saw-like buzz and noise. Not the combined output");
        choice(algorithm, P::fm6Algorithm, "Algorithm",
               "The plan: which operators are heard (carriers) and which bend them (modulators), numbered 1 to 32 as "
               "on the classic six-operator synths; Custom: your own, wired in the drawing");
        for (std::size_t c = 0; c < curves.size(); ++c)
        {
            const auto& t = lmw::app::fm6Texts[c];
            slider(curves[c], P::fm6Curve[c], t.label, t.tip, true);  // Phase 124 (A a): vertical, as the ENVs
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
                    slider(o.sliders[s], id, t.label, t.tip, isEnv(s));
                }
                addLabel(o.labels[s], t.label);
                if (isEnv(s))
                {
                    o.labels[s].setJustificationType(juce::Justification::centred);
                    o.labels[s].setMinimumHorizontalScale(0.7f);
                }
            }
            auto& o = operators[static_cast<std::size_t>(n)];
            o.envPresets.setTooltip("ENV presets for operator " + juce::String(n + 1) +
                                    ": they set its Delay, Attack, Decay, Sustain and Release (the curves are "
                                    "shared by all six: the Curves module under the algorithm)");
            o.envPresets.onClick = [this, n]
            {
                select(n);
                showEnvPresets(n);
            };
            page.addAndMakeVisible(o.envPresets);
        }
        const auto stepButton = [this](juce::TextButton& b, int by, const char* tip)
        {
            b.setTooltip(tip);
            b.onClick = [this, by]
            {
                const int count = lmw::dsp::fm6Algorithms + 1;  // and Custom (S5.52)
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
        paste.setTooltip(
            "Set the selected operator as the copied one (its place in the algorithm stays; in Custom its connections come too, as far as they go to lower operators)");
        paste.onClick = [this]
        {
            pasteOperator();
        };
        page.addAndMakeVisible(paste);
        page.addAndMakeVisible(drawing);
        wire.onClick = [this]
        {
            if (custom())
            {
                showWiring();
            }
            else
            {
                setPlan(plan(), "FM 6 edit as Custom");
            }
        };
        page.addAndMakeVisible(wire);
        addLabel(hint, {});
        hint.setJustificationType(juce::Justification::topLeft);
        hint.setMinimumHorizontalScale(1.0f);
        addLabel(onL, "On");
        addLabel(levelL, "Level");
        addLabel(feedbackL, "Feedback");
        addLabel(curveL[0], "Attack");
        addLabel(curveL[1], "Decay");
        addLabel(curveL[2], "Release");
        for (auto& l : curveL)
        {
            l.setJustificationType(juce::Justification::centred);
            l.setMinimumHorizontalScale(0.7f);
        }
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
        const int pageW = pageWidth(), pageH = pageHeight();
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
        if (!page.getBounds().isEmpty())
        {
            layout();  // Phase 121: the faders' value fonts
        }
        page.repaint();
    }

    // Phase 121 (S5.50 A a): Menu › View size — Compact / Compact H narrow, Compact / Compact V short.
    void setViewMode(bool isNarrow, bool isShort)
    {
        if (isNarrow == narrow && isShort == shortRows)
        {
            return;
        }
        narrow = isNarrow;
        shortRows = isShort;
        resized();
    }

    // For 9P /view "fm6_page W H" (T-S5.50-compact): the smallest tab area that shows the page without scrolling.
    juce::Point<int> pageMinimum() const noexcept
    {
        return {pageWidth(), pageHeight()};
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
        showWireButton();
        page.repaint();
    }

    // Spec S5.52: the algorithm as it is wired now (Custom: the user's).
    lmw::dsp::Fm6Plan plan() const
    {
        const int a = juce::roundToInt(value(lmw::param::fm6Algorithm));
        if (a != lmw::dsp::fm6Custom)
        {
            return lmw::dsp::fm6PlanOf(a);
        }
        std::array<int, lmw::dsp::fm6Ops> route{};
        for (std::size_t k = 0; k < route.size(); ++k)
        {
            route[k] = juce::roundToInt(value(lmw::param::fm6Route[k]));
        }
        return lmw::dsp::fm6CustomPlan(route, juce::roundToInt(value(lmw::param::fm6FeedbackFrom)),
                                       juce::roundToInt(value(lmw::param::fm6FeedbackTo)) + 1);
    }

    bool custom() const
    {
        return juce::roundToInt(value(lmw::param::fm6Algorithm)) == lmw::dsp::fm6Custom;
    }

    // Phase 124 (B a, E a): where the feedback goes now, {from, to} (1-based), {0, 0} none; for the title and 9P /view
    // "fm6_feedback".
    juce::Point<int> feedbackPath() const
    {
        const auto p = plan();
        return p.fbFrom > 0 ? juce::Point<int>{p.fbFrom, p.fbTo} : juce::Point<int>{};
    }

    juce::String planTitle() const
    {
        const auto fb = feedbackPath();
        const juce::String name =
            custom() ? juce::String("Custom")
                     : "Algorithm " + juce::String(juce::roundToInt(value(lmw::param::fm6Algorithm)) + 1);
        return name + (fb.x > 0 ? ": feedback " + juce::String(fb.x) + juce::String::fromUTF8(" \xe2\x86\x92 ") +
                                      juce::String(fb.y)
                                : juce::String(": no feedback"));
    }

    // Algorithm Custom, wired as `p`; one undo step.
    void setPlan(const lmw::dsp::Fm6Plan& p, const juce::String& step)
    {
        const LMWSynthProcessor::ScopedStep one(proc, step);
        const auto set = [this](const char* id, int choiceIndex)
        {
            if (auto* q = parameter(id))
            {
                LMWSynthProcessor::setNormalised(*q, q->convertTo0to1(static_cast<float>(choiceIndex)));
            }
        };
        set(lmw::param::fm6Algorithm, lmw::dsp::fm6Custom);
        for (int k = 0; k < lmw::dsp::fm6Ops; ++k)
        {
            set(lmw::param::fm6Route[static_cast<std::size_t>(k)], lmw::dsp::fm6Route(p, k));
        }
        set(lmw::param::fm6FeedbackFrom, p.fbFrom);
        if (p.fbFrom > 0)
        {
            set(lmw::param::fm6FeedbackTo, p.fbTo - 1);
        }
        showWireButton();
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
    // S6.30: Menu › Panel gradient, for the Pitch, Level and ENV boxes (Phase 120).
    std::function<bool()> gradient;

    // Phase 120 (S5.50 D a): an ENV module preset (built-in or the user's own) onto operator `op`'s Delay, Attack,
    // Decay, Sustain and Release; one undo step. The preset's curves and Vary are not used (the curves are shared).
    void applyEnvPreset(int op, const lmw::presets::Preset& preset)
    {
        if (op < 0 || op >= lmw::dsp::fm6Ops)
        {
            return;
        }
        namespace P = lmw::param;
        const auto n = static_cast<std::size_t>(op);
        const LMWSynthProcessor::ScopedStep step(proc, "FM 6 operator " + juce::String(op + 1) + " ENV preset " +
                                                           juce::String::fromUTF8(preset.name.c_str()));
        const std::array<std::pair<const char*, const char*>, 5> keys{{{"delay", P::fm6Delay[n]},
                                                                       {"attack", P::fm6Attack[n]},
                                                                       {"decay", P::fm6Decay[n]},
                                                                       {"sustain", P::fm6Sustain[n]},
                                                                       {"release", P::fm6Release[n]}}};
        for (const auto& [key, id] : keys)
        {
            auto* p = parameter(id);
            if (p == nullptr)
            {
                continue;
            }
            float v = p->getDefaultValue();  // a key the preset has not (an older one: no Delay) is the default
            for (const auto& [k, text] : preset.values)
            {
                if (k == key)
                {
                    if (const auto parsed = LMWSynthProcessor::parseValue(*p, juce::String::fromUTF8(text.c_str())))
                    {
                        v = *parsed;
                    }
                }
            }
            LMWSynthProcessor::setNormalised(*p, v);
        }
    }

private:
    using State = juce::AudioProcessorValueTreeState;
    static constexpr std::size_t settings = 12, ratioAt = 0, fixedAt = 2;  // fm6Texts from [3]
    static constexpr std::size_t delayAt = 5, releaseAt = 9, levelAt = 4, velocityAt = 10, keyScaleAt = 11;

    // Smaller windows scroll. Phase 120: six columns side by side, 1760 wide; Phase 121 (S5.50 C a): narrow fits a
    // 1280 window without sideways scrolling (its tab area 1256, less the scroll bar), short a 1280 × 720 one nearly.
    int pageWidth() const noexcept
    {
        return narrow ? 1236 : 1760;
    }

    int pageHeight() const noexcept
    {
        return shortRows ? 528 : 664;
    }

    bool compact() const noexcept
    {
        return narrow || shortRows;
    }

    // The title band of a Pitch / Level / ENV box; compact: room for the ENV box's Presets in it.
    int bandH() const noexcept
    {
        return compact() ? 20 : 16;
    }

    static bool isChoice(std::size_t s) noexcept
    {
        return s == ratioAt || s == fixedAt;
    }

    static bool isEnv(std::size_t s) noexcept
    {
        return s >= delayAt && s <= releaseAt;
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
        juce::Rectangle<int> frame, envelope, pitchBox, levelBox, envBox;
        juce::TextButton envPresets{juce::String::fromUTF8("Presets \xe2\x96\xbe")};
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

    // The algorithm as boxes; in Custom (Spec S5.52) also where it is wired: drag from an operator, click a line.
    struct PlanDrawing final : juce::Component, juce::SettableTooltipClient
    {
        explicit PlanDrawing(Fm6View& v) : owner(v)
        {
            setTooltip(
                "The algorithm: the thick boxes go to Out (carriers, heard), the others bend the operators below "
                "them; the loop is the feedback. Click a box to select that operator. In Custom drag from an "
                "operator to a lower number to bend it, to Out to hear it, to itself (out and back) or a higher "
                "number for the feedback; click a line to remove it. Dashed: not heard, costs nothing");
            for (const auto* id : lmw::param::fm6Route)
            {
                lmw::app::tagParam(*this, id);
            }
            lmw::app::tagParam(*this, lmw::param::fm6FeedbackFrom);
            lmw::app::tagParam(*this, lmw::param::fm6FeedbackTo);
            auto& p = getProperties();  // for the module reference (S7.18)
            p.set("doc:fm6.route",
                  "Operator n goes to|Used by Algorithm Custom: where the operator goes: to Out (heard), "
                  "to lower operators (bends them), both or none. Set by dragging in the drawing");
            p.set("doc:fm6.feedbackfrom",
                  "Feedback from|Used by Algorithm Custom: the operator whose output is fed back; "
                  "none: no feedback");
            p.set("doc:fm6.feedbackto",
                  "Feedback to|Used by Algorithm Custom: the operator the feedback bends: the same or "
                  "a higher one; a lower choice counts as the same");
        }

        juce::Rectangle<float> area() const
        {
            return getLocalBounds()
                .toFloat()
                .reduced(12.0f, 6.0f)
                .withTrimmedBottom(16.0f)
                .withTrimmedTop(titleH());  // Phase 124 (B a): room for the title
        }

        juce::Rectangle<float> boxOf(const lmw::ui::fm6::Drawing& d, int op) const
        {
            const auto a = area();
            const float cw = std::min(58.0f, a.getWidth() / std::max(1.0f, d.columns));
            const float rh = std::min(62.0f, a.getHeight() / static_cast<float>(std::max(4, d.rows)));
            const auto& at = d.place[static_cast<std::size_t>(op)];
            const float x = a.getCentreX() + (at.column - d.columns * 0.5f) * cw;
            const float y = a.getBottom() - (static_cast<float>(at.row) + 0.5f) * rh;
            return juce::Rectangle<float>(std::min(30.0f, cw - 4.0f), std::min(26.0f, rh - 6.0f))
                .withCentre({x, y});  // Phase 121: smaller in the narrow Algorithm box
        }

        float outY(const lmw::ui::fm6::Drawing& d) const
        {
            for (int op = 0; op < lmw::dsp::fm6Ops; ++op)
            {
                if (d.place[static_cast<std::size_t>(op)].row == 0)
                {
                    return boxOf(d, op).getBottom() + 12.0f;
                }
            }
            return area().getBottom();
        }

        // One connection, `to` an operator or toOut; the feedback when `to` is not below `from`.
        struct Line
        {
            int from, to;
            juce::Path path;
        };

        std::vector<Line> lines(const lmw::dsp::Fm6Plan& now, const lmw::ui::fm6::Drawing& d) const
        {
            std::vector<Line> all;
            const float cw = std::min(58.0f, area().getWidth() / std::max(1.0f, d.columns));
            for (int from = 0; from < lmw::dsp::fm6Ops; ++from)
            {
                const auto a = boxOf(d, from);
                if (lmw::dsp::fm6Carrier(now, from))
                {
                    juce::Path p;
                    p.startNewSubPath(a.getCentreX(), a.getBottom());
                    if (d.place[static_cast<std::size_t>(from)].row > 0)
                    {  // a heard modulator: down the left side
                        p.startNewSubPath(a.getX() + 4.0f, a.getBottom());
                        p.quadraticTo(a.getX() - cw * 0.55f, (a.getBottom() + outY(d)) * 0.5f, a.getX() + 4.0f,
                                      outY(d));
                    }
                    else
                    {
                        p.lineTo(a.getCentreX(), outY(d));
                    }
                    all.push_back({from, lmw::ui::fm6::toOut, p});
                }
                for (int to = 0; to < from; ++to)
                {
                    if (lmw::ui::fm6::feeds(now, from, to))
                    {
                        const auto b = boxOf(d, to);
                        juce::Path p;
                        p.startNewSubPath(a.getCentreX(), a.getBottom());
                        const float side = lmw::ui::fm6::bend(d, from, to) * cw;
                        if (side != 0.0f)
                        {
                            p.quadraticTo((a.getCentreX() + b.getCentreX()) * 0.5f + side,
                                          (a.getBottom() + b.getY()) * 0.5f, b.getCentreX(), b.getY());
                        }
                        else
                        {
                            p.lineTo(b.getCentreX(), b.getY());
                        }
                        all.push_back({from, to, p});
                    }
                }
            }
            if (now.fbFrom > 0)
            {  // the feedback: from the operator's bottom around its right side to the top
                const auto from = boxOf(d, now.fbFrom - 1), to = boxOf(d, now.fbTo - 1);
                const float side = std::max(from.getRight(), to.getRight()) + 7.0f;
                juce::Path loop;
                loop.startNewSubPath(from.getCentreX() + 8.0f, from.getBottom());
                loop.lineTo(from.getCentreX() + 8.0f, from.getBottom() + 5.0f);
                loop.lineTo(side, from.getBottom() + 5.0f);
                loop.lineTo(side, to.getY() - 5.0f);
                loop.lineTo(to.getCentreX() + 8.0f, to.getY() - 5.0f);
                loop.lineTo(to.getCentreX() + 8.0f, to.getY());
                all.push_back({now.fbFrom - 1, now.fbTo - 1, loop});
            }
            return all;
        }

        float titleH() const
        {
            return owner.fontPx + 6.0f;
        }

        // Phase 124 (B a): the colour of the feedback loop — NOISE orange made dark enough for the contrast setting.
        static juce::Colour feedbackColour()
        {
            const auto& pal = lmw::ui::theme::current();
            return lmw::app::toJuce(lmw::ui::enforceContrast(pal.unitColour(lmw::ui::theme::Unit::Noise),
                                                             pal.background,
                                                             std::max(7.0, pal.minRatio)));  // a thin line: 7:1
        }

        void paint(juce::Graphics& g) override
        {
            using lmw::app::kFg;
            const auto now = owner.plan();
            const auto d = lmw::ui::fm6::draw(now);
            const auto reaching = lmw::dsp::fm6Reaching(now);
            const bool own = owner.custom();
            g.setColour(kFg);
            {  // Phase 124 (B a): the plan boxed in, titled with where its feedback goes
                const auto frame = getLocalBounds().toFloat().reduced(1.0f);
                g.drawRect(frame, 1.0f);
                g.setFont(juce::FontOptions(owner.fontPx, juce::Font::bold));
                g.drawText(owner.planTitle(), frame.withHeight(titleH()).reduced(6.0f, 0.0f),
                           juce::Justification::centredLeft, true);
            }
            const float out = outY(d);
            float left = own ? area().getX() : 1e6f, right = own ? area().getRight() - 40.0f : 0.0f;
            for (const auto& l : lines(now, d))
            {
                if (l.to != lmw::ui::fm6::toOut && l.to >= l.from)
                {  // Phase 124 (B a): the feedback, in its own colour, an arrow into the operator it bends, "FB"
                    g.setColour(feedbackColour());
                    g.strokePath(l.path, juce::PathStrokeType(2.0f));
                    const auto end = l.path.getCurrentPosition();
                    juce::Path arrow;
                    arrow.addTriangle(end.x - 4.0f, end.y - 6.0f, end.x + 4.0f, end.y - 6.0f, end.x, end.y);
                    g.fillPath(arrow);
                    const auto b = l.path.getBounds();
                    g.setFont(juce::FontOptions(owner.fontPx - 1.0f, juce::Font::bold));
                    g.drawText("FB", juce::Rectangle<float>(b.getRight() + 2.0f, b.getCentreY() - 8.0f, 24.0f, 16.0f),
                               juce::Justification::centredLeft, false);
                    g.setColour(kFg);
                    continue;
                }
                g.strokePath(l.path, juce::PathStrokeType(1.5f));
                if (l.to == lmw::ui::fm6::toOut)
                {
                    left = std::min(left, l.path.getCurrentPosition().x);
                    right = std::max(right, l.path.getCurrentPosition().x);
                }
            }
            g.drawLine(left - 1.0f, out, right + 1.0f, out, dragging && target == lmw::ui::fm6::toOut ? 4.0f : 1.5f);
            g.setFont(lmw::app::smallFont(owner.fontPx - 1.0f));
            g.drawText("Out", juce::Rectangle<float>(right + 6.0f, out - 8.0f, 40.0f, 16.0f),
                       juce::Justification::centredLeft);
            g.setFont(juce::FontOptions(owner.fontPx + 1.0f, juce::Font::bold));
            for (int op = 0; op < lmw::dsp::fm6Ops; ++op)
            {
                const auto box = boxOf(d, op);
                const bool chosen = op == owner.selected;
                g.setColour(chosen ? kFg : lmw::app::kBg);
                g.fillRect(box);
                g.setColour(kFg);
                if (((reaching >> op) & 1u) == 0)
                {  // reaches Out nowhere: dashed, as "no effect" elsewhere
                    const float dash[] = {4.0f, 3.0f};
                    juce::Path edge, dashed;
                    edge.addRectangle(box.reduced(0.5f));
                    juce::PathStrokeType(1.0f).createDashedStroke(dashed, edge, dash, 2);
                    g.fillPath(dashed);
                }
                else
                {
                    g.drawRect(box, lmw::dsp::fm6Carrier(now, op) ? 3.0f : 1.0f);
                }
                if (dragging && op == target)
                {
                    g.drawRect(box.expanded(4.0f), 2.0f);
                }
                g.setColour(chosen ? lmw::app::kBg : kFg);
                g.drawText(juce::String(op + 1), box, juce::Justification::centred);
            }
            if (dragging)
            {
                g.setColour(kFg);
                g.drawLine({boxOf(d, grabbed).getCentre(), pointer}, 2.0f);
            }
        }

        int boxAt(juce::Point<float> p) const
        {
            const auto d = lmw::ui::fm6::draw(owner.plan());
            int best = none;
            float nearest = 1e9f;
            for (int op = 0; op < lmw::dsp::fm6Ops; ++op)
            {
                const auto box = boxOf(d, op);
                if (box.expanded(4.0f).contains(p) && box.getCentre().getDistanceFrom(p) < nearest)
                {
                    nearest = box.getCentre().getDistanceFrom(p);
                    best = op;
                }
            }
            return best;
        }

        void mouseDown(const juce::MouseEvent& e) override
        {
            grabbed = boxAt(e.position);
            dragging = wentOut = false;
            if (grabbed != none)
            {
                owner.select(grabbed);
            }
        }

        void mouseDrag(const juce::MouseEvent& e) override
        {
            if (grabbed == none || !owner.custom() || (!dragging && e.getDistanceFromDragStart() < 6))
            {
                return;
            }
            dragging = true;
            pointer = e.position;
            target = boxAt(pointer);
            wentOut = wentOut || target != grabbed;
            if (target == grabbed && !wentOut)
            {
                target = none;
            }
            if (target == none && pointer.y > outY(lmw::ui::fm6::draw(owner.plan())) - 8.0f)
            {
                target = lmw::ui::fm6::toOut;
            }
            repaint();
        }

        void mouseUp(const juce::MouseEvent& e) override
        {
            namespace ui = lmw::ui::fm6;
            const auto now = owner.plan();
            if (dragging)
            {
                dragging = false;
                if (target != none && !ui::isConnected(now, grabbed, target))
                {
                    owner.setPlan(ui::connected(now, grabbed, target),
                                  "FM 6 wire operator " + juce::String(grabbed + 1));
                }
                repaint();
                return;
            }
            if (grabbed != none || !owner.custom())
            {
                return;
            }
            const Line* hit = nullptr;
            float nearest = 6.0f;  // pixels
            const auto all = lines(now, ui::draw(now));
            for (const auto& l : all)
            {
                juce::Point<float> on;
                l.path.getNearestPoint(e.position, on);
                if (on.getDistanceFrom(e.position) < nearest)
                {
                    nearest = on.getDistanceFrom(e.position);
                    hit = &l;
                }
            }
            if (hit != nullptr)
            {
                owner.setPlan(ui::removed(now, hit->from, hit->to),
                              "FM 6 unwire operator " + juce::String(hit->from + 1));
            }
        }

        static constexpr int none = -2;
        Fm6View& owner;
        int grabbed = none, target = none;
        bool dragging = false, wentOut = false;  // wentOut: the pointer has been outside the box it started in
        juce::Point<float> pointer;
    };

    juce::RangedAudioParameter* parameter(const juce::String& id) const
    {
        return dynamic_cast<juce::RangedAudioParameter*>(proc.state().getParameter(id));
    }

    float value(const char* id) const
    {
        return proc.state().getRawParameterValue(id)->load();
    }

    void showWireButton()
    {
        const bool own = custom();
        wire.setButtonText(own ? "Wire " + juce::String(selected + 1) + juce::String::fromUTF8(" \xe2\x96\xbe")
                               : juce::String("Edit as Custom"));
        wire.setTooltip(own ? "Where the selected operator goes: to Out, to a lower operator, or as feedback to itself "
                              "or a higher one (the same as dragging in the drawing)"
                            : "Copy this algorithm to Custom, where you can wire the operators yourself");
        const bool silent = lmw::dsp::fm6Reaching(plan()) == 0;
        hint.setText(silent ? "Nothing goes to Out: silent. Drag from an operator down to Out"
                     : own  ? "Drag from an operator to a lower number to bend it, to Out to hear it, to itself (out "
                              "and back) or a higher number for feedback. Click a line to remove it"
                            : "To rewire it: Edit as Custom",
                     juce::dontSendNotification);
    }

    // The connections of the selected operator as a menu: without the mouse, and to see them in words.
    void showWiring()
    {
        namespace ui = lmw::ui::fm6;
        const auto p = plan();
        const int from = selected;
        juce::PopupMenu m;
        m.addSectionHeader("Operator " + juce::String(from + 1));
        m.addItem(1, "To Out (heard)", true, ui::isConnected(p, from, ui::toOut));
        for (int to = 0; to < lmw::dsp::fm6Ops; ++to)
        {
            m.addItem(to + 2,
                      to < from    ? "Bends operator " + juce::String(to + 1)
                      : to == from ? juce::String("Feedback to itself")
                                   : "Feedback to operator " + juce::String(to + 1),
                      true, ui::isConnected(p, from, to));
        }
        const juce::Component::SafePointer<juce::Component> back(juce::Component::getCurrentlyFocusedComponent());
        m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&wire),
                        [safe = juce::Component::SafePointer<Fm6View>(this), back, from](int r)
                        {
                            if (safe == nullptr)
                            {
                                return;
                            }
                            if (r > 0)
                            {
                                safe->toggle(from, r - 2);  // 1: Out (-1)
                            }
                            if (safe->refocus)
                            {
                                safe->refocus(back);
                            }
                        });
    }

    void toggle(int from, int to)
    {
        namespace ui = lmw::ui::fm6;
        const auto p = plan();
        setPlan(ui::isConnected(p, from, to) ? ui::removed(p, from, to) : ui::connected(p, from, to),
                "FM 6 wire operator " + juce::String(from + 1));
    }

    void slider(Fader& f, const juce::String& id, const juce::String& title, const juce::String& tip,
                bool vertical = false)
    {
        f.slider.setSliderStyle(vertical ? juce::Slider::LinearVertical : juce::Slider::LinearHorizontal);
        f.slider.setTextBoxStyle(vertical ? juce::Slider::TextBoxBelow : juce::Slider::TextBoxRight, false, 56, 20);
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
        r = r.withWidth(std::min(r.getWidth(), 2200)).withHeight(std::min(r.getHeight(), 900));
        boxes.clear();
        const auto box = [&](juce::Rectangle<int> area, const juce::String& title)
        {
            boxes.push_back({area, title});
            return lmw::app::boxInner(area);
        };
        constexpr int topH = lmw::app::boxTitleH + 30 + lmw::app::boxPad;
        auto top = r.removeFromTop(topH);
        // Phase 124 (S5.50 A a, C a): the top keeps On, Level and Presets; Feedback and the Curves moved to the
        // Algorithm column.
        auto first = box(top.removeFromLeft(narrow ? 400 : 440), "FM 6");
        take(first, onL, 26);
        take(first, on.box, 68);
        take(first, levelL, 40);
        take(first, level.slider, narrow ? 140 : 165);
        take(first, presets, 96);
        r.removeFromTop(4);
        auto left = box(r.removeFromLeft(narrow ? 200 : 286), "Algorithm").reduced(4, 0);
        // Phase 124 (A a): the Curves of all six ENVs as a small blue module at the bottom: three vertical faders and
        // one DADSR drawn with those shapes.
        const int below = 30 + (compact() ? 28 : 32) + 6 + (narrow ? 60 : 30) + 6 + 30 + (shortRows ? 0 : 40);
        const int above = 30 + (shortRows ? 240 : 290) + below + 4;  // everything above it at full size
        curvesBox = left.removeFromBottom(std::max(shortRows ? 104 : 150, left.getHeight() - above)).withTrimmedTop(2);
        {
            auto c = curvesBox.withTrimmedTop(bandH() + 2).reduced(narrow ? 2 : 4, 0).withTrimmedBottom(3);
            const int fw = std::min(48, (c.getWidth() * 3 / 5) / 3), valueH = narrow ? 16 : 20, labelH = 16;
            for (std::size_t k = 0; k < curves.size(); ++k)
            {
                auto column = c.removeFromLeft(fw);
                curveL[k].setBounds(column.removeFromTop(labelH));
                auto& slider = curves[k].slider;
                slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, column.getWidth() - 2, valueH);
                slider.setBounds(column);
                for (auto* child : slider.getChildren())
                {
                    if (auto* v = dynamic_cast<juce::Label*>(child))
                    {
                        v->setFont(juce::FontOptions(narrow ? fontPx - 2.0f : fontPx));
                        v->setMinimumHorizontalScale(narrow ? 0.6f : 0.8f);
                        v->setBorderSize({1, 0, 1, 0});
                    }
                }
            }
            curvesDrawing = c.withTrimmedLeft(4).reduced(0, 4);
        }
        left.removeFromBottom(4);
        auto pick = left.removeFromTop(30);
        take(pick, previous, 36);
        take(pick, algorithm.box, narrow ? 92 : 100);
        take(pick, following, 36);
        drawing.setBounds(left.removeFromTop(std::max(120, std::min(left.getHeight() - below, shortRows ? 240 : 290))));
        // Phase 124 (C a): Feedback beside the drawing, where its loop is drawn
        auto fb = left.removeFromTop(compact() ? 28 : 32);
        take(fb, feedbackL, 62);
        feedback.slider.setTextBoxStyle(juce::Slider::TextBoxRight, false, narrow ? 46 : 56, 20);
        feedback.slider.setBounds(fb.reduced(2, 2));
        left.removeFromTop(6);
        auto buttons = left.removeFromTop(30);
        take(buttons, copy, 100);
        if (narrow)
        {  // Phase 121 (B a): stacked
            buttons = left.removeFromTop(30);
        }
        take(buttons, paste, 110);
        left.removeFromTop(6);
        auto wiring = left.removeFromTop(30);
        take(wiring, wire, 150);
        hint.setBounds(left.removeFromTop(std::max(0, std::min(left.getHeight(), 90))).reduced(2, 4));
        hint.setVisible(hint.getHeight() >= 24);
        r.removeFromLeft(6);
        // Phase 120 (S5.50 A a): six columns side by side; in each Pitch, Level and ENV.
        // Phase 121 (B a): compact — the label on the line of its control, smaller paddings.
        const int gap = narrow ? 4 : 6, line = compact() ? 28 : 40, labelH = 16, pad = narrow ? 2 : 4, band = bandH(),
                  labelW = narrow ? 52 : 66;
        const int w = (r.getWidth() - 5 * gap) / 6;
        const auto rows = [&](juce::Rectangle<int> area, std::initializer_list<std::size_t> list, Operator& o)
        {
            for (const auto s : list)
            {
                auto cell = area.removeFromTop(line);
                o.labels[s].setBounds(compact() ? cell.removeFromLeft(labelW) : cell.removeFromTop(labelH));
                juce::Component& c = isChoice(s) ? static_cast<juce::Component&>(o.choices[s == ratioAt ? 0 : 1].box)
                                                 : o.sliders[s].slider;
                if (!isChoice(s))
                {  // Phase 121: a narrower value box, a longer track
                    o.sliders[s].slider.setTextBoxStyle(juce::Slider::TextBoxRight, false, narrow ? 46 : 56, 20);
                }
                c.setBounds(cell.reduced(1, 1));
            }
        };
        for (int n = 0; n < lmw::dsp::fm6Ops; ++n)
        {
            auto& o = operators[static_cast<std::size_t>(n)];
            o.frame = {r.getX() + n * (w + gap), r.getY(), w, r.getHeight()};
            auto inner = lmw::app::boxInner(o.frame);
            inner.removeFromTop(2);
            o.pitchBox = inner.removeFromTop(band + 4 * line + 4);
            inner.removeFromTop(4);
            o.levelBox = inner.removeFromTop(band + 3 * line + 4);
            inner.removeFromTop(4);
            o.envBox = inner;
            rows(o.pitchBox.withTrimmedTop(band + 2).reduced(pad, 0), {ratioAt, 1, fixedAt, 3}, o);
            rows(o.levelBox.withTrimmedTop(band + 2).reduced(pad, 0), {levelAt, velocityAt, keyScaleAt}, o);
            auto e = o.envBox.withTrimmedTop(band + 2).reduced(pad, 0).withTrimmedBottom(4);
            if (compact())
            {  // Phase 121 (B a): in the title band, right of "ENV"
                o.envPresets.setBounds(o.envBox.withHeight(band).withTrimmedLeft(40).reduced(2, 1));
            }
            else
            {
                o.envPresets.setBounds(e.removeFromTop(26).reduced(0, 1));
            }
            o.envelope = e.removeFromTop(juce::jlimit(36, 90, e.getHeight() / (shortRows ? 4 : 3))).reduced(0, 3);
            const int fw = e.getWidth() / 5, valueH = narrow ? 16 : 20;
            for (auto s = delayAt; s <= releaseAt; ++s)
            {
                auto column = s == releaseAt ? e : e.removeFromLeft(fw);
                o.labels[s].setBounds(column.removeFromTop(labelH));
                auto& slider = o.sliders[s].slider;
                slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, column.getWidth() - 2, valueH);
                slider.setBounds(column);
                for (auto* c : slider.getChildren())
                {  // Phase 121 (B a): narrow: the values in a smaller font ("500 ms" in 30 px)
                    if (auto* value = dynamic_cast<juce::Label*>(c))
                    {
                        value->setFont(juce::FontOptions(narrow ? fontPx - 2.0f : fontPx));
                        value->setMinimumHorizontalScale(narrow ? 0.6f : 0.8f);
                        value->setBorderSize({1, 0, 1, 0});
                    }
                }
            }
        }
        page.repaint();
    }

    void paintPage(juce::Graphics& g)
    {
        using lmw::app::kFg;
        g.fillAll(lmw::app::toJuce(lmw::ui::theme::current().rack));
        auto all = boxes;
        const auto now = plan();
        for (int n = 0; n < lmw::dsp::fm6Ops; ++n)
        {
            all.push_back({operators[static_cast<std::size_t>(n)].frame,
                           "Operator " + juce::String(n + 1) + ": " + juce::String(lmw::ui::fm6::role(now, n))});
        }
        g.setColour(lmw::app::kBg);
        for (const auto& b : all)
        {
            g.fillRect(b.area.withTrimmedTop(lmw::app::boxTitleH / 2));
        }
        lmw::app::drawBoxes(g, all, fontPx);
        for (auto& o : operators)
        {
            paintUnitBox(g, o.pitchBox, "Pitch", lmw::ui::theme::Unit::Vco);
            paintUnitBox(g, o.levelBox, "Level", lmw::ui::theme::Unit::Vca);
            paintUnitBox(g, o.envBox, "ENV", lmw::ui::theme::Unit::Env);
        }
        paintUnitBox(g, curvesBox, "Curves (all six ENV)", lmw::ui::theme::Unit::Env);  // Phase 124 (A a)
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
        if (curvesDrawing.getWidth() > 20 && curvesDrawing.getHeight() > 20)
        {  // an example DADSR (A 0.3 s, D 0.4 s, S 50 %, R 0.6 s, held 0.8 s) with the three shapes
            paintShape(g, curvesDrawing.toFloat(), 0.0f, 0.3f, 0.4f, 0.5f, 0.6f, 1.0f, 160);
        }
    }

    // Phase 120 (S5.50 B a, C a): a small module inside an operator as the rack's panels: a title band in the unit's
    // colour (text black or white, whichever keeps the contrast), with Panel gradient the fade below it, a frame.
    void paintUnitBox(juce::Graphics& g, juce::Rectangle<int> area, const juce::String& title, lmw::ui::theme::Unit u)
    {
        using lmw::app::kFg;
        const auto& pal = lmw::ui::theme::current();
        const auto fill = pal.unitColour(u);
        g.setColour(lmw::app::kBg);
        g.fillRect(area);
        if (gradient && gradient())
        {
            if (const auto top = pal.gradientTop(u))
            {
                const auto body = area.withTrimmedTop(bandH());
                g.setGradientFill(juce::ColourGradient(lmw::app::toJuce(*top), 0.0f, static_cast<float>(body.getY()),
                                                       lmw::app::kBg, 0.0f, static_cast<float>(body.getBottom()),
                                                       false));
                g.fillRect(body);
            }
        }
        const auto band = area.withHeight(bandH());
        g.setColour(lmw::app::toJuce(fill));
        g.fillRect(band);
        g.setColour(lmw::app::toJuce(pal.textOn(fill)));
        g.setFont(juce::FontOptions(fontPx, juce::Font::bold));
        if (compact() && u == lmw::ui::theme::Unit::Env)
        {  // Phase 121: its Presets on the right of the band
            g.drawText(title, band.withTrimmedLeft(6), juce::Justification::centredLeft, false);
        }
        else
        {
            g.drawText(title, band, juce::Justification::centred, false);
        }
        g.setColour(kFg);
        g.drawRect(area, 1);
        g.drawHorizontalLine(band.getBottom(), static_cast<float>(area.getX()), static_cast<float>(area.getRight()));
    }

    // The operator's level over time with the real envelope code: the key held 1 s (the dashed line), then let go.
    void paintEnvelope(juce::Graphics& g, std::size_t n)
    {
        namespace P = lmw::param;
        paintShape(g, operators[n].envelope.toFloat(), value(P::fm6Delay[n]), value(P::fm6Attack[n]),
                   value(P::fm6Decay[n]), value(P::fm6Sustain[n]), value(P::fm6Release[n]), value(P::fm6OpLevel[n]),
                   200);
    }

    // Phase 124: one envelope with the shared curves in `area`, the key held `held` / 200 s (the dashed line).
    void paintShape(juce::Graphics& g, juce::Rectangle<float> area, float delay, float attack, float decay,
                    float sustain, float release, float level, int held)
    {
        namespace P = lmw::param;
        g.setColour(lmw::app::kFg);
        g.drawRect(area, 1.0f);
        constexpr double rate = 200.0;
        const int longest = held + 2000;
        lmw::dsp::Adsr e;
        e.setSampleRate(rate);
        e.setShape(delay, 0.0f, value(P::fm6Curve[0]), value(P::fm6Curve[1]), value(P::fm6Curve[2]));
        e.setParameters(attack, decay, sustain, release);
        e.noteOn();
        std::vector<float> c;
        for (int i = 0; i < longest && (i < held || e.isActive()); ++i)
        {
            if (i == held)
            {
                e.noteOff();
            }
            c.push_back(level * e.next());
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
        std::vector<float> now{value(P::fm6Algorithm), value(P::fm6Curve[0]),     value(P::fm6Curve[1]),
                               value(P::fm6Curve[2]),  value(P::fm6FeedbackFrom), value(P::fm6FeedbackTo)};
        for (const auto* id : P::fm6Route)
        {
            now.push_back(value(id));
        }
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
            showWireButton();
            page.repaint();
        }
    }

    // One operator's twelve values (0..1), copied in Custom also its route (S5.52), shared by all FM 6 tabs of this
    // program (main sound and LAYER).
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
        if (custom())
        {  // S5.52: and where it goes
            clipboard().push_back(static_cast<float>(lmw::dsp::fm6Route(plan(), selected)));
        }
        paste.setEnabled(true);
    }

    void pasteOperator()
    {
        const auto values = clipboard();
        if (values.size() < settings)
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
        if (custom() && values.size() > settings)
        {  // S5.52: its connections, those to operators below the selected one
            auto now = plan();
            const int route = static_cast<int>(values[settings]) & (lmw::dsp::fm6Routes(selected) - 1);
            now.feeds[static_cast<std::size_t>(selected)] = static_cast<std::uint8_t>(route >> 1);
            now.heard = static_cast<std::uint8_t>((now.heard & ~(1u << selected)) |
                                                  (static_cast<unsigned>(route & 1) << selected));
            setPlan(now, "FM 6 paste to operator " + juce::String(selected + 1));
        }
    }

public:
    // Phase 120: 9P /view "fm6_env <n> <name>": the ENV preset `name` (built-in or own, case ignored; "Default") onto
    // operator n (0-based here). False when there is no such preset.
    bool applyEnvPresetNamed(int op, const juce::String& name)
    {
        namespace mp = lmw::presets;
        if (name.equalsIgnoreCase("Default"))
        {
            applyEnvPreset(op, mp::Preset{"Default", {}});
            return true;
        }
        for (const auto& p : mp::builtIn(mp::Kind::Env))
        {
            if (name.equalsIgnoreCase(juce::String::fromUTF8(p.name.c_str())))
            {
                applyEnvPreset(op, p);
                return true;
            }
        }
        for (const auto& f : lmw::tabpresets::ownFiles(lmw::tabpresets::folder("ENV")))
        {
            if (name.equalsIgnoreCase(f.getFileNameWithoutExtension()))
            {
                if (auto p = mp::parse(mp::Kind::Env, f.loadFileAsString().toStdString()))
                {
                    applyEnvPreset(op, *p);
                    return true;
                }
            }
        }
        return false;
    }

private:
    // Phase 120 (S5.50 D a): ENV module presets for one operator: Default (the operator's defaults), the built-in ones
    // A–Z, the user's own ENV presets (Documents/LMW-Synth Presets/ENV, shared with the ENV panels).
    void showEnvPresets(int op)
    {
        namespace mp = lmw::presets;
        const auto& list = mp::builtIn(mp::Kind::Env);
        juce::PopupMenu m;
        m.addSectionHeader("Operator " + juce::String(op + 1) + " ENV");
        m.addItem(1, "Default");
        for (const auto i : lmw::presetorder::sorted(list))
        {
            m.addItem(static_cast<int>(i) + 2, juce::String::fromUTF8(list[i].name.c_str()));
        }
        const auto dir = lmw::tabpresets::folder("ENV");
        const auto own = lmw::tabpresets::ownFiles(dir);
        if (!own.isEmpty())
        {
            m.addSectionHeader("Your presets");
            for (int i = 0; i < own.size(); ++i)
            {
                m.addItem(lmw::tabpresets::ownBase + i, own[i].getFileNameWithoutExtension());
            }
        }
        const juce::Component::SafePointer<juce::Component> back(juce::Component::getCurrentlyFocusedComponent());
        m.showMenuAsync(
            juce::PopupMenu::Options().withTargetComponent(&operators[static_cast<std::size_t>(op)].envPresets),
            [safe = juce::Component::SafePointer<Fm6View>(this), back, own, op](int r)
            {
                if (safe == nullptr)
                {
                    return;
                }
                const auto& builtIn = mp::builtIn(mp::Kind::Env);
                if (r == 1)
                {
                    safe->applyEnvPreset(op, mp::Preset{"Default", {}});
                }
                else if (r >= 2 && r < 2 + static_cast<int>(builtIn.size()))
                {
                    safe->applyEnvPreset(op, builtIn[static_cast<std::size_t>(r - 2)]);
                }
                else if (r >= lmw::tabpresets::ownBase && r < lmw::tabpresets::ownBase + own.size())
                {
                    const auto file = own[r - lmw::tabpresets::ownBase];
                    std::string error;
                    if (auto p = mp::parse(mp::Kind::Env, file.loadFileAsString().toStdString(), &error))
                    {
                        if (p->name.empty())
                        {
                            p->name = file.getFileNameWithoutExtension().toStdString();
                        }
                        safe->applyEnvPreset(op, *p);
                    }
                    else
                    {
                        lmw::tabpresets::showError(safe.getComponent(), "Preset not loaded",
                                                   juce::String::fromUTF8(error.c_str()));
                    }
                }
                if (safe->refocus)
                {
                    safe->refocus(back);
                }
            });
    }

    void showPresets()
    {
        namespace tp = lmw::tabpresets;
        juce::PopupMenu m;
        const auto& list = lmw::fm6presets::presets();       // Phase 111
        for (const auto i : lmw::presetorder::sorted(list))  // S7.22: A–Z, Init first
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
    bool narrow = false, shortRows = false;  // Phase 121: View size Compact (H / V)
    std::vector<float> shown;
    std::vector<lmw::app::Box> boxes;
    std::vector<juce::Label*> allLabels;
    Page page;  // before its controls: they leave it when they are deleted
    PlanDrawing drawing;
    Choice on, algorithm;
    Fader level, feedback;
    std::array<Fader, 3> curves;
    std::array<Operator, lmw::dsp::fm6Ops> operators;
    juce::Label onL, levelL, feedbackL, hint;
    juce::Rectangle<int> curvesBox, curvesDrawing;  // Phase 124 (A a): the Curves module in the Algorithm column
    std::array<juce::Label, 3> curveL;
    juce::TextButton previous{juce::String::fromUTF8("\xe2\x97\x80")},
        following{juce::String::fromUTF8("\xe2\x96\xb6")};
    juce::TextButton copy, paste, wire, presets{juce::String::fromUTF8("Presets \xe2\x96\xbe")};
    juce::Viewport view;  // last: lets go of the page first
};
