// Operates on the patrol script fiber. Only a civilian driving in front of the officer is eligible.
struct TrafficStop {
    Vehicle vehicle{};
    Ped driver{},owner{},contact{};
    Vector3 curb{};
    float roadHeading=0;
    bool parking=false;
    struct Retry { Vehicle car{}; Ped ped{}; unsigned shiftId=0; ULONGLONG until=0; };
    Retry timedOut{};
    static constexpr uint64_t park=0x9715C8B1F0C1CB16ull;
    unsigned generation=0;
    ULONGLONG deadline=0,nextCheck=0;
    bool parked=false,pursuit=false,leftVehicle=false,driverOrderedOut=false;
    bool haltIssued=false;
    bool brakeHeld=false;
    ULONGLONG nextBrake=0;
    bool hasShoulder=false;
    ULONGLONG nextShoulderCheck=0;
    ULONGLONG lastProgress=0,crawlSince=0;
    float nearestShoulder=10000.f;
    Vector3 stationaryAt{};
    ULONGLONG lastSpeedSample=0;
    static constexpr float stoppedSpeed=.12f;
    static constexpr ULONGLONG settleTime=750;
    ULONGLONG lastSeen=0,stationarySince=0,nextExitCheck=0;
    FlightDrive flight;
    ULONGLONG missingSince=0;
    bool keptDriver=false,keptVehicle=false,ambientCruise=true;
    static constexpr uint64_t claimTraffic=0xF7D1A79123E63D77ull,owned=0x341ECCCD9DD4E67Full,
        releaseTraffic=0xE9D4698BB68E2D07ull,stopHalt=0x0225E7D183F9CCF4ull;
    // The stolen car is script-spawned. An ambient stop runner can unload even
    // while its vehicle mission is healthy. Never take another script's pair.
    static bool retainRunner(Entity item){
        if(!vh::runtime.exists(claimTraffic) || !vh::runtime.exists(owned) ||
           !vh::runtime.exists(releaseTraffic) || !exists(item) || IS_ENTITY_A_MISSION_ENTITY(item))return false;
        vh::invoke<void>(claimTraffic,item,TRUE,FALSE);
        return exists(item) && IS_ENTITY_A_MISSION_ENTITY(item) && vh::invoke<bool>(owned,item);
    }
    static void releaseRunner(Entity item,bool& retained){
        if(retained && exists(item) && IS_ENTITY_A_MISSION_ENTITY(item) && vh::invoke<bool>(owned,item))
            vh::invoke<void>(releaseTraffic,&item);
        retained=false;
    }
    void releasePair(){
        releaseRunner(driver,keptDriver);
        releaseRunner(vehicle,keptVehicle);
    }
    float cruise=0;
    Marker pursuitMarker;
    Vector3 lastPoint{};
    std::vector<Ped> orderedOut;
    std::vector<Ped> waitingOutside;
    std::vector<ULONGLONG> exitRetry;
    std::vector<bool> retriedExit;
    int originalLock=-1;
    static constexpr uint64_t readLock=0xB0DB962C379802EBull,writeLock=0xF8A2AA2669087595ull;
    static constexpr uint64_t handbrake=0x3B1668EF6E41AE51ull;
    static constexpr uint64_t roadSide=0x737FF61BE90B904Eull,driveTo=0x9A6288581D5D55D0ull,
        cruiseSpeed=0x82CE26F7A3647B42ull,
        enteringCar=0x27C85A0306D96E51ull,standStill=0x126CE6A66E641EC1ull;

    static bool ahead(Vector3 local) {
        return local.y>1.f && local.y<=35.f && std::abs(local.x)<=3.5f && std::abs(local.z)<3.f;
    }
    bool sameDriver() const {
        return exists(vehicle) && exists(driver) && GET_PED_IN_VEHICLE_SEAT(vehicle,-1)==driver;
    }
    struct Front { Vehicle car{}; Ped driver{}; };
    static Front aheadOf(Ped me,bool forStop,bool refresh=true) {
        auto cruiser=GET_VEHICLE_PED_IS_USING(me,FALSE);
        if(!exists(cruiser) || GET_PED_IN_VEHICLE_SEAT(cruiser,-1)!=me) return {};
        Front target;
        float best=36.f;
        for(auto car:transportCandidates(me,position(me),refresh)) {
            if(car==cruiser || !exists(car) || IS_ENTITY_DEAD(car) ||
               (forStop && (car==reservedTransportCar() || IS_ENTITY_A_MISSION_ENTITY(car)))) continue;
            const auto local=GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(cruiser,position(car));
            if(!ahead(local) || local.y>=best) continue;
            if(forStop) {
                const auto nose=GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(car,{0,1.f,0,0});
                if(!(GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(cruiser,nose).y-local.y>.5f)) continue;
            }
            auto ped=GET_PED_IN_VEHICLE_SEAT(car,-1);
            if(forStop && (!exists(ped) || IS_PED_A_PLAYER(ped) || !IS_PED_HUMAN(ped) || IS_PED_DEAD_OR_DYING(ped,FALSE) ||
               IS_ENTITY_A_MISSION_ENTITY(ped) || underOrder(ped) || isIncidentPed(ped))) continue;
            target={car,ped}; best=local.y;
        }
        return target;
    }
    static bool fleeRoll() {
        static std::mt19937 rng(std::random_device{}());
        return std::bernoulli_distribution(.30)(rng);
    }
    static float stoppingLead(float speed) {
        return std::clamp(9.f+speed*.8f+speed*speed/5.6f,16.f,150.f);
    }
    static bool shoulder(Vehicle target,float lead,Vector3& point) {
        std::vector<Vehicle> cars;
        const auto driverPed=GET_PED_IN_VEHICLE_SEAT(target,-1);
        if(!exists(driverPed))return false;
        readNearbyVehicles(driverPed,cars);
        // One lookup tries up to nine points. Sample each car only once.
        std::vector<Vector3> occupied;
        occupied.reserve(cars.size());
        for(const auto car:cars)if(car!=target && exists(car))occupied.push_back(position(car));
        auto clear=[&](Vector3 p) {
            for(const auto& at:occupied)if(distance(at,p)<6.f)return false;
            return true;
        };
        // Prefer a real shoulder further along over the next traffic lane.
        for(float extra:{0.f,12.f,24.f}) {
            const auto sample=GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(target,{3.2f,lead+extra,0,0});
            alignas(16) Vector3 found{};
            if(vh::invoke<bool>(roadSide,sample,0,&found) && gps::validDestination({found.x,found.y,found.z}) &&
               distance(found,sample)<13.f && std::abs(found.z-sample.z)<3.f) {
                const auto local=GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(target,found);
                if(local.x>=2.f && local.x<=7.5f && local.y>=lead*.75f && clear(found)) {
                    point=found;return true;
                }
            }
        }
        for(float extra:{0.f,12.f,24.f}) {
            // Bridges may have a paved shoulder without a side-of-road node.
            // Check the surface on both wheel tracks and reject a separating rail.
            constexpr uint64_t onRoad=0x03AC94F6EDA40B54ull;
            if(!vh::runtime.exists(onRoad))continue;
            for(float side:{3.5f,2.7f}) {
                const auto center=GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(target,{0,lead+extra,0,0});
                auto candidate=GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(target,{side,lead+extra,0,0});
                auto edge=GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(target,{side+1.1f,lead+extra,0,0});
                if(!clear(candidate))continue;
                Vector3 hit{},normal{};
                auto surface=[&](Vector3 p){
                    auto above=p,below=p;above.z+=1.5f;below.z-=1.5f;
                    return PriorityScene::shopRay(above,below,hit,normal) && normal.z>.94f &&
                        std::abs(hit.z-center.z)<1.2f;
                };
                if(!vh::invoke<bool>(onRoad,center,Entity{}) && !surface(center))continue;
                auto from=center;from.z+=.55f;edge.z+=.55f;
                if(PriorityScene::shopRay(from,edge,hit,normal))continue;
                edge.z-=.55f;
                auto paved=[&](Vector3 p){return vh::invoke<bool>(onRoad,p,Entity{}) || surface(p);};
                const auto beyond=GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(target,{side+2.f,lead+extra,0,0});
                if(paved(candidate) && paved(edge) && !vh::invoke<bool>(onRoad,beyond,Entity{})){point=candidate;return true;}
            }
        }
        return false;
    }
    void approachCurb(Ped ped,Vehicle car) {
        const auto local=GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(car,curb);
        finalApproach=local.y<36.f;
        roadHeading=GET_ENTITY_HEADING(car);
        // Stay in the lane while decelerating. A distant world coordinate
        // can be on the wrong side of a curve by the time we reach it.
        if(!finalApproach)TASK_VEHICLE_DRIVE_WANDER(ped,car,cruise,786603,FALSE);
        else TASK_VEHICLE_DRIVE_TO_COORD(ped,car,curb,cruise,0,GET_ENTITY_MODEL(car),
            1|2|4|8|16|32|16777216,1.2f,0.f);
        char sample[144];
        sprintf_s(sample,"Pull-over / %s / right %.1f m / ahead %.1f m / speed %.0f mph / target %.0f mph",
            finalApproach?"final":"approach",local.x,local.y,GET_ENTITY_SPEED(car)*2.23694f,cruise*2.23694f);
        std::lock_guard<std::mutex> lock(gate);pursuitSample=sample;
    }
    bool finalApproach=false,correctedCurb=false;
    // Leave the ambient driver alone while the title reacts to emergency lights.
    // Measure displacement against the original lane, not the moving cruiser.
    ULONGLONG observeUntil=0;
    Vector3 signalAt{},rightPoint{};
    float signalSpeed=0,initialYield=0;
    static bool nearRoadEdge(Vector3 at){
        alignas(16) Vector3 edge{};
        return vh::invoke<bool>(roadSide,at,0,&edge) && distance(at,edge)<1.8f;
    }
    void scriptedApproach(float speed,ULONGLONG now) {
        observeUntil=0;
        vh::invoke<void>(blockAmbientEvents,driver,TRUE);
        cruise=std::clamp(speed,5.f,30.f);
        lastProgress=now;
        hasShoulder=shoulder(vehicle,stoppingLead(speed),curb);
        if(hasShoulder) approachCurb(driver,vehicle);
        else {
            TASK_VEHICLE_DRIVE_WANDER(driver,vehicle,cruise,786603,FALSE);
            nextShoulderCheck=now+500;
        }
    }
    bool observeYield(Vector3 at,float speed,ULONGLONG now) {
        const float right=initialYield+(at.x-signalAt.x)*(rightPoint.x-signalAt.x)+(at.y-signalAt.y)*(rightPoint.y-signalAt.y);
        const bool aligned=std::abs(std::remainder(GET_ENTITY_HEADING(vehicle)-roadHeading,6.283185307f))<.32f;
        const bool shifted=right>=1.6f && right<=5.5f && std::abs(at.z-signalAt.z)<4.f;
        // A lane change at a red light can look just like a yield. Use
        // the same edge test as a driver already stopped at signal time.
        if(shifted && aligned && speed<1.25f && now<=observeUntil+500 && nearRoadEdge(at)) {
            vh::invoke<void>(blockAmbientEvents,driver,TRUE);
            observeUntil=0;haltIssued=true;deadline=now+15000;
            std::lock_guard<std::mutex> lock(gate);
            pursuitSample="Pull-over / accepted ambient right-side yield / right "+std::to_string(right)+" m";
            return false;
        }
        if(now<observeUntil && !IS_PED_ON_FOOT(owner)) {
            // Give a driver who is already moving over time to finish.
            if(right>.55f && right<=5.5f && speed<signalSpeed-.75f)
                observeUntil=lastProgress+5000;
            return true;
        }
        scriptedApproach(speed,now);
        std::lock_guard<std::mutex> lock(gate);
        pursuitSample="Pull-over / scripted fallback / right "+std::to_string(right)+" m / speed "+std::to_string(speed)+" m/s";
        return true;
    }
    std::wstring start(Ped me,unsigned shiftId,bool (*roll)()=fleeRoll,Vehicle expected={},Ped occupant={}) {
        if(driver.valid()) return pursuit?L"Traffic pursuit already active.":L"A traffic stop is already active.";
        if(!vh::runtime.exists(roadSide) || !vh::runtime.exists(driveTo) || !vh::runtime.exists(cruiseSpeed) ||
           !vh::runtime.exists(blockAmbientEvents)) return L"Roadside driving unavailable on this build.";
        const auto front=aheadOf(me,true);
        if(expected.valid() && (front.car!=expected || front.driver!=occupant))return L"The vehicle ahead changed. Select the new target to stop it.";
        auto target=front.car; auto closest=front.driver;
        if(!target.valid()) return L"Follow a civilian vehicle in the same lane within 35 m.";
        const float speed=GET_ENTITY_SPEED(target);
        if(!std::isfinite(speed) || speed<0.f)return L"Unable to read vehicle speed.";
        const bool retry=timedOut.car==target && timedOut.ped==closest && timedOut.shiftId==shiftId &&
                         GetTickCount64()<timedOut.until;
        timedOut={};
        const bool flee=!retry && roll();
        std::wstring plate;
        if(readPlate(target,plate)) {
            const auto details=describePlate(target,plate);
            reportUnit(L"Traffic stop / "+plate+L" / "+details.color+L" "+details.make+L" "+details.model);
        }
        vehicle=target; driver=closest; owner=me; generation=shiftId; pursuit=flee;
        {std::lock_guard<std::mutex> lock(gate); activeTrafficStop=true;}
        lastProgress=GetTickCount64();deadline=lastProgress+45000;nextCheck=0;parked=false;
        if(pursuit) {
            keptVehicle=retainRunner(vehicle);
            keptDriver=retainRunner(driver);
            fleetSample(keptDriver && keptVehicle?"Traffic pursuit / ambient driver and vehicle retained":
                "Traffic pursuit / retention incomplete");
            vh::invoke<void>(blockAmbientEvents,driver,TRUE);
            if(vh::runtime.exists(stopHalt))vh::invoke<void>(stopHalt,vehicle);
            flight.start(driver,vehicle,me,lastProgress,(1u<<1)|(1u<<4));
            lastPoint=position(vehicle); lastSeen=GetTickCount64();
            trafficLocator.start(driver,vehicle,lastSeen);
            {std::lock_guard<std::mutex> lock(gate); activeTrafficPursuit=true;}
            return L"Driver failed to yield. Traffic pursuit active.";
        }
        const auto cruiser=GET_VEHICLE_PED_IS_USING(me,FALSE);
        if(!retry && exists(cruiser) && vh::runtime.exists(PatrolSiren::lights) && vh::invoke<bool>(PatrolSiren::lights,cruiser)) {
            signalAt=position(vehicle);
            rightPoint=GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(vehicle,{1.f,0,0,0});
            roadHeading=GET_ENTITY_HEADING(vehicle);signalSpeed=speed;
            // Lights may have moved the car before the player selected it.
            // Don't send a stopped car back into traffic, or treat a same-lane
            // red light as compliance just because the vehicle is stationary.
            const float lateral=GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(cruiser,signalAt).x;
            if(speed<1.25f && lateral>=1.6f &&
               std::abs(std::remainder(GET_ENTITY_HEADING(cruiser)-roadHeading,6.283185307f))<.32f &&
               nearRoadEdge(signalAt))
                initialYield=lateral;
            observeUntil=lastProgress+2000;
            std::lock_guard<std::mutex> lock(gate);
            pursuitSample="Pull-over / observing ambient response to lights";
            return L"Pull-over signal sent. Give the driver room to yield.";
        }
        scriptedApproach(speed,lastProgress);
        return hasShoulder?L"Pull-over signal sent. Follow the vehicle to the roadside.":L"Driver signaled. Follow to the next clear shoulder.";
    }
    void unlockAfterExit() {
        if(originalLock>=0 && exists(vehicle) && vh::invoke<int>(readLock,vehicle)==2)
            vh::invoke<void>(writeLock,vehicle,originalLock);
        originalLock=-1;
    }
    void lockAfterExit() {
        if(originalLock>=0 || !vh::runtime.exists(readLock) || !vh::runtime.exists(writeLock)) return;
        const int value=vh::invoke<int>(readLock,vehicle);
        if(value==0 || value==1) {
            vh::invoke<void>(writeLock,vehicle,2);
            originalLock=value;
        }
    }
    std::wstring end(const wchar_t* outcome=L"Traffic pursuit stood down.") {
        if(!driver.valid()) return L"No active traffic stop.";
        unlockAfterExit();
        if(haltIssued && exists(vehicle) && vh::runtime.exists(stopHalt))vh::invoke<void>(stopHalt,vehicle);
        if(brakeHeld && exists(vehicle))vh::invoke<void>(handbrake,vehicle,FALSE);
        auto unblock=[](Ped ped){
            if(exists(ped) && !underOrder(ped) && ped!=pickupPassenger)
                vh::invoke<void>(blockAmbientEvents,ped,FALSE);
        };
        // Custody owns ambient suppression from Freeze through handoff.
        if(pursuit && !underOrder(driver) && driver!=pickupPassenger && exists(driver)) FlightDrive::keep(driver,false);
        if(!observeUntil) unblock(driver);
        for(auto ped:orderedOut) if(exists(ped) && !underOrder(ped) && ped!=pickupPassenger) {
            FlightDrive::keep(ped,false);
            if(ped!=driver) unblock(ped);
        }
        if(!observeUntil && sameDriver() && !underOrder(driver) && driver!=pickupPassenger && !IS_PED_CUFFED(driver) &&
           (!IS_ENTITY_A_MISSION_ENTITY(driver) || (keptDriver && vh::invoke<bool>(owned,driver))) &&
           (!IS_ENTITY_A_MISSION_ENTITY(vehicle) || (keptVehicle && vh::invoke<bool>(owned,vehicle))) &&
           !IS_PED_DEAD_OR_DYING(driver,FALSE) && !IS_ENTITY_DEAD(vehicle)){
            // Cancel the indefinite pause and the separate vehicle halt before
            // handing the seated driver back to ordinary traffic.
            if(parked && !driverOrderedOut){
                CLEAR_PED_TASKS(driver,TRUE,FALSE);
                fleetSample("Traffic stop / pause and halt released / returning driver to traffic");
            }
            TASK_VEHICLE_DRIVE_WANDER(driver,vehicle,12.f,786603,FALSE);
        }
        releasePair();
        if(pursuit) {
            trafficLocator={};
            pursuitMarker.update("",{},"blip_style_objective");
            std::lock_guard<std::mutex> lock(gate); activeTrafficPursuit=false; trafficOutcome=outcome;
        }
        for(auto ped:orderedOut) if(exists(ped) && !underOrder(ped) && !IS_PED_CUFFED(ped) && IS_PED_ON_FOOT(ped) &&
            !IS_ENTITY_A_MISSION_ENTITY(ped) && !IS_ENTITY_DEAD(ped)) TASK_WANDER_STANDARD(ped,1.f,0);
        const std::wstring messageText=pursuit?outcome:L"Traffic stop ended.";
        {std::lock_guard<std::mutex> lock(gate); activeTrafficStop=false;}
        *this={};
        return messageText;
    }
    void update(Ped me,bool duty,unsigned shiftId,ULONGLONG now=GetTickCount64()) {
        if(!driver.valid()) return;
        if(!duty || shiftId!=generation || owner!=me) { end(); return; }
        if(now<nextCheck) return;
        nextCheck=now+(orderedOut.empty()?250:65);
        if(pursuit) {
            if(!exists(driver)) {
                if(!missingSince){missingSince=now;fleetSample("Traffic pursuit / driver handle missing");}
                if(now-missingSince>=2000)report(end(L"Traffic pursuit ended. Driver escaped."));
                return;
            }
            missingSince=0;
            if(hasCustodyRestraint(driver)) {report(end(L"Traffic pursuit ended. Driver in custody."));return;}
            if(IS_PED_DEAD_OR_DYING(driver,FALSE)) {report(end(L"Traffic pursuit ended. Driver down."));return;}
            if(IS_PED_DEAD_OR_DYING(me,FALSE)) {report(end());return;}
            if(sameDriver() && !underOrder(driver)){
                if(ambientCruise && now-flight.progressAt>=250 && !flight.takingExit){
                    if(vh::invoke<int>(FlightDrive::missionType,vehicle)==8){
                        flight.releaseAmbientCruise(driver);
                        ambientCruise=false;
                    }
                }
                flight.update(driver,vehicle,now);
            }
            if(!sameDriver() && !leftVehicle && !underOrder(driver) && IS_PED_ON_FOOT(driver)) {
                FlightDrive::keep(driver,false);
                // Restore civilian eligibility for on-foot interactions.
                releasePair();
                flight.foot.begin(driver,me,now); leftVehicle=true;trafficLocator.vehicle={};
            }
            if(leftVehicle)flight.foot.update(driver,me,now);
            const bool seen=HAS_ENTITY_CLEAR_LOS_TO_ENTITY(me,driver,TRUE,FALSE);
            if(seen){lastPoint=position(driver); lastSeen=now;}
            else if(now-lastSeen>=30000){report(end(L"Traffic pursuit ended. Driver escaped."));return;}
            if(trafficLocator.expired(driver,now)) pursuitMarker.update("",{},"blip_style_objective");
            else pursuitMarker.update(seen?"Traffic stop runner":"Driver last seen",lastPoint,"blip_style_objective",false,nullptr,true);
            return;
        }
        if(!exists(vehicle) || !exists(driver) || (!sameDriver() && !driverOrderedOut) || IS_PED_DEAD_OR_DYING(driver,FALSE) ||
           !closeTo(me,vehicle,160.f) || IS_PED_DEAD_OR_DYING(me,FALSE)) {report(end());return;}
        if(!parked) {
            const float speed=GET_ENTITY_SPEED(vehicle);
            if(!std::isfinite(speed) || speed<0.f){
                stationarySince=0;
                if(now>=deadline)report(end());
                return;
            }
            const auto at=position(vehicle);
            if(observeUntil && observeYield(at,speed,now))return;
            const bool slow=speed<1.5f;
            if(!slow)crawlSince=0;
            else if(!crawlSince)crawlSince=now;
            const bool settledEarly=slow && (now-lastProgress>=3500 || now-crawlSince>=4500);
            if(!haltIssued && !hasShoulder && now>=nextShoulderCheck) {
                nextShoulderCheck=now+500;
                if(cruise>5.f) {
                    cruise=(std::max)(5.f,cruise-1.25f);
                    vh::invoke<void>(cruiseSpeed,driver,cruise);
                }
                hasShoulder=shoulder(vehicle,stoppingLead(speed),curb);
                if(hasShoulder){lastProgress=now;approachCurb(driver,vehicle);}
            }
            bool atShoulder=false;
            if(!haltIssued && hasShoulder) {
                const float remaining=distance(at,curb);
                if(remaining+1.f<nearestShoulder){nearestShoulder=remaining;lastProgress=now;}
                const float goal=std::clamp(std::sqrt(5.6f*(std::max)(0.f,remaining-2.f)),1.5f,cruise);
                if(goal<cruise-.4f) {cruise=goal; vh::invoke<void>(cruiseSpeed,driver,cruise);}
                const auto offset=GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(vehicle,curb);
                const bool aligned=std::abs(std::remainder(GET_ENTITY_HEADING(vehicle)-roadHeading,6.283185307f))<.32f;
                atShoulder=aligned && std::abs(offset.x)<1.6f && ((remaining<=4.f && speed<4.f) || (remaining<=9.f && speed<1.25f));
                if(!atShoulder && !parking && !slow && (offset.y< -1.f || remaining>nearestShoulder+3.f || now-lastProgress>=6500)) {
                    hasShoulder=false;finalApproach=false;nearestShoulder=10000.f;nextShoulderCheck=now;
                    cruise=(std::max)(cruise,5.f);
                    TASK_VEHICLE_DRIVE_WANDER(driver,vehicle,cruise,786603,FALSE);
                } else if(!finalApproach && !atShoulder && remaining<36.f && !settledEarly) {
                    // Re-sample from the current lane before committing to steering.
                    if(offset.x<1.f || offset.x>7.5f || offset.y<10.f) {
                        hasShoulder=shoulder(vehicle,std::clamp(offset.y,16.f,30.f),curb);
                        nearestShoulder=10000.f;nextShoulderCheck=now+500;
                    }
                    if(hasShoulder)approachCurb(driver,vehicle);
                } else if(finalApproach && !parking && !atShoulder && remaining<18.f && speed<10.f &&
                          offset.y>=0 && vh::runtime.exists(park)) {
                    vh::invoke<void>(park,driver,vehicle,curb,roadHeading,1,1.4f,TRUE);
                    parking=true;
                }
                if(settledEarly && aligned && !atShoulder && !correctedCurb && offset.x>1.6f &&
                   !(IS_PED_ON_FOOT(me) && closeTo(me,vehicle,6.f))){
                    correctedCurb=true;
                    if(offset.y<6.f || offset.y>24.f)hasShoulder=shoulder(vehicle,12.f,curb);
                    if(hasShoulder){
                        cruise=4.f;lastProgress=now;crawlSince=0;parking=false;
                        nearestShoulder=10000.f;approachCurb(driver,vehicle);
                    }
                }
            }
            // Never convert a failed shoulder lookup into an emergency stop at road speed.
            const bool officerAtWindow=speed<1.f && IS_PED_ON_FOOT(me) && closeTo(me,vehicle,6.f);
            if(!haltIssued && (atShoulder || officerAtWindow)){
                haltIssued=true;deadline=now+15000;
            }
            if(haltIssued && now>=nextBrake){
                nextBrake=now+1250;
                if(speed>stoppedSpeed)BRING_VEHICLE_TO_HALT(vehicle,std::clamp(speed*1.8f,2.f,35.f),4000,FALSE,FALSE);
                if(speed<1.25f && vh::runtime.exists(handbrake)){vh::invoke<void>(handbrake,vehicle,TRUE);brakeHeld=true;}
            }
            if(!haltIssued || speed>stoppedSpeed)stationarySince=0;
            else if(hasShoulder && std::abs(std::remainder(GET_ENTITY_HEADING(vehicle)-roadHeading,6.283185307f))>=.32f) {
                stationarySince=0;
            } else if(!stationarySince || now-lastSpeedSample>900 || distance(at,stationaryAt)>.18f){
                stationarySince=now;stationaryAt=at;
            }
            lastSpeedSample=now;
            if(stationarySince && now-stationarySince>=settleTime){
                TASK_PAUSE(driver,INT_MAX);
                parked=true; report(L"Vehicle stopped. Approach the driver to run their ID in the MDT.");
                queueUnitEvent(UnitEvent::TrafficStop); // Once per stop: parked never resets while active.
            } else if(now>=deadline) {
                const Retry retry{vehicle,driver,generation,now+60000};
                end();timedOut=retry;
                report(L"The driver did not pull over. Traffic stop ended.");return;
            }
        }
        if(parked && now>=nextBrake) {
            nextBrake=now+1500;
            if(vh::runtime.exists(handbrake)){vh::invoke<void>(handbrake,vehicle,TRUE);brakeHeld=true;}
            if(GET_ENTITY_SPEED(vehicle)>stoppedSpeed)BRING_VEHICLE_TO_HALT(vehicle,2.f,4000,FALSE,FALSE);
        }
        if(!orderedOut.empty() && now>=nextExitCheck) {
            nextExitCheck=now+65;
            const int seats=GET_VEHICLE_MAX_NUMBER_OF_PASSENGERS(vehicle);
            bool allOutside=seats>=0 && seats<=64;
            // Occupants share one seat snapshot per tick during a group exit.
            std::array<Ped,65> occupants{};
            if(allOutside)for(int seat=-1;seat<seats;++seat)
                occupants[seat+1]=GET_PED_IN_VEHICLE_SEAT(vehicle,seat);
            for(size_t i=0;i<orderedOut.size();++i) {
                const auto ped=orderedOut[i];
                if(!exists(ped) || underOrder(ped) || IS_PED_CUFFED(ped) || IS_PED_DEAD_OR_DYING(ped,FALSE)) continue;
                if(seats<0 || seats>64) continue;
                auto waiting=std::find(waitingOutside.begin(),waitingOutside.end(),ped);
                const auto endSeats=occupants.begin()+seats+1;
                const bool seated=std::find(occupants.begin(),endSeats,ped)!=endSeats;
                const bool entering=!seated && vh::runtime.exists(enteringCar) &&
                    vh::invoke<Vehicle>(enteringCar,ped,FALSE)==vehicle;
                if(seated || (!IS_PED_ON_FOOT(ped) && !entering)) {
                    allOutside=false;
                    // The seat/enter flags overlap while a ped opens the door. Clearing
                    // tasks in this phase interrupts the exit and restores ambient driving.
                    if(seated && now>=exitRetry[i] && !retriedExit[i]) {
                        if(waiting!=waitingOutside.end())waitingOutside.erase(waiting);
                        TASK_LEAVE_VEHICLE(ped,vehicle,0,{},0,0);
                        retriedExit[i]=true;
                        exitRetry[i]=now+6000;
                    }
                    continue;
                }
                if(waiting==waitingOutside.end() || (entering && now>=exitRetry[i])) {
                    if(entering)CLEAR_PED_TASKS(ped,TRUE,FALSE);
                    if(vh::runtime.exists(0x9572274444721730ull))vh::invoke<void>(0x9572274444721730ull,ped);
                    vh::invoke<void>(blockAmbientEvents,ped,TRUE);
                    vh::invoke<void>(standStill,ped,INT_MAX);
                    FlightDrive::keep(ped,true);
                    if(waiting==waitingOutside.end()) waitingOutside.push_back(ped);
                    exitRetry[i]=now+500;
                    if(ped==driver)lockAfterExit();
                }
            }
            if(allOutside && !waitingOutside.empty())lockAfterExit();
        }
        contact=parked && GET_ENTITY_SPEED(vehicle)<=stoppedSpeed && closeTo(me,driver,6.f)?driver:Ped{};
    }
    bool canInspectVehicle(Ped me,float range=6.f) const {
        return parked && !pursuit && exists(vehicle) && IS_PED_ON_FOOT(me) && closeTo(me,vehicle,range) &&
            GET_ENTITY_SPEED(vehicle)<=stoppedSpeed;
    }
    static std::wstring searchCar(Vehicle item) {
        // Stable roleplay contents for this vehicle, independent of an occupant's actual equipment.
        static constexpr const wchar_t* contents[]{L"Registration and insurance papers.",L"Groceries and a receipt.",
            L"Empty cabin and trunk.",L"A sealed parcel with a torn shipping label.",L"Loose cash and a counterfeit parking permit."};
        const size_t entry=static_cast<size_t>((item.a^(item.b>>17))%std::size(contents));
        std::wstring finding=std::wstring(L"Vehicle search: ")+contents[entry];
        constexpr uint64_t isStolen=0x14E9193CDDCCA2CFull;
        if(vh::runtime.exists(isStolen) && vh::invoke<bool>(isStolen,item)) finding+=L" Vehicle is flagged stolen.";
        return finding;
    }
    std::wstring inspect(Action action,Ped me) {

        if(!parked || pursuit || !exists(vehicle)) return L"Wait for an active traffic stop to park.";
        if(!canInspectVehicle(me))
            return L"Stand beside the stopped vehicle.";
        if(action==Action::SearchVehicle)return searchCar(vehicle);
        const int count=GET_VEHICLE_MAX_NUMBER_OF_PASSENGERS(vehicle);
        if(count<0 || count>64) return L"Seat layout unavailable.";
        std::vector<Ped> people;
        for(int seat=-1;seat<count;++seat) {
            const auto ped=GET_PED_IN_VEHICLE_SEAT(vehicle,seat);
            if(!exists(ped) || IS_PED_A_PLAYER(ped) || !IS_PED_HUMAN(ped) || IS_ENTITY_DEAD(ped)) continue;
            if(action==Action::DriverOut && (seat!=-1 || ped!=driver)) continue;
            if(action==Action::PassengersOut && seat<0) continue;
            people.push_back(ped);
        }
        if(action==Action::SearchOccupants) {
            for(auto ped:orderedOut) if(exists(ped) && !IS_ENTITY_DEAD(ped) && closeTo(me,ped,6.f) &&
                std::find(people.begin(),people.end(),ped)==people.end()) people.push_back(ped);
            if(people.empty()) return L"No occupants in reach.";
            std::wstring found;
            for(const auto& item:kit) for(auto ped:people) if(HAS_PED_GOT_WEAPON(ped,static_cast<unsigned>(item.key),0,FALSE)) {
                if(!found.empty()) found+=L", ";
                found+=item.label; break;
            }
            return L"Searched "+std::to_wstring(people.size())+L" occupant(s). "+(found.empty()?L"No listed weapons.":found);
        }
        unsigned issued=0;
        for(auto ped:people) {
            if(IS_ENTITY_A_MISSION_ENTITY(ped) || underOrder(ped) || IS_PED_CUFFED(ped)) continue;
            const auto previous=std::find(orderedOut.begin(),orderedOut.end(),ped);
            if(previous!=orderedOut.end()){
                const auto i=static_cast<size_t>(previous-orderedOut.begin());
                if(!retriedExit[i] || GetTickCount64()<exitRetry[i])continue;
                retriedExit[i]=false; exitRetry[i]=GetTickCount64()+6000;
            } else {
                orderedOut.push_back(ped); exitRetry.push_back(GetTickCount64()+6000);retriedExit.push_back(false);
            }
            unlockAfterExit();
            vh::invoke<void>(blockAmbientEvents,ped,TRUE);
            // Clear the old pause while still seated. Do not keep a completed exit
            // as the ambient driver's permanent task.
            FlightDrive::keep(ped,false);
            CLEAR_PED_TASKS(ped,TRUE,FALSE);
            TASK_LEAVE_VEHICLE(ped,vehicle,0,{},0,0);
            ++issued;
            if(ped==driver) driverOrderedOut=true;
        }
        return issued?L"Exit order issued.":L"No eligible occupant awaiting this order.";
    }
};
