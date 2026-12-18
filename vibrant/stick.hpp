#pragma once
#include "state.hpp"
// Adapted from keiranross/lightbar v1.1.0 (GPL-3.0), see UPSTREAM.txt.
// The game's original up/down action triggers the siren blip. Permit the down
// half, otherwise disable the combined action, and debounce an up push until release.
static constexpr u32 vehicle_ud=0x8A81C00C, vehicle_up=0xDEBD7EF6, vehicle_down=0x16D73E1D;
template<class Pad> void hold_stick(Pad& pad){
 const float down=pad.read(vehicle_down);
 if(!(down>0.3f))pad.disable(vehicle_ud);
 const float up=pad.read(vehicle_up);
 if(up>0.1f)pad.debounce(vehicle_ud);
}
