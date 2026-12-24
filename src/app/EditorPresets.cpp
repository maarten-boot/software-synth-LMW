// SPDX-License-Identifier: AGPL-3.0-or-later
// LMWSynthEditor: module presets, patch files, instrument presets, LAYER menu (Spec S2.5: split from PluginEditor.cpp,
// code unchanged).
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
#include "NinePService.h"
#include "EditorShared.h"

namespace
{
// "vcf1" -> "VCF 1", "delay" -> "DELAY": the panel title, for undo step names (S6.14).
juce::String moduleTitle(const juce::String& module)
{
    auto t = module.toUpperCase();
    if (t.length() > 1 && juce::CharacterFunctions::isDigit(t.getLastCharacter()))
    {
        t = t.dropLastCharacters(1) + " " + juce::String::charToString(t.getLastCharacter());
    }
    return t;
}
}  // namespace

// Sets the module's parameters from the preset's texts, as a patch file would (S7.1): numbers in the
// parameter's unit, clipped to its range; choices by name. Keys the preset lacks stay as they are.
void LMWSynthEditor::applyPreset(const juce::String& module, const lmw::presets::Preset& preset)
{
    const LMWSynthProcessor::ScopedStep step(processor, moduleTitle(module) + " preset " +
                                                            juce::String::fromUTF8(preset.name.c_str()));
    if (module == "sines2" || module == "sines3")  // S5.42 (E a): a preset for VCO 2 / 3 gives it its own registration
    {
        if (auto* l = dynamic_cast<juce::RangedAudioParameter*>(processor.state().getParameter(module + ".link")))
        {
            LMWSynthProcessor::setNormalised(*l, 0.0f);
        }
    }
    juce::StringArray bad;
    for (const auto& [key, value] : preset.values)
    {
        auto* r =
            dynamic_cast<juce::RangedAudioParameter*>(processor.state().getParameter(module + "." + juce::String(key)));
        const auto text = juce::String::fromUTF8(value.c_str());
        if (r == nullptr)
        {
            continue;  // a key this panel has not (S5.36: SEQ 2 has no tempo)
        }
        const auto normalised = LMWSynthProcessor::parseValue(*r, text);
        if (!normalised)
        {
            bad.add(juce::String(key) + " = " + text);
            continue;
        }
        processor.rememberText(*r, value);  // reads back as in the preset (S10.10)
        LMWSynthProcessor::setNormalised(*r, *normalised);
    }
    juce::StringArray values;  // Spec S7.5: remembered for the title-bar label
    for (const auto& [key, value] : preset.values)
    {
        values.add(juce::String(key) + "=" + juce::String::fromUTF8(value.c_str()));
    }
    processor.setPresetRecord(module, juce::String::fromUTF8(preset.name.c_str()), values.joinIntoString(";"));
    updatePresetLabels();
    if (!bad.isEmpty())
    {
        showError("Preset partly used",
                  "These values were not understood and were left as they were:\n" + bad.joinIntoString("\n"));
    }
}

void LMWSynthEditor::applyDefaults(const juce::String& module)
{
    const auto kind = lmw::presets::kindOf(module.toStdString());
    if (!kind)
    {
        return;
    }
    const LMWSynthProcessor::ScopedStep step(processor, moduleTitle(module) + " Default");
    for (auto key : lmw::presets::keys(*kind))
    {
        if (auto* r = dynamic_cast<juce::RangedAudioParameter*>(
                processor.state().getParameter(module + "." + juce::String(key.data(), key.size()))))
        {
            LMWSynthProcessor::setNormalised(*r, r->getDefaultValue());
        }
    }
    processor.setPresetRecord(module, "Default", {});
    updatePresetLabels();
}

namespace
{
// Whether parameter r stands at the value the text sets (as a patch file would set it).
bool atText(juce::RangedAudioParameter& r, const juce::String& text)
{
    const auto n = LMWSynthProcessor::parseValue(r, text);
    if (!n)
    {
        return false;
    }
    const auto& range = r.getNormalisableRange();
    const float want = range.convertFrom0to1(*n), have = range.convertFrom0to1(r.getValue());
    return std::fabs(want - have) <= 1e-6f * (range.end - range.start);
}
}

bool LMWSynthEditor::moduleMatches(const juce::String& module, const lmw::presets::Preset& preset) const
{
    for (const auto& [key, value] : preset.values)
    {
        auto* r =
            dynamic_cast<juce::RangedAudioParameter*>(processor.state().getParameter(module + "." + juce::String(key)));
        if (r != nullptr && !atText(*r, juce::String::fromUTF8(value.c_str())))
        {
            return false;
        }
    }
    return true;
}

bool LMWSynthEditor::moduleAtDefaults(const juce::String& module) const
{
    const auto kind = lmw::presets::kindOf(module.toStdString());
    if (!kind)
    {
        return false;
    }
    for (auto key : lmw::presets::keys(*kind))
    {
        if (auto* r = dynamic_cast<juce::RangedAudioParameter*>(
                processor.state().getParameter(module + "." + juce::String(key.data(), key.size()))))
        {
            const auto& range = r->getNormalisableRange();
            if (std::fabs(range.convertFrom0to1(r->getDefaultValue()) - range.convertFrom0to1(r->getValue())) >
                1e-6f * (range.end - range.start))
            {
                return false;
            }
        }
    }
    return true;
}

// The last chosen preset, with "*" once a value differs from what it set. Without one (new instance,
// loaded patch): a built-in preset the module matches exactly, else "Default" / "Default*".
juce::String LMWSynthEditor::computePresetLabel(const juce::String& module) const
{
    const auto kind = lmw::presets::kindOf(module.toStdString());
    if (!kind)
    {
        return {};
    }
    const auto name = processor.presetName(module);
    if (name.isNotEmpty() && name != "Default")
    {
        lmw::presets::Preset p;
        for (const auto& pair : juce::StringArray::fromTokens(processor.presetValues(module), ";", ""))
        {
            if (pair.contains("="))
            {
                p.values.emplace_back(pair.upToFirstOccurrenceOf("=", false, false).toStdString(),
                                      pair.fromFirstOccurrenceOf("=", false, false).toStdString());
            }
        }
        return moduleMatches(module, p) ? name : name + "*";
    }
    if (name.isEmpty())
    {
        for (const auto& p : lmw::presets::builtIn(*kind))
        {
            if (moduleMatches(module, p))
            {
                return juce::String::fromUTF8(p.name.c_str());
            }
        }
    }
    return moduleAtDefaults(module) ? juce::String("Default") : juce::String("Default*");
}

void LMWSynthEditor::updatePresetLabels()
{
    for (std::size_t i = 0; i < groups.size(); ++i)
    {
        if (const auto module = panelPresetModule(static_cast<int>(i)); module.isNotEmpty())
        {
            if (auto label = computePresetLabel(module); presetLabels[module] != label)
            {
                presetLabels[module] = label;
                headers[i]->repaint();
                if (panelPopup && panelPopup->group == static_cast<int>(i))
                {
                    panelPopup->repaint();  // S6.35
                }
            }
        }
    }
    for (const auto& grp : effectGroups)
    {
        if (const auto module = presetModuleOf(grp.title); module.isNotEmpty())
        {
            if (auto label = computePresetLabel(module); presetLabels[module] != label)
            {
                presetLabels[module] = label;
                repaint(grp.bounds.withHeight(m.header));
            }
        }
    }
}

juce::String LMWSynthEditor::panelPresetModule(int group) const
{
    if (group < 0 || group >= static_cast<int>(groups.size()))
    {
        return {};
    }
    if (group == sinesGroup && sinesShown > 0)
    {
        return "sines" + juce::String(sinesShown + 1);  // S5.42
    }
    return presetModuleOf(groups[static_cast<std::size_t>(group)].title);
}

juce::String LMWSynthEditor::presetLabel(const juce::String& module) const
{
    const auto it = presetLabels.find(module);
    return it != presetLabels.end() ? it->second : juce::String();
}

void LMWSynthEditor::savePresetAs(const juce::String& module, const juce::String& panelTitle)
{
    const auto kind = lmw::presets::kindOf(module.toStdString());
    if (!kind)
    {
        return;
    }
    const auto k = lmw::presets::folderName(*kind);
    auto* w = new juce::AlertWindow("Save " + panelTitle + " preset",
                                    "Name of the preset (it can be used on every " + juce::String(k.data(), k.size()) +
                                        " panel):",
                                    juce::MessageBoxIconType::NoIcon, this);
    w->addTextEditor("name", {});
    w->addButton("Save", 1, juce::KeyPress(juce::KeyPress::returnKey));
    w->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
    w->enterModalState(
        true,
        juce::ModalCallbackFunction::create(
            [safe = juce::Component::SafePointer<LMWSynthEditor>(this), w, module, kind = *kind](int result)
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
                const auto file = presetFolder(kind).getChildFile(
                    juce::String::fromUTF8(lmw::presets::fileName(name.toStdString()).c_str()) + ".lmwpreset");
                if (!file.existsAsFile())
                {
                    safe->writePreset(module, name, file);
                    return;
                }
                juce::AlertWindow::showAsync(
                    juce::MessageBoxOptions()
                        .withIconType(juce::MessageBoxIconType::NoIcon)
                        .withTitle("Replace preset?")
                        .withMessage("A preset \"" + file.getFileNameWithoutExtension() + "\" exists. Replace it?")
                        .withButton("Replace", 1)
                        .withButton("Cancel", 0)
                        .withAssociatedComponent(safe.getComponent()),
                    [safe, module, name, file](int answer)
                    {
                        if (safe != nullptr && answer == 1)
                        {
                            safe->writePreset(module, name, file);
                        }
                    });
            }),
        true);
    if (auto* field = w->getTextEditor("name"))
    {
        field->grabKeyboardFocus();  // type the name at once
    }
}

void LMWSynthEditor::writePreset(const juce::String& module, const juce::String& name, const juce::File& file)
{
    const auto kind = lmw::presets::kindOf(module.toStdString());
    if (!kind)
    {
        return;
    }
    lmw::presets::Preset p{name.toStdString(), {}};
    for (auto key : lmw::presets::keys(*kind))
    {
        if (auto* r = dynamic_cast<juce::RangedAudioParameter*>(
                processor.state().getParameter(module + "." + juce::String(key.data(), key.size()))))
        {
            p.values.emplace_back(std::string(key), processor.currentText(*r));
        }
    }
    if (!file.getParentDirectory().createDirectory() ||
        !file.replaceWithText(juce::String::fromUTF8(lmw::presets::write(*kind, p).c_str())))
    {
        showError("Preset not saved", "Could not write " + file.getFullPathName());
    }
}

juce::File LMWSynthEditor::patchFolder()
{
    return juce::File::getSpecialLocation(juce::File::userDocumentsDirectory).getChildFile("LMW-Synth Patches");
}

void LMWSynthEditor::showError(const juce::String& title, const juce::String& message)
{
    juce::AlertWindow::showAsync(juce::MessageBoxOptions()
                                     .withIconType(juce::MessageBoxIconType::NoIcon)
                                     .withTitle(title)
                                     .withMessage(message)
                                     .withButton("OK", 1)
                                     .withAssociatedComponent(this),
                                 nullptr);
}

void LMWSynthEditor::savePatch()
{
    patchFolder().createDirectory();
    const auto name = processor.patchName().isEmpty() ? juce::String("Untitled") : processor.patchName();
    // JUCE's own dialog (not the system one), so it is black on white like the rest (Spec S6.2). The name is
    // offered without ".lmwpatch" (user 2026-11-24: why show the extension); it is added when saving.
    chooser = std::make_unique<juce::FileChooser>("Save patch", patchFolder().getChildFile(name), "*.lmwpatch", false,
                                                  false, this);
    chooser->launchAsync(juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles |
                             juce::FileBrowserComponent::warnAboutOverwriting,
                         [safe = juce::Component::SafePointer<LMWSynthEditor>(this)](const juce::FileChooser& fc)
                         {
                             if (safe == nullptr)
                             {
                                 return;
                             }
                             auto file = fc.getResult();
                             if (file == juce::File())
                             {
                                 return;
                             }
                             bool added = false;  // "Pad v1.2" -> "Pad v1.2.lmwpatch" (the dot kept)
                             if (!file.hasFileExtension("lmwpatch"))
                             {
                                 file = file.getSiblingFile(file.getFileName() + ".lmwpatch");
                                 added = true;
                             }
                             const auto write = [safe, file]
                             {
                                 if (safe == nullptr)
                                 {
                                     return;
                                 }
                                 const auto patchName = file.getFileNameWithoutExtension();
                                 safe->processor.setPatchName(patchName);
                                 if (!file.replaceWithText(safe->processor.patchText(patchName)))
                                 {
                                     safe->showError("Save patch", "Could not write " + file.getFullPathName());
                                 }
                                 else
                                 {
                                     safe->processor.recordSound();  // Spec S7.7: saved, so not "changed since"
                                 }
                                 safe->refreshPatchInfo();
                             };
                             if (!added || !file.existsAsFile())
                             {
                                 write();
                                 return;
                             }
                             // The dialog checked the name as typed (without the extension): ask before replacing the
                             // file.
                             juce::AlertWindow::showOkCancelBox(juce::MessageBoxIconType::NoIcon, "Save patch",
                                                                "\"" + file.getFileNameWithoutExtension() +
                                                                    "\" already exists. Replace it?",
                                                                "Replace", "Cancel", safe.getComponent(),
                                                                juce::ModalCallbackFunction::create(
                                                                    [write](int ok)
                                                                    {
                                                                        if (ok == 1)
                                                                        {
                                                                            write();
                                                                        }
                                                                    }));
                         });
}

void LMWSynthEditor::loadPatch()
{
    patchFolder().createDirectory();
    chooser = std::make_unique<juce::FileChooser>("Load patch", patchFolder(), "*.lmwpatch", false, false, this);
    chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                         [safe = juce::Component::SafePointer<LMWSynthEditor>(this)](const juce::FileChooser& fc)
                         {
                             if (safe == nullptr)
                             {
                                 return;
                             }
                             const auto file = fc.getResult();
                             if (file == juce::File())
                             {
                                 return;
                             }
                             juce::String error;
                             {
                                 const LMWSynthProcessor::ScopedStep step(safe->processor,
                                                                          "load " + file.getFileName());  // S6.14
                                 if (!safe->processor.loadPatchText(file.loadFileAsString(), error))
                                 {
                                     safe->showError("Load patch", file.getFileName() + ": " + error);
                                     return;
                                 }
                                 if (error.isNotEmpty())
                                 {  // S5.55: an unreadable scale
                                     safe->showError("Load patch", file.getFileName() + ": " + error);
                                 }
                                 if (safe->processor.patchName().isEmpty())
                                 {
                                     safe->processor.setPatchName(file.getFileNameWithoutExtension());
                                 }
                             }
                             safe->refreshPatchInfo();
                             safe->repaint();
                         });
}

void LMWLookAndFeel::drawButtonBackground(juce::Graphics& g, juce::Button& b, const juce::Colour& backgroundColour,
                                          bool isHighlighted, bool isDown)
{
    if (b.isEnabled())
    {
        LookAndFeel_V4::drawButtonBackground(g, b, backgroundColour, isHighlighted, isDown);
        return;
    }
    const auto r = b.getLocalBounds().toFloat().reduced(0.5f);
    g.setColour(kBg);
    g.fillRoundedRectangle(r, 6.0f);
    juce::Path outline, dashed;
    outline.addRoundedRectangle(r, 6.0f);
    const float dashes[] = {4.0f, 3.0f};
    juce::PathStrokeType(1.0f).createDashedStroke(dashed, outline, dashes, 2);
    g.setColour(kFg);
    g.fillPath(dashed);
}

void LMWLookAndFeel::drawButtonText(juce::Graphics& g, juce::TextButton& b, bool isHighlighted, bool isDown)
{
    if (b.isEnabled())
    {
        LookAndFeel_V4::drawButtonText(g, b, isHighlighted, isDown);
        return;
    }
    g.setFont(getTextButtonFont(b, b.getHeight()));
    g.setColour(kFg);
    g.drawFittedText(b.getButtonText(), b.getLocalBounds().reduced(4, 2), juce::Justification::centred, 1);
}

void LMWLookAndFeel::drawFileBrowserRow(juce::Graphics& g, int width, int height, const juce::File&,
                                        const juce::String& filename, juce::Image*,
                                        const juce::String& fileSizeDescription,
                                        const juce::String& fileTimeDescription, bool isDirectory, bool isItemSelected,
                                        int, juce::DirectoryContentsDisplayComponent&)
{
    const auto fg = isItemSelected ? kBg : kFg;
    g.fillAll(isItemSelected ? kFg : kBg);
    g.setColour(fg);
    // Glyph: a folder (box with a tab) or a page (box).
    const float h = static_cast<float>(height), s = h * 0.55f, gx = 4.0f, gy = (h - s) * 0.5f;
    if (isDirectory)
    {
        g.drawRect(juce::Rectangle<float>(gx, gy + s * 0.2f, s * 1.2f, s * 0.8f), 1.2f);
        g.fillRect(juce::Rectangle<float>(gx, gy, s * 0.5f, s * 0.25f));
    }
    else
    {
        g.drawRect(juce::Rectangle<float>(gx + s * 0.15f, gy, s * 0.8f, s), 1.2f);
    }
    const int x = static_cast<int>(gx + s * 1.5f);
    g.setFont(juce::FontOptions(h * 0.7f));
    if (width > 450 && !isDirectory)
    {
        const int sizeX = width * 7 / 10, dateX = width * 8 / 10;
        g.drawFittedText(filename, x, 0, sizeX - x, height, juce::Justification::centredLeft, 1);
        g.setFont(juce::FontOptions(h * 0.55f));
        g.drawFittedText(fileSizeDescription, sizeX, 0, dateX - sizeX - 8, height, juce::Justification::centredRight,
                         1);
        g.drawFittedText(fileTimeDescription, dateX, 0, width - 8 - dateX, height, juce::Justification::centredRight,
                         1);
    }
    else
    {
        g.drawFittedText(filename, x, 0, width - x, height, juce::Justification::centredLeft, 1);
    }
}

// ---- Spec S7.7: whole-instrument presets ----

void LMWSynthEditor::updatePatchLabel()
{
    const auto name = processor.patchName();
    const auto text = name.isEmpty() ? juce::String() : "Patch: " + name + (processor.soundChanged() ? "*" : "");
    if (patchLabel.getText() != text)
    {
        patchLabel.setText(text, juce::dontSendNotification);
    }
    patchLabel.setTooltip(
        name.isEmpty()
            ? juce::String("Patch name (the file name when saved or loaded)")
            : "Patch name: " + name +
                  (processor.soundChanged() ? "\n* = changed since it was chosen, loaded or saved" : juce::String()));
}

juce::File LMWSynthEditor::instrumentFolder()
{
    const auto k = lmw::instruments::folderName;
    return juce::File::getSpecialLocation(juce::File::userDocumentsDirectory)
        .getChildFile("LMW-Synth Presets")
        .getChildFile(juce::String(k.data(), k.size()));
}

void LMWSynthEditor::showInstrumentMenu(juce::Component* target)
{
    const auto& builtIn = lmw::instruments::builtIn();
    const auto folder = instrumentFolder();
    auto own = folder.findChildFiles(juce::File::findFiles, false, "*.lmwpatch");
    std::sort(own.begin(), own.end(),
              [](const juce::File& a, const juce::File& b)
              {
                  return a.getFileNameWithoutExtension().compareNatural(b.getFileNameWithoutExtension()) < 0;
              });
    juce::PopupMenu menu;
    menu.setLookAndFeel(&lookAndFeel);  // black on white (Spec S6.2)
    menu.addSectionHeader("Instrument presets");
    menu.addItem(1, "Default");
    // Spec S7.16: one submenu per family; the world instruments also in theirs, below a separator (same ids: the
    // same preset). Then Presets > World (S7.13).
    for (const auto family : lmw::instruments::families)
    {
        juce::PopupMenu sub;
        sub.setLookAndFeel(&lookAndFeel);
        for (std::size_t i = 0; i < builtIn.size(); ++i)
        {
            if (builtIn[i].family == family && builtIn[i].group != "World")
            {
                sub.addItem(100 + static_cast<int>(i), juce::String::fromUTF8(builtIn[i].name.c_str()));
            }
        }
        bool separated = false;
        for (std::size_t i = 0; i < builtIn.size(); ++i)
        {
            if (builtIn[i].family == family && builtIn[i].group == "World")
            {
                if (!separated)
                {
                    sub.addSeparator();
                    separated = true;
                }
                sub.addItem(100 + static_cast<int>(i), juce::String::fromUTF8(builtIn[i].name.c_str()));
            }
        }
        menu.addSubMenu(juce::String(family.data(), family.size()), sub);
    }
    // A-Z ignoring case: Presets > World (S7.13; sorted since 2026-12-23) and Presets > All, every built-in once
    // (S7.16, user 2026-11-27), with the same ids.
    std::vector<std::size_t> order(builtIn.size());
    for (std::size_t i = 0; i < order.size(); ++i)
    {
        order[i] = i;
    }
    std::sort(order.begin(), order.end(),
              [&](std::size_t a, std::size_t b)
              {
                  return juce::String::fromUTF8(builtIn[a].name.c_str())
                             .compareIgnoreCase(juce::String::fromUTF8(builtIn[b].name.c_str())) < 0;
              });
    juce::PopupMenu world, all;
    world.setLookAndFeel(&lookAndFeel);
    all.setLookAndFeel(&lookAndFeel);
    for (const auto i : order)
    {
        const auto name = juce::String::fromUTF8(builtIn[i].name.c_str());
        if (builtIn[i].group == "World")
        {
            world.addItem(100 + static_cast<int>(i), name);
        }
        all.addItem(100 + static_cast<int>(i), name);
    }
    menu.addSubMenu("World", world);
    menu.addSubMenu("All", all);
    if (!own.isEmpty())
    {
        menu.addSectionHeader("Your presets");
        for (int i = 0; i < own.size(); ++i)
        {
            menu.addItem(1000 + i, own[i].getFileNameWithoutExtension());
        }
    }
    {  // Spec S7.9: tutorial lessons (their steps go into the notes)
        juce::PopupMenu lessons;
        lessons.setLookAndFeel(&lookAndFeel);
        for (const auto& l : lmw::tutorial::lessons())
        {
            lessons.addItem(2000 + l.number, "Lesson " + juce::String(l.number) + " " +
                                                 juce::String::fromUTF8("\xe2\x80\x94 ") +
                                                 juce::String::fromUTF8(lmw::tutorial::title(l.number).c_str()));
        }
        menu.addSeparator();
        menu.addSubMenu("Tutorial (steps in the Notes tab)", lessons);
    }
    menu.addSeparator();
    menu.addItem(2, "Save as instrument preset...");
    if (folder.isDirectory())
    {
        menu.addItem(3, "Show presets folder");
    }
    menu.showMenuAsync(
        juce::PopupMenu::Options().withTargetComponent(target != nullptr ? target : &instrumentButton),
        [safe = juce::Component::SafePointer<LMWSynthEditor>(this), own, folder, focus = focusNow()](int result)
        {
            if (safe != nullptr)
            {
                safe->restoreFocus(focus);
            }
            if (safe == nullptr || result == 0)
            {
                return;
            }
            juce::String error;
            const auto& list = lmw::instruments::builtIn();
            bool ok = true;
            const LMWSynthProcessor::ScopedStep step(safe->processor, "instrument preset");  // Spec S6.14
            if (result == 1)
            {
                safe->processor.renameStep("preset Default");
                ok = safe->processor.applyInstrument("Default", {}, {}, {}, error);
            }
            else if (result == 2)
            {
                safe->saveInstrumentAs();
            }
            else if (result == 3)
            {
                folder.revealToUser();
            }
            else if (result >= 100 && result < 100 + static_cast<int>(list.size()))
            {
                const auto& ins = list[static_cast<std::size_t>(result - 100)];
                safe->processor.renameStep("preset " + ins.name);
                std::map<std::string, std::string> values;
                for (const auto& [id, value] : ins.values)
                {
                    values[id] = value;  // later entries win
                }
                ok = safe->processor.applyInstrument(juce::String::fromUTF8(ins.name.c_str()), values, ins.cables,
                                                     ins.scale, error);
            }
            else if (result >= 1000 && result < 1000 + own.size())
            {
                const auto file = own[result - 1000];
                ok = safe->processor.loadPatchText(file.loadFileAsString(), error, true);
                if (error.isNotEmpty())
                {
                    error = file.getFileName() + ": " + error;
                }
            }
            else if (result > 2000 && result <= 2000 + static_cast<int>(lmw::tutorial::lessons().size()))
            {
                safe->processor.renameStep("Lesson " + std::to_string(result - 2000));
                ok = safe->applyLesson(result - 2000, error);
            }
            if (!ok || error.isNotEmpty())
            {
                safe->showError(ok ? "Preset" : "Cannot use this preset", error);
            }
            safe->refreshPatchInfo();
            safe->repaint();
        });
}

// ---- Spec S5.33 (Phase 60): LAYER ----

juce::String LMWSynthEditor::layerLabel() const
{
    const auto& l = processor.layerSound();
    return l ? juce::String::fromUTF8(l->name.c_str()) : juce::String("Off");
}

void LMWSynthEditor::swapLayer()
{
    juce::String error;
    const LMWSynthProcessor::ScopedStep step(processor, "Swap layer");  // Spec S6.14
    if (!processor.swapLayer(error))
    {
        showError("Cannot swap", error);
        return;
    }
    refreshPatchInfo();
    repaint();
}

void LMWSynthEditor::showLayerMenu(juce::Component* target)
{
    const auto& builtIn = lmw::instruments::builtIn();
    auto own = instrumentFolder().findChildFiles(juce::File::findFiles, false, "*.lmwpatch");
    std::sort(own.begin(), own.end(),
              [](const juce::File& a, const juce::File& b)
              {
                  return a.getFileNameWithoutExtension().compareNatural(b.getFileNameWithoutExtension()) < 0;
              });
    juce::PopupMenu menu;
    menu.setLookAndFeel(&lookAndFeel);
    menu.addSectionHeader("Layer sound");
    menu.addItem(1, "Off", true, !processor.layerSound().has_value());
    menu.addItem(2, "Copy main sound");
    menu.addItem(3, "Default");
    for (const auto family : lmw::instruments::families)
    {  // as Presets (S7.16): one submenu per family
        juce::PopupMenu sub;
        sub.setLookAndFeel(&lookAndFeel);
        for (std::size_t i = 0; i < builtIn.size(); ++i)
        {
            if (builtIn[i].family == family)
            {
                sub.addItem(100 + static_cast<int>(i), juce::String::fromUTF8(builtIn[i].name.c_str()));
            }
        }
        menu.addSubMenu(juce::String(family.data(), family.size()), sub);
    }
    if (!own.isEmpty())
    {
        menu.addSectionHeader("Your presets");
        for (int i = 0; i < own.size(); ++i)
        {
            menu.addItem(1000 + i, own[i].getFileNameWithoutExtension());
        }
    }
    menu.addSeparator();
    menu.addItem(4, "Load patch file...");
    menu.showMenuAsync(
        juce::PopupMenu::Options().withTargetComponent(target != nullptr ? target : &instrumentButton),
        [safe = juce::Component::SafePointer<LMWSynthEditor>(this), own, focus = focusNow()](int result)
        {
            if (safe != nullptr)
            {
                safe->restoreFocus(focus);
            }
            if (safe == nullptr || result == 0)
            {
                return;
            }
            auto& p = safe->processor;
            juce::String error;
            bool ok = true;
            if (result == 4)
            {  // a file: chosen first, then one step
                safe->chooser =
                    std::make_unique<juce::FileChooser>("Layer: load a patch file", patchFolder(), "*.lmwpatch");
                safe->chooser->launchAsync(
                    juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                    [safe](const juce::FileChooser& fc)
                    {
                        if (safe == nullptr || fc.getResult() == juce::File())
                        {
                            return;
                        }
                        juce::String err;
                        const LMWSynthProcessor::ScopedStep st(safe->processor, "Layer file");
                        if (!safe->processor.setLayerFile(fc.getResult().loadFileAsString(), err))
                        {
                            safe->showError("Cannot use this file", fc.getResult().getFileName() + ": " + err);
                        }
                        safe->repaint();
                    });
                return;
            }
            const LMWSynthProcessor::ScopedStep step(p, "Layer sound");  // Spec S6.14
            if (result == 1)
            {
                p.setLayer(std::nullopt);
            }
            else if (result == 2)
            {
                p.setLayer(p.mainAsLayer());
            }
            else if (result == 3)
            {
                ok = p.setLayerPreset("Default", error);
            }
            else if (result >= 100 && result < 100 + static_cast<int>(lmw::instruments::builtIn().size()))
            {
                ok = p.setLayerPreset(
                    juce::String::fromUTF8(
                        lmw::instruments::builtIn()[static_cast<std::size_t>(result - 100)].name.c_str()),
                    error);
            }
            else if (result >= 1000 && result < 1000 + own.size())
            {
                ok = p.setLayerFile(own[result - 1000].loadFileAsString(), error);
                if (ok)
                {
                    auto s = *p.layerSound();
                    s.name = own[result - 1000].getFileNameWithoutExtension().toStdString();
                    p.setLayer(s);
                }
                else
                {
                    error = own[result - 1000].getFileName() + ": " + error;
                }
            }
            if (!ok)
            {
                safe->showError("Cannot use this sound", error);
            }
            safe->repaint();
        });
}

// Spec S5.33: a line at the split key's left edge (over the keys) and "split" at its foot.
void LMWSynthEditor::Keyboard::paintOverChildren(juce::Graphics& g)
{
    if (splitKey < 0)
    {
        return;
    }
    const float x = getKeyStartPosition(splitKey);
    if (x < 0.0f || x > static_cast<float>(getWidth()))
    {
        return;
    }
    g.setColour(kFg);
    g.fillRect(x - 1.5f, 0.0f, 3.0f, static_cast<float>(getHeight()));
    g.setFont(lmw::app::smallFont(10.0f));
    const juce::Rectangle<float> tag(x + 2.0f, 1.0f, 30.0f, 12.0f);
    g.setColour(kBg);
    g.fillRect(tag);
    g.setColour(kFg);
    g.drawText("split", tag, juce::Justification::centredLeft, false);
}

void LMWSynthEditor::saveInstrumentAs()
{
    auto* w = new juce::AlertWindow("Save instrument preset",
                                    "Name of the preset (the whole sound: all modules, voices, effects, cables):",
                                    juce::MessageBoxIconType::NoIcon, this);
    w->addTextEditor("name", processor.patchName());
    w->addButton("Save", 1, juce::KeyPress(juce::KeyPress::returnKey));
    w->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
    w->enterModalState(true,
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
                               const auto file = instrumentFolder().getChildFile(
                                   juce::String::fromUTF8(lmw::presets::fileName(name.toStdString()).c_str()) +
                                   ".lmwpatch");
                               auto write = [safe, name, file]
                               {
                                   if (safe == nullptr)
                                   {
                                       return;
                                   }
                                   safe->processor.setPatchName(name);
                                   if (!file.getParentDirectory().createDirectory() ||
                                       !file.replaceWithText(safe->processor.patchText(name)))
                                   {
                                       safe->showError("Preset not saved", "Could not write " + file.getFullPathName());
                                       return;
                                   }
                                   safe->processor.recordSound();
                                   safe->refreshPatchInfo();
                               };
                               if (!file.existsAsFile())
                               {
                                   write();
                                   return;
                               }
                               juce::AlertWindow::showAsync(juce::MessageBoxOptions()
                                                                .withIconType(juce::MessageBoxIconType::NoIcon)
                                                                .withTitle("Replace preset?")
                                                                .withMessage("An instrument preset \"" +
                                                                             file.getFileNameWithoutExtension() +
                                                                             "\" exists. Replace it?")
                                                                .withButton("Replace", 1)
                                                                .withButton("Cancel", 0)
                                                                .withAssociatedComponent(safe.getComponent()),
                                                            [write](int answer)
                                                            {
                                                                if (answer == 1)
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
    }
}

// Spec S7.9: a tutorial lesson: its starting sound (base + changes + cables; Lesson 11 keeps the sound) and,
// as the one exception to S7.7, its steps from docs/tutorial/Tutorial.md in the notes.
bool LMWSynthEditor::applyLesson(int number, juce::String& error)
{
    const auto& lessons = lmw::tutorial::lessons();
    const auto it = std::find_if(lessons.begin(), lessons.end(),
                                 [number](const auto& l)
                                 {
                                     return l.number == number;
                                 });
    if (it == lessons.end())
    {
        return false;
    }
    const auto name = "Lesson " + juce::String(number) + " " + juce::String::fromUTF8("\xe2\x80\x94 ") +
                      juce::String::fromUTF8(lmw::tutorial::title(number).c_str());
    if (!it->base.empty())
    {
        std::map<std::string, std::string> values;
        std::string cables = it->cables;
        if (it->base != "Default")
        {
            for (const auto& ins : lmw::instruments::builtIn())
            {
                if (ins.name == it->base)
                {
                    for (const auto& [id, value] : ins.values)
                    {
                        values[id] = value;
                    }
                    if (cables.empty())
                    {
                        cables = ins.cables;
                    }
                }
            }
        }
        for (const auto& [id, value] : it->values)
        {
            values[id] = value;  // the lesson's changes win
        }
        if (!processor.applyInstrument(name, values, cables, {}, error))
        {
            return false;
        }
    }
    processor.setNotes(juce::String::fromUTF8(lmw::tutorial::notes(number).c_str()));
    return true;
}
