#pragma once
// Extra context opportunities only near active flash deadlines or pending input.
// Bound extra probes to 24 per 16ms window; normal backoff remains available.
// A forced probe still goes through the same complete context validation.
struct UrgentRetry58 {
 unsigned used=0,total=0;unsigned long long window=0;
 bool allow(bool urgent,unsigned long long now){
  if(!urgent)return false;
  if(now-window>=16){window=now;used=0;}
  if(used>=24)return false;
  ++used;++total;return true;
 }
};
