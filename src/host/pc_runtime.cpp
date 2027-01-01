#include "../../native/original/graphics/async_gfx.h"
#if defined(__APPLE__)
#include "../platform/macos/support_paths.h"
#endif
#include "../../native/original/diagnostic_flags.h"
#include <raylib.h>
#include <rlgl.h>
void disneyAudioInitialize();
void disneyAudioShutdown();
void disneyAudioStatsLine();
void disneyAudioStatsFinal();
#include "ps2_runtime.h"
#include "ps2_log.h"
#include "ps2_stubs.h"
#include "ps2_syscalls.h"
#include "game_overrides.h"
#include "ps2_runtime_macros.h"
#include "runtime/gs/gs_frontend.h"
#include "runtime/ee_scheduler.h"
#include "ThreadNaming.h"
#include "../../tools/PS2Recomp/ps2xRuntime/src/lib/Kernel/Stubs/Audio.h"
#include "../../tools/PS2Recomp/ps2xRuntime/src/lib/Kernel/Stubs/GS.h"
#include "../../tools/PS2Recomp/ps2xRuntime/src/lib/Kernel/Stubs/MPEG.h"
#include "ps2_host_backend.h"
#include "../../tools/PS2Recomp/ps2xRuntime/src/lib/ps2_iop_host.h"
#include "ps2x/iop/iop_subsystem.h"

#include <iostream>
#include <stdexcept>
#include <fstream>
#include <vector>
#include <algorithm>
#include <array>
#include <cctype>
#include <cstdlib>
#include <cstring>
#include <string>
#include <limits>
#include <chrono>
#include <atomic>
#include <thread>
#include <unordered_map>
#include <sstream>

#include "hang_diagnostics.h"
#include "retroachievements.h"
#if defined(__ANDROID__)
#include "../platform/android/touch_pad.h"
#endif
#include "ee_sampler.h"
#include "ps2_ee_interpreter.h"
#include "runtime/ps2_profile.h"
#include "runtime/ps2_exp_trace.h"
#include "../../native/original/graphics/gpu/native_gpu_stats.h"
#include "../../native/original/graphics/gpu/gs_shared_present.h"
#include "../../native/original/iop/runtime/include/ps2_fatal_state.h"

// Experiment 4: called only from the four recompiled VLQI/VSQI sites (see
// ps2_exp_hooks.h). Reads both address spaces for the record; never writes.
static PS2Runtime *g_expRuntime = nullptr;

void ps2ExpVectorAccess(uint8_t *rdram, const R5900Context *ctx, uint32_t addr, const void *value16)
{
    if (!Ps2Exp::on(Ps2Exp::kVlqi))
        return;
    const uint8_t *vuMem = g_expRuntime ? g_expRuntime->memory().getVU0Data() : nullptr;
    if (!vuMem)
        return;
    const uint32_t pc = ctx->pc;
    const char *kind = (pc == 0x2D389Cu) ? "VLQI" : "VSQI";
    const uint32_t offset = addr & 0x3FFFu;
    const uint32_t vuOffset = offset & 0xFFFu; // VU0 data memory is 4 KB
    Ps2Exp::registerFlush();
    Ps2Exp::logVectorAccess(pc, kind, 1u, offset >> 4, offset, value16, rdram + offset, vuMem + vuOffset);
}

void disneyCaptureHostPadEvents();
namespace disney::original { void diagnoseGifStreams(const void*); }
namespace {
struct LastVuDiagnostic {
 std::mutex mutex;std::atomic<uint64_t> jobs{0};bool active=false;
 VU1State before{},after{};std::array<uint8_t,0x4000> code{},data{};
 uint32_t pc=0,top=0,itop=0;
} lastVuDiagnostic;
// Performance report only: one VU1 job in 997 is saved to analysis/vu-sample-NN.bin (a ring of 64, about 2 MB), the
// input of tests/vu1_replay_bench.cpp. Same layout as last-vu-job.bin. Cheap enough to leave on while playing.
void sampleVu1Job(PS2Runtime& rt,uint32_t pc,uint32_t top,uint32_t itop) {
 static const bool enabled=std::getenv("DISNEY_FRAME_PACING")!=nullptr;
 if(!enabled)return;
 static unsigned jobs=0,slot=0;
 if(++jobs%997u!=0u)return;
 char path[64];std::snprintf(path,sizeof(path),"analysis/vu-sample-%02u.bin",slot++%64u);
 if(FILE* f=std::fopen(path,"wb")){
  const uint32_t header[]={pc,top,itop,(uint32_t)sizeof(VU1State)};
  std::fwrite(header,sizeof(header),1,f);std::fwrite(&rt.vu1().state(),sizeof(VU1State),1,f);
  std::fwrite(rt.memory().getVU1Code(),1,0x4000,f);std::fwrite(rt.memory().getVU1Data(),1,0x4000,f);std::fclose(f);}
}
void captureVuBefore(PS2Runtime& rt,uint32_t pc,uint32_t top,uint32_t itop) {
 sampleVu1Job(rt,pc,top,itop);
 if(!DisneyHang::vuCapture())return;std::lock_guard lock(lastVuDiagnostic.mutex);
 lastVuDiagnostic.active=true;lastVuDiagnostic.pc=pc;lastVuDiagnostic.top=top;lastVuDiagnostic.itop=itop;
 lastVuDiagnostic.before=rt.vu1().state();std::memcpy(lastVuDiagnostic.code.data(),rt.memory().getVU1Code(),0x4000);std::memcpy(lastVuDiagnostic.data.data(),rt.memory().getVU1Data(),0x4000);++lastVuDiagnostic.jobs;
}
void captureVuAfter(PS2Runtime& rt) {
 if(!DisneyHang::vuCapture())return;std::lock_guard lock(lastVuDiagnostic.mutex);lastVuDiagnostic.after=rt.vu1().state();lastVuDiagnostic.active=false;
}
void diagnoseLastVu(PS2Runtime& rt){
 if(!DisneyHang::enabled())return;
 static unsigned frames=0;if(++frames%60!=0)return;
 disney::original::diagnoseGifStreams(&rt.memory());
 static uint64_t previous=0;static unsigned stable=0;static bool dumped=false;
 auto jobs=lastVuDiagnostic.jobs.load();stable=jobs==previous?stable+1:0;previous=jobs;
 if(dumped || stable<4 || !rt.memory().read32(0x346b34))return;
 const char* dir=DisneyHang::outputDir();if(!dir)return;
 std::lock_guard lock(lastVuDiagnostic.mutex);if(lastVuDiagnostic.active)return;dumped=true;
 char path[1024];std::snprintf(path,sizeof(path),"%s/last-vu-job.bin",dir);
 if(FILE* f=std::fopen(path,"wb")){
 const uint32_t header[]={lastVuDiagnostic.pc,lastVuDiagnostic.top,lastVuDiagnostic.itop,(uint32_t)sizeof(VU1State)};
 std::fwrite(header,sizeof(header),1,f);std::fwrite(&lastVuDiagnostic.before,sizeof(VU1State),1,f);
 std::fwrite(lastVuDiagnostic.code.data(),1,0x4000,f);std::fwrite(lastVuDiagnostic.data.data(),1,0x4000,f);std::fclose(f);}
 std::fprintf(stderr,"[hang-last-vu] jobs=%llu entry=%x top=%x itop=%x before=%x after=%x saved=1\n",(unsigned long long)jobs,lastVuDiagnostic.pc,lastVuDiagnostic.top,lastVuDiagnostic.itop,lastVuDiagnostic.before.pc,lastVuDiagnostic.after.pc);
}
// Job-size histogram (VU cycles per MSCAL/MSCNT) so gameplay and menu costs can be compared per instruction,
// not only per job. Log2 buckets of 32 cycles: 0..31, 32..63, ...
std::atomic<unsigned long long> vu1JobHist[24];
void vu1JobSize(uint64_t cycles) {
 unsigned bucket=0;uint64_t limit=32;while(cycles>=limit && bucket<23){limit<<=1;++bucket;}
 vu1JobHist[bucket].fetch_add(1,std::memory_order_relaxed);
}
void printVu1JobHist() {
 std::fprintf(stderr,"[vu1-hist]");
 uint64_t limit=32;
 for(unsigned bucket=0;bucket<24;++bucket,limit<<=1){
  const auto count=vu1JobHist[bucket].load();
  if(count)std::fprintf(stderr," %llu..%llu:%llu",(unsigned long long)(limit>>1),(unsigned long long)(limit-1),(unsigned long long)count);
 }
 std::fprintf(stderr,"\n");
}
// A microprogram stopped by the cycle budget is mid-way, not finished. VU0 entries resume until their own
// terminator, so a VU0 count below means the runaway ceiling was reached and the guest still received partial
// state. A VU1 count means a job ended mid-program and only continues if the game emits another MSCNT. These
// print without DISNEY_EXPERIMENT because either case changes what the game sees.
std::atomic<unsigned long long> vu0RunawayCalls{0};
std::atomic<unsigned long long> vu1BudgetJobs{0};
// Totals and extremes over the whole session: the experiment CSV is capped by DISNEY_EXPERIMENT_MAX, so these
// are what show whether real traffic ever reaches a slice boundary.
std::atomic<unsigned long long> vu0Entries{0};
std::atomic<unsigned long long> vu0OverSliceEntries{0};
std::atomic<unsigned long long> vu0MaxCycles{0};
std::atomic<unsigned long long> vu1Jobs{0};
std::atomic<unsigned long long> vu1MaxCycles{0};
void noteVu0Entry(uint64_t cycles, uint32_t slices) {
 vu0Entries.fetch_add(1,std::memory_order_relaxed);
 if(slices>1u)vu0OverSliceEntries.fetch_add(1,std::memory_order_relaxed);
 unsigned long long best=vu0MaxCycles.load(std::memory_order_relaxed);
 while(best<cycles && !vu0MaxCycles.compare_exchange_weak(best,cycles,std::memory_order_relaxed));
}
void noteVu1Job(uint64_t cycles) {
 vu1Jobs.fetch_add(1,std::memory_order_relaxed);
 unsigned long long best=vu1MaxCycles.load(std::memory_order_relaxed);
 while(best<cycles && !vu1MaxCycles.compare_exchange_weak(best,cycles,std::memory_order_relaxed));
}
// Ceiling for one VCALLMS entry: far above the measured cost of the original microprograms, low enough that a
// microprogram which cannot terminate reports itself instead of spinning the EE thread.
constexpr uint64_t kVu0RunawayCeilingCycles = 1ull << 20;
void reportVu0Runaway(uint32_t entryPc, uint64_t cycles, uint32_t slices) {
 const unsigned long long seen=vu0RunawayCalls.fetch_add(1,std::memory_order_relaxed)+1ull;
 if(seen<=8u)std::fprintf(stderr,"[vu-budget] VU0 entry=%x still running after %llu cycles in %u slices\n",entryPc,(unsigned long long)cycles,slices);
}
void reportVu1Budget(const char *kind, uint32_t entryPc, uint64_t cycles) {
 const unsigned long long seen=vu1BudgetJobs.fetch_add(1,std::memory_order_relaxed)+1ull;
 if(seen<=8u)std::fprintf(stderr,"[vu-budget] VU1 %s entry=%x left mid-program after %llu cycles\n",kind,entryPc,(unsigned long long)cycles);
}
void printVuBudget() {
 std::fprintf(stderr,"[vu-budget] vu0_entries=%llu vu0_max_cycles=%llu vu0_over_slice=%llu vu1_jobs=%llu vu1_max_cycles=%llu vu0_runaway=%llu vu1_truncated_jobs=%llu\n",
  (unsigned long long)vu0Entries.load(),(unsigned long long)vu0MaxCycles.load(),
  (unsigned long long)vu0OverSliceEntries.load(),(unsigned long long)vu1Jobs.load(),
  (unsigned long long)vu1MaxCycles.load(),(unsigned long long)vu0RunawayCalls.load(),
  (unsigned long long)vu1BudgetJobs.load());
}
// Truncating addr[3:0] is silent on both sides, so the counters are the only way to tell a
// guest that never issues an unaligned LQ/SQ from one whose quadwords were redirected. The
// first address names the value to look for in the disassembly.
void printQuadAlignStats() {
 std::fprintf(stderr,"[quad-align] lq_truncated=%llu lq_first=%08x sq_truncated=%llu sq_first=%08x\n",
  (unsigned long long)Ps2Profile::lqTruncated.load(),Ps2Profile::lqTruncatedFirst.load(),
  (unsigned long long)Ps2Profile::sqTruncated.load(),Ps2Profile::sqTruncatedFirst.load());
 std::fprintf(stderr,"[vif-gs-parity] mpg_wrapped=%llu pmode_via_gif=%llu\n",
  (unsigned long long)Ps2Profile::mpgWrapped.load(),(unsigned long long)Ps2Profile::pmodeViaGif.load());
}
}


namespace ps2_stubs
{
    void resetSifState();
}

#define ELF_MAGIC 0x464C457F // "\x7FELF" in little endian
#define ET_EXEC 2            // Executable file
#define EM_MIPS 8            // MIPS architecture
#define PT_LOAD 1            // Loadable segment

static constexpr int FB_WIDTH = 640;
static constexpr int FB_HEIGHT = 512;
static constexpr int DEFAULT_DISPLAY_HEIGHT = 448;
static constexpr uint32_t DEFAULT_FB_SIZE = FB_WIDTH * FB_HEIGHT * 4;
static constexpr uint32_t DEFAULT_FB_ADDR = (PS2_RAM_SIZE - DEFAULT_FB_SIZE - 0x10000u);
#if defined(PLATFORM_VITA)
static constexpr int HOST_WINDOW_WIDTH = 960;
static constexpr int HOST_WINDOW_HEIGHT = 544;
#else
static constexpr int HOST_WINDOW_WIDTH = FB_WIDTH;
static constexpr int HOST_WINDOW_HEIGHT = DEFAULT_DISPLAY_HEIGHT;
#endif

// Host window options set by the launcher. Neither one touches the game clock:
// VBlankStart is paced by steady_clock on the game thread (pc_scheduler.cpp,
// kVBlankPeriod), and UploadFrame latches one GS frame per vsync tick, so the
// window loop only decides how many of those ticks reach the screen.
enum class HostWindowMode
{
    Windowed,
    Borderless,
    Fullscreen
};

static HostWindowMode hostWindowModeFromEnv()
{
    const char *value = std::getenv("DISNEY_WINDOW_MODE");
    if (!value)
        return HostWindowMode::Windowed;
    std::string mode(value);
    for (char &c : mode)
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    if (mode == "borderless")
        return HostWindowMode::Borderless;
    if (mode == "fullscreen")
        return HostWindowMode::Fullscreen;
    return HostWindowMode::Windowed;
}

// DISNEY_WIDESCREEN=1: the game renders its own 16:9 camera (disc_overlay.cpp patches its scripts) into the same
// framebuffer, anamorphic, so the window has to show that picture at 16:9.
static bool hostWidescreenFromEnv()
{
    const char *value = std::getenv("DISNEY_WIDESCREEN");
    return value && std::strcmp(value, "1") == 0;
}

// The guest presents at most one new frame per 60 Hz vblank, so a host loop
// above 60 FPS only redraws the same texture: the limit is clamped to 15..60.
static int hostFpsLimitFromEnv()
{
    const char *value = std::getenv("DISNEY_FPS_LIMIT");
    if (!value || !*value)
        return 60;
    const int limit = std::atoi(value);
    if (limit <= 0)
        return 60;
    return std::clamp(limit, 15, 60);
}

struct ElfHeader
{
    uint32_t magic;
    uint8_t elf_class;
    uint8_t endianness;
    uint8_t version;
    uint8_t os_abi;
    uint8_t abi_version;
    uint8_t padding[7];
    uint16_t type;
    uint16_t machine;
    uint32_t version2;
    uint32_t entry;
    uint32_t phoff;
    uint32_t shoff;
    uint32_t flags;
    uint16_t ehsize;
    uint16_t phentsize;
    uint16_t phnum;
    uint16_t shentsize;
    uint16_t shnum;
    uint16_t shstrndx;
};

struct ProgramHeader
{
    uint32_t type;
    uint32_t offset;
    uint32_t vaddr;
    uint32_t paddr;
    uint32_t filesz;
    uint32_t memsz;
    uint32_t flags;
    uint32_t align;
};

namespace
{
    constexpr uint32_t kGuestHeapDefaultBase = 0x00100000u;
    constexpr uint32_t kGuestHeapDefaultAlignment = 16u;
    constexpr uint32_t kGuestHeapSafetyPad = 0x1000u;
    constexpr uint32_t kGuestHeapHardLimit = 0x01F00000u;

    constexpr uint32_t COP0_CAUSE_EXCCODE_MASK = 0x0000007Cu;
    constexpr uint32_t COP0_CAUSE_BD = 0x80000000u;
    constexpr uint32_t COP0_STATUS_EXL = 0x00000002u;
    constexpr uint32_t COP0_STATUS_BEV = 0x00400000u;
    constexpr uint32_t EXCEPTION_VECTOR_GENERAL = 0x80000080u;
    constexpr uint32_t EXCEPTION_VECTOR_TLB_REFILL = 0x80000000u;
    constexpr uint32_t EXCEPTION_VECTOR_BOOT = 0xBFC00200u;

    struct DispatchHistory
    {
        std::array<uint32_t, 64> pcs{};
        uint32_t next = 0u;
        bool wrapped = false;
    };

    thread_local DispatchHistory g_dispatchHistory;

    bool computeFileCrc32(const std::string &path, uint32_t &crcOut)
    {
        std::ifstream file(path, std::ios::binary);
        if (!file.is_open())
        {
            return false;
        }

        static const std::array<uint32_t, 256> table = []
        {
            std::array<uint32_t, 256> values{};
            for (uint32_t i = 0; i < values.size(); ++i)
            {
                uint32_t value = i;
                for (uint32_t bit = 0; bit < 8; ++bit)
                {
                    value = (value & 1u) ? (0xEDB88320u ^ (value >> 1u)) : (value >> 1u);
                }
                values[i] = value;
            }
            return values;
        }();

        uint32_t crc = 0xFFFFFFFFu;
        std::array<uint8_t, 16 * 1024> buffer{};
        while (file.good())
        {
            file.read(reinterpret_cast<char *>(buffer.data()), static_cast<std::streamsize>(buffer.size()));
            const std::streamsize count = file.gcount();
            for (std::streamsize i = 0; i < count; ++i)
            {
                crc = table[(crc ^ buffer[static_cast<size_t>(i)]) & 0xFFu] ^ (crc >> 8u);
            }
        }
        if (file.bad())
        {
            return false;
        }
        crcOut = ~crc;
        return true;
    }

    void pushDispatchPc(uint32_t pc)
    {
        DispatchHistory &h = g_dispatchHistory;
        h.pcs[h.next] = pc;
        h.next = (h.next + 1u) % static_cast<uint32_t>(h.pcs.size());
        if (h.next == 0u)
        {
            h.wrapped = true;
        }
    }

    std::string formatDispatchHistory()
    {
        const DispatchHistory &h = g_dispatchHistory;
        const uint32_t count = h.wrapped ? static_cast<uint32_t>(h.pcs.size()) : h.next;
        if (count == 0u)
        {
            return "(empty)";
        }

        std::ostringstream oss;
        bool first = true;
        for (uint32_t i = 0u; i < count; ++i)
        {
            const uint32_t idx = (h.next + h.pcs.size() - count + i) % static_cast<uint32_t>(h.pcs.size());
            if (!first)
            {
                oss << " -> ";
            }
            first = false;
            oss << "0x" << std::hex << h.pcs[idx];
        }
        return oss.str();
    }

    uint32_t selectExceptionVector(const R5900Context *ctx, bool tlbRefill)
    {
        if (ctx->cop0_status & COP0_STATUS_BEV)
        {
            return EXCEPTION_VECTOR_BOOT;
        }
        return tlbRefill ? EXCEPTION_VECTOR_TLB_REFILL : EXCEPTION_VECTOR_GENERAL;
    }

    void seedVu0IdleSuccess(R5900Context *ctx)
    {
        if (!ctx)
        {
            return;
        }

        ctx->vu0_clip_flags = 0;
        ctx->vu0_clip_flags2 = 0;
        ctx->vu0_mac_flags = 0;
        ctx->vu0_status = 0;
        ctx->vu0_q = 1.0f;
        ctx->vu0_r = _mm_castsi128_ps(_mm_set1_epi32(0x3F800000));
        ctx->vu0_vpu_stat = 0;
        ctx->vu0_vpu_stat2 = 0;
    }

    void copyVu0ContextToState(const R5900Context *ctx, VU1State &state)
    {
        std::memset(&state, 0, sizeof(state));

        for (uint32_t i = 0; i < 32u; ++i)
        {
            _mm_storeu_ps(state.vf[i], ctx->vu0_vf[i]);
        }
        for (uint32_t i = 0; i < 16u; ++i)
        {
            state.vi[i] = static_cast<int16_t>(ctx->vi[i]);
        }

        _mm_storeu_ps(state.acc, ctx->vu0_acc);
        state.q = ctx->vu0_q;
        state.p = ctx->vu0_p;
        state.i = ctx->vu0_i;
        alignas(16) uint32_t rWords[4]{};
        _mm_storeu_si128(reinterpret_cast<__m128i *>(rWords), _mm_castps_si128(ctx->vu0_r));
        state.r = 0x3F800000u | (rWords[0] & 0x007FFFFFu);
        state.pc = ctx->vu0_pc;
        state.mac = ctx->vu0_mac_flags;
        state.clip = ctx->vu0_clip_flags;
        state.status = ctx->vu0_status;
        state.itop = ctx->vu0_itop;
        state.dBitEnabled = (ctx->vu0_fbrst & (1u << 2)) != 0u;
        state.tBitEnabled = (ctx->vu0_fbrst & (1u << 3)) != 0u;

        state.vf[0][0] = 0.0f;
        state.vf[0][1] = 0.0f;
        state.vf[0][2] = 0.0f;
        state.vf[0][3] = 1.0f;
        state.vi[0] = 0;
    }

    void copyVu0StateToContext(const VU1State &state, R5900Context *ctx)
    {
        for (uint32_t i = 0; i < 32u; ++i)
        {
            ctx->vu0_vf[i] = _mm_loadu_ps(state.vf[i]);
        }
        for (uint32_t i = 0; i < 16u; ++i)
        {
            ctx->vi[i] = static_cast<uint16_t>(state.vi[i]);
        }

        ctx->vu0_acc = _mm_loadu_ps(state.acc);
        ctx->vu0_q = state.q;
        ctx->vu0_p = state.p;
        ctx->vu0_i = state.i;
        ctx->vu0_r = _mm_castsi128_ps(_mm_set1_epi32(static_cast<int32_t>(state.r)));
        ctx->vu0_mac_flags = state.mac;
        ctx->vu0_clip_flags = state.clip;
        ctx->vu0_clip_flags2 = state.clip;
        ctx->vu0_status = static_cast<uint16_t>(state.status);
        ctx->vu0_itop = state.itop;
        ctx->vu0_pc = state.pc;
        ctx->vu0_tpc = state.pc;
        ctx->vu0_vpu_stat = (ctx->vu0_vpu_stat & 0xFF00u) | (state.stoppedByD ? (1u << 1) : 0u) | (state.stoppedByT ? (1u << 2) : 0u);
        ctx->vu0_vpu_stat2 = 0;

        ctx->vu0_vf[0] = _mm_set_ps(1.0f, 0.0f, 0.0f, 0.0f);
        ctx->vi[0] = 0;
    }

    void raiseCop0Exception(R5900Context *ctx, uint32_t exceptionCode, bool tlbRefill = false)
    {
        if (ctx->in_delay_slot)
        {
            ctx->cop0_epc = ctx->branch_pc;
            ctx->cop0_cause = (ctx->cop0_cause & ~COP0_CAUSE_EXCCODE_MASK) |
                              ((exceptionCode << 2) & COP0_CAUSE_EXCCODE_MASK) |
                              COP0_CAUSE_BD;
        }
        else
        {
            ctx->cop0_epc = ctx->pc;
            ctx->cop0_cause = (ctx->cop0_cause & ~(COP0_CAUSE_EXCCODE_MASK | COP0_CAUSE_BD)) |
                              ((exceptionCode << 2) & COP0_CAUSE_EXCCODE_MASK);
        }

        ctx->cop0_status |= COP0_STATUS_EXL;
        ctx->pc = selectExceptionVector(ctx, tlbRefill);
        ctx->in_delay_slot = false;
    }

    std::filesystem::path normalizeAbsolutePath(const std::filesystem::path &path)
    {
        if (path.empty())
        {
            return {};
        }

#if defined(PLATFORM_VITA)
        const std::string generic = path.generic_string();
        const std::size_t colon = generic.find(':');
        if (colon != std::string::npos && colon != 0u)
        {
            const std::size_t slash = generic.find_first_of("/\\");
            if (slash == std::string::npos || colon < slash)
            {
                return path.lexically_normal();
            }
        }
#endif

        std::error_code ec;
        const std::filesystem::path absolute = std::filesystem::absolute(path, ec);
        if (ec)
        {
            return path.lexically_normal();
        }
        return absolute.lexically_normal();
    }

    PS2Runtime::IoPaths &runtimeIoPaths()
    {
        static PS2Runtime::IoPaths paths = []()
        {
            PS2Runtime::IoPaths defaults;
            std::error_code ec;
            const std::filesystem::path cwd = std::filesystem::current_path(ec);
            defaults.elfDirectory = ec ? std::filesystem::path(".") : cwd.lexically_normal();
            defaults.hostRoot = defaults.elfDirectory;
            defaults.cdRoot = defaults.elfDirectory;
            defaults.mcRoot = defaults.elfDirectory / "mc0";
            return defaults;
        }();

        return paths;
    }

    std::string readGuestPrintableString(const uint8_t *rdram, uint32_t addr, size_t maxLen)
    {
        std::string out;
        if (!rdram || maxLen == 0)
        {
            return out;
        }

        out.reserve(std::min<size_t>(maxLen, 64));
        for (size_t i = 0; i < maxLen; ++i)
        {
            const char ch = static_cast<char>(rdram[(addr + static_cast<uint32_t>(i)) & PS2_RAM_MASK]);
            if (ch == '\0')
            {
                break;
            }
            if (ch >= 0x20 && ch < 0x7F)
            {
                out.push_back(ch);
            }
            else
            {
                out.push_back('.');
            }
        }
        return out;
    }
}

// picture is what the window draws: tex (the frame copied through RAM) or the GS backend's shared GPU texture.
static void UploadFrame(Texture2D &tex, PS2Runtime *rt, uint32_t &outWidth, uint32_t &outHeight, Texture2D &picture)
{
    static uint64_t s_lastPresentationTick = std::numeric_limits<uint64_t>::max();
    static bool s_hasLatchedInitialFrame = false;
    static uint32_t s_lastDisplayFbp = std::numeric_limits<uint32_t>::max();
    static uint32_t s_lastSourceFbp = std::numeric_limits<uint32_t>::max();
    static bool s_lastPreferred = false;
    static uint32_t s_lastWidth = 0u;
    static uint32_t s_lastHeight = 0u;
    static bool s_hasUploadedFrame = false;
    static std::vector<uint8_t> s_scratch;

    // Latch once per vsync tick. The flicker fix is in gs_hw_backend Present():
    // when both display circuits are active (double-buffering), it now selects
    // the render target that was drawn into most recently (highest frameHi),
    // which is the completed back-buffer — not the one currently being rendered.
    const uint64_t currentTick = rt->eeScheduler().currentVSyncTick();
    const bool needsLatch = !s_hasLatchedInitialFrame || currentTick != s_lastPresentationTick;

    if (needsLatch)
    {
        rt->gs().latchHostPresentationFrame();
        s_lastPresentationTick = currentTick;
        s_hasLatchedInitialFrame = true;
    }

    // Shared presentation: looked up on every host loop, since a picture's GPU fence may finish between two ticks.
    GSSharedPresent::Frame shared;
    if (GSSharedPresent::Acquire(shared))
    {
        picture = Texture2D{shared.blank ? 0u : shared.texture, static_cast<int>(shared.width),
                            static_cast<int>(shared.height), 1, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8};
        outWidth = (shared.width != 0u) ? shared.width : FB_WIDTH;
        outHeight = (shared.height != 0u) ? shared.height : DEFAULT_DISPLAY_HEIGHT;
        // A picture much larger than the window (4K in a small window or on a 1080p screen) read with one bilinear
        // sample skips texels and the textures shimmer: average it down through mipmaps instead.
        static uint64_t s_mipmappedSequence = 0u;
        if (picture.id != 0u && picture.height * 4 > GetRenderHeight() * 5 && shared.sequence != s_mipmappedSequence)
        {
            s_mipmappedSequence = shared.sequence;
            SetTraceLogLevel(LOG_WARNING); // raylib would log every generation
            GenTextureMipmaps(&picture);
            SetTextureFilter(picture, TEXTURE_FILTER_TRILINEAR);
            SetTraceLogLevel(LOG_INFO);
        }
        return;
    }
    picture = tex;

    if (!needsLatch && s_hasUploadedFrame)
    {
        outWidth = (s_lastWidth != 0u) ? s_lastWidth : FB_WIDTH;
        outHeight = (s_lastHeight != 0u) ? s_lastHeight : DEFAULT_DISPLAY_HEIGHT;
        return;
    }

    s_scratch.clear();
    uint32_t width = 0u;
    uint32_t height = 0u;
    uint32_t displayFbp = 0u;
    uint32_t sourceFbp = 0u;
    bool usedPreferredDisplaySource = false;
    if (!rt->gs().copyLatchedHostPresentationFrame(s_scratch,
                                                   width,
                                                   height,
                                                   &displayFbp,
                                                   &sourceFbp,
                                                   &usedPreferredDisplaySource))
    {
        if (GSSharedPresent::Active())
        {
            picture.id = 0u; // the first shared picture is not ready yet: stay black
            outWidth = FB_WIDTH;
            outHeight = DEFAULT_DISPLAY_HEIGHT;
            return;
        }
        Image blank = GenImageColor(FB_WIDTH, FB_HEIGHT, MAGENTA);
        if (tex.width != FB_WIDTH || tex.height != FB_HEIGHT)
        {
            UnloadTexture(tex);
            tex = LoadTextureFromImage(blank);
            SetTextureFilter(tex, TEXTURE_FILTER_BILINEAR);
        }
        else
            UpdateTexture(tex, blank.data);
        UnloadImage(blank);
        picture = tex;
        outWidth = FB_WIDTH;
        outHeight = DEFAULT_DISPLAY_HEIGHT;
        s_lastWidth = outWidth;
        s_lastHeight = outHeight;
        s_hasUploadedFrame = true;
        return;
    }

    PS2_IF_AGRESSIVE_LOGS({
        static uint32_t s_uploadDebugCount = 0u;
        if (s_uploadDebugCount < 128u ||
            displayFbp != s_lastDisplayFbp ||
            sourceFbp != s_lastSourceFbp ||
            usedPreferredDisplaySource != s_lastPreferred ||
            width != s_lastWidth ||
            height != s_lastHeight)
        {
            std::cout << "[frame:upload] idx=" << s_uploadDebugCount
                      << " tick=" << currentTick
                      << " displayFbp=" << displayFbp
                      << " sourceFbp=" << sourceFbp
                      << " size=" << width << "x" << height
                      << " preferred=" << static_cast<uint32_t>(usedPreferredDisplaySource ? 1u : 0u)
                      << std::endl;
        }
        ++s_uploadDebugCount;
    });
    s_lastDisplayFbp = displayFbp;
    s_lastSourceFbp = sourceFbp;
    s_lastPreferred = usedPreferredDisplaySource;
    s_lastWidth = width;
    s_lastHeight = height;

    // The GS backend presents at its own resolution (PS2X_GS_HW_SCALE, 2x by
    // default); the window texture must match it, or DrawTexturePro samples
    // outside 0..1 and the wrap mode tiles the picture.
    if (tex.width != static_cast<int>(width) || tex.height != static_cast<int>(height))
    {
        UnloadTexture(tex);
        Image img{};
        img.data = s_scratch.data();
        img.width = static_cast<int>(width);
        img.height = static_cast<int>(height);
        img.mipmaps = 1;
        img.format = PIXELFORMAT_UNCOMPRESSED_R8G8B8A8;
        tex = LoadTextureFromImage(img);
        SetTextureFilter(tex, TEXTURE_FILTER_BILINEAR);
    }
    UpdateTexture(tex, s_scratch.data());
    picture = tex;
    if (std::getenv("DISNEY_UPLOAD_DUMP"))
    {
        static int uploadDumpCount = 0;
        if (++uploadDumpCount % 300 == 0)
        {
            char name[80];
            std::snprintf(name, sizeof(name), "run26/upload-%d.ppm", uploadDumpCount);
            if (FILE *f = std::fopen(name, "wb"))
            {
                std::fprintf(f, "P6 %u %u 255 ", width, height);
                for (size_t i = 0; i + 3 < s_scratch.size(); i += 4)
                    std::fwrite(&s_scratch[i], 1, 3, f);
                std::fclose(f);
            }
            std::fprintf(stderr, "[upload-debug] %s src=%ux%u tex=%dx%d\n", name, width, height, tex.width, tex.height);
        }
    }
    outWidth = width;
    outHeight = height;
    s_hasUploadedFrame = true;
}

PS2Runtime::PS2Runtime()
{
    g_expRuntime = this;
    m_iopHost = std::make_unique<PS2IopHostAdapter>(*this);
    m_iopSubsystem = std::make_unique<ps2x::iop::IopSubsystem>(*m_iopHost);

    m_eeScheduler = std::make_unique<EeScheduler>(*this);

    // Assign rather than memset: R5900Context's constructor zeroes itself and
    // then applies the COP0 reset values, which a memset here would discard.
    m_cpuContext = R5900Context{};

    // R0 is always zero in MIPS
    m_cpuContext.r[0] = _mm_set1_epi32(0);
    m_cpuContext.vu0_vf[0] = _mm_set_ps(1.0f, 0.0f, 0.0f, 0.0f);
    m_cpuContext.vu0_q = 1.0f;
    m_cpuContext.vu0_r = _mm_castsi128_ps(_mm_set1_epi32(0x3F800000));

    // Stack pointer (SP) and global pointer (GP) will be set by the loaded ELF

    m_loadedModules.clear();
    m_guestHeapBlocks.clear();
    m_guestHeapBase = kGuestHeapDefaultBase;
    m_guestHeapEnd = kGuestHeapDefaultBase;
    m_guestHeapLimit = std::min(kGuestHeapHardLimit, PS2_RAM_SIZE);
    m_guestHeapSuggestedBase = kGuestHeapDefaultBase;
    m_guestHeapConfigured = false;
    m_asyncCallbackStackFloor = 0x000c0000u;
    m_asyncCallbackStackTop = 0x00100000u; // Below the ELF; above synthetic kernel services
}

void PS2Runtime::setDebugUiCallbacks(DebugUiCallback initCallback,
                                     DebugUiCallback drawCallback,
                                     DebugUiCallback shutdownCallback,
                                     void *userData)
{
    if (m_debugUiInitialized && m_debugUiShutdownCallback)
    {
        m_debugUiShutdownCallback(*this, m_debugUiUserData);
        m_debugUiInitialized = false;
    }

    m_debugUiInitCallback = initCallback;
    m_debugUiDrawCallback = drawCallback;
    m_debugUiShutdownCallback = shutdownCallback;
    m_debugUiUserData = userData;
}

PS2Runtime::~PS2Runtime()
{
    try
    {
        requestStop();
        m_iopSubsystem.reset();
        m_iopHost.reset();
#if defined(PLATFORM_VITA)
        m_audioBackend.stopAll();
        m_audioBackend.setAudioReady(false);
#else
        m_audioBackend.endPcmStream();
        if (IsAudioDeviceReady())
        {
            disneyAudioShutdown();
            CloseAudioDevice();
            m_audioBackend.setAudioReady(false);
        }
#endif
        if (m_debugUiInitialized && m_debugUiShutdownCallback)
        {
            m_debugUiShutdownCallback(*this, m_debugUiUserData);
            m_debugUiInitialized = false;
        }

        if (IsWindowReady())
        {
            CloseWindow();
        }

        m_loadedModules.clear();
    }
    catch (const std::exception &e)
    {
        std::cerr << "[~PS2Runtime] cleanup exception: " << e.what() << std::endl;
    }
    catch (...)
    {
        std::cerr << "[~PS2Runtime] cleanup exception: unknown" << std::endl;
    }
}

ps2x::iop::ModuleLoadResult PS2Runtime::loadIopModule(std::string_view path, const void *arguments, uint32_t argumentSize)
{
    auto scope = m_iopHost->enterCall(nullptr, m_memory.getRDRAM());
    return m_iopSubsystem->loadModule(path, arguments, argumentSize);
}

ps2x::iop::ModuleLoadResult PS2Runtime::loadIopModuleBuffer(uint32_t guestAddress, const void *arguments, uint32_t argumentSize)
{
    auto scope = m_iopHost->enterCall(nullptr, m_memory.getRDRAM());
    return m_iopSubsystem->loadModuleBuffer(guestAddress, arguments, argumentSize);
}

bool PS2Runtime::stopIopModule(int32_t moduleId, int32_t *result)
{
    auto scope = m_iopHost->enterCall(nullptr, m_memory.getRDRAM());
    return m_iopSubsystem->stopModule(moduleId, result);
}

ps2x::iop::RpcAbi PS2Runtime::selectIopRpcAbi(const ps2x::iop::RpcAbiRequest &request) const
{
    return m_iopSubsystem->selectRpcAbi(request);
}

bool PS2Runtime::canBindIopRpc(uint32_t sid) const noexcept
{
    return m_iopSubsystem->canBindRpc(sid);
}

ps2x::iop::RpcResult PS2Runtime::handleIopRpc(uint8_t *rdram, R5900Context *ctx, ps2x::iop::RpcRequest request)
{
    auto scope = m_iopHost->enterCall(ctx, rdram);
    request.callToken = scope.token();
    return m_iopSubsystem->handleRpc(request);
}

void PS2Runtime::notifyIopSifTransfer(uint8_t *rdram, const ps2x::iop::SifTransfer &transfer)
{
    auto scope = m_iopHost->enterCall(nullptr, rdram);
    m_iopSubsystem->onSifTransfer(transfer);
}

void PS2Runtime::advanceIopEeCycles(uint64_t eeCycles) noexcept
{
    if (hadFatalError())
    {
        requestStop();
        return;
    }
    m_iopSubsystem->runEeCycles(eeCycles);
    if (hadFatalError())
    {
        requestStop();
    }
}

void PS2Runtime::resetIop()
{
    m_iopSubsystem->reset();
}

ps2x::iop::DebugSnapshot PS2Runtime::iopDebugSnapshot() const
{
    return m_iopSubsystem->debugSnapshot();
}

uint32_t PS2Runtime::allocateIopMemory(uint32_t size, uint32_t alignment)
{
    return m_iopSubsystem ? m_iopSubsystem->allocateMemory(size, alignment) : 0u;
}

bool PS2Runtime::freeIopMemory(uint32_t address)
{
    return m_iopSubsystem && m_iopSubsystem->freeMemory(address);
}

bool PS2Runtime::readIopMemory(uint32_t address, void *destination, size_t size) const
{
    return m_iopSubsystem && m_iopSubsystem->readMemory(address, destination, size);
}

bool PS2Runtime::writeIopMemory(uint32_t address, const void *source, size_t size)
{
    return m_iopSubsystem && m_iopSubsystem->writeMemory(address, source, size);
}

bool PS2Runtime::zeroIopMemory(uint32_t address, size_t size)
{
    return m_iopSubsystem && m_iopSubsystem->zeroMemory(address, size);
}

bool PS2Runtime::isIopMemoryRange(uint32_t address, size_t size) const
{
    return m_iopSubsystem && m_iopSubsystem->isMemoryRange(address, size);
}

bool PS2Runtime::syncCoreSubsystems()
{
    uint8_t *const rdram = m_memory.getRDRAM();
    uint8_t *const gsVram = m_memory.getGSVRAM();
    if (!rdram || !gsVram)
    {
        return false;
    }

    if (m_boundRdram == rdram && m_boundGSVram == gsVram)
    {
        return true;
    }

    m_gs.init(gsVram, static_cast<uint32_t>(PS2_GS_VRAM_SIZE), &m_memory.gs());
    m_gifArbiter.setProcessPacketFn([this](const uint8_t *data, uint32_t size)
                                    {
                                        if (disney::diagnostic_flags::traceVu()) {
                                            static FILE *trace=std::fopen("analysis/native-gif-delivered.bin","wb");
                                            static uint64_t total=0;
                                            if(trace && total+size < 128u*1024u*1024u) {
                                                std::fwrite(&size,4,1,trace);std::fwrite(data,1,size,trace);std::fflush(trace);total+=size;
                                            }
                                        }
                                        const uint64_t beforeCsr=m_memory.gs().csr.load();
                                        m_gs.processGIFPacket(data, size);
                                        const uint64_t afterCsr=m_memory.gs().csr.load();
                                        if(disney::diagnostic_flags::traceVu() && ((beforeCsr^afterCsr)&3u))
                                            std::fprintf(stderr,"[native-gs-signal] csr=%llx->%llx siglblid=%llx imr=%llx busy=%08x\n",static_cast<unsigned long long>(beforeCsr),static_cast<unsigned long long>(afterCsr),static_cast<unsigned long long>(m_memory.gs().siglblid),static_cast<unsigned long long>(m_memory.gs().imr),m_memory.read32(0x346b34));
                                    });
    m_memory.setGifArbiter(&m_gifArbiter);
    m_memory.setVu1MscalCallback([this](uint32_t startPC, uint32_t top, uint32_t itop)
                                 {
                                     // On the graphics worker the EE context belongs to the EE thread:
                                     // FBRST comes with the job and the stop bits go back with it.
                                     const bool onWorker = disney::async_gfx::onWorker();
                                     R5900Context *cpuContext = nullptr;
                                     if (!onWorker)
                                     {
                                         cpuContext = m_eeScheduler ? m_eeScheduler->currentContext() : nullptr;
                                         if (!cpuContext)
                                             cpuContext = &m_cpuContext;
                                     }
                                     const uint32_t fbrst = onWorker ? disney::async_gfx::jobVuFbrst() : cpuContext->vu0_fbrst;
                                     m_vu1.state().dBitEnabled = (fbrst & (1u << 10)) != 0u;
                                     m_vu1.state().tBitEnabled = (fbrst & (1u << 11)) != 0u;
                                     if (disney::diagnostic_flags::traceVu()) {
                                         static unsigned traceJob=0;
                                         if (true) {
                                             char fileName[100];std::snprintf(fileName,sizeof(fileName),"analysis/native-vu-job-ring-%04u.bin",traceJob%1024);
                                             if(FILE *file=std::fopen(fileName,"wb")) {
                                                 const uint32_t header[]={startPC,top,itop,static_cast<uint32_t>(sizeof(VU1State))};
                                                 std::fwrite(header,sizeof(header),1,file);
                                                 std::fwrite(&m_vu1.state(),sizeof(VU1State),1,file);
                                                 std::fwrite(m_memory.getVU1Code(),1,PS2_VU1_CODE_SIZE,file);
                                                 std::fwrite(m_memory.getVU1Data(),1,PS2_VU1_DATA_SIZE,file);
                                                 std::fclose(file);
                                             }
                                             std::fprintf(stderr,"[native-vu-job] id=%u pc=%04x top=%x itop=%x csr=%llx\n",traceJob,startPC,top,itop,static_cast<unsigned long long>(m_memory.gs().csr.load()));
                                             ++traceJob;
                                         }
                                     }
                                     captureVuBefore(*this,startPC,top,itop);
                                     const auto nativeBeforeCycles=m_vu1.state().cycles;
                                     {
                                     DisneyGpuStats::Timer<decltype(Ps2Profile::vu1Ns)> vu1Timer(Ps2Profile::vu1Ns);
                                     ++Ps2Profile::vu1Jobs;
                                     m_vu1.execute(m_memory.getVU1Code(), PS2_VU1_CODE_SIZE,
                                                   m_memory.getVU1Data(), PS2_VU1_DATA_SIZE,
                                                   m_gs, &m_memory, startPC, top, itop, 65536);
                                     }
                                     if (m_vu1.diagLastBudgetHit())
                                         reportVu1Budget("MSCAL", startPC, m_vu1.diagLastCyclesUsed());
                                     if (Ps2Exp::on(Ps2Exp::kBudget))
                                     {
                                         Ps2Exp::BudgetRow row;
                                         row.unit = "VU1-MSCAL";
                                         row.entryPc = startPC;
                                         row.cyclesUsed = m_vu1.diagLastCyclesUsed();
                                         row.startCycle = static_cast<uint32_t>(m_vu1.state().cycles) - row.cyclesUsed;
                                         row.ended = m_vu1.diagLastProgramEnded();
                                         row.budgetHit = m_vu1.diagLastBudgetHit();
                                         row.ebit = m_vu1.state().ebit;
                                         row.stoppedByD = m_vu1.state().stoppedByD;
                                         row.stoppedByT = m_vu1.state().stoppedByT;
                                         Ps2Exp::registerFlush();
                                         Ps2Exp::logBudget(row);
                                         Ps2Exp::logRun("VU1-MSCAL", startPC, row.startCycle, row.cyclesUsed,
                                                        row.ended, row.budgetHit);
                                     }
                                     const uint64_t jobsCycles=m_vu1.state().cycles-nativeBeforeCycles;
                                     Ps2Profile::vu1Cycles.fetch_add(jobsCycles,std::memory_order_relaxed);
                                     vu1JobSize(jobsCycles);
                                     noteVu1Job(jobsCycles);
                                     captureVuAfter(*this);
                                     if(disney::diagnostic_flags::traceVu())
                                         std::fprintf(stderr,"[native-vu-return] input=%04x pc=%04x vi2=%04x cycles=%llu stopped=%d/%d\n",startPC,m_vu1.state().pc,m_vu1.state().vi[2]&65535,(unsigned long long)(m_vu1.state().cycles-nativeBeforeCycles),m_vu1.state().stoppedByD,m_vu1.state().stoppedByT);

                                     const uint32_t stopBits =
                                         (m_vu1.state().stoppedByD ? 0x0200u : 0u) |
                                         (m_vu1.state().stoppedByT ? 0x0400u : 0u);
                                     if (onWorker)
                                         disney::async_gfx::publishVuStopBits(stopBits);
                                     else
                                         cpuContext->vu0_vpu_stat = (cpuContext->vu0_vpu_stat & ~0x0600u) | stopBits; });
    m_memory.setVu1MscntCallback([this](uint32_t top, uint32_t itop)
                                 {
                                     // On the graphics worker the EE context belongs to the EE thread:
                                     // FBRST comes with the job and the stop bits go back with it.
                                     const bool onWorker = disney::async_gfx::onWorker();
                                     R5900Context *cpuContext = nullptr;
                                     if (!onWorker)
                                     {
                                         cpuContext = m_eeScheduler ? m_eeScheduler->currentContext() : nullptr;
                                         if (!cpuContext)
                                             cpuContext = &m_cpuContext;
                                     }
                                     const uint32_t fbrst = onWorker ? disney::async_gfx::jobVuFbrst() : cpuContext->vu0_fbrst;
                                     m_vu1.state().dBitEnabled = (fbrst & (1u << 10)) != 0u;
                                     m_vu1.state().tBitEnabled = (fbrst & (1u << 11)) != 0u;
                                     captureVuBefore(*this,m_vu1.state().pc,top,itop);
                                     const auto nativeBeforeCycles=m_vu1.state().cycles;
                                     {
                                     DisneyGpuStats::Timer<decltype(Ps2Profile::vu1Ns)> vu1Timer(Ps2Profile::vu1Ns);
                                     ++Ps2Profile::vu1Jobs;
                                     m_vu1.resume(m_memory.getVU1Code(), PS2_VU1_CODE_SIZE,
                                                  m_memory.getVU1Data(), PS2_VU1_DATA_SIZE,
                                                  m_gs, &m_memory, top, itop, 65536);
                                     }
                                     if (m_vu1.diagLastBudgetHit())
                                         reportVu1Budget("MSCNT", m_vu1.diagLastRunStartPc(), m_vu1.diagLastCyclesUsed());
                                     if (Ps2Exp::on(Ps2Exp::kBudget))
                                     {
                                         Ps2Exp::BudgetRow row;
                                         row.unit = "VU1-MSCNT";
                                         row.entryPc = m_vu1.diagLastRunStartPc();
                                         row.cyclesUsed = m_vu1.diagLastCyclesUsed();
                                         row.startCycle = static_cast<uint32_t>(m_vu1.state().cycles) - row.cyclesUsed;
                                         row.ended = m_vu1.diagLastProgramEnded();
                                         row.budgetHit = m_vu1.diagLastBudgetHit();
                                         row.ebit = m_vu1.state().ebit;
                                         row.stoppedByD = m_vu1.state().stoppedByD;
                                         row.stoppedByT = m_vu1.state().stoppedByT;
                                         Ps2Exp::registerFlush();
                                         Ps2Exp::logBudget(row);
                                         Ps2Exp::logRun("VU1-MSCNT", row.entryPc, row.startCycle, row.cyclesUsed,
                                                        row.ended, row.budgetHit);
                                     }
                                     const uint64_t jobsCycles=m_vu1.state().cycles-nativeBeforeCycles;
                                     Ps2Profile::vu1Cycles.fetch_add(jobsCycles,std::memory_order_relaxed);
                                     vu1JobSize(jobsCycles);
                                     noteVu1Job(jobsCycles);
                                     captureVuAfter(*this);
                                     const uint32_t stopBits =
                                         (m_vu1.state().stoppedByD ? 0x0200u : 0u) |
                                         (m_vu1.state().stoppedByT ? 0x0400u : 0u);
                                     if (onWorker)
                                         disney::async_gfx::publishVuStopBits(stopBits);
                                     else
                                         cpuContext->vu0_vpu_stat = (cpuContext->vu0_vpu_stat & ~0x0600u) | stopBits; });
    resetIop();
    m_vu0.reset();
    m_vu1.reset();

    m_boundRdram = rdram;
    m_boundGSVram = gsVram;
    return true;
}

bool PS2Runtime::initialize(const char *title)
{
    try
    {
        if (!m_memory.initialize())
        {
            std::cerr << "Failed to initialize PS2 memory" << std::endl;
            return false;
        }

        if (!syncCoreSubsystems())
        {
            std::cerr << "Failed to bind runtime core subsystems" << std::endl;
            return false;
        }
#if defined(PLATFORM_VITA)
        InitWindow(HOST_WINDOW_WIDTH, HOST_WINDOW_HEIGHT, title); // raylib vita does not support audio
#else
        SetConfigFlags(FLAG_WINDOW_RESIZABLE);
#if defined(PLATFORM_ANDROID) || defined(__ANDROID__)
        InitWindow(0, 0, title); // the whole screen; the picture is letterboxed inside it
#else
        if (hostWidescreenFromEnv())
            InitWindow(854, 480, title);
        else
            InitWindow(HOST_WINDOW_WIDTH, HOST_WINDOW_HEIGHT, title);
#endif
        // O padrao do raylib fecha a janela no Esc, sem chance de salvar. O Esc e do jogo (esc_key.h).
        SetExitKey(KEY_NULL);
        switch (hostWindowModeFromEnv())
        {
        case HostWindowMode::Borderless:
        case HostWindowMode::Fullscreen:
            // Undecorated window covering the current monitor at its desktop mode. "Fullscreen" uses it too: GLFW's
            // exclusive fullscreen minimizes on focus loss, so screen captures (PrtScn, Win+Shift+S) failed.
            ToggleBorderlessWindowed();
            break;
        case HostWindowMode::Windowed:
            break;
        }
        InitAudioDevice();
        disneyAudioInitialize();
        m_audioBackend.setAudioReady(IsAudioDeviceReady());
#endif
        SetTargetFPS(hostFpsLimitFromEnv());
        if (m_debugUiInitCallback)
        {
            m_debugUiInitCallback(*this, m_debugUiUserData);
            m_debugUiInitialized = true;
        }

        return true;
    }
    catch (const std::exception &e)
    {
        std::cerr << "Failed to initialize PS2 runtime: " << e.what() << std::endl;
    }
    catch (...)
    {
        std::cerr << "Failed to initialize PS2 runtime: unknown exception" << std::endl;
    }

    return false;
}

bool PS2Runtime::loadELF(const std::string &elfPath)
{
    configureIoPathsFromElf(elfPath);

    std::ifstream file(elfPath, std::ios::binary);
    if (!file)
    {
        std::cerr << "Failed to open ELF file: " << elfPath << std::endl;
        return false;
    }

    file.seekg(0, std::ios::end);
    const std::streamoff fileSize = file.tellg();
    if (fileSize < static_cast<std::streamoff>(sizeof(ElfHeader)))
    {
        std::cerr << "ELF file is too small: " << elfPath << std::endl;
        return false;
    }
    file.seekg(0, std::ios::beg);

    ElfHeader header{};
    if (!file.read(reinterpret_cast<char *>(&header), sizeof(header)))
    {
        std::cerr << "Failed to read ELF header from: " << elfPath << std::endl;
        return false;
    }

    if (header.magic != ELF_MAGIC)
    {
        std::cerr << "Invalid ELF magic number" << std::endl;
        return false;
    }

    if (header.elf_class != 1u || header.endianness != 1u)
    {
        std::cerr << "Unsupported ELF format (expected 32-bit little-endian)." << std::endl;
        return false;
    }

    if (header.machine != EM_MIPS || header.type != ET_EXEC)
    {
        std::cerr << "Not a MIPS executable ELF file" << std::endl;
        return false;
    }

    if (header.phnum != 0u && header.phentsize < sizeof(ProgramHeader))
    {
        std::cerr << "Unsupported ELF program-header entry size: " << header.phentsize << std::endl;
        return false;
    }

    const uint64_t programHeaderTableEnd =
        static_cast<uint64_t>(header.phoff) +
        static_cast<uint64_t>(header.phnum) * static_cast<uint64_t>(header.phentsize);
    if (programHeaderTableEnd > static_cast<uint64_t>(fileSize))
    {
        std::cerr << "ELF program-header table is out of range." << std::endl;
        return false;
    }

    m_cpuContext.pc = header.entry;
    m_debugPc.store(m_cpuContext.pc, std::memory_order_relaxed);

    uint32_t maxLoadedRdramEnd = kGuestHeapDefaultBase;
    uint32_t moduleBase = std::numeric_limits<uint32_t>::max();
    uint32_t moduleEnd = 0u;
    bool loadedAnySegment = false;

    for (uint16_t i = 0; i < header.phnum; i++)
    {
        const uint64_t phOffset =
            static_cast<uint64_t>(header.phoff) +
            static_cast<uint64_t>(i) * static_cast<uint64_t>(header.phentsize);
        if (phOffset + sizeof(ProgramHeader) > static_cast<uint64_t>(fileSize))
        {
            std::cerr << "ELF program header " << i << " is out of range." << std::endl;
            return false;
        }

        ProgramHeader ph{};
        file.seekg(static_cast<std::streamoff>(phOffset), std::ios::beg);
        if (!file.read(reinterpret_cast<char *>(&ph), sizeof(ph)))
        {
            std::cerr << "Failed to read ELF program header " << i << std::endl;
            return false;
        }

        if (ph.type != PT_LOAD || ph.memsz == 0u)
        {
            continue;
        }

        if (ph.filesz > ph.memsz)
        {
            std::cerr << "ELF segment " << i << " has filesz > memsz." << std::endl;
            return false;
        }

        const uint64_t segmentFileEnd = static_cast<uint64_t>(ph.offset) + static_cast<uint64_t>(ph.filesz);
        if (segmentFileEnd > static_cast<uint64_t>(fileSize))
        {
            std::cerr << "ELF segment " << i << " exceeds file bounds." << std::endl;
            return false;
        }

        const bool scratch =
            ph.vaddr >= PS2_SCRATCHPAD_BASE &&
            ph.vaddr < (PS2_SCRATCHPAD_BASE + PS2_SCRATCHPAD_SIZE);

        uint32_t physAddr = 0u;
        try
        {
            physAddr = m_memory.translateAddress(ph.vaddr);
        }
        catch (const std::exception &e)
        {
            std::cerr << "Failed to translate ELF segment " << i
                      << " virtual address 0x" << std::hex << ph.vaddr
                      << std::dec << ": " << e.what() << std::endl;
            return false;
        }
        const uint64_t regionSize = scratch ? static_cast<uint64_t>(PS2_SCRATCHPAD_SIZE)
                                            : static_cast<uint64_t>(PS2_RAM_SIZE);
        const uint64_t segmentMemEnd = static_cast<uint64_t>(physAddr) + static_cast<uint64_t>(ph.memsz);
        if (segmentMemEnd > regionSize)
        {
            std::cerr << "ELF segment " << i << " exceeds "
                      << (scratch ? "scratchpad" : "RDRAM")
                      << " bounds (vaddr=0x" << std::hex << ph.vaddr
                      << " memsz=0x" << ph.memsz << std::dec << ")." << std::endl;
            return false;
        }

        uint8_t *destBase = scratch ? m_memory.getScratchpad() : m_memory.getRDRAM();
        if (!destBase)
        {
            std::cerr << "ELF segment " << i << " has no destination memory backing." << std::endl;
            return false;
        }

        uint8_t *dest = destBase + physAddr;
        if (ph.filesz > 0u)
        {
            file.seekg(static_cast<std::streamoff>(ph.offset), std::ios::beg);
            if (!file.read(reinterpret_cast<char *>(dest), ph.filesz))
            {
                std::cerr << "Failed to read ELF segment " << i << " payload." << std::endl;
                return false;
            }
        }

        if (ph.memsz > ph.filesz)
        {
            std::memset(dest + ph.filesz, 0, ph.memsz - ph.filesz);
        }

        RUNTIME_LOG("Loading segment: 0x" << std::hex << ph.vaddr
                                          << " - 0x" << (static_cast<uint64_t>(ph.vaddr) + static_cast<uint64_t>(ph.memsz))
                                          << " (filesz: 0x" << ph.filesz
                                          << ", memsz: 0x" << ph.memsz << ")"
                                          << std::dec << std::endl);

        if (!scratch)
        {
            maxLoadedRdramEnd = std::max(maxLoadedRdramEnd, static_cast<uint32_t>(segmentMemEnd));
        }

        if (ph.flags & 0x1u) // PF_X
        {
            const uint64_t execEnd = static_cast<uint64_t>(ph.vaddr) + static_cast<uint64_t>(ph.filesz);
            if (execEnd <= std::numeric_limits<uint32_t>::max())
            {
                m_memory.registerCodeRegion(ph.vaddr, static_cast<uint32_t>(execEnd));
            }
        }

        loadedAnySegment = true;
        moduleBase = std::min(moduleBase, ph.vaddr);
        const uint64_t segmentVirtualEnd = static_cast<uint64_t>(ph.vaddr) + static_cast<uint64_t>(ph.memsz);
        const uint32_t clampedVirtualEnd =
            (segmentVirtualEnd > std::numeric_limits<uint32_t>::max())
                ? std::numeric_limits<uint32_t>::max()
                : static_cast<uint32_t>(segmentVirtualEnd);
        moduleEnd = std::max(moduleEnd, clampedVirtualEnd);
    }

    if (!loadedAnySegment)
    {
        std::cerr << "ELF contains no loadable PT_LOAD segments." << std::endl;
        return false;
    }

    if (maxLoadedRdramEnd > PS2_RAM_SIZE)
    {
        maxLoadedRdramEnd = PS2_RAM_SIZE;
    }

    const uint32_t paddedEnd = (maxLoadedRdramEnd > (PS2_RAM_SIZE - kGuestHeapSafetyPad))
                                   ? PS2_RAM_SIZE
                                   : (maxLoadedRdramEnd + kGuestHeapSafetyPad);
    const uint32_t suggestedHeapBase = alignGuestHeapValue(paddedEnd, kGuestHeapDefaultAlignment);
    {
        std::lock_guard<std::mutex> lock(m_guestHeapMutex);
        if (!m_guestHeapConfigured)
        {
            const uint32_t hardLimit = std::min(kGuestHeapHardLimit, PS2_RAM_SIZE);
            m_guestHeapSuggestedBase = std::min(suggestedHeapBase, hardLimit);
            m_guestHeapBase = m_guestHeapSuggestedBase;
            m_guestHeapEnd = m_guestHeapSuggestedBase;
            m_guestHeapLimit = hardLimit;
        }
    }
    {
        std::lock_guard<std::mutex> lock(m_asyncCallbackStackMutex);
        const uint32_t hardLimit = std::min(kGuestHeapHardLimit, PS2_RAM_SIZE);
        m_asyncCallbackStackFloor = 0x000c0000u;
        m_asyncCallbackStackTop = 0x00100000u; // Below the ELF; above synthetic kernel services
    }

    LoadedModule module;
    module.name = elfPath.substr(elfPath.find_last_of("/\\") + 1);
    module.baseAddress = (moduleBase == std::numeric_limits<uint32_t>::max()) ? 0x00100000u : moduleBase;
    module.size = (moduleEnd > module.baseAddress) ? static_cast<size_t>(moduleEnd - module.baseAddress) : 0u;
    module.active = true;

    m_loadedModules.push_back(module);

    uint32_t elfCrc32 = 0u;
    const bool elfCrc32Valid = computeFileCrc32(elfPath, elfCrc32);
    if (!elfCrc32Valid)
    {
        std::cerr << "[ps2xIOP] failed to compute ELF CRC32 for '" << elfPath << "'" << std::endl;
    }
    ps2x::iop::GameIdentity identity;
    identity.elfName = module.name;
    identity.entryPoint = m_cpuContext.pc;
    identity.crc32 = elfCrc32;
    std::string romError;
    if (!m_romDevice.configure(identity, &romError))
    {
        std::cerr << "[ROM0] failed to configure profile: " << romError << std::endl;
        return false;
    }

    m_iopSubsystem->reset();

    ps2_game_overrides::applyMatching(*this,
                                      elfPath,
                                      m_cpuContext.pc,
                                      elfCrc32,
                                      elfCrc32Valid);

    RUNTIME_LOG("ELF file loaded successfully. Entry point: 0x" << std::hex << m_cpuContext.pc << std::dec);
    return true;
}

const PS2Runtime::IoPaths &PS2Runtime::getIoPaths()
{
    return runtimeIoPaths();
}

void PS2Runtime::setIoPaths(const IoPaths &paths)
{
    IoPaths normalized = paths;
    normalized.elfPath = normalizeAbsolutePath(normalized.elfPath);
    normalized.elfDirectory = normalizeAbsolutePath(normalized.elfDirectory);
    normalized.hostRoot = normalizeAbsolutePath(normalized.hostRoot);
    normalized.cdRoot = normalizeAbsolutePath(normalized.cdRoot);
    normalized.mcRoot = normalizeAbsolutePath(normalized.mcRoot);
    normalized.cdImage = normalizeAbsolutePath(normalized.cdImage);

    if (normalized.elfDirectory.empty() && !normalized.elfPath.empty())
    {
        normalized.elfDirectory = normalized.elfPath.parent_path();
    }

    if (normalized.hostRoot.empty())
    {
        normalized.hostRoot = normalized.elfDirectory;
    }
    if (normalized.cdRoot.empty())
    {
        normalized.cdRoot = normalized.elfDirectory;
    }
    if (normalized.mcRoot.empty())
    {
        normalized.mcRoot = normalized.elfDirectory / "mc0";
    }

    runtimeIoPaths() = normalized;
}

void PS2Runtime::configureIoPathsFromElf(const std::string &elfPath)
{
    IoPaths paths = runtimeIoPaths();
    paths.elfPath = normalizeAbsolutePath(std::filesystem::path(elfPath));
    if (!paths.elfPath.empty())
    {
        paths.elfDirectory = paths.elfPath.parent_path();
    }

    if (!paths.elfDirectory.empty())
    {
        paths.hostRoot = paths.elfDirectory;
        paths.cdRoot = paths.elfDirectory;
        paths.mcRoot = paths.elfDirectory / "mc0";
    }

#if defined(_WIN32)
    if(const wchar_t* local=_wgetenv(L"LOCALAPPDATA"))
        paths.mcRoot=std::filesystem::path(local)/L"HighSky"/L"DisneysExtremeSkateAdventure"/L"Saves"/L"profile-1";
#elif defined(__APPLE__)
    paths.mcRoot=disneyMacUserDir()/"Saves"/"profile-1";
#else
    if(const char* home=std::getenv("XDG_DATA_HOME"))
        paths.mcRoot=std::filesystem::path(home)/"HighSky"/"DisneysExtremeSkateAdventure"/"Saves"/"profile-1";
#endif
#if defined(_WIN32)
    // Wide environment: a folder with accents (the RecompLauncher library, a user name) must stay intact.
    if(const wchar_t* overridePath=_wgetenv(L"DISNEY_SAVE_ROOT"))paths.mcRoot=overridePath;
#else
    if(const char* overridePath=std::getenv("DISNEY_SAVE_ROOT"))paths.mcRoot=std::filesystem::u8path(overridePath);
#endif
    std::filesystem::create_directories(paths.mcRoot);
    setIoPaths(paths);
    std::cout<<"[native-save] Windows files: "<<paths.mcRoot<<std::endl;
}

namespace
{
    bool generatedFunctionTableSlot(uint32_t address, uint32_t &slot)
    {
        if ((address & 3u) != 0u || g_ps2RecompiledFunctionTableSlotCount == 0u)
        {
            return false;
        }

        if (address < g_ps2RecompiledFunctionTableBase || address >= g_ps2RecompiledFunctionTableEnd)
        {
            return false;
        }

        const uint32_t offset = address - g_ps2RecompiledFunctionTableBase;
        slot = offset >> 2;
        return slot < g_ps2RecompiledFunctionTableSlotCount;
    }

    // A cooperative checkpoint or an unwind has to keep unwinding through every
    // generated frame above it. A nested call whose callee returns to exactly its
    // own entry (recursion) would otherwise look like "callee did not move pc" and
    // resume its caller at the wrong address. Thread local, like guestCallDepth in
    // dispatchGuestBranch: the flag describes one call chain on one host thread.
    thread_local bool guestUnwindRequested = false;

    // Same window the upstream PR uses: the low 1 MB holds the kernel image, so a
    // pc there is a handler return, not guest code the static analysis missed.
    bool eeInterpreterRangeAllows(uint32_t address)
    {
        return !disney::diagnostic_flags::noEeInterpreter() && (address & 3u) == 0u &&
               address >= 0x00100000u && address < PS2_RAM_SIZE;
    }
}

bool PS2Runtime::replaceFunction(uint32_t address, RecompiledFunction func)
{
    uint32_t slot = 0u;
    if (!generatedFunctionTableSlot(address, slot))
    {
        std::cerr << "[function-table] cannot replace guest PC 0x" << std::hex << address
                  << ": outside generated dense table [0x" << g_ps2RecompiledFunctionTableBase
                  << ", 0x" << g_ps2RecompiledFunctionTableEnd << ")"
                  << std::dec << std::endl;
        return false;
    }

    g_ps2RecompiledFunctionTable[slot] = func;
    return true;
}

bool PS2Runtime::registerFunction(uint32_t address, RecompiledFunction func)
{
    uint32_t slot = 0u;
    if (generatedFunctionTableSlot(address, slot))
    {
        return replaceFunction(address, func);
    }

    m_registeredFunctions[address] = func;
    return true;
}

void PS2Runtime::registerFunctionRange(uint32_t begin, uint32_t end, RecompiledFunction func)
{
    m_registeredFunctionRanges.push_back({begin, end, func});
}

bool PS2Runtime::hasFunction(uint32_t address) const
{
    uint32_t slot = 0u;
    if ((generatedFunctionTableSlot(address, slot) && g_ps2RecompiledFunctionTable[slot] != nullptr) ||
        m_registeredFunctions.find(address) != m_registeredFunctions.end())
    {
        return true;
    }

    return std::any_of(m_registeredFunctionRanges.begin(), m_registeredFunctionRanges.end(),
                       [address](const RegisteredFunctionRange &range)
                       {
                           return address >= range.begin && address < range.end;
                       });
}

bool PS2Runtime::canInterpretGuestCode(uint32_t address) const
{
    return m_eeInterpreterEnabled.load(std::memory_order_relaxed) && eeInterpreterRangeAllows(address) &&
           !m_memory.isCodeAddress(address);
}

bool PS2Runtime::canRunGuestCode(uint32_t address) const
{
    return hasFunction(address) || canInterpretGuestCode(address);
}

void PS2Runtime::setEeInterpreterEnabled(bool enabled) noexcept
{
    m_eeInterpreterEnabled.store(enabled, std::memory_order_relaxed);
}

void PS2Runtime::clearGuestUnwind() noexcept
{
    guestUnwindRequested = false;
}

const char *describeGuestBranchKind(PS2Runtime::GuestBranchKind kind)
{
    switch (kind)
    {
    case PS2Runtime::GuestBranchKind::DirectJump:
        return "DirectJump";
    case PS2Runtime::GuestBranchKind::DirectCall:
        return "DirectCall";
    case PS2Runtime::GuestBranchKind::IndirectJump:
        return "IndirectJump";
    case PS2Runtime::GuestBranchKind::IndirectCall:
        return "IndirectCall";
    case PS2Runtime::GuestBranchKind::Return:
        return "Return";
    default:
        return "Unknown";
    }
}

PS2Runtime::RecompiledFunction PS2Runtime::lookupFunction(uint32_t address)
{
    if (DisneyHang::enabled() && DisneyHang::bodyEnd != std::chrono::steady_clock::time_point{})
    {
        DisneyHang::schedulerNs.fetch_add(
            static_cast<unsigned long long>(std::chrono::duration_cast<std::chrono::nanoseconds>(
                std::chrono::steady_clock::now() - DisneyHang::bodyEnd).count()),
            std::memory_order_relaxed);
        DisneyHang::bodyEnd = {};
    }
    DisneyHang::dispatch(address);
    pushDispatchPc(address);

    uint32_t slot = 0u;
    if (generatedFunctionTableSlot(address, slot))
    {
        RecompiledFunction fn = g_ps2RecompiledFunctionTable[slot];
        if (fn != nullptr)
        {
            return fn;
        }
    }

    const auto registered = m_registeredFunctions.find(address);
    if (registered != m_registeredFunctions.end() && registered->second != nullptr)
    {
        return registered->second;
    }

    for (const auto &range : m_registeredFunctionRanges)
    {
        if (address >= range.begin && address < range.end && range.function != nullptr)
        {
            return range.function;
        }
    }

    // RAM the game built at run time has no recompiled function; the fallback
    // interpreter runs it instead of stopping the thread. Statically analysed
    // addresses stay on the missing-function path below on purpose: control
    // landing there means the target is wrong, not that code is missing.
    if (canInterpretGuestCode(address))
    {
        static bool announced = false;
        if (!announced)
        {
            announced = true;
            std::cerr << "[ee-interp] running guest code at 0x" << std::hex << address << std::dec
                      << " in the interpreter (no recompiled function)" << std::endl;
        }
        return &ps2InterpretGuestCode;
    }

    std::cerr << "Error: No recompiled function for guest PC 0x" << std::hex << address
              << " tableBase=0x" << g_ps2RecompiledFunctionTableBase
              << " tableEnd=0x" << g_ps2RecompiledFunctionTableEnd
              << " codeRegion=" << (m_memory.isCodeAddress(address) ? "yes" : "no")
              << " trace=" << formatDispatchHistory()
              << std::dec << std::endl;

    static RecompiledFunction missingFunction = [](uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
    {
        const uint32_t badPc = ctx->pc;
        runtime->reportMissingFunction(rdram,
                                       ctx,
                                       badPc,
                                       0u,
                                       PS2Runtime::GuestBranchKind::IndirectJump,
                                       "dispatch");
    };

    return missingFunction;
}

void PS2Runtime::setMissingFunctionPolicy(MissingFunctionPolicy policy)
{
    m_missingFunctionPolicy.store(static_cast<uint32_t>(policy), std::memory_order_release);
}

PS2Runtime::MissingFunctionPolicy PS2Runtime::missingFunctionPolicy() const
{
    return static_cast<MissingFunctionPolicy>(m_missingFunctionPolicy.load(std::memory_order_acquire));
}

void PS2Runtime::resetMissingFunctionReportOnce()
{
    m_missingFunctionReported.store(false, std::memory_order_release);
}

void PS2Runtime::reportMissingFunction(uint8_t *rdram,
                                       R5900Context *ctx,
                                       uint32_t targetPc,
                                       uint32_t sourcePc,
                                       GuestBranchKind kind,
                                       const char *debugName)
{
    const MissingFunctionPolicy policy = missingFunctionPolicy();
    const bool firstReport = !m_missingFunctionReported.exchange(true, std::memory_order_acq_rel);

    const uint32_t pc = ctx->pc;
    const uint32_t ra = static_cast<uint32_t>(_mm_extract_epi32(ctx->r[31], 0));
    const uint32_t sp = static_cast<uint32_t>(_mm_extract_epi32(ctx->r[29], 0));
    const uint32_t gp = static_cast<uint32_t>(_mm_extract_epi32(ctx->r[28], 0));
    const uint32_t a0 = static_cast<uint32_t>(_mm_extract_epi32(ctx->r[4], 0));
    const uint32_t a1 = static_cast<uint32_t>(_mm_extract_epi32(ctx->r[5], 0));
    const uint32_t a2 = static_cast<uint32_t>(_mm_extract_epi32(ctx->r[6], 0));
    const uint32_t a3 = static_cast<uint32_t>(_mm_extract_epi32(ctx->r[7], 0));
    const uint32_t s0 = static_cast<uint32_t>(_mm_extract_epi32(ctx->r[16], 0));
    const uint32_t s1 = static_cast<uint32_t>(_mm_extract_epi32(ctx->r[17], 0));
    const uint32_t v0 = static_cast<uint32_t>(_mm_extract_epi32(ctx->r[2], 0));
    const uint32_t v1 = static_cast<uint32_t>(_mm_extract_epi32(ctx->r[3], 0));

    auto readGuestU32At = [rdram](uint32_t addr, uint32_t &out) -> bool
    {
        // TODO this !rdram exist only because of test fix those test later
        if (!rdram || addr > PS2_RAM_SIZE - sizeof(uint32_t))
        {
            out = 0u;
            return false;
        }

        std::memcpy(&out, rdram + addr, sizeof(uint32_t));
        return true;
    };

    auto readGuestU32Offset = [&readGuestU32At](uint32_t base, uint32_t offset, uint32_t &out) -> bool
    {
        if (base > PS2_RAM_SIZE - sizeof(uint32_t) || offset > PS2_RAM_SIZE - sizeof(uint32_t) - base)
        {
            out = 0u;
            return false;
        }

        return readGuestU32At(base + offset, out);
    };

    uint32_t a0Word0 = 0u;
    uint32_t a0Word4 = 0u;
    uint32_t a0Word8 = 0u;
    uint32_t a0WordC = 0u;
    const bool a0Readable =
        readGuestU32Offset(a0, 0x00u, a0Word0) &&
        readGuestU32Offset(a0, 0x04u, a0Word4) &&
        readGuestU32Offset(a0, 0x08u, a0Word8) &&
        readGuestU32Offset(a0, 0x0cu, a0WordC);

    uint32_t s0Word0 = 0u;
    uint32_t s0Word4 = 0u;
    uint32_t s0Word8 = 0u;
    uint32_t s0WordC = 0u;
    const bool s0Readable =
        readGuestU32Offset(s0, 0x00u, s0Word0) &&
        readGuestU32Offset(s0, 0x04u, s0Word4) &&
        readGuestU32Offset(s0, 0x08u, s0Word8) &&
        readGuestU32Offset(s0, 0x0cu, s0WordC);

    uint32_t recordWord0 = 0u;
    uint32_t recordWord4 = 0u;
    uint32_t recordWord8 = 0u;
    uint32_t recordWordC = 0u;
    const bool recordReadable =
        s0Readable && s0Word4 != 0u &&
        readGuestU32Offset(s0Word4, 0x00u, recordWord0) &&
        readGuestU32Offset(s0Word4, 0x04u, recordWord4) &&
        readGuestU32Offset(s0Word4, 0x08u, recordWord8) &&
        readGuestU32Offset(s0Word4, 0x0cu, recordWordC);

    uint32_t vtableSlot0 = 0u;
    uint32_t vtableSlot4 = 0u;
    uint32_t vtableSlot8 = 0u;
    uint32_t vtableSlotC = 0u;
    const bool vtableReadable =
        a0Readable && a0Word0 != 0u &&
        readGuestU32Offset(a0Word0, 0x00u, vtableSlot0) &&
        readGuestU32Offset(a0Word0, 0x04u, vtableSlot4) &&
        readGuestU32Offset(a0Word0, 0x08u, vtableSlot8) &&
        readGuestU32Offset(a0Word0, 0x0cu, vtableSlotC);

    if (firstReport)
    {
        std::ostringstream oss;
        oss << "[guest-branch:missing-target] kind=" << describeGuestBranchKind(kind)
            << " op=" << (debugName ? debugName : "<unknown>")
            << " source=0x" << std::hex << sourcePc
            << " target=0x" << targetPc
            << " pc=0x" << pc
            << " ra=0x" << ra
            << " sp=0x" << sp
            << " gp=0x" << gp
            << " a0=0x" << a0
            << " a1=0x" << a1
            << " a2=0x" << a2
            << " a3=0x" << a3
            << " s0=0x" << s0
            << " s1=0x" << s1
            << " v0=0x" << v0
            << " v1=0x" << v1
            << " a0Readable=" << (a0Readable ? "yes" : "no")
            << " a0[0]=0x" << a0Word0
            << " a0[4]=0x" << a0Word4
            << " a0[8]=0x" << a0Word8
            << " a0[c]=0x" << a0WordC
            << " s0Readable=" << (s0Readable ? "yes" : "no")
            << " s0[0]=0x" << s0Word0
            << " s0[4]=0x" << s0Word4
            << " s0[8]=0x" << s0Word8
            << " s0[c]=0x" << s0WordC
            << " recordReadable=" << (recordReadable ? "yes" : "no")
            << " record[0]=0x" << recordWord0
            << " record[4]=0x" << recordWord4
            << " record[8]=0x" << recordWord8
            << " record[c]=0x" << recordWordC
            << " vtableReadable=" << (vtableReadable ? "yes" : "no")
            << " vtbl[0]=0x" << vtableSlot0
            << " vtbl[4]=0x" << vtableSlot4
            << " vtbl[8]=0x" << vtableSlot8
            << " vtbl[c]=0x" << vtableSlotC
            << " codeRegion=" << (m_memory.isCodeAddress(targetPc) ? "yes" : "no")
            << " policy=" << static_cast<uint32_t>(policy)
            << " trace=" << formatDispatchHistory()
            << std::dec;

        static std::mutex s_missingFunctionLogMutex;
        {
            std::lock_guard<std::mutex> lock(s_missingFunctionLogMutex);
            std::cerr << oss.str() << std::endl;
        }
    }

    if (firstReport && policy == MissingFunctionPolicy::BreakOnce)
    {
#if defined(_MSC_VER)
        __debugbreak();
#endif // TODO others breakpoints
    }

    if (ctx)
    {
        ctx->pc = targetPc;
    }

    if (policy == MissingFunctionPolicy::Stop)
    {
        reportFatalError();
    }
}

// Experiment 1 around one guest call. Kept out of dispatchGuestBranch: with the experiment off the hot path
// used to zero all of these buffers on every call.
static void runMacroExperimentCall(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime,
                                   PS2Runtime::RecompiledFunction targetFn, uint32_t targetPc)
{
    float expQIn = 0.0f;
    float expIn[5][4]{};
    float expOut[5][4]{};
    uint32_t expInPtr = 0u, expOutPtr = 0u;
    uint8_t expMemIn[16]{}, expMemOut[16]{};
    bool expMemInValid = false, expMemOutValid = false;
    uint32_t expRa = 0u;
    {
        expRa = GPR_U32(ctx, 31);
        expQIn = ctx->vu0_q;
        for (int reg = 0; reg < 5; ++reg)
            _mm_storeu_ps(expIn[reg], ctx->vu0_vf[4 + reg]);
        if (targetPc == 0x2D2B90u)
        {
            expInPtr = GPR_U32(ctx, 5) & 0x1FFFFFFFu;
            if (expInPtr + 16u <= 0x2000000u)
            {
                std::memcpy(expMemIn, rdram + expInPtr, 16u);
                expMemInValid = true;
            }
        }
    }
    targetFn(rdram, ctx, runtime);


    {
        for (int reg = 0; reg < 5; ++reg)
            _mm_storeu_ps(expOut[reg], ctx->vu0_vf[4 + reg]);
        if (targetPc == 0x2D2B90u)
        {
            expOutPtr = GPR_U32(ctx, 4) & 0x1FFFFFFFu;
            if (expOutPtr + 16u <= 0x2000000u)
            {
                std::memcpy(expMemOut, rdram + expOutPtr, 16u);
                expMemOutValid = true;
            }
        }
        Ps2Exp::registerFlush();
        Ps2Exp::logMacro(targetPc, expRa, expInPtr, expOutPtr,
                         expMemInValid ? expMemIn : nullptr, expMemOutValid ? expMemOut : nullptr,
                         expQIn, expIn[0], expIn[1], expIn[2], expIn[3], expIn[4],
                         ctx->vu0_q, expOut[0], expOut[1], expOut[2], expOut[3], expOut[4]);
    }
}

bool PS2Runtime::dispatchGuestBranch(uint8_t *rdram,
                                     R5900Context *ctx,
                                     uint32_t targetPc,
                                     uint32_t sourcePc,
                                     uint32_t fallthroughPc,
                                     GuestBranchKind kind,
                                     const char *debugName)
{
    ctx->pc = targetPc;
    const bool isCall = (kind == GuestBranchKind::DirectCall || kind == GuestBranchKind::IndirectCall);

    // Returning false makes the generated caller return too, and so on up to the
    // EE scheduler, which dispatches ctx->pc. Remember that an unwind is running:
    // an enclosing call must keep unwinding even if ctx->pc happens to equal its
    // own callee's entry (recursion), instead of taking that for a normal return.
    auto unwindToScheduler = []()
    {
        guestUnwindRequested = true;
        return false;
    };

    // Every inter-function transfer is also a deterministic EE safe point.
    // Backward edges inside generated functions use eeCheckpointDue(), while
    // this charge bounds straight-line call chains that have no local loop.
    if (m_eeScheduler && eeCheckpointDue(EeScheduler::kGuestDispatchCycles))
    {
        static unsigned yieldReports = 0u;
        if ((disney::diagnostic_flags::portDiagnostics() || disney::diagnostic_flags::traceVu()) &&
            yieldReports < 24u)
        {
            ++yieldReports;
            std::fprintf(stderr, "[dispatch-yield] src=%08x target=%08x kind=%s ra=%08x sp=%08x\n",
                         sourcePc, targetPc, describeGuestBranchKind(kind),
                         GPR_U32(ctx, 31), GPR_U32(ctx, 29));
        }
        return unwindToScheduler();
    }

    if (!isCall)
    {
        if (!canRunGuestCode(targetPc))
        {
            reportMissingFunction(rdram, ctx, targetPc, sourcePc, kind, debugName);
        }

        ctx->pc = targetPc;
        return unwindToScheduler();
    }

    // Almost every call lands on a recompiled function: one table read both proves the
    // target can run and finds it. Diagnostic sessions keep the full lookup for its timers.
    RecompiledFunction targetFn = nullptr;
    uint32_t slot = 0u;
    if (!DisneyHang::enabled() && generatedFunctionTableSlot(targetPc, slot))
    {
        targetFn = g_ps2RecompiledFunctionTable[slot];
    }

    if (targetFn == nullptr && !canRunGuestCode(targetPc))
    {
        reportMissingFunction(rdram, ctx, targetPc, sourcePc, kind, debugName);

        const MissingFunctionPolicy policy = missingFunctionPolicy();

        if (policy == MissingFunctionPolicy::SkipCallDebug && isCall)
        {
            ctx->pc = fallthroughPc;
            return true;
        }

        if (policy == MissingFunctionPolicy::ContinueToTarget)
        {
            ctx->pc = targetPc;
            // if you need the app to keep open to open debug pannel change this to false
            return unwindToScheduler();
        }

        return unwindToScheduler();
    }

    if (targetFn != nullptr)
    {
        DisneyHang::dispatch(targetPc); // frame flip counter
        pushDispatchPc(targetPc);
    }
    else
    {
        targetFn = lookupFunction(targetPc);
    }
    const uint32_t entryPc = ctx->pc;

    // Experiment 1: the two macro-mode helpers that own the only VSQRT/VDIV instructions in the recompiled
    // EE code are snapshotted by runMacroExperimentCall. Execution is untouched; values go to CSV.
    const bool expMacro = (targetPc == 0x2D2B90u || targetPc == 0x2D2E20u) &&
                          Ps2Exp::on(Ps2Exp::kMacro);

    // Guest calls are resumable. Bound native recursion before invoking another
    // translated function, leaving PC at the target for the EE dispatcher.
    static thread_local unsigned guestCallDepth = 0u;
    if (guestCallDepth >= 64u)
    {
        return unwindToScheduler();
    }
    struct GuestCallDepthGuard
    {
        unsigned &depth;
        explicit GuestCallDepthGuard(unsigned &value) : depth(value) { ++depth; }
        ~GuestCallDepthGuard() { --depth; }
    } depthGuard(guestCallDepth);
    if (expMacro)
    {
        runMacroExperimentCall(rdram, ctx, this, targetFn, targetPc);
    }
    else
    {
        targetFn(rdram, ctx, this);
    }

    if (isStopRequested() || ctx->pc == 0u)
    {
        static unsigned pcZeroReports = 0u;
        if ((disney::diagnostic_flags::portDiagnostics() || disney::diagnostic_flags::traceVu()) &&
            pcZeroReports < 24u)
        {
            ++pcZeroReports;
            std::fprintf(stderr,
                         "[dispatch-pc0] src=%08x target=%08x kind=%s stop=%d ra=%08x sp=%08x v0=%08x a0=%08x\n",
                         sourcePc, targetPc, describeGuestBranchKind(kind), isStopRequested() ? 1 : 0,
                         GPR_U32(ctx, 31), GPR_U32(ctx, 29), GPR_U32(ctx, 2), GPR_U32(ctx, 4));
        }
        return unwindToScheduler();
    }

    // A cooperative checkpoint can yield at the callee's entry address.
    // Generated returns and host bridges set PC explicitly; equal PC is not a return.
    if (ctx->pc == entryPc)
    {
        return unwindToScheduler();
    }

    if (ctx->pc != fallthroughPc)
    {
        return unwindToScheduler();
    }
    return true;
}

void PS2Runtime::SignalException(R5900Context *ctx, PS2Exception exception)
{
    if (exception == EXCEPTION_INTEGER_OVERFLOW)
    {
        HandleIntegerOverflow(ctx);
        return;
    }

    raiseCop0Exception(ctx, static_cast<uint32_t>(exception),
                       exception == EXCEPTION_TLB_REFILL);
}

void PS2Runtime::executeVU0Microprogram(uint8_t *rdram, R5900Context *ctx, uint32_t address)
{
    (void)rdram;

    uint8_t *const vu0Code = m_memory.getVU0Code();
    uint8_t *const vu0Data = m_memory.getVU0Data();
    const uint32_t startPC = address & ~0x7u;

    if (!vu0Code || !vu0Data || startPC + 8u > PS2_VU0_CODE_SIZE)
    {
        seedVu0IdleSuccess(ctx);
        return;
    }

    // Capture collision inputs/results; the optional memory dump compares VU0 data with RDRAM.
    const bool expCollision = Ps2Exp::on(Ps2Exp::kCollision) && startPC == 0x7E8u;
    const bool expBudget = Ps2Exp::on(Ps2Exp::kBudget);
    Ps2Exp::CollisionRow collisionRow;
    if (expCollision)
    {
        collisionRow.ra = GPR_U32(ctx, 31);
        collisionRow.a0 = GPR_U32(ctx, 4);
        collisionRow.a1 = GPR_U32(ctx, 5);
        _mm_storeu_ps(collisionRow.vf4, ctx->vu0_vf[4]);
        _mm_storeu_ps(collisionRow.vf5, ctx->vu0_vf[5]);
        _mm_storeu_ps(collisionRow.vf6, ctx->vu0_vf[6]);
        _mm_storeu_ps(collisionRow.vf7, ctx->vu0_vf[7]);
        _mm_storeu_ps(collisionRow.vf8, ctx->vu0_vf[8]);
        for (uint32_t i = 0; i < 16u; ++i)
            collisionRow.vi[i] = ctx->vi[i];
    }
    if (Ps2Exp::on(Ps2Exp::kVlqi))
    {
        static bool dumped = false;
        if (!dumped)
        {
            dumped = true;
            char path[1024];
            std::snprintf(path, sizeof(path), "%s/exp4-vu0mem-vs-rdram.bin", Ps2Exp::outputDir());
            if (std::FILE *file = std::fopen(path, "wb"))
            {
                const uint32_t header[2] = {PS2_VU0_DATA_SIZE, 0x2000000u};
                std::fwrite(header, sizeof(header), 1, file);
                std::fwrite(vu0Data, 1, PS2_VU0_DATA_SIZE, file);
                std::fwrite(rdram, 1, PS2_VU0_DATA_SIZE, file);
                std::fclose(file);
                std::fprintf(stderr, "[exp4] dumped VU0 data memory vs RDRAM to %s\n", path);
            }
        }
    }

    const auto vu0Start = DisneyHang::enabled() ? std::chrono::steady_clock::now()
                                                : std::chrono::steady_clock::time_point{};
    m_vu0.reset();
    copyVu0ContextToState(ctx, m_vu0.state());
    // VCALLMS freezes the EE until the microprogram reaches its own terminator, so a slice that runs out of
    // cycles is resumed where it stopped instead of being handed back to the guest as a finished program. The
    // ceiling below only bounds a microprogram that cannot terminate; reaching it is reported, not truncated in
    // silence.
    const uint32_t sliceCycles = m_vu0SliceCycles;
    uint32_t vu0Slices = 1u;
    m_vu0.execute(vu0Code, PS2_VU0_CODE_SIZE,
                  vu0Data, PS2_VU0_DATA_SIZE,
                  m_gs, &m_memory,
                  startPC, 0u, ctx->vu0_itop, sliceCycles);
    uint64_t lastCycle = m_vu0.state().cycles;
    uint32_t lastPc = m_vu0.state().pc;
    while (!m_vu0.diagLastProgramEnded() && lastCycle < kVu0RunawayCeilingCycles)
    {
        m_vu0.resume(vu0Code, PS2_VU0_CODE_SIZE,
                     vu0Data, PS2_VU0_DATA_SIZE,
                     m_gs, &m_memory, 0u, ctx->vu0_itop, sliceCycles);
        ++vu0Slices;
        // A slice that advanced neither cycles nor the program counter can never advance, so looping again
        // would spin inside the EE thread forever.
        if (m_vu0.state().cycles <= lastCycle && m_vu0.state().pc == lastPc)
            break;
        lastCycle = m_vu0.state().cycles;
        lastPc = m_vu0.state().pc;
    }
    if (!m_vu0.diagLastProgramEnded())
        reportVu0Runaway(startPC, m_vu0.state().cycles, vu0Slices);
    // m_cycle accumulates across the slices of this entry (reset() zeroes it), so it is the total the
    // microprogram cost the guest.
    const uint32_t vu0Cycles = static_cast<uint32_t>(m_vu0.state().cycles);
    noteVu0Entry(vu0Cycles, vu0Slices);
    copyVu0StateToContext(m_vu0.state(), ctx);

    if (expCollision)
    {
        collisionRow.hit = static_cast<int16_t>(m_vu0.state().vi[2]);
        collisionRow.t = m_vu0.state().vf[17][0];
        collisionRow.q = m_vu0.state().q;
        collisionRow.cycles = vu0Cycles;
        collisionRow.ended = m_vu0.diagLastProgramEnded();
        collisionRow.budgetHit = m_vu0.diagLastBudgetHit();
        Ps2Exp::registerFlush();
        Ps2Exp::logCollision(collisionRow);
    }
    if (expBudget)
    {
        Ps2Exp::BudgetRow row;
        row.unit = "VU0";
        row.entryPc = startPC;
        // reset() zeroes the accumulated cycle counter, so every slice of this entry starts at cycle 0 and
        // cyclesUsed is the whole entry, not only its last slice. budgetHit now means the entry never terminated.
        row.startCycle = 0u;
        row.cyclesUsed = vu0Cycles;
        row.ended = m_vu0.diagLastProgramEnded();
        row.budgetHit = m_vu0.diagLastBudgetHit();
        row.ebit = m_vu0.state().ebit;
        row.stoppedByD = m_vu0.state().stoppedByD;
        row.stoppedByT = m_vu0.state().stoppedByT;
        row.vu0Tpc = ctx->vu0_tpc;
        Ps2Exp::registerFlush();
        Ps2Exp::logBudget(row);
        Ps2Exp::logRun("VU0", startPC, row.startCycle, row.cyclesUsed, row.ended, row.budgetHit);
    }
    if (DisneyHang::enabled())
    {
        DisneyHang::vu0Timing(std::chrono::steady_clock::now() - vu0Start);
    }
}

void PS2Runtime::vu0StartMicroProgram(uint8_t *rdram, R5900Context *ctx, uint32_t address)
{
    // VCALLMS and VCALLMSR both route here.
    executeVU0Microprogram(rdram, ctx, address);
}

void PS2Runtime::handleSyscall(uint8_t *rdram, R5900Context *ctx)
{
    handleSyscall(rdram, ctx, 0);
}

void PS2Runtime::handleSyscall(uint8_t *rdram, R5900Context *ctx, uint32_t encodedSyscallId)
{
    if (ctx->in_delay_slot)
    {
        throw std::runtime_error("Attempted to execute a syscall inside a branch delay slot! "
                                 "This breaks the atomic basic block model and is structurally unsupported by the emulator.");
    }

    const uint32_t syscallId = (encodedSyscallId != 0u)
                                   ? encodedSyscallId
                                   : getRegU32(ctx, 3); // $v1 / $3 is the EE kernel syscall number

    if (ps2_syscalls::dispatchNumericSyscall(syscallId, rdram, ctx, this))
    {
        return;
    }

    // God help you
    ps2_syscalls::TODO(rdram, ctx, this, encodedSyscallId);
}

void PS2Runtime::handleBreak(uint8_t *rdram, R5900Context *ctx)
{
    raiseCop0Exception(ctx, EXCEPTION_BREAKPOINT);
}

void PS2Runtime::drainCompletedDmacHandlers(uint8_t *rdram)
{
    for (uint32_t cause : m_memory.consumeCompletedDmacCauses())
    {
        ps2_syscalls::dispatchDmacHandlersForCause(rdram, this, cause);
    }
}

void PS2Runtime::handleTrap(uint8_t *rdram, R5900Context *ctx)
{
    raiseCop0Exception(ctx, EXCEPTION_TRAP);
}

void PS2Runtime::handleTLBR(uint8_t *rdram, R5900Context *ctx)
{
    uint32_t vpn = 0;
    uint32_t pfn = 0;
    uint32_t mask = 0;
    bool valid = false;

    const uint32_t index = ctx->cop0_index & 0x3Fu;
    if (!m_memory.tlbRead(index, vpn, pfn, mask, valid))
    {
        raiseCop0Exception(ctx, EXCEPTION_RESERVED_INSTRUCTION);
        return;
    }

    // Preserve low ASID bits in EntryHi.
    ctx->cop0_entryhi = (ctx->cop0_entryhi & 0x00000FFFu) | (vpn & 0xFFFFF000u);
    ctx->cop0_entrylo0 = (ctx->cop0_entrylo0 & ~0x03FFFFC2u) |
                         ((pfn & 0x000FFFFFu) << 6) |
                         (valid ? 0x2u : 0u);
    ctx->cop0_pagemask = mask & 0x01FFE000u;
}

void PS2Runtime::handleTLBWI(uint8_t *rdram, R5900Context *ctx)
{
    const uint32_t index = ctx->cop0_index & 0x3Fu;
    const uint32_t vpn = ctx->cop0_entryhi & 0xFFFFF000u;
    const uint32_t pfn = (ctx->cop0_entrylo0 >> 6) & 0x000FFFFFu;
    const uint32_t mask = ctx->cop0_pagemask & 0x01FFE000u;
    const bool valid = (ctx->cop0_entrylo0 & 0x2u) != 0u;

    if (!m_memory.tlbWrite(index, vpn, pfn, mask, valid))
    {
        raiseCop0Exception(ctx, EXCEPTION_RESERVED_INSTRUCTION);
    }
}

void PS2Runtime::handleTLBWR(uint8_t *rdram, R5900Context *ctx)
{
    const uint32_t entryCount = static_cast<uint32_t>(m_memory.tlbEntryCount());
    if (entryCount == 0)
    {
        raiseCop0Exception(ctx, EXCEPTION_RESERVED_INSTRUCTION);
        return;
    }

    const uint32_t wired = std::min(ctx->cop0_wired, entryCount - 1);
    uint32_t random = ctx->cop0_random % entryCount;
    if (random < wired)
    {
        random = wired;
    }

    const uint32_t vpn = ctx->cop0_entryhi & 0xFFFFF000u;
    const uint32_t pfn = (ctx->cop0_entrylo0 >> 6) & 0x000FFFFFu;
    const uint32_t mask = ctx->cop0_pagemask & 0x01FFE000u;
    const bool valid = (ctx->cop0_entrylo0 & 0x2u) != 0u;

    if (!m_memory.tlbWrite(random, vpn, pfn, mask, valid))
    {
        raiseCop0Exception(ctx, EXCEPTION_RESERVED_INSTRUCTION);
        return;
    }

    // Keep COP0 bookkeeping in sync with the selected slot.
    ctx->cop0_index = (ctx->cop0_index & ~0x3Fu) | (random & 0x3Fu);
    ctx->cop0_random = (random <= wired) ? (entryCount - 1) : (random - 1);
}

void PS2Runtime::handleTLBP(uint8_t *rdram, R5900Context *ctx)
{
    const int32_t index = m_memory.tlbProbe(ctx->cop0_entryhi & 0xFFFFF000u);
    if (index >= 0)
    {
        ctx->cop0_index = (ctx->cop0_index & ~0x8000003Fu) |
                          (static_cast<uint32_t>(index) & 0x3Fu);
    }
    else
    {
        // MIPS sets probe failure bit (P) in Index[31].
        ctx->cop0_index |= 0x80000000u;
    }
}

void PS2Runtime::clearLLBit(R5900Context *ctx)
{
    // LL/SC reservation is tracked separately from COP0 Status.
    ctx->llbit = 0;
    ctx->lladdr = 0;
}

uint32_t PS2Runtime::alignGuestHeapValue(uint32_t value, uint32_t alignment)
{
    if (alignment == 0)
    {
        return value;
    }

    const uint32_t mask = alignment - 1u;
    if (value > (std::numeric_limits<uint32_t>::max() - mask))
    {
        return std::numeric_limits<uint32_t>::max();
    }
    return (value + mask) & ~mask;
}

bool PS2Runtime::isGuestHeapAlignmentValid(uint32_t alignment)
{
    return alignment != 0u && (alignment & (alignment - 1u)) == 0u;
}

uint32_t PS2Runtime::normalizeGuestHeapAlignment(uint32_t alignment)
{
    if (!isGuestHeapAlignmentValid(alignment))
    {
        return kGuestHeapDefaultAlignment;
    }
    return std::max(alignment, kGuestHeapDefaultAlignment);
}

uint32_t PS2Runtime::clampGuestHeapBase(uint32_t guestBase) const
{
    uint32_t normalized = guestBase;
    if (normalized >= PS2_RAM_SIZE)
    {
        normalized &= PS2_RAM_MASK;
    }
    const uint32_t hardLimit = std::min(kGuestHeapHardLimit, PS2_RAM_SIZE);
    return std::min(normalized, hardLimit);
}

uint32_t PS2Runtime::clampGuestHeapLimit(uint32_t guestLimit) const
{
    const uint32_t hardLimit = std::min(kGuestHeapHardLimit, PS2_RAM_SIZE);
    if (guestLimit == 0u || guestLimit > hardLimit)
    {
        return hardLimit;
    }
    return guestLimit;
}

void PS2Runtime::resetGuestHeapLocked(uint32_t guestBase, uint32_t guestLimit)
{
    uint32_t base = alignGuestHeapValue(clampGuestHeapBase(guestBase), kGuestHeapDefaultAlignment);
    uint32_t limit = clampGuestHeapLimit(guestLimit);
    if (base == 0u)
    {
        const uint32_t fallbackBase = (m_guestHeapSuggestedBase != 0u) ? m_guestHeapSuggestedBase : kGuestHeapDefaultBase;
        base = alignGuestHeapValue(clampGuestHeapBase(fallbackBase), kGuestHeapDefaultAlignment);
    }

    if (limit <= base)
    {
        base = alignGuestHeapValue(clampGuestHeapBase(m_guestHeapSuggestedBase), kGuestHeapDefaultAlignment);
        limit = clampGuestHeapLimit(0u);
    }

    if (limit <= base)
    {
        base = 0u;
        limit = 0u;
    }

    m_guestHeapBlocks.clear();
    if (limit > base)
    {
        m_guestHeapBlocks.push_back({base, limit - base, true});
    }

    m_guestHeapBase = base;
    m_guestHeapEnd = base;
    m_guestHeapLimit = limit;
    m_guestHeapConfigured = true;
}

void PS2Runtime::ensureGuestHeapInitializedLocked()
{
    if (m_guestHeapConfigured)
    {
        return;
    }

    const uint32_t suggested = (m_guestHeapSuggestedBase == 0u) ? kGuestHeapDefaultBase : m_guestHeapSuggestedBase;
    resetGuestHeapLocked(suggested, clampGuestHeapLimit(0u));
}

int32_t PS2Runtime::findGuestHeapBlockIndexLocked(uint32_t guestAddr) const
{
    const uint32_t normalizedAddr = guestAddr & PS2_RAM_MASK;
    for (size_t i = 0; i < m_guestHeapBlocks.size(); ++i)
    {
        const GuestHeapBlock &block = m_guestHeapBlocks[i];
        if (!block.free && block.addr == normalizedAddr)
        {
            return static_cast<int32_t>(i);
        }
    }
    return -1;
}

uint32_t PS2Runtime::allocateGuestBlockLocked(uint32_t size, uint32_t alignment)
{
    if (size == 0u)
    {
        return 0u;
    }

    const uint32_t normalizedAlignment = normalizeGuestHeapAlignment(alignment);
    if (size > (std::numeric_limits<uint32_t>::max() - (kGuestHeapDefaultAlignment - 1u)))
    {
        return 0u;
    }

    const uint32_t allocSize = alignGuestHeapValue(size, kGuestHeapDefaultAlignment);
    if (allocSize == 0u)
    {
        return 0u;
    }

    for (size_t i = 0; i < m_guestHeapBlocks.size(); ++i)
    {
        const GuestHeapBlock block = m_guestHeapBlocks[i];
        if (!block.free)
        {
            continue;
        }

        const uint64_t blockStart = block.addr;
        const uint64_t blockEnd = blockStart + static_cast<uint64_t>(block.size);
        const uint32_t alignedAddr = alignGuestHeapValue(block.addr, normalizedAlignment);
        if (alignedAddr < block.addr)
        {
            continue;
        }

        const uint64_t alignedStart = alignedAddr;
        if (alignedStart > blockEnd)
        {
            continue;
        }

        const uint64_t allocEnd = alignedStart + static_cast<uint64_t>(allocSize);
        if (allocEnd > blockEnd)
        {
            continue;
        }

        const uint32_t prefixSize = static_cast<uint32_t>(alignedStart - blockStart);
        const uint32_t suffixSize = static_cast<uint32_t>(blockEnd - allocEnd);

        std::vector<GuestHeapBlock> replacement;
        replacement.reserve(3);
        if (prefixSize > 0u)
        {
            replacement.push_back({block.addr, prefixSize, true});
        }
        replacement.push_back({alignedAddr, allocSize, false});
        if (suffixSize > 0u)
        {
            replacement.push_back({static_cast<uint32_t>(allocEnd), suffixSize, true});
        }

        m_guestHeapBlocks.erase(m_guestHeapBlocks.begin() + static_cast<std::ptrdiff_t>(i));
        m_guestHeapBlocks.insert(m_guestHeapBlocks.begin() + static_cast<std::ptrdiff_t>(i),
                                 replacement.begin(),
                                 replacement.end());

        m_guestHeapEnd = std::max(m_guestHeapEnd, static_cast<uint32_t>(allocEnd));
        return alignedAddr;
    }

    return 0u;
}

void PS2Runtime::coalesceGuestHeapLocked()
{
    if (m_guestHeapBlocks.empty())
    {
        return;
    }

    size_t i = 1;
    while (i < m_guestHeapBlocks.size())
    {
        GuestHeapBlock &prev = m_guestHeapBlocks[i - 1];
        GuestHeapBlock &curr = m_guestHeapBlocks[i];
        const uint64_t prevEnd = static_cast<uint64_t>(prev.addr) + static_cast<uint64_t>(prev.size);
        if (prev.free && curr.free && prevEnd == curr.addr)
        {
            prev.size += curr.size;
            m_guestHeapBlocks.erase(m_guestHeapBlocks.begin() + static_cast<std::ptrdiff_t>(i));
            continue;
        }
        ++i;
    }
}

void PS2Runtime::freeGuestBlockLocked(uint32_t guestAddr)
{
    const int32_t index = findGuestHeapBlockIndexLocked(guestAddr);
    if (index < 0)
    {
        return;
    }

    m_guestHeapBlocks[static_cast<size_t>(index)].free = true;
    coalesceGuestHeapLocked();
}

void PS2Runtime::configureGuestHeap(uint32_t guestBase, uint32_t guestLimit)
{
    std::lock_guard<std::mutex> lock(m_guestHeapMutex);
    uint32_t normalizedBase = alignGuestHeapValue(clampGuestHeapBase(guestBase), kGuestHeapDefaultAlignment);
    if (normalizedBase == 0u)
    {
        normalizedBase = (m_guestHeapSuggestedBase != 0u) ? m_guestHeapSuggestedBase : kGuestHeapDefaultBase;
    }
    m_guestHeapSuggestedBase = normalizedBase;
    resetGuestHeapLocked(normalizedBase, guestLimit);
}

uint32_t PS2Runtime::guestMalloc(uint32_t size, uint32_t alignment)
{
    std::lock_guard<std::mutex> lock(m_guestHeapMutex);
    ensureGuestHeapInitializedLocked();
    return allocateGuestBlockLocked(size, alignment);
}

uint32_t PS2Runtime::guestCalloc(uint32_t count, uint32_t size, uint32_t alignment)
{
    if (count == 0u || size == 0u)
    {
        return 0u;
    }
    if (count > (std::numeric_limits<uint32_t>::max() / size))
    {
        return 0u;
    }

    const uint32_t totalSize = count * size;
    const uint32_t guestAddr = guestMalloc(totalSize, alignment);
    if (guestAddr != 0u)
    {
        uint8_t *rdram = m_memory.getRDRAM();
        if (rdram)
        {
            uint32_t physAddr = guestAddr & PS2_RAM_MASK;
            if (physAddr + totalSize <= PS2_RAM_SIZE)
                std::memset(rdram + physAddr, 0, totalSize);
        }
    }

    return guestAddr;
}

uint32_t PS2Runtime::guestRealloc(uint32_t guestAddr, uint32_t newSize, uint32_t alignment)
{
    if (guestAddr == 0u)
    {
        return guestMalloc(newSize, alignment);
    }
    if (newSize == 0u)
    {
        guestFree(guestAddr);
        return 0u;
    }

    if (newSize > (std::numeric_limits<uint32_t>::max() - (kGuestHeapDefaultAlignment - 1u)))
    {
        return 0u;
    }

    const uint32_t normalizedAlignment = normalizeGuestHeapAlignment(alignment);
    const uint32_t requestedSize = alignGuestHeapValue(newSize, kGuestHeapDefaultAlignment);

    std::lock_guard<std::mutex> lock(m_guestHeapMutex);
    ensureGuestHeapInitializedLocked();

    const int32_t index = findGuestHeapBlockIndexLocked(guestAddr);
    if (index < 0)
    {
        return 0u;
    }

    const size_t blockIndex = static_cast<size_t>(index);
    const uint32_t oldAddr = m_guestHeapBlocks[blockIndex].addr;
    const uint32_t oldSize = m_guestHeapBlocks[blockIndex].size;

    if (requestedSize <= oldSize)
    {
        if (requestedSize < oldSize)
        {
            const uint32_t tailAddr = oldAddr + requestedSize;
            const uint32_t tailSize = oldSize - requestedSize;
            m_guestHeapBlocks[blockIndex].size = requestedSize;
            m_guestHeapBlocks.insert(m_guestHeapBlocks.begin() + static_cast<std::ptrdiff_t>(blockIndex + 1u),
                                     GuestHeapBlock{tailAddr, tailSize, true});
            coalesceGuestHeapLocked();
        }
        return oldAddr;
    }

    if (blockIndex + 1u < m_guestHeapBlocks.size())
    {
        GuestHeapBlock &next = m_guestHeapBlocks[blockIndex + 1u];
        const uint64_t blockEnd = static_cast<uint64_t>(m_guestHeapBlocks[blockIndex].addr) +
                                  static_cast<uint64_t>(m_guestHeapBlocks[blockIndex].size);
        if (next.free && blockEnd == next.addr)
        {
            const uint64_t combined = static_cast<uint64_t>(m_guestHeapBlocks[blockIndex].size) +
                                      static_cast<uint64_t>(next.size);
            if (combined >= requestedSize)
            {
                const uint32_t extraNeeded = requestedSize - m_guestHeapBlocks[blockIndex].size;
                m_guestHeapBlocks[blockIndex].size = requestedSize;
                if (next.size == extraNeeded)
                {
                    m_guestHeapBlocks.erase(m_guestHeapBlocks.begin() + static_cast<std::ptrdiff_t>(blockIndex + 1u));
                }
                else
                {
                    next.addr += extraNeeded;
                    next.size -= extraNeeded;
                }
                m_guestHeapEnd = std::max(m_guestHeapEnd, oldAddr + requestedSize);
                return oldAddr;
            }
        }
    }

    const uint32_t newAddr = allocateGuestBlockLocked(newSize, normalizedAlignment);
    if (newAddr == 0u)
    {
        return 0u;
    }

    uint8_t *rdram = m_memory.getRDRAM();
    if (rdram)
    {
        const uint32_t copyBytes = std::min(oldSize, newSize);
        uint32_t dstPhys = newAddr & PS2_RAM_MASK;
        uint32_t srcPhys = oldAddr & PS2_RAM_MASK;
        if (dstPhys + copyBytes <= PS2_RAM_SIZE && srcPhys + copyBytes <= PS2_RAM_SIZE)
            std::memmove(rdram + dstPhys, rdram + srcPhys, copyBytes);
    }

    freeGuestBlockLocked(oldAddr);
    return newAddr;
}

void PS2Runtime::guestFree(uint32_t guestAddr)
{
    if (guestAddr == 0u)
    {
        return;
    }

    std::lock_guard<std::mutex> lock(m_guestHeapMutex);
    ensureGuestHeapInitializedLocked();
    freeGuestBlockLocked(guestAddr);
}

uint32_t PS2Runtime::guestHeapBase() const
{
    std::lock_guard<std::mutex> lock(m_guestHeapMutex);
    return m_guestHeapConfigured ? m_guestHeapBase : m_guestHeapSuggestedBase;
}

uint32_t PS2Runtime::guestHeapEnd() const
{
    std::lock_guard<std::mutex> lock(m_guestHeapMutex);
    return m_guestHeapConfigured ? m_guestHeapEnd : m_guestHeapSuggestedBase;
}

uint32_t PS2Runtime::guestHeapLimit() const
{
    std::lock_guard<std::mutex> lock(m_guestHeapMutex);
    return m_guestHeapConfigured ? m_guestHeapLimit : m_guestHeapSuggestedBase;
}

uint32_t PS2Runtime::reserveAsyncCallbackStack(uint32_t size, uint32_t alignment)
{
    if (size == 0u)
    {
        return 0u;
    }

    const uint32_t normalizedAlignment = normalizeGuestHeapAlignment(alignment);
    const uint32_t allocSize = alignGuestHeapValue(size, kGuestHeapDefaultAlignment);
    if (allocSize == 0u)
    {
        return 0u;
    }

    std::lock_guard<std::mutex> lock(m_asyncCallbackStackMutex);
    uint32_t top = m_asyncCallbackStackTop;
    if (top > PS2_RAM_SIZE)
    {
        top = PS2_RAM_SIZE;
    }
    top &= ~(kGuestHeapDefaultAlignment - 1u);

    if (top <= allocSize)
    {
        return 0u;
    }

    uint32_t base = top - allocSize;
    base &= ~(normalizedAlignment - 1u);
    if (base < m_asyncCallbackStackFloor || base >= top)
    {
        return 0u;
    }

    m_asyncCallbackStackTop = base;
    return top - 0x10u;
}

uint8_t PS2Runtime::Load8(uint8_t *rdram, R5900Context *ctx, uint32_t vaddr)
{
    try
    {
        return m_memory.read8(vaddr);
    }
    catch (const std::exception &)
    {
        SignalException(ctx, EXCEPTION_ADDRESS_ERROR_LOAD);
        return 0;
    }
}

uint16_t PS2Runtime::Load16(uint8_t *rdram, R5900Context *ctx, uint32_t vaddr)
{
    try
    {
        return m_memory.read16(vaddr);
    }
    catch (const std::exception &)
    {
        SignalException(ctx, EXCEPTION_ADDRESS_ERROR_LOAD);
        return 0;
    }
}

uint32_t PS2Runtime::Load32(uint8_t *rdram, R5900Context *ctx, uint32_t vaddr)
{
    try
    {
        return m_memory.read32(vaddr);
    }
    catch (const std::exception &)
    {
        SignalException(ctx, EXCEPTION_ADDRESS_ERROR_LOAD);
        return 0;
    }
}

uint64_t PS2Runtime::Load64(uint8_t *rdram, R5900Context *ctx, uint32_t vaddr)
{
    try
    {
        return m_memory.read64(vaddr);
    }
    catch (const std::exception &)
    {
        SignalException(ctx, EXCEPTION_ADDRESS_ERROR_LOAD);
        return 0;
    }
}

__m128i PS2Runtime::Load128(uint8_t *rdram, R5900Context *ctx, uint32_t vaddr)
{
    try
    {
        return m_memory.read128(vaddr);
    }
    catch (const std::exception &)
    {
        SignalException(ctx, EXCEPTION_ADDRESS_ERROR_LOAD);
        return _mm_setzero_si128();
    }
}

void PS2Runtime::Store8(uint8_t *rdram, R5900Context *ctx, uint32_t vaddr, uint8_t value)
{
    ps2TraceGuestWrite(rdram, vaddr, 1u, value, 0u, "WRITE8", ctx);
    try
    {
        m_memory.write8(vaddr, value);
    }
    catch (const std::exception &)
    {
        SignalException(ctx, EXCEPTION_ADDRESS_ERROR_STORE);
    }
}

void PS2Runtime::Store16(uint8_t *rdram, R5900Context *ctx, uint32_t vaddr, uint16_t value)
{
    ps2TraceGuestWrite(rdram, vaddr, 2u, value, 0u, "WRITE16", ctx);
    try
    {
        m_memory.write16(vaddr, value);
    }
    catch (const std::exception &)
    {
        SignalException(ctx, EXCEPTION_ADDRESS_ERROR_STORE);
    }
}

void PS2Runtime::Store32(uint8_t *rdram, R5900Context *ctx, uint32_t vaddr, uint32_t value)
{
    ps2TraceGuestWrite(rdram, vaddr, 4u, value, 0u, "WRITE32", ctx);
    if ((vaddr==0x10009000u || vaddr==0x1000a000u || vaddr==0x10009030u || vaddr==0x1000a030u) && disney::diagnostic_flags::traceChain())
        std::fprintf(stderr,"[native-dma-write] pc=%08x address=%08x value=%08x\n",ctx->pc,vaddr,value);

    try
    {
        m_memory.write32(vaddr, value);
        drainCompletedDmacHandlers(rdram);
    }
    catch (const std::exception &)
    {
        SignalException(ctx, EXCEPTION_ADDRESS_ERROR_STORE);
    }
}

void PS2Runtime::Store64(uint8_t *rdram, R5900Context *ctx, uint32_t vaddr, uint64_t value)
{
    ps2TraceGuestWrite(rdram, vaddr, 8u, value, 0u, "WRITE64", ctx);
    try
    {
        m_memory.write64(vaddr, value);
    }
    catch (const std::exception &)
    {
        SignalException(ctx, EXCEPTION_ADDRESS_ERROR_STORE);
    }
}

void PS2Runtime::Store128(uint8_t *rdram, R5900Context *ctx, uint32_t vaddr, __m128i value)
{
    alignas(16) uint64_t _parts[2];
    _mm_storeu_si128(reinterpret_cast<__m128i *>(_parts), value);
    ps2TraceGuestWrite(rdram, vaddr, 16u, _parts[0], _parts[1], "WRITE128", ctx);
    try
    {
        m_memory.write128(vaddr, value);
    }
    catch (const std::exception &)
    {
        SignalException(ctx, EXCEPTION_ADDRESS_ERROR_STORE);
    }
}

void PS2Runtime::kickGifDmaChainFromMMIO(uint8_t *rdram,
                                         R5900Context *ctx,
                                         uint32_t dPcrValue,
                                         uint32_t dStatValue,
                                         uint32_t tadr,
                                         uint32_t chcr)
{
    constexpr uint32_t D_PCR = 0x1000E020u;
    constexpr uint32_t D_STAT = 0x1000E010u;
    constexpr uint32_t GIF_TADR = 0x1000A030u;
    constexpr uint32_t GIF_CHCR = 0x1000A000u;

    ps2TraceGuestWrite(rdram, D_PCR, 4u, dPcrValue, 0u, "WRITE32", ctx);
    m_memory.writeIORegister(D_PCR, dPcrValue);
    ps2TraceGuestWrite(rdram, D_STAT, 4u, dStatValue, 0u, "WRITE32", ctx);
    m_memory.writeIORegister(D_STAT, dStatValue);
    ps2TraceGuestWrite(rdram, GIF_TADR, 4u, tadr, 0u, "WRITE32", ctx);
    m_memory.writeIORegister(GIF_TADR, tadr);
    ps2TraceGuestWrite(rdram, GIF_CHCR, 4u, chcr, 0u, "WRITE32", ctx);
    DisneyHang::dmacChcr((chcr >> 2) & 0x3u, GIF_CHCR);
    if (m_memory.tryProcessNativeGifImageUploadChain(m_gs, tadr, chcr))
    {
        drainCompletedDmacHandlers(rdram);
        return;
    }
    if (m_memory.tryProcessNativeGifPackedChain(m_gs, tadr, chcr))
    {
        drainCompletedDmacHandlers(rdram);
        return;
    }
    m_memory.writeIORegister(GIF_CHCR, chcr);
    m_memory.processPendingTransfers();
    drainCompletedDmacHandlers(rdram);
}

void PS2Runtime::requestStop()
{
    m_stopRequested.store(true, std::memory_order_relaxed);
    if (m_eeScheduler)
    {
        m_eeScheduler->requestStop();
    }
}

bool PS2Runtime::isStopRequested() const
{
    return m_stopRequested.load(std::memory_order_relaxed);
}

void PS2Runtime::reportFatalError() noexcept
{
    ps2::runtime::fatalErrorState().store(true, std::memory_order_release);
    requestStop();
}

bool PS2Runtime::hadFatalError() const noexcept
{
    return ps2::runtime::fatalErrorState().load(std::memory_order_acquire);
}

EeScheduler &PS2Runtime::eeScheduler()
{
    return *m_eeScheduler;
}

const EeScheduler &PS2Runtime::eeScheduler() const
{
    return *m_eeScheduler;
}

void PS2Runtime::postEeEvent(EeEvent event)
{
    m_eeScheduler->postEvent(event);
}

bool PS2Runtime::eeCheckpointDue(uint32_t cycles) noexcept
{
    if (m_guestCriticalDepth != 0u)
    {
        if (m_eeScheduler)
        {
            m_eeScheduler->accountCycles(cycles);
        }
        return false;
    }
    // A due checkpoint makes the running function return to the scheduler, and
    // that unwind has to survive every generated frame still on the stack.
    if (!m_eeScheduler->checkpointDue(cycles))
    {
        return false;
    }
    guestUnwindRequested = true;
    return true;
}

void PS2Runtime::beginGuestCriticalSection()
{
    ++m_guestCriticalDepth;
}

void PS2Runtime::endGuestCriticalSection()
{
    --m_guestCriticalDepth;
}

namespace {

uint8_t *guestSnapshotSpan(uint8_t *rdram, uint32_t address, uint64_t bytes)
{
    if (rdram == nullptr)
    {
        return nullptr;
    }
    uint32_t offset = 0;
    bool scratch = false;
    if (!ps2ResolveGuestPointer(address, offset, scratch) || scratch)
    {
        return nullptr;
    }
    if (offset > PS2_RAM_SIZE || bytes > PS2_RAM_SIZE - offset)
    {
        return nullptr;
    }
    return rdram + offset;
}

void warnCandidateSnapshotFallback(const std::atomic<uint64_t> &misses, const char *reason,
                                   R5900Context *ctx, uint32_t candidateAddress,
                                   uint32_t source, uint32_t slots)
{
    // O contador e cumulativo e sem teto; apenas a linha de log e limitada por motivo, para o
    // budget nao ser consumido por um unico caminho e esconder os outros.
    if (misses.load(std::memory_order_relaxed) > 8u)
    {
        return;
    }
    std::cerr << "[collision-snapshot] " << reason << " pc=0x" << std::hex << ctx->pc
              << " sp=0x" << GPR_U32(ctx, 29) << " address=0x" << candidateAddress
              << " base=0x" << source << " slots=0x" << slots << std::dec << std::endl;
}

void bumpSnapshotPeak(std::atomic<uint64_t> &peak, uint64_t value)
{
    uint64_t current = peak.load(std::memory_order_relaxed);
    while (value > current && !peak.compare_exchange_weak(current, value, std::memory_order_relaxed))
    {
    }
}

} // namespace

void PS2Runtime::captureCollisionCandidates(R5900Context *,
                                            uint8_t *rdram,
                                            uint32_t source,
                                            uint32_t count,
                                            uint32_t frameStackPointer)
{
    // Invocation vector growth can relocate R5900Context; the guest frame SP is stable.
    auto frameIt = m_collisionCandidateFrames.find(frameStackPointer);
    size_t bufferIndex = 0u;
    if (frameIt == m_collisionCandidateFrames.end())
    {
        for (size_t i = 0u; i < m_collisionCandidateBuffers.size(); ++i)
        {
            if (!m_collisionCandidateBuffers[i].inUse)
            {
                bufferIndex = i;
                break;
            }
        }
        if (bufferIndex == 0u &&
            (m_collisionCandidateBuffers.empty() || m_collisionCandidateBuffers[0u].inUse))
        {
            bufferIndex = m_collisionCandidateBuffers.size();
            m_collisionCandidateBuffers.emplace_back();
            m_poolCandidateCounters.buffersAllocated.fetch_add(1u, std::memory_order_relaxed);
        }
        frameIt = m_collisionCandidateFrames.emplace(frameStackPointer, bufferIndex).first;
    }
    else
    {
        bufferIndex = frameIt->second;
    }
    bumpSnapshotPeak(m_poolCandidateCounters.framesPeak, m_collisionCandidateFrames.size());

    auto &buffer = m_collisionCandidateBuffers[bufferIndex];
    buffer.source = source;
    buffer.inUse = true;
    m_poolCandidateCounters.captures.fetch_add(1u, std::memory_order_relaxed);
    m_poolCandidateCounters.capturedEntries.fetch_add(count, std::memory_order_relaxed);
    uint8_t *span = guestSnapshotSpan(rdram, source, static_cast<uint64_t>(count) * sizeof(uint16_t));
    if (span == nullptr)
    {
        buffer.indices.clear();
        return;
    }
    buffer.indices.resize(count);
    std::memcpy(buffer.indices.data(), span, static_cast<size_t>(count) * sizeof(uint16_t));
}

uint16_t PS2Runtime::collisionCandidateAt(R5900Context *ctx, uint32_t byteOffset, uint8_t *rdram)
{
    const auto frameIt = m_collisionCandidateFrames.find(GPR_U32(ctx, 29));
    if (frameIt == m_collisionCandidateFrames.end())
    {
        m_poolCandidateCounters.frameMisses.fetch_add(1u, std::memory_order_relaxed);
        warnCandidateSnapshotFallback(m_poolCandidateCounters.frameMisses, "collision frame not captured",
                                      ctx, byteOffset, 0u, 0u);
        return 0u;
    }
    const auto &buffer = m_collisionCandidateBuffers[frameIt->second];
    const uint64_t index = byteOffset / sizeof(uint16_t);
    if (index < buffer.indices.size())
    {
        m_poolCandidateCounters.hits.fetch_add(1u, std::memory_order_relaxed);
        return buffer.indices[static_cast<size_t>(index)];
    }

    // The pool can be shorter than the loop bound; read the guest address the original load used.
    m_poolCandidateCounters.outsideMisses.fetch_add(1u, std::memory_order_relaxed);
    warnCandidateSnapshotFallback(m_poolCandidateCounters.outsideMisses, "collision index outside snapshot",
                                  ctx, buffer.source + byteOffset, buffer.source,
                                  static_cast<uint32_t>(buffer.indices.size()));
    uint8_t *live = guestSnapshotSpan(rdram, buffer.source + byteOffset, sizeof(uint16_t));
    uint16_t value = 0u;
    if (live != nullptr)
    {
        std::memcpy(&value, live, sizeof(value));
    }
    return value;
}

void PS2Runtime::releaseCollisionCandidates(R5900Context *ctx)
{
    const auto frameIt = m_collisionCandidateFrames.find(GPR_U32(ctx, 29));
    if (frameIt == m_collisionCandidateFrames.end())
    {
        return;
    }
    m_poolCandidateCounters.releases.fetch_add(1u, std::memory_order_relaxed);
    m_collisionCandidateBuffers[frameIt->second].inUse = false;
    m_collisionCandidateFrames.erase(frameIt);
}

bool PS2Runtime::hasCollisionCandidateFrame(uint32_t frameStackPointer) const
{
    return m_collisionCandidateFrames.find(frameStackPointer) != m_collisionCandidateFrames.end();
}

void PS2Runtime::captureSpatialCandidates(R5900Context *,
                                          uint8_t *rdram,
                                          uint32_t source,
                                          uint32_t entries,
                                          uint32_t frameStackPointer)
{
    // Invocation vector growth can relocate R5900Context; the guest frame SP is stable.
    auto frameIt = m_spatialCandidateFrames.find(frameStackPointer);
    size_t bufferIndex = 0u;
    if (frameIt == m_spatialCandidateFrames.end())
    {
        for (size_t i = 0u; i < m_spatialCandidateBuffers.size(); ++i)
        {
            if (!m_spatialCandidateBuffers[i].inUse)
            {
                bufferIndex = i;
                break;
            }
        }
        if (bufferIndex == 0u &&
            (m_spatialCandidateBuffers.empty() || m_spatialCandidateBuffers[0u].inUse))
        {
            bufferIndex = m_spatialCandidateBuffers.size();
            m_spatialCandidateBuffers.emplace_back();
            m_spatialCandidateCounters.buffersAllocated.fetch_add(1u, std::memory_order_relaxed);
        }
        frameIt = m_spatialCandidateFrames.emplace(frameStackPointer, bufferIndex).first;
    }
    else
    {
        bufferIndex = frameIt->second;
    }
    bumpSnapshotPeak(m_spatialCandidateCounters.framesPeak, m_spatialCandidateFrames.size());

    auto &buffer = m_spatialCandidateBuffers[bufferIndex];
    buffer.source = source;
    buffer.inUse = true;
    m_spatialCandidateCounters.captures.fetch_add(1u, std::memory_order_relaxed);
    m_spatialCandidateCounters.capturedEntries.fetch_add(entries, std::memory_order_relaxed);
    uint8_t *span = guestSnapshotSpan(rdram, source, static_cast<uint64_t>(entries) * sizeof(uint32_t));
    if (span == nullptr)
    {
        // Sem span valido o buffer fica vazio: as consultas caem no ramo "outside snapshot" e
        // leem o valor do hospedeiro em vez de reusar ponteiros da captura anterior.
        buffer.pointers.clear();
        return;
    }
    buffer.pointers.assign(entries + 1u, 0u);
    std::memcpy(buffer.pointers.data(), span, static_cast<size_t>(entries) * sizeof(uint32_t));
}

uint32_t PS2Runtime::spatialCandidateAt(R5900Context *ctx, uint32_t candidateAddress, uint8_t *rdram)
{
    const auto frameIt = m_spatialCandidateFrames.find(GPR_U32(ctx, 29));
    if (frameIt == m_spatialCandidateFrames.end())
    {
        // Without a snapshot for this frame the original guest load stays correct.
        m_spatialCandidateCounters.frameMisses.fetch_add(1u, std::memory_order_relaxed);
        warnCandidateSnapshotFallback(m_spatialCandidateCounters.frameMisses, "spatial frame not captured",
                                      ctx, candidateAddress, 0u, 0u);
        uint8_t *live = guestSnapshotSpan(rdram, candidateAddress, sizeof(uint32_t));
        uint32_t value = 0u;
        if (live != nullptr)
        {
            std::memcpy(&value, live, sizeof(value));
        }
        return value;
    }
    const auto &buffer = m_spatialCandidateBuffers[frameIt->second];
    if (candidateAddress >= buffer.source)
    {
        const uint64_t index = (candidateAddress - buffer.source) / sizeof(uint32_t);
        if (index < buffer.pointers.size())
        {
            m_spatialCandidateCounters.hits.fetch_add(1u, std::memory_order_relaxed);
            return buffer.pointers[static_cast<size_t>(index)];
        }
    }

    // A walk that reaches beyond the snapshot must still see the guest value, including the
    // null terminator the collector stores after the capture point.
    m_spatialCandidateCounters.outsideMisses.fetch_add(1u, std::memory_order_relaxed);
    warnCandidateSnapshotFallback(m_spatialCandidateCounters.outsideMisses, "spatial address outside snapshot",
                                  ctx, candidateAddress, buffer.source,
                                  static_cast<uint32_t>(buffer.pointers.size()));
    uint8_t *live = guestSnapshotSpan(rdram, candidateAddress, sizeof(uint32_t));
    uint32_t value = 0u;
    if (live != nullptr)
    {
        std::memcpy(&value, live, sizeof(value));
    }
    return value;
}

void PS2Runtime::releaseSpatialCandidates(R5900Context *ctx)
{
    const auto frameIt = m_spatialCandidateFrames.find(GPR_U32(ctx, 29));
    if (frameIt == m_spatialCandidateFrames.end())
    {
        return;
    }
    m_spatialCandidateCounters.releases.fetch_add(1u, std::memory_order_relaxed);
    m_spatialCandidateBuffers[frameIt->second].inUse = false;
    m_spatialCandidateFrames.erase(frameIt);
}

bool PS2Runtime::hasSpatialCandidateFrame(uint32_t frameStackPointer) const
{
    return m_spatialCandidateFrames.find(frameStackPointer) != m_spatialCandidateFrames.end();
}

const PS2Runtime::CandidateSnapshotCounters &PS2Runtime::poolCandidateCounters() const
{
    return m_poolCandidateCounters;
}

const PS2Runtime::CandidateSnapshotCounters &PS2Runtime::spatialSnapshotCounters() const
{
    return m_spatialCandidateCounters;
}

void PS2Runtime::resetCandidateSnapshotCounters()
{
    for (CandidateSnapshotCounters *counters : {&m_poolCandidateCounters, &m_spatialCandidateCounters})
    {
        counters->captures.store(0u, std::memory_order_relaxed);
        counters->capturedEntries.store(0u, std::memory_order_relaxed);
        counters->hits.store(0u, std::memory_order_relaxed);
        counters->frameMisses.store(0u, std::memory_order_relaxed);
        counters->outsideMisses.store(0u, std::memory_order_relaxed);
        counters->releases.store(0u, std::memory_order_relaxed);
        counters->buffersAllocated.store(0u, std::memory_order_relaxed);
        counters->framesPeak.store(0u, std::memory_order_relaxed);
    }
}

std::string PS2Runtime::collisionSnapshotStatsLine() const
{
    const std::pair<const char *, const CandidateSnapshotCounters *> paths[] = {
        {"pool", &m_poolCandidateCounters},
        {"spatial", &m_spatialCandidateCounters},
    };
    std::string line;
    for (const auto &path : paths)
    {
        const CandidateSnapshotCounters &counters = *path.second;
        line += "[collision-snapshot][stats] path=";
        line += path.first;
        line += " captures=" + std::to_string(counters.captures.load(std::memory_order_relaxed));
        line += " entries=" + std::to_string(counters.capturedEntries.load(std::memory_order_relaxed));
        line += " hits=" + std::to_string(counters.hits.load(std::memory_order_relaxed));
        line += " frame-misses=" + std::to_string(counters.frameMisses.load(std::memory_order_relaxed));
        line += " outside-misses=" + std::to_string(counters.outsideMisses.load(std::memory_order_relaxed));
        line += " releases=" + std::to_string(counters.releases.load(std::memory_order_relaxed));
        line += " buffers=" + std::to_string(counters.buffersAllocated.load(std::memory_order_relaxed));
        line += " frames-peak=" + std::to_string(counters.framesPeak.load(std::memory_order_relaxed)) + "\n";
    }
    return line;
}

[[noreturn]] void PS2Runtime::eeWaitVSyncTicks(uint32_t ticks, uint32_t resumePc)
{
    const uint64_t currentTick = m_eeScheduler->currentVSyncTick();
    const uint64_t waitTicks = std::max<uint64_t>(1u, ticks);
    m_eeScheduler->waitVSync(currentTick + waitTicks - 1u,
                             0,
                             [resumePc](R5900Context &context)
                             {
                                 context.pc = resumePc;
                             });
}

void PS2Runtime::addEeExitHandler(int threadId, uint32_t function, uint32_t argument)
{
    std::lock_guard lock(m_eeKernelStateMutex);
    m_eeExitHandlers[threadId].push_back({function, argument});
}

std::vector<PS2Runtime::EeExitHandlerRegistration> PS2Runtime::takeEeExitHandlers(int threadId)
{
    std::lock_guard lock(m_eeKernelStateMutex);
    auto it = m_eeExitHandlers.find(threadId);
    if (it == m_eeExitHandlers.end())
    {
        return {};
    }
    auto handlers = std::move(it->second);
    m_eeExitHandlers.erase(it);
    return handlers;
}

void PS2Runtime::removeEeExitHandlers(int threadId)
{
    std::lock_guard lock(m_eeKernelStateMutex);
    m_eeExitHandlers.erase(threadId);
}

bool PS2Runtime::findEeSyscallOverride(uint32_t syscallNumber, uint32_t &handler) const
{
    std::lock_guard lock(m_eeKernelStateMutex);
    const auto it = m_eeSyscallOverrides.find(syscallNumber);
    if (it == m_eeSyscallOverrides.end())
    {
        return false;
    }
    handler = it->second;
    return true;
}

void PS2Runtime::setEeSyscallOverride(uint8_t *rdram, uint32_t syscallNumber, uint32_t handler)
{
    constexpr uint32_t kTableBase = 0x80011F80u & 0x1FFFFFFFu;
    constexpr uint32_t kMirrorLimit = 0x00080000u;
    const int64_t offset = static_cast<int64_t>(static_cast<int32_t>(syscallNumber)) * 4;
    const int64_t address = static_cast<int64_t>(kTableBase) + offset;

    std::lock_guard lock(m_eeKernelStateMutex);
    if (handler == 0u)
    {
        m_eeSyscallOverrides.erase(syscallNumber);
    }
    else
    {
        m_eeSyscallOverrides[syscallNumber] = handler;
    }
    if (!rdram || address < 0 || address + 4 > kMirrorLimit)
    {
        return;
    }
    const uint32_t guestAddress = static_cast<uint32_t>(address);
    std::memcpy(rdram + guestAddress, &handler, sizeof(handler));
    if (handler == 0u)
    {
        m_eeSyscallMirrorAddresses.erase(guestAddress);
    }
    else
    {
        m_eeSyscallMirrorAddresses.insert(guestAddress);
    }
}

void PS2Runtime::initializeEeKernelState(uint8_t *rdram)
{
    if (!rdram)
    {
        return;
    }
    constexpr uint32_t kTableGuestBase = 0x80011F80u;
    constexpr uint32_t kTableBase = kTableGuestBase & 0x1FFFFFFFu;
    constexpr uint32_t kMirrorLimit = 0x00080000u;
    constexpr uint32_t kProbeBase = 0x000002F0u;

    std::lock_guard lock(m_eeKernelStateMutex);
    for (const uint32_t address : m_eeSyscallMirrorAddresses)
    {
        const uint32_t zero = 0u;
        std::memcpy(rdram + address, &zero, sizeof(zero));
    }
    m_eeSyscallMirrorAddresses.clear();
    const uint32_t high = kTableGuestBase >> 16;
    const uint32_t low = kTableGuestBase & 0xFFFFu;
    std::memcpy(rdram + kProbeBase, &high, sizeof(high));
    std::memcpy(rdram + kProbeBase + 8u, &low, sizeof(low));
    m_eeSyscallMirrorAddresses.insert(kProbeBase);
    m_eeSyscallMirrorAddresses.insert(kProbeBase + 8u);

    for (const auto &[syscallNumber, handler] : m_eeSyscallOverrides)
    {
        const int64_t offset = static_cast<int64_t>(static_cast<int32_t>(syscallNumber)) * 4;
        const int64_t address = static_cast<int64_t>(kTableBase) + offset;
        if (address < 0 || address + 4 > kMirrorLimit)
        {
            continue;
        }
        const uint32_t guestAddress = static_cast<uint32_t>(address);
        std::memcpy(rdram + guestAddress, &handler, sizeof(handler));
        m_eeSyscallMirrorAddresses.insert(guestAddress);
    }
}

void PS2Runtime::HandleIntegerOverflow(R5900Context *ctx)
{
    raiseCop0Exception(ctx, EXCEPTION_INTEGER_OVERFLOW);
}

void PS2Runtime::run()
{
    if(DisneyHang::enabled())DisneyHang::ramPointer.store(m_memory.getRDRAM());
    ps2::runtime::fatalErrorState().store(false, std::memory_order_relaxed);
    m_stopRequested.store(false, std::memory_order_relaxed);
    m_guestCriticalDepth = 0u;
    m_collisionCandidateFrames.clear();
    m_spatialCandidateFrames.clear();
    for (auto &buffer : m_collisionCandidateBuffers)
    {
        buffer.inUse = false;
    }
    for (auto &buffer : m_spatialCandidateBuffers)
    {
        buffer.inUse = false;
    }
    ps2_stubs::resetSifState();
    resetIop();
    ps2_stubs::resetAudioStubState();
    ps2_stubs::resetMpegStubState();
    initializeEeKernelState(m_memory.getRDRAM());
    m_cpuContext.r[4] = _mm_setzero_si128();
    m_cpuContext.r[5] = _mm_setzero_si128();
    m_cpuContext.r[29] = _mm_set_epi64x(0, static_cast<int64_t>(PS2_RAM_SIZE - 0x10u));
    m_debugPc.store(m_cpuContext.pc, std::memory_order_relaxed);
    m_debugRa.store(static_cast<uint32_t>(_mm_extract_epi32(m_cpuContext.r[31], 0)), std::memory_order_relaxed);
    m_debugSp.store(static_cast<uint32_t>(_mm_extract_epi32(m_cpuContext.r[29], 0)), std::memory_order_relaxed);
    m_debugGp.store(static_cast<uint32_t>(_mm_extract_epi32(m_cpuContext.r[28], 0)), std::memory_order_relaxed);

    RUNTIME_LOG("Starting execution at address 0x" << std::hex << m_cpuContext.pc << std::dec);

    // A blank image to use as a framebuffer
    Image blank = GenImageColor(FB_WIDTH, FB_HEIGHT, BLANK);
    Texture2D frameTex = LoadTextureFromImage(blank);
    SetTextureFilter(frameTex, TEXTURE_FILTER_BILINEAR);
    UnloadImage(blank);

    // RetroAchievements: inerte sem credenciais; avalia as conquistas no vblank (pc_scheduler.cpp).
    DisneyCheevos::initialize(m_memory.getRDRAM(), m_memory.getScratchpad(), getIoPaths().elfPath);

    std::atomic<bool> gameThreadFinished{false};

    // VIF1, VU1 and the GIF parser run on their own thread (native/original/graphics/async_gfx.h).
    {
        disney::async_gfx::Hooks hooks;
        hooks.jobFinished = [this]()
        {
            EeEvent event;
            event.type = EeEventType::Dmac;
            m_eeScheduler->postEvent(event);
        };
        auto eeContext = [this]() -> R5900Context *
        {
            R5900Context *context = m_eeScheduler->currentContext();
            return context ? context : &m_cpuContext;
        };
        hooks.readVuFbrst = [eeContext]() { return static_cast<uint32_t>(eeContext()->vu0_fbrst); };
        hooks.applyVuStopBits = [eeContext](uint32_t bits)
        {
            R5900Context *context = eeContext();
            context->vu0_vpu_stat = (context->vu0_vpu_stat & ~0x0600u) | bits;
        };
        disney::async_gfx::start(std::move(hooks));
    }

    std::thread gameThread([&]()
                           {
        ThreadNaming::SetCurrentThreadName("GameThread");
        try
        {
            m_eeScheduler->reset(m_memory.getRDRAM(), m_cpuContext);
            m_eeScheduler->run();
            uint32_t pc = m_debugPc.load(std::memory_order_relaxed);
            RUNTIME_LOG("Game thread returned. PC=0x" << std::hex << pc
                      << " RA=0x" << static_cast<uint32_t>(_mm_extract_epi32(m_cpuContext.r[31], 0)) << std::dec << std::endl);
        }
        catch (const std::exception &e)
        {
            std::cerr << "Error during program execution: " << e.what() << std::endl;
            reportFatalError();
        }
        catch (...)
        {
            std::cerr << "Error during program execution: unknown exception" << std::endl;
            reportFatalError();
        }
        gameThreadFinished.store(true, std::memory_order_release); });

    // DISNEY_EE_PROFILE: samples where the game thread spends its time (ee_sampler.h). Off by default.
    DisneyEeSampler::start((void *)gameThread.native_handle()); // a handle or pointer; an integer on Android

    uint64_t tick = 0;
    while (!isStopRequested() && !gameThreadFinished.load(std::memory_order_acquire))
    {
        PS2_IF_AGRESSIVE_LOGS({
            tick++;
            if ((tick % 120) == 0)
            {
                uint64_t curDma = m_memory.dmaStartCount();
                uint64_t curGif = m_memory.gifCopyCount();
                uint64_t curGs = m_memory.gsWriteCount();
                uint64_t curVif = m_memory.vifWriteCount();
                const GSRegisters &gs = m_memory.gs();
                const uint32_t dbgPc = m_debugPc.load(std::memory_order_relaxed);
                const uint32_t dbgRa = m_debugRa.load(std::memory_order_relaxed);
                const uint32_t dbgSp = m_debugSp.load(std::memory_order_relaxed);
                const uint32_t dbgGp = m_debugGp.load(std::memory_order_relaxed);
                const auto eeSnapshot = m_eeScheduler->snapshot();

                RUNTIME_LOG("[run:tick] tick=" << tick
                                               << " pc=0x" << std::hex << dbgPc
                                               << " ra=0x" << dbgRa
                                               << " sp=0x" << dbgSp
                                               << " gp=0x" << dbgGp
                                               << " dispfb1=0x" << gs.dispfb1
                                               << " display1=0x" << gs.display1
                                               << std::dec
                                               << " activeThreads=" << eeSnapshot.threads.size()
                                               << " dma=" << curDma
                                               << " gif=" << curGif
                                               << " gsw=" << curGs
                                               << " vif=" << curVif
                                               << std::endl);

            }
        });
        uint32_t presentWidth = FB_WIDTH;
        uint32_t presentHeight = DEFAULT_DISPLAY_HEIGHT;
        const auto hangUploadStart=std::chrono::steady_clock::now();
        DisneyHang::renderPhase.store(1,std::memory_order_relaxed);
        Texture2D picture = frameTex;
        UploadFrame(frameTex, this, presentWidth, presentHeight, picture);
        if(DisneyHang::enabled())DisneyHang::lastUploadUs.store(std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now()-hangUploadStart).count());
        DisneyHang::renderPhase.store(2,std::memory_order_relaxed);

        // Frame pacing report (every 10 s, one line in the session log): how long each guest frame really took, not the
        // 60 Hz the display loop keeps ticking. Diagnostic only: off unless DISNEY_FRAME_PACING is set, so a game started
        // from the launcher does not stamp frames or read the extra counters. The flip times come from DisneyHang::dispatch.
        if (DisneyHang::framePacing())
        {
            static auto reportStart = std::chrono::steady_clock::now();
            static unsigned long long reportedFlip = DisneyHang::flip.load(std::memory_order_relaxed);
            static unsigned long long lastGpuBusy = 0, lastBlocks = 0, lastVu1Ns = 0, lastDraws = 0, lastPrims = 0, lastDecodes = 0;
            const auto nowReport = std::chrono::steady_clock::now();
            const double window = std::chrono::duration<double>(nowReport - reportStart).count();
            if (window >= 10.0)
            {
                const unsigned long long flipNow = DisneyHang::flip.load(std::memory_order_relaxed);
                unsigned long long first = reportedFlip;
                if (flipNow - first > 1000u)
                    first = flipNow - 1000u;
                std::vector<double> frameMs;
                frameMs.reserve(static_cast<size_t>(flipNow - first));
                for (unsigned long long n = first + 1u; n < flipNow; ++n)
                {
                    const uint64_t t1 = DisneyHang::flipNs[n & 1023u].load(std::memory_order_relaxed);
                    const uint64_t t0 = DisneyHang::flipNs[(n - 1u) & 1023u].load(std::memory_order_relaxed);
                    if (t1 > t0 && t0 != 0u)
                        frameMs.push_back(static_cast<double>(t1 - t0) * 1e-6);
                }
                const unsigned long long gpuBusy = DisneyGpuStats::workerBusyNs.load();
                const unsigned long long blocks = DisneyGpuStats::queueBlocks.load();
                const unsigned long long vu1Ns = Ps2Profile::vu1Ns.load();
                const unsigned long long drawCalls = DisneyGpuStats::glDrawCalls.load(std::memory_order_relaxed);
                const unsigned long long prims = DisneyGpuStats::glPrimitives.load(std::memory_order_relaxed);
                const unsigned long long decodes = DisneyGpuStats::glTexDecodes.load(std::memory_order_relaxed);
                if (frameMs.size() >= 10u)
                {
                    std::sort(frameMs.begin(), frameMs.end());
                    const auto pct = [&](double q) { return frameMs[std::min(frameMs.size() - 1u, static_cast<size_t>(q * static_cast<double>(frameMs.size())))]; };
                    double sum = 0.0;
                    size_t over20 = 0, over33 = 0;
                    for (double v : frameMs)
                    {
                        sum += v;
                        over20 += v > 20.0;
                        over33 += v > 33.5;
                    }
                    std::fprintf(stderr,
                                 "[frame-pacing] %.0fs frames=%zu fps=%.1f avg=%.1fms p50=%.1f p95=%.1f p99=%.1f max=%.1f over20ms=%zu over33ms=%zu | glThread=%.0f%% vu1=%.0f%% queueBlocks=+%llu | perFrame: drawCalls=%.0f prims=%.0f texDecodes=%.1f\n",
                                 window, frameMs.size(), static_cast<double>(frameMs.size()) / window, sum / static_cast<double>(frameMs.size()), pct(0.5), pct(0.95),
                                 pct(0.99), frameMs.back(), over20, over33, static_cast<double>(gpuBusy - lastGpuBusy) * 1e-9 / window * 100.0,
                                 static_cast<double>(vu1Ns - lastVu1Ns) * 1e-9 / window * 100.0, blocks - lastBlocks,
                                 static_cast<double>(drawCalls - lastDraws) / static_cast<double>(frameMs.size()),
                                 static_cast<double>(prims - lastPrims) / static_cast<double>(frameMs.size()),
                                 static_cast<double>(decodes - lastDecodes) / static_cast<double>(frameMs.size()));
                }
                reportStart = nowReport;
                reportedFlip = flipNow;
                lastGpuBusy = gpuBusy;
                lastBlocks = blocks;
                lastVu1Ns = vu1Ns;
                lastDraws = drawCalls;
                lastPrims = prims;
                lastDecodes = decodes;
            }
        }

        // Like modern games: the cursor disappears after a few idle seconds and comes back as soon as the mouse moves
        // or a button is used. A cursor resting on the picture only gets in the way of a game played with a controller.
        {
            static Vector2 lastMouse{-1.0f, -1.0f};
            static auto lastMouseActivity = std::chrono::steady_clock::now();
            const Vector2 mouse = GetMousePosition();
            const bool moved = mouse.x != lastMouse.x || mouse.y != lastMouse.y;
            lastMouse = mouse;
            const bool used = moved || GetMouseWheelMove() != 0.0f || IsMouseButtonDown(MOUSE_BUTTON_LEFT) ||
                              IsMouseButtonDown(MOUSE_BUTTON_RIGHT) || IsMouseButtonDown(MOUSE_BUTTON_MIDDLE);
            const auto now = std::chrono::steady_clock::now();
            if (used)
                lastMouseActivity = now;
            const bool shouldHide = now - lastMouseActivity >= std::chrono::seconds(3);
            if (shouldHide && !IsCursorHidden())
                HideCursor();
            else if (!shouldHide && IsCursorHidden())
                ShowCursor();
        }

        BeginDrawing();
        ClearBackground(BLACK);
        const float srcWidth = static_cast<float>(std::max<uint32_t>(1u, presentWidth));
        const float srcHeight = static_cast<float>(std::max<uint32_t>(1u, presentHeight));
        const float screenWidth = static_cast<float>(GetScreenWidth());
        const float screenHeight = static_cast<float>(GetScreenHeight());
        static const bool widescreen = hostWidescreenFromEnv();
        static const float wideAspect = [] {
            const char *shape = std::getenv("DISNEY_ASPECT"); // set on Android, where the picture fills the screen
            const float value = shape ? static_cast<float>(std::atof(shape)) : 0.0f;
            return value > 0.0f ? std::clamp(value, 4.0f / 3.0f, 2.4f) : 16.0f / 9.0f;
        }();
        const float displayAspect = widescreen ? wideAspect : srcWidth / srcHeight;
        const float dstWidth = std::min(screenWidth, screenHeight * displayAspect);
        const float dstHeight = dstWidth / displayAspect;
        const Rectangle srcRect{0.0f, 0.0f, srcWidth, srcHeight};
        const Rectangle dstRect{
            (screenWidth - dstWidth) * 0.5f,
            (screenHeight - dstHeight) * 0.5f,
            dstWidth,
            dstHeight};
        DrawTexturePro(picture, srcRect, dstRect, Vector2{0.0f, 0.0f}, 0.0f, WHITE);
        if (m_debugUiInitialized && m_debugUiDrawCallback)
        {
            m_debugUiDrawCallback(*this, m_debugUiUserData);
        }
        DisneyCheevos::hostTick();
        DisneyCheevos::drawOverlay(GetScreenWidth(), GetScreenHeight());
#if defined(__ANDROID__)
        disneyTouchHookInput();
        disneyTouchDraw(GetScreenWidth(), GetScreenHeight());
#endif
        // Unattended diagnostic session: the menu script drives the game while
        // the host records a screenshot and a performance sample every
        // DISNEY_CAPTURE_INTERVAL frames (default 300), bounded by
        // DISNEY_SESSION_FRAMES when set.
        if(std::getenv("DISNEY_DIAG_MENU_INPUT") || std::getenv("DISNEY_SESSION_FRAMES")){
            static unsigned captureFrames=0;++captureFrames;
            const char* intervalValue=std::getenv("DISNEY_CAPTURE_INTERVAL");
            static const unsigned interval=intervalValue?std::max(1u,(unsigned)std::atoi(intervalValue)):300u;
            const char* limitValue=std::getenv("DISNEY_SESSION_FRAMES");
            static const unsigned limit=limitValue?std::max(1u,(unsigned)std::atoi(limitValue)):0u;
            const bool finalFrame=limit && captureFrames>=limit;
            if(captureFrames==1 || captureFrames%interval==0 || finalFrame){
                const char* directory=DisneyHang::outputDir();
                const char* base=directory?directory:"analysis";
                char filename[1024];std::snprintf(filename,sizeof(filename),"%s/session-%05u.png",base,captureFrames);
                rlDrawRenderBatchActive();TakeScreenshot(filename);
                const auto now=std::chrono::steady_clock::now();
                static const auto sessionStart=now;
                static auto lastSample=now;
                static uint64_t lastTick=0;
                static unsigned long long lastLogic=0,lastDraw=0,lastFlip=0;
                static unsigned long long lastCpu=0,lastVu0=0,lastStub=0,lastGpuWait=0,lastFlush=0,lastSyncOp=0,lastRead=0,lastClear=0;
                static unsigned long long lastPending=0,lastVif1=0,lastGif=0,lastVu1=0,lastVu1Jobs=0,lastVu1Cycles=0,lastGifBytes=0,lastGsSubmits=0,lastGsVertices=0,lastWorkerBusy=0,lastGsVtx=0;
                static FILE* csv=[]{
                    const char* dir=DisneyHang::outputDir();
                    char path[1024];std::snprintf(path,sizeof(path),"%s/session-performance.csv",dir?dir:"analysis");
                    FILE* f=std::fopen(path,"wb");
                    if(f)std::fprintf(f,"frame,elapsed_s,host_fps,vsync_tick,game_fps,logic_fps,draw_fps,flip_fps,busy,dma,gif,gs,vif,running_tid,threads,vu1_pc,game_cpu_pct,vu0_calls,vu0_pct,stub_pct,gpu_wait_pct,present_us,queue_blocks,flush_pct,sync_op_pct,read_pct,clear_pct,pending_pct,vif1_pct,gif_pct,vu1_pct,vu1_jobs_s,worker_busy_pct,gs_vtx_pct\n");
                    return f;
                }();
                const double elapsed=std::chrono::duration<double>(now-sessionStart).count();
                const double since=std::chrono::duration<double>(now-lastSample).count();
                const uint64_t tick=m_memory.gs().vsyncTick.load();
                const unsigned long long logic=DisneyHang::logic.load(),draw=DisneyHang::draw.load(),flip=DisneyHang::flip.load();
                const double gameFps=since>0.0?(tick-lastTick)/since:0.0;
                const double logicFps=since>0.0?(logic-lastLogic)/since:0.0;
                const double drawFps=since>0.0?(draw-lastDraw)/since:0.0;
                const double flipFps=since>0.0?(flip-lastFlip)/since:0.0;
                const unsigned long long cpu=DisneyHang::gameCpu100ns.load(),vu0=DisneyHang::vu0Ns.load(),stub=DisneyHang::stubs100ns.load();
                const unsigned long long gpuWait=DisneyGpuStats::syncWaitNs.load();
                const unsigned long long flushWait=DisneyGpuStats::flushWaitNs.load(),syncOpWait=DisneyGpuStats::syncOpWaitNs.load();
                const unsigned long long readWait=DisneyGpuStats::readWaitNs.load(),clearWait=DisneyGpuStats::clearWaitNs.load();
                const double cpuPct=since>0.0?(cpu-lastCpu)*1e-7/since*100.0:0.0;
                const double vu0Pct=since>0.0?(vu0-lastVu0)*1e-9/since*100.0:0.0;
                const double stubPct=since>0.0?(stub-lastStub)*1e-7/since*100.0:0.0;
                const double gpuPct=since>0.0?(gpuWait-lastGpuWait)*1e-9/since*100.0:0.0;
                const double flushPct=since>0.0?(flushWait-lastFlush)*1e-9/since*100.0:0.0;
                const double syncOpPct=since>0.0?(syncOpWait-lastSyncOp)*1e-9/since*100.0:0.0;
                const double readPct=since>0.0?(readWait-lastRead)*1e-9/since*100.0:0.0;
                const double clearPct=since>0.0?(clearWait-lastClear)*1e-9/since*100.0:0.0;
                const double presentUs=DisneyGpuStats::presentCalls.load()>0?DisneyGpuStats::presentWaitNs.load()*1e-3/DisneyGpuStats::presentCalls.load():0.0;
                const unsigned long long pending=Ps2Profile::pendingNs.load(),vif1=Ps2Profile::vif1Ns.load(),gif=Ps2Profile::gifNs.load();
                const unsigned long long vu1Ns=Ps2Profile::vu1Ns.load(),vu1Jobs=Ps2Profile::vu1Jobs.load();
                const unsigned long long vu1Cycles=Ps2Profile::vu1Cycles.load();
                const double pendingPct=since>0.0?(pending-lastPending)*1e-9/since*100.0:0.0;
                const double vif1Pct=since>0.0?(vif1-lastVif1)*1e-9/since*100.0:0.0;
                const double gifPct=since>0.0?(gif-lastGif)*1e-9/since*100.0:0.0;
                const double vu1Pct=since>0.0?(vu1Ns-lastVu1)*1e-9/since*100.0:0.0;
                const double vu1JobsPerSec=since>0.0?(vu1Jobs-lastVu1Jobs)/since:0.0;
                const double vu1CycPerJob=vu1Jobs>lastVu1Jobs?(double)(vu1Cycles-lastVu1Cycles)/(double)(vu1Jobs-lastVu1Jobs):0.0;
                const double vu1NsPerCycle=vu1Cycles>lastVu1Cycles?(double)(vu1Ns-lastVu1)/(double)(vu1Cycles-lastVu1Cycles):0.0;
                const unsigned long long gifBytes=Ps2Profile::gifBytes.load();
                const double gifMBPerSec=since>0.0?(double)(gifBytes-lastGifBytes)/since/1048576.0:0.0;
                lastGifBytes=gifBytes;
                const unsigned long long gsSubmits=Ps2Profile::gsSubmits.load(),gsVertices=Ps2Profile::gsVertices.load();
                const double gsSubmitsPerSec=since>0.0?(double)(gsSubmits-lastGsSubmits)/since:0.0;
                const double gsVertsPerSubmit=gsSubmits>lastGsSubmits?(double)(gsVertices-lastGsVertices)/(double)(gsSubmits-lastGsSubmits):0.0;
                lastGsSubmits=gsSubmits;lastGsVertices=gsVertices;
                const unsigned long long workerBusy=DisneyGpuStats::workerBusyNs.load();
                const double workerBusyPct=since>0.0?(workerBusy-lastWorkerBusy)*1e-9/since*100.0:0.0;
                lastWorkerBusy=workerBusy;
                const unsigned long long gsVtx=Ps2Profile::gsVtxNs.load();
                const double gsVtxPct=since>0.0?(gsVtx-lastGsVtx)*1e-9/since*100.0:0.0;
                lastGsVtx=gsVtx;
                lastSample=now;lastTick=tick;lastLogic=logic;lastDraw=draw;lastFlip=flip;
                lastCpu=cpu;lastVu0=vu0;lastStub=stub;lastGpuWait=gpuWait;
                lastFlush=flushWait;lastSyncOp=syncOpWait;lastRead=readWait;lastClear=clearWait;
                lastPending=pending;lastVif1=vif1;lastGif=gif;lastVu1=vu1Ns;lastVu1Jobs=vu1Jobs;lastVu1Cycles=vu1Cycles;
                const auto state=eeScheduler().snapshot();
                std::string threads;char threadEntry[48];
                for(const auto& thread:state.threads){
                    std::snprintf(threadEntry,sizeof(threadEntry)," %d:%08x",thread.id,thread.pc);threads+=threadEntry;
                }
                if(csv){
                    std::fprintf(csv,"%u,%.3f,%.1f,%llu,%.2f,%.2f,%.2f,%.2f,%08x,%llu,%llu,%llu,%llu,%d,%s,%08x,%.0f,%llu,%.0f,%.0f,%.0f,%.0f,%llu,%.0f,%.0f,%.0f,%.0f,%.0f,%.0f,%.0f,%.0f,%.1f,%.0f,%.0f\n",
                        captureFrames,elapsed,(double)GetFPS(),(unsigned long long)tick,gameFps,logicFps,drawFps,flipFps,
                        m_memory.read32(0x346b34),(unsigned long long)m_memory.dmaStartCount(),(unsigned long long)m_memory.gifCopyCount(),
                        (unsigned long long)m_memory.gsWriteCount(),(unsigned long long)m_memory.vifWriteCount(),state.runningThreadId,
                        threads.c_str(),vu1().state().pc,cpuPct,DisneyHang::vu0Calls.load(),vu0Pct,stubPct,gpuPct,presentUs,
                        DisneyGpuStats::queueBlocks.load(),flushPct,syncOpPct,readPct,clearPct,
                        pendingPct,vif1Pct,gifPct,vu1Pct,vu1JobsPerSec,workerBusyPct,gsVtxPct);
                    std::fflush(csv);
                }
                std::fprintf(stderr,"[session] frame=%u elapsed=%.2f hostFps=%u vsync=%llu gameFps=%.2f logicFps=%.2f drawFps=%.2f flipFps=%.2f cpu=%.0f%% vu0=%llu/%.0f%% stub=%.0f%% gpuwait=%.0f%% (flush=%.0f%% sync=%.0f%% read=%.0f%% clear=%.0f%%) worker=%.0f%% pipe=pending%.0f/vif1%.0f/gif%.0f(batch%.0f)/vu1%.0f%% jobs=%.1f/s cyc/job=%.0f ns/cyc=%.1f gifMB/s=%.1f draws=%.0f/s v/draw=%.1f presentUs=%.0f busy=%08x tid=%d vu1pc=%08x threads=%s\n",
                    captureFrames,elapsed,GetFPS(),(unsigned long long)tick,gameFps,logicFps,drawFps,flipFps,
                    cpuPct,DisneyHang::vu0Calls.load(),vu0Pct,stubPct,gpuPct,flushPct,syncOpPct,readPct,clearPct,workerBusyPct,
                    pendingPct,vif1Pct,gifPct,gsVtxPct,vu1Pct,vu1JobsPerSec,vu1CycPerJob,vu1NsPerCycle,gifMBPerSec,gsSubmitsPerSec,gsVertsPerSubmit,presentUs,
                    m_memory.read32(0x346b34),state.runningThreadId,vu1().state().pc,threads.c_str());
                if(finalFrame){
                    printVu1JobHist();
                    printVuBudget();
                    disneyAudioStatsFinal();
                    std::fputs(collisionSnapshotStatsLine().c_str(), stderr);
                    printQuadAlignStats();
                    logEeInterpreterStats();
                    std::fflush(stderr);
                    std::snprintf(filename,sizeof(filename),"%s/session-final.ram",base);
                    if(FILE* f=std::fopen(filename,"wb")){std::fwrite(m_memory.getRDRAM(),1,PS2_RAM_SIZE,f);std::fclose(f);}
                    std::fprintf(stderr,"[session] bounded run ended at frame=%u\n",captureFrames);
                    std::cout.flush();std::cerr.flush();
                    if(csv)std::fclose(csv);
                    DisneyEeSampler::stop(); // writes the profile: _Exit skips the normal shutdown
                    std::_Exit(75);
                }
            }
        }
        EndDrawing();
        disneyCaptureHostPadEvents();
        DisneyHang::renderPhase.store(0,std::memory_order_relaxed);
        DisneyHang::frame(*this);
        diagnoseLastVu(*this);

        // Amostra o mixer a cada dois segundos de wall clock. Uma sessao jogada direto pelo
        // executavel precisa dizer se houve som antes de qualquer destruidor rodar.
        {
            static const double audioStatsEvery=[]{
                const char* value=std::getenv("DISNEY_AUDIO_STATS_SECONDS");
                // Diagnostic only: off unless DISNEY_AUDIO_STATS_SECONDS is set (it takes the audio mutex and flushes stderr).
                return value?std::atof(value):0.0;
            }();
            static auto audioStatsAt=std::chrono::steady_clock::now();
            if (audioStatsEvery>0.0)
            {
                const auto now=std::chrono::steady_clock::now();
                if (now-audioStatsAt>=std::chrono::duration<double>(audioStatsEvery))
                {
                    audioStatsAt=now;
                    disneyAudioStatsLine();
                    std::fputs(collisionSnapshotStatsLine().c_str(), stderr);
                    // A run killed while hung is only ever represented by what the periodic
                    // dump flushed, so the quadword counters have to appear there too.
                    printQuadAlignStats();
                    logEeInterpreterStats();
                    std::fflush(stderr);
                }
            }
        }

        if (WindowShouldClose())
        {
            RUNTIME_LOG("[run] window close requested, breaking out of loop");
            requestStop();
            break;
        }
    }

    DisneyEeSampler::stop();
    requestStop();
    if (gameThread.joinable())
    {
        gameThread.join();
    }
    disney::async_gfx::shutdown();
    DisneyCheevos::shutdown();
    DisneyCheevos::releaseOverlaySounds();

    if (m_debugUiInitialized && m_debugUiShutdownCallback)
    {
        m_debugUiShutdownCallback(*this, m_debugUiUserData);
        m_debugUiInitialized = false;
    }
    disneyAudioStatsFinal();
    std::fputs(collisionSnapshotStatsLine().c_str(), stderr);
    printQuadAlignStats();
    logEeInterpreterStats();
    std::fflush(stderr);
    UnloadTexture(frameTex);
    GSSharedPresent::ShutdownHost();
    CloseWindow();

    RUNTIME_LOG("[run] exiting loop");
}
