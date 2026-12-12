// Sampling profiler for the EE (game) thread. Off unless DISNEY_EE_PROFILE is set (API in ee_sampler.h).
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

#include "ee_sampler.h"

namespace DisneyEeSampler
{
namespace
{
struct Module
{
    std::string name;
    uintptr_t base = 0;
};

class Sampler
{
public:
    // threadHandle: native handle of the game thread. guestPc: read racily on every sample (a torn read only blurs one
    // sample of the guest histogram).
    void start(HANDLE threadHandle, const volatile uint32_t *guestPc)
    {
        const char *value = std::getenv("DISNEY_EE_PROFILE");
        if (!value || !*value || !threadHandle)
            return;
        m_path = (value[0] == '1' && value[1] == 0) ? "ee-profile.txt" : value;
        m_thread = threadHandle;
        m_guestPc = guestPc;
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

    void run()
    {
        CONTEXT context{};
        while (m_running.load(std::memory_order_relaxed))
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(kPeriodMs));
            if (SuspendThread(m_thread) == static_cast<DWORD>(-1))
                continue;
            context.ContextFlags = CONTEXT_CONTROL;
            const bool ok = GetThreadContext(m_thread, &context) != FALSE;
            ResumeThread(m_thread);
            if (!ok)
                continue;
            ++m_samples;
            record(static_cast<uintptr_t>(context.Rip));
            if (m_guestPc)
                ++m_guest[*m_guestPc >> 4];
        }
    }

    void record(uintptr_t rip)
    {
        HMODULE module = nullptr;
        if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                                reinterpret_cast<LPCWSTR>(rip), &module) ||
            !module)
        {
            ++m_hostKey[(uint64_t(0xFFFFu) << 48) | (rip >> 4)];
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
        ++m_hostKey[(uint64_t(index) << 48) | ((rip - base) >> 4)];
    }

    void write()
    {
        FILE *file = std::fopen(m_path.c_str(), "wb");
        if (!file)
            return;
        std::fprintf(file, "samples=%llu period_ms=%lu\n", static_cast<unsigned long long>(m_samples),
                     static_cast<unsigned long>(kPeriodMs));
        for (size_t i = 0; i < m_modules.size(); ++i)
            std::fprintf(file, "module %zu base=%llx %s\n", i, static_cast<unsigned long long>(m_modules[i].base),
                         m_modules[i].name.c_str());
        // host <module> <offset in 16-byte units> <samples>; module 65535 = outside any module (JIT, driver stubs)
        std::vector<std::pair<uint64_t, uint64_t>> host(m_hostKey.begin(), m_hostKey.end());
        std::sort(host.begin(), host.end(), [](const auto &a, const auto &b) { return a.second > b.second; });
        for (const auto &[key, count] : host)
            std::fprintf(file, "host %llu %llx %llu\n", static_cast<unsigned long long>(key >> 48),
                         static_cast<unsigned long long>(key & 0xFFFFFFFFFFFFull), static_cast<unsigned long long>(count));
        std::vector<std::pair<uint32_t, uint64_t>> guest(m_guest.begin(), m_guest.end());
        std::sort(guest.begin(), guest.end(), [](const auto &a, const auto &b) { return a.second > b.second; });
        for (const auto &[key, count] : guest)
            std::fprintf(file, "guest %08x %llu\n", key << 4, static_cast<unsigned long long>(count));
        std::fclose(file);
    }

    std::string m_path;
    HANDLE m_thread = nullptr;
    const volatile uint32_t *m_guestPc = nullptr;
    std::atomic<bool> m_running{false};
    std::thread m_worker;
    uint64_t m_samples = 0;
    std::vector<Module> m_modules;
    std::unordered_map<uint64_t, uint64_t> m_hostKey;
    std::unordered_map<uint32_t, uint64_t> m_guest;
};
Sampler *g_sampler = nullptr;
} // namespace

void start(void *threadHandle)
{
    if (g_sampler)
        return;
    g_sampler = new Sampler();
    g_sampler->start(static_cast<HANDLE>(threadHandle), nullptr);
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
