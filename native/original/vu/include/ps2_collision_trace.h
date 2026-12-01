#ifndef PS2X_COLLISION_TRACE_H
#define PS2X_COLLISION_TRACE_H

#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <string>
#include <system_error>

#include "runtime/ps2_exp_trace.h"
#include "runtime/ps2_memory.h"

namespace Ps2CollisionTrace
{
    struct Row
    {
        const char *stage = "";
        uint32_t pc = 0;
        uint32_t ra = 0;
        uint32_t a0 = 0;
        uint32_t a1 = 0;
        uint32_t a2 = 0;
        uint32_t a3 = 0;
        uint32_t sp = 0;
        uint32_t v0 = 0;
        uint32_t object = 0;
        uint32_t space = 0;
        uint32_t descriptor = 0;
        uint32_t value0 = 0;
        uint32_t value1 = 0;
        uint32_t value2 = 0;
        float position[4]{};
        float result[4]{};
        float motion[4]{};
        float velocity[4]{};
    };

    inline Ps2Exp::Stream &eventStream()
    {
        static Ps2Exp::Stream stream;
        return stream;
    }

    // `DISNEY_EXPERIMENT=collision` e o nome historico usado nas receitas de teste.
    inline bool aliasRequested(const char *value)
    {
        return value != nullptr && *value != '\0' && std::strcmp(value, "0") != 0;
    }

    inline bool traceRequested()
    {
        static const bool enabled = []() -> bool
        {
            if (Ps2Exp::on(Ps2Exp::kCollision))
                return true;
            return aliasRequested(std::getenv("DISNEY_COLLISION_TRACE")) ||
                   aliasRequested(std::getenv("DISNEY_COLLISION_ENTRY"));
        }();
        return enabled;
    }

    inline std::string outputPath()
    {
        return std::string(Ps2Exp::outputDir()) + "/collision-events.csv";
    }

    // Cria todos os niveis ausentes: Ps2Exp::outputDir() so tenta o ultimo, e um caminho
    // relativo a outra pasta de trabalho falha em silencio, sem CSV e sem aviso.
    inline bool ensureOutputDirectory(const std::string &dir, std::string &failed)
    {
        failed.clear();
        const std::filesystem::path target(dir);
        std::error_code ec;
        std::filesystem::create_directories(target, ec);
        if (ec)
        {
            failed = dir + ": " + ec.message();
            return false;
        }
        if (!std::filesystem::is_directory(target, ec) || ec)
        {
            failed = dir + ": " + (ec ? ec.message() : std::string("not a directory"));
            return false;
        }
        return true;
    }

    inline void flush()
    {
        Ps2Exp::Stream &stream = eventStream();
        Ps2Exp::flushStream(stream);
        if (stream.skipped)
        {
            std::fprintf(stderr, "[collision] truncated rows: %llu\n",
                         static_cast<unsigned long long>(stream.skipped));
        }
    }

    // Windows nao remove um diretorio com arquivo aberto; a captura precisa fechar antes.
    inline void closeStream()
    {
        flush();
        Ps2Exp::Stream &stream = eventStream();
        if (stream.file)
        {
            std::fclose(stream.file);
            stream.file = nullptr;
        }
    }

    inline void log(const Row &row)
    {
        static bool registered = false;
        if (!registered)
        {
            registered = true;
            std::atexit(flush);
        }
        static bool directoryPrepared = false;
        if (!directoryPrepared)
        {
            directoryPrepared = true;
            std::string failed;
            if (!ensureOutputDirectory(Ps2Exp::outputDir(), failed))
            {
                std::fprintf(stderr, "[collision] trace directory unavailable: %s\n",
                             failed.c_str());
            }
        }
        Ps2Exp::Stream &output = Ps2Exp::stream(eventStream(), "collision-events",
            "seq,stage,pc,ra,a0,a1,a2,a3,sp,v0,object,space,descriptor,value0,value1,value2,"
            "position_x,position_y,position_z,position_w,result_x,result_y,result_z,result_w,"
            "motion_x,motion_y,motion_z,motion_w,velocity_x,velocity_y,velocity_z,velocity_w");
        if (!output.file)
        {
            static bool reported = false;
            if (!reported)
            {
                reported = true;
                const std::string path = outputPath();
                std::fprintf(stderr, "[collision] trace output unavailable: %s (%s)\n",
                             path.c_str(), std::strerror(errno));
            }
            return;
        }
        if (!Ps2Exp::admit(output))
            return;
        std::fprintf(output.file,
                     "%llu,%s,0x%08x,0x%08x,0x%08x,0x%08x,0x%08x,0x%08x,0x%08x,0x%08x,"
                     "0x%08x,0x%08x,0x%08x,0x%08x,0x%08x,0x%08x,"
                     "%.9g,%.9g,%.9g,%.9g,%.9g,%.9g,%.9g,%.9g,%.9g,%.9g,%.9g,%.9g,"
                     "%.9g,%.9g,%.9g,%.9g\n",
                     static_cast<unsigned long long>(output.rows), row.stage, row.pc, row.ra,
                     row.a0, row.a1, row.a2, row.a3, row.sp, row.v0,
                     row.object, row.space, row.descriptor, row.value0, row.value1, row.value2,
                     row.position[0], row.position[1], row.position[2], row.position[3],
                     row.result[0], row.result[1], row.result[2], row.result[3],
                     row.motion[0], row.motion[1], row.motion[2], row.motion[3],
                     row.velocity[0], row.velocity[1], row.velocity[2], row.velocity[3]);
    }
}

inline bool ps2CollisionRead32(uint8_t *rdram, uint32_t address, uint32_t &bits)
{
    if (!rdram)
        return false;
    uint32_t offset = 0;
    bool scratch = false;
    if (!ps2ResolveGuestPointer(address, offset, scratch) || scratch || offset > PS2_RAM_SIZE - 4u)
        return false;
    std::memcpy(&bits, rdram + offset, sizeof(bits));
    return true;
}

inline uint32_t ps2CollisionStateAt(uint8_t *rdram, uint32_t object, uint32_t fieldOffset, uint32_t stateOffset)
{
    uint32_t state = 0;
    if (!ps2CollisionRead32(rdram, ADD32(object, fieldOffset), state))
        return 0;
    return ADD32(state, stateOffset);
}

inline uint32_t ps2CollisionFloatBits(float value)
{
    uint32_t bits;
    std::memcpy(&bits, &value, sizeof(bits));
    return bits;
}

inline void ps2TraceCollisionEvent(uint8_t *rdram, R5900Context *ctx, const char *stage,
                                   uint32_t object = 0, uint32_t space = 0, uint32_t descriptor = 0,
                                   uint32_t value0 = 0, uint32_t value1 = 0, uint32_t value2 = 0,
                                   uint32_t position = 0, uint32_t result = 0, uint32_t motion = 0,
                                   uint32_t caller = 0, uint32_t velocity = 0)
{
    if (!Ps2CollisionTrace::traceRequested())
        return;
    Ps2CollisionTrace::Row row;
    row.stage = stage;
    row.pc = ctx->pc;
    row.ra = caller ? caller : GPR_U32(ctx, 31);
    row.a0 = GPR_U32(ctx, 4);
    row.a1 = GPR_U32(ctx, 5);
    row.a2 = GPR_U32(ctx, 6);
    row.a3 = GPR_U32(ctx, 7);
    row.sp = GPR_U32(ctx, 29);
    row.v0 = GPR_U32(ctx, 2);
    row.object = object;
    row.space = space;
    row.descriptor = descriptor;
    row.value0 = value0;
    row.value1 = value1;
    row.value2 = value2;
    const uint32_t vectors[] = {position, result, motion, velocity};
    float *destinations[] = {row.position, row.result, row.motion, row.velocity};
    for (int i = 0; i < 4; ++i)
    {
        if (!vectors[i])
            continue;
        for (int lane = 0; lane < 4; ++lane)
        {
            uint32_t bits = 0;
            if (ps2CollisionRead32(rdram, vectors[i] + lane * 4u, bits))
                std::memcpy(&destinations[i][lane], &bits, sizeof(bits));
        }
    }
    Ps2CollisionTrace::log(row);
}

inline void ps2TraceVuCollision(uint8_t *rdram, R5900Context *ctx, const char *stage)
{
    if (!Ps2CollisionTrace::traceRequested())
        return;
    static thread_local uint32_t call = 0;
    const uint32_t index = call++;
    if (!ctx->vi[2] && (index & 0xFFu) != 0)
        return;
    ps2TraceCollisionEvent(rdram, ctx, stage, 0, 0, 0,
                           ctx->vi[2], ps2CollisionFloatBits(_mm_cvtss_f32(ctx->vu0_vf[17])), index,
                           GPR_U32(ctx, 4), 0, GPR_U32(ctx, 5));
}

#endif
