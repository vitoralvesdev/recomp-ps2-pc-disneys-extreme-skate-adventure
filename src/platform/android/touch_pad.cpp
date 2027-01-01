#include "touch_pad.h"

#include <raylib.h>

#include <algorithm>
#include <atomic>
#include <cmath>

namespace {

constexpr uint16_t kSelect = 0x0001, kStart = 0x0008, kUp = 0x0010, kRight = 0x0020, kDown = 0x0040,
                   kLeft = 0x0080, kL2 = 0x0100, kR2 = 0x0200, kL1 = 0x0400, kR1 = 0x0800, kTriangle = 0x1000,
                   kCircle = 0x2000, kCross = 0x4000, kSquare = 0x8000;

std::atomic<uint16_t> g_held{0}, g_pressed{0};
std::atomic<uint16_t> g_stick{0x8080}; // x in the low byte
std::atomic<bool> g_stickHeld{false};

// x and y: fraction of the width from the left (negative: from the right) and of the height; r: of the height.
struct Button { uint16_t bit; float x, y, r; const char* label; };
constexpr Button kButtons[] = {
    {kCross, -0.11f, 0.86f, 0.085f, "X"},    {kCircle, -0.045f, 0.72f, 0.085f, "O"},
    {kSquare, -0.175f, 0.72f, 0.085f, "[]"}, {kTriangle, -0.11f, 0.58f, 0.085f, "/\\"},
    {kL1, 0.07f, 0.24f, 0.07f, "L1"},        {kL2, 0.07f, 0.08f, 0.065f, "L2"},
    {kR1, -0.07f, 0.24f, 0.07f, "R1"},       {kR2, -0.07f, 0.08f, 0.065f, "R2"},
    {kSelect, 0.42f, 0.07f, 0.05f, "SEL"},   {kStart, 0.58f, 0.07f, 0.05f, "START"},
};

} // namespace

void disneyTouchDraw(int screenWidth, int screenHeight)
{
    // A connected gamepad hides the controls until the screen is touched again.
    static bool visible = true;
    static int stickFinger = -1;
    const int touches = GetTouchPointCount();
    if (touches > 0) visible = true;
    else if (IsGamepadAvailable(0) && GetGamepadButtonPressed() != 0) visible = false;

    const float w = static_cast<float>(screenWidth), h = static_cast<float>(screenHeight);
    const Vector2 centre{w * 0.13f, h * 0.72f};
    const float reach = h * 0.17f;

    uint16_t held = 0;
    Vector2 knob = centre;
    bool stickHeld = false;
    int finger = -1;
    for (int i = 0; i < touches; ++i) {
        const Vector2 p = GetTouchPosition(i);
        const int id = GetTouchPointId(i);
        const float dx = p.x - centre.x, dy = p.y - centre.y;
        const float distance = std::sqrt(dx * dx + dy * dy);
        // The stick keeps its finger even when the thumb slides past the ring.
        if (!stickHeld && (id == stickFinger || (stickFinger < 0 && distance < reach * 1.5f))) {
            stickHeld = true;
            finger = id;
            const float scale = distance > reach ? reach / distance : 1.0f;
            knob = {centre.x + dx * scale, centre.y + dy * scale};
            continue;
        }
        for (const Button& b : kButtons) {
            const float bx = b.x < 0 ? w + b.x * w : b.x * w;
            if (std::hypot(p.x - bx, p.y - b.y * h) < b.r * h * 1.15f) held |= b.bit;
        }
    }
    stickFinger = finger;

    const float x = (knob.x - centre.x) / reach, y = (knob.y - centre.y) / reach;
    if (stickHeld) {
        // The menus are driven by the directional buttons, the skater by the stick.
        if (x < -0.5f) held |= kLeft;
        if (x > 0.5f) held |= kRight;
        if (y < -0.5f) held |= kUp;
        if (y > 0.5f) held |= kDown;
    }
    const auto byte = [](float v) { return static_cast<uint16_t>(std::clamp(128 + static_cast<int>(v * 127.0f), 1, 255)); };
    g_stick.store(static_cast<uint16_t>(byte(x) | byte(y) << 8), std::memory_order_relaxed);
    g_stickHeld.store(stickHeld, std::memory_order_relaxed);
    const uint16_t before = g_held.exchange(held, std::memory_order_relaxed);
    g_pressed.fetch_or(static_cast<uint16_t>(held & ~before), std::memory_order_relaxed);

    if (!visible) return;
    DrawCircleV(centre, reach, Fade(WHITE, 0.12f));
    DrawCircleV(knob, reach * 0.45f, Fade(WHITE, stickHeld ? 0.45f : 0.28f));
    for (const Button& b : kButtons) {
        const float bx = b.x < 0 ? w + b.x * w : b.x * w, radius = b.r * h;
        DrawCircleV({bx, b.y * h}, radius, Fade(WHITE, (held & b.bit) ? 0.45f : 0.18f));
        const int size = static_cast<int>(radius * 0.7f);
        DrawText(b.label, static_cast<int>(bx) - MeasureText(b.label, size) / 2,
                 static_cast<int>(b.y * h) - size / 2, size, Fade(WHITE, 0.8f));
    }
}

uint16_t disneyTouchHeld() { return g_held.load(std::memory_order_relaxed); }
uint16_t disneyTouchPressed() { return g_pressed.exchange(0, std::memory_order_relaxed); }

void disneyTouchStick(uint8_t& x, uint8_t& y)
{
    if (!g_stickHeld.load(std::memory_order_relaxed)) return;
    const uint16_t value = g_stick.load(std::memory_order_relaxed);
    x = static_cast<uint8_t>(value & 0xFF);
    y = static_cast<uint8_t>(value >> 8);
}
