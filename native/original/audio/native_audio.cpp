// Named PCM mixer. Original event/terrain/script selection stays in original EE AOT.
// Signatures are evidenced by analysis/audio-platform-functions.txt and audio-stream-functions.txt.
#include "ps2_runtime.h"
#include "ps2_runtime_macros.h"
#include "native_audio.h"
#include <raylib.h>
#include <array>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <memory>
#include <mutex>
#include <sstream>
#include <unordered_map>
#include <vector>
#include <set>
#include "../../../src/platform/mod_paths.h"

namespace {
constexpr uint32_t rate=48000, sfxVoices=44, voiceBase=44, musicVoice=46;
struct Sample { std::vector<int16_t> pcm; std::string name; uint32_t sampleRate=0,channels=0; size_t loopStart=0,loopEnd=0; size_t frames()const{return pcm.size()/channels;} };
struct Asset { std::string file; size_t loopStart=0,loopEnd=0; std::shared_ptr<Sample> data; uint32_t id=0; std::string name; };
struct Voice { std::shared_ptr<Sample> sample; double cursor=0,step=1; float left=1,right=1; bool loop=false,paused=false; };
std::mutex mutex;
std::unordered_map<std::string,Asset> assets;
std::unordered_map<uint32_t,std::shared_ptr<Sample>> samples;
std::unordered_map<std::string,std::string> aliases;
std::unordered_map<uint32_t,std::string> streamHashes;
std::array<Voice,47> voices{};
std::set<std::string> missing;
bool catalogLoaded=false,deviceReady=false;
float sfxMaster=1,streamMaster=1,musicMaster=1;
uint32_t nextId=1;
// Substituídos pelo mixer. O total de chamadas por PC responde quais handlers o AOT
// original realmente executou, mesmo depois do cap de linhas de log.
constexpr std::array<uint32_t,20> bridgePcs{0x13e880u,0x13ecd8u,0x13e8c8u,0x13e7c8u,0x13ec18u,
 0x13f000u,0x13f0d8u,0x13e500u,0x11a088u,0x11a220u,0x11a398u,0x11a628u,0x11a728u,0x11a898u,
 0x11a8c8u,0x11aab0u,0x11a168u,0x11a0e8u,0x11a918u,0x11a998u};
std::array<uint64_t,20> bridgeCalls{};
uint64_t starts=0,zeroGainStarts=0,renderCalls=0,renderFramesRequested=0,nonzeroFrames=0,silentRenders=0;
float peakLast=0,peakMax=0;
const bool traceEnabled=std::getenv("DISNEY_AUDIO_TRACE")!=nullptr;
constexpr uint64_t traceLineCap=2000;
uint64_t traceLines=0;
bool summaryPrinted=false;
std::chrono::steady_clock::time_point sessionStart{std::chrono::steady_clock::now()};
size_t bridgeSlot(uint32_t at) {
 for(size_t i=0;i<bridgePcs.size();++i)if(bridgePcs[i]==at)return i;
 return bridgePcs.size();
}
uint32_t floatBits(float f){uint32_t b;std::memcpy(&b,&f,4);return b;}
AudioStream device{};
std::string normalize(std::string s) {
 for(char&c:s){if(c=='\\')c='/';else if(c>='A'&&c<='Z')c+=32;}
 while(!s.empty()&&s.front()=='/')s.erase(s.begin());
 for(const char* ext:{".wav",".vag"})if(s.ends_with(ext))s.resize(s.size()-4);
 return s;
}
uint32_t originalHash(const std::string& name) {
 uint32_t crc=0xffffffff;
 for(unsigned char c:name){if(c>='A'&&c<='Z')c+=32;if(c=='/')c='\\';crc^=c;for(int i=0;i<8;++i)crc=(crc>>1)^((crc&1)?0xedb88320u:0u);}
 return crc;
}
std::string guestString(uint8_t* ram,uint32_t address) {
 address&=0x1ffffffu;if(address<0x1000||address>=0x2000000-512)return {};
 for(size_t i=0;i<512;++i){const auto c=ram[address+i];if(c==0)return std::string(reinterpret_cast<char*>(ram+address),i);if(c<32||c>126)return {};}
 return {};
}
void catalog() {
 if(catalogLoaded)return;
 std::ifstream f("assets/native/audio/catalog.tsv");
 if(!f)return;
 std::string line;
 std::unordered_map<std::string,int> counts;
 while(std::getline(f,line)) {
  std::istringstream in(line);std::string key,file,start,end;
  if(!std::getline(in,key,'\t')||!std::getline(in,file,'\t')||!std::getline(in,start,'\t')||!std::getline(in,end))continue;
  if(file.find("..")!=std::string::npos||file.rfind("assets/native/audio/",0)!=0)continue;
  key=normalize(key);assets[key]={file,std::stoull(start),std::stoull(end),{},0,key};
  const std::string space=key.substr(0,key.find('/')+1),base=key.substr(key.find_last_of('/')+1);
  const auto alias=space+base;++counts[alias];aliases[alias]=key;
 }
 for(const auto&[key,count]:counts)if(count>1)aliases.erase(key);
 // Mod do CJ: mods/disneys-extreme-skate-adventure-cj-skater/vozes/cj_*.wav (PCM 16 bits) viram vozes "stream/pros/cj/<nome>"; o script cj_voice_bail
 // (disc_overlay.cpp) as toca quando o skatista e o CJ.
 // O caminho vem em UTF-16 (a pasta do projeto pode ter acento): getenv devolveria bytes ANSI e u8path lancaria excecao.
 for(const std::string mod:{"cj","dante"})
 if(const char*mods=std::getenv("DISNEY_MODS_ATIVOS");mods&&(","+std::string(mods)+",").find(","+mod+",")!=std::string::npos) try {
  if(const std::filesystem::path dir=mod=="cj"?disneyCjModDir():disneyDanteModDir();!dir.empty()) {
   const auto utf8=[](const std::filesystem::path&p){const auto u=p.generic_u8string();return std::string(u.begin(),u.end());};
   std::error_code ec;int n=0;
   for(const auto&e:std::filesystem::directory_iterator(dir/"vozes",ec)) {
    std::string stem=utf8(e.path().stem());for(char&c:stem)if(c>='A'&&c<='Z')c+=32;
    if(e.path().extension()!=".wav"||stem.rfind(mod+"_",0)!=0)continue;
    const auto key="stream/pros/"+mod+"/"+stem;assets[key]={utf8(e.path()),0,0,{},0,key};++n;
   }
   // Musica da tela de selecao: mods/.../musica/<mod>.wav vira "music/<mod>" (o mod troca a musica do Woody por ela).
   const auto music=dir/"musica"/(mod+".wav");
   if(std::filesystem::is_regular_file(music,ec)){assets["music/"+mod]={utf8(music),0,0,{},0,"music/"+mod};++n;}
   std::fprintf(stderr,"[mod-%s] %d vozes/musicas em %s\n",mod.c_str(),n,utf8(dir).c_str());
  }
 } catch(const std::exception&e){std::fprintf(stderr,"[mod-%s] audio ignorado: %s\n",mod.c_str(),e.what());}
 std::set<uint32_t> ambiguous;
 for(const auto&[key,asset]:assets)if(key.rfind("stream/",0)==0) {
  const uint32_t hash=originalHash(key.substr(key.find_last_of('/')+1));
  if(streamHashes.contains(hash))ambiguous.insert(hash);else streamHashes[hash]=key;
 }
 for(uint32_t hash:ambiguous)streamHashes.erase(hash);
 catalogLoaded=true;
 std::fprintf(stderr,"[native-audio] %zu named PCM resources; exact paths, English USA voices\n",assets.size());
}
Asset* find(std::string space,std::string name,bool report=true) {
 catalog();name=normalize(name);
 for(const auto& prefix:{std::string("sounds/vag/"),std::string("streams/"),std::string("music/")})if(name.rfind(prefix,0)==0)name.erase(0,prefix.size());
 const auto key=space+name;auto it=assets.find(key);
 // The game hashes voice/music basenames. Alias only if the catalogue proves uniqueness.
 if(it==assets.end()&&space!="sfx/") {
  const auto base=space+name.substr(name.find_last_of('/')+1);auto a=aliases.find(base);
  if(a!=aliases.end())it=assets.find(a->second);
 }
 if(it==assets.end()){if(report&&missing.insert(key).second)std::fprintf(stderr,"[native-audio] Resource not mapped: %s\n",key.c_str());return nullptr;}
 return &it->second;
}
uint16_t u16(const uint8_t*p){return uint16_t(p[0])|uint16_t(p[1])<<8;}
uint32_t u32(const uint8_t*p){return uint32_t(u16(p))|uint32_t(u16(p+2))<<16;}
std::shared_ptr<Sample> load(Asset* asset) {
 if(!asset)return {};
 if(asset->data)return asset->data;
 std::ifstream f(std::filesystem::u8path(asset->file),std::ios::binary|std::ios::ate);
 if(!f)return {};
 auto length=f.tellg();if(length<44||length>256*1024*1024)return {};
 std::vector<uint8_t>b(static_cast<size_t>(length));f.seekg(0);if(!f.read(reinterpret_cast<char*>(b.data()),b.size()))return {};
 if(std::memcmp(b.data(),"RIFF",4)||std::memcmp(b.data()+8,"WAVE",4))return {};
 auto s=std::make_shared<Sample>();s->name=asset->name;size_t dataAt=0,dataSize=0;uint16_t bits=0,format=0;
 for(size_t at=12;at+8<=b.size();) {
  const uint32_t size=u32(b.data()+at+4);if(size>b.size()-at-8)return {};
  if(!std::memcmp(b.data()+at,"fmt ",4)&&size>=16){format=u16(b.data()+at+8);s->channels=u16(b.data()+at+10);s->sampleRate=u32(b.data()+at+12);bits=u16(b.data()+at+22);}
  if(!std::memcmp(b.data()+at,"data",4)){dataAt=at+8;dataSize=size;}
  at+=8ull+size+(size&1);
 }
 if(format!=1||bits!=16||s->channels<1||s->channels>2||s->sampleRate<8000||s->sampleRate>192000||!dataSize||dataSize%(s->channels*2))return {};
 s->pcm.resize(dataSize/2);std::memcpy(s->pcm.data(),b.data()+dataAt,dataSize);
 s->loopStart=std::min(asset->loopStart,s->frames());s->loopEnd=std::min(asset->loopEnd,s->frames());
 if(s->loopEnd<=s->loopStart)s->loopStart=s->loopEnd=0;
 // STREAMS.WAD voices are 22050 Hz: EZPCM.IRX sets the SPU pitch of a stream to eePitch * 0x5622 / 48000
 // (FUN_000002f0 and command 0xd0). Installs before 08/12/2026 wrote these WAVs as 48000 Hz, which played every
 // line 2.18x too fast and high; the header is not trusted for stream/ keys.
 // Vozes do mod do CJ (stream/pros/cj/, WAVs do usuario) trazem a taxa certa no cabecalho: sem esta excecao tocavam a 22050 Hz, meia velocidade e uma oitava abaixo.
 if(asset->name.rfind("stream/",0)==0&&asset->name.rfind("stream/pros/cj/",0)!=0&&asset->name.rfind("stream/pros/dante/",0)!=0)s->sampleRate=22050;
 asset->data=s;asset->id=nextId++;samples[asset->id]=s;
 return s;
}
float clean(float f,float fallback=0){return std::isfinite(f)?f:fallback;}
void volume(Voice&v,float left,float right,float pitch=0) {
 v.left=std::clamp(clean(left)*.01f,-1.f,1.f);v.right=std::clamp(clean(right)*.01f,-1.f,1.f);
 if(pitch!=0&&v.sample)v.step=std::clamp(double(clean(pitch,100))*.01,.01,4.)*v.sample->sampleRate/rate;
}
bool play(size_t voice,std::shared_ptr<Sample>s,float left,float right,float pitch,bool loop=false) {
 if(voice>=voices.size()||!s)return false;
 Voice v;v.sample=std::move(s);v.step=double(v.sample->sampleRate)/rate;v.loop=loop||v.sample->loopEnd>v.sample->loopStart;volume(v,left,right,pitch);voices[voice]=std::move(v);
 const float master=voice<sfxVoices?sfxMaster:(voice==musicVoice?musicMaster:streamMaster);
 const bool silent=voices[voice].left==0||voices[voice].right==0||master==0;
 if(silent)++zeroGainStarts;
 // Uma voz iniciada com ganho zero nunca sera ouvida; registrar isso e a diferenca
 // entre "o mixer recebeu o evento" e "o mixer produziu som".
 if(starts<32||traceEnabled||silent)std::fprintf(stderr,"[native-audio] Start PCM %s channel=%zu frames=%zu rate=%u loop=%d gain=%.4f/%.4f master=%.4f%s\n",
  voices[voice].sample->name.c_str(),voice,voices[voice].sample->frames(),voices[voice].sample->sampleRate,voices[voice].loop,
  voices[voice].left,voices[voice].right,master,silent?" SILENCIADA":"");
 ++starts;
 return true;
}
void finish(R5900Context*c,int32_t result=0){SET_GPR_S32(c,2,result);c->pc=GPR_U32(c,31);}
void bridge(uint8_t* ram,R5900Context*c,PS2Runtime*){disneyNativeAudioInvoke(c->pc,ram,c);}
void callback(void*buffer,unsigned int frames){disneyAudioRender(static_cast<float*>(buffer),frames);}
}

void disneyAudioRender(float*out,size_t frames) {
 std::fill(out,out+frames*2,0.f);std::lock_guard lock(mutex);
 ++renderCalls;renderFramesRequested+=frames;float peak=0;bool any=false;
 for(size_t channel=0;channel<voices.size();++channel) {
  auto&v=voices[channel];if(!v.sample||v.paused)continue;const auto&s=*v.sample;
  const size_t end=(v.loop&&s.loopEnd)?s.loopEnd:s.frames(),begin=(v.loop&&s.loopEnd)?s.loopStart:0;
  const float master=channel<sfxVoices?sfxMaster:(channel==musicVoice?musicMaster:streamMaster);
  for(size_t frame=0;frame<frames;++frame) {
   if(v.cursor>=end) {if(v.loop&&end>begin)v.cursor=begin+std::fmod(v.cursor-begin,double(end-begin));else {v.sample.reset();break;}}
   const size_t a=static_cast<size_t>(v.cursor),b=a+1<end?a+1:(v.loop?begin:a);const float t=float(v.cursor-a);
   auto at=[&](size_t p,size_t c){return s.pcm[p*s.channels+std::min(c,size_t(s.channels-1))]/32768.f;};
   out[frame*2]+=(at(a,0)+(at(b,0)-at(a,0))*t)*v.left*master;
   out[frame*2+1]+=(at(a,1)+(at(b,1)-at(a,1))*t)*v.right*master;
   v.cursor+=v.step;
  }
 }
 for(size_t i=0;i<frames;++i){const float l=out[i*2],r=out[i*2+1];if(l!=0||r!=0){++nonzeroFrames;any=true;}
  const float m=std::max(std::fabs(l),std::fabs(r));if(m>peak)peak=m;
  out[i*2]=std::clamp(l,-1.f,1.f);out[i*2+1]=std::clamp(r,-1.f,1.f);}
 peakLast=peak;if(peak>peakMax)peakMax=peak;if(!any)++silentRenders;
}

bool disneyNativeAudioInvoke(uint32_t at,uint8_t*ram,R5900Context*c) {
 std::lock_guard lock(mutex);
 const uint32_t a=GPR_U32(c,4),b=GPR_U32(c,5);
 const size_t slot=bridgeSlot(at);
 if(slot<bridgePcs.size())++bridgeCalls[slot];
 // f12..f14 sao os tres registradores de float que os chamadores originais usam
 // (mov.S f21,f12 / f22,f13 / f20,f14 em FUN_0013ecd8), nao a convencao O32 padrao.
 if(traceEnabled&&traceLines<traceLineCap) {
  ++traceLines;
  std::fprintf(stderr,"[audio-invoke] pc=%06x a0=%08x a1=%08x f12=%.4f(0x%08x) f13=%.4f(0x%08x) f14=%.4f(0x%08x)\n",
   at,a,b,c->f[12],floatBits(c->f[12]),c->f[13],floatBits(c->f[13]),c->f[14],floatBits(c->f[14]));
 } else if(traceEnabled&&traceLines==traceLineCap) {
  ++traceLines;std::fprintf(stderr,"[audio-invoke] cap de %llu linhas atingido; contagens por PC seguem no resumo final\n",(unsigned long long)traceLineCap);
 }
 switch(at) {
 case 0x13e880: { // Load platform wave: name, checksum, descriptor, permanent.
  uint32_t ptr=GPR_U32(c,6)&0x1ffffff;const std::string name=guestString(ram,a);auto*asset=find("sfx/",name);auto s=load(asset);
  if(traceEnabled){uint32_t state=0,perm=0,temp=0;std::memcpy(&state,ram+0x300BE8,4);std::memcpy(&perm,ram+0x2FD334,4);std::memcpy(&temp,ram+0x2FD338,4);std::fprintf(stderr,"[audio-load] '%s' asset=%s state=%u perm=%u temp=%u\n",name.c_str(),asset?"found":"missing",state,perm,temp);}
  if(!s||ptr<0x1000||ptr>0x1ffffff-12){finish(c,0);break;}
  const uint32_t desc[3]={asset->id,uint32_t(s->loopEnd>s->loopStart),0x42c80000};std::memcpy(ram+ptr,desc,12);finish(c,1);break;
 }
 case 0x13ecd8: { // Left/right/pitch in f12..14; descriptor in a0, voice in a1.
  const uint32_t ptr=a&0x1ffffff;uint32_t id=0;if(ptr>=0x1000&&ptr<=0x1ffffff-12)std::memcpy(&id,ram+ptr,4);
  auto it=samples.find(id);const bool ok=b<sfxVoices&&it!=samples.end()&&play(b,it->second,c->f[12],c->f[13],c->f[14]);finish(c,ok?int32_t(b):-1);break;
 }
 case 0x13e8c8: if(a<sfxVoices)volume(voices[a],c->f[12],c->f[13],c->f[14]);finish(c);break;
 case 0x13e7c8: if(a<sfxVoices)voices[a]={};finish(c);break;
 case 0x13ec18: { // Original reset stops SFX, music and voice streams.
  voices={};const uint32_t zero[4]={};std::memcpy(ram+0x358ff8,zero,16);finish(c);break;
 }
 case 0x13f000: {uint32_t free=0;const uint32_t base=a==1?22:0;for(unsigned i=0;i<22;++i)if(!voices[base+i].sample)free|=1u<<i;finish(c,free);break;}
 case 0x13f0d8: finish(c,a<sfxVoices&&bool(voices[a].sample));break;
 // 0x13e500: mov.S f0,f12 / swc1 f0,DAT_002fd318. FUN_0013e8c8 le esse mesmo global como
 // multiplicador linear de um percentual (DAT_002fd318 * percent * 0.01 * 163.84), e o
 // imagem carrega 100.0 em 0x2fd318, portanto f12 aqui e percentual 0..100.
 case 0x13e500: sfxMaster=std::clamp(clean(c->f[12])*.01f,0.f,1.f);std::memcpy(ram+0x2fd318,&c->f[12],4);streamMaster=sfxMaster;finish(c);break;
 // 0x11a088: sw a0,DAT_002fcfe8 — inteiro puro, e o unico chamador registrado pelo Ghidra
 // esta dentro de 0x13e500, que o bridge ja substitui por inteiro.
 case 0x11a088: streamMaster=std::clamp(float(int32_t(a))*.01f,0.f,1.f);finish(c);break;
 case 0x11a220: {auto s=load(find("music/",guestString(ram,a)));finish(c,play(musicVoice,s,100,100,100));break;}
 case 0x11a398: { // a0 is the original basename CRC, not a string pointer (26db48).
  catalog();auto entry=streamHashes.find(a);Asset*asset=entry==streamHashes.end()?nullptr:&assets.at(entry->second);
  if(asset&&traceEnabled&&traceLines<traceLineCap)std::fprintf(stderr,"[native-audio] Voice event %08x -> %s\n",a,entry->second.c_str());
  // Mod do CJ: uma fala por vez. O jogo tem dois canais de voz e tocava a fala nova por cima da anterior.
  const auto cjLine=[](const std::string&key){return key.rfind("stream/pros/cj/",0)==0||key.rfind("stream/pros/dante/",0)==0;};
  if(asset&&cjLine(asset->name)&&std::any_of(voices.begin()+voiceBase,voices.begin()+musicVoice,[&](const Voice&v){return v.sample&&cjLine(v.sample->name);})){finish(c,0);break;}
  auto s=load(asset);finish(c,b<2&&play(voiceBase+b,s,c->f[12],c->f[13],c->f[14]));break;
 }
 case 0x11a628: voices[musicVoice]={};finish(c);break;
 case 0x11a728: if(a<2)voices[voiceBase+a]={};finish(c);break;
 case 0x11a898: finish(c,voices[musicVoice].sample?2:1);break;
 // Original: slti a0,2 is signed, so a negative channel passes; the status bits are shifted by a0&31, and for -1
 // (shift 31) both masks are zero, so it answers 1 (free). FUN_0011b278, the goal peds' line, asks with -1 through
 // FUN_0011c8c0 before every line: answering 0 dropped every mission voice.
 case 0x11a8c8: {const int32_t ch=int32_t(a);finish(c,ch>=2?0:ch<0?1:(voices[voiceBase+ch].sample?2:1));break;}
 case 0x11aab0: finish(c,find(b==1?"music/":"stream/",guestString(ram,a),false)!=nullptr);break;
 case 0x11a168: if(a<2)volume(voices[voiceBase+a],c->f[12],c->f[13]);finish(c,1);break;
 case 0x11a0e8: musicMaster=std::clamp(clean(c->f[12])*.01f,0.f,1.f);finish(c,1);break;
 case 0x11a918: if(b==1)voices[musicVoice].paused=a!=0;else for(unsigned i=voiceBase;i<musicVoice;++i)voices[i].paused=a!=0;finish(c);break;
 case 0x11a998: if(b<2)voices[voiceBase+b].paused=a!=0;finish(c);break;
 default:return false;
 }
 return true;
}
void registerDisneyNativeAudio(PS2Runtime&r) {
 for(uint32_t pc:bridgePcs)r.registerFunction(pc,&bridge);
 std::fprintf(stderr,"[native-audio] Original sound events connected to Windows PCM mixer\n");
}
// Linha periodica: o loop do jogo a chama enquanto a sessao roda, porque o destruidor
// pode nunca executar (DISNEY_SESSION_FRAMES sai com _Exit) e o log pararia mudo.
void disneyAudioStatsLine() {
 std::lock_guard lock(mutex);
 static uint64_t lastStarts=0,lastRenderCalls=0,lastNonzero=0;
 const double t=std::chrono::duration<double>(std::chrono::steady_clock::now()-sessionStart).count();
 size_t activeSfx=0,activeStream=0,activeMusic=0,paused=0;
 for(size_t i=0;i<voices.size();++i){if(!voices[i].sample)continue;if(voices[i].paused)++paused;
  if(i<sfxVoices)++activeSfx;else if(i==musicVoice)++activeMusic;else ++activeStream;}
 std::fprintf(stderr,"[native-audio][stats] t=%.1fs device=%d render=%llu(+%llu) framesPed=%llu naoZero=%llu(+%llu) mudos=%llu pico=%.5f/%.5f vozes=%d+%d+%d pausadas=%zu masters sfx=%.3f stream=%.3f music=%.3f inicios=%llu(+%llu) ganhoZero=%llu\n",
  t,int(deviceReady),(unsigned long long)renderCalls,(unsigned long long)(renderCalls-lastRenderCalls),
  (unsigned long long)renderFramesRequested,(unsigned long long)nonzeroFrames,(unsigned long long)(nonzeroFrames-lastNonzero),
  (unsigned long long)silentRenders,peakLast,peakMax,int(activeSfx),int(activeStream),int(activeMusic),paused,
  sfxMaster,streamMaster,musicMaster,(unsigned long long)starts,(unsigned long long)(starts-lastStarts),
  (unsigned long long)zeroGainStarts);
 std::fflush(stderr);
 lastStarts=starts;lastRenderCalls=renderCalls;lastNonzero=nonzeroFrames;
}
void disneyAudioStatsFinal() {
 std::lock_guard lock(mutex);
 if(summaryPrinted)return;summaryPrinted=true;
 std::fprintf(stderr,"[native-audio][final] inicios=%llu ganhoZero=%llu render=%llu framesPedidos=%llu naoZero=%llu renderizadosMudos=%llu pico=%.5f masters sfx=%.3f stream=%.3f music=%.3f\n",
  (unsigned long long)starts,(unsigned long long)zeroGainStarts,(unsigned long long)renderCalls,
  (unsigned long long)renderFramesRequested,(unsigned long long)nonzeroFrames,(unsigned long long)silentRenders,
  peakMax,sfxMaster,streamMaster,musicMaster);
 std::string untouched;
 for(size_t i=0;i<bridgePcs.size();++i){
  if(!bridgeCalls[i]){char buf[16];std::snprintf(buf,sizeof(buf)," %06x",bridgePcs[i]);untouched+=buf;continue;}
  std::fprintf(stderr,"[native-audio][final] pc=%06x chamadas=%llu\n",bridgePcs[i],(unsigned long long)bridgeCalls[i]);
 }
 std::fprintf(stderr,"[native-audio][final] PCs do bridge nunca chamados:%s\n",untouched.empty()?" (nenhum)":untouched.c_str());
 std::fflush(stderr);
}
void disneyAudioInitialize() {
 if(deviceReady||!IsAudioDeviceReady())return;
 SetAudioStreamBufferSizeDefault(1024);device=LoadAudioStream(rate,32,2);
 if(!IsAudioStreamValid(device)){std::fprintf(stderr,"[native-audio] Windows output stream unavailable\n");return;}
 SetAudioStreamCallback(device,&callback);deviceReady=true;PlayAudioStream(device);
 sessionStart=std::chrono::steady_clock::now();
 std::fprintf(stderr,"[native-audio] Windows output 48000 Hz stereo, 44 SFX + 2 voices + music\n");
}
void disneyAudioShutdown() {
 if(deviceReady){StopAudioStream(device);UnloadAudioStream(device);deviceReady=false;}
 disneyAudioStatsFinal();
 std::lock_guard lock(mutex);voices={};samples.clear();assets.clear();aliases.clear();streamHashes.clear();catalogLoaded=false;
}
void disneyAudioResetForTest(){std::lock_guard lock(mutex);voices={};sfxMaster=streamMaster=musicMaster=1;
 nonzeroFrames=0;starts=0;zeroGainStarts=0;renderCalls=0;renderFramesRequested=0;silentRenders=0;peakLast=0;peakMax=0;
 bridgeCalls={};traceLines=0;summaryPrinted=false;}
uint64_t disneyAudioRenderedNonzeroFrames(){std::lock_guard lock(mutex);return nonzeroFrames;}
