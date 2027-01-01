#include "button_icons.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <string>

namespace DisneyIcons {
namespace {

std::string lower(const char* text)
{
    std::string out = text ? text : "";
    for (char& c : out) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return out;
}

// -1 = automatico, -2 = desligado, senao o Style pedido.
int forcedStyle()
{
    static const int forced = [] {
        const std::string value = lower(std::getenv("DISNEY_BUTTON_ICONS"));
        if (value == "original") return -2;
        if (value == "playstation") return static_cast<int>(Style::PlayStation);
        if (value == "xbox") return static_cast<int>(Style::Xbox);
        if (value == "keyboard") return static_cast<int>(Style::Keyboard);
        return -1;
    }();
    return forced;
}

#if defined(__ANDROID__)
// A phone has no keyboard: the on-screen controls are PlayStation buttons until a gamepad is used.
std::atomic<int> g_style{static_cast<int>(Style::PlayStation)};
#else
std::atomic<int> g_style{static_cast<int>(Style::Keyboard)};
#endif

std::mutex g_atlasMutex;
std::array<std::vector<uint8_t>, 3> g_atlases;
std::atomic<bool> g_ready{false};

// ----------------------------------------------------------------------------- desenho
struct Color {
    uint8_t r = 0, g = 0, b = 0, a = 0;  // a: 0 transparente, 128 opaco (escala do PS2)
};

constexpr Color rgb(uint8_t r, uint8_t g, uint8_t b) { return {r, g, b, 128}; }
constexpr Color kOutline = rgb(8, 8, 10);
constexpr Color kDark = rgb(38, 42, 50);
constexpr Color kLight = rgb(232, 236, 242);
constexpr Color kShade = rgb(150, 158, 172);
constexpr Color kWhite = rgb(255, 255, 255);
constexpr Color kYellow = rgb(255, 205, 40);
constexpr Color kBlue = rgb(70, 160, 255);
constexpr Color kRed = rgb(240, 70, 60);
constexpr Color kGreen = rgb(90, 200, 70);

// Letras 3x5, uma linha por octal (bit 4 = coluna da esquerda).
const std::array<uint8_t, 5>& letter(char c)
{
    static const std::array<uint8_t, 5> blank{};
    static const struct { char c; std::array<uint8_t, 5> rows; } table[] = {
        {'A', {2, 5, 7, 5, 5}}, {'B', {6, 5, 6, 5, 6}}, {'C', {3, 4, 4, 4, 3}}, {'E', {7, 4, 6, 4, 7}},
        {'F', {7, 4, 6, 4, 4}}, {'H', {5, 5, 7, 5, 5}}, {'I', {7, 2, 2, 2, 7}}, {'L', {4, 4, 4, 4, 7}},
        {'N', {5, 7, 7, 7, 5}}, {'P', {6, 5, 6, 4, 4}}, {'Q', {2, 5, 5, 6, 3}}, {'R', {6, 5, 6, 5, 5}},
        {'S', {3, 4, 2, 1, 6}}, {'T', {7, 2, 2, 2, 2}}, {'V', {5, 5, 5, 5, 2}}, {'X', {5, 5, 2, 5, 5}},
        {'Y', {5, 5, 2, 2, 2}}, {'Z', {7, 1, 2, 4, 7}},
    };
    for (const auto& entry : table)
        if (entry.c == c) return entry.rows;
    return blank;
}

struct Canvas {
    int w, h;
    std::vector<Color> px;
    Canvas(int width, int height) : w(width), h(height), px(static_cast<size_t>(width) * height) {}

    void set(int x, int y, Color c)
    {
        if (x >= 0 && y >= 0 && x < w && y < h) px[static_cast<size_t>(y) * w + x] = c;
    }
    // Retangulo de cantos arredondados; raio grande vira circulo/capsula. A borda e suavizada no alfa.
    void round(float x, float y, float width, float height, float radius, Color c)
    {
        for (int j = 0; j < h; ++j)
            for (int i = 0; i < w; ++i) {
                int inside = 0;
                for (int sy = 0; sy < 4; ++sy)
                    for (int sx = 0; sx < 4; ++sx) {
                        const float fx = i + (sx + .5f) / 4.f, fy = j + (sy + .5f) / 4.f;
                        const float dx = std::max({x + radius - fx, fx - (x + width - radius), 0.f});
                        const float dy = std::max({y + radius - fy, fy - (y + height - radius), 0.f});
                        if (fx >= x && fx <= x + width && fy >= y && fy <= y + height && dx * dx + dy * dy <= radius * radius)
                            ++inside;
                    }
                if (!inside) continue;
                Color& under = px[static_cast<size_t>(j) * w + i];
                if (inside == 16 || under.a == 0) {
                    under = c;
                    under.a = static_cast<uint8_t>(inside * 8);
                    continue;
                }
                const auto mix = [inside](uint8_t over, uint8_t base) {
                    return static_cast<uint8_t>((over * inside + base * (16 - inside)) / 16);
                };
                under = {mix(c.r, under.r), mix(c.g, under.g), mix(c.b, under.b), std::max(under.a, mix(128, under.a))};
            }
    }
    // Texto centrado em (cx, cy), com cada ponto da letra valendo sx por sy pixels.
    void text(const char* s, float cx, float cy, int sx, int sy, Color c)
    {
        const int count = static_cast<int>(std::strlen(s));
        const int width = count * 3 * sx + (count - 1);
        int x = static_cast<int>(std::lround(cx - width / 2.f));
        const int y = static_cast<int>(std::lround(cy - 5 * sy / 2.f));
        for (; *s; ++s, x += 3 * sx + 1) {
            const auto& rows = letter(*s);
            for (int row = 0; row < 5 * sy; ++row)
                for (int col = 0; col < 3 * sx; ++col)
                    if (rows[static_cast<size_t>(row / sy)] & (4 >> (col / sx))) set(x + col, y + row, c);
        }
    }
};

Canvas xboxFace(int w, int h, const char* name, Color color)
{
    Canvas canvas(w, h);
    const float d = static_cast<float>(std::min(w, h));
    const float x = (w - d) / 2, y = (h - d) / 2;
    canvas.round(x, y, d, d, d / 2, kOutline);
    canvas.round(x + 1.5f, y + 1.5f, d - 3, d - 3, (d - 3) / 2, color);
    canvas.round(x + 2.5f, y + 2.5f, d - 5, d - 5, (d - 5) / 2, kDark);
    canvas.text(name, w / 2.f, h / 2.f, 2, 2, color);
    return canvas;
}

// LB/RB sao barras arredondadas; LT/RT sao gatilhos, mais altos e curvos em cima.
Canvas xboxShoulder(int w, int h, const char* name, bool trigger)
{
    Canvas canvas(w, h);
    const float fw = static_cast<float>(w), fh = static_cast<float>(h);
    if (trigger) {
        canvas.round(3, 0, fw - 6, fh, 9, kOutline);
        canvas.round(4.5f, 1.5f, fw - 9, fh - 3, 7.5f, kDark);
    } else {
        canvas.round(0, 2, fw, fh - 4, 6, kOutline);
        canvas.round(1.5f, 3.5f, fw - 3, fh - 7, 4.5f, kDark);
    }
    canvas.text(name, fw / 2, fh / 2 + (trigger ? 1 : 0), 2, 2, kWhite);
    return canvas;
}

// Botao Menu (tres linhas) e View (duas janelas) no lugar de Start e Select.
Canvas xboxSystem(int w, int h, bool menu)
{
    Canvas canvas(w, h);
    const float d = static_cast<float>(std::min(w, h));
    canvas.round((w - d) / 2, (h - d) / 2, d, d, d / 2, kOutline);
    canvas.round((w - d) / 2 + 1.5f, (h - d) / 2 + 1.5f, d - 3, d - 3, (d - 3) / 2, kDark);
    const int cx = w / 2, cy = h / 2;
    if (menu) {
        for (int line = -3; line <= 3; line += 3)
            for (int x = -4; x < 4; ++x) canvas.set(cx + x, cy + line, kWhite);
    } else {
        const auto frame = [&](int left, int top) {
            for (int i = 0; i < 7; ++i) { canvas.set(left + i, top, kWhite); canvas.set(left + i, top + 5, kWhite); }
            for (int i = 0; i < 6; ++i) { canvas.set(left, top + i, kWhite); canvas.set(left + 6, top + i, kWhite); }
        };
        frame(cx - 5, cy - 4);
        frame(cx - 2, cy - 1);
    }
    return canvas;
}

Canvas keycap(int w, int h, const char* name, int sx)
{
    Canvas canvas(w, h);
    const float fw = static_cast<float>(w), fh = static_cast<float>(h);
    canvas.round(0, 0, fw, fh, 4, kOutline);
    canvas.round(1, 1, fw - 2, fh - 2, 3, kShade);
    canvas.round(2, 1.5f, fw - 4, fh - 4.5f, 2.5f, kLight);
    canvas.text(name, fw / 2, (fh - 2) / 2, sx, 2, kOutline);
    return canvas;
}

// Ordem dos 19 glifos da fonte: 0-1 triangulo, 2 quadrado, 3 circulo, 4 X, 5-8 setas, 9 Start, 10 Select,
// 11-14 diagonais, 15 L1, 16 R1, 17 L2, 18 R2. Devolve falso para os que continuam os do jogo.
bool drawGlyph(Style style, int index, Canvas& out)
{
    const int w = out.w, h = out.h;
    const bool xbox = style == Style::Xbox;
    switch (index) {
    case 0: case 1: out = xbox ? xboxFace(w, h, "Y", kYellow) : keycap(w, h, "V", 2); return true;
    case 2: out = xbox ? xboxFace(w, h, "X", kBlue) : keycap(w, h, "Z", 2); return true;
    case 3: out = xbox ? xboxFace(w, h, "B", kRed) : keycap(w, h, "C", 2); return true;
    case 4: out = xbox ? xboxFace(w, h, "A", kGreen) : keycap(w, h, "SPC", 1); return true;
    case 9: out = xbox ? xboxSystem(w, h, true) : keycap(w, h, "ENTER", 1); return true;
    case 10: out = xbox ? xboxSystem(w, h, false) : keycap(w, h, "TAB", 1); return true;
    case 15: out = xbox ? xboxShoulder(w, h, "LB", false) : keycap(w, h, "Q", 2); return true;
    case 16: out = xbox ? xboxShoulder(w, h, "RB", false) : keycap(w, h, "E", 2); return true;
    case 17: out = xbox ? xboxShoulder(w, h, "LT", true) : keycap(w, h, "LSHIFT", 1); return true;
    case 18: out = xbox ? xboxShoulder(w, h, "RT", true) : keycap(w, h, "RSHIFT", 1); return true;
    default: return false;
    }
}

uint32_t read32(const std::vector<uint8_t>& d, size_t at) { uint32_t v; std::memcpy(&v, &d[at], 4); return v; }
uint16_t read16(const std::vector<uint8_t>& d, size_t at) { uint16_t v; std::memcpy(&v, &d[at], 2); return v; }

// Cores novas entram nos indices que o atlas original nao usa; cheia a paleta, vale a mais parecida.
struct Palette {
    uint8_t* rgba;              // 256 entradas, ordem dos indices do arquivo
    std::array<bool, 256> used{};

    uint8_t index(Color c)
    {
        const auto step = [](uint8_t v) { return static_cast<uint8_t>(std::min(255, (v + 8) / 16 * 16)); };
        c = {step(c.r), step(c.g), step(c.b), static_cast<uint8_t>(std::min(128, (c.a + 8) / 16 * 16))};
        int best = 0, bestError = 1 << 30, free = -1;
        for (int i = 0; i < 256; ++i) {
            if (!used[static_cast<size_t>(i)]) { if (free < 0) free = i; continue; }
            const uint8_t* e = rgba + 4 * i;
            const int dr = e[0] - c.r, dg = e[1] - c.g, db = e[2] - c.b, da = e[3] - c.a;
            const int error = (c.a == 0 && e[3] == 0) ? 0 : dr * dr + dg * dg + db * db + 4 * da * da;
            if (error < bestError) { bestError = error; best = i; }
        }
        if (bestError == 0 || free < 0) return static_cast<uint8_t>(best);
        const uint8_t entry[4] = {c.r, c.g, c.b, c.a};
        std::memcpy(rgba + 4 * free, entry, 4);
        used[static_cast<size_t>(free)] = true;
        return static_cast<uint8_t>(free);
    }
};

void writeMarker(uint8_t* atlasPixels, Style style)
{
    std::memcpy(atlasPixels + kMarkerOffset, "DSKBTN", 6);
    atlasPixels[kMarkerOffset + 6] = static_cast<uint8_t>('0' + static_cast<int>(style));
}

} // namespace

bool enabled() { return forcedStyle() != -2; }

Style classifyGamepad(const char* name)
{
    const std::string n = lower(name);
    const auto has = [&n](const char* part) { return n.find(part) != std::string::npos; };
    // "Xbox Wireless Controller" vem antes: "Wireless Controller" sozinho e o nome do DualShock 4 por HID.
    if (has("xbox") || has("xinput") || has("x-box")) return Style::Xbox;
    if (has("playstation") || has("dualshock") || has("dualsense") || has("sony") || has("ps2") || has("ps3") ||
        has("ps4") || has("ps5") || n == "wireless controller")
        return Style::PlayStation;
    return Style::Xbox;
}

Style nextStyle(Style current, const DeviceInput& input)
{
    if (input.padUsed >= 0) return static_cast<Style>(input.padUsed);
    if (input.keyboardUsed) return Style::Keyboard;
    if (input.padConnected >= 0) return static_cast<Style>(input.padConnected);
    if (input.padRemoved) return input.padPresent >= 0 ? static_cast<Style>(input.padPresent) : Style::Keyboard;
    return current;
}

void updateStyle(const DeviceInput& input)
{
    g_style.store(static_cast<int>(nextStyle(static_cast<Style>(g_style.load()), input)));
}

Style currentStyle()
{
    const int forced = forcedStyle();
    return static_cast<Style>(forced >= 0 ? forced : g_style.load());
}

bool prepareFont(std::vector<uint8_t>& font)
{
    constexpr size_t kGlyphs = 19;
    constexpr size_t kTexture = 16 + 4 * kGlyphs;           // cabecalho da textura
    constexpr size_t kPixels = kTexture + 16;
    constexpr size_t kPalette = kPixels + kAtlasBytes;
    constexpr size_t kRects = kPalette + 1024 + 4;
    if (font.size() < kRects + 8 * kGlyphs || read32(font, 4) != kGlyphs || read16(font, kTexture + 4) != kAtlasWidth ||
        read16(font, kTexture + 6) != kAtlasHeight || read16(font, kTexture + 8) != 8 ||
        read32(font, kPalette + 1024) != kGlyphs)
        return false;

    std::vector<uint8_t> patched = font;
    Palette palette{patched.data() + kPalette, {}};
    std::array<std::vector<uint8_t>, 3> atlases;
    atlases.fill(std::vector<uint8_t>(patched.begin() + kPixels, patched.begin() + kPalette));
    for (uint8_t i : atlases[0]) palette.used[i] = true;
    const uint8_t clear = palette.index({});

    for (Style style : {Style::Xbox, Style::Keyboard}) {
        auto& pixels = atlases[static_cast<size_t>(style)];
        for (size_t glyph = 0; glyph < kGlyphs; ++glyph) {
            const size_t at = kRects + 8 * glyph;
            const int x = read16(font, at), y = read16(font, at + 2), w = read16(font, at + 4), h = read16(font, at + 6);
            if (x + w > static_cast<int>(kAtlasWidth) || y + h > static_cast<int>(kAtlasHeight) - 1) return false;
            Canvas canvas(w, h);
            if (!drawGlyph(style, static_cast<int>(glyph), canvas)) continue;
            for (int row = 0; row < h; ++row)
                for (int col = 0; col < w; ++col) {
                    const Color c = canvas.px[static_cast<size_t>(row) * w + col];
                    pixels[static_cast<size_t>(y + row) * kAtlasWidth + x + col] = c.a ? palette.index(c) : clear;
                }
        }
    }
    for (int i = 0; i < 3; ++i) writeMarker(atlases[static_cast<size_t>(i)].data(), static_cast<Style>(i));
    std::copy(atlases[0].begin(), atlases[0].end(), patched.begin() + kPixels);

    std::lock_guard<std::mutex> lock(g_atlasMutex);
    // Os quatro .pre trazem a mesma fonte: os vetores ja publicados nao sao trocados.
    if (!g_ready.load()) {
        g_atlases = std::move(atlases);
        g_ready.store(true);
    }
    font.swap(patched);
    return true;
}

const uint8_t* atlas(Style style)
{
    return g_ready.load() ? g_atlases[static_cast<size_t>(style)].data() : nullptr;
}

int markedStyle(const uint8_t* marker)
{
    if (std::memcmp(marker, "DSKBTN", 6) != 0 || marker[6] < '0' || marker[6] > '2') return -1;
    return marker[6] - '0';
}

} // namespace DisneyIcons
