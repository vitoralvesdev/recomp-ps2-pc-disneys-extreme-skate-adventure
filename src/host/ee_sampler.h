// Sampling profiler for the EE (game) thread, off unless DISNEY_EE_PROFILE is set. Implementation and the format of the
// output file are in ee_sampler.cpp; scripts/Resolver-Perfil-EE.py names the functions. No <windows.h> here: this header is
// included by pc_runtime.cpp, which also includes raylib.
#pragma once

namespace DisneyEeSampler
{
// threadHandle: native handle of the game thread (std::thread::native_handle()). Does nothing when the variable is unset.
void start(void *threadHandle);
// Writes the profile. Call before the game thread is joined; safe to call when start() did nothing.
void stop();
} // namespace DisneyEeSampler
