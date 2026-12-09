// Overlay das notificacoes do RetroAchievements - veja src/host/retroachievements.h.
//
// So raylib aqui: a parte com <windows.h>/WinHTTP fica em retroachievements.cpp.
#include "retroachievements.h"

#include <raylib.h>

#include <algorithm>
#include <cstdlib>
#include <deque>
#include <string>
#include <vector>

namespace DisneyCheevos {
namespace {

struct ActiveNotification
{
    Notification note;
    double startedAt = -1.0; // GetTime() quando entrou na tela; -1 enquanto espera na fila
};

std::deque<ActiveNotification> g_active;
Font g_font{};
bool g_fontTried = false;
bool g_fontLoaded = false;

constexpr size_t kMaxVisible = 3u;
constexpr float kFadeSeconds = 0.35f;

const Font& overlayFont()
{
    if (!g_fontTried)
    {
        g_fontTried = true;
        // Latin-1 inteiro para os acentos das mensagens em portugues; outros caracteres
        // (ex.: titulos em japones) caem no glifo '?' da fonte.
        std::vector<int> codepoints;
        for (int cp = 32; cp < 256; ++cp)
            if (cp < 127 || cp >= 160)
                codepoints.push_back(cp);
        std::string path;
        if (const char* windir = std::getenv("WINDIR"))
            path = std::string(windir) + "\\Fonts\\segoeui.ttf";
        if (!path.empty() && FileExists(path.c_str()))
        {
            g_font = LoadFontEx(path.c_str(), 40, codepoints.data(), static_cast<int>(codepoints.size()));
            g_fontLoaded = g_font.texture.id != 0;
            if (g_fontLoaded)
                SetTextureFilter(g_font.texture, TEXTURE_FILTER_BILINEAR);
        }
        if (!g_fontLoaded)
            g_font = GetFontDefault();
    }
    return g_font;
}

// Corta o texto com "..." para caber na largura do cartao.
std::string fitText(const Font& font, const std::string& text, float size, float maxWidth)
{
    if (MeasureTextEx(font, text.c_str(), size, 1.0f).x <= maxWidth)
        return text;
    std::string cut = text;
    while (!cut.empty())
    {
        // Remove um codepoint UTF-8 inteiro por vez.
        size_t pos = cut.size() - 1;
        while (pos > 0 && (static_cast<unsigned char>(cut[pos]) & 0xC0u) == 0x80u)
            --pos;
        cut.erase(pos);
        const std::string candidate = cut + "...";
        if (MeasureTextEx(font, candidate.c_str(), size, 1.0f).x <= maxWidth)
            return candidate;
    }
    return "...";
}

} // namespace

void drawOverlay(int screenWidth, int screenHeight)
{
    for (Notification& note : drainNotifications())
        g_active.push_back(ActiveNotification{std::move(note), -1.0});
    if (g_active.empty() || screenWidth <= 0 || screenHeight <= 0)
        return;

    const double now = GetTime();
    g_active.erase(std::remove_if(g_active.begin(), g_active.end(),
                                  [now](const ActiveNotification& item)
                                  { return item.startedAt >= 0.0 && now - item.startedAt > item.note.seconds; }),
                   g_active.end());

    const Font& font = overlayFont();
    const float scale = std::clamp(static_cast<float>(screenHeight) / 720.0f, 0.6f, 2.0f);
    const float titleSize = 22.0f * scale;
    const float detailSize = 17.0f * scale;
    const float padding = 12.0f * scale;
    const float cardWidth = std::min(460.0f * scale, static_cast<float>(screenWidth) - 2.0f * padding);
    const float textWidth = cardWidth - 2.0f * padding - 6.0f * scale;
    float y = padding;

    size_t shown = 0;
    for (ActiveNotification& item : g_active)
    {
        if (shown++ >= kMaxVisible)
            break;
        if (item.startedAt < 0.0)
            item.startedAt = now;
        const float age = static_cast<float>(now - item.startedAt);
        const float remaining = item.note.seconds - age;
        const float alpha = std::clamp(std::min(age, remaining) / kFadeSeconds, 0.0f, 1.0f);

        const bool hasDetail = !item.note.detail.empty();
        const float cardHeight = padding * 2.0f + titleSize + (hasDetail ? detailSize + 4.0f * scale : 0.0f);
        const float x = static_cast<float>(screenWidth) - cardWidth - padding;
        const Rectangle card{x, y, cardWidth, cardHeight};
        DrawRectangleRounded(card, 0.18f, 8, Fade(Color{16, 18, 24, 255}, 0.88f * alpha));
        DrawRectangle(static_cast<int>(x), static_cast<int>(y + 4.0f * scale), static_cast<int>(4.0f * scale),
                      static_cast<int>(cardHeight - 8.0f * scale), Fade(Color{255, 196, 0, 255}, alpha));

        const float textX = x + padding + 6.0f * scale;
        DrawTextEx(font, fitText(font, item.note.title, titleSize, textWidth).c_str(),
                   Vector2{textX, y + padding}, titleSize, 1.0f, Fade(Color{255, 214, 64, 255}, alpha));
        if (hasDetail)
            DrawTextEx(font, fitText(font, item.note.detail, detailSize, textWidth).c_str(),
                       Vector2{textX, y + padding + titleSize + 4.0f * scale}, detailSize, 1.0f,
                       Fade(RAYWHITE, alpha));
        y += cardHeight + 8.0f * scale;
    }
}

} // namespace DisneyCheevos
