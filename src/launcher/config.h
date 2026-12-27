#pragma once

#include "common.h"

namespace ds {

struct Settings {
    std::wstring lastIsoPath;
    int renderScale = 1; // PS2X_GS_HW_SCALE: 1x, 2x, 3x ou 6x (4K)
    bool gpuRenderer = true;
    bool nativeVblank = true;
    int windowMode = 0; // DISNEY_WINDOW_MODE: 0 janela, 1 sem borda, 2 tela cheia
    int fpsLimit = 60;  // DISNEY_FPS_LIMIT: 30 ou 60 (o vblank do jogo segue a 60 Hz)
    bool widescreen = true; // DISNEY_WIDESCREEN: câmera e janela em 16:9; false = 4:3 original
    bool hdTextures = true; // DISNEY_TEXTURES: filtro HD nas texturas do jogo; false = como no PS2
    bool hangDiagnostics = false;
    bool performanceReport = false; // DISNEY_FRAME_PACING: uma linha [frame-pacing] a cada 10 s em game-session.log
    bool checkUpdatesOnStart = true;
    bool closeLauncherOnPlay = false; // fecha o launcher depois que o jogo abre
    std::wstring mods; // ids dos mods ligados (DISNEY_MODS_ATIVOS), separados por vírgula; vazio = nenhum
    std::wstring language; // código do idioma (DISNEY_IDIOMA); vazio = inglês original
    std::wstring sourceRoot; // optional source checkout used for preparation/build steps
};

class Config {
public:
    // A missing file is not an error: defaults are used.
    bool load(const fs::path& path, std::wstring& error);
    bool save(const fs::path& path, std::wstring& error) const;

    Settings& settings() { return settings_; }
    const Settings& settings() const { return settings_; }
    fs::path path() const { return path_; }

private:
    Settings settings_;
    fs::path path_;
};

const wchar_t* renderScaleLabel(int scale);
// Valor de DISNEY_WINDOW_MODE para Settings::windowMode.
const wchar_t* windowModeEnvValue(int mode);

} // namespace ds
