#pragma once
#include "state.hpp"
// Retain one previously driven cruiser, not a pool of vehicles. All queries
// occur on the existing validated script path. Range checks are rate limited.
struct ParkedTarget {
 Handle car{};u64 nextCheck=0;
 template<class G> void tick(G& g,Handle driven,u64 now,unsigned range){
  if(driven.valid()){car=driven;nextCheck=0;return;}
  if(!car.valid())return;
  if(now<nextCheck)return;
  nextCheck=now+500;
  if(!range||!g.exists(car)||!g.lights(car)||!g.nearby(car,range)){car={};nextCheck=0;}
 }
};
// Refresh only an already-active, unoccupied cruiser left in stage 1.
// Never turn on a logically off siren or take control of an occupied vehicle.
struct ParkedLightHold {
 Handle car{}; bool armed=false; u64 nextRefresh=0; unsigned refreshes=0, skips=0;
 template<class G> void tick(G& g,Handle driven,Handle target,unsigned stage,u64 now,bool enabled){
  if(!enabled){car={};armed=false;return;}
  if(driven.valid()){car=driven;armed=stage==1;nextRefresh=0;return;}
  if(!armed||!car.valid())return;
  if(!(target==car)){car={};armed=false;return;}
  if(now<nextRefresh)return;
  nextRefresh=now+1500;
  if(!g.exists(car)||!g.lights(car)||g.occupied(car)){armed=false;car={};++skips;return;}
  // Avoid muting a vehicle whose audio is now active for another reason.
  if(g.sound(car)){armed=false;car={};++skips;return;}
  g.mute(car,true);g.special(car,true);++refreshes;
  if(refreshes==1)g.log("parked lights-only refresh requested; visual result unverified");
 }
};
inline bool nearby_positions(float ax,float ay,float az,float bx,float by,float bz,float range){
 float dx=ax-bx,dy=ay-by,dz=az-bz;return dx*dx+dy*dy+dz*dz<=range*range;
}

// Experimental abandonment flag, only for the player's running stage-1 cruiser.
// Does not start an engine, toggle siren state, or write every frame.
struct ParkedEngineKeep {
 Handle car{}; u64 nextCheck=0; unsigned enables=0, clears=0;
 template<class G> void clear(G& g){if(car.valid()){if(g.exists(car)){g.keepEngine(car,false);++clears;}car={};}nextCheck=0;}
 template<class G> void tick(G& g,Handle driven,Handle target,unsigned stage,u64 now,bool enabled){
  if(!enabled){clear(g);return;}
  if(driven.valid()){
   if(car.valid()&&(!(car==driven)||stage!=1))clear(g);
   if(stage!=1||now<nextCheck)return;
   nextCheck=now+500;
   if(!g.lights(driven)||!g.engineRunning(driven)){clear(g);nextCheck=now+500;return;}
   if(!car.valid()){g.keepEngine(driven,true);car=driven;++enables;g.log("parked engine retention requested; strobe effect unverified");}
   return;
  }
  if(!car.valid())return;
  if(!(target==car)){clear(g);return;}
  if(now<nextCheck)return;
  nextCheck=now+500;
  if(!g.exists(car)||!g.lights(car)||g.occupied(car)||g.sound(car)){clear(g);return;}
 }
};
