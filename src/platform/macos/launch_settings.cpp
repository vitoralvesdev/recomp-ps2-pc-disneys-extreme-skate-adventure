// macOS counterpart of applyLauncherSettings (src/host/main.cpp): turns the launcher's config.ini into
// the environment the runtime reads. Variables that are already set win.
#include "support_paths.h"

#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <map>
#include <string>

namespace {

std::string trimmed(const std::string& text)
{
    const auto first = text.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) return {};
    return text.substr(first, text.find_last_not_of(" \t\r\n") - first + 1);
}

void setDefault(const char* name, const std::string& value) { ::setenv(name, value.c_str(), 0); }

} // namespace

void disneyApplyLaunchSettings(const std::filesystem::path& packageDir)
{
    namespace fs = std::filesystem;
    std::error_code ec;
    const fs::path data = disneyMacDataDir();

    std::map<std::string, std::string> config;
    if (std::ifstream file(data / "launcher" / "config.ini"); file) {
        for (std::string line; std::getline(file, line);) {
            const size_t equals = line.find('=');
            if (equals != std::string::npos && line[0] != ';' && line[0] != '#')
                config[trimmed(line.substr(0, equals))] = trimmed(line.substr(equals + 1));
        }
        std::cout << "[startup] launcher settings loaded from config.ini" << std::endl;
    }
    const auto value = [&](const char* key, const char* fallback) {
        const auto found = config.find(key);
        return found == config.end() ? std::string(fallback) : found->second;
    };
    const auto on = [&](const char* key, bool fallback) {
        const std::string text = value(key, fallback ? "1" : "0");
        return text == "1" || text == "true" || text == "yes";
    };

    setDefault("DISNEY_RENDERER", value("renderer", "gpu") == "software" ? "software" : "gpu");
    setDefault("PS2X_GS_HW_SCALE", value("render_scale", "1"));
    // The Apple GPU is fill-rate bound with the doubled vertical resolution of the Windows renderer at 2x and above.
    setDefault("PS2X_GS_HW_VSCALE", std::atof(std::getenv("PS2X_GS_HW_SCALE")) >= 2.0 ? "1" : "2");
    // Palettes read from a render target come one picture late instead of stopping the CPU until the GPU catches up.
    setDefault("PS2X_GS_HW_CLUT_LATE", "1");
    setDefault("DISNEY_NATIVE_VBLANK", on("native_vblank", true) ? "1" : "0");
    // RecompLauncher's Big Picture mode is played from the couch: full screen, whatever the saved setting.
    const char* recompMode = std::getenv("RECOMPLAUNCHER_MODE");
    setDefault("DISNEY_WINDOW_MODE", recompMode && std::string(recompMode) == "bigpicture"
        ? std::string("fullscreen") : value("window_mode", "windowed"));
    setDefault("DISNEY_FPS_LIMIT", value("fps_limit", "60"));
    setDefault("DISNEY_WIDESCREEN", on("widescreen", true) ? "1" : "0");
    setDefault("DISNEY_TEXTURES", value("textures", "hd") == "original" ? "0" : "1");
    setDefault("DISNEY_IDIOMAS_DIR", (packageDir / "languages").string());
    if (const std::string language = value("language", ""); !language.empty())
        setDefault("DISNEY_IDIOMA", language);
    if (const std::string mods = value("mods", ""); !mods.empty()) {
        setDefault("DISNEY_MODS_ATIVOS", mods);
        setDefault("DISNEY_MOD_CJ_DIR", (packageDir / "mods" / "disneys-extreme-skate-adventure-cj-skater").string());
        setDefault("DISNEY_MOD_DANTE_DIR", (packageDir / "mods" / "disneys-extreme-skate-adventure-dante-skater").string());
        setDefault("DISNEY_MOD_COOP_DIR", (packageDir / "mods" / "disneys-extreme-skate-adventure-players-co-op").string());
    }
    setDefault("DISNEY_SAVE_ROOT", disneyMacSavesDir().string());
    setDefault("DISNEY_RA_CONFIG", (disneyMacUserDir() / "retroachievements.ini").string());
    if (on("performance_report", false))
        setDefault("DISNEY_FRAME_PACING", "1");
    if (on("hang_diagnostics", false)) {
        const fs::path reports = data / "logs" / "hang-reports";
        fs::create_directories(reports, ec);
        setDefault("DISNEY_HANG_DIAGNOSTICS", "1");
        setDefault("DISNEY_HANG_OUTPUT", reports.string());
    }
}
