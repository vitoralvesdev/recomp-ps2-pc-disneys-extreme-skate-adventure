// On-screen controls. Touches are handled and drawn by the window thread; the pad state is read from any thread.
// Buttons use the PS2 pad bits (set = pressed).
#pragma once

#include <cstdint>
#include <string>
#include <vector>

void disneyTouchSample(int screenWidth, int screenHeight); // turns the current touches into pad input
void disneyTouchDraw(int screenWidth, int screenHeight);   // samples too, once per frame, then draws
void disneyTouchSetMenu(bool open); // the game has a menu on screen: swipe and tap instead of the stick
// Margins to keep clear (camera cutout, round corners), as fractions of the screen, and the largest control
// unit as a fraction of its height.
void disneyTouchSetSafeArea(float left, float top, float right, float bottom, float maxUnit);
struct TouchBounds { uint16_t bit; float x, y, width, height; }; // bit 0: the resting stick
std::vector<TouchBounds> disneyTouchBounds(int screenWidth, int screenHeight);
uint16_t disneyTouchHeld();
uint16_t disneyTouchPressed(); // buttons that went down since the last call
void disneyTouchStick(uint8_t& x, uint8_t& y); // changes them only while the stick is held

// touch_events.cpp (device only)
void disneyTouchHookInput();
void disneyTouchVibrate();
uint16_t disneyGamepadTriggers();
std::string disneyGamepadName();
