// Build with assertions enabled. This tests synchronous ownership, not a real ISR.
#ifdef NDEBUG
#error These tests require assertions
#endif
#include "../boards/stopwatch/main/strip_transfer.h"
#include <algorithm>
#include <cassert>
#include <cstdio>
#include <vector>

static void completion() {
    using c152::Result;
    for (bool stale : {false, true})
        for (bool accepted : {false, true})
            for (int timing : {0, 1, 2}) { // absent, during submission, during wait
                int submits = 0, waits = 0;
                bool token = stale;
                const auto result = c152::transfer(
                    [&] { return token; },
                    [&] { ++submits; token = accepted && timing == 1; return accepted; },
                    [&] { ++waits; return token || timing == 2; });
                assert(submits == !stale);
                assert(waits == (!stale && accepted));
                assert(result == (stale ? Result::stale : !accepted ? Result::rejected :
                                  timing ? Result::complete : Result::timeout));
            }
}

template<unsigned N, int Width = 320, int Rows = 16>
static void render(int height, bool banner) {
    using Image = std::vector<uint16_t>;
    Image source(Width * height), expected, received;
    for (unsigned i = 0; i < source.size(); ++i)
        source[i] = static_cast<uint16_t>(i * 31 + i / Width);
    const Image original = source;
    expected = original;
    // Independent reference and synthetic overlay crossing strip boundaries.
    if (banner)
        for (int y = 12; y < std::min(height, 48); ++y)
            expected[y * Width + 3] ^= 0xffff;
    Image storage[N];
    uint16_t *strips[N];
    for (unsigned i = 0; i < N; ++i) {
        storage[i].assign(Width * Rows + 2, 0xabcd);
        strips[i] = storage[i].data() + 1;
    }
    unsigned calls = 0;
    bool busy = false;
    c152::frame<Width, Rows>(source.data(), height, strips,
        [&](uint16_t *pixels, int y, int lines) {
            assert(!busy && pixels == strips[calls % N]);
            assert(lines == std::min(Rows, height - y));
            if (banner)
                for (int i = 0; i < lines; ++i)
                    if (y+i >= 12 && y+i < 48) pixels[i * Width + 3] ^= 0xffff;
        },
        [&](int y, int lines, const uint16_t *pixels) {
            assert(y * Width == static_cast<int>(received.size()));
            const auto result = c152::transfer(
                [&] { return busy; },
                [&] { busy = true; return true; },
                [&] {
                    received.insert(received.end(), pixels, pixels + Width * lines);
                    busy = false;
                    return true;
                });
            assert(result == c152::Result::complete);
            ++calls;
        });
    assert(!busy && calls == static_cast<unsigned>((height + Rows - 1) / Rows));
    assert(received == expected && source == original);
    for (const auto &buffer : storage)
        assert(buffer.front() == 0xabcd && buffer.back() == 0xabcd);
}

int main() {
    completion();
    for (int h : {1, 15, 16, 17, 239, 240, 241})
        for (bool banner : {false, true}) {
            render<1>(h, banner);
            render<2>(h, banner);
        }
    render<1, 466, 10>(466, false); // clear geometry
    render<1, 56, 12>(12, false);   // tile geometry
    puts("PASS: 12 completion combinations and 30 synthetic frames");
}
