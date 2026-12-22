// Idiomas do jogo - veja src/host/mod_idiomas.h e docs/mod-traducao.md.
#include "mod_idiomas.h"
#include "idiomas_glifos.h"

#include "ps2_runtime.h"

#include <algorithm>
#include <atomic>
#include <cctype>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <memory>
#include <mutex>
#include <sstream>
#include <unordered_map>

namespace DisneyMods {
namespace {

namespace fs = std::filesystem;

// Inicio da area virtual do SKATE4.WAD: 3,5 GiB, acima de qualquer LBN que o runtime atribua
// aos arquivos do disco (pseudo-LBN a partir de 0x100000 e ISO de ~3,2 GB).
constexpr uint32_t kVirtualBase = 0xE0000000u;
constexpr uint32_t kSector = 2048u;
constexpr uint32_t kRamMask = 0x01FFFFFFu;

void logf(const char* fmt, ...)
{
    std::va_list args;
    va_start(args, fmt);
    std::fputs("[idiomas] ", stderr);
    std::vfprintf(stderr, fmt, args);
    std::fputc('\n', stderr);
    std::fflush(stderr);
    va_end(args);
}

std::string utf8(const fs::path& p)
{
    const auto u = p.u8string();
    return std::string(u.begin(), u.end());
}

fs::path fromUtf8(const std::string& s)
{
    return fs::path(std::u8string(s.begin(), s.end()));
}

std::string lower(std::string s)
{
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

std::string readGuestString(const uint8_t* ram, uint32_t addr, size_t maxLen = 256)
{
    std::string out;
    for (uint32_t i = addr & kRamMask; i < PS2_RAM_SIZE && out.size() < maxLen && ram[i]; ++i)
        out.push_back(static_cast<char>(ram[i]));
    return out;
}

uint32_t rd32(const uint8_t* p) { uint32_t v; std::memcpy(&v, p, 4); return v; }
uint16_t rd16(const uint8_t* p) { uint16_t v; std::memcpy(&v, p, 2); return v; }
void wr32(std::vector<uint8_t>& v, uint32_t x) { const auto* p = reinterpret_cast<const uint8_t*>(&x); v.insert(v.end(), p, p + 4); }
void wr16(std::vector<uint8_t>& v, uint16_t x) { const auto* p = reinterpret_cast<const uint8_t*>(&x); v.insert(v.end(), p, p + 2); }
void put32(uint8_t* p, uint32_t x) { std::memcpy(p, &x, 4); }

uint64_t fnv64(const std::vector<uint8_t>& data)
{
    uint64_t h = 0xCBF29CE484222325ull;
    for (uint8_t c : data) { h ^= c; h *= 0x100000001B3ull; }
    return h;
}

bool readFile(const fs::path& p, std::vector<uint8_t>& out)
{
    std::ifstream f(p, std::ios::binary);
    if (!f) return false;
    out.assign(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
    return true;
}

bool readRange(const fs::path& p, uint64_t off, uint32_t size, std::vector<uint8_t>& out)
{
    std::ifstream f(p, std::ios::binary);
    if (!f) return false;
    f.seekg(static_cast<std::streamoff>(off));
    out.resize(size);
    f.read(reinterpret_cast<char*>(out.data()), size);
    return static_cast<uint32_t>(f.gcount()) == size;
}

// Le so os cabecalhos das entradas do PRE (pulando os dados) para saber se ha algum .qb.
bool preHasQb(const fs::path& p, uint64_t off, uint32_t size)
{
    std::ifstream f(p, std::ios::binary);
    if (!f) return false;
    uint8_t hdr[12];
    f.seekg(static_cast<std::streamoff>(off));
    if (!f.read(reinterpret_cast<char*>(hdr), 12)) return false;
    const uint32_t count = rd32(hdr + 8);
    uint64_t pos = 12;
    for (uint32_t k = 0; k < count && pos + 12 <= size; ++k) {
        uint8_t eh[12];
        f.seekg(static_cast<std::streamoff>(off + pos));
        if (!f.read(reinterpret_cast<char*>(eh), 12)) return false;
        const uint32_t dsz = rd32(eh), csz = rd32(eh + 4), nlen = rd32(eh + 8);
        if (nlen == 0 || nlen > 1024 || pos + 12 + nlen > size) return false;
        std::string name(nlen, '\0');
        if (!f.read(name.data(), nlen)) return false;
        name.resize(strnlen(name.c_str(), nlen));
        const std::string low = lower(name);
        if (low.size() >= 3 && low.compare(low.size() - 3, 3, ".qb") == 0) return true;
        pos = (pos + 12 + nlen + (csz ? csz : dsz) + 3) & ~uint64_t(3);
    }
    return false;
}

// ------------------------------------------------------------------ PRE
struct PreEntry {
    std::vector<uint8_t> nameField;  // nome com o preenchimento original
    std::string name;
    uint32_t dsz = 0, csz = 0;
    std::vector<uint8_t> blob;       // bytes como estao no arquivo
    std::vector<uint8_t> data;       // descomprimido (so quando necessario)
    bool modified = false;
};

struct Pre {
    uint16_t version = 2, magic = 0xABCD;
    std::vector<PreEntry> entries;
};

bool parsePre(const std::vector<uint8_t>& d, Pre& pre)
{
    if (d.size() < 12) return false;
    pre.version = rd16(&d[4]);
    pre.magic = rd16(&d[6]);
    const uint32_t count = rd32(&d[8]);
    size_t p = 12;
    for (uint32_t k = 0; k < count; ++k) {
        if (p + 12 > d.size()) return false;
        PreEntry e;
        e.dsz = rd32(&d[p]); e.csz = rd32(&d[p + 4]);
        const uint32_t nlen = rd32(&d[p + 8]);
        p += 12;
        const uint32_t stored = e.csz ? e.csz : e.dsz;
        if (p + nlen + stored > d.size()) return false;
        e.nameField.assign(d.begin() + p, d.begin() + p + nlen);
        e.name = std::string(reinterpret_cast<const char*>(e.nameField.data()), strnlen(reinterpret_cast<const char*>(e.nameField.data()), nlen));
        p += nlen;
        e.blob.assign(d.begin() + p, d.begin() + p + stored);
        p = (p + stored + 3) & ~size_t(3);
        pre.entries.push_back(std::move(e));
    }
    return true;
}

bool loadData(PreEntry& e)
{
    if (!e.data.empty() || e.dsz == 0) return true;
    e.data = e.csz ? detail::lzssDecode(e.blob.data(), e.blob.size(), e.dsz) : e.blob;
    return e.data.size() == e.dsz;
}

std::vector<uint8_t> buildPre(Pre& pre)
{
    std::vector<uint8_t> out;
    wr32(out, 0); wr16(out, pre.version); wr16(out, pre.magic);
    wr32(out, static_cast<uint32_t>(pre.entries.size()));
    for (auto& e : pre.entries) {
        if (e.modified) {
            std::vector<uint8_t> packed = detail::lzssEncode(e.data);
            const bool useful = packed.size() < e.data.size() &&
                                detail::lzssDecode(packed.data(), packed.size(), e.data.size()) == e.data;
            e.dsz = static_cast<uint32_t>(e.data.size());
            e.csz = useful ? static_cast<uint32_t>(packed.size()) : 0u;
            e.blob = useful ? std::move(packed) : e.data;
        }
        wr32(out, e.dsz); wr32(out, e.csz); wr32(out, static_cast<uint32_t>(e.nameField.size()));
        out.insert(out.end(), e.nameField.begin(), e.nameField.end());
        out.insert(out.end(), e.blob.begin(), e.blob.end());
        while (out.size() & 3u) out.push_back(0);
    }
    put32(out.data(), static_cast<uint32_t>(out.size()));
    return out;
}

// ------------------------------------------------------------------ QB
struct QbToken { uint32_t start, end; uint8_t type; };

bool tokenizeQb(const std::vector<uint8_t>& d, std::vector<QbToken>& toks)
{
    size_t p = 0;
    while (p < d.size()) {
        const uint8_t t = d[p];
        const uint32_t s = static_cast<uint32_t>(p);
        ++p;
        switch (t) {
        case 0x1B: case 0x1C: { if (p + 4 > d.size()) return false; p += 4 + rd32(&d[p]); break; }
        case 0x2B: { if (p + 4 > d.size()) return false; p += 4; while (p < d.size() && d[p]) ++p; ++p; break; }
        case 0x2F: case 0x37: case 0x40: case 0x41: { if (p + 4 > d.size()) return false; p += 4 + 4ull * rd32(&d[p]); break; }
        case 0x02: case 0x16: case 0x17: case 0x18: case 0x19: case 0x1A: case 0x2E: p += 4; break;
        case 0x1E: p += 12; break;
        case 0x1F: p += 8; break;
        default:
            if (t <= 0x15 || (t >= 0x20 && t <= 0x2A) || t == 0x2C || t == 0x2D || (t >= 0x30 && t <= 0x36) ||
                (t >= 0x38 && t <= 0x3F) || t == 0x42)
                break;
            return false;
        }
        if (p > d.size()) return false;
        toks.push_back({s, static_cast<uint32_t>(p), t});
        if (t == 0x00) break;
    }
    return true;
}

struct Translations {
    std::unordered_map<std::string, std::string> global;
    std::unordered_map<std::string, std::string> perFile;  // "arquivo\0original"
};

// Reescreve as strings 0x1B e 0x1C (string local, usada pelos menus de strings.qb) traduzidas e recalcula os saltos relativos (0x2E e Random).
bool translateQb(const std::string& file, std::vector<uint8_t>& data, const Translations& tr, int& replaced)
{
    std::vector<QbToken> toks;
    if (!tokenizeQb(data, toks)) { logf("QB nao reconhecido: %s", file.c_str()); return false; }
    const std::string fileKey = lower(file) + '\0';
    std::vector<uint8_t> out;
    out.reserve(data.size() + data.size() / 4);
    std::unordered_map<uint32_t, uint32_t> newPos;
    newPos.reserve(toks.size() + 1);
    struct Fix { uint32_t newStart, oldStart; uint8_t type; };
    std::vector<Fix> fixes;
    int count = 0;
    for (const auto& tk : toks) {
        newPos[tk.start] = static_cast<uint32_t>(out.size());
        if (tk.type == 0x1B || tk.type == 0x1C) {
            std::string original(reinterpret_cast<const char*>(&data[tk.start + 5]), tk.end - tk.start - 6);
            const std::string* repl = nullptr;
            auto it = tr.perFile.find(fileKey + original);
            if (it != tr.perFile.end()) repl = &it->second;
            else if (auto g = tr.global.find(original); g != tr.global.end()) repl = &g->second;
            if (repl) {
                out.push_back(tk.type);
                wr32(out, static_cast<uint32_t>(repl->size() + 1));
                out.insert(out.end(), repl->begin(), repl->end());
                out.push_back(0);
                ++count;
                continue;
            }
        }
        if (tk.type == 0x2E || tk.type == 0x2F || tk.type == 0x37 || tk.type == 0x40 || tk.type == 0x41)
            fixes.push_back({static_cast<uint32_t>(out.size()), tk.start, tk.type});
        out.insert(out.end(), data.begin() + tk.start, data.begin() + tk.end);
    }
    newPos[toks.empty() ? 0u : toks.back().end] = static_cast<uint32_t>(out.size());
    if (!count) return true;
    // trecho final depois do token 0x00 (se houver) e copiado como esta
    if (!toks.empty() && toks.back().end < data.size())
        out.insert(out.end(), data.begin() + toks.back().end, data.end());
    auto remap = [&](uint32_t oldTarget, uint32_t& newTarget) {
        auto it = newPos.find(oldTarget);
        if (it == newPos.end()) return false;
        newTarget = it->second;
        return true;
    };
    for (const auto& fx : fixes) {
        if (fx.type == 0x2E) {
            const uint32_t oldEnd = fx.oldStart + 5, newEnd = fx.newStart + 5;
            uint32_t target = 0;
            if (!remap(oldEnd + rd32(&data[fx.oldStart + 1]), target)) { logf("salto sem destino em %s", file.c_str()); return false; }
            put32(&out[fx.newStart + 1], target - newEnd);
        } else {
            const uint32_t n = rd32(&data[fx.oldStart + 1]);
            for (uint32_t k = 0; k < n; ++k) {
                const uint32_t field = 5 + 4 * k;
                uint32_t target = 0;
                if (!remap(fx.oldStart + field + 4 + rd32(&data[fx.oldStart + field]), target)) {
                    logf("Random sem destino em %s", file.c_str());
                    return false;
                }
                put32(&out[fx.newStart + field], target - (fx.newStart + field + 4));
            }
        }
    }
    data.swap(out);
    replaced += count;
    return true;
}

// ------------------------------------------------------------------ fontes
struct RecipeOp {
    bool pixels = false;
    uint16_t src = 0;
    int sx = 0, sy = 0, w = 0, h = 0, dx = 0, dy = 0;
    bool flip = false;
    std::vector<uint8_t> mask;   // w*h, vazio = sem mascara
    std::vector<uint8_t> values; // w*h para "pixels"
};
struct RecipeGlyph { uint16_t code = 0; int base = 0, w = 0, h = 0, x = 0, y = 0; std::vector<RecipeOp> ops; };
struct Recipe {
    uint64_t hash = 0; uint32_t size = 0; int height = 0;
    std::vector<RecipeGlyph> glyphs;
    std::vector<std::pair<uint16_t, uint16_t>> aliases;
};

std::map<std::string, std::string> keyValues(std::istringstream& ss)
{
    std::map<std::string, std::string> kv;
    std::string tok;
    while (ss >> tok) {
        if (tok[0] == '#') break;
        auto eq = tok.find('=');
        if (eq != std::string::npos) kv[tok.substr(0, eq)] = tok.substr(eq + 1);
    }
    return kv;
}

bool parseRecipe(const fs::path& path, Recipe& r)
{
    std::ifstream f(path);
    if (!f) return false;
    std::string line;
    while (std::getline(f, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        std::istringstream ss(line);
        std::string cmd;
        if (!(ss >> cmd) || cmd[0] == '#') continue;
        if (cmd == "fonte") {
            std::string name, hash;
            ss >> name >> hash >> r.size;
            r.hash = std::strtoull(hash.c_str(), nullptr, 16);
        } else if (cmd == "altura") {
            ss >> r.height;
        } else if (cmd == "glifo") {
            RecipeGlyph g;
            std::string code;
            ss >> code;
            g.code = static_cast<uint16_t>(std::strtoul(code.c_str(), nullptr, 16));
            auto kv = keyValues(ss);
            g.base = std::atoi(kv["base"].c_str()); g.w = std::atoi(kv["w"].c_str()); g.h = std::atoi(kv["h"].c_str());
            g.x = std::atoi(kv["x"].c_str()); g.y = std::atoi(kv["y"].c_str());
            r.glyphs.push_back(std::move(g));
        } else if (cmd == "copia" || cmd == "pixels") {
            if (r.glyphs.empty()) return false;
            RecipeOp op;
            if (cmd == "copia") {
                std::string src;
                ss >> src >> op.sx >> op.sy >> op.w >> op.h >> op.dx >> op.dy;
                op.src = static_cast<uint16_t>(std::strtoul(src.c_str(), nullptr, 16));
                std::string tok;
                while (ss >> tok) {
                    if (tok == "espelho") op.flip = true;
                    else if (tok == "mascara") {
                        std::string rows;
                        ss >> rows;
                        op.mask.assign(static_cast<size_t>(op.w) * op.h, 0);
                        std::istringstream rs(rows);
                        std::string row;
                        for (int y = 0; y < op.h && std::getline(rs, row, '.'); ++y)
                            for (int x = 0; x < op.w && static_cast<size_t>(x / 4) < row.size(); ++x) {
                                const int nib = static_cast<int>(std::strtol(std::string(1, row[x / 4]).c_str(), nullptr, 16));
                                op.mask[static_cast<size_t>(y) * op.w + x] = static_cast<uint8_t>((nib >> (3 - x % 4)) & 1);
                            }
                    }
                }
            } else {
                op.pixels = true;
                std::string rows;
                ss >> op.dx >> op.dy >> op.w >> op.h >> rows;
                op.values.assign(static_cast<size_t>(op.w) * op.h, 0);
                std::istringstream rs(rows);
                std::string row;
                for (int y = 0; y < op.h && std::getline(rs, row, '.'); ++y)
                    for (int x = 0; x < op.w && static_cast<size_t>(2 * x + 1) < row.size(); ++x)
                        op.values[static_cast<size_t>(y) * op.w + x] = static_cast<uint8_t>(std::strtoul(row.substr(2 * x, 2).c_str(), nullptr, 16));
            }
            r.glyphs.back().ops.push_back(std::move(op));
        } else if (cmd == "apelido") {
            std::string a, b;
            ss >> a >> b;
            r.aliases.emplace_back(static_cast<uint16_t>(std::strtoul(a.c_str(), nullptr, 16)),
                                   static_cast<uint16_t>(std::strtoul(b.c_str(), nullptr, 16)));
        }
    }
    return r.hash != 0 && r.height > 0;
}

// Aplica a receita sobre a fonte original. Formato em docs/mod-traducao.md (secao Fontes).
bool applyRecipe(std::vector<uint8_t>& font, const Recipe& r, int& added)
{
    if (font.size() < 16) return false;
    const uint32_t n = rd32(&font[4]);
    const size_t p = 16 + 4ull * n;
    if (p + 16 > font.size()) return false;
    const uint16_t w = rd16(&font[p + 4]), h = rd16(&font[p + 6]), bpp = rd16(&font[p + 8]);
    if (bpp != 8 || r.height < h || r.height > 1024) return false;
    const size_t pix = p + 16, pal = pix + static_cast<size_t>(w) * h, rectCount = pal + 1024;
    if (rectCount + 4 > font.size()) return false;
    const uint32_t cnt = rd32(&font[rectCount]);
    if (cnt != n || rectCount + 4 + 8ull * cnt > font.size()) return false;

    struct Char { int16_t base; uint16_t code; uint16_t x, y, w, h; };
    std::vector<Char> chars;
    for (uint32_t i = 0; i < n; ++i) {
        Char c{};
        std::memcpy(&c.base, &font[16 + 4 * i], 2);
        c.code = rd16(&font[16 + 4 * i + 2]);
        const size_t rp = rectCount + 4 + 8ull * i;
        c.x = rd16(&font[rp]); c.y = rd16(&font[rp + 2]); c.w = rd16(&font[rp + 4]); c.h = rd16(&font[rp + 6]);
        chars.push_back(c);
    }
    const std::vector<uint8_t> original(font.begin() + pix, font.begin() + pal);
    std::vector<uint8_t> atlas(static_cast<size_t>(w) * r.height, 0);
    std::copy(original.begin(), original.end(), atlas.begin());
    auto find = [&](uint16_t code) -> const Char* {
        for (size_t i = 0; i < n; ++i) if (chars[i].code == code) return &chars[i];
        return nullptr;
    };
    auto has = [&](uint16_t code) {
        return std::any_of(chars.begin(), chars.end(), [&](const Char& c) { return c.code == code; });
    };
    for (const auto& g : r.glyphs) {
        if (has(g.code)) continue;
        if (g.x < 0 || g.y < 0 || g.w <= 0 || g.h <= 0 || g.x + g.w > w || g.y + g.h > r.height) return false;
        std::vector<uint8_t> canvas(static_cast<size_t>(g.w) * g.h, 0);
        for (const auto& op : g.ops) {
            const Char* src = op.pixels ? nullptr : find(op.src);
            if (!op.pixels && (!src || op.sx + op.w > src->w || op.sy + op.h > src->h)) return false;
            for (int y = 0; y < op.h; ++y)
                for (int x = 0; x < op.w; ++x) {
                    const size_t mi = static_cast<size_t>(y) * op.w + x;
                    if (!op.mask.empty() && !op.mask[mi]) continue;
                    uint8_t v;
                    if (op.pixels) v = op.values[mi];
                    else {
                        const int sx = op.sx + (op.flip ? op.w - 1 - x : x);
                        v = original[static_cast<size_t>(src->y + op.sy + y) * w + src->x + sx];
                    }
                    const int cx = op.dx + x, cy = op.dy + y;
                    if (v && cx >= 0 && cy >= 0 && cx < g.w && cy < g.h) canvas[static_cast<size_t>(cy) * g.w + cx] = v;
                }
        }
        for (int y = 0; y < g.h; ++y)
            std::copy_n(&canvas[static_cast<size_t>(y) * g.w], g.w, &atlas[static_cast<size_t>(g.y + y) * w + g.x]);
        chars.push_back({static_cast<int16_t>(g.base), g.code, static_cast<uint16_t>(g.x), static_cast<uint16_t>(g.y),
                         static_cast<uint16_t>(g.w), static_cast<uint16_t>(g.h)});
        ++added;
    }
    for (const auto& [code, base] : r.aliases) {
        if (has(code)) continue;
        const Char* b = find(base);
        if (!b) continue;
        Char c = *b;
        c.code = code;
        chars.push_back(c);
        ++added;
    }
    if (chars.size() > 255) { logf("fonte com glifos demais (%zu)", chars.size()); return false; }

    std::vector<uint8_t> out;
    wr32(out, 0);
    wr32(out, static_cast<uint32_t>(chars.size()));
    out.insert(out.end(), font.begin() + 8, font.begin() + 16);
    for (const auto& c : chars) { wr16(out, static_cast<uint16_t>(c.base)); wr16(out, c.code); }
    const uint32_t texSize = 16u + static_cast<uint32_t>(atlas.size()) + 1024u + 4u + 8u * static_cast<uint32_t>(chars.size());
    wr32(out, texSize); wr16(out, w); wr16(out, static_cast<uint16_t>(r.height)); wr16(out, bpp);
    out.insert(out.end(), font.begin() + p + 10, font.begin() + p + 16);
    out.insert(out.end(), atlas.begin(), atlas.end());
    out.insert(out.end(), font.begin() + pal, font.begin() + pal + 1024);
    wr32(out, static_cast<uint32_t>(chars.size()));
    for (const auto& c : chars) { wr16(out, c.x); wr16(out, c.y); wr16(out, c.w); wr16(out, c.h); }
    put32(out.data(), static_cast<uint32_t>(out.size()));
    font.swap(out);
    return true;
}

// ------------------------------------------------------------------ arabe, japones e chines
#include "mod_idiomas_escrita.inl"

// ------------------------------------------------------------------ estado
struct Overlay {
    std::string hedName;  // em minusculas, como "\pre\qb.pre"
    uint32_t offset = 0;
    std::vector<uint8_t> bytes;
};

struct State {
    std::mutex mutex;
    bool configured = false, enabled = false, built = false;  // enabled: idioma diferente do ingles
    bool artFixes = false;  // correcoes de arte do port: ligadas sempre, em qualquer idioma
    bool widescreen = false;  // DISNEY_WIDESCREEN=1: camera 16:9, em qualquer idioma
    fs::path textsPath, recipesDir;
    Script script = Script::Latin;
    Charset charset;                                    // letras usadas pelos textos (escritas nao latinas)
    std::vector<GlyphCache> scriptFonts;                // ja/zh: letras e celulas de cada fonte
    std::atomic<Script> textScript{Script::Latin};       // publicado quando as fontes estao prontas
    std::vector<Overlay> overlays;
    uint32_t wadLsn = 0;
    bool haveWad = false;
    int32_t hedFd = -1;
};

State& state()
{
    static State s;
    return s;
}

fs::path envPath(const char* name)
{
#if defined(_WIN32)
    std::wstring wname(name, name + std::strlen(name));
    if (const wchar_t* v = _wgetenv(wname.c_str()); v && *v) return fs::path(v);
#else
    if (const char* v = std::getenv(name); v && *v) return fromUtf8(v);
#endif
    return {};
}

// A area virtual do WAD serve os idiomas (textos/fontes) e as correcoes de arte do port.
bool active(const State& s) { return s.enabled || s.artFixes; }

void configure(State& s)
{
    if (s.configured) return;
    s.configured = true;
    s.artFixes = true;
    const char* wide = std::getenv("DISNEY_WIDESCREEN");
    s.widescreen = wide && std::strcmp(wide, "1") == 0;
    const char* lang = std::getenv("DISNEY_IDIOMA");
    const fs::path dir = envPath("DISNEY_IDIOMAS_DIR");
    if (!lang || !*lang || lower(lang) == "en" || dir.empty()) return;
    const std::string code = lang;
    // o codigo vira nome de arquivo: so letras, digitos e hifen
    const bool valid = std::all_of(code.begin(), code.end(),
                                   [](unsigned char c) { return std::isalnum(c) || c == '-'; });
    const fs::path texts = dir / "textos" / fromUtf8(code + ".tsv");
    std::error_code ec;
    if (!valid || !fs::is_regular_file(texts, ec)) {
        logf("idioma %s sem textos em %s", code.c_str(), utf8(dir).c_str());
        return;
    }
    s.textsPath = texts;
    s.recipesDir = dir / "fontes";
    s.script = scriptFor(code);
    s.enabled = true;
    logf("idioma %s, textos %s", code.c_str(), utf8(s.textsPath).c_str());
}

std::string unescapeTsv(const std::string& in)
{
    std::string out;
    for (size_t i = 0; i < in.size(); ++i) {
        if (in[i] != '\\' || i + 1 >= in.size()) { out += in[i]; continue; }
        const char e = in[++i];
        switch (e) {
        case 't': out += '\t'; break;
        case 'n': out += '\n'; break;
        case 'r': out += '\r'; break;
        case '\\': out += '\\'; break;
        default: out += '\\'; out += e; break;
        }
    }
    return out;
}

// textos/nao-traduzir.txt: originais que o jogo grava nas preferencias (memory card) ou
// compara em scripts. Qualquer traducao deles (global ou por arquivo) e ignorada.
std::unordered_map<std::string, bool> loadBlocklist(const fs::path& path)
{
    std::unordered_map<std::string, bool> out;
    std::ifstream f(path, std::ios::binary);
    std::string line;
    bool first = true;
    while (std::getline(f, line)) {
        if (first && line.size() >= 3 && line.compare(0, 3, "\xEF\xBB\xBF") == 0) line.erase(0, 3);
        first = false;
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty() || line[0] == '#') continue;
        std::string cp;
        detail::utf8ToCp1252(unescapeTsv(line), cp);
        out[cp] = true;
    }
    return out;
}

bool loadTranslations(const fs::path& path, Translations& tr, Script script, Charset& charset)
{
    const auto blocked = loadBlocklist(path.parent_path() / "nao-traduzir.txt");
    int skipped = 0;
    std::ifstream f(path, std::ios::binary);
    if (!f) { logf("arquivo de textos nao encontrado: %s", utf8(path).c_str()); return false; }
    std::string line;
    int ln = 0, bad = 0;
    while (std::getline(f, line)) {
        ++ln;
        if (ln == 1 && line.size() >= 3 && line.compare(0, 3, "\xEF\xBB\xBF") == 0) line.erase(0, 3);
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty() || line[0] == '#') continue;
        const size_t t1 = line.find('\t');
        if (t1 == std::string::npos) continue;
        const size_t t2 = line.find('\t', t1 + 1);
        const std::string src = unescapeTsv(line.substr(0, t1));
        const std::string dst = unescapeTsv(line.substr(t1 + 1, t2 == std::string::npos ? std::string::npos : t2 - t1 - 1));
        const std::string file = t2 == std::string::npos ? std::string() : line.substr(t2 + 1);
        if (dst.empty()) continue;
        std::string a, b;
        const bool sourceOk = detail::utf8ToCp1252(src, a);
        if (blocked.count(a) && file.empty()) { ++skipped; continue; }  // so as globais: por arquivo vale (Yes/No so nos arquivos de exibicao)
        const bool targetOk = script == Script::Latin ? detail::utf8ToCp1252(dst, b) : encodeScript(script, dst, charset, b);
        if (!sourceOk || !targetOk) { ++bad; logf("linha %d: caractere sem codigo no jogo", ln); }
        if (file.empty()) tr.global[a] = b;
        else tr.perFile[lower(file) + '\0' + a] = b;
    }
    logf("%zu textos (+%zu por arquivo) carregados, %d ignorado(s) por nao-traduzir.txt (%zu bloqueados), %d linha(s) com problema",
         tr.global.size(), tr.perFile.size(), skipped, blocked.size(), bad);
    return true;
}

fs::path findCdFile(const char* leaf)
{
    const fs::path root = PS2Runtime::getIoPaths().cdRoot;
    std::error_code ec;
    for (const auto& e : fs::directory_iterator(root, ec)) {
        if (lower(utf8(e.path().filename())) == leaf) return e.path();
    }
    return {};
}

struct HedEntry { std::string name; size_t fieldOffset; uint32_t offset, size; };

std::vector<HedEntry> parseHed(const uint8_t* d, size_t size)
{
    std::vector<HedEntry> out;
    size_t p = 0;
    while (p + 8 <= size) {
        const uint32_t off = rd32(d + p), sz = rd32(d + p + 4);
        if (off == 0xFFFFFFFFu) break;
        size_t e = p + 8;
        while (e < size && d[e]) ++e;
        if (e >= size) break;
        out.push_back({lower(std::string(reinterpret_cast<const char*>(d + p + 8), e - p - 8)), p, off, sz});
        p = (e + 1 + 3) & ~size_t(3);
    }
    return out;
}

void build(State& s, const std::vector<HedEntry>& hed)
{
    s.built = true;
    const fs::path wad = findCdFile("skate4.wad");
    if (wad.empty()) { logf("SKATE4.WAD nao encontrado em %s; fica o jogo original", utf8(PS2Runtime::getIoPaths().cdRoot).c_str()); return; }
    auto lookup = [&](const char* name) -> const HedEntry* {
        for (const auto& e : hed) if (e.name == name) return &e;
        return nullptr;
    };
    uint32_t next = kVirtualBase;
    auto add = [&](const HedEntry& e, std::vector<uint8_t> bytes) {
        Overlay o;
        o.hedName = e.name; o.offset = next; o.bytes = std::move(bytes);
        next += (static_cast<uint32_t>(o.bytes.size()) + kSector - 1) & ~(kSector - 1);
        s.overlays.push_back(std::move(o));
    };

    // 1) scripts: opcao "Quit Game" no menu principal (sempre), textos traduzidos (qb.pre e os .pre das fases
    // que tem QB proprios) e widescreen (so qb.pre).
    Translations tr;
    const bool translate = s.enabled && loadTranslations(s.textsPath, tr, s.script, s.charset);
    {
        int totalReplaced = 0, totalPres = 0;
        for (const auto& e : hed) {
            const std::string& n = e.name;
            if (n.size() < 4 || n.compare(n.size() - 4, 4, ".pre") != 0) continue;
            if (n == "\\pre\\hubpanel.pre" || n == "\\pre\\lionking.pre" || n == "\\pre\\tarzan.pre" ||
                n == "\\pre\\toystory.pre")
                continue;  // pacotes de fonte: tratados em 2)
            const bool globalScripts = n == "\\pre\\qb.pre";
            const bool mainMenu = n == "\\pre\\skateshop.pre";
            if (!translate && !mainMenu && !(s.widescreen && globalScripts)) continue;
            if (!preHasQb(wad, e.offset, e.size)) continue;
            std::vector<uint8_t> raw;
            Pre pre;
            if (!readRange(wad, e.offset, e.size, raw) || !parsePre(raw, pre)) continue;
            int replaced = 0, files = 0, wide = 0;
            bool quit = false;
            bool ok = true;
            for (auto& pe : pre.entries) {
                const std::string low = lower(pe.name);
                if (low.size() < 3 || low.compare(low.size() - 3, 3, ".qb") != 0) continue;
                const bool camera = s.widescreen && globalScripts && low == "scripts\\camera.qb";
                const bool gameflow = s.widescreen && globalScripts && low == "scripts\\gameflow.qb";
                const bool menu = mainMenu && low == "levels\\skateshop\\skateshop_scripts.qb";
                if (!translate && !camera && !gameflow && !menu) continue;
                if (!loadData(pe)) { ok = false; break; }
                // antes da traducao, para os textos novos tambem serem traduzidos
                if (menu && detail::addQuitGameOption(pe.data)) {
                    pe.modified = true;
                    quit = true;
                }
                if (translate) {
                    const int before = replaced;
                    if (!translateQb(pe.name, pe.data, tr, replaced)) { ok = false; break; }
                    if (replaced != before) { pe.modified = true; ++files; }
                }
                if ((camera && detail::widenStandardCamera(pe.data)) ||
                    (gameflow && detail::applyWidescreenOnLevelStart(pe.data))) {
                    pe.modified = true;
                    ++wide;
                }
            }
            if (!ok) { logf("%s nao foi reconstruido; fica o original", n.c_str()); continue; }
            if (s.widescreen && globalScripts) {
                // opcao nativa do port: so usa a reconstrucao do qb.pre feita aqui, por isso o prefixo proprio
                if (wide == 2) std::fputs("[widescreen] 16:9 aplicado aos scripts de camera\n", stderr);
                else std::fprintf(stderr, "[widescreen] so %d de 2 scripts reconhecidos; a camera pode ficar em 4:3\n", wide);
            }
            if (mainMenu) {
                if (quit) std::fputs("[sair-do-jogo] opcao adicionada ao menu principal\n", stderr);
                else std::fputs("[sair-do-jogo] menu principal nao reconhecido; fica sem a opcao\n", stderr);
            }
            if (!files && !wide && !quit) continue;
            add(e, buildPre(pre));
            if (files) {
                logf("%s: %d strings trocadas em %d arquivos (%zu bytes, original %u)", n.c_str(), replaced, files,
                     s.overlays.back().bytes.size(), e.size);
                totalReplaced += replaced;
                ++totalPres;
            }
        }
        if (translate) logf("textos: %d strings trocadas em %d pacotes", totalReplaced, totalPres);
    }

    // 2) fontes com glifos novos (idiomas) e correcoes de arte dos paineis (sempre)
    std::map<uint64_t, Recipe> recipes;
    std::error_code ec;
    const bool newScript = translate && s.script != Script::Latin;
    if (s.enabled && !newScript) {
        for (const auto& f : fs::directory_iterator(s.recipesDir, ec)) {
            if (f.path().extension() != ".receita") continue;
            Recipe r;
            if (parseRecipe(f.path(), r)) recipes[r.hash] = std::move(r);
            else logf("receita invalida: %s", utf8(f.path()).c_str());
        }
    }
    for (const char* name : {"\\pre\\hubpanel.pre", "\\pre\\lionking.pre", "\\pre\\tarzan.pre", "\\pre\\toystory.pre"}) {
        const HedEntry* e = lookup(name);
        std::vector<uint8_t> raw;
        Pre pre;
        if (!e || !readRange(wad, e->offset, e->size, raw) || !parsePre(raw, pre)) continue;
        int added = 0, fonts = 0, art = 0;
        for (auto& pe : pre.entries) {
            const std::string low = lower(pe.name);
            if (s.artFixes && low.size() >= 24 && low.compare(low.size() - 24, 24, "level_repeat_mid.img.ps2") == 0) {
                if (loadData(pe) && fnv64(pe.data) == detail::kHubPanelMidHash && detail::alignPanelMidFrame(pe.data)) {
                    pe.modified = true;
                    ++art;
                }
                continue;
            }
            if (low.size() < 8 || low.compare(low.size() - 8, 8, ".fnt.ps2") != 0) continue;
            if (newScript) {
                // so as fontes de texto; botoes e cronometro ficam como estao
                if (low.find("\\buttons\\") != std::string::npos || low.find("\\timer\\") != std::string::npos) continue;
                if (!loadData(pe)) continue;
                std::vector<uint8_t> font = pe.data;
                GlyphCache cache;
                if (!buildScriptFont(font, s.script, s.charset, static_cast<int>(s.scriptFonts.size()), cache)) {
                    logf("fonte nao reconstruida: %s", pe.name.c_str());
                    continue;
                }
                s.scriptFonts.push_back(std::move(cache));
                pe.data.swap(font);
                pe.modified = true;
                added += static_cast<int>(s.charset.codepoints.size());
                ++fonts;
                continue;
            }
            if (recipes.empty() || !loadData(pe)) continue;
            auto it = recipes.find(fnv64(pe.data));
            if (it == recipes.end() || it->second.size != pe.data.size()) continue;
            std::vector<uint8_t> font = pe.data;
            int n = 0;
            if (applyRecipe(font, it->second, n) && n) { pe.data.swap(font); pe.modified = true; added += n; ++fonts; }
            else if (n == 0) logf("receita nao aplicada em %s", pe.name.c_str());
        }
        if (fonts || art) {
            add(*e, buildPre(pre));
            if (fonts) logf("%s: %d glifos em %d fontes", name, added, fonts);
            if (art) logf("%s: moldura do painel de menu alinhada (%d textura)", name, art);
        }
    }
    if (newScript) s.textScript.store(s.script, std::memory_order_release);
}

uint32_t sectorsOf(size_t bytes) { return static_cast<uint32_t>((bytes + kSector - 1) / kSector); }

} // namespace

// ------------------------------------------------------------------ partes puras
namespace detail {

// images\PanelSprites\SkateSprites\hub\level_repeat_mid.img.ps2 (hubpanel.pre), 8736 bytes: cabecalho de 0x20,
// CLUT CT16 de 256 cores (0x200) e 256x32 indices PSMT8 lineares. As linhas dos itens do menu de fases repetem
// esta peca; a moldura direita dela tem 18 colunas (238..255) contra ~16 das pecas de cima e de baixo, e a borda
// interna da caixa fica ~2 texels mais para dentro so nessas linhas (degrau medido nos prints do port).
// Remove 2 das 4 colunas lisas iguais (249..252) e estende o azul 2 colunas: a borda interna passa a 240 e a
// borda externa (contorno amarelo, coluna 255) nao se move.
bool alignPanelMidFrame(std::vector<uint8_t>& img)
{
    constexpr size_t kHeader = 0x20, kClut = 0x200, kW = 256, kH = 32;
    if (img.size() != kHeader + kClut + kW * kH || rd32(&img[8]) != 8 || rd32(&img[12]) != 5 || rd32(&img[16]) != 0x13)
        return false;
    for (size_t y = 0; y < kH; ++y) {
        uint8_t* row = &img[kHeader + kClut + y * kW];
        uint8_t out[kW];
        std::memcpy(out, row, 238);              // interior e moldura esquerda
        out[238] = row[237];                     // azul estendido
        out[239] = row[237];
        std::memcpy(out + 240, row + 238, 13);   // inicio da moldura (238..250)
        std::memcpy(out + 253, row + 253, 3);    // final da moldura (253..255), contorno no lugar
        std::memcpy(row, out, kW);
    }
    return true;
}

namespace {
// Bytecode QB de "SetScreen Aspect = <float> angle = <nome>": 0x16 = nome (checksum), 0x07 = '=', 0x1A = float.
// A versao 4:3 e a de screen_setup_standard; a 16:9 e, byte a byte, a de screen_setup_widescreen.
constexpr uint8_t kSetScreenStandard[] = {
    0x16, 0x35, 0x8E, 0x7A, 0x3E,  0x16, 0xAA, 0x3C, 0x7C, 0x0F,  0x07, 0x1A, 0xAA, 0xAA, 0xAA, 0x3F,  // SetScreen Aspect = 4/3
    0x16, 0xF6, 0xBA, 0x7E, 0xFF,  0x07, 0x16, 0x05, 0x92, 0x52, 0x99};                                 // angle = camera_fov
constexpr uint8_t kSetScreenWide[] = {
    0x16, 0x35, 0x8E, 0x7A, 0x3E,  0x16, 0xAA, 0x3C, 0x7C, 0x0F,  0x07, 0x1A, 0x38, 0x8E, 0xE3, 0x3F,  // SetScreen Aspect = 16/9
    0x16, 0xF6, 0xBA, 0x7E, 0xFF,  0x07, 0x16, 0xA7, 0x39, 0x61, 0x94};                                 // angle = widescreen_camera_fov
static_assert(sizeof(kSetScreenStandard) == sizeof(kSetScreenWide));
} // namespace

bool widenStandardCamera(std::vector<uint8_t>& qb)
{
    const auto it = std::search(qb.begin(), qb.end(), std::begin(kSetScreenStandard), std::end(kSetScreenStandard));
    if (it == qb.end()) return false;
    std::copy(std::begin(kSetScreenWide), std::end(kSetScreenWide), it);
    return true;
}

bool applyWidescreenOnLevelStart(std::vector<uint8_t>& qb)
{
    // "script GameFlow_Startup": 0x23, depois o nome. A instrucao entra depois do fim da linha do cabecalho,
    // antes de qualquer outra; nenhum salto relativo do QB atravessa o comeco de um script.
    constexpr uint8_t header[] = {0x23, 0x16, 0x78, 0x9B, 0xA9, 0xD8};
    const auto it = std::search(qb.begin(), qb.end(), std::begin(header), std::end(header));
    if (it == qb.end()) return false;
    size_t at = static_cast<size_t>(it - qb.begin()) + sizeof(header);
    if (at >= qb.size()) return false;
    if (qb[at] == 0x02) at += 5;       // fim de linha com o numero da linha
    else if (qb[at] == 0x01) at += 1;  // fim de linha simples
    else return false;                 // cabecalho com parametros: formato nao esperado
    if (at > qb.size()) return false;
    std::vector<uint8_t> line(std::begin(kSetScreenWide), std::end(kSetScreenWide));
    line.push_back(0x01);
    qb.insert(qb.begin() + static_cast<std::ptrdiff_t>(at), line.begin(), line.end());
    return true;
}

namespace {
// Escreve tokens QB. Os nomes sao o CRC-32 do nome em minusculas, sem a inversao final.
struct QbWriter {
    std::vector<uint8_t> bytes;
    static uint32_t checksum(const char* name)
    {
        uint32_t crc = 0xFFFFFFFFu;
        for (; *name; ++name) {
            crc ^= static_cast<uint8_t>(std::tolower(static_cast<unsigned char>(*name)));
            for (int k = 0; k < 8; ++k) crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
        }
        return crc;
    }
    QbWriter& op(uint8_t token) { bytes.push_back(token); return *this; }
    QbWriter& name(const char* n) { op(0x16); wr32(bytes, checksum(n)); return *this; }
    QbWriter& assign(const char* n) { return name(n).op(0x07); }
    QbWriter& integer(int32_t v) { op(0x17); wr32(bytes, static_cast<uint32_t>(v)); return *this; }
    QbWriter& pair(float x, float y)
    {
        op(0x1F);
        uint32_t raw;
        std::memcpy(&raw, &x, 4); wr32(bytes, raw);
        std::memcpy(&raw, &y, 4); wr32(bytes, raw);
        return *this;
    }
    QbWriter& text(const char* s)
    {
        const size_t n = std::strlen(s) + 1;
        op(0x1B); wr32(bytes, static_cast<uint32_t>(n));
        bytes.insert(bytes.end(), s, s + n);
        return *this;
    }
    QbWriter& eol() { return op(0x01); }
};
} // namespace

bool addQuitGameOption(std::vector<uint8_t>& qb)
{
    auto find = [&qb](const std::vector<uint8_t>& what, size_t from) {
        const auto it = std::search(qb.begin() + static_cast<std::ptrdiff_t>(from), qb.end(), what.begin(), what.end());
        return it == qb.end() ? std::string::npos : static_cast<size_t>(it - qb.begin());
    };
    const size_t script = find(QbWriter().op(0x23).name("create_main_menu").bytes, 0);
    if (script == std::string::npos) return false;
    // "create_menu_bg ... num_items = <num_items>": a moldura passa a ter 7 linhas. A troca ocupa os mesmos 6 bytes.
    const auto variable = QbWriter().op(0x2D).name("num_items").bytes;
    const auto call = QbWriter().assign("num_items").op(0x2D).name("num_items").bytes;
    const size_t items = find(call, script);
    // O item novo entra depois de "Options", antes do "if isTrue Bootstrap_Build" que fecha a lista.
    const size_t insert = find(QbWriter().op(0x25).name("isTrue").name("Bootstrap_Build").bytes,
                               items == std::string::npos ? script : items);
    const size_t after = find(QbWriter().name("main_menu_add_bootstrap_quit").bytes, script);
    if (items == std::string::npos || insert == std::string::npos || after == std::string::npos || insert > after ||
        after - insert > 32)
        return false;

    QbWriter q;
    auto button = [&q](const char* label, const char* action) {
        q.op(0x03).assign("font").name("small").assign("text").text(label).assign("pad_choose_script").name(action).op(0x04).eol();
    };
    q.name("main_menu_add_item").op(0x03).assign("text").text("Quit Game").eol();
    q.assign("pad_choose_script").name("main_menu_exit").eol();
    // main_menu_exit chama new_menu_script repassando os parametros: aqui, a caixa de confirmacao do proprio jogo.
    q.assign("pad_choose_params").op(0x03).assign("new_menu_script").name("create_error_box").eol();
    q.assign("title").text("QUIT?").assign("text").text("Quit the game?").eol();
    q.assign("pos").pair(310.0f, 183.0f).assign("just").op(0x05).name("center").name("center").op(0x06).eol();
    q.assign("text_rgba").op(0x05).integer(88).integer(105).integer(112).integer(128).op(0x06).eol();
    q.assign("pad_back_script").name("create_main_menu").eol();
    q.assign("buttons").op(0x05).eol();
    button("Cancel", "create_main_menu");
    // go_to_xbox_dashboard (NET.qb) chama GotoXboxDashboard, que o port liga ao fechamento do jogo.
    button("Quit", "go_to_xbox_dashboard");
    q.op(0x06).eol().op(0x04).eol();
    q.name("mark_first_input").eol().op(0x04).eol();

    const std::vector<uint8_t> seven = QbWriter().integer(7).eol().bytes;
    std::copy(seven.begin(), seven.end(), qb.begin() + static_cast<std::ptrdiff_t>(items + call.size() - variable.size()));
    qb.insert(qb.begin() + static_cast<std::ptrdiff_t>(insert), q.bytes.begin(), q.bytes.end());
    return true;
}

std::vector<uint8_t> lzssDecode(const uint8_t* src, size_t srcSize, size_t outSize)
{
    constexpr int N = 4096, F = 18;
    uint8_t ring[N] = {};
    int r = N - F;
    std::vector<uint8_t> out;
    out.reserve(outSize);
    size_t i = 0;
    unsigned flags = 0;
    while (out.size() < outSize && i < srcSize) {
        flags >>= 1;
        if (!(flags & 0x100)) { flags = src[i++] | 0xFF00u; }
        if (flags & 1) {
            if (i >= srcSize) break;
            const uint8_t c = src[i++];
            out.push_back(c); ring[r] = c; r = (r + 1) & (N - 1);
        } else {
            if (i + 1 >= srcSize) break;
            const int a = src[i], b = src[i + 1];
            i += 2;
            const int pos = a | ((b & 0xF0) << 4), len = (b & 0x0F) + 3;
            for (int k = 0; k < len && out.size() < outSize; ++k) {
                const uint8_t c = ring[(pos + k) & (N - 1)];
                out.push_back(c); ring[r] = c; r = (r + 1) & (N - 1);
            }
        }
    }
    return out;
}

std::vector<uint8_t> lzssEncode(const std::vector<uint8_t>& in)
{
    constexpr int N = 4096, F = 18, MaxDist = N - F;
    constexpr int HashBits = 15, MaxChain = 256;
    const int n = static_cast<int>(in.size());
    std::vector<int> head(1 << HashBits, -1), prev(in.size(), -1);
    auto hash = [&](int i) { return ((in[i] << 10) ^ (in[i + 1] << 5) ^ in[i + 2]) & ((1 << HashBits) - 1); };
    auto insert = [&](int i) { if (i + 2 < n) { const int h = hash(i); prev[i] = head[h]; head[h] = i; } };
    std::vector<uint8_t> out;
    out.reserve(in.size() / 2 + 16);
    int i = 0;
    while (i < n) {
        const size_t flagPos = out.size();
        out.push_back(0);
        uint8_t flags = 0;
        for (int bit = 0; bit < 8 && i < n; ++bit) {
            int bestLen = 0, bestPos = 0;
            if (i + 2 < n) {
                int chain = 0;
                for (int j = head[hash(i)]; j >= 0 && i - j <= MaxDist && chain < MaxChain; j = prev[j], ++chain) {
                    int len = 0;
                    while (len < F && i + len < n && in[j + len] == in[i + len]) ++len;
                    if (len > bestLen) { bestLen = len; bestPos = j; if (len == F) break; }
                }
            }
            if (bestLen >= 3) {
                const int pos = (N - F + bestPos) & (N - 1);
                out.push_back(static_cast<uint8_t>(pos & 0xFF));
                out.push_back(static_cast<uint8_t>(((pos >> 4) & 0xF0) | (bestLen - 3)));
                for (int k = 0; k < bestLen; ++k) insert(i + k);
                i += bestLen;
            } else {
                flags |= static_cast<uint8_t>(1u << bit);
                out.push_back(in[i]);
                insert(i);
                ++i;
            }
        }
        out[flagPos] = flags;
    }
    return out;
}

bool utf8ToCp1252(const std::string& in, std::string& out)
{
    static const std::pair<uint32_t, uint8_t> specials[] = {
        {0x20AC, 0x80}, {0x201A, 0x82}, {0x0192, 0x83}, {0x201E, 0x84}, {0x2026, 0x85}, {0x2020, 0x86},
        {0x2021, 0x87}, {0x02C6, 0x88}, {0x2030, 0x89}, {0x0160, 0x8A}, {0x2039, 0x8B}, {0x0152, 0x8C},
        {0x017D, 0x8E}, {0x2018, 0x91}, {0x2019, 0x92}, {0x201C, 0x93}, {0x201D, 0x94}, {0x2022, 0x95},
        {0x2013, 0x96}, {0x2014, 0x97}, {0x02DC, 0x98}, {0x2122, 0x99}, {0x0161, 0x9A}, {0x203A, 0x9B},
        {0x0153, 0x9C}, {0x017E, 0x9E}, {0x0178, 0x9F}};
    out.clear();
    bool ok = true;
    for (size_t i = 0; i < in.size();) {
        const uint8_t c = static_cast<uint8_t>(in[i]);
        uint32_t cp;
        int extra;
        if (c < 0x80) { cp = c; extra = 0; }
        else if ((c & 0xE0) == 0xC0) { cp = c & 0x1F; extra = 1; }
        else if ((c & 0xF0) == 0xE0) { cp = c & 0x0F; extra = 2; }
        else if ((c & 0xF8) == 0xF0) { cp = c & 0x07; extra = 3; }
        else { out += '?'; ok = false; ++i; continue; }
        if (extra && i + extra >= in.size()) { out += '?'; ok = false; break; }
        for (int k = 1; k <= extra; ++k) cp = (cp << 6) | (static_cast<uint8_t>(in[i + k]) & 0x3F);
        i += 1 + extra;
        if (cp < 0x80 || (cp >= 0xA0 && cp <= 0xFF)) { out += static_cast<char>(cp); continue; }
        bool found = false;
        for (const auto& [u, b] : specials) if (u == cp) { out += static_cast<char>(b); found = true; break; }
        if (!found) { out += '?'; ok = false; }
    }
    return ok;
}

} // namespace detail

// ------------------------------------------------------------------ pontes
void onCdSearchFile(uint8_t* ram, uint32_t fileAddr, uint32_t nameAddr, int32_t result)
{
    State& s = state();
    std::lock_guard<std::mutex> lock(s.mutex);
    configure(s);
    if (!active(s) || result == 0) return;
    const std::string name = lower(readGuestString(ram, nameAddr));
    if (name.find("skate4.wad") == std::string::npos) return;
    const uint32_t addr = fileAddr & kRamMask;
    if (addr + 4 > PS2_RAM_SIZE) return;
    s.wadLsn = rd32(ram + addr);
    s.haveWad = true;
}

bool serveCdRead(uint8_t* ram, uint32_t lbn, uint32_t sectors, uint32_t dst)
{
    State& s = state();
    std::lock_guard<std::mutex> lock(s.mutex);
    if (!active(s) || !s.haveWad || s.overlays.empty() || lbn < s.wadLsn) return false;
    const uint64_t offset = static_cast<uint64_t>(lbn - s.wadLsn) * kSector;
    if (offset < kVirtualBase) return false;
    for (const auto& o : s.overlays) {
        const uint64_t begin = o.offset, end = begin + static_cast<uint64_t>(sectorsOf(o.bytes.size())) * kSector;
        if (offset < begin || offset >= end) continue;
        const uint32_t addr = dst & kRamMask;
        const uint64_t bytes = static_cast<uint64_t>(sectors) * kSector;
        if (addr + bytes > PS2_RAM_SIZE) return false;
        const uint64_t from = offset - begin;
        for (uint64_t k = 0; k < bytes; ++k) {
            const uint64_t src = from + k;
            ram[addr + k] = src < o.bytes.size() ? o.bytes[static_cast<size_t>(src)] : 0;
        }
        return true;
    }
    return false;
}

void onOpen(uint8_t* ram, uint32_t pathAddr, int32_t fd)
{
    State& s = state();
    std::lock_guard<std::mutex> lock(s.mutex);
    configure(s);
    if (!active(s) || fd < 0) return;
    if (lower(readGuestString(ram, pathAddr)).find("skate4.hed") != std::string::npos) s.hedFd = fd;
}

void onRead(uint8_t* ram, int32_t fd, uint32_t buffer, int32_t bytesRead)
{
    State& s = state();
    std::lock_guard<std::mutex> lock(s.mutex);
    if (!active(s) || fd != s.hedFd || bytesRead <= 0) return;
    const uint32_t addr = buffer & kRamMask;
    if (addr + static_cast<uint32_t>(bytesRead) > PS2_RAM_SIZE) return;
    const std::vector<HedEntry> hed = parseHed(ram + addr, static_cast<size_t>(bytesRead));
    if (!s.built) build(s, hed);
    int patched = 0;
    for (const auto& o : s.overlays)
        for (const auto& e : hed)
            if (e.name == o.hedName) {
                put32(ram + addr + e.fieldOffset, o.offset);
                put32(ram + addr + e.fieldOffset + 4, static_cast<uint32_t>(o.bytes.size()));
                ++patched;
            }
    if (patched) logf("SKATE4.HED: %d entrada(s) redirecionada(s) para a area virtual do WAD", patched);
}

bool prepareText(uint8_t* ram, uint32_t fontAddr, uint32_t textAddr, bool drawing, TextPatch& patch)
{
    State& s = state();
    const Script script = s.textScript.load(std::memory_order_acquire);
    if (script == Script::Latin || (script == Script::Arabic && !drawing)) return false;  // a largura nao muda com a ordem
    const uint32_t addr = textAddr & kRamMask;
    uint32_t length = 0;
    bool high = false;
    while (addr + length < PS2_RAM_SIZE && length < 2048 && ram[addr + length])
        high |= ram[addr + length++] >= 0x80;
    if (!high || addr + length >= PS2_RAM_SIZE || ram[addr + length]) return false;
    const std::string text(reinterpret_cast<const char*>(ram + addr), length);

    std::string converted;
    if (script == Script::Arabic) {
        // "\n" (dois bytes) separa linhas: cada uma e reordenada sozinha
        for (size_t from = 0;;) {
            const size_t at = text.find("\\n", from);
            converted += visualLine(text.substr(from, at == std::string::npos ? std::string::npos : at - from));
            if (at == std::string::npos) break;
            converted += "\\n";
            from = at + 2;
        }
    } else {
        const uint32_t font = fontAddr & kRamMask;
        if (font + 0x1A0 > PS2_RAM_SIZE) return false;
        const uint32_t table = rd32(ram + font + 8) & kRamMask;
        const uint8_t* map = ram + font + 0xC;
        auto entry = [&](uint8_t code) -> uint8_t* {
            const uint64_t at = table + sizeof(GlyphMetrics) * static_cast<uint64_t>(map[code]);
            return at + sizeof(GlyphMetrics) <= PS2_RAM_SIZE ? ram + at : nullptr;
        };
        const uint8_t* marker = entry(kMarkerCode);
        if (!marker || rd16(marker + 2) != static_cast<uint16_t>(kMarkerY * 16 + 8)) return false;
        const uint32_t id = (rd16(marker) - 8u) / 16u;
        if (id >= s.scriptFonts.size()) return false;
        GlyphCache& cache = s.scriptFonts[id];
        int used[kCjkTrails];
        int count = 0;
        for (size_t i = 0; i < text.size(); ++i) {
            const uint8_t c = static_cast<uint8_t>(text[i]);
            if (c < 0x80) { converted += static_cast<char>(c); continue; }
            const uint8_t t = i + 1 < text.size() ? static_cast<uint8_t>(text[i + 1]) : 0;
            if (c >= 0x80 + kCjkLeads || t < 0xA0) { converted += '?'; continue; }
            ++i;
            const int glyph = (c - 0x80) * kCjkTrails + (t - 0xA0);
            if (glyph >= static_cast<int>(cache.glyphs.size())) { converted += '?'; continue; }
            int k = static_cast<int>(std::find(used, used + count, glyph) - used);
            if (k == count) {
                if (count == kCjkTrails) { converted += ' '; continue; }
                uint8_t* slot = entry(static_cast<uint8_t>(0xA0 + k));
                GlyphMetrics metrics;
                if (!slot || !placeGlyph(ram, font, cache, glyph, metrics)) { converted += '?'; continue; }
                std::memcpy(slot, &metrics, sizeof(GlyphMetrics));
                used[count++] = glyph;
            }
            converted += static_cast<char>(0xA0 + k);
        }
    }
    if (converted.size() > text.size() || converted == text) return false;
    patch.address = addr;
    patch.original.assign(ram + addr, ram + addr + length + 1);
    std::memcpy(ram + addr, converted.c_str(), converted.size() + 1);
    return true;
}

void restoreText(uint8_t* ram, const TextPatch& patch)
{
    std::memcpy(ram + patch.address, patch.original.data(), patch.original.size());
}

void onClose(int32_t fd)
{
    State& s = state();
    std::lock_guard<std::mutex> lock(s.mutex);
    if (fd == s.hedFd) s.hedFd = -1;
}

} // namespace DisneyMods
