#pragma once
#include <windows.h>
#include <psapi.h>
#include <atomic>
#include <cwchar>

// Every runner maps the same game file under its own prefix: larp-image-, suspect-image-, bogdy-image-.
// Callers still check the build and the code they use.
inline bool isGameImage(const wchar_t* name) {
    constexpr wchar_t tail[]=L"-image-b99f876b74d4a77f.dll";
    const size_t length=wcslen(name),wanted=_countof(tail)-1;
    return length>wanted && !_wcsicmp(name+length-wanted,tail);
}
inline HMODULE gameImage() {
    static std::atomic<HMODULE> found{nullptr};
    if(const HMODULE known=found.load())return known;
    HMODULE image=GetModuleHandleW(L"larp-image-b99f876b74d4a77f.dll");
    HMODULE loaded[1024];DWORD bytes=0;
    if(!image && K32EnumProcessModules(GetCurrentProcess(),loaded,sizeof(loaded),&bytes))
        for(DWORD i=0;!image && i<_countof(loaded) && i<bytes/sizeof(HMODULE);++i) {
            wchar_t path[1024]{};
            if(GetModuleFileNameW(loaded[i],path,_countof(path)-1) && isGameImage(path))image=loaded[i];
        }
    if(image)found=image;
    return image;
}
