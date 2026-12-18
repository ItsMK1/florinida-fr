#pragma once
#include "state.hpp"
// A keyboard selection only. Never signal on automatic stage transitions.
// Existing verified-mode observations supply confirmation; no new native reads.
struct PatternChirp {
 Handle car{}; unsigned pattern=0; u64 deadline=0;u64 fastUntil=0,nextFast=0;
 void reset(){*this={};}
 void arm(Handle h,unsigned old,unsigned selected,u64 now){
  reset(); if(h.valid()&&selected>=1&&selected<=4&&selected!=old)*this={h,selected,now+2500,now+250,now};
 }
 bool valid(Handle h,unsigned stage,unsigned desired,bool on,bool restoring,u64 now){
  if(!pattern)return false;
  if(!(car==h)||stage!=1||desired!=pattern||!on||restoring||now>deadline){reset();return false;}
  return true;
 }
 bool fastDue(u64 now){if(!pattern||now>=fastUntil||now<nextFast)return false;nextFast=now+32;return true;}
 bool confirmed(unsigned actual){if(!pattern||actual!=pattern)return false;reset();return true;}
};
