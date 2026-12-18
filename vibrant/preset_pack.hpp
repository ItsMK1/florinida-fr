#pragma once
// Pattern 4 layout. RP37: real-world-inspired patterns, not manufacturer-identical timing.
constexpr unsigned bit36(unsigned i){return 1u<<i;}
constexpr unsigned leftOuter36=bit36(15)|bit36(4)|bit36(0)|bit36(1)|bit36(2)|bit36(3);
constexpr unsigned rightOuter36=bit36(12)|bit36(7)|bit36(8)|bit36(9)|bit36(10)|bit36(11);
constexpr unsigned leftInner36=bit36(14)|bit36(5),rightInner36=bit36(13)|bit36(6);
constexpr unsigned left36=leftOuter36|leftInner36,right36=rightOuter36|rightInner36;
constexpr unsigned crossA36=leftInner36|rightOuter36,crossB36=rightInner36|leftOuter36;
constexpr unsigned whiteL36=bit36(16),whiteR36=bit36(17),white36=whiteL36|whiteR36;
constexpr unsigned amberL36=bit36(27),amberR36=bit36(26),amber36=amberL36|amberR36;
constexpr unsigned allRB36=left36|right36;
struct Pulse36 {unsigned mask,on,off;};
struct Preset36 {const char* name;unsigned count;Pulse36 pulses[8];};
// Independent Legacy WeCan-inspired sequences. Group members share a mask;
// no rapid auxiliary changes inside a burst. Holds are minimum confirmed times,
// not optical timing. Longer gaps give the engine time to apply the refresh.
// Timings are original approximations of published pattern families, not manufacturer firmware.
constexpr Preset36 presets36[]={
 {"W Split",2,{{left36,175,85},{right36,175,85}}},
 {"Crossfire",2,{{crossA36,140,85},{crossB36,140,85}}},
 {"W Double",4,{{left36|whiteR36|amberL36,115,85},{left36|whiteR36|amberL36,115,180},{right36|whiteL36|amberR36,115,85},{right36|whiteL36|amberR36,115,180}}},
 {"W SigAlert",6,{{crossA36|whiteR36|amberL36,105,80},{crossA36|whiteR36|amberL36,105,80},{crossA36|whiteR36|amberL36,105,190},{crossB36|whiteL36|amberR36,105,80},{crossB36|whiteL36|amberR36,105,80},{crossB36|whiteL36|amberR36,105,190}}},
 {"W Comet",8,{{left36|amberL36,100,80},{left36|amberL36,100,80},{left36|amberL36,100,80},{left36|amberL36,100,220},{right36|amberR36,100,80},{right36|amberR36,100,80},{right36|amberR36,100,80},{right36|amberR36,100,220}}},
 {"W Action",6,{{crossA36|whiteR36|amberL36,125,85},{crossB36|whiteL36|amberR36,125,85},{allRB36|white36|amber36,115,85},{allRB36|white36|amber36,115,200},{left36,125,85},{right36,125,180}}},
 {"FS Double 80",4,{{left36,135,85},{left36,135,395},{right36,135,85},{right36,135,395}}},
 {"FS Double120",4,{{crossA36,100,80},{crossA36,100,220},{crossB36,100,80},{crossB36,100,220}}},
 {"FS Triple90",6,{{left36|whiteR36|amberL36,100,80},{left36|whiteR36|amberL36,100,80},{left36|whiteR36|amberL36,100,207},{right36|whiteL36|amberR36,100,80},{right36|whiteL36|amberR36,100,80},{right36|whiteL36|amberR36,100,207}}},
 {"FS Quad75",8,{{crossA36|amberL36,100,80},{crossA36|amberL36,100,80},{crossA36|amberL36,100,80},{crossA36|amberL36,100,160},{crossB36|amberR36,100,80},{crossB36|amberR36,100,80},{crossB36|amberR36,100,80},{crossB36|amberR36,100,160}}},
 {"FS Legend",8,{{left36,110,85},{left36,110,85},{right36,110,85},{right36,110,175},{allRB36|white36|amber36,110,85},{allRB36|white36|amber36,110,175},{crossA36,125,85},{crossB36,125,180}}},
 {"Amber Sweep",2,{{amberL36,200,100},{amberR36,200,100}}},
 // Video-inspired hard outer/inner alternation, independent of global speed.
 {"DVI Sync",2,{{leftOuter36|rightOuter36,400,100},{leftInner36|rightInner36,400,100}}},
 // Native curve probes: actual intensity curves unknown, not confirmed DVI.
 {"DVI Ultra 12",2,{{allRB36,1600,100},{allRB36,1600,100}}},
 {"DVI Ultra",2,{{allRB36,1600,100},{allRB36,1600,100}}}
};
constexpr unsigned presetCount36=sizeof(presets36)/sizeof(presets36[0]);
static_assert(presetCount36<=15,"HUD 4 bit custom index");
static_assert((left36&right36)==0&&(left36|right36)==0xffffu,"all red/blue assignments");
static_assert((crossA36&crossB36)==0&&(crossA36|crossB36)==0xffffu,"cross banks");
template<class Word> inline void makePulse36(const Word (&stock)[28],Word (&out)[28],unsigned mask){
 for(unsigned i=0;i<28;++i)out[i]=stock[i];
 for(unsigned i=0;i<16;++i)out[i]=(mask&bit36(i))?((left36&bit36(i))?0x20000u:0x30000u):0;
 // RP35 candidates: index 1 front white, index 4 rear amber. Exact visual timing not yet verified.
 out[16]=(mask&whiteL36)?0x10000u:0;out[17]=(mask&whiteR36)?0x10000u:0;
 out[26]=(mask&amberR36)?0x40000u:0;out[27]=(mask&amberL36)?0x40000u:0;
}

// Scale requested holds only; acknowledgement latency is still measured separately.
constexpr unsigned scaledHold41(unsigned ms,unsigned speed,unsigned floor){unsigned scaled=(ms*100u+speed-1)/speed;return scaled<floor?floor:scaled;}

// RP49: Alternate has explicit requested millisecond holds, independent of global speed.
constexpr unsigned alternateHold49(unsigned ms){return ms>=65&&ms<=1000?ms:400;}
constexpr unsigned onHold49(unsigned p,unsigned pulse,unsigned speed,unsigned alternateMs){return p==12?alternateHold49(alternateMs):scaledHold41(presets36[p].pulses[pulse].on,speed,65);}
constexpr unsigned offHold49(unsigned p,unsigned pulse,unsigned speed){return p==12?100:scaledHold41(presets36[p].pulses[pulse].off,speed,40);}

// Preserve unknown channels and turn auxiliary lights off. Use only animation
// indices already observed in stock Pattern 1; curve shape is unknown.
constexpr bool curve42(unsigned p){return p>=13 && p<presetCount36;}
// RP45 isolates the cost of animated channels at identical curve and speed.
constexpr unsigned curveMask45(unsigned p){
 constexpr unsigned eight=leftInner36|rightInner36|bit36(0)|bit36(2)|bit36(8)|bit36(10);
 constexpr unsigned twelve=eight|bit36(4)|bit36(15)|bit36(7)|bit36(12);
 return p==13?twelve:allRB36;
}
template<class Word> inline void makeCurve42(const Word (&stock)[28],Word (&out)[28],unsigned preset){
 const unsigned mask=curveMask45(preset);
 makePulse36(stock,out,mask);
 for(unsigned i=0;i<16;++i){bool left=(left36&bit36(i))!=0;unsigned index=left?5:6;out[i]=(mask&bit36(i))?(index<<16):0;}
}
// Anchor the requested interval to the native request, but guarantee a
// minimum acknowledged interval. Never catch up by skipping a phase.
constexpr unsigned long long deadline42(unsigned long long requested,unsigned long long acknowledged,unsigned duration,unsigned minimum){
 auto nominal=requested+duration;auto safe=acknowledged+minimum;return nominal>safe?nominal:safe;
}

// Binary16 playback multipliers: stock 1.0, Ultra 12 0.3125, full Ultra 0.375.
constexpr unsigned short rate44(unsigned preset){return preset==14?0x3600u:curve42(preset)?0x3500u:0x3c00u;}
