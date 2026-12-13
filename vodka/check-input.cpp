#include "vodka-input.hpp"
#include <cassert>
#include <cstdio>
static WORD keys=0;
static unsigned blocked=0;
static BOOL readTest(XINPUT_GAMEPAD* p){p->wButtons=keys;return keys!=0;}
static void blockTest(uint32_t mask){assert(mask==2);++blocked;}
int main(){
    frvodka::Bridge bridge{readTest,blockTest};
    frvodka::MenuPage page{};
    keys=XINPUT_GAMEPAD_START|XINPUT_GAMEPAD_A|XINPUT_GAMEPAD_DPAD_LEFT|XINPUT_GAMEPAD_RIGHT_THUMB;
    bridge.update(page,1000);
    assert(page.buttons==(1|4|256|8192) && blocked==0);
    page.open=1; ++page.heartbeat;
    keys=0;
    bridge.update(page,1020);
    assert(!page.buttons && blocked==1);
    bridge.update(page,1530);
    assert(blocked==1);
    ++page.heartbeat;
    bridge.update(page,1540);
    assert(blocked==2);
    page.open=0;
    bridge.update(page,1550);
    assert(blocked==2);
    frvodka::Bridge missing{};
    page.buttons=1;
    missing.update(page,1600);
    assert(!page.buttons);
    puts("Vodka input checks passed.");
}
