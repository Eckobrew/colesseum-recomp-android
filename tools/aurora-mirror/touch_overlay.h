#pragma once
#include "pad_input.h"
void touch_overlay_init(int mode, float opacity);
void touch_overlay_draw(bool paused);
PadInput touch_overlay_read();
int touch_overlay_mode();
float touch_overlay_opacity();
void touch_overlay_configure(int mode, float opacity);
