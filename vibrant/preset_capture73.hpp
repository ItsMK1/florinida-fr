#pragma once
#include "state.hpp"
struct PresetCapture73 {
 Handle car{}; bool captured=false;
 void reset(){*this=PresetCapture73{};}
 bool pending(Handle h) const {return h.valid()&&(!(car==h)||!captured);}
 bool allow(Handle h,unsigned stage,unsigned mode){
  if(!pending(h)||stage!=2||mode!=1)return false;
  car=h;captured=true;return true;
 }
};
