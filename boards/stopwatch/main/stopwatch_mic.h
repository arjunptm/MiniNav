#pragma once

#include <cstdint>

bool stopwatch_mic_prepare_rx();
bool stopwatch_mic_prepare_codec();
bool stopwatch_mic_enable();
bool stopwatch_mic_stop();
bool stopwatch_mic_read(uint8_t *pcm);
constexpr unsigned stopwatch_mic_read_bytes = 256 * sizeof(int16_t);
