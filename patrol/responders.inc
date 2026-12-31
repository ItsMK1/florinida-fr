bool stationKitMatches(Vehicle car,uint64_t model,const ::fleet::Trim& trim);
// Dispatch our own crews. The title's law-dispatch response is tied to a crime
// and a law target. It does not provide four independently dismissible units.
struct Responders {
    struct Spec { Action action; const wchar_t* name; const char* marker; uint64_t model,crew; };
    // Kerosene data/vehicles.txt and data/peds.txt, MurmurHash3 x64 model keys.
    static constexpr Spec types[]{
        {Action::RequestGround,L"Patrol backup","Patrol backup",0,::fleet::keyLentoOfficer}, // Per-request patrolKit
        {Action::RequestAir,L"Air support","Police Maverick",0x58fc7079f9a30abaull,0xe101f0c412d99452ull},
        {Action::RequestEMS,L"EMS","Ambulance",0x3b0670bea7102573ull,0x903978ed51a7b94aull},
        {Action::RequestFire,L"Fire crew","Fire engine",0x9f174535f0776a5bull,0xa2102bf0222cbd53ull}
    };
    // Patrol backup comes from the player's own department.
    static uint64_t crewOf(const Spec& s){return s.action==Action::RequestGround?agency::current().male:s.crew;}
    static const char* icon(Action a){
        return a==Action::RequestAir?"blip_heli":a==Action::RequestEMS?"blip_plus":a==Action::RequestFire?"blip_attention":"blip_law";
    }
    static std::string unitName(const ::fleet::Trim* car){
        if(car->agency){std::string name;for(const wchar_t* c=car->label;*c;++c)name+=static_cast<char>(*c);return name;}
        return car==&::fleet::montagne?"Montagne":car==&::fleet::marked[0]?"Lowline":car==&::fleet::hamlet[0]?"Hamlet Stanier":"Hamlet Granger";
    }
    static constexpr uint64_t wakePhysics=0x0F1DF8CF8EFCEE52ull,aggression=0x35EFB1C358CE09F7ull;
    static constexpr Vector3 airOffset{0,-22.f,60.f,0}; // Test 7: a unit flying 48 m up was lost after a minute
    static constexpr uint64_t chase=0xC72F525F537C4E24ull,engine=0x3465D18749B305EBull,
        followVehicle=0xF9D91C4903ABA560ull,groundChase=0xFC9C4CACC3F7571Cull,
        chaseGap=0x5341B1229C649BD0ull,
        approach=0x14F2E77D95F8EDBAull,health=0x158C3F087DC97878ull,maxHealth=0x92E8F3C3EA28A89Full,
        heal=0x742054EA53D89812ull,revive=0x773266317275327Cull,
        fires=0x0519E1F7069E8439ull,extinguish=0x42BDE8F724C70DB8ull,
        occupiedAt=0xBC7CEFEA7DA35C12ull,headingFromVector=0x06D8E39DC72ADFD0ull,onRoad=0x03AC94F6EDA40B54ull;
    enum class Phase { EnRoute, Parking, Working, Boarding, Departing };
    // Independent clinical state and approach timers for each medic. The
    // ambulance, patient queue and departure remain a single unit.
    struct Assignment {
        Ped crew{},focus{};
        Vector3 scene{};
        unsigned shiftId=0,medicalAssignment=0;
        ULONGLONG nextTask=0,lastFootProgress=0,nextApproach=0;
        float bestWalk=10000.f;
        int beforeAid=-1; bool treatedDown=false,recoveryStep=false,recoveryLogged=false;
        ULONGLONG nextRevive=0,assessment=0,recoveryCheck=0;
        ULONGLONG lastAid=0; unsigned minorLosses=0; // last confirmed revive or reset
        ULONGLONG ragdollSince=0,uprightSince=0; int uprightHealth=0; // first of the two upright looks
        Vector3 ragdollPosition{};
        bool recoveryReset=false,aided=false,unavailable=false;
        Vehicle accidentCar{};
        ULONGLONG exitRequested=0;
    };
    // Ground backup against one confirmed active shooter.
    struct Engagement {
        ULONGLONG armBy=0,nextArm=0,nextOrder=0,fireBy=0;
        unsigned orders=0,followUps=0;
        bool queued=false,armed=false,tasked=false,fired=false;
        bool silent=false,retried=false; // no shot 5 s after the order, and the one fresh order for it
    };
    enum class CombatNote : size_t { Authorized,Armed,Ordered,Fired,NoFire,Ended,Shot,Count };
    static constexpr uint64_t pedShooting=0x32F80E5ECB9E97D7ull,pedArmed=0xF5C1568E3496F097ull,
        pedOwnsWeapon=0x770BD74372134FD0ull,selectWeapon=0xAB6883F352096D4Dull,pedInCombat=0x9959D871B7A60E03ull;
    static constexpr unsigned serviceSidearm=0x5875b5dcu;
    struct Unit : Assignment {
        size_t kind=0;
        unsigned patrolNumber=0;
        const ::fleet::Trim* patrolKit=nullptr;
        Vehicle car{};
        Vehicle pursuitCar{};
        Vehicle ahead{}; // the backup car this one follows in a pursuit; empty for the first
        ULONGLONG lineCheck=0,lineAfter=0;
        ULONGLONG movedAt=0; // last real movement in this pursuit; lastProgress is also reset by every order
        bool followingVehicle=false,needsCurb=false;
        PatrolUnitPaint finishPaint{};
        bool triedLayerRepair=false;
        ULONGLONG chaseCheck=0;
        Ped partner{};
        Ped helmetLender{}; // hidden Highway rider whose helmet a motorcycle officer wears
        Marker marker,contactMarker;
        Vector3 curb{};
        ULONGLONG expires=0,nextBrake=0;
        float nearestScene=10000.f,startDistance=0;
        Phase phase=Phase::EnRoute;
        Assignment second{};
        Assignment handedOver{}; // second medic's patient, taken into custody before recovery was confirmed
        Ped supportTarget{};
        ULONGLONG nextSupport=0;
        bool supportFacing=false;
        ULONGLONG checkMarkingsAt=0;
        bool markings=false;unsigned trimRetries=0;ULONGLONG nextTrim=0,nextPartnerExit=0;
        bool driverIsPartner=false,reportedContact=false,visual=false,forecourtRoute=false;
        Vector3 departPoint{},returnPoint{},lastExit{};
        unsigned exitOrders=0;
        ULONGLONG lastSighting=0;
        unsigned stuckOrders=0; // drive orders since the car last got closer
        bool movedUp=false;ULONGLONG nextMoveUp=0;
        ULONGLONG nextDrive=0,lastProgress=0,boardSince=0,nextSirenCheck=0;
        Vector3 hoverAt{};ULONGLONG hoverSince=0;unsigned launches=0; // air unit that has not moved since dispatch
        ULONGLONG nextBoard[2]{};
        std::vector<Ped> additionalPatients;
        float routeBest=10000.f;
        // Keep the on-foot order independent of the vehicle's pursuit and route timers.
        Ped approachTarget{};
        float bestFootGap=0;
        ULONGLONG footProgress=0,footOrderUntil=0;
        unsigned footRetries=0;
        // A detour changes the officer's position before it closes the gap.
        Vector3 footFrom{},footTargetFrom{};
        ULONGLONG footGain=0;
        // The confirmed active shooter this officer may fire at. Set only by engage().
        Ped combatTarget{};
        // Last confirmed shooter. Contained, never walked up to, until they give up.
        Ped threat{};
        ULONGLONG shotAt=0,combatAfter=0;
        // A shooting flag can outlive a surrender. This person needs a shot seen after a short gap.
        Ped endedTarget{};
        ULONGLONG endedAt=0;
        Engagement fight{};
        std::array<ULONGLONG,static_cast<size_t>(CombatNote::Count)> noteAfter{};
        // On foot with nobody to chase: the held person this officer looks after, or their post by the scene.
        SceneWatch watch{};
        Ped minding{};
        // Fire crew only: this crew has read an active fire at its scene.
        bool fireSeen=false;
        // Ground units only. Survives a new curb for the same moving subject.
        ULONGLONG stoppedSince=0;
        enum class FootOrder { Walk, Continue, Blocked };
        FootOrder approachOrder(Ped target,float gap,ULONGLONG now,const Vector3* officerAt=nullptr,const Vector3* targetAt=nullptr){
            const bool tracked=officerAt && targetAt;
            if(target!=approachTarget){
                approachTarget=target;bestFootGap=gap;footProgress=footGain=now;
                footRetries=0;footOrderUntil=0;reportedContact=false;
                if(tracked){footFrom=*officerAt;footTargetFrom=*targetAt;}
            }
            // A subject on the move can hold the gap open indefinitely.
            if(tracked && distance(footTargetFrom,*targetAt)>=3.f){footTargetFrom=*targetAt;footGain=now;}
            if(gap<bestFootGap-.75f){
                bestFootGap=gap;footProgress=footGain=now;footRetries=0;
                if(tracked)footFrom=*officerAt;
            }else if(tracked && now-footGain<45000 && distance(footFrom,*officerAt)>=3.f){
                // Walking around an obstacle. Bounded, so pacing at a closed
                // door still reaches the retries below.
                footFrom=*officerAt;footProgress=now;footRetries=0;
            }
            if(now-footProgress>=6000){
                if(footRetries>=2)return FootOrder::Blocked;
                ++footRetries;footProgress=now;bestFootGap=gap;
            }else if(now<footOrderUntil)return FootOrder::Continue;
            footOrderUntil=now+9000;
            return FootOrder::Walk;
        }
    };
    // First four slots retain their service index. Reuse vacated overflow slots.
    std::deque<Unit> units{std::size(types)};
    // Permit an explicit second request after an unconfirmed recovery without
    // inspecting every healthy pedestrian's skeleton or treating sleepers.
    struct RecentPatient {Ped person;unsigned generation;ULONGLONG until;};
    std::deque<RecentPatient> unconfirmed;
    bool needsCare(Ped p) const {
        if(injured(p))return true;
        for(const auto& recent:unconfirmed)if(p==recent.person && sameShift(recent.generation) &&
           GetTickCount64()<recent.until && exists(p) && !IS_ENTITY_DEAD(p) && Escort::outsideVehicle(p))
            return lyingDown(p);
        return false;
    }
    // Full health alone is not recovery. The marked patient's call stays open while
    // they are down, or until the medic who gave aid confirms them or gives up.
    bool awaitingRecovery(Ped p) const {
        if(downOnGround(p) || lyingDown(p))return true;
        for(const auto& u:units)if(u.car.valid() && u.kind==2 && u.phase==Phase::Working && u.focus==p &&
           !u.aided && !u.unavailable && (u.lastAid || u.uprightHealth || (u.treatedDown && posture(p)!=Posture::Upright)))return true;
        return false;
    }
    bool treating(Ped p) const {
        for(const auto& u:units)if(u.car.valid() && u.kind==2 &&
           u.phase!=Phase::Boarding && u.phase!=Phase::Departing &&
           ((!u.aided && !u.unavailable && u.focus==p) || (u.second.focus.valid() && u.second.focus==p) ||
            std::find(u.additionalPatients.begin(),u.additionalPatients.end(),p)!=u.additionalPatients.end()))return true;
        return false;
    }
    ULONGLONG nextTick=0,nextWatch=0,lastUpdate=0;
    bool watchMissing=false; // a native the fast shot watch needs is absent
    ULONGLONG subjectShot=0,playerShot=0; // last shot seen, for logShots() only
    bool crewMember(Ped p) const {
        if(!p.valid()) return false;
        for(const auto& u:units) if(u.crew==p || u.partner==p)return true;
        return false;
    }

    bool unitCar(Vehicle v) const {return v.valid() && std::any_of(units.begin(),units.end(),[&](const Unit& u){return u.car==v;});}

    static void finish(Unit& u) {
        u.marker.update("",{},"blip_style_mission");
        u.contactMarker.update("",{},"blip_style_objective");
        if(exists(u.partner) && u.partner!=u.crew)vh::invoke<void>(removePed,&u.partner);
        if(exists(u.crew)) vh::invoke<void>(removePed,&u.crew);
        if(exists(u.helmetLender))vh::invoke<void>(removePed,&u.helmetLender);
        if(exists(u.car)) {
            const int seats=GET_VEHICLE_MAX_NUMBER_OF_PASSENGERS(u.car);
            bool occupied=seats<0 || seats>64;
            for(int seat=-1;!occupied && seat<seats;++seat) occupied=!IS_VEHICLE_SEAT_FREE(u.car,seat);
            if(occupied) {
                if(u.kind!=1)signal(u.car,false);
                SET_VEHICLE_AS_NO_LONGER_NEEDED(reinterpret_cast<Any>(&u.car));
            }
            else vh::invoke<void>(0x73B58F071DF56F62ull,&u.car);
        }
        u={};
    }
    static bool clearSpawn(Vector3 point,float radius) {
        return !vh::invoke<bool>(occupiedAt,point,radius,FALSE,TRUE,TRUE,FALSE,FALSE,Entity{},FALSE);
    }
    static bool roadPoint(Vector3 probe,Vector3& road,float& heading,float radius,bool* laneHeading=nullptr) {
        if(laneHeading) *laneHeading=false;
        // A validated vehicle node already identifies a road. The independent point-on-road
        // query can reject the same position at a forecourt entrance or lane boundary.
        if(vh::runtime.exists(0x34DBCCABDC3002B3ull) && PickupUnit::roadAt(probe,road,heading,radius) &&
           std::abs(road.z-probe.z)<=5.f) {
            if(laneHeading) *laneHeading=true;
            return true;
        }
        // The street shoulder query returns an actual world position even on streaming
        // sectors where the closest-node or ground query yields no result.
        alignas(16) Vector3 edge{};
        if(vh::runtime.exists(TrafficStop::roadSide) && vh::invoke<bool>(TrafficStop::roadSide,probe,0,&edge) &&
           gps::validDestination({edge.x,edge.y,edge.z}) && distance(probe,edge)<=radius && std::abs(edge.z-probe.z)<=4.f) {
            road=edge;return true;
        }
        alignas(16) float height[4]{},normal[4]{};
        auto above=probe;above.z+=3.f;
        if(!vh::runtime.exists(onRoad))return false;
        if(vh::runtime.exists(0x9CE61954D5D63565ull) && vh::invoke<bool>(0x9CE61954D5D63565ull,above,height,normal)) {
            if(!(normal[2]>.80f))return false;
        } else if(!gps::collisionFloor({above.x,above.y,above.z},height[0])) return false;
        if(!std::isfinite(height[0]) || std::abs(height[0]-probe.z)>4.f)return false;
        probe.z=height[0];
        if(!vh::invoke<bool>(onRoad,probe,Entity{}))return false;
        road=probe;return true;
    }
    static constexpr Vector3 directions[]{{0,1},{0,-1},{1,0},{-1,0},{.7071f,.7071f},{-.7071f,.7071f},{.7071f,-.7071f},{-.7071f,-.7071f}};
    static Vector3 roadOffset(Vector3 p,Vector3 dir,float metres){p.x+=dir.x*metres;p.y+=dir.y*metres;return p;}
    static bool roadApproach(Ped me,Vector3& curb,Vector3& start,float& heading,bool pickup=false) {
        return roadApproachAt(position(me),curb,start,heading,pickup);
    }
    // Test 15, 17:10:46. The local scene cut-off dropped a moving driver
    // who was still being chased. Use the same live seat for spawn and chase.
    static PursuitLocator groundPursuit(Ped me){
        auto eligible=[&](Ped p){
            return p.valid() && p!=me && exists(p) && !underOrder(p) &&
                   !hasCustodyRestraint(p) && !IS_PED_DEAD_OR_DYING(p,FALSE);
        };
        for(const auto& active:{trafficLocator,buffaloLocator}){
            if(active.vehicle.valid() && eligible(active.driver) && exists(active.vehicle) &&
               GET_PED_IN_VEHICLE_SEAT(active.vehicle,-1)==active.driver)return active;
        }
        // The 24/7 wheelman uses FlightDrive without a stolen-car locator.
        if(incidentVehicle.valid() && exists(incidentVehicle)){
            const auto wheelman=GET_PED_IN_VEHICLE_SEAT(incidentVehicle,-1);
            if(isIncidentPed(wheelman) && eligible(wheelman) && taskRunning(wheelman,227))
                return {wheelman,incidentVehicle,0};
        }
        return {};
    }
    static Ped backupSubject(Ped me) {
        if(!exists(me))return {};
        const auto driver=groundPursuit(me).driver;
        if(driver.valid())return driver;
        const auto officerAt=position(me);
        for(auto subject:withIncidentPeds(activeRunner(),trafficStop.driver,suspect)){
            if(!subject.valid() || subject==me || !exists(subject) || IS_PED_DEAD_OR_DYING(subject,FALSE) ||
               hasCustodyRestraint(subject))continue;
            const auto at=position(subject);
            if(distance(at,officerAt)<=150.f && std::abs(at.z-officerAt.z)<=10.f)return subject;
        }
        return {};
    }
    static bool roadApproachAt(Vector3 here,Vector3& curb,Vector3& start,float& heading,bool pickup=false,const Vector3* officerAt=nullptr) {
        if(!roadPoint(here,curb,heading,pickup?10.f:42.f)) {
            float nearest=pickup?28.f:45.f;
            bool found=false;
            for(float metres:{14.f,28.f,40.f}) for(auto dir:directions) {
                Vector3 candidate{};float course=0.f;
                if(!roadPoint(roadOffset(here,dir,metres),candidate,course,15.f)) continue;
                const auto r=distance(here,candidate);
                if(r<nearest){nearest=r;curb=candidate;found=true;}
            }
            if(!found) return false;
        }
        return roadStart(here,curb,start,heading,false,pickup,officerAt);
    }
    static bool roadStart(Vector3 here,Vector3 curb,Vector3& start,float& heading,bool outOfView=false,bool pickup=false,const Vector3* officerAt=nullptr) {
        float bestScore=1000.f;
        for(float metres:{30.f,45.f,70.f,95.f}) for(auto dir:directions) {
            if((!pickup && metres<45.f) || (pickup && metres>70.f))continue;
            Vector3 candidate{};float lane=0;bool directional=false;
            if(!roadPoint(roadOffset(curb,dir,metres),candidate,lane,26.f,&directional))continue;
            const float dx=curb.x-candidate.x,dy=curb.y-candidate.y,r=std::hypot(dx,dy);
            const float separation=outOfView?40.f:20.f;
            if(officerAt && (distance(*officerAt,candidate)<20.f || distance(here,candidate)>120.f))continue;
            if(outOfView && vh::invoke<bool>(0x05D67639D16BE4A0ull,candidate,6.f))continue;
            if(r<separation || std::abs(candidate.z-curb.z)>3.f+.12f*r || distance(here,candidate)<separation ||
               !clearSpawn(candidate,6.f)) continue;
            const float toward=vh::invoke<float>(headingFromVector,dx,dy);
            if(!std::isfinite(toward))continue;
            const float laneError=directional?std::abs(std::remainder(lane-toward,6.283185307f))*57.2957795f:85.f;
            const float fromOfficer=distance(here,candidate);
            if(pickup && (fromOfficer>70.f || r>70.f || laneError>120.f))continue;
            float score=pickup?fromOfficer+.45f*r+.25f*laneError:laneError+.05f*r;
            if(officerAt){
                // Prefer a lane on the subject's side of the officer, even if
                // the opposite lane has a slightly better initial heading.
                score+=.5f*fromOfficer;
                if(distance(*officerAt,candidate)<fromOfficer)score+=200.f;
            }
            if(score<bestScore){bestScore=score;start=candidate;heading=directional?lane:toward;}
        }
        return bestScore<1000.f;
    }
    // Last resort for a unit that cannot get through: once per assignment, it is set down on a clear lane nearer the
    // scene. Only while the player can see neither the vehicle nor that lane, and is not close to either.
    static constexpr uint64_t placeCar=0x53E25C7ADC65CCAEull,faceCar=0xBA3B9AE430D463F9ull,sphereVisible=0x05D67639D16BE4A0ull;
    static constexpr float unseenRange=35.f;
    static bool canMoveUp(Vehicle vehicle,Ped me){
        return vh::runtime.exists(placeCar) && vh::runtime.exists(faceCar) && vh::runtime.exists(sphereVisible) &&
            exists(vehicle) && !closeTo(me,vehicle,unseenRange) && !vh::invoke<bool>(sphereVisible,position(vehicle),6.f);
    }
    static void setDown(Vehicle vehicle,Vector3 lane,float heading){
        // The lane point is on the road surface. Keep the vehicle's own ride height above it.
        const auto here=position(vehicle);float floor=0;
        lane.z+=gps::collisionFloor({here.x,here.y,here.z+1.f},floor)?std::clamp(here.z-floor,.35f,1.8f):1.f;
        vh::invoke<void>(placeCar,vehicle,lane,TRUE,TRUE,FALSE,0.f);
        vh::invoke<void>(faceCar,vehicle,heading);
    }
    bool moveUp(Unit& u,const Spec& s,Ped me,ULONGLONG now){
        const auto here=position(u.car);
        Vector3 lane{};float heading=0;
        if(!canMoveUp(u.car,me) || !roadStart(u.scene,u.curb,lane,heading,true) || distance(lane,position(me))<unseenRange ||
           distance(lane,here)<15.f || distance(lane,u.curb)>distance(here,u.curb)-15.f || passengerAboard(u))return false;
        if(GET_ENTITY_SPEED(u.car)>1.f){BRING_VEHICLE_TO_HALT(u.car,4.f,3000,FALSE,FALSE);return true;}
        setDown(u.car,lane,heading);
        if(vh::runtime.exists(0x0225E7D183F9CCF4ull))vh::invoke<void>(0x0225E7D183F9CCF4ull,u.car);
        u.movedUp=true;u.expires=(std::max)(u.expires,now+60000);
        u.startDistance=u.nearestScene=distance(lane,u.scene);u.routeBest=10000.f;u.lastProgress=0;u.stoppedSince=now;
        TASK_VEHICLE_DRIVE_TO_COORD(u.crew,u.car,u.curb,14.f,0,GET_ENTITY_MODEL(u.car),786468,6.f,0.f);
        u.nextDrive=now+8000;logRoute(u,s,"stuck out of sight / moved to a clear lane",now);
        return true;
    }
    static bool patrolRoad(Ped me,Unit& u,Vector3& start,float& heading){
        const auto officerAt=position(me);
        const auto subject=backupSubject(me);
        u.scene=subject.valid()?position(subject):officerAt;
        if(!gps::validDestination({u.scene.x,u.scene.y,u.scene.z}) ||
           !roadApproachAt(u.scene,u.curb,start,heading,false,subject.valid()?&officerAt:nullptr))return false;
        fleetSample(subject.valid()?"Backup / spawn road search anchored at suspect":
                                    "Backup / no valid suspect / anchored at officer");
        char sample[150];
        sprintf_s(sample,"Backup / start to anchor %.1f m / start to officer %.1f m / anchor to officer %.1f m",
                  distance(start,u.scene),distance(start,officerAt),distance(u.scene,officerAt));
        fleetSample(sample);
        return true;
    }
    static bool ambulanceApproach(Ped me,Vector3 patient,Vector3& curb,Vector3& start,float& heading){
        // Anchor the drop-off at the casualty. A nearby officer can be across
        // a divided road or around the corner from the actual patient.
        const auto officerPoint=position(me);
        float nearest=45.f;
        bool found=false;
        auto consider=[&](Vector3 probe,float radius){
            Vector3 node{};float course=0;
            if(!roadPoint(probe,node,course,radius))return;
            const float metres=distance(patient,node);
            if(!(metres>=5.f && metres<nearest) || distance(officerPoint,node)<4.f ||
               std::abs(node.z-patient.z)>4.f || !clearSpawn(node,3.5f))return;
            nearest=metres;curb=node;found=true;
        };
        consider(patient,45.f);
        for(float radius:{7.f,16.f,30.f,40.f}){
            if(found && nearest<=radius-8.f)break;
            for(auto dir:directions)consider(roadOffset(patient,dir,radius),8.f);
        }
        return found && roadStart(officerPoint,curb,start,heading);
    }
    static bool ambulanceParking(Ped me,Vector3 patient,Vector3& result,float& heading) {
        // The forecourt patient and the spot five metres east were surveyed on foot.
        // Their elevation seeds ground probes; they are never ambulance spawn points.
        const auto officerPoint=position(me);
        constexpr Vector3 surveyed{-2138.640f,-5226.410f,4.10f};
        auto surface=[&](Vector3& p){
            auto above=p;above.z+=3.f;alignas(16) float height[4]{},normal[4]{};
            if(vh::runtime.exists(0x9CE61954D5D63565ull) && vh::invoke<bool>(0x9CE61954D5D63565ull,above,height,normal)){
                if(!(normal[2]>.82f))return false;
            }else if(!gps::collisionFloor({above.x,above.y,above.z},height[0]))return false;
            if(!std::isfinite(height[0]) || std::abs(height[0]-surveyed.z)>3.2f)return false;
            p.z=height[0];return true;
        };
        auto clear=[&](Vector3 p,Vector3 axis,bool shoulder){
            const float d=distance(patient,p);
            if(d<12.f || d>45.f || distance(officerPoint,p)<9.f || !gps::validDestination({p.x,p.y,p.z}) ||
               std::abs(p.z-surveyed.z)>3.2f || GET_INTERIOR_AT_COORDS(p))return false;
            if(!shoulder && vh::runtime.exists(onRoad) && vh::invoke<bool>(onRoad,p,Entity{}))return false;
            // Three overlapping body volumes check the full length without including the pavement
            // and canopy in a single 9 m sphere. Vehicle/ped clearance is checked independently.
            if(!clearSpawn(p,5.f))return false;
            for(float longitudinal:{-2.f,0.f,2.f}){
                auto body=roadOffset(p,axis,longitudinal);body.z+=1.65f;
                if(vh::invoke<bool>(occupiedAt,body,1.25f,FALSE,TRUE,TRUE,TRUE,FALSE,Entity{},FALSE))return false;
            }
            heading=vh::invoke<float>(headingFromVector,axis.x,axis.y);
            if(!std::isfinite(heading))return false;
            p.z+=.35f;result=p;return true;
        };
        constexpr Vector3 axis{.352f,-.936f,0};  // Surveyed direction of Route 1 traffic.
        for(float r:{13.f,18.f,25.f,32.f,40.f})for(auto dir:directions){
            auto p=roadOffset(surveyed,dir,r);
            if(surface(p) && clear(p,axis,false))return true;
        }
        // A road edge can still resolve when the collision probe fails. Never use a traffic lane
        // as the parking position. Validate the edge and the complete body clearance separately.
        if(vh::runtime.exists(TrafficStop::roadSide)){
            for(float r:{18.f,30.f,42.f})for(auto dir:directions){
                auto probe=roadOffset(surveyed,dir,r);alignas(16) Vector3 edge{};
                if(!vh::invoke<bool>(TrafficStop::roadSide,probe,0,&edge) || distance(edge,probe)>18.f)continue;
                if(clear(edge,axis,true))return true;
            }
        }
        return false;
    }
    static bool routeToForecourt(Ped me,Vector3 patient,Vector3& curb,Vector3& start,float& heading){
        // Two actual Route 1 traffic observations establish the road offset and axis.
        // Re-resolve a drop-off and an upstream spawn against the currently streamed road.
        constexpr Vector3 observed{-2109.913f,-5191.787f,5.726f},axis{.352f,-.936f,0.f};
        const float project=(patient.x-observed.x)*axis.x+(patient.y-observed.y)*axis.y;
        const auto nearest=roadOffset(observed,axis,project);
        auto lanePoint=[&](Vector3 probe,Vector3& lane,float& course,bool& directional){
            if(!roadPoint(probe,lane,course,15.f,&directional))return false;
            // A shoulder may be suitable parking but doesn't establish a driveable lane.
            return directional || (vh::runtime.exists(onRoad) && vh::invoke<bool>(onRoad,lane,Entity{}));
        };
        for(float lateral:{0.f,-3.6f,3.6f})for(float side:{1.f,-1.f}){
            const Vector3 axisIn{side*axis.x,side*axis.y,0.f};
            const auto drop=roadOffset(nearest,{-axis.y,axis.x,0.f},lateral);
            Vector3 dest{};float dropCourse=0;bool dropDirectional=false;
            if(!lanePoint(drop,dest,dropCourse,dropDirectional) || distance(patient,dest)>63.f ||
               std::abs(dest.z-patient.z)>5.f || !clearSpawn(dest,3.f))continue;
            for(float upstream:{60.f,85.f,45.f}){
                auto probe=roadOffset(drop,axisIn,-upstream);
                Vector3 from{};float lane=0;bool directional=false;
                if(!lanePoint(probe,from,lane,directional) || !clearSpawn(from,6.f) ||
                   distance(from,position(me))<30.f || distance(patient,from)<distance(patient,dest)+12.f ||
                   distance(from,dest)<35.f || std::abs(from.z-dest.z)>5.f)continue;
                if((!directional || !dropDirectional) && (lateral!=0.f || side<0.f))continue;
                const float toward=vh::invoke<float>(headingFromVector,dest.x-from.x,dest.y-from.y);
                if(!std::isfinite(toward) || (directional && std::abs(std::remainder(lane-toward,6.283185307f))>1.08f) ||
                   (dropDirectional && std::abs(std::remainder(dropCourse-toward,6.283185307f))>1.25f))continue;
                start=from;curb=dest;heading=directional?lane:toward;return true;
            }
        }
        return false;
    }
    static bool hasInterfaces(Action action) {
        for(auto id:{0x066C9A3A33F10EBFull,0x73B58F071DF56F62ull,0xEA19D1F9563AA0E3ull,0x355B131B1FAD3E4Eull,
                     0xBE729DC69D64058Bull,0xD1F0E9882BD42914ull,0x61E3F9C208A4F29Dull,0x8F49AC9944BF22DDull})
            if(!vh::runtime.exists(id)) return false;
        if(!vh::runtime.exists(occupiedAt)) return false;
        if(action==Action::RequestAir) return vh::runtime.exists(chase) && vh::runtime.exists(engine);
        if(!vh::runtime.exists(approach) || !vh::runtime.exists(headingFromVector) ||
           !vh::runtime.exists(0x9A6288581D5D55D0ull)) return false;
        if(action==Action::RequestEMS)
            return vh::runtime.exists(health) && vh::runtime.exists(maxHealth) && vh::runtime.exists(heal);
        if(action==Action::RequestFire) return vh::runtime.exists(fires) && vh::runtime.exists(extinguish);
        return true;
    }
    static bool twoPerson(Action a){return a==Action::RequestEMS || a==Action::RequestFire;}
    static bool showCrew(Ped p){
        if(!exists(p) || IS_ENTITY_DEAD(p))return false;
        if(vh::runtime.exists(0x37B27ED0E86B4B03ull))vh::invoke<void>(0x37B27ED0E86B4B03ull,p,TRUE);
        if(vh::runtime.exists(0xB88626548BB4610Bull))vh::invoke<void>(0xB88626548BB4610Bull,p);
        if(!vh::runtime.exists(0x805BFB3500369134ull))return true;
        for(int frame=0;frame<20 && exists(p);++frame){if(vh::invoke<bool>(0x805BFB3500369134ull,p))return true;vh::runtime.wait(0);}
        return false;
    }
    // All three trainer bases (25A217E7, F8C7DE61, B6213FB3) use the same
    // Siren SFX part. The light module alone does not establish siren audio.
    static constexpr unsigned sirenSlot=0x6bb95519u,stationSiren=0xe98f6ca0u;
    // Global-vehicle-parts.csv, "radio playback style": the part every police version carries. Without it the car plays music.
    static constexpr unsigned radioSlot=0x6e24e5b7u,stationRadio=0x4fd248b1u;
    // Police Maverick identification. The model was always right (read back at spawn), but
    // polmav has eleven factory versions and the game picks one: Vehicle-options.csv gives 0, 1 and 5-7 no police
    // decal, 3 a decal shared with the APC and Rhino, and 2, 4, 9 and 10 decal 196EFD32. Livery-options.csv ties that
    // decal to 83D1D892, the tag of the Vice-Dale Montagne (95751F71) and the Police Riot. C93C64B8, used before
    // 0.7, shares its tag only with the Dodo. No Key Lento helicopter decal exists in either table.
    static constexpr unsigned airDecal=0x196efd32u,airLight=0x4b4b5159u,airLightSlot=0xa3f3538au;
    static constexpr unsigned airPresets[]{0xeec56aebu,0x78e2871eu,0xfe2fbd2cu,0x6c9538c4u,0x3f2f2c27u,
        0x1c273a58u,0x54ae2b65u,0x22dbc7c1u,0x91367d67u,0x5582ebc7u}; // Kerosene vehicle_parts.txt, K|polmav
    static inline unsigned airPreset=0; // the one that gave airDecal this session
    static bool airMarked(Vehicle car){return exists(car) && fittedSlot(car,liverySlot)==airDecal;}
    // Before the crew boards, with the aircraft held in place. Bounded: about 100 frames the first time, then one preset.
    static bool fitAir(Vehicle car,uint64_t model,unsigned generation,bool (*ready)(Vehicle)){
        if(!vh::runtime.exists(getPart) || !vh::runtime.exists(installPart)){fleetSample("Air support / livery read unavailable");return true;}
        const auto ours=[&]{return sameShift(generation) && exists(car) && vh::invoke<uint64_t>(modelOf,car)==model;};
        const auto settle=[&](int frames){
            for(int i=0;i<frames && ours();++i){if(ready(car) && airMarked(car))return true;vh::runtime.wait(0);}
            return ours() && airMarked(car);
        };
        for(int i=0;i<30 && ours() && !ready(car);++i)vh::runtime.wait(0);
        if(!ours())return false;
        const unsigned spawned=fittedSlot(car,liverySlot);
        const char* how="as spawned";
        bool marked=settle(2);
        if(!marked && vh::runtime.exists(applyFactoryPreset)){
            how="factory version";
            const auto attempt=[&](unsigned preset){
                if(!ours())return false;
                vh::invoke<void>(applyFactoryPreset,car,uint64_t(preset));
                return settle(8);
            };
            marked=airPreset && attempt(airPreset);
            for(size_t i=0;!marked && i<std::size(airPresets) && ours();++i)
                if(airPresets[i]!=airPreset && attempt(airPresets[i])){marked=true;airPreset=airPresets[i];}
        }
        if(!marked && ours()){how="decal alone";vh::invoke<void>(installPart,car,airDecal,FALSE);marked=settle(8);}
        if(marked && ours() && fittedSlot(car,airLightSlot)!=airLight)vh::invoke<void>(installPart,car,airLight,FALSE);
        char line[176];
        sprintf_s(line,"Air support / Police Maverick 58FC7079F9A30ABA / spawned livery %08X / now %08X / %s %s / preset %08X / searchlight %08X",
            spawned,ours()?fittedSlot(car,liverySlot):0u,marked?"police markings by":"markings unconfirmed after",how,airPreset,ours()?fittedSlot(car,airLightSlot):0u);
        fleetSample(line);
        return marked;
    }
    // backup sedans look silver beside the white SUV although primary and specular read the
    // same. Those are two of the paint slots. Global-vehicle-parts.csv also has a finish, spec level, wear and dirt, and
    // the game rolls them per car. Take them from the station car the officer was issued, as it was issued. The colour
    // layers are only logged. Nothing is guessed: no station car seen this session, no change.
    struct Surface {unsigned slot;const char* name;bool match;};
    static constexpr Surface surfaces[]{{0xc22b0bd3u,"finish",true},{0xf634926du,"spec",true},{0x75939b79u,"wear",true},
        {0xfde34ad2u,"body wear",true},{0x18824e6bu,"dirt",true},{0x96853611u,"second",false},{0x5a3d8325u,"third",false},
        {0x1b060a0cu,"type",false},{0x45080836u,"factory",false}};
    static inline std::array<unsigned,std::size(surfaces)> stationSurface{};
    static inline bool stationSeen=false;
    static unsigned surfaceOf(Vehicle car,size_t i){const auto item=fittedSlot(car,surfaces[i].slot);return item==surfaces[i].slot?0:item;}
    static void logSurface(const char* who,Vehicle car,unsigned changed){
        std::string line=std::string("Backup / surface / ")+who;
        char part[40];
        for(size_t i=0;i<std::size(surfaces);++i){sprintf_s(part," / %s %08X",surfaces[i].name,surfaceOf(car,i));line+=part;}
        sprintf_s(part," / changed %02X",changed);line+=part;
        fleetSample(line.c_str());
    }
    // The officer's own station car, before the first backup of the session is matched to it.
    static void noteStationSurface(){
        if(stationSeen || !exists(lastFleetCar) || !vh::runtime.exists(getPart) || !::fleet::trim(vh::invoke<uint64_t>(modelOf,lastFleetCar)) ||
           installedPaint(lastFleetCar)!=::fleet::stationPaint || !::fleet::hasAppearance(lastFleetCar))return;
        for(size_t i=0;i<std::size(surfaces);++i)stationSurface[i]=surfaceOf(lastFleetCar,i);
        stationSeen=true;
        logSurface("officer's station car",lastFleetCar,0);
    }
    static void matchSurface(Vehicle car,const char* who,const ::fleet::Trim& trim){
        noteStationSurface();
        if(!stationSeen){
            static unsigned told=0;
            if(std::exchange(told,shift)!=shift)fleetSample("Backup / surface / no station car to match this shift");
        }
        if(!stationSeen || !vh::runtime.exists(itemSlot) || !vh::runtime.exists(installPart) || installedPaint(car)!=::fleet::stationPaint)return;
        unsigned changed=0;
        for(size_t i=0;i<std::size(surfaces);++i){
            // A finish of the car's own recipe stays.
            if(!surfaces[i].match || std::any_of(trim.base.begin(),trim.base.end(),[&](const auto& own){return own.first==surfaces[i].slot;}))continue;
            const unsigned want=stationSurface[i],has=surfaceOf(car,i);
            if(want==has)continue;
            if(want){
                if(vh::invoke<unsigned>(itemSlot,want)!=surfaces[i].slot)continue;
                vh::invoke<void>(installPart,car,want,FALSE);
            }else if(vh::runtime.exists(removePart) && vh::invoke<unsigned>(itemSlot,has)==surfaces[i].slot)
                vh::invoke<void>(removePart,car,has);
            else continue;
            changed|=1u<<i;
        }
        // The colour must survive it. A car already the same writes and logs nothing.
        if(changed){
            if(installedPaint(car)!=::fleet::stationPaint)applyPrimaryPaint(car,::fleet::stationPaint);
            logSurface(who,car,changed);
        }
    }
    static bool serviceTrim(Vehicle car,Action a,const ::fleet::Trim* patrolKit=nullptr){
        // fitAir() chose the version at spawn. Afterwards only a decal a late preset replaced is put back.
        if(a==Action::RequestAir){
            if(!vh::runtime.exists(getPart) || !vh::runtime.exists(installPart) || airMarked(car))return true;
            vh::invoke<void>(installPart,car,airDecal,FALSE);
            return airMarked(car);
        }
        if(!vh::runtime.exists(getPart) || !vh::runtime.exists(installPart))return false;
        // vehicle variations + livery sticker catalog: texture-bearing items for the actual
        // Ambulance (11 stickers) and Pumper (27 stickers, factory configuration 0).
        auto fit=[&](unsigned slot,unsigned id){
            const auto current=fittedSlot(car,slot);
            if(current==id)return true;
            if(current==slot)return false; // Unknown readback, not an item.
            // Some factory decals occupy the slot even on a visually plain unit.
            // Only remove a confirmed decal on our own spawned responder.
            const bool swap=!patrolKit && slot==liverySlot && current && vh::runtime.exists(removePart) &&
                vh::runtime.exists(itemSlot) && vh::invoke<unsigned>(itemSlot,current)==slot &&
                vh::invoke<unsigned>(itemSlot,id)==slot;
            if(swap)vh::invoke<void>(removePart,car,current);
            vh::invoke<void>(installPart,car,id,FALSE);
            if(fittedSlot(car,slot)==id)return true;
            if(swap && fittedSlot(car,slot)==0)vh::invoke<void>(installPart,car,current,FALSE);
            return false;
        };
        if(a==Action::RequestEMS){
            // 02ac36d3 belongs to chassis d418625e. Only the f2ab3402
            // decal belongs in the ambulance's livery slot 805d8f10.
            constexpr unsigned equipment[][2]={{0x659da09b,0x019debe8},{0xe7a4b1f5,0x2a264b7c},
                {0xf6d94904,0x70635e91},{0x15c4ca9b,0x06498244},{0x32418394,0xeae097db},
                {0x8d48fd33,0xfd0a6811},{0xf7df3bd4,0xbda35db4}};
            bool fitted=true;
            for(const auto& item:equipment)if(!fit(item[0],item[1]))fitted=false;
            return fit(liverySlot,0xf2ab3402u) && fitted;
        }
        if(a==Action::RequestFire)return fit(liverySlot,0xcdd37f04u);
        if(!patrolKit || vh::invoke<uint64_t>(modelOf,car)!=patrolKit->model)return false;
        // A late kit change must never put the sedan's decal on the SUV.
        const bool decal=!patrolKit->livery || fit(liverySlot,::fleet::stationDecal(*patrolKit));
        const bool bar=!patrolKit->bar || fit(roofSlot,patrolKit->bar);
        const bool wheels=!patrolKit->rim || fit(rimSlot,patrolKit->rim);
        const bool lights=fit(::fleet::emergencySlot,patrolKit->lights);
        const bool siren=fit(sirenSlot,patrolKit->siren());
        fit(radioSlot,stationRadio);
        matchSurface(car,"patrol unit",*patrolKit);
        return decal && bar && wheels && lights && siren;
    }
    static bool readyForKit(Vehicle car,const ::fleet::Trim& trim,unsigned generation){
        if(!sameShift(generation) || !exists(car) || vh::invoke<uint64_t>(modelOf,car)!=trim.model)return false;
        const int seats=GET_VEHICLE_MAX_NUMBER_OF_PASSENGERS(car);
        if(seats<0 || seats>64)return false;
        for(int seat=-1;seat<seats;++seat)if(!IS_VEHICLE_SEAT_FREE(car,seat))return false;
        return true;
    }
    // Global-vehicle-parts.csv: dashcam, scanner and searchlight.
    static constexpr std::pair<unsigned,unsigned> stationExtras[]{
        {0x08c08bc7u,0xa20f4fc3u},{0x8a28644cu,0xbae6a806u},{0xa3f3538au,0x454727a6u}};
    // Test 35: all three fresh cars had paint until the whole-kit swap.
    // Preserve the working appearance component. Check the same signatures
    // as stationVehicle, but only ever equip our own newly spawned car.
    static bool fitStationUnit(Vehicle car,const ::fleet::Trim& trim,unsigned generation,bool (*appearanceReady)(Vehicle)){
        if(!vh::runtime.exists(getPart) || !vh::runtime.exists(installPart))return false;
        for(int frame=0;frame<30 && exists(car) && !appearanceReady(car);++frame)vh::runtime.wait(0);
        if(!readyForKit(car,trim,generation) || !appearanceReady(car))return false;
        const auto primary=installedPaint(car);
        if(!trim.bike() && (!primary || primary==primaryPaintSlot)){
            fleetSample("Backup / no original paint / trying factory base");
            return false;
        }
        const auto painted=[&]{return installedPaint(car)==trim.paint() && (!trim.finish->specular || fittedSlot(car,0xace68306u)==trim.finish->specular);};
        if(!painted())applyPrimaryPaint(car,trim.paint(),primary);
        std::vector<std::pair<unsigned,unsigned>> removed;
        for(const auto& [slot,part]:trim.base){
            const auto old=fitBasePart(car,slot,part);
            if(old && part)removed.push_back({slot,old});
        }
        // A fresh Lowline is a random civilian version, and six of its ten have no licence plate.
        if(trim.model==::fleet::marked[0].model)for(const auto& [slot,part]:{std::pair{0xe6190438u,0x00d34c67u},std::pair{0xa239ac32u,0x65bfe5e1u}})
            if(!fittedSlot(car,slot))vh::invoke<void>(installPart,car,part,FALSE);
        serviceTrim(car,Action::RequestGround,&trim);
        // Check the station trim and the title's slot before fitting each.
        if(vh::runtime.exists(itemSlot))for(const auto& [slot,part]:stationExtras){
            if(std::find(trim.parts.begin(),trim.parts.end(),part)!=trim.parts.end() &&
               vh::invoke<unsigned>(itemSlot,part)==slot && fittedSlot(car,slot)!=part)
                vh::invoke<void>(installPart,car,part,FALSE);
        }
        for(int frame=1;frame<=15;++frame){
            vh::runtime.wait(0);
            if(!sameShift(generation) || !exists(car) || vh::invoke<uint64_t>(modelOf,car)!=trim.model)return false;
            if(frame<3 || !appearanceReady(car))continue;
            const bool equipped=stationKitMatches(car,trim.model,trim) &&
                (!trim.livery || fittedSlot(car,liverySlot)==::fleet::stationDecal(trim)) && (!trim.rim || fittedSlot(car,rimSlot)==trim.rim) &&
                fittedSlot(car,::fleet::emergencySlot)==trim.lights && fittedSlot(car,sirenSlot)==trim.siren();
            if(!equipped)continue;
            const bool confirmed=painted();
            if(!confirmed && frame<15)continue;
            // A refused part leaves its slot empty: give back what the car came with. A late one gets until the last frame.
            const auto empty=[&](const auto& was){const auto part=fittedSlot(car,was.first);return !part || part==was.first;};
            if(frame<15 && std::any_of(removed.begin(),removed.end(),empty))continue;
            for(const auto& was:removed)if(empty(was))vh::invoke<void>(installPart,car,was.second,FALSE);
            // A late paint alone is no reason to strip confirmed police hardware.
            char done[128];
            sprintf_s(done,confirmed?"Backup / station equipment and %ls confirmed / base retained":
                                     "Backup / station equipment confirmed / base retained / %ls pending",trim.finish->name);
            fleetSample(done);
            return true;
        }
        char detail[200];
        sprintf_s(detail,"Backup / station equipment unconfirmed / decal %08X / wheels %08X / bar %08X / emergency %08X / siren %08X / trying factory base",
            fittedSlot(car,liverySlot),fittedSlot(car,rimSlot),fittedSlot(car,roofSlot),
            fittedSlot(car,::fleet::emergencySlot),fittedSlot(car,sirenSlot));
        fleetSample(detail);
        return false;
    }
    static bool rollMontagne(){
        static std::mt19937 rng(std::random_device{}());
        return std::bernoulli_distribution(.5)(rng);
    }
    static void checkPatrolFinish(Unit& u,ULONGLONG now,bool (*restore)(Vehicle)=::fleet::restoreStationPaint){
        auto& finish=u.finishPaint;
        if(!finish.nextPaint || now<finish.nextPaint || finish.paint.car!=u.car || !exists(u.car))return;
        // Test 33: 25A217E7 and B6213FB3 removed both paint layers at the
        // base swap. A second ordinary paint preset also left both slots
        // empty. Repair just this case after the seated request has settled.
        if(!u.triedLayerRepair && finish.paint.checkAfter && u.markings && u.patrolKit &&
           vh::invoke<uint64_t>(modelOf,u.car)==u.patrolKit->model &&
           !installedPaint(u.car) && !fittedSlot(u.car,0xace68306u) &&
           fittedSlot(u.car,liverySlot)==::fleet::stationDecal(*u.patrolKit) &&
           fittedSlot(u.car,roofSlot)==u.patrolKit->bar){
            u.triedLayerRepair=true;
            if(restore(u.car)){
                fleetSample("Backup / factory layers requested / primary 07446F7B / specular BE2AB100");
                finish.nextPaint=finish.paint.checkAfter=now+500;
                return;
            }
            fleetSample("Backup / factory layer repair unavailable");
        }
        finish.update(now);
        // No checks remain. Say so, as an unconfirmed livery does.
        if(!finish.nextPaint && !isPatrolWhite(installedPaint(u.car)))
            reportUnit(L"Patrol backup vehicle white could not be confirmed.");
    }
    static void logPatrolKit(const Unit& u,bool dispatched){
        const bool readable=vh::runtime.exists(getPart) && exists(u.car);
        const auto part=[&](unsigned slot){return readable?fittedSlot(u.car,slot):0u;};
        const auto paint=readable?installedPaint(u.car):0u;
        const auto decal=part(liverySlot),rim=part(rimSlot),bar=part(roofSlot);
        const auto lights=part(::fleet::emergencySlot),siren=part(sirenSlot);
        const auto specular=part(0xace68306u);
        const bool verified=u.markings && decal==::fleet::stationDecal(*u.patrolKit) && (!u.patrolKit->rim || rim==u.patrolKit->rim) &&
            (!u.patrolKit->bar || bar==u.patrolKit->bar) && lights==u.patrolKit->lights && siren==u.patrolKit->siren() &&
            paint==u.patrolKit->paint() && (!u.patrolKit->finish->specular || specular==u.patrolKit->finish->specular);
        char detail[210];
        sprintf_s(detail,"Backup / %s%s / paint %08X / decal %08X / wheels %08X / bar %08X / emergency %08X / specular %08X / siren %08X",
            dispatched?"dispatched ":verified?"kit verified / ":"kit unconfirmed / ",
            unitName(u.patrolKit).c_str(),paint,decal,rim,bar,lights,specular,siren);
        fleetSample(detail);
    }
    static bool companion(Unit& u,const Spec& spec,int seat,float heading){
        if(!IS_VEHICLE_SEAT_FREE(u.car,seat))return false;
        const auto spot=GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(u.car,{2.8f,0.f,0.f,0});
        if(!vh::runtime.spawnPed(crewOf(spec),spot,heading,&u.partner) || !exists(u.partner) || u.partner==u.crew ||
           vh::invoke<uint64_t>(modelOf,u.partner)!=crewOf(spec))return false;
        if(vh::runtime.exists(blockAmbientEvents))vh::invoke<void>(blockAmbientEvents,u.partner,TRUE);
        SET_PED_INTO_VEHICLE(u.partner,u.car,seat);
        for(int tick=0;tick<20 && exists(u.partner) && GET_PED_IN_VEHICLE_SEAT(u.car,seat)!=u.partner;++tick)vh::runtime.wait(0);
        return GET_PED_IN_VEHICLE_SEAT(u.car,seat)==u.partner && showCrew(u.partner);
    }
    static Ped activeRunner() {
        for(auto p:withIncidentPeds(trafficStop.driver)){
            if(!exists(p) || underOrder(p) || hasCustodyRestraint(p) || IS_PED_DEAD_OR_DYING(p,FALSE))continue;
            const size_t at=std::find(incidentPeds.begin(),incidentPeds.end(),p)-incidentPeds.begin();
            if(activeScene && at<incidentPeds.size() && activeScene->results[at]==PriorityScene::Result::Escaped)continue; // got away: no longer chased
            if((p==trafficStop.driver && trafficStop.pursuit) || p==buffaloLocator.driver ||
               FootFlight::active(p))return p;
        }
        return {};
    }
    // Held at gunpoint, hands up or in custody. A Fled subject only remains a
    // retry target for the officer and is still loose.
    static bool yielding(Ped p) {
        return (underOrder(p) && !(p==suspect && stage==Custody::Fled)) || taskRunning(p,97);
    }
    static bool firearmOut(Ped p) {
        return vh::runtime.exists(pedArmed) && vh::invoke<bool>(pedArmed,p,4);
    }
    // Why this person may not be fired at, or nullptr. Shots and sight are checked separately.
    static const char* combatOver(Ped crew,Ped p) {
        if(!exists(p) || !(p==suspect || p==trafficStop.driver || isIncidentPed(p)))return "target lost";
        if(IS_PED_DEAD_OR_DYING(p,FALSE) || Escort::downed(p))return "subject down";
        if(hasCustodyRestraint(p) || detained(p) || grappled(p) || taskRunning(p,106))return "subject restrained";
        if(yielding(p))return "subject surrendered or under order";
        if(!closeTo(crew,p,65.f))return "subject out of range";
        return firearmOut(p)?nullptr:"subject disarmed";
    }
    static void combatNote(Unit& u,CombatNote kind,const char* text,ULONGLONG now) {
        auto& next=u.noteAfter[static_cast<size_t>(kind)];
        if(now<next)return;
        next=now+2000;fleetSample(text);
    }
    static void stopCombat(Unit& u,const char* why,ULONGLONG now) {
        if(!u.combatTarget.valid())return;
        if(u.fight.tasked && exists(u.crew))CLEAR_PED_TASKS(u.crew,TRUE,FALSE);
        char summary[128];
        sprintf_s(summary,"Backup / combat ended / %s / orders %u / officer shot seen %d",why,u.fight.orders,int(u.fight.fired));
        combatNote(u,CombatNote::Ended,summary,now);
        u.combatTarget={};u.fight={};u.nextTask=0;
    }
    // Who fired last, whoever was watching. Eight is more than any scene has.
    struct Shot {Ped who{};ULONGLONG at=0;};
    static inline std::array<Shot,8> shots{};
    static void noteShot(Ped p,ULONGLONG now){
        auto* slot=&shots[0];
        for(auto& s:shots){if(s.who==p){slot=&s;break;}if(s.at<slot->at)slot=&s;}
        *slot={p,now};
    }
    static void forgetShot(Ped p){for(auto& s:shots)if(s.who==p)s={};}
    static ULONGLONG shotLately(Ped p,ULONGLONG now){
        for(const auto& s:shots)if(s.who==p && s.at && now-s.at<4000)return s.at;
        return 0;
    }
    // Every tick of a ground officer on foot, and watchFire() between ticks. Only a shot from a tracked suspect with
    // a firearm authorizes combat, heard or seen. A combat flag, flight or a gun in hand never does.
    // True while the engagement owns the officer's tasks.
    static bool engage(Unit& u,Ped me,ULONGLONG now) {
        if(!vh::runtime.exists(pedShooting) || !vh::runtime.exists(pedArmed))return false;
        if(u.combatTarget.valid())
            if(const char* why=combatOver(u.crew,u.combatTarget)){
                u.endedTarget=u.combatTarget;u.endedAt=now;
                stopCombat(u,why,now);
            }
        const auto sees=[&](Ped p){return HAS_ENTITY_CLEAR_LOS_TO_ENTITY(u.crew,p,TRUE,FALSE)!=0;};
        bool inView=u.combatTarget.valid() && sees(u.combatTarget);
        if(now>=u.combatAfter)for(auto p:withIncidentPeds(trafficStop.driver,suspect)){
            if(!exists(p))continue;
            // Test 7: an officer behind a corner did nothing for 46 s while the player was shot at. A shot close by is heard: no view is needed.
            // Giving up, being held or losing the gun clears earlier shots. The shooting flag lingers after that: never a new shot.
            const char* over=combatOver(u.crew,p);
            if(over && closeTo(u.crew,p,65.f))forgetShot(p);
            if(!over && !(p==u.endedTarget && now-u.endedAt<500) && vh::invoke<bool>(pedShooting,p))noteShot(p,now);
            if(!shotLately(p,now))continue;
            // Stay with a shooter in view before turning to another one.
            if(inView && p!=u.combatTarget)continue;
            if(over || (p!=u.combatTarget && u.combatTarget.valid() && !sees(p)))continue;
            if(p!=u.combatTarget){
                if(!IS_PED_ON_FOOT(u.crew) || groundPursuit(me).driver.valid())break;
                stopCombat(u,"another active shooter",now);
                if(u.approachTarget.valid()){CLEAR_PED_TASKS(u.crew,TRUE,FALSE);u.approachTarget={};}
                u.combatTarget=p;inView=true;
                combatNote(u,CombatNote::Authorized,"Backup / active shooter confirmed / combat authorized",now);
            }
            u.threat=p;u.shotAt=shotLately(p,now);
            break;
        }
        if(!u.combatTarget.valid())return false;
        // Covers the weapon draw and the pause between bursts.
        if(now-u.shotAt>=15000){stopCombat(u,"no recent shot",now);return false;}
        u.expires=now+120000;
        if(!IS_PED_ON_FOOT(u.crew))return true;
        auto& fight=u.fight;
        if(fight.tasked && !fight.fired){
            if(vh::invoke<bool>(pedShooting,u.crew)){
                fight.fired=true;combatNote(u,CombatNote::Fired,"Backup / officer shooting confirmed",now);
            }else if(fight.fireBy && now>=fight.fireBy){
                fight.fireBy=0;fight.silent=true;combatNote(u,CombatNote::NoFire,"Backup / no officer shot seen 5 s after the order",now);
            }
        }
        if(!firearmOut(u.crew)){
            fight.armed=false;
            if(!fight.armBy)fight.armBy=now+6000;
            if(vh::runtime.exists(pedOwnsWeapon) && vh::invoke<bool>(pedOwnsWeapon,u.crew,serviceSidearm,0,FALSE)){
                if(now>=fight.nextArm && vh::runtime.exists(selectWeapon)){
                    fight.nextArm=now+1000;
                    vh::invoke<void>(selectWeapon,u.crew,serviceSidearm,TRUE,0,FALSE,FALSE,0);
                }
            }else if(!fight.queued && now>=fight.nextArm){
                fight.queued=gps::queueWeapon(u.crew,serviceSidearm,24);
                fight.nextArm=fight.queued?now:now+1000;
            }
        }
        const bool ready=firearmOut(u.crew);
        if(ready){
            fight.armBy=0;
            if(!fight.armed){fight.armed=true;combatNote(u,CombatNote::Armed,"Backup / officer armed / firearm readback confirmed",now);}
        }else if(now>=fight.armBy){
            u.combatAfter=now+15000;stopCombat(u,"sidearm not confirmed",now);return false;
        }
        // A shooter out of sight stays the game's own business: its combat task moves the officer to where they can see them.
        // Test 7: five orders were each cancelled within a second of lost sight, and the officers just stood there.
        if(!ready)return true;
        const bool idle=fight.tasked && vh::runtime.exists(pedInCombat) &&
            !vh::invoke<bool>(pedInCombat,u.crew,u.combatTarget);
        // The game can report combat while the officer never fires. Allow one fresh order per
        // engagement, only with the shooter in view and seen firing in the last 1.5 s.
        const bool restart=inView && fight.tasked && !idle && fight.silent && !fight.fired && !fight.retried &&
            now>=fight.nextOrder && now-u.shotAt<=1500;
        if(fight.tasked && !idle && !restart){fight.followUps=0;return true;}
        if(now<fight.nextOrder)return true;
        if(idle && ++fight.followUps>2){
            u.combatAfter=now+5000;stopCombat(u,"officer did not engage",now);return false;
        }
        if(restart){
            fight.retried=true;CLEAR_PED_TASKS(u.crew,TRUE,FALSE);
            fleetSample("Backup / in combat without a shot / one fresh order");
        }
        TASK_COMBAT_PED(u.crew,u.combatTarget,0,0,0,0);
        ++fight.orders;
        if(!fight.fireBy && !fight.silent && !fight.fired)fight.fireBy=now+5000;
        fight.tasked=true;fight.nextOrder=now+2000;
        char order[80];
        sprintf_s(order,"Backup / combat order %u issued / confirmed shooter",fight.orders);
        combatNote(u,CombatNote::Ordered,order,now);
        return true;
    }
    // The aircraft is held still while its version is fitted. A player saw it stay frozen in the air: release it again and
    // repeat the order, then give up instead of leaving it there. False once the unit is gone.
    bool launched(Unit& u,Vector3 point,ULONGLONG now){
        if(u.phase!=Phase::EnRoute)return true;
        if(!u.hoverSince || distance(point,u.hoverAt)>5.f){u.hoverAt=point;u.hoverSince=now;return true;}
        if(now-u.hoverSince<4000)return true;
        u.hoverSince=now;
        char line[96];
        sprintf_s(line,"Air support / not moving / release %u of 4 / frozen %d",++u.launches,vh::runtime.exists(frozen)?int(vh::invoke<bool>(frozen,u.car)):-1);
        fleetSample(line);
        if(u.launches>4){finish(u);reportUnit(L"Air support could not launch. Request it again.");return false;}
        if(vh::runtime.exists(freezePosition))vh::invoke<void>(freezePosition,u.car,FALSE);
        if(vh::runtime.exists(wakePhysics))vh::invoke<void>(wakePhysics,u.car);
        vh::invoke<void>(engine,u.car,TRUE,TRUE,FALSE);
        u.nextTask=0;
        return true;
    }
    // Any unit with a clear view of them right now.
    bool sees(Ped p)const{
        for(const auto& u:units){
            if(!exists(u.crew) || !exists(u.car))continue;
            const auto a=types[u.kind].action;
            if(a==Action::RequestAir && u.visual && u.focus==p)return true; // also sees the car they drive
            if((a==Action::RequestAir && closeTo(u.car,p,300.f)) || (a==Action::RequestGround && closeTo(u.crew,p,120.f)))
                if(HAS_ENTITY_CLEAR_LOS_TO_ENTITY(u.crew,p,TRUE,FALSE))return true;
        }
        return false;
    }
    static Ped airTarget(Ped me) {
        const auto runner=activeRunner();
        if(runner.valid())return runner;
        for(auto p:incidentPeds) if(exists(p) && !IS_PED_DEAD_OR_DYING(p,FALSE) && !hasCustodyRestraint(p)) return p;
        return me;
    }
    // Pursuit line: the first car chases the suspect, each other car follows the one in front of it. A car that drops
    // out, falls behind or stands still is skipped, so the next one takes over.
    Vehicle lineAhead(const Unit& u,Vehicle target,ULONGLONG now){
        const auto gap=[&](Vehicle c){return distance(position(c),position(target));};
        const auto inLine=[&](const Unit& o){
            return &o!=&u && types[o.kind].action==Action::RequestGround && o.phase==Phase::EnRoute && o.pursuitCar==target &&
                exists(o.car) && GET_PED_IN_VEHICLE_SEAT(o.car,-1)==o.crew && now-o.movedAt<4000;
        };
        // Following somebody who already follows us, directly or through others, would leave nobody in front.
        const auto behindUs=[&](const Unit& o){
            Vehicle next=o.ahead;
            for(size_t step=0;next.valid() && step<units.size();++step){
                if(next==u.car)return true;
                Vehicle after{};
                for(const auto& other:units)if(other.car==next){after=other.ahead;break;}
                next=after;
            }
            return false;
        };
        const float mine=gap(u.car);
        Vehicle best{},kept{};float closest=-1.f,keptGap=0;
        for(const auto& o:units){
            if(!inLine(o) || behindUs(o))continue;
            const float its=gap(o.car);
            if(o.car==u.ahead && its<mine+15.f){kept=o.car;keptGap=its;}
            if(its<mine-8.f && its>closest){best=o.car;closest=its;}
        }
        // No swapping back and forth: only a car that is clearly in between replaces the one we follow.
        return kept.valid() && !(closest>keptGap+8.f)?kept:best;
    }
    bool pursueDriver(Unit& u,Ped me,ULONGLONG now) {
        const bool native=vh::runtime.exists(groundChase);
        if(!native && !vh::runtime.exists(followVehicle))return false;
        const auto pursuit=groundPursuit(me);
        if(pursuit.vehicle.valid() && pursuit.vehicle!=u.car) {
            const auto driver=pursuit.driver;
            const auto target=pursuit.vehicle;
            const bool changed=u.pursuitCar!=target || u.focus!=driver;
            if(changed)u.movedAt=now;
            else if(GET_ENTITY_SPEED(u.car)>2.f)u.lastProgress=u.movedAt=now;
            const bool stuck=now-u.lastProgress>=5000 && !closeTo(u.car,target,35.f);
            // Five script sites guard TASK_VEHICLE_CHASE with task 203. Give the
            // native task time to acquire the driver before considering follow.
            bool lost=false;
            if(!changed && !u.followingVehicle && now>=u.chaseCheck){
                u.chaseCheck=now+2500;
                lost=vh::runtime.exists(0x79CD772A880E4147ull) && !taskRunning(u.crew,203);
            }
            if(changed)u.ahead={};
            const auto before=u.ahead;
            if(stuck && u.ahead.valid()){u.ahead={};u.lineAfter=now+10000;}
            else if(changed || now>=u.lineCheck){
                u.lineCheck=now+1000;
                u.ahead=now>=u.lineAfter && vh::runtime.exists(followVehicle)?lineAhead(u,target,now):Vehicle{};
            }
            const bool moved=u.ahead!=before;
            if(changed || lost || stuck || moved) {
                vh::invoke<void>(FlightDrive::ability,u.crew,1.f);
                if(vh::runtime.exists(aggression))vh::invoke<void>(aggression,u.crew,1.f);
                u.followingVehicle=u.ahead.valid() || !native || (!changed && !moved && vh::runtime.exists(followVehicle));
                if(!u.followingVehicle){
                    vh::invoke<void>(groundChase,u.crew,driver,0);
                    if(vh::runtime.exists(chaseGap))vh::invoke<void>(chaseGap,u.crew,8.f);
                    u.chaseCheck=now+3500;
                    fleetSample("Backup / native chase / suspect driver");
                }else{
                    const auto top=vh::invoke<float>(FlightDrive::estimatedTopSpeed,u.car);
                    const float cruise=std::isfinite(top) && top>0.f?top:55.f;
                    vh::invoke<void>(followVehicle,u.crew,u.car,u.ahead.valid()?u.ahead:target,cruise,FlightDrive::avoidTraffic,20,FALSE);
                    fleetSample(u.ahead.valid()?"Backup / in line / follow the unit ahead":"Backup / chase unavailable or stalled / follow suspect vehicle");
                }
                u.pursuitCar=target;u.focus=driver;u.lastProgress=now;u.needsCurb=false;
            }
            u.expires=now+120000;
            return true;
        }
        return false;
    }
    static void signal(Vehicle car,bool on,bool audible=true){
        if(on && vh::runtime.exists(engine))vh::invoke<void>(engine,car,TRUE,TRUE,FALSE);
        // Series X script 73e0c081, 16 matching sequences. Keep the parked
        // ambulance illuminated but muted, then return to automatic lighting.
        if(vh::runtime.exists(muteVehicleSirens))vh::invoke<void>(muteVehicleSirens,car,!on || !audible);
        if(vh::runtime.exists(0x4691430DE010F97Cull))vh::invoke<void>(0x4691430DE010F97Cull,car,on);
        if(on && vh::runtime.exists(0x656F4E4D7BF52DB0ull))vh::invoke<void>(0x656F4E4D7BF52DB0ull,car,FALSE,FALSE,FALSE);
        if(on && vh::runtime.exists(0xE2F865451423ED79ull))vh::invoke<void>(0xE2F865451423ED79ull,car,TRUE);
        if(vh::runtime.exists(0x6AD351829D60F5F1ull))vh::invoke<void>(0x6AD351829D60F5F1ull,car,on?2:0);
        if(vh::runtime.exists(0x313396396BBC68B5ull))vh::invoke<void>(0x313396396BBC68B5ull,car,on);
        if(vh::runtime.exists(PatrolSiren::setLights))vh::invoke<void>(PatrolSiren::setLights,car,on);
    }
    void drawSearchlight(bool duty,unsigned generation) const {
        if(!duty || !vh::runtime.exists(0xF206D80B2D261FB3ull))return;
        for(const auto& air:units){
            if(air.kind!=1 || air.shiftId!=generation || !air.visual ||
               GetTickCount64()-air.lastSighting>1800 || !exists(air.focus))continue;
            auto lit=position(air.focus);lit.z+=1.f;
            vh::invoke<void>(0xF206D80B2D261FB3ull,lit,245,246,255,9.f,7.f);
        }
    }
    std::wstring request(Action action,Ped me,unsigned generation,bool (*appearanceReady)(Vehicle),Ped pinned={},
                         bool (*chooseMontagne)()=rollMontagne,bool motorcycle=false) {
        if(action==Action::DismissResponders) {
            bool any=false,returning=false;
            const auto now=GetTickCount64();
            for(auto& unit:units) if(unit.car.valid() || unit.crew.valid()) {
                if(canDriveAway(unit,generation,now)){
                    // A second dismissal must not restart the walk, the route or the time limit.
                    if(leavingScene(unit)){returning=true;continue;}
                    try{dismissGround(unit,now);}
                    catch(const vh::Missing&){finish(unit);}
                }else finish(unit);
                any=true;
            }
            return any?L"Responding units stood down.":returning?L"Patrol backup is already leaving.":L"No responding units assigned.";
        }
        size_t index=0; while(index<std::size(types) && types[index].action!=action) ++index;
        if(index==std::size(types)) return L"Unknown service.";
        size_t slot=index;
        if(units[index].car.valid()){
            slot=std::size(types);
            while(slot<units.size() && units[slot].car.valid())++slot;
            if(slot==units.size())units.emplace_back();
        }
        auto& u=units[slot];const auto& s=types[index];
        u={};u.kind=index;
        if(action==Action::RequestGround)u.patrolNumber=slot==index?1u:unsigned(slot-std::size(types))+2u;
        if(!sameShift(generation) || !exists(me)) return L"Go on duty to request a unit.";
        if(!vh::runtime.spawn || !vh::runtime.spawnPed || !hasInterfaces(action))
            return std::wstring(s.name)+L" response interfaces unavailable on this build.";
        const auto* riders=motorcycle?ridersOf(agency::selected.load()):nullptr;
        if(motorcycle && !riders)return std::wstring(agency::current().area)+L" has no motorcycle unit.";
        const bool womanRiding=riders && chooseMontagne(); // the same coin
        Vector3 start{};float heading=GET_ENTITY_HEADING(me);bool parkedMedical=false;u.scene=position(me);
        if(action==Action::RequestEMS) {
            std::vector<Ped> roster;
            u.medicalAssignment=medicalScene.assignmentFor(generation);
            if(u.medicalAssignment) {
                u.focus=medicalScene.targetFor(u.medicalAssignment,generation);
                if(!u.focus.valid() || !closeTo(me,u.focus,15.f)) return L"Reach the marked patient before requesting EMS.";
                if(treating(u.focus))return L"A paramedic is already attending the marked patient.";
            } else {
                const bool listed=readNearbyPeds(me,roster);
                u.focus=pinned.valid()?pinned:selectPatient(me,roster,listed);
                if(!u.focus.valid()) return L"Aim at an injured person or stand beside them before requesting EMS.";
            }
            if(pinned.valid()){
                if((u.medicalAssignment && u.focus!=pinned) || !patientAllowed(pinned,me) || treating(pinned) || !needsCare(pinned) || crewMember(pinned) || !closeTo(me,pinned,15.f))return L"Selected patient changed or is outside treatment range.";
                u.focus=pinned;
            }
            u.scene=position(u.focus);
            u.treatedDown=collapsed(u.focus);
            if(!u.medicalAssignment){
                collectOccupants(u,me);
                collectGroundPatients(u,me,roster);
            }
        }
        if(action==Action::RequestAir) {
            size_t airborne=0; // Separate multiple requested aircraft.
            for(const auto& active:units)if(active.kind==1 && active.car.valid())++airborne;
            const float angle=float(airborne)*2.4f;
            const auto runner=activeRunner(); // someone on the run: arrive behind them, not over the officer
            start=GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(runner.valid()?runner:me,{-65.f*std::cos(angle),-85.f*std::cos(angle)+90.f*std::sin(angle),70.f+float(airborne%4)*14.f,0});
            if(!gps::validDestination({start.x,start.y,start.z}) || !clearSpawn(start,12.f))
                return L"No clear air approach at this location.";
        } else if(action==Action::RequestEMS && distance(u.scene,PriorityScene::arrowForecourt)<=35.f) {
            u.forecourtRoute=routeToForecourt(me,u.scene,u.curb,start,heading);
            if(!u.forecourtRoute){
                if(!ambulanceParking(me,u.scene,start,heading))return L"EMS staging blocked. Clear a parking space near the Arrow Gas forecourt and retry.";
                u.curb=start;parkedMedical=true;
            }
        } else if(action==Action::RequestEMS){
            if(!ambulanceApproach(me,u.scene,u.curb,start,heading))return L"No clear service road near the patient.";
        } else if(action!=Action::RequestGround && !roadApproach(me,u.curb,start,heading)) return L"No clear service road nearby. Request the unit from a curb.";
        try {
            const auto own=::fleet::units();
            if(action==Action::RequestGround)u.patrolKit=!own.empty()?own.front():chooseMontagne()?&::fleet::montagne:&::fleet::marked[0];
            if(riders)u.patrolKit=*std::find_if(own.begin(),own.end(),[](const auto* unit){return unit->bike();}); // each of these seven has one
            const auto model=u.patrolKit?u.patrolKit->model:s.model;
            const auto crew=riders?(womanRiding?riders->female:riders->male):crewOf(s);
            FleetModel vehicleModel(model),crewModel(crew);
            if(!vehicleModel.wait(generation) || !crewModel.wait(generation))
                return std::wstring(s.name)+L" vehicle or crew model could not be loaded.";
            if(!sameShift(generation) || PLAYER_PED_ID()!=me) return L"Service request cancelled.";
            // Streaming yields while the target moves. Resolve the road at the
            // actual spawn tick, including for requests queued behind a unit.
            if(action==Action::RequestGround && !patrolRoad(me,u,start,heading))
                return L"No clear road for patrol backup near the response target.";
            if(!clearSpawn(start,action==Action::RequestAir?12.f:parkedMedical?5.f:6.f)){
                // Test 28 found six patients, but the selected start failed
                // clearance after streaming. Keep the same curb, crew and patient
                // queue. Only an ordinary ambulance can use this road search.
                if(action!=Action::RequestEMS || parkedMedical || u.forecourtRoute ||
                   !roadStart(position(me),u.curb,start,heading) || !clearSpawn(start,6.f))
                    return L"Responder approach became occupied. Request the unit again.";
                fleetSample("EMS / initial approach occupied / replacement start clear");
            }
            if(!vh::runtime.spawn(model,start,heading,&u.car) || !exists(u.car)) {
                finish(u); return std::wstring(s.name)+L" vehicle could not be created.";
            }
            if(vh::invoke<uint64_t>(modelOf,u.car)!=model) { finish(u); return L"Service vehicle model did not match the request."; }
            if(action==Action::RequestGround){
                // Match the motor-pool unit without taking a parked car or copying workshop changes.
                try{
                    u.markings=fitStationUnit(u.car,*u.patrolKit,generation,appearanceReady);
                    if(!u.markings && !u.patrolKit->agency && readyForKit(u.car,*u.patrolKit,generation)) // those have no factory preset
                        u.markings=fitMarkedTrim(u.car,*u.patrolKit,appearanceReady,stationPreset,true);
                }
                catch(const vh::Missing&){u.markings=false;}
                if(!readyForKit(u.car,*u.patrolKit,generation)){finish(u);return L"Patrol car no longer available.";}
                if(!u.markings && appearanceReady(u.car))u.markings=serviceTrim(u.car,action,u.patrolKit);
                if(vh::runtime.exists(getPart)){
                    char detail[96];
                    sprintf_s(detail,"Backup / after trim / primary %08X / specular %08X",
                        installedPaint(u.car),fittedSlot(u.car,0xace68306u));
                    fleetSample(detail);
                }
            }else if(action==Action::RequestAir){
                // Held still while versions are tried: nobody is flying it yet.
                const bool hold=vh::runtime.exists(freezePosition);
                if(hold)vh::invoke<void>(freezePosition,u.car,TRUE);
                u.markings=fitAir(u.car,model,generation,appearanceReady);
                if(hold && exists(u.car))vh::invoke<void>(freezePosition,u.car,FALSE);
                if(!sameShift(generation) || !exists(u.car)){finish(u);return L"Air support request cancelled.";}
            }
            else if(appearanceReady(u.car))u.markings=serviceTrim(u.car,action);
            u.checkMarkingsAt=GetTickCount64()+5000;
            if(parkedMedical){
                signal(u.car,true,false);
                if(distance(position(u.car),start)>8.f || !IS_VEHICLE_SEAT_FREE(u.car,-1)){
                    finish(u);return L"EMS could not park safely near the forecourt. Request EMS again.";
                }
                // Start the paramedic on foot, on the patient-facing side. No drive or seat task is ever issued.
                const auto center=position(u.car);const float span=std::hypot(u.scene.x-center.x,u.scene.y-center.y);
                if(span<8.f){finish(u);return L"EMS parking too close to the patient. Request EMS again.";}
                const Vector3 toward{(u.scene.x-center.x)/span,(u.scene.y-center.y)/span,0};
                bool staged=false;
                for(float lateral:{0.f,2.f,-2.f}){
                    auto foot=roadOffset(roadOffset(center,toward,5.f),{-toward.y,toward.x,0},lateral);
                    if(distance(foot,position(me))<3.f || distance(foot,u.scene)<3.f || !clearSpawn(foot,1.f))continue;
                    auto above=foot;above.z+=2.f;float floor=0;
                    if(gps::collisionFloor({above.x,above.y,above.z},floor) && std::abs(floor-foot.z)<2.f)foot.z=floor+.10f;
                    if(vh::runtime.spawnPed(crew,foot,heading,&u.crew) && exists(u.crew) &&
                       vh::invoke<uint64_t>(modelOf,u.crew)==crew && IS_PED_ON_FOOT(u.crew) &&
                       distance(position(u.crew),center)<=10.f){staged=true;break;}
                    if(exists(u.crew))vh::invoke<void>(removePed,&u.crew);
                    u.crew={};
                }
                if(!sameShift(generation) || !exists(u.focus)){finish(u);return L"EMS request cancelled. Patient unavailable.";}
                if(staged){
                    if(!showCrew(u.crew) || !companion(u,s,-1,heading)){
                        finish(u);return L"EMS could not confirm both paramedics at the ambulance. Request EMS again.";
                    }
                    if(vh::runtime.exists(blockAmbientEvents))vh::invoke<void>(blockAmbientEvents,u.crew,TRUE);
                    u.returnPoint=GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(u.car,{0.f,35.f,0.f,0});
                    u.shiftId=generation;u.phase=Phase::Working;u.driverIsPartner=true;u.expires=GetTickCount64()+120000;
                    u.marker.update(s.marker,center,"blip_style_friendly",false,icon(s.action),true,colorFriendly);
                    work(u,action,me);
                    return L"EMS dispatched. Route 1 approach unavailable. Ambulance parked near Arrow Gas. Paramedic approaching on foot.";
                }
                // Some streamed forecourts reject free-standing ped placement. Use the verified
                // seat path below and unload both medics here instead of driving past the patient.
            }
            auto seatPoint=action==Action::RequestAir?position(u.car):
                GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(u.car,{-2.4f,0,0,0});
            if(!IS_VEHICLE_SEAT_FREE(u.car,-1) || !vh::runtime.spawnPed(crew,seatPoint,heading,&u.crew) || !exists(u.crew)) {
                finish(u); return std::wstring(s.name)+L" could not assign a driver.";
            }
            SET_PED_INTO_VEHICLE(u.crew,u.car,-1);
            for(int tick=0;tick<24 && sameShift(generation) && exists(u.car) && GET_PED_IN_VEHICLE_SEAT(u.car,-1)!=u.crew;++tick)
                vh::runtime.wait(0);
            if(!exists(u.car) || !exists(u.crew) || !sameShift(generation) || GET_PED_IN_VEHICLE_SEAT(u.car,-1)!=u.crew ||
               vh::invoke<uint64_t>(modelOf,u.crew)!=crew) {
                finish(u); return L"Responder seat assignment failed.";
            }
            if(!showCrew(u.crew) || (twoPerson(action) && !companion(u,s,0,heading))){
                finish(u);return std::wstring(s.name)+L" crew visibility or passenger seat could not be confirmed. Request again.";
            }
            // Capri, Leonard and Lummox send a patrol officer: the helmet makes the rider.
            if(riders && !fitRiderHelmet(wardrobe,u.crew,womanRiding,u.helmetLender))fleetSample("Backup / motorcycle helmet not confirmed");
            if(u.patrolKit){
                // As in the motor pool, let seating complete before asking for factory white.
                if(u.patrolKit->finish==&::fleet::white)u.finishPaint.begin(u.car);
                if(!sameShift(generation) || !exists(u.car) || !exists(u.crew) || GET_PED_IN_VEHICLE_SEAT(u.car,-1)!=u.crew){
                    finish(u);return L"Patrol assignment changed. Request backup again.";
                }
            }
            u.shiftId=generation; u.expires=GetTickCount64()+120000;
            u.returnPoint=parkedMedical?GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(u.car,{0.f,35.f,0.f,0}):start;
            u.startDistance=u.nearestScene=distance(start,u.scene);
            if(action!=Action::RequestAir && vh::runtime.exists(blockAmbientEvents))vh::invoke<void>(blockAmbientEvents,u.crew,TRUE);
            if(action==Action::RequestAir) {
                const auto runner=activeRunner();
                u.focus=runner.valid()?runner:me;
                vh::invoke<void>(engine,u.car,TRUE,TRUE,FALSE);
                vh::invoke<void>(chase,u.crew,u.focus,airOffset);
            } else if(parkedMedical){
                u.phase=Phase::Parking;
                return L"EMS dispatched. Route 1 approach unavailable. Ambulance parked near Arrow Gas. Crew unloading.";
            } else {
                signal(u.car,true);
                TASK_VEHICLE_DRIVE_TO_COORD(u.crew,u.car,u.curb,16.f,0,GET_ENTITY_MODEL(u.car),786468,5.f,0.f);
                u.nextDrive=GetTickCount64()+8000;
            }
            if(u.forecourtRoute)return L"EMS dispatched. Ambulance approaching Arrow Gas on Route 1.";
            if(u.patrolKit)logPatrolKit(u,true);
            if(u.patrolNumber)return std::wstring(s.name)+L" dispatched. 17A"+std::to_wstring(u.patrolNumber)+(riders?L" en route on a motorcycle.":L" en route.");
            return std::wstring(s.name)+L" dispatched. Follow the unit marker.";
        } catch(const vh::Missing&) { finish(u); return std::wstring(s.name)+L" response interface unavailable."; }
    }
    static bool downOnGround(Ped p){
        return IS_PED_DEAD_OR_DYING(p,FALSE) ||
            (vh::runtime.exists(0xA912A57F27C6BAF8ull) && vh::invoke<bool>(0xA912A57F27C6BAF8ull,p)) ||
            (vh::runtime.exists(0xA7E3A4AAB81B1688ull) && vh::invoke<bool>(0xA7E3A4AAB81B1688ull,p));
    }
    enum class Posture { Unknown, Prone, Upright };
    static Posture posture(Ped patient){
        if(!vh::runtime.exists(0x3893EDB145357016ull) || !vh::runtime.exists(0xCB97E35A7D305AF1ull))return Posture::Unknown;
        const auto head=GET_ENTITY_BONE_INDEX_BY_NAME(patient,static_cast<int>(style("skel_head")));
        const auto foot=GET_ENTITY_BONE_INDEX_BY_NAME(patient,static_cast<int>(style("skel_l_foot")));
        if(head<=0 || foot<=0 || head==foot)return Posture::Unknown;
        const auto h=GET_WORLD_POSITION_OF_ENTITY_BONE(patient,head),f=GET_WORLD_POSITION_OF_ENTITY_BONE(patient,foot);
        const float height=h.z-f.z,span=std::hypot(h.x-f.x,h.y-f.y);
        if(height>.9f && height<2.5f && span<1.1f)return Posture::Upright;
        if(span>.85f && span<2.5f && std::abs(height)<.48f)return Posture::Prone;
        return Posture::Unknown;
    }
    static bool lyingDown(Ped patient){return posture(patient)==Posture::Prone;}
    // Seen on the ground when assigned. One unreadable pose on the way over
    // must not count as recovery.
    static bool collapsed(Ped patient){return !GET_VEHICLE_PED_IS_USING(patient,FALSE).valid() && lyingDown(patient);}
    static bool injured(Ped patient,bool inspectPose=true) {
        if(!exists(patient) || IS_ENTITY_DEAD(patient) || !IS_PED_HUMAN(patient)) return false;
        const int current=vh::invoke<int>(health,patient),maximum=vh::invoke<int>(maxHealth,patient,FALSE);
        // A passive field hint must never inspect a transitioning skeleton.
        // Explicit medical assessment can still check the pose when needed.
        if(maximum<=0)return false;
        if(current>0 && current<maximum)return true;
        const bool down=downOnGround(patient) || (inspectPose && current<=0 && lyingDown(patient));
        return down && vh::runtime.exists(revive);
    }
    static bool patientAllowed(Ped p,Ped me) {
        if(!exists(p) || !IS_ENTITY_A_PED(p) || serviceCrew(p) || p==pickupPassenger) return false;
        if(p==me) return true;
        if(p==storyPed || IS_PED_A_PLAYER(p)) return false;
        if(!IS_ENTITY_A_MISSION_ENTITY(p)) return true;
        return p==medicalScene.patient || isIncidentCivilian(p) || heldForEms(p) || isIncidentPed(p) || underOrder(p) || heldAtStop(p) || p==trafficStop.driver || p==trafficStop.contact;
    }
    // Our own scene victims stay mission entities until the scene clears.
    // Any other mission actor belongs to another script and is never reset.
    static bool resettablePatient(Ped p){
        return !IS_ENTITY_A_MISSION_ENTITY(p) || (!hasCustodyRestraint(p) && (fledScenePatient(p) || heldAtStop(p) ||
            (p!=suspect && (isIncidentCivilian(p) || heldForEms(p) || isIncidentPed(p) || p==medicalScene.patient))));
    }
    // A failed tackle or arrest keeps our own scene actor as an uncuffed retry target
    // with no hold on them. The scene may have closed since (releasedWithCustody).
    static bool fledScenePatient(Ped p){
        return p.valid() && p==suspect && stage==Custody::Fled && (isIncidentPed(p) || p==releasedWithCustody);
    }
    // Keep a crash response tied to the people originally seated in the same stopped car.
    static bool seatedIn(Ped p,Vehicle car){
        if(!exists(car) || !exists(p))return false;
        const int seats=GET_VEHICLE_MAX_NUMBER_OF_PASSENGERS(car);
        if(seats<0 || seats>64)return false;
        for(int i=-1;i<seats;++i)if(GET_PED_IN_VEHICLE_SEAT(car,i)==p)return true;
        return false;
    }
    void collectOccupants(Unit& u,Ped me)const{
        const auto car=GET_VEHICLE_PED_IS_USING(u.focus,FALSE);
        if(!seatedIn(u.focus,car) || GET_ENTITY_SPEED(car)>1.f)return; // Never extract moving occupants.
        u.accidentCar=car;
        const int seats=GET_VEHICLE_MAX_NUMBER_OF_PASSENGERS(car);
        for(int i=-1;i<seats && i<64;++i){
            const auto other=GET_PED_IN_VEHICLE_SEAT(car,i);
            if(other!=me && other!=u.focus && patientAllowed(other,me) && !crewMember(other) && !treating(other) && injured(other))
                u.additionalPatients.push_back(other);
        }
    }
    // Copy the title-owned handle array before any further native calls.
    // As in Kerosene's nearby-ped query, a valid empty list is conclusive
    // for proximity probes. Capsule sweeps can still find omitted ragdolls.
    static bool readNearbyPeds(Ped me,std::vector<Ped>& roster){
        roster.clear();
        constexpr uint64_t nearbyPeds=0x8173B594DC070A03ull;
        if(!exists(me) || !vh::runtime.exists(nearbyPeds))return false;
        alignas(16) uintptr_t out[8]{};
        vh::invoke<void>(nearbyPeds,me,out,-1);
        std::array<uint64_t,5> header{};SIZE_T copied=0;
        if(!out[0] || out[0]>UINTPTR_MAX-sizeof(header) ||
           !ReadProcessMemory(GetCurrentProcess(),reinterpret_cast<void*>(out[0]),header.data(),sizeof(header),&copied) ||
           copied!=sizeof(header) || header[2]>512)return false;
        if(!header[2])return true;
        const auto source=out[0]+sizeof(header);
        std::vector<Ped> snapshot(static_cast<size_t>(header[2]));
        const auto bytes=snapshot.size()*sizeof(Ped);
        if(source>UINTPTR_MAX-bytes ||
           !ReadProcessMemory(GetCurrentProcess(),reinterpret_cast<void*>(source),snapshot.data(),bytes,&copied) ||
           copied!=bytes)return false;
        for(auto p:snapshot)
            if(p!=me && exists(p) && IS_ENTITY_A_PED(p) && std::find(roster.begin(),roster.end(),p)==roster.end())
                roster.push_back(p);
        return true;
    }
    void collectGroundPatients(Unit& u,Ped me,const std::vector<Ped>& roster)const{
        // Snapshot a small scene once at dispatch. Do not follow new unrelated
        // injuries, requeue the first patient, or steal another crew's patient.
        auto add=[&](Ped p){
            if(p==me || p==u.focus || !patientAllowed(p,me) || crewMember(p) || treating(p) ||
               std::find(u.additionalPatients.begin(),u.additionalPatients.end(),p)!=u.additionalPatients.end() ||
               distance(position(p),u.scene)>10.f || GET_VEHICLE_PED_IS_USING(p,FALSE).valid() || !needsCare(p))return false;
            u.additionalPatients.push_back(p);
            return false; // complete both sweep directions
        };
        for(auto p:withScenePatients(trafficStop.driver,suspect))add(p);
        for(auto p:roster)add(p);
        casualty_query::scan(me,u.scene,add);
        char note[96];sprintf_s(note,"EMS / patients at dispatch %zu",u.additionalPatients.size()+1);fleetSample(note);
    }
    bool claimedElsewhere(const Unit& currentUnit,Ped patient) const {
        for(const auto& other:units)if(&other!=&currentUnit && other.car.valid() && other.kind==2 &&
            other.phase!=Phase::Boarding && other.phase!=Phase::Departing &&
            ((!other.aided && !other.unavailable && other.focus==patient) || other.second.focus==patient))return true;
        return false;
    }
    bool nextPatient(Unit& u,Ped me,ULONGLONG now){
        const wchar_t* skipped=nullptr;
        while(!u.medicalAssignment && !u.additionalPatients.empty()){
            const auto other=u.additionalPatients.back();u.additionalPatients.pop_back();
            if(other==u.second.focus)continue;
            // A dead casualty still reads as lying down; never hand it to the crew.
            const char* skip=!exists(other)?"gone":IS_ENTITY_DEAD(other)?"dead":
                claimedElsewhere(u,other)?"claimed":!patientAllowed(other,me)?"not allowed":
                distance(position(other),u.scene)>12.f?"left scene":
                (!injured(other) && !(Escort::outsideVehicle(other) && lyingDown(other)))?"not injured":nullptr;
            if(skip){
                char note[64];sprintf_s(note,"EMS / next patient skipped / %s",skip);fleetSample(note);
                skipped=std::string_view(skip)=="claimed"?L"EMS reports another medic has the remaining patient.":
                    std::string_view(skip)=="left scene"?L"EMS reports the remaining patient left the scene.":
                    L"EMS reports no further eligible patients at the scene.";
                continue;
            }
            if(!seatedIn(other,u.accidentCar)){
                // Custody may have seated them while they waited. treat() cares for them in that seat.
                const auto ridingIn=GET_VEHICLE_PED_IS_USING(other,FALSE);
                if(ridingIn.valid() && !(seatedInCustody(other) && seatedIn(other,ridingIn) && GET_ENTITY_SPEED(ridingIn)<=1.f))continue;
                // Retain the original crash car for any remaining passengers.
            }else if(GET_ENTITY_SPEED(u.accidentCar)>1.f)continue;
            Assignment next;
            if(u.handedOver.focus==other){
                // Keep the aid already given, so this medic does not repeat the revive or the one reset.
                next=std::exchange(u.handedOver,Assignment{});
                next.unavailable=false;next.bestWalk=10000.f;
                next.nextTask=next.nextApproach=next.ragdollSince=next.uprightSince=0;
                if(next.beforeAid>=0)next.assessment=now;
            }
            next.focus=other;next.crew=u.crew;next.shiftId=u.shiftId;next.scene=u.scene;
            next.accidentCar=u.accidentCar;next.lastFootProgress=now;next.treatedDown|=collapsed(other);
            static_cast<Assignment&>(u)=next;
            u.supportTarget={};u.nextSupport=0;u.supportFacing=false;
            u.expires=now+90000;
            reportUnit(L"EMS moving to the next patient.");return true;
        }
        if(skipped)reportUnit(skipped);
        return false;
    }
    Ped selectPatient(Ped me,const std::vector<Ped>& roster,bool listed) const {
        auto candidate=[&](Ped p,float range){return !treating(p) && patientAllowed(p,me) && !crewMember(p) &&
            closeTo(me,p,range) && needsCare(p);};
        constexpr uint64_t playerIndex=0x26A8372BB81C7A4Full;
        if(vh::runtime.exists(playerIndex)) {
            const int player=vh::invoke<int>(playerIndex);
            for(auto native:{0x6637598F5199C222ull,0xF47CF152597E83EEull}) {
                alignas(16) Ped aimed{};
                if(vh::runtime.exists(native) && vh::invoke<bool>(native,player,&aimed) && exists(aimed) && IS_ENTITY_A_PED(aimed))
                    return candidate(aimed,12.f)?aimed:Ped{};
            }
        }
        const auto here=position(me);
        Ped best{}; float nearest=4.5f;
        auto consider=[&](Ped p) {
            if(candidate(p,nearest)) {best=p; nearest=distance(here,position(p));}
        };
        for(auto p:withScenePatients(suspect)) consider(p);
        for(auto p:roster)consider(p);
        // Nearby ped queries often omit incapacitated seated occupants.
        // Use the seat roster of stationary vehicles at this scene as well.
        for(const auto vehicle:transportCandidates(me,here,true)){
            if(!exists(vehicle) || !closeTo(me,vehicle,8.f) || GET_ENTITY_SPEED(vehicle)>1.f)continue;
            const auto seats=GET_VEHICLE_MAX_NUMBER_OF_PASSENGERS(vehicle);
            if(seats<0 || seats>64)continue;
            for(int seat=-1;seat<seats;++seat){
                const auto occupant=GET_PED_IN_VEHICLE_SEAT(vehicle,seat);
                if(occupant!=me && candidate(occupant,9.f)){
                    const float d=distance(here,position(occupant));
                    if(!best.valid() || d<nearest){best=occupant;nearest=d;}
                }
            }
        }
        if(!listed && !best.valid() && vh::runtime.exists(0x58807E9B3CC54789ull)){
            constexpr float offsets[]{0.f,2.f,-2.f};
            for(auto dx:offsets) for(auto dy:offsets) {
                alignas(16) Ped nearby{};
                Vector3 probe{here.x+dx,here.y+dy,here.z,0};
                if(GET_CLOSEST_PED(probe,4.5f,TRUE,TRUE,reinterpret_cast<Any>(&nearby),FALSE,FALSE,FALSE,FALSE) && nearby!=me)
                    consider(nearby);
            }
        }
        casualty_query::scan(me,here,[&](Entity hit){if(hit!=me && candidate(hit,10.f) &&
                (!best.valid() || distance(here,position(hit))<distance(here,position(best))))best=hit;
            return best.valid();});
        return best;
    }
    bool treatmentTimeout(const Assignment& task,ULONGLONG now){
        if(!task.assessment || now<=task.assessment)return false;
        // Each revive or one-time reset earns 30 s to show an upright pose, capped at 60 s per patient.
        const auto since=(std::max)({task.assessment,task.lastAid,task.uprightSince});
        if(now-task.assessment<=(task.uprightSince?66000:60000) && // a due second look may finish
            (now<=since || now-since<=30000))return false;
        char timedOut[112];
        sprintf_s(timedOut,"EMS / recovery unconfirmed after %llu s / step %d / reset %d / minor losses %u",
            (now-task.assessment)/1000,int(task.recoveryStep),int(task.recoveryReset),task.minorLosses);
        fleetSample(timedOut);
        if(task.treatedDown && task.nextRevive){
            if(unconfirmed.size()>=16)unconfirmed.pop_front();
            unconfirmed.push_back({task.focus,task.shiftId,now+90000});
        }
        reportUnit(L"EMS could not confirm recovery after treatment. Check the patient.");
        return true;
    }
    void supportPatient(Unit& u,Ped me,ULONGLONG now){
        auto& second=u.second;
        // Leave seated casualties to the lead so only one medic controls a
        // vehicle exit. Remove any ground assignment from the shared queue.
        if(!second.focus.valid() && !u.medicalAssignment){
            for(auto it=u.additionalPatients.begin();it!=u.additionalPatients.end();++it){
                const auto other=*it;
                if(other==u.focus || other==me || other==suspect || claimedElsewhere(u,other) || !patientAllowed(other,me) ||
                   distance(position(other),u.scene)>12.f || seatedIn(other,u.accidentCar) ||
                   GET_VEHICLE_PED_IS_USING(other,FALSE).valid() || hasCustodyRestraint(other) ||
                   Escort::occupiedElsewhere(other) || !needsCare(other) ||
                   (!IS_PED_ON_FOOT(other) && !downOnGround(other) && !lyingDown(other)))continue;
                second.focus=other;second.crew=u.partner;second.scene=u.scene;second.shiftId=u.shiftId;
                second.treatedDown=collapsed(other);
                second.lastFootProgress=now;u.additionalPatients.erase(it);u.expires=now+90000;
                u.supportTarget={};u.nextSupport=0;u.supportFacing=false;
                fleetSample("EMS / second medic assigned separate patient");
                break;
            }
        }
        if(second.focus.valid()){
            const auto p=second.focus;
            // Only the lead treats people in custody. Return them to the queue they were taken from.
            const bool handOver=(p==suspect || hasCustodyRestraint(p)) && p!=u.focus && patientAllowed(p,me) &&
                !IS_ENTITY_DEAD(p) && distance(position(p),u.scene)<=12.f;
            if(!patientAllowed(p,me) || p==u.focus || p==suspect || IS_ENTITY_DEAD(p) ||
               distance(position(p),u.scene)>12.f || GET_VEHICLE_PED_IS_USING(p,FALSE).valid() ||
               hasCustodyRestraint(p) || Escort::occupiedElsewhere(p) || treatmentTimeout(second,now)){
                second.unavailable=true;
            }else if(now>=second.nextTask){
                treat(second,me,2);
            }
            if(second.aided || second.unavailable){
                fleetSample(second.aided?"EMS / second medic confirmed recovery":
                            handOver?"EMS / second medic's patient in custody / returned to the lead":
                                     "EMS / second medic unable to confirm recovery");
                if(handOver && !second.aided){u.handedOver=second;u.additionalPatients.push_back(p);}
                CLEAR_PED_TASKS(u.partner,TRUE,FALSE);second={};
            }
            return;
        }
        if(now<u.nextSupport || u.aided || u.unavailable)return;
        u.nextSupport=now+1500;
        const auto target=u.focus;
        if(!patientAllowed(target,me) || IS_ENTITY_DEAD(target) ||
           distance(position(target),u.scene)>12.f || GET_VEHICLE_PED_IS_USING(target,FALSE).valid()){
            if(u.supportTarget.valid())CLEAR_PED_TASKS(u.partner,TRUE,FALSE);
            u.supportTarget={};u.supportFacing=false;return;
        }
        if(u.supportTarget!=target){u.supportTarget=target;u.supportFacing=false;}
        if(!closeTo(u.partner,target,3.f)){
            vh::invoke<void>(approach,u.partner,target,9000,2.3f,1.8f);
            u.nextSupport=now+9000;u.supportFacing=false;
        }else if(!u.supportFacing){
            TASK_TURN_PED_TO_FACE_ENTITY(u.partner,target,3000,0.f,0.f,0.f);
            u.supportFacing=true;
        }
    }
    static void returnMedics(Unit& u,ULONGLONG now){
        // Stop the approach task before issuing the seat orders. A crew on its
        // way back to the ambulance no longer reserves the patient.
        for(auto medic:{u.crew,u.partner})
            if(exists(medic) && IS_PED_ON_FOOT(medic))CLEAR_PED_TASKS(medic,TRUE,FALSE);
        u.phase=Phase::Boarding;u.boardSince=now;u.expires=now+75000;u.nextTask=0;
        u.nextBoard[0]=u.nextBoard[1]=0;
        u.contactMarker.update("",{},"blip_style_objective");
    }
    static bool footRouteBlocked(Assignment& u,float remaining,ULONGLONG now) {
        if(remaining+1.f<u.bestWalk){u.bestWalk=remaining;u.lastFootProgress=now;}
        return now-u.lastFootProgress>=40000;
    }
    bool mindedByOther(const Unit& mine,Ped p) const {
        return std::any_of(units.begin(),units.end(),[&](const Unit& u){
            return &u!=&mine && u.car.valid() && u.phase==Phase::Working && u.minding==p && p.valid();});
    }
    // Nobody to chase or cover. True while the officer walks or looks after someone the player left.
    bool standBy(Unit& u,ULONGLONG now) {
        const Ped left=nearestLeft(position(u.crew),45.f,[&](Ped p){return mindedByOther(u,p);});
        if(left.valid()){
            if(u.watch.who!=left){
                fleetSample("Backup / watching a held suspect");
                reportUnit(L"Patrol backup is watching your suspect.");u.reportedContact=true;
            }
            u.minding=left;u.watch.cover(u.crew,left,now);
            u.expires=now+120000;u.nextTask=now+1500;return true;
        }
        if(u.watch.who.valid())u.watch={};
        if((!u.watch.chosen || distance(u.watch.around,u.scene)>10.f) && u.watch.choose(u.crew,u.scene,[&](Vector3 spot){
            return std::any_of(units.begin(),units.end(),[&](const Unit& other){
                return &other!=&u && other.car.valid() && other.watch.placed && distance(other.watch.post,spot)<4.f;});
        }))fleetSample("Backup / taking a post by the scene");
        if(u.watch.walkOut(u.crew,now)){u.nextTask=now+1500;return true;}
        TASK_PAUSE(u.crew,3000);
        return false;
    }
    void work(Unit& u,Action action,Ped me) {
        if(action==Action::RequestGround) {
            Ped watch=activeRunner();
            if(!exists(watch) || IS_PED_DEAD_OR_DYING(watch,FALSE) || hasCustodyRestraint(watch))watch={};
            // The person this unit drove to can be around a corner once parked.
            Ped unseen{};
            for(auto p:withIncidentPeds(trafficStop.driver,suspect)){
                if(!exists(p) || !closeTo(u.crew,p,65.f) || hasCustodyRestraint(p) || IS_PED_DEAD_OR_DYING(p,FALSE))continue;
                if(!HAS_ENTITY_CLEAR_LOS_TO_ENTITY(u.crew,p,TRUE,FALSE)){
                    if(p==u.focus && std::abs(position(p).z-position(u.crew).z)<=10.f)unseen=p;
                    continue;
                }
                // A known shooter in view comes before an unrelated runner.
                if(!watch.valid() || (p==u.threat && !yielding(p)))watch=p;
            }
            // Hold the scene when there is no active subject. Never tether the
            // officer to the player once the crew has parked.
            if(!watch.valid() && trafficStop.pursuit && exists(trafficStop.driver) &&
               !IS_PED_DEAD_OR_DYING(trafficStop.driver,FALSE) && !hasCustodyRestraint(trafficStop.driver))
                watch=trafficStop.driver;
            const bool outOfSight=!watch.valid() && unseen.valid();
            if(outOfSight)watch=unseen;
            // One officer for each held person. The others look after somebody else or take a post.
            if(leftStanding(watch) && mindedByOther(u,watch))watch={};
            u.minding=watch;
            const bool shooter=exists(watch) && watch==u.threat && !yielding(watch);
            if(shooter && (GetTickCount64()<u.combatAfter || !HAS_ENTITY_CLEAR_LOS_TO_ENTITY(u.crew,watch,TRUE,FALSE))){
                // Hidden, or the officer could not engage. Contain from here.
                u.approachTarget={};
                if(closeTo(u.crew,me,30.f))u.expires=GetTickCount64()+120000;
                TASK_PAUSE(u.crew,3000);return;
            }
            if(exists(watch)){
                u.expires=GetTickCount64()+120000;
                u.watch={};
                const auto officerAt=position(u.crew),subjectAt=position(watch);
                const auto gap=distance(officerAt,subjectAt);
                // Cover an armed subject from a distance instead of walking into them.
                const bool armed=shooter || (!yielding(watch) && firearmOut(watch));
                if(gap>(armed?18.f:4.f)){
                    const auto now=GetTickCount64();
                    const auto order=u.approachOrder(watch,gap,now,&officerAt,&subjectAt);
                    if(order==Unit::FootOrder::Blocked && outOfSight){
                        // Nobody to see and no way in. Hold here for whoever comes out.
                        fleetSample("Backup / subject out of sight and unreachable / holding the scene");
                        u.focus={};u.approachTarget={};
                        TASK_PAUSE(u.crew,3000);return;
                    }
                    if(order==Unit::FootOrder::Blocked){
                        fleetSample("Backup / foot approach blocked after two retries");
                        finish(u);reportUnit(L"Backup could not reach the subject. Request another unit.");return;
                    }
                    if(order==Unit::FootOrder::Walk){
                        vh::invoke<void>(approach,u.crew,watch,9000,armed?15.f:3.f,2.6f);
                        fleetSample(u.footRetries?"Backup / retry stalled approach":"Backup / approaching subject");
                    }
                    u.nextTask=now+1500;
                    return; // Do not announce contact until the officer is actually there.
                }
                u.approachTarget={};
                TASK_TURN_PED_TO_FACE_ENTITY(u.crew,watch,3000,0.f,0.f,0.f);
            }else{
                u.approachTarget={};
                if(closeTo(u.crew,me,30.f))u.expires=GetTickCount64()+120000;
                if(standBy(u,GetTickCount64()))return;
            }
            if(!u.reportedContact){reportUnit(L"Patrol backup covering the scene.");u.reportedContact=true;}
            return;
        }
        if(u.aided) return;
        if(action==Action::RequestFire) {
            const auto confirmOut=[&]{u.aided=true;reportUnit(L"Fire crew confirms the scene fire is out.");};
            const int burning=vh::invoke<int>(fires,u.scene,28.f);
            if(burning<0)return; // Invalid count: neither burning nor out, so the approach clock stays as it is.
            if(!burning){
                u.bestWalk=10000.f;u.lastFootProgress=0;
                if(u.fireSeen)confirmOut(); // It went out during the walk or after the last extinguish call.
                return;
            }
            u.fireSeen=true;
            constexpr uint64_t closestFire=0x80BB7D9E49B9049Aull,walkRelative=0x1FBF2ED19E1C9F48ull;
            alignas(16) Vector3 actual{};
            const bool located=vh::runtime.exists(closestFire) && vh::invoke<bool>(closestFire,&actual,u.scene) &&
                gps::validDestination({actual.x,actual.y,actual.z}) && distance(u.scene,actual)<=28.f;
            const auto target=located?actual:u.scene,crew=position(u.crew);
            const float remaining=distance(crew,target);
            if(remaining>16.f || vh::invoke<int>(fires,crew,18.f)<=0){
                const auto now=GetTickCount64();
                if(footRouteBlocked(u,remaining,now)){
                    finish(u);reportUnit(L"Fire crew could not reach the active fire on foot. Clear the approach and request Fire again.");return;
                }
                // A fixed point short of the fire lets the officer move during the response.
                auto stop=target;
                const float span=std::hypot(crew.x-target.x,crew.y-target.y);
                if(span>1.f){stop.x+=8.f*(crew.x-target.x)/span;stop.y+=8.f*(crew.y-target.y)/span;}
                auto probe=stop;probe.z+=3.f;
                alignas(16) float height[4]{},normal[4]{};
                const bool grounded=vh::runtime.exists(0x9CE61954D5D63565ull) &&
                    vh::invoke<bool>(0x9CE61954D5D63565ull,probe,height,normal) && normal[2]>.75f &&
                    std::isfinite(height[0]) && std::abs(height[0]-target.z)<3.f;
                if(grounded && vh::runtime.exists(walkRelative)){
                    stop.z=height[0];
                    vh::invoke<void>(walkRelative,u.crew,u.car,GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(u.car,stop),1.8f,16000,0);
                } else if(distance(position(me),target)<=12.f)
                    vh::invoke<void>(approach,u.crew,me,16000,4.f,1.8f);
                u.nextTask=now+10000;return;
            }
            vh::invoke<void>(extinguish,crew,18.f);
            if(vh::invoke<int>(fires,u.scene,28.f)==0)confirmOut();
            return;
        }
        treat(u,me,1);
        if(u.unavailable && !u.second.focus.valid()){
            const auto now=GetTickCount64();
            if(!nextPatient(u,me,now))returnMedics(u,now);
        }
    }
    // Both native carry references can change before the attachment flag.
    static bool custodyAtRest(Ped patient,Ped me){
        return patient==suspect && me==officer && stage==Custody::Cuffed && unclaimedAtRest(patient,me);
    }
    static bool unclaimedAtRest(Ped patient,Ped me){
        if(playerEscort.person==patient || transportEscort().person==patient ||
           pickupSubject==patient || pickupPassenger==patient || custodyCarry.owns(patient))return false;
        for(auto id:{Escort::attachedAny,Escort::carrier,Escort::carryState,0xB0D3D66927F932D5ull,
                     0x4A74FBEAC42030DAull,0xBA0129776F5F60C5ull,custodyTaskStatus})
            if(!vh::runtime.exists(id))return false;
        if(Escort::occupiedElsewhere(patient) || Escort::carrierOf(patient).valid() ||
           Escort::heldBy(me)==patient || grappled(patient) || detained(patient) ||
           taskRunning(patient,106) || GET_VEHICLE_PED_IS_USING(patient,FALSE).valid())return false;
        const auto state=Escort::stateOf(patient);
        // Test 27 also observed state 3 on an unclaimed, grounded knockout.
        return state==0 || (state==3 && Escort::falling(patient) && Escort::groundedKO(patient));
    }
    static void treat(Assignment& u,Ped me,int medic){
        u.nextTask=GetTickCount64()+1000;
        const auto patient=u.focus;
        // Any interrupted assessment (including a get-up) breaks the stationary sample chain.
        const auto observedSince=std::exchange(u.ragdollSince,0),uprightBefore=std::exchange(u.uprightSince,0);
        if(!patientAllowed(patient,me) || IS_ENTITY_DEAD(patient))return;
        // IS_PED_GETTING_UP is independent of both health and ragdoll state.
        // Don't restart a recovery animation or announce success mid-transition.
        constexpr uint64_t gettingUp=0x0D0FF113D58B1E2Aull;
        auto rising=[&]{return vh::runtime.exists(gettingUp) && vh::invoke<bool>(gettingUp,patient);};
        if(rising())return;
        const bool inCustody=patient==suspect && (stage==Custody::Cuffed || stage==Custody::Dragging);
        if(inCustody && !custodyAtRest(patient,me)){
            // Start the existing timeout even if an escort preempts assessment.
            if(!u.assessment){
                u.assessment=GetTickCount64();
                fleetSample("EMS / custody handoff or carry / waiting for patient");
            }
            return;
        }
        // Injury may hide the cuff flag. Preserve first aid in that case,
        // but never take over tasks on a stored reference alone.
        const bool confirmedCuffs=inCustody && IS_PED_CUFFED(patient) && !IS_ENTITY_A_MISSION_ENTITY(patient);
        const auto pose=posture(patient);
        const bool down=downOnGround(patient) || pose==Posture::Prone;
        // A missing/streaming skeleton used to count as a standing patient.
        // Sample once per assessment and require positive evidence after a collapse.
        // Test 27: the on-foot flag can stay false for someone standing outside a car.
        const bool mobile=!down && (!u.treatedDown || (Escort::outsideVehicle(patient) && pose==Posture::Upright));
        const int previous=vh::invoke<int>(health,patient);
        // 0.8.1: one upright look ended care, and the patient needed EMS again within a second.
        // Finish only after a second look 3 s later, with no health lost in between.
        auto steady=[&]{
            const auto now=GetTickCount64();
            const bool first=!uprightBefore || previous<u.uprightHealth;
            if(!first && now-uprightBefore<3000){u.uprightSince=uprightBefore;return false;}
            const int reading=vh::invoke<int>(health,patient);
            char look[96];
            sprintf_s(look,"EMS / upright check %d of 2 / health %d -> %d / medic %d",first?1:2,previous,reading,medic);
            fleetSample(look);
            if(!first)return true;
            u.uprightSince=now;u.uprightHealth=reading;u.nextTask=now+3000;
            if(confirmedCuffs && u.treatedDown)holdCuffedSubject(now); // they could walk off before the second look
            return false;
        };
        if(!u.medicalAssignment && mobile && u.beforeAid>=0 && !u.accidentCar.valid() &&
           previous>u.beforeAid && !injured(patient,false)){
            if(steady()){reportUnit(L"EMS patient is mobile.");u.aided=true;}
            return;
        }
        if(u.beforeAid<0 && mobile && !injured(patient,false)){
            reportUnit(L"EMS found the patient recovered.");
            u.aided=true;
            return;
        }
        if(!u.medicalAssignment && distance(position(patient),u.scene)>25.f){
            reportUnit(L"Patient left the scene. Recovery unconfirmed.");u.unavailable=true;return;
        }
        if(u.medicalAssignment && medicalScene.targetFor(u.medicalAssignment,u.shiftId)!=patient) return;
        // The officer can seat a patient in a car this assignment did not start with. Treat them
        // there, and keep accidentCar for the crash passengers still queued.
        auto seatCar=u.accidentCar;
        if(seatedInCustody(patient)){
            const auto held=GET_VEHICLE_PED_IS_USING(patient,FALSE);
            if(seatedIn(patient,held))seatCar=held;
        }
        if(!closeTo(patient,u.crew,seatCar.valid()?3.5f:2.1f)) {
            const auto now=GetTickCount64();
            const float range=distance(position(u.crew),position(patient));
            if(footRouteBlocked(u,range,now)){
                reportUnit(L"EMS could not reach the patient on foot.");
                u.unavailable=true;return;
            }
            // Observe arrival every second without restarting the walk task.
            if(now>=u.nextApproach){
                vh::invoke<void>(approach,u.crew,patient,16000,1.5f,2.1f);
                u.nextApproach=now+10000;
            }
            return;
        }
        if(u.beforeAid<0){
            u.beforeAid=previous;u.treatedDown|=down;u.assessment=GetTickCount64();
            TASK_TURN_PED_TO_FACE_ENTITY(u.crew,patient,1200,0.f,0.f,0.f);
            u.nextTask=GetTickCount64()+6000; // time beside the patient before any aid
            reportUnit(L"Paramedic at the patient. Assessing injuries.");
            return;
        }
        u.treatedDown|=down;
        const bool inSeat=seatCar.valid() && seatedIn(patient,seatCar);
        // Custody owns a prisoner's seat and would reclaim it after every exit. Treat them where they sit.
        const bool secured=inSeat && seatedInCustody(patient);
        if(!inSeat && u.treatedDown && !down && !mobile)return;
        if(inSeat && !secured && u.exitRequested){
            if(GetTickCount64()-u.exitRequested>=15000){
                reportUnit(L"EMS could not confirm the occupant got out. Check the vehicle.");
                u.unavailable=true;
            }
            return;
        }
        const int maximum=vh::invoke<int>(maxHealth,patient,FALSE);
        if(maximum<=0 || IS_ENTITY_DEAD(patient))return;
        if(inSeat && GET_ENTITY_SPEED(seatCar)>1.f)return;
        // A retry on an already healed but still prone patient needs a task
        // change, not another health write.
        if(down && !u.nextRevive && previous>=maximum && !inSeat && !downOnGround(patient))
            u.nextRevive=GetTickCount64();
        // 0.6.0 KL-STAB: 1-2 HP losses after a confirmed revive re-ran it, pushing
        // the reset past the timeout. Top those up. Dying, fatal or a >10% loss
        // is a real re-collapse and is revived again below.
        const bool minorLoss=down && u.lastAid && !inSeat && previous<maximum && previous*10>=maximum*9 &&
            !IS_PED_DEAD_OR_DYING(patient,FALSE) && vh::runtime.exists(0xA912A57F27C6BAF8ull) &&
            !vh::invoke<bool>(0xA912A57F27C6BAF8ull,patient);
        if(minorLoss){
            if(!u.minorLosses++){
                char loss[112];
                sprintf_s(loss,"EMS / minor loss after revive / health %d of %d / topped up, recovery kept",previous,maximum);
                fleetSample(loss);
            }
            vh::invoke<void>(heal,patient,maximum,Entity{},FALSE,FALSE);
        }
        if(down && u.nextRevive && (previous>=maximum || minorLoss) && !inSeat){
            // A successful health write is not evidence that the patient got
            // up. Avoid interrupting the recovery window with another revive.
            // Series X caf5431c:01095d and 01099c use the same injured actor
            // for REVIVE_INJURED_PED and TASK_GO_TO_ENTITY in separate branches.
            if(GetTickCount64()<u.nextRevive)return;
            if(!u.recoveryLogged){
                char note[152];
                sprintf_s(note,"EMS / health restored / dying %d / fatal %d / ragdoll %d / on foot %d / restrained %d / medic %d / owned cuffs %d",
                    int(IS_PED_DEAD_OR_DYING(patient,FALSE)),
                    vh::runtime.exists(0xA912A57F27C6BAF8ull)?int(vh::invoke<bool>(0xA912A57F27C6BAF8ull,patient)):-1,
                    vh::runtime.exists(0xA7E3A4AAB81B1688ull)?int(vh::invoke<bool>(0xA7E3A4AAB81B1688ull,patient)):-1,
                    int(IS_PED_ON_FOOT(patient)),int(hasCustodyRestraint(patient)),medic,int(confirmedCuffs));
                fleetSample(note);u.recoveryLogged=true;
                sprintf_s(note,"EMS / recovery checks / scene actor %d / current suspect %d / mission %d / reset eligible %d / speed %.2f",
                          int(isIncidentPed(patient)),int(patient==suspect),int(IS_ENTITY_A_MISSION_ENTITY(patient)),
                          int(resettablePatient(patient)),GET_ENTITY_SPEED(patient));
                fleetSample(note);
            }
            // Fled holds no order, clip or cuffs. Still yield to any carry, grip or arrest.
            const bool fledPatient=fledScenePatient(patient) && me==officer && unclaimedAtRest(patient,me);
            if(u.recoveryReset || patient==me ||
               (!confirmedCuffs && ((patient==suspect && !fledPatient) || hasCustodyRestraint(patient))) ||
               !Escort::outsideVehicle(patient) || GET_VEHICLE_PED_IS_USING(patient,FALSE).valid() ||
               Escort::occupiedElsewhere(patient))return;
            const bool ragdoll=vh::runtime.exists(0xA7E3A4AAB81B1688ull) &&
                vh::invoke<bool>(0xA7E3A4AAB81B1688ull,patient);
            if(inCustody && !ragdoll)return; // Never issue an approach or wander task to a prisoner.
            if(ragdoll){
                // Test 23: two patients stayed in active ragdoll at full health.
                // Never request a step during physics. Only reset a stationary
                // actor after the revive grace plus four more seconds.
                if(IS_PED_DEAD_OR_DYING(patient,FALSE) || !vh::runtime.exists(0xA912A57F27C6BAF8ull) ||
                   vh::invoke<bool>(0xA912A57F27C6BAF8ull,patient) || !resettablePatient(patient) ||
                   !vh::runtime.exists(gettingUp) || !vh::runtime.exists(Escort::attachedAny) ||
                   !(GET_ENTITY_SPEED(patient)<.15f))return;
                const auto at=position(patient);
                const auto now=GetTickCount64();
                if(!observedSince || !(distance(u.ragdollPosition,at)<.25f)){
                    u.ragdollSince=now;u.ragdollPosition=at;return;
                }
                if(now-observedSince<4000){u.ragdollSince=observedSince;return;}
            }else if(downOnGround(patient))return;
            if(!ragdoll && !u.recoveryStep && vh::runtime.exists(approach)){
                u.recoveryStep=true;u.recoveryCheck=GetTickCount64()+4000;
                vh::invoke<void>(approach,patient,u.crew,3000,.8f,1.f);
                fleetSample("EMS / health restored but prone / requested one step toward medic");
            }else if((ragdoll || (u.recoveryCheck && GetTickCount64()>=u.recoveryCheck)) &&
                     resettablePatient(patient) && vh::runtime.exists(gettingUp) &&
                     vh::runtime.exists(Escort::clearNow) && vh::runtime.exists(0xD8B095E444631F88ull) &&
                     !rising() && (ragdoll || lyingDown(patient))){
                // Graceful clear + a step left both Test 21 casualties prone.
                // Escalate once, then wait for pose proof.
                u.recoveryCheck=0;u.recoveryReset=true;u.lastAid=GetTickCount64();
                vh::invoke<void>(Escort::clearNow,patient,FALSE,FALSE);
                if(!inCustody && (fledPatient || isIncidentPed(patient))){
                    fleetSample("EMS / scene patient reset once / awaiting upright pose");return;
                }
                if(inCustody){
                    fleetSample("EMS / stationary cuffed patient / reset once / awaiting upright pose");
                    return;
                }
                if(exists(patient) && !IS_ENTITY_DEAD(patient) && !rising() && !downOnGround(patient) &&
                   Escort::outsideVehicle(patient) && lyingDown(patient))
                    TASK_WANDER_STANDARD(patient,1.f,0);
                fleetSample(ragdoll?"EMS / stationary ragdoll / reset ambient patient task once":
                                     "EMS / still prone after step / reset ambient patient task once");
            }
            return;
        }
        if(down && GetTickCount64()>=u.nextRevive && vh::runtime.exists(revive)){
            const bool firstAid=!u.nextRevive;
            u.nextRevive=GetTickCount64()+5000;
            // Clear the incapacitation behavior once. Repeated task clears
            // interrupt the native recovery and vehicle exit animations.
            if(patient!=me && !inSeat && (!inCustody || confirmedCuffs)){
                if(firstAid)CLEAR_PED_TASKS(patient,TRUE,FALSE);
                if(vh::runtime.exists(0x31DD415D8CC3782Bull))vh::invoke<void>(0x31DD415D8CC3782Bull,patient);
            }
            if(IS_ENTITY_DEAD(patient))return;
            // Revive while the game still sees an injured subject. A full
            // health bar alone did not clear the prone state on Test 11.
            vh::invoke<void>(revive,patient);
            if(!exists(patient) || IS_ENTITY_DEAD(patient))return;
            if(vh::invoke<int>(health,patient)<maximum)vh::invoke<void>(heal,patient,maximum,Entity{},FALSE,FALSE);
            u.lastAid=GetTickCount64();
            char aid[130];
            sprintf_s(aid,"EMS / native treatment / health %d -> %d of %d / seated %d / medic %d",previous,vh::invoke<int>(health,patient),maximum,int(inSeat),medic);
            fleetSample(aid);
        }else if(previous<maximum && (!down || !vh::runtime.exists(revive))){
            // Someone hurt again within the revive spacing stays below maximum, so the
            // next revive is still due. Topping them up here left them down at full health.
            vh::invoke<void>(heal,patient,maximum,Entity{},FALSE,FALSE);
            u.lastAid=GetTickCount64(); // else a medical call reads the full health as a recovery without EMS
        }
        if(!exists(patient) || IS_ENTITY_DEAD(patient) || rising())return;
        if(u.accidentCar.valid() && patient!=me && !secured){
            if(seatedIn(patient,u.accidentCar)){
                if(GET_ENTITY_SPEED(u.accidentCar)>1.f)return;
                if(!u.exitRequested){
                    u.exitRequested=GetTickCount64();
                    TASK_LEAVE_VEHICLE(patient,u.accidentCar,0,{},0,0);
                    reportUnit(L"EMS assisting the occupant out of the vehicle.");
                }
                return;
            }
            // As for mobile above: the on-foot flag can stay false outside the car.
            if(!Escort::outsideVehicle(patient) || down)return;
        }
        if((mobile || (secured && !down)) && (vh::invoke<int>(health,patient)>u.beforeAid || (u.treatedDown && previous>=maximum)) && !IS_ENTITY_DEAD(patient) && !downOnGround(patient) && steady()) {
            u.aided=true;
            if(u.medicalAssignment) medicalScene.confirmTreatment(patient,u.medicalAssignment,u.shiftId,u.treatedDown?0:u.beforeAid);
            reportUnit(u.treatedDown?L"EMS revived the patient. Vital signs confirmed.":L"EMS treated the patient. Health improvement confirmed.");
        }
    }
    static void driveOut(Unit& u,Ped driver,ULONGLONG now){
        const char* const service=types[u.kind].action==Action::RequestGround?"Backup":"EMS";
        // Undo the arrival halt before issuing either exit task.
        if(vh::runtime.exists(0x0225E7D183F9CCF4ull))vh::invoke<void>(0x0225E7D183F9CCF4ull,u.car);
        FlightDrive::releaseControls(u.car);
        const bool retry=u.phase==Phase::Departing;
        const auto from=position(u.car);
        Vector3 exit=u.returnPoint;
        float course=0;
        // A wander task can leave a boarded crew parked off the road.
        // Aim for a street ahead, then try the original approach if stalled.
        const auto ahead=GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(u.car,{0,38.f,0,0});
        Vector3 lane{};
        if(!retry && roadPoint(ahead,lane,course,18.f) && distance(from,lane)>20.f)exit=lane;
        // A return route may point straight back into the same blockage.
        // After two stationary orders try a different reachable street node.
        bool alternate=false;
        if(retry && u.exitOrders>=2){
            const float side=u.exitOrders%2?1.f:-1.f;
            for(float s:{side,-side}){
                const auto probe=GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(u.car,{s*32.f,18.f,0,0});
                if(roadPoint(probe,lane,course,15.f) && distance(from,lane)>20.f &&
                   distance(lane,u.lastExit)>10.f && std::abs(lane.z-from.z)<3.f){
                    exit=lane;alternate=true;break;
                }
            }
        }
        if(distance(from,exit)>18.f && gps::validDestination({exit.x,exit.y,exit.z})){
            vh::invoke<void>(0x9A6288581D5D55D0ull,driver,u.car,exit,12.f,0,
                             vh::invoke<uint64_t>(modelOf,u.car),786468,4.f,0.f);
            u.lastExit=exit;
            fleetSample((std::string(service)+(alternate?" / stalled / alternate street":retry?" / stalled / route back to approach":" / crew seated / driving to road")).c_str());
        }else{
            TASK_VEHICLE_DRIVE_WANDER(driver,u.car,13.f,786603,FALSE);
            fleetSample((std::string(service)+" / no distant road target / wander").c_str());
        }
        char route[160];
        sprintf_s(route,"%s / exit order %u / moved %.1f / speed %.1f / target distance %.1f / seats %d %d",
                  service,++u.exitOrders,retry?distance(from,u.departPoint):0.f,GET_ENTITY_SPEED(u.car),distance(from,exit),
                  int(GET_PED_IN_VEHICLE_SEAT(u.car,-1)==driver),int(GET_PED_IN_VEHICLE_SEAT(u.car,0)==(u.driverIsPartner?u.crew:u.partner)));
        fleetSample(route);
        u.nextDrive=now+6500;
    }
    static void departure(Unit& u,Ped me,ULONGLONG now){
        const auto driver=u.driverIsPartner?u.partner:u.crew,other=u.driverIsPartner?u.crew:u.partner;
        if(u.phase==Phase::Departing){
            if(vh::runtime.exists(0xAADF1C2C629B28BFull) && distance(position(u.car),u.departPoint)>=14.f){
                vh::invoke<void>(0xAADF1C2C629B28BFull,u.crew,FALSE);
                vh::invoke<void>(0xAADF1C2C629B28BFull,u.partner,FALSE);
            }
            // Release the actual moving crew to traffic instead of visibly deleting a parked ambulance.
            if(distance(position(u.car),u.departPoint)<14.f){
                if(now>=u.nextDrive && GET_ENTITY_SPEED(u.car)<1.f && GET_PED_IN_VEHICLE_SEAT(u.car,-1)==driver){
                    driveOut(u,driver,now);
                }
                return;
            }
            if(!vh::runtime.exists(0xC9AB631CDA6A22BDull))return;
            if(GET_PED_IN_VEHICLE_SEAT(u.car,-1)!=driver || GET_PED_IN_VEHICLE_SEAT(u.car,0)!=other)return;
            TASK_VEHICLE_DRIVE_WANDER(driver,u.car,13.f,786603,FALSE);
            // 4a01380e:023cdb..023cff keeps the driver's new task through release.
            if(vh::runtime.exists(0xF043FD1068E2C789ull))vh::invoke<void>(0xF043FD1068E2C789ull,driver,TRUE);
            u.marker.update("",{},"blip_style_mission");
            for(Ped member:{driver,other}){
                if(vh::runtime.exists(blockAmbientEvents))vh::invoke<void>(blockAmbientEvents,member,FALSE);
                vh::invoke<void>(0xC9AB631CDA6A22BDull,&member);
            }
            SET_VEHICLE_AS_NO_LONGER_NEEDED(reinterpret_cast<Any>(&u.car));
            u={};reportUnit(L"EMS departed with both paramedics aboard.");return;
        }
        if(GET_PED_IN_VEHICLE_SEAT(u.car,-1)==driver && GET_PED_IN_VEHICLE_SEAT(u.car,0)==other){
            if(!vh::runtime.exists(0x62CC82FFB7FEBD6Aull))return;
            signal(u.car,false);
            driveOut(u,driver,now);
            u.phase=Phase::Departing;u.expires=now+45000;u.departPoint=position(u.car);return;
        }
        if(GET_ENTITY_SPEED(u.car)>1.f || !vh::runtime.exists(0xB92F63573DF1AF55ull))return;
        auto board=[&](Ped p,int seat){
            auto& next=u.nextBoard[seat+1];
            if(now<next)return;
            if(!exists(p) || GET_PED_IN_VEHICLE_SEAT(u.car,seat)==p || !IS_VEHICLE_SEAT_FREE(u.car,seat) || p==me)return;
            const float range=distance(position(p),position(u.car));
            if(now-u.boardSince>=30000 && range<=3.5f){
                SET_PED_INTO_VEHICLE(p,u.car,seat);next=now+4000;
            }else if(next && range>6.f){
                // Approach separately. A passenger reaching the ambulance no
                // longer waits for the driver's 21-second retry to expire.
                vh::invoke<void>(approach,p,u.car,9000,2.f,2.f);
                next=now+static_cast<ULONGLONG>(std::clamp((range-3.f)*500.f,2000.f,9000.f));
            }else{
                vh::invoke<void>(0xB92F63573DF1AF55ull,p,u.car,10000,seat,1.8f,1);
                next=now+10500;
            }
        };
        board(driver,-1);board(other,0);
    }
    static bool leavingScene(const Unit& u){return u.phase==Phase::Boarding || u.phase==Phase::Departing;}
    // Explicit dismissal only. Anything else about the unit in doubt keeps the immediate cleanup.
    static bool canDriveAway(const Unit& u,unsigned generation,ULONGLONG now){
        return types[u.kind].action==Action::RequestGround && u.car.valid() && u.shiftId==generation &&
            sameShift(generation) && now<u.expires && exists(u.car) && !IS_ENTITY_DEAD(u.car) &&
            exists(u.crew) && !IS_PED_DEAD_OR_DYING(u.crew,FALSE);
    }
    static bool passengerAboard(const Unit& u){
        const int seats=GET_VEHICLE_MAX_NUMBER_OF_PASSENGERS(u.car);
        if(seats<0 || seats>64)return true;
        for(int seat=0;seat<seats;++seat)
            if(!IS_VEHICLE_SEAT_FREE(u.car,seat) && GET_PED_IN_VEHICLE_SEAT(u.car,seat)!=u.crew &&
               (!u.partner.valid() || GET_PED_IN_VEHICLE_SEAT(u.car,seat)!=u.partner))return true;
        return false;
    }
    static void dismissGround(Unit& u,ULONGLONG now){
        const bool driving=GET_PED_IN_VEHICLE_SEAT(u.car,-1)==u.crew;
        // The next drive order replaces the current one. Never clear a driver's task on the road.
        if(driving)u.fight.tasked=false;
        const bool fighting=u.combatTarget.valid() && u.fight.tasked;
        stopCombat(u,"dismissed",now);
        if(!driving && !fighting && IS_PED_ON_FOOT(u.crew))CLEAR_PED_TASKS(u.crew,TRUE,FALSE);
        u.marker.update("",{},"blip_style_mission");
        u.contactMarker.update("",{},"blip_style_objective");
        u.focus={};u.threat={};u.approachTarget={};u.pursuitCar={};
        if(driving)signal(u.car,false);
        u.phase=Phase::Boarding;u.boardSince=now;u.expires=now+75000;
        u.nextBoard[0]=u.nextBrake=0;
        fleetSample(driving?"Backup / dismissed / officer driving away":"Backup / dismissed / officer returning to the car");
        groundDeparture(u,now);
    }
    // As the ambulance: give the moving officer and their car back to traffic.
    static bool releaseGround(Unit& u){
        if(!vh::runtime.exists(0xC9AB631CDA6A22BDull))return false;
        if(vh::runtime.exists(0x0225E7D183F9CCF4ull))vh::invoke<void>(0x0225E7D183F9CCF4ull,u.car);
        TASK_VEHICLE_DRIVE_WANDER(u.crew,u.car,13.f,786603,FALSE);
        FlightDrive::keep(u.crew,true);
        if(vh::runtime.exists(blockAmbientEvents))vh::invoke<void>(blockAmbientEvents,u.crew,FALSE);
        vh::invoke<void>(0xC9AB631CDA6A22BDull,&u.crew);
        SET_VEHICLE_AS_NO_LONGER_NEEDED(reinterpret_cast<Any>(&u.car));
        if(exists(u.helmetLender))vh::invoke<void>(0xC9AB631CDA6A22BDull,&u.helmetLender); // deleting it could take the helmet off in view
        u={};fleetSample("Backup / departed / released to traffic");
        reportUnit(L"Patrol backup departed.");return true;
    }
    // Time limit reached while the officer is still under way. Never delete a moving driver.
    static bool stillDriving(const Unit& u){
        return exists(u.car) && !IS_ENTITY_DEAD(u.car) && exists(u.crew) && !IS_PED_DEAD_OR_DYING(u.crew,FALSE) &&
            GET_PED_IN_VEHICLE_SEAT(u.car,-1)==u.crew && GET_ENTITY_SPEED(u.car)>1.f;
    }
    static void groundDeparture(Unit& u,ULONGLONG now){
        const auto atWheel=GET_PED_IN_VEHICLE_SEAT(u.car,-1);
        const bool driving=atWheel==u.crew;
        if(passengerAboard(u)){
            // Let the player or a prisoner out first. Never drive off with them.
            const float speed=GET_ENTITY_SPEED(u.car);
            if(driving && speed>1.f && now>=u.nextBrake){
                BRING_VEHICLE_TO_HALT(u.car,std::clamp(speed*1.4f,4.f,28.f),4500,FALSE,FALSE);u.nextBrake=now+2500;
            }
            return;
        }
        if(driving){
            if(u.phase!=Phase::Departing){
                if(!vh::runtime.exists(0x62CC82FFB7FEBD6Aull))return;
                driveOut(u,u.crew,now);
                u.phase=Phase::Departing;u.departPoint=position(u.car);
                u.expires=(std::min)(now+45000,u.boardSince+120000); // Total limit, even after a second boarding.
            }else if(distance(position(u.car),u.departPoint)>=14.f)releaseGround(u);
            else if(now>=u.nextDrive && GET_ENTITY_SPEED(u.car)<1.f)driveOut(u,u.crew,now);
            return;
        }
        u.phase=Phase::Boarding;
        // Someone else at the wheel keeps the car. The time limit then ends the assignment.
        const auto riding=GET_VEHICLE_PED_IS_USING(u.crew,FALSE);
        if(atWheel.valid() || (riding.valid() && riding!=u.car) || downOnGround(u.crew) ||
           GET_ENTITY_SPEED(u.car)>1.f || !IS_VEHICLE_SEAT_FREE(u.car,-1) ||
           !vh::runtime.exists(0xB92F63573DF1AF55ull) || now<u.nextBoard[0])return;
        const float range=distance(position(u.crew),position(u.car));
        if(now-u.boardSince>=30000 && range<=3.5f){
            SET_PED_INTO_VEHICLE(u.crew,u.car,-1);u.nextBoard[0]=now+4000;
        }else if(u.nextBoard[0] && range>6.f){
            vh::invoke<void>(approach,u.crew,u.car,9000,2.f,2.f);
            u.nextBoard[0]=now+static_cast<ULONGLONG>(std::clamp((range-3.f)*500.f,2000.f,9000.f));
        }else{
            vh::invoke<void>(0xB92F63573DF1AF55ull,u.crew,u.car,10000,-1,1.8f,1);
            u.nextBoard[0]=now+10500;
        }
    }
    static bool watchable(const Unit& u,unsigned generation,ULONGLONG now){
        return u.car.valid() && types[u.kind].action==Action::RequestGround && u.phase==Phase::Working &&
            u.shiftId==generation && now<u.expires;
    }
    // Between the 500 ms ticks: shots, surrender and lost sight for ground officers already working
    // on foot. A shooting flag may last one frame, so read it every call and the rest every 50 ms.
    void watchFire(Ped me,bool duty,unsigned generation,ULONGLONG now){
        if(!duty || watchMissing || now>=nextTick)return;
        if(std::none_of(units.begin(),units.end(),[&](const Unit& u){return watchable(u,generation,now);}) ||
           !sameShift(generation))return;
        try{
            if(!exists(me) || !vh::runtime.exists(pedShooting) || groundPursuit(me).driver.valid())return;
            bool check=now>=nextWatch;
            if(check)nextWatch=now+50;
            else for(auto p:withIncidentPeds(trafficStop.driver,suspect))
                if(exists(p) && vh::invoke<bool>(pedShooting,p)){check=true;break;}
            for(auto& u:units){
                if(!watchable(u,generation,now) || !exists(u.car) || IS_ENTITY_DEAD(u.car) || !exists(u.crew) ||
                   IS_PED_DEAD_OR_DYING(u.crew,FALSE) || !IS_PED_ON_FOOT(u.crew))continue;
                if(check || (u.fight.tasked && !u.fight.fired && vh::invoke<bool>(pedShooting,u.crew)))engage(u,me,now);
            }
        }catch(const vh::Missing&){
            watchMissing=true;fleetSample("Backup / fast shot watch unavailable / 500 ms checks only");
        }
    }
    // Finding 8, log only: a shot by a backup officer, the order they had, their target and who had fired before it.
    void logShots(Ped me,bool duty,unsigned generation,ULONGLONG now){
        const auto ours=[&](const Unit& u){
            return u.car.valid() && types[u.kind].action==Action::RequestGround && u.shiftId==generation && exists(u.crew);
        };
        if(!duty || !exists(me) || !vh::runtime.exists(pedShooting))return; // shots before the request count too
        const auto shooting=[](Ped p){return exists(p) && vh::invoke<bool>(pedShooting,p);};
        const auto people=withIncidentPeds(trafficStop.driver,suspect);
        if(std::any_of(people.begin(),people.end(),shooting))subjectShot=now;
        if(shooting(me))playerShot=now;
        for(auto& u:units){
            if(!ours(u) || !shooting(u.crew))continue;
            const auto fights=[&](Ped p){return exists(p) && vh::runtime.exists(pedInCombat) && vh::invoke<bool>(pedInCombat,u.crew,p);};
            const auto target=std::find_if(people.begin(),people.end(),fights);
            const char* order=u.fight.tasked?"combat":u.phase==Phase::EnRoute?
                (!u.pursuitCar.valid()?"drive":u.ahead.valid()?"line":u.followingVehicle?"follow":"chase"):u.approachTarget.valid()?"approach":"none";
            const auto ago=[&](ULONGLONG at){return at?static_cast<long long>(now-at):-1ll;};
            char line[200];
            sprintf_s(line,"Backup / officer shot / order %s / phase %d / on foot %d / target %s / gap %.1f m / subject shot %lld ms ago / player shot %lld ms ago",
                order,int(u.phase),int(IS_PED_ON_FOOT(u.crew)!=0),target!=people.end()?"subject":fights(me)?"player":"unknown",
                target!=people.end()?distance(position(u.crew),position(*target)):-1.f,ago(subjectShot),ago(playerShot));
            combatNote(u,CombatNote::Shot,line,now);
        }
    }
    // 0.8.1: an ambulance used its whole limit without arriving, and nothing showed where it was held up.
    static void logRoute(const Unit& u,const Spec& s,const char* what,ULONGLONG now){
        const auto at=position(u.car);
        char line[210];
        sprintf_s(line,"%ls / %s / phase %d / to curb %.1f m / best %.1f m / to scene %.1f m / height %.1f m / speed %.1f / last closer %llu ms ago",
            s.name,what,int(u.phase),distance(at,u.curb),u.routeBest,distance(at,u.scene),at.z-u.scene.z,GET_ENTITY_SPEED(u.car),
            u.lastProgress?now-u.lastProgress:0ull);
        fleetSample(line);
    }
    void tick(Unit& u,const Spec& s,Ped me,ULONGLONG now) {
        if(s.action==Action::RequestGround && leavingScene(u)){groundDeparture(u,now);return;}
        if(s.action==Action::RequestEMS && u.phase!=Phase::Boarding && u.phase!=Phase::Departing && !u.aided && !u.unavailable){
            // A marked patient can recover during assessment. That closes the
            // assignment without this crew having administered treatment.
            const bool closed=u.medicalAssignment && medicalScene.targetFor(u.medicalAssignment,u.shiftId)!=u.focus;
            if(closed || !exists(u.focus) || IS_ENTITY_DEAD(u.focus)){
                char lost[80];
                sprintf_s(lost,"EMS / patient lost / closed %d / exists %d / dead %d",
                    int(closed),int(exists(u.focus)),int(exists(u.focus) && IS_ENTITY_DEAD(u.focus)));
                fleetSample(lost);
                if(nextPatient(u,me,now))return;
                reportUnit(L"Patient unavailable or medical call closed.");
                if(u.phase==Phase::EnRoute){finish(u);return;}
                u.unavailable=true;
                if(u.phase!=Phase::Working)returnMedics(u,now);
            }else if(u.phase==Phase::Working && treatmentTimeout(u,now)){
                u.unavailable=true;
            }
        }
        if(s.action==Action::RequestGround)checkPatrolFinish(u,now);
        // A preset can finish streaming after the initial successful fit.
        if(u.checkMarkingsAt && now>=u.checkMarkingsAt && u.markings && closeTo(me,u.car,180.f)){
            u.checkMarkingsAt=0;
            u.markings=serviceTrim(u.car,s.action,u.patrolKit);
            if(u.patrolKit)logPatrolKit(u,false);
            if(!u.markings){
                u.trimRetries=0;u.nextTrim=now+1000;
                fleetSample("Responder / markings lost during streaming / queued repair");
            }
        }
        if(!u.markings && u.trimRetries<5 && now>=u.nextTrim && closeTo(me,u.car,180.f)){
            u.nextTrim=now+2500;++u.trimRetries;
            if(::fleet::hasAppearance(u.car))u.markings=serviceTrim(u.car,s.action,u.patrolKit);
            if(u.patrolKit && (u.markings || u.trimRetries==5))logPatrolKit(u,false);
            if(u.markings && u.phase==Phase::EnRoute && s.action!=Action::RequestAir)signal(u.car,true);
            if(!u.markings && u.trimRetries==5)reportUnit(std::wstring(s.name)+L" is responding. Vehicle livery could not be confirmed.");
        }
        if(twoPerson(s.action) && (!exists(u.partner) || IS_ENTITY_DEAD(u.partner))){
            finish(u);reportUnit(std::wstring(s.name)+L" lost part of its crew. Request a replacement.");return;
        }
        if(s.action==Action::RequestEMS && !u.reportedContact && vh::runtime.exists(0xAADF1C2C629B28BFull)){
            vh::invoke<void>(0xAADF1C2C629B28BFull,u.crew,TRUE);
            vh::invoke<void>(0xAADF1C2C629B28BFull,u.partner,TRUE);
            u.reportedContact=true;
        }
        if(twoPerson(s.action) && (u.phase==Phase::Working || u.phase==Phase::Parking) && now>=u.nextSirenCheck){
            u.nextSirenCheck=now+2000;
            if(vh::runtime.exists(PatrolSiren::lights) && !vh::invoke<bool>(PatrolSiren::lights,u.car))
                signal(u.car,true,false);
        }
        if(twoPerson(s.action) && u.phase==Phase::Working){
            u.contactMarker.update(s.action==Action::RequestEMS?"Paramedic":"Firefighter",position(u.crew),"blip_style_objective",false,nullptr,true);
            // The unit's limit runs from assignment. A long walk could use it up and remove
            // both medics mid-treatment. The per-patient limit (60 s) ends care instead.
            if(s.action==Action::RequestEMS)
                for(const Assignment* task:{static_cast<const Assignment*>(&u),static_cast<const Assignment*>(&u.second)})
                    if(task->focus.valid() && task->assessment && !task->aided && !task->unavailable)
                        u.expires=(std::max)(u.expires,task->assessment+75000);
            if(IS_PED_ON_FOOT(u.partner)){
                if(s.action==Action::RequestEMS)supportPatient(u,me,now);
            }else if(GET_ENTITY_SPEED(u.car)<1.f && now>=u.nextPartnerExit){
                TASK_LEAVE_VEHICLE(u.partner,u.car,0,{},0,0);u.nextPartnerExit=now+4000;
            }
        }
        auto point=position(u.car);
        auto markerName=std::string(s.marker);
        if(u.patrolNumber)markerName+=" 17A"+std::to_string(u.patrolNumber);
        u.marker.update(markerName.c_str(),point,"blip_style_friendly",false,icon(s.action),true,colorFriendly);
        if(s.action==Action::RequestAir) {
            if(GET_PED_IN_VEHICLE_SEAT(u.car,-1)!=u.crew) {finish(u);reportUnit(L"Air support lost the pilot.");return;}
            if(!launched(u,point,now))return;
            const auto subject=airTarget(me);
            bool sight=false;
            if(subject!=me && closeTo(u.car,subject,300.f) && point.z-position(subject).z>8.f){
                sight=HAS_ENTITY_CLEAR_LOS_TO_ENTITY(u.crew,subject,TRUE,FALSE);
                if(!sight && !IS_PED_ON_FOOT(subject)){
                    const auto vehicle=GET_VEHICLE_PED_IS_USING(subject,FALSE);
                    sight=exists(vehicle) && GET_PED_IN_VEHICLE_SEAT(vehicle,-1)==subject &&
                        HAS_ENTITY_CLEAR_LOS_TO_ENTITY(u.car,vehicle,TRUE,FALSE);
                }
            }
            if(sight)u.lastSighting=now;
            else if(subject!=me && subject==u.focus && u.visual && now-u.lastSighting<=4000)sight=true;
            // Someone on the run is followed until they are caught or have escaped: only the marker needs a clear view.
            const auto target=sight || (subject!=me && (subject==activeRunner() || (u.lastSighting && subject==u.focus && now-u.lastSighting<20000) || closeTo(me,subject,250.f)))?subject:me;
            if(target!=u.focus || now>=u.nextTask) {
                u.focus=target; u.nextTask=now+8000;
                vh::invoke<void>(chase,u.crew,target,airOffset);
            }
            const bool overhead=std::hypot(point.x-position(target).x,point.y-position(target).y)<85.f && point.z-position(target).z>10.f;
            if(overhead && u.phase==Phase::EnRoute) {u.phase=Phase::Working;u.expires=now+240000; reportUnit(L"Air support overhead.");}
            if(sight!=u.visual)reportUnit(sight?L"Air unit has the suspect in sight.":L"Air unit lost visual. Searching.");
            u.visual=sight;
            if(sight)u.expires=now+240000;
            const bool blip=sight && !chaseMarked(target); // a chase has its own marker, kept fresh by this sighting
            u.contactMarker.update(blip?"Air unit sighting":"",blip?position(target):Vector3{},"blip_style_objective",false,nullptr,true);
            return;
        }
        if(s.action==Action::RequestEMS && (u.aided || u.unavailable) && u.phase==Phase::Working){
            if(nextPatient(u,me,now))return;
            if(u.second.focus.valid())return;
            returnMedics(u,now);
            if(u.aided)reportUnit(L"EMS clearing. Crew returning to the ambulance.");
        }
        if(u.phase==Phase::Boarding || u.phase==Phase::Departing){departure(u,me,now);return;}
        if(s.action==Action::RequestGround && (u.phase==Phase::Working || u.phase==Phase::Parking)){
            if(groundPursuit(me).driver.valid()){
                // The seat order replaces any order on foot. Forget those, or a
                // driver who bails out next to the officer looks already assigned.
                u.approachTarget={};stopCombat(u,"vehicle pursuit",now);
                if(GET_PED_IN_VEHICLE_SEAT(u.car,-1)==u.crew){
                    // Undo the arrival halt, as the ambulance does before leaving.
                    if(vh::runtime.exists(0x0225E7D183F9CCF4ull))vh::invoke<void>(0x0225E7D183F9CCF4ull,u.car);
                    u.phase=Phase::EnRoute;u.pursuitCar={};signal(u.car,true);
                }else{
                    if(now>=u.nextDrive && IS_VEHICLE_SEAT_FREE(u.car,-1)){
                        vh::invoke<void>(0xB92F63573DF1AF55ull,u.crew,u.car,12000,-1,2.2f,1);
                        u.nextDrive=now+12000;
                    }
                    return;
                }
            }else if(u.phase==Phase::Working && GET_PED_IN_VEHICLE_SEAT(u.car,-1)==u.crew){
                // The pursuit ended while the officer was getting back in. Take
                // the normal exit before giving any order on foot.
                u.phase=Phase::Parking;u.nextTask=0;
            }
        }
        if(u.phase==Phase::EnRoute) {
            if(GET_PED_IN_VEHICLE_SEAT(u.car,-1)!=u.crew) {finish(u);reportUnit(L"Ground response lost its driver.");return;}
            if(now>=u.nextSirenCheck){
                u.nextSirenCheck=now+1000;
                if((vh::runtime.exists(PatrolSiren::lights) && !vh::invoke<bool>(PatrolSiren::lights,u.car)) ||
                   (vh::runtime.exists(PatrolSiren::audio) && !vh::invoke<bool>(PatrolSiren::audio,u.car)))signal(u.car,true);
            }
            Ped pursued{};
            if(s.action==Action::RequestGround) {
                if(pursueDriver(u,me,now)) {u.stoppedSince=0;return;}
                if(u.pursuitCar.valid()) {
                    // Resume the normal escort or park near the officer once the driver leaves.
                    pursued=u.focus;
                    u.pursuitCar={};u.focus=me;u.nextDrive=0;u.lastProgress=0;
                }
                if(GET_ENTITY_SPEED(u.car)>=1.f)u.stoppedSince=0;
                else if(!u.stoppedSince)u.stoppedSince=now;
            }
            // Re-route to the incident after a bail-out even when the officer drives on.
            Ped sceneSubject{};
            if(s.action==Action::RequestGround){
                // Same scene test as the request. Someone it ruled out as too far
                // away must not take over the unit on its first tick. A runner, the
                // driver just pursued and the current subject remain assigned.
                const auto runner=activeRunner(),nearScene=backupSubject(me);
                for(auto subject:withIncidentPeds(runner,trafficStop.driver,suspect)){
                    if(exists(subject) && !IS_PED_DEAD_OR_DYING(subject,FALSE) && !hasCustodyRestraint(subject) &&
                       (subject==runner || subject==nearScene || subject==pursued || subject==u.focus)){
                        sceneSubject=subject;break;
                    }
                }
                if(!sceneSubject.valid())u.needsCurb=false;
                if(sceneSubject.valid() && (u.focus!=sceneSubject || (now>=u.nextDrive && (u.needsCurb || distance(position(sceneSubject),u.scene)>12.f)))){
                    if(u.focus!=sceneSubject)u.stoppedSince=now;
                    u.scene=position(sceneSubject);u.focus=sceneSubject;u.nextDrive=now+4000;
                    float course=0;Vector3 destination{};
                    u.needsCurb=!roadPoint(u.scene,destination,course,42.f);
                    if(!u.needsCurb){
                        u.curb=destination;
                        TASK_VEHICLE_DRIVE_TO_COORD(u.crew,u.car,u.curb,17.f,0,GET_ENTITY_MODEL(u.car),786468,6.f,0.f);
                    }
                    u.startDistance=u.nearestScene=distance(point,u.scene);u.lastProgress=0;u.routeBest=10000.f;
                }
                // A failed probe must not park the crew at the old call or
                // player's curb. Retry while distant, go on foot when close.
                if(u.needsCurb){
                    const bool halted=u.stoppedSince && now-u.stoppedSince>=10000;
                    if(distance(point,u.scene)>(halted?55.f:35.f) || std::abs(point.z-u.scene.z)>5.f)return;
                    u.needsCurb=false;u.curb=point;
                }
            }
            if(s.action==Action::RequestGround && !sceneSubject.valid() && !IS_PED_ON_FOOT(me) && vh::runtime.exists(0xA0CFDBFFF0591B48ull)){
                const auto squad=GET_VEHICLE_PED_IS_USING(me,FALSE);
                if(exists(squad) && squad!=u.car && GET_ENTITY_SPEED(squad)>2.f){
                    if(!u.focus.valid() || now>=u.nextDrive){
                        vh::invoke<void>(0xA0CFDBFFF0591B48ull,u.crew,u.car,squad,-1,23.f,786468,12.f);u.nextDrive=now+9000;u.focus=me;
                    }
                    u.scene=position(me);u.expires=now+120000;return;
                }
            }
            if(s.action==Action::RequestGround && u.focus==me){
                float heading=0;u.scene=position(me);u.focus={};
                if(roadPoint(u.scene,u.curb,heading,42.f))TASK_VEHICLE_DRIVE_TO_COORD(u.crew,u.car,u.curb,14.f,0,GET_ENTITY_MODEL(u.car),786468,6.f,0.f);
                u.startDistance=u.nearestScene=distance(point,u.scene);u.lastProgress=0;u.stoppedSince=now;
            }
            const float sceneRange=distance(point,u.scene);
            u.nearestScene=(std::min)(sceneRange,u.nearestScene);
            // A vehicle following the traffic network can pass parallel to the target curb on a divided road.
            const bool passed=sceneRange<=68.f && std::abs(point.z-u.scene.z)<6.f && u.nearestScene<=60.f &&
                u.startDistance-u.nearestScene>=6.f && sceneRange-u.nearestScene>=.65f;
            const float curbRange=distance(point,u.curb);
            if(curbRange+2.f<u.routeBest || !u.lastProgress){
                // A long route is not a failed one while the car keeps closing on the curb.
                if(s.action==Action::RequestGround && u.lastProgress)u.expires=(std::max)(u.expires,now+60000);
                u.routeBest=curbRange;u.lastProgress=now;u.stuckOrders=0;
            }
            // Each new curb for a moving subject restarts the route clock. A car
            // that has not moved at all is still blocked.
            const bool patrol=s.action==Action::RequestGround;
            const bool halted=patrol && u.stoppedSince && now-u.stoppedSince>=10000;
            const bool stalled=(halted || now-u.lastProgress>=10000) && GET_ENTITY_SPEED(u.car)<1.f;
            // Backup gets a second order early, then the clear lane. In plain view the officer comes on foot from farther off.
            const bool blocked=patrol && !halted && !u.stuckOrders && u.stoppedSince && now-u.stoppedSince>=4000;
            if(patrol && halted && !u.movedUp && sceneRange>55.f && now>=u.nextMoveUp){
                u.nextMoveUp=now+2500;
                if(moveUp(u,s,me,now))return;
            }
            const bool walkable=sceneRange<=(patrol && halted?95.f:55.f) && std::abs(point.z-u.scene.z)<(patrol && halted?8.f:5.f);
            const bool enteringDropoff=u.forecourtRoute && curbRange<=26.f && sceneRange<=65.f && std::abs(point.z-u.scene.z)<5.f;
            const bool medicalRoad=s.action==Action::RequestEMS && !u.forecourtRoute;
            const bool passedDropoff=passed && (!medicalRoad || u.routeBest<=12.f);
            if(curbRange>(medicalRoad?7.f:14.f) && !enteringDropoff && !passedDropoff && !(stalled && walkable)){
                const bool lost=now-u.lastProgress>=(patrol?25000u:40000u); // still driving, never closer
                if(!u.movedUp && now>=u.nextMoveUp && ((stalled && u.stuckOrders && now>=u.nextDrive) || lost)){
                    u.nextMoveUp=now+2500;
                    if(moveUp(u,s,me,now))return;
                }
                if(blocked || (now>=u.nextDrive && (stalled || sceneRange>u.nearestScene+14.f))){
                    if(blocked || stalled)++u.stuckOrders;
                    TASK_VEHICLE_DRIVE_TO_COORD(u.crew,u.car,u.curb,14.f,0,GET_ENTITY_MODEL(u.car),786468,6.f,0.f);
                    u.nextDrive=now+8000;logRoute(u,s,"drive order repeated",now);
                }
                return;
            }
            u.phase=Phase::Parking;u.nextBrake=0;
            if(twoPerson(s.action))signal(u.car,true,false);
            else signal(u.car,false);
        }
        if(u.phase==Phase::Parking) {
            const float speed=GET_ENTITY_SPEED(u.car);
            if(speed>1.f) {
                // Decelerate over stopping distance. Never task a crew member to exit a moving vehicle.
                if(now>=u.nextBrake){BRING_VEHICLE_TO_HALT(u.car,std::clamp(speed*1.4f,4.f,28.f),4500,FALSE,FALSE);u.nextBrake=now+2500;}
                return;
            }
            if(!IS_PED_ON_FOOT(u.crew)) {
                if(now>=u.nextTask) {TASK_LEAVE_VEHICLE(u.crew,u.car,0,{},0,0);u.nextTask=now+3500;}
                return;
            }
            u.phase=Phase::Working;u.nextTask=0;u.expires=now+120000;
            if(s.action==Action::RequestGround && u.patrolNumber)backupTransmission(u.shiftId,u.patrolNumber,false);
            reportUnit(s.action==Action::RequestGround?L"Patrol backup parked. Officer approaching on foot.":std::wstring(s.name)+L" on scene.");
        }
        // Checked every tick, ahead of the scheduled orders. Ending a fight frees the next order at once.
        if(s.action==Action::RequestGround && u.phase==Phase::Working && engage(u,me,now))return;
        if(now>=u.nextTask) {u.nextTask=now+3500;work(u,s.action,me);}
    }
    // The pause menu stops this script but not the clock. Give each unit the lost time back.
    static void holdTimers(Unit& u,ULONGLONG gap,ULONGLONG now){
        auto limit=[&](ULONGLONG& at){if(at)at+=gap;};
        auto since=[&](ULONGLONG& at){if(at)at=(std::min)(at+gap,now);}; // a unit sent during the gap started later
        limit(u.expires);limit(u.fight.armBy);limit(u.fight.fireBy);
        for(auto* at:{&u.lastProgress,&u.movedAt,&u.boardSince,&u.footProgress,&u.footGain,&u.stoppedSince})since(*at);
        for(Assignment* task:{static_cast<Assignment*>(&u),&u.second}){
            limit(task->nextRevive);limit(task->recoveryCheck);
            for(auto* at:{&task->lastFootProgress,&task->assessment,&task->lastAid,&task->ragdollSince,
                          &task->uprightSince,&task->exitRequested})since(*at);
        }
    }
    void update(Ped me,bool duty,unsigned generation) {
        const auto now=GetTickCount64();
        if(duty && now<nextTick) return;
        nextTick=now+500;
        const auto gap=now-std::exchange(lastUpdate,now);
        if(gap>2000 && gap!=now && std::any_of(units.begin(),units.end(),[](const Unit& u){return u.car.valid();})){
            for(auto& u:units)if(u.car.valid())holdTimers(u,gap,now);
            fleetSample("Units / update gap over 2 s / timers held");
        }
        for(auto& u:units) {
            const size_t i=u.kind;
            if(!u.car.valid()) continue;
            try {
                if(!duty || generation!=u.shiftId || !exists(me) || !exists(u.car) || IS_ENTITY_DEAD(u.car) ||
                   !exists(u.crew) || IS_PED_DEAD_OR_DYING(u.crew,FALSE) || now>=u.expires) {
                    if(duty && generation==u.shiftId){
                        if((u.phase==Phase::EnRoute || u.phase==Phase::Parking) && exists(u.car))
                            logRoute(u,types[i],now>=u.expires?"stood down on the way / time limit":"stood down on the way / crew or vehicle lost",now);
                        if(types[i].action==Action::RequestGround && leavingScene(u)){
                            if(stillDriving(u)){
                                // Never drive off with a passenger. Halt first, clean up once stopped.
                                if(passengerAboard(u)){groundDeparture(u,now);continue;}
                                if(releaseGround(u))continue;
                            }
                            fleetSample(now>=u.expires?"Backup / departure timed out":"Backup / officer or car lost while leaving");
                            reportUnit(L"Patrol backup could not drive away. Unit stood down.");
                        }
                        else if(u.phase==Phase::Boarding || u.phase==Phase::Departing){
                            fleetSample(u.phase==Phase::Boarding?"EMS / crew boarding timed out":"EMS / exit route timed out");
                            reportUnit(L"EMS departure blocked. Unit stood down.");
                        }
                        else if(types[i].action==Action::RequestGround && exists(u.crew) && IS_PED_DEAD_OR_DYING(u.crew,FALSE))
                            reportUnit(L"Patrol backup officer down. Request another unit.");
                        else if(types[i].action==Action::RequestGround && u.phase==Phase::Working && !u.reportedContact)
                            reportUnit(L"Backup officer could not reach you on foot. Unit stood down.");
                        else if(types[i].action==Action::RequestEMS && u.phase==Phase::Working && !u.aided)
                            reportUnit(L"EMS could not confirm patient recovery.");
                        else if(types[i].action==Action::RequestAir && now<u.expires){
                            char line[128];
                            sprintf_s(line,"Air support / lost / aircraft %d wrecked %d / pilot %d down %d",int(exists(u.car)),
                                int(exists(u.car) && IS_ENTITY_DEAD(u.car)),int(exists(u.crew)),int(exists(u.crew) && IS_PED_DEAD_OR_DYING(u.crew,FALSE)));
                            fleetSample(line);
                            reportUnit(L"Air support is down. Request another unit.");
                        }
                        else reportUnit(std::wstring(types[i].name)+(u.phase==Phase::Working?L" cleared the scene.":L" could not reach the scene. Unit stood down."));
                    }
                    finish(u); continue;
                }
                tick(u,types[i],me,now);
            } catch(const vh::Missing&) {finish(u);reportUnit(std::wstring(types[i].name)+L" tracking interface unavailable.");}
        }
    }
};
Responders responders;
bool unitSees(Ped p){return responders.sees(p);}
const ::fleet::Trim& sceneUnit(){const auto own=::fleet::units();return own.empty()?::fleet::marked[0]:*own.front();}
bool fitSceneCar(Vehicle car,const ::fleet::Trim& trim,unsigned generation){
    return Responders::fitStationUnit(car,trim,generation,::fleet::hasAppearance) ||
        (!trim.agency && Responders::readyForKit(car,trim,generation) && fitMarkedTrim(car,trim,::fleet::hasAppearance,stationPreset,true));
}
