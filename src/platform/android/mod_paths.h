#pragma once
#include <cstdlib>
#include <filesystem>
inline std::filesystem::path disneyCjModDir()
{
    const char* value = std::getenv("DISNEY_MOD_CJ_DIR");
    return value ? std::filesystem::path(value) : std::filesystem::path();
}
inline std::filesystem::path disneyDanteModDir()
{
    const char* value = std::getenv("DISNEY_MOD_DANTE_DIR");
    return value ? std::filesystem::path(value) : std::filesystem::path();
}
