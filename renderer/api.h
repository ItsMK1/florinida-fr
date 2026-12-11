#pragma once
#include <stdint.h>
// Single-producer, normalized coordinates. Text uses RGBA and UTF-16.
struct HudApi {
    void (*rect)(float,float,float,float,uint32_t);
    void (*text)(const wchar_t*,float,float,float,uint32_t,int,int);
    void (*publish)();
    void (*clear)();
    void (*handset)(float,float,float,float);
    void (*badge)(float,float,float,float);
    void (*portrait)(uint64_t,float,float,float,float,float,float,float,float);
    void (*licensePaper)(float,float,float,float);
};
using StartHud = const HudApi* (*)(const wchar_t*);
