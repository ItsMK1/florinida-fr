#pragma once
using u64 = unsigned long long;
using u32 = unsigned int;
struct Handle { u64 lo,hi; bool valid() const {return lo||hi;} bool operator==(Handle x)const{return lo==x.lo&&hi==x.hi;} };
struct State { Handle car{}; unsigned stage=0, restoring=0, frames=0; bool returning=false;
 // True only for an observed, user-cycle mode change; never on entry, exit or failure.
 template<class G> bool tick(G& g){
  ++frames; Handle now=g.driven();
  if(car.valid()&&!(car==now)){if(stage==0&&g.exists(car))g.mute(car,false);car={};restoring=0;returning=false;}
  if(now.valid()&&!car.valid()){car=now;restoring=0;returning=false; if(g.lights(car))stage=g.sound(car)?2:1;else {stage=0;g.mute(car,true);} g.log("emergency vehicle entered");return false;}
  if(!car.valid())return false;
  bool on=g.lights(car);
  if(restoring){if(on){restoring=0;return true;}if(--restoring==0){g.mute(car,true);stage=0;returning=false;g.log("restore failed; off");}return false;}
  if(stage==0&&on){g.mute(car,true);stage=1;returning=false;g.log("stage 1: lights only");return true;}
  else if(stage==1){if(!on){if(returning){g.mute(car,true);stage=0;returning=false;g.log("stage 0: off");return true;}else{g.mute(car,false);g.special(car,true);restoring=3;stage=2;g.log("stage 2: pursuit");}}else if(g.sound(car))g.mute(car,true);}
  else if(stage==2&&!on){g.mute(car,true);g.special(car,true);restoring=3;stage=1;returning=true;g.log("stage 1: return from pursuit; restore saved pattern");}
  return false;
 }
};

// Isolate optional graphics behavior from the original three-stage state machine.
struct Brightness { Handle applied{};
 template<class G> void tick(G& g,Handle current,float value){
  bool active=current.valid()&&g.lights(current);
  if(applied.valid()&&(!active||!(applied==current))){
   if(g.exists(applied))g.intensity(applied,1.0f); // assumed neutral; no getter documented
   applied={};g.log("entity light intensity reset to 1.0");
  }
  if(active){if(!applied.valid())g.log("entity light intensity override active");g.intensity(current,value);applied=current;}
 }
};
