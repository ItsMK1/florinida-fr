#pragma once
// Pattern 4 includes all four center slots. Stock values from RP24 capture.
// Candidate index 1 from Pattern 2 front centers; index 4 from Pattern 2 rear inner slots.
struct AuxPhase35 {const char* label; unsigned leftFront,rightFront,leftRear,rightRear;};
constexpr AuxPhase35 aux35[]={
 {"ALL named roof emitters off",0x0u,0x0u,0x0u,0x0u},
 {"FRONT left takedown only (index 1 candidate)",0x10000u,0x0u,0x0u,0x0u},
 {"FRONT right takedown only (index 1 candidate)",0x0u,0x10000u,0x0u,0x0u},
 {"FRONT both takedowns (index 1 candidate)",0x10000u,0x10000u,0x0u,0x0u},
 {"REAR left center only (stock 4 assignment)",0x0u,0x0u,0x70000u,0x0u},
 {"REAR right center only (stock 4 assignment)",0x0u,0x0u,0x0u,0x7383cu},
 {"REAR both centers (stock 4 assignments)",0x0u,0x0u,0x70000u,0x7383cu},
 {"REAR left center (index 4 candidate)",0x0u,0x0u,0x40000u,0x0u},
 {"REAR right center (index 4 candidate)",0x0u,0x0u,0x0u,0x40000u},
 {"REAR both centers (index 4 candidate)",0x0u,0x0u,0x40000u,0x40000u}
};
constexpr unsigned auxCount35=sizeof(aux35)/sizeof(aux35[0]);
constexpr unsigned auxIndices35[]={16,17,27,26};
template<class Word> static inline void makeAux35(const Word (&stock)[28],Word (&out)[28],unsigned phase){
 for(unsigned i=0;i<28;++i)out[i]=stock[i];
 if(phase>=auxCount35)return;
 for(unsigned i=0;i<18;++i)out[i]=0;
 out[26]=out[27]=0;
 auto p=aux35[phase];out[16]=p.leftFront;out[17]=p.rightFront;out[27]=p.leftRear;out[26]=p.rightRear;
}
