#pragma once

// Desenho das letras arabes, japonesas e chinesas com as fontes instaladas no Windows (idiomas_glifos.cpp).
// Fica separado de disc_overlay.cpp para o <windows.h> nao se misturar com os cabecalhos do runtime.

#include <cstdint>
#include <vector>

namespace DisneyMods {

enum class Script { Latin, Arabic, Japanese, Chinese };

struct Bitmap {
    int w = 0, h = 0;
    int base = 0;              // linhas acima da linha de base
    std::vector<uint8_t> pix;  // cobertura 0..64 (rasterizador) ou indices da paleta do jogo
};

// Um bitmap por caractere, em ordem. Caractere sem desenho em nenhuma fonte volta com w = 0.
std::vector<Bitmap> rasterizeGlyphs(Script script, int em, const std::vector<uint32_t>& codepoints);

} // namespace DisneyMods
