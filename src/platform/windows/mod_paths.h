#pragma once
#include <cstdlib>
#include <filesystem>
// Wide environment: the project folder may have accents.
inline std::filesystem::path disneyCjModDir()
{
    const wchar_t* value = _wgetenv(L"DISNEY_MOD_CJ_DIR");
    return value ? std::filesystem::path(value) : std::filesystem::path();
}
inline std::filesystem::path disneyDanteModDir()
{
    const wchar_t* value = _wgetenv(L"DISNEY_MOD_DANTE_DIR");
    return value ? std::filesystem::path(value) : std::filesystem::path();
}
