// Offline VU1 benchmark: replays jobs captured by DISNEY_VU_CAPTURE (last-vu-job.bin) through the compiled programs.
// XGKICK packets are collected and not forwarded, so it measures only the VU1 code and PATH1. Prints cycles, time per
// job and a hash of the packets, data memory and registers, which must not change when the VU code is optimized.
#include "ps2_vu1_impl.inl"
#include "runtime/ps2_memory.h"
#include <chrono>
#include <cstdio>
#include <memory>

static int run(int argc, char **argv)
{
    auto memory = std::make_unique<PS2Memory>();
    if (!memory->initialize())
        return 1;
    auto gs = std::make_unique<GS>();
    double totalNs = 0.0;
    uint64_t totalCycles = 0;
    for (int a = 1; a < argc; ++a)
    {
        uint32_t header[4];
        VU1State state;
        std::vector<uint8_t> data(0x4000);
        FILE *file = std::fopen(argv[a], "rb");
        if (!file || std::fread(header, sizeof(header), 1, file) != 1 || header[3] != sizeof(VU1State) ||
            std::fread(&state, sizeof(state), 1, file) != 1 ||
            std::fread(memory->getVU1Code(), 1, 0x4000, file) != 0x4000 || std::fread(data.data(), 1, 0x4000, file) != 0x4000)
        {
            std::printf("skip %s\n", argv[a]);
            if (file)
                std::fclose(file);
            continue;
        }
        std::fclose(file);
        auto vu = std::make_unique<VU1Interpreter>(VU1Interpreter::Unit::VU1);
        std::vector<uint8_t> work = data;
        Vu1PacketSink sink;
        sink.forward = false;
        packetSink = &sink;
        const auto job = [&] {
            vu->state() = state;
            work = data;
            sink.packets.clear();
            const uint64_t before = vu->state().cycles;
            vu->execute(memory->getVU1Code(), 0x4000, work.data(), 0x4000, *gs, memory.get(), header[0], header[1], header[2], 65536);
            return vu->state().cycles - before;
        };
        const uint64_t cycles = job();
        uint64_t hash = 1469598103934665603ull;
        const auto mix = [&](const void *p, size_t n) {
            for (size_t i = 0; i < n; ++i)
                hash = (hash ^ static_cast<const uint8_t *>(p)[i]) * 1099511628211ull;
        };
        size_t bytes = 0;
        for (const auto &packet : sink.packets)
        {
            mix(packet.data(), packet.size());
            bytes += packet.size();
        }
        mix(work.data(), work.size());
        mix(vu->state().vf, sizeof(vu->state().vf));
        mix(vu->state().vi, sizeof(vu->state().vi));
        constexpr int kRuns = 20000;
        double best = 1e30;
        for (int round = 0; round < 5; ++round)
        {
            const auto start = std::chrono::steady_clock::now();
            for (int i = 0; i < kRuns; ++i)
                job();
            best = std::min(best, std::chrono::duration<double, std::nano>(std::chrono::steady_clock::now() - start).count() / kRuns);
        }
        packetSink = nullptr;
        std::printf("%s entry=%x cycles=%llu packets=%zu bytes=%zu ns=%.0f hash=%016llx\n", argv[a], header[0],
                    static_cast<unsigned long long>(cycles), sink.packets.size(), bytes, best, static_cast<unsigned long long>(hash));
        totalNs += best;
        totalCycles += cycles;
    }
    std::printf("total cycles=%llu ns=%.0f nsPerCycle=%.3f\n", static_cast<unsigned long long>(totalCycles), totalNs,
                totalCycles ? totalNs / totalCycles : 0.0);
    return 0;
}

int main(int argc, char **argv)
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    try
    {
        return run(argc, argv);
    }
    catch (const std::exception &error)
    {
        std::printf("error: %s\n", error.what());
        return 1;
    }
}
