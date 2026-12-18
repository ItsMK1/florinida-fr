#pragma once
#include "state.hpp"
// One previously controlled cruiser only. Never acquire an arbitrary parked car.
struct ParkedPattern62 {
 Handle car{}; unsigned stage=0;
 void clear(){car={};stage=0;}
 void remember(Handle driven,unsigned s){if(driven.valid()&&(s==1||s==2)){car=driven;stage=s;}else clear();}
 template<class G> bool allow(G& g,Handle driven,Handle tracked,bool enabled){
  if(!enabled||!car.valid()||(stage!=1&&stage!=2)){clear();return false;}
  if(driven.valid()){if(!(driven==car))clear();return false;}
  if(!(tracked==car)||!g.exists(car)||!g.lights(car)||g.occupied(car)){clear();return false;}
  return true;
 }
};
