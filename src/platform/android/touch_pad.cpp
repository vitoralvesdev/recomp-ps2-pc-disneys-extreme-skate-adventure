#include "touch_pad.h"

#include <raylib.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstddef>

namespace {

constexpr uint16_t kSelect = 0x0001, kStart = 0x0008, kUp = 0x0010, kRight = 0x0020, kDown = 0x0040,
                   kLeft = 0x0080, kL2 = 0x0100, kR2 = 0x0200, kL1 = 0x0400, kR1 = 0x0800, kTriangle = 0x1000,
                   kCircle = 0x2000, kCross = 0x4000, kSquare = 0x8000;

std::atomic<uint16_t> g_held{0}, g_pressed{0};
std::atomic<uint16_t> g_stick{0x8080}; // x in the low byte
std::atomic<bool> g_stickHeld{false};
std::atomic<bool> g_menu{true}; // the opening videos and title come before the game first reads the pad

// Everything is measured in screen heights, so it keeps its size on wide and on square screens.
// x: from the left edge, or from the right when negative. The shoulders, Select and Start sit in the black bars
// beside the 16:9 picture, clear of the score and of the game's button hints.
struct Face { uint16_t bit; float x, y; };
constexpr float kFaceRadius = 0.085f;
constexpr Face kFaces[] = {
    {kCross, -0.30f, 0.86f}, {kCircle, -0.15f, 0.71f}, {kSquare, -0.45f, 0.71f}, {kTriangle, -0.30f, 0.56f},
};
struct Pill { uint16_t bit; float x, y, w, h; const char* label; };
constexpr Pill kPills[] = {
    {kL2, 0.115f, 0.09f, 0.20f, 0.10f, "L2"},      {kL1, 0.115f, 0.23f, 0.20f, 0.11f, "L1"},
    {kR2, -0.115f, 0.09f, 0.20f, 0.10f, "R2"},     {kR1, -0.115f, 0.23f, 0.20f, 0.11f, "R1"},
    {kSelect, 0.115f, 0.37f, 0.18f, 0.08f, "SELECT"}, {kStart, -0.115f, 0.37f, 0.18f, 0.08f, "START"},
};

Vector2 faceCentre(const Face& f, float w, float h) { return {(f.x < 0 ? w : 0) + f.x * h, f.y * h}; }

Rectangle pillRect(const Pill& p, float w, float h)
{
    const float x = (p.x < 0 ? w : 0) + p.x * h;
    return {x - p.w * h / 2, (p.y - p.h / 2) * h, p.w * h, p.h * h};
}

uint16_t controlAt(Vector2 p, float w, float h)
{
    uint16_t bits = 0;
    for (const Face& f : kFaces) {
        const Vector2 c = faceCentre(f, w, h);
        // Wider than the drawing: between two buttons the thumb presses both, as on a real pad.
        if (std::hypot(p.x - c.x, p.y - c.y) < kFaceRadius * h * 1.25f) bits |= f.bit;
    }
    for (const Pill& pill : kPills) {
        const Rectangle r = pillRect(pill, w, h);
        const float margin = 0.015f * h;
        if (p.x >= r.x - margin && p.x <= r.x + r.width + margin && p.y >= r.y - margin && p.y <= r.y + r.height + margin)
            bits |= pill.bit;
    }
    return bits;
}

// Menu taps produced by gestures: each one is held for a few frames and released before the next.
constexpr int kTapFrames = 6;
uint16_t g_queue[8];
int g_queued = 0, g_tapFrame = 0;
uint16_t g_tapped = 0; // the gesture press of this frame

void queueTap(uint16_t bit)
{
    if (g_queued < 8) g_queue[g_queued++] = bit;
}

uint16_t tapBits()
{
    if (g_queued == 0) return 0;
    const uint16_t bits = g_tapFrame < kTapFrames ? g_queue[0] : 0;
    if (++g_tapFrame >= kTapFrames * 2) {
        g_tapFrame = 0;
        std::copy(g_queue + 1, g_queue + g_queued, g_queue);
        --g_queued;
    }
    return bits;
}

// What a finger does is decided where it lands and kept until it lifts.
enum class Role { Free, Stick, Buttons, Gesture };
struct Finger {
    Role role = Role::Free;
    int id = 0;
    Vector2 start{}, anchor{}, last{};
    double since = 0;
    int axis = 0; // gesture: 1 horizontal, 2 vertical, once it has moved
    bool seen = false;
};
Finger g_fingers[10];

// A drag steps through a list or carousel; the pictures follow the finger. A short tap confirms.
void dragGesture(Finger& f, float h)
{
    const float step = 0.13f * h;
    const float dx = f.last.x - f.anchor.x, dy = f.last.y - f.anchor.y;
    if (f.axis == 0) {
        if (std::max(std::fabs(dx), std::fabs(dy)) < 0.07f * h) return;
        f.axis = std::fabs(dx) >= std::fabs(dy) ? 1 : 2;
    }
    float moved = f.axis == 1 ? dx : dy;
    float& anchor = f.axis == 1 ? f.anchor.x : f.anchor.y;
    while (std::fabs(moved) >= step) {
        const float sign = moved > 0 ? 1.0f : -1.0f;
        queueTap(f.axis == 1 ? (sign < 0 ? kRight : kLeft) : (sign < 0 ? kDown : kUp));
        anchor += sign * step;
        moved -= sign * step;
    }
}

void drawSymbol(uint16_t bit, Vector2 c, float r, float alpha)
{
    const float t = r * 0.16f, s = r * 0.46f;
    const auto line = [t](Vector2 a, Vector2 b, Color color) {
        DrawLineEx(a, b, t, color);
        DrawCircleV(a, t / 2, color);
        DrawCircleV(b, t / 2, color);
    };
    if (bit == kCross) {
        const Color color = Fade(Color{130, 170, 255, 255}, alpha);
        line({c.x - s * 0.85f, c.y - s * 0.85f}, {c.x + s * 0.85f, c.y + s * 0.85f}, color);
        line({c.x - s * 0.85f, c.y + s * 0.85f}, {c.x + s * 0.85f, c.y - s * 0.85f}, color);
    } else if (bit == kCircle) {
        DrawRing(c, s - t / 2, s + t / 2, 0, 360, 48, Fade(Color{255, 105, 105, 255}, alpha));
    } else if (bit == kSquare) {
        const Color color = Fade(Color{250, 145, 215, 255}, alpha);
        const float q = s * 0.88f;
        line({c.x - q, c.y - q}, {c.x + q, c.y - q}, color);
        line({c.x + q, c.y - q}, {c.x + q, c.y + q}, color);
        line({c.x + q, c.y + q}, {c.x - q, c.y + q}, color);
        line({c.x - q, c.y + q}, {c.x - q, c.y - q}, color);
    } else {
        const Color color = Fade(Color{70, 225, 165, 255}, alpha);
        const Vector2 top{c.x, c.y - s * 1.1f}, left{c.x - s, c.y + s * 0.65f}, right{c.x + s, c.y + s * 0.65f};
        line(top, left, color);
        line(left, right, color);
        line(right, top, color);
    }
}

// What the last sample saw, for drawing.
struct View { Vector2 centre{}, knob{}; float reach = 0; bool stickHeld = false; uint16_t held = 0; };
View g_view;

void drawStick(float h, Vector2 centre, Vector2 knob, float reach, bool stickHeld)
{
    const float rest = stickHeld ? 1.0f : 0.6f;
    DrawCircleV(centre, reach, Fade(BLACK, 0.25f * rest));
    DrawRing(centre, reach - h * 0.006f, reach, 0, 360, 64, Fade(WHITE, 0.55f * rest));
    // Arrows on the ring: the same control walks the menus.
    const float a = h * 0.022f, d = reach * 0.78f;
    const Color arrow = Fade(WHITE, 0.6f * rest);
    DrawTriangle({centre.x, centre.y - d - a}, {centre.x - a, centre.y - d}, {centre.x + a, centre.y - d}, arrow);
    DrawTriangle({centre.x - a, centre.y + d}, {centre.x, centre.y + d + a}, {centre.x + a, centre.y + d}, arrow);
    DrawTriangle({centre.x - d - a, centre.y}, {centre.x - d, centre.y + a}, {centre.x - d, centre.y - a}, arrow);
    DrawTriangle({centre.x + d, centre.y - a}, {centre.x + d, centre.y + a}, {centre.x + d + a, centre.y}, arrow);
    DrawCircleV(knob, reach * 0.42f, Fade(WHITE, stickHeld ? 0.7f : 0.35f));
}

void drawControls(float w, float h, bool menu)
{
    const uint16_t held = g_view.held;
    // In a menu the screen itself is swiped and tapped: no stick, and fainter buttons.
    if (!menu) drawStick(h, g_view.centre, g_view.knob, g_view.reach, g_view.stickHeld);
    const float strength = menu ? 0.6f : 1.0f;

    for (const Face& f : kFaces) {
        const Vector2 c = faceCentre(f, w, h);
        const bool down = (held & f.bit) != 0;
        const float r = kFaceRadius * h;
        DrawCircleV(c, r, down ? Fade(WHITE, 0.45f) : Fade(BLACK, 0.35f * strength));
        DrawRing(c, r - h * 0.006f, r, 0, 360, 48, Fade(WHITE, 0.45f * strength));
        drawSymbol(f.bit, c, r, 0.95f * strength);
    }
    for (const Pill& p : kPills) {
        const Rectangle r = pillRect(p, w, h);
        DrawRectangleRounded(r, 0.6f, 8, (held & p.bit) ? Fade(WHITE, 0.45f) : Fade(BLACK, 0.35f));
        const bool small = p.bit == kSelect || p.bit == kStart;
        const int size = static_cast<int>(r.height * (small ? 0.45f : 0.6f));
        DrawText(p.label, static_cast<int>(r.x + r.width / 2) - MeasureText(p.label, size) / 2,
                 static_cast<int>(r.y + r.height / 2) - size / 2, size, Fade(WHITE, 0.9f));
    }
}

} // namespace

void disneyTouchSetMenu(bool open) { g_menu.store(open, std::memory_order_relaxed); }

void disneyTouchSample(int screenWidth, int screenHeight)
{
    const float w = static_cast<float>(screenWidth), h = static_cast<float>(screenHeight);
    const bool menu = g_menu.load(std::memory_order_relaxed);
    // A short throw: full deflection with little thumb travel.
    const float reach = h * 0.13f, deadZone = 0.18f;
    const Vector2 restCentre{h * 0.30f, h * 0.72f};
    const double now = GetTime();

    uint16_t held = 0;
    Vector2 centre = restCentre, knob = restCentre;
    bool stickHeld = false;
    for (Finger& f : g_fingers) f.seen = false;
    const int touches = GetTouchPointCount();
    for (int i = 0; i < touches; ++i) {
        const Vector2 p = GetTouchPosition(i);
        const int id = GetTouchPointId(i);
        Finger* finger = nullptr;
        for (Finger& f : g_fingers)
            if (f.role != Role::Free && f.id == id) finger = &f;
        if (!finger) {
            Finger* free = nullptr;
            bool stickTaken = false;
            for (Finger& f : g_fingers) {
                if (f.role == Role::Free) { if (!free) free = &f; }
                else if (f.role == Role::Stick) stickTaken = true;
            }
            if (!free) continue;
            *free = Finger{};
            free->id = id;
            free->start = free->anchor = p;
            free->since = now;
            if (controlAt(p, w, h)) free->role = Role::Buttons;
            // The stick appears under the thumb, anywhere in the lower left part of the screen.
            else if (!menu && !stickTaken && p.x < std::min(w * 0.35f, h * 0.65f) && p.y > h * 0.40f) free->role = Role::Stick;
            else free->role = Role::Gesture;
            finger = free;
        }
        finger->seen = true;
        finger->last = p;
        if (finger->role == Role::Buttons) {
            held |= controlAt(p, w, h);
        } else if (finger->role == Role::Stick) {
            stickHeld = true;
            const float dx = p.x - finger->anchor.x, dy = p.y - finger->anchor.y, distance = std::hypot(dx, dy);
            // The stick follows a thumb that slides past it, so turning back answers at once.
            if (distance > reach) {
                const float excess = (distance - reach) / distance;
                finger->anchor.x += dx * excess;
                finger->anchor.y += dy * excess;
            }
            centre = finger->anchor;
            knob = p;
        } else {
            dragGesture(*finger, h);
        }
    }
    for (Finger& f : g_fingers) {
        if (f.role == Role::Free || f.seen) continue;
        // Confirming by touch is for menus only: while skating it would jump.
        if (menu && f.role == Role::Gesture && f.axis == 0 && now - f.since < 0.35) queueTap(kCross);
        f.role = Role::Free;
    }

    float x = (knob.x - centre.x) / reach, y = (knob.y - centre.y) / reach;
    if (std::hypot(x, y) < deadZone) x = y = 0;
    if (stickHeld) {
        // The menus are driven by the directional buttons, the skater by the stick.
        if (x < -0.5f) held |= kLeft;
        if (x > 0.5f) held |= kRight;
        if (y < -0.5f) held |= kUp;
        if (y > 0.5f) held |= kDown;
    }
    const auto byte = [](float v) { return static_cast<uint16_t>(std::clamp(128 + static_cast<int>(std::lround(v * 127.0f)), 1, 255)); };
    g_stick.store(static_cast<uint16_t>(byte(x) | byte(y) << 8), std::memory_order_relaxed);
    g_stickHeld.store(stickHeld, std::memory_order_relaxed);
    g_view = {centre, knob, reach, stickHeld, held};
    held |= g_tapped;
    const uint16_t before = g_held.exchange(held, std::memory_order_relaxed);
    g_pressed.fetch_or(static_cast<uint16_t>(held & ~before), std::memory_order_relaxed);
}

void disneyTouchDraw(int screenWidth, int screenHeight)
{
    // A gamepad in use hides the controls until the screen is touched again.
    static bool visible = true;
    static uint16_t shown = 0;
    if (GetTouchPointCount() > 0) visible = true;
    else if (IsGamepadAvailable(0)) {
        for (int button = 1; button < 18; ++button)
            if (IsGamepadButtonDown(0, button)) visible = false;
        if (std::fabs(GetGamepadAxisMovement(0, GAMEPAD_AXIS_LEFT_X)) > 0.5f ||
            std::fabs(GetGamepadAxisMovement(0, GAMEPAD_AXIS_LEFT_Y)) > 0.5f) visible = false;
    }
    g_tapped = tapBits(); // gesture presses advance once per frame
    disneyTouchSample(screenWidth, screenHeight);
    // A tick under the thumb for each new button.
    if (g_view.held & ~shown & ~(kUp | kRight | kDown | kLeft)) disneyTouchVibrate();
    shown = g_view.held;
    if (visible) drawControls(static_cast<float>(screenWidth), static_cast<float>(screenHeight), g_menu.load(std::memory_order_relaxed));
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
