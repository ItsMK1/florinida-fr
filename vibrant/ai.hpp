#pragma once
#include "cache.hpp"
struct AIEntry {Handle h{};FlashClock clock{};GeometryMemo geometry{};bool far=false;};
struct AITracker {
 static constexpr unsigned capacity=4;
 AIEntry cars[capacity]{};unsigned count=0;
 static bool eligible(Handle h,Handle current,Handle parked){return h.valid()&&!(h==current)&&!(h==parked);}
 void replace(const Handle* selected,unsigned n){
  AIEntry next[capacity]{};unsigned used=0;
  for(unsigned i=0;i<n&&used<capacity;++i){Handle h=selected[i];if(!h.valid())continue;bool duplicate=false;for(unsigned j=0;j<used;++j)if(next[j].h==h)duplicate=true;if(duplicate)continue;
   next[used].h=h;for(unsigned j=0;j<count;++j)if(cars[j].h==h){next[used]=cars[j];break;}++used;
  }for(unsigned i=0;i<capacity;++i)cars[i]=next[i];count=used;
 }
};

// Sorted bounded selection; a duplicate handle never consumes another slot.
struct AISelection {
 Handle handles[AITracker::capacity]{};float distances[AITracker::capacity]{};unsigned count=0;
 bool add(Handle h,float d,unsigned limit){
  if(!h.valid()||!(d>=0)||!limit)return false; if(limit>AITracker::capacity)limit=AITracker::capacity;
  for(unsigned i=0;i<count;++i)if(handles[i]==h)return false;
  unsigned at=0;while(at<count&&distances[at]<=d)++at;if(at>=limit)return false;
  if(count<limit)++count;for(unsigned i=count-1;i>at;--i){handles[i]=handles[i-1];distances[i]=distances[i-1];}
  handles[at]=h;distances[at]=d;return true;
 }
};

// Short-lived classification only. Existence and active lights are still checked
// separately. Full handles prevent aliasing by low-word reuse.
struct EmergencyMemo {
 struct Entry {Handle h{};u64 until=0;bool emergency=false;};
 Entry entries[128]{};unsigned hits=0,reads=0,next=0;
 // A still-valid negative classification needs no existence query: it cannot
 // be drawn anyway. Positive entries always pass the original existence check.
 bool cachedNegative(Handle h,u64 now){if(!h.valid())return false;for(const auto& e:entries)if(e.h==h&&now<e.until&&!e.emergency){++hits;return true;}return false;}
 template<class F> bool get(Handle h,u64 now,F query,unsigned negativeMs=2000){
  if(!h.valid())return false;
  Entry* slot=nullptr;
  for(auto& e:entries){if(e.h==h){if(now<e.until){++hits;return e.emergency;}slot=&e;break;}if(!slot&&(!e.h.valid()||now>=e.until))slot=&e;}
  if(!slot)slot=&entries[next++%128];
  bool v=query();++reads;*slot={h,now+(v?2000:negativeMs),v};return v;
 }
};
// Distance from the last accepted scan. Hysteresis avoids switching geometry
// repeatedly near the threshold. Zero disables the single-emitter AI LOD.
inline bool distant_lighting(bool wasFar,float distanceSquared,unsigned threshold){
 if(!threshold||!(distanceSquared>=0))return false;
 float edge=(float)threshold+(wasFar?-5.f:5.f);
 if(edge<1)edge=1;
 return distanceSquared>=edge*edge;
}
