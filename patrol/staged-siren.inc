// The stock siren control toggles the lights. Observe that transition so both
// controller and keyboard bindings continue to go through the game.
// 0.7.0 Test #5: light patterns come only from the VIbrant FR companion (VIbrantFR.asi), never
// from the native factory pattern selector. Without a confirmed companion the car keeps the
// game's own lighting and the radio says so.
using VibrantFn=int(*)(unsigned long long,unsigned long long,unsigned,unsigned);
#ifndef FFR_VIBRANT_EXPORT
// Already loaded by VISE only; never LoadLibrary.
static VibrantFn vibrantExport(){
    const HMODULE module=GetModuleHandleW(L"VIbrantFR.asi");
    if(!module)return nullptr;
    const auto address=GetProcAddress(module,"FfrVibrantV1");
    VibrantFn fn=nullptr; // memcpy as in patrol.cpp's runtime lookup: no C4191 cast
    static_assert(sizeof(address)==sizeof(fn));
    memcpy(&fn,&address,sizeof(fn));
    return fn;
}
#define FFR_VIBRANT_EXPORT() vibrantExport()
#endif
unsigned fittedSlot(Vehicle car,unsigned slot); // fleet-service.inc
struct PatrolSiren {
    static constexpr uint64_t lights=0x2BD8340A7E0612F6ull, audio=0xC32047AEEAF9E21Bull;
    static constexpr uint64_t mute=0xA8F21F3C1960BF50ull, setLights=0x1B9107B9A2DDFF65ull;
    static constexpr uint64_t vehicleClass=0xB9A1D69F41F0839Eull, lawVehicle=0x1A222320871FDED3ull;
    static constexpr ULONGLONG classifyMs=100; // the companion's own negative recheck interval
    enum class Stage { Off, Lights, StartingSiren, Sound };
    // Companion reply for the current car: none yet, 0 pending, -1 unsupported, -2 fault, >0 mask.
    enum class Companion { Absent, Idle, Pending, Unsupported, Fault, Ready };
    Stage stage=Stage::Off;
    Vehicle driverCar{};
    bool emergency=false;
    ULONGLONG classifyAt=0;
    int seenClass=0;
    bool seenLaw=false,seenEquipped=false,classified=false; // last classification logged for driverCar
    ULONGLONG confirmBy=0;
    Companion companion=Companion::Absent;
    unsigned preset=1,mask=0; // selection (1 = W Split) and the presets confirmed for driverCar
    Vehicle presetCar{},sentCar{};

    bool supported() const {
        for(auto id:{lights,audio,mute,setLights,vehicleClass,lawVehicle})
            if(!vh::runtime.exists(id)) return false;
        return true;
    }
    bool allowed(unsigned key) const {return companion==Companion::Ready && key>=1 && key<=lightPresetCount && (mask>>(key-1)&1u);}
    // a stop is signalled with short bursts, not a constant siren. The lights stay on and this
    // stage machine stays the only owner of the mute switch. A constant siren steps down to lights first. The siren
    // control still works at any time: any stage other than Lights ends the bursts.
    static constexpr ULONGLONG burstOn=450,burstOff=450;
    unsigned bursts=0;
    bool burstSounding=false;
    ULONGLONG burstNext=0;
    bool signalStop(ULONGLONG now,unsigned count){
        if(!emergency || (stage!=Stage::Lights && stage!=Stage::Sound) || !exists(driverCar) || !vh::invoke<bool>(lights,driverCar)){
            fleetSample("Lighting / siren bursts skipped / lights are off");return false;
        }
        const bool constant=stage==Stage::Sound;
        vh::invoke<void>(mute,driverCar,TRUE);
        stage=Stage::Lights;bursts=count;burstSounding=false;burstNext=now+(constant?burstOff:0);
        fleetSample(constant?"Lighting / siren bursts / constant siren to lights only":"Lighting / siren bursts / from lights only");
        return true;
    }
    // The siren box keys. The game may report a light change a few frames late.
    bool settleLit=false,extraTone=false; // extraTone: the siren box plays another tone, so the car's own stays silent
    ULONGLONG settleBy=0;
    void switchLights(bool on,ULONGLONG now){
        if(!emergency || !exists(driverCar))return;
        bursts=0;burstSounding=false;
        vh::invoke<void>(mute,driverCar,TRUE); // first, or the siren yelps as the lights come on
        vh::invoke<void>(setLights,driverCar,on?TRUE:FALSE);
        stage=on?Stage::Lights:Stage::Off;settleLit=on;settleBy=now+400;
    }
    void switchSiren(bool on){
        if(!exists(driverCar) || stage!=(on?Stage::Lights:Stage::Sound))return;
        bursts=0;burstSounding=false;
        vh::invoke<void>(mute,driverCar,!on || extraTone);
        stage=on?Stage::Sound:Stage::Lights;
    }
    void burst(ULONGLONG now){
        if(!bursts && !burstSounding)return;
        if(stage!=Stage::Lights || !exists(driverCar)){bursts=0;burstSounding=false;return;}
        if(now<burstNext)return;
        if(burstSounding){
            char line[80];sprintf_s(line,"Lighting / siren burst / audio read %d",int(vh::invoke<bool>(audio,driverCar)));
            fleetSample(line);
            vh::invoke<void>(mute,driverCar,TRUE);
            burstSounding=false;burstNext=now+burstOff;
        }else{
            vh::invoke<void>(mute,driverCar,FALSE);
            burstSounding=true;--bursts;burstNext=now+burstOn;
        }
    }
    void update(bool duty,ULONGLONG now) {
        updateStage(duty,now);
        burst(now);
        bridge(duty);
    }
    static const char* companionName(Companion c){
        switch(c){
            case Companion::Absent:return "not loaded";
            case Companion::Pending:return "pending";
            case Companion::Unsupported:return "unsupported vehicle / native lighting";
            case Companion::Fault:return "unavailable / native lighting";
            case Companion::Ready:return "confirmed";
            default:return "idle";
        }
    }
    // Once per script tick: the stage and selection for the car we drive on duty, or a
    // release (0, 0) for the car we last sent once we leave it, go off duty or lose lights.
    void bridge(bool duty){
        const VibrantFn companionFn=FFR_VIBRANT_EXPORT();
        const Companion before=companion;const unsigned beforeMask=mask;
        if(!companionFn){companion=Companion::Absent;mask=0;sentCar={};}
        else{
            const bool active=duty && emergency && driverCar.valid() && exists(driverCar);
            if(sentCar.valid() && (!active || !(sentCar==driverCar))){companionFn(sentCar.a,sentCar.b,0,0);sentCar={};}
            if(!active){companion=Companion::Idle;mask=0;}
            else{
                if(!(presetCar==driverCar)){presetCar=driverCar;preset=1;}
                const bool off=stage==Stage::Off;
                const int reply=companionFn(driverCar.a,driverCar.b,off?0u:stage==Stage::Sound?2u:1u,off?0u:preset);
                sentCar=driverCar;
                if(reply>0){companion=Companion::Ready;mask=unsigned(reply)&0x7fffu;}
                else{companion=reply==0?Companion::Pending:reply==-1?Companion::Unsupported:Companion::Fault;mask=0;}
                // An unavailable selection falls back to W Split, else the first allowed preset.
                if(companion==Companion::Ready && mask && !allowed(preset)){
                    unsigned next=1;while(next<=lightPresetCount && !allowed(next))++next;
                    preset=next;
                }
            }
        }
        if(before!=companion || beforeMask!=mask){
            char line[112];
            sprintf_s(line,"Lighting / VIbrant FR / %s / mask %04x / preset %u",companionName(companion),mask,preset);
            fleetSample(line);
        }
    }
    // Reads only. Logged on the first read of a car and when an answer changes.
    bool classify(Vehicle car){
        const int type=vh::invoke<int>(vehicleClass,car);
        const bool law=vh::invoke<bool>(lawVehicle,car);
        unsigned long long model=0;unsigned part=0;
        // Outside supported(): a missing read must not end the duty script. The full 64-bit model key.
        try{model=vh::invoke<uint64_t>(0x6DEF2C9A2589560Cull,car);part=fittedSlot(car,::fleet::emergencySlot);}catch(const vh::Missing&){}
        // 0.8.2 test 3: the Stanier G2 reads class 1, law 0 even with its police lights fitted.
        const auto* patrolCar=::fleet::trim(model);
        const bool equipped=patrolCar && part==patrolCar->lights;
        if(!classified || type!=seenClass || law!=seenLaw || equipped!=seenEquipped){
            char line[200];
            sprintf_s(line,"Lighting / driver car %llX:%llX / %s / model %016llX / class %d / law %d / emergency part %08X",
                static_cast<unsigned long long>(car.a),static_cast<unsigned long long>(car.b),classified?"changed":"first read",
                model,type,int(law),part);
            fleetSample(line);
            classified=true;seenClass=type;seenLaw=law;seenEquipped=equipped;
        }
        return type==18 || law || equipped;
    }
    void updateStage(bool duty,ULONGLONG now) {
        Vehicle current{};
        if(duty) {
            const Ped me=PLAYER_PED_ID();
            if(exists(me)) current=GET_VEHICLE_PED_IS_USING(me,FALSE);
            if(!exists(current) || GET_PED_IN_VEHICLE_SEAT(current,-1)!=me) current={};
        }
        if(current!=driverCar) {
            // Leaving the car during a burst: lights only, as before it.
            if(burstSounding && stage==Stage::Lights && duty && exists(driverCar))vh::invoke<void>(mute,driverCar,TRUE);
            bursts=0;burstSounding=false;
            if(emergency && exists(driverCar) && (stage==Stage::Off || !duty))
                vh::invoke<void>(mute,driverCar,FALSE);
            driverCar=current;
            emergency=classified=false;
            classifyAt=settleBy=0;
            stage=Stage::Off;
        }
        if(!emergency) {
            // A freshly fitted unit can read negative at first, so one negative never settles the ride.
            // Nothing is written until the car is accepted; acceptance then holds until the car changes.
            if(!current.valid() || now<classifyAt) return;
            classifyAt=now+classifyMs;
            emergency=classify(current);
            if(emergency) {
                if(vh::invoke<bool>(lights,current))
                    stage=vh::invoke<bool>(audio,current)?Stage::Sound:Stage::Lights;
                vh::invoke<void>(mute,current,stage!=Stage::Sound);
            }
            return;
        }
        const bool lit=vh::invoke<bool>(lights,current);
        if(settleBy){
            if(lit!=settleLit && now<settleBy)return;
            if(lit!=settleLit)stage=lit?Stage::Lights:Stage::Off; // the game refused the switch
            settleBy=0;
        }
        switch(stage) {
            case Stage::Off:
                if(lit) {
                    vh::invoke<void>(mute,current,TRUE);
                    stage=Stage::Lights;
                }
                break;
            case Stage::Lights:
                if(!lit) {
                    vh::invoke<void>(mute,current,extraTone);
                    vh::invoke<void>(setLights,current,TRUE);
                    confirmBy=now+400;
                    stage=Stage::StartingSiren;
                }
                break;
            case Stage::StartingSiren:
                if(lit) {stage=Stage::Sound; break;}
                if(now<confirmBy) break;
                [[fallthrough]];
            case Stage::Sound:
                if(!lit) {
                    vh::invoke<void>(mute,current,TRUE);
                    stage=Stage::Off;
                }
                break;
        }
    }
};
