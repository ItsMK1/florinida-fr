// Florinida FR 0.7.0 Test #5: offline host harness for the headless VIbrantFR.asi.
// Build: cl /nologo /W4 /WX /std:c++17 /EHsc test-host.cpp   (x64 MSVC)
// Usage: test-host.exe <absolute path to cached game image> <absolute path to VIbrantFR.asi>
//
// The game image is mapped with LoadLibraryExW(DONT_RESOLVE_DLL_REFERENCES): no DllMain, no TLS
// callbacks, no imports. It is only ever read as data, both here and by the companion's signature
// checks. No code in it is ever called. Only our own compiled companion runs. A copy of it is
// loaded from a fresh temp folder, so its log lands there and the input ASI's folder is untouched.
// A fake VISE 1.8 host table answers every native with zero (no ped, no vehicle, no entity).
// The harness checks the startup guards pass, then exercises FfrVibrantV1 for a car the player
// is not in: before and after ticks, on release, and after shutdown. It drives FfrVibrantLightV1
// (optional reflected light) through invalid, off, no-playback and stale states without a single
// light, frame or geometry native call. It also checks that nothing
// targets an entity, no thread/window/audio/controller module starts, and no image byte changes.
// Exit codes: 0 pass, 1 a check failed, 2 usage, 3 image map, 4 companion load/exports, 5 temp folder.
#include <windows.h>
#include <tlhelp32.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <map>
#include <string>
#include <vector>
#include "vise_bridge59.hpp"

namespace {

int failures=0;
void check(bool ok,const char* what){
    std::printf("%s %s\n",ok?"PASS":"FAIL",what);
    if(!ok)++failures;
}

// The 27 natives standalone.cpp signs (natives[] there). Any other hash is an unexpected call.
const unsigned long long knownNatives[]={
    0x6471F11FF69D8A77ULL,0xE5D157829F6B52FEULL,0x8F49AC9944BF22DDULL,0x1A222320871FDED3ULL,0xB9A1D69F41F0839EULL,
    0x2BD8340A7E0612F6ULL,0xC32047AEEAF9E21BULL,0xA8F21F3C1960BF50ULL,0x1B9107B9A2DDFF65ULL,0xD1F0E9882BD42914ULL,
    0x030EFF3E882056A7ULL,0x53A80D1BF83F0785ULL,0x4F1ED7B7E7660CD7ULL,0xF206D80B2D261FB3ULL,0x05DEF27D30079634ULL,
    0x6DEF2C9A2589560CULL,0x2FAB58182347222AULL,0x67AB7A0838693A63ULL,0xACD84A9C13C36472ULL,0xF863094301664992ULL,
    0xDD8467BEF78551EAULL,0x448FEFF7E78952C7ULL,0x17C5DC7CEAB64580ULL,0xD33613CFE552CF8AULL,0xFC9D0AD97D30A03CULL,
    0x23E82748BCEE97B8ULL,0x322DBCF7D628E999ULL};
const unsigned long long playerPed=0x6471F11FF69D8A77ULL; // natives[0], the host readiness probe

// ---- Fake VISE 1.8 host ----------------------------------------------------------------
// The 1.7 prefix from vise_bridge59.hpp plus a zeroed tail for fields added after 1.7.
struct Host18 { v59::Host h; void* tail[8]; };

struct Record {
    v59::Tick tick=nullptr; void* tickCtx=nullptr; int registers=0,unregisters=0;
    int uiRegisters=0,interfaceCalls=0,nameResolves=0,menuQueries=0,hostLogs=0;
    int nativeCalls=0,entityArgs=0,unknownNatives=0;
    std::map<unsigned long long,int> perNative;
    std::map<std::string,int> capabilities;
    unsigned long long imageBase=0,imageSize=0; unsigned stamp=0;
} rec;

void hostLog(void*,int level,v59::View text){
    ++rec.hostLogs;
    std::printf("  host log %d: %.*s\n",level,static_cast<int>(text.len),text.data);
}
int registerTick(void*,v59::Tick tick,void* ctx,v59::Token* token){
    ++rec.registers;rec.tick=tick;rec.tickCtx=ctx;
    if(token)*token={1,1};
    return 0;
}
int unregisterTick(void*,v59::Token){++rec.unregisters;return 0;}
int queryCapability(void*,v59::View name,int* present){
    const std::string key(name.data,static_cast<size_t>(name.len));
    ++rec.capabilities[key];
    *present=key=="script_tick"||key=="natives"?1:0;
    return 0;
}
int registerUi(void*,v59::View,v59::UI,void*,v59::Token*){++rec.uiRegisters;return 1;}
int unregisterUi(void*,v59::Token){++rec.uiRegisters;return 1;}
// Every native answers zero: no player ped, no vehicle, no entity, no position.
int invokeNative(void*,unsigned long long hash,v59::Native* n){
    ++rec.nativeCalls;++rec.perNative[hash];
    bool known=false;
    for(auto k:knownNatives)known=known||k==hash;
    if(!known)++rec.unknownNatives;
    for(unsigned i=0;i<n->arg_count&&i<32;++i)if(n->args[i]){++rec.entityArgs;break;}
    n->return_count=0;
    std::memset(n->returns,0,sizeof(n->returns));
    return 0;
}
int invokeInterface(void*,unsigned,unsigned,v59::Native*){++rec.interfaceCalls;return 1;}
int resolveName(void*,v59::View,unsigned long long*){++rec.nameResolves;return 1;}
int menuOpen(void*,int* open){++rec.menuQueries;if(open)*open=0;return 0;}
int targetImage(void*,v59::Image* image){
    if(!image)return 1;
    image->coff_timestamp=rec.stamp;image->base_address=rec.imageBase;image->image_size=rec.imageSize;
    image->build=v59::view("1.0.2.1");
    return 0;
}

// ---- Helpers ----------------------------------------------------------------------------
// FNV-1a over every committed, readable page of [base, base+size). Data reads only.
unsigned long long imageDigest(const unsigned char* base,unsigned long long size){
    unsigned long long h=1469598103934665603ULL;
    const unsigned char* at=base;
    while(at<base+size){
        MEMORY_BASIC_INFORMATION m{};
        if(!VirtualQuery(at,&m,sizeof(m)))break;
        const unsigned char* end=static_cast<const unsigned char*>(m.BaseAddress)+m.RegionSize;
        const DWORD p=m.Protect&0xff;
        const bool readable=m.State==MEM_COMMIT&&!(m.Protect&PAGE_GUARD)&&p!=PAGE_NOACCESS&&p!=PAGE_EXECUTE;
        if(readable)for(const unsigned char* q=at;q<end&&q<base+size;++q){h^=*q;h*=1099511628211ULL;}
        at=end;
    }
    return h;
}

// Threads in this process whose start address lies inside [lo, hi).
int threadsStartedIn(ULONG_PTR lo,ULONG_PTR hi){
    using Query=LONG(NTAPI*)(HANDLE,ULONG,PVOID,ULONG,PULONG);
    const auto query=reinterpret_cast<Query>(reinterpret_cast<void*>(GetProcAddress(GetModuleHandleW(L"ntdll.dll"),"NtQueryInformationThread")));
    if(!query)return -1;
    const HANDLE snap=CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD,0);
    if(snap==INVALID_HANDLE_VALUE)return -1;
    int count=0;
    THREADENTRY32 t{};t.dwSize=sizeof(t);
    for(BOOL ok=Thread32First(snap,&t);ok;ok=Thread32Next(snap,&t)){
        if(t.th32OwnerProcessID!=GetCurrentProcessId())continue;
        const HANDLE th=OpenThread(THREAD_QUERY_INFORMATION,FALSE,t.th32ThreadID);
        if(!th)continue;
        ULONG_PTR start=0;
        if(query(th,9,&start,sizeof(start),nullptr)==0&&start>=lo&&start<hi)++count; // ThreadQuerySetWin32StartAddress
        CloseHandle(th);
    }
    CloseHandle(snap);
    return count;
}

BOOL CALLBACK countOwnWindow(HWND w,LPARAM counter){
    DWORD pid=0;
    GetWindowThreadProcessId(w,&pid);
    if(pid==GetCurrentProcessId())++*reinterpret_cast<int*>(counter);
    return TRUE;
}
int ownWindows(){int n=0;EnumWindows(&countOwnWindow,reinterpret_cast<LPARAM>(&n));return n;}

bool loaded(const wchar_t* name){return GetModuleHandleW(name)!=nullptr;}
const wchar_t* const sideModules[]={L"winmm.dll",L"xinput1_4.dll",L"xinput1_3.dll",L"xinput9_1_0.dll"};

std::string readLog(const std::wstring& path){
    const HANDLE f=CreateFileW(path.c_str(),GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,nullptr,OPEN_EXISTING,0,nullptr);
    if(f==INVALID_HANDLE_VALUE)return {};
    std::string text;
    char buf[8192];
    DWORD got=0;
    while(ReadFile(f,buf,sizeof(buf),&got,nullptr)&&got)text.append(buf,got);
    CloseHandle(f);
    return text;
}
bool has(const std::string& log,const char* text){return log.find(text)!=std::string::npos;}
// The number logged after the last occurrence of prefix, or -1.
long lastValue(const std::string& log,const char* prefix){
    const size_t at=log.rfind(prefix);
    if(at==std::string::npos)return -1;
    return std::strtol(log.c_str()+at+std::strlen(prefix),nullptr,10);
}
const char washGate[]="FR reflected light gate (0 active,1 off,2 stale setting,3 invalid,4 unavailable,5 no confirmed custom playback): ";
// Natives only the reflected light uses on a tick: frame counter, entity offset, light draw.
const unsigned long long frameCounter=0x030EFF3E882056A7ULL,entityOffset=0x4F1ED7B7E7660CD7ULL,drawLight=0xF206D80B2D261FB3ULL;
const unsigned long long modelHash=0x6DEF2C9A2589560CULL,modelBounds=0x2FAB58182347222AULL;

unsigned headerU32(const unsigned char* image,size_t offset){unsigned v=0;std::memcpy(&v,image+offset,sizeof(v));return v;}

} // namespace

int wmain(int argc,wchar_t** argv){
    if(argc!=3){std::puts("usage: test-host.exe <cached game image> <VIbrantFR.asi> (absolute paths)");return 2;}
    for(int i=1;i<3;++i)if(!argv[i][0]||argv[i][1]!=L':'||(argv[i][2]!=L'\\'&&argv[i][2]!=L'/')){
        std::puts("both paths must be absolute");return 2;
    }

    bool sideBefore[std::size(sideModules)]{};
    for(size_t i=0;i<std::size(sideModules);++i)sideBefore[i]=loaded(sideModules[i]);
    const int windowsBefore=ownWindows();

    // Game image: mapped inert, read as data only.
    const HMODULE image=LoadLibraryExW(argv[1],nullptr,DONT_RESOLVE_DLL_REFERENCES);
    if(!image){std::printf("cannot map image (error %lu)\n",GetLastError());return 3;}
    const auto* bytes=reinterpret_cast<const unsigned char*>(image);
    if(bytes[0]!='M'||bytes[1]!='Z'){std::puts("image is not a PE file");return 3;}
    const unsigned pe=headerU32(bytes,0x3c);
    if(pe>0xe00||headerU32(bytes,pe)!=0x4550){std::puts("image PE header invalid");return 3;}
    rec.imageBase=reinterpret_cast<unsigned long long>(image);
    rec.stamp=headerU32(bytes,pe+8);
    rec.imageSize=headerU32(bytes,pe+24+56);
    std::printf("image: base %p, size 0x%llx, timestamp 0x%08x\n",static_cast<const void*>(image),rec.imageSize,rec.stamp);
    const unsigned long long digestBefore=imageDigest(bytes,rec.imageSize);

    // Our companion, copied into a fresh temp folder so its log is isolated.
    wchar_t temp[MAX_PATH]{};
    const DWORD tn=GetTempPathW(MAX_PATH,temp);
    if(!tn||tn>=MAX_PATH)return 5;
    wchar_t folder[MAX_PATH]{};
    swprintf_s(folder,L"%lsVIbrantFR-host-%lu-%llu",temp,GetCurrentProcessId(),GetTickCount64());
    if(!CreateDirectoryW(folder,nullptr)){std::printf("cannot create temp folder (error %lu)\n",GetLastError());return 5;}
    const std::wstring dir(folder),asi=dir+L"\\VIbrantFR.asi",logPath=dir+L"\\VIbrantFR.log";
    if(!CopyFileW(argv[2],asi.c_str(),TRUE)){std::printf("cannot copy companion (error %lu)\n",GetLastError());return 4;}
    std::wprintf(L"test folder: %ls\n",folder);

    const HMODULE plugin=LoadLibraryW(asi.c_str());
    if(!plugin){std::printf("cannot load companion (error %lu)\n",GetLastError());return 4;}
    using Init=int(*)(const v59::Host*,v59::Info*);
    using Shutdown=void(*)(const v59::Host*);
    using Ffr=int(*)(unsigned long long,unsigned long long,unsigned,unsigned);
    const auto init=reinterpret_cast<Init>(reinterpret_cast<void*>(GetProcAddress(plugin,"vise_plugin_init")));
    const auto shutdown=reinterpret_cast<Shutdown>(reinterpret_cast<void*>(GetProcAddress(plugin,"vise_plugin_shutdown")));
    const auto ffr=reinterpret_cast<Ffr>(reinterpret_cast<void*>(GetProcAddress(plugin,"FfrVibrantV1")));
    using Light=int(*)(unsigned,unsigned);
    const auto light=reinterpret_cast<Light>(reinterpret_cast<void*>(GetProcAddress(plugin,"FfrVibrantLightV1")));
    if(!init||!shutdown||!ffr||!light){std::puts("companion exports missing");return 4;}
    const auto* own=reinterpret_cast<const unsigned char*>(plugin);
    const ULONG_PTR ownLo=reinterpret_cast<ULONG_PTR>(plugin),ownHi=ownLo+headerU32(own,headerU32(own,0x3c)+24+56);

    // A car the (absent) player is not driving.
    const unsigned long long carLo=0x1111,carHi=0x2222;

    check(ffr(0,0,0,0)==0,"FfrVibrantV1 before init: nothing requested, pending");
    check(ffr(carLo,carHi,1,1)==0,"FfrVibrantV1 before init: absent car is pending, no mask");
    check(light(0,0)==0&&light(400,25)==0,"FfrVibrantLightV1 before init: off or inactive, never active");
    check(light(801,25)==-1&&light(400,11)==-1&&light(400,39)==-1,"FfrVibrantLightV1 rejects out-of-range brightness or distance");
    light(0,0);

    Host18 host{};
    host.h.size=static_cast<unsigned>(sizeof(Host18));host.h.major=1;host.h.minor=8;host.h.ctx=&rec;
    host.h.log=hostLog;host.h.register_tick=registerTick;host.h.unregister_tick=unregisterTick;
    host.h.query_capability=queryCapability;host.h.register_ui=registerUi;host.h.unregister_ui=unregisterUi;
    host.h.invoke_native=invokeNative;host.h.invoke_interface=invokeInterface;host.h.resolve_native_name=resolveName;
    host.h.is_menu_open=menuOpen;host.h.target_image=targetImage;

    struct{v59::Info info;unsigned long long canary;}out{{},0x0123456789abcdefULL};
    check(init(&host.h,&out.info)==0,"vise_plugin_init accepts the 1.8 host table");
    check(out.canary==0x0123456789abcdefULL&&out.info.size==sizeof(v59::Info)&&out.info.major==1&&out.info.minor==7,"plugin info: 56 bytes, ABI 1.7, nothing past it written");
    check(out.info.name.len==9&&std::memcmp(out.info.name.data,"VIbrantFR",9)==0,"plugin info name VIbrantFR");
    check(rec.registers==1&&rec.tick!=nullptr,"one script tick registered and captured");
    check(init(&host.h,&out.info)==4,"second init refused");
    if(!rec.tick){std::puts("no tick callback; stopping");return 1;}

    // Tick 1: capability probe, target image, image identity and every native signature.
    ffr(carLo,carHi,1,1);
    rec.tick(rec.tickCtx,0.0);
    std::string log=readLog(logPath);
    check(has(log,"RP75 initialization success: 1"),"startup guards passed (log: initialization success 1)");
    check(!has(log,"target image mismatch")&&!has(log,"unsupported or absent game image"),"image identity accepted");
    check(!has(log,"native hash verification failed"),"all 10 required native signatures verified");
    check(has(log,"optional native pattern selection enabled"),"pattern selection native signatures verified");
    check(has(log,"factory mode reader signature verified"),"mode reader signature verified");
    check(rec.capabilities["script_tick"]>=1&&rec.capabilities["natives"]>=1,"script_tick and natives capabilities queried");
    check(ffr(carLo,carHi,1,1)==0,"after first tick: absent car pending, no fault (-2) and no mask");

    // Tick 2 (after the 1 s settle): readiness probe and the FR command for a car not driven.
    Sleep(1100);
    ffr(carLo,carHi,1,1);
    const int callsBefore=rec.nativeCalls;
    rec.tick(rec.tickCtx,0.0);
    log=readLog(logPath);
    check(rec.nativeCalls>callsBefore&&rec.perNative[playerPed]>=1,"tick 2 ran through the host natives (readiness probe made)");
    check(has(log,"FR command gate (0 apply,1 none,2 stale,3 invalid,4 release,5 not driver of requested vehicle): 5"),"absent car refused: not driver of requested vehicle (gate 5)");
    check(ffr(carLo,carHi,1,1)==0,"after tick 2: absent car pending, no fault and no mask");

    // Release: stage 0, preset 0.
    ffr(carLo,carHi,0,0);
    Sleep(100);
    rec.tick(rec.tickCtx,0.0);
    log=readLog(logPath);
    check(has(log,"FR command gate (0 apply,1 none,2 stale,3 invalid,4 release,5 not driver of requested vehicle): 4"),"release accepted (gate 4)");
    check(ffr(carLo,carHi,0,0)==0,"after release: 0");
    check(!has(log,"FR applied stage: 1")&&!has(log,"FR applied stage: 2"),"no stage ever applied: no vehicle chosen");
    check(!has(log,"native fault")&&!has(log,"VISE native invocation failed"),"no native fault or host error");

    // Optional reflected light. The natives are verified against the image, but nothing is drawn
    // without confirmed custom playback on FR's car. Default and off draw nothing either.
    check(has(log,"FR reflected light natives verified"),"reflected light natives verified against the image");
    check(lastValue(log,washGate)==1,"default (no setting sent): reflected light off");
    light(400,25);ffr(carLo,carHi,1,1);
    Sleep(100);
    rec.tick(rec.tickCtx,0.0);
    log=readLog(logPath);
    check(lastValue(log,washGate)==5,"Medium requested, absent car: no confirmed playback (gate 5)");
    check(light(400,25)==0,"Medium requested, absent car: reported inactive, never active");
    Sleep(1600); // no FR calls: the setting goes stale
    rec.tick(rec.tickCtx,0.0);
    log=readLog(logPath);
    check(lastValue(log,washGate)==2,"setting not refreshed for 1.5 s: stale (gate 2)");
    light(0,0);
    Sleep(100);
    rec.tick(rec.tickCtx,0.0);
    log=readLog(logPath);
    check(lastValue(log,washGate)==1&&light(0,0)==0,"Off sent: gate 1, reply 0");
    check(rec.perNative[frameCounter]==0&&rec.perNative[entityOffset]==0&&rec.perNative[drawLight]==0,
          "no frame counter, entity offset or light draw call: nothing drawn");
    check(rec.perNative[modelHash]==0&&rec.perNative[modelBounds]==0,"no model or bounds query");
    check(!has(log,"world-light native returned")&&!has(log,"FR reflected light fault"),"no world light and no reflected light fault");

    // Shutdown. VISE stops ticking before shutdown, so no tick follows.
    shutdown(&host.h);
    const int afterShutdown=ffr(carLo,carHi,1,1);
    check(afterShutdown==0||afterShutdown==-2,"after shutdown: absent car is pending or unavailable, never a mask or -1");
    const int lightAfter=light(400,25);
    check(lightAfter==0||lightAfter==-2,"after shutdown: reflected light inactive or unavailable, never active");
    log=readLog(logPath);
    check(has(log,"RP75 VISE shutdown"),"shutdown logged");

    // Nothing beyond the headless lighting path.
    std::printf("native calls: %d\n",rec.nativeCalls);
    for(const auto& [hash,count]:rec.perNative)std::printf("  %016llX x%d\n",hash,count);
    check(rec.unknownNatives==0,"only the 27 signed natives were invoked");
    check(rec.entityArgs==0,"no native received a non-zero argument (no ped, vehicle or entity targeted)");
    check(rec.uiRegisters==0&&rec.interfaceCalls==0&&rec.nameResolves==0,"no UI registration, interface call or name lookup");
    check(threadsStartedIn(ownLo,ownHi)==0,"no thread started by the companion (no HUD, tone, siren or pad worker)");
    check(ownWindows()==windowsBefore&&!FindWindowA(nullptr,"VIbrant Siren Control"),"no window created");
    bool sideOk=true;
    for(size_t i=0;i<std::size(sideModules);++i)sideOk=sideOk&&(sideBefore[i]||!loaded(sideModules[i]));
    check(sideOk,"no audio (winmm) or controller (XInput) module loaded");
    check(imageDigest(bytes,rec.imageSize)==digestBefore,"game image bytes unchanged (no patch or write)");
    check(!has(log,"manual-siren guard live: 1"),"manual-siren guard never went live");

    std::printf("%s: %d failed\n",failures?"FAIL":"PASS",failures);
    std::wprintf(L"log: %ls\n",logPath.c_str());
    return failures?1:0;
}
