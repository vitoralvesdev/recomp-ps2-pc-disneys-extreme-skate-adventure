// Rasterizacao pela GDI - veja idiomas_glifos.h.
#include "idiomas_glifos.h"

#include <algorithm>

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#pragma comment(lib, "gdi32.lib")
#endif

namespace DisneyMods {

#if defined(_WIN32)
namespace {

bool renderWith(HDC dc, uint32_t cp, Bitmap& out)
{
    const wchar_t ch = static_cast<wchar_t>(cp);
    WORD index = 0xFFFF;
    if (GetGlyphIndicesW(dc, &ch, 1, &index, GGI_MARK_NONEXISTING_GLYPHS) == GDI_ERROR || index == 0xFFFF) return false;
    GLYPHMETRICS gm{};
    const MAT2 identity = {{0, 1}, {0, 0}, {0, 0}, {0, 1}};
    const DWORD size = GetGlyphOutlineW(dc, cp, GGO_GRAY8_BITMAP, &gm, 0, nullptr, &identity);
    if (size == GDI_ERROR || size == 0) return false;
    std::vector<uint8_t> buffer(size);
    if (GetGlyphOutlineW(dc, cp, GGO_GRAY8_BITMAP, &gm, size, buffer.data(), &identity) == GDI_ERROR) return false;
    const int w = static_cast<int>(gm.gmBlackBoxX), h = static_cast<int>(gm.gmBlackBoxY);
    const size_t pitch = (static_cast<size_t>(w) + 3) & ~size_t(3);
    if (pitch * h > buffer.size()) return false;
    out.w = w;
    out.h = h;
    out.base = static_cast<int>(gm.gmptGlyphOrigin.y);
    out.pix.assign(static_cast<size_t>(w) * h, 0);
    for (int y = 0; y < h; ++y)
        std::copy_n(&buffer[y * pitch], w, &out.pix[static_cast<size_t>(y) * w]);
    return true;
}

} // namespace

std::vector<Bitmap> rasterizeGlyphs(Script script, int em, const std::vector<uint32_t>& codepoints)
{
    std::vector<Bitmap> out(codepoints.size());
    const HDC dc = CreateCompatibleDC(nullptr);
    if (!dc) return out;
    static const wchar_t* const arabic[] = {L"Tahoma", L"Arial", L"Segoe UI"};
    static const wchar_t* const japanese[] = {L"Yu Gothic", L"MS Gothic", L"Meiryo"};
    static const wchar_t* const chinese[] = {L"Microsoft YaHei", L"SimHei", L"SimSun"};
    const wchar_t* const* faces = script == Script::Arabic ? arabic : script == Script::Japanese ? japanese : chinese;
    HFONT fonts[3] = {};
    for (int i = 0; i < 3; ++i)
        fonts[i] = CreateFontW(-em, 0, 0, 0, script == Script::Chinese ? FW_MEDIUM : script == Script::Arabic ? FW_NORMAL : FW_BOLD, FALSE, FALSE, FALSE,
                               DEFAULT_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY,
                               DEFAULT_PITCH, faces[i]);
    for (size_t k = 0; k < codepoints.size(); ++k)
        for (HFONT font : fonts) {
            if (!font) continue;
            const HGDIOBJ old = SelectObject(dc, font);
            const bool ok = renderWith(dc, codepoints[k], out[k]);
            SelectObject(dc, old);
            if (ok) break;
        }
    DeleteDC(dc);
    for (HFONT font : fonts)
        if (font) DeleteObject(font);
    return out;
}
#elif !defined(__APPLE__) // macOS: src/platform/macos/glyphs.cpp
std::vector<Bitmap> rasterizeGlyphs(Script, int, const std::vector<uint32_t>& codepoints)
{
    return std::vector<Bitmap>(codepoints.size());
}
#endif

} // namespace DisneyMods
