// On-screen controls. Updated and drawn by the window thread; read as pad input from any thread.
// Buttons use the PS2 pad bits (set = pressed).
#pragma once

#include <cstdint>

void disneyTouchDraw(int screenWidth, int screenHeight); // also samples the touches, once per frame
uint16_t disneyTouchHeld();
uint16_t disneyTouchPressed(); // buttons that went down since the last call
void disneyTouchStick(uint8_t& x, uint8_t& y); // changes them only while the stick is held
