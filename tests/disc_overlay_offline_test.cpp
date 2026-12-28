// Teste offline dos idiomas (src/host/disc_overlay.cpp), sem o runtime do jogo.
//
// Simula as pontes sobre uma RAM falsa: sceOpen/sceRead do SKATE4.HED, sceCdSearchFile do
// SKATE4.WAD e sceCdRead da area virtual, e grava em <saida> o que o runtime serviria
// (qb.pre e .pre de fonte). A comparacao com a simulacao em Python e feita por
// languages/scripts/idiomas.py comparar.
//
// Uso: disc_overlay_offline_test <pasta-extraida> <pasta-idiomas> <idioma> <saida>
// Compila sozinho (nao entra no CMake): inclui o .cpp e fornece PS2Runtime::getIoPaths.
#include "../src/host/button_icons.cpp"
#include "../src/host/disc_overlay.cpp"
#include "../src/host/idiomas_glifos.cpp"

#include <cstdio>
#include <cstdlib>
#include <iostream>

namespace {
PS2Runtime::IoPaths g_paths;
}

const PS2Runtime::IoPaths& PS2Runtime::getIoPaths() { return g_paths; }

int main(int argc, char** argv)
{
    if (argc != 5) {
        std::cerr << "uso: disc_overlay_offline_test <pasta-extraida> <pasta-idiomas> <idioma> <saida>\n";
        return 2;
    }
    using namespace DisneyMods;
    namespace fs = std::filesystem;
    g_paths.cdRoot = fs::path(argv[1]);
    _putenv_s("DISNEY_IDIOMAS_DIR", argv[2]);
    _putenv_s("DISNEY_IDIOMA", argv[3]);
    const fs::path out = fs::path(argv[4]);
    fs::create_directories(out);

    std::fprintf(stderr, "[teste] inicio\n");
    std::vector<uint8_t> ram(PS2_RAM_SIZE, 0);
    auto putString = [&](uint32_t addr, const std::string& s) { std::memcpy(&ram[addr], s.c_str(), s.size() + 1); };

    std::vector<uint8_t> hed;
    if (!readFile(g_paths.cdRoot / "SKATE4.HED", hed)) { std::cerr << "SKATE4.HED nao encontrado\n"; return 1; }

    // sceOpen + sceRead do HED
    putString(0x1000, "cdrom0:\\SKATE4.HED;1");
    std::fprintf(stderr, "[teste] onOpen\n");
    onOpen(ram.data(), 0x1000, 7);
    std::fprintf(stderr, "[teste] onRead\n");
    const uint32_t hedAddr = 0x100000;
    std::memcpy(&ram[hedAddr], hed.data(), hed.size());
    onRead(ram.data(), 7, hedAddr, static_cast<int32_t>(hed.size()));
    onClose(7);
    std::fprintf(stderr, "[teste] HED lido\n");
    const auto patched = parseHed(&ram[hedAddr], hed.size());

    // sceCdSearchFile do WAD
    const uint32_t wadLsn = 0x00123456;
    putString(0x3000, "\\SKATE4.WAD;1");
    std::memcpy(&ram[0x2000], &wadLsn, 4);
    onCdSearchFile(ram.data(), 0x2000, 0x3000, 1);

    int served = 0, failures = 0;
    const auto original = parseHed(hed.data(), hed.size());
    for (size_t i = 0; i < patched.size(); ++i) {
        if (patched[i].offset == original[i].offset && patched[i].size == original[i].size) continue;
        // Mesmo padrao de FUN_0026e460: size>>11 setores e, se sobrar, mais um setor.
        const uint32_t off = patched[i].offset, size = patched[i].size;
        if (off & 0x7FF) { std::cerr << "offset desalinhado: " << patched[i].name << "\n"; ++failures; continue; }
        const uint32_t lbn = wadLsn + (off >> 11), full = size >> 11, rest = size & 0x7FF;
        const uint32_t dst = 0x400000;
        std::fill(ram.begin() + dst, ram.begin() + dst + full * 2048ull + 2048, 0);
        if (full && !serveCdRead(ram.data(), lbn, full, dst)) { std::cerr << "leitura recusada: " << patched[i].name << "\n"; ++failures; continue; }
        if (rest && !serveCdRead(ram.data(), lbn + full, 1, dst + full * 2048u)) { std::cerr << "sobra recusada: " << patched[i].name << "\n"; ++failures; continue; }
        std::string leaf = patched[i].name.substr(patched[i].name.find_last_of('\\') + 1);
        std::ofstream f(out / leaf, std::ios::binary);
        f.write(reinterpret_cast<const char*>(&ram[dst]), size);
        std::cout << patched[i].name << " -> 0x" << std::hex << off << std::dec << " " << size << " bytes\n";
        ++served;
    }
    // Leitura fora da area virtual nao pode ser atendida.
    if (serveCdRead(ram.data(), wadLsn + 10, 1, 0x400000)) { std::cerr << "leitura do WAD original foi atendida\n"; ++failures; }
    std::cout << "entradas servidas: " << served << "\n";

    // Mod do CJ: STREAMS.HED ganha as vozes do CJ (o motor so toca `Playstream` de nomes que estao nessa lista).
    {
        std::vector<uint8_t> shed;
        if (!readFile(g_paths.cdRoot / "STREAMS" / "STREAMS.HED", shed)) { std::cerr << "STREAMS.HED nao encontrado\n"; return 1; }
        const char* cjOn = std::getenv("DISNEY_MODS_ATIVOS");
        const auto listEntries = [](const uint8_t* b, size_t n, std::vector<std::string>& names) {
            size_t p = 0;
            while (p + 4 <= n && rd32(b + p) != 0xFFFFFFFFu) {
                const char* nm = reinterpret_cast<const char*>(b + p + 8);
                names.emplace_back(nm);
                p += 8 + ((std::strlen(nm) + 4) & ~static_cast<size_t>(3));
            }
            return p;
        };
        std::vector<std::string> before;
        const size_t endBefore = listEntries(shed.data(), shed.size(), before);
        putString(0x5000, "cdrom0:\\STREAMS\\STREAMS.HED;1");
        onOpen(ram.data(), 0x5000, 9);
        // Como o jogo: mede o arquivo (SEEK_END) e reserva esse tamanho arredondado para 2048.
        const size_t reported = static_cast<size_t>(onSeek(9, 2, static_cast<int32_t>(shed.size())));
        const size_t cap = (reported + 0x7FF) & ~static_cast<size_t>(0x7FF);
        const uint32_t sAddr = 0x600000;
        std::fill(ram.begin() + sAddr, ram.begin() + sAddr + cap + 4096, 0xCD);
        std::memcpy(&ram[sAddr], shed.data(), shed.size());
        onRead(ram.data(), 9, sAddr, static_cast<int32_t>(shed.size()));
        onClose(9);
        std::vector<std::string> after;
        const size_t endAfter = listEntries(&ram[sAddr], cap, after);
        const bool on = cjOn && (std::string(cjOn).find("cj") != std::string::npos || std::string(cjOn).find("dante") != std::string::npos);
        int added = 0;
        for (const auto& n : after) if (n.rfind("\\Streams\\pros\\cj\\cj_", 0) == 0 || n.rfind("\\Streams\\pros\\dante\\dante_", 0) == 0) ++added;
        std::cout << "STREAMS.HED: " << before.size() << " -> " << after.size() << " entradas (" << added << " de mods), fim em " << endAfter << " de " << cap << "\n";
        if (on) {
            if (added == 0 || reported <= shed.size() || after.size() != before.size() + added || endAfter + 4 > cap || !std::equal(before.begin(), before.end(), after.begin())) { std::cerr << "STREAMS.HED do CJ invalido\n"; ++failures; }
        } else if (reported != shed.size() || after.size() != before.size() || endBefore != endAfter) { std::cerr << "STREAMS.HED mudou com o mod desligado\n"; ++failures; }
    }
    // Sem o mod, um save feito com o personagem ainda pede o perfil dele e as entradas <Nome>Body/<Nome>Board.
    {
        const char* env = std::getenv("DISNEY_MODS_ATIVOS");
        const std::string mods = env ? env : "";
        std::vector<uint8_t> raw, tricks;
        Pre pre;
        if (readFile(out / "qb.pre", raw) && parsePre(raw, pre))
            for (auto& pe : pre.entries)
                if (lower(pe.name) == "scripts\\disneytricks.qb" && loadData(pe)) tricks = pe.data;
        for (const detail::ModSkater& sk : {detail::ModSkater{}, detail::kDanteSkater}) {
            if (mods.find(sk.tag) != std::string::npos) continue;
            if (tricks.empty()) { std::cerr << "qb.pre sem o perfil reserva de " << sk.tag << "\n"; ++failures; continue; }
            const std::string display = sk.display;
            for (const std::string& name : {std::string(sk.tag), std::string("appearance_") + sk.tag, display + "Body", display + "Board"}) {
                uint8_t sum[4];
                const uint32_t value = detail::QbWriter::checksum(name.c_str());
                std::memcpy(sum, &value, 4);
                if (std::search(tricks.begin(), tricks.end(), sum, sum + 4) == tricks.end()) {
                    std::cerr << "perfil reserva sem " << name << "\n";
                    ++failures;
                }
            }
            const std::string ownModels = std::string("models/") + sk.tag + "/";
            if (std::search(tricks.begin(), tricks.end(), ownModels.begin(), ownModels.end()) != tricks.end()) {
                std::cerr << "perfil reserva aponta para arquivos do mod " << sk.tag << "\n";
                ++failures;
            }
            std::cout << "perfil reserva conferido: " << sk.tag << "\n";
        }
    }
    return failures || !served ? 1 : 0;
}
