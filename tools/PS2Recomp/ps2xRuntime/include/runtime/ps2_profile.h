#pragma once
// Cheap wall-clock counters for the host-side PS2 pipeline that runs inside
// guest thread context: DMA chain processing, VIF1 unpack, GIF submission and
// VU1 microprogram execution. Header-only inline atomics; zero cost unless a
// session reads them.
#include <atomic>
#include <chrono>
#include <cstdint>

namespace Ps2Profile {
inline std::atomic<unsigned long long> pendingNs{0};
inline std::atomic<unsigned long long> vif1Ns{0};
inline std::atomic<unsigned long long> gifNs{0};
inline std::atomic<unsigned long long> vu1Ns{0}, vu1Jobs{0}, vu1Cycles{0};
inline std::atomic<unsigned long long> gifBytes{0};
inline std::atomic<unsigned long long> gsSubmits{0}, gsVertices{0};
// Time inside the GIF path that builds and enqueues one primitive's draw batch (subset of gifNs).
inline std::atomic<unsigned long long> gsVtxNs{0};

// The EE discards addr[3:0] on LQ/SQ instead of faulting, so a quadword access only
// behaves like the hardware once that truncation is applied. These record how often a
// real access actually needed it, plus the first offending address per direction, which
// is what proves whether the path was reached in a session.
inline std::atomic<unsigned long long> lqTruncated{0}, sqTruncated{0};
inline std::atomic<unsigned int> lqTruncatedFirst{0}, sqTruncatedFirst{0};

inline void NoteTruncatedQuadAccess(bool store, uint32_t address) {
    std::atomic<unsigned long long> &count = store ? sqTruncated : lqTruncated;
    std::atomic<unsigned int> &first = store ? sqTruncatedFirst : lqTruncatedFirst;
    count.fetch_add(1, std::memory_order_relaxed);
    unsigned int expected = 0;
    first.compare_exchange_strong(expected, address, std::memory_order_relaxed);
}

// Two hardware divergences that were silent: a VIF MPG upload running past the top of
// micro memory (the EE wraps it to the start, the old code dropped the remainder) and a
// PMODE write arriving through the GIF register path (offset 0x58), which the frontend
// switch discarded. Counting them says whether this game actually sends either.
inline std::atomic<unsigned long long> mpgWrapped{0};
inline std::atomic<unsigned long long> pmodeViaGif{0};

template <class Sink> struct Timer {
    std::chrono::steady_clock::time_point start = std::chrono::steady_clock::now();
    Sink &sink;
    explicit Timer(Sink &s) : sink(s) {}
    ~Timer() { sink.fetch_add(std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() - start).count(), std::memory_order_relaxed); }
};
}
