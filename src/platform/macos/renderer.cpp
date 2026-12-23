// macOS: the port's GPU renderer on Metal (src/platform/macos/metal), unless DISNEY_RENDERER=software.
#include "ps2_runtime.h"
#include <cstdlib>
#include <cstring>
#include <iostream>

std::unique_ptr<GSRasterBackend> makeDisneyNativeGpuBackend();

void selectDisneyRenderer(PS2Runtime& runtime)
{
    if (const char* renderer = std::getenv("DISNEY_RENDERER"); !renderer || std::strcmp(renderer, "software") != 0)
    {
        runtime.gs().setDebugHistoryPaused(true);
        runtime.gs().setRasterBackend(makeDisneyNativeGpuBackend());
        std::cout << "[native-renderer] Metal GPU renderer (DISNEY_RENDERER=software disables)" << std::endl;
    }
}
