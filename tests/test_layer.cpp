// SPDX-License-Identifier: AGPL-3.0-or-later
// T-S5.33-layer (unit): which engine each note goes to (Layer, Split low / high, Channel 2, Off), transpose, the
// note-off following its note-on, the split key names; the patch file's [layer] sections.
#include "dsp/Layer.h"
#include "app/PatchFile.h"
#include <cstdio>
#include <string>

using namespace lmw::dsp;
static int failures = 0;
#define CHECK(cond)                                                                                                    \
    do                                                                                                                 \
    {                                                                                                                  \
        if (!(cond))                                                                                                   \
        {                                                                                                              \
            std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);                                                \
            ++failures;                                                                                                \
        }                                                                                                              \
    } while (0)

int main()
{
    {  // Off: the main sound only, whatever the mode.
        for (const auto m : {LayerMode::Layer, LayerMode::SplitLow, LayerMode::SplitHigh, LayerMode::Channel2})
        {
            const auto r = routeNote(m, false, 40, 2, 60, 0);
            CHECK(r.main && !r.layer);
        }
    }
    {  // Layer: both, the layer transposed (kept in 0..127).
        const auto r = routeNote(LayerMode::Layer, true, 60, 1, 60, -12);
        CHECK(r.main && r.layer && r.layerNote == 48);
        CHECK(routeNote(LayerMode::Layer, true, 120, 1, 60, 24).layerNote == 127);
        CHECK(routeNote(LayerMode::Layer, true, 5, 1, 60, -24).layerNote == 0);
    }
    {  // Split low: below the split key the layer, from it the main sound; Split high the other way round.
        CHECK(routeNote(LayerMode::SplitLow, true, 59, 1, 60, 0).layer &&
              !routeNote(LayerMode::SplitLow, true, 59, 1, 60, 0).main);
        CHECK(routeNote(LayerMode::SplitLow, true, 60, 1, 60, 0).main &&
              !routeNote(LayerMode::SplitLow, true, 60, 1, 60, 0).layer);
        CHECK(routeNote(LayerMode::SplitHigh, true, 60, 1, 60, 0).layer &&
              !routeNote(LayerMode::SplitHigh, true, 60, 1, 60, 0).main);
        CHECK(routeNote(LayerMode::SplitHigh, true, 59, 1, 60, 0).main &&
              !routeNote(LayerMode::SplitHigh, true, 59, 1, 60, 0).layer);
    }
    {  // Channel 2: channel 2 the layer, every other the main sound.
        CHECK(routeNote(LayerMode::Channel2, true, 60, 2, 60, 0).layer &&
              !routeNote(LayerMode::Channel2, true, 60, 2, 60, 0).main);
        CHECK(routeNote(LayerMode::Channel2, true, 60, 1, 60, 0).main &&
              !routeNote(LayerMode::Channel2, true, 60, 1, 60, 0).layer);
        CHECK(routeNote(LayerMode::Channel2, true, 60, 3, 60, 0).main);
    }
    {  // The note-off goes where its note-on went, also after the mode, split key or transpose changed.
        LayerRouter router;
        const auto on = router.on(LayerMode::SplitLow, true, 50, 1, 60, 12);
        CHECK(on.layer && !on.main && on.layerNote == 62);
        const auto off = router.off(50, 1);
        CHECK(off.layer && !off.main && off.layerNote == 62);
        CHECK(!router.off(50, 1).layer && !router.off(50, 1).main);  // forgotten: nothing recorded
        router.on(LayerMode::Layer, true, 64, 1, 60, 0);
        router.clear();
        CHECK(!router.off(64, 1).main);
        router.on(LayerMode::Channel2, true, 64, 2, 60, 0);  // the same key on two channels: kept apart
        router.on(LayerMode::Channel2, true, 64, 1, 60, 0);
        CHECK(router.off(64, 2).layer && !router.off(64, 2).main);
        const auto o1 = router.off(64, 1);
        CHECK(o1.main && !o1.layer);
    }
    {  // Spec S5.36: a sequencer's Target — 0 the main sound only, 1 the layer only (the main without a layer), 2 as
       // the mode.
        LayerRouter router;
        const auto m = router.on(LayerMode::Layer, true, 60, 15, 60, 0, 0);
        CHECK(m.main && !m.layer);
        const auto l = router.on(LayerMode::Layer, true, 62, 16, 60, 0, 1);
        CHECK(!l.main && l.layer);
        const auto none = router.on(LayerMode::Layer, false, 64, 16, 60, 0, 1);
        CHECK(none.main && !none.layer);
        const auto both = router.on(LayerMode::Layer, true, 65, 15, 60, 0, 2);
        CHECK(both.main && both.layer);
        CHECK(!router.off(62, 16).main && router.off(60, 15).main);  // the offs follow
    }
    {  // Split key names.
        CHECK(std::string(noteName(60)) == "C4" && std::string(noteName(12)) == "C0" &&
              std::string(noteName(108)) == "C8" && std::string(noteName(66)) == "F#4" &&
              std::string(noteName(0)) == "C-1");
        CHECK(layerSplitDefault == 60 && layerSplitHighest - layerSplitLowest + 1 == 97);
    }
    {  // Patch file: [layer] and [layer cables] written and read back; a patch without them has no layer.
        lmw::patchfile::Patch p;
        p.name = "Main";
        p.parameters.push_back({"vcf1.cutoff", "800", {}});
        p.layer.emplace();
        p.layer->name = "Choir (aah) # 2";
        p.layer->parameters.push_back({"vco1.wave", "Saw", {}});
        p.layer->parameters.push_back({"formant.mix", "1", {}});
        p.layer->cables.emplace_back("vcf1.cutoff", "lfo1.out@0.2");
        p.notes = "[layer]\nnot a section in the notes\n";
        const auto text = lmw::patchfile::write(p);
        CHECK(text.find("\n[layer]\nname = Choir (aah) # 2\n") != std::string::npos &&
              text.find("\n[layer cables]\n") != std::string::npos);
        const auto back = lmw::patchfile::parse(text);
        CHECK(back && back->layer && back->layer->name == "Choir (aah) # 2");
        CHECK(back && back->layer && back->layer->parameters.size() == 2 &&
              back->layer->parameters[0].id == "vco1.wave" && back->layer->parameters[0].value == "Saw" &&
              back->layer->cables.size() == 1 && back->layer->cables[0].second == "lfo1.out@0.2");
        CHECK(back && back->parameters.size() == 1 && back->notes == p.notes);  // the main sound and notes unchanged
        p.layer.reset();
        const auto none = lmw::patchfile::parse(lmw::patchfile::write(p));
        CHECK(none && !none->layer && lmw::patchfile::write(p).find("[layer]\nname") == std::string::npos);
    }
    if (failures == 0)
    {
        std::printf("T-S5.33-layer: all checks passed\n");
    }
    return failures == 0 ? 0 : 1;
}
