#pragma once

// Esc no teclado: "voltar" (triangulo, o pad_back do jogo) com um menu aberto, Start durante o jogo.
//
// Os menus do jogo existem enquanto ha o elemento de tela "current_menu_anchor" (o proprio jogo pergunta
// `ObjectExists id = current_menu_anchor`). ObjectExists (0x12df20) procura o id na tabela hash do gerenciador de
// elementos: ponteiro em 0x2FD060, tabela em +8 = {bits, baldes}, balde de 12 bytes = {id, elemento, proximo}
// (0x12e510). Aqui a mesma busca e feita so lendo a RAM.

#include <cstddef>
#include <cstdint>
#include <cstring>

namespace DisneyEsc {

constexpr uint32_t kScreenElementManager = 0x2FD060u;
constexpr uint32_t kCurrentMenuAnchor = 0xF53D1D83u;  // CRC32 sem inversao final de "current_menu_anchor"

inline bool screenElementExists(const uint8_t* ram, size_t size, uint32_t id)
{
    const auto word = [ram, size](uint32_t at) {
        uint32_t value = 0;
        at &= 0x1ffffffu;
        if (at + 4u <= size) std::memcpy(&value, ram + at, 4);
        return value;
    };
    const uint32_t manager = word(kScreenElementManager);
    const uint32_t table = manager ? word(manager + 8u) : 0u;
    if (!table) return false;
    const uint32_t bits = word(table), buckets = word(table + 4u);
    if (bits == 0u || bits > 16u || !buckets) return false;
    uint32_t entry = buckets + 12u * (id & ((1u << bits) - 1u));
    for (int steps = 0; entry && steps < 1024; ++steps, entry = word(entry + 8u))
        if (word(entry) == id && word(entry + 4u) != 0u) return true;
    return false;
}

// O botao e escolhido quando a tecla desce e vale ate soltar: o Start que abre o menu de pausa nao vira "voltar"
// (que fecharia o menu) enquanto a tecla continua apertada.
struct Mapper {
    uint16_t held = 0;
    uint16_t update(bool down, bool menuOpen, uint16_t back, uint16_t start)
    {
        if (!down) held = 0;
        else if (!held) held = menuOpen ? back : start;
        return held;
    }
};

} // namespace DisneyEsc
