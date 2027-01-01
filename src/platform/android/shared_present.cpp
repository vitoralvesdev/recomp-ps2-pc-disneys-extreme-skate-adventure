// Android has no GPU renderer yet, so there is never a shared picture: the window shows the frame copied through RAM.
#include "../../../native/original/graphics/gpu/gs_shared_present.h"

namespace GSSharedPresent
{
    void CaptureHostContext() {}
    void RestoreHostContext() {}
    bool Active() { return false; }
    bool Acquire(Frame&) { return false; }
    void ShutdownHost() {}
}
