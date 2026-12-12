#include "../main/banner_coverage.h"

#include <algorithm>
#include <array>
#include <cassert>
#include <cstdio>
#include <vector>

namespace {
constexpr int canvas = 320;
constexpr int rows = 240;
constexpr int width = 200;
constexpr int height = 36;
constexpr int top = 12;
constexpr int left = 60;

uint8_t original_coverage(int x, int y) {
    const float rad = height / 2.0f;
    const float px = x + 0.5f, py = y + 0.5f;
    const float qx = px < rad ? rad - px : px > width - rad ? px - (width - rad) : 0;
    const float qy = py - rad;
    const float d = sqrtf(qx * qx + qy * qy) - rad;
    return static_cast<uint8_t>(std::clamp(0.5f - d, 0.0f, 1.0f) * 235);
}

uint16_t blend(uint16_t dst, uint16_t src, int a) {
    dst = static_cast<uint16_t>((dst >> 8) | (dst << 8));
    src = static_cast<uint16_t>((src >> 8) | (src << 8));
    int r = ((dst >> 11) * (255 - a) + (src >> 11) * a) / 255;
    int g = (((dst >> 5) & 63) * (255 - a) + ((src >> 5) & 63) * a) / 255;
    int b = ((dst & 31) * (255 - a) + (src & 31) * a) / 255;
    uint16_t value = static_cast<uint16_t>((r << 11) | (g << 5) | b);
    return static_cast<uint16_t>((value >> 8) | (value << 8));
}

using Frame = std::vector<uint16_t>;
using Sprite = std::array<uint16_t, width * height>;

Frame reference(Frame frame, const Sprite &sprite) {
    for (int y = 0; y < height; ++y)
        for (int x = 0; x < width; ++x) {
            auto &pixel = frame[(top + y) * canvas + left + x];
            pixel = blend(pixel, sprite[y * width + x], original_coverage(x, y));
        }
    return frame;
}

// Model display_task's redraw contract. The saved frame is recopied before
// each overlay, including replacement and expiry. RTOS scheduling is separate.
Frame redraw(const Frame &base, const Sprite *sprite, const banner::Coverage &coverage,
             int strip_rows) {
    Frame out(base.size());
    for (int y = 0; y < rows; y += strip_rows) {
        int lines = std::min(strip_rows, rows - y);
        auto dst = out.data() + y * canvas;
        std::copy_n(base.data() + y * canvas, lines * canvas, dst);
        banner::overlay<canvas>(dst, y, lines, sprite ? sprite->data() : nullptr, coverage, blend);
    }
    return out;
}
}  // namespace

int main() {
    banner::Coverage coverage{};
    coverage.generate();
    std::array<uint16_t, width * height> observed{};
    Sprite solid{};
    banner::overlay<width>(observed.data(), top, height, solid.data(), coverage,
                           [](uint16_t, uint16_t, int a) { return static_cast<uint16_t>(a); });
    for (int y = 0; y < height; ++y)
        for (int x = 0; x < width; ++x)
            assert(observed[y * width + x] == original_coverage(x, y));

    Frame base(canvas * rows);
    for (int i = 0; i < canvas * rows; ++i)
        base[i] = static_cast<uint16_t>(i * 31337u);
    const Frame saved = base;
    Sprite first{}, replacement{};
    for (size_t i = 0; i < first.size(); ++i) {
        first[i] = static_cast<uint16_t>(i * 653u);
        replacement[i] = static_cast<uint16_t>(~first[i]);
    }
    const auto first_expected = reference(base, first);
    const auto next_expected = reference(base, replacement);
    assert(first_expected != saved && next_expected != first_expected);
    for (int step = 1; step <= rows; ++step) {
        assert(redraw(base, nullptr, coverage, step) == saved);
        assert(redraw(base, &first, coverage, step) == first_expected);
        assert(redraw(base, &first, coverage, step) == first_expected);
        assert(redraw(base, &replacement, coverage, step) == next_expected);
        assert(redraw(base, nullptr, coverage, step) == saved);
        assert(base == saved);
    }
    std::puts("7,200 exact coverage samples and 240 strip layouts passed");
}
