#pragma once
#include "state.hpp"
// ViceNativeELS MIT: src/main.cpp g_keepSiren (see upstream attribution).
// Skip only the stock horn/manual routine's pattern-1 force-on branch.
inline constexpr u32 horn_pattern_branch=0x038225D5;
inline constexpr unsigned short stock_branch=0x5F75, held_branch=0x9066;
inline bool protect_pattern(Handle current,Handle selected,unsigned stage,unsigned selectedStage,unsigned pattern,bool active,bool restoring){
 return current.valid()&&current==selected&&stage==selectedStage&&stage>=1&&stage<=2&&pattern>=2&&pattern<=4&&active&&!restoring;
}
inline bool expected_branch(unsigned short actual,bool patched){return actual==(patched?held_branch:stock_branch);}
inline unsigned prev_factory(unsigned p){return p>1&&p<=4?p-1:4;}
