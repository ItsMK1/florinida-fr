// Single-player recovery dispatch for marked vehicles and confirmed casualties at one scene.
struct RecoveryUnit {
    enum class Phase { Idle, Approach, Winching, VerifyLoad, WalkToBody, CarryToVan, BoardVan, Depart };
    Phase phase=Phase::Idle;
    Action service=Action::Tow;
    Entity target{};
    Vehicle marked{};unsigned markedShift=0;
    Vehicle unit{};
    Ped driver{},officer{};
    std::vector<Ped> collected;
    Marker marker;
    Vector3 origin{},start{},approach{};
    unsigned generation=0;
    ULONGLONG deadline=0,nextCheck=0;
    ULONGLONG lastUpdate=0,activeTime=0;
    bool mapAvailable=false,walkIssued=false,carryPaused=false;
    bool slowed=false,parking=false,repositioned=false,braced=false;
    ULONGLONG nextBrake=0,nextExit=0;
    float nearestApproach=100000.f;
    float nearestWaypoint=100000.f;
    bool redirected=false,alignmentRetry=false;
    bool rearPickup=false,sampledBayMasks=false;
    unsigned bayRetries=0;
    ULONGLONG nextBayCheck=0;
    static constexpr float halfTurn=3.141592654f;
    static constexpr float hookHeadingLimit=halfTurn*.25f;
    unsigned approachRetries=0,parkAttempts=0;
    unsigned approachTask=0;
    ULONGLONG stationarySince=0,routeIssued=0,movingSince=0;
    float bayHeading=0;
    Vector3 pullAhead{};
    bool turningOut=false,turnTried=false,pullingThrough=false;
    bool backing=false;
    bool sideApproach=false,earlySurvey=false;
    float nextSurveyRange=28.f;
    bool correctingHook=false,correctionSpent=false,verifyCorrection=false;
    ULONGLONG correctUntil=0;
    static constexpr uint64_t placeRig=0x53E25C7ADC65CCAEull,faceRig=0xBA3B9AE430D463F9ull;
    Vector3 turnEntry{};
    float nearestReverse=0;
    bool turnExtended=false,parkRefreshed=false;
    ULONGLONG parkStarted=0;
    ULONGLONG alignUntil=0;
    float lastProgressRange=100000.f,initialYaw=0;
    ULONGLONG lastProgress=0,winchTime=0,winchLength=0,nextPathCheck=0;
    Vector3 initialOffset{},loadOffset{};
    int deckRay=0,deckProbe=0,deckMisses=0,deckContacts=0;
    float deckHeight=0,deckLowest=0;
    ULONGLONG deckDeadline=0;
    // The Yankee has separate factory bodies for the arm and the flatbed.
    static constexpr uint64_t wrecker=0x3f0d910b190db6fcull;
    static constexpr uint64_t coronerVan=0x6d2e53bdc0867be1ull; // Declasse '98 Burrito
    static constexpr uint64_t operatorModel=0x4a2710a23af0756aull; // s_m_x_aa_towtruckdriver_00
    static constexpr uint64_t isVehicle=0xA03313B33C26950Bull,bounds=0x2FAB58182347222Aull,
        attached=0x40A63F48119529C5ull,walkTo=0x14F2E77D95F8EDBAull,releaseEntity=0xE9D4698BB68E2D07ull;
    // SixNG Burrito part_groups[14]. All four entries have a single 100% choice.
    // The livery includes the Leonard County seal and both CORONER side decals.
    static constexpr unsigned countyDecal=0x995a7b57u;
    static constexpr unsigned countyParts[][2]={
        {0xf225a922u,0x8f0467feu},{0x232d2b5fu,0x5eca4156u},
        {0x84fc20a8u,0x0da1fcc2u},{liverySlot,countyDecal}
    };
    ULONGLONG checkVanAt=0;
    unsigned vanChecks=0;
    bool correctVan() const {
        return exists(unit) && vh::invoke<uint64_t>(modelOf,unit)==coronerVan;
    }
    bool fitCountyParts(bool repair) const {
        if(!correctVan() || !vh::runtime.exists(getPart))return false;
        unsigned fitted=0;
        for(const auto& pair:countyParts){
            const auto slot=pair[0],part=pair[1];
            const auto old=vh::invoke<unsigned>(getPart,unit,slot);
            if(old==part){++fitted;continue;}
            if(!repair || old==slot || !vh::runtime.exists(installPart))continue;
            // Only replace an identified competing livery on this new unit.
            const bool swap=slot==liverySlot && old && vh::runtime.exists(removePart) &&
                vh::runtime.exists(itemSlot) && vh::invoke<unsigned>(itemSlot,old)==slot &&
                vh::invoke<unsigned>(itemSlot,part)==slot;
            if(swap)vh::invoke<void>(removePart,unit,old);
            vh::invoke<void>(installPart,unit,part,FALSE);
            const auto result=vh::invoke<unsigned>(getPart,unit,slot);
            if(result==part)++fitted;
            else if(swap && !result)vh::invoke<void>(installPart,unit,old,FALSE);
        }
        const auto decal=vh::invoke<unsigned>(getPart,unit,liverySlot);
        char detail[128];
        sprintf_s(detail,"Coroner / Burrito / livery %08X / group %u of 4 / %s",decal,fitted,repair?"fit":"check");
        fleetSample(detail);
        return decal==countyDecal;
    }
    bool configureVan(){
        for(int frame=0;frame<3 && exists(unit);++frame)vh::runtime.wait(0);
        if(!correctVan())return false;
        // A plain, light factory base is optional. The county identity comes
        // from the separate part group, never from the base preset alone.
        constexpr unsigned base=0x557b85f9u;
        if(vh::runtime.exists(getPart) && vh::invoke<unsigned>(getPart,unit,liverySlot)!=countyDecal &&
           vh::runtime.exists(possiblePresets) && vh::runtime.exists(applyFactoryPreset) &&
           currentKitIncludes(unit,base)){
            vh::invoke<void>(applyFactoryPreset,unit,uint64_t(base));
            for(int frame=0;frame<3 && exists(unit);++frame)vh::runtime.wait(0);
        }
        fitCountyParts(true);
        checkVanAt=GetTickCount64()+1500;
        return correctVan();
    }
    void checkVan(ULONGLONG now){
        if(!checkVanAt || now<checkVanAt)return;
        ++vanChecks;
        const bool last=vanChecks>=3;
        checkVanAt=last?0:now+2200;
        if(!fitCountyParts(!last) && last)
            reportUnit(L"Coroner responding in a Burrito. County markings unconfirmed.");
    }
    // SixNG Yankee b12314e0, ordinal 2 is the only factory configuration
    // with this truckbed and livery 08FD33B2. The chassis is shared with boxes.
    static constexpr unsigned recoveryPreset=0x689467feu,bedSlot=0x1c9dd6feu,recoveryBed=0xe5ad64b7u;
    static constexpr uint64_t hasTowArm=0xD972C27B2C02FCC7ull;
    // Yankee ordinal 0 uses truckbeds_tow_01 (mesh 6312A422).
    // Require a working tow-arm component as well as the correct body.
    static constexpr unsigned hookPreset=0xc9bd063cu,hookBed=0x1f527e9au;
    bool correctWrecker() const {
        return exists(unit) && vh::invoke<uint64_t>(modelOf,unit)==wrecker;
    }
    bool bedFitted() const {
        if(!correctWrecker() || !vh::runtime.exists(getPart))return false;
        const auto bed=vh::invoke<unsigned>(getPart,unit,bedSlot);
        if(service==Action::Tow)return bed==hookBed &&
            vh::runtime.exists(hasTowArm) && vh::invoke<bool>(hasTowArm,unit);
        return bed==recoveryBed;
    }
    bool configureWrecker(){
        if(!vh::runtime.exists(getPart))return false;
        for(int i=0;i<3 && exists(unit);++i)vh::runtime.wait(0);
        if(!correctWrecker())return false;
        const bool hook=service==Action::Tow;
        if(hook && !vh::runtime.exists(hasTowArm))return false;
        auto settled=[&]{
            unsigned consecutive=0;
            for(int i=0;i<20;++i){
                vh::runtime.wait(0);
                if(!correctWrecker())return false;
                if(!bedFitted())consecutive=0;
                else if(++consecutive>=3)return true;
            }
            return false;
        };
        // Kerosene cycleVersion numbers the nonzero IDs of the current kit
        // from 1. The fourth entry is not a literal preset hash or ordinal 4.
        if(hook && vh::runtime.exists(possiblePresets) && vh::runtime.exists(applyFactoryPreset)){
            const auto kits=currentKitPresets(unit);
            if(kits.size()>=4){
                const auto selected=kits[3];
                vh::invoke<void>(applyFactoryPreset,unit,uint64_t(selected));
                const bool confirmed=settled();
                char note[144];
                sprintf_s(note,"Recovery / towtruck / Kerosene preset 4 of %zu / %08X / %s",kits.size(),selected,
                          confirmed?"tow arm verified":"arm unavailable, trying factory hook");
                fleetSample(note);
                if(confirmed)return true;
                if(!correctWrecker())return false;
            }else fleetSample("Recovery / towtruck / preset 4 unavailable on current kit");
        }
        // Some stock kits omit the hook. Keep the verified factory fallback.
        if(!bedFitted() && vh::runtime.exists(applyFactoryPreset))
            vh::invoke<void>(applyFactoryPreset,unit,uint64_t(hook?hookPreset:recoveryPreset));
        if(settled()){
            fleetSample(hook?"Recovery / Yankee / 1F527E9A / tow arm verified":"Recovery / Yankee / truckbed E5AD64B7 verified");return true;
        }
        if(!correctWrecker())return false;
        const auto old=vh::invoke<unsigned>(getPart,unit,bedSlot);
        // Both services use the same truckbed slot. A box kit can reject
        // either preset, so try just the verified part before declining.
        // The arm check in settled() remains mandatory after a hook swap.
        const unsigned desiredBed=hook?hookBed:recoveryBed;
        if(old!=desiredBed && (old==hookBed || old==recoveryBed || old==0x68a0f7a2u) && vh::runtime.exists(itemSlot) &&
           vh::runtime.exists(removePart) && vh::runtime.exists(installPart) &&
           vh::invoke<unsigned>(itemSlot,old)==bedSlot && vh::invoke<unsigned>(itemSlot,desiredBed)==bedSlot){
            vh::invoke<void>(removePart,unit,old);
            vh::invoke<void>(installPart,unit,desiredBed,FALSE);
            if(settled()){
                fleetSample(hook?"Recovery / Yankee / replacement hook body and arm verified":
                                 "Recovery / Yankee / replacement truckbed E5AD64B7 verified");return true;
            }
            if(correctWrecker()){
                if(vh::invoke<unsigned>(getPart,unit,bedSlot)==desiredBed)vh::invoke<void>(removePart,unit,desiredBed);
                if(!vh::invoke<unsigned>(getPart,unit,bedSlot))vh::invoke<void>(installPart,unit,old,FALSE);
            }
        }
        char detail[128];
        sprintf_s(detail,"Recovery / Yankee / preset %08X / bed %08X / dispatch refused",hook?hookPreset:recoveryPreset,old);
        fleetSample(detail);
        return false;
    }
    bool medical() const {return service==Action::Coroner;}
    bool assignedPatient(Entity item) const {
        return item.valid() && item==medicalScene.patient && medicalScene.assignment &&
            medicalScene.assignmentFor(medicalScene.generation)==medicalScene.assignment;
    }
    const wchar_t* name() const {return medical()?L"Coroner":service==Action::Tow?L"Tow truck":L"Flatbed";}
    static bool emptyVehicle(Vehicle v) {
        if(!exists(v) || !vh::invoke<bool>(isVehicle,v)) return false;
        const int count=GET_VEHICLE_MAX_NUMBER_OF_PASSENGERS(v);
        if(count<0 || count>64) return false;
        // An attached K9 leaves its seat natively free.
        for(int seat=-1;seat<count;++seat) if(GET_PED_IN_VEHICLE_SEAT(v,seat).valid() || k9SeatReserved(v,seat)) return false;
        return true;
    }
    static bool modelDimensions(uint64_t key,Vector3& low,Vector3& high) {
        // The SDK exposes these outputs as pointers. Reserve room for either packed XYZ or three VM cells.
        alignas(16) std::array<float,8> mn{},mx{};
        vh::invoke<void>(bounds,key,mn.data(),mx.data());
        for(int stride:{1,2}) {
            Vector3 lo{mn[0],mn[stride],mn[2*stride],0},hi{mx[0],mx[stride],mx[2*stride],0};
            if(hi.x>lo.x+.4f && hi.y>lo.y+.5f && hi.z>lo.z+.2f && distance(lo,hi)<30.f &&
               lo.x<0.f && hi.x>0.f && lo.y<0.f && hi.y>0.f && lo.z<0.f && lo.z> -6.f) {
                low=lo; high=hi; return true;
            }
        }
        return false;
    }
    static bool dimensions(Vehicle car,Vector3& low,Vector3& high) {
        return modelDimensions(vh::invoke<uint64_t>(modelOf,car),low,high);
    }
    bool towable(Vehicle item,Ped me,bool occupiedOK=false,bool checkSpeed=true,Vector3* minOut=nullptr,Vector3* maxOut=nullptr) const {
        if(!exists(item) || !vh::invoke<bool>(isVehicle,item) || item==unit || item==lastFleetCar || item==reservedTransportCar() ||
           item==GET_VEHICLE_PED_IS_USING(me,TRUE) || GET_INTERIOR_FROM_ENTITY(item) ||
           (IS_ENTITY_A_MISSION_ENTITY(item) && item!=incidentVehicle) ||
           (!occupiedOK && !emptyVehicle(item)) || (checkSpeed && phase!=Phase::Winching && phase!=Phase::VerifyLoad && GET_ENTITY_SPEED(item)>1.f))return false;
        Vector3 lo{},hi{};
        if(!dimensions(item,lo,hi) || hi.y-lo.y>6.5f || hi.x-lo.x>3.f || hi.z-lo.z>3.2f)return false;
        if(minOut)*minOut=lo;
        if(maxOut)*maxOut=hi;
        return true;
    }
    Vehicle markCandidate(Ped me,bool targetedOnly=false,std::optional<Entity> focus={}) const {
        if(phase!=Phase::Idle || !exists(me) || !IS_PED_ON_FOOT(me) || GET_INTERIOR_FROM_ENTITY(me) ||
           !vh::runtime.exists(bounds) || !vh::runtime.exists(isVehicle))return {};
        const auto p=focus?*focus:fieldTarget();
        if(p.valid()){
            if(!exists(p) || !vh::invoke<bool>(isVehicle,p))return {};
            return closeTo(me,p,15.f) && towable(p,me,true)?p:Entity{};
        }
        if(targetedOnly)return {};
        // Do not let an occupied car in the next stall swallow an empty
        // vehicle's action. Keep explicit aim above and an occupied fallback
        // for the radio. Compare surface distances, not just vehicle centers.
        const auto here=position(me);
        Vehicle best{},fallback{};
        float gap=7.f,nearest=8.f;
        auto consider=[&](Vehicle car,bool stop){
            if(!exists(car))return;
            const auto at=position(car);
            const float d=distance(here,at);
            Vector3 lo{},hi{};
            if(!(d<(stop?8.f:7.f)) || std::abs(here.z-at.z)>2.5f || !towable(car,me,true,true,&lo,&hi))return;
            if(!emptyVehicle(car)){
                if(d<nearest){fallback=car;nearest=stop?0.f:d;}
                return;
            }
            const auto local=GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(car,here);
            const float edge=std::hypot(local.x-std::clamp(local.x,lo.x,hi.x),local.y-std::clamp(local.y,lo.y,hi.y));
            if(edge<gap){best=car;gap=edge;}
        };
        consider(trafficStop.vehicle,true);
        for(auto car:transportCandidates(me,here))if(car!=trafficStop.vehicle)consider(car,false);
        // Only use confirmed handles. The old vacant-car lookup faulted in Test 11.
        return best.valid()?best:fallback;
    }
    std::wstring mark(Ped me,unsigned shiftId,Vehicle pinned={},bool contextual=false){
        if(!sameShift(shiftId) || phase!=Phase::Idle)return L"Finish the current recovery first.";
        const auto pick=contextual?pinned:markCandidate(me);
        if(!exists(pick) || !closeTo(me,pick,15.f) || !towable(pick,me,true))return L"Stand beside or aim at a stationary civilian car or light truck.";
        marked=pick;markedShift=shiftId;
        return emptyVehicle(marked)?L"Vehicle marked. Choose tow truck or flatbed.":L"Vehicle marked. Have all occupants exit before requesting recovery.";
    }
    bool bodyAllowed(Entity item,Ped me) const {
        if(!exists(item) || item==unit || item==me || item==storyPed || item==pickupPassenger || !IS_ENTITY_A_PED(item) ||
           GET_INTERIOR_FROM_ENTITY(item) || !IS_PED_HUMAN(item) || IS_PED_A_PLAYER(item) || !IS_ENTITY_DEAD(item))return false;
        if(IS_ENTITY_A_MISSION_ENTITY(item) && ((!assignedPatient(item) && item!=suspect &&
           !isIncidentPed(item) && !isIncidentCivilian(item)) ||
           !vh::invoke<bool>(0x341ECCCD9DD4E67Full,item)))return false;
        if(vh::runtime.exists(0xE2DA35F466854298ull) && vh::invoke<bool>(0xE2DA35F466854298ull,item,FALSE,FALSE,FALSE))return false;
        return !exists(GET_VEHICLE_PED_IS_USING(item,FALSE));
    }
    bool authorizedTarget(Entity item,Ped me) const {return medical()?bodyAllowed(item,me):towable(item,me);}
    Ped nextBody(Ped me) const {
        Ped next{};
        float nearest=15.f;
        auto consider=[&](Entity item) {
            if(!bodyAllowed(item,me) || vh::invoke<bool>(attached,item) ||
               std::find(collected.begin(),collected.end(),item)!=collected.end()) return false;
            const auto at=position(item);
            const float range=distance(at,origin);
            if(range>=nearest || std::abs(at.z-origin.z)>2.f) return false;
            nearest=range;next=item;return true;
        };
        consider(suspect);
        consider(medicalScene.patient);
        for(auto ped:withScenePatients()) consider(ped);
        // The engine's ambient-ped list can omit ragdolls. Probe the original
        // scene, even if the officer has walked away while the van was loading.
        auto center=origin;
        center.z+=.55f;
        casualty_query::scan(me,center,consider);
        return next;
    }
    Entity selectTarget(Ped me) const {
        const auto player=vh::invoke<int>(0x26A8372BB81C7A4Full);
        for(auto native:{0x6637598F5199C222ull,0xF47CF152597E83EEull}) {
            alignas(16) Entity aimed{};
            if(!vh::runtime.exists(native) || !vh::invoke<bool>(native,player,&aimed) || !exists(aimed))continue;
            if(medical() && !IS_ENTITY_A_PED(aimed))continue;
            return authorizedTarget(aimed,me) && closeTo(me,aimed,15.f)?aimed:Entity{};
        }
        Entity nearest{}; float range=15.f;
        auto consider=[&](Entity item) {
            if(!exists(item)) return;
            const float d=distance(position(me),position(item));
            if(d<range && authorizedTarget(item,me)) {nearest=item;range=d;}
        };
        if(!medical()) {
            for(auto item:transportCandidates(me,position(me),true)) consider(item);
        } else {
            consider(suspect);
            if(assignedPatient(medicalScene.patient))consider(medicalScene.patient);
            for(auto item:withScenePatients()) consider(item);
            std::vector<Ped> roster;
            const bool listed=Responders::readNearbyPeds(me,roster);
            for(auto p:roster)consider(p);
            if(!listed && !nearest.valid() && vh::runtime.exists(0x58807E9B3CC54789ull)){
                const auto here=position(me);
                for(auto offset:Responders::directions){
                    alignas(16) Ped candidate{};
                    if(GET_CLOSEST_PED(Responders::roadOffset(here,offset,5.f),5.5f,FALSE,TRUE,reinterpret_cast<Any>(&candidate),FALSE,FALSE,FALSE,FALSE))
                        consider(candidate);
                }
            }
            if(!nearest.valid())casualty_query::scan(me,position(me),[&](Entity candidate){
                consider(candidate);return nearest.valid();
            });
        }
        return nearest;
    }
    bool clearStart(Ped me,Vector3 point) const {
        return distance(point,origin)>=20.f && distance(point,position(me))>=20.f && Responders::clearSpawn(point,6.f);
    }
    struct DistantLane {
        Vector3 point{},destination{};
        float heading=0,cost=10000.f;
    };
    bool truckStart(Ped me,float& heading,DistantLane& fallback,DistantLane& nearby,bool& traffic,bool finalPass) {
        constexpr uint64_t sphereVisible=0x05D67639D16BE4A0ull;
        if(!vh::runtime.exists(sphereVisible)){fleetSample("Recovery / spawn search / visibility unavailable");return false;}
        // At 45 m a straight street between compass probes is 17.2 m
        // from both probes, outside the 16 m node search. Follow its lane.
        Vector3 anchor{};float arrival=0;
        const bool anchored=vh::runtime.exists(0x34DBCCABDC3002B3ull) &&
            PickupUnit::roadAt(approach,anchor,arrival,12.f) && std::abs(anchor.z-approach.z)<=3.f;
        const Vector3 upstream{std::sin(arrival),-std::cos(arrival),0};
        const auto officerAt=position(me);
        unsigned missing=0,range=0,inView=0,blocked=0,wrongWay=0,gap=0,sparse=0;
        Vector3 truckLo{},truckHi{};
        const bool measured=service==Action::Tow && vh::runtime.exists(bounds) && modelDimensions(wrecker,truckLo,truckHi);
        auto inboundSpace=[&](Vector3 point,float yaw){
            if(!measured)return clearStart(me,point);
            // Test #7: the 12 m diameter sphere covered adjacent lanes.
            // Overlap probes down the whole measured body including both ends.
            const float width=(std::max)(-truckLo.x,truckHi.x)+.35f;
            const float span=truckHi.y-truckLo.y;
            const int count=int(std::ceil(span/1.5f));
            const float radius=std::hypot(width,span/(2.f*count));
            const Vector3 axis{-std::sin(yaw),std::cos(yaw),0};
            for(int i=0;i<=count;++i){
                const auto at=Responders::roadOffset(point,axis,truckLo.y+i*span/count);
                if(!Responders::clearSpawn(at,radius))return false;
            }
            return true;
        };
        float best=10000.f;
        bool foundLane=false;
        auto consider=[&](Vector3 probe,bool extended=false){
            Vector3 point{};float lane=0;bool directional=false;
            if(!Responders::roadPoint(probe,point,lane,16.f,&directional) || (anchored && !directional)){++missing;return;}
            const float dx=approach.x-point.x,dy=approach.y-point.y,r=std::hypot(dx,dy);
            const float toLoad=distance(point,origin);
            const float limit=extended?145.f:95.f;
            if(r<35.f || r>limit || toLoad<35.f || toLoad>limit ||
               std::abs(point.z-approach.z)>3.f || distance(officerAt,point)<35.f){++range;return;}
            const float toward=std::atan2(-dx,dy);
            const auto error=[&](float angle){return std::abs(std::remainder(angle-toward,6.283185307f));};
            const float turn=directional?error(lane):0.f;
            const float finishTurn=anchored?error(arrival):0.f;
            if(turn>1.05f || finishTurn>1.22f){++wrongWay;return;}
            const bool inCamera=vh::invoke<bool>(sphereVisible,point,6.f);
            const float clearance=(std::min)({r,toLoad,distance(officerAt,point)});
            const bool shortLane=inCamera && clearance<75.f;
            if(inCamera){
                ++inView;
                // Keep shorter visible lanes separate until both approaches
                // exhaust their offscreen and distant alternatives.
                if(!directional || clearance<45.f || (shortLane && !anchored))return;
            }
            if(!inboundSpace(point,directional?lane:toward)){++blocked;traffic=true;return;}
            float cost=r+turn*24.f+finishTurn*24.f+(directional?0.f:16.f);
            // Even a short alternate approach can cross a divided road
            // between its midpoint and the selected curb.
            for(float t:{.25f,.5f,.75f,.875f}){
                if(!extended && (t<.5f || t>.75f))continue;
                // The last quarter can be inside an uncharted parking lot.
                if(t>.5f && !anchored)break;
                const Vector3 sample{point.x+t*dx,point.y+t*dy,point.z+t*(approach.z-point.z),0};
                Vector3 road{};float course=0;bool onLane=false;
                bool found=Responders::roadPoint(sample,road,course,10.f,&onLane);
                // Sparse nodes may leave a sample on pavement but outside the
                // usual 10 m search. Require road at the sample itself and a
                // node aligned with this route, within the approach segment.
                if(service==Action::Tow && !onLane && (!found || shortLane || extended) &&
                   vh::runtime.exists(0x34DBCCABDC3002B3ull) && vh::runtime.exists(Responders::onRoad) &&
                   vh::invoke<bool>(Responders::onRoad,sample,Entity{})){
                    Vector3 node{};float nodeCourse=0;
                    if(PickupUnit::roadAt(sample,node,nodeCourse,25.f) &&
                       std::abs((node.x-sample.x)*dy-(node.y-sample.y)*dx)<=3.f*r){
                        const float progress=(node.x-point.x)*dx+(node.y-point.y)*dy;
                        if(progress>=0 && progress<=r*r){
                            road=node;course=nodeCourse;onLane=found=true;++sparse;
                        }
                    }
                }
                if(!found || ((shortLane || extended) && !onLane) || std::abs(road.z-sample.z)>1.8f){++gap;return;}
                if(onLane && error(course)>1.22f){++wrongWay;return;}
                cost+=distance(road,sample)*2.f+(onLane?error(course)*12.f:16.f);
            }
            if(inCamera){
                auto& candidate=shortLane?nearby:fallback;
                if(shortLane)cost=cost-r+(75.f-clearance); // favor more separation
                if(cost<candidate.cost)candidate={point,approach,lane,cost};
                return;
            }
            if((directional && !foundLane) || (directional==foundLane && cost<best)){
                best=cost;foundLane=directional;start=point;heading=directional?lane:toward;
            }
        };
        if(anchored)for(float radius:{45.f,53.f,61.f,69.f})consider(Responders::roadOffset(anchor,upstream,radius));
        if(best>=10000.f)for(float radius:{45.f,61.f})for(auto axis:Responders::directions)
            consider(Responders::roadOffset(approach,axis,radius));
        // A lot entrance may lack a lane heading. Check the gaps between
        // compass probes before settling for a shoulder-only approach.
        if(!anchored && !foundLane)for(auto axis:Responders::directions){
            constexpr float c=.92387953f,s=.38268343f; // rotate by 22.5 degrees
            consider(Responders::roadOffset(approach,{axis.x*c-axis.y*s,axis.x*s+axis.y*c,0},45.f));
        }
        if(best>=10000.f && anchored)for(float radius:{78.f,86.f,94.f})
            consider(Responders::roadOffset(anchor,upstream,radius));
        // A curved road can put all three distant straight probes off the
        // lane. Keep the same direction, clearance and route checks.
        if(anchored && best>=10000.f && fallback.cost>=10000.f){
            for(float turn:{-halfTurn/8,halfTurn/8,-halfTurn/4,halfTurn/4}){
                const float angle=arrival+turn;
                consider(Responders::roadOffset(anchor,{std::sin(angle),-std::cos(angle),0},86.f));
            }
        }
        if(best>=10000.f && !anchored)for(auto axis:Responders::directions)
            consider(Responders::roadOffset(approach,axis,86.f));
        // Test 37 returned only missing nodes and wrong-way lanes. On a
        // divided street the nearest node can be on the outbound side.
        // Probe parallel lanes, retaining every direction and clearance check.
        if(service==Action::Tow && anchored && (wrongWay || missing) &&
           best>=10000.f && fallback.cost>=10000.f && nearby.cost>=10000.f){
            const Vector3 across{-upstream.y,upstream.x,0};
            for(float radius:{53.f,86.f}){
                const auto center=Responders::roadOffset(anchor,upstream,radius);
                for(float side:{-4.f,4.f,-8.f,8.f})consider(Responders::roadOffset(center,across,side));
            }
            if(best<10000.f || fallback.cost<10000.f || nearby.cost<10000.f)
                fleetSample("Recovery / inbound lane found beside original probes");
        }
        // Test #8 at the marina: even after resampling, queued traffic
        // occupied every suitable inbound node in the first 95 metres.
        if(service==Action::Tow && anchored && blocked && best>=10000.f &&
           fallback.cost>=10000.f && nearby.cost>=10000.f){
            const Vector3 across{-upstream.y,upstream.x,0};
            for(float radius:{108.f,122.f,136.f}){
                const auto center=Responders::roadOffset(anchor,upstream,radius);
                for(float side:{0.f,-4.f,4.f})consider(Responders::roadOffset(center,across,side),true);
                if(best<10000.f)break;
            }
            if(best<10000.f || fallback.cost<10000.f || nearby.cost<10000.f)
                fleetSample("Recovery / clear inbound lane beyond queued traffic");
        }
        // Sparse probes can straddle a truck-sized opening in a traffic
        // queue. Only on the last retry sweep the inbound lanes more closely.
        if(finalPass && service==Action::Tow && anchored && blocked && best>=10000.f &&
           fallback.cost>=10000.f && nearby.cost>=10000.f){
            const Vector3 across{-upstream.y,upstream.x,0};
            for(float radius=40.f;radius<=145.f;radius+=5.f){
                const auto center=Responders::roadOffset(anchor,upstream,radius);
                for(float side:{0.f,-4.f,4.f})consider(Responders::roadOffset(center,across,side),true);
                if(best<10000.f || fallback.cost<10000.f)break;
            }
            if(best<10000.f || fallback.cost<10000.f || nearby.cost<10000.f)
                fleetSample("Recovery / found a clear inbound gap on final traffic scan");
        }
        if(sparse){
            char detail[128];
            sprintf_s(detail,"Recovery / sparse road / %u route samples matched a farther node on pavement",sparse);
            fleetSample(detail);
        }
        if(best>=10000.f && fallback.cost>=10000.f && nearby.cost>=10000.f){
            char diagnostic[200];
            sprintf_s(diagnostic,"Recovery / no truck start / pickup %.1f %.1f %.1f lane %d / no node %u range %u wrong way %u visible %u occupied %u gap %u",
                      approach.x,approach.y,approach.z,int(anchored),missing,range,wrongWay,inView,blocked,gap);
            fleetSample(diagnostic);
        }
        return best<10000.f;
    }
    // A road node or a flat surface on the other side of a shop wall is
    // not an approach. Cast against map geometry only, excluding the rig
    // and load. Dynamic traffic is still checked before and during loading.
    static bool wallBetween(Vector3 from,Vector3 to){
        from.z+=.4f;to.z=from.z;
        Vector3 hit{},normal{};
        return PriorityScene::shopRay(from,to,hit,normal);
    }
    bool findApproach(Entity item,bool alternate=false) {
        constexpr Vector3 offsets[]{{0,6},{0,-6},{6,0},{-6,0},{4,4},{-4,4},{4,-4},{-4,-4}};
        for(auto offset:offsets) {
            const auto nearEnd=GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(item,offset);
            Vector3 point{};float heading=0;
            if(!Responders::roadPoint(nearEnd,point,heading,10.f) || (alternate && distance(point,approach)<3.f))continue;
            const auto range=distance(origin,point);
            if(range>=3.f && range<=(medical()?13.f:8.f) && std::abs(origin.z-point.z)<3.f &&
               (medical() || !wallBetween(origin,point))){
                approach=point;return true;
            }
        }
        return false;
    }
    static bool ground(Vector3 probe,float& z) {
        auto above=probe;above.z+=2.5f;
        alignas(16) float height[8]{},normal[8]{};
        if(vh::runtime.exists(0x9CE61954D5D63565ull) && vh::invoke<bool>(0x9CE61954D5D63565ull,above,height,normal) &&
           normal[2]>.82f && std::abs(height[0]-probe.z)<2.1f){z=height[0];return true;}
        auto below=probe;below.z-=2.3f;Vector3 at{},surface{};
        if(!PriorityScene::shopRay(above,below,at,surface) || surface.z<=.82f || std::abs(at.z-probe.z)>2.1f)return false;
        z=at.z;return true;
    }
    // The coordinate query includes overlapping building proxies. Stock
    // 0e8e47d1:17F7F1 tests outside collision at body height instead.
    static bool outsideAt(Vector3 groundPoint){
        constexpr auto outside=0xAE81DA4D0D6EC694ull;
        groundPoint.z+=.9f;
        return vh::runtime.exists(outside) && vh::invoke<bool>(outside,groundPoint);
    }
    static bool overheadClear(Vector3 floor,float height){
        Vector3 top=floor;top.z+=height+.35f;floor.z+=.3f;
        const auto ray=vh::invoke<int>(0x5CE1AA79C886F927ull,floor,top,1,Entity{},7);
        if(!ray)return false;
        alignas(16) uint64_t hit=0;
        alignas(16) Entity object{};
        alignas(16) std::array<float,8> at{},normal{};
        return vh::invoke<unsigned>(casualty_query::result,ray,&hit,at.data(),normal.data(),&object,FALSE)==2 && !hit;
    }
    bool loadingSpot(Ped me,uint64_t model,Vector3& p,float& heading,Entity planned={},bool resurvey=false) {
        Vector3 lo{},hi{};
        if(!vh::runtime.exists(bounds) || !modelDimensions(model,lo,hi)){
            if(!medical())fleetSample("Recovery / bay rejected / truck dimensions unavailable");
            return false;
        }
        const auto officerPos=position(me);
        const float width=(hi.x-lo.x)*.5f;
        // The truck must present its tail to the selected end of the car.
        // Exhaust the nose first. A bay behind a nose-in vehicle is a
        // separate approach, never permission to spin it through the cab.
        const auto item=planned.valid()?planned:target;
        const auto base=medical()?origin:position(item);
        struct Choice{Vector3 center,axis;bool rear;};
        constexpr float angles[]{0.f,.19634954f,-.19634954f,.39269908f,-.39269908f,.58904862f,-.58904862f};
        std::array<Choice,4*std::size(angles)> choices{};size_t count=0;
        auto consider=[&](Vector3 axis,float gap,bool rear=false){
            const auto center=Responders::roadOffset(base,axis,-lo.y+gap);
            if(!resurvey && parkAttempts && distance(center,approach)<3.f)return;
            choices[count++]={center,axis,rear};
        };
        if(medical()){
            for(float gap:{4.f,5.5f})for(auto axis:Responders::directions)consider(axis,gap);
        }else{
            Vector3 low{},high{};
            const float yaw=GET_ENTITY_HEADING(item);
            if(!std::isfinite(yaw) || !dimensions(item,low,high)){
                fleetSample("Recovery / bay rejected / vehicle heading or dimensions unavailable");return false;
            }
            // Test 33: both attempts targeted the nose even after the
            // truck stopped short. Try the opposite end before another
            // offset of a failed bay, retaining all clearance checks.
            const bool rearFirst=!resurvey && parkAttempts && !rearPickup;
            for(bool rear:{rearFirst,!rearFirst}){
                const float gap=(std::max)(4.f,(rear?-low.y:high.y)+1.f);
                for(float delta:angles){
                    const float bearing=yaw+delta+(rear?halfTurn:0.f);
                    const Vector3 axis{-std::sin(bearing),std::cos(bearing),0};
                    if(-lo.y+gap<14.f)consider(axis,gap,rear);
                    if(-lo.y+gap+3.25f<14.f)consider(axis,gap+3.25f,rear);
                }
            }
        }
        unsigned officerBlocked=0,groundMissing=0,interior=0,uneven=0,occupied=0,badHeading=0,wall=0,tooFar=0;
        std::optional<Vector3> blockedAt[2];
        for(size_t index=0;index<count;++index){
            auto center=choices[index].center;
            const auto axis=choices[index].axis;
            if(distance(center,officerPos)<3.5f){++officerBlocked;continue;}
            if(!ground(center,center.z)){++groundMissing;continue;}
            if(resurvey && distance(position(unit),center)>22.f){++tooFar;continue;}
            const int proxy=GET_INTERIOR_AT_COORDS(center);
            if(proxy && (service!=Action::Tow || !outsideAt(center))){++interior;continue;}
            if(!medical() && wallBetween(base,center)){++wall;continue;}
            bool clear=true;
            const Vector3 side{axis.y,-axis.x,0};
            for(float along=lo.y+.5f;along<hi.y && clear;along+=2.f){
                auto cross=Responders::roadOffset(center,axis,along);
                if(proxy && (!outsideAt(cross) || !overheadClear(cross,hi.z-lo.z))){++interior;clear=false;break;}
                for(float edge:{-.75f,.75f}){
                    const auto tyre=Responders::roadOffset(cross,side,width*edge);float floor=0;
                    if(!ground(tyre,floor)){++groundMissing;clear=false;break;}
                    if(std::abs(floor-center.z)>.55f){++uneven;clear=false;break;}
                    if(proxy && !outsideAt({tyre.x,tyre.y,floor,0})){++interior;clear=false;break;}
                }
                if(!clear)break;
                // Keep the volume above the pavement, as for the ambulance.
                // Near the bumper the radius can overlap the marked van.
                // A second query excludes only the load. An unrelated
                // obstacle still blocks both checks, including on retries.
                cross.z+=medical()?1.3f:width+.45f;
                if(distance(cross,officerPos)<2.1f){++officerBlocked;clear=false;}
                else if(vh::invoke<bool>(Responders::occupiedAt,cross,width+.35f,FALSE,TRUE,TRUE,TRUE,FALSE,unit,FALSE)){
                    if(service==Action::Tow && item.valid() && along==lo.y+.5f &&
                       !vh::invoke<bool>(Responders::occupiedAt,cross,width+.35f,FALSE,TRUE,TRUE,TRUE,FALSE,item,FALSE)){
                        fleetSample("Recovery / bumper clearance / only marked vehicle in probe");
                        continue;
                    }
                    auto& sample=blockedAt[choices[index].rear?1:0];
                    if(!sample)sample=cross;
                    ++occupied;clear=false;
                }
            }
            if(!clear)continue;
            heading=vh::invoke<float>(Responders::headingFromVector,axis.x,axis.y);
            if(!std::isfinite(heading)){++badHeading;continue;}
            if(!medical()){
                if(proxy){
                    char note[120];
                    sprintf_s(note,"Recovery / exterior bay confirmed / nearby interior %d / %.1f %.1f %.1f",proxy,center.x,center.y,center.z);
                    fleetSample(note);
                }
                rearPickup=choices[index].rear;
                fleetSample(rearPickup?"Recovery / rear bay clear":"Recovery / front bay clear");
            }
            center.z+=.35f;p=center;return true;
        }
        if(!medical()){
            // Test 33 rejected all 28 bays as occupied. Once per dispatched
            // truck, compare the first blocked probe at either end against
            // 0e8e47d1:2f95cc's flags. Only the fourth boolean changes.
            // The original, stricter test above still decides clearance.
            if(occupied && unit.valid() && !planned.valid() && !sampledBayMasks){
                sampledBayMasks=true;
                for(int end=0;end<2;++end)if(blockedAt[end]){
                    const auto probe=*blockedAt[end];
                    const bool alternate=vh::invoke<bool>(Responders::occupiedAt,probe,width+.35f,FALSE,TRUE,TRUE,FALSE,FALSE,unit,FALSE);
                    // Test 12 blocked 27 of 28 bays. Tell vehicles other than the
                    // load from people, and note how close the truck (and its driver) is.
                    const bool otherVehicle=vh::invoke<bool>(Responders::occupiedAt,probe,width+.35f,FALSE,TRUE,FALSE,FALSE,FALSE,item,FALSE);
                    char sample[224];
                    sprintf_s(sample,"Recovery / bay mask sample / %s %.1f %.1f %.1f radius %.2f / loading 1 stock flags %d"
                                     " / vehicles except load %d / truck %.1f m / officer %.1f m / load %.1f m",
                              end?"rear":"front",probe.x,probe.y,probe.z,width+.35f,int(alternate),int(otherVehicle),
                              distance(position(unit),probe),distance(officerPos,probe),distance(base,probe));
                    fleetSample(sample);
                }
            }
            char diagnostic[192];
            sprintf_s(diagnostic,"Recovery / rejected %u bays / player %u ground %u interior %u slope %u occupied %u heading %u wall %u far %u",
                      unsigned(count),officerBlocked,groundMissing,interior,uneven,occupied,badHeading,wall,tooFar);
            fleetSample(diagnostic);
        }
        return false;
    }
    void logApproach(const char* reason) const {
        const auto offset=GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(unit,position(target));
        char detail[256];
        const float yawError=alignUntil?std::remainder(GET_ENTITY_HEADING(unit)-bayHeading,6.283185307f):0.f;
        const unsigned task=approachTask;
        sprintf_s(detail,"Recovery / %s / route retries %u parks %u / target local %.1f %.1f %.1f / destination %.1fm / speed %.1f / yaw error %.2f rad / task %u state %d",
                  reason,approachRetries,parkAttempts,offset.x,offset.y,offset.z,distance(position(unit),approach),GET_ENTITY_SPEED(unit),
                  yawError,task,task?custodyTaskState(driver,task):-1);
        fleetSample(detail);
    }
    void releaseBrakes() {
        if(vh::runtime.exists(0x0225E7D183F9CCF4ull))vh::invoke<void>(0x0225E7D183F9CCF4ull,unit);
        if(vh::runtime.exists(PriorityScene::handbrake))vh::invoke<void>(PriorityScene::handbrake,unit,FALSE);
        braced=false;
    }
    void holdForLoading(){
        // A 2.4 s halt expires before asynchronous deck checks and a
        // long pull finish. Keep the rig stationary through verification.
        if(!braced && vh::runtime.exists(PriorityScene::handbrake)){
            vh::invoke<void>(PriorityScene::handbrake,unit,TRUE);
            braced=true;
        }
    }
    static constexpr uint64_t navDrive=0xC3101D11E6A5114Eull;
    void driveTruck(Vector3 destination,float speed,int style,float stop,float straight=0.f) {
        approachTask=0;
        // 3a73c1ad:034604 passes the full 64-bit model. The SDK Hash cuts it to 32 bits.
        vh::invoke<void>(0x9A6288581D5D55D0ull,driver,unit,destination,speed,0,
                         vh::invoke<uint64_t>(modelOf,unit),style,stop,straight);
    }
    void routeToPickup(ULONGLONG now){
        releaseBrakes();
        lastProgressRange=nearestApproach=distance(position(unit),origin);
        nearestWaypoint=distance(position(unit),approach);
        lastProgress=routeIssued=now;
        stationarySince=nextBrake=alignUntil=0;
        parking=slowed=redirected=turningOut=turnTried=pullingThrough=backing=false;
        sideApproach=earlySurvey=false;
        nextSurveyRange=28.f;
        if(medical())TASK_VEHICLE_DRIVE_TO_COORD(driver,unit,approach,10.f,0,GET_ENTITY_MODEL(unit),786603,3.f,0.f);
        else if(approachRetries==1 && vh::runtime.exists(navDrive)){
            approachTask=210;
            vh::invoke<void>(navDrive,driver,unit,approach,12.f,0x00104087,1.5f); // 303574b3:026686
        }else driveTruck(approach,12.f,0x00100014,2.f); // f88ecfb8:01fb43, keep the truck's speed
    }
    void followTruck(){
        const auto p=position(unit);
        // Update a confirmed marker in place. Recreating it every few metres
        // can leave the last coordinate behind as removal waits for the HUD.
        constexpr uint64_t moveBlip=0x1DC2B631B0098B0Aull;
        if(marker.id && DOES_BLIP_EXIST(marker.id) && distance(marker.markedAt,p)>.25f &&
           vh::runtime.exists(moveBlip) && vh::invoke<bool>(moveBlip,marker.id,p))marker.markedAt=p;
        marker.update(medical()?"Coroner":service==Action::Tow?"Tow truck":"Flatbed",p,"blip_style_friendly",false,"blip_car",true,colorFriendly);
    }
    void retryApproach(ULONGLONG now) {
        if(approachRetries>=2){
            logApproach("approach stalled");
            const auto label=std::wstring(name());
            finish();reportUnit(label+L" blocked after two reroutes. Clear the approach road and request again.");return;
        }
        // Pick a fresh nearby road node. Reissue the original route only
        // when no other node can be verified, never move the truck by hand.
        const auto here=position(unit);
        Vector3 best=approach;
        float cost=100000.f;
        for(float radius:{8.f,15.f})for(auto axis:Responders::directions){
            const auto probe=Responders::roadOffset(origin,axis,radius);
            Vector3 point{};float heading=0;
            bool lane=false;
            if(!Responders::roadPoint(probe,point,heading,8.f,&lane) || distance(point,approach)<3.f ||
               distance(point,origin)<5.f || distance(point,origin)>20.f ||
                std::abs(point.z-origin.z)>2.5f ||
                (medical()?!Responders::clearSpawn(point,2.1f):
                 vh::invoke<bool>(Responders::occupiedAt,point,2.1f,FALSE,TRUE,TRUE,FALSE,FALSE,unit,FALSE)))continue;
            const float turn=lane?std::abs(std::remainder(heading-std::atan2(here.x-point.x,point.y-here.y),6.283185307f)):0.f;
            const float d=distance(point,here)+.7f*distance(point,origin)+turn*12.f;
            if(d<cost){best=point;cost=d;}
        }
        approach=best;++approachRetries;
        routeToPickup(now);
        logApproach(cost<100000.f?"alternate road":"restart route");
    }
    bool behindTruck(Vector3 offset,float rear) const {
        // With the hook already facing the load, a small diagonal winch
        // avoids asking the driver to make a second turn. The swept path
        // must still clear the centre and both edges before attachment.
        const float lateral=service==Action::Tow?std::clamp(-offset.y*.16f,2.f,2.5f):2.f;
        if(!(offset.y<=rear+.5f && std::abs(offset.x)<=lateral))return false;
        const auto fromCar=GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(target,position(unit));
        // A trunk pickup is permitted only by an approved rear bay. The
        // actual truck position and heading must agree with that choice.
        return (rearPickup?-fromCar.y:fromCar.y)>std::abs(fromCar.x) &&
               std::abs(std::remainder(GET_ENTITY_HEADING(unit)-GET_ENTITY_HEADING(target)-(rearPickup?halfTurn:0.f),6.283185307f))<hookHeadingLimit &&
               distance(GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(unit,offset),position(target))<=1.f;
    }
    // Sample a truck-width corridor over the road. Native navigation still
    // owns steering and yielding, including on the way to the staging point.
    bool turnCorridor(Vector3 from,Vector3 to,float radius) const {
        const float span=distance(from,to);
        if(!(span>1.f && span<40.f) || wallBetween(from,to))return false;
        const int count=int(std::ceil(span/1.7f));
        float last=from.z-.35f;
        for(int step=1;step<=count;++step){
            const float t=float(step)/count;
            Vector3 point{from.x+(to.x-from.x)*t,from.y+(to.y-from.y)*t,last,0};
            float z=0;
            if(!ground(point,z) || std::abs(z-last)>.55f)return false;
            point.z=z;
            if(GET_INTERIOR_AT_COORDS(point) && !outsideAt(point))return false;
            last=z;point.z=z+.35f;
            if(distance(position(officer),point)<radius+1.f || distance(position(target),point)<radius+3.f)return false;
            point.z=z+radius+.1f;
            if(vh::invoke<bool>(Responders::occupiedAt,point,radius,FALSE,TRUE,TRUE,TRUE,FALSE,unit,FALSE))return false;
        }
        return true;
    }
    bool planSideTurn(Vector3 axis,Vector3 low,Vector3 high,ULONGLONG now){
        if(!vh::runtime.exists(navDrive) || !vh::runtime.exists(Responders::onRoad))return false;
        const auto here=position(unit);
        const Vector3 side{axis.y,-axis.x,0};
        const float sign=((here.x-approach.x)*side.x+(here.y-approach.y)*side.y)<0?-1.f:1.f;
        const float length=high.y-low.y,radius=(high.x-low.x)*.5f+.35f;
        // Stay on the near side if possible. Do not aim across the load.
        for(float along:{-.35f,.35f})for(float direction:{sign,-sign})for(float space:{1.25f,1.f}){
            auto point=Responders::roadOffset(approach,side,length*direction*space);
            point=Responders::roadOffset(point,axis,length*along);
            const auto local=GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(unit,point);
            if(local.y<length*.5f || std::abs(local.x)>local.y*2.f)continue;
            float z=0;
            if(!ground(point,z))continue;
            point.z=z+.35f;
            if(!vh::invoke<bool>(Responders::onRoad,point,Entity{}) ||
               !turnCorridor(here,point,radius) || !turnCorridor(point,pullAhead,radius))continue;
            turnEntry=point;sideApproach=true;approachTask=210;alignUntil=now+11000;
            vh::invoke<void>(navDrive,driver,unit,point,5.f,0x00104087,1.5f);
            char note[128];
            sprintf_s(note,"side entry / local %.1f %.1f / to turn %.1f m",local.x,local.y,distance(point,pullAhead));
            logApproach(note);return true;
        }
        return false;
    }
    // Give the driver a separate turning destination beyond the loading
    // bay. Approaching the final point nose-first leaves no room to turn.
    bool stageHookTurn(ULONGLONG now){
        if(service!=Action::Tow || turnTried || !vh::runtime.exists(TrafficStop::park))return false;
        turnTried=true;
        const Vector3 axis{-std::sin(bayHeading),std::cos(bayHeading),0};
        Vector3 low{},high{};
        if(!dimensions(unit,low,high))return false;
        const float radius=(high.x-low.x)*.5f+.35f;
        // The bay itself was surveyed at selection. Check the extension
        // out to the cab at the far end and reject slopes and obstructions.
        float clear=0;
        for(float step=1.f;step<=7.f;step+=1.f){
            auto probe=Responders::roadOffset(approach,axis,high.y-.5f+step);
            float z=0;
            if(!ground(probe,z) || std::abs(z-(approach.z-.35f))>.55f ||
               (GET_INTERIOR_AT_COORDS(probe) && !outsideAt({probe.x,probe.y,z,0})) || distance(position(officer),probe)<3.f ||
               wallBetween(approach,probe))break;
            probe.z=z+radius+.1f;
            if(vh::invoke<bool>(Responders::occupiedAt,probe,radius,FALSE,TRUE,TRUE,TRUE,FALSE,unit,FALSE))break;
            clear=step;
        }
        if(clear<4.f){logApproach("no room beyond bay for turn");return false;}
        pullAhead=Responders::roadOffset(approach,axis,clear);
        turningOut=true;stationarySince=0;alignUntil=now+12000;approachTask=212;
        releaseBrakes();
        // Test #5, front pickup. Parking while the cab still faced the van
        // left it 133 degrees out. Drive through the bay onto the road first.
        const auto next=GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(unit,pullAhead);
        const bool noseIn=GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(unit,position(target)).y>0 &&
            std::abs(std::remainder(GET_ENTITY_HEADING(unit)-bayHeading,6.283185307f))>halfTurn*.6f;
        if(noseIn && planSideTurn(axis,low,high,now))return true;
        if(!rearPickup && next.y>high.y && distance(position(unit),approach)>4.f &&
           vh::runtime.exists(navDrive) && turnCorridor(position(unit),pullAhead,radius)){
            pullingThrough=true;approachTask=210;alignUntil=now+8000;
            vh::invoke<void>(navDrive,driver,unit,pullAhead,4.f,0x00104087,1.5f);
            logApproach("driving beyond front bay before reverse");return true;
        }
        vh::invoke<void>(TrafficStop::park,driver,unit,pullAhead,bayHeading,0,.12f,TRUE);
        logApproach("turning to present hook before reversing");
        return true;
    }
    // In 1.0.2.1 the coordinate driver reads mode from cell 7. Mode 2
    // adds the reverse flag (0x400). Keep the unused model cell in place.
    void backToBay(ULONGLONG now){
        turningOut=pullingThrough=false;backing=true;
        nearestReverse=distance(position(unit),approach);
        stationarySince=0;alignUntil=now+9500;approachTask=0;
        releaseBrakes();
        vh::invoke<void>(0x9A6288581D5D55D0ull,driver,unit,approach,2.f,2,
                         vh::invoke<uint64_t>(modelOf,unit),0x02800002,1.f,1.f);
        logApproach("aligned hook / explicit reverse toward bay");
    }
    void parkForLoad(ULONGLONG now){
        sideApproach=backing=false;
        pullingThrough=turningOut=false;parkStarted=now;
        alignUntil=now+18000;stationarySince=0;
        if(vh::runtime.exists(TrafficStop::park)){
            // 303574b3:026719 and 02bf1d use ten degrees. At a distant
            // bay even that can place the load outside the 2 m lateral gate.
            const float span=distance(approach,position(target));
            const float tolerance=(std::min)(.174533f,std::asin(1.99f/(std::max)(span,2.f)));
            approachTask=212;
            vh::invoke<void>(TrafficStop::park,driver,unit,approach,bayHeading,0,tolerance,TRUE);
        }else driveTruck(approach,3.f,0x02800002,1.f,1.f);
        logApproach(rearPickup?"parking for rear pickup":"parking for front pickup");
    }
    void alignForLoad(Vector3 bay,float heading,ULONGLONG now) {
        approach=bay;bayHeading=heading;redirected=true;parking=false;
        deckDeadline=0;deckRay=deckProbe=deckMisses=deckContacts=0;nextBrake=nextBayCheck=0;
        nearestApproach=lastProgressRange=10000.f;lastProgress=now;
        releaseBrakes();
        ++parkAttempts;pullingThrough=turnTried=turningOut=turnExtended=parkRefreshed=backing=false;
        sideApproach=false;
        const auto error=std::abs(std::remainder(GET_ENTITY_HEADING(unit)-heading,6.283185307f));
        // Test #4: the load was 9.9 m ahead and 8.5 m to the side.
        // Waiting for a 6 m approach committed the cab to the final bay.
        if(service==Action::Tow && error>halfTurn*.6f && (earlySurvey || !rearPickup || distance(position(unit),bay)<6.f) &&
           GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(unit,position(target)).y>0){
            if(stageHookTurn(now))return;
            // Nose-in at a front bay with no turn room beyond it (e.g. a parked
            // van): a native park there leaves the cab facing the load. Prefer a
            // verified clear rear bay; keep the front only if the rear is blocked.
            Vector3 rear{};float rearHeading=0;
            if(!rearPickup && parkAttempts==1 && loadingSpot(officer,wrecker,rear,rearHeading) && rearPickup){
                logApproach("no turn room beyond front bay / switching to rear bay");
                alignForLoad(rear,rearHeading,now);return;
            }
        }
        // Test 35 started parking 8.5 m away and 92 degrees off the rear
        // heading. No second bay was available. Stage that first turn too,
        // using the same heading gate as behindTruck and Test 33's retry.
        const bool rearTurn=service==Action::Tow && rearPickup && parkAttempts==1 &&
            std::abs(std::remainder(GET_ENTITY_HEADING(unit)-heading,6.283185307f))>=hookHeadingLimit;
        if(service==Action::Tow && (parkAttempts==2 || rearTurn) && distance(position(unit),bay)>4.f && vh::runtime.exists(navDrive)){
            approachTask=210;alignUntil=now+8000;stationarySince=0;
            vh::invoke<void>(navDrive,driver,unit,bay,3.f,0x00104087,1.5f);
            logApproach(rearPickup?"short approach to rear bay":"short approach to front bay");
            return;
        }
        parkForLoad(now);
    }
    // The truck must drive to the scene. After a missed maneuver only
    // reposition the stopped rig, never the marked vehicle or the officer.
    bool correctHook(Ped me,ULONGLONG now){
        if(service!=Action::Tow || correctionSpent || !vh::runtime.exists(placeRig) ||
           !vh::runtime.exists(faceRig) || !vh::runtime.exists(PriorityScene::handbrake) ||
           distance(position(unit),position(target))>28.f)return false;
        if(!correctingHook){
            correctingHook=true;correctUntil=now+6500;
            logApproach("missed turn / stopping for verified hook placement");
            BRING_VEHICLE_TO_HALT(unit,2.f,3000,FALSE,FALSE);
        }
        if(now>=correctUntil){
            correctingHook=false;correctionSpent=true;releaseBrakes();
            logApproach("hook placement deferred / no safe stopped position");return false;
        }
        holdForLoading();
        if(!(GET_ENTITY_SPEED(unit)<=.35f && GET_ENTITY_SPEED(target)<=.35f))return true;
        Vector3 bay{};float heading=0;
        const auto previousEnd=rearPickup;
        if(!loadingSpot(me,wrecker,bay,heading,{},true))return true;
        // Use the rig's measured ride height above the roadway. The
        // driving waypoint itself sits at a fixed 35 cm above ground.
        const auto here=position(unit);
        float floor=0;
        if(distance(here,bay)>22.f || !ground(here,floor) || std::abs(here.z-bay.z)>2.f ||
           wallBetween(here,bay) || GET_PED_IN_VEHICLE_SEAT(unit,-1)!=driver ||
           !emptyVehicle(target) || vh::invoke<bool>(attached,target)){
            rearPickup=previousEnd;return true;
        }
        bay.z+=std::clamp(here.z-floor,.35f,1.8f)-.35f;
        vh::invoke<void>(placeRig,unit,bay,TRUE,TRUE,FALSE,0.f);
        vh::invoke<void>(faceRig,unit,heading);
        approach=bay;bayHeading=heading;correctingHook=false;correctionSpent=verifyCorrection=true;
        turningOut=pullingThrough=sideApproach=backing=false;
        parking=true;alignUntil=nextBayCheck=0;stationarySince=0;
        logApproach(rearPickup?"rear bay correction requested":"front bay correction requested");
        // Return to the normal driver, bed, load, angle and path checks
        // on a fresh tick before permitting any hook operation.
        return true;
    }
    void finish(bool delivered=false) {
        if(marker.id) marker.update("",{},"blip_style_mission");
        if(!delivered && exists(target) && ((exists(unit) && IS_ENTITY_ATTACHED_TO_ENTITY(target,unit)) ||
           (exists(driver) && IS_ENTITY_ATTACHED_TO_ENTITY(target,driver)))) DETACH_ENTITY(target,TRUE,TRUE);
        if(!delivered && exists(unit)) for(auto body:collected) {
            if(exists(body) && IS_ENTITY_ATTACHED_TO_ENTITY(body,unit)) DETACH_ENTITY(body,TRUE,TRUE);
        }
        if((braced || (!medical() && phase==Phase::Approach)) && exists(unit))releaseBrakes();
        if(exists(driver)){
            if(vh::runtime.exists(blockAmbientEvents))vh::invoke<void>(blockAmbientEvents,driver,FALSE);
            // Releasing a halted driver without a new task leaves the
            // unloaded rig obstructing the lane after a failed approach.
            if(!medical() && phase==Phase::Approach && exists(unit) && !IS_ENTITY_DEAD(unit) &&
               !IS_PED_DEAD_OR_DYING(driver,FALSE) && GET_PED_IN_VEHICLE_SEAT(unit,-1)==driver){
                TASK_VEHICLE_DRIVE_WANDER(driver,unit,10.f,786603,FALSE);
                FlightDrive::keep(driver,true);
                fleetSample("Recovery / empty truck departure requested");
            }
            vh::invoke<void>(releaseEntity,&driver);
        }
        if(exists(unit)) SET_VEHICLE_AS_NO_LONGER_NEEDED(reinterpret_cast<Any>(&unit));
        // A request that never sent a truck keeps the marked vehicle for the next one.
        const bool sent=phase!=Phase::Idle;
        const auto kept=marked;const auto keptShift=markedShift;
        *this={};
        if(!sent){marked=kept;markedShift=keptShift;}
    }
    std::wstring cancel() {
        if(phase==Phase::Idle) return L"No recovery unit assigned.";
        if(phase==Phase::Depart) return L"The unit has the load and is already departing.";
        finish();return L"Recovery cancelled. Unit released.";
    }
    std::wstring request(Action action,Ped me,unsigned shiftId,Ped pinnedBody={},Vehicle pinnedVehicle={}) {
        if(phase!=Phase::Idle) return std::wstring(name())+L" already assigned. Cancel recovery to recall the unit.";
        if(!sameShift(shiftId) || !exists(me) || GET_INTERIOR_FROM_ENTITY(me)) return L"Request a recovery unit outside on duty.";
        service=action;
        rearPickup=false;
        if(!vh::runtime.spawn || !vh::runtime.spawnPed) return L"Recovery requires vehicle and crew spawning on this build.";
        for(auto id:{isVehicle,attached,releaseEntity,0x54F86920946442C7ull,0x6B68FAC1EAB5C3ADull,
            0xBE729DC69D64058Bull,0xBC7CEFEA7DA35C12ull,0x4071352C9B321629ull,0x61E3F9C208A4F29Dull,
            0x355B131B1FAD3E4Eull,0x8F49AC9944BF22DDull,0x62CC82FFB7FEBD6Aull,0x9A6288581D5D55D0ull,
            0x61CD95DFD9F4170Full,Responders::headingFromVector,0x5ACC207E04945AEFull,0x18AFB44582A4E077ull,
            0x7736AFC7CCE82124ull,0x6DEF2C9A2589560Cull})
            if(!vh::runtime.exists(id)) return L"Recovery crew or attachment interface unavailable on this build.";
        if(medical() && (!vh::runtime.exists(walkTo) || !vh::runtime.exists(0x5B6F41FD2C24319Eull) ||
           !vh::runtime.exists(0x05D67639D16BE4A0ull) || !vh::runtime.exists(0xB92F63573DF1AF55ull)))
            return L"Coroner crew movement unavailable on this build.";
        if(!medical() && (!vh::runtime.exists(bounds) || !vh::runtime.exists(0x4F1ED7B7E7660CD7ull) ||
           !vh::runtime.exists(0xD3651963B68394E5ull) || !vh::runtime.exists(0x5CE1AA79C886F927ull) ||
           !vh::runtime.exists(0xAEF704E212175383ull))) return L"Carrier deck measurement unavailable on this build.";
        const bool pinned=!medical() && (pinnedVehicle.valid() || (marked.valid() && markedShift==shiftId));
        if(medical() && pinnedBody.valid() && (!bodyAllowed(pinnedBody,me) || !closeTo(me,pinnedBody,15.f)))return L"Selected body changed or is out of reach.";
        Entity item=medical() && pinnedBody.valid()?pinnedBody:pinned?(pinnedVehicle.valid()?pinnedVehicle:marked):selectTarget(me);
        if(pinned){
            if(!exists(item) || !towable(item,me,true)){if(marked==item)marked={};return L"Marked vehicle unavailable. Mark a stationary vehicle again.";}
            if(!emptyVehicle(item))return L"Marked vehicle still occupied. Have everyone exit before recovery.";
            if(!closeTo(me,item,60.f))return L"Move within 60 m of the marked vehicle before requesting recovery.";
        }
        if(!item.valid())return medical()?L"Stand beside or aim at a deceased civilian outdoors.":L"Stand beside or aim at an empty, stationary civilian car or light truck.";
        if(vh::invoke<bool>(attached,item))return L"The recovery target is already attached to another entity.";
        origin=position(item);
        float heading=0;
        const auto model=medical()?coronerVan:wrecker;
        const auto workerKey=medical()?Responders::types[2].crew:operatorModel;
        if(!vh::invoke<bool>(0xD21824F5CAB09D98ull,model) || !vh::invoke<bool>(0x292E82253C0F6216ull,workerKey)) return L"The service vehicle or crew model is unavailable in this build.";
        FleetModel truck(model),worker(workerKey);
        if(!truck.wait(shiftId) || !worker.wait(shiftId) || !sameShift(shiftId) || PLAYER_PED_ID()!=me ||
           !authorizedTarget(item,me) || !closeTo(me,item,pinned?60.f:16.f) || distance(origin,position(item))>1.f)
            return L"Recovery dispatch cancelled. Check the scene and try again.";
        // A loading position is a destination, never a spawn point.
        if(!findApproach(item) && !loadingSpot(me,model,approach,heading,item)){
            // A lot need not have a road node in the winching bay. Stage at
            // the nearest entrance and validate the winch path on arrival.
            if(medical())return L"No clear loading area nearby.";
            float best=31.f;
            for(float radius:{12.f,24.f})for(const auto axis:Responders::directions){
                auto probe=Responders::roadOffset(origin,axis,radius);
                Vector3 point{};float course=0;
                if(!Responders::roadPoint(probe,point,course,14.f))continue;
                const float d=distance(point,origin);
                if(d<5.f || d>=best || std::abs(point.z-origin.z)>2.5f ||
                   !Responders::clearSpawn(point,2.1f) || distance(point,position(me))<3.f)continue;
                best=d;approach=point;heading=course;
            }
            if(best>=31.f)return L"No level bay at either end or clear road within 31 m.";
            fleetSample("Recovery / using nearest lot entrance / check winch path on arrival");
        }
        bool routed=medical() && Responders::roadStart(position(me),approach,start,heading,true) &&
                    clearStart(me,start) && distance(start,origin)>=35.f;
        // A front curb may belong to the opposite carriageway. A different
        // arrival node changes only the route, never the front loading bay.
        const auto primary=approach;
        constexpr unsigned passes=3;
        for(unsigned pass=0;!medical() && pass<passes;++pass){
            if(pass){
                fleetSample("Recovery / inbound traffic / resampling roads");
                vh::runtime.wait(500);
                if(!sameShift(shiftId) || PLAYER_PED_ID()!=me || !exists(me) || !exists(item) ||
                   !authorizedTarget(item,me) || vh::invoke<bool>(attached,item) ||
                   !closeTo(me,item,pinned?60.f:16.f) || distance(origin,position(item))>1.f)
                    return L"Recovery cancelled. The scene changed while waiting for traffic.";
            }
            approach=primary;
            bool traffic=false;
            DistantLane fallback,nearby;
            routed=truckStart(me,heading,fallback,nearby,traffic,pass+1==passes);
            if(!routed && vh::runtime.exists(0x05D67639D16BE4A0ull) && findApproach(item,true))
                routed=truckStart(me,heading,fallback,nearby,traffic,pass+1==passes);
            if(!routed && fallback.cost<10000.f){
                start=fallback.point;approach=fallback.destination;heading=fallback.heading;routed=true;
                fleetSample("Recovery / distant inbound lane / no offscreen approach");
            }else if(!routed && nearby.cost<10000.f){
                start=nearby.point;approach=nearby.destination;heading=nearby.heading;routed=true;
                fleetSample("Recovery / visible inbound fallback / no offscreen or distant lane");
            }
            if(routed || action!=Action::Tow || !traffic)break;
        }
        if(!routed)return medical()?L"No clear inbound road out of view. Try again from the roadside.":
            L"No safe truck spawn found on nearby roads. Retry dispatch shortly.";
        if(!vh::runtime.spawn(model,start,heading,&unit) || !exists(unit) || distance(position(unit),start)>9.f ||
           !IS_VEHICLE_SEAT_FREE(unit,-1)) {finish();return L"Service vehicle could not reach the approach road.";}
        if(vh::invoke<uint64_t>(modelOf,unit)!=model) {finish();return L"Recovery vehicle model did not match the request.";}
        if(!medical() && !configureWrecker()){
            finish();return action==Action::Tow?L"Tow arm unconfirmed. Vehicle left in place. Request a flatbed.":
                L"Recovery bed unavailable. No truck dispatched. Retry or include the log in a report.";
        }
        if((medical() && !configureVan()) || !sameShift(shiftId) || PLAYER_PED_ID()!=me ||
           !authorizedTarget(item,me) || !IS_VEHICLE_SEAT_FREE(unit,-1)){
            finish();return L"Recovery conditions changed during vehicle setup. Request cancelled.";
        }
        if(!vh::runtime.spawnPed(workerKey,GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(unit,{-2,0,0,0}),heading,&driver) || !exists(driver)) {
            finish();return L"Recovery operator unavailable.";
        }
        if(vh::invoke<uint64_t>(modelOf,driver)!=workerKey) {finish();return L"Recovery operator model did not match the request.";}
        if(vh::runtime.exists(blockAmbientEvents))vh::invoke<void>(blockAmbientEvents,driver,TRUE);
        SET_PED_INTO_VEHICLE(driver,unit,-1);
        for(int f=0;f<18 && exists(unit) && GET_PED_IN_VEHICLE_SEAT(unit,-1)!=driver;++f) vh::runtime.wait(0);
        if(!sameShift(shiftId) || !exists(unit) || GET_PED_IN_VEHICLE_SEAT(unit,-1)!=driver || !authorizedTarget(item,me)) {
            finish();return L"Recovery dispatch unconfirmed.";
        }
        if(!medical() && !bedFitted()){finish();return L"Recovery bed changed during setup. Request a new unit.";}
        target=item;officer=me;generation=shiftId;phase=Phase::Approach;
        lastUpdate=activeTime=GetTickCount64();deadline=activeTime+120000;
        mapAvailable=vh::runtime.exists(0x09692FFDAAB262ACull) && vh::runtime.exists(0xBF7F4C4E327D05E8ull) &&
            vh::runtime.exists(0xB8555AB50D3C3625ull) && vh::runtime.exists(0xF812ADA38B08B2CDull);

        routeToPickup(activeTime);
        if(mapAvailable)followTruck();
        logApproach("inbound");
        return std::wstring(name())+(mapAvailable?L" dispatched. Follow the service-unit blip.":L" dispatched. Watch the approach road.");
    }
    bool attachTo(Entity parent,Vector3 offset,Vector3 rotation={}) const {
        ATTACH_ENTITY_TO_ENTITY(target,parent,-1,offset,rotation,FALSE,FALSE,FALSE,TRUE,2);
        return IS_ENTITY_ATTACHED_TO_ENTITY(target,parent)!=FALSE;
    }
    bool clearWinchPath(Vector3 destination,float halfWidth) const {
        auto from=position(target);
        float dx=destination.x-from.x,dy=destination.y-from.y,r=std::hypot(dx,dy);
        if(!(r<=18.f && std::abs(destination.z-from.z)<3.f))return false;
        if(r<.75f)return true;
        constexpr uint64_t cast=0x5CE1AA79C886F927ull,read=0xAEF704E212175383ull;
        if(!vh::runtime.exists(cast) || !vh::runtime.exists(read))return false;
        const Vector3 side{-dy/r,dx/r,0};
        from.z+=.4f;destination.z+=.4f;
        std::array<int,3> rays{};
        size_t index=0;
        for(float across:{0.f,-halfWidth,halfWidth}){
            auto startRay=Responders::roadOffset(from,side,across),endRay=Responders::roadOffset(destination,side,across);
            rays[index]=vh::invoke<int>(cast,startRay,endRay,31,target,7);
            if(!rays[index++])return false;
        }
        for(int frame=0;frame<4;++frame){
            bool waitingForRay=false;
            for(auto& ray:rays){
                if(!ray)continue;
                alignas(16) uint64_t hit=0;alignas(16) Entity object{};alignas(16) std::array<float,8> at{},normal{};
                auto state=vh::invoke<unsigned>(read,ray,&hit,at.data(),normal.data(),&object,FALSE);
                if(state==1){waitingForRay=true;continue;}
                if(state!=2 || (hit && object!=unit))return false;
                ray=0;
            }
            if(!waitingForRay)return true;
            if(frame<3)vh::runtime.wait(0);
        }
        return false;
    }
    enum class LoadIssue { Deck, Alignment, Path };
    void retryLoad(Ped me,ULONGLONG now,const wchar_t* failure,LoadIssue issue=LoadIssue::Deck){
        Vector3 bay{};float heading=0;
        if(!alignmentRetry && parkAttempts<2 && loadingSpot(me,wrecker,bay,heading)){
            // An initial parking order does not use up the obstruction
            // retry if the path later becomes blocked at the chosen end.
            alignmentRetry=issue!=LoadIssue::Alignment;alignForLoad(bay,heading,now);
            reportUnit(std::wstring(name())+L" repositioning for a clear loading path.");
            return;
        }
        if(issue!=LoadIssue::Deck && bayRetries<3){
            if(!bayRetries)reportUnit(std::wstring(name())+(issue==LoadIssue::Path?
                L" waiting for the loading path to clear.":L" waiting for space at either end of the vehicle."));
            // Only retry before attachment. Remeasure all four points
            // rather than carrying a stale deck result into the next try.
            deckDeadline=0;deckRay=deckProbe=deckMisses=deckContacts=0;
            ++bayRetries;nextBayCheck=now+1000;return;
        }
        logApproach(alignmentRetry || parkAttempts>=2?"loading retry exhausted":"no usable loading bay");
        finish();reportUnit(failure);
    }
    bool measureDeck(Ped me,Vector3 carLow,Vector3 carHigh,Vector3 truckLow,Vector3 truckHigh,ULONGLONG now) {
        if(!deckDeadline)deckDeadline=now+3000;
        if(now>=deckDeadline){retryLoad(me,now,L"No level flatbed confirmed. Vehicle left in place. Request a tow truck.");return false;}
        const float y=truckLow.y*.45f;
        // Check both runners near both axles. Preserve in-flight probes
        // across ticks and limit synchronous work to one four-point pass.
        const float dx=std::clamp(-carLow.x*.65f,.4f,.85f);
        const float dy=std::clamp((rearPickup?carHigh.y:-carLow.y)*.55f,.7f,1.7f);
        for(int sample=0;sample<4;++sample){
            const float x=(deckProbe&1)?dx:-dx;
            const float row=y+((deckProbe&2)?dy:-dy);
            if(!deckRay){
                const auto top=GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(unit,{x,row,truckHigh.z+.5f,0});
                const auto bottom=GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(unit,{x,row,truckLow.z,0});
                deckRay=vh::invoke<int>(0x5CE1AA79C886F927ull,top,bottom,2,target,7);
            }
            if(!deckRay){deckContacts=deckMisses=0;return false;}
            alignas(16) uint64_t hit=0;alignas(16) Entity object{};alignas(16) std::array<float,8> at{},normal{};
            const auto result=vh::invoke<unsigned>(0xAEF704E212175383ull,deckRay,&hit,at.data(),normal.data(),&object,FALSE);
            if(result==1)return false;
            deckRay=0;
            deckProbe=(deckProbe+1)%4;
            if(result==2 && !hit){
                deckContacts=0;
                if(++deckMisses>=3)
                    retryLoad(me,now,L"No flatbed surface detected. Vehicle left in place. Request a tow truck.");
                return false;
            }
            deckMisses=0;
            if(result!=2 || object!=unit){deckContacts=0;return false;}
            bool supported=false;
            for(int stride:{1,2}){
                if(!(normal[2*stride]>.85f && normal[2*stride]<=1.01f))continue;
                const auto deck=GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(unit,{at[0],at[stride],at[2*stride],0});
                if(!(std::abs(deck.y-row)<.35f && std::abs(deck.x-x)<.25f &&
                     deck.z>truckLow.z && deck.z<truckHigh.z-.25f))continue;
                const float top=deckContacts?(std::max)(deckHeight,deck.z):deck.z;
                const float bottom=deckContacts?(std::min)(deckLowest,deck.z):deck.z;
                if(!(top-bottom<.15f))continue;
                deckHeight=top;deckLowest=bottom;
                supported=true;break;
            }
            if(!supported){deckContacts=0;return false;}
            if(++deckContacts==4){
                loadOffset={0,y,deckHeight-carLow.z+.03f,0};
                return true;
            }
        }
        return false;
    }
    bool levelOnCarrier() const {
        if(!IS_ENTITY_ATTACHED_TO_ENTITY(target,unit) || GET_PED_IN_VEHICLE_SEAT(unit,-1)!=driver || GET_ENTITY_SPEED(unit)>1.f)return false;
        auto center=position(target);
        if(!(distance(center,GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(unit,loadOffset))<.55f))return false;
        const auto localCenter=GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(unit,center);
        for(Vector3 axis:{Vector3{0,1,0,0},Vector3{0,0,1,0}}){
            const auto tip=GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(target,axis);
            const auto localTip=GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(unit,tip);
            const Vector3 expected{localCenter.x+axis.x,localCenter.y+(rearPickup?-axis.y:axis.y),localCenter.z+axis.z,0};
            if(!(distance(localTip,expected)<.18f) || (axis.z>0 && !(tip.z-center.z>.85f)))return false;
        }
        return true;
    }
    void verifyLoad(ULONGLONG now) {
        if(phase!=Phase::VerifyLoad){phase=Phase::VerifyLoad;deadline=now+2500;}
        if(levelOnCarrier())depart(now);
    }
    void winch(ULONGLONG now) {
        if(GET_ENTITY_SPEED(unit)>1.f || GET_PED_IN_VEHICLE_SEAT(unit,-1)!=driver || !IS_ENTITY_ATTACHED_TO_ENTITY(target,unit) ||
           (now>=nextPathCheck && !clearWinchPath(GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(unit,loadOffset),1.f))){
            finish();reportUnit(L"Winch stopped. Check the load and the space behind the truck.");return;
        }
        if(now>=nextPathCheck)nextPathCheck=now+200;
        const float t=std::clamp(float(now-winchTime)/float(winchLength),0.f,1.f);
        const auto blend=[&](float a,float b){return a+t*(b-a);};
        Vector3 offset{blend(initialOffset.x,loadOffset.x),blend(initialOffset.y,loadOffset.y),blend(initialOffset.z,loadOffset.z),0};
        const float endYaw=rearPickup?halfTurn:0.f;
        if(!attachTo(unit,offset,{0,0,endYaw+initialYaw*(1.f-t),0})){
            finish();reportUnit(L"Winch lost the vehicle.");return;
        }
        if(t>=1.f)verifyLoad(now);
    }
    void returnToVan(ULONGLONG now) {
        target=collected.back();
        phase=Phase::BoardVan;deadline=now+45000;lastProgress=now;
        CLEAR_PED_TASKS(driver,TRUE,FALSE);
        vh::invoke<void>(0xB92F63573DF1AF55ull,driver,unit,12000,-1,1.4f,1);
    }
    void depart(ULONGLONG now) {
        phase=Phase::Depart;deadline=now+120000;
        releaseBrakes();
        lastProgress=now;
        TASK_VEHICLE_DRIVE_WANDER(driver,unit,12.f,786603,FALSE);
        reportUnit(std::wstring(name())+L" loaded. Unit departing.");
    }
    void update(Ped me,bool duty,unsigned shiftId,ULONGLONG wall=GetTickCount64()) {
        if(!duty || markedShift!=shiftId)marked={};
        if(phase==Phase::Idle) return;
        if(!duty || shiftId!=generation || me!=officer) {finish(phase==Phase::Depart);return;}
        // Test 33: the pause menu suspended this 500 ms fiber for 171 s.
        // Keep every recovery deadline, route watchdog and winch step on
        // the same clock. Ignore an interruption longer than four ticks.
        const auto elapsed=wall-lastUpdate;
        lastUpdate=wall;
        if(elapsed<=2000)activeTime+=elapsed;
        else fleetSample("Recovery / update gap over 2 s / timers held");
        const auto now=activeTime;
        if(now<nextCheck) return;
        nextCheck=now+(phase==Phase::Winching?33:350);
        if(phase==Phase::VerifyLoad && now>=deadline){
            finish();reportUnit(L"Vehicle did not settle level on the carrier. Recovery cancelled.");return;
        }
        // Retain confirmed transfers when a later body despawns or cannot be reached.
        if(phase==Phase::WalkToBody && !collected.empty() && exists(me) && exists(unit) && exists(driver) &&
           !IS_PED_DEAD_OR_DYING(driver,FALSE) && !IS_ENTITY_DEAD(unit) &&
           (!exists(target) || now>=deadline || !bodyAllowed(target,me))){
            reportUnit(L"Coroner could not reach another casualty. Leaving with those collected.");
            returnToVan(now);return;
        }
        if(!exists(me) || !exists(unit) || !exists(driver) || !exists(target) || IS_PED_DEAD_OR_DYING(driver,FALSE) ||
           IS_ENTITY_DEAD(unit) || now>=deadline) {finish(phase==Phase::Depart && exists(unit) && GET_ENTITY_SPEED(unit)>1.f);reportUnit(L"Recovery ended without a confirmed removal.");return;}
        if(medical() && phase!=Phase::Depart)checkVan(now);
        if(mapAvailable)followTruck();
        if(phase==Phase::Depart) {
            if(medical() && std::any_of(collected.begin(),collected.end(),[&](Ped body){
                return !exists(body) || !IS_ENTITY_DEAD(body) || !IS_ENTITY_ATTACHED_TO_ENTITY(body,unit);
            })){
                finish();reportUnit(L"Coroner transfer interrupted. Check the remaining patients.");return;
            }
            if(medical()?!IS_ENTITY_DEAD(target):!emptyVehicle(target)) {
                if(GET_ENTITY_SPEED(unit)>1.f) {BRING_VEHICLE_TO_HALT(unit,4.f,2500,FALSE,FALSE);return;}
                finish();reportUnit(L"Recovery stopped. Target released at the vehicle.");return;
            }
            if(GET_PED_IN_VEHICLE_SEAT(unit,-1)!=driver || !IS_ENTITY_ATTACHED_TO_ENTITY(target,unit)) {finish();reportUnit(L"Recovery load lost. Check the scene.");return;}
            if(distance(position(unit),origin)>45.f && distance(position(target),position(unit))<12.f) {
                auto done=std::wstring(name())+L" cleared the scene with the load.";
                finish(true);reportUnit(std::move(done));
            } else if(now-lastProgress>=8000 && GET_ENTITY_SPEED(unit)<1.f) {
                FlightDrive::releaseControls(unit);
                TASK_VEHICLE_DRIVE_TO_COORD(driver,unit,start,12.f,0,GET_ENTITY_MODEL(unit),786603,4.f,0.f);
                lastProgress=now;
            }
            return;
        }
        if(phase==Phase::BoardVan){
            if(collected.empty() || std::any_of(collected.begin(),collected.end(),[&](Ped body){
                return !exists(body) || !IS_ENTITY_DEAD(body) || !IS_ENTITY_ATTACHED_TO_ENTITY(body,unit);
            })){finish();reportUnit(L"Coroner load changed before departure.");return;}
            if(GET_PED_IN_VEHICLE_SEAT(unit,-1)==driver){depart(now);return;}
            if(IS_VEHICLE_SEAT_FREE(unit,-1) && now-lastProgress>=9000){
                if(closeTo(driver,unit,5.f))SET_PED_INTO_VEHICLE(driver,unit,-1);
                else vh::invoke<void>(0xB92F63573DF1AF55ull,driver,unit,12000,-1,1.6f,1);
                lastProgress=now;
            }
            return;
        }
        if(!medical() && phase==Phase::Approach){
            const auto itemAt=position(target);
            const float drift=distance(itemAt,origin),speed=GET_ENTITY_SPEED(target);
            const bool taken=vh::invoke<bool>(attached,target);
            if(taken || !towable(target,me,false,false) || !(drift<=5.f)){
                logApproach(taken?"target attached":drift>5.f?"target moved":"target occupied or protected");
                finish();reportUnit(L"Recovery cancelled. Check that the marked vehicle is still empty and in place.");return;
            }
            // A parked vehicle can rock or roll slightly after a collision.
            // Do not load it while moving or silently switch to the next vehicle.
            if(!(speed<=1.f)){
                if(!movingSince)movingSince=now;
                if(now-movingSince<1800)return;
                logApproach("target moving");finish();reportUnit(L"Recovery cancelled. The marked vehicle is moving.");return;
            }
            movingSince=0;
        }else if(!authorizedTarget(target,me) || (phase==Phase::Approach && (vh::invoke<bool>(attached,target) || distance(position(target),origin)>5.f))) {
            finish();reportUnit(L"Recovery cancelled. The selected target changed.");return;
        }
        if((phase==Phase::VerifyLoad || (phase==Phase::Winching && (now>=nextPathCheck || now-winchTime>=winchLength))) && !bedFitted()){
            finish();reportUnit(L"Truck equipment changed during loading. Recovery stopped.");return;
        }
        if(phase==Phase::Winching){winch(now);return;}
        if(phase==Phase::VerifyLoad){verifyLoad(now);return;}
        if(phase==Phase::Approach) {
            if(GET_PED_IN_VEHICLE_SEAT(unit,-1)!=driver) {finish();reportUnit(L"Recovery driver lost the vehicle.");return;}
            if(!medical() && !bedFitted()){
                finish();reportUnit(L"Recovery truck lost its bed. Vehicle left in place. Request a new unit.");return;
            }
            const float range=distance(position(unit),position(target)),loadRange=medical()?16.f:10.f;
            const float speed=GET_ENTITY_SPEED(unit);
            const bool towing=!medical();
            if(correctingHook){
                if(correctHook(me,now))return;
                correctingHook=false;correctionSpent=true;releaseBrakes();
                if(alignUntil)alignUntil=now;
            }
            if(range<lastProgressRange-1.f){lastProgressRange=range;lastProgress=now;}
            // Before the last truck length is consumed, check the actual
            // available end. A clear, correctly oriented approach is unchanged.
            // The entry lane can be perpendicular to the load and then
            // turn head-on. Recheck after another 4 m of actual progress.
            if(service==Action::Tow && !redirected && !parking && !alignUntil &&
               range>14.f && range<=nextSurveyRange && speed>1.f &&
               GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(unit,position(target)).y>0){
                earlySurvey=true;
                nextSurveyRange=range-4.f;
                Vector3 bay{};float heading=0;
                if(loadingSpot(me,wrecker,bay,heading) &&
                   std::abs(std::remainder(GET_ENTITY_HEADING(unit)-heading,6.283185307f))>halfTurn*.6f){
                    alignForLoad(bay,heading,now);return;
                }
            }
            if(!parking && !alignUntil && range>(towing?22.f:32.f)){
                const float remaining=distance(position(unit),approach);
                if(towing && remaining<nearestWaypoint-1.f){nearestWaypoint=remaining;lastProgress=now;}
                if(speed>=.5f)stationarySince=0;
                else if(!stationarySince)stationarySince=now;
                // A moving truck on the wrong carriageway never trips a
                // stationary watchdog. Check radial progress from dispatch.
                // routeToPickup resets the minimum at each reroute. The
                // original spawn can be much nearer than a returning unit.
                const bool diverging=range>lastProgressRange+15.f;
                const unsigned waitForTraffic=towing && !approachRetries?3500u:8000u;
                if((stationarySince && now-stationarySince>=waitForTraffic) || now-lastProgress>=12000 ||
                   (diverging && now-routeIssued>=3000)){
                    logApproach(diverging?"moving away":"no progress");
                    // Test #8 stopped at the lot entrance 26 m from the
                    // load. The 22 m limit applies to the actual truck move.
                    if(speed<=.35f && range<=28.f && correctHook(me,now))return;
                    retryApproach(now);return;
                }
            }else if(!alignUntil)stationarySince=0;
            Vector3 truckLow{},truckHigh{};
            const bool lastHookBay=service==Action::Tow && parkAttempts==2;
            const float reach=lastHookBay && (alignUntil || parking)?16.f:14.f;
            const bool checkAlignment=towing && (alignUntil || range<=reach);
            if(checkAlignment && !dimensions(unit,truckLow,truckHigh)){
                finish();reportUnit(L"Recovery cannot verify the truck's size.");return;
            }
            // A truck can stop short of the exact waypoint and still have
            // the load directly behind it. Conversely an apparently small
            // heading error can place the load outside the bed's width.
            const bool inLine=checkAlignment && range<=reach &&
                behindTruck(GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(unit,position(target)),truckLow.y);
            if(verifyCorrection){
                verifyCorrection=false;
                if(!inLine || !(speed<=.5f && distance(position(unit),approach)<=.75f &&
                   std::abs(std::remainder(GET_ENTITY_HEADING(unit)-bayHeading,6.283185307f))<=.12f)){
                    logApproach("correction readback failed / retrying native parking");
                    releaseBrakes();parking=false;parkForLoad(now);return;
                }
                logApproach("hook bay correction confirmed");
            }
            // The flatbed can transfer directly onto a measured deck when
            // stopped beside the load. Do not interpolate across the cab.
            const bool parkStalled=speed<.5f && stationarySince && now-stationarySince>=4000;
            const bool direct=service==Action::Flatbed && !inLine && speed<=.5f && range<=loadRange &&
                (!alignmentRetry || !alignUntil || parkStalled || now>=alignUntil);
            if(alignUntil){
                // Prefer a real reverse on the first approach. On the last
                // attempt keep a usable angle instead of losing it again.
                if(turningOut && !(lastHookBay && inLine && speed<=1.f)){
                    if(sideApproach){
                        const auto here=position(unit);
                        if(distance(here,turnEntry)>3.f){
                            if(now<alignUntil)return;
                            if(correctHook(me,now))return;
                            logApproach("side entry missed / rerouting");retryApproach(now);return;
                        }
                        sideApproach=false;
                        if(!turnCorridor(here,pullAhead,(truckHigh.x-truckLow.x)*.5f+.35f)){
                            logApproach("turn path changed / rerouting");retryApproach(now);return;
                        }
                        // The turn often starts facing away from the exit.
                        // Give park the far point AND outgoing heading.
                        approachTask=212;alignUntil=now+14000;
                        vh::invoke<void>(TrafficStop::park,driver,unit,pullAhead,bayHeading,0,.12f,TRUE);
                        logApproach("side entry reached / turning away from load");return;
                    }
                    const auto delta=GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(unit,approach);
                    const auto load=GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(unit,position(target));
                    const auto error=std::abs(std::remainder(GET_ENTITY_HEADING(unit)-bayHeading,6.283185307f));
                    // The native park task can report success at the wrong
                    // heading. Only request the final park from behind.
                    // Anywhere on the surveyed stretch between the bay and pullAhead
                    // (keeping the old 3 m allowance past it). A park that stops
                    // short of pullAhead, e.g. before a parked van, is still in line.
                    if(speed<=1.f && -delta.y<distance(pullAhead,approach)+3.f && delta.y< -1.f &&
                       std::abs(delta.x)<1.5f && load.y<0 && error<.23f){
                        backToBay(now);return;
                    }
                    if(pullingThrough && (distance(position(unit),pullAhead)<3.f || now>=alignUntil)){
                        pullingThrough=false;approachTask=212;alignUntil=now+10000;
                        releaseBrakes();
                        vh::invoke<void>(TrafficStop::park,driver,unit,pullAhead,bayHeading,0,.12f,TRUE);
                        logApproach("road reached or timed out / aligning tail away from target");return;
                    }
                    if(now<alignUntil)return;
                    // Test #3 abandoned a moving turn at 2.8 m/s with
                    // the load already behind the truck. Give it one
                    // bounded window to settle before abandoning this end.
                    if(!turnExtended && speed>.5f && load.y<0 && error<hookHeadingLimit &&
                       distance(position(unit),approach)<6.f){
                        turnExtended=true;alignUntil=now+3000;
                        logApproach("finishing moving turn");return;
                    }
                    turningOut=false;
                    if(!inLine)logApproach("turn failed / looking for alternate bay");
                    if(!inLine && correctHook(me,now))return;
                }
                if(backing){
                    const auto delta=GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(unit,approach);
                    const float remaining=distance(position(unit),approach);
                    nearestReverse=(std::min)(remaining,nearestReverse);
                    if(speed>=.5f)stationarySince=0;
                    else if(!stationarySince)stationarySince=now;
                    if(remaining>nearestReverse+1.f || std::abs(delta.x)>2.f || delta.y>1.f ||
                       parkStalled || now>=alignUntil){
                        logApproach("reverse stalled or off course / handing back to park");
                        parkForLoad(now);return;
                    }
                    // The original forward overshoot guard would brake as
                    // soon as the rig entered winch range, up to 7 m early.
                    if(remaining>1.6f)return;
                    backing=false;
                    if(!inLine){parkForLoad(now);return;}
                    if(speed>1.f){
                        BRING_VEHICLE_TO_HALT(unit,1.f,2400,FALSE,FALSE);
                        nextBrake=now+1600;return;
                    }
                }
                if(!direct && (!inLine || speed>1.f)){
                    // A failed parking task can drive straight through the
                    // bay. Stop while the load is still behind the truck.
                    if(inLine && speed>1.f && now>=nextBrake &&
                       GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(unit,approach).y< -1.f){
                        BRING_VEHICLE_TO_HALT(unit,2.f,2400,FALSE,FALSE);
                        nextBrake=now+1600;
                    }
                    if(range>32.f && range>lastProgressRange+10.f){
                        logApproach("parking route diverged");
                        retryApproach(now);return;
                    }
                    if(speed>=.5f)stationarySince=0;
                    else if(!stationarySince)stationarySince=now;
                    if(approachTask==210){
                        if(distance(position(unit),approach)<=4.f || now>=alignUntil || parkStalled){
                            if(GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(unit,position(target)).y>0 &&
                               stageHookTurn(now))return;
                            parkForLoad(now);
                        }
                        return;
                    }
                    if(service==Action::Tow && approachTask==212 && !parkRefreshed && parkStalled &&
                       now>=parkStarted+3000 && now<alignUntil && custodyTaskState(driver,212)==8){
                        parkRefreshed=true;
                        const auto until=alignUntil;
                        logApproach("failed park / refreshing driver task");
                        parkForLoad(now);alignUntil=until;return;
                    }
                    if(service==Action::Tow && !inLine && !turnTried && now>=parkStarted+2500 &&
                       distance(position(unit),approach)<3.f &&
                       (parkStalled || now>=parkStarted+7000) && stageHookTurn(now))return;
                    const bool stuck=parkAttempts==1 && parkStalled;
                    if(!stuck && now<alignUntil)return;
                    if(!inLine && correctHook(me,now))return;
                    Vector3 bay{};float heading=0;
                    if(parkAttempts<2 && loadingSpot(me,wrecker,bay,heading)){
                        logApproach(stuck?"park stalled":"park timed out");
                        alignForLoad(bay,heading,now);return;
                    }
                    if(now<alignUntil){stationarySince=now;return;}
                    logApproach("park timed out");
                    finish();reportUnit(L"Recovery driver could not align. Clear a straight approach and request again.");return;
                }
                if(!direct)logApproach(rearPickup?"rear pickup aligned":"front pickup aligned");
                alignUntil=0;turningOut=false;parking=true;
            }
            const bool stalled=range<=32.f && now-lastProgress>=5500 && distance(position(unit),start)>=5.f;
            // Don't brake next to the target or nose-first. Give the driver
            // a through destination while it can still steer into position.
            const bool pullThrough=range<=14.f && speed>1.f && !inLine;
            const bool atEntrance=range<=32.f && distance(position(unit),approach)<4.f && range>loadRange;
            if((stalled || pullThrough || atEntrance) && towing && !redirected && !parking && !inLine && !direct){
                Vector3 bay{};float heading=0;
                if(loadingSpot(me,vh::invoke<uint64_t>(modelOf,unit),bay,heading)){
                    alignForLoad(bay,heading,now);
                    reportUnit(rearPickup?L"Front blocked. Recovery driver is lining up behind the vehicle.":
                                          L"Recovery driver is lining up with the front of the vehicle.");return;
                }
                if(stalled && range>loadRange){retryApproach(now);return;}
            }
            if(!slowed && range<=30.f && vh::runtime.exists(TrafficStop::cruiseSpeed)){
                vh::invoke<void>(TrafficStop::cruiseSpeed,driver,4.f);slowed=true;
            }
            nearestApproach=(std::min)(nearestApproach,range);
            const bool passed=nearestApproach<loadRange+4.f && range>nearestApproach+1.f && range<loadRange+10.f;
            const bool curbTransfer=stalled && (medical() || range<=22.f) &&
                std::abs(position(unit).z-origin.z)<2.8f;
            if(range<=loadRange || passed || curbTransfer || inLine)parking=true;
            if(!parking)return;
            if(speed>1.f) {
                // Keep braking even if the truck crosses the loading radius between two samples.
                if(now>=nextBrake){
                    BRING_VEHICLE_TO_HALT(unit,std::clamp(speed*.7f,2.f,9.f),2400,FALSE,FALSE);
                    nextBrake=now+1600;
                }
                return;
            }
            if(range>loadRange && !curbTransfer && !inLine){
                if(repositioned){finish();reportUnit(L"Recovery could not park beside the target.");return;}
                repositioned=true;parking=false;nextBrake=0;nearestApproach=100000.f;
                releaseBrakes();lastProgress=routeIssued=now;lastProgressRange=range;
                if(towing)driveTruck(approach,3.f,0x02800002,1.f,1.f);
                else TASK_VEHICLE_DRIVE_TO_COORD(driver,unit,approach,3.f,0,GET_ENTITY_MODEL(unit),786603,1.5f,0.f);
                return;
            }
            holdForLoading();
            if(medical()) {
                TASK_LEAVE_VEHICLE(driver,unit,0,{},0,0);nextExit=now+6000;
                phase=Phase::WalkToBody;deadline=now+45000;return;
            }
            if(now<nextBayCheck)return;
            Vector3 low{},high{};
            if(!dimensions(target,low,high) || (!checkAlignment && !dimensions(unit,truckLow,truckHigh))) {finish();reportUnit(L"Recovery cannot verify this vehicle's size.");return;}
            // Hook lifts and gradual winching require the target behind
            // the rig. A direct flatbed transfer checks deck ownership.
            initialOffset=GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(unit,position(target));
            if(!direct && !behindTruck(initialOffset,truckLow.y)){
                retryLoad(me,now,L"No clear approach. Leave space at the front or rear of the marked vehicle.",LoadIssue::Alignment);return;
            }
            if(service==Action::Tow){
                // Keep the towed car level just behind the wheel lift. Both offsets
                // are local to the same truck, including on sloping roads.
                loadOffset={0,truckLow.y-(rearPickup?-low.y:high.y)-.35f,truckLow.z-low.z+.10f,0};
            }else if(!measureDeck(me,low,high,truckLow,truckHigh,now))return;
            {
                if(!clearWinchPath(GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(unit,loadOffset),.5f*(high.x-low.x))){
                    retryLoad(me,now,L"Loading path blocked. Clear space around the truck and request again.",LoadIssue::Path);return;
                }
                const float endYaw=rearPickup?halfTurn:0.f;
                if(direct){
                    // The clearance rays can span several frames. Recheck
                    // the original load and driver before changing anything.
                    if(!exists(unit) || !exists(driver) || GET_PED_IN_VEHICLE_SEAT(unit,-1)!=driver ||
                       !bedFitted() || !towable(target,me) || vh::invoke<bool>(attached,target) ||
                       !(GET_ENTITY_SPEED(unit)<=.5f && distance(position(unit),position(target))<=loadRange)){
                        finish();reportUnit(L"Flatbed transfer cancelled. The load or truck changed.");return;
                    }
                    if(!attachTo(unit,loadOffset,{0,0,endYaw,0})){
                        finish();reportUnit(L"Flatbed could not secure the vehicle.");return;
                    }
                    logApproach("direct flatbed transfer / verifying deck position");
                    phase=Phase::VerifyLoad;deadline=now+2500;return;
                }
                // A pending clearance ray can yield to traffic or a passenger
                // entering the target. Do not attach on stale eligibility.
                if(service==Action::Tow && (!sameShift(generation) || !exists(unit) || !exists(driver) ||
                   GET_PED_IN_VEHICLE_SEAT(unit,-1)!=driver || !bedFitted() || !exists(target) ||
                   !towable(target,me) || vh::invoke<bool>(attached,target) || !(GET_ENTITY_SPEED(unit)<=1.f) ||
                   !behindTruck(GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(unit,position(target)),truckLow.y))){
                    finish();reportUnit(L"Hook pickup cancelled. Vehicle or crew changed during clearance check.");return;
                }
                initialYaw=std::remainder(GET_ENTITY_HEADING(target)-GET_ENTITY_HEADING(unit)-endYaw,6.283185307f);
                if(!attachTo(unit,initialOffset,{0,0,endYaw+initialYaw,0})){finish();reportUnit(L"Winch could not secure the target.");return;}
                logApproach(rearPickup?"winching rear first":"winching front first");
                phase=Phase::Winching;winchTime=now;winchLength=ULONGLONG(std::clamp(distance(initialOffset,loadOffset)*550.f,1100.f,7000.f));
                nextCheck=now+33;deadline=now+winchLength+4000;
                reportUnit(service==Action::Tow?L"Operator connecting vehicle behind tow truck.":L"Recovery operator winching the vehicle aboard.");return;
            }
        }
        // Seat release, feet on the ground and the streamed outfit can become ready on different frames.
        if(GET_PED_IN_VEHICLE_SEAT(unit,-1)==driver){
            if(now>=nextExit){TASK_LEAVE_VEHICLE(driver,unit,0,{},0,0);nextExit=now+6000;}
            return;
        }
        if(GET_VEHICLE_PED_IS_USING(driver,FALSE).valid() || !IS_PED_ON_FOOT(driver))return;
        const bool carrierVisible=(!vh::runtime.exists(0x805BFB3500369134ull) || vh::invoke<bool>(0x805BFB3500369134ull,driver)) &&
            (!vh::runtime.exists(0xB050D415E44AFE9Dull) || vh::invoke<int>(0xB050D415E44AFE9Dull,driver)>0);
        if(!carrierVisible){
            if(vh::runtime.exists(0x37B27ED0E86B4B03ull))vh::invoke<void>(0x37B27ED0E86B4B03ull,driver,TRUE);
            if(vh::runtime.exists(0xB88626548BB4610Bull))vh::invoke<void>(0xB88626548BB4610Bull,driver);
        }
        if(!carrierVisible || (vh::runtime.exists(0x273014C35F437051ull) && !vh::invoke<bool>(0x273014C35F437051ull,driver))){
            if(phase==Phase::CarryToVan && !carryPaused){
                vh::invoke<void>(0x126CE6A66E641EC1ull,driver,45000);carryPaused=true;
            }
            return;
        }
        if(carryPaused){carryPaused=false;lastProgress=0;}
        const auto feet=position(driver);
        float floor=0;
        if(ground(feet,floor) && feet.z<floor-.2f && vh::runtime.exists(0x6188D2D66A786EC4ull)){
            vh::invoke<bool>(0x6188D2D66A786EC4ull,driver,TRUE);
            walkIssued=false;lastProgress=0;return;
        }
        if(phase==Phase::WalkToBody) {
            if(!closeTo(driver,target,2.1f)) {
                if(!walkIssued || now-lastProgress>=6500) {
                    vh::invoke<void>(walkTo,driver,target,35000,1.35f,1.2f);
                    walkIssued=true;lastProgress=now;
                }
                return;
            }
            if(!attachTo(driver,{0,.45f,.32f,0},{0,0,0,0})) {finish();reportUnit(L"Coroner could not collect the body.");return;}
            phase=Phase::CarryToVan;deadline=now+45000;lastProgress=now;
            vh::invoke<void>(walkTo,driver,unit,35000,2.f,1.f);return;
        }
        if(!IS_ENTITY_ATTACHED_TO_ENTITY(target,driver)) {finish();reportUnit(L"Coroner lost the body during transfer.");return;}
        if(!closeTo(driver,unit,4.f)) {
            if(now-lastProgress>=6500) {
                vh::invoke<void>(walkTo,driver,unit,35000,2.f,1.f);lastProgress=now;
            }
            return;
        }
        if(!IS_VEHICLE_SEAT_FREE(unit,-1)) {finish();reportUnit(L"Coroner van is occupied. Transfer cancelled.");return;}
        DETACH_ENTITY(target,TRUE,TRUE);
        if(!attachTo(unit,{collected.size()%2?.38f:-.38f,-1.4f,.35f,0},{0,0,0,0})) {finish();reportUnit(L"Coroner could not secure the body in the van.");return;}
        collected.push_back(target);
        const Ped remaining=nextBody(me);
        if(remaining.valid()){
            target=remaining;phase=Phase::WalkToBody;walkIssued=false;deadline=now+45000;
            reportUnit(L"Coroner returning for another casualty.");return;
        }
        reportUnit(L"Coroner finished collection. Returning to the van.");
        returnToVan(now);
    }
};
