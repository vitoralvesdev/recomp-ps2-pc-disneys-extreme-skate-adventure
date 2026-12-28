// macOS counterpart of the GDI rasterizer in src/host/idiomas_glifos.cpp: Arabic, Japanese and Chinese
// letters drawn with the system fonts through Core Text.
#include "../../host/idiomas_glifos.h"

#include <CoreGraphics/CoreGraphics.h>
#include <CoreText/CoreText.h>

#include <cmath>

namespace DisneyMods {
namespace {

bool renderWith(CTFontRef font, uint32_t cp, Bitmap& out)
{
    if (cp > 0xFFFF) return false;
    const UniChar ch = static_cast<UniChar>(cp);
    CGGlyph glyph = 0;
    if (!CTFontGetGlyphsForCharacters(font, &ch, &glyph, 1) || glyph == 0) return false;
    CGRect box{};
    CTFontGetBoundingRectsForGlyphs(font, kCTFontOrientationHorizontal, &glyph, &box, 1);
    const int left = static_cast<int>(std::floor(box.origin.x)), bottom = static_cast<int>(std::floor(box.origin.y));
    const int w = static_cast<int>(std::ceil(box.origin.x + box.size.width)) - left;
    const int top = static_cast<int>(std::ceil(box.origin.y + box.size.height));
    const int h = top - bottom;
    if (w <= 0 || h <= 0 || w > 1024 || h > 1024) return false;

    std::vector<uint8_t> gray(static_cast<size_t>(w) * h, 0);
    CGColorSpaceRef space = CGColorSpaceCreateDeviceGray();
    CGContextRef context = CGBitmapContextCreate(gray.data(), w, h, 8, w, space, kCGImageAlphaNone);
    CGColorSpaceRelease(space);
    if (!context) return false;
    CGContextSetGrayFillColor(context, 1.0, 1.0);
    const CGPoint origin = CGPointMake(-left, -bottom);
    CTFontDrawGlyphs(font, &glyph, &origin, 1, context);
    CGContextRelease(context);

    out.w = w;
    out.h = h;
    out.base = top;
    out.pix.resize(gray.size());
    for (size_t i = 0; i < gray.size(); ++i)
        out.pix[i] = static_cast<uint8_t>((gray[i] * 64 + 127) / 255); // GGO_GRAY8 range: 0..64
    return true;
}

} // namespace

std::vector<Bitmap> rasterizeGlyphs(Script script, int em, const std::vector<uint32_t>& codepoints)
{
    std::vector<Bitmap> out(codepoints.size());
    static const CFStringRef arabic[] = {CFSTR("GeezaPro"), CFSTR("Arial"), CFSTR("Tahoma")};
    static const CFStringRef japanese[] = {CFSTR("HiraginoSans-W6"), CFSTR("HiraKakuProN-W6"), CFSTR("PingFangSC-Semibold")};
    static const CFStringRef chinese[] = {CFSTR("PingFangSC-Medium"), CFSTR("HiraginoSansGB-W3"), CFSTR("STHeitiSC-Medium")};
    const CFStringRef* faces = script == Script::Arabic ? arabic : script == Script::Japanese ? japanese : chinese;
    CTFontRef fonts[3] = {};
    for (int i = 0; i < 3; ++i)
        fonts[i] = CTFontCreateWithName(faces[i], em, nullptr);
    for (size_t k = 0; k < codepoints.size(); ++k)
        for (CTFontRef font : fonts)
            if (font && renderWith(font, codepoints[k], out[k])) break;
    for (CTFontRef font : fonts)
        if (font) CFRelease(font);
    return out;
}

} // namespace DisneyMods
