// Series X 1.0.2.1, vehicle AFBB2CA4. Factory configurations 67 and 68
// both contain white 07446F7B, specular BE2AB100 and the LDC door seal
// and side lettering (brand 87FD10C3). The coroner shares only the model.
struct TransportKit {
    static constexpr uint64_t model=0x6d2e53bdc0867be1ull; // Declasse '98 Burrito
    static constexpr uint64_t guard=0x0e08d3b4e1d1bd35ull; // s_m_m_guard_prison_00
    static constexpr unsigned decal=0x8cbae860u;
    static constexpr unsigned presets[]={0x58cef12eu,0x6ee51d6au};
    ULONGLONG nextCheck=0;
    unsigned checks=0;

    static bool van(Vehicle car){
        return exists(car) && vh::invoke<uint64_t>(modelOf,car)==model;
    }
    static int seat(Vehicle car){
        // Some panel vans expose only the cab. Use seat 0 only if the game
        // explicitly reports one passenger, never in place of a busy rear seat.
        return transportSeat(GET_VEHICLE_MAX_NUMBER_OF_PASSENGERS(car),
            [&](int i){return IS_VEHICLE_SEAT_FREE(car,i)!=FALSE;});
    }
    static bool check(Vehicle car,unsigned preset,bool repair){
        if(!van(car) || !vh::runtime.exists(getPart))return false;
        auto livery=fittedSlot(car,liverySlot);
        auto paint=installedPaint(car);
        const bool repairing=repair && (paint!=::fleet::stationPaint || livery!=decal) && vh::runtime.exists(installPart);
        if(repairing){
            // Once occupied, repair only the two exterior items. Reapplying a
            // body kit while the guard is driving can change the seat layout.
            if(paint!=::fleet::stationPaint)applyPrimaryPaint(car,::fleet::stationPaint);
            if(livery!=decal)vh::invoke<void>(installPart,car,decal,FALSE);
            livery=fittedSlot(car,liverySlot);
            paint=installedPaint(car);
        }
        char note[150];
        sprintf_s(note,"Pickup / Corrections Burrito / preset %08X / livery %08X / paint %08X / %s",
            preset,livery,paint,repairing?"repair":"check");
        fleetSample(note);
        // The factory colour can be unreadable while the material streams.
        // The Corrections decal must always be positively identified.
        return livery==decal && (!paint || paint==::fleet::stationPaint);
    }
    bool fit(Vehicle car,unsigned generation,bool (*appearanceReady)(Vehicle)){
        if(!vh::runtime.exists(getPart) || !vh::runtime.exists(applyFactoryPreset))return false;
        auto ready=[&]{
            for(int frame=0;frame<30 && sameShift(generation) && van(car);++frame){
                if(appearanceReady(car))return true;
                vh::runtime.wait(0);
            }
            return false;
        };
        if(!ready())return false;
        for(const auto preset:presets){
            vh::invoke<void>(applyFactoryPreset,car,uint64_t(preset));
            for(int frame=0;frame<3 && exists(car);++frame)vh::runtime.wait(0);
            if(!ready())return false;
            if(check(car,preset,false))return true;
        }
        check(car,0,true);
        for(int frame=0;frame<3 && exists(car);++frame)vh::runtime.wait(0);
        return ready() && check(car,0,false);
    }
    void update(Vehicle car,ULONGLONG now){
        if(!nextCheck || now<nextCheck)return;
        const bool last=++checks>=3;
        nextCheck=last?0:now+2200;
        if(!check(car,0,!last) && last)fleetSample("Pickup / Corrections markings lost after dispatch");
    }
};
