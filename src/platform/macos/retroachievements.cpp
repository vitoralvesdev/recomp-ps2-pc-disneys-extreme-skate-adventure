// Plataformas sem a implementacao WinHTTP/BCrypt: o jogo roda sem RetroAchievements.
#include "../../host/retroachievements.h"

#include <cstdio>

namespace DisneyCheevos {

void initialize(uint8_t*, uint8_t*, const std::filesystem::path&)
{
    std::fprintf(stderr, "[cheevos] RetroAchievements is not available on this platform yet\n");
}
void shutdown() {}
void onVBlank() {}
void hostTick() {}
std::vector<Notification> drainNotifications() { return {}; }

} // namespace DisneyCheevos
