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
