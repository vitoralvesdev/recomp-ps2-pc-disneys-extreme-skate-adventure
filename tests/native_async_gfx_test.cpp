// Offline check of the graphics worker: VIF1 DMA kicks must leave the same VU1 memory
// and DMAC state with and without the worker. No window and no game data needed.
#include "runtime/ps2_memory.h"
#include "../native/original/graphics/async_gfx.h"

#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstring>

namespace
{
    constexpr uint32_t kSource = 0x00100000u;
    constexpr uint32_t kVif1Chcr = 0x10009000u;
    constexpr uint32_t kVif1Madr = 0x10009010u;
    constexpr uint32_t kVif1Qwc = 0x10009020u;
    constexpr uint32_t kDStat = 0x1000E010u;
    constexpr uint32_t kQuads = 64u; // vectors unpacked per kick

    int failures = 0;

    void check(bool ok, const char *what, uint32_t round)
    {
        if (ok)
            return;
        if (++failures <= 10)
            std::fprintf(stderr, "FAIL round %u: %s\n", round, what);
    }

    // STCYCL 1/1, UNPACK V4-32 of kQuads vectors to VU1 address 0, padded to a quadword.
    uint32_t buildPacket(uint8_t *ram, uint32_t seed)
    {
        uint32_t *words = reinterpret_cast<uint32_t *>(ram + kSource);
        uint32_t count = 0u;
        words[count++] = 0x01000101u;
        words[count++] = 0x6C000000u | (kQuads << 16);
        for (uint32_t i = 0; i < kQuads * 4u; ++i)
            words[count++] = seed * 4096u + i;
        while (count % 4u != 0u)
            words[count++] = 0u;
        return count / 4u;
    }

    void runRound(PS2Memory &memory, uint32_t round)
    {
        const uint32_t qwc = buildPacket(memory.getRDRAM(), round);
        memory.write32(kDStat, 0x2u); // acknowledge the previous completion
        memory.write32(kVif1Madr, kSource);
        memory.write32(kVif1Qwc, qwc);
        memory.write32(kVif1Chcr, 0x101u);
        // The EE may reuse the buffer as soon as the kick returns.
        std::memset(memory.getRDRAM() + kSource, 0xEE, qwc * 16u);

        const uint32_t stat = memory.read32(kDStat);
        check((stat & 0x2u) != 0u, "VIF1 completion bit missing in D_STAT", round);
        check((memory.read32(kVif1Chcr) & 0x100u) == 0u, "VIF1 still busy after sync", round);
        for (uint32_t i = 0; i < kQuads * 4u; i += 37u)
            check(memory.read32(PS2_VU1_DATA_BASE + i * 4u) == round * 4096u + i, "VU1 data differs", round);
        const auto causes = memory.consumeCompletedDmacCauses();
        check(causes.size() == 1u && causes[0] == 1u, "expected one VIF1 DMAC cause", round);
    }
}

int main()
{
    PS2Memory memory;
    if (!memory.initialize())
    {
        std::fprintf(stderr, "FAIL: memory initialization\n");
        return 1;
    }

    for (uint32_t round = 1u; round <= 20u; ++round)
        runRound(memory, round);
    const int syncFailures = failures;

    std::atomic<uint32_t> finished{0u};
    disney::async_gfx::Hooks hooks;
    hooks.jobFinished = [&finished]() { ++finished; };
    disney::async_gfx::start(std::move(hooks));
    for (uint32_t round = 21u; round <= 2020u; ++round)
        runRound(memory, round);
    disney::async_gfx::shutdown();
    check(finished.load() == 2000u, "worker did not run every kick", 0u);

    if (failures != 0)
    {
        std::fprintf(stderr, "native_async_gfx: %d failures (%d without the worker)\n", failures, syncFailures);
        return 1;
    }
    std::puts("native_async_gfx: ok");
    return 0;
}
