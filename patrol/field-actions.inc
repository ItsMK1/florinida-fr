// Only the script fiber resolves entities. The UI receives one displayed action and both original handles.
FieldHint currentFieldHint;
bool besideDriverWindow(Ped me,Ped driver,Vehicle car) {
    if(GET_PED_IN_VEHICLE_SEAT(car,-1)!=driver) return false;
    const auto feet=position(me);
    const auto seat=subjectHead(driver).value_or(position(driver));
    const auto driverLocal=GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(car,seat);
    const auto officerLocal=GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(car,feet);
    return officerLocal.x*(driverLocal.x>0.f?1.f:-1.f)>.4f &&
        std::hypot(seat.x-feet.x,seat.y-feet.y)<2.f && std::abs(seat.z-feet.z)<2.5f;
}
FieldHint resolveField(Ped me,unsigned generation,Vehicle towCar,bool nearCasualty=false){
    if(!exists(me) || IS_PED_DEAD_OR_DYING(me,FALSE))return {};
    if(!IS_PED_ON_FOOT(me)){
        if(trafficStop.driver.valid())return {};
        const auto target=TrafficStop::aheadOf(me,true,false);
        if(target.driver.valid())return {Action::TrafficStop,target.driver,target.car,L"Pull over vehicle ahead",generation};
        return {};
    }
    auto person=[&](Ped p,bool direct)->FieldHint{
        if(!exists(p) || p==me || !IS_ENTITY_A_PED(p) || serviceCrew(p) || !closeTo(me,p,direct?12.f:4.5f))return {};
        if(IS_ENTITY_DEAD(p)){
            if(recoveryUnit.phase==RecoveryUnit::Phase::Idle && recoveryUnit.bodyAllowed(p,me))
                return {Action::Coroner,p,{},L"Request coroner for this person",generation};
            return {};
        }
        const auto assignment=medicalScene.assignmentFor(generation);
        if(!responders.treating(p) && (!assignment || medicalScene.targetFor(assignment,generation)==p) &&
           vh::runtime.exists(Responders::health) && vh::runtime.exists(Responders::maxHealth) &&
           Responders::patientAllowed(p,me) && Responders::injured(p))
            return {Action::RequestEMS,p,{},L"Call EMS for this person",generation};
        if(!idEligible(me,p))return {};
        if(atStopWindow(p,me)) {
            if(p!=trafficStop.driver) return {Action::AskID,p,trafficStop.vehicle,L"Request passenger ID",generation};
            if(besideDriverWindow(me,p,trafficStop.vehicle))
                return {Action::AskID,p,trafficStop.vehicle,L"Request driver's license",generation,true};
            return {};
        }
        if(p!=suspect && !eligible(me,p,3.5f,TargetUse::Freeze))return {};
        if(!direct && !HAS_ENTITY_CLEAR_LOS_TO_ENTITY(me,p,TRUE,FALSE))return {};
        return {Action::AskID,p,{},L"Ask this person for ID",generation};
    };
    auto tow=[&](bool targeted)->FieldHint{
        if(!towCar.valid() || !recoveryUnit.emptyVehicle(towCar))return {};
        if(recoveryUnit.markedShift!=generation || recoveryUnit.marked!=towCar) {
            // Keep ordinary entry available at the doors. A deliberate target
            // or standing behind the car grants the game's interaction.
            const auto local=GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(towCar,position(me));
            const bool atDoor=std::abs(local.x)>.65f && std::abs(local.x)<2.2f && std::abs(local.y)<1.35f;
            const bool lockedByStop=towCar==trafficStop.vehicle && trafficStop.originalLock>=0;
            constexpr uint64_t upsideDown=0xBE5526B5EF621C25ull;
            const bool flipped=vh::runtime.exists(upsideDown) && vh::invoke<bool>(upsideDown,towCar);
            const float end=std::abs(local.y)<1.35f?0.f:(local.y>0.f?1.55f:-1.55f);
            return {Action::MarkTowVehicle,{},towCar,L"Mark vehicle for tow",generation,
                    targeted || !atDoor || lockedByStop || flipped,end,flipped?-.65f:.75f};
        }
        if(recoveryUnit.phase==RecoveryUnit::Phase::Idle &&
           vh::runtime.exists(RecoveryUnit::attached) && !vh::invoke<bool>(RecoveryUnit::attached,towCar))
            return {Action::Tow,{},towCar,L"Dispatch tow for marked vehicle",generation};
        return {};
    };
    if(vh::runtime.exists(0x26A8372BB81C7A4Full)){
        const int player=vh::invoke<int>(0x26A8372BB81C7A4Full);
        for(auto native:{0x6637598F5199C222ull,0xF47CF152597E83EEull}){
            alignas(16) Entity aimed{};
            if(!vh::runtime.exists(native) || !vh::invoke<bool>(native,player,&aimed) || !exists(aimed))continue;
            if(IS_ENTITY_A_PED(aimed))return person(aimed,true);
            if(vh::runtime.exists(RecoveryUnit::isVehicle) && vh::invoke<bool>(RecoveryUnit::isVehicle,aimed)){
                const auto recovery=aimed==towCar?tow(true):FieldHint{};
                if(recovery.label)return recovery;
                if(aimed==trafficStop.vehicle && trafficStop.canInspectVehicle(me)) {
                    auto driver=person(trafficStop.driver,false);
                    if(driver.native)return driver;
                    return {Action::SearchVehicle,{},aimed,L"Search stopped vehicle",generation};
                }
                return recovery;
            }
        }
    }
    // Deliberate targeting was handled above. Skip broad searches near
    // downed incident actors while the engine changes their state.
    if(nearCasualty)return {};
    if(trafficStop.canInspectVehicle(me) && exists(trafficStop.driver) &&
       besideDriverWindow(me,trafficStop.driver,trafficStop.vehicle)){
        const auto license=person(trafficStop.driver,false);
        if(license.native)return license;
    }
    for(auto p:{suspect,medicalScene.patient,incidentPeds[0],incidentPeds[1]}){
        auto result=person(p,false);
        if(result.action==Action::RequestEMS || result.action==Action::Coroner)return result;
    }
    // A person who just left the car should not hide the empty-car prompt.
    if(towCar.valid() && closeTo(me,towCar,5.f)){
        auto recovery=tow(false);
        if(recovery.action==Action::MarkTowVehicle)return recovery;
    }
    auto candidate=selectIDSubject(me,{});
    auto offered=person(candidate,false);
    if(offered.label)return offered;
    if(vh::runtime.exists(0x58807E9B3CC54789ull)){
        alignas(16) Ped local{};
        if(GET_CLOSEST_PED(position(me),4.5f,FALSE,TRUE,reinterpret_cast<Any>(&local),FALSE,FALSE,FALSE,FALSE)){
            auto found=person(local,false);
            if(found.action==Action::RequestEMS || found.action==Action::Coroner)return found;
        }
    }
    return tow(false);
}
