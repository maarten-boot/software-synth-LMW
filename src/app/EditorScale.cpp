// SPDX-License-Identifier: AGPL-3.0-or-later
// Spec S5.55 (Phase 117): scales — the Scale button on KEYS and its menu, Scala files, 9P /scale. The scale itself:
// dsp/Scale.h; kept by the processor (ProcessorState.cpp setScale).
#include "EditorShared.h"
#include <sstream>

namespace
{
int parameterIndex(LMWSynthProcessor& p, const char* id)
{
    return juce::roundToInt(p.state().getRawParameterValue(id)->load());
}

juce::String a4Text(double hz)
{
    const auto whole = std::round(hz);
    return std::fabs(hz - whole) < 0.005 ? juce::String(static_cast<int>(whole)) : juce::String(hz, 2);
}

std::string lower(std::string s)
{
    for (auto& c : s)
    {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    return s;
}

std::string trimmed(const std::string& s)
{
    const auto a = s.find_first_not_of(" \t\r\n");
    return a == std::string::npos ? std::string() : s.substr(a, s.find_last_not_of(" \t\r\n") - a + 1);
}

// The name for the menu and the button: the description, or the file's name.
lmw::dsp::Scale scaleFromScl(const std::string& bytes, const std::string& fallback)
{
    lmw::dsp::Scale s;
    s.scl = lmw::dsp::sclToUtf8(bytes);
    if (!s.scl.empty() && s.scl.back() != '\n')
    {
        s.scl += '\n';
    }
    s.name = lmw::dsp::sclDescription(s.scl);
    if (s.name.empty())
    {
        s.name = fallback;
    }
    return s;
}
}  // namespace

// ---- 9P /scale ----

const lmw::dsp::BuiltInScale* LMWSynthProcessor::scaleNamed(std::string name)
{
    name = lower(trimmed(name));
    for (const auto& b : lmw::dsp::builtInScales())
    {
        const auto full = lower(std::string(b.name));
        const auto space = full.find(' ');
        const bool prefixed = full.rfind("maqam ", 0) == 0 || full.rfind("dastgah ", 0) == 0;
        if (name == full || (prefixed && name == full.substr(space + 1)))
        {
            return &b;
        }
    }
    return nullptr;
}

std::string LMWSynthProcessor::scaleReport() const
{
    char hz[24];
    std::snprintf(hz, sizeof hz, "%.6g", static_cast<double>(raw.a4->load()));
    const auto root = static_cast<std::size_t>(std::clamp(static_cast<int>(raw.scaleRoot->load() + 0.5f), 0, 11));
    return std::string(raw.scaleOn->load() >= 0.5f ? "on" : "off") + "\nroot " + lmw::dsp::rootNames[root] + "\na4 " +
           hz + "\n" + lmw::dsp::scaleText(guiScale);
}

std::string LMWSynthProcessor::scaleCommand(const std::string& text)
{
    const ScopedStep step(*this, "scale");
    std::string why;
    if (text.find("scl =") == std::string::npos && std::count(text.begin(), text.end(), '\n') >= 2)
    {  // a .scl file as it is
        const auto s = scaleFromScl(text, "Scala");
        if (lmw::dsp::scaleTables(s))
        {
            return chooseScale(s, -1, &why) ? std::string() : "scale: " + why;
        }
    }
    std::optional<bool> on;
    std::optional<int> root;
    std::optional<double> a4;
    std::string rest;
    std::istringstream lines(text);
    for (std::string line; std::getline(lines, line);)
    {
        const auto t = trimmed(line);
        const auto l = lower(t);
        if (l == "on" || l == "off")
        {
            on = l == "on";
        }
        else if (l.rfind("root ", 0) == 0)
        {
            for (int k = 0; k < 12; ++k)
            {
                if (lower(lmw::dsp::rootNames[static_cast<std::size_t>(k)]) == trimmed(l.substr(5)))
                {
                    root = k;
                }
            }
            if (!root)
            {
                return "scale: root C, C#, D, Eb, E, F, F#, G, Ab, A, Bb or B";
            }
        }
        else if (l.rfind("a4 ", 0) == 0)
        {
            const auto n = lmw::dsp::scaledetail::number(l.substr(3));
            if (!n || n->value < 400.0 || n->value > 480.0)
            {
                return "scale: a4 400 to 480 (Hz)";
            }
            a4 = n->value;
        }
        else if (!t.empty())
        {
            rest += line + "\n";
        }
    }
    if (!rest.empty())
    {
        if (rest.find("scl =") != std::string::npos)
        {
            const auto s = lmw::dsp::parseScaleText(rest, &why);
            if (!s || !chooseScale(*s, -1, &why))
            {
                return "scale: " + why;
            }
        }
        else if (const auto l = lower(trimmed(rest)); l == "keys = in a row" || l == "keys = by scale")
        {
            auto s = guiScale;
            if (s.empty())
            {
                return "scale: no scale chosen";
            }
            s.inRow = l == "keys = in a row";
            setScale(s);
        }
        else if (const auto* b = scaleNamed(rest))
        {
            chooseScale(lmw::dsp::makeScale(*b), b->root);
        }
        else
        {
            return "scale: on, off, root <note>, a4 <Hz>, keys = by scale | in a row, a scale of /presets, or a Scala "
                   "scale (.scl)";
        }
    }
    if (on)
    {
        setScaleParameter(lmw::param::scaleOn, *on ? 1.0f : 0.0f);
    }
    if (root)
    {
        setScaleParameter(lmw::param::scaleRoot, static_cast<float>(*root));
    }
    if (a4)
    {
        setScaleParameter(lmw::param::a4, static_cast<float>(*a4));
    }
    return {};
}

// ---- The button ----

LMWSynthEditor::ScaleButton::ScaleButton(LMWSynthEditor& e) : juce::Button("Scale"), editor(e)
{
    setTitle("Scale");
    for (const auto* id : {lmw::param::scaleOn, lmw::param::scaleRoot, lmw::param::a4})
    {
        lmw::app::tagParam(*this, id);  // Spec S7.18
    }
    auto& texts = getProperties();
    texts.set("doc:" + juce::String(lmw::param::scaleOn),
              "Scale|On: every key gets its pitch from the chosen scale (just intonation, maqam, slendro, a Scala file "
              "...). Off: equal temperament. Held notes keep their pitch");
    texts.set("doc:" + juce::String(lmw::param::scaleRoot),
              "Root|The key the scale starts on; it keeps its normal pitch. Without effect with a key mapping (.kbm)");
    texts.set("doc:" + juce::String(lmw::param::a4).trimCharactersAtEnd("0123456789"),
              "A4|Concert pitch: the frequency of A4 (415 Hz baroque, 442 Hz many orchestras); moves every key, also "
              "with Scale Off");
}

juce::String LMWSynthEditor::ScaleButton::getTooltip()
{
    return "The scale of the keys: just intonation, historical temperaments, maqam, gamelan, a Scala file (.scl), its "
           "Root and the concert pitch A4.\nEvery module that plays the keys follows; held notes keep their pitch";
}

// Name, Root and A4 as one text, a line each.
juce::String LMWSynthEditor::scaleShown() const
{
    auto& p = processor;
    const bool on = parameterIndex(p, lmw::param::scaleOn) == 1 && !p.scale().empty();
    juce::String s = on ? juce::String::fromUTF8(p.scale().name.c_str()) : juce::String("Off");
    s << "\n";
    if (on && p.scale().kbm.empty())
    {
        s << "Root "
          << lmw::dsp::rootNames[static_cast<std::size_t>(std::clamp(parameterIndex(p, lmw::param::scaleRoot), 0, 11))];
    }
    else if (on)
    {
        s << "Key map";
    }
    s << "\n";
    if (const double hz = static_cast<double>(p.state().getRawParameterValue(lmw::param::a4)->load());
        std::fabs(hz - 440.0) > 0.001)
    {
        s << "A4 " << a4Text(hz);
    }
    return s;
}

void LMWSynthEditor::ScaleButton::paintButton(juce::Graphics& g, bool over, bool down)
{
    const auto& m = editor.m;
    const auto lines = juce::StringArray::fromLines(editor.scaleShown());
    auto r = getLocalBounds();
    g.setColour(kFg);
    g.setFont(juce::FontOptions(m.labelFont));
    g.drawText("Scale", r.removeFromTop(m.labelH), juce::Justification::centred);
    // a box as the choice boxes: the scale's name over up to three lines, Root, A4
    r = r.withHeight(std::min(r.getHeight(), m.boxH * 4)).reduced(1);
    g.setColour(findColour(juce::TextButton::buttonColourId));
    g.fillRoundedRectangle(r.toFloat(), 4.0f);
    g.setColour(kFg);
    g.drawRoundedRectangle(r.toFloat().reduced(0.5f), 4.0f, over || down || hasKeyboardFocus(false) ? 2.0f : 1.0f);
    r.reduce(3, 3);
    const int lineH = r.getHeight() / 4;
    int below = 0;
    for (int k = 2; k >= 1; --k)
    {
        if (lines[k].isNotEmpty())
        {
            g.drawFittedText(lines[k], r.removeFromBottom(lineH), juce::Justification::centred, 1);
            ++below;
        }
    }
    g.drawFittedText(lines[0], r, juce::Justification::centred, 4 - below);
}

void LMWSynthEditor::ScaleButton::clicked()
{
    editor.showScaleMenu(*this);
}

// ---- The menu ----

void LMWSynthEditor::showScaleMenu(juce::Component& at)
{
    constexpr int idOff = 1, idOn = 2, idLoad = 3, idNoMap = 4, idByScale = 5, idInRow = 6, idKeep = 7, idAsk = 8,
                  idRoot = 20, idA4 = 40, idScale = 100;
    const auto& now = processor.scale();
    const bool on = parameterIndex(processor, lmw::param::scaleOn) == 1 && !now.empty();
    juce::PopupMenu menu;
    menu.addItem(idOff, "Off (equal temperament)", true, !on);
    const auto& list = lmw::dsp::builtInScales();
    bool builtIn = false;
    for (const char* group : {"Western", "Maqam & Persian", "Gamelan", "Other"})
    {
        juce::PopupMenu sub;
        bool here = false;
        for (std::size_t i = 0; i < list.size(); ++i)
        {
            if (list[i].group != group)
            {
                continue;
            }
            const bool is = !now.empty() && now.name == list[i].name && now.scl == lmw::dsp::makeScale(list[i]).scl;
            builtIn = builtIn || is;
            here = here || (is && on);
            sub.addItem(idScale + static_cast<int>(i), juce::String::fromUTF8(std::string(list[i].name).c_str()), true,
                        is && on);
        }
        menu.addSubMenu(group, sub, true, nullptr, here);
    }
    if (!now.empty() && (!builtIn || !on))
    {  // the patch's own one, or the last one while off
        menu.addItem(idOn, juce::String::fromUTF8(now.name.c_str()), true, on);
    }
    menu.addItem(idLoad, "Load Scala file (.scl, .kbm)...");
    if (!now.kbm.empty())
    {
        menu.addItem(idNoMap, "Remove the key mapping");
    }
    menu.addSeparator();
    juce::PopupMenu roots;
    const int root = parameterIndex(processor, lmw::param::scaleRoot);
    for (int k = 0; k < 12; ++k)
    {
        roots.addItem(idRoot + k, lmw::dsp::rootNames[static_cast<std::size_t>(k)], true, k == root);
    }
    const bool rooted = !now.empty() && now.kbm.empty();
    menu.addSubMenu("Root: " + juce::String(lmw::dsp::rootNames[static_cast<std::size_t>(std::clamp(root, 0, 11))]),
                    roots, rooted);
    juce::PopupMenu keys;
    keys.addItem(idByScale, "5 notes on the black, 7 on the white keys", true, !now.inRow);
    keys.addItem(idInRow, "In a row (as Scala)", true, now.inRow);
    menu.addSubMenu("Keys", keys, rooted);
    juce::PopupMenu pitch;
    static constexpr std::array<int, 6> usual{415, 430, 432, 440, 442, 443};
    const double hz = static_cast<double>(processor.state().getRawParameterValue(lmw::param::a4)->load());
    for (std::size_t k = 0; k < usual.size(); ++k)
    {
        pitch.addItem(idA4 + static_cast<int>(k), juce::String(usual[k]) + " Hz", true,
                      std::fabs(hz - usual[k]) < 0.001);
    }
    pitch.addItem(idAsk, "Other...");
    menu.addSubMenu("A4: " + a4Text(hz) + " Hz", pitch);
    menu.addSeparator();
    menu.addItem(idKeep, "Keep scale when choosing an instrument", true, settings.keepScale);
    menu.showMenuAsync(
        juce::PopupMenu::Options().withTargetComponent(&at),
        [safe = juce::Component::SafePointer<LMWSynthEditor>(this), focus = focusNow()](int result)
        {
            if (safe == nullptr)
            {
                return;
            }
            safe->restoreFocus(focus);
            auto& p = safe->processor;
            const auto change = [&p](auto&& f)
            {  // the scale with one thing changed: one undo step
                auto s = p.scale();
                f(s);
                const LMWSynthProcessor::ScopedStep step(p, "scale keys");
                p.setScale(s);
            };
            const auto set = [&p](const juce::String& what, const char* id, float value)
            {
                const LMWSynthProcessor::ScopedStep step(p, what);
                p.setScaleParameter(id, value);
            };
            if (result == idOff || result == idOn)
            {
                set(result == idOn ? "scale on" : "scale off", lmw::param::scaleOn, result == idOn ? 1.0f : 0.0f);
            }
            else if (result == idLoad)
            {
                safe->loadScaleFile();
            }
            else if (result == idNoMap)
            {
                change(
                    [](lmw::dsp::Scale& s)
                    {
                        s.kbm.clear();
                    });
            }
            else if (result == idByScale || result == idInRow)
            {
                change(
                    [result](lmw::dsp::Scale& s)
                    {
                        s.inRow = result == idInRow;
                    });
            }
            else if (result == idKeep)
            {
                safe->settings.keepScale = !safe->settings.keepScale;
                safe->saveConfig();
                p.setKeepScale(safe->settings.keepScale);
            }
            else if (result == idAsk)
            {
                safe->askA4();
            }
            else if (result >= idRoot && result < idRoot + 12)
            {
                set("scale root", lmw::param::scaleRoot, static_cast<float>(result - idRoot));
            }
            else if (result >= idA4 && result < idA4 + static_cast<int>(usual.size()))
            {
                set("A4", lmw::param::a4, static_cast<float>(usual[static_cast<std::size_t>(result - idA4)]));
            }
            else if (result >= idScale && result < idScale + static_cast<int>(lmw::dsp::builtInScales().size()))
            {
                const auto& b = lmw::dsp::builtInScales()[static_cast<std::size_t>(result - idScale)];
                p.chooseScale(lmw::dsp::makeScale(b), b.root);
            }
        });
}

// A .scl replaces the scale (its key mapping goes); a .kbm is put on the scale there is.
void LMWSynthEditor::loadScaleFile()
{
    chooser = std::make_unique<juce::FileChooser>("Load a Scala scale or key mapping", patchFolder(), "*.scl;*.kbm",
                                                  false, false, this);
    chooser->launchAsync(
        juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
        [safe = juce::Component::SafePointer<LMWSynthEditor>(this)](const juce::FileChooser& fc)
        {
            const auto file = fc.getResult();
            if (safe == nullptr || file == juce::File())
            {
                return;
            }
            juce::MemoryBlock data;
            if (file.getSize() > 256 * 1024 || !file.loadFileAsData(data))
            {
                safe->showError("Load scale", file.getFileName() + " cannot be read, or is too large");
                return;
            }
            const std::string bytes(static_cast<const char*>(data.getData()), data.getSize());
            auto& p = safe->processor;
            std::string why;
            lmw::dsp::Scale s;
            if (file.hasFileExtension("kbm"))
            {
                s = p.scale();
                s.kbm = lmw::dsp::sclToUtf8(bytes);
                if (s.kbm.empty() || s.kbm.back() != '\n')
                {
                    s.kbm += '\n';
                }
                if (s.empty())
                {
                    safe->showError("Load scale", "Choose a scale first; the key mapping goes with it");
                    return;
                }
            }
            else
            {
                s = scaleFromScl(bytes, file.getFileNameWithoutExtension().toStdString());
            }
            if (!p.chooseScale(s, -1, &why))
            {
                safe->showError("Load scale", file.getFileName() + ": " + juce::String::fromUTF8(why.c_str()));
            }
        });
}

void LMWSynthEditor::askA4()
{
    auto* w = new juce::AlertWindow("Concert pitch",
                                    "The frequency of A4, 400 to 480 Hz:", juce::MessageBoxIconType::NoIcon, this);
    w->setLookAndFeel(&lookAndFeel);
    w->addTextEditor("a4", a4Text(static_cast<double>(processor.state().getRawParameterValue(lmw::param::a4)->load())),
                     "Hz");
    w->addButton("OK", 1, juce::KeyPress(juce::KeyPress::returnKey));
    w->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
    w->enterModalState(true,
                       juce::ModalCallbackFunction::create(
                           [safe = juce::Component::SafePointer<LMWSynthEditor>(this), w](int result)
                           {
                               const double hz =
                                   w->getTextEditorContents("a4").replaceCharacter(',', '.').getDoubleValue();
                               if (safe != nullptr && result == 1 && hz >= 400.0 && hz <= 480.0)
                               {
                                   const LMWSynthProcessor::ScopedStep step(safe->processor, "A4");
                                   safe->processor.setScaleParameter(lmw::param::a4, static_cast<float>(hz));
                               }
                           }),
                       true);
    if (auto* field = w->getTextEditor("a4"))
    {
        field->grabKeyboardFocus();
        field->selectAll();
    }  // type at once
}
