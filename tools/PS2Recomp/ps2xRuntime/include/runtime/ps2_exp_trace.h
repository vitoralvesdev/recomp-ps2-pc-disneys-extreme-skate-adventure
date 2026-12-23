#ifndef PS2X_EXP_TRACE_H
#define PS2X_EXP_TRACE_H

// Diagnostic-only instrumentation for the four fidelity experiments.
// Disabled unless DISNEY_EXPERIMENT is set to a comma separated list of
// macro, collision, budget, vlqi (or "all"). Every hook is a no-op otherwise.
// No guest state is read back into execution: values are only written to CSV.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <string>

#if defined(_WIN32)
#include <direct.h>
#else
#include <sys/stat.h>
#endif

namespace Ps2Exp
{
    enum Mode : uint32_t
    {
        kMacro = 1u << 0,
        kCollision = 1u << 1,
        kBudget = 1u << 2,
        kVlqi = 1u << 3,
        kAll = 0xFFFFFFFFu
    };

    inline uint32_t modeBits()
    {
        static const uint32_t bits = []() -> uint32_t
        {
            const char *value = std::getenv("DISNEY_EXPERIMENT");
            if (!value || !*value)
                return 0u;
            const std::string text(value);
            if (text.find("all") != std::string::npos)
                return kAll;
            uint32_t result = 0u;
            if (text.find("macro") != std::string::npos)
                result |= kMacro;
            if (text.find("collision") != std::string::npos)
                result |= kCollision;
            if (text.find("budget") != std::string::npos)
                result |= kBudget;
            if (text.find("vlqi") != std::string::npos)
                result |= kVlqi;
            return result;
        }();
        return bits;
    }

    inline bool on(uint32_t bit) { return (modeBits() & bit) != 0u; }

    inline uint32_t maxRows()
    {
        static const uint32_t value = []() -> uint32_t
        {
            if (const char *env = std::getenv("DISNEY_EXPERIMENT_MAX"))
            {
                const long parsed = std::strtol(env, nullptr, 10);
                if (parsed > 0)
                    return static_cast<uint32_t>(parsed);
            }
            return 250000u;
        }();
        return value;
    }

    inline const char *outputDir()
    {
        static const char *dir = []() -> const char *
        {
            if (const char *env = std::getenv("DISNEY_EXPERIMENT_OUT"))
                return env;
            static std::string fallback = "analysis/experiments";
#if defined(_WIN32)
            _mkdir(fallback.c_str());
#else
            mkdir(fallback.c_str(), 0777);
#endif
            return fallback.c_str();
        }();
        return dir;
    }

    struct Stream
    {
        std::FILE *file = nullptr;
        uint64_t rows = 0;
        uint64_t skipped = 0;
        const char *label = "";
    };

    inline void flushStream(Stream &s)
    {
        if (s.file)
            std::fflush(s.file);
    }

    inline Stream &stream(Stream &s, const char *label, const char *header)
    {
        if (!s.file)
        {
            s.label = label;
            char path[1024];
            std::snprintf(path, sizeof(path), "%s/%s.csv", outputDir(), label);
            s.file = std::fopen(path, "wb");
            if (s.file)
                std::fprintf(s.file, "%s\n", header);
        }
        return s;
    }

    inline bool admit(Stream &s)
    {
        if (!s.file)
            return false;
        if (s.rows >= maxRows())
        {
            ++s.skipped;
            return false;
        }
        ++s.rows;
        if ((s.rows & 63u) == 0u)
            std::fflush(s.file);
        return true;
    }

    inline void hexBytes(char out[33], const void *data)
    {
        const uint8_t *bytes = static_cast<const uint8_t *>(data);
        static const char digits[] = "0123456789abcdef";
        for (int i = 0; i < 16; ++i)
        {
            out[i * 2] = digits[bytes[i] >> 4];
            out[i * 2 + 1] = digits[bytes[i] & 0xF];
        }
        out[32] = '\0';
    }

    inline void hexFloats(char out[37], const float values[4])
    {
        std::snprintf(out, 37, "%08x%08x%08x%08x",
                      *reinterpret_cast<const uint32_t *>(&values[0]),
                      *reinterpret_cast<const uint32_t *>(&values[1]),
                      *reinterpret_cast<const uint32_t *>(&values[2]),
                      *reinterpret_cast<const uint32_t *>(&values[3]));
    }

    // PCSX2 VU FPU reference semantics (see the report): SQRT is sqrt(fabs(x));
    // DIV with a zero denominator yields signed FLT_MAX (0/0 keeps NaN).
    inline float refSqrt(float value) { return std::sqrt(std::fabs(value)); }

    inline float refDiv(float numerator, float denominator)
    {
        if (denominator == 0.0f)
        {
            if (numerator == 0.0f)
                return std::numeric_limits<float>::quiet_NaN();
            const bool negative = (std::signbit(numerator) != std::signbit(denominator));
            return negative ? -3.402823466e+38f : 3.402823466e+38f;
        }
        return numerator / denominator;
    }

    // ---- Experiment 1: VU0 macro helpers -------------------------------------
    // 0x2D2B90 normalizes *a1 into *a0 through VSQRT + VDIV (fs = vf0.w = 1).
    // 0x2D2E20 evaluates a VSQRT over 1 - dot(v, v) (output vf4.x).
    struct Streams
    {
        Stream macro;
        Stream collision;
        Stream budget;
        Stream vlqi;
        Stream runs;
    };

    inline Streams &streams()
    {
        static Streams instance;
        return instance;
    }

    // Raw register snapshot at the two macro-mode helpers that contain VSQRT/VDIV.
    // The independent reference replays the real instruction sequence offline.
    inline void logMacro(uint32_t helper, uint32_t ra, uint32_t inPtr, uint32_t outPtr,
                         const void *memIn16, const void *memOut16,
                         const float qIn, const float in4[4], const float in5[4], const float in6[4],
                         const float in7[4], const float in8[4],
                         const float qOut, const float out4[4], const float out5[4], const float out6[4],
                         const float out7[4], const float out8[4])
    {
        Stream &s = stream(streams().macro, "exp1-vu0-macro",
                           "seq,helper,ra,in_ptr,out_ptr,mem_in,mem_out,q_in_hex,vf4_in,vf5_in,vf6_in,vf7_in,vf8_in,"
                           "q_out_hex,vf4_out,vf5_out,vf6_out,vf7_out,vf8_out");
        if (!admit(s))
            return;
        char inHex[5][37], outHex[5][37], memIn[33], memOut[33];
        hexFloats(inHex[0], in4);
        hexFloats(inHex[1], in5);
        hexFloats(inHex[2], in6);
        hexFloats(inHex[3], in7);
        hexFloats(inHex[4], in8);
        hexFloats(outHex[0], out4);
        hexFloats(outHex[1], out5);
        hexFloats(outHex[2], out6);
        hexFloats(outHex[3], out7);
        hexFloats(outHex[4], out8);
        if (memIn16)
            hexBytes(memIn, memIn16);
        else
            std::memset(memIn, '-', 32), memIn[32] = '\0';
        if (memOut16)
            hexBytes(memOut, memOut16);
        else
            std::memset(memOut, '-', 32), memOut[32] = '\0';
        std::fprintf(s.file,
                     "%llu,0x%08x,0x%08x,0x%08x,0x%08x,%s,%s,%08x,%s,%s,%s,%s,%s,%08x,%s,%s,%s,%s,%s\n",
                     static_cast<unsigned long long>(s.rows), helper, ra, inPtr, outPtr,
                     memIn, memOut,
                     *reinterpret_cast<const uint32_t *>(&qIn),
                     inHex[0], inHex[1], inHex[2], inHex[3], inHex[4],
                     *reinterpret_cast<const uint32_t *>(&qOut),
                     outHex[0], outHex[1], outHex[2], outHex[3], outHex[4]);
    }

    // ---- Experiment 2: collision kernel 0x7E8 --------------------------------
    struct CollisionRow
    {
        uint32_t ra = 0;
        uint32_t a0 = 0;
        uint32_t a1 = 0;
        float vf4[4]{};
        float vf5[4]{};
        float vf6[4]{};
        float vf7[4]{};
        float vf8[4]{};
        uint16_t vi[16]{};
        int16_t hit = 0;
        float t = 0.0f;
        float q = 0.0f;
        uint32_t cycles = 0;
        bool ended = false;
        bool budgetHit = false;
    };

    inline void logCollision(const CollisionRow &row)
    {
        Stream &s = stream(streams().collision, "exp2-collision-7e8",
                           "seq,ra,a0,a1,vf4_x,vf4_y,vf4_z,vf4_w,vf5_x,vf5_y,vf5_z,vf5_w,"
                           "vf6_x,vf6_y,vf6_z,vf6_w,vf7_x,vf7_y,vf7_z,vf7_w,"
                           "vf8_x,vf8_y,vf8_z,vf8_w,vi_hex,hit,vf17_x,q,cycles,ended,budget_hit");
        if (!admit(s))
            return;
        char viHex[33];
        std::snprintf(viHex, sizeof(viHex),
                      "%04x%04x%04x%04x%04x%04x%04x%04x%04x%04x%04x%04x%04x%04x%04x%04x",
                      row.vi[0], row.vi[1], row.vi[2], row.vi[3], row.vi[4], row.vi[5], row.vi[6], row.vi[7],
                      row.vi[8], row.vi[9], row.vi[10], row.vi[11], row.vi[12], row.vi[13], row.vi[14], row.vi[15]);
        std::fprintf(s.file,
                     "%llu,0x%08x,0x%08x,0x%08x,%.9g,%.9g,%.9g,%.9g,%.9g,%.9g,%.9g,%.9g,"
                     "%.9g,%.9g,%.9g,%.9g,%.9g,%.9g,%.9g,%.9g,"
                     "%.9g,%.9g,%.9g,%.9g,%s,%d,%.9g,%.9g,%u,%d,%d\n",
                     static_cast<unsigned long long>(s.rows), row.ra, row.a0, row.a1,
                     row.vf4[0], row.vf4[1], row.vf4[2], row.vf4[3],
                     row.vf5[0], row.vf5[1], row.vf5[2], row.vf5[3],
                     row.vf6[0], row.vf6[1], row.vf6[2], row.vf6[3],
                     row.vf7[0], row.vf7[1], row.vf7[2], row.vf7[3],
                     row.vf8[0], row.vf8[1], row.vf8[2], row.vf8[3],
                     viHex, row.hit, row.t, row.q, row.cycles, row.ended ? 1 : 0, row.budgetHit ? 1 : 0);
    }

    // ---- Experiment 3: VU cycle budgets --------------------------------------
    struct BudgetRow
    {
        const char *unit = "?";
        uint32_t entryPc = 0;
        uint32_t startCycle = 0;
        uint32_t cyclesUsed = 0;
        bool ended = false;
        bool budgetHit = false;
        bool ebit = false;
        bool stoppedByD = false;
        bool stoppedByT = false;
        uint32_t vu0Tpc = 0;
    };

    inline void logBudget(const BudgetRow &row)
    {
        Stream &s = stream(streams().budget, "exp3-vu-budget",
                           "seq,unit,entry_pc,start_cycle,cycles_used,ended,budget_hit,ebit,stop_d,stop_t,vu0_tpc");
        if (!admit(s))
            return;
        std::fprintf(s.file, "%llu,%s,0x%08x,%u,%u,%d,%d,%d,%d,%d,0x%08x\n",
                     static_cast<unsigned long long>(s.rows), row.unit, row.entryPc,
                     row.startCycle, row.cyclesUsed, row.ended ? 1 : 0, row.budgetHit ? 1 : 0,
                     row.ebit ? 1 : 0, row.stoppedByD ? 1 : 0, row.stoppedByT ? 1 : 0, row.vu0Tpc);
    }

    // ---- Experiment 4: VLQI/VSQI --------------------------------------------
    inline void logVectorAccess(uint32_t sitePc, const char *kind, uint32_t viIndex, uint32_t viValue,
                                uint32_t addr, const void *value16, const void *rdram16, const void *vuMem16)
    {
        Stream &s = stream(streams().vlqi, "exp4-vlqi-vsqi",
                           "seq,site,kind,vi_index,vi_value,addr,value_hex,rdram_hex,vu0mem_hex,diverges");
        if (!admit(s))
            return;
        char valueHex[33], rdramHex[33], vuMemHex[33];
        hexBytes(valueHex, value16);
        hexBytes(rdramHex, rdram16);
        hexBytes(vuMemHex, vuMem16);
        const bool diverges = std::memcmp(vuMem16, rdram16, 16u) != 0;
        std::fprintf(s.file, "%llu,0x%08x,%s,%u,0x%08x,0x%08x,%s,%s,%s,%d\n",
                     static_cast<unsigned long long>(s.rows), sitePc, kind, viIndex, viValue, addr,
                     valueHex, rdramHex, vuMemHex, diverges ? 1 : 0);
    }

    // ---- Experiment 3 companion: VU run accounting ---------------------------
    inline void logRun(const char *unit, uint32_t entryPc, uint32_t startCycle, uint32_t cycles,
                       bool ended, bool budgetHit)
    {
        Stream &s = stream(streams().runs, "exp3-vu-runs",
                           "seq,unit,entry_pc,start_cycle,cycles,ended,budget_hit");
        if (!admit(s))
            return;
        std::fprintf(s.file, "%llu,%s,0x%08x,%u,%u,%d,%d\n",
                     static_cast<unsigned long long>(s.rows), unit, entryPc, startCycle, cycles,
                     ended ? 1 : 0, budgetHit ? 1 : 0);
    }

    inline void flushAll()
    {
        Streams &s = streams();
        flushStream(s.macro);
        flushStream(s.collision);
        flushStream(s.budget);
        flushStream(s.vlqi);
        flushStream(s.runs);
        if (s.macro.skipped || s.collision.skipped || s.budget.skipped || s.vlqi.skipped || s.runs.skipped)
        {
            std::fprintf(stderr,
                         "[exp] truncated rows: macro=%llu collision=%llu budget=%llu vlqi=%llu runs=%llu\n",
                         static_cast<unsigned long long>(s.macro.skipped),
                         static_cast<unsigned long long>(s.collision.skipped),
                         static_cast<unsigned long long>(s.budget.skipped),
                         static_cast<unsigned long long>(s.vlqi.skipped),
                         static_cast<unsigned long long>(s.runs.skipped));
        }
    }

    inline void registerFlush()
    {
        static bool registered = false;
        if (!registered)
        {
            registered = true;
            std::atexit(flushAll);
        }
    }
}

#endif
