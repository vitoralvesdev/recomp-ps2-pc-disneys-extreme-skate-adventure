#pragma once
#include <cstdlib>

// Diagnostic flags are process settings supplied before runtime startup.
// Read each once: getenv locks and scans the CRT environment, including
// when tracing is disabled. Keep it out of VU/GIF/IRQ hot paths.
namespace disney::diagnostic_flags {
inline bool traceVu() {
    static const bool enabled = std::getenv("DISNEY_AOT_TRACE_VU") != nullptr;
    return enabled;
}
inline bool traceKick() {
    static const bool enabled = std::getenv("DISNEY_AOT_TRACE_KICK") != nullptr;
    return enabled;
}
inline bool traceChain() {
    static const bool enabled = std::getenv("DISNEY_AOT_TRACE_CHAIN") != nullptr;
    return enabled;
}
inline bool portDiagnostics() {
    static const bool enabled = std::getenv("DISNEY_PORT_DIAGNOSTICS") != nullptr;
    return enabled;
}
inline bool hangDiagnostics() {
    static const bool enabled = std::getenv("DISNEY_HANG_DIAGNOSTICS") != nullptr;
    return enabled;
}
// Opt-out for the EE fallback interpreter: with the variable present, code
// without a recompiled function keeps reporting missing instead of running.
inline bool noEeInterpreter() {
    static const bool disabled = std::getenv("DISNEY_NO_EE_INTERPRETER") != nullptr;
    return disabled;
}
// Opt-in gate that withholds an interrupt while the guest CPU has interrupts
// disabled in Cop0 Status. Off by default: guest contexts that never wrote
// Status would lose every handler and the run would hang instead of slow down.
inline bool irqStatusGate() {
    static const bool enabled = std::getenv("DISNEY_IRQ_STATUS_GATE") != nullptr;
    return enabled;
}
}
