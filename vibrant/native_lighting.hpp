#pragma once
#include "state.hpp"
// Pattern hashes and AI flag fallback informed by ViceNativeELS, MIT,
// Copyright (c) 2026 paulohenriquekavasouza. See VICENATIVEELS-LICENSE.txt.
inline constexpr u32 factory_patterns[]={0,0x4033CB99u,0xD3E033B7u,0x30A142F2u,0x4B149EA1u,0x27C96086u};
inline constexpr unsigned pursuit_pattern=1;
inline unsigned valid_factory_pattern(unsigned p){return p<=4?p:0;}
template<class F> bool any_factory_pattern(F active){for(unsigned p=1;p<=5;++p)if(active(factory_patterns[p]))return true;return false;}
// Bound native fallback cost, including negative results. Only used for AI
// whose conventional siren flag is off. Never retain an engine pointer.
struct FlagMemo {
 struct Entry {Handle h{};u64 until=0;bool value=false;};
 Entry entries[16]{};unsigned next=0,hits=0,reads=0;
 template<class F> bool get(Handle h,u64 now,F read){
  if(!h.valid())return false;
  Entry* slot=nullptr;
  for(auto& e:entries){if(e.h==h){if(now<e.until){++hits;return e.value;}slot=&e;break;}if(!slot&&(!e.h.valid()||now>=e.until))slot=&e;}
  if(!slot)slot=&entries[next++%16];
  ++reads;bool result=read();*slot={h,now+125,result};return result;
 }
};
// One request per confirmed stage, after a brief settling period. No retry
// loop, no input remapping, no AI writes. A new stage or car re-arms it.
struct FactoryChoice {
 Handle h{};unsigned stage=0;u64 since=0;bool done=false;
 void manual(Handle car,unsigned mode,u64 now){h=car;stage=mode;since=now;done=false;immediate=true;}
 bool immediate=false;
 unsigned due(Handle car,unsigned mode,bool on,bool restoring,u64 now,unsigned first){
  if(!car.valid()||!on||restoring||mode<1||mode>2){h={};stage=0;done=false;immediate=false;return 0;}
  if(!(h==car)||stage!=mode){h=car;stage=mode;since=now;done=false;immediate=false;return 0;}
  if(done||(!immediate&&now-since<250))return 0;
  done=true;immediate=false;return valid_factory_pattern(mode==1?first:pursuit_pattern);
 }
};
