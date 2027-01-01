// Android counterpart of the launchers: there is no command line and no launcher yet.
//
// The game files are read from the app's external folder, which SetupActivity fills from the player's ISO:
//   /sdcard/Android/data/<package>/files/{original/extracted, assets/native, languages}
// Saves go to the app's internal folder.
#include <android_native_app_glue.h>

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>

extern "C" struct android_app* GetAndroidApp(void); // raylib, rcore_android.c

namespace {
void setDefault(const char* name, const std::string& value) { ::setenv(name, value.c_str(), 0); }
} // namespace

std::filesystem::path disneyPrepareAndroid()
{
    namespace fs = std::filesystem;
    const android_app* app = GetAndroidApp();
    const ANativeActivity* activity = app->activity;
    if (!activity->externalDataPath || !activity->internalDataPath)
        throw std::runtime_error("the app storage folders are not available");
    const fs::path data = activity->externalDataPath;
    const fs::path elf = data / "original" / "extracted" / "SLUS_206.07";

    std::error_code ec;
    if (!fs::is_regular_file(elf, ec))
        throw std::runtime_error("game files not found, expected " + elf.string());
    // The runtime reads assets/ and languages/ relative to the working directory.
    fs::current_path(data, ec);
    if (ec)
        throw std::runtime_error("cannot enter " + data.string() + ": " + ec.message());

    // The choices of the start screen (SetupActivity). They win over the defaults below.
    if (std::ifstream file(data / "android.cfg"); file) {
        for (std::string line; std::getline(file, line);) {
            const size_t equals = line.find('=');
            if (equals == std::string::npos) continue;
            const std::string name = line.substr(0, equals);
            if (name == "DISNEY_MODS_ATIVOS" || name == "DISNEY_RENDERER" || name == "DISNEY_ASPECT")
                ::setenv(name.c_str(), line.substr(equals + 1).c_str(), 1);
        }
    }
    setDefault("DISNEY_MOD_CJ_DIR", (data / "mods" / "disneys-extreme-skate-adventure-cj-skater").string());
    setDefault("DISNEY_MOD_DANTE_DIR", (data / "mods" / "disneys-extreme-skate-adventure-dante-skater").string());
    setDefault("DISNEY_RENDERER", "gpu");
    setDefault("PS2X_GS_HW_SCALE", "1");
    setDefault("PS2X_GS_HW_VSCALE", "1");
    // Palettes read from a render target come one picture late instead of stopping the CPU until the GPU catches up.
    setDefault("PS2X_GS_HW_CLUT_LATE", "1");
    setDefault("DISNEY_NATIVE_VBLANK", "1");
    setDefault("DISNEY_WIDESCREEN", "1");
    setDefault("DISNEY_TEXTURES", "1");
    setDefault("DISNEY_IDIOMAS_DIR", (data / "languages").string());
    setDefault("DISNEY_SAVE_ROOT", (fs::path(activity->internalDataPath) / "Saves" / "profile-1").string());
    std::cout << "[startup] Android data folder: " << data.string() << std::endl;
    return elf;
}
