#pragma once
#include "state.hpp"
constexpr u64 buffalo52=0x006FB8715D528CAEULL;
constexpr bool groupCount52(unsigned n){return n>0&&n<=128;}
constexpr bool profileCandidate52(u64 model,bool exactCompatible){return model&&(model==buffalo52||exactCompatible);}
// Unknown vehicle layouts may only use the existing profile if every check succeeds.
constexpr bool profileAccepted52(u64 model,bool exactCompatible,bool carrier,bool layout,bool stock){
 return profileCandidate52(model,exactCompatible)&&carrier&&layout&&stock;
}

// Retry an unsupported profile once after the stock mode has settled.
// No repeated scans in a stable stage; reset on vehicle/stage changes.
struct ProfileRetry53 {
 Handle car{}; unsigned stage=0; u64 due=0; bool retried=false;
 void reset(){*this=ProfileRetry53{};}
 void begin(Handle h,unsigned m,u64 now){car=h;stage=m;due=now+750;retried=false;}
 bool ready(Handle h,unsigned m,u64 now){
  if(!(car==h)||stage!=m){begin(h,m,now);return false;}
  if(retried||now<due)return false;retried=true;return true;
 }
};

// ---- Florinida FR (modification, 2026-12-22) ----
// FfrVibrantV1's reply for the driven car: 0 pending, -1 unsupported, -2 unavailable, else the
// preset mask. While FR has the lights off nothing is being checked, so a refusal is kept
// instead of reading as pending. The caller drops it when the next activation checks again.
constexpr int replyFR(bool on,bool checked,bool refused,bool locked,bool supported,bool retried,int mask){
 if(!on)return refused?-1:checked&&supported?mask:0;
 if(!checked)return 0;
 if(locked)return refused?-1:-2;
 return supported?mask:retried?-1:0;
}
// One read-only descriptor census per car and stage. Off and on again never repeats it.
struct CensusOnceFR {
 Handle car{}; unsigned stages=0;
 bool take(Handle h,unsigned stage){
  if(!h.valid()||stage<1||stage>2)return false;
  if(!(car==h)){car=h;stages=0;}
  if(stages&(1u<<stage))return false;
  stages|=1u<<stage;return true;
 }
};
