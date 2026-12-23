#pragma once
// Where the Mac build keeps the player's files, mirroring %LOCALAPPDATA%\HighSky on Windows.
#include <cstdlib>
#include <filesystem>

inline std::filesystem::path disneyMacHighSkyDir()
{
    const char* home = std::getenv("HOME");
    return std::filesystem::path(home && *home ? home : ".") / "Library" / "Application Support" / "HighSky";
}

// config.ini, saves and logs of an installed game.
inline std::filesystem::path disneyMacDataDir() { return disneyMacHighSkyDir() / "DisneySkate"; }

// Saves and the RetroAchievements account.
inline std::filesystem::path disneyMacUserDir() { return disneyMacHighSkyDir() / "DisneysExtremeSkateAdventure"; }
