#include "button_icons_gs.h"
#include "ps2_runtime.h"
#include "ps2_recompiled_functions.h"
#include "hang_diagnostics.h"
#include "ps2_runtime_macros.h"
#include <cstdio>
void disneySampleOriginalPad(uint8_t*,R5900Context*,PS2Runtime*);
void entry_303910_0x303948(uint8_t*,R5900Context*,PS2Runtime*);
void FUN_00303948_0x303948(uint8_t*,R5900Context*,PS2Runtime*);
void FUN_00303968_0x303968(uint8_t*,R5900Context*,PS2Runtime*);
void FUN_00303a70_0x303a70(uint8_t*,R5900Context*,PS2Runtime*);
void FUN_00303bb0_0x303bb0(uint8_t*,R5900Context*,PS2Runtime*);
void FUN_00303d50_0x303d50(uint8_t*,R5900Context*,PS2Runtime*);
void FUN_00303d70_0x303d70(uint8_t*,R5900Context*,PS2Runtime*);
void FUN_00303d98_0x303d98(uint8_t*,R5900Context*,PS2Runtime*);
void FUN_00303f90_0x303f90(uint8_t*,R5900Context*,PS2Runtime*);
void entry_3040b8_0x3040f0(uint8_t*,R5900Context*,PS2Runtime*);
void FUN_003040f0_0x3040f0(uint8_t*,R5900Context*,PS2Runtime*);
void FUN_00304180_0x304180(uint8_t*,R5900Context*,PS2Runtime*);
void FUN_003041c0_0x3041c0(uint8_t*,R5900Context*,PS2Runtime*);
void FUN_00304210_0x304210(uint8_t*,R5900Context*,PS2Runtime*);
void FUN_00304260_0x304260(uint8_t*,R5900Context*,PS2Runtime*);
namespace {
void disneyOriginalInputEntry(uint8_t* ram,R5900Context* context,PS2Runtime* runtime) {
    if(context->pc==0x112770u)disneySampleOriginalPad(ram,context,runtime);
    FUN_00112770_0x112770(ram,context,runtime);
    if(DisneyHang::enabled())++DisneyHang::padDone;

}
// PS2Recomp needs 0x303fc0 as an entry point to branch past the copied prologue.
void disneyRelocatedExceptionReturn(uint8_t* ram,R5900Context* context,PS2Runtime* runtime) {
    context->pc=0x303fc0u;
    FUN_00303f90_0x303f90(ram,context,runtime);
}
}
namespace {
// Funcao de script GotoXboxDashboard: na versao de PS2 e um "return 1" vazio, referenciado so pela tabela
// de funcoes de script (0x2ffff4). O item "Quit Game" do menu principal (disc_overlay.cpp) a chama.
void disneyQuitGame(uint8_t*,R5900Context* context,PS2Runtime* runtime) {
    context->pc=getRegU32(context,31);
    SET_GPR_S32(context,2,1);
    std::fputs("[sair-do-jogo] saida pedida pelo menu principal\n",stderr);
    runtime->requestStop();
}
}
void registerDisneyNativeSaves(PS2Runtime&);
void registerDisneyNativeAudio(PS2Runtime&);
void registerDisneyTextHooks(PS2Runtime&); // idiomas_texto.cpp
void disneyNativeOccluderTest(uint8_t*,R5900Context*,PS2Runtime*); // native_visibility.cpp
void registerDisneyGuestEntries(PS2Runtime& runtime) {
    const auto registerRelocated = [&runtime](uint32_t sourceBase, uint32_t destinationBase,
                                               uint32_t sourceBegin, uint32_t sourceEnd,
                                               PS2Runtime::RecompiledFunction function) {
        const uint32_t address = sourceBegin - sourceBase + destinationBase;
        const uint32_t size = sourceEnd - sourceBegin;
        runtime.registerFunction(address, function);
        runtime.registerFunction(address | 0x80000000u, function);
        runtime.registerFunctionRange(sourceBegin, sourceEnd, function);
        runtime.registerFunctionRange(address, address + size, function);
        runtime.registerFunctionRange(address | 0x80000000u, (address | 0x80000000u) + size, function);
    };
    // InitAlarm copies this kernel block from 0x303910 to 0x80076000.
    registerRelocated(0x303910u, 0x76000u, 0x303910u, 0x303948u, &entry_303910_0x303948);
    registerRelocated(0x303910u, 0x76000u, 0x303948u, 0x303968u, &FUN_00303948_0x303948);
    registerRelocated(0x303910u, 0x76000u, 0x303968u, 0x303a70u, &FUN_00303968_0x303968);
    registerRelocated(0x303910u, 0x76000u, 0x303a70u, 0x303bb0u, &FUN_00303a70_0x303a70);
    registerRelocated(0x303910u, 0x76000u, 0x303bb0u, 0x303d50u, &FUN_00303bb0_0x303bb0);
    registerRelocated(0x303910u, 0x76000u, 0x303d50u, 0x303d70u, &FUN_00303d50_0x303d50);
    registerRelocated(0x303910u, 0x76000u, 0x303d70u, 0x303d98u, &FUN_00303d70_0x303d70);
    registerRelocated(0x303910u, 0x76000u, 0x303d98u, 0x303f90u, &FUN_00303d98_0x303d98);
    registerRelocated(0x303910u, 0x76000u, 0x303f90u, 0x303fccu, &FUN_00303f90_0x303f90);
    const uint32_t exceptionReturnEntry = 0x303fc0u - 0x303910u + 0x76000u;
    runtime.registerFunction(exceptionReturnEntry, &disneyRelocatedExceptionReturn);
    runtime.registerFunction(exceptionReturnEntry | 0x80000000u, &disneyRelocatedExceptionReturn);
    // The original kernel copies its TLB block from 0x3040b8 to 0x80075000.
    registerRelocated(0x3040b8u, 0x75000u, 0x3040b8u, 0x3040f0u, &entry_3040b8_0x3040f0);
    registerRelocated(0x3040b8u, 0x75000u, 0x3040f0u, 0x304180u, &FUN_003040f0_0x3040f0);
    registerRelocated(0x3040b8u, 0x75000u, 0x304180u, 0x3041c0u, &FUN_00304180_0x304180);
    registerRelocated(0x3040b8u, 0x75000u, 0x3041c0u, 0x304210u, &FUN_003041c0_0x3041c0);
    registerRelocated(0x3040b8u, 0x75000u, 0x304210u, 0x304260u, &FUN_00304210_0x304210);
    registerRelocated(0x3040b8u, 0x75000u, 0x304260u, 0x304390u, &FUN_00304260_0x304260);
 registerDisneyNativeSaves(runtime);
 registerDisneyNativeAudio(runtime);
 registerDisneyTextHooks(runtime);
 DisneyIcons::attachToGs(); // icones de botao conforme o aparelho
 runtime.registerFunction(0x112770u,&disneyOriginalInputEntry);
 runtime.registerFunction(0x23a188u,&disneyQuitGame);
 runtime.registerFunction(0x1624c0u,&disneyNativeOccluderTest);
 if (!runtime.hasFunction(0x1337c0u)) runtime.registerFunction(0x1337c0u, &entry_00133770_0x133770);
 if (!runtime.hasFunction(0x133844u)) runtime.registerFunction(0x133844u, &entry_00133820_0x133820);
 if (!runtime.hasFunction(0x1338ecu)) runtime.registerFunction(0x1338ecu, &entry_001338c8_0x1338c8);
 if (!runtime.hasFunction(0x133980u)) runtime.registerFunction(0x133980u, &entry_00133960_0x133960);
 if (!runtime.hasFunction(0x133a50u)) runtime.registerFunction(0x133a50u, &entry_00133a30_0x133a30);
 if (!runtime.hasFunction(0x133b04u)) runtime.registerFunction(0x133b04u, &entry_00133ae4_0x133ae4);
 if (!runtime.hasFunction(0x133bb8u)) runtime.registerFunction(0x133bb8u, &entry_00133b98_0x133b98);
 if (!runtime.hasFunction(0x133c68u)) runtime.registerFunction(0x133c68u, &entry_00133c48_0x133c48);
 if (!runtime.hasFunction(0x133d40u)) runtime.registerFunction(0x133d40u, &entry_00133d20_0x133d20);
 if (!runtime.hasFunction(0x133e04u)) runtime.registerFunction(0x133e04u, &entry_00133e04_0x133e04);
}

#include "ps2_stubs.h"
#include "../../tools/PS2Recomp/ps2xRuntime/src/lib/Kernel/Stubs/MemoryCard.h"
#include <filesystem>
#include <string>
void disneyMcDiagnoseFailure(const char*,const std::filesystem::path&,bool,int);
void disneyMcReportIntegrity(const std::filesystem::path&);
// SLUS_206.07 libmc functions identified by Ghidra, native-mc-*.txt.
// Replace SDK transport only. Game serialization/checksums/save state remain
// original code; no save-success flags or fabricated progress are written.
namespace {
// Request trace for the save screens: the [MC] Sync line printed right after
// each [mc-req] line carries that request's result.
enum class McLog { None, Path, PathFlags, Fd, FdSize };
void logMcRequest(const char* name,McLog kind,const uint8_t* ram,R5900Context* context) {
    if (kind==McLog::None) return;
    const uint32_t a0=getRegU32(context,4);
    if (kind==McLog::Fd) { std::fprintf(stderr,"[mc-req] %s fd=%u\n",name,a0); return; }
    if (kind==McLog::FdSize) {
        std::fprintf(stderr,"[mc-req] %s fd=%u buf=0x%x size=%d\n",name,a0,
                     getRegU32(context,5),static_cast<int32_t>(getRegU32(context,6)));
        return;
    }
    char path[129]{};
    const uint32_t address=getRegU32(context,6)&PS2_RAM_MASK;
    for (uint32_t i=0;i<128u && address+i<PS2_RAM_SIZE;++i) {
        const char c=static_cast<char>(ram[address+i]);
        if (c=='\0') break;
        path[i]=c;
    }
    if (kind==McLog::PathFlags)
        std::fprintf(stderr,"[mc-req] %s port=%u '%s' flags=0x%x\n",name,a0,path,getRegU32(context,7));
    else
        std::fprintf(stderr,"[mc-req] %s port=%u '%s'\n",name,a0,path);
}
struct McEntry { const char* name; McLog log; };
constexpr McEntry kMcEntries[]={
    {"Init",McLog::None},{"End",McLog::None},{"ChangeThreadPriority",McLog::None},
    {"GetSlotMax",McLog::None},{"Open",McLog::PathFlags},{"Close",McLog::Fd},
    {"Seek",McLog::FdSize},{"Read",McLog::FdSize},{"Write",McLog::FdSize},
    {"Sync",McLog::None},{"GetInfo",McLog::None},{"GetDir",McLog::Path},
    {"Chdir",McLog::Path},{"Format",McLog::None},{"Mkdir",McLog::Path},
    {"Delete",McLog::Path},{"Flush",McLog::Fd},{"SetFileInfo",McLog::Path},
    {"Rename",McLog::Path},{"Unformat",McLog::None},{"GetEntSpace",McLog::Path}};
std::string readMcGuestPath(const uint8_t* ram,uint32_t address) {
    std::string path;
    address&=PS2_RAM_MASK;
    for (uint32_t i=0;i<1024u && address+i<PS2_RAM_SIZE;++i) {
        const char c=static_cast<char>(ram[address+i]);
        if (c=='\0') break;
        path.push_back(c);
    }
    return path;
}
constexpr size_t kMcOpenId=4u;
constexpr size_t kMcDeleteId=15u;
template<void (*Handler)(uint8_t*,R5900Context*,PS2Runtime*),size_t Id>
void nativeMcSdk(uint8_t* ram,R5900Context* context,PS2Runtime* runtime) {
    context->pc=getRegU32(context,31);
    logMcRequest(kMcEntries[Id].name,kMcEntries[Id].log,ram,context);
    if constexpr (Id==kMcOpenId || Id==kMcDeleteId) {
        const uint32_t flags=getRegU32(context,7);
        const bool writeOpen=Id==kMcOpenId && (flags&0x40u)==0u && (flags&0x0302u)!=0u;
        const std::string guestPath=readMcGuestPath(ram,getRegU32(context,6));
        Handler(ram,context,runtime);
        if (Id==kMcOpenId && !writeOpen) return;
        const int32_t result=ps2_stubs::getMemoryCardDebugSnapshot().lastResult;
        if (result>=0 || (Id==kMcDeleteId && result==-4)) return;
        std::string relative=guestPath;
        if (relative.rfind("mc0:",0)==0 || relative.rfind("mc1:",0)==0) relative.erase(0,4);
        while (!relative.empty() && (relative.front()=='/' || relative.front()=='\\')) relative.erase(0,1);
        disneyMcDiagnoseFailure(kMcEntries[Id].name,PS2Runtime::getIoPaths().mcRoot/std::filesystem::u8path(relative),
                                Id==kMcOpenId,result);
        return;
    }
    Handler(ram,context,runtime);
}
}
void registerDisneyNativeSaves(PS2Runtime& runtime) {
    runtime.registerFunction(0x2be770u,&nativeMcSdk<ps2_stubs::sceMcInit,0>);
    runtime.registerFunction(0x2be928u,&nativeMcSdk<ps2_stubs::sceMcEnd,1>);
    runtime.registerFunction(0x2be998u,&nativeMcSdk<ps2_stubs::sceMcChangeThreadPriority,2>);
    runtime.registerFunction(0x2bea50u,&nativeMcSdk<ps2_stubs::sceMcGetSlotMax,3>);
    runtime.registerFunction(0x2beb18u,&nativeMcSdk<ps2_stubs::sceMcOpen,4>);
    runtime.registerFunction(0x2bec78u,&nativeMcSdk<ps2_stubs::sceMcClose,5>);
    runtime.registerFunction(0x2bed30u,&nativeMcSdk<ps2_stubs::sceMcSeek,6>);
    runtime.registerFunction(0x2bee98u,&nativeMcSdk<ps2_stubs::sceMcRead,7>);
    runtime.registerFunction(0x2befb0u,&nativeMcSdk<ps2_stubs::sceMcWrite,8>);
    runtime.registerFunction(0x2bf198u,&nativeMcSdk<ps2_stubs::sceMcSync,9>);
    runtime.registerFunction(0x2bf2d0u,&nativeMcSdk<ps2_stubs::sceMcGetInfo,10>);
    runtime.registerFunction(0x2bf4c0u,&nativeMcSdk<ps2_stubs::sceMcGetDir,11>);
    runtime.registerFunction(0x2bf690u,&nativeMcSdk<ps2_stubs::sceMcChdir,12>);
    runtime.registerFunction(0x2bf7d0u,&nativeMcSdk<ps2_stubs::sceMcFormat,13>);
    // The rest of libmc must also be native: the original bodies queue a SIF
    // RPC that the native sceMcSync never sees, so it answered -1 ("nothing
    // running") and the game reported Delete failed / left saves half-written.
    // sceMcMkdir is native too so Sync reports command 0x0B like the original
    // wrapper (which wrote 0x0B to libmc's command word at 0x301178).
    runtime.registerFunction(0x2bec40u,&nativeMcSdk<ps2_stubs::sceMcMkdir,14>);
    runtime.registerFunction(0x2bf8a0u,&nativeMcSdk<ps2_stubs::sceMcDelete,15>);
    runtime.registerFunction(0x2bf9b8u,&nativeMcSdk<ps2_stubs::sceMcFlush,16>);
    runtime.registerFunction(0x2bfa70u,&nativeMcSdk<ps2_stubs::sceMcSetFileInfo,17>);
    runtime.registerFunction(0x2bfc38u,&nativeMcSdk<ps2_stubs::sceMcRename,18>);
    runtime.registerFunction(0x2bfd90u,&nativeMcSdk<ps2_stubs::sceMcUnformat,19>);
    runtime.registerFunction(0x2bfe60u,&nativeMcSdk<ps2_stubs::sceMcGetEntSpace,20>);
    std::fprintf(stderr,"[native-save] Original libmc SDK connected to Windows filesystem\n");
    disneyMcReportIntegrity(PS2Runtime::getIoPaths().mcRoot);
}
