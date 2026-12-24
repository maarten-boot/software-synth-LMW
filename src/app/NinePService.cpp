// SPDX-License-Identifier: AGPL-3.0-or-later
#include "ProcessMemory.h"
#include "NinePService.h"
#include "LMWVersion.h"
#include "PluginProcessor.h"
#include "SessionRecorder.h"
#include "PluginEditor.h"
#include "dsp/PatchText.h"
#include <cctype>
#include <chrono>
#include <cstdio>
#include <vector>

namespace
{
std::string trimmed(std::string_view s)
{
    while (!s.empty() && (s.back() == '\n' || s.back() == '\r' || s.back() == ' ' || s.back() == '\t'))
    {
        s.remove_suffix(1);
    }
    while (!s.empty() && (s.front() == ' ' || s.front() == '\t'))
    {
        s.remove_prefix(1);
    }
    return std::string(s);
}

std::string name(std::string_view n)
{
    return std::string(n);
}
}  // namespace

NinePService::NinePService(LMWSynthProcessor& p) : shared(std::make_shared<Shared>())
{
    shared->processor = &p;
    build();
}

NinePService::~NinePService()
{
    shared->stopping = true;
    shared->processor = nullptr;  // message thread: queued calls now do nothing
    if (listener)
    {
        listener->stop();  // waiting 9P threads see `stopping` and return
    }
}

std::optional<std::string> NinePService::onMessageThread(std::function<std::string(LMWSynthProcessor&)> fn)
{
    if (shared->stopping || juce::MessageManager::getInstanceWithoutCreating() == nullptr)
    {
        return std::nullopt;
    }

    struct Pending
    {
        juce::WaitableEvent done;
        std::string result;
        bool ran = false;
    };

    auto pending = std::make_shared<Pending>();
    auto state = shared;
    juce::MessageManager::callAsync(
        [state, pending, fn]
        {
            if (state->processor != nullptr)
            {
                pending->result = fn(*state->processor);
                pending->ran = true;
            }
            pending->done.signal();
        });
    // Spec S10.12: give up after 5 s ("busy"); a change may then still be applied later. Measured by
    // the clock, not by counting waits: a wait(50) can take much longer (macOS timer coalescing: 14.5 s
    // for "5 s" in CI, T-S10.12).
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
    while (!pending->done.wait(50))
    {
        if (shared->stopping || std::chrono::steady_clock::now() >= deadline)
        {
            return std::nullopt;
        }
    }
    if (!pending->ran)
    {
        return std::nullopt;
    }
    return pending->result;
}

std::optional<std::string> NinePService::readFile(const std::string& path, std::string& error) const
{
    if (juce::MessageManager::getInstanceWithoutCreating() != nullptr &&
        juce::MessageManager::getInstance()->isThisTheMessageThread())
    {
        error = "not from the message thread";
        return std::nullopt;
    }
    const int id = tree.find(path);
    if (id <= 0 || tree.node(id).dir || !tree.node(id).read)
    {
        error = path + ": no such file";
        return std::nullopt;
    }
    return tree.node(id).read();
}

bool NinePService::writeFile(const std::string& path, const std::string& text, std::string& error) const
{
    if (juce::MessageManager::getInstanceWithoutCreating() != nullptr &&
        juce::MessageManager::getInstance()->isThisTheMessageThread())
    {
        error = "not from the message thread";
        return false;
    }
    const int id = tree.find(path);
    if (id <= 0 || tree.node(id).dir)
    {
        error = path + ": no such file";
        return false;
    }
    if (!tree.node(id).write)
    {
        error = path + ": permission denied";
        return false;
    }
    error = tree.node(id).write(text);
    return error.empty();
}

void NinePService::build()
{
    using lmw::dsp::In;
    using lmw::dsp::Out;
    auto& proc = *shared->processor;

    tree.file("source",
              []
              {
                  return std::string(sourceUrl) + "\n";
              });
    tree.file("version",
              []
              {
                  return std::string(LMW_VERSION " " LMW_COMMIT "\n");
              });  // Spec S6.10, S10.10

    // /serial: a number that goes up with every change (Spec S10.10; Kukel polls it instead of /patch).
    tree.file("serial",
              [this]
              {
                  const auto* p = shared->processor;
                  return std::to_string(p != nullptr ? p->changeCount() : 0) + "\n";
              });

    // /load (Spec S6.28): cpu %, peak % (5 s), voices playing, overruns, xruns (standalone), memory MB.
    tree.file("load",
              [this]
              {
                  const auto* p = shared->processor;
                  if (p == nullptr)
                  {
                      return std::string();
                  }
                  auto l = p->loadInfo();
                  l.memoryMB = lmw::app::residentMemoryMB();
                  return lmw::dsp::loadText(l);
              });

    // /keys: "on <note> [velocity]" and "off <note>" lines, played like the on-screen keyboard (Spec
    // S10.10). All lines are checked first; velocity 1-127 (default 100, 0 = off); notes 0-127.
    tree.file(
        "keys",
        []
        {
            return std::string();
        },
        [this](std::string_view text) -> std::string
        {
            struct Key
            {
                bool on;
                int note;
                int velocity;
            };
            std::vector<Key> keys;
            std::optional<float> bend, mod;  // Spec S6.24: "bend -1..1", "mod 0..1"
            while (!text.empty())
            {
                const auto nl = text.find('\n');
                const auto line = trimmed(text.substr(0, nl));
                text = nl == std::string_view::npos ? std::string_view{} : text.substr(nl + 1);
                if (line.empty())
                {
                    continue;
                }
                std::vector<std::string> words;
                for (std::size_t at = 0; at < line.size();)
                {
                    const auto start = line.find_first_not_of(" \t", at);
                    if (start == std::string::npos)
                    {
                        break;
                    }
                    const auto end = line.find_first_of(" \t", start);
                    words.push_back(line.substr(start, end == std::string::npos ? std::string::npos : end - start));
                    at = end == std::string::npos ? line.size() : end;
                }
                auto number = [](const std::string& w, int lo, int hi) -> std::optional<int>
                {
                    if (w.empty() || w.size() > 3 || w.find_first_not_of("0123456789") != std::string::npos)
                    {
                        return std::nullopt;
                    }
                    const int v = std::stoi(w);
                    return v >= lo && v <= hi ? std::optional<int>(v) : std::nullopt;
                };
                if (words.size() == 2 && (words[0] == "bend" || words[0] == "mod"))
                {  // the wheels (S6.24)
                    char* end = nullptr;
                    const float v = std::strtof(words[1].c_str(), &end);
                    const bool isBend = words[0] == "bend";
                    if (end == words[1].c_str() || *end != 0 || !std::isfinite(v) || v < (isBend ? -1.0f : 0.0f) ||
                        v > 1.0f)
                    {
                        return "bad key line: " + line + (isBend ? " (bend -1 .. 1)" : " (mod 0 .. 1)");
                    }
                    (isBend ? bend : mod) = v;
                    continue;
                }
                const bool on = !words.empty() && words[0] == "on", off = !words.empty() && words[0] == "off";
                const auto note = words.size() >= 2 ? number(words[1], 0, 127) : std::nullopt;
                const auto velocity = words.size() == 3 ? number(words[2], 0, 127) : std::optional<int>(100);
                if (!(on || off) || !note || !velocity || words.size() > (on ? 3u : 2u))
                {
                    return "bad key line: " + line;
                }
                keys.push_back({on && *velocity > 0, *note, *velocity});
            }
            return onMessageThread(
                       [keys, bend, mod](LMWSynthProcessor& p)
                       {
                           p.requestWheels(bend, mod);
                           for (const auto& k : keys)
                           {
                               p.playKey(k.on, k.note, k.velocity);
                           }
                           return std::string();
                       })
                .value_or("busy");
        });

    // /info: every parameter described as JSON (Spec S10.10; for the Kukel GUI, 2026-11-17).
    tree.file("info",
              [info = proc.parameterInfo()]
              {
                  return info;
              });

    // /params/<module>/<name>: every parameter, the dotted ID as path (Spec S10.10).
    for (auto* param : proc.getParameters())
    {
        auto* r = dynamic_cast<juce::RangedAudioParameter*>(param);
        if (r == nullptr)
        {
            continue;
        }
        auto path = "params/" + r->paramID.toStdString();
        std::replace(path.begin(), path.end(), '.', '/');
        tree.file(
            path,
            [p = &proc, r]
            {
                return p->currentText(*r) + "\n";
            },  // atomics and a mutex: any thread
            [this, r](std::string_view text) -> std::string
            {
                const auto value = LMWSynthProcessor::parseValue(
                    *r, juce::String::fromUTF8(text.data(), static_cast<int>(text.size())));
                if (!value)
                {
                    return "bad value";
                }
                const float v = *value;
                return onMessageThread(
                           [r, v, written = std::string(text)](LMWSynthProcessor& p)
                           {
                               if (r->paramID == lmw::param::patchModular)  // Spec S5.47: the cables change with it
                               {
                                   return p.setModular(r->convertFrom0to1(v) >= 0.5f) ? std::string()
                                                                                      : std::string("busy");
                               }
                               if (p.gestureOpen())
                               {  // Spec S10.16: one step at the gesture's end
                                   p.rememberText(*r, written);
                                   p.gestureSet(*r, v);
                                   return std::string();
                               }
                               p.beginStep(r->name.toStdString());  // Spec S6.14: one step per write
                               p.rememberText(*r, written);         // reads back as written (S10.10)
                               LMWSynthProcessor::setNormalised(*r, v);
                               p.endStep();
                               return std::string();
                           })
                    .value_or("busy");
            });
    }

    // Spec S10.16 (Phase 107): /gesture — "begin" / "end": the /params writes between are one undo step (a GUI's slider
    // drag); ends by itself 2 s after the last write. Reads "none" or "open <first parameter id>".
    tree.file(
        "gesture",
        [this]
        {
            return onMessageThread(
                       [](LMWSynthProcessor& p)
                       {
                           return p.gestureText() + "\n";
                       })
                .value_or("busy\n");
        },
        [this](std::string_view text) -> std::string
        {
            std::string t(text);
            while (!t.empty() && std::isspace(static_cast<unsigned char>(t.back())))
            {
                t.pop_back();
            }
            if (t != "begin" && t != "end")
            {
                return "gesture: begin or end";
            }
            return onMessageThread(
                       [t](LMWSynthProcessor& p)
                       {
                           if (t == "begin")
                           {
                               p.gestureBegin();
                           }
                           else
                           {
                               p.gestureEnd();
                           }
                           return std::string();
                       })
                .value_or("busy");
        });

    // /cables: "input=pins" lines, e.g. "vcf1.cutoff=env2.out@0.5+lfo1.out" (Spec S10.10, S5.14).
    tree.file(
        "cables",
        [this]
        {
            return onMessageThread(
                       [](LMWSynthProcessor& p)
                       {
                           std::string out;
                           const auto& patch = p.currentPatch();
                           for (int i = 0; i < lmw::dsp::numInputs; ++i)
                           {
                               const auto in = static_cast<In>(i);
                               if (!patch.isPatched(in))
                               {
                                   continue;
                               }
                               out += name(lmw::dsp::inputNames[static_cast<std::size_t>(i)]) + "=" +
                                      lmw::dsp::pinsToText(patch, in) + "\n";
                           }
                           return out;
                       })
                .value_or("");
        },
        [this](std::string_view text) -> std::string
        {
            // Check every line first, then apply all of them on the message thread.
            // "input=pins" sets all pins of the input; "input=" removes them; "clear" removes every cable.
            struct Change
            {
                bool clear = false;
                In in{};
                std::vector<lmw::dsp::Patch::Pin> pins;
            };
            std::vector<Change> changes;
            while (!text.empty())
            {
                const auto nl = text.find('\n');
                const auto line = trimmed(text.substr(0, nl));
                text = nl == std::string_view::npos ? std::string_view{} : text.substr(nl + 1);
                if (line.empty())
                {
                    continue;
                }
                if (line == "clear")
                {
                    changes.push_back({true, {}, {}});
                    continue;
                }
                const auto eq = line.find('=');
                if (eq == std::string::npos)
                {
                    return "bad cable line: " + line;
                }
                const auto in = lmw::dsp::inputByName(trimmed(line.substr(0, eq)));
                if (!in)
                {
                    return "unknown input: " + trimmed(line.substr(0, eq));
                }
                const auto pinText = trimmed(line.substr(eq + 1));
                const auto pins = lmw::dsp::pinsFromText(pinText);
                if (!pins)
                {
                    return "bad cables (unknown output, bad level, output twice or more than 4): " + pinText;
                }
                for (const auto& pin : *pins)  // Spec S5.21
                {
                    if (pin.level < lmw::dsp::minLevel(*in))
                    {
                        return "not possible: " + trimmed(line.substr(0, eq)) +
                               " is an audio or gate input: levels 0 to 100 %, "
                               "only modulation inputs take a negative level";
                    }
                }
                for (const auto& pin : *pins)  // Spec S7.6: two domains
                {
                    if (!lmw::dsp::canConnect(*in, static_cast<lmw::dsp::Out>(pin.source)))
                    {
                        return "not possible: " + trimmed(line.substr(0, eq)) + " is " +
                               (lmw::dsp::isEffectIn(*in) ? "an effect" : "a synth") + " input, " +
                               name(lmw::dsp::outputNames[static_cast<std::size_t>(pin.source)]) + " is not";
                    }
                }
                changes.push_back({false, *in, *pins});
            }
            return onMessageThread(
                       [changes](LMWSynthProcessor& p)
                       {
                           p.beginStep("cables");  // Spec S6.14
                           for (const auto& c : changes)
                           {
                               if (c.clear)
                               {
                                   p.setPatch(lmw::dsp::Patch{});
                                   continue;
                               }
                               p.requestPatch(c.in, lmw::dsp::Patch::none);
                               for (const auto& pin : c.pins)
                               {
                                   p.requestPatch(c.in, pin.source, pin.level);
                               }
                           }
                           p.endStep();
                           return std::string();
                       })
                .value_or("busy");
        });

    // /patch: the whole patch text; writing loads it when the file is closed (Spec S7.1, S10.11).
    tree.file(
        "patch",
        [this]
        {
            return onMessageThread(
                       [](LMWSynthProcessor& p)
                       {
                           return p.patchText(p.patchName()).toStdString();
                       })
                .value_or("");
        },
        [this](std::string_view text) -> std::string
        {
            const std::string copy(text);
            return onMessageThread(
                       [copy](LMWSynthProcessor& p)
                       {
                           juce::String error;
                           p.beginStep("patch");  // Spec S6.14
                           const bool ok = p.loadPatchText(juce::String::fromUTF8(copy.c_str()), error);
                           p.endStep();
                           juce::ignoreUnused(ok);  // S5.55: loaded, but an unreadable scale: said too
                           return error.toStdString();
                       })
                .value_or("busy");
        },
        true);

    // /notes: the Notes text (Spec S7.2).
    // Spec S6.14: writing anything to /undo or /redo takes back or redoes one step; /history lists them.
    tree.file(
        "undo",
        []
        {
            return std::string();
        },
        [this](std::string_view) -> std::string
        {
            return onMessageThread(
                       [](LMWSynthProcessor& p)
                       {
                           return p.undo() ? std::string() : std::string("nothing to undo");
                       })
                .value_or("busy");
        });
    tree.file(
        "redo",
        []
        {
            return std::string();
        },
        [this](std::string_view) -> std::string
        {
            return onMessageThread(
                       [](LMWSynthProcessor& p)
                       {
                           return p.redo() ? std::string() : std::string("nothing to redo");
                       })
                .value_or("busy");
        });
    tree.file("history",
              [this]
              {
                  return onMessageThread(
                             [](LMWSynthProcessor& p)
                             {
                                 return p.steps().lines();
                             })
                      .value_or("");
              });

    tree.file(
        "notes",
        [this]
        {
            return onMessageThread(
                       [](LMWSynthProcessor& p)
                       {
                           return p.notes().toStdString();
                       })
                .value_or("");
        },
        [this](std::string_view text) -> std::string
        {
            const std::string copy(text);
            return onMessageThread(
                       [copy](LMWSynthProcessor& p)
                       {
                           p.setNotes(juce::String::fromUTF8(copy.c_str()));
                           return std::string();
                       })
                .value_or("busy");
        },
        true);

    // Spec S7.12 (Phase 31): /preset (w) as the Presets menus, /view (rw) the tab, size, compact view, keyboard and
    // where the panels are, /snapshot (r) the window as PNG. They use the window: without one they say so.
    const auto withEditor = [this](std::function<std::string(LMWSynthEditor&)> fn, std::string none)
    {
        return onMessageThread(
            [fn, none](LMWSynthProcessor& p)
            {
                auto* e = dynamic_cast<LMWSynthEditor*>(p.getActiveEditor());
                return e != nullptr ? fn(*e) : none;
            });
    };
    tree.file(
        "preset",
        []
        {
            return std::string();
        },
        [withEditor](std::string_view text) -> std::string
        {
            const std::string copy(text);
            return withEditor(
                       [copy](LMWSynthEditor& e)
                       {
                           return e.runPreset(copy);
                       },
                       "no window open: /preset needs the LMW-Synth window")
                .value_or("busy");
        });
    // Spec S10.15: /presets (r) — the names /preset takes (instrument, module, drums), tab separated.
    tree.file("presets",
              [p = &proc]
              {
                  std::vector<std::string> modules;
                  for (auto* param : p->getParameters())
                  {
                      if (auto* r = dynamic_cast<juce::RangedAudioParameter*>(param))
                      {
                          const auto id = r->paramID.toStdString();
                          const auto m = id.substr(0, id.find('.'));
                          if (std::find(modules.begin(), modules.end(), m) == modules.end())
                          {
                              modules.push_back(m);
                          }
                      }
                  }
                  return LMWSynthEditor::presetsText(modules);
              });
    tree.file(
        "view",
        [withEditor]
        {
            return withEditor(
                       [](LMWSynthEditor& e)
                       {
                           return e.viewText();
                       },
                       "no window\n")
                .value_or("");
        },
        [withEditor](std::string_view text) -> std::string
        {
            const std::string copy(text);
            return withEditor(
                       [copy](LMWSynthEditor& e)
                       {
                           return e.applyView(copy);
                       },
                       "no window open")
                .value_or("busy");
        });
    // Spec S7.18: /modules (read only, JSON) — the panels and views with their settings and sockets (the editor's).
    tree.file("modules",
              [withEditor]
              {
                  return withEditor(
                             [](LMWSynthEditor& e)
                             {
                                 return e.modulesJson();
                             },
                             "no window\n")
                      .value_or("");
              });
    // Spec S5.39: /drums — the pattern: reads "on" or "off", then (S5.41) "running", "armed" or "stopped", then a line
    // "tN = x..X..o." per track; takes run, stop, toggle (S5.41: the drums' own Run), on, off, or such lines (they
    // replace those tracks; one undo step).
    tree.file(
        "drums",
        [this]
        {
            return onMessageThread(
                       [](LMWSynthProcessor& p)
                       {
                           const bool on = p.state().getRawParameterValue(lmw::param::drumsOn)->load() >= 0.5f;
                           static constexpr const char* states[] = {"stopped\n", "armed\n", "running\n"};  // S5.41
                           return std::string(on ? "on\n" : "off\n") + states[p.drumsState()] +
                                  lmw::dsp::drumPatternText(p.drumPattern());
                       })
                .value_or("");
        },
        [this](std::string_view text) -> std::string
        {
            std::string t(text);
            while (!t.empty() && std::isspace(static_cast<unsigned char>(t.back())))
            {
                t.pop_back();
            }
            return onMessageThread(
                       [t](LMWSynthProcessor& p) -> std::string
                       {
                           if (t == "run" || t == "stop" || t == "toggle")
                           {  // S5.41: the drums' own Run
                               p.setDrumsRunning(t == "run" || (t == "toggle" && !p.drumsRunning()));
                               return {};
                           }
                           if (t == "on" || t == "off")
                           {
                               if (auto* r = dynamic_cast<juce::RangedAudioParameter*>(
                                       p.state().getParameter(lmw::param::drumsOn)))
                               {
                                   LMWSynthProcessor::setNormalised(*r, t == "on" ? 1.0f : 0.0f);
                               }
                               return {};
                           }
                           if (t.find('=') == std::string::npos)
                           {
                               return "drums: run, stop, toggle, on, off, or lines t1 = x...X...o... (t1 to t8)";
                           }
                           const LMWSynthProcessor::ScopedStep step(p, "Drum pattern");
                           p.setDrumPattern(lmw::dsp::parseDrumPattern(t, p.drumPattern()));
                           return {};
                       })
                .value_or("busy");
        });
    // Spec S5.55: /scale — reads "on" or "off", "root D", "a4 440", then the scale ("name = ", "keys = by scale | in a
    // row", its Scala files as "scl = " and "kbm = " lines); takes the same lines, a built-in scale's name, or a .scl
    // file as it is.
    tree.file(
        "scale",
        [this]
        {
            return onMessageThread(
                       [](LMWSynthProcessor& p)
                       {
                           return p.scaleReport();
                       })
                .value_or("");
        },
        [this](std::string_view text) -> std::string
        {
            const std::string copy(text);
            return onMessageThread(
                       [copy](LMWSynthProcessor& p) -> std::string
                       {
                           return p.scaleCommand(copy);
                       })
                .value_or("busy");
        });
    // Spec S5.49: /steps — STEPS: reads "running" (with the step each track plays: "running 3 1 - 7") or "stopped",
    // then (Phase 103) "record N after K" while a track is armed, then the pattern "tN = C4/8@100 E4+G4/16 -/16 …"
    // per track; takes run, stop, toggle, clear, record 1 … 4 | off, rest, tie, back (step record), or such lines
    // (they replace those tracks; one undo step). Phase 104: record also while running ("record N live" after the
    // running line, "record N live erase" while erasing); erase on | off.
    tree.file(
        "steps",
        [this]
        {
            return onMessageThread(
                       [](LMWSynthProcessor& p)
                       {
                           p.drainStepsKeys();  // Phase 103: keys just played are recorded
                           std::string s = "stopped\n";
                           if (p.stepsArmed() >= 0)
                           {
                               s = "stopped\nrecord " + std::to_string(p.stepsArmed() + 1) + " after " +
                                   std::to_string(p.stepsRecordAfter() + 1) + "\n";
                           }
                           if (p.stepsPlaying())
                           {
                               s = "running";
                               for (int t = 0; t < lmw::dsp::stepsTracks; ++t)
                               {
                                   s += p.stepsStep(t) < 0 ? std::string(" -")
                                                           : " " + std::to_string(p.stepsStep(t) + 1);
                               }
                               s += "\n";
                               if (p.stepsArmed() >= 0)
                               {
                                   s += "record " + std::to_string(p.stepsArmed() + 1) + " live" +
                                        (p.stepsErasing() ? " erase" : "") + "\n";
                               }
                           }
                           return s + lmw::dsp::stepsPatternText(p.stepsPattern());
                       })
                .value_or("");
        },
        [this](std::string_view text) -> std::string
        {
            std::string t(text);
            while (!t.empty() && std::isspace(static_cast<unsigned char>(t.back())))
            {
                t.pop_back();
            }
            while (!t.empty() && std::isspace(static_cast<unsigned char>(t.front())))
            {
                t.erase(t.begin());
            }
            return onMessageThread(
                       [t](LMWSynthProcessor& p) -> std::string
                       {
                           if (t == "run" || t == "stop" || t == "toggle")
                           {
                               p.setStepsRunning(t == "run" || (t == "toggle" && !p.stepsRunning()));
                               return {};
                           }
                           if (t.rfind("record", 0) == 0)
                           {  // Phase 103: record 1 … 4 | off
                               const auto arg = t.size() > 6 ? std::string_view(t).substr(t.find_first_not_of(' ', 6))
                                                             : std::string_view{};
                               if (arg == "off")
                               {
                                   p.setStepsArmed(-1, -1);
                                   return {};
                               }
                               if (arg.size() != 1 || arg[0] < '1' || arg[0] > '4')
                               {
                                   return "steps: record 1 … 4, or record off";
                               }
                               if (p.stepsKeyModeLocked())
                               {
                                   return "steps: no record in Mode Key (the keys transpose)";
                               }
                               const int tr = arg[0] - '1';
                               p.drainStepsKeys();
                               p.setStepsArmed(tr, p.stepsPattern().tracks[static_cast<std::size_t>(tr)].length - 1);
                               return {};
                           }
                           if (t == "erase on" || t == "erase off")
                           {  // Phase 104 (104-D): while recording live
                               if (t == "erase on" && !p.stepsLiveRecording())
                               {
                                   return "steps: erase needs live record (record 1 … 4 while running)";
                               }
                               p.setStepsErase(t == "erase on");
                               return {};
                           }
                           if (t == "rest" || t == "tie" || t == "back")
                           {  // Phase 103 (103-D): while a track is armed
                               if (p.stepsArmed() < 0)
                               {
                                   return "steps: " + t + " needs an armed track (record 1 … 4)";
                               }
                               if (p.stepsPlaying())
                               {
                                   return "steps: " + t + " only while stopped (live: erase on | off)";
                               }
                               p.drainStepsKeys();
                               const bool done = t == "rest"  ? p.stepsRecordRest()
                                                 : t == "tie" ? p.stepsRecordTie()
                                                              : p.stepsRecordBack();
                               return done ? std::string() : "steps: nothing to " + t;
                           }
                           if (t == "clear")
                           {
                               const LMWSynthProcessor::ScopedStep step(p, "Steps cleared");
                               p.setStepsPattern({});
                               return {};
                           }
                           if (t.find('=') == std::string::npos)
                           {
                               return "steps: run, stop, toggle, clear, record 1 … 4 | off, rest, tie, back, erase on | off, or lines t1 = C4/8@100 E4+G4/16 -/16 … (t1 to t4)";
                           }
                           std::string why;
                           const auto pattern = lmw::dsp::stepsParsePattern(t, p.stepsPattern(), &why);
                           if (!pattern)
                           {
                               return why;
                           }
                           const LMWSynthProcessor::ScopedStep step(p, "Steps pattern");
                           p.setStepsPattern(*pattern);
                           return {};
                       })
                .value_or("busy");
        });
    // Spec S5.37: /player — the music box: reads "no file", "stopped <name>" or "playing m:ss / m:ss <name>"; takes
    // load <path>, play, stop, loop on|off (load: one undo step). Spec S5.45: also "armed", "count-in", "recording
    // m:ss"; an unsaved take is named "take (not saved)"; takes record, overdub on|off, click on|off, quantise
    // 1/8|1/16|1/32, save <path>; stop also ends a recording.
    tree.file(
        "player",
        [this]
        {
            return onMessageThread(
                       [](LMWSynthProcessor& p)
                       {
                           p.drainRecording();  // S5.45: a take that just ended is there
                           const auto mmss = [](double t)
                           {
                               char b[16];
                               std::snprintf(b, sizeof b, "%d:%02d", static_cast<int>(t) / 60,
                                             static_cast<int>(t) % 60);
                               return std::string(b);
                           };
                           using R = LMWSynthProcessor::RecState;
                           switch (p.recordState())
                           {
                               case R::Armed: return std::string("armed\n");
                               case R::CountIn: return std::string("count-in\n");
                               case R::Recording: return "recording " + mmss(p.recordTime()) + "\n";
                               case R::Off: break;
                           }
                           const auto* s = p.playerSong();
                           if (s == nullptr)
                           {
                               return std::string("no file\n");
                           }
                           const auto name = p.playerName().toStdString();
                           return p.playerPlaying() ? "playing " + mmss(p.playerPosition()) + " / " + mmss(s->length) +
                                                          " " + name + "\n"
                                                    : "stopped " + name + "\n";
                       })
                .value_or("");
        },
        [this](std::string_view text) -> std::string
        {
            std::string t(text);
            while (!t.empty() && std::isspace(static_cast<unsigned char>(t.back())))
            {
                t.pop_back();
            }
            return onMessageThread(
                       [t](LMWSynthProcessor& p) -> std::string
                       {
                           if ((t == "play" || t == "record") && p.playerOff())
                           {
                               return "player: off while the session is recorded";  // S7.19
                           }
                           if (t == "play")
                           {
                               if (p.playerSong() == nullptr)
                               {
                                   return "player: no file loaded";
                               }
                               p.setPlayerPlaying(true);
                               return {};
                           }
                           if (t == "stop")
                           {
                               p.stopRecording();
                               p.setPlayerPlaying(false);
                               return {};
                           }
                           if (t == "record")
                           {
                               p.startRecording();
                               return {};
                           }
                           const auto choice = [&p](const char* id, float v)
                           {
                               if (auto* r = dynamic_cast<juce::RangedAudioParameter*>(p.state().getParameter(id)))
                               {
                                   LMWSynthProcessor::setNormalised(*r, v);
                               }
                           };
                           if (t == "overdub on" || t == "overdub off")
                           {
                               choice(lmw::param::playerOverdub, t == "overdub on" ? 1.0f : 0.0f);
                               return {};
                           }
                           if (t == "click on" || t == "click off")
                           {
                               choice(lmw::param::playerClick, t == "click on" ? 1.0f : 0.0f);
                               return {};
                           }
                           if (t == "quantise 1/8" || t == "quantise 1/16" || t == "quantise 1/32")
                           {
                               return p.quantiseTake(std::stoi(t.substr(11)))
                                          ? std::string()
                                          : std::string("player: nothing to quantise");
                           }
                           if (t.rfind("save ", 0) == 0)
                           {
                               juce::String error;
                               const LMWSynthProcessor::ScopedStep step(p, "Save take");
                               return p.saveTake(juce::File(juce::String::fromUTF8(t.substr(5).c_str())), error)
                                          ? std::string()
                                          : error.toStdString();
                           }
                           if (t == "loop on" || t == "loop off")
                           {
                               if (auto* r = p.state().getParameter(lmw::param::playerLoop))
                               {
                                   LMWSynthProcessor::setNormalised(*dynamic_cast<juce::RangedAudioParameter*>(r),
                                                                    t == "loop on" ? 1.0f : 0.0f);
                               }
                               return {};
                           }
                           if (t.rfind("load ", 0) == 0)
                           {
                               juce::String error;
                               const LMWSynthProcessor::ScopedStep step(p, "MIDI file");
                               return p.loadPlayerFile(juce::File(juce::String::fromUTF8(t.substr(5).c_str())), error)
                                          ? std::string()
                                          : error.toStdString();
                           }
                           return "player: load <path>, play, stop, loop on|off, record, overdub on|off, click on|off, quantise 1/8|1/16|1/32, save <path>";
                       })
                .value_or("busy");
        });
    // Spec S7.19: /session — the session recorder (standalone): reads off / on / recording <file> m:ss / replaying
    // <file> m:ss / m:ss [paused]; takes on, off, replay <file> | current | last (AT), play, pause, stop, exit, start,
    // back, forward, prev-change, next-change, prev-file, next-file, seek m:ss, at hh:mm, speed 0.5|1|2, flush (Phase
    // 94: W–AD).
    tree.file(
        "session",
        [this]
        {
            return onMessageThread(
                       [](LMWSynthProcessor& p)
                       {
                           return p.session() ? p.session()->statusText() : std::string("not here (standalone only)\n");
                       })
                .value_or("");
        },
        [this](std::string_view text) -> std::string
        {
            std::string t(text);
            while (!t.empty() && std::isspace(static_cast<unsigned char>(t.back())))
            {
                t.pop_back();
            }
            return onMessageThread(
                       [t](LMWSynthProcessor& p) -> std::string
                       {
                           return p.session() ? p.session()->command(t) : std::string("session: standalone only");
                       })
                .value_or("busy");
        });
    // Spec S5.35: /seq — the sequencer: reads "running step <n>" (1-16) or "stopped"; takes run, stop (or toggle).
    tree.file(
        "seq",
        [p = &proc]
        {  // S5.36: a second line for SEQ 2 (step, off, or "-" while waiting)
            if (!p->seqRunning())
            {
                return std::string("stopped\n");
            }
            const int step = p->seqStep(0), step2 = p->seqStep(1);
            const bool on2 = p->state().getRawParameterValue(lmw::param::seq2On)->load() >= 0.5f;
            const auto first =
                step < 0 ? std::string("running (waiting)\n") : "running step " + std::to_string(step + 1) + "\n";
            return first + "seq2 " +
                   (!on2        ? std::string("off")
                    : step2 < 0 ? std::string("-")
                                : "step " + std::to_string(step2 + 1)) +
                   (p->seq2Chained() ? " (chained)" : "") + "\n";
        },
        [p = &proc](std::string_view text) -> std::string
        {
            std::string t(text);
            while (!t.empty() && std::isspace(static_cast<unsigned char>(t.back())))
            {
                t.pop_back();
            }
            if (t == "run")
            {
                p->setSeqRunning(true);
            }
            else if (t == "stop")
            {
                p->setSeqRunning(false);
            }
            else if (t == "toggle")
            {
                p->setSeqRunning(!p->seqRunning());
            }
            else
            {
                return "seq: run, stop or toggle";
            }
            return std::string();
        });
    // Spec S5.33: /layer — the LAYER's sound: reads its name ("off" without one); takes a preset name (built-in or
    // own), "copy" (the main sound), "swap" or "off". Each write is one undo step. Spec S6.38: a second line "editing
    // Synth 2" while the layer is edited in the normal views; "edit" / "back" start and end that; the others end it
    // first.
    tree.file(
        "layer",
        [this]
        {
            return onMessageThread(
                       [](LMWSynthProcessor& p)
                       {
                           // S6.38: while Synth 2 is edited the layer's data holds the main sound: name the true layer
                           if (p.editingLayer())
                           {
                               return p.patchName().toStdString() + "\nediting Synth 2\n";
                           }
                           return (p.layerSound() ? p.layerSound()->name : std::string("off")) + "\n";
                       })
                .value_or("");
        },
        [this](std::string_view text) -> std::string
        {
            std::string t(text);
            while (!t.empty() && std::isspace(static_cast<unsigned char>(t.back())))
            {
                t.pop_back();
            }
            while (!t.empty() && std::isspace(static_cast<unsigned char>(t.front())))
            {
                t.erase(t.begin());
            }
            if (t.empty())
            {
                return "layer: a preset name, copy, swap, off, edit or back";
            }
            return onMessageThread(
                       [t](LMWSynthProcessor& p)
                       {
                           const juce::String w = juce::String::fromUTF8(t.c_str());
                           juce::String error;
                           if (w.equalsIgnoreCase("edit") || w.equalsIgnoreCase("back"))
                           {  // S6.38
                               const bool on = w.equalsIgnoreCase("edit");
                               const LMWSynthProcessor::ScopedStep step(p, on ? "Edit Synth 2" : "Back to Synth 1");
                               return p.setEditingLayer(on, error) ? std::string() : error.toStdString();
                           }
                           const LMWSynthProcessor::ScopedStep step(p, "Layer " + w);
                           if (!p.setEditingLayer(false, error))
                           {
                               return error.toStdString();  // S6.38: from the true order
                           }
                           if (w.equalsIgnoreCase("off"))
                           {
                               p.setLayer(std::nullopt);
                           }
                           else if (w.equalsIgnoreCase("copy"))
                           {
                               p.setLayer(p.mainAsLayer());
                           }
                           else if (w.equalsIgnoreCase("swap"))
                           {
                               if (!p.swapLayer(error))
                               {
                                   return error.toStdString();
                               }
                           }
                           else if (!p.setLayerPreset(w, error))
                           {
                               return error.toStdString();
                           }
                           return std::string();
                       })
                .value_or("busy");
        });
    // Spec S7.14: the effects order as one line ("comb ensemble delay reverb"); written the same way (also with
    // commas): each of the four once. Sets effects.order (an undo step).
    tree.file(
        "effects",
        [p = &proc]
        {
            std::string s;
            for (const int e : lmw::dsp::effectOrder(p->effectOrder()))
            {
                if (!s.empty())
                {
                    s += ' ';
                }
                s += lmw::dsp::effectNames[static_cast<std::size_t>(e)];
            }
            return s + "\n";
        },
        [this](std::string_view text) -> std::string
        {
            const int index = lmw::dsp::parseEffectOrder(text);
            if (index < 0)
            {
                return "effects: the four effects comb, ensemble, delay, reverb, each once, in the new order";
            }
            return onMessageThread(
                       [index](LMWSynthProcessor& p)
                       {
                           p.setEffectOrder(index);
                           return std::string();
                       })
                .value_or("busy");
        });
    tree.file("snapshot",
              [withEditor]
              {
                  return withEditor(
                             [](LMWSynthEditor& e)
                             {
                                 return e.snapshotPng();
                             },
                             "")
                      .value_or("");
              });

    // /ports: inputs with their normalled source, then outputs (signal-flow order: source -> input); each line ends
    // with the socket's type (S6.19): audio, cv ("cv+audio" for FM / PM) or gate.
    // Spec S5.17: with parallel VCFs, vcf2.in is normalled from mix.out and formant.in from both VCFs
    // ("vcf1.out@0.5+vcf2.out@0.5", as in /cables).
    tree.file("ports",
              [p = &proc]
              {
                  const auto routing = p->vcfRouting();  // an atomic parameter: safe on the 9P thread
                  const int effects = p->effectOrder();  // S7.14
                  std::string ports;
                  for (int i = 0; i < lmw::dsp::numInputs; ++i)
                  {
                      const auto ns =
                          lmw::dsp::normals(static_cast<lmw::dsp::In>(i), routing, effects, p->modular());  // S5.47
                      std::string src = ns.n == 0 ? std::string("none") : std::string();
                      for (int k = 0; k < ns.n; ++k)
                      {
                          const auto& x = ns.s[static_cast<std::size_t>(k)];
                          if (k > 0)
                          {
                              src += "+";
                          }
                          src += lmw::dsp::sourceName(x.source);
                          if (x.level < 1.0f)
                          {
                              char buf[16];
                              std::snprintf(buf, sizeof buf, "@%g", static_cast<double>(x.level));
                              src += buf;
                          }
                      }
                      const auto in = static_cast<lmw::dsp::In>(i);  // Spec S6.19: the type at the end
                      ports += "input  " + name(src) + " -> " +
                               name(lmw::dsp::inputNames[static_cast<std::size_t>(i)]) + "  " +
                               name(lmw::dsp::typeName(lmw::dsp::typeOf(in))) +
                               (lmw::dsp::alsoTakesAudio(in) ? "+audio" : "") + "\n";
                  }
                  for (int o = 0; o < lmw::dsp::numOutputs; ++o)
                  {
                      ports += "output " + name(lmw::dsp::outputNames[static_cast<std::size_t>(o)]) + "  " +
                               name(lmw::dsp::typeName(lmw::dsp::typeOf(static_cast<lmw::dsp::Out>(o)))) + "\n";
                  }
                  return ports;
              });
}

std::string NinePService::start(std::optional<std::pair<std::string, int>> tcp)
{
    listener = std::make_unique<lmw::ninep::Listener>(tree);
    std::string endpoints, error;
    const auto path = lmw::ninep::uniqueSocketPath();
    if (listener->listenUnix(path, error))
    {
        endpoints = "unix!" + path;
    }
    else
    {
        std::fprintf(stderr, "LMW-Synth 9P: %s\n", error.c_str());
    }
    if (tcp)
    {
        for (int port = tcp->second; port < tcp->second + 32 && port <= 65535; ++port)
        {
            if (listener->listenTcp(tcp->first, port, error))
            {
                endpoints +=
                    (endpoints.empty() ? "" : " ") + std::string("tcp!") + tcp->first + "!" + std::to_string(port);
                break;
            }
        }
    }
    return endpoints;
}
