#pragma once
#include <windows.h>
#include <Xinput.h>
#include <cmath>

// Eight-way radial direction for the radio wheel: -1 neutral, 0 north, then clockwise to 7 north-west.
// Keyboard opening: mouse displacement (raw packets observed on the game thread, LL fallback) plus arrow keys.
// Controller opening: right stick plus D-pad. Nothing is consumed, re-registered, moved or unclipped.
namespace radialDirection {
namespace logic {
constexpr long MouseDead=64, MouseRadius=256;      // mouse counts; radius bounds the way back to center
constexpr long StickEnter=14000, StickLeave=9000;  // hysteresis so a resting stick cannot flicker or drift
constexpr unsigned Up=1, Down=2, Left=4, Right=8;  // arrows share the XInput D-pad bits
static_assert(unsigned{XINPUT_GAMEPAD_DPAD_UP}==Up && unsigned{XINPUT_GAMEPAD_DPAD_DOWN}==Down &&
              unsigned{XINPUT_GAMEPAD_DPAD_LEFT}==Left && unsigned{XINPUT_GAMEPAD_DPAD_RIGHT}==Right);

// y grows upward. Inside the dead radius is neutral.
inline int sector(long x,long y,long dead) {
    const long long ax=x<0?-static_cast<long long>(x):x, ay=y<0?-static_cast<long long>(y):y;
    if (ax*ax+ay*ay<static_cast<long long>(dead)*dead) return -1;
    // tan(67.5 degrees)=2.4142: past it the dominant axis is a cardinal direction.
    if (ay*1000>=ax*2414) return y>0?0:4;
    if (ax*1000>=ay*2414) return x>0?2:6;
    return y>0?(x>0?1:7):(x>0?3:5);
}

struct Latch {
    unsigned held=0, chord=0;
    // True when a press starts or widens the chord; the union keeps a diagonal through uneven release.
    bool update(unsigned now) {
        now&=Up|Down|Left|Right;
        const bool changed=now && (!held || (chord|now)!=chord);
        if (now && !held) chord=0;
        chord|=now; held=now;
        return changed;
    }
    long dx() const {return ((chord&Right)?1L:0L)-((chord&Left)?1L:0L);}
    long dy() const {return ((chord&Up)?1L:0L)-((chord&Down)?1L:0L);}
};

struct Tracker {
    bool pad=false, stick=false;
    long x=0, y=0;       // mouse displacement since opening, y up, within MouseRadius
    int latched=-1;      // D-pad highlight kept after release
    Latch keys, dpad;

    void reset(bool usePad) {*this=Tracker{}; pad=usePad;}
    void integrate(LONG dx,LONG dy) { // screen deltas, y down
        const double nx=static_cast<double>(x)+dx, ny=static_cast<double>(y)-dy;
        const double m=std::sqrt(nx*nx+ny*ny), scale=m>MouseRadius?MouseRadius/m:1.0;
        x=std::lround(nx*scale); y=std::lround(ny*scale);
    }
    // Raw packets win once seen so the same motion is not counted twice.
    // shortcut: LL deltas from the tick before the first raw packet still count; drop LL entirely if that shows.
    void mouse(LONG rawDx,LONG rawDy,bool rawSeen,LONG llDx,LONG llDy) {
        if (rawSeen) integrate(rawDx,rawDy); else integrate(llDx,llDy);
    }
    int keyboard(unsigned arrows) {
        if (keys.update(arrows)) {x=y=0; integrate(keys.dx()*MouseRadius,-keys.dy()*MouseRadius);}
        return sector(x,y,MouseDead);
    }
    int gamepad(long rx,long ry,unsigned buttons) {
        const bool pressed=dpad.update(buttons);
        const long long limit=stick?StickLeave:StickEnter;
        if (static_cast<long long>(rx)*rx+static_cast<long long>(ry)*ry>=limit*limit) {
            stick=true; latched=-1;
            return sector(rx,ry,1);
        }
        if (stick) {stick=false; return latched=-1;} // stick back to center cancels
        if (pressed) latched=sector(dpad.dx(),dpad.dy(),1);
        return latched;
    }
};
} // namespace logic

namespace detail {
inline logic::Tracker tracker;          // radio thread only
inline HWND window=nullptr;
inline HHOOK observer=nullptr;
inline volatile LONG active=0, rawSeen=0, rawX=0, rawY=0, llX=0, llY=0; // shared with the game thread hook

// Passive: reads relative mouse packets the game is already removing, never alters or swallows them.
inline LRESULT CALLBACK observe(int code,WPARAM removal,LPARAM data) {
    const MSG* m=reinterpret_cast<const MSG*>(data);
    if (code==HC_ACTION && removal==PM_REMOVE && m->message==WM_INPUT && active!=0) {
        RAWINPUT in; UINT size=sizeof(in);
        if (GetRawInputData(reinterpret_cast<HRAWINPUT>(m->lParam),RID_INPUT,&in,&size,sizeof(RAWINPUTHEADER))!=UINT(-1) &&
            in.header.dwType==RIM_TYPEMOUSE && !(in.data.mouse.usFlags&MOUSE_MOVE_ABSOLUTE)) {
            InterlockedExchangeAdd(&rawX,in.data.mouse.lLastX);
            InterlockedExchangeAdd(&rawY,in.data.mouse.lLastY);
            InterlockedExchange(&rawSeen,1);
        }
    }
    return CallNextHookEx(nullptr,code,removal,data);
}
inline void clear() {
    InterlockedExchange(&rawSeen,0); InterlockedExchange(&rawX,0); InterlockedExchange(&rawY,0);
    InterlockedExchange(&llX,0); InterlockedExchange(&llY,0);
}
} // namespace detail

inline void end() {
    InterlockedExchange(&detail::active,0);
    if (detail::observer) UnhookWindowsHookEx(detail::observer);
    detail::observer=nullptr; detail::window=nullptr;
    detail::clear(); detail::tracker.reset(false);
}
// Call when the wheel opens. game must be this process's focused window; pad selects stick/D-pad over mouse/arrows.
inline void begin(HWND game,bool pad) {
    end();
    detail::tracker.reset(pad);
    detail::window=game;
    InterlockedExchange(&detail::active,1);
    DWORD pid=0;
    const DWORD thread=game?GetWindowThreadProcessId(game,&pid):0;
    // Thread-local hook on our own game thread only; failure leaves the LL fallback.
    if (!pad && thread && pid==GetCurrentProcessId())
        detail::observer=SetWindowsHookExW(WH_GETMESSAGE,detail::observe,nullptr,thread);
}
// LL hook WM_MOUSEMOVE point: the cursor has not moved yet, so the delta survives a 1x1 clip.
inline void move(POINT pt) {
    if (!detail::active || detail::tracker.pad) return;
    POINT now;
    if (!GetCursorPos(&now)) return;
    InterlockedExchangeAdd(&detail::llX,pt.x-now.x);
    InterlockedExchangeAdd(&detail::llY,pt.y-now.y);
}
// Once per radio tick: -1 neutral, 0 north ... 7 north-west.
inline int poll(const XINPUT_GAMEPAD& pad) {
    if (!detail::active) return -1;
    auto& t=detail::tracker;
    if (t.pad) return t.gamepad(pad.sThumbRX,pad.sThumbRY,pad.wButtons);
    const LONG rx=InterlockedExchange(&detail::rawX,0), ry=InterlockedExchange(&detail::rawY,0);
    const LONG lx=InterlockedExchange(&detail::llX,0), ly=InterlockedExchange(&detail::llY,0);
    t.mouse(rx,ry,detail::rawSeen!=0,lx,ly);
    unsigned arrows=0;
    if (detail::window && GetForegroundWindow()==detail::window) {
        if (GetAsyncKeyState(VK_UP)<0) arrows|=logic::Up;
        if (GetAsyncKeyState(VK_DOWN)<0) arrows|=logic::Down;
        if (GetAsyncKeyState(VK_LEFT)<0) arrows|=logic::Left;
        if (GetAsyncKeyState(VK_RIGHT)<0) arrows|=logic::Right;
    }
    return t.keyboard(arrows);
}
} // namespace radialDirection
