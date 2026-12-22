#pragma once

#include "common.h"

#include <string>
#include <vector>

namespace ds {

// Idioma do jogo além do inglês original (código vazio, fora da lista).
struct LanguageOption {
    std::wstring code;  // ex.: L"pt-BR"; passado ao runtime em DISNEY_IDIOMA
    std::wstring name;  // ex.: L"Português (Brasil)"
};

// languages/ (texts e fonts) fica ao lado do launcher: raiz do repositório no modo portátil,
// pasta do app instalado.
fs::path languagesDirectory(const fs::path& exeDir);

// Idiomas do port. Cada código tem o seu languages/texts/<código>.tsv.
const std::vector<LanguageOption>& availableLanguages();

} // namespace ds
