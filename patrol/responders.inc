bool stationKitMatches(Vehicle car,uint64_t model,const ::fleet::Trim& trim);
// Dispatch our own crews. The title's law-dispatch response is tied to a crime
// and a law target. It does not provide four independently dismissible units.
struct Responders {
    struct Spec { Action action; const wchar_t* name; const char* marker; uint64_t model,crew; };
    // Kerosene data/vehicles.txt and data/peds.txt, MurmurHash3 x64 model keys.
    static constexpr Spec types[]{
        {Action::RequestGround,L"Patrol backup","Patrol backup",0,::fleet::keyLentoOfficer}, // Per-request patrolKit
        {Action::RequestAir,L"Air support","Police Maverick",0x58fc7079f9a30abaull,0xe101f0c412d99452ull},
        {Action::RequestEMS,L"EMS","Ambulance",0x3b0670bea7102573ull,0x903978ed51a7b94aull},
        {Action::RequestFire,L"Fire crew","Fire engine",0x9f174535f0776a5bull,0xa2102bf0222cbd53ull}
    };
    static constexpr uint64_t chase=0xC72F525F537C4E24ull,engine=0x3465D18749B305EBull,
        followVehicle=0xF9D91C4903ABA560ull,groundChase=0xFC9C4CACC3F7571Cull,
        chaseGap=0x5341B1229C649BD0ull,
        approach=0x14F2E77D95F8EDBAull,health=0x158C3F087DC97878ull,maxHealth=0x92E8F3C3EA28A89Full,
        heal=0x742054EA53D89812ull,revive=0x773266317275327Cull,
        fires=0x0519E1F7069E8439ull,extinguish=0x42BDE8F724C70DB8ull,
        occupiedAt=0xBC7CEFEA7DA35C12ull,headingFromVector=0x06D8E39DC72ADFD0ull,onRoad=0x03AC94F6EDA40B54ull;
    enum class Phase { EnRoute, Parking, Working, Boarding, Departing };
    // Independent clinical state and approach timers for each medic. The
    // ambulance, patient queue and departure remain a single unit.
    struct Assignment {
        Ped crew{},focus{};
        Vector3 scene{};
        unsigned shiftId=0,medicalAssignment=0;
        ULONGLONG nextTask=0,lastFootProgress=0,nextApproach=0;
        float bestWalk=10000.f;
        int beforeAid=-1; bool treatedDown=false,recoveryStep=false,recoveryLogged=false;
        ULONGLONG nextRevive=0,assessment=0,recoveryCheck=0;
        ULONGLONG lastAid=0; unsigned minorLosses=0; // last confirmed revive or reset
        ULONGLONG ragdollSince=0;
        Vector3 ragdollPosition{};
        bool recoveryReset=false,aided=false,unavailable=false;
        Vehicle accidentCar{};
        ULONGLONG exitRequested=0;
    };
    struct Unit : Assignment {
        size_t kind=0;
        unsigned patrolNumber=0;
        const ::fleet::Trim* patrolKit=nullptr;
        Vehicle car{};
        Vehicle pursuitCar{};
        bool followingVehicle=false,needsCurb=false;
        PatrolUnitPaint finishPaint{};
        bool triedLayerRepair=false;
        ULONGLONG chaseCheck=0;
        Ped partner{};
        Marker marker,contactMarker;
        Vector3 curb{};
        ULONGLONG expires=0,nextBrake=0;
        float nearestScene=10000.f,startDistance=0;
        Phase phase=Phase::EnRoute;
        Assignment second{};
        Ped supportTarget{};
        ULONGLONG nextSupport=0;
        bool supportFacing=false;
        ULONGLONG checkMarkingsAt=0;
        bool markings=false;unsigned trimRetries=0;ULONGLONG nextTrim=0,nextPartnerExit=0;
        bool driverIsPartner=false,reportedContact=false,visual=false,forecourtRoute=false;
        Vector3 departPoint{},returnPoint{},lastExit{};
        unsigned exitOrders=0;
        ULONGLONG lastSighting=0;
        ULONGLONG nextDrive=0,lastProgress=0,boardSince=0,nextSirenCheck=0;
        ULONGLONG nextBoard[2]{};
        std::vector<Ped> additionalPatients;
        float routeBest=10000.f;
    };
    // First four slots retain their service index. Reuse vacated overflow slots.
    std::deque<Unit> units{std::size(types)};
    // Permit an explicit second request after an unconfirmed recovery without
    // inspecting every healthy pedestrian's skeleton or treating sleepers.
    struct RecentPatient {Ped person;unsigned generation;ULONGLONG until;};
    std::deque<RecentPatient> unconfirmed;
    bool needsCare(Ped p) const {
        if(injured(p))return true;
        for(const auto& recent:unconfirmed)if(p==recent.person && sameShift(recent.generation) &&
           GetTickCount64()<recent.until && exists(p) && !IS_ENTITY_DEAD(p) && IS_PED_ON_FOOT(p))
            return lyingDown(p);
        return false;
    }
    bool treating(Ped p) const {
        for(const auto& u:units)if(u.car.valid() && u.kind==2 &&
           u.phase!=Phase::Boarding && u.phase!=Phase::Departing &&
           ((!u.aided && !u.unavailable && u.focus==p) || (u.second.focus.valid() && u.second.focus==p) ||
            std::find(u.additionalPatients.begin(),u.additionalPatients.end(),p)!=u.additionalPatients.end()))return true;
        return false;
    }
    ULONGLONG nextTick=0;
    bool crewMember(Ped p) const {
        if(!p.valid()) return false;
        for(const auto& u:units) if(u.crew==p || u.partner==p)return true;
        return false;
    }

    static void finish(Unit& u) {
        u.marker.update("",{},"blip_style_mission");
        u.contactMarker.update("",{},"blip_style_objective");
        if(exists(u.partner) && u.partner!=u.crew)vh::invoke<void>(removePed,&u.partner);
        if(exists(u.crew)) vh::invoke<void>(removePed,&u.crew);
        if(exists(u.car)) {
            const int seats=GET_VEHICLE_MAX_NUMBER_OF_PASSENGERS(u.car);
            bool occupied=seats<0 || seats>64;
            for(int seat=-1;!occupied && seat<seats;++seat) occupied=!IS_VEHICLE_SEAT_FREE(u.car,seat);
            if(occupied) {
                if(u.kind!=1)signal(u.car,false);
                SET_VEHICLE_AS_NO_LONGER_NEEDED(reinterpret_cast<Any>(&u.car));
            }
            else vh::invoke<void>(0x73B58F071DF56F62ull,&u.car);
        }
        u={};
    }
    static bool clearSpawn(Vector3 point,float radius) {
        return !vh::invoke<bool>(occupiedAt,point,radius,FALSE,TRUE,TRUE,FALSE,FALSE,Entity{},FALSE);
    }
    static bool roadPoint(Vector3 probe,Vector3& road,float& heading,float radius,bool* laneHeading=nullptr) {
        if(laneHeading) *laneHeading=false;
        // A validated vehicle node already identifies a road. The independent point-on-road
        // query can reject the same position at a forecourt entrance or lane boundary.
        if(vh::runtime.exists(0x34DBCCABDC3002B3ull) && PickupUnit::roadAt(probe,road,heading,radius) &&
           std::abs(road.z-probe.z)<=5.f) {
            if(laneHeading) *laneHeading=true;
            return true;
        }
        // The street shoulder query returns an actual world position even on streaming
        // sectors where the closest-node or ground query yields no result.
        alignas(16) Vector3 edge{};
        if(vh::runtime.exists(TrafficStop::roadSide) && vh::invoke<bool>(TrafficStop::roadSide,probe,0,&edge) &&
           gps::validDestination({edge.x,edge.y,edge.z}) && distance(probe,edge)<=radius && std::abs(edge.z-probe.z)<=4.f) {
            road=edge;return true;
        }
        alignas(16) float height[4]{},normal[4]{};
        auto above=probe;above.z+=3.f;
        if(!vh::runtime.exists(onRoad))return false;
        if(vh::runtime.exists(0x9CE61954D5D63565ull) && vh::invoke<bool>(0x9CE61954D5D63565ull,above,height,normal)) {
            if(!(normal[2]>.80f))return false;
        } else if(!gps::collisionFloor({above.x,above.y,above.z},height[0])) return false;
        if(!std::isfinite(height[0]) || std::abs(height[0]-probe.z)>4.f)return false;
        probe.z=height[0];
        if(!vh::invoke<bool>(onRoad,probe,Entity{}))return false;
        road=probe;return true;
    }
    static constexpr Vector3 directions[]{{0,1},{0,-1},{1,0},{-1,0},{.7071f,.7071f},{-.7071f,.7071f},{.7071f,-.7071f},{-.7071f,-.7071f}};
    static Vector3 roadOffset(Vector3 p,Vector3 dir,float metres){p.x+=dir.x*metres;p.y+=dir.y*metres;return p;}
    static bool roadApproach(Ped me,Vector3& curb,Vector3& start,float& heading,bool pickup=false) {
        return roadApproachAt(position(me),curb,start,heading,pickup);
    }
    // Test 15, 17:10:46. The local scene cut-off dropped a moving driver
    // who was still being chased. Use the same live seat for spawn and chase.
    static PursuitLocator groundPursuit(Ped me){
        auto eligible=[&](Ped p){
            return p.valid() && p!=me && exists(p) && !underOrder(p) &&
                   !hasCustodyRestraint(p) && !IS_PED_DEAD_OR_DYING(p,FALSE);
        };
        for(const auto& active:{trafficLocator,buffaloLocator}){
            if(active.vehicle.valid() && eligible(active.driver) && exists(active.vehicle) &&
               GET_PED_IN_VEHICLE_SEAT(active.vehicle,-1)==active.driver)return active;
        }
        // The 24/7 wheelman uses FlightDrive without a stolen-car locator.
        if(incidentVehicle.valid() && exists(incidentVehicle)){
            const auto wheelman=GET_PED_IN_VEHICLE_SEAT(incidentVehicle,-1);
            if(isIncidentPed(wheelman) && eligible(wheelman) && taskRunning(wheelman,227))
                return {wheelman,incidentVehicle,0};
        }
        return {};
    }
    static Ped backupSubject(Ped me) {
        if(!exists(me))return {};
        const auto driver=groundPursuit(me).driver;
        if(driver.valid())return driver;
        const auto officerAt=position(me);
        for(auto subject:withIncidentPeds(activeRunner(),trafficStop.driver,suspect)){
            if(!subject.valid() || subject==me || !exists(subject) || IS_PED_DEAD_OR_DYING(subject,FALSE) ||
               hasCustodyRestraint(subject))continue;
            const auto at=position(subject);
            if(distance(at,officerAt)<=150.f && std::abs(at.z-officerAt.z)<=10.f)return subject;
        }
        return {};
    }
    static bool roadApproachAt(Vector3 here,Vector3& curb,Vector3& start,float& heading,bool pickup=false,const Vector3* officerAt=nullptr) {
        if(!roadPoint(here,curb,heading,pickup?10.f:42.f)) {
            float nearest=pickup?28.f:45.f;
            bool found=false;
            for(float metres:{14.f,28.f,40.f}) for(auto dir:directions) {
                Vector3 candidate{};float course=0.f;
                if(!roadPoint(roadOffset(here,dir,metres),candidate,course,15.f)) continue;
                const auto r=distance(here,candidate);
                if(r<nearest){nearest=r;curb=candidate;found=true;}
            }
            if(!found) return false;
        }
        return roadStart(here,curb,start,heading,false,pickup,officerAt);
    }
    static bool roadStart(Vector3 here,Vector3 curb,Vector3& start,float& heading,bool outOfView=false,bool pickup=false,const Vector3* officerAt=nullptr) {
        float bestScore=1000.f;
        for(float metres:{30.f,45.f,70.f,95.f}) for(auto dir:directions) {
            if((!pickup && metres<45.f) || (pickup && metres>70.f))continue;
            Vector3 candidate{};float lane=0;bool directional=false;
            if(!roadPoint(roadOffset(curb,dir,metres),candidate,lane,26.f,&directional))continue;
            const float dx=curb.x-candidate.x,dy=curb.y-candidate.y,r=std::hypot(dx,dy);
            const float separation=outOfView?40.f:20.f;
            if(officerAt && (distance(*officerAt,candidate)<20.f || distance(here,candidate)>120.f))continue;
            if(outOfView && vh::invoke<bool>(0x05D67639D16BE4A0ull,candidate,6.f))continue;
            if(r<separation || std::abs(candidate.z-curb.z)>3.f+.12f*r || distance(here,candidate)<separation ||
               !clearSpawn(candidate,6.f)) continue;
            const float toward=vh::invoke<float>(headingFromVector,dx,dy);
            if(!std::isfinite(toward))continue;
            const float laneError=directional?std::abs(std::remainder(lane-toward,6.283185307f))*57.2957795f:85.f;
            const float fromOfficer=distance(here,candidate);
            if(pickup && (fromOfficer>70.f || r>70.f || laneError>120.f))continue;
            float score=pickup?fromOfficer+.45f*r+.25f*laneError:laneError+.05f*r;
            if(officerAt){
                // Prefer a lane on the subject's side of the officer, even if
                // the opposite lane has a slightly better initial heading.
                score+=.5f*fromOfficer;
                if(distance(*officerAt,candidate)<fromOfficer)score+=200.f;
            }
            if(score<bestScore){bestScore=score;start=candidate;heading=directional?lane:toward;}
        }
        return bestScore<1000.f;
    }
    static bool patrolRoad(Ped me,Unit& u,Vector3& start,float& heading){
        const auto officerAt=position(me);
        const auto subject=backupSubject(me);
        u.scene=subject.valid()?position(subject):officerAt;
        if(!gps::validDestination({u.scene.x,u.scene.y,u.scene.z}) ||
           !roadApproachAt(u.scene,u.curb,start,heading,false,subject.valid()?&officerAt:nullptr))return false;
        fleetSample(subject.valid()?"Backup / spawn road search anchored at suspect":
                                    "Backup / no valid suspect / anchored at officer");
        char sample[150];
        sprintf_s(sample,"Backup / start to anchor %.1f m / start to officer %.1f m / anchor to officer %.1f m",
                  distance(start,u.scene),distance(start,officerAt),distance(u.scene,officerAt));
        fleetSample(sample);
        return true;
    }
    static bool ambulanceApproach(Ped me,Vector3 patient,Vector3& curb,Vector3& start,float& heading){
        // Anchor the drop-off at the casualty. A nearby officer can be across
        // a divided road or around the corner from the actual patient.
        const auto officerPoint=position(me);
        float nearest=45.f;
        bool found=false;
        auto consider=[&](Vector3 probe,float radius){
            Vector3 node{};float course=0;
            if(!roadPoint(probe,node,course,radius))return;
            const float metres=distance(patient,node);
            if(!(metres>=5.f && metres<nearest) || distance(officerPoint,node)<4.f ||
               std::abs(node.z-patient.z)>4.f || !clearSpawn(node,3.5f))return;
            nearest=metres;curb=node;found=true;
        };
        consider(patient,45.f);
        for(float radius:{7.f,16.f,30.f,40.f}){
            if(found && nearest<=radius-8.f)break;
            for(auto dir:directions)consider(roadOffset(patient,dir,radius),8.f);
        }
        return found && roadStart(officerPoint,curb,start,heading);
    }
    static bool ambulanceParking(Ped me,Vector3 patient,Vector3& result,float& heading) {
        // The forecourt patient and the spot five metres east were surveyed on foot.
        // Their elevation seeds ground probes; they are never ambulance spawn points.
        const auto officerPoint=position(me);
        constexpr Vector3 surveyed{-2138.640f,-5226.410f,4.10f};
        auto surface=[&](Vector3& p){
            auto above=p;above.z+=3.f;alignas(16) float height[4]{},normal[4]{};
            if(vh::runtime.exists(0x9CE61954D5D63565ull) && vh::invoke<bool>(0x9CE61954D5D63565ull,above,height,normal)){
                if(!(normal[2]>.82f))return false;
            }else if(!gps::collisionFloor({above.x,above.y,above.z},height[0]))return false;
            if(!std::isfinite(height[0]) || std::abs(height[0]-surveyed.z)>3.2f)return false;
            p.z=height[0];return true;
        };
        auto clear=[&](Vector3 p,Vector3 axis,bool shoulder){
            const float d=distance(patient,p);
            if(d<12.f || d>45.f || distance(officerPoint,p)<9.f || !gps::validDestination({p.x,p.y,p.z}) ||
               std::abs(p.z-surveyed.z)>3.2f || GET_INTERIOR_AT_COORDS(p))return false;
            if(!shoulder && vh::runtime.exists(onRoad) && vh::invoke<bool>(onRoad,p,Entity{}))return false;
            // Three overlapping body volumes check the full length without including the pavement
            // and canopy in a single 9 m sphere. Vehicle/ped clearance is checked independently.
            if(!clearSpawn(p,5.f))return false;
            for(float longitudinal:{-2.f,0.f,2.f}){
                auto body=roadOffset(p,axis,longitudinal);body.z+=1.65f;
                if(vh::invoke<bool>(occupiedAt,body,1.25f,FALSE,TRUE,TRUE,TRUE,FALSE,Entity{},FALSE))return false;
            }
            heading=vh::invoke<float>(headingFromVector,axis.x,axis.y);
            if(!std::isfinite(heading))return false;
            p.z+=.35f;result=p;return true;
        };
        constexpr Vector3 axis{.352f,-.936f,0};  // Surveyed direction of Route 1 traffic.
        for(float r:{13.f,18.f,25.f,32.f,40.f})for(auto dir:directions){
            auto p=roadOffset(surveyed,dir,r);
            if(surface(p) && clear(p,axis,false))return true;
        }
        // A road edge can still resolve when the collision probe fails. Never use a traffic lane
        // as the parking position. Validate the edge and the complete body clearance separately.
        if(vh::runtime.exists(TrafficStop::roadSide)){
            for(float r:{18.f,30.f,42.f})for(auto dir:directions){
                auto probe=roadOffset(surveyed,dir,r);alignas(16) Vector3 edge{};
                if(!vh::invoke<bool>(TrafficStop::roadSide,probe,0,&edge) || distance(edge,probe)>18.f)continue;
                if(clear(edge,axis,true))return true;
            }
        }
        return false;
    }
    static bool routeToForecourt(Ped me,Vector3 patient,Vector3& curb,Vector3& start,float& heading){
        // Two actual Route 1 traffic observations establish the road offset and axis.
        // Re-resolve a drop-off and an upstream spawn against the currently streamed road.
        constexpr Vector3 observed{-2109.913f,-5191.787f,5.726f},axis{.352f,-.936f,0.f};
        const float project=(patient.x-observed.x)*axis.x+(patient.y-observed.y)*axis.y;
        const auto nearest=roadOffset(observed,axis,project);
        auto lanePoint=[&](Vector3 probe,Vector3& lane,float& course,bool& directional){
            if(!roadPoint(probe,lane,course,15.f,&directional))return false;
            // A shoulder may be suitable parking but doesn't establish a driveable lane.
            return directional || (vh::runtime.exists(onRoad) && vh::invoke<bool>(onRoad,lane,Entity{}));
        };
        for(float lateral:{0.f,-3.6f,3.6f})for(float side:{1.f,-1.f}){
            const Vector3 axisIn{side*axis.x,side*axis.y,0.f};
            const auto drop=roadOffset(nearest,{-axis.y,axis.x,0.f},lateral);
            Vector3 dest{};float dropCourse=0;bool dropDirectional=false;
            if(!lanePoint(drop,dest,dropCourse,dropDirectional) || distance(patient,dest)>63.f ||
               std::abs(dest.z-patient.z)>5.f || !clearSpawn(dest,3.f))continue;
            for(float upstream:{60.f,85.f,45.f}){
                auto probe=roadOffset(drop,axisIn,-upstream);
                Vector3 from{};float lane=0;bool directional=false;
                if(!lanePoint(probe,from,lane,directional) || !clearSpawn(from,6.f) ||
                   distance(from,position(me))<30.f || distance(patient,from)<distance(patient,dest)+12.f ||
                   distance(from,dest)<35.f || std::abs(from.z-dest.z)>5.f)continue;
                if((!directional || !dropDirectional) && (lateral!=0.f || side<0.f))continue;
                const float toward=vh::invoke<float>(headingFromVector,dest.x-from.x,dest.y-from.y);
                if(!std::isfinite(toward) || (directional && std::abs(std::remainder(lane-toward,6.283185307f))>1.08f) ||
                   (dropDirectional && std::abs(std::remainder(dropCourse-toward,6.283185307f))>1.25f))continue;
                start=from;curb=dest;heading=directional?lane:toward;return true;
            }
        }
        return false;
    }
    static bool hasInterfaces(Action action) {
        for(auto id:{0x066C9A3A33F10EBFull,0x73B58F071DF56F62ull,0xEA19D1F9563AA0E3ull,0x355B131B1FAD3E4Eull,
                     0xBE729DC69D64058Bull,0xD1F0E9882BD42914ull,0x61E3F9C208A4F29Dull,0x8F49AC9944BF22DDull})
            if(!vh::runtime.exists(id)) return false;
        if(!vh::runtime.exists(occupiedAt)) return false;
        if(action==Action::RequestAir) return vh::runtime.exists(chase) && vh::runtime.exists(engine);
        if(!vh::runtime.exists(approach) || !vh::runtime.exists(headingFromVector) ||
           !vh::runtime.exists(0x9A6288581D5D55D0ull)) return false;
        if(action==Action::RequestEMS)
            return vh::runtime.exists(health) && vh::runtime.exists(maxHealth) && vh::runtime.exists(heal);
        if(action==Action::RequestFire) return vh::runtime.exists(fires) && vh::runtime.exists(extinguish);
        return true;
    }
    static bool twoPerson(Action a){return a==Action::RequestEMS || a==Action::RequestFire;}
    static bool showCrew(Ped p){
        if(!exists(p) || IS_ENTITY_DEAD(p))return false;
        if(vh::runtime.exists(0x37B27ED0E86B4B03ull))vh::invoke<void>(0x37B27ED0E86B4B03ull,p,TRUE);
        if(vh::runtime.exists(0xB88626548BB4610Bull))vh::invoke<void>(0xB88626548BB4610Bull,p);
        if(!vh::runtime.exists(0x805BFB3500369134ull))return true;
        for(int frame=0;frame<20 && exists(p);++frame){if(vh::invoke<bool>(0x805BFB3500369134ull,p))return true;vh::runtime.wait(0);}
        return false;
    }
    // All three trainer bases (25A217E7, F8C7DE61, B6213FB3) use the same
    // Siren SFX part. The light module alone does not establish siren audio.
    static constexpr unsigned sirenSlot=0x6bb95519u,stationSiren=0xe98f6ca0u;
    static bool serviceTrim(Vehicle car,Action a,const ::fleet::Trim* patrolKit=nullptr){
        // The trainer spawns polmav as a complete vehicle, without an extra decal.
        if(a==Action::RequestAir)return true;
        if(!vh::runtime.exists(getPart) || !vh::runtime.exists(installPart))return false;
        // vehicle variations + livery sticker catalog: texture-bearing items for the actual
        // Ambulance (11 stickers) and Pumper (27 stickers, factory configuration 0).
        auto fit=[&](unsigned slot,unsigned id){
            const auto current=fittedSlot(car,slot);
            if(current==id)return true;
            if(current==slot)return false; // Unknown readback, not an item.
            // Some factory decals occupy the slot even on a visually plain unit.
            // Only remove a confirmed decal on our own spawned responder.
            const bool swap=!patrolKit && slot==liverySlot && current && vh::runtime.exists(removePart) &&
                vh::runtime.exists(itemSlot) && vh::invoke<unsigned>(itemSlot,current)==slot &&
                vh::invoke<unsigned>(itemSlot,id)==slot;
            if(swap)vh::invoke<void>(removePart,car,current);
            vh::invoke<void>(installPart,car,id,FALSE);
            if(fittedSlot(car,slot)==id)return true;
            if(swap && fittedSlot(car,slot)==0)vh::invoke<void>(installPart,car,current,FALSE);
            return false;
        };
        if(a==Action::RequestEMS){
            // 02ac36d3 belongs to chassis d418625e. Only the f2ab3402
            // decal belongs in the ambulance's livery slot 805d8f10.
            constexpr unsigned equipment[][2]={{0x659da09b,0x019debe8},{0xe7a4b1f5,0x2a264b7c},
                {0xf6d94904,0x70635e91},{0x15c4ca9b,0x06498244},{0x32418394,0xeae097db},
                {0x8d48fd33,0xfd0a6811},{0xf7df3bd4,0xbda35db4}};
            bool fitted=true;
            for(const auto& item:equipment)if(!fit(item[0],item[1]))fitted=false;
            return fit(liverySlot,0xf2ab3402u) && fitted;
        }
        if(a==Action::RequestFire)return fit(liverySlot,0xcdd37f04u);
        if(!patrolKit || vh::invoke<uint64_t>(modelOf,car)!=patrolKit->model)return false;
        // A late kit change must never put the sedan's decal on the SUV.
        const bool decal=fit(liverySlot,::fleet::stationDecal(*patrolKit));
        const bool bar=fit(roofSlot,patrolKit->bar);
        const bool wheels=fit(rimSlot,::fleet::stationRim);
        const bool lights=fit(::fleet::emergencySlot,::fleet::keyLentoLights);
        const bool siren=fit(sirenSlot,stationSiren);
        return decal && bar && wheels && lights && siren;
    }
    static bool readyForKit(Vehicle car,const ::fleet::Trim& trim,unsigned generation){
        if(!sameShift(generation) || !exists(car) || vh::invoke<uint64_t>(modelOf,car)!=trim.model)return false;
        const int seats=GET_VEHICLE_MAX_NUMBER_OF_PASSENGERS(car);
        if(seats<0 || seats>64)return false;
        for(int seat=-1;seat<seats;++seat)if(!IS_VEHICLE_SEAT_FREE(car,seat))return false;
        return true;
    }
    // Test 35: all three fresh cars had paint until the whole-kit swap.
    // Preserve the working appearance component. Check the same signatures
    // as stationVehicle, but only ever equip our own newly spawned car.
    static bool fitStationUnit(Vehicle car,const ::fleet::Trim& trim,unsigned generation,bool (*appearanceReady)(Vehicle)){
        if(!vh::runtime.exists(getPart) || !vh::runtime.exists(installPart))return false;
        for(int frame=0;frame<30 && exists(car) && !appearanceReady(car);++frame)vh::runtime.wait(0);
        if(!readyForKit(car,trim,generation) || !appearanceReady(car))return false;
        const auto primary=installedPaint(car);
        if(!primary || primary==primaryPaintSlot){
            fleetSample("Backup / no original paint / trying factory base");
            return false;
        }
        const auto white=[&]{return installedPaint(car)==::fleet::stationPaint &&
            fittedSlot(car,0xace68306u)==::fleet::stationSpecular;};
        if(!white())applyPrimaryPaint(car,::fleet::stationPaint,primary);
        serviceTrim(car,Action::RequestGround,&trim);
        // Global-vehicle-parts.csv: dashcam, scanner and searchlight.
        // Check the station trim and the title's slot before fitting each.
        constexpr std::pair<unsigned,unsigned> extras[]{
            {0x08c08bc7u,0xa20f4fc3u},{0x8a28644cu,0xbae6a806u},{0xa3f3538au,0x454727a6u}};
        if(vh::runtime.exists(itemSlot))for(const auto& [slot,part]:extras){
            if(std::find(trim.parts.begin(),trim.parts.end(),part)!=trim.parts.end() &&
               vh::invoke<unsigned>(itemSlot,part)==slot && fittedSlot(car,slot)!=part)
                vh::invoke<void>(installPart,car,part,FALSE);
        }
        for(int frame=1;frame<=15;++frame){
            vh::runtime.wait(0);
            if(!sameShift(generation) || !exists(car) || vh::invoke<uint64_t>(modelOf,car)!=trim.model)return false;
            if(frame<3 || !appearanceReady(car))continue;
            const bool equipped=stationKitMatches(car,trim.model,trim) &&
                fittedSlot(car,liverySlot)==::fleet::stationDecal(trim) && fittedSlot(car,rimSlot)==::fleet::stationRim &&
                fittedSlot(car,::fleet::emergencySlot)==::fleet::keyLentoLights && fittedSlot(car,sirenSlot)==stationSiren;
            if(!equipped)continue;
            const bool confirmed=white();
            if(!confirmed && frame<15)continue;
            // A late paint alone is no reason to strip confirmed police hardware.
            fleetSample(confirmed?"Backup / station equipment and white confirmed / base retained":
                                  "Backup / station equipment confirmed / base retained / white pending");
            return true;
        }
        char detail[200];
        sprintf_s(detail,"Backup / station equipment unconfirmed / decal %08X / wheels %08X / bar %08X / emergency %08X / siren %08X / trying factory base",
            fittedSlot(car,liverySlot),fittedSlot(car,rimSlot),fittedSlot(car,roofSlot),
            fittedSlot(car,::fleet::emergencySlot),fittedSlot(car,sirenSlot));
        fleetSample(detail);
        return false;
    }
    static bool rollMontagne(){
        static std::mt19937 rng(std::random_device{}());
        return std::bernoulli_distribution(.5)(rng);
    }
    static void checkPatrolFinish(Unit& u,ULONGLONG now,bool (*restore)(Vehicle)=::fleet::restoreStationPaint){
        auto& finish=u.finishPaint;
        if(!finish.nextPaint || now<finish.nextPaint || finish.paint.car!=u.car || !exists(u.car))return;
        // Test 33: 25A217E7 and B6213FB3 removed both paint layers at the
        // base swap. A second ordinary paint preset also left both slots
        // empty. Repair just this case after the seated request has settled.
        if(!u.triedLayerRepair && finish.paint.checkAfter && u.markings && u.patrolKit &&
           vh::invoke<uint64_t>(modelOf,u.car)==u.patrolKit->model &&
           !installedPaint(u.car) && !fittedSlot(u.car,0xace68306u) &&
           fittedSlot(u.car,liverySlot)==::fleet::stationDecal(*u.patrolKit) &&
           fittedSlot(u.car,roofSlot)==u.patrolKit->bar){
            u.triedLayerRepair=true;
            if(restore(u.car)){
                fleetSample("Backup / factory layers requested / primary 07446F7B / specular BE2AB100");
                finish.nextPaint=finish.paint.checkAfter=now+500;
                return;
            }
            fleetSample("Backup / factory layer repair unavailable");
        }
        finish.update(now);
    }
    static void logPatrolKit(const Unit& u,bool dispatched){
        const bool suv=u.patrolKit==&::fleet::montagne;
        const bool readable=vh::runtime.exists(getPart) && exists(u.car);
        const auto part=[&](unsigned slot){return readable?fittedSlot(u.car,slot):0u;};
        const auto paint=readable?installedPaint(u.car):0u;
        const auto decal=part(liverySlot),rim=part(rimSlot),bar=part(roofSlot);
        const auto lights=part(::fleet::emergencySlot),siren=part(sirenSlot);
        const auto specular=part(0xace68306u);
        const bool verified=u.markings && decal==::fleet::stationDecal(*u.patrolKit) && rim==::fleet::stationRim &&
            bar==u.patrolKit->bar && lights==::fleet::keyLentoLights && siren==stationSiren &&
            paint==::fleet::stationPaint && specular==::fleet::stationSpecular;
        char detail[210];
        sprintf_s(detail,"Backup / %s%s / paint %08X / decal %08X / wheels %08X / bar %08X / emergency %08X / specular %08X / siren %08X",
            dispatched?"dispatched ":verified?"kit verified / ":"kit unconfirmed / ",
            suv?"Montagne":"Lowline",paint,decal,rim,bar,lights,specular,siren);
        fleetSample(detail);
    }
    static bool companion(Unit& u,const Spec& spec,int seat,float heading){
        if(!IS_VEHICLE_SEAT_FREE(u.car,seat))return false;
        const auto spot=GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(u.car,{2.8f,0.f,0.f,0});
        if(!vh::runtime.spawnPed(spec.crew,spot,heading,&u.partner) || !exists(u.partner) || u.partner==u.crew ||
           vh::invoke<uint64_t>(modelOf,u.partner)!=spec.crew)return false;
        if(vh::runtime.exists(blockAmbientEvents))vh::invoke<void>(blockAmbientEvents,u.partner,TRUE);
        SET_PED_INTO_VEHICLE(u.partner,u.car,seat);
        for(int tick=0;tick<20 && exists(u.partner) && GET_PED_IN_VEHICLE_SEAT(u.car,seat)!=u.partner;++tick)vh::runtime.wait(0);
        return GET_PED_IN_VEHICLE_SEAT(u.car,seat)==u.partner && showCrew(u.partner);
    }
    static Ped activeRunner() {
        for(auto p:withIncidentPeds(trafficStop.driver)){
            if(!exists(p) || underOrder(p) || hasCustodyRestraint(p) || IS_PED_DEAD_OR_DYING(p,FALSE))continue;
            if((p==trafficStop.driver && trafficStop.pursuit) || p==buffaloLocator.driver ||
               FootFlight::active(p))return p;
        }
        return {};
    }
    static Ped airTarget(Ped me) {
        const auto runner=activeRunner();
        if(runner.valid())return runner;
        for(auto p:incidentPeds) if(exists(p) && !IS_PED_DEAD_OR_DYING(p,FALSE) && !hasCustodyRestraint(p)) return p;
        return me;
    }
    static bool pursueDriver(Unit& u,Ped me,ULONGLONG now) {
        const bool native=vh::runtime.exists(groundChase);
        if(!native && !vh::runtime.exists(followVehicle))return false;
        const auto pursuit=groundPursuit(me);
        if(pursuit.vehicle.valid() && pursuit.vehicle!=u.car) {
            const auto driver=pursuit.driver;
            const auto target=pursuit.vehicle;
            const bool changed=u.pursuitCar!=target || u.focus!=driver;
            if(!changed && GET_ENTITY_SPEED(u.car)>2.f) u.lastProgress=now;
            const bool stuck=now-u.lastProgress>=5000 && !closeTo(u.car,target,35.f);
            // Five script sites guard TASK_VEHICLE_CHASE with task 203. Give the
            // native task time to acquire the driver before considering follow.
            bool lost=false;
            if(!changed && !u.followingVehicle && now>=u.chaseCheck){
                u.chaseCheck=now+2500;
                lost=vh::runtime.exists(0x79CD772A880E4147ull) && !taskRunning(u.crew,203);
            }
            if(changed || lost || stuck) {
                vh::invoke<void>(FlightDrive::ability,u.crew,1.f);
                u.followingVehicle=!native || (!changed && vh::runtime.exists(followVehicle));
                if(!u.followingVehicle){
                    vh::invoke<void>(groundChase,u.crew,driver,0);
                    if(vh::runtime.exists(chaseGap))vh::invoke<void>(chaseGap,u.crew,15.f);
                    u.chaseCheck=now+3500;
                    fleetSample("Backup / native chase / suspect driver");
                }else{
                    const auto top=vh::invoke<float>(FlightDrive::estimatedTopSpeed,u.car);
                    const float cruise=std::isfinite(top) && top>0.f?top:55.f;
                    vh::invoke<void>(followVehicle,u.crew,u.car,target,cruise,FlightDrive::avoidTraffic,20,FALSE);
                    fleetSample("Backup / chase unavailable or stalled / follow suspect vehicle");
                }
                u.pursuitCar=target;u.focus=driver;u.lastProgress=now;u.needsCurb=false;
            }
            u.expires=now+120000;
            return true;
        }
        return false;
    }
    static void signal(Vehicle car,bool on,bool audible=true){
        if(on && vh::runtime.exists(engine))vh::invoke<void>(engine,car,TRUE,TRUE,FALSE);
        // Series X script 73e0c081, 16 matching sequences. Keep the parked
        // ambulance illuminated but muted, then return to automatic lighting.
        if(vh::runtime.exists(muteVehicleSirens))vh::invoke<void>(muteVehicleSirens,car,!on || !audible);
        if(vh::runtime.exists(0x4691430DE010F97Cull))vh::invoke<void>(0x4691430DE010F97Cull,car,on);
        if(on && vh::runtime.exists(0x656F4E4D7BF52DB0ull))vh::invoke<void>(0x656F4E4D7BF52DB0ull,car,FALSE,FALSE,FALSE);
        if(on && vh::runtime.exists(0xE2F865451423ED79ull))vh::invoke<void>(0xE2F865451423ED79ull,car,TRUE);
        if(vh::runtime.exists(0x6AD351829D60F5F1ull))vh::invoke<void>(0x6AD351829D60F5F1ull,car,on?2:0);
        if(vh::runtime.exists(0x313396396BBC68B5ull))vh::invoke<void>(0x313396396BBC68B5ull,car,on);
        if(vh::runtime.exists(PatrolSiren::setLights))vh::invoke<void>(PatrolSiren::setLights,car,on);
    }
    void drawSearchlight(bool duty,unsigned generation) const {
        if(!duty || !vh::runtime.exists(0xF206D80B2D261FB3ull))return;
        for(const auto& air:units){
            if(air.kind!=1 || air.shiftId!=generation || !air.visual ||
               GetTickCount64()-air.lastSighting>1800 || !exists(air.focus))continue;
            auto lit=position(air.focus);lit.z+=1.f;
            vh::invoke<void>(0xF206D80B2D261FB3ull,lit,245,246,255,9.f,7.f);
        }
    }
    std::wstring request(Action action,Ped me,unsigned generation,bool (*appearanceReady)(Vehicle),Ped pinned={},
                         bool (*chooseMontagne)()=rollMontagne) {
        if(action==Action::DismissResponders) {
            bool any=false;
            for(auto& unit:units) if(unit.car.valid() || unit.crew.valid()) {finish(unit);any=true;}
            return any?L"Responding units stood down.":L"No responding units assigned.";
        }
        size_t index=0; while(index<std::size(types) && types[index].action!=action) ++index;
        if(index==std::size(types)) return L"Unknown service.";
        size_t slot=index;
        if(units[index].car.valid()){
            slot=std::size(types);
            while(slot<units.size() && units[slot].car.valid())++slot;
            if(slot==units.size())units.emplace_back();
        }
        auto& u=units[slot];const auto& s=types[index];
        u={};u.kind=index;
        if(action==Action::RequestGround)u.patrolNumber=slot==index?1u:unsigned(slot-std::size(types))+2u;
        if(!sameShift(generation) || !exists(me)) return L"Go on duty to request a unit.";
        if(!vh::runtime.spawn || !vh::runtime.spawnPed || !hasInterfaces(action))
            return std::wstring(s.name)+L" response interfaces unavailable on this build.";
        Vector3 start{};float heading=GET_ENTITY_HEADING(me);bool parkedMedical=false;u.scene=position(me);
        if(action==Action::RequestEMS) {
            std::vector<Ped> roster;
            u.medicalAssignment=medicalScene.assignmentFor(generation);
            if(u.medicalAssignment) {
                u.focus=medicalScene.targetFor(u.medicalAssignment,generation);
                if(!u.focus.valid() || !closeTo(me,u.focus,15.f)) return L"Reach the marked patient before requesting EMS.";
                if(treating(u.focus))return L"A paramedic is already attending the marked patient.";
            } else {
                const bool listed=readNearbyPeds(me,roster);
                u.focus=pinned.valid()?pinned:selectPatient(me,roster,listed);
                if(!u.focus.valid()) return L"Aim at an injured person or stand beside them before requesting EMS.";
            }
            if(pinned.valid()){
                if((u.medicalAssignment && u.focus!=pinned) || !patientAllowed(pinned,me) || treating(pinned) || !needsCare(pinned) || crewMember(pinned) || !closeTo(me,pinned,15.f))return L"Selected patient changed or is outside treatment range.";
                u.focus=pinned;
            }
            u.scene=position(u.focus);
            if(!u.medicalAssignment){
                collectOccupants(u,me);
                collectGroundPatients(u,me,roster);
            }
        }
        if(action==Action::RequestAir) {
            size_t airborne=0; // Separate multiple requested aircraft.
            for(const auto& active:units)if(active.kind==1 && active.car.valid())++airborne;
            const float angle=float(airborne)*2.4f;
            start=GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(me,{-65.f*std::cos(angle),-85.f*std::cos(angle)+90.f*std::sin(angle),70.f+float(airborne%4)*14.f,0});
            if(!gps::validDestination({start.x,start.y,start.z}) || !clearSpawn(start,12.f))
                return L"No clear air approach at this location.";
        } else if(action==Action::RequestEMS && distance(u.scene,PriorityScene::arrowForecourt)<=35.f) {
            u.forecourtRoute=routeToForecourt(me,u.scene,u.curb,start,heading);
            if(!u.forecourtRoute){
                if(!ambulanceParking(me,u.scene,start,heading))return L"EMS staging blocked. Clear a parking space near the Arrow Gas forecourt and retry.";
                u.curb=start;parkedMedical=true;
            }
        } else if(action==Action::RequestEMS){
            if(!ambulanceApproach(me,u.scene,u.curb,start,heading))return L"No clear service road near the patient.";
        } else if(action!=Action::RequestGround && !roadApproach(me,u.curb,start,heading)) return L"No clear service road nearby. Request the unit from a curb.";
        try {
            if(action==Action::RequestGround)u.patrolKit=chooseMontagne()?&::fleet::montagne:&::fleet::marked[0];
            const auto model=u.patrolKit?u.patrolKit->model:s.model;
            FleetModel vehicleModel(model),crewModel(s.crew);
            if(!vehicleModel.wait(generation) || !crewModel.wait(generation))
                return std::wstring(s.name)+L" vehicle or crew model could not be loaded.";
            if(!sameShift(generation) || PLAYER_PED_ID()!=me) return L"Service request cancelled.";
            // Streaming yields while the target moves. Resolve the road at the
            // actual spawn tick, including for requests queued behind a unit.
            if(action==Action::RequestGround && !patrolRoad(me,u,start,heading))
                return L"No clear road for patrol backup near the response target.";
            if(!clearSpawn(start,action==Action::RequestAir?12.f:parkedMedical?5.f:6.f)){
                // Test 28 found six patients, but the selected start failed
                // clearance after streaming. Keep the same curb, crew and patient
                // queue. Only an ordinary ambulance can use this road search.
                if(action!=Action::RequestEMS || parkedMedical || u.forecourtRoute ||
                   !roadStart(position(me),u.curb,start,heading) || !clearSpawn(start,6.f))
                    return L"Responder approach became occupied. Request the unit again.";
                fleetSample("EMS / initial approach occupied / replacement start clear");
            }
            if(!vh::runtime.spawn(model,start,heading,&u.car) || !exists(u.car)) {
                finish(u); return std::wstring(s.name)+L" vehicle could not be created.";
            }
            if(vh::invoke<uint64_t>(modelOf,u.car)!=model) { finish(u); return L"Service vehicle model did not match the request."; }
            if(action==Action::RequestGround){
                // Match the motor-pool unit without taking a parked car or copying workshop changes.
                try{
                    u.markings=fitStationUnit(u.car,*u.patrolKit,generation,appearanceReady);
                    if(!u.markings && readyForKit(u.car,*u.patrolKit,generation))
                        u.markings=fitMarkedTrim(u.car,*u.patrolKit,appearanceReady,stationPreset,true);
                }
                catch(const vh::Missing&){u.markings=false;}
                if(!readyForKit(u.car,*u.patrolKit,generation)){finish(u);return L"Patrol car no longer available.";}
                if(!u.markings && appearanceReady(u.car))u.markings=serviceTrim(u.car,action,u.patrolKit);
                if(vh::runtime.exists(getPart)){
                    char detail[96];
                    sprintf_s(detail,"Backup / after trim / primary %08X / specular %08X",
                        installedPaint(u.car),fittedSlot(u.car,0xace68306u));
                    fleetSample(detail);
                }
            }else if(action==Action::RequestAir)u.markings=true;
            else if(appearanceReady(u.car))u.markings=serviceTrim(u.car,action);
            if(action!=Action::RequestAir)u.checkMarkingsAt=GetTickCount64()+5000;
            if(parkedMedical){
                signal(u.car,true,false);
                if(distance(position(u.car),start)>8.f || !IS_VEHICLE_SEAT_FREE(u.car,-1)){
                    finish(u);return L"EMS could not park safely near the forecourt. Request EMS again.";
                }
                // Start the paramedic on foot, on the patient-facing side. No drive or seat task is ever issued.
                const auto center=position(u.car);const float span=std::hypot(u.scene.x-center.x,u.scene.y-center.y);
                if(span<8.f){finish(u);return L"EMS parking too close to the patient. Request EMS again.";}
                const Vector3 toward{(u.scene.x-center.x)/span,(u.scene.y-center.y)/span,0};
                bool staged=false;
                for(float lateral:{0.f,2.f,-2.f}){
                    auto foot=roadOffset(roadOffset(center,toward,5.f),{-toward.y,toward.x,0},lateral);
                    if(distance(foot,position(me))<3.f || distance(foot,u.scene)<3.f || !clearSpawn(foot,1.f))continue;
                    auto above=foot;above.z+=2.f;float floor=0;
                    if(gps::collisionFloor({above.x,above.y,above.z},floor) && std::abs(floor-foot.z)<2.f)foot.z=floor+.10f;
                    if(vh::runtime.spawnPed(s.crew,foot,heading,&u.crew) && exists(u.crew) &&
                       vh::invoke<uint64_t>(modelOf,u.crew)==s.crew && IS_PED_ON_FOOT(u.crew) &&
                       distance(position(u.crew),center)<=10.f){staged=true;break;}
                    if(exists(u.crew))vh::invoke<void>(removePed,&u.crew);
                    u.crew={};
                }
                if(!sameShift(generation) || !exists(u.focus)){finish(u);return L"EMS request cancelled. Patient unavailable.";}
                if(staged){
                    if(!showCrew(u.crew) || !companion(u,s,-1,heading)){
                        finish(u);return L"EMS could not confirm both paramedics at the ambulance. Request EMS again.";
                    }
                    if(vh::runtime.exists(blockAmbientEvents))vh::invoke<void>(blockAmbientEvents,u.crew,TRUE);
                    u.returnPoint=GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(u.car,{0.f,35.f,0.f,0});
                    u.shiftId=generation;u.phase=Phase::Working;u.driverIsPartner=true;u.expires=GetTickCount64()+120000;
                    u.marker.update(s.marker,center,"blip_style_mission",false,nullptr,true);
                    work(u,action,me);
                    return L"EMS dispatched. Route 1 approach unavailable. Ambulance parked near Arrow Gas. Paramedic approaching on foot.";
                }
                // Some streamed forecourts reject free-standing ped placement. Use the verified
                // seat path below and unload both medics here instead of driving past the patient.
            }
            auto seatPoint=action==Action::RequestAir?position(u.car):
                GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(u.car,{-2.4f,0,0,0});
            if(!IS_VEHICLE_SEAT_FREE(u.car,-1) || !vh::runtime.spawnPed(s.crew,seatPoint,heading,&u.crew) || !exists(u.crew)) {
                finish(u); return std::wstring(s.name)+L" could not assign a driver.";
            }
            SET_PED_INTO_VEHICLE(u.crew,u.car,-1);
            for(int tick=0;tick<24 && sameShift(generation) && exists(u.car) && GET_PED_IN_VEHICLE_SEAT(u.car,-1)!=u.crew;++tick)
                vh::runtime.wait(0);
            if(!exists(u.car) || !exists(u.crew) || !sameShift(generation) || GET_PED_IN_VEHICLE_SEAT(u.car,-1)!=u.crew ||
               vh::invoke<uint64_t>(modelOf,u.crew)!=s.crew) {
                finish(u); return L"Responder seat assignment failed.";
            }
            if(!showCrew(u.crew) || (twoPerson(action) && !companion(u,s,0,heading))){
                finish(u);return std::wstring(s.name)+L" crew visibility or passenger seat could not be confirmed. Request again.";
            }
            if(u.patrolKit){
                // As in the motor pool, let seating complete before asking for factory white.
                u.finishPaint.begin(u.car);
                if(!sameShift(generation) || !exists(u.car) || !exists(u.crew) || GET_PED_IN_VEHICLE_SEAT(u.car,-1)!=u.crew){
                    finish(u);return L"Patrol assignment changed. Request backup again.";
                }
            }
            u.shiftId=generation; u.expires=GetTickCount64()+120000;
            u.returnPoint=parkedMedical?GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(u.car,{0.f,35.f,0.f,0}):start;
            u.startDistance=u.nearestScene=distance(start,u.scene);
            if(action!=Action::RequestAir && vh::runtime.exists(blockAmbientEvents))vh::invoke<void>(blockAmbientEvents,u.crew,TRUE);
            if(action==Action::RequestAir) {
                u.focus=me;
                vh::invoke<void>(engine,u.car,TRUE,TRUE,FALSE);
                vh::invoke<void>(chase,u.crew,u.focus,Vector3{0,-22.f,48.f,0});
            } else if(parkedMedical){
                u.phase=Phase::Parking;
                return L"EMS dispatched. Route 1 approach unavailable. Ambulance parked near Arrow Gas. Crew unloading.";
            } else {
                signal(u.car,true);
                TASK_VEHICLE_DRIVE_TO_COORD(u.crew,u.car,u.curb,16.f,0,GET_ENTITY_MODEL(u.car),786468,5.f,0.f);
                u.nextDrive=GetTickCount64()+8000;
            }
            if(u.forecourtRoute)return L"EMS dispatched. Ambulance approaching Arrow Gas on Route 1.";
            if(u.patrolKit)logPatrolKit(u,true);
            if(u.patrolNumber)return std::wstring(s.name)+L" dispatched. 17A"+std::to_wstring(u.patrolNumber)+L" en route.";
            return std::wstring(s.name)+L" dispatched. Follow the unit marker.";
        } catch(const vh::Missing&) { finish(u); return std::wstring(s.name)+L" response interface unavailable."; }
    }
    static bool downOnGround(Ped p){
        return IS_PED_DEAD_OR_DYING(p,FALSE) ||
            (vh::runtime.exists(0xA912A57F27C6BAF8ull) && vh::invoke<bool>(0xA912A57F27C6BAF8ull,p)) ||
            (vh::runtime.exists(0xA7E3A4AAB81B1688ull) && vh::invoke<bool>(0xA7E3A4AAB81B1688ull,p));
    }
    enum class Posture { Unknown, Prone, Upright };
    static Posture posture(Ped patient){
        if(!vh::runtime.exists(0x3893EDB145357016ull) || !vh::runtime.exists(0xCB97E35A7D305AF1ull))return Posture::Unknown;
        const auto head=GET_ENTITY_BONE_INDEX_BY_NAME(patient,static_cast<int>(style("skel_head")));
        const auto foot=GET_ENTITY_BONE_INDEX_BY_NAME(patient,static_cast<int>(style("skel_l_foot")));
        if(head<=0 || foot<=0 || head==foot)return Posture::Unknown;
        const auto h=GET_WORLD_POSITION_OF_ENTITY_BONE(patient,head),f=GET_WORLD_POSITION_OF_ENTITY_BONE(patient,foot);
        const float height=h.z-f.z,span=std::hypot(h.x-f.x,h.y-f.y);
        if(height>.9f && height<2.5f && span<1.1f)return Posture::Upright;
        if(span>.85f && span<2.5f && std::abs(height)<.48f)return Posture::Prone;
        return Posture::Unknown;
    }
    static bool lyingDown(Ped patient){return posture(patient)==Posture::Prone;}
    static bool injured(Ped patient,bool inspectPose=true) {
        if(!exists(patient) || IS_ENTITY_DEAD(patient) || !IS_PED_HUMAN(patient)) return false;
        const int current=vh::invoke<int>(health,patient),maximum=vh::invoke<int>(maxHealth,patient,FALSE);
        // A passive field hint must never inspect a transitioning skeleton.
        // Explicit medical assessment can still check the pose when needed.
        if(maximum<=0)return false;
        if(current>0 && current<maximum)return true;
        const bool down=downOnGround(patient) || (inspectPose && current<=0 && lyingDown(patient));
        return down && vh::runtime.exists(revive);
    }
    static bool patientAllowed(Ped p,Ped me) {
        if(!exists(p) || !IS_ENTITY_A_PED(p) || serviceCrew(p) || p==pickupPassenger) return false;
        if(p==me) return true;
        if(p==storyPed || IS_PED_A_PLAYER(p)) return false;
        if(!IS_ENTITY_A_MISSION_ENTITY(p)) return true;
        return p==medicalScene.patient || isIncidentCivilian(p) || heldForEms(p) || isIncidentPed(p) || p==suspect || p==trafficStop.driver || p==trafficStop.contact;
    }
    // Our own scene victims stay mission entities until the scene clears.
    // Any other mission actor belongs to another script and is never reset.
    static bool resettablePatient(Ped p){
        return !IS_ENTITY_A_MISSION_ENTITY(p) ||
            (p!=suspect && !hasCustodyRestraint(p) && (isIncidentCivilian(p) || heldForEms(p) || p==medicalScene.patient));
    }
    // Keep a crash response tied to the people originally seated in the same stopped car.
    static bool seatedIn(Ped p,Vehicle car){
        if(!exists(car) || !exists(p))return false;
        const int seats=GET_VEHICLE_MAX_NUMBER_OF_PASSENGERS(car);
        if(seats<0 || seats>64)return false;
        for(int i=-1;i<seats;++i)if(GET_PED_IN_VEHICLE_SEAT(car,i)==p)return true;
        return false;
    }
    void collectOccupants(Unit& u,Ped me)const{
        const auto car=GET_VEHICLE_PED_IS_USING(u.focus,FALSE);
        if(!seatedIn(u.focus,car) || GET_ENTITY_SPEED(car)>1.f)return; // Never extract moving occupants.
        u.accidentCar=car;
        const int seats=GET_VEHICLE_MAX_NUMBER_OF_PASSENGERS(car);
        for(int i=-1;i<seats && i<64;++i){
            const auto other=GET_PED_IN_VEHICLE_SEAT(car,i);
            if(other!=me && other!=u.focus && patientAllowed(other,me) && !crewMember(other) && !treating(other) && injured(other))
                u.additionalPatients.push_back(other);
        }
    }
    // Copy the title-owned handle array before any further native calls.
    // As in Kerosene's nearby-ped query, a valid empty list is conclusive
    // for proximity probes. Capsule sweeps can still find omitted ragdolls.
    static bool readNearbyPeds(Ped me,std::vector<Ped>& roster){
        roster.clear();
        constexpr uint64_t nearbyPeds=0x8173B594DC070A03ull;
        if(!exists(me) || !vh::runtime.exists(nearbyPeds))return false;
        alignas(16) uintptr_t out[8]{};
        vh::invoke<void>(nearbyPeds,me,out,-1);
        std::array<uint64_t,5> header{};SIZE_T copied=0;
        if(!out[0] || out[0]>UINTPTR_MAX-sizeof(header) ||
           !ReadProcessMemory(GetCurrentProcess(),reinterpret_cast<void*>(out[0]),header.data(),sizeof(header),&copied) ||
           copied!=sizeof(header) || header[2]>512)return false;
        if(!header[2])return true;
        const auto source=out[0]+sizeof(header);
        std::vector<Ped> snapshot(static_cast<size_t>(header[2]));
        const auto bytes=snapshot.size()*sizeof(Ped);
        if(source>UINTPTR_MAX-bytes ||
           !ReadProcessMemory(GetCurrentProcess(),reinterpret_cast<void*>(source),snapshot.data(),bytes,&copied) ||
           copied!=bytes)return false;
        for(auto p:snapshot)
            if(p!=me && exists(p) && IS_ENTITY_A_PED(p) && std::find(roster.begin(),roster.end(),p)==roster.end())
                roster.push_back(p);
        return true;
    }
    void collectGroundPatients(Unit& u,Ped me,const std::vector<Ped>& roster)const{
        // Snapshot a small scene once at dispatch. Do not follow new unrelated
        // injuries, requeue the first patient, or steal another crew's patient.
        auto add=[&](Ped p){
            if(p==me || p==u.focus || !patientAllowed(p,me) || crewMember(p) || treating(p) ||
               std::find(u.additionalPatients.begin(),u.additionalPatients.end(),p)!=u.additionalPatients.end() ||
               distance(position(p),u.scene)>10.f || GET_VEHICLE_PED_IS_USING(p,FALSE).valid() || !needsCare(p))return false;
            u.additionalPatients.push_back(p);
            return false; // complete both sweep directions
        };
        for(auto p:withScenePatients(trafficStop.driver,suspect))add(p);
        for(auto p:roster)add(p);
        casualty_query::scan(me,u.scene,add);
        char note[96];sprintf_s(note,"EMS / patients at dispatch %zu",u.additionalPatients.size()+1);fleetSample(note);
    }
    static bool nextPatient(Unit& u,Ped me,ULONGLONG now){
        while(!u.medicalAssignment && !u.additionalPatients.empty()){
            const auto other=u.additionalPatients.back();u.additionalPatients.pop_back();
            if(other==u.second.focus)continue;
            // A dead casualty still reads as lying down; never hand it to the crew.
            const char* skip=!exists(other)?"gone":IS_ENTITY_DEAD(other)?"dead":!patientAllowed(other,me)?"not allowed":
                distance(position(other),u.scene)>12.f?"left scene":
                (!injured(other) && !(IS_PED_ON_FOOT(other) && lyingDown(other)))?"not injured":nullptr;
            if(skip){char note[64];sprintf_s(note,"EMS / next patient skipped / %s",skip);fleetSample(note);continue;}
            if(!seatedIn(other,u.accidentCar)){
                if(GET_VEHICLE_PED_IS_USING(other,FALSE).valid())continue;
                // Retain the original crash car for any remaining passengers.
            }else if(GET_ENTITY_SPEED(u.accidentCar)>1.f)continue;
            Assignment next;
            next.focus=other;next.crew=u.crew;next.shiftId=u.shiftId;next.scene=u.scene;
            next.accidentCar=u.accidentCar;next.lastFootProgress=now;
            static_cast<Assignment&>(u)=next;
            u.supportTarget={};u.nextSupport=0;u.supportFacing=false;
            u.expires=now+90000;
            reportUnit(L"EMS moving to the next patient.");return true;
        }
        return false;
    }
    Ped selectPatient(Ped me,const std::vector<Ped>& roster,bool listed) const {
        auto candidate=[&](Ped p,float range){return !treating(p) && patientAllowed(p,me) && !crewMember(p) &&
            closeTo(me,p,range) && needsCare(p);};
        constexpr uint64_t playerIndex=0x26A8372BB81C7A4Full;
        if(vh::runtime.exists(playerIndex)) {
            const int player=vh::invoke<int>(playerIndex);
            for(auto native:{0x6637598F5199C222ull,0xF47CF152597E83EEull}) {
                alignas(16) Ped aimed{};
                if(vh::runtime.exists(native) && vh::invoke<bool>(native,player,&aimed) && exists(aimed) && IS_ENTITY_A_PED(aimed))
                    return candidate(aimed,12.f)?aimed:Ped{};
            }
        }
        const auto here=position(me);
        Ped best{}; float nearest=4.5f;
        auto consider=[&](Ped p) {
            if(candidate(p,nearest)) {best=p; nearest=distance(here,position(p));}
        };
        for(auto p:withScenePatients(suspect)) consider(p);
        for(auto p:roster)consider(p);
        // Nearby ped queries often omit incapacitated seated occupants.
        // Use the seat roster of stationary vehicles at this scene as well.
        for(const auto vehicle:transportCandidates(me,here,true)){
            if(!exists(vehicle) || !closeTo(me,vehicle,8.f) || GET_ENTITY_SPEED(vehicle)>1.f)continue;
            const auto seats=GET_VEHICLE_MAX_NUMBER_OF_PASSENGERS(vehicle);
            if(seats<0 || seats>64)continue;
            for(int seat=-1;seat<seats;++seat){
                const auto occupant=GET_PED_IN_VEHICLE_SEAT(vehicle,seat);
                if(occupant!=me && candidate(occupant,9.f)){
                    const float d=distance(here,position(occupant));
                    if(!best.valid() || d<nearest){best=occupant;nearest=d;}
                }
            }
        }
        if(!listed && !best.valid() && vh::runtime.exists(0x58807E9B3CC54789ull)){
            constexpr float offsets[]{0.f,2.f,-2.f};
            for(auto dx:offsets) for(auto dy:offsets) {
                alignas(16) Ped nearby{};
                Vector3 probe{here.x+dx,here.y+dy,here.z,0};
                if(GET_CLOSEST_PED(probe,4.5f,TRUE,TRUE,reinterpret_cast<Any>(&nearby),FALSE,FALSE,FALSE,FALSE) && nearby!=me)
                    consider(nearby);
            }
        }
        casualty_query::scan(me,here,[&](Entity hit){if(hit!=me && candidate(hit,10.f) &&
                (!best.valid() || distance(here,position(hit))<distance(here,position(best))))best=hit;
            return best.valid();});
        return best;
    }
    bool treatmentTimeout(const Assignment& task,ULONGLONG now){
        if(!task.assessment || now<=task.assessment)return false;
        // Each revive or one-time reset earns 30 s to show an upright pose, capped at 60 s per patient.
        const auto since=(std::max)(task.assessment,task.lastAid);
        if(now-task.assessment<=60000 && (now<=since || now-since<=30000))return false;
        char timedOut[112];
        sprintf_s(timedOut,"EMS / recovery unconfirmed after %llu s / step %d / reset %d / minor losses %u",
            (now-task.assessment)/1000,int(task.recoveryStep),int(task.recoveryReset),task.minorLosses);
        fleetSample(timedOut);
        if(task.treatedDown && task.nextRevive){
            if(unconfirmed.size()>=16)unconfirmed.pop_front();
            unconfirmed.push_back({task.focus,task.shiftId,now+90000});
        }
        reportUnit(L"EMS could not confirm recovery after treatment. Check the patient.");
        return true;
    }
    void supportPatient(Unit& u,Ped me,ULONGLONG now){
        auto& second=u.second;
        // Leave seated casualties to the lead so only one medic controls a
        // vehicle exit. Remove any ground assignment from the shared queue.
        if(!second.focus.valid() && !u.medicalAssignment){
            for(auto it=u.additionalPatients.begin();it!=u.additionalPatients.end();++it){
                const auto other=*it;
                if(other==u.focus || other==me || other==suspect || !patientAllowed(other,me) ||
                   distance(position(other),u.scene)>12.f || seatedIn(other,u.accidentCar) ||
                   GET_VEHICLE_PED_IS_USING(other,FALSE).valid() || hasCustodyRestraint(other) ||
                   Escort::occupiedElsewhere(other) || !needsCare(other) ||
                   (!IS_PED_ON_FOOT(other) && !downOnGround(other) && !lyingDown(other)))continue;
                second.focus=other;second.crew=u.partner;second.scene=u.scene;second.shiftId=u.shiftId;
                second.lastFootProgress=now;u.additionalPatients.erase(it);u.expires=now+90000;
                u.supportTarget={};u.nextSupport=0;u.supportFacing=false;
                fleetSample("EMS / second medic assigned separate patient");
                break;
            }
        }
        if(second.focus.valid()){
            const auto p=second.focus;
            if(!patientAllowed(p,me) || p==u.focus || p==suspect || IS_ENTITY_DEAD(p) ||
               distance(position(p),u.scene)>12.f || GET_VEHICLE_PED_IS_USING(p,FALSE).valid() ||
               hasCustodyRestraint(p) || Escort::occupiedElsewhere(p) || treatmentTimeout(second,now)){
                second.unavailable=true;
            }else if(now>=second.nextTask){
                treat(second,me,2);
            }
            if(second.aided || second.unavailable){
                fleetSample(second.aided?"EMS / second medic confirmed recovery":"EMS / second medic unable to confirm recovery");
                CLEAR_PED_TASKS(u.partner,TRUE,FALSE);second={};
            }
            return;
        }
        if(now<u.nextSupport || u.aided || u.unavailable)return;
        u.nextSupport=now+1500;
        const auto target=u.focus;
        if(!patientAllowed(target,me) || IS_ENTITY_DEAD(target) ||
           distance(position(target),u.scene)>12.f || GET_VEHICLE_PED_IS_USING(target,FALSE).valid()){
            if(u.supportTarget.valid())CLEAR_PED_TASKS(u.partner,TRUE,FALSE);
            u.supportTarget={};u.supportFacing=false;return;
        }
        if(u.supportTarget!=target){u.supportTarget=target;u.supportFacing=false;}
        if(!closeTo(u.partner,target,3.f)){
            vh::invoke<void>(approach,u.partner,target,9000,2.3f,1.8f);
            u.nextSupport=now+9000;u.supportFacing=false;
        }else if(!u.supportFacing){
            TASK_TURN_PED_TO_FACE_ENTITY(u.partner,target,3000,0.f,0.f,0.f);
            u.supportFacing=true;
        }
    }
    static void returnMedics(Unit& u,ULONGLONG now){
        // Stop the approach task before issuing the seat orders. A crew on its
        // way back to the ambulance no longer reserves the patient.
        for(auto medic:{u.crew,u.partner})
            if(exists(medic) && IS_PED_ON_FOOT(medic))CLEAR_PED_TASKS(medic,TRUE,FALSE);
        u.phase=Phase::Boarding;u.boardSince=now;u.expires=now+75000;u.nextTask=0;
        u.nextBoard[0]=u.nextBoard[1]=0;
        u.contactMarker.update("",{},"blip_style_objective");
    }
    static bool footRouteBlocked(Assignment& u,float remaining,ULONGLONG now) {
        if(remaining+1.f<u.bestWalk){u.bestWalk=remaining;u.lastFootProgress=now;}
        return now-u.lastFootProgress>=40000;
    }
    static void work(Unit& u,Action action,Ped me) {
        if(action==Action::RequestGround) {
            Ped watch=activeRunner();
            for(auto p:withIncidentPeds(trafficStop.driver,suspect)){
                if(!exists(p) || !closeTo(u.crew,p,65.f) || hasCustodyRestraint(p) || IS_PED_DEAD_OR_DYING(p,FALSE) ||
                   !HAS_ENTITY_CLEAR_LOS_TO_ENTITY(u.crew,p,TRUE,FALSE))continue;
                const bool hostile=(vh::runtime.exists(0x32F80E5ECB9E97D7ull) && vh::invoke<bool>(0x32F80E5ECB9E97D7ull,p)) ||
                    (vh::runtime.exists(0x9959D871B7A60E03ull) && (vh::invoke<bool>(0x9959D871B7A60E03ull,p,me) || vh::invoke<bool>(0x9959D871B7A60E03ull,p,u.crew)));
                if(hostile){
                    u.expires=GetTickCount64()+120000;
                    if(!vh::runtime.exists(0x9959D871B7A60E03ull) || !vh::invoke<bool>(0x9959D871B7A60E03ull,u.crew,p))
                        TASK_COMBAT_PED(u.crew,p,0,0,0,0);
                    return;
                }
                if(!watch.valid())watch=p;
            }
            // Hold the scene when there is no active subject. Never tether the
            // officer to the player once the crew has parked.
            if(!watch.valid() && trafficStop.pursuit && exists(trafficStop.driver) &&
               !IS_PED_DEAD_OR_DYING(trafficStop.driver,FALSE) && !hasCustodyRestraint(trafficStop.driver))
                watch=trafficStop.driver;
            if(exists(watch)){
                u.expires=GetTickCount64()+120000;
                if(!closeTo(u.crew,watch,4.f)){
                    vh::invoke<void>(approach,u.crew,watch,9000,3.f,2.6f);
                    u.nextTask=GetTickCount64()+3000;
                }else TASK_TURN_PED_TO_FACE_ENTITY(u.crew,watch,3000,0.f,0.f,0.f);
            }else{
                if(closeTo(u.crew,me,30.f))u.expires=GetTickCount64()+120000;
                TASK_PAUSE(u.crew,3000);
            }
            if(!u.reportedContact){reportUnit(L"Patrol backup covering the scene.");u.reportedContact=true;}
            return;
        }
        if(u.aided) return;
        if(action==Action::RequestFire) {
            if(vh::invoke<int>(fires,u.scene,28.f)<=0) {u.bestWalk=10000.f;u.lastFootProgress=0;return;}
            constexpr uint64_t closestFire=0x80BB7D9E49B9049Aull,walkRelative=0x1FBF2ED19E1C9F48ull;
            alignas(16) Vector3 actual{};
            const bool located=vh::runtime.exists(closestFire) && vh::invoke<bool>(closestFire,&actual,u.scene) &&
                gps::validDestination({actual.x,actual.y,actual.z}) && distance(u.scene,actual)<=28.f;
            const auto target=located?actual:u.scene,crew=position(u.crew);
            const float remaining=distance(crew,target);
            if(remaining>16.f || vh::invoke<int>(fires,crew,18.f)<=0){
                const auto now=GetTickCount64();
                if(footRouteBlocked(u,remaining,now)){
                    finish(u);reportUnit(L"Fire crew could not reach the active fire on foot. Clear the approach and request Fire again.");return;
                }
                // A fixed point short of the fire lets the officer move during the response.
                auto stop=target;
                const float span=std::hypot(crew.x-target.x,crew.y-target.y);
                if(span>1.f){stop.x+=8.f*(crew.x-target.x)/span;stop.y+=8.f*(crew.y-target.y)/span;}
                auto probe=stop;probe.z+=3.f;
                alignas(16) float height[4]{},normal[4]{};
                const bool grounded=vh::runtime.exists(0x9CE61954D5D63565ull) &&
                    vh::invoke<bool>(0x9CE61954D5D63565ull,probe,height,normal) && normal[2]>.75f &&
                    std::isfinite(height[0]) && std::abs(height[0]-target.z)<3.f;
                if(grounded && vh::runtime.exists(walkRelative)){
                    stop.z=height[0];
                    vh::invoke<void>(walkRelative,u.crew,u.car,GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(u.car,stop),1.8f,16000,0);
                } else if(distance(position(me),target)<=12.f)
                    vh::invoke<void>(approach,u.crew,me,16000,4.f,1.8f);
                u.nextTask=now+10000;return;
            }
            vh::invoke<void>(extinguish,crew,18.f);
            if(vh::invoke<int>(fires,u.scene,28.f)==0){u.aided=true;reportUnit(L"Fire crew confirms the scene fire is out.");}
            return;
        }
        treat(u,me,1);
        if(u.unavailable && !u.second.focus.valid()){
            const auto now=GetTickCount64();
            if(!nextPatient(u,me,now))returnMedics(u,now);
        }
    }
    // Both native carry references can change before the attachment flag.
    static bool custodyAtRest(Ped patient,Ped me){
        if(patient!=suspect || me!=officer || stage!=Custody::Cuffed ||
           playerEscort.person==patient || transportEscort().person==patient ||
           pickupSubject==patient || pickupPassenger==patient || custodyCarry.owns(patient))return false;
        for(auto id:{Escort::attachedAny,Escort::carrier,Escort::carryState,0xB0D3D66927F932D5ull,
                     0x4A74FBEAC42030DAull,0xBA0129776F5F60C5ull,custodyTaskStatus})
            if(!vh::runtime.exists(id))return false;
        if(Escort::occupiedElsewhere(patient) || Escort::carrierOf(patient).valid() ||
           Escort::heldBy(me)==patient || grappled(patient) || detained(patient) ||
           taskRunning(patient,106) || GET_VEHICLE_PED_IS_USING(patient,FALSE).valid())return false;
        const auto state=Escort::stateOf(patient);
        // Test 27 also observed state 3 on an unclaimed, grounded knockout.
        return state==0 || (state==3 && Escort::falling(patient) && Escort::groundedKO(patient));
    }
    static void treat(Assignment& u,Ped me,int medic){
        u.nextTask=GetTickCount64()+1000;
        const auto patient=u.focus;
        // Any interrupted assessment (including a get-up) breaks the stationary sample chain.
        const auto observedSince=std::exchange(u.ragdollSince,0);
        if(!patientAllowed(patient,me) || IS_ENTITY_DEAD(patient))return;
        // IS_PED_GETTING_UP is independent of both health and ragdoll state.
        // Don't restart a recovery animation or announce success mid-transition.
        constexpr uint64_t gettingUp=0x0D0FF113D58B1E2Aull;
        auto rising=[&]{return vh::runtime.exists(gettingUp) && vh::invoke<bool>(gettingUp,patient);};
        if(rising())return;
        const bool inCustody=patient==suspect && (stage==Custody::Cuffed || stage==Custody::Dragging);
        if(inCustody && !custodyAtRest(patient,me)){
            // Start the existing timeout even if an escort preempts assessment.
            if(!u.assessment){
                u.assessment=GetTickCount64();
                fleetSample("EMS / custody handoff or carry / waiting for patient");
            }
            return;
        }
        // Injury may hide the cuff flag. Preserve first aid in that case,
        // but never take over tasks on a stored reference alone.
        const bool confirmedCuffs=inCustody && IS_PED_CUFFED(patient) && !IS_ENTITY_A_MISSION_ENTITY(patient);
        const auto pose=posture(patient);
        const bool down=downOnGround(patient) || pose==Posture::Prone;
        // A missing/streaming skeleton used to count as a standing patient.
        // Sample once per assessment and require positive evidence after a collapse.
        const bool mobile=!down && (!u.treatedDown || (IS_PED_ON_FOOT(patient) && pose==Posture::Upright));
        if(!u.medicalAssignment && mobile && u.beforeAid>=0 && !u.accidentCar.valid() &&
           vh::invoke<int>(health,patient)>u.beforeAid){
            if(confirmedCuffs && u.treatedDown)holdCuffedSubject(GetTickCount64());
            reportUnit(L"EMS patient is mobile.");u.aided=true;return;
        }
        if(u.beforeAid<0 && !down && !injured(patient,false)){
            reportUnit(L"EMS found the patient recovered.");
            u.aided=true;
            return;
        }
        if(!u.medicalAssignment && distance(position(patient),u.scene)>25.f){
            reportUnit(L"Patient left the scene. Recovery unconfirmed.");u.unavailable=true;return;
        }
        if(u.medicalAssignment && medicalScene.targetFor(u.medicalAssignment,u.shiftId)!=patient) return;
        if(!closeTo(patient,u.crew,u.accidentCar.valid()?3.5f:2.1f)) {
            const auto now=GetTickCount64();
            const float range=distance(position(u.crew),position(patient));
            if(footRouteBlocked(u,range,now)){
                reportUnit(L"EMS could not reach the patient on foot.");
                u.unavailable=true;return;
            }
            // Observe arrival every second without restarting the walk task.
            if(now>=u.nextApproach){
                vh::invoke<void>(approach,u.crew,patient,16000,1.5f,2.1f);
                u.nextApproach=now+10000;
            }
            return;
        }
        const int previous=vh::invoke<int>(health,patient);
        if(u.beforeAid<0){
            u.beforeAid=previous;u.treatedDown=down;u.assessment=GetTickCount64();
            TASK_TURN_PED_TO_FACE_ENTITY(u.crew,patient,1200,0.f,0.f,0.f);
            u.nextTask=GetTickCount64()+1500;
            reportUnit(L"Paramedic at the patient. Assessing injuries.");
            return;
        }
        u.treatedDown|=down;
        const bool inSeat=u.accidentCar.valid() && seatedIn(patient,u.accidentCar);
        if(!inSeat && u.treatedDown && !down && !mobile)return;
        if(inSeat && u.exitRequested){
            if(GetTickCount64()-u.exitRequested>=15000){
                reportUnit(L"EMS could not confirm the occupant got out. Check the vehicle.");
                u.unavailable=true;
            }
            return;
        }
        const int maximum=vh::invoke<int>(maxHealth,patient,FALSE);
        if(maximum<=0 || IS_ENTITY_DEAD(patient))return;
        if(inSeat && GET_ENTITY_SPEED(u.accidentCar)>1.f)return;
        // A retry on an already healed but still prone patient needs a task
        // change, not another health write.
        if(down && !u.nextRevive && previous>=maximum && !inSeat && !downOnGround(patient))
            u.nextRevive=GetTickCount64();
        // 0.6.0 KL-STAB: 1-2 HP losses after a confirmed revive re-ran it, pushing
        // the reset past the timeout. Top those up. Dying, fatal or a >10% loss
        // is a real re-collapse and is revived again below.
        const bool minorLoss=down && u.lastAid && !inSeat && previous<maximum && previous*10>=maximum*9 &&
            !IS_PED_DEAD_OR_DYING(patient,FALSE) && vh::runtime.exists(0xA912A57F27C6BAF8ull) &&
            !vh::invoke<bool>(0xA912A57F27C6BAF8ull,patient);
        if(minorLoss){
            if(!u.minorLosses++){
                char loss[112];
                sprintf_s(loss,"EMS / minor loss after revive / health %d of %d / topped up, recovery kept",previous,maximum);
                fleetSample(loss);
            }
            vh::invoke<void>(heal,patient,maximum,Entity{},FALSE,FALSE);
        }
        if(down && u.nextRevive && (previous>=maximum || minorLoss) && !inSeat){
            // A successful health write is not evidence that the patient got
            // up. Avoid interrupting the recovery window with another revive.
            // Series X caf5431c:01095d and 01099c use the same injured actor
            // for REVIVE_INJURED_PED and TASK_GO_TO_ENTITY in separate branches.
            if(GetTickCount64()<u.nextRevive)return;
            if(!u.recoveryLogged){
                char note[152];
                sprintf_s(note,"EMS / health restored / dying %d / fatal %d / ragdoll %d / on foot %d / restrained %d / medic %d / owned cuffs %d",
                    int(IS_PED_DEAD_OR_DYING(patient,FALSE)),
                    vh::runtime.exists(0xA912A57F27C6BAF8ull)?int(vh::invoke<bool>(0xA912A57F27C6BAF8ull,patient)):-1,
                    vh::runtime.exists(0xA7E3A4AAB81B1688ull)?int(vh::invoke<bool>(0xA7E3A4AAB81B1688ull,patient)):-1,
                    int(IS_PED_ON_FOOT(patient)),int(hasCustodyRestraint(patient)),medic,int(confirmedCuffs));
                fleetSample(note);u.recoveryLogged=true;
            }
            if(u.recoveryReset || patient==me || (!confirmedCuffs && (patient==suspect || hasCustodyRestraint(patient))) ||
               !IS_PED_ON_FOOT(patient) || GET_VEHICLE_PED_IS_USING(patient,FALSE).valid() ||
               Escort::occupiedElsewhere(patient))return;
            const bool ragdoll=vh::runtime.exists(0xA7E3A4AAB81B1688ull) &&
                vh::invoke<bool>(0xA7E3A4AAB81B1688ull,patient);
            if(inCustody && !ragdoll)return; // Never issue an approach or wander task to a prisoner.
            if(ragdoll){
                // Test 23: two patients stayed in active ragdoll at full health.
                // Never request a step during physics. Only reset a stationary
                // actor after the revive grace plus four more seconds.
                if(IS_PED_DEAD_OR_DYING(patient,FALSE) || !vh::runtime.exists(0xA912A57F27C6BAF8ull) ||
                   vh::invoke<bool>(0xA912A57F27C6BAF8ull,patient) || !resettablePatient(patient) ||
                   !vh::runtime.exists(gettingUp) || !vh::runtime.exists(Escort::attachedAny) ||
                   !(GET_ENTITY_SPEED(patient)<.15f))return;
                const auto at=position(patient);
                const auto now=GetTickCount64();
                if(!observedSince || !(distance(u.ragdollPosition,at)<.25f)){
                    u.ragdollSince=now;u.ragdollPosition=at;return;
                }
                if(now-observedSince<4000){u.ragdollSince=observedSince;return;}
            }else if(downOnGround(patient))return;
            if(!ragdoll && !u.recoveryStep && vh::runtime.exists(approach)){
                u.recoveryStep=true;u.recoveryCheck=GetTickCount64()+4000;
                vh::invoke<void>(approach,patient,u.crew,3000,.8f,1.f);
                fleetSample("EMS / health restored but prone / requested one step toward medic");
            }else if((ragdoll || (u.recoveryCheck && GetTickCount64()>=u.recoveryCheck)) &&
                     resettablePatient(patient) && vh::runtime.exists(gettingUp) &&
                     vh::runtime.exists(Escort::clearNow) && vh::runtime.exists(0xD8B095E444631F88ull) &&
                     !rising() && (ragdoll || lyingDown(patient))){
                // Graceful clear + a step left both Test 21 casualties prone.
                // Escalate once, then wait for pose proof.
                u.recoveryCheck=0;u.recoveryReset=true;u.lastAid=GetTickCount64();
                vh::invoke<void>(Escort::clearNow,patient,FALSE,FALSE);
                if(inCustody){
                    fleetSample("EMS / stationary cuffed patient / reset once / awaiting upright pose");
                    return;
                }
                if(exists(patient) && !IS_ENTITY_DEAD(patient) && !rising() && !downOnGround(patient) &&
                   IS_PED_ON_FOOT(patient) && lyingDown(patient))
                    TASK_WANDER_STANDARD(patient,1.f,0);
                fleetSample(ragdoll?"EMS / stationary ragdoll / reset ambient patient task once":
                                     "EMS / still prone after step / reset ambient patient task once");
            }
            return;
        }
        if(down && GetTickCount64()>=u.nextRevive && vh::runtime.exists(revive)){
            const bool firstAid=!u.nextRevive;
            u.nextRevive=GetTickCount64()+5000;
            // Clear the incapacitation behavior once. Repeated task clears
            // interrupt the native recovery and vehicle exit animations.
            if(patient!=me && !inSeat && (!inCustody || confirmedCuffs)){
                if(firstAid)CLEAR_PED_TASKS(patient,TRUE,FALSE);
                if(vh::runtime.exists(0x31DD415D8CC3782Bull))vh::invoke<void>(0x31DD415D8CC3782Bull,patient);
            }
            if(IS_ENTITY_DEAD(patient))return;
            // Revive while the game still sees an injured subject. A full
            // health bar alone did not clear the prone state on Test 11.
            vh::invoke<void>(revive,patient);
            if(!exists(patient) || IS_ENTITY_DEAD(patient))return;
            if(vh::invoke<int>(health,patient)<maximum)vh::invoke<void>(heal,patient,maximum,Entity{},FALSE,FALSE);
            u.lastAid=GetTickCount64();
            char aid[130];
            sprintf_s(aid,"EMS / native treatment / health %d -> %d of %d / seated %d / medic %d",previous,vh::invoke<int>(health,patient),maximum,int(inSeat),medic);
            fleetSample(aid);
        }else if(previous<maximum)vh::invoke<void>(heal,patient,maximum,Entity{},FALSE,FALSE);
        if(!exists(patient) || IS_ENTITY_DEAD(patient) || rising())return;
        if(u.accidentCar.valid() && patient!=me){
            if(seatedIn(patient,u.accidentCar)){
                if(GET_ENTITY_SPEED(u.accidentCar)>1.f)return;
                if(!u.exitRequested){
                    u.exitRequested=GetTickCount64();
                    TASK_LEAVE_VEHICLE(patient,u.accidentCar,0,{},0,0);
                    reportUnit(L"EMS assisting the occupant out of the vehicle.");
                }
                return;
            }
            if(!IS_PED_ON_FOOT(patient) || down)return;
        }
        if(mobile && (vh::invoke<int>(health,patient)>u.beforeAid || (u.treatedDown && previous>=maximum)) && !IS_ENTITY_DEAD(patient) && !downOnGround(patient)) {
            if(confirmedCuffs && u.treatedDown)holdCuffedSubject(GetTickCount64());
            u.aided=true;
            if(u.medicalAssignment) medicalScene.confirmTreatment(patient,u.medicalAssignment,u.shiftId,u.beforeAid);
            reportUnit(u.treatedDown?L"EMS revived the patient. Vital signs confirmed.":L"EMS treated the patient. Health improvement confirmed.");
        }
    }
    static void driveOut(Unit& u,Ped driver,ULONGLONG now){
        // Undo the arrival halt before issuing either exit task.
        if(vh::runtime.exists(0x0225E7D183F9CCF4ull))vh::invoke<void>(0x0225E7D183F9CCF4ull,u.car);
        FlightDrive::releaseControls(u.car);
        const bool retry=u.phase==Phase::Departing;
        const auto from=position(u.car);
        Vector3 exit=u.returnPoint;
        float course=0;
        // A wander task can leave a boarded crew parked off the road.
        // Aim for a street ahead, then try the original approach if stalled.
        const auto ahead=GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(u.car,{0,38.f,0,0});
        Vector3 lane{};
        if(!retry && roadPoint(ahead,lane,course,18.f) && distance(from,lane)>20.f)exit=lane;
        // A return route may point straight back into the same blockage.
        // After two stationary orders try a different reachable street node.
        bool alternate=false;
        if(retry && u.exitOrders>=2){
            const float side=u.exitOrders%2?1.f:-1.f;
            for(float s:{side,-side}){
                const auto probe=GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(u.car,{s*32.f,18.f,0,0});
                if(roadPoint(probe,lane,course,15.f) && distance(from,lane)>20.f &&
                   distance(lane,u.lastExit)>10.f && std::abs(lane.z-from.z)<3.f){
                    exit=lane;alternate=true;break;
                }
            }
        }
        if(distance(from,exit)>18.f && gps::validDestination({exit.x,exit.y,exit.z})){
            vh::invoke<void>(0x9A6288581D5D55D0ull,driver,u.car,exit,12.f,0,
                             vh::invoke<uint64_t>(modelOf,u.car),786468,4.f,0.f);
            u.lastExit=exit;
            fleetSample(alternate?"EMS / stalled / alternate street":retry?"EMS / stalled / route back to approach":"EMS / crew seated / driving to road");
        }else{
            TASK_VEHICLE_DRIVE_WANDER(driver,u.car,13.f,786603,FALSE);
            fleetSample("EMS / no distant road target / wander");
        }
        char route[160];
        sprintf_s(route,"EMS / exit order %u / moved %.1f / speed %.1f / target distance %.1f / seats %d %d",
                  ++u.exitOrders,retry?distance(from,u.departPoint):0.f,GET_ENTITY_SPEED(u.car),distance(from,exit),
                  int(GET_PED_IN_VEHICLE_SEAT(u.car,-1)==driver),int(GET_PED_IN_VEHICLE_SEAT(u.car,0)==(u.driverIsPartner?u.crew:u.partner)));
        fleetSample(route);
        u.nextDrive=now+6500;
    }
    static void departure(Unit& u,Ped me,ULONGLONG now){
        const auto driver=u.driverIsPartner?u.partner:u.crew,other=u.driverIsPartner?u.crew:u.partner;
        if(u.phase==Phase::Departing){
            if(vh::runtime.exists(0xAADF1C2C629B28BFull) && distance(position(u.car),u.departPoint)>=14.f){
                vh::invoke<void>(0xAADF1C2C629B28BFull,u.crew,FALSE);
                vh::invoke<void>(0xAADF1C2C629B28BFull,u.partner,FALSE);
            }
            // Release the actual moving crew to traffic instead of visibly deleting a parked ambulance.
            if(distance(position(u.car),u.departPoint)<14.f){
                if(now>=u.nextDrive && GET_ENTITY_SPEED(u.car)<1.f && GET_PED_IN_VEHICLE_SEAT(u.car,-1)==driver){
                    driveOut(u,driver,now);
                }
                return;
            }
            if(!vh::runtime.exists(0xC9AB631CDA6A22BDull))return;
            if(GET_PED_IN_VEHICLE_SEAT(u.car,-1)!=driver || GET_PED_IN_VEHICLE_SEAT(u.car,0)!=other)return;
            TASK_VEHICLE_DRIVE_WANDER(driver,u.car,13.f,786603,FALSE);
            // 4a01380e:023cdb..023cff keeps the driver's new task through release.
            if(vh::runtime.exists(0xF043FD1068E2C789ull))vh::invoke<void>(0xF043FD1068E2C789ull,driver,TRUE);
            u.marker.update("",{},"blip_style_mission");
            for(Ped member:{driver,other}){
                if(vh::runtime.exists(blockAmbientEvents))vh::invoke<void>(blockAmbientEvents,member,FALSE);
                vh::invoke<void>(0xC9AB631CDA6A22BDull,&member);
            }
            SET_VEHICLE_AS_NO_LONGER_NEEDED(reinterpret_cast<Any>(&u.car));
            u={};reportUnit(L"EMS departed with both paramedics aboard.");return;
        }
        if(GET_PED_IN_VEHICLE_SEAT(u.car,-1)==driver && GET_PED_IN_VEHICLE_SEAT(u.car,0)==other){
            if(!vh::runtime.exists(0x62CC82FFB7FEBD6Aull))return;
            signal(u.car,false);
            driveOut(u,driver,now);
            u.phase=Phase::Departing;u.expires=now+45000;u.departPoint=position(u.car);return;
        }
        if(GET_ENTITY_SPEED(u.car)>1.f || !vh::runtime.exists(0xB92F63573DF1AF55ull))return;
        auto board=[&](Ped p,int seat){
            auto& next=u.nextBoard[seat+1];
            if(now<next)return;
            if(!exists(p) || GET_PED_IN_VEHICLE_SEAT(u.car,seat)==p || !IS_VEHICLE_SEAT_FREE(u.car,seat) || p==me)return;
            const float range=distance(position(p),position(u.car));
            if(now-u.boardSince>=30000 && range<=3.5f){
                SET_PED_INTO_VEHICLE(p,u.car,seat);next=now+4000;
            }else if(next && range>6.f){
                // Approach separately. A passenger reaching the ambulance no
                // longer waits for the driver's 21-second retry to expire.
                vh::invoke<void>(approach,p,u.car,9000,2.f,2.f);
                next=now+static_cast<ULONGLONG>(std::clamp((range-3.f)*500.f,2000.f,9000.f));
            }else{
                vh::invoke<void>(0xB92F63573DF1AF55ull,p,u.car,10000,seat,1.8f,1);
                next=now+10500;
            }
        };
        board(driver,-1);board(other,0);
    }
    void tick(Unit& u,const Spec& s,Ped me,ULONGLONG now) {
        if(s.action==Action::RequestEMS && u.phase!=Phase::Boarding && u.phase!=Phase::Departing && !u.aided && !u.unavailable){
            // A marked patient can recover during assessment. That closes the
            // assignment without this crew having administered treatment.
            const bool closed=u.medicalAssignment && medicalScene.targetFor(u.medicalAssignment,u.shiftId)!=u.focus;
            if(closed || !exists(u.focus) || IS_ENTITY_DEAD(u.focus)){
                char lost[80];
                sprintf_s(lost,"EMS / patient lost / closed %d / exists %d / dead %d",
                    int(closed),int(exists(u.focus)),int(exists(u.focus) && IS_ENTITY_DEAD(u.focus)));
                fleetSample(lost);
                if(nextPatient(u,me,now))return;
                reportUnit(L"Patient unavailable or medical call closed.");
                if(u.phase==Phase::EnRoute){finish(u);return;}
                u.unavailable=true;
                if(u.phase!=Phase::Working)returnMedics(u,now);
            }else if(u.phase==Phase::Working && treatmentTimeout(u,now)){
                u.unavailable=true;
            }
        }
        if(s.action==Action::RequestGround)checkPatrolFinish(u,now);
        // A preset can finish streaming after the initial successful fit.
        if(u.checkMarkingsAt && now>=u.checkMarkingsAt && u.markings && closeTo(me,u.car,180.f)){
            u.checkMarkingsAt=0;
            u.markings=serviceTrim(u.car,s.action,u.patrolKit);
            if(u.patrolKit)logPatrolKit(u,false);
            if(!u.markings){
                u.trimRetries=0;u.nextTrim=now+1000;
                fleetSample("Responder / markings lost during streaming / queued repair");
            }
        }
        if(!u.markings && u.trimRetries<5 && now>=u.nextTrim && closeTo(me,u.car,180.f)){
            u.nextTrim=now+2500;++u.trimRetries;
            if(::fleet::hasAppearance(u.car))u.markings=serviceTrim(u.car,s.action,u.patrolKit);
            if(u.patrolKit && (u.markings || u.trimRetries==5))logPatrolKit(u,false);
            if(u.markings && u.phase==Phase::EnRoute && s.action!=Action::RequestAir)signal(u.car,true);
            if(!u.markings && u.trimRetries==5)reportUnit(std::wstring(s.name)+L" is responding. Vehicle livery could not be confirmed.");
        }
        if(twoPerson(s.action) && (!exists(u.partner) || IS_ENTITY_DEAD(u.partner))){
            finish(u);reportUnit(std::wstring(s.name)+L" lost part of its crew. Request a replacement.");return;
        }
        if(s.action==Action::RequestEMS && !u.reportedContact && vh::runtime.exists(0xAADF1C2C629B28BFull)){
            vh::invoke<void>(0xAADF1C2C629B28BFull,u.crew,TRUE);
            vh::invoke<void>(0xAADF1C2C629B28BFull,u.partner,TRUE);
            u.reportedContact=true;
        }
        if(twoPerson(s.action) && (u.phase==Phase::Working || u.phase==Phase::Parking) && now>=u.nextSirenCheck){
            u.nextSirenCheck=now+2000;
            if(vh::runtime.exists(PatrolSiren::lights) && !vh::invoke<bool>(PatrolSiren::lights,u.car))
                signal(u.car,true,false);
        }
        if(twoPerson(s.action) && u.phase==Phase::Working){
            u.contactMarker.update(s.action==Action::RequestEMS?"Paramedic":"Firefighter",position(u.crew),"blip_style_objective",false,nullptr,true);
            if(IS_PED_ON_FOOT(u.partner)){
                if(s.action==Action::RequestEMS)supportPatient(u,me,now);
            }else if(GET_ENTITY_SPEED(u.car)<1.f && now>=u.nextPartnerExit){
                TASK_LEAVE_VEHICLE(u.partner,u.car,0,{},0,0);u.nextPartnerExit=now+4000;
            }
        }
        auto point=position(u.car);
        auto markerName=std::string(s.marker);
        if(u.patrolNumber)markerName+=" 17A"+std::to_string(u.patrolNumber);
        u.marker.update(markerName.c_str(),point,"blip_style_mission",false,nullptr,true);
        if(s.action==Action::RequestAir) {
            if(GET_PED_IN_VEHICLE_SEAT(u.car,-1)!=u.crew) {finish(u);reportUnit(L"Air support lost the pilot.");return;}
            const auto subject=airTarget(me);
            bool sight=false;
            if(subject!=me && closeTo(u.car,subject,200.f) && point.z-position(subject).z>8.f){
                sight=HAS_ENTITY_CLEAR_LOS_TO_ENTITY(u.crew,subject,TRUE,FALSE);
                if(!sight && !IS_PED_ON_FOOT(subject)){
                    const auto vehicle=GET_VEHICLE_PED_IS_USING(subject,FALSE);
                    sight=exists(vehicle) && GET_PED_IN_VEHICLE_SEAT(vehicle,-1)==subject &&
                        HAS_ENTITY_CLEAR_LOS_TO_ENTITY(u.car,vehicle,TRUE,FALSE);
                }
            }
            if(sight)u.lastSighting=now;
            else if(subject!=me && subject==u.focus && u.visual && now-u.lastSighting<=1500)sight=true;
            const auto target=sight?subject:me;
            if(target!=u.focus || now>=u.nextTask) {
                u.focus=target; u.nextTask=now+8000;
                vh::invoke<void>(chase,u.crew,target,Vector3{0,-22.f,48.f,0});
            }
            const bool overhead=std::hypot(point.x-position(target).x,point.y-position(target).y)<85.f && point.z-position(target).z>10.f;
            if(overhead && u.phase==Phase::EnRoute) {u.phase=Phase::Working;u.expires=now+240000; reportUnit(L"Air support overhead.");}
            if(sight!=u.visual)reportUnit(sight?L"Air unit has the suspect in sight.":L"Air unit lost visual. Returning to the requesting officer.");
            u.visual=sight;
            if(sight)u.expires=now+240000;
            const bool blip=sight && !chaseMarkerExpired(target);
            u.contactMarker.update(blip?"Air unit sighting":"",blip?position(target):Vector3{},"blip_style_objective",false,nullptr,true);
            return;
        }
        if(s.action==Action::RequestEMS && (u.aided || u.unavailable) && u.phase==Phase::Working){
            if(nextPatient(u,me,now))return;
            if(u.second.focus.valid())return;
            returnMedics(u,now);
            if(u.aided)reportUnit(L"EMS clearing. Crew returning to the ambulance.");
        }
        if(u.phase==Phase::Boarding || u.phase==Phase::Departing){departure(u,me,now);return;}
        if(s.action==Action::RequestGround && (u.phase==Phase::Working || u.phase==Phase::Parking)){
            if(groundPursuit(me).driver.valid()){
                if(GET_PED_IN_VEHICLE_SEAT(u.car,-1)==u.crew){
                    u.phase=Phase::EnRoute;u.pursuitCar={};signal(u.car,true);
                }else{
                    if(now>=u.nextDrive && IS_VEHICLE_SEAT_FREE(u.car,-1)){
                        vh::invoke<void>(0xB92F63573DF1AF55ull,u.crew,u.car,12000,-1,2.2f,1);
                        u.nextDrive=now+12000;
                    }
                    return;
                }
            }
        }
        if(u.phase==Phase::EnRoute) {
            if(GET_PED_IN_VEHICLE_SEAT(u.car,-1)!=u.crew) {finish(u);reportUnit(L"Ground response lost its driver.");return;}
            if(now>=u.nextSirenCheck){
                u.nextSirenCheck=now+1000;
                if((vh::runtime.exists(PatrolSiren::lights) && !vh::invoke<bool>(PatrolSiren::lights,u.car)) ||
                   (vh::runtime.exists(PatrolSiren::audio) && !vh::invoke<bool>(PatrolSiren::audio,u.car)))signal(u.car,true);
            }
            if(s.action==Action::RequestGround) {
                if(pursueDriver(u,me,now)) return;
                if(u.pursuitCar.valid()) {
                    // Resume the normal escort or park near the officer once the driver leaves.
                    u.pursuitCar={};u.focus=me;u.nextDrive=0;u.lastProgress=0;
                }
            }
            // Re-route to the incident after a bail-out even when the officer drives on.
            Ped sceneSubject{};
            if(s.action==Action::RequestGround){
                for(auto subject:withIncidentPeds(activeRunner(),trafficStop.driver,suspect)){
                    if(exists(subject) && !IS_PED_DEAD_OR_DYING(subject,FALSE) && !hasCustodyRestraint(subject)){
                        sceneSubject=subject;break;
                    }
                }
                if(!sceneSubject.valid())u.needsCurb=false;
                if(sceneSubject.valid() && (u.focus!=sceneSubject || (now>=u.nextDrive && (u.needsCurb || distance(position(sceneSubject),u.scene)>12.f)))){
                    u.scene=position(sceneSubject);u.focus=sceneSubject;u.nextDrive=now+4000;
                    float course=0;Vector3 destination{};
                    u.needsCurb=!roadPoint(u.scene,destination,course,42.f);
                    if(!u.needsCurb){
                        u.curb=destination;
                        TASK_VEHICLE_DRIVE_TO_COORD(u.crew,u.car,u.curb,17.f,0,GET_ENTITY_MODEL(u.car),786468,6.f,0.f);
                    }
                    u.startDistance=u.nearestScene=distance(point,u.scene);u.lastProgress=0;u.routeBest=10000.f;
                }
                // A failed probe must not park the crew at the old call or
                // player's curb. Retry while distant, go on foot when close.
                if(u.needsCurb){
                    if(distance(point,u.scene)>35.f || std::abs(point.z-u.scene.z)>5.f)return;
                    u.needsCurb=false;u.curb=point;
                }
            }
            if(s.action==Action::RequestGround && !sceneSubject.valid() && !IS_PED_ON_FOOT(me) && vh::runtime.exists(0xA0CFDBFFF0591B48ull)){
                const auto squad=GET_VEHICLE_PED_IS_USING(me,FALSE);
                if(exists(squad) && squad!=u.car && GET_ENTITY_SPEED(squad)>2.f){
                    if(!u.focus.valid() || now>=u.nextDrive){
                        vh::invoke<void>(0xA0CFDBFFF0591B48ull,u.crew,u.car,squad,-1,23.f,786468,12.f);u.nextDrive=now+9000;u.focus=me;
                    }
                    u.scene=position(me);u.expires=now+120000;return;
                }
            }
            if(s.action==Action::RequestGround && u.focus==me){
                float heading=0;u.scene=position(me);u.focus={};
                if(roadPoint(u.scene,u.curb,heading,42.f))TASK_VEHICLE_DRIVE_TO_COORD(u.crew,u.car,u.curb,14.f,0,GET_ENTITY_MODEL(u.car),786468,6.f,0.f);
                u.startDistance=u.nearestScene=distance(point,u.scene);u.lastProgress=0;
            }
            const float sceneRange=distance(point,u.scene);
            u.nearestScene=(std::min)(sceneRange,u.nearestScene);
            // A vehicle following the traffic network can pass parallel to the target curb on a divided road.
            const bool passed=sceneRange<=68.f && std::abs(point.z-u.scene.z)<6.f && u.nearestScene<=60.f &&
                u.startDistance-u.nearestScene>=6.f && sceneRange-u.nearestScene>=.65f;
            const float curbRange=distance(point,u.curb);
            if(curbRange+2.f<u.routeBest || !u.lastProgress){u.routeBest=curbRange;u.lastProgress=now;}
            const bool stalled=now-u.lastProgress>=10000 && GET_ENTITY_SPEED(u.car)<1.f;
            const bool walkable=sceneRange<=55.f && std::abs(point.z-u.scene.z)<5.f;
            const bool enteringDropoff=u.forecourtRoute && curbRange<=26.f && sceneRange<=65.f && std::abs(point.z-u.scene.z)<5.f;
            const bool medicalRoad=s.action==Action::RequestEMS && !u.forecourtRoute;
            const bool passedDropoff=passed && (!medicalRoad || u.routeBest<=12.f);
            if(curbRange>(medicalRoad?7.f:14.f) && !enteringDropoff && !passedDropoff && !(stalled && walkable)){
                if(now>=u.nextDrive && (stalled || sceneRange>u.nearestScene+14.f)){
                    TASK_VEHICLE_DRIVE_TO_COORD(u.crew,u.car,u.curb,14.f,0,GET_ENTITY_MODEL(u.car),786468,6.f,0.f);
                    u.nextDrive=now+8000;
                }
                return;
            }
            u.phase=Phase::Parking;u.nextBrake=0;
            if(twoPerson(s.action))signal(u.car,true,false);
            else signal(u.car,false);
        }
        if(u.phase==Phase::Parking) {
            const float speed=GET_ENTITY_SPEED(u.car);
            if(speed>1.f) {
                // Decelerate over stopping distance. Never task a crew member to exit a moving vehicle.
                if(now>=u.nextBrake){BRING_VEHICLE_TO_HALT(u.car,std::clamp(speed*1.4f,4.f,28.f),4500,FALSE,FALSE);u.nextBrake=now+2500;}
                return;
            }
            if(!IS_PED_ON_FOOT(u.crew)) {
                if(now>=u.nextTask) {TASK_LEAVE_VEHICLE(u.crew,u.car,0,{},0,0);u.nextTask=now+3500;}
                return;
            }
            u.phase=Phase::Working;u.nextTask=0;u.expires=now+120000;
            if(s.action==Action::RequestGround && u.patrolNumber)backupTransmission(u.shiftId,u.patrolNumber,false);
            reportUnit(s.action==Action::RequestGround?L"Patrol backup parked. Officer approaching on foot.":std::wstring(s.name)+L" on scene.");
        }
        if(now>=u.nextTask) {u.nextTask=now+3500;work(u,s.action,me);}
    }
    void update(Ped me,bool duty,unsigned generation) {
        const auto now=GetTickCount64();
        if(duty && now<nextTick) return;
        nextTick=now+500;
        for(auto& u:units) {
            const size_t i=u.kind;
            if(!u.car.valid()) continue;
            try {
                if(!duty || generation!=u.shiftId || !exists(me) || !exists(u.car) || IS_ENTITY_DEAD(u.car) ||
                   !exists(u.crew) || IS_PED_DEAD_OR_DYING(u.crew,FALSE) || now>=u.expires) {
                    if(duty && generation==u.shiftId){
                        if(u.phase==Phase::Boarding || u.phase==Phase::Departing){
                            fleetSample(u.phase==Phase::Boarding?"EMS / crew boarding timed out":"EMS / exit route timed out");
                            reportUnit(L"EMS departure blocked. Unit stood down.");
                        }
                        else if(types[i].action==Action::RequestGround && u.phase==Phase::Working && !u.reportedContact)
                            reportUnit(L"Backup officer could not reach you on foot. Unit stood down.");
                        else if(types[i].action==Action::RequestEMS && !u.aided)
                            reportUnit(L"EMS could not confirm patient recovery.");
                        else reportUnit(std::wstring(types[i].name)+(u.phase==Phase::Working?L" cleared the scene.":L" could not reach the scene. Unit stood down."));
                    }
                    finish(u); continue;
                }
                tick(u,types[i],me,now);
            } catch(const vh::Missing&) {finish(u);reportUnit(std::wstring(types[i].name)+L" tracking interface unavailable.");}
        }
    }
};
Responders responders;
