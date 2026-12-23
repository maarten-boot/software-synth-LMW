// SPDX-License-Identifier: AGPL-3.0-or-later
// T-S9.10-icon: the committed program icon (scripts/make-icons.sh): every PNG loads at its size and looks like the
// 1024 px PNG scaled down; lmw-synth.ico holds 16, 24, 32, 48, 64 and 256 px frames equal to those PNGs.
#include <juce_graphics/juce_graphics.h>
#include <cmath>
#include <cstdio>
#include <set>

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

static const juce::File dir{LMW_ICON_DIR};

static juce::Image loadPng(int n)
{
    return juce::ImageFileFormat::loadFrom(dir.getChildFile("lmw-synth-" + juce::String(n) + ".png"));
}

// Mean difference per channel (0 ... 255) of the colours, each weighted by alpha, plus the alpha itself.
static double meanDiff(const juce::Image& a, const juce::Image& b)
{
    double sum = 0;
    for (int y = 0; y < a.getHeight(); ++y)
    {
        for (int x = 0; x < a.getWidth(); ++x)
        {
            const auto p = a.getPixelAt(x, y), q = b.getPixelAt(x, y);
            const double pa = p.getFloatAlpha(), qa = q.getFloatAlpha();
            sum += std::abs(p.getRed() * pa - q.getRed() * qa) + std::abs(p.getGreen() * pa - q.getGreen() * qa) +
                   std::abs(p.getBlue() * pa - q.getBlue() * qa) + std::abs(p.getAlpha() - q.getAlpha());
        }
    }
    return sum / (4.0 * a.getWidth() * a.getHeight());
}

// The big image scaled down to n x n by averaging (premultiplied) every source pixel whose centre falls in the
// target pixel (JUCE's rescaled() samples, which is far off at 1024 -> 16).
static juce::Image areaDown(const juce::Image& src, int n)
{
    juce::Image out(juce::Image::ARGB, n, n, true);
    const int s = src.getWidth();
    for (int ty = 0; ty < n; ++ty)
    {
        for (int tx = 0; tx < n; ++tx)
        {
            double r = 0, g = 0, b = 0, a = 0;
            int count = 0;
            for (int y = ty * s / n; y < (ty + 1) * s / n; ++y)
            {
                for (int x = tx * s / n; x < (tx + 1) * s / n; ++x)
                {
                    const auto p = src.getPixelAt(x, y);
                    const double pa = p.getFloatAlpha();
                    r += p.getRed() * pa;
                    g += p.getGreen() * pa;
                    b += p.getBlue() * pa;
                    a += pa;
                    ++count;
                }
            }
            if (a > 0)
            {
                out.setPixelAt(tx, ty,
                               juce::Colour(juce::uint8(std::lround(r / a)), juce::uint8(std::lround(g / a)),
                                            juce::uint8(std::lround(b / a)), float(a / count)));
            }
        }
    }
    return out;
}

// One ICO frame: a PNG, or a 32-bit BMP without its file header (height doubled for the AND mask, rows bottom-up).
static juce::Image icoFrame(const juce::MemoryBlock& ico, size_t offset, size_t size)
{
    const auto* d = static_cast<const unsigned char*>(ico.getData());
    if (offset + size > ico.getSize() || size < 40)
    {
        return {};
    }
    if (d[offset] == 0x89 && d[offset + 1] == 'P')
    {
        return juce::ImageFileFormat::loadFrom(d + offset, size);
    }
    auto le32 = [&](size_t at)
    {
        return int(d[at] | d[at + 1] << 8 | d[at + 2] << 16 | uint32_t(d[at + 3]) << 24);
    };
    const int w = le32(offset + 4), h = le32(offset + 8) / 2, bpp = d[offset + 14] | d[offset + 15] << 8;
    const size_t pixels = offset + size_t(le32(offset));
    if (bpp != 32 || w <= 0 || h <= 0 || pixels + size_t(w * h * 4) > offset + size)
    {
        return {};
    }
    juce::Image img(juce::Image::ARGB, w, h, true);
    for (int y = 0; y < h; ++y)
    {
        for (int x = 0; x < w; ++x)
        {
            const auto* p = d + pixels + size_t(((h - 1 - y) * w + x) * 4);
            img.setPixelAt(x, y, juce::Colour(p[2], p[1], p[0], p[3]));
        }
    }
    return img;
}

int main()
{
    const auto big = loadPng(1024);
    CHECK(big.getWidth() == 1024 && big.getHeight() == 1024);
    for (int n : {16, 24, 32, 48, 64, 128, 256})
    {
        const auto png = loadPng(n);
        CHECK(png.getWidth() == n && png.getHeight() == n);
        if (png.getWidth() != n || big.isNull())
        {
            continue;
        }
        // Drawn by rsvg at each size: close to the big one scaled down.
        const double diff = meanDiff(png, areaDown(big, n));
        std::printf("png %4d: mean difference to the 1024 px one scaled down %.2f\n", n, diff);
        CHECK(diff < 5.0);
    }

    juce::MemoryBlock ico;
    CHECK(dir.getChildFile("lmw-synth.ico").loadFileAsData(ico));
    const auto* d = static_cast<const unsigned char*>(ico.getData());
    CHECK(ico.getSize() > 6 && d[0] == 0 && d[1] == 0 && d[2] == 1 && d[3] == 0);  // reserved 0, type 1 = icon
    const int count = ico.getSize() > 6 ? d[4] | d[5] << 8 : 0;
    CHECK(count == 6);
    std::set<int> sizes;
    for (int i = 0; i < count && size_t(6 + 16 * (i + 1)) <= ico.getSize(); ++i)
    {
        const auto* e = d + 6 + 16 * i;
        const int n = e[0] == 0 ? 256 : e[0];
        const size_t size = size_t(e[8] | e[9] << 8 | e[10] << 16 | uint32_t(e[11]) << 24);
        const size_t offset = size_t(e[12] | e[13] << 8 | e[14] << 16 | uint32_t(e[15]) << 24);
        sizes.insert(n);
        const auto frame = icoFrame(ico, offset, size);
        CHECK(frame.getWidth() == n && frame.getHeight() == n);
        if (frame.getWidth() != n)
        {
            continue;
        }
        const double diff = meanDiff(frame, loadPng(n));
        std::printf("ico %4d: mean difference to the PNG %.2f\n", n, diff);
        CHECK(diff < 1.0);
    }
    CHECK((sizes == std::set<int>{16, 24, 32, 48, 64, 256}));

    std::printf(failures == 0 ? "test_icons: all passed\n" : "test_icons: %d failure(s)\n", failures);
    return failures == 0 ? 0 : 1;
}
