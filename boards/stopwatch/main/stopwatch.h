#pragma once
#include <stdint.h>

void stopwatch_init(int max_transfer);
void stopwatch_push(int y, int lines, const uint16_t *pixels);
bool stopwatch_poll_battery();
void stopwatch_draw_battery();
void stopwatch_poll_buttons();
void stopwatch_poll_touch(void (*status_tap)(int, int));
