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

struct FootFlight {
    static constexpr uint64_t fleeing=0xC7E07B7D44331FF4ull;
    static bool active(Ped p){return (vh::runtime.exists(fleeing) && vh::invoke<bool>(fleeing,p)) || taskRunning(p,55);}
    static void run(Ped p,Ped me){
        // dirtracermallrobbery 70fa, after the driver actually exits.
        TASK_FLEE_PED(p,me,18,0);
    }
    ULONGLONG next=0;
    Vector3 last{};
    unsigned retries=0;
    bool observed=false;
    void begin(Ped p,Ped me,ULONGLONG now){
        *this={};last=position(p);next=now+3500;
        noteScenario(p,"driver on foot");
        if(!active(p))run(p,me);
        fleetSample("Pursuit / driver on foot");
    }
    void update(Ped p,Ped me,ULONGLONG now){
        if(!next || now<next || p==suspect || !IS_PED_ON_FOOT(p) || IS_PED_DEAD_OR_DYING(p,FALSE) || IS_PED_CUFFED(p))return;
        next=now+3500;
        const auto at=position(p);
        const bool moving=distance(at,last)>1.5f;
        last=at;
        const bool running=active(p);
        if(running && !observed)fleetSample("Pursuit / game reports fleeing on foot");
        observed=running;
        if(moving){retries=0;return;}
        if(running || retries>=2)return;
        ++retries;
        run(p,me);
        fleetSample("Pursuit / inactive stationary runner / retry");
    }
};
struct FlightDrive {
    FootFlight foot;
    // Swerve around moving traffic, steer around stopped cars, pedestrians and
    // objects, and allow lane changes. The old style also set StopForCars.
    static constexpr int avoidTraffic=4|8|16|32|524288; // No shortcut links through forecourts.
    // Both target variants in 3dbf3026 use this mission-8 style.
    // Keep responder routing independent and retain our variable speed.
    static constexpr int escapeStyle=0x00100014;
    static constexpr uint64_t estimatedTopSpeed=0x6EAD60F401AD0CBBull;
    float escapeSpeed=0,requested=0,previousHeading=0,missionSpeed=0;
    // Exit 8 (e27526d0 / 21c43) sets these on the same driver. Keep
    // mission 8 as the route owner. Only change its driving parameters
    // when a clear-road acceleration request isn't being followed.
    static constexpr uint64_t setStyle=0x827750982531E41Cull,racingModifier=0xF15B4D68212A50A5ull;
    static constexpr unsigned raceStyle=0x1018330cu;
    Ped raceDriver{};
    ULONGLONG clearSince=0,reassertAt=0;
    float baselineSpeed=0;
    bool straight=false;
    float lastCeiling=0;
    unsigned trafficCount=0;
    bool queueAhead=false;
    const char* reason="clear";
    static constexpr uint64_t ability=0xFBD03A3C4E6A0057ull,aggression=0x35EFB1C358CE09F7ull;
    static constexpr uint64_t setMaxCruise=0x460F48B9BFB5A556ull,missionType=0x1A12B354ACB51459ull;
    Vehicle threat{},candidate{};
    ULONGLONG candidateSince=0,limitedAt=0;
    ULONGLONG nextTune=0,nextSample=0;
    Vector3 progressPoint{};
    ULONGLONG progressAt=0,lastOrder=0;
    bool triedEscape=false;
    // Metres and seconds. Reserve reaction time before braking for a queue.
    // Leave passing and lane selection to the escape mission.
    static float approachSpeed(float ahead,float lead,float speed) {
        const float room=(std::max)(0.f,ahead-7.f-.85f*speed);
        return std::sqrt(lead*lead+9.f*room);
    }
    ULONGLONG lastTune=0;
    bool knownTop=false;
    // Nearby lists can be short on fast roads. Check the lane beyond them
    // with a single vehicle-only probe, ignoring the suspect's own car.
    int trafficRay=0;
    Vehicle leadVehicle(Vehicle car,float speed) {
        constexpr uint64_t cast=0x5CE1AA79C886F927ull,read=0xAEF704E212175383ull,
            isVehicle=0xA03313B33C26950Bull;
        if(!vh::runtime.exists(cast) || !vh::runtime.exists(read) || !vh::runtime.exists(isVehicle))return {};
        if(!trafficRay && speed>=12.f){
            const auto from=GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(car,{0,2.f,.15f,0});
            const auto to=GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(car,{0,std::clamp(speed*4.f,60.f,175.f),.15f,0});
            trafficRay=vh::invoke<int>(cast,from,to,2,car,7);
        }
        if(!trafficRay)return {};
        alignas(16) uint64_t hit=0;
        alignas(16) Entity other{};
        alignas(16) std::array<float,8> point{},normal{};
        const auto state=vh::invoke<unsigned>(read,trafficRay,&hit,point.data(),normal.data(),&other,FALSE);
        if(state==1)return {}; // Pending. Keep the handle and use nearby traffic for this sample.
        trafficRay=0;
        if(state==2 && hit && other!=car && exists(other) && vh::invoke<bool>(isVehicle,other))return other;
        return {};
    }
    // Keep the asynchronous world probe alive across updates. Only a vertical
    // barrier still in the car's path matters. Ignore road surfaces and old turns.
    int obstacleRay=0;
    float barrierDistance(Vehicle car,float speed){
        constexpr uint64_t cast=0x5CE1AA79C886F927ull,read=0xAEF704E212175383ull;
        if(!vh::runtime.exists(cast) || !vh::runtime.exists(read))return 0;
        float gap=0;
        if(obstacleRay){
            alignas(16) uint64_t hit=0;
            alignas(16) Entity item{};
            alignas(16) Vector3 at{},normal{};
            const auto state=vh::invoke<unsigned>(read,obstacleRay,&hit,&at,&normal,&item,FALSE);
            if(state==1)return 0;
            obstacleRay=0;
            if(state==2 && hit && std::abs(normal.z)<.55f && std::hypot(normal.x,normal.y)>.7f){
                const auto relative=GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(car,at);
                if(relative.y>0 && relative.y<180.f && std::abs(relative.x)<1.45f && std::abs(relative.z)<2.f)
                    gap=relative.y;
            }
        }
        if(speed>4.f){
            const auto from=GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(car,{0,2.f,.35f,0});
            const auto to=GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(car,{0,std::clamp(speed*4.f,22.f,170.f),.35f,0});
            obstacleRay=vh::invoke<int>(cast,from,to,17,car,7);
        }
        return gap;
    }
    float previousYaw=0;
    // Road queries along a tangent routinely miss a curved or divided road.
    // Let mode 8 follow the actual route. Only slow for a measured hazard.
    void plan(Ped ped,Vehicle car,float speed,ULONGLONG now) {
        const auto top=vh::invoke<float>(estimatedTopSpeed,car);
        if(std::isfinite(top) && top>0){escapeSpeed=top;knownTop=true;}
        else if(!knownTop)escapeSpeed=(std::max)(speed+6.f,40.f);

        const auto heading=GET_ENTITY_HEADING(car);
        const float dt=float(now-lastTune)*.001f;
        const float delta=std::remainder(heading-previousHeading,6.283185307f);
        const float yaw=std::abs(delta);
        previousHeading=heading;lastTune=now;nextTune=now+240;
        const bool braking=queueAhead;
        reason="clear";queueAhead=false;trafficCount=0;
        float goal=escapeSpeed;
        // Use measured lateral acceleration. Nearest nodes can belong to a
        // crossing road, and a small steering correction isn't a corner.
        const bool sustained=delta*previousYaw>0.f && std::abs(previousYaw)>.035f;
        const bool turning=dt>0 && dt<=1.f && yaw*speed>4.4f*dt && (yaw>.15f || (yaw>.035f && sustained));
        previousYaw=dt>0 && dt<=1.f?delta:0.f;
        if(turning) {
            goal=(std::min)(goal,std::sqrt(4.4f*speed*dt/yaw));
            reason="turn";
        }
        const float gap=barrierDistance(car,speed);
        straight=!turning && gap<=0 && yaw<.06f;
        if(gap>0){
            const float safe=std::sqrt(25.f+10.f*(std::max)(0.f,gap-5.f-.85f*speed));
            if(safe<goal){goal=safe;reason="barrier";}
        }
        // Keep checking even before launch and while crawling. A stationary
        // queue can appear before the driver reaches the ray's speed threshold.
        {
            std::vector<Vehicle> traffic;
            const auto hit=leadVehicle(car,speed);
            if(hit.valid())traffic.push_back(hit);
            else readNearbyVehicles(ped,traffic);
            for(auto other:traffic) {
                if(other==car || !exists(other))continue;
                const auto local=GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(car,position(other));
                if(!(local.y>0 && local.y<180.f && std::abs(local.z)<3.2f) ||
                   std::abs(local.x)>1.85f)continue;
                const float lead=(std::max)(0.f,std::cos(GET_ENTITY_HEADING(other)-heading)*GET_ENTITY_SPEED(other));
                const bool standingQueue=lead<2.f && local.y<=20.f;
                if(!std::isfinite(lead) || (speed<=lead && !standingQueue))continue;
                ++trafficCount;
                const float safe=approachSpeed(local.y,lead,speed);
                if(!standingQueue && safe>=(std::max)(speed+(braking?4.f:1.f),6.f))continue;
                queueAhead=true;
                if(safe<goal){goal=safe;reason="traffic";}
            }
        }
        // Only constrain the ceiling during a real hazard. Bridge short gaps
        // between probes, then give the mission full throttle again.
        const float minimum=queueAhead?2.5f:gap>0?5.f:(turning?6.5f:10.f);
        goal=(std::min)(escapeSpeed,(std::max)(goal,minimum));
        if(goal<escapeSpeed)limitedAt=now;
        else if(limitedAt && now-limitedAt<550 && requested<escapeSpeed) {
            reason="clearing";return; // One missed sample is not a clear lane.
        }else limitedAt=0;
        // The native driver controls throttle. Never bind its open-road goal
        // to current speed or to the previous corner's cruise setting.
        requested=goal;
    }
    static constexpr uint64_t indicator=0x1561A233A564614Aull,brake=0x3B1668EF6E41AE51ull;
    static constexpr uint64_t driveable=0xF09D8C864792D64Eull;
    ULONGLONG disabledSince=0,overturnedSince=0;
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
    Vehicle currentThreat(Vehicle car) const {
        const auto cruiser=GET_VEHICLE_PED_IS_USING(officer,FALSE);
        return cruiser!=car && exists(cruiser)?cruiser:Vehicle{};
    }
    void leaveSprint(bool stillDriving=false){
        clearSince=reassertAt=0;
        if(!raceDriver.valid())return;
        if(exists(raceDriver) && !IS_ENTITY_DEAD(raceDriver)){
            if(stillDriving)vh::invoke<void>(setStyle,raceDriver,escapeStyle);
            vh::invoke<void>(racingModifier,raceDriver,0.f);
            vh::invoke<void>(aggression,raceDriver,.35f);
        }
        raceDriver={};
        lastCeiling=0;
    }
    bool tuneStraight(Ped ped,Vehicle car,float speed,ULONGLONG now){
        if(!straight || queueAhead || trafficCount || limitedAt || requested<escapeSpeed || speed<2.f ||
           !knownTop || !vh::runtime.exists(setStyle) || !vh::runtime.exists(racingModifier)){
            const bool changed=raceDriver.valid();
            leaveSprint(true);
            return changed;
        }
        if(!raceDriver.valid()){
            if(!clearSince || std::abs(speed-baselineSpeed)>3.f || speed>=escapeSpeed*.75f){
                clearSince=now;baselineSpeed=speed;return false;
            }
            if(now-clearSince<2000 || vh::invoke<int>(missionType,car)!=8)return false;
            raceDriver=ped;
            vh::invoke<void>(setStyle,ped,raceStyle);
            vh::invoke<void>(racingModifier,ped,1.f);
            vh::invoke<void>(aggression,ped,1.f);
            fleetSample("Pursuit / under-speed on clear stretch / Exit 8 driver settings");
        }else if(now<reassertAt || speed>=escapeSpeed*.75f)return false;
        reassertAt=now+1500;
        lastCeiling=0;
        return true;
    }
    void orderFlight(Ped ped,Vehicle car,ULONGLONG now) {
        leaveSprint();
        releaseControls(car);
        threat=currentThreat(car);candidateSince=0;
        // Start at the planned speed too. On a restart the car may be
        // stationary at a curb with the driver still trying to turn.
        if(threat.valid())
            vh::invoke<void>(0x10C943219A6BD81Full,ped,car,threat,8,requested,escapeStyle,-1.f,-1.f,TRUE);
        else vh::invoke<void>(0x0EA29A856BABAD72ull,ped,car,officer,8,requested,escapeStyle,-1.f,-1.f,TRUE);
        missionSpeed=escapeSpeed;
        lastCeiling=0;
        applySpeed(ped);
        lastOrder=now;
    }
    void applySpeed(Ped ped) {
        if(lastCeiling!=requested){
            vh::invoke<void>(setMaxCruise,ped,requested);
            lastCeiling=requested;
        }
        vh::invoke<void>(0x82CE26F7A3647B42ull,ped,requested);
    }
    void start(Ped ped,Vehicle car,Ped pursuer,ULONGLONG now,unsigned evidenceMask) {
        leaveSprint();
        *this={};
        officer=pursuer;pendingObservation=evidenceMask;
        progressPoint=position(car);progressAt=now;nextSample=now+2000;
        vh::invoke<void>(ability,ped,1.f);
        vh::invoke<void>(aggression,ped,.35f);
        keep(ped,true);
        const float speed=GET_ENTITY_SPEED(car);
        lastTune=now;
        plan(ped,car,std::isfinite(speed)?speed:0.f,now);
        orderFlight(ped,car,now);
    }
    void update(Ped ped,Vehicle car,ULONGLONG now) {
        if(takingExit) return;
        const auto at=position(car);
        const float speed=GET_ENTITY_SPEED(car);
        if(!std::isfinite(speed)) return;
        constexpr uint64_t upsideDown=0xBE5526B5EF621C25ull;
        if(vh::runtime.exists(upsideDown) && vh::invoke<bool>(upsideDown,car)){
            // A transient roll may land back on the wheels. Do not re-task
            // the driver or accelerate during the roll.
            leaveSprint(true);
            if(!overturnedSince)overturnedSince=now;
            if(speed<1.5f && now-overturnedSince>=3000){
                TASK_LEAVE_VEHICLE(ped,car,0,{},0,0);takingExit=true;
            }
            return;
        }
        overturnedSince=0;
        if(now>=nextTune) {
            const float before=requested;
            plan(ped,car,speed,now);
            // Don't restart the mission on a transient empty seat during a swap.
            const auto current=currentThreat(car);
            if(current==threat)candidateSince=0;
            else if(!candidateSince || current!=candidate){candidate=current;candidateSince=now;}
            if(candidateSince && now-candidateSince>=750)orderFlight(ped,car,now);
            else {
                // Vehicle handling can stream in after the initial order.
                // Raising the ceiling alone cannot raise a low startup cruise.
                const bool retune=tuneStraight(ped,car,speed,now);
                if(retune || std::abs(escapeSpeed-missionSpeed)>=1.f || requested!=before){
                    applySpeed(ped);missionSpeed=escapeSpeed;
                }
            }
        }
        if(distance(at,progressPoint)>7.f) {
            progressPoint=at;progressAt=now;triedEscape=false;
        }
        if(now>=nextSample) {
            const auto mission=vh::invoke<int>(missionType,car);
            const bool fleeing=FootFlight::active(ped);
            char sample[220];
            sprintf_s(sample,"Pursuit AI / %.0f mph / target %.0f mph / %s / traffic %u / vehicle mission %d / fleeing %d / %.1f s since progress / %s %.0f mph / %s",
                      speed*2.23694f,requested*2.23694f,reason,trafficCount,mission,int(fleeing),float(now-progressAt)*.001f,
                      knownTop?"handling":"estimate",escapeSpeed*2.23694f,raceDriver.valid()?"Exit 8":"escape");
            if(mission!=8 && !taskRunning(ped,227) && !(fleeing && speed>1.5f) && !triedEscape && now-lastOrder>=4000)orderFlight(ped,car,now);
            {std::lock_guard<std::mutex> lock(gate); pursuitSample=sample;}
            nextSample=now+2000;
        }
        if(speed>=13.5f && pendingObservation && closeTo(officer,car,145.f) &&
           HAS_ENTITY_CLEAR_LOS_TO_ENTITY(officer,car,TRUE,FALSE)){
            witnessed(ped,pendingObservation);pendingObservation=0;
        }
        if(speed<.5f && vh::runtime.exists(driveable) && !vh::invoke<bool>(driveable,car,FALSE,FALSE)) {
            if(!disabledSince)disabledSince=now;
        } else disabledSince=0;
        const auto stalled=now-progressAt;
        if((disabledSince && now-disabledSince>=3500) || (stalled>=12000 && speed<1.5f)) {
            TASK_LEAVE_VEHICLE(ped,car,0,{},0,0);
            takingExit=true;
            return;
        }
        if(!triedEscape && !disabledSince && stalled>=3500 && speed<2.f) {
            triedEscape=true;
            if(now-lastOrder>=3000)orderFlight(ped,car,now);
        }
    }
};
