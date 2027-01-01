// Overlay do disco (idiomas, widescreen, correcoes de arte, mod do CJ) - veja src/host/disc_overlay.h e docs/mod-traducao.md.
#include "disc_overlay.h"
#include "button_icons.h"
#include "idiomas_glifos.h"

#include "ps2_runtime.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cctype>
#include <cmath>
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
#include "disc_overlay_escrita.inl"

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
    float aspect = 16.0f / 9.0f; // DISNEY_ASPECT: forma da tela no celular (4:3 a 2.4)
    bool portMenu = true;     // "Quit Game" so existe no port; o instalador de ISO (src/iso_mods) desliga
    bool cjMod = false;       // DISNEY_MODS_ATIVOS contem "cj": personagem CJ (docs/mod-cj.md)
    bool danteMod = false;    // idem "dante" (docs/mod-dante.md)
    fs::path danteDir;        // DISNEY_MOD_DANTE_DIR
    int coopScore = 0;        // mod "players-co-op" (docs/mod-players-co-op.md): meta de pontos; 0 = desligado
    fs::path textsPath, recipesDir, cjDir;  // cjDir: pasta com models/cj/cj.{skin,tex,cas}.ps2 (DISNEY_MOD_CJ_DIR)
    Script script = Script::Latin;
    Charset charset;                                    // letras usadas pelos textos (escritas nao latinas)
    std::vector<GlyphCache> scriptFonts;                // ja/zh: letras e celulas de cada fonte
    std::atomic<Script> textScript{Script::Latin};       // publicado quando as fontes estao prontas
    std::vector<Overlay> overlays;
    uint32_t wadLsn = 0;
    bool haveWad = false;
    int32_t hedFd = -1;
    int32_t streamsHedFd = -1;  // STREAMS.HED aberto (mod do CJ: vozes novas na lista de streams)
    size_t streamsHedSize = 0;  // tamanho informado ao jogo por onSeek (arquivo + falas dos mods)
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

// Uma fala em silencio total ocuparia um sorteio sem se ouvir nada: fica de fora da lista do mod.
bool hasSound(const fs::path& wav)
{
    std::ifstream f(wav, std::ios::binary);
    const std::vector<char> bytes{std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>()};
    static constexpr char tag[] = {'d', 'a', 't', 'a'};
    const auto data = std::search(bytes.begin(), bytes.end(), std::begin(tag), std::end(tag));
    if (bytes.end() - data <= 8) return false;
    return std::any_of(data + 8, bytes.end(), [](char c) { return c != 0; });
}

// Falas presentes em <dir>/vozes (<tag>_bail01.., <tag>_trick01..). Sem teto por personagem: o buffer do STREAMS.HED
// cresce junto com a lista (ver onSeek).
std::vector<std::string> modVoices(const State& s, const char* tag)
{
    const fs::path dir = (std::strcmp(tag, "cj") == 0 ? s.cjDir : s.danteDir) / "vozes";
    std::vector<std::string> names;
    for (int k = 1; k <= static_cast<int>(detail::kCjMaxVoices); ++k)
        for (const char* kind : {"bail", "trick"}) {
            char leaf[32];
            std::snprintf(leaf, sizeof leaf, "%s_%s%02d", tag, kind, k);
            const fs::path wav = dir / (std::string(leaf) + ".wav");
            std::error_code ec;
            if (!fs::is_regular_file(wav, ec)) continue;
            if (hasSound(wav)) names.push_back(leaf);
            else std::fprintf(stderr, "[mod-%s] fala muda ignorada: %s.wav\n", tag, leaf);
        }
    return names;
}

// Falas de todos os mods ligados, na ordem em que entram no STREAMS.HED.
std::vector<std::string> allModVoices(const State& s)
{
    std::vector<std::string> names;
    if (s.cjMod) names = modVoices(s, "cj");
    if (s.danteMod)
        for (auto& n : modVoices(s, "dante")) names.push_back(std::move(n));
    return names;
}

// A area virtual do WAD serve os idiomas (textos/fontes) e as correcoes de arte do port.
bool active(const State& s) { return s.enabled || s.artFixes; }

// DISNEY_MODS_ATIVOS: ids dos mods ligados no launcher (aba Mods), separados por virgula.
bool modEnabled(const char* id)
{
    const char* list = std::getenv("DISNEY_MODS_ATIVOS");
    if (!list) return false;
    const std::string all = "," + lower(list) + ",";
    return all.find("," + std::string(id) + ",") != std::string::npos;
}

// Como os outros mods: ligado na lista de mods e com os arquivos na pasta dele (DISNEY_MOD_COOP_DIR\mod.cfg).
// Devolve a meta de pontos da disputa de dois jogadores, ou 0.
int readCoopScore()
{
    if (!modEnabled("players-co-op")) return 0;
    const fs::path dir = envPath("DISNEY_MOD_COOP_DIR");
    std::ifstream f(dir / "mod.cfg");
    std::string line;
    while (!dir.empty() && std::getline(f, line)) {
        if (line.rfind("meta=", 0) != 0) continue;
        const int score = std::atoi(line.c_str() + 5);
        if (score == 25000 || score == 50000 || score == 100000) return score;  // metas que o modo do jogo conhece
    }
    std::fprintf(stderr, "[mod-coop] pasta sem mod.cfg valido em %s; o mod nao foi aplicado\n", utf8(dir).c_str());
    return 0;
}

void configure(State& s)
{
    if (s.configured) return;
    s.configured = true;
    s.artFixes = true;
    const char* wide = std::getenv("DISNEY_WIDESCREEN");
    s.widescreen = wide && std::strcmp(wide, "1") == 0;
    if (const char* shape = std::getenv("DISNEY_ASPECT"); shape && std::atof(shape) > 0)
        s.aspect = std::clamp(static_cast<float>(std::atof(shape)), 4.0f / 3.0f, 2.4f);
    s.cjMod = modEnabled("cj");
    if (s.cjMod) {
        s.cjDir = envPath("DISNEY_MOD_CJ_DIR");
        logf("mod CJ ligado");
    }
    s.danteMod = modEnabled("dante");
    if (s.danteMod) {
        s.danteDir = envPath("DISNEY_MOD_DANTE_DIR");
        logf("mod Dante ligado");
    }
    s.coopScore = readCoopScore();
    if (s.coopScore) logf("mod players-co-op ligado, meta de %d pontos", s.coopScore);
    const char* lang = std::getenv("DISNEY_IDIOMA");
    const fs::path dir = envPath("DISNEY_IDIOMAS_DIR");
    if (!lang || !*lang || lower(lang) == "en" || dir.empty()) return;
    const std::string code = lang;
    // o codigo vira nome de arquivo: so letras, digitos e hifen
    const bool valid = std::all_of(code.begin(), code.end(),
                                   [](unsigned char c) { return std::isalnum(c) || c == '-'; });
    const fs::path texts = dir / "texts" / fromUtf8(code + ".tsv");
    std::error_code ec;
    if (!valid || !fs::is_regular_file(texts, ec)) {
        logf("idioma %s sem textos em %s", code.c_str(), utf8(dir).c_str());
        return;
    }
    s.textsPath = texts;
    s.recipesDir = dir / "fonts";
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

// texts/nao-traduzir.txt: originais que o jogo grava nas preferencias (memory card) ou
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
    // Mod do CJ: a entrada da tela de selecao so entra se o perfil tambem entrou (sem perfil o jogo falharia).
    // Os tres arquivos do corpo (gerados por tools/cj, fora do repositorio) tambem precisam existir.
    struct Extra {
        detail::ModSkater sk;
        fs::path dir;
        bool music = false, photo = false, video = false;
        std::vector<std::string> bail, trick;
        std::vector<std::pair<std::string, std::vector<uint8_t>>> files;
    };
    std::vector<Extra> extras;  // personagens de mod aceitos, na ordem em que entram na selecao (indices 14 e 15)
    bool cjDrum = false;   // tambor de fotos com 15 cartoes aplicado (skateshopscn.pre); sem ele a roleta mantem 14 e o CJ divide o cartao 0
    const HedEntry* cjScn = nullptr;
    std::vector<uint8_t> cjDrumPre;
    if (s.cjMod || s.danteMod) {
        std::vector<Extra> wanted;
        if (s.cjMod) {
            Extra x;
            x.dir = s.cjDir;
            std::error_code mec;
            x.music = fs::is_regular_file(x.dir / "musica" / "cj.wav", mec);
            x.video = fs::is_regular_file(x.dir / "video" / "cj.pss", mec);
            // Modo experimental da foto propria: "tex" = so o cj.tex.ps2.foto (5 texturas); "tudo" = textura + troca no script.
            // Vem de DISNEY_MOD_CJ_FOTO ou do conteudo de foto_na_faixa.txt (vazio = "tudo").
            std::string mode;
            if (const char* v = std::getenv("DISNEY_MOD_CJ_FOTO")) mode = v;
            else if (fs::is_regular_file(x.dir / "foto_na_faixa.txt", mec)) mode = "tudo";
            x.photo = mode == "tudo" && fs::is_regular_file(x.dir / "models" / "cj" / "cj.tex.ps2.foto", mec);
            wanted.push_back(std::move(x));
        }
        if (s.danteMod) {
            Extra x;
            x.sk = detail::kDanteSkater;
            x.dir = s.danteDir;
            std::error_code mec;
            x.music = fs::is_regular_file(x.dir / "musica" / "dante.wav", mec);
            x.video = fs::is_regular_file(x.dir / "video" / "dante.pss", mec);
            wanted.push_back(std::move(x));
        }
        for (auto& x : wanted) {
            const std::string tag = x.sk.tag;
            std::vector<std::string> leaves = {tag + ".skin.ps2", tag + ".tex.ps2", tag + ".cas.ps2"};
            if (x.sk.ownBoard)
                for (const char* ext : {"board.skin.ps2", "board.tex.ps2", "board.cas.ps2"}) leaves.push_back(tag + ext);
            for (const auto& leaf : leaves) {
                std::vector<uint8_t> bytes;
                std::ifstream f(x.dir / "models" / tag / (x.photo && leaf == "cj.tex.ps2" ? leaf + ".foto" : leaf), std::ios::binary);
                if (f) bytes.assign(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
                if (!bytes.empty()) x.files.emplace_back("models\\" + tag + "\\" + leaf, std::move(bytes));
            }
            if (x.files.size() != leaves.size()) {
                std::fprintf(stderr, "[mod-%s] corpo nao encontrado em %s; o mod nao foi aplicado\n", x.sk.tag, utf8(x.dir).c_str());
                x.files.clear();
            }
        }
        // as falas sao opcionais: sem arquivos em vozes/ o personagem fica com as vozes do Kid
        for (auto& x : wanted)
            for (const auto& name : modVoices(s, x.sk.tag))
                (name.find("_bail") != std::string::npos ? x.bail : x.trick).push_back(name);
        // Ensaio: cada personagem so entra se o perfil, a entrada da selecao e o ped do palco forem todos aplicaveis.
        std::vector<uint8_t> tricks, select, stage;
        const auto readQb = [&](const char* preName, const char* qbName, std::vector<uint8_t>& dest) {
            const HedEntry* e = lookup(preName);
            std::vector<uint8_t> raw;
            Pre pre;
            if (!e || !readRange(wad, e->offset, e->size, raw) || !parsePre(raw, pre)) return;
            for (auto& pe : pre.entries)
                if (lower(pe.name) == qbName && loadData(pe)) dest = pe.data;
        };
        readQb("\\pre\\qb.pre", "scripts\\disneytricks.qb", tricks);
        readQb("\\pre\\skateshop.pre", "levels\\skateshop\\skateshop_scripts.qb", select);
        readQb("\\pre\\skateshop.pre", "levels\\skateshop\\skateshop.qb", stage);
        for (auto& x : wanted) {
            if (x.files.empty()) continue;
            std::vector<uint8_t> t = tricks, sel = select, st = stage;
            if (detail::addCjSkaterProfile(t, x.sk) && detail::addCjAppearance(t, true, x.sk) &&
                detail::addCjSelectEntry(sel, x.music, x.photo, x.video, true, x.sk) && detail::addCjStagePed(st, true, x.sk)) {
                tricks = std::move(t);
                select = std::move(sel);
                stage = std::move(st);
                extras.push_back(std::move(x));
            } else {
                std::fprintf(stderr, "[mod-%s] scripts de personagens nao reconhecidos; o mod nao foi aplicado\n", x.sk.tag);
            }
        }
        if (!extras.empty()) {
            cjScn = lookup("\\pre\\skateshopscn.pre");
            std::vector<uint8_t> scnRaw;
            Pre scnPre;
            const int count = 14 + static_cast<int>(extras.size());
            if (cjScn && readRange(wad, cjScn->offset, cjScn->size, scnRaw) && parsePre(scnRaw, scnPre)) {
                // um unico slot de VRAM livre: com duas fotos ele e dividido ao meio; personagem sem foto.bin repete o cartao 0
                int photoCard = -1;
                bool split = false;
                std::vector<std::vector<uint8_t>> photos;
                for (size_t n = 0; n < extras.size(); ++n) {
                    std::ifstream ff(extras[n].dir / "foto.bin", std::ios::binary);
                    std::vector<uint8_t> fotoBin;
                    if (ff) fotoBin.assign(std::istreambuf_iterator<char>(ff), std::istreambuf_iterator<char>());
                    if (fotoBin.size() != 5120) continue;
                    if (photos.empty()) photoCard = 14 + static_cast<int>(n);
                    photos.push_back(std::move(fotoBin));
                }
                if (photos.size() == 2) {
                    photos[0] = detail::mergePhotos(photos[0], photos[1]);
                    split = true;
                }
                bool patched = false;
                for (auto& pe : scnPre.entries)
                    if (!photos.empty() && lower(pe.name) == "levels\\skateshop\\skateshop.tex.ps2" && loadData(pe) &&
                        detail::patchCjPhotoTexture(pe.data, photos[0])) {
                        pe.modified = true;
                        patched = true;
                    }
                if (!patched) { photoCard = -1; split = false; }
                for (auto& pe : scnPre.entries)
                    if (lower(pe.name) == "levels\\skateshop\\skateshop.geom.ps2" && loadData(pe) &&
                        detail::addCjDrum15(pe.data, photoCard >= 0 ? 0x3a20u : 0u, photoCard >= 0 ? 0x3fb1u : 0u, count, photoCard, split)) {
                        pe.modified = true;
                        cjDrum = true;
                    }
                if (cjDrum) cjDrumPre = buildPre(scnPre);
            }
            std::fprintf(stderr, "[mods] tambor de fotos com %d cartoes: %s\n", count, cjDrum ? "aplicado" : "nao aplicado (roleta com 14 faces)");
        }
    }
    if (cjDrum && cjScn && !cjDrumPre.empty()) add(*cjScn, std::move(cjDrumPre));
    std::vector<detail::ModSkater> missing;  // personagens de mod fora da selecao: ficam so com o perfil reserva
    for (const detail::ModSkater& sk : {detail::ModSkater{}, detail::kDanteSkater}) {
        if (std::none_of(extras.begin(), extras.end(), [&](const Extra& x) { return std::strcmp(x.sk.tag, sk.tag) == 0; }))
            missing.push_back(sk);
    }
    // Mod do CJ: as 5 animacoes de palco do ped (copias das do esqueleto do Kid, com o prefixo ".\\anims\\<nome>\\" que o jogo usa para
    // os peds do palco) entram no skateshop.pre, o mesmo pacote que guarda as animacoes dos outros peds.
    std::vector<PreEntry> cjPedAnims;
    if (!extras.empty()) {
        const HedEntry* ak = lookup("\\pre\\anims_kid.pre");
        std::vector<uint8_t> raw;
        Pre pre;
        if (ak && readRange(wad, ak->offset, ak->size, raw) && parsePre(raw, pre)) {
            for (const auto& x : extras)
                for (const char* leaf : {"default", "StandIdle", "Stage_Idle", "Stage_FidgetA", "Stage_FidgetB"})
                    for (const auto& src : pre.entries)
                        if (lower(src.name) == lower(std::string("anims\\kid\\") + leaf + ".ska.ps2")) {
                            PreEntry copy = src;
                            copy.name = std::string(".\\anims\\") + x.sk.tag + "ped\\" + leaf + ".ska.ps2";
                            copy.nameField.assign(copy.name.begin(), copy.name.end());
                            copy.nameField.push_back(0);
                            while (copy.nameField.size() & 3u) copy.nameField.push_back(0);
                            cjPedAnims.push_back(std::move(copy));
                        }
        }
        if (cjPedAnims.size() != 5 * extras.size())
            std::fprintf(stderr, "[mods] animacoes do Kid para os peds do palco incompletas (%zu)\n", cjPedAnims.size());
    }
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
            if (!translate && !mainMenu && !globalScripts) continue;
            if (!preHasQb(wad, e.offset, e.size)) continue;
            std::vector<uint8_t> raw;
            Pre pre;
            if (!readRange(wad, e.offset, e.size, raw) || !parsePre(raw, pre)) continue;
            int replaced = 0, files = 0, wide = 0;
            bool quit = false, cj = false, cjFallback = false, coop = false;
            bool ok = true;
            for (auto& pe : pre.entries) {
                const std::string low = lower(pe.name);
                if (low.size() < 3 || low.compare(low.size() - 3, 3, ".qb") != 0) continue;
                const bool camera = s.widescreen && globalScripts && low == "scripts\\camera.qb";
                const bool gameflow = s.widescreen && globalScripts && low == "scripts\\gameflow.qb";
                const bool menu = mainMenu && low == "levels\\skateshop\\skateshop_scripts.qb";
                const bool cjProfiles = !extras.empty() && globalScripts && low == "scripts\\disneytricks.qb";
                const bool coopMenu = s.coopScore && globalScripts && low == "scripts\\gamemenu.qb";
                const bool voiceQb = !extras.empty() && globalScripts && low == "scripts\\bails.qb";
                const bool trickQb = !extras.empty() && globalScripts &&
                                     (low == "scripts\\airtricks.qb" || low == "scripts\\grindscripts.qb" ||
                                      low == "scripts\\liptricks.qb" || low == "scripts\\manualtricks.qb");
                // gamemenu.qb fica de fora: sem `case cj` o menu de fases mostra ao CJ todas as fases; com ele, so a faixa do Kid.
                const bool cjNames = !extras.empty() && globalScripts && low == "scripts\\goal_utilities.qb";
                const bool cjSelect = !extras.empty() && menu;
                const bool cjStage = !extras.empty() && mainMenu && low == "levels\\skateshop\\skateshop.qb";
                // Sem o mod (desligado ou nao aplicado), um save feito com o personagem ainda pede o perfil dele: sem ele o
                // jogo carrega sem personagem. O perfil continua existindo, com o corpo e a prancha do Kid e fora da selecao.
                const bool fallbackProfile = !missing.empty() && globalScripts && low == "scripts\\disneytricks.qb";
                const bool fallbackNames = !missing.empty() && globalScripts && low == "scripts\\goal_utilities.qb";
                if (!translate && !camera && !gameflow && !menu && !cjProfiles && !cjStage && !voiceQb && !trickQb && !cjNames &&
                    !fallbackProfile && !fallbackNames && !coopMenu) continue;
                if (!loadData(pe)) { ok = false; break; }
                // antes da traducao, para os textos novos tambem serem traduzidos
                if (menu && s.portMenu && detail::addQuitGameOption(pe.data)) {
                    pe.modified = true;
                    quit = true;
                }
                if (menu && s.coopScore && detail::renameCoopMainMenu(pe.data)) pe.modified = true;
                if (coopMenu && detail::addCoopMenuOption(pe.data, s.coopScore)) {
                    pe.modified = true;
                    coop = true;
                }
                bool touched = false;
                for (const auto& x : extras) {
                    if (cjProfiles && detail::addCjSkaterProfile(pe.data, x.sk) && detail::addCjAppearance(pe.data, true, x.sk)) touched = true;
                    if (cjSelect && detail::addCjSelectEntry(pe.data, x.music, x.photo, x.video, cjDrum, x.sk)) touched = true;
                    if (cjStage && detail::addCjStagePed(pe.data, true, x.sk)) touched = true;
                    if (cjNames && detail::addCjNameCases(pe.data, x.sk) > 0) touched = true;
                    if (voiceQb && !x.bail.empty() && detail::addCjBailVoice(pe.data, x.bail, x.sk)) touched = true;
                    if (trickQb && !x.trick.empty() && detail::addCjTrickVoice(pe.data, x.trick, low == "scripts\\airtricks.qb", x.sk) > 0) touched = true;
                }
                // depois dos personagens de mod: libera a escolha deles na tela dividida
                if (cjSelect && touched && detail::unlockModSkatersInSplitScreen(pe.data))
                    std::fputs("[mods] personagens de mod liberados na tela dividida\n", stderr);
                if (touched) {
                    pe.modified = true;
                    cj = true;
                }
                for (const auto& sk : missing) {
                    if ((fallbackProfile && detail::addCjFallbackProfile(pe.data, sk)) ||
                        (fallbackNames && detail::addCjNameCases(pe.data, sk) > 0)) {
                        pe.modified = true;
                        cjFallback = true;
                    }
                }
                if (translate) {
                    const int before = replaced;
                    if (!translateQb(pe.name, pe.data, tr, replaced)) { ok = false; break; }
                    if (replaced != before) { pe.modified = true; ++files; }
                }
                if ((camera && detail::widenStandardCamera(pe.data, s.aspect)) ||
                    (gameflow && detail::applyWidescreenOnLevelStart(pe.data, s.aspect))) {
                    pe.modified = true;
                    ++wide;
                }
            }
            if (!ok) { logf("%s nao foi reconstruido; fica o original", n.c_str()); continue; }
            if (mainMenu && cj && cjPedAnims.size() == 5 * extras.size())
                for (const auto& a : cjPedAnims) pre.entries.push_back(a);
            if (s.widescreen && globalScripts) {
                // opcao nativa do port: so usa a reconstrucao do qb.pre feita aqui, por isso o prefixo proprio
                if (wide == 2) std::fputs("[widescreen] 16:9 aplicado aos scripts de camera\n", stderr);
                else std::fprintf(stderr, "[widescreen] so %d de 2 scripts reconhecidos; a camera pode ficar em 4:3\n", wide);
            }
            if (mainMenu && s.portMenu) {
                if (quit) std::fputs("[sair-do-jogo] opcao adicionada ao menu principal\n", stderr);
                else std::fputs("[sair-do-jogo] menu principal nao reconhecido; fica sem a opcao\n", stderr);
            }
            if (cj) std::fputs("[mods] personagens de mod cadastrados nos scripts\n", stderr);
            if (cjFallback) std::fputs("[mods] mod desligado: perfil mantido com o corpo do Kid para saves que o usam\n", stderr);
            if (s.coopScore && globalScripts)
                std::fputs(coop ? "[mod-coop] opcao da disputa de pontos adicionada ao menu de dois jogadores\n"
                                : "[mod-coop] gamemenu.qb nao reconhecido; o menu fica sem a opcao\n", stderr);
            if (!files && !wide && !quit && !cj && !cjFallback && !coop) continue;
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

    // Mod do CJ: o corpo vai no pacote de animacoes do Kid, que o jogo carrega justo antes de montar o modelo
    // (load_pro_skater: anims_<first_name>.pre), e no dos peds do palco (skateshopped.pre).
    if (!extras.empty()) {
      for (const char* target : {"\\pre\\anims_kid.pre", "\\pre\\skateshopped.pre"}) {
        const HedEntry* e = lookup(target);
        std::vector<uint8_t> raw;
        Pre pre;
        if (e && readRange(wad, e->offset, e->size, raw) && parsePre(raw, pre)) {
            for (const auto& x : extras) for (const auto& file : x.files) {
                PreEntry pe;
                pe.name = file.first;
                pe.nameField.assign(pe.name.begin(), pe.name.end());
                pe.nameField.push_back(0);
                while (pe.nameField.size() & 3u) pe.nameField.push_back(0);
                pe.dsz = static_cast<uint32_t>(file.second.size());
                pe.csz = 0;
                pe.blob = file.second;
                pre.entries.push_back(std::move(pe));
            }
            add(*e, buildPre(pre));
            std::fprintf(stderr, "[mods] corpo dos personagens acrescentado a %s (%zu bytes)\n", target, s.overlays.back().bytes.size());
        } else {
            std::fprintf(stderr, "[mods] %s nao encontrado; os personagens de mod nao vao aparecer\n", target);
        }
      }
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
        int added = 0, fonts = 0, art = 0, icons = 0;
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
            // Botoes do PS2 passam a seguir o aparelho em uso (button_icons.h); vale para todos os idiomas.
            if (DisneyIcons::enabled() && low.find("\\buttonsps2.") != std::string::npos) {
                if (loadData(pe) && DisneyIcons::prepareFont(pe.data)) { pe.modified = true; ++icons; }
                else logf("fonte de botoes nao reconhecida: %s", pe.name.c_str());
                continue;
            }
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
        if (fonts || art || icons) {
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

// The camera for a picture of this shape. 16:9 is the game's own widescreen instruction; for other shapes the
// angle is a number instead of a name (same size), keeping the 72 degrees of 4:3 vertically.
std::vector<uint8_t> setScreenFor(float aspect)
{
    std::vector<uint8_t> line(std::begin(kSetScreenWide), std::end(kSetScreenWide));
    if (std::fabs(aspect - 16.0f / 9.0f) < 0.01f) return line;
    const float angle = 2.0f * std::atan(std::tan(36.0f * 3.14159265f / 180.0f) * aspect * 0.75f) * 180.0f / 3.14159265f;
    std::memcpy(line.data() + 12, &aspect, 4);
    line[line.size() - 5] = 0x1A;
    std::memcpy(line.data() + line.size() - 4, &angle, 4);
    return line;
}
} // namespace

bool widenStandardCamera(std::vector<uint8_t>& qb, float aspect)
{
    const std::vector<uint8_t> line = setScreenFor(aspect);
    const auto it = std::search(qb.begin(), qb.end(), std::begin(kSetScreenStandard), std::end(kSetScreenStandard));
    if (it == qb.end()) return false;
    std::copy(line.begin(), line.end(), it);
    // A save with the game's widescreen option on uses the 16:9 script: give it the same shape.
    if (line != std::vector<uint8_t>(std::begin(kSetScreenWide), std::end(kSetScreenWide)))
        for (auto at = qb.begin();
             (at = std::search(at, qb.end(), std::begin(kSetScreenWide), std::end(kSetScreenWide))) != qb.end();)
            at = std::copy(line.begin(), line.end(), at);
    return true;
}

bool applyWidescreenOnLevelStart(std::vector<uint8_t>& qb, float aspect)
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
    std::vector<uint8_t> line = setScreenFor(aspect);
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

namespace {
bool qbIsName(const std::vector<uint8_t>& qb, const QbToken& t, uint32_t checksum)
{
    return t.type == 0x16 && rd32(&qb[t.start + 1]) == checksum;
}

// Acha "<nome> = [ ... ]" (permitindo marcas de linha entre o '=' e o '[') e devolve os indices dos tokens '[' e ']'.
bool qbFindArray(const std::vector<uint8_t>& qb, const std::vector<QbToken>& toks, uint32_t checksum, size_t& open,
                 size_t& close)
{
    for (size_t i = 0; i + 2 < toks.size(); ++i) {
        if (!qbIsName(qb, toks[i], checksum) || toks[i + 1].type != 0x07) continue;
        size_t k = i + 2;
        while (k < toks.size() && toks[k].type == 0x02) ++k;
        if (k >= toks.size() || toks[k].type != 0x05) continue;
        int depth = 0;
        for (size_t m = k; m < toks.size(); ++m) {
            const uint8_t t = toks[m].type;
            if (t == 0x03 || t == 0x05) ++depth;
            else if (t == 0x04 || t == 0x06) {
                if (--depth == 0) { open = k; close = m; return true; }
            }
        }
    }
    return false;
}

// Os elementos "{ ... }" do primeiro nivel de um array: indices dos tokens '{' e '}'.
std::vector<std::pair<size_t, size_t>> qbElements(const std::vector<QbToken>& toks, size_t open, size_t close)
{
    std::vector<std::pair<size_t, size_t>> out;
    int depth = 0;
    size_t begin = 0;
    for (size_t m = open; m <= close; ++m) {
        const uint8_t t = toks[m].type;
        if (t == 0x03 || t == 0x05) {
            if (++depth == 2 && t == 0x03) begin = m;
        } else if (t == 0x04 || t == 0x06) {
            if (depth-- == 2 && t == 0x04) out.emplace_back(begin, m);
        }
    }
    return out;
}

// Copia os bytes de um elemento trocando strings e o valor de "Name". `unlock` poe is_locked = 0.
std::vector<uint8_t> qbCloneElement(const std::vector<uint8_t>& qb, const std::vector<QbToken>& toks, size_t first,
                                    size_t last, const std::vector<std::pair<std::string, std::string>>& strings,
                                    uint32_t nameFrom, uint32_t nameTo, bool unlock,
                                    const std::vector<std::pair<uint32_t, uint32_t>>& swaps = {},
                                    const std::vector<std::pair<uint32_t, uint32_t>>& ints = {})
{
    const uint32_t nameKey = QbWriter::checksum("Name"), lockedKey = QbWriter::checksum("is_locked");
    std::vector<uint8_t> out;
    for (size_t i = first; i <= last; ++i) {
        const QbToken& t = toks[i];
        const bool afterAssign = i >= first + 2 && toks[i - 1].type == 0x07;
        if (t.type == 0x1B || t.type == 0x1C) {
            const std::string text(reinterpret_cast<const char*>(&qb[t.start + 5]), t.end - t.start - 6);
            bool replaced = false;
            for (const auto& [from, to] : strings)
                if (text == from) {
                    out.push_back(t.type);
                    wr32(out, static_cast<uint32_t>(to.size() + 1));
                    out.insert(out.end(), to.begin(), to.end());
                    out.push_back(0);
                    replaced = true;
                    break;
                }
            if (replaced) continue;
        } else if (t.type == 0x16 && afterAssign && qbIsName(qb, toks[i - 2], nameKey) && rd32(&qb[t.start + 1]) == nameFrom) {
            out.push_back(0x16);
            wr32(out, nameTo);
            continue;
        } else if (t.type == 0x16) {
            const uint32_t ck = rd32(&qb[t.start + 1]);
            bool swapped = false;
            for (const auto& [from, to] : swaps)
                if (ck == from) {
                    out.push_back(0x16);
                    wr32(out, to);
                    swapped = true;
                    break;
                }
            if (swapped) continue;
        } else if (unlock && t.type == 0x17 && afterAssign && qbIsName(qb, toks[i - 2], lockedKey)) {
            out.push_back(0x17);
            wr32(out, 0);
            continue;
        } else if (t.type == 0x17 && afterAssign) {
            bool forced = false;
            for (const auto& [key, value] : ints)
                if (qbIsName(qb, toks[i - 2], key)) {
                    out.push_back(0x17);
                    wr32(out, value);
                    forced = true;
                    break;
                }
            if (forced) continue;
        }
        out.insert(out.end(), qb.begin() + t.start, qb.begin() + t.end);
    }
    return out;
}
} // namespace

// Mod do CJ, parte 1: perfil do personagem em master_skater_list (scripts\disneytricks.qb). O perfil novo e uma copia
// do ultimo (o "Kid", esqueleto humano) com nome "cj" e aparencia "appearance_cj": ele joga com o esqueleto, as
// animacoes e os truques do Kid, mas com o corpo proprio (models/cj/cj.skin).
bool addCjSkaterProfile(std::vector<uint8_t>& qb, const ModSkater& m)
{
    std::vector<QbToken> toks;
    size_t open = 0, close = 0;
    if (!tokenizeQb(qb, toks) || !qbFindArray(qb, toks, QbWriter::checksum("master_skater_list"), open, close)) return false;
    const auto elements = qbElements(toks, open, close);
    if (elements.size() < 13 || elements.size() > 14) return false;  // 14: ja ha um personagem de mod
    const auto [first, last] = elements[12];
    const std::vector<uint8_t> kidName = QbWriter().text("Kid").bytes;
    if (std::search(qb.begin() + toks[first].start, qb.begin() + toks[last].end, kidName.begin(), kidName.end()) ==
        qb.begin() + toks[last].end)
        return false;  // o 13o elemento nao e o do Kid: formato inesperado
    const std::string appearance = std::string("appearance_") + m.tag;
    const std::vector<uint8_t> clone =
        qbCloneElement(qb, toks, first, last, {{"Kid", m.display}, {"Anytown, USA", m.hometown}},
                       QbWriter::checksum("kid"), QbWriter::checksum(m.tag), false,
                       {{QbWriter::checksum("appearance_kid"), QbWriter::checksum(appearance.c_str())}},
                       // como os 12 personagens do jogo: perfil "pro" (nao e uma ficha de CAK editavel)
                       {{QbWriter::checksum("is_pro"), 1}, {QbWriter::checksum("is_head_locked"), 1}, {QbWriter::checksum("is_locked"), 1}});
    qb.insert(qb.begin() + toks[close].start, clone.begin(), clone.end());
    return true;
}

// Perfil e aparencia juntos, com os modelos do Kid: tudo ou nada, para o disneytricks.qb nunca ficar pela metade.
bool addCjFallbackProfile(std::vector<uint8_t>& qb, const ModSkater& m)
{
    std::vector<uint8_t> patched = qb;
    if (!addCjSkaterProfile(patched, m) || !addCjAppearance(patched, false, m)) return false;
    qb = std::move(patched);
    return true;
}

// Mod do CJ, parte 1c: o perfil novo tem `Name = cj`, e alguns scripts escolhem valores com `switch <Name>` /
// `case kid` (tipo das moedas das 25, texto do "Super", botoes dos especiais, fases liberadas na loja). Sem um
// `case cj` a variavel fica sem valor: na coleta das moedas o painel mostrava "Default panel message". Cada
// `case kid` ganha antes dele uma copia do bloco como `case cj`. Devolve quantos blocos foram copiados.
int addCjNameCases(std::vector<uint8_t>& qb, const ModSkater& m)
{
    std::vector<QbToken> toks;
    if (!tokenizeQb(qb, toks)) return 0;
    const uint32_t kid = QbWriter::checksum("kid"), cj = QbWriter::checksum(m.tag);
    std::vector<std::pair<size_t, std::vector<uint8_t>>> inserts;  // posicao no original, bloco novo
    for (size_t i = 0; i + 1 < toks.size(); ++i) {
        if (toks[i].type != 0x3E || !qbIsName(qb, toks[i + 1], kid)) continue;
        // o bloco vai ate o proximo case/default/endswitch do mesmo switch
        size_t end = i + 2;
        for (int depth = 0; end < toks.size(); ++end) {
            const uint8_t t = toks[end].type;
            if (depth == 0 && (t == 0x3D || t == 0x3E || t == 0x3F)) break;
            if (t == 0x3C) ++depth;
            else if (t == 0x3D) --depth;
        }
        if (end >= toks.size()) return 0;
        std::vector<uint8_t> block(qb.begin() + toks[i].start, qb.begin() + toks[end].start);
        put32(&block[toks[i + 1].start - toks[i].start + 1], cj);
        inserts.emplace_back(toks[i].start, std::move(block));
    }
    for (auto it = inserts.rbegin(); it != inserts.rend(); ++it)
        qb.insert(qb.begin() + static_cast<std::ptrdiff_t>(it->first), it->second.begin(), it->second.end());
    return static_cast<int>(inserts.size());
}

// Mod do CJ, parte 1b: "appearance_cj" (corpo CJBody + prancha do Kid, escala do Kid) e a entrada CJBody na tabela de
// corpos ("body = [ ... ]"), apontando para models/cj/cj.skin. Copias das entradas do Kid.
bool addCjAppearance(std::vector<uint8_t>& qb, bool customBody, const ModSkater& m)
{
    const std::string bodyId = std::string(m.display) + "Body", boardId = std::string(m.display) + "Board";
    const std::string appearance = std::string("appearance_") + m.tag;
    const std::string skin = std::string("models/") + m.tag + "/" + m.tag + ".skin";
    const std::string boardSkin = std::string("models/") + m.tag + "/" + m.tag + "board.skin";
    std::vector<QbToken> toks;
    size_t open = 0, close = 0;
    if (!tokenizeQb(qb, toks) || toks.empty() || toks.back().type != 0x00) return false;
    if (!qbFindArray(qb, toks, QbWriter::checksum("body"), open, close)) return false;
    const uint32_t kidBody = QbWriter::checksum("KidBody"), cjBody = QbWriter::checksum(bodyId.c_str());
    const uint32_t kidBoard = QbWriter::checksum("KidBoard"), cjBoard = QbWriter::checksum(boardId.c_str());
    size_t pick = static_cast<size_t>(-1);
    for (const auto& [b, e] : qbElements(toks, open, close))
        for (size_t i = b; i <= e; ++i)
            if (qbIsName(qb, toks[i], kidBody) && toks[i - 1].type == 0x07) pick = b;
    if (pick == static_cast<size_t>(-1)) return false;
    size_t pickEnd = pick;
    while (toks[pickEnd].type != 0x04) ++pickEnd;
    const std::vector<uint8_t> bodyClone =
        qbCloneElement(qb, toks, pick, pickEnd,
                       customBody ? std::vector<std::pair<std::string, std::string>>{{"Kid", m.display}, {"models/boy/boy.skin", skin}}
                                  : std::vector<std::pair<std::string, std::string>>{{"Kid", m.display}},
                       0, 0, false,
                       {{kidBody, cjBody}});

    // "appearance_kid = { ... }" no primeiro nivel
    const uint32_t kidApp = QbWriter::checksum("appearance_kid");
    size_t a = 0;
    for (; a + 2 < toks.size(); ++a)
        if (qbIsName(qb, toks[a], kidApp) && toks[a + 1].type == 0x07) break;
    if (a + 2 >= toks.size()) return false;
    size_t aOpen = a + 2;
    while (aOpen < toks.size() && toks[aOpen].type == 0x02) ++aOpen;
    if (toks[aOpen].type != 0x03) return false;
    int depth = 0;
    size_t aEnd = aOpen;
    for (; aEnd < toks.size(); ++aEnd) {
        if (toks[aEnd].type == 0x03) ++depth;
        else if (toks[aEnd].type == 0x04 && --depth == 0) break;
    }
    if (aEnd >= toks.size()) return false;
    std::vector<uint8_t> appClone =
        qbCloneElement(qb, toks, a, aEnd, {}, 0, 0, false,
                       m.ownBoard ? std::vector<std::pair<uint32_t, uint32_t>>{{kidApp, QbWriter::checksum(appearance.c_str())}, {kidBody, cjBody}, {kidBoard, cjBoard}}
                             : std::vector<std::pair<uint32_t, uint32_t>>{{kidApp, QbWriter::checksum(appearance.c_str())}, {kidBody, cjBody}});
    appClone.push_back(0x01);

    // Prancha do CJ na tabela "board" (cada ped/skater carrega corpo e prancha): a propria (models/cj/cjboard.skin) ou,
    // sem o mod, um apelido da do Kid. O save guarda "CJBoard" no perfil, entao a entrada precisa existir nos dois casos.
    std::vector<uint8_t> boardClone;
    size_t boardClose = 0;
    if (m.ownBoard) {
        size_t bo = 0, bc = 0;
        if (!qbFindArray(qb, toks, QbWriter::checksum("board"), bo, bc)) return false;
        size_t bpick = static_cast<size_t>(-1);
        for (const auto& [b, e] : qbElements(toks, bo, bc))
            for (size_t i = b; i <= e; ++i)
                if (qbIsName(qb, toks[i], kidBoard) && toks[i - 1].type == 0x07) bpick = b;
        if (bpick == static_cast<size_t>(-1)) return false;
        size_t bend = bpick;
        while (toks[bend].type != 0x04) ++bend;
        boardClone =
            qbCloneElement(qb, toks, bpick, bend,
                           customBody ? std::vector<std::pair<std::string, std::string>>{{"Kid", m.display}, {"models/boy/BoyBoard.skin", boardSkin}}
                                      : std::vector<std::pair<std::string, std::string>>{{"Kid", m.display}},
                           0, 0, false, {{kidBoard, cjBoard}});
        boardClose = toks[bc].start;
    }

    // de tras para frente (posicoes decrescentes)
    std::vector<std::pair<size_t, const std::vector<uint8_t>*>> ins = {{toks.back().start, &appClone}, {toks[close].start, &bodyClone}};
    if (m.ownBoard) ins.emplace_back(boardClose, &boardClone);
    std::sort(ins.begin(), ins.end(), [](const auto& x, const auto& y) { return x.first > y.first; });
    for (const auto& [pos, bytes] : ins) qb.insert(qb.begin() + static_cast<std::ptrdiff_t>(pos), bytes->begin(), bytes->end());
    return true;
}

// Mod do CJ: foto propria no cartao novo. No skateshop.tex.ps2 (secao 0x18e3a5f7, 28 texturas) a bola de basquete (hash 0x5e53c668, 64x64 PSMT8,
// slot TBP 0x3a20 / CBP 0x3fb1) e o unico 64x64 do banco que nao e foto de personagem; seu registro (CLUT RGBA8 de 1024 bytes + 4096 indices de baixo
// para cima, o mesmo formato de foto.bin) e regravado com a foto do CJ e o cartao novo aponta para esse slot (addCjDrum15).
bool patchCjPhotoTexture(std::vector<uint8_t>& tex, const std::vector<uint8_t>& foto)
{
    constexpr uint32_t kBall = 0x5e53c668u;
    if (foto.size() != 5120 || tex.size() != 1600320) return false;
    size_t at = 0;
    int found = 0;
    for (size_t o = 0x144000; o + 32 + 5120 <= tex.size(); o += 16)
        if (rd32(&tex[o]) == kBall && rd32(&tex[o + 4]) == 6 && rd32(&tex[o + 8]) == 6 && rd32(&tex[o + 12]) == 0x13) { at = o; ++found; }
    if (found != 1) return false;
    std::memcpy(&tex[at + 32], foto.data(), foto.size());
    return true;
}

// Duas fotos no unico slot de VRAM livre: cada foto.bin (CLUT de 256 cores + 64x64 indices) vira uma metade de 64x32 (media de
// duas linhas); `first` ocupa as linhas 0..31 (t de 0 a 0,5) e `second` as linhas 32..63. A paleta comum sai por corte mediano.
std::vector<uint8_t> mergePhotos(const std::vector<uint8_t>& first, const std::vector<uint8_t>& second)
{
    if (first.size() != 5120 || second.size() != 5120) return {};
    std::vector<std::array<int, 3>> px;
    px.reserve(4096);
    for (const auto* src : {&first, &second})
        for (int y = 0; y < 32; ++y)
            for (int x = 0; x < 64; ++x) {
                std::array<int, 3> c{};
                for (int k = 0; k < 3; ++k)
                    c[k] = ((*src)[(*src)[1024 + (2 * y) * 64 + x] * 4 + k] + (*src)[(*src)[1024 + (2 * y + 1) * 64 + x] * 4 + k] + 1) / 2;
                px.push_back(c);
            }
    std::vector<std::vector<int>> boxes(1);
    for (int i = 0; i < 4096; ++i) boxes[0].push_back(i);
    while (boxes.size() < 256) {
        size_t best = 0;
        int bestAxis = 0, bestRange = 0;
        for (size_t b = 0; b < boxes.size(); ++b)
            for (int k = 0; k < 3; ++k) {
                int lo = 255, hi = 0;
                for (int i : boxes[b]) { lo = std::min(lo, px[i][k]); hi = std::max(hi, px[i][k]); }
                if (hi - lo > bestRange) { bestRange = hi - lo; best = b; bestAxis = k; }
            }
        if (!bestRange) break;
        std::vector<int> box = std::move(boxes[best]);
        std::sort(box.begin(), box.end(), [&](int a, int b) { return px[a][bestAxis] < px[b][bestAxis]; });
        const auto mid = box.begin() + static_cast<std::ptrdiff_t>(box.size() / 2);
        boxes[best].assign(box.begin(), mid);
        boxes.emplace_back(mid, box.end());
    }
    std::vector<uint8_t> out(5120, 0);
    for (size_t b = 0; b < boxes.size(); ++b) {
        for (int k = 0; k < 3; ++k) {
            long sum = 0;
            for (int i : boxes[b]) sum += px[i][k];
            out[4 * b + k] = static_cast<uint8_t>(sum / static_cast<long>(boxes[b].size()));
        }
        out[4 * b + 3] = 0x80;
        for (int i : boxes[b]) out[1024 + i] = static_cast<uint8_t>(b);
    }
    return out;
}

// Tambor de fotos com 15 cartoes (SkateShop.geom.ps2). O grupo "movie_strip" (hash 0xaeffa246) e um anel de 14 cartoes planos, cada um
// tangente ao anel (raio ~85,4): no de 0x60 bytes (esfera de corte x,y,z,r em +0x00, meia-caixa em +0x10, flags em +0x1c, ponteiro do
// pacote VIF em +0x20, irmao em +0x28, chave do banco de texturas em +0x2c), com 4 vertices s16 (1/16) relativos ao centro do cartao. O cartao
// da frente (indice 6, Woody) e o unico de outro banco de texturas; os demais ficam a 360/14 graus dele, na ordem dos indices.
// Aqui os 14 passam a ficar a 360/15 graus (largura do cartao = 2*R*tan(pi/15)) e um cartao novo, copia do indice 0, entra no fim da
// cadeia como indice 14. Os ponteiros do arquivo sao relativos a 0x10, entao nada mais muda de lugar.
bool addCjDrum15(std::vector<uint8_t>& g, uint32_t photoTbp, uint32_t photoCbp, int count, int photoCard, bool split)
{
    if (count < 15 || count > 16) return false;
    constexpr uint32_t kBase = 0x10, kStrip = 0xaeffa246u, kNone = 0xffffffffu;
    if (g.size() < 0x200 || (g.size() & 3u) != 0) return false;
    const auto u = [&](size_t o) { return o + 4 <= g.size() ? rd32(&g[o]) : kNone; };
    const auto fl = [&](size_t o) { float v = 0; if (o + 4 <= g.size()) std::memcpy(&v, &g[o], 4); return v; };
    const auto putf = [&](size_t o, float v) { std::memcpy(&g[o], &v, 4); };
    const auto s16 = [&](size_t o) { int16_t v = 0; std::memcpy(&v, &g[o], 2); return v; };
    const auto puts16 = [&](size_t o, int v) { const int16_t x = static_cast<int16_t>(v); std::memcpy(&g[o], &x, 2); };

    // acha o grupo movie_strip percorrendo a arvore (filho +0x20 so quando flags&2 == 0, irmao +0x28)
    size_t grp = 0, visited = 0;
    std::vector<size_t> stack{kBase + u(kBase)};
    while (!stack.empty() && !grp && visited++ < 4000) {
        size_t n = stack.back(); stack.pop_back();
        while (n && n + 0x60 <= g.size() && visited++ < 4000) {
            if (u(n + 0x30) == kStrip && (u(n + 0x1c) & 7u) == 5u) { grp = n; break; }
            if (!(u(n + 0x1c) & 2u) && u(n + 0x20) != kNone) stack.push_back(kBase + u(n + 0x20));
            const uint32_t sib = u(n + 0x28);
            n = sib == kNone ? 0 : kBase + sib;
        }
    }
    if (!grp || u(grp + 0x20) == kNone) return false;
    std::vector<size_t> chain;
    for (size_t n = kBase + u(grp + 0x20); n && n + 0x60 <= g.size() && chain.size() < 64;) {
        chain.push_back(n);
        const uint32_t sib = u(n + 0x28);
        n = sib == kNone ? 0 : kBase + sib;
    }
    struct Card { size_t node, pack, vtx; double psi, radius; };
    std::vector<Card> cards;
    for (size_t n : chain) {
        if (u(n + 0x20) == kNone) continue;
        const size_t pack = kBase + u(n + 0x20);
        if (pack + 0xe0 > g.size()) return false;
        size_t vtx = 0;
        for (size_t k = pack; k + 4 <= pack + 0xe0 - 0x24; ++k)
            if (g[k] == 0x09 && g[k + 1] == 0x80 && g[k + 2] == 0x04 && g[k + 3] == 0x6d) { vtx = k; break; }
        if (!vtx) continue;  // o anel de fundo (56 vertices) nao e cartao
        const double cx = fl(n), cz = fl(n + 8);
        cards.push_back({n, pack, vtx, std::atan2(cz, cx) * 180.0 / 3.14159265358979323846, std::hypot(cx, cz)});
    }
    if (cards.size() != 14) return false;
    // carta da frente: a unica com chave de banco diferente
    size_t front = cards.size();
    for (size_t i = 0; i < cards.size(); ++i) {
        int same = 0;
        for (const auto& c : cards) same += u(c.node + 0x2c) == u(cards[i].node + 0x2c);
        if (same == 1) { if (front != cards.size()) return false; front = i; }
    }
    if (front == cards.size()) return false;
    const double step = 360.0 / 14.0, newStep = 360.0 / count, pi = 3.14159265358979323846;
    std::vector<int> byIdx(14, -1);
    for (size_t i = 0; i < cards.size(); ++i) {
        const double raw = (cards[front].psi - cards[i].psi) / step;
        const long r = std::lround(raw);
        if (std::fabs(raw - static_cast<double>(r)) > 0.05) return false;
        const int idx = static_cast<int>(((r + 6) % 14 + 14) % 14);  // -6..7 -> indice 0..13 (frente = 6)
        if (byIdx[idx] != -1) return false;
        byIdx[idx] = static_cast<int>(i);
    }
    // cada cartao novo e copia do indice 0 e vai ao fim do arquivo (no de 0x60 bytes e pacote de 0xe0, alinhados a 16)
    size_t last = chain.back();
    if (u(last + 0x28) != kNone || (g.size() & 15u) != 0) return false;
    const Card c0 = cards[static_cast<size_t>(byIdx[0])];
    const std::vector<uint8_t> nodeCopy0(g.begin() + static_cast<std::ptrdiff_t>(c0.node), g.begin() + static_cast<std::ptrdiff_t>(c0.node) + 0x60);
    const std::vector<uint8_t> packCopy(g.begin() + static_cast<std::ptrdiff_t>(c0.pack), g.begin() + static_cast<std::ptrdiff_t>(c0.pack) + 0xe0);
    for (int extra = 14; extra < count; ++extra) {
        const size_t newNode = g.size(), newPack = g.size() + 0x60;
        g.insert(g.end(), nodeCopy0.begin(), nodeCopy0.end());
        g.insert(g.end(), packCopy.begin(), packCopy.end());
        put32(&g[newNode + 0x20], static_cast<uint32_t>(newPack - kBase));
        put32(&g[newNode + 0x28], kNone);
        put32(&g[last + 0x28], static_cast<uint32_t>(newNode - kBase));
        last = newNode;
        if (photoTbp && (extra == photoCard || (split && extra == photoCard + 1))) {
            // textura propria: o cartao aponta para o slot de VRAM da bola de basquete (64x64 PSMT8 do mesmo banco 0x18e3a5f7), cujos pixels o mod
            // regrava com a foto do personagem (patchCjPhotoTexture). TEX0 fica em +0x40 do pacote: TBP0 = bits 0..13, CBP = bits 37..50.
            uint64_t tex0;
            std::memcpy(&tex0, &g[newPack + 0x40], 8);
            tex0 = (tex0 & ~((uint64_t{0x3fff}) | (uint64_t{0x3fff} << 37))) | (photoTbp & 0x3fffu) | (static_cast<uint64_t>(photoCbp & 0x3fffu) << 37);
            std::memcpy(&g[newPack + 0x40], &tex0, 8);
            if (split) {  // cada cartao mostra so a sua metade: t (s16/4096, 4 pares ST no UNPACK V2-16) vai para [0; 0,5] ou [0,5; 1]
                size_t st = newPack;
                while (st + 4 + 16 <= newPack + 0xe0 && rd32(&g[st]) != 0x65048007u) st += 4;
                if (st + 4 + 16 > newPack + 0xe0) return false;
                const double base = extra == photoCard ? 0.0 : 0.5;
                for (int v = 0; v < 4; ++v) {
                    int16_t t = 0;
                    std::memcpy(&t, &g[st + 4 + 4 * v + 2], 2);
                    const double half = base + 0.5 / 64.0 + std::clamp(t / 4096.0, 0.0, 1.0) * (0.5 - 1.0 / 64.0);
                    const int16_t q = static_cast<int16_t>(std::lround(half * 4096.0));
                    std::memcpy(&g[st + 4 + 4 * v + 2], &q, 2);
                }
            }
        }
        cards.push_back({newNode, newPack, newPack + (c0.vtx - c0.pack), 0.0, c0.radius});
        byIdx.push_back(static_cast<int>(cards.size()) - 1);
    }

    const double psiFront = cards[front].psi;
    for (size_t idx = 0; idx < byIdx.size(); ++idx) {
        const Card& c = cards[static_cast<size_t>(byIdx[idx])];
        const double R = c.radius, hw = R * std::tan(pi / count);
        const double ps = (psiFront - newStep * (static_cast<double>(idx) - 6.0)) * pi / 180.0, tau = ps + pi / 2.0;
        const double cy = fl(c.node + 4), hy = fl(c.node + 0x14);
        const int vx = static_cast<int>(std::lround(hw * std::cos(tau) * 16.0)), vz = static_cast<int>(std::lround(hw * std::sin(tau) * 16.0));
        putf(c.node, static_cast<float>(R * std::cos(ps)));
        putf(c.node + 4, static_cast<float>(cy));
        putf(c.node + 8, static_cast<float>(R * std::sin(ps)));
        putf(c.node + 0xc, static_cast<float>(std::hypot(hw, hy)));
        putf(c.node + 0x10, static_cast<float>(std::abs(vx) / 16.0));
        putf(c.node + 0x18, static_cast<float>(std::abs(vz) / 16.0));
        static const int sx[4] = {1, -1, 1, -1};
        for (int v = 0; v < 4; ++v) {
            const size_t o = c.vtx + 4 + 8 * static_cast<size_t>(v);
            const int y = s16(o + 2), w = s16(o + 6);
            puts16(o, sx[v] * vx);
            puts16(o + 2, y);
            puts16(o + 4, sx[v] * vz);
            puts16(o + 6, w);
        }
    }

    // anel de fundo (bordas de filme, 14 paineis de 4 vertices = 56): passa a ter 15 paineis (60 vertices), um por cartao, com os cantos
    // em psi_frente +- 12 graus + 24 graus*m e o mesmo apotema do anel original. Cada painel tem ST fixo, cor por vertice e posicao
    // (x,y,z,w) em s16/16; o pacote tem tres UNPACK com 56 elementos (V2-16, V4-8, V4-16) e um tag GIF com NLOOP = 56 e w = 3*56.
    size_t wall = 0;
    for (size_t n : chain) {
        if (u(n + 0x20) == kNone) continue;
        const size_t pk = kBase + u(n + 0x20);
        if (pk + 0x420 <= g.size() && u(n + 0x1c) == 0xff000003u && u(n + 0x30) == kStrip)
            for (size_t k = pk; k + 4 <= pk + 0x420; k += 4) if (rd32(&g[k]) == 0x6d388009u) { wall = n; break; }
        if (wall) break;
    }
    if (!wall) return false;
    // O VU1 so aceitou (em jogo) o formato do anel com exatamente 56 vertices: pacotes de 60, 32 e 28 estouraram o orcamento (entry=40). Por isso o
    // anel de 15 paineis (um por cartao, 24 graus cada, mesmo apotema do original) usa DOIS pacotes/nos de 56 vertices, copias do original so com as
    // posicoes trocadas: o primeiro leva os paineis 0..13; o segundo leva o painel 14 e 13 paineis degenerados (os 4 vertices no mesmo ponto, area zero).
    {
        const size_t pk = kBase + u(wall + 0x20), kOld = 0x420;
        const std::vector<uint8_t> old(g.begin() + static_cast<std::ptrdiff_t>(pk), g.begin() + static_cast<std::ptrdiff_t>(pk + kOld));
        const auto ow = [&](size_t o) { return rd32(&old[o]); };
        size_t hs[3] = {0, 0, 0};
        const uint32_t heads[3] = {0x65388007u, 0x6e38c008u, 0x6d388009u};
        for (int h = 0; h < 3; ++h)
            for (size_t k = 0; k + 4 <= kOld; k += 4) if (ow(k) == heads[h]) { hs[h] = k; break; }
        if (!hs[0] || hs[1] != hs[0] + 4 + 56 * 4 || hs[2] != hs[1] + 4 + 56 * 4 + 4) return false;
        const size_t posAt = hs[2] + 4, tailAt = posAt + 56 * 8;
        if (tailAt + 8 > kOld || rd32(&old[0]) != 0x60af0041u) return false;
        size_t gifAt = 0;
        for (size_t k = 0; k + 16 <= hs[0]; k += 4)
            if (ow(k) == 0x34c08038u && ow(k + 4) == 0x302e403cu && ow(k + 8) == 0x512u && ow(k + 12) == 0xa8u) { gifAt = k; break; }
        if (!gifAt) return false;

        const auto sh = [&](size_t o) { int16_t v; std::memcpy(&v, &old[o], 2); return static_cast<int>(v); };
        double rOld = 0.0;
        for (int v = 0; v < 56; ++v) rOld += std::hypot(sh(posAt + 8 * v) / 16.0, sh(posAt + 8 * v + 4) / 16.0);
        rOld /= 56.0;
        const double apothem = rOld * std::cos(pi / 14.0), rNew = apothem / std::cos(pi / count);
        const double psiF = cards[front].psi, startDeg = psiF + newStep / 2.0 - 5.0 * newStep;  // primeiro canto; um a cada 360/count graus
        const double yTop = sh(posAt + 2) / 16.0;
        const int wTop = sh(posAt + 6), wBot = sh(posAt + 6 + 16);

        const auto build = [&](int seg0, int real) {
            std::vector<uint8_t> np = old;
            for (int i = 0; i < 14; ++i) {
                const bool degenerate = i >= real;
                const int seg = degenerate ? seg0 : seg0 + i;
                const double a0 = (startDeg - newStep * seg) * pi / 180.0, a1 = (startDeg - newStep * (seg + 1)) * pi / 180.0;
                const double ang[4] = {a0, a1, a0, a1};
                for (int v = 0; v < 4; ++v) {
                    const bool top = v < 2;
                    const double aa = degenerate ? a0 : ang[v];
                    const double yy = degenerate ? yTop : (top ? yTop : -yTop);
                    const int16_t q[4] = {static_cast<int16_t>(std::lround(rNew * std::cos(aa) * 16.0)), static_cast<int16_t>(std::lround(yy * 16.0)),
                                          static_cast<int16_t>(std::lround(rNew * std::sin(aa) * 16.0)), static_cast<int16_t>(top ? wTop : wBot)};
                    std::memcpy(&np[posAt + 8 * static_cast<size_t>(4 * i + v)], q, 8);
                }
            }
            return np;
        };
        const std::vector<uint8_t> pa = build(0, 14), pb = build(14, count - 14);
        if ((g.size() & 15u) != 0 || (pa.size() & 15u) != 0 || (pb.size() & 15u) != 0) return false;
        // no novo: copia do no do anel (mesma esfera de corte e textura), irmao do anel original, apontando para o pacote B
        const size_t pAt = g.size(), nodeAt = pAt + pa.size() + pb.size(), pbAt = pAt + pa.size();
        std::vector<uint8_t> nodeCopy(g.begin() + static_cast<std::ptrdiff_t>(wall), g.begin() + static_cast<std::ptrdiff_t>(wall) + 0x60);
        g.insert(g.end(), pa.begin(), pa.end());
        g.insert(g.end(), pb.begin(), pb.end());
        g.insert(g.end(), nodeCopy.begin(), nodeCopy.end());
        put32(&g[nodeAt + 0x20], static_cast<uint32_t>(pbAt - kBase));
        put32(&g[nodeAt + 0x28], u(wall + 0x28));
        put32(&g[wall + 0x20], static_cast<uint32_t>(pAt - kBase));
        put32(&g[wall + 0x28], static_cast<uint32_t>(nodeAt - kBase));
    }
    return true;
}

// Mod do CJ, parte 2: entrada em skater_select_array (Levels\SkateShop\SkateShop_scripts.qb). O CJ (copia da do Woody:
// video e musica dele, ped proprio) e ACRESCENTADO no fim da lista (indice 14); ninguem sai do lugar. A faixa de fotos e um
// tambor de 14 faces fixas (geometria com enderecos de VRAM gravados), entao o indice 14 usa a face do indice 0 (o cartao
// "CAK menina"): quando o CJ esta em foco, um trecho inserido em manifest_cur_skater poe na face a textura customGirl.png, que o mod
// regravou com a foto dele; em qualquer outro indice devolve a foto da menina ($mug_shot), como o jogo ja faz.
// A faixa gira 360/N graus por personagem, com N = tamanho do array; com N = 15 deslocaria todas as fotos. As tres contas
// de angulo passam a usar "$ array_size = 14" (local), inserido antes de cada uma.
bool addCjSelectEntry(std::vector<uint8_t>& qb, bool customMusic, bool customPhoto, bool customVideo, bool drum15, const ModSkater& m)
{
    std::vector<QbToken> toks;
    size_t open = 0, close = 0;
    if (!tokenizeQb(qb, toks) || !qbFindArray(qb, toks, QbWriter::checksum("skater_select_array"), open, close))
        return false;
    const auto elements = qbElements(toks, open, close);
    if (elements.size() < 14 || elements.size() > 15) return false;
    const std::string ped = std::string("TRG_Ped_") + m.display;
    const uint32_t woodyPed = QbWriter::checksum("TRG_Ped_Woody");
    size_t pick = elements.size();
    for (size_t e = 0; e < elements.size(); ++e)
        for (size_t i = elements[e].first; i <= elements[e].second; ++i)
            if (qbIsName(qb, toks[i], woodyPed)) pick = e;
    if (pick != 6) return false;

    // contas de angulo: "... ( disney_skater - 6 ) ) / $ array_size )"
    const std::vector<uint8_t> divisor = QbWriter().op(0x0F).op(0x0F).op(0x0C).op(0x2D).name("array_size").bytes;
    std::vector<size_t> sites;
    for (auto it = qb.begin(); (it = std::search(it, qb.end(), divisor.begin(), divisor.end())) != qb.end(); ++it)
        sites.push_back(static_cast<size_t>(it - qb.begin()));
    if (sites.size() != 3) return false;

    // manifest_cur_skater: a chamada nova vai antes do primeiro comando do corpo (o primeiro marcador de linha, 0x02)
    const uint32_t manifest = QbWriter::checksum("manifest_cur_skater");
    size_t body = toks.size();
    for (size_t i = 0; i + 1 < toks.size(); ++i)
        if (toks[i].type == 0x23 && qbIsName(qb, toks[i + 1], manifest)) {
            for (size_t k = i + 2; k < toks.size(); ++k)
                if (toks[k].type == 0x02) { body = k; break; }
            break;
        }
    if (body == toks.size() || toks.empty() || toks.back().type != 0x00) return false;
    // ponto logo depois de "create Name = $ped" (o ped do CJ so tem as texturas, inclusive cj_photo.png, na memoria depois do create)
    size_t afterCreate = toks.size();
    {
        const uint32_t createName = QbWriter::checksum("create");
        for (size_t i = body; i + 1 < toks.size() && afterCreate == toks.size(); ++i)
            if (qbIsName(qb, toks[i], createName))
                for (size_t k = i + 1; k < toks.size(); ++k)
                    if (toks[k].type == 0x02) { afterCreate = k; break; }
    }
    if (customPhoto && afterCreate == toks.size()) return false;

    const auto line = [](QbWriter& w) -> QbWriter& { w.op(0x02); wr32(w.bytes, 0); return w; };
    const auto replaceFace = [&](QbWriter& w, const char* dest, bool dollar, const char* src = "customGirl.png") {
        line(w).name("movie_strip").op(0x42).name("Obj_ReplaceTexture").name("src").op(0x07).text(src).name("dest").op(0x07);
        if (dollar) w.op(0x2D).name(dest);
        else w.text(dest);
    };
    // Os comandos entram direto no corpo de manifest_cur_skater (sem script novo): com o CJ em foco (disney_skater > 13) a face da faixa
    // recebe a textura "cj_photo.png", que vem no cj.tex.ps2 do proprio CJ; nos outros indices volta a foto da menina ($mug_shot).
    // No inicio do corpo so volta a foto da menina (quando nao e o CJ); a troca para cj_photo.png vem depois do "create" do ped,
    // porque antes dele a textura ainda nao esta carregada.
    QbWriter call, cjFace;
    if (customPhoto) {
        line(call).op(0x25).op(0x0E).name("disney_skater").op(0x14).integer(13).op(0x0F);  // if ( disney_skater > 13 )
        line(call).op(0x2D).name("ped").op(0x07).integer(0);                                  //   $ ped = 0   (o ped e definido logo depois)
        line(call).op(0x26);
        line(call).name("GetTemporaryProfileInfo").name("Name").op(0x07).name("stage_profile0");
        replaceFace(call, "mug_shot", true);
        line(call).op(0x28);
        line(cjFace).op(0x25).op(0x0E).name("disney_skater").op(0x14).integer(13).op(0x0F);
        replaceFace(cjFace, "cj_photo.png", false);
        line(cjFace).op(0x28);
    }

    std::vector<std::pair<std::string, std::string>> cjSwaps;
    if (customMusic) cjSwaps.push_back({"music\\Woody", std::string("music\\") + m.display});
    // Video proprio: "movies\\cj" nao esta na lista de 26 do jogo, que cai na busca direta de \\MOVIES\\CJ.PSS no disco;
    // o runtime serve esse arquivo de mods/.../video/cj.pss, sem copiar nada para a pasta do jogo.
    if (customVideo) cjSwaps.push_back({"movies\\woody", std::string("movies\\") + m.tag});
    const std::vector<uint8_t> clone =
        qbCloneElement(qb, toks, elements[pick].first, elements[pick].second,
                       cjSwaps,
                       QbWriter::checksum("woody"),
                       QbWriter::checksum(m.tag), false, {{woodyPed, QbWriter::checksum(ped.c_str())}});
    // Em cada conta de angulo ("$ angle = ..."), antes dela entra "$ array_size = 14": e uma variavel local (vinda de GetArraySize),
    // entao a conta usa 14 e o resto do jogo continua vendo o tamanho real (15) da lista.
    std::vector<std::pair<size_t, std::vector<uint8_t>>> inserts;
    const std::vector<uint8_t> angleHead = QbWriter().op(0x2D).name("angle").op(0x07).bytes;
    for (size_t at : drum15 || elements.size() != 14 ? std::vector<size_t>{} : sites) {  // com o tambor novo a conta usa o tamanho real; o local entra uma vez so
        size_t pos = std::string::npos;
        for (size_t k = at; k >= angleHead.size() + 5; --k)
            if (std::equal(angleHead.begin(), angleHead.end(), qb.begin() + k)) { pos = k; break; }
        if (pos == std::string::npos || qb[pos - 5] != 0x02) return false;
        QbWriter w;
        line(w).op(0x2D).name("array_size").op(0x07).integer(14);
        inserts.emplace_back(pos - 5, w.bytes);
    }
    if (customPhoto) {
        inserts.emplace_back(toks[body].start, call.bytes);
        inserts.emplace_back(toks[afterCreate].start, cjFace.bytes);
    }
    inserts.emplace_back(toks[close].start, clone);
    std::sort(inserts.begin(), inserts.end(), [](const auto& x, const auto& y) { return x.first > y.first; });
    for (const auto& ins : inserts) qb.insert(qb.begin() + static_cast<std::ptrdiff_t>(ins.first), ins.second.begin(), ins.second.end());
    return true;
}

// O ped do palco carrega as animacoes por um script "animload_<nome>ped", chamado em load_level_anims (SkateShop.qb), com os
// arquivos dentro do SkateShopPed.pre. Como o ped do CJ usa o esqueleto do Kid, o script novo animload_cjped carrega as copias
// (anims\cjped\*.ska, que o build copia do anims_kid.pre) e load_level_anims passa a chama-lo.
bool addCjPedAnims(std::vector<uint8_t>& qb, const ModSkater& m)
{
    const std::string load = std::string("animload_") + m.tag + "ped";
    std::vector<QbToken> toks;
    if (!tokenizeQb(qb, toks) || toks.empty() || toks.back().type != 0x00) return false;
    const uint32_t woodyAnim = QbWriter::checksum("animload_woodyped");
    size_t at = toks.size();
    for (size_t i = 1; i < toks.size(); ++i)
        if (qbIsName(qb, toks[i], woodyAnim) && toks[i - 1].type == 0x02) at = i;  // chamada em load_level_anims
    if (at == toks.size()) return false;
    QbWriter s;
    s.op(0x23).name(load.c_str()).eol();
    s.name("SetReferenceChecksum").name(load.c_str()).eol();
    const char* files[][2] = {{"default", "Default"}, {"StandIdle", "Ped_M_Idle1"}, {"Stage_Idle", "Stage_Idle"},
                              {"Stage_FidgetA", "Stage_FidgetA"}, {"Stage_FidgetB", "Stage_FidgetB"}};
    for (const auto& f : files) {
        const std::string path = std::string(".\\anims\\") + m.tag + "ped\\" + f[0] + ".ska";
        s.name("LoadAnim").name("Name").op(0x07).text(path.c_str()).name("descChecksum").op(0x07).name(f[1]).eol();
    }
    s.name("SetReferenceChecksum").integer(0).eol();
    s.op(0x24);
    qb.insert(qb.begin() + toks.back().start, s.bytes.begin(), s.bytes.end());
    const QbWriter call = QbWriter().eol().name(load.c_str());
    qb.insert(qb.begin() + toks[at].end, call.bytes.begin(), call.bytes.end());
    return true;
}

// Mod do CJ, parte 3: o "ped" do palco da tela de selecao (Levels\SkateShop\SkateShop.qb): copia do TRG_Ped_Woody com
// Name = TRG_Ped_CJ, esqueleto e conjunto de animacoes do Kid (os mesmos do skater de selecao, que ja estao carregados)
// e aparencia appearance_cj.
bool addCjStagePed(std::vector<uint8_t>& qb, bool customBody, const ModSkater& m)
{
    const std::string ped = std::string("TRG_Ped_") + m.display, pedAnim = std::string("Ped_") + m.tag;
    const std::string load = std::string("animload_") + m.tag + "ped", appearance = std::string("appearance_") + m.tag;
    std::vector<QbToken> toks;
    if (!tokenizeQb(qb, toks) || toks.empty() || toks.back().type != 0x00) return false;
    const uint32_t pedName = QbWriter::checksum("TRG_Ped_Woody");
    size_t at = toks.size();
    for (size_t i = 2; i < toks.size(); ++i)
        if (qbIsName(qb, toks[i], pedName) && toks[i - 1].type == 0x07) at = i;
    if (at == toks.size()) return false;
    size_t first = at, last = at;
    int depth = 0;
    while (first > 0) {  // volta ate o '{' do elemento
        --first;
        if (toks[first].type == 0x04) ++depth;
        else if (toks[first].type == 0x03) {
            if (depth == 0) break;
            --depth;
        }
    }
    if (toks[first].type != 0x03) return false;
    depth = 0;
    for (last = at; last < toks.size(); ++last) {
        if (toks[last].type == 0x03) ++depth;
        else if (toks[last].type == 0x04) {
            if (depth == 0) break;
            --depth;
        }
    }
    if (last >= toks.size()) return false;
    const auto sw = [](const char* a, const char* b) { return std::make_pair(QbWriter::checksum(a), QbWriter::checksum(b)); };
    const std::vector<uint8_t> clone =
        qbCloneElement(qb, toks, first, last, {}, 0, 0, false,
                       customBody ? std::vector<std::pair<uint32_t, uint32_t>>{sw("TRG_Ped_Woody", ped.c_str()), sw("Ped_woody", pedAnim.c_str()), sw("woody", "kid"),
                                                                                 sw("animload_woodyped", load.c_str()), sw("appearance_woody", appearance.c_str())}
                                  : std::vector<std::pair<uint32_t, uint32_t>>{sw("TRG_Ped_Woody", ped.c_str()), sw("Ped_woody", pedAnim.c_str())});
    qb.insert(qb.begin() + toks[last].end, clone.begin(), clone.end());
    return customBody ? addCjPedAnims(qb, m) : true;
}

// Sorteio de `items` (0x2F Random, 0x40 RandomNoRepeat). Os ramos sao `nome + 0x2E salto`, o ultimo sem salto.
void cjRandom(QbWriter& s, uint8_t op, const std::vector<std::string>& items)
{
    const size_t n = items.size();
    s.op(op);
    wr32(s.bytes, static_cast<uint32_t>(n));
    for (size_t k = 0; k < n; ++k) wr32(s.bytes, static_cast<uint32_t>(4 * n - 4 + 6 * k));
    for (size_t k = 0; k < n; ++k) {
        s.name(items[k].c_str());
        if (k + 1 < n) {
            s.op(0x2E);
            wr32(s.bytes, static_cast<uint32_t>((n - 2 - k) * 10 + 5));
        }
    }
}

// Scripts auxiliares das falas: cj_line_<kind> toca uma voz sem repetir a anterior (RandomNoRepeat) e cj_quiet_<kind>
// nao faz nada. A chance de falar fica num `Random` separado, para os silencios nao entrarem na conta das repeticoes.
void cjVoiceHelpers(QbWriter& s, const std::string& tag, const std::string& kind, const std::vector<std::string>& voices)
{
    s.op(0x23).name((tag + "_line_" + kind).c_str()).eol();
    s.name("Playstream");
    cjRandom(s, 0x40, voices);
    s.name("Vol").op(0x07).integer(400).eol();
    s.op(0x24).eol();
    s.op(0x23).name((tag + "_quiet_" + kind).c_str()).eol();
    s.op(0x24).eol();
}

// Fala em 1 a cada `oneIn` chamadas.
void cjSometimes(QbWriter& s, const std::string& tag, const std::string& kind, size_t oneIn)
{
    std::vector<std::string> items(oneIn, tag + "_quiet_" + kind);
    items[0] = tag + "_line_" + kind;
    cjRandom(s, 0x2F, items);
    s.eol();
}

// Mod do CJ, parte 4: falas. O "bail" do GeneralBail (bails.qb) chama `PlaySkaterStream Type = "bail" chance = 50`, que o
// motor resolve para as vozes do Kid. A chamada passa a ser `cj_voice_bail`, script novo (fim do arquivo): se o perfil
// e o CJ, toca uma de `voices` (cj_bail01.. etc., servidas pelo native_audio a partir de mods/disneys-extreme-skate-adventure-cj-skater/vozes); senao, a chamada
// original. Fala em metade das quedas, como o original.
bool addCjBailVoice(std::vector<uint8_t>& qb, const std::vector<std::string>& voices, const ModSkater& m)
{
    const std::string tag = m.tag, script = tag + "_voice_bail";
    if (voices.empty() || voices.size() > kCjMaxVoices) return false;
    QbWriter call;
    call.name("PlaySkaterStream").name("Type").op(0x07).text("bail").name("chance").op(0x07).integer(50);
    const auto site = std::search(qb.begin(), qb.end(), call.bytes.begin(), call.bytes.end());
    if (site == qb.end()) return false;
    if (std::search(site + 1, qb.end(), call.bytes.begin(), call.bytes.end()) != qb.end()) return false;  // so um uso
    std::vector<uint8_t> tok;
    {
        std::vector<QbToken> toks;
        if (!tokenizeQb(qb, toks) || toks.empty() || toks.back().type != 0x00) return false;
        // o fim do arquivo e o 0x00; o script novo entra antes
        QbWriter s;
        cjVoiceHelpers(s, tag, "bail", voices);
        s.op(0x23).name(script.c_str()).eol();
        s.op(0x25).name("ProfileEquals").name("is_named").op(0x07).name(m.tag).eol();
        cjSometimes(s, tag, "bail", 2);  // o chance = 50 original
        s.op(0x26).eol();
        s.bytes.insert(s.bytes.end(), call.bytes.begin(), call.bytes.end());
        s.eol().op(0x28).eol().op(0x24);
        const size_t at = site - qb.begin();
        const size_t end = toks.back().start;
        qb.insert(qb.begin() + static_cast<std::ptrdiff_t>(end), s.bytes.begin(), s.bytes.end());
        const QbWriter repl = QbWriter().name(script.c_str());
        qb.erase(qb.begin() + static_cast<std::ptrdiff_t>(at), qb.begin() + static_cast<std::ptrdiff_t>(at + call.bytes.size()));
        qb.insert(qb.begin() + static_cast<std::ptrdiff_t>(at), repl.bytes.begin(), repl.bytes.end());
    }
    return true;
}

// Mod do CJ, parte 4b: falas de manobra. As chamadas `PlaySkaterStream Type = $ trickStream chance = ...` (airtricks,
// grindscripts, liptricks, manualtricks) passam a chamar `cj_voice_trick Type = ... chance = ...`: mesmo tamanho, so o
// checksum do nome muda. O script (so definido quando `define`) toca uma de `voices` se o perfil e o CJ e, senao, repassa
// a chamada original. O `chance` do jogo vale para o CJ: 100 sempre fala; o das manobras
// (genericTrickStreamChance = 5) e 1 voz a cada 20. Devolve quantas chamadas foram trocadas.
int addCjTrickVoice(std::vector<uint8_t>& qb, const std::vector<std::string>& voices, bool define, const ModSkater& m)
{
    const std::string tag = m.tag, script = tag + "_voice_trick";
    if (voices.empty() || voices.size() > kCjMaxVoices) return 0;
    QbWriter site;
    site.name("PlaySkaterStream").name("Type").op(0x07).op(0x2D).name("trickStream");
    const uint32_t to = QbWriter::checksum(script.c_str());
    int count = 0;
    const auto redirect = [&](const std::vector<uint8_t>& bytes) {
        for (auto it = qb.begin(); (it = std::search(it, qb.end(), bytes.begin(), bytes.end())) != qb.end(); ++it) {
            std::memcpy(&*it + 1, &to, 4);
            ++count;
        }
    };
    redirect(site.bytes);
    if (!count && define) {
        // outro personagem de mod ja trocou as chamadas: este entra no repasse do script dele
        QbWriter chained;
        chained.name("PlaySkaterStream").name("Type").op(0x07).op(0x2D).name("Type").name("chance").op(0x07).op(0x2D).name("chance");
        redirect(chained.bytes);
    }
    if (count && define) {
        std::vector<QbToken> toks;
        if (!tokenizeQb(qb, toks) || toks.empty() || toks.back().type != 0x00) return 0;
        QbWriter s;
        cjVoiceHelpers(s, tag, "trick", voices);
        s.op(0x23).name(script.c_str()).name("Type").op(0x07).text("trick").name("chance").op(0x07).integer(100).eol();
        s.op(0x25).name("ProfileEquals").name("is_named").op(0x07).name(m.tag).eol();
        // if (<chance> = 100)
        s.op(0x25).op(0x0E).op(0x2D).name("chance").op(0x07).integer(100).op(0x0F).eol();
        s.name((tag + "_line_trick").c_str()).eol();
        s.op(0x26).eol();
        cjSometimes(s, tag, "trick", 20);
        s.op(0x28).eol();
        s.op(0x26).eol();
        s.name("PlaySkaterStream").name("Type").op(0x07).op(0x2D).name("Type").name("chance").op(0x07).op(0x2D).name("chance").eol();
        s.op(0x28).eol().op(0x24);
        qb.insert(qb.begin() + toks.back().start, s.bytes.begin(), s.bytes.end());
    }
    return count;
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

// Um registro por fala: deslocamento, tamanho e nome terminado em 0, alinhado a 4.
static std::vector<uint8_t> modStreamRecords(const std::vector<std::string>& names)
{
    std::vector<uint8_t> add;
    for (const auto& n : names) {
        const std::string path = "\\Streams\\pros\\" + n.substr(0, n.find('_')) + "\\" + n;
        const size_t rec = 8 + ((path.size() + 4) & ~static_cast<size_t>(3));
        const size_t at = add.size();
        add.resize(at + rec, 0);
        put32(add.data() + at, 0);          // o audio vem do native_audio por CRC; estes campos nao sao lidos do WAD
        put32(add.data() + at + 4, 2048);
        std::memcpy(add.data() + at + 8, path.c_str(), path.size());
    }
    return add;
}

size_t cjStreamEntriesSize(const std::vector<std::string>& names) { return modStreamRecords(names).size(); }

size_t appendCjStreamEntries(uint8_t* hed, size_t size, size_t capacity, const std::vector<std::string>& names)
{
    if (names.empty() || size < 4 || capacity < size) return 0;
    // registros: int deslocamento, int tamanho, nome terminado em 0 e alinhado a 4; o fim e um int -1
    size_t p = 0;
    while (true) {
        if (p + 4 > size) return 0;
        if (rd32(hed + p) == 0xFFFFFFFFu) break;
        if (p + 9 > size) return 0;
        size_t len = 0;
        while (p + 8 + len < size && hed[p + 8 + len]) ++len;
        if (p + 8 + len >= size) return 0;
        p += 8 + ((len + 4) & ~static_cast<size_t>(3));
    }
    const std::vector<uint8_t> add = modStreamRecords(names);
    if (p + add.size() + 4 > capacity) return 0;
    std::memcpy(hed + p, add.data(), add.size());
    put32(hed + p + add.size(), 0xFFFFFFFFu);
    return p + add.size() + 4;
}

// Troca um texto do QB (0x1B, tamanho, texto com zero) por outro; devolve quantas vezes.
static int renameQbText(std::vector<uint8_t>& qb, const char* from, const char* to)
{
    const auto old = QbWriter().text(from).bytes, fresh = QbWriter().text(to).bytes;
    int count = 0;
    for (auto it = std::search(qb.begin(), qb.end(), old.begin(), old.end()); it != qb.end();
         it = std::search(it, qb.end(), old.begin(), old.end())) {
        const auto at = it - qb.begin();
        qb.erase(it, it + static_cast<std::ptrdiff_t>(old.size()));
        qb.insert(qb.begin() + at, fresh.begin(), fresh.end());
        it = qb.begin() + at + static_cast<std::ptrdiff_t>(fresh.size());
        ++count;
    }
    return count;
}

bool renameCoopMainMenu(std::vector<uint8_t>& qb)
{
    // SkateShop_scripts.qb: "text = main_menu_option_2_player_string" passa a ser o texto "Multiplayer".
    const auto old = QbWriter().assign("text").name("main_menu_option_2_player_string").bytes;
    const auto fresh = QbWriter().assign("text").text("Multiplayer").bytes;
    int count = 0;
    for (auto it = std::search(qb.begin(), qb.end(), old.begin(), old.end()); it != qb.end();
         it = std::search(it, qb.end(), old.begin(), old.end())) {
        const auto at = it - qb.begin();
        qb.erase(it, it + static_cast<std::ptrdiff_t>(old.size()));
        qb.insert(qb.begin() + at, fresh.begin(), fresh.end());
        it = qb.begin() + at + static_cast<std::ptrdiff_t>(fresh.size());
        ++count;
    }
    return count != 0;
}

bool unlockModSkatersInSplitScreen(std::vector<uint8_t>& qb)
{
    // create_select_skater_menu: na tela dividida so ficam livres os criados (ate LAST_CAK) e os quatro do mundo da fase.
    // Os personagens de mod entram depois dos 14 originais, fora de todas as faixas: "( $ index > ( LAST_CAK ) )" passa a
    // ser "( ( $ index > ( LAST_CAK ) ) AND ( $ index < 14 ) )".
    const auto head = QbWriter().op(0x0E).op(0x0E).op(0x2D).name("index").op(0x14).op(0x0E).name("LAST_CAK").op(0x0F)
                          .op(0x0F).op(0x33).bytes;
    const auto it = std::search(qb.begin(), qb.end(), head.begin(), head.end());
    if (it == qb.end()) return false;
    const auto at = (it - qb.begin()) + 1;                            // o primeiro 0x0E continua sendo o do "AND" de fora
    const auto comparison = static_cast<std::ptrdiff_t>(head.size()) - 2;  // "( $ index > ( LAST_CAK ) )"
    const auto tail = QbWriter().op(0x33).op(0x0E).op(0x2D).name("index").op(0x12).integer(14).op(0x0F).op(0x0F).bytes;
    qb.insert(qb.begin() + at + comparison, tail.begin(), tail.end());
    qb.insert(qb.begin() + at, static_cast<uint8_t>(0x0E));
    return true;
}

bool addCoopMenuOption(std::vector<uint8_t>& qb, int score)
{
    // scripts\gamemenu.qb, create_end_run_menu (menu "TWO PLAYERS" que abre depois de carregar a fase): um item antes de
    // START GAME. O script novo abre as opcoes da partida do proprio jogo ja em "Score Challenge": la a meta e escolhida
    // em TARGET SCORE e READY comeca a disputa. `score` (mod.cfg) e so a meta inicial.
    std::vector<QbToken> toks;
    if (!tokenizeQb(qb, toks) || toks.empty() || toks.back().type != 0x00) return false;
    const auto menu = QbWriter().op(0x23).name("create_end_run_menu").bytes;
    const auto start = QbWriter().name("main_menu_add_item").op(0x03).assign("text").text("START GAME").bytes;
    const auto script = std::search(qb.begin(), qb.end(), menu.begin(), menu.end());
    const auto item = std::search(script, qb.end(), start.begin(), start.end());
    if (item == qb.end()) return false;

    renameQbText(qb, "TWO PLAYERS", "MULTIPLAYER");
    // as posicoes mudaram: localiza de novo
    const auto script2 = std::search(qb.begin(), qb.end(), menu.begin(), menu.end());
    const auto item2 = std::search(script2, qb.end(), start.begin(), start.end());
    // "create_menu_bg ... num_items = 4": a moldura passa a ter 5 linhas (troca no mesmo tamanho).
    const auto four = QbWriter().assign("num_items").integer(4).bytes;
    const auto five = QbWriter().assign("num_items").integer(5).bytes;
    const auto frame = std::search(script2, item2, four.begin(), four.end());
    if (frame != item2) std::copy(five.begin(), five.end(), frame);

    const std::string digits = std::to_string(score);
    const std::string points = digits.substr(0, digits.size() - 3) + "," + digits.substr(digits.size() - 3);
    const std::string preset = "score_" + digits, caption = points + " points";

    QbWriter body;
    body.op(0x23).name("coop_start_score").eol();
    // so troca a meta quando o tipo ainda nao era Score Challenge, para manter a que o jogador escolheu antes
    const auto line = [&body]() -> QbWriter& { body.op(0x02); wr32(body.bytes, 0); return body; };
    body.name("GetPreferenceChecksum").assign("pref_type").name("splitscreen").name("game_type").eol();
    line().op(0x25).op(0x0E).op(0x2D).name("checksum").op(0x07).name("scorechallenge").op(0x0F);
    line().op(0x26);
    line().name("set_preferences_from_ui").assign("prefs").name("splitscreen").assign("field").text("target_score")
        .assign("checksum").name(preset.c_str()).assign("score").integer(score).assign("string").text(caption.c_str()).eol();
    line().op(0x28);
    line().name("set_preferences_from_ui").assign("prefs").name("splitscreen").assign("field").text("game_type")
        .assign("checksum").name("scorechallenge").assign("string").text("Score Challenge").eol();
    body.name("create_network_game_options_menu").name("end_run").eol();
    body.op(0x24).eol();

    QbWriter button;
    button.name("main_menu_add_item").op(0x03).assign("text").text("CO-OP").assign("id").name("menu_end_run_coop")
        .assign("pad_choose_script").name("coop_start_score").op(0x04).eol();

    // o script novo vai para o fim (antes do 0x00 final); o item, para dentro do menu
    qb.insert(qb.end() - 1, body.bytes.begin(), body.bytes.end());
    const auto where = std::search(std::search(qb.begin(), qb.end(), menu.begin(), menu.end()), qb.end(), start.begin(),
                                   start.end());
    qb.insert(where, button.bytes.begin(), button.bytes.end());
    return true;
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
    const std::string opened = lower(readGuestString(ram, pathAddr));
    if (opened.find("skate4.hed") != std::string::npos) s.hedFd = fd;
    else if ((s.cjMod || s.danteMod) && opened.find("streams.hed") != std::string::npos) {
        s.streamsHedFd = fd;
        s.streamsHedSize = 0;
    }
}

int32_t onSeek(int32_t fd, int32_t whence, int32_t result)
{
    State& s = state();
    std::lock_guard<std::mutex> lock(s.mutex);
    // FUN_0026dbb0 mede o STREAMS.HED com sceLseek(fd, 0, SEEK_END) e reserva esse tamanho arredondado para 2048;
    // informar tambem o tamanho das falas dos mods faz o proprio jogo reservar o espaco delas.
    if (!(s.cjMod || s.danteMod) || fd != s.streamsHedFd || whence != 2 || result <= 0) return result;
    s.streamsHedSize = static_cast<size_t>(result) + detail::cjStreamEntriesSize(allModVoices(s));
    return static_cast<int32_t>(s.streamsHedSize);
}

void onRead(uint8_t* ram, int32_t fd, uint32_t buffer, int32_t bytesRead)
{
    State& s = state();
    std::lock_guard<std::mutex> lock(s.mutex);
    if ((s.cjMod || s.danteMod) && fd == s.streamsHedFd && bytesRead > 0) {
        // O motor so toca `Playstream <nome>` se o CRC do nome estiver no STREAMS.HED: as vozes do CJ entram no fim da lista (em memoria).
        const uint32_t haddr = buffer & kRamMask;
        const std::vector<std::string> names = allModVoices(s);
        const size_t reserved = std::max(static_cast<size_t>(bytesRead), s.streamsHedSize);
        const size_t cap = (reserved + 0x7FF) & ~static_cast<size_t>(0x7FF);
        if (!names.empty() && haddr + cap <= PS2_RAM_SIZE) {
            const size_t grown = detail::appendCjStreamEntries(ram + haddr, static_cast<size_t>(bytesRead), cap, names);
            logf(grown ? "STREAMS.HED: %d voz(es) de mod acrescentada(s) (%d -> %d bytes)" : "STREAMS.HED: vozes de mod NAO acrescentadas (formato ou espaco)", static_cast<int>(names.size()), bytesRead, static_cast<int>(grown));
        }
        return;
    }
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
    if (fd == s.streamsHedFd) s.streamsHedFd = -1;
}

} // namespace DisneyMods
