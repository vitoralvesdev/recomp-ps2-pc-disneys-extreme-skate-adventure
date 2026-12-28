// Sampling profiler for every thread of the process (the EE game thread, the async graphics worker, the GPU worker). Off unless DISNEY_EE_PROFILE is set (API in ee_sampler.h).
// Includes <windows.h>: built without the runtime PCH (raylib/Win32 name clashes).
//
// Every few milliseconds it suspends the game thread, reads its instruction pointer and resumes it, then counts the
// sample under (module, offset / 16). When the game closes it writes the counts to the file named by
// DISNEY_EE_PROFILE (or ee-profile.txt next to the executable's working directory when the value is "1"), together
// with the guest PC histogram. scripts/Resolver-Perfil-EE.py turns the offsets into function names with the linker
// map (build/port/DisneySkateRuntime.map).
//
// It needs no diagnostic flag and costs one suspend/resume pair per sample, so the profile is taken at the speed the
// game really runs, unlike DISNEY_HANG_DIAGNOSTICS, which adds a clock read to every guest call.
#include <windows.h>
#include <tlhelp32.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

#include "../../host/ee_sampler.h"

namespace DisneyEeSampler
{
namespace
{
struct Module
{
    std::string name;
    uintptr_t base = 0;
};

struct ThreadData
{
    HANDLE handle = nullptr;
    uint64_t lastCycles = 0;
    uint64_t totalCycles = 0;
    uint64_t samples = 0;
    std::unordered_map<uint64_t, uint64_t> hostKey;
};

class Sampler
{
public:
    // Samples every thread of the process, not only the game thread: the frame-rate limit of the heavy stages sits in
    // the async graphics worker and the GPU worker as much as in the EE. A thread is suspended only when its cycle
    // counter moved since the last pass, so threads that sleep cost nothing.
    void start(HANDLE gameThread)
    {
        const char *value = std::getenv("DISNEY_EE_PROFILE");
        if (!value || !*value)
            return;
        m_path = (value[0] == '1' && value[1] == 0) ? "ee-profile.txt" : value;
        m_gameThreadId = gameThread ? GetThreadId(gameThread) : 0;
        m_running.store(true);
        m_worker = std::thread([this] { run(); });
    }

    void stop()
    {
        if (!m_running.exchange(false))
            return;
        if (m_worker.joinable())
            m_worker.join();
        write();
    }

    ~Sampler() { stop(); }

private:
    static constexpr DWORD kPeriodMs = 4;

    void refreshThreads()
    {
        HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
        if (snapshot == INVALID_HANDLE_VALUE)
            return;
        THREADENTRY32 entry{};
        entry.dwSize = sizeof(entry);
        const DWORD pid = GetCurrentProcessId();
        const DWORD self = GetCurrentThreadId();
        for (BOOL more = Thread32First(snapshot, &entry); more; more = Thread32Next(snapshot, &entry))
        {
            if (entry.th32OwnerProcessID != pid || entry.th32ThreadID == self || m_threads.count(entry.th32ThreadID))
                continue;
            HANDLE handle = OpenThread(THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT | THREAD_QUERY_INFORMATION, FALSE,
                                       entry.th32ThreadID);
            if (handle)
            {
                ThreadData data;
                data.handle = handle;
                m_threads.emplace(entry.th32ThreadID, std::move(data));
            }
        }
        CloseHandle(snapshot);
    }

    void run()
    {
        CONTEXT context{};
        auto nextRefresh = std::chrono::steady_clock::now();
        while (m_running.load(std::memory_order_relaxed))
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(kPeriodMs));
            if (std::chrono::steady_clock::now() >= nextRefresh)
            {
                refreshThreads();
                nextRefresh = std::chrono::steady_clock::now() + std::chrono::milliseconds(500);
            }
            for (auto &[id, data] : m_threads)
            {
                ULONG64 cycles = 0;
                if (!QueryThreadCycleTime(data.handle, &cycles))
                    continue; // thread ended
                const uint64_t delta = cycles - data.lastCycles;
                data.lastCycles = cycles;
                data.totalCycles = cycles;
                // Less than ~0.1 ms of work since the last pass: asleep, nothing to sample.
                if (delta < 300000u)
                    continue;
                if (SuspendThread(data.handle) == static_cast<DWORD>(-1))
                    continue;
                context.ContextFlags = CONTEXT_CONTROL;
                const bool ok = GetThreadContext(data.handle, &context) != FALSE;
                ResumeThread(data.handle);
                if (!ok)
                    continue;
                ++data.samples;
                record(data, static_cast<uintptr_t>(context.Rip));
            }
        }
    }

    void record(ThreadData &data, uintptr_t rip)
    {
        HMODULE module = nullptr;
        if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                                reinterpret_cast<LPCWSTR>(rip), &module) ||
            !module)
        {
            ++data.hostKey[(uint64_t(0xFFFFu) << 48) | (rip >> 4)];
            return;
        }
        const uintptr_t base = reinterpret_cast<uintptr_t>(module);
        size_t index = 0;
        for (; index < m_modules.size(); ++index)
            if (m_modules[index].base == base)
                break;
        if (index == m_modules.size())
        {
            wchar_t wide[MAX_PATH]{};
            GetModuleFileNameW(module, wide, MAX_PATH);
            char narrow[MAX_PATH * 3]{};
            WideCharToMultiByte(CP_UTF8, 0, wide, -1, narrow, sizeof(narrow), nullptr, nullptr);
            m_modules.push_back({narrow, base});
        }
        ++data.hostKey[(uint64_t(index) << 48) | ((rip - base) >> 4)];
    }

    void write()
    {
        FILE *file = std::fopen(m_path.c_str(), "wb");
        if (!file)
            return;
        std::fprintf(file, "period_ms=%lu\n", static_cast<unsigned long>(kPeriodMs));
        for (size_t i = 0; i < m_modules.size(); ++i)
            std::fprintf(file, "module %zu base=%llx %s\n", i, static_cast<unsigned long long>(m_modules[i].base),
                         m_modules[i].name.c_str());
        for (const auto &[id, data] : m_threads)
        {
            if (data.samples == 0)
                continue;
            // thread <id> <game thread: 1/0> <samples> <Gcycles>; host lines that follow belong to it:
            // host <module> <offset in 16-byte units> <samples>; module 65535 = outside any module (JIT, driver stubs)
            std::fprintf(file, "thread %lu %d %llu %llu\n", static_cast<unsigned long>(id), id == m_gameThreadId ? 1 : 0,
                         static_cast<unsigned long long>(data.samples),
                         static_cast<unsigned long long>(data.totalCycles / 1000000000ull));
            std::vector<std::pair<uint64_t, uint64_t>> host(data.hostKey.begin(), data.hostKey.end());
            std::sort(host.begin(), host.end(), [](const auto &x, const auto &y) { return x.second > y.second; });
            for (const auto &[key, count] : host)
                std::fprintf(file, "host %llu %llx %llu\n", static_cast<unsigned long long>(key >> 48),
                             static_cast<unsigned long long>(key & 0xFFFFFFFFFFFFull),
                             static_cast<unsigned long long>(count));
        }
        std::fclose(file);
    }

    std::string m_path;
    DWORD m_gameThreadId = 0;
    std::atomic<bool> m_running{false};
    std::thread m_worker;
    std::vector<Module> m_modules;
    std::unordered_map<DWORD, ThreadData> m_threads;
};
Sampler *g_sampler = nullptr;
} // namespace

void start(void *threadHandle)
{
    if (g_sampler)
        return;
    g_sampler = new Sampler();
    g_sampler->start(static_cast<HANDLE>(threadHandle));
}

void stop()
{
    if (!g_sampler)
        return;
    g_sampler->stop();
    delete g_sampler;
    g_sampler = nullptr;
}
} // namespace DisneyEeSampler
