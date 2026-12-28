#include "ps2_runtime.h"
#include "ps2_stubs.h"
#include "ps2_recompiled_functions.h"
#include "disc_overlay.h"
void FUN_002c4628_0x2c4628(uint8_t* ram, R5900Context* ctx, PS2Runtime* rt) { ctx->pc=getRegU32(ctx,31); ps2_stubs::scePadInit(ram,ctx,rt); }
void FUN_002c4768_0x2c4768(uint8_t* ram, R5900Context* ctx, PS2Runtime* rt) { ctx->pc=getRegU32(ctx,31); ps2_stubs::scePadInit2(ram,ctx,rt); }
void FUN_002c4808_0x2c4808(uint8_t* ram, R5900Context* ctx, PS2Runtime* rt) { ctx->pc=getRegU32(ctx,31); ps2_stubs::scePadEnd(ram,ctx,rt); }
void FUN_002c4888_0x2c4888(uint8_t* ram, R5900Context* ctx, PS2Runtime* rt) { ctx->pc=getRegU32(ctx,31); ps2_stubs::scePadPortOpen(ram,ctx,rt); }
void FUN_002c4a70_0x2c4a70(uint8_t* ram, R5900Context* ctx, PS2Runtime* rt) { ctx->pc=getRegU32(ctx,31); ps2_stubs::scePadPortClose(ram,ctx,rt); }
void FUN_002c4b28_0x2c4b28(uint8_t* ram, R5900Context* ctx, PS2Runtime* rt) { ctx->pc=getRegU32(ctx,31); ps2_stubs::scePadGetDmaStr(ram,ctx,rt); }
void FUN_002c4bd8_0x2c4bd8(uint8_t* ram, R5900Context* ctx, PS2Runtime* rt) { ctx->pc=getRegU32(ctx,31); ps2_stubs::scePadRead(ram,ctx,rt); }
void FUN_002c4c58_0x2c4c58(uint8_t* ram, R5900Context* ctx, PS2Runtime* rt) { ctx->pc=getRegU32(ctx,31); ps2_stubs::scePadGetState(ram,ctx,rt); }
void FUN_002c4d08_0x2c4d08(uint8_t* ram, R5900Context* ctx, PS2Runtime* rt) { ctx->pc=getRegU32(ctx,31); ps2_stubs::scePadSetReqState(ram,ctx,rt); }
void FUN_002c4d70_0x2c4d70(uint8_t* ram, R5900Context* ctx, PS2Runtime* rt) { ctx->pc=getRegU32(ctx,31); ps2_stubs::scePadGetReqState(ram,ctx,rt); }
void FUN_002c4df8_0x2c4df8(uint8_t* ram, R5900Context* ctx, PS2Runtime* rt) { ctx->pc=getRegU32(ctx,31); ps2_stubs::scePadInfoAct(ram,ctx,rt); }
void FUN_002c5038_0x2c5038(uint8_t* ram, R5900Context* ctx, PS2Runtime* rt) { ctx->pc=getRegU32(ctx,31); ps2_stubs::scePadInfoMode(ram,ctx,rt); }
void FUN_002c5170_0x2c5170(uint8_t* ram, R5900Context* ctx, PS2Runtime* rt) { ctx->pc=getRegU32(ctx,31); ps2_stubs::scePadSetMainMode(ram,ctx,rt); }
void FUN_002c5228_0x2c5228(uint8_t* ram, R5900Context* ctx, PS2Runtime* rt) { ctx->pc=getRegU32(ctx,31); ps2_stubs::scePadSetActDirect(ram,ctx,rt); }
void FUN_002c52e8_0x2c52e8(uint8_t* ram, R5900Context* ctx, PS2Runtime* rt) { ctx->pc=getRegU32(ctx,31); ps2_stubs::scePadSetActAlign(ram,ctx,rt); }
void FUN_002c53c0_0x2c53c0(uint8_t* ram, R5900Context* ctx, PS2Runtime* rt) { ctx->pc=getRegU32(ctx,31); ps2_stubs::scePadGetButtonMask(ram,ctx,rt); }
void FUN_002c5478_0x2c5478(uint8_t* ram, R5900Context* ctx, PS2Runtime* rt) { ctx->pc=getRegU32(ctx,31); ps2_stubs::scePadSetButtonInfo(ram,ctx,rt); }
void FUN_002c5528_0x2c5528(uint8_t* ram, R5900Context* ctx, PS2Runtime* rt) { ctx->pc=getRegU32(ctx,31); ps2_stubs::scePadInfoPressMode(ram,ctx,rt); }
void FUN_002c5588_0x2c5588(uint8_t* ram, R5900Context* ctx, PS2Runtime* rt) { ctx->pc=getRegU32(ctx,31); ps2_stubs::scePadEnterPressMode(ram,ctx,rt); }
void FUN_002c55e0_0x2c55e0(uint8_t* ram, R5900Context* ctx, PS2Runtime* rt) { ctx->pc=getRegU32(ctx,31); ps2_stubs::scePadExitPressMode(ram,ctx,rt); }
void FUN_002c5638_0x2c5638(uint8_t* ram, R5900Context* ctx, PS2Runtime* rt) { ctx->pc=getRegU32(ctx,31); ps2_stubs::scePadSetVrefParam(ram,ctx,rt); }
void FUN_002c5708_0x2c5708(uint8_t* ram, R5900Context* ctx, PS2Runtime* rt) { ctx->pc=getRegU32(ctx,31); ps2_stubs::scePadGetPortMax(ram,ctx,rt); }
void FUN_002c5770_0x2c5770(uint8_t* ram, R5900Context* ctx, PS2Runtime* rt) { ctx->pc=getRegU32(ctx,31); ps2_stubs::scePadGetSlotMax(ram,ctx,rt); }
void FUN_002c57d8_0x2c57d8(uint8_t* ram, R5900Context* ctx, PS2Runtime* rt) { ctx->pc=getRegU32(ctx,31); ps2_stubs::scePadGetModVersion(ram,ctx,rt); }
void FUN_002c5840_0x2c5840(uint8_t* ram, R5900Context* ctx, PS2Runtime* rt) { ctx->pc=getRegU32(ctx,31); ps2_stubs::scePadSetWarningLevel(ram,ctx,rt); }
void FUN_002c5f28_0x2c5f28(uint8_t* ram, R5900Context* ctx, PS2Runtime* rt) { ctx->pc=getRegU32(ctx,31); ps2_stubs::sceFsInit(ram,ctx,rt); }
void FUN_002c61c0_0x2c61c0(uint8_t* ram, R5900Context* ctx, PS2Runtime* rt) { ctx->pc=getRegU32(ctx,31); ps2_stubs::sceFsReset(ram,ctx,rt); }
void FUN_002c61f8_0x2c61f8(uint8_t* ram, R5900Context* ctx, PS2Runtime* rt) { ctx->pc=getRegU32(ctx,31); const uint32_t path=getRegU32(ctx,4); ps2_stubs::sceOpen(ram,ctx,rt); DisneyMods::onOpen(ram,path,static_cast<int32_t>(getRegU32(ctx,2))); }
void FUN_002c6480_0x2c6480(uint8_t* ram, R5900Context* ctx, PS2Runtime* rt) { ctx->pc=getRegU32(ctx,31); const int32_t fd=static_cast<int32_t>(getRegU32(ctx,4)); ps2_stubs::sceClose(ram,ctx,rt); DisneyMods::onClose(fd); }
void FUN_002c6600_0x2c6600(uint8_t* ram, R5900Context* ctx, PS2Runtime* rt) { ctx->pc=getRegU32(ctx,31); const int32_t fd=static_cast<int32_t>(getRegU32(ctx,4)); const int32_t whence=static_cast<int32_t>(getRegU32(ctx,6)); ps2_stubs::sceLseek(ram,ctx,rt); const int32_t end=static_cast<int32_t>(getRegU32(ctx,2)); const int32_t shown=DisneyMods::onSeek(fd,whence,end); if(shown!=end) setReturnS32(ctx,shown); }
void FUN_002c6838_0x2c6838(uint8_t* ram, R5900Context* ctx, PS2Runtime* rt) { ctx->pc=getRegU32(ctx,31); const int32_t fd=static_cast<int32_t>(getRegU32(ctx,4)); const uint32_t buf=getRegU32(ctx,5); ps2_stubs::sceRead(ram,ctx,rt); DisneyMods::onRead(ram,fd,buf,static_cast<int32_t>(getRegU32(ctx,2))); }
void FUN_002c6a98_0x2c6a98(uint8_t* ram, R5900Context* ctx, PS2Runtime* rt) { ctx->pc=getRegU32(ctx,31); ps2_stubs::sceWrite(ram,ctx,rt); }
void FUN_002c6d58_0x2c6d58(uint8_t* ram, R5900Context* ctx, PS2Runtime* rt) { ctx->pc=getRegU32(ctx,31); ps2_stubs::sceIoctl(ram,ctx,rt); }
void FUN_002cd648_0x2cd648(uint8_t* ram, R5900Context* ctx, PS2Runtime* rt) { ctx->pc=getRegU32(ctx,31); ps2_stubs::sceCdDelayThread(ram,ctx,rt); }
void FUN_002cd6b0_0x2cd6b0(uint8_t* ram, R5900Context* ctx, PS2Runtime* rt) { ctx->pc=getRegU32(ctx,31); ps2_stubs::sceCdCallback(ram,ctx,rt); }
void FUN_002ce130_0x2ce130(uint8_t* ram, R5900Context* ctx, PS2Runtime* rt) { ctx->pc=getRegU32(ctx,31); ps2_stubs::sceCdNcmdDiskReady(ram,ctx,rt); }
void FUN_002ce1c8_0x2ce1c8(uint8_t* ram, R5900Context* ctx, PS2Runtime* rt) { ctx->pc=getRegU32(ctx,31); ps2_stubs::sceCdSync(ram,ctx,rt); }
void FUN_002ce268_0x2ce268(uint8_t* ram, R5900Context* ctx, PS2Runtime* rt) { ctx->pc=getRegU32(ctx,31); ps2_stubs::sceCdSyncS(ram,ctx,rt); }
void FUN_002ce448_0x2ce448(uint8_t* ram, R5900Context* ctx, PS2Runtime* rt) { ctx->pc=getRegU32(ctx,31); ps2_stubs::sceCdInit(ram,ctx,rt); }
void FUN_002ce728_0x2ce728(uint8_t* ram, R5900Context* ctx, PS2Runtime* rt) { ctx->pc=getRegU32(ctx,31); ps2_stubs::sceCdDiskReady(ram,ctx,rt); }
void FUN_002ce910_0x2ce910(uint8_t* ram, R5900Context* ctx, PS2Runtime* rt) { ctx->pc=getRegU32(ctx,31); ps2_stubs::sceCdMmode(ram,ctx,rt); }
void FUN_002ce9e0_0x2ce9e0(uint8_t* ram, R5900Context* ctx, PS2Runtime* rt) { ctx->pc=getRegU32(ctx,31); if(DisneyMods::serveCdRead(ram,getRegU32(ctx,4),getRegU32(ctx,5),getRegU32(ctx,6))) { setReturnS32(ctx,1); return; } ps2_stubs::sceCdRead(ram,ctx,rt); }
void FUN_002d0280_0x2d0280(uint8_t* ram, R5900Context* ctx, PS2Runtime* rt) { ctx->pc=getRegU32(ctx,31); ps2_stubs::sceMpegInit(ram,ctx,rt); }
void FUN_002d0330_0x2d0330(uint8_t* ram, R5900Context* ctx, PS2Runtime* rt) { ctx->pc=getRegU32(ctx,31); ps2_stubs::sceMpegCreate(ram,ctx,rt); }
void FUN_002d0588_0x2d0588(uint8_t* ram, R5900Context* ctx, PS2Runtime* rt) { ctx->pc=getRegU32(ctx,31); ps2_stubs::sceMpegGetPicture(ram,ctx,rt); }
void FUN_002d06d0_0x2d06d0(uint8_t* ram, R5900Context* ctx, PS2Runtime* rt) { ctx->pc=getRegU32(ctx,31); ps2_stubs::sceMpegReset(ram,ctx,rt); }
void FUN_002d0728_0x2d0728(uint8_t* ram, R5900Context* ctx, PS2Runtime* rt) { ctx->pc=getRegU32(ctx,31); ps2_stubs::sceMpegClearRefBuff(ram,ctx,rt); }
void FUN_002d0780_0x2d0780(uint8_t* ram, R5900Context* ctx, PS2Runtime* rt) { ctx->pc=getRegU32(ctx,31); ps2_stubs::sceMpegAddCallback(ram,ctx,rt); }
void FUN_002d0db8_0x2d0db8(uint8_t* ram, R5900Context* ctx, PS2Runtime* rt) { ctx->pc=getRegU32(ctx,31); ps2_stubs::sceMpegFlush(ram,ctx,rt); }
void FUN_002d10a8_0x2d10a8(uint8_t* ram, R5900Context* ctx, PS2Runtime* rt) { ctx->pc=getRegU32(ctx,31); ps2_stubs::sceMpegDemuxPssRing(ram,ctx,rt); }
void FUN_002d13c0_0x2d13c0(uint8_t* ram, R5900Context* ctx, PS2Runtime* rt) { ctx->pc=getRegU32(ctx,31); ps2_stubs::sceMpegAddStrCallback(ram,ctx,rt); }
void FUN_002d1c28_0x2d1c28(uint8_t* ram, R5900Context* ctx, PS2Runtime* rt) { ctx->pc=getRegU32(ctx,31); ps2_stubs::sceCdBreak(ram,ctx,rt); }
void FUN_002d1ce0_0x2d1ce0(uint8_t* ram, R5900Context* ctx, PS2Runtime* rt) { ctx->pc=getRegU32(ctx,31); ps2_stubs::sceCdStop(ram,ctx,rt); }
void FUN_002d1fc0_0x2d1fc0(uint8_t* ram, R5900Context* ctx, PS2Runtime* rt) { ctx->pc=getRegU32(ctx,31); ps2_stubs::sceCdStInit(ram,ctx,rt); }
void FUN_002d1ff0_0x2d1ff0(uint8_t* ram, R5900Context* ctx, PS2Runtime* rt) { ctx->pc=getRegU32(ctx,31); ps2_stubs::sceCdStStart(ram,ctx,rt); }
void FUN_002d2028_0x2d2028(uint8_t* ram, R5900Context* ctx, PS2Runtime* rt) { ctx->pc=getRegU32(ctx,31); ps2_stubs::sceCdStSeekF(ram,ctx,rt); }
void FUN_002d2058_0x2d2058(uint8_t* ram, R5900Context* ctx, PS2Runtime* rt) { ctx->pc=getRegU32(ctx,31); ps2_stubs::sceCdStSeek(ram,ctx,rt); }
void FUN_002d2088_0x2d2088(uint8_t* ram, R5900Context* ctx, PS2Runtime* rt) { ctx->pc=getRegU32(ctx,31); ps2_stubs::sceCdStStop(ram,ctx,rt); }
void FUN_002d20c0_0x2d20c0(uint8_t* ram, R5900Context* ctx, PS2Runtime* rt) { ctx->pc=getRegU32(ctx,31); ps2_stubs::sceCdStRead(ram,ctx,rt); }
void FUN_002d2248_0x2d2248(uint8_t* ram, R5900Context* ctx, PS2Runtime* rt) { ctx->pc=getRegU32(ctx,31); ps2_stubs::sceCdStPause(ram,ctx,rt); }
void FUN_002d2298_0x2d2298(uint8_t* ram, R5900Context* ctx, PS2Runtime* rt) { ctx->pc=getRegU32(ctx,31); ps2_stubs::sceCdStResume(ram,ctx,rt); }
void FUN_002d22f0_0x2d22f0(uint8_t* ram, R5900Context* ctx, PS2Runtime* rt) { ctx->pc=getRegU32(ctx,31); ps2_stubs::sceCdStStat(ram,ctx,rt); }
void FUN_002d2338_0x2d2338(uint8_t* ram, R5900Context* ctx, PS2Runtime* rt) { ctx->pc=getRegU32(ctx,31); ps2_stubs::sceCdStream(ram,ctx,rt); }
void FUN_002d24a0_0x2d24a0(uint8_t* ram, R5900Context* ctx, PS2Runtime* rt) { ctx->pc=getRegU32(ctx,31); ps2_stubs::sceSifResetIop(ram,ctx,rt); }
void FUN_002d2608_0x2d2608(uint8_t* ram, R5900Context* ctx, PS2Runtime* rt) { ctx->pc=getRegU32(ctx,31); ps2_stubs::sceSifSyncIop(ram,ctx,rt); }
void FUN_002d2640_0x2d2640(uint8_t* ram, R5900Context* ctx, PS2Runtime* rt) { ctx->pc=getRegU32(ctx,31); ps2_stubs::sceSifRebootIop(ram,ctx,rt); }
void FUN_002d2a18_0x2d2a18(uint8_t* ram, R5900Context* ctx, PS2Runtime* rt) { ctx->pc=getRegU32(ctx,31); ps2_stubs::sceCdStatus(ram,ctx,rt); }
void FUN_002d5438_0x2d5438(uint8_t* ram, R5900Context* ctx, PS2Runtime* rt) { ctx->pc=getRegU32(ctx,31); ps2_stubs::sceCdGetError(ram,ctx,rt); }
void FUN_002d6730_0x2d6730(uint8_t* ram, R5900Context* ctx, PS2Runtime* rt) { ctx->pc=getRegU32(ctx,31); ps2_stubs::sceCdGetDiskType(ram,ctx,rt); }
void FUN_002d88e0_0x2d88e0(uint8_t* ram, R5900Context* ctx, PS2Runtime* rt) { ctx->pc=getRegU32(ctx,31); ps2_stubs::sceSifInitIopHeap(ram,ctx,rt); }
void FUN_002d8968_0x2d8968(uint8_t* ram, R5900Context* ctx, PS2Runtime* rt) { ctx->pc=getRegU32(ctx,31); ps2_stubs::sceSifAllocIopHeap(ram,ctx,rt); }
void FUN_002d8af0_0x2d8af0(uint8_t* ram, R5900Context* ctx, PS2Runtime* rt) { ctx->pc=getRegU32(ctx,31); ps2_stubs::sceSifLoadIopHeap(ram,ctx,rt); }
void FUN_002dc590_0x2dc590(uint8_t* ram, R5900Context* ctx, PS2Runtime* rt) { ctx->pc=getRegU32(ctx,31); ps2_stubs::sceCdReadClock(ram,ctx,rt); }
void FUN_002dc7b0_0x2dc7b0(uint8_t* ram, R5900Context* ctx, PS2Runtime* rt) { ctx->pc=getRegU32(ctx,31); ps2_stubs::sceCdReadChain(ram,ctx,rt); }
