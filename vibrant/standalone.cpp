// VIbrant - Emergency Lighting Enhancement by Proper
// Derived in part from supplied lightbar.luau, VISE MIT source and ViceNativeELS.
// GPL-3.0; see LICENSE.txt and UPSTREAM.txt for upstream notices.
// MODIFIED 2026-12-17 for Florinida FR 0.7.0 Test5 (VIbrantFR.asi, VISE plugin
// "VIbrantFR"). Changes: fixed headless configuration (VIbrant.ini ignored);
// upstream HUD, hotkeys, controller chords, audio/sirens, AI, world lights,
// parked playback, factory-pattern cycling, pattern-guard code patch and the
// three-stage siren machine are not run. FR submits the desired stage and preset
// through FfrVibrantV1; the upstream guarded custom preset engine, image, ABI,
// carrier/layout, restoration and safety checks are unchanged.
// MODIFIED 2026-12-18: optional reflected light through FfrVibrantLightV1, off by default.
// It reuses upstream's confirmed synchronized wash for FR's driven car only (see washFR).
// MODIFIED 2026-12-21: callback and log-write wall time added to the periodic report.
// MODIFIED 2026-12-22: an unsupported verdict is kept while FR has the lights off and checked afresh on the
// next activation; bounded read-only Montagne descriptor census after a failed settled retry.
#include "state.hpp"
#include "lighting.hpp"
#include "stick.hpp"
#include "cache.hpp"
#include "ai.hpp"
#include "native_lighting.hpp"
#include "retry.hpp"
#include "parked.hpp"
#include "parked_pattern62.hpp"
#include "hotkeys.hpp"
#include "pattern_guard.hpp"
#include "restore_check.hpp"
#include "pattern_chirp.hpp"
#include "chirp_wav.hpp"
#include "speed_test.hpp"
#include "bank_patterns.hpp"
#include "preset_pack.hpp"
#include "release_sync.hpp"
#include "vehicle_profile.hpp"
#include "vehicle_layout55.hpp"
#include "lowline_select75.hpp"
#include "timing58.hpp"
#define FFR_LIGHT_COMPANION
#include "light-settings.hpp"

#include "vise_bridge59.hpp"
static const v59::Host* host59=nullptr; static v59::Token tick59{};
static bool initialized59=false, attempted59=false, loaded59=false;
static unsigned hostErrors59=0,hostUnavailable59=0,lastHostError59=0;
static unsigned maxHostGap59=0; static u64 lastHostTick59=0;
static bool preflight59=false; static u64 pedLo59=0,pedHi59=0;
using byte=unsigned char; using up=unsigned long long; using DWORD=unsigned long; using BOOL=int; using PTR=void*;
#define IMP extern "C" __declspec(dllimport)
IMP PTR __stdcall GetCurrentProcess();
IMP void __stdcall RaiseException(DWORD,DWORD,DWORD,const u64*);
IMP DWORD __stdcall GetCurrentProcessId();
IMP short __stdcall GetAsyncKeyState(int);
IMP PTR __stdcall GetForegroundWindow();
IMP DWORD __stdcall GetWindowThreadProcessId(PTR,DWORD*);
IMP u64 __stdcall GetTickCount64();
IMP BOOL __stdcall QueryPerformanceCounter(long long*);
IMP BOOL __stdcall QueryPerformanceFrequency(long long*);
IMP void __stdcall Sleep(DWORD);
IMP PTR __stdcall CreateThread(PTR,u64,DWORD(__stdcall*)(PTR),PTR,DWORD,DWORD*);
IMP BOOL __stdcall CloseHandle(PTR);
IMP PTR __stdcall LoadLibraryExW(const wchar_t*,PTR,DWORD);
IMP PTR __stdcall GetProcAddress(PTR,const char*);
IMP BOOL __stdcall FreeLibrary(PTR);
IMP PTR __stdcall CreateEventW(PTR,BOOL,BOOL,const wchar_t*);
IMP BOOL __stdcall SetEvent(PTR);
IMP DWORD __stdcall WaitForSingleObject(PTR,DWORD);
IMP BOOL __stdcall DisableThreadLibraryCalls(PTR);
IMP BOOL __stdcall GetModuleHandleExA(DWORD,const char*,PTR*);
IMP DWORD __stdcall GetModuleFileNameW(PTR,wchar_t*,DWORD);
IMP DWORD __stdcall GetTempPathW(DWORD,wchar_t*);
IMP DWORD __stdcall GetFileAttributesW(const wchar_t*);
IMP DWORD __stdcall GetLastError();
IMP void __stdcall OutputDebugStringW(const wchar_t*);
IMP unsigned int __stdcall GetPrivateProfileIntW(const wchar_t*,const wchar_t*,int,const wchar_t*);
IMP PTR __stdcall CreateFileW(const wchar_t*,DWORD,DWORD,PTR,DWORD,DWORD,PTR);
IMP DWORD __stdcall GetFileSize(PTR,DWORD*);
IMP BOOL __stdcall ReadFile(PTR,void*,DWORD,DWORD*,PTR);
IMP BOOL __stdcall WriteFile(PTR,const void*,DWORD,DWORD*,PTR);
IMP PTR __stdcall VirtualAlloc(PTR,u64,DWORD,DWORD);
IMP BOOL __stdcall VirtualProtect(PTR,u64,DWORD,DWORD*);
IMP BOOL __stdcall VirtualFree(PTR,u64,DWORD);
IMP BOOL __stdcall FlushInstructionCache(PTR,const void*,u64);
struct MBI{PTR base,allocation;DWORD allocProtect;unsigned short partition; unsigned short pad;u64 size;DWORD state,protect,type,pad2;};
IMP u64 __stdcall VirtualQuery(const void*,MBI*,u64);
extern "C" unsigned __int64 __readgsqword(unsigned long);
#pragma intrinsic(__readgsqword)
// Windows x64 ABI requires DF clear. Use explicit string instructions rather
// than a compiler-recognized memset intrinsic that could recurse into itself.
extern "C" void* memset(void* p,int c,u64 n){auto* d=(byte*)p;__asm__ volatile("rep stosb" : "+D"(d),"+c"(n) : "a"((byte)c) : "memory");return p;}
extern "C" void* memcpy(void* p,const void* s,u64 n){auto* d=(byte*)p;auto* r=(const byte*)s;__asm__ volatile("rep movsb" : "+D"(d),"+S"(r),"+c"(n) : : "memory");return p;}
static unsigned rangeMeters=38,intensityPercent=800,clearanceCm=150,spreadPercent=160,stage1Pattern=7,stage2Pattern=7,colorScheme=1;
static unsigned blueIntensityPercent=104,longitudinalSpreadPercent=125,parkedRange=80;
static bool stages=true,environmental=true,parkedEngineEnabled=true,allowStickBlip=true,blipAvailable=false;
static bool keyFactory=true, keyPrevious=true, patternGuardEnabled=true, patternSound=true, modeSound=true;
static DWORD processId=0;
static bool enableDeck78=true;
static bool optimize80=true;
#include "siren_policy81.hpp"
static bool sirenEnabled81=true;
static unsigned sirenSelected81=1,sirenVolume81=18,hornVolume83=22,reverb84=24,hornTone85=5;
static bool hornEnabled83=true;
static SirenPad81 sirenPad81;
static bool hudEnabled=true;static unsigned hudSeconds=0,hudMargin=24;
static bool factoryEnabled=false,aiFlagEnabled=true,modeReadEnabled=false,phaseProbeConfigured=false,phaseProbeEnabled=false;static unsigned factoryFirst=2;static bool speedConfigured=false;
static bool customEnabled39=true,owns39=false,exactCompatible52=true,autoCensus56=false;
static unsigned speedPercent41=150,alternateOnMs49=400,dviIdleTickMs46=40,dviModePollMs46=100;
static bool syncWash51=true,estimateDvi51=false,padEnabled51=true;
static bool fastTiming58=false, frameDedup58=true;
static unsigned activeTick58=12;
static unsigned dviCycle51=1200,dviOffset51=0,padIndex51=0,padModifier51=padDefault51,padHold51=350,reportMs51=30000;
static unsigned bankPreset=1,bankCycles=4;static bool bankAuxiliary=true;
static bool aiEnabled=true;static unsigned aiLimit=4,aiRange=80,aiPattern=7,aiLodDistance=25,playerEmitters=1,aiLightRange=32,aiScanActive=750,aiScanIdle=1250;
static unsigned blipUpdates=0,blipDebounces=0;static PTR self;static PTR logfile=(PTR)-1;static byte* base;
static constexpr u32 imageSize=0x0b06d000,stamp=0x6af783d4;
static constexpr byte prologue[]={0x41,0x57,0x41,0x56,0x41,0x55,0x41,0x54,0x56,0x57,0x55,0x53,0x48,0x81,0xec,0xd8,0x04,0,0};
static char reportBuffer[8192];static unsigned reportSize=0;static bool batchingReport=false;
// FR stall diagnostics (timing58.hpp). wallFreq59 is 0, so nothing is counted, until the first tick.
static long long clock38();static long long wallFreq59=0;static CallbackTime59 callback59;static WallTime59 logWrites59;
static void writeLog59(const void* p,DWORD n){DWORD w;const long long t=clock38();WriteFile(logfile,p,n,&w,nullptr);logWrites59.add(t,clock38(),wallFreq59);}
static void flushReport(){if(reportSize&&logfile!=(PTR)-1)writeLog59(reportBuffer,reportSize);reportSize=0;}
static void log(const char* s){if(logfile==(PTR)-1)return;DWORD n=0;while(s[n])++n;
 if(batchingReport&&n+2<=sizeof(reportBuffer)){if(reportSize+n+2>sizeof(reportBuffer))flushReport();memcpy(reportBuffer+reportSize,s,n);reportSize+=n;reportBuffer[reportSize++]='\r';reportBuffer[reportSize++]='\n';return;}
 writeLog59(s,n);writeLog59("\r\n",2);}

// Built-in PCM tone. Audio is initialized off the game thread; only an event
// signal is sent on confirmed manual selection or observed mode transition. No polling, file reads or audio
// playback on the script hook. Auto-reset event coalesces rapid requests.
using PlaySoundFn=BOOL(__stdcall*)(const char*,PTR,DWORD);
static PlaySoundFn playTone=nullptr;static PTR toneEvent=nullptr;
static DWORD __stdcall toneWorker(PTR event){
 while(WaitForSingleObject(event,0xffffffffUL)==0){
  // SND_MEMORY | SND_NODEFAULT | SND_NOSTOP; synchronous on this worker only.
  playTone(reinterpret_cast<const char*>(chirp_wav),nullptr,0x16);
 }
 return 0;
}
static void initTone(){
 if(!patternSound&&!modeSound)return;
 PTR module=LoadLibraryExW(L"winmm.dll",nullptr,0x800); // System32 only
 if(!module){log("pattern sound unavailable; WinMM load failed");return;}
 playTone=reinterpret_cast<PlaySoundFn>(GetProcAddress(module,"PlaySoundA"));
 if(!playTone){FreeLibrary(module);log("pattern sound unavailable; playback export missing");return;}
 toneEvent=CreateEventW(nullptr,0,0,nullptr);
 if(!toneEvent){FreeLibrary(module);playTone=nullptr;log("pattern sound unavailable; event creation failed");return;}
 PTR thread=CreateThread(nullptr,0,&toneWorker,toneEvent,0,nullptr);
 if(!thread){CloseHandle(toneEvent);toneEvent=nullptr;FreeLibrary(module);playTone=nullptr;log("pattern sound unavailable; worker creation failed");return;}
 CloseHandle(thread); // module, event and pinned mod live for the game process
 log("pattern confirmation sound ready; event-driven audio worker");
}
// XInput is optional and read-only. Load a trusted system DLL once, off the game thread.
struct PadState51 {DWORD packet;unsigned short buttons;byte lt,rt;short lx,ly,rx,ry;};
static_assert(sizeof(PadState51)==16,"XInput state ABI");
using PadRead51=DWORD(__stdcall*)(DWORD,PadState51*);
static PadRead51 padRead51=nullptr;static PadChord51 padChord51;static u64 nextPad51=0;
static unsigned padChanges51=0,padPolls51=0;
static void initPad51(){
 if(!padEnabled51)return;
 const wchar_t* names[]={L"xinput1_4.dll",L"xinput1_3.dll",L"xinput9_1_0.dll"};
 for(auto name:names){PTR module=LoadLibraryExW(name,nullptr,0x800);if(!module)continue;
  padRead51=reinterpret_cast<PadRead51>(GetProcAddress(module,"XInputGetState"));
  if(padRead51){log("Xbox pattern chord enabled (read-only XInput)");return;}FreeLibrary(module);
 }log("Xbox pattern chord unavailable; keyboard retained");
}
// Shared, bounded XInput sample; horn works even outside the custom-pattern path.
static PadState51 padSample83{};static bool padConnected83=false;static u64 nextPadRead83=0;
static bool readPad83(u64 now,PadState51& out){
 if(!padRead51)return false;
 if(now>=nextPadRead83){
  padConnected83=padRead51(padIndex51,&padSample83)==0;++padPolls51;
  nextPadRead83=now+(padConnected83?24:1000);
 }
 if(padConnected83)out=padSample83;
 return padConnected83;
}
static unsigned pollPad51(u64 now){
 if(!padRead51||now<nextPad51)return 0;
 PadState51 p{};
 if(!readPad83(now,p)){padChord51.reset();nextPad51=now+1000;return 0;}
 nextPad51=now+24;
 unsigned edge=padChord51.sample(true,p.buttons,now,padModifier51,padHold51);
 if(edge)++padChanges51;return edge;
}
// RP75: wide paths, plugin-directory log with per-process Temp fallback.
static wchar_t logPath57[1024],iniPath57[1024];
static DWORD tempError57=0;
static bool tempLog57=false;
static bool append57(wchar_t* path,unsigned n,const wchar_t* suffix){
 unsigned k=0;while(suffix[k])++k;if(n+k>=1024)return false;
 for(unsigned i=0;i<=k;++i)path[n+i]=suffix[i];return true;
}
static bool moduleSibling57(wchar_t* path,const wchar_t* name){
 DWORD n=GetModuleFileNameW(self,path,1024);if(!n||n>=1024)return false;
 while(n&&path[n-1]!=L'\\'&&path[n-1]!=L'/')--n;
 return n&&append57(path,n,name);
}
static bool namedLog57(wchar_t* path,unsigned n){
 if(!append57(path,n,L"VIbrantFR-RP75-"))return false;n+=15;
 wchar_t d[12];unsigned k=0;DWORD pid=GetCurrentProcessId();do{d[k++]=wchar_t(L'0'+pid%10);pid/=10;}while(pid);
 if(n+k+4>=1024)return false;while(k)path[n++]=d[--k];return append57(path,n,L".log");
}
static void openlog(){
 if(logfile!=(PTR)-1)return;
 if(moduleSibling57(logPath57,L"VIbrantFR.log")){
  logfile=CreateFileW(logPath57,0x40000000,3,nullptr,2,0x80,nullptr);
  if(logfile==(PTR)-1)tempError57=GetLastError();
 }
 if(logfile==(PTR)-1){
  DWORD n=GetTempPathW(1024,logPath57);
  if(n&&n<1024&&namedLog57(logPath57,n)){
   logfile=CreateFileW(logPath57,0x40000000,3,nullptr,2,0x80,nullptr);
   if(logfile!=(PTR)-1)tempLog57=true;
  }
 }
 if(logfile!=(PTR)-1){OutputDebugStringW(L"VIbrant RP75 log: ");OutputDebugStringW(logPath57);}
 else OutputDebugStringW(L"VIbrant RP75: unable to create log in plugin folder or Temp");
}
static void closeLog60(){if(logfile!=(PTR)-1){CloseHandle(logfile);logfile=(PTR)-1;}}
static unsigned profile57(const char* section,const char* key,int fallback,const wchar_t* path){
 wchar_t wsection[64]{},wkey[64]{};unsigned i=0;
 for(;section[i]&&i<63;++i)wsection[i]=(unsigned char)section[i];i=0;
 for(;key[i]&&i<63;++i)wkey[i]=(unsigned char)key[i];
 return GetPrivateProfileIntW(wsection,wkey,fallback,path);
}
[[maybe_unused]] static void configUpstream(){auto* path=iniPath57;if(!moduleSibling57(path,L"VIbrant.ini")){environmental=false;stages=false;log("RP75 INI path resolution failed");return;}
 DWORD attrs=GetFileAttributesW(path);log(attrs!=0xffffffffUL&&!(attrs&0x10)?"RP75 INI file found alongside loaded DLL":"RP75 INI file missing or inaccessible; compiled defaults used");
 enableDeck78=profile57("CustomPatterns","DeckSync",1,path)==1;
 optimize80=profile57("Performance","OptimizedGuards",1,path)==1;
 sirenEnabled81=profile57("CustomSirens","Enabled",1,path)==1;
 sirenSelected81=profile57("CustomSirens","DefaultTone",1,path);if(sirenSelected81<1||sirenSelected81>sirenCount82)sirenSelected81=1;
 sirenVolume81=profile57("CustomSirens","VolumePercent",18,path);if(sirenVolume81<1||sirenVolume81>100)sirenVolume81=18;
 hornEnabled83=profile57("CustomSirens","AirhornEnabled",1,path)==1;
 hornVolume83=profile57("CustomSirens","AirhornVolumePercent",22,path);if(hornVolume83<1||hornVolume83>100)hornVolume83=22;
 hornTone85=validHorn85(profile57("CustomSirens","AirhornTone",5,path));
 reverb84=profile57("CustomSirens","ReverbPercent",24,path);if(reverb84>60)reverb84=24;
 hudEnabled=profile57("HUD","Enabled",1,path)==1;
 hudSeconds=profile57("HUD","AutoHideSeconds",0,path);if(hudSeconds>120)hudSeconds=0;
 hudMargin=profile57("HUD","MarginPixels",24,path);if(hudMargin>200)hudMargin=24;
 syncWash51=profile57("Lighting","SyncCustom",1,path)==1;
 fastTiming58=false; // RP75: no urgent retry or synchronous acknowledgement experiment
 activeTick58=12;
 frameDedup58=profile57("Performance","FrameDedup",1,path)==1;
 estimateDvi51=profile57("Lighting","NativeDVIWashEstimate",0,path)==1;
 dviCycle51=cycle51(profile57("Lighting","NativeDVICycleMs",1200,path));
 dviOffset51=profile57("Lighting","NativeDVIPhaseMs",0,path)%dviCycle51;
 padEnabled51=profile57("Controller","Enabled",1,path)==1;
 padIndex51=profile57("Controller","Index",0,path);if(padIndex51>3)padIndex51=0;
 padModifier51=validModifier51(profile57("Controller","ModifierMask",512,path));
 padHold51=profile57("Controller","HoldMs",350,path);if(padHold51<150||padHold51>1500)padHold51=350;
 unsigned reportSec=profile57("Diagnostics","ReportSeconds",30,path);reportMs51=reportSec>=10&&reportSec<=300?reportSec*1000:30000;
 colorScheme=profile57("Lighting","ColorScheme",1,path);if(colorScheme<1||colorScheme>2)colorScheme=1;
 customEnabled39=profile57("CustomPatterns","Enabled",1,path)==1;
 autoCensus56=profile57("Diagnostics","AutoCensus",0,path)==1;
 exactCompatible52=profile57("CustomPatterns","ExactCompatibleVehicles",1,path)==1;
 speedPercent41=profile57("CustomPatterns","SpeedPercent",150,path);if(speedPercent41<100||speedPercent41>175)speedPercent41=150;
 alternateOnMs49=alternateHold49(profile57("CustomPatterns","DVIAlternateOnMs",400,path));
 dviIdleTickMs46=profile57("Performance","DVIIdleTickMs",40,path);if(dviIdleTickMs46<12||dviIdleTickMs46>50)dviIdleTickMs46=40;
 dviModePollMs46=profile57("Performance","DVIModePollMs",100,path);if(dviModePollMs46>150)dviModePollMs46=100;
 speedConfigured=false; // no speed experiment in this build
 phaseProbeConfigured=customEnabled39||profile57("Diagnostics","PhaseCapture",1,path)==1;
 factoryFirst=valid_factory_pattern(profile57("FactoryPatterns","LightsOnly",2,path));
 bankPreset=profile57("BankPatterns","Preset",1,path);if(bankPreset<1||bankPreset>4)bankPreset=1;
 bankCycles=profile57("BankPatterns","Cycles",4,path);if(bankCycles<1||bankCycles>6)bankCycles=4;
 bankAuxiliary=profile57("BankPatterns","Auxiliary",1,path)==1;
 aiFlagEnabled=profile57("Lighting","AIFlagFallback",1,path)==1;
 stages=profile57("Siren","ThreeStage",1,path)==1;
 allowStickBlip=profile57("Siren","StickBlip",1,path)!=0;
 parkedEngineEnabled=profile57("Siren","ParkedKeepEngine",1,path)==1;
 environmental=profile57("Lighting","Enabled",1,path)==1;
 rangeMeters=profile57("Lighting","RangeMeters",38,path);if(rangeMeters<1||rangeMeters>60)rangeMeters=38;
 intensityPercent=profile57("Lighting","IntensityPercent",800,path);if(intensityPercent>1200)intensityPercent=1200;
 blueIntensityPercent=profile57("Lighting","BlueIntensityPercent",104,path);if(blueIntensityPercent<50||blueIntensityPercent>150)blueIntensityPercent=104;
 longitudinalSpreadPercent=profile57("Lighting","LongitudinalSpreadPercent",125,path);if(longitudinalSpreadPercent<30||longitudinalSpreadPercent>150)longitudinalSpreadPercent=125;
 parkedRange=profile57("Lighting","ParkedRangeMeters",80,path);if(parkedRange>200)parkedRange=80;
 clearanceCm=profile57("Lighting","BodyClearanceCm",150,path);if(clearanceCm<50||clearanceCm>500)clearanceCm=150;
 spreadPercent=profile57("Lighting","SpreadPercent",160,path);if(spreadPercent<50||spreadPercent>300)spreadPercent=160;
 stage1Pattern=profile57("Patterns","LightsOnly",7,path);if(stage1Pattern<1||stage1Pattern>7)stage1Pattern=7;
 aiEnabled=profile57("Lighting","AIEnabled",1,path)==1;
 aiLimit=profile57("Lighting","MaxAIVehicles",4,path);if(aiLimit>4)aiLimit=4;
 aiRange=profile57("Lighting","AIRangeMeters",80,path);if(aiRange<10||aiRange>120)aiRange=80;
 aiLodDistance=profile57("Performance","AISingleEmitterDistance",25,path);if(aiLodDistance&&(aiLodDistance<20||aiLodDistance>120))aiLodDistance=25;
 playerEmitters=profile57("Performance","PlayerEmitters",1,path);if(playerEmitters!=1)playerEmitters=2;
 aiLightRange=profile57("Performance","AILightRangeMeters",32,path);if(aiLightRange>60)aiLightRange=32; // 0 uses player range
 aiScanActive=profile57("Performance","AIActiveScanMs",750,path);if(aiScanActive<500||aiScanActive>2000)aiScanActive=750;
 aiScanIdle=profile57("Performance","AIIdleScanMs",1250,path);if(aiScanIdle<1000||aiScanIdle>3000)aiScanIdle=1250;
 aiPattern=profile57("Patterns","AI",7,path);if(aiPattern<1||aiPattern>7)aiPattern=7;
 patternSound=profile57("Audio","PatternSound",1,path)==1;
 modeSound=profile57("Audio","ModeSound",1,path)==1;
 keyFactory=profile57("Hotkeys","EndFactoryCycle",1,path)==1;
 keyPrevious=profile57("Hotkeys","PageDownFactoryPrevious",1,path)==1;
 patternGuardEnabled=profile57("FactoryPatterns","ProtectFromManualSiren",1,path)==1;
 stage2Pattern=profile57("Patterns","LightsAndSiren",7,path);if(stage2Pattern<1||stage2Pattern>7)stage2Pattern=7;
}
// FR: fixed configuration. No INI is read, so nothing below can be re-enabled.
// Everything not set here keeps the upstream compiled default.
static void config(){
 log("VIbrantFR fixed headless configuration; VIbrant.ini ignored");
 stages=false;environmental=false;aiEnabled=false;aiFlagEnabled=false;parkedEngineEnabled=false;
 keyFactory=keyPrevious=false;patternGuardEnabled=false;patternSound=modeSound=false;
 sirenEnabled81=false;hornEnabled83=false;hudEnabled=false;padEnabled51=false;
 customEnabled39=true;exactCompatible52=true;autoCensus56=false;phaseProbeConfigured=true;
 enableDeck78=true;optimize80=true;reportMs51=10000;
}
template<class T> static T read(const void* p){T t;__builtin_memcpy_inline(&t,p,sizeof(t));return t;}
static bool readable(up p,u64 n){MBI m{};return p>=0x10000&&p+n>=p&&VirtualQuery((PTR)p,&m,sizeof(m))&&m.state==0x1000&&!(m.protect&0x101)&&(m.protect&0xee)&&p+n<=(up)m.base+m.size;}
static bool executable(up p){MBI m{};return VirtualQuery((PTR)p,&m,sizeof(m))&&m.state==0x1000&&!(m.protect&0x101)&&(m.protect&0xf0);}
static bool image_match(byte* b){__try{if(!readable((up)b,0x1000)||read<unsigned short>(b)!=0x5a4d)return false;u32 pe=read<u32>(b+0x3c);if(pe>0xe00||read<u32>(b+pe)!=0x4550||read<unsigned short>(b+pe+4)!=0x8664)return false;return read<u32>(b+pe+8)==stamp&&read<u32>(b+pe+24+56)==imageSize;}__except(1){return false;}}
static byte* findimage(){up at=0x10000,last=0;MBI m{};while(at<0x7fffffff0000ULL&&VirtualQuery((PTR)at,&m,sizeof(m))){up b=(up)m.allocation;if(b&&b!=last){last=b;if(image_match((byte*)b))return (byte*)b;}up next=(up)m.base+m.size;if(next<=at)break;at=next;}return nullptr;}
struct Native { u32 rva;u64 hash;};
static constexpr Native natives[]={
{0x04504480,0x6471F11FF69D8A77ULL},{0x04BF5050,0xE5D157829F6B52FEULL},{0x04A85110,0x8F49AC9944BF22DDULL},{0x04A89010,0x1A222320871FDED3ULL},{0x04A862E0,0xB9A1D69F41F0839EULL},{0x04A8A7E0,0x2BD8340A7E0612F6ULL},{0x04A8A780,0xC32047AEEAF9E21BULL},{0x04A93600,0xA8F21F3C1960BF50ULL},{0x04A94780,0x1B9107B9A2DDFF65ULL},{0x03C07510,0xD1F0E9882BD42914ULL},{0x03E85700,0x030EFF3E882056A7ULL},{0x03C155C0,0x53A80D1BF83F0785ULL},{0x03C0BD10,0x4F1ED7B7E7660CD7ULL},{0x03C07A90,0xF206D80B2D261FB3ULL},{0x04BCB6A0,0x05DEF27D30079634ULL},{0x03C0A460,0x6DEF2C9A2589560CULL},{0x03E867B0,0x2FAB58182347222AULL},{0x04A83F70,0x67AB7A0838693A63ULL},{0x04BCA980,0xACD84A9C13C36472ULL},{0x04BC94F0,0xF863094301664992ULL},{0x04BC9230,0xDD8467BEF78551EAULL},{0x03C15620,0x448FEFF7E78952C7ULL},{0x04A93B50,0x17C5DC7CEAB64580ULL},{0x04A839C0,0xD33613CFE552CF8AULL},{0x04A88110,0xFC9D0AD97D30A03CULL},{0x04A8F360,0x23E82748BCEE97B8ULL},{0x04A90310,0x322DBCF7D628E999ULL}};
static bool verify(Native n){__try{byte* p=base+n.rva;if(!executable((up)p))return false;for(int i=0;i<=28;i++){if(read<u32>(p+i)!=0x00107983)continue;for(int j=i+4;j<i+16&&j+2<=48;j++){byte* t=nullptr;if(p[j]==0x78)t=p+j+2+(signed char)p[j+1];else if(p[j]==0x0f&&p[j+1]==0x88&&j+6<=48)t=p+j+6+read<int>(p+j+2);if(!t)continue;if(t<base||t+24>base+imageSize)return false;for(int k=0;k<=14;k++)if((t[k]==0x48||t[k]==0x49)&&t[k+1]>=0xb8&&t[k+1]<=0xbf&&read<u64>(t+k+2)==n.hash)return true;return false;}return false;}return false;}__except(1){return false;}}
static constexpr int pat[]={0x56,0x48,0x83,0xec,0x30,0x48,0x8d,0x74,0x24,0x2c,0x48,0x89,0xf1,0xe8,-1,-1,-1,-1,0x8b,0x0e,0xe8,-1,-1,-1,-1,0x48,0x85,0xc0,0x74,-1,0x48,0x8b,0x80,0x78,0x03,0,0};
struct Result {u64 a,b;};
static unsigned activeNative=0,nativeCalls=0,modelQueries=0;
static Result call(unsigned i,int n=0,u64 a=0,u64 b=0,u64 c=0,u64 d=0,u64 e=0,u64 f=0,u64 g=0){
 activeNative=i;if(hostErrors59){RaiseException(0xe0590001UL,0,0,nullptr);return {};}if(i==0&&preflight59){preflight59=false;return {pedLo59,pedHi59};}
 v59::Native ctx{};ctx.arg_count=n;ctx.args[0]=a;ctx.args[1]=b;ctx.args[2]=c;ctx.args[3]=d;ctx.args[4]=e;ctx.args[5]=f;ctx.args[6]=g;
 ++nativeCalls;if(i==15)++modelQueries;int status=v59::invoke(host59,natives[i].hash,ctx);
 if(status){++hostErrors59;lastHostError59=status;RaiseException(0xe0590001UL,0,0,nullptr);return {};}
 return {ctx.returns[0],ctx.returns[1]};
}
static u32 bits(float x){return read<u32>(&x);}
static float asfloat(u32 x){return read<float>(&x);}
static u64 pack(float x,float y){return (u64)bits(x)|((u64)bits(y)<<32);}
static bool position_ok(Result r){float x=asfloat((u32)r.a),y=asfloat((u32)(r.a>>32)),z=asfloat((u32)r.b);return x>=-100000&&x<=100000&&y>=-100000&&y<=100000&&z>=-10000&&z<=10000&&(x!=0||y!=0||z!=0);}
static void lognum(const char* prefix,unsigned v){char b[160]{};unsigned n=0;while(prefix[n]&&n<140){b[n]=prefix[n];++n;}char d[12];unsigned k=0;do{d[k++]=char('0'+v%10);v/=10;}while(v);while(k)b[n++]=d[--k];log(b);}
static Handle handle(Result r){return {r.a,r.b};}
static bool yes(Result r){return (u32)r.a!=0;}
static unsigned detectReason=0;static EmergencyMemo emergencyMemo,playerEmergencyMemo;
struct Game {TickQueries cache;Handle cachedPed{};bool pedKnown=false;u64 now=0;void begin(u64 t){now=t;cache.begin();pedKnown=false;}Handle ped(){if(!pedKnown){cachedPed=handle(call(0));pedKnown=true;}return cachedPed;} Handle driven(){Handle p=ped();if(!p.valid()){detectReason=1;return {};}Handle v=handle(call(1,3,p.lo,p.hi,0));if(!v.valid()){detectReason=2;return {};}if(!exists(v)){detectReason=3;return {};}Handle driver=handle(call(2,3,v.lo,v.hi,0xffffffffu));if(!(driver==p)){detectReason=driver.valid()?4:7;return {};}if(!playerEmergencyMemo.get(v,now,[&]{if(yes(call(3,2,v.lo,v.hi))||(u32)call(4,2,v.lo,v.hi).a==18)return true; if(!verify(natives[15]))return false; u64 model=call(15,2,v.lo,v.hi).a; bool mapped=driverCandidate68(false,false,model); if(mapped)log("RP75 mapped police model accepted despite emergency classification; exact carrier validation still required"); return mapped;},100)){detectReason=5;return {};}detectReason=6;return v;}
 bool occupied(Handle h){return handle(call(2,3,h.lo,h.hi,0xffffffffu)).valid();}
 bool exists(Handle h){return cache.get(h,1,[&]{return yes(call(9,2,h.lo,h.hi));});}
 bool nearby(Handle h,unsigned range){Handle ped=this->ped();if(!ped.valid()||!exists(ped))return false;
 Result a=call(12,4,ped.lo,ped.hi,pack(0,0),bits(0)),b=call(12,4,h.lo,h.hi,pack(0,0),bits(0));
 if(!position_ok(a)||!position_ok(b))return false;
 return nearby_positions(asfloat((u32)a.a),asfloat((u32)(a.a>>32)),asfloat((u32)a.b),asfloat((u32)b.a),asfloat((u32)(b.a>>32)),asfloat((u32)b.b),(float)range);}
 bool lights(Handle h){return cache.get(h,2,[&]{return yes(call(5,2,h.lo,h.hi));});}bool sound(Handle h){return cache.get(h,4,[&]{return yes(call(6,2,h.lo,h.hi));});}
 bool engineRunning(Handle h){return yes(call(23,2,h.lo,h.hi));}
 void keepEngine(Handle h,bool b){call(22,3,h.lo,h.hi,b);}
 void mute(Handle h,bool b){call(7,3,h.lo,h.hi,b);cache.invalidate(h);}void special(Handle h,bool b){call(8,3,h.lo,h.hi,b);cache.invalidate(h);}void log(const char* s){::log(s);}
};
static State state;static Game game;static u64 nextTick=0, nextReport=0;static unsigned hookHits=0,readyHits=0,ticks=0,lastReason=99;static bool worldLogged=false;static Handle current{};static volatile long busy=0;static bool disabled=false;static u64 started;
extern "C" long _InterlockedCompareExchange(volatile long*,long,long);extern "C" long _InterlockedExchange(volatile long*,long);
#pragma intrinsic(_InterlockedCompareExchange,_InterlockedExchange)
#include "hud.hpp"
#include "siren_audio81.hpp"
static unsigned readyReason=0,worldCalls=0,skippedPositions=0;
// VISE's actual script bridge uses valid title TLS, a resource container and a
// running interpreter with a live program. It does not require pointer identity
// between the interpreter argument and TLS+0x1478 (v0.1's blocking check).
struct StickGame {
 float read(u32 action){return asfloat((u32)call(18,2,0,action).a);}
 void disable(u32 action){call(19,3,0,action,0);}
 void debounce(u32 action){call(20,2,0,action);++blipDebounces;}
};
static void updateStick(){if(!blipAvailable||!current.valid())return;StickGame pad;hold_stick(pad);++blipUpdates;}
static void cast(Handle h,float x,float y,float z,bool red,unsigned range,unsigned intensity){
 if(!intensity)return;
 Result v=call(12,4,h.lo,h.hi,pack(x,y),bits(z));if(!position_ok(v)){++skippedPositions;return;}
 RGB c=color_for(red,colorScheme);
 call(13,7,v.a,(u32)v.b,c.r,c.g,c.b,bits((float)range),bits(intensity/100.0f));
 ++worldCalls;
 if(!worldLogged){worldLogged=true;log("world-light native returned; visual result unverified");}}
static FlashClock playerClock;static ParkedTarget parked;static ParkedEngineKeep parkedEngine;static unsigned parkedBatches=0;
static GeometryMemo geometry;
// Cache only validated dimensions, keyed by the full 64-bit model hash.
struct ModelBounds {u64 model;Bounds b;};
static ModelBounds modelBounds[32]{};static unsigned cacheNext=0,boundsReads=0,boundsErrors=0;
static bool modelGeometry(Handle h,Bounds& out){
 u64 model=call(15,2,h.lo,h.hi).a;if(!model){++boundsErrors;return false;}
 for(const auto& e:modelBounds)if(e.model==model){out=e.b;return true;}
 Bounds b{};++boundsReads;call(16,3,model,(up)&b.lo,(up)&b.hi);
 if(!valid_bounds(b)){++boundsErrors;return false;}
 modelBounds[cacheNext++%32]={model,b};out=b;return true;
}
static FlagMemo aiFlags;
static unsigned aiFlagPositive=0,factoryRequests=0,factoryUnsupported=0,factoryObserved=0;
static bool aiLights(Handle h,u64 now){
 if(game.lights(h))return true;
 if(!aiFlagEnabled)return false;
 bool active=false;
 __try{active=aiFlags.get(h,now,[&]{return any_factory_pattern([&](u32 hash){return yes(call(17,3,h.lo,h.hi,hash));});});}
 __except(1){aiFlagEnabled=false;log("AI flag fallback fault; conventional detection retained");return false;}
 if(active)++aiFlagPositive;return active;
}
static bool exactCode(u32 rva,const byte* bytes,unsigned n){
 if(!executable((up)(base+rva))||!readable((up)(base+rva),n))return false;
 for(unsigned i=0;i<n;++i)if(base[rva+i]!=bytes[i])return false;
 return true;
}
static bool verifyModeReader(){
 static constexpr byte resolver[]={0x56,0x48,0x83,0xec,0x20,0xe8,0x46,0x5c,0x7e,0xff,0x48,0x85,0xc0,0x74,0x1e,0x48,0x89,0xc6,0x48,0x8b,0x00,0xba,0xdb,0xcd,0x23,0x94,0x48,0x89,0xf1,0xff,0x50,0x08,0x84,0xc0,0x74,0x09,0x48,0x89,0xf0,0x48,0x83,0xc4,0x20,0x5e,0xc3,0x31,0xf6,0xeb,0xf3};
 static constexpr byte getter[]={0x89,0xc8,0x25,0x0,0x0,0x3e,0x0,0x3d,0x0,0x0,0x4,0x0,0x75,0x3a,0x81,0xe1,0xff,0xff,0x1,0x0,0xf,0xaf,0xd,0xe9,0x3,0xd2,0x5,0x48,0x8b,0x5,0xee,0x3,0xd2,0x5,0x83,0xc1,0x1c,0xf,0xb7,0x4,0x48,0x48,0x3d,0xff,0xff,0x0,0x0,0x74,0x17,0x48,0x8b,0xd,0xe8,0x3,0xd2,0x5,0x48,0xf,0xaf,0x81,0xc8,0x1,0x0,0x0,0x48,0x3,0x81,0xc0,0x1,0x0,0x0,0xc3,0x31,0xc0,0xc3};
 return exactCode(0x00C51680,resolver,sizeof(resolver))&&exactCode(0x04E9DBE0,getter,sizeof(getter));
}
// Previously captured generic entity resolver and vehicle lighting getter.
// No persistent pointers; only call in accepted script context.
static up lightingComponent(Handle h){
 if(!modeReadEnabled||!h.valid())return 0;
 up e=((up(*)(const Handle*))(base+0x00C51680))(&h);
 if(!readable(e,0xa0))return 0;
 u32 id=read<u32>((PTR)(e+0x9c));
 if((id&0x003e0000u)!=0x00040000u)return 0;
 up c=((up(*)(u32))(base+0x04E9DBE0))(id);
 return readable(c,0x78)?c:0;
}
static unsigned actualPattern(Handle h){
 if(!modeReadEnabled)return 0xffffffffu;
 __try{up c=lightingComponent(h);return c?(read<byte>((PTR)(c+0x60))>>3)&7:0xffffffffu;}
 __except(1){modeReadEnabled=false;phaseProbeEnabled=false;log("lighting component reader fault; mode verification disabled");return 0xffffffffu;}
}

static FactoryChoice factoryChoice;static RestoreCheck restoreCheck;static PatternChirp pendingChirp;
static unsigned restoreRetries=0,restoreMatches=0,restoreUnconfirmed=0;
static Handle protectedCar{};static unsigned protectedStage=0,protectedPattern=0,guardWrites=0;
static bool guardLive=false,guardFault=false;
// This is a process-wide code branch in the player siren routine, not an audio
// patch. Only own it while a confirmed custom pattern is selected in a driven
// cruiser. Never overwrite unexpected bytes or another mod's patch.
static void setPatternGuard(bool want){
 if(want==guardLive||guardFault)return;
 __try{
  byte* p=base+horn_pattern_branch;
  if(!executable((up)p)||!readable((up)p,2)||!expected_branch(read<unsigned short>(p),guardLive)){
   guardFault=true;log("manual-siren pattern guard conflict or byte mismatch; no write; restart if previously active");return;
  }
  DWORD old=0;if(!VirtualProtect(p,2,0x40,&old)){log("pattern guard page protection failed; restart if previously active");if(!guardLive)guardFault=true;return;}
  unsigned short value=want?held_branch:stock_branch;
  // One 16-bit store (address is not guaranteed atomic across all CPUs).
  *reinterpret_cast<volatile unsigned short*>(p)=value;
  guardLive=want;++guardWrites;
  DWORD tmp=0;BOOL restored=VirtualProtect(p,2,old,&tmp);BOOL flushed=FlushInstructionCache(GetCurrentProcess(),p,2);
  if(!restored||!flushed)log("pattern guard protection/cache warning; restart game");
  log(want?"manual-siren pattern guard installed":"manual-siren pattern guard restored stock branch");
 }__except(1){guardFault=true;log("pattern guard fault; restart game");}
}
static void updatePatternGuard(){
 bool want=patternGuardEnabled&&factoryEnabled&&protect_pattern(current,protectedCar,state.stage,protectedStage,protectedPattern,current.valid()&&game.lights(current),state.restoring!=0);
 setPatternGuard(want);
}
static void requestFactory(unsigned p,bool initial){
 if(!yes(call(24,3,current.lo,current.hi,factory_patterns[p]))){++factoryUnsupported;restoreCheck.reset();pendingChirp.reset();lognum("factory pattern unavailable; retaining game choice: ",p);return;}
 // Set audio policy BEFORE requesting the pattern. Do not toggle lights again.
 if(initial)game.mute(current,state.stage==1);
 call(25,5,current.lo,current.hi,p,0,0);++factoryRequests;game.cache.invalidate(current);
 protectedCar=current;protectedStage=state.stage;protectedPattern=p;
 updatePatternGuard();
 lognum(initial?"factory pattern requested: ":"factory pattern restoration retry: ",p);
 if(yes(call(17,3,current.lo,current.hi,factory_patterns[p]))){++factoryObserved;log("requested factory group active immediately (not flash-phase proof)");}
}
static void updateFactory(u64 now){
 if(!factoryEnabled){pendingChirp.reset();return;}
 __try{
  bool on=current.valid()&&game.lights(current);
  unsigned desired=state.stage==1?factoryFirst:pursuit_pattern;
  if(pendingChirp.pattern)pendingChirp.valid(current,state.stage,desired,on,state.restoring!=0,now);
  if(!on||state.restoring||!(current==protectedCar)||state.stage!=protectedStage){protectedCar={};protectedStage=protectedPattern=0;}
  if(!restoreCheck.same(current,state.stage,desired,on,state.restoring!=0))restoreCheck.reset();
  unsigned p=factoryChoice.due(current,state.stage,on,state.restoring!=0,now,factoryFirst);
  if(p){restoreCheck.arm(current,state.stage,p,now);requestFactory(p,true);}
  if(pendingChirp.fastDue(now)&&pendingChirp.confirmed(actualPattern(current))&&toneEvent){SetEvent(toneEvent);log("manual pattern confirmed on fast path");}
  if(!restoreCheck.due(now))return;
  unsigned actual=actualPattern(current);
  // Unknown mode is not proof of a mismatch. No blind repeat writes.
  lognum("factory restore expected mode: ",restoreCheck.pattern);
  lognum("factory restore actual mode (4294967295=unknown): ",actual);
  auto action=restoreCheck.observe(now,actual);
  if(action==RestoreAction::Retry){++restoreRetries;requestFactory(desired,false);}
  else if(action==RestoreAction::Match){++restoreMatches;
   if(pendingChirp.confirmed(actual)&&toneEvent)SetEvent(toneEvent);
  }
  else if(action==RestoreAction::Unconfirmed){++restoreUnconfirmed;log("factory restore not confirmed; bounded checks ended");}
 }__except(1){factoryEnabled=false;restoreCheck.reset();pendingChirp.reset();log("factory selection fault; disabled for session; restart if abnormal");}
}
// Research preview 8: read bounded group records identified in RP7.
static unsigned phaseSamples=0;
static void capturePhase(u64 now);
static void codeLine(u32 rva,const byte* p,unsigned n){
 char line[96]{}; const char* digits="0123456789ABCDEF"; unsigned k=0;
 const char prefix[]="code ";for(unsigned i=0;i<5;++i)line[k++]=prefix[i];
 for(int i=7;i>=0;--i)line[k++]=digits[(rva>>(i*4))&15];line[k++]=':';line[k++]=' ';
 for(unsigned i=0;i<n;++i){byte v=p[i];line[k++]=digits[v>>4];line[k++]=digits[v&15];}
 log(line);
}
// Read PE exception table to identify a function range when available. This
// is offline-disassembly input, not evidence of what the function does.
static bool codeBounds(u32 rva,u32& lo,u32& hi){
 u32 pe=read<u32>(base+0x3c);if(pe>0xe00)return false;
 byte* opt=base+pe+24;if(!readable((up)opt,144)||read<unsigned short>(opt)!=0x20b)return false;
 if(read<u32>(opt+108)<4)return false;
 u32 table=read<u32>(opt+136),size=read<u32>(opt+140);
 if(!table||size<12||size%12||table>=imageSize||size>imageSize-table||size>32*1024*1024)return false;
 unsigned left=0,right=size/12;
 while(left<right){unsigned m=left+(right-left)/2;byte* row=base+table+12ULL*m;if(!readable((up)row,12))return false;
 u32 a=read<u32>(row),b=read<u32>(row+4);if(a>=b||b>imageSize)return false;
 if(rva<a)right=m;else if(rva>=b)left=m+1;else{lo=a;hi=b;return true;}}
 return false;
}
static void captureCodeRange(const char* label,u32 rva){
 log(label);lognum("code anchor rva: ",rva);
 if(rva>=imageSize||!executable((up)(base+rva))){log("code anchor unavailable");return;}
 u32 lo=rva,hi=rva+256;bool bounded=codeBounds(rva,lo,hi);
 if(!bounded){lo=rva;hi=rva+256;log("no unwind bounds; fixed candidate window");}
 else log("PE unwind function bounds found");
 // Hard cap; never read outside this mapped image or a readable code page.
 if(hi>imageSize)hi=imageSize;if(hi-lo>4096){lo=rva;hi=lo+4096;if(hi>imageSize)hi=imageSize;log("code range clipped to 4096 bytes");}
 lognum("code range start rva: ",lo);lognum("code range end rva exclusive: ",hi);
 for(u32 a=lo;a<hi;){unsigned n=hi-a>16?16:hi-a;if(!readable((up)(base+a),n)||!executable((up)(base+a))){log("code range ended at unreadable or non-executable page");break;}
 codeLine(a,base+a,n);a+=n;}
 log("code range end");
}
// Follow only direct E8/E9 instructions whose exact bytes were observed in RP6.
static void captureVerifiedCallee(const char* label,u32 site,u32 expected,const byte* observed){
 if((observed[0]!=0xe8&&observed[0]!=0xe9)||site>imageSize-5||!exactCode(site,observed,5)){log(label);log("dispatch branch bytes mismatch; skipped");return;}
 long long target=(long long)site+5+read<int>(base+site+1);
 if(target!=expected||target<0||target>=imageSize){log(label);log("dispatch branch target mismatch; skipped");return;}
 lognum("verified branch site rva: ",site);
 captureCodeRange(label,(u32)target);
}
static void capturePatternTable(){
 static constexpr byte lea[]={0x48,0x8d,0x05,0x53,0xe1,0xb8,0x04};
 constexpr u32 site=0x019B8156, table=0x065462B0;
 log("anchor: factory pattern identifier table");
 if(!exactCode(site,lea,sizeof(lea)) || (long long)site+7+read<int>(base+site+3)!=table || !readable((up)(base+table),20)){log("pattern table verification failed; skipped");return;}
 for(unsigned i=0;i<5;++i){lognum("pattern table index: ",i);codeLine(table+i*4,base+table+i*4,4);}
 log("pattern table end");
}
static void researchCode(){
 if(!phaseProbeConfigured||!modeReadEnabled)return;
 __try{
  static constexpr byte loop[]={0x8b,0x47,0x6c,0x48,0x85,0xc0,0x0f,0x84,0x3b,0x01,0x00,0x00,0x4c,0x8b,0x67,0x70};
  static constexpr byte lookup[]={0x85,0xc9,0x74,0x21,0x89,0xc9,0x48,0x89,0xd0,0x48,0xc1,0xe1,0x03,0x48,0x8d,0x0c,0x89,0x48,0x8b,0x50,0x08,0x44,0x39,0x42,0x10};
  phaseProbeEnabled=exactCode(0x0006CCB3,loop,sizeof(loop))&&exactCode(0x0006BD30,lookup,sizeof(lookup));
  log(phaseProbeEnabled?"group record layout signatures matched":"group record signatures mismatch; diagnostic disabled");
 }__except(1){phaseProbeEnabled=false;log("group signature read fault");}
}
// RP37: faster auxiliary-accented preset collection using verified stock Pattern 1 layout.
static unsigned layout55=0;
static up trialDef=0,trialPayload=0,trialComponent38=0,trialGroupArray38=0;
static unsigned trialSlot38=128,trialGroupCount52=0;
static long long qpcFreq38=0;
struct Cost38 {u64 total=0;unsigned count=0,peak=0;};
static Cost38 writeCost38{},roofCost38{},deckCost80{};
static long long clock38(){long long t=0;QueryPerformanceCounter(&t);return t;}
static void sample38(Cost38& cost,long long start){if(qpcFreq38<=0)return;long long elapsed=clock38()-start;if(elapsed<0)return;unsigned us=(unsigned)((elapsed*1000000LL)/qpcFreq38);cost.total+=us;++cost.count;if(us>cost.peak)cost.peak=us;}
static void reportCost38(const char* mean,const char* peak,const Cost38& cost){lognum(mean,cost.count?(unsigned)(cost.total/cost.count):0);lognum(peak,cost.peak);}
#include "handoff63.hpp"
#include "livery70.hpp"
#include "preset_capture73.hpp"
#include "focus71.hpp"
static Focus71 focus71;static unsigned focusLost71=0,focusGained71=0;
#include "orphan65.hpp"
static Orphan65 orphan65;static unsigned recovered65=0;
static LiveryRetry70 livery70;static unsigned liveryRecoveries70=0,roofRefreshes70=0;
static Handoff63 handoff63;static Handle reportedIsolated63{};
static bool trialDown=false,trialBlocked=false;
static Handle trialCar{};
static ParkedPattern62 parkedPattern62;
static bool parkedActive62=false;
static Handle playbackCar62(){return current.valid()?current:parkedActive62?parkedPattern62.car:Handle{};}
static unsigned playbackStage62(){return current.valid()?state.stage:parkedActive62?parkedPattern62.stage:0;}
static bool playbackRestoring62(){return current.valid()&&state.restoring;}
static unsigned trialStage=0;static u64 trialModel65=0;
static u64 stageStart=0,trialDeadline=0,curveStart51=0;
static unsigned target32=0,requestedOn57=0,requestedOff57=0;
static bool confirmed32=false;
#include "dvi_idle.hpp"
#include "pattern_preference69.hpp"
static PatternPreference69 preferred69;
static unsigned preset36=1,pending36=1,pulse36=0;
#include "auto_play.hpp"
static AutoPlay39 auto39;
static Handle checkedCar39{};
static bool supported39=false;
static ProfileRetry53 profileRetry53;
static unsigned trialMode39=0;
static bool censusDown41=false;
// ---- Florinida FR bridge (modification) ----
// FfrVibrantV1 only records FR's latest request behind a sequence counter; the
// VISE script tick consumes it. Status is published back the same way, keyed by
// vehicle handle so a preset mask is never reported for another car.
static inline void fenceFR(){__asm__ volatile("":::"memory");}
static volatile long commandLockFR=0,commandSeqFR=0,statusSeqFR=0,faultFR=0;
static volatile u64 commandLoFR=0,commandHiFR=0,commandTimeFR=0;
static volatile unsigned commandStageFR=0,commandPresetFR=0;
static volatile u64 statusLoFR=0,statusHiFR=0;static volatile int statusFR=0;
struct CommandFR{u64 lo,hi,time;unsigned stage,preset;};
static CommandFR liveFR{};
static Handle unsupportedFR{}; // refused by exact validation; kept while FR's stage is 0
static CensusOnceFR censusFR;
static unsigned gateFR=99,appliedStageFR=99;static int publishedFR=0x7fffffff;
static void readCommandFR(){
 for(int i=0;i<4;++i){long a=commandSeqFR;fenceFR();if(a&1)continue;
  CommandFR c{commandLoFR,commandHiFR,commandTimeFR,commandStageFR,commandPresetFR};fenceFR();
  if(a==commandSeqFR){liveFR=c;return;}
 } // torn read: keep the previous command; the 1.5 s stale check still applies
}
// Replaces the upstream siren stage machine. FR owns the light switch, N and F2;
// VIbrant mirrors the requested stage for the exact driven vehicle only and never
// writes mute, siren or light switches.
static void applyFR(u64 now){
 readCommandFR();
 Handle want{liveFR.lo,liveFR.hi};
 u64 age=now>liveFR.time?now-liveFR.time:0;
 unsigned gate=!liveFR.time?1u:age>1500?2u:liveFR.stage>2||liveFR.preset>presetCount36?3u:!want.valid()||!liveFR.stage||!liveFR.preset?4u:0u;
 Handle driven=want.valid()?game.driven():Handle{};
 current=want.valid()&&driven==want?driven:Handle{};
 if(!gate&&!current.valid())gate=5;
 unsigned stage=gate?0u:liveFR.stage;
 if(gate!=gateFR){gateFR=gate;lognum("FR command gate (0 apply,1 none,2 stale,3 invalid,4 release,5 not driver of requested vehicle): ",gate);}
 if(stage!=appliedStageFR){appliedStageFR=stage;lognum("FR applied stage: ",stage);}
 if(stage){unsigned idx=liveFR.preset-1;
  if(idx!=preferred69.selected){preferred69.selected=idx;lognum("FR requested preset (1-based): ",liveFR.preset);}
  // Same path as the upstream navigation: switches at the next off phase.
  if(trialStage&&idx!=pending36&&availablePreset55(layout55,idx))pending36=idx;
 }
 state.car=current;state.stage=stage;state.restoring=0;state.returning=false;
}
static void publishFR(){
 bool fault=!initialized59||disabled||hostErrors59||trialBlocked||!factoryEnabled||!modeReadEnabled||!phaseProbeEnabled;
 int s=0;Handle car=current;
 if(!fault&&car.valid()){
  int mask=0;if(supported39)for(unsigned i=0;i<presetCount36;++i)if(availablePreset55(layout55,i))mask|=1<<i;
  s=replyFR(state.stage!=0,checkedCar39==car,unsupportedFR==car,auto39.locked,supported39,profileRetry53.retried,mask);
 }
 _InterlockedExchange(&faultFR,fault?1:0);
 long q=statusSeqFR;statusSeqFR=q+1;fenceFR();statusLoFR=car.lo;statusHiFR=car.hi;statusFR=s;fenceFR();statusSeqFR=q+2;
 int shown=fault?-2:s;
 if(shown!=publishedFR){publishedFR=shown;lognum("FR status (0 pending, 4294967295 unsupported, 4294967294 unavailable, else preset mask): ",(unsigned)shown);}
}
#include "nav56.hpp"
static Nav56 nav56;static u64 nextNav56=0;static unsigned captured56=0,consumed56=0;
static void sampleNav56(u64 now){
 unsigned mode=(!disabled&&!trialBlocked&&current.valid()&&!state.restoring&&(keyFactory||keyPrevious))?(trialStage?1u:(!owns39&&state.stage==1?2u:0u)):0u;
 if(!mode){if(nav56.armed)nav56.reset();return;}
 if(now<nextNav56)return;nextNav56=now+8;
 DWORD owner=0;PTR window=GetForegroundWindow();bool focused=window&&GetWindowThreadProcessId(window,&owner)&&owner==processId;
 unsigned down=focused?((keyFactory&&(GetAsyncKeyState(key_end)&0x8000)?1u:0u)|(keyPrevious&&(GetAsyncKeyState(key_page_down)&0x8000)?2u:0u)):0u;
 unsigned before=nav56.count;nav56.sample(mode,focused,down,now);if(nav56.count>before)++captured56;nav56.expire(now);
}
static unsigned takeNav56(unsigned mode,u64 now){unsigned edge=nav56.take(mode,now);if(edge)++consumed56;return edge;}
static u64 nextGuard36=0,nextMode46=0;
static unsigned dviIdleTicks46=0,dviModeReads46=0,dviModeSkips46=0,dviRelaxedTicks46=0;
static bool stableDvi46(){return trialStage&&playbackCar62()==trialCar&&!playbackRestoring62()&&dviIdle46(curve42(preset36),trialStage==1,confirmed32,pending36==preset36,playbackStage62()==trialMode39);}
static u64 totalOn37=0,totalOff37=0,totalConfirm37=0;static unsigned onCount37=0,offCount37=0,confirmCount37=0;
static unsigned pulses36=0,checks36=0,maxDelay36=0,maxOverrun36=0,startModels36=0,startCalls36=0;
static u32 frames36[presetCount36][8][28]{};
static void prepare36(){u32 stock[28]{};for(unsigned j=0;j<28;++j)stock[j]=layouts55[layout55].stock[j];for(unsigned p=0;p<presetCount36;++p)for(unsigned i=0;i<presets36[p].count;++i){if(curve42(p))makeCurve42(stock,frames36[p][i],p);else makePulse36(stock,frames36[p][i],presets36[p].pulses[i].mask);if(layout55==alternateLow74)for(unsigned j=16;j<28;++j)frames36[p][i][j]=stock[j];}}
static u32 applied28[28]{};
static unsigned short appliedRate43=0x3c00;static bool appliedVerified65=false;
#include "memory_guard80.hpp"
static unsigned guardQueries80=0;
static bool rw55(up p,unsigned bytes,unsigned alignment=4){
 MBI m{};if(p&(alignment-1))return false;
 if(!optimize80){++guardQueries80;if(!readable(p,bytes))return false;++guardQueries80;return VirtualQuery((PTR)p,&m,sizeof(m))&&m.protect==4&&m.type==0x20000;}
 if(p<0x10000||p+bytes<p)return false;
 ++guardQueries80;
 return VirtualQuery((PTR)p,&m,sizeof(m))&&writableRegion80(p,bytes,m);
}
static bool rw28(up p){return rw55(p,4*layouts55[layout55].words);}
static const char* carrierReject72="none";
static unsigned carrierRow72=0;
static bool reject72(const char* why,unsigned row=0){carrierReject72=why;carrierRow72=row;return false;}
static void reportReject72(){log("RP75 carrier rejection detail:");log(carrierReject72);lognum("RP75 carrier rejected row (if applicable): ",carrierRow72);}
static bool validateDef38(up d,up& payload,unsigned short expectedRate){
 if(!readable(d,160)||read<u32>((PTR)(d+8))!=layouts55[layout55].type||read<u32>((PTR)(d+0x10))!=groupFor74(layout55)||read<u64>((PTR)(d+0x18))!=0x0268C00593B5FC21ULL)return reject72("descriptor identity");
 if(read<unsigned short>((PTR)(d+0x28))!=expectedRate)return reject72("playback rate mismatch");
 if(read<u32>((PTR)(d+0x90))!=layouts55[layout55].rows||read<u32>((PTR)(d+0x94))!=layouts55[layout55].rows)return reject72("emitter row count or capacity");
 up e=read<up>((PTR)(d+0x98));if(!readable(e,24ULL*layouts55[layout55].rows))return reject72("emitter row table not readable");
 up p=read<up>((PTR)(e+16));if(!rw28(p))return reject72("payload not contiguous writable private memory");
 for(unsigned j=0;j<layouts55[layout55].rows;++j){auto r=layout55==alternateLow74?SwapRow{altHash74[j],1u,j*4u}:rows28[rowLogical55(layout55,j)];up q=e+24ULL*j;
 if(read<u32>((PTR)q)!=r.hash)return reject72("emitter hash or order",j);
 if(read<u32>((PTR)(q+4))!=0)return reject72("emitter reserved field",j);
 if(read<u32>((PTR)(q+8))!=r.count||read<u32>((PTR)(q+12))!=r.count)return reject72("emitter word count or capacity",j);
 if(read<up>((PTR)(q+16))!=p+4*(layout55==alternateLow74?j:wordPhysical55(layout55,r.offset/4)))return reject72("emitter payload pointer layout",j);}
 payload=p;return true;
}
static bool locate28(Handle car,up& def,up& payload,unsigned short expectedRate){
 if(!car.valid()||!game.exists(car))return reject72("vehicle unavailable");
 up c=lightingComponent(car);if(!c)return reject72("lighting component unavailable");
 u32 n=read<u32>((PTR)(c+0x6c));up a=read<up>((PTR)(c+0x70));if(!groupCount52(n)||!readable(a,40ULL*n))return reject72("group array unavailable");
 unsigned hits=0,slot=128;def=0;payload=0;
 for(unsigned i=0;i<n;++i){up d=read<up>((PTR)(a+40ULL*i+8));if(!readable(d,160))continue;
 if(read<u32>((PTR)(d+8))!=layouts55[layout55].type||read<u32>((PTR)(d+0x10))!=groupFor74(layout55)||read<u64>((PTR)(d+0x18))!=0x0268C00593B5FC21ULL)continue;
 if(++hits!=1)return reject72("duplicate matching pursuit descriptor");if(!validateDef38(d,payload,expectedRate))return false;def=d;slot=i;
 }
 if(hits!=1)return reject72("pursuit descriptor absent");trialComponent38=c;trialGroupArray38=a;trialSlot38=slot;trialGroupCount52=n;return true;
}
static bool equalsWords80(up p,const u32* v){if(layout55==alternateLow74){for(unsigned j=0;j<47;++j)if(read<u32>((PTR)(p+4*j))!=altExpected74(j,v))return false;return true;}for(unsigned i=0;i<28;++i){unsigned j=wordPhysical55(layout55,i);if(j<layouts55[layout55].words&&read<u32>((PTR)(p+4*j))!=v[i])return false;}return true;}
static bool equals28(up p,const u32* v){return rw28(p)&&equalsWords80(p,v);}
// Read-only identification. A new live owner must independently validate the
// full descriptor and exact bytes/rate, not merely share a model or address.
static bool findCarrier65(Handle h,u64 model,up& d,up& p,const u32*& initial,unsigned short& rate){
 rate=layouts55[layout55].stockRate;initial=nullptr;
 if(locate28(h,d,p,layouts55[layout55].stockRate)){if(equals28(p,layouts55[layout55].stock)){initial=layouts55[layout55].stock;return true;}reject72("stock payload bytes differ");}
 const char* stockReject=carrierReject72;unsigned stockRow=carrierRow72;
 for(const auto& e:orphan65.entries){
  if(e.model!=model||e.profile!=layout55)continue;
  if(locate28(h,d,p,e.rate)&&equals28(p,e.words)){rate=e.rate;initial=e.words;return true;}
 }
 return reject72(stockReject,stockRow);
}
// Lowline has two captured primary descriptors and one alternate. Choose
// the live primary when active; never forcibly disable a competing group.
static bool selectCarrier74(Handle h,u64 model,up& d,up& p,const u32*& initial,unsigned short& rate){
 layout55=layoutIndex55(model);
 if(findCarrier65(h,model,d,p,initial,rate))return true;
 if(model!=capturedLow66)return false;
 bool primaryOn=yes(call(17,3,h.lo,h.hi,groupFor74(lowlinePrimary75)));
 bool alternateOn=yes(call(17,3,h.lo,h.hi,groupFor74(alternateLow74)));
 for(unsigned profile:lowlineOrder75(primaryOn,alternateOn).profiles){
  layout55=profile;
  if(findCarrier65(h,model,d,p,initial,rate)){
   log(profile==lowlinePrimary75?"RP75 alternate livery exact 24-row primary matched":"RP75 alternate Lowline 47-row profile matched; experimental bank mapping");return true;
  }
 }
 layout55=3;return false;
}
// A new model is never modified solely because it is an emergency vehicle.
// Check carrier availability and exact known descriptor + stock words, once on acquisition.
static bool compatible52(Handle h){
 __try{
  if(!verify(natives[15])||!verify(natives[26])){log("RP55 model or group setter signature unavailable; stock fallback");return false;}
  u64 model=call(15,2,h.lo,h.hi).a;
  lognum("RP55 vehicle model hash high decimal: ",(u32)(model>>32));
  lognum("RP55 vehicle model hash low decimal: ",(u32)model);
  if(!customModel68(model,exactCompatible52)){log("RP55 custom profile disabled for this model; stock fallback");return false;}
  layout55=layoutIndex55(model);
  if(model==buffalo52){log("RP55 known Buffalo profile; full layout validation required before writes");return true;}
  bool carrier=yes(call(24,3,h.lo,h.hi,factory_patterns[1]));
  up d=0,p=0;bool layout=carrier&&locate28(h,d,p,layouts55[layout55].stockRate);bool stock=layout&&equals28(p,layouts55[layout55].stock);
  const u32* initial=nullptr;unsigned short rate=0;bool recoverable=carrier&&!stock&&selectCarrier74(h,model,d,p,initial,rate);
  if(recoverable&&initial!=layouts55[layout55].stock)log("RP75 exact previously abandoned VIbrant payload detected; eligible for guarded reacquisition");
  bool ok=profileAccepted52(model,exactCompatible52,carrier,layout||recoverable,stock||recoverable);
  lognum("RP55 other model carrier available: ",carrier);lognum("RP55 other model exact layout: ",layout);lognum("RP55 other model exact stock payload: ",stock);
  lognum("RP55 selected layout index: ",layout55);
  log(ok?"RP55 exact captured profile detected; experimental custom compatibility":"RP55 unsupported vehicle profile; stock fallback; one settled retry");
  if(!ok&&carrier)reportReject72();
  return ok;
 }__except(1){log("RP55 read-only vehicle profile check failed; stock fallback");return false;}
}
// Re-resolve the handle and compare its component, group array, exact slot,
// complete 24-row descriptor layout and payload pointer. Never blindly write
// a cached address. A changed identity fails closed instead of searching again.
static bool same28(){
 if(!groupCount52(trialGroupCount52)||trialSlot38>=trialGroupCount52||!game.exists(trialCar))return false;
 up c=lightingComponent(trialCar);if(!c||c!=trialComponent38)return false;
 if(read<u32>((PTR)(c+0x6c))!=trialGroupCount52)return false;
 up a=read<up>((PTR)(c+0x70));if(a!=trialGroupArray38||!readable(a,trialGroupCount52*40ULL))return false;
 up d=read<up>((PTR)(a+40ULL*trialSlot38+8)),p=0;
 return d==trialDef&&validateDef38(d,p,appliedRate43)&&p==trialPayload;
}
static bool eligible28(){Handle h=playbackCar62();unsigned stage=playbackStage62();return h.valid()&&h==trialCar&&(stage==1||stage==2)&&!playbackRestoring62()&&game.exists(h)&&game.lights(h)&&(!parkedActive62||!game.occupied(h));}
static bool writeRaw38(const u32* desired,unsigned short rate){
 if(!same28()||!(optimize80?equalsWords80(trialPayload,applied28):equals28(trialPayload,applied28)))return false;
 if(rate!=layouts55[layout55].stockRate&&rate!=0x3c00&&rate!=0x3800&&rate!=0x3500&&rate!=0x3600)return false;
 // Require a writable private definition before touching the rate; never change page protection.
 if(rate!=appliedRate43&&!rw55(trialDef+0x28,2,2))return false;
 appliedVerified65=false;
 if(layout55==alternateLow74){for(unsigned j=0;j<47;++j){unsigned i=altLogicalIndex74(j);if(i<16&&desired[i]!=applied28[i])*(volatile u32*)(trialPayload+4*j)=desired[i];}for(unsigned i=0;i<28;++i)applied28[i]=desired[i];}else for(unsigned i:indices28){unsigned j=wordPhysical55(layout55,i);if(j<layouts55[layout55].words&&desired[i]!=applied28[i]){*(volatile u32*)(trialPayload+4*j)=desired[i];applied28[i]=desired[i];}}
 if(rate!=appliedRate43){*(volatile unsigned short*)(trialDef+0x28)=rate;appliedRate43=rate;lognum("RP55 native rate binary16: ",rate);}
 appliedVerified65=equals28(trialPayload,desired)&&read<unsigned short>((PTR)(trialDef+0x28))==rate;return appliedVerified65;
}
static bool write28(const u32* desired,unsigned short rate){auto t=clock38();bool ok=writeRaw38(desired,rate);sample38(writeCost38,t);return ok;}
// RP31: refresh only the roof group while factory mode remains 1.
static u32 roof31(){return groupFor74(layout55);}
static bool conflict74(Handle h){return layout55==alternateLow74&&yes(call(17,3,h.lo,h.hi,0xC84B7B84u));}
static bool roofActive31(){Handle h=playbackCar62();return h.valid()&&yes(call(17,3,h.lo,h.hi,roof31()));}
static bool roofFlags38(bool expected){
 Handle h=playbackCar62();if(!h.valid()||!yes(call(17,3,h.lo,h.hi,factory_patterns[1]))||conflict74(h))return false;
 constexpr u32 other[]={0xAF0295EA,0x3DDD5275,0x1B56E8B8};
 for(u32 id:other)if(yes(call(17,3,h.lo,h.hi,id)))return false;
 return roofActive31()==expected;
}
static bool roofOnly31(bool expected){return actualPattern(playbackCar62())==1&&roofFlags38(expected);}
static bool setRoof31(bool on){
 Handle h=playbackCar62();if(!eligible28()||actualPattern(h)!=1||!verify(natives[26])||conflict74(h))return false;
 auto t=clock38();call(26,6,h.lo,h.hi,roof31(),on,0,0);sample38(roofCost38,t);
 return true;
}
// Restore on the old owner, not the new playback target. No cached-pointer
// writes if the owner disappeared. Rebind only the same exact allocation.
static Restore63 restoreOwner63(){
 if(!trialCar.valid()||!trialDef||!trialPayload)return Restore63::Unresolved;
 if(!game.exists(trialCar))return Restore63::OwnerGone;
 if(same28()&&equals28(trialPayload,applied28))return write28(layouts55[layout55].stock,layouts55[layout55].stockRate)?Restore63::Restored:Restore63::WriteFailed;
 log("RP75 old owner strict restore guard changed; re-resolving read-only");
 if(call(15,2,trialCar.lo,trialCar.hi).a!=trialModel65)return Restore63::Unresolved;
 up d=0,p=0;bool found=locate28(trialCar,d,p,appliedRate43);
 if(rebind63(true,found,d==trialDef,p==trialPayload,found&&p==trialPayload&&equals28(p,applied28))){
  log("RP75 old owner exact allocation rebound for restore");
  return write28(layouts55[layout55].stock,layouts55[layout55].stockRate)?Restore63::Restored:Restore63::WriteFailed;
 }
 // The engine can replace/reset the old carrier during unloading. Verify its
 // live stock state without writing to an old allocation or adopting new bytes.
 d=p=0;if(locate28(trialCar,d,p,layouts55[layout55].stockRate)&&equals28(p,layouts55[layout55].stock))return Restore63::AlreadyStock;
 return Restore63::Unresolved;
}
static bool refreshOld63(){
 Handle h=trialCar;if(!h.valid()||!game.exists(h)||game.occupied(h)||!game.lights(h)||actualPattern(h)!=1||!verify(natives[26])||!same28()||!equals28(trialPayload,layouts55[layout55].stock))return false;
 if(!yes(call(17,3,h.lo,h.hi,factory_patterns[1]))||conflict74(h))return false;
 constexpr u32 other[]={0xAF0295EA,0x3DDD5275,0x1B56E8B8};for(u32 id:other)if(yes(call(17,3,h.lo,h.hi,id)))return false;
 if(yes(call(17,3,h.lo,h.hi,roof31())))call(26,6,h.lo,h.hi,roof31(),0,0,0);
 call(26,6,h.lo,h.hi,roof31(),1,0,0);return yes(call(17,3,h.lo,h.hi,roof31()));
}
#include "deck_live78.hpp"
static void deckPhase80(bool on){if(!deck78.bank)return;auto t=clock38();deck78.phase(on);sample38(deckCost80,t);}
static void end28(const char* reason){
 deck78.stop();
 log(reason);auto39.defer(GetTickCount64());Handle old=trialCar;bool transfer=!(playbackCar62()==old);Restore63 result=restoreOwner63();bool restored=result==Restore63::Restored;bool visual=false;
 lognum("RP55 completed pulses: ",pulses36);lognum("RP55 periodic layout checks: ",checks36);lognum("RP55 max flag confirmation ms: ",maxDelay36);lognum("RP55 max confirmed hold overrun ms: ",maxOverrun36);lognum("RP55 model queries: ",modelQueries-startModels36);lognum("RP55 native calls: ",nativeCalls-startCalls36);
 lognum("RP55 mean confirmed on hold ms: ",onCount37?(unsigned)(totalOn37/onCount37):0);lognum("RP55 mean confirmed off hold ms: ",offCount37?(unsigned)(totalOff37/offCount37):0);lognum("RP55 mean flag confirmation ms: ",confirmCount37?(unsigned)(totalConfirm37/confirmCount37):0);
 reportCost38("RP55 mean guarded write us: ","RP55 peak guarded write us: ",writeCost38);reportCost38("RP55 mean roof setter us: ","RP55 peak roof setter us: ",roofCost38);
 if(restored){
  log("RP55 ORIGINAL PAYLOAD AND RATE RESTORED (readback verified)");
  if(eligible28()&&playbackStage62()==trialMode39&&actualPattern(playbackCar62())==1){
   if(roofActive31())setRoof31(false);
   if(setRoof31(true))visual=roofOnly31(true);
  }else if(transfer)visual=refreshOld63();
  log(visual?"RP55 stock roof group flag restored; visual state unverified":"RP55 stock bytes restored; cycle lights if visual state persists");
 }else if(result==Restore63::AlreadyStock)log("RP75 old live carrier already stock (readback verified; no stale write)");
 else if(result==Restore63::OwnerGone){
  // A despawn can leave a shared definition modified. Preserve the exact last
  // expected state, never a pointer, for later independently validated recovery.
  if(appliedVerified65&&trialModel65){orphan65.remember(trialModel65,appliedRate43,applied28,layout55);log("RP75 old vehicle gone; saved last applied payload/rate for guarded recovery; no stale write");}else log("RP75 old vehicle gone; no verified payload to save; no stale write");
 }
 else if(result==Restore63::Unresolved){
  if(appliedVerified65&&trialModel65)orphan65.remember(trialModel65,appliedRate43,applied28,layout55);
  log("RP75 old live carrier restore unconfirmed; isolate pending exact live revalidation; no stale write");
  livery70.reset();
 }
 else log("RP75 restore write/readback failed; RESTART GAME");
 trialBlocked=!handoff63.finish(old,result);
 trialStage=0;trialDef=trialPayload=trialComponent38=trialGroupArray38=0;trialSlot38=128;trialGroupCount52=0;trialCar={};restoreCheck.reset();nav56.reset();padChord51.reset();
 if(transfer||!restored||layout55==3||layout55==alternateLow74||layout55==lowlinePrimary75){checkedCar39={};supported39=false;profileRetry53.reset();}
 if(trialBlocked)log("RP75 safety stop; RESTART GAME");else log("RP75 next acquisition requires verified stock or exact abandoned VIbrant payload");
}
// One census per car and stage; no writes to non-roof lighting definitions.
static Handle censusCar40{}; static unsigned censusStages40=0;
static PresetCapture73 presetCapture73;
static void census40(){
 if(!(censusCar40==current)){censusCar40=current;censusStages40=0;}
 if(censusStages40&(1u<<state.stage))return;
 censusStages40|=1u<<state.stage;
 lognum("RP55 CENSUS stage: ",state.stage);
 lognum("RP55 CENSUS actual factory mode: ",actualPattern(current));
 u64 model=verify(natives[15])?call(15,2,current.lo,current.hi).a:0;
 lognum("RP55 CENSUS model high decimal: ",(u32)(model>>32));lognum("RP55 CENSUS model low decimal: ",(u32)model);
 up c=lightingComponent(current);if(!c){log("RP55 CENSUS component unavailable");return;}
 unsigned groups=read<u32>((PTR)(c+0x6c));lognum("RP55 CENSUS group count: ",groups);
 up a=read<up>((PTR)(c+0x70));if(!groupCount52(groups)||!readable(a,40ULL*groups)){log("RP55 CENSUS unsupported group array");return;}
 batchingReport=true;
 for(unsigned i=0;i<groups;++i){
  up g=a+40ULL*i,d=read<up>((PTR)(g+8));if(!readable(d,160))continue;
  u32 id=read<u32>((PTR)(d+0x10));if(!id)continue;
  bool active=yes(call(17,3,current.lo,current.hi,id));
  lognum("RP55 group slot: ",i);lognum("RP55 group hash decimal: ",id);lognum("RP55 group active: ",active);
  // Include inactive groups too: other models may use different roof identifiers.
  lognum("RP55 descriptor type decimal: ",read<u32>((PTR)(d+8)));
  lognum("RP55 descriptor family high decimal: ",(u32)(read<u64>((PTR)(d+0x18))>>32));
  lognum("RP55 descriptor family low decimal: ",(u32)read<u64>((PTR)(d+0x18)));
  lognum("RP55 descriptor rate binary16: ",read<unsigned short>((PTR)(d+0x28)));
  for(unsigned j=0;j<40;j+=16)codeLine(j,(const byte*)(g+j),j==32?8:16);
  for(unsigned j=0;j<160;j+=16)codeLine(j,(const byte*)(d+j),16);
  unsigned n=read<u32>((PTR)(d+0x90)),cap=read<u32>((PTR)(d+0x94));up e=read<up>((PTR)(d+0x98));
  lognum("RP55 emitter count: ",n);if(!n||n>64||cap<n||cap>64||!readable(e,24ULL*n))continue;
  for(unsigned j=0;j<n;++j){up q=e+24ULL*j;unsigned k=read<u32>((PTR)(q+8)),kc=read<u32>((PTR)(q+12));up v=read<up>((PTR)(q+16));
   if(!k||k>8||kc<k||kc>16||!readable(v,4ULL*k))continue;
   lognum("RP55 emitter row: ",j);
   lognum("RP55 emitter hash decimal: ",read<u32>((PTR)q));
   lognum("RP55 emitter word count: ",k);
   lognum("RP55 emitter word capacity: ",kc);
   for(unsigned z=0;z<k;++z)codeLine(z*4,(const byte*)(v+4ULL*z),4);
  }
 }
 batchingReport=false;flushReport();log("RP55 CENSUS end; read only");
}
// FR, read only. R11's Montagne had the carrier, but no descriptor carried profile 6's type, group and
// family together. After a stage's settled retry fails, one line per readable descriptor shows which
// field differs, once per car and stage. Nothing here feeds validation, matching or writes.
static void groupLineFR(unsigned slot,u32 type,u32 id,u64 family,unsigned rate,u32 rows,u32 cap,bool active){
 const unsigned match=(type==layouts55[montagneB76].type?4u:0u)|(id==groupFor74(montagneB76)?2u:0u)|(family==0x0268C00593B5FC21ULL?1u:0u);
 char line[160]{};unsigned k=0;
 const auto add=[&](const char* name,u64 v,unsigned digits){
  while(*name)line[k++]=*name++;
  for(unsigned s=digits*4;s;){s-=4;line[k++]="0123456789ABCDEF"[(v>>s)&15];}
 };
 add("FR Montagne slot ",slot,2);add(" type ",type,8);add(" group ",id,8);add(" family ",family,16);add(" rate ",rate,4);
 add(" rows ",rows,8);add("/",cap,8);add(" active ",active,1);add(" match ",match,1);
 log(line);
}
static void censusMontagneFR(Handle h,unsigned stage){
 __try{
  if(!(h==current)||!verify(natives[15])||call(15,2,h.lo,h.hi).a!=montagneModel76)return;
  const up c=lightingComponent(h);if(!c){log("FR Montagne census: lighting component unavailable");return;}
  const unsigned n=read<u32>((PTR)(c+0x6c));const up a=read<up>((PTR)(c+0x70));
  if(!groupCount52(n)||!readable(a,40ULL*n)){log("FR Montagne census: group array unavailable");return;}
  if(!censusFR.take(h,stage))return;
  batchingReport=true;
  log("FR Montagne census, read only; hex; match bits 4 type, 2 group, 1 family; 7 is the profile's descriptor");
  lognum("FR Montagne census stage: ",stage);lognum("FR Montagne census factory mode (4294967295=unknown): ",actualPattern(h));
  lognum("FR Montagne census groups: ",n);
  unsigned unreadable=0;
  for(unsigned i=0;i<n;++i){
   const up d=read<up>((PTR)(a+40ULL*i+8));if(!readable(d,160)){++unreadable;continue;}
   const u32 type=read<u32>((PTR)(d+8)),id=read<u32>((PTR)(d+0x10)),rows=read<u32>((PTR)(d+0x90)),cap=read<u32>((PTR)(d+0x94));
   const u64 family=read<u64>((PTR)(d+0x18));const unsigned rate=read<unsigned short>((PTR)(d+0x28));
   groupLineFR(i,type,id,family,rate,rows,cap,id&&yes(call(17,3,h.lo,h.hi,id)));
  }
  lognum("FR Montagne census unreadable descriptors: ",unreadable);
  batchingReport=false;flushReport();
 }__except(1){batchingReport=false;flushReport();log("FR Montagne census interrupted; native lighting retained");}
}
// One bounded automatic read-only capture per failing Lowline episode, only
// while the player is seated in stock pursuit mode. No new lighting writes.
static void captureMissingLowline73(Handle target,unsigned stage,u64 model){
 if(model!=capturedLow66||!(target==current)||parkedActive62||stage!=2||trialStage)return;
 if(!presetCapture73.allow(target,stage,actualPattern(target)))return;
 log("RP75 automatic failing Lowline stock pursuit census");
 __try{censusStages40=0;census40();}__except(1){batchingReport=false;flushReport();log("RP75 automatic read-only census interrupted");}
}
// Acknowledge only observed flags; retain minimum on/off holds and all guards.
static bool acknowledge58(bool expected){
 if(!roofFlags38(expected))return false;
 u64 ack=GetTickCount64();unsigned delay=(unsigned)(ack-stageStart);
 if(delay>maxDelay36)maxDelay36=delay;totalConfirm37+=delay;++confirmCount37;
 confirmed32=true;trialDeadline=deadline42(stageStart,ack,target32,expected?30:20);stageStart=ack;nextGuard36=ack+500;return true;
}
static void step28(unsigned stage,unsigned duration){nextMode46=0;trialStage=stage;stageStart=GetTickCount64();if(stage==1)curveStart51=stageStart;target32=duration;if(stage==1)requestedOn57=duration;else requestedOff57=duration;trialDeadline=stageStart+duration;confirmed32=false;}
// The hot path polls eligibility and mode. Full scans occur at transitions before
// any payload write, plus a periodic check during a long hold. No cached blind writes.
static void capturePhase(u64 now){
 owns39=false;
 if(!trialStage)padChord51.reset();
 if(!phaseProbeEnabled||trialBlocked)return;
 DWORD owner=0;PTR window=GetForegroundWindow();bool focused=window&&GetWindowThreadProcessId(window,&owner)&&owner==processId;
 auto focusEdge71=focus71.observe(focused);
 if(focusEdge71!=Focus71::None){
  nav56.reset();padChord51.reset();nextMode46=0;nextGuard36=0;
  if(focusEdge71==Focus71::Lost){++focusLost71;log("RP75 focus lost; retain guarded playback; shortcuts suspended");}
  else{++focusGained71;log("RP75 focus returned; revalidate active carrier or retry exact acquisition");
   if(focus71.retryOnReturn(focusEdge71,trialStage!=0,trialBlocked)){auto39.reset();checkedCar39={};supported39=false;profileRetry53.reset();livery70.reset();}
  }
 }
 // FR: no Ctrl+F9 stock/custom toggle or Ctrl+F10 census key; FR stage 0 releases.
 if(trialStage){
  owns39=true;
  if(!eligible28()){end28("RP55 paused: vehicle or siren transition");auto39.reset();return;}
  if(focusEdge71==Focus71::Gained&&(!same28()||!equals28(trialPayload,applied28)||actualPattern(playbackCar62())!=1||(confirmed32&&!roofFlags38(trialStage==1)))){
   end28("RP75 focus return: live carrier changed; guarded reacquisition");auto39.reset();checkedCar39={};supported39=false;profileRetry53.reset();livery70.reset();return;
  }
  unsigned edge=0; // FR: presets arrive only through FfrVibrantV1 (applyFR sets pending36)
  bool idle=stableDvi46();if(idle)++dviIdleTicks46;
  bool quietHold=confirmed32&&now<trialDeadline&&pending36==preset36&&playbackStage62()==trialMode39;
  if(dviModeDue46(idle||quietHold,edge!=0,now,nextMode46,nextGuard36)){
   if(curve42(preset36))++dviModeReads46;
   unsigned actual=actualPattern(playbackCar62());nextMode46=now+dviModePollMs46;
   if(actual!=1){lognum("RP55 interrupted actual factory mode: ",actual);end28("RP55 interrupted: game changed factory mode");auto39.defer(now);return;}
  }else if(curve42(preset36))++dviModeSkips46;
  if(playbackStage62()!=trialMode39){
   if(!same28()||!equals28(trialPayload,applied28)||!roofFlags38(trialStage==1)){end28("RP55 stage change reset roof flags; reacquire");auto39.reset();return;}
   trialMode39=playbackStage62();if(current.valid())parkedPattern62.remember(current,trialMode39);log("RP55 same-carrier stage change; playback retained");
  }
  auto39.healthy(now);
  if(edge){pending36=preferred69.navigate(layout55,pending36,(edge&1)!=0);}
  bool expected=trialStage==1;
  if(!confirmed32){
   if(!acknowledge58(expected)&&now>=stageStart+500)end28("RP55 group acknowledgement timeout");return;
  }
  // Native curves run continuously. Only refresh when changing presets;
  // preserve periodic identity/payload checks while the game animates.
  trialDeadline=switchDeadline56(trialDeadline,stageStart,expected,pending36!=preset36);
  if(expected&&curve42(preset36)&&pending36==preset36&&now>=trialDeadline)trialDeadline=now+1000;
  if(now<trialDeadline){
   if(now>=nextGuard36){nextGuard36=now+500;++checks36;if(!same28()||!equals28(trialPayload,applied28)||!roofFlags38(expected))end28("RP55 interrupted: periodic guard failed");}
   return;
  }
  unsigned over=(unsigned)(now-trialDeadline);if(over>maxOverrun36)maxOverrun36=over;
  if(!roofFlags38(expected)){end28("RP55 interrupted: group flags changed");return;}
  if(expected){totalOn37+=now-stageStart;++onCount37;
   ++pulses36;unsigned gap=offHold49(preset36,pulse36,speedPercent41);
   if(!setRoof31(false)){end28("RP55 disable rejected");return;}
   deckPhase80(false);pulse36=(pulse36+1)%presets36[preset36].count;step28(2,gap);return;
  }
  totalOff37+=now-stageStart;++offCount37;
  if(preset36!=pending36){preset36=pending36;pulse36=0;log("RP55 selected preset:");log(presets36[preset36].name);if(patternSound&&toneEvent)SetEvent(toneEvent);}
  if(!write28(frames36[preset36][pulse36],rate44(preset36))){end28("RP55 assignment edit rejected");return;}
  if(!setRoof31(true)){end28("RP55 enable rejected");return;}
  deckPhase80(true);step28(1,curve42(preset36)?1600:onHold49(preset36,pulse36,speedPercent41,alternateOnMs49));return;
 }
 Handle target=playbackCar62();unsigned targetStage=playbackStage62();
 if(!target.valid()){presetCapture73.reset();checkedCar39={};supported39=false;profileRetry53.reset();livery70.reset();unsupportedFR={};}
 // FR stage 0 after a refusal or an unsettled check: the next activation validates from the start.
 else if(!targetStage&&(!supported39||unsupportedFR==target)){checkedCar39={};supported39=false;}
 if(!customEnabled39||!factoryEnabled||!modeReadEnabled||!target.valid()||targetStage<1||targetStage>2||playbackRestoring62()||!game.lights(target)){auto39.reset();profileRetry53.reset();return;}
 if(!focused)return; // Do not spend recovery attempts or force a new carrier in background.
 if(handoff63.blocked(target)){
  if(!(reportedIsolated63==target)){reportedIsolated63=target;log("RP75 isolated old vehicle; bounded read-only live carrier revalidation");}
  if(!livery70.due(target,targetStage,now,focused,parkedActive62))return;
  bool live=game.exists(target);u64 model=live?call(15,2,target.lo,target.hi).a:0;
  bool mapped=customModel68(model,exactCompatible52);up d=0,p=0;const u32* initial=nullptr;unsigned short rate=0;
  bool exact=false;if(mapped){layout55=layoutIndex55(model);exact=yes(call(24,3,target.lo,target.hi,factory_patterns[1]))&&selectCarrier74(target,model,d,p,initial,rate);}
  if(!releaseIsolated70(handoff63.fatal,live,mapped,exact)||!handoff63.releaseVerified(target)){log("RP75 isolated carrier still incompatible; no write");if(mapped&&yes(call(24,3,target.lo,target.hi,factory_patterns[1])))reportReject72();if(live&&mapped&&!exact&&!handoff63.fatal)captureMissingLowline73(target,targetStage,model);return;}
  presetCapture73.reset();++liveryRecoveries70;log("RP75 live carrier independently revalidated; isolation released; reacquire preferred pattern");
  checkedCar39={};supported39=false;profileRetry53.reset();auto39.reset();livery70.reset();
 }
 reportedIsolated63={};
 if(!(checkedCar39==target)){checkedCar39=target;unsupportedFR={};supported39=compatible52(target);profileRetry53.begin(target,targetStage,now);auto39.reset();}
 if(!supported39){
  if(!parkedActive62&&focused&&profileRetry53.ready(target,targetStage,now)){
   log("RP55 settled stock mode: one compatibility retry");supported39=compatible52(target);
   if(!supported39){unsupportedFR=target;censusMontagneFR(target,targetStage);}
   if(!supported39&&exactCompatible52&&autoCensus56){__try{census40();}__except(1){batchingReport=false;flushReport();log("RP55 automatic read-only census interrupted");}}
  }
  if(!supported39){if(!parkedActive62&&targetStage==2&&layout55==3&&presetCapture73.pending(target)&&livery70.due(target,targetStage,now,focused,parkedActive62))captureMissingLowline73(target,targetStage,call(15,2,target.lo,target.hi).a);return;}
 }
 auto39.observe(target,targetStage,now);
 if(!auto39.locked)unsupportedFR={}; // still trying: a later lock without a refusal reads as unavailable
 if(auto39.locked){if(!auto39.fallbackReported){auto39.fallbackReported=true;log("RP55 recovery budget exhausted; stock fallback; retries after FR stage 0 or lights off");if(!parkedActive62)factoryChoice.manual(target,targetStage,now);if(!parkedActive62&&exactCompatible52&&autoCensus56){__try{census40();}__except(1){batchingReport=false;flushReport();log("RP55 fallback read-only census interrupted");}}}return;}
 owns39=true;
 if(!focused||!auto39.due(now))return;
 unsigned mode=actualPattern(target);
 if(mode==1&&layouts55[layout55].model==capturedLow66&&(layout55==alternateLow74||layout55==lowlinePrimary75)){
  bool primaryOn=yes(call(17,3,target.lo,target.hi,groupFor74(lowlinePrimary75)));
  bool alternateOn=yes(call(17,3,target.lo,target.hi,groupFor74(alternateLow74)));
  if(lowlineReselect75(layout55,primaryOn,alternateOn)){
   unsigned old=layout55;up d=0,p=0;const u32* initial=nullptr;unsigned short rate=0;
   u64 model=call(15,2,target.lo,target.hi).a;
   if(model!=capturedLow66||!selectCarrier74(target,model,d,p,initial,rate)){layout55=old;auto39.attempt(now);log("RP75 alternate carrier revalidation failed; no write");return;}
   if(old!=layout55){lognum("RP75 live group selection changed to profile: ",layout55);}
  }
 }
 if(mode==1&&conflict74(target)){auto39.attempt(now);log("RP75 conflicting Lowline lighting group active; no forced enable");return;}
 if(mode==0xffffffffu){auto39.attempt(now);log("RP55 unknown factory mode; no write");return;}
 if(mode!=1||!roofFlags38(true)){
  if(parkedActive62){auto39.attempt(now);log("RP75 parked carrier changed; no forced factory selection");return;}
  if(!yes(call(24,3,target.lo,target.hi,factory_patterns[1]))){auto39.locked=true;owns39=false;unsupportedFR=target;log("RP55 carrier unavailable; stock fallback");return;}
  // Factory mode 1 can survive a livery/mode transition with its roof group
  // disabled. Re-selecting mode 1 alone can be a no-op. Only refresh the
  // missing roof flag on an independently exact live carrier.
  if(mode==1&&yes(call(17,3,target.lo,target.hi,factory_patterns[1]))&&!roofActive31()){
   constexpr u32 other70[]={0xAF0295EA,0x3DDD5275,0x1B56E8B8};bool othersOff=!conflict74(target);for(u32 id:other70)if(yes(call(17,3,target.lo,target.hi,id)))othersOff=false;
   u64 model=call(15,2,target.lo,target.hi).a;up d=0,p=0;const u32* initial=nullptr;unsigned short rate=0;
   bool exact=othersOff&&customModel68(model,exactCompatible52)&&model==layouts55[layout55].model&&findCarrier65(target,model,d,p,initial,rate)&&verify(natives[26]);
   if(refreshMissingRoof70(mode,true,othersOff,false,exact)){auto39.attempt(now);call(26,6,target.lo,target.hi,roof31(),1,0,0);++roofRefreshes70;log("RP75 verified mode 1 roof flag refresh; wait for acknowledgement");return;}
  }
  auto39.attempt(now);lognum("RP55 selecting custom base; previous mode: ",mode);requestFactory(1,false);return;
 }
 up d=0,p=0;const u32* initial65=nullptr;unsigned short rate65=0;u64 model65=call(15,2,target.lo,target.hi).a;if(!customModel68(model65,exactCompatible52)||model65!=layouts55[layout55].model||!findCarrier65(target,model65,d,p,initial65,rate65)){auto39.locked=true;owns39=false;unsupportedFR=target;if(!parkedActive62)factoryChoice.manual(target,targetStage,now);log("RP55 rejected: exact pattern 1 layout/payload mismatch; stock fallback");reportReject72();if(!parkedActive62&&exactCompatible52&&autoCensus56){__try{census40();}__except(1){batchingReport=false;flushReport();log("RP55 acquisition census interrupted");}}return;}
 presetCapture73.reset();auto39.started(now);trialMode39=targetStage;
 trialCar=target;trialModel65=model65;trialDef=d;trialPayload=p;appliedRate43=rate65;for(unsigned i=0;i<28;++i)applied28[i]=initial65[i];appliedVerified65=true;
 if(initial65!=layouts55[layout55].stock){++recovered65;log("RP75 recovered exact abandoned VIbrant payload; next write uses live identity guard; stock restoration retained");}
 QueryPerformanceFrequency(&qpcFreq38);writeCost38={};roofCost38={};deckCost80={};prepare36();preset36=preferred69.effective(layout55);if(preset36!=preferred69.selected)log("RP75 preferred preset unavailable on this lightbar; temporary compatible preset; preference retained");pulse36=0;pending36=preset36;nav56.reset();pulses36=checks36=maxDelay36=maxOverrun36=0;startModels36=modelQueries;startCalls36=nativeCalls;totalOn37=totalOff37=totalConfirm37=0;onCount37=offCount37=confirmCount37=0;
 restoreCheck.reset();pendingChirp.reset();log("RP55 start; selected preset:");log(presets36[preset36].name);++phaseSamples;
 if(!setRoof31(false)){end28("RP55 initial disable rejected");return;}deck78.start();deckPhase80(false);step28(2,60);if(!parkedActive62)parkedPattern62.remember(target,targetStage);
}
static unsigned aiSingleBatches=0,playerSingleBatches=0,syncBatches51=0;
static bool suppressDviWash51(){return environmental&&syncWash51&&!estimateDvi51&&stableDvi46()&&parked.car==playbackCar62();}
static void draw(Handle h,u64 now,FlashClock& clock,GeometryMemo& memo,bool npc,bool single=false){
 bool on=h.valid()&&game.exists(h)&&(npc?aiLights(h,now):game.lights(h));
 if(!on){clock.active=false;memo.reset();return;}
 Wash51 wash{};bool synced=!npc&&syncWash51&&h==playbackCar62()&&trialStage&&trialCar==h;
 if(synced){
  if(!playbackRestoring62()&&playbackStage62()==trialMode39)wash=customWash51(preset36,pulse36,trialStage==1,confirmed32,estimateDvi51,now>=curveStart51?now-curveStart51:0,dviCycle51,dviOffset51);
  if(wash.first||wash.second)++syncBatches51;
 }else{
  // Do not pretend an unconfirmed restoration or carrier acquisition is synchronized.
  if(!npc&&syncWash51&&h==playbackCar62()&&(owns39||trialBlocked))return;
  unsigned pattern=npc?aiPattern:stage1Pattern;
  if(!npc&&stage1Pattern!=stage2Pattern&&(stages&&h==current?state.stage==2:game.sound(h)))pattern=stage2Pattern;
  Pulse p=clock.update(h,on,now,pattern);wash={p.red?1000u:0u,p.blue?1000u:0u};
 }
 if(!wash.first&&!wash.second)return;
 Bounds b{};if(!memo.get(h,now,b,[&](Bounds& out){return modelGeometry(h,out);}))return;
 unsigned drawRange=npc&&aiLightRange?aiLightRange:rangeMeters;
 for(unsigned color=0;color<2;++color){bool first=color==0;unsigned weight=first?wash.first:wash.second;if(!weight)continue;
  unsigned phaseIntensity=phase_intensity(intensityPercent,first,colorScheme,blueIntensityPercent)*weight/1000;
  if(!phaseIntensity)continue;
  ExteriorPair positions=exterior_pair(b,first,clearanceCm/100.0f,spreadPercent/100.0f,longitudinalSpreadPercent/100.0f);
  // If both colors are active, cap synchronized wash at two total emitters.
  if(single||(synced&&wash.first&&wash.second)){auto lamp=combined_exterior(positions);cast(h,lamp.x,lamp.y,lamp.z,first,drawRange,phaseIntensity);if(npc)++aiSingleBatches;else ++playerSingleBatches;}
  else for(const auto& lamp:positions.lamps)cast(h,lamp.x,lamp.y,lamp.z,first,drawRange,phaseIntensity*lamp.weight/100);
 }
 if(!npc&&!(h==current))++parkedBatches;
}
static u64 lastVehicleTick=0;static unsigned maxVehicleTickGap=0;
static FrameCoverage coverage;static bool frameCounterAvailable=false;static Handle frameCar{};
static unsigned noResourceRejections=0;
static bool frameSampled=false;static u32 frameSample=0;
static u32 sampledFrame(){if(!frameSampled){frameSample=(u32)call(10).a;frameSampled=true;}return frameSample;}
static bool lightingFrame(){
 Handle target=parked.car;
 if(!(target==frameCar)){coverage.inactive();frameCar=target;}
 if(!target.valid()||!game.exists(target)||!game.lights(target)){coverage.inactive();return true;}
 if(!frameCounterAvailable)return true;
 return coverage.observe(sampledFrame());
}
static void updateLighting(u64 now){
 if(!environmental)return;
 if(suppressDviWash51()){coverage.inactive();playerClock.active=false;return;}
 if(!parked.car.valid()||(stages&&current.valid()&&state.stage==0)){coverage.inactive();playerClock.active=false;geometry.reset();return;}
 bool drawNow=true;
 __try{drawNow=lightingFrame();}__except(1){frameCounterAvailable=false;coverage.inactive();log("frame counter probe fault; frame dedup disabled");}
 if(!drawNow)return;
 __try{draw(parked.car,now,playerClock,geometry,false,playerEmitters==1);}__except(1){environmental=false;lognum("world light fault, disabled; native index ",activeNative);}
}
// Bounded nearby-vehicle scan, based on the supplied VISE managed scrArray ABI.
// Copy handles before other native calls; do not retain array pointers.
static AITracker ai;static FrameCoverage aiCoverage;static u64 aiNextScan=0;
static unsigned aiScans=0,aiDraws=0,aiArrayErrors=0,aiCandidates=0,aiLightCalls=0;
static unsigned aiExcluded=0,aiMissing=0,aiNotEmergency=0,aiLightsOff=0,aiOutOfRange=0,aiInvalidPos=0,aiQualifying=0,aiTruncated=0,aiPeak=0,aiNoDraw=0,aiNegativeSkips=0;
static void scanAI(u64 now){
 if(now<aiNextScan)return;aiNextScan=now+(ai.count?aiScanActive:aiScanIdle);++aiScans;
 AISelection selected;Handle ped=game.ped();
 if(!ped.valid()||!game.exists(ped)){ai.replace(selected.handles,0);return;}
 alignas(16) u64 raw[8]{};call(14,3,ped.lo,ped.hi,(up)raw);up arr=raw[0];
 if(!readable(arr,0x30)){++aiArrayErrors;ai.replace(selected.handles,0);return;}
 u64 n=read<u64>((PTR)(arr+16));
 if(n>512||(n&&!readable(arr+0x28,n*16))){++aiArrayErrors;ai.replace(selected.handles,0);return;}
 Handle candidates[96]{};unsigned copied=(unsigned)(n>96?96:n);if(n>96)++aiTruncated;
 for(unsigned i=0;i<copied;++i)candidates[i]=read<Handle>((PTR)(arr+0x28+i*16));
 Result origin{};bool originKnown=false;
 for(unsigned i=0;i<copied;++i){Handle h=candidates[i];
  if(!AITracker::eligible(h,current,parked.car)){++aiExcluded;continue;}
  if(emergencyMemo.cachedNegative(h,now)){++aiCandidates;++aiNotEmergency;++aiNegativeSkips;continue;}
  if(!game.exists(h)){++aiMissing;continue;}
  ++aiCandidates;
  if(!emergencyMemo.get(h,now,[&]{return yes(call(3,2,h.lo,h.hi))||(u32)call(4,2,h.lo,h.hi).a==18;})){++aiNotEmergency;continue;}
  if(!aiLights(h,now)){++aiLightsOff;continue;}
  if(!originKnown){origin=call(12,4,ped.lo,ped.hi,pack(0,0),bits(0));originKnown=true;}
  Result pos=call(12,4,h.lo,h.hi,pack(0,0),bits(0));
  if(!position_ok(origin)||!position_ok(pos)){++aiInvalidPos;continue;}
  float dx=asfloat((u32)origin.a)-asfloat((u32)pos.a),dy=asfloat((u32)(origin.a>>32))-asfloat((u32)(pos.a>>32)),dz=asfloat((u32)origin.b)-asfloat((u32)pos.b);
  float distance=dx*dx+dy*dy+dz*dz;
  if(distance>(float)(aiRange*aiRange)){++aiOutOfRange;continue;}
  ++aiQualifying;selected.add(h,distance,aiLimit);
 }
 ai.replace(selected.handles,selected.count);
 for(unsigned i=0;i<ai.count;++i)ai.cars[i].far=distant_lighting(ai.cars[i].far,selected.distances[i],aiLodDistance);
 if(ai.count>aiPeak)aiPeak=ai.count;
}
static void updateAI(u64 now){
 if(!environmental||!aiEnabled)return;
 __try{
  scanAI(now);if(!ai.count){aiCoverage.inactive();return;}
  if(frameCounterAvailable&&!aiCoverage.observe(sampledFrame()))return;
  for(unsigned i=0;i<ai.count;++i){auto& e=ai.cars[i];if(!AITracker::eligible(e.h,current,parked.car))continue;
   unsigned before=worldCalls;draw(e.h,now,e.clock,e.geometry,true,e.far);unsigned delta=worldCalls-before;aiLightCalls+=delta;if(delta)++aiDraws;else ++aiNoDraw;
  }
 }__except(1){aiEnabled=false;ai.count=0;lognum("AI lighting fault; disabled; native index ",activeNative);}
}
// Read keyboard state only in the foreground game process, at most once
// per 12ms, from the existing accepted script path. No input consumption.

static void updateHotkeys(u64 now){
 if(trialStage||!(keyFactory||keyPrevious)||!stages||!current.valid()||state.stage!=1||state.restoring)return;
 DWORD owner=0;PTR window=GetForegroundWindow();if(!window||!GetWindowThreadProcessId(window,&owner)||owner!=processId){nav56.reset();return;}
 unsigned edge=takeNav56(2,now);if(!edge)return;unsigned pressed=edge<<1;
 bool active=stages&&hotkey_stage(current,state.stage,state.restoring!=0,current.valid()&&game.lights(current));
 if(!active){log(state.stage==2?"pursuit locked to factory pattern 1; return to lights only to select":"End/Page Down: activate lights only in driven cruiser first");return;}
 if(!factoryEnabled){log("factory selection unavailable");return;}
 unsigned& p=factoryFirst;
 unsigned candidate=p;bool found=false;
 for(unsigned i=0;i<4;++i){candidate=(pressed&2)?next_factory(candidate):prev_factory(candidate);
  if(yes(call(24,3,current.lo,current.hi,factory_patterns[candidate]))){found=true;break;}}
 if(!found){log("no selectable factory pattern found");return;}
 if(candidate==p)return;
 if(patternSound&&toneEvent&&modeReadEnabled)pendingChirp.arm(current,p,candidate,now);
 p=candidate;factoryChoice.manual(current,state.stage,now);restoreCheck.reset();lognum("saved lights-only factory pattern: ",p);
}
// ---- FR optional reflected light (modification, 2026-12-18) ----
// Off by default. With brightness 0 the gate closes before any native call (Test5 behaviour).
// When FR opts in, this draws upstream's confirmed synchronized wash for FR's driven car only:
// customWash51 with the estimate off, so light appears only in an acknowledged on-phase
// (confirmed32) of a non-curve preset whose mask capturePhase wrote and read back.
// There is no fallback clock, AI, parked or detached light, and no write to the carrier,
// siren, mute or light switch. Runs after capturePhase on the same tick, so it never
// leads the pattern.
static volatile long lightLockFR=0,lightSeqFR=0,washStatusFR=0;
static volatile unsigned lightBrightFR=0,lightRangeFR=0;static volatile u64 lightTimeFR=0,washTickFR=0;
static bool washNativesFR=false,washFaultFR=false;
static unsigned washGateFR=99,washBatchesFR=0,washCallsFR=0;
static FrameCoverage washFramesFR;static GeometryMemo washGeometryFR;
static void washOffFR(){washFramesFR.inactive();washGeometryFR.reset();}
static void washFR(u64 now){
 unsigned bright=0,range=0;u64 time=0;
 for(int i=0;i<4;++i){long a=lightSeqFR;fenceFR();if(a&1)continue;
  unsigned b=lightBrightFR,r=lightRangeFR;u64 t=lightTimeFR;fenceFR();
  if(a==lightSeqFR){bright=b;range=r;time=t;break;}
 } // torn reads leave brightness 0: off for this tick
 const Handle h=current;
 const bool available=washNativesFR&&!washFaultFR&&!disabled&&!hostErrors59&&!trialBlocked;
 const bool playback=gateFR==0&&(appliedStageFR==1||appliedStageFR==2)&&h.valid()&&trialStage&&trialCar==h&&
  playbackCar62()==h&&!parkedActive62&&!playbackRestoring62()&&playbackStage62()==trialMode39&&
  checkedCar39==h&&supported39&&!auto39.locked;
 const u64 age=!time?~0ULL:now>time?now-time:0;
 unsigned gate=ffrlight::gate(bright,range,age,available,playback);
 if(!gate&&!game.lights(h))gate=5;
 if(gate!=washGateFR){washGateFR=gate;lognum("FR reflected light gate (0 active,1 off,2 stale setting,3 invalid,4 unavailable,5 no confirmed custom playback): ",gate);}
 _InterlockedExchange(&washStatusFR,ffrlight::status(gate));washTickFR=now;
 if(gate){washOffFR();return;}
 // At most one batch per game frame. Missed frames are recorded as flicker evidence.
 if(!washFramesFR.observe(sampledFrame()))return;
 const Wash51 wash=customWash51(preset36,pulse36,trialStage==1,confirmed32,false,0,dviCycle51,dviOffset51);
 if(!wash.first&&!wash.second)return; // dark or unacknowledged phase, native curve, or white/amber only
 Bounds b{};if(!washGeometryFR.get(h,now,b,[&](Bounds& out){return modelGeometry(h,out);}))return;
 ++washBatchesFR;
 for(unsigned color=0;color<2;++color){const bool first=color==0;const unsigned weight=first?wash.first:wash.second;if(!weight)continue;
  const unsigned intensity=phase_intensity(bright,first,colorScheme,blueIntensityPercent)*weight/1000;if(!intensity)continue;
  // Upstream's single-emitter player layout (PlayerEmitters=1): one source per active color.
  const auto lamp=combined_exterior(exterior_pair(b,first,clearanceCm/100.0f,spreadPercent/100.0f,longitudinalSpreadPercent/100.0f));
  const unsigned before=worldCalls;cast(h,lamp.x,lamp.y,lamp.z,first,range,intensity);washCallsFR+=worldCalls-before;
 }
}
static ContextRetry contextRetry;

static unsigned lastWorld58=0;
static u64 lastReport57=0;static unsigned lastTicks57=0,lastHooks57=0,lastReject57=0;
static void timingReport57(u64 now){lognum("FR reflected light gate: ",washGateFR);lognum("FR reflected light batches: ",washBatchesFR);lognum("FR reflected light draw calls: ",washCallsFR);lognum("FR reflected light frames with update: ",washFramesFR.unique);lognum("FR reflected light frames without update (flicker evidence): ",washFramesFR.missed);lognum("FR reflected light max frame gap: ",washFramesFR.maxGap);lognum("FR command gate: ",gateFR);lognum("FR applied stage: ",appliedStageFR);lognum("FR published status: ",(unsigned)publishedFR);lognum("RP78 companion attached: ",deck78.bank!=nullptr);lognum("RP78 sync frames: ",deck78.frames);lognum("RP80 optimized guards: ",optimize80);lognum("RP83 playing audio ID: ",playingSiren81());lognum("RP82 waveOut error: ",(unsigned)_InterlockedCompareExchange(&sirenError81,0,0));lognum("RP80 writable region queries (session): ",guardQueries80);reportCost38("RP80 mean companion transition us: ","RP80 peak companion transition us: ",deckCost80);
 log("RP75 timing snapshot (group flags, not optical verification)");
 lognum("RP75 elapsed report ms: ",lastReport57?(unsigned)(now-lastReport57):0);
 lognum("RP75 accepted game ticks since report: ",ticks-lastTicks57);
 lognum("RP75 hook entries since report: ",hookHits-lastHooks57);
 lognum("RP75 context rejections since report: ",noResourceRejections-lastReject57);
 lastReport57=now;lastTicks57=ticks;lastHooks57=hookHits;lastReject57=noResourceRejections;
 lognum("RP75 world light calls since report: ",worldCalls-lastWorld58);lastWorld58=worldCalls;
 lognum("RP75 VISE max callback gap ms: ",maxHostGap59);lognum("RP75 VISE unavailable preflights: ",hostUnavailable59);lognum("RP75 VISE native errors: ",hostErrors59);lognum("RP75 VISE last status: ",lastHostError59);
 // Batched with this report. This callback and this report's own write count in the next window.
 lognum("FR callbacks since report: ",callback59.run.count);lognum("FR callback mean us since report: ",callback59.run.mean());lognum("FR callback peak us since report: ",callback59.run.peak);
 lognum("FR callback start gap peak us since report: ",callback59.gap.peak);lognum("FR callback us before that peak gap: ",callback59.beforeGap);callback59.window();
 lognum("FR log writes since report: ",logWrites59.count);lognum("FR log write total us since report: ",logWrites59.sum());lognum("FR log write peak us since report: ",logWrites59.peak);logWrites59={};
 lognum("RP75 seated in emergency vehicle: ",current.valid());lognum("RP75 parked custom target active: ",parkedActive62);lognum("RP75 isolated old carriers: ",handoff63.count);lognum("RP75 fatal restore stop: ",trialBlocked);lognum("RP75 abandoned payload recoveries: ",recovered65);lognum("RP75 livery carrier recoveries: ",liveryRecoveries70);lognum("RP75 verified roof refreshes: ",roofRefreshes70);
 lognum("RP75 focus losses: ",focusLost71);lognum("RP75 focus returns: ",focusGained71);lognum("RP75 custom phase: ",trialStage);lognum("RP75 custom active: ",trialStage!=0);lognum("RP75 layout index: ",layout55);
 if(!trialStage)return;
 log(presets36[preset36].name);lognum("RP75 native curve: ",curve42(preset36));
 lognum("RP75 current phase acknowledged: ",confirmed32);lognum("RP75 current phase requested ms: ",target32);
 lognum("RP75 last requested on ms: ",requestedOn57);lognum("RP75 last requested off ms: ",requestedOff57);
 lognum("RP75 completed pulses: ",pulses36);lognum("RP75 confirmation samples: ",confirmCount37);
 lognum("RP75 mean acknowledged on ms (session): ",onCount37?(unsigned)(totalOn37/onCount37):0);
 lognum("RP75 mean acknowledged off ms (session): ",offCount37?(unsigned)(totalOff37/offCount37):0);
 lognum("RP75 mean confirmation ms (session): ",confirmCount37?(unsigned)(totalConfirm37/confirmCount37):0);
 lognum("RP75 max confirmation ms: ",maxDelay36);lognum("RP75 max deadline overrun ms: ",maxOverrun36);
 reportCost38("RP75 mean guarded write us: ","RP75 peak guarded write us: ",writeCost38);
 reportCost38("RP75 mean roof setter us: ","RP75 peak roof setter us: ",roofCost38);
}
static bool hostReady59(){
 if(!v59::capability(host59,v59::view("script_tick"))||!v59::capability(host59,v59::view("natives"))){readyReason=50;++hostUnavailable59;return false;}
 v59::Native ctx{};int status=v59::invoke(host59,natives[0].hash,ctx);++nativeCalls;
 if(status){readyReason=51;++hostUnavailable59;lastHostError59=status;return false;}
 preflight59=true;pedLo59=ctx.returns[0];pedHi59=ctx.returns[1];readyReason=0;return true;
}
static SirenMute81 sirenMute81;static KeyEdges sirenKeys81;
static bool sirenRuntime81=true;
static unsigned sirenLastError81=0,sirenReportTone81=0;static bool sirenPackReported82=false,backgroundMuted84=false;
static void updateSiren81(u64 now){
 if(!sirenEvent81)return;
 unsigned error=(unsigned)_InterlockedCompareExchange(&sirenError81,0,0);
 if(error&&error!=sirenLastError81){sirenLastError81=error;lognum("RP82 waveOut error; stock fallback: ",error);}
 bool packReady=_InterlockedCompareExchange(&sirenReady82,0,0)!=0;
 unsigned mask=packReady?(unsigned)_InterlockedCompareExchange(&sirenLoaded82,0,0):0;
 if(!sirenPackReported82&&packReady){
  sirenPackReported82=true;lognum("RP85 WAV availability mask: ",mask);
  for(unsigned i=1;i<=audioCount83;++i){log(mask&(1u<<i)?"RP85 loaded tone:":"RP85 missing or invalid tone:");log(sirenNames81[i]);}
  if(!(mask&sirenMask84))log("RP84 no usable continuous siren WAVs; stock siren retained");
  sirenSelected81=pickSiren82(sirenSelected81,mask);
  log("RP85 configured airhorn:");log(hornNames85[hornTone85]);
 }
 DWORD owner=0;PTR window=GetForegroundWindow();bool focused=window&&GetWindowThreadProcessId(window,&owner)&&owner==processId;
 bool pursuit=current.valid()&&state.stage==2&&!state.restoring;
 unsigned keys=0;if(focused&&pursuit&&(GetAsyncKeyState(0x11)&0x8000)){
  if(GetAsyncKeyState(0x76)&0x8000)keys|=1; // Ctrl+F7 next
  if(GetAsyncKeyState(0x77)&0x8000)keys|=2; // Ctrl+F8 stock/custom
 }
 PadState51 hornPad{};bool padConnected=focused&&current.valid()&&!state.restoring&&readPad83(now,hornPad);
 bool toneEdge=sirenPad81.sample(pursuit&&padConnected,hornPad.buttons,now,padModifier51,padHold51);
 unsigned edge=sirenKeys81.sample(focused&&pursuit,keys);
 if(edge&2){sirenRuntime81=!sirenRuntime81;log(sirenRuntime81?"RP82 custom siren selected":"RP82 stock siren selected");}
 if((edge&1)||toneEdge){sirenSelected81=nextLoaded82(sirenSelected81,mask);log("RP82 selected custom siren:");log(sirenNames81[sirenSelected81]);}
 bool horn=hornPressed83(hornEnabled83,padConnected,hornPad.buttons);
 bool lights=pursuit&&game.lights(current);
 unsigned desired=audioDesired83(sirenEnabled81&&!error,sirenRuntime81,focused,current.valid(),state.restoring!=0,state.stage,lights,horn,sirenSelected81,mask);
 bool background=backgroundMute84(sirenEnabled81&&!error,sirenRuntime81,focused,current.valid(),state.restoring!=0,state.stage,lights,sirenSelected81,mask);
 if(background!=backgroundMuted84){backgroundMuted84=background;log(background?"RP84 background: suppress stock audio":"RP84 background mute ended");}
 requestSiren81(desired,(unsigned)now);
 unsigned playing=playingSiren81();
 sirenMute81.tick(game,current,state.stage,state.restoring!=0,desired,playing,now,background||(desired&&sirenMute81.owner==current));
 unsigned report=desired&&playing?playing:0;
 if(report!=sirenReportTone81){sirenReportTone81=report;log("RP84 active audio:");log(sirenNames81[report]);}
}
static void update59(){
 if(_InterlockedCompareExchange(&busy,1,0)==0){u64 now=GetTickCount64();++hookHits;
 if(lastHostTick59&&now-lastHostTick59>maxHostGap59)maxHostGap59=(unsigned)(now-lastHostTick59);lastHostTick59=now;
 if(!disabled&&now-started>=1000&&now>=nextTick){
  bool accepted=hostReady59();++contextRetry.attempts; if(!accepted)nextTick=now+40;
  if(accepted){++readyHits;game.begin(now);frameSampled=false;
   __try{applyFR(now);++ticks;
    if(current.valid()){if(lastVehicleTick){u64 gap=now-lastVehicleTick;if(gap>maxVehicleTickGap&&gap<0xffffffffULL)maxVehicleTickGap=(unsigned)gap;}lastVehicleTick=now;}else lastVehicleTick=0;
    if(blipAvailable){__try{updateStick();}__except(1){blipAvailable=false;lognum("stick blip suppression fault; disabled; native index ",activeNative);}}
    if(detectReason!=lastReason){lastReason=detectReason;lognum("vehicle detection code: ",lastReason);}
   }__except(1){disabled=true;lognum("native fault; disabled, native index ",activeNative);}
   // FR: FR sends stage 0 on foot, so no parked playback, engine retention or
   // world-light target. No hotkeys, factory cycling, pattern guard, AI or audio.
   parkedActive62=false;
   if(!disabled&&!hostErrors59){__try{capturePhase(now);}__except(1){phaseProbeEnabled=false;trialBlocked=true;trialStage=0;batchingReport=false;flushReport();log("RP55 fault; restoration unconfirmed; RESTART GAME");}}
   if(!disabled&&!hostErrors59){__try{washFR(now);}__except(1){washFaultFR=true;washOffFR();_InterlockedExchange(&washStatusFR,ffrlight::unavailable);log("FR reflected light fault; disabled for session; pattern unaffected");}}
   if(hostErrors59){disabled=true;lognum("RP75 VISE native invocation failed; restart game; status: ",lastHostError59);}
   bool hudCustom41=!disabled&&customEnabled39&&!trialBlocked&&!auto39.locked&&supported39&&trialStage&&trialCar==current&&checkedCar39==current&&state.stage>=1&&state.stage<=2;
   hudPublish(!disabled&&stages&&current.valid(),state.stage,hudCustom41?preset36+1:state.stage==2?1:factoryFirst,factoryEnabled,keyPrevious,keyFactory,state.restoring!=0||(hudCustom41&&!trialStage),disabled,hudCustom41,sirenReportTone81);
   unsigned normalDelay=tick_delay(current.valid(),parked.car.valid()||(aiEnabled&&ai.count!=0));
   unsigned delay=dviTick46(!disabled&&stableDvi46(),environmental&&!suppressDviWash51(),aiEnabled,normalDelay,dviIdleTickMs46);
   if(delay>normalDelay)++dviRelaxedTicks46;
     nextTick=now+delay;
  }else ++noResourceRejections;
  preflight59=false;
 }
 
 publishFR();
 if(disabled){_InterlockedExchange(&washStatusFR,ffrlight::inactive);requestSiren81(0,(unsigned)now);if(guardLive)setPatternGuard(false);}
 if(now>=nextReport){nextReport=now+reportMs51;batchingReport=true;timingReport57(now);lognum("hook entries: ",hookHits);lognum("context guard attempts: ",contextRetry.attempts);lognum("context retry skips: ",contextRetry.skipped);lognum("ready entries: ",readyHits);lognum("resource context rejections: ",noResourceRejections);lognum("game ticks: ",ticks);lognum("native calls total: ",nativeCalls);lognum("same-tick query cache hits: ",game.cache.hits);lognum("same-tick query cache misses: ",game.cache.misses);lognum("model hash queries: ",modelQueries);lognum("geometry cache hits: ",geometry.hits);lognum("max emergency vehicle tick gap ms: ",maxVehicleTickGap);lognum("unique active game frames observed: ",coverage.unique);lognum("duplicate active frames skipped: ",coverage.duplicates);lognum("intervening game frames without accepted update: ",coverage.missed);lognum("max active game frame counter gap: ",coverage.maxGap);lognum("frame counter resets: ",coverage.resets);lognum("stick suppression updates: ",blipUpdates);lognum("stick debounces: ",blipDebounces);lognum("context gate code: ",readyReason);lognum("vehicle detection code: ",detectReason);lognum("exterior world light calls: ",worldCalls);lognum("parked lighting batches: ",parkedBatches);lognum("parked engine retain calls: ",parkedEngine.enables);lognum("parked engine release calls: ",parkedEngine.clears);lognum("invalid light positions: ",skippedPositions);lognum("model bounds reads: ",boundsReads);lognum("model bounds errors: ",boundsErrors);lognum("AI scans: ",aiScans);lognum("AI candidates inspected: ",aiCandidates);lognum("AI tracked vehicles: ",ai.count);lognum("AI lighting batches: ",aiDraws);lognum("AI exterior light calls: ",aiLightCalls);lognum("AI array errors: ",aiArrayErrors);lognum("AI peak tracked vehicles: ",aiPeak);lognum("AI scan excluded player/parked/invalid: ",aiExcluded);lognum("AI scan missing entity: ",aiMissing);lognum("AI scan non-emergency: ",aiNotEmergency);lognum("AI cached negative skips: ",aiNegativeSkips);lognum("AI scan lights off: ",aiLightsOff);lognum("AI scan out of range: ",aiOutOfRange);lognum("AI scan invalid position: ",aiInvalidPos);lognum("AI scan qualifying observations: ",aiQualifying);lognum("AI scan truncated arrays: ",aiTruncated);lognum("AI attempted batches with no light calls: ",aiNoDraw);lognum("AI flag fallback reads: ",aiFlags.reads);lognum("AI flag fallback cache hits: ",aiFlags.hits);lognum("AI flag positive observations: ",aiFlagPositive);lognum("factory pattern requests: ",factoryRequests);lognum("factory pattern unavailable: ",factoryUnsupported);lognum("factory requested group observed: ",factoryObserved);lognum("factory restore retries: ",restoreRetries);lognum("factory restore matching checks: ",restoreMatches);lognum("factory restore unconfirmed checks: ",restoreUnconfirmed);lognum("phase samples: ",phaseSamples);lognum("DVI stable updates: ",dviIdleTicks46);lognum("DVI mode reads: ",dviModeReads46);lognum("DVI mode reads skipped: ",dviModeSkips46);lognum("DVI relaxed updates: ",dviRelaxedTicks46);lognum("manual-siren guard live: ",guardLive);lognum("manual-siren guard writes: ",guardWrites);lognum("emergency classification cache hits: ",emergencyMemo.hits);lognum("emergency classification cache reads: ",emergencyMemo.reads);lognum("player emergency classification cache reads: ",playerEmergencyMemo.reads);lognum("player emergency classification cache hits: ",playerEmergencyMemo.hits);lognum("AI single-emitter batches: ",aiSingleBatches);lognum("player single-emitter batches: ",playerSingleBatches);lognum("synced wash batches: ",syncBatches51);lognum("RP56 keyboard edges captured: ",captured56);lognum("RP56 keyboard edges consumed: ",consumed56);lognum("Xbox polls: ",padPolls51);lognum("Xbox pattern commands: ",padChanges51);batchingReport=false;flushReport();}
 _InterlockedExchange(&busy,0);}
}
static bool initialize59(){log("VIbrantFR 0.15.5-rp86-ffr1 headless for Florinida FR (modified VIbrant 0.15.5-rp86-vise by Proper) - 1.0.2.1");log(tempLog57?"RP75 log destination: Windows Temp fallback":"RP75 log destination: plugin folder");lognum("RP75 plugin log open error (0=none): ",tempError57);config();lognum("RP75 independent wash enabled: ",!syncWash51);lognum("RP75 responsive timing enabled: ",fastTiming58);lognum("RP75 active tick ms: ",activeTick58);lognum("RP75 frame dedup requested: ",frameDedup58);lognum("DVI relaxed update interval ms: ",dviIdleTickMs46);lognum("DVI mode poll interval ms: ",dviModePollMs46);processId=GetCurrentProcessId();lognum("color scheme: ",colorScheme);lognum("spread percent: ",spreadPercent);lognum("longitudinal spread percent: ",longitudinalSpreadPercent);lognum("base intensity percent: ",intensityPercent);lognum("blue intensity multiplier percent: ",blueIntensityPercent);lognum("range meters: ",rangeMeters);lognum("parked tracking range meters: ",parkedRange);lognum("lights only pattern: ",stage1Pattern);lognum("lights and siren pattern: ",stage2Pattern);
 if(!base||!image_match(base)){log("unsupported or absent game image; inactive");return false;}
 for(unsigned i=0;i<10;++i)if(!verify(natives[i])){log("native hash verification failed; inactive");return 0;}
 environmental=environmental&&intensityPercent!=0&&verify(natives[12])&&verify(natives[13])&&verify(natives[15])&&verify(natives[16]);log(environmental?"world light enabled; configurable exterior emitter detail":"world light disabled by config or verification");
 frameCounterAvailable=environmental&&frameDedup58&&verify(natives[10]);log(frameCounterAvailable?"verified game frame counter; duplicate lighting frames suppressed":"frame counter unavailable; original lighting cadence retained");
 parkedEngineEnabled=parkedEngineEnabled&&verify(natives[22])&&verify(natives[23]);log(parkedEngineEnabled?"parked engine retention enabled":"parked engine retention disabled");log(stages?"four-step siren cycle enabled":"siren cycle disabled");
 blipAvailable=!allowStickBlip&&verify(natives[18])&&verify(natives[19])&&verify(natives[20]);log(blipAvailable?"stick blip suppression enabled":"stock stick blip retained");
 aiEnabled=environmental&&aiEnabled&&aiLimit&&verify(natives[14]);log(aiEnabled?"AI supplemental lighting enabled; bounded scan; visual result unverified":"AI supplemental lighting disabled");lognum("AI max vehicles: ",aiLimit);lognum("AI tracking range meters: ",aiRange);lognum("AI single-emitter distance meters: ",aiLodDistance);lognum("player emitter count: ",playerEmitters);lognum("AI light range meters (0=player): ",aiLightRange);lognum("AI active scan ms: ",aiScanActive);lognum("AI idle scan ms: ",aiScanIdle);aiFlagEnabled=aiEnabled&&aiFlagEnabled&&verify(natives[17]);log(aiFlagEnabled?"AI named factory flag fallback enabled":"AI flag fallback disabled");factoryEnabled=verify(natives[17])&&verify(natives[24])&&verify(natives[25]);log(factoryEnabled?"optional native pattern selection enabled":"native pattern selection disabled or signature mismatch");modeReadEnabled=factoryEnabled&&verifyModeReader();phaseProbeEnabled=false;log(modeReadEnabled?"factory mode reader signature verified":"factory mode reader unavailable; no blind retries");log(modeReadEnabled&&phaseProbeConfigured?"optional emitter capture verification enabled":"code research disabled");researchCode();lognum("factory lights only requested: ",factoryFirst);lognum("fixed pursuit pattern: ",pursuit_pattern);log("no factory color/intensity/range overrides or audio input patches; confirmed custom mask wash default in RP75; native DVI estimate opt-in");log("RP55 configured: FR-driven custom roofbar on factory pursuit carrier; 15 presets; exact captured upstream profiles only; no keys or controller");lognum("custom speed percent: ",speedPercent41);lognum("DVI Alternate requested on ms: ",alternateOnMs49);lognum("End factory next enabled: ",keyFactory);lognum("Page Down factory previous enabled: ",keyPrevious);lognum("manual-siren pattern guard configured: ",patternGuardEnabled);lognum("effective red phase intensity percent: ",phase_intensity(intensityPercent,true,colorScheme,blueIntensityPercent));lognum("effective blue phase intensity percent: ",phase_intensity(intensityPercent,false,colorScheme,blueIntensityPercent));log("same-tick query cache; 500ms model geometry memo; 12ms active / 40ms idle when wash disabled");
 if(patternSound&&!(factoryEnabled&&modeReadEnabled))patternSound=false;if(!stages)modeSound=false;
 // FR: no tone, siren, controller or HUD workers.
 // FR reflected light: the frame counter, entity offset, light draw, model and bounds natives.
 // Without all five, the opt-in reports unavailable and nothing is drawn.
 washNativesFR=verify(natives[10])&&verify(natives[12])&&verify(natives[13])&&verify(natives[15])&&verify(natives[16]);
 if(!washNativesFR)_InterlockedExchange(&washStatusFR,ffrlight::unavailable);
 log(washNativesFR?"FR reflected light natives verified; opt-in only, off until FR selects a level":"FR reflected light natives unverified; reflected light unavailable");
 started=GetTickCount64();log("RP75 VISE host tick active; no private hook");log("FR headless: custom presets only via FfrVibrantV1; no UI, input, audio, AI or upstream world lights");return true;
}
static void tickBody59(){
 static bool first=true;static u64 nextProbe=0;
 if(first){first=false;log("RP75 first VISE tick received");}
 if(!attempted59){
  u64 now=GetTickCount64();if(now<nextProbe)return;nextProbe=now+1000;
  int tick=0,nativesAvailable=0;
  int ts=host59->query_capability(host59->ctx,v59::view("script_tick"),&tick);
  int ns=host59->query_capability(host59->ctx,v59::view("natives"),&nativesAvailable);
  v59::Image im{};im.size=sizeof(im);int is=host59->target_image(host59->ctx,&im);
  lognum("RP75 script_tick status: ",ts);lognum("RP75 script_tick available: ",tick);
  lognum("RP75 natives status: ",ns);lognum("RP75 natives available: ",nativesAvailable);lognum("RP75 target image status: ",is);
  if(ts||ns||is||tick!=1||nativesAvailable!=1)return;
  attempted59=true;lognum("RP75 target image size: ",(unsigned)im.image_size);lognum("RP75 target timestamp: ",im.coff_timestamp);
  if(im.image_size!=imageSize||im.coff_timestamp!=stamp||!im.base_address){_InterlockedExchange(&faultFR,1);log("RP75 VISE target image mismatch; inactive");return;}
  base=(byte*)im.base_address;
  initialized59=initialize59();lognum("RP75 initialization success: ",initialized59);
  if(!initialized59)_InterlockedExchange(&faultFR,1);
 }
 if(initialized59)update59();
}
static void hostTick59(void*,double){
 if(!wallFreq59)QueryPerformanceFrequency(&wallFreq59);
 callback59.begin(clock38(),wallFreq59);tickBody59();callback59.end(clock38(),wallFreq59);
}
static int initFailure60(int status,const char* reason){log(reason);lognum("RP75 init return status: ",status);closeLog60();return status;}
extern "C" __declspec(dllexport) int vise_plugin_init(const v59::Host* host,v59::Info* info){
 if(loaded59)return 4;
 openlog();log("RP75 VISE init entry reached");
 if(host){lognum("RP75 host table size: ",host->size);if(host->size>=8){lognum("RP75 host ABI major: ",host->major);lognum("RP75 host ABI minor: ",host->minor);}}
 else log("RP75 host pointer null");
 if(info)lognum("RP75 incoming info size: ",info->size);else log("RP75 info pointer null");
 if(!v59::compatible(host))return initFailure60(2,"RP75 incompatible host ABI or missing required API");
 if(!info)return initFailure60(1,"RP75 null plugin info output pointer");
 *info={sizeof(v59::Info),1,7,v59::view("VIbrantFR"),v59::view("0.15.5-rp86-ffr1"),v59::view("Proper; modified for Florinida FR")};
 lognum("RP75 plugin info output size: ",info->size);
 host59=host;
 if(host->log)host->log(host->ctx,2,v59::view("VIbrant RP75 init entry accepted"));
 int status=host->register_tick(host->ctx,&hostTick59,nullptr,&tick59);
 if(status)return initFailure60(status,"RP75 VISE register_tick failed");
 PTR pinned=nullptr;if(!GetModuleHandleExA(5,(const char*)&vise_plugin_init,&pinned)){host->unregister_tick(host->ctx,tick59);return initFailure60(8,"RP75 module pin failed");}
 loaded59=true;log("RP75 VISE register_tick accepted; waiting for verified target and native capability");return 0;
}
extern "C" __declspec(dllexport) void vise_plugin_shutdown(const v59::Host*){
 // VISE drains callbacks before shutdown. Native calls here are not supported.
 // The original audio/HUD workers are process-lifetime and module is pinned.
 // Hide HUD immediately; do not attempt restoration in a non-script context.
 if(trialStage)log("RP75 shutdown while pattern active; restart game to restore stock state");
 shutdownSiren81();disabled=true;initialized59=false;_InterlockedExchange(&washStatusFR,ffrlight::inactive);if(guardLive)setPatternGuard(false);hudPublish(false,0,0,false,false,false,false,true);log("RP75 VISE shutdown; restart game before reloading plugin");
}
// FR interface. Called from FR's script tick; no natives or game memory here.
// The VISE tick validates and applies the request (stage 0 release, 1 lights,
// 2 sound; preset 1..15 -> presets36[preset-1], 0 release). Returns 0 pending,
// -1 unsupported vehicle/layout, -2 unavailable/fault, else the 15-bit allowed
// preset mask for this exact vehicle (bit0 = W Split).
extern "C" __declspec(dllexport) int FfrVibrantV1(unsigned long long lo,unsigned long long hi,unsigned stage,unsigned preset){
 if(_InterlockedCompareExchange(&commandLockFR,1,0)==0){
  long q=commandSeqFR;commandSeqFR=q+1;fenceFR();
  commandLoFR=lo;commandHiFR=hi;commandStageFR=stage;commandPresetFR=preset;commandTimeFR=GetTickCount64();
  fenceFR();commandSeqFR=q+2;_InterlockedExchange(&commandLockFR,0);
 }
 if(_InterlockedCompareExchange(&faultFR,0,0))return -2;
 for(int i=0;i<4;++i){long a=statusSeqFR;fenceFR();if(a&1)continue;
  u64 l=statusLoFR,h=statusHiFR;int s=statusFR;fenceFR();
  if(a==statusSeqFR)return (lo||hi)&&l==lo&&h==hi?s:0;
 }
 return 0;
}
// FR optional reflected light. Called from FR's script tick with the levels from FR's menu
// (light-settings.hpp). It touches no natives or game memory and leaves FfrVibrantV1 unchanged.
// brightness 0 is off. Otherwise brightness is 1..800 (upstream intensity percent) and range is
// 12..38 m. Returns -1 for invalid input (stored as off), 0 off or inactive, -2 unavailable or
// fault, 1 only if the last VISE tick, under 1.5 s ago, found confirmed custom playback on
// FR's car.
extern "C" __declspec(dllexport) int FfrVibrantLightV1(unsigned brightness,unsigned range){
 const bool ok=ffrlight::valid(brightness,range);
 if(_InterlockedCompareExchange(&lightLockFR,1,0)==0){
  long q=lightSeqFR;lightSeqFR=q+1;fenceFR();
  lightBrightFR=ok?brightness:0;lightRangeFR=ok?range:0;lightTimeFR=GetTickCount64();
  fenceFR();lightSeqFR=q+2;_InterlockedExchange(&lightLockFR,0);
 }
 if(!ok)return ffrlight::invalid;
 if(!brightness)return ffrlight::inactive;
 if(_InterlockedCompareExchange(&faultFR,0,0))return ffrlight::unavailable;
 const int s=(int)_InterlockedCompareExchange(&washStatusFR,0,0);
 if(s==ffrlight::active){const u64 last=washTickFR,now=GetTickCount64();if(!last||now<last||now-last>ffrlight::staleMs)return ffrlight::inactive;}
 return s;
}
extern "C" BOOL __stdcall DllMain(PTR module,DWORD reason,PTR){if(reason==1){self=module;DisableThreadLibraryCalls(module);openlog();log("RP81 ASI mapped by Windows; waiting for VISE init");}else if(reason==0){closeLog60();}return 1;}

extern "C" { int _fltused=0; }
