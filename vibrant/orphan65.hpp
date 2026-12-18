#pragma once
#include "state.hpp"
// Only remember complete snapshots of our own last verified writes when their
// owner disappears. No addresses are stored or used as authority to write.
struct Orphan65 {
 struct Entry {u64 model=0; unsigned short rate=0; unsigned profile=0; u32 words[28]{};};
 Entry entries[8]{}; unsigned next=0;
 void remember(u64 model,unsigned short rate,const u32* words,unsigned profile=0){
  if(!model)return;auto& e=entries[next++%8];e.model=model;e.rate=rate;e.profile=profile;for(unsigned i=0;i<28;++i)e.words[i]=words[i];
 }
};
