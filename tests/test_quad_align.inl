#include "../src/host/ps2_ee_interpreter.h"

// The R5900 forces 16-byte alignment on a quadword access by discarding addr[3:0]; it
// never faults. FUN_002def58 (the game's memcpy) relies on that: it issues
// `lq $t0, 0($a1)`/`lq $t1, 0($a2)` with arbitrary pointers, splices the pair with
// `qfsrv` keyed on `mtsab` (sa = (addr & 0xF) * 8) and stores back with `sq`. A
// byte-exact 128-bit access therefore shifts every copied block by the misalignment, and
// the throw in PS2Memory::read128/write128 turned it into a guest address error the
// hardware cannot produce.
static void testQuadwordForcedAlignment(PS2Runtime &runtime, std::vector<uint8_t> &ram)
{
    check(runtime.memory().initialize(ram.size()), "quadword alignment test initialized");
    check(ram.size() >= 0x4100u, "test buffer covers the quadword window");
    std::memset(ram.data() + 0x4000, 0, 0x100);
    const unsigned long long lqBefore = Ps2Profile::lqTruncated.load();
    const unsigned long long sqBefore = Ps2Profile::sqTruncated.load();
    const uint32_t lqFirstBefore = Ps2Profile::lqTruncatedFirst.load();
    const uint32_t sqFirstBefore = Ps2Profile::sqTruncatedFirst.load();

    alignas(16) uint8_t pattern[32];
    uint8_t filled[16];
    uint8_t zeros[16];
    for (uint32_t i = 0; i < sizeof(pattern); ++i)
        pattern[i] = static_cast<uint8_t>(0x40u + i);
    std::memset(filled, 0xAA, sizeof(filled));
    std::memset(zeros, 0, sizeof(zeros));

    auto quad = [](const uint8_t *src) { return _mm_loadu_si128(reinterpret_cast<const __m128i *>(src)); };
    auto served = [](__m128i v, uint8_t *dst) { _mm_storeu_si128(reinterpret_cast<__m128i *>(dst), v); };
    alignas(16) uint8_t window[16];

    // RDRAM takes the fast path the recompiled LQ/SQ call for the memcpy's src/dst.
    std::memcpy(ram.data() + 0x4000, pattern, sizeof(pattern));
    served(Ps2FastRead128(ram.data(), 0x4008u), window);
    check(std::memcmp(window, pattern, 16) == 0,
          "Ps2FastRead128 at +8 serves the aligned quadword below, not the byte-exact window");
    Ps2FastWrite128(ram.data(), 0x4008u, quad(filled));
    check(std::memcmp(ram.data() + 0x4000, filled, 16) == 0,
          "Ps2FastWrite128 at +8 lands on the aligned quadword");
    check(std::memcmp(ram.data() + 0x4010, pattern + 16, 16) == 0,
          "Ps2FastWrite128 at +8 leaves the next quadword untouched");

    // Same through the macro the generated blocks use, so the address arithmetic of
    // ADD32(GPR_U32(...), 0) and the dispatch are covered as the game sees them. The
    // macros spell their context pointers `runtime`, `ctx` and `rdram`, which is exactly
    // how a recompiled function body declares them.
    auto macroRead = [](PS2Runtime *runtime, R5900Context *ctx, uint8_t *rdram) {
        return READ128(ADD32(GPR_U32(ctx, 5), 0));
    };
    auto macroWrite = [](PS2Runtime *runtime, R5900Context *ctx, uint8_t *rdram, __m128i value) {
        WRITE128(ADD32(GPR_U32(ctx, 5), 0), value);
    };
    R5900Context ctx;
    ctx.r[5] = _mm_cvtsi32_si128(0x4008);
    std::memcpy(ram.data() + 0x4000, pattern, sizeof(pattern));
    served(macroRead(&runtime, &ctx, ram.data()), window);
    check(std::memcmp(window, pattern, 16) == 0,
          "the READ128 macro truncates an unaligned LQ address like the EE");
    macroWrite(&runtime, &ctx, ram.data(), _mm_setzero_si128());
    check(std::memcmp(ram.data() + 0x4000, zeros, 16) == 0 &&
              std::memcmp(ram.data() + 0x4010, pattern + 16, 16) == 0,
          "the WRITE128 macro truncates an unaligned SQ address like the EE");

    // A special address takes PS2Memory::read128/write128, which is exactly where the
    // alignment throw used to surface as a guest address error. The operands stay off the
    // 16-byte boundary so the truncation lands on the quadword below rather than the next.
    const uint32_t scratch = PS2_SCRATCHPAD_BASE + 0x8u;
    check(PS2Runtime::isSpecialAddress(scratch), "scratchpad reaches the special-address path");
    runtime.memory().write128(scratch + 7u, quad(pattern));
    served(runtime.memory().read128(scratch + 4u), window);
    check(std::memcmp(window, pattern, 16) == 0,
          "read128 at an unaligned scratchpad address serves the quadword below instead of throwing");
    runtime.memory().write128(scratch + 3u, quad(filled));
    served(runtime.memory().read128(PS2_SCRATCHPAD_BASE), window);
    check(std::memcmp(window, filled, 16) == 0,
          "write128 at an unaligned scratchpad address lands on the aligned quadword instead of throwing");

    // The truncation is silent at runtime, so the counters are what a saved log can prove.
    check(Ps2Profile::lqTruncated.load() >= lqBefore + 3ull &&
              Ps2Profile::sqTruncated.load() >= sqBefore + 3ull,
          "every discarded low nibble is counted per direction");
    check(Ps2Profile::lqTruncatedFirst.load() == (lqFirstBefore ? lqFirstBefore : 0x4008u) &&
              Ps2Profile::sqTruncatedFirst.load() == 0x4008u,
          "the first truncated address of each direction is recorded");

    // The fallback interpreter used to discard addr[3:0] itself, before the macro, so an
    // interpreted quadword never reached the counter that proves the path fired. It now
    // takes the same route as a recompiled body: unaligned address in, aligned access out,
    // truncation counted.
    const uint32_t code = 0x00400000u;
    const uint32_t exitPc = 0x00001038u; // kernel segment: the interpreter's own stop condition
    check(runtime.canInterpretGuestCode(code), "the interpreter can run the test code page");
    auto lq = [](uint32_t rt, uint32_t rs, uint16_t off) {
        return (0x1Eu << 26) | (rs << 21) | (rt << 16) | off;
    };
    auto sq = [](uint32_t rt, uint32_t rs, uint16_t off) {
        return (0x1Fu << 26) | (rs << 21) | (rt << 16) | off;
    };
    uint32_t *words = reinterpret_cast<uint32_t *>(ram.data() + code);
    words[0] = lq(8, 9, 8);      // $t0 = quadword at 0x4008, which is the one at 0x4000
    words[1] = sq(8, 10, 0x18);  // store $t0 to 0x4018, which is the quadword at 0x4010
    words[2] = (31u << 21) | 8u; // jr $ra
    words[3] = 0u;
    std::memcpy(ram.data() + 0x4000, pattern, sizeof(pattern));
    std::memset(ram.data() + 0x4010, 0, 16);
    ctx.r[9] = _mm_cvtsi32_si128(0x4000);
    ctx.r[10] = _mm_cvtsi32_si128(0x4000);
    ctx.pc = code;
    SET_GPR_U32(&ctx, 31, exitPc);

    ps2InterpretGuestCode(ram.data(), &ctx, &runtime);

    R5900Context *const gpr = &ctx;
    served(GPR_VEC(gpr, 8), window);
    check(std::memcmp(window, pattern, 16) == 0,
          "an interpreted LQ serves the aligned quadword below the unaligned address");
    check(ram[0x4010] == pattern[0] && ram[0x4018] == pattern[8],
          "an interpreted SQ lands on the quadword below 0x4018, not at the byte-exact address");
    check(ram[0x4020] == 0 && std::memcmp(ram.data() + 0x4000, pattern, 16) == 0,
          "the interpreted SQ stays inside one quadword: 0x4020 untouched and the source intact");
    check(Ps2Profile::lqTruncated.load() >= lqBefore + 4ull &&
              Ps2Profile::sqTruncated.load() >= sqBefore + 4ull,
          "the interpreted truncations reach the same counters as the recompiled ones");

    std::printf("PASS: LQ/SQ force 16-byte alignment instead of faulting; no game launched\n");
}
