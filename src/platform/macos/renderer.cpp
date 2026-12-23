// macOS stops at OpenGL 4.1, so the GPU renderer is not built yet: the runtime keeps its software renderer.
#include "ps2_runtime.h"
#include <iostream>

void selectDisneyRenderer(PS2Runtime&)
{
    std::cout << "[native-renderer] not available on macOS yet; using the software renderer" << std::endl;
}
