#pragma once

#include <atomic>
#include <cstdint>

struct R5900Context;
class PS2Runtime;

// Fallback EE execution for code that has no recompiled function: modules the
// game links out of data files and overlays it builds in RAM while running.
// Same signature as a recompiled function, so PS2Runtime::lookupFunction can
// hand it out and every existing caller (scheduler, guest branches) dispatches
// it unchanged. It returns with ctx->pc set when control reaches recompiled
// code, leaves the range it may run, a scheduler checkpoint is due, or a call
// into recompiled code unwinds.
void ps2InterpretGuestCode(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime);

// An interpreted stretch changes behaviour without changing any register the
// session log already prints, so the interpreter reports its own entry count
// and why each stretch ended. "Never entered" has to stay distinguishable from
// "entered and got the game further".
struct EeInterpreterStats
{
    std::atomic<unsigned long long> entries{0};
    std::atomic<unsigned long long> instructions{0};
    std::atomic<unsigned long long> toRecompiled{0}; // handed back to a recompiled function
    std::atomic<unsigned long long> outOfRange{0};   // reached an address it may not run
    std::atomic<unsigned long long> checkpoint{0};   // yielded to the scheduler
    std::atomic<unsigned long long> unwound{0};      // left during a cooperative unwind
    std::atomic<uint32_t> firstPc{0};
};

EeInterpreterStats &eeInterpreterStats();
void logEeInterpreterStats();
