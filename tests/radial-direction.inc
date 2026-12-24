// Included by tests/confirm.cpp after the require macro. Simulated input only; no hook is installed.
#include "../radial-direction.hpp"

static void exerciseRadialDirection() {
    using namespace radialDirection::logic;
    const long dirs[8][2]={{0,1},{1,1},{1,0},{1,-1},{0,-1},{-1,-1},{-1,0},{-1,1}}; // y up, N clockwise
    Tracker t;

    // All eight axes and diagonals from the mouse, the stick and the pure classifier.
    for (int i=0;i<8;++i) {
        require(sector(dirs[i][0]*1000,dirs[i][1]*1000,MouseDead)==i);
        t.reset(false);
        t.mouse(0,0,false,dirs[i][0]*MouseRadius,-dirs[i][1]*MouseRadius); // screen y grows downward
        require(t.keyboard(0)==i);
        t.reset(true);
        require(t.gamepad(dirs[i][0]*30000,dirs[i][1]*30000,0)==i);
    }
    // 22.5 degree boundary and dead zone.
    require(sector(1000,414,MouseDead)==2 && sector(1000,415,MouseDead)==1);
    require(sector(40,40,MouseDead)==-1 && sector(0,0,MouseDead)==-1);

    // Mouse: small motion stays neutral, overshoot clamps, returning to center cancels.
    t.reset(false);
    t.mouse(0,0,false,30,0); require(t.keyboard(0)==-1);
    t.mouse(0,0,false,40,0); require(t.keyboard(0)==2);
    t.mouse(0,0,false,100000,0); require(t.keyboard(0)==2 && t.x==MouseRadius && t.y==0);
    t.mouse(0,0,false,-200,0); require(t.keyboard(0)==-1);
    t.mouse(0,0,false,100000,-100000); require(t.keyboard(0)==1); // clamp keeps the diagonal

    // Raw packets replace LL deltas instead of adding to them.
    t.reset(false);
    t.mouse(0,0,false,100,0); require(t.keyboard(0)==2);
    t.mouse(-100,0,true,500,500); require(t.keyboard(0)==-1 && t.x==0 && t.y==0);

    // Arrows latch, keep a diagonal through uneven release, opposites cancel, mouse can recenter.
    t.reset(false);
    require(t.keyboard(radialDirection::logic::Up)==0 && t.keyboard(0)==0);
    require(t.keyboard(radialDirection::logic::Up)==0 && t.keyboard(radialDirection::logic::Up|Right)==1 && t.keyboard(Right)==1 && t.keyboard(0)==1);
    require(t.keyboard(radialDirection::logic::Down)==4 && t.keyboard(0)==4);
    require(t.keyboard(radialDirection::logic::Up|radialDirection::logic::Down)==-1 && t.keyboard(0)==-1);
    require(t.keyboard(Right)==2 && t.keyboard(0)==2);
    t.mouse(0,0,false,-MouseRadius,0); require(t.keyboard(0)==-1);

    // Stick: drift ignored, hysteresis holds, centering cancels.
    t.reset(true);
    require(t.gamepad(5000,-3000,0)==-1 && t.gamepad(12000,0,0)==-1);
    require(t.gamepad(20000,0,0)==2 && t.gamepad(12000,0,0)==2);
    require(t.gamepad(0,0,0)==-1 && t.gamepad(0,0,0)==-1);

    // D-pad latches for release; stick overrides it and centering the stick clears it.
    t.reset(true);
    require(t.gamepad(0,0,radialDirection::logic::Up)==0 && t.gamepad(0,0,0)==0);
    require(t.gamepad(0,0,radialDirection::logic::Up|Right)==1 && t.gamepad(0,0,Right)==1 && t.gamepad(0,0,0)==1);
    require(t.gamepad(0,-30000,0)==4 && t.gamepad(0,0,0)==-1 && t.gamepad(0,0,0)==-1);
    require(t.gamepad(30000,0,radialDirection::logic::Up)==2 && t.gamepad(0,0,radialDirection::logic::Up)==-1 && t.gamepad(0,0,radialDirection::logic::Up)==-1);
    require(t.gamepad(0,0,0)==-1 && t.gamepad(0,0,Left|Right)==-1);

    // Public API in pad mode installs nothing and resets on end.
    radialDirection::begin(nullptr,true);
    require(!radialDirection::detail::observer);
    XINPUT_GAMEPAD pad{};
    pad.sThumbRY=30000; require(radialDirection::poll(pad)==0);
    pad.sThumbRY=0; require(radialDirection::poll(pad)==-1);
    pad.wButtons=XINPUT_GAMEPAD_DPAD_LEFT; require(radialDirection::poll(pad)==6);
    radialDirection::end();
    require(radialDirection::poll(pad)==-1 && !radialDirection::detail::observer);
}
