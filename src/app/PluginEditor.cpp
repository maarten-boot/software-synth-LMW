// SPDX-License-Identifier: AGPL-3.0-or-later
#include "ChangesText.h"  // generated from architecture/Changes.md
#include "TermsView.h"
#include "SocketRing.h"
#include "PluginEditor.h"
#include "ThemeInk.h"
#include "ProcessMemory.h"
#include "AssistantView.h"
#include "AssistantSettings.h"
#include "KeyStore.h"
#include "ui/Recovery.h"
#if JUCE_LINUX || JUCE_MAC || JUCE_BSD
#include <sys/stat.h>
#endif
#include "ThemeDialog.h"
#include "app/InstrumentPresets.h"
#include "app/Tutorial.h"
#include "ui/Theme.h"
#include "ui/CableEdit.h"
#include "LMWVersion.h"
#include "NinePService.h"
#include "RoutingView.h"
#include "EditorShared.h"

LMWLookAndFeel::LMWLookAndFeel()
{
    applyTheme();
}

void LMWLookAndFeel::applyTheme()
{
    using C = juce::LookAndFeel_V4::ColourScheme;
    setColourScheme(C{kBg, kBg, kBg, kFg, kFg, kFg, kBg, kFg, kFg});
    // windowBackground, widgetBackground, menuBackground, outline, defaultText,
    // defaultFill, highlightedText, highlightedFill, menuText
    setColour(juce::Slider::thumbColourId, kFg);
    setColour(juce::Slider::trackColourId, kFg);
    setColour(juce::Slider::backgroundColourId, kFg);
    setColour(juce::Slider::textBoxTextColourId, kFg);
    setColour(juce::Slider::textBoxBackgroundColourId, kBg);
    setColour(juce::Slider::textBoxOutlineColourId, kFg);
    setColour(juce::Label::textColourId, kFg);
    setColour(juce::ComboBox::textColourId, kFg);
    setColour(juce::ComboBox::backgroundColourId, kBg);
    setColour(juce::ComboBox::outlineColourId, kFg);
    setColour(juce::ComboBox::arrowColourId, kFg);
    setColour(juce::PopupMenu::backgroundColourId, kBg);
    setColour(juce::PopupMenu::textColourId, kFg);
    setColour(juce::PopupMenu::highlightedBackgroundColourId, kFg);
    setColour(juce::PopupMenu::highlightedTextColourId, kBg);
    const auto& pal = lmw::ui::theme::current();  // S6.29: a piano in every theme
    setColour(juce::MidiKeyboardComponent::whiteNoteColourId, toJuce(pal.whiteKey));
    setColour(juce::MidiKeyboardComponent::blackNoteColourId, toJuce(pal.blackKey));
    setColour(juce::MidiKeyboardComponent::keySeparatorLineColourId, toJuce(pal.keyText));
    // Pressed and hovered keys are drawn by LMWSynthEditor::Keyboard with the contrast palette.
    setColour(juce::TextEditor::backgroundColourId, kBg);  // typed values, Custom ratio
    setColour(juce::TextEditor::textColourId, kFg);
    setColour(juce::TextEditor::outlineColourId, kFg);
    setColour(juce::TextEditor::focusedOutlineColourId, kFg);
    setColour(juce::TextEditor::highlightColourId, kFg);
    setColour(juce::TextEditor::highlightedTextColourId, kBg);
    setColour(juce::CaretComponent::caretColourId, kFg);
    setColour(juce::AlertWindow::backgroundColourId, kBg);
    setColour(juce::AlertWindow::textColourId, kFg);
    setColour(juce::AlertWindow::outlineColourId, kFg);
    setColour(juce::MidiKeyboardComponent::textLabelColourId, toJuce(pal.keyText));
    setColour(juce::MidiKeyboardComponent::shadowColourId, juce::Colours::transparentBlack);
    setColour(juce::MidiKeyboardComponent::upDownButtonBackgroundColourId, kBg);
    setColour(juce::MidiKeyboardComponent::upDownButtonArrowColourId, kFg);
    setColour(juce::TooltipWindow::backgroundColourId, kBg);  // hover texts: black on white
    setColour(juce::TooltipWindow::textColourId, kFg);
    setColour(juce::TooltipWindow::outlineColourId, kFg);
    setColour(juce::TextButton::buttonColourId, kBg);  // off: black on white
    setColour(juce::TextButton::textColourOffId, kFg);
    setColour(juce::TextButton::buttonOnColourId, kFg);  // on: white on black
    setColour(juce::TextButton::textColourOnId, kBg);
}

void LMWLookAndFeel::drawLinearSlider(juce::Graphics& g, int x, int y, int width, int height, float sliderPos,
                                      float minSliderPos, float maxSliderPos, juce::Slider::SliderStyle style,
                                      juce::Slider& s)
{
    if (style == juce::Slider::LinearHorizontal)
    {  // Spec S6.18: the cable faders in a socket menu
        const float cy = static_cast<float>(y) + static_cast<float>(height) * 0.5f;
        const float left = static_cast<float>(x), right = static_cast<float>(x + width);
        g.setColour(kFg);
        g.fillRect(juce::Rectangle<float>(left, cy - 1.0f, right - left, 2.0f));
        const float zero = s.getMinimum() < 0.0 ? static_cast<float>(s.getPositionOfValue(0.0)) : left;
        g.fillRect(juce::Rectangle<float>(std::min(zero, sliderPos), cy - 3.0f, std::fabs(sliderPos - zero), 6.0f));
        if (s.getMinimum() < 0.0)
        {
            g.fillRect(juce::Rectangle<float>(zero - 1.0f, cy - 7.0f, 2.0f, 14.0f));  // the 0 mark
        }
        const auto thumb =
            juce::Rectangle<float>(12.0f, std::min(22.0f, static_cast<float>(height))).withCentre({sliderPos, cy});
        g.fillRect(thumb);
        g.setColour(kBg);
        g.fillRect(juce::Rectangle<float>(sliderPos - 1.0f, thumb.getY() + 4.0f, 2.0f, thumb.getHeight() - 8.0f));
        if (s.hasKeyboardFocus(false))
        {
            g.setColour(kFg);
            g.drawRect(juce::Rectangle<float>(left, static_cast<float>(y), right - left, static_cast<float>(height))
                           .expanded(2.0f),
                       1.0f);
        }
        return;
    }
    if (style != juce::Slider::LinearVertical)
    {
        LookAndFeel_V4::drawLinearSlider(g, x, y, width, height, sliderPos, minSliderPos, maxSliderPos, style, s);
        return;
    }
    // Empty track = thin line, filled part (value) = thick bar, thumb = black cap with a white centre line.
    // Distinguished by shape, not by colour, so every pair stays black/white (21:1).
    const float cx = static_cast<float>(x) + static_cast<float>(width) * 0.5f;
    const float top = static_cast<float>(y);
    const float bottom = static_cast<float>(y + height);
    g.setColour(kFg);
    g.fillRect(juce::Rectangle<float>(cx - 1.0f, top, 2.0f, bottom - top));
    if (s.getMinimum() < 0.0 && s.getMaximum() > 0.0)
    {  // Spec S5.21, S6.17: a range through 0 fills from 0
        const float zero = static_cast<float>(s.getPositionOfValue(0.0));
        g.fillRect(juce::Rectangle<float>(cx - 3.0f, std::min(zero, sliderPos), 6.0f, std::fabs(zero - sliderPos)));
        g.fillRect(juce::Rectangle<float>(cx - 7.0f, zero - 1.0f, 14.0f, 2.0f));  // the 0 mark
    }
    else
    {
        g.fillRect(juce::Rectangle<float>(cx - 3.0f, sliderPos, 6.0f, bottom - sliderPos));
    }
    // Spec S6.17: scale ticks left of the track (majors longer), value texts at the majors right of it (normal
    // view); their spacing shows the curve. Black on white, under the thumb.
    if (const auto* scaled = dynamic_cast<const ScaleSlider*>(&s); scaled != nullptr && scaled->showTicks)
    {                                          // S6.20
        g.setFont(lmw::app::smallFont(9.0f));  // S6.29: bold in a dark theme
        const float textX = cx + 17.0f, textW = static_cast<float>(x + width) - textX + 2.0f;
        const bool roomForTexts =
            static_cast<float>(height) >= 60.0f;  // S5.28: a short fader (LFO Shape) keeps only the marks
        for (const auto& t : scaled->ticks)
        {
            const float ty = static_cast<float>(s.getPositionOfValue(t.value));
            const float len = t.major ? 6.0f : 3.0f;
            g.fillRect(juce::Rectangle<float>(cx - 17.0f - len, ty - 0.5f, len, 1.0f));
            if (t.major && scaled->tickLabels && roomForTexts && textW > 8.0f)
            {
                g.drawText(juce::String(t.text), juce::Rectangle<float>(textX, ty - 5.0f, textW, 10.0f),
                           juce::Justification::centredLeft, false);
            }
        }
    }

    const auto thumb = juce::Rectangle<float>(30.0f, 14.0f).withCentre({cx, sliderPos});
    g.fillRect(thumb);
    g.setColour(kBg);
    g.fillRect(juce::Rectangle<float>(thumb.getX() + 4.0f, sliderPos - 1.0f, thumb.getWidth() - 8.0f, 2.0f));
    if (s.hasKeyboardFocus(false))
    {  // visible focus ring, black on white
        g.setColour(kFg);
        g.drawRect(
            juce::Rectangle<float>(static_cast<float>(x), top, static_cast<float>(width), bottom - top).expanded(2.0f),
            1.0f);
    }
}

void LMWLookAndFeel::drawComboBox(juce::Graphics& g, int width, int height, bool, int, int, int, int,
                                  juce::ComboBox& box)
{
    const auto r = juce::Rectangle<int>(width, height).toFloat().reduced(0.5f);
    g.setColour(box.findColour(juce::ComboBox::backgroundColourId));
    g.fillRoundedRectangle(r, 3.0f);
    g.setColour(box.findColour(juce::ComboBox::outlineColourId));
    g.drawRoundedRectangle(r, 3.0f, box.hasKeyboardFocus(true) ? 2.0f : 1.0f);
    const float cx = static_cast<float>(width) - 9.0f, cy = static_cast<float>(height) * 0.5f;
    juce::Path arrow;  // small down-arrow in the 16 px arrow area
    arrow.startNewSubPath(cx - 4.0f, cy - 2.0f);
    arrow.lineTo(cx, cy + 2.0f);
    arrow.lineTo(cx + 4.0f, cy - 2.0f);
    g.setColour(box.findColour(juce::ComboBox::arrowColourId));
    g.strokePath(arrow, juce::PathStrokeType(1.5f));
}

juce::PopupMenu::Options LMWLookAndFeel::getOptionsForComboBoxPopupMenu(juce::ComboBox& box, juce::Label& label)
{
    auto o = juce::PopupMenu::Options()
                 .withTargetComponent(&box)
                 .withInitiallySelectedItem(box.getSelectedId())
                 .withMinimumWidth(box.getWidth())
                 .withMaximumNumColumns(1)
                 .withStandardItemHeight(label.getHeight());
    const auto screen = box.getScreenBounds();
    const auto* display = juce::Desktop::getInstance().getDisplays().getDisplayForRect(screen);
    if (display == nullptr)
    {
        return o.withItemThatMustBeVisible(box.getSelectedId());
    }
    const int below = display->userArea.getBottom() - screen.getBottom(),
              above = screen.getY() - display->userArea.getY();
    const int need = box.getNumItems() * (label.getHeight() + 2) + 16;  // rows, the frame and a margin
    using Dir = juce::PopupMenu::Options::PopupDirection;
    if (need <= below)
    {
        return o.withPreferredPopupDirection(Dir::downwards);
    }
    if (need <= above)
    {
        return o.withPreferredPopupDirection(Dir::upwards);
    }
    return o.withItemThatMustBeVisible(box.getSelectedId());  // too long for the screen: it scrolls anyway
}

void LMWLookAndFeel::positionComboBoxText(juce::ComboBox& box, juce::Label& label)
{
    label.setBounds(2, 1, box.getWidth() - 18, box.getHeight() - 2);
    label.setBorderSize(juce::BorderSize<int>(0, 3, 0, 0));
    label.setFont(getComboBoxFont(box));
}

LMWSynthEditor::LMWSynthEditor(LMWSynthProcessor& p)
    : AudioProcessorEditor(&p), processor(p),
      settings(lmw::ui::parseConfig(configFile().loadFileAsString().toStdString())),
      palette(lmw::ui::theme::palette(settings.minRatio(), settings.colours())), keyboard(p.keyboardState(), palette)
{
    shownOsDark = juce::Desktop::getInstance().isDarkModeActive();  // Spec S6.29: before anything is drawn
    palette = lmw::ui::theme::palette(settings.minRatio(), settings.colours(shownOsDark));
    lmw::ui::theme::current() = palette;
    lookAndFeel.applyTheme();
    defaultLook.get().applyTheme();
    setLookAndFeel(&lookAndFeel);
    // Spec S6.21: the rack surface in a scrolling view; every rack component below is its child.
    rackArea = std::make_unique<RackArea>(*this);
    rackView.setViewedComponent(rackArea.get(), false);
    rackView.setScrollBarsShown(true, true);
    rackView.setScrollBarThickness(10);
    for (auto* bar : {&rackView.getVerticalScrollBar(), &rackView.getHorizontalScrollBar()})
    {
        bar->setColour(juce::ScrollBar::thumbColourId, kFg);  // black on white (S6.2)
        bar->setColour(juce::ScrollBar::trackColourId, kBg);
    }
    addAndMakeVisible(rackView);
    juce::Desktop::getInstance().addFocusChangeListener(this);
    {  // Spec S6.24: the playing controls left of the keyboard
        namespace P = lmw::param;
        bendWheel.setRange(-1.0, 1.0);
        modWheelCtl.setRange(0.0, 1.0);
        bendWheel.setTooltip(
            "Pitch bend: drag up or down; it springs back to the centre (MIDI pitch bend moves it too).\n"
            "Range: the box on the right (semitones)");
        modWheelCtl.setTooltip(
            "Mod wheel: vibrato (VCO FM + wheel x 1 semitone) and the keys.mod output (KEYS panel);\n"
            "MIDI CC 1 moves it too");
        bendWheel.onValueChange = [this]
        {
            processor.requestWheels(static_cast<float>(bendWheel.getValue()), std::nullopt);
        };
        modWheelCtl.onValueChange = [this]
        {
            processor.requestWheels(std::nullopt, static_cast<float>(modWheelCtl.getValue()));
        };
        glideSlider.setTooltip("Glide (portamento): how long a new note takes to slide in from the last one; 0 = none");
        glideAttachment = std::make_unique<SliderAttachment>(processor.state(), P::glide, glideSlider);
        lmw::app::tagParam(glideSlider, P::glide);  // Spec S7.18
        glideModeBox.addItemList({"Always", "Legato"}, 1);
        glideModeBox.setTooltip("Glide on every new note (Always), or only while another key is held (Legato)");
        glideModeAttachment = std::make_unique<ComboAttachment>(processor.state(), P::glideMode, glideModeBox);
        lmw::app::tagParam(glideModeBox, P::glideMode);
        bendRangeBox.addItemList({juce::String::fromUTF8("\xc2\xb1"
                                                         "1 st"),
                                  juce::String::fromUTF8("\xc2\xb1"
                                                         "2 st"),
                                  juce::String::fromUTF8("\xc2\xb1"
                                                         "7 st"),
                                  juce::String::fromUTF8("\xc2\xb1"
                                                         "12 st")},
                                 1);
        bendRangeBox.setTooltip("Pitch bend range: how far the bend wheel (and MIDI pitch bend) bends at its ends");
        bendRangeAttachment = std::make_unique<ComboAttachment>(processor.state(), P::bendRange, bendRangeBox);
        lmw::app::tagParam(bendRangeBox, P::bendRange);
        for (auto* l : {&bendLabel, &modLabel, &glideLabel, &bendRangeLabel})
        {
            l->setJustificationType(juce::Justification::centred);
            l->setColour(juce::Label::textColourId, kFg);
            addAndMakeVisible(*l);
        }
        for (juce::Component* c :
             {static_cast<juce::Component*>(&bendWheel), static_cast<juce::Component*>(&modWheelCtl),
              static_cast<juce::Component*>(&glideSlider), static_cast<juce::Component*>(&glideModeBox),
              static_cast<juce::Component*>(&bendRangeBox)})
        {
            addAndMakeVisible(*c);
        }
    }
    namespace P = lmw::param;
    using lmw::dsp::In;
    const juce::String arrow = juce::String::fromUTF8("\xe2\x86\x92");

    // Hover texts (Spec S6.1): where each input comes from and what the fader does to it.
    auto fmTip = [this](int n)
    {
        return [this, n]
        {
            const float wheel = processor.modWheel();
            const float fm =
                processor.state().getRawParameterValue(lmw::param::vcoFm[static_cast<std::size_t>(n)])->load();
            const juce::String fixed =
                "Vibrato depth in semitones: how far the FM input (normally LFO 1) moves the pitch.\n"
                "Vibrato depth = FM + mod wheel x 1 st";
            if (docTips)
            {
                return fixed;  // Spec S7.18
            }
            return describeInput(lmw::dsp::vcoFmIn(n)) + "\n" + fixed + "\nNow: FM " + juce::String(fm, 1) +
                   " st + wheel " + pct(wheel) + " = " + juce::String(fm + wheel * lmw::dsp::modWheelFmSemitones, 1) +
                   " st";
        };
    };
    auto inputTip = [this](In in, const juce::String& what)
    {
        return [this, in, what]
        {
            return describeInput(in) + "\n" + what;
        };
    };

    // Spec S6.1, S5.10: module panels in three rows (signal flow left to right, top to bottom):
    // VCO 1 | VCO 2 | VCO 3 | NOISE | LFO 1;  MIXER | VCF 1 | VCF 2 | FORMANT;  KEYS | ENV 1 | ENV 2 | LFO 2 | VCA |
    // OUT. Titles of the envelopes name their normalled destination (S5.2).
    std::array<std::size_t, 3> vcoPanel{};
    for (int n = 0; n < 3; ++n)
    {
        const auto i = static_cast<std::size_t>(n);
        vcoPanel[i] = groups.size();
        groups.push_back(
            {"VCO " + juce::String(n + 1),
             0,
             {addFader(P::vcoFm[i], "FM", fmTip(n)),  // above the FM input socket
              addFader(P::vcoPm[i], "PM",
                       inputTip(lmw::dsp::vcoPmIn(n),  // Spec S5.20, above the PM socket
                                "Phase modulation (FM as on DX synths): index in radians for 1.0 at the PM input.\n"
                                "Patch another VCO here (it becomes the modulator), or this VCO's own Out (feedback).\n"
                                "0 = off; a sine carrier and modulator sound clearest")),
              addFader(P::vcoTune[i], "Tune",
                       inputTip(lmw::dsp::vcoPitchIn(n), "Detune, -7 to +7 semitones; Oct shifts by whole octaves")),
              addFader(
                  P::vcoShape[i], "Shape",
                  inputTip(
                      lmw::dsp::vcoShapeIn(n),  // Spec S5.28, above its socket
                      "Shape of the wave: Square narrows to a pulse (PWM), Triangle leans to a saw, Saw doubles\n"
                      "(an octave up at 100 %), Sine bends brighter, Pulse narrows further. 0 = the plain wave.\n"
                      "Sines: each sine bends brighter (as Sine) and the high sines get louder against the low ones.\n"
                      "Shape input: added to the fader (an LFO here gives pulse-width modulation)")),
              stacked(
                  addChoice(
                      P::vcoWave[i], "Wave", {"Sine", "Saw", "Square", "Triangle", "Pulse", "Sines", "Op FM"},
                      "Waveform. Pulse: narrow (12.5 %), bright and nasal, good under FORMANT. Sines: the 9 sines of the SINES panel (organ, bells). "
                      "Op FM: a sine bent by its own modulator, set on the OPERATOR panel (bells, e-piano, brass, bass); Shape then bends the modulator"),
                  addChoice(P::vcoOctave[i], "Oct", {"-2", "-1", "0", "+1", "+2"},
                            "Octave: the whole wave 1 or 2 octaves down (-) or up (+); Tune adds semitones"))},
             {}});
    }
    // Spec S5.15: NOISE — colour, and the sample & hold random source (Rate, Smooth); both shared.
    const std::size_t noisePanel = groups.size();
    groups.push_back({"NOISE",
                      0,
                      {addChoice(P::noiseColour, "Colour", {"White", "Pink", "Brown"},
                                 "Noise colour: white (flat), pink (-3 dB/octave), brown (-6 dB/octave)"),
                       addFader(P::noiseRate, "Rate",
                                []
                                {
                                    return juce::String(
                                        "Sample & hold: new random value (noise.rand) this many times per second");
                                }),
                       addFader(P::noiseSmooth, "Smooth",
                                []
                                {
                                    return juce::String("0 = random steps; higher = glides from value to value");
                                })},
                      {}});
    // Spec S5.12: LFO 1 = vibrato (normalled to the VCO FM inputs), LFO 2 = tremolo (normalled to vca.mod).
    const juce::String lfoShapeTip =
        "Shape of the wave: Triangle leans to a ramp, Square gets shorter (pulses), Saw doubles,\n"
        "Sine bends. 0 = the plain wave. Shape input: added to the fader (per-voice sources: newest note)";  // Spec
                                                                                                             // S5.28
    // Spec S5.30: Polarity under the Delay fader, above the Out socket it changes (as OUT's Spread mode; under the
    // Wave box it left Shape no room). The box text says it: +-, +, -; the parameter's names are words.
    const juce::StringArray polarities{juce::String::fromUTF8("\xc2\xb1"), "+", juce::String::fromUTF8("\xe2\x88\x92")};
    const auto polarityTip = [](int n)
    {
        return "Polarity of lfo" + juce::String(n) + ".out, wherever it goes (also its normal connection):\n" +
               juce::String::fromUTF8("\xc2\xb1") + " = -1 to +1 (as before), + = 0 to +1 (only up), " +
               juce::String::fromUTF8("\xe2\x88\x92") +
               " = -1 to 0 (only down).\n"
               "+ helps where an input adds to a fader at its end, e.g. VCA CV with Initial 0, Shape from 0.";
    };
    const std::size_t lfoPanel = groups.size();
    groups.push_back(
        {"LFO 1",
         2,
         {boxOver(
              addChoice(
                  P::lfoWave, "Wave", {"Sine", "Triangle", "Saw", "Square"},
                  "The wave: Sine and Triangle swing smoothly, Saw ramps up and drops, Square jumps between two values"),  // S5.28: row 3
              addFader(P::lfoShape, "Shape", inputTip(In::Lfo1Shape, lfoShapeTip))),
          addFader(P::lfoRate, "Rate",
                   inputTip(In::Lfo1Rate,
                            "Shared LFO 1 (vibrato): lfo1.out feeds vco1.fm, vco2.fm and vco3.fm\n"
                            "(normalled); the FM faders set the depth.\n"
                            "Rate input: +1.0 doubles the rate, -1.0 halves it (per-voice sources: newest note)")),
          withBox(addFader(P::lfoDelay, "Delay",
                           []
                           {
                               return juce::String(
                                   "Delayed vibrato: after each note starts, LFO 1 has no effect for the first\n"
                                   "half of this time, then fades in to full at this time (0 = at once).");
                           }),
                  addChoice(P::lfoPolarity, "Polarity", polarities, polarityTip(1)))},
         {}});  // S5.30
    const std::size_t mixPanel = groups.size();
    groups.push_back(
        {"MIXER",
         0,  // user 2026-11-26: at the end of row 1 by default (after NOISE), FORMANT to row 2
         {addFader(P::mixVco[0], "VCO 1", inputTip(In::MixIn1, "Level of VCO 1 (mixer input 1) into the filter")),
          addFader(P::mixVco[1], "VCO 2", inputTip(In::MixIn2, "Level of VCO 2 (mixer input 2) into the filter")),
          addFader(P::mixVco[2], "VCO 3", inputTip(In::MixIn3, "Level of VCO 3 (mixer input 3) into the filter")),
          addFader(P::mixNoise, "Noise", inputTip(In::MixIn4, "Level of NOISE (mixer input 4) into the filter"))},
         {}});
    std::array<std::size_t, 2> vcfPanel{};  // Spec S5.9, S5.11: VCF 1 -> VCF 2 in series (S5.17: or parallel)
    const auto routing = addChoice(P::vcfRouting, "Routing", {"Serial", "Parallel"},  // Spec S5.17, on VCF 2
                                   "VCF routing. Serial: mixer -> VCF 1 -> VCF 2.\n"
                                   "Parallel: the mixer feeds both VCFs; FORMANT gets their average (50 % each).");
    routingChoice = routing.choice;
    for (int n = 0; n < 2; ++n)
    {
        const auto i = static_cast<std::size_t>(n);
        const In in = n == 0 ? In::Vcf1In : In::Vcf2In, cut = n == 0 ? In::Vcf1Cutoff : In::Vcf2Cutoff,
                 res = n == 0 ? In::Vcf1Res : In::Vcf2Res;
        vcfPanel[i] = groups.size();
        groups.push_back(
            {"VCF " + juce::String(n + 1),
             1,
             {addFader(
                  P::vcfCutoff[i], "Cutoff",
                  inputTip(
                      in,
                      n == 0
                          ? "Cutoff frequency: where the filter starts to take sound away (Lowpass: the highs above it)"
                          : "Cutoff frequency: where the filter starts to take sound away. At the top (24 dB, Low, Reso 0) VCF 2 is open: bypassed exactly.")),
              addFader(P::vcfRes[i], "Reso",
                       inputTip(res, "Resonance; self-oscillates near the top.\n"
                                     "A signal on the Res input (e.g. keys.vel) adds to it, up to the maximum.")),
              addFader(
                  P::vcfEnv[i], "Env 2",
                  inputTip(cut,
                           "How far ENV 2 (the Cutoff input) moves the cutoff, in octaves: + opens it, - closes it")),
              addFader(P::vcfKey[i], "Key",
                       []
                       {
                           return juce::String(
                               "Key tracking: at 100 % the cutoff follows the keys one octave per octave\n"
                               "(unchanged at C4); 0 % = same cutoff for every note");
                       }),
              n == 0
                  ? stacked(
                        addChoice(P::vcfSlope[i], "Slope", {"36 dB", "24 dB", "12 dB", "6 dB"},
                                  "Steepness. Bandpass and notch: 12 or 24 dB (6 dB acts as 12 dB, 36 dB as 24 dB)."),
                        addChoice(
                            P::vcfType[i], "Type", {"Low", "High", "Band", "Notch"},
                            "Lowpass: lets the lows through (darker); Highpass: the highs (thinner); Bandpass: a band around the cutoff (nasal); Notch: all but that band"))
                  : stacked(
                        addChoice(P::vcfSlope[i], "Slope", {"36 dB", "24 dB", "12 dB", "6 dB"},
                                  "Steepness. Bandpass and notch: 12 or 24 dB (6 dB acts as 12 dB, 36 dB as 24 dB)."),
                        addChoice(
                            P::vcfType[i], "Type", {"Low", "High", "Band", "Notch"},
                            "Lowpass: lets the lows through (darker); Highpass: the highs (thinner); Bandpass: a band around the cutoff (nasal); Notch: all but that band"),
                        routing)},
             {}});
    }
    scaleButton = std::make_unique<ScaleButton>(*this);  // Spec S5.55
    rackArea->addAndMakeVisible(*scaleButton);
    processor.setKeepScale(settings.keepScale);
    Item scaleItem;
    scaleItem.custom = scaleButton.get();
    const std::size_t keysPanel = groups.size();  // Spec S5.8; 2 columns for 3 sockets
    groups.push_back({"KEYS",
                      2,
                      {addFader(P::voices, "Voices",
                                []
                                {
                                    return juce::String(
                                        "Number of voices. Keyboard, computer keys and MIDI play the voices;\n"
                                        "the sockets below give each voice's pitch, gate and velocity.");
                                }),
                       scaleItem},
                      {},
                      2});
    // Spec S5.43: ENV pages Basic (A D S R), Shape (the three curves and the drawing), Time (Delay, Vary).
    const auto envPages = [this](std::size_t k)
    {
        envDrawings[k] = std::make_unique<EnvDrawing>(*this, static_cast<int>(k));
        rackArea->addAndMakeVisible(*envDrawings[k]);
        const juce::String curveTip =
            "Curve: 0 a straight line; + fast at first, then slow; - slow at first, then fast.";
        Item drawing;
        drawing.custom = envDrawings[k].get();
        return std::array<std::vector<Item>, 2>{
            std::vector<Item>{addFader(P::envAttackCurve[k], "A curve",
                                       [curveTip]
                                       {
                                           return "Attack " + curveTip +
                                                  "\n+ : the soft swell of flutes and recorders.";
                                       }),
                              addFader(P::envDecayCurve[k], "D curve",
                                       [curveTip]
                                       {
                                           return "Decay " + curveTip;
                                       }),
                              addFader(P::envReleaseCurve[k], "R curve",
                                       [curveTip]
                                       {
                                           return "Release " + curveTip + "\n- : a long natural tail.";
                                       }),
                              drawing},
            std::vector<Item>{
                addFader(P::envDelay[k], "Delay",
                         []
                         {
                             return juce::String(
                                 "Time from the key to the attack. A key let go in the delay plays nothing.");
                         }),
                addFader(P::envVary[k], "Vary",
                         []
                         {
                             return juce::String("Each note its own Attack, Decay and Release: up to +-25 % at 100 %.");
                         })}};
    };
    // Spec S7.18: A D S R had no hover text.
    const auto envTip = [](const char* what)
    {
        return [t = juce::String(what)]
        {
            return t;
        };
    };
    const std::size_t env1Panel = groups.size();
    groups.push_back(
        {"ENV 1 " + arrow + " VCA",
         2,
         {addFader(P::env1Attack, "Attack", envTip("Attack: the time from the key to full level (0 = at once)")),
          addFader(P::env1Decay, "Decay", envTip("Decay: the time from full level down to Sustain (0 = at once)")),
          addFader(P::env1Sustain, "Sustain", envTip("Sustain: the level held while the key stays down")),
          addFader(P::env1Release, "Release",
                   envTip("Release: the time from the key let go to silence (0 = at once)"))},
         {}});
    groups.back().morePages = envPages(0);
    const std::size_t env2Panel = groups.size();
    groups.push_back(
        {"ENV 2 " + arrow + " VCF",
         2,
         {addFader(P::env2Attack, "Attack", envTip("Attack: the time from the key to full level (0 = at once)")),
          addFader(P::env2Decay, "Decay", envTip("Decay: the time from full level down to Sustain (0 = at once)")),
          addFader(P::env2Sustain, "Sustain", envTip("Sustain: the level held while the key stays down")),
          addFader(P::env2Release, "Release",
                   envTip("Release: the time from the key let go to silence (0 = at once)"))},
         {}});
    groups.back().morePages = envPages(1);
    envGroups[0] = static_cast<int>(env1Panel);
    envGroups[1] = static_cast<int>(env2Panel);
    const std::size_t lfo2Panel = groups.size();
    groups.push_back(
        {"LFO 2",
         2,
         {boxOver(
              addChoice(
                  P::lfo2Wave, "Wave", {"Sine", "Triangle", "Saw", "Square"},
                  "The wave: Sine and Triangle swing smoothly, Saw ramps up and drops, Square jumps between two values"),
              addFader(P::lfo2Shape, "Shape", inputTip(In::Lfo2Shape, lfoShapeTip))),
          addFader(P::lfo2Rate, "Rate",
                   inputTip(In::Lfo2Rate,
                            "Shared LFO 2 (tremolo): lfo2.out feeds vca.mod (normalled);\n"
                            "the VCA Tremolo fader sets the depth.\n"
                            "Rate input: +1.0 doubles the rate, -1.0 halves it (per-voice sources: newest note)")),
          withBox(addFader(P::lfo2Delay, "Delay",
                           []
                           {
                               return juce::String(
                                   "Delayed tremolo: after each note starts, LFO 2 has no effect for the first\n"
                                   "half of this time, then fades in to full at this time (0 = at once).");
                           }),
                  addChoice(P::lfo2Polarity, "Polarity", polarities, polarityTip(2)))},
         {}});  // S5.30
    const std::size_t vcaPanel = groups.size();
    groups.push_back(
        {"VCA",
         2,
         {addFader(P::vcaInitial, "Initial",
                   [this]
                   {
                       return describeInput(In::VcaIn) + "\n" + describeInput(In::VcaCv) +
                              "\nGain = Initial + CV (0..1). Above 0, notes keep sounding after release.";
                   }),
          addFader(P::vcaTremolo, "Tremolo",
                   inputTip(In::VcaMod, "Tremolo depth: vca.mod swings the gain down by up to this much (0 = off)")),
          addFader(P::vcaVelocity, "Velocity",
                   inputTip(In::VcaVel,  // Spec S5.22
                            "How much the note velocity (vca.vel, normally keys.vel) sets the loudness:\n"
                            "100 % = soft notes quiet, 0 % = every note full"))},
         {}});
    const std::size_t outPanel = groups.size();
    outGroup = static_cast<int>(outPanel);  // Spec S5.31: its limiter lamp
    groups.push_back(
        {"OUT",
         2,
         {addFader(P::gain, "Volume", inputTip(In::OutIn, "All voices summed, then soft limiter (per side)")),
          // Spec S5.25: each voice placed left-right before the sum.
          addFader(
              P::outPan, "Pan",
              [this]
              {
                  return describeInput(In::OutPan) +
                         "\nWhere the sound sits: -100 % left, 0 centre, +100 % right (equal power).\n"
                         "Pan input: added per voice, e.g. LFO 2 for auto-pan, noise.rand for a random place per note" +
                         monoNote();
              }),
          withBox(
              addFader(
                  P::outSpread, "Spread",
                  [this]
                  {
                      return juce::String(
                                 "How far the notes spread around Pan: by pitch (Keys: low left, high right, as on a piano)\n"
                                 "or by voice (Voices: alternating; one voice stays in the centre). The box below chooses.") +
                             monoNote();
                  }),
              addChoice(
                  P::spreadMode, "Spread mode", {"Keys", "Voices"},
                  "Spread by Keys (pitch: C4 in the centre, +-3 octaves to the sides) or by Voices (alternating left / right)"))},
         {}});
    // Spec S5.16: FORMANT, after VCF 2 in row 2. Created last, so saved rack layouts keep their panel
    // numbers (S6.5: a stored layout without it gets it at the end of its default row).
    const std::size_t formantPanel = groups.size();
    groups.push_back(
        {"FORMANT",
         1,  // user 2026-11-26: after VCF 2 by default (S5.26: was at the end of row 1)
             // Voice first (user 2026-11-22): the In socket goes under it, on the left; Out stays right.
         {addChoice(P::formantVoice, "Voice", {"Bass", "Bari", "Tenor", "Alto", "Sopr", "Child"},
                    "Voice type: Bass, Baritone, Tenor, Alto, Soprano or Child (formants from low to high)"),
          addFader(
              P::formantVowel, "Vowel",
              inputTip(
                  In::FormantVowel,
                  "Vowel A, E, I, O, U, gliding in between.\nA signal on the Vowel input adds to it: 1.0 = the whole A to U span.")),
          addFader(P::formantRes, "Reso",
                   inputTip(In::FormantRes,  // Spec S5.29: the Res input
                            "Sharpness of the formants: 50 % = as sung, higher = narrower peaks.\n"
                            "A signal on the Res input adds to it: 1.0 = the whole range.")),
          addFader(P::formantMix, "Mix",
                   inputTip(In::FormantIn, "0 = off (the input passes unchanged), 100 % = only the formants"))},
         {}});
    // Spec S5.26: MIX 2 after FORMANT, before the VCA: three (S5.40: four) inputs with level and pan; the voice is
    // stereo from here while an input is panned. Created last: saved layouts keep their panel numbers (it joins row 2).
    const std::size_t mix2Panel = groups.size();
    {
        std::vector<Item> items;
        for (int k = 0; k < 4; ++k)
        {
            const auto i = static_cast<std::size_t>(k);
            const auto in = static_cast<In>(static_cast<int>(In::Mix2In1) + k);
            items.push_back(addFader(P::mix2Level[i], "Level " + juce::String(k + 1),
                                     inputTip(in, k == 0 ? "Level of input 1 (normally FORMANT, so 100 % = as before)"
                                                         : "Level of this input (0 % = off)")));
            items.push_back(addFader(
                P::mix2Pan[i], "Pan " + juce::String(k + 1),
                [k]
                {
                    return "Where input " + juce::String(k + 1) +
                           " sits: -100 % left, 0 centre, +100 % right (equal power).\n"
                           "While an input is off the centre the voice is stereo from here through the VCA to OUT.";
                }));
        }
        groups.push_back({"MIX 2", 1, std::move(items), {}});
    }
    // Spec S5.32: the mini VCAs, one column each (Level; In | CV | Out under it). Created last as
    // MIX 2 was: saved layouts keep their panel numbers (they join row 2).
    std::array<std::size_t, lmw::dsp::numMvcas> mvcaPanel{};
    for (int n = 0; n < lmw::dsp::numMvcas; ++n)
    {
        const auto k = static_cast<std::size_t>(n);
        mvcaPanel[k] = groups.size();
        groups.push_back(
            {"MVCA " + juce::String(n + 1),
             1,
             {addFader(
                 P::mvcaLevel[k], "Level",
                 inputTip(
                     lmw::dsp::mvcaIn(n),
                     "How far the CV opens it: out = in x CV x Level (CV below 0 counts as 0); nothing at CV: Level alone, "
                     "a fixed volume. E.g. VCO 2 Out -> In, ENV 2 -> CV, Out -> VCO 1 PM: the PM depth follows the envelope, "
                     "Level sets its maximum."))},
             {}});
    }
    {  // Spec S6.32: SCOPE, 2 columns — the screen over both, the Time box and On under it (the layout places them)
        juce::StringArray times;
        for (const float t : lmw::dsp::scopeTimes)
        {
            times.add(t < 1.0f ? juce::String(juce::roundToInt(t * 1000.0f)) + " ms"
                               : juce::String(juce::roundToInt(t)) + " s");
        }
        scopeGroup = static_cast<int>(groups.size());
        groups.push_back(
            {"SCOPE",
             1,
             {addChoice(
                 P::scopeTime, "Time", times,
                 "Time: how long the screen shows, from left to right. A steady tone stands still: the trace starts where "
                 "the wave rises through 0.")},
             {},
             2});
    }
    {  // Spec S5.34: SINES — the 9 levels of the wave Sines (any VCO), Set and Chain; a 4th row by default.
        std::vector<Item> items;
        for (std::size_t k = 0; k < 9; ++k)
        {
            items.push_back(addFader(
                P::sinesLevel[k], lmw::dsp::organFootages[k],
                [this, k]
                {
                    const auto set = static_cast<std::size_t>(std::clamp(
                        juce::roundToInt(processor.state().getRawParameterValue(P::sinesSet)->load()), 0, 3));
                    return "Sine " + juce::String(static_cast<int>(k) + 1) + " at " +
                           juce::String(lmw::dsp::sinesRatios[set][k], 2) +
                           " x the VCO's pitch: its level in every VCO set to the wave Sines (like an organ drawbar)";
                }));
            sinesFaders[k] = items.back().fader;
        }
        juce::StringArray sets;
        for (const auto* s : lmw::dsp::sinesSetNames)
        {
            sets.add(s);
        }
        // S5.42: one column — the VCO shown, its Set, and Same as VCO 1 (VCO 2 / 3) — so the panel keeps its width.
        auto vco = addViewChoice(
            "VCO", {"VCO 1", "VCO 2", "VCO 3"},
            "Which VCO's sines the faders show: each VCO set to the wave Sines has its own registration (like the manuals "
            "of an organ). Only VCOs set to Sines can be chosen.");
        auto set = addChoice(
            P::sinesSet, "Set", sets,
            "The sines' pitches. Organ: the drawbars 16' to 1'. Harmonic: 1 to 9 times the pitch. Odd: odd harmonics "
            "(hollow, clarinet-like). Bell: the partials of a bell (not harmonic)");
        auto link = addChoice(
            P::sinesLink[1], "Same", {"Own", "As VCO 1"},
            "As VCO 1: this VCO plays VCO 1's sines (the faders show them, greyed). Own: its own registration");
        sinesVcoChoice = vco.choice;
        sinesSetChoice = set.choice;
        sinesLinkChoice = link.choice;
        vco.choice->box.setSelectedId(1, juce::dontSendNotification);
        vco.choice->box.onChange = [this]
        {
            showSinesBank(std::max(0, sinesVcoChoice->box.getSelectedId() - 1));
        };
        items.push_back(stacked(vco, set, link));
        items.push_back(
            addFader(P::sinesChain, "Chain",
                     []
                     {
                         return juce::String(
                             "Each sine bends the phase of the next one: 0 = pure sines, more = brighter, FM-like");
                     }));
        sinesChainFader = items.back().fader;
        for (std::size_t v = 1; v < 3; ++v)
        {  // Spec S7.18: the faders also set VCO 2's and VCO 3's sines
            for (std::size_t k = 0; k < 9; ++k)
            {
                lmw::app::tagParam(sinesFaders[k]->slider, P::sinesLevelOf[v][k]);
            }
            lmw::app::tagParam(sinesChainFader->slider, P::sinesChainOf[v]);
            lmw::app::tagParam(sinesSetChoice->box, P::sinesSetOf[v]);
        }
        lmw::app::tagParam(sinesLinkChoice->box, P::sinesLink[2]);
        sinesGroup = static_cast<int>(groups.size());
        groups.push_back({"SINES", 3, std::move(items), {}});
    }
    {  // Spec S5.48: OPERATOR — the wave Op FM's modulator (any VCO; the VCO box picks whose settings it shows).
        std::vector<Item> items;
        juce::StringArray ratios;
        for (const float r : lmw::dsp::opFmRatios)
        {
            ratios.add(juce::String(r, r == std::floor(r) ? 0 : 1));
        }
        auto vco = addViewChoice(
            "VCO", {"VCO 1", "VCO 2", "VCO 3"},
            "Which VCO's operator the controls show: each VCO set to the wave Op FM has its own. Only VCOs set to Op FM "
            "can be chosen.");
        auto ratio = addChoice(
            P::vcoRatio[0], "Ratio", ratios,
            "The modulator's pitch as a multiple of the VCO's: whole numbers sound harmonic (1 = brass, strings; 2 = "
            "hollow, reed; 3.5 = bell-like); Fine detunes it for bells and metal");
        operatorVcoChoice = vco.choice;
        operatorRatioChoice = ratio.choice;
        vco.choice->box.setSelectedId(1, juce::dontSendNotification);
        vco.choice->box.onChange = [this]
        {
            showOperator(std::max(0, operatorVcoChoice->box.getSelectedId() - 1));
        };
        items.push_back(stacked(vco, ratio));
        items.push_back(addFader(
            P::vcoFine[0], "Fine",
            []
            {
                return juce::String("Added to the Ratio, -0.5 to +0.5: off the harmonics, for bells, gongs and metal");
            }));
        items.push_back(addFader(
            P::vcoIndex[0], "Index",
            []
            {
                return juce::String(
                    "How strongly the modulator bends the carrier, 0 to 10: the brightness. 0 = a pure sine.\n"
                    "Index input (Idx 1-3): added, 1.0 = +10 (ENV 2 for a bright start, keys.vel for velocity)");
            }));
        items.push_back(
            addFader(P::vcoFeedback[0], "Feedback",
                     []
                     {
                         return juce::String(
                             "The modulator modulates itself: from a sine towards a saw (brass, buzz); high = noisy");
                     }));
        for (std::size_t k = 0; k < 3; ++k)
        {
            operatorFaders[k] = items[k + 1].fader;
        }
        for (std::size_t v = 1; v < 3; ++v)
        {  // Spec S7.18: the controls also set VCO 2's and VCO 3's
            lmw::app::tagParam(operatorRatioChoice->box, P::vcoRatio[v]);
            lmw::app::tagParam(operatorFaders[0]->slider, P::vcoFine[v]);
            lmw::app::tagParam(operatorFaders[1]->slider, P::vcoIndex[v]);
            lmw::app::tagParam(operatorFaders[2]->slider, P::vcoFeedback[v]);
        }
        operatorGroup = static_cast<int>(groups.size());
        groups.push_back({"OPERATOR", 3, std::move(items), {}});
    }
    {  // Spec S5.35, S5.36: SEQ and SEQ 2 — the step faders and buttons are laid out by hand (8 columns); the settings
        // are items. SEQ 2 has no Tempo or Mode of its own (one clock), but On and Chain.
        juce::StringArray rates, modes, targets{"Main", "Layer", "Both"};
        for (const auto* r : lmw::dsp::seqRateNames)
        {
            rates.add(r);
        }
        for (const auto* md : lmw::dsp::seqModeNames)
        {
            modes.add(md);
        }
        const juce::String targetTip =
            "Which sound it plays: Main (Synth 1), Layer (Synth 2, the Sound routing page; without one the "
            "main sound) or Both (as your keys, by the LAYER mode)";
        for (int q = 0; q < 2; ++q)
        {
            const bool two = q == 1;
            const auto qi = static_cast<std::size_t>(q);
            for (std::size_t k = 0; k < 16; ++k)
            {
                seqNoteFaders[qi][k] =
                    addFader(
                        (two ? P::seq2Note : P::seqNote)[k], juce::String(static_cast<int>(k) + 1),
                        [k]
                        {
                            return "Step " + juce::String(static_cast<int>(k) + 1) +
                                   ": its note (C4 = middle C). Under it: Gate "
                                   "(On: played; Tie: held into the next step, legato; Off: a rest) and Accent (A: louder)";
                        })
                        .fader;
                auto* gp = dynamic_cast<juce::RangedAudioParameter*>(
                    processor.state().getParameter((two ? P::seq2Gate : P::seqGate)[k]));
                auto* ap = dynamic_cast<juce::RangedAudioParameter*>(
                    processor.state().getParameter((two ? P::seq2Accent : P::seqAccent)[k]));
                seqGateButtons[qi].push_back(std::make_unique<StepButton>(
                    *gp, juce::StringArray{"On", "Tie", juce::String::fromUTF8("\xe2\x80\x94")}));
                seqAccentButtons[qi].push_back(
                    std::make_unique<StepButton>(*ap, juce::StringArray{juce::String::fromUTF8("\xc2\xb7"), "A"}));
                seqGateButtons[qi].back()->setTooltip(
                    "Step " + juce::String(static_cast<int>(k) + 1) + " gate: On, Tie (held into the next step), " +
                    juce::String::fromUTF8("\xe2\x80\x94 (a rest). Click to change."));
                seqAccentButtons[qi].back()->setTooltip("Step " + juce::String(static_cast<int>(k) + 1) +
                                                        " accent: A = louder (velocity 127). Click to change.");
                lmw::app::tagParam(*seqGateButtons[qi].back(), (two ? P::seq2Gate : P::seqGate)[k]);  // Spec S7.18
                lmw::app::tagParam(*seqAccentButtons[qi].back(), (two ? P::seq2Accent : P::seqAccent)[k]);
                for (auto* b : {seqGateButtons[qi].back().get(), seqAccentButtons[qi].back().get()})
                {
                    b->refresh();
                    rackArea->addAndMakeVisible(*b);
                }
            }
            std::vector<Item> items;
            items.push_back(addFader(two ? P::seq2Length : P::seqLength, "Length",
                                     []
                                     {
                                         return juce::String("How many steps the pattern has (1 to 16)");
                                     }));
            if (!two)
            {
                items.push_back(addFader(
                    P::seqTempo, "Tempo",
                    [this]
                    {
                        return processor.seqHostClock()
                                   ? juce::String(
                                         "Tempo (also SEQ 2's): in a DAW the host's tempo and start / stop are used")
                                   : juce::String("Tempo in beats per minute (also SEQ 2's)");
                    }));
            }
            items.push_back(
                addFader(two ? P::seq2Swing : P::seqSwing, "Swing",
                         []
                         {
                             return juce::String(
                                 "Moves every second step later: 0 = straight, 50 % = a triplet feel, 75 % = the most");
                         }));
            items.push_back(addFader(two ? P::seq2GateLen : P::seqGateLen, "Gate",
                                     []
                                     {
                                         return juce::String("How long an On step sounds, in part of a step");
                                     }));
            items.push_back(addFader(
                two ? P::seq2Humanize : P::seqHumanize, "Human", []
                {  // user 2026-11-29
                    return juce::String(
                        "Humanize: each step a little late (up to 15 ms) and a little louder or softer (up to 15 %), "
                        "at random: less mechanical. 0 = exactly as written");
                }));
            if (!two)
            {
                items.push_back(stacked(
                    addChoice(P::seqRate, "Rate", rates,
                              "Step length: eighths, sixteenths, thirty-seconds, or triplets (T)"),
                    addChoice(
                        P::seqMode, "Mode", modes,
                        "Free: plays as written while Run is on. Key: with Run on, holding a key plays the pattern(s) "
                        "from step 1, transposed by the key against C4 (the keys do not play themselves)")));
                items.push_back(addChoice(P::seqTarget, "Target", targets, targetTip));
            }
            else
            {
                items.push_back(stacked(addChoice(P::seq2Rate, "Rate", rates,
                                                  "Step length: eighths, sixteenths, thirty-seconds, or triplets (T)"),
                                        addChoice(P::seq2Target, "Target", targets, targetTip)));
                items.push_back(stacked(
                    addChoice(P::seq2On, "On", {"Off", "On"}, "SEQ 2 plays along (with SEQ 1's Run) or sits out"),
                    addChoice(P::seq2Chain, "Chain", {"Off", "Chain"},
                              "Off: SEQ 2 runs beside SEQ 1, each looping its own pattern. Chain: SEQ 1's steps, then "
                              "SEQ 2's, as one pattern (up to 32 steps), in SEQ 1's timing")));
            }
            (two ? seq2Group : seqGroup) = static_cast<int>(groups.size());
            groups.push_back({two ? "SEQ 2" : "SEQ", two ? 4 : 3, std::move(items), {}, 15});
        }
        seqRunButton.setClickingTogglesState(false);
        seqRunButton.setTooltip(
            "Start or stop the sequencers (Space; on the Drums tab Space is the drums' Run; 9P /seq). In a DAW they also follow the host's play / stop.");
        seqRunButton.onClick = [this]
        {
            toggleSeqRun();
        };
        rackArea->addAndMakeVisible(seqRunButton);
    }
    {  // Spec S5.38: RESONATOR — a struck object per voice, after SEQ in the 4th row.
        juce::StringArray models, strikes;
        for (const auto* md : lmw::dsp::resModelNames)
        {
            models.add(md);
        }
        for (const auto* sk : lmw::dsp::resStrikeNames)
        {
            strikes.add(sk);
        }
        resGroup = static_cast<int>(groups.size());
        groups.push_back(
            {"RESONATOR",
             3,
             {stacked(
                  addChoice(
                      P::resModel, "Model", models,
                      "What is struck: Membrane (drums), Bar (marimba, glockenspiel), Bell (gong, bells), Tube (wood, "
                      "bamboo) or String"),
                  addChoice(
                      P::resStrike, "Strike", strikes,
                      "How it is struck at each note: Click (sharp), Mallet (softer; Hardness), Noise (a short burst). "
                      "A cable into In excites it with that sound instead")),
              addFader(P::resTune, "Tune",
                       []
                       {
                           return juce::String("Its pitch at C4 (with Key 0: at every key)");
                       }),
              addFader(P::resKey, "Key",
                       []
                       {
                           return juce::String(
                               "0: every key the same pitch (a drum); 100 %: follows the keys (a marimba)");
                       }),
              addFader(P::resDecay, "Decay",
                       []
                       {
                           return juce::String("How long it rings");
                       }),
              addFader(P::resDamping, "Damping",
                       []
                       {
                           return juce::String("The high modes die faster: darker, softer");
                       }),
              addFader(P::resSpread, "Spread",
                       []
                       {
                           return juce::String("Stretches the modes: 50 % = the model; more or less = more metallic");
                       }),
              addFader(P::resPosition, "Position",
                       []
                       {
                           return juce::String("Where it is struck: which modes sound most");
                       }),
              addFader(P::resHardness, "Hardness",
                       []
                       {
                           return juce::String("Mallet: harder = brighter; Noise: shorter burst");
                       }),
              addFader(P::resLevel, "Level",
                       []
                       {
                           return juce::String(
                               "Its level; it sounds through MIX 2 In 2 (raise MIX 2 Level 2) or a cable from Out");
                       })},
             {}});
    }
    {  // Spec S5.44: ADDITIVE — On, Level and Edit... (the Additive tab); after RESONATOR in the 4th row.
        Item edit;
        edit.custom = &additiveEdit;
        additiveEdit.button.setTooltip("Open the Additive tab: the nine sines, each with its own envelope and LFO");
        additiveEdit.button.onClick = [this]
        {
            showTab(additiveTab);
        };
        rackArea->addAndMakeVisible(additiveEdit);
        additiveGroup = static_cast<int>(groups.size());
        groups.push_back(
            {"ADDITIVE",
             3,
             {addChoice(
                  P::additiveOn, "On", {"Off", "On"},
                  "On: nine sines per voice, each with its own envelope and LFO (edit them on the Additive tab). They "
                  "sound through MIX 2 In 3 (raise MIX 2 Level 3) or a cable from Out. Off: nothing is computed"),
              addFader(P::additiveLevel, "Level",
                       []
                       {
                           return juce::String("Its level; the nine sines together never above it");
                       }),
              edit},
             {},
             4});
    }
    {  // Spec S5.37: PLAYER — the music box, next to SEQ 2.
        std::vector<Item> items{
            addFader(P::playerTempo, "Tempo",
                     []
                     {
                         return juce::String("Tempo: the file's tempo x this (25 % to 200 %)");
                     }),
            addFader(P::playerTranspose, "Transpose",
                     []
                     {
                         return juce::String("Every note this many semitones up or down");
                     }),
            stacked(addChoice(P::playerLoop, "Loop", {"Off", "On"}, "On: starts again at the end"),
                    addChoice(P::playerTarget, "Target", {"Main", "Layer", "Both"},
                              "Which sound it plays: Main, Layer or Both (each note keeps its file channel, so LAYER's "
                              "Channel 2 and Split modes work)")),
            // Spec S5.45: recording — BPM (the click, Count-in, Quantise and the saved file), Overdub over Click,
            // Count-in over Record.
            addFader(
                P::playerBpm, "BPM",
                []
                {
                    return juce::String(
                        "The tempo of the click and the count-in, the Quantise steps and the saved take (40 to 240)");
                }),
            stacked(
                addChoice(
                    P::playerOverdub, "Overdub", {"Off", "On"},
                    "On: Rec plays the take (or file) from the start and adds what you play to it; Off: a new take"),
                addChoice(P::playerClick, "Click", {"Off", "On"}, "On: a tick on every beat while recording (at BPM)")),
            stacked(
                addChoice(P::playerCountIn, "Count-in", {"Off", "1 bar"},
                          "1 bar: four clicks before the take starts; Off: the first note you play starts it"),
                addChoice(P::playerRecord, "Record", {"Normal", "All"},
                          "Normal: notes and the sustain pedal are recorded and played; All: also pitch bend, the mod "
                          "wheel and every controller (also for loaded MIDI files)"))};
        playerGroup = static_cast<int>(groups.size());
        groups.push_back({"PLAYER", 4, std::move(items), {}, 11});
        playerInfo.setJustificationType(juce::Justification::topLeft);
        playerInfo.setMinimumHorizontalScale(0.8f);
        playerInfo.setTooltip("The MIDI file: its length, tracks, notes and the most notes at once (voices needed)");
        rackArea->addAndMakeVisible(playerInfo);
        playerLoadButton.setTooltip(
            "Load a MIDI file (.mid) — e.g. from midiworld.com; the drums (channel 10) play on DRUMS");
        playerLoadButton.onClick = [this]
        {
            loadPlayerFileChooser();
        };
        rackArea->addAndMakeVisible(playerLoadButton);
        playerPlayButton.setTooltip("Play or stop the MIDI file (9P /player). In a DAW it plays while the host plays.");
        playerPlayButton.onClick = [this]
        {
            if (processor.recordState() != LMWSynthProcessor::RecState::Off)
            {
                processor.stopRecording();
                return;
            }  // S5.45
            processor.setPlayerPlaying(!processor.playerPlaying());
        };
        rackArea->addAndMakeVisible(playerPlayButton);
        playerBar = std::make_unique<PositionBar>(*this);
        rackArea->addAndMakeVisible(*playerBar);
        // Spec S5.45: Rec / Stop rec, Save take..., Quantise.
        playerRecButton.setTooltip(
            "Record what you play (keys, MIDI in, SEQ) as a take; again to stop. With Count-in a bar "
            "of clicks first, else the first note starts it (9P /player record)");
        playerRecButton.onClick = [this]
        {
            if (processor.recordState() == LMWSynthProcessor::RecState::Off)
            {
                processor.startRecording();
            }
            else
            {
                processor.stopRecording();
            }
        };
        rackArea->addAndMakeVisible(playerRecButton);
        playerSaveButton.setTooltip(
            "Save the take (or the file) as a MIDI file in Documents/LMW-Synth MIDI; it then is the PLAYER's file");
        playerSaveButton.onClick = [this]
        {
            saveTakeChooser();
        };
        rackArea->addAndMakeVisible(playerSaveButton);
        playerQuantiseButton.setTooltip(
            "Move each note to the nearest 1/8, 1/16 or 1/32 at BPM (the length kept; one undo step)");
        playerQuantiseButton.onClick = [this]
        {
            juce::PopupMenu m;
            m.addItem(8, "1/8");
            m.addItem(16, "1/16");
            m.addItem(32, "1/32");
            m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&playerQuantiseButton),
                            [safe = juce::Component::SafePointer<LMWSynthEditor>(this)](int r)
                            {
                                if (safe != nullptr && r > 0)
                                {
                                    safe->processor.quantiseTake(r);
                                }
                            });
        };
        rackArea->addAndMakeVisible(playerQuantiseButton);
    }
    // Spec S7.4, S7.6: Effects tab: SYNTH (out.out, the synth after OUT) | COMB | REVERB | MAIN (main.in, what
    // is heard); normalled SYNTH -> COMB -> REVERB -> MAIN, cables change the order.
    effectGroups.push_back({"SYNTH", 0, {}, {}, 1});
    effectGroups.push_back(
        {"COMB",
         0,
         {addFader(P::combFreq, "Freq",
                   []
                   {
                       return juce::String("Comb frequency: the resonances lie at its multiples (hollow, tube-like)");
                   }),
          addFader(
              P::combKey, "Key",
              []
              {
                  return juce::String(
                      "Key tracking: at 100 % the frequency follows the newest note one octave per octave (from C4)");
              }),
          addFader(
              P::combFeedback, "Feedback",
              []
              {
                  return juce::String(
                      "Positive: resonances at every multiple; negative: at the odd ones (clarinet-like). 0 = off");
              }),
          addFader(P::combDamping, "Damping",
                   []
                   {
                       return juce::String("Softens the high resonances");
                   }),
          addFader(P::combMix, "Mix",
                   []
                   {
                       return juce::String("Dry/wet: 0 = off (the input passes unchanged), 100 % = only the comb");
                   })},
         {}});
    // Spec S7.11: ENSEMBLE between COMB and DELAY.
    effectGroups.push_back(
        {"ENSEMBLE",
         0,
         {addFader(P::ensembleDepth, "Depth",
                   []
                   {
                       return juce::String("How far the three chorus lines sweep: more = wider and more moving");
                   }),
          addFader(P::ensembleRate, "Rate",
                   []
                   {
                       return juce::String("Speed of the slow sweep; the fast shimmer runs 10 times faster");
                   }),
          addFader(P::ensembleShimmer, "Shimmer",
                   []
                   {
                       return juce::String(
                           "The fast sweep's share: 0 = a slow chorus, 100 % = the full string-machine shimmer");
                   }),
          addFader(P::ensembleMix, "Mix",
                   []
                   {
                       return juce::String("Dry/wet: 0 = off (the input passes unchanged), 100 % = only the ensemble");
                   })},
         {}});
    // Spec S7.8: DELAY between COMB and REVERB.
    effectGroups.push_back(
        {"DELAY",
         0,
         {addFader(P::delayTime, "Time",
                   []
                   {
                       return juce::String(
                           "Echo time; moving it while echoes ring bends their pitch (tape-like glide)");
                   }),
          addFader(P::delayFeedback, "Feedback",
                   []
                   {
                       return juce::String("How much of each echo comes back: more = more repeats");
                   }),
          addFader(P::delayDamping, "Damping",
                   []
                   {
                       return juce::String("Each repeat darker than the one before");
                   }),
          addFader(P::delaySpread, "Spread",
                   []
                   {
                       return juce::String("0 = each side echoes itself; 100 % = ping-pong between left and right");
                   }),
          addFader(P::delayMix, "Mix",
                   []
                   {
                       return juce::String("Dry/wet: 0 = off (the input passes unchanged), 100 % = only the echoes");
                   })},
         {}});
    effectGroups.push_back(
        {"REVERB",
         0,
         // Mix on the right as on every other effect (user 2026-11-24; it was first).
         // Spec S7.15: Type (Classic = Freeverb as before, Hall = the new engine) and Pre-delay.
         {addChoice(P::reverbType, "Type", {"Classic", "Hall"},
                    "Reverb engine. Hall: smooth, dense tail without a metallic ring (new sounds).\n"
                    "Classic: the reverb of LMW-Synth 1.7 and before (older patches keep it)."),
          addFader(P::reverbSize, "Size",
                   []
                   {
                       return juce::String("Room size: longer decay when larger (Hall: about 0.3 s to 12 s)");
                   }),
          addFader(P::reverbDamping, "Damping",
                   []
                   {
                       return juce::String("High-frequency damping of the reflections: darker when higher");
                   }),
          addFader(P::reverbWidth, "Width",
                   []
                   {
                       return juce::String("Stereo width of the reverb: 0 = mono, 100 % = widest");
                   }),
          addFader(P::reverbPredelay, "Pre-delay",
                   []
                   {
                       return juce::String(
                           "A gap before the reverb starts (0-200 ms): voices and solo instruments stay clear");
                   }),
          addFader(P::reverbMix, "Mix",
                   []
                   {
                       return juce::String("Dry/wet balance: 0 = off (no reverb at all), 100 % = only reverb");
                   })},
         {}});
    effectGroups.push_back({"MAIN", 0, {}, {}, 1});
    // Spec S6.39: LAYER left the Effects tab: Synth 2 is on the Sound routing page (RoutingView).
    for (const auto& grp : effectGroups)  // Spec S7.5: COMB, DELAY and REVERB have presets
    {
        if (const auto module = presetModuleOf(grp.title); module.isNotEmpty())
        {
            auto& button = effectPresets[module];
            button = std::make_unique<PresetButton>(*this, module, grp.title);
            rackArea->addChildComponent(*button);
            effectComponents.push_back(button.get());
        }
    }
    for (int e = 0; e < lmw::dsp::numEffects; ++e)
    {  // Spec S7.14: effect titles to move the effects
        effectHeaders.push_back(std::make_unique<EffectHeader>(*this, e));
        rackArea->addChildComponent(*effectHeaders.back());
        effectHeaders.back()->toBack();  // under the preset buttons
        effectComponents.push_back(effectHeaders.back().get());
    }
    shownEffectOrder = processor.effectOrder();
    for (const auto& grp : effectGroups)
    {
        for (const auto& item : grp.items)
        {
            if (item.fader != nullptr)
            {
                effectComponents.push_back(&item.fader->slider);
                effectComponents.push_back(&item.fader->label);
                effectComponents.push_back(&item.fader->tag);
            }
            else
            {
                for (auto* c : {item.choice, item.choice2, item.choice3})  // S7.15: REVERB Type
                {
                    if (c != nullptr)
                    {
                        effectComponents.push_back(&c->box);
                        effectComponents.push_back(&c->label);
                    }
                }
            }
        }
    }
    jassert(usedFaders == faders.size() && usedChoices == choices.size());

    {  // Spec S5.49 (Phase 108): STEPS — its 16 sockets, Run and Edit...; the last panel (saved layouts number them).
        stepsPanel.open = [this](int track)
        {
            openStepsTab(track);
        };
        stepsPanel.edit.onClick = [this]
        {
            openStepsTab(-1);
        };
        stepsPanel.run.onClick = [this]
        {
            processor.setStepsRunning(!processor.stepsRunning());
        };
        rackArea->addAndMakeVisible(stepsPanel);
        Item panel;
        panel.custom = &stepsPanel;
        stepsGroup = static_cast<int>(groups.size());
        groups.push_back({"STEPS", 4, {panel}, {}, 4});
    }
    {  // Spec S5.50 (Phase 109): FM 6 — after STEPS (panel numbers in saved layouts stay), in the last row.
        juce::StringArray algorithms;
        for (int a = 1; a <= lmw::dsp::fm6Algorithms; ++a)
        {
            algorithms.add(juce::String(a));
        }
        algorithms.add("Custom");  // S5.52
        Item edit;
        edit.custom = &fm6Edit;
        fm6Edit.button.setTooltip("Open the FM 6 tab: the algorithm and the six operators, each with its own envelope");
        fm6Edit.button.onClick = [this]
        {
            showTab(fm6Tab);
        };
        rackArea->addAndMakeVisible(fm6Edit);
        fm6Group = static_cast<int>(groups.size());
        groups.push_back(
            {"FM 6",
             4,
             {stacked(
                  addChoice(
                      P::fm6On, "On", {"Off", "On"},
                      "On: six sine operators per voice that modulate each other, each with its own envelope (edit them on the FM 6 tab). They sound "
                      "through MIX 2 In 4 (raise MIX 2 Level 4) or a cable from Out. Off: nothing is computed"),
                  addChoice(
                      P::fm6Algorithm, "Algorithm", algorithms,
                      "The plan: which operators are heard (carriers) and which bend them (modulators), numbered 1 to 32 as on "
                      "the classic six-operator synths")),
              addFader(P::fm6Level, "Level",
                       []
                       {
                           return juce::String("Its level; the carriers together never above it");
                       }),
              addFader(
                  P::fm6Feedback, "Feedback",
                  []
                  {
                      return juce::String(
                          "How much the plan's feedback operator bends itself: 0 a sine, up towards a saw-like buzz and noise");
                  }),
              edit},
             {},
             4});
    }

    // Spec S5.53: ENV 3 and ENV 4, as ENV 2 but wired to nothing (created last: saved layouts keep their panel
    // numbers).
    for (std::size_t k = 2; k < 4; ++k)
    {
        envGroups[k] = static_cast<int>(groups.size());
        groups.push_back(
            {"ENV " + juce::String(static_cast<int>(k) + 1),
             4,
             {addFader(P::envAttack[k], "Attack", envTip("Attack: the time from the key to full level (0 = at once)")),
              addFader(P::envDecay[k], "Decay",
                       envTip("Decay: the time from full level down to Sustain (0 = at once)")),
              addFader(P::envSustain[k], "Sustain", envTip("Sustain: the level held while the key stays down")),
              addFader(P::envRelease[k], "Release",
                       envTip("Release: the time from the key let go to silence (0 = at once)"))},
             {}});
        groups.back().morePages = envPages(k);
    }
    // Spec S5.54: VCA 2, as VCA.
    const std::size_t vca2Panel = groups.size();
    groups.push_back(
        {"VCA 2",
         5,
         {addFader(P::vca2Initial, "Initial",
                   [this]
                   {
                       return describeInput(In::Vca2In) + "\n" + describeInput(In::Vca2Cv) +
                              "\nGain = Initial + CV (0..1). A cable at In and one from Out put VCA 2 to work";
                   }),
          addFader(P::vca2Tremolo, "Tremolo",
                   inputTip(In::Vca2Mod, "Tremolo depth: vca2.mod swings the gain down by up to this much (0 = off)")),
          addFader(P::vca2Velocity, "Velocity",
                   inputTip(In::Vca2Vel,
                            "How much the note velocity (vca2.vel, normally keys.vel) sets the loudness:\n"
                            "100 % = soft notes quiet, 0 % = every note full (the main VCA follows it too)"))},
         {}});
    for (std::size_t k = 0; k < envGroups.size(); ++k)
    {
        groups[static_cast<std::size_t>(envGroups[k])].page = std::clamp(settings.envPage[k], 0, 2);
    }

    // Spec S6.5, S6.16: rack. A row holds as many columns as fit on the widest screen (at least the widest
    // default row); panels can be moved into up to kMaxRows rows (10, S6.44). The layout is remembered.
    {
        std::vector<int> columns;
        int rowCount = 0;
        for (const auto& g : groups)
        {
            rowCount = std::max(rowCount, g.row + 1);
        }
        lmw::ui::RackLayout::Rows defaultRows(static_cast<std::size_t>(rowCount));
        for (std::size_t i = 0; i < groups.size(); ++i)
        {
            columns.push_back(groups[i].columns());
            defaultRows[static_cast<std::size_t>(groups[i].row)].push_back(static_cast<int>(i));
            headers.push_back(std::make_unique<PanelHeader>(*this, static_cast<int>(i)));
            rackArea->addAndMakeVisible(*headers.back());
        }
        // Spec S6.5 (user 2026-11-27, Phase 51b): the default order, by title. Only the default changes (Reset layout,
        // a first start); panel numbers, and so saved layouts, stay. A panel not named here keeps its group row.
        {
            const std::vector<std::vector<juce::String>> order{
                {"KEYS", "LFO 1", "NOISE", "VCO 1", "VCO 2", "VCO 3"},
                {"MVCA 1", "MVCA 2", "MVCA 3", "MIXER", "VCF 1", "VCF 2", "FORMANT",
                 "SCOPE"},                                                // S5.32: the mini VCAs first; S6.32
                {"MIX 2", "ENV 2", "ENV 1", "VCA", "OUT"},                // S5.40: LFO 2 to row 4 (MIX 2 wider)
                {"SINES", "OPERATOR", "RESONATOR", "ADDITIVE", "LFO 2"},  // S5.34, S5.48, S5.38, S5.44: a 4th row
                {"SEQ", "SEQ 2", "PLAYER", "STEPS", "FM 6"},  // S5.35-S5.37: the sequencers, a 5th row; S5.50: FM 6
                {"ENV 3", "ENV 4", "VCA 2"}};                 // S5.53, S5.54: the free ones, a 6th row
            std::vector<bool> placed(groups.size(), false);
            lmw::ui::RackLayout::Rows rows(std::max(defaultRows.size(), order.size()));
            for (std::size_t r = 0; r < order.size(); ++r)
            {
                for (const auto& title : order[r])
                {
                    for (std::size_t i = 0; i < groups.size(); ++i)
                    {
                        if (!placed[i] && (groups[i].title == title || groups[i].title.startsWith(title + " ")))
                        {
                            rows[r].push_back(static_cast<int>(i));
                            placed[i] = true;
                            break;
                        }
                    }
                }
            }
            for (std::size_t i = 0; i < groups.size(); ++i)
            {
                if (!placed[i])
                {
                    rows[static_cast<std::size_t>(groups[i].row)].push_back(static_cast<int>(i));
                }
            }
            defaultRows = std::move(rows);
        }
        int maxColumns = 0;
        for (const auto& row : defaultRows)
        {
            int c = 0;
            for (int g : row)
            {
                c += columns[static_cast<std::size_t>(g)];
            }
            maxColumns = std::max(maxColumns, c);
        }
        defaultMaxColumns = maxColumns;
        // Compact columns are the narrowest: a layout saved in compact view is accepted; setViewSize narrows it.
        rack.emplace(columns, defaultRows, std::max(maxColumns, screenColumns(compactMetrics)), kMaxRows);
        // Spec S6.44: the own default (config file) for Reset layout and a state without a (valid) layout.
        if (!settings.layout.empty())
        {
            rack->setOwnDefault(settings.layout);
        }
        if (!rack->parse(processor.state().state.getProperty(kLayoutProp).toString().toStdString()))
        {
            rack->reset();
        }
        shownRackLayout = processor.rackLayout();  // Spec S7.19 U
    }
    // Spec S6.6: patch points per panel (since S5.15 noise.out and noise.rand are on the NOISE panel).
    {
        using lmw::dsp::Out;

        // `column`: the fader column the socket sits under; an input sits under the fader that sets
        // its amount (Spec S6.6). Sockets sharing a column split it evenly.
        struct PortDef
        {
            std::size_t group;
            int column;
            bool output;
            int port;
            const char* name;
        };

        const auto in = [](In i)
        {
            return static_cast<int>(i);
        };
        const auto out = [](Out o)
        {
            return static_cast<int>(o);
        };
        std::vector<PortDef> ports = {
            {keysPanel, 0, true, out(Out::KeysPitch), "Pitch"},
            {keysPanel, 1, true, out(Out::KeysGate), "Gate"},
            {keysPanel, 1, true, out(Out::KeysVel), "Vel"},
            {keysPanel, 1, true, out(Out::KeysMod), "Mod"},  // S6.24
            {mixPanel, 0, false, in(In::MixIn1), "In 1"},
            {mixPanel, 1, false, in(In::MixIn2), "In 2"},
            {mixPanel, 2, false, in(In::MixIn3), "In 3"},
            {mixPanel, 3, false, in(In::MixIn4), "In 4"},
            {mixPanel, 3, true, out(Out::Mix), "Out"},
            {noisePanel, 0, true, out(Out::Noise), "Out"},
            {noisePanel, 2, true, out(Out::Rand), "Rand"},
            {vcfPanel[0], 0, false, in(In::Vcf1In), "In"},
            {vcfPanel[0], 1, false, in(In::Vcf1Res), "Res"},
            {vcfPanel[0], 2, false, in(In::Vcf1Cutoff), "Cut"},
            {vcfPanel[0], 4, true, out(Out::Vcf1), "Out"},
            {vcfPanel[1], 0, false, in(In::Vcf2In), "In"},
            {vcfPanel[1], 1, false, in(In::Vcf2Res), "Res"},
            {vcfPanel[1], 2, false, in(In::Vcf2Cutoff), "Cut"},
            {vcfPanel[1], 4, true, out(Out::Vcf2), "Out"},
            {vcaPanel, 0, false, in(In::VcaIn), "In"},
            {vcaPanel, 0, false, in(In::VcaCv), "CV"},
            {vcaPanel, 1, false, in(In::VcaMod), "Mod"},
            {vcaPanel, 2, false, in(In::VcaVel), "Vel"},
            {vcaPanel, 2, true, out(Out::Vca), "Out"},         // S5.22
            {lfoPanel, 0, false, in(In::Lfo1Shape), "Shape"},  // S5.28
            {lfoPanel, 1, false, in(In::Lfo1Rate), "Rate"},
            {lfoPanel, 1, true, out(Out::Lfo1), "Out"},  // S5.19
            {lfo2Panel, 0, false, in(In::Lfo2Shape), "Shape"},
            {lfo2Panel, 1, false, in(In::Lfo2Rate), "Rate"},
            {lfo2Panel, 1, true, out(Out::Lfo2), "Out"},
            {outPanel, 0, false, in(In::OutIn), "In"},
            {outPanel, 1, false, in(In::OutPan), "Pan"},  // S5.25
            {env1Panel, 0, false, in(In::Env1Gate), "Gate"},
            {env1Panel, 3, true, out(Out::Env1), "Out"},
            {env2Panel, 0, false, in(In::Env2Gate), "Gate"},
            {env2Panel, 3, true, out(Out::Env2), "Out"},
            {formantPanel, 0, false, in(In::FormantIn), "In"},
            {formantPanel, 1, false, in(In::FormantVowel), "Vowel"},
            {formantPanel, 2, false, in(In::FormantRes), "Res"},  // S5.29
            {formantPanel, 3, true, out(Out::Formant), "Out"},
            {mix2Panel, 0, false, in(In::Mix2In1), "In 1"},
            {mix2Panel, 2, false, in(In::Mix2In2), "In 2"},  // S5.26
            {mix2Panel, 4, false, in(In::Mix2In3), "In 3"},
            {mix2Panel, 6, false, in(In::Mix2In4), "In 4"},  // S5.40
            {mix2Panel, 7, true, out(Out::Mix2), "Out"},
        };
        for (int n = 0; n < lmw::dsp::numMvcas; ++n)
        {  // Spec S5.32: In | CV | Out sharing the one column
            const auto g = mvcaPanel[static_cast<std::size_t>(n)];
            ports.push_back({g, 0, false, in(lmw::dsp::mvcaIn(n)), "In"});
            ports.push_back({g, 0, false, in(lmw::dsp::mvcaCv(n)), "CV"});
            ports.push_back({g, 0, true, out(lmw::dsp::mvcaOut(n)), "Out"});
        }
        for (std::size_t k = 2; k < 4; ++k)
        {  // Spec S5.53
            const auto g = static_cast<std::size_t>(envGroups[k]);
            ports.push_back({g, 0, false, in(k == 2 ? In::Env3Gate : In::Env4Gate), "Gate"});
            ports.push_back({g, 3, true, out(k == 2 ? Out::Env3 : Out::Env4), "Out"});
        }
        ports.push_back({vca2Panel, 0, false, in(In::Vca2In), "In"});  // Spec S5.54
        ports.push_back({vca2Panel, 0, false, in(In::Vca2Cv), "CV"});
        ports.push_back({vca2Panel, 1, false, in(In::Vca2Mod), "Mod"});
        ports.push_back({vca2Panel, 2, false, in(In::Vca2Vel), "Vel"});
        ports.push_back({vca2Panel, 2, true, out(Out::Vca2), "Out"});
        ports.push_back({static_cast<std::size_t>(scopeGroup), 0, false, in(In::ScopeIn), "In"});     // Spec S6.32
        ports.push_back({static_cast<std::size_t>(seqGroup), 9, true, out(Out::SeqPitch), "Pitch"});  // Spec S5.35
        ports.push_back({static_cast<std::size_t>(seqGroup), 10, true, out(Out::SeqGate), "Gate"});
        ports.push_back({static_cast<std::size_t>(seqGroup), 11, true, out(Out::SeqAccent), "Accent"});
        ports.push_back({static_cast<std::size_t>(resGroup), 0, false, in(In::ResIn), "In"});  // Spec S5.38
        ports.push_back({static_cast<std::size_t>(resGroup), 8, true, out(Out::Res), "Out"});
        ports.push_back(
            {static_cast<std::size_t>(additiveGroup), 0, false, in(In::AdditivePitch), "Pitch"});  // Spec S5.44
        ports.push_back({static_cast<std::size_t>(additiveGroup), 0, false, in(In::AdditiveFm), "FM"});
        ports.push_back({static_cast<std::size_t>(additiveGroup), 1, false, in(In::AdditiveGate), "Gate"});
        ports.push_back(
            {static_cast<std::size_t>(additiveGroup), 2, false, in(In::AdditiveBright), "Bright"});  // S5.44 I
        ports.push_back({static_cast<std::size_t>(additiveGroup), 2, false, in(In::AdditiveMix), "Mix"});
        ports.push_back({static_cast<std::size_t>(additiveGroup), 3, true, out(Out::Additive), "Out"});
        ports.push_back({static_cast<std::size_t>(fm6Group), 0, false, in(In::Fm6Pitch), "Pitch"});  // Spec S5.50
        ports.push_back({static_cast<std::size_t>(fm6Group), 0, false, in(In::Fm6Fm), "FM"});
        ports.push_back({static_cast<std::size_t>(fm6Group), 1, false, in(In::Fm6Gate), "Gate"});
        ports.push_back({static_cast<std::size_t>(fm6Group), 1, false, in(In::Fm6Index), "Index"});
        ports.push_back({static_cast<std::size_t>(fm6Group), 2, true, out(Out::Fm6), "Out"});
        ports.push_back({static_cast<std::size_t>(seq2Group), 9, true, out(Out::Seq2Pitch), "Pitch"});  // Spec S5.36
        ports.push_back({static_cast<std::size_t>(seq2Group), 10, true, out(Out::Seq2Gate), "Gate"});
        ports.push_back({static_cast<std::size_t>(seq2Group), 11, true, out(Out::Seq2Accent), "Accent"});
        for (int n = 0; n < 3; ++n)
        {  // FM under FM, Pitch under Tune, Out last
            const auto g = vcoPanel[static_cast<std::size_t>(n)];
            ports.push_back({g, 0, false, in(lmw::dsp::vcoFmIn(n)), "FM"});
            ports.push_back({g, 1, false, in(lmw::dsp::vcoPmIn(n)), "PM"});  // Spec S5.20
            ports.push_back({g, 2, false, in(lmw::dsp::vcoPitchIn(n)), "Pitch"});
            ports.push_back({g, 3, false, in(lmw::dsp::vcoShapeIn(n)), "Shape"});  // Spec S5.28
            ports.push_back({g, 4, true, out(lmw::dsp::vcoOut(n)), "Out"});
            static constexpr const char* idx[3]{"Idx 1", "Idx 2", "Idx 3"};
            ports.push_back({static_cast<std::size_t>(operatorGroup), n + 1, false, in(lmw::dsp::vcoIndexIn(n)),
                             idx[n]});  // Spec S5.48
        }
        static constexpr const char* stepsNames[4]{"Pitch", "Gate", "Vel", "CV"};  // Spec S5.49 (108)
        for (int t = 0; t < lmw::dsp::stepsTracks; ++t)
        {
            for (int k = 0; k < lmw::dsp::stepsOutputs; ++k)
            {
                ports.push_back(
                    {static_cast<std::size_t>(stepsGroup), k, true, out(lmw::dsp::stepsOut(t, k)), stepsNames[k]});
            }
        }
        groupJacks.resize(groups.size());
        for (const auto& d : ports)
        {
            jacks.push_back(std::make_unique<Jack>(*this, d.output, d.port, d.name));
            jacks.back()->column = d.column;
            groupJacks[d.group].push_back(jacks.back().get());
            rackArea->addAndMakeVisible(*jacks.back());
        }
        // Spec S7.6: sockets of the Effects tab (SYNTH, COMB, REVERB, MAIN); shown with that tab.
        const std::vector<PortDef> effectPorts = {
            {0, 0, true, out(Out::OutOut), "Out"},
            // Inputs on the left, outputs on the right (user 2026-11-22).
            {1, 0, false, in(In::CombIn), "In"},
            {1, 4, true, out(Out::CombOut), "Out"},
            {2, 0, false, in(In::EnsembleIn), "In"},
            {2, 3, true, out(Out::EnsembleOut), "Out"},  // S7.11
            {3, 0, false, in(In::DelayIn), "In"},
            {3, 4, true, out(Out::DelayOut), "Out"},  // S7.8
            {4, 0, false, in(In::ReverbIn), "In"},
            {4, 5, true, out(Out::ReverbOut), "Out"},  // S7.15: 6 columns
            {5, 0, false, in(In::MainIn), "In"},
        };
        effectGroupJacks.resize(effectGroups.size());
        for (const auto& d : effectPorts)
        {
            jacks.push_back(std::make_unique<Jack>(*this, d.output, d.port, d.name));
            jacks.back()->column = d.column;
            effectGroupJacks[d.group].push_back(jacks.back().get());
            rackArea->addChildComponent(*jacks.back());
            effectComponents.push_back(jacks.back().get());
        }
    }

    // Spec S7, S6.7, S6.8: Synth / Effects / Matrix / Schematic / Notes tabs, patch name, Load / Save.
    ++openEditors;
    juce::LookAndFeel::setDefaultLookAndFeel(&defaultLook.get());
    // Spec S6.37 (user 2026-12-10): one choice box for the tabs (they are exclusive anyway); items added below,
    // once it is known whether there is an Assistant.
    tabBox.setTitle("Tab");
    tabBox.setTooltip(juce::String::fromUTF8(
        "The page shown: Synth (module panels and cables), Matrix (the patch as a pin matrix), "
        "Schematic (the synthesizer as a drawing), Effects (COMB, ENSEMBLE, DELAY, REVERB, their matrix and "
        "schematic), Drums (the drum machine), Steps (the step sequencer STEPS), Notes (free text saved with the patch), Assistant (ask an AI). "
        "Synth 2, Matrix 2, Schematic 2: the LAYER sound in the same pages, to edit it (what you hear stays the "
        "same; host automation then moves Synth 2) \xe2\x80\x94 greyed until Synth 2 has a sound (Sound routing \xe2\x80\xba "
        "Synth 2 \xe2\x80\xba Sound). Sound routing: Synth 1 and Synth 2 side by side, which keys play which. Ctrl+1 \xe2\x80\xa6 Ctrl+9, Ctrl+0 pick one; Ctrl+PageDown / Ctrl+PageUp the next / previous."));
    tabBox.onChange = [this]
    {
        if (const int id = tabBox.getSelectedId(); id > 0 && id - 1 != shownTab)
        {
            showTab(id - 1);
        }
    };
    drumsView = std::make_unique<DrumsView>(processor);
    addChildComponent(*drumsView);
    additiveView = std::make_unique<AdditiveView>(processor);  // Spec S5.44
    additiveView->refocus = [this](juce::Component::SafePointer<juce::Component> c)
    {
        restoreFocus(c);
    };  // S3.2
    drumsView->refocus = [this](juce::Component::SafePointer<juce::Component> c)
    {
        restoreFocus(c);
    };
    fm6View = std::make_unique<Fm6View>(processor);  // Spec S5.50 (Phase 110)
    fm6View->refocus = [this](juce::Component::SafePointer<juce::Component> c)
    {
        restoreFocus(c);
    };
    fm6View->gradient = [this]
    {
        return settings.panelGradient;  // Phase 120: the operators' Pitch, Level and ENV boxes as the panels
    };
    addChildComponent(*fm6View);
    stepsView = std::make_unique<StepsView>(processor);  // Spec S5.49 (Phase 102)
    stepsView->refocus = [this](juce::Component::SafePointer<juce::Component> c)
    {
        restoreFocus(c);
    };
    addChildComponent(*stepsView);
    addChildComponent(*additiveView);
    if (processor.wrapperType == juce::AudioProcessor::wrapperType_Standalone)
    {  // Spec S12.1: standalone only
        assistant = std::make_unique<AssistantView>(processor);
        addChildComponent(*assistant);
        assistant->configure = [this](lmw::assistant::Settings& a)
        {  // Spec S12.6, S12.7
            a.key = assistantKey();
            a.model = settings.assistantModel.empty() ? lmw::assistant::defaultModel : settings.assistantModel;
            a.effort = settings.assistantEffort.empty() ? "medium" : settings.assistantEffort;
            a.limit = settings.assistantLimit.value_or(2.0);
            std::vector<lmw::assistant::Price> changed;  // S12.7: price_<model> lines
            for (const auto& [model, text] : settings.assistantPrices)
            {
                if (auto p = lmw::assistant::parsePrice(model, text))
                {
                    changed.push_back(*p);
                }
            }
            a.prices = lmw::assistant::withPrices(changed);
        };
        assistant->openSettings = [this]
        {
            showAssistantSettings();
        };
        assistant->needsNotice = [this]
        {
            return !settings.assistantNoticeSeen;
        };  // S12.8
        assistant->noticeAccepted = [this]
        {
            settings.assistantNoticeSeen = true;
            saveConfig();
        };
        assistant->ready();
    }
    for (const int t : tabsHere())
    {
        tabBox.addItem(tabNames[static_cast<std::size_t>(t)], t + 1);  // S6.37
    }
    tabBox.setSelectedId(1, juce::dontSendNotification);
    addAndMakeVisible(tabBox);
    addChildComponent(editStrip);  // S6.38: shown while Synth 2 is edited
    editStrip.setVisible(true);    // S6.41: from the start (no jump); S6.50: on every tab
    updateStripText();
    routingView = std::make_unique<RoutingView>(*this);  // S6.39
    addChildComponent(*routingView);
    editStrip.setTitle("Editing Synth 2");
    // S6.37: a text box takes Ctrl+digits itself; the tab keys go to every text box's key listener first.
    std::function<void(juce::Component&)> listen = [&](juce::Component& c)
    {
        if (dynamic_cast<juce::TextEditor*>(&c) != nullptr)
        {
            c.addKeyListener(&tabKeys);
        }
        for (auto* child : c.getChildren())
        {
            listen(*child);
        }
    };
    listen(*this);
    patchLabel.setTooltip("Patch name (the file name when saved or loaded)");
    loadLabel.setJustificationType(juce::Justification::centred);  // Spec S6.28
    loadLabel.setTitle("Load");
    addAndMakeVisible(loadLabel);
    sessionButton.setTitle("Session");  // Spec S7.19 AI: standalone only (AM)
    sessionButton.setWantsKeyboardFocus(false);
    sessionButton.onRecord = [this]
    {
        if (sessionReplaying())
        {
            showSessionMenu();  // while replaying a click only opens the menu
        }
        else
        {
            sessionMenu(1);
        }
    };
    sessionButton.onMenu = [this]
    {
        showSessionMenu();
    };
    addChildComponent(sessionButton);
    addChildComponent(replayBar);
    replayCover.setTooltip("Replaying: Pause or Stop the replay (the bar above) to edit");
    addChildComponent(replayCover);
    processor.sessionViewText = [this]
    {
        return viewText();
    };
    processor.sessionApplyView = [this](const std::string& line)
    {
        applyView(line);
    };
    addAndMakeVisible(patchLabel);
    menuButton.setTooltip("About LMW-Synth, contrast, and more (Spec S6.11)");
    menuButton.onClick = [this]
    {
        showMainMenu();
    };
    addAndMakeVisible(menuButton);
    // Spec S6.14 (user 2026-11-24: "undo / redo should be directly available in the top menu"): two header
    // buttons left of Menu, greyed when there is nothing; the hover text names the step.
    undoButton.setButtonText(juce::String::fromUTF8("\xe2\x86\xb6 Undo"));
    redoButton.setButtonText(juce::String::fromUTF8("Redo \xe2\x86\xb7"));
    undoButton.onClick = [this]
    {
        undoStep();
        updateUndoButtons();
    };
    redoButton.onClick = [this]
    {
        redoStep();
        updateUndoButtons();
    };
    addAndMakeVisible(undoButton);
    addAndMakeVisible(redoButton);
    updateUndoButtons();
    loadButton.setTooltip("Load a patch file (parameters, cables, notes)");
    saveButton.setTooltip("Save parameters, cables and notes as a patch file");
    loadButton.onClick = [this]
    {
        loadPatch();
    };
    instrumentButton.setTooltip("Whole-instrument presets: a complete sound (all modules, voices, effects, cables).\n"
                                "Your notes and the schematic layout stay.");
    instrumentButton.onClick = [this]
    {
        showInstrumentMenu();
    };
    addAndMakeVisible(instrumentButton);
    saveButton.onClick = [this]
    {
        savePatch();
    };
    addAndMakeVisible(loadButton);
    addAndMakeVisible(saveButton);
    notesEditor.setMultiLine(true, true);
    notesEditor.setReturnKeyStartsNewLine(true);
    notesEditor.setTabKeyUsedAsCharacter(false);
    notesEditor.setScrollbarsShown(true);
    notesEditor.setTitle("Patch notes");
    notesEditor.setTextToShowWhenEmpty("Notes for this patch: they are saved with it.",
                                       kFg);  // again in applyContrast (S6.29)
    notesEditor.onTextChange = [this]
    {
        processor.setNotes(notesEditor.getText());
    };
    addChildComponent(notesEditor);
    rangeLine.setTitle("About this instrument");  // S7.21, B: range, origin, history, how played (read only)
    rangeLine.setMultiLine(true, true);
    rangeLine.setReadOnly(true);
    rangeLine.setScrollbarsShown(true);
    rangeLine.setCaretVisible(false);
    addChildComponent(rangeLine);
    // Spec S6.8: the Matrix tab edits the same patch as the cables (through connect(), which reports
    // an input that is full).
    matrix = std::make_unique<MatrixView>(
        [this]() -> const lmw::dsp::Patch&
        {
            return processor.currentPatch();
        },
        [this](int in, int out, float level)
        {
            return connect(in, out, level);
        });
    matrix->setPalette(palette);  // unit colours in the headers (S6.9)
    matrix->onLevelDrag = [this](bool started)
    {  // Spec S6.14: a level drag is one step
        if (started)
        {
            processor.beginStep("cable level");
        }
        else
        {
            processor.endStep();
        }
    };
    // Spec S6.48: collapsed groups — "Collapse unused" by the units' use (S6.33), the set kept in config.ini.
    matrix->unitUse = [this](std::string_view unit)
    {
        return shownUse.unit(unit);
    };
    matrix->onCollapsedChange = [this](const std::set<std::string>& s)
    {
        settings.matrixCollapsed = lmw::ui::matrix::text(s);
        saveConfig();
    };
    addChildComponent(*matrix);
    // Spec S6.25: the effects' inputs and outputs in their own small matrix on the Effects tab (in the effects order).
    fxMatrix = std::make_unique<MatrixView>(
        [this]() -> const lmw::dsp::Patch&
        {
            return processor.currentPatch();
        },
        [this](int in, int out, float level)
        {
            return connect(in, out, level);
        });
    fxMatrix->setPorts(MatrixView::effectInputs(shownEffectOrder), MatrixView::effectOutputs(shownEffectOrder));
    fxMatrix->setTitle("Effects matrix");
    fxMatrix->groupsCollapse = false;  // S6.48 E: the small effects matrix stays whole
    fxMatrix->setPalette(palette);
    fxMatrix->onLevelDrag = matrix->onLevelDrag;
    rackArea->addChildComponent(*fxMatrix);
    effectComponents.push_back(fxMatrix.get());
    scopeView = std::make_unique<ScopeView>(
        processor.scopeBuffer(),  // Spec S6.32
        [this]
        {
            const double sr = processor.getSampleRate();
            return sr > 0.0 ? sr : 48000.0;
        },
        [this]
        {
            const auto i = juce::roundToInt(processor.state().getRawParameterValue(P::scopeTime)->load());
            return lmw::dsp::scopeTimes[static_cast<std::size_t>(
                std::clamp(i, 0, static_cast<int>(lmw::dsp::scopeTimes.size()) - 1))];
        },
        [this]
        {
            return processor.currentPatch().isPatched(lmw::dsp::In::ScopeIn);
        },
        [this]
        {
            return settings.scope;
        });
    rackArea->addAndMakeVisible(*scopeView);
    scopeOnButton.setColour(juce::ToggleButton::textColourId, kFg);
    scopeOnButton.setColour(juce::ToggleButton::tickColourId, kFg);
    scopeOnButton.setToggleState(settings.scope, juce::dontSendNotification);
    scopeOnButton.setTooltip(
        "Scope on: shows the signal at In. For learning and finding out; switch it off while playing "
        "(it costs a little CPU). Also Menu > Scope.");
    scopeOnButton.onClick = [this]
    {
        setScope(scopeOnButton.getToggleState());
    };
    rackArea->addAndMakeVisible(scopeOnButton);
    processor.setScopeOn(settings.scope);
    rackArea->addAndMakeVisible(outLamp);   // Spec S5.31: the limiter lamps (OUT on the Synth tab,
    rackArea->addAndMakeVisible(mainLamp);  // MAIN on the Effects tab)
    effectComponents.push_back(&mainLamp);
    schematic = std::make_unique<SchematicView>(
        [this]() -> const lmw::dsp::Patch&
        {
            return processor.currentPatch();
        },
        [this]
        {  // VCF Key faders (key-tracking links), LFO Delays (S5.24)
            auto& s = processor.state();
            // S6.36: the sequencer links while they play (target + 1; SEQ 2 chained plays by SEQ's target)
            const bool run = processor.seqRunning(), chained = run && processor.seq2Chained();
            auto target = [&](const char* id)
            {
                return 1.0f + std::round(s.getRawParameterValue(id)->load());
            };
            const bool seq2 = run && !chained && s.getRawParameterValue(lmw::param::seq2On)->load() >= 0.5f;
            return std::array<float, 7>{s.getRawParameterValue(lmw::param::vcfKey[0])->load(),
                                        s.getRawParameterValue(lmw::param::vcfKey[1])->load(),
                                        s.getRawParameterValue(lmw::param::lfoDelay)->load(),
                                        s.getRawParameterValue(lmw::param::lfo2Delay)->load(),
                                        run ? target(lmw::param::seqTarget) : 0.0f,
                                        seq2 ? target(lmw::param::seq2Target) : 0.0f,
                                        chained ? 1.0f : 0.0f};
        },
        [this](int in, int out, float level)
        {
            return connect(in, out, level);
        },  // Phase 12b: editing
        [this](bool output, int port, juce::Rectangle<int> area)
        {
            showPortMenu(output, port, area);
        });
    // Spec S6.31: the same view for the effects page, on the Effects tab.
    fxSchematic = std::make_unique<SchematicView>(
        [this]() -> const lmw::dsp::Patch&
        {
            return processor.currentPatch();
        },
        []
        {
            return std::array<float, 7>{};
        },
        [this](int in, int out, float level)
        {
            return connect(in, out, level);
        },
        [this](bool output, int port, juce::Rectangle<int> area)
        {
            showPortMenu(output, port, area);
        });
    fxSchematic->setPage(lmw::ui::schematic::Page::Effects);
    schematic->effectNames = [this]
    {  // S6.31: the EFFECTS block's text, in the effects order
        std::vector<juce::String> v;
        for (const int e : lmw::dsp::effectOrder(shownEffectOrder))
        {
            const auto n = lmw::dsp::effectNames[static_cast<std::size_t>(e)];
            v.push_back(juce::String(n.data(), n.size()).toUpperCase());
        }
        return v;
    };
    schematic->effectsNote = [this]
    {
        juce::String order, passing;
        for (const int e : lmw::dsp::effectOrder(shownEffectOrder))
        {
            const auto n = lmw::dsp::effectNames[static_cast<std::size_t>(e)];
            const auto name = juce::String(n.data(), n.size()).toUpperCase();
            order += name + juce::String::fromUTF8(" \xe2\x86\x92 ");
            if (shownUse.unit(n) == lmw::dsp::Use::Passing)
            {
                passing += (passing.isEmpty() ? "" : ", ") + name;
            }
        }
        return "out.out " + juce::String::fromUTF8("\xe2\x86\x92 ") + order + "MAIN (what is heard)" +
               (passing.isEmpty() ? juce::String() : "\nAt Mix 0 (pass the sound unchanged): " + passing);
    };
    schematic->onBlockPanel = [this](const juce::String& block)
    {  // Spec S6.35
        const auto title = lmw::ui::schematic::panelOfBlock(block.toStdString());
        if (!title.empty())
        {
            openPanelPopup(juce::String::fromUTF8(title.c_str()));
        }
    };
    schematic->onOpenSteps = [this](int track)
    {
        openStepsTab(track);
    };  // S5.49 (108)
    schematic->onOpenEffects = [this]
    {
        showTab(1);
        scrollIntoView(*fxSchematic);  // S6.31: below the effect panels
    };
    fxSchematic->onOpenSynth = [this]
    {
        showTab(4);
    };  // S6.47: the synth Schematic
    for (auto* view : {schematic.get(), fxSchematic.get()})
    {
        view->setPalette(palette);
        view->setRings(settings.socketRings);          // Spec S6.20
        view->setLayout(processor.schematicLayout());  // Phase 12c: moved symbols, saved with the state
        view->onLayoutChange = [this, view](const juce::String& text)
        {
            schematicLayoutChanged(text, view->page());
        };
    }
    schematicView.setViewedComponent(schematic.get(), false);  // Spec S6.22
    for (auto* v : {&schematicView})
    {
        v->setScrollBarThickness(10);
        for (auto* bar : {&v->getVerticalScrollBar(), &v->getHorizontalScrollBar()})
        {
            bar->setColour(juce::ScrollBar::thumbColourId, kFg);
            bar->setColour(juce::ScrollBar::trackColourId, kBg);
        }
    }
    schematic->onSizeChange = [this]
    {
        layoutSchematic();
    };
    fxSchematic->onSizeChange = [this]
    {
        resized();
    };  // S6.31: part of the Effects tab's rack surface
    rackArea->addChildComponent(*fxSchematic);
    effectComponents.push_back(fxSchematic.get());
    updateUse(true);  // Spec S6.26: before the first paint
    if (settings.matrixCollapsed)
    {
        matrix->setCollapsed(lmw::ui::matrix::parse(*settings.matrixCollapsed));  // S6.48
    }
    else
    {  // never chosen: the unused groups, not saved yet
        const auto save = std::exchange(matrix->onCollapsedChange, nullptr);
        matrix->collapseUnused();
        matrix->onCollapsedChange = save;
    }
    addChildComponent(schematicView);
    for (auto* c : effectComponents)
    {
        c->setVisible(false);  // Effects tab not shown at start
    }

    // Spec S6.46: Effects and Sound routing beside the tab box (the most used pages after Synth).
    effectsTabButton.setTooltip("Show the Effects tab (COMB, ENSEMBLE, DELAY, REVERB); click again to go back");
    routingTabButton.setTooltip("Show Sound routing (Synth 1 and Synth 2, layer / split); click again to go back");
    effectsTabButton.onClick = [this]
    {
        quickTab(1);
    };
    routingTabButton.onClick = [this]
    {
        quickTab(10);
    };
    addAndMakeVisible(effectsTabButton);
    addAndMakeVisible(routingTabButton);

    // Spec S6.34 (S6.4: a Compact toggle): the View box, remembered in the saved state and the config file.
    for (const auto v : lmw::ui::viewSizes)
    {
        viewBox.addItem(lmw::ui::viewSizeLabel(v), static_cast<int>(v) + 1);
    }
    viewBox.setTooltip("View size. Large: everything 25 % larger (on a small screen the rack scrolls: drag the empty "
                       "space). Normal. Compact H: narrower columns. Compact V: shorter rows. Compact: both.");
    viewBox.setTitle("View size");
    viewBox.onChange = [this]
    {
        const auto v = static_cast<lmw::ui::ViewSize>(std::clamp(viewBox.getSelectedId() - 1, 0, 4));
        if (v == viewSize)
        {
            return;
        }
        processor.state().state.setProperty(kViewProp, static_cast<int>(v), nullptr);
        processor.state().state.removeProperty(kCompactProp, nullptr);
        settings.compact = v;  // default for new windows (config file)
        saveConfig();
        setViewSize(v);
    };
    addAndMakeVisible(viewBox);

    keyboard.setWantsKeyboardFocus(true);  // QWERTY keys play notes (Spec S3.2)
    // Spec S3.2, S6.1 (user 2026-11-13): scientific pitch names (MIDI 60 = C4, JUCE's default is C3),
    // the QWERTY 'a' plays C4 = MIDI 60 (JUCE's default octave 6 played MIDI 72), and the on-screen keys
    // are the piano range A0-C8 (MIDI 21-108); MIDI from a controller still plays all 128 notes.
    keyboard.setOctaveForMiddleC(4);
    keyboard.setKeyPressBaseOctave(5);
    keyboard.setAvailableRange(21, 108);
    addAndMakeVisible(keyboard);
    // Spec S6.12: hide / show the keyboard (also Menu and Ctrl+K); computer keys and MIDI keep playing.
    keyboardButton.setTooltip("Hide or show the on-screen keyboard (Ctrl+K). The computer keys keep playing.");
    keyboardButton.onClick = [this]
    {
        setKeyboardShown(!keyboardShown);
    };
    addAndMakeVisible(keyboardButton);
    setWantsKeyboardFocus(true);  // the computer keys when the keyboard is hidden

    // Child widgets (e.g. slider value boxes) take their colours when created, before they had this
    // look-and-feel; re-send it so every child uses the black-on-white theme (Spec S6.2).
    sendLookAndFeelChange();

    // A saved state's view wins; a new window starts with the config file's default.
    // Spec S6.34: uiView 0..4; a state from before keeps its Compact bool (uiCompact) as Compact / Normal.
    const auto& st = processor.state().state;
    const auto view =
        st.hasProperty(kViewProp) ? lmw::ui::viewSizeFromState(st.getProperty(kViewProp))
        : st.hasProperty(kCompactProp)
            ? (static_cast<bool>(st.getProperty(kCompactProp)) ? lmw::ui::ViewSize::Compact : lmw::ui::ViewSize::Normal)
            : settings.compact.value_or(lmw::ui::ViewSize::Normal);
    viewBox.setSelectedId(static_cast<int>(view) + 1, juce::dontSendNotification);
    panelGap = settings.gap;
    keyboardShown = processor.state().state.getProperty(kKeyboardProp, settings.keyboard.value_or(true));
    keyboard.setVisible(keyboardShown);
    keyboardButton.setButtonText(
        juce::String::fromUTF8(keyboardShown ? "\xe2\x96\xbe keyboard" : "\xe2\x96\xb4 keyboard"));
    // Spec S6.16: resizable (the standalone window by its edges, a DAW's window by the corner), never below
    // the size the rack needs.
    setResizable(true, !standalone());
    setViewSize(view);  // sets the window size

    cables = std::make_unique<CableLayer>(*this);  // last child of the rack: drawn above the panels
    rackArea->addAndMakeVisible(*cables);
    cables->setBounds(rackArea->getLocalBounds());
    shownPatchVersion = p.patchVersion();
    if (!standalone())
    {  // Spec S6.49: the first size with the panels as they are shown, SEQ, SEQ 2, PLAYER and SINES folded
        updateSeqCollapse();
        updateSize(true);
    }
    sizeReady = true;

    refreshPatchInfo();  // patch name and notes from the saved state
    p.resetKeyboardDisplay();
    updatePresetLabels();  // Spec S7.5: the title-bar preset labels from the start
    startTimerHz(30);      // show external MIDI notes on the keyboard
    juce::MessageManager::callAsync(
        [safe = juce::Component::SafePointer<juce::Component>(&keyboard)]
        {
            if (safe != nullptr && safe->isShowing())
            {
                safe->grabKeyboardFocus();
            }
        });
    juce::MessageManager::callAsync([safe = juce::Component::SafePointer<LMWSynthEditor>(this)]
                                    {  // Spec S5.45
                                        if (safe != nullptr)
                                        {
                                            safe->askRecovery();
                                        }
                                    });
}

// Spec S6.33: Hide unused. The hidden set follows the unit use (S6.26) — a panel or block without effect, except
// KEYS and OUT; SCOPE while nothing is patched to it — and changes only while no mouse button is down (choice E a).
void LMWSynthEditor::setHideUnused(bool on)
{
    if (on == hideUnused)
    {
        return;
    }
    hideUnused = on;
    if (on)
    {
        cancelDrag();
        updateHidden(true);
    }
    else
    {
        hiddenGroup.clear();
        hiddenBlock.clear();
        if (schematic)
        {
            schematic->setHidden({});
        }
        hiddenCount = 0;
        resized();
        showGroups();
        rackArea->repaint();
    }
}

void LMWSynthEditor::updateHidden(bool force)
{
    namespace sc = lmw::ui::schematic;
    if (!force && juce::ModifierKeys::currentModifiers.isAnyMouseButtonDown())
    {
        return;  // a fader being dragged
    }
    const bool scopeCable = processor.currentPatch().isPatched(lmw::dsp::In::ScopeIn);
    const auto hidden = [&](std::string_view unit)
    {
        if (unit == "keys" || unit == "out" || unit == "seq")
        {
            return false;  // S5.35: SEQ plays without cables
        }
        if (unit == "seq2")
        {
            return processor.state().getRawParameterValue(lmw::param::seq2On)->load() < 0.5f;  // S5.36: while off
        }
        if (unit == "scope")
        {
            return !scopeCable;
        }
        return shownUse.unit(unit) == lmw::dsp::Use::Unused;
    };
    std::vector<bool> g(groups.size()), b(sc::blocks().size());
    juce::StringArray names;
    // Spec S5.34: SINES has no sockets: it has an effect while a VCO in use is set to the wave Sines.
    const auto sinesUsed = [&]
    {
        for (std::size_t n = 0; n < 3; ++n)
        {
            if (juce::roundToInt(processor.state().getRawParameterValue(lmw::param::vcoWave[n])->load()) ==
                    static_cast<int>(lmw::dsp::Waveform::Sines) &&
                shownUse.unit("vco" + std::to_string(n + 1)) != lmw::dsp::Use::Unused)
            {
                return true;
            }
        }
        return false;
    }();
    const bool operatorUsed = operatorInUse();  // Spec S5.48
    for (std::size_t i = 0; i < groups.size(); ++i)
    {
        if ((g[i] = static_cast<int>(i) == sinesGroup      ? !sinesUsed
                    : static_cast<int>(i) == operatorGroup ? !operatorUsed
                                                           : hidden(panelUnit(groupJacks[i]))))
        {
            names.add(groups[i].title);
        }
    }
    for (std::size_t i = 0; i < b.size(); ++i)
    {
        const auto& blk = sc::blocks()[i];
        if (blk.page != sc::Page::Synth)
        {
            continue;
        }
        const std::string_view unit = !blk.outputs.empty()  ? lmw::dsp::moduleUnit(blk.outputs.front())
                                      : !blk.inputs.empty() ? lmw::dsp::portUnit(blk.inputs.front())
                                                            : std::string_view("keys");
        b[i] = hidden(unit);
    }
    if (!force && g == hiddenGroup && b == hiddenBlock)
    {
        return;
    }
    hiddenGroup = std::move(g);
    hiddenBlock = std::move(b);
    if (schematic)
    {
        schematic->setHidden(hiddenBlock);
    }
    if (panelPopup && groupHidden(static_cast<std::size_t>(panelPopup->group)))
    {
        closePanelPopup();  // Spec S6.35 (choice F a)
    }
    hiddenCount = names.size();
    resized();
    showGroups();
    rackArea->repaint();
}

std::vector<juce::Component*> LMWSynthEditor::groupComponents(std::size_t i)
{
    std::vector<juce::Component*> c{headers[i].get()};
    for (const auto& item : groups[i].shown())
    {  // S5.43: the components of the page shown
        if (item.fader)
        {
            c.push_back(&item.fader->slider);
            c.push_back(&item.fader->label);
            c.push_back(&item.fader->tag);
        }
        for (auto* ch : {item.choice, item.choice2, item.choice3})
        {
            if (ch)
            {
                c.push_back(&ch->box);
                c.push_back(&ch->label);
            }
        }
        if (item.custom)
        {
            c.push_back(item.custom);
        }
    }
    for (auto* j : groupJacks[i])
    {
        c.push_back(j);
    }
    if (const int g = static_cast<int>(i); g == seqGroup || g == seq2Group)
    {  // Spec S5.35, S5.36: the steps
        const auto qi = static_cast<std::size_t>(g == seq2Group ? 1 : 0);
        for (auto* f : seqNoteFaders[qi])
        {
            if (f)
            {
                c.push_back(&f->slider);
                c.push_back(&f->label);
                c.push_back(&f->tag);
            }
        }
        for (auto& b : seqGateButtons[qi])
        {
            c.push_back(b.get());
        }
        for (auto& b : seqAccentButtons[qi])
        {
            c.push_back(b.get());
        }
        if (qi == 0)
        {
            c.push_back(&seqRunButton);
        }
    }
    if (static_cast<int>(i) == playerGroup)
    {  // Spec S5.37
        c.push_back(&playerInfo);
        c.push_back(&playerLoadButton);
        c.push_back(&playerPlayButton);
        c.push_back(&playerRecButton);
        c.push_back(&playerSaveButton);
        c.push_back(&playerQuantiseButton);  // S5.45
        if (playerBar)
        {
            c.push_back(playerBar.get());
        }
    }
    if (static_cast<int>(i) == outGroup)
    {
        c.push_back(&outLamp);
    }
    if (static_cast<int>(i) == scopeGroup && scopeView)
    {
        c.push_back(scopeView.get());
        c.push_back(&scopeOnButton);
    }
    return c;
}

void LMWSynthEditor::showGroups()
{
    for (const auto& grp : groups)  // S5.43: pages not shown
    {
        for (std::size_t q = 0; q < 3; ++q)
        {
            const auto& page = q == 0 ? grp.items : grp.morePages[q - 1];
            if (&page == &grp.shown() || (q > 0 && page.empty()))
            {
                continue;
            }
            for (const auto& item : page)
            {
                if (item.fader)
                {
                    item.fader->slider.setVisible(false);
                    item.fader->label.setVisible(false);
                    item.fader->tag.setVisible(false);
                }
                if (item.custom)
                {
                    item.custom->setVisible(false);
                }
            }
        }
    }
    for (std::size_t i = 0; i < groups.size(); ++i)
    {
        const bool show = currentTab == 0 && !groupHidden(i);
        juce::Component* keep = nullptr;  // Spec S5.36: a collapsed sequencer keeps Run / On
        if (groups[i].collapsed && static_cast<int>(i) == sinesGroup)
        {
            keep = nullptr;  // S5.42: only the title
        }
        else if (groups[i].collapsed)
        {
            keep = static_cast<int>(i) == seqGroup      ? static_cast<juce::Component*>(&seqRunButton)
                   : static_cast<int>(i) == playerGroup ? static_cast<juce::Component*>(&playerLoadButton)
                                                        : &groups[i].items.back().choice->box;
        }
        for (auto* c : groupComponents(i))
        {
            c->setVisible(show && (!groups[i].collapsed || c == keep || c == headers[i].get()));
        }
    }
    if (sinesLinkChoice != nullptr && sinesShown == 0)
    {
        sinesLinkChoice->box.setVisible(false);  // S5.42 (108-G): VCO 1 has no Own / As VCO 1
    }
    if (cables)
    {
        cables->repaint();
    }
}

// Spec S6.32: the oscilloscope on or off — Menu > Scope, its On box, 9P /view; kept in the config file.
void LMWSynthEditor::setScope(bool on)
{
    settings.scope = on;
    saveConfig();
    processor.setScopeOn(on);
    scopeOnButton.setToggleState(on, juce::dontSendNotification);
    if (scopeView)
    {
        scopeView->update();
    }
    if (panelPopup)
    {
        panelPopup->scopeChanged();  // Spec S6.35
    }
}

LMWSynthEditor::~LMWSynthEditor()
{
    stopTimer();
    processor.sessionViewText = nullptr;  // Spec S7.19
    processor.sessionApplyView = nullptr;
    if (processor.editingLayer())
    {  // Spec S6.38 (choice J a): the plugin keeps the true order
        juce::String error;
        const LMWSynthProcessor::ScopedStep step(processor, "Back to Synth 1");
        processor.setEditingLayer(false, error);
    }
    processor.setScopeOn(false);               // Spec S6.32: nothing written while no editor shows it
    juce::PopupMenu::dismissAllActiveMenus();  // their level rows point at menuNoteKeys (S3.2)
    juce::Desktop::getInstance().removeFocusChangeListener(this);
    if (auto* w = colourWindow.getComponent())
    {
        w->setLookAndFeel(nullptr);
        delete w;
    }  // uses our look-and-feel
    for (auto* w : {assistantWindow.getComponent(), lessonWindow.getComponent(), changesWindow.getComponent(),
                    termsWindow.getComponent()})
    {
        if (w != nullptr)
        {
            w->setLookAndFeel(nullptr);
            delete w;
        }
    }
    chooser.reset();
    setLookAndFeel(nullptr);
    if (--openEditors == 0 && &juce::LookAndFeel::getDefaultLookAndFeel() == &defaultLook.get())
    {
        juce::LookAndFeel::setDefaultLookAndFeel(nullptr);  // the last LMW editor is closing
    }
}

// Spec S6.14: the header's Undo / Redo follow the history (also changes made over 9P or by the Assistant).
void LMWSynthEditor::updateUndoButtons()
{
    const auto& h = processor.steps();
    undoButton.setEnabled(h.canUndo());
    redoButton.setEnabled(h.canRedo());
    const auto key = [](bool shift)
    {
        return juce::KeyPress('z',
                              juce::ModifierKeys::commandModifier | (shift ? juce::ModifierKeys::shiftModifier : 0), 0)
            .getTextDescription();
    };
    undoButton.setTooltip(h.canUndo() ? "Undo " + juce::String::fromUTF8(h.undoName().c_str()) + " (" + key(false) + ")"
                                      : juce::String("Nothing to undo"));
    redoButton.setTooltip(h.canRedo() ? "Redo " + juce::String::fromUTF8(h.redoName().c_str()) + " (" + key(true) + ")"
                                      : juce::String("Nothing to redo"));
}

// Spec S5.31: "limit" and a dot, in the text colour: filled while lit, an outline otherwise.
void LMWSynthEditor::LimitLamp::paint(juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    const float d = std::min(b.getHeight() - 4.0f, 11.0f);
    auto dot = b.removeFromRight(d + 2.0f).withSizeKeepingCentre(d, d);
    g.setColour(lmw::app::kFg);
    g.setFont(lmw::app::smallFont(std::max(9.0f, b.getHeight() * 0.55f)));
    g.drawText("limit", b.reduced(1.0f, 0.0f), juce::Justification::centredRight, false);
    if (lit)
    {
        g.fillEllipse(dot);
    }
    else
    {
        g.drawEllipse(dot.reduced(0.75f), 1.5f);
    }
}

void LMWSynthEditor::timerCallback()
{
    processor.updateKeyboardFromMidiInput();
    if (scopeView)
    {
        scopeView->update();  // Spec S6.32: restarts after the window is shown again
    }
    if (hideUnused)
    {
        updateHidden();  // Spec S6.33
    }
    syncSynth2();  // Spec S6.38
    if (routingView != nullptr && routingView->isVisible())
    {
        routingView->refresh();  // Spec S6.39
    }
    if (editStrip.isVisible())
    {
        updateStripText();  // Spec S6.41: a new patch name
    }
    updateSeqCollapse();  // Spec S5.36
    if (stepsPanel.isShowing())
    {  // Spec S5.49 (108): Run / Stop, the tracks playing
        std::array<bool, 4> on{};
        for (int t = 0; t < 4; ++t)
        {
            on[static_cast<std::size_t>(t)] =
                processor.stepsPlaying() && processor.stepsStep(t) >= 0 &&
                processor.state().getRawParameterValue(lmw::param::stepsMute[static_cast<std::size_t>(t)])->load() <
                    0.5f;
        }
        stepsPanel.show(processor.stepsRunning() || processor.stepsPlaying(), on);
    }
    for (auto& d : envDrawings)
    {
        if (d && d->isShowing())
        {
            d->update();  // Spec S5.43
        }
    }
    {  // Spec S5.35: the buttons follow the parameters; the step lit
        for (int q = 0; q < 2; ++q)
        {
            const auto qi = static_cast<std::size_t>(q);
            for (auto& b : seqGateButtons[qi])
            {
                b->refresh();
            }
            for (auto& b : seqAccentButtons[qi])
            {
                b->refresh();
            }
            const int step = processor.seqStep(q);
            if (step != shownSeqStep[qi])
            {
                shownSeqStep[qi] = step;
                for (std::size_t k = 0; k < seqGateButtons[qi].size(); ++k)
                {
                    seqGateButtons[qi][k]->setToggleState(static_cast<int>(k) == step, juce::dontSendNotification);
                }
            }
        }
        {  // Spec S5.37: the PLAYER's info, button and bar
            if (processor.playerVersion() != shownPlayerVersion)
            {
                shownPlayerVersion = processor.playerVersion();
                const auto* s = processor.playerSong();
                juce::String t;
                if (s == nullptr)
                {
                    t = processor.playerFilePath().isNotEmpty()
                            ? "Not found: " + juce::File(processor.playerFilePath()).getFileName()
                            : juce::String("No MIDI file");
                }
                else
                {
                    const int voices =
                        juce::roundToInt(processor.state().getRawParameterValue(lmw::param::voices)->load());
                    t << processor.playerName() << "\n"
                      << juce::String(static_cast<int>(s->length) / 60) << ":"
                      << juce::String(static_cast<int>(s->length) % 60).paddedLeft('0', 2) << ", " << s->tracks
                      << (s->tracks == 1 ? " track, " : " tracks, ") << s->notes << " notes\nUp to " << s->maxAtOnce
                      << " at once"
                      << (s->maxAtOnce > voices ? " (more than the " + juce::String(voices) + " voices)"
                                                : juce::String());
                }
                playerInfo.setText(t, juce::dontSendNotification);
            }
            const bool recording = processor.recordState() != LMWSynthProcessor::RecState::Off;  // S5.45
            const auto playText = processor.playerPlaying() || recording ? juce::String("Stop") : juce::String("Play");
            if (playerPlayButton.getButtonText() != playText)
            {
                playerPlayButton.setButtonText(playText);
            }
            playerPlayButton.setEnabled(processor.playerSong() != nullptr || recording);
            const auto recText = recording ? juce::String("Stop rec") : juce::String("Rec");
            if (playerRecButton.getButtonText() != recText)
            {
                playerRecButton.setButtonText(recText);
            }
            playerSaveButton.setEnabled(processor.playerSong() != nullptr && !recording);
            playerQuantiseButton.setEnabled(processor.playerSong() != nullptr && !recording);
            if (playerBar && playerBar->isShowing())
            {
                playerBar->repaint();
            }
        }
        const auto runText = processor.seqRunning() ? juce::String("Stop") : juce::String("Run");
        if (seqRunButton.getButtonText() != runText)
        {
            seqRunButton.setButtonText(runText);
        }
    }
    if (operatorVcoChoice != nullptr)
    {  // Spec S5.48: only VCOs set to Op FM (VCO 1 when none)
        std::array<bool, 3> on{};
        bool any = false;
        for (std::size_t n = 0; n < 3; ++n)
        {
            any |= on[n] = juce::roundToInt(processor.state().getRawParameterValue(lmw::param::vcoWave[n])->load()) ==
                           static_cast<int>(lmw::dsp::Waveform::OpFm);
        }
        if (any && !on[static_cast<std::size_t>(operatorShown)])
        {
            for (int n = 0; n < 3; ++n)
            {
                if (on[static_cast<std::size_t>(n)])
                {
                    showOperator(n);
                    break;
                }
            }
        }
        for (int n = 0; n < 3; ++n)
        {
            operatorVcoChoice->box.setItemEnabled(n + 1, on[static_cast<std::size_t>(n)] || (!any && n == 0));
        }
    }
    if (sinesSource() != sinesBound)
    {
        showSinesBank(sinesShown);  // S5.42: Same as VCO 1 switched (or undo / 9P)
    }
    if (sinesVcoChoice != nullptr)
    {  // S5.42: only VCOs set to Sines can be chosen (VCO 1 when none)
        std::array<bool, 3> on{};
        bool any = false;
        for (std::size_t n = 0; n < 3; ++n)
        {
            any |= on[n] = juce::roundToInt(processor.state().getRawParameterValue(lmw::param::vcoWave[n])->load()) ==
                           static_cast<int>(lmw::dsp::Waveform::Sines);
        }
        if (any && !on[static_cast<std::size_t>(sinesShown)])  // the shown VCO is not Sines: the first that is
        {
            for (int n = 0; n < 3; ++n)
            {
                if (on[static_cast<std::size_t>(n)])
                {
                    showSinesBank(n);
                    break;
                }
            }
        }
        for (int n = 0; n < 3; ++n)
        {
            sinesVcoChoice->box.setItemEnabled(n + 1, on[static_cast<std::size_t>(n)] || (!any && n == 0));
        }
    }
    if (const int set = std::clamp(
            juce::roundToInt(processor.state()
                                 .getRawParameterValue(lmw::param::sinesSetOf[static_cast<std::size_t>(sinesSource())])
                                 ->load()),
            0, 3);
        set != shownSinesSet)
    {  // Spec S5.34: the SINES faders named by the set
        shownSinesSet = set;
        for (std::size_t k = 0; k < sinesFaders.size(); ++k)
        {
            if (sinesFaders[k] != nullptr)
            {
                sinesFaders[k]->label.setText(
                    set == 0 ? juce::String(lmw::dsp::organFootages[k])
                             : juce::String(lmw::dsp::sinesRatios[static_cast<std::size_t>(set)][k], 2)
                                       .trimCharactersAtEnd("0")
                                       .trimCharactersAtEnd(".") +
                                   "x",
                    juce::dontSendNotification);
            }
        }
    }
    if (processor.layerVersion() != shownLayerVersion)
    {  // Spec S5.33: the layer's name in its title
        shownLayerVersion = processor.layerVersion();
        if (currentTab == 1)
        {
            rackArea->repaint();
        }
    }
    {  // Spec S5.33: the split key on the keyboard
        const auto mode = processor.layerMode();
        keyboard.setSplitKey(processor.layerSound() &&
                                     (mode == lmw::dsp::LayerMode::SplitLow || mode == lmw::dsp::LayerMode::SplitHigh)
                                 ? processor.layerSplitNote()
                                 : -1);
    }
    // Spec S3.2 (user 2026-11-29: also the header menus, e.g. while choosing a preset): every open menu window (JUCE
    // names them "menu"; a submenu is one too) passes the computer keys it does not use to the keyboard. Socket menus
    // attach it themselves at once (their level rows); the others here, within 1/30 s of opening.
    if (auto* modal = juce::ModalComponentManager::getInstanceWithoutCreating())
    {
        for (int i = 0; i < modal->getNumModalComponents(); ++i)
        {
            if (auto* c = modal->getModalComponent(i); c != nullptr && c->isOnDesktop() && c->getName() == "menu")
            {
                c->addKeyListener(&menuNoteKeys);  // once: JUCE keeps each listener only once
            }
        }
    }
    // Spec S6.24: the wheels follow MIDI (and 9P) while they are not being dragged.
    if (!bendWheel.isMouseButtonDown())
    {
        bendWheel.setValue(processor.pitchBend(), juce::dontSendNotification);
    }
    if (!modWheelCtl.isMouseButtonDown())
    {
        modWheelCtl.setValue(processor.modWheel(), juce::dontSendNotification);
    }
    keyboard.followHeldKeys();  // Spec S3.2: held computer keys across focus changes
    updateUse();                // Spec S6.26
    {                           // Spec S5.31: the limiter lamps
        const auto o = processor.outLamp(), mn = processor.mainLamp();
        outLamp.show(o.lit, o.db);
        mainLamp.show(mn.lit, mn.db);
    }
    if (const int o = processor.effectOrder(); o != shownEffectOrder)
    {  // Spec S7.14: moved here, over 9P, undo, a patch
        shownEffectOrder = o;
        resized();
        repaint();
    }
    if (processor.patchFileVersion() != shownPatchFile ||
        (!notesEditor.hasKeyboardFocus(true) &&
         notesEditor.getText() != processor.notes()))  // patch loaded, or state restored by the host
    {
        refreshPatchInfo();
    }
    if (schematic)
    {
        schematic->poll(processor.schematicLayout());  // Key faders; layout from a loaded patch
    }
    if (fxSchematic)
    {
        fxSchematic->poll(processor.schematicLayout());  // S6.31
    }
    pollRackLayout();  // Spec S7.19 U
    if (const auto now = scaleShown(); now != shownScale)
    {  // Spec S5.55
        shownScale = now;
        scaleButton->repaint();
        if (panelPopup)
        {
            panelPopup->repaint();
        }
    }
    if (++presetLabelTick >= 8)
    {
        presetLabelTick = 0;
        updatePresetLabels();
        updatePatchLabel();
        updateUndoButtons();
        updateLoadLabel();
    }  // S7.5, S7.7, S6.28: ~4/s
    if (++systemThemeTick >= 30)
    {  // Spec S6.29: Follow system, about once a second
        systemThemeTick = 0;
        if (settings.theme == lmw::ui::theme::ThemePreset::System &&
            juce::Desktop::getInstance().isDarkModeActive() != shownOsDark)
        {
            applyContrast();
        }
    }
    if (processor.modular() != shownModular)
    {
        showModular();  // Spec S5.47: also from 9P, undo, a loaded patch
    }
    if (processor.patchVersion() != shownPatchVersion || processor.vcfRouting() != shownRouting)
    {  // cables or routing changed
        shownPatchVersion = processor.patchVersion();
        shownRouting = processor.vcfRouting();
        if (schematic)
        {
            schematic->repaint();
        }
        if (fxSchematic)
        {
            fxSchematic->repaint();  // S6.31
        }
        if (matrix)
        {
            matrix->refresh();  // its level slider (S6.8)
        }
        if (fxMatrix)
        {
            fxMatrix->refresh();  // S6.25
        }
        repaint();
    }
    updateSession();  // Spec S7.19
}

// A closed popup menu leaves keyboard focus nowhere, so computer-keyboard notes (S3.2) went silent until the
// on-screen keyboard was clicked (user 2026-11-21). Focus goes back to what had it, else to the keyboard.
juce::Component::SafePointer<juce::Component> LMWSynthEditor::focusNow()
{
    return juce::Component::SafePointer<juce::Component>(juce::Component::getCurrentlyFocusedComponent());
}

void LMWSynthEditor::restoreFocus(juce::Component::SafePointer<juce::Component> c)
{
    if (c != nullptr && c->isShowing())
    {
        c->grabKeyboardFocus();
    }
    else if (keyboard.isShowing())
    {
        keyboard.grabKeyboardFocus();
    }
}

// Spec S3.2: computer-key notes across focus changes inside LMW-Synth (see PluginEditor.h).
bool LMWSynthEditor::Keyboard::anyNoteKeyDown()
{
    for (const char c : std::string_view("awsedftgyhujkolp;"))  // JUCE's default note keys
    {
        if (juce::KeyPress(c).isCurrentlyDown())
        {
            return true;
        }
    }
    return false;
}

bool LMWSynthEditor::Keyboard::keyStateChanged(bool isKeyDown)
{
    const bool used = juce::MidiKeyboardComponent::keyStateChanged(isKeyDown);
    held = anyNoteKeyDown();
    return used;
}

void LMWSynthEditor::Keyboard::focusLost(FocusChangeType cause)
{
    const bool typing = dynamic_cast<juce::TextEditor*>(juce::Component::getCurrentlyFocusedComponent()) != nullptr;
    if (held && !typing && juce::Process::isForegroundProcess())
    {
        return;  // a button or menu of ours: keep playing
    }
    held = false;
    juce::MidiKeyboardComponent::focusLost(cause);  // releases the notes (JUCE)
}

void LMWSynthEditor::Keyboard::followHeldKeys()
{
    if (!held || hasKeyboardFocus(false))
    {
        return;
    }
    const bool typing = dynamic_cast<juce::TextEditor*>(juce::Component::getCurrentlyFocusedComponent()) != nullptr;
    if (typing || !juce::Process::isForegroundProcess())
    {
        held = false;
        juce::MidiKeyboardComponent::focusLost(focusChangedDirectly);  // release them all
        return;
    }
    keyStateChanged(false);  // a key released while the focus was elsewhere
}

bool LMWSynthEditor::MenuNoteKeys::keyPressed(const juce::KeyPress& key, juce::Component*)
{
    const auto mods = key.getModifiers();
    if (mods.isCommandDown() || mods.isCtrlDown() || mods.isAltDown())
    {
        return false;
    }
    return editor.keyboard.keyPressed(key);  // the note keys (the menu used arrows, Enter, Escape)
}

bool LMWSynthEditor::MenuNoteKeys::keyStateChanged(bool isKeyDown, juce::Component*)
{
    return editor.keyboard.keyStateChanged(isKeyDown);  // notes start and stop here (JUCE polls the keys)
}

bool LMWSynthEditor::isTypingText()
{
    return dynamic_cast<juce::TextEditor*>(juce::Component::getCurrentlyFocusedComponent()) != nullptr;
}

// Spec S5.36: any cable from one of the sequencer's outputs.
bool LMWSynthEditor::seqCabled(int which) const
{
    using lmw::dsp::Out;
    const auto& patch = processor.currentPatch();
    const Out outs[3] = {which == 1 ? Out::Seq2Pitch : Out::SeqPitch, which == 1 ? Out::Seq2Gate : Out::SeqGate,
                         which == 1 ? Out::Seq2Accent : Out::SeqAccent};
    for (int i = 0; i < lmw::dsp::numInputs; ++i)
    {
        for (int k = 0; k < patch.pinCount(static_cast<lmw::dsp::In>(i)); ++k)
        {
            for (const auto o : outs)
            {
                if (patch.pin(static_cast<lmw::dsp::In>(i), k).source == static_cast<std::int8_t>(o))
                {
                    return true;
                }
            }
        }
    }
    return false;
}

void LMWSynthEditor::updateSeqCollapse()
{
    bool changed = false;
    for (int q = 0; q < 4; ++q)
    {
        const int g = q == 0 ? seqGroup : q == 1 ? seq2Group : q == 2 ? playerGroup : sinesGroup;
        if (g < 0)
        {
            continue;
        }
        const auto qi = static_cast<std::size_t>(q);
        const auto anySines = [this]
        {  // S5.42: a VCO set to the wave Sines
            for (std::size_t n = 0; n < 3; ++n)
            {
                if (juce::roundToInt(processor.state().getRawParameterValue(lmw::param::vcoWave[n])->load()) ==
                    static_cast<int>(lmw::dsp::Waveform::Sines))
                {
                    return true;
                }
            }
            return false;
        };
        const bool used = q == 3 ? anySines()
                          : q == 2
                              ? processor.playerSong() != nullptr  // S5.37: a file loaded (S5.45: or a take,
                                    || processor.recordState() != LMWSynthProcessor::RecState::Off  // or recording)
                              : (q == 0 ? processor.seqRunning()
                                        : processor.state().getRawParameterValue(lmw::param::seq2On)->load() >= 0.5f) ||
                                    seqCabled(q);
        if (used)
        {
            seqOpened[qi] = false;
        }
        const bool collapse = !used && !seqOpened[qi];
        auto& grp = groups[static_cast<std::size_t>(g)];
        if (grp.collapsed != collapse)
        {
            grp.collapsed = collapse;
            headers[static_cast<std::size_t>(g)]->setCollapsed(collapse);
            changed = true;
        }
    }
    if (changed)
    {
        resized();
        showGroups();
        rackArea->repaint();
    }
}

// Spec S5.42: the registration the SINES faders show: VCO 1 (sines.*), or VCO 2 / 3's own unless Same as VCO 1.
int LMWSynthEditor::sinesSource() const
{
    if (sinesShown == 0)
    {
        return 0;
    }
    const auto* link =
        processor.state().getRawParameterValue(lmw::param::sinesLink[static_cast<std::size_t>(sinesShown)]);
    return link != nullptr && link->load() >= 0.5f ? 0 : sinesShown;
}

void LMWSynthEditor::showSinesBank(int vco)
{
    if (sinesSetChoice == nullptr || sinesChainFader == nullptr || sinesLinkChoice == nullptr)
    {
        return;
    }
    namespace P = lmw::param;
    sinesShown = std::clamp(vco, 0, 2);
    const int src = sinesSource();
    const auto s = static_cast<std::size_t>(src);
    const bool own = src == sinesShown;
    auto& state = processor.state();
    const auto rebindFader = [&](Fader& f, const char* id)
    {
        if (f.paramId != id)
        {
            f.attachment.reset();
            f.paramId = id;
            f.attachment = std::make_unique<SliderAttachment>(state, id, f.slider);
        }
        f.slider.setEnabled(own);
        f.slider.setAlpha(own ? 1.0f : 0.5f);  // greyed: VCO 1's values (disabled controls)
    };
    for (std::size_t k = 0; k < sinesFaders.size(); ++k)
    {
        if (sinesFaders[k] != nullptr)
        {
            rebindFader(*sinesFaders[k], P::sinesLevelOf[s][k]);
        }
    }
    rebindFader(*sinesChainFader, P::sinesChainOf[s]);
    if (sinesSetChoice->paramId != P::sinesSetOf[s])
    {
        sinesSetChoice->attachment.reset();
        sinesSetChoice->paramId = P::sinesSetOf[s];
        sinesSetChoice->attachment = std::make_unique<ComboAttachment>(state, P::sinesSetOf[s], sinesSetChoice->box);
    }
    sinesSetChoice->box.setEnabled(own);
    sinesSetChoice->box.setAlpha(own ? 1.0f : 0.5f);
    auto& link = *sinesLinkChoice;  // VCO 1 has no Same as VCO 1
    const juce::String linkId =
        sinesShown == 0 ? juce::String() : juce::String(P::sinesLink[static_cast<std::size_t>(sinesShown)]);
    if (link.paramId != linkId)
    {
        link.attachment.reset();
        link.paramId = linkId;
        if (linkId.isNotEmpty())
        {
            link.attachment = std::make_unique<ComboAttachment>(state, linkId, link.box);
        }
        else
        {
            link.box.setSelectedId(0, juce::dontSendNotification);
        }
    }
    link.box.setEnabled(sinesShown != 0);
    link.box.setVisible(sinesShown != 0 && sinesSetChoice->box.isVisible());  // 108-G: an empty box looked broken
    if (sinesVcoChoice->box.getSelectedId() != sinesShown + 1)
    {
        sinesVcoChoice->box.setSelectedId(sinesShown + 1, juce::dontSendNotification);
    }
    if (sinesGroup >= 0)  // module presets go to the shown VCO (S5.42 E a)
    {
        headers[static_cast<std::size_t>(sinesGroup)]->setPresetModule(
            sinesShown == 0 ? "sines" : "sines" + juce::String(sinesShown + 1));
    }
    sinesBound = src;
    shownSinesSet = -1;  // the names follow this registration's Set
    updatePresetLabels();
    if (sinesGroup >= 0)
    {
        headers[static_cast<std::size_t>(sinesGroup)]->repaint();
    }
}

// Spec S5.48: a VCO in use plays Op FM (else OPERATOR has no effect: dashed, hidden by Hide unused).
bool LMWSynthEditor::operatorInUse() const
{
    for (std::size_t n = 0; n < 3; ++n)
    {
        if (juce::roundToInt(processor.state().getRawParameterValue(lmw::param::vcoWave[n])->load()) ==
                static_cast<int>(lmw::dsp::Waveform::OpFm) &&
            shownUse.unit("vco" + std::to_string(n + 1)) != lmw::dsp::Use::Unused)
        {
            return true;
        }
    }
    return false;
}

// Spec S5.48: the OPERATOR controls bound to VCO `vco`'s Op FM settings.
void LMWSynthEditor::showOperator(int vco)
{
    if (operatorRatioChoice == nullptr || operatorFaders[2] == nullptr)
    {
        return;
    }
    namespace P = lmw::param;
    operatorShown = std::clamp(vco, 0, 2);
    const auto v = static_cast<std::size_t>(operatorShown);
    auto& state = processor.state();
    const std::array<const char*, 3> ids{P::vcoFine[v], P::vcoIndex[v], P::vcoFeedback[v]};
    for (std::size_t k = 0; k < 3; ++k)
    {
        auto& f = *operatorFaders[k];
        if (f.paramId == ids[k])
        {
            continue;
        }
        f.attachment.reset();
        f.paramId = ids[k];
        f.attachment = std::make_unique<SliderAttachment>(state, ids[k], f.slider);
    }
    if (operatorRatioChoice->paramId != P::vcoRatio[v])
    {
        operatorRatioChoice->attachment.reset();
        operatorRatioChoice->paramId = P::vcoRatio[v];
        operatorRatioChoice->attachment =
            std::make_unique<ComboAttachment>(state, P::vcoRatio[v], operatorRatioChoice->box);
    }
    if (operatorVcoChoice->box.getSelectedId() != operatorShown + 1)
    {
        operatorVcoChoice->box.setSelectedId(operatorShown + 1, juce::dontSendNotification);
    }
    if (operatorGroup >= 0)
    {
        headers[static_cast<std::size_t>(operatorGroup)]->repaint();
    }
}

// Spec S5.49 (Phase 108): the STEPS panel.
LMWSynthEditor::StepsPanel::StepsPanel()
{
    run.setTooltip("Start or stop STEPS (as Run on the Steps tab; 9P /steps run | stop)");
    edit.setTooltip("Open the Steps tab: the steps, per track Mute, Target and Transpose, recording, presets");
    addAndMakeVisible(run);
    addAndMakeVisible(edit);
}

juce::Rectangle<int> LMWSynthEditor::StepsPanel::trackBox(int t) const
{
    const int y0 = getHeight() * t / 4, y1 = getHeight() * (t + 1) / 4;
    return {2, y0, gridW() - 2, y1 - y0 - 2};
}

juce::Rectangle<int> LMWSynthEditor::StepsPanel::socketArea(int t, int k) const
{
    const auto b = trackBox(t).withTrimmedLeft(18).reduced(1);
    const int x0 = b.getWidth() * k / 4, x1 = b.getWidth() * (k + 1) / 4;
    return {b.getX() + x0, b.getY(), x1 - x0, b.getHeight()};
}

void LMWSynthEditor::StepsPanel::resized()
{
    auto r = getLocalBounds().withTrimmedLeft(gridW()).reduced(4, 0);
    const int h = std::min(28, getHeight() / 4);
    run.setBounds(r.removeFromTop(h));
    r.removeFromTop(6);
    edit.setBounds(r.removeFromTop(h));
}

void LMWSynthEditor::StepsPanel::paint(juce::Graphics& g)
{
    g.setFont(juce::FontOptions(13.0f, juce::Font::bold));
    for (int t = 0; t < 4; ++t)
    {
        const auto b = trackBox(t);
        const auto number = b.withWidth(17);
        g.setColour(kFg);
        g.drawRect(b, 1);
        if (lit[static_cast<std::size_t>(t)])
        {
            g.fillRect(number);
        }
        g.setColour(lit[static_cast<std::size_t>(t)] ? juce::Colour(kBg) : juce::Colour(kFg));
        g.drawText(juce::String(t + 1), number, juce::Justification::centred, false);
    }
}

void LMWSynthEditor::StepsPanel::show(bool running, const std::array<bool, 4>& on)
{
    const juce::String text = running ? "Stop" : "Run";
    if (run.getButtonText() != text)
    {
        run.setButtonText(text);
    }
    if (on != lit)
    {
        lit = on;
        repaint();
    }
}

void LMWSynthEditor::openStepsTab(int track)
{
    showTab(stepsTab);
    if (stepsView && track >= 0)
    {
        stepsView->selectTrack(track);
    }
}

void LMWSynthEditor::openSeqPanel(int group)
{
    if (group != seqGroup && group != seq2Group && group != playerGroup && group != sinesGroup)
    {
        return;
    }
    seqOpened[group == sinesGroup ? 3 : group == playerGroup ? 2 : group == seq2Group ? 1 : 0] = true;
    updateSeqCollapse();
}

// Spec S5.37: the PLAYER's position bar.
void LMWSynthEditor::PositionBar::paint(juce::Graphics& g)
{
    const auto* s = editor.processor.playerSong();
    const auto r = getLocalBounds().toFloat();
    g.setColour(kBg);
    g.fillRect(r);
    g.setColour(kFg);
    g.drawRect(r, 1.0f);
    using R = LMWSynthProcessor::RecState;
    if (const auto st = editor.processor.recordState(); st != R::Off)
    {  // S5.45: armed, count-in, recording m:ss
        const double t = editor.processor.recordTime();
        const bool overdub = st == R::Recording && editor.processor.playerPlaying() && s != nullptr && s->length > 0.0;
        if (st == R::Recording)
        {  // the bar grows (a scale of 30 s steps), or the overdubbed song's position
            const double scale = overdub ? std::max(s->length, t) : 30.0 * std::ceil((t + 0.5) / 30.0);
            g.setColour(toJuce(editor.palette.unitColour(lmw::ui::theme::Unit::Env)));
            g.fillRect(
                r.reduced(2.0f).withWidth(static_cast<float>((r.getWidth() - 4.0f) * std::clamp(t / scale, 0.0, 1.0))));
        }
        g.setColour(kFg);
        g.setFont(lmw::app::smallFont(std::min(12.0f, r.getHeight() - 4.0f)));
        const auto mmss = [](double v)
        {
            return juce::String(static_cast<int>(v) / 60) + ":" +
                   juce::String(static_cast<int>(v) % 60).paddedLeft('0', 2);
        };
        g.drawText(st == R::Armed     ? juce::String("Armed: play to start")
                   : st == R::CountIn ? juce::String("Count-in")
                                      : "Recording " + mmss(t),
                   getLocalBounds(), juce::Justification::centred);
        return;
    }
    if (s == nullptr || s->length <= 0.0)
    {
        return;
    }
    const double at = std::clamp(editor.processor.playerPosition() / s->length, 0.0, 1.0);
    g.setColour(
        toJuce(editor.palette.unitColour(lmw::ui::theme::Unit::Env)));  // a light colour: the text stays readable
    g.fillRect(r.reduced(2.0f).withWidth(static_cast<float>((r.getWidth() - 4.0f) * at)));
    g.setColour(kFg);
    const auto mmss = [](double t)
    {
        return juce::String(static_cast<int>(t) / 60) + ":" + juce::String(static_cast<int>(t) % 60).paddedLeft('0', 2);
    };
    g.setFont(lmw::app::smallFont(std::min(12.0f, r.getHeight() - 4.0f)));
    g.drawText(mmss(editor.processor.playerPosition()) + " / " + mmss(s->length), getLocalBounds(),
               juce::Justification::centred);
}

void LMWSynthEditor::PositionBar::jump(const juce::MouseEvent& m)
{
    const auto* s = editor.processor.playerSong();
    if (s == nullptr || getWidth() <= 0)
    {
        return;
    }
    editor.processor.playerSeek(std::clamp(m.position.x / static_cast<float>(getWidth()), 0.0f, 1.0f) * s->length);
}

void LMWSynthEditor::loadPlayerFileChooser()
{  // Spec S5.37: Documents/LMW-Synth MIDI
    const auto folder =
        juce::File::getSpecialLocation(juce::File::userDocumentsDirectory).getChildFile("LMW-Synth MIDI");
    folder.createDirectory();
    chooser = std::make_unique<juce::FileChooser>("Load a MIDI file", folder, "*.mid;*.midi");
    chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                         [safe = juce::Component::SafePointer<LMWSynthEditor>(this)](const juce::FileChooser& fc)
                         {
                             if (safe == nullptr || fc.getResult() == juce::File())
                             {
                                 return;
                             }
                             juce::String error;
                             const LMWSynthProcessor::ScopedStep step(safe->processor, "MIDI file");
                             if (!safe->processor.loadPlayerFile(fc.getResult(), error))
                             {
                                 safe->showError("Cannot use this MIDI file", error);
                             }
                         });
}

void LMWSynthEditor::toggleSeqRun()
{  // Spec S5.35: Run, the button and Space
    processor.setSeqRunning(!processor.seqRunning());
}

bool LMWSynthEditor::keyPressed(const juce::KeyPress& key)
{
    if (!isTypingText() && key.getKeyCode() == juce::KeyPress::spaceKey)
    {  // S5.35; S5.41: the drums on their tab, Shift: anywhere
        const auto mods = key.getModifiers();
        if (mods.isCommandDown() || mods.isAltDown())
        {
            return false;
        }
        if (mods.isShiftDown() || currentTab == 6)
        {
            processor.setDrumsRunning(!processor.drumsRunning());
        }
        else
        {
            toggleSeqRun();
        }
        return true;
    }
    if (panelPopup && key.isKeyCode(juce::KeyPress::escapeKey))
    {
        closePanelPopup();
        return true;
    }  // Spec S6.35
    if (!isTypingText())
    {  // Spec S6.14; text boxes keep their own undo
        const auto mods = key.getModifiers();
        const int code = key.getKeyCode();
        const bool command = mods.isCommandDown() && !mods.isAltDown();
        if (command && (code == 'z' || code == 'Z') && !mods.isShiftDown())
        {
            undoStep();
            return true;
        }
        if (command && (((code == 'z' || code == 'Z') && mods.isShiftDown()) ||
                        ((code == 'y' || code == 'Y') && !mods.isShiftDown())))
        {
            redoStep();
            return true;
        }
    }
    if (tabKey(key))
    {
        return true;  // Spec S6.37
    }
    if (key == juce::KeyPress::escapeKey && followsSound(shownTab))
    {
        backFromEdit();  // Spec S6.51: Esc = Back on the Additive / FM 6 tabs
        return true;
    }
    if (key == juce::KeyPress('k', juce::ModifierKeys::commandModifier, 0))
    {  // Spec S6.12: Ctrl+K (Cmd+K)
        setKeyboardShown(!keyboardShown);
        return true;
    }
    // Spec S6.21: Home / End show the top-left / bottom-right of the rack (keys a control does not use itself).
    if (!isTypingText() && rackView.isVisible() && !key.getModifiers().isAnyModifierKeyDown() &&
        (key.isKeyCode(juce::KeyPress::homeKey) || key.isKeyCode(juce::KeyPress::endKey)))
    {
        rackView.setViewPosition(key.isKeyCode(juce::KeyPress::homeKey)
                                     ? juce::Point<int>()
                                     : juce::Point<int>(rackArea->getWidth(), rackArea->getHeight()));
        return true;
    }
    return !isTypingText() && keyboard.keyPressed(key);
}

void LMWSynthEditor::setKeyboardShown(bool shown)
{
    const bool hadFocus = keyboard.hasKeyboardFocus(true);
    keyboardShown = shown;
    processor.state().state.setProperty(kKeyboardProp, shown, nullptr);
    settings.keyboard = shown;  // default for new windows (config file)
    saveConfig();
    keyboard.setVisible(shown);
    keyboardButton.setButtonText(juce::String::fromUTF8(shown ? "\xe2\x96\xbe keyboard" : "\xe2\x96\xb4 keyboard"));
    updateSize(!standalone());
    if (hadFocus || !shown)
    {
        grabKeyboardFocus();  // the computer keys keep playing
    }
    if (shown && hadFocus)
    {
        keyboard.grabKeyboardFocus();
    }
}

bool LMWSynthEditor::keyStateChanged(bool isKeyDown)
{
    return !isTypingText() && keyboard.keyStateChanged(isKeyDown);
}

// Spec S5.25 (2026-11-26): with a mono output (one active output channel in the audio settings, or a mono track
// in a DAW) the host gives one channel and there is nothing to pan: Pan and Spread say so in their hover text.
// Spec S6.20: show or hide the fader scale marks and the socket rings (the layout stays; hover texts keep them).
void LMWSynthEditor::applyAids()
{
    for (auto& f : faders)
    {
        f.slider.showTicks = settings.showScales;
        f.tag.setText(settings.showScales ? f.tagText : juce::String(), juce::dontSendNotification);
        f.slider.repaint();
    }
    if (schematic)
    {
        schematic->setRings(settings.socketRings);
    }
    if (fxSchematic)
    {
        fxSchematic->setRings(settings.socketRings);
    }
    reopenPanelPopup();  // Spec S6.35: its scale marks too
    for (auto& j : jacks)
    {
        j->repaint();
    }
    repaint();
}

juce::String LMWSynthEditor::monoNote() const
{
    if (docTips)
    {
        return {};  // Spec S7.18
    }
    return processor.getMainBusNumOutputChannels() < 2
               ? juce::String(
                     "\nThe output is mono now (one output channel in the audio settings or the host): Pan and Spread do nothing.")
               : juce::String();
}

// Spec S5.24: the LFO 1 / LFO 2 Delay faders, for the hover notes (Schematic.h lfoDelayNote).
lmw::ui::schematic::LfoDelays LMWSynthEditor::lfoDelays() const
{
    auto& s = processor.state();
    return {s.getRawParameterValue(lmw::param::lfoDelay)->load(),
            s.getRawParameterValue(lmw::param::lfo2Delay)->load()};
}

juce::String LMWSynthEditor::describeInput(lmw::dsp::In in) const
{
    if (docTips)
    {
        return {};  // Spec S7.18: /modules wants the fixed text only
    }
    const auto delayNote = lmw::ui::schematic::lfoDelayNote(processor.currentPatch(), in, lfoDelays());
    const auto text = describeInputOnly(in);
    return delayNote.empty() ? text : text + "\n" + juce::String::fromUTF8(delayNote.c_str());
}

juce::String LMWSynthEditor::describeInputOnly(lmw::dsp::In in) const
{
    const auto& patch = processor.currentPatch();
    const auto idx = [](auto e)
    {
        return static_cast<std::size_t>(e);
    };
    const juce::String inName(lmw::dsp::inputNames[idx(in)].data(), lmw::dsp::inputNames[idx(in)].size());
    const juce::String arrow = juce::String::fromUTF8("\xe2\x86\x92");
    // Signal flow reads left to right: source → input (Spec S6.1). Several cables: "a + b (50 %) → in".
    if (!patch.isPatched(in))
    {
        const auto ns = patch.normals(in);
        if (ns.n == 0 || ns.s[0].source == lmw::dsp::noSource)
        {
            return inName + ": not connected (reads 0); patch a cable into it";
        }
        juce::StringArray srcs;  // S5.17: two sources at 50 % each in Parallel
        for (int k = 0; k < ns.n; ++k)
        {
            const auto& x = ns.s[static_cast<std::size_t>(k)];
            srcs.add(
                juce::String(lmw::dsp::outputNames[idx(x.source)].data(), lmw::dsp::outputNames[idx(x.source)].size()) +
                (x.level != 1.0f ? " (" + juce::String(juce::roundToInt(x.level * 100.0f)) + " %)" : juce::String()));
        }
        return srcs.joinIntoString(" + ") + " " + arrow + " " + inName + " (normalled)";
    }
    juce::StringArray sources;
    for (int k = 0; k < patch.pinCount(in); ++k)
    {
        const auto& pin = patch.pin(in, k);
        const auto n = lmw::dsp::outputNames[static_cast<std::size_t>(pin.source)];
        sources.add(
            juce::String(n.data(), n.size()) +
            (pin.level != 1.0f ? " (" + juce::String(juce::roundToInt(pin.level * 100.0f)) + " %)" : juce::String()));
    }
    const auto replaced = lmw::dsp::replacedNote(patch, in);  // Spec S6.27
    return sources.joinIntoString(" + ") + " " + arrow + " " + inName +
           (patch.pinCount(in) > 1 ? " (cables, summed)" : " (cable)") +
           (replaced.empty() ? juce::String() : "\n" + juce::String::fromUTF8(replaced.c_str()));
}

// Spec S6.37: Ctrl+1 … Ctrl+7 a tab in the box's order, Ctrl+PageDown / PageUp the next / previous (wrapping).
bool LMWSynthEditor::tabKey(const juce::KeyPress& key)
{
    if (key.getModifiers() == juce::ModifierKeys(juce::ModifierKeys::commandModifier))
    {
        const auto tabs = tabsHere();
        const int code = key.getKeyCode();
        const int digit = code == '0' ? 9 : code - '1';  // S6.38: Ctrl+0 the 10th
        if (code >= '0' && code <= '9' && digit < static_cast<int>(tabs.size()))
        {
            const int t = tabs[static_cast<std::size_t>(digit)];
            if (tabBox.isItemEnabled(t + 1))
            {
                showTab(t);  // greyed (no LAYER sound): nothing
            }
            return true;
        }
        if (code == juce::KeyPress::pageDownKey || code == juce::KeyPress::pageUpKey)
        {
            const auto it = std::find(tabs.begin(), tabs.end(), shownTab);
            const int n = static_cast<int>(tabs.size());
            int at = it == tabs.end() ? 0 : static_cast<int>(it - tabs.begin());
            for (int k = 0; k < n; ++k)
            {  // the next enabled one
                at = (at + (code == juce::KeyPress::pageDownKey ? 1 : n - 1)) % n;
                if (tabBox.isItemEnabled(tabs[static_cast<std::size_t>(at)] + 1))
                {
                    break;
                }
            }
            showTab(tabs[static_cast<std::size_t>(at)]);
            return true;
        }
    }
    return false;
}

// Spec S5.45: the Rec button — a red dot before the text (the text in the theme's text colour).
void LMWSynthEditor::RecButton::paintButton(juce::Graphics& g, bool over, bool down)
{
    auto& lf = getLookAndFeel();
    lf.drawButtonBackground(g, *this, findColour(getToggleState() ? buttonOnColourId : buttonColourId), over, down);
    auto r = getLocalBounds().toFloat().reduced(4.0f, 2.0f);
    const float d = std::min(10.0f, r.getHeight() - 4.0f);
    const auto font = juce::FontOptions(std::min(15.0f, getHeight() * 0.6f));
    const float textW = juce::GlyphArrangement::getStringWidth(juce::Font(font), getButtonText());
    const float x = r.getCentreX() - (d + 5.0f + textW) / 2.0f;
    const bool dark = lmw::ui::theme::current().dark;
    g.setColour(isEnabled() ? (dark ? juce::Colour(0xffff5050) : juce::Colour(0xffc00000))
                            : lmw::app::kQuiet.colour());  // >= 3:1 (a mark)
    if (getButtonText() == "Rec")
    {
        g.fillEllipse(x, r.getCentreY() - d / 2.0f, d, d);
    }
    else
    {
        g.fillRect(x, r.getCentreY() - d / 2.0f, d, d);  // Stop rec: a square
    }
    g.setColour(findColour(juce::TextButton::textColourOffId).withMultipliedAlpha(isEnabled() ? 1.0f : 0.5f));
    g.setFont(font);
    g.drawText(getButtonText(), juce::Rectangle<float>(x + d + 5.0f, r.getY(), textW + 2.0f, r.getHeight()),
               juce::Justification::centredLeft);
}

// Spec S5.45: Save take... — a .mid in Documents/LMW-Synth MIDI; it then is the PLAYER's file.
void LMWSynthEditor::saveTakeChooser()
{
    const auto folder =
        juce::File::getSpecialLocation(juce::File::userDocumentsDirectory).getChildFile("LMW-Synth MIDI");
    folder.createDirectory();
    const auto name = processor.takeUnsaved()
                          ? "take " + juce::Time::getCurrentTime().formatted("%Y-%m-%d %H%M") + ".mid"
                          : processor.playerName() + ".mid";
    chooser = std::make_unique<juce::FileChooser>("Save the take as a MIDI file", folder.getChildFile(name), "*.mid");
    chooser->launchAsync(juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles |
                             juce::FileBrowserComponent::warnAboutOverwriting,
                         [safe = juce::Component::SafePointer<LMWSynthEditor>(this)](const juce::FileChooser& fc)
                         {
                             if (safe == nullptr || fc.getResult() == juce::File())
                             {
                                 return;
                             }
                             auto f = fc.getResult();
                             if (!f.hasFileExtension(".mid;.midi"))
                             {
                                 f = f.withFileExtension(".mid");
                             }
                             juce::String error;
                             const LMWSynthProcessor::ScopedStep step(safe->processor, "Save take");
                             if (!safe->processor.saveTake(f, error))
                             {
                                 safe->showError("Cannot save the take", error);
                             }
                         });
}

// Spec S5.45: a take that a crash left (its program gone): Recover (the PLAYER's take, not saved) or Discard. Asked
// once per program start, newest first.
void LMWSynthEditor::askRecovery()
{
    static bool asked = false;
    if (asked)
    {
        return;
    }
    const auto found = LMWSynthProcessor::recoveryOrphans();
    if (found.empty())
    {
        asked = true;
        return;
    }
    asked = true;

    struct Ask
    {
        static void next(juce::Component::SafePointer<LMWSynthEditor> safe, std::vector<juce::File> left)
        {
            if (safe == nullptr || left.empty())
            {
                return;
            }
            const auto f = left.front();
            left.erase(left.begin());
            juce::MemoryBlock data;
            f.loadFileAsData(data);
            const auto song =
                lmw::dsp::readMidiFile(std::string(static_cast<const char*>(data.getData()), data.getSize()));
            if (!song)
            {
                f.deleteFile();
                next(safe, std::move(left));
                return;
            }
            const auto len = static_cast<int>(song->length);
            const auto text = "An unsaved take was found (" + f.getLastModificationTime().formatted("%Y-%m-%d %H:%M") +
                              ", " + juce::String(len / 60) + ":" + juce::String(len % 60).paddedLeft('0', 2) + ", " +
                              juce::String(song->notes) + " notes). LMW-Synth ended without saving it.";
            auto opts = juce::MessageBoxOptions()
                            .withIconType(juce::MessageBoxIconType::QuestionIcon)
                            .withTitle("Recover the take?")
                            .withMessage(text)
                            .withButton("Recover", 1)
                            .withButton("Discard", 0)
                            .withAssociatedComponent(safe.getComponent());
            juce::AlertWindow::showAsync(opts,
                                         [safe, f, left](int r)
                                         {
                                             if (safe == nullptr)
                                             {
                                                 return;
                                             }
                                             if (r == 1)
                                             {
                                                 juce::String error;
                                                 if (!safe->processor.recoverTake(f, error))
                                                 {
                                                     safe->showError("Cannot recover the take", error);
                                                 }
                                             }
                                             else
                                             {
                                                 lmw::recovery::remove(f.getFullPathName().toStdString());
                                             }
                                             next(safe, left);
                                         });
        }
    };

    Ask::next(juce::Component::SafePointer<LMWSynthEditor>(this), found);
}
