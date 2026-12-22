#pragma once
// Time the EE thread loses to synchronous GPU-worker round trips (Present,
// Sync, Flush, VRAM reads). Header-only inline atomics so the worker and the
// host session sampler see the same counters.
#include <atomic>
#include <chrono>
#include <cstdlib>
namespace DisneyGpuStats {
inline std::atomic<unsigned long long> syncWaitNs{0}, syncCalls{0};
inline std::atomic<unsigned long long> presentWaitNs{0}, presentCalls{0};
inline std::atomic<unsigned long long> flushWaitNs{0}, syncOpWaitNs{0}, readWaitNs{0}, clearWaitNs{0};
inline std::atomic<unsigned long long> queueBlockNs{0}, queueBlocks{0};
// Wall time the worker thread spends executing queued commands (not idle on the condition variable).
inline std::atomic<unsigned long long> workerBusyNs{0}, workerOps{0};
// Draw calls issued to OpenGL, GS primitives they carried and textures decoded, as published by the GS backend
// (read by the frame pacing report to tell how well primitives are merged into draw calls).
inline std::atomic<unsigned long long> glDrawCalls{0}, glPrimitives{0}, glTexDecodes{0};
// Timers and counters only run when a diagnostic session asks for them (same variables the host reads);
// a normal game started from the launcher pays no clock reads for them.
inline bool enabled() {
    static const bool value = std::getenv("DISNEY_FRAME_PACING") || std::getenv("DISNEY_HANG_DIAGNOSTICS") ||
                              std::getenv("DISNEY_DIAG_MENU_INPUT") || std::getenv("DISNEY_SESSION_FRAMES");
    return value;
}
template <class Sink> struct Timer {
    const bool active = enabled();
    std::chrono::steady_clock::time_point start = active ? std::chrono::steady_clock::now() : std::chrono::steady_clock::time_point{};
    Sink &sink;
    explicit Timer(Sink &s) : sink(s) {}
    ~Timer() { if (active) sink.fetch_add(std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() - start).count(), std::memory_order_relaxed); }
};
}
