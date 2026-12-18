#pragma once
// A single region snapshot supplies the same checks previously done by two
// VirtualQuery calls. Never cache page permissions across calls.
template<class Address,class Region>
constexpr bool writableRegion80(Address p,unsigned bytes,const Region& m){
 return p>=0x10000 && p+bytes>=p && m.state==0x1000 &&
        m.protect==4 && m.type==0x20000 &&
        p>=(Address)m.base &&
        p-(Address)m.base<=m.size &&
        bytes<=m.size-(p-(Address)m.base);
}
