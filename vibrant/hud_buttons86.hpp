#pragma once
#include "hud_visibility.hpp"
// Existing audio status nibble is published from the confirmed playing tone.
constexpr unsigned hudLitKey86(unsigned status){
 if(!(status&hudActiveBit)||(status&hudFaultBit))return 0;
 const unsigned tone=(status>>13)&15,mode=status&3;
 return tone==4?4:(mode==2&&tone>=1&&tone<=3?tone:0);
}
