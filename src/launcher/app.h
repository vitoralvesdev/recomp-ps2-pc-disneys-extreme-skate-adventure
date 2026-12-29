#pragma once

#include "common.h"
#include "layout.h"

#include <memory>

namespace ds {

// --play: starts the installed game without the launcher window and waits for it (RecompLauncher's Play).
// Returns the game's exit code, or kPlayNotInstalled when the game data is not ready.
inline constexpr int kPlayNotInstalled = 20; // also in recomplauncher.json "exit_codes"
int playWithoutWindow(const Layout& layout);

class App {
public:
    static App& instance();
    ~App();

    bool initialize(HINSTANCE instance, bool diagnosticsMode);
    int run();
    void shutdown();

    HWND window() const;
    static const wchar_t* className();

private:
    App();
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace ds
