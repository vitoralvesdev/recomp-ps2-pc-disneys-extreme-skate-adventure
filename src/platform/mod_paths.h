#pragma once
#if defined(_WIN32)
#include "windows/mod_paths.h"
#elif defined(__ANDROID__)
#include "android/mod_paths.h"
#else
#include "macos/mod_paths.h"
#endif
