#pragma once
#include <windows.h>
#include <Xinput.h>
#include <cstdint>
#include <cstring>

// Only compiled into the portable Vodka builds. No trainer mapping is required.
namespace frvodka {
struct MenuPage { LONG magic,version,buttons,open,heartbeat; };
inline MenuPage localPage{};
using ReadPad=BOOL (*)(XINPUT_GAMEPAD*);
using BlockInput=void (*)(uint32_t);
static_assert(sizeof(XINPUT_GAMEPAD)==12);
template<typename T> inline T resolve(HMODULE module,const char* name) {
    FARPROC address=module ? GetProcAddress(module,name) : nullptr;
    T fn{};
    static_assert(sizeof(fn)==sizeof(address));
    std::memcpy(&fn,&address,sizeof(fn));
    return fn;
}
struct Bridge {
    ReadPad read;
    BlockInput block;
    LONG heartbeat=0;
    ULONGLONG lastBeat=0;
    void update(MenuPage& state,ULONGLONG now) {
        XINPUT_GAMEPAD pad{};
        LONG bits=0;
        if(read && read(&pad)) {
            constexpr WORD masks[]{XINPUT_GAMEPAD_START,XINPUT_GAMEPAD_BACK,XINPUT_GAMEPAD_A,XINPUT_GAMEPAD_B,
                XINPUT_GAMEPAD_X,XINPUT_GAMEPAD_Y,XINPUT_GAMEPAD_DPAD_UP,XINPUT_GAMEPAD_DPAD_DOWN,
                XINPUT_GAMEPAD_DPAD_LEFT,XINPUT_GAMEPAD_DPAD_RIGHT,XINPUT_GAMEPAD_LEFT_SHOULDER,
                XINPUT_GAMEPAD_RIGHT_SHOULDER,XINPUT_GAMEPAD_LEFT_THUMB,XINPUT_GAMEPAD_RIGHT_THUMB};
            for(unsigned i=0;i<sizeof(masks)/sizeof(*masks);++i)
                if(pad.wButtons&masks[i]) bits|=1L<<i;
        }
        InterlockedExchange(&state.buttons,bits);
        const LONG beat=InterlockedCompareExchange(&state.heartbeat,0,0);
        if(beat!=heartbeat){heartbeat=beat; lastBeat=now;}
        // ViceHook's pad navigation block expires each frame. Fail open on a stalled UI.
        if(block && InterlockedCompareExchange(&state.open,0,0) && now-lastBeat<500)
            block(2); // VH_BLOCK_PAD_NAV
    }
};
inline void tick() {
    // ViceHook only permits polling getPadState from a script callback.
    static HMODULE hook=GetModuleHandleW(L"ViceHook.dll");
    static Bridge bridge{resolve<ReadPad>(hook,"getPadState"),resolve<BlockInput>(hook,"blockGameInput")};
    bridge.update(localPage,GetTickCount64());
}
}
