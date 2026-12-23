// SLUS_206.07 FUN_001624c0: is the sphere at $a0 (x,y,z) with radius $f12 hidden by one of the active occluders?
// If so, add $a1 to the counter of the first one that hides it. Returns 1/0 in $v0.
//
// When 0x2FD40C is set the game answers this with VU0 microprogram 0x458. That runs tens of thousands of times per
// second, so it is done here in plain float code instead. FUN_001616f8 builds the records in RDRAM and only then
// copies their planes to VU0 memory, so reading RDRAM sees the same data. The VU0 operation order and rounding
// (toward zero) are kept: a record hides the sphere when, for all five planes,
// (((d + r) + nx*x) + ny*y) + nz*z has its sign bit set.
#include "ps2_runtime.h"
#include "ps2_runtime_macros.h"
#include <cmath>
#include <cstring>
#if defined(USE_SSE2NEON)
#include "sse2neon.h"
#else
#include <xmmintrin.h>
#endif

void FUN_001624c0_0x1624c0(uint8_t*,R5900Context*,PS2Runtime*);

#ifdef _MSC_VER
#pragma fenv_access(on)
#endif

void disneyNativeOccluderTest(uint8_t* rdram,R5900Context* ctx,PS2Runtime* runtime) {
    constexpr uint32_t kEntry=0x1624c0u;
    constexpr uint32_t kCount=0x2FD408u;   // active occluders
    constexpr uint32_t kUseVu0=0x2FD40Cu;  // set while the game owns VU0 for this test
    constexpr uint32_t kRecords=0x365CC0u; // 0x70 bytes each: five planes at +0x10, counter at +0x60
    // Without VU0 the original body already takes its own scalar path.
    if (ctx->pc!=kEntry || FAST_READ32(kUseVu0)==0u) {
        FUN_001624c0_0x1624c0(rdram,ctx,runtime);
        return;
    }
    const auto asFloat=[](uint32_t bits) { float value; std::memcpy(&value,&bits,sizeof(value)); return value; };
    const uint32_t center=getRegU32(ctx,4); // may be in the scratchpad
    const uint32_t increment=getRegU32(ctx,5);
    const float x=asFloat(READ32(center));
    const float y=asFloat(READ32(center+4u));
    const float z=asFloat(READ32(center+8u));
    const float radius=ctx->f[12];
    const uint32_t count=FAST_READ32(kCount);

    const unsigned previousCsr=_mm_getcsr();
    _mm_setcsr(previousCsr|0x6000u);
    uint32_t hidden=0u;
    for (uint32_t index=0u; index<count && !hidden; ++index) {
        const uint32_t record=kRecords+index*0x70u;
        bool inside=true;
        for (uint32_t plane=0u; plane<5u && inside; ++plane) {
            const uint32_t address=record+0x10u+plane*0x10u;
            float side=asFloat(FAST_READ32(address+12u))+radius;
            side+=asFloat(FAST_READ32(address))*x;
            side+=asFloat(FAST_READ32(address+4u))*y;
            side+=asFloat(FAST_READ32(address+8u))*z;
            inside=std::signbit(side);
        }
        if (inside) {
            const uint32_t total=FAST_READ32(record+0x60u)+increment;
            FAST_WRITE32(record+0x60u,total);
            hidden=1u;
        }
    }
    _mm_setcsr(previousCsr);

    setReturnU32(ctx,hidden);
    ctx->pc=getRegU32(ctx,31);
}
