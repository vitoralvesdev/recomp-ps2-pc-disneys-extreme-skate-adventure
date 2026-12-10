// Disney: runs the VIF1 -> VU1 -> GIF chain of a DMA kick on a second host thread.
//
// The EE thread copies the DMA data and submits a job. The worker runs the jobs in
// submit order and never touches the EE's I/O registers: each job carries a
// completion that the EE thread applies later (D_STAT, CHCR, DMAC interrupt).
// Before the EE reads or changes anything the worker may be using, it calls
// barrier(). Without start() everything stays synchronous.
#pragma once
#include <cstdint>
#include <functional>

namespace disney::async_gfx
{
    struct Hooks
    {
        std::function<void()> jobFinished;             // worker thread: wake the EE scheduler
        std::function<uint32_t()> readVuFbrst;         // EE thread, when a job is submitted
        std::function<void(uint32_t)> applyVuStopBits; // EE thread, when a job completes
    };

    void start(Hooks hooks);
    // Waits for the job in progress, drops the queued ones and joins the worker.
    void shutdown();
    bool active() noexcept;

    // EE thread. The first caller becomes the owner of barrier()/poll().
    void submit(uint32_t dmaChannel, std::function<void()> work, std::function<void()> complete);
    // Owner thread: wait for every job and apply the completions. No-op elsewhere.
    void barrier();
    // Owner thread: wait only until every job of this DMA channel has run (jobs submitted before them run first,
    // later ones of other channels keep going) and apply the completions. No-op elsewhere.
    void waitChannel(uint32_t dmaChannel);
    // Owner thread: apply the completions of the jobs that already finished.
    void poll();
    // Owner thread: true while a job of this DMA channel has no applied completion.
    bool pending(uint32_t dmaChannel) noexcept;

    // Worker thread, inside a job.
    bool onWorker() noexcept;
    uint32_t jobVuFbrst() noexcept;
    void publishVuStopBits(uint32_t bits) noexcept;
}
