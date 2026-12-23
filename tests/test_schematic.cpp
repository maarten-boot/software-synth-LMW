// SPDX-License-Identifier: AGPL-3.0-or-later
// T-S6.7-schematic: schematic geometry and connections (Spec S6.7, Phase 12a).
// T-S6.31-fxschematic: the synth and effects pages (Spec S6.31, Phase 54).
// T-S6.35-popup (unit): the panel each block opens (Spec S6.35, Phase 59).
#include "ui/Schematic.h"
#include "ui/CableEdit.h"
#include <cstdio>
#include <set>

namespace sc = lmw::ui::schematic;
using lmw::dsp::In;
using lmw::dsp::Out;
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
    const auto& blocks = sc::blocks();
    sc::Layout fxLayout;  // S6.31: the effects page's default view
    fxLayout.setShown(sc::Page::Effects);
    const auto layoutOf = [&](const sc::Block& b) -> const sc::Layout&
    {
        return b.page == sc::Page::Effects ? fxLayout : sc::defaultLayout();
    };
    {  // Every port belongs to exactly one block (out.out: OUT on the synth page and SYNTH on the effects page,
        // S6.31); every block lies inside its page's canvas; blocks of a page do not overlap.
        std::multiset<int> ins, outs;
        for (const auto& b : blocks)
        {
            for (auto i : b.inputs)
            {
                ins.insert(static_cast<int>(i));
            }
            for (auto o : b.outputs)
            {
                outs.insert(static_cast<int>(o));
            }
            const auto c = sc::canvasSize(b.page);
            CHECK(b.box.x >= 0 && b.box.right() <= c.x);
            CHECK(b.box.y >= 0 && b.box.bottom() <= c.y - 4);  // legend below
        }
        for (int i = 0; i < lmw::dsp::numInputs; ++i)
        {
            CHECK(ins.count(i) == 1);
        }
        for (int o = 0; o < lmw::dsp::numOutputs; ++o)
        {
            CHECK(outs.count(o) == (o == static_cast<int>(Out::OutOut) ? 2u : 1u));
        }
        for (std::size_t a = 0; a < blocks.size(); ++a)
        {
            for (std::size_t b = a + 1; b < blocks.size(); ++b)
            {
                if (blocks[a].page != blocks[b].page)
                {
                    continue;
                }
                auto ra = blocks[a].box, rb = blocks[b].box;
                if (ra.intersects(rb))
                {
                    std::printf("overlap: %s / %s\n", blocks[a].name.data(), blocks[b].name.data());
                }
                CHECK(!ra.intersects(rb));
            }
        }
        CHECK(blocks.size() ==
              36);  // + VCA 2 (S5.54), ENV 3, ENV 4 since S5.53; + FM 6 since S5.50; STEPS one block since
                    // Phase 108 (four since S5.49); + ADDITIVE since S5.44; + RESONATOR since S5.38; + SEQ
                    // 2 since S5.36; + SEQ since S5.35; + SCOPE since S6.32; + MVCA 1-3 since S5.32; 21 +
                    // EFFECTS and SYNTH since S6.31; 20 since S7.11 (ENSEMBLE), 19 with S7.8, 18 with S7.6
    }
    {  // Ports: inputs on the left edge, outputs on the right edge (a triangle's output at its tip); distinct.
        for (const auto& b : blocks)
        {
            for (auto i : b.inputs)
            {
                const auto p = sc::inputPoint(i, layoutOf(b));
                CHECK(p.x == b.box.x && p.y > b.box.y && p.y < b.box.bottom());
            }
            for (auto o : b.outputs)
            {
                const auto p = sc::outputPoint(o, layoutOf(b));
                if (b.shape == sc::Shape::Steps)
                {  // S5.49 (108): on the right edge of its track's box
                    const auto t = sc::stepsTrackBox(b.box, lmw::dsp::stepsOutIndex(o) / 4);
                    CHECK(p.x == t.right() && p.y > t.y && p.y < t.bottom() && t.right() < b.box.right() &&
                          t.bottom() < b.box.bottom());
                    CHECK(sc::stepsTrackAt({t.x + 1, t.y + 1}, b.box) == lmw::dsp::stepsOutIndex(o) / 4 &&
                          sc::stepsTrackAt({t.right() - 1, t.bottom() - 1}, b.box) == lmw::dsp::stepsOutIndex(o) / 4);
                    continue;
                }
                CHECK(p.x == b.box.right() && p.y > b.box.y && p.y < b.box.bottom());
                if (b.shape == sc::Shape::Triangle)
                {
                    CHECK(p.y == b.box.y + b.box.h / 2);
                }
            }
        }
        // Shapes as agreed: triangles for VCO/VCF/VCA/LFO/MIX, ADSR for ENV, keyboard, noise, out circle.
        for (const auto& b : blocks)
        {
            const std::string_view n = b.name;
            const auto want = n.starts_with("ENV")                           ? sc::Shape::Adsr
                              : n == "KEYS"                                  ? sc::Shape::Keys
                              : n == "NOISE"                                 ? sc::Shape::Noise
                              : n == "MAIN"                                  ? sc::Shape::Out
                              : n == "EFFECTS"                               ? sc::Shape::Effects
                              : (n == "SCOPE" || n == "SEQ" || n == "SEQ 2") ? sc::Shape::Box
                              : n == "STEPS"                                 ? sc::Shape::Steps
                                             : sc::Shape::Triangle;  // S7.6: MAIN line-out; S6.31; S6.32: SCOPE a box
            CHECK(b.shape == want);
        }
        // Hit test finds each port at its own place, on its page (S6.31).
        for (const auto& b : blocks)
        {
            const auto& l = layoutOf(b);
            for (auto i : b.inputs)
            {
                const auto h = sc::portAt(sc::inputPoint(i, l), 0.5f, std::nullopt, l);
                CHECK(h && h->input && h->index == static_cast<int>(i));
            }
            for (auto o : b.outputs)
            {
                const auto h = sc::portAt(sc::outputPoint(o, l), 0.5f, std::nullopt, l);
                CHECK(h && !h->input && h->index == static_cast<int>(o));
            }
        }
        CHECK(!sc::portAt({1, 60}, 0.5f));
    }
    {  // Default patch: the 21 normalled connections (24 inputs; vcf1.res, vcf2.res and formant.vowel have none).
        lmw::dsp::Patch p;
        const auto c = sc::connections(p);
        CHECK(c.size() == 40);  // + keys.pitch -> fm6.pitch, keys.gate -> fm6.gate, fm6.out -> mix2.in4 (S5.50); +
                                // keys.pitch -> additive.pitch, keys.gate -> additive.gate, additive.out -> mix2.in3
                                // (S5.44); + res.out -> mix2.in2 (S5.38); + mix2.in1 (S5.26)
        // (was 27)   // + comb.in, delay.in, reverb.in, main.in (S7.6, S7.8), vca.vel (S5.22), ensemble.in (S7.11)
        for (const auto& x : c)
        {
            CHECK(x.normalled && x.level == 1.0f);
        }
        CHECK(sc::describeInput(p, In::Vcf1Cutoff) == "env2.out → vcf1.cutoff (normalled)");
        CHECK(sc::describeInput(p, In::Vcf1Res) == "vcf1.res: not connected");
        CHECK(
            sc::describeOutput(p, Out::KeysPitch) ==
            "keys.pitch → vco1.pitch (normalled), vco2.pitch (normalled), vco3.pitch (normalled), additive.pitch (normalled), fm6.pitch (normalled)");
        CHECK(sc::describeOutput(p, Out::Rand) == "noise.rand → nothing");
    }
    {  // S5.17: parallel VCFs: vcf2.in from mix.out, formant.in from both VCFs at 50 % (22 normalled lines).
        lmw::dsp::Patch p;
        p.setRouting(lmw::dsp::VcfRouting::Parallel);
        const auto c = sc::connections(p);
        CHECK(c.size() == 41);  // 33 before S5.50, 30 before S5.44
        int toFormant = 0;
        for (const auto& x : c)
        {
            if (x.to == In::FormantIn)
            {
                ++toFormant;
                CHECK(x.level == 0.5f && x.normalled);
            }
            if (x.to == In::Vcf2In)
            {
                CHECK(x.from == Out::Mix);
            }
        }
        CHECK(toFormant == 2);
        CHECK(sc::describeInput(p, In::FormantIn) ==
              "vcf1.out (50 %) + vcf2.out (50 %) → formant.in (normalled, summed)");
        CHECK(sc::describeInput(p, In::Vcf2In) == "mix.out → vcf2.in (normalled)");
    }
    {  // Cables replace the normalled line of their input; several pins each give a line with their level.
        lmw::dsp::Patch p;
        CHECK(p.connect(In::Vcf1Cutoff, Out::Lfo2, 0.5f));
        CHECK(p.connect(In::Vcf1Cutoff, Out::Env2));
        CHECK(p.connect(In::Vcf1Res, Out::KeysVel));
        const auto c = sc::connections(p);
        CHECK(c.size() == 42);  // + env3.out, lfo2.out, keys.vel -> vca2.* (S5.54); + env3.gate, env4.gate (S5.53); 34
                                // before S5.50; 31 normalled + 3 cables (28 before S5.44)
        int cables = 0;
        for (const auto& x : c)
        {
            if (!x.normalled)
            {
                ++cables;
                CHECK(x.to == In::Vcf1Cutoff || x.to == In::Vcf1Res);
                if (x.from == Out::Lfo2)
                {
                    CHECK(x.level == 0.5f);
                }
            }
            else
            {
                CHECK(x.to != In::Vcf1Cutoff);
            }
        }
        CHECK(cables == 3);
        CHECK(sc::describeInput(p, In::Vcf1Cutoff) == "lfo2.out (50 %) + env2.out → vcf1.cutoff (cables, summed)");
        CHECK(sc::describeInput(p, In::Vcf1Res) == "keys.vel → vcf1.res (cable)");
        CHECK(sc::describeOutput(p, Out::Lfo2) ==
              "lfo2.out → vcf1.cutoff (50 %), vca.mod (normalled), vca2.mod (normalled)");
    }
    {  // Curves leave to the right and enter from the left, also for feedback (vcf2.out -> vcf1.in).
        const auto cv = sc::curve(sc::outputPoint(Out::Vcf2), sc::inputPoint(In::Vcf1In));
        CHECK(cv[1].x > cv[0].x && cv[2].x < cv[3].x);
        const auto mid = sc::curveAt(cv, 0.5f);
        CHECK(std::isfinite(mid.x) && std::isfinite(mid.y));
        CHECK(sc::curveAt(cv, 0).x == cv[0].x && sc::curveAt(cv, 1).y == cv[3].y);
        // A long same-height cable runs straight along its row again (no sag since 2026-11-29, user), forward and back.
        const auto longRow = sc::curve({14, 9}, {76, 9});
        CHECK(sc::curveAt(longRow, 0.5f).y == 9 && sc::curveAt(sc::curve({112, 9}, {28, 9}), 0.5f).y == 9);
        CHECK(sc::curve({14, 9}, {76, 20})[1].y == 9 && sc::curve({14, 9}, {76, 20})[2].y == 20);
    }
    {  // Internal links: key tracking only while Key > 0 (velocity -> VCA is the normalled input vca.vel since
        // S5.22); targets on the block's lower edge.
        auto l = sc::internalLinks(0.0f, 0.0f);
        CHECK(l.empty());
        l = sc::internalLinks(0.5f, 0.0f);
        CHECK(l.size() == 1 && l[0].from == Out::KeysPitch && l[0].block == "VCF 1" && l[0].label == "key 50 %");
        l = sc::internalLinks(0.25f, 1.0f);
        CHECK(l.size() == 2 && l[1].block == "VCF 2" && l[1].label == "key 100 %");
        for (const auto& x : l)
        {
            const auto bi = sc::findBlock(x.block);
            CHECK(bi.has_value());
            if (!bi)
            {
                continue;
            }
            const auto box = sc::defaultLayout().box(*bi);
            const auto t = sc::internalTarget(*bi);
            CHECK(t.x > box.x && t.x < box.right() && t.y > box.y + box.h / 2 && t.y <= box.bottom());
            CHECK(!sc::portAt(t, 1.0f));  // not on a socket
            const auto cv = sc::internalCurve(sc::outputPoint(x.from), t);
            CHECK(cv[2].y > t.y);  // enters from below
        }
        CHECK(!sc::findBlock("nothing"));
        CHECK(sc::blockNote("VCF 1", 0.5f, 0.0f) == "keys.pitch \xe2\x86\x92 cutoff (internal: Key 50 %)");
        CHECK(sc::blockNote("VCF 2", 0.5f, 0.0f) == "key tracking off (Key 0 %)");
        CHECK(sc::blockNote("VCA", 0, 0).find("velocity") == std::string::npos);  // S5.22: a normal connection now
        CHECK(sc::blockNote("VCO 2", 0, 0).find("mod wheel") != std::string::npos);
        CHECK(sc::blockNote("MIX", 0, 0).empty());
    }
    {  // T-S6.36-seqlinks: the sequencers' notes as internal links while they play.
        CHECK(sc::internalLinks(0, 0, {}).empty());       // stopped: none
        auto l = sc::internalLinks(0, 0, {1, 0, false});  // SEQ, Target Main
        CHECK(l.size() == 1 && l[0].from == Out::SeqPitch && l[0].block == "KEYS" && l[0].label == "notes");
        l = sc::internalLinks(0, 0, {2, 0, false});  // Target Layer: a stub, no block
        CHECK(l.size() == 1 && l[0].block.empty() && l[0].label == sc::kLayerStub);
        l = sc::internalLinks(0, 0, {3, 3, false});  // Both, SEQ 2 On
        CHECK(l.size() == 4 && l[2].from == Out::Seq2Pitch && l[2].block == "KEYS" && l[3].block.empty());
        l = sc::internalLinks(0, 0, {1, 0, true});  // chained: SEQ 2 -> SEQ
        CHECK(l.size() == 2 && l[1].from == Out::Seq2Pitch && l[1].block == "SEQ" && l[1].label == "chain");
        const auto keys = sc::findBlock("KEYS");
        CHECK(keys.has_value());
        if (keys)
        {
            const auto t = sc::internalTarget(*keys);
            CHECK(!sc::portAt(t, 1.0f));
            CHECK(sc::internalCurve(sc::outputPoint(Out::SeqPitch), t)[2].y > t.y);  // enters KEYS from below
        }
        {  // chain: SEQ 2 lies above SEQ, so the link enters SEQ from the top
            const auto seq = *sc::findBlock("SEQ");
            const auto a = sc::outputPoint(Out::Seq2Pitch);
            CHECK(sc::fromAbove(a, seq) && !sc::fromAbove(sc::outputPoint(Out::KeysPitch), *sc::findBlock("VCF 1")));
            const auto t = sc::internalTarget(seq, sc::defaultLayout(), true);
            CHECK(t.y == sc::defaultLayout().box(seq).y && sc::internalCurve(a, t, true)[2].y < t.y);
        }
        const auto seqBox = sc::defaultLayout().box(*sc::findBlock("SEQ"));
        const auto st = sc::stubPoint(Out::SeqPitch);
        CHECK(st.x > seqBox.x && st.x < seqBox.right() && st.y > seqBox.y + seqBox.h / 2 && st.y < seqBox.bottom());
        CHECK(sc::blockNote("SEQ", 0, 0).find("KEYS") != std::string::npos);
        CHECK(sc::blockNote("SEQ 2", 0, 0).find("Chain") != std::string::npos);
    }
    {  // T-S5.24-lfodelay: the LFO Delay notes (label under the LFO, hover lines; OUT and the rate inputs not delayed).
        const sc::LfoDelays none{0.0f, 0.0f}, d{0.4f, 1.5f};
        CHECK(sc::lfoDelayLabel(0.4f) == "delay 400 ms" && sc::lfoDelayLabel(1.5f) == "delay 1.50 s");
        lmw::dsp::Patch p;
        CHECK(sc::lfoDelayNote(p, In::Vco1Fm, none).empty());  // Delay 0: nothing
        CHECK(sc::lfoDelayNote(p, In::Vco1Fm, d) ==
              "lfo1.out delayed 400 ms per note (fades in after each note starts)");
        CHECK(sc::lfoDelayNote(p, In::VcaMod, d).find("lfo2.out delayed 1.50 s") == 0);  // normalled tremolo
        CHECK(sc::lfoDelayNote(p, In::Vcf1Cutoff, d).empty());                           // not fed by an LFO
        CHECK(p.connect(In::Vcf1Cutoff, Out::Lfo1, 0.3f));
        CHECK(sc::lfoDelayNote(p, In::Vcf1Cutoff, d).find("lfo1.out delayed") == 0);
        CHECK(p.connect(In::OutIn, Out::Lfo1));
        CHECK(sc::lfoDelayNote(p, In::OutIn, d) ==
              "lfo1.out is not delayed here: the LFO Delay works per note, inside the voices");
        CHECK(sc::lfoDelayNote(p, In::OutIn, none).empty());
        CHECK(p.connect(In::Lfo1Rate, Out::Lfo2));
        CHECK(sc::lfoDelayNote(p, In::Lfo1Rate, d).find("lfo2.out is not delayed here") == 0);
        CHECK(sc::lfoDelayOutputNote(Out::Lfo1, d).find("Delay 400 ms: fades in per note") == 0);
        CHECK(sc::lfoDelayOutputNote(Out::Lfo1, none).empty() && sc::lfoDelayOutputNote(Out::Env1, d).empty());
        CHECK(sc::blockNote("LFO 2", 0, 0, d).find("Delay 1.50 s") == 0 && sc::blockNote("LFO 1", 0, 0).empty());
    }
    {  // Phase 12b: drag rules shared with the Synth tab (CableEdit.h).
        namespace ce = lmw::ui::cables;
        using V = std::vector<ce::Op>;
        const int lfo2 = static_cast<int>(Out::Lfo2), env2 = static_cast<int>(Out::Env2),
                  vel = static_cast<int>(Out::KeysVel);
        const int cut = static_cast<int>(In::Vcf1Cutoff), res = static_cast<int>(In::Vcf1Res),
                  mod = static_cast<int>(In::VcaMod);
        lmw::dsp::Patch p;
        // From an output: a new cable to the input it is dropped on; nothing when dropped elsewhere or on an output.
        auto g = ce::grab(p, {true, lfo2});
        CHECK(!g.moving() && g.fixed == (ce::PortRef{true, lfo2}));
        CHECK(ce::drop(g, ce::PortRef{false, cut}) == (V{{cut, lfo2, 1.0f}}));
        CHECK(ce::drop(g, std::nullopt).empty());
        CHECK(ce::drop(g, ce::PortRef{true, env2}).empty());
        // From an empty input: a new cable from the output it is dropped on.
        g = ce::grab(p, {false, res});
        CHECK(!g.moving() && g.fixed == (ce::PortRef{false, res}));
        CHECK(ce::drop(g, ce::PortRef{true, vel}) == (V{{res, vel, 1.0f}}));
        CHECK(ce::drop(g, ce::PortRef{false, cut}).empty());
        // From a plugged input: picks up the newest cable; moved with its level, or removed, or put back.
        CHECK(p.connect(In::Vcf1Cutoff, Out::Env2));
        CHECK(p.connect(In::Vcf1Cutoff, Out::Lfo2, 0.5f));
        g = ce::grab(p, {false, cut});
        CHECK(g.moving() && g.detachedInput == cut && g.detachedSource == lfo2 && g.detachedLevel == 0.5f);
        CHECK(g.fixed == (ce::PortRef{true, lfo2}));
        CHECK(ce::drop(g, ce::PortRef{false, mod}) == (V{{mod, lfo2, 0.5f}, {cut, lfo2, lmw::dsp::removePin}}));
        CHECK(ce::drop(g, std::nullopt) == (V{{cut, lfo2, lmw::dsp::removePin}}));
        CHECK(ce::drop(g, ce::PortRef{false, cut}).empty());
        CHECK(ce::drop(g, ce::PortRef{true, env2}) ==
              (V{{cut, lfo2, lmw::dsp::removePin}}));  // an output is no target: removed
        // Port order for the keyboard: every port once, block by block, inputs before outputs.
        const auto order = sc::portOrder();
        CHECK(static_cast<int>(order.size() + sc::portOrder(sc::Page::Effects).size()) ==
              lmw::dsp::numInputs + lmw::dsp::numOutputs + 1);  // out.out twice
        CHECK(order.front().input &&
              order.front().index == static_cast<int>(In::Lfo1Rate));  // LFO 1 first: its rate input (S5.19)
        CHECK(order[1].input && order[1].index == static_cast<int>(In::Lfo1Shape));  // S5.28
        CHECK(!order[2].input && order[2].index == static_cast<int>(Out::Lfo1));
        std::set<std::pair<bool, int>> seen;
        for (const auto& h : order)
        {
            seen.insert({h.input, h.index});
        }
        CHECK(seen.size() == order.size());
        // Filtered hit test: only the wanted kind.
        CHECK(!sc::portAt(sc::inputPoint(In::Vcf1In), 0.5f, false));
        CHECK(sc::portAt(sc::inputPoint(In::Vcf1In), 0.5f, true).has_value());
        CHECK(!sc::portAt(sc::outputPoint(Out::Vca), 0.5f, true));
    }
    {  // Phase 12c: movable blocks.
        sc::Layout l;
        CHECK(l.isDefault());
        for (std::size_t i = 0; i < sc::blocks().size(); ++i)
        {
            CHECK(l.fits(i, l.position(i)));  // default is valid
        }
        const auto vcf2 = *sc::findBlock("VCF 2"), lfo2 = *sc::findBlock("LFO 2"), vcf1 = *sc::findBlock("VCF 1");
        // A free spot: moves (snapped to the grid); ports and internal targets follow.
        CHECK(l.move(lfo2, {124.4f, 37.6f}) /* under MIX 2: FM 6 is at 86, 52 since S5.50 */);
        CHECK(l.position(lfo2).x == 124 && l.position(lfo2).y == 38 && !l.isDefault());
        CHECK(sc::outputPoint(Out::Lfo2, l).x == 134 && sc::outputPoint(Out::Lfo2, l).y == 38 + 6.0f);
        CHECK(sc::outputPoint(Out::Lfo2).x == 120);  // default unchanged
        CHECK(sc::portAt(sc::outputPoint(Out::Lfo2, l), 0.5f, false, l).has_value());
        CHECK(!sc::portAt(sc::outputPoint(Out::Lfo2), 0.5f, false, l));
        CHECK(sc::blockAt({126, 44}, l) == lfo2 && !sc::blockAt({126, 44}));
        const auto t0 = sc::internalTarget(vcf2), t1 = (l.move(vcf2, {86, 21}), sc::internalTarget(vcf2, l));
        CHECK(t1.y == t0.y + 1 && t1.x == t0.x);
        // Refused: on another block, off the canvas, into the legend; nothing changes.
        const auto before = l.serialize();
        CHECK(!l.move(vcf2, sc::defaultLayout().position(vcf1)));
        CHECK(!l.move(vcf2, {79, 20}));  // overlaps VCF 1 (ends at 80)
        CHECK(l.fits(vcf2, {80, 20}));   // touching is allowed
        CHECK(!l.move(vcf2, {130, 20}) && !l.move(vcf2, {88, -1}) && !l.move(vcf2, {88, 60}));
        CHECK(l.serialize() == before);
        // Text form: every block; round trip; partial text keeps the others at their default place.
        CHECK(sc::Layout().serialize().starts_with("lfo1:2,5;keys:2,23;vco1:26,1;"));  // VCO 1 at y 2 since S5.20
        const auto back = sc::Layout::parse(before);
        CHECK(back && *back == l);
        const auto partial = sc::Layout::parse(" lfo2 : 110 , 56 ");
        CHECK(partial && partial->position(lfo2).x == 110 && partial->position(vcf1).x == 68);
        CHECK(sc::Layout::parse("") && sc::Layout::parse("")->isDefault());
        CHECK(!sc::Layout::parse("xyz:1,2"));     // unknown block
        CHECK(!sc::Layout::parse("lfo2:110"));    // malformed
        CHECK(!sc::Layout::parse("lfo2:-5,3"));   // negative
        CHECK(!sc::Layout::parse("vcf2:68,20"));  // on top of VCF 1
        {  // S5.50: a layout from before FM 6 with LFO 2 on its place: LFO 2 stays there, FM 6 finds a free one
            const auto fm6 = *sc::findBlock("FM 6");
            const auto old = sc::Layout::parse("lfo2:88,52");
            CHECK(old && old->position(lfo2).x == 88 && old->position(lfo2).y == 52 &&
                  old->fits(fm6, old->position(fm6)));
        }
        {  // S6.22 (39b): the page — at least the canvas; beyond it only on a larger page; stored layouts may use a
           // large page
            sc::Layout big;
            const auto vco1 = *sc::findBlock("VCO 1");
            CHECK(!big.fits(vco1, {200, 30}));  // the canvas page: no room at x 200
            big.setPage(300, 150);
            CHECK(big.fits(vco1, {200, 30}) && big.move(vco1, {200, 30}) && big.extent().x >= 212);
            CHECK(!big.fits(vco1, {290, 30}));  // beyond the page
            const auto far = sc::Layout::parse("vco1:400,200");
            CHECK(far && far->position(vco1).x == 400);
            CHECK(!sc::Layout::parse("vco1:2000,10"));  // beyond the largest page
            big.setPage(10, 10);
            CHECK(big.pageWidth() == sc::canvasWidth &&
                  big.pageHeight() == sc::canvasHeight);  // never below the canvas
        }
        {  // T-S6.23-group: a group keeps its blocks' places to each other; refused on overlap or off the page.
            sc::Layout l;
            l.setPage(300, 150);
            const auto vco1 = *sc::findBlock("VCO 1"), vco2 = *sc::findBlock("VCO 2"), lfo1 = *sc::findBlock("LFO 1");
            const auto a1 = l.position(vco1), a2 = l.position(vco2);
            CHECK(l.moveGroup({vco1, vco2}, {180, 20}));
            CHECK(l.position(vco1).x == a1.x + 180 && l.position(vco2).y == a2.y + 20 &&
                  l.position(vco2).x - l.position(vco1).x == a2.x - a1.x);
            CHECK(!l.fitsGroup({vco1, vco2}, {200, 0}));  // off the page
            const auto before = l.position(lfo1);
            CHECK(!l.moveGroup({lfo1}, {l.position(vco1).x - before.x, l.position(vco1).y - before.y}));  // onto VCO 1
            CHECK(l.position(lfo1).x == before.x);                                                        // unchanged
            const auto picked = sc::Layout{}.blocksIn({0, 0}, {40, 12});  // the top-left corner: LFO 1, VCO 1
            CHECK(std::find(picked.begin(), picked.end(), lfo1) != picked.end() &&
                  std::find(picked.begin(), picked.end(), vco1) != picked.end() &&
                  std::find(picked.begin(), picked.end(), *sc::findBlock("MAIN")) == picked.end());
            CHECK(sc::Layout{}.blocksIn({40, 12}, {0, 0}) == picked);  // any corner order
        }
        // S5.16: a layout saved before FORMANT existed (the old places of VCF 2, VCA, OUT, LFO 2): the
        // named blocks stay where they were; FORMANT, whose default place is taken by the VCA, gets a free one.
        {
            const auto old = sc::Layout::parse("vcf2:88,20;vca:108,20;out:126,22;lfo2:96,50");
            const auto formant = *sc::findBlock("FORMANT"), vca = *sc::findBlock("VCA");
            CHECK(old && old->position(vca).x == 108 && old->position(vcf2).x == 88);
            if (old)
            {
                for (std::size_t i = 0; i < sc::blocks().size(); ++i)
                {
                    CHECK(old->fits(i, old->position(i)));
                }
                CHECK(old->position(formant).x != 104 || old->position(formant).y != 20);
            }
            CHECK(!sc::Layout::parse("vcf2:88,20;vca:108,20;formant:104,20"));  // named blocks may not overlap
        }
        {  // S5.49 (Phase 108): a layout saved with STEPS 1-4 loads: their places dropped, the others kept; STEPS at
           // its
            // default, or at a free place when a block is there; on a full canvas below the blocks.
            const auto st = *sc::findBlock("STEPS"), scope = *sc::findBlock("SCOPE");
            const auto ok = sc::Layout::parse("scope:136,56;steps1:150,38;steps2:172,38;steps3:156,52;steps4:172,52");
            CHECK(ok && ok->position(scope).y == 56 && ok->position(st).x == 155 && ok->position(st).y == 36);
            const auto taken =
                sc::Layout::parse("scope:168,49;steps1:156,38;steps2:172,38;steps3:156,52;steps4:140,52");
            CHECK(taken && taken->position(scope).x == 168 && taken->fits(st, taken->position(st)));
            CHECK(!sc::Layout::parse("steps5:1,1"));
        }
        CHECK(sc::blockId("ENV 2") == "env2");
        // Keyboard: the block that holds a port.
        CHECK(sc::blockOf({true, static_cast<int>(In::Vcf2Cutoff)}) == vcf2);
        CHECK(sc::blockOf({false, static_cast<int>(Out::Lfo2)}) == lfo2);
    }
    CHECK(sc::portLabel("vcf1.cutoff") == "cutoff" && sc::portLabel("keys.gate") == "gate");
    CHECK(sc::blocks()[0].unit() == lmw::ui::theme::Unit::Lfo);

    {  // Up/Down jump between symbols (user 2026-11-16): the first port of the next / previous block, wrapping.
        // S6.31: the synth page's blocks with ports (EFFECTS has none).
        const auto order = sc::portOrder();
        std::vector<std::size_t> withPorts;
        for (std::size_t i = 0; i < sc::blocks().size(); ++i)
        {
            if (sc::blocks()[i].page == sc::Page::Synth &&
                !(sc::blocks()[i].inputs.empty() && sc::blocks()[i].outputs.empty()))
            {
                withPorts.push_back(i);
            }
        }
        const auto nb = withPorts.size();
        const auto rank = [&](std::size_t b)
        {
            return static_cast<std::size_t>(std::find(withPorts.begin(), withPorts.end(), b) - withPorts.begin());
        };
        std::size_t k = 0, visited = 0;
        do
        {
            const auto next = sc::blockJump(k, 1);
            CHECK(rank(sc::blockOf(order[next])) == (rank(sc::blockOf(order[k])) + 1) % nb);
            CHECK(next == 0 || sc::blockOf(order[next - 1]) != sc::blockOf(order[next]));  // first port of its block
            CHECK(sc::blockOf(order[sc::blockJump(next, -1)]) == sc::blockOf(order[k]));   // back again
            k = next;
            ++visited;
        } while (k != 0 && visited <= nb);
        CHECK(visited == nb);  // every symbol once, then back to the first
        // From the middle of a block (MIX in 3) Down goes to VCF 1 in, Up to the first port of NOISE.
        std::size_t mix3 = 0;
        for (std::size_t j = 0; j < order.size(); ++j)
        {
            if (order[j].input && order[j].index == static_cast<int>(lmw::dsp::In::MixIn3))
            {
                mix3 = j;
            }
        }
        CHECK(order[sc::blockJump(mix3, 1)].input &&
              order[sc::blockJump(mix3, 1)].index == static_cast<int>(lmw::dsp::In::Vcf1In));
        CHECK(sc::blocks()[sc::blockOf(order[sc::blockJump(mix3, -1)])].name == std::string("NOISE"));
        CHECK(sc::blocks()[sc::blockOf(order[sc::blockJump(0, -1)])].name ==
              std::string("FM 6"));  // LFO 1 up: FM 6 (the last; S5.50; ADDITIVE before; RESONATOR before)
        CHECK(order.size() - sc::blockJump(0, -1) == 5);  // its 4 ins and out
    }
    {  // T-S6.31-fxschematic: the two pages.
        using sc::Page;
        auto names = [&](Page pg)
        {
            std::string s;
            for (const auto& b : sc::blocks())
            {
                if (b.page == pg)
                {
                    s += std::string(b.name) + " ";
                }
            }
            return s;
        };
        std::printf("synth page: %s\neffects page: %s\n", names(Page::Synth).c_str(), names(Page::Effects).c_str());
        CHECK(names(Page::Effects) == "SYNTH COMB ENSEMBLE DELAY REVERB MAIN ");
        CHECK(names(Page::Synth).find("COMB") == std::string::npos &&
              names(Page::Synth).find("MAIN") == std::string::npos &&
              names(Page::Synth).find("EFFECTS") != std::string::npos);
        // Ports by page: comb.in only on the effects page; out.out on both (OUT, SYNTH), at different places.
        CHECK(sc::onPage(In::CombIn, Page::Effects) && !sc::onPage(In::CombIn, Page::Synth));
        CHECK(sc::onPage(Out::OutOut, Page::Effects) && sc::onPage(Out::OutOut, Page::Synth));
        CHECK(!sc::portAt(sc::inputPoint(In::CombIn, fxLayout), 0.5f));  // not on the synth page
        CHECK(sc::outputPoint(Out::OutOut).x == 164 && sc::outputPoint(Out::OutOut, fxLayout).x == 14);
        CHECK(sc::blockAt({90, 8}, fxLayout) == sc::findBlock("DELAY") ||
              sc::blockAt({80, 8}, fxLayout) == sc::findBlock("DELAY"));
        CHECK(!sc::blockAt({80, 8}));  // the synth page has none there
        // The synth page's line into EFFECTS: out.out feeds the effects (normalled chain) in the default patch.
        lmw::dsp::Patch p;
        CHECK(sc::feedsEffects(p));
        // Overlap is per page: an effect may sit where a synth block is.
        sc::Layout l;
        const auto comb = *sc::findBlock("COMB"), vco1 = *sc::findBlock("VCO 1"), ens = *sc::findBlock("ENSEMBLE");
        l.setShown(Page::Effects);
        l.setPage(200, 60);
        CHECK(l.fits(comb, l.position(vco1)));
        CHECK(!l.fits(comb, l.position(ens)));  // onto ENSEMBLE: refused
        CHECK(l.move(comb, {28, 20}) && !l.isDefault(Page::Effects) && l.isDefault(Page::Synth));
        CHECK(l.blocksIn({0, 0}, {50, 60}) ==
              (std::vector<std::size_t>{*sc::findBlock("SYNTH"), comb}));  // this page's only
        CHECK(l.extent().x == 132);                                        // MAIN's right edge
        // Reset per page: the synth places stay.
        sc::Layout both = l;
        both.setShown(Page::Synth);
        CHECK(both.move(vco1, {26, 0}));
        both.resetPage(Page::Effects);
        CHECK(both.isDefault(Page::Effects) && !both.isDefault(Page::Synth) && both.position(vco1).y == 0);
        // Merge (the editor): the effects page from one layout, the synth page from another.
        sc::Layout merged = both;
        merged.takePage(l, Page::Effects);
        CHECK(merged.position(comb).y == 20 && merged.position(vco1).y == 0);
        const auto text = merged.serialize();
        CHECK(text.find("effects:168,20") != std::string::npos && text.find("synth:4,4") != std::string::npos);
        const auto back = sc::Layout::parse(text);
        CHECK(back && *back == merged);
        // A layout saved before Phase 54 (no EFFECTS block; the effects row at the bottom of the synth page): the
        // synth places are kept, the effects go to their defaults on the effects page.
        const auto old =
            sc::Layout::parse("vco1:26,0;comb:88,70;ensemble:104,70;delay:120,70;reverb:136,70;main:152,71");
        CHECK(old && old->position(vco1).y == 0 && old->isDefault(Page::Effects));
        // Its effects order kept: arrange still swaps the effect places on the effects page.
        sc::Layout ord;
        ord.arrange({*sc::findBlock("REVERB"), comb, ens, *sc::findBlock("DELAY")});
        CHECK(ord.position(*sc::findBlock("REVERB")).x == 28 && ord.position(comb).x == 52);
        // Keyboard order on the effects page: SYNTH's out first, MAIN's in last.
        const auto fo = sc::portOrder(Page::Effects);
        CHECK(fo.size() == 10 && !fo.front().input && fo.front().index == static_cast<int>(Out::OutOut) &&
              fo.back().input && fo.back().index == static_cast<int>(In::MainIn));
        CHECK(sc::blocks()[sc::blockOf(fo[sc::blockJump(0, 1, Page::Effects)], Page::Effects)].name ==
              std::string("COMB"));
        CHECK(sc::blockOf(fo.front(), Page::Effects) == *sc::findBlock("SYNTH"));
        CHECK(sc::blockOf({false, static_cast<int>(Out::OutOut)}) == *sc::findBlock("OUT"));
    }
    {  // T-S6.35-popup: the Synth tab panel each block opens; none for EFFECTS and the effects page.
        int withPanel = 0;
        for (const auto& b : blocks)
        {
            const auto p = sc::panelOfBlock(b.name);
            // S5.49: STEPS opens the Steps tab, no pop-up
            if (b.page == sc::Page::Effects || b.name == "EFFECTS" || std::string_view(b.name).starts_with("STEPS"))
            {
                CHECK(p.empty());
            }
            else
            {
                CHECK(!p.empty());
                ++withPanel;
            }
        }
        CHECK(withPanel == 28);  // + FM 6 (S5.50); + ADDITIVE (S5.44)                            // the 21 Synth tab
                                 // panels with a block (SEQ since S5.35)
        CHECK(sc::panelOfBlock("MIX") == "MIXER" && sc::panelOfBlock("VCF 1") == "VCF 1" &&
              sc::panelOfBlock("SCOPE") == "SCOPE");
        CHECK(sc::panelOfBlock("ENV 1") == "ENV 1 \xe2\x86\x92 VCA" &&
              sc::panelOfBlock("ENV 2") == "ENV 2 \xe2\x86\x92 VCF");
        CHECK(sc::panelOfBlock("COMB").empty() && sc::panelOfBlock("nope").empty());
    }
    std::printf(failures == 0 ? "test_schematic: all passed\n" : "test_schematic: %d failure(s)\n", failures);
    return failures == 0 ? 0 : 1;
}
