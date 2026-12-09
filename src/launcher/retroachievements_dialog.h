#pragma once

#include "common.h"

namespace ds {

// Modal window of the launcher's "Conquistas" card: RetroAchievements login, logout and the
// hardcore switch. Returns true when the stored account changed.
bool showRetroAchievementsDialog(HWND owner, HINSTANCE instance, UINT dpi);

} // namespace ds
