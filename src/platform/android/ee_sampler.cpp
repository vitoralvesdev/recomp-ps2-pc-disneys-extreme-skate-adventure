// The sampling profiler relies on Windows thread APIs; elsewhere it does nothing.
#include "../../host/ee_sampler.h"

namespace DisneyEeSampler
{
void start(void *) {}
void stop() {}
} // namespace DisneyEeSampler
