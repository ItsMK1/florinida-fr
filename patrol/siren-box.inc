// The siren box in the driven car. PatrolSiren stays the only owner of the lights and siren stage;
// this adds keys, extra tones, a horn, turn signals and high beams on top of it.
#ifndef FFR_SIREN_SOUND
#define FFR_SIREN_AUDIO
SirenAudio sirenAudio;
#define FFR_SIREN_SOUND(channel,clip,volume) sirenAudio.set(channel,clip,volume)
#define FFR_SIREN_READY() sirenAudio.ready()
#define FFR_SIREN_SHOWN() gameShown() // quiet while minimised, like the alarms
#endif
std::atomic<unsigned> boxKeys{0},boxVolume{50},boxShown{0};
std::atomic<bool> boxBlocked{true};
std::atomic<ULONGLONG> boxBeat{0};
constexpr unsigned controlName(const char* name){ // the game's own input name hash
    unsigned h=0;
    for(;*name;++name){h+=unsigned(*name>='A' && *name<='Z'?*name+32:*name);h+=h<<10;h^=h>>6;}
    h+=h<<3;h^=h>>11;return h+(h<<15);
}
struct SirenControl {
    static constexpr uint64_t indicators=0x1561A233A564614Aull,fullBeam=0x9408EC238C9C66B2ull,disableControl=0xF863094301664992ull;
    static constexpr uint64_t lampMode=0x6AD351829D60F5F1ull; // SET_VEHICLE_LIGHTS: 0 automatic, 1 off, 2 on
    using Stage=PatrolSiren::Stage;
    using Signal=sirenBox::Signal;
    sirenBox::Box box;
    Vehicle car{},hazardCar{},lampCar{}; // lampCar: its headlights were switched here and stay that way when the officer steps out
    ULONGLONG muteAgain=0;
    bool lampOn=false,signals=false,ownMute=false; // ownMute: the car's siren is silent because another tone or the horn sounds
    static void signal(Vehicle v,Signal s){
        if(!vh::runtime.exists(indicators))return;
        vh::invoke<void>(indicators,v,TRUE,s==Signal::Left || s==Signal::Hazards);
        vh::invoke<void>(indicators,v,FALSE,s==Signal::Right || s==Signal::Hazards);
    }
    static void block(std::initializer_list<const char*> names){
        if(vh::runtime.exists(disableControl))for(const auto* name:names)vh::invoke<void>(disableControl,0,controlName(name),TRUE);
    }
    // One car at a time: the last one goes back to the game's automatic lights.
    void lampsFor(Vehicle v){
        if(lampCar!=v && exists(lampCar))vh::invoke<void>(lampMode,lampCar,0);
        lampCar=v;
    }
    void change(Vehicle next){
        if(exists(car)){
            // Left with the siren on: hand it back to the car, which keeps sounding as before.
            if(ownMute)vh::invoke<void>(PatrolSiren::mute,car,FALSE);
            if(box.signal==Signal::Left || box.signal==Signal::Right)signal(car,Signal::Off);
            if(box.signal==Signal::Hazards){ // stay on at a stop, on one car at a time
                if(hazardCar!=car && exists(hazardCar))signal(hazardCar,Signal::Off);
                hazardCar=car;
            }
            if(box.highBeam)vh::invoke<void>(fullBeam,car,FALSE);
        }
        car=next;ownMute=false;
        const unsigned tone=box.tone,was=box.was;
        box={};box.tone=tone;box.was=box.used=was;
        if(!car.valid())return;
        if(car==hazardCar)box.signal=Signal::Hazards;
        box.lamps=lampOn && car==lampCar;
        const int type=vh::invoke<int>(PatrolSiren::vehicleClass,car);
        signals=!((type>=13 && type<=16) || type==21); // bicycles, boats, aircraft and trains have none
    }
    void update(PatrolSiren& siren,bool duty,ULONGLONG now){
        if(car!=siren.driverCar)change(siren.driverCar);
        if(!duty && hazardCar.valid()){if(exists(hazardCar))signal(hazardCar,Signal::Off);hazardCar={};}
        if(!duty)lampsFor({});
        boxBeat=GetTickCount64();
        const bool mine=car.valid() && siren.emergency,ready=FFR_SIREN_READY();
        const unsigned held=boxKeys&(ready?~0u:~sirenBox::soundKeys);
        const bool blocked=boxBlocked;
        const auto press=box.update(now,held,blocked,mine,siren.stage!=Stage::Off,siren.stage==Stage::Sound,
            car.valid() && signals,car.valid()?GET_ENTITY_SPEED(car):0.f);
        siren.extraTone=box.tone && ready;
        if(press.lights)siren.switchLights(siren.stage==Stage::Off,now);
        if(press.siren)siren.switchSiren(siren.stage!=Stage::Sound);
        if(press.signal){signal(car,box.signal);if(car==hazardCar && box.signal!=Signal::Hazards)hazardCar={};}
        if(press.highBeam)vh::invoke<void>(fullBeam,car,box.highBeam);
        // The launcher's own headlight key did nothing in game (30 Dec), so the lamps are switched here and the game's control rests.
        if(press.lamps && vh::runtime.exists(lampMode)){
            lampsFor(car);lampOn=box.lamps;
            vh::invoke<void>(lampMode,car,lampOn?2:1);
            fleetSample(box.lamps?"Siren box / headlights on":"Siren box / headlights off");
        }
        if(car.valid() && signals && !blocked && (held&sirenBox::Headlights))block({"INPUT_VEH_HEADLIGHT","INPUT_VEH_HEADLIGHT_NEXT"});
        const bool sounding=mine && siren.stage==Stage::Sound;
        const bool quiet=sounding && (box.tone || box.horn);
        // Repeated once a second, as the original does in case the game drops it.
        if(quiet!=ownMute || (quiet && now>=muteAgain)){
            if(sounding)vh::invoke<void>(PatrolSiren::mute,car,quiet);
            ownMute=quiet;muteAgain=now+1000;
        }
        const auto voices=box.voices(sounding);
        for(unsigned i=0;i<voices.size();++i)FFR_SIREN_SOUND(i,FFR_SIREN_SHOWN()?voices[i]:int(sirenBox::None),boxVolume/100.f);
        if(mine && !blocked){
            if((held&sirenBox::Lights) && box.heldFor(sirenBox::Lights,now)<=250)block({"INPUT_VEH_HANDBRAKE","INPUT_COVER"});
            if(held&sirenBox::Tone)block({"INPUT_RELOAD","INPUT_MELEE_ATTACK_LIGHT"});
            if(held&sirenBox::Horn)block({"INPUT_VEH_HEADLIGHT","INPUT_CONTEXT"});
        }
        boxShown=!mine?0u:1u|(siren.stage!=Stage::Off?2u:0u)|(sounding?4u:0u)|(box.horn?8u:0u)|(box.second?16u:0u)|
            (box.highBeam?32u:0u)|(box.manual?64u:0u)|(ready?128u:0u)|(unsigned(box.signal)<<8)|(box.tone<<10);
    }
} sirenControl;
