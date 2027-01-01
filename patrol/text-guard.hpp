#pragma once
#include <windows.h>
#include <atomic>
#include <cstring>

// The game crashes near Hamlet's police station: it binds a depth texture (input 0x17) for text placed in the world to a
// shader that has no such input. The slot reads -1 and the write lands about 8 GB away. Skip that one bind; the text still draws.
// shortcut: it needs the write to fault, as in every crash seen so far; check the slot before the write if one ever gets past.
namespace textGuard {
inline constexpr DWORD fault=0x6fef06, caller=0x6fee61, leave=0x6feeb8;
inline constexpr BYTE faultBytes[]{0x66,0x89,0xb4,0x47,0x98,0,0,0,0x48,0x83,0xc4,0x20,0x5b,0x5f,0x5e,0xc3};
inline constexpr BYTE leaveBytes[]{0x48,0x83,0xc4,0x28,0x5b,0x5d,0x5f,0x5e,0x41,0x5e,0x41,0x5f,0xc3};
inline BYTE* image=nullptr;
inline std::atomic<unsigned> skipped{0};
inline LONG CALLBACK skip(EXCEPTION_POINTERS* info) {
    auto& at=*info->ContextRecord;
    if(info->ExceptionRecord->ExceptionCode!=EXCEPTION_ACCESS_VIOLATION || at.Rip!=reinterpret_cast<DWORD64>(image+fault) ||
       at.Rax!=0xffffffff || *reinterpret_cast<const DWORD64*>(at.Rsp+0x38)!=reinterpret_cast<DWORD64>(image+caller))
        return EXCEPTION_CONTINUE_SEARCH;
    at.Rsp+=0x40; // drop the setter's frame; the caller's own exit restores every register
    at.Rip=reinterpret_cast<DWORD64>(image+leave);
    ++skipped;
    return EXCEPTION_CONTINUE_EXECUTION;
}
// The caller has checked that this is the supported game image.
inline bool install(BYTE* base) {
    if(image)return true;
    if(!base || std::memcmp(base+fault,faultBytes,sizeof(faultBytes)) || std::memcmp(base+leave,leaveBytes,sizeof(leaveBytes)))return false;
    image=base; // set first: another thread can fault as soon as the handler is in
    if(!AddVectoredExceptionHandler(1,skip))image=nullptr;
    return image!=nullptr;
}
}
