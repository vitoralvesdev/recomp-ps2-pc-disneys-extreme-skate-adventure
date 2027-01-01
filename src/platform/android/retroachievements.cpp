// RetroAchievements is not available on Android yet: the module stays inert.
#include "../../host/retroachievements.h"

namespace DisneyCheevos {

void initialize(uint8_t*, uint8_t*, const std::filesystem::path&) {}
void shutdown() {}
void onVBlank() {}
void hostTick() {}
std::vector<Notification> drainNotifications() { return {}; }
void drawOverlay(int, int) {}
void releaseOverlaySounds() {}

namespace detail {
std::string ps2Hash(const std::string&, const std::vector<uint8_t>&) { return {}; }
} // namespace detail

} // namespace DisneyCheevos
