#include "ps2_runtime.h"
#include "Stubs/MPEG.h"
#include "Syscalls/System.h"
#include "Stubs/SIF.h"
#include "runtime/ee_scheduler.h"
#include "bedroom_collision_fixture.h"
#include <vector>
#include <stdexcept>
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <cstring>
#include <array>
#include <sstream>
#include <string>
#include <filesystem>
#if defined(DISNEY_TEST_ORIGINAL_AOT)
#include "ps2_vu1_impl.inl"
#include <limits>
#include <chrono>
#include "ps2_runtime_macros.h"
#include "ps2_collision_trace.h"
#endif
extern const uint32_t g_ps2RecompiledFunctionTableBase=0x1000u;
extern const uint32_t g_ps2RecompiledFunctionTableEnd=0x1040u;
extern const uint32_t g_ps2RecompiledFunctionTableSlotCount=16u;
PS2Runtime::RecompiledFunction g_ps2RecompiledFunctionTable[16] = {};
static bool visited=false;
static void yieldAtEntry(uint8_t*,R5900Context* ctx,PS2Runtime*) { visited=true; setReturnU32(ctx,0x1au); }
static void returnNormally(uint8_t*,R5900Context* ctx,PS2Runtime*) { visited=true; ctx->pc=getRegU32(ctx,31); }
static void sparseHandler(uint8_t*,R5900Context* ctx,PS2Runtime*) { ctx->pc=getRegU32(ctx,31); }
static void check(bool condition,const char* label) { if(!condition){std::fprintf(stderr,"FAIL: %s\n",label);std::exit(1);} }
#if defined(DISNEY_TEST_ORIGINAL_AOT)
void FUN_00109f48_0x109f48(uint8_t*,R5900Context*,PS2Runtime*);
void FUN_00109c10_0x109c10(uint8_t*,R5900Context*,PS2Runtime*);
void FUN_0010c228_0x10c228(uint8_t*,R5900Context*,PS2Runtime*);
void FUN_0010c908_0x10c908(uint8_t*,R5900Context*,PS2Runtime*);
void FUN_0010cfa8_0x10cfa8(uint8_t*,R5900Context*,PS2Runtime*);
void FUN_0010b698_0x10b698(uint8_t*,R5900Context*,PS2Runtime*);
void FUN_0010ce18_0x10ce18(uint8_t*,R5900Context*,PS2Runtime*);
void sub_0010D8A8_0x10d8a8(uint8_t*,R5900Context*,PS2Runtime*);
void sub_0010C610_0x10c610(uint8_t*,R5900Context*,PS2Runtime*);
void sub_0010C648_0x10c648(uint8_t*,R5900Context*,PS2Runtime*);
void FUN_0010ceb8_0x10ceb8(uint8_t*,R5900Context*,PS2Runtime*);
void FUN_001000c0_0x1000c0(uint8_t*,R5900Context*,PS2Runtime*);
void FUN_00100670_0x100670(uint8_t*,R5900Context*,PS2Runtime*);
void FUN_00100760_0x100760(uint8_t*,R5900Context*,PS2Runtime*);
void FUN_0010dd88_0x10dd88(uint8_t*,R5900Context*,PS2Runtime*);
void FUN_0010df40_0x10df40(uint8_t*,R5900Context*,PS2Runtime*);
void FUN_0010e6d8_0x10e6d8(uint8_t*,R5900Context*,PS2Runtime*);
void FUN_0010e7d8_0x10e7d8(uint8_t*,R5900Context*,PS2Runtime*);
void FUN_00197450_0x197450(uint8_t*,R5900Context*,PS2Runtime*);
void entry_0010c2b8_0x10c2b8(uint8_t*,R5900Context*,PS2Runtime*);
void entry_0010c300_0x10c300(uint8_t*,R5900Context*,PS2Runtime*);
void entry_0010c334_0x10c334(uint8_t*,R5900Context*,PS2Runtime*);
void entry_0010c498_0x10c498(uint8_t*,R5900Context*,PS2Runtime*);
void entry_0010c4ac_0x10c4ac(uint8_t*,R5900Context*,PS2Runtime*);
void entry_0010c9f8_0x10c9f8(uint8_t*,R5900Context*,PS2Runtime*);
void entry_0010ca40_0x10ca40(uint8_t*,R5900Context*,PS2Runtime*);
void entry_0010ca74_0x10ca74(uint8_t*,R5900Context*,PS2Runtime*);
void entry_0010cc5c_0x10cc5c(uint8_t*,R5900Context*,PS2Runtime*);
void entry_0010cc78_0x10cc78(uint8_t*,R5900Context*,PS2Runtime*);
void entry_303910_0x303948(uint8_t*,R5900Context*,PS2Runtime*);
void entry_3040b8_0x3040f0(uint8_t*,R5900Context*,PS2Runtime*);
void FUN_003040f0_0x3040f0(uint8_t*,R5900Context*,PS2Runtime*);
void FUN_00304180_0x304180(uint8_t*,R5900Context*,PS2Runtime*);
void FUN_003041c0_0x3041c0(uint8_t*,R5900Context*,PS2Runtime*);
void FUN_00304210_0x304210(uint8_t*,R5900Context*,PS2Runtime*);
void FUN_00304260_0x304260(uint8_t*,R5900Context*,PS2Runtime*);
void FUN_00303f90_0x303f90(uint8_t*,R5900Context*,PS2Runtime*);
void FUN_002d2b90_0x2d2b90(uint8_t*,R5900Context*,PS2Runtime*);
void FUN_002d3848_0x2d3848(uint8_t*,R5900Context*,PS2Runtime*);
void FUN_002d3888_0x2d3888(uint8_t*,R5900Context*,PS2Runtime*);
void FUN_001624c0_0x1624c0(uint8_t*,R5900Context*,PS2Runtime*);
void disneyNativeOccluderTest(uint8_t*,R5900Context*,PS2Runtime*);
static void checkVu0Constant(const R5900Context& context,const char* label) {
 const __m128i actual=_mm_castps_si128(context.vu0_vf[0]);
 check(_mm_movemask_epi8(_mm_cmpeq_epi32(actual,_mm_set_epi32(0x3f800000,0,0,0)))==0xffff,label);
}
static void testVu0Normalization(PS2Runtime& runtime,std::vector<uint8_t>& ram) {
 struct Sample { uint32_t input[4]; uint32_t output[4]; };
 const Sample samples[] = {
  {{0xc4e130fcu,0xc11baa70u,0xc2aca27au,0x3f800000u},{0x80000000u,0x80000000u,0x80000000u,0u}},
  {{0xc3a46830u,0xbfb6fe40u,0x4240b8bau,0x3f800000u},{0x80000000u,0x80000000u,0u,0u}},
 };
 for(const auto& sample:samples) {
  const auto& input=sample.input;
  const auto normalize=[&](R5900Context& context) {
   std::memcpy(ram.data()+0x1000,input,sizeof(input));
   context.r[4]=_mm_cvtsi32_si128(0x1000); context.r[5]=_mm_cvtsi32_si128(0x1000); context.r[31]=_mm_cvtsi32_si128(0x2000);
   FUN_002d2b90_0x2d2b90(ram.data(),&context,&runtime);
  };
  R5900Context broken;
  broken.vu0_vf[0]=_mm_setzero_ps();
  normalize(broken);
  float out[4];
  std::memcpy(out,ram.data()+0x1000,sizeof(out));
  check(broken.vu0_q==0.0f && out[0]==0.0f && out[1]==0.0f && out[2]==0.0f,"zero VF0 reproduces recorded failure");
  check(std::memcmp(ram.data()+0x1000,sample.output,sizeof(sample.output))==0,"zero VF0 reproduces recorded output bits");
  R5900Context context;
  checkVu0Constant(context,"fresh context initializes constant VF0");
  normalize(context);
  float in[4];
  std::memcpy(in,input,sizeof(in)); std::memcpy(out,ram.data()+0x1000,sizeof(out));
  check(context.vu0_q>0.0f,"fresh context normalizes recorded nonzero vector");
  const float length=std::sqrt(in[0]*in[0]+in[1]*in[1]+in[2]*in[2]);
  for(int i=0;i<3;++i) check(std::fabs(out[i]-in[i]/length)<0.000001f,"recorded normalized component");
  check(out[3]==0.0f,"normalized w");
 }
 std::puts("PASS: VU0 normalization of recorded inputs in fresh contexts");
}
static void testVu0DataMemory(PS2Runtime& runtime,std::vector<uint8_t>& ram) {
 check(runtime.memory().initialize(ram.size()),"VU0 data-memory test initialized");
 uint8_t* vu0=runtime.memory().getVU0Data();
 check(vu0!=nullptr,"VU0 data memory is allocated");
 std::memset(vu0,0,PS2_VU0_DATA_SIZE);
 const uint32_t sentinel=0x11223344u;
 std::memcpy(ram.data()+0x200,&sentinel,sizeof(sentinel));
 R5900Context ctx;
 ctx.r[29]=_mm_cvtsi32_si128(0x4000);
 ctx.r[31]=_mm_cvtsi32_si128(0x2000);
 const float first[4]={1.0f,2.0f,3.0f,4.0f};
 std::memcpy(ram.data()+0x3000,first,sizeof(first));
 ctx.r[4]=_mm_cvtsi32_si128(0x20);        // qword index 0x20 -> byte 0x200
 ctx.r[5]=_mm_cvtsi32_si128(0x3000);      // source vector
 FUN_002d3848_0x2d3848(ram.data(),&ctx,&runtime);
 const float* stored=reinterpret_cast<const float*>(vu0+0x200);
 for(int i=0;i<4;++i) check(stored[i]==first[i],"VSQI stores to VU0 data memory");
 check(std::memcmp(ram.data()+0x200,&sentinel,sizeof(sentinel))==0,
       "VSQI does not write EE RDRAM at the VU0 offset");
 const float second[4]={-5.0f,6.0f,-7.0f,8.0f};
 std::memcpy(vu0+0x200,second,sizeof(second));
 ctx.r[4]=_mm_cvtsi32_si128(0x3100);      // destination vector
 ctx.r[5]=_mm_cvtsi32_si128(0x20);        // qword index
 FUN_002d3888_0x2d3888(ram.data(),&ctx,&runtime);
 float loaded[4];
 std::memcpy(loaded,ram.data()+0x3100,sizeof(loaded));
 for(int i=0;i<4;++i) check(loaded[i]==second[i],"VLQI reads VU0 data memory");
 // VU0 data memory is 4 KB; byte 0x1200 wraps to 0x200.
 const float wrapped[4]={9.0f,10.0f,11.0f,12.0f};
 std::memcpy(ram.data()+0x3200,wrapped,sizeof(wrapped));
 ctx.r[4]=_mm_cvtsi32_si128(0x120);
 ctx.r[5]=_mm_cvtsi32_si128(0x3200);
 FUN_002d3848_0x2d3848(ram.data(),&ctx,&runtime);
 const float* wrappedStored=reinterpret_cast<const float*>(vu0+0x200);
 for(int i=0;i<4;++i) check(wrappedStored[i]==wrapped[i],"VSQI address wraps inside VU0 data memory");
 // The game's libvud0 call sites pass VU0 quadword indices that carry the data
 // window bias of EE base 0x11004000: (0x11004000 >> 4) & 0xFFFF = 0x400, so the
 // observed 0x430-0x43a and 0x400+index operands select data bytes 0x300-0x3a0.
 const float biased[4]={13.0f,14.0f,15.0f,16.0f};
 std::memcpy(ram.data()+0x3300,biased,sizeof(biased));
 ctx.r[4]=_mm_cvtsi32_si128(0x420);        // biased qword index -> byte 0x200
 ctx.r[5]=_mm_cvtsi32_si128(0x3300);       // source vector
 FUN_002d3848_0x2d3848(ram.data(),&ctx,&runtime);
 const float* biasedStored=reinterpret_cast<const float*>(vu0+0x200);
 for(int i=0;i<4;++i) check(biasedStored[i]==biased[i],"VSQI drops the 0x400 data-window bias of 0x11004000");
 ctx.r[4]=_mm_cvtsi32_si128(0x3400);      // destination vector
 ctx.r[5]=_mm_cvtsi32_si128(0x420);        // biased qword index
 FUN_002d3888_0x2d3888(ram.data(),&ctx,&runtime);
 float biasedLoaded[4];
 std::memcpy(biasedLoaded,ram.data()+0x3400,sizeof(biasedLoaded));
 for(int i=0;i<4;++i) check(biasedLoaded[i]==biased[i],"VLQI drops the 0x400 data-window bias of 0x11004000");
 std::puts("PASS: EE VLQI/VSQI exchange quadwords through VU0 data memory");
}
#if defined(DISNEY_TEST_ORIGINAL_AOT)
static void testVu0CollisionKernel(PS2Runtime& runtime,std::vector<uint8_t>& ram) {
 using Vec4=std::array<float,4>;
 struct Case {
  const char* label;
  Vec4 origin,direction,a,b,c;
  bool hit;
  float t;
 };
 struct Result { bool hit; float t; };
 check(runtime.memory().initialize(ram.size()),"collision wrapper test initialized");
 uint8_t* vu0Code=runtime.memory().getVU0Code();
 check(vu0Code!=nullptr,"collision wrapper VU0 code memory is allocated");
 std::memset(vu0Code,0,PS2_VU0_CODE_SIZE);
 std::array<uint8_t,VU1InterpreterAccess::kFastCodeSize> paddedCode{};
 uint64_t imageHash=0xCBF29CE484222325ull;
 for(uint8_t byte:paddedCode) { imageHash^=byte; imageHash*=1099511628211ull; }
 // The runtime hashes a zero-padded 16 KB image; alias the AOT entry to exercise its real dispatch path.
 registerVu1CompiledProgram(imageHash,&VU1InterpreterAccess::runImage<0xA71F9755E12AF1B2ull>);
 const auto runCollision=[&](const Case& test) {
  constexpr uint32_t originAddress=0x3000u,directionAddress=0x3010u,aAddress=0x3020u;
  constexpr uint32_t bAddress=0x3030u,cAddress=0x3040u,resultAddress=0x3050u;
  const auto writeVector=[&](uint32_t address,const Vec4& value) {
   std::memcpy(ram.data()+address,value.data(),sizeof(value));
  };
  writeVector(originAddress,test.origin); writeVector(directionAddress,test.direction);
  writeVector(aAddress,test.a); writeVector(bAddress,test.b); writeVector(cAddress,test.c);
  R5900Context ctx;
  ctx.r[4]=_mm_cvtsi32_si128(originAddress); ctx.r[5]=_mm_cvtsi32_si128(directionAddress);
  ctx.r[6]=_mm_cvtsi32_si128(aAddress); ctx.r[7]=_mm_cvtsi32_si128(bAddress);
  ctx.r[8]=_mm_cvtsi32_si128(cAddress); ctx.r[9]=_mm_cvtsi32_si128(resultAddress);
  ctx.r[31]=_mm_cvtsi32_si128(0x2000u);
  const uint32_t untouched=0x7fc12345u;
  std::memcpy(ram.data()+resultAddress,&untouched,sizeof(untouched));
  FUN_00109f48_0x109f48(ram.data(),&ctx,&runtime);
  check(runtime.vu0().state().pc==0x970u &&
        runtime.vu0().diagLastProgramEnded() && !runtime.vu0().diagLastBudgetHit(),
        "collision microprogram terminates without fallback or budget exhaustion");
  const bool hit=getRegU32(&ctx,2)!=0;
  float t=0.0f;
  if(hit) std::memcpy(&t,ram.data()+resultAddress,sizeof(t));
  else check(std::memcmp(ram.data()+resultAddress,&untouched,sizeof(untouched))==0,test.label);
  check(ctx.pc==0x2000u,test.label);
  return Result{hit,t};
 };
 const Case floorCase={"floor hit",{0.25f,0.25f,1.0f,0.0f},{0.0f,0.0f,-2.0f,0.0f},
                       {0.0f,0.0f,0.0f,0.0f},{1.0f,0.0f,0.0f,0.0f},{0.0f,1.0f,0.0f,0.0f},true,0.5f};
 const Case cases[]={
  floorCase,
  {"outside triangle",{2.0f,0.25f,1.0f,0.0f},{0.0f,0.0f,-2.0f,0.0f},
   {0.0f,0.0f,0.0f,0.0f},{1.0f,0.0f,0.0f,0.0f},{0.0f,1.0f,0.0f,0.0f},false,0.0f},
  {"behind segment",{0.25f,0.25f,1.0f,0.0f},{0.0f,0.0f,2.0f,0.0f},
   {0.0f,0.0f,0.0f,0.0f},{1.0f,0.0f,0.0f,0.0f},{0.0f,1.0f,0.0f,0.0f},false,0.0f},
  {"beyond segment",{0.25f,0.25f,3.0f,0.0f},{0.0f,0.0f,-2.0f,0.0f},
   {0.0f,0.0f,0.0f,0.0f},{1.0f,0.0f,0.0f,0.0f},{0.0f,1.0f,0.0f,0.0f},false,0.0f},
  {"segment endpoint",{0.25f,0.25f,2.0f,0.0f},{0.0f,0.0f,-2.0f,0.0f},
   {0.0f,0.0f,0.0f,0.0f},{1.0f,0.0f,0.0f,0.0f},{0.0f,1.0f,0.0f,0.0f},true,1.0f},
  {"parallel segment",{0.25f,0.25f,0.0f,0.0f},{1.0f,0.0f,0.0f,0.0f},
   {0.0f,0.0f,0.0f,0.0f},{1.0f,0.0f,0.0f,0.0f},{0.0f,1.0f,0.0f,0.0f},false,0.0f},
  {"degenerate triangle",{0.25f,0.25f,1.0f,0.0f},{0.0f,0.0f,-2.0f,0.0f},
   {0.0f,0.0f,0.0f,0.0f},{0.0f,0.0f,0.0f,0.0f},{0.0f,1.0f,0.0f,0.0f},false,0.0f},
  {"triangle edge",{0.5f,0.5f,1.0f,0.0f},{0.0f,0.0f,-2.0f,0.0f},
   {0.0f,0.0f,0.0f,0.0f},{1.0f,0.0f,0.0f,0.0f},{0.0f,1.0f,0.0f,0.0f},true,0.5f},
  {"reversed winding",{0.25f,0.25f,-1.0f,0.0f},{0.0f,0.0f,2.0f,0.0f},
   {0.0f,0.0f,0.0f,0.0f},{0.0f,1.0f,0.0f,0.0f},{1.0f,0.0f,0.0f,0.0f},true,0.5f},
  {"ramp hit",{1.0f,1.0f,2.0f,0.0f},{0.0f,0.0f,-2.0f,0.0f},
   {0.0f,0.0f,0.0f,0.0f},{4.0f,0.0f,4.0f,0.0f},{0.0f,4.0f,0.0f,0.0f},true,0.5f},
 };
 for(const auto& test:cases) {
  const Result result=runCollision(test);
  check(result.hit==test.hit,test.label);
  if(test.hit) check(std::fabs(result.t-test.t)<0.00001f,test.label);
 }
 std::puts("PASS: EE collision wrapper and VU0 runtime handle ramps, misses, limits, degeneracy, edges and winding");
}

// The native FUN_001624c0 must answer exactly like the original VU0 path: same verdict, same occluder credited.
static void testNativeOccluderMatchesVu0(PS2Runtime& runtime,std::vector<uint8_t>& ram) {
 constexpr uint32_t kCount=0x2FD408u,kUseVu0=0x2FD40Cu,kRecords=0x365CC0u,kStride=0x70u,kCenter=0x3000u;
 constexpr uint32_t kMaxRecords=7u,kIncrement=3u;
 check(runtime.memory().initialize(ram.size()),"occluder test initialized");
 std::memset(runtime.memory().getVU0Code(),0,PS2_VU0_CODE_SIZE);
 std::array<uint8_t,VU1InterpreterAccess::kFastCodeSize> paddedCode{};
 uint64_t imageHash=0xCBF29CE484222325ull;
 for(uint8_t byte:paddedCode) { imageHash^=byte; imageHash*=1099511628211ull; }
 registerVu1CompiledProgram(imageHash,&VU1InterpreterAccess::runImage<0xA71F9755E12AF1B2ull>);
 runtime.setVu0SliceCycles(PS2Runtime::kVu0SliceCycles);
 const auto put=[&](uint32_t address,const auto& value) { std::memcpy(ram.data()+address,&value,sizeof(value)); };
 const auto word=[&](uint32_t address) { uint32_t value; std::memcpy(&value,ram.data()+address,4); return value; };
 uint32_t hits=0u,misses=0u;
 for(uint32_t count:{0u,1u,3u,4u,kMaxRecords}) {
  std::memset(ram.data()+kRecords,0,kMaxRecords*kStride);
  // Occluder i hides a box around x=10*i; the last one repeats box 2, so the first match must win.
  for(uint32_t i=0;i<count;++i) {
   const float cx=10.0f*static_cast<float>(i==6u?2u:i);
   const float planes[5][4]={{1.0f,0.0f,0.0f,-(cx+3.0f)},{-1.0f,0.0f,0.0f,cx-3.0f},
                             {0.0f,1.0f,0.0f,-3.0f},{0.0f,-1.0f,0.0f,-3.0f},{0.0f,0.0f,1.0f,-3.0f}};
   put(kRecords+i*kStride+0x10u,planes);
   std::memcpy(runtime.memory().getVU0Data()+i*80u,planes,sizeof(planes));
  }
  put(kCount,count);
  put(kUseVu0,1u);
  R5900Context prepared;
  prepared.vi[1]=static_cast<uint16_t>(count);
  runtime.executeVU0Microprogram(ram.data(),&prepared,0x30u);
  for(int step=0;step<130;++step) {
   const float sphere[3]={-10.0f+0.7f*static_cast<float>(step),(step%3)==0?2.8f:0.25f,(step%5)==0?5.0f:0.0f};
   const float radius=(step%4)==0?4.0f:(step%2)==0?1.0f:0.1f;
   put(kCenter,sphere);
   const auto query=[&](void (*function)(uint8_t*,R5900Context*,PS2Runtime*)) {
    for(uint32_t i=0;i<kMaxRecords;++i) put(kRecords+i*kStride+0x60u,100u);
    R5900Context ctx=prepared;
    ctx.pc=0x1624c0u;
    ctx.r[4]=_mm_cvtsi32_si128(kCenter); ctx.r[5]=_mm_cvtsi32_si128(kIncrement);
    ctx.r[29]=_mm_cvtsi32_si128(0x4000); ctx.r[31]=_mm_cvtsi32_si128(0x2000);
    ctx.f[12]=radius;
    function(ram.data(),&ctx,&runtime);
    check(ctx.pc==0x2000u,"occluder test returns to its caller");
    std::array<uint32_t,kMaxRecords+1u> result{getRegU32(&ctx,2)};
    for(uint32_t i=0;i<kMaxRecords;++i) result[i+1u]=word(kRecords+i*kStride+0x60u);
    return result;
   };
   const auto original=query(&FUN_001624c0_0x1624c0);
   const auto native=query(&disneyNativeOccluderTest);
   check(original==native,"native occluder test matches the VU0 microprogram");
   if(original[0]) ++hits; else ++misses;
  }
 }
 put(kUseVu0,0u);
 check(hits>0u && misses>0u,"occluder test exercised both verdicts");
 std::puts("PASS: native occluder test matches the VU0 path");
}

// Budget behaviour of one VCALLMS entry: where the cut lands, and whether the guest still sees a finished
// microprogram when the host has to resume it.
static void testVu0BudgetSlices(PS2Runtime& runtime,std::vector<uint8_t>& ram) {
 using Vec4=std::array<float,4>;
 struct Observed {
  uint32_t hit;float t;uint32_t pc;uint64_t cycles;
  bool ended;bool budgetHit;uint32_t lastStartPc;
 };
 check(runtime.memory().initialize(ram.size()),"VU0 budget test initialized");
 uint8_t* vu0Code=runtime.memory().getVU0Code();
 uint8_t* vu0Data=runtime.memory().getVU0Data();
 check(vu0Code!=nullptr && vu0Data!=nullptr,"VU0 budget test memory is allocated");
 std::memset(vu0Code,0,PS2_VU0_CODE_SIZE);
 std::array<uint8_t,VU1InterpreterAccess::kFastCodeSize> paddedCode{};
 uint64_t imageHash=0xCBF29CE484222325ull;
 for(uint8_t byte:paddedCode) { imageHash^=byte; imageHash*=1099511628211ull; }
 registerVu1CompiledProgram(imageHash,&VU1InterpreterAccess::runImage<0xA71F9755E12AF1B2ull>);
 constexpr uint32_t originAddress=0x3000u,directionAddress=0x3010u,aAddress=0x3020u;
 constexpr uint32_t bAddress=0x3030u,cAddress=0x3040u,resultAddress=0x3050u;
 const Vec4 origin{0.25f,0.25f,1.0f,0.0f},direction{0.0f,0.0f,-2.0f,0.0f};
 const Vec4 a{0.0f,0.0f,0.0f,0.0f},b{1.0f,0.0f,0.0f,0.0f},c{0.0f,1.0f,0.0f,0.0f};
 const auto writeVector=[&](uint32_t address,const Vec4& value) {
  std::memcpy(ram.data()+address,value.data(),sizeof(value));
 };
 writeVector(originAddress,origin); writeVector(directionAddress,direction);
 writeVector(aAddress,a); writeVector(bAddress,b); writeVector(cAddress,c);
 const auto runEntry=[&](uint32_t slice) {
  runtime.setVu0SliceCycles(slice);
  R5900Context ctx;
  ctx.r[4]=_mm_cvtsi32_si128(originAddress); ctx.r[5]=_mm_cvtsi32_si128(directionAddress);
  ctx.r[6]=_mm_cvtsi32_si128(aAddress); ctx.r[7]=_mm_cvtsi32_si128(bAddress);
  ctx.r[8]=_mm_cvtsi32_si128(cAddress); ctx.r[9]=_mm_cvtsi32_si128(resultAddress);
  ctx.r[31]=_mm_cvtsi32_si128(0x2000u);
  const uint32_t untouched=0x7fc12345u;
  std::memcpy(ram.data()+resultAddress,&untouched,sizeof(untouched));
  FUN_00109f48_0x109f48(ram.data(),&ctx,&runtime);
  Observed out;
  out.hit=getRegU32(&ctx,2);
  std::memcpy(&out.t,ram.data()+resultAddress,sizeof(out.t));
  out.pc=runtime.vu0().state().pc;
  out.cycles=runtime.vu0().state().cycles;
  out.ended=runtime.vu0().diagLastProgramEnded();
  out.budgetHit=runtime.vu0().diagLastBudgetHit();
  out.lastStartPc=runtime.vu0().diagLastRunStartPc();
  return out;
 };
 const Observed wide=runEntry(1u<<20);
 check(wide.ended && !wide.budgetHit && wide.pc==0x970u,"collision microprogram finishes inside a wide slice");
 check(wide.hit!=0u && std::fabs(wide.t-0.5f)<0.00001f,"collision microprogram reports the reference hit");
 const Observed shipped=runEntry(PS2Runtime::kVu0SliceCycles);
 check(shipped.cycles<=PS2Runtime::kVu0SliceCycles,
  "the shipped VU0 slice already covers the collision microprogram, so resuming does not change its cost");
 const auto sameResult=[](const Observed& left,const Observed& right) {
  return left.ended==right.ended && left.budgetHit==right.budgetHit && left.pc==right.pc &&
         left.cycles==right.cycles && left.hit==right.hit && std::fabs(left.t-right.t)<0.00001f;
 };
 check(sameResult(shipped,wide),"cycle accounting equals the wide-slice reference");
 // A slice of eight cycles cannot cover a program that costs more, so reaching the terminator proves the host
 // resumed it. Before the resume loop this entry returned vi2, $vf17 and $q from a half-run microprogram.
 const Observed sliced=runEntry(8u);
 check(sliced.lastStartPc!=0x7E8u,"the eight-cycle slice actually exhausted its budget and resumed");
 check(sliced.ended && !sliced.budgetHit,"the host resumes a truncated VU0 microprogram until it terminates");
 check(sameResult(sliced,wide),"resumed slices give the guest the same result as one uninterrupted run");
 runtime.setVu0SliceCycles(PS2Runtime::kVu0SliceCycles);
 // Interpreter level: the cut must land on a micro-instruction boundary and the pending flag pipelines have to
 // survive it, otherwise a resume reproduces a different microprogram than the continuous run.
 std::array<uint8_t,PS2_VU0_DATA_SIZE> dataSeed{};
 std::memcpy(dataSeed.data(),vu0Data,PS2_VU0_DATA_SIZE);
 struct Direct { VU1State state;uint64_t dataHash;bool ended;bool budgetHit; };
 const auto directRun=[&](uint32_t budget,bool resumeAgain) {
  runtime.vu0().reset();
  VU1State& seed=runtime.vu0().state();
  std::memcpy(seed.vf[4],origin.data(),sizeof(origin));
  std::memcpy(seed.vf[5],direction.data(),sizeof(direction));
  std::memcpy(seed.vf[6],a.data(),sizeof(a));
  std::memcpy(seed.vf[7],b.data(),sizeof(b));
  std::memcpy(seed.vf[8],c.data(),sizeof(c));
  seed.vi[6]=2;
  std::memcpy(vu0Data,dataSeed.data(),PS2_VU0_DATA_SIZE);
  runtime.vu0().execute(vu0Code,PS2_VU0_CODE_SIZE,vu0Data,PS2_VU0_DATA_SIZE,
                        runtime.gs(),&runtime.memory(),0x7E8u,0u,0u,budget);
  unsigned slices=1u;
  while(resumeAgain && !runtime.vu0().diagLastProgramEnded() && slices<64u) {
   runtime.vu0().resume(vu0Code,PS2_VU0_CODE_SIZE,vu0Data,PS2_VU0_DATA_SIZE,
                        runtime.gs(),&runtime.memory(),0u,0u,budget);
   ++slices;
  }
  Direct out;
  out.state=runtime.vu0().state();
  out.ended=runtime.vu0().diagLastProgramEnded();
  out.budgetHit=runtime.vu0().diagLastBudgetHit();
  uint64_t hash=0xCBF29CE484222325ull;
  for(uint32_t i=0;i<PS2_VU0_DATA_SIZE;++i) { hash^=vu0Data[i]; hash*=1099511628211ull; }
  out.dataHash=hash;
  return out;
 };
 const Direct continuous=directRun(1u<<20,false);
 check(continuous.ended && !continuous.budgetHit,"the microprogram terminates from a seeded register state");
 const uint32_t cutBudget=static_cast<uint32_t>(continuous.state.cycles/2u);
 const Direct cut=directRun(cutBudget,false);
 check(!cut.ended && cut.budgetHit,"half the measured cost truncates the microprogram instead of ending it");
 // The per-instruction check inside the generated blocks has to make a slice a hard bound, not an estimate:
 // without it the resume loop could not guarantee any ceiling for a microprogram that never terminates.
 for(uint32_t b=1u;b<=64u;++b) check(directRun(b,false).state.cycles<=b,"the cycle slice is a hard bound");
 check((cut.state.pc&7u)==0u && cut.state.cycles<=cutBudget,
  "the cut stops on a micro-instruction boundary and never spends more cycles than the slice asked for");
 const Direct resumed=directRun(cutBudget,true);
 check(resumed.ended && !resumed.budgetHit,"resuming the truncated microprogram reaches its terminator");
 check(std::memcmp(&resumed.state,&continuous.state,sizeof(VU1State))==0 && resumed.dataHash==continuous.dataHash,
  "a resumed microprogram ends in the same registers and VU0 data memory as an uninterrupted run");
 std::printf("[vu-budget] collision microprogram cycles=%llu cut=%u cutPc=%x cutCycles=%llu\n",
  (unsigned long long)continuous.state.cycles,cutBudget,cut.state.pc,(unsigned long long)cut.state.cycles);
 std::puts("PASS: VU0 budget cuts stop on instruction boundaries and the host resumes them to their terminator");
}

static uint32_t collisionCandidateList=0;
static uint32_t collisionAccepted=0;
static float collisionAcceptedT=0.0f;
static float collisionFirstAcceptedT=0.0f;
static void collisionPreparationStub(uint8_t*,R5900Context* ctx,PS2Runtime*) {
    ctx->pc=getRegU32(ctx,31);
}
static void collisionBroadphaseStub(uint8_t* ram,R5900Context* ctx,PS2Runtime* runtime) {
    const uint32_t count=2u;
    std::memcpy(ram+getRegU32(ctx,6),&count,sizeof(count));
    runtime->captureCollisionCandidates(ctx,ram,collisionCandidateList,count,getRegU32(ctx,29));
    setReturnU32(ctx,collisionCandidateList);
    ctx->pc=getRegU32(ctx,31);
}
static void collisionAcceptStub(uint8_t* ram,R5900Context* ctx,PS2Runtime*) {
    const uint32_t hit=getRegU32(ctx,6);
    const uint32_t output=getRegU32(ctx,7);
    collisionAcceptedT=ctx->f[12];
    if(collisionAccepted==0) collisionFirstAcceptedT=collisionAcceptedT;
    std::memcpy(ram+output,ram+hit,16);
    std::memcpy(ram+output+12,&collisionAcceptedT,sizeof(collisionAcceptedT));
    ++collisionAccepted;
    setReturnU32(ctx,1u);
    ctx->pc=getRegU32(ctx,31);
}
static void checkCollisionSnapshotReleased(PS2Runtime& runtime,R5900Context& ctx,uint32_t frameStack,uint8_t* ram) {
    const uint32_t savedStack=getRegU32(&ctx,29);
    ctx.r[29]=_mm_cvtsi32_si128(frameStack);
    bool threw=false;
    try {
        (void)runtime.collisionCandidateAt(&ctx,0u,ram);
    } catch(...) {
        threw=true;
    }
    ctx.r[29]=_mm_cvtsi32_si128(savedStack);
    check(!threw,"collision sweep releases its captured candidate frame");
}
static void testCollisionCandidateSnapshotRelocation(PS2Runtime& runtime,std::vector<uint8_t>& ram) {
    constexpr uint32_t source=0x5100u,frameStack=0x8100u;
    const uint16_t pool[3]={3u,4u,7u};
    std::memcpy(ram.data()+source,pool,sizeof(pool));
    R5900Context captured;
    captured.r[29]=_mm_cvtsi32_si128(frameStack);
    runtime.captureCollisionCandidates(&captured,ram.data(),source,2u,frameStack);

    const uint16_t overwritten[2]={5u,6u};
    std::memcpy(ram.data()+source,overwritten,sizeof(overwritten));
    R5900Context relocated=captured;
    check(runtime.collisionCandidateAt(&relocated,0u,ram.data())==pool[0] &&
          runtime.collisionCandidateAt(&relocated,2u,ram.data())==pool[1],
          "collision snapshot survives global overwrite and context relocation");
    check(runtime.collisionCandidateAt(&relocated,4u,ram.data())==pool[2],
          "collision offsets past the captured count read the live guest pool");
    runtime.releaseCollisionCandidates(&relocated);
    check(!runtime.hasCollisionCandidateFrame(frameStack),
          "relocated collision snapshot releases by guest stack frame");
    check(runtime.collisionCandidateAt(&relocated,0u,ram.data())==0u,
          "released collision reads stay bounded instead of throwing");
    std::puts("PASS: collision candidate snapshots survive context relocation, overwrite and release");
}
static void testSpatialCandidateSnapshot(PS2Runtime& runtime,std::vector<uint8_t>& ram) {
    constexpr uint32_t source=0x372318u,frameStack=0x8000u,nestedStack=0x7f30u;
    // The collector stores its list terminator after the capture point, so the slot past the
    // captured count still holds the previous query's pointer.
    const uint32_t original[3]={0x11111111u,0x22222222u,0xdeadbeefu};
    const uint32_t nested[2]={0x33333333u,0xdeadbeefu};
    std::memcpy(ram.data()+source,original,sizeof(original));
    R5900Context captured;
    captured.r[29]=_mm_cvtsi32_si128(frameStack);
    runtime.captureSpatialCandidates(&captured,ram.data(),source,2u,frameStack);

    const uint32_t overwritten[2]={0xaaaaaaaau,0xbbbbbbbbu};
    std::memcpy(ram.data()+source,overwritten,sizeof(overwritten));
    R5900Context relocated=captured;
    check(runtime.spatialCandidateAt(&relocated,source,ram.data())==original[0] &&
          runtime.spatialCandidateAt(&relocated,source+4u,ram.data())==original[1],
          "spatial snapshot resolves absolute guest addresses and survives overwrite and context relocation");
    check(runtime.spatialCandidateAt(&relocated,source+8u,ram.data())==0u,
          "spatial snapshot ends with a terminator the guest had not stored yet");

    std::memcpy(ram.data()+source,nested,sizeof(nested));
    relocated.r[29]=_mm_cvtsi32_si128(nestedStack);
    runtime.captureSpatialCandidates(&relocated,ram.data(),source,1u,nestedStack);
    check(runtime.spatialCandidateAt(&relocated,source,ram.data())==nested[0] &&
          runtime.spatialCandidateAt(&relocated,source+4u,ram.data())==0u,
          "nested spatial frames keep independent snapshots");
    relocated.r[29]=_mm_cvtsi32_si128(frameStack);
    check(runtime.spatialCandidateAt(&relocated,source,ram.data())==original[0],
          "nested spatial capture does not replace the caller frame");

    relocated.r[29]=_mm_cvtsi32_si128(frameStack-0xd0u);
    runtime.releaseSpatialCandidates(&relocated);
    check(runtime.hasSpatialCandidateFrame(frameStack),
          "spatial release keys on the frame's own stack pointer");
    relocated.r[29]=_mm_cvtsi32_si128(frameStack);
    runtime.releaseSpatialCandidates(&relocated);
    check(!runtime.hasSpatialCandidateFrame(frameStack),
          "spatial snapshot releases by its own guest stack frame");
    relocated.r[29]=_mm_cvtsi32_si128(nestedStack);
    check(runtime.spatialCandidateAt(&relocated,source,ram.data())==nested[0],
          "releasing the caller frame preserves the nested snapshot");
    runtime.releaseSpatialCandidates(&relocated);

    std::memcpy(ram.data()+source,original,sizeof(original));
    relocated.r[29]=_mm_cvtsi32_si128(frameStack);
    runtime.captureSpatialCandidates(&relocated,ram.data(),source,2u,frameStack);
    check(runtime.spatialCandidateAt(&relocated,source+4u,ram.data())==original[1],
          "released spatial buffers can be reused");
    runtime.releaseSpatialCandidates(&relocated);
    check(runtime.spatialCandidateAt(&relocated,source,ram.data())==original[0],
          "released spatial reads fall back to the live guest list instead of failing");
    std::puts("PASS: spatial candidate snapshots survive context relocation, nesting, overwrite and release");
}
static void testCandidateSnapshotCounters(PS2Runtime& runtime,std::vector<uint8_t>& ram) {
    constexpr uint32_t source=0x372318u,poolSource=0x5200u,frameStack=0x8200u,otherStack=0x8300u;
    const uint32_t list[3]={0x11111111u,0x22222222u,0xdeadbeefu};
    const uint16_t pool[2]={3u,4u};
    std::memcpy(ram.data()+source,list,sizeof(list));
    std::memcpy(ram.data()+poolSource,pool,sizeof(pool));
    runtime.resetCandidateSnapshotCounters();
    R5900Context ctx;
    ctx.r[29]=_mm_cvtsi32_si128(frameStack);
    check(runtime.spatialSnapshotCounters().captures.load()==0u &&
          runtime.poolCandidateCounters().captures.load()==0u,
          "candidate snapshot counters start at zero after reset");

    runtime.captureSpatialCandidates(&ctx,ram.data(),source,2u,frameStack);
    check(runtime.spatialSnapshotCounters().captures.load()==1u &&
          runtime.spatialSnapshotCounters().capturedEntries.load()==2u,
          "spatial capture counts once per call together with its entry count");
    (void)runtime.spatialCandidateAt(&ctx,source,ram.data());
    (void)runtime.spatialCandidateAt(&ctx,source+4u,ram.data());
    check(runtime.spatialSnapshotCounters().hits.load()==2u,
          "spatial reads served from the private copy are counted as hits");
    runtime.releaseSpatialCandidates(&ctx);
    check(runtime.spatialSnapshotCounters().releases.load()==1u,
          "spatial release is counted once per live frame");

    R5900Context uncaptured;
    uncaptured.r[29]=_mm_cvtsi32_si128(otherStack);
    (void)runtime.spatialCandidateAt(&uncaptured,source,ram.data());
    (void)runtime.spatialCandidateAt(&uncaptured,source+4u,ram.data());
    check(runtime.spatialSnapshotCounters().frameMisses.load()==2u,
          "spatial reads without a captured frame are counted as frame misses");
    runtime.captureSpatialCandidates(&ctx,ram.data(),source,1u,frameStack);
    (void)runtime.spatialCandidateAt(&ctx,source+8u,ram.data());
    check(runtime.spatialSnapshotCounters().outsideMisses.load()==1u,
          "spatial reads past the captured window are counted as outside misses");
    R5900Context nested;
    constexpr uint32_t nestedStack=0x8500u;
    nested.r[29]=_mm_cvtsi32_si128(nestedStack);
    runtime.captureSpatialCandidates(&nested,ram.data(),source,1u,nestedStack);
    runtime.releaseSpatialCandidates(&nested);

    runtime.captureCollisionCandidates(&ctx,ram.data(),poolSource,2u,frameStack);
    (void)runtime.collisionCandidateAt(&ctx,0u,ram.data());
    (void)runtime.collisionCandidateAt(&ctx,2u,ram.data());
    (void)runtime.collisionCandidateAt(&uncaptured,0u,ram.data());
    runtime.releaseCollisionCandidates(&ctx);
    check(runtime.poolCandidateCounters().captures.load()==1u &&
          runtime.poolCandidateCounters().hits.load()==2u &&
          runtime.poolCandidateCounters().frameMisses.load()==1u &&
          runtime.poolCandidateCounters().releases.load()==1u,
          "pool candidate counters track captures, hits, misses and releases");
    check(runtime.spatialSnapshotCounters().framesPeak.load()>=2u &&
          runtime.poolCandidateCounters().framesPeak.load()>=1u,
          "candidate counters record the peak of concurrent captured guest frames");

    // A prova nao pode depender das oito primeiras linhas: o contador segue crescendo e o teto de
    // log agora e por motivo, nao compartilhado entre os quatro ramos.
    std::ostringstream captured;
    auto* previousLog=std::cerr.rdbuf(captured.rdbuf());
    for(int i=0;i<40;++i) {
        (void)runtime.spatialCandidateAt(&uncaptured,source,ram.data());
        (void)runtime.spatialCandidateAt(&ctx,source+64u,ram.data());
    }
    std::cerr.rdbuf(previousLog);
    const std::string logged=captured.str();
    const auto countTag=[&logged](const char* tag){
        size_t found=0u;
        for(size_t at=logged.find(tag);at!=std::string::npos;at=logged.find(tag,at+1u)) { ++found; }
        return found;
    };
    check(runtime.spatialSnapshotCounters().frameMisses.load()==42u &&
          runtime.spatialSnapshotCounters().outsideMisses.load()==41u,
          "candidate snapshot counters stay uncapped while stderr logging stays bounded");
    const size_t frameLines=countTag("spatial frame not captured");
    const size_t outsideLines=countTag("spatial address outside snapshot");
    check(frameLines>0u && frameLines<=8u && outsideLines>0u && outsideLines<=8u,
          "each miss reason keeps its own bounded stderr budget instead of a shared one");
    std::puts("PASS: candidate snapshot counters prove capture, hit, miss and release accounting");
}
static uint32_t collisionFilterMask=0xffffu;
static uint32_t collisionNotifications=0;
static uint32_t collisionFilterCalls=0;
static uint32_t collisionMetadataCalls=0;
static void collisionFilterStub(uint8_t*,R5900Context* ctx,PS2Runtime*) {
    ++collisionFilterCalls;
    setReturnU32(ctx,collisionFilterMask);
    ctx->pc=getRegU32(ctx,31);
}
static void collisionMetadataStub(uint8_t*,R5900Context* ctx,PS2Runtime*) {
    ++collisionMetadataCalls;
    setReturnU32(ctx,0);
    ctx->pc=getRegU32(ctx,31);
}
static void collisionNotifyStub(uint8_t* ram,R5900Context* ctx,PS2Runtime*) {
    const uint32_t output=getRegU32(ctx,4);
    float t=0.0f;
    std::memcpy(&t,ram+output+0x34u,sizeof(t));
    if(collisionNotifications==0) collisionFirstAcceptedT=t;
    ++collisionNotifications;
    setReturnU32(ctx,0);
    ctx->pc=getRegU32(ctx,31);
}
struct CollisionWrapperPause {};
static bool collisionWrapperPauseArmed=false;
static void collisionWrapperPauseStub(uint8_t* ram,R5900Context* ctx,PS2Runtime* runtime) {
    if(collisionWrapperPauseArmed) {
        collisionWrapperPauseArmed=false;
        ctx->pc=0x109f48u;
        throw CollisionWrapperPause{};
    }
    FUN_00109f48_0x109f48(ram,ctx,runtime);
}
static void testVu0CollisionCandidateLoop(PS2Runtime& runtime,std::vector<uint8_t>& ram) {
    check(runtime.memory().initialize(ram.size()),"collision candidate loop runtime initialized");
    using Vec4=std::array<float,4>;
    constexpr uint32_t stack=0x8000u,query=0x4000u,descriptor=0x4010u;
    constexpr uint32_t faces=0x4100u,vertices=0x4200u,candidates=0x4300u;
    constexpr uint32_t origin=0x3000u,direction=0x3010u,output=0x4400u,returnPc=0x2000u;
    const auto write32=[&](uint32_t address,uint32_t value) {
        std::memcpy(ram.data()+address,&value,sizeof(value));
    };
    const auto writeVector=[&](uint32_t address,const Vec4& value) {
        std::memcpy(ram.data()+address,value.data(),sizeof(value));
    };
    write32(query+8,descriptor);
    write32(descriptor+0x0c,faces);
    write32(descriptor+0x30,vertices);
    ram[descriptor+0x0a]=1;
    const uint8_t faceIndices[2][8]={
        {0,0,0,3,4,5,0,0},
        {0,0,0,0,1,2,0,0},
    };
    std::memcpy(ram.data()+faces,faceIndices,sizeof(faceIndices));
    const Vec4 points[6]={
        {0,0,0,0},{1,0,0,0},{0,1,0,0},
        {10,0,0,0},{11,0,0,0},{10,1,0,0},
    };
    for(uint32_t i=0;i<6;++i) writeVector(vertices+i*16,points[i]);
    const uint16_t candidateIndices[2]={0,1};
    std::memcpy(ram.data()+candidates,candidateIndices,sizeof(candidateIndices));
    writeVector(origin,{0.25f,0.25f,1.0f,0});
    writeVector(direction,{0,0,-2,0});
    const float previousT=3.0f;
    std::memcpy(ram.data()+output+12,&previousT,sizeof(previousT));

    collisionCandidateList=candidates;
    collisionAccepted=0;
    collisionAcceptedT=0.0f;
    runtime.registerFunctionRange(0x10c228u,0x10c4e4u,&FUN_0010c228_0x10c228);
    runtime.registerFunction(0x10c2b8u,&entry_0010c2b8_0x10c2b8);
    runtime.registerFunction(0x10c300u,&entry_0010c300_0x10c300);
    runtime.registerFunction(0x10c334u,&entry_0010c334_0x10c334);
    runtime.registerFunction(0x10c498u,&entry_0010c498_0x10c498);
    runtime.registerFunction(0x10c4acu,&entry_0010c4ac_0x10c4ac);
    runtime.registerFunction(0x109f48u,&FUN_00109f48_0x109f48);
    runtime.registerFunction(0x2d2b90u,&FUN_002d2b90_0x2d2b90);
    runtime.registerFunction(0x100670u,&collisionPreparationStub);
    runtime.registerFunction(0x100760u,&collisionPreparationStub);
    runtime.registerFunction(0x10e7d8u,&collisionBroadphaseStub);
    runtime.registerFunction(0x109c10u,&collisionAcceptStub);

    R5900Context ctx;
    ctx.pc=0x10c228u;
    ctx.r[4]=_mm_cvtsi32_si128(query);
    ctx.r[5]=_mm_cvtsi32_si128(origin);
    ctx.r[6]=_mm_cvtsi32_si128(direction);
    ctx.r[7]=_mm_cvtsi32_si128(output);
    ctx.r[29]=_mm_cvtsi32_si128(stack);
    ctx.r[31]=_mm_cvtsi32_si128(returnPc);
    runtime.eeScheduler().reset(ram.data(),ctx);
    bool completed=false;
    for(uint32_t step=0;step<64 && !completed;++step) {
        const uint32_t pc=ctx.pc;
        completed=runtime.dispatchGuestBranch(ram.data(),&ctx,pc,pc,returnPc,
                                              PS2Runtime::GuestBranchKind::DirectCall,
                                              "collision-candidate-loop");
        check(ctx.pc!=pc || completed,"collision candidate loop makes guest progress");
    }
    check(completed && ctx.pc==returnPc,"collision candidate loop returns to its caller");
    check(getRegU32(&ctx,2)==1u && collisionAccepted==1u,
          "collision candidate loop skips a miss and accepts the following hit");
    float normal[4]{};
    std::memcpy(normal,ram.data()+output,sizeof(normal));
    check(std::fabs(collisionAcceptedT-0.5f)<0.00001f,
          "collision candidate loop preserves the VU0 hit fraction");
    check(getRegU32(&ctx,29)==stack,"collision candidate loop restores the stack");
    check(std::fabs(normal[2]-1.0f)<0.00001f,
          "collision candidate loop forwards the normalized hit normal");
    check(ram[descriptor+0x0au]==1u,"initial collision loop keeps the descriptor flag");
    std::puts("PASS: EE collision candidate loop resumes through real thunks and returns a normalized hit");

    const uint16_t resumedCandidates[2]={0,1};
    const uint16_t overwrittenCandidates[2]={1,1};
    std::memcpy(ram.data()+candidates,resumedCandidates,sizeof(resumedCandidates));
    collisionCandidateList=candidates;
    collisionAccepted=0;
    collisionAcceptedT=0.0f;
    const uint32_t directFrameStack=stack-0x150u;
    write32(directFrameStack+0x80u,2u);
    write32(directFrameStack+0x88u,direction);
    write32(directFrameStack+0x8cu,output);
    write32(directFrameStack+0x90u,directFrameStack+0x30u);
    const uint64_t savedDirectReturn=returnPc;
    std::memcpy(ram.data()+directFrameStack+0xa0u,&savedDirectReturn,sizeof(savedDirectReturn));
    std::memcpy(ram.data()+output+12,&previousT,sizeof(previousT));
    R5900Context resumed;
    const auto setReg=[](R5900Context& context,uint32_t index,uint32_t value) {
        context.r[index]=_mm_cvtsi32_si128(value);
    };
    resumed.pc=0x10c2b8u;
    resumed.f[20]=1.0f;
    setReg(resumed,19,2u);
    setReg(resumed,20,directFrameStack+0x20u);
    setReg(resumed,21,origin);
    setReg(resumed,22,0u);
    setReg(resumed,23,query);
    setReg(resumed,29,directFrameStack);
    setReg(resumed,30,1u);
    setReg(resumed,31,returnPc);
    runtime.eeScheduler().reset(ram.data(),resumed);
    runtime.captureCollisionCandidates(&resumed,ram.data(),candidates,2u,directFrameStack);
    std::memcpy(ram.data()+candidates,overwrittenCandidates,sizeof(overwrittenCandidates));
    const uint16_t staleCandidate=0;
    std::memcpy(ram.data()+2,&staleCandidate,sizeof(staleCandidate));
    completed=false;
    for(uint32_t step=0;step<64 && !completed;++step) {
        const uint32_t pc=resumed.pc;
        completed=runtime.dispatchGuestBranch(ram.data(),&resumed,pc,pc,returnPc,
                                              PS2Runtime::GuestBranchKind::DirectCall,
                                              "collision-candidate-resume");
        check(resumed.pc!=pc || completed,"resumed collision candidate loop makes guest progress");
    }
    check(completed && getRegU32(&resumed,2)==1u && collisionAccepted==1u,
          "direct sweep thunk reads the captured second candidate instead of RDRAM at its offset");
    check(std::fabs(collisionAcceptedT-0.5f)<0.00001f,
          "direct resumed sweep preserves the second candidate hit fraction");
    checkCollisionSnapshotReleased(runtime,resumed,directFrameStack,ram.data());
    check(ram[descriptor+0x0au]==1u,"resumed direct collision loop keeps the descriptor flag");

    runtime.registerFunctionRange(0x10c908u,0x10ccb0u,&FUN_0010c908_0x10c908);
    runtime.registerFunction(0x10c9f8u,&entry_0010c9f8_0x10c9f8);
    runtime.registerFunction(0x10ca40u,&entry_0010ca40_0x10ca40);
    runtime.registerFunction(0x10ca74u,&entry_0010ca74_0x10ca74);
    runtime.registerFunction(0x10cc5cu,&entry_0010cc5c_0x10cc5c);
    runtime.registerFunction(0x10cc78u,&entry_0010cc78_0x10cc78);
    runtime.registerFunction(0x10ce18u,&FUN_0010ce18_0x10ce18);
    constexpr uint32_t transformedDescriptor=0x4500u;
    std::memcpy(ram.data()+transformedDescriptor,ram.data()+descriptor,0x38u);
    write32(query+8,transformedDescriptor);
    const float identity[16]={1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
    const float zeroTranslation[4]={0,0,0,0};
    std::memcpy(ram.data()+query+0x10u,zeroTranslation,sizeof(zeroTranslation));
    std::memcpy(ram.data()+query+0x20u,identity,sizeof(identity));
    std::memcpy(ram.data()+query+0x60u,identity,sizeof(identity));
    const uint32_t transformedFrameStack=stack-0x180u;
    write32(transformedFrameStack+0xb0u,2u);
    write32(transformedFrameStack+0xb8u,output);
    write32(transformedFrameStack+0xc0u,0u);
    write32(transformedFrameStack+0xc4u,1u);
    const uint64_t savedTransformedReturn=returnPc;
    std::memcpy(ram.data()+transformedFrameStack+0xd0u,&savedTransformedReturn,sizeof(savedTransformedReturn));
    writeVector(transformedFrameStack,{0.25f,0.25f,1.0f,0});
    writeVector(transformedFrameStack+0x20u,{0.0f,0.0f,-2.0f,0});
    std::memcpy(ram.data()+output+12,&previousT,sizeof(previousT));
    check(ram[transformedDescriptor+0x0au]==1u,"transformed resume keeps the small-face descriptor flag");
    R5900Context transformedResume;
    transformedResume.pc=0x10c9f8u;
    transformedResume.f[20]=1.0f;
    setReg(transformedResume,16,transformedFrameStack+0x30u);
    setReg(transformedResume,17,transformedFrameStack+0x10u);
    setReg(transformedResume,19,query);
    setReg(transformedResume,20,transformedFrameStack+0x50u);
    setReg(transformedResume,21,2u);
    setReg(transformedResume,22,query+0x20u);
    setReg(transformedResume,23,transformedFrameStack+0xa0u);
    setReg(transformedResume,29,transformedFrameStack);
    setReg(transformedResume,30,transformedFrameStack+0x60u);
    setReg(transformedResume,31,returnPc);
    runtime.eeScheduler().reset(ram.data(),transformedResume);
    runtime.captureCollisionCandidates(&transformedResume,ram.data(),candidates,2u,transformedFrameStack);
    std::memcpy(ram.data()+candidates,overwrittenCandidates,sizeof(overwrittenCandidates));
    std::memcpy(ram.data()+2,&staleCandidate,sizeof(staleCandidate));
    collisionAccepted=0;
    collisionAcceptedT=0.0f;
    completed=false;
    for(uint32_t step=0;step<64 && !completed;++step) {
        const uint32_t pc=transformedResume.pc;
        completed=runtime.dispatchGuestBranch(ram.data(),&transformedResume,pc,pc,returnPc,
                                              PS2Runtime::GuestBranchKind::DirectCall,
                                              "transformed-collision-candidate-resume");
        check(transformedResume.pc!=pc || completed,"resumed transformed collision loop makes guest progress");
    }
    check(completed && getRegU32(&transformedResume,2)==1u && collisionAccepted==1u,
          "transformed sweep thunk reads the captured second candidate instead of RDRAM at its offset");
    check(std::fabs(collisionAcceptedT-0.5f)<0.00001f,
          "transformed resumed sweep preserves the second candidate hit fraction");
    checkCollisionSnapshotReleased(runtime,transformedResume,transformedFrameStack,ram.data());
    std::puts("PASS: direct and transformed collision thunks preserve candidates across checkpoints");
}

static uint32_t collisionFixtureBlock=0;
static void collisionLoaderNoop(uint8_t*,R5900Context* ctx,PS2Runtime*) {
    setReturnU32(ctx,0);
    ctx->pc=getRegU32(ctx,31);
}
static void collisionLoaderLookupMiss(uint8_t*,R5900Context* ctx,PS2Runtime*) {
    setReturnU32(ctx,0);
    ctx->pc=getRegU32(ctx,31);
}
static void collisionLoaderName(uint8_t*,R5900Context* ctx,PS2Runtime*) {
    setReturnU32(ctx,0x8000u);
    ctx->pc=getRegU32(ctx,31);
}
static void collisionLoaderBlock(uint8_t*,R5900Context* ctx,PS2Runtime*) {
    setReturnU32(ctx,collisionFixtureBlock);
    ctx->pc=getRegU32(ctx,31);
}
static uint32_t readRam32(const std::vector<uint8_t>& ram,uint32_t address) {
    uint32_t value=0;
    std::memcpy(&value,ram.data()+address,sizeof(value));
    return value;
}
static uint16_t readRam16(const std::vector<uint8_t>& ram,uint32_t address) {
    uint16_t value=0;
    std::memcpy(&value,ram.data()+address,sizeof(value));
    return value;
}
static void prepareCollisionAcceptance(std::vector<uint8_t>& ram,uint32_t query,uint32_t output,
                                       uint16_t requiredMask) {
    constexpr uint32_t callbacks=0x8500u;
    const uint32_t firstCallback=0x2200u,secondCallback=0x2210u;
    const uint16_t callbackOffset=0;
    std::memcpy(ram.data()+callbacks+0x18u,&callbackOffset,sizeof(callbackOffset));
    std::memcpy(ram.data()+callbacks+0x1cu,&firstCallback,sizeof(firstCallback));
    std::memcpy(ram.data()+callbacks+0x20u,&callbackOffset,sizeof(callbackOffset));
    std::memcpy(ram.data()+callbacks+0x24u,&secondCallback,sizeof(secondCallback));
    std::memcpy(ram.data()+query+0xcu,&callbacks,sizeof(callbacks));
    std::memset(ram.data()+output,0,96);
    const float previousT=1.0f;
    const uint16_t ignoreMask=0;
    const uint32_t notify=0x2220u;
    std::memcpy(ram.data()+output+0x34u,&previousT,sizeof(previousT));
    std::memcpy(ram.data()+output+0x38u,&ignoreMask,sizeof(ignoreMask));
    std::memcpy(ram.data()+output+0x3au,&requiredMask,sizeof(requiredMask));
    std::memcpy(ram.data()+output+0x54u,&notify,sizeof(notify));
    const uint32_t disabled=0;
    std::memcpy(ram.data()+0x2f9bacu,&disabled,sizeof(disabled));
}
struct CollisionBlockLayout {
    uint32_t descriptor=0;
    uint32_t vertices=0;
    uint32_t faces=0;
    uint32_t bsp=0;
    uint32_t indices=0;
};
template<typename Fixture>
static CollisionBlockLayout buildCollisionFixtureBlock(std::vector<uint8_t>& ram,uint32_t block) {
    constexpr uint32_t largeFaces=Fixture::descriptor[10]==0 ? Fixture::faceCount : 0;
    constexpr uint32_t smallFaces=Fixture::descriptor[10]!=0 ? Fixture::faceCount : 0;
    constexpr uint32_t faceStride=Fixture::descriptor[10]==0 ? 12u : 8u;
    const uint32_t vertices=(block+0x20u+sizeof(Fixture::descriptor)+15u)&~15u;
    const uint32_t faces=vertices+Fixture::vertexCount*16u;
    const uint32_t bspSizeField=faces+largeFaces*12u+smallFaces*8u;
    const uint32_t bsp=bspSizeField+4u;
    const uint32_t indices=bsp+sizeof(Fixture::bsp);
    const auto write32=[&](uint32_t address,uint32_t value) {
        std::memcpy(ram.data()+address,&value,sizeof(value));
    };
    write32(block,8u);
    write32(block+4u,1u);
    write32(block+8u,Fixture::vertexCount);
    write32(block+0xcu,largeFaces);
    write32(block+0x10u,smallFaces);
    std::memcpy(ram.data()+block+0x20u,Fixture::descriptor,sizeof(Fixture::descriptor));
    std::memcpy(ram.data()+vertices,Fixture::vertices,sizeof(Fixture::vertices));
    std::memcpy(ram.data()+faces,Fixture::faces,Fixture::faceCount*faceStride);
    write32(bspSizeField,sizeof(Fixture::bsp));
    std::memcpy(ram.data()+bsp,Fixture::bsp,sizeof(Fixture::bsp));
    for(size_t i=0;i<sizeof(Fixture::indices)/sizeof(Fixture::indices[0]);++i) {
        const uint16_t index=Fixture::indices[i];
        std::memcpy(ram.data()+indices+i*2u,&index,sizeof(index));
    }
    return {block+0x20u,vertices,faces,bsp,indices};
}
static bool runCollisionGuest(PS2Runtime& runtime,std::vector<uint8_t>& ram,R5900Context& ctx,
                              uint32_t entry,uint32_t returnPc,const char* label,uint32_t& yields) {
    runtime.eeScheduler().reset(ram.data(),ctx);
    yields=0;
    for(uint32_t step=0;step<512;++step) {
        const uint32_t pc=ctx.pc;
        const bool completed=runtime.dispatchGuestBranch(ram.data(),&ctx,pc,pc,returnPc,
                                                         PS2Runtime::GuestBranchKind::DirectCall,label);
        if(completed) {
            check(ctx.pc==returnPc,label);
            return true;
        }
        ++yields;
    }
    check(false,label);
    return false;
}
template<typename Fixture>
static void verifyCollisionFlagCallbacks(PS2Runtime& runtime,std::vector<uint8_t>& ram,
                                         const CollisionBlockLayout& layout,uint32_t& yields) {
    constexpr uint32_t query=0x4000u,stack=0x9000u,returnPc=0x2000u;
    constexpr uint32_t faceStride=Fixture::descriptor[10]==0 ? 12u : 8u;
    std::memcpy(ram.data()+query+8u,&layout.descriptor,sizeof(layout.descriptor));
    for(uint32_t face=0;face<Fixture::faceCount;++face) {
        for(uint32_t callbackIndex=0;callbackIndex<2u;++callbackIndex) {
            const uint32_t callback=callbackIndex==0u ? 0x10c610u : 0x10c648u;
            const uint32_t expected=readRam16(ram,layout.faces+face*faceStride+callbackIndex*2u);
            R5900Context ctx;
            ctx.pc=callback;
            ctx.r[4]=_mm_cvtsi32_si128(query);
            ctx.r[5]=_mm_cvtsi32_si128(face);
            ctx.r[29]=_mm_cvtsi32_si128(stack);
            ctx.r[31]=_mm_cvtsi32_si128(returnPc);
            check(runCollisionGuest(runtime,ram,ctx,callback,returnPc,"bedroom face flag callback",yields),
                  "bedroom face flag callback returns");
            check(getRegU32(&ctx,2)==expected,"bedroom face flag callback uses the original face stride");
        }
    }
}
template<typename Fixture>
static void verifyCollisionRelocation(const std::vector<uint8_t>& ram,const CollisionBlockLayout& layout) {
    check(readRam32(ram,layout.descriptor+0x0cu)==layout.faces,"COL face base is relocated");
    check(readRam32(ram,layout.descriptor+0x30u)==layout.vertices,"COL vertex base is relocated");
    check(readRam32(ram,layout.descriptor+0x34u)==layout.bsp,"COL BSP root is relocated");
    check(std::memcmp(ram.data()+layout.vertices,Fixture::vertices,sizeof(Fixture::vertices))==0,
          "COL vertex payload survives relocation");
    constexpr uint32_t faceStride=Fixture::descriptor[10]==0 ? 12u : 8u;
    check(std::memcmp(ram.data()+layout.faces,Fixture::faces,Fixture::faceCount*faceStride)==0,
          "COL face payload survives relocation");
    if(sizeof(Fixture::bsp)>20u) {
        check(readRam32(ram,layout.bsp+8u)==layout.bsp+16u,"COL internal left child is relocated");
        check(readRam32(ram,layout.bsp+0xcu)==layout.bsp+36u,"COL internal right child is relocated");
        check(readRam32(ram,layout.bsp+16u+8u)==0 && readRam32(ram,layout.bsp+16u+0xcu)==0,
              "COL left leaf sentinels are relocated");
        check(readRam32(ram,layout.bsp+36u+8u)==0 && readRam32(ram,layout.bsp+36u+0xcu)==0,
              "COL right leaf sentinels are relocated");
        check(readRam32(ram,layout.bsp+16u+16u)==layout.indices,"COL left leaf index base is relocated");
        check(readRam32(ram,layout.bsp+36u+16u)==layout.indices+22u,
              "COL right leaf index base is relocated");
    } else {
        check(readRam32(ram,layout.bsp+8u)==0 && readRam32(ram,layout.bsp+0xcu)==0,
              "COL leaf sentinels are relocated");
        check(readRam32(ram,layout.bsp+16u)==layout.indices,"COL leaf index base is relocated");
    }
}
static bool collisionBroadphaseProbeRan=false;
static bool collisionBroadphaseCheckpointSuppressed=false;
static void collisionBroadphaseProbe(uint8_t* ram,R5900Context* ctx,PS2Runtime* runtime) {
    collisionBroadphaseProbeRan=true;
    runtime->eeScheduler().requestStop();
    collisionBroadphaseCheckpointSuppressed=!runtime->eeCheckpointDue();
    FUN_0010e6d8_0x10e6d8(ram,ctx,runtime);
}
static void collisionBroadphaseOverwriteStub(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
{
    constexpr uint32_t count = 18;
    std::memcpy(rdram + 0x411268, bedroom_collision_fixture::SmallObjectFixture::indices + 11,
                count * sizeof(uint16_t));
    std::memcpy(rdram + getRegU32(ctx, 6), &count, sizeof(count));
    runtime->captureCollisionCandidates(ctx, rdram, 0x411268, count, getRegU32(ctx, 29));
    std::memcpy(rdram + 0x411268, bedroom_collision_fixture::SmallObjectFixture::indices,
                11 * sizeof(uint16_t));
    const uint32_t overwrittenCount = 11;
    std::memcpy(rdram + 0x346B08, &overwrittenCount, sizeof(overwrittenCount));
    setReturnU32(ctx, 0x411268);
    ctx->pc = getRegU32(ctx, 31);
}
static uint32_t runCollisionBroadphase(PS2Runtime& runtime,std::vector<uint8_t>& ram,
                                       uint32_t descriptor,uint32_t bounds,uint32_t& yields) {
    constexpr uint32_t countAddress=0x8200u,stack=0x9000u,returnPc=0x2000u;
    R5900Context ctx;
    ctx.pc=0x10e7d8u;
    ctx.r[4]=_mm_cvtsi32_si128(descriptor);
    ctx.r[5]=_mm_cvtsi32_si128(bounds);
    ctx.r[6]=_mm_cvtsi32_si128(countAddress);
    ctx.r[29]=_mm_cvtsi32_si128(stack);
    ctx.r[31]=_mm_cvtsi32_si128(returnPc);
    check(runCollisionGuest(runtime,ram,ctx,0x10e7d8u,returnPc,"bedroom broadphase",yields),
          "bedroom broadphase returns");
    check(getRegU32(&ctx,29)==stack,"bedroom broadphase restores the stack");
    check(getRegU32(&ctx,2)==(readRam32(ram,descriptor+0x34u)!=0u ? 0x411268u : 0x2f9bb8u),
          "bedroom broadphase returns the matching candidate pool");
    const uint32_t count=readRam32(ram,countAddress);
    for(uint32_t i=0;i<count;++i) {
        check(runtime.collisionCandidateAt(&ctx,i*2u,ram.data())==readRam16(ram,getRegU32(&ctx,2)+i*2u),
              "bedroom broadphase captures its candidate pool before returning");
    }
    runtime.releaseCollisionCandidates(&ctx);
    return count;
}
static void testBedroomCollisionPipeline(PS2Runtime& runtime,std::vector<uint8_t>& ram) {
    using namespace bedroom_collision_fixture;
    constexpr uint32_t instance=0x4000u,smallBlock=0x10000u,largeBlock=0x14000u;
    constexpr uint32_t stack=0x9000u,returnPc=0x2000u;
    runtime.registerFunction(0x197450u,&FUN_00197450_0x197450);
    runtime.registerFunctionRange(0x197450u,0x197640u,&FUN_00197450_0x197450);
    runtime.registerFunction(0x10dd88u,&FUN_0010dd88_0x10dd88);
    runtime.registerFunctionRange(0x10dd88u,0x10dddcu,&FUN_0010dd88_0x10dd88);
    runtime.registerFunction(0x10df40u,&FUN_0010df40_0x10df40);
    runtime.registerFunctionRange(0x10df40u,0x10dfdcu,&FUN_0010df40_0x10df40);
    runtime.registerFunction(0x10e6d8u,&FUN_0010e6d8_0x10e6d8);
    runtime.registerFunctionRange(0x10e6d8u,0x10e7d4u,&FUN_0010e6d8_0x10e6d8);
    runtime.registerFunction(0x10e7d8u,&FUN_0010e7d8_0x10e7d8);
    runtime.registerFunctionRange(0x10e7d8u,0x10e83cu,&FUN_0010e7d8_0x10e7d8);
    runtime.registerFunction(0x100670u,&FUN_00100670_0x100670);
    runtime.registerFunctionRange(0x100670u,0x1006e4u,&FUN_00100670_0x100670);
    runtime.registerFunction(0x100760u,&FUN_00100760_0x100760);
    runtime.registerFunctionRange(0x100760u,0x1007f8u,&FUN_00100760_0x100760);
    runtime.registerFunction(0x2cd3bcu,&collisionLoaderNoop);
    runtime.registerFunction(0x2dd0d0u,&collisionLoaderLookupMiss);
    runtime.registerFunction(0x2ccfb4u,&collisionLoaderNoop);
    runtime.registerFunction(0x193090u,&collisionLoaderName);
    runtime.registerFunction(0x26cc00u,&collisionLoaderNoop);
    runtime.registerFunction(0x2705c0u,&collisionLoaderBlock);
    runtime.registerFunction(0x26cc08u,&collisionLoaderNoop);
    runtime.registerFunction(0x10dfe0u,&collisionLoaderNoop);
    runtime.registerFunction(0x109c10u,&FUN_00109c10_0x109c10);
    runtime.registerFunctionRange(0x109c10u,0x109f44u,&FUN_00109c10_0x109c10);
    runtime.registerFunction(0x10d8a8u,&sub_0010D8A8_0x10d8a8);
    runtime.registerFunctionRange(0x10d8a8u,0x10da08u,&sub_0010D8A8_0x10d8a8);
    runtime.registerFunction(0x10c610u,&sub_0010C610_0x10c610);
    runtime.registerFunction(0x10c648u,&sub_0010C648_0x10c648);
    runtime.registerFunction(0x10cfa8u,&FUN_0010cfa8_0x10cfa8);
    runtime.registerFunction(0x2200u,&collisionFilterStub);
    runtime.registerFunction(0x2210u,&collisionMetadataStub);
    runtime.registerFunction(0x2220u,&collisionNotifyStub);
    runtime.registerFunction(0x10c908u,&FUN_0010c908_0x10c908);
    runtime.registerFunctionRange(0x10c908u,0x10ccb0u,&FUN_0010c908_0x10c908);
    runtime.registerFunction(0x10b698u,&FUN_0010b698_0x10b698);
    runtime.registerFunctionRange(0x10b698u,0x10b7c4u,&FUN_0010b698_0x10b698);
    runtime.registerFunction(0x10ce18u,&FUN_0010ce18_0x10ce18);
    runtime.registerFunctionRange(0x10ce18u,0x10ceb8u,&FUN_0010ce18_0x10ce18);
    runtime.registerFunction(0x10ceb8u,&FUN_0010ceb8_0x10ceb8);
    runtime.registerFunctionRange(0x10ceb8u,0x10cf04u,&FUN_0010ceb8_0x10ceb8);
    runtime.registerFunction(0x1000c0u,&FUN_001000c0_0x1000c0);
    runtime.registerFunctionRange(0x1000c0u,0x1000f4u,&FUN_001000c0_0x1000c0);

    collisionFixtureBlock=smallBlock;
    const CollisionBlockLayout small=buildCollisionFixtureBlock<SmallObjectFixture>(ram,smallBlock);
    std::memcpy(ram.data()+instance+0x90u,SmallObjectFixture::descriptor+0x10u,32u);
    R5900Context loader;
    loader.pc=0x197450u;
    loader.r[4]=_mm_cvtsi32_si128(instance);
    loader.r[29]=_mm_cvtsi32_si128(stack);
    loader.r[31]=_mm_cvtsi32_si128(returnPc);
    uint32_t yields=0;
    check(runCollisionGuest(runtime,ram,loader,0x197450u,returnPc,"bedroom COL loader",yields),
          "bedroom COL loader returns");
    check(getRegU32(&loader,2)==1u && getRegU32(&loader,29)==stack,
          "bedroom COL loader reports success and restores the stack");
    check(readRam32(ram,instance+0x88u)==1u && readRam32(ram,instance+0x8cu)==small.descriptor,
          "bedroom COL loader publishes the relocated descriptor");
    verifyCollisionRelocation<SmallObjectFixture>(ram,small);
    verifyCollisionFlagCallbacks<SmallObjectFixture>(runtime,ram,small,yields);
    check(std::memcmp(ram.data()+instance+0x90u,SmallObjectFixture::descriptor+0x10u,12u)==0 &&
          std::memcmp(ram.data()+instance+0xa0u,SmallObjectFixture::descriptor+0x20u,12u)==0,
          "bedroom COL loader expands the object AABB");

    constexpr uint32_t minimum=0x8100u,maximum=0x8110u;
    float spanningMinimum[4]{},spanningMaximum[4]{};
    std::memcpy(spanningMinimum,SmallObjectFixture::descriptor+0x10u,16u);
    std::memcpy(spanningMaximum,SmallObjectFixture::descriptor+0x20u,16u);
    spanningMinimum[2]=-1800.0f;
    spanningMaximum[2]=-1500.0f;
    std::memcpy(ram.data()+minimum,spanningMinimum,16u);
    std::memcpy(ram.data()+maximum,spanningMaximum,16u);
    collisionBroadphaseProbeRan=false;
    collisionBroadphaseCheckpointSuppressed=false;
    runtime.registerFunction(0x10e6d8u,&collisionBroadphaseProbe);
    const uint32_t smallCount=runCollisionBroadphase(runtime,ram,small.descriptor,minimum,yields);
    runtime.registerFunction(0x10e6d8u,&FUN_0010e6d8_0x10e6d8);
    check(collisionBroadphaseProbeRan && collisionBroadphaseCheckpointSuppressed,
          "bedroom broadphase keeps its shared candidate pool atomic across checkpoints");
    check(smallCount==sizeof(SmallObjectFixture::indices)/sizeof(SmallObjectFixture::indices[0]),
          "bedroom small-face BSP returns every candidate from both leaves");
    for(size_t i=0;i<sizeof(SmallObjectFixture::indices)/sizeof(SmallObjectFixture::indices[0]);++i) {
        check(readRam16(ram,0x411268u+i*2u)==SmallObjectFixture::indices[i],
              "bedroom small-face BSP preserves leaf traversal order");
    }

    constexpr uint32_t query=0x4000u,start=0x8300u,end=0x8310u,direction=0x8320u,output=0x8400u;
    const uint32_t writeDescriptor=small.descriptor;
    std::memcpy(ram.data()+query+8u,&writeDescriptor,sizeof(writeDescriptor));
    const float startVector[4]={2708.1041667f,640.1875f,-1512.9375f,0.0f};
    const float endVector[4]={2708.1041667f,640.1875f,-1712.9375f,0.0f};
    const float directionVector[4]={0.0f,0.0f,-200.0f,0.0f};
    std::memcpy(ram.data()+start,startVector,sizeof(startVector));
    std::memcpy(ram.data()+end,endVector,sizeof(endVector));
    std::memcpy(ram.data()+direction,directionVector,sizeof(directionVector));
    collisionFilterMask=0xffffu;
    collisionNotifications=0;
    collisionFilterCalls=0;
    collisionMetadataCalls=0;
    collisionFirstAcceptedT=0.0f;
    prepareCollisionAcceptance(ram,query,output,0xffffu);
    R5900Context sweep;
    sweep.pc=0x10c228u;
    sweep.r[4]=_mm_cvtsi32_si128(query);
    sweep.r[5]=_mm_cvtsi32_si128(start);
    sweep.r[6]=_mm_cvtsi32_si128(direction);
    sweep.r[7]=_mm_cvtsi32_si128(output);
    sweep.r[29]=_mm_cvtsi32_si128(stack);
    sweep.r[31]=_mm_cvtsi32_si128(returnPc);
    check(runCollisionGuest(runtime,ram,sweep,0x10c228u,returnPc,"bedroom collision sweep",yields),
          "bedroom collision sweep returns");
    check(yields>0u,"bedroom collision sweep resumes after a cooperative checkpoint");
    check(getRegU32(&sweep,2)==1u && collisionNotifications>0u,
          "bedroom collision sweep accepts a hit through the real callback masks");
    check(std::fabs(collisionFirstAcceptedT-0.5f)<0.00001f,
          "bedroom collision sweep preserves the real triangle hit fraction");
    check(readRam32(ram,0x346b08u)==18u,"bedroom collision sweep uses the selected BSP leaf");
    check(getRegU32(&sweep,29)==stack,"bedroom collision sweep restores the stack");
    float normal[4]{};
    std::memcpy(normal,ram.data()+output,sizeof(normal));
    check(std::fabs(std::fabs(normal[2])-1.0f)<0.00001f,
          "bedroom collision sweep forwards the real triangle normal");

    const float identity[16]={1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
    const float zeroTranslation[4]={0,0,0,0};
    std::memcpy(ram.data()+query+0x10u,zeroTranslation,sizeof(zeroTranslation));
    std::memcpy(ram.data()+query+0x20u,identity,sizeof(identity));
    std::memcpy(ram.data()+query+0x60u,identity,sizeof(identity));
    collisionNotifications=0;
    collisionFirstAcceptedT=0.0f;
    prepareCollisionAcceptance(ram,query,output,0);
    const uint32_t originalFirstCallback=0x10c610u,originalSecondCallback=0x10c648u;
    std::memcpy(ram.data()+0x8500u+0x1cu,&originalFirstCallback,sizeof(originalFirstCallback));
    std::memcpy(ram.data()+0x8500u+0x24u,&originalSecondCallback,sizeof(originalSecondCallback));
    R5900Context transformed;
    transformed.pc=0x10c908u;
    transformed.r[4]=_mm_cvtsi32_si128(query);
    transformed.r[5]=_mm_cvtsi32_si128(start);
    transformed.r[7]=_mm_cvtsi32_si128(output);
    transformed.r[29]=_mm_cvtsi32_si128(stack);
    transformed.r[31]=_mm_cvtsi32_si128(returnPc);
    check(runCollisionGuest(runtime,ram,transformed,0x10c908u,returnPc,"bedroom transformed sweep",yields),
          "bedroom transformed sweep returns");
    check(getRegU32(&transformed,2)==1u && collisionNotifications>0u &&
          std::fabs(collisionFirstAcceptedT-0.5f)<0.00001f,
          "bedroom transformed identity sweep preserves the real hit");
    check(readRam16(ram,output+0x3cu)==0x2080u && readRam32(ram,output+0x40u)==0x1au,
          "bedroom transformed sweep uses both original face-flag callbacks");
    check(getRegU32(&transformed,29)==stack,"bedroom transformed sweep restores the stack");

    std::array<uint16_t,18> savedRightLeaf{};
    std::memcpy(savedRightLeaf.data(),ram.data()+small.indices+11u*2u,savedRightLeaf.size()*sizeof(uint16_t));
    constexpr uint16_t reorderedRightLeaf[18]={
        1,2,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,0
    };
    std::memcpy(ram.data()+small.indices+11u*2u,reorderedRightLeaf,sizeof(reorderedRightLeaf));

    constexpr uint16_t leftLeafCount=11;
    const uint32_t overwrittenCount=leftLeafCount;
    collisionNotifications=0;
    collisionFirstAcceptedT=0.0f;
    prepareCollisionAcceptance(ram,query,output,0xffffu);
    R5900Context legacyInterrupted;
    legacyInterrupted.pc=0x10c228u;
    legacyInterrupted.r[4]=_mm_cvtsi32_si128(query);
    legacyInterrupted.r[5]=_mm_cvtsi32_si128(start);
    legacyInterrupted.r[6]=_mm_cvtsi32_si128(direction);
    legacyInterrupted.r[7]=_mm_cvtsi32_si128(output);
    legacyInterrupted.r[29]=_mm_cvtsi32_si128(stack);
    legacyInterrupted.r[31]=_mm_cvtsi32_si128(returnPc);
    runtime.eeScheduler().reset(ram.data(),legacyInterrupted);
    runtime.registerFunction(0x109f48u,&collisionWrapperPauseStub);
    collisionWrapperPauseArmed=true;
    bool legacyCaptured=false;
    try {
        for(uint32_t step=0;step<512;++step) {
            const uint32_t pc=legacyInterrupted.pc;
            const bool completed=runtime.dispatchGuestBranch(ram.data(),&legacyInterrupted,pc,pc,returnPc,
                                        PS2Runtime::GuestBranchKind::DirectCall,"bedroom interrupted legacy sweep");
            if(completed) {
                break;
            }
        }
    } catch(const CollisionWrapperPause&) {
        legacyCaptured=getRegU32(&legacyInterrupted,19)==0u && readRam32(ram,0x346b08u)!=0u;
    }
    runtime.registerFunction(0x109f48u,&FUN_00109f48_0x109f48);
    check(legacyCaptured,"bedroom legacy sweep captures its candidates before completing");
    for(uint32_t i=0;i<leftLeafCount;++i) {
        const uint16_t index=SmallObjectFixture::indices[i];
        std::memcpy(ram.data()+0x411268u+i*2u,&index,sizeof(index));
    }
    std::memcpy(ram.data()+0x346b08u,&overwrittenCount,sizeof(overwrittenCount));
    check(runCollisionGuest(runtime,ram,legacyInterrupted,0x10c228u,returnPc,
                            "bedroom interrupted legacy sweep resume",yields),
          "bedroom interrupted legacy sweep returns");
    check(getRegU32(&legacyInterrupted,2)==1u && collisionNotifications>0u &&
          std::fabs(collisionFirstAcceptedT-0.5f)<0.00001f,
          "bedroom legacy sweep preserves its hit after another broadphase overwrites the shared pool");

    collisionNotifications=0;
    collisionFirstAcceptedT=0.0f;
    prepareCollisionAcceptance(ram,query,output,0xffffu);
    transformed=R5900Context{};
    transformed.pc=0x10c908u;
    transformed.r[4]=_mm_cvtsi32_si128(query);
    transformed.r[5]=_mm_cvtsi32_si128(start);
    transformed.r[7]=_mm_cvtsi32_si128(output);
    transformed.r[29]=_mm_cvtsi32_si128(stack);
    transformed.r[31]=_mm_cvtsi32_si128(returnPc);
    runtime.eeScheduler().reset(ram.data(),transformed);
    runtime.registerFunction(0x109f48u,&collisionWrapperPauseStub);
    check(runtime.lookupFunction(0x109f48u)==&collisionWrapperPauseStub,"collision pause wrapper is registered");
    collisionWrapperPauseArmed=true;
    bool poolOverwritten=false;
    try {
        for(uint32_t step=0;step<512;++step) {
            const uint32_t pc=transformed.pc;
            const bool completed=runtime.dispatchGuestBranch(ram.data(),&transformed,pc,pc,returnPc,
                                        PS2Runtime::GuestBranchKind::DirectCall,"bedroom interrupted sweep");
            if(completed) {
                break;
            }
        }
    } catch(const CollisionWrapperPause&) {
        poolOverwritten=getRegU32(&transformed,21)==0u && readRam32(ram,0x346b08u)!=0u;
    }
    runtime.registerFunction(0x109f48u,&FUN_00109f48_0x109f48);
    check(poolOverwritten,"bedroom sweep captures its candidates before completing");
    for(uint32_t i=0;i<leftLeafCount;++i) {
        const uint16_t index=SmallObjectFixture::indices[i];
        std::memcpy(ram.data()+0x411268u+i*2u,&index,sizeof(index));
    }
    std::memcpy(ram.data()+0x346b08u,&overwrittenCount,sizeof(overwrittenCount));
    check(runCollisionGuest(runtime,ram,transformed,0x10c908u,returnPc,"bedroom interrupted sweep resume",yields),
          "bedroom interrupted sweep returns");
    check(getRegU32(&transformed,2)==1u && collisionNotifications>0u &&
          std::fabs(collisionFirstAcceptedT-0.5f)<0.00001f,
          "bedroom sweep preserves its hit after another broadphase overwrites the shared pool");

    collisionNotifications=0;
    collisionFirstAcceptedT=0.0f;
    prepareCollisionAcceptance(ram,query,output,0xffffu);
    transformed=R5900Context{};
    transformed.pc=0x10c908u;
    transformed.r[4]=_mm_cvtsi32_si128(query);
    transformed.r[5]=_mm_cvtsi32_si128(start);
    transformed.r[7]=_mm_cvtsi32_si128(output);
    transformed.r[29]=_mm_cvtsi32_si128(stack);
    transformed.r[31]=_mm_cvtsi32_si128(returnPc);
    runtime.registerFunction(0x10e7d8u,&collisionBroadphaseOverwriteStub);
    check(runCollisionGuest(runtime,ram,transformed,0x10c908u,returnPc,
                            "bedroom broadphase return race",yields),
          "bedroom broadphase return race returns");
    runtime.registerFunction(0x10e7d8u,&FUN_0010e7d8_0x10e7d8);
    check(getRegU32(&transformed,2)==1u && collisionNotifications>0u &&
          std::fabs(collisionFirstAcceptedT-0.5f)<0.00001f,
          "bedroom sweep keeps candidates captured before the broadphase return checkpoint");
    std::memcpy(ram.data()+small.indices+11u*2u,savedRightLeaf.data(),
                savedRightLeaf.size()*sizeof(uint16_t));

    collisionFilterMask=0;
    collisionNotifications=0;
    prepareCollisionAcceptance(ram,query,output,1);
    transformed=R5900Context{};
    transformed.pc=0x10c908u;
    transformed.r[4]=_mm_cvtsi32_si128(query);
    transformed.r[5]=_mm_cvtsi32_si128(start);
    transformed.r[7]=_mm_cvtsi32_si128(output);
    transformed.r[29]=_mm_cvtsi32_si128(stack);
    transformed.r[31]=_mm_cvtsi32_si128(returnPc);
    check(runCollisionGuest(runtime,ram,transformed,0x10c908u,returnPc,"bedroom rejected sweep",yields),
          "bedroom rejected transformed sweep returns");
    check(getRegU32(&transformed,2)==0u && collisionNotifications==0u,
          "real collision masks reject a filtered transformed hit");
    float retainedT=0.0f;
    std::memcpy(&retainedT,ram.data()+output+0x34u,sizeof(retainedT));
    check(retainedT==1.0f,"rejected transformed hit preserves the previous result");

    collisionFilterMask=0xffffu;
    collisionNotifications=0;
    collisionFirstAcceptedT=0.0f;
    const float translation[4]={100.0f,-50.0f,25.0f,0.0f};
    float translatedStart[4]{},translatedEnd[4]{};
    std::memcpy(translatedStart,startVector,sizeof(translatedStart));
    std::memcpy(translatedEnd,endVector,sizeof(translatedEnd));
    for(int i=0;i<3;++i) {
        translatedStart[i]+=translation[i];
        translatedEnd[i]+=translation[i];
    }
    std::memcpy(ram.data()+query+0x10u,translation,sizeof(translation));
    std::memcpy(ram.data()+start,translatedStart,sizeof(translatedStart));
    std::memcpy(ram.data()+end,translatedEnd,sizeof(translatedEnd));
    prepareCollisionAcceptance(ram,query,output,0xffffu);
    transformed=R5900Context{};
    transformed.pc=0x10c908u;
    transformed.r[4]=_mm_cvtsi32_si128(query);
    transformed.r[5]=_mm_cvtsi32_si128(start);
    transformed.r[7]=_mm_cvtsi32_si128(output);
    transformed.r[29]=_mm_cvtsi32_si128(stack);
    transformed.r[31]=_mm_cvtsi32_si128(returnPc);
    check(runCollisionGuest(runtime,ram,transformed,0x10c908u,returnPc,"bedroom translated sweep",yields),
          "bedroom translated sweep returns");
    check(getRegU32(&transformed,2)==1u && std::fabs(collisionFirstAcceptedT-0.5f)<0.00001f,
          "bedroom translated sweep preserves the local hit fraction");
    float worldPoint[4]{};
    std::memcpy(worldPoint,ram.data()+output+0x10u,sizeof(worldPoint));
    for(int i=0;i<3;++i) {
        const float expected=startVector[i]+directionVector[i]*0.5f+translation[i];
        check(std::fabs(worldPoint[i]-expected)<0.0001f,
              "bedroom transformed sweep returns the world-space hit point");
    }

    collisionFilterMask=0xffffu;
    collisionNotifications=0;
    collisionFirstAcceptedT=0.0f;
    const float inverseQuarterTurn[16]={
        0.0f,-1.0f,0.0f,0.0f,
        1.0f,0.0f,0.0f,0.0f,
        0.0f,0.0f,1.0f,0.0f,
        0.0f,0.0f,0.0f,1.0f,
    };
    const float forwardQuarterTurn[16]={
        0.0f,1.0f,0.0f,0.0f,
        -1.0f,0.0f,0.0f,0.0f,
        0.0f,0.0f,1.0f,0.0f,
        0.0f,0.0f,0.0f,1.0f,
    };
    float rotatedStart[4]={
        translation[0]-startVector[1],
        translation[1]+startVector[0],
        translation[2]+startVector[2],
        0.0f,
    };
    float rotatedEnd[4]={
        translation[0]-endVector[1],
        translation[1]+endVector[0],
        translation[2]+endVector[2],
        0.0f,
    };
    constexpr uint32_t collisionObject=0x8600u,matrixInput=0x8700u;
    std::memcpy(ram.data()+collisionObject+0x20u,identity,sizeof(identity));
    std::memcpy(ram.data()+matrixInput,forwardQuarterTurn,sizeof(forwardQuarterTurn));
    R5900Context matrixConstructor;
    matrixConstructor.pc=0x10d8a8u;
    matrixConstructor.r[4]=_mm_cvtsi32_si128(collisionObject);
    matrixConstructor.r[5]=_mm_cvtsi32_si128(matrixInput);
    matrixConstructor.r[29]=_mm_cvtsi32_si128(stack);
    matrixConstructor.r[31]=_mm_cvtsi32_si128(returnPc);
    check(runCollisionGuest(runtime,ram,matrixConstructor,0x10d8a8u,returnPc,
                            "bedroom collision matrix constructor",yields),
          "bedroom collision matrix constructor returns");
    check(std::memcmp(ram.data()+collisionObject+0x20u,forwardQuarterTurn,sizeof(forwardQuarterTurn))==0 &&
          std::memcmp(ram.data()+collisionObject+0x60u,inverseQuarterTurn,sizeof(inverseQuarterTurn))==0,
          "original collision setter builds forward and inverse rotation storage");
    std::memcpy(ram.data()+query+0x20u,ram.data()+collisionObject+0x20u,128u);
    std::memcpy(ram.data()+start,rotatedStart,sizeof(rotatedStart));
    std::memcpy(ram.data()+end,rotatedEnd,sizeof(rotatedEnd));
    prepareCollisionAcceptance(ram,query,output,0xffffu);
    transformed=R5900Context{};
    transformed.pc=0x10c908u;
    transformed.r[4]=_mm_cvtsi32_si128(query);
    transformed.r[5]=_mm_cvtsi32_si128(start);
    transformed.r[7]=_mm_cvtsi32_si128(output);
    transformed.r[29]=_mm_cvtsi32_si128(stack);
    transformed.r[31]=_mm_cvtsi32_si128(returnPc);
    check(runCollisionGuest(runtime,ram,transformed,0x10c908u,returnPc,"bedroom rotated sweep",yields),
          "bedroom rotated sweep returns");
    check(getRegU32(&transformed,2)==1u && collisionNotifications>0u &&
          std::fabs(collisionFirstAcceptedT-0.5f)<0.00001f,
          "bedroom rotated sweep preserves the local ramp hit");
    std::memcpy(worldPoint,ram.data()+output+0x10u,sizeof(worldPoint));
    for(int i=0;i<3;++i) {
        const float expected=rotatedStart[i]+(rotatedEnd[i]-rotatedStart[i])*0.5f;
        check(std::fabs(worldPoint[i]-expected)<0.0001f,
              "bedroom rotated sweep returns the world-space ramp hit point");
    }

    collisionFixtureBlock=largeBlock;
    const CollisionBlockLayout large=buildCollisionFixtureBlock<LargeLeafFixture>(ram,largeBlock);
    loader=R5900Context{};
    loader.pc=0x197450u;
    loader.r[4]=_mm_cvtsi32_si128(instance);
    loader.r[29]=_mm_cvtsi32_si128(stack);
    loader.r[31]=_mm_cvtsi32_si128(returnPc);
    check(runCollisionGuest(runtime,ram,loader,0x197450u,returnPc,"bedroom large-face COL loader",yields),
          "bedroom large-face COL loader returns");
    check(getRegU32(&loader,2)==1u,"bedroom large-face COL loader reports success");
    verifyCollisionRelocation<LargeLeafFixture>(ram,large);
    verifyCollisionFlagCallbacks<LargeLeafFixture>(runtime,ram,large,yields);
    std::memcpy(ram.data()+minimum,LargeLeafFixture::descriptor+0x10u,16u);
    std::memcpy(ram.data()+maximum,LargeLeafFixture::descriptor+0x20u,16u);
    const uint32_t largeCount=runCollisionBroadphase(runtime,ram,large.descriptor,minimum,yields);
    check(largeCount==LargeLeafFixture::faceCount,"bedroom large-face leaf returns all candidates");
    for(uint32_t i=0;i<largeCount;++i) {
        check(readRam16(ram,0x411268u+i*2u)==i,"bedroom large-face leaf preserves index order");
    }

    const uint32_t largeDescriptor=large.descriptor;
    std::memcpy(ram.data()+query+8u,&largeDescriptor,sizeof(largeDescriptor));
    std::memcpy(ram.data()+query+0x10u,zeroTranslation,sizeof(zeroTranslation));
    std::memcpy(ram.data()+query+0x20u,identity,sizeof(identity));
    std::memcpy(ram.data()+query+0x60u,identity,sizeof(identity));
    float largeMinimum[4]{},largeMaximum[4]{};
    std::memcpy(largeMinimum,LargeLeafFixture::descriptor+0x10u,sizeof(largeMinimum));
    std::memcpy(largeMaximum,LargeLeafFixture::descriptor+0x20u,sizeof(largeMaximum));
    float largeCentroid[4]{};
    for(uint32_t vertex=0;vertex<3u;++vertex) {
        float position[4]{};
        std::memcpy(position,LargeLeafFixture::vertices+vertex*16u,sizeof(position));
        for(int i=0;i<3;++i) largeCentroid[i]+=position[i]/3.0f;
    }
    float largeStart[4]={largeCentroid[0],largeMaximum[1]+10.0f,largeCentroid[2],0.0f};
    float largeEnd[4]={largeStart[0],largeMinimum[1]-10.0f,largeStart[2],0.0f};
    float largeDirection[4]{};
    for(int i=0;i<3;++i) largeDirection[i]=largeEnd[i]-largeStart[i];
    std::memcpy(ram.data()+start,largeStart,sizeof(largeStart));
    std::memcpy(ram.data()+end,largeEnd,sizeof(largeEnd));
    collisionNotifications=0;
    collisionFirstAcceptedT=0.0f;
    prepareCollisionAcceptance(ram,query,output,0);
    std::memcpy(ram.data()+0x8500u+0x1cu,&originalFirstCallback,sizeof(originalFirstCallback));
    std::memcpy(ram.data()+0x8500u+0x24u,&originalSecondCallback,sizeof(originalSecondCallback));
    transformed=R5900Context{};
    transformed.pc=0x10c908u;
    transformed.r[4]=_mm_cvtsi32_si128(query);
    transformed.r[5]=_mm_cvtsi32_si128(start);
    transformed.r[7]=_mm_cvtsi32_si128(output);
    transformed.r[29]=_mm_cvtsi32_si128(stack);
    transformed.r[31]=_mm_cvtsi32_si128(returnPc);
    check(runCollisionGuest(runtime,ram,transformed,0x10c908u,returnPc,"bedroom large-face sweep",yields),
          "bedroom large-face sweep returns");
    check(getRegU32(&transformed,2)==1u && collisionNotifications>0u &&
          collisionFirstAcceptedT>0.0f && collisionFirstAcceptedT<1.0f,
          "bedroom large-face sweep preserves a triangle hit");
    check(readRam16(ram,output+0x3cu)==0x2080u,
          "bedroom large-face sweep uses the original face-flag callback");

    const uint32_t noBsp=large.descriptor+0x34u;
    const uint32_t savedRoot=readRam32(ram,noBsp);
    const uint32_t zero=0;
    std::memcpy(ram.data()+noBsp,&zero,sizeof(zero));
    for(uint32_t i=0;i<LargeLeafFixture::faceCount;++i) {
        const uint16_t index=static_cast<uint16_t>(i);
        std::memcpy(ram.data()+0x2f9bb8u+i*2u,&index,sizeof(index));
    }
    R5900Context fallback;
    fallback.pc=0x10e7d8u;
    fallback.r[4]=_mm_cvtsi32_si128(large.descriptor);
    fallback.r[5]=_mm_cvtsi32_si128(minimum);
    fallback.r[6]=_mm_cvtsi32_si128(0x8200u);
    fallback.r[29]=_mm_cvtsi32_si128(stack);
    fallback.r[31]=_mm_cvtsi32_si128(returnPc);
    check(runCollisionGuest(runtime,ram,fallback,0x10e7d8u,returnPc,"bedroom no-BSP fallback",yields),
          "bedroom no-BSP fallback returns");
    check(getRegU32(&fallback,2)==0x2f9bb8u && readRam32(ram,0x8200u)==LargeLeafFixture::faceCount,
          "bedroom no-BSP fallback uses the global candidate pool");
    runtime.releaseCollisionCandidates(&fallback);
    std::memcpy(ram.data()+noBsp,&savedRoot,sizeof(savedRoot));
    std::puts("PASS: real bedroom COL loader, BSP broadphase and VU0 sweep cooperate without losing candidates");
}
#endif
static void testOriginalSyscallLookup(PS2Runtime& runtime,std::vector<uint8_t>& ram) {
 const uint32_t handlers[][2]={
  {0x000000fcu,0x80076440u},{0x000000feu,0x80076440u},
  {0x000000fdu,0x800762a0u},{0x000000ffu,0x800762a0u},
  {0x0000012cu,0x80076488u},{0x00000008u,0x800766c0u},
 };
 std::memcpy(ram.data()+0x76710u,handlers,sizeof(handlers));
 for(const auto& handler:handlers) {
  R5900Context ctx;
  ctx.pc=0x303910u;
  ctx.r[4]=_mm_cvtsi32_si128(handler[0]);
  ctx.r[31]=_mm_cvtsi32_si128(0x2000u);
  entry_303910_0x303948(ram.data(),&ctx,&runtime);
  check(getRegU32(&ctx,2)==handler[1] && ctx.pc==0x2000u,
       "original GetEntryAddress returns the copied handler");
 }
 R5900Context unknown;
 unknown.pc=0x303910u;
 unknown.r[4]=_mm_cvtsi32_si128(0x123u);
 unknown.r[31]=_mm_cvtsi32_si128(0x2000u);
 entry_303910_0x303948(ram.data(),&unknown,&runtime);
 check(getRegU32(&unknown,2)==0u && unknown.pc==0x2000u,
       "original GetEntryAddress returns zero for an unknown syscall");
 std::puts("PASS: original GetEntryAddress resolves all six copied syscall handlers");
}
static void testOriginalCopiedSyscallLookup(PS2Runtime& runtime,std::vector<uint8_t>& ram) {
 const uint32_t handlers[][2]={
  {0x55u,0x80075038u},{0x56u,0x800750c8u},{0x57u,0x80075108u},
  {0x58u,0x80075158u},{0x59u,0x800751a8u},{0x03u,0x80075330u},
 };
 std::memcpy(ram.data()+0x75300u,handlers,sizeof(handlers));
 for(const auto& handler:handlers) {
  R5900Context ctx;
  ctx.pc=0x3040b8u;
  ctx.r[4]=_mm_cvtsi32_si128(handler[0]);
  ctx.r[31]=_mm_cvtsi32_si128(0x2000u);
  entry_3040b8_0x3040f0(ram.data(),&ctx,&runtime);
  check(getRegU32(&ctx,2)==handler[1] && ctx.pc==0x2000u,
       "original copied syscall lookup returns its handler");
 }
 R5900Context unknown;
 unknown.pc=0x3040b8u;
 unknown.r[4]=_mm_cvtsi32_si128(0x5bu);
 unknown.r[31]=_mm_cvtsi32_si128(0x2000u);
 entry_3040b8_0x3040f0(ram.data(),&unknown,&runtime);
 check(getRegU32(&unknown,2)==0u && unknown.pc==0x2000u,
       "original copied syscall lookup returns zero for an unknown syscall");
 std::puts("PASS: original copied syscall lookup resolves all six table entries");
}
static void testOriginalCopiedSyscallDispatch(PS2Runtime& runtime,std::vector<uint8_t>& ram) {
 check(runtime.memory().initialize(ram.size()),"copied-handler dispatch test initialized");
 const auto registerRelocated=[&runtime](uint32_t sourceBegin,uint32_t sourceEnd,
                                         uint32_t destination,PS2Runtime::RecompiledFunction function) {
  runtime.registerFunctionRange(sourceBegin,sourceEnd,function);
  runtime.registerFunctionRange(destination,destination+sourceEnd-sourceBegin,function);
  runtime.registerFunctionRange(destination|0x80000000u,(destination|0x80000000u)+sourceEnd-sourceBegin,function);
  runtime.registerFunction(destination,function);
  runtime.registerFunction(destination|0x80000000u,function);
 };
 registerRelocated(0x3040b8u,0x3040f0u,0x75000u,&entry_3040b8_0x3040f0);
 registerRelocated(0x3040f0u,0x304180u,0x75038u,&FUN_003040f0_0x3040f0);
 registerRelocated(0x304180u,0x3041c0u,0x750c8u,&FUN_00304180_0x304180);
 registerRelocated(0x3041c0u,0x304210u,0x75108u,&FUN_003041c0_0x3041c0);
 registerRelocated(0x304210u,0x304260u,0x75158u,&FUN_00304210_0x304210);
 registerRelocated(0x304260u,0x304390u,0x751a8u,&FUN_00304260_0x304260);
 const uint32_t handlers[][2]={
  {0x80075038u,0x3040f0u},{0x800750c8u,0x304180u},{0x80075108u,0x3041c0u},
  {0x75158u,0x304210u},{0x800751a8u,0x304260u},{0x80075010u,0x3040c8u},
 };
 for(const auto& handler:handlers) {
  check(runtime.hasFunction(handler[0]) && runtime.hasFunction(handler[1]),
       "copied handler and source alias resolve");
 }
 const uint32_t resumeHandler[][2]={{0x55u,0x80075010u}};
 std::memcpy(ram.data()+0x75300u,resumeHandler,sizeof(resumeHandler));
 R5900Context lookupResume;
 lookupResume.pc=0x3040c8u;
 lookupResume.r[3]=_mm_cvtsi32_si128(0x80075300u);
 lookupResume.r[4]=_mm_cvtsi32_si128(0x55u);
 lookupResume.r[5]=_mm_cvtsi32_si128(0u);
 lookupResume.r[31]=_mm_cvtsi32_si128(0x2000u);
 check(runtime.dispatchGuestBranch(ram.data(),&lookupResume,0x3040c8u,0x3040c8u,0x2000u,
                                  PS2Runtime::GuestBranchKind::DirectCall,"copied-lookup-resume"),
       "copied lookup resumes at its internal loop entry");
 check(getRegU32(&lookupResume,2)==0x80075010u && lookupResume.pc==0x2000u,
       "copied lookup internal entry maps to 0x80075010");
 struct DispatchSample { uint32_t target; int argumentRegister; uint32_t argument; uint32_t result; };
 const DispatchSample samples[]={
  {0x80075038u,5,0xff000000u,0xffffffffu},{0x800750c8u,4,0x30u,0xffffffffu},
  {0x80075108u,4,0x30u,0xffffffffu},{0x75158u,4,0u,0xffffffffu},{0x800751a8u,4,1u,0xffffffffu},
 };
 for(const auto& sample:samples) {
  R5900Context context;
  context.pc=sample.target;
  context.r[sample.argumentRegister]=_mm_cvtsi32_si128(sample.argument);
  context.r[29]=_mm_cvtsi32_si128(0x10000u);
  context.r[31]=_mm_cvtsi32_si128(0x2000u);
  const bool completed=runtime.dispatchGuestBranch(ram.data(),&context,sample.target,0x900u,0x2000u,
                                                  PS2Runtime::GuestBranchKind::DirectCall,"copied-handler-dispatch");
  if(!completed) std::fprintf(stderr,"copied handler target=0x%x did not complete; pc=0x%x\n",sample.target,context.pc);
  check(completed,"copied handler dispatches through its registered alias");
  if(getRegU32(&context,2)!=sample.result || context.pc!=0x2000u) {
   std::fprintf(stderr,"copied handler target=0x%x expected=0x%x actual=0x%x pc=0x%x\n",
                sample.target,sample.result,getRegU32(&context,2),context.pc);
  }
  check(getRegU32(&context,2)==sample.result && context.pc==0x2000u,
       "copied handler returns its original result");
 }
 R5900Context nested;
 nested.pc=0x800751a8u;
 nested.r[4]=_mm_cvtsi32_si128(0x70000000u);
 nested.r[29]=_mm_cvtsi32_si128(0x10000u);
 nested.r[31]=_mm_cvtsi32_si128(0x2000u);
 check(runtime.dispatchGuestBranch(ram.data(),&nested,0x800751a8u,0x900u,0x2000u,
                                  PS2Runtime::GuestBranchKind::DirectCall,"copied-handler-nested-call"),
       "copied TLB routine completes its nested 0x75158 call");
 check(getRegU32(&nested,2)==0u && nested.pc==0x2000u,
       "copied TLB routine resumes after the nested 0x3042ac continuation");
 std::puts("PASS: copied syscall handlers dispatch physical/KSEG0 aliases and resume internal entries");
}
static void testOriginalExceptionReturnEntry(PS2Runtime& runtime,std::vector<uint8_t>& ram) {
 const uint32_t savedRa=0x11223344u;
 const uint32_t savedSp=0x55667788u;
 std::memcpy(ram.data()+0x76c40u,&savedRa,sizeof(savedRa));
 std::memcpy(ram.data()+0x76c50u,&savedSp,sizeof(savedSp));
 R5900Context ctx;
 ctx.pc=0x303fc0u;
 ctx.cop0_epc=0x2000u;
 ctx.r[26]=_mm_cvtsi32_si128(0x12u);
 FUN_00303f90_0x303f90(ram.data(),&ctx,&runtime);
 check(ctx.pc==0x2000u,
       "original exception-return internal entry resumes EPC");
 check(ctx.cop0_status==0x10u,
       "original exception-return internal entry clears EXL");
 uint32_t stored=0;
 std::memcpy(&stored,ram.data()+0x76c40u,sizeof(stored));
 check(stored==savedRa,"internal exception-return entry does not overwrite saved RA");
 std::memcpy(&stored,ram.data()+0x76c50u,sizeof(stored));
 check(stored==savedSp,"internal exception-return entry does not overwrite saved SP");
 std::puts("PASS: original exception-return internal entry skips the copied prologue");
}
#endif
static unsigned gsInterrupts=0;
static void signalMasked(uint8_t*,R5900Context* ctx,PS2Runtime* runtime) {
 runtime->memory().gs().imr=0x1f00u;
 runtime->memory().gs().csr.fetch_or(1u);
 ctx->pc=0x100cu;
}
static void unmaskGs(uint8_t*,R5900Context* ctx,PS2Runtime* runtime) {
 check(gsInterrupts==0,"masked GS signal is not delivered");
 runtime->memory().gs().imr &= ~0x100ull;
 ctx->pc=0x1010u;
}
static void acknowledgeGs(uint8_t*,R5900Context* ctx,PS2Runtime* runtime) {
 ++gsInterrupts;
 runtime->memory().gs().csr.fetch_and(~1ull);
 ctx->pc=getRegU32(ctx,31);
}
static void checkGsDelivery(uint8_t*,R5900Context*,PS2Runtime* runtime) {
 check(gsInterrupts==1,"unmasked GS signal delivered once before main resumes");
 runtime->requestStop();
}
static unsigned recursiveCalls=0;
static void recursiveGuest(uint8_t* ram,R5900Context* ctx,PS2Runtime* runtime) {
 ++recursiveCalls;
 (void)runtime->dispatchGuestBranch(ram,ctx,0x1018u,0x1018u,0x1020u,PS2Runtime::GuestBranchKind::DirectCall,"recursive-test");
}
#if defined(DISNEY_TEST_ORIGINAL_AOT)
// O mesmo UNPACK com MASK ligado e STMASK zerado tem o mesmo significado e sempre usa o caminho
// generico: serve de referencia byte a byte e de base de tempo para o caminho rapido com salto.
static void testVif1SkippingUnpackMatchesGeneralPath() {
 PS2Memory memory;
 check(memory.initialize(),"skipping-UNPACK test initialized");
 uint8_t* vu=memory.getVU1Data();
 const struct { const char* name; uint32_t opcode, stmod, bytes; } formats[]={
  {"V3-32",0x68u,0u,12u},{"V2-16",0x65u,0u,4u},{"V4-8",0x6Eu,0u,4u},{"V4-16 row",0x6Du,1u,8u},{"V4-32",0x6Cu,0u,16u},
 };
 const uint32_t cycles[][2]={{4u,1u},{3u,1u},{4u,2u},{1u,1u}};
 for(const auto& f:formats) for(const auto& c:cycles) {
  const uint32_t num=200u;
  auto packet=[&](bool masked) {
   std::vector<uint32_t> words={0x01000000u|(c[1]<<8)|c[0],0x20000000u,0u,0x30000000u,100u,200u,300u,400u,
                                0x05000000u|f.stmod,((f.opcode|(masked?0x10u:0u))<<24)|(num<<16)|0x3F0u};
   const size_t head=words.size();
   words.resize(head+(num*f.bytes+3u)/4u);
   for(size_t i=head;i<words.size();++i) words[i]=static_cast<uint32_t>(i)*0x9E3779B9u;
   return words;
  };
  std::vector<uint8_t> result[2];
  double nanos[2]={0.0,0.0};
  for(int masked=0;masked<2;++masked) {
   const auto words=packet(masked!=0);
   const auto* data=reinterpret_cast<const uint8_t*>(words.data());
   const uint32_t size=static_cast<uint32_t>(words.size()*4u);
   std::memset(vu,0xA5,PS2_VU1_DATA_SIZE);
   memory.processVIF1Data(data,size);
   result[masked].assign(vu,vu+PS2_VU1_DATA_SIZE);
   const auto start=std::chrono::steady_clock::now();
   for(int i=0;i<2000;++i) memory.processVIF1Data(data,size);
   nanos[masked]=std::chrono::duration<double,std::nano>(std::chrono::steady_clock::now()-start).count()/(2000.0*num);
  }
  check(result[0]==result[1],"fast skipping UNPACK matches the general path");
  std::printf("[vif1-unpack] %s cl=%u wl=%u fast=%.2f ns/vector general=%.2f ns/vector\n",f.name,c[0],c[1],nanos[0],nanos[1]);
 }
 std::puts("PASS: VIF1 skipping UNPACK fast path matches the general path");
}
static void testFpuConvertToWordTruncates() {
 // 7.55 e o indice z de celula que, arredondado para 8, escondia a rampa da grade de colisao.
 const struct { float in; int32_t out; } cases[] = {
  {7.55f, 7}, {7.5f, 7}, {-7.55f, -7}, {0.999f, 0}, {-0.999f, 0},
  {2147483520.0f, 2147483520}, {2147483648.0f, INT32_MAX}, {-2147483648.0f, INT32_MIN},
  {-4.0e9f, INT32_MIN}, {std::numeric_limits<float>::infinity(), INT32_MAX},
 };
 for (const auto& c : cases) {
  const int32_t got = FPU_CVT_W_S(c.in);
  if (got != c.out) {
   std::printf("FAIL: cvt.w.s(%.9g) = %d, expected %d\n", c.in, got, c.out);
   std::exit(1);
  }
 }
 std::puts("PASS: EE cvt.w.s truncates toward zero and saturates by sign");
 const float denormal = std::numeric_limits<float>::denorm_min();
 const float inf = std::numeric_limits<float>::infinity();
 const float nan = std::numeric_limits<float>::quiet_NaN();
 if (!FPU_C_EQ_S(denormal, 0.0f) || FPU_C_LT_S(0.0f, denormal) || !FPU_C_LE_S(denormal, -0.0f) ||
     !FPU_C_EQ_S(inf, std::numeric_limits<float>::max()) || !FPU_C_EQ_S(nan, nan) || !FPU_C_LT_S(1.0f, 2.0f)) {
  std::puts("FAIL: EE c.cond.s compare semantics");
  std::exit(1);
 }
 std::puts("PASS: EE c.cond.s treats denormals as zero and has no infinities or NaNs");
}
static void testInvalidDmaAddresses() {
 PS2Memory memory;
 check(memory.initialize(),"invalid-DMA test initialized");
 GifArbiter sink([](const uint8_t*,uint32_t){});
 memory.setGifArbiter(&sink);
 memory.write32(0x1000e000u,1u);
 for(const uint32_t channel:{0x10008000u,0x10009000u,0x1000a000u}) {
  const uint32_t expected=(channel-0x10008000u)/0x1000u;
  memory.write32(channel+0x10u,0x10000000u);
  memory.write32(channel+0x20u,1u);
  memory.write32(channel,0x101u);
  check(memory.consumeCompletedDmacCauses().empty(),"invalid direct DMA source does not complete");
  check(memory.read32(channel+0x20u)==1u,"invalid direct DMA preserves QWC");
  check((memory.read32(0x1000e010u)&(1u<<expected))==0u,"invalid direct DMA does not raise D_STAT");

  memory.write32(channel+0x20u,0u);
  memory.write32(channel+0x30u,0x10000000u);
  memory.write32(channel,0x105u);
  check(memory.consumeCompletedDmacCauses().empty(),"invalid chain tag does not complete");
  check((memory.read32(0x1000e010u)&(1u<<expected))==0u,"invalid chain tag does not raise D_STAT");

  memory.write32(0x2000u,1u);
  memory.write32(0x2004u,0x10000000u);
  memory.write32(channel+0x30u,0x2000u);
  memory.write32(channel,0x105u);
  check(memory.consumeCompletedDmacCauses().empty(),"invalid chain payload does not complete");
  check((memory.read32(0x1000e010u)&(1u<<expected))==0u,"invalid chain payload does not raise D_STAT");

  memory.write32(0x2000u,0x70000000u);
  memory.write32(channel+0x30u,0x2000u);
  memory.write32(channel,0x105u);
  const auto causes=memory.consumeCompletedDmacCauses();
  check(causes.size()==1u && causes.front()==expected,"zero-payload END chain still completes");
  check((memory.read32(0x1000e010u)&(1u<<expected))!=0u,"valid END chain raises D_STAT");

  // 5000 tags CNT vazios seguidos de END: mais longo que o antigo limite de 4096.
  for(uint32_t i=0u;i<5000u;++i) { memory.write32(0x100000u+i*16u,0x10000000u); memory.write32(0x100004u+i*16u,0u); }
  memory.write32(0x100000u+5000u*16u,0x70000000u);
  memory.write32(channel+0x30u,0x100000u);
  memory.write32(channel,0x105u);
  const auto longCauses=memory.consumeCompletedDmacCauses();
  check(longCauses.size()==1u && longCauses.front()==expected,"chain longer than 4096 tags completes");
 }
 std::puts("PASS: invalid GIF/VIF DMA addresses suppress completion while empty END chains complete");
}
#endif
#include "test_native_vblank.inl"
#include "test_irq_atomic.inl"
#include "test_vu0_flags.inl"
#if defined(DISNEY_TEST_ORIGINAL_AOT)
#include "test_quad_align.inl"
#include "test_vif_parity.inl"
#include "test_ee_interpreter.inl"
#endif
static void appendBe16(std::vector<uint8_t>& data,uint16_t value) {
 data.push_back(static_cast<uint8_t>(value>>8u)); data.push_back(static_cast<uint8_t>(value));
}
static void appendPesTimestamp(std::vector<uint8_t>& data,uint32_t value) {
 data.push_back(static_cast<uint8_t>(0x21u|((value>>30u)&7u)<<1u));
 data.push_back(static_cast<uint8_t>(value>>22u));
 data.push_back(static_cast<uint8_t>(0x01u|((value>>15u)&0x7fu)<<1u));
 data.push_back(static_cast<uint8_t>(value>>7u));
 data.push_back(static_cast<uint8_t>(0x01u|(value&0x7fu)<<1u));
}
static void appendPesPacket(std::vector<uint8_t>& pss,uint8_t streamId,const std::vector<uint8_t>& payload) {
 pss.insert(pss.end(),{0x00u,0x00u,0x01u,streamId});
 appendBe16(pss,static_cast<uint16_t>(payload.size()));
 pss.insert(pss.end(),payload.begin(),payload.end());
}
static std::vector<uint8_t> pssPtsHeader(uint32_t pts) {
 std::vector<uint8_t> payload={0x83u,0x80u,0x0Au};
 appendPesTimestamp(payload,pts);
 payload.insert(payload.end(),5u,0xffu);
 return payload;
}
static void testMpegPssParsing() {
 std::vector<uint8_t> video={0x83u,0xc0u,0x0du};
 appendPesTimestamp(video,3830u); appendPesTimestamp(video,3003u);
 video.insert(video.end(),3u,0xffu);
 video.insert(video.end(),{0x00u,0x00u,0x01u,0xb3u});
 std::vector<uint8_t> packet={0x00u,0x00u,0x01u,0xe0u};
 appendBe16(packet,static_cast<uint16_t>(video.size())); packet.insert(packet.end(),video.begin(),video.end());
 auto layout=ps2_stubs::inspectMpegPesHeaderForTesting(packet.data(),packet.size(),0xe0u);
 check(layout.payloadOffset==22u,"PSS PTS+DTS video payload starts after the real optional fields");
 check(layout.pts90k==3830 && layout.dts90k==3003,"PSS video timestamps use PES-relative offsets 3 and 8");

 std::vector<uint8_t> privatePayload=pssPtsHeader(3830u);
 privatePayload.insert(privatePayload.end(),{0xffu,0xa0u,0x00u,0x00u});
 packet={0x00u,0x00u,0x01u,0xbdu};
 appendBe16(packet,static_cast<uint16_t>(privatePayload.size())); packet.insert(packet.end(),privatePayload.begin(),privatePayload.end());
 layout=ps2_stubs::inspectMpegPesHeaderForTesting(packet.data(),packet.size(),0xbdu);
 check(layout.payloadOffset==19u,"PSS private callback retains the four-byte prefix expected by the guest");
 check(layout.pts90k==3830,"PSS private audio timestamp uses PES-relative offset 3");

 constexpr uint32_t blockSize=0x200u;
 std::vector<uint8_t> pcm(blockSize*4u);
 for(uint32_t i=0u;i<blockSize;i+=2u) {
  const int16_t left=static_cast<int16_t>(1000u+i/2u);
  const int16_t right=static_cast<int16_t>(-1000-static_cast<int32_t>(i/2u));
  pcm[i]=static_cast<uint8_t>(left); pcm[i+1u]=static_cast<uint8_t>(left>>8u);
  pcm[blockSize+i]=static_cast<uint8_t>(right); pcm[blockSize+i+1u]=static_cast<uint8_t>(right>>8u);
  const int16_t nextLeft=static_cast<int16_t>(2000u+i/2u);
  const int16_t nextRight=static_cast<int16_t>(-2000-static_cast<int32_t>(i/2u));
  pcm[blockSize*2u+i]=static_cast<uint8_t>(nextLeft); pcm[blockSize*2u+i+1u]=static_cast<uint8_t>(nextLeft>>8u);
  pcm[blockSize*2u+blockSize+i]=static_cast<uint8_t>(nextRight); pcm[blockSize*2u+blockSize+i+1u]=static_cast<uint8_t>(nextRight>>8u);
 }
 std::vector<uint8_t> first=pssPtsHeader(3830u);
 first.insert(first.end(),{0xffu,0xa0u,0x00u,0x00u,'S','S','h','d'});
 first.insert(first.end(),{
  0x18u,0x00u,0x00u,0x00u,0x01u,0x00u,0x00u,0x00u,
  0x80u,0xbbu,0x00u,0x00u,0x02u,0x00u,0x00u,0x00u,
  0x00u,0x02u,0x00u,0x00u,0xffu,0xffu,0xffu,0xffu,
  0xffu,0xffu,0xffu,0xffu});
 first.insert(first.end(),{'S','S','b','d'});
 first.insert(first.end(),{0x00u,0xd8u,0x1du,0x00u});
 first.insert(first.end(),pcm.begin(),pcm.begin()+blockSize+blockSize/2u);
 std::vector<uint8_t> second=pssPtsHeader(6833u);
 second.insert(second.end(),{0xffu,0xa0u,0x00u,0x00u});
 second.insert(second.end(),pcm.begin()+blockSize+blockSize/2u,pcm.end());
 std::vector<uint8_t> pss={0x00u,0x00u,0x01u,0xbau};
 pss.insert(pss.end(),10u,0x00u); pss.push_back(0x00u); pss.insert(pss.end(),3u,0x00u);
 appendPesPacket(pss,0xbdu,first); appendPesPacket(pss,0xbdu,second); pss.insert(pss.end(),{0x00u,0x00u,0x01u,0xb9u});
 ps2_stubs::MpegPssAudioForTesting audio;
 check(ps2_stubs::decodeMpegPssAudioForTesting(pss.data(),pss.size(),audio),"PSS SS2 PCM decoder accepts real LE32 fields and an SSbd body spanning packets");
 check(audio.sampleRate==48000u && audio.channels==2u,"PSS SShd selects 48 kHz stereo");
 check(audio.pcm.size()==blockSize*2u,"PSS planar partial blocks produce two complete stereo blocks");
 for(uint32_t frame=0u;frame<blockSize/2u;++frame) {
  const int16_t left=static_cast<int16_t>(1000u+frame);
  const int16_t right=static_cast<int16_t>(-1000-static_cast<int32_t>(frame));
  check(audio.pcm[frame*2u]==left && audio.pcm[frame*2u+1u]==right,"PSS first block is deinterleaved little-endian PCM");
  const int16_t nextLeft=static_cast<int16_t>(2000u+frame);
  const int16_t nextRight=static_cast<int16_t>(-2000-static_cast<int32_t>(frame));
  check(audio.pcm[blockSize+frame*2u]==nextLeft && audio.pcm[blockSize+frame*2u+1u]==nextRight,"PSS headerless packet completes and appends planar PCM");
 }
 std::puts("PASS: PSS PES timestamps, private prefix and packet-spanning planar PCM");
}
static void testMpegFrameLayout() {
 constexpr uint32_t width=32u,height=32u,destAddr=0x1000u;
 std::vector<uint8_t> rgba(width*height*4u);
 for(uint32_t y=0u;y<height;++y) {
  for(uint32_t x=0u;x<width;++x) {
   const size_t src=(static_cast<size_t>(y)*width+x)*4u;
   rgba[src+0u]=static_cast<uint8_t>(x);
   rgba[src+1u]=static_cast<uint8_t>(y);
   rgba[src+2u]=static_cast<uint8_t>(x^y);
   rgba[src+3u]=0u;
  }
 }
 std::vector<uint8_t> rdram(destAddr+width*height*4u,0x5au);
 check(ps2_stubs::writeMpegRgbaFrameForTesting(rdram,destAddr,width,height,rgba),
       "MPEG RGBA frame writer accepts a complete source frame");
 for(uint32_t y=0u;y<height;++y) {
  for(uint32_t x=0u;x<width;++x) {
   const uint32_t block=(x/16u)*2u+y/16u;
   const size_t dst=destAddr+block*16u*16u*4u+(y%16u)*16u*4u+(x%16u)*4u;
   const size_t src=(static_cast<size_t>(y)*width+x)*4u;
   check(rdram[dst+0u]==rgba[src+0u] && rdram[dst+1u]==rgba[src+1u] &&
         rdram[dst+2u]==rgba[src+2u] && rdram[dst+3u]==0x80u,
         "MPEG guest image stores column-major 16x16 RGBA macroblocks");
  }
 }
 std::vector<uint8_t> partial(17u*19u*4u,0u);
 rdram.assign(rdram.size(),0x5au);
 check(ps2_stubs::writeMpegRgbaFrameForTesting(rdram,destAddr,17,19,partial),
       "MPEG RGBA frame writer pads partial macroblocks");
 const size_t padding=destAddr+3u*16u*16u*4u+15u*16u*4u+15u*4u;
 check(rdram[padding+0u]==0u && rdram[padding+1u]==0u &&
       rdram[padding+2u]==0u && rdram[padding+3u]==0x80u,
       "MPEG macroblock padding is opaque black");
 std::puts("PASS: MPEG guest frames use column-major 16x16 macroblocks with row-major RGBA pixels");
}
static void testRuntimeStubFailures(PS2Runtime& runtime,std::vector<uint8_t>& ram) {
 R5900Context ctx;
 ram[0]=0xa5u;
 ctx.r[4]=_mm_cvtsi32_si128(0);
 ps2_syscalls::GetOsdConfigParam(ram.data(),&ctx,&runtime);
 check(getRegU32(&ctx,2)==0xffffffffu && ram[0]==0xa5u,"null OSD pointer is rejected without writing RDRAM");
 const uint32_t edgeAddr=PS2_RAM_SIZE-1u;
 ram[edgeAddr]=0x5au;
 ctx.r[4]=_mm_cvtsi32_si128(edgeAddr);
 ps2_syscalls::GetOsdConfigParam(ram.data(),&ctx,&runtime);
 check(getRegU32(&ctx,2)==0xffffffffu && ram[edgeAddr]==0x5au,"truncated OSD word is rejected");
 ctx.r[4]=_mm_cvtsi32_si128(edgeAddr);
 ps2_syscalls::SetOsdConfigParam(ram.data(),&ctx,&runtime);
 check(getRegU32(&ctx,2)==0xffffffffu,"truncated OSD input is rejected");
 ctx.r[4]=_mm_cvtsi32_si128(0x2000);
 ps2_syscalls::SetOsdConfigParam(ram.data(),&ctx,&runtime);
 check(getRegU32(&ctx,2)==0u,"valid OSD pointer is accepted");
 ps2_syscalls::GetOsdConfigParam(ram.data(),&ctx,&runtime);
 check(getRegU32(&ctx,2)==0u,"valid OSD read is accepted");

 ctx.r[2]=_mm_cvtsi32_si128(0x12345678);
 ctx.r[4]=_mm_cvtsi32_si128(0x7ffffff0);
 ctx.r[5]=_mm_cvtsi32_si128(0);
 ps2_syscalls::Deci2Call(ram.data(),&ctx,&runtime);
 check(getRegU32(&ctx,2)==0xffffffffu,"unavailable Deci2Call returns an explicit error");

 ctx.r[4]=_mm_cvtsi32_si128(PS2_RAM_SIZE-8u);
 ctx.r[5]=_mm_cvtsi32_si128(1);
 ps2_stubs::sceSifSetDma(ram.data(),&ctx,&runtime);
 check(getRegU32(&ctx,2)==0u,"truncated SIF DMA descriptor is rejected");
 ps2_stubs::sceSifSetDChain(ram.data(),&ctx,&runtime);
 check(getRegU32(&ctx,2)==0xffffffffu,"unsupported SIF DChain returns an explicit error");
 std::puts("PASS: runtime stubs reject invalid state and unsupported operations");
}

#if defined(DISNEY_TEST_ORIGINAL_AOT)
static void setTraceEnvironment(const char* key,const char* value) {
#if defined(_WIN32)
 _putenv_s(key,value);
#else
 setenv(key,value,1);
#endif
}
static std::string collisionTraceSelfTestDir() {
 // Pasta dentro da arvore de build, nunca na raiz do repositorio: o diretorio e criado do
 // zero a cada execucao e removido no final, e assim nao depende de %TEMP% nem da CWD.
 return (std::filesystem::current_path()/"build"/"collision-trace-selftest").string();
}
static void testCollisionTraceRecording() {
 const std::string root=collisionTraceSelfTestDir();
 std::error_code cleanup;
 std::filesystem::remove_all(std::filesystem::path(root),cleanup);
 check(Ps2CollisionTrace::aliasRequested("1")&&
       !Ps2CollisionTrace::aliasRequested("0")&&
       !Ps2CollisionTrace::aliasRequested("")&&
       !Ps2CollisionTrace::aliasRequested(nullptr),
       "collision trace alias only accepts a non-zero value");
 std::string failed;
 const std::string deep=root+"/levels/recorded";
 const bool created=Ps2CollisionTrace::ensureOutputDirectory(deep,failed);
 if(!created) std::fprintf(stderr,"mkdir failure: %s\n",failed.c_str());
 check(created,"collision trace creates every missing output level");
 check(std::filesystem::exists(std::filesystem::path(deep)),"collision trace output level exists on disk");
 check(Ps2CollisionTrace::ensureOutputDirectory(deep,failed),"collision trace output directory is idempotent");
 check(Ps2CollisionTrace::traceRequested(),"collision trace gate is enabled by the self-test alias");
 Ps2CollisionTrace::flush();
 const uint64_t recorded=Ps2CollisionTrace::eventStream().rows;
 if(recorded==0u) std::fprintf(stderr,"csv path: %s\n",Ps2CollisionTrace::outputPath().c_str());
 check(recorded>0u,"collision events are recorded without opening the game");
 check(Ps2CollisionTrace::outputPath().rfind(root,0)==0,"collision trace writes into the requested directory");
 std::FILE* csv=std::fopen(Ps2CollisionTrace::outputPath().c_str(),"rb");
 check(csv!=nullptr,"collision trace CSV is readable");
 std::string text;
 char line[4096];
 while(std::fgets(line,sizeof(line),csv)) text+=line;
 std::fclose(csv);
 for(const char* stage:{"loader_block","loader_descriptor","broadphase_candidates",
                        "sweep_candidates","narrowphase_mask","narrowphase_return"}) {
  if(text.find(stage)==std::string::npos) std::fprintf(stderr,"missing stage: %s\n",stage);
  check(text.find(stage)!=std::string::npos,"collision trace records every bedroom pipeline stage");
 }
 check(text.find("0x00411268")!=std::string::npos,
       "recorded rows carry the bedroom fixture candidate pool");
 check(text.find("0x0010e824")!=std::string::npos,
       "recorded rows carry the patched entry body pc");
 std::printf("[collision-trace] rows=%llu csv=%s\n",static_cast<unsigned long long>(recorded),
             Ps2CollisionTrace::outputPath().c_str());
 Ps2CollisionTrace::closeStream();
 std::filesystem::remove_all(std::filesystem::path(root),cleanup);
 check(!cleanup,("collision trace self-test output is removed: "+cleanup.message()).c_str());
 std::puts("PASS: bedroom collision pairs reach the trace CSV through the alias and nested output directory");
}
#endif

int main() {
#if defined(DISNEY_TEST_ORIGINAL_AOT)
 setTraceEnvironment("DISNEY_COLLISION_TRACE","1");
 const std::string collisionTraceDir=collisionTraceSelfTestDir();
 setTraceEnvironment("DISNEY_EXPERIMENT_OUT",collisionTraceDir.c_str());
 std::error_code staleTrace;
 std::filesystem::remove_all(std::filesystem::path(collisionTraceDir),staleTrace);
#endif
 testMpegPssParsing();
 testMpegFrameLayout();
 PS2Runtime runtime; R5900Context context;
#if defined(DISNEY_TEST_ORIGINAL_AOT)
 check(runtime.missingFunctionPolicy()==PS2Runtime::MissingFunctionPolicy::Stop,"missing EE functions stop by default");
#endif
 const uint32_t callbackTop=runtime.reserveAsyncCallbackStack(0x4000,16);
 const uint32_t secondTop=runtime.reserveAsyncCallbackStack(0x4000,16);
 check(callbackTop>=0xc4000u && callbackTop<0x100000u,"callback excludes game heaps and main stack");
 check(secondTop!=0 && secondTop+0x4000u<=callbackTop,"callback stacks do not overlap");
 runtime.registerFunction(0x1000,&yieldAtEntry); runtime.registerFunction(0x1004,&returnNormally);
 context.r[31]=_mm_cvtsi32_si128(0x2000);
 bool completed=runtime.dispatchGuestBranch(nullptr,&context,0x1000,0x900,0x2000,PS2Runtime::GuestBranchKind::DirectCall,"regression-yield");
 check(visited,"callee executed"); check(!completed,"yield is not a completed call"); check(context.pc==0x1000,"yield preserves guest PC");
 visited=false;
 completed=runtime.dispatchGuestBranch(nullptr,&context,0x1004,0x900,0x2000,PS2Runtime::GuestBranchKind::DirectCall,"regression-return");
 check(visited && completed && context.pc==0x2000,"normal return resumes caller");
 std::puts("PASS: cooperative yield and normal return remain distinct");
 runtime.registerFunction(0x76000u,&sparseHandler);
 runtime.registerFunction(0x80076000u,&sparseHandler);
 check(runtime.hasFunction(0x76000u) && runtime.hasFunction(0x80076000u),"sparse registrations are visible outside the dense table");
 context.pc=0x900u;
 const bool sparseCompleted=runtime.dispatchGuestBranch(nullptr,&context,0x80076000u,0x900u,0x2000u,PS2Runtime::GuestBranchKind::DirectCall,"sparse-regression");
 check(sparseCompleted && context.pc==0x2000u,"sparse function dispatches and returns normally");
 runtime.registerFunctionRange(0x303910u,0x303948u,&sparseHandler);
 check(runtime.hasFunction(0x303920u),"sparse ranges expose internal resume points");
 context.pc=0x303920u;
 const bool resumeCompleted=runtime.dispatchGuestBranch(nullptr,&context,0x303920u,0x303920u,0x2000u,PS2Runtime::GuestBranchKind::DirectCall,"sparse-resume");
 check(resumeCompleted && context.pc==0x2000u,"sparse ranges dispatch cooperative resume points");
 runtime.registerFunctionRange(0x76680u,0x766ccu,&returnNormally);
 runtime.registerFunction(0x766c0u,&sparseHandler);
 runtime.registerFunction(0x800766c0u,&sparseHandler);
 check(runtime.lookupFunction(0x766c0u)==&sparseHandler &&
       runtime.lookupFunction(0x800766c0u)==&sparseHandler,
       "exact relocated internal entries override their containing ranges");
 std::puts("PASS: relocated handlers and internal resume points resolve outside the dense AOT table");
 runtime.registerFunction(0x1018u,&recursiveGuest);
 const bool recursiveCompleted=runtime.dispatchGuestBranch(nullptr,&context,0x1018u,0x900u,0x1020u,PS2Runtime::GuestBranchKind::DirectCall,"depth-test");
 check(!recursiveCompleted && context.pc==0x1018u,"native depth limit preserves guest target");
 check(recursiveCalls>0u && recursiveCalls<=64u,"native calls have bounded depth");
 std::puts("PASS: deep guest calls yield before native stack overflow");
 std::vector<uint8_t> ram(0x2000000u);
 testRuntimeStubFailures(runtime,ram);
 testCollisionCandidateSnapshotRelocation(runtime,ram);
 testSpatialCandidateSnapshot(runtime,ram);
 testCandidateSnapshotCounters(runtime,ram);
#if defined(DISNEY_TEST_ORIGINAL_AOT)
 testOriginalSyscallLookup(runtime,ram);
 testOriginalCopiedSyscallLookup(runtime,ram);
 testOriginalCopiedSyscallDispatch(runtime,ram);
 testOriginalExceptionReturnEntry(runtime,ram);
 testVu0Normalization(runtime,ram);
 testVu0CollisionKernel(runtime,ram);
 testVu0BudgetSlices(runtime,ram);
 testNativeOccluderMatchesVu0(runtime,ram);
 testVu0CollisionCandidateLoop(runtime,ram);
 testBedroomCollisionPipeline(runtime,ram);
 testCollisionTraceRecording();
#endif
 R5900Context initial;
 initial.pc=0x1008u;
 runtime.registerFunction(0x1008u,&signalMasked);
 runtime.registerFunction(0x100cu,&unmaskGs);
 runtime.registerFunction(0x1010u,&checkGsDelivery);
 runtime.registerFunction(0x1014u,&acknowledgeGs);
 runtime.eeScheduler().reset(ram.data(),initial);
 auto& scheduler=runtime.eeScheduler();
 check(scheduler.addIrqHandler(false,32u,0x1014u,false,0u,0u,0u)==-1,"invalid INTC cause is rejected");
 check(scheduler.addIrqHandler(false,0u,0u,false,0u,0u,0u)==-1,"null INTC handler is rejected");
 check(scheduler.addIrqHandler(false,0u,0x1fffc,false,0u,0u,0u)==-1,"missing INTC handler is rejected");
 const int irqId=scheduler.addIrqHandler(false,0u,0x1014u,false,0u,0u,0u);
 check(irqId>0,"valid INTC handler is registered");
 check(scheduler.removeIrqHandler(false,1u,irqId)==-1,"wrong-cause INTC removal is rejected");
 check(scheduler.setIrqHandlerEnabled(false,irqId+100000,false)==-1,"missing INTC handler update is rejected");
 check(scheduler.setIrqCauseEnabled(false,32u,true)==-1,"invalid INTC mask update is rejected");
 check(scheduler.setIrqHandlerEnabled(false,irqId,false)==0 && scheduler.setIrqHandlerEnabled(false,irqId,true)==0,
       "valid INTC handler updates succeed");
 scheduler.run();
 std::puts("PASS: GS interrupt masking, delivery and acknowledgement");
 testNativeDisplayClock(runtime,ram);
 testInterruptAtomicity(runtime,ram);
 testVu0FlagRegisters();
 testVu0MacroRounding();
#if defined(DISNEY_TEST_ORIGINAL_AOT)
 testFpuConvertToWordTruncates();
 testVif1SkippingUnpackMatchesGeneralPath();
 testInvalidDmaAddresses();
 testVu0DataMemory(runtime,ram);
 testQuadwordForcedAlignment(runtime,ram);
 testVifMpgWrapsMicroMemory(runtime,ram);
 testVif0UnpackWidths(runtime,ram);
 testGifPmodeReachesPrivilegedRegisters(runtime,ram);
 testEeInterpreterGate(runtime,ram);
 testEeInterpreterRunsGuestRamCode(runtime,ram);
 testEeInterpreterConditionalMoves(runtime,ram);
 testEeInterpreterPackedAndVU0Ops(runtime,ram);
 std::puts("PASS: EE fallback interpreter runs guest RAM code and keeps the missing-function gate");
#endif
 auto fatalRuntime=std::make_unique<PS2Runtime>(); R5900Context fatalContext;
 fatalRuntime->setMissingFunctionPolicy(PS2Runtime::MissingFunctionPolicy::Stop);
 fatalContext.r[31]=_mm_cvtsi32_si128(0x2000);
 (void)fatalRuntime->dispatchGuestBranch(nullptr,&fatalContext,0x1038u,0x900u,0x2000u,PS2Runtime::GuestBranchKind::DirectCall,"missing-function-fatal");
 check(fatalRuntime->hadFatalError() && fatalRuntime->isStopRequested(),"fatal missing functions stop and remain distinguishable from normal exits");
 std::puts("PASS: fatal missing functions produce a fatal runtime state");
}





