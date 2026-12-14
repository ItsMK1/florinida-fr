#pragma once
#include <windows.h>
#include <Xinput.h>
#include <cstdint>

namespace menuInput {
// Both launchers load the same game image and can export the same ViceHook API.
// Check the running host, independent of launcher configuration or hook load order.
inline bool isVodka() {
    static const bool result=GetModuleHandleW(nullptr)==GetModuleHandleW(L"vodka.exe");
    return result;
}

// LARP's v1 menu_share layout. VODKA supplies the same fields locally, allowing
// the existing radio to retain its bindings, edge detection and menu ownership.
struct Page { LONG magic,version,buttons,open,heartbeat; };
static_assert(sizeof(Page)==20 && sizeof(XINPUT_GAMEPAD)==12);
inline Page local{};
inline constexpr WORD buttons[]{
    XINPUT_GAMEPAD_START,XINPUT_GAMEPAD_BACK,XINPUT_GAMEPAD_A,XINPUT_GAMEPAD_B,
    XINPUT_GAMEPAD_X,XINPUT_GAMEPAD_Y,XINPUT_GAMEPAD_DPAD_UP,XINPUT_GAMEPAD_DPAD_DOWN,
    XINPUT_GAMEPAD_DPAD_LEFT,XINPUT_GAMEPAD_DPAD_RIGHT,XINPUT_GAMEPAD_LEFT_SHOULDER,
    XINPUT_GAMEPAD_RIGHT_SHOULDER,XINPUT_GAMEPAD_LEFT_THUMB,XINPUT_GAMEPAD_RIGHT_THUMB
};
inline constexpr unsigned count=sizeof(buttons)/sizeof(*buttons);

struct Adapter {
    BOOL (*read)(XINPUT_GAMEPAD*)=nullptr;
    void (*block)(uint32_t)=nullptr;
    LONG heartbeat=0;
    ULONGLONG lastBeat=0;

    // Run only on the ViceHook script callback. Release navigation immediately
    // when the menu closes, or after 500 ms if the UI stops responding.
    void poll(Page& state,ULONGLONG now) {
        XINPUT_GAMEPAD pad{};
        LONG bits=0;
        if(read && read(&pad)) {
            for(unsigned i=0;i<count;++i) if(pad.wButtons&buttons[i])bits|=1L<<i;
        }
        InterlockedExchange(&state.buttons,bits);
        const LONG beat=InterlockedCompareExchange(&state.heartbeat,0,0);
        if(beat!=heartbeat){heartbeat=beat;lastBeat=now;}
        if(block && InterlockedCompareExchange(&state.open,0,0) && now-lastBeat<500)
            block(2); // ViceHook VH_BLOCK_PAD_NAV, renewed once per game frame.
    }
};
inline Adapter adapter{};
}
