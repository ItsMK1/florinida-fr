#pragma once
// RP10: the only experimental write is binary16 0.5 -> 1.0, and its reversal.
constexpr unsigned short speed_original=0x3800, speed_trial=0x3c00;
inline bool speed_identity(unsigned slot,unsigned id,unsigned long long resource){return slot==0xAF0295EAu&&id==0xEB2C875Cu&&resource==0x0268C00593B5FC21ULL;}
inline bool speed_page(unsigned long state,unsigned long protect,unsigned long type){return state==0x1000&&protect==4&&type==0x20000;}
