// SPDX-License-Identifier: AGPL-3.0-or-later
// T-S5.52-route (unit): FM 6's algorithm Custom — each of the 32 wired as Custom sounds bit-identical; a modulator that
// is heard too; nothing at Out = silence; an operator heard only through the feedback; peak and aliases of random
// wirings; the names and the text of a wiring, connecting and removing; the drawing of any wiring.
#include "dsp/Fm6.h"
#include "ui/Fm6Drawing.h"
#include <cmath>
#include <complex>
#include <cstdio>
#include <numbers>
#include <random>
#include <set>
#include <string>
#include <vector>

using namespace lmw::dsp;
namespace ui = lmw::ui::fm6;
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
constexpr double sr = 48000.0, c4 = 261.6255653005986;

static std::vector<float> play(const Fm6Params& p, int n, double semis = 0.0, float vel = 1.0f, float index = 0.0f)
{
    Fm6Voice v;
    v.prepare(sr);
    v.set(p);
    v.noteOn(vel);
    std::vector<float> x(static_cast<std::size_t>(n));
    for (int i = 0; i < n; ++i)
    {
        if (i == n * 3 / 4)
        {
            v.noteOff();
        }
        x[static_cast<std::size_t>(i)] = v.next(p, semis, index);
    }
    return x;
}

static double amplitude(const std::vector<float>& x, double hz)
{
    double re = 0, im = 0, w = 0;
    const std::size_t len = x.size() * 3 / 4;
    for (std::size_t i = 0; i < len; ++i)
    {
        const double at = static_cast<double>(i);
        const double h = 0.5 - 0.5 * std::cos(2 * std::numbers::pi * at / static_cast<double>(len - 1));
        const double a = 2 * std::numbers::pi * hz * at / sr;
        re += static_cast<double>(x[i]) * h * std::cos(a);
        im += static_cast<double>(x[i]) * h * std::sin(a);
        w += h;
    }
    return 2 * std::sqrt(re * re + im * im) / w;
}

static float peak(const std::vector<float>& x)
{
    float m = 0;
    for (const float v : x)
    {
        m = std::max(m, std::isfinite(v) ? std::fabs(v) : 1e9f);
    }
    return m;
}

// All levels `level`, instant envelopes that hold.
static Fm6Params wired(const std::string& route, float level = 1.0f)
{
    Fm6Params p;
    p.on = true;
    p.algorithm = fm6Custom;
    const auto plan = ui::parseRoute(route);
    CHECK(plan.has_value());
    p.custom = plan.value_or(Fm6Plan{});
    for (auto& o : p.op)
    {
        o.level = level;
        o.attack = o.decay = o.release = 0.0f;
    }
    return p;
}

// The strongest partial against the strongest line between the multiples of f (as in test_fm6.cpp), in dB.
static double aliasDb(const std::vector<float>& x, double f)
{
    constexpr std::size_t n = 16384;
    std::vector<std::complex<double>> a(n);
    for (std::size_t i = 0, j = 0; i < n; ++i)
    {
        const double t = 2 * std::numbers::pi * static_cast<double>(i) / static_cast<double>(n);
        a[j] = static_cast<double>(x[4800 + i]) *
               (0.35875 - 0.48829 * std::cos(t) + 0.14128 * std::cos(2 * t) - 0.01168 * std::cos(3 * t));
        std::size_t bit = n >> 1;
        for (; (j & bit) != 0; bit >>= 1)
        {
            j ^= bit;
        }
        j ^= bit;
    }
    for (std::size_t len = 2; len <= n; len <<= 1)
    {
        const auto w = std::polar(1.0, -2 * std::numbers::pi / static_cast<double>(len));
        for (std::size_t i = 0; i < n; i += len)
        {
            std::complex<double> c = 1.0;
            for (std::size_t k = 0; k < len / 2; ++k, c *= w)
            {
                const auto u = a[i + k], v = a[i + k + len / 2] * c;
                a[i + k] = u + v;
                a[i + k + len / 2] = u - v;
            }
        }
    }
    double tone = 0.0, alias = 0.0;
    for (std::size_t k = 8; k < n / 2; ++k)
    {
        const double hz = static_cast<double>(k) * sr / static_cast<double>(n);
        double& to = std::fabs(hz - f * std::round(hz / f)) < 15.0 ? tone : alias;
        to = std::max(to, std::abs(a[k]));
    }
    return 20.0 * std::log10(tone / std::max(alias, 1e-12));
}

int main()
{
    std::mt19937 random(113);
    const auto anyPlan = [&random]
    {
        std::array<int, fm6Ops> r{};
        for (int k = 0; k < fm6Ops; ++k)
        {
            r[static_cast<std::size_t>(k)] = static_cast<int>(random() % static_cast<unsigned>(fm6Routes(k)));
        }
        return fm6CustomPlan(r, static_cast<int>(random() % 7), 1 + static_cast<int>(random() % 6));
    };

    // Each of the 32 as Custom: the same plan, the same samples (uneven levels, ratios, envelopes, velocity, CV).
    for (int a = 0; a < fm6Algorithms; ++a)
    {
        Fm6Params p;
        p.on = true;
        p.algorithm = a;
        p.feedback = 0.4f;
        for (std::size_t k = 0; k < p.op.size(); ++k)
        {
            const auto n = static_cast<float>(k);
            p.op[k] = {.ratio = 1.0f + n,
                       .fine = 0.01f * n,
                       .level = 0.3f + 0.1f * n,
                       .decay = 0.1f + 0.05f * n,
                       .sustain = 0.5f,
                       .velocity = 0.1f * n,
                       .keyScale = -0.1f * n};
        }
        auto q = p;
        const auto& plan = fm6PlanOf(a);
        std::array<int, fm6Ops> route{};
        for (int k = 0; k < fm6Ops; ++k)
        {
            route[static_cast<std::size_t>(k)] = fm6Route(plan, k);
        }
        q.custom = fm6CustomPlan(route, plan.fbFrom, plan.fbTo);
        q.algorithm = fm6Custom;
        CHECK(q.custom == plan && fm6Reaching(plan) == 0x3F);
        for (const double semis : {-12.0, 0.0, 31.0})
        {
            const auto x = play(p, 9600, semis, 0.7f, 0.3f);
            CHECK(peak(x) > 0.01f && x == play(q, 9600, semis, 0.7f, 0.3f));
        }
    }

    // A modulator heard too: its own sine beside the bent carrier; at fm6.index -1 both plain, its volume unchanged.
    {
        auto both = wired("2>1 2>out 1>out", 0.2f);
        both.op[1].ratio = 5.0f;
        auto alone = wired("2>1 1>out", 0.2f);
        alone.op[1].ratio = 5.0f;
        const auto x = play(both, 48000), y = play(alone, 48000);
        std::printf("heard modulator: 5th partial %.4f (not heard %.4f), 6th %.4f (%.4f)\n", amplitude(x, 5 * c4),
                    amplitude(y, 5 * c4), amplitude(x, 6 * c4), amplitude(y, 6 * c4));
        CHECK(std::fabs(amplitude(x, 5 * c4) - amplitude(y, 5 * c4)) > 0.15 &&
              std::fabs(amplitude(x, 6 * c4) - amplitude(y, 6 * c4)) < 1e-3 && amplitude(y, 6 * c4) > 0.05);
        const auto z = play(both, 48000, 0.0, 1.0f, -1.0f);
        CHECK(std::fabs(amplitude(z, 5 * c4) - 0.2) < 1e-3 && std::fabs(amplitude(z, c4) - 0.2) < 1e-3 &&
              amplitude(z, 6 * c4) < 1e-4);
    }

    // Nothing at Out: exact silence. Not reaching Out: as if its level were 0.
    {
        for (const char* route : {"none", "6>5 5>4 4>3 fb 6>6"})
        {
            CHECK(peak(play(wired(route), 4800)) == 0.0f && fm6Reaching(wired(route).custom) == 0u);
        }
        const auto p = wired("1>out 6>5 4>3 2>1");
        CHECK(fm6Reaching(p.custom) == 0b000011u);
        auto q = p;
        for (const std::size_t k : {2u, 3u, 4u, 5u})
        {
            q.op[k].level = 0.0f;
        }
        CHECK(play(p, 4800) == play(q, 4800));
    }

    // Heard only through the feedback: 2 bends 1, and 1 is the feedback of 3, the only one at Out.
    {
        auto p = wired("2>1 3>out fb 1>3");
        CHECK(fm6Reaching(p.custom) == 0b000111u);
        p.op[0].ratio = 2.0f;
        const auto plain = play(wired("3>out"), 24000);
        CHECK(play(p, 24000) == plain);  // Feedback at 0 %
        p.feedback = 0.5f;
        const auto x = play(p, 24000);
        CHECK(x != plain && peak(x) <= 1.0001f && amplitude(x, 3 * c4) > 0.01);
        auto dry = p;
        dry.op[1].level = 0.0f;
        CHECK(play(dry, 24000) != x);  // operator 2 counts
    }

    // Random wirings: finite and at most 1, all levels and the feedback at 100 %; no aliases above -60 dB on C7.
    {
        float top = 0.0f;
        for (int i = 0; i < 1500; ++i)
        {
            auto p = wired("none");
            p.custom = anyPlan();
            p.feedback = 1.0f;
            top = std::max(top, peak(play(p, 1600, static_cast<double>(random() % 61) - 24.0)));
        }
        double worst = 1e9;
        std::string which;
        for (int i = 0; i < 250; ++i)
        {
            auto p = wired("none");
            p.custom = anyPlan();
            if (p.custom.heard == 0)
            {
                continue;
            }
            for (int k = 0; k < fm6Ops; ++k)
            {
                p.op[static_cast<std::size_t>(k)].ratio = static_cast<float>(1 + random() % 3);
            }
            const auto x = play(p, (4800 + 16384) * 4 / 3 + 1, 36.0);
            if (const double db = aliasDb(x, c4 * 8.0); db < worst)
            {
                worst = db;
                which = ui::routeText(p.custom);
            }
        }
        std::printf("random wirings: peak %.5f; aliases on C7 %.1f dB below (%s)\n", static_cast<double>(top), worst,
                    which.c_str());
        CHECK(top <= 1.0001f && top > 0.5f && worst >= 60.0);
    }

    // Names and text.
    {
        CHECK(ui::routeName(0) == "none" && ui::routeName(1) == "Out" && ui::routeName(2) == "to 1" &&
              ui::routeName(0b101001) == "to 3 5 Out");
        std::set<std::string> names;
        for (int r = 0; r < fm6Routes(5); ++r)
        {
            CHECK(names.insert(ui::routeName(r)).second);
        }
        CHECK(ui::routeText(fm6PlanOf(3)) == "6>5 5>4 4>out 3>2 2>1 1>out fb 4>6");
        CHECK(ui::routeText(fm6CustomPlan({}, 0, 1)) == "none" && ui::parseRoute("none") == fm6CustomPlan({}, 0, 1));
        CHECK(ui::parseRoute(" 3>OUT  5>3 FB 5>5 ") == fm6CustomPlan({0, 0, 1, 0, 8, 0}, 5, 5));
        for (const char* bad : {"", "3", "3>5", "3>3", "7>1", "0>out", "out>3", "fb", "fb 6>5", "fb 6>out", "3>", ">3",
                                "3>out x", "fb 1>1 fb 2>2", "33>1"})
        {
            CHECK(!ui::parseRoute(bad).has_value());
        }
        CHECK(ui::role(fm6CustomPlan({1, 3, 0, 0, 0, 16}, 4, 6), 1) == "heard, modulates 1" &&
              ui::role(fm6CustomPlan({1, 3, 0, 0, 0, 16}, 4, 6), 2) == "not connected" &&
              ui::role(fm6CustomPlan({1, 3, 0, 0, 0, 16}, 4, 6), 5) == "modulates 4 (not heard), feedback from 4" &&
              ui::role(fm6CustomPlan({0, 0, 1, 0, 0, 0}, 1, 3), 0) == "feedback only");
    }

    // Connecting and removing; the text and the drawing of any wiring.
    for (int i = 0; i < 20000; ++i)
    {
        const auto p = anyPlan();
        CHECK(ui::parseRoute(ui::routeText(p)) == p);
        const int from = static_cast<int>(random() % 6), to = static_cast<int>(random() % 7) - 1;
        const auto on = ui::connected(p, from, to), off = ui::removed(on, from, to);
        CHECK(ui::isConnected(on, from, to) && !ui::isConnected(off, from, to) &&
              ui::isConnected(p, from, to) == (on == p));
        CHECK(to >= from || ui::isConnected(p, from, to) || off == p);
        const auto d = ui::draw(p);
        bool good = d.rows <= 6 && d.columns <= 6.01f;
        for (std::size_t a = 0; a < d.place.size(); ++a)
        {
            good = good && d.place[a].column >= 0.49f && d.place[a].column <= d.columns - 0.49f;
            for (std::size_t b = 0; b < d.place.size(); ++b)
            {
                good = good && (((p.feeds[a] >> b) & 1u) == 0 || d.place[a].row > d.place[b].row);
                good = good && (a == b || d.place[a].row != d.place[b].row ||
                                std::fabs(d.place[a].column - d.place[b].column) > 0.98f);
            }
        }
        if (!good)
        {
            std::printf("drawing of %s: %d rows, %.2f columns\n", ui::routeText(p).c_str(), d.rows,
                        static_cast<double>(d.columns));
            CHECK(good);
            break;
        }
    }

    std::printf(failures ? "%d FAILED\n" : "T-S5.52-route: all passed\n", failures);
    return failures ? 1 : 0;
}
