// SPDX-License-Identifier: AGPL-3.0-or-later
// LMWSynthProcessor: state, parameter texts, patch text, sound state, undo (Spec S2.5: split from PluginProcessor.cpp,
// code unchanged).
#include "PluginProcessor.h"
#include "SessionRecorder.h"
#include "ui/Schematic.h"
#include "dsp/PatchText.h"
#include "app/StateMigration.h"
#include "app/PatchFile.h"
#include "app/NinePService.h"
#include "app/InstrumentPresets.h"
#include "ui/Config.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include "PluginEditor.h"
#include "ui/ParamText.h"
#include "ProcessorShared.h"

namespace
{
const juce::Identifier kPatchProp{"patch"};           // cables as text (Spec S6.6, PatchText.h)
const juce::Identifier kVersionProp{"stateVersion"};  // absent = version 1 (StateMigration.h)
}

void LMWSynthProcessor::getStateInformation(juce::MemoryBlock& dest)
{
    auto copy = apvts.copyState();
    copy.setProperty(kPatchProp, juce::String(lmw::dsp::patchToText(guiPatch)), nullptr);
    if (editingLayer() && layer)
    {  // S6.38: in the true order (the main sound is the layer's data)
        for (auto* param : getParameters())
        {
            auto* r = dynamic_cast<juce::RangedAudioParameter*>(param);
            if (r == nullptr || layerShared(r->paramID.toStdString()))
            {
                continue;
            }
            auto child = copy.getChildWithProperty("id", r->paramID);
            if (!child.isValid())
            {
                continue;
            }
            float normalised = r->getDefaultValue();
            if (const auto it = layer->values.find(r->paramID.toStdString()); it != layer->values.end())
            {
                normalised = parseValue(*r, juce::String::fromUTF8(it->second.c_str())).value_or(normalised);
            }
            child.setProperty("value", r->convertFrom0to1(normalised), nullptr);
        }
        copy.setProperty(kPatchProp, juce::String(layer->cables), nullptr);
        copy.setProperty(layerProp, juce::String::fromUTF8(layerToText(mainAsLayer()).c_str()), nullptr);
        copy.setProperty(nameProp, juce::String::fromUTF8(layer->name.c_str()), nullptr);
    }
    copy.setProperty(kVersionProp, lmw::migration::currentStateVersion, nullptr);
    if (auto xml = copy.createXml())
    {
        copyXmlToBinary(*xml, dest);
    }
}

void LMWSynthProcessor::setStateInformation(const void* data, int size)
{
    editLayer.store(false, std::memory_order_release);  // S6.38: a state is in the true order
    if (auto xml = getXmlFromBinary(data, size); xml && xml->hasTagName(apvts.state.getType()))
    {
        auto tree = juce::ValueTree::fromXml(*xml);
        auto text = tree.getProperty(kPatchProp).toString().toStdString();
        // Spec S5.10, S5.11: translate parameter IDs and cable names from older states.
        const int version = tree.getProperty(kVersionProp, 1);
        if (version < lmw::migration::currentStateVersion)
        {
            for (auto child : tree)
            {
                if (child.hasProperty("id"))
                {
                    const auto id = child.getProperty("id").toString().toStdString();
                    const auto newId = lmw::migration::parameterId(version, id);
                    if (newId != id)
                    {
                        child.setProperty("id", juce::String(newId), nullptr);
                    }
                    if (child.hasProperty("value"))
                    {  // S5.23: choice indices that moved
                        const auto v = static_cast<float>(child.getProperty("value"));
                        const auto nv = lmw::migration::parameterValue(version, newId, v);
                        if (nv != v)
                        {
                            child.setProperty("value", nv, nullptr);
                        }
                    }
                }
            }
            text = lmw::migration::cables(version, text);
            if (lmw::migration::needsClassicReverb(version) &&
                !tree.getChildWithProperty("id", lmw::param::reverbType).isValid())
            {
                juce::ValueTree classic("PARAM");  // S7.15: older states keep Freeverb (index 0)
                classic.setProperty("id", lmw::param::reverbType, nullptr);
                classic.setProperty("value", 0.0f, nullptr);
                tree.appendChild(classic, nullptr);
            }
        }
        tree.removeProperty(kPatchProp, nullptr);
        tree.removeProperty(kVersionProp, nullptr);
        const auto layerText = tree.getProperty(layerProp).toString().toStdString();  // Spec S5.33
        const auto playerPath = tree.getProperty(playerProp).toString();              // Spec S5.37
        const auto takeText = tree.getProperty(takeProp).toString();                  // Spec S5.45: an unsaved take
        const auto drumText = tree.getProperty(drumsProp).toString().toStdString();   // Spec S5.39
        const auto stepsText = tree.getProperty(stepsProp).toString().toStdString();  // Spec S5.49
        const auto scale = lmw::dsp::parseScaleText(tree.getProperty(scaleProp).toString().toStdString())
                               .value_or(lmw::dsp::Scale{});  // Spec S5.55
        apvts.replaceState(tree);
        // An unreadable cable list is ignored (no cables) rather than failing the whole state.
        // Cable changes go through the message thread (single producer of the cable queue, Spec
        // S10.2); a host restoring state on another thread gets the cables a moment later.
        const auto cables = lmw::dsp::patchFromText(text).value_or(lmw::dsp::Patch{});
        auto layerSound = layerFromText(layerText);
        const auto restorePlayer = [takeText](LMWSynthProcessor& p, const juce::String& path)
        {  // S5.37: the file again (if there)
            juce::String error;
            if (path.isEmpty() || !p.loadPlayerFile(juce::File(path), error))
            {
                p.unloadPlayer();
            }
            if (path.isNotEmpty() && error.isNotEmpty())
            {
                p.apvts.state.setProperty(playerProp, path, nullptr);  // remembered
            }
            if (path.isEmpty() && takeText.isNotEmpty())
            {  // S5.45: the take not saved, back as it was
                juce::MemoryBlock m;
                if (m.fromBase64Encoding(takeText))
                {
                    p.setTakeBytes(std::string(static_cast<const char*>(m.getData()), m.getSize()));
                }
            }
        };
        if (juce::MessageManager::existsAndIsCurrentThread())
        {
            setPatch(cables);
            setLayer(std::move(layerSound));
            restorePlayer(*this, playerPath);
            setDrumPattern(lmw::dsp::parseDrumPattern(drumText));
            setStepsPattern(lmw::dsp::stepsParsePattern(stepsText, {}).value_or(lmw::dsp::StepsPattern{}));
            setScale(scale);
        }
        else
        {
            juce::MessageManager::callAsync(
                [weak = juce::WeakReference<LMWSynthProcessor>(this), cables, layerSound, playerPath, restorePlayer,
                 drumText, stepsText, scale]
                {
                    if (auto* p = weak.get())
                    {
                        p->setPatch(cables);
                        p->setLayer(layerSound);
                        restorePlayer(*p, playerPath);
                        p->setDrumPattern(lmw::dsp::parseDrumPattern(drumText));
                        p->setStepsPattern(
                            lmw::dsp::stepsParsePattern(stepsText, {}).value_or(lmw::dsp::StepsPattern{}));
                        p->setScale(scale);
                    }
                });
        }
    }
}

juce::AudioProcessorEditor* LMWSynthProcessor::createEditor()
{
    return new LMWSynthEditor(*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new LMWSynthProcessor();
}

// ---- Spec S7: patch files; S10.10: the same value texts are used over 9P ----

namespace
{
// The shortest decimal for which accept(that number as a float) holds, written without an exponent
// ("800", "0.01"; very large or small numbers keep it); empty if none is accepted. Tried: the value
// rounded to 1-9 significant digits, and rounded to 0-9 decimals (so a value snapped to -2e-07 by float
// arithmetic, as JUCE's step snapping does on macOS for a written 0, is still "0").
template <typename Accept>
std::string shortestNumber(float v, Accept accept)
{
    char buf[48];
    std::string best;
    auto offer = [&](std::string text)
    {
        if (text.find_first_not_of("-0.") == std::string::npos)
        {
            text = "0";  // "-0", "-0.00": 0
        }
        if (best.empty() || text.size() < best.size())
        {
            best = text;
        }
    };
    for (int decimals = 0; decimals <= 9; ++decimals)
    {
        std::snprintf(buf, sizeof buf, "%.*f", decimals, static_cast<double>(v));
        if (accept(static_cast<float>(std::strtod(buf, nullptr))))
        {
            offer(buf);
            break;
        }
    }
    for (int digits = 1; digits <= 9; ++digits)
    {
        std::snprintf(buf, sizeof buf, "%.*e", digits - 1, static_cast<double>(v));
        const double candidate = std::strtod(buf, nullptr);
        if (!accept(static_cast<float>(candidate)))
        {
            continue;
        }
        const char* e = std::strchr(buf, 'e');
        const int exponent = e != nullptr ? std::atoi(e + 1) : 0;
        if (exponent >= -6 && exponent <= 15)
        {
            std::snprintf(buf, sizeof buf, "%.*f", std::max(0, digits - 1 - exponent), candidate);
        }
        offer(buf);
        break;
    }
    return best;
}
}  // namespace

std::string LMWSynthProcessor::valueText(const juce::RangedAudioParameter& r, std::string_view written)
{
    if (auto* c = dynamic_cast<const juce::AudioParameterChoice*>(&r))
    {
        return c->getCurrentChoiceName().toStdString();
    }
    if (auto* i = dynamic_cast<const juce::AudioParameterInt*>(&r))
    {
        return std::to_string(i->get());
    }
    if (auto* f = dynamic_cast<const juce::AudioParameterFloat*>(&r))
    {
        // A text that, written back, stores this exact value. The value goes through the 0-1 range as a
        // 32-bit float, so many texts store the same value (1234.5678 and 1234.5673; 800 keeps 800.0001):
        // the text last written while it still stores this value, else the shortest one (Kukel 2026-11-17/18).
        const float stored = f->get();
        const auto& range = f->getNormalisableRange().getRange();
        auto accept = [&](float candidate)
        {  // in range, and stored as parseValue would
            return candidate >= range.getStart() && candidate <= range.getEnd() &&
                   f->convertFrom0to1(f->convertTo0to1(candidate)) == stored;
        };
        if (!written.empty())
        {
            const std::string w(written);
            char* end = nullptr;
            const double number = std::strtod(w.c_str(), &end);
            if (end == w.c_str() + w.size() && w.find_first_not_of("0123456789+-.eE") == std::string::npos &&
                accept(static_cast<float>(number)))
            {
                return w;
            }
        }
        auto text = shortestNumber(stored, accept);
        if (text.empty())
        {
            char buf[40];
            std::snprintf(buf, sizeof buf, "%.7g", static_cast<double>(stored));
            text = buf;
        }
        return text;
    }
    return {};
}

namespace
{
// JSON for /info. Floats as the shortest text that reads back as the same float, always with a decimal
// point (20.0, 0.01); text with " and \ escaped.
std::string jsonFloat(float v)
{
    std::string s = shortestNumber(v,
                                   [v](float candidate)
                                   {
                                       return candidate == v;
                                   });
    if (s.find_first_of(".eEin") == std::string::npos)
    {
        s += ".0";
    }
    return s;
}

std::string jsonText(const juce::String& text)
{
    std::string out = "\"";
    for (char c : text.toStdString())
    {
        if (c == '"' || c == '\\')
        {
            out += '\\';
        }
        out += c;
    }
    return out + "\"";
}
}  // namespace

std::string LMWSynthProcessor::parameterInfo() const
{
    std::string out = "[\n";
    bool first = true;
    for (auto* param : getParameters())
    {
        auto* r = dynamic_cast<juce::RangedAudioParameter*>(param);
        if (r == nullptr)
        {
            continue;
        }
        std::string o = "{\"id\": " + jsonText(r->paramID) + ", \"name\": " + jsonText(r->name);
        const float def = r->convertFrom0to1(r->getDefaultValue());
        if (auto* c = dynamic_cast<juce::AudioParameterChoice*>(r))
        {
            o += ", \"kind\": \"choice\", \"choices\": [";
            for (int i = 0; i < c->choices.size(); ++i)
            {
                o += (i > 0 ? ", " : "") + jsonText(c->choices[i]);
            }
            o += "], \"default\": " + jsonText(c->choices[juce::roundToInt(def)]);
        }
        else if (auto* n = dynamic_cast<juce::AudioParameterInt*>(r))
        {
            o += ", \"kind\": \"int\", \"min\": " + std::to_string(n->getRange().getStart()) +
                 ", \"max\": " + std::to_string(n->getRange().getEnd()) +
                 ", \"default\": " + std::to_string(juce::roundToInt(def));
        }
        else
        {
            const auto& range = r->getNormalisableRange();
            const auto it = floatInfo.find(r->paramID.toStdString());
            const FloatInfo fi = it != floatInfo.end() ? it->second : FloatInfo{"", def, std::nullopt};
            o += ", \"kind\": \"float\", \"min\": " + jsonFloat(range.start) + ", \"max\": " + jsonFloat(range.end) +
                 ", \"default\": " + jsonFloat(fi.def) + ", \"unit\": " + jsonText(fi.unit);
            if (fi.centre)
            {
                o += ", \"centre\": " + jsonFloat(*fi.centre);
            }
            if (range.interval > 0.0f)
            {
                o += ", \"step\": " + jsonFloat(range.interval);
            }
            o += ", \"scale\": " + jsonText(std::string(lmw::ui::scale::word(  // Spec S6.17
                                       lmw::ui::scale::kindOf(fi.unit, range.start, range.end, fi.centre))));
        }
        out += (first ? " " : ",\n ") + o + "}";
        first = false;
    }
    return out + "\n]\n";
}

std::optional<LMWSynthProcessor::Scale> LMWSynthProcessor::scaleOf(const std::string& id) const
{
    const auto it = floatInfo.find(id);
    auto* f = dynamic_cast<juce::AudioParameterFloat*>(apvts.getParameter(id));
    if (it == floatInfo.end() || f == nullptr)
    {
        return std::nullopt;
    }
    const auto& r = f->range;
    std::optional<double> c;
    if (it->second.centre)
    {
        c = *it->second.centre;
    }
    return Scale{lmw::ui::scale::kindOf(it->second.unit, r.start, r.end, c), it->second.unit, r.start, r.end,
                 it->second.centre};
}

std::optional<float> LMWSynthProcessor::parseValue(const juce::RangedAudioParameter& r, const juce::String& text)
{
    const auto v = text.trim();
    if (auto* c = dynamic_cast<const juce::AudioParameterChoice*>(&r))
    {
        std::vector<std::string> names;
        for (const auto& n : c->choices)
        {
            names.push_back(n.toStdString());
        }
        const int index = lmw::ui::text::matchChoice(names, v.toStdString());
        if (index >= 0)
        {
            return r.convertTo0to1(static_cast<float>(index));
        }
        return std::nullopt;
    }
    if (v.isEmpty() || !v.containsOnly("0123456789+-.eE"))
    {
        return std::nullopt;
    }
    const float real = static_cast<float>(v.getDoubleValue());
    return r.convertTo0to1(r.getNormalisableRange().getRange().clipValue(real));
}

std::string LMWSynthProcessor::currentText(const juce::RangedAudioParameter& r) const
{
    std::string written;
    {
        const std::lock_guard lock(writtenMutex);
        if (const auto it = writtenTexts.find(r.paramID.toStdString()); it != writtenTexts.end())
        {
            written = it->second;
        }
    }
    return valueText(r, written);
}

void LMWSynthProcessor::rememberText(const juce::RangedAudioParameter& r, std::string_view text)
{
    if (dynamic_cast<const juce::AudioParameterFloat*>(&r) == nullptr)
    {
        return;
    }
    const auto trimmedText = juce::String::fromUTF8(text.data(), static_cast<int>(text.size())).trim().toStdString();
    const std::lock_guard lock(writtenMutex);
    writtenTexts[r.paramID.toStdString()] = trimmedText;
}

void LMWSynthProcessor::setNormalised(juce::RangedAudioParameter& r, float normalised)
{
    r.beginChangeGesture();
    r.setValueNotifyingHost(normalised);
    r.endChangeGesture();
}

juce::String LMWSynthProcessor::patchText(const juce::String& name) const
{
    lmw::patchfile::Patch p;
    p.stateVersion = lmw::migration::currentStateVersion;
    // S6.38: while Synth 2 is edited the shown name is the layer's; the file names the main sound
    p.name = (editingLayer() && layer && name == patchName() ? juce::String::fromUTF8(layer->name.c_str()) : name)
                 .toStdString();
    const bool swapped = editingLayer() && layer.has_value();  // S6.38: written in the true order
    for (auto* param : getParameters())
    {
        auto* r = dynamic_cast<juce::RangedAudioParameter*>(param);
        if (r == nullptr)
        {
            continue;
        }
        lmw::patchfile::Parameter out{r->paramID.toStdString(), currentText(*r), {}};
        if (swapped && !layerShared(out.id))
        {  // the main sound's value, from the layer's data
            if (const auto it = layer->values.find(out.id); it != layer->values.end())
            {
                out.value = it->second;
            }
            p.parameters.push_back(std::move(out));
            continue;
        }
        if (dynamic_cast<juce::AudioParameterFloat*>(r) != nullptr)
        {
            out.comment = r->getCurrentValueAsText().toStdString();  // with its unit
        }
        p.parameters.push_back(std::move(out));
    }
    const auto mainCables = swapped ? lmw::dsp::patchFromText(layer->cables).value_or(lmw::dsp::Patch{}) : guiPatch;
    for (int i = 0; i < lmw::dsp::numInputs; ++i)
    {
        const auto in = static_cast<lmw::dsp::In>(i);
        if (!mainCables.isPatched(in))
        {
            continue;
        }
        p.cables.emplace_back(std::string(lmw::dsp::inputNames[static_cast<std::size_t>(i)]),
                              lmw::dsp::pinsToText(mainCables, in));  // Spec S5.14: pins with levels
    }
    // Spec S6.7: moved schematic blocks, one line each; nothing while the drawing is the default.
    if (const auto l = lmw::ui::schematic::Layout::parse(schematicLayout().toStdString()); l && !l->isDefault())
    {
        for (std::size_t i = 0; i < lmw::ui::schematic::blocks().size(); ++i)
        {
            const auto at = l->position(i);
            p.schematic.emplace_back(lmw::ui::schematic::blockId(lmw::ui::schematic::blocks()[i].name),
                                     std::to_string(static_cast<int>(at.x)) + ", " +
                                         std::to_string(static_cast<int>(at.y)));
        }
    }
    p.playerFile = playerFilePath().toStdString();  // Spec S5.37
    if (!(drums == lmw::dsp::DrumPattern{}))
    {
        p.drums = lmw::dsp::drumPatternText(drums);  // Spec S5.39
    }
    if (!stepsPat.empty())
    {
        p.steps = lmw::dsp::stepsPatternText(stepsPat);  // Spec S5.49
    }
    p.scale = lmw::dsp::scaleText(guiScale);  // Spec S5.55
    if (layer)
    {                                                     // Spec S5.33
        const auto l = swapped ? mainAsLayer() : *layer;  // S6.38: Synth 2's data is the layer
        p.layer.emplace();
        p.layer->name = l.name;
        for (const auto& [id, value] : l.values)
        {
            p.layer->parameters.push_back({id, value, {}});
        }
        p.layer->cables = cablePairs(l.cables);
    }
    p.notes = notes().toStdString();
    return juce::String::fromUTF8(lmw::patchfile::write(p).c_str());
}

bool LMWSynthProcessor::loadPatchText(const juce::String& text, juce::String& error, bool soundOnly)
{
    if (!setEditingLayer(false, error))
    {
        return false;  // S6.38: a patch file is in the true order
    }
    const auto p = lmw::patchfile::parse(text.toStdString());
    if (!p)
    {
        error = "Not an LMW-Synth patch file (or made by a newer version).";
        return false;
    }
    // Names from older versions are translated like a saved state (StateMigration.h).
    const int version = p->stateVersion > 0 ? p->stateVersion : lmw::migration::currentStateVersion;
    std::string cableText;
    for (const auto& [in, from] : p->cables)
    {
        if (!cableText.empty())
        {
            cableText += ';';
        }
        cableText += in + "=" + from;
    }
    std::map<std::string, std::string> values;
    for (const auto& prm : p->parameters)
    {
        values[lmw::migration::parameterId(version, prm.id)] = prm.value;
    }
    if (lmw::migration::needsClassicReverb(version) && values.count(lmw::param::reverbType) == 0)
    {
        values[lmw::param::reverbType] = "Classic";  // S7.15: older patch files keep Freeverb
    }
    // Spec S5.55: the patch's scale; an unreadable one is named in the error and the keys are equal-tempered. An own
    // instrument preset leaves the scale alone while Keep scale is on.
    const bool keep = soundOnly && keepScale;
    std::string scaleError;
    const auto newScale = lmw::dsp::parseScaleText(p->scale, &scaleError).value_or(lmw::dsp::Scale{});
    if (!applySound(juce::String::fromUTF8(p->name.c_str()), values, lmw::migration::cables(version, cableText), error,
                    keep))
    {
        return false;
    }
    if (!keep)
    {
        setScale(newScale);
        recordSound();  // the "*" (S7.7) counts the scale too
        if (!scaleError.empty())
        {
            error = "loaded, but its scale cannot be read (" + juce::String::fromUTF8(scaleError.c_str()) +
                    "): equal temperament";
        }
    }
    // Spec S6.7: the schematic as saved; without a [schematic] section (or an unreadable one) the default. An own
    // instrument preset (soundOnly) restores it only when its file has one (user 2026-11-24), else it stays.
    if (!soundOnly || !p->schematic.empty())
    {
        std::string layout;
        for (const auto& [id, at] : p->schematic)
        {
            layout += id + ":" + at + ";";
        }
        const auto l = lmw::ui::schematic::Layout::parse(layout);
        setSchematicLayout(l && !l->isDefault() ? juce::String(l->serialize()) : juce::String());
    }
    if (!soundOnly)
    {
        setNotes(juce::String::fromUTF8(p->notes.c_str()));
        // Spec S5.33: the patch's layer (none: Off); an instrument preset (soundOnly) sets the main sound only.
        std::optional<LayerSound> s;
        if (p->layer)
        {
            s.emplace();
            s->name = p->layer->name;
            for (const auto& prm : p->layer->parameters)
            {
                if (const auto id = lmw::migration::parameterId(version, prm.id); !layerShared(id))
                {
                    s->values[id] = prm.value;
                }
            }
            s->cables = lmw::migration::cables(version, joinCables(p->layer->cables));
        }
        setLayer(std::move(s));
        // Spec S5.37: the patch's MIDI file (none: unloaded); a missing file is named in the error (the rest loads).
        setDrumPattern(lmw::dsp::parseDrumPattern(p->drums));  // Spec S5.39 (none: an empty pattern)
        setStepsPattern(lmw::dsp::stepsParsePattern(p->steps, {}).value_or(lmw::dsp::StepsPattern{}));  // Spec S5.49
        juce::String playerError;
        if (p->playerFile.empty())
        {
            unloadPlayer();
        }
        else if (!loadPlayerFile(juce::File(juce::String::fromUTF8(p->playerFile.c_str())), playerError))
        {
            unloadPlayer();
            error = "The MIDI file of this patch is missing: " + juce::String::fromUTF8(p->playerFile.c_str());
        }
    }
    return true;
}

bool LMWSynthProcessor::applySound(const juce::String& name, const std::map<std::string, std::string>& values,
                                   const std::string& cablesText, juce::String& error, bool scaleStays)
{
    const auto cables = lmw::dsp::patchFromText(cablesText);
    if (!cables)
    {
        error = "The cables name an unknown socket or one input twice.";
        return false;
    }
    for (auto* param : getParameters())
    {
        auto* r = dynamic_cast<juce::RangedAudioParameter*>(param);
        if (r == nullptr)
        {
            continue;
        }
        if (const auto id = r->paramID.toStdString();
            scaleStays && (id == lmw::param::scaleOn || id == lmw::param::scaleRoot || id == lmw::param::a4))
        {
            continue;  // S5.55 J: Keep scale
        }
        float normalised = r->getDefaultValue();  // missing or unreadable: default
        if (const auto it = values.find(r->paramID.toStdString()); it != values.end())
        {
            normalised = parseValue(*r, juce::String::fromUTF8(it->second.c_str())).value_or(normalised);
            rememberText(*r, it->second);  // read back as written (S7.1)
        }
        setNormalised(*r, normalised);
    }
    setPatch(*cables);
    setPatchName(name);
    clearPresetRecords();  // Spec S7.5: the panels show what the sound matches
    recordSound();         // Spec S7.7: "*" once it changes
    ++loadedPatches;
    return true;
}

bool LMWSynthProcessor::applyInstrument(const juce::String& name, const std::map<std::string, std::string>& values,
                                        const std::string& cablesText, const std::string& scaleName,
                                        juce::String& error)
{
    if (!applySound(name, values, cablesText, error, keepScale))
    {
        return false;
    }
    if (!keepScale)
    {
        const auto* b = lmw::dsp::findBuiltInScale(scaleName);
        setScale(b != nullptr ? lmw::dsp::makeScale(*b) : lmw::dsp::Scale{});
        recordSound();
    }
    return true;
}

// Spec S5.55: a new scale (message thread): its tables to the audio thread (double buffer), its text into the state.
bool LMWSynthProcessor::setScale(const lmw::dsp::Scale& s, std::string* why)
{
    if (s == guiScale)
    {
        return true;
    }
    if (s.empty())
    {
        guiScale = {};
        scaleActive.store(-1, std::memory_order_release);
        apvts.state.removeProperty(scaleProp, nullptr);
        noteChange();
        return true;
    }
    const auto t = lmw::dsp::scaleTables(s, why);
    if (!t)
    {
        return false;
    }
    guiScale = s;
    scaleNext = 1 - scaleNext;
    scaleBuffers[static_cast<std::size_t>(scaleNext)] = *t;
    scaleActive.store(scaleNext, std::memory_order_release);
    apvts.state.setProperty(scaleProp, juce::String::fromUTF8(lmw::dsp::scaleText(s).c_str()), nullptr);
    noteChange();
    return true;
}

void LMWSynthProcessor::setScaleParameter(const char* id, float value)
{
    if (auto* r = dynamic_cast<juce::RangedAudioParameter*>(apvts.getParameter(id)))
    {
        setNormalised(*r, r->convertTo0to1(value));
    }
}

bool LMWSynthProcessor::chooseScale(const lmw::dsp::Scale& s, int root, std::string* why)
{
    const ScopedStep step(*this, "scale " + juce::String::fromUTF8(s.name.c_str()));
    if (!setScale(s, why))
    {
        return false;
    }
    setScaleParameter(lmw::param::scaleOn, s.empty() ? 0.0f : 1.0f);
    if (root >= 0 && root < 12)
    {
        setScaleParameter(lmw::param::scaleRoot, static_cast<float>(root));
    }
    return true;
}

// Every parameter's value (normalised, exact) and the cables: equal exactly when the sound is the same.
std::string LMWSynthProcessor::soundSignature() const
{
    std::string s;
    char buf[24];
    for (auto* param : getParameters())
    {
        if (dynamic_cast<const juce::RangedAudioParameter*>(param) == nullptr)
        {
            continue;
        }
        std::snprintf(buf, sizeof buf, "%.9g;", static_cast<double>(param->getValue()));
        s += buf;
    }
    s += "|" + lmw::dsp::patchToText(guiPatch) + "|" + layerToText(layer);  // S5.33: the layer too
    return guiScale.empty() ? s : s + "|" + lmw::dsp::scaleText(guiScale);  // S5.55
}

// Spec S6.14: the sound as keys and texts for the undo history.
lmw::ui::History::State LMWSynthProcessor::soundState() const
{
    lmw::ui::History::State s;
    char buf[24];
    for (auto* param : getParameters())
    {
        auto* r = dynamic_cast<const juce::RangedAudioParameter*>(param);
        if (r == nullptr)
        {
            continue;
        }
        std::snprintf(buf, sizeof buf, "%.9g", static_cast<double>(r->getValue()));
        s["p:" + r->paramID.toStdString()] = buf;
    }
    for (int i = 0; i < lmw::dsp::numInputs; ++i)
    {
        const auto in = static_cast<lmw::dsp::In>(i);
        if (guiPatch.isPatched(in))
        {
            s["c:" + std::string(lmw::dsp::inputNames[static_cast<std::size_t>(i)])] =
                lmw::dsp::pinsToText(guiPatch, in);
        }
    }
    s["schematic"] = schematicLayout().toStdString();
    s["rack"] = rackLayout().toStdString();  // Spec S7.19 S
    s["name"] = patchName().toStdString();
    s["notes"] = notes().toStdString();
    s["layer"] = layerToText(layer);          // Spec S5.33
    s["edit2"] = editingLayer() ? "1" : "0";  // Spec S6.38: Synth 2 being edited (with the swapped data)
    s["player"] = song && !unsavedTake ? playerFilePath().toStdString() : std::string();  // Spec S5.37
    s["take"] =
        unsavedTake ? apvts.state.getProperty(takeProp).toString().toStdString() : std::string();  // S5.45 (base64)
    s["drums"] = lmw::dsp::drumPatternText(drums);                                                 // Spec S5.39
    s["steps"] = lmw::dsp::stepsPatternText(stepsPat);                                             // Spec S5.49
    s["scale"] = lmw::dsp::scaleText(guiScale);                                                    // Spec S5.55
    for (int i = 0; i < apvts.state.getNumProperties(); ++i)
    {
        const auto id = apvts.state.getPropertyName(i).toString();
        if (id.startsWith("preset_") || id.startsWith("presetValues_") || id == soundProp.toString())
        {
            s["s:" + id.toStdString()] = apvts.state.getProperty(id).toString().toStdString();
        }
    }
    return s;
}

namespace
{
// Puts back the texts of `changes` (keys from soundState()).
void applyState(LMWSynthProcessor& p, const lmw::ui::History::State& changes)
{
    for (const auto& [key, text] : changes)
    {
        if (key.rfind("p:", 0) == 0)
        {
            if (auto* r =
                    dynamic_cast<juce::RangedAudioParameter*>(p.state().getParameter(juce::String(key.substr(2)))))
            {
                LMWSynthProcessor::setNormalised(*r, static_cast<float>(std::strtod(text.c_str(), nullptr)));
            }
        }
        else if (key.rfind("c:", 0) == 0)
        {
            const auto in = lmw::dsp::inputByName(key.substr(2));
            if (!in)
            {
                continue;
            }
            p.requestPatch(*in, lmw::dsp::Patch::none);
            if (const auto pins =
                    text.empty() ? std::optional<std::vector<lmw::dsp::Patch::Pin>>() : lmw::dsp::pinsFromText(text))
            {
                for (const auto& pin : *pins)
                {
                    p.requestPatch(*in, pin.source, pin.level);
                }
            }
        }
        else if (key == "schematic")
        {
            p.setSchematicLayout(juce::String::fromUTF8(text.c_str()));
        }
        else if (key == "rack")
        {  // Spec S7.19 S
            p.setRackLayout(juce::String::fromUTF8(text.c_str()));
        }
        else if (key == "name")
        {
            p.setPatchName(juce::String::fromUTF8(text.c_str()));
        }
        else if (key == "notes")
        {
            p.setNotes(juce::String::fromUTF8(text.c_str()));
        }
        else if (key == "edit2")
        {  // Spec S6.38
            p.setEditingFlag(text == "1");
        }
        else if (key == "layer")
        {  // Spec S5.33
            p.setLayer(LMWSynthProcessor::layerFromText(text));
        }
        else if (key == "drums")
        {  // Spec S5.39
            p.setDrumPattern(lmw::dsp::parseDrumPattern(text));
        }
        else if (key == "steps")
        {  // Spec S5.49
            p.setStepsPattern(lmw::dsp::stepsParsePattern(text, {}).value_or(lmw::dsp::StepsPattern{}));
        }
        else if (key == "scale")
        {  // Spec S5.55
            p.setScale(lmw::dsp::parseScaleText(text).value_or(lmw::dsp::Scale{}));
        }
        else if (key == "player")
        {  // Spec S5.37
            juce::String error;
            if (text.empty() || !p.loadPlayerFile(juce::File(juce::String::fromUTF8(text.c_str())), error))
            {
                p.unloadPlayer();
            }
        }
        else if (key == "take")
        {  // Spec S5.45: after "player" (the map's order)
            juce::MemoryBlock m;
            if (!text.empty() && m.fromBase64Encoding(juce::String(text)))
            {
                p.setTakeBytes(std::string(static_cast<const char*>(m.getData()), m.getSize()));
            }
            else if (text.empty() && p.takeUnsaved())
            {
                p.unloadPlayer();  // back to no take (a file came back by "player")
            }
        }
        else if (key.rfind("s:", 0) == 0)
        {
            const juce::Identifier id(juce::String(key.substr(2)));
            if (text.empty())
            {
                p.state().state.removeProperty(id, nullptr);
            }
            else
            {
                p.state().state.setProperty(id, juce::String::fromUTF8(text.c_str()), nullptr);
            }
        }
    }
}
}  // namespace

// Spec S7.19: a replay puts keys back as undo does.
void LMWSynthProcessor::applySoundKeys(const lmw::ui::History::State& changes)
{
    if (changes.empty())
    {
        return;
    }
    const juce::ScopedValueSetter<bool> applying(applyingHistory, true);
    const bool swap = changes.contains("edit2");
    if (swap)
    {
        editBusy.store(true, std::memory_order_release);  // S6.38: the flag and the data change together
    }
    applyState(*this, changes);
    if (swap)
    {
        editBusy.store(false, std::memory_order_release);
    }
}

bool LMWSynthProcessor::undo()
{
    const auto step = history.undo();
    if (!step)
    {
        return false;
    }

    const struct Note
    {
        LMWSynthProcessor& p;
        std::string name;

        ~Note()
        {
            if (p.session())
            {
                p.session()->stepDone(name, false);
            }
        }
    } note{*this, step->name};  // S7.19

    const juce::ScopedValueSetter<bool> applying(applyingHistory, true);
    editBusy.store(true, std::memory_order_release);  // S6.38: the flag and the data change together

    const struct Done
    {
        std::atomic<bool>& b;

        ~Done()
        {
            b.store(false, std::memory_order_release);
        }
    } done{editBusy};

    applyState(*this, step->before);
    return true;
}

bool LMWSynthProcessor::redo()
{
    const auto step = history.redo();
    if (!step)
    {
        return false;
    }

    const struct Note
    {
        LMWSynthProcessor& p;
        std::string name;

        ~Note()
        {
            if (p.session())
            {
                p.session()->stepDone(name, true);
            }
        }
    } note{*this, step->name};  // S7.19

    const juce::ScopedValueSetter<bool> applying(applyingHistory, true);
    editBusy.store(true, std::memory_order_release);  // S6.38: the flag and the data change together

    const struct Done
    {
        std::atomic<bool>& b;

        ~Done()
        {
            b.store(false, std::memory_order_release);
        }
    } done{editBusy};

    applyState(*this, step->after);
    return true;
}

void LMWSynthProcessor::parameterGestureChanged(int index, bool starting)
{
    if (applyingHistory || gesture.writing)
    {
        return;  // S10.16: a 9P gesture's write joins its step at the end
    }
    auto* mm = juce::MessageManager::getInstanceWithoutCreating();
    if (mm == nullptr || !mm->isThisTheMessageThread())
    {
        return;  // the message thread only (S6.14)
    }
    if (!starting)
    {
        endStep();
        return;
    }
    const auto& params = getParameters();
    beginStep(index >= 0 && index < params.size() ? params[index]->getName(100).toStdString() : std::string("change"));
}

// Spec S10.16 (Phase 107): the 9P gesture. Its step holds only the parameters written during it: the start state is
// now with those keys put back to their values before the gesture (C a).
void LMWSynthProcessor::gestureBegin()
{
    gestureEnd();
    gesture = {};
    gesture.open = true;
    gesture.last = juce::Time::getMillisecondCounterHiRes();
}

bool LMWSynthProcessor::gestureEnd()
{
    if (!gesture.open)
    {
        return false;
    }
    auto g = std::move(gesture);
    gesture = {};
    if (g.before.empty())
    {
        return true;
    }
    const auto now = soundState();
    auto start = now;
    for (const auto& [key, value] : g.before)
    {
        start[key] = value;
    }
    const bool mark = editingLayer();  // S6.38: a step on Synth 2 says so
    history.begin(mark ? "Synth 2: " + g.name : g.name, start);
    history.end(now);
    return true;
}

void LMWSynthProcessor::gestureWrite(const juce::RangedAudioParameter& r)
{
    if (!gesture.open)
    {
        return;
    }
    const auto key = "p:" + r.paramID.toStdString();
    if (gesture.before.count(key) == 0)
    {
        char buf[24];
        std::snprintf(buf, sizeof buf, "%.9g", static_cast<double>(r.getValue()));  // as soundState()
        gesture.before[key] = buf;
        if (gesture.firstId.empty())
        {
            gesture.firstId = r.paramID.toStdString();
            gesture.name = r.name.toStdString();
        }
    }
    gesture.last = juce::Time::getMillisecondCounterHiRes();
}

void LMWSynthProcessor::gestureTick()
{
    if (gesture.open && juce::Time::getMillisecondCounterHiRes() - gesture.last > 2000.0)
    {
        gestureEnd();  // B a
    }
}
