#pragma once

// Icones de botao conforme o aparelho em uso (namespace DisneyIcons): PlayStation (os do disco), Xbox ou teclado.
//
// O jogo desenha os botoes com a fonte fonts\buttons\ButtonsPs2.fnt.ps2 (atlas PSMT8 de 256x64 com 19 retangulos).
// As tres versoes usam os mesmos retangulos e a mesma paleta, entao trocar de estilo e so trocar os indices do atlas
// quando a textura vai para o GS, sem mexer no layout nem na memoria do jogo. Os desenhos de Xbox e teclado sao deste
// port; as setas continuam as do jogo. Detalhe em docs/historico-tecnico.md.
//
// Sem raylib nem PS2Recomp de proposito: tudo aqui tem teste offline (tests/button_icons_test.cpp).

#include <cstddef>
#include <cstdint>
#include <vector>

namespace DisneyIcons {

enum class Style : int { PlayStation = 0, Xbox = 1, Keyboard = 2 };

constexpr uint32_t kAtlasWidth = 256, kAtlasHeight = 64;
constexpr size_t kAtlasBytes = kAtlasWidth * kAtlasHeight;
// Assinatura numa linha do atlas que nenhum retangulo usa: "DSKBTN" + estilo ('0'..'2').
constexpr size_t kMarkerOffset = 63 * kAtlasWidth;
constexpr size_t kMarkerBytes = 7;

// DISNEY_BUTTON_ICONS: "auto" (padrao), "playstation", "xbox", "keyboard" ou "original" (nao mexe na fonte).
bool enabled();

// Nome do controle (GLFW/raylib) -> PlayStation ou Xbox. Desconhecido conta como Xbox, o padrao do PC.
Style classifyGamepad(const char* name);

struct DeviceInput {
    bool keyboardUsed = false;   // tecla do jogo apertada neste quadro
    int padUsed = -1;            // Style do controle em que algo foi apertado agora, ou -1
    int padConnected = -1;       // Style do controle que acabou de ser conectado, ou -1
    int padPresent = -1;         // Style de um controle presente, ou -1
    bool padRemoved = false;     // um controle acabou de ser desconectado
};
// Vale o ultimo aparelho usado; conectar um controle ja troca, e ficar sem nenhum volta ao teclado.
Style nextStyle(Style current, const DeviceInput& input);

void updateStyle(const DeviceInput& input);  // thread da janela
Style currentStyle();                        // respeita DISNEY_BUTTON_ICONS; qualquer thread

// Recebe a fonte ButtonsPs2 original, guarda as tres versoes e devolve em `font` a fonte com a paleta comum e a
// assinatura (mesmo tamanho). Falso = formato inesperado, `font` fica como estava.
bool prepareFont(std::vector<uint8_t>& font);

// Atlas (kAtlasBytes indices) do estilo, ou nullptr antes de prepareFont.
const uint8_t* atlas(Style style);
// Estilo gravado na assinatura, ou -1 se `pixels` nao e um atlas de botoes deste port.
int markedStyle(const uint8_t* marker);

} // namespace DisneyIcons
