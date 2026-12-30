#pragma once
#include <windows.h>
#include <Xinput.h>
#include <atomic>
#include <cstdint>
#include <mutex>

namespace menuInput {
// Both launchers load the same game image and can export the same ViceHook API.
// Check the running host, independent of launcher configuration or hook load order.
inline bool isVodka() {
    static const bool result=[]{
        // VODKA Continued ships the same launcher under its own name.
        for(auto name:{L"vodka.exe",L"vodka-continued.exe"})
            if(GetModuleHandleW(nullptr)==GetModuleHandleW(name))return true;
        return false;
    }();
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

// 0.8.0 wheel: the whole ViceHook pad (buttons, sticks, triggers) on both hosts, published by
// the script thread every tick. Kept apart from Page, whose shared layout stays unchanged.
struct PadSample { bool connected=false; XINPUT_GAMEPAD pad{}; };
inline constexpr ULONGLONG padStaleMs=500;
inline std::mutex padGate;
inline PadSample padShared{};
inline ULONGLONG padAt=0;
inline bool padPublished=false;
inline std::atomic<ULONGLONG> wheelHeldAt{0};
inline void storePad(const PadSample& s,ULONGLONG now) {
    std::lock_guard<std::mutex> lock(padGate);
    padShared=s;padAt=now;padPublished=true;
}
// Any thread. Disconnected unless the script thread published within 500 ms.
inline PadSample sample(ULONGLONG now) {
    std::lock_guard<std::mutex> lock(padGate);
    // A reader's tick may trail the script's by a moment: that is fresh, not stale.
    if(!padPublished || (now>padAt && now-padAt>=padStaleMs)) return {};
    return padShared;
}
// The radio calls this every wheel tick and wheelHold(0) on close or abort. The script thread
// then blocks pad navigation (D-pad, A, B only) until 500 ms after the last renewal.
inline void wheelHold(ULONGLONG now) { wheelHeldAt.store(now); }
inline bool wheelHeld(ULONGLONG now) {
    const ULONGLONG at=wheelHeldAt.load();
    return at && (now<=at || now-at<padStaleMs);
}

struct Adapter {
    BOOL (*read)(XINPUT_GAMEPAD*)=nullptr;
    void (*block)(uint32_t)=nullptr;
    LONG heartbeat=0;
    ULONGLONG lastBeat=0;
    // Diagnostics only: how long the last getPadState call took (0 without one) and its result.
    // Script thread only. The clock is replaceable for tests; nothing here affects input.
    ULONGLONG (WINAPI* clock)()=GetTickCount64;
    ULONGLONG readMs=0;
    bool readConnected=false;

    // ViceHook script callback only (getPadState is script-thread-only).
    PadSample publish(ULONGLONG now) {
        PadSample s{};
        readMs=0;
        if(read) {
            const ULONGLONG began=clock();
            s.connected=read(&s.pad)!=FALSE;
            readMs=clock()-began;
        }
        readConnected=s.connected;
        if(!s.connected) s.pad={};
        storePad(s,now);
        return s;
    }
    // LARP: never writes a page. Only an open wheel blocks pad navigation.
    void pump(ULONGLONG now) {
        publish(now);
        if(block && wheelHeld(now)) block(2);
    }
    // VODKA. Run only on the ViceHook script callback. Release navigation immediately
    // when the menu closes, or after 500 ms if the UI stops responding.
    void poll(Page& state,ULONGLONG now) {
        const PadSample s=publish(now);
        LONG bits=0;
        if(s.connected) {
            for(unsigned i=0;i<count;++i) if(s.pad.wButtons&buttons[i])bits|=1L<<i;
        }
        InterlockedExchange(&state.buttons,bits);
        const LONG beat=InterlockedCompareExchange(&state.heartbeat,0,0);
        if(beat!=heartbeat){heartbeat=beat;lastBeat=now;}
        const bool menu=InterlockedCompareExchange(&state.open,0,0) && now-lastBeat<500;
        if(block && (menu || wheelHeld(now)))
            block(2); // ViceHook VH_BLOCK_PAD_NAV, renewed once per game frame.
    }
};
inline Adapter adapter{};
}
