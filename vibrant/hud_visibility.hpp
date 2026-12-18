#pragma once
// HUD-only state. A single atomic 64-bit snapshot carries status and heartbeat.
// The worker reads its current time AFTER the snapshot; modulo subtraction
// remains valid across the 32-bit millisecond counter rollover.
inline constexpr unsigned hudActiveBit=512u,hudFaultBit=1024u;
inline constexpr unsigned hudFreshMs=10000u,hudExitGraceMs=500u;
inline unsigned long long hud_snapshot(unsigned status,unsigned tick){return ((unsigned long long)tick<<32)|status;}
struct HudVisibility {
 unsigned display=0,lastActiveTick=0;
 bool haveActive=false;
 unsigned update(unsigned status,unsigned tick,unsigned now){
  if((status&hudFaultBit)||now-tick>=hudFreshMs){haveActive=false;display=0;return 0;}
  if(status&hudActiveBit){haveActive=true;lastActiveTick=tick;display=status;return display;}
  if(haveActive&&now-lastActiveTick<hudExitGraceMs)return display;
  haveActive=false;display=0;return 0;
 }
};

struct HudRecovery76 {
 bool wasFocused=false,everFocused=false,keyDown=false,pending=false;
 unsigned manual=0;
 void observe(bool focused,bool chord){
  if(focused&&!wasFocused&&everFocused)pending=true;
  if(focused&&chord&&!keyDown){pending=true;++manual;}
  keyDown=focused&&chord;
  everFocused|=focused;
  wasFocused=focused;
 }
 bool take(bool visible){
  if(!visible||!pending)return false;
  pending=false;return true;
 }
};
