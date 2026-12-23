#ifndef PS2_EXP_HOOKS_H
#define PS2_EXP_HOOKS_H

// Experiment 4 hook. Included only by the four recompiled functions that contain
// the game's VLQI/VSQI instructions, so the shared PCH stays untouched.
// Implemented in src/host/pc_runtime.cpp; a no-op unless DISNEY_EXPERIMENT=vlqi.

#include <cstdint>

struct R5900Context;

void ps2ExpVectorAccess(uint8_t *rdram, const R5900Context *ctx, uint32_t addr, const void *value16);

#endif
