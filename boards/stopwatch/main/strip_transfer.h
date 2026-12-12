#pragma once
#include <stdint.h>
#include <string.h>

namespace c152 {
// One owner and one final color callback. Preserve a token arriving during submit.
enum class Result { complete, stale, rejected, timeout };
template<class Pending, class Submit, class Wait>
Result transfer(Pending pending, Submit submit, Wait wait) {
    if (pending()) return Result::stale;
    if (!submit()) return Result::rejected;
    return wait() ? Result::complete : Result::timeout;
}

// push must complete synchronously or terminate before source reuse.
template<int Width, int Rows, unsigned Count, class Overlay, class Push>
void frame(const uint16_t *source, int height, uint16_t *(&strips)[Count],
           Overlay overlay, Push push) {
    static_assert(Count == 1 || Count == 2);
    static_assert(Rows > 0 && Width > 0);
    unsigned index = 0;
    for (int y = 0; y < height; y += Rows) {
        const int lines = height - y < Rows ? height - y : Rows;
        auto *pixels = strips[index];
        memcpy(pixels, source + y * Width, lines * Width * sizeof(uint16_t));
        overlay(pixels, y, lines);
        push(y, lines, pixels);
        index = (index + 1) % Count;
    }
}
} // namespace c152
