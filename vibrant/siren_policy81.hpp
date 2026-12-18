#pragma once
#include "state.hpp"
// Stock audio ownership is separate from the existing siren stage machine.
inline constexpr unsigned sirenCount82=3,airhorn83=4,audioCount83=4,hornCount85=8;
inline constexpr unsigned sirenMask84=((1u<<(sirenCount82+1))-2u);
inline constexpr const char* sirenNames81[]={"STOCK","WAIL","SWEEP","ALT SWEEP","AIR HORN"};
inline constexpr const wchar_t* sirenFiles82[]={nullptr,L"VIbrant-Sirens\\WAIL.wav",L"VIbrant-Sirens\\SWEEP.wav",L"VIbrant-Sirens\\ALTSWEEP.wav",nullptr};
inline constexpr const wchar_t* hornFiles85[]={nullptr,L"VIbrant-Sirens\\HORNS\\OMEGA90.wav",L"VIbrant-Sirens\\HORNS\\SSP.wav",L"VIbrant-Sirens\\HORNS\\UNITROL.wav",L"VIbrant-Sirens\\HORNS\\FIRETRUCK.wav",L"VIbrant-Sirens\\HORNS\\WHELEN_ORIGINAL.wav",L"VIbrant-Sirens\\HORNS\\FS_SSP_OLT.wav",L"VIbrant-Sirens\\HORNS\\FS_UTL_OLT_R.wav",L"VIbrant-Sirens\\HORNS\\FS_UTL_OLT.wav"};
inline constexpr const char* hornNames85[]={nullptr,"OMEGA 90","SSP","UNITROL","FIRE TRUCK","CUSTOM EQD","FS SSP OLT","FS UTL OLT R","FS UTL OLT"};
constexpr unsigned validHorn85(unsigned n){return n>=1&&n<=hornCount85?n:1;}
constexpr unsigned nextSiren81(unsigned t){return t>=1&&t<sirenCount82?t+1:1;}
constexpr unsigned pickSiren82(unsigned selected,unsigned mask){
 if(selected>=1&&selected<=sirenCount82&&(mask&(1u<<selected)))return selected;
 for(unsigned i=1;i<=sirenCount82;++i)if(mask&(1u<<i))return i;
 return 0;
}
constexpr unsigned nextLoaded82(unsigned selected,unsigned mask){
 for(unsigned i=0;i<sirenCount82;++i){selected=nextSiren81(selected);if(mask&(1u<<selected))return selected;}
 return 0;
}
constexpr unsigned sirenDesired81(bool enabled,bool focused,bool pursuit,bool restoring,bool lights,unsigned selected){
 return enabled&&focused&&pursuit&&!restoring&&lights&&selected>=1&&selected<=sirenCount82?selected:0;
}
// L3 is level-triggered, not an edge: release resumes the chosen siren.
constexpr unsigned audioDesired83(bool enabled,bool runtime,bool focused,bool car,bool restoring,unsigned stage,bool lights,bool horn,unsigned selected,unsigned mask){
 if(!enabled||!focused||!car||restoring)return 0;
 if(horn&&(mask&(1u<<airhorn83)))return airhorn83;
 return runtime&&stage==2&&lights&&selected>=1&&selected<=sirenCount82&&(mask&(1u<<selected))?selected:0;
}
constexpr bool backgroundMute84(bool enabled,bool runtime,bool focused,bool car,bool restoring,unsigned stage,bool lights,unsigned selected,unsigned mask){
 return enabled&&runtime&&!focused&&car&&!restoring&&stage==2&&lights&&selected>=1&&selected<=sirenCount82&&(mask&(1u<<selected));
}
constexpr bool hornPressed83(bool enabled,bool connected,unsigned buttons){return enabled&&connected&&(buttons&0x40)!=0;}
constexpr bool sirenFresh81(unsigned now,unsigned heartbeat){return now-heartbeat<750u;}
struct SirenMute81 {
 Handle owner{};u64 nextCheck=0;
 template<class G> void release(G& g,Handle current,unsigned stage,bool restoring){
  if(!owner.valid())return;
  // Never unmute the current lights-only/off car. Restore a previous
  // still-live, lights-on cruiser or the current confirmed pursuit.
  if(g.exists(owner)&&g.lights(owner)&&(!(owner==current)||(stage==2&&!restoring)))g.mute(owner,false);
  owner={};nextCheck=0;
 }
 template<class G> void tick(G& g,Handle current,unsigned stage,bool restoring,unsigned requested,unsigned playing,u64 now,bool retain=false){
  bool same=owner.valid()&&owner==current;
  bool need=(requested&&playing)||retain;
  bool eligible=need&&stage==2&&!restoring&&current.valid()&&g.lights(current);
  if(owner.valid()&&(!same||!eligible))release(g,current,stage,restoring);
  if(eligible){
   if(!owner.valid()){g.mute(current,true);owner=current;nextCheck=now+100;}
   else if(now>=nextCheck){nextCheck=now+100;if(g.sound(current))g.mute(current,true);}
  }
 }
};
struct SirenPad81 {
 bool holding=false,armed=false,prior=false;u64 since=0;
 void reset(){holding=armed=prior=false;since=0;}
 bool sample(bool active,unsigned buttons,u64 now,unsigned modifier,unsigned hold){
  if(!active||(buttons&modifier)!=modifier){reset();return false;}
  bool up=(buttons&4)!=0;
  if(!holding){holding=true;since=now;prior=up;return false;}
  if(!armed){if(now-since>=hold&&!(buttons&15))armed=true;prior=up;return false;}
  bool edge=up&&!prior&&(buttons&15)==4;prior=up;return edge;
 }
};
