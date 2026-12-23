// Offline compiler link boundaries. These methods must never run while
// decoding and generating C++. They are not linked into the game product.
#include "runtime/gs/gs_frontend.h"
#include "runtime/ps2_memory.h"
#include <stdexcept>
void GS::processGIFPacket(const uint8_t*,uint32_t) {
    throw std::logic_error("Offline compiler attempted to execute a GIF packet");
}
void PS2Memory::submitGifPacket(GifPathId,const uint8_t*,uint32_t,bool,bool) {
    throw std::logic_error("Offline compiler attempted to submit a GIF packet");
}
