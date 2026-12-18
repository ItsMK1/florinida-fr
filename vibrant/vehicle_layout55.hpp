#pragma once
#include "vehicle_profile.hpp"
struct SwapRow {u32 hash,count,offset;};
inline constexpr SwapRow rows28[]={{0x5B71746Fu,1u,0u},{0x261509B7u,3u,4u},{0x81063F98u,1u,16u},{0x3DF80C81u,1u,20u},{0x744AF926u,1u,24u},{0x5A64C55Au,1u,28u},{0x06EB1E68u,1u,32u},{0xF58E7BB3u,3u,36u},{0x2366D75Fu,1u,48u},{0x123334F8u,1u,52u},{0xBAB005F7u,1u,56u},{0xA8366104u,1u,60u},{0x3DCFBEADu,1u,64u},{0x0D756428u,1u,68u},{0x2B44C5E3u,1u,72u},{0xF435D7CAu,1u,76u},{0x0E6F0C38u,1u,80u},{0xD7EB1F35u,1u,84u},{0xF06D1B06u,1u,88u},{0x22ABFF83u,1u,92u},{0x235E00E3u,1u,96u},{0x551FE466u,1u,100u},{0xC4F8D32Cu,1u,104u},{0x9FC888CCu,1u,108u}};
inline constexpr u32 stock28[]={0x00000000u,0x00050000u,0x00050000u,0x00050000u,0x000C0000u,0x000C0000u,0x000C3C00u,0x000C3C00u,0x00000000u,0x00060000u,0x00060000u,0x00060000u,0x000A3263u,0x00063800u,0x00050000u,0x00093263u,0x000C3800u,0x000C3800u,0x00000000u,0x00000000u,0x00000000u,0x00000000u,0x00000000u,0x00000000u,0x00000000u,0x00000000u,0x0005383Cu,0x00060000u};
inline constexpr unsigned indices28[]={0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,26,27}; // named roof assignments only

// Exact RP54 census profiles. Logical order remains Buffalo's so preset generation
// and wash timing are unchanged. Physical order differs on the second car.
struct Layout55 {u64 model;u32 type;unsigned rows,words;const u32* stock;unsigned short stockRate=0x3c00;};
inline constexpr u32 stockA55[28]={0x00000000u,0x00050000u,0x00050000u,0x00050000u,0x000C0000u,0x000C0000u,0x000C3028u,0x000C3C00u,0x00000000u,0x00060000u,0x00060000u,0x00060000u,0x000A383Cu,0x0006383Cu,0x00050000u,0x00090000u,0x000C3800u,0x000B3800u,0,0,0,0,0,0,0,0,0,0};
inline constexpr u32 stockB55[28]={0x000034CCu,0x00090000u,0x00090000u,0x00090000u,0x000C0000u,0x000C0000u,0x000C3C00u,0x000C3C00u,0x00003599u,0x000A0000u,0x000A0000u,0x000A0000u,0x000A3263u,0x00063800u,0x00050000u,0x00093263u,0x000C0000u,0x000C3547u,0,0,0,0,0,0,0,0,0x000C0000u,0x000C34CCu};
// RP66: exact 24-row stock pursuit carrier from the RP65 user census.
inline constexpr u32 stockLow66[28]={0,0x50000,0x50000,0x50000,0,0x70000,0x73c00,0x3c00,0,0x60000,0x60000,0x60000,0x80000,0x120000,0x143800,0x83800,0x143800,0x120000,0,0,0,0,0,0,0,0,0xc0000,0xc3415};
inline constexpr u64 capturedLow66=(3878454936ULL<<32)|1072647190ULL;
// RP74: alternate Lowline stock pursuit capture, 47 one-word rows.
// Bank roles are inferred from stock 5/6 assignments, not optical mapping.
inline constexpr unsigned alternateLow74=4;
inline constexpr unsigned lowlinePrimary75=5;
inline constexpr u32 alternateGroup74=0x1CA77D2Du;
inline constexpr u32 altHash74[47]={0x0BCFA580u,0x3167E21Du,0x35416E46u,0x3C7D0851u,0x768AADB7u,0x2DA3BBE1u,0xC25CFBC9u,0x78A7E860u,0x076105D4u,0xE8F50264u,0x1C1B68B0u,0x0E60CD3Bu,0xE646484Du,0x9474A4ABu,0x157126A2u,0x2FFF455Au,0x05587005u,0xDD179F84u,0xEBB1DBC8u,0x09AB7EB5u,0x3A5C50E1u,0x32E8504Du,0x90DFAEE5u,0xB69CB379u,0xF4674172u,0x6C6E8EFAu,0xDCB9F300u,0x4ABD6C26u,0x2B68BBD0u,0xB7BF9023u,0xAE4D7D47u,0xEF9D8DDCu,0x348917B6u,0x06B6AE10u,0xF5750B8Du,0xDB4CD73Du,0xCA1234C8u,0xB54B2AA1u,0x525964E7u,0x4022C07Au,0x7619402Bu,0x861EE036u,0x589A052Du,0x24A26570u,0x8B68F65Fu,0xBC24522Bu,0x4D82A356u};
inline constexpr u32 altStock74[47]={0x00050000u,0x00060000u,0x00050000u,0x00040000u,0x00050000u,0x00060000u,0x00150000u,0x00140000u,0x000E0000u,0x000E0000u,0x00130000u,0x00120000u,0x00060000u,0x000635AAu,0x00063998u,0x00053998u,0x000535AAu,0x00050000u,0x00062E66u,0x00050000u,0x00063998u,0x00053263u,0x00062A66u,0x00053A66u,0x00010000u,0x00010000u,0x00010000u,0x000C0000u,0x000C0000u,0x000C38CAu,0x000C38CAu,0x000C0000u,0x000C0000u,0x000C0000u,0x000C0000u,0x000C0000u,0x000C38CAu,0x000C0000u,0x000C3998u,0x000C3599u,0x000C3599u,0x000C3998u,0x000C0000u,0x000C0000u,0x000C0000u,0x000C34CCu,0x000C34CCu};
inline constexpr unsigned altMap74[28]={0,4,15,16,17,19,1,5,12,13,14,18,20,22,21,23,47,47,47,47,47,47,47,47,47,47,47,47};
inline constexpr u32 altLogical74[28]={0x00050000u,0x00050000u,0x00053998u,0x000535AAu,0x00050000u,0x00050000u,0x00060000u,0x00060000u,0x00060000u,0x000635AAu,0x00063998u,0x00062E66u,0x00063998u,0x00062A66u,0x00053263u,0x00053A66u,0x00000000u,0x00000000u,0x00000000u,0x00000000u,0x00000000u,0x00000000u,0x00000000u,0x00000000u,0x00000000u,0x00000000u,0x00000000u,0x00000000u};
constexpr unsigned altLogicalIndex74(unsigned physical){if(physical==2)return 0;for(unsigned i=0;i<16;++i)if(altMap74[i]==physical)return i;return 28;}
constexpr u32 altExpected74(unsigned physical,const u32* logical){unsigned i=altLogicalIndex74(physical);return i<16?logical[i]:altStock74[physical];}
constexpr u32 groupFor74(unsigned profile){return profile==alternateLow74?alternateGroup74:0xC84B7B84u;}
// Test4: Police Montagne (patrol/fleet.hpp) carries the shared marked bar. Offline
// 1c396010.json: Pursuit slot c84b7b84, descriptor 99f3e778, rate 1.0, 24 rows and
// 28 stock words in profile 2's physical order. A distinct profile so selection
// stays model-exact; live validateDef38 and stock checks still decide every write.
inline constexpr unsigned montagneB76=6;
inline constexpr u64 montagneModel76=0xAB8A9425D879B1C4ULL;
inline constexpr Layout55 layouts55[]={ {buffalo52,0x0017B7B9,24,28,stock28},{0x96F79E5E3405B7E9ULL,0x6BA03902,22,26,stockA55},{0xBF0A70C52349C98FULL,0x99F3E778,24,28,stockB55},{capturedLow66,0xC34DECBA,24,28,stockLow66,0x3b31},{capturedLow66,0xB4F1763D,47,47,altLogical74,0x3c00},{capturedLow66,0x0017B7B9,24,28,stock28,0x3c00},{montagneModel76,0x99F3E778,24,28,stockB55} };
constexpr unsigned layoutIndex55(u64 model){return model==layouts55[1].model?1u:model==layouts55[2].model?2u:model==capturedLow66?3u:model==montagneModel76?montagneB76:0u;}
constexpr bool orderB55(unsigned profile){return profile==2||profile==montagneB76;}
// RP68: explicit mapped-model allowlist. Vehicle source/ownership is irrelevant.
constexpr bool mappedModel68(u64 model){for(const auto& profile:layouts55)if(model==profile.model)return true;return false;}
constexpr bool customModel68(u64 model,bool extraProfiles){return mappedModel68(model)&&(model==buffalo52||extraProfiles);}
constexpr bool driverCandidate68(bool emergencyNative,bool emergencyClass,u64 model){return emergencyNative||emergencyClass||mappedModel68(model);}
constexpr unsigned rowLogical55(unsigned profile,unsigned physical){return !orderB55(profile)?physical:physical<14?physical:physical<16?physical+8:physical-2;}
constexpr unsigned wordPhysical55(unsigned profile,unsigned logical){return profile==1&&logical>=26?28u:!orderB55(profile)||logical<18?logical:logical>=26?logical-8:logical+2;}
constexpr bool availablePreset55(unsigned profile,unsigned preset){return profile==alternateLow74?(preset==0||preset==2||preset==4||preset==6||preset==8||preset==14):(profile!=1||preset!=11);}
constexpr unsigned nextPreset55(unsigned profile,unsigned preset,bool forward,unsigned count){for(unsigned i=0;i<count;++i){preset=(preset+(forward?1:count-1))%count;if(availablePreset55(profile,preset))return preset;}return preset;}

// Montagne regression: the 1c396010.json physical order, stated independently.
// Rows: rows28[:14]+rows28[22:]+rows28[14:22]. Words: stockB55[:18]+stockB55[26:]+stockB55[18:26].
constexpr unsigned montagneRow76(unsigned physical){return physical<14?physical:physical<16?22+(physical-14):14+(physical-16);}
constexpr u32 montagneWord76(unsigned physical){return physical<18?stockB55[physical]:physical<20?stockB55[26+(physical-18)]:stockB55[18+(physical-20)];}
constexpr bool montagneLayout76(){
 bool rowSeen[24]{},wordSeen[28]{};unsigned total=0;
 for(unsigned j=0;j<24;++j){
  const unsigned l=rowLogical55(montagneB76,j);
  if(l!=montagneRow76(j)||rowSeen[l])return false;rowSeen[l]=true;
  for(unsigned k=0;k<rows28[l].count;++k)if(wordPhysical55(montagneB76,rows28[l].offset/4+k)!=total+k)return false;
  total+=rows28[l].count;
 }
 if(total!=28)return false;
 for(unsigned i=0;i<28;++i){
  const unsigned q=wordPhysical55(montagneB76,i);
  if(q>=28||wordSeen[q]||montagneWord76(q)!=stockB55[i]||q!=wordPhysical55(2,i))return false;wordSeen[q]=true;
 }
 for(unsigned j=0;j<24;++j)if(rowLogical55(montagneB76,j)!=rowLogical55(2,j))return false;
 return true;
}
static_assert(montagneLayout76(),"Montagne physical rows/words must match the 1c396010 pursuit descriptor");
static_assert(layoutIndex55(montagneModel76)==montagneB76&&layouts55[montagneB76].model==montagneModel76,"Montagne maps only to its own profile");
static_assert(layouts55[montagneB76].type==0x99F3E778u&&layouts55[montagneB76].rows==24&&layouts55[montagneB76].words==28&&
              layouts55[montagneB76].stock==stockB55&&layouts55[montagneB76].stockRate==0x3c00&&groupFor74(montagneB76)==0xC84B7B84u,
              "Montagne descriptor identity, group and stock B");
static_assert(rowLogical55(montagneB76,14)==22&&rowLogical55(montagneB76,15)==23&&rowLogical55(montagneB76,16)==14&&rowLogical55(montagneB76,23)==21,"rows");
static_assert(wordPhysical55(montagneB76,26)==18&&wordPhysical55(montagneB76,27)==19&&wordPhysical55(montagneB76,18)==20&&wordPhysical55(montagneB76,25)==27,"words");
static_assert(sizeof(layouts55)/sizeof(layouts55[0])==7&&montagneB76!=alternateLow74&&montagneB76!=lowlinePrimary75,"profile index");
static_assert(layoutIndex55(0xBF0A70C52349C98FULL)==2&&layoutIndex55(capturedLow66)==3&&layoutIndex55(buffalo52)==0,"existing mappings unchanged");
// Unknown models and indices stay rejected or identity-mapped; extra profiles stay behind ExactCompatibleVehicles.
static_assert(layoutIndex55(0x1234ULL)==0&&!mappedModel68(0x1234ULL)&&!mappedModel68(montagneModel76^1ULL)&&mappedModel68(montagneModel76),"unknown model");
static_assert(!customModel68(montagneModel76,false)&&customModel68(montagneModel76,true),"exact-compatible gate");
static_assert(!orderB55(7)&&rowLogical55(7,14)==14&&wordPhysical55(7,26)==26&&availablePreset55(montagneB76,11),"unknown profile index");
