// Android side of the controls: every input event is handled as it arrives, so a tap shorter than a frame is not
// lost and a press reaches the game about one frame sooner. Also the gamepad data raylib does not pass on
// (device name, analog triggers) and the vibration tick of the on-screen buttons.
#include "touch_pad.h"

#include <android_native_app_glue.h>
#include <jni.h>
#include <raylib.h>

#include <atomic>
#include <cstdio>
#include <mutex>
#include <string>

extern "C" struct android_app* GetAndroidApp(void); // raylib, rcore_android.c

namespace {

int32_t (*g_previous)(android_app*, AInputEvent*) = nullptr;
std::atomic<uint16_t> g_triggers{0};
std::mutex g_nameMutex;
std::string g_name;
int32_t g_device = -1;

// The window thread is the one that calls; it is attached to the VM once and stays attached.
JNIEnv* javaEnv(android_app* app)
{
    JNIEnv* env = nullptr;
    JavaVM* vm = app->activity->vm;
    if (vm->GetEnv(reinterpret_cast<void**>(&env), JNI_VERSION_1_6) != JNI_OK && vm->AttachCurrentThread(&env, nullptr) != JNI_OK)
        return nullptr;
    return env;
}

void readDeviceName(android_app* app, int32_t device)
{
    JNIEnv* env = javaEnv(app);
    if (!env || env->PushLocalFrame(8) != 0) return;
    std::string name;
    if (jclass type = env->FindClass("android/view/InputDevice")) {
        jmethodID get = env->GetStaticMethodID(type, "getDevice", "(I)Landroid/view/InputDevice;");
        jmethodID getName = env->GetMethodID(type, "getName", "()Ljava/lang/String;");
        jobject found = get && getName ? env->CallStaticObjectMethod(type, get, device) : nullptr;
        if (found) {
            if (auto text = static_cast<jstring>(env->CallObjectMethod(found, getName))) {
                if (const char* chars = env->GetStringUTFChars(text, nullptr)) {
                    name = chars;
                    env->ReleaseStringUTFChars(text, chars);
                }
            }
        }
    }
    if (env->ExceptionCheck()) env->ExceptionClear();
    env->PopLocalFrame(nullptr);
    std::fprintf(stderr, "[gamepad] %s\n", name.c_str());
    std::lock_guard<std::mutex> lock(g_nameMutex);
    g_name = name;
}

int32_t onInput(android_app* app, AInputEvent* event)
{
    const int32_t source = AInputEvent_getSource(event);
    const bool pad = (source & AINPUT_SOURCE_JOYSTICK) == AINPUT_SOURCE_JOYSTICK ||
                     (source & AINPUT_SOURCE_GAMEPAD) == AINPUT_SOURCE_GAMEPAD;
    if (pad) {
        if (const int32_t device = AInputEvent_getDeviceId(event); device != g_device) {
            g_device = device;
            readDeviceName(app, device);
        }
        if (AInputEvent_getType(event) == AINPUT_EVENT_TYPE_MOTION) {
            // Controllers disagree on the trigger axes: LTRIGGER/RTRIGGER or BRAKE/GAS.
            const auto axis = [event](int a) { return AMotionEvent_getAxisValue(event, a, 0); };
            uint16_t bits = 0;
            if (axis(AMOTION_EVENT_AXIS_LTRIGGER) > 0.4f || axis(AMOTION_EVENT_AXIS_BRAKE) > 0.4f) bits |= 0x0100; // L2
            if (axis(AMOTION_EVENT_AXIS_RTRIGGER) > 0.4f || axis(AMOTION_EVENT_AXIS_GAS) > 0.4f) bits |= 0x0200;   // R2
            g_triggers.store(bits, std::memory_order_relaxed);
        }
    }
    const int32_t handled = g_previous ? g_previous(app, event) : 0;
    // raylib has updated its touch points: act on them now instead of at the next frame.
    if (!pad && AInputEvent_getType(event) == AINPUT_EVENT_TYPE_MOTION)
        disneyTouchSample(GetScreenWidth(), GetScreenHeight());
    return handled;
}

} // namespace

void disneyTouchHookInput()
{
    android_app* app = GetAndroidApp();
    if (!app || app->onInputEvent == &onInput) return;
    g_previous = app->onInputEvent;
    app->onInputEvent = &onInput;
}

void disneyTouchVibrate()
{
    android_app* app = GetAndroidApp();
    JNIEnv* env = app ? javaEnv(app) : nullptr;
    if (!env) return;
    static jobject vibrator = nullptr;
    static jmethodID vibrate = nullptr;
    static jobject tick = nullptr;
    if (!vibrate && env->PushLocalFrame(8) == 0) {
        jclass context = env->FindClass("android/content/Context");
        jclass effect = env->FindClass("android/os/VibrationEffect");
        jclass type = env->FindClass("android/os/Vibrator");
        if (context && effect && type) {
            jmethodID service = env->GetMethodID(context, "getSystemService", "(Ljava/lang/String;)Ljava/lang/Object;");
            jobject found = env->CallObjectMethod(app->activity->clazz, service, env->NewStringUTF("vibrator"));
            jmethodID oneShot = env->GetStaticMethodID(effect, "createOneShot", "(JI)Landroid/os/VibrationEffect;");
            jobject made = env->CallStaticObjectMethod(effect, oneShot, static_cast<jlong>(12), static_cast<jint>(60));
            if (found && made) {
                vibrator = env->NewGlobalRef(found);
                tick = env->NewGlobalRef(made);
                vibrate = env->GetMethodID(type, "vibrate", "(Landroid/os/VibrationEffect;)V");
            }
        }
        if (env->ExceptionCheck()) env->ExceptionClear();
        env->PopLocalFrame(nullptr);
    }
    if (vibrator && vibrate) env->CallVoidMethod(vibrator, vibrate, tick);
    if (env->ExceptionCheck()) env->ExceptionClear();
}

uint16_t disneyGamepadTriggers() { return g_triggers.load(std::memory_order_relaxed); }

std::string disneyGamepadName()
{
    std::lock_guard<std::mutex> lock(g_nameMutex);
    return g_name;
}

// rec.highsky.disneyskate.GameActivity, on the UI thread.
extern "C" JNIEXPORT void JNICALL Java_rec_highsky_disneyskate_GameActivity_nativeSafeArea(
    JNIEnv*, jclass, jfloat left, jfloat top, jfloat right, jfloat bottom, jfloat maxUnit)
{
    disneyTouchSetSafeArea(left, top, right, bottom, maxUnit);
}
