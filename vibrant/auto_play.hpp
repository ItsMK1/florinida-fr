#pragma once
#include "state.hpp"
// Bounded recovery. No blind writes or mode selection until stable, verified vehicle.
struct AutoPlay39 {
 Handle car{}; unsigned mode=0, attempts=0; u64 next=0, activeSince=0; bool locked=false,fallbackReported=false;
 void reset(){*this=AutoPlay39{};}
 void observe(Handle h,unsigned m,u64 now){if(!(car==h)||mode!=m){reset();car=h;mode=m;next=now+80;}}
 bool due(u64 now)const{return !locked&&now>=next;}
 void attempt(u64 now){if(++attempts>=4)locked=true;next=now+350;activeSince=0;}
 void started(u64 now){++attempts;activeSince=now;next=now+350;}
 void healthy(u64 now){if(activeSince&&now-activeSince>=10000)attempts=0;}
 void defer(u64 now){next=now+750;activeSince=0;if(attempts>=4)locked=true;}
};
