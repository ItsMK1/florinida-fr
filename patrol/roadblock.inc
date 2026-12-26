// 0.7.0 Test #1: a visible police roadblock 200 m ahead of a pursued car.
// Project along road nodes on the car's own carriageway, then survey before
// anything spawns. 0.7.0 Test #4: fixed 3.6 m lanes and two fixed shoulder spots
// missed lane changes by 4.5 m and left one car to drive around. Now the
// same-direction cross-section at the site and two alternatives along the route
// is measured (kerbs, walls and rails, drops, medians, opposing carriageway,
// junctions, grade, overhead clearance, traffic) in bounded steps per tick. The
// best site gets contiguous strips across its usable width, 1-5 lit units angled
// and staggered downstream with a pursuit gap, and solid barricades. Every
// planned strip and unit is placed or none is.
// Only the pursued car is checked, by the swept paths of its front tyres.
struct Roadblock {
    // Series X archive-name matches / ViceHook spawnlist. These are models.
    static constexpr uint64_t stripModel=0x4cbac5c3f119eda8ull;
    static constexpr uint64_t barrierModel=0xf10876d7d991343bull;
    static constexpr uint64_t burst=0x7EBEF0D1E7E88C8Dull;
    static constexpr uint64_t tyreState=0x0522993D57192214ull;
    static constexpr uint64_t deleteVehicle=0x73B58F071DF56F62ull;
    // Roadblock::request's only success. serviceDispatched matches this prefix.
    static constexpr wchar_t accepted[]=L"Roadblock requested. Units are setting up ahead.";
    static const ::fleet::Trim& unitTrim(){const auto own=::fleet::units();return own.empty()?::fleet::marked[0]:*own.front();}
    static uint64_t unitModel(){return unitTrim().model;}
    // sense: which way the lane node at the site points, along (+) or against (-) the suspect's travel. moved: how many
    // times the walk was put back on the suspect's side of a median.
    struct Site { Vector3 at{},forward{},right{}; float side=0; float sense=0; int moved=0; } site;
    Vehicle car{};
    Ped driver{};
    unsigned generation=0;
    ULONGLONG deadline=0,next=0;
    Marker marker;
    static constexpr size_t maxStrips=8,maxCars=5,maxSites=3;
    std::array<Object,maxStrips> strips{};
    std::array<Vector3,maxStrips> stripAt{};
    size_t stripCount=0;
    std::array<Object,2> barriers{};
    std::array<Vehicle,maxCars> patrolCars{};
    std::array<Vector3,maxCars> patrolAt{};
    size_t patrolCount=0;
    // Marker and "in position" wait until every strip and unit is confirmed present and visible.
    static constexpr ULONGLONG confirmPeriod=2000;
    bool announced=false;
    ULONGLONG confirmBy=0;
    bool (*appearanceReady)(Vehicle)=nullptr;
    bool unitModelRequested=false;
    Vector3 last{},heading{},surveyHeading{};
    Vector3 headingAt{}; // Where `heading` was last measured from.
    // Test 20: plan 200 m along the road, keep the finished site until the
    // officer, having been within 200 m of it, is 200 m or more away.
    // Test5 21:17:48 deployed about 70 m ahead of a 29 m/s suspect, hit 2 s later.
    // Setup needs 150-200 m along the fleeing vehicle's route (remaining), never the officer's.
    static constexpr float leadDistance=200.f,holdRadius=200.f,setupMin=150.f,laneWidth=3.6f;
    // R25, log 23 Dec 17:01-17:02: two requests, eight plans, nothing placed. A site chosen at 179 m was thrown away at
    // 141 m while its cars were appearing. A site is still chosen at 150 m or more, but once chosen it may start being
    // placed down to 120 m and finish down to 90 m, about 2.5 s at 80 mph.
    static constexpr float placeMin=120.f,finishMin=90.f;
    // Same log: "site 19 / 14 / 18 / 21 m off the suspect's route" on a straight road. The same lead projected again
    // lands further along or short, because the lane nodes zigzag. Only an offset across the road, or another
    // direction, is another route.
    static constexpr float routeAcross=9.f,routeAlong=45.f,routeTurn=.8f;
    static bool sameRoute(const Site& planned,const Site& now,float& ahead,float& across){
        ahead=along(now.at,planned.at,planned.forward);across=along(now.at,planned.at,planned.right);
        return std::abs(ahead)<=routeAlong && std::abs(across)<=routeAcross &&
            now.forward.x*planned.forward.x+now.forward.y*planned.forward.y>=routeTurn;
    }
    // Test5 21:18:17: four surveys in 2 s all "road not loaded". Streaming retries do
    // not use survey rounds but are bounded; a site inside 150 m is replanned twice at most.
    static constexpr unsigned maxStreamRetries=10,maxReplans=2;
    static constexpr char roadNotLoaded[]="road not loaded";
    unsigned streamRetries=0,replans=0;
    // Duty KLPD white and station trim on every unit, refit like the motor pool.
    static constexpr ULONGLONG liveryPeriod=2500;
    static constexpr unsigned maxLiveryRounds=5;
    std::array<bool,maxCars> liveryOk{};
    unsigned liveryRounds=0;
    ULONGLONG nextLivery=0;
    // Survey: lateral sample spacing and reach, the clear width a pursuing car
    // needs, the inward step per downstream unit row, row and barricade distances.
    static constexpr float sampleStep=.9f,scanReach=12.6f,pursuitGap=3.2f,funnelStep=1.f,
        rowAhead=9.f,rowSpacing=7.f,chicaneGap=4.f,barrierAhead=4.f,minLead=30.f,maxGrade=.10f,movableGrade=.04f;
    static constexpr float angles[]{.61f,.35f,.17f,0.f};
    // Candidate offsets in preference order. Each survey takes the first three whose
    // lead lies inside 150-200 m with a margin for the lead lost while surveying
    // (Test6: a fixed +30 m was always beyond 200 m once surveys began near 185 m).
    static constexpr float siteDeltas[]{0.f,30.f,-25.f,15.f,-12.f,-40.f};
    static constexpr float maxAhead=30.f,surveyMargin=10.f;
    // Route surface within 1.2 m of the node height; at least 4.5 m of headroom.
    static constexpr float stackLimit=1.2f,minClearance=4.5f;
    static constexpr unsigned surveyBudget=12,maxSurveyRounds=4,maxDeployFailures=2;
    float remaining=leadDistance;
    // Route left at which a suspect beyond the strip plane has passed it. Allows for cut corners.
    static constexpr float passedLead=30.f;
    float coverLo=0.f,coverHi=0.f; // Placed strip span, metres right of site.at.
    float stripDepth=.25f;// Half the strip's depth along the road.
    // Front tyres in the target's own frame, and where they were last sample.
    std::array<Vector3,2> tyreLocal{},tyreLast{};
    const char* tyreSource="none";
    ULONGLONG sampled=0; // Time of the `last` sample.
    // Streaming and traffic: give up on a site that does not clear instead of retrying forever.
    unsigned placeTries=0;
    static constexpr unsigned maxPlaceTries=30;
    const char* waitReason="";
    static constexpr char unitsBlocked[]="traffic at every unit position";
    bool planned=false;
    // One surveyed candidate. Offsets are metres right of where.at (the target's lane).
    struct Plan {
        Site where{};
        float delta=0,left=0,right=0,unitHalf=0,grade=0,coverLo=0,coverHi=0,angle=0,score=0;
        const char* leftEdge="survey limit";
        const char* rightEdge="survey limit";
        const char* reject=nullptr;
        bool divided=false,bridge=false;
        size_t strips=0,cars=0,barricades=0;
        bool chicane=false; // One unit from each side, a car length and chicaneGap apart along the road.
        unsigned blocked=0; // Unit spots with traffic during the survey.
        char note[96]{};    // A rejection with its measured values; `reject` points here.
        bool noDelta=false; // No offset left inside the window: never surveyed.
        std::array<Vector3,maxCars> carAt{};
        std::array<float,maxCars> carFacing{};
        std::array<Vector3,2> barrierAt{};
    };
    std::array<Plan,maxSites> plans{};
    size_t surveyIndex=0,chosen=maxSites;
    int surveyStage=0;
    float scanAt=0,scanZ=0;
    Vector3 scanFrom{};
    unsigned surveyRounds=0,deployFailures=0;
    // After a hit or a miss the strips are disarmed but stay visible, with the
    // marker, until the officer leaves holdRadius. holdUntil only ends a site
    // the officer never came within holdRadius of.
    bool resolved=false,officerNear=false;
    ULONGLONG holdUntil=0;
    static constexpr ULONGLONG holdPeriod=60000;
    // Test 21 read the tyres in the same frame as the burst (0 -> 0). Read again
    // after a delay, re-apply once if nothing burst, and log the result.
    static constexpr ULONGLONG tyreDelay=750;
    ULONGLONG tyreCheckAt=0;
    int tyreBefore=-1;
    unsigned burstMask=0;
    bool burstRetried=false;
    // Why the last band contact did not count, for the miss log.
    enum class Cross{None,Hit,Wide,Height,Gap};
    Cross rejected=Cross::None;
    float missLateral=0,missHeight=0,missStep=0,lastAlong=0;
    ULONGLONG missDt=0; // Sample interval of the rejected contact itself.
    static float along(Vector3 a,Vector3 b,Vector3 axis){
        return (a.x-b.x)*axis.x+(a.y-b.y)*axis.y;
    }
    static bool normalize(Vector3& v){
        const float len=std::hypot(v.x,v.y);
        if(!std::isfinite(len) || len<.5f)return false;
        v={v.x/len,v.y/len,0,0};return true;
    }
    // The node heading can point against the chase. Keep the sign of the
    // lateral offset in the moving car's frame, including on a wrong-way run.
    static Vector3 tangent(float a,Vector3 travel){
        Vector3 axis{-std::sin(a),std::cos(a),0,0};
        if(axis.x*travel.x+axis.y*travel.y<0){axis.x=-axis.x;axis.y=-axis.y;}
        return axis;
    }
    // Signed lateral offset of `from` from its nearest lane node, right of travel.
    template<class Node>
    static bool laneOffset(Vector3 from,Vector3 dir,float& offset,Vector3& p,Vector3& axis,Node node){
        float yaw=0;
        if(!normalize(dir) || !node(from,p,yaw,16.f))return false;
        axis=tangent(yaw,dir);
        if(axis.x*dir.x+axis.y*dir.y<.70f)axis=dir;
        offset=along(from,p,{axis.y,-axis.x,0,0});
        return std::isfinite(offset) && std::abs(offset)<=8.f && std::abs(p.z-from.z)<=4.f;
    }
    // Test 21 misses passed 18-21 m to the side of the strip: the walk had
    // stepped onto a parallel carriageway. A step that swings sideways while
    // the lane there still runs straight on is such a jump; on a real bend the
    // lane turns at least half as much as the step. Try the nearest node close
    // to the probe first, then a wider search, then a longer step for sparse nodes.
    template<class Node>
    static bool advance(Vector3 p,Vector3 axis,Vector3& q,float& yaw,Vector3& chord,Node node){
        static constexpr float tries[][2]{{26.f,6.f},{26.f,15.f},{40.f,15.f}};
        for(const auto& t:tries){
            const auto probe=Responders::roadOffset(p,axis,t[0]);
            if(!node(probe,q,yaw,t[1]) || std::abs(q.z-p.z)>5.f || along(q,p,axis)<11.f)continue;
            chord={q.x-p.x,q.y-p.y,0,0};
            if(!normalize(chord) || chord.x*axis.x+chord.y*axis.y<.5f)continue;
            const auto lane=tangent(yaw,chord);
            const float swing=axis.x*chord.y-axis.y*chord.x,turn=axis.x*lane.y-axis.y*lane.x;
            if(std::abs(swing)<=.26f || (swing*turn>0 && std::abs(turn)>=.5f*std::abs(swing)))return true;
        }
        return false;
    }
    static float sense(float yaw,Vector3 axis){return -std::sin(yaw)*axis.x+std::cos(yaw)*axis.y;}
    // both misses stood on the oncoming lanes, across a median, 9 and
    // 18 m left of the suspect. The walk takes the nearest node, and where a road splits that can be the other side. A
    // node whose lane points against a suspect who drives with their own lane is on the wrong side if another node lies
    // 6-28 m to the right of it, level, parallel and pointing with them. Nothing to the right: an undivided road, kept.
    template<class Node>
    static bool ownSide(Vector3 at,Vector3 axis,Vector3& q,float& yaw,Node node){
        const Vector3 right{axis.y,-axis.x,0,0};
        for(float out:{8.f,13.f,18.f,24.f}){
            Vector3 n{};float y=0;
            if(!node(Responders::roadOffset(at,right,out),n,y,6.f))continue;
            const float across=along(n,at,right);
            if(across<6.f || across>28.f || std::abs(along(n,at,axis))>15.f || std::abs(n.z-at.z)>2.5f || sense(y,axis)<.7f)continue;
            q=n;yaw=y;return true;
        }
        return false;
    }
    template<class Node>
    static bool project(Vector3 from,Vector3 dir,float metres,Site& result,Node node){
        Vector3 p{},axis{};float yaw=0,offset=0;int moved=0;
        if(!laneOffset(from,dir,offset,p,axis,node))return false;
        bool withLane=false;
        {Vector3 own{};float ownYaw=0;withLane=node(from,own,ownYaw,16.f) && sense(ownYaw,axis)>.7f;}
        metres+=along(from,p,axis);
        for(int count=0;count<36 && metres>0;count++){
            Vector3 q{},chord{};
            if(!advance(p,axis,q,yaw,chord,node))return false;
            if(withLane && moved<4 && sense(yaw,chord)<-.7f){
                Vector3 n{};float y=0;
                if(ownSide(q,chord,n,y,node)){
                    // Both ends move across together, so the step keeps its direction and length.
                    const Vector3 right{chord.y,-chord.x,0,0};
                    p=Responders::roadOffset(p,right,along(n,q,right));q=n;yaw=y;++moved;
                    chord={q.x-p.x,q.y-p.y,0,0};
                    if(!normalize(chord))return false;
                }
            }
            const float len=distance(q,p);
            if(!std::isfinite(len))return false;
            if(metres<=len){
                const float t=metres/len;
                Vector3 center{p.x+(q.x-p.x)*t,p.y+(q.y-p.y)*t,p.z+(q.z-p.z)*t,0};
                const Vector3 right{chord.y,-chord.x,0,0};
                result={Responders::roadOffset(center,right,offset),chord,right,offset,sense(yaw,chord),moved};
                return true;
            }
            metres-=len;p=q;
            axis=tangent(yaw,chord);
            if(axis.x*chord.x+axis.y*chord.y<.78f)axis=chord;
        }
        return false;
    }
    static bool owned(Object prop,uint64_t key){
        return exists(prop) && vh::invoke<bool>(CuffProp::objectType,prop) && vh::invoke<uint64_t>(modelOf,prop)==key;
    }
    // Our units spawn empty: anybody inside got in later. Unreadable seats count as taken.
    static bool entered(Vehicle unit){
        const int seats=GET_VEHICLE_MAX_NUMBER_OF_PASSENGERS(unit);
        bool taken=seats<0 || seats>64;
        for(int seat=-1;!taken && seat<seats;++seat)taken=!IS_VEHICLE_SEAT_FREE(unit,seat);
        return taken;
    }
    // Only our own unit: leave it to the game if anybody got in, or if the
    // handle now holds another model.
    static void releaseCar(Vehicle& unit){
        if(exists(unit) && vh::invoke<uint64_t>(modelOf,unit)==unitModel()){
            if(entered(unit)){
                Responders::signal(unit,false);
                SET_VEHICLE_AS_NO_LONGER_NEEDED(reinterpret_cast<Any>(&unit));
            }else vh::invoke<void>(deleteVehicle,&unit);
        }
        unit={};
    }
    // Everything this roadblock spawned, on success, failure or stand-down.
    void removeOwned(){
        for(auto& prop:strips){if(owned(prop,stripModel))vh::invoke<void>(CuffProp::erase,&prop);prop={};}
        for(auto& prop:barriers){if(owned(prop,barrierModel))vh::invoke<void>(CuffProp::erase,&prop);prop={};}
        for(auto& unit:patrolCars)releaseCar(unit);
        stripCount=patrolCount=0;
        announced=false;confirmBy=0;
        liveryOk={};liveryRounds=0;nextLivery=0;
    }
    // Lead along the route and the fleeing vehicle's own position and heading.
    void suspectTag(char* out,size_t size,float lead)const{
        const auto at=position(car);
        sprintf_s(out,size," / lead %.0f m / suspect %.1f %.1f %.1f h %.2f",lead,at.x,at.y,at.z,GET_ENTITY_HEADING(car));
    }
    void clear(){
        removeOwned();
        if(unitModelRequested && vh::runtime.exists(FleetModel::release))vh::invoke<void>(FleetModel::release,unitModel());
        if(marker.id)marker.update("",{},"blip_style_mission");
        *this={};
    }
    void end(const wchar_t* reason){
        clear();
        if(reason)reportUnit(reason);
    }
    // Disarm and keep the site in view. Only the pursued car was ever checked.
    void resolve(const char* outcome,const wchar_t* reason,ULONGLONG now){
        resolved=true;holdUntil=now+holdPeriod;next=now+250;
        char trace[96]{};
        sprintf_s(trace,"Roadblock / %s / disarmed / site held for officer",outcome);
        fleetSample(trace);
        reportUnit(reason);
    }
    // Horizontal, so a bridge site and the road below it count by plan distance.
    float officerDistance()const{
        const auto officerAt=position(PLAYER_PED_ID());
        return std::hypot(officerAt.x-site.at.x,officerAt.y-site.at.y);
    }
    void release(const char* why){
        char trace[144]{};
        sprintf_s(trace,"Roadblock / site cleared / %s / officer %.1f m from site",why,officerDistance());
        fleetSample(trace);
        clear();
    }
    std::wstring request(unsigned id,ULONGLONG now,bool (*ready)(Vehicle)=nullptr){
        if(car.valid() && !resolved)return L"A spike roadblock is already assigned.";
        const auto& c=patrolIntel.chase;
        if(id!=patrolIntel.generation || !exists(c.car) || !exists(c.person) ||
           GET_PED_IN_VEHICLE_SEAT(c.car,-1)!=c.person)return L"Spikes require an active vehicle pursuit.";
        auto dir=c.travel;
        if(!c.sight || now-c.sight>1600 || !normalize(dir) || !(GET_ENTITY_SPEED(c.car)>.5f))
            return L"Keep the moving vehicle in sight for a moment and request again.";
        if(!vh::runtime.spawnObject || !vh::runtime.spawn)return L"Roadblock object support unavailable.";
        for(auto idNeeded:{burst,CuffProp::objectCheck,CuffProp::objectType,CuffProp::erase,modelOf,
            CuffProp::collision,collisionOff,freezePosition,RecoveryUnit::bounds,RecoveryUnit::faceRig,
            Responders::occupiedAt,Responders::onRoad,0x34DBCCABDC3002B3ull,0x5CE1AA79C886F927ull,casualty_query::result,
            FleetModel::request,FleetModel::loaded,FleetModel::release,deleteVehicle,
            // releaseCar: seat count, seat free, no longer needed. Cleanup must never throw.
            0xEA19D1F9563AA0E3ull,0x355B131B1FAD3E4Eull,0xBE729DC69D64058Bull})
            if(!vh::runtime.exists(idNeeded))return L"Roadblock unavailable on this build.";
        if(!vh::invoke<bool>(CuffProp::objectCheck,stripModel) || !vh::invoke<bool>(CuffProp::objectCheck,barrierModel))
            return L"Roadblock models unavailable.";
        // A finished site is only on display. An accepted request replaces it.
        if(resolved)release("replaced by new request");
        car=c.car;driver=c.person;generation=id;deadline=now+90000;appearanceReady=ready;
        heading=dir;last=headingAt=position(car);sampled=now;
        // Stream the parked units while the pursuit closes in. Released in clear().
        vh::invoke<void>(FleetModel::request,unitModel(),FALSE);unitModelRequested=true;
        measureTyres();
        for(size_t i=0;i<tyreLast.size();++i)tyreLast[i]=GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(car,tyreLocal[i]);
        fleetSample("Roadblock / requested 200 m ahead of pursuit vehicle");
        return accepted;
    }
    // Packed (x,y,z) or padded (x,_,y,_,z) bounds, as the title returns them.
    static bool measure(uint64_t key,float& x,float& y,float& bottom,float& top){
        alignas(16) float lo[8]{},hi[8]{};
        vh::invoke<void>(RecoveryUnit::bounds,key,lo,hi);
        const bool padded=!(hi[1]>lo[1]);
        x=hi[0]-lo[0];y=padded?hi[2]-lo[2]:hi[1]-lo[1];
        bottom=padded?lo[4]:lo[2];top=padded?hi[2]:hi[1];
        return std::isfinite(x) && std::isfinite(y) && x>0 && y>0;
    }
    // Front tyre positions in the car's frame: wheel bones, else model bounds.
    void measureTyres(){
        tyreSource="bounds";
        bool bones=vh::runtime.exists(0x3893EDB145357016ull) && vh::runtime.exists(0xCB97E35A7D305AF1ull) &&
            vh::runtime.exists(0xD3651963B68394E5ull);
        static constexpr const char* wheels[]{"wheel_lf","wheel_rf"};
        for(size_t i=0;bones && i<tyreLocal.size();++i){
            const int index=GET_ENTITY_BONE_INDEX_BY_NAME(car,static_cast<int>(style(wheels[i])));
            if(index<=0 || index>=1024){bones=false;break;}
            const auto local=GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(car,GET_WORLD_POSITION_OF_ENTITY_BONE(car,index));
            if(!std::isfinite(local.x) || !std::isfinite(local.y) || std::abs(local.x)<.3f || std::abs(local.x)>1.6f ||
               std::abs(local.y)>3.5f){bones=false;break;}
            tyreLocal[i]={local.x,local.y,0,0};
        }
        if(bones){tyreSource="wheel bones";return;}
        float x=0,y=0,bottom=0,top=0;
        const bool sized=measure(vh::invoke<uint64_t>(modelOf,car),x,y,bottom,top);
        // Front tyres sit about 20 cm inside the body and ~0.9 m behind the nose.
        const float side=sized && x*.5f>.6f && x*.5f<2.f?x*.5f-.2f:.8f;
        const float ahead=sized && std::isfinite(top)?std::clamp(top-.9f,.8f,2.2f):1.3f;
        tyreLocal={Vector3{-side,ahead,0,0},Vector3{side,ahead,0,0}};
    }
    // Next unused offset whose lead is inside the window now, with the survey margin.
    bool pickDelta(float& delta)const{
        for(float d:siteDeltas){
            bool used=false;
            for(size_t i=0;i<surveyIndex;++i)used=used || plans[i].delta==d;
            if(!used && remaining+d>=setupMin+surveyMargin && remaining+d<=leadDistance){delta=d;return true;}
        }
        return false;
    }
    // One bounded unit of survey work. True once every candidate has a verdict.
    bool surveyStep(Vector3 from){
        auto& p=plans[surveyIndex];
        auto& s=p.where;
        switch(surveyStage){
        case 0:{
            p={};
            if(!pickDelta(p.delta)){
                sprintf_s(p.note,"no further site in the 150-200 m window / lead %.0f m",remaining);
                p.reject=p.note;p.noDelta=true;break;
            }
            if(!project(from,heading,remaining+p.delta,s,PickupUnit::roadAt)){p.reject="route not confirmed";break;}
            float z=s.at.z;
            if(!RecoveryUnit::ground(s.at,z) || !vh::invoke<bool>(Responders::onRoad,Vector3{s.at.x,s.at.y,z,0},Entity{})){
                p.reject=roadNotLoaded;break;
            }
            // Test6 22:43:24: a descending ramp beside a raised overpass. The surface found
            // must be the route's own (node height), not a deck above or a road below.
            if(std::abs(z-s.at.z)>stackLimit){
                sprintf_s(p.note,"surface %.1f m %s route height (stacked road)",std::abs(z-s.at.z),z>s.at.z?"above":"below");
                p.reject=p.note;break;
            }
            s.at.z=z;
            // Measured headroom: a structure low over the strip line (an overpass deck)
            // is where probes and spawns can snap to the wrong level.
            {
                Vector3 hit{},normal{};
                const Vector3 floor{s.at.x,s.at.y,s.at.z+.3f,0},top{s.at.x,s.at.y,s.at.z+12.f,0};
                if(PriorityScene::shopRay(floor,top,hit,normal) && hit.z-s.at.z<minClearance){
                    sprintf_s(p.note,"overhead clearance %.1f m",hit.z-s.at.z);
                    p.reject=p.note;break;
                }
            }
            if(!surveyIndex){
                // Final approach: the road again from the car's current lane.
                const float drift=std::hypot(s.at.x-site.at.x,s.at.y-site.at.y);
                if(drift>.25f){
                    char trace[160]{};
                    sprintf_s(trace,"Roadblock / site revalidated / moved %.1f m / signed side %.2f -> %.2f",drift,site.side,s.side);
                    fleetSample(trace);
                }
                site=s;
            }
            surveyStage=1;return false;
        }
        case 1:{
            // Beside the lane node line: an opposing carriageway caps the survey
            // halfway to it; a crossing road is a junction.
            const auto line=Responders::roadOffset(s.at,s.right,-s.side);
            Vector3 node{};float yaw=0;
            if(!PickupUnit::roadAt(line,node,yaw,16.f)){p.reject="no lane node";break;}
            const float ox=-std::sin(yaw),oy=std::cos(yaw);
            p.left=-scanReach;p.right=scanReach;
            for(float dir:{-1.f,1.f}){
                Vector3 other{};float otherYaw=0;
                if(!PickupUnit::roadAt(Responders::roadOffset(line,s.right,dir*10.f),other,otherYaw,6.f))continue;
                const float apart=along(other,line,s.right);
                if(std::abs(apart)<5.f || std::abs(other.z-s.at.z)>4.f)continue; // Own chain, or a road above or below.
                const float dot=-ox*std::sin(otherYaw)+oy*std::cos(otherYaw);
                if(std::abs(dot)<.6f){p.reject="junction";break;}
                if(dot<-.7f){
                    p.divided=true;
                    const float cap=apart*.5f-s.side;
                    if(dir>0)p.right=(std::min)(p.right,cap);else p.left=(std::max)(p.left,cap);
                }
            }
            if(p.reject)break;
            // Continuous road surface 8 m either side along the route, and its grade.
            float ends[2]{};
            for(int i=0;i<2 && !p.reject;++i){
                auto q=Responders::roadOffset(s.at,s.forward,i?8.f:-8.f);
                if(!RecoveryUnit::ground(q,q.z) || !vh::invoke<bool>(Responders::onRoad,q,Entity{}))p.reject="road discontinuity";
                ends[i]=q.z;
            }
            if(p.reject)break;
            p.grade=std::abs(ends[1]-ends[0])/16.f;
            if(p.grade>maxGrade){
                sprintf_s(p.note,"grade %.1f%% over 16 m / limit %.0f%%",p.grade*100.f,maxGrade*100.f);
                p.reject=p.note;break;
            }
            surveyStage=2;scanAt=0;scanZ=s.at.z;scanFrom=s.at;return false;
        }
        case 2:case 3:{
            // Walk out from the target's lane until the drivable surface ends.
            const bool right=surveyStage==2;
            const float dir=right?1.f:-1.f,limit=right?p.right:-p.left,ahead=scanAt+sampleStep;
            auto q=Responders::roadOffset(s.at,s.right,dir*ahead);
            const char* stop=nullptr;
            if(ahead>limit+.01f)stop=limit<scanReach?"opposing carriageway":"survey limit";
            else if(RecoveryUnit::wallBetween(scanFrom,q))stop="wall or rail";
            else if(!RecoveryUnit::ground(q,q.z))stop="drop";
            else if(std::abs(q.z-scanZ)>.1f)stop="kerb";
            else if(std::abs(q.z-s.at.z)>.5f)stop="cross slope";
            else if(!vh::invoke<bool>(Responders::onRoad,q,Entity{}))stop="off road";
            if(!stop){scanAt=ahead;scanZ=q.z;scanFrom=q;return false;}
            (right?p.right:p.left)=dir*scanAt;
            (right?p.rightEdge:p.leftEdge)=stop;
            if(right){surveyStage=3;scanAt=0;scanZ=s.at.z;scanFrom=s.at;}
            else surveyStage=4;
            return false;
        }
        case 4:layout(p);break;
        default:break;
        }
        logPlan(p);
        surveyStage=0;
        return ++surveyIndex>=maxSites;
    }
    // Strips, units and barricades for a surveyed cross-section, then a score.
    static void layout(Plan& p){
        const auto& s=p.where;
        const float width=p.right-p.left;
        float x=0,y=0,bottom=0,top=0;
        if(!measure(stripModel,x,y,bottom,top) || !((std::max)(x,y)>.4f)){p.reject="strip size";return;}
        const float length=(std::max)(x,y);
        // Contiguous strips across the usable width; on a wider road, centred on
        // the target's lane and shifted to stay on the surface.
        p.strips=(std::min)(maxStrips,static_cast<size_t>((std::max)(width+.2f,0.f)/length));
        if(!p.strips){p.reject="narrower than one strip";return;}
        const float span=float(p.strips)*length;
        const float mid=span>=width?(p.left+p.right)*.5f:std::clamp(0.f,p.left+span*.5f,p.right-span*.5f);
        p.coverLo=mid-span*.5f;p.coverHi=mid+span*.5f;
        if(p.coverLo>-1.f || p.coverHi<1.f){p.reject="target lane not covered";return;}
        float carWidth=2.f,carLength=5.f;
        if(measure(unitModel(),x,y,bottom,top) && x>1.f && x<3.5f && y>3.f && y<8.f){carWidth=x;carLength=y;}
        const bool moreLeft=-p.left>p.right;
        const float base=std::atan2(-s.forward.x,s.forward.y);
        // Most units first, then the steepest angle that keeps a pursuit gap on
        // every row. Rows step inward downstream; the right flank is staggered half a row.
        for(size_t n=maxCars;n && !p.cars;--n)for(float a:angles){
            const float foot=carWidth*std::cos(a)+carLength*std::sin(a);
            const size_t heavy=(n+1)/2,nl=moreLeft?heavy:n/2,nr=n-nl;
            bool fits=true;
            for(size_t row=0;row<heavy && fits;++row)
                fits=width-(row<nl?foot+float(row)*funnelStep:0.f)-(row<nr?foot+float(row)*funnelStep:0.f)>=pursuitGap;
            if(!fits)continue;
            size_t k=0;p.blocked=0;
            for(int side:{-1,1})for(size_t row=0;row<(side<0?nl:nr);++row){
                const float inward=float(row)*funnelStep+foot*.5f;
                auto spot=Responders::roadOffset(s.at,s.right,side<0?p.left+inward:p.right-inward);
                spot=Responders::roadOffset(spot,s.forward,rowAhead+rowSpacing*(float(row)+(side>0?.5f:0.f)));
                // Physical checks here. Traffic only lowers the score; it is rechecked at placement.
                if(!RecoveryUnit::ground(spot,spot.z) || std::abs(spot.z-s.at.z)>.6f ||
                   !vh::invoke<bool>(Responders::onRoad,spot,Entity{}) || !RecoveryUnit::overheadClear(spot,1.8f))continue;
                if(!Responders::clearSpawn(spot,2.6f))++p.blocked;
                p.carAt[k]=spot;p.carFacing[k++]=base+float(side)*a;
            }
            if(!k)continue;
            p.cars=k;p.angle=a;p.unitHalf=foot*.5f;
            break;
        }
        // R25: the log's two-lane road is 7.20 m wide and got one car, because both cars were given one row and the
        // row must keep pursuitGap. Behind each other from opposite sides each keeps it alone, and together they close
        // the straight line through.
        for(float a:angles){
            if(p.cars>1)break;
            const float foot=carWidth*std::cos(a)+carLength*std::sin(a);
            if(width-foot<pursuitGap)continue;
            std::array<Vector3,2> at{};
            const int firstSide=moreLeft?-1:1;
            bool ok=true;unsigned traffic=0;
            for(int i=0;i<2 && ok;++i){
                const int side=i?-firstSide:firstSide;
                auto spot=Responders::roadOffset(s.at,s.right,side<0?p.left+foot*.5f:p.right-foot*.5f);
                spot=Responders::roadOffset(spot,s.forward,rowAhead+float(i)*(carLength+chicaneGap));
                ok=RecoveryUnit::ground(spot,spot.z) && std::abs(spot.z-s.at.z)<=.6f &&
                    vh::invoke<bool>(Responders::onRoad,spot,Entity{}) && RecoveryUnit::overheadClear(spot,1.8f);
                if(ok && !Responders::clearSpawn(spot,2.6f))++traffic;
                at[i]=spot;
            }
            if(!ok)continue;
            for(int i=0;i<2;++i){p.carAt[i]=at[i];p.carFacing[i]=base+float(i?-firstSide:firstSide)*a;}
            p.cars=2;p.blocked=traffic;p.angle=a;p.unitHalf=foot*.5f;p.chicane=true;
        }
        if(!p.cars){p.reject="no room for a unit and a pursuit gap";return;}
        if(measure(barrierModel,x,y,bottom,top)){
            const float wide=(std::max)(x,y)+.2f;
            const bool both=width-2.f*wide>=pursuitGap;
            for(int side:{-1,1}){
                if(!both && (width-wide<pursuitGap || side!=(moreLeft?-1:1)))continue;
                const auto spot=Responders::roadOffset(s.at,s.right,side<0?p.left+wide*.5f:p.right-wide*.5f);
                p.barrierAt[p.barricades++]=Responders::roadOffset(spot,s.forward,barrierAhead);
            }
        }
        // Nothing below either edge: a bridge or an elevated deck.
        for(float u:{p.left-1.2f,p.right+1.2f}){
            const auto q=Responders::roadOffset(s.at,s.right,u);
            Vector3 hit{},normal{};
            if(!PriorityScene::shopRay({q.x,q.y,q.z+1.f,0},{q.x,q.y,q.z-6.f,0},hit,normal))p.bridge=true;
        }
        const float fill=(std::min)(1.f,span/(std::max)(width,.1f));
        // Clear unit slots dominate; a slot with traffic now counts for little.
        p.score=3.f*float(p.cars-p.blocked)+.5f*float(p.blocked)+4.f*fill+span/laneWidth-(p.delta<0?-p.delta/15.f:p.delta/30.f);
    }
    static void logPlan(const Plan& p){
        char trace[360]{};
        if(p.noDelta)sprintf_s(trace,"Roadblock / survey alternative / rejected / %s",p.reject);
        else if(p.reject)sprintf_s(trace,"Roadblock / survey %+.0f m / rejected / %s",p.delta,p.reject);
        else sprintf_s(trace,"Roadblock / survey %+.0f m / width %.2f m (%s %.2f .. %.2f %s) / grade %.0f%% / %s / "
            "%zu strips %.2f..%.2f / %zu cars%s at %.2f rad / %zu barricades / traffic %u / score %.1f / lane %+.2f / kept right %d",
            p.delta,p.right-p.left,p.leftEdge,p.left,p.right,p.rightEdge,p.grade*100.f,
            p.divided?(p.bridge?"divided bridge":"divided"):(p.bridge?"bridge":"undivided"),
            p.strips,p.coverLo,p.coverHi,p.cars,p.chicane?" staggered":"",p.angle,p.barricades,p.blocked,p.score,p.where.sense,p.where.moved);
        fleetSample(trace);
    }
    void resetSurvey(){plans={};surveyIndex=0;surveyStage=0;chosen=maxSites;}
    // Strict setup window along the suspect's route. A stationary suspect never
    // brings a +30 m site from 230 m into range, so nothing waits on one.
    static bool inWindow(float lead){return lead>=setupMin && lead<=leadDistance;}
    // Bounded: twice, then a clear stand-down.
    void replan(const char* why){
        char trace[224]{};
        if(++replans>maxReplans){
            sprintf_s(trace,"Roadblock / stood down / no site ready 150-200 m ahead of suspect after %u replans / last %s",maxReplans,why);
            fleetSample(trace);
            end(L"No safe roadblock site ahead. Spikes stood down.");return;
        }
        sprintf_s(trace,"Roadblock / %s / replanning %.0f m ahead",why,leadDistance);
        fleetSample(trace);
        resetSurvey();planned=false;remaining=leadDistance;placeTries=0;streamRetries=0;waitReason="";
    }
    // Best usable candidate 150-200 m ahead along the suspect's route.
    bool choose(Vector3 from){
        chosen=maxSites;
        for(size_t i=0;i<maxSites;++i){
            const auto& p=plans[i];
            if(p.reject || !p.cars || !inWindow(remaining+p.delta) || distance(from,p.where.at)<minLead)continue;
            if(chosen==maxSites || p.score>plans[chosen].score)chosen=i;
        }
        if(chosen==maxSites)return false;
        const auto& p=plans[chosen];
        site=p.where;remaining+=p.delta;
        char trace[224]{},tag[96]{};
        sprintf_s(trace,"Roadblock / site chosen %+.0f m / %zu strips / %zu cars / score %.1f",p.delta,p.strips,p.cars,p.score);
        suspectTag(tag,sizeof(tag),remaining);strcat_s(trace,tag);
        fleetSample(trace);
        return true;
    }
    // Every unit position at the chosen site has traffic: move to another
    // surveyed site with a clear unit position that still leaves time to set up.
    bool switchSite(Vector3 from){
        for(size_t i=0;i<maxSites;++i){
            const auto& p=plans[i];
            if(i==chosen || p.reject || !p.cars || !inWindow(remaining-plans[chosen].delta+p.delta) ||
               distance(from,p.where.at)<minLead)continue;
            bool clear=false;
            for(size_t k=0;k<p.cars && !clear;++k)clear=Responders::clearSpawn(p.carAt[k],2.6f);
            if(!clear)continue;
            remaining+=p.delta-plans[chosen].delta;
            chosen=i;site=p.where;
            char trace[96]{};
            sprintf_s(trace,"Roadblock / unit positions blocked / switching to %+.0f m",p.delta);
            fleetSample(trace);
            return true;
        }
        return false;
    }
    // `where` is the road surface. It returns the spawn point actually used.
    // Strips: no collision, frozen, drive-over. Barricades: solid, movable on a flat site.
    bool place(uint64_t key,Vector3& where,Object& obj,bool solid,bool movable=false){
        float x=0,y=0,bottom=0,top=0;
        if(!measure(key,x,y,bottom,top))return false;
        const float span=(std::max)(x,y);
        if(!(span>.4f && span<12.f))return false;
        // A model centred on its origin would sit half below the road. Lift its
        // bottom onto the surface, at most 0.6 m, before it is created.
        if(std::isfinite(bottom) && bottom<0.f)where.z+=(std::min)(-bottom,.6f);
        if(!vh::runtime.spawnObject(key,where,&obj) || !owned(obj,key))return false;
        // 022daa7f:000638 SET_ENTITY_COLLISION(entity,TRUE,FALSE,FALSE).
        vh::invoke<void>(CuffProp::collision,obj,solid?TRUE:FALSE,FALSE,FALSE);
        if(!movable)vh::invoke<void>(freezePosition,obj,TRUE);
        if(key==stripModel)stripDepth=(std::min)(x,y)*.5f;
        const auto angle=std::atan2(-site.forward.x,site.forward.y);
        // The long side lies across the road.
        vh::invoke<void>(RecoveryUnit::faceRig,obj,angle+(y>x?1.5707963f:0.f));
        return distance(position(obj),where)<.65f;
    }
    // Visible flag readback. A hidden item of ours is shown once per check, as for the getaway car.
    static bool shown(Entity item){
        if(!vh::runtime.exists(CuffProp::visible) || vh::invoke<bool>(CuffProp::visible,item))return true;
        if(vh::runtime.exists(CuffProp::show))vh::invoke<void>(CuffProp::show,item,TRUE);
        return vh::invoke<bool>(CuffProp::visible,item);
    }
    // What keeps the placed formation from being announced, or null when it is complete.
    const char* unconfirmed()const{
        if(!stripCount || !patrolCount)return "nothing placed";
        for(size_t i=0;i<stripCount;++i){
            if(!owned(strips[i],stripModel))return "strip missing";
            if(!shown(strips[i]))return "strip not visible";
        }
        for(size_t i=0;i<patrolCount;++i){
            const auto unit=patrolCars[i];
            if(!exists(unit) || vh::invoke<uint64_t>(modelOf,unit)!=unitModel())return "patrol car missing";
            if(!(distance(position(unit),patrolAt[i])<=2.f))return "patrol car out of position";
            if(!shown(unit))return "patrol car not visible";
        }
        return nullptr;
    }
    // Optional: a barricade without confirmed collision is removed, never left as a ghost.
    // An invisible solid one is worse, so visibility is confirmed as well.
    bool placeBarrier(Vector3 spot,Object& obj,bool movable){
        if(!RecoveryUnit::ground(spot,spot.z) || !Responders::clearSpawn(spot,1.f))return false;
        const bool placed=place(barrierModel,spot,obj,true,movable);
        const bool collides=placed && !vh::invoke<bool>(collisionOff,obj);
        if(collides && shown(obj))return true;
        if(placed)fleetSample(collides?"Roadblock / barricade removed / not visible":
                                       "Roadblock / barricade removed / collision not confirmed");
        if(owned(obj,barrierModel))vh::invoke<void>(CuffProp::erase,&obj);
        obj={};
        return false;
    }
    // Parked marked unit, lights on and silent.
    bool placeUnit(Vector3 spot,float facing){
        Vehicle made{};
        if(!vh::runtime.spawn(unitModel(),spot,facing,&made) || !exists(made))return false;
        if(vh::invoke<uint64_t>(modelOf,made)!=unitModel() || !(distance(position(made),spot)<=2.f)){
            vh::invoke<void>(deleteVehicle,&made);return false;
        }
        patrolCars[patrolCount]=made;patrolAt[patrolCount]=spot;
        liveryOk[patrolCount++]=fitLivery(made);
        Responders::signal(made,true,false);
        return true;
    }
    // Test5: two units in mixed livery. Trim was fitted once, only if the fresh car's
    // appearance was ready, and white never. Same parts and order as fitStationUnit,
    // without its frame waits. True once paint and trim both read back.
    bool fitLivery(Vehicle unit)const{
        if(!appearanceReady || !appearanceReady(unit))return false;
        const auto paint=installedPaint(unit);
        if(paint && paint!=primaryPaintSlot && paint!=unitTrim().paint())applyPrimaryPaint(unit,unitTrim().paint(),paint);
        for(const auto& [slot,part]:unitTrim().base)fitBasePart(unit,slot,part);
        const bool trim=Responders::serviceTrim(unit,Action::RequestGround,&unitTrim());
        return trim && installedPaint(unit)==unitTrim().paint();
    }
    // Motor pool pattern: appearance and presets can finish streaming late. Refit
    // every 2.5 s until every unit reads back plus one recheck, at most five checks.
    ULONGLONG nextPresence=0;
    void checkLivery(ULONGLONG now){
        if(!nextLivery || now<nextLivery)return;
        nextLivery=now+liveryPeriod;++liveryRounds;
        size_t ok=0,unmarked=0;
        for(size_t i=0;i<patrolCount;++i){
            const auto unit=patrolCars[i];
            if(!exists(unit) || vh::invoke<uint64_t>(modelOf,unit)!=unitModel())continue; // Gone or foreign.
            const bool was=liveryOk[i];
            if(entered(unit)){ok+=was;unmarked+=!was;continue;} // Taken: keep the last reading, never refit it.
            liveryOk[i]=fitLivery(unit);
            if(liveryOk[i] && !was)Responders::signal(unit,true,false); // Light module fitted late.
            ok+=liveryOk[i];unmarked+=!liveryOk[i];
        }
        if(!(ok==patrolCount && liveryRounds>=2) && liveryRounds<maxLiveryRounds)return;
        nextLivery=0;
        char trace[144]{};
        sprintf_s(trace,"Roadblock / livery %s / %zu of %zu units KLPD white and station trim / after %u checks",
                  ok==patrolCount?"confirmed":"unconfirmed",ok,patrolCount,liveryRounds);
        fleetSample(trace);
        if(unmarked)reportUnit(L"Roadblock vehicle livery could not be confirmed.");
    }
    // Spawns can take frames. Test6 22:42:23-24: chosen and deployed in one tick
    // while the suspect moved 35 m, and the deployed line still said 170 m. The lead
    // was only reduced at the start of a tick; reduce it during placement as well.
    bool trackSuspect(){
        const auto at=position(car);
        const float moved=distance(last,at);
        if(!std::isfinite(moved) || !exists(car))return false;
        remaining-=moved;last=at;
        return remaining>=finishMin && remaining<=leadDistance;
    }
    // The suspect closed inside finishMin while units were being placed: remove all of it.
    int closedIn(){
        char trace[160]{};
        sprintf_s(trace,"Roadblock / placement stopped / suspect %.0f m from site / owned items removed",remaining);
        fleetSample(trace);
        removeOwned();
        waitReason="suspect too close during placement";
        return -2;
    }
    int failed(const char* what){
        char trace[128]{};
        sprintf_s(trace,"Roadblock / deployment failed / %s / owned items removed",what);
        fleetSample(trace);
        removeOwned();
        return -1;
    }
    // After failed(): survey again once, then a clear stand-down.
    void retryDeployment(){
        if(++deployFailures<maxDeployFailures){fleetSample("Roadblock / replanning after failed deployment");resetSurvey();return;}
        end(L"Roadblock could not be deployed.");
    }
    // Announces a confirmed formation. False once an unconfirmed one was removed.
    bool confirmFormation(ULONGLONG now){
        const char* why=unconfirmed();
        if(!why){
            announced=true;
            marker.update("Spike roadblock",site.at,"blip_style_friendly",false,"blip_attention",false,colorFriendly);
            reportUnit(L"Spike roadblock in position.");
            return true;
        }
        if(now<confirmBy)return true;
        failed(why);retryDeployment();
        return false;
    }
    int tyreMask()const{
        if(!vh::runtime.exists(tyreState) || !exists(car))return -1;
        int mask=0;
        for(int wheel:{0,1})if(vh::invoke<bool>(tyreState,car,wheel,FALSE))mask|=1<<wheel;
        return mask;
    }
    // Swept front tyres against the strip band. Each tyre's path between two
    // samples counts where it passes through the band, so a fast car between
    // samples still counts. A long origin step is a teleport, a large height
    // gap an overpass. `mask` gets the tyres that ran over a placed strip.
    Cross sweep(const std::array<Vector3,2>& before,const std::array<Vector3,2>& after,float step,float limit,
                float& lateral,float& height,unsigned& mask)const{
        mask=0;
        Cross worst=Cross::None;
        float bestLateral=1e9f;
        const float band=stripDepth+.35f; // Strip half depth plus a tyre radius.
        for(size_t i=0;i<before.size();++i){
            const float a=along(before[i],site.at,site.forward),b=along(after[i],site.at,site.forward);
            if(b<a || a>band || b<-band)continue; // Reversing, not reached, or already past.
            if(step>limit)return Cross::Gap;
            float t=.5f;
            if(b>a){
                const float t0=std::clamp((-band-a)/(b-a),0.f,1.f),t1=std::clamp((band-a)/(b-a),0.f,1.f);
                t=(t0+t1)*.5f;
            }
            const Vector3 p{before[i].x+t*(after[i].x-before[i].x),before[i].y+t*(after[i].y-before[i].y),
                            before[i].z+t*(after[i].z-before[i].z),0};
            const float side=along(p,site.at,site.right),rise=p.z-site.at.z;
            if(!(std::abs(rise)<2.f)){
                if(worst!=Cross::Wide){worst=Cross::Height;lateral=side;height=rise;}
                continue;
            }
            if(side>=coverLo-.1f && side<=coverHi+.1f){mask|=1u<<i;lateral=side;height=rise;continue;}
            if(std::abs(side)<bestLateral){bestLateral=std::abs(side);worst=Cross::Wide;lateral=side;height=rise;}
        }
        return mask?Cross::Hit:worst;
    }
    // Sample spacing grows with speed and frame hitches. Allow the distance the
    // car could really cover since the last sample, never a long jump.
    float stepLimit(ULONGLONG dt)const{
        const float speed=GET_ENTITY_SPEED(car);
        const float reach=(std::isfinite(speed)?speed:0.f)*float(dt)*.0015f+4.f;
        return std::clamp(reach,18.f,45.f);
    }
    // Places the chosen plan whole: every strip and every unit, then barricades.
    // Occupancy is rechecked for all of them first. 1 placed, 0 waiting for
    // streaming or traffic, -1 failed with everything owned removed.
    int deploy(){
        const auto& p=plans[chosen];
        // Fallback: never start placing outside 120-200 m along the suspect's route.
        if(!(remaining>=placeMin && remaining<=leadDistance)){waitReason="outside the 120-200 m lead";return 0;}
        if(!vh::invoke<bool>(FleetModel::loaded,unitModel())){waitReason="patrol car model loading";return 0;}
        auto center=site.at;
        if(!RecoveryUnit::ground(center,center.z) || !vh::invoke<bool>(Responders::onRoad,center,Entity{})){
            waitReason=roadNotLoaded;return 0;
        }
        float x=0,y=0,bottom=0,top=0;
        if(!measure(stripModel,x,y,bottom,top) || !((std::max)(x,y)>.4f)){waitReason="strip size";return 0;}
        const float length=(std::max)(x,y);
        std::array<Vector3,maxStrips> slots{};
        for(size_t i=0;i<p.strips;++i){
            slots[i]=Responders::roadOffset(center,site.right,p.coverLo+length*(float(i)+.5f));
            if(!RecoveryUnit::ground(slots[i],slots[i].z) || std::abs(slots[i].z-center.z)>.6f){waitReason="strip ground";return 0;}
            // Never drop a strip under a car or a person.
            if(!Responders::clearSpawn(slots[i],1.2f)){waitReason="traffic on the strip line";return 0;}
            slots[i].z+=.03f;
        }
        // Units go only where it is clear now; traffic on some positions narrows the plan.
        std::array<Vector3,maxCars> spots{};
        std::array<float,maxCars> facings{};
        size_t clearCars=0;
        for(size_t i=0;i<p.cars;++i){
            auto spot=p.carAt[i];
            if(RecoveryUnit::ground(spot,spot.z) && Responders::clearSpawn(spot,2.6f)){spots[clearCars]=spot;facings[clearCars++]=p.carFacing[i];}
        }
        if(!clearCars){waitReason=unitsBlocked;return 0;}
        // Reject a car-width unprotected flank, including after traffic
        // removes some planned cars. Project each footprint onto the strip axis.
        float lo=p.coverLo,hi=p.coverHi;
        for(size_t pass=0;pass<clearCars;++pass)for(size_t k=0;k<clearCars;++k){
            const float cross=(spots[k].x-center.x)*site.right.x+(spots[k].y-center.y)*site.right.y;
            if(cross+p.unitHalf<lo-1.9f || cross-p.unitHalf>hi+1.9f)continue;
            lo=(std::min)(lo,cross-p.unitHalf);hi=(std::max)(hi,cross+p.unitHalf);
        }
        if(lo-p.left>1.9f || p.right-hi>1.9f){waitReason=unitsBlocked;return 0;}
        if(clearCars<p.cars){
            char narrowed[96]{};
            sprintf_s(narrowed,"Roadblock / unit positions narrowed / %zu of %zu clear",clearCars,p.cars);
            fleetSample(narrowed);
        }
        for(size_t i=0;i<p.strips;++i){
            if(!place(stripModel,slots[i],strips[i],false))return failed("strip");
            stripAt[i]=slots[i];stripCount=i+1;
        }
        if(!trackSuspect())return closedIn();
        coverLo=p.coverLo;coverHi=p.coverHi;
        site.at=center;site.at.z+=.03f;
        for(size_t i=0;i<clearCars;++i){
            // Earlier spawns took frames: never drop a unit onto traffic that arrived meanwhile.
            if(!Responders::clearSpawn(spots[i],2.6f)){
                fleetSample("Roadblock / traffic entered a unit position during placement / owned items removed");
                removeOwned();waitReason=unitsBlocked;return 0;
            }
            if(!placeUnit(spots[i],facings[i]))return failed("patrol car");
            if(!trackSuspect())return closedIn();
        }
        const bool movable=p.grade<=movableGrade;
        unsigned placedBarriers=0;
        for(size_t i=0;i<p.barricades;++i)if(placeBarrier(p.barrierAt[i],barriers[i],movable))++placedBarriers;
        if(p.barricades && !trackSuspect())return closedIn(); // Barricade spawns cost lead too.
        char trace[352]{},tag[96]{};
        size_t liveried=0;
        for(size_t i=0;i<patrolCount;++i)liveried+=liveryOk[i];
        sprintf_s(trace,"Roadblock / deployed / %zu strips cover %.2f m (%.2f..%.2f) / %zu cars at %.2f rad / "
                  "barricades %u %s / signed side %.2f / tyres from %s / livery %zu of %zu",
                  p.strips,coverHi-coverLo,coverLo,coverHi,patrolCount,p.angle,placedBarriers,movable?"movable":"fixed",
                  site.side,tyreSource,liveried,patrolCount);
        suspectTag(tag,sizeof(tag),remaining);strcat_s(trace,tag);
        fleetSample(trace);
        return 1;
    }
    void checkTyres(ULONGLONG now){
        if(!tyreCheckAt || now<tyreCheckAt)return;
        const int after=tyreMask();
        char trace[144]{};
        sprintf_s(trace,"Roadblock / tyre check %llu ms after contact / mask %d -> %d / wheels %u%s",
                  tyreDelay,tyreBefore,after,burstMask,burstRetried?" / after retry":"");
        fleetSample(trace);
        // Contacted wheels the known read does not show as burst. An unknown read (-1) retries nothing.
        const unsigned missing=after>=0?burstMask&~unsigned(after):0u;
        if(missing && !burstRetried && exists(car)){
            burstRetried=true;tyreCheckAt=now+tyreDelay;
            for(int wheel:{0,1})if(missing&(1u<<wheel))vh::invoke<void>(burst,car,wheel,TRUE,1000.f);
            return;
        }
        tyreCheckAt=0;
        if(missing==burstMask && missing)fleetSample("Roadblock / no tyre damage confirmed");
        else if(missing){
            sprintf_s(trace,"Roadblock / partial tyre damage confirmed / wheels %u of %u",burstMask&~missing,burstMask);
            fleetSample(trace);
        }
    }
    void tick(bool duty,unsigned id,const PriorityScene& scene,ULONGLONG now){
        if(!duty || generation!=id){
            if(resolved){release("duty or shift ended");return;}
            if(car.valid())fleetSample("Roadblock / stood down / duty or shift ended");
            clear();return;
        }
        if(now<next)return;
        if(patrolCount && now>=nextPresence){
            nextPresence=now+1000;
            size_t present=0;
            for(size_t i=0;i<patrolCount;++i){
                const auto unit=patrolCars[i];
                if(exists(unit) && vh::invoke<uint64_t>(modelOf,unit)==unitModel())++present;
            }
            if(!present){
                fleetSample("Roadblock / all units gone / removing strips");
                if(resolved)release("patrol units lost");
                else end(L"Roadblock stood down. No patrol cars remain.");
                return;
            }
        }
        checkLivery(now);
        if(resolved){
            // Disarmed: no crossing checks, no pursuit checks. Only the display ends.
            next=now+250;
            checkTyres(now);
            if(!owned(strips[0],stripModel)){release("strip no longer present");return;}
            // Inside the radius the site stays, whatever the time or direction.
            if(officerDistance()<holdRadius){officerNear=true;return;}
            if(officerNear)release("officer left 200 m radius");
            else if(now>=holdUntil)release("display expired / officer never within 200 m");
            return;
        }
        const bool traffic=trafficStop.generation==id && trafficStop.pursuit && !trafficStop.leftVehicle &&
            trafficStop.driver==driver && trafficStop.vehicle==car;
        if(now>=deadline || (!traffic && !(scene.call && scene.generation==id && scene.driveIssued && scene.vehicle==car)) ||
           !exists(car) || !exists(driver) || GET_PED_IN_VEHICLE_SEAT(car,-1)!=driver || IS_PED_DEAD_OR_DYING(driver,FALSE)){
            end(L"Spike roadblock stood down.");return;
        }
        const auto at=position(car),previous=last;last=at;
        const ULONGLONG dt=now-sampled;sampled=now;
        const auto tyresBefore=tyreLast;
        for(size_t i=0;i<tyreLast.size();++i)tyreLast[i]=GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(car,tyreLocal[i]);
        if(stripCount){
            next=now+35;
            for(size_t i=0;i<stripCount;++i)
                if(!owned(strips[i],stripModel) || distance(position(strips[i]),stripAt[i])>.65f){
                    end(L"Spike strip lost. Roadblock stood down.");return;
                }
            if(!announced && !confirmFormation(now))return;
            // Entry while deployed counts too.
            if(officerDistance()<holdRadius)officerNear=true;
            float crossLateral=0,crossHeight=0;unsigned mask=0;
            const float moved=distance(previous,at);
            if(std::isfinite(moved))remaining-=moved;
            const auto crossResult=sweep(tyresBefore,tyreLast,moved,stepLimit(dt),crossLateral,crossHeight,mask);
            lastAlong=along(at,site.at,site.forward);
            if(crossResult!=Cross::None && crossResult!=Cross::Hit){
                rejected=crossResult;missLateral=crossLateral;missHeight=crossHeight;missStep=moved;missDt=dt;
            }
            if(crossResult==Cross::Hit){
                tyreBefore=tyreMask();burstMask=mask;tyreCheckAt=now+tyreDelay;
                for(int wheel:{0,1})if(mask&(1u<<wheel))vh::invoke<void>(burst,car,wheel,TRUE,1000.f);
                char trace[160]{};
                sprintf_s(trace,"Roadblock / target tyres crossed / wheels %u / offset %.2f m of cover %.2f..%.2f / mask before %d",
                          mask,crossLateral,coverLo,coverHi,tyreBefore);
                fleetSample(trace);
                resolve("hit",L"Suspect crossed the spike strip.",now);
            }else if(lastAlong>12.f && remaining<passedLead){
                // Beyond the strip plane alone is not past it: on a ramp loop the site faces back
                // towards a suspect who still has most of the route to drive.
                // One line per miss: which check refused the contact, and the values
                // of that contact sample (not this later cleanup sample).
                static constexpr const char* reasons[]{"no tyre contact","hit","lateral","height","sample gap"};
                char trace[240]{};
                sprintf_s(trace,"Roadblock / missed / %s / offset %.2f m of cover %.2f..%.2f / height %.2f / step %.1f m / dt %llu ms / along %.1f",
                          reasons[int(rejected)],missLateral,coverLo,coverHi,missHeight,missStep,missDt,lastAlong);
                fleetSample(trace);
                resolve("miss",L"Suspect missed the spikes. Strip stays out until you leave the area.",now);
            }
            return;
        }
        next=now+350;
        const float moved=distance(previous,at);
        if(!std::isfinite(moved) || moved>80.f){end(L"Roadblock cancelled. Lost the route.");return;}
        remaining-=moved;
        // Follows the car around bends. Measured over 2 m of travel, not per tick: 50 ms survey
        // ticks are shorter than that below 40 m/s, and the heading stayed at its pre-bend value.
        Vector3 motion{at.x-headingAt.x,at.y-headingAt.y,0,0};
        if(std::hypot(motion.x,motion.y)>2.f && normalize(motion)){heading=motion;headingAt=at;}
        if(!planned){
            if(remaining<45.f){end(L"No suitable road ahead. Spikes stood down.");return;}
            if(!project(at,heading,remaining,site,PickupUnit::roadAt))return;
            planned=true;
            char trace[256]{},tag[96]{};
            sprintf_s(trace,"Roadblock / planned %.1f %.1f %.1f / %.1f m remaining / signed side %.2f",
                site.at.x,site.at.y,site.at.z,remaining,site.side);
            suspectTag(tag,sizeof(tag),remaining);strcat_s(trace,tag);
            fleetSample(trace);
            // No blip yet. Test6 22:43:24: a planned blip stayed up for a site that was
            // never placed. The marker appears with the strips, never for a plan.
            return; // Survey from the next sample, in the suspect's current lane.
        }
        // Surveys, streaming retries and waits all cost lead. Inside 150 m along the
        // suspect's route (counting the best surveyed alternative) plan again 200 m on.
        if(chosen==maxSites?remaining+maxAhead<setupMin:remaining<placeMin){
            char why[96]{};
            sprintf_s(why,"site %.0f m ahead of suspect, inside %.0f m",remaining,chosen==maxSites?setupMin:placeMin);
            replan(why);return;
        }
        if(chosen==maxSites){
            if(!surveyIndex && !surveyStage)surveyHeading=heading;
            // Short ticks with a fixed work budget keep the survey ahead of a fast car.
            next=now+50;
            bool done=false;
            for(unsigned work=0;work<surveyBudget && !done;++work)done=surveyStep(at);
            if(!done)return;
            if(!choose(at)){
                const char* lastReject="no candidate 150 m ahead";
                bool streaming=false;
                for(const auto& p:plans)if(p.reject && !streaming){lastReject=p.reject;streaming=p.reject==roadNotLoaded;}
                char lastNote[96]{};
                strcpy_s(lastNote,lastReject); // Notes live in plans, which resetSurvey clears.
                lastReject=lastNote;
                resetSurvey();
                if(streaming && ++streamRetries<=maxStreamRetries){
                    char trace[96]{};
                    sprintf_s(trace,"Roadblock / road not loaded / retry %u of %u",streamRetries,maxStreamRetries);
                    fleetSample(trace);
                    next=now+350;return;
                }
                if(++surveyRounds>=maxSurveyRounds){
                    char trace[160]{};
                    sprintf_s(trace,"Roadblock / stood down / no safe site after %u surveys / last %s",surveyRounds,lastReject);
                    fleetSample(trace);
                    end(L"No safe roadblock site ahead. Spikes stood down.");
                }else next=now+350;
                return;
            }
        }
        // A U-turn after the survey leaves the site behind the suspect. Both must
        // hold, so a bend or a hairpin with the site still ahead is unaffected.
        if(heading.x*surveyHeading.x+heading.y*surveyHeading.y<-.5f && along(site.at,at,heading)<0.f){
            char trace[112]{};
            sprintf_s(trace,"Roadblock / stood down / suspect turned away / site %.0f m behind",-along(site.at,at,heading));
            fleetSample(trace);
            end(L"Suspect turned away. Spikes stood down.");return;
        }
        const float range=distance(at,site.at);
        if(range<24.f || remaining<0.f || range>remaining+85.f){end(L"Route changed or site blocked. Spikes stood down.");return;}
        // The site must still be on the suspect's current route: project the same lead
        // from where the suspect is now. Another turn moves it off; replan from here.
        Site onRoute{};
        if(!project(at,heading,remaining,onRoute,PickupUnit::roadAt)){
            waitReason="route not confirmed";
            if(++placeTries>=maxPlaceTries){
                fleetSample("Roadblock / stood down / site not ready after 30 tries / route not confirmed");
                end(L"Roadblock site did not clear in time. Spikes stood down.");
            }
            return;
        }
        if(float ahead=0,across=0;!sameRoute(site,onRoute,ahead,across)){
            char why[96]{};
            sprintf_s(why,"route changed / site %.0f m along and %.0f m across from the suspect's route",ahead,across);
            replan(why);return;
        }
        const int placed=deploy();
        if(placed==-2){
            char why[96]{};
            sprintf_s(why,"site %.0f m ahead of suspect during placement, inside %.0f m",remaining,finishMin);
            replan(why);return;
        }
        if(placed<0){retryDeployment();return;}
        if(!placed){
            if(waitReason==unitsBlocked)switchSite(at); // Still counts as a try below.
            if(++placeTries>=maxPlaceTries){
                char trace[128]{};
                sprintf_s(trace,"Roadblock / stood down / site not ready after %u tries / %s",placeTries,waitReason);
                fleetSample(trace);
                end(L"Roadblock site did not clear in time. Spikes stood down.");
            }
            return;
        }
        next=now+35;nextLivery=now+liveryPeriod;liveryRounds=0;
        confirmBy=now+confirmPeriod;
        confirmFormation(now);
    }
};
Roadblock roadblock;
