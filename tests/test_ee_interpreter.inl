#include "../src/host/ps2_ee_interpreter.h"

// The EE fallback interpreter is the only thing between a guest module linked
// out of a data file and a stopped thread, so it is tested the way a recompiled
// function would be: real instruction words in RAM, dispatched through the same
// lookup the scheduler uses. The gate matters as much as the execution: an
// address the analyzer already covers must still report a missing function,
// otherwise a wrong jump silently runs as interpreted code.
static void testEeInterpreterGate(PS2Runtime &runtime, std::vector<uint8_t> &ram)
{
    check(runtime.memory().initialize(ram.size()), "EE interpreter test initialized");
    const uint32_t dynamicCode = 0x00400000u;

    check(!runtime.hasFunction(dynamicCode), "no recompiled function covers the test window");
    check(runtime.canInterpretGuestCode(dynamicCode), "user RAM without a function is interpretable");
    check(runtime.canRunGuestCode(dynamicCode), "the dispatcher will hand that address to the interpreter");
    check(!runtime.canInterpretGuestCode(dynamicCode + 1u), "an unaligned address is never interpreted");
    // Below 1 MB is kernel RAM, and interrupt handlers return there: control
    // landing on such an address is a bug to report, not code to run.
    check(!runtime.canInterpretGuestCode(0x00001038u), "kernel addresses stay outside the interpreter");
    check(!runtime.canRunGuestCode(0x00001038u), "kernel addresses stay undispatchable");

    runtime.setEeInterpreterEnabled(false);
    check(!runtime.canInterpretGuestCode(dynamicCode), "DISNEY_NO_EE_INTERPRETER restores the missing-function path");
    check(!runtime.canRunGuestCode(dynamicCode), "a disabled interpreter leaves the gate empty");
    runtime.setEeInterpreterEnabled(true);
}

static void testEeInterpreterRunsGuestRamCode(PS2Runtime &runtime, std::vector<uint8_t> &ram)
{
    const uint32_t code = 0x00400000u;
    const uint32_t exitPc = 0x00001038u; // kernel segment: the interpreter's own stop condition
    uint32_t *words = reinterpret_cast<uint32_t *>(ram.data() + code);
    std::memset(ram.data() + 0x1000u, 0, 0x100u);

    auto addiu = [](uint32_t rt, uint32_t rs, uint16_t imm) {
        return (9u << 26) | (rs << 21) | (rt << 16) | imm;
    };
    auto sw = [](uint32_t rt, uint32_t rs, uint16_t off) {
        return (0x2Bu << 26) | (rs << 21) | (rt << 16) | off;
    };
    auto lw = [](uint32_t rt, uint32_t rs, uint16_t off) {
        return (0x23u << 26) | (rs << 21) | (rt << 16) | off;
    };
    auto bne = [](uint32_t rs, uint32_t rt, uint16_t offsetInstructions) {
        return (5u << 26) | (rs << 21) | (rt << 16) | offsetInstructions;
    };
    const uint32_t jrRa = (31u << 21) | 8u;

    // Branch offsets are relative to the delay slot, so a taken bne at word 7
    // with offset 3 lands on 0x20 + 12 = word 11 and leaves words 9 and 10 unreached.
    words[0] = addiu(2, 0, 7);      // v0 = 7
    words[1] = addiu(8, 0, 0x1000); // t0 -> 0x1000
    words[2] = sw(2, 8, 0);         // RAM[0x1000] = 7
    words[3] = lw(3, 8, 0);         // v1 = load-back
    words[4] = bne(2, 3, 3);        // equal: not taken
    words[5] = addiu(6, 0, 1);      // delay slot of the untaken branch
    words[6] = addiu(7, 0, 2);      // reached only because the branch was not taken
    words[7] = bne(7, 0, 3);        // $7 != 0: taken, target = 0x20 + 12 = word 11
    words[8] = addiu(4, 0, 11);     // delay slot of the taken branch
    words[9] = addiu(9, 0, 99);     // skipped by the taken branch
    words[10] = 0u;                 // nop, also skipped
    words[11] = jrRa;               // leaves through the gate
    words[12] = addiu(10, 0, 33);   // delay slot of the JR still runs

    R5900Context ctx;
    // GPR_U32/GPR_U64 paste their first argument directly into "x->r[i]" without
    // parenthesizing it, so GPR_U32(&ctx, 2) becomes &ctx->r[2]; read the registers
    // through a named pointer, the form every other test in this file uses.
    R5900Context *const gpr = &ctx;
    ctx.pc = code;
    SET_GPR_U32(&ctx, 31, exitPc);

    EeInterpreterStats &stats = eeInterpreterStats();
    const unsigned long long entriesBefore = stats.entries.load();
    const unsigned long long exitsBefore = stats.outOfRange.load() + stats.toRecompiled.load();

    PS2Runtime::RecompiledFunction fn = runtime.lookupFunction(code);
    check(fn != nullptr, "lookupFunction returns a handler for interpreted RAM");
    fn(ram.data(), &ctx, &runtime);

    check(GPR_U32(gpr, 2) == 7u, "ADDIU result survives the interpreted run");
    check(GPR_U32(gpr, 3) == 7u, "SW/LW round trip reaches the same RDRAM the recompiled code uses");
    check(GPR_U32(gpr, 6) == 1u, "the delay slot of an untaken branch runs");
    check(GPR_U32(gpr, 7) == 2u, "an untaken branch falls through to the next instruction");
    check(GPR_U32(gpr, 4) == 11u, "the delay slot of a taken branch runs");
    check(GPR_U32(gpr, 9) == 0u, "a taken branch skips over the code after its delay slot");
    check(GPR_U32(gpr, 10) == 33u, "the JR delay slot runs before the interpreter leaves");
    std::fprintf(stderr, "[ee-probe] pc=%08x want=%08x ra=%08x stop=%d\n", ctx.pc, exitPc,
                 GPR_U32(gpr, 31), (int)runtime.isStopRequested());
    check(ctx.pc == exitPc, "the interpreter stops at an address it may not run and leaves ctx->pc there");
    check(stats.entries.load() == entriesBefore + 1ull, "each interpreter entry is counted");
    check(stats.outOfRange.load() + stats.toRecompiled.load() == exitsBefore + 1ull,
          "the reason the stretch ended is counted");
}

static void testEeInterpreterConditionalMoves(PS2Runtime &runtime, std::vector<uint8_t> &ram)
{
    const uint32_t code = 0x00400100u;
    const uint32_t exitPc = 0x00001038u;
    uint32_t *words = reinterpret_cast<uint32_t *>(ram.data() + code);

    auto movz = [](uint32_t rd, uint32_t rs, uint32_t rt) {
        return (rs << 21) | (rt << 16) | (rd << 11) | 0x0Au;
    };
    auto movn = [](uint32_t rd, uint32_t rs, uint32_t rt) {
        return (rs << 21) | (rt << 16) | (rd << 11) | 0x0Bu;
    };
    const uint32_t jrRa = (31u << 21) | 8u;

    words[0] = movz(5, 6, 7); // $7 == 0: move
    words[1] = movn(8, 6, 9); // $9 != 0: move
    words[2] = movz(10, 6, 9); // $9 != 0: no move
    words[3] = jrRa;

    // Only the low doubleword is a conditional move's source or destination on
    // the R5900; the upper half of the target has to survive. ps2xRecomp emitted
    // a full 128-bit move here, which zeroes it.
    const __m128i source = _mm_set_epi64x(0x1122334455667788ll, (long long)0xDEADBEEFCAFEBABEull);
    R5900Context ctx;
    R5900Context *const gpr = &ctx;
    ctx.pc = code;
    ctx.r[6] = source;
    ctx.r[7] = _mm_set_epi64x(0, 0);
    ctx.r[9] = _mm_set_epi64x(0, 1);
    ctx.r[5] = _mm_set_epi64x((long long)0xAAAAAAAAAAAAAAAAll, (long long)0x5555555555555555ull);
    ctx.r[8] = _mm_set_epi64x((long long)0x7777777777777777ll, 0);
    ctx.r[10] = _mm_set_epi64x((long long)0x3333333333333333ll, (long long)0x4444444444444444ull);
    SET_GPR_U32(&ctx, 31, exitPc);

    ps2InterpretGuestCode(ram.data(), &ctx, &runtime);

    check(GPR_U64(gpr, 5) == 0xDEADBEEFCAFEBABEull, "MOVZ moves the low doubleword");
    check(static_cast<uint64_t>(PS2_EXTRACT_EPI64_1(ctx.r[5])) == 0xAAAAAAAAAAAAAAAAull,
          "MOVZ leaves the upper doubleword of the target alone");
    check(GPR_U64(gpr, 8) == 0xDEADBEEFCAFEBABEull, "MOVN moves the low doubleword");
    check(static_cast<uint64_t>(PS2_EXTRACT_EPI64_1(ctx.r[8])) == 0x7777777777777777ull,
          "MOVN leaves the upper doubleword of the target alone");
    check(GPR_U64(gpr, 10) == 0x4444444444444444ull, "MOVZ with a nonzero test register does not move");
}

// The MMI, LQC2/SQC2 and COP2 groups are what the game's own recompiled bodies
// emit (paddh 152 sites, pcpyld 97, qfsrv 84, lqc2 119, sqc2 100), so the
// interpreter has to decode them the same way: the group lives in funct, the
// operation in sa, and QFSRV takes its select from the SA register instead of
// the field. A wrong operand order here still runs without crashing, which is
// exactly why the expected lanes are written out instead of recomputed.
static void testEeInterpreterPackedAndVU0Ops(PS2Runtime &runtime, std::vector<uint8_t> &ram)
{
    const uint32_t code = 0x00400200u;
    const uint32_t exitPc = 0x00001038u;
    uint32_t *words = reinterpret_cast<uint32_t *>(ram.data() + code);

    auto mmi = [](uint32_t rs, uint32_t rt, uint32_t rd, uint32_t sa, uint32_t group) {
        return (0x1Cu << 26) | (rs << 21) | (rt << 16) | (rd << 11) | (sa << 6) | group;
    };
    auto packedShift = [](uint32_t rt, uint32_t rd, uint32_t sa, uint32_t funct) {
        return (0x1Cu << 26) | (rt << 16) | (rd << 11) | (sa << 6) | funct;
    };
    auto cop2 = [](uint32_t fmt, uint32_t rt, uint32_t rd) {
        return (0x12u << 26) | (fmt << 21) | (rt << 16) | (rd << 11);
    };
    auto lqc2 = [](uint32_t rt, uint32_t rs, uint16_t off) {
        return (0x36u << 26) | (rs << 21) | (rt << 16) | off;
    };
    auto sqc2 = [](uint32_t rt, uint32_t rs, uint16_t off) {
        // OPCODE_SQC2 is the R5900 override of SDC2, which ps2xRecomp sets to 0x3E.
        return (0x3Eu << 26) | (rs << 21) | (rt << 16) | off;
    };
    const uint32_t jrRa = (31u << 21) | 8u;

    words[0] = mmi(8, 9, 2, 0x04, 0x08);  // paddh $2, $8, $9
    words[1] = mmi(8, 9, 3, 0x1A, 0x08);  // pextlb $3, $8, $9
    words[2] = mmi(8, 9, 4, 0x12, 0x08);  // pextlw $4, $8, $9
    words[3] = mmi(8, 9, 5, 0x06, 0x08);  // pcgth $5, $8, $9
    words[4] = mmi(8, 9, 6, 0x09, 0x08);  // psubb $6, $8, $9
    words[5] = mmi(10, 11, 7, 0x1B, 0x28); // qfsrv $7, $10, $11 (select from SA, not 0x1B)
    words[6] = mmi(0, 1, 15, 0x1B, 0x08);  // ppacb $15, $0, $1
    words[7] = packedShift(12, 12, 1, 0x36); // psrlh $12, $12, 1
    words[8] = packedShift(13, 13, 1, 0x37); // psrah $13, $13, 1
    words[9] = packedShift(14, 14, 1, 0x34); // psllh $14, $14, 1
    words[10] = cop2(6, 16, 1);  // ctc2 $vi1, $16
    words[11] = cop2(6, 16, 0);  // ctc2 $vi0, $16 -> ignored
    words[12] = cop2(2, 17, 1);  // cfc2 $17, $vi1
    words[13] = cop2(5, 18, 6);  // qmtc2 $vf6, $18
    words[14] = cop2(1, 19, 6);  // qmfc2 $19, $vf6
    words[15] = lqc2(7, 20, 8);  // vf7 = quadword at 0x4008, which is the one at 0x4000
    words[16] = sqc2(7, 20, 0x18); // store vf7 to 0x4018, which is the quadword at 0x4010
    words[17] = jrRa;

    alignas(16) uint8_t source[16];
    for (uint32_t i = 0; i < 16; ++i)
        source[i] = static_cast<uint8_t>(0xF0u + i);
    std::memcpy(ram.data() + 0x4000, source, sizeof(source));
    std::memset(ram.data() + 0x4010, 0, 16);

    R5900Context ctx;
    R5900Context *const gpr = &ctx;
    ctx.pc = code;
    ctx.sa = 16u; // MTSA result: a two-byte splice, the form FUN_002def58 uses
    // Written with _mm_set_epi64x rather than _mm_set_epi16: MSVC declares that
    // intrinsic with char arguments, so a 0x7FFF operand would arrive truncated.
    ctx.r[8] = _mm_set_epi64x((long long)0x0008000700060005ull, (long long)0x0004000300020001ull);
    ctx.r[9] = _mm_set_epi64x((long long)0x7FFF000000000000ull, (long long)0x000000000000FFFFull);
    ctx.r[10] = _mm_set_epi64x((long long)0xF0E1D2C3B4A59687ull, (long long)0x1F1E1D1C1B1A1918ull);
    ctx.r[11] = _mm_set_epi64x((long long)0xB7A6958473625140ull, (long long)0x0F0E0D0C0B0A0908ull);
    ctx.r[1] = _mm_set_epi64x((long long)0x1817161514131211ull, (long long)0x0807060504030201ull);
    ctx.r[12] = _mm_set1_epi16((short)0x8001);
    ctx.r[13] = _mm_set1_epi16((short)0x8001);
    ctx.r[14] = _mm_set1_epi16((short)0x8001);
    ctx.r[16] = _mm_set_epi32(0, 0, 0, 0x12345678);
    ctx.r[18] = _mm_set_epi64x((long long)0xCCCCCCCCCCCCCCCCll, (long long)0xAAAAAAAAAAAAAAAAll);
    ctx.r[20] = _mm_set_epi32(0, 0, 0, 0x00004000);
    ctx.vi[0] = 0x0F0F;
    SET_GPR_U32(&ctx, 31, exitPc);

    ps2InterpretGuestCode(ram.data(), &ctx, &runtime);

    const __m128i paddh = GPR_VEC(gpr, 2);
    check(_mm_extract_epi16(paddh, 0) == 0 && (uint16_t)_mm_extract_epi16(paddh, 7) == 0x8007u,
          "paddh wraps the overflowing halfwords instead of saturating them");
    const __m128i pextlb = GPR_VEC(gpr, 3);
    check((uint8_t)_mm_extract_epi8(pextlb, 0) == 0xFF && _mm_extract_epi8(pextlb, 1) == 1 &&
              (uint8_t)_mm_extract_epi8(pextlb, 2) == 0xFF && _mm_extract_epi8(pextlb, 3) == 0,
          "pextlb interleaves the low bytes in the operand order ps2xRecomp emits");
    const __m128i pextlw = GPR_VEC(gpr, 4);
    check(_mm_extract_epi32(pextlw, 0) == (int)0xFFFF && _mm_extract_epi32(pextlw, 1) == 0x00020001,
          "pextlw takes the low words with the same operand order as the recompiled body");
    const __m128i pcgth = GPR_VEC(gpr, 5);
    check((uint16_t)_mm_extract_epi16(pcgth, 0) == 0xFFFF && _mm_extract_epi16(pcgth, 3) == 0xFFFF &&
              _mm_extract_epi16(pcgth, 7) == 0,
          "pcgth fills whole lanes where rs is greater than rt");
    const __m128i psubb = GPR_VEC(gpr, 6);
    check((uint8_t)_mm_extract_epi8(psubb, 0) == 0x02 && (uint8_t)_mm_extract_epi8(psubb, 1) == 0x01,
          "psubb subtracts byte-wise with wrap, not by halfword");
    const __m128i qfsrv = GPR_VEC(gpr, 7);
    check((uint8_t)_mm_extract_epi8(qfsrv, 0) == 0x0A && (uint8_t)_mm_extract_epi8(qfsrv, 6) == 0x40 &&
              (uint8_t)_mm_extract_epi8(qfsrv, 14) == 0x18 && (uint8_t)_mm_extract_epi8(qfsrv, 15) == 0x19,
          "qfsrv shifts the rt:rs pair right by the SA register, not by the sa field");
    // ps2_ppacb is the composition the recompiled bodies get: the eight even bytes of
    // rt fill the low doubleword and the even bytes of rs the upper one, so byte 4 is
    // $1's byte 8 (0x11) and the $0 operand zeroes the top half.
    const __m128i ppacb = GPR_VEC(gpr, 15);
    check((uint8_t)_mm_extract_epi8(ppacb, 0) == 0x01 && (uint8_t)_mm_extract_epi8(ppacb, 4) == 0x11 &&
              static_cast<uint64_t>(PS2_EXTRACT_EPI64_1(ppacb)) == 0ull,
          "ppacb gathers the even bytes of rt and takes the zero half from $0");
    check((uint16_t)_mm_extract_epi16(GPR_VEC(gpr, 12), 0) == 0x4000,
          "psrlh shifts each halfword logically");
    check((uint16_t)_mm_extract_epi16(GPR_VEC(gpr, 13), 0) == 0xC000,
          "psrah keeps the sign of each halfword");
    check((uint16_t)_mm_extract_epi16(GPR_VEC(gpr, 14), 0) == 0x0002,
          "psllh drops the carried-out bit of each halfword");
    check(ctx.vi[1] == 0x5678, "ctc2 truncates to the 16-bit VI register");
    check(ctx.vi[0] == 0x0F0F, "ctc2 to VI0 stays ignored as the translator does");
    check(GPR_U32(gpr, 17) == 0x5678u, "cfc2 reads the VI register back");
    check(GPR_U64(gpr, 19) == 0xAAAAAAAAAAAAAAAAull,
          "qmtc2 then qmfc2 round-trips VU0 vf through the interpreted path");
    check(_mm_extract_epi8(GPR_VEC(gpr, 7), 0) == (uint8_t)0x0A,
          "the SQC2 source still holds the QFSRV result after the store");
    check(ram[0x4000] == 0xF0 && ram[0x4007] == 0xF7, "the interpreter leaves the source quadword alone");
    check(std::memcmp(ram.data() + 0x4010, source, sizeof(source)) == 0,
          "LQC2 then SQC2 move the quadword through vf even when the store address is unaligned");
    std::printf("PASS: interpreted MMI/LQC2/SQC2/COP2 match the recompiled bodies; no game launched\n");
}
