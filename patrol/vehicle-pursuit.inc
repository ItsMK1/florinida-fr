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
    float escapeSpeed=0,requested=0,previousSpeed=0,previousHeading=0;
    unsigned trafficCount=0;
    bool queueAhead=false,slowing=false;
    const char* reason="clear";
    static constexpr uint64_t ability=0xFBD03A3C4E6A0057ull,aggression=0x35EFB1C358CE09F7ull;
    static constexpr uint64_t setStyle=0x827750982531E41Cull,setCruise=0x82CE26F7A3647B42ull,
        setMaxCruise=0x460F48B9BFB5A556ull,missionType=0x1A12B354ACB51459ull;
    ULONGLONG nextTune=0,nextSample=0;
    Vector3 routeGoal{};
    bool followingRoute=false;
    unsigned routeChanges=0;
    // Metres and seconds. Reserve reaction time before braking for a queue.
    // An adjacent car can narrow a gap, but should never stop a clear lane.
    static float approachSpeed(float ahead,float lead,float speed) {
        const float room=(std::max)(0.f,ahead-7.f-.85f*speed);
        return std::sqrt(lead*lead+9.f*room);
    }
    ULONGLONG lastTune=0;
    bool knownTop=false;
    // Nearby lists can be short on fast roads. Check the lane beyond them
    // with a single vehicle-only probe, ignoring the suspect's own car.
    static Vehicle leadVehicle(Vehicle car,float speed) {
        constexpr uint64_t cast=0x5CE1AA79C886F927ull,read=0xAEF704E212175383ull,
            isVehicle=0xA03313B33C26950Bull;
        if(speed<12.f || !vh::runtime.exists(cast) || !vh::runtime.exists(read) ||
            !vh::runtime.exists(isVehicle))return {};
        const auto from=GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(car,{0,2.f,.15f,0});
        const auto to=GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(car,{0,std::clamp(speed*4.f,60.f,175.f),.15f,0});
        const int ray=vh::invoke<int>(cast,from,to,2,car,7);
        alignas(16) uint64_t hit=0;
        alignas(16) Entity other{};
        alignas(16) std::array<float,8> point{},normal{};
        if(ray && vh::invoke<unsigned>(read,ray,&hit,point.data(),normal.data(),&other,FALSE)==2 &&
           hit && other!=car && exists(other) && vh::invoke<bool>(isVehicle,other))return other;
        return {};
    }
    void plan(Ped ped,Vehicle car,float speed,float yaw,ULONGLONG now) {
        const auto top=vh::invoke<float>(estimatedTopSpeed,car);
        if(std::isfinite(top) && top>0){escapeSpeed=top;knownTop=true;}
        else if(!knownTop)escapeSpeed=(std::max)(speed+6.f,18.f);
        float goal=escapeSpeed;
        reason="clear";queueAhead=false;trafficCount=0;
        auto limit=[&](float value,const char* why) {
            if(value<goal){goal=value;reason=why;}
        };
        const float dt=std::clamp(float(now-lastTune)*.001f,.1f,1.f);
        // v * yaw rate is lateral acceleration. Ease off while actually turning
        // even when the routing layer has no streamed nodes for this road.
        if(lastTune && yaw>.08f*dt && speed>5.f)
            limit(std::sqrt(4.4f*speed*dt/yaw),"turn");
        const auto at=position(car);
        if(vh::runtime.exists(0x34DBCCABDC3002B3ull)) {
            for(float span:{26.f,55.f,100.f}) {
                const auto probe=GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(car,{0,span,0,0});
                alignas(16) Vector3 node{};
                alignas(16) float lane=0;
                if(!GET_CLOSEST_VEHICLE_NODE_WITH_HEADING(probe,reinterpret_cast<Any>(&node),
                    reinterpret_cast<Any>(&lane),1,3.f,FALSE) || distance(node,probe)>span*.42f ||
                    std::abs(node.z-at.z)>span*.16f) continue;
                const auto offset=GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(car,node);
                if(offset.y<span*.65f || std::abs(offset.x)<4.f)continue;
                // Circular arc through the road point, tangent to the current heading.
                const float radius=(offset.x*offset.x+offset.y*offset.y)/(2.f*std::abs(offset.x));
                limit(std::sqrt(4.6f*radius+4.f*(std::max)(0.f,offset.y-speed*.8f)),"bend");
            }
        }
        std::vector<Vehicle> traffic;
        readNearbyVehicles(ped,traffic);
        const auto leadCar=leadVehicle(car,speed);
        if(leadCar.valid() && std::find(traffic.begin(),traffic.end(),leadCar)==traffic.end())traffic.push_back(leadCar);
        const auto heading=GET_ENTITY_HEADING(car);
        for(auto other:traffic) {
            if(other==car) continue;
            const auto local=GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(car,position(other));
            if(!(local.y>0.f && local.y<180.f && std::abs(local.x)<7.f && std::abs(local.z)<3.2f))continue;
            ++trafficCount;
            const float parallel=std::cos(GET_ENTITY_HEADING(other)-heading);
            const float lead=(std::max)(0.f,parallel*GET_ENTITY_SPEED(other));
            if(std::abs(local.x)<2.45f) {
                const float safe=approachSpeed(local.y,lead,speed);
                if(safe<speed+1.f)queueAhead=true;
                limit(safe,"traffic");
            } else if(local.y<speed*2.f+18.f)limit(lead+15.f,"passing");
        }
        // Keep a dynamic acceleration margin on open straights. The vehicle's
        // own handling determines the maximum, including in mission 8.
        goal=(std::min)(escapeSpeed,(std::max)(goal,4.f));
        slowing=goal<escapeSpeed && goal<=speed+2.f;
        const float ramp=lastTune?requested+dt*6.f:speed+9.f;
        requested=(std::min)({goal,speed+9.f,ramp});
        lastTune=now;nextTune=now+240;
    }
    void tune(Ped ped) const {
        vh::invoke<void>(setStyle,ped,avoidTraffic|(queueAhead?1:0));
        vh::invoke<void>(setMaxCruise,ped,requested);
        vh::invoke<void>(setCruise,ped,requested);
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
            vh::invoke<void>(0x10C943219A6BD81Full,ped,car,cruiser,8,requested,avoidTraffic,0.f,0.f,FALSE);
        else vh::invoke<void>(0x0EA29A856BABAD72ull,ped,car,officer,8,requested,avoidTraffic,0.f,0.f,FALSE);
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
        for(const float span:{lead,lead*.6f,renewalDistance(speed)+speed*1.6f+22.f}) {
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
        TASK_VEHICLE_DRIVE_TO_COORD(ped,car,next,requested,0,GET_ENTITY_MODEL(car),avoidTraffic,4.f,0.f);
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
        lastTune=0;knownTop=false;escapeSpeed=0;routeChanges=0;nextSample=now+2000;
        vh::invoke<void>(ability,ped,1.f);
        vh::invoke<void>(aggression,ped,.57f);
        keep(ped,true);
        releaseControls(car);
        previousSpeed=GET_ENTITY_SPEED(car);
        if(!std::isfinite(previousSpeed))previousSpeed=0.f;
        previousHeading=GET_ENTITY_HEADING(car);
        plan(ped,car,previousSpeed,0.f,now);
        followingRoute=extendRoute(ped,car,previousSpeed);
        if(!followingRoute) fleeFromOfficer(ped,car);
        tune(ped);
    }
    void update(Ped ped,Vehicle car,ULONGLONG now) {
        if(takingExit) return;
        const auto at=position(car);
        const float speed=GET_ENTITY_SPEED(car);
        if(!std::isfinite(speed)) return;
        const auto heading=GET_ENTITY_HEADING(car);
        const float yaw=std::abs(std::remainder(heading-previousHeading,6.283185307f));
        if(now>=nextTune) {
            plan(ped,car,speed,yaw,now);
            tune(ped);
        }
        if(now>=nextSample) {
            const auto mission=vh::invoke<int>(missionType,car);
            char sample[180];
            sprintf_s(sample,"Pursuit AI / %.0f mph / target %.0f mph / %s / traffic %u / vehicle mission %d / %s / routes %u / %.0f m to goal",
                      speed*2.23694f,requested*2.23694f,reason,trafficCount,mission,followingRoute?"road":"flight",routeChanges,
                      followingRoute?distance(at,routeGoal):0.f);
            {std::lock_guard<std::mutex> lock(gate); pursuitSample=sample;}
            nextSample=now+2000;
        }
        if(speed>=13.5f && pendingObservation && closeTo(officer,car,145.f) &&
           HAS_ENTITY_CLEAR_LOS_TO_ENTITY(officer,car,TRUE,FALSE)){
            witnessed(ped,pendingObservation);pendingObservation=0;
        }
        const bool nearGoal=followingRoute && distance(at,routeGoal)<renewalDistance(speed);
        const bool turning=speed>2.f && yaw>.05235988f;
        const bool accelerating=speed>previousSpeed+.55f;
        previousHeading=heading;previousSpeed=speed;
        if((speed>=escapeSpeed*.80f || turning || accelerating || (speed>2.f && slowing)) && !nearGoal) {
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
        tune(ped);lastMotion=now;
    }
};
