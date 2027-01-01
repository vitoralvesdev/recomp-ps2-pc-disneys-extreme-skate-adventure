// Host test of the on-screen controls: raylib is replaced by a scripted set of fingers.
//   c++ -std=c++20 -I tests/android_touch -I src/platform/android tests/android_touch_test.cpp src/platform/android/touch_pad.cpp
#include "touch_pad.h"

#include <raylib.h>

#include <cassert>
#include <cstdio>
#include <vector>

std::vector<Vector2> g_touches;
std::vector<int> g_ids;
double g_time = 0;
int g_vibrations = 0;
void disneyTouchVibrate() { ++g_vibrations; }

namespace {
constexpr int W = 2400, H = 1080;

std::vector<uint16_t> g_log; // the presses, as the game's input polling would latch them

uint16_t frame()
{
    g_time += 1.0 / 60;
    disneyTouchDraw(W, H);
    if (const uint16_t bits = disneyTouchPressed()) g_log.push_back(bits);
    return disneyTouchHeld();
}
void touch(float x, float y, int id = 1) { g_touches = {{x, y}}; g_ids = {id}; }
void lift() { g_touches.clear(); g_ids.clear(); }

// The presses (not the frames held) seen since the last call, once the queue empties.
std::vector<uint16_t> drain()
{
    for (int i = 0; i < 200; ++i) frame();
    std::vector<uint16_t> presses;
    presses.swap(g_log);
    return presses;
}
void check(bool ok, const char* what)
{
    std::printf("%s %s\n", ok ? "PASS" : "FAIL", what);
    if (!ok) std::exit(1);
}
} // namespace

int main()
{
    // The title and menus: this is the state before the game first reads the pad.
    touch(W - 0.30f * H, 0.86f * H);
    check(frame() == 0x4000 && g_vibrations == 1, "cross button, with a tick");
    lift();
    check(frame() == 0, "release");
    g_log.clear();

    // A press and release between two frames is still latched (the device handles each event).
    touch(W - 0.30f * H, 0.86f * H);
    disneyTouchSample(W, H);
    lift();
    disneyTouchSample(W, H);
    check(disneyTouchPressed() == 0x4000, "tap shorter than a frame");

    // Dragging left across the middle walks right, once per step.
    touch(1400, 500);
    frame();
    for (float x = 1400; x >= 960; x -= 20) { touch(x, 505); frame(); }
    lift();
    const auto right = drain();
    check(right.size() == 3 && right[0] == 0x0020 && right[2] == 0x0020, "menu drag left: three rights, no confirm");

    // Dragging up walks down, also from the corner where the stick appears while skating.
    touch(450, 800);
    frame();
    for (float y = 800; y >= 640; y -= 20) { touch(450, y); frame(); }
    lift();
    const auto down = drain();
    check(down.size() == 1 && down[0] == 0x0040, "menu drag up: one down");

    touch(1200, 500);
    frame();
    frame();
    lift();
    const auto tap = drain();
    check(tap.size() == 1 && tap[0] == 0x4000, "menu tap: cross");

    disneyTouchSetMenu(false);
    touch(1200, 500);
    frame();
    lift();
    check(drain().empty(), "tap while skating does nothing");

    // The stick is centred where the thumb lands and moves the analog axes.
    touch(450, 700);
    check(frame() == 0, "stick rest");
    touch(900, 700);
    check(frame() == 0x0020, "stick right");
    uint8_t x = 128, y = 128;
    disneyTouchStick(x, y);
    check(x == 255 && y == 128, "analog right");
    // The centre followed the thumb, so a short way back already turns left.
    touch(900 - 2 * 0.13f * H, 700);
    check(frame() == 0x0080, "stick turns back at once");
    g_log.clear();
    lift();
    check(drain().empty(), "lifting the stick confirms nothing");
    return 0;
}
