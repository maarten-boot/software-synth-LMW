// SPDX-License-Identifier: AGPL-3.0-or-later
// LMWSynthEditor: config, menus, themes, contrast, About (Spec S2.5: split from PluginEditor.cpp, code unchanged).
#include "ChangesText.h"  // generated from architecture/Changes.md
#include "TermsView.h"
#include "SocketRing.h"
#include "PluginEditor.h"
#include "ThemeInk.h"
#include "ProcessMemory.h"
#include "AssistantView.h"
#include "AssistantSettings.h"
#include "KeyStore.h"
#if JUCE_LINUX || JUCE_MAC || JUCE_BSD
#include <sys/stat.h>
#endif
#include "ThemeDialog.h"
#include "app/InstrumentPresets.h"
#include "app/Tutorial.h"
#include "ui/Theme.h"
#include "ui/CableEdit.h"
#include "LMWVersion.h"
#include "SessionRecorder.h"
#include "NinePService.h"
#include "EditorShared.h"

// ---- Spec S6.3: contrast settings and config file ----

juce::File LMWSynthEditor::configFile()
{
    const auto base = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory);
#if JUCE_MAC
    return base.getChildFile("Application Support/LMW-Synth/config.ini");
#else
    return base.getChildFile("LMW-Synth/config.ini");  // Linux: ~/.config/..., Windows: %APPDATA%\\...
#endif
}

void LMWSynthEditor::saveConfig() const
{
    const auto file = configFile();
    file.getParentDirectory().createDirectory();
    auto s = settings;
    if (auto* rec = processor.session())
    {
        s.sessionRecord = rec->enabled();  // Spec S7.19: 9P may have switched it
    }
    file.replaceWithText(juce::String(lmw::ui::writeConfig(s)));
#if JUCE_LINUX || JUCE_MAC || JUCE_BSD
    // Spec S12.6: with the API key in it, the file is the user's only.
    if (!settings.assistantKey.empty())
    {
        ::chmod(file.getFullPathName().toRawUTF8(), 0600);
    }
#endif
}

// ---- Spec S12.6: the Assistant settings ----

std::string LMWSynthEditor::assistantKey()
{
    const bool keychain =
        settings.assistantStore == "keychain" || (settings.assistantStore.empty() && lmw::keystore::available());
    if (!keychain)
    {
        return settings.assistantKey;
    }
    if (!keyCache)
    {
        std::string error;
        keyCache = lmw::keystore::load(error).value_or(std::string());
    }
    return *keyCache;
}

void LMWSynthEditor::showAssistantSettings()
{
    if (assistantWindow != nullptr)
    {
        assistantWindow->toFront(true);
        return;
    }
    AssistantSettings::Values v;
    const bool hasKeychain = lmw::keystore::available();
    v.store = settings.assistantStore.empty() ? (hasKeychain ? "keychain" : "file") : settings.assistantStore;
    v.key = assistantKey();
    if (!settings.assistantModel.empty())
    {
        v.model = settings.assistantModel;
    }
    if (!settings.assistantEffort.empty())
    {
        v.effort = settings.assistantEffort;
    }
    v.limit = settings.assistantLimit.value_or(2.0);
    auto dialog = std::make_unique<AssistantSettings>(v, hasKeychain, AssistantView::privacyText());
    juce::Component::SafePointer<LMWSynthEditor> safe(this);
    const auto close = [safe]
    {
        if (safe != nullptr && safe->assistantWindow != nullptr)
        {
            safe->assistantWindow->exitModalState(0);
        }
    };
    dialog->onCancel = close;
    dialog->onHowTo = [safe]
    {
        if (safe != nullptr)
        {
            safe->showLesson(12);
        }
    };
    dialog->onOk = [safe, close](const AssistantSettings::Values& n)
    {
        if (safe == nullptr)
        {
            return;
        }
        auto& s = safe->settings;
        std::string error;
        if (n.store == "keychain")
        {
            const bool ok = n.key.empty() ? lmw::keystore::clear(error) : lmw::keystore::save(n.key, error);
            if (!ok)
            {  // keep the dialog open: the musician can choose the file
                juce::AlertWindow::showAsync(
                    juce::MessageBoxOptions()
                        .withIconType(juce::MessageBoxIconType::NoIcon)
                        .withTitle("Key not saved")
                        .withMessage(juce::String::fromUTF8(error.c_str()) +
                                     "\n\nChoose \"the settings file\" to keep the key there instead.")
                        .withButton("OK", 1)
                        .withAssociatedComponent(safe->assistantWindow.getComponent()),
                    nullptr);
                return;
            }
            s.assistantKey.clear();
        }
        else
        {
            s.assistantKey = n.key;
            if (lmw::keystore::available())
            {
                lmw::keystore::clear(error);  // not in two places
            }
        }
        s.assistantStore = n.store;
        s.assistantModel = n.model;
        s.assistantEffort = n.effort;
        s.assistantLimit = n.limit;
        safe->keyCache = n.key;
        safe->saveConfig();
        if (safe->assistant)
        {
            safe->assistant->ready();
        }
        close();
    };
    juce::DialogWindow::LaunchOptions o;
    o.dialogTitle = "Assistant settings";
    o.dialogBackgroundColour = lmw::app::kBg;
    o.content.setOwned(dialog.release());
    o.componentToCentreAround = this;
    o.escapeKeyTriggersCloseButton = true;
    o.useNativeTitleBar = false;
    o.resizable = false;
    assistantWindow = o.launchAsync();
    if (assistantWindow != nullptr)
    {
        assistantWindow->setLookAndFeel(&lookAndFeel);
    }
}

// A tutorial lesson as text in its own window (Spec S12.6: "How to get a key"); the notes stay as they are.
void LMWSynthEditor::showLesson(int number)
{
    if (lessonWindow != nullptr)
    {
        lessonWindow->toFront(true);
        return;
    }
    auto text = std::make_unique<juce::TextEditor>();
    text->setMultiLine(true, true);
    text->setReadOnly(true);
    text->setCaretVisible(false);
    text->setScrollbarsShown(true);
    text->setFont(juce::FontOptions(16.0f));
    text->setColour(juce::TextEditor::backgroundColourId, lmw::app::kBg);
    text->setColour(juce::TextEditor::textColourId, lmw::app::kFg);
    text->setText(juce::String::fromUTF8(lmw::tutorial::plain(lmw::tutorial::section(number)).c_str()), false);
    text->setTitle("Tutorial lesson " + juce::String(number));
    text->setSize(760, 560);
    juce::DialogWindow::LaunchOptions o;
    o.dialogTitle = juce::String::fromUTF8(lmw::tutorial::title(number).c_str());
    o.dialogBackgroundColour = lmw::app::kBg;
    o.content.setOwned(text.release());
    o.componentToCentreAround = this;
    o.escapeKeyTriggersCloseButton = true;
    lessonWindow = launchTextWindow(o, 2);
}

// Spec S6.11 (user 2026-11-24: "add a change history to the options menu", what's new per version): Changes.md
// of this build as text in its own window, newest first; the headings and list marks as plain text.
void LMWSynthEditor::showChanges()
{
    if (changesWindow != nullptr)
    {
        changesWindow->toFront(true);
        return;
    }
    std::string md;
    for (const char* part : lmw::changes::textParts)
    {
        md += part;
    }
    if (const auto first = md.find("\n## "); first != std::string::npos)
    {
        md.erase(0, first + 1);  // no file title / intro
    }
    auto text = std::make_unique<juce::TextEditor>();
    text->setMultiLine(true, true);
    text->setReadOnly(true);
    text->setCaretVisible(false);
    text->setScrollbarsShown(true);
    text->setFont(juce::FontOptions(16.0f));
    text->setColour(juce::TextEditor::backgroundColourId, lmw::app::kBg);
    text->setColour(juce::TextEditor::textColourId, lmw::app::kFg);
    text->setText(juce::String::fromUTF8(lmw::tutorial::plain(md).c_str()), false);
    text->setTitle("Change history");
    text->setSize(820, 600);
    juce::DialogWindow::LaunchOptions o;
    o.dialogTitle = "LMW-Synth change history";
    o.dialogBackgroundColour = lmw::app::kBg;
    o.content.setOwned(text.release());
    o.componentToCentreAround = this;
    o.escapeKeyTriggersCloseButton = true;
    changesWindow = launchTextWindow(o, 1);
}

// Spec S6.42 (B a, C a, D a): a text window. Linux: the window manager's frame (as the main window, S6.16: any
// edge or corner, maximise); macOS / Windows: the LMW frame with a visible corner grip (JUCE's 4 px edge alone
// could not be found). Opened at the size kept in config.ini, fitted to the screen, at least 420 x 320.
juce::DialogWindow* LMWSynthEditor::launchTextWindow(juce::DialogWindow::LaunchOptions& o, int which)
{
    auto* content = o.content.get();
    const auto saved = settings.textWindow[static_cast<std::size_t>(which)];
    int w = saved.first > 0 ? saved.first : content->getWidth(),
        h = saved.first > 0 ? saved.second : content->getHeight();
    if (const auto* d = juce::Desktop::getInstance().getDisplays().getDisplayForRect(getScreenBounds()))
    {
        const auto area = d->userArea;
        w = std::min(w, area.getWidth() - 40);
        h = std::min(h, area.getHeight() - 80);  // room for the title bar
    }
    content->setSize(std::max(w, lmw::ui::textWindowMinW), std::max(h, lmw::ui::textWindowMinH));
#if JUCE_LINUX
    o.useNativeTitleBar = true;
    o.useBottomRightCornerResizer = false;
#else
    o.useNativeTitleBar = false;
    o.useBottomRightCornerResizer = true;
#endif
    o.resizable = true;
    auto* window = o.launchAsync();
    if (window == nullptr)
    {
        return nullptr;
    }
    window->setLookAndFeel(&lookAndFeel);
    window->setResizeLimits(lmw::ui::textWindowMinW, lmw::ui::textWindowMinH, 10000, 10000);
    auto& keeper = textWindowKeepers[static_cast<std::size_t>(which)];
    if (keeper == nullptr)
    {
        keeper = std::make_unique<TextWindowKeeper>(*this, which);
    }
    content->addComponentListener(keeper.get());
    return window;
}

void LMWSynthEditor::TextWindowKeeper::componentMovedOrResized(juce::Component& c, bool, bool wasResized)
{
    if (!wasResized || c.getWidth() < lmw::ui::textWindowMinW / 2)
    {
        return;  // ignore the layout pass before it shows
    }
    editor.settings.textWindow[static_cast<std::size_t>(which)] = {std::max(c.getWidth(), lmw::ui::textWindowMinW),
                                                                   std::max(c.getHeight(), lmw::ui::textWindowMinH)};
}

void LMWSynthEditor::TextWindowKeeper::componentBeingDeleted(juce::Component& c)
{
    c.removeComponentListener(this);
    editor.saveConfig();  // the size, once, when the window closes
}

// Spec S7.10 (Phase 27b): the Terms window — Find, "N of M terms", Show all, the terms by topic, See also.
void LMWSynthEditor::showTerms()
{
    if (termsWindow != nullptr)
    {
        termsWindow->toFront(true);
        return;
    }
    auto view = std::make_unique<TermsView>();
    auto* raw = view.get();
    juce::DialogWindow::LaunchOptions o;
    o.dialogTitle = "LMW-Synth terms";
    o.dialogBackgroundColour = lmw::app::kBg;
    o.content.setOwned(view.release());
    o.componentToCentreAround = this;
    o.escapeKeyTriggersCloseButton = true;
    termsWindow = launchTextWindow(o, 0);
    if (termsWindow == nullptr)
    {
        return;
    }
    juce::Component::SafePointer<TermsView> safe(raw);
    juce::MessageManager::callAsync(
        [safe]
        {
            if (safe != nullptr)
            {
                safe->findField().grabKeyboardFocus();
            }
        });
}

// Spec S6.11: the menu (header button; the same items in the standalone window's Options menu).
void LMWSynthEditor::addMenuItems(juce::PopupMenu& m) const
{
    {  // Spec S6.14: named, greyed when there is nothing
        const auto& h = processor.steps();
        juce::PopupMenu::Item undo(h.canUndo() ? "Undo " + juce::String::fromUTF8(h.undoName().c_str())
                                               : juce::String("Undo"));
        undo.itemID = menuFirstId + 51;
        undo.isEnabled = h.canUndo();
        undo.shortcutKeyDescription =
            juce::KeyPress('z', juce::ModifierKeys::commandModifier, 0).getTextDescriptionWithIcons();
        m.addItem(undo);
        juce::PopupMenu::Item redo(h.canRedo() ? "Redo " + juce::String::fromUTF8(h.redoName().c_str())
                                               : juce::String("Redo"));
        redo.itemID = menuFirstId + 52;
        redo.isEnabled = h.canRedo();
        redo.shortcutKeyDescription =
            juce::KeyPress('z', juce::ModifierKeys::commandModifier | juce::ModifierKeys::shiftModifier, 0)
                .getTextDescriptionWithIcons();
        m.addItem(redo);
        m.addSeparator();
    }
    {  // Spec S6.46: was a header button; what it resets follows the tab
        const juce::String what = currentTab == 1                 ? " (effects order)"
                                  : currentTab == 4               ? " (symbols)"
                                  : rack && rack->hasOwnDefault() ? " (my default)"
                                                                  : juce::String();
        m.addItem(menuFirstId + 85, "Reset layout" + what);
        m.addSeparator();
    }
    m.addItem(menuFirstId + 1, "About LMW-Synth...");
    m.addItem(menuFirstId + 2, "Change history...");  // what changed in each version
    m.addItem(menuFirstId + 3, "Terms...");           // Spec S7.10: the words LMW-Synth uses
    juce::PopupMenu contrast;                         // Spec S6.3, ticked: the current one
    const auto c = settings.contrast;
    contrast.addItem(menuFirstId + 11, "AA 4.5:1", true, c == lmw::ui::ContrastPreset::AA);
    contrast.addItem(menuFirstId + 12, "AAA 7:1", true, c == lmw::ui::ContrastPreset::AAA);
    contrast.addItem(menuFirstId + 13, "Max 21:1", true, c == lmw::ui::ContrastPreset::Max);
    char text[48];
    if (c == lmw::ui::ContrastPreset::Custom)  // Spec S6.42 (G a): a ratio under AA says so
    {
        std::snprintf(text, sizeof text,
                      settings.customRatio < 4.5 ? "Custom %.1f:1 (below AA)..." : "Custom %.1f:1...",
                      settings.customRatio);
    }
    else
    {
        std::snprintf(text, sizeof text, "Custom...");
    }
    contrast.addItem(menuFirstId + 14, text, true, c == lmw::ui::ContrastPreset::Custom);
    m.addSubMenu("Contrast", contrast);
    juce::PopupMenu theme;  // Spec S6.13
    using lmw::ui::theme::ThemePreset;
    for (int t = 0; t < 4; ++t)
    {
        const auto n = lmw::ui::theme::themeNames[static_cast<std::size_t>(t)];
        theme.addItem(menuFirstId + 31 + t, juce::String(n.data(), n.size()), true,
                      static_cast<int>(settings.theme) == t);
    }
    theme.addSeparator();  // Spec S6.29: the dark themes, and following the system
    for (int t = 4; t < 7; ++t)
    {
        const auto n = lmw::ui::theme::themeLabels[static_cast<std::size_t>(t)];
        theme.addItem(menuFirstId + 57 + t, juce::String(n.data(), n.size()), true,
                      static_cast<int>(settings.theme) == t);
    }
    if (settings.theme == ThemePreset::Custom && settings.themeName.empty())
    {
        theme.addItem(menuFirstId + 35, "Custom", true, true);
    }
    const auto saved = themeFiles();  // Spec S6.13: the user's named themes
    if (!saved.isEmpty())
    {
        theme.addSectionHeader("Your themes");
        for (int i = 0; i < saved.size() && i < 100; ++i)
        {
            const auto n = saved[i].getFileNameWithoutExtension();
            theme.addItem(menuFirstId + 100 + i, n, true,
                          settings.theme == ThemePreset::Custom && juce::String(settings.themeName) == n);
        }
    }
    theme.addSeparator();
    theme.addItem(menuFirstId + 40, "Panel gradient", true, settings.panelGradient);  // Spec S6.30
    theme.addSeparator();
    theme.addItem(menuFirstId + 36, "Edit colours...");
    theme.addItem(menuFirstId + 38, "Save theme as...");
    if (!saved.isEmpty())
    {
        juce::PopupMenu del;
        for (int i = 0; i < saved.size() && i < 100; ++i)
        {
            del.addItem(menuFirstId + 200 + i, saved[i].getFileNameWithoutExtension());
        }
        theme.addSubMenu("Delete theme", del);
    }
    if (themeFolder().isDirectory())
    {
        theme.addItem(menuFirstId + 39, "Show themes folder");
    }
    if (settings.theme != ThemePreset::Default)
    {
        theme.addItem(menuFirstId + 37, "Reset to default");
    }
    m.addSubMenu("Theme", theme);
    juce::PopupMenu::Item keys("Show keyboard");  // Spec S6.12
    keys.itemID = menuFirstId + 21;
    keys.isTicked = keyboardShown;
    keys.shortcutKeyDescription =
        juce::KeyPress('k', juce::ModifierKeys::commandModifier, 0).getTextDescriptionWithIcons();
    m.addItem(keys);
    m.addItem(menuFirstId + 22, "Show fader scales", true, settings.showScales);  // Spec S6.20: beginner aids
    m.addItem(menuFirstId + 23, "Show socket rings", true, settings.socketRings);
    m.addItem(menuFirstId + 24, "Scope", true, settings.scope);  // Spec S6.32: the oscilloscope
    m.addItem(menuFirstId + 25,
              hideUnused ? "Hide unused (" + juce::String(hiddenCount) + " hidden)" : juce::String("Hide unused"), true,
              hideUnused);  // Spec S6.33; S6.46: no header button any more
    {                       // Spec S6.34: also in the header's View box
        juce::PopupMenu size;
        for (const auto v : lmw::ui::viewSizes)
        {
            size.addItem(menuFirstId + 71 + static_cast<int>(v), lmw::ui::viewSizeLabel(v), true, viewSize == v);
        }
        m.addSubMenu("View size", size);
        juce::PopupMenu gap;
        for (std::size_t i = 0; i < lmw::ui::panelGaps.size(); ++i)
        {
            gap.addItem(menuFirstId + 26 + static_cast<int>(i), juce::String(lmw::ui::panelGaps[i]) + " px", true,
                        panelGap == lmw::ui::panelGaps[i]);
        }
        m.addSubMenu("Panel gap", gap);
    }
    {  // Spec S6.44: own default layout (config file)
        juce::PopupMenu layout;
        const bool own = rack->hasOwnDefault();
        layout.addItem(menuFirstId + 81, "Save as my default", !own || rack->rows() != rack->startRows());
        layout.addItem(menuFirstId + 82, "Use my default", own && (hideUnused || rack->rows() != rack->startRows()));
        layout.addItem(menuFirstId + 83, "Factory layout", hideUnused || !rack->isDefault());
        layout.addItem(menuFirstId + 84, "Forget my default", own);
        m.addSubMenu("Layout", layout);
    }
    if (auto* s = processor.session())
    {  // Spec S7.19 (standalone)
        juce::PopupMenu session;
        session.addItem(menuFirstId + 91, "Record sessions", true, s->enabled());
        session.addItem(menuFirstId + 95,
                        s->thisSessionFile() != juce::File() ? "Replay this session" : "Replay last session",
                        s->replayCurrent() != juce::File());  // S7.19 AP–AR: the same items as the Session button
        session.addItem(menuFirstId + 92, "Replay other...");
        session.addItem(menuFirstId + 93, "Exit replay", s->replaying());
        session.addItem(menuFirstId + 94, "Open sessions folder");
        m.addSubMenu("Session", session);
    }
    if (assistant)
    {
        m.addItem(menuFirstId + 41, "Assistant settings...");  // Spec S12.6 (standalone)
    }
}

// Spec S6.44: Menu > Layout. 1 Save as my default, 2 Use my default, 3 Factory layout, 4 Forget my default.
void LMWSynthEditor::layoutMenu(int item)
{
    if (item == 1)
    {
        settings.layout = rack->serialize();
        rack->setOwnDefault(settings.layout);
        saveConfig();
    }
    else if (item == 4)
    {
        settings.layout.clear();
        rack->clearOwnDefault();
        saveConfig();
    }
    else
    {
        if (hideUnused)
        {
            setHideUnused(false);  // S6.33: the full view, as Reset layout
        }
        if (item == 2)
        {
            rack->reset();
        }
        else
        {
            rack->resetFactory();
        }
        layoutChanged(-1);
    }
}

// Spec S6.46 (was the header's Reset layout button): the Synth tab's panels to the own default (S6.44) or the
// factory layout; the Schematic's symbols; on the Effects tab the effects order and the effects Schematic.
void LMWSynthEditor::resetLayout()
{
    if (hideUnused && (currentTab == 0 || currentTab == 4))
    {
        setHideUnused(false);
        return;
    }  // S6.33: the full view
    if (currentTab == 4)
    {
        schematic->resetLayout();
        return;
    }  // Spec S6.7: the schematic's blocks
    if (currentTab == 1)
    {                        // Spec S7.14 (user 2026-11-26): the effects order,
        resetEffectOrder();  // S6.31: and the effects Schematic's places
        fxSchematic->resetLayout();
        return;
    }
    rack->reset();
    layoutChanged(-1);
}

void LMWSynthEditor::handleMenuItem(int id)
{
    switch (id - menuFirstId)
    {
        case 1: showAbout(); break;
        case 2: showChanges(); break;
        case 3: showTerms(); break;
        case 11:
        case 12:
        case 13:
            settings.contrast = static_cast<lmw::ui::ContrastPreset>(id - menuFirstId - 11);
            applyContrast();
            break;
        case 14: askCustomRatio(); break;
        case 21: setKeyboardShown(!keyboardShown); break;
        case 22:
            settings.showScales = !settings.showScales;
            saveConfig();
            applyAids();
            break;  // Spec S6.20
        case 23:
            settings.socketRings = !settings.socketRings;
            saveConfig();
            applyAids();
            break;
        case 24: setScope(!settings.scope); break;   // Spec S6.32
        case 85: resetLayout(); break;               // Spec S6.46
        case 25: setHideUnused(!hideUnused); break;  // Spec S6.33
        case 26:
        case 27:
        case 28:
        case 29: setPanelGap(lmw::ui::panelGaps[static_cast<std::size_t>(id - menuFirstId - 26)]); break;  // S6.34
        case 71:
        case 72:
        case 73:
        case 74:
        case 75:  // Spec S6.34: View size
            viewBox.setSelectedId(id - menuFirstId - 71 + 1, juce::sendNotificationSync);
            break;
        case 81:
        case 82:
        case 83:
        case 84: layoutMenu(id - menuFirstId - 80); break;  // Spec S6.44
        case 40:
            settings.panelGradient = !settings.panelGradient;
            saveConfig();
            repaint();
            if (rackArea)
            {
                rackArea->repaint();
            }
            break;  // S6.30
        case 91:
        case 92:
        case 93:
        case 94:
        case 95: sessionMenu(id - menuFirstId - 90); break;  // Spec S7.19
        case 51: undoStep(); break;
        case 52: redoStep(); break;
        case 41: showAssistantSettings(); break;
        case 31:
        case 32:
        case 33:
        case 34:  // Spec S6.13: a theme preset
        case 61:
        case 62:
        case 63:  // S6.29: Dark, Dark high contrast, Follow system
            settings.theme =
                static_cast<lmw::ui::theme::ThemePreset>(id - menuFirstId - (id - menuFirstId >= 61 ? 57 : 31));
            settings.themeName.clear();
            applyContrast();
            break;
        case 36: editColours(); break;
        case 37:
            settings.theme = lmw::ui::theme::ThemePreset::Default;
            settings.custom = {};
            settings.customOpacity.reset();
            settings.themeName.clear();
            applyContrast();
            break;
        case 38: saveThemeAs(); break;
        case 39: themeFolder().revealToUser(); break;
        default:
            if (id >= menuFirstId + 100 && id < menuFirstId + 300)
            {  // a saved theme: use / delete
                const auto saved = themeFiles();
                const int i = (id - menuFirstId) % 100;
                if (i >= saved.size())
                {
                    break;
                }
                const auto f = saved[i];
                if (id < menuFirstId + 200)
                {
                    applySavedTheme(f);
                    break;
                }
                juce::AlertWindow::showAsync(
                    juce::MessageBoxOptions()
                        .withIconType(juce::MessageBoxIconType::NoIcon)
                        .withTitle("Delete theme")
                        .withMessage("Delete the theme \"" + f.getFileNameWithoutExtension() + "\"?")
                        .withButton("Delete", 1)
                        .withButton("Cancel", 0)
                        .withAssociatedComponent(this),
                    [safe = juce::Component::SafePointer<LMWSynthEditor>(this), f](int r)
                    {
                        if (r != 1 || safe == nullptr)
                        {
                            return;
                        }
                        f.deleteFile();
                        if (juce::String(safe->settings.themeName) == f.getFileNameWithoutExtension())
                        {
                            safe->settings.themeName.clear();  // the colours stay, as Custom
                            safe->applyContrast();
                        }
                    });
            }
            break;
    }
}

// Spec S6.13: an edit makes the theme Custom, starting from the colours shown; it is no longer a saved theme.
void LMWSynthEditor::makeThemeCustom()
{
    auto& s = settings;
    if (s.theme != lmw::ui::theme::ThemePreset::Custom)
    {
        const auto now = s.colours(shownOsDark);
        s.customDark = now.dark;  // Spec S6.29: Custom keeps a dark base
        for (std::size_t i = 0; i < s.custom.size(); ++i)
        {
            s.custom[i] = lmw::ui::theme::itemColour(now, i);
        }
        s.customOpacity = now.cableOpacity;
        s.theme = lmw::ui::theme::ThemePreset::Custom;
    }
    s.themeName.clear();
}

// Spec S6.13: saved themes, Documents/LMW-Synth Presets/THEME/<name>.lmwtheme, by name.
juce::File LMWSynthEditor::themeFolder()
{
    return juce::File::getSpecialLocation(juce::File::userDocumentsDirectory)
        .getChildFile("LMW-Synth Presets")
        .getChildFile("THEME");
}

juce::Array<juce::File> LMWSynthEditor::themeFiles()
{
    auto files = themeFolder().findChildFiles(juce::File::findFiles, false, "*.lmwtheme");
    std::sort(files.begin(), files.end(),
              [](const juce::File& a, const juce::File& b)
              {
                  return a.getFileNameWithoutExtension().compareNatural(b.getFileNameWithoutExtension()) < 0;
              });
    return files;
}

void LMWSynthEditor::applySavedTheme(const juce::File& f)
{
    const auto c = lmw::ui::readTheme(f.loadFileAsString().toStdString());
    settings.theme = lmw::ui::theme::ThemePreset::Custom;
    for (std::size_t i = 0; i < settings.custom.size(); ++i)
    {
        settings.custom[i] = lmw::ui::theme::itemColour(c, i);
    }
    settings.customOpacity = c.cableOpacity;
    settings.customDark = c.dark;  // Spec S6.29
    settings.themeName = f.getFileNameWithoutExtension().toStdString();
    applyContrast();
}

void LMWSynthEditor::saveThemeAs()
{
    auto* w = new juce::AlertWindow(
        "Save theme", "Name for the current colours (Theme > Your themes):", juce::MessageBoxIconType::NoIcon, this);
    w->setLookAndFeel(&lookAndFeel);
    w->addTextEditor("name", juce::String(settings.themeName), "Name");
    w->addButton("Save", 1, juce::KeyPress(juce::KeyPress::returnKey));
    w->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
    w->enterModalState(
        true,
        juce::ModalCallbackFunction::create(
            [safe = juce::Component::SafePointer<LMWSynthEditor>(this), w](int result)
            {
                if (safe == nullptr || result != 1)
                {
                    return;
                }
                const auto name = w->getTextEditorContents("name").trim();
                if (name.isEmpty())
                {
                    return;
                }
                const auto file = themeFolder().getChildFile(
                    juce::String::fromUTF8(lmw::presets::fileName(name.toStdString()).c_str()) + ".lmwtheme");
                auto write = [safe, file, name]
                {
                    if (safe == nullptr)
                    {
                        return;
                    }
                    file.getParentDirectory().createDirectory();
                    if (!file.replaceWithText(juce::String::fromUTF8(
                            lmw::ui::writeTheme(name.toStdString(), safe->settings.colours()).c_str())))
                    {
                        juce::AlertWindow::showAsync(juce::MessageBoxOptions()
                                                         .withIconType(juce::MessageBoxIconType::NoIcon)
                                                         .withTitle("Save theme")
                                                         .withMessage("Cannot write " + file.getFullPathName())
                                                         .withButton("OK", 1),
                                                     nullptr);
                        return;
                    }
                    safe->makeThemeCustom();
                    safe->settings.themeName = file.getFileNameWithoutExtension().toStdString();
                    safe->applyContrast();
                };
                if (!file.existsAsFile())
                {
                    write();
                    return;
                }
                juce::AlertWindow::showAsync(
                    juce::MessageBoxOptions()
                        .withIconType(juce::MessageBoxIconType::NoIcon)
                        .withTitle("Save theme")
                        .withMessage("A theme \"" + file.getFileNameWithoutExtension() + "\" exists. Replace it?")
                        .withButton("Replace", 1)
                        .withButton("Cancel", 0)
                        .withAssociatedComponent(safe.getComponent()),
                    [write](int r)
                    {
                        if (r == 1)
                        {
                            write();
                        }
                    });
            }),
        true);
    if (auto* field = w->getTextEditor("name"))
    {
        field->grabKeyboardFocus();
        field->selectAll();
    }  // type at once
}

// Spec S6.13: Edit colours... — a change makes the theme Custom (starting from the colours shown) and
// applies at once.
void LMWSynthEditor::editColours()
{
    if (colourWindow != nullptr)
    {
        colourWindow->toFront(true);
        return;
    }
    auto dialog = std::make_unique<ThemeDialog>(settings.colours(shownOsDark), settings.minRatio());
    dialog->onChange =
        [safe = juce::Component::SafePointer<LMWSynthEditor>(this)](std::size_t item, std::optional<lmw::ui::Rgb> c)
    {
        if (safe == nullptr)
        {
            return;
        }
        safe->makeThemeCustom();
        safe->settings.custom[item] =
            c ? *c
              : lmw::ui::theme::itemColour(lmw::ui::theme::presetColours(  // Reset: its base's colour
                                               safe->settings.customDark ? lmw::ui::theme::ThemePreset::Dark
                                                                         : lmw::ui::theme::ThemePreset::Default),
                                           item);
        safe->applyContrast();
    };
    dialog->onOpacity = [safe = juce::Component::SafePointer<LMWSynthEditor>(this)](float o)
    {
        if (safe == nullptr)
        {
            return;
        }
        safe->makeThemeCustom();
        safe->settings.customOpacity = o;
        safe->applyContrast();
    };
    juce::DialogWindow::LaunchOptions o;
    o.dialogTitle = "Theme colours";
    o.dialogBackgroundColour = lmw::app::kBg;
    o.content.setOwned(dialog.release());
    o.componentToCentreAround = this;
    o.escapeKeyTriggersCloseButton = true;
    o.useNativeTitleBar = false;
    o.resizable = false;
    colourWindow = o.launchAsync();
    if (colourWindow != nullptr)
    {
        colourWindow->setLookAndFeel(&lookAndFeel);
    }
}

void LMWSynthEditor::showMainMenu()
{
    juce::PopupMenu m;
    if (addWindowItems)
    {
        addWindowItems(m);
        m.addSeparator();
    }
    addMenuItems(m);
    const auto back = focusNow();
    m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&menuButton),
                    [safe = juce::Component::SafePointer<LMWSynthEditor>(this), back](int result)
                    {
                        if (safe == nullptr)
                        {
                            return;
                        }
                        safe->restoreFocus(back);  // computer keys keep playing (S3.2)
                        if (result <= 0)
                        {
                            return;
                        }
                        if (result >= menuFirstId)
                        {
                            safe->handleMenuItem(result);
                            return;
                        }
                        if (auto chosen = safe->windowItemChosen)
                        {
                            chosen(result);  // a copy: Reset deletes this editor
                        }
                    });
}

void LMWSynthEditor::applyContrast()
{
    shownOsDark = juce::Desktop::getInstance().isDarkModeActive();                          // S6.29: Follow system
    palette = lmw::ui::theme::palette(settings.minRatio(), settings.colours(shownOsDark));  // S6.3, S6.13, S6.29
    const juce::Colour oldFg = kFg, oldBg = kBg, oldQuiet = lmw::app::kQuiet;
    lmw::ui::theme::current() = palette;  // S6.29: kFg / kBg and the widgets follow
    defaultLook.get().applyTheme();
    lookAndFeel.applyTheme();
    lmw::app::retintDesktop({{{oldFg, kFg}, {oldBg, kBg}, {oldQuiet, lmw::app::kQuiet}}});
    if (termsWindow != nullptr)
    {
        termsWindow->sendLookAndFeelChange();  // S7.17: the term texts in the new colours
    }
    if (auto* top = getTopLevelComponent())
    {
        top->sendLookAndFeelChange();
    }
    else
    {
        sendLookAndFeelChange();
    }
    resized();  // S6.29: the small fonts (tags) of this theme
    notesEditor.setTextToShowWhenEmpty("Notes for this patch: they are saved with it.", kFg);
    saveConfig();
    keyboard.repaint();
    if (matrix)
    {
        matrix->setPalette(palette);
    }
    if (fxMatrix)
    {
        fxMatrix->setPalette(palette);
    }
    if (schematic)
    {
        schematic->setPalette(palette);
    }
    if (fxSchematic)
    {
        fxSchematic->setPalette(palette);
    }
    for (auto& h : headers)
    {
        h->repaint();
    }
    repaint();
}

void LMWSynthEditor::askCustomRatio()
{
    auto* w =
        new juce::AlertWindow("Custom contrast",
                              "Minimum contrast ratio for every colour pair, 1 (no correction) to 21 (black/white); "
                              "4.5 is AA, below 4.5 some text may be hard to read:",
                              juce::MessageBoxIconType::NoIcon, this);
    w->setLookAndFeel(&lookAndFeel);
    w->addTextEditor("ratio", juce::String(settings.customRatio, 1), "Ratio");
    w->addButton("OK", 1, juce::KeyPress(juce::KeyPress::returnKey));
    w->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
    w->enterModalState(true,
                       juce::ModalCallbackFunction::create(
                           [safe = juce::Component::SafePointer<LMWSynthEditor>(this), w](int result)
                           {
                               if (safe == nullptr)
                               {
                                   return;
                               }
                               if (result == 1)
                               {
                                   const double r = w->getTextEditorContents("ratio").getDoubleValue();
                                   if (r > 0.0)
                                   {
                                       safe->settings.contrast = lmw::ui::ContrastPreset::Custom;
                                       safe->settings.customRatio =
                                           lmw::ui::minimumRatio(lmw::ui::ContrastPreset::Custom, r);
                                   }
                               }
                               safe->applyContrast();
                           }),
                       true);
    if (auto* field = w->getTextEditor("ratio"))
    {
        field->grabKeyboardFocus();
        field->selectAll();
    }  // type at once
}

void LMWSynthEditor::Keyboard::drawWhiteNote(int note, juce::Graphics& g, juce::Rectangle<float> area, bool isDown,
                                             bool isOver, juce::Colour lineColour, juce::Colour textColour)
{
    if (isDown)
    {
        g.setColour(toJuce(pal.whiteKeyDown));
        g.fillRect(area);
        textColour =
            toJuce(lmw::ui::theme::textOn(pal.whiteKeyDown, pal.keyText, pal.whiteKey));  // as Palette::pairs (S6.29)
    }
    else if (isOver)
    {
        g.setColour(toJuce(pal.keyText));  // S6.29: dark on the light grey keys in Dark too
        g.drawRect(area.reduced(2.0f), 1.0f);
    }
    // Base class: note name and the separator lines (no fill: not down, not over).
    juce::MidiKeyboardComponent::drawWhiteNote(note, g, area, false, false, lineColour, textColour);
}

void LMWSynthEditor::Keyboard::drawBlackNote(int, juce::Graphics& g, juce::Rectangle<float> area, bool isDown,
                                             bool isOver, juce::Colour noteFillColour)
{
    g.setColour(isDown ? toJuce(pal.blackKeyDown) : noteFillColour);
    g.fillRect(area);
    if (isDown)
    {
        g.setColour(toJuce(pal.blackKey));  // keeps its edge where it meets white keys (S6.29)
        g.drawRect(area, 1.0f);
    }
    else if (isOver)
    {
        g.setColour(toJuce(pal.whiteKey));  // S6.29: the white keys' colour (the page is near-black in Dark)
        g.drawRect(area.reduced(2.0f), 1.0f);
    }
}

void LMWSynthEditor::Keyboard::drawUpDownButton(juce::Graphics& g, int w, int h, bool isMouseOver, bool isButtonPressed,
                                                bool movesOctavesUp)
{
    g.fillAll(isButtonPressed ? kFg : kBg);
    juce::Path arrow;
    arrow.addTriangle(0.0f, 0.0f, 0.0f, 1.0f, 1.0f, 0.5f);
    if (!movesOctavesUp)
    {
        arrow.applyTransform(juce::AffineTransform::rotation(juce::MathConstants<float>::pi, 0.5f, 0.5f));
    }
    g.setColour(isButtonPressed ? kBg : kFg);
    g.fillPath(arrow, arrow.getTransformToScaleToFit(1.0f, 1.0f, static_cast<float>(w) - 2.0f,
                                                     static_cast<float>(h) - 2.0f, true));
    if (isMouseOver && !isButtonPressed)
    {
        g.setColour(kFg);
        g.drawRect(0, 0, w, h, 1);
    }
}

// ---- Spec S6.2: standalone window title bar and buttons ----

void LMWLookAndFeel::drawDocumentWindowTitleBar(juce::DocumentWindow& window, juce::Graphics& g, int w, int h,
                                                int titleSpaceX, int titleSpaceW, const juce::Image* icon,
                                                bool drawTitleTextOnLeft)
{
    LookAndFeel_V4::drawDocumentWindowTitleBar(window, g, w, h, titleSpaceX, titleSpaceW, icon, drawTitleTextOnLeft);
    g.setColour(kFg);
    g.fillRect(0, h - 1, w, 1);  // separates the title bar from the panel
}

namespace
{
// A title-bar button: black glyph on white; hover = outline, pressed = inverted (no colour tints).
class WindowButton final : public juce::Button
{
public:
    WindowButton(const juce::String& name, juce::Path glyph) : juce::Button(name), shape(std::move(glyph))
    {
        setTitle(name);
    }

    void paintButton(juce::Graphics& g, bool over, bool down) override
    {
        const auto r = getLocalBounds().toFloat().reduced(1.0f);
        g.setColour(down ? kFg : kBg);
        g.fillRect(r);
        if (over || hasKeyboardFocus(false))
        {
            g.setColour(kFg);
            g.drawRect(r, 1.0f);
        }
        const auto glyphArea = r.reduced(r.getHeight() * 0.28f);
        g.setColour(down ? kBg : kFg);
        g.strokePath(shape, juce::PathStrokeType(1.6f), shape.getTransformToScaleToFit(glyphArea, true));
    }

private:
    juce::Path shape;
};
}

juce::Button* LMWLookAndFeel::createDocumentWindowButton(int buttonType)
{
    juce::Path p;
    if (buttonType == juce::DocumentWindow::closeButton)
    {
        p.startNewSubPath(0, 0);
        p.lineTo(1, 1);
        p.startNewSubPath(1, 0);
        p.lineTo(0, 1);
        return new WindowButton("Close", p);
    }
    if (buttonType == juce::DocumentWindow::minimiseButton)
    {
        p.startNewSubPath(0, 1);
        p.lineTo(1, 1);
        p.startNewSubPath(0, 0);
        p.lineTo(0, 0);  // keeps 1:1 box
        return new WindowButton("Minimise", p);
    }
    p.addRectangle(0.0f, 0.0f, 1.0f, 1.0f);  // maximise
    return new WindowButton("Maximise", p);
}

void LMWLookAndFeel::drawPopupMenuItem(juce::Graphics& g, const juce::Rectangle<int>& area, bool isSeparator,
                                       bool isActive, bool isHighlighted, bool isTicked, bool hasSubMenu,
                                       const juce::String& text, const juce::String& shortcutKeyText,
                                       const juce::Drawable* icon, const juce::Colour* textColour)
{
    if (isSeparator)
    {
        g.setColour(kFg);
        g.fillRect(area.reduced(5, 0).withY(area.getCentreY()).withHeight(1));
        return;
    }
    LookAndFeel_V4::drawPopupMenuItem(g, area, false, isActive, isHighlighted, isTicked, hasSubMenu, text,
                                      shortcutKeyText, icon, textColour);
}

// ---- Spec S7: tabs, notes and patch files ----

// Spec S6.10: the About dialog (black on white like every alert): version, commit, licence, source, JUCE, 9P.
void LMWSynthEditor::showAbout()
{
    const juce::String format = juce::AudioProcessor::getWrapperTypeDescription(processor.wrapperType);
    const auto endpoints = juce::String(processor.ninepEndpoints());
    juce::String text;
    text << "Version " LMW_VERSION " (commit " LMW_COMMIT "), " << format << "\n"
         << "A semi-modular software synthesizer.\n\n"
         << "Licence: GNU Affero General Public License, version 3 or later (AGPL-3.0-or-later). "
            "You may use, change and share it under that licence; it comes without any warranty.\n\n"
         << "Source: " << NinePService::sourceUrl << "\n"
         << "Built with " << juce::SystemStats::getJUCEVersion() << " (AGPL-3.0).\n"
         << "9P server: " << (endpoints.isEmpty() ? juce::String("not available") : endpoints.replace(" ", ", "));
    juce::AlertWindow::showAsync(juce::MessageBoxOptions()
                                     .withIconType(juce::MessageBoxIconType::NoIcon)
                                     .withTitle("About LMW-Synth")
                                     .withMessage(text)
                                     .withButton("OK", 1)
                                     .withAssociatedComponent(this),
                                 nullptr);
}
