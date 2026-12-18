#pragma once
#include "state.hpp"
enum class RestoreAction { None, Match, Retry, Unconfirmed };
// Three scheduled observations; at most two extra pattern requests.
// Unknown reads do not authorize retries. All checks end within 1.8 seconds.
struct RestoreCheck {
 Handle car{};unsigned stage=0,pattern=0,checks=0,retries=0;u64 start=0;
 void reset(){*this={};}
 void arm(Handle h,unsigned s,unsigned p,u64 now){*this={h,s,p,0,0,now};}
 bool same(Handle h,unsigned s,unsigned p,bool on,bool restoring)const{return car.valid()&&car==h&&stage==s&&pattern==p&&on&&!restoring;}
 bool due(u64 now)const{const unsigned delay[]={250,750,1500};return car.valid()&&checks<3&&now-start>=delay[checks];}
 RestoreAction observe(u64 now,unsigned actual){if(!due(now))return RestoreAction::None;++checks;
  if(actual==pattern)return RestoreAction::Match;
  if(actual==0xffffffffu||checks==3||now-start>1800||retries>=2)return RestoreAction::Unconfirmed;
  ++retries;return RestoreAction::Retry;
 }
};
