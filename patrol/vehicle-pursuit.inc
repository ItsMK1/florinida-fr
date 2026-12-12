// Shared by a dispatched pursuit and a driver fleeing a traffic stop.
struct PursuitLocator {
    Ped driver{};
    Vehicle vehicle{};
    ULONGLONG until=0;
    void start(Ped ped,Vehicle car,ULONGLONG now) { driver=ped; vehicle=car; until=now+5000; }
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
    unsigned routeChanges=0;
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
    // Keep the road task ahead of the car. A point projected straight away
    // from the officer can end up behind the suspect after a turn or overtake.
    bool extendRoute(Ped ped,Vehicle car,float speed) {
        if(!vh::runtime.exists(0x34DBCCABDC3002B3ull)) return false;
        const auto at=position(car),pursuer=position(officer);
        const float currentGap=distance(at,pursuer);
        const float lead=std::clamp(speed*10.f,360.f,760.f);
        const auto forward=GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(car,{0,1,0,0});
        const float fx=forward.x-at.x,fy=forward.y-at.y;
        float best=-1.f;
        Vector3 next{};
        // Fan out on bends and try nearer nodes if distant roads haven't streamed.
        for(const float span:{lead,lead*.6f}) {
            for(const float side:{0.f,-.7f,.7f}) {
                const auto probe=GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(car,{span*side,span,0,0});
                alignas(16) Vector3 road{};
                alignas(16) float lane=0;
                if(!GET_CLOSEST_VEHICLE_NODE_WITH_HEADING(probe,reinterpret_cast<Any>(&road),
                    reinterpret_cast<Any>(&lane),1,3.f,FALSE)) continue;
                const float dx=road.x-at.x,dy=road.y-at.y;
                const float ahead=dx*fx+dy*fy;
                const float error=distance(road,probe);
                if(ahead<span*.65f || error>span*.36f || std::abs(road.z-at.z)>span*.2f ||
                   distance(at,road)<renewalDistance(speed)+speed*1.5f) continue;
                const float separation=distance(road,pursuer)-currentGap;
                const float score=ahead+.45f*separation-error-.65f*std::abs(dx*fy-dy*fx);
                if(score>best){best=score;next=road;}
            }
            if(best>0.f) break;
        }
        if(best<=0.f) return false;
        routeGoal=next;
        TASK_VEHICLE_DRIVE_TO_COORD(ped,car,next,escapeSpeed,0,GET_ENTITY_MODEL(car),avoidTraffic,4.f,0.f);
        ++routeChanges;
        return true;
    }
    static float renewalDistance(float speed) {
        // Include one second of travel plus braking distance at road speed.
        return std::clamp(speed+speed*speed/14.f,75.f,230.f);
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
        if(!std::isfinite(previousSpeed))previousSpeed=0.f;
        previousHeading=GET_ENTITY_HEADING(car);
        followingRoute=extendRoute(ped,car,previousSpeed);
        if(!followingRoute) fleeFromOfficer(ped,car);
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
            char sample[180];
            sprintf_s(sample,"Pursuit AI / %.0f mph / target %.0f mph / vehicle mission %d / %s / routes %u / %.0f m to goal",
                      speed*2.23694f,escapeSpeed*2.23694f,mission,followingRoute?"road":"flight",routeChanges,
                      followingRoute?distance(at,routeGoal):0.f);
            {std::lock_guard<std::mutex> lock(gate); pursuitSample=sample;}
            nextSample=now+2000;
        }
        if(speed>=13.5f && pendingObservation && closeTo(officer,car,145.f) &&
           HAS_ENTITY_CLEAR_LOS_TO_ENTITY(officer,car,TRUE,FALSE)){
            witnessed(ped,pendingObservation);pendingObservation=0;
        }
        const bool nearGoal=followingRoute && distance(at,routeGoal)<renewalDistance(speed);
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
        // Replace a slow cruise with a new forward route. Reserve the escape
        // mission for a blocked car or an area with no usable road nodes.
        releaseControls(car);
        const bool blocked=followingRoute && !nearGoal && speed<2.f;
        followingRoute=!blocked && extendRoute(ped,car,speed);
        if(!followingRoute) fleeFromOfficer(ped,car);
        tune(ped);nextTune=now+750;lastMotion=now;
    }
};
