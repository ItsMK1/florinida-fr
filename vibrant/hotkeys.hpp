#pragma once
#include "state.hpp"
// Windows virtual-key codes: navigation cluster, not function keys.
static constexpr int key_delete=0x2E, key_end=0x23, key_page_down=0x22;
// Only rising edges after a foreground sample. Focus changes and held
// keys at startup cannot trigger a command. Poll high bits, not OS latch.
struct KeyEdges {
 bool armed=false; unsigned prior=0;
 unsigned sample(bool focused,unsigned down){
  if(!focused){armed=false;prior=0;return 0;}
  if(!armed){armed=true;prior=down;return 0;}
  unsigned pressed=down&~prior;prior=down;return pressed;
 }
};
inline unsigned next_factory(unsigned p){return p>=1&&p<4?p+1:1;}
inline unsigned next_wash(unsigned p){return p>=1&&p<7?p+1:1;}
inline bool hotkey_stage(Handle h,unsigned stage,bool restoring,bool on){return h.valid()&&stage==1&&!restoring&&on;}
