#pragma once
#include "state.hpp"
#include "lighting.hpp"
// A query cache lives only for one accepted script update. No handle or
// siren state is carried across ticks, and writes invalidate the target.
struct TickQueries {
 struct Entry {Handle h{}; unsigned known=0,values=0;};
 Entry entries[16]{}; unsigned hits=0,misses=0,used=0;
 void begin(){used=0;}
 void invalidate(Handle h){for(unsigned i=0;i<used;++i)if(entries[i].h==h){entries[i].known=0;entries[i].values=0;}}
 template<class F> bool get(Handle h,unsigned flag,F query){
  if(!h.valid())return false;
  for(unsigned i=0;i<used;++i){auto& e=entries[i];if(e.h==h){if(e.known&flag){++hits;return (e.values&flag)!=0;}++misses;bool v=query();e.known|=flag;if(v)e.values|=flag;else e.values&=~flag;return v;}}
  ++misses;bool v=query();if(used<16)entries[used++]={h,flag,v?flag:0u};return v;
 }
};
// Only model bounds are reused across ticks. World coordinates are always
// calculated by the engine for each emitted light in each accepted frame.
struct GeometryMemo {
 Handle h{};Bounds b{};u64 until=0;unsigned hits=0;
 void reset(){h={};until=0;}
 template<class F> bool get(Handle target,u64 now,Bounds& out,F resolve){
  if(!target.valid()){reset();return false;}
  if(h==target&&now<until){++hits;out=b;return true;}
  reset();Bounds next{};if(!resolve(next)||!valid_bounds(next))return false;
  h=target;b=next;until=now+500;out=b;return true;
 }
};
inline unsigned tick_delay(bool driven,bool parked){return driven||parked?12:40;}
