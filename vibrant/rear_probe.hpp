#pragma once
// Verified Pattern 3 payload word positions. Left/right refer to the vehicle.
// Rear inner and side-end slots are normally off; applying known steady
// assignments to these slots is experimental, not a verified physical mapping.
struct RearProbePhase { const char* label; unsigned redMask,blueMask; };
constexpr RearProbePhase rearProbe34[]={
 {"ALL named roof emitters OFF (active group control)",0,0},
 {"REAR left outer only (roof_siren10)",1u<<8,0},
 {"REAR right outer only (roof_siren7)",0,1u<<0},
 {"REAR left inner only (roof_siren9)",1u<<12,0},
 {"REAR right inner only (roof_siren8)",0,1u<<13},
 {"SIDE left bank only (roof_siren11)",(1u<<5)|(1u<<6)|(1u<<7),0},
 {"SIDE right bank only (roof_siren5)",0,(1u<<1)|(1u<<2)|(1u<<3)},
 {"SIDE left end only (roof_siren12)",1u<<17,0},
 {"SIDE right end only (roof_siren6)",0,1u<<14},
 {"FRONT inner pair only (positive control)",1u<<16,1u<<15}
};
constexpr unsigned rearProbeCount34=sizeof(rearProbe34)/sizeof(rearProbe34[0]);
constexpr unsigned rearProbeWriteMask34=0x3f3ffu; // 0..9, 12..17; leave center and unknown records unchanged
static_assert(rearProbeCount34==10,"phase count");
template<class Word> static inline void makeRear34(const Word (&stock)[26],Word (&out)[26],unsigned phase){
 for(unsigned i=0;i<26;++i)out[i]=stock[i];
 if(phase>=rearProbeCount34)return;
 auto p=rearProbe34[phase];
 for(unsigned i=0;i<18;++i){unsigned bit=1u<<i;if(rearProbeWriteMask34&bit)out[i]=(p.redMask&bit)?stock[9]:(p.blueMask&bit)?stock[4]:stock[16];}
}
