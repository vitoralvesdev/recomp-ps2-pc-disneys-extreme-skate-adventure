// Just enough of raylib for tests/android_touch_test.cpp: scripted fingers, no drawing.
#pragma once
#include <cstdlib>
#include <cstring>
#include <vector>

struct Vector2 { float x, y; };
struct Rectangle { float x, y, width, height; };
struct Color { unsigned char r, g, b, a; };
inline const Color WHITE{255, 255, 255, 255}, BLACK{0, 0, 0, 255};

extern std::vector<Vector2> g_touches;
extern std::vector<int> g_ids;
extern double g_time;

inline int GetTouchPointCount() { return static_cast<int>(g_touches.size()); }
inline Vector2 GetTouchPosition(int i) { return g_touches[i]; }
inline int GetTouchPointId(int i) { return g_ids[i]; }
inline double GetTime() { return g_time; }
inline bool IsGamepadAvailable(int) { return false; }
inline bool IsGamepadButtonDown(int, int) { return false; }
inline float GetGamepadAxisMovement(int, int) { return 0; }
enum { GAMEPAD_AXIS_LEFT_X = 0, GAMEPAD_AXIS_LEFT_Y = 1 };
inline Color Fade(Color c, float) { return c; }
inline void DrawCircleV(Vector2, float, Color) {}
inline void DrawRing(Vector2, float, float, float, float, int, Color) {}
inline void DrawTriangle(Vector2, Vector2, Vector2, Color) {}
inline void DrawLineEx(Vector2, Vector2, float, Color) {}
inline void DrawRectangleRounded(Rectangle, float, int, Color) {}
inline void DrawText(const char*, int, int, int, Color) {}
inline int MeasureText(const char* s, int size) { return static_cast<int>(std::strlen(s)) * size / 2; }
