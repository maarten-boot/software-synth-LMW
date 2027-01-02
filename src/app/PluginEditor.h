// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include <array>
#include <functional>
#include <memory>
#include <optional>
#include <vector>
#include "PluginProcessor.h"
#include "MatrixView.h"
#include "SchematicView.h"
#include "ScopeView.h"
#include "DrumsView.h"
#include "Fm6View.h"
#include "StepsView.h"
#include "AdditiveView.h"
#include "ModulePresets.h"
#include <map>
#include "ui/RackLayout.h"
#include "ui/Config.h"
#include "ui/ViewSize.h"
#include "ui/Theme.h"
#include "ui/FaderScale.h"

// Spec S6.17: a vertical fader with scale ticks beside its track (drawn by LMWLookAndFeel).
struct ScaleSlider : juce::Slider
{
    ScaleSlider() : juce::Slider(juce::Slider::LinearVertical, juce::Slider::TextBoxBelow) {}

    std::vector<lmw::ui::scale::Tick> ticks;
    bool tickLabels = true;  // value texts at the major ticks (normal view)
    bool showTicks = true;   // Spec S6.20: Menu > Show fader scales
};

// Spec S6.2: black-on-white look; every colour pair is 21:1.
class LMWLookAndFeel final : public juce::LookAndFeel_V4
{
public:
    LMWLookAndFeel();
    // Spec S6.29: the widget colours from the current theme (lmw::ui::theme::current()); again on every theme change.
    void applyTheme();
    // Spec S6.1: vertical faders, drawn only in black on white (no grey tints).
    void drawLinearSlider(juce::Graphics&, int x, int y, int width, int height, float sliderPos, float minSliderPos,
                          float maxSliderPos, juce::Slider::SliderStyle, juce::Slider&) override;

    int getSliderThumbRadius(juce::Slider&) override
    {
        return 7;
    }

    // Choice boxes with a narrow (16 px) arrow area, so short names fit in compact view.
    void drawComboBox(juce::Graphics&, int width, int height, bool isButtonDown, int buttonX, int buttonY, int buttonW,
                      int buttonH, juce::ComboBox&) override;
    void positionComboBoxText(juce::ComboBox&, juce::Label&) override;
    // Spec S6.40: a choice list opens straight below its box (above it when there is no room below), never shifted
    // so its top leaves the screen; only a list too long for the screen keeps the chosen item in view (and scrolls).
    juce::PopupMenu::Options getOptionsForComboBoxPopupMenu(juce::ComboBox&, juce::Label&) override;
    // Standalone window (Spec S6.2): white title bar with black text and a line below it; window
    // buttons drawn black on white (JUCE's default ones are yellow and red).
    void drawDocumentWindowTitleBar(juce::DocumentWindow&, juce::Graphics&, int w, int h, int titleSpaceX,
                                    int titleSpaceW, const juce::Image* icon, bool drawTitleTextOnLeft) override;
    juce::Button* createDocumentWindowButton(int buttonType) override;
    // Disabled buttons: full-contrast text, dashed outline (JUCE dims them to 50 %).
    void drawButtonBackground(juce::Graphics&, juce::Button&, const juce::Colour& backgroundColour, bool isHighlighted,
                              bool isDown) override;
    void drawButtonText(juce::Graphics&, juce::TextButton&, bool isHighlighted, bool isDown) override;
    // File chooser rows: black text (white when selected), outline glyphs (JUCE: grey details, icons).
    void drawFileBrowserRow(juce::Graphics&, int width, int height, const juce::File&, const juce::String& filename,
                            juce::Image* icon, const juce::String& fileSizeDescription,
                            const juce::String& fileTimeDescription, bool isDirectory, bool isItemSelected,
                            int itemIndex, juce::DirectoryContentsDisplayComponent&) override;
    // Menu separators solid black (JUCE draws them at 30 % opacity).
    void drawPopupMenuItem(juce::Graphics&, const juce::Rectangle<int>& area, bool isSeparator, bool isActive,
                           bool isHighlighted, bool isTicked, bool hasSubMenu, const juce::String& text,
                           const juce::String& shortcutKeyText, const juce::Drawable* icon,
                           const juce::Colour* textColour) override;
};

class RoutingView;

class LMWSynthEditor final : public juce::AudioProcessorEditor, private juce::Timer, private juce::FocusChangeListener
{
public:
    explicit LMWSynthEditor(LMWSynthProcessor&);
    static juce::File instrumentFolder();                                     // Spec S7.7 (also the LAYER, S5.33)
    static std::string presetsText(const std::vector<std::string>& modules);  // Spec S10.15: /presets
    ~LMWSynthEditor() override;
    void paint(juce::Graphics&) override;
    void resized() override;
    // QWERTY notes work whichever control has focus (Spec S3.2): letter keys not used by the
    // focused control reach the editor and are passed to the on-screen keyboard.
    bool keyPressed(const juce::KeyPress&) override;
    bool keyStateChanged(bool isKeyDown) override;
    // Spec S6.3: the user config file (also read by the processor for 9P over TCP).
    static juce::File configFile();

private:
    void timerCallback() override;
    static bool isTypingText();

    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ComboAttachment = juce::AudioProcessorValueTreeState::ComboBoxAttachment;

    // A fader whose hover text (Spec S6.1, shown after 2 s) is computed when shown, so it always
    // reflects the current patch and mod wheel.
    struct TipSlider : ScaleSlider
    {
        std::function<juce::String()> tip;

        juce::String getTooltip() override
        {
            return tip ? tip() : juce::String();
        }
    };

    struct Fader
    {
        TipSlider slider;
        juce::Label label;
        juce::Label tag;       // Spec S6.17: lin / ± / log / curve under the name
        juce::String tagText;  // its text (shown while Show fader scales is on, S6.20)
        std::unique_ptr<SliderAttachment> attachment;
        juce::String paramId;  // Spec S6.35: for a copy in the Schematic's panel pop-up
    };

    struct Choice
    {
        juce::ComboBox box;
        juce::Label label;
        std::unique_ptr<ComboAttachment> attachment;
        juce::String paramId;
    };

    struct Item
    {  // one column in a module group: a fader or one/two choice boxes
        Fader* fader = nullptr;
        Choice* choice = nullptr;
        Choice* choice2 = nullptr;          // stacked below `choice`
        Choice* choice3 = nullptr;          // a third box below, without its label (S5.17: VCF routing)
        bool boxOnTop = false;              // S5.28: the choice box above a short fader (LFO Wave over Shape)
        juce::Component* custom = nullptr;  // S5.43: a component filling the column (the ENV drawing)
    };

    static Item stacked(Item top, Item bottom)
    {
        return {nullptr, top.choice, bottom.choice};
    }

    // Spec S5.25: a fader with a choice box (no label) under it in the same column (OUT: Spread and its mode).
    static Item withBox(Item fader, Item box)
    {
        return {fader.fader, box.choice};
    }

    // Spec S5.28 (choice E a): a choice box with its label, and a short fader under it (LFO: Wave over Shape).
    static Item boxOver(Item box, Item fader)
    {
        Item i{fader.fader, box.choice};
        i.boxOnTop = true;
        return i;
    }

    static Item stacked(Item top, Item middle, Item bottom)
    {
        return {nullptr, top.choice, middle.choice, bottom.choice};
    }

    struct Group
    {  // a framed module panel (Spec S6.1)
        juce::String title;
        int row = 0;  // row in the default layout (Spec S6.5)
        std::vector<Item> items;
        juce::Rectangle<int> bounds;
        int minColumns = 0;      // wider than its items, to give its sockets room
        bool collapsed = false;  // Spec S5.36 (user 2026-11-29): an unused sequencer, one column wide

        int columns() const
        {
            return collapsed ? 1 : std::max(static_cast<int>(items.size()), minColumns);
        }

        // Spec S5.43: more pages of the same width (ENV: Shape, Time); `page` 0 shows `items`.
        std::array<std::vector<Item>, 2> morePages{};
        int page = 0;

        const std::vector<Item>& shown() const
        {
            return page > 0 && !morePages[static_cast<std::size_t>(page - 1)].empty()
                       ? morePages[static_cast<std::size_t>(page - 1)]
                       : items;
        }
    };

    // Spec S7.5: the "Presets" button at the right of a panel's title bar; it opens the preset menu
    // (built-in, Default, the user's own, Save as preset...). Black text and frame on the title colour.
    // Spec S5.31: a limiter lamp — "limit" and a dot in the text colour, filled while the limiter works (and 0.3 s
    // after), an outline otherwise; the hover text gives the most it took off in the last second. The hover text is
    // not changed while the pointer is on it (a tooltip that changes while shown flickers).
    class LimitLamp final : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        explicit LimitLamp(juce::String unitName) : unit(std::move(unitName))
        {
            setInterceptsMouseClicks(true, false);
        }

        void show(bool on, float db)
        {
            if (on != lit)
            {
                lit = on;
                repaint();
            }
            if (!isMouseOverOrDragging())
            {
                setTooltip(unit + " limiter: " +
                           (db > 0.05f ? juce::String::fromUTF8("\xe2\x88\x92") + juce::String(db, 1) +
                                             " dB taken off in the last second"
                                       : juce::String("not working")) +
                           "\nThe lamp lights while it squashes peaks. If it stays lit, lower the Volume.");
            }
        }

        bool isLit() const noexcept
        {
            return lit;
        }

        void paint(juce::Graphics& g) override;

    private:
        juce::String unit;
        bool lit = false;
    };

    class PresetButton final : public juce::Button
    {
    public:
        PresetButton(LMWSynthEditor& e, juce::String module, juce::String panelTitle);
        void paintButton(juce::Graphics&, bool highlighted, bool down) override;
        void clicked() override;
        int preferredWidth() const;
        juce::String getTooltip() override;  // with the current preset's full name (S7.5)
        juce::String module, panelTitle;

    private:
        LMWSynthEditor& editor;
    };

    // Spec S5.55 G: the Scale button in the second column of KEYS: the scale, its Root and A4; a click opens the menu.
    class ScaleButton final : public juce::Button
    {
    public:
        explicit ScaleButton(LMWSynthEditor& e);
        void paintButton(juce::Graphics&, bool highlighted, bool down) override;
        void clicked() override;
        juce::String getTooltip() override;

    private:
        LMWSynthEditor& editor;
    };

    void showScaleMenu(juce::Component& at);
    void loadScaleFile();
    void askA4();
    juce::String shownScale;  // what the button shows (the timer repaints it on a change)
    juce::String scaleShown() const;

    // Spec S5.43: the page button of an ENV panel ("Basic", "Shape", "Time" and a right arrow): a click shows the next
    // page.
    class PageButton final : public juce::Button
    {
    public:
        PageButton(LMWSynthEditor& e, int env);
        void paintButton(juce::Graphics&, bool highlighted, bool down) override;
        void clicked() override;
        int preferredWidth() const;

    private:
        LMWSynthEditor& editor;
        int env;
    };

    // Spec S5.47: "Modular" with a check box at the right of the OUT panel's title bar: a click switches modular mode.
    class ModularButton final : public juce::Button
    {
    public:
        explicit ModularButton(LMWSynthEditor& e);
        void paintButton(juce::Graphics&, bool highlighted, bool down) override;
        void clicked() override;
        int preferredWidth() const;

    private:
        LMWSynthEditor& editor;
    };

    // Spec S5.43 (H a): the envelope as set — Delay, Attack, Decay with their curves, Sustain, Release — black on
    // white.
    class EnvDrawing final : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        EnvDrawing(LMWSynthEditor& e, int env);
        void paint(juce::Graphics&) override;
        void update();  // repaints when a value changed
    private:
        LMWSynthEditor& editor;
        int env;
        std::array<float, 8> values{};
    };

    // Spec S6.10: the title "LMW-Synth <version>" in bold, as a button that opens the About dialog
    // (underlined on hover; a frame when focused). Its hover text gives the 9P address (S10.5).
    // Title bar of a module panel (Spec S6.5): drag it to move the panel; when focused, arrow keys
    // move it; right-click, Enter or the context-menu key opens a move menu. Other keys (QWERTY
    // notes) pass on to the editor.
    class PanelHeader final : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        PanelHeader(LMWSynthEditor& e, int panelIndex);
        void paint(juce::Graphics&) override;
        void mouseDoubleClick(const juce::MouseEvent&) override;  // S5.49 (108): STEPS opens its tab
        void mouseDown(const juce::MouseEvent&) override;
        void mouseDrag(const juce::MouseEvent&) override;
        void mouseUp(const juce::MouseEvent&) override;
        bool keyPressed(const juce::KeyPress&) override;

        void focusGained(FocusChangeType) override
        {
            repaint();
        }

        void focusLost(FocusChangeType) override
        {
            repaint();
        }

        void resized() override;

        void setNote(const juce::String& n)
        {
            setTooltip(n.isEmpty() ? baseTip : n + "\n" + baseTip);
        }  // S6.26

        void setCollapsed(bool c)
        {
            collapsed = c;
            if (presets)
            {
                presets->setVisible(!c);
            }
            repaint();
        }  // S5.36

        void setPresetModule(const juce::String& m)
        {
            if (presets)
            {
                presets->module = m;
            }
        }  // S5.42: SINES per VCO

        juce::Component* modularControl() noexcept
        {
            return modularButton.get();
        }  // S5.47: for /modules
    private:
        juce::String baseTip;
        LMWSynthEditor& editor;
        int panel;
        bool collapsed = false;
        bool dragging = false;
        std::unique_ptr<PresetButton> presets;         // Spec S7.5, for ENV, VCF and VCO panels
        std::unique_ptr<PageButton> pageButton;        // Spec S5.43: ENV panels
        std::unique_ptr<ModularButton> modularButton;  // Spec S5.47: the OUT panel
    };

    // Spec S7.14: the title of an effect panel (COMB, ENSEMBLE, DELAY, REVERB) on the Effects tab, over the title the
    // tab draws: drag it left / right to move the effect in the chain; when focused, Left / Right move it; right-click,
    // Enter or Shift+F10 opens Move left / Move right / Reset order. Other keys (QWERTY notes) pass on to the editor.
    class EffectHeader final : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        EffectHeader(LMWSynthEditor& e, int effectIndex);
        void paint(juce::Graphics&) override;
        void mouseDown(const juce::MouseEvent&) override;
        void mouseDrag(const juce::MouseEvent&) override;
        void mouseUp(const juce::MouseEvent&) override;
        bool keyPressed(const juce::KeyPress&) override;

        void focusGained(FocusChangeType) override
        {
            repaint();
        }

        void focusLost(FocusChangeType) override
        {
            repaint();
        }

        void setNote(const juce::String& n)
        {
            setTooltip(n.isEmpty() ? baseTip : n + "\n" + baseTip);
        }  // S6.26
    private:
        juce::String baseTip;
        LMWSynthEditor& editor;
        int effect;
        bool dragging = false;
    };

    // Spec S6.6: a patch point (socket). Inputs are white with a black ring (a black centre when a
    // cable is plugged in); outputs are black with a white ring. Drag from a socket to make a cable,
    // drag a plugged input's cable away to move or remove it; Enter, Shift+F10 or right-click opens
    // a menu; Delete removes an input's cable. Other keys (QWERTY notes) pass on to the editor.
    class Jack final : public juce::Component, public juce::TooltipClient
    {
    public:
        Jack(LMWSynthEditor& e, bool isOutput, int portIndex, juce::String shortName);
        void paint(juce::Graphics&) override;
        void mouseDown(const juce::MouseEvent&) override;
        void mouseDrag(const juce::MouseEvent&) override;
        void mouseUp(const juce::MouseEvent&) override;
        bool keyPressed(const juce::KeyPress&) override;
        void focusGained(FocusChangeType) override;
        void focusLost(FocusChangeType) override;
        void mouseEnter(const juce::MouseEvent&) override;
        void mouseExit(const juce::MouseEvent&) override;
        juce::String getTooltip() override;
        juce::Point<float> centreInEditor() const;  // where cables end
        juce::Rectangle<float> socket() const;      // the circle, local coordinates
        const bool output;
        const int port;  // lmw::dsp::Out or In index
        int column = 0;  // fader column of its panel it sits under
    private:
        LMWSynthEditor& editor;
        juce::String name;
        bool dragging = false;
    };

    // Draws all cables above the panels; lets every mouse event through to the controls below. Cables are
    // grey at rest, black (1 px thicker, on top) when an end is the socket under the mouse or with keyboard
    // focus (user 2026-11-22).
    class CableLayer final : public juce::Component
    {
    public:
        explicit CableLayer(LMWSynthEditor& e) : editor(e)
        {
            setInterceptsMouseClicks(false, false);
        }

        void paint(juce::Graphics&) override;

    private:
        LMWSynthEditor& editor;
    };

    // Spec S6.21 (Phase 38): the rack of the Synth and Effects tabs — panels, sockets, cables — on a surface that
    // can be larger than the window, shown in rackView (a Viewport). Its paint draws the rack (paintRack);
    // dragging on its empty space pans the view like a hand.
    class RackArea final : public juce::Component, public juce::TooltipClient
    {
    public:
        explicit RackArea(LMWSynthEditor& e) : editor(e)
        {
            setTitle("Rack");
        }

        void paint(juce::Graphics& g) override
        {
            editor.paintRack(g);
        }

        void mouseDown(const juce::MouseEvent&) override;
        void mouseDrag(const juce::MouseEvent&) override;
        void mouseUp(const juce::MouseEvent&) override;
        void mouseMove(const juce::MouseEvent&) override;
        juce::String getTooltip() override;
        bool onSynthPanel(juce::Point<int> p) const;  // S6.47: the Effects tab's SYNTH panel (a click: the Synth tab)
    private:
        LMWSynthEditor& editor;
        juce::Point<int> viewAtStart;
        bool panning = false;
    };

    // Spec S6.35 (Phase 59): a module's panel opened from the Schematic tab — a floating copy inside the editor (not
    // modal) of the Synth tab panel: title bar with the preset label and Presets, faders and choice boxes on the same
    // parameters, no sockets; SCOPE with its own screen and On box. Moved by the strip on top or the title bar; ×, Esc.
    class PanelPopup final : public juce::Component
    {
    public:
        PanelPopup(LMWSynthEditor& e, int groupIndex);
        void paint(juce::Graphics&) override;
        void resized() override;
        void mouseDown(const juce::MouseEvent&) override;
        void mouseDrag(const juce::MouseEvent&) override;
        bool keyPressed(const juce::KeyPress&) override;
        juce::Rectangle<int> preferredSize() const;

        void scopeChanged()
        {
            scopeOn.setToggleState(editor.settings.scope, juce::dontSendNotification);
            if (scope)
            {
                scope->update();
            }
        }

        std::string buttonsText() const;  // S6.45: its title-bar buttons, for /view
        const int group;

    private:
        void copyItem(const Item& src);
        LMWSynthEditor& editor;
        std::vector<std::unique_ptr<Fader>> faders;
        std::vector<std::unique_ptr<Choice>> choices;
        std::vector<Item> items;
        std::unique_ptr<PresetButton> presets;
        std::unique_ptr<PageButton> pageButton;  // Spec S6.45: the title-bar buttons of the Synth tab panel
        std::unique_ptr<ModularButton> modularButton;
        std::unique_ptr<ScopeView> scope;
        std::unique_ptr<ScaleButton> scale;  // Spec S5.55
        juce::ToggleButton scopeOn{"On"};
        juce::TextButton synthTab{"Synth tab"}, close{juce::String::fromUTF8("\xc3\x97")};
        juce::ComponentDragger dragger;
        juce::ComponentBoundsConstrainer keepInside;
        juce::Rectangle<int> panel;  // the copy of the panel, below the strip
    };

    std::unique_ptr<PanelPopup> panelPopup;
    void openPanelPopup(const juce::String& title);  // a Synth tab panel title; next to its Schematic block
    void closePanelPopup();
    void reopenPanelPopup(bool keepPlace = false);  // at the current size (View size, scale marks); S6.45: page

    int strip() const
    {
        return byH(26, 20);
    }  // S6.35: the pop-up's top strip

    std::unique_ptr<RackArea> rackArea;  // created first: every rack component is its child

    // The rack's view: keys go on to the editor (Home / End there go to both corners; JUCE's Viewport would take
    // Home / End / arrows for up and down only).
    struct RackViewport final : juce::Viewport
    {
        bool keyPressed(const juce::KeyPress&) override
        {
            return false;
        }
    };

    RackViewport rackView;
    RackViewport schematicView;  // S6.22: the Schematic, centred or scrolling
    void layoutSchematic();
    void schematicLayoutChanged(const juce::String& text, lmw::ui::schematic::Page page);  // merges one page in
    std::array<juce::Point<int>, 2> tabScroll{};  // S6.21: the view position of the Synth / Effects tab
    void paintRack(juce::Graphics&);
    void scrollIntoView(const juce::Component&);   // S6.21: a focused control out of view comes into view
    void autoScrollRack(juce::Point<int> inRack);  // S6.21: near the edge while dragging, pan on
    void globalFocusChanged(juce::Component*) override;

    // Spec S6.24 (Phase 41): playing controls left of the keyboard — the bend wheel (springs back), the mod wheel,
    // Glide (time and Always / Legato) and the bend range. The wheels drive MIDI-like values in the processor (not
    // parameters); Glide, its mode and the range are parameters.
    class Wheel final : public juce::Slider
    {
    public:
        explicit Wheel(bool springsBack);
        void paint(juce::Graphics&) override;
        void mouseUp(const juce::MouseEvent&) override;
        const bool springBack;
    };

    Wheel bendWheel{true}, modWheelCtl{false};
    juce::Slider glideSlider{juce::Slider::LinearHorizontal,
                             juce::Slider::TextBoxRight};  // horizontal: the strip is low
    juce::Label bendLabel{{}, "Bend"}, modLabel{{}, "Mod"}, glideLabel{{}, "Glide"}, bendRangeLabel{{}, "Range"};
    juce::ComboBox glideModeBox, bendRangeBox;
    std::unique_ptr<SliderAttachment> glideAttachment;
    std::unique_ptr<ComboAttachment> glideModeAttachment, bendRangeAttachment;
    void layoutPlayStrip(juce::Rectangle<int> area);
    const Jack* hoverJack = nullptr;  // the socket under the mouse (its cables are drawn black)

    struct CableDrag
    {                             // a cable being drawn or moved with the mouse
        Jack* fixed = nullptr;    // the end that stays where it is
        int detachedInput = -1;   // moving a cable that was plugged into this input...
        int detachedSource = -1;  // ...from this output (Spec S5.14: an input can have several)
        float detachedLevel = 1.0f;
        Jack* target = nullptr;    // compatible socket under the mouse
        juce::Point<float> loose;  // the end following the mouse
    };

    // Where a dragged panel would land; shown as a black bar (drop marker).
    struct DropTarget
    {
        int row = 0, index = 0;
        bool newRow = false;
        bool band = false;  // Spec S6.44: a "new row" band below the last row
        juce::Rectangle<int> marker;
    };

    // Layout sizes; Spec S6.4, S6.34: per view size (src/ui/ViewSize.h).
    using Metrics = lmw::ui::ViewMetrics;
    static constexpr Metrics normalMetrics = lmw::ui::normalViewMetrics;
    static constexpr Metrics compactMetrics = lmw::ui::compactViewMetrics;
    // The space between panels and between rack rows, both views (user 2026-11-29: "make that 5px on both views";
    // was m.gap, 10 / 6 px; since S6.34 Menu > Panel gap 0 / 2 / 5 / 10). m.gap still spaces the header and the
    // controls.
    int panelGap = lmw::ui::defaultPanelGap;

    // Spec S6.34: a size given for Normal and for compact, by width (sx), by height (sy) or the smaller of both;
    // Large scales the Normal one.
    int byW(int normal, int compact) const
    {
        return juce::roundToInt(lmw::ui::viewScaled(float(normal), float(compact), m.sx));
    }

    int byH(int normal, int compact) const
    {
        return juce::roundToInt(lmw::ui::viewScaled(float(normal), float(compact), m.sy));
    }

    float byWf(float normal, float compact) const
    {
        return lmw::ui::viewScaled(normal, compact, m.sx);
    }

    float byHf(float normal, float compact) const
    {
        return lmw::ui::viewScaled(normal, compact, m.sy);
    }

    float byMinf(float normal, float compact) const
    {
        return lmw::ui::viewScaled(normal, compact, std::min(m.sx, m.sy));
    }

    bool wideCols() const
    {
        return m.sx >= 1.0f;
    }  // not Compact H / Compact

    Item addFader(const char* paramId, const juce::String& text, std::function<juce::String()> tip = {});
    Item addViewChoice(const juce::String& text, const juce::StringArray& options,
                       const juce::String& tip);  // S5.42: no parameter
    Item addChoice(const char* paramId, const juce::String& text, const juce::StringArray& options,
                   const juce::String& tip = {});
    void layoutItem(const Item&, juce::Rectangle<int> column) const;

    int tagH() const
    {
        return byH(11, 9);
    }

    int lampWidth() const
    {
        return byW(46, 38);
    }  // Spec S5.31: "limit" and its dot    // Spec S6.17: the scale tag under a fader's name

    void layoutJacks(const std::vector<Jack*>& js, int columns, juce::Rectangle<int> jackRow) const;

public:
    // Spec S6.11: the menu's items (About, Contrast, ...), also appended to the standalone window's Options
    // menu (StandaloneApp.cpp). Ids from menuFirstId up; handleMenuItem() acts on one.
    static constexpr int menuFirstId = 6000;
    void addMenuItems(juce::PopupMenu& m) const;
    // Spec S6.16 (user 2026-11-26): with the window manager's own frame (Linux) the standalone window has no Options
    // button; it sets these so its items (Audio/MIDI Settings, Save / Load state, Reset; ids below menuFirstId) head
    // Menu. windowItemChosen may delete this editor (Reset).
    std::function<void(juce::PopupMenu&)> addWindowItems;
    std::function<void(int)> windowItemChosen;
    void handleMenuItem(int id);
    // Spec S7.12 (Phase 31), for 9P /preset, /view, /snapshot (message thread). runPreset: an instrument preset
    // name, "Tutorial <n>" or "<module> <preset>" as the Presets menus; error text or empty. viewText: "tab",
    // "size", "compact", "keyboard" lines, then "panel <x> <y> <w> <h> <title>" per panel / Schematic block shown
    // and "area <x> <y> <w> <h> <name>" (keyboard, matrix, schematic, fxmatrix); applyView: tab / size / compact /
    // keyboard lines. snapshotPng: the editor as shown, as PNG bytes.
    std::string runPreset(const std::string& text);
    std::string viewText() const;
    std::string modulesJson();  // Spec S7.18: /modules (panels, views, settings, sockets)
    bool docTips = false;       // S7.18: while set, tooltips leave out the live state
    std::string applyView(const std::string& text);
    std::string snapshotPng();

private:
    void showMainMenu();
    void setKeyboardShown(bool shown);  // Spec S6.12
    void editColours();                 // Spec S6.13
    void makeThemeCustom();
    void saveThemeAs();
    void applySavedTheme(const juce::File&);
    static juce::File themeFolder();
    static juce::Array<juce::File> themeFiles();
    juce::Component::SafePointer<juce::DialogWindow> colourWindow;
    // Spec S12.6: the Assistant settings and the "How to get a key" lesson; the key, once read.
    juce::Component::SafePointer<juce::DialogWindow> assistantWindow, lessonWindow, changesWindow, termsWindow;
    void showChanges();  // Spec S6.11: Change history...
    void showTerms();    // Spec S7.10: Terms...
    // Spec S6.42 (B a, C a, D a): Terms (0), Change history (1), Tutorial lesson (2) — Linux: the window manager's
    // frame, macOS / Windows: the LMW frame with a corner grip; the size kept in config.ini.
    juce::DialogWindow* launchTextWindow(juce::DialogWindow::LaunchOptions& o, int which);

    struct TextWindowKeeper : juce::ComponentListener
    {
        TextWindowKeeper(LMWSynthEditor& e, int w) : editor(e), which(w) {}

        void componentMovedOrResized(juce::Component& c, bool, bool wasResized) override;
        void componentBeingDeleted(juce::Component& c) override;
        LMWSynthEditor& editor;
        int which;
    };

    std::array<std::unique_ptr<TextWindowKeeper>, 3> textWindowKeepers;
    std::optional<std::string> keyCache;
    std::string assistantKey();
    void showAssistantSettings();
    void showLesson(int number);

    int keyStripH() const
    {
        return byH(20, 17);
    }  // the strip with the keyboard button

    static juce::Component::SafePointer<juce::Component> focusNow();  // around popup menus (S3.2)
    void restoreFocus(juce::Component::SafePointer<juce::Component> c);
    void setViewSize(lmw::ui::ViewSize v);  // Spec S6.34 (S6.4: setCompact)
    void setPanelGap(int px);               // Spec S6.34: Menu > Panel gap
    lmw::ui::ViewSize viewSize = lmw::ui::ViewSize::Normal;
    // Window size from metrics and row count (Spec S6.16): the standalone grows to the minimum; with `shrink` (the
    // plugin: opened, View size, gap, keyboard) the size the user dragged, else what fits the screen (S6.49).
    void updateSize(bool shrink = false);
    lmw::ui::WindowPx screenSize() const;             // Spec S6.49
    bool sizeReady = false, ownSize = false;          // S6.49: the constructor is done; updateSize sets the size itself
    int screenColumns(const Metrics& metrics) const;  // S6.16: columns that fit on the widest screen
    bool standalone() const;
    int defaultMaxColumns = 0;
    juce::Point<int> sentMinimum;  // S6.16: the minimum the window manager was last told
    std::optional<DropTarget> findDrop(int panel, juce::Point<int> where) const;
    void dragPanel(int panel, juce::Point<int> where);  // editor coordinates
    void dropPanel(int panel, juce::Point<int> where);
    void layoutMenu(int item);  // Spec S6.44: Menu > Layout
    void cancelDrag();
    bool movePanel(int panel, int direction);  // 0 left, 1 right, 2 up, 3 down
    void showPanelMenu(int panel);
    void layoutChanged(int focusPanel);  // store, re-layout, keep focus
    // Spec S6.6: cables.
    Jack* jackFor(bool output, int port) const;
    Jack* findJack(juce::Point<float> where, const Jack& from) const;  // compatible socket near `where`
    void cableDrag(Jack& from, juce::Point<float> where);
    void cableDrop(Jack& from, juce::Point<float> where);
    void cancelCableDrag();
    // Spec S5.14: adds a cable (pin) at `level`, or sets its level; level 0 removes that cable;
    // output = Patch::none removes all cables of the input. False (and a message) when it does not fit.
    bool connect(int input, int output, float level = 1.0f);
    // Spec S6.14: cable changes made in one event (a drop that moves a cable: remove + add) are one step.
    void cableStep(const juce::String& name, bool adding);
    bool cableStepOpen = false;
    void undoStep();
    void redoStep();
    void removeAllCables();
    // Spec S6.6, S6.7: the cable menu of a socket (Synth tab) or a port (Schematic tab), shown at `screenArea`.
    void showPortMenu(bool output, int port, juce::Rectangle<int> screenArea);
    void typeCableLevel(int input, int output);              // Spec S6.18: Type a level ▸ a connection
    void setCableLevel(int input, int output, float level);  // S6.18: normalled -> cables, then this level
    juce::String describeOutput(lmw::dsp::Out) const;        // "<output> → <inputs it feeds>"
    // Spec S6.3: config file and contrast.
    void saveConfig() const;
    void applyContrast();  // palette from settings, redraw
    void askCustomRatio();
    // Spec S7: tabs (Synth, Effects, Matrix, Notes) and patch files.
    void showTab(int tab);  // 0 = synth, 1 = effects, 2 = matrix, 3 = notes, 4 = schematic, 5 = assistant,
                            // 6 = drums; S6.38: 7 / 8 / 9 = Synth 2 / Matrix 2 / Schematic 2; 10 = Sound routing; 11 =
                            // Additive (S5.44)
    static constexpr int additiveTab = 11;
    static constexpr int stepsTab = 12;  // Spec S5.49 (Phase 102)
    static constexpr int fm6Tab = 13;    // Spec S5.50 (Phase 110)
    void showPage(int page);             // the page itself (0..6), no Synth 2 change
    int shownTab = 0;                    // S6.38: the box's choice (0..9); currentTab the page (0..6)

    static int pageOf(int tab) noexcept
    {
        return tab == 7 ? 0 : tab == 8 ? 2 : tab == 9 ? 4 : tab;
    }  // 10: Sound routing

    void syncSynth2();  // S6.38: the box follows the processor's flag (undo, 9P)

    // S6.51: the Additive (11) and FM 6 (13) tabs show the sound edited (Synth 2 too); Back goes to editBack
    static constexpr bool followsSound(int tab) noexcept
    {
        return tab == 11 || tab == 13;
    }

    int editBack = 0;
    void backFromEdit();

    // S6.38: "Editing Synth 2 — the LAYER sound: <name>" under the header, in the highlight colour.
    class EditStrip final : public juce::Component
    {
    public:
        explicit EditStrip(LMWSynthEditor& e);

        void paint(juce::Graphics& g) override;
        void resized() override;
        // S6.50: the buttons for Synth 1 / Synth 2 (layer: a LAYER sound loaded, Synth 2 then on the Synth 1 strip
        // too), the shown one pressed
        // S6.51: back >= 0: the "◀ <tab>" button at the left (Additive / FM 6 tabs)
        void setTabs(bool two, bool layer, int shown, int back = -1);
        juce::String text;
        bool synth2 = true;  // S6.41: false = the Synth 1 strip
        // S6.50: Synth, Schematic, Matrix, Notes (Synth 2: Synth 1, Synth 2, Schematic 2, Matrix 2, Notes)
        std::array<juce::TextButton, 5> buttons;
        std::array<int, 5> tabOf{};
        int count = 0;
        int shownKey = -1;            // two, layer, shown and back of the last setTabs
        juce::TextButton backButton;  // S6.51
        int backTab = -1;

        int textRight() const noexcept
        {
            return count > 0 ? buttons[0].getX() - 6 : getWidth();
        }

        int textLeft() const noexcept
        {
            return backTab >= 0 ? backButton.getRight() + 2 : 0;
        }

    private:
        LMWSynthEditor& editor;
    } editStrip{*this};

    // Spec S7.19 (Phase 92): the session recorder — the replay bar under the header, and a cover over the rest so
    // nothing is edited while a replay runs. AI–AO (Phase 99): the Session button in the header, left of CPU (in place
    // of the lamp): "○ Rec" / "● Rec m:ss" / "▶ Replay"; a click records, the ▾ part or a right-click opens the menu.
    class SessionButton final : public juce::TextButton
    {
    public:
        std::function<void()> onRecord, onMenu;
        int arrowW = 0;  // the ▾ part at the right (0 in compact view)

        void mouseDown(const juce::MouseEvent& e) override
        {
            menuHit = e.mods.isPopupMenu() || (arrowW > 0 && e.x >= getWidth() - arrowW);
            juce::TextButton::mouseDown(e);
        }

        void clicked(const juce::ModifierKeys& m) override
        {
            const bool menu = menuHit || m.isPopupMenu();
            menuHit = false;
            if (menu)
            {
                if (onMenu)
                {
                    onMenu();
                }
            }
            else if (onRecord)
            {
                onRecord();
            }
        }

    private:
        bool menuHit = false;
    } sessionButton;

    void showSessionMenu();

    class ReplayBar final : public juce::Component
    {
    public:
        explicit ReplayBar(LMWSynthEditor& e);
        void resized() override;
        void paint(juce::Graphics& g) override;

        void mouseDown(const juce::MouseEvent&) override
        {
            grabKeyboardFocus();
        }

        bool keyPressed(const juce::KeyPress& key) override;  // S7.19 AD: Space, Left / Right, Home, Esc
        void refresh();                                       // the buttons, position and texts from the recorder

        static int rows()
        {
            return 2;
        }  // S7.19 AB: transport, then slider and info

        // S7.19 W–AC: Start, back, Play, Pause, Stop, forward, previous / next change, previous / next file, Exit.
        juce::TextButton startButton, backButton, playButton{"Play"}, pauseButton{"Pause"}, stopButton{"Stop"},
            forwardButton, prevChangeButton, nextChangeButton, prevFileButton, nextFileButton, eventsButton{"Events"},
            exitButton{"Exit"};
        juce::Label goToLabel;
        juce::TextEditor goToField;
        juce::Slider position;
        juce::ComboBox speedBox;
        juce::Label info;

    private:
        void act(const std::function<void(SessionRecorder&)>& f);  // on the recorder, then focus back to the bar
        void showEvents();
        LMWSynthEditor& editor;
        juce::String filesFor;      // the file whose previous / next were looked up
        std::vector<double> ticks;  // S7.19 AB: dumps / loads on the slider
    } replayBar{*this};

    struct ReplayCover final : juce::Component, juce::SettableTooltipClient
    {
        void paint(juce::Graphics&) override {}
    } replayCover;

    void updateSession();  // timer: lamp, bar, cover, PLAYER greyed
    void
    sessionMenu(int item);  // 1 Record sessions, 2 Replay other..., 3 Exit replay, 4 Open folder, 5 Replay this session
    bool sessionReplaying() const;
    std::uint32_t shownSession = ~0u;
    void updateStripText();  // S6.41: name changes (timer) and Synth 1 / 2
    void savePatch();
    void loadPatch();
    void showError(const juce::String& title, const juce::String& message);
    void refreshPatchInfo();  // name label and notes from the processor
    void updatePatchLabel();  // "Patch: name", "*" when changed since (S7.7)
    void
    showInstrumentMenu(juce::Component* target = nullptr);  // Spec S7.7: whole-instrument presets (S6.39: by a button)
    void saveInstrumentAs();
    bool applyLesson(int number, juce::String& error);  // Spec S7.9
    static juce::File patchFolder();
    // Spec S7.5: module presets.
    void showPresetMenu(PresetButton&);
    void applyPreset(const juce::String& module, const lmw::presets::Preset&);
    void applyDefaults(const juce::String& module);
    void savePresetAs(const juce::String& module, const juce::String& panelTitle);
    void writePreset(const juce::String& module, const juce::String& name, const juce::File& file);
    static juce::File presetFolder(lmw::presets::Kind);
    // "VCO 2" -> "vco2", "VCF 1" -> "vcf1", "ENV 1 -> VCA" -> "env1", "COMB" -> "comb", "REVERB" -> "reverb"; else
    // empty.
    static juce::String presetModuleOf(const juce::String& panelTitle);
    juce::String panelPresetModule(int group) const;  // S5.42: SINES: the shown VCO's (sines, sines2, sines3)
    // Spec S7.5: "Flute", "Flute*" (changed since), "Default", "Default*" for a module; updated by the timer.
    juce::String computePresetLabel(const juce::String& module) const;
    bool moduleMatches(const juce::String& module, const lmw::presets::Preset&) const;
    bool moduleAtDefaults(const juce::String& module) const;
    void updatePresetLabels();
    juce::String presetLabel(const juce::String& module) const;
    std::map<juce::String, juce::String> presetLabels;  // module -> shown label
    int presetLabelTick = 0;
    juce::String describeInput(lmw::dsp::In) const;      // "<source> → <input> (normalled|cable)"
    juce::String describeInputOnly(lmw::dsp::In) const;  // without the LFO Delay note (S5.24)
    lmw::ui::schematic::LfoDelays lfoDelays() const;     // lfo1.delay, lfo2.delay (s)
    juce::String monoNote() const;                       // S5.25: "output is mono" line, or empty
    void applyAids();                                    // S6.20: settings.showScales / socketRings to the view

    LMWSynthProcessor& processor;
    LMWLookAndFeel lookAndFeel;
    bool shownOsDark = false;  // Spec S6.29: the OS dark mode the theme was made for
    int systemThemeTick = 0;
    Metrics m = normalMetrics;
    std::array<Fader, 180> faders;  // exactly the faders made (180 since S5.54: VCA 2; 178 since S5.53: ENV 3, ENV 4;
                                    // 159 since S5.50: FM 6 Level, Feedback; 157 since S5.48: OPERATOR Fine, Index,
                                    // Feedback; 154 since S5.45: PLAYER BPM; 153 since S5.44: ADDITIVE Level; 152 since
                                    // S5.43: ENV pages; 142 since S5.38: RESONATOR; 134 since S5.37: PLAYER)
    std::array<Choice, 45>
        choices;  // 45 since S5.50 (FM 6 On, Algorithm), 43 since S5.48 (OPERATOR VCO, Ratio), 41 since S5.45 (PLAYER
                  // Overdub, Click, Count-in, Record), 32 since S5.37 (PLAYER Loop, Target), 34 since S5.38 (RESONATOR
                  // Model, Strike), 36 since S5.42 (SINES VCO, Same as VCO 1), 37 since S5.44 (ADDITIVE On)
    std::size_t usedFaders = 0, usedChoices = 0;
    std::vector<Group> groups;
    std::vector<std::unique_ptr<PanelHeader>> headers;  // one per group, same index
    std::optional<lmw::ui::RackLayout> rack;            // panel order per row (Spec S6.5)
    juce::String shownRackLayout;                       // Spec S7.19 U: the stored layout the rack shows
    void pollRackLayout();
    std::vector<juce::Rectangle<int>> rowBounds;  // from resized()
    int draggedPanel = -1;
    // Spec S7.14: the effects order on the Effects tab.
    std::vector<std::unique_ptr<EffectHeader>> effectHeaders;  // COMB, ENSEMBLE, DELAY, REVERB
    int draggedEffect = -1, shownEffectOrder = 0;
    // Spec S6.26: which units have an effect (followed by the timer); the unit a panel shows (its first socket's).
    lmw::dsp::UseResult shownUse;
    lmw::dsp::UseParams shownUseParams;
    void updateUse(bool force = false);
    juce::String useNote(std::string_view unit) const;
    static std::string panelUnit(const std::vector<Jack*>& jacks);
    void drawPanelFrame(juce::Graphics& g, juce::Rectangle<int> b, const std::vector<Jack*>& jacks,
                        int thickness) const;
    std::optional<juce::Rectangle<int>> effectDrop;  // the drop marker while dragging
    std::vector<int> effectPanelOrder() const;       // effectGroups indices left to right
    int effectPosition(int effect) const;            // 0..3 in the current order
    std::optional<int> findEffectDrop(int effect, juce::Point<int> where, juce::Rectangle<int>* marker) const;
    void dragEffect(int effect, juce::Point<int> where);
    void dropEffect(int effect, juce::Point<int> where);
    bool moveEffect(int effect, int position);  // false: no change
    void showEffectMenu(int effect);
    void resetEffectOrder();  // the default order (Reset layout on the Effects tab)
    std::optional<DropTarget> drop;
    void resetLayout();  // Menu › Reset layout (S6.46: was a header button)
    // Spec S6.33: Hide unused — the no-effect modules hidden on the Synth and Schematic tabs, no moving meanwhile.
    bool hideUnused = false;
    int hiddenCount = 0;            // S6.46: shown in Menu › Hide unused
    std::vector<bool> hiddenGroup;  // per Synth-tab panel, while hideUnused
    std::vector<bool> hiddenBlock;  // per Schematic block, while hideUnused
    void setHideUnused(bool on);
    void updateHidden(bool force = false);
    void showGroups();  // each panel's controls shown or hidden (tab, Hide unused)
    std::vector<juce::Component*> groupComponents(std::size_t group);

    bool groupHidden(std::size_t group) const
    {
        return hideUnused && group < hiddenGroup.size() && hiddenGroup[group];
    }

    std::vector<std::unique_ptr<Jack>> jacks;
    std::vector<std::vector<Jack*>> groupJacks;        // sockets per panel, same index as groups
    std::vector<std::vector<Jack*>> effectGroupJacks;  // Spec S7.6: sockets of the Effects tab panels
    std::optional<CableDrag> drag;
    Choice* routingChoice = nullptr;  // Spec S5.17: "Serial"/"Parallel", "Ser"/"Par" in compact view
    lmw::dsp::VcfRouting shownRouting = lmw::dsp::VcfRouting::Serial;  // Spec S5.17: redraw on change
    bool shownModular = false;  // Spec S5.47: redraw, and Routing greyed, on change
    void showModular();         // Spec S5.47: the Routing box and the OUT title follow modular mode
    std::uint32_t shownPatchVersion = 0;
    std::unique_ptr<CableLayer> cables;  // added last: on top of everything
    juce::ComboBox viewBox;              // Spec S6.34: View — Large / Normal / Compact H / V / Compact
    // Spec S6.3: contrast preset (AA / AAA / Max / Custom), kept in the user config file.
    lmw::ui::Settings settings;
    lmw::ui::theme::Palette palette;
    // Spec S7: tabs, patch name, notes and patch files.
    juce::TextButton instrumentButton{"Presets"};  // Spec S7.7, in the header left of Load...
    // Spec S6.37: the tabs as one choice box (item id = showTab index + 1, in the header's order tabOrder);
    // Ctrl+1 … Ctrl+7 and Ctrl+PageDown / PageUp (keyPressed) pick one.
    juce::ComboBox tabBox;
    // Spec S6.46: Effects and Sound routing beside the tab box; pressed while shown, a second click goes back.
    juce::TextButton effectsTabButton{"Effects"}, routingTabButton{"Sound routing"};
    int effectsBefore = 0, routingBefore = 0;  // the tab shown before each was chosen (its "back")
    void quickTab(int tab);
    // Synth, Matrix, Schematic, Synth 2, Matrix 2, Schematic 2 (S6.38), Sound routing (S6.39), Effects, Drums, Notes,
    // Assistant, Additive (S5.44: last, so Ctrl+1 … 0 keep their tabs)
    static constexpr std::array<int, 14> tabOrder{0, 2, 4,  7, 8, 9,  10,
                                                  1, 6, 12, 3, 5, 11, 13};  // S5.49: Steps after Drums
    std::vector<int> tabsHere() const;       // tabOrder without the Assistant when there is none
    bool tabKey(const juce::KeyPress& key);  // Ctrl+1 … 7, Ctrl+PageDown / PageUp; true when used

    struct TabKeys final : juce::KeyListener
    {  // on every text box (they would take Ctrl+digits)

        explicit TabKeys(LMWSynthEditor& e) : editor(e) {}

        bool keyPressed(const juce::KeyPress& k, juce::Component*) override
        {
            return editor.tabKey(k);
        }

        LMWSynthEditor& editor;
    } tabKeys{*this};

    juce::TextButton loadButton{"Load..."}, saveButton{"Save..."},
        menuButton{"Menu"},      // Spec S6.11: About, Contrast, Theme, Show keyboard
        undoButton, redoButton;  // Spec S6.14 (user 2026-11-24): directly in the header
    void updateUndoButtons();
    std::unique_ptr<MatrixView> matrix;          // Spec S6.8: the Matrix tab
    std::unique_ptr<MatrixView> fxMatrix;        // Spec S6.25: the effects matrix, Effects tab below the panels
    std::unique_ptr<SchematicView> schematic;    // Spec S6.7: the Schematic tab
    std::unique_ptr<SchematicView> fxSchematic;  // Spec S6.31: the effects page, on the Effects tab below the panels
    std::unique_ptr<ScopeView> scopeView;        // Spec S6.32: the oscilloscope's screen in the SCOPE panel
    juce::ToggleButton scopeOnButton{"On"};      // Spec S6.32: its on / off (as Menu > Scope)
    int scopeGroup = -1;                         // the SCOPE panel's group
    int sinesGroup = -1;                         // Spec S5.34: SINES
    // Spec S5.43: the ENV panels' groups, their drawings; the page shown (kept in the config file).
    std::array<int, 4> envGroups{-1, -1, -1, -1};  // ENV 3, 4: S5.53
    std::array<std::unique_ptr<EnvDrawing>, 4> envDrawings;
    static constexpr std::array<const char*, 3> envPageTitles{"Basic", "Shape", "Time"};
    void setEnvPage(int env, int page);

    int envOfGroup(int group) const
    {
        const auto it = std::find(envGroups.begin(), envGroups.end(), group);
        return group < 0 || it == envGroups.end() ? -1 : static_cast<int>(it - envGroups.begin());
    }

    // Spec S5.35: SEQ — 16 note faders (half a column each) with a Gate (On / Tie / Off) and an Accent button under
    // each, the settings on the right, Run in the title bar; the playing step's Gate button lit.
    int seqGroup = -1;

    class StepButton final : public juce::TextButton
    {
    public:
        StepButton(juce::RangedAudioParameter& p, juce::StringArray shown) : param(p), texts(std::move(shown))
        {
            setClickingTogglesState(false);
            onClick = [this]
            {
                const int count = texts.size(), now = index();
                param.beginChangeGesture();
                param.setValueNotifyingHost(param.convertTo0to1(static_cast<float>((now + 1) % count)));
                param.endChangeGesture();
                refresh();
            };
        }

        int index() const
        {
            return juce::roundToInt(param.convertFrom0to1(param.getValue()));
        }

        void refresh()
        {
            if (const auto t = texts[index()]; t != getButtonText())
            {
                setButtonText(t);
            }
        }

        juce::RangedAudioParameter& param;

    private:
        juce::StringArray texts;
    };

    int seq2Group = -1;  // Spec S5.36: SEQ 2
    std::array<std::array<Fader*, 16>, 2> seqNoteFaders{};
    std::array<std::vector<std::unique_ptr<StepButton>>, 2> seqGateButtons, seqAccentButtons;
    juce::TextButton seqRunButton{"Run"};
    std::array<int, 2> shownSeqStep{-2, -2};
    // Spec S5.36 (user 2026-11-29: "collapsing the sequencers if not used to a 1 unit width"): SEQ while not running
    // and without cables, SEQ 2 while off and without cables, shrink to one column (title, Run / On); a click opens
    // one until it is used (then it collapses again once unused).
    std::array<bool, 4> seqOpened{false, false, false,
                                  false};  // SEQ, SEQ 2, PLAYER (S5.37: collapsed without a file), SINES (S5.42)
    // Spec S5.37: PLAYER — file info, Load..., Play / Stop, a position bar (click or drag to jump); Tempo, Transpose,
    // Loop over Target as items; S5.45: Rec, Save take..., Quantise; BPM, Overdub over Click, Count-in over Record.
    int playerGroup = -1;
    int resGroup = -1;       // Spec S5.38: RESONATOR
    int additiveGroup = -1;  // Spec S5.44: ADDITIVE
    int fm6Group = -1;       // Spec S5.50: FM 6

    struct ButtonColumn final : juce::Component
    {  // S5.44: a button in the middle of a panel column

        ButtonColumn()
        {
            addAndMakeVisible(button);
        }

        void resized() override
        {
            button.setBounds(getLocalBounds().withSizeKeepingCentre(getWidth() - 4, std::min(getHeight(), 30)));
        }

        juce::TextButton button{"Edit..."};
    } additiveEdit, fm6Edit;  // S5.44, S5.50: open the Additive and the FM 6 tab

    std::unique_ptr<ScaleButton> scaleButton;  // S5.55

    // Spec S5.49 (Phase 108): the STEPS panel — a box per track (its number filled while it plays a step; the 16
    // sockets lie on top), Run and Edit... at the right; a double-click opens the Steps tab at that track.
    int stepsGroup = -1;

    class StepsPanel final : public juce::Component, public juce::TooltipClient
    {
    public:
        StepsPanel();
        void paint(juce::Graphics&) override;
        void resized() override;

        void mouseDoubleClick(const juce::MouseEvent& e) override
        {
            if (open)
            {
                open(trackAt(e.getPosition().y));
            }
        }

        juce::String getTooltip() override
        {
            return "STEPS: four tracks of steps with their own lengths. Double-click a track: the Steps tab";
        }

        juce::Rectangle<int> trackBox(int t) const;  // local coordinates
        juce::Rectangle<int> socketArea(int t, int k) const;
        void show(bool running, const std::array<bool, 4>& on);
        std::function<void(int track)> open;
        juce::TextButton run{"Run"}, edit{"Edit..."};

    private:
        int trackAt(int y) const
        {
            return std::clamp(y * 4 / std::max(1, getHeight()), 0, 3);
        }

        int gridW() const
        {
            return getWidth() * 3 / 4;
        }

        std::array<bool, 4> lit{};
    } stepsPanel;

    void openStepsTab(int track);                // -1: the track selected there
    std::unique_ptr<DrumsView> drumsView;        // Spec S5.39: the Drums tab (tab 6)
    std::unique_ptr<Fm6View> fm6View;            // Spec S5.50 (Phase 110): the FM 6 tab (tab 13)
    std::unique_ptr<StepsView> stepsView;        // Spec S5.49 (Phase 102): the Steps tab (tab 12)
    std::unique_ptr<AdditiveView> additiveView;  // Spec S5.44: the Additive tab (tab 11)
    std::unique_ptr<RoutingView> routingView;    // Spec S6.39: the Sound routing page (tab 10)
    friend class RoutingView;

    class PositionBar final : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        explicit PositionBar(LMWSynthEditor& e) : editor(e)
        {
            setTooltip("Where the file is: click or drag to jump");
        }

        void paint(juce::Graphics&) override;

        void mouseDown(const juce::MouseEvent& m) override
        {
            jump(m);
        }

        void mouseDrag(const juce::MouseEvent& m) override
        {
            jump(m);
        }

    private:
        void jump(const juce::MouseEvent& m);
        LMWSynthEditor& editor;
    };

    juce::Label playerInfo;
    juce::TextButton playerLoadButton{"Load..."}, playerPlayButton{"Play"};

    // Spec S5.45: Rec (a red dot and the text), Save take..., Quantise (a menu: 1/8, 1/16, 1/32).
    class RecButton final : public juce::TextButton
    {
    public:
        RecButton() : juce::TextButton("Rec") {}

        void paintButton(juce::Graphics& g, bool over, bool down) override;
    };

    RecButton playerRecButton;
    juce::TextButton playerSaveButton{"Save take..."}, playerQuantiseButton{"Quantise"};
    void saveTakeChooser();
    void askRecovery();  // S5.45: a take a crash left behind
    std::unique_ptr<PositionBar> playerBar;
    std::uint32_t shownPlayerVersion = 0;
    void loadPlayerFileChooser();
    void updateSeqCollapse();
    void openSeqPanel(int group);
    bool seqCabled(int which) const;
    void toggleSeqRun();
    std::array<Fader*, 9> sinesFaders{};
    int shownSinesSet = -1;  // the labels follow the set
    // Spec S5.42: the SINES panel shows VCO 1, 2 or 3's registration (a view, not stored); with Same as VCO 1 the
    // faders show VCO 1's, greyed. sinesSource(): the registration the faders are bound to.
    void showSinesBank(int vco);
    int sinesSource() const;
    int sinesShown = 0, sinesBound = -1;
    Choice* sinesVcoChoice = nullptr;
    Choice* sinesSetChoice = nullptr;
    Choice* sinesLinkChoice = nullptr;
    Fader* sinesChainFader = nullptr;
    // Spec S5.48: OPERATOR — the Op FM settings of the VCO chosen in its VCO box (only VCOs on Op FM can be chosen).
    int operatorGroup = -1;
    int operatorShown = 0;
    Choice* operatorVcoChoice = nullptr;
    Choice* operatorRatioChoice = nullptr;
    std::array<Fader*, 3> operatorFaders{};  // Fine, Index, Feedback
    void showOperator(int vco);
    bool operatorInUse() const;
    void setScope(bool on);
    std::unique_ptr<class AssistantView> assistant;  // Spec S12: the Assistant tab (standalone only)
    // Spec S7.4: the Effects tab — fixed panels (not part of the rack), one so far: REVERB.
    std::vector<Group> effectGroups;
    std::vector<juce::Component*> effectComponents;                       // shown only on the Effects tab
    std::map<juce::String, std::unique_ptr<PresetButton>> effectPresets;  // Spec S7.5: COMB, DELAY, REVERB titles
    // Spec S5.33: LAYER (Synth 2). Since S6.39 its controls are on the Sound routing page (RoutingView); no panel on
    // the Effects tab any more (layerGroup stays -1).
    int layerGroup = -1;
    std::uint32_t shownLayerVersion = 0;
    int shownSplitKey = -1;
    void showLayerMenu(juce::Component* target = nullptr);  // S6.39: from the Sound routing page
    int instrumentPaneGroup = 0, layerPaneGroup = 0;        // S7.22 F: the group the preset panes show first
    void swapLayer();
    juce::String layerLabel() const;
    juce::Label patchLabel;
    juce::Label loadLabel;                       // Spec S6.28: "CPU 7 %"
    LimitLamp outLamp{"OUT"}, mainLamp{"MAIN"};  // Spec S5.31
    int outGroup = -1;                           // the OUT panel's group (for its lamp)
    void updateLoadLabel();
    void showAbout();
    juce::TextEditor notesEditor;
    juce::TextEditor rangeLine;      // Spec S7.21: where the loaded instrument sounds most natural, above the notes; B:
                                     // origin, history, how played (read only)
    juce::Rectangle<int> notesArea;  // both together
    void showRangeLine();
    int currentTab = 0;
    std::uint32_t shownPatchFile = 0;
    std::unique_ptr<juce::FileChooser> chooser;
    // While any LMW editor is open, the LMW look is JUCE's default too, so top-level windows we open
    // (file chooser, alerts) are black on white also inside a DAW. Each plugin binary has its own JUCE,
    // so this does not touch the host or other plugins.
    juce::SharedResourcePointer<LMWLookAndFeel> defaultLook;
    inline static int openEditors = 0;  // message thread only

    // On-screen keyboard drawn with the palette: a pressed key is filled with a colour that meets the
    // chosen contrast against the keys around it (darker on white keys, lighter on black keys; inverted
    // at Max), its note name in black or white, and hover is an outline instead of a grey tint.
    class Keyboard final : public juce::MidiKeyboardComponent
    {
    public:
        Keyboard(juce::MidiKeyboardState& s, const lmw::ui::theme::Palette& p)
            : juce::MidiKeyboardComponent(s, horizontalKeyboard), pal(p)
        {
        }

        void drawWhiteNote(int note, juce::Graphics&, juce::Rectangle<float> area, bool isDown, bool isOver,
                           juce::Colour lineColour, juce::Colour textColour) override;
        void drawBlackNote(int note, juce::Graphics&, juce::Rectangle<float> area, bool isDown, bool isOver,
                           juce::Colour noteFillColour) override;
        // Octave scroll arrows: solid black (JUCE draws them at 40 % opacity, ~2.8:1), hover = outline.
        void drawUpDownButton(juce::Graphics&, int w, int h, bool isMouseOver, bool isButtonPressed,
                              bool movesOctavesUp) override;
        // Spec S3.2 (found 2026-11-24): notes held on the computer keys keep sounding when the focus moves to a
        // button or menu of LMW-Synth (choosing a preset while playing); JUCE released them on every focus loss.
        // They are released when the focus goes to a text box or to another program.
        void focusLost(FocusChangeType) override;
        bool keyStateChanged(bool isKeyDown) override;
        // Called by the editor's timer: while computer keys are held without the focus, follows the keys (a key
        // released while a menu was open), and releases them all when LMW-Synth is no longer in front.
        void followHeldKeys();

        // Spec S5.33: in a split mode the split key's left edge is marked (a line and "split"); -1 = none.
        void setSplitKey(int note)
        {
            if (note != splitKey)
            {
                splitKey = note;
                repaint();
            }
        }

        void paintOverChildren(juce::Graphics&) override;

    private:
        int splitKey = -1;
        static bool anyNoteKeyDown();
        const lmw::ui::theme::Palette& pal;
        bool held = false;  // notes from the computer keys may be sounding
    };

    Keyboard keyboard;

    // Spec S3.2 (user 2026-11-28): while a socket menu with level faders is open, the computer keys still play
    // notes. A menu window ignores the keys it does not use and passes them nowhere (it has no parent), so this
    // listener, attached to the menu window by its level rows, hands them to the keyboard. Since 2026-11-29 the
    // editor's timer attaches it to every open menu (header Presets, Menu, panel presets, choice boxes).
    struct MenuNoteKeys final : juce::KeyListener
    {
        explicit MenuNoteKeys(LMWSynthEditor& e) : editor(e) {}

        bool keyPressed(const juce::KeyPress& key, juce::Component*) override;
        bool keyStateChanged(bool isKeyDown, juce::Component*) override;
        LMWSynthEditor& editor;
    };

    MenuNoteKeys menuNoteKeys{*this};
    bool keyboardShown = true;                 // Spec S6.12
    juce::TextButton keyboardButton;           // "▾ keyboard" / "▴ keyboard"
    juce::TooltipWindow tooltips{this, 2000};  // hover texts appear after 2 s

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(LMWSynthEditor)
};
