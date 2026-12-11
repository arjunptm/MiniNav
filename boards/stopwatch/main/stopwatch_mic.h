#pragma once

#include <cstdint>

bool stopwatch_mic_prepare();
bool stopwatch_mic_enable();
void stopwatch_mic_stop();
bool stopwatch_mic_read(uint8_t *pcm);
constexpr unsigned stopwatch_mic_read_bytes = 256 * sizeof(int16_t);
