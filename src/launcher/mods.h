#pragma once

#include "common.h"

#include <string>
#include <vector>

namespace ds {

// Idioma oferecido pelo mod mods/idiomas (mod.json, lista "idiomas").
// O inglês nativo não está na lista: é o código vazio.
struct LanguageOption {
    std::wstring code;  // ex.: L"pt-BR"; passado ao runtime em DISNEY_IDIOMA
    std::wstring name;  // ex.: L"Português (Brasil)"
};

// mods/ fica ao lado do launcher (raiz do repositório no modo portátil, pasta do app instalado).
fs::path modsDirectory(const fs::path& exeDir);

// Lê mods/idiomas/mod.json. Pasta ausente ou manifesto inválido devolve lista vazia.
std::vector<LanguageOption> listLanguages(const fs::path& modsDir);

} // namespace ds
