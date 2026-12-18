#pragma once
#include "state.hpp"
// Experiment: apply only on entry/activation and reset on off/exit.
// No claim that this native controls sirens, is persistent, or uses a multiplier.
struct EntityRange {
 Handle applied{}; unsigned applies=0,resets=0;
 template<class G> void tick(G& g,Handle current,bool active,float value,float neutral){
  active=active&&current.valid();
  if(applied.valid()&&(!active||!(current==applied))){
   if(g.exists(applied)){g.range(applied,neutral);++resets;g.log("entity range reset requested; neutral unverified");}
   applied={};
  }
  if(active&&!applied.valid()&&g.exists(current)){
   g.range(current,value);applied=current;++applies;g.log("entity range applied once; visual effect and persistence unverified");
  }
 }
};
