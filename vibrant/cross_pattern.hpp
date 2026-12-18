#pragma once
// Stock table layout verified before use by locate28 and equals28.
template<class Word> static inline void makeCross33(const Word (&stock)[26],Word (&out)[26],bool redInner){
 for(unsigned i=0;i<26;++i)out[i]=stock[i];
 // Same-color outer bank off; opposite stock outer bank on.
 for(unsigned i=0;i<5;++i)out[i]=redInner?stock[i]:stock[15];
 for(unsigned i=5;i<10;++i)out[i]=redInner?stock[16]:stock[i];
 out[16]=redInner?stock[9]:stock[16]; // red inner, source roof_siren1
 out[15]=redInner?stock[15]:stock[4]; // blue inner, source roof_siren4
}
