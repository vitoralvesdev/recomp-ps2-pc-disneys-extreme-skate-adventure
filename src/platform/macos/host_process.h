#pragma once
#include <cstdint>
// The calls hang_diagnostics.h needs, with the names it expects.
#include <sys/stat.h>
#include <time.h>
#include <pthread.h>
struct DiagnosticFileTime {unsigned long low,high;};
inline unsigned long GetCurrentThreadId(){return static_cast<unsigned long>(reinterpret_cast<uintptr_t>(pthread_self()));}
inline void *GetCurrentThread(){return nullptr;}
inline unsigned long GetModuleFileNameA(void *,char *,unsigned long){return 0;}
inline int GetThreadTimes(void *,DiagnosticFileTime *,DiagnosticFileTime *,DiagnosticFileTime *kernel,DiagnosticFileTime *user){
 timespec t{};if(clock_gettime(CLOCK_THREAD_CPUTIME_ID,&t)!=0)return 0;
 const unsigned long long ticks=static_cast<unsigned long long>(t.tv_sec)*10000000ull+static_cast<unsigned long long>(t.tv_nsec)/100ull;
 kernel->low=0;kernel->high=0;user->low=static_cast<uint32_t>(ticks);user->high=static_cast<uint32_t>(ticks>>32);return 1;}
inline int _mkdir(const char *path){return ::mkdir(path,0755);}
