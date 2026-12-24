#include <windows.h>
#include <cstdio>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>
#include "../patrol/types.h"
#include "../patrol/plate.hpp"
#include "../patrol/wardrobe.hpp"
#include "../patrol/prompt-label.hpp"
// Check the installed backend against an inert copy of LARP's real mapped image.
// The title is never entered and no native is executed.
int wmain(int argc,wchar_t** argv) {
    if(argc!=5 && argc!=6) return 2;
    const bool vodka=argc==6 && !wcscmp(argv[5],L"vodka");
    auto image=LoadLibraryExW(argv[1],nullptr,DONT_RESOLVE_DLL_REFERENCES);
    if(!image) return 3;
    if(!lockerLook::Engine::compatible(reinterpret_cast<const BYTE*>(image)))return 13;
    puts("Verified Jason locker wardrobe layout against the supported game image.");
    // Signature bytes only: modelLook() would call into the title.
    if(lockerLook::Engine::modelCompatible(nullptr) || !lockerLook::Engine::modelCompatible(reinterpret_cast<const BYTE*>(image))) {
        puts("K9 model outfit layout mismatch.");return 14;
    }
    puts("Verified the K9 model outfit entries in the supported game image.");
    if(!promptLabel::compatible(reinterpret_cast<const BYTE*>(image))){puts("Interaction label layout mismatch.");return 12;}
    puts("Verified the interaction label command and lock pair in the supported title image.");
    if(!plateLayout(reinterpret_cast<const BYTE*>(image))) {puts("Vehicle plate reader layout mismatch.");return 11;}
    auto lib=LoadLibraryW(argv[2]);
    if(!lib) return 4;
    auto version=reinterpret_cast<uint32_t(*)()>(GetProcAddress(lib,"getGameVersion"));
    auto exists=reinterpret_cast<BOOL(*)(uint64_t)>(GetProcAddress(lib,"nativeExists"));
    auto base=reinterpret_cast<void*(*)()>(GetProcAddress(lib,"getGameBase"));
    if(!version || !exists || !base || !GetProcAddress(lib,"spawnVehicle") || !GetProcAddress(lib,"spawnPed")) return 5;
    printf("Optional duffel object spawner: %s.\n",GetProcAddress(lib,"spawnObject")?"available":"unavailable");
    if(vodka && (!GetProcAddress(lib,"getPadState") || !GetProcAddress(lib,"blockGameInput"))) {
        puts("Missing VODKA controller exports.");return 13;
    }
    bool scanned=false;
    auto logPath=std::filesystem::path(argv[2]).parent_path()/L"ViceHook.log";
    for(int i=0;i<150 && !scanned;++i) {
        Sleep(100);
        std::ifstream log(logPath);
        std::string line;
        while(std::getline(log,line)) {
            if(line.find("ViceHook 0.")!=line.npos) scanned=false;
            if(line.find("natives bound:")!=line.npos) scanned=true;
        }
        scanned=scanned && version()!=0;
    }
    if(!scanned) return 8;
    if(base()!=image || version()!=0x6af783d4) {printf("Runtime image recognition failed (version %08X)\n",version());return 6;}
    FILE* ids=nullptr;
    if(_wfopen_s(&ids,argv[3],L"r") || !ids) return 7;
    unsigned long long id=0;
    int count=0,missing=0;
    while(fscanf_s(ids,"%llx",&id)==1) {
        ++count;
        if(!exists(id)){printf("Missing %016llX\n",id);++missing;}
    }
    fclose(ids);
    printf("%d/%d native identifiers resolved with the %s runtime.\n",count-missing,count,vodka?"VODKA":"LARP");
    if(missing || !count) return 1;
    auto start=std::filesystem::file_size(logPath);
    HMODULE tkfr=LoadLibraryW(argv[4]);
    if(!tkfr) return 9;
    char registration[100];
    sprintf_s(registration,"script registered by module %p",static_cast<void*>(tkfr));
    for(int i=0;i<50;++i) {
        Sleep(100);
        std::ifstream log(logPath,std::ios::binary);
        log.seekg(start);
        std::string line;
        unsigned callbacks=0;
        while(std::getline(log,line)) if(line.find(registration)!=line.npos) ++callbacks;
        if(callbacks==2) {
            puts("Packaged Florinida FR registered both duty protection and patrol with the runtime.");
            return 0;
        }
    }
    return 10;
}
