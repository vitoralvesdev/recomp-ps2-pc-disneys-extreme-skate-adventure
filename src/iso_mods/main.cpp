// Instala os mods de personagem (CJ, Dante) numa copia da ISO do usuario, para emulador de PS2 (docs/mod-iso-ps2.md).
//
// Os scripts e pacotes .pre saem das mesmas funcoes do port (src/host/disc_overlay.cpp, incluido aqui como no teste
// offline). O que no port e nativo (falas, musica, video) vai para os arquivos do disco. A ISO original so e lida.
//
// Uso: disney-mods-iso <original.iso> <nova.iso> [--cj <pasta-do-mod>] [--dante <pasta-do-mod>]
#define NOMINMAX
#include "../host/button_icons.cpp"
#include "../host/disc_overlay.cpp"
#include "../host/idiomas_glifos.cpp"

#include <cstdio>
#include <iostream>
#include <stdexcept>

namespace {
PS2Runtime::IoPaths g_paths;
}

const PS2Runtime::IoPaths& PS2Runtime::getIoPaths() { return g_paths; }

namespace {

namespace fs = std::filesystem;
using Bytes = std::vector<uint8_t>;
using namespace DisneyMods;

constexpr uint32_t kIsoSector = 2048;
constexpr uint32_t kVoiceRate = 22050;          // EZPCM toca as falas do STREAMS.WAD nessa taxa
constexpr uint32_t kMusicRate = 48000;
constexpr uint32_t kMusicInterleave = 0x18000;  // por canal; cada faixa ocupa multiplos de dois blocos

[[noreturn]] void fail(const std::string& what) { throw std::runtime_error(what); }

uint64_t alignUp(uint64_t v, uint64_t a) { return (v + a - 1) / a * a; }

// ------------------------------------------------------------------ ISO9660

class Iso {
public:
    struct File { uint32_t lba = 0, size = 0; bool found = false; };

    explicit Iso(const fs::path& path) : f(path, std::ios::binary | std::ios::in | std::ios::out)
    {
        if (!f) fail("nao foi possivel abrir a ISO");
        const Bytes pvd = read(16 * kIsoSector, kIsoSector);
        if (pvd[0] != 1 || std::memcmp(&pvd[1], "CD001", 5) != 0) fail("nao e uma ISO9660 (esperado um DVD .iso de 2048 bytes por setor)");
        root = {le(&pvd[156 + 2]), le(&pvd[156 + 10]), true};
        f.seekg(0, std::ios::end);
        end = alignUp(static_cast<uint64_t>(f.tellg()), kIsoSector);
    }

    Bytes read(uint64_t at, uint64_t size)
    {
        Bytes out(static_cast<size_t>(size));
        f.seekg(static_cast<std::streamoff>(at));
        if (size && !f.read(reinterpret_cast<char*>(out.data()), static_cast<std::streamsize>(size))) fail("ISO truncada");
        return out;
    }

    // `path` como "STREAMS/STREAMS.HED"
    File find(const std::string& path)
    {
        File dir = root;
        size_t from = 0;
        while (true) {
            const size_t slash = path.find('/', from);
            const std::string part = path.substr(from, slash == std::string::npos ? std::string::npos : slash - from);
            File next;
            for (const Bytes& r : records(dir))
                if (name(r) == part) next = {le(&r[2]), le(&r[10]), true};
            if (!next.found || slash == std::string::npos) return next;
            dir = next;
            from = slash + 1;
        }
    }

    Bytes content(const std::string& path)
    {
        const File file = find(path);
        if (!file.found) fail("a ISO nao tem " + path);
        return read(static_cast<uint64_t>(file.lba) * kIsoSector, file.size);
    }

    // Grava o arquivo no fim da imagem e aponta o diretorio para ele: os primeiros `keep` bytes do atual, zeros ate
    // `tailAt` e `tail`. Cria a entrada se o arquivo nao existe (so em pastas, nunca na raiz).
    void put(const std::string& path, uint64_t keep, uint64_t tailAt, const Bytes& tail)
    {
        const File old = find(path);
        if (keep && (!old.found || keep > old.size)) fail("arquivo inesperado: " + path);
        const uint64_t at = end, size = tailAt + tail.size();
        if (size >= 0xFFFFFFFFull || at / kIsoSector >= 0xFFFFFFFFull) fail("arquivo grande demais: " + path);
        for (uint64_t done = 0; done < keep;) {
            const uint64_t n = std::min<uint64_t>(keep - done, 4u << 20);
            write(at + done, read(static_cast<uint64_t>(old.lba) * kIsoSector + done, n));
            done += n;
        }
        if (tailAt > keep) write(at + keep, Bytes(static_cast<size_t>(tailAt - keep), 0));
        write(at + tailAt, tail);
        end = alignUp(at + size, kIsoSector);
        if (end > at + size) write(at + size, Bytes(static_cast<size_t>(end - at - size), 0));
        setEntry(path, static_cast<uint32_t>(at / kIsoSector), static_cast<uint32_t>(size));
    }

    void finish()
    {
        uint8_t both[8];
        putBoth(both, static_cast<uint32_t>(end / kIsoSector));
        write(16 * kIsoSector + 80, Bytes(both, both + 8));
        // O disco tambem tem UDF, que continuaria apontando para os arquivos antigos. O PS2 le so o ISO9660, entao a
        // sequencia de reconhecimento do UDF (BEA01/NSR02/TEA01) e apagada para o computador mostrar o mesmo conteudo.
        for (uint32_t s = 17; s < 32; ++s) {
            const Bytes id = read(static_cast<uint64_t>(s) * kIsoSector + 1, 5);
            const std::string tag(id.begin(), id.end());
            if (tag == "BEA01" || tag == "NSR02" || tag == "NSR03" || tag == "TEA01")
                write(static_cast<uint64_t>(s) * kIsoSector, Bytes(kIsoSector, 0));
        }
        f.flush();
        if (!f) fail("erro ao gravar a ISO");
    }

private:
    std::fstream f;
    File root;
    uint64_t end = 0;

    static uint32_t le(const uint8_t* p) { uint32_t v; std::memcpy(&v, p, 4); return v; }
    static void putBoth(uint8_t* p, uint32_t v)
    {
        std::memcpy(p, &v, 4);
        for (int i = 0; i < 4; ++i) p[4 + i] = static_cast<uint8_t>(v >> (24 - 8 * i));
    }

    static std::string name(const Bytes& r)
    {
        std::string n(reinterpret_cast<const char*>(&r[33]), r[32]);
        return n.substr(0, n.find(';'));
    }

    void write(uint64_t at, const Bytes& data)
    {
        f.seekp(static_cast<std::streamoff>(at));
        if (!data.empty() && !f.write(reinterpret_cast<const char*>(data.data()), static_cast<std::streamsize>(data.size())))
            fail("erro ao gravar a ISO (falta de espaco?)");
    }

    std::vector<Bytes> records(const File& dir)
    {
        const Bytes d = read(static_cast<uint64_t>(dir.lba) * kIsoSector, dir.size);
        std::vector<Bytes> out;
        for (size_t i = 0; i < d.size();) {
            const size_t len = d[i];
            if (!len) { i = static_cast<size_t>(alignUp(i + 1, kIsoSector)); continue; }
            if (len < 34 || i + len > d.size()) fail("diretorio da ISO invalido");
            out.emplace_back(d.begin() + i, d.begin() + i + len);
            i += len;
        }
        return out;
    }

    void setEntry(const std::string& path, uint32_t lba, uint32_t size)
    {
        const size_t slash = path.find_last_of('/');
        const std::string leaf = slash == std::string::npos ? path : path.substr(slash + 1);
        const std::string parent = slash == std::string::npos ? std::string() : path.substr(0, slash);
        if (parent.find('/') != std::string::npos) fail("caminho nao suportado: " + path);
        const File dir = parent.empty() ? root : find(parent);
        if (!dir.found) fail("a ISO nao tem a pasta " + parent);
        std::vector<Bytes> list = records(dir);
        auto it = std::find_if(list.begin() + 2, list.end(), [&](const Bytes& r) { return name(r) == leaf; });
        if (it == list.end()) {
            if (parent.empty() || list.size() < 3) fail("nao e possivel criar " + path);
            // entrada nova: copia os campos (data, flags) de um arquivo da pasta, com o nome novo, em ordem alfabetica
            const std::string full = leaf + ";1";
            Bytes r(list[2].begin(), list[2].begin() + 33);
            r.insert(r.end(), full.begin(), full.end());
            if (r.size() & 1) r.push_back(0);
            r[0] = static_cast<uint8_t>(r.size());
            r[32] = static_cast<uint8_t>(full.size());
            it = std::find_if(list.begin() + 2, list.end(), [&](const Bytes& x) { return name(x) > leaf; });
            it = list.insert(it, std::move(r));
        }
        putBoth(&(*it)[2], lba);
        putBoth(&(*it)[10], size);

        Bytes packed;  // um registro nunca atravessa o limite de um setor
        for (const Bytes& r : list) {
            if (packed.size() / kIsoSector != (packed.size() + r.size() - 1) / kIsoSector)
                packed.resize(static_cast<size_t>(alignUp(packed.size(), kIsoSector)), 0);
            packed.insert(packed.end(), r.begin(), r.end());
        }
        const uint64_t room = alignUp(dir.size, kIsoSector);
        if (packed.size() > room) fail("nao ha espaco na pasta " + parent + " da ISO");
        const uint32_t dirSize = std::max(dir.size, static_cast<uint32_t>(packed.size()));
        packed.resize(static_cast<size_t>(room), 0);
        if (dirSize != dir.size && !parent.empty()) {
            putBoth(&packed[10], dirSize);  // registro "." da propria pasta
            const uint64_t base = static_cast<uint64_t>(root.lba) * kIsoSector;
            Bytes top = read(base, root.size);
            for (size_t i = 0; i < top.size();) {
                if (!top[i]) { i = static_cast<size_t>(alignUp(i + 1, kIsoSector)); continue; }
                if (le(&top[i + 2]) == dir.lba) putBoth(&top[i + 10], dirSize);
                i += top[i];
            }
            write(base, top);
        }
        write(static_cast<uint64_t>(dir.lba) * kIsoSector, packed);
    }
};

// ------------------------------------------------------------------ audio

struct Pcm { uint32_t rate = 0; std::vector<std::vector<int16_t>> channels; };

Pcm readWav(const fs::path& path)
{
    Bytes d;
    if (!readFile(path, d) || d.size() < 12 || std::memcmp(d.data(), "RIFF", 4) || std::memcmp(&d[8], "WAVE", 4))
        fail("WAV invalido: " + utf8(path));
    uint16_t format = 0, channels = 0, bits = 0;
    uint32_t rate = 0;
    for (size_t p = 12; p + 8 <= d.size();) {
        const uint32_t len = rd32(&d[p + 4]);
        const size_t body = p + 8, size = std::min<size_t>(len, d.size() - body);
        if (!std::memcmp(&d[p], "fmt ", 4) && size >= 16) {
            format = rd16(&d[body]); channels = rd16(&d[body + 2]); rate = rd32(&d[body + 4]); bits = rd16(&d[body + 14]);
        } else if (!std::memcmp(&d[p], "data", 4)) {
            if ((format != 1 && format != 0xFFFE) || bits != 16 || channels < 1 || channels > 2 || !rate) break;
            Pcm out;
            out.rate = rate;
            out.channels.resize(channels);
            for (size_t i = body; i + 2u * channels <= body + size; i += 2u * channels)
                for (uint16_t c = 0; c < channels; ++c)
                    out.channels[c].push_back(static_cast<int16_t>(rd16(&d[i + 2u * c])));
            if (out.channels[0].empty()) break;
            return out;
        }
        p = body + len + (len & 1);
    }
    fail("WAV precisa ser PCM de 16 bits, mono ou estereo: " + utf8(path));
}

// Interpolacao linear; ao reduzir a taxa, cada amostra e a media da janela que ela cobre.
std::vector<int16_t> resample(const std::vector<int16_t>& in, uint32_t from, uint32_t to)
{
    if (from == to) return in;
    const double step = static_cast<double>(from) / to;
    const size_t count = static_cast<size_t>(in.size() / step);
    const int taps = std::max(1, static_cast<int>(std::ceil(step)));
    std::vector<int16_t> out(count);
    for (size_t i = 0; i < count; ++i) {
        double sum = 0;
        for (int k = 0; k < taps; ++k) {
            const double x = i * step + k * step / taps;
            const size_t a = std::min(static_cast<size_t>(x), in.size() - 1), b = std::min(a + 1, in.size() - 1);
            sum += in[a] + (in[b] - in[a]) * (x - std::floor(x));
        }
        out[i] = static_cast<int16_t>(std::clamp(std::lround(sum / taps), -32768L, 32767L));
    }
    return out;
}

// PS-ADPCM (16 bytes para 28 amostras), sem marcas de repeticao, como nos arquivos do jogo.
Bytes encodeAdpcm(const std::vector<int16_t>& pcm)
{
    static constexpr int coeff[5][2] = {{0, 0}, {60, 0}, {115, -52}, {98, -55}, {122, -60}};
    Bytes out;
    int prev = 0, prev2 = 0;
    for (size_t at = 0; at < pcm.size(); at += 28) {
        int in[28] = {};
        for (size_t i = 0; i < 28 && at + i < pcm.size(); ++i) in[i] = pcm[at + i];
        uint8_t best[16] = {};
        int bestPrev = 0, bestPrev2 = 0;
        int64_t bestError = -1;
        for (int filter = 0; filter < 5; ++filter)
            for (int shift = 0; shift <= 12; ++shift) {
                uint8_t block[16] = {static_cast<uint8_t>(shift | (filter << 4)), 0};
                int p1 = prev, p2 = prev2;
                int64_t error = 0;
                for (int i = 0; i < 28 && (bestError < 0 || error < bestError); ++i) {
                    const int predict = (p1 * coeff[filter][0] + p2 * coeff[filter][1] + 32) >> 6;
                    const int n = std::clamp(static_cast<int>(std::lround((in[i] - predict) * double(1 << shift) / 4096.0)), -8, 7);
                    const int value = std::clamp(((n * 4096) >> shift) + predict, -32768, 32767);
                    block[2 + i / 2] |= static_cast<uint8_t>((n & 15) << (i % 2 * 4));
                    error += static_cast<int64_t>(in[i] - value) * (in[i] - value);
                    p2 = p1;
                    p1 = value;
                }
                if (bestError < 0 || error < bestError) {
                    bestError = error;
                    std::memcpy(best, block, 16);
                    bestPrev = p1;
                    bestPrev2 = p2;
                }
            }
        out.insert(out.end(), best, best + 16);
        prev = bestPrev;
        prev2 = bestPrev2;
    }
    return out;
}

// ------------------------------------------------------------------ indices .HED

// Os indices MUSIC.HED e STREAMS.HED: deslocamento, tamanho, nome terminado em 0 e alinhado a 4; o fim e um int -1.
struct Index {
    Bytes bytes;  // sem o terminador
    explicit Index(const Bytes& hed)
    {
        size_t p = 0;
        while (p + 4 <= hed.size() && rd32(&hed[p]) != 0xFFFFFFFFu) {
            size_t e = p + 8;
            while (e < hed.size() && hed[e]) ++e;
            if (e >= hed.size()) fail("indice de audio invalido");
            p = (e + 4) & ~size_t(3);
        }
        if (p + 4 > hed.size()) fail("indice de audio sem terminador");
        bytes.assign(hed.begin(), hed.begin() + p);
    }
    void add(const std::string& name, uint32_t offset, uint32_t size)
    {
        wr32(bytes, offset);
        wr32(bytes, size);
        bytes.insert(bytes.end(), name.begin(), name.end());
        bytes.resize((bytes.size() + 4) & ~size_t(3), 0);
    }
    Bytes finished() const
    {
        Bytes out = bytes;
        wr32(out, 0xFFFFFFFFu);
        return out;
    }
};

// ------------------------------------------------------------------ instalacao

struct Mod { const detail::ModSkater skater; fs::path dir; };

const Overlay* overlayOf(const char* name)
{
    for (const Overlay& o : state().overlays)
        if (o.hedName == name) return &o;
    return nullptr;
}

bool preHas(const Bytes& bytes, const std::string& entry)
{
    Pre pre;
    if (!parsePre(bytes, pre)) fail("pacote .pre nao reconhecido");
    return std::any_of(pre.entries.begin(), pre.entries.end(), [&](const PreEntry& e) { return lower(e.name) == entry; });
}

void install(Iso& iso, const std::vector<Mod>& mods, const fs::path& work)
{
    if (!iso.find("SLUS_206.07").found) fail("esta ISO nao e a SLUS_206.07 (versao NTSC-U)");

    const Bytes hed = iso.content("SKATE4.HED"), wad = iso.content("SKATE4.WAD");
    const std::vector<HedEntry> entries = parseHed(hed.data(), hed.size());
    for (const HedEntry& e : entries)
        if (e.name == "\\pre\\anims_kid.pre") {
            if (static_cast<uint64_t>(e.offset) + e.size > wad.size()) fail("SKATE4.HED nao confere com o SKATE4.WAD");
            const Bytes kid(wad.begin() + e.offset, wad.begin() + e.offset + e.size);
            if (preHas(kid, "models\\cj\\cj.skin.ps2") || preHas(kid, "models\\dante\\dante.skin.ps2"))
                fail("esta ISO ja tem um mod instalado: parta sempre da ISO original");
        }
    {
        std::ofstream out(work / "SKATE4.WAD", std::ios::binary);
        out.write(reinterpret_cast<const char*>(wad.data()), static_cast<std::streamsize>(wad.size()));
        if (!out) fail("nao foi possivel gravar os arquivos temporarios");
    }

    // Os mesmos scripts e pacotes que o port monta em memoria.
    g_paths.cdRoot = work;
    State& s = state();
    configure(s);
    s.artFixes = false;
    s.portMenu = false;
    build(s, entries);

    const Overlay* kid = overlayOf("\\pre\\anims_kid.pre");
    if (!overlayOf("\\pre\\qb.pre") || !overlayOf("\\pre\\skateshop.pre") || !overlayOf("\\pre\\skateshopped.pre") || !kid)
        fail("os scripts do jogo nao foram reconhecidos; nada foi instalado");
    for (const Mod& m : mods) {
        const std::string tag = m.skater.tag;
        if (!preHas(kid->bytes, "models\\" + tag + "\\" + tag + ".skin.ps2"))
            fail("o mod " + tag + " nao foi aplicado (veja as mensagens acima)");
    }

    // SKATE4: os pacotes novos vao para o fim do WAD e o HED (mesmo tamanho) passa a apontar para eles.
    Bytes newHed = hed, tail;
    const uint64_t wadTail = alignUp(wad.size(), kIsoSector);
    for (const Overlay& o : s.overlays) {
        const uint64_t at = wadTail + tail.size();
        for (const HedEntry& e : entries)
            if (e.name == o.hedName) {
                put32(&newHed[e.fieldOffset], static_cast<uint32_t>(at));
                put32(&newHed[e.fieldOffset + 4], static_cast<uint32_t>(o.bytes.size()));
            }
        tail.insert(tail.end(), o.bytes.begin(), o.bytes.end());
        tail.resize(static_cast<size_t>(alignUp(tail.size(), kIsoSector)), 0);
    }
    iso.put("SKATE4.WAD", wad.size(), wadTail, tail);
    iso.put("SKATE4.HED", 0, 0, newHed);

    // Falas: no port sao tocadas pelo mixer nativo; aqui viram PS-ADPCM dentro do STREAMS.WAD.
    Index streams(iso.content("STREAMS/STREAMS.HED"));
    const uint32_t streamsSize = iso.find("STREAMS/STREAMS.WAD").size;
    const uint64_t streamsTail = alignUp(streamsSize, kIsoSector);
    Bytes voices;
    int count = 0;
    for (const Mod& m : mods)
        for (const std::string& name : modVoices(s, m.skater.tag)) {
            const Pcm wav = readWav(m.dir / "vozes" / (name + ".wav"));
            std::vector<int16_t> mono = wav.channels[0];
            if (wav.channels.size() == 2)
                for (size_t i = 0; i < mono.size(); ++i) mono[i] = static_cast<int16_t>((mono[i] + wav.channels[1][i]) / 2);
            Bytes data(16, 0);  // como os originais, comeca com um bloco vazio
            const Bytes coded = encodeAdpcm(resample(mono, wav.rate, kVoiceRate));
            data.insert(data.end(), coded.begin(), coded.end());
            streams.add("\\Streams\\pros\\" + std::string(m.skater.tag) + "\\" + name,
                        static_cast<uint32_t>(streamsTail + voices.size()), static_cast<uint32_t>(data.size()));
            voices.insert(voices.end(), data.begin(), data.end());
            voices.resize(static_cast<size_t>(alignUp(voices.size(), kIsoSector)), 0);
            ++count;
        }
    if (count) {
        iso.put("STREAMS/STREAMS.WAD", streamsSize, streamsTail, voices);
        iso.put("STREAMS/STREAMS.HED", 0, 0, streams.finished());
    }
    std::printf("falas gravadas: %d\n", count);

    // Musica da selecao: estereo 48 kHz, blocos de 0x18000 alternando esquerda e direita.
    Index music(iso.content("MUSIC/MUSIC.HED"));
    const uint32_t musicSize = iso.find("MUSIC/MUSIC.WAD").size;
    const uint64_t block = 2ull * kMusicInterleave, musicTail = alignUp(musicSize, block);
    Bytes tracks;
    for (const Mod& m : mods) {
        const fs::path path = m.dir / "musica" / (std::string(m.skater.tag) + ".wav");
        std::error_code ec;
        if (!fs::is_regular_file(path, ec)) continue;
        const Pcm wav = readWav(path);
        Bytes side[2];
        for (size_t c = 0; c < 2; ++c)
            side[c] = encodeAdpcm(resample(wav.channels[std::min(c, wav.channels.size() - 1)], wav.rate, kMusicRate));
        const size_t length = side[0].size();
        const size_t blocks = static_cast<size_t>(alignUp(length, kMusicInterleave) / kMusicInterleave);
        const size_t at = tracks.size();
        tracks.resize(at + blocks * static_cast<size_t>(block), 0);
        for (size_t b = 0; b < blocks; ++b)
            for (size_t c = 0; c < 2; ++c) {
                const size_t from = b * kMusicInterleave;
                const size_t n = std::min<size_t>(kMusicInterleave, side[c].size() - from);
                std::memcpy(&tracks[at + b * static_cast<size_t>(block) + c * kMusicInterleave], &side[c][from], n);
            }
        music.add("music\\" + std::string(m.skater.display), static_cast<uint32_t>(musicTail + at),
                  static_cast<uint32_t>(2 * length));
        std::printf("musica gravada: %s\n", m.skater.tag);
    }
    if (!tracks.empty()) {
        iso.put("MUSIC/MUSIC.WAD", musicSize, musicTail, tracks);
        iso.put("MUSIC/MUSIC.HED", 0, 0, music.finished());
    }

    // Video da selecao: o jogo procura \MOVIES\<NOME>.PSS direto no disco.
    for (const Mod& m : mods) {
        const fs::path path = m.dir / "video" / (std::string(m.skater.tag) + ".pss");
        std::error_code ec;
        if (!fs::is_regular_file(path, ec)) continue;
        Bytes video;
        if (!readFile(path, video) || video.empty()) fail("video ilegivel: " + utf8(path));
        std::string leaf = std::string(m.skater.tag) + ".PSS";
        std::transform(leaf.begin(), leaf.end(), leaf.begin(), [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
        iso.put("MOVIES/" + leaf, 0, 0, video);
        std::printf("video gravado: %s\n", leaf.c_str());
    }
    iso.finish();
}

} // namespace

int wmain(int argc, wchar_t** argv)
{
    const auto usage = [] {
        std::fputs("uso: disney-mods-iso <original.iso> <nova.iso> [--cj <pasta-do-mod>] [--dante <pasta-do-mod>]\n", stderr);
        return 2;
    };
    if (argc < 5 || argc % 2 == 0) return usage();
    const fs::path source = argv[1], target = argv[2];
    fs::path cj, dante;
    for (int i = 3; i + 1 < argc; i += 2) {
        if (std::wstring(argv[i]) == L"--cj") cj = argv[i + 1];
        else if (std::wstring(argv[i]) == L"--dante") dante = argv[i + 1];
        else return usage();
    }
    std::vector<Mod> mods;  // mesma ordem do port: CJ antes do Dante
    if (!cj.empty()) mods.push_back({detail::ModSkater{}, cj});
    if (!dante.empty()) mods.push_back({detail::kDanteSkater, dante});

    fs::path partial = target, work = target;
    partial += L".parcial";
    work += L".tmp";
    std::error_code ec;
    bool created = false;
    try {
        if (fs::exists(target, ec) || fs::exists(partial, ec) || fs::exists(work, ec))
            fail("o destino (ou os arquivos .parcial/.tmp dele) ja existe");
        for (const Mod& m : mods)
            for (const char* ext : {".skin.ps2", ".tex.ps2", ".cas.ps2", "board.skin.ps2", "board.tex.ps2", "board.cas.ps2"}) {
                const fs::path file = m.dir / "models" / m.skater.tag / (std::string(m.skater.tag) + ext);
                if (!fs::is_regular_file(file, ec)) fail("falta no mod: " + utf8(file));
            }

        // So o que e do PS2: sem idioma, widescreen, icones de PC, co-op nem a foto experimental do CJ.
        _wputenv_s(L"DISNEY_MODS_ATIVOS", cj.empty() ? L"dante" : dante.empty() ? L"cj" : L"cj,dante");
        _wputenv_s(L"DISNEY_MOD_CJ_DIR", cj.c_str());
        _wputenv_s(L"DISNEY_MOD_DANTE_DIR", dante.c_str());
        _wputenv_s(L"DISNEY_IDIOMA", L"en");
        _wputenv_s(L"DISNEY_WIDESCREEN", L"0");
        _wputenv_s(L"DISNEY_BUTTON_ICONS", L"original");
        _wputenv_s(L"DISNEY_MOD_CJ_FOTO", L"nao");

        std::puts("copiando a ISO original...");
        std::fflush(stdout);
        created = true;
        fs::create_directories(work);
        fs::copy_file(source, partial);
        fs::permissions(partial, fs::perms::owner_write, fs::perm_options::add);
        {
            Iso iso(partial);
            install(iso, mods, work);
        }
        fs::rename(partial, target);
        fs::remove_all(work, ec);
        std::puts("pronto.");
        return 0;
    } catch (const std::exception& e) {
        std::fprintf(stderr, "erro: %s\n", e.what());
        if (created) {
            fs::remove(partial, ec);
            fs::remove_all(work, ec);
        }
        return 1;
    }
}
