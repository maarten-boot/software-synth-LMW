// SPDX-License-Identifier: AGPL-3.0-or-later
// Spec S7.5 (Phase 80): the Additive and Drums tabs' Presets menus get the user's own presets, as the panels'
// menus (S7.5): "Your presets", "Save as preset...", "Show presets folder". Files: Documents/LMW-Synth
// Presets/<folder>.
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "app/PluginProcessor.h"
#include "app/ModulePresets.h"
#include "app/PresetOrder.h"
#include "app/TabPresets.h"
#include <algorithm>
#include <functional>
#include <string>

namespace lmw::tabpresets
{

inline juce::File folder(const char* name)
{
    return juce::File::getSpecialLocation(juce::File::userDocumentsDirectory)
        .getChildFile("LMW-Synth Presets")
        .getChildFile(name);
}

inline juce::Array<juce::File> ownFiles(const juce::File& dir)
{
    auto own = dir.findChildFiles(juce::File::findFiles, false, "*.lmwpreset");
    std::sort(own.begin(), own.end(),
              [](const juce::File& a, const juce::File& b)
              {
                  return a.getFileNameWithoutExtension().compareNatural(b.getFileNameWithoutExtension()) < 0;
              });
    return own;
}

// Menu ids: the caller's built-ins below ownBase; the user's files ownBase + i; then save / show.
inline constexpr int ownBase = 1000, saveId = 900, showId = 901;

inline void addOwnItems(juce::PopupMenu& m, const juce::Array<juce::File>& own, const juce::File& dir)
{
    if (!own.isEmpty())
    {
        m.addSectionHeader("Your presets");
        for (int i = 0; i < own.size(); ++i)
        {
            m.addItem(ownBase + i, own[i].getFileNameWithoutExtension());
        }
    }
    m.addSeparator();
    m.addItem(saveId, "Save as preset...");
    if (dir.isDirectory())
    {
        m.addItem(showId, "Show presets folder");
    }
}

inline void showError(juce::Component* near, const juce::String& title, const juce::String& message)
{
    juce::AlertWindow::showAsync(juce::MessageBoxOptions()
                                     .withIconType(juce::MessageBoxIconType::NoIcon)
                                     .withTitle(title)
                                     .withMessage(message)
                                     .withButton("OK", 1)
                                     .withAssociatedComponent(near),
                                 nullptr);
}

// Asks for a name (and before replacing a file of that name), then writes `module`'s preset made by `collect`.
inline void saveAs(juce::Component& near, const juce::String& title, const juce::File& dir, const std::string& module,
                   std::function<Preset(const std::string& name)> collect)
{
    auto* w = new juce::AlertWindow("Save " + title + " preset",
                                    "Name of the preset:", juce::MessageBoxIconType::NoIcon, &near);
    w->addTextEditor("name", {});
    w->addButton("Save", 1, juce::KeyPress(juce::KeyPress::returnKey));
    w->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
    const auto writeFile = [dir, module, collect](juce::Component::SafePointer<juce::Component> at,
                                                  const juce::String& name, const juce::File& file)
    {
        if (at == nullptr)
        {
            return;
        }
        const auto p = collect(name.toStdString());
        if (!dir.createDirectory() || !file.replaceWithText(juce::String::fromUTF8(write(module, p).c_str())))
        {
            showError(at.getComponent(), "Preset not saved", "Could not write " + file.getFullPathName());
        }
    };
    w->enterModalState(
        true,
        juce::ModalCallbackFunction::create(
            [safe = juce::Component::SafePointer<juce::Component>(&near), w, dir, writeFile](int result)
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
                const auto file = dir.getChildFile(
                    juce::String::fromUTF8(lmw::presets::fileName(name.toStdString()).c_str()) + ".lmwpreset");
                if (!file.existsAsFile())
                {
                    writeFile(safe, name, file);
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
                    [safe, name, file, writeFile](int answer)
                    {
                        if (answer == 1)
                        {
                            writeFile(safe, name, file);
                        }
                    });
            }),
        true);
    if (auto* field = w->getTextEditor("name"))
    {
        field->grabKeyboardFocus();
    }
}

// Reads one of the user's files; nullopt (and a message) when it cannot be used.
inline std::optional<Preset> load(juce::Component& near, const std::string& module, const juce::File& file)
{
    std::string error;
    auto p = parse(module, file.loadFileAsString().toStdString(), &error);
    if (!p)
    {
        showError(&near, "Cannot use this preset", file.getFileName() + ": " + juce::String(error));
        return std::nullopt;
    }
    if (p->name.empty())
    {
        p->name = file.getFileNameWithoutExtension().toStdString();
    }
    return p;
}

// Every parameter whose ID starts with `prefix`, but those in `skip`, as its current text.
inline std::vector<std::pair<std::string, std::string>>
currentValues(LMWSynthProcessor& proc, const std::string& prefix, std::initializer_list<std::string_view> skip)
{
    std::vector<std::pair<std::string, std::string>> v;
    for (auto* ap : proc.getParameters())
    {
        if (auto* r = dynamic_cast<juce::RangedAudioParameter*>(ap))
        {
            const auto id = r->getParameterID().toStdString();
            if (id.rfind(prefix, 0) != 0 || std::find(skip.begin(), skip.end(), id) != skip.end())
            {
                continue;
            }
            v.emplace_back(id, proc.currentText(*r));
        }
    }
    return v;
}

}  // namespace lmw::tabpresets
