#include "../main/screenshot_row.h"

#include <array>
#include <cassert>
#include <cstdio>
#include <cstring>

int main() {
    constexpr size_t width = 320;
    constexpr unsigned height = 240;
    constexpr size_t expected_size = 1290;
    static_assert(screenshot::row_bytes(width) == expected_size, "wrong row size");
    std::array<uint16_t, width> pixels{};
    std::array<char, expected_size + 2> guarded{};
    std::array<char, expected_size> original{};
    for (unsigned y = 0; y < height; ++y) {
        for (size_t x = 0; x < width; ++x)
            pixels[x] = static_cast<uint16_t>((y * width + x) * 31337u);
        int n = std::snprintf(original.data(), original.size(), "SHOT %03d ", static_cast<int>(y));
        for (uint16_t word : pixels)
            n += std::snprintf(original.data() + n, original.size() - n, "%04X",
                               static_cast<unsigned>(word));
        assert(n == expected_size - 1);
        guarded.front() = '<';
        guarded.back() = '>';
        screenshot::format_row(guarded.data() + 1, y, pixels.data(), width);
        assert(guarded.front() == '<' && guarded.back() == '>');
        assert(std::memcmp(original.data(), guarded.data() + 1, original.size()) == 0);
        if (std::puts(guarded.data() + 1) == EOF) return 1;
    }
}
