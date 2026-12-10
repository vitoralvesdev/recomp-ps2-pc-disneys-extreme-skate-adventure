#include "languages.h"

namespace ds {

fs::path languagesDirectory(const fs::path& exeDir) { return exeDir / L"idiomas"; }

const std::vector<LanguageOption>& availableLanguages() {
    // O seletor codifica o índice em 4 bits (0 = inglês): no máximo 15 entradas.
    static const std::vector<LanguageOption> languages = {
        {L"pt-BR", L"Português (Brasil)"},
        {L"fr", L"Français"},
    };
    return languages;
}

} // namespace ds
