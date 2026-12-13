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
    bool mapAvailable=false,walkIssued=false,carryPaused=false;
    bool slowed=false,parking=false,repositioned=false;
    ULONGLONG nextBrake=0,nextExit=0;
    float nearestApproach=100000.f;
    bool redirected=false,alignmentRetry=false;
    unsigned approachRetries=0,parkAttempts=0;
    ULONGLONG stationarySince=0,routeIssued=0,movingSince=0;
    float initialRange=0;
    float bayHeading=0;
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
        // possiblePresets describes the *current* kit. The stock box kit
        // omits this preset, so request the catalogued Yankee variant directly.
        if(!bedFitted() && vh::runtime.exists(applyFactoryPreset))
            vh::invoke<void>(applyFactoryPreset,unit,uint64_t(hook?hookPreset:recoveryPreset));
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
        if(settled()){
            fleetSample(hook?"Recovery / Yankee / 1F527E9A / tow arm verified":"Recovery / Yankee / truckbed E5AD64B7 verified");return true;
        }
        if(!correctWrecker())return false;
        const auto old=vh::invoke<unsigned>(getPart,unit,bedSlot);
        if(hook){
            char detail[128];
            sprintf_s(detail,"Recovery / Yankee / preset C9BD063C / bed %08X / tow arm unconfirmed",old);
            fleetSample(detail);return false;
        }
        // Only change an identified stock bed on this newly created truck.
        if((old==0x1f527e9au || old==0x68a0f7a2u) && vh::runtime.exists(itemSlot) &&
           vh::runtime.exists(removePart) && vh::runtime.exists(installPart) &&
           vh::invoke<unsigned>(itemSlot,old)==bedSlot && vh::invoke<unsigned>(itemSlot,recoveryBed)==bedSlot){
            vh::invoke<void>(removePart,unit,old);
            vh::invoke<void>(installPart,unit,recoveryBed,FALSE);
            if(settled()){
                fleetSample("Recovery / Yankee / replacement truckbed E5AD64B7 verified");return true;
            }
            if(correctWrecker() && !vh::invoke<unsigned>(getPart,unit,bedSlot))
                vh::invoke<void>(installPart,unit,old,FALSE);
        }
        char detail[128];
        sprintf_s(detail,"Recovery / Yankee / preset 689467FE / bed %08X / dispatch refused",old);
        fleetSample(detail);
        return false;
    }
    bool medical() const {return service==Action::Coroner;}
    bool assignedPatient(Entity item) const {
        return item.valid() && item==medicalScene.patient && medicalScene.assignment &&
            medicalScene.assignmentFor(medicalScene.generation)==medicalScene.assignment;
    }
    const wchar_t* name() const {return medical()?L"Coroner":service==Action::Tow?L"Rear tow":L"Flatbed";}
    static bool emptyVehicle(Vehicle v) {
        if(!exists(v) || !vh::invoke<bool>(isVehicle,v)) return false;
        const int count=GET_VEHICLE_MAX_NUMBER_OF_PASSENGERS(v);
        if(count<0 || count>64) return false;
        for(int seat=-1;seat<count;++seat) if(GET_PED_IN_VEHICLE_SEAT(v,seat).valid()) return false;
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
    bool towable(Vehicle item,Ped me,bool occupiedOK=false,bool checkSpeed=true) const {
        if(!exists(item) || !vh::invoke<bool>(isVehicle,item) || item==unit || item==lastFleetCar || item==reservedTransportCar() ||
           item==GET_VEHICLE_PED_IS_USING(me,TRUE) || GET_INTERIOR_FROM_ENTITY(item) ||
           (IS_ENTITY_A_MISSION_ENTITY(item) && item!=incidentVehicle) ||
           (!occupiedOK && !emptyVehicle(item)) || (checkSpeed && phase!=Phase::Winching && phase!=Phase::VerifyLoad && GET_ENTITY_SPEED(item)>1.f))return false;
        Vector3 lo{},hi{};
        return dimensions(item,lo,hi) && hi.y-lo.y<=6.5f && hi.x-lo.x<=3.f && hi.z-lo.z<=3.2f;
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
        if(exists(trafficStop.vehicle) && closeTo(me,trafficStop.vehicle,8.f) && towable(trafficStop.vehicle,me,true))return trafficStop.vehicle;
        Vehicle best{};float limit=7.f;
        for(auto car:transportCandidates(me,position(me))){
            if(!exists(car))continue;
            const float d=distance(position(me),position(car));
            if(d<limit && towable(car,me,true)){best=car;limit=d;}
        }
        // Only use confirmed handles. The old vacant-car lookup faulted in Test 11.
        return best;
    }
    std::wstring mark(Ped me,unsigned shiftId,Vehicle pinned={},bool contextual=false){
        if(!sameShift(shiftId) || phase!=Phase::Idle)return L"Finish the current recovery first.";
        const auto pick=contextual?pinned:markCandidate(me);
        if(!exists(pick) || !closeTo(me,pick,15.f) || !towable(pick,me,true))return L"Stand beside or aim at a stationary civilian car or light truck.";
        marked=pick;markedShift=shiftId;
        return emptyVehicle(marked)?L"Vehicle marked. Choose rear tow or load onto flatbed.":L"Vehicle marked. Have all occupants exit before requesting recovery.";
    }
    bool bodyAllowed(Entity item,Ped me) const {
        if(!exists(item) || item==unit || item==me || item==storyPed || item==pickupPassenger || !IS_ENTITY_A_PED(item) ||
           GET_INTERIOR_FROM_ENTITY(item) || !IS_PED_HUMAN(item) || IS_PED_A_PLAYER(item) || !IS_ENTITY_DEAD(item))return false;
        if(IS_ENTITY_A_MISSION_ENTITY(item) && ((!assignedPatient(item) && item!=suspect &&
           std::find(incidentPeds.begin(),incidentPeds.end(),item)==incidentPeds.end()) ||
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
        for(auto ped:incidentPeds) consider(ped);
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
            for(auto item:incidentPeds) consider(item);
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
    bool truckStart(Ped me,float& heading) {
        // A nearby road can be across a median, on a bridge, or outbound.
        // Require an inbound lane with a continuing segment toward the pickup.
        const auto officerAt=position(me);
        float best=10000.f;
        for(float radius:{45.f,61.f})for(auto axis:Responders::directions){
            Vector3 point{};float lane=0;bool directional=false;
            if(!Responders::roadPoint(Responders::roadOffset(approach,axis,radius),point,lane,16.f,&directional))continue;
            const float dx=approach.x-point.x,dy=approach.y-point.y,r=std::hypot(dx,dy);
            if(r<35.f || r>72.f || distance(point,origin)<35.f || distance(point,origin)>75.f ||
               std::abs(point.z-approach.z)>3.f || distance(officerAt,point)<35.f ||
               vh::invoke<bool>(0x05D67639D16BE4A0ull,point,6.f) || !clearStart(me,point))continue;
            const float toward=std::atan2(-dx,dy);
            const float turn=directional?std::abs(std::remainder(lane-toward,6.283185307f)):0.f;
            if(!(turn<=1.05f))continue;
            const Vector3 midpoint{point.x+.5f*dx,point.y+.5f*dy,(point.z+approach.z)*.5f,0};
            Vector3 road{};float course=0;bool onLane=false;
            if(!Responders::roadPoint(midpoint,road,course,10.f,&onLane) ||
               std::abs(road.z-midpoint.z)>1.8f ||
               (onLane && std::abs(std::remainder(course-toward,6.283185307f))>1.22f))continue;
            const float cost=r+turn*24.f+distance(road,midpoint)*2.f+(directional && onLane?0.f:16.f);
            if(cost<best){best=cost;start=point;heading=directional?lane:toward;}
        }
        return best<10000.f;
    }
    bool findApproach(Entity item) {
        constexpr Vector3 offsets[]{{0,6},{0,-6},{6,0},{-6,0},{4,4},{-4,4},{4,-4},{-4,-4}};
        for(auto offset:offsets) {
            const auto nearEnd=GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(item,offset);
            float heading=0;
            if(!Responders::roadPoint(nearEnd,approach,heading,10.f)) continue;
            const auto range=distance(origin,approach);
            if(range>=3.f && range<=(medical()?13.f:8.f) && std::abs(origin.z-approach.z)<3.f) return true;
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
    bool loadingSpot(Ped me,uint64_t model,Vector3& p,float& heading) const {
        Vector3 lo{},hi{};
        if(!vh::runtime.exists(bounds) || !modelDimensions(model,lo,hi))return false;
        const auto officerPos=position(me);
        const float width=(hi.x-lo.x)*.5f;
        // Prefer a short move along the current lane, including streets at
        // arbitrary angles. Validate candidates in order so a clear first
        // choice costs just one ground/occupancy sweep.
        const bool arriving=exists(unit);
        const auto here=arriving?position(unit):origin;
        const auto yaw=arriving?GET_ENTITY_HEADING(unit):0.f;
        const Vector3 forward{-std::sin(yaw),std::cos(yaw),0};
        struct Choice{Vector3 center,axis;float cost;};
        std::array<Choice,2*(std::size(Responders::directions)+1)> choices{};size_t count=0;
        auto consider=[&](Vector3 axis,float gap){
            const auto center=Responders::roadOffset(origin,axis,-lo.y+gap);
            if(parkAttempts && distance(center,approach)<3.f)return;
            const float turn=1.f-(axis.x*forward.x+axis.y*forward.y);
            const float cost=arriving?distance(center,here)+8.f*turn+(turn>.001f?4.f:0.f):float(count);
            if(std::isfinite(cost))choices[count++]={center,axis,cost};
        };
        for(float gap:{4.f,5.5f}){
            if(arriving)consider(forward,gap);
            for(auto axis:Responders::directions)consider(axis,gap);
        }
        std::sort(choices.begin(),choices.begin()+count,[](const Choice& a,const Choice& b){return a.cost<b.cost;});
        for(size_t index=0;index<count;++index){
            auto center=choices[index].center;
            const auto axis=choices[index].axis;
            if(distance(center,officerPos)<3.5f || !ground(center,center.z) || GET_INTERIOR_AT_COORDS(center))continue;
            bool clear=true;
            const Vector3 side{axis.y,-axis.x,0};
            for(float along=lo.y+.5f;along<hi.y && clear;along+=2.f){
                auto cross=Responders::roadOffset(center,axis,along);
                for(float edge:{-.75f,.75f}){
                    const auto tyre=Responders::roadOffset(cross,side,width*edge);float floor=0;
                    if(!ground(tyre,floor) || std::abs(floor-center.z)>.55f){clear=false;break;}
                }
                cross.z+=1.3f;
                if(distance(cross,officerPos)<2.1f || vh::invoke<bool>(Responders::occupiedAt,cross,width+.35f,FALSE,TRUE,TRUE,TRUE,FALSE,unit,FALSE))clear=false;
            }
            if(!clear)continue;
            heading=vh::invoke<float>(Responders::headingFromVector,axis.x,axis.y);
            if(!std::isfinite(heading))continue;
            center.z+=.35f;p=center;return true;
        }
        return false;
    }
    void logApproach(const char* reason) const {
        const auto offset=GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(unit,position(target));
        char detail[196];
        sprintf_s(detail,"Recovery / %s / route retries %u parks %u / target local %.1f %.1f %.1f / destination %.1fm / speed %.1f",
                  reason,approachRetries,parkAttempts,offset.x,offset.y,offset.z,distance(position(unit),approach),GET_ENTITY_SPEED(unit));
        fleetSample(detail);
    }
    void releaseBrakes() const {
        if(vh::runtime.exists(0x0225E7D183F9CCF4ull))vh::invoke<void>(0x0225E7D183F9CCF4ull,unit);
        if(vh::runtime.exists(PriorityScene::handbrake))vh::invoke<void>(PriorityScene::handbrake,unit,FALSE);
    }
    void routeToPickup(ULONGLONG now){
        releaseBrakes();
        lastProgressRange=nearestApproach=distance(position(unit),origin);
        lastProgress=routeIssued=now;
        stationarySince=nextBrake=alignUntil=0;
        parking=slowed=redirected=false;
        TASK_VEHICLE_DRIVE_TO_COORD(driver,unit,approach,12.f,0,GET_ENTITY_MODEL(unit),786603,2.f,0.f);
    }
    void followTruck(){
        const auto p=position(unit);
        // Update a confirmed marker in place. Recreating it every few metres
        // can leave the last coordinate behind as removal waits for the HUD.
        constexpr uint64_t moveBlip=0x1DC2B631B0098B0Aull;
        if(marker.id && DOES_BLIP_EXIST(marker.id) && distance(marker.markedAt,p)>.25f &&
           vh::runtime.exists(moveBlip) && vh::invoke<bool>(moveBlip,marker.id,p))marker.markedAt=p;
        marker.update(service==Action::Tow?"Rear tow":"Flatbed",p,"blip_style_mission",false,"blip_car",true);
    }
    void retryApproach(ULONGLONG now) {
        if(approachRetries>=2){
            logApproach("approach stalled");
            finish();reportUnit(L"Recovery truck blocked after two reroutes. Clear the approach road and request again.");return;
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
               std::abs(point.z-origin.z)>2.5f || !Responders::clearSpawn(point,2.1f))continue;
            const float turn=lane?std::abs(std::remainder(heading-std::atan2(here.x-point.x,point.y-here.y),6.283185307f)):0.f;
            const float d=distance(point,here)+.7f*distance(point,origin)+turn*12.f;
            if(d<cost){best=point;cost=d;}
        }
        approach=best;++approachRetries;
        routeToPickup(now);
        logApproach(cost<100000.f?"alternate road":"restart route");
    }
    bool behindTruck(Vector3 offset,float rear) const {
        return offset.y<=rear+.5f && std::abs(offset.x)<=2.f &&
               distance(GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(unit,offset),position(target))<=1.f;
    }
    void alignForLoad(Vector3 bay,float heading,ULONGLONG now) {
        approach=bay;bayHeading=heading;redirected=true;parking=false;
        deckDeadline=0;deckRay=deckProbe=deckMisses=deckContacts=0;nextBrake=0;
        nearestApproach=lastProgressRange=10000.f;lastProgress=now;
        releaseBrakes();
        ++parkAttempts;alignUntil=now+18000;
        logApproach("parking rear to load");
        if(vh::runtime.exists(TrafficStop::park)){
            // The rear must face the load. A coordinate alone lets the truck stop nose-in.
            vh::invoke<void>(TrafficStop::park,driver,unit,approach,bayHeading,1,1.4f,TRUE);
        }else TASK_VEHICLE_DRIVE_TO_COORD(driver,unit,approach,3.f,0,GET_ENTITY_MODEL(unit),786603,1.5f,0.f);
    }
    void finish(bool delivered=false) {
        if(marker.id) marker.update("",{},"blip_style_mission");
        if(!delivered && exists(target) && ((exists(unit) && IS_ENTITY_ATTACHED_TO_ENTITY(target,unit)) ||
           (exists(driver) && IS_ENTITY_ATTACHED_TO_ENTITY(target,driver)))) DETACH_ENTITY(target,TRUE,TRUE);
        if(!delivered && exists(unit)) for(auto body:collected) {
            if(exists(body) && IS_ENTITY_ATTACHED_TO_ENTITY(body,unit)) DETACH_ENTITY(body,TRUE,TRUE);
        }
        if(medical() && exists(unit) && parking && vh::runtime.exists(PriorityScene::handbrake))
            vh::invoke<void>(PriorityScene::handbrake,unit,FALSE);
        if(exists(driver)){
            if(vh::runtime.exists(blockAmbientEvents))vh::invoke<void>(blockAmbientEvents,driver,FALSE);
            vh::invoke<void>(releaseEntity,&driver);
        }
        if(exists(unit)) SET_VEHICLE_AS_NO_LONGER_NEEDED(reinterpret_cast<Any>(&unit));
        *this={};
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
        if(!findApproach(item) && !loadingSpot(me,model,approach,heading)){
            // A lot need not have a road node in the winching bay. Stage at
            // the nearest entrance and validate the winch path on arrival.
            if(medical())return L"No clear loading area nearby.";
            float best=21.f;
            for(const auto axis:Responders::directions){
                auto probe=Responders::roadOffset(origin,axis,12.f);
                Vector3 point{};float course=0;
                if(!Responders::roadPoint(probe,point,course,14.f))continue;
                const float d=distance(point,origin);
                if(d<5.f || d>=best || std::abs(point.z-origin.z)>2.5f ||
                   !Responders::clearSpawn(point,2.1f) || distance(point,position(me))<3.f)continue;
                best=d;approach=point;heading=course;
            }
            if(best>=21.f)return L"No accessible road or level loading bay within 21 m.";
            fleetSample("Recovery / using nearest lot entrance / check winch path on arrival");
        }
        const bool routed=medical()?(Responders::roadStart(position(me),approach,start,heading,true) &&
                          clearStart(me,start) && distance(start,origin)>=35.f):truckStart(me,heading);
        if(!routed)return L"No clear inbound road out of view. Try again from the roadside.";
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
        target=item;officer=me;generation=shiftId;phase=Phase::Approach;deadline=GetTickCount64()+120000;
        mapAvailable=vh::runtime.exists(0x09692FFDAAB262ACull) && vh::runtime.exists(0xBF7F4C4E327D05E8ull) &&
            vh::runtime.exists(0xB8555AB50D3C3625ull) && vh::runtime.exists(0xF812ADA38B08B2CDull);

        if(medical())TASK_VEHICLE_DRIVE_TO_COORD(driver,unit,approach,10.f,0,GET_ENTITY_MODEL(unit),786603,3.f,0.f);
        else {
            initialRange=distance(position(unit),origin);
            routeToPickup(GetTickCount64());
            if(mapAvailable)followTruck();
            logApproach("inbound");
        }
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
    void retryLoad(Ped me,ULONGLONG now,const wchar_t* failure){
        Vector3 bay{};float heading=0;
        if(!alignmentRetry && parkAttempts<2 && loadingSpot(me,wrecker,bay,heading)){
            alignmentRetry=true;alignForLoad(bay,heading,now);
            reportUnit(std::wstring(name())+L" repositioning for a clear loading path.");
            return;
        }
        logApproach(alignmentRetry || parkAttempts>=2?"loading retry exhausted":"no usable loading bay");
        finish();reportUnit(failure);
    }
    bool measureDeck(Ped me,Vector3 carLow,Vector3 truckLow,Vector3 truckHigh,ULONGLONG now) {
        if(!deckDeadline)deckDeadline=now+3000;
        if(now>=deckDeadline){retryLoad(me,now,L"No level flatbed confirmed. Vehicle left in place. Request rear tow.");return false;}
        const float y=truckLow.y*.45f;
        // Check both runners near both axles. Preserve in-flight probes
        // across ticks and limit synchronous work to one four-point pass.
        const float dx=std::clamp(-carLow.x*.65f,.4f,.85f);
        const float dy=std::clamp(-carLow.y*.55f,.7f,1.7f);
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
                    retryLoad(me,now,L"No flatbed surface detected. Vehicle left in place. Request rear tow.");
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
            const Vector3 expected{localCenter.x+axis.x,localCenter.y+axis.y,localCenter.z+axis.z,0};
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
        if(!attachTo(unit,offset,{0,0,initialYaw*(1.f-t),0})){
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
        if(vh::runtime.exists(0x0225E7D183F9CCF4ull)) vh::invoke<void>(0x0225E7D183F9CCF4ull,unit);
        if(vh::runtime.exists(PriorityScene::handbrake)) vh::invoke<void>(PriorityScene::handbrake,unit,FALSE);
        lastProgress=now;
        TASK_VEHICLE_DRIVE_WANDER(driver,unit,12.f,786603,FALSE);
        reportUnit(std::wstring(name())+L" loaded. Unit departing.");
    }
    void update(Ped me,bool duty,unsigned shiftId) {
        if(!duty || markedShift!=shiftId)marked={};
        if(phase==Phase::Idle) return;
        const auto now=GetTickCount64();
        if(!duty || shiftId!=generation || me!=officer) {finish(phase==Phase::Depart);return;}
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
        if(mapAvailable){
            if(medical())marker.update("Coroner",position(unit),"blip_style_mission",false,"blip_car",true);
            else followTruck();
        }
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
            if(range<lastProgressRange-1.f){lastProgressRange=range;lastProgress=now;}
            if(towing && !parking && !alignUntil && range>22.f){
                if(speed>=.5f)stationarySince=0;
                else if(!stationarySince)stationarySince=now;
                // A moving truck on the wrong carriageway never trips a
                // stationary watchdog. Check radial progress from dispatch.
                const bool diverging=range>lastProgressRange+15.f || range>initialRange+22.f;
                if((stationarySince && now-stationarySince>=8000) || now-lastProgress>=12000 ||
                   (diverging && now-routeIssued>=3000)){
                    logApproach(diverging?"moving away":"no progress");
                    retryApproach(now);return;
                }
            }else stationarySince=0;
            Vector3 truckLow{},truckHigh{};
            const bool checkAlignment=towing && (alignUntil || range<=14.f);
            if(checkAlignment && !dimensions(unit,truckLow,truckHigh)){
                finish();reportUnit(L"Recovery cannot verify the truck's size.");return;
            }
            // A truck can stop short of the exact waypoint and still have
            // the load directly behind it. Conversely an apparently small
            // heading error can place the load outside the bed's width.
            const bool inLine=checkAlignment && range<=14.f &&
                behindTruck(GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(unit,position(target)),truckLow.y);
            if(alignUntil){
                if(!inLine || speed>1.f){
                    if(now<alignUntil)return;
                    logApproach("park timed out");
                    Vector3 bay{};float heading=0;
                    if(parkAttempts<2 && loadingSpot(me,wrecker,bay,heading)){
                        alignForLoad(bay,heading,now);return;
                    }
                    finish();reportUnit(L"Recovery driver could not align. Clear a straight approach and request again.");return;
                }
                logApproach("rear aligned");
                alignUntil=0;parking=true;
            }
            const bool stalled=range<=32.f && now-lastProgress>=5500 && distance(position(unit),start)>=5.f;
            // Don't brake next to the target or nose-first. Give the driver
            // a through destination while it can still steer into position.
            const bool pullThrough=range<=14.f && speed>1.f && !inLine;
            const bool atEntrance=range<=22.f && distance(position(unit),approach)<4.f && range>loadRange;
            if((stalled || pullThrough || atEntrance) && towing && !redirected && !parking && !inLine){
                Vector3 bay{};float heading=0;
                if(loadingSpot(me,vh::invoke<uint64_t>(modelOf,unit),bay,heading)){
                    alignForLoad(bay,heading,now);
                    reportUnit(L"Recovery driver is aligning beside the lot.");return;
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
                if(towing){releaseBrakes();lastProgress=routeIssued=now;lastProgressRange=range;}
                TASK_VEHICLE_DRIVE_TO_COORD(driver,unit,approach,3.f,0,GET_ENTITY_MODEL(unit),786603,1.5f,0.f);
                return;
            }
            if(medical()) {
                if(vh::runtime.exists(PriorityScene::handbrake))vh::invoke<void>(PriorityScene::handbrake,unit,TRUE);
                TASK_LEAVE_VEHICLE(driver,unit,0,{},0,0);nextExit=now+6000;
                phase=Phase::WalkToBody;deadline=now+45000;return;
            }
            Vector3 low{},high{};
            if(!dimensions(target,low,high) || (!checkAlignment && !dimensions(unit,truckLow,truckHigh))) {finish();reportUnit(L"Recovery cannot verify this vehicle's size.");return;}
            // A head-on or side-on arrival can put the target under a probe.
            // Park rear-first before probing, and never winch across the cab.
            initialOffset=GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(unit,position(target));
            if(!behindTruck(initialOffset,truckLow.y)){
                retryLoad(me,now,L"Recovery needs a straight approach. Clear space behind the truck and request again.");return;
            }
            if(service==Action::Tow){
                // Keep the towed car level just behind the wheel lift. Both offsets
                // are local to the same truck, including on sloping roads.
                loadOffset={0,truckLow.y-high.y-.35f,truckLow.z-low.z+.10f,0};
            }else if(!measureDeck(me,low,truckLow,truckHigh,now))return;
            {
                if(!clearWinchPath(GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(unit,loadOffset),.5f*(high.x-low.x))){
                    retryLoad(me,now,L"Winch path blocked. Clear space behind the truck and request again.");return;
                }
                initialYaw=std::remainder(GET_ENTITY_HEADING(target)-GET_ENTITY_HEADING(unit),6.283185307f);
                if(!attachTo(unit,initialOffset,{0,0,initialYaw,0})){finish();reportUnit(L"Winch could not secure the target.");return;}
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
