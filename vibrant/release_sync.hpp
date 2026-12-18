#pragma once
#include "preset_pack.hpp"
#include "state.hpp"
// Relative color strength, per thousand. Total strength <=1000, even
// if both banks are on. No supplemental light for white/amber-only pulses.
struct Wash51 {unsigned first=0,second=0;};
constexpr unsigned count51(unsigned x){unsigned n=0;while(x){n+=x&1u;x>>=1;}return n;}
constexpr Wash51 maskWash51(unsigned mask){
 unsigned l=count51(mask&left36),r=count51(mask&right36),total=l+r;
 unsigned denom=total>8?total:8;return {l*1000/denom,r*1000/denom};
}
constexpr unsigned cycle51(unsigned x){return x>=300&&x<=10000?x:1200;}
// Optional visual estimate only: no verified native curve phase read exists.
// Anchor to roof-enable request, never to the hold deadline (which extends).
constexpr Wash51 estimatedWash51(u64 elapsed,unsigned cycle,unsigned offset,unsigned mask){
 cycle=cycle51(cycle);unsigned t=(unsigned)((elapsed%cycle+offset%cycle)%cycle);
 unsigned peak=cycle/2;unsigned l=t<=peak?t*1000/peak:(cycle-t)*1000/(cycle-peak);
 auto weights=maskWash51(mask);return {l*weights.first/1000,(1000-l)*weights.second/1000};
}
constexpr Wash51 customWash51(unsigned preset,unsigned pulse,bool on,bool confirmed,bool estimate,u64 elapsed,unsigned cycle,unsigned offset){
 if(!on||!confirmed||preset>=presetCount36||pulse>=presets36[preset].count)return {};
 if(curve42(preset))return estimate?estimatedWash51(elapsed,cycle,offset,curveMask45(preset)):Wash51{};
 return maskWash51(presets36[preset].pulses[pulse].mask);
}
// XInput standard button bits. Require a neutral D-pad AFTER the
// modifier has been held; one action per fresh D-pad press.
constexpr unsigned padDown54=0x2,padRight51=0x8,padDirections54=0xf,padDefault51=0x200;
constexpr unsigned validModifier51(unsigned mask){return mask&&!(mask&~0xf3f0u)?mask:padDefault51;}
struct PadChord51 {
 bool holding=false,armed=false;u64 since=0;unsigned prior=0;
 void reset(){holding=armed=false;since=0;prior=0;}
 unsigned sample(bool active,unsigned buttons,u64 now,unsigned modifier,unsigned hold){
  if(!active||(buttons&modifier)!=modifier){reset();return 0;}
  unsigned dir=buttons&padDirections54;
  if(!holding){holding=true;since=now;prior=dir;return 0;}
  if(!armed){if(now-since>=hold&&!dir)armed=true;prior=dir;return 0;}
  unsigned edge=dir&~prior;prior=dir;
  if(dir==padDown54&&edge==padDown54)return 2;
  if(dir==padRight51&&edge==padRight51)return 1;
  return 0;
 }
};
