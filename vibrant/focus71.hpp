#pragma once
// Losing focus is not a lighting lifecycle event. Continue guarded playback
// on VISE callbacks, but accept no input while unfocused. On returning, allow
// a fresh bounded acquisition if playback ended for a real vehicle change.
struct Focus71 {
 enum Edge { None, Lost, Gained };
 bool initialized=false, foreground=false;
 Edge observe(bool focused){
  if(!initialized){initialized=true;foreground=focused;return None;}
  if(foreground==focused)return None;
  foreground=focused;return focused?Gained:Lost;
 }
 bool inputAllowed()const{return initialized&&foreground;}
 bool retryOnReturn(Edge e,bool active,bool fatal)const{return e==Gained&&!active&&!fatal;}
};
