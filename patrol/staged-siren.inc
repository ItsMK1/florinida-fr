// The stock siren control toggles the lights. Observe that transition so both
// controller and keyboard bindings continue to go through the game.
struct PatrolSiren {
    static constexpr uint64_t lights=0x2BD8340A7E0612F6ull, audio=0xC32047AEEAF9E21Bull;
    static constexpr uint64_t mute=0xA8F21F3C1960BF50ull, setLights=0x1B9107B9A2DDFF65ull;
    static constexpr uint64_t selectPattern=0x23E82748BCEE97B8ull;
    static constexpr uint64_t vehicleClass=0xB9A1D69F41F0839Eull, lawVehicle=0x1A222320871FDED3ull;
    enum class Stage { Off, Lights, StartingSiren, Sound, Stopping };
    Stage stage=Stage::Off;
    unsigned pattern=unsigned(Pattern::Default);
    unsigned nextPattern() const {
        return pattern>=unsigned(Pattern::Pursuit)?unsigned(Pattern::Scene):pattern+1;
    }
    Vehicle driverCar{},patternCar{};
    unsigned patternFor(Vehicle issued) const {
        return issued.valid() && (issued==driverCar || issued==patternCar)?pattern:unsigned(Pattern::Default);
    }
    bool emergency=false;
    ULONGLONG confirmBy=0;

    bool supported() const {
        for(auto id:{lights,audio,mute,setLights,vehicleClass,lawVehicle})
            if(!vh::runtime.exists(id)) return false;
        return true;
    }
    void stopIssued(Vehicle issued,ULONGLONG now) {
        if(!exists(issued))return;
        if(issued==patternCar || issued==driverCar){
            pattern=unsigned(Pattern::Default);patternCar={};
        }
        if(emergency && issued==driverCar){
            // Do not interpret our own falling edge as a request for Code 3.
            vh::invoke<void>(mute,issued,TRUE);
            stage=Stage::Stopping;confirmBy=now+400;
        }
        vh::invoke<void>(setLights,issued,FALSE);
        // 440d2da0:00edac clears the factory condition independently.
        if(vh::runtime.exists(selectPattern))vh::invoke<void>(selectPattern,issued,0,0,0);
    }
    void update(bool duty,ULONGLONG now) {
        Vehicle current{};
        if(duty) {
            const Ped me=PLAYER_PED_ID();
            if(exists(me)) current=GET_VEHICLE_PED_IS_USING(me,FALSE);
            if(!exists(current) || GET_PED_IN_VEHICLE_SEAT(current,-1)!=me) current={};
        }
        if(current!=driverCar || (!duty && patternCar.valid())) {
            // A parked unit keeps its chosen pattern while the officer is on
            // foot. Never transfer the selection to another vehicle.
            if(!duty || patternCar!=lastFleetCar || (current.valid() && current!=patternCar) ||
               !exists(patternCar) || !vh::invoke<bool>(lights,patternCar)){
                pattern=unsigned(Pattern::Default);patternCar={};
            }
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
                if(lit) {
                    // Restoring the stock switch above sets the generic gate.
                    // Reapply the chosen pattern once, after switch readback.
                    if(pattern>unsigned(Pattern::Default) && vh::runtime.exists(selectPattern))
                        vh::invoke<void>(selectPattern,current,int(pattern),0,0);
                    stage=Stage::Sound; break;
                }
                if(now<confirmBy) break;
                [[fallthrough]];
            case Stage::Sound:
                if(!lit) {
                    pattern=unsigned(Pattern::Default);patternCar={};
                    vh::invoke<void>(mute,current,TRUE);
                    stage=Stage::Off;
                }
                break;
            case Stage::Stopping:
                if(!lit)stage=Stage::Off;
                else if(now>=confirmBy){
                    // The switch may still be high when an Off command is
                    // delayed. Its eventual falling edge belongs to Off.
                    vh::invoke<void>(mute,current,TRUE);
                    vh::invoke<void>(setLights,current,FALSE);
                    confirmBy=now+400;
                }
                break;
        }
    }
};
