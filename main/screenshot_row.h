#pragma once

#include <stddef.h>
#include <stdint.h>

namespace screenshot {
constexpr size_t prefix_size = 9;

constexpr size_t row_bytes(size_t width) {
    return prefix_size + 4 * width + 1;  // Includes NUL for puts().
}

// Caller supplies row_bytes(width) bytes and a row index below 1000.
inline void format_row(char *out, unsigned y, const uint16_t *pixels, size_t width) {
    constexpr char hex[] = "0123456789ABCDEF";
    out[0] = 'S';
    out[1] = 'H';
    out[2] = 'O';
    out[3] = 'T';
    out[4] = ' ';
    out[5] = static_cast<char>('0' + y / 100);
    out[6] = static_cast<char>('0' + (y / 10) % 10);
    out[7] = static_cast<char>('0' + y % 10);
    out[8] = ' ';
    out += prefix_size;
    for (size_t x = 0; x < width; ++x) {
        const uint16_t word = pixels[x];
        *out++ = hex[word >> 12];
        *out++ = hex[(word >> 8) & 15];
        *out++ = hex[(word >> 4) & 15];
        *out++ = hex[word & 15];
    }
    *out = '\0';
}
}  // namespace screenshot
