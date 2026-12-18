#pragma once
#include "state.hpp"
struct Pulse { bool red,blue; };
// Pattern IDs: 1=double, 2=triple, 3=rapid alternating, 4=slow alternating, 5=Liberty-inspired quad.
struct RGB {unsigned r,g,b;};
inline RGB color_for(bool first,unsigned scheme){
 if(scheme==2)return first?RGB{12,18,255}:RGB{255,255,255};
 return first?RGB{255,18,12}:RGB{12,18,255};
}
inline Pulse pulse(u64 ms,unsigned pattern=1){
 if(pattern==6)return {true,false}; // steady first color for diagnostics only
 if(pattern==7){bool first=(ms%660)<330;return {first,!first};} // alternating without dark intervals
 unsigned half=400,on=90,step=150,count=2;
 switch(pattern){case 2:half=500;on=75;step=125;count=3;break;
 case 3:half=200;on=150;step=200;count=1;break;
 case 4:half=600;on=330;step=600;count=1;break;
 case 5:half=480;on=65;step=105;count=4;break;default:break;}
 unsigned t=(unsigned)(ms%(half*2)),local=t%half;
 bool lit=local<step*count&&local%step<on;
 return {lit&&t<half,lit&&t>=half};
}
struct alignas(16) Vec3 {float x=0,y=0,z=0,w=0;};
struct Bounds {Vec3 lo,hi;};
inline bool valid_bounds(const Bounds& b){
 const auto l=b.lo,h=b.hi;
 return l.x>=-6&&h.x<=6&&l.y>=-12&&h.y<=12&&l.z>=-5&&h.z<=7&&
 h.x-l.x>=0.5f&&h.x-l.x<=6&&h.y-l.y>=1&&h.y-l.y<=20&&h.z-l.z>=0.4f&&h.z-l.z<=8&&
 l.x<0&&h.x>0&&l.y<0&&h.y>0;
}
enum class LampKind { World, Ground, RoofFill };
struct Lamp {float x,y,z;LampKind kind;unsigned weight;};
struct Layout {Lamp lamps[4];};
// Fewer, elevated sources. Two equally weighted ground fills span the
// vehicle length; the roof fill is close to the real emitter's height.
inline Layout layout(const Bounds& b,bool red,float clearance,float roofClearance,float spread=1.6f){
 const float side=red?-1.f:1.f,edge=red?b.lo.x:b.hi.x;
 const float cy=(b.lo.y+b.hi.y)*0.5f,halfLen=(b.hi.y-b.lo.y)*0.5f;
 const float halfWidth=(b.hi.x-b.lo.x)*0.5f,height=b.hi.z-b.lo.z;
 const float roofZ=b.hi.z+0.08f;
 const float outer=edge+side*(clearance+halfWidth*spread*0.32f);
 const float y=halfLen*0.58f;
 return {{{edge+side*clearance,cy,roofZ,LampKind::World,100},
          {outer,cy+y,b.lo.z+height*0.96f,LampKind::Ground,100},
          {outer,cy-y,b.lo.z+height*0.96f,LampKind::Ground,100},
          {edge+side*roofClearance,cy,roofZ,LampKind::RoofFill,100}}};
}
// Two elevated exterior emitters per active color. They sit beyond the
// body, split along its length, and use no separate cabin/roof fill.
struct ExteriorPair {Lamp lamps[2];};
inline ExteriorPair exterior_pair(const Bounds& b,bool red,float clearance,float spread,float longitudinal=0.55f){
 const float side=red?-1.f:1.f,edge=red?b.lo.x:b.hi.x;
 const float cy=(b.lo.y+b.hi.y)*0.5f,halfLen=(b.hi.y-b.lo.y)*0.5f;
 const float halfWidth=(b.hi.x-b.lo.x)*0.5f;
 const float x=edge+side*(clearance+halfWidth*spread*0.32f);
 const float y=halfLen*longitudinal;
 const float z=b.hi.z+0.08f;
 return {{{x,cy+y,z,LampKind::World,50},{x,cy-y,z,LampKind::World,50}}};
}
// Optional single-source layout: same lateral and vertical placement,
// midpoint of the two original sources, total phase intensity preserved.
inline Lamp combined_exterior(const ExteriorPair& pair){
 const auto& a=pair.lamps[0];const auto& b=pair.lamps[1];
 return {(a.x+b.x)*0.5f,(a.y+b.y)*0.5f,(a.z+b.z)*0.5f,LampKind::World,a.weight+b.weight};
}
// Boost actual blue phase, including the blue/white scheme; cap total at 1200.
inline unsigned phase_intensity(unsigned base,bool first,unsigned scheme,unsigned bluePercent){
 const bool blue=scheme==2?first:!first;
 unsigned value=blue?base*bluePercent/100:base;return value>1200?1200:value;
}
struct FlashClock {Handle car{};u64 start=0;bool active=false;unsigned mode=0;
 Pulse update(Handle h,bool on,u64 now,unsigned pattern=1){if(!on||!h.valid()){active=false;car={};mode=0;return {false,false};}if(!active||!(car==h)||mode!=pattern){active=true;car=h;start=now;mode=pattern;}return pulse(now-start,pattern);}
};

// Observe the game frame counter only from an already accepted script context.
// A missing frame is a frame without an accepted lighting update, not proof of a missing GPU draw.
struct FrameCoverage {
 bool have=false; u32 last=0; unsigned unique=0, duplicates=0, missed=0, maxGap=0, resets=0;
 void inactive(){have=false;}
 bool observe(u32 frame){
  if(!have){have=true;last=frame;++unique;return true;}
  u32 delta=frame-last;
  if(delta==0){++duplicates;return false;}
  last=frame;++unique;
  if(delta>0x7fffffffu){++resets;return true;}
  if(delta>maxGap)maxGap=delta;
  missed+=delta-1;return true;
 }
};

// A rejected script context must not consume the frame; retry until accepted.
inline bool frame_due(bool haveAttempt,u32 attempted,u32 observed){return !haveAttempt||attempted!=observed;}
