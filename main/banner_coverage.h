#pragma once

#include <stdint.h>
#include <math.h>

namespace banner {
constexpr int width = 200;
constexpr int height = 36;
constexpr int top = 12;
constexpr int radius = height / 2;
constexpr uint8_t interior = 235;

struct Coverage {
    uint8_t quadrant[radius][radius];

    void generate() {
        for (int y = 0; y < radius; ++y) {
            for (int x = 0; x < radius; ++x) {
                const float qx = radius - (x + 0.5f);
                const float qy = (y + 0.5f) - radius;
                const float d = sqrtf(qx * qx + qy * qy) - radius;
                const float alpha = 0.5f - d;
                quadrant[y][x] = static_cast<uint8_t>(
                    (alpha < 0 ? 0 : alpha > 1 ? 1 : alpha) * interior);
            }
        }
    }

    const uint8_t *edge(int y) const {
        return quadrant[y < radius ? y : height - 1 - y];
    }
};
static_assert(sizeof(Coverage) == 324, "unexpected coverage storage");

template<int CanvasWidth, typename Blend>
void overlay(uint16_t *strip, int y0, int lines, const uint16_t *sprite,
             const Coverage &coverage, Blend blend) {
    static_assert(CanvasWidth >= width, "banner exceeds canvas");
    if (!sprite) return;
    for (int l = 0; l < lines; ++l) {
        const int y = y0 + l - top;
        if (y < 0 || y >= height) continue;
        const uint16_t *src = sprite + y * width;
        uint16_t *dst = strip + l * CanvasWidth + (CanvasWidth - width) / 2;
        const uint8_t *edge = coverage.edge(y);
        for (int x = 0; x < radius; ++x) {
            const int mirror = width - 1 - x;
            if (edge[x]) {
                dst[x] = blend(dst[x], src[x], edge[x]);
                dst[mirror] = blend(dst[mirror], src[mirror], edge[x]);
            }
        }
        for (int x = radius; x < width - radius; ++x)
            dst[x] = blend(dst[x], src[x], interior);
    }
}
}  // namespace banner
