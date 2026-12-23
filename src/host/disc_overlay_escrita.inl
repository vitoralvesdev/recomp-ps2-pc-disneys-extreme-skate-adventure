// Escritas fora do cp1252 (arabe, japones e chines), incluido por disc_overlay.cpp.
//
// O motor desenha um byte por letra e cada fonte tem no maximo 255 glifos, entao:
//   arabe    -> as formas ligadas (U+FE80..U+FEFC) viram bytes unicos 0x80..0xFF; o texto fica na ordem
//               logica (a quebra de linha do jogo funciona) e e invertido so na hora de desenhar.
//   ja/zh    -> cada caractere vira um par (0x80..0x9F, 0xA0..0xFF). A fonte ganha 96 glifos "vagos"
//               (0xA0..0xFF); antes de cada medida/desenho o texto e convertido para um byte por letra e
//               os vagos recebem as coordenadas dos caracteres daquela linha.
//               Centenas de caracteres nao cabem na VRAM das fontes (limite fixo do jogo), entao o atlas
//               tem so 128 celulas: a letra e copiada para uma delas quando aparece. O jogo reenvia o
//               atlas a VRAM em todo quadro (FUN_00166638), lendo o pacote DMA que fica na RAM.
// As letras sao rasterizadas em tempo de execucao a partir das fontes instaladas no Windows; nada de fonte
// vai para o repositorio (idiomas_glifos.cpp). Evidencia do Ghidra (SFont: FUN_0014e678, FUN_0014ee40, FUN_0014f288) em
// docs/mod-traducao.md.

namespace {

bool isCjk(Script s) { return s == Script::Japanese || s == Script::Chinese; }

Script scriptFor(const std::string& code)
{
    const std::string c = lower(code);
    if (c == "ar") return Script::Arabic;
    if (c == "ja") return Script::Japanese;
    if (c == "zh-cn") return Script::Chinese;
    return Script::Latin;
}

constexpr int kCjkTrails = 96;          // trail 0xA0..0xFF
constexpr int kCjkLeads = 32;           // lead 0x80..0x9F
constexpr int kArabicGlyphs = 128;      // bytes 0x80..0xFF
constexpr uint16_t kMarkerCode = 0x7F;  // glifo que identifica a fonte reconstruida
constexpr uint16_t kMarkerY = 4000;     // coordenada que nenhum atlas real usa
constexpr int kCacheCells = 128;        // ja/zh: celulas do atlas; precisa ser >= kCjkTrails
static_assert(kCacheCells >= kCjkTrails);
constexpr uint32_t kFontPacket = 0x12C;      // SFont: endereco do pacote DMA que sobe o atlas
constexpr uint32_t kFontPacketSize = 0x130;  // SFont: tamanho dele = atlas + paleta + 192 de registros
constexpr uint32_t kPacketPixels = 96;       // registros do GS antes dos pixels

// Entrada da tabela de glifos do SFont: u0, v0, u1, v1 e linha de base, em 12.4.
struct GlyphMetrics { uint16_t u0, v0, u1, v1, base; };
static_assert(sizeof(GlyphMetrics) == 10);

// Cache de letras de uma fonte ja/zh.
struct GlyphCache {
    std::vector<Bitmap> glyphs;  // ja pintadas, indice = Charset
    int atlasW = 0, atlasH = 0;
    int originY = 0, cellW = 0, cellH = 0, columns = 0;
    std::vector<int> cellGlyph;     // -1 = vazia
    std::vector<uint64_t> cellUse;  // ultimo uso, para reaproveitar a mais antiga
    uint64_t clock = 0;
};

struct Charset {
    std::vector<uint32_t> codepoints;  // indice = glifo
    std::unordered_map<uint32_t, int> ids;
    int add(uint32_t cp, int limit)
    {
        if (const auto it = ids.find(cp); it != ids.end()) return it->second;
        if (static_cast<int>(codepoints.size()) >= limit) return -1;
        const int id = static_cast<int>(codepoints.size());
        codepoints.push_back(cp);
        ids.emplace(cp, id);
        return id;
    }
};

std::vector<uint32_t> decodeUtf8(const std::string& in)
{
    std::vector<uint32_t> out;
    for (size_t i = 0; i < in.size();) {
        const uint8_t c = static_cast<uint8_t>(in[i]);
        uint32_t cp = c;
        int extra = 0;
        if ((c & 0xE0) == 0xC0) { cp = c & 0x1F; extra = 1; }
        else if ((c & 0xF0) == 0xE0) { cp = c & 0x0F; extra = 2; }
        else if ((c & 0xF8) == 0xF0) { cp = c & 0x07; extra = 3; }
        else if (c >= 0x80) { cp = '?'; }
        if (i + extra >= in.size()) break;
        for (int k = 1; k <= extra; ++k) cp = (cp << 6) | (static_cast<uint8_t>(in[i + k]) & 0x3F);
        i += 1 + extra;
        out.push_back(cp);
    }
    return out;
}

// Formas de apresentacao: primeira forma (isolada) e quantidade (1, 2 = +final, 4 = +inicial e medial).
struct ArabicLetter { uint16_t code, isolated; uint8_t forms; };
constexpr ArabicLetter kArabicLetters[] = {
    {0x621, 0xFE80, 1}, {0x622, 0xFE81, 2}, {0x623, 0xFE83, 2}, {0x624, 0xFE85, 2}, {0x625, 0xFE87, 2},
    {0x626, 0xFE89, 4}, {0x627, 0xFE8D, 2}, {0x628, 0xFE8F, 4}, {0x629, 0xFE93, 2}, {0x62A, 0xFE95, 4},
    {0x62B, 0xFE99, 4}, {0x62C, 0xFE9D, 4}, {0x62D, 0xFEA1, 4}, {0x62E, 0xFEA5, 4}, {0x62F, 0xFEA9, 2},
    {0x630, 0xFEAB, 2}, {0x631, 0xFEAD, 2}, {0x632, 0xFEAF, 2}, {0x633, 0xFEB1, 4}, {0x634, 0xFEB5, 4},
    {0x635, 0xFEB9, 4}, {0x636, 0xFEBD, 4}, {0x637, 0xFEC1, 4}, {0x638, 0xFEC5, 4}, {0x639, 0xFEC9, 4},
    {0x63A, 0xFECD, 4}, {0x641, 0xFED1, 4}, {0x642, 0xFED5, 4}, {0x643, 0xFED9, 4}, {0x644, 0xFEDD, 4},
    {0x645, 0xFEE1, 4}, {0x646, 0xFEE5, 4}, {0x647, 0xFEE9, 4}, {0x648, 0xFEED, 2}, {0x649, 0xFEEF, 2},
    {0x64A, 0xFEF1, 4}};

const ArabicLetter* arabicLetter(uint32_t cp)
{
    for (const auto& l : kArabicLetters)
        if (l.code == cp) return &l;
    return nullptr;
}

// Troca as letras arabes pelas formas ligadas, mantendo a ordem logica. Sinais vocalicos sao descartados.
std::vector<uint32_t> shapeArabic(const std::vector<uint32_t>& in)
{
    std::vector<uint32_t> text;
    for (uint32_t cp : in)
        if (cp < 0x64B || cp > 0x65F) text.push_back(cp);
    std::vector<uint32_t> out;
    bool joinsNext = false;  // a letra anterior liga com a seguinte
    for (size_t i = 0; i < text.size(); ++i) {
        const ArabicLetter* l = arabicLetter(text[i]);
        if (!l) { out.push_back(text[i]); joinsNext = false; continue; }
        const bool joinPrev = joinsNext && l->forms >= 2;
        if (l->code == 0x644 && i + 1 < text.size()) {  // ligadura lam-alef
            const uint32_t a = text[i + 1];
            const uint32_t lig = a == 0x622 ? 0xFEF5u : a == 0x623 ? 0xFEF7u : a == 0x625 ? 0xFEF9u : a == 0x627 ? 0xFEFBu : 0u;
            if (lig) { out.push_back(lig + (joinPrev ? 1 : 0)); joinsNext = false; ++i; continue; }
        }
        const ArabicLetter* n = i + 1 < text.size() ? arabicLetter(text[i + 1]) : nullptr;
        const bool joinNext = l->forms == 4 && n && n->forms >= 2;
        const uint32_t form = joinPrev && joinNext ? 3 : joinNext ? 2 : joinPrev ? 1 : 0;
        out.push_back(l->isolated + form);
        joinsNext = joinNext;
    }
    return out;
}

// Lados por onde uma forma se liga a vizinha na tela: 1 = direita (letra anterior), 2 = esquerda (seguinte).
int arabicJoins(uint32_t cp)
{
    if (cp >= 0xFEF5 && cp <= 0xFEFC) return (cp - 0xFEF5) & 1;  // lam-alef: isolada ou final
    for (const auto& l : kArabicLetters)
        if (cp >= l.isolated && cp < l.isolated + static_cast<uint32_t>(l.forms)) {
            const uint32_t form = cp - l.isolated;  // 0 isolada, 1 final, 2 inicial, 3 medial
            return (form == 1 || form == 3 ? 1 : 0) | (form >= 2 ? 2 : 0);
        }
    return 0;
}

// Tira o contorno dos lados ligados, para o traco encostar na letra vizinha.
void openJoins(Bitmap& g, int joins)
{
    const int left = joins & 2 ? 1 : 0, right = joins & 1;
    const int width = g.w - left - right;
    if (!(left || right) || width < 1) return;
    std::vector<uint8_t> pix;
    for (int y = 0; y < g.h; ++y) {
        const auto row = g.pix.begin() + static_cast<std::ptrdiff_t>(y) * g.w + left;
        pix.insert(pix.end(), row, row + width);
    }
    g.w = width;
    g.pix.swap(pix);
}

// UTF-8 -> bytes que vao para o QB. Falso se faltar codigo para algum caractere.
bool encodeScript(Script script, const std::string& utf8Text, Charset& set, std::string& out)
{
    std::vector<uint32_t> cps = decodeUtf8(utf8Text);
    if (script == Script::Arabic) cps = shapeArabic(cps);
    out.clear();
    bool ok = true;
    for (uint32_t cp : cps) {
        if (cp < 0x7F) { out += static_cast<char>(cp); continue; }
        if (cp > 0xFFFF) { out += '?'; ok = false; continue; }
        const int id = set.add(cp, isCjk(script) ? kCjkLeads * kCjkTrails : kArabicGlyphs);
        if (id < 0) { out += '?'; ok = false; continue; }
        if (isCjk(script)) {
            out += static_cast<char>(0x80 + id / kCjkTrails);
            out += static_cast<char>(0xA0 + id % kCjkTrails);
        } else {
            out += static_cast<char>(0x80 + id);
        }
    }
    return ok;
}

// ------------------------------------------------------------------ direita para a esquerda
// Reordena uma linha (logica -> visual), com direcao base da direita para a esquerda. Letras arabes sao os
// bytes >= 0x80; letras latinas e numeros continuam da esquerda para a direita. Os codigos do motor
// ("\bX" botao, "\cN" cor) andam inteiros. O resultado nunca e maior que a entrada.
std::string visualLine(const std::string& line)
{
    struct Unit { std::string bytes; int dir; std::string color; };  // dir: 1 = RTL, 2 = LTR, 0 = neutro
    std::vector<Unit> units;
    std::string color;
    for (size_t i = 0; i < line.size();) {
        const uint8_t c = static_cast<uint8_t>(line[i]);
        if (c == '\\' && i + 2 < line.size()) {
            const std::string code = line.substr(i, 3);
            i += 3;
            if (code[1] == 'c' || code[1] == 'C') color = code[2] == '0' ? std::string() : code;
            else units.push_back({code, 0, color});
            continue;
        }
        const int dir = c >= 0x80 ? 1 : std::isalnum(c) || c == '%' ? 2 : 0;
        units.push_back({std::string(1, static_cast<char>(c)), dir, color});
        ++i;
    }
    // neutros entre dois trechos LTR ficam LTR; os demais seguem a direcao base
    for (size_t i = 0; i < units.size();) {
        if (units[i].dir) { ++i; continue; }
        size_t j = i;
        while (j < units.size() && !units[j].dir) ++j;
        const bool ltr = i > 0 && units[i - 1].dir == 2 && j < units.size() && units[j].dir == 2;
        for (; i < j; ++i) units[i].dir = ltr ? 2 : 1;
    }
    for (auto& u : units)
        if (u.dir == 1 && u.bytes.size() == 1) {
            if (u.bytes == "(") u.bytes = ")";
            else if (u.bytes == ")") u.bytes = "(";
        }
    std::reverse(units.begin(), units.end());
    for (size_t i = 0; i < units.size();) {
        if (units[i].dir != 2) { ++i; continue; }
        size_t j = i;
        while (j < units.size() && units[j].dir == 2) ++j;
        std::reverse(units.begin() + static_cast<std::ptrdiff_t>(i), units.begin() + static_cast<std::ptrdiff_t>(j));
        i = j;
    }
    std::string out, plain, current;
    for (const auto& u : units) {
        if (u.color != current) {
            out += u.color.empty() ? std::string("\\c0") : u.color;
            current = u.color;
        }
        out += u.bytes;
        plain += u.bytes;
    }
    if (!current.empty()) out += "\\c0";
    return out.size() <= line.size() ? out : plain;
}

// ------------------------------------------------------------------ fontes
// Ordem CSM1 da CLUT de 8 bits do GS.
int csm(int i)
{
    const int b = i & 0x18;
    return (i & ~0x18) | (b == 8 ? 16 : b == 16 ? 8 : b);
}

// Pinta a cobertura com as cores da propria fonte: miolo claro e contorno escuro de 1 pixel.
class Painter {
public:
    Painter(const uint8_t* palette, const std::vector<Bitmap>& letters) : pal_(palette)
    {
        std::map<int, int> count;
        for (const auto& g : letters)
            for (uint8_t v : g.pix)
                if (v && color(v)[3] >= 64) ++count[v];
        int bestFill = 0, bestEdge = 0;
        for (const auto& [v, n] : count) {
            const uint8_t* c = color(v);
            const int lum = (c[0] * 299 + c[1] * 587 + c[2] * 114) / 1000;
            if (lum >= 96 && n > bestFill) bestFill = n;
            if (lum < 96 && n > bestEdge) { bestEdge = n; std::copy_n(c, 4, edge_); }
        }
        // A letra do jogo e um degrade de cinzas: a cor mais comum e a mais escura. Usa a mais clara entre as
        // que aparecem com pelo menos um quarto da frequencia da principal, senao o texto novo sai mais escuro.
        int bestLum = -1;
        for (const auto& [v, n] : count) {
            const uint8_t* c = color(v);
            const int lum = (c[0] * 299 + c[1] * 587 + c[2] * 114) / 1000;
            if (lum >= 96 && n * 4 >= bestFill && lum > bestLum) { bestLum = lum; std::copy_n(c, 4, fill_); }
        }
    }

    Bitmap paint(const Bitmap& cov)
    {
        Bitmap out;
        out.w = cov.w + 2;
        out.h = cov.h + 2;
        out.base = cov.base + 1;
        out.pix.assign(static_cast<size_t>(out.w) * out.h, 0);
        auto at = [&](int x, int y) {
            return x < 0 || y < 0 || x >= cov.w || y >= cov.h ? 0 : static_cast<int>(cov.pix[static_cast<size_t>(y) * cov.w + x]);
        };
        for (int y = 0; y < out.h; ++y)
            for (int x = 0; x < out.w; ++x) {
                const int c = at(x - 1, y - 1);
                int around = 0;
                for (int dy = -1; dy <= 1; ++dy)
                    for (int dx = -1; dx <= 1; ++dx) around = std::max(around, at(x - 1 + dx, y - 1 + dy));
                if (around < 10) continue;
                out.pix[static_cast<size_t>(y) * out.w + x] = nearest(std::min(c, 64), std::min(around, 64));
            }
        return out;
    }

private:
    const uint8_t* color(int v) const { return pal_ + 4 * csm(v); }

    uint8_t nearest(int c, int around)
    {
        const int key = c * 65 + around;
        if (const auto it = cache_.find(key); it != cache_.end()) return it->second;
        int want[4];
        for (int k = 0; k < 3; ++k) want[k] = (edge_[k] * (64 - c) + fill_[k] * c) / 64;
        want[3] = fill_[3] * around / 64;
        int best = 0;
        long bestDistance = -1;
        for (int v = 1; v < 256; ++v) {
            const uint8_t* p = color(v);
            long d = 0;
            for (int k = 0; k < 4; ++k) d += static_cast<long>(want[k] - p[k]) * (want[k] - p[k]) * (k == 3 ? 3 : 1);
            if (bestDistance < 0 || d < bestDistance) { bestDistance = d; best = v; }
        }
        cache_.emplace(key, static_cast<uint8_t>(best));
        return static_cast<uint8_t>(best);
    }

    const uint8_t* pal_;
    uint8_t fill_[4] = {255, 255, 255, 128};
    uint8_t edge_[4] = {0, 0, 0, 128};
    std::map<int, uint8_t> cache_;
};

// Garante a letra numa celula do atlas, escreve os pixels no pacote que o jogo reenvia a VRAM e devolve em
// `out` as coordenadas dela. Falso se o pacote da fonte nao for o esperado.
bool placeGlyph(uint8_t* ram, uint32_t font, GlyphCache& c, int glyph, GlyphMetrics& out)
{
    if (c.cellGlyph.empty()) return false;
    const uint32_t packet = rd32(ram + font + kFontPacket) & kRamMask;
    const uint32_t size = rd32(ram + font + kFontPacketSize);
    if (size != static_cast<uint32_t>(c.atlasW * c.atlasH) + 0x4C0u || static_cast<uint64_t>(packet) + size > PS2_RAM_SIZE)
        return false;
    size_t cell = std::find(c.cellGlyph.begin(), c.cellGlyph.end(), glyph) - c.cellGlyph.begin();
    if (cell == c.cellGlyph.size())
        cell = std::min_element(c.cellUse.begin(), c.cellUse.end()) - c.cellUse.begin();
    c.cellGlyph[cell] = glyph;
    c.cellUse[cell] = ++c.clock;

    const Bitmap& g = c.glyphs[glyph];
    const int x = 1 + static_cast<int>(cell) % c.columns * c.cellW;
    const int y = c.originY + static_cast<int>(cell) / c.columns * c.cellH;
    uint8_t* pixels = ram + packet + kPacketPixels;
    // copia sempre: ao trocar de fase o jogo recarrega a fonte com as celulas vazias
    for (int row = 0; row < c.cellH - 1; ++row) {
        uint8_t* to = pixels + static_cast<size_t>(y + row) * c.atlasW + x;
        std::memset(to, 0, c.cellW - 1);
        if (row < g.h) std::memcpy(to, &g.pix[static_cast<size_t>(row) * g.w], g.w);
    }
    const int u0 = x * 16 + 8, v0 = y * 16 + 8;
    out = {static_cast<uint16_t>(u0), static_cast<uint16_t>(v0), static_cast<uint16_t>(u0 + g.w * 16),
           static_cast<uint16_t>(v0 + g.h * 16), static_cast<uint16_t>(g.base * 16)};
    return true;
}

// Reconstroi uma fonte de texto: mantem o ASCII e os simbolos especiais, remove o Latin-1 e acrescenta as
// letras de `set`. Para ja/zh as letras ficam em `cache` e a fonte e marcada com `fontId`.
bool buildScriptFont(std::vector<uint8_t>& font, Script script, const Charset& set, int fontId, GlyphCache& cache)
{
    if (font.size() < 16) return false;
    const uint32_t n = rd32(&font[4]);
    const size_t p = 16 + 4ull * n;
    if (p + 16 > font.size()) return false;
    const uint16_t w = rd16(&font[p + 4]), h = rd16(&font[p + 6]), bpp = rd16(&font[p + 8]);
    if (bpp != 8) return false;
    const size_t pix = p + 16, pal = pix + static_cast<size_t>(w) * h, rectCount = pal + 1024;
    if (rectCount + 4 + 8ull * n > font.size() || rd32(&font[rectCount]) != n) return false;

    struct Entry { uint16_t code; Bitmap bitmap; };
    std::vector<Entry> kept;
    std::vector<Bitmap> letters;
    int capHeight = 0;
    for (uint32_t i = 0; i < n; ++i) {
        const uint16_t code = rd16(&font[16 + 4 * i + 2]);
        if (code >= kMarkerCode && code < 0x8000) continue;
        const size_t rp = rectCount + 4 + 8ull * i;
        const int x = rd16(&font[rp]), y = rd16(&font[rp + 2]), gw = rd16(&font[rp + 4]), gh = rd16(&font[rp + 6]);
        if (x + gw > w || y + gh > h) return false;
        Entry e{code, {}};
        e.bitmap.w = gw;
        e.bitmap.h = gh;
        e.bitmap.base = static_cast<int16_t>(rd16(&font[16 + 4 * i]));
        for (int row = 0; row < gh; ++row) {
            const uint8_t* from = &font[pix + static_cast<size_t>(y + row) * w + x];
            e.bitmap.pix.insert(e.bitmap.pix.end(), from, from + gw);
        }
        if (code >= 'A' && code <= 'Z') letters.push_back(e.bitmap);
        if (code == 'H') capHeight = gh;
        kept.push_back(std::move(e));
    }
    if (letters.empty()) return false;
    if (!capHeight) capHeight = letters.front().h;

    // tamanho das letras novas: acompanha a maiuscula da fonte, com teto para o atlas caber na VRAM
    const int emStart = script == Script::Chinese ? std::clamp(capHeight - 2, 13, 14)
                      : script == Script::Japanese ? std::clamp(capHeight - 1, 14, 15)
                                                   : std::clamp(capHeight + 2, 16, 20);
    const int emMin = std::min(emStart, 9);
    const int fontBase = static_cast<int>(rd32(&font[12]));
    Painter painter(&font[pal], letters);
    struct Slot { const Bitmap* bitmap; int x, y; };
    std::vector<Bitmap> extra;
    std::vector<Slot> slots;
    int bottom = 0, height = 0;
    cache = {};
    // A area de texturas permanentes da VRAM e fixa e o botao do controle e a moldura do HUD vem depois das
    // fontes: um atlas maior que o original empurra o resto para fora e eles somem. Por isso a letra encolhe
    // ate o atlas caber na altura que a fonte tinha no disco (ou ate o minimo legivel).
    for (int em = emStart;; --em) {
        extra.clear();
        slots.clear();
        cache = {};
        int missing = 0;
        for (Bitmap& coverage : rasterizeGlyphs(script, em, set.codepoints)) {
            if (!coverage.w) {
                ++missing;
                coverage = Bitmap{1, 1, 1, {0}};
            }
            Bitmap g = painter.paint(coverage);
            g.base = std::min(g.base, fontBase + 2);
            if (script == Script::Arabic) openJoins(g, arabicJoins(set.codepoints[extra.size()]));
            extra.push_back(std::move(g));
        }
        if (missing) logf("%d caractere(s) sem desenho nas fontes do Windows", missing);

        // empacota em prateleiras, das mais altas para as mais baixas, com 1 pixel de margem
        for (const auto& e : kept) slots.push_back({&e.bitmap, 0, 0});
        if (!isCjk(script))
            for (const auto& g : extra) slots.push_back({&g, 0, 0});
        std::vector<size_t> order(slots.size());
        for (size_t i = 0; i < order.size(); ++i) order[i] = i;
        std::stable_sort(order.begin(), order.end(),
                         [&](size_t a, size_t b) { return slots[a].bitmap->h > slots[b].bitmap->h; });
        int x = 1, y = 1, shelf = 0;
        for (size_t i : order) {
            Slot& s = slots[i];
            if (s.bitmap->w + 2 > w) return false;
            if (x + s.bitmap->w + 1 > w) { x = 1; y += shelf + 1; shelf = 0; }
            s.x = x;
            s.y = y;
            x += s.bitmap->w + 1;
            shelf = std::max(shelf, s.bitmap->h);
        }
        bottom = y + shelf + 1;
        if (isCjk(script)) {
            // as celulas ficam abaixo do ASCII, vazias ate uma letra ser usada
            for (const auto& g : extra) {
                cache.cellW = std::max(cache.cellW, g.w + 1);
                cache.cellH = std::max(cache.cellH, g.h + 1);
            }
            if (extra.empty() || cache.cellW >= w) return false;
            cache.columns = (w - 1) / cache.cellW;
            const int rows = (std::min(static_cast<int>(extra.size()), kCacheCells) + cache.columns - 1) / cache.columns;
            cache.originY = bottom;
            cache.cellGlyph.assign(static_cast<size_t>(rows) * cache.columns, -1);
            cache.cellUse.assign(cache.cellGlyph.size(), 0);
            bottom += rows * cache.cellH;
        }
        // O GS enderecha a textura por potencia de dois (TEX0): todas as fontes do disco tem 64, 128, 256 ou 512 linhas.
        // Com 192 ou 288 linhas as letras do fim do atlas saem trocadas (o "=" e o "z" apareciam quebrados).
        height = 64;
        while (height < bottom) height *= 2;
        if (height <= h || em <= emMin) break;
    }
    if (height > h) logf("fonte maior que o original (%d contra %d linhas): a VRAM pode faltar", height, static_cast<int>(h));
    if (height > 1024) { logf("fonte nao cabe no atlas (%d linhas)", height); return false; }
    std::vector<uint8_t> atlas(static_cast<size_t>(w) * height, 0);
    for (const auto& s : slots)
        for (int row = 0; row < s.bitmap->h; ++row)
            std::copy_n(&s.bitmap->pix[static_cast<size_t>(row) * s.bitmap->w], s.bitmap->w,
                        &atlas[static_cast<size_t>(s.y + row) * w + s.x]);

    struct Char { int base; uint16_t code, x, y, w, h; };
    std::vector<Char> chars;
    auto put = [&](uint16_t code, const Slot& s) {
        chars.push_back({s.bitmap->base, code, static_cast<uint16_t>(s.x), static_cast<uint16_t>(s.y),
                         static_cast<uint16_t>(s.bitmap->w), static_cast<uint16_t>(s.bitmap->h)});
    };
    for (size_t i = 0; i < kept.size(); ++i) put(kept[i].code, slots[i]);
    if (isCjk(script)) {
        chars.push_back({0, kMarkerCode, static_cast<uint16_t>(fontId), kMarkerY, 0, 0});
        for (int k = 0; k < kCjkTrails; ++k) chars.push_back({0, static_cast<uint16_t>(0xA0 + k), 0, 0, 1, 1});
    } else {
        for (size_t i = 0; i < extra.size(); ++i) put(static_cast<uint16_t>(0x80 + i), slots[kept.size() + i]);
    }
    if (chars.size() > 255) { logf("fonte com glifos demais (%zu)", chars.size()); return false; }

    std::vector<uint8_t> out;
    wr32(out, 0);
    wr32(out, static_cast<uint32_t>(chars.size()));
    out.insert(out.end(), font.begin() + 8, font.begin() + 16);
    for (const auto& c : chars) { wr16(out, static_cast<uint16_t>(c.base)); wr16(out, c.code); }
    const uint32_t texSize = 16u + static_cast<uint32_t>(atlas.size()) + 1024u + 4u + 8u * static_cast<uint32_t>(chars.size());
    wr32(out, texSize); wr16(out, w); wr16(out, static_cast<uint16_t>(height)); wr16(out, bpp);
    out.insert(out.end(), font.begin() + p + 10, font.begin() + p + 16);
    out.insert(out.end(), atlas.begin(), atlas.end());
    out.insert(out.end(), font.begin() + pal, font.begin() + pal + 1024);
    wr32(out, static_cast<uint32_t>(chars.size()));
    for (const auto& c : chars) { wr16(out, c.x); wr16(out, c.y); wr16(out, c.w); wr16(out, c.h); }
    put32(out.data(), static_cast<uint32_t>(out.size()));
    logf("fonte reconstruida: %zu letras novas, atlas %ux%d", extra.size(), static_cast<unsigned>(w), height);
    if (isCjk(script)) {
        cache.atlasW = w;
        cache.atlasH = height;
        cache.glyphs = std::move(extra);
    }
    font.swap(out);
    return true;
}

} // namespace
