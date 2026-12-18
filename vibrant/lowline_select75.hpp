#pragma once
#include "vehicle_layout55.hpp"
struct LowlineOrder75 {unsigned profiles[2];};
constexpr LowlineOrder75 lowlineOrder75(bool primaryOn,bool alternateOn){return primaryOn?LowlineOrder75{{lowlinePrimary75,alternateLow74}}:LowlineOrder75{{alternateLow74,lowlinePrimary75}};}
constexpr bool lowlineReselect75(unsigned profile,bool primaryOn,bool alternateOn){return (profile==alternateLow74&&primaryOn)||(profile==lowlinePrimary75&&!primaryOn&&alternateOn);}
