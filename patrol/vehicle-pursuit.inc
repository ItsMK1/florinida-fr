// Shared by a dispatched pursuit and a driver fleeing a traffic stop.
struct PursuitLocator {
    Ped driver{};
    ULONGLONG until=0;
    void start(Ped ped,ULONGLONG now) { driver=ped; until=now+5000; }
    bool expired(Ped ped,ULONGLONG now) const { return driver.valid() && driver==ped && now>=until; }
};
PursuitLocator buffaloLocator,trafficLocator;
bool chaseMarkerExpired(Ped ped) {
    const auto now=GetTickCount64();
    return buffaloLocator.expired(ped,now) || trafficLocator.expired(ped,now);
}

struct FlightDrive {
    // Swerve around moving traffic, steer around stopped cars, pedestrians and
    // objects, and allow lane changes. The old style also set StopForCars.
    static constexpr int avoidTraffic=4|8|16|32|262144|524288;
    static constexpr uint64_t estimatedTopSpeed=0x6EAD60F401AD0CBBull;
    float escapeSpeed=0,previousSpeed=0,previousHeading=0;
    static constexpr uint64_t ability=0xFBD03A3C4E6A0057ull,aggression=0x35EFB1C358CE09F7ull;
    static constexpr uint64_t setStyle=0x827750982531E41Cull,setCruise=0x82CE26F7A3647B42ull,
        setMaxCruise=0x460F48B9BFB5A556ull,missionType=0x1A12B354ACB51459ull;
    ULONGLONG nextTune=0,nextSample=0;
    Vector3 routeGoal{};
    bool followingRoute=false;
    void tune(Ped ped) const {
        vh::invoke<void>(setStyle,ped,avoidTraffic);
        vh::invoke<void>(setMaxCruise,ped,escapeSpeed);
        vh::invoke<void>(setCruise,ped,escapeSpeed);
    }
    static constexpr uint64_t indicator=0x1561A233A564614Aull,brake=0x3B1668EF6E41AE51ull;
    static constexpr uint64_t driveable=0xF09D8C864792D64Eull;
    ULONGLONG lastMotion=0,disabledSince=0;
    bool takingExit=false;
    unsigned pendingObservation=0;
    Ped officer{};
    static void keep(Ped ped,bool value) {
        constexpr uint64_t keepTask=0xF043FD1068E2C789ull;
        if(vh::runtime.exists(keepTask))vh::invoke<void>(keepTask,ped,value?TRUE:FALSE);
    }

    static void releaseControls(Vehicle car) {
        if(vh::runtime.exists(brake)) vh::invoke<void>(brake,car,FALSE);
        if(vh::runtime.exists(indicator)) {
            vh::invoke<void>(indicator,car,FALSE,FALSE);
            vh::invoke<void>(indicator,car,TRUE,FALSE);
        }
    }
    void fleeFromOfficer(Ped ped,Vehicle car) const {
        const auto cruiser=GET_VEHICLE_PED_IS_USING(officer,FALSE);
        if(cruiser!=car && exists(cruiser))
            vh::invoke<void>(0x10C943219A6BD81Full,ped,car,cruiser,8,escapeSpeed,avoidTraffic,0.f,0.f,FALSE);
        else vh::invoke<void>(0x0EA29A856BABAD72ull,ped,car,officer,8,escapeSpeed,avoidTraffic,0.f,0.f,FALSE);
    }
    void start(Ped ped,Vehicle car,Ped pursuer,ULONGLONG now,unsigned evidenceMask) {
        lastMotion=now;disabledSince=0;takingExit=false;
        officer=pursuer;pendingObservation=evidenceMask;followingRoute=false;
        nextTune=now+750;nextSample=now+2000;
        vh::invoke<void>(ability,ped,1.f);
        vh::invoke<void>(aggression,ped,1.f);
        keep(ped,true);
        releaseControls(car);
        escapeSpeed=vh::invoke<float>(estimatedTopSpeed,car);
        // A freshly streamed handling record can report zero. Request full throttle
        // in that case and replace the task target as soon as handling is available.
        if(!std::isfinite(escapeSpeed) || escapeSpeed<=0)escapeSpeed=1000.f;
        previousSpeed=GET_ENTITY_SPEED(car);
        previousHeading=GET_ENTITY_HEADING(car);
        fleeFromOfficer(ped,car);
        tune(ped);
    }
    void update(Ped ped,Vehicle car,ULONGLONG now) {
        if(takingExit) return;
        const auto at=position(car);
        const float speed=GET_ENTITY_SPEED(car);
        if(!std::isfinite(speed)) return;
        if(now>=nextTune) {
            const auto top=vh::invoke<float>(estimatedTopSpeed,car);
            if(std::isfinite(top) && top>0)escapeSpeed=top;
            tune(ped);nextTune=now+2000;
        }
        if(now>=nextSample) {
            const auto mission=vh::invoke<int>(missionType,car);
            char sample[128];
            sprintf_s(sample,"Pursuit AI / %.0f mph / target %.0f mph / vehicle mission %d / %s",speed*2.23694f,escapeSpeed*2.23694f,mission,
                      followingRoute?"escape route":"flight");
            {std::lock_guard<std::mutex> lock(gate); pursuitSample=sample;}
            nextSample=now+8000;
        }
        if(speed>=13.5f && pendingObservation && closeTo(officer,car,145.f) &&
           HAS_ENTITY_CLEAR_LOS_TO_ENTITY(officer,car,TRUE,FALSE)){
            witnessed(ped,pendingObservation);pendingObservation=0;
        }
        const bool nearGoal=followingRoute && distance(at,routeGoal)<65.f;
        const auto heading=GET_ENTITY_HEADING(car);
        const bool turning=speed>2.f && std::abs(std::remainder(heading-previousHeading,6.283185307f))>.05235988f;
        const bool accelerating=speed>previousSpeed+.55f;
        previousHeading=heading;previousSpeed=speed;
        if((speed>=escapeSpeed*.80f || turning || accelerating) && !nearGoal) {
            lastMotion=now;disabledSince=0;return;
        }
        if(speed<.5f && vh::runtime.exists(driveable) && !vh::invoke<bool>(driveable,car,FALSE,FALSE)) {
            if(!disabledSince) disabledSince=now;
            if(now-disabledSince>=3500) {TASK_LEAVE_VEHICLE(ped,car,0,{},0,0);takingExit=true;}
            return;
        }
        disabledSince=0;
        if(!nearGoal && now-lastMotion<4000) return;
        // A siren can replace ordinary traffic behavior with a yield task. Let an
        // accelerating driver continue, but give a stalled car a fresh road route.
        releaseControls(car);
        const auto from=position(officer);
        const float dx=at.x-from.x,dy=at.y-from.y,length=std::hypot(dx,dy);
        const auto goal=length>2.f?Vector3{at.x+360.f*dx/length,at.y+360.f*dy/length,at.z,0}:
            GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(car,{0,360.f,0,0});
        alignas(16) Vector3 road{};
        alignas(16) float nodeHeading=0;
        if((nearGoal || !followingRoute) && vh::runtime.exists(0x34DBCCABDC3002B3ull) &&
           GET_CLOSEST_VEHICLE_NODE_WITH_HEADING(goal,reinterpret_cast<Any>(&road),reinterpret_cast<Any>(&nodeHeading),1,3.f,FALSE) &&
           distance(at,road)>100.f && distance(road,goal)<85.f){
            TASK_VEHICLE_DRIVE_TO_COORD(ped,car,road,escapeSpeed,0,GET_ENTITY_MODEL(car),avoidTraffic,4.f,0.f);
            followingRoute=true;routeGoal=road;
        } else {
            fleeFromOfficer(ped,car);
            followingRoute=false;
        }
        tune(ped);nextTune=now+750;lastMotion=now;
    }
};
