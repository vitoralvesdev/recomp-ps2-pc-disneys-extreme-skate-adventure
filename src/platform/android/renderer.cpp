// Android: the port's GPU renderer on Vulkan (src/platform/android/vulkan), unless DISNEY_RENDERER=software or the
// device has no suitable driver.
#include "ps2_runtime.h"
#include "vulkan/gs_gl_vulkan.h"

#include <cstdlib>
#include <cstring>
#include <iostream>

std::unique_ptr<GSRasterBackend> makeDisneyNativeGpuBackend();

void selectDisneyRenderer(PS2Runtime& runtime)
{
    const char* renderer = std::getenv("DISNEY_RENDERER");
    if ((renderer && std::strcmp(renderer, "software") == 0) || !disneyVulkanUsable()) {
        std::cout << "[native-renderer] software renderer" << std::endl;
        return;
    }
    runtime.gs().setDebugHistoryPaused(true);
    runtime.gs().setRasterBackend(makeDisneyNativeGpuBackend());
    std::cout << "[native-renderer] Vulkan GPU renderer" << std::endl;
}
