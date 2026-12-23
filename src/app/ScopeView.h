// SPDX-License-Identifier: AGPL-3.0-or-later
// Spec S6.32 (Phase 56): the oscilloscope's screen in the SCOPE panel. While on and showing, a 30 Hz timer copies the
// newest samples from the processor's ScopeBuffer (written by the audio thread, lock-free), finds the trigger and
// repaints only this box; off (or hidden) it neither reads nor repaints. Page colour, a quiet 0 line, the trace in
// the text colour; "clip" when the signal goes beyond -1..+1.
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "app/ThemeInk.h"
#include "dsp/Scope.h"
#include <functional>
#include <vector>

class ScopeView final : public juce::Component, private juce::Timer
{
public:
    // buffer: the processor's; sampleRate, seconds (the Time choice), patched (scope.in has a cable), on: asked each
    // frame.
    ScopeView(const lmw::dsp::ScopeBuffer& b, std::function<double()> sr, std::function<float()> time,
              std::function<bool()> isPatched, std::function<bool()> isOn)
        : buffer(b), sampleRate(std::move(sr)), seconds(std::move(time)), patched(std::move(isPatched)),
          on(std::move(isOn))
    {
        setInterceptsMouseClicks(false, false);
        setOpaque(true);
    }

    ~ScopeView() override
    {
        stopTimer();
    }

    // Called when the setting or visibility changes (and by the editor's timer, for a window shown again): the timer
    // runs only while on and showing; repaints only when that changes.
    void update()
    {
        const bool run = on() && isShowing();
        if (run == isTimerRunning() && run == wasOn)
        {
            return;
        }
        wasOn = run;
        if (run)
        {
            startTimerHz(30);  // Spec S6.32 choice F a
        }
        else
        {
            stopTimer();
            trace = {};
        }
        repaint();
    }

    void visibilityChanged() override
    {
        update();
    }

    void parentHierarchyChanged() override
    {
        update();
    }

    bool running() const noexcept
    {
        return isTimerRunning();
    }

    void paint(juce::Graphics& g) override
    {
        using lmw::app::kFg;
        using lmw::app::kBg;
        using lmw::app::kQuiet;
        const auto r = getLocalBounds().toFloat();
        g.fillAll(kBg);
        g.setColour(kFg);
        g.drawRect(r, 1.0f);
        const auto inner = r.reduced(3.0f);
        const float mid = inner.getCentreY(), half = inner.getHeight() * 0.5f;
        const auto message = [&](const juce::String& text)
        {
            g.setColour(kFg);
            g.setFont(juce::Font(lmw::app::smallFont(12.0f)));
            g.drawFittedText(text, inner.reduced(4.0f).toNearestInt(), juce::Justification::centred, 4);
        };
        if (!on())
        {
            message(juce::String::fromUTF8("off \xe2\x80\x94 for learning; switch off while playing"));
            return;
        }
        if (!patched())
        {
            message("patch a cable to In");
            return;
        }
        g.setColour(kQuiet);  // the 0 line, under the trace
        g.drawHorizontalLine(static_cast<int>(mid), inner.getX(), inner.getRight());
        const auto columns = trace.lo.size();
        if (columns == 0)
        {
            return;
        }
        g.setColour(kFg);
        const float dx = inner.getWidth() / static_cast<float>(columns);
        const auto y = [&](float v)
        {
            return mid - v * half;
        };
        // Per column its range, joined to the column before (so flat parts show too), as one filled bar: cheap to
        // draw even when every column holds a full swing (a tone on a long Time).
        juce::RectangleList<float> bars;
        float prev = trace.last[0];
        for (std::size_t c = 0; c < columns; ++c)
        {
            const float x = inner.getX() + static_cast<float>(c) * dx;
            const float top = y(std::max(trace.hi[c], prev)), bottom = y(std::min(trace.lo[c], prev));
            bars.addWithoutMerging({x, top - 0.75f, std::max(dx, 1.5f), bottom - top + 1.5f});
            prev = trace.last[c];
        }
        g.fillRectList(bars);
        if (trace.clip)
        {  // choice D a: beyond -1..+1
            g.setFont(juce::Font(lmw::app::smallFont(11.0f)));
            g.drawText("clip", inner.reduced(2.0f).toNearestInt(), juce::Justification::topRight, false);
        }
    }

private:
    void timerCallback() override
    {
        if (!on() || !isShowing())
        {
            update();
            return;
        }
        if (!patched())
        {
            if (!trace.lo.empty())
            {
                trace = {};
            }
            repaint();
            return;
        }
        const int window = std::max(1, static_cast<int>(seconds() * sampleRate() + 0.5));
        buffer.copyNewest(samples, static_cast<std::size_t>(window + lmw::dsp::scopeSearch(window, sampleRate())));
        trace = lmw::dsp::scopeTrace(samples, std::min(window, static_cast<int>(samples.size())),
                                     std::max(1, getWidth() - 6));
        repaint();
    }

    const lmw::dsp::ScopeBuffer& buffer;
    std::function<double()> sampleRate;
    std::function<float()> seconds;
    std::function<bool()> patched, on;
    std::vector<float> samples;
    lmw::dsp::ScopeTrace trace;
    bool wasOn = false;
};
