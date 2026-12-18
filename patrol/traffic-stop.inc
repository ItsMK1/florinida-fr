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
    // Where the target was at the request, whether the halt came from reaching
    // a curb, and how many roadside stops were refused after arrival.
    Vector3 startAt{};
    bool curbHalt=false;
    unsigned stopRejects=0;
    Vector3 stationaryAt{};
    ULONGLONG lastSpeedSample=0;
    static constexpr float stoppedSpeed=.12f,searchCruise=8.f;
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
    // 0.6.0: a stopped pickup was sent to a point 2.7 m right, 16 m ahead,
    // inside a wide signalised junction, and halted in a live lane. A real
    // roadside keeps its right edge 8 m before and after the stop point and
    // has no cross-street node there. `lateral` adds the off-road test beyond
    // the edge; it is skipped on re-checks made from the car's own position.
    // Nodes are directional; either direction of the same road is aligned.
    // Test6: on a bridge the closest node can belong to the road underneath. A node
    // more than 3.5 m above or below the station is another level, not a junction.
    static constexpr float sameLevel=3.5f;
    // Reason detail for the log line, filled by the last check that refused.
    static inline char problemDetail[64]{};
    static bool crossStreet(float heading,Vector3 station){
        constexpr uint64_t closestNode=0x34DBCCABDC3002B3ull;
        Vector3 node{};float course=0;
        if(!vh::runtime.exists(closestNode) || !PickupUnit::roadAt(station,node,course,12.f) ||
           std::abs(node.z-station.z)>=sameLevel)return false;
        const float turn=std::remainder(course-heading,3.14159265f);
        if(std::abs(turn)<=.5f)return false;
        sprintf_s(problemDetail," / node %.0f deg, %.1f m level",turn*57.2958f,node.z-station.z);
        return true;
    }
    // Road tangent at a point, in the target's direction of travel. Test5: every
    // check ran in the car's own frame, so a car angled 20-90 degrees at the curb
    // sampled the edge sideways and was refused, then re-aimed off its own nose.
    // A node more than `limit` off the car's heading is a cross street: keep the car's.
    static float roadCourse(Vehicle target,Vector3 point,float limit){
        const float own=GET_ENTITY_HEADING(target);
        Vector3 node{};float course=0;
        if(!PickupUnit::roadAt(point,node,course,12.f) || std::abs(node.z-point.z)>=sameLevel)return own;
        const float turn=std::remainder(course-own,3.14159265f);
        return std::abs(turn)<=limit?own+turn:own;
    }
    // World point at (right, ahead) metres from `from` along a road heading.
    // Headings are radians, zero north, positive west.
    static Vector3 along(Vector3 from,float heading,float right,float ahead){
        const float c=std::cos(heading),s=std::sin(heading);
        return {from.x+c*right-s*ahead,from.y+s*right+c*ahead,from.z,0};
    }
    // Ground under a point: a world ray from 2.5 m above to 3 m below, level surfaces only.
    static bool groundAt(Vector3 p,float& z){
        Vector3 hit{},normal{};
        auto above=p,below=p;above.z+=2.5f;below.z-=3.f;
        if(!PriorityScene::shopRay(above,below,hit,normal) || normal.z<=.94f)return false;
        z=hit.z;return true;
    }
    // Test8: a pickup stopped on a road-side answer at the lane line with a 1.8 m bike
    // strip to its right, and was announced. Physical kerb right of a point: level
    // ground (8 cm per 0.25 m step, as the margin walk) up to `reach`. The offset of
    // the last level sample, only when the walk ends at a measured step (kerb up or
    // edge down); -1 with no ground; kerbLevel when level throughout (a flat verge or
    // lot proves no kerb, so nothing is moved onto it).
    static constexpr float kerbReach=2.5f,kerbFit=1.6f,kerbInset=1.3f,kerbLevel=-2.f;
    static float kerbRight(Vector3 point,float heading){
        float level=0;
        if(!groundAt(point,level) || std::abs(level-point.z)>=2.5f)return -1.f;
        for(int i=1;.25f*i<=kerbReach;++i){
            float z=0;
            if(!groundAt(along(point,heading,.25f*i,0),z))return -1.f;
            if(std::abs(z-level)>=.08f)return .25f*(i-1);
            level=z;
        }
        return kerbLevel;
    }
    // Vehicle-sized box in the target's frame, as the stop point occupancy test.
    static bool overlaps(Vector3 at,Vector3 local){
        return std::abs(at.x-local.x)<2.4f && std::abs(at.y-local.y)<6.f && std::abs(at.z-local.z)<3.f;
    }
    static bool spaceFree(Vehicle target,Vector3 p){
        const auto ped=GET_PED_IN_VEHICLE_SEAT(target,-1);
        if(!exists(ped))return false;
        std::vector<Vehicle> cars;readNearbyVehicles(ped,cars);
        const auto local=GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(target,p);
        for(const auto car:cars)if(car!=target && exists(car) && overlaps(GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(target,position(car)),local))return false;
        return true;
    }
    // Half width and half length of a car body: the model's bounds as RecoveryUnit::modelDimensions
    // reads them (same native and output layout), else a nominal 1.9 x 4.6 m car.
    static void bodyHalf(Vehicle car,float& halfWidth,float& halfLength){
        halfWidth=.95f;halfLength=2.3f;
        constexpr uint64_t bounds=0x2FAB58182347222Aull;
        if(!vh::runtime.exists(bounds) || !exists(car))return;
        alignas(16) std::array<float,8> mn{},mx{};
        vh::invoke<void>(bounds,vh::invoke<uint64_t>(modelOf,car),mn.data(),mx.data());
        for(int stride:{1,2}){
            const Vector3 lo{mn[0],mn[stride],mn[2*stride],0},hi{mx[0],mx[stride],mx[2*stride],0};
            if(hi.x>lo.x+.4f && hi.y>lo.y+.5f && hi.z>lo.z+.2f && distance(lo,hi)<30.f &&
               lo.x<0.f && hi.x>0.f && lo.y<0.f && hi.y>0.f && lo.z<0.f && lo.z> -6.f){
                halfWidth=(std::max)(-lo.x,hi.x);halfLength=(std::max)(-lo.y,hi.y);return;
            }
        }
    }
    // The merge a stop point may ask for: 0.8-11 m right, at about 1 in 3 or shallower.
    static bool mergeOk(Vector3 local){
        return local.x>=.8f && local.x<=11.f && local.y>=3.2f*local.x;
    }
    static constexpr const char* offRoad="stop point off the road";
    // junctionAhead: how far along the road the stop point lies from `point`. Test11: a pickup
    // 3.57 m short was refused for a cross street the choice never sampled; junctions are
    // sampled about the stop point itself, the edge about the car.
    static const char* stopProblem(Vector3 point,float heading,bool lateral,float junctionAhead=0.f){
        constexpr uint64_t onRoad=0x03AC94F6EDA40B54ull;
        const bool roadQuery=vh::runtime.exists(onRoad);
        problemDetail[0]=0;
        auto drivable=[&](float right,float dy){return vh::invoke<bool>(onRoad,along(point,heading,right,dy),Entity{});};
        // Junctions stay strict at 8 m either way.
        for(float dy:{-8.f,0.f,8.f})if(crossStreet(heading,along(point,heading,0,dy+junctionAhead)))return "cross-street node";
        // Test7: a Hellion was sent to, and stopped in, a right-turn lane whose road-side
        // edge was continuous; the cross street was beyond the 8 m check. Keep the
        // approach to a junction clear too, for the choice and the arrival alike.
        for(float dy:{16.f,24.f})if(crossStreet(heading,along(point,heading,0,dy+junctionAhead))){
            char node[64];strcpy_s(node,problemDetail);
            sprintf_s(problemDetail," / cross street %.0f m ahead%s",dy,node);
            return "junction ahead";
        }
        // 0.7 Test #2: the edge only has to run the car's own length. A driveway or
        // parked car 8 m beyond the stop point refused a good curb.
        const float c=std::cos(heading),s=std::sin(heading);
        for(float dy:{-4.5f,4.5f}){
            const auto station=along(point,heading,0,dy);
            alignas(16) Vector3 edge{};
            if(vh::invoke<bool>(roadSide,station,0,&edge)){
                const float dx=edge.x-point.x,dyw=edge.y-point.y,across=c*dx+s*dyw,slip=-s*dx+c*dyw-dy;
                // Test6: road-side answers come from path nodes and jump where links change
                // width (bike lane, driveway, bridge joint). Two cars 0.9 and 3.2 m from
                // their point were refused on continuous paving. A jump refuses only when
                // the surface agrees: road continues to the right, or the wheel track ends.
                if((std::abs(across)>1.5f || std::abs(slip)>5.f) &&
                   (!roadQuery || drivable(2.f,dy) || (!drivable(0,dy) && !drivable(-1.2f,dy)))){
                    sprintf_s(problemDetail," / edge %.1f m across, %.1f m along at %+.1f m",across,slip,dy);
                    return "right edge not continuous";
                }
            }else if(lateral){
                if(!roadQuery || drivable(2.f,dy))return "road continues to the right";
            }
        }
        if(lateral && roadQuery){
            if(drivable(2.f,0))return "traffic lane to the right";
            // Test5: a truck was sent to a road-side answer inside a shop forecourt.
            // Drivable road must reach the stop point from the lane side.
            if(!drivable(0,0) && !drivable(-1.2f,0))return offRoad;
        }
        if(lateral){
            // Test5: a pickup stopped half in the lane under a speed sign. Nothing solid
            // may stand at mirror height along the kerb side of the parked footprint,
            // or between the lane and the stop point.
            Vector3 hit{},normal{};
            auto from=along(point,heading,.6f,-2.6f),to=along(point,heading,.6f,2.6f);
            from.z+=1.f;to.z+=1.f;
            if(PriorityScene::shopRay(from,to,hit,normal))return "obstruction beside the stop point";
            from=along(point,heading,-3.f,-8.f);to=point;from.z+=.7f;to.z+=.7f;
            if(PriorityScene::shopRay(from,to,hit,normal))return "obstruction on the way in";
        }
        return nullptr;
    }
    // One line per distinct reason in a row, per stop, keeps a long search readable.
    const char* lastRejected=nullptr;
    void logRejection(Vehicle target,Vector3 point,const char* why){
        if(why==lastRejected)return;
        lastRejected=why;
        const auto local=GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(target,point);
        char note[208];
        sprintf_s(note,"Pull-over / roadside rejected / %s%s / right %.1f m / ahead %.1f m",why,problemDetail,local.x,local.y);
        fleetSample(note);
    }
    // nullptr when the point is usable; otherwise the logged reason.
    const char* rejection(Vehicle target,Vector3 point){
        const char* why=stopProblem(point,roadCourse(target,point,.5f),true);
        if(why)logRejection(target,point,why);
        return why;
    }
    // Test 9 investigation (read-only, at most maxTraces lines per stop, each before the site's existing
    // line): the map's answer against the point actually picked, and what an arrival check saw. Ground
    // right: -2 level for 2.5 m, -1 no ground, else the step's offset. Graph reads: -1 unavailable.
    static constexpr unsigned maxTraces=8;
    unsigned traces=0;
    ULONGLONG requestedAt=0;
    static inline char arrivalNote[80]{}; // arrivalProblem()'s last readings, consumed by arrivalTrace()
    ULONGLONG sinceRequest() const {
        const ULONGLONG t=GetTickCount64();
        return requestedAt && t>=requestedAt?t-requestedAt:0;
    }
    // fromWalk: the paved-margin walk (mapped = its lane sample, groundRight = paved width), else a road-side answer.
    void chosen(Vehicle target,Vector3 point,const char* how,Vector3 mapped,float heading,float slide,float groundRight,bool fromWalk){
        onStrip=false;
        if(traces+2<maxTraces){ // two lines stay reserved for the halt and the settled car
            ++traces;
            constexpr uint64_t graphQuery=0x03AC94F6EDA40B54ull;
            const auto mapLocal=GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(target,mapped);
            const auto carAt=position(target);
            const float moved=std::cos(heading)*(point.x-mapped.x)+std::sin(heading)*(point.y-mapped.y);
            // One read: with the pick itself off the graph, the lane edge lies within 1.2 m to its left.
            const int graphHere=vh::runtime.exists(graphQuery)?int(vh::invoke<bool>(graphQuery,point,Entity{})):-1;
            char traceLine[400];
            _snprintf_s(traceLine,sizeof(traceLine),_TRUNCATE,"Pull-over / trace / pick +%llu ms / %s %.1f %.1f %.1f, right %.1f m ahead %.1f m / picked %.1f %.1f %.1f, %+.2f m right of it / %s / graph at picked %d / %s %.2f / course %.1f deg / car %.1f %.1f %.1f at %.1f deg",
                sinceRequest(),fromWalk?"lane sample":"map answer",mapped.x,mapped.y,mapped.z,mapLocal.x,mapLocal.y,
                point.x,point.y,point.z,moved,
                fromWalk?"no map answer usable, paved walk":slide>0.f?"map answer off graph at 0 and 1.2 m left, moved to lane":"map answer on or within 1.2 m of graph",
                graphHere,fromWalk?"walk width":"ground right",groundRight,heading*57.2958f,
                carAt.x,carAt.y,carAt.z,GET_ENTITY_HEADING(target)*57.2958f);
            fleetSample(traceLine);
        }
        const auto local=GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(target,point);
        char note[160];
        sprintf_s(note,"Pull-over / stop point / %s / right %.1f m / ahead %.1f m",how,local.x,local.y);
        fleetSample(note);
    }
    static constexpr const char* noMargin="no paved margin edge";
    static constexpr const char* widensRight="paved lane widens to the right";
    static constexpr const char* kerbMerge="kerb beyond a safe merge";
    static constexpr const char* kerbOccupied="kerb strip occupied";
    static constexpr const char* stripNoLane="roadside strip without lane beside it";
    static constexpr const char* stripStep="roadside strip not level";
    static constexpr const char* stripRoad="road beyond the roadside strip";
    static constexpr const char* stripMerge="roadside strip beyond a safe merge";
    static constexpr const char* stripOccupied="roadside strip occupied";
    static constexpr const char* stripObstructed="roadside strip obstructed";
    static constexpr const char* stripOpen="roadside strip not kerbed";
    static constexpr const char* stripEntry="roadside strip entry occupied";
    // Test11: pedestrians and standing vehicles in the parked footprint (body plus 0.5 m, 1 m
    // fore and aft) or on the way in from the lane (from 3 m left, 12 m back), at the stop
    // point `at` along `course`. One roster read each. skip: a vehicle never counted (the
    // officer's). nullptr when clear, else the kind, with problemDetail.
    const char* entryBlocked(Vehicle target,Vector3 at,float course,Vehicle skip) const {
        float ownW=.95f,ownL=2.3f;bodyHalf(target,ownW,ownL);
        const float c=std::cos(course),s=std::sin(course);
        auto along2=[&](Vector3 p,float& r,float& a){const float dx=p.x-at.x,dy=p.y-at.y;r=c*dx+s*dy;a=-s*dx+c*dy;};
        auto hits=[&](Vector3 p,float radius){
            if(std::abs(p.z-at.z)>3.f)return false;
            float r=0,a=0;along2(p,r,a);
            if(std::abs(r)<ownW+.5f+radius && std::abs(a)<ownL+1.f+radius)return true;
            const float t=std::clamp(((r+3.f)*3.f+(a+12.f)*12.f)/153.f,0.f,1.f);
            return std::hypot(r+3.f-3.f*t,a+12.f-12.f*t)<ownW+.5f+radius;
        };
        const auto driverPed=GET_PED_IN_VEHICLE_SEAT(target,-1);
        if(!exists(driverPed))return nullptr;
        std::vector<Ped> peds;
        if(nearbyRoster(driverPed,peds))
            for(const auto ped:peds){
                if(!exists(ped) || exists(GET_VEHICLE_PED_IS_USING(ped,FALSE)))continue;
                const auto p=position(ped);
                if(!hits(p,.4f))continue;
                float r=0,a=0;along2(p,r,a);
                sprintf_s(problemDetail," / pedestrian %.1f m right, %+.1f m along",r,a);return "pedestrian";
            }
        std::vector<Vehicle> cars;readNearbyVehicles(driverPed,cars);
        for(const auto car:cars){
            if(car==target || car==skip || !exists(car) || GET_ENTITY_SPEED(car)>=1.f)continue;
            const auto p=position(car);
            if(!hits(p,.95f))continue;
            float r=0,a=0;along2(p,r,a);
            sprintf_s(problemDetail," / standing vehicle %.1f m right, %+.1f m along",r,a);return "vehicle";
        }
        return nullptr;
    }
    float stripLeft=0;  // a strip point's distance right of the graph edge it follows
    static constexpr float stripInset=1.4f;
    bool onStrip=false; // the point stands on a strip beside the graph: the body must clear the lane
    bool shoulder(Vehicle target,float lead,Vector3& point) {
        std::vector<Vehicle> cars;
        const auto driverPed=GET_PED_IN_VEHICLE_SEAT(target,-1);
        if(!exists(driverPed))return false;
        readNearbyVehicles(driverPed,cars);
        // One lookup tries up to nine points. Sample each car only once.
        // Occupancy in the target's road frame: a car-sized box, so traffic in the
        // next lane no longer blocks a free curb the way a 6 m sphere did.
        std::vector<Vector3> occupied;
        occupied.reserve(cars.size());
        for(const auto car:cars)if(car!=target && exists(car))occupied.push_back(GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(target,position(car)));
        auto clear=[&](Vector3 p) {
            const auto local=GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(target,p);
            for(const auto& at:occupied)if(overlaps(at,local))return false;
            return true;
        };
        // Test9: a Red Mesa and a Boxville were slid 1 m left from a map answer off the graph and
        // stopped angled, rear in traffic; the level strip beside the lane was never used. Before
        // any slide: from a near answer (graph edge E within 2.75 m left of it), measured level
        // ground E..E+2.6 with the lane beside it at -4.5/0/+4.5/+9 m along, no kerb and no road
        // beyond. The car then stands at E+1.4 (inside a measured kerb if one is further),
        // fully off the lane and never deeper. 1: usable (at), 0: no verdict (no edge near or
        // no ground; the old slide applies), -1: measured and refused (stripWhy), no slide.
        constexpr uint64_t graphRoad=0x03AC94F6EDA40B54ull;
        const char* stripWhy=nullptr;
        float stripPast=0;
        auto graph=[&](Vector3 p){return vh::invoke<bool>(graphRoad,p,Entity{});};
        // Test11: the target's own body sets the strip. Inset: its half width plus 0.4 m from
        // the graph edge (at least 1.4 m); level ground measured across its whole width plus
        // 0.2 m, so a wide or long vehicle is refused here, not after it arrives.
        float ownW=.95f,ownL=2.3f;bodyHalf(target,ownW,ownL);
        const float inset=(std::max)(stripInset,ownW+.4f),stripReach=(std::max)(2.6f,inset+ownW+.2f);
        // Test11: an unkerbed strip counts only with a parked row beyond it: a standing vehicle
        // within 12 m along, its near side at least 1 m outside the parked body, its centre at
        // most 9 m from the graph edge (a roadside row, not a lot). Its distance, else 0.
        float rowOut=0;
        auto parkedRow=[&](Vector3 edge,float course,Vector3 at)->float{
            const float c=std::cos(course),s=std::sin(course);
            for(const auto car:cars){
                if(car==target || !exists(car) || GET_ENTITY_SPEED(car)>.5f)continue;
                const auto p=position(car);
                const float u=c*(p.x-edge.x)+s*(p.y-edge.y),v=-s*(p.x-at.x)+c*(p.y-at.y);
                if(std::abs(v)>12.f || std::abs(p.z-at.z)>2.f || u>9.f)continue;
                float hw=.95f,hl=2.3f;bodyHalf(car,hw,hl);
                if(u-hw>=inset+ownW+1.f)return u;
            }
            return 0.f;
        };
        // Test11: from a graph edge E directly. kerbed: the strip must end at a measured kerb
        // within reach (a bike lane or shoulder bounded by a kerb), or a parked row.
        auto stripAt=[&](Vector3 edge,float course,bool kerbed,Vector3& at)->int{
            at=along(edge,course,inset,0);rowOut=0;
            const float reaches[]{.5f,1.f,1.5f,2.f,2.6f,stripReach};
            const int samples=stripReach>2.6f?6:5;
            for(float dy:{-4.5f,0.f,4.5f,9.f}){
                const auto base=along(edge,course,0,dy);
                float level=0;
                if(!groundAt(base,level) || std::abs(level-base.z)>=2.5f)return 0;
                if(!graph(along(base,course,-.5f,0))){
                    sprintf_s(problemDetail," / no lane at %+.1f m",dy);stripWhy=stripNoLane;return -1;
                }
                for(int i=0;i<samples;++i){
                    const float r=reaches[i];
                    float z=0;
                    if(!groundAt(along(base,course,r,0),z))return 0;
                    if(std::abs(z-level)>=.08f){
                        sprintf_s(problemDetail," / step %.1f m past the graph edge at %+.1f m",r,dy);stripWhy=stripStep;return -1;
                    }
                    level=z;
                }
                for(float r:{inset,stripReach})if(graph(along(base,course,r,0))){
                    sprintf_s(problemDetail," / road %.1f m past the graph edge at %+.1f m",r,dy);stripWhy=stripRoad;return -1;
                }
            }
            const float kerb=kerbRight(at,course);
            if(kerbed && kerb<0.f && (rowOut=parkedRow(edge,course,at))<=0.f){
                strcpy_s(problemDetail," / no measured kerb or parked row beyond");stripWhy=stripOpen;return -1;
            }
            if(kerb>kerbFit)at=along(at,course,kerb-kerbInset,0);
            problemDetail[0]=0;
            if(!mergeOk(GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(target,at))){stripWhy=stripMerge;return -1;}
            if(!clear(at)){stripWhy=stripOccupied;return -1;}
            if(entryBlocked(target,at,course,Vehicle{})){stripWhy=stripEntry;return -1;}
            Vector3 hit{},normal{};
            for(float side:{-1.f,1.f}){
                auto from=along(at,course,side,-2.6f),to=along(at,course,side,2.6f);from.z+=1.f;to.z+=1.f;
                if(PriorityScene::shopRay(from,to,hit,normal)){stripWhy=stripObstructed;return -1;}
            }
            auto from=along(at,course,-3.f,-8.f),to=at;from.z+=.7f;to.z+=.7f;
            if(PriorityScene::shopRay(from,to,hit,normal)){stripWhy=stripObstructed;return -1;}
            // Junctions and edge continuity along the graph edge the strip follows (the strip
            // itself is measured above; a road-side answer left of the strip is no jump).
            stripWhy=stopProblem(edge,course,false);
            if(stripWhy)return -1;
            stripLeft=std::cos(course)*(at.x-edge.x)+std::sin(course)*(at.y-edge.y);
            return 1;
        };
        // An answer off the graph: E is the first graph sample walking left, within 2.75 m.
        auto strip=[&](Vector3 answer,float course,Vector3& at)->int{
            if(!vh::runtime.exists(graphRoad))return 0;
            stripPast=0;
            for(int i=1;i<=11 && stripPast==0.f;++i)if(graph(along(answer,course,-.25f*i,0)))stripPast=.25f*i;
            if(stripPast==0.f)return 0;
            return stripAt(along(answer,course,-stripPast,0),course,false,at);
        };
        // Prefer the nearest real shoulder over the next traffic lane, in 6 m steps.
        // Look up to 48 m further so a wide junction is crossed, not used.
        for(float extra:{0.f,6.f,12.f,18.f,24.f,30.f,36.f,42.f,48.f}) {
            const auto sample=GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(target,{3.2f,lead+extra,0,0});
            alignas(16) Vector3 found{};
            if(vh::invoke<bool>(roadSide,sample,0,&found) && gps::validDestination({found.x,found.y,found.z}) &&
               distance(found,sample)<13.f && std::abs(found.z-sample.z)<3.f) {
                const auto local=GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(target,found);
                // Already beside the edge (0.8 m) through three or more lanes (11 m).
                // Test5: points 8.6 m right, 19.3 m ahead steered a pickup sideways into
                // a junction. Keep the merge at about 1 in 3 or shallower.
                if(mergeOk(local) && local.y>=lead*.75f && clear(found)) {
                    // Test6: answers past an open bike lane or a bridge margin were refused
                    // as off the road. Slide up to 2 m back toward the lane, never closer
                    // than 2.4 m right of the car and only into free space. Obstructions
                    // are never slid around: that left a pickup half in the lane (Test5).
                    const float h=roadCourse(target,found,.5f);
                    for(float slide:{0.f,.5f,1.f,1.5f,2.f}){
                        const auto p=along(found,h,-slide,0);
                        if(slide>0.f && (GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(target,p).x<2.4f || !clear(p)))break;
                        const char* why=rejection(target,p);
                        if(why==offRoad && slide==0.f){
                            Vector3 at{};
                            const int verdict=strip(found,h,at);
                            if(verdict>0){
                                char how[64];sprintf_s(how,"roadside strip, answer %.2f m past the graph",stripPast);
                                chosen(target,at,how,found,h,0.f,stripPast,false);onStrip=true;point=at;return true;
                            }
                            if(verdict<0){logRejection(target,at,stripWhy);break;}
                        }
                        if(!why){
                            // A measured kerb more than 1.6 m beyond: park 1.3 m inside it,
                            // over the strip (bike lane, shoulder), or not here at all.
                            const float kerb=kerbRight(p,h);
                            if(kerb>kerbFit){
                                const auto q=along(p,h,kerb-kerbInset,0);
                                const char* blocked=!mergeOk(GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(target,q))?kerbMerge:
                                                    !clear(q)?kerbOccupied:nullptr;
                                if(blocked){
                                    sprintf_s(problemDetail," / kerb %.2f m beyond the road side",kerb);
                                    logRejection(target,q,blocked);break;
                                }
                                if(rejection(target,q))break;
                                char how[64];sprintf_s(how,"road side, kerb %.2f m beyond",kerb);
                                chosen(target,q,how,found,h,slide,kerb,false);point=q;return true;
                            }
                            // Test11: a Hellion stopped on an on-graph answer at the lane line, a
                            // hatched buffer and kerbed bike lane level beside it. With no kerb in
                            // reach, look past the graph edge (within 2.75 m) for a kerbed strip
                            // that takes the whole body; otherwise keep the answer (narrow edge).
                            if(kerb==kerbLevel && vh::runtime.exists(graphRoad)){
                                float reach=-1.f;
                                for(int i=1;i<=11 && reach<0.f;++i)if(!graph(along(p,h,.25f*i,0)))reach=.25f*(i-1);
                                if(reach>=0.f){
                                    Vector3 at{};
                                    const int verdict=stripAt(along(p,h,reach,0),h,true,at);
                                    if(verdict>0){
                                        char how[96];
                                        if(rowOut>0.f)sprintf_s(how,"strip beyond the graph edge %.2f m right of the answer, parked row %.1f m out",reach,rowOut);
                                        else sprintf_s(how,"strip beyond the graph edge %.2f m right of the answer",reach);
                                        chosen(target,at,how,found,h,0.f,reach,false);onStrip=true;point=at;return true;
                                    }
                                    char kept[160];
                                    sprintf_s(kept,"Pull-over / road side kept / strip %.2f m right: %s%s",reach,verdict<0?stripWhy:"no ground measured",verdict<0?problemDetail:"");
                                    fleetSample(kept);
                                }
                            }
                            char how[48];
                            if(slide>0.f)sprintf_s(how,"road side slid %.1f m left",slide);
                            else strcpy_s(how,"road side");
                            chosen(target,p,how,found,h,slide,kerb,false);point=p;return true;
                        }
                        if(why!=offRoad)break;
                    }
                }
            }
        }
        // Paved margin with no usable road-side point: bridge shoulder, bike lane or
        // parking strip. Test5 video: fixed samples 3.5 and 2.7 m right missed every
        // margin wider than a shoulder. Walk right of the lane centre along the road
        // to the first unpaved sample and park 1.3 m inside the last paved one.
        // Only the right side is walked, so opposing lanes are never reached.
        constexpr uint64_t onRoad=0x03AC94F6EDA40B54ull;
        if(!vh::runtime.exists(onRoad))return false;
        for(float extra:{0.f,6.f,12.f,18.f,24.f}) {
            const float ahead=lead+extra;
            const auto center=GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(target,{0,ahead,0,0});
            const float heading=roadCourse(target,center,.5f);
            Vector3 hit{},normal{};
            // The probe point follows the car's pitch; on a crest or sag 40 m out it
            // can sit well off the ground, so the ground ray reaches 2.5 m up, 3 m down.
            const auto ground=groundAt;
            // Paving off the road graph counts only level with the lane, within 8 cm per
            // step: a kerb, pavement or verge bank ends the walk.
            float level=0;
            const bool measured=ground(center,level) && std::abs(level-center.z)<2.5f;
            if(!measured && !vh::invoke<bool>(onRoad,center,Entity{}))continue;
            bool wasGraph=false;
            auto paved=[&](Vector3 p){
                wasGraph=false;
                if(vh::invoke<bool>(onRoad,p,Entity{})){wasGraph=true;return true;}
                float z=0;
                if(!measured || !ground(p,z) || std::abs(z-level)>=.08f)return false;
                level=z;return true;
            };
            // Test11 diagnostic: how much of the paving is road graph (an apron or a parking
            // entrance reads as wide paving beyond a narrower graph).
            float last=-1.f,graphTo=-1.f;
            for(int i=0;i<=28 && paved(along(center,heading,.25f*i,0));++i){
                last=.25f*i;
                if(wasGraph && (i==0 || graphTo==last-.25f))graphTo=last;
            }
            // Edge 3.4-6.75 m right of the car's own line: a lane shoulder up to a lane
            // plus a bike lane or parking strip. Test6: a 3.5 m lane with a marked bike
            // lane ends about 3.5 m out, below the old 4 m floor. The car then sits at
            // most about 0.6 m over its own lane line, with the edge at its right side.
            if(last<3.4f || last>6.9f){
                sprintf_s(problemDetail," / paved to %.2f m, graph to %.2f m",last,graphTo);
                logRejection(target,center,noMargin);
                // Test10: an Animus passed an open apron with a parked row (paved to 7 m). Wide
                // paving beyond the graph gets the same strip test from the graph edge: body
                // sized, a measured kerb or parked row beyond, entry and footprint clear.
                // A bare level forecourt has neither and stays refused (Test5).
                if(last>6.9f && graphTo>=0.f){
                    Vector3 at{};
                    const int verdict=stripAt(along(center,heading,graphTo,0),heading,true,at);
                    if(verdict>0){
                        char how[96];
                        if(rowOut>0.f)sprintf_s(how,"paved apron beyond the graph edge, parked row %.1f m out",rowOut);
                        else strcpy_s(how,"paved apron beyond the graph edge, kerbed");
                        chosen(target,at,how,center,heading,0.f,last,true);onStrip=true;point=at;return true;
                    }
                    if(verdict<0)logRejection(target,at,stripWhy);
                }
                continue;
            }
            const float side=last-1.3f;
            if(ahead<3.2f*side)continue;   // merge 1 in 3 or shallower, as for road-side points
            const auto candidate=along(center,heading,side,0);
            if(!clear(candidate) || vh::invoke<bool>(onRoad,along(center,heading,side+2.f,0),Entity{}))continue;
            // Test7: a Bobcat chose a 5.5 m margin where a right-turn lane opened just
            // beyond, then was refused on arrival (which probes 2.6 m right over 4.5 m
            // either way) and drifted into that lane. Probe the same span here, and on.
            bool widens=false;
            for(float dy:{-4.5f,4.5f,9.f})if(!widens && vh::invoke<bool>(onRoad,along(center,heading,side+2.6f,dy),Entity{})){
                sprintf_s(problemDetail," / road %.1f m right at %+.1f m",side+2.6f,dy);
                widens=true;
            }
            if(widens){logRejection(target,candidate,widensRight);continue;}
            // The strip runs the car's length on both wheel tracks.
            bool runs=true;
            for(float dy:{-3.f,3.f})runs=runs && paved(along(center,heading,side,dy)) && paved(along(center,heading,last,dy));
            if(!runs)continue;
            // No rail or barrier between the lane and the edge.
            auto from=center,to=along(center,heading,last,0);from.z+=.55f;to.z+=.55f;
            if(PriorityScene::shopRay(from,to,hit,normal))continue;
            if(!rejection(target,candidate)){
                char how[48];sprintf_s(how,"margin edge %.2f m",last);
                chosen(target,candidate,how,center,heading,0.f,last,true);point=candidate;return true;
            }
        }
        return false;
    }
    void approachCurb(Ped ped,Vehicle car) {
        const auto local=GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(car,curb);
        finalApproach=local.y<36.f;
        // One stable target heading per stop point: the road there, not the car's nose.
        roadHeading=roadCourse(car,curb,1.f);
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
    // Re-check from the car's actual position: beside the road edge, and the
    // curb still free of a junction and continuous. With no road-side answer
    // (bridge-style fallback), on-road must confirm nothing drivable continues
    // right of the car here or 8 m either way; without that query, no stop.
    // 0.7 Test #2: a road-side query from inside the lane can snap to another node
    // and report a far edge although the car is at the curb. A far or missing edge
    // is then accepted only if nothing drivable lies right of the car over its length.
    // `positional` marks problems a short final park to the same curb can fix.
    const char* arrivalProblem(Vector3 at,bool& positional) const {
        alignas(16) Vector3 edge{};
        problemDetail[0]=0;
        const bool edgeKnown=vh::invoke<bool>(roadSide,at,0,&edge);
        // Test 9: what this check read, for arrivalTrace(). -9 / -1: not reached.
        float groundSeen=-9.f;int laneSeen=-1;
        auto noteArrival=[&]{
            _snprintf_s(arrivalNote,sizeof(arrivalNote),_TRUNCATE,"map edge %d %.1f m, ground right %.2f, lane over length %d",
                        int(edgeKnown),edgeKnown?distance(at,edge):-1.f,groundSeen,laneSeen);
        };
        noteArrival();
        positional=true;
        if(!edgeKnown || distance(at,edge)>2.5f){
            constexpr uint64_t onRoad=0x03AC94F6EDA40B54ull;
            if(!vh::runtime.exists(onRoad))return edgeKnown?"not beside the road edge":"no roadside evidence";
            for(float dy:{-4.5f,0.f,4.5f}){
                if(vh::invoke<bool>(onRoad,along(at,roadHeading,2.6f,dy),Entity{})){
                    // Test7: which probe found road, and how far the edge answer was.
                    if(edgeKnown)sprintf_s(problemDetail," / edge %.1f m away, road 2.6 m right at %+.1f m",distance(at,edge),dy);
                    else sprintf_s(problemDetail," / no edge, road 2.6 m right at %+.1f m",dy);
                    return edgeKnown?"not beside the road edge":"traffic lane to the right";
                }
            }
        }
        // Test8: a near road-side answer is not proof. The car's own footprint must reach
        // a measured kerb: centre within 1.6 m of it, as the choice requires.
        const float kerb=kerbRight(at,roadHeading);
        groundSeen=kerb;noteArrival();
        if(kerb>kerbFit){
            sprintf_s(problemDetail," / kerb %.2f m right of centre",kerb);
            return "not at the kerb";
        }
        // Test9: a near road-side answer skipped the road probes, so a car on level ground
        // with no kerb in 2.5 m could be announced inside a lane. Level ground plus
        // drivable road 2.6 m right over the whole car length is a lane. A driveway or a
        // graph jump covers only part of the length; no ground measured gives no verdict.
        constexpr uint64_t onRoad=0x03AC94F6EDA40B54ull;
        if(kerb==kerbLevel && edgeKnown && vh::runtime.exists(onRoad)){
            bool lane=true;
            for(float dy:{-4.5f,0.f,4.5f})lane=lane && vh::invoke<bool>(onRoad,along(at,roadHeading,2.6f,dy),Entity{});
            laneSeen=int(lane);noteArrival();
            if(lane){
                strcpy_s(problemDetail," / level ground, road 2.6 m right over the car's length");
                return "traffic lane to the right";
            }
        }
        // Test9: on a roadside strip the body must clear the lane: neither left corner on the graph.
        if(onStrip && vh::runtime.exists(onRoad)){
            float halfWidth=0,halfLength=0;bodyHalf(vehicle,halfWidth,halfLength);
            for(float tip:{halfLength,-halfLength})
                if(vh::invoke<bool>(onRoad,GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(vehicle,{-halfWidth,tip,0,0}),Entity{})){
                    sprintf_s(problemDetail," / left %s corner on the road, body %.1f x %.1f m",tip>0.f?"front":"rear",2.f*halfWidth,2.f*halfLength);
                    return "body in the lane";
                }
        }
        // Test9: a Red Mesa at 16 and a Boxville at 13 degrees (Test8: 17) stopped rear in traffic.
        // Without a measured kerb to stop against, the car must lie within 10 degrees of the road.
        if(kerb<0.f && misalignment()>looseAngle){
            sprintf_s(problemDetail," / angle %.0f deg, no measured kerb",misalignment()*57.2958f);
            return "angled at the stop point";
        }
        positional=false;
        // Continuity and junctions where the car actually is, at the curb's lateral
        // offset, in the road's frame so an angled car still samples along the kerb.
        // On a strip the edge is the graph edge it follows. Junctions about the stop point.
        const float c=std::cos(roadHeading),s=std::sin(roadHeading);
        const float right=c*(curb.x-at.x)+s*(curb.y-at.y)-(onStrip?stripLeft:0.f);
        return stopProblem(along(at,roadHeading,right,0),roadHeading,false,-s*(curb.x-at.x)+c*(curb.y-at.y));
    }
    const char* arrivalProblem(Vector3 at) const {bool positional=false;return arrivalProblem(at,positional);}
    bool crept=false;       // one slow final park to the same curb per stop point
    bool realigned=false;   // one straightening park when within 2.5 m of the point
    unsigned approachGrants=0;
    ULONGLONG creepUntil=0;
    // Test6: a Raiden's first usable point came 44 s into the 45 s budget and the stop
    // timed out mid-approach. A newly chosen point gets the time a 3 m/s approach needs
    // plus 6 s to settle (8-20 s), at most twice per stop. Nothing is added while wandering.
    void grantApproach(Vector3 at,float speed,ULONGLONG now){
        if(approachGrants>=2 || now>=deadline)return;
        const float metres=distance(at,curb),need=std::clamp(metres/(std::max)(speed,3.f)+6.f,8.f,20.f);
        const ULONGLONG until=now+static_cast<ULONGLONG>(need*1000.f);
        if(until<=deadline)return;
        deadline=until;++approachGrants;
        char note[112];
        sprintf_s(note,"Pull-over / approach time / %.0f s for %.0f m / grant %u of 2",need,metres,approachGrants);
        fleetSample(note);
    }
    // Angle between the car and the road at the stop point, in radians.
    float misalignment() const {
        return std::abs(std::remainder(GET_ENTITY_HEADING(vehicle)-roadHeading,6.283185307f));
    }
    // Test6: a Yosemite 0.8 m from its point was refused while angled; it gets one
    // straightening park. Test9: the limit is not relaxed after it (was 26 degrees).
    float alignLimit() const {return .32f;}
    static constexpr float looseAngle=.17f; // about 10 degrees, without a measured kerb
    // Test 9, read-only: the car against the picked point along the road course, the last arrival readings,
    // and whether the left corners of a nominal 1.9 x 4.6 m box read on the road graph (two reads).
    // closing: the halt or the settled car, which may use the reserved lines.
    void arrivalTrace(const char* when,Vector3 at,bool closing){
        if(closing?traces>=maxTraces:traces+2>=maxTraces){arrivalNote[0]=0;return;}
        ++traces;
        constexpr uint64_t graphQuery=0x03AC94F6EDA40B54ull;
        const float c=std::cos(roadHeading),s=std::sin(roadHeading),dx=curb.x-at.x,dy=curb.y-at.y;
        int front=-1,rear=-1;
        if(vh::runtime.exists(graphQuery)){
            front=int(vh::invoke<bool>(graphQuery,GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(vehicle,{-.95f,2.3f,0,0}),Entity{}));
            rear=int(vh::invoke<bool>(graphQuery,GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(vehicle,{-.95f,-2.3f,0,0}),Entity{}));
        }
        char traceLine[400];
        _snprintf_s(traceLine,sizeof(traceLine),_TRUNCATE,"Pull-over / trace / %s +%llu ms / car %.1f %.1f %.1f at %.1f deg, %.1f mph / course %.1f deg, angle %.1f / picked %.1f %.1f %.1f, %+.2f m right %+.2f m ahead along course / %s / left corners on graph front %d rear %d (nominal 1.9 x 4.6 m)",
            when,sinceRequest(),at.x,at.y,at.z,GET_ENTITY_HEADING(vehicle)*57.2958f,GET_ENTITY_SPEED(vehicle)*2.23694f,
            roadHeading*57.2958f,misalignment()*57.2958f,curb.x,curb.y,curb.z,c*dx+s*dy,-s*dx+c*dy,
            arrivalNote[0]?arrivalNote:"no arrival read",front,rear);
        arrivalNote[0]=0;
        fleetSample(traceLine);
    }
    void stopLine(const char* what,Vector3 at) const {
        const auto off=GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(vehicle,curb);
        char note[256];
        sprintf_s(note,"Pull-over / %s / curb right %.1f m ahead %.1f m / angle %.0f deg / moved %.1f m since request",
                  what,off.x,off.y,misalignment()*57.2958f,distance(at,startAt));
        fleetSample(note);
    }
    // Release the halt and keep driving to a new point. Bounded: after three
    // refusals or 200 m the deadline is not extended and the stop times out normally.
    void rejectStop(const char* why,Vector3 at,ULONGLONG now,const char* detail=""){
        char what[160];sprintf_s(what,"stop rejected / %s%s",why,detail);
        arrivalTrace("declined",at,false);
        stopLine(what,at);
        if(haltIssued && vh::runtime.exists(stopHalt))vh::invoke<void>(stopHalt,vehicle);
        if(brakeHeld && vh::runtime.exists(handbrake))vh::invoke<void>(handbrake,vehicle,FALSE);
        haltIssued=curbHalt=brakeHeld=parking=finalApproach=hasShoulder=crept=realigned=false;creepUntil=0;
        stationarySince=crawlSince=0;nearestShoulder=10000.f;nextShoulderCheck=now;lastProgress=now;
        // Test5: restarts carried a car 250 m with traffic behind. No more time once it has gone 200 m.
        if(++stopRejects<=3 && distance(at,startAt)<200.f)deadline=(std::max)(deadline,now+30000);
        cruise=(std::max)(cruise,5.f);
        TASK_VEHICLE_DRIVE_WANDER(driver,vehicle,cruise,786603,FALSE);
    }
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
        // Never accept a yield inside a junction; keep observing or fall back.
        if(shifted && aligned && speed<1.25f && now<=observeUntil+500 && nearRoadEdge(at) && !crossStreet(GET_ENTITY_HEADING(vehicle),at)) {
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
        vehicle=target; driver=closest; owner=me; generation=shiftId; pursuit=flee; startAt=position(target);
        {std::lock_guard<std::mutex> lock(gate); activeTrafficStop=true;}
        lastProgress=GetTickCount64();deadline=lastProgress+45000;nextCheck=0;parked=false;crept=false;creepUntil=0;
        requestedAt=lastProgress;traces=0;arrivalNote[0]=0;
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
                // Test8: searching ramped cruise to 5 m/s and the SUV crawled in the
                // through lane with a queue behind. Slow to 8 m/s at most until a point is held.
                if(cruise>searchCruise) {
                    cruise=(std::max)(searchCruise,cruise-1.25f);
                    vh::invoke<void>(cruiseSpeed,driver,cruise);
                }
                hasShoulder=shoulder(vehicle,stoppingLead(speed),curb);
                if(hasShoulder){lastProgress=now;approachCurb(driver,vehicle);grantApproach(at,speed,now);}
            }
            bool atShoulder=false;
            if(!haltIssued && hasShoulder) {
                const float remaining=distance(at,curb);
                if(remaining+1.f<nearestShoulder){nearestShoulder=remaining;lastProgress=now;}
                const float goal=std::clamp(std::sqrt(5.6f*(std::max)(0.f,remaining-2.f)),1.5f,cruise);
                if(goal<cruise-.4f) {cruise=goal; vh::invoke<void>(cruiseSpeed,driver,cruise);}
                const auto offset=GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(vehicle,curb);
                const bool closeToPoint=remaining<=2.5f && std::abs(offset.x)<1.6f;
                const bool aligned=misalignment()<(closeToPoint?alignLimit():.32f);
                // Only a close arrival counts. Braking up to 9 m short left cars in a live lane.
                // Test11: an Animus was refused mid-correction, 1.1 m short at 4.6 mph. During the
                // one corrective park (5 s at most) re-check only once the car has settled.
                atShoulder=aligned && std::abs(offset.x)<1.6f && remaining<=4.f && speed<4.f &&
                           (!creepUntil || now>=creepUntil || (remaining<=1.5f && speed<.5f));
                const bool corrected=correctedCurb;
                const bool stalled=slow && now-lastProgress>=3500;
                if(!atShoulder && !parking && !slow && (offset.y< -1.f || remaining>nearestShoulder+3.f || now-lastProgress>=6500)) {
                    stopLine(offset.y< -1.f?"target lost / passed the stop point":
                             remaining>nearestShoulder+3.f?"target lost / moving away from the stop point":
                             "target lost / no progress for 6.5 s",at);
                    hasShoulder=false;finalApproach=realigned=false;nearestShoulder=10000.f;nextShoulderCheck=now;
                    cruise=(std::max)(cruise,5.f);
                    TASK_VEHICLE_DRIVE_WANDER(driver,vehicle,cruise,786603,FALSE);
                } else if(!finalApproach && !atShoulder && remaining<36.f && !settledEarly) {
                    // Re-sample from the current lane before committing to steering, only
                    // where the merge is no longer one a choice accepts. Test8: a 7.8 m
                    // point (choice limit 11 m) was dropped here at the old 7.5 m limit.
                    if(!mergeOk(offset) || offset.y<10.f) {
                        hasShoulder=shoulder(vehicle,std::clamp(offset.y,16.f,30.f),curb);
                        nearestShoulder=10000.f;nextShoulderCheck=now+500;
                        // Nothing new: keep the point only when no merge is needed (in line,
                        // ahead) and it is still independently valid and free. Never a
                        // steep sideways merge.
                        if(!hasShoulder && std::abs(offset.x)<.8f && offset.y>=4.f &&
                           !rejection(vehicle,curb) && spaceFree(vehicle,curb))hasShoulder=true;
                        if(!hasShoulder){
                            char what[96];
                            sprintf_s(what,"target lost / merge %.1f m right in %.1f m, no new point",offset.x,offset.y);
                            stopLine(what,at);
                        }
                    }
                    if(hasShoulder)approachCurb(driver,vehicle);
                } else if(finalApproach && !parking && !atShoulder && remaining<18.f && speed<10.f &&
                          offset.y>=0 && vh::runtime.exists(park)) {
                    // Test11: revalidate a strip's footprint and way in before committing to it.
                    if(onStrip && entryBlocked(vehicle,curb,roadHeading,GET_VEHICLE_PED_IS_USING(me,FALSE))){
                        rejectStop(stripEntry,at,now,problemDetail);return;
                    }
                    vh::invoke<void>(park,driver,vehicle,curb,roadHeading,1,1.4f,TRUE);
                    parking=true;
                }
                if(settledEarly && aligned && !atShoulder && !correctedCurb && offset.x>1.6f &&
                   !(IS_PED_ON_FOOT(me) && closeTo(me,vehicle,6.f))){
                    correctedCurb=true;
                    if(offset.y<6.f || offset.y>24.f)hasShoulder=shoulder(vehicle,12.f,curb);
                    if(hasShoulder){
                        cruise=4.f;lastProgress=now;crawlSince=0;parking=false;
                        nearestShoulder=10000.f;approachCurb(driver,vehicle);grantApproach(at,speed,now);
                    }
                }
                // Slow or parking and past the point, or stalled short in line (or after
                // the one correction): look again ahead. Bounded by rejectStop.
                else if(!atShoulder && (slow || parking) && (offset.y< -1.f || (stalled && (corrected || std::abs(offset.x)<1.6f))) &&
                        !(IS_PED_ON_FOOT(me) && closeTo(me,vehicle,10.f))){
                    // Within 2.5 m and in line but angled or just past: one straightening
                    // park onto the same point before giving up a position almost reached.
                    if(closeToPoint && !realigned && vh::runtime.exists(park)){
                        realigned=true;parking=true;lastProgress=now;crawlSince=0;
                        vh::invoke<void>(park,driver,vehicle,curb,roadHeading,1,1.4f,TRUE);
                        stopLine("final park / straighten at the stop point",at);
                        return;
                    }
                    rejectStop(offset.y< -1.f?"passed the stop point":"stranded short of the stop point",at,now);
                    return;
                }
            }
            // Never convert a failed shoulder lookup into an emergency stop at road speed.
            const bool officerAtWindow=speed<1.f && IS_PED_ON_FOOT(me) && closeTo(me,vehicle,6.f);
            // Revalidate before braking. An officer at the window always gets the halt.
            if(!haltIssued && atShoulder && !officerAtWindow){
                bool positional=false;
                if(const char* why=arrivalProblem(at,positional)){
                    // Up to 4 m short or beside the lane: one slow park onto the same
                    // validated curb, then the same re-check. Never a halt mid-lane.
                    if(positional && !crept && vh::runtime.exists(park)){
                        crept=true;creepUntil=now+5000;parking=true;lastProgress=now;
                        vh::invoke<void>(park,driver,vehicle,curb,roadHeading,1,1.4f,TRUE);
                        char what[160];sprintf_s(what,"final park / %s%s",why,problemDetail);
                        stopLine(what,at);
                        return;
                    }
                    rejectStop(why,at,now,problemDetail);return;
                }
            }
            if(!haltIssued && (atShoulder || officerAtWindow)){
                haltIssued=true;deadline=now+15000;curbHalt=atShoulder && !officerAtWindow;
                if(curbHalt){arrivalTrace("halt",at,true);stopLine("braking at roadside",at);}
            }
            if(haltIssued && now>=nextBrake){
                nextBrake=now+1250;
                if(speed>stoppedSpeed)BRING_VEHICLE_TO_HALT(vehicle,std::clamp(speed*1.8f,2.f,35.f),4000,FALSE,FALSE);
                if(speed<1.25f && vh::runtime.exists(handbrake)){vh::invoke<void>(handbrake,vehicle,TRUE);brakeHeld=true;}
            }
            if(!haltIssued || speed>stoppedSpeed)stationarySince=0;
            else if(hasShoulder && misalignment()>=alignLimit()) {
                stationarySince=0;
            } else if(!stationarySince || now-lastSpeedSample>900 || distance(at,stationaryAt)>.18f){
                stationarySince=now;stationaryAt=at;
            }
            lastSpeedSample=now;
            if(stationarySince && now-stationarySince>=settleTime){
                // Revalidate before announcing. Never send a car off from an officer on foot.
                if(curbHalt && !(IS_PED_ON_FOOT(me) && closeTo(me,vehicle,10.f))){
                    if(const char* why=arrivalProblem(at)){rejectStop(why,at,now,problemDetail);return;}
                }
                if(curbHalt)arrivalTrace("settled",at,true);
                stopLine(curbHalt?"stopped at roadside":"stopped beside officer or yield",at);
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
