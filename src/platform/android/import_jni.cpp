// JNI side of SetupActivity: imports the chosen ISO into the app's data folder.
#include "disc_import.h"

#include <jni.h>
#include <unistd.h>

#include <exception>
#include <string>

extern "C" JNIEXPORT jstring JNICALL
Java_rec_highsky_disneyskate_SetupActivity_importDisc(JNIEnv* env, jobject self, jint fd, jstring root)
{
    const char* path = env->GetStringUTFChars(root, nullptr);
    const std::string target = path;
    env->ReleaseStringUTFChars(root, path);
    const jmethodID report = env->GetMethodID(env->GetObjectClass(self), "onImportProgress", "(II)V");
    jstring error = nullptr;
    try {
        int lastStep = -1, lastPercent = -1;
        DisneyImport::importDisc(fd, target, [&](int step, double fraction) {
            const int percent = static_cast<int>(fraction * 100.0);
            if (step == lastStep && percent == lastPercent) return;
            lastStep = step;
            lastPercent = percent;
            env->CallVoidMethod(self, report, step, percent);
        });
    } catch (const std::exception& e) {
        error = env->NewStringUTF(e.what()); // plain ASCII messages
    }
    ::close(fd);
    return error;
}
