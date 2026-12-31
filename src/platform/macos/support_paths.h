#pragma once
// Where the Mac build keeps the player's files, mirroring %LOCALAPPDATA%\HighSky on Windows.
#include <cstdlib>
#include <filesystem>

inline std::filesystem::path disneyMacHighSkyDir()
{
    const char* home = std::getenv("HOME");
    return std::filesystem::path(home && *home ? home : ".") / "Library" / "Application Support" / "HighSky";
}

// RECOMPLAUNCHER_DATA (the recompdata folder RecompLauncher gives the game), or empty.
inline std::filesystem::path disneyMacRecompData()
{
    const char* data = std::getenv("RECOMPLAUNCHER_DATA");
    return std::filesystem::path(data ? data : "");
}

// config.ini, saves and logs of an installed game.
inline std::filesystem::path disneyMacDataDir()
{
    const auto recomp = disneyMacRecompData();
    return recomp.empty() ? disneyMacHighSkyDir() / "DisneySkate" : recomp;
}

// Saves and the RetroAchievements account.
inline std::filesystem::path disneyMacUserDir()
{
    const auto recomp = disneyMacRecompData();
    return recomp.empty() ? disneyMacHighSkyDir() / "DisneysExtremeSkateAdventure" : recomp;
}

// Same folder names as the Windows build in each case.
inline std::filesystem::path disneyMacSavesDir()
{
    return disneyMacUserDir() / (disneyMacRecompData().empty() ? "Saves" : "saves") / "profile-1";
}
