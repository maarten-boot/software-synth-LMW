// SPDX-License-Identifier: AGPL-3.0-or-later
// Spec S6.32: the oscilloscope. ScopeBuffer: the audio thread pushes one sample per sample (scope.in in the newest
// note's voice) while the scope is on; the GUI copies the newest samples 30 times a second. Lock-free (one writer,
// one reader); the reader only reads samples well behind the writer (at most 2 s of a 2^19 ring), so none is torn.
// scopeTrace(): the trigger (a rising zero crossing) and the reduction to one min / max per screen column.
#pragma once
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace lmw::dsp
{

class ScopeBuffer
{
public:
    static constexpr std::size_t capacity = std::size_t{1} << 19;  // 2.7 s at 192 kHz: room for 2 x 1 s

    void push(float x) noexcept
    {
        const auto w = written.load(std::memory_order_relaxed);
        data[static_cast<std::size_t>(w) & (capacity - 1)].store(x, std::memory_order_relaxed);
        written.store(w + 1, std::memory_order_release);
    }

    std::uint64_t count() const noexcept
    {
        return written.load(std::memory_order_acquire);
    }

    // The newest `n` samples, oldest first (fewer when fewer were written).
    void copyNewest(std::vector<float>& out, std::size_t n) const
    {
        const auto w = count();
        n = std::min({n, static_cast<std::size_t>(w), capacity / 2});
        out.resize(n);
        for (std::size_t k = 0; k < n; ++k)
        {
            out[k] = data[static_cast<std::size_t>(w - n + k) & (capacity - 1)].load(std::memory_order_relaxed);
        }
    }

private:
    std::array<std::atomic<float>, capacity> data{};
    std::atomic<std::uint64_t> written{0};
};

// Spec S6.32 (choice C a, D a): what one screen shows. `s` holds the newest samples, oldest first: the window and
// before it the trigger search (scopeSearch); the screen starts at the newest rising zero crossing that still leaves
// a whole window after it, else (none in the search: slow signals) at the newest window ("free"). Per column the
// lowest, highest and last value, clamped to -1..+1; `clip` when a value of the window lies beyond.
struct ScopeTrace
{
    std::vector<float> lo, hi, last;
    bool triggered = false, clip = false;
    int start = 0;  // index in `s` of the first sample shown
};

inline ScopeTrace scopeTrace(const std::vector<float>& s, int window, int columns)
{
    ScopeTrace t;
    const int n = static_cast<int>(s.size());
    if (window < 1 || columns < 1 || n < window)
    {
        return t;
    }
    int start = n - window;
    for (int i = n - window; i >= 1; --i)
    {
        if (s[static_cast<std::size_t>(i - 1)] < 0.0f && s[static_cast<std::size_t>(i)] >= 0.0f)
        {
            start = i;
            t.triggered = true;
            break;
        }
    }
    t.start = start;
    t.lo.resize(static_cast<std::size_t>(columns));
    t.hi.resize(static_cast<std::size_t>(columns));
    t.last.resize(static_cast<std::size_t>(columns));
    for (int c = 0; c < columns; ++c)
    {
        const int a = start + static_cast<int>(static_cast<long long>(c) * window / columns);
        const int b = std::max(a + 1, start + static_cast<int>(static_cast<long long>(c + 1) * window / columns));
        float lo = 1e30f, hi = -1e30f, last = 0.0f;
        for (int i = a; i < b && i < n; ++i)
        {
            float x = s[static_cast<std::size_t>(i)];
            if (!std::isfinite(x))
            {
                x = 0.0f;
            }
            if (x > 1.0f || x < -1.0f)
            {
                t.clip = true;
            }
            x = std::clamp(x, -1.0f, 1.0f);
            lo = std::min(lo, x);
            hi = std::max(hi, x);
            last = x;
        }
        if (lo > hi)
        {
            lo = hi = last;
        }
        t.lo[static_cast<std::size_t>(c)] = lo;
        t.hi[static_cast<std::size_t>(c)] = hi;
        t.last[static_cast<std::size_t>(c)] = last;
    }
    return t;
}

// How far back the trigger looks: 50 ms (a low note's period on a short screen; on a long screen a slow signal runs
// free anyway, and copying a second screen width would double the work).
inline int scopeSearch(int /*window*/, double sampleRate) noexcept
{
    return std::max(1, static_cast<int>(0.05 * sampleRate));
}

// Spec S6.32: the Time choices (screen width), 1-2-5 steps.
inline constexpr std::array<float, 10> scopeTimes{0.001f, 0.002f, 0.005f, 0.01f, 0.02f, 0.05f, 0.1f, 0.2f, 0.5f, 1.0f};
inline constexpr int scopeTimeDefault = 4;  // 20 ms

}  // namespace lmw::dsp
