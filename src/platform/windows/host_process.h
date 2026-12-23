#pragma once
// Windows declarations used by hang_diagnostics.h, without <windows.h>.
#include <direct.h>
extern "C" __declspec(dllimport) unsigned long __stdcall GetCurrentThreadId(void);
extern "C" __declspec(dllimport) unsigned long __stdcall GetModuleFileNameA(void *, char *, unsigned long);
extern "C" __declspec(dllimport) void *__stdcall GetCurrentThread(void);
struct DiagnosticFileTime {unsigned long low,high;};
extern "C" __declspec(dllimport) int __stdcall GetThreadTimes(void *, DiagnosticFileTime *, DiagnosticFileTime *, DiagnosticFileTime *, DiagnosticFileTime *);
