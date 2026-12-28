// Teste dos icones de botao (src/host/button_icons.cpp), com uma fonte sintetica: nada do disco.
//   button_icons_test [pasta]   # com a pasta, grava xbox.ppm e teclado.ppm para conferir os desenhos
#include "../src/host/button_icons.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

using namespace DisneyIcons;

static void check(bool ok, const char* what)
{
    if (!ok) { std::fprintf(stderr, "FAIL: %s\n", what); std::exit(1); }
}

// Mesmos retangulos da ButtonsPs2 (x, y, w, h).
static constexpr uint16_t kRects[19][4] = {
    {1, 1, 22, 18},   {24, 1, 22, 18},  {47, 1, 18, 19},  {66, 1, 21, 20},  {88, 1, 18, 19},
    {107, 1, 24, 27}, {132, 1, 26, 26}, {159, 1, 26, 25}, {186, 1, 26, 27}, {213, 1, 26, 18},
    {1, 29, 26, 18},  {28, 29, 21, 22}, {50, 29, 21, 22}, {72, 29, 22, 21}, {95, 29, 22, 21},
    {118, 29, 31, 21}, {150, 29, 31, 21}, {182, 29, 31, 21}, {214, 29, 31, 21}};

int main(int argc, char** argv)
{
    constexpr size_t kPixels = 16 + 4 * 19 + 16, kPalette = kPixels + kAtlasBytes, kCount = kPalette + 1024;
    std::vector<uint8_t> font(kCount + 4 + 19 * 8, 0);
    const auto put16 = [&](size_t at, uint16_t v) { std::memcpy(&font[at], &v, 2); };
    const auto put32 = [&](size_t at, uint32_t v) { std::memcpy(&font[at], &v, 4); };
    put32(4, 19);
    put16(16 + 4 * 19 + 4, 256); put16(16 + 4 * 19 + 6, 64); put16(16 + 4 * 19 + 8, 8);
    put32(kCount, 19);
    for (int i = 0; i < 19; ++i)
        for (int k = 0; k < 4; ++k) put16(kCount + 4 + 8 * i + 2 * k, kRects[i][k]);
    for (int i = 1; i < 138; ++i) font[kPalette + 4 * i + 3] = 128;  // indices "do jogo"
    for (size_t i = 0; i < 137; ++i) font[kPixels + 256 * (1 + i / 24) + 107 + i % 24] = static_cast<uint8_t>(i + 1);  // na seta

    std::vector<uint8_t> patched = font, broken(32, 0);
    check(!prepareFont(broken), "fonte invalida recusada");
    check(prepareFont(patched), "fonte aceita");
    check(patched.size() == font.size(), "mesmo tamanho no disco");
    check(std::memcmp(&patched[kPalette], &font[kPalette], 4 * 138) == 0, "cores originais intactas");

    const uint8_t* ps = atlas(Style::PlayStation);
    const uint8_t* xbox = atlas(Style::Xbox);
    const uint8_t* keys = atlas(Style::Keyboard);
    check(ps && xbox && keys, "tres atlas");
    check(std::memcmp(ps, &patched[kPixels], kAtlasBytes) == 0, "fonte servida = PlayStation");
    for (int i = 0; i < 3; ++i)
        check(markedStyle(atlas(static_cast<Style>(i)) + kMarkerOffset) == i, "assinatura");
    check(markedStyle(&font[kPixels] + kMarkerOffset) == -1, "atlas sem assinatura");

    // Nada muda fora dos retangulos trocados (setas e diagonais continuam as do jogo).
    for (int y = 0; y < 63; ++y)
        for (int x = 0; x < 256; ++x) {
            bool drawn = false;
            for (int g : {0, 1, 2, 3, 4, 9, 10, 15, 16, 17, 18})
                drawn |= x >= kRects[g][0] && x < kRects[g][0] + kRects[g][2] && y >= kRects[g][1] &&
                         y < kRects[g][1] + kRects[g][3];
            if (!drawn) check(xbox[y * 256 + x] == ps[y * 256 + x] && keys[y * 256 + x] == ps[y * 256 + x], "fora dos botoes");
        }

    check(classifyGamepad("Xbox Wireless Controller") == Style::Xbox, "Xbox sem fio");
    check(classifyGamepad("XInput Gamepad (GLFW)") == Style::Xbox, "XInput");
    check(classifyGamepad("Wireless Controller") == Style::PlayStation, "DualShock 4 por HID");
    check(classifyGamepad("Sony DualSense") == Style::PlayStation, "DualSense");
    check(classifyGamepad("PS4 Controller") == Style::PlayStation, "PS4");
    check(classifyGamepad("Generic USB Joystick") == Style::Xbox, "desconhecido");
    check(classifyGamepad(nullptr) == Style::Xbox, "sem nome");

    const int ps5 = static_cast<int>(Style::PlayStation);
    DeviceInput in;
    in.padConnected = in.padPresent = ps5;
    Style style = nextStyle(Style::Keyboard, in);
    check(style == Style::PlayStation, "conectar troca");
    in = {}; in.padPresent = ps5; in.keyboardUsed = true;
    style = nextStyle(style, in);
    check(style == Style::Keyboard, "tecla troca para teclado");
    in = {}; in.padPresent = ps5;
    check(nextStyle(style, in) == Style::Keyboard, "parado nao troca");
    in.padUsed = ps5;
    style = nextStyle(style, in);
    check(style == Style::PlayStation, "botao do controle troca");
    in = {}; in.padRemoved = true;
    check(nextStyle(style, in) == Style::Keyboard, "sem controle volta ao teclado");

    if (argc > 1) {
        for (auto [name, pixels] : {std::pair{"xbox", xbox}, std::pair{"teclado", keys}}) {
            std::FILE* f = std::fopen((std::string(argv[1]) + "/" + name + ".ppm").c_str(), "wb");
            check(f != nullptr, "previa");
            std::fprintf(f, "P6\n%d %d\n255\n", 256 * 4, 64 * 4);
            for (int y = 0; y < 256; ++y)
                for (int x = 0; x < 1024; ++x) {
                    const uint8_t* c = &patched[kPalette + 4 * pixels[(y / 4) * 256 + x / 4]];
                    const int a = c[3] * 2 > 255 ? 255 : c[3] * 2;
                    const uint8_t bg[3] = {90, 0, 90};
                    for (int k = 0; k < 3; ++k) std::fputc((c[k] * a + bg[k] * (255 - a)) / 255, f);
                }
            std::fclose(f);
        }
    }
    std::puts("PASS: fonte, paleta, assinatura, classificacao e troca de aparelho");
}
