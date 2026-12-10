// Offline check of the graphics worker: VIF1 DMA kicks must leave the same VU1 memory
// and DMAC state with and without the worker. No window and no game data needed.
#include "runtime/ps2_memory.h"
#include "../native/original/graphics/async_gfx.h"

#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <thread>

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

    // A long GIF job must not hold the EE when it only needs the VIF1 channel or the GS registers its
    // interrupt handler touches. The job gives up after five seconds, so a regression fails instead of hanging.
    void runOverlapChecks(PS2Memory &memory)
    {
        constexpr uint32_t kGsCsr = 0x12001000u;
        constexpr uint32_t kGsSiglblid = 0x12001080u;
        std::atomic<bool> release{false}, done{false};
        disney::async_gfx::submit(1u, [] {}, [] {});
        disney::async_gfx::submit(
            2u,
            [&]
            {
                const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
                while (!release.load() && std::chrono::steady_clock::now() < deadline)
                    std::this_thread::yield();
                done = true;
            },
            [] {});

        disney::async_gfx::waitChannel(1u);
        check(!disney::async_gfx::pending(1u), "VIF1 job still pending after waitChannel", 0u);
        check(!done.load(), "waiting for VIF1 also waited for the GIF job", 0u);
        memory.write64(kGsCsr, memory.read64(kGsCsr) & ~0x300ull);
        memory.write64(kGsSiglblid, memory.read64(kGsSiglblid));
        check(!done.load(), "GS CSR/SIGLBLID access waited for the worker", 0u);

        release = true;
        disney::async_gfx::waitChannel(2u);
        check(done.load(), "waitChannel returned before its job ran", 0u);

        std::atomic<bool> slowDone{false};
        disney::async_gfx::submit(
            2u,
            [&]
            {
                std::this_thread::sleep_for(std::chrono::milliseconds(50));
                slowDone = true;
            },
            [] {});
        memory.write64(kGsCsr, 0x200ull); // GS reset
        check(slowDone.load(), "GS reset did not wait for the worker", 0u);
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
    runOverlapChecks(memory);
    disney::async_gfx::shutdown();
    check(finished.load() == 2003u, "worker did not run every job", 0u); // 2000 kicks + 3 overlap jobs

    if (failures != 0)
    {
        std::fprintf(stderr, "native_async_gfx: %d failures (%d without the worker)\n", failures, syncFailures);
        return 1;
    }
    std::puts("native_async_gfx: ok");
    return 0;
}
