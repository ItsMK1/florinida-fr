#pragma once
// DVI is animated by the game, not the plugin. Only a confirmed, unchanged
// on-hold can use the slower control path. Transitions always check immediately.
constexpr bool dviIdle46(bool curve,bool on,bool confirmed,bool samePreset,bool sameStage){
 return curve&&on&&confirmed&&samePreset&&sameStage;
}
constexpr bool dviModeDue46(bool idle,bool inputEdge,unsigned long long now,unsigned long long nextMode,unsigned long long nextGuard){
 return !idle||inputEdge||now>=nextMode||now>=nextGuard;
}
constexpr unsigned dviTick46(bool idle,bool lighting,bool ai,unsigned normal,unsigned relaxed){
 return idle&&!lighting&&!ai&&relaxed>normal?relaxed:normal;
}
