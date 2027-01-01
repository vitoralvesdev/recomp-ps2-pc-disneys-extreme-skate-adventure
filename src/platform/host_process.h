#pragma once
#if defined(_WIN32)
#include "windows/host_process.h"
#elif defined(__ANDROID__)
#include "android/host_process.h"
#else
#include "macos/host_process.h"
#endif
