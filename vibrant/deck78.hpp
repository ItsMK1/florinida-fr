#pragma once
#include "vehicle_layout55.hpp"
#include "preset_pack.hpp"
inline constexpr u32 hash58[]={0xbcfa580u,0x3167e21du,0x35416e46u,0x3c7d0851u,0x768aadb7u,0x2da3bbe1u,0xc25cfbc9u,0x78a7e860u,0x76105d4u,0xe8f50264u,0x1c1b68b0u,0xe60cd3bu,0xe646484du,0x9474a4abu,0x157126a2u,0x2fff455au,0x5587005u,0xdd179f84u,0xebb1dbc8u,0x9ab7eb5u,0x3a5c50e1u,0x32e8504du,0x90dfaee5u,0xb69cb379u,0xf4674172u,0x6c6e8efau,0xdcb9f300u,0x4abd6c26u,0x2b68bbd0u,0xef9d8ddcu,0x348917b6u,0xdb4cd73du,0xca1234c8u,0xb7bf9023u,0xae4d7d47u,0x6b6ae10u,0xf5750b8du,0xcac8c433u,0xfffb2e97u,0xbc24522bu,0x8b68f65fu,0xae55f62du,0x37fb0979u,0x2ea9f6dfu,0xb9248bceu,0xc75f2843u,0xd997ccb4u,0x5568c45cu,0x4d82a356u,0x24a26570u,0x6126da4cu,0x4b443444u,0xb54b2aa1u,0x525964e7u,0x4022c07au,0x7619402bu,0x861ee036u,0x589a052du};
inline constexpr u32 stock58[]={0x523adu,0xc0000u,0xc3355u,0xc3599u,0x60000u,0x50000u,0x5383cu,0x5383cu,0x5383cu,0x60000u,0x60000u,0x60000u,0xc3440u,0xc3041u,0x60000u,0x50000u,0xc3440u,0xc3040u,0x62e66u,0x50000u,0x63998u,0x53263u,0x62a66u,0x53a66u,0x10000u,0x10000u,0xc0000u,0xc3263u,0xc0000u,0x634ccu,0x53aa3u,0xc2a66u,0xc30c7u,0xc2a66u,0xc30c7u,0xc2a66u,0xc30c4u,0x50000u,0x60000u,0xc32b8u,0xc32b8u,0x50000u,0x60000u,0x50000u,0x60000u,0x50000u,0x60000u,0x50000u,0xc0000u,0xc0000u,0xa3800u,0x90000u,0x90000u,0xa383bu,0x90000u,0xa0000u,0x9383bu,0xa0000u};
// RP78: bank assignments inferred from factory curves. Physical locations unknown.
struct Bank78 {unsigned count;u32 type;unsigned short rate;const u32 *hash,*stock;};
inline constexpr Bank78 banks78[]={{58,0xa230d0c0,0x3b31,hash58,stock58},{47,0xb4f1763d,0x3c00,altHash74,altStock74}};
constexpr bool candidate78(u32 word){return (word>>16)==5||(word>>16)==6;}
constexpr u32 frame78(const Bank78& b,unsigned i,unsigned preset,unsigned pulse){
 u32 stock=b.stock[i];if(!candidate78(stock))return stock;
 bool left=(stock>>16)==5;
 if(curve42(preset))return left?0x50000u:0x60000u;
 // Split the two inferred sides into alternating inner/outer sub-banks.
 unsigned rank=0;for(unsigned j=0;j<i;j++)if((b.stock[j]>>16)==(stock>>16))++rank;
 unsigned mask=presets36[preset].pulses[pulse].mask;
 unsigned side=left?(rank%2?leftInner36:leftOuter36):(rank%2?rightInner36:rightOuter36);
 return mask&side?(left?0x20000u:0x30000u):0u;
}


// Precompute all RP78 words at compile time; no rank scans during playback.
struct DeckFrames80 {u32 values[2][presetCount36][8][58]{};};
constexpr DeckFrames80 makeDeckFrames80(){
 DeckFrames80 t{};
 for(unsigned b=0;b<2;++b)
  for(unsigned p=0;p<presetCount36;++p)
   for(unsigned k=0;k<presets36[p].count;++k)
    for(unsigned i=0;i<banks78[b].count;++i)t.values[b][p][k][i]=frame78(banks78[b],i,p,k);
 return t;
}
inline constexpr auto deckFrames80=makeDeckFrames80();
