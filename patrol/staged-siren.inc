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
struct PatrolSiren {
    static constexpr uint64_t lights=0x2BD8340A7E0612F6ull, audio=0xC32047AEEAF9E21Bull;
    static constexpr uint64_t mute=0xA8F21F3C1960BF50ull, setLights=0x1B9107B9A2DDFF65ull;
    static constexpr uint64_t vehicleClass=0xB9A1D69F41F0839Eull, lawVehicle=0x1A222320871FDED3ull;
    enum class Stage { Off, Lights, StartingSiren, Sound };
    // Companion reply for the current car: none yet, 0 pending, -1 unsupported, -2 fault, >0 mask.
    enum class Companion { Absent, Idle, Pending, Unsupported, Fault, Ready };
    Stage stage=Stage::Off;
    Vehicle driverCar{};
    bool emergency=false;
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
    void update(bool duty,ULONGLONG now) {
        updateStage(duty,now);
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
    void updateStage(bool duty,ULONGLONG now) {
        Vehicle current{};
        if(duty) {
            const Ped me=PLAYER_PED_ID();
            if(exists(me)) current=GET_VEHICLE_PED_IS_USING(me,FALSE);
            if(!exists(current) || GET_PED_IN_VEHICLE_SEAT(current,-1)!=me) current={};
        }
        if(current!=driverCar) {
            if(emergency && exists(driverCar) && (stage==Stage::Off || !duty))
                vh::invoke<void>(mute,driverCar,FALSE);
            driverCar=current;
            emergency=current.valid() && (vh::invoke<int>(vehicleClass,current)==18 || vh::invoke<bool>(lawVehicle,current));
            stage=Stage::Off;
            if(emergency) {
                if(vh::invoke<bool>(lights,current))
                    stage=vh::invoke<bool>(audio,current)?Stage::Sound:Stage::Lights;
                vh::invoke<void>(mute,current,stage!=Stage::Sound);
            }
            return;
        }
        if(!emergency) return;
        const bool lit=vh::invoke<bool>(lights,current);
        switch(stage) {
            case Stage::Off:
                if(lit) {
                    vh::invoke<void>(mute,current,TRUE);
                    stage=Stage::Lights;
                }
                break;
            case Stage::Lights:
                if(!lit) {
                    vh::invoke<void>(mute,current,FALSE);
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
