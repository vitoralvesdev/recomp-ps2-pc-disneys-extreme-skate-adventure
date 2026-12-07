#ifndef PS2X_COLLISION_TRACE_H
#define PS2X_COLLISION_TRACE_H

#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <string>
#include <system_error>
#include <unordered_set>
#include <vector>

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
        float query[4]{};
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
            "motion_x,motion_y,motion_z,motion_w,velocity_x,velocity_y,velocity_z,velocity_w,"
            "query_x,query_y,query_z,query_w");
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
                     "%.9g,%.9g,%.9g,%.9g,%.9g,%.9g,%.9g,%.9g\n",
                     static_cast<unsigned long long>(output.rows), row.stage, row.pc, row.ra,
                     row.a0, row.a1, row.a2, row.a3, row.sp, row.v0,
                     row.object, row.space, row.descriptor, row.value0, row.value1, row.value2,
                     row.position[0], row.position[1], row.position[2], row.position[3],
                     row.result[0], row.result[1], row.result[2], row.result[3],
                     row.motion[0], row.motion[1], row.motion[2], row.motion[3],
                     row.velocity[0], row.velocity[1], row.velocity[2], row.velocity[3],
                     row.query[0], row.query[1], row.query[2], row.query[3]);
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

// Lê um inteiro de largura menor sem depender de alinhamento: a RAM do convidado e little-endian
// igual ao host, entao basta recortar a palavra alinhada que contem o byte/meia-palavra.
inline uint32_t ps2CollisionPeek8(uint8_t *rdram, uint32_t address)
{
    uint32_t word = 0;
    if (!ps2CollisionRead32(rdram, address & ~3u, word))
        return 0;
    return (word >> ((address & 3u) * 8u)) & 0xFFu;
}

inline uint32_t ps2CollisionPeek16(uint8_t *rdram, uint32_t address)
{
    uint32_t word = 0;
    if (!ps2CollisionRead32(rdram, address & ~3u, word))
        return 0;
    return (word >> ((address & 2u) * 8u)) & 0xFFFFu;
}

inline void ps2TraceCollisionEvent(uint8_t *rdram, R5900Context *ctx, const char *stage,
                                   uint32_t object = 0, uint32_t space = 0, uint32_t descriptor = 0,
                                   uint32_t value0 = 0, uint32_t value1 = 0, uint32_t value2 = 0,
                                   uint32_t position = 0, uint32_t result = 0, uint32_t motion = 0,
                                   uint32_t caller = 0, uint32_t velocity = 0, uint32_t extra = 0)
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
    const uint32_t vectors[] = {position, result, motion, velocity, extra};
    float *destinations[] = {row.position, row.result, row.motion, row.velocity, row.query};
    for (int i = 0; i < 5; ++i)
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

// 0x10c354 e o retorno de FUN_00109f48, o teste que FUN_0010c228 executa para cada candidato do
// broadphase. FUN_00109f48 nao faz conta alguma em C++: ele carrega cinco float4 em VU0 ($a0->$vf4,
// $a1->$vf5, $a2/$a3/$t0 -> $vf6/$vf7/$vf8) e o veredito sai de $vi2 depois de vcallms 0x7E8, ou
// seja, o teste e microcodigo. Os cinco float4 sao recuperaveis aqui: $s0/$s1/$s2 sao os vertices
// (callee-saved), $s5 e o $a0 e o slot 0x88($sp) continua segurando o $a1 que foi carregado em
// 0x10c338. O candidato mora no snapshot do host, nao em RAM, entao quem chama re-passa o mesmo
// collisionCandidateAt do laco.
//
// Duas etapas, separadas pela direcao do raio (float4 em queryPtr):
//  - "triangle_test": raio praticamente vertical (componente horizontal <= 5% do comprimento). E o
//    caso que o chao exerce o tempo todo; so 1/256 das linhas e gravado. Colunas como antes:
//    value0 = pool, value1 = candidato, value2 = i0 | i1 << 8 | i2 << 16 (truncado em 8 bits).
//  - "triangle_test_oblique": qualquer outro raio (frontal, lateral, diagonal), TODOS os acertos e
//    erros. Aqui value0 e value2 mudam de sentido, porque pool e indices sao recuperaveis da RAM
//    (geometria+0x30 e o registro do candidato):
//      descriptor = flag de formato do indice (geometria+0x0A)
//      value0     = mascara de exclusao u16 em res+0x38 | (mascara de exigencia u16 em res+0x3A << 16)
//      value1     = indice do candidato
//      value2     = tipo u16 em registro+0 (metodo virtual 0x10BF28) | (atributo u16 em registro+2 << 16)
//    O filtro de camadas de FUN_00109c10 aceita quando (tipo & exclusao) == 0 e (~tipo & exigencia) == 0.
//    `res` e o $a3 de FUN_0010c228, guardado em 0x8C($sp) no prologo. O veredito do VU0 e a coluna v0.
inline void ps2TraceTriangleTest(uint8_t *rdram, R5900Context *ctx, uint32_t geometry,
                                 uint32_t candidate, uint32_t queryPtr)
{
    if (!Ps2CollisionTrace::traceRequested())
        return;
    bool oblique = true;
    uint32_t bitsX = 0;
    uint32_t bitsY = 0;
    uint32_t bitsZ = 0;
    if (ps2CollisionRead32(rdram, queryPtr, bitsX) && ps2CollisionRead32(rdram, ADD32(queryPtr, 4), bitsY) &&
        ps2CollisionRead32(rdram, ADD32(queryPtr, 8), bitsZ))
    {
        float dx = 0.0f;
        float dy = 0.0f;
        float dz = 0.0f;
        std::memcpy(&dx, &bitsX, sizeof(dx));
        std::memcpy(&dy, &bitsY, sizeof(dy));
        std::memcpy(&dz, &bitsZ, sizeof(dz));
        const float horizontal = dx * dx + dz * dz;
        const float total = horizontal + dy * dy;
        // Comprimento nulo ou NaN (comparacao falsa) conta como obliquo: nunca esconder o caso estranho.
        oblique = !(total > 0.0f) || horizontal > 0.0025f * total;
    }
    static thread_local uint32_t sampledVertical = 0;
    if (!oblique && (sampledVertical++ & 0xFFu) != 0u)
        return;
    const uint32_t flag = ps2CollisionPeek8(rdram, ADD32(geometry, 10));
    uint32_t indexBase = 0;
    uint32_t pool = 0;
    ps2CollisionRead32(rdram, ADD32(geometry, 12), indexBase);
    ps2CollisionRead32(rdram, ADD32(geometry, 48), pool);
    const uint32_t record = ADD32(indexBase, candidate * (flag ? 8u : 12u));
    if (oblique)
    {
        uint32_t result = 0;
        ps2CollisionRead32(rdram, ADD32(GPR_U32(ctx, 29), 0x8Cu), result);
        const uint32_t exclude = result ? ps2CollisionPeek16(rdram, ADD32(result, 0x38u)) : 0u;
        const uint32_t require = result ? ps2CollisionPeek16(rdram, ADD32(result, 0x3Au)) : 0u;
        const uint32_t type = ps2CollisionPeek16(rdram, record);
        const uint32_t attribute = ps2CollisionPeek16(rdram, ADD32(record, 2));
        ps2TraceCollisionEvent(rdram, ctx, "triangle_test_oblique", geometry, GPR_U32(ctx, 23), flag,
                               exclude | (require << 16), candidate, type | (attribute << 16),
                               GPR_U32(ctx, 16), GPR_U32(ctx, 17), GPR_U32(ctx, 18), 0, GPR_U32(ctx, 21),
                               queryPtr);
        return;
    }
    const uint32_t i0 = flag ? ps2CollisionPeek8(rdram, ADD32(record, 4))
                             : ps2CollisionPeek16(rdram, ADD32(record, 4));
    const uint32_t i1 = flag ? ps2CollisionPeek8(rdram, ADD32(record, 5))
                             : ps2CollisionPeek16(rdram, ADD32(record, 6));
    const uint32_t i2 = flag ? ps2CollisionPeek8(rdram, ADD32(record, 6))
                             : ps2CollisionPeek16(rdram, ADD32(record, 8));
    ps2TraceCollisionEvent(rdram, ctx, "triangle_test", geometry, GPR_U32(ctx, 23), flag, pool,
                           candidate, i0 | (i1 << 8) | (i2 << 16),
                           GPR_U32(ctx, 16), GPR_U32(ctx, 17), GPR_U32(ctx, 18), 0, GPR_U32(ctx, 21),
                           queryPtr);
}

// Listas de candidatos da consulta estatica (FUN_0010a038). Cada consulta grava uma linha resumo
// (value0 = contagem, value1 = hash, value2 = entradas em que o hospedeiro difere da RAM). O conteudo
// ("<stage>_entry") so e gravado na primeira vez que um hash aparece, para nao esgotar o teto de linhas:
//   object = ponteiro lido da RAM, value0 = indice, value1 = ponteiro que o hospedeiro entrega ao laco,
//   value2 = ponteiro da caixa (so na lista do espaco), position/result = caixa min/max.
struct Ps2CollisionListEntry
{
    uint32_t ram = 0;
    uint32_t host = 0;
    uint32_t box = 0;
};

inline void ps2TraceCandidateEntries(uint8_t *rdram, R5900Context *ctx, const char *stage,
                                     const char *entryStage, uint32_t base,
                                     const std::vector<Ps2CollisionListEntry> &entries)
{
    // FNV-1a sobre a base e os ponteiros; a mesma lista alternando entre consultas nao e regravada.
    uint32_t hash = 2166136261u;
    const auto mix = [&hash](uint32_t value) { hash = (hash ^ value) * 16777619u; };
    mix(base);
    uint32_t differences = 0;
    for (const Ps2CollisionListEntry &entry : entries)
    {
        mix(entry.ram);
        mix(entry.host);
        mix(entry.box);
        differences += entry.ram != entry.host ? 1u : 0u;
    }
    const uint32_t count = static_cast<uint32_t>(entries.size());
    // $ra do quadro de FUN_0010a038, salvo em 0x40($sp).
    uint32_t caller = 0;
    ps2CollisionRead32(rdram, ADD32(GPR_U32(ctx, 29), 0x40u), caller);
    ps2TraceCollisionEvent(rdram, ctx, stage, 0, base, 0, count, hash, differences, 0, 0, 0, caller);
    static thread_local std::unordered_set<uint32_t> seenSpace;
    static thread_local std::unordered_set<uint32_t> seenGrid;
    std::unordered_set<uint32_t> &seen = std::strcmp(stage, "space_list") == 0 ? seenSpace : seenGrid;
    if (!seen.insert(hash).second)
        return;
    for (uint32_t index = 0; index < count; ++index)
    {
        const Ps2CollisionListEntry &entry = entries[index];
        ps2TraceCollisionEvent(rdram, ctx, entryStage, entry.ram, base, hash, index, entry.host, entry.box,
                               entry.box, entry.box ? ADD32(entry.box, 16) : 0u, 0, caller);
    }
}

// 0x10a258: caminho sem grade. $s2 = espaco, $v0 = contagem (+0xFC4), pares {objeto, caixa} em +0x20.
inline void ps2TraceSpaceList(uint8_t *rdram, R5900Context *ctx)
{
    if (!Ps2CollisionTrace::traceRequested())
        return;
    const uint32_t space = GPR_U32(ctx, 18);
    // 501 pares cabem entre +0x20 e +0xFC0.
    const uint32_t count = GPR_U32(ctx, 2) < 501u ? GPR_U32(ctx, 2) : 501u;
    std::vector<Ps2CollisionListEntry> entries(count);
    for (uint32_t index = 0; index < count; ++index)
    {
        const uint32_t pair = ADD32(space, 0x20u + index * 8u);
        ps2CollisionRead32(rdram, pair, entries[index].ram);
        ps2CollisionRead32(rdram, ADD32(pair, 4), entries[index].box);
        // Este laco le a RAM direto, sem snapshot do hospedeiro.
        entries[index].host = entries[index].ram;
    }
    ps2TraceCandidateEntries(rdram, ctx, "space_list", "space_list_entry", space, entries);
}

// 0x10a338: caminho da grade. $s4 = lista terminada em zero devolvida por FUN_001ad6a0. Template para
// o header nao depender de PS2Runtime. spatialCandidateAt soma nos contadores de [collision-snapshot],
// entao `hits` fica inflado enquanto o trace esta ligado.
template <typename Runtime>
inline void ps2TraceGridList(uint8_t *rdram, R5900Context *ctx, Runtime *runtime)
{
    if (!Ps2CollisionTrace::traceRequested())
        return;
    const uint32_t list = GPR_U32(ctx, 20);
    std::vector<Ps2CollisionListEntry> entries;
    for (uint32_t index = 0; index < 1024u; ++index)
    {
        Ps2CollisionListEntry entry;
        const uint32_t address = ADD32(list, index * 4u);
        ps2CollisionRead32(rdram, address, entry.ram);
        entry.host = runtime->spatialCandidateAt(ctx, address, rdram);
        // O laco do jogo para no zero do hospedeiro.
        if (!entry.host)
            break;
        entries.push_back(entry);
    }
    ps2TraceCandidateEntries(rdram, ctx, "grid_list", "grid_list_entry", list, entries);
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
