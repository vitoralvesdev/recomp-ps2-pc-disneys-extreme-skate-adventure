#include "languages.h"

namespace ds {

fs::path languagesDirectory(const fs::path& exeDir) { return exeDir / L"languages"; }

const std::vector<LanguageOption>& availableLanguages() {
    // O seletor codifica o índice em 4 bits (0 = inglês): no máximo 15 entradas.
    static const std::vector<LanguageOption> languages = {
        {L"pt-BR", L"Português (Brasil)"},
        {L"fr", L"Français"},
        {L"es", L"Español"},
        {L"ar", L"العربية"},
        {L"ja", L"日本語"},
        {L"zh-CN", L"简体中文"},
        {L"de", L"Deutsch"},
        {L"it", L"Italiano"},
        {L"nl", L"Nederlands"},
        {L"pt-PT", L"Português (Portugal)"},
        {L"ca", L"Català"},
    };
    return languages;
}

} // namespace ds
