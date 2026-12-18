#pragma once
#include "state.hpp"
// Read-only revalidation for isolated live vehicles. No release on an
// elapsed timer alone; callers must prove the new carrier independently.
struct LiveryRetry70 {
 Handle car{}; unsigned stage=0,tries=0; u64 next=0;
 void reset(){*this=LiveryRetry70{};}
 bool due(Handle h,unsigned s,u64 now,bool focused,bool parked){
  if(!focused||parked||!h.valid())return false;
  if(!(h==car)||s!=stage){reset();car=h;stage=s;next=now+500;}
  if(now<next)return false;
  if(tries<10)++tries;next=now+(tries<10?1000:5000);return true;
 }
};
inline bool releaseIsolated70(bool fatal,bool live,bool mapped,bool exact){return !fatal&&live&&mapped&&exact;}
inline bool refreshMissingRoof70(unsigned mode,bool factoryGroup,bool othersOff,bool roofOn,bool verified){return mode==1&&factoryGroup&&othersOff&&!roofOn&&verified;}
