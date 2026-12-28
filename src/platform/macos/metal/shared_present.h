// macOS direct presentation: the Metal renderer leaves each finished picture in an IOSurface that the window's
// OpenGL context (raylib) draws, so the frame never goes through RAM. Host side: GSSharedPresent (gs_shared_present.h).
#pragma once

#import <Metal/Metal.h>

#include <cstdint>

namespace DisneySharedPresent {

// True once the window's OpenGL context was seen (CaptureHostContext) and PS2X_GS_DIRECT_PRESENT is not 0.
bool available();
// The renderer's context exists and will publish: the host draws published pictures from now on.
void activate();
// Encodes the copy of `source` (RGBA8) into a free slot; the caller commits `commands` right after. `source` nil
// publishes a blank picture. False when every slot is still busy: that picture is dropped.
bool publish(id<MTLDevice> device, id<MTLCommandBuffer> commands, id<MTLTexture> source, uint32_t width,
             uint32_t height, uint64_t renderSequence, uint32_t displayFbp, uint32_t sourceFbp, uint64_t vsyncTick);

} // namespace DisneySharedPresent
