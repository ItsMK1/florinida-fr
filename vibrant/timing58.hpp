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
// FR stall diagnostics. Raw QueryPerformanceCounter values in, microseconds out.
// Pure counters: no clock reads, logging or allocation here.
struct WallTime59 {
 unsigned count=0,peak=0;unsigned long long total=0;
 // Returns this sample, capped at 4000 s so it fits a 32-bit log field. 0 if not measurable.
 unsigned add(long long start,long long end,long long freq){
  if(freq<=0||end<start)return 0;
  const long long t=end-start;
  const unsigned us=t/freq>=4000?4000000000u:(unsigned)(t/freq*1000000+t%freq*1000000/freq);
  ++count;total+=us;if(us>peak)peak=us;return us;
 }
 unsigned mean()const{return count?(unsigned)(total/count):0;}
 unsigned sum()const{return total>0xffffffffULL?0xffffffffu:(unsigned)total;}
};
// Callback duration against start-to-start gap. beforeGap is the duration of the callback
// that opened the largest gap: a large gap with a small beforeGap passed outside this plugin.
struct CallbackTime59 {
 WallTime59 run,gap;unsigned beforeGap=0,last=0;long long begun=0;
 void begin(long long now,long long freq){
  if(begun){const unsigned old=gap.peak;gap.add(begun,now,freq);if(gap.peak>old)beforeGap=last;}
  begun=now;last=0;
 }
 void end(long long now,long long freq){last=run.add(begun,now,freq);}
 // Called from inside a callback: that callback's own duration lands in the next window.
 void window(){run={};gap={};beforeGap=0;}
};
