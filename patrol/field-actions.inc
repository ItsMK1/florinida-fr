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
FieldHint resolveField(Ped me,unsigned generation,Vehicle towCar,bool nearCasualty=false,std::optional<Entity> focus={},
                       std::optional<Vehicle>* plateAhead=nullptr){
    if(!exists(me) || IS_PED_DEAD_OR_DYING(me,FALSE))return {};
    if(!IS_PED_ON_FOOT(me)){
        if(trafficStop.driver.valid())return {};
        const auto target=TrafficStop::aheadOf(me,true,false,plateAhead);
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
           Responders::patientAllowed(p,me) && Responders::injured(p,false))
            return {Action::RequestEMS,p,{},L"Call EMS for this person",generation};
        if(!idEligible(me,p))return {};
        if(atStopWindow(p,me)) {
            if(p!=trafficStop.driver) return {Action::AskID,p,trafficStop.vehicle,L"Request passenger ID",generation};
            if(besideDriverWindow(me,p,trafficStop.vehicle))
                return {Action::AskID,p,trafficStop.vehicle,L"Request driver's license",generation,true};
            return {};
        }
        if(p!=suspect && !eligible(me,p,direct?chosenReach:nearReach,TargetUse::Freeze))return {};
        if(!direct && !HAS_ENTITY_CLEAR_LOS_TO_ENTITY(me,p,TRUE,FALSE))return {};
        return {Action::AskID,p,{},L"Ask this person for ID",generation};
    };
    auto tow=[&]()->FieldHint{
        if(!towCar.valid() || !recoveryUnit.emptyVehicle(towCar))return {};
        if(recoveryUnit.markedShift!=generation || recoveryUnit.marked!=towCar) {
            const auto local=GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(towCar,position(me));
            Vector3 lo{},hi{};
            const bool measured=vh::runtime.exists(RecoveryUnit::bounds) &&
                RecoveryUnit::dimensions(towCar,lo,hi);
            // Reserve the trunk for search. Behind the doors, keep the roof
            // prompt only alongside the body, never past the rear bumper.
            // This also rechecks queued F presses without hiding the radio target.
            const bool alongside=measured && (local.x<lo.x || local.x>hi.x);
            if((measured && local.y<=lo.y) || (!alongside && local.y<=-1.35f))return {};
            // VODKA maps the standalone interaction and normal entry to F.
            // F opts into the native door prompt. With a dedicated shortcut,
            // leave unlocked doors to entry unless the car is overturned.
            const bool atDoor=std::abs(local.x)>.65f && std::abs(local.x)<2.2f && std::abs(local.y)<1.35f;
            const bool locked=atDoor && vh::runtime.exists(TrafficStop::readLock) &&
                vh::invoke<int>(TrafficStop::readLock,towCar)==2;
            constexpr uint64_t upsideDown=0xBE5526B5EF621C25ull;
            const bool flipped=vh::runtime.exists(upsideDown) && vh::invoke<bool>(upsideDown,towCar);
            const bool side=local.y<1.35f;
            const float end=side?0.f:(measured?hi.y+.1f:1.55f);
            const float height=flipped?-.65f:side && measured?hi.z+.15f:.75f;
            return {Action::MarkTowVehicle,{},towCar,L"Mark vehicle for tow",generation,
                    !atDoor || locked || flipped,end,height};
        }
        if(recoveryUnit.phase==RecoveryUnit::Phase::Idle &&
           vh::runtime.exists(RecoveryUnit::attached) && !vh::invoke<bool>(RecoveryUnit::attached,towCar))
            return {Action::Tow,{},towCar,L"Dispatch tow for marked vehicle",generation};
        return {};
    };
    const auto aimed=focus?*focus:fieldTarget();
    if(aimed.valid()){
        if(!exists(aimed))return {};
        if(IS_ENTITY_A_PED(aimed))return person(aimed,true);
        if(vh::runtime.exists(RecoveryUnit::isVehicle) && vh::invoke<bool>(RecoveryUnit::isVehicle,aimed)){
            const auto recovery=aimed==towCar?tow():FieldHint{};
            if(recovery.label)return recovery;
            if(aimed==trafficStop.vehicle && trafficStop.canInspectVehicle(me)){
                auto driver=person(trafficStop.driver,false);
                if(driver.native || driver.action==Action::RequestEMS || driver.action==Action::Coroner)return driver;
                return {Action::SearchVehicle,{},aimed,L"Search stopped vehicle",generation};
            }
            return recovery;
        }
    }
    // Deliberate targeting was handled above. Skip broad searches near
    // downed incident actors while the engine changes their state.
    if(nearCasualty)return {};
    if(trafficStop.canInspectVehicle(me)){
        auto hint=person(trafficStop.driver,false);
        if(hint.native || hint.action==Action::RequestEMS || hint.action==Action::Coroner)return hint;
    }
    for(auto p:withScenePatients(suspect,medicalScene.patient)){
        auto result=person(p,false);
        if(result.action==Action::RequestEMS || result.action==Action::Coroner)return result;
    }
    // A person who just left the car should not hide the empty-car prompt.
    if(towCar.valid() && closeTo(me,towCar,5.f)){
        auto recovery=tow();
        if(recovery.action==Action::MarkTowVehicle)return recovery;
    }
    // No nearest-ped scans in the 180 ms poll. Aimed and tracked actors
    // remain available above. Unknown casualties require aim or the radio.
    auto offered=person(selectIDSubject(me,{},false),false);
    if(offered.label)return offered;
    return tow();
}
struct CasualtyGuard {
    ULONGLONG quietUntil=0;
    bool wasFocused=false;
    Ped lastCasualty{};
    Entity lastBare{}; // the focused person last logged as having no field option
    FieldHint sample(Ped me,unsigned generation,Vehicle& found,bool nearbyBody,ULONGLONG now,
                     std::optional<Entity>* sampled=nullptr,std::optional<Vehicle>* plateAhead=nullptr){
        found={};
        if(!exists(me) || IS_PED_DEAD_OR_DYING(me,FALSE))return {};
        if(!IS_PED_ON_FOOT(me))return resolveField(me,generation,{},false,{},plateAhead);
        const Entity target=fieldTarget();
        // Share this tick's result, including an empty result, with the
        // custody hint. An explicit key press still rechecks its own target.
        if(sampled)*sampled=target;
        const bool person=target.valid() && IS_ENTITY_A_PED(target);
        // Lock-on flickers during a fall. Don't sweep nearby cars or switch
        // to an unrelated ID during the gap. Never retain the old action.
        const bool quiet=nearbyBody || now<quietUntil;
        if(!person && (target.valid() || !quiet))found=recoveryUnit.markCandidate(me,quiet,target);
        const auto hint=resolveField(me,generation,found,nearbyBody || (wasFocused && now<quietUntil),target);
        const bool casualty=hint.action==Action::RequestEMS || hint.action==Action::Coroner;
        // Once per focused person: why Request ID and Talk are not offered.
        if(person && !hint.label && target!=lastBare && !IS_ENTITY_DEAD(target)){
            const Ped p=target;
            char line[160];
            sprintf_s(line,"Field / focus without ID / %.1f m / human %d on foot %d can stand %d crew %d order %d cuffed %d mission %d",
                      double(distance(position(me),position(p))),int(IS_PED_HUMAN(p)!=0),int(IS_PED_ON_FOOT(p)!=0),
                      int(canStandForArrest(p)),int(serviceCrew(p)),int(underOrder(p)),int(IS_PED_CUFFED(p)!=0),
                      int(IS_ENTITY_A_MISSION_ENTITY(p)!=0));
            fleetSample(line);
            lastBare=target;
        }else if(hint.label)lastBare={};
        const auto current=casualty?hint.ped:Ped{};
        if(current!=lastCasualty){
            const char* transition=!current.valid()?"lost":lastCasualty.valid()?"changed":"acquired";
            char line[120];
            sprintf_s(line,"Field / casualty %s / direct %d / in custody %d / tracked stop %d",transition,
                      int(person),int(current.valid() && current==suspect),int(current.valid() && underOrder(current)));
            fleetSample(line);
            lastCasualty=current;
        }
        if(casualty){
            if(now>=quietUntil)fleetSample(person?"Field / focused casualty":"Field / tracked casualty");
            wasFocused=person;quietUntil=now+1250;
        }
        return hint;
    }
};
