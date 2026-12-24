    // Included inside struct TrafficStop. R13: comparative spot choice, recessed pull-offs and the
    // officer's "find a new spot" command. Uses only the ground, ray, graph and traffic helpers and the
    // natives of traffic-stop.inc. Nothing here can tell a painted bay, a bridge or grass by name.

    // ---- Bounds, per explicit command ----
    static constexpr float searchMetres=150.f,refusedRadius=5.f;
    static constexpr unsigned maxFailedSpots=2;
    static constexpr float farthestLook=120.f;
    // Score bands: taken on sight, taken at the end of a survey, taken once 6 s have been searched.
    static constexpr float scoreGood=80.f,scoreFair=65.f,scoreLast=50.f;
    static constexpr ULONGLONG lastResortAfter=6000;
    static constexpr float neighbourhood=24.f; // five stations at 6 m spacing
    static constexpr float slopeLimit=.2126f;  // tan 12 degrees

    std::vector<Vector3> refusedSpots;
    unsigned failedSpots=0;
    float travelled=0;
    Vector3 travelFrom{};
    mutable DriverAwareness awareness;
    ULONGLONG nextRecess=0;
    ULONGLONG nextSurveyReport=0;
    unsigned assessLeft=0;
    const char* lastHeldBack=nullptr;

    bool nearRefused(Vector3 p) const {
        for(const auto& spot:refusedSpots)if(std::hypot(p.x-spot.x,p.y-spot.y)<refusedRadius && std::abs(p.z-spot.z)<5.f)return true;
        return false;
    }
    void refuseSpot(Vector3 p){
        // Once each: a second entry would only push an older place out of the list.
        for(const auto& spot:refusedSpots)if(distance(spot,p)<.5f)return;
        if(refusedSpots.size()>=8)refusedSpots.erase(refusedSpots.begin());
        refusedSpots.push_back(p);
    }
    // A held destination did not work out. It is not offered again to this driver.
    bool failedEntrance=false;
    void failSpot(){
        if(!planned || steering())++failedSpots;
        refuseSpot(curb);
        if(recessed){
            if(!planned || steering())failedEntrance=true;
            refuseSpot(entrancePoint);
        }
    }

    // Stanier: 10.6 m right needs 33.9 m at 1 in 3.2, and at 8 m/s a 250 ms check can step over the 2 m
    // left before a fixed 36 m gate. The gate opens two checks and 6 m before the merge is due.
    static float approachGate(float right,float speed){
        return std::clamp(3.2f*std::clamp(right,0.f,11.f)+speed*.5f+6.f,36.f,60.f);
    }
    // A held point stays usable slightly past the 1 in 3.2 a choice asks for.
    static bool commitOk(Vector3 local){
        // R18: a Rebel lost its place at 11.6 m, chosen at 8.2 m on a road that bent in between.
        return local.x>=.8f && local.x<=(planned?12.5f:11.f) && local.y>=(planned?2.1f:2.6f)*local.x;
    }

    // ---- Candidates ----
    struct Spot {
        Vector3 at{},mapped{},mouth{};
        float course=0,slide=0,ground=0;  // as chosen() logs them
        float left=0;                     // metres right of the graph edge it follows
        float location=0,extra=0,across=0,score=0,ahead=0;
        float run=0; // R18: metres before the place at which the car leaves its lane, on a checked path
        std::array<float,6> part{};
        bool barrier=false; // R20: the shoulder along a barrier, see barrierPlace()
        bool walk=false,strip=false,snug=false,recess=false,fragile=false,valid=false,shortTurn=false,familiar=false;
        const char* label="";
        char how[96]{};
    };
    static constexpr const char* tooSteep="ground steeper than 12 degrees";
    static constexpr const char* noSupport="no support under the whole body";
    static constexpr const char* noWalkUp="no 0.9 m walk-up on a safe side";
    static constexpr const char* mouthBlocked="entrance narrower than the body plus 1 m";
    static constexpr const char* refusedPlace="within 5 m of a place already refused";

    // slope: the steeper of pitch and roll over the four wheels' corners, -1 when nothing was measured.
    static const char* slopeProblem(Vector3 at,float course,float ownW,float ownL,float& slope){
        std::array<float,4> z{};
        size_t corner=0;unsigned measured=0;
        slope=-1.f;
        for(float tip:{ownL,-ownL})for(float side:{-ownW,ownW}){
            if(groundAt(along(at,course,side,tip),z[corner]))++measured;
            ++corner;
        }
        if(!measured)return nullptr;
        if(measured<4)return noSupport;
        const float roll=std::abs((z[1]-z[0])+(z[3]-z[2]))/(4.f*ownW);
        const float pitch=std::abs((z[0]-z[2])+(z[1]-z[3]))/(4.f*ownL);
        slope=(std::max)(roll,pitch);
        if(slope<=slopeLimit)return nullptr;
        sprintf_s(problemDetail," / %.0f deg",std::atan(slope)*57.2958f);
        return tooSteep;
    }
    // Room for a person 0.9 m wide beside the front and rear doors. 1: yes, 0: no, -1: no ground measured.
    static int standingRoom(Vector3 at,float course,float side,float ownW){
        for(float dy:{.3f,-1.2f}){
            const auto base=along(at,course,0,dy);
            float baseZ=0;
            if(!groundAt(base,baseZ))return -1;
            for(float out:{ownW+.45f,ownW+.9f}){
                float z=0;
                if(!groundAt(along(base,course,side*out,0),z) || std::abs(z-baseZ)>.35f)return 0;
            }
            Vector3 hit{},normal{};
            auto from=base,to=along(base,course,side*(ownW+.9f),0);from.z=to.z=baseZ+1.f;
            if(PriorityScene::shopRay(from,to,hit,normal))return 0;
        }
        return 1;
    }
    // Both sides of the way in: body plus 0.5 m a side at the lane, narrowing to 0.2 m at its rear end.
    static bool corridorClear(Vector3 at,float course,float ownW,float ownL){
        Vector3 hit{},normal{};
        for(float side:{-1.f,1.f}){
            auto from=along(at,course,-3.f+side*(ownW+.5f),-ownL-6.f),to=along(at,course,side*(ownW+.2f),-ownL);
            from.z+=.7f;to.z+=.7f;
            if(PriorityScene::shopRay(from,to,hit,normal))return false;
        }
        return true;
    }
    // Animus: refused 0.78 m short, 0.2 m left and 2.4 degrees off a point that only passed exactly. The
    // arrival's own check with the real body, 1 m short, 0.30 m to either side and 3 degrees turned.
    static bool toleratesMiss(Vehicle target,Vector3 at,float course,bool clearOfRoad,float ownW,float ownL){
        struct Miss{float right,turn;};
        constexpr float turned=.0523599f;
        bool fits=true;
        for(const Miss miss:{Miss{-.3f,turned},Miss{-.3f,-turned},Miss{.3f,0.f}}){
            const auto pose=along(at,course,miss.right,-1.f);
            float kerb=0;
            if(surfaceProblem(target,pose,course+miss.turn,course,clearOfRoad,kerb) ||
               levelLaneProblem(target,pose,course+miss.turn,clearOfRoad,kerb)){fits=false;break;}
        }
        if(fits){
            Vector3 hit{},normal{};
            auto from=along(at,course,ownW+.3f,-ownL),to=along(at,course,ownW+.3f,ownL);from.z+=1.f;to.z+=1.f;
            fits=!PriorityScene::shopRay(from,to,hit,normal);
        }
        arrivalNote[0]=problemDetail[0]=0;
        return fits;
    }
    // Stand up to 0.5 m further right when that alone makes the place tolerant and stays on level ground.
    void settleTolerance(Vehicle target,Spot& s,float ownW,float ownL) const {
        const bool clearOfRoad=s.strip || s.snug;
        s.fragile=!toleratesMiss(target,s.at,s.course,clearOfRoad,ownW,ownL);
        if(!s.fragile)return;
        for(float further:{.25f,.5f}){
            const auto p=along(s.at,s.course,further,0);
            const float kerb=kerbRight(p,s.course);
            if(kerb==-1.f || (kerb>=0.f && kerb<ownW+.1f))return;
            if(nearRefused(p) || !mergeOk(mergeLocal(target,p),mergeSlope(target)) ||
               standProblem(target,p,clearOfRoad,s.strip?s.left+further:0.f) ||
               entryBlocked(target,p,s.course,Vehicle{},entryReach(s.strip?s.left+further:0.f)) ||
               !toleratesMiss(target,p,s.course,clearOfRoad,ownW,ownL))continue;
            s.at=p;if(s.strip)s.left+=further;
            s.fragile=false;return;
        }
        arrivalNote[0]=problemDetail[0]=0;
    }
    // Weights: location 30, separation 20, entrance 15, walk-up 15, surface 10, proximity 10. The candidate
    // has passed its own hard checks already. False: refused here, and logged.
    bool assess(Vehicle target,Spot& s,bool allowShift=true){
        if(!assessLeft)return false;
        --assessLeft;
        float ownW=.95f,ownL=2.3f;bodyHalf(target,ownW,ownL);
        // A recessed place already has 0.5 m a side and 1 m at each end, and no kerb or lane to measure from.
        if(allowShift && !s.recess)settleTolerance(target,s,ownW,ownL);
        problemDetail[0]=arrivalNote[0]=0;
        float slope=-1.f;
        const char* why=nearRefused(s.at)?refusedPlace:slopeProblem(s.at,s.course,ownW,ownL,slope);
        if(!why && !s.recess && !corridorClear(s.at,s.course,ownW,ownL))why=mouthBlocked;
        if(!why)why=sceneProblem(target,s.at,s.course,ownW,ownL);
        if(!why && s.recess)why=crossingProblem(s.mouth,ownL);
        const float gap=(s.strip?s.left:ownW+.25f)-ownW; // left side to the lane, off the graph only
        float walkUp=10.f; // no ground measured
        if(!why){
            const int right=standingRoom(s.at,s.course,1.f,ownW);
            if(right>0)walkUp=15.f;
            else if(right==0){
                // The traffic side is safe only with the whole 0.9 m off the lane.
                if(s.strip && gap>=.88f && standingRoom(s.at,s.course,-1.f,ownW)>0)walkUp=12.f;
                else why=noWalkUp;
            }
        }
        if(why){logRejection(target,s.at,why);return false;}
        const auto merge=mergeLocal(target,s.at);
        s.across=merge.x;
        s.ahead=s.recess?mergeLocal(target,s.mouth).y:merge.y;
        const float ratio=merge.y/(std::max)(merge.x,.8f);
        s.part[0]=s.location;
        s.part[1]=s.strip || s.snug?14.f+6.f*std::clamp(gap,0.f,1.f):9.f+1.5f*std::clamp(merge.x-2.5f,0.f,2.6f);
        s.part[2]=s.recess?12.f:13.f+2.f*std::clamp((ratio-3.2f)/2.3f,0.f,1.f);
        if(s.fragile)s.part[2]-=10.f;
        s.part[3]=walkUp;
        s.part[4]=slope<0.f?7.f:10.f-std::clamp((slope-.05f)*30.f,0.f,5.f);
        s.part[5]=(std::max)(0.f,10.f-s.extra/15.f-(s.recess?3.f:0.f));
        s.score=0;for(const float part:s.part)s.score+=part;
        // Without tolerance its neighbours are always looked at first.
        if(s.fragile)s.score=(std::min)(s.score,scoreGood-1.f);
        s.valid=true;
        return true;
    }
    static DriverAwareness::Route routeFor(const Spot& s){
        return {s.ahead,s.score,s.recess,s.across,s.recess?distance(s.mouth,s.at):0.f,s.familiar,s.fragile};
    }
    static bool outranks(const Spot& s,const Spot& pick){
        return !pick.valid || DriverAwareness::prefer(routeFor(s),routeFor(pick),scoreFair);
    }

    // ---- Recessed pull-offs, up to 30 m right ----
    // The car first reaches a waypoint in the entrance and then parks well past it, never in the mouth.
    bool recessed=false,entranceDrive=false,insideRecess=false,shortTurn=false;
    Vector3 entrancePoint{};
    float recessCourse=0;
    static constexpr float recessLeast=12.f,recessMost=30.f;
    // Level, unobstructed ground off the graph straight right of a graph edge, in metres.
    static float levelDepth(Vector3 edge,float course,float dy,float limit){
        constexpr uint64_t onRoad=0x03AC94F6EDA40B54ull;
        const auto base=along(edge,course,0,dy);
        float level=0;
        if(!groundAt(base,level))return 0.f;
        const float first=level;
        float depth=0;
        for(float r=.5f;r<=limit;r+=r<4.f?.5f:1.5f){
            const auto p=along(base,course,r,0);
            float z=0;
            if(!groundAt(p,z) || std::abs(z-level)>=(r<=4.f?.08f:.2f))break;
            if(r>=1.5f && vh::invoke<bool>(onRoad,p,Entity{}))break; // a side road or another lane
            level=z;depth=r;
        }
        if(depth<=0.f)return 0.f;
        Vector3 hit{},normal{};
        auto from=base,to=along(base,course,depth,0);from.z=first+.7f;to.z=level+.7f;
        if(PriorityScene::shopRay(from,to,hit,normal))
            depth=std::clamp(std::cos(course)*(hit.x-base.x)+std::sin(course)*(hit.y-base.y)-.3f,0.f,depth);
        return depth;
    }
    // shopRay() reads map geometry only, and an unread ray counts as clear there. Fences, poles and trees can
    // be objects. Same natives, with the flags already used by the shop doors (17: map and objects) and the
    // tow winch (31: vehicles and people too). An unread ray is never clear here.
    static constexpr int solidFlags=17,everythingFlags=31;
    static bool solidBetween(Vector3 from,Vector3 to,int flags,Vehicle target,Vehicle skip){
        constexpr uint64_t cast=0x5CE1AA79C886F927ull,read=0xAEF704E212175383ull;
        if(!vh::runtime.exists(cast) || !vh::runtime.exists(read))return true;
        const auto handle=vh::invoke<int>(cast,from,to,flags,target,7);
        alignas(16) uint64_t hit=0;
        alignas(16) Entity object{};
        alignas(16) Vector3 end{},normal{};
        if(!handle || vh::invoke<unsigned>(read,handle,&hit,&end,&normal,&object,FALSE)!=2)return true;
        return hit!=0 && !(skip.valid() && object==skip);
    }
    // Rays 0.6 m up and at most 0.35 m apart. Very thin objects may fall between samples.
    static bool sweptClear(Vector3 from,Vector3 to,float half,int flags,Vehicle target,Vehicle skip){
        const float dx=to.x-from.x,dy=to.y-from.y,metres=std::hypot(dx,dy);
        if(metres<.1f)return false;
        const int gaps=(std::max)(2,static_cast<int>(std::ceil(2.f*half/.35f)));
        for(int i=0;i<=gaps;++i){
            const float side=half*(2.f*static_cast<float>(i)/static_cast<float>(gaps)-1.f)/metres;
            const Vector3 a{from.x+side*dy,from.y-side*dx,from.z+.6f,0},b{to.x+side*dy,to.y-side*dx,to.z+.6f,0};
            if(solidBetween(a,b,flags,target,skip))return false;
        }
        return true;
    }
    const char* crossingProblem(Vector3 at,float halfLength) const {
        const auto signal=awareness.crossing(at,halfLength);
        if(!signal)return nullptr;
        sprintf_s(problemDetail," / model %016llX near %.1f %.1f",signal,at.x,at.y);
        return "traffic signal or pedestrian crossing";
    }
    // An open passenger side cannot compensate for a pole in the driver's door
    // strip. Test along the vehicle, including a short stop behind the target.
    const char* sceneProblem(Vehicle target,Vector3 at,float course,float w,float l) const {
        if(const auto why=crossingProblem(at,l))return why;
        auto rear=along(at,course,-w-.45f,-l-1.f),front=along(at,course,-w-.45f,l+.5f);
        if(!groundAt(rear,rear.z) || !groundAt(front,front.z))return "driver side ground unknown";
        if(!sweptClear(rear,front,.48f,solidFlags,target,Vehicle{}))return "driver side obstructed";
        return nullptr;
    }
    // People and vehicles, parked or moving, on the way from `from` to the place or in the place itself.
    // Moving ones also where they will be in 1 and 2 s. nullptr when clear, else the kind, with problemDetail.
    // approach: `from` is the moving car itself, still on its way in, so laneFlow() is left out. Never set
    // for the way through an entrance, a place inside, or a start from rest.
    static const char* recessOccupied(Vehicle target,Vector3 from,Vector3 at,float course,Vehicle skip,bool approach=false,
                                      bool standingOnly=false){
        // Written only with a reason: a caller may still hold the detail of its own finding.
        auto kind=[&](Entity item,const char* what){
            const auto off=GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(target,position(item));
            sprintf_s(problemDetail," / %.1f m right, %+.1f m ahead, %.1f m/s",off.x,off.y,GET_ENTITY_SPEED(item));
            return what;
        };
        const auto driverPed=GET_PED_IN_VEHICLE_SEAT(target,-1);
        if(!exists(driverPed)){problemDetail[0]=0;return "driver missing";}
        float ownW=.95f,ownL=2.3f;bodyHalf(target,ownW,ownL);
        const float c=std::cos(course),s=std::sin(course),dx=at.x-from.x,dy=at.y-from.y,square=dx*dx+dy*dy;
        // within: how far along the way the car itself can be by then.
        const float length=std::sqrt(square),mine=GET_ENTITY_SPEED(target);
        auto hits=[&](Vector3 p,float radius,float within){
            if(std::abs(p.z-at.z)>3.f)return false;
            const float px=p.x-from.x,py=p.y-from.y;
            const float t=square>.01f?std::clamp((px*dx+py*dy)/square,0.f,1.f):0.f;
            if(t*length>within)return false;
            if(std::hypot(px-t*dx,py-t*dy)<ownW+.5f+radius)return true;
            const float ax=p.x-at.x,ay=p.y-at.y;
            return std::abs(c*ax+s*ay)<ownW+.5f+radius && std::abs(-s*ax+c*ay)<ownL+1.f+radius;
        };
        auto reaches=[&](Entity item,float end,float radius){
            const auto p=position(item);
            const float pace=GET_ENTITY_SPEED(item),heading=GET_ENTITY_HEADING(item);
            if(standingOnly && !(pace<.5f))return false; // R18: at the choice, only what will still be there
            for(float later:{0.f,1.f,2.f}){
                if(later>0.f && !(pace>=.5f))break;
                // R19: a rider or car crossing the far end now is gone when we get there. Asked again on every check.
                const float within=planned && approach && pace>=3.f?(std::max)(mine,2.f)*(later+1.f)+ownL+4.f:1e6f;
                for(float tip:{-end,0.f,end})if(hits(along(p,heading,0,tip+pace*later),radius,within))return true;
            }
            return false;
        };
        std::vector<Ped> peds;
        if(nearbyRoster(driverPed,peds))
            for(const auto ped:peds)
                if(exists(ped) && !exists(GET_VEHICLE_PED_IS_USING(ped,FALSE)) && reaches(ped,0.f,.4f))
                    return kind(ped,approach?"pedestrian on the approach":"pedestrian in the recessed area");
        std::vector<Vehicle> cars;readNearbyVehicles(driverPed,cars);
        for(const auto car:cars){
            if(car==target || car==skip || !exists(car))continue;
            float halfW=.95f,halfL=2.3f;bodyHalf(car,halfW,halfL);
            if(reaches(car,(std::max)(0.f,halfL-halfW),halfW) && !(approach && laneFlow(target,car)))
                return kind(car,approach?"vehicle on the approach":"vehicle in the recessed area");
        }
        return nullptr;
    }
    // R17: the swept path starts under the moving car, so its own follower's position a second from now read
    // as a blocked turn on every check, and the driver stayed in the lane until too close. Traffic going our
    // way that is mostly behind our own body, or ahead and not being caught up, never meets the turn. One
    // riding up on our right is further right than that, and parked, slower or crossing traffic still counts.
    // Same lane now and, on its own heading, in 2 s: left only while the bodies overlap sideways (we may
    // already be moving out), right as above. An unreadable value fails every comparison and is never exempt.
    static bool laneFlow(Vehicle target,Vehicle car){
        const float speed=GET_ENTITY_SPEED(target),pace=GET_ENTITY_SPEED(car);
        // Also while our car waits on its path: a follower queues behind it.
        if(!std::isfinite(speed) || !std::isfinite(pace) || pace<.5f)return false;
        const auto at=position(target),p=position(car);
        const float course=roadCourse(target,at,.5f);
        const float turn=std::remainder(GET_ENTITY_HEADING(car)-course,6.283185307f);
        if(!(std::abs(p.z-at.z)<=3.f) || !(std::abs(turn)<=.35f))return false;
        const float c=std::cos(course),s=std::sin(course),dx=p.x-at.x,dy=p.y-at.y,right=c*dx+s*dy,on=-s*dx+c*dy;
        float ownW=.95f,ownL=2.3f,halfW=.95f,halfL=2.3f;bodyHalf(target,ownW,ownL);bodyHalf(car,halfW,halfL);
        // R18: 15.9 m/s, 23.7 m ahead and 1.0 m right held a turn for 3.3 s. A vehicle ahead and drawing away
        // is gone before we get there, as long as it is in our lane at all.
        const float most=planned && on>ownL+halfL && pace>=2.f && pace+.5f>=speed?ownW+halfW:.75f*halfW;
        for(float side:{right,right-2.f*pace*std::sin(turn)}) // headings are positive to the left
            if(!(side>= -ownW-halfW && side<=most))return false;
        if(on< -ownL-halfL)return true;
        return on>ownL+halfL && pace>=2.f && pace+.5f>=speed;
    }
    // The merge is measured along the road, but the car turns from its own nose. R16: 27 degrees off the road,
    // a point 25.7 m right and 29 m ahead of the car still passed. A choice needs 1 in 3.2 (17 degrees) and a
    // bend adds up to 14, so 1 in 1.5 (34 degrees) refuses only a car that points away.
    static constexpr const char* facingAway="car points away from the turn";
    static bool turnFeasible(Vehicle car,Vector3 goal){
        const auto off=GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(car,goal);
        if(std::abs(off.x)<=1.6f || off.y>=1.5f*std::abs(off.x))return true;
        sprintf_s(problemDetail," / %.1f m right, %.1f m ahead of the car",off.x,off.y);
        return false;
    }
    // Road users in the way of a car on its approach, before it commits and while it moves.
    const char* approachConflict(Vehicle car,Vector3 goal,float course,float speed,Vehicle skip,bool merging) const {
        if(const auto why=recessOccupied(car,position(car),goal,course,skip,true))return why;
        return merging && crossingTraffic(car,goal,course,speed,skip)?stripMoving:nullptr;
    }
    // Everything that keeps a car in its lane although the turn is due. problemDetail is always this reading's.
    const char* turnBlocked(Vehicle car,Vector3 goal,float course,float reach) const {
        const auto skip=GET_VEHICLE_PED_IS_USING(owner,FALSE);
        problemDetail[0]=0;
        if(!turnFeasible(car,goal))return facingAway;
        if(entryBlocked(car,goal,course,skip,reach))return stripEntry;
        return approachConflict(car,goal,course,GET_ENTITY_SPEED(car),skip,true);
    }
    // At most eight lines per entrance: due for the first time, a new reason, given up.
    const char* gateState=nullptr;
    unsigned gateNotes=0;
    void gateNote(const char* state,const char* detail,bool closing=false){
        if(!closing && (state==gateState || gateNotes>=7))return;
        const char* before=gateState?gateState:"never due";
        gateState=state;++gateNotes;
        const auto merge=mergeLocal(vehicle,entrancePoint);
        char note[360];
        _snprintf_s(note,_TRUNCATE,"Pull-over / entrance %s / %s%s%s%s / %.1f m to go, gate %.1f m, margin %+.1f m / drive ordered %d / +%llu ms",
            closing?"given up":gateNotes==1?"first due":"now",state,detail,closing?" / before: ":"",closing?before:"",
            distance(position(vehicle),entrancePoint),gateFor(merge.x,GET_ENTITY_SPEED(vehicle)),
            merge.y-2.f*merge.x,int(entranceDrive),sinceRequest());
        fleetSample(note);
    }
    // The whole way in and the place itself. Run before a place is ranked, before a parked car leaves for
    // it, and (atMouth) again in the entrance just before the park. nullptr when usable.
    const char* recessProblem(Vehicle target,Vector3 mouth,Vector3 at,float course,Vehicle skip,bool atMouth,bool checkTraffic=true) const {
        constexpr uint64_t onRoad=0x03AC94F6EDA40B54ull;
        problemDetail[0]=0;
        if(!vh::runtime.exists(onRoad))return "no road query for the recessed area";
        float ownW=.95f,ownL=2.3f;bodyHalf(target,ownW,ownL);
        const float wide=ownW+.5f;
        // crossStreet() ignores nodes on another level.
        for(float dy:{-10.f,0.f,10.f})if(crossStreet(course,along(mouth,course,-1.5f,dy)))return "junction at the entrance";
        const float dx=at.x-mouth.x,dy=at.y-mouth.y,metres=std::hypot(dx,dy);
        float first=0;
        if(metres<1.f || !groundAt(mouth,first))return "no ground in the entrance";
        const int steps=(std::max)(1,static_cast<int>(std::ceil(metres/2.f)));
        float level=first;
        for(int i=1;i<=steps;++i){
            const float t=static_cast<float>(i)/static_cast<float>(steps);
            const Vector3 p{mouth.x+t*dx,mouth.y+t*dy,mouth.z+t*(at.z-mouth.z),0};
            float z=0;
            if(!groundAt(p,z) || std::abs(z-level)>.3f)return "way into the recessed area not level";
            if(vh::invoke<bool>(onRoad,p,Entity{}))return "road across the recessed area";
            level=z;
        }
        for(float side:{-wide,wide})for(float tip:{-ownL-1.f,ownL+1.f}){
            float z=0;
            if(!groundAt(along(at,course,side,tip),z) || std::abs(z-level)>.3f)return noSupport;
        }
        if(bodyOnRoad(target,at,course))return "road across the recessed area";
        auto door=mouth,place=at;door.z=first;place.z=level;
        if(!atMouth){
            // From the lane, about 1 in 3, to the entrance.
            auto lane=along(door,course,-3.5f,-ownL-8.f);
            float z=0;
            if(groundAt(lane,z))lane.z=z;
            if(!sweptClear(lane,door,wide,solidFlags,target,skip) || entryBlocked(target,mouth,course,skip))return mouthBlocked;
        }
        // In the entrance the car's own occupants would stop a ray for people. The lists cover those there.
        const int flags=atMouth?solidFlags:everythingFlags;
        if(!sweptClear(door,place,wide,flags,target,skip))return "obstruction on the way into the recessed area";
        if(!sweptClear(along(place,course,0,-ownL-1.f),along(place,course,0,ownL+1.f),wide,flags,target,skip))
            return "obstruction in the recessed place";
        return checkTraffic?recessOccupied(target,mouth,at,course,skip):nullptr;
    }
    // The car as it stands inside: no kerb, road edge or lane is expected beside it, only a level, solid,
    // empty footprint at its real heading, off the road.
    const char* recessArrival(Vector3 at) const {
        problemDetail[0]=0;
        const float heading=GET_ENTITY_HEADING(vehicle);
        float ownW=.95f,ownL=2.3f,slope=-1.f,z=0;bodyHalf(vehicle,ownW,ownL);
        if(!groundAt(at,z))return noSupport;
        if(const char* why=slopeProblem(at,heading,ownW,ownL,slope))return why;
        if(bodyOnRoad(vehicle,at,heading))return "body in the lane";
        if(const auto why=sceneProblem(vehicle,at,heading,ownW,ownL))return why;
        auto rear=along(at,heading,0,-ownL),front=along(at,heading,0,ownL);
        if(!groundAt(rear,rear.z))rear.z=z;
        if(!groundAt(front,front.z))front.z=z;
        return sweptClear(rear,front,ownW+.1f,solidFlags,vehicle,Vehicle{})?nullptr:"obstruction in the recessed place";
    }
    // When a pin marks a driveway, use the opening as the first waypoint.
    // A tight turn from rest must pass the swept path from the actual car.
    bool shortEntry(Vehicle target,Vector3 mouth,float halfWidth) const {
        const auto off=GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(target,mouth);
        if(off.x<-.5f || off.x>9.f || off.y<(std::max)(6.f,1.25f*off.x) || off.y>30.f)return false;
        auto from=position(target);
        return groundAt(from,from.z) && sweptClear(from,mouth,halfWidth+.5f,solidFlags,target,Vehicle{}) &&
               !recessOccupied(target,from,mouth,GET_ENTITY_HEADING(target),Vehicle{});
    }
    bool surveyRecess(Vehicle target,float lead,Spot& found,float until=farthestLook,
                      const Vector3* pin=nullptr,bool fromRest=false,std::vector<Spot>* options=nullptr) {
        constexpr uint64_t onRoad=0x03AC94F6EDA40B54ull;
        if(!vh::runtime.exists(onRoad))return false;
        float ownW=.95f,ownL=2.3f;bodyHalf(target,ownW,ownL);
        unsigned tries=8,openings=0;
        found={};
        for(const float extra:{0.f,6.f,12.f,18.f,24.f,30.f,36.f,42.f}){
            if((pin && extra>0.f) || lead+extra>farthestLook || lead+extra>until)break;
            auto lane=laneAhead(target,lead+extra);
            const float course=roadCourse(target,lane,.5f);
            float z=0;
            if(!groundAt(lane,z))continue;
            lane.z=z;
            // Measured from a lane. From inside a lot the first step would pass for a road edge.
            if(!vh::invoke<bool>(onRoad,lane,Entity{}))continue;
            float edgeAt=-1.f;
            for(int i=1;i<=18 && edgeAt<0.f;++i)if(!vh::invoke<bool>(onRoad,along(lane,course,.5f*i,0),Entity{}))edgeAt=.5f*i;
            if(edgeAt<0.f)continue;
            const auto edge=along(lane,course,edgeAt,0);
            auto mouth=along(edge,course,1.5f,0);
            if(!groundAt(mouth,z))continue;
            mouth.z=z;
            if(nearRefused(mouth) || crossStreet(course,edge))continue;
            if(!pin && DriverAwareness::experience(generation,tickAt,mouth,mouth,course,true)<0)continue;
            const auto local=mergeLocal(target,mouth);
            const bool interior=pin && std::hypot(mouth.x-pin->x,mouth.y-pin->y)>5.f;
            const bool tight=fromRest && local.y<30.f;
            if(tight ? !shortEntry(target,mouth,ownW) : !mergeOk(local,mergeSlope(target)))continue;
            const float depth=levelDepth(edge,course,0,recessMost);
            if(depth<recessLeast || levelDepth(edge,course,-(ownW+1.5f),4.f)<4.f || levelDepth(edge,course,ownW+1.5f,4.f)<4.f)continue;
            unsigned here=0;
            bool usable=false;
            for(const float in:{10.f,14.f,18.f,22.f,26.f}){
                if(usable || (!pin && here>=4))break;
                if(in+ownW+1.f>depth || edgeAt+in>recessMost)break; // 30 m counts from the lane
                for(const float on:{8.f,14.f}){
                    if(lead+extra+on>farthestLook)continue;
                    auto at=along(edge,course,in,on);
                    // A pin deeper inside is a destination, never permission to
                    // substitute a different space across the street.
                    if(interior){
                        if(std::hypot(at.x-pin->x,at.y-pin->y)>2.5f)continue;
                        at=*pin;
                    }
                    if(!tries)return found.valid;
                    --tries;++here;
                    if(!groundAt(at,z))continue;
                    at.z=z;
                    if(nearRefused(at) || (!pin && recentlyBlocked(at)) || !spaceFree(target,at) ||
                       recessProblem(target,mouth,at,course,Vehicle{},false))continue;
                    Spot area;
                    area.at=at;area.mapped=edge;area.mouth=mouth;area.course=course;area.ground=depth;area.left=in;
                    area.location=30.f;area.label=pin?"designated entrance":"recessed area";area.extra=extra;
                    area.strip=area.recess=true;
                    area.shortTurn=tight;
                    sprintf_s(area.how,"%s, entrance %.1f m right, level for %.0f m",area.label,edgeAt,depth);
                    assessLeft=1;
                    if(!assess(target,area) || area.score<scoreFair)continue;
                    if(!pin && !experienceFor(area))continue;
                    if(outranks(area,found))found=area;
                    if(!options)return true;
                    options->push_back(area);
                    if(++openings>=3)return true;
                    usable=true;break;
                }
            }
        }
        return found.valid;
    }
    // Store geometry and scores, never a cached "safe" result.
    Spot selectedSpot{};
    std::vector<Spot> alternatives;
    ULONGLONG nextSweep=0,lastSteer=0,blockedSince=0;
    float steerRight=0;
    bool directed=false,holdingPark=false;
    ULONGLONG nextHeld=0,nextDrift=0,nextEarly=0;unsigned heldBlocked=0;
    unsigned recoveries=0;
    const char* drivingNote="searching";
    std::string lastSkip;
    static Vector3 aim(const Spot& s){return s.recess?s.mouth:s.at;}
    bool experienceFor(Spot& s) const {
        const int memory=DriverAwareness::experience(generation,tickAt,aim(s),s.at,s.course,s.recess);
        if(memory<0)return false;
        s.familiar=memory>0;
        return true;
    }
    void recordApproach(bool success){
        if(!selectedSpot.valid || directed || pursuit || distance(selectedSpot.at,curb)>2.f)return;
        if(success && distance(position(vehicle),curb)>4.f)return;
        DriverAwareness::learned(generation,tickAt,aim(selectedSpot),curb,selectedSpot.course,recessed,success);
        char note[144];
        sprintf_s(note,"Pull-over / memory / %s / approach %.1f %.1f / stop %.1f %.1f",
            success?"settled":"stalled",aim(selectedSpot).x,aim(selectedSpot).y,curb.x,curb.y);
        fleetSample(note);
    }
    void retainOptions(const std::vector<Spot>& options,const Spot& pick){
        alternatives.clear();
        for(const auto& s:options){
            if(s.score<scoreFair || distance(s.at,pick.at)<refusedRadius ||
               (pick.recess && s.recess && distance(s.mouth,pick.mouth)<refusedRadius))continue;
            alternatives.push_back(s);
        }
        std::stable_sort(alternatives.begin(),alternatives.end(),[](const Spot& a,const Spot& b){return outranks(a,b);});
        if(alternatives.size()>6)alternatives.resize(6);
    }
    // Measure the actual line to the entry, not just a nominal lane point
    // 10 m behind the opening. Sample both wheel tracks and the body width.
    const char* drivePath(Vector3 from,Vector3 to,Vehicle skip) const {
        const float dx=to.x-from.x,dy=to.y-from.y,span=std::hypot(dx,dy);
        if(span<1.f)return nullptr;
        if(planned && !laneDriven())return pathProblem(from,to,skip,.25f);
        if(planned){
            // R19: until it leaves the lane, the way starts where the plan leaves it. Tested from the car, some
            // metres before that point, the line cut across a fence end the planned one passes.
            const auto merge=heldMerge(to);
            if(!parking && !entranceDrive && merge.y>plannedRun+1.f && distance(from,position(vehicle))<.5f){
                from=along(position(vehicle),heldChord(to),0,merge.y-plannedRun);from.z+=(to.z-from.z)*(merge.y-plannedRun)/merge.y;
                if(!groundAt(from,from.z))return noSupport;
            }
            return parkProblem(from,to,roadHeading,skip,selectedSpot.barrier?.1f:.25f);
        }
        float w=.95f,l=2.3f;bodyHalf(vehicle,w,l);
        if(!groundAt(from,from.z) || !groundAt(to,to.z))return noSupport;
        const int count=std::clamp(static_cast<int>(std::ceil(span/3.f)),2,16);
        for(float side:{-w,w}){
            float last=from.z;
            for(int i=0;i<=count;++i){
                const float t=float(i)/count;
                const Vector3 tire{from.x+t*dx+side*dy/span,from.y+t*dy-side*dx/span,from.z+t*(to.z-from.z),0};
                float z=0;
                if(!groundAt(tire,z) || std::abs(z-tire.z)>.85f || (i && std::abs(z-last)>.19f+slopeLimit*span/count))return noSupport;
                last=z;
            }
        }
        if(!sweptClear(from,to,w+.25f,solidFlags,vehicle,skip))return "obstacle across approach";
        return nullptr;
    }
    // ---- R18: plan the pull-in, then signal ----
    // R17 tested the way to a place only once the car was within 36 m. All seven places it dropped in the lane
    // had been picked 38 to 74 m out and failed that first test, a straight line from the car. Here a place
    // counts only together with a line to it that starts from a point in the driver's own lane.
    static inline char rayNote[120]{}; // what the last failed path met; empty when it was not a ray
    static float gateFor(float right,float speed,float run){
        return run>0.f?(std::max)(run,(run<3.f*right?2.2f:3.f)*right)+speed*.4f+1.f:approachGate(right,speed);
    }
    float gateFor(float right,float speed) const {return gateFor(right,speed,planned?plannedRun:0.f);}
    // As solidBetween(), and says what was met. An unread ray is asked once more, then counts as blocked.
    static bool rayBlocked(Vector3 from,Vector3 to,Vehicle target,Vehicle skip,float side){
        constexpr uint64_t cast=0x5CE1AA79C886F927ull,read=0xAEF704E212175383ull;
        if(!vh::runtime.exists(cast) || !vh::runtime.exists(read)){strcpy_s(rayNote," / no ray native");return true;}
        unsigned status=0;
        for(int attempt=0;attempt<2;++attempt){
            const auto handle=vh::invoke<int>(cast,from,to,solidFlags,target,7);
            alignas(16) uint64_t hit=0;
            alignas(16) Entity object{};
            alignas(16) Vector3 end{},normal{};
            status=handle?vh::invoke<unsigned>(read,handle,&hit,&end,&normal,&object,FALSE):0;
            if(status!=2)continue;
            if(!hit || (skip.valid() && object==skip))return false;
            uint64_t model=0;
            if(object.valid() && vh::runtime.exists(modelOf) && exists(object))model=vh::invoke<uint64_t>(modelOf,object);
            _snprintf_s(rayNote,_TRUNCATE," / hit %.1f %.1f %.1f, %.1f m along, side %+.1f, normal z %.2f, model %llX",
                end.x,end.y,end.z,std::hypot(end.x-from.x,end.y-from.y),side,normal.z,static_cast<unsigned long long>(model));
            return true;
        }
        _snprintf_s(rayNote,_TRUNCATE," / ray unread, status %u, side %+.1f",status,side);
        return true;
    }
    // The car's body along a straight line. The rays follow the measured ground in 8 m pieces: over one long
    // piece a rise the wheels would take reads as a wall 0.6 m up.
    const char* pathProblem(Vector3 from,Vector3 to,Vehicle skip,float spare) const {
        rayNote[0]=0;
        const float dx=to.x-from.x,dy=to.y-from.y,span=std::hypot(dx,dy);
        if(span<1.f)return nullptr;
        float w=.95f,l=2.3f;bodyHalf(vehicle,w,l);
        if(!groundAt(from,from.z) || !groundAt(to,to.z))return noSupport;
        const int count=std::clamp(static_cast<int>(std::ceil(span/3.f)),2,16);
        for(float side:{-w,w}){
            float last=from.z;
            for(int i=0;i<=count;++i){
                const float t=float(i)/count;
                const Vector3 tire{from.x+t*dx+side*dy/span,from.y+t*dy-side*dx/span,from.z+t*(to.z-from.z),0};
                float z=0;
                if(!groundAt(tire,z) || std::abs(z-tire.z)>.85f || (i && std::abs(z-last)>.19f+slopeLimit*span/count)){
                    _snprintf_s(rayNote,_TRUNCATE," / ground %.1f m along, side %+.1f",t*span,side);
                    return noSupport;
                }
                last=z;
            }
        }
        const float half=w+spare;
        const int pieces=std::clamp(static_cast<int>(std::ceil(span/8.f)),1,8);
        const int gaps=(std::max)(2,static_cast<int>(std::ceil(2.f*half/.35f)));
        Vector3 a=from;
        for(int piece=1;piece<=pieces;++piece){
            const float t=float(piece)/float(pieces);
            Vector3 b{from.x+t*dx,from.y+t*dy,from.z+t*(to.z-from.z),0};
            if(!groundAt(b,b.z))return noSupport;
            for(int i=0;i<=gaps;++i){
                const float side=half*(2.f*float(i)/float(gaps)-1.f);
                const float ox=side*dy/span,oy=-side*dx/span;
                if(rayBlocked({a.x+ox,a.y+oy,a.z+.6f,0},{b.x+ox,b.y+oy,b.z+.6f,0},vehicle,skip,side))return "obstacle across approach";
            }
            a=b;
        }
        return nullptr;
    }
    // R19: PARK turns in early and ends parallel to the road, so the way is checked in two pieces: across to a
    // point behind the place on its own line, then along that line. A straight line cut the corner behind it.
    const char* parkProblem(Vector3 from,Vector3 to,float course,Vehicle skip,float spare) const {
        const float c=std::cos(course),n=std::sin(course),dx=to.x-from.x,dy=to.y-from.y;
        const float side=std::abs(c*dx+n*dy),run=-n*dx+c*dy,tail=std::clamp(.2f*run,2.5f,4.f); // R20: as nine parks in the R19 test drove
        // Up to where the nose will stand: a thin post passes between the footprint's own three rays.
        float w=.95f,l=2.3f;bodyHalf(vehicle,w,l);
        const auto nose=along(to,course,0,l+.2f);
        if(side<.8f || run<2.f*tail){
            if(const char* met=pathProblem(from,to,skip,spare))return met;
            return pathProblem(to,nose,skip,(std::min)(spare,.15f));
        }
        const auto bend=along(to,course,0,-tail);
        if(const char* met=pathProblem(from,bend,skip,spare))return met;
        return pathProblem(bend,nose,skip,(std::min)(spare,.25f));
    }
    static constexpr float parkFarthest=40.f;
    // Find a line to the place: leave the lane at an easy angle if that is clear, else later, else as soon as
    // possible. nullptr: s.run is set. The lane itself is not swept: the driver is already in it.
    const char* planRun(Vehicle target,Spot& s,Vehicle skip) const {
        const auto goal=aim(s);
        const auto merge=mergeLocal(target,goal);
        const float right=(std::max)(merge.x,0.f),least=(std::max)(12.f,3.2f*right+2.f),
                    tight=(std::max)(12.f,slowMerge*right+2.f); // R19: last, taken slowly, see tightLine()
        const auto here=position(target);
        const char* why=nullptr;
        float tried=-1.f;
        s.run=0;
        // With room to spare first: the car does not follow the line to the centimetre.
        for(const float spare:{s.barrier?.1f:.5f,s.barrier?.1f:.25f})for(float run:{(std::max)(16.f,4.f*right+6.f),least,(std::max)(24.f,5.f*right+10.f),tight}){
            if(s.run>0.f)break;
            const bool now=run>=merge.y-2.f;
            if(now)run=merge.y;
            // The longest park seen to work started 38.8 m out. Further away the car waits in its lane.
            if(run>parkFarthest){if(!why)why="too far to start the park";continue;}
            if(std::abs(run-tried)<1.f)continue;
            tried=run;
            auto from=here;
            if(!now){
                from=laneAhead(target,merge.y-run);
                from.z=here.z+(goal.z-here.z)*(merge.y-run)/(std::max)(merge.y,1.f);
            }
            if(now && !turnFeasible(target,goal)){why=facingAway;continue;}
            if(const char* met=parkProblem(from,goal,s.course,skip,spare)){why=met;continue;}
            // The car may also cut across sooner than that line: both ways must be free.
            if(const char* met=pathProblem(from,goal,skip,.05f)){why=met;continue;}
            if(const char* met=recessOccupied(target,from,goal,s.course,skip,true,true)){why=met;continue;}
            s.run=(std::max)(run,1.f);
        }
        if(s.run<=0.f)return why?why:"no line to the place";
        if(s.recess)if(const char* met=pathProblem(s.mouth,s.at,skip,.25f)){s.run=0;return met;}
        rayNote[0]=problemDetail[0]=0;
        return nullptr;
    }
    // Places whose path was just found blocked: skipped by the survey for a while, not refused for good.
    struct Closed { Vector3 at{}; ULONGLONG until=0; };
    std::array<Closed,12> closed{};
    size_t closedNext=0;
    bool recentlyBlocked(Vector3 p) const {
        if(!planned)return false;
        for(const auto& c:closed)if(c.until>tickAt && std::hypot(p.x-c.at.x,p.y-c.at.y)<1.5f)return true;
        return false;
    }
    // The best option that has a clear line. A few lines a survey: the rest wait for the next one, 0.5 s on.
    void choosePlanned(Vehicle target,Spot& pick,std::vector<Spot>& options){
        const auto skip=GET_VEHICLE_PED_IS_USING(owner,FALSE);
        for(int left=3;pick.valid;--left){
            pick.run=0;
            const char* why=left>0?planRun(target,pick,skip):"checked at the next survey";
            if(!why){
                for(auto& option:options)if(distance(option.at,pick.at)<.1f)option.run=pick.run;
                return;
            }
            if(left>0){
                lastSkip=why;
                closed[closedNext++%closed.size()]={pick.at,tickAt+4000};
                char note[300];
                _snprintf_s(note,_TRUNCATE,"Pull-over / plan refused / %s / %s%s%s / %.1f m ahead, %.1f m right",
                    pick.label,why,problemDetail,rayNote,pick.ahead,pick.across);
                fleetSample(note);
            }
            const auto at=pick.at;
            options.erase(std::remove_if(options.begin(),options.end(),[&](const Spot& o){return distance(o.at,at)<.1f;}),options.end());
            pick={};
            if(left<=0)return;
            for(const auto& option:options)if(outranks(option,pick))pick=option;
        }
    }
    // The held place again, from where the car is now. True: a later line is clear and plannedRun is set to it.
    bool replan(){
        if(!planned || plannedRun<=0.f || !selectedSpot.valid)return false;
        char kept[sizeof(rayNote)];strcpy_s(kept,rayNote);
        Spot again=selectedSpot;again.run=0;
        const auto merge=mergeLocal(vehicle,aim(again));
        if(planRun(vehicle,again,GET_VEHICLE_PED_IS_USING(owner,FALSE)) || again.run>=merge.y-2.f ||
           again.run>=plannedRun-1.f){strcpy_s(rayNote,kept);return false;}
        plannedRun=selectedSpot.run=again.run;
        char note[220];
        _snprintf_s(note,_TRUNCATE,"Pull-over / plan / leave the lane later, %.0f m before the place%s",plannedRun,kept);
        fleetSample(note);rayNote[0]=0;
        return true;
    }
    // R19: a planned stop has one driving order in the lane and one, PARK, that leaves it. No straight drive between.
    bool laneDriven() const {return planned && plannedRun>0.f;}
    // R19: a car in its lane stays as far left of its place as it was when the place was chosen. The road course
    // that mergeLocal() reads turns up to 28 degrees with a side street near either end: 6 m read as 17.3 m, 9.5 m
    // as 16.1 m, and the place was dropped. The car's own heading is asked too, and the likelier answer is used.
    float heldRight=0;
    static Vector3 mergeOn(Vector3 from,float chord,Vector3 p){
        const float c=std::cos(chord),s=std::sin(chord),dx=p.x-from.x,dy=p.y-from.y;
        return {c*dx+s*dy,-s*dx+c*dy,p.z-from.z,0};
    }
    float heldChord(Vector3 goal) const {
        const float mapped=laneChord(vehicle,goal);
        if(!laneDriven() || parking || relocating)return mapped;
        const float own=GET_ENTITY_HEADING(vehicle),turn=std::remainder(roadHeading-own,6.283185307f);
        if(std::abs(turn)>.35f)return mapped;
        const auto at=position(vehicle);
        const float nose=own+.5f*turn;
        return std::abs(mergeOn(at,nose,goal).x-heldRight)<std::abs(mergeOn(at,mapped,goal).x-heldRight)?nose:mapped;
    }
    Vector3 heldMerge(Vector3 goal) const {
        return laneDriven() && !parking && !relocating?mergeOn(position(vehicle),heldChord(goal),goal):mergeLocal(vehicle,goal);
    }
    bool tightLine() const {return laneDriven() && plannedRun<3.f*heldMerge(recessed && !insideRecess?entrancePoint:curb).x;}
    // Keeping to the lane. Wandering picks its own way at a junction: two R17 drivers turned off with the place
    // straight ahead. With a place held, drive to a point in the same lane beyond it instead, as FFR's own
    // backup units do. Only where a road node there runs our way; otherwise wander as before.
    static constexpr float lanePast=25.f;
    void laneTask(Ped ped,Vehicle car){
        if(planned && hasShoulder && !relocating && !laneOff){
            const auto goal=recessed && !insideRecess?entrancePoint:curb;
            const float ahead=heldMerge(goal).y+lanePast;
            const auto here=position(car);
            const float line=heldChord(goal);
            auto to=std::abs(line-laneChord(car,goal))>.01f?along(here,line,0,ahead):laneAhead(car,ahead);
            to.z=here.z+(goal.z-here.z)*ahead/(std::max)(ahead-lanePast,1.f);
            Vector3 node{};float course=0,z=0;
            if(ahead>lanePast && groundAt(to,z) && PickupUnit::roadAt(to,node,course,12.f) && std::abs(node.z-z)<sameLevel &&
               std::abs(std::remainder(course-roadCourse(car,goal,1.f),3.14159265f))<=.6f){
                to.z=z;
                TASK_VEHICLE_DRIVE_TO_COORD(ped,car,to,cruise,0,GET_ENTITY_MODEL(car),driveFlags(),3.f,0.f);
                if(!laneGuided)fleetSample("Pull-over / lane / driving to a point beyond the place");
                laneGuided=true;return;
            }
        }
        if(planned && hasShoulder && laneGuided)fleetSample("Pull-over / lane / no usable point ahead, following traffic");
        laneGuided=false;
        TASK_VEHICLE_DRIVE_WANDER(ped,car,cruise,driveFlags(),FALSE);
    }
    bool laneGuided=false,laneOff=false;
    // R23. 786603 is the GTA V number. In this build's own flag table it holds DF_StopAtLights (0x80) and
    // DF_UseShortCutLinks (0x80000); ordinary traffic here is given 0x104083, without the shortcuts. In R20 and R22 play
    // two drivers on this order left their road by 74 and 95 degrees. R17's driver keeps the old number.
    int driveFlags() const {
        if(!planned)return 786603;
        return 0x400AB & ~(throughLights?0x80:0);
    }
    bool throughLights=false;
    Vector3 wentFrom{};
    // A car standing close ahead in our lane, or one crossing that reaches our line within 5 s.
    const char* junctionProblem(Vector3 at,float course){
        std::vector<Vehicle> cars;
        if(!readNearbyVehicles(driver,cars))return "vehicles not readable";
        const auto own=GET_VEHICLE_PED_IS_USING(owner,FALSE);
        const float c=std::cos(course),s=std::sin(course);
        float ownW=.95f,ownL=2.3f;bodyHalf(vehicle,ownW,ownL);
        for(const auto car:cars){
            if(car==vehicle || car==own || !exists(car))continue;
            const auto w=position(car);
            const float dx=w.x-at.x,dy=w.y-at.y,x=c*dx+s*dy,y=-s*dx+c*dy;
            if(std::abs(w.z-at.z)>4.f || y<0.f || y>45.f)continue;
            const float pace=GET_ENTITY_SPEED(car),turn=std::remainder(GET_ENTITY_HEADING(car)-course,6.283185307f);
            float halfW=.95f,halfL=2.3f;bodyHalf(car,halfW,halfL);
            if(pace<1.f){
                if(std::abs(x)<ownW+halfW && y<ownL+halfL+6.f){sprintf_s(problemDetail," / %.1f m ahead",y-ownL-halfL);return "a car stands ahead";}
                continue;
            }
            const float across=-std::sin(turn)*pace; // to our right
            if(std::abs(across)<1.5f)continue;
            const float reach=-x/across;
            if(std::abs(x)<ownW+halfL+1.f || (reach>0.f && reach<5.f)){
                sprintf_s(problemDetail," / %.1f m right, %.1f m ahead, %.1f m/s",x,y,pace);return "crossing traffic";
            }
        }
        return nullptr;
    }
    // Drivers stood still with the emergency lights on in R20 (2) and R22 (3 while searching). Giving the same order
    // again moved none of them: 8 orders. Their order also told them to wait at red signals, and they stood near
    // junctions. R23 waits for the crossing to be clear and gives the order without DF_StopAtLights, three times at most
    // per standstill. The game's own two readings are only logged; neither name is certain.
    bool standingForLights(Vector3 at,float speed,ULONGLONG now,bool officerAtWindow){
        constexpr uint64_t atLights=0xA6F8F9EADD35F464ull,blocked=0x684CDB00D4E6FA8Full;
        // Past that junction the driver waits at red signals again.
        if(throughLights && distance(at,wentFrom)>30.f && !crossStreet(GET_ENTITY_HEADING(vehicle),at)){
            throughLights=false;
            if(!parking && !haltIssued && !holdingPark && !relocating && !directed && !finalApproach && !entranceDrive && !yieldSince && !observeUntil)
                laneTask(driver,vehicle);
        }
        if(speed>=.5f || parking || haltIssued || holdingPark || relocating || directed || officerAtWindow || observeUntil ||
           yieldSince || IS_PED_ON_FOOT(owner) || !emergencyLights()){
            if(standingSince && nudges && speed>=.5f)fleetSample("Pull-over / standing with the lights on / moving again");
            standingSince=0;nudges=0;return false;
        }
        if(!standingSince){standingSince=now;nextNudge=0;return false;}
        if(now-standingSince<2500 || now<nextNudge || nudges>3)return false;
        nextNudge=now+1000;
        const float course=roadCourse(vehicle,at,.5f);
        const bool parallel=std::abs(std::remainder(GET_ENTITY_HEADING(vehicle)-course,6.283185307f))<=looseAngle;
        float gap=0;
        const char* why=yieldProblem(at);
        if(why && !barrierProblem(vehicle,at,course,gap))why=nullptr;
        char line[230];
        if(!why && parallel && !crossStreet(course,at)){
            sprintf_s(line,"Pull-over / standing with the lights on / in a sound place, staying");
            fleetSample(line);
            stopIndicating();hasShoulder=recessed=entranceDrive=insideRecess=finalApproach=false;plannedRun=0;
            haltIssued=true;curbHalt=false;deadline=haltDeadline(now);
            return false; // the halt below settles it
        }
        const int lights=vh::runtime.exists(atLights)?int(vh::invoke<bool>(atLights,vehicle)):-1;
        const int block=vh::runtime.exists(blocked)?int(vh::invoke<bool>(blocked,vehicle)):-1;
        problemDetail[0]=0;
        const char* wait=junctionProblem(at,GET_ENTITY_HEADING(vehicle));
        if(wait){
            _snprintf_s(line,_TRUNCATE,"Pull-over / standing with the lights on / waiting / %s%s / at lights %d, blocked %d, siren %d",wait,problemDetail,lights,block,sirenHeard());
            stopLine(line+12,at);
            return false;
        }
        if(++nudges>3){fleetSample("Pull-over / standing with the lights on / still not moving after 3 orders");return false;}
        nextNudge=now+4000;throughLights=true;wentFrom=at;
        _snprintf_s(line,_TRUNCATE,"Pull-over / standing with the lights on / go %u of 3, crossing clear / at lights %d, blocked %d, siren %d / %s",nudges,lights,block,sirenHeard(),why?why:"angled");
        fleetSample(line);
        cruise=(std::max)(cruise,5.f);
        laneTask(driver,vehicle);
        return false;
    }
    // A queue or a red light is not a failed approach. Time stands still for the held place while the car
    // stands in its lane; the command's own limit does not.
    void waitInTraffic(float speed,ULONGLONG since,ULONGLONG now,bool officerAtWindow){
        if(!hasShoulder && !toldLooking && !officerAtWindow && sinceRequest()>=15000){
            toldLooking=true;
            report(L"The driver is still looking for a safe place. Follow them, or mark one with a pin.");
        }
        if(!hasShoulder || steering() || holdingPark || relocating || speed>=1.f || now>=searchBy())return;
        placeSince+=since;deadline+=since;lastProgress=now;crawlSince=0;
    }
    // A saved place can be occupied or too late for the driver to reach by
    // the next tick. Validate against the current car, road and traffic.
    bool usableAlternative(Spot& s,float speed,Vehicle skip){
        if(nearRefused(s.at) || nearRefused(aim(s)) || !experienceFor(s))return false;
        const auto local=mergeLocal(vehicle,aim(s));
        if(!mergeOk(local,mergeSlope(vehicle)) || local.y<stoppingLead(speed)-.5f || local.y>farthestLook ||
           GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(vehicle,aim(s)).y<5.f)return false;
        s.ahead=local.y;s.across=mergeLocal(vehicle,s.at).x;
        if(!spaceFree(vehicle,s.at) || entryBlocked(vehicle,aim(s),s.course,skip,11.f) ||
           approachConflict(vehicle,aim(s),s.course,speed,skip,true))return false;
        if(s.recess){
            if(recessProblem(vehicle,s.mouth,s.at,s.course,skip,false))return false;
        }else{
            if(s.strip?stripProblem(vehicle,s.at,skip,s.left):s.snug?snugProblem(vehicle,s.at):rejection(vehicle,s.at))return false;
            if(standProblem(vehicle,s.at,s.strip || s.snug,s.strip?s.left:0.f))return false;
        }
        if(planned){
            if(planRun(vehicle,s,skip))return false;
        }else if(local.y<approachGate(local.x,speed) &&
           (!turnFeasible(vehicle,aim(s)) || drivePath(position(vehicle),aim(s),skip)))return false;
        assessLeft=1;
        return assess(vehicle,s,false) && s.score>=scoreFair;
    }
    // A rejected destination does not start a fresh command. Reuse the
    // best still-reachable alternate before the search clock can expire.
    bool redirect(Vector3 at,ULONGLONG now){
        if(directed || insideRecess || relocating || recoveries>=(planned?planSwitches:2u) || !restartBudget(at) ||
           now+3000>=(planned?searchBy():requestedAt+settleLimit) || !sameDriver() || IS_PED_ON_FOOT(owner))return false;
        const auto skip=GET_VEHICLE_PED_IS_USING(owner,FALSE);
        const float speed=GET_ENTITY_SPEED(vehicle);
        if(!std::isfinite(speed) || speed<0.f)return false;
        Spot best;
        for(auto& s:alternatives){
            if(!usableAlternative(s,speed,skip))continue;
            if(outranks(s,best))best=s;
        }
        if(best.valid){
            adopt(vehicle,best,static_cast<unsigned>(alternatives.size()));
            curb=best.at;
            alternatives.erase(std::remove_if(alternatives.begin(),alternatives.end(),[&](const Spot& s){
                return distance(s.at,curb)<refusedRadius || nearRefused(aim(s));
            }),alternatives.end());
        }else{
            nextRecess=0;
            if(!shoulder(vehicle,stoppingLead(speed),curb))return false;
        }
        ++recoveries;hasShoulder=true;lastProgress=now;correctedCurb=false;
        nearestShoulder=10000.f;stationarySince=crawlSince=0;
        if(planned)deadline=settleBy();
        else deadline=(std::max)(deadline,(std::min)(now+8000,requestedAt+settleLimit));
        cruise=std::clamp(speed,5.f,30.f);paceAt=now;
        stopLine(best.valid?"switch to checked alternate":"switch after fresh survey",at);
        approachCurb(driver,vehicle);grantApproach(at,speed,now);
        return true;
    }
    void beginSteering(Vector3 goal){
        lastSteer=tickAt;steerRight=mergeLocal(vehicle,goal).x;
        drivingNote="merging";
    }
    void clearPathHalt(){
        if(holdingPark && exists(vehicle) && vh::runtime.exists(stopHalt))vh::invoke<void>(stopHalt,vehicle);
        holdingPark=false;blockedSince=0;
    }
    // A moving road user can clear the route. Brake once, then resume the
    // interrupted task once, without declaring a parked stop or firing hazards.
    bool yieldOnPath(const char* blocked,Vector3 at,float speed,ULONGLONG now){
        if(!blocked && !holdingPark)return false;
        if(blocked){
            if(!holdingPark){
                holdingPark=true;blockedSince=now;drivingNote="waiting for path";
                char what[180];_snprintf_s(what,_TRUNCATE,"obstacle on active path / yielding / %s%s",blocked,problemDetail);
                stopLine(what,at);
                BRING_VEHICLE_TO_HALT(vehicle,std::clamp(speed*1.8f,2.f,35.f),4000,FALSE,FALSE);
            }
            if(now-blockedSince>=3000)rejectStop("path stayed occupied",at,now);
            return true;
        }
        clearPathHalt();lastProgress=now;crawlSince=0;
        if(parking){
            drivingNote="parking";
            vh::invoke<void>(park,driver,vehicle,curb,roadHeading,1,parkAngle,TRUE);
        }else{
            const bool entering=recessed && !insideRecess;
            const auto goal=entering?entrancePoint:curb;
            const auto gap=mergeLocal(vehicle,goal);
            if(gap.y<=0.f || (!shortTurn && ((gap.x>1.6f && gap.y<2.f*gap.x) || !turnFeasible(vehicle,goal)))){
                rejectStop("path cleared too late",at,now);return true;
            }
            beginSteering(goal);
            if(entering && laneDriven())vh::invoke<void>(park,driver,vehicle,goal,roadHeading,1,parkAngle,TRUE);
            else if(laneDriven())laneTask(driver,vehicle);
            else TASK_VEHICLE_DRIVE_TO_COORD(driver,vehicle,goal,cruise,0,GET_ENTITY_MODEL(vehicle),
                1|2|4|8|16|32|16777216,1.2f,0.f);
        }
        indicateRight(true);stopLine("path clear / resumed",at);return true;
    }
    // A stationary, aligned car can already be safely off the road a car
    // length short. Validate its REAL footprint before accepting that position.
    bool safeShortStop(Vector3 at,float speed,Vehicle skip){
        if(directed || recessed || !parking || speed>stoppedSpeed || !onStrip ||
           misalignment()>looseAngle || distance(at,curb)>10.f)return false;
        const float left=stripLeft+std::cos(roadHeading)*(at.x-curb.x)+std::sin(roadHeading)*(at.y-curb.y);
        float w=.95f,l=2.3f,slope=-1;bodyHalf(vehicle,w,l);
        if(left<w+.4f || bodyOnRoad(vehicle,at,roadHeading) || stripProblem(vehicle,at,skip,left) ||
           slopeProblem(at,roadHeading,w,l,slope) || slope<0.f || !spaceFree(vehicle,at) ||
           !corridorClear(at,roadHeading,w,l) || standProblem(vehicle,at,true,left) ||
           standingRoom(at,roadHeading,1.f,w)<=0 || arrivalProblem(at))return false;
        curb=at;stripLeft=left;drivingNote="safe early stop";
        stopLine("short of target / actual roadside footprint verified",at);
        return true;
    }

    // R19: a car that is already off the road, beside the place it was sent to, has pulled over. R18 sent a
    // Shifter back into traffic from inside a car park, 0.5 m left and 4.7 m short of its point, and then found
    // nothing else. nullptr when `rest`, on the car's own heading, is a sound stop as it is: clear of the road,
    // level, nothing ahead of it, away from junctions, and room to stand at the driver's door.
    bool staying=false;
    const char* stayProblem(Vector3 rest) const {
        problemDetail[0]=0;
        const float heading=GET_ENTITY_HEADING(vehicle),c=std::cos(roadHeading),s=std::sin(roadHeading);
        const float right=c*(curb.x-rest.x)+s*(curb.y-rest.y),on=-s*(curb.x-rest.x)+c*(curb.y-rest.y);
        const bool inside=recessed && insideRecess;
        // The road graph can end inside a real lane, so no further left than a stop there would be accepted.
        if(right>(inside?3.f:lateralFit) || right<-2.5f || on>12.f || on<-3.f)return "not at the place";
        if(!inside && misalignment()>=alignLimit())return "angled";
        float w=.95f,l=2.3f,slope=-1.f,z=0;bodyHalf(vehicle,w,l);
        if(!groundAt(rest,z))return noSupport;
        if(bodyOnRoad(vehicle,rest,heading))return "body in the lane";
        if(const char* why=slopeProblem(rest,heading,w,l,slope))return why;
        if(const char* why=crossingProblem(rest,l))return why;
        if(standingRoom(rest,heading,-1.f,w)!=1)return noWalkUp;
        if(!spaceFree(vehicle,rest))return "occupied";
        // R20: a van clear inside a car park, 1.9 m short, was sent out again over something .3 m past its nose.
        auto from=position(vehicle),to=along(rest,heading,0,l+(inside?.05f:.3f));
        if(!groundAt(from,from.z) || !groundAt(to,to.z) || !sweptClear(from,to,w+(inside?-.1f:.05f),solidFlags,vehicle,Vehicle{}))
            return "obstruction ahead";
        if(inside)return recessArrival(rest);
        if(staying)return nullptr; // the road around it was checked when it was accepted; the car has not moved on
        const float left=onStrip?stripLeft-right:0.f;
        if(onStrip && left<w+.2f)return "body in the lane";
        return stopProblem(along(rest,roadHeading,onStrip?-left:right,0),roadHeading,false);
    }
    // R20: the shoulder of a bridge or a walled road. R19 followed a Chavos for 45 s and 350 m along a bridge with
    // a clear shoulder: beside a barrier there is no room to walk up on the right, so nothing was ever offered.
    // Only when nothing else has been found. The right side stands .5 m from the barrier; the left may stand over
    // the road graph's edge by `intrudes` at most, and the officer walks up on the driver's side.
    static constexpr float barrierGap=.5f,intrudes=.8f;
    static constexpr ULONGLONG barrierAfter=6000;
    // Metres right of `p` to a continuous barrier along the whole body and 3 m each way; -1 without one.
    static float barrierRight(Vector3 p,float course,float ownL){
        float nearest=1e6f,farthest=0;
        for(float on:{-ownL-3.f,-ownL,0.f,ownL,ownL+3.f}){
            float at=1e6f;
            auto from=along(p,course,0,on);
            if(!groundAt(from,from.z))return -1.f;
            for(float high:{.35f,.6f}){
                auto to=along(from,course,7.f,0),low=from;to.z=low.z=from.z+high;
                Vector3 hit{},normal{};
                if(PriorityScene::shopRay(low,to,hit,normal) && std::abs(normal.z)<.6f)
                    at=(std::min)(at,std::hypot(hit.x-from.x,hit.y-from.y));
            }
            if(at>100.f)return -1.f;
            nearest=(std::min)(nearest,at);farthest=(std::max)(farthest,at);
        }
        return farthest-nearest<=.6f?nearest:-1.f;
    }
    // nullptr when a car standing at `at` along `course` is on such a shoulder. gap: from its centre to the barrier.
    const char* barrierProblem(Vehicle target,Vector3 at,float course,float& gap) const {
        constexpr uint64_t onRoad=0x03AC94F6EDA40B54ull;
        problemDetail[0]=0;
        float w=.95f,l=2.3f,slope=-1.f;bodyHalf(target,w,l);
        gap=barrierRight(at,course,l);
        if(gap<0.f)return "no barrier along it";
        if(gap<w+.12f || gap>w+1.f){sprintf_s(problemDetail," / %.2f m from the barrier",gap);return "not beside the barrier";}
        if(const char* why=slopeProblem(at,course,w,l,slope))return why;
        // How far the left side stands over the graph's edge. No graph under the body: clear of it.
        float over=0;
        if(vh::runtime.exists(onRoad))for(float on:{-l,l})for(float in=0;in<=2.f*w;in+=.2f)
            if(vh::invoke<bool>(onRoad,along(at,course,-w+in,on),Entity{}))over=(std::max)(over,in+.1f);
        if(over>intrudes){sprintf_s(problemDetail," / %.1f m over the lane",over);return "shoulder too narrow";}
        for(float on:{-10.f,0.f,10.f})if(crossStreet(course,along(at,course,0,on)))return "cross-street node";
        return crossingProblem(at,l);
    }
    // The first such place ahead, or none.
    bool barrierPlace(Vehicle target,float lead,Spot& found){
        float w=.95f,l=2.3f;bodyHalf(target,w,l);
        const auto skip=GET_VEHICLE_PED_IS_USING(owner,FALSE);
        for(float extra=0;extra<=30.f;extra+=6.f){
            auto lane=laneAhead(target,lead+extra);
            const float course=roadCourse(target,lane,.5f);
            if(!groundAt(lane,lane.z))continue;
            const float wall=barrierRight(lane,course,l);
            if(wall<0.f)continue;
            const float right=wall-w-barrierGap;
            if(right<-.3f || right>5.f)continue; // already along it, up to a lane and a shoulder over
            auto at=along(lane,course,right,0);
            if(!groundAt(at,at.z) || nearRefused(at) || recentlyBlocked(at) || !spaceFree(target,at))continue;
            float gap=0;
            const char* why=barrierProblem(target,at,course,gap);
            if(!why)why=sceneProblem(target,at,course,w,l);
            if(!why)why=entryBlocked(target,at,course,skip);
            if(why){logRejection(target,at,why);continue;}
            found=Spot{};
            found.at=found.mapped=at;found.course=course;found.ground=wall;found.extra=extra;
            found.barrier=found.valid=true;found.label="barrier shoulder";found.location=12.f;
            found.ahead=mergeLocal(target,at).y;found.across=right;found.score=scoreFair;
            sprintf_s(found.how,"shoulder along a barrier %.1f m right",wall);
            return true;
        }
        return false;
    }
    // Instead of leaving: called with the reason the place would be given up for.
    bool stayHere(const char* why,Vector3 at,float speed){
        if(!planned || staying || directed || relocating || !hasShoulder || !(parking || haltIssued) || speed>5.f ||
           (recessed && !insideRecess))return false;
        const auto rest=along(at,GET_ENTITY_HEADING(vehicle),0,speed*speed/6.f);
        char kept[sizeof(problemDetail)];strcpy_s(kept,problemDetail);
        if(const char* no=stayProblem(rest)){
            char note[200];_snprintf_s(note,_TRUNCATE,"Pull-over / can't stay here / %s%s",no,problemDetail);
            fleetSample(note);strcpy_s(problemDetail,kept);return false;
        }
        clearPathHalt();
        staying=endHere=true;curb=rest;roadHeading=GET_ENTITY_HEADING(vehicle);
        nearestShoulder=10000.f;lastProgress=tickAt;crawlSince=0;pathMisses=0;drivingNote="stopping here";
        deadline=(std::max)(deadline,tickAt+8000);
        char what[180];_snprintf_s(what,_TRUNCATE,"off the road already, stopping here / %s%s",why,kept);
        stopLine(what,at);
        return true;
    }

    bool monitorRoute(Vector3 at,float speed,ULONGLONG now){
        if(staying)return false;
        const bool entering=recessed && !insideRecess;
        const auto goal=entering?entrancePoint:curb;
        const auto gap=heldMerge(goal);
        const float range=distance(at,goal);
        // R17: a held place is kept until it is unsafe, missed, stalled or the officer asks. R16 swapped
        // a good one for an earlier one, which then failed with no time left.
        // R20: a parked car beside the way in shows up only once it is listed, some 60 m off. Two R19 drivers slowed
        // for it and waited 3 s before taking the next place, which was just as good. Seen twice: go on to that one.
        if(laneDriven() && !parking && !relocating && now>=nextDrift){
            nextDrift=now+1000;
            if(std::abs(gap.x-heldRight)>1.2f){
                char line[150];sprintf_s(line,"Pull-over / drifting in the lane / place %.1f m right, chosen at %.1f m / lights %d, siren %d",gap.x,heldRight,int(emergencyLights()),sirenHeard());
                fleetSample(line);
            }
        }
        // R22: with the emergency lights on, out of the lane as soon as the park can start and its way is clear.
        if(laneDriven() && !parking && !finalApproach && !relocating && !entranceDrive && now>=nextEarly && signalReady() &&
           gap.y>plannedRun+2.f && gap.y<=parkFarthest-1.f && gap.y>=slowMerge*gap.x && emergencyLights()){
            nextEarly=now+500;
            const auto skip=GET_VEHICLE_PED_IS_USING(owner,FALSE);
            char kept[sizeof(rayNote)];strcpy_s(kept,rayNote);
            if(turnFeasible(vehicle,goal) && !parkProblem(at,goal,roadHeading,skip,selectedSpot.barrier?.1f:.25f) &&
               !pathProblem(at,goal,skip,.05f) && !recessOccupied(vehicle,at,goal,roadHeading,skip,true,true)){
                plannedRun=selectedSpot.run=gap.y;
                char line[110];sprintf_s(line,"Pull-over / plan / lights on, leaving the lane now, %.0f m before the place",gap.y);
                fleetSample(line);
            }
            strcpy_s(rayNote,kept);
        }
        if(planned && !finalApproach && !directed && !relocating && !entering && now>=nextHeld){
            nextHeld=now+500;
            if(entryBlocked(vehicle,goal,roadHeading,GET_VEHICLE_PED_IS_USING(owner,FALSE),heldReach()) && parkedBlock){
                if(++heldBlocked>=2){heldBlocked=0;rejectStop("parked vehicle beside the way in",at,now,problemDetail);return true;}
            }else heldBlocked=0;
        }
        if(!finalApproach || yieldSince)return false;
        if(laneHold){
            if(now>=nextSweep && !entering){
                nextSweep=now+500;
                if(const auto why=drivePath(at,goal,GET_VEHICLE_PED_IS_USING(owner,FALSE))){
                    // R18: another line to the same place, further on, before the place itself is dropped.
                    if(planned && replan()){laneHold=finalApproach=false;return false;}
                    rejectStop(why,at,now,rayNote);return true;
                }
            }
            return false;
        }
        if(now<nextSweep)return holdingPark;
        nextSweep=now+250;
        const auto skip=GET_VEHICLE_PED_IS_USING(owner,FALSE);
        const char* why=nullptr;
        problemDetail[0]=0;
        if(entering)why=recessProblem(vehicle,entrancePoint,curb,roadHeading,skip,true,false);
        if(!why && range>3.f)why=planned && parking?parkProblem(at,goal,roadHeading,skip,.05f):drivePath(at,goal,skip);
        if(!why && entering)why=drivePath(entrancePoint,curb,skip);
        float w=.95f,l=2.3f;bodyHalf(vehicle,w,l);
        if(!why)why=sceneProblem(vehicle,curb,roadHeading,w,l);
        if(!why)pathMisses=0;
        else if(planned && !entering){
            // R18: a Rebel 4.6 m from its point at 6 mph was sent back into traffic by one reading. Two in a
            // row are needed, and a car already clear of the road stops where it is if that is a sound stop.
            if(++pathMisses<2){nextSweep=now+250;return holdingPark;}
            char what[200];_snprintf_s(what,_TRUNCATE,"%s%s",problemDetail,rayNote);
            const float roll=speed*speed/6.f;
            if(parking && range<=10.f && safeShortStop(along(at,GET_ENTITY_HEADING(vehicle),0,roll),0.f,skip)){
                pathMisses=0;endHere=true;return false;
            }
            rejectStop(why,at,now,what);return true;
        }
        if(why){rejectStop(why,at,now,planned?rayNote:problemDetail);return true;}
        // The place itself first: laneFlow() is only for the way there, and nothing is left out inside.
        const char* blocked=entering?recessOccupied(vehicle,entrancePoint,curb,roadHeading,skip):nullptr;
        if(!blocked)blocked=insideRecess?recessOccupied(vehicle,at,goal,roadHeading,skip):
                            approachConflict(vehicle,goal,roadHeading,speed,skip,gap.x>1.6f);
        if(yieldOnPath(blocked,at,speed,now))return true;
        nextSweep=now+500;
        drivingNote=parking?"parking":entering?"turning in":"merging";
        if(lastSteer && !parking && !shortTurn && !laneDriven() && gap.x>2.5f && speed>1.f){
            if(gap.x+.5f<steerRight){steerRight=gap.x;lastSteer=now;}
            else if(now-lastSteer>=1500 && gap.y<2.1f*gap.x){
                recordApproach(false);rejectStop("no lateral progress before turn",at,now);return true;
            }
        }
        return false;
    }
    void approachEntrance(Ped ped,Vehicle car){
        finalApproach=entranceDrive=insideRecess=laneHold=false;yieldSince=0;parkHeld=false;
        roadHeading=recessCourse;
        if(shortTurn){
            cruise=3.5f;
            entranceDrive=finalApproach=true;
            TASK_VEHICLE_DRIVE_TO_COORD(ped,car,entrancePoint,cruise,0,GET_ENTITY_MODEL(car),
                1|2|4|8|16|32|16777216,1.2f,0.f);
            beginSteering(entrancePoint);
            stopLine("short turn from rest to checked entrance",position(car));
            return;
        }
        laneTask(ped,car);
        stopLine("in lane toward the entrance",position(car));
    }
    // One check of the way to the entrance. Ends with the park inside, or gives the place up.
    void recessLeg(Ped me,Vector3 at,float speed,ULONGLONG now){
        const auto officerCar=GET_VEHICLE_PED_IS_USING(me,FALSE);
        const auto off=GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(vehicle,entrancePoint);
        const float range=distance(at,entrancePoint);
        if(range+1.f<nearestShoulder){nearestShoulder=range;lastProgress=now;}
        const float goal=std::clamp(std::sqrt(16.f+5.6f*(std::max)(0.f,range-6.f)),(std::min)(4.f,cruise),cruise);
        easeCruise((std::min)(goal,4.f+.14f*range),now);
        // The entrance is refused along with the place, or another place behind it could be chosen next.
        auto drop=[&](const char* why,const char* detail){refuseSpot(entrancePoint);rejectStop(why,at,now,detail);};
        if(entranceDrive && (range<=4.5f || (std::abs(off.y)<2.f && std::abs(off.x)<3.f))){
            const char* why=vh::runtime.exists(park)?recessProblem(vehicle,entrancePoint,curb,roadHeading,officerCar,true):"no park task";
            float w=.95f,l=2.3f;bodyHalf(vehicle,w,l);
            if(!why)why=crossingProblem(entrancePoint,l);
            if(!why)why=sceneProblem(vehicle,curb,roadHeading,w,l);
            if(why){drop(why,problemDetail);return;}
            insideRecess=finalApproach=parking=true;
            enteredAt=now;
            deadline=finishLimit();
            char timing[100];
            sprintf_s(timing,"Pull-over / entrance clear / %.1f s left to finish parking",float(deadline-now)/1000.f);
            fleetSample(timing);
            nearestShoulder=10000.f;lastProgress=now;crawlSince=0;
            vh::invoke<void>(park,driver,vehicle,curb,roadHeading,1,parkAngle,TRUE);
            indicateRight(true);
            stopLine("entrance reached, park issued inside",at);
            return;
        }
        if(entranceDrive && speed<.5f && now-lastProgress>=3500){
            const int mission=vh::runtime.exists(FlightDrive::missionType)?vh::invoke<int>(FlightDrive::missionType,vehicle):-1;
            char detail[80];sprintf_s(detail," / %.1f m short / mission %d",range,mission);
            recordApproach(false);drop("stalled before entrance",detail);return;
        }
        if(off.y< -2.f || range>nearestShoulder+4.f || now-lastProgress>=6500){
            drop(planned && off.y>= -2.f && range<=nearestShoulder+4.f?"no progress to the entrance":"entrance missed","");return;
        }
        const auto merge=heldMerge(entrancePoint);
        if(entranceDrive || !signalReady() || range>=gateFor(merge.x,speed))return;
        if(const auto why=drivePath(at,entrancePoint,officerCar)){
            if(planned && replan())return; // the same entrance on a later line
            drop(why,planned?rayNote:"");return;
        }
        if(merge.y<2.f*merge.x){drop("entrance too close to turn in","");return;}
        // Someone in the way, or not facing it yet: stay in the lane, slowing, and ask again on the next check.
        if(const auto why=turnBlocked(vehicle,entrancePoint,roadHeading,4.f)){gateNote(why,problemDetail);return;}
        gateNote("way in clear","");
        if(const auto why=recessProblem(vehicle,entrancePoint,curb,roadHeading,officerCar,false)){
            drop(why,problemDetail);return;
        }
        if(laneDriven() && range>(std::max)(12.f,plannedRun+2.f))return; // clear so far; the turn itself is not due
        entranceDrive=finalApproach=true;
        // R19: PARK is what moves a car over (see laneDriven()). A second one goes on inside from the entrance.
        const bool turnIn=laneDriven() && vh::runtime.exists(park);
        if(turnIn)vh::invoke<void>(park,driver,vehicle,entrancePoint,roadHeading,1,parkAngle,TRUE);
        else TASK_VEHICLE_DRIVE_TO_COORD(driver,vehicle,entrancePoint,cruise,0,GET_ENTITY_MODEL(vehicle),
            1|2|4|8|16|32|16777216,1.2f,0.f);
        indicateRight(true);
        beginSteering(entrancePoint);
        stopLine(turnIn?"park at the entrance issued":"drive to the entrance issued",at);
    }

    // ---- Corrective parks ----
    // A car 1 m short and 1.4 m left cannot reach the same point forwards. The corrective park may aim up to
    // 4 m from the car along the same edge, only onto a place that passes the choice's own checks.
    void advanceForCorrection(Vector3 at,Vehicle skip){
        if(recessed)return;
        const float c=std::cos(roadHeading),s=std::sin(roadHeading),dx=curb.x-at.x,dy=curb.y-at.y;
        const float right=c*dx+s*dy,on=-s*dx+c*dy;
        if(right<=.6f || right>=3.f || on>=2.5f*right)return;
        const float most=std::sqrt((std::max)(0.f,3.9f*3.9f-right*right));
        const float further=(std::min)(2.5f*right,most)-on;
        if(further<.5f)return;
        const auto p=along(curb,roadHeading,0,further);
        char kept[sizeof(problemDetail)];strcpy_s(kept,problemDetail);
        float ownW=.95f,ownL=2.3f;bodyHalf(vehicle,ownW,ownL);
        const bool usable=spaceFree(vehicle,p) && !entryBlocked(vehicle,p,roadHeading,skip,heldReach()) &&
            corridorClear(p,roadHeading,ownW,ownL) && !standProblem(vehicle,p,onStrip || snug,onStrip?stripLeft:0.f);
        strcpy_s(problemDetail,kept);
        if(!usable)return;
        curb=p;
        char note[96];
        sprintf_s(note,"Pull-over / correction moved %.1f m on / %.1f m right to make",further,right);
        fleetSample(note);
    }

    // ---- "Find a new spot" ----
    // Lane line used by a survey for a car already at the edge: metres from the car, left negative.
    static inline float laneShift=0.f;
    struct LaneShift {
        explicit LaneShift(float right){laneShift=right;}
        ~LaneShift(){laneShift=0.f;}
        LaneShift(const LaneShift&)=delete;
        LaneShift& operator=(const LaneShift&)=delete;
    };
    static float laneFromEdge(Vehicle car){
        constexpr uint64_t onRoad=0x03AC94F6EDA40B54ull;
        if(!vh::runtime.exists(onRoad))return -3.5f;
        const auto at=position(car);
        const float course=roadCourse(car,at,1.f);
        for(int i=6;i>=-60;--i)if(vh::invoke<bool>(onRoad,along(at,course,.5f*i,0),Entity{}))
            return (std::min)(.5f*i-3.5f,0.f);
        return -3.5f;
    }
    static constexpr float directRun=40.f; // approachGate() for a car in line, plus a margin
    // A place close ahead is driven to straight along the edge, not by way of the lane: nothing solid and
    // no standing vehicle on that line, over the body's width plus 0.3 m a side.
    bool straightRunClear(Vector3 to,Vehicle skip) const {
        const auto at=position(vehicle);
        const float dx=to.x-at.x,dy=to.y-at.y,metres=std::hypot(dx,dy);
        if(metres<1.f)return false;
        float ownW=.95f,ownL=2.3f;bodyHalf(vehicle,ownW,ownL);
        const float ux=dx/metres,uy=dy/metres,wide=ownW+.3f;
        Vector3 hit{},normal{};
        for(float side:{-wide,0.f,wide}){
            const Vector3 a{at.x+side*uy,at.y-side*ux,at.z+.7f,0},b{to.x+side*uy,to.y-side*ux,to.z+.7f,0};
            if(PriorityScene::shopRay(a,b,hit,normal))return false;
        }
        std::vector<Vehicle> cars;readNearbyVehicles(driver,cars);
        for(const auto car:cars){
            if(car==vehicle || car==skip || !exists(car) || GET_ENTITY_SPEED(car)>=1.f)continue;
            const auto p=position(car);
            const float px=p.x-at.x,py=p.y-at.y,on=px*ux+py*uy;
            if(std::abs(p.z-at.z)<3.f && on>0.f && on<metres+ownL && std::abs(px*uy-py*ux)<wide+.95f)return false;
        }
        return true;
    }
    // A place further on is reached by way of the lane: the first 14 m out to it, at 1 in 3 or shallower.
    // straightRunClear() only covered places within directRun.
    bool pullAwayClear(Vehicle skip) const {
        constexpr float run=14.f;
        const auto at=position(vehicle);
        auto to=along(at,roadCourse(vehicle,at,1.f),(std::max)(laneFromEdge(vehicle),-run/3.f),run);
        float here=0,there=0;
        if(groundAt(at,here) && groundAt(to,there))to.z+=there-here;
        return straightRunClear(to,skip);
    }
    // Asked again on every check until the parked car is released. nullptr when it may go.
    const char* departureProblem(Vehicle skip) const {
        if(recessed)if(const char* why=recessProblem(vehicle,entrancePoint,curb,recessCourse,skip,false))return why;
        float w=.95f,l=2.3f;bodyHalf(vehicle,w,l);
        if(const auto why=sceneProblem(vehicle,curb,roadHeading,w,l))return why;
        if(recessed && shortTurn){
            if(const auto why=crossingProblem(entrancePoint,l))return why;
            return shortEntry(vehicle,entrancePoint,w)?nullptr:"turn to the entrance blocked";
        }
        if(!recessed && distance(position(vehicle),curb)<directRun)
            return straightRunClear(curb,skip)?nullptr:"no clear run to the new place";
        return pullAwayClear(skip)?nullptr:"obstruction ahead of the parked car";
    }
    bool planningMove=false,relocating=false,announced=false;
    unsigned planStage=0;
    ULONGLONG planSince=0,nextRelocate=0;
    struct HeldPoint {
        Vector3 at{},mouth{};
        float heading=0,left=0,course=0;
        bool has=false,strip=false,moved=false,recess=false,inside=false;
    } priorPoint;
    static bool drivingOwnCar(Ped me,Vehicle stopped){
        const auto cruiser=GET_VEHICLE_PED_IS_USING(me,FALSE);
        return exists(cruiser) && cruiser!=stopped && !IS_PED_ON_FOOT(me) && GET_PED_IN_VEHICLE_SEAT(cruiser,-1)==me;
    }
    // Everything except the debounce. Takes no lock, so a menu may ask from the script fiber at any time.
    // Conversations, window ID checks and searches all need the officer on foot.
    bool mayRelocate(Ped me) const {
        return driver.valid() && !pursuit && !leftVehicle && owner==me && exists(me) && !IS_PED_DEAD_OR_DYING(me,FALSE) &&
            vh::runtime.exists(park) && drivingOwnCar(me,vehicle) && sameDriver() && closeTo(me,vehicle,160.f) &&
            !driverOrderedOut && orderedOut.empty() && waitingOutside.empty() && stage==Custody::None &&
            !underOrder(driver) && driver!=pickupPassenger && !hasCustodyRestraint(driver) &&
            !IS_PED_DEAD_OR_DYING(driver,FALSE) && !IS_ENTITY_DEAD(vehicle) &&
            !IS_ENTITY_A_MISSION_ENTITY(driver) && !IS_ENTITY_A_MISSION_ENTITY(vehicle) && vehicle!=reservedTransportCar();
    }
    bool canFindNewSpot(Ped me) const {
        // Let the officer intervene during the last-resort search. Only a new
        // explicit command may start another budget, never an automatic retry.
        const bool fallback=!relocating && sinceRequest()>=lastResortAfter && sinceRequest()<(planned?planLimit:searchLimit);
        return !planningMove && !observeUntil && (parked || haltIssued || hasShoulder || fallback) &&
            stopClock()>=nextRelocate && mayRelocate(me);
    }
    std::wstring relocationRefusal(Ped me) const {
        if(!driver.valid())return L"No active traffic stop.";
        if(pursuit)return L"The driver is fleeing.";
        if(driverOrderedOut || !orderedOut.empty())return L"Occupants have been ordered out. The vehicle stays here.";
        if(!drivingOwnCar(me,vehicle))return L"Get back in your driver seat first.";
        if(mayRelocate(me))return L"The driver is already looking for a spot.";
        return L"The driver can't move to a new spot right now.";
    }
    void beginCommand(Vector3 at,ULONGLONG now){
        directed=false;alternatives.clear();recoveries=0;lastSkip.clear();
        directPark=0;directSpent=false; // a new explicit command, with its own finish budget
        plannedRun=0;placeSince=now;staying=endHere=false;
        priorPoint={curb,entrancePoint,roadHeading,stripLeft,recessCourse,hasShoulder,onStrip,snug,recessed,insideRecess};
        nextRelocate=now+3000;
        refuseSpot(at);
        if(hasShoulder && distance(at,curb)>=1.f)refuseSpot(curb);
        requestedAt=tickAt=now;startAt=travelFrom=at;travelled=0;
        deadline=now+searchLimit;stopRejects=failedSpots=approachGrants=0;
        traces=0;lastRejected=lastHeldBack=nullptr;openMargin=true;nextRecess=0;
        // From inside a pull-off only a place far enough on to go by way of the road.
        planSince=now;planStage=insideRecess?1:0;nextCheck=0;
    }
    // Undo the pause, the vehicle halt and the parking brake before any new driving order.
    void releaseForMove(ULONGLONG now){
        clearPathHalt();
        if(hazardsOn)stopIndicating();
        if((haltIssued || parked) && vh::runtime.exists(stopHalt))vh::invoke<void>(stopHalt,vehicle);
        if(brakeHeld && vh::runtime.exists(handbrake))vh::invoke<void>(handbrake,vehicle,FALSE);
        if(parked)CLEAR_PED_TASKS(driver,TRUE,FALSE);
        vh::invoke<void>(blockAmbientEvents,driver,TRUE);
        parked=haltIssued=curbHalt=brakeHeld=parking=finalApproach=laneHold=crept=realigned=correctedCurb=false;
        entranceDrive=insideRecess=planningMove=false;
        creepUntil=yieldSince=holdSince=nextBrake=0;
        contact={};relocating=true;
        stationarySince=crawlSince=0;nearestShoulder=10000.f;lastProgress=now;
    }
    void depart(ULONGLONG now){
        const auto at=position(vehicle);
        const float speed=GET_ENTITY_SPEED(vehicle);
        releaseForMove(now);
        hasShoulder=true;cruise=std::clamp(speed,5.f,30.f);paceAt=now;
        if(planned)placeSince=now;
        approachCurb(driver,vehicle);
        grantApproach(at,(std::max)(speed,5.f),now);
        report(L"Driver moving to a new spot. Follow the vehicle.");
    }
    // Nothing was released yet: the car stays exactly as it was.
    void keepHere(const wchar_t* text,const char* why,ULONGLONG now){
        curb=priorPoint.at;entrancePoint=priorPoint.mouth;roadHeading=priorPoint.heading;stripLeft=priorPoint.left;
        recessCourse=priorPoint.course;hasShoulder=priorPoint.has;onStrip=priorPoint.strip;snug=priorPoint.moved;
        recessed=priorPoint.recess;insideRecess=priorPoint.inside;
        shortTurn=false;
        planningMove=false;nextRelocate=now+3000;
        if(!parked){
            // The earlier halt goes on settling, its brakes still on. A car at rest completes that stop
            // even when the command used up its time.
            deadline=haltDeadline(now);
            if(GET_ENTITY_SPEED(vehicle)<=stoppedSpeed){stationarySince=lastSpeedSample=now;stationaryAt=position(vehicle);}
        }
        char note[160];sprintf_s(note,"Pull-over / new spot / kept here / %s / +%llu ms",why,sinceRequest());
        fleetSample(note);
        report(text);
    }
    // Traffic coming up from behind that would reach the car while it pulls out.
    bool pullOutBlocked(Vehicle skip) const {
        const auto at=position(vehicle);
        const float course=roadCourse(vehicle,at,1.f),c=std::cos(course),s=std::sin(course);
        std::vector<Vehicle> cars;readNearbyVehicles(driver,cars);
        for(const auto car:cars){
            if(car==vehicle || car==skip || !exists(car))continue;
            const float pace=GET_ENTITY_SPEED(car)*std::cos(GET_ENTITY_HEADING(car)-course);
            if(!(pace>=2.f))continue;
            const auto p=position(car);
            const float dx=p.x-at.x,dy=p.y-at.y,right=c*dx+s*dy,on=-s*dx+c*dy;
            if(std::abs(p.z-at.z)<3.f && right> -6.f && right<1.5f && on<6.f && -on<pace*4.f+4.f)return true;
        }
        return false;
    }
    // The car waits where it is until a place has been found and checked. At most two surveys, one a check.
    void planMove(Ped me,ULONGLONG now){
        if(!mayRelocate(me)){keepHere(L"Move cancelled. The vehicle stays here.","cancelled",now);return;}
        // Also after a long pause of the game: never let go of the brakes with no time left to stop again.
        if(now>=deadline){keepHere(L"No better spot found in time. The vehicle stays here.","time limit",now);return;}
        const auto officerCar=GET_VEHICLE_PED_IS_USING(me,FALSE);
        if(planStage<2){
            const float lead=planStage++?52.f:16.f;
            const LaneShift lane(laneFromEdge(vehicle));
            nextRecess=0;
            bool found=shoulder(vehicle,lead,curb);
            if(found && !recessed && distance(position(vehicle),curb)<directRun &&
               !straightRunClear(curb,officerCar)){refuseSpot(curb);found=false;}
            if(found){hasShoulder=true;planStage=3;}
            else if(planStage>=2)keepHere(L"No better spot within reach. The vehicle stays here.","no better place in 100 m",now);
            return;
        }
        const bool traffic=pullOutBlocked(officerCar);
        const char* blocked=traffic?"traffic from behind":departureProblem(officerCar);
        if(blocked){
            if(now-planSince>=yieldLimit)keepHere(traffic?L"Traffic isn't clearing. The vehicle stays here.":
                                                  L"The way to the new spot is blocked. The vehicle stays here.",blocked,now);
            return;
        }
        depart(now);
    }
    // Game thread only. One request per command; the same driver, stop and history throughout.
    std::wstring findNewSpot(Ped me){
        if(!canFindNewSpot(me))return relocationRefusal(me);
        const ULONGLONG now=stopClock();
        const auto at=position(vehicle);
        stopLine("new spot requested",at);
        beginCommand(at,now);
        if(parked || haltIssued){
            planningMove=true;
            return L"Looking for a better spot ahead.";
        }
        releaseForMove(now);
        hasShoulder=recessed=false;nextShoulderCheck=now;
        if(planned)deadline=searchBy();
        cruise=std::clamp(GET_ENTITY_SPEED(vehicle),5.f,searchCruise);
        TASK_VEHICLE_DRIVE_WANDER(driver,vehicle,cruise,driveFlags(),FALSE);
        return L"Driver told to pass that spot and find another.";
    }
    // The radio's explicit GPS pin command. Automatic searches never consume a pin.
    std::wstring designateSpot(Ped me,Vector3 point){
        if(!canFindNewSpot(me))return relocationRefusal(me);
        constexpr uint64_t onRoad=0x03AC94F6EDA40B54ull;
        const ULONGLONG now=stopClock();
        const bool standing=parked || haltIssued;
        if(!std::isfinite(point.x) || !std::isfinite(point.y) || !std::isfinite(point.z) ||
           !vh::runtime.exists(onRoad))return L"Can't read the pin or the road at that spot.";
        const LaneShift lane(standing?laneFromEdge(vehicle):0.f);
        const auto merge=mergeLocal(vehicle,point);
        const float least=standing?12.f:stoppingLead(GET_ENTITY_SPEED(vehicle))*.75f;
        float z=0;
        auto refused=[&](const char* why,const wchar_t* msg)->std::wstring{
            char line[200];
            sprintf_s(line,"Pull-over / pin refused / %s / %.1f %.1f / %.1f m ahead, %.1f m right of lane",
                      why,point.x,point.y,merge.y,merge.x);
            fleetSample(line);return msg;
        };
        if(merge.y<=0.f)return refused("behind",L"That pin is behind the driver. Mark an opening ahead.");
        if(merge.y>farthestLook)return refused("beyond 120 m",L"Mark a spot within 120 m ahead of the driver.");
        if(merge.x<.8f)return refused("wrong side",L"Mark a pull-off on the driver's right.");
        if(!groundAt(point,z) || nearRefused(point) || !spaceFree(vehicle,point))
            return refused("blocked, unsupported or previous spot",L"That spot isn't clear.");
        point.z=z;
        // Use a nearby pin as an entrance when the steering needed for a
        // roadside merge is impossible, or the pin lies in the driveway mouth.
        // A distant interior pin needs a way in upstream of the exact target.
        const bool direct=merge.y>=least && mergeOk(merge);
        const float course=roadCourse(vehicle,point,.5f);
        const bool inMouth=!vh::invoke<bool>(onRoad,point,Entity{}) &&
            vh::invoke<bool>(onRoad,along(point,course,-2.5f,0),Entity{});
        if(!direct || inMouth){
            Spot area;
            for(float back:{0.f,8.f,14.f}){
                const float ahead=merge.y-back;
                if(ahead<(standing?6.f:least))break;
                if(!surveyRecess(vehicle,ahead,area,farthestLook,&point,standing && GET_ENTITY_SPEED(vehicle)<.5f))continue;
                if(nearRefused(area.at) || distance(position(vehicle),area.at)<refusedRadius ||
                   (hasShoulder && distance(area.at,curb)<refusedRadius))continue;
                beginCommand(position(vehicle),now);
                directed=true;adopt(vehicle,area,1);curb=area.at;
                if(standing){hasShoulder=planningMove=true;planStage=3;}
                else depart(now);
                return L"Driver directed through the marked entrance.";
            }
            if(!direct)return refused("no clear forward turn or interior route",L"No clear turn into that spot. Mark an opening farther ahead.");
        }
        Spot s;
        s.at=s.mapped=point;s.course=roadCourse(vehicle,point,.5f);s.label="designated";s.location=18.f;
        strcpy_s(s.how,"designated by the officer");
        if(!bodyOnRoad(vehicle,point,s.course)){
            for(int i=1;i<=44 && !s.strip;++i)if(vh::invoke<bool>(onRoad,along(point,s.course,-.25f*i,0),Entity{})){
                s.strip=true;s.left=.25f*i;s.location=26.f;
            }
            if(!s.strip)return refused("no lane beside pin",L"No reachable road edge beside that spot.");
        }
        assessLeft=1;
        Vector3 hit{},normal{};
        auto from=along(point,s.course,-3.f,-8.f),to=point;from.z+=.7f;to.z+=.7f;
        if((!s.strip && rejection(vehicle,point)) || PriorityScene::shopRay(from,to,hit,normal) ||
           entryBlocked(vehicle,point,s.course,GET_VEHICLE_PED_IS_USING(me,FALSE),entryReach(s.left)) ||
           standProblem(vehicle,point,s.strip,s.left) || !assess(vehicle,s) || s.score<scoreLast)
            return refused("roadside safety check",L"The driver can't stop safely there.");
        beginCommand(position(vehicle),now);
        directed=true;adopt(vehicle,s,1);curb=s.at;
        if(standing){
            hasShoulder=planningMove=true;planStage=3;
            if(distance(position(vehicle),curb)<directRun && !straightRunClear(curb,GET_VEHICLE_PED_IS_USING(me,FALSE))){
                keepHere(L"The driver can't reach that spot. The vehicle stays here.","no clear run to the designated place",now);
                return L"The driver can't reach that spot. The vehicle stays here.";
            }
            return L"Driver directed to that spot.";
        }
        depart(now);
        return L"Driver directed to that spot.";
    }
    // Make a ranked place the current one. Its score and the reading behind it go to the log.
    void adopt(Vehicle target,const Spot& s,unsigned compared){
        heldRight=mergeLocal(target,aim(s)).x;
        selectedSpot=s;nextSweep=tickAt+500;parksAgain=0;
        if(planned){plannedRun=s.run;placeSince=tickAt;directPark=0;directSpent=false;pathMisses=0;endHere=staying=false;}
        gateState=nullptr;gateNotes=0;
        lastSteer=blockedSince=0;steerRight=0;drivingNote="approach";
        chosen(target,s.at,s.how,s.mapped,s.course,s.slide,s.ground,s.walk);
        onStrip=s.strip && !s.recess;snug=s.snug;if(onStrip)stripLeft=s.left; // a recess has no lane edge to follow
        recessed=s.recess;entrancePoint=s.mouth;recessCourse=s.course;entranceDrive=insideRecess=false;
        shortTurn=s.shortTurn;
        char note[256];
        sprintf_s(note,"Pull-over / spot score / %.0f %s / location %.0f, separation %.0f, entrance %.0f, walk-up %.0f, surface %.0f, proximity %.0f / %u compared / %s",
                  s.score,s.label,s.part[0],s.part[1],s.part[2],s.part[3],s.part[4],s.part[5],compared,
                  s.fragile?"no room for a 0.3 m miss":"0.3 m, 3 deg and 1 m short allowed");
        fleetSample(note);
        if(planned){
            sprintf_s(note,"Pull-over / plan / leave the lane %.0f m before the %s / path checked %s",s.run,
                      s.recess?"entrance":"stop",s.run>0.f?"at the choice":"on the way");
            fleetSample(note);
        }
    }
