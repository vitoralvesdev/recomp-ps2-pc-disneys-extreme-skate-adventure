#include "async_gfx.h"

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <deque>
#include <exception>
#include <mutex>
#include <thread>
#include <utility>
#include <vector>
#if defined(USE_SSE2NEON)
#include "sse2neon.h"
#else
#include <xmmintrin.h>
#endif

namespace disney::async_gfx
{
    namespace
    {
        constexpr uint32_t kChannels = 16u;

        struct Job
        {
            std::function<void()> work;
            std::function<void()> complete;
            uint32_t channel = 0u;
            uint32_t mxcsr = 0u;
            uint32_t vuFbrst = 0u;
            uint32_t vuStopBits = 0u;
            bool hasVuStopBits = false;
        };

        struct State
        {
            std::mutex mutex;
            std::condition_variable ready;    // worker waits for jobs
            std::condition_variable finished; // owner waits in barrier()
            std::deque<Job> queue;
            std::vector<Job> done;
            std::thread worker;
            Hooks hooks;
            bool busy = false;
            bool stopping = false;
            uint32_t unfinished[kChannels] = {}; // submitted and not run yet, per channel (under mutex)
            // Owner thread only.
            uint32_t outstanding = 0u;
            uint32_t perChannel[kChannels] = {};
            uint64_t jobs = 0u;
            uint64_t barrierWaitNs = 0u;
            // Written by the worker, read after join().
            uint64_t workerBusyNs = 0u;
        };

        // Never destroyed: a std::exit() that skips shutdown() must not terminate on a joinable thread.
        State &state = *new State;
        std::atomic<bool> running{false};
        thread_local bool isOwner = false;
        thread_local Job *currentJob = nullptr;

        uint64_t elapsedNs(std::chrono::steady_clock::time_point since)
        {
            return static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::nanoseconds>(
                std::chrono::steady_clock::now() - since).count());
        }

        void workerMain()
        {
            for (;;)
            {
                Job job;
                {
                    std::unique_lock lock(state.mutex);
                    state.ready.wait(lock, [] { return state.stopping || !state.queue.empty(); });
                    if (state.stopping)
                        break;
                    job = std::move(state.queue.front());
                    state.queue.pop_front();
                    state.busy = true;
                }

                const auto started = std::chrono::steady_clock::now();
                // VU float results depend on the rounding and denormal modes of the EE thread.
                _mm_setcsr(job.mxcsr);
                currentJob = &job;
                try
                {
                    job.work();
                }
                catch (const std::exception &error)
                {
                    std::fprintf(stderr, "[async-gfx] job failed: %s\n", error.what());
                }
                catch (...)
                {
                    std::fprintf(stderr, "[async-gfx] job failed\n");
                }
                currentJob = nullptr;
                job.work = nullptr;
                state.workerBusyNs += elapsedNs(started);

                {
                    std::lock_guard lock(state.mutex);
                    --state.unfinished[job.channel];
                    state.done.push_back(std::move(job));
                    state.busy = false;
                }
                state.finished.notify_all();
                if (state.hooks.jobFinished)
                    state.hooks.jobFinished();
            }
        }

        void applyDone()
        {
            std::vector<Job> done;
            {
                std::lock_guard lock(state.mutex);
                done.swap(state.done);
            }
            for (Job &job : done)
            {
                --state.outstanding;
                --state.perChannel[job.channel];
                if (job.hasVuStopBits && state.hooks.applyVuStopBits)
                    state.hooks.applyVuStopBits(job.vuStopBits);
                if (job.complete)
                    job.complete();
            }
        }
    }

    void start(Hooks hooks)
    {
        shutdown();
        state.hooks = std::move(hooks);
        state.stopping = false;
        state.worker = std::thread(workerMain);
        running.store(true, std::memory_order_release);
    }

    void shutdown()
    {
        if (!running.exchange(false, std::memory_order_acq_rel))
            return;
        {
            std::lock_guard lock(state.mutex);
            state.stopping = true;
            state.queue.clear();
        }
        state.ready.notify_all();
        state.worker.join();
        std::fprintf(stderr, "[async-gfx] jobs=%llu worker_ms=%llu ee_wait_ms=%llu\n",
                     static_cast<unsigned long long>(state.jobs),
                     static_cast<unsigned long long>(state.workerBusyNs / 1000000u),
                     static_cast<unsigned long long>(state.barrierWaitNs / 1000000u));
        state.done.clear();
        state.hooks = {};
        state.busy = false;
        state.outstanding = 0u;
        for (uint32_t &count : state.perChannel)
            count = 0u;
        for (uint32_t &count : state.unfinished)
            count = 0u;
        state.jobs = state.barrierWaitNs = state.workerBusyNs = 0u;
    }

    bool active() noexcept
    {
        return running.load(std::memory_order_acquire);
    }

    void submit(uint32_t dmaChannel, std::function<void()> work, std::function<void()> complete)
    {
        isOwner = true;
        Job job;
        job.work = std::move(work);
        job.complete = std::move(complete);
        job.channel = dmaChannel % kChannels;
        job.mxcsr = _mm_getcsr();
        job.vuFbrst = state.hooks.readVuFbrst ? state.hooks.readVuFbrst() : 0u;
        ++state.outstanding;
        ++state.perChannel[job.channel];
        ++state.jobs;
        {
            std::lock_guard lock(state.mutex);
            ++state.unfinished[job.channel];
            state.queue.push_back(std::move(job));
        }
        state.ready.notify_one();
    }

    void barrier()
    {
        if (!isOwner || state.outstanding == 0u)
            return;
        {
            std::unique_lock lock(state.mutex);
            if (state.busy || !state.queue.empty())
            {
                const auto started = std::chrono::steady_clock::now();
                state.finished.wait(lock, [] { return !state.busy && state.queue.empty(); });
                state.barrierWaitNs += elapsedNs(started);
            }
        }
        applyDone();
    }

    void waitChannel(uint32_t dmaChannel)
    {
        if (!isOwner || state.outstanding == 0u)
            return;
        const uint32_t channel = dmaChannel % kChannels;
        {
            std::unique_lock lock(state.mutex);
            if (state.unfinished[channel] != 0u)
            {
                const auto started = std::chrono::steady_clock::now();
                state.finished.wait(lock, [channel] { return state.unfinished[channel] == 0u; });
                state.barrierWaitNs += elapsedNs(started);
            }
        }
        applyDone();
    }

    void poll()
    {
        if (!isOwner || state.outstanding == 0u)
            return;
        applyDone();
    }

    bool pending(uint32_t dmaChannel) noexcept
    {
        return isOwner && state.perChannel[dmaChannel % kChannels] != 0u;
    }

    bool onWorker() noexcept
    {
        return currentJob != nullptr;
    }

    uint32_t jobVuFbrst() noexcept
    {
        return currentJob ? currentJob->vuFbrst : 0u;
    }

    void publishVuStopBits(uint32_t bits) noexcept
    {
        if (!currentJob)
            return;
        currentJob->vuStopBits = bits;
        currentJob->hasVuStopBits = true;
    }
}
