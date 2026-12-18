#pragma once
// Florinida FR 0.7.0 (added 2026-12-18): optional reflected light for the player's car only.
// The companion mirrors upstream VIbrant 0.15.5's confirmed synchronized wash (customWash51
// with the estimate off). FR chooses the levels in its own menu. There is no INI key, hotkey or
// external hook in the companion. Off is the default and keeps Test5 behaviour: with brightness 0,
// no world-light native is ever called.
// Shared by FR's radio thread (menu, saved levels, calls to the export) and VIbrantFR.asi.
// The companion defines FFR_LIGHT_COMPANION first to skip FR's menu names.
// FR's script bridge (FfrVibrantV1) is not involved.
namespace ffrlight {
constexpr unsigned brightnessCount=4,rangeCount=3,defaultRange=1;
// Upstream IntensityPercent scale (0..1200; 800 is upstream's default). Off, Low, Medium, High.
constexpr unsigned brightnessPercent[brightnessCount]={0,200,400,800};
// Upstream RangeMeters scale (1..60; 38 is upstream's default). Short, Medium, Long.
constexpr unsigned rangeMeters[rangeCount]={12,25,38};
constexpr unsigned maxBrightness=800,minRange=12,maxRange=38,staleMs=1500;
constexpr bool valid(unsigned brightness,unsigned range){
    return brightness==0||(brightness<=maxBrightness&&range>=minRange&&range<=maxRange);
}
constexpr unsigned brightnessLevel(unsigned saved){return saved<brightnessCount?saved:0;}
constexpr unsigned rangeLevel(unsigned saved){return saved<rangeCount?saved:defaultRange;}
constexpr unsigned packLevels(unsigned brightness,unsigned range){return (brightness&0xffu)|((range&0xffu)<<8);}
constexpr unsigned packedBrightness(unsigned packed){return brightnessLevel(packed&0xffu);}
constexpr unsigned packedRange(unsigned packed){return rangeLevel((packed>>8)&0xffu);}
struct Request{unsigned brightness,range;};
// What FR sends for the saved levels. Off sends 0, 0.
constexpr Request toSend(unsigned packed){ // not "request": tests/confirm.cpp defines that as a macro
    const unsigned b=packedBrightness(packed);
    return {brightnessPercent[b],b?rangeMeters[packedRange(packed)]:0u};
}
// FfrVibrantLightV1 replies. notLoaded is FR-only: the companion or its light export is missing.
enum Status:int{notLoaded=-3,unavailable=-2,invalid=-1,inactive=0,active=1};
// Companion gate, in order: 3 invalid, 1 off, 4 unavailable, 2 stale setting,
// 5 no confirmed custom playback on FR's car, 0 active.
constexpr unsigned gate(unsigned brightness,unsigned range,unsigned long long ageMs,bool available,bool playback){
    return !valid(brightness,range)?3u:!brightness?1u:!available?4u:ageMs>staleMs?2u:!playback?5u:0u;
}
constexpr int status(unsigned gateCode){
    return gateCode==0?active:gateCode==3?invalid:gateCode==4?unavailable:inactive;
}
} // namespace ffrlight

#ifndef FFR_LIGHT_COMPANION
namespace ffrlight {
inline constexpr const wchar_t* brightnessNames[brightnessCount]{L"Off",L"Low",L"Medium",L"High"};
inline constexpr const wchar_t* rangeNames[rangeCount]{L"Short",L"Medium",L"Long"};
inline const char* statusName(int s){
    switch(s){
        case notLoaded:return "not supported by the loaded companion";
        case unavailable:return "unavailable";
        case invalid:return "invalid setting";
        case active:return "following confirmed flashes";
        default:return "inactive";
    }
}
} // namespace ffrlight
#endif
