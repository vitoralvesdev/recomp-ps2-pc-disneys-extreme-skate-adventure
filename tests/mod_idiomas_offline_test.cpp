// Teste offline do mod "idiomas" (src/host/mod_idiomas.cpp), sem o runtime do jogo.
//
// Simula as pontes sobre uma RAM falsa: sceOpen/sceRead do SKATE4.HED, sceCdSearchFile do
// SKATE4.WAD e sceCdRead da area virtual, e grava em <saida> o que o runtime serviria
// (qb.pre e .pre de fonte). A comparacao com a simulacao em Python e feita por
// mods/idiomas/ferramentas/idiomas.py comparar.
//
// Uso: mod_idiomas_offline_test <pasta-extraida> <pasta-mods> <idioma> <saida>
// Compila sozinho (nao entra no CMake): inclui o .cpp e fornece PS2Runtime::getIoPaths.
#include "../src/host/mod_idiomas.cpp"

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
        std::cerr << "uso: mod_idiomas_offline_test <pasta-extraida> <pasta-mods> <idioma> <saida>\n";
        return 2;
    }
    using namespace DisneyMods;
    namespace fs = std::filesystem;
    g_paths.cdRoot = fs::path(argv[1]);
    _putenv_s("DISNEY_MODS_DIR", argv[2]);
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
    // Leitura fora da area virtual nao pode ser atendida pelo mod.
    if (serveCdRead(ram.data(), wadLsn + 10, 1, 0x400000)) { std::cerr << "mod atendeu leitura do WAD original\n"; ++failures; }
    uint32_t engine = 0;
    std::memcpy(&engine, &ram[0x00300BE0], 4);
    std::cout << "entradas servidas: " << served << ", idioma do motor em 0x300be0: " << engine << "\n";
    return failures || !served ? 1 : 0;
}
