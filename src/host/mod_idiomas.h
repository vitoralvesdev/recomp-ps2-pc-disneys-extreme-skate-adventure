#pragma once

// Idiomas do jogo: troca os textos e completa as fontes sem alterar os arquivos do disco.
//
// O runtime le a pasta idiomas (DISNEY_IDIOMAS_DIR) e o idioma escolhido (DISNEY_IDIOMA) e, quando
// o jogo le o SKATE4.HED, redireciona as entradas reconstruidas (qb.pre traduzido e os .pre das
// fontes com glifos novos) para uma area virtual do SKATE4.WAD que estas pontes atendem.
// Evidencia do Ghidra e formatos em docs/mod-traducao.md.

#include <cstdint>
#include <string>
#include <vector>

namespace DisneyMods {

// Pontes (chamadas por src/host/platform_bridges.cpp e src/host/sdk_bridges.cpp).
void onCdSearchFile(uint8_t* ram, uint32_t fileAddr, uint32_t nameAddr, int32_t result);
bool serveCdRead(uint8_t* ram, uint32_t lbn, uint32_t sectors, uint32_t dst);
void onOpen(uint8_t* ram, uint32_t pathAddr, int32_t fd);
void onRead(uint8_t* ram, int32_t fd, uint32_t buffer, int32_t bytesRead);
void onClose(int32_t fd);

// Arabe, japones e chines (chamadas por src/host/idiomas_texto.cpp em volta das funcoes de texto do jogo).
// prepareText reescreve a string do jogo no lugar, para um byte por letra na ordem de desenho, e devolve em
// `patch` o conteudo original, que restoreText poe de volta. Falso = nada a fazer.
struct TextPatch {
    uint32_t address = 0;
    std::vector<uint8_t> original;
};
bool prepareText(uint8_t* ram, uint32_t fontAddr, uint32_t textAddr, bool drawing, TextPatch& patch);
void restoreText(uint8_t* ram, const TextPatch& patch);

// Partes puras, expostas para teste offline.
namespace detail {
std::vector<uint8_t> lzssDecode(const uint8_t* src, size_t srcSize, size_t outSize);
std::vector<uint8_t> lzssEncode(const std::vector<uint8_t>& data);
bool utf8ToCp1252(const std::string& in, std::string& out);
// Correcao de arte do port (sempre ligada): alinha a moldura direita da peca repetida do painel de menus
// (hub\level_repeat_mid.img.ps2) com as pecas de cima e de baixo. Detalhe em docs/historico-tecnico.md.
constexpr uint64_t kHubPanelMidHash = 0xF083E7DA4398EB6Full;  // FNV-1a 64 da textura original
bool alignPanelMidFrame(std::vector<uint8_t>& img);
// Widescreen 16:9 (DISNEY_WIDESCREEN=1), usando o modo que o proprio jogo tem em scripts\camera.qb.
// widenStandardCamera: o script screen_setup_standard passa a pedir a camera 16:9 (troca no mesmo tamanho).
bool widenStandardCamera(std::vector<uint8_t>& cameraQb);
// applyWidescreenOnLevelStart: o jogo so chama o ajuste ao carregar um save ou pelo menu, entao a mesma
// instrucao entra no comeco de GameFlow_Startup (scripts\GAMEFLOW.qb).
bool applyWidescreenOnLevelStart(std::vector<uint8_t>& gameflowQb);
// Opcao do port (sempre ligada): acrescenta "Quit Game", com confirmacao, abaixo de "Options" no menu principal
// (Levels\SkateShop\SkateShop_scripts.qb). A confirmacao chama GotoXboxDashboard (0x23a188).
bool addQuitGameOption(std::vector<uint8_t>& skateshopQb);
} // namespace detail

} // namespace DisneyMods
