#pragma once
#include "vehicle_layout55.hpp"
#include "preset_pack.hpp"
// Keep the explicit user selection independent of a temporary compatible preset.
struct PatternPreference69 {
 unsigned selected=1;
 unsigned effective(unsigned profile) const {
  return availablePreset55(profile,selected)?selected:profile==alternateLow74?0:nextPreset55(profile,selected,true,presetCount36);
 }
 unsigned navigate(unsigned profile,unsigned displayed,bool forward){
  selected=nextPreset55(profile,displayed,forward,presetCount36);return selected;
 }
};
