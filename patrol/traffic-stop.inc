// Operates on the patrol script fiber. Only a civilian driving in front of the officer is eligible.
bool offenderHolds(Entity e);    // bad-drivers.inc: claimed by us, free to pull over
void offenderHandOver(Entity e);
struct TrafficStop {
    Vehicle vehicle{};
    Ped driver{},owner{},contact{};
    Vector3 curb{};
    float roadHeading=0;
    bool parking=false;
    struct Retry { Vehicle car{}; Ped ped{}; unsigned shiftId=0; ULONGLONG until=0; std::vector<Vector3> refused{}; bool missedEntrance=false; };
    Retry timedOut{};
    static constexpr uint64_t park=0x9715C8B1F0C1CB16ull;
    static constexpr float parkAngle=.174533f; // the park task's own angle argument, as the title and towing pass it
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
    // a curb, and how many restarts (stops refused after arrival, targets lost) there were.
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
    std::vector<bool> staysOut; // ordered again whenever they get back in, until custody or a medic takes over
    std::vector<Ped> claimed; // Test 10: a street driver kept climbing back in; claimed people stay where they are told
    bool holds(Ped p) const {return p.valid() && std::find(claimed.begin(),claimed.end(),p)!=claimed.end();}
    void letGo(Ped p){
        const auto held=std::find(claimed.begin(),claimed.end(),p);
        if(held==claimed.end())return;
        bool mine=true;releaseRunner(p,mine);
        claimed.erase(held);
    }
    void handOver(Ped p){
        for(size_t i=0;i<orderedOut.size();++i)if(orderedOut[i]==p)staysOut[i]=false;
        letGo(p);
    }
    static constexpr uint64_t readLock=0xB0DB962C379802EBull;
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
    // With forStop, `plate` also receives aheadOf(me,false).car from the same walk. It stays unset without a full scan.
    static Front aheadOf(Ped me,bool forStop,bool refresh=true,std::optional<Vehicle>* plate=nullptr) {
        auto cruiser=GET_VEHICLE_PED_IS_USING(me,FALSE);
        if(!exists(cruiser) || GET_PED_IN_VEHICLE_SEAT(cruiser,-1)!=me) return {};
        Front target;
        Vehicle nearest{};
        float best=36.f,nearestAt=36.f;
        for(auto car:transportCandidates(me,position(me),refresh)) {
            if(car==cruiser || !exists(car) || IS_ENTITY_DEAD(car)) continue;
            const bool barred=forStop && (car==reservedTransportCar() || (IS_ENTITY_A_MISSION_ENTITY(car) && !offenderHolds(car)));
            if(barred && !plate) continue;
            const auto local=GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(cruiser,position(car));
            if(!ahead(local)) continue;
            if(local.y<nearestAt) {nearest=car; nearestAt=local.y;}
            if(barred || local.y>=best) continue;
            if(forStop) {
                const auto nose=GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(car,{0,1.f,0,0});
                if(!(GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(cruiser,nose).y-local.y>.5f)) continue;
            }
            auto ped=GET_PED_IN_VEHICLE_SEAT(car,-1);
            if(forStop && (!exists(ped) || IS_PED_A_PLAYER(ped) || !IS_PED_HUMAN(ped) || IS_PED_DEAD_OR_DYING(ped,FALSE) ||
               (IS_ENTITY_A_MISSION_ENTITY(ped) && !offenderHolds(ped)) || underOrder(ped) || isIncidentPed(ped))) continue;
            target={car,ped}; best=local.y;
        }
        if(plate) *plate=nearest;
        return target;
    }
    static bool fleeRoll() {
        static std::mt19937 rng(std::random_device{}());
        return std::bernoulli_distribution(.30)(rng);
    }
    static float stoppingLead(float speed) {
        return std::clamp(9.f+speed*.8f+speed*speed/5.6f,16.f,farthestLook);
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
    static float kerbRight(Vector3 point,float heading,float reach=kerbReach,float step=.25f){
        float level=0;
        if(!groundAt(point,level) || std::abs(level-point.z)>=2.5f)return -1.f;
        for(int i=1;step*i<=reach;++i){
            float z=0;
            if(!groundAt(along(point,heading,step*i,0),z))return -1.f;
            if(std::abs(z-level)>=.08f)return step*(i-1);
            level=z;
        }
        return kerbLevel;
    }
    // R10: a 2.4 m wide car 0.55 m from the kerb was refused at 1.75 m from its centre. kerbFit
    // leaves a nominal 1.9 m body 0.65 m; any body gets that gap, if all of it is off the lane.
    static float bodyFit(float halfWidth){return (std::max)(kerbFit,halfWidth+.65f);}
    // R10: one low kerb up under a strip, far enough out (r) that the left wheels stay on the road side.
    static bool lowKerb(float rise,float r,float& mounted){
        if(mounted>=0.f || rise<.08f || rise>.18f || r<1.5f)return false;
        mounted=r;return true;
    }
    // A flat verge participates from the first scripted scan, subject to openGround().
    bool openMargin=false;
    // 0.8 Test 2: a pullout's kerb lies beyond kerbReach. As with a parked row, 9 m past the
    // lane edge is still the roadside; further is a lot. Walked in 0.5 m steps.
    static constexpr float pulloutDepth=9.f;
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
    // R11: the road graph can end inside a real lane, so a place just clear of it proves nothing where
    // level ground runs on. There the car stands one lane width (3.5 m) plus 0.5 m further right than
    // the least placement, or as far as level ground reaches when a physical edge comes first.
    static constexpr float laneRoom=4.f;
    // A strip point this far past the graph edge was moved in. Its way in crosses ground, and perhaps
    // an unmapped lane, beyond the 4 m entryBlocked() otherwise looks left. 11 m: the widest merge.
    static float entryReach(float past){return past>3.f?11.f:4.f;}
    float heldReach() const {return entryReach(onStrip?stripLeft:0.f);}
    // Any corner or side of the car's outline on the road graph, standing at `at` along `course`.
    static bool bodyOnRoad(Vehicle car,Vector3 at,float course){
        constexpr uint64_t onRoad=0x03AC94F6EDA40B54ull;
        if(!vh::runtime.exists(onRoad))return false;
        float ownW=.95f,ownL=2.3f;bodyHalf(car,ownW,ownL);
        for(float side:{-ownW,ownW})for(float tip:{ownL,-ownL,0.f})
            if(vh::invoke<bool>(onRoad,along(at,course,side,tip),Entity{}))return true;
        return false;
    }
    // The merge a stop point may ask for: 0.8-11 m right, at about 1 in 3 or shallower.
    static bool mergeOk(Vector3 local,float slope=3.2f){
        return local.x>=.8f && local.x<=11.f && local.y>=slope*local.x;
    }
    // R19: at walking to searching pace PARK has taken cars 7.2 to 7.5 m over within 15.2 to 15.7 m (four stops in
    // R17 and R18 play). The 1 in 3.2 above came from a pickup sent across at road speed, and still holds there.
    static constexpr float slowMerge=2.4f,slowMergeSpeed=6.f;
    float mergeSlope(Vehicle target) const {
        return planned && !directed && GET_ENTITY_SPEED(target)<=slowMergeSpeed?slowMerge:3.2f;
    }
    // R12: a GV3's point read 8.9 m right in the car's own frame, and 14.4 m a second later: the road bent
    // between them. The chord of the car's lane lies at half the turn from the road's course at the car
    // to its course at `p`; across that chord a point keeps its distance from the lane.
    static float laneChord(Vehicle target,Vector3 p){
        const float own=roadCourse(target,position(target),.5f);
        const float chord=own+.5f*std::remainder(roadCourse(target,p,.5f)-own,6.283185307f);
        // R19: beside a side street the nearest node can be the side street's, up to 28 degrees off, and the lane
        // drawn from it left the road: 181 stations of one session began off the road and were never looked at.
        // Where that line leaves the road graph and the car's own heading stays on it, the car's heading counts.
        constexpr uint64_t onRoad=0x03AC94F6EDA40B54ull;
        const float nose=GET_ENTITY_HEADING(target);
        if(!planned || laneShift!=0.f || std::abs(std::remainder(chord-nose,6.283185307f))<.05f ||
           !vh::runtime.exists(onRoad))return chord;
        const auto at=position(target);
        const float ahead=std::hypot(p.x-at.x,p.y-at.y);
        auto onGraph=[&](float course){
            int n=0;
            for(float part:{.4f,.7f,1.f})n+=vh::invoke<bool>(onRoad,along(at,course,0,ahead*part),Entity{})?1:0;
            return n;
        };
        return onGraph(chord)<onGraph(nose)?nose:chord;
    }
    // `p` as a merge from the car's lane: x right, y ahead. On a straight road, the road's own frame.
    static Vector3 mergeLocal(Vehicle target,Vector3 p){
        // laneShift: zero except while a car already at the edge looks for its next place (R13).
        const float chord=laneChord(target,p);
        const auto from=along(position(target),chord,laneShift,0);
        const float c=std::cos(chord),s=std::sin(chord),dx=p.x-from.x,dy=p.y-from.y;
        return {c*dx+s*dy,-s*dx+c*dy,p.z-from.z,0};
    }
    // The car's own lane, `ahead` metres on. Straight off its nose is another lane on a bend.
    static Vector3 laneAhead(Vehicle target,float ahead){
        const auto straight=GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(target,{0,ahead,0,0});
        auto at=along(position(target),laneChord(target,straight),laneShift,ahead);
        at.z=straight.z;return at;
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
        // Keep the near samples as well as the 10 m boundary on both sides.
        for(float dy:{-8.f,0.f,8.f,-10.f,10.f})if(crossStreet(heading,along(point,heading,0,dy+junctionAhead)))return "cross-street node";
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
    // R12: the arrival's reading of the ground under and beside a car standing at `at` along `heading`,
    // the road running along `course`. The choice runs it on the pose it proposes, the arrival on the
    // pose reached. clearOfRoad: the whole body must be off the graph. kerb: kerbRight() there.
    static const char* surfaceProblem(Vehicle car,Vector3 at,float heading,float course,bool clearOfRoad,float& kerb){
        constexpr uint64_t onRoad=0x03AC94F6EDA40B54ull;
        alignas(16) Vector3 edge{};
        problemDetail[0]=0;kerb=-1.f;
        const bool edgeKnown=vh::invoke<bool>(roadSide,at,0,&edge);
        // Test 9: what this check read, for arrivalTrace(). -9 / -1: not reached.
        float groundSeen=-9.f;int laneSeen=-1;
        auto noteArrival=[&]{
            _snprintf_s(arrivalNote,sizeof(arrivalNote),_TRUNCATE,"map edge %d %.1f m, ground right %.2f, lane over length %d",
                        int(edgeKnown),edgeKnown?distance(at,edge):-1.f,groundSeen,laneSeen);
        };
        noteArrival();
        if(!edgeKnown || distance(at,edge)>2.5f){
            if(!vh::runtime.exists(onRoad))return edgeKnown?"not beside the road edge":"no roadside evidence";
            for(float dy:{-4.5f,0.f,4.5f}){
                if(vh::invoke<bool>(onRoad,along(at,course,2.6f,dy),Entity{})){
                    // Test7: which probe found road, and how far the edge answer was.
                    if(edgeKnown)sprintf_s(problemDetail," / edge %.1f m away, road 2.6 m right at %+.1f m",distance(at,edge),dy);
                    else sprintf_s(problemDetail," / no edge, road 2.6 m right at %+.1f m",dy);
                    return edgeKnown?"not beside the road edge":"traffic lane to the right";
                }
            }
        }
        // Test8: a near road-side answer is not proof. The car's own footprint must reach
        // a measured kerb: centre within 1.6 m of it, as the choice requires. R10: a wider body may
        // be as close by its own right side, if the outline check below finds all of it off the lane.
        kerb=kerbRight(at,course);
        groundSeen=kerb;noteArrival();
        float halfWidth=0,halfLength=0;bodyHalf(car,halfWidth,halfLength);
        if(kerb>bodyFit(halfWidth) || (kerb>kerbFit && !vh::runtime.exists(onRoad))){
            sprintf_s(problemDetail," / kerb %.2f m right of centre",kerb);
            return "not at the kerb";
        }
        // Test9: a near road-side answer skipped the road probes, so a car on level ground
        // with no kerb in 2.5 m could be announced inside a lane. Level ground plus
        // drivable road 2.6 m right over the whole car length is a lane. A driveway or a
        // graph jump covers only part of the length; no ground measured gives no verdict.
        if(kerb==kerbLevel && edgeKnown && vh::runtime.exists(onRoad)){
            bool lane=true;
            for(float dy:{-4.5f,0.f,4.5f})lane=lane && vh::invoke<bool>(onRoad,along(at,course,2.6f,dy),Entity{});
            laneSeen=int(lane);noteArrival();
            if(lane){
                strcpy_s(problemDetail," / level ground, road 2.6 m right over the car's length");
                return "traffic lane to the right";
            }
        }
        // Test9: on a roadside strip the body must clear the lane: neither left corner on the graph.
        // R10: the actual outline at its real heading, also for a point moved clear of the graph and
        // for a wide body accepted by its side above.
        if((clearOfRoad || kerb>kerbFit) && vh::runtime.exists(onRoad)){
            for(float side:{-1.f,1.f})for(float tip:{1.f,-1.f,0.f})
                if(vh::invoke<bool>(onRoad,along(at,heading,side*halfWidth,tip*halfLength),Entity{})){
                    sprintf_s(problemDetail," / %s %s on the road, body %.1f x %.1f m",side<0.f?"left":"right",
                              tip>0.f?"front corner":tip<0.f?"rear corner":"side",2.f*halfWidth,2.f*halfLength);
                    return "body in the lane";
                }
        }
        return nullptr;
    }
    // R11: a Raiden was announced with both left corners on the road: the outline was only checked
    // on strips. Level ground to the right and the body on the road is a lane, whatever the point was.
    static const char* levelLaneProblem(Vehicle car,Vector3 at,float heading,bool clearOfRoad,float kerb){
        if(kerb!=kerbLevel || clearOfRoad || !bodyOnRoad(car,at,heading))return nullptr;
        strcpy_s(problemDetail," / level ground to the right, no measured kerb");
        return "body in the lane";
    }
    // R12: a Lowline drove to a lane-line point, and a GV3 to a strip with road 2.6 m right of its rear,
    // which only the arrival looked at. Every candidate passes the arrival's own checks, parallel at the
    // point and 1 m short of it, where cars come to rest, before any drive is issued.
    // left: how far left of the point the graph edge it follows lies (stripLeft on a strip).
    static const char* standProblem(Vehicle target,Vector3 at,bool clearOfRoad,float left){
        const float course=roadCourse(target,at,1.f);
        const char* why=nullptr;
        for(float dy:{0.f,-1.f}){
            const auto pose=along(at,course,0,dy);
            float kerb=0;
            why=surfaceProblem(target,pose,course,course,clearOfRoad,kerb);
            if(!why)why=levelLaneProblem(target,pose,course,clearOfRoad,kerb);
            if(why)break;
        }
        if(!why)why=stopProblem(along(at,course,-left,0),course,false);
        arrivalNote[0]=0; // that note belongs to the car's own arrival
        return why;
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
    // A margin point moved clear of the graph: the checks of rejection() where it now stands, over
    // the whole body, except that road must reach it from 1.2 m left. The margin walk measured
    // level paving from the lane up to it instead.
    static const char* snugProblem(Vehicle target,Vector3 point){
        constexpr uint64_t onRoad=0x03AC94F6EDA40B54ull;
        const float course=roadCourse(target,point,.5f);
        if(const char* why=stopProblem(point,course,false))return why;
        for(float right:{2.f,2.6f})for(float dy:{-4.5f,0.f,4.5f,9.f})
            if(vh::invoke<bool>(onRoad,along(point,course,right,dy),Entity{}))return "traffic lane to the right";
        float ownW=.95f,ownL=2.3f;bodyHalf(target,ownW,ownL);
        Vector3 hit{},normal{};
        for(float right:{.6f,ownW}){
            auto from=along(point,course,right,-ownL),to=along(point,course,right,ownL);from.z+=1.f;to.z+=1.f;
            if(PriorityScene::shopRay(from,to,hit,normal))return "obstruction beside the stop point";
        }
        auto from=along(point,course,-3.f,-8.f),to=point;from.z+=.7f;to.z+=.7f;
        if(PriorityScene::shopRay(from,to,hit,normal))return "obstruction on the way in";
        return nullptr;
    }
    // Test 9 investigation (read-only, at most maxTraces lines per stop, each before the site's existing
    // line): the map's answer against the point actually picked, and what an arrival check saw. Ground
    // right: -2 level for 2.5 m, -1 no ground, else the step's offset. Graph reads: -1 unavailable.
    static constexpr unsigned maxTraces=8;
    unsigned traces=0;
    ULONGLONG requestedAt=0,tickAt=0; // tickAt: the time of the current update
    static inline char arrivalNote[80]{}; // arrivalProblem()'s last readings, consumed by arrivalTrace()
    ULONGLONG sinceRequest() const {return tickAt>requestedAt?tickAt-requestedAt:0;}
    // No extension to searching or approaching. Only an actual transition through
    // a checked entrance can spend up to ten more seconds finishing the park.
    // R17: a direct park issued late has 12 s from its own order, at most 8 s past the normal limit, for the
    // drive in, one correction (5 s) and the settle. The first park of a command only: directSpent stays set
    // when the place is lost. Past the normal limit finishing() must also hold on every check.
    static constexpr ULONGLONG searchLimit=12000,settleLimit=22000;
    ULONGLONG enteredAt=0,directPark=0;
    bool directSpent=false;
    ULONGLONG finishLimit() const {
        const auto normal=settleBy();
        if(insideRecess)return enteredAt<requestedAt?normal:std::clamp(enteredAt+12000,normal,normal+10000);
        return directPark && directPark>=requestedAt?std::clamp(directPark+12000,normal,normal+8000):normal;
    }
    // Close, under a park order, nobody in the way, and either still coming nearer or inside its correction.
    // 4.5 s: the ordinary 3.5 s stall check decides first.
    bool finishing(Vector3 at,ULONGLONG now) const {
        return directPark && parking && hasShoulder && !holdingPark && !yieldSince && distance(at,curb)<=12.f &&
            (now<lastProgress+4500 || (creepUntil && now<=creepUntil+500));
    }
    // ---- R18: a driver who plans the whole pull-in, and keeps looking ----
    // plannedDriving: planner preference captured when each stop starts.
    static inline std::atomic<bool> plannedDriving{true};
    static inline bool planned=false;
    // Bounds for the whole command. A place that is never steered at costs none of them.
    static constexpr ULONGLONG planLimit=90000;
    static constexpr float planMetres=600.f;
    static constexpr unsigned planFailures=10,planSwitches=20;
    ULONGLONG placeSince=0;     // when the held place was chosen, moved on while the driver waits in traffic
    ULONGLONG pausedFor=0,lastReal=0;
    float plannedRun=0;         // the held place's Spot::run; 0: not planned (a pin, or a move off the edge)
    unsigned pathMisses=0;
    bool endHere=false,toldLooking=false;
    ULONGLONG nextCurve=0;
    unsigned parksAgain=0;
    // The game's own reaction to emergency lights slides an ambient driver to the edge, or stops it, while ours keeps
    // it driving. R20 switched off 0x644FAD83099BCA80 for the approach and drivers still drifted (13 log lines in the
    // first four stops), so it was taken out. PARK does hold with the lights on (every R19 and R20 park), so R22 gives it as early as it can.
    ULONGLONG standingSince=0,nextNudge=0;
    unsigned nudges=0;
    bool emergencyLights() const {
        const auto own=GET_VEHICLE_PED_IS_USING(owner,FALSE);
        return exists(own) && vh::runtime.exists(PatrolSiren::lights) && vh::invoke<bool>(PatrolSiren::lights,own);
    }
    // Read only, for the log: does the game's reaction need the sound or only the lights?
    int sirenHeard() const {
        const auto own=GET_VEHICLE_PED_IS_USING(owner,FALSE);
        return exists(own) && vh::runtime.exists(PatrolSiren::audio)?int(vh::invoke<bool>(PatrolSiren::audio,own)):-1;
    }
    // The game's pause menu stops this script but not the tick count: 15 s of a stop were spent in a menu.
    // A stop's own clock leaves out every gap over 1.5 s between two updates.
    ULONGLONG stopTime(ULONGLONG real){
        if(lastReal && real>lastReal+1500){
            pausedFor+=real-lastReal-250;
            char note[96];sprintf_s(note,"Pull-over / clock / %.1f s without an update left out",float(real-lastReal)/1000.f);
            fleetSample(note);
        }
        lastReal=real;
        return real>pausedFor?real-pausedFor:0;
    }
    ULONGLONG stopClock() const {const ULONGLONG real=GetTickCount64();return real>pausedFor?real-pausedFor:0;}
    ULONGLONG searchBy() const {return requestedAt+(planned?planLimit:searchLimit);}
    ULONGLONG settleBy() const {
        if(!planned)return requestedAt+settleLimit;
        return hasShoulder && placeSince>=requestedAt?placeSince+settleLimit:searchBy();
    }
    // Under an order that takes the car out of its lane.
    bool steering() const {return parking || entranceDrive || insideRecess || (finalApproach && !laneHold && !yieldSince);}
    ULONGLONG haltDeadline(ULONGLONG now) const {
        const auto until=(std::min)(now+15000,finishLimit());
        return planned?(std::max)(until,now+6000):until; // R19: a car already braking at its place gets to stand still
    }
    // fromWalk: the paved-margin walk (mapped = its lane sample, groundRight = paved width), else a road-side answer.
    void chosen(Vehicle target,Vector3 point,const char* how,Vector3 mapped,float heading,float slide,float groundRight,bool fromWalk){
        onStrip=snug=false;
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
    static constexpr const char* stripUneven="open ground of uneven depth";
    // Test11: pedestrians and standing vehicles in the parked footprint (body plus 0.5 m, 1 m
    // fore and aft) or on the way in from the lane (from 3 m left, 12 m back), at the stop
    // point `at` along `course`. One roster read each. skip: a vehicle never counted (the
    // officer's). nullptr when clear, else the kind, with problemDetail.
    // widest: how far left the way in is followed, at 1 in 3 (entryReach()).
    mutable bool parkedBlock=false; // the vehicle entryBlocked() last named has no driver
    const char* entryBlocked(Vehicle target,Vector3 at,float course,Vehicle skip,float widest=4.f) const {
        parkedBlock=false;
        float ownW=.95f,ownL=2.3f;bodyHalf(target,ownW,ownL);
        const float c=std::cos(course),s=std::sin(course);
        auto along2=[&](Vector3 p,float& r,float& a){const float dx=p.x-at.x,dy=p.y-at.y;r=c*dx+s*dy;a=-s*dx+c*dy;};
        // A multi-lane merge may use the full permitted 1:3 slope. For a
        // car already on the curb, do not test an imaginary lane to its left.
        float lateral=0,forward=0;
        along2(position(target),lateral,forward);
        const float reach=std::clamp(-lateral,0.f,widest),back=(std::max)(12.f,3.f*reach);
        auto hits=[&](Vector3 p,float radius){
            if(std::abs(p.z-at.z)>3.f)return false;
            float r=0,a=0;along2(p,r,a);
            if(std::abs(r)<ownW+.5f+radius && std::abs(a)<ownL+1.f+radius)return true;
            // A mapped curb can be several lanes over. On the actual
            // approach, also test the diagonal from this vehicle's position.
            // Retain the existing final entry check for the parking manoeuvre.
            // R19: a planned driver stays in the lane until near the place. From 54 m back this diagonal ran along the
            // kerb for most of its length, and a car parked anywhere beside it refused the place: 59 of 70 refusals.
            if(lateral< -4.f && forward<0.f && forward>=(planned && !directed?3.2f*lateral-6.f:-60.f)){
                const float u=std::clamp((r*lateral+a*forward)/(lateral*lateral+forward*forward),0.f,1.f);
                if(std::hypot(r-u*lateral,a-u*forward)<ownW+.5f+radius)return true;
            }
            const float t=std::clamp(((r+reach)*reach+(a+back)*back)/(reach*reach+back*back),0.f,1.f);
            return std::hypot(r+reach-reach*t,a+back-back*t)<ownW+.5f+radius;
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
            sprintf_s(problemDetail," / standing vehicle %.1f m right, %+.1f m along",r,a);
            parkedBlock=!exists(GET_PED_IN_VEHICLE_SEAT(car,-1)); // R20: nobody at the wheel: it is not going to move
            return "vehicle";
        }
        return nullptr;
    }
    // 0.8 Test 2: entryBlocked() counts standing vehicles only, so the final park was issued across a
    // rider coming up the bike lane. True while a moving vehicle in the parked footprint's own line
    // (still clear of the car's right side) is beside the merge or reaches it before the car is in.
    // Traffic passing on the left, or following in the car's own lane, is outside that line.
    // Check every lane crossed, including beside the driver on a mapped multi-lane road.
    bool crossingTraffic(Vehicle target,Vector3 at,float course,float speed,Vehicle skip) const {
        const auto driverPed=GET_PED_IN_VEHICLE_SEAT(target,-1);
        if(!exists(driverPed))return false;
        float ownW=.95f,ownL=2.3f;bodyHalf(target,ownW,ownL);
        const float c=std::cos(course),s=std::sin(course);
        auto fromPoint=[&](Vector3 p){const float dx=p.x-at.x,dy=p.y-at.y;return Vector3{c*dx+s*dy,-s*dx+c*dy,p.z-at.z,0};};
        const auto own=fromPoint(position(target));
        // Even braking from this speed to rest at the point, bounded.
        // R19: PARK is across in about 3 s. With 4 s a car 36 m behind held the driver in the lane.
        const float horizon=std::clamp(-2.f*own.y/(std::max)(speed,1.f),2.f,planned && !directed?2.5f:4.f);
        std::vector<Vehicle> cars;readNearbyVehicles(driverPed,cars);
        for(const auto car:cars){
            if(car==target || car==skip || !exists(car))continue;
            const float pace=GET_ENTITY_SPEED(car);
            if(!(pace>=1.f))continue;
            const auto p=fromPoint(position(car));
            float halfW=.95f,halfL=2.3f;bodyHalf(car,halfW,halfL);
            const float line=ownW+.5f+halfW;
            if(std::abs(p.z)>3.f || p.x>=line || p.x-halfW<own.x+ownW)continue;
            const float later=p.y+pace*std::cos(GET_ENTITY_HEADING(car)-course)*horizon,span=ownL+1.f+halfL;
            const bool beside=p.y>own.y-span && p.y<span;
            const bool arrives=(std::min)(p.y,later)<span && (std::max)(p.y,later)>-span;
            // A rider may catch us as we slow, without reaching the final curb.
            const float advance=(std::min)((std::max)(0.f,-own.y),.5f*speed*horizon);
            const bool catches=p.y<=own.y-span && later>=own.y+advance-span;
            if(!beside && !arrives && !catches)continue;
            sprintf_s(problemDetail," / moving vehicle %.1f m right, %+.1f m along, %.1f m/s",p.x,p.y,pace);
            return true;
        }
        return false;
    }
    static constexpr float yieldCruise=2.5f,earlyCruise=4.f;
    static constexpr ULONGLONG yieldLimit=8000;
    ULONGLONG yieldSince=0; // holding the lane for crossingTraffic() before the final park
    static constexpr const char* stripMoving="strip not clear of moving traffic";
    ULONGLONG holdSince=0,holdSeen=0; // a corrective park held back for crossingTraffic()
    // R10: the two corrective parks were issued without the checks of the first. nullptr when one may
    // be issued now; wait: only moving traffic is in the way, ask again (yieldLimit at most).
    const char* correctionBlocked(Vector3 at,float speed,Vehicle skip,ULONGLONG now,bool& wait){
        wait=false;
        if(insideRecess)return recessOccupied(vehicle,at,curb,roadHeading,skip); // no lane beside it, no merge
        if(entryBlocked(vehicle,curb,roadHeading,skip,heldReach()))return stripEntry;
        if(!crossingTraffic(vehicle,curb,roadHeading,speed,skip))return nullptr;
        if(!holdSince || now-holdSeen>1000){
            holdSince=now;
            char what[128];sprintf_s(what,"yielding before the correction%s",problemDetail);
            stopLine(what,at);
        }
        holdSeen=now;wait=now-holdSince<yieldLimit;
        return stripMoving;
    }
    // Lane beside a strip, 0.5 m left of the edge tangent. On a left-hand bend the edge itself falls
    // away from the tangent (0.7 m in 9 m at 60 m radius), so the far station may find it 1.5 m left.
    static bool laneBeside(Vector3 base,float course,float dy){
        constexpr uint64_t onRoad=0x03AC94F6EDA40B54ull;
        return vh::invoke<bool>(onRoad,along(base,course,-.5f,0),Entity{}) ||
               (dy>4.5f && vh::invoke<bool>(onRoad,along(base,course,-1.5f,0),Entity{}));
    }
    float stripLeft=0;  // a strip point's distance right of the graph edge it follows
    static constexpr float stripInset=1.4f;
    bool onStrip=false; // the point stands on a strip beside the graph: the body must clear the lane
    bool snug=false;    // a margin point moved clear of the graph: re-checked by snugProblem()
    // A held strip point, measured again where it stands. rejection() wants road within 1.2 m left
    // of the point; a strip point stands at least 1.4 m past the graph edge it follows. The
    // choice's own ground, road, footprint, entry and junction checks from that edge, without
    // the merge (the car is in line) or the search for a kerb or parked row (found at the choice).
    const char* stripProblem(Vehicle target,Vector3 point,Vehicle skip,float insetLeft=-1.f) const {
        const float past=insetLeft<0.f?stripLeft:insetLeft;
        constexpr uint64_t onRoad=0x03AC94F6EDA40B54ull;
        const float course=roadCourse(target,point,.5f);
        const auto edge=along(point,course,-past,0);
        float ownW=.95f,ownL=2.3f;bodyHalf(target,ownW,ownL);
        const float inset=(std::max)(stripInset,ownW+.4f),stripReach=(std::max)(2.6f,inset+ownW+.2f);
        problemDetail[0]=0;
        for(float dy:{-4.5f,0.f,4.5f,9.f}){
            const auto base=along(edge,course,0,dy);
            float level=0;
            if(!groundAt(base,level) || std::abs(level-base.z)>=2.5f)return stripStep;
            if(!laneBeside(base,course,dy)){
                sprintf_s(problemDetail," / no lane at %+.1f m",dy);return stripNoLane;
            }
            float mounted=-1.f;
            for(float r:{.5f,1.f,1.5f,2.f,2.6f,stripReach}){
                float z=0;
                if(!groundAt(along(base,course,r,0),z) ||
                   (std::abs(z-level)>=.08f && !(openMargin && lowKerb(z-level,r,mounted)))){
                    sprintf_s(problemDetail," / step %.1f m past the graph edge at %+.1f m",r,dy);return stripStep;
                }
                level=z;
            }
            for(float r:{inset,stripReach})if(vh::invoke<bool>(onRoad,along(base,course,r,0),Entity{})){
                sprintf_s(problemDetail," / road %.1f m past the graph edge at %+.1f m",r,dy);return stripRoad;
            }
            // R11: a point moved in stands beyond that reach. Its own ground, up to its right side.
            if(entryReach(past)>4.f && dy<9.f)for(float r=stripReach+.5f;r<=past+ownW+.21f;r+=.5f){
                const auto p=along(base,course,r,0);
                float z=0;
                if(vh::invoke<bool>(onRoad,p,Entity{})){
                    sprintf_s(problemDetail," / road %.1f m past the graph edge at %+.1f m",r,dy);return stripRoad;
                }
                if(!groundAt(p,z) || std::abs(z-level)>=.08f){
                    sprintf_s(problemDetail," / step %.1f m past the graph edge at %+.1f m",r,dy);return stripStep;
                }
                level=z;
            }
        }
        if(entryBlocked(target,point,course,skip,entryReach(past)))return stripEntry;
        Vector3 hit{},normal{};
        for(float side:{-1.f,1.f}){
            auto from=along(point,course,side,-2.6f),to=along(point,course,side,2.6f);from.z+=1.f;to.z+=1.f;
            if(PriorityScene::shopRay(from,to,hit,normal))return stripObstructed;
        }
        auto from=along(point,course,-3.f,-8.f),to=point;from.z+=.7f;to.z+=.7f;
        if(PriorityScene::shopRay(from,to,hit,normal))return stripObstructed;
        return stopProblem(edge,course,false);
    }
    const char* stripRejection(Vehicle target,Vector3 point,Vehicle skip){
        const char* why=stripProblem(target,point,skip);
        if(why)logRejection(target,point,why);
        return why;
    }
    bool shoulder(Vehicle target,float lead,Vector3& point) {
        const auto surveyStarted=GetTickCount64();
        std::vector<Vehicle> cars;
        const auto driverPed=GET_PED_IN_VEHICLE_SEAT(target,-1);
        if(!exists(driverPed))return false;
        readNearbyVehicles(driverPed,cars);
        // One lookup tries up to ten stations. Sample each car only once.
        // Occupancy in the target's road frame: a car-sized box, so traffic in the
        // next lane no longer blocks a free curb the way a 6 m sphere did.
        std::vector<Vector3> occupied;
        occupied.reserve(cars.size());
        for(const auto car:cars)if(car!=target && exists(car))occupied.push_back(GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(target,position(car)));
        auto clear=[&](Vector3 p) {
            const auto local=GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(target,p);
            for(const auto& at:occupied)if(overlaps(at,local))return false;
            return !nearRefused(p); // R13: nor within 5 m of a place this driver already failed at
        };
        // Collect independent alternatives before committing. Each pass starts
        // at the braking lead, even if the map only returned a faraway place.
        Spot pick;
        std::vector<Spot> options;options.reserve(18);
        float firstFair=farthestLook;
        assessLeft=10;
        auto offer=[&](Spot& s){
            if(mergeLocal(target,s.at).y>farthestLook || recentlyBlocked(s.at) || !assess(target,s) || !experienceFor(s))return;
            if(s.score>=scoreFair && !s.fragile)firstFair=(std::min)(firstFair,s.extra);
            for(auto& previous:options)if(distance(previous.at,s.at)<2.f){
                if(outranks(s,previous))previous=s;
                if(outranks(s,pick))pick=s;
                return;
            }
            options.push_back(s);
            if(outranks(s,pick))pick=s;
        };
        auto spotAt=[](Vector3 at,Vector3 mapped,float course,float ground,float extra,bool walk,float location,const char* label){
            Spot s;
            s.at=at;s.mapped=mapped;s.course=course;s.ground=ground;s.extra=extra;s.walk=walk;s.location=location;s.label=label;
            return s;
        };
        // Past the neighbourhood of a fair place, or further than a driver is asked to look.
        auto surveyed=[&](float extra){
            return extra>firstFair+neighbourhood || lead+extra>farthestLook || !assessLeft;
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
        const float slope=mergeSlope(target);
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
        // 0.8 Test 2: a wide empty pullout has no kerb within reach and no parked row, and was
        // refused as an open lot. A kerb over the car's whole length bounds it.
        auto pullout=[&](Vector3 at,float course){
            for(float dy:{0.f,-4.5f,4.5f})
                if(kerbRight(along(at,course,0,dy),course,pulloutDepth-inset,.5f)<0.f)return false;
            return true;
        };
        // R12: a point beside the lane that the arrival check would refuse is no candidate. Logged.
        auto unfit=[&](Vector3 p){
            const char* why=standProblem(target,p,false,0.f);
            if(why)logRejection(target,p,why);
            return why!=nullptr;
        };
        // 0.8 Test 2: a strip too narrow for the body beyond the graph, but kerbed (a bike lane
        // that is mostly graph): 1.3 m inside the nearest kerb over the car's length, under the
        // checks of any road-side point. kerbAt: that kerb's distance right of the graph edge.
        float kerbAt=0;
        auto kerbedEdge=[&](Vector3 edge,float course,Vector3& at){
            kerbAt=-1.f;
            for(float dy:{-4.5f,0.f,4.5f}){
                const float kerb=kerbRight(along(edge,course,0,dy),course,stripReach);
                if(kerb==-1.f)return false;
                if(kerb>=0.f && (kerbAt<0.f || kerb<kerbAt))kerbAt=kerb;
            }
            if(kerbAt<0.f)return false;
            at=along(edge,course,kerbAt-kerbInset,0);
            return mergeOk(mergeLocal(target,at),slope) && clear(at) &&
                   !rejection(target,at) && !entryBlocked(target,at,course,Vehicle{}) && !unfit(at);
        };
        // R10: ground for a margin that nothing bounds, or astride a low kerb. Measured in 0.5 m steps
        // over the footprint and 10 m back along the way in, at most 0.25 m of fall or rise across
        // it, and nothing solid along either side of the actual body. No ground is no evidence.
        auto openGround=[&](Vector3 edge,float course,Vector3 at){
            for(float dy:{-10.f,-4.5f,0.f,4.5f}){
                const auto base=along(edge,course,0,dy);
                float low=0,mounted=-1.f;
                if(!groundAt(base,low))return false;
                float level=low;
                for(int i=1;.5f*i<=stripReach+.25f;++i){
                    const float r=.5f*i;
                    float z=0;
                    if(!groundAt(along(base,course,r,0),z) ||
                       (std::abs(z-level)>=.08f && !lowKerb(z-level,r,mounted)))return false;
                    level=z;
                }
                if(std::abs(level-low)>.25f)return false;
            }
            Vector3 hit{},normal{};
            for(float side:{-ownW,ownW})for(float height:{.5f,1.f}){
                auto from=along(at,course,side,-ownL),to=along(at,course,side,ownL);from.z+=height;to.z+=height;
                if(PriorityScene::shopRay(from,to,hit,normal))return false;
            }
            return true;
        };
        // R11: a Coquette took the least placement on an open apron and stood in a marked turn lane: the
        // graph ended inside that lane. Move `at` right by laneRoom, less only where level ground ends
        // (step, drop or wall) at much the same depth along the whole body: that is a real edge. An
        // obstacle or a road beside part of it is not, and refuses this station (stripWhy).
        // A clear paved shoulder beside the line, and the Rebla sent 4 m further
        // out, nose first into a hedge. Nearly all places lay 7 to 8 m right for this. The lane the graph may miss is a
        // turn lane, and those come just before a junction. With none in the next 64 m, stand 1 m clear of the least
        // placement, or, when that is refused, at it: .4 m or more outside the lane.
        auto junctionNear=[&](Vector3 edge,float course){
            for(float dy=0.f;dy<=64.f;dy+=8.f)if(crossStreet(course,along(edge,course,0,dy)))return true;
            return false;
        };
        float furtherOut=laneRoom;
        auto deepen=[&](Vector3 edge,float course,Vector3& at){
            float least=furtherOut,most=0;
            for(float dy:{-4.5f,0.f,4.5f}){
                const auto base=along(edge,course,0,dy);
                float start=0,room=0;
                if(!groundAt(along(base,course,stripReach,0),start)){
                    sprintf_s(problemDetail," / no ground at %+.1f m",dy);stripWhy=stripStep;return false;
                }
                float level=start;
                for(int i=1;.5f*i<=furtherOut;++i){
                    const auto p=along(base,course,stripReach+.5f*i,0);
                    if(graph(p)){
                        sprintf_s(problemDetail," / road %.1f m past the graph edge at %+.1f m",stripReach+.5f*i,dy);
                        stripWhy=stripRoad;return false;
                    }
                    float z=0;
                    if(!groundAt(p,z) || std::abs(z-level)>=.08f || std::abs(z-start)>.25f)break;
                    level=z;room=.5f*i;
                }
                // A thin fence or rail can stand between two ground samples.
                Vector3 hit{},normal{};
                auto from=along(base,course,inset,0),to=along(base,course,stripReach+room,0);from.z=start+.7f;to.z=level+.7f;
                if(PriorityScene::shopRay(from,to,hit,normal)){
                    const float wall=std::cos(course)*(hit.x-base.x)+std::sin(course)*(hit.y-base.y);
                    // R18: as far right as a fence allows left 0.3 m, and corridorClear() asks for 0.5 m: all refused.
                    room=std::clamp(.5f*std::floor((wall-(planned?.5f:.1f)-stripReach)/.5f),0.f,room);
                }
                least=(std::min)(least,room);most=(std::max)(most,room);
            }
            if(most-least>1.f){
                sprintf_s(problemDetail," / %.1f to %.1f m past the strip",least,most);stripWhy=stripUneven;return false;
            }
            // The way in, 10 m back: about 3 m left of the parked position at 1 in 3.
            float level=0;
            for(int i=0;.5f*i<=least-3.f;++i){
                float z=0;
                if(!groundAt(along(edge,course,stripReach+.5f*i,-10.f),z) || (i && std::abs(z-level)>=.08f)){
                    strcpy_s(problemDetail," / way in not level 10 m back");stripWhy=stripStep;return false;
                }
                level=z;
            }
            for(float r:{inset+least,inset+least+ownW+.2f})if(graph(along(edge,course,r,9.f))){
                sprintf_s(problemDetail," / road %.1f m past the graph edge at +9.0 m",r);stripWhy=stripRoad;return false;
            }
            at=along(edge,course,inset+least,0);
            return true;
        };
        // How far right of a point on the graph its edge lies, within 2.75 m; -1 when beyond.
        auto edgePast=[&](Vector3 p,float course){
            for(int i=1;i<=11;++i)if(!graph(along(p,course,.25f*i,0)))return .25f*(i-1);
            return -1.f;
        };
        float strippedLeft=0;           // the last usable strip point's distance right of its graph edge
        bool kerbedWide=false,mountsKerb=false; // that strip is a kerbed pullout / stands astride a low kerb
        bool openStrip=false; // the last strip measured has no kerb, row or pullout beyond it
        auto stripSpot=[&](Vector3 at,Vector3 mapped,float course,float ground,float extra,bool walk){
            const bool verge=openStrip || mountsKerb;
            auto s=rowOut>0.f?spotAt(at,mapped,course,ground,extra,walk,30.f,"parking row"):
                   kerbedWide?spotAt(at,mapped,course,ground,extra,walk,28.f,"pull-off"):
                   verge?spotAt(at,mapped,course,ground,extra,walk,22.f,"level verge"):
                         spotAt(at,mapped,course,ground,extra,walk,26.f,"wide shoulder");
            s.strip=true;s.left=strippedLeft;
            return s;
        };
        // The checks every strip placement shares, once `at` is known.
        auto settle=[&](Vector3 edge,float course,Vector3& at,float kerb,bool wide,bool astride)->int{
            if(!astride && kerb>kerbFit)at=along(at,course,kerb-kerbInset,0);
            const float past=std::cos(course)*(at.x-edge.x)+std::sin(course)*(at.y-edge.y);
            problemDetail[0]=0;
            if(!mergeOk(mergeLocal(target,at),slope)){stripWhy=stripMerge;return -1;}
            if(!clear(at)){stripWhy=stripOccupied;return -1;}
            if(entryBlocked(target,at,course,Vehicle{},entryReach(past))){stripWhy=stripEntry;return -1;}
            Vector3 hit{},normal{};
            if(wide)for(float side:{-ownW,0.f,ownW})for(float height:{.5f,1.f}){
                auto from=along(at,course,side,-ownL),to=along(at,course,side,ownL);from.z+=height;to.z+=height;
                if(PriorityScene::shopRay(from,to,hit,normal)){stripWhy=stripObstructed;return -1;}
            }
            for(float side:{-1.f,1.f}){
                auto from=along(at,course,side,-2.6f),to=along(at,course,side,2.6f);from.z+=1.f;to.z+=1.f;
                if(PriorityScene::shopRay(from,to,hit,normal)){stripWhy=stripObstructed;return -1;}
            }
            auto from=along(at,course,-3.f,-8.f),to=at;from.z+=.7f;to.z+=.7f;
            if(PriorityScene::shopRay(from,to,hit,normal)){stripWhy=stripObstructed;return -1;}
            // The arrival's own checks: the pose, then junctions and edge continuity along the graph
            // edge the strip follows (a road-side answer left of the strip is no jump).
            stripWhy=standProblem(target,at,true,past);
            if(stripWhy)return -1;
            strippedLeft=past;
            return 1;
        };
        // Test11: from a graph edge E directly. kerbed: the strip must end at a measured kerb
        // within reach (a bike lane or shoulder bounded by a kerb), a parked row or a pullout's kerb.
        auto stripAt=[&](Vector3 edge,float course,bool kerbed,Vector3& at)->int{
            at=along(edge,course,inset,0);rowOut=0;openStrip=false;
            bool astride=false;
            const float reaches[]{.5f,1.f,1.5f,2.f,2.6f,stripReach};
            const int samples=stripReach>2.6f?6:5;
            for(float dy:{-4.5f,0.f,4.5f,9.f}){
                const auto base=along(edge,course,0,dy);
                float level=0;
                if(!groundAt(base,level) || std::abs(level-base.z)>=2.5f)return 0;
                if(!laneBeside(base,course,dy)){
                    sprintf_s(problemDetail," / no lane at %+.1f m",dy);stripWhy=stripNoLane;return -1;
                }
                float mounted=-1.f;
                for(int i=0;i<samples;++i){
                    const float r=reaches[i];
                    float z=0;
                    if(!groundAt(along(base,course,r,0),z))return 0;
                    if(std::abs(z-level)>=.08f && openMargin && lowKerb(z-level,r,mounted))astride=true;
                    else if(std::abs(z-level)>=.08f){
                        sprintf_s(problemDetail," / step %.1f m past the graph edge at %+.1f m",r,dy);stripWhy=stripStep;return -1;
                    }
                    level=z;
                }
                for(float r:{inset,stripReach})if(graph(along(base,course,r,0))){
                    sprintf_s(problemDetail," / road %.1f m past the graph edge at %+.1f m",r,dy);stripWhy=stripRoad;return -1;
                }
            }
            float kerb=kerbRight(at,course);
            bool beside=false; // R21: placed by the shoulder rule, with one more try nearer
            bool wide=false; // level ground runs on past the least placement, up to a pullout's kerb or without end
            if(kerb<0.f && (kerbed || (openMargin && kerb==kerbLevel)) && (rowOut=parkedRow(edge,course,at))<=0.f){
                wide=pullout(at,course);openStrip=!wide;
            }
            if((openStrip || astride) && !(openMargin && openGround(edge,course,at))){
                strcpy_s(problemDetail,openStrip?" / no measured kerb or parked row beyond":" / low kerb, ground or sides not clear");
                stripWhy=openStrip?stripOpen:stripStep;return -1;
            }
            kerbedWide=wide;mountsKerb=astride;
            wide=wide || openStrip;
            // A low kerb is the edge itself: further out, all four wheels stood on the pavement. Before a junction the
            // lane beside it may be an unmapped turn lane, so there the full step out stays.
            if(wide && (!astride || junctionNear(edge,course))){
                // Too steep already at the least placement: no need to measure further right.
                const auto least=mergeLocal(target,at);
                if(least.y<slope*least.x){problemDetail[0]=0;stripWhy=stripMerge;return -1;}
                furtherOut=laneRoom;
                beside=planned && !planningMove && !junctionNear(edge,course);
                if(beside)furtherOut=1.f;
                if(!deepen(edge,course,at)){
                    if(!beside)return -1;
                    at=along(edge,course,inset,0);beside=false; // the least placement itself, once
                }
                kerb=kerbRight(at,course);
            }
            const int done=settle(edge,course,at,kerb,wide,astride);
            if(done>0 || !beside)return done;
            // Refused 1 m out: once more right beside the lane.
            at=along(edge,course,inset,0);
            return settle(edge,course,at,kerbRight(at,course),wide,astride);
        };
        // An answer off the graph: E is the first graph sample walking left, within 2.75 m.
        auto strip=[&](Vector3 answer,float course,Vector3& at)->int{
            if(!vh::runtime.exists(graphRoad))return 0;
            stripPast=0;
            for(int i=1;i<=11 && stripPast==0.f;++i)if(graph(along(answer,course,-.25f*i,0)))stripPast=.25f*i;
            if(stripPast==0.f)return 0;
            return stripAt(along(answer,course,-stripPast,0),course,false,at);
        };
        // The survey's result. Below a fair score only once the command has run for 6 s; until then the
        // car keeps looking.
        auto take=[&]{
            const float roadScore=pick.valid?pick.score:0.f;
            Spot inside;
            // On a retry, take a viable direct stop instead of trying another
            // driveway at the same frontage. Explicit pins are independent.
            if(!(failedEntrance && roadScore>=scoreFair) && (pick.valid || tickAt>=nextRecess)){
                nextRecess=tickAt+500;
                const float until=roadScore>=scoreFair && !pick.fragile?pick.ahead+12.f:farthestLook;
                if(surveyRecess(target,lead,inside,until,nullptr,false,&options) && outranks(inside,pick))pick=inside;
            }
            // Test the actual approach to the leading choice before signalling.
            // Farther out the driver still follows the road around bends.
            if(planned && !planningMove)choosePlanned(target,pick,options);
            // R20: nothing at all for 6 s: the shoulder along a barrier, if there is one.
            if(planned && !planningMove && !relocating && !directed && !pick.valid && sinceRequest()>=barrierAfter &&
               barrierPlace(target,lead,pick)){
                const char* why=planRun(target,pick,GET_VEHICLE_PED_IS_USING(owner,FALSE));
                if(why){
                    char no[260];_snprintf_s(no,_TRUNCATE,"Pull-over / plan refused / %s / %s%s%s / %.1f m ahead, %.1f m right",
                        pick.label,why,problemDetail,rayNote,pick.ahead,pick.across);
                    fleetSample(no);closed[closedNext++%closed.size()]={pick.at,tickAt+4000};pick={};
                }
            }
            else if(pick.valid && (!planned || planningMove)){ // choosePlanned() measured its own way in
                const auto from=position(target);
                const auto skip=GET_VEHICLE_PED_IS_USING(owner,FALSE);
                const float speed=GET_ENTITY_SPEED(target);
                while(pick.valid && pick.ahead<=approachGate(mergeLocal(target,aim(pick)).x,speed)){
                    const char* why=drivePath(from,aim(pick),skip);
                    if(!why && pick.recess)why=drivePath(pick.mouth,pick.at,skip);
                    if(!why && !turnFeasible(target,aim(pick)))why=facingAway;
                    if(!why)break;
                    lastSkip=why;
                    logRejection(target,pick.at,why);
                    options.erase(std::remove_if(options.begin(),options.end(),[&](const Spot& candidate){
                        return distance(candidate.at,pick.at)<.1f;
                    }),options.end());
                    pick={};
                    for(const auto& candidate:options)if(outranks(candidate,pick))pick=candidate;
                }
            }
            if(pick.valid || tickAt>=nextSurveyReport){
                nextSurveyReport=tickAt+2000;
                char note[230];
                sprintf_s(note,"Pull-over / survey / road %.0f, pull-off %.0f / from %.1f m / first move %.1f m / %llu ms / %s / %zu options%s",
                          roadScore,inside.score,lead,pick.ahead,GetTickCount64()-surveyStarted,pick.valid?pick.label:"keep looking",
                          options.size(),failedEntrance?" / prior entrance failed":"");
                fleetSample(note);
            }
            if(!pick.valid)return false;
            if(pick.score<scoreFair && (pick.score<scoreLast || sinceRequest()<lastResortAfter)){
                if(lastHeldBack!=pick.label){
                    lastHeldBack=pick.label;
                    char held[128];
                    sprintf_s(held,"Pull-over / spot held back / score %.0f %s / +%llu ms",pick.score,pick.label,sinceRequest());
                    fleetSample(held);
                }
                return false;
            }
            std::sort(options.begin(),options.end(),[](const Spot& a,const Spot& b){return a.ahead<b.ahead;});
            unsigned index=0;
            for(const auto& choice:options){
                char line[190];
                sprintf_s(line,"Pull-over / option %u / %s / %.1f m ahead, %.1f m right / score %.0f, convenience %.1f%s",
                          ++index,choice.label,choice.ahead,choice.across,choice.score,DriverAwareness::convenience(routeFor(choice)),
                          distance(choice.at,pick.at)<.05f?" / selected":"");
                fleetSample(line);
            }
            retainOptions(options,pick);
            adopt(target,pick,index);
            point=pick.at;return true;
        };
        // Prefer the nearest real shoulder over the next traffic lane, in 6 m steps.
        // Include one more station past a wide junction for the 10 m clearance.
        constexpr float stations[]{0.f,6.f,12.f,18.f,24.f,30.f,36.f,42.f,48.f,54.f};
        for(float extra:stations) {
            if(surveyed(extra))break;
            const auto lane=laneAhead(target,lead+extra);
            const auto sample=along(lane,roadCourse(target,lane,.5f),3.2f,0);
            alignas(16) Vector3 found{};
            if(vh::invoke<bool>(roadSide,sample,0,&found) && gps::validDestination({found.x,found.y,found.z}) &&
               distance(found,sample)<13.f && std::abs(found.z-sample.z)<3.f) {
                const auto local=mergeLocal(target,found);
                // Already beside the edge (0.8 m) through three or more lanes (11 m).
                // Test5: points 8.6 m right, 19.3 m ahead steered a pickup sideways into
                // a junction. Keep the merge at about 1 in 3 or shallower.
                if(mergeOk(local,slope) && local.y>=lead*.75f && clear(found)) {
                    // Test6: answers past an open bike lane or a bridge margin were refused
                    // as off the road. Slide up to 2 m back toward the lane, never closer
                    // than 2.4 m right of the car and only into free space. Obstructions
                    // are never slid around: that left a pickup half in the lane (Test5).
                    const float h=roadCourse(target,found,.5f);
                    for(float slide:{0.f,.5f,1.f,1.5f,2.f}){
                        const auto p=along(found,h,-slide,0);
                        if(slide>0.f && (mergeLocal(target,p).x<2.4f || !clear(p)))break;
                        const char* why=rejection(target,p);
                        if(why==offRoad && slide==0.f){
                            Vector3 at{};
                            const int verdict=strip(found,h,at);
                            if(verdict>0){
                                auto s=stripSpot(at,found,h,stripPast,extra,false);
                                sprintf_s(s.how,"roadside strip, answer %.2f m past the graph",stripPast);
                                offer(s);
                                break;
                            }
                            if(verdict<0){logRejection(target,at,stripWhy);break;}
                        }
                        if(!why){
                            // R10: once the search has run on, a margin that takes the whole body comes
                            // before any place at the lane line. One only too steep to reach from here
                            // is looked for again 6 m on.
                            if(openMargin && vh::runtime.exists(graphRoad)){
                                const float past=edgePast(p,h);
                                Vector3 at{};
                                const int verdict=past>=0.f?stripAt(along(p,h,past,0),h,true,at):0;
                                if(verdict>0){
                                    auto s=stripSpot(at,found,h,past,extra,false);
                                    sprintf_s(s.how,"%s %.2f m right of the answer",openStrip?"open level margin":"margin past the graph edge",past);
                                    offer(s);
                                    break;
                                }
                                if(verdict<0 && stripWhy==stripMerge)break;
                            }
                            // A measured kerb more than 1.6 m beyond: park 1.3 m inside it,
                            // over the strip (bike lane, shoulder), or not here at all.
                            const float kerb=kerbRight(p,h);
                            if(kerb>kerbFit){
                                const auto q=along(p,h,kerb-kerbInset,0);
                                const char* blocked=!mergeOk(mergeLocal(target,q),slope)?kerbMerge:
                                                    !clear(q)?kerbOccupied:nullptr;
                                if(blocked){
                                    sprintf_s(problemDetail," / kerb %.2f m beyond the road side",kerb);
                                    logRejection(target,q,blocked);break;
                                }
                                if(rejection(target,q) || entryBlocked(target,q,h,Vehicle{}) || unfit(q))break;
                                auto s=spotAt(q,found,h,kerb,extra,false,24.f,"kerb");
                                s.slide=slide;sprintf_s(s.how,"road side, kerb %.2f m beyond",kerb);
                                offer(s);
                                break;
                            }
                            // Test11: a Hellion stopped on an on-graph answer at the lane line, a
                            // hatched buffer and kerbed bike lane level beside it. With no kerb in
                            // reach, look past the graph edge (within 2.75 m) for a kerbed strip
                            // that takes the whole body; otherwise keep the answer (narrow edge).
                            if(kerb==kerbLevel && vh::runtime.exists(graphRoad)){
                                const float reach=edgePast(p,h);
                                if(reach>=0.f){
                                    Vector3 at{};
                                    const int verdict=stripAt(along(p,h,reach,0),h,true,at);
                                    if(verdict>0){
                                        auto s=stripSpot(at,found,h,reach,extra,false);
                                        if(rowOut>0.f)sprintf_s(s.how,"strip beyond the graph edge %.2f m right of the answer, parked row %.1f m out",reach,rowOut);
                                        else sprintf_s(s.how,"strip beyond the graph edge %.2f m right of the answer",reach);
                                        offer(s);
                                        break;
                                    }
                                    char kept[160];
                                    sprintf_s(kept,"Pull-over / road side kept / strip %.2f m right: %s%s",reach,verdict<0?stripWhy:"no ground measured",verdict<0?problemDetail:"");
                                    fleetSample(kept);
                                    if(verdict<0 && stripWhy==stripStep && kerbedEdge(along(p,h,reach,0),h,at)){
                                        auto s=spotAt(at,found,h,reach+kerbAt,extra,false,24.f,"kerb");
                                        s.slide=slide;sprintf_s(s.how,"road side, kerb %.2f m beyond",reach+kerbAt);
                                        offer(s);
                                        break;
                                    }
                                }
                            }
                            // R11: no better place from this answer, and here the body stands on the
                            // road with level ground to its right: a lane, not a fallback. R12: from the
                            // first search on. It was driven to and refused on arrival, 5 s later.
                            if(unfit(p) || entryBlocked(target,p,h,Vehicle{}))break;
                            const bool atKerb=kerb>=0.f; // at most kerbFit here
                            auto s=spotAt(p,found,h,kerb,extra,false,atKerb?24.f:(std::max)(14.f,18.f-2.f*slide),
                                          atKerb?"kerb":"narrow margin");
                            s.slide=slide;
                            if(slide>0.f)sprintf_s(s.how,"road side slid %.1f m left",slide);
                            else strcpy_s(s.how,"road side");
                            offer(s);
                            break;
                        }
                        if(why!=offRoad)break;
                    }
                }
            }
        }
        // Paved margin with no usable road-side point: bridge shoulder, bike lane or
        // parking strip. Fixed samples 3.5 and 2.7 m right missed every
        // margin wider than a shoulder. Walk right of the lane centre along the road
        // to the first unpaved sample and park 1.3 m inside the last paved one.
        // Only the right side is walked, so opposing lanes are never reached.
        constexpr uint64_t onRoad=0x03AC94F6EDA40B54ull;
        if(!vh::runtime.exists(onRoad))return take();
        assessLeft=5;
        for(float extra:stations) {
            if(surveyed(extra))break;
            const float ahead=lead+extra;
            auto center=laneAhead(target,ahead);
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
            if(measured)center.z=level;
            // R12: the height follows the road under graph samples too. Held at the lane centre, the
            // crossfall of a 4 m lane alone read as a step at the graph edge. A real step on the
            // graph does not move it, so what lies beyond a kerb there stays a step up.
            bool wasGraph=false;
            auto paved=[&](Vector3 p){
                float z=0;
                const bool flat=measured && ground(p,z) && std::abs(z-level)<.08f;
                if(flat)level=z;
                wasGraph=vh::invoke<bool>(onRoad,p,Entity{});
                return wasGraph || flat;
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
                        auto s=stripSpot(at,center,heading,last,extra,true);
                        if(rowOut>0.f)sprintf_s(s.how,"paved apron beyond the graph edge, parked row %.1f m out",rowOut);
                        else strcpy_s(s.how,openStrip?"open level margin beyond the graph edge":"paved apron beyond the graph edge, kerbed");
                        offer(s);
                    }
                    if(verdict<0)logRejection(target,at,stripWhy);
                    if(verdict<0 && stripWhy==stripStep && kerbedEdge(along(center,heading,graphTo,0),heading,at)){
                        auto s=spotAt(at,center,heading,graphTo+kerbAt,extra,true,24.f,"kerb");
                        sprintf_s(s.how,"margin edge %.2f m, kerbed",graphTo+kerbAt);
                        offer(s);
                    }
                }
                continue;
            }
            // 0.8 Test 1: a 6.5 m walk put a car 5.2 m right, left corners on the graph, and it was
            // announced. Where the level paving beyond the graph takes the whole body (the strip
            // test's own reach), stand it there as a strip, so the arrival check holds its corners
            // off the lane. A margin that is mostly graph (bike lane, on-graph parking) keeps the
            // edge placement below, as does any strip this refuses.
            if(graphTo>=0.f && (openMargin || last-graphTo>=stripReach)){
                Vector3 at{};
                const int verdict=stripAt(along(center,heading,graphTo,0),heading,false,at);
                if(verdict>0){
                    auto s=stripSpot(at,center,heading,last,extra,true);
                    sprintf_s(s.how,"margin strip beyond the graph edge %.2f m, paved to %.2f m",graphTo,last);
                    offer(s);
                    if(s.valid)continue; // the whole body off the lane: no need for the paved edge here
                }
                if(verdict<0)logRejection(target,at,stripWhy);
            }
            const float side=last-1.3f;
            if(ahead<slope*side)continue;   // merge 1 in 3 or shallower, as for road-side points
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
            // The strip runs the car's length on both wheel tracks, each height against its neighbour
            // 0.5 m back: a grade is no step.
            bool runs=true;
            for(float dy:{-3.f,3.f})for(float right:{side,last}){
                if(measured)ground(along(center,heading,right,0),level);
                for(int i=1;i<=6 && runs;++i)runs=paved(along(center,heading,right,dy*float(i)/6.f));
            }
            if(!runs)continue;
            // No rail or barrier between the lane and the edge.
            auto from=center,to=along(center,heading,last,0);from.z+=.55f;to.z+=.55f;
            if(PriorityScene::shopRay(from,to,hit,normal))continue;
            // Neither earlier nor further right than a sound place already found: it can't come out ahead.
            if(!(pick.valid && pick.score>=scoreFair && !pick.fragile && ahead>=pick.ahead && side<=pick.across+.1f) &&
               !rejection(target,candidate) &&
               !entryBlocked(target,candidate,heading,Vehicle{})){
                // Paving too narrow for the strip above can still take the whole body: 1.3 m inside
                // the edge left its left side on the graph. Stand just clear of the graph (sampled
                // every 0.25 m) with the right side on measured paving, only where that is as free
                // as the point validated here; otherwise keep that point.
                auto stand=candidate;
                bool shifted=false;
                const float beside=graphTo+.25f+ownW;
                if(graphTo>=0.f && beside>side && beside+ownW<=last){
                    const auto p=along(center,heading,beside,0);
                    shifted=mergeOk(mergeLocal(target,p),slope) && clear(p) && !snugProblem(target,p) &&
                            !entryBlocked(target,p,heading,Vehicle{}) && !standProblem(target,p,true,0.f);
                    if(shifted)stand=p;
                }
                if(!shifted && unfit(candidate))continue;
                const float kerb=kerbRight(stand,heading);
                const bool atKerb=kerb>=0.f && kerb<=bodyFit(ownW);
                auto s=spotAt(stand,center,heading,last,extra,true,atKerb?24.f:18.f,atKerb?"kerb":"narrow margin");
                s.snug=shifted;sprintf_s(s.how,"margin edge %.2f m",last);
                offer(s);
            }
        }
        return take();
    }
#include "traffic-spots.inc"
    // R10: the drive to the point steers right from up to 36 m out, but the way in was first checked at
    // the park, 18 m out. While it is blocked the car keeps its lane and slows for the point as usual.
    // update() asks again on every check; the checks before the park refuse or yield as before.
    bool laneHold=false,rightOn=false;
    ULONGLONG rightSince=0,refreshRight=0,mergeStarted=0,paceAt=0;
    bool hazardsOn=false;
    ULONGLONG refreshHazards=0;
    // R17: one native for left and right together. The paired indicator calls only when it is missing.
    static constexpr uint64_t bothIndicators=0x330984446DA4D737ull;
    bool hazardsPaired=false; // the hazards now on were asked for with the paired calls
    void hazardsRequested(){}
    bool hazardsUneven(bool){return false;}
    // R18: seven of seven R17 readings had left off, right on, whichever of the two calls was used. Same-build
    // game scripts also set each group by name, (vehicle, group, on, 0, 0). hazardMethod: 0 the two-sided
    // switch, 1 the paired indicator calls, 2 by group. Kept for the session once a reading shows both on.
    // R19: every stop of the R18 test ended on 2, after 0 and 1 had left the left lamp off. So it goes first.
    static inline int hazardMethod=2;
    static inline bool hazardProven=false;
    bool hazardTried=false; // the group setter was used on this car
    unsigned hazardSwitches=0;
    static constexpr uint64_t setLampGroup=0x322DBCF7D628E999ull;
    bool leftLit() const {
        constexpr uint64_t lit=0x67AB7A0838693A63ull;
        return vh::runtime.exists(lit) && vh::invoke<bool>(lit,vehicle,0xE91D4563u);
    }
    void groupLamps(BOOL on){
        if(!vh::runtime.exists(setLampGroup))return;
        hazardTried=on!=FALSE;
        for(uint32_t side:{0xE91D4563u,0xF9C8D7FCu})vh::invoke<void>(setLampGroup,vehicle,side,on,0,0);
    }
    void stopIndicating(){
        if(exists(vehicle)){
            const bool single=vh::runtime.exists(FlightDrive::indicator);
            if(hazardsOn && hazardTried)groupLamps(FALSE);
            if(hazardsOn && !hazardsPaired && vh::runtime.exists(bothIndicators))
                vh::invoke<void>(bothIndicators,vehicle,FALSE);
            else if(hazardsOn && single){
                vh::invoke<void>(FlightDrive::indicator,vehicle,TRUE,FALSE);
                vh::invoke<void>(FlightDrive::indicator,vehicle,FALSE,FALSE);
            }
            if(rightOn && single)vh::invoke<void>(FlightDrive::indicator,vehicle,FALSE,FALSE);
        }
        if(hazardsOn)fleetSample("Pull-over / hazards released");
        rightOn=hazardsOn=hazardsPaired=false;refreshHazards=0;
    }
    // Confirmed parking only. Let the game blink both lamps on its own clock.
    void parkedHazards(){
        if(!parked || pursuit || !exists(vehicle) || IS_ENTITY_DEAD(vehicle))return;
        const bool both=vh::runtime.exists(bothIndicators);
        if(!both && !vh::runtime.exists(FlightDrive::indicator))return;
        const bool due=!hazardsOn || tickAt>=refreshHazards;
        if(!hazardsUneven(due) && !due)return;
        if(planned && hazardMethod==2 && vh::runtime.exists(setLampGroup))groupLamps(TRUE);
        else if(both && !(planned && hazardMethod==1))vh::invoke<void>(bothIndicators,vehicle,TRUE);
        else{
            vh::invoke<void>(FlightDrive::indicator,vehicle,TRUE,TRUE);
            vh::invoke<void>(FlightDrive::indicator,vehicle,FALSE,TRUE);
        }
        const bool first=!hazardsOn;
        hazardsOn=true;hazardsPaired=!both;refreshHazards=tickAt+2000;
        if(first){
            fleetSample(both?"Pull-over / parked hazards requested":"Pull-over / parked hazards requested / paired fallback");
            hazardsRequested();
        }
    }
    void indicateRight(bool newTask=false){
        if((rightOn && !newTask && tickAt<refreshRight) || pursuit || !sameDriver() ||
           !vh::runtime.exists(FlightDrive::indicator))return;
        if(!rightOn){
            rightSince=tickAt;
            // R18: no write to a left lamp that nothing has switched on. It may be what holds it off later.
            if(!planned || hazardTried || leftLit())vh::invoke<void>(FlightDrive::indicator,vehicle,TRUE,FALSE);
            fleetSample("Pull-over / right indicator requested");
        }
        vh::invoke<void>(FlightDrive::indicator,vehicle,FALSE,TRUE);
        rightOn=true;refreshRight=tickAt+2000;
    }
    bool signalReady() const {return !rightOn || tickAt>=rightSince+500;}
    // Limit ordinary cruise reductions to 2.8 m/s per second. A hazard
    // can still demand immediate yielding or cancelling the approach.
    void easeCruise(float goal,ULONGLONG now){
        const float elapsed=now>paceAt?float((std::min)(now-paceAt,500ull))*.001f:0.f;
        paceAt=now;
        const float next=(std::max)(goal,cruise-2.8f*elapsed);
        if(next<cruise-.05f){
            cruise=next;
            vh::invoke<void>(cruiseSpeed,driver,cruise);
        }
    }
    const char* wayBlocked(Vehicle car) const {
        const auto skip=GET_VEHICLE_PED_IS_USING(owner,FALSE);
        if(entryBlocked(car,curb,roadHeading,skip,heldReach()))return stripEntry;
        return crossingTraffic(car,curb,roadHeading,GET_ENTITY_SPEED(car),skip)?stripMoving:nullptr;
    }
    void approachCurb(Ped ped,Vehicle car) {
        indicateRight();
        if(recessed && !insideRecess){approachEntrance(ped,car);indicateRight(true);return;}
        const auto local=GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(car,curb);
        finalApproach=signalReady() && local.y<gateFor(heldMerge(curb).x,GET_ENTITY_SPEED(car));yieldSince=0;parkHeld=false;
        // One stable target heading per stop point: the road there, not the car's nose.
        roadHeading=recessed?recessCourse:roadCourse(car,curb,1.f);
        const char* blocked=finalApproach?turnBlocked(car,curb,roadHeading,heldReach()):nullptr;
        if(finalApproach && !blocked)blocked=drivePath(position(car),curb,GET_VEHICLE_PED_IS_USING(owner,FALSE));
        else if(planned)rayNote[0]=0;
        const bool later=planned && blocked && rayNote[0] && replan(); // the same place on a later line
        if(later){finalApproach=false;blocked=nullptr;}
        laneHold=blocked!=nullptr;
        // Stay in the lane while decelerating. A distant world coordinate
        // can be on the wrong side of a curve by the time we reach it.
        if(!finalApproach || laneHold || laneDriven())laneTask(ped,car); // R19: in the lane until the park, see laneDriven()
        else TASK_VEHICLE_DRIVE_TO_COORD(ped,car,curb,cruise,0,GET_ENTITY_MODEL(car),
            1|2|4|8|16|32|16777216,1.2f,0.f);
        indicateRight(true);
        if(blocked){
            char what[160];sprintf_s(what,"holding the lane before the approach / %s%s",blocked,problemDetail);
            stopLine(what,position(car));
        }else if(finalApproach){
            mergeStarted=tickAt;beginSteering(curb);
            stopLine(laneDriven()?"way in clear, park next":local.x>2.5f?"right merge drive issued":"drive issued",position(car));
        }
        char sample[144];
        sprintf_s(sample,"Pull-over / %s / right %.1f m / ahead %.1f m / speed %.0f mph / target %.0f mph",
            laneHold?"lane hold":finalApproach?"final":"approach",local.x,local.y,GET_ENTITY_SPEED(car)*2.23694f,cruise*2.23694f);
        std::lock_guard<std::mutex> lock(gate);pursuitSample=sample;
    }
    bool finalApproach=false,correctedCurb=false;
    bool parkHeld=false; // logged once per approach: the park is due but the car is too fast or points away
    static constexpr float parkPace=8.5f,parkLead=5.f; // m/s, and metres before the park is due
    // Re-check from the car's actual position: beside the road edge, and the
    // curb still free of a junction and continuous. With no road-side answer
    // (bridge-style fallback), on-road must confirm nothing drivable continues
    // right of the car here or 8 m either way; without that query, no stop.
    // 0.7 Test #2: a road-side query from inside the lane can snap to another node
    // and report a far edge although the car is at the curb. A far or missing edge
    // is then accepted only if nothing drivable lies right of the car over its length.
    // `positional` marks problems a short final park to the same curb can fix.
    const char* arrivalProblem(Vector3 at,bool& positional) const {
        positional=true;
        if(staying){positional=false;return stayProblem(at);}
        if(selectedSpot.barrier && hasShoulder){ // its own rules, where the car really stands
            float gap=0;
            const char* why=misalignment()>looseAngle?"angled at the stop point":barrierProblem(vehicle,at,roadHeading,gap);
            positional=why && !barrierProblem(vehicle,curb,roadHeading,gap); // the place is sound: one more park may help
            return why;
        }
        if(insideRecess)return recessArrival(at); // not a roadside place: its own footprint decides
        const float heading=GET_ENTITY_HEADING(vehicle);
        float guardW=.95f,guardL=2.3f;bodyHalf(vehicle,guardW,guardL);
        if(const auto why=sceneProblem(vehicle,at,heading,guardW,guardL)){positional=false;return why;}
        float kerb=0;
        if(const char* why=surfaceProblem(vehicle,at,heading,roadHeading,onStrip || snug,kerb))return why;
        // Test9: a Red Mesa at 16 and a Boxville at 13 degrees (Test8: 17) stopped rear in traffic.
        // Without a measured kerb to stop against, the car must lie within 10 degrees of the road.
        // 0.8 Test 2: beside a kerb it gets the one final park to straighten, then is accepted.
        if(misalignment()>looseAngle && (kerb<0.f || (!crept && !haltIssued))){
            sprintf_s(problemDetail," / angle %.0f deg, %s",misalignment()*57.2958f,kerb<0.f?"no measured kerb":"beside the kerb");
            return "angled at the stop point";
        }
        const float c=std::cos(roadHeading),s=std::sin(roadHeading);
        const float toPoint=c*(curb.x-at.x)+s*(curb.y-at.y);
        // 0.8 Test 2: with no measured kerb nothing above notices a car that stopped up to 1.6 m
        // left of its point, with the graph ending just right of it: still in its lane.
        if(kerb<0.f && toPoint>lateralFit){
            sprintf_s(problemDetail," / %.1f m left of it, no measured kerb",toPoint);
            return "left of the stop point";
        }
        // R11: another park helps only when the point itself is clear of the road.
        if(const char* why=levelLaneProblem(vehicle,at,heading,onStrip || snug,kerb)){
            positional=!bodyOnRoad(vehicle,curb,roadHeading);
            return why;
        }
        positional=false;
        // Continuity and junctions where the car actually is, at the curb's lateral
        // offset, in the road's frame so an angled car still samples along the kerb.
        // On a strip the edge is the graph edge it follows. Junctions about the stop point.
        const float right=toPoint-(onStrip?stripLeft:0.f);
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
    // 0.8 Test 1: a re-pick past 200 m was granted 16 s for 35 m. Grants and restarts share
    // one bound: fewer than three restarts and the car within 200 m of the request.
    // R10: and never past settleLimit from the request.
    bool restartBudget(Vector3 at) const {
        if(planned)return stopRejects<planFailures && distance(at,startAt)<planMetres;
        return stopRejects<3 && distance(at,startAt)<200.f;
    }
    void grantApproach(Vector3 at,float speed,ULONGLONG now){
        if(planned){deadline=settleBy();return;} // each place has its own time, from when it was chosen
        if(approachGrants>=2 || now>=deadline)return;
        if(!restartBudget(at)){
            char withheld[128];
            sprintf_s(withheld,"Pull-over / approach time / withheld / %u restarts, %.0f m from the request",stopRejects,distance(at,startAt));
            fleetSample(withheld);return;
        }
        const float metres=distance(at,curb),need=std::clamp(metres/(std::max)(speed,3.f)+6.f,8.f,20.f);
        const ULONGLONG until=(std::min)(now+static_cast<ULONGLONG>(need*1000.f),requestedAt+settleLimit);
        if(until<=deadline)return;
        deadline=until;++approachGrants;
        char note[112];
        sprintf_s(note,"Pull-over / approach time / %.0f s for %.0f m / grant %u of 2",static_cast<float>(until-now)/1000.f,metres,approachGrants);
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
    static constexpr float lateralFit=1.f;  // left of the stop point, without a measured kerb
    // Test 9, read-only: the car against the picked point along the road course, the last arrival readings,
    // and whether the left corners of its real body (bodyHalf()) read on the road graph (two reads).
    // closing: the halt or the settled car, which may use the reserved lines.
    void arrivalTrace(const char* when,Vector3 at,bool closing){
        if(closing?traces>=maxTraces:traces+2>=maxTraces){arrivalNote[0]=0;return;}
        ++traces;
        constexpr uint64_t graphQuery=0x03AC94F6EDA40B54ull;
        const float c=std::cos(roadHeading),s=std::sin(roadHeading),dx=curb.x-at.x,dy=curb.y-at.y;
        int front=-1,rear=-1;
        float ownW=.95f,ownL=2.3f;bodyHalf(vehicle,ownW,ownL);
        if(vh::runtime.exists(graphQuery)){
            front=int(vh::invoke<bool>(graphQuery,GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(vehicle,{-ownW,ownL,0,0}),Entity{}));
            rear=int(vh::invoke<bool>(graphQuery,GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(vehicle,{-ownW,-ownL,0,0}),Entity{}));
        }
        char traceLine[400];
        _snprintf_s(traceLine,sizeof(traceLine),_TRUNCATE,"Pull-over / trace / %s +%llu ms / car %.1f %.1f %.1f at %.1f deg, %.1f mph / course %.1f deg, angle %.1f / picked %.1f %.1f %.1f, %+.2f m right %+.2f m ahead along course / %s / left corners on graph front %d rear %d (body %.1f x %.1f m)",
            when,sinceRequest(),at.x,at.y,at.z,GET_ENTITY_HEADING(vehicle)*57.2958f,GET_ENTITY_SPEED(vehicle)*2.23694f,
            roadHeading*57.2958f,misalignment()*57.2958f,curb.x,curb.y,curb.z,c*dx+s*dy,-s*dx+c*dy,
            arrivalNote[0]?arrivalNote:"no arrival read",front,rear,2.f*ownW,2.f*ownL);
        arrivalNote[0]=0;
        fleetSample(traceLine);
    }
    void stopLine(const char* what,Vector3 at) const {
        const auto off=GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(vehicle,curb);
        // The order the driver is under, so each lane, drive and park change can be read from the log.
        const char* task=haltIssued?"halt":yieldSince?"lane":parking?"park":finalApproach && !laneHold?"drive":"lane";
        char note[384];
        _snprintf_s(note,_TRUNCATE,"Pull-over / %s / curb right %.1f m ahead %.1f m / angle %.0f deg / moved %.1f m since request, +%llu ms / task %s",
                  what,off.x,off.y,misalignment()*57.2958f,distance(at,startAt),sinceRequest(),task);
        fleetSample(note);
    }
    // Out of time without a stop: never announced as one. The driver goes back to traffic.
    void giveUp(Vector3 at,ULONGLONG now){
        if(stayHere("time limit",at,GET_ENTITY_SPEED(vehicle)))return;
        char note[160];
        sprintf_s(note,"Pull-over / timed out / +%llu ms / %u restarts / moved %.1f m since request / %s",
                  sinceRequest(),stopRejects,distance(at,startAt),haltIssued?"braked, not settled":
                  insideRecess?"parking inside pull-off":hasShoulder?"point held":"no point");
        fleetSample(note);
        if(hasShoulder && recessed && !insideRecess)gateNote("time limit","",true);
        if(hasShoulder)refuseSpot(curb);
        const Retry retry{vehicle,driver,generation,now+pausedFor+60000,refusedSpots,failedEntrance || recessed};
        const bool moved=relocating,unfinished=insideRecess && parking;
        end();timedOut=retry;
        if(unfinished){report(L"Driver ran out of time parking inside the pull-off. Signal again to retry.");return;}
        report(planned && !moved?L"The driver found nowhere safe to stop. Signal them again to retry.":
               moved?L"The driver found no safe spot and drove on. Signal them again to retry.":
                     L"The driver did not pull over. Traffic stop ended.");
    }
    // Release the halt and keep driving to a new point. Adds no time: without a point the
    // stop ends at searchLimit from the request.
    void rejectStop(const char* why,Vector3 at,ULONGLONG now,const char* detail=""){
        if(stayHere(why,at,GET_ENTITY_SPEED(vehicle)))return;
        char what[192];_snprintf_s(what,_TRUNCATE,"stop rejected / %s%s",why,detail);
        lastSkip=why;
        const bool counted=!planned || steering() || haltIssued;
        if(!planned || haltIssued)stopIndicating(); // R18: the driver goes on signalling while looking
        if(hasShoulder && recessed && !insideRecess)gateNote(why,detail,true);
        arrivalTrace("declined",at,false);
        stopLine(what,at);
        if(haltIssued && vh::runtime.exists(stopHalt))vh::invoke<void>(stopHalt,vehicle);
        if(brakeHeld && vh::runtime.exists(handbrake))vh::invoke<void>(handbrake,vehicle,FALSE);
        const bool mayRedirect=hasShoulder && !insideRecess && !directed && !relocating;
        clearPathHalt();
        if(hasShoulder)failSpot();
        recessed=entranceDrive=insideRecess=false;
        haltIssued=curbHalt=brakeHeld=parking=finalApproach=hasShoulder=crept=realigned=false;creepUntil=yieldSince=holdSince=0;
        directPark=0;plannedRun=0;pathMisses=0;endHere=staying=false;
        deadline=planned?searchBy():(std::min)(deadline,requestedAt+settleLimit); // the finish time belonged to this place
        stationarySince=crawlSince=0;nearestShoulder=10000.f;nextShoulderCheck=now;lastProgress=now;
        if(counted)++stopRejects;
        if(mayRedirect && redirect(at,now))return;
        cruise=(std::max)(cruise,5.f);
        TASK_VEHICLE_DRIVE_WANDER(driver,vehicle,cruise,driveFlags(),FALSE);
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
        observeUntil=0;openMargin=true;paceAt=now;
        vh::invoke<void>(blockAmbientEvents,driver,TRUE);
        cruise=std::clamp(speed,5.f,30.f);
        lastProgress=now;
        hasShoulder=shoulder(vehicle,stoppingLead(speed),curb);
        if(hasShoulder){approachCurb(driver,vehicle);grantApproach(position(vehicle),speed,now);}
        else {
            TASK_VEHICLE_DRIVE_WANDER(driver,vehicle,cruise,driveFlags(),FALSE);
            nextShoulderCheck=now+500;
        }
    }
    // 0.8 Test 2: with the lights on, a yield was accepted on a road-side answer within 1.8 m
    // alone, which can be the lane line, and was never checked again. The arrival's surface
    // evidence decides here too. No ground measured gives no verdict.
    static constexpr const char* yieldLane="ambient yield, traffic lane to the right";
    static constexpr const char* yieldRoom="ambient yield short of the kerb";
    const char* yieldProblem(Vector3 at) const {
        constexpr uint64_t onRoad=0x03AC94F6EDA40B54ull;
        problemDetail[0]=0;
        const float course=roadCourse(vehicle,at,.5f);
        float kerb=kerbRight(at,course);
        float ownW=.95f,ownL=2.3f,slope=-1.f;
        bodyHalf(vehicle,ownW,ownL);
        if(const auto why=slopeProblem(at,course,ownW,ownL,slope))return why;
        if(const auto why=sceneProblem(vehicle,at,course,ownW,ownL))return why;
        if(standingRoom(at,course,1.f,ownW)==0 &&
           (!vh::runtime.exists(onRoad) || vh::invoke<bool>(onRoad,along(at,course,-ownW-.9f,0),Entity{}) ||
            standingRoom(at,course,-1.f,ownW)!=1))return noWalkUp;
        for(float dy:{-10.f,10.f})if(crossStreet(course,along(at,course,0,dy)))return "junction beside ambient yield";
        if(kerb==kerbLevel){
            if(bodyOnRoad(vehicle,at,GET_ENTITY_HEADING(vehicle)))return yieldLane;
            bool lane=vh::runtime.exists(onRoad);
            for(float dy:{-4.5f,0.f,4.5f})lane=lane && vh::invoke<bool>(onRoad,along(at,course,2.6f,dy),Entity{});
            if(lane)return yieldLane;
            kerb=kerbRight(at,course,pulloutDepth,.5f);
        }
        if(kerb<=kerbFit)return nullptr;
        sprintf_s(problemDetail," / kerb %.2f m right of centre",kerb);
        return yieldRoom;
    }
    bool observeYield(Vector3 at,float speed,ULONGLONG now) {
        const float right=initialYield+(at.x-signalAt.x)*(rightPoint.x-signalAt.x)+(at.y-signalAt.y)*(rightPoint.y-signalAt.y);
        const bool aligned=std::abs(std::remainder(GET_ENTITY_HEADING(vehicle)-roadHeading,6.283185307f))<.32f;
        const bool shifted=right>=1.6f && right<=5.5f && std::abs(at.z-signalAt.z)<4.f;
        // A lane change at a red light can look just like a yield. Use
        // the same edge test as a driver already stopped at signal time.
        // Never accept a yield inside a junction; keep observing or fall back.
        if(shifted && aligned && speed<1.25f && now<=observeUntil+500 && nearRoadEdge(at) && !crossStreet(GET_ENTITY_HEADING(vehicle),at)) {
            // Room left beside the car: move on only to a validated point. With none, keep the
            // yield, except in a lane. Never send a car off from an officer on foot.
            const char* why=IS_PED_ON_FOOT(owner)?nullptr:yieldProblem(at);
            if(why){
                logRejection(vehicle,at,why);
                const bool survey=now>=nextShoulderCheck; // at most twice a second, as when searching
                if(survey)nextShoulderCheck=now+500;
                if(survey && shoulder(vehicle,stoppingLead(speed),curb)){
                    vh::invoke<void>(blockAmbientEvents,driver,TRUE);
                    observeUntil=0;hasShoulder=true;lastProgress=now;
                    cruise=std::clamp(speed,5.f,30.f);
                    approachCurb(driver,vehicle);
                    return true;
                }
            }
            if(!why || why==yieldRoom){
                vh::invoke<void>(blockAmbientEvents,driver,TRUE);
                observeUntil=0;haltIssued=true;deadline=haltDeadline(now);
                std::lock_guard<std::mutex> lock(gate);
                pursuitSample="Pull-over / accepted ambient right-side yield / right "+std::to_string(right)+" m";
                return false;
            }
        }
        if(now<observeUntil && !IS_PED_ON_FOOT(owner)) {
            // Give a driver who is already moving over time to finish.
            if(right>.55f && right<=5.5f && speed<signalSpeed-.75f)
                observeUntil=lastProgress+5000;
            return true;
        }
        openMargin=true;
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
        planned=plannedDriving.load();pausedFor=lastReal=0;
        refusedSpots=retry?timedOut.refused:std::vector<Vector3>{};
        failedEntrance=retry && timedOut.missedEntrance;
        timedOut={};
        const bool flee=!retry && (roll() || (roll==fleeRoll && stolenRisk(target)));
        std::wstring plate;
        if(readPlate(target,plate)) {
            const auto details=describePlate(target,plate);
            reportUnit(L"Traffic stop / "+plate+L" / "+details.color+L" "+details.make+L" "+details.model);
        }
        offenderHandOver(target);
        vehicle=target; driver=closest; owner=me; generation=shiftId; pursuit=flee; startAt=position(target);
        {std::lock_guard<std::mutex> lock(gate); activeTrafficStop=true;}
        lastProgress=GetTickCount64();deadline=lastProgress+searchLimit;nextCheck=0;parked=false;crept=false;creepUntil=0;
        requestedAt=tickAt=lastProgress;traces=0;
        if(planned)deadline=searchBy();
        arrivalNote[0]=0;openMargin=false;
        travelFrom=startAt;travelled=0;failedSpots=0;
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
        if(!retry && speed<1.25f && exists(cruiser) && vh::runtime.exists(PatrolSiren::lights) && vh::invoke<bool>(PatrolSiren::lights,cruiser)) {
            signalAt=position(vehicle);
            rightPoint=GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(vehicle,{1.f,0,0,0});
            roadHeading=GET_ENTITY_HEADING(vehicle);signalSpeed=speed;
            // Lights may have moved the car before the player selected it.
            // Don't send a stopped car back into traffic, or treat a same-lane
            // red light as compliance just because the vehicle is stationary.
            const float lateral=GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(cruiser,signalAt).x;
            if(lateral>=1.6f &&
               std::abs(std::remainder(GET_ENTITY_HEADING(cruiser)-roadHeading,6.283185307f))<.32f &&
               nearRoadEdge(signalAt)){
                initialYield=lateral;
                observeUntil=lastProgress+2000;
                std::lock_guard<std::mutex> lock(gate);
                pursuitSample="Pull-over / verifying existing roadside yield";
                return L"Pull-over signal sent. Give the driver room to yield.";
            }
        }
        scriptedApproach(speed,lastProgress);
        return hasShoulder?L"Pull-over signal sent. Follow the vehicle to the roadside.":L"Driver signaled. Follow to the next clear shoulder.";
    }
    std::wstring end(const wchar_t* outcome=L"Traffic pursuit stood down.") {
        if(!driver.valid()) return L"No active traffic stop.";
        clearPathHalt();stopIndicating();
        while(!claimed.empty())letGo(Ped(claimed.back()));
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
        if(planned && !pursuit && !parked && exists(vehicle)){
            char left[160];
            _snprintf_s(left,_TRUNCATE,"Pull-over / ended before parking / %s / %.1f m from the place / %.1f m/s / +%llu ms",
                drivingNote,hasShoulder?distance(position(vehicle),curb):-1.f,GET_ENTITY_SPEED(vehicle),sinceRequest());
            fleetSample(left);
        }
        const std::wstring messageText=pursuit?outcome:L"Traffic stop ended.";
        {std::lock_guard<std::mutex> lock(gate); activeTrafficStop=false;}
        *this={};
        return messageText;
    }
    void update(Ped me,bool duty,unsigned shiftId,ULONGLONG now=GetTickCount64()) {
        if(!driver.valid()) return;
        if(!duty || shiftId!=generation || owner!=me) { end(); return; }
        if(planned && !pursuit)now=stopTime(now);
        if(now<nextCheck) return;
        nextCheck=now+(orderedOut.empty()?250:65);
        const ULONGLONG since=now>tickAt?(std::min)(now-tickAt,1000ull):0;
        tickAt=now;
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
            const bool seen=HAS_ENTITY_CLEAR_LOS_TO_ENTITY(me,driver,TRUE,FALSE) || unitSees(driver);
            if(seen){lastPoint=position(driver); lastSeen=now;trafficLocator.seen(now);}
            else if(now-lastSeen>=escapeAfter(me,driver)){report(end(L"Traffic pursuit ended. Driver escaped."));return;}
            if(trafficLocator.expired(driver,now)) pursuitMarker.update("",{},"blip_style_objective");
            else pursuitMarker.update(seen?"Traffic stop runner":"Driver last seen",lastPoint,"blip_style_objective",false,nullptr,true);
            return;
        }
        if(!exists(vehicle) || !exists(driver) || (!sameDriver() && !driverOrderedOut) || IS_PED_DEAD_OR_DYING(driver,FALSE) ||
           !closeTo(me,vehicle,160.f) || IS_PED_DEAD_OR_DYING(me,FALSE)) {report(end());return;}
        // R13: brakes and pause stay on until a new place is found. The rest of the check resumes after.
        if(parked)parkedHazards();
        if(planningMove){planMove(me,now);return;}
        if(!parked) {
            const float speed=GET_ENTITY_SPEED(vehicle);
            if(!std::isfinite(speed) || speed<0.f){
                stationarySince=0;
                if(now>=deadline)report(end());
                return;
            }
            const auto at=position(vehicle);
            // Metres spent searching only: not the driver's own reaction to the lights, nor an approach.
            if(!observeUntil && !hasShoulder && !haltIssued)travelled+=distance(at,travelFrom);
            travelFrom=at;
            if(stopRejects)openMargin=true;
            if(observeUntil && observeYield(at,speed,now))return;
            const bool officerAtWindow=speed<1.f && IS_PED_ON_FOOT(me) && closeTo(me,vehicle,6.f);
            // R10: decided before anything below can return early. An officer at the window gets the halt.
            if(!haltIssued){
                if(planned)waitInTraffic(speed,since,now,officerAtWindow);
                if(planned && standingForLights(at,speed,now,officerAtWindow))return;
                if(!hasShoulder)deadline=(std::min)(deadline,searchBy());
                // R13: with no place held, 150 m driven or two failed places end the search as 12 s do.
                if(!hasShoulder && !officerAtWindow && (failedSpots>=(planned?planFailures:maxFailedSpots) ||
                   travelled>=(planned?planMetres:searchMetres))){
                    char spent[96];
                    sprintf_s(spent,"Pull-over / search spent / %u failed spots / %.0f m driven",failedSpots,travelled);
                    fleetSample(spent);giveUp(at,now);return;
                }
                const auto normal=settleBy();
                const bool late=now>=normal && !insideRecess && !staying;
                if((now>=deadline || late) && !officerAtWindow){
                    if(!hasShoulder || !finalApproach || now>=finishLimit() || !restartBudget(at) ||
                       (late && !finishing(at,now))){
                        // R18: this place ran out of time, not the driver.
                        if(planned && hasShoulder && !directed && !relocating && now<searchBy()){
                            rejectStop("this place took too long",at,now);return;
                        }
                        giveUp(at,now);return;
                    }
                    if(now>=deadline){
                        deadline=late || insideRecess?finishLimit():normal;
                        stopLine(late?"park close and still moving in at the limit, time to finish":
                                      "approach under way at the search limit, time to settle",at);
                    }
                }
            }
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
            if(!haltIssued && (hasShoulder || (planned && rightOn)) && !officerAtWindow)indicateRight();
            else stopIndicating();
            if(officerAtWindow && holdingPark)clearPathHalt();
            if(!haltIssued && hasShoulder && !officerAtWindow && monitorRoute(at,speed,now))return;
            if(!haltIssued && hasShoulder && recessed && !insideRecess && !officerAtWindow){recessLeg(me,at,speed,now);return;}
            bool atShoulder=false;
            if(!haltIssued && hasShoulder) {
                const float remaining=distance(at,curb);
                if(remaining+1.f<nearestShoulder){nearestShoulder=remaining;lastProgress=now;}
                const auto offset=GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(vehicle,curb);
                const auto merge=heldMerge(curb);
                const auto officerCar=GET_VEHICLE_PED_IS_USING(me,FALSE);
                // R10: the final park is due within 18 m, sooner for a wide merge, while 1 in 3 still
                // fits. With traffic already crossing the way in, ease off before that.
                // R19: a planned pull-in is parked from where it leaves the lane. In R15 to R18 play the straight drive
                // order kept to the lane (7.0 m right, 7.4 m right 13 m on); only PARK moved the car over.
                const float commitAt=planned && plannedRun>0.f?(std::max)(12.f,plannedRun+2.f):
                    (std::max)(18.f,3.2f*(std::min)(merge.x,11.f)+6.f);
                float pace=std::sqrt(5.6f*(std::max)(0.f,remaining-2.f));
                // R12: braking for the point alone reached the park's 10 m/s 20 m out, with a wide merge
                // due from 29 m: a Schafter was still at 35 mph there. Be at 8.5 m/s 5 m before it is due.
                if(!parking)pace=(std::min)(pace,std::sqrt((tightLine()?25.f:parkPace*parkPace)+5.6f*(std::max)(0.f,remaining-commitAt-parkLead)));
                const float goal=std::clamp(pace,(std::min)(1.5f,cruise),cruise);
                easeCruise((std::min)(goal,(std::max)(3.f,1.f+.18f*remaining)),now);
                if(finalApproach && !parking && !yieldSince && cruise>earlyCruise && remaining<commitAt+12.f &&
                   (remaining>=commitAt || speed>=10.f) && crossingTraffic(vehicle,curb,roadHeading,speed,officerCar)){
                    cruise=(std::max)(earlyCruise,cruise-.75f);
                    vh::invoke<void>(cruiseSpeed,driver,cruise);
                }
                // Allow the checked drive task to start the lateral move before
                // PARK takes over, only while a shallow approach is still possible.
                const bool merging=!laneDriven() && finalApproach && !laneHold && !yieldSince && !parking &&
                    (now<mergeStarted+1000 || (merge.x>4.f && now<mergeStarted+2200 && now<lastSteer+600)) &&
                    merge.x>2.5f && merge.y>2.6f*merge.x+speed*.3f &&
                    !wayBlocked(vehicle);
                // R19: the curve PARK really drives is not known, and the path checks are built on it. Two lines a second.
                if(planned && parking && now>=nextCurve){
                    nextCurve=now+500;
                    char line[144];sprintf_s(line,"Pull-over / park curve / right %.1f m / ahead %.1f m / angle %.0f deg / %.1f m/s / lights %d",
                        mergeOn(at,roadHeading,curb).x,mergeOn(at,roadHeading,curb).y,misalignment()*57.2958f,speed,int(emergencyLights()));
                    fleetSample(line);
                    // R20: moving, but not towards the place: another order has the wheel. Give the park again, twice at most.
                    if(speed>1.5f && now-lastProgress>=1500 && remaining>4.f && parksAgain<2 && !staying && !holdingPark){
                        ++parksAgain;lastProgress=now;
                        vh::invoke<void>(park,driver,vehicle,curb,roadHeading,1,parkAngle,TRUE);
                        stopLine("park given again, the car was not coming closer",at);
                    }
                }
                const bool closeToPoint=remaining<=2.5f && std::abs(offset.x)<1.6f;
                const bool aligned=misalignment()<(closeToPoint?alignLimit():.32f);
                // Only a close arrival counts. Braking up to 9 m short left cars in a live lane.
                // Test11: an Animus was refused mid-correction, 1.1 m short at 4.6 mph. During the
                // one corrective park (5 s at most) re-check only once the car has settled.
                // 0.8 Test 2: a car corrected from rest was judged 250 ms later, before it could
                // move. It has 1 s. And the first park was cut short up to 1.6 m left of the point
                // or still angled: while it is moving in, let it finish.
                const bool stalled=slow && now-lastProgress>=3500;
                const bool movingIn=parking && !creepUntil && !stalled && speed>=.5f && offset.y>.5f &&
                                    (offset.x>.6f || misalignment()>looseAngle ||
                                     (planned && offset.y>1.f)); // R18: judged 3.5 m short at 6 mph
                atShoulder=aligned && std::abs(offset.x)<1.6f && remaining<=4.f && speed<4.f && !movingIn &&
                           (!creepUntil || now>=creepUntil || (remaining<=1.5f && speed<.5f && now+4000>=creepUntil));
                if(endHere){endHere=false;atShoulder=true;} // the footprint it stops on was checked
                if(!atShoulder && stalled && aligned && !officerAtWindow && offset.y>0.f &&
                   safeShortStop(at,speed,officerCar))atShoulder=true;
                const bool corrected=correctedCurb || insideRecess; // no roadside correction from inside a recess
                // Held in the lane and now clear, before the park is due: the approach it was refused.
                if(laneHold && finalApproach && !parking && !yieldSince && !atShoulder && offset.y>0.f &&
                   remaining>=commitAt && !turnBlocked(vehicle,curb,roadHeading,heldReach()))approachCurb(driver,vehicle);
                if(!atShoulder && !parking && !slow && (offset.y< -1.f || remaining>nearestShoulder+3.f || now-lastProgress>=6500)) {
                    stopLine(offset.y< -1.f?"target lost / passed the stop point":
                             remaining>nearestShoulder+3.f?"target lost / moving away from the stop point":
                             "target lost / no progress for 6.5 s",at);
                    if(laneGuided && offset.y>= -1.f)laneOff=true; // it led away: follow traffic for the rest of this stop
                    rejectStop("lost approach",at,now);return;
                } else if(!finalApproach && signalReady() && !atShoulder && remaining<gateFor(merge.x,speed) && !settledEarly) {
                    // Re-sample from the current lane before committing to steering, only
                    // where the merge is no longer one a choice accepts. Test8: a 7.8 m
                    // point (choice limit 11 m) was dropped here at the old 7.5 m limit.
                    // R13: a car told to move on may start out along the same edge, or right of the new place.
                    const bool alongEdge=(relocating || selectedSpot.barrier) && merge.x<.8f && merge.y>=4.f && merge.y>=3.2f*-merge.x;
                    if(!alongEdge && (!commitOk(merge) || merge.y<10.f)) {
                        // Lost, unless it is in line ahead and may be kept below: not to be picked again.
                        if(!(std::abs(merge.x)<.8f && merge.y>=4.f))refuseSpot(curb);
                        hasShoulder=shoulder(vehicle,std::clamp(offset.y,16.f,30.f),curb);
                        nearestShoulder=10000.f;nextShoulderCheck=now+500;
                        // Nothing new: keep the point only when no merge is needed (in line,
                        // ahead) and it is still independently valid and free. Never a
                        // steep sideways merge.
                        if(!hasShoulder && std::abs(merge.x)<.8f && merge.y>=4.f &&
                           !(onStrip?stripRejection(vehicle,curb,GET_VEHICLE_PED_IS_USING(me,FALSE)):
                             snug?snugProblem(vehicle,curb):rejection(vehicle,curb)) && spaceFree(vehicle,curb)){
                            const char* why=standProblem(vehicle,curb,onStrip || snug,onStrip?stripLeft:0.f);
                            if(why)logRejection(vehicle,curb,why);
                            else hasShoulder=true;
                        }
                        if(!hasShoulder){
                            if(!planned)++stopRejects;
                            if(laneGuided)laneOff=true;
                            failSpot();plannedRun=0;
                            if(planned)deadline=searchBy();
                            char what[96];
                            sprintf_s(what,"target lost / merge %.1f m right in %.1f m, no new point",merge.x,merge.y);
                            stopLine(what,at);
                            // Its order still led to the lost place: follow traffic meanwhile, as rejectStop() does.
                            cruise=(std::max)(cruise,5.f);
                            TASK_VEHICLE_DRIVE_WANDER(driver,vehicle,cruise,driveFlags(),FALSE);
                        }
                    }
                    if(hasShoulder)approachCurb(driver,vehicle);
                } else if(finalApproach && !merging && !parking && !atShoulder && remaining<commitAt && speed<(tightLine()?slowMergeSpeed+.5f:10.f) &&
                          offset.y>=0 && vh::runtime.exists(park)) {
                    // Test11: revalidate a strip's footprint and way in before committing to it.
                    const char* inTheWay=entryBlocked(vehicle,curb,roadHeading,officerCar,heldReach())?stripEntry:nullptr;
                    // R18: a person walks on. Keep the lane and the place as for a moving rider, a vehicle 3 s.
                    if(inTheWay && (!planned || offset.y<2.6f*offset.x ||
                                    parkedBlock ||
                                    (yieldSince && now-yieldSince>=(strstr(problemDetail,"vehicle")?3000ull:yieldLimit)))){
                        rejectStop(stripEntry,at,now,problemDetail);return;
                    }
                    // R13: chosen up to 120 m away. What stands at the entrance is read again from close by.
                    float ownW=.95f,ownL=2.3f;bodyHalf(vehicle,ownW,ownL);
                    if(const auto why=sceneProblem(vehicle,curb,roadHeading,ownW,ownL)){
                        rejectStop(why,at,now,problemDetail);return;
                    }
                    char entryNote[sizeof(problemDetail)];strcpy_s(entryNote,problemDetail);
                    if(const auto why=inTheWay?nullptr:drivePath(at,curb,officerCar)){
                        if(planned && ++pathMisses<2)return; // asked again in 250 ms
                        rejectStop(why,at,now,planned?rayNote:"");return;
                    }
                    pathMisses=0;
                    if(!corridorClear(curb,roadHeading,ownW,ownL)){
                        rejectStop(mouthBlocked,at,now);return;
                    }
                    // A moving rider clears by itself: hold the lane slowly and keep the point. Not a
                    // restart, unless the strip stays busy for 8 s.
                    const char* wayTaken=inTheWay?inTheWay:approachConflict(vehicle,curb,roadHeading,speed,officerCar,true);
                    if(inTheWay)strcpy_s(problemDetail,entryNote);
                    if(wayTaken){
                        if(!yieldSince){
                            yieldSince=now;cruise=(std::min)(cruise,yieldCruise);
                            laneTask(driver,vehicle);
                            char what[128];sprintf_s(what,"yielding before the merge%s",problemDetail);
                            stopLine(what,at);grantApproach(at,speed,now);
                        } else if(now-yieldSince>=yieldLimit){
                            rejectStop(planned?wayTaken:stripMoving,at,now,problemDetail);return;
                        } else {
                            // R10: 2.5 m/s used up 8 m of merge room in 5 s and the point was lost. Slow
                            // with the room left beyond the 1 in 3 merge, 0.5 m/s a check, never a halt.
                            const float room=offset.y-3.2f*offset.x;
                            const float hold=room>0.f?std::clamp(room*.25f,.5f,yieldCruise):yieldCruise;
                            if(std::abs(cruise-hold)>.05f){
                                cruise=(std::max)(hold,cruise-.5f);
                                vh::invoke<void>(cruiseSpeed,driver,cruise);
                            }
                        }
                        lastProgress=now;crawlSince=0;
                    } else if(yieldSince?offset.y<(laneDriven()?slowMerge:3.2f)*offset.x:offset.x>1.6f && offset.y<2.f*offset.x){
                        // Clear, but the point is now too close for the 1 in 3 merge: take the next one.
                        // R10: without a yield too, once steeper than 1 in 2. That one is a restart.
                        stopLine(yieldSince?"strip clear / too close to merge, next point":"too close to merge, next point",at);
                        if(!yieldSince){if(!planned)++stopRejects;failSpot();}
                        else refuseSpot(curb); // not the driver's failure, but not the next point either
                        cruise=(std::max)(cruise,5.f);lastProgress=now;nextShoulderCheck=now+500;nearestShoulder=10000.f;
                        hasShoulder=shoulder(vehicle,stoppingLead(speed),curb);
                        if(hasShoulder){approachCurb(driver,vehicle);grantApproach(at,speed,now);}
                        else {
                            finalApproach=realigned=false;
                            TASK_VEHICLE_DRIVE_WANDER(driver,vehicle,cruise,driveFlags(),FALSE);
                        }
                    } else if(laneHold && !turnFeasible(vehicle,curb)) {
                        // R17: still held in the lane and not facing the point: no park across the lane. Asked
                        // again on every check, until it can turn or the approach is lost as usual. A driver
                        // already merging is not held, and keeps the park for its final alignment.
                        if(!parkHeld){
                            parkHeld=true;
                            char what[160];sprintf_s(what,"park due / %s%s",facingAway,problemDetail);
                            stopLine(what,at);
                        }
                    } else {
                        if(yieldSince && cruise<yieldCruise){
                            cruise=yieldCruise;vh::invoke<void>(cruiseSpeed,driver,cruise);
                        }
                        yieldSince=0;
                        vh::invoke<void>(park,driver,vehicle,curb,roadHeading,1,parkAngle,TRUE);
                        parking=true;laneHold=false;indicateRight(true); // held or not before, the way in is watched from here
                        if(!directSpent){directSpent=true;directPark=now;} // once per command
                        char what[96];sprintf_s(what,"park issued / %.1f m/s, due at %.1f m",speed,commitAt);
                        stopLine(what,at);
                        // R19: a car that had stood in a queue counted as stalled here and lost the park just given.
                        if(planned){lastProgress=now;crawlSince=0;return;}
                    }
                } else if(finalApproach && !parking && !parkHeld && !atShoulder && remaining<commitAt && speed>=(tightLine()?slowMergeSpeed+.5f:10.f)){
                    parkHeld=true;
                    char what[96];sprintf_s(what,"park due / too fast at %.1f m/s, due at %.1f m",speed,commitAt);
                    stopLine(what,at);
                }
                if(settledEarly && aligned && !atShoulder && !corrected && offset.x>1.6f &&
                   !(IS_PED_ON_FOOT(me) && closeTo(me,vehicle,10.f))){
                    correctedCurb=true;directPark=0; // stalled: a new approach, not the end of this park
                    if(offset.y<6.f || offset.y<3.2f*offset.x || offset.y>24.f){
                        refuseSpot(curb);
                        hasShoulder=shoulder(vehicle,12.f,curb);
                    }
                    // R9: a dropped point kept its drive order and parking state.
                    if(!hasShoulder){++failedSpots;rejectStop("no clear point after the curb correction",at,now);return;}
                    cruise=4.f;lastProgress=now;crawlSince=0;parking=false;
                    nearestShoulder=10000.f;approachCurb(driver,vehicle);grantApproach(at,speed,now);
                }
                // Slow or parking and past the point, or stalled short in line (or after
                // the one correction): look again ahead. Bounded by rejectStop.
                else if(!atShoulder && (slow || parking) && (offset.y< -1.f || (stalled && (corrected || std::abs(offset.x)<1.6f))) &&
                        !(IS_PED_ON_FOOT(me) && closeTo(me,vehicle,10.f))){
                    // Within 2.5 m and in line but angled or just past: one straightening
                    // park onto the same point before giving up a position almost reached.
                    if(closeToPoint && !realigned && vh::runtime.exists(park)){
                        bool wait=false;
                        if(const char* blocked=correctionBlocked(at,speed,officerCar,now,wait)){
                            if(!wait || !slow)rejectStop(blocked,at,now,problemDetail);
                            return;
                        }
                        realigned=true;parking=true;lastProgress=now;crawlSince=0;
                        vh::invoke<void>(park,driver,vehicle,curb,roadHeading,1,parkAngle,TRUE);
                        stopLine("final park / straighten at the stop point",at);
                        return;
                    }
                    if(stalled && offset.y>0.f && parking && !insideRecess)recordApproach(false);
                    rejectStop(offset.y< -1.f?"passed the stop point":"stranded short of the stop point",at,now);
                    return;
                }
                // R19: a Rebla stood 17 s in its park without a decision. More than 1.6 m left of the point, or at an
                // angle, no rule above applies. It stays if it is off the road, else it is given another place.
                else if(planned && parking && !atShoulder && !staying && !officerAtWindow && !directed && !relocating &&
                        speed<.5f && now-lastProgress>=4500 && !(IS_PED_ON_FOOT(me) && closeTo(me,vehicle,10.f))){
                    rejectStop("park stalled",at,now);return;
                }
            }
            // Never convert a failed shoulder lookup into an emergency stop at road speed.
            // Revalidate before braking. An officer at the window always gets the halt.
            if(!haltIssued && atShoulder && !officerAtWindow){
                bool positional=false;
                if(const char* why=arrivalProblem(at,positional)){
                    // Up to 4 m short or beside the lane: one slow park onto the same
                    // validated curb, then the same re-check. Never a halt mid-lane.
                    if(positional && !crept && vh::runtime.exists(park)){
                        bool wait=false;
                        if(const char* blocked=correctionBlocked(at,speed,GET_VEHICLE_PED_IS_USING(me,FALSE),now,wait)){
                            if(!wait)rejectStop(blocked,at,now,problemDetail);
                            return;
                        }
                        advanceForCorrection(at,GET_VEHICLE_PED_IS_USING(me,FALSE));
                        crept=true;creepUntil=now+5000;parking=true;lastProgress=now;
                        vh::invoke<void>(park,driver,vehicle,curb,roadHeading,1,parkAngle,TRUE);
                        char what[160];sprintf_s(what,"final park / %s%s",why,problemDetail);
                        stopLine(what,at);
                        return;
                    }
                    rejectStop(why,at,now,problemDetail);return;
                }
            }
            if(!haltIssued && (atShoulder || officerAtWindow)){
                stopIndicating();haltIssued=true;deadline=haltDeadline(now);curbHalt=atShoulder && !officerAtWindow;
                if(curbHalt){arrivalTrace("halt",at,true);stopLine("braking at roadside",at);}
            }
            if(haltIssued && now>=nextBrake){
                nextBrake=now+1250;
                if(speed>stoppedSpeed)BRING_VEHICLE_TO_HALT(vehicle,std::clamp(speed*1.8f,2.f,35.f),4000,FALSE,FALSE);
                if(speed<1.25f && vh::runtime.exists(handbrake)){vh::invoke<void>(handbrake,vehicle,TRUE);brakeHeld=true;}
            }
            if(!haltIssued || speed>stoppedSpeed)stationarySince=0;
            // R9: an officer's halt settles at any angle. It timed out and sent the driver off beside them.
            else if(hasShoulder && curbHalt && !officerAtWindow && misalignment()>=alignLimit()) {
                stationarySince=0;
            } else if(!stationarySince || now-lastSpeedSample>900 || distance(at,stationaryAt)>.18f){
                stationarySince=now;stationaryAt=at;
            }
            lastSpeedSample=now;
            // At the limit, a car seen at rest on an earlier check has stopped: check and announce it now.
            if(stationarySince && (now-stationarySince>=settleTime || (now>=deadline && now>stationarySince))){
                // Revalidate before announcing. Never send a car off from an officer on foot.
                if(curbHalt && !(IS_PED_ON_FOOT(me) && closeTo(me,vehicle,10.f))){
                    if(const char* why=arrivalProblem(at)){rejectStop(why,at,now,problemDetail);return;}
                }
                if(curbHalt){arrivalTrace("settled",at,true);recordApproach(true);}
                stopLine(curbHalt?"stopped at roadside":"stopped beside officer or yield",at);
                TASK_PAUSE(driver,INT_MAX);
                parked=true;relocating=false;parkedHazards();report(L"Vehicle stopped. Approach the driver to run their ID in the MDT.");
                // Once per stop, also when the driver is moved to another spot later.
                if(!announced){announced=true;queueUnitEvent(UnitEvent::TrafficStop);}
            } else if(now>=deadline) {giveUp(at,now);return;}
        }
        // On a tow truck the brake would fight the tow.
        constexpr uint64_t attached=0x40A63F48119529C5ull;
        if(parked && now>=nextBrake && !(vh::runtime.exists(attached) && vh::invoke<bool>(attached,vehicle))) {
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
                if(!exists(ped) || underOrder(ped) || IS_PED_CUFFED(ped) || IS_PED_DEAD_OR_DYING(ped,FALSE) || Escort::downed(ped)){handOver(ped);continue;}
                if(!staysOut[i])continue;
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
                    if(seated && now>=exitRetry[i]) {
                        if(waiting!=waitingOutside.end())waitingOutside.erase(waiting);
                        TASK_LEAVE_VEHICLE(ped,vehicle,0,{},0,0);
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
                }
            }
        }
        contact=parked && GET_ENTITY_SPEED(vehicle)<=stoppedSpeed && closeTo(me,driver,6.f)?driver:Ped{};
    }
    bool canInspectVehicle(Ped me,float range=6.f) const {
        return parked && !pursuit && exists(vehicle) && IS_PED_ON_FOOT(me) && closeTo(me,vehicle,range) &&
            GET_ENTITY_SPEED(vehicle)<=stoppedSpeed;
    }
    std::wstring inspect(Action action,Ped me) {

        if(!parked || pursuit || !exists(vehicle)) return L"Wait for an active traffic stop to park.";
        if(!canInspectVehicle(me))
            return L"Stand beside the stopped vehicle.";
        if(action==Action::SearchVehicle)return searchVehicle(me,vehicle);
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
            for(auto ped:people)found+=std::wstring(found.empty()?L"":L" ")+(ped==driver?L"Driver: ":L"Passenger: ")+searchPerson(ped);
            return L"Searched "+std::to_wstring(people.size())+L" occupant(s). "+found;
        }
        unsigned issued=0;
        for(auto ped:people) {
            if((IS_ENTITY_A_MISSION_ENTITY(ped) && !holds(ped)) || underOrder(ped) || IS_PED_CUFFED(ped)) continue;
            const auto previous=std::find(orderedOut.begin(),orderedOut.end(),ped);
            if(previous!=orderedOut.end()){
                const auto i=static_cast<size_t>(previous-orderedOut.begin());
                if(stopClock()<exitRetry[i])continue;
                staysOut[i]=true; exitRetry[i]=stopClock()+6000;
            } else {
                orderedOut.push_back(ped); exitRetry.push_back(stopClock()+6000);staysOut.push_back(true);
            }
            if(!holds(ped) && retainRunner(ped))claimed.push_back(ped);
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
