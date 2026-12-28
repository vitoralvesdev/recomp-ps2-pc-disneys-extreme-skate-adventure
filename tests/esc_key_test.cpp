// Teste do Esc (src/host/esc_key.h) com uma RAM sintetica.
#include "../src/host/esc_key.h"

#include <cstdio>
#include <cstdlib>
#include <vector>

static void check(bool ok, const char* what)
{
    if (!ok) { std::fprintf(stderr, "FAIL: %s\n", what); std::exit(1); }
}

static uint32_t crc(const char* name)
{
    uint32_t c = 0xFFFFFFFFu;
    for (; *name; ++name) {
        c ^= static_cast<uint8_t>(*name);
        for (int i = 0; i < 8; ++i) c = (c >> 1) ^ (0xEDB88320u & (0u - (c & 1u)));
    }
    return c;
}

int main()
{
    using namespace DisneyEsc;
    check(crc("current_menu_anchor") == kCurrentMenuAnchor, "id do menu");

    std::vector<uint8_t> ram(0x400000, 0);
    const auto put = [&ram](uint32_t at, uint32_t v) { std::memcpy(&ram[at], &v, 4); };
    check(!screenElementExists(ram.data(), ram.size(), kCurrentMenuAnchor), "RAM vazia");
    put(kScreenElementManager, 0x310000);
    put(0x310008, 0x320000);
    put(0x320000, 8);
    put(0x320004, 0x330000);
    const uint32_t bucket = 0x330000 + 12 * (kCurrentMenuAnchor & 0xFF);
    put(bucket, 0x12345600u | (kCurrentMenuAnchor & 0xFF));  // outro id no mesmo balde
    put(bucket + 4, 1);
    check(!screenElementExists(ram.data(), ram.size(), kCurrentMenuAnchor), "sem menu");
    put(bucket + 8, 0x340000);
    put(0x340000, kCurrentMenuAnchor);
    put(0x340004, 0x350000);
    check(screenElementExists(ram.data(), ram.size(), kCurrentMenuAnchor), "menu no encadeamento");
    put(0x340004, 0);
    check(!screenElementExists(ram.data(), ram.size(), kCurrentMenuAnchor), "menu destruido");
    put(0x340008, 0x340000);  // lista corrompida nao trava
    check(!screenElementExists(ram.data(), ram.size(), kCurrentMenuAnchor), "ciclo");

    constexpr uint16_t back = 0x1000, start = 0x0008;
    Mapper esc;
    check(esc.update(true, false, back, start) == start, "jogando = Start");
    check(esc.update(true, true, back, start) == start, "segurado continua Start");
    check(esc.update(false, true, back, start) == 0, "soltou");
    check(esc.update(true, true, back, start) == back, "no menu = voltar");
    std::puts("PASS: menu aberto, Start no jogo, voltar no menu");
}
