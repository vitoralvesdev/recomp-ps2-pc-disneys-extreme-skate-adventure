#pragma once

// Overlay do disco (namespace DisneyMods): o runtime serve ao jogo versoes reconstruidas em memoria do SKATE4.HED/WAD, sem alterar
// os arquivos do disco. Hoje isso cobre os idiomas (textos e fontes), a camera widescreen, a opcao "Sair do Jogo", correcoes de
// arte do port e o mod do CJ (docs/mod-cj.md).
//
// Idiomas: troca os textos e completa as fontes.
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
// Retorno de sceLseek: no STREAMS.HED com mod de personagem, SEEK_END inclui as falas novas.
int32_t onSeek(int32_t fd, int32_t whence, int32_t result);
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
bool widenStandardCamera(std::vector<uint8_t>& cameraQb, float aspect = 16.0f / 9.0f);
// applyWidescreenOnLevelStart: o jogo so chama o ajuste ao carregar um save ou pelo menu, entao a mesma
// instrucao entra no comeco de GameFlow_Startup (scripts\GAMEFLOW.qb).
bool applyWidescreenOnLevelStart(std::vector<uint8_t>& gameflowQb, float aspect = 16.0f / 9.0f);
// Opcao do port (sempre ligada): acrescenta "Quit Game", com confirmacao, abaixo de "Options" no menu principal
// (Levels\SkateShop\SkateShop_scripts.qb). A confirmacao chama GotoXboxDashboard (0x23a188).
bool addQuitGameOption(std::vector<uint8_t>& skateshopQb);
// Mod players-co-op: item da disputa de pontos no menu de dois jogadores (scripts\gamemenu.qb).
bool addCoopMenuOption(std::vector<uint8_t>& gamemenuQb, int score);
// Mod players-co-op: "2 Player" do menu principal vira "Multiplayer".
bool renameCoopMainMenu(std::vector<uint8_t>& skateshopQb);
// Personagens de mod (CJ, Dante): liberados tambem na escolha em tela dividida (SkateShop_scripts.qb).
bool unlockModSkatersInSplitScreen(std::vector<uint8_t>& skateshopQb);
// Mod do CJ (DISNEY_MODS_ATIVOS contem "cj"; docs/mod-cj.md). addCjSkaterProfile: perfil em master_skater_list
// (scripts\disneytricks.qb). addCjSelectEntry: entrada em skater_select_array (SkateShop_scripts.qb).
// Os scripts abaixo servem a qualquer personagem de mod: `tag` nomeia perfil, arquivos (models/<tag>/<tag>.skin) e aparencia.
struct ModSkater {
    const char* tag = "cj";
    const char* display = "CJ";
    const char* hometown = "Grove Street";
    bool ownBoard = true;  // models/<tag>/<tag>board.*; senao usa a prancha do Kid
};
// ownBoard: a prancha do Kid so existe em skaterparts.pre, que o menu nao carrega; o mod precisa levar a sua (copia).
inline constexpr ModSkater kDanteSkater{"dante", "Dante", "Red Grave City", true};  // docs/mod-dante.md
bool addCjSkaterProfile(std::vector<uint8_t>& disneytricksQb, const ModSkater& skater = {});
// addCjFallbackProfile: sem o mod, perfil e aparencia do personagem com os modelos do Kid, para saves que o escolheram.
bool addCjFallbackProfile(std::vector<uint8_t>& disneytricksQb, const ModSkater& skater = {});
// addCjNameCases: copia cada `case kid` como `case cj` (GOAL_UTILITIES.qb); devolve a quantidade.
int addCjNameCases(std::vector<uint8_t>& qb, const ModSkater& skater = {});
// appearance_cj e a entrada CJBody na tabela de corpos (tambem em scripts\disneytricks.qb).
// customBody = false: CJBody continua com o corpo do Kid (diagnostico, etapas 1 e 2).
bool addCjAppearance(std::vector<uint8_t>& disneytricksQb, bool customBody = true, const ModSkater& skater = {});
// customMusic: a selecao do CJ usa "music\\CJ" (mods/.../musica/cj.wav) em vez da musica do Woody.
bool addCjSelectEntry(std::vector<uint8_t>& skateshopScriptsQb, bool customMusic = false, bool customPhoto = false, bool customVideo = false,
                      bool drum15 = false, const ModSkater& skater = {});
// addCjDrum15: tambor de fotos de 15 cartoes em SkateShop.geom.ps2 (levels\skateshop\skateshop.geom.ps2, dentro de skateshopscn.pre).
// count = 15 ou 16 cartoes; photoCard = cartao que recebe a foto propria.
bool addCjDrum15(std::vector<uint8_t>& skateshopGeom, uint32_t photoTbp = 0, uint32_t photoCbp = 0, int count = 15, int photoCard = 14, bool split = false);
// Junta duas fotos.bin num slot so (metade de baixo e de cima); vazio se o tamanho nao bater.
std::vector<uint8_t> mergePhotos(const std::vector<uint8_t>& first, const std::vector<uint8_t>& second);
// Regrava a textura da bola de basquete (slot do cartao novo) com foto.bin (CLUT 1024 + 4096 indices); skateshop.tex.ps2 de skateshopscn.pre.
bool patchCjPhotoTexture(std::vector<uint8_t>& skateshopTex, const std::vector<uint8_t>& foto);
// Ped do palco (TRG_Ped_CJ) em Levels\SkateShop\SkateShop.qb.
// customBody = false: o ped e uma copia exata do Woody (diagnostico, etapa 2); true: esqueleto/animacoes do Kid + animload_cjped.
bool addCjStagePed(std::vector<uint8_t>& skateshopQb, bool customBody = true, const ModSkater& skater = {});
bool addCjPedAnims(std::vector<uint8_t>& skateshopQb, const ModSkater& skater = {});
// Maximo de falas por tipo (cj_bail01.. e cj_trick01..).
constexpr size_t kCjMaxVoices = 32;
// Falas: troca a fala de queda do GeneralBail (scripts\\bails.qb) pelo script cj_voice_bail, que toca `voices` quando o perfil e o CJ.
bool addCjBailVoice(std::vector<uint8_t>& bailsQb, const std::vector<std::string>& voices, const ModSkater& skater = {});
// Falas de manobra: troca `PlaySkaterStream Type = $ trickStream` por cj_voice_trick (definido quando `define`). Devolve quantas trocou.
int addCjTrickVoice(std::vector<uint8_t>& qb, const std::vector<std::string>& voices, bool define, const ModSkater& skater = {});
// Bytes que as entradas de `names` ocupam na lista.
size_t cjStreamEntriesSize(const std::vector<std::string>& names);
// STREAMS.HED (lista de vozes que o jogo carrega): o motor so toca `Playstream <nome>` se o CRC do nome existir nessa lista. Acrescenta, antes do
// terminador (-1), uma entrada `\\Streams\\pros\\cj\\<nome>` por voz do CJ. `size` = bytes lidos, `capacity` = tamanho do buffer do jogo
// (o jogo reserva o tamanho informado por sceLseek, arredondado para 2048; ver DisneyMods::onSeek). Devolve o novo tamanho, ou 0 se nao coube / o formato nao foi reconhecido.
size_t appendCjStreamEntries(uint8_t* hed, size_t size, size_t capacity, const std::vector<std::string>& names);
} // namespace detail

} // namespace DisneyMods
