#pragma once

#include "runtime/gs/gs_types.h"

#include <cstdint>

// Host hook, called after each chunk of a host-to-local transfer (with the GS state lock held). Returning a buffer of
// rrw*rrh PSMT8 texels replaces the transferred image with it. Used for the port's button icons. Kept apart from
// gs_frontend.h so that adding it does not rebuild every recompiled function.
using GSImageUploadHook = const uint8_t *(*)(const GSBitBltBuf &, const GSTrxPos &, const GSTrxReg &,
                                             const uint8_t *data, uint32_t sizeBytes);
void gsSetImageUploadHook(GSImageUploadHook hook);
