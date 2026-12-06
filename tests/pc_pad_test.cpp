#include "runtime/ps2_pad.h"
#include "raylib.h"
#include <array>
#include <cstdio>
#include <cstdlib>
static std::array<bool,512> keys{};
static int device = -1;   // first simulated gamepad slot, -1 = none connected
static int device2 = -1;  // second simulated gamepad slot
static bool cross = false;
static float axis = 0;
static bool cross2 = false;
static float axis2 = 0;
extern "C" bool IsKeyDown(int key) { return key >= 0 && key < 512 && keys[key]; }
extern "C" bool IsGamepadAvailable(int index) { return index == device || index == device2; }
extern "C" bool IsGamepadButtonDown(int index,int button) {
 if (button != GAMEPAD_BUTTON_RIGHT_FACE_DOWN) return false;
 return (index == device && cross) || (index == device2 && cross2);
}
extern "C" float GetGamepadAxisMovement(int index,int axisIndex) {
 if (axisIndex != GAMEPAD_AXIS_LEFT_X) return 0;
 if (index == device2) return axis2;
 if (index == device) return axis;
 return 0;
}
static void check(bool condition, const char* message) { if (!condition) { std::fprintf(stderr,"FAIL: %s\n",message); std::exit(1); } }
int main() {
 PSPadBackend pad; uint8_t data[32];
 check(!pad.readState(0,0,nullptr,32),"null buffer");
 check(!pad.readState(0,0,data,8),"short buffer");
 check(pad.readState(0,0,data,32),"neutral input");
 check(data[2] == 255 && data[3] == 255 && data[6] == 128,"neutral packet");
 keys[KEY_SPACE] = true; pad.readState(0,0,data,32);
 check((data[3] & 0x40) == 0,"keyboard cross");
 device = 2; keys[KEY_SPACE] = false; keys[KEY_Z] = true; cross = true; axis = .1f;
 pad.readState(0,0,data,32);
 check((data[3] & 0xC0) == 0,"keyboard and third-slot controller together");
 check(data[6] == 128,"stick deadzone");
 axis = 1; pad.readState(0,0,data,32); check(data[6] == 255,"full stick travel");
 // Two controllers at once: port 0 is the first pad, port 1 the second pad.
 device = 0; device2 = 1; cross = true; cross2 = false; axis = 0; axis2 = 1;
 pad.readState(0,0,data,32);
 check((data[3] & 0x40) == 0,"port 0 reads the first pad cross");
 check(data[6] == 128,"port 0 keeps its own stick");
 pad.readState(1,0,data,32);
 check((data[3] & 0x40) != 0,"port 1 does not echo the first pad");
 check(data[6] == 255,"port 1 reads the second pad stick");
 keys.fill(false); keys[KEY_X] = true;
 pad.readState(0,0,data,32); check((data[3] & 0x40) == 0,"keyboard cross on port 0");
 pad.readState(1,0,data,32);
 check(data[2] == 255 && data[3] == 255 && data[6] == 255,"port 1 ignores the keyboard");
 // One pad connected: the second guest stays neutral instead of repeating player one.
 device = 0; device2 = -1; keys.fill(false); cross = false; axis = 0;
 pad.readState(1,0,data,32);
 check(data[2] == 255 && data[3] == 255 && data[6] == 128 && data[7] == 128,"port 1 neutral with a single pad");
 device = -1; cross = false; keys.fill(false); keys[KEY_ENTER] = true;
 pad.readState(0,0,data,32); check((data[2] & 8) == 0,"keyboard after unplug");
 std::puts("PASS: neutral, keyboard, controller slot discovery, simultaneous input, deadzone, range, two ports, unplug");
}
