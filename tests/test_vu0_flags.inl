// VU0 MAC/STATUS/CLIP flag semantics driven through the same helpers the
// generated micro blocks call. Layout is the PS2 VU manual's: FINM keeps four
// per-lane nibbles ordered O|U|S|Z from bit 15 down, FINH keeps Z/S/U/O in bits
// 3..0, I/D in 5..4 and the sticky copies ZS/SS/US/OS/IS/DS in 11..6.
template <VU1InterpreterAccess::FK K>
static __m128 vu0Fmac(VU1Interpreter &vu, Vu1FastCtx &ctx, uint64_t cycle, uint32_t dest, __m128 s, __m128 t, __m128 a, __m128 &normalized)
{
    return VU1InterpreterAccess::fmac<K>(vu, ctx, cycle, dest, s, t, a, normalized);
}

static void testVu0FlagRegisters()
{
    const unsigned previousCsr = _mm_getcsr();
    _mm_setcsr((previousCsr & ~0x6000u) | 0x6000u); // VU0 jobs run with round toward zero
    struct CsrGuard { unsigned previous; ~CsrGuard() { _mm_setcsr(previous); } } csrGuard{previousCsr};

    VU1Interpreter vu(VU1Interpreter::Unit::VU0);
    alignas(16) float norm[33][4] = {};
    Vu1FastCtx ctx{};
    ctx.norm = norm;
    __m128 normalized = _mm_setzero_ps();
    uint64_t cyc = 0;
    const __m128 vzero = _mm_setzero_ps();
    const __m128 vone = _mm_set1_ps(1.0f);

    // Overflow: 1e30 * 1e30 is far past the float range, so O is set in every
    // lane, the current flag and its sticky copy, while S stays clear.
    vu0Fmac<VU1InterpreterAccess::FK::Madd>(vu, ctx, cyc, 0xFu, _mm_set1_ps(1e30f), _mm_set1_ps(1e30f), vzero, normalized);
    VU1InterpreterAccess::commitStatus(vu, ctx, cyc + 64u);
    check((vu.state().mac & 0xF000u) == 0xF000u, "FMAC overflow sets the O nibble of MAC in every lane");
    check((vu.state().mac & 0x0FFFu) == 0u, "FMAC overflow leaves Z, S and U clear in MAC");
    check((vu.state().status & 0x008u) != 0u, "FMAC overflow sets the current O flag");
    check((vu.state().status & 0x200u) != 0u, "FMAC overflow latches sticky OS");

    // A clean result must not un-latch the sticky overflow: bits 6..11 are the
    // OR of every previous state until something writes the status register.
    cyc += 0x100u;
    vu0Fmac<VU1InterpreterAccess::FK::Madd>(vu, ctx, cyc, 0xFu, vone, vone, vone, normalized);
    VU1InterpreterAccess::commitStatus(vu, ctx, cyc + 64u);
    check(vu.state().mac == 0u, "an in-range FMAC clears every MAC nibble");
    check((vu.state().status & 0x00Fu) == 0u, "an in-range FMAC clears the current flags");
    check((vu.state().status & 0x200u) != 0u, "sticky OS survives a clean FMAC");

    // Exact zero: Z is set and it clears U and O for that result.
    cyc += 0x100u;
    vu0Fmac<VU1InterpreterAccess::FK::Madd>(vu, ctx, cyc, 0xFu, vzero, vone, vzero, normalized);
    VU1InterpreterAccess::commitStatus(vu, ctx, cyc + 64u);
    check((vu.state().mac & 0x000Fu) == 0x000Fu, "a zero FMAC result sets Z in every lane");
    check((vu.state().mac & 0x0F00u) == 0u, "a zero FMAC result clears U in MAC");
    check((vu.state().status & 0x004u) == 0u, "a zero FMAC result clears the current underflow flag");
    check((vu.state().status & 0x040u) != 0u, "a zero FMAC result latches sticky ZS");
    check((vu.state().status & 0x100u) == 0u, "an exact zero does not latch sticky US");
    check((vu.state().status & 0x200u) != 0u, "sticky OS still survives a zero result");

    // Underflow: 1e-20 * 1e-20 = 1e-40 has exponent field 0x0, so U is set and
    // the stored result flushes to zero, which also sets Z.
    cyc += 0x100u;
    vu0Fmac<VU1InterpreterAccess::FK::Madd>(vu, ctx, cyc, 0xFu, _mm_set1_ps(1e-20f), _mm_set1_ps(1e-20f), vzero, normalized);
    VU1InterpreterAccess::commitStatus(vu, ctx, cyc + 64u);
    check((vu.state().mac & 0x0F00u) == 0x0F00u, "an underflowing FMAC sets U in every lane");
    check((vu.state().status & 0x004u) != 0u, "an underflowing FMAC sets the current U flag");
    check((vu.state().status & 0x100u) != 0u, "an underflowing FMAC latches sticky US");
    check((vu.state().status & 0x200u) != 0u, "sticky OS still survives an underflow");

    // Sign: the manual takes S from bit 31 of the result.
    cyc += 0x100u;
    vu0Fmac<VU1InterpreterAccess::FK::Madd>(vu, ctx, cyc, 0xFu, _mm_set1_ps(-1.0f), vone, vzero, normalized);
    VU1InterpreterAccess::commitStatus(vu, ctx, cyc + 64u);
    check((vu.state().mac & 0x00F0u) == 0x00F0u, "a negative FMAC result sets S in every lane");
    check((vu.state().status & 0x002u) != 0u, "a negative FMAC result sets the current S flag");
    check((vu.state().status & 0x080u) != 0u, "a negative FMAC result latches sticky SS");

    // Writing the status register is the only way to clear the sticky flags.
    cyc += 0x100u;
    VU1InterpreterAccess::queueFssetAt(vu, ctx, cyc, 0x0u);
    VU1InterpreterAccess::commitStatus(vu, ctx, cyc + 64u);
    check((vu.state().status & 0xFC0u) == 0u, "FSSET clears the sticky flags");
    check((vu.state().status & 0x03Fu) == 0x002u, "FSSET leaves the current flags and I/D alone");
    cyc += 0x100u;
    vu0Fmac<VU1InterpreterAccess::FK::Madd>(vu, ctx, cyc, 0xFu, _mm_set1_ps(1e30f), _mm_set1_ps(1e30f), vzero, normalized);
    VU1InterpreterAccess::commitStatus(vu, ctx, cyc + 64u);
    check((vu.state().status & 0x200u) != 0u, "the flags start accumulating again after FSSET");

    // DIV-family invalid results. VSQRT takes IN from the operand sign bit, so
    // -0.0 flags it too, and VRSQRT adds the divide-by-zero flag to IN instead
    // of replacing it.
    cyc += 0x100u;
    VU1InterpreterAccess::sqrtOp(vu, ctx, cyc, -0.0f);
    VU1InterpreterAccess::commitStatus(vu, ctx, cyc + 64u);
    check(vu.state().q == 0.0f, "VSQRT of -0.0 returns zero");
    check((vu.state().status & 0x010u) != 0u, "VSQRT of a negative operand sets the current I flag");
    check((vu.state().status & 0x400u) != 0u, "VSQRT of a negative operand latches sticky IS");
    cyc += 0x100u;
    VU1InterpreterAccess::rsqrtOp(vu, ctx, cyc, 1.0f, -0.0f);
    VU1InterpreterAccess::commitStatus(vu, ctx, cyc + 64u);
    check((vu.state().status & 0x030u) == 0x030u, "VRSQRT with a negative zero radicand sets I and D together");
    check((vu.state().status & 0xC00u) == 0xC00u, "VRSQRT latches both I and D into the sticky flags");
    cyc += 0x100u;
    VU1InterpreterAccess::rsqrtOp(vu, ctx, cyc, 2.0f, 4.0f);
    VU1InterpreterAccess::commitStatus(vu, ctx, cyc + 64u);
    check(vu.state().q == 1.0f, "VRSQRT keeps the numerator: 2 / sqrt(4) is 1");
    // A valid divide replaces the current I/D pair, exactly like the 0xFCF mask
    // of the flush; only the sticky copies keep the earlier result.
    check((vu.state().status & 0x030u) == 0u, "a valid divide clears the current I and D flags");
    check((vu.state().status & 0xC00u) == 0xC00u, "a valid divide leaves sticky IS and DS latched");

    // CLIP holds up to four 6-bit results, newest in bits 5..0, ordered
    // -z +z -y +y -x +x, which is what the generated programs mask first.
    cyc += 0x100u;
    const __m128 extents = _mm_setr_ps(2.0f, 3.0f, 4.0f, 1.0f);
    VU1InterpreterAccess::clipOp(vu, ctx, cyc, extents, _mm_set1_ps(1.0f));
    VU1InterpreterAccess::commitClip(vu, ctx, cyc + 64u);
    check((vu.state().clip & 0x3Fu) == 0x15u, "VCLIP marks +x, +y and +z in the manual bit order");
    cyc += 0x100u;
    VU1InterpreterAccess::clipOp(vu, ctx, cyc, extents, vzero);
    VU1InterpreterAccess::commitClip(vu, ctx, cyc + 64u);
    check((vu.state().clip & 0x3Fu) == 0x15u, "a zero divisor compares against 0x007FFFFF");
    cyc += 0x100u;
    VU1InterpreterAccess::clipOp(vu, ctx, cyc, extents, _mm_set1_ps(-std::numeric_limits<float>::quiet_NaN()));
    VU1InterpreterAccess::commitClip(vu, ctx, cyc + 64u);
    check((vu.state().clip & 0x3Fu) == 0u, "a negative NaN divisor clips nothing because the bound uses the magnitude");
    check(((vu.state().clip >> 6) & 0x3Fu) == 0x15u && ((vu.state().clip >> 12) & 0x3Fu) == 0x15u,
          "VCLIP keeps the two previous results in the 24-bit window");
    check(vu.state().clip <= 0xFFFFFFu, "the clip window never exceeds its 24 bits");

    std::printf("PASS: VU0 MAC, STATUS and CLIP flag registers follow the PS2 VU manual; no game launched\n");
}

// VU0 has no rounding mode: ps2tek states that on the PS2 "the rounding mode is
// always forced to round-towards-zero".  Macro-mode instructions reach the host as
// SSE add/sub/mul plus the scalar divide, square root and integer conversion
// helpers, and those inherit the process MXCSR, which is round-to-nearest-even, so
// the helpers have to install the truncation themselves.  Every pair below is one
// ulp apart between the two modes and is checked against the truncated value.
static void testVu0MacroRounding()
{
    const unsigned previousCsr = _mm_getcsr();
    struct CsrGuard { unsigned previous; ~CsrGuard() { _mm_setcsr(previous); } } csrGuard{previousCsr};
    _mm_setcsr(previousCsr & ~0x6000u); // nearest, the way an EE thread leaves it

    auto lane0 = [](__m128 v) { return static_cast<uint32_t>(_mm_cvtsi128_si32(_mm_castps_si128(v))); };
    auto splat = [](uint32_t bits) { return _mm_castsi128_ps(_mm_set1_epi32(static_cast<int>(bits))); };
    auto bitsOf = [](float v) { return std::bit_cast<uint32_t>(v); };

    // 2^-24*(1+2^-23) + 2^-24*(1+2*2^-23) is 1.5 ulp past 2^-23: nearest steps up.
    const __m128 addA = splat(0x33800001u);
    const __m128 addB = splat(0x33800002u);
    check(lane0(_mm_add_ps(addA, addB)) == 0x34000002u, "the host MXCSR really rounds this pair to nearest");
    check(lane0(ps2_vadd(addA, addB)) == 0x34000001u, "VADD truncates toward zero");
    check(lane0(PS2_VADD(addA, addB)) == 0x34000001u, "the PS2_VADD macro truncates toward zero");
    check(lane0(ps2_vsub(splat(0xB3800001u), addB)) == 0xB4000001u, "VSUB truncates a negative result toward zero");
    check(lane0(ps2_vmul(splat(0x3FE00000u), splat(0x3F800001u))) == 0x3FE00001u, "VMUL truncates toward zero");

    volatile const float two = 2.0f, three = 3.0f, five = 5.0f;
    volatile const float mulA = std::bit_cast<float>(0x3FE00000u);
    volatile const float mulB = std::bit_cast<float>(0x3F800001u);
    check(bitsOf(Ps2VuDiv(two, three)) == 0x3F2AAAAAu, "VDIV truncates toward zero");
    check(bitsOf(Ps2VuSqrt(five)) == 0x400F1BBCu, "VSQRT truncates toward zero");
    check(bitsOf(Ps2VuRSqrt(five)) == 0x3EE4F92Fu, "VRSQRT truncates toward zero");
    check(lane0(Ps2VuIToF(_mm_set1_epi32(16777219), 1.0f)) == 0x4B800001u, "VITOF truncates the integer conversion");

    // The guard is local: the shared EE scalar helpers keep the rounding their own
    // FCSR models on the same operands, and the caller mode comes back, including
    // when a micro-mode loop already forced truncation for the whole program.
    check(bitsOf(ps2_fdiv(two, three)) == 0x3F2AAAABu, "ps2_fdiv still rounds the same pair to nearest");
    check(bitsOf(ps2_fmul(mulA, mulB)) == 0x3FE00002u, "ps2_fmul still rounds to nearest");
    check((_mm_getcsr() & 0x6000u) == 0u, "the guard hands the caller rounding mode back");
    _mm_setcsr((previousCsr & ~0x6000u) | 0x6000u);
    check(lane0(ps2_vadd(addA, addB)) == 0x34000001u, "the helpers still truncate inside a micro-mode loop");
    check((_mm_getcsr() & 0x6000u) == 0x6000u, "the guard restores a caller that already truncates");

    std::printf("PASS: VU0 macro-mode arithmetic truncates toward zero like the PS2; no game launched\n");
}
