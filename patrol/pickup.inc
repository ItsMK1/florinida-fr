#include "transport-kit.inc"

// Created and advanced on the script fiber. The player keeps custody until seat readback.
struct PickupUnit {
    Intake intake{};
    TransportKit kit{};
    Escort escort;
    ULONGLONG nextIntakeTry=0;
    Vehicle car{};
    Ped driver{};
    Marker marker;
    Vector3 curb{},jailRoad{},entryRoad{},parkedAt{};
    unsigned shiftId=0;
    int passengerSeat=-2;
    ULONGLONG expires=0;
    enum class Handoff { Arriving, Collecting, Escorting, Loading, Returning, Driving };
    Handoff handoff=Handoff::Arriving;
    ULONGLONG nextWalk=0;
    ULONGLONG nextBrake=0,stillSince=0;
    float initialRange=0,bestRange=0;
    ULONGLONG progressedAt=0,lastUpdate=0;
    bool stopped=false,passengerFlag=false,brakeHeld=false;
    bool departed=false,returningToRoad=false;
    unsigned routeRetries=0;
    static constexpr uint64_t handbrake=0x3B1668EF6E41AE51ull;
    static constexpr uint64_t stopHalt=0x0225E7D183F9CCF4ull,navDrive=0xC3101D11E6A5114Eull;
    static bool locateApproach(Ped me,Vector3& curb,Vector3& start,float& heading);
    static bool clearApproach(Vector3 point);
    static bool roadAt(Vector3 from,Vector3& road,float& heading,float radius) {
        alignas(16) Vector3 result{};
        alignas(16) float direction=0;
        if(!GET_CLOSEST_VEHICLE_NODE_WITH_HEADING(from,reinterpret_cast<Any>(&result),
           reinterpret_cast<Any>(&direction),1,3.f,FALSE) || !gps::validDestination({result.x,result.y,result.z}) ||
           !std::isfinite(direction) || distance(from,result)>radius) return false;
        road=result; heading=direction; return true;
    }
    void drive(Vector3 destination) const {
        // 3a73c1ad:034604 passes the full model key. SDK Hash truncates it.
        vh::invoke<void>(0x9A6288581D5D55D0ull,driver,car,destination,13.f,0,
                         vh::invoke<uint64_t>(modelOf,car),786603,4.f,0.f);
    }
    void releaseBrakes(){
        // BRING_VEHICLE_TO_HALT and the parking brake are independent.
        if(vh::runtime.exists(stopHalt))vh::invoke<void>(stopHalt,car);
        if(vh::runtime.exists(handbrake))vh::invoke<void>(handbrake,car,FALSE);
        brakeHeld=false;
    }
    void logRoute(const char* action) const {
        char detail[192];
        const auto here=position(car);
        const int mission=vh::runtime.exists(FlightDrive::missionType)?vh::invoke<int>(FlightDrive::missionType,car):-1;
        sprintf_s(detail,"Pickup / %s / curb %.1f m / jail %.1f m / speed %.1f / mission %d / retry %u",
                  action,distance(here,parkedAt),distance(here,jailRoad),GET_ENTITY_SPEED(car),mission,routeRetries);
        fleetSample(detail);
    }
    void monitorDeparture(Vector3 here,float speed,ULONGLONG now){
        // Test 31: seat confirmation is not evidence the van actually moved.
        if(!departed && distance(here,parkedAt)>=8.f){
            departed=true;
            if(returningToRoad){drive(jailRoad);returningToRoad=false;}
            logRoute("cleared pickup point");
            stillSince=0;routeRetries=0;
        }
        if(speed>=.7f){stillSince=0;return;}
        if(!stillSince)stillSince=now;
        if(now-stillSince<(departed?20000ull:8000ull) || routeRetries>=2)return;
        ++routeRetries;
        logRoute(returningToRoad?"road exit stalled":"intake route stalled");
        releaseBrakes();
        // The incoming road was reachable. Use the local navmesh to leave
        // a blocked curb, then resume the intake task as soon as we're clear.
        returningToRoad=!departed && routeRetries==1 && distance(here,entryRoad)>10.f &&
                        vh::runtime.exists(navDrive);
        if(returningToRoad){
            vh::invoke<void>(navDrive,driver,car,entryRoad,5.f,0x00104087,1.5f); // 303574b3:026686
            fleetSample("Pickup / short road exit requested");
        }else{
            drive(jailRoad);
            fleetSample("Pickup / intake route reissued");
        }
        stillSince=now;
    }
    void finish() {
        marker.update("",{},"blip_style_mission");
        escort.stop();
        handoff=Handoff::Arriving;nextWalk=0;
        if(brakeHeld && exists(car))releaseBrakes();
        if(exists(pickupPassenger)) {
            if(!IS_ENTITY_DEAD(pickupPassenger)){ // a body is only released
                passengerEvents(pickupPassenger,false);
                CLEAR_PED_TASKS(pickupPassenger,TRUE,FALSE);
                if(IS_PED_CUFFED(pickupPassenger)) UNCUFF_PED(pickupPassenger);
                if(passengerFlag) vh::invoke<void>(0x2A9ABD0520E5074Aull,pickupPassenger,FALSE,FALSE);
            }
            vh::invoke<void>(0xE9D4698BB68E2D07ull,&pickupPassenger);
        }
        if(exists(driver)){
            if(vh::runtime.exists(blockAmbientEvents))vh::invoke<void>(blockAmbientEvents,driver,FALSE);
            vh::invoke<void>(0xE9D4698BB68E2D07ull,&driver);
        }
        if(exists(car)) SET_VEHICLE_AS_NO_LONGER_NEEDED(reinterpret_cast<Any>(&car));
        pickupSubject={}; pickupPassenger={}; car={}; driver={}; stopped=false; passengerFlag=false; passengerSeat=-2;
        kit={};intake={}; nextIntakeTry=0;nextBrake=stillSince=0;initialRange=0;brakeHeld=false;
        departed=returningToRoad=false;routeRetries=0;
    }
    std::wstring request(Ped me,unsigned generation,bool (*appearanceReady)(Vehicle)) {
        if(car.valid()) return pickupPassenger.valid()?L"Transport is taking a prisoner to intake.":L"Transport already assigned. Meet the car at the curb.";
        if(!(stage==Custody::Cuffed || stage==Custody::Dragging) || !exists(suspect) ||
           !hasCustodyRestraint(suspect) || !closeTo(me,suspect,5.f)) return L"Bring a cuffed subject to the curb on foot.";
        if(custodyCarry.owns(suspect) || Escort::downed(suspect) || Escort::busy(suspect) || Escort::heldBy(me)==suspect)
            return L"Wait for the prisoner to stand before requesting transport.";
        if(!vh::runtime.spawn || !vh::runtime.spawnPed)
            return L"Transport needs the vehicle and officer spawners.";
        if(GET_INTERIOR_FROM_ENTITY(me) || !IS_PED_ON_FOOT(me)) return L"Request transport outside beside a road.";
        float heading=0;
        Vector3 start{};
        if(!locateApproach(me,curb,start,heading))return L"No clear approach for a transport unit. Try the next curb.";
        jailRoad=jailNear(position(me));
        float jailHeading=0;
        if(vh::runtime.exists(0x34DBCCABDC3002B3ull))roadAt(jailRoad,jailRoad,jailHeading,25.f);
        const auto prisoner=suspect;
        constexpr auto crew=TransportKit::guard;
        FleetModel model(TransportKit::model),crewModel(crew);
        if(!model.wait(generation) || !crewModel.wait(generation))return L"Transport vehicle or officer model could not be loaded. You retain custody.";
        if(!sameShift(generation) || PLAYER_PED_ID()!=me || !clearApproach(start) ||
           !vh::runtime.spawn(TransportKit::model,start,heading,&car) || !exists(car)) {finish();return L"Transport vehicle unavailable. Retry pickup.";}
        if(!TransportKit::van(car)){finish();return L"Transport vehicle model could not be confirmed. You retain custody.";}
        if(!kit.fit(car,generation,appearanceReady)){
            finish();return L"Corrections van markings unavailable. You retain custody.";}
        if(!IS_VEHICLE_SEAT_FREE(car,-1) || TransportKit::seat(car)<0){finish();return L"Transport seat unavailable. You retain custody.";}
        auto side=GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(car,{-2.f,0,0,0});
        if(!vh::runtime.spawnPed(crew,side,heading,&driver) || !exists(driver) || vh::invoke<uint64_t>(modelOf,driver)!=crew){
            finish();return L"Transport officer could not be placed. You retain custody.";}
        if(vh::runtime.exists(blockAmbientEvents))vh::invoke<void>(blockAmbientEvents,driver,TRUE);
        SET_PED_INTO_VEHICLE(driver,car,-1);
        for(int i=0;i<30 && exists(car) && GET_PED_IN_VEHICLE_SEAT(car,-1)!=driver;++i) vh::runtime.wait(0);
        if(!exists(car) || !exists(driver) || GET_PED_IN_VEHICLE_SEAT(car,-1)!=driver || !sameShift(generation) || !exists(prisoner) ||
           PLAYER_PED_ID()!=me || IS_PED_DEAD_OR_DYING(me,FALSE)) {finish();return L"Transport dispatch cancelled.";}
        kit.nextCheck=GetTickCount64()+1500;
        vh::invoke<void>(0x37B27ED0E86B4B03ull,car,TRUE);
        vh::invoke<void>(0x37B27ED0E86B4B03ull,driver,TRUE);
        shiftId=generation; pickupSubject=prisoner; intake=currentIntake; expires=GetTickCount64()+120000;
        entryRoad=start;
        initialRange=bestRange=distance(position(car),curb);progressedAt=GetTickCount64();
        char entry[140];
        sprintf_s(entry,"Pickup / start %.1f m from officer / curb %.1f m from prisoner",distance(position(car),position(me)),distance(curb,position(prisoner)));
        fleetSample(entry);
        fleetSample("Pickup / Corrections Burrito dispatched / s_m_m_guard_prison_00");
        drive(curb);
        return L"Transport dispatched. Stay with the prisoner for handoff.";
    }
    void update(Ped me,bool duty,unsigned generation) {
        const auto wall=GetTickCount64(),gap=wall-std::exchange(lastUpdate,wall);
        if(!car.valid()) return;
        if(gap>2000 && gap!=wall){ // as Responders::holdTimers
            for(auto* at:{&expires,&nextWalk})if(*at)*at+=gap;
            for(auto* at:{&progressedAt,&stillSince})if(*at)*at=(std::min)(*at+gap,wall);
            fleetSample("Pickup / update gap over 2 s / timers held");
        }
        const bool carrying=pickupPassenger.valid();
        // A Test 30 handoff cancelled after parking. Record the first failing
        // condition before finish() clears the subject and crew handles.
        const char* reason=nullptr;
        if(!duty || shiftId!=generation)reason="shift changed";
        else if(!exists(me) || IS_PED_DEAD_OR_DYING(me,FALSE))reason="officer unavailable";
        else if(!exists(driver) || IS_PED_DEAD_OR_DYING(driver,FALSE))reason="guard unavailable";
        else if(!exists(car))reason="van unavailable";
        else if((handoff==Handoff::Arriving || handoff==Handoff::Driving) && GET_PED_IN_VEHICLE_SEAT(car,-1)!=driver)reason="guard left driver seat";
        else if(GetTickCount64()>expires)reason="deadline";
        else if(!carrying && suspect!=pickupSubject)reason="custody subject changed";
        else if(!carrying && stage==Custody::Seated)reason="subject already seated";
        else if(!carrying && !hasCustodyRestraint(suspect))reason="restraint unconfirmed";
        else if(carrying && exists(pickupPassenger) && IS_ENTITY_DEAD(pickupPassenger))reason="prisoner dead"; // a body keeps its seat
        if(reason){
            char detail[128];
            sprintf_s(detail,"Pickup / cancelled / handoff %u / %s",static_cast<unsigned>(handoff),reason);
            fleetSample(detail);
            finish(); report(carrying?L"Transport tracking ended. Intake unconfirmed.":L"Pickup cancelled. No prisoner transferred."); return;
        }
        kit.update(car,GetTickCount64());
        marker.update("Prisoner transport",position(car),"blip_style_friendly",false,"blip_lock",true,colorFriendly);
        const auto now=GetTickCount64();
        if(carrying) {
            if(!exists(pickupPassenger) || GET_PED_IN_VEHICLE_SEAT(car,passengerSeat)!=pickupPassenger) {
                finish(); report(L"Prisoner left transport. Intake unconfirmed."); return;
            }
            if(handoff==Handoff::Returning){
                if(GET_PED_IN_VEHICLE_SEAT(car,-1)!=driver){
                    if(now<nextWalk || !IS_VEHICLE_SEAT_FREE(car,-1) || GET_ENTITY_SPEED(car)>1.f)return;
                    if(nextWalk && closeTo(driver,car,3.8f)){
                        SET_PED_INTO_VEHICLE(driver,car,-1);
                        nextWalk=now+4000;
                        fleetSample("Pickup / guard seat retry / awaiting readback");
                    }else{
                        vh::invoke<void>(0xB92F63573DF1AF55ull,driver,car,16000,-1,1.7f,1);
                        nextWalk=now+16000;
                        fleetSample("Pickup / guard returning to driver seat");
                    }
                    return;
                }
                handoff=Handoff::Driving;
                // As in checkSeat: a driver getting in can end the passenger's hold.
                passengerEvents(pickupPassenger,true);
                TASK_PAUSE(pickupPassenger,INT_MAX);
                parkedAt=position(car);stillSince=0;bestRange=distance(parkedAt,jailRoad);
                releaseBrakes();
                drive(jailRoad);
                logRoute("both seats confirmed / intake route requested");
            }
            const auto here=position(car);
            const float speed=GET_ENTITY_SPEED(car);
            const float left=distance(here,jailRoad);
            // A long drive outlasted the fixed limit and lost the prisoner. Only getting closer renews it.
            if(left+10.f<bestRange){bestRange=left;expires=now+240000;}
            // Jail points can stand off the road: a van held still close by has arrived. One that was called right
            // beside the jail may never leave the kerb: it first gets both route retries.
            const bool pulledUp=left<=30.f && speed<.7f && stillSince && now-stillSince>=10000 && (departed || routeRetries>=2);
            if(left>9.f && !pulledUp){monitorDeparture(here,speed,now);return;}
            if(speed>1.5f || now<nextIntakeTry)return;
            if(!nextIntakeTry)logRoute("at intake / attempting booking");
            nextIntakeTry=now+5000;
            auto detail=bookAtIntake(pickupPassenger,intake,shiftId);
            if(!exists(pickupPassenger) || IS_ENTITY_DEAD(pickupPassenger)) finish();
            report(std::move(detail)); return;
        }
        const float range=distance(position(car),curb),speed=GET_ENTITY_SPEED(car);
        if(speed>=.7f)stillSince=0;else if(!stillSince)stillSince=now;
        bool walkIn=false;
        const bool reachable=range<=21.f && initialRange-range>=6.f && stillSince && now-stillSince>=2500;
        if(!stopped && handoff==Handoff::Arriving){
            const auto prisonerAt=position(pickupSubject);
            const auto here=position(car);
            const float toPrisoner=distance(here,prisonerAt);
            if(range+1.f<bestRange){bestRange=range;progressedAt=now;}
            // Don't circle the block looking for a node when the officer
            // can already walk from the lot entrance to the prisoner.
            if(toPrisoner<=18.f && std::abs(here.z-prisonerAt.z)<3.f &&
               (initialRange-range>=5.f || (stillSince && now-stillSince>=3000)))walkIn=true;
            else if(now-progressedAt>=12000 || range>initialRange+18.f){
                if(now>=nextWalk){
                    drive(curb);progressedAt=now;nextWalk=now+12000;
                    fleetSample("Pickup / rerouted to collection point");
                }
            }
        }
        if(!stopped && (walkIn || range<11.f || reachable)) {
            if(speed>.7f && now>=nextBrake){BRING_VEHICLE_TO_HALT(car,3.f,5000,FALSE,FALSE);nextBrake=now+1000;}
            if(speed<=.7f){
                stopped=true;
                if(vh::runtime.exists(handbrake)){vh::invoke<void>(handbrake,car,TRUE);brakeHeld=true;}
                handoff=Handoff::Collecting;nextWalk=now+7000;
                TASK_LEAVE_VEHICLE(driver,car,0,{},0,0);
                report(L"Transport parked. Officer collecting the prisoner.");
            }
        }
        if(!stopped || GET_ENTITY_SPEED(car)>1.f)return;
        if(GET_PED_IN_VEHICLE_SEAT(car,-1)==driver){
            if(now>=nextWalk){
                TASK_LEAVE_VEHICLE(driver,car,0,{},0,0);
                nextWalk=now+7000;
            }
            return;
        }
        if(!IS_PED_ON_FOOT(driver))return;
        if(handoff==Handoff::Collecting){
            if(!closeTo(driver,suspect,2.4f)){
                if(now>=nextWalk){vh::invoke<void>(0x14F2E77D95F8EDBAull,driver,suspect,12000,1.2f,1.8f);nextWalk=now+12000;}
                return;
            }
            if(custodyCarry.owns(suspect) || Escort::busy(suspect) || Escort::downed(suspect))return;
            if(stage==Custody::Dragging)endEscortOnFoot(); // held until the guard's own escort starts
            if(!escort.begin(driver,suspect))return;
            // Follow replaces the stand task, even if the guard never moves.
            // On interruption the same prisoner's next eligible monitor tick
            // must issue a fresh hold. Transfer and release both reset it.
            cuffedHold={now,0,position(suspect)};
            handoff=Handoff::Escorting;nextWalk=0;
        }
        // A follow offset can lie inside the van. Once the guard is at
        // the van, approach the stationary guard instead of retrying the
        // same blocked offset until the escort aborts (Test 29B and 29C).
        const bool atVan=closeTo(driver,car,3.8f);
        const bool together=closeTo(suspect,car,4.5f) && closeTo(suspect,driver,3.f);
        const bool loading=handoff==Handoff::Loading;
        if(!escort.active(driver,suspect) || !IS_PED_CUFFED(suspect) ||
           (loading ? (now>=nextWalk || !IS_PED_ON_FOOT(suspect) || Escort::busy(suspect) ||
                       Escort::downed(suspect) || detained(suspect) || detained(driver) || grappled(driver) ||
                       !closeTo(suspect,driver,9.f)) : !escort.tick(now))){
            // Distinguish a stalled guard from a follower blocked at the van.
            char entry[154];
            sprintf_s(entry,"Pickup / interrupted / guard to van %.1f m / prisoner to van %.1f m / separation %.1f m / cuffs %d",
                distance(position(driver),position(car)),distance(position(pickupSubject),position(car)),
                distance(position(driver),position(pickupSubject)),int(IS_PED_CUFFED(pickupSubject)));
            fleetSample(entry);
            finish();report(L"Transport escort interrupted. You retain custody.");return;
        }
        if(!atVan || !together){
            if(loading)return;
            // gamemodes.story000 232785 uses this 20 s, 0.5 m approach
            // before vehicle entry. Keep both proximity gates for seating.
            if(atVan || escort.retries){
                if(!atVan)vh::invoke<void>(Escort::approach,driver,car,20000,.5f,1.02f);
                vh::invoke<void>(Escort::approach,suspect,driver,20000,.5f,1.02f);
                handoff=Handoff::Loading;nextWalk=now+20000;
                fleetSample("Pickup / final approach to guard / waiting for both at van");
            }else if(now>=nextWalk){
                vh::invoke<void>(Escort::approach,driver,car,20000,.5f,1.02f);nextWalk=now+20000;
            }
            return;
        }
        const int seat=TransportKit::seat(car);
        if(seat<0){finish();report(L"Pickup seat unavailable. You retain custody.");return;}
        escort.stop();
        auto failedHandoff=[&] {
            finish();report(L"Pickup seat unavailable. You retain custody.");
        };
        if(stage!=Custody::Cuffed || !sameShift(generation) || !exists(car) || !exists(suspect) ||
           GET_ENTITY_SPEED(car)>1.f || !IS_VEHICLE_SEAT_FREE(car,seat)) {failedHandoff();return;}
        SET_PED_INTO_VEHICLE(suspect,car,seat);
        for(int i=0;i<24 && exists(car) && GET_PED_IN_VEHICLE_SEAT(car,seat)!=suspect;++i) vh::runtime.wait(0);
        if(!exists(car) || GET_PED_IN_VEHICLE_SEAT(car,seat)!=suspect) {failedHandoff();return;}
        passengerFlag=cuffFlagSet; pickupPassenger=suspect; pickupSubject={};
        if(currentIntake.filed) intake=currentIntake;
        passengerSeat=seat;
        passengerEvents(pickupPassenger,true);
        TASK_PAUSE(pickupPassenger,INT_MAX);
        if(releasedWithCustody==suspect) releasedWithCustody={};
        reset(); expires=GetTickCount64()+240000;
        custodyRetain(pickupPassenger); // a street prisoner leaves an unclaimed seat; finish() lets go
        handoff=Handoff::Returning;nextWalk=0;
        report(L"Prisoner aboard. Transport has custody. You can detain another subject.");
    }
};
PickupUnit transportUnit;
Vehicle reservedTransportCar() { return transportUnit.car; }
