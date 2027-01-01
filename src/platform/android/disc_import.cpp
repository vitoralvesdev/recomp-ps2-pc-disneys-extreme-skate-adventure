#include "disc_import.h"

#include <sys/stat.h>
#include <unistd.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <map>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

namespace DisneyImport {
namespace {

namespace fs = std::filesystem;
using Bytes = std::vector<uint8_t>;
constexpr uint64_t kSector = 2048;

[[noreturn]] void fail(const std::string& text) { throw std::runtime_error(text); }

uint32_t le32(const Bytes& b, size_t at)
{
    if (at + 4 > b.size()) fail("Arquivo do jogo truncado.");
    return uint32_t(b[at]) | uint32_t(b[at + 1]) << 8 | uint32_t(b[at + 2]) << 16 | uint32_t(b[at + 3]) << 24;
}

uint32_t be32(const Bytes& b, size_t at)
{
    if (at + 4 > b.size()) fail("Arquivo do jogo truncado.");
    return uint32_t(b[at]) << 24 | uint32_t(b[at + 1]) << 16 | uint32_t(b[at + 2]) << 8 | uint32_t(b[at + 3]);
}

void readAt(int fd, uint64_t offset, void* out, size_t count)
{
    auto* to = static_cast<uint8_t*>(out);
    while (count != 0) {
        const ssize_t got = ::pread(fd, to, count, static_cast<off_t>(offset));
        if (got <= 0) fail("Nao foi possivel ler a imagem (arquivo truncado?).");
        to += got;
        offset += static_cast<uint64_t>(got);
        count -= static_cast<size_t>(got);
    }
}

Bytes readFile(const fs::path& path)
{
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    if (!file) fail("Falta o arquivo " + path.filename().string() + ".");
    Bytes bytes(static_cast<size_t>(file.tellg()));
    file.seekg(0);
    if (!file.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(bytes.size())))
        fail("Leitura incompleta de " + path.filename().string() + ".");
    return bytes;
}

Bytes readRange(std::ifstream& file, uint64_t offset, size_t count)
{
    Bytes bytes(count);
    file.clear();
    file.seekg(static_cast<std::streamoff>(offset));
    if (!file.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(count)))
        fail("Arquivo do jogo truncado.");
    return bytes;
}

void writeFile(const fs::path& path, const void* data, size_t size)
{
    // Through a temporary name: a file that exists is a complete file.
    const fs::path part = path.string() + ".part";
    {
        std::ofstream file(part, std::ios::binary | std::ios::trunc);
        file.write(static_cast<const char*>(data), static_cast<std::streamsize>(size));
        file.close();
        if (!file) fail("Nao foi possivel gravar. O aparelho tem espaco livre?");
    }
    fs::rename(part, path);
}

std::string lower(std::string text)
{
    for (char& c : text) if (c >= 'A' && c <= 'Z') c += 32;
    return text;
}

// ---- disc image -------------------------------------------------------------

struct IsoEntry { std::string name; bool directory; uint32_t extent, size; };

std::vector<IsoEntry> isoEntries(int fd, uint32_t extent, uint32_t length)
{
    if (length > 16u << 20) fail("Diretorio invalido no disco.");
    Bytes data(length);
    readAt(fd, uint64_t(extent) * kSector, data.data(), data.size());
    std::vector<IsoEntry> entries;
    size_t at = 0;
    while (at + 33 < data.size()) {
        const size_t size = data[at];
        if (size == 0) { at = (at / kSector + 1) * kSector; continue; } // records do not cross sectors
        const size_t start = at;
        at += size;
        const size_t end = start + 33 + data[start + 32];
        if (end > data.size()) fail("Diretorio invalido no disco.");
        std::string name(data.begin() + start + 33, data.begin() + end);
        if (name.size() == 1 && (name[0] == '\0' || name[0] == '\1')) continue;
        name = name.substr(0, name.find(';'));
        for (char& c : name) if (c >= 'a' && c <= 'z') c -= 32;
        if (name.empty() || name == "." || name == ".." || name.find_first_of("/\\") != std::string::npos)
            fail("Nome inesperado no disco.");
        entries.push_back({name, (data[start + 25] & 2) != 0, le32(data, start + 2), le32(data, start + 10)});
    }
    return entries;
}

// ---- archives ---------------------------------------------------------------

struct HedEntry { uint32_t offset, size; std::string name; };

std::vector<HedEntry> hedEntries(const fs::path& path)
{
    const Bytes bytes = readFile(path);
    std::vector<HedEntry> entries;
    size_t at = 0;
    while (at + 8 <= bytes.size()) {
        const uint32_t offset = le32(bytes, at), size = le32(bytes, at + 4);
        if (offset == 0xffffffffu) break;
        size_t end = at + 8;
        while (end < bytes.size() && bytes[end]) ++end;
        if (end == bytes.size()) fail("Indice HED invalido.");
        std::string name(bytes.begin() + at + 8, bytes.begin() + end);
        std::replace(name.begin(), name.end(), '\\', '/');
        const size_t first = name.find_first_not_of('/');
        name = first == std::string::npos ? std::string() : name.substr(first);
        entries.push_back({offset, size, name});
        at = (end + 4) & ~size_t(3);
    }
    return entries;
}

Bytes lzss(const uint8_t* data, size_t count, size_t size)
{
    std::array<uint8_t, 4096> ring;
    ring.fill(32);
    size_t at = 0, write = 4096 - 18;
    unsigned flags = 0;
    Bytes out;
    out.reserve(size + 18);
    const auto next = [&]() -> unsigned {
        if (at >= count) fail("Dados comprimidos truncados.");
        return data[at++];
    };
    const auto put = [&](uint8_t byte) {
        out.push_back(byte);
        ring[write] = byte;
        write = (write + 1) & 0xfff;
    };
    while (out.size() < size) {
        flags >>= 1;
        if (!(flags & 0x100)) flags = next() | 0xff00;
        if (flags & 1) {
            put(static_cast<uint8_t>(next()));
        } else {
            const unsigned low = next(), high = next();
            const unsigned start = low | (high & 0xf0) << 4;
            for (unsigned i = 0; i < (high & 0x0f) + 3; ++i) put(ring[(start + i) & 0xfff]);
        }
    }
    out.resize(size);
    return out;
}

// The sound effects inside the .pre packages of SKATE4.WAD, keyed by their logical path.
std::map<std::string, Bytes> soundEffects(const fs::path& game)
{
    std::ifstream wad(game / "SKATE4.WAD", std::ios::binary);
    if (!wad) fail("Falta SKATE4.WAD.");
    std::map<std::string, Bytes> vags;
    for (const HedEntry& package : hedEntries(game / "SKATE4.HED")) {
        const std::string packageName = lower(package.name);
        if (!packageName.ends_with(".pre")) continue;
        const Bytes data = readRange(wad, package.offset, package.size);
        if (le32(data, 4) != 0xabcd0002u) fail("Versao de PRE nao suportada.");
        const std::string stem = fs::path(packageName).stem().string();
        size_t at = 12;
        for (uint32_t i = 0, total = le32(data, 8); i < total; ++i) {
            const size_t size = le32(data, at), packed = le32(data, at + 4), length = le32(data, at + 8);
            at += 12;
            const size_t stored = packed ? packed : size;
            if (at + length + stored > data.size()) fail("Pacote PRE truncado.");
            std::string name(data.begin() + at, data.begin() + at + length);
            name = name.substr(0, name.find('\0'));
            std::replace(name.begin(), name.end(), '\\', '/');
            name = lower(name);
            const size_t first = name.find_first_not_of('/');
            name = first == std::string::npos ? std::string() : name.substr(first);
            at += length;
            const size_t body = at;
            at += (stored + 3) & ~size_t(3);
            if (!name.ends_with(".vag")) continue;
            Bytes content = packed ? lzss(data.data() + body, stored, size)
                                   : Bytes(data.begin() + body, data.begin() + body + stored);
            if (content.size() != size || content.size() < 48 || std::memcmp(content.data(), "VAGp", 4) != 0)
                fail("VAG invalido: " + name);
            vags[stem + "/" + name] = std::move(content);
        }
    }
    return vags;
}

// ---- audio ------------------------------------------------------------------

constexpr int kFilters[5][2] = {{0, 0}, {60, 0}, {115, -52}, {98, -55}, {122, -60}};

struct Decoder {
    int old = 0, older = 0;
    void block(const uint8_t* b, int16_t* out)
    {
        const int shift = b[0] & 15, filter = b[0] >> 4;
        if (shift > 12 || filter > 4) fail("ADPCM invalido.");
        for (int i = 0; i < 28; ++i) {
            const int nibble = (b[2 + i / 2] >> (i % 2 * 4)) & 15;
            int sample = ((nibble >= 8 ? nibble - 16 : nibble) * 4096) >> shift;
            sample += (old * kFilters[filter][0] + older * kFilters[filter][1] + 32) >> 6;
            sample = std::clamp(sample, -32768, 32767);
            older = old;
            old = sample;
            out[i] = static_cast<int16_t>(sample);
        }
    }
};

struct Mono { std::vector<int16_t> pcm; size_t loopStart = 0, loopEnd = 0; };

Mono decodeMono(const uint8_t* data, size_t size)
{
    Mono out;
    out.pcm.reserve(size / 16 * 28);
    Decoder decoder;
    for (size_t at = 0; at + 15 < size; at += 16) {
        const uint8_t flag = data[at + 1];
        if (flag & 4) out.loopStart = out.pcm.size();
        out.pcm.resize(out.pcm.size() + 28);
        decoder.block(data + at, out.pcm.data() + out.pcm.size() - 28);
        if (flag & 1) {
            if (flag & 2) out.loopEnd = out.pcm.size();
            break;
        }
    }
    return out;
}

Bytes wav(const std::vector<int16_t>& pcm, uint32_t rate, uint16_t channels)
{
    const uint32_t bytes = static_cast<uint32_t>(pcm.size() * 2);
    Bytes out;
    out.reserve(44 + bytes);
    const auto text = [&](const char* s) { out.insert(out.end(), s, s + std::strlen(s)); };
    const auto w16 = [&](uint16_t v) { out.push_back(uint8_t(v)); out.push_back(uint8_t(v >> 8)); };
    const auto w32 = [&](uint32_t v) { w16(uint16_t(v)); w16(uint16_t(v >> 16)); };
    text("RIFF"); w32(36 + bytes); text("WAVEfmt ");
    w32(16); w16(1); w16(channels); w32(rate); w32(rate * channels * 2); w16(channels * 2); w16(16);
    text("data"); w32(bytes);
    const auto* raw = reinterpret_cast<const uint8_t*>(pcm.data()); // ARM64 is little-endian
    out.insert(out.end(), raw, raw + bytes);
    return out;
}

// Content name: equal sounds are stored once.
std::string contentName(const Bytes& data)
{
    uint64_t hash = 14695981039346656037ull;
    for (const uint8_t byte : data) hash = (hash ^ byte) * 1099511628211ull;
    char name[64];
    std::snprintf(name, sizeof(name), "files/%016llx-%zu.wav", static_cast<unsigned long long>(hash), data.size());
    return name;
}

// Interleaved stereo of MUSIC.WAD, as scripts/music-recovery/recover_music.cpp.
std::vector<int16_t> decodeMusic(std::ifstream& wad, const HedEntry& entry)
{
    constexpr size_t kInterleave = 0x18000;
    // The HED stores the logical length; the channel blocks are padded on the disc.
    if (entry.size % 32) fail("Musica com tamanho invalido.");
    const size_t physical = (size_t(entry.size) + kInterleave * 2 - 1) / (kInterleave * 2) * (kInterleave * 2);
    const Bytes raw = readRange(wad, entry.offset, physical);
    std::vector<int16_t> pcm;
    pcm.reserve(physical / 16 * 28);
    Decoder left, right;
    int16_t a[28], b[28];
    for (size_t pos = 0; pos < raw.size(); pos += kInterleave * 2)
        for (size_t i = 0; i < kInterleave; i += 16) {
            left.block(&raw[pos + i], a);
            right.block(&raw[pos + kInterleave + i], b);
            for (int j = 0; j < 28; ++j) { pcm.push_back(a[j]); pcm.push_back(b[j]); }
        }
    pcm.resize(size_t(entry.size) / 16 * 28);
    return pcm;
}

} // namespace

bool ready(const fs::path& root)
{
    std::error_code ec;
    return fs::is_regular_file(root / "original/extracted/SLUS_206.07", ec) &&
           fs::is_regular_file(root / "assets/native/audio/catalog.tsv", ec);
}

void extractDisc(int isoFd, const fs::path& game, const Progress& progress)
{
    struct stat info{};
    if (::fstat(isoFd, &info) != 0 || ::lseek(isoFd, 0, SEEK_CUR) < 0)
        fail("Escolha um arquivo ISO guardado no aparelho.");
    Bytes volume(kSector);
    readAt(isoFd, 16 * kSector, volume.data(), volume.size());
    if (std::memcmp(volume.data() + 1, "CD001", 5) != 0) fail("O arquivo nao e uma imagem ISO 9660.");
    const double total = std::max<double>(static_cast<double>(info.st_size), 1.0);
    uint64_t done = 0;
    struct Folder { fs::path path; uint32_t extent, length; };
    std::vector<Folder> pending{{game, le32(volume, 158), le32(volume, 166)}};
    std::set<uint32_t> visited;
    Bytes block(4u << 20);
    while (!pending.empty()) {
        const Folder folder = pending.back();
        pending.pop_back();
        if (!visited.insert(folder.extent).second) continue;
        fs::create_directories(folder.path);
        for (const IsoEntry& entry : isoEntries(isoFd, folder.extent, folder.length)) {
            const fs::path output = folder.path / entry.name;
            if (entry.directory) { pending.push_back({output, entry.extent, entry.size}); continue; }
            std::error_code ec;
            if (fs::file_size(output, ec) == entry.size && !ec) { done += entry.size; progress(0, done / total); continue; }
            const fs::path part = output.string() + ".part";
            std::ofstream file(part, std::ios::binary | std::ios::trunc);
            uint64_t offset = uint64_t(entry.extent) * kSector, left = entry.size;
            while (left != 0) {
                const size_t count = static_cast<size_t>(std::min<uint64_t>(left, block.size()));
                readAt(isoFd, offset, block.data(), count);
                if (!file.write(reinterpret_cast<const char*>(block.data()), static_cast<std::streamsize>(count)))
                    fail("Nao foi possivel gravar. O aparelho tem espaco livre?");
                offset += count; left -= count; done += count;
                progress(0, std::min(1.0, done / total));
            }
            file.close();
            if (!file) fail("Nao foi possivel gravar. O aparelho tem espaco livre?");
            fs::rename(part, output);
        }
    }
}

void installAudio(const fs::path& game, const fs::path& root, const Progress& progress)
{
    const fs::path destination = root / "assets/native/audio";
    fs::create_directories(destination / "files");
    fs::remove(destination / "catalog.tsv");
    std::string catalog;
    std::set<std::string> keys;
    const auto add = [&](const std::string& key, const std::string& name, size_t loopStart, size_t loopEnd) {
        if (!keys.insert(key).second) fail("Chave de audio duplicada: " + key);
        if (loopEnd <= loopStart) loopStart = loopEnd = 0;
        catalog += key + "\tassets/native/audio/" + name + "\t" + std::to_string(loopStart) + "\t" +
                   std::to_string(loopEnd) + "\n";
    };
    const auto store = [&](const Bytes& data) {
        const std::string name = contentName(data);
        if (!fs::exists(destination / name)) writeFile(destination / name, data.data(), data.size());
        return name;
    };

    std::map<std::string, Bytes> effects;
    for (auto& [path, content] : soundEffects(game)) {
        const std::string full = "/" + path;
        const size_t marker = full.find("/sounds/vag/");
        if (marker == std::string::npos) fail("Caminho VAG inesperado: " + path);
        const std::string tail = full.substr(marker + 12, full.size() - marker - 12 - 4);
        const auto found = effects.find(tail);
        if (found != effects.end() && found->second != content) fail("Sons diferentes no mesmo caminho: " + tail);
        effects[tail] = std::move(content);
    }
    if (effects.empty()) fail("Nenhum efeito sonoro em SKATE4.WAD.");
    size_t index = 0;
    for (const auto& [tail, data] : effects) {
        const uint32_t length = be32(data, 12), rate = be32(data, 16);
        if (length == 0 || length > data.size() - 48 || rate == 0) fail("Cabecalho VAG invalido: " + tail);
        const Mono mono = decodeMono(data.data() + 48, length);
        if (mono.pcm.empty()) fail("VAG sem amostras: " + tail);
        add("sfx/" + tail, store(wav(mono.pcm, rate, 1)), mono.loopStart, mono.loopEnd);
        progress(1, ++index / double(effects.size()) * 0.2);
    }

    std::ifstream streams(game / "STREAMS/STREAMS.WAD", std::ios::binary);
    if (!streams) fail("Falta STREAMS.WAD.");
    const auto voices = hedEntries(game / "STREAMS/STREAMS.HED");
    index = 0;
    for (const HedEntry& entry : voices) {
        const Bytes data = readRange(streams, entry.offset, entry.size);
        const Mono mono = decodeMono(data.data(), data.size());
        if (mono.pcm.empty()) fail("Stream sem amostras: " + entry.name);
        std::string name = lower(entry.name);
        if (name.starts_with("streams/")) name.erase(0, 8);
        // EZPCM.IRX plays streams at SPU pitch eePitch * 22050 / 48000: the voices are 22050 Hz.
        add("stream/" + name, store(wav(mono.pcm, 22050, 1)), 0, 0);
        progress(1, 0.2 + ++index / double(voices.size()) * 0.8);
    }

    std::ifstream music(game / "MUSIC/MUSIC.WAD", std::ios::binary);
    if (!music) fail("Falta MUSIC.WAD.");
    const auto tracks = hedEntries(game / "MUSIC/MUSIC.HED");
    index = 0;
    progress(2, 0);
    for (const HedEntry& entry : tracks) {
        const std::string name = lower(entry.name.substr(entry.name.find_last_of('/') + 1));
        add("music/" + name, store(wav(decodeMusic(music, entry), 48000, 2)), 0, 0);
        progress(2, ++index / double(tracks.size()));
    }

    writeFile(destination / "catalog.tsv", catalog.data(), catalog.size()); // last: the set is complete
}

void importDisc(int isoFd, const fs::path& root, const Progress& progress)
{
    const fs::path game = root / "original/extracted";
    std::error_code ec;
    fs::remove(root / "assets/native/audio/catalog.tsv", ec);
    progress(0, 0);
    extractDisc(isoFd, game, progress);
    for (const char* name : {"SLUS_206.07", "SKATE4.HED", "SKATE4.WAD", "STREAMS/STREAMS.WAD", "MUSIC/MUSIC.WAD"})
        if (!fs::exists(game / name)) fail(std::string("Falta ") + name + " no disco. Use o jogo americano (SLUS-20607).");
    installAudio(game, root, progress);
}

} // namespace DisneyImport
