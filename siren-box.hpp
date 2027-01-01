#pragma once
// The siren box of a patrol car: held keys in, wanted state out. No game calls here.
// Behaviour follows Infinite Vehicle Control by Infinitedynamo, used with permission (CREDITS.md).
#include <windows.h>
#include <array>

namespace sirenBox {
enum Key:unsigned { Lights=1,Siren=2,Tone=4,Horn=8,Second=16,Left=32,Right=64,Hazards=128,HighBeam=256,Headlights=512 };
inline constexpr unsigned keyCount=10,soundKeys=Tone|Horn|Second;
enum class Signal:unsigned { Off,Left,Right,Hazards };
// Tone 0 is the car's own siren, so the game's horn/siren key keeps sounding as it always did.
inline constexpr const wchar_t* tones[]{L"CAR",L"WAIL",L"SWEEP",L"ALT",L"WARN"};
inline constexpr unsigned toneCount=5;
enum Clip:int { None=-1,WailClip,SweepClip,AltClip,WarningClip,HornClip,clipCount };
inline constexpr unsigned channelCount=3;

struct Box {
    unsigned was=0,used=0,tone=0; // used: held through a menu or already acted on, so its release is no tap
    std::array<ULONGLONG,keyCount> since{};
    ULONGLONG fastSince=0;
    bool horn=false,manual=false,second=false,highBeam=false,lamps=false;
    Signal signal=Signal::Off;
    struct Press { bool lights=false,siren=false,signal=false,highBeam=false,lamps=false; };

    ULONGLONG heldFor(Key key,ULONGLONG now) const {
        unsigned i=0;while((1u<<i)!=unsigned(key))++i;
        return now-since[i];
    }
    // mine: a car with a siren box. A tap acts on release: holding the lights key is still the game's handbrake.
    Press update(ULONGLONG now,unsigned held,bool blocked,bool mine,bool lit,bool sounding,bool signals,float speed){
        Press out;
        for(unsigned i=0;i<keyCount;++i)if((held&~was)&(1u<<i))since[i]=now;
        const unsigned tap=blocked?0u:was&~held&~used,before=was;
        used=(used&held)|(blocked?held:0u);
        const unsigned down=held&~used;
        was=held;
        if(mine){
            if((tap&Lights) && heldFor(Lights,now)<=250){out.lights=true;lit=!lit;}
            else if((tap&Siren) && lit)out.siren=true;
            if((tap&Tone) && sounding && !manual)tone=(tone+1)%toneCount;
            if((down&~before)&HighBeam){highBeam=!highBeam;out.highBeam=true;}
        }
        manual=mine && !sounding && (down&Tone);
        horn=mine && (down&Horn);
        second=mine && lit && (second!=((tap&Second)!=0));
        if(!signals)return out;
        if((down&~before)&Headlights){lamps=!lamps;out.lamps=true;}
        const auto set=[&](Signal next){signal=signal==next?Signal::Off:next;fastSince=now;out.signal=true;};
        if(tap&Left)set(Signal::Left);
        else if(tap&Right)set(Signal::Right);
        else if((down&Hazards) && heldFor(Hazards,now)>=750){used|=Hazards;set(Signal::Hazards);}
        if(signal==Signal::Left || signal==Signal::Right){
            if(speed<6.f)fastSince=now;
            else if(now-fastSince>=3000)set(signal);
        }
        return out;
    }
    // What the three channels play: main siren, second siren, and the horn or manual siren.
    std::array<int,channelCount> voices(bool sounding) const {
        return {sounding && !horn && tone?int(tone)-1:int(None),
                second?int(tone==4?AltClip:WarningClip):int(None),
                horn?int(manual?SweepClip:HornClip):manual?int(WailClip):int(None)};
    }
};
}
