// Runs on the ViceHook script fiber. Only entities created here belong to this call.
#include "medical-scene.inc"
#include "vehicle-pursuit.inc"
#include "shop-bag.inc"
// Keep the mod-created car identifiable during recovery after tracking ends.
Vehicle incidentVehicle{};
bool (*standFloor)(gps::Position,float&)=gps::collisionFloor; // the tests put their own ground here
struct PriorityScene {
    const TownCall* call=nullptr;
    unsigned generation=0;
    unsigned assignment=0;
    std::array<Marker,dispatchSites::maxActors> markers;
    size_t actorCount=1;
    static constexpr float stolenStreamRadius=225.f, stolenSpawnRadius=150.f, stolenPursuitRadius=80.f;
    static constexpr float shotsStreamRadius=300.f, shotsSpawnRadius=200.f, shotsContactRadius=150.f;
    bool shotsContact=false;
    unsigned shotsInRange=0;
    unsigned carIndex=0;
    const dispatchSites::Site* site=nullptr;
    enum class Result { Pending, Cuffed, Down, Escaped, Cleared };
    std::array<Result,dispatchSites::maxActors> results{};
    unsigned closeCasualties=0;
    bool nearCasualty(Ped me){
        unsigned mask=0;
        if(started && exists(me))for(size_t i=0;i<results.size();++i)
            if(results[i]==Result::Down && exists(incidentPeds[i]) && closeTo(me,incidentPeds[i],6.f))mask|=1u<<i;
        if(mask!=closeCasualties){
            fleetSample(mask?"Incident / casualty within 6 m / passive searches paused":"Incident / outside casualty range");
            closeCasualties=mask;
        }
        return mask!=0;
    }
    Vehicle vehicle{};
    // 1.0.2.1 script 21e8b892:0006a9..0006cb. The installed part, including
    // trim differences within a model, decides whether the alarm can sound.
    static constexpr unsigned alarmSlot=0x02c719adu;
    static constexpr uint64_t startAlarm=0x8CE5AE8F25EDCFF7ull,alarmActive=0xBADBA0A62170658Bull;
    ULONGLONG alarmCheck=0;
    void startStolenAlarm(){
        if(!vh::runtime.exists(getPart) || !vh::runtime.exists(startAlarm)){
            fleetSample("Stolen car / alarm interface unavailable");return;
        }
        const auto part=vh::invoke<unsigned>(getPart,vehicle,alarmSlot);
        const bool active=vh::runtime.exists(alarmActive) && vh::invoke<bool>(alarmActive,vehicle);
        if(part && !active){
            vh::invoke<void>(startAlarm,vehicle);
            alarmCheck=GetTickCount64()+250;
        }
        char line[160];
        sprintf_s(line,"Stolen car / %ls / alarm part %08X / %s",stolen::cars[carIndex].name,part,
                  active?"already active":part?"native start requested, stock duration":"no installed alarm");
        fleetSample(line);
    }
    Ped clerk{};
    bool clerkPlaced=false;
    std::array<Surrender,dispatchSites::maxActors> sceneCompliance{};
    // The clerk and patrol officer have their own tasks. Neither should own
    // the shop suspects' fallback clips, even when orders overlap.
    std::array<CustodyClips,4> shopPoses{};
    Surrender clerkCompliance{};
    bool bagObserved=false;
    unsigned shopRetries=0;
    ULONGLONG nextClerkSearch=0;
    BusinessAlarm shopAlarm;
    std::optional<Vector3> counter;
    ULONGLONG nextLookout=0;
    bool clerkApproach=false;
    void playAlarm(Vector3 origin,Vector3 here){
        const auto source=counter.value_or(origin);
        const bool unresolved=std::find(results.begin(),results.begin()+actorCount,Result::Pending)!=results.begin()+actorCount;
        if(!unresolved || !StoreAlarm::volume || distance(source,here)>115.f){shopAlarm.stop();return;}
        float pan=0.f;
        constexpr uint64_t lens=0x13D4BE90ACAD1FDAull,rotation=0x7A22D9359FD97A42ull;
        if(!BusinessAlarm::recording.empty() && vh::runtime.exists(lens) && vh::runtime.exists(rotation)){
            const auto camera=vh::invoke<Vector3>(lens);
            const auto angle=vh::invoke<Vector3>(rotation,2).z;
            if(distance(camera,here)<25.f && std::isfinite(angle)){
                here=camera;
                const float dx=source.x-here.x,dy=source.y-here.y;
                pan=(dx*std::cos(angle)+dy*std::sin(angle))/(std::max)(1.f,std::hypot(dx,dy));
            }
        }
        shopAlarm.update(distance(source,here),pan,true);
    }
    static constexpr uint64_t handbrake=0x3B1668EF6E41AE51ull;
    bool driverWaiting=false,shopContact=false,checkStoreEnclosure=false;
    ULONGLONG seatMissingSince=0;
    std::array<ULONGLONG,dispatchSites::maxActors> retryFlight{};
    bool started=false,driveIssued=false;
    bool exteriorEscape=false,exteriorBlocked=false;
    ULONGLONG retry=0,nextStream=0;
    int pinnedRoom=0;
    // Two suspects followed by the optional store clerk.
    static constexpr uint64_t models[]{0x7a6604249727b63full,0xfd8be3600d59cc8bull,0x70831d2253db2ca9ull};
    std::array<size_t,dispatchSites::maxActors> nextModel{{0,1}};
    bool modelsRequested=false;
    static constexpr uint64_t pinRoom=0x4097FE9742C2CC15ull,unpinRoom=0x7EB09FAAF802E5F4ull;
    int storeInterior=0;
    std::array<float,3> storeFloorZ{};
    std::array<bool,3> coveredStoreFloor{};
    std::array<ULONGLONG,3> storeRoomDeadline{};
    bool shopTracked=false,shopStreamReached=false,shopPlacementReached=false;
    std::wstring_view lastShopWait{};
    FlightDrive flight;
    unsigned documentedCombat=0,storePlan=0,runnerMask=0,surrenderMask=0,armedMask=0,shopSightings=0;
    ULONGLONG shopContactSince=0,nextLootAttempt=0,nextRunnerCheck=0;
    Vector3 lastRunnerPoint{};
    std::optional<Vector3> shopExit;
    bool routingOut=false;
    unsigned lootAttempts=0;
    ShopBag loot;
    static constexpr unsigned bananaPlan=3;
    ULONGLONG revealUntil=0;
    static constexpr Vector3 storefront{-2003.62f,-5352.98f,5.17f,0};
    static bool atMarket(Vector3 p){return std::hypot(p.x-storefront.x,p.y-storefront.y)<1.f;}
    // ky28_gas_1, sales room 0450B257. Only use furniture-clear spaces
    // on opposite sides of the counter and in the aisle facing the entrance.
    static constexpr Vector3 marketCenter{-2000.3994f,-5352.8109f,5.22866f,0};
    static constexpr Vector3 marketHinge{-2003.4518f,-5353.5054f,5.2262f,0};
    static constexpr Vector3 marketClerk{-2001.1534f,-5346.6159f,marketCenter.z,0};
    static constexpr Vector3 marketRunner{-2001.0069f,-5348.7108f,marketCenter.z,0};
    static constexpr Vector3 marketLookout{-2001.653f,-5353.3772f,marketCenter.z,0};
    static bool insideMarket(Vector3 p,float inset=.15f) {
        const float x=p.x-marketCenter.x,y=p.y-marketCenter.y;
        return std::abs(.997564f*x+.069756f*y)<=3.15f-inset &&
               std::abs(-.069756f*x+.997564f*y)<=7.425f-inset &&
               p.z>=marketCenter.z-.2f && p.z<=marketCenter.z+1.25f;
    }
    static bool atMarketRole(Vector3 p,Vector3 role,bool actor=false) {
        // Some ped origins are above their feet. Never relax the floor or XY check.
        return insideMarket(p,.45f) && std::hypot(p.x-role.x,p.y-role.y)<=.25f &&
               std::hypot(p.x-marketHinge.x,p.y-marketHinge.y)>=1.57f &&
               (actor || p.z<=marketCenter.z+.2f);
    }
    Vector3 marketRole(size_t slot) const {
        if(slot==2)return {-2001.32f,-5351.04f,marketCenter.z,0};
        return slot==runnerSlot()?marketRunner:marketLookout;
    }
    // ViceHook spawn headings are radians, zero north and positive west.
    static float facing(Vector3 from,Vector3 to) {
        return std::atan2(from.x-to.x,to.y-from.y);
    }
    bool bananaShop() const {return call && call->incident==Incident::StoreAlarm && storePlan==bananaPlan;}
    static unsigned selectStore(unsigned roll,unsigned& previous) {
        // Independent draw. The no-repeat rule applies only to ordinary plans.
        return roll==0?bananaPlan:nextPlan(previous,3);
    }
    size_t runnerSlot() const {return !marketCrew && storePlan==1?1:0;}
    #include "market-crew.inc"
    unsigned talkableShopMask() const {
        if(!started || !call || call->incident!=Incident::StoreAlarm || !shopContact) return 0;
        unsigned mask=0;
        for(unsigned i=0;i<actorCount;++i) {
            if(results[i]==Result::Pending && (surrenderMask&(1u<<i)) && sceneCompliance[i].confirmed)
                mask|=1u<<i;
        }
        return mask;
    }
    void establishShopContact(Ped me,Vector3 here,Vector3 anchor,ULONGLONG now=GetTickCount64()) {
        if(shopContact)return;
        if(standoffOutside()){
            if(std::hypot(here.x-anchor.x,here.y-anchor.y)>standoffRadius)return;
            shopContact=true;shopMarkerUntil=now+10000;
            reportShop(L"Armed standoff outside the store. Take cover.");
            return;
        }
        const bool market=atMarket(anchor);
        const bool inRoom=market && insideMarket(here);
        // Only the waiting-driver branch reacts by distance. Standoffs
        // still require the original forecourt sight or interior contact.
        const auto range=std::hypot(here.x-anchor.x,here.y-anchor.y);
        const bool getaway=market && marketCrew && storePlan==1 && driverWaiting;
        if(getaway && !(range<=getawayRunRadius))return;
        // A marked unit arriving on the forecourt is visible before entry.
        // A wall or a drive past the side of the building isn't contact.
        const bool forecourt=marketCrew && market && !inRoom && here.x<storefront.x &&
            std::abs(here.y-storefront.y)<=9.f && std::hypot(here.x-anchor.x,here.y-anchor.y)<=14.f;
        if(!getaway && ((market && !inRoom && !forecourt) || (!forecourt && !IS_PED_ON_FOOT(me)) || range>14.f ||
           std::abs(here.z-storeFloorZ[0])>2.5f)) {shopSightings=0;shopContactSince=0;return;}
        unsigned visibleSubjects=0;
        for(unsigned i=0;i<insideCrew;++i) {
            const auto ped=incidentPeds[i];
            if(results[i]!=Result::Pending || !exists(ped) || IS_PED_DEAD_OR_DYING(ped,FALSE) || hasCustodyRestraint(ped))continue;
            if(closeTo(me,ped,17.f) && (forecourt ? HAS_ENTITY_CLEAR_LOS_TO_ENTITY(ped,me,TRUE,FALSE)
                : IS_ENTITY_ON_SCREEN(ped) && HAS_ENTITY_CLEAR_LOS_TO_ENTITY(me,ped,TRUE,FALSE)))
                visibleSubjects|=1u<<i;
        }
        // Looking away or a shelf blocking the camera must not freeze an
        // encounter once the officer is actually in the same shop.
        const bool inside=market?inRoom:(storeInterior && GET_INTERIOR_FROM_ENTITY(me)==storeInterior);
        if(!getaway && !visibleSubjects && !inside){shopContactSince=0;return;}
        shopSightings|=visibleSubjects;
        if(!shopContactSince)shopContactSince=now;
        if(getaway || visibleSubjects || now-shopContactSince>=1500) {
            shopContact=true;
            if(clerkCompliance.next && exists(clerk) && !IS_ENTITY_DEAD(clerk)){
                Surrender::retain(clerk,false);
                if(taskRunning(clerk,97) && vh::runtime.exists(Surrender::duration))
                    vh::invoke<void>(Surrender::duration,clerk,4000);
            }
            clerkCompliance={};
            if(getaway){
                char line[128];
                sprintf_s(line,"Shop / getaway boarding triggered / officer %.1f m from shop / boarding radius %.0f m",
                          range,getawayRunRadius);
                fleetSample(line);
                reportShop(L"The crew is heading for the getaway car.");
                return;
            }
            if(forecourt)fleetSample("Shop / crew saw officer outside before entry");
            reportShop(forecourt?L"The 24/7 crew spotted you outside.":L"Officer has visual contact at the 24/7.");
        }
    }
    void reactAtShop(size_t i,Ped me,Ped ped) {
        if(IS_PED_CUFFED(ped) || taskRunning(ped,106))return;
        const unsigned bit=1u<<i;
        if(bananaShop()){
            if(surrenderMask&bit)return;
            const auto now=GetTickCount64();
            if(i==runnerSlot()){
                if(!revealUntil){
                    revealUntil=now+1900;
                    TASK_TURN_PED_TO_FACE_ENTITY(ped,me,1500,0.f,0.f,0.f);
                    instruction=exists(clerk)?L"Clerk reports a banana. Check both suspects.":
                        L"Dispatch reports a banana at the counter.";
                    reportShop(instruction);
                    return;
                }
                if(now<revealUntil)return;
                loot.drop();
                instruction=exists(clerk)?L"Surrender requested. Interview the clerk.":
                    L"Surrender requested. Check the counter.";
            }
            sceneCompliance[i].start(ped,me,now,false,shopPoses[i]);
            surrenderMask|=bit;
            return;
        }
        if(i==runnerSlot()) {
            const auto now=GetTickCount64();
            const bool sent=(runnerMask&bit)!=0;
            if(sent){
                if(now<retryFlight[i] || now<nextRunnerCheck)return;
                nextRunnerCheck=now+3500;
                const bool moving=distance(position(ped),lastRunnerPoint)>1.5f;
                lastRunnerPoint=position(ped);
                if(k9Holding(ped))return; // stationary on purpose; no retry is spent
                if(routingOut && shopExit && moving && distance(lastRunnerPoint,*shopExit)>2.f)return;
                if(!routingOut && moving){shopRetries=0;return;}
                if(!routingOut && shopRetries>=2)return;
                if(!routingOut)++shopRetries;
                // A native flee can get stuck at a counter. Route to the last
                // outdoor approach on foot, then resume flight past the door.
                constexpr uint64_t goTo=0x8705C177A43BB734ull;
                if(!routingOut && !moving && shopExit && distance(lastRunnerPoint,*shopExit)>2.f &&
                   std::abs(lastRunnerPoint.z-shopExit->z)<2.5f && vh::runtime.exists(goTo)){
                    CLEAR_PED_TASKS(ped,TRUE,FALSE);
                    vh::invoke<void>(goTo,ped,*shopExit,3.f,Entity{},FALSE,0u,0.f);
                    routingOut=true;fleetSample("Shop / runner stalled / routing outside");return;
                }
                routingOut=false;
            }else {
                if(k9Holding(ped))return; // the first order waits too, still unsent
                shopRetries=0;routingOut=false;
                noteScenario(ped,"shop contact");
                lastRunnerPoint=position(ped);
            }
            if(sent || !FootFlight::active(ped)){
                CLEAR_PED_TASKS(ped,TRUE,FALSE);
                FootFlight::run(ped,me);
            }
            runnerMask|=bit;retryFlight[i]=now+3500;
            if(!sent)reportShop(exteriorEscape?L"Robbery suspect fleeing on foot.":L"Watch the shop exit for the runner.");
            return;
        }
        if((surrenderMask|armedMask)&bit)return;
        if(storePlan==2 && !IS_PED_ARMED(ped,4) && HAS_PED_GOT_WEAPON(ped,0x5875b5dcu,0,FALSE) &&
           vh::runtime.exists(0xAB6883F352096D4Dull))vh::invoke<void>(0xAB6883F352096D4Dull,ped,0x5875b5dcu,TRUE,0,FALSE,FALSE,0);
        if(storePlan==2 && IS_PED_ARMED(ped,4)){
            CLEAR_PED_TASKS(ped,TRUE,FALSE);
            TASK_COMBAT_PED(ped,me,0,0,0,0);armedMask|=bit;
            instruction=L"Armed accomplice at the counter.";
        } else {
            sceneCompliance[i].start(ped,me,GetTickCount64(),false,shopPoses[i]);surrenderMask|=bit;
            instruction=L"Surrender order given to the accomplice.";
        }
        reportShop(instruction);
    }
    bool driverSurrenders=false,hadVisual=true;
    Vector3 lastSeen{};
    ULONGLONG sightTime=0;
    static unsigned nextPlan(unsigned& previous,unsigned count) {
        static std::mt19937 rng(std::random_device{}());
        if(previous>=count) previous=std::uniform_int_distribution<unsigned>(0,count-1)(rng);
        else previous=(previous+std::uniform_int_distribution<unsigned>(1,count-1)(rng))%count;
        return previous;
    }
    bool visual(Ped me,Ped driver) const {
        return closeTo(me,driver,145.f) && IS_ENTITY_ON_SCREEN(driver) && HAS_ENTITY_CLEAR_LOS_TO_ENTITY(me,driver,TRUE,FALSE);
    }
    void trackDriver(Ped me,Ped driver,ULONGLONG now) {
        // Looking the other way does not lose a driver close by, and neither does a car passing between.
        const bool inSight=(closeTo(me,driver,60.f) || IS_ENTITY_ON_SCREEN(driver)) && HAS_ENTITY_CLEAR_LOS_TO_ENTITY(me,driver,TRUE,FALSE) || unitSees(driver);
        // The marker goes at the same moment (PursuitLocator), so the message and the map never disagree.
        if(!inSight && hadVisual && now-sightTime<PursuitLocator::keep)return;
        if(inSight) {
            lastSeen=position(driver); sightTime=now;buffaloLocator.seen(now);
            if(!hadVisual) {instruction=L"Dispatch: visual regained."; report(instruction);}
            // PatrolIntel owns timed road and direction reports for all pursuits.
        } else if(hadVisual) {instruction=L"Visual lost. Search the last known street."; report(instruction);}
        hadVisual=inSight;
    }
    int nearestMetres=-1,spawnMetres=-1;
    std::optional<Vector3> walked;
    const wchar_t* instruction=L"Approach the assigned location.";

    void publish(const wchar_t* text,bool finished=false) const {
        std::lock_guard<std::mutex> lock(gate);
        statusId=call->id; statusShift=generation; statusAssignment=assignment; activeStatus={text,started,finished};
        if(started) {
            activeStatus.spawnMetres=spawnMetres;
            activeStatus.nearestMetres=finished?-1:nearestMetres;
            if(call->incident==Incident::Medical) return;
            const size_t count=actorCount;
            for(size_t i=0;i<count;++i) {
                activeStatus.detained+=results[i]==Result::Cuffed;
                activeStatus.outstanding+=results[i]==Result::Pending;
                activeStatus.escaped|=results[i]==Result::Escaped;
            }
        }
    }
    void finish() {
        medicalScene.finish();storyReset();
        releaseModels();
        exteriorEscape=exteriorBlocked=false;
        insideCrew=2;marketCrew=false;shopMarkerUntil=boardingUntil=0;boardingMask=0;carTries=0;crewCheck={};exitOrders={};
        getawayTest=false;marketParking={};nextCarStage=0;earlyCarTries=0;closeCarTries=0;
        alarmCheck=0;
        storeFloorZ={};coveredStoreFloor={};storeRoomDeadline={};
        for(auto& pose:shopPoses)pose.release();
        sceneCompliance={};shopRetries=0;bagObserved=false;revealUntil=0;
        loot.clear();shopExit.reset();routingOut=false;lootAttempts=0;nextLootAttempt=nextRunnerCheck=0;
        if(driverWaiting && exists(vehicle) && vh::runtime.exists(handbrake)) vh::invoke<void>(handbrake,vehicle,FALSE);
        shopAlarm.stop();counter.reset();nextLookout=0;clerkApproach=false;
        seatMissingSince=0;driverWaiting=false; shopContact=false; checkStoreEnclosure=false; retryFlight={};
        storePlan=0;documentedCombat=0;
        for(size_t i=0;i<incidentPeds.size();++i) {
            markers[i].update("",{},"blip_style_objective");
            auto& ped=incidentPeds[i];
            if(exists(ped)) {
                if((surrenderMask&(1u<<i)) && !underOrder(ped) && ped!=pickupPassenger && !IS_ENTITY_DEAD(ped))
                    Surrender::retain(ped,false);
                // A driver released at the wheel never reached the on-foot handoff,
                // which is where the pursuit otherwise stops keeping their task.
                if(ped==flight.keptDriver && !underOrder(ped) && ped!=pickupPassenger && !IS_ENTITY_DEAD(ped))
                    FlightDrive::keep(ped,false);
                if(!underOrder(ped) && ped!=pickupPassenger && !IS_ENTITY_DEAD(ped) && vh::runtime.exists(blockAmbientEvents))
                    vh::invoke<void>(blockAmbientEvents,ped,FALSE);
                if(ped==pickupPassenger) { /* Transport owns the passenger until delivery. */ }
                else if(keepSceneSubject(ped)) { /* Hold until the officer releases this person. */ }
                else if(holdForEms(ped,true)) {
                    // releaseEmsHeld clears any task left. Only stand down a
                    // suspect who is still up; never interrupt a downed patient.
                    if(!(surrenderMask&(1u<<i)) && IS_PED_ON_FOOT(ped) && !Escort::downed(ped)) CLEAR_PED_TASKS(ped,TRUE,FALSE);
                }
                else {
                    if(!IS_PED_DEAD_OR_DYING(ped,FALSE)) CLEAR_PED_TASKS(ped,TRUE,FALSE);
                    vh::invoke<void>(0xE9D4698BB68E2D07ull,&ped);
                }
            }
            ped={};
        }
        if(exists(clerk)) {
            if(clerkCompliance.next && !IS_ENTITY_DEAD(clerk))Surrender::retain(clerk,false);
            if(vh::runtime.exists(blockAmbientEvents)) vh::invoke<void>(blockAmbientEvents,clerk,FALSE);
            if(!holdForEms(clerk,false))vh::invoke<void>(0xE9D4698BB68E2D07ull,&clerk);
        }
        clerkCompliance={};clerk={}; clerkPlaced=false; nextClerkSearch=0; releasedFromStop={}; brokeFree={};
        if(exists(vehicle)) SET_VEHICLE_AS_NO_LONGER_NEEDED(reinterpret_cast<Any>(&vehicle));
        vehicle={}; incidentVehicle={}; started=false; driveIssued=false;
        resetActors(); actorCount=1; reportedPerson={}; approached=false; shotsContact=false; shotsInRange=0;
        runnerMask=surrenderMask=armedMask=shopSightings=0; shopContactSince=0; flight={}; buffaloLocator={}; hadVisual=true; sightTime=0;
        if(pinnedRoom) vh::invoke<void>(unpinRoom,pinnedRoom);
        pinnedRoom=0; nextStream=0; retry=0; buffaloAttempts=blockedSiteChecks=0; spawnMetres=-1; walked.reset(); storeInterior=0; closeCasualties=0; results={}; nextModel={0,1};
        shopTracked=shopStreamReached=shopPlacementReached=false; lastShopWait={};
        instruction=L"Approach the assigned location.";
        std::lock_guard<std::mutex> lock(gate);
        statusId.clear(); activeStatus={};
    }
    bool current() const {
        std::lock_guard<std::mutex> lock(gate);
        return desired.accepted && desired.duty && shift==generation && desired.assignment==assignment && desired.incident==call->id;
    }
    bool modelPending=false; // The last spawn() failure was only a model still streaming.
    bool spawn(size_t slot,Vector3 spot,float heading) {
        Ped made{};
        modelPending=false;
        // Each slot advances independently if the runtime rejects its preferred model.
        const size_t first=nextModel[slot];
        for(size_t i=0;i<std::size(models);++i) {
            const size_t index=(first+i)%std::size(models);
            if(!vh::invoke<bool>(0x292E82253C0F6216ull,models[index])) continue;
            if(vh::runtime.spawnPed(models[index],spot,heading,&made) && exists(made)) break;
            nextModel[slot]=(index+1)%std::size(models);
            modelPending=true;
            instruction=L"Suspect model still loading. Dispatch will retry."; return false;
        }
        if(!made.valid()) { instruction=L"No dispatch suspect model available on this build. Request relief."; return false; }
        // The spawner can return a handle before the actor reaches its requested floor.
        auto landed=[&] {
            auto p=position(made);
            return gps::validDestination({p.x,p.y,p.z}) && distance(p,spot)<=4.f && std::abs(p.z-spot.z)<=1.8f;
        };
        for(unsigned frame=0;frame<12 && current() && exists(made) && !landed();++frame) vh::runtime.wait(0);
        if(!current() || !exists(made) || !landed()) {
            if(exists(made)) vh::invoke<void>(0x066C9A3A33F10EBFull,&made);
            instruction=L"Suspect placement failed. Dispatch will retry."; return false;
        }
        incidentPeds[slot]=made;
        vh::invoke<void>(0x37B27ED0E86B4B03ull,made,TRUE);
        return current();
    }
    bool safeFloor(Vector3 sample,Vector3& out,int interior) const {
        alignas(16) Vector3 p{};
        if(!vh::invoke<bool>(0x75BE663549E37178ull,sample,TRUE,&p,0) ||
           !gps::validDestination({p.x,p.y,p.z}) || distance(sample,p)>8.f ||
           std::abs(sample.z-p.z)>2.f || GET_INTERIOR_AT_COORDS(p)!=interior) return false;
        out=p; return true;
    }
    // Sample an actual traffic lane beside the shop for its street-level datum.
    // The map height at the store itself can be the roof.
    bool shopStreetLevel(Vector3& anchor) const {
        alignas(16) Vector3 lane{};
        alignas(16) float heading=0;
        constexpr Vector3 probes[]{{},{18,0,0,0},{-18,0,0,0},{0,18,0,0},{0,-18,0,0}};
        for(auto p:probes) {
            if(GET_CLOSEST_VEHICLE_NODE_WITH_HEADING({anchor.x+p.x,anchor.y+p.y,anchor.z,0},reinterpret_cast<Any>(&lane),
               reinterpret_cast<Any>(&heading),1,3.f,FALSE) && gps::validDestination({lane.x,lane.y,lane.z}) &&
               std::hypot(lane.x-anchor.x,lane.y-anchor.y)<=65.f) { anchor.z=lane.z; return true; }
        }
        return false;
    }
    bool shopFloor(Vector3 p,Vector3 anchor,int room) const {
        if(!room || std::abs(p.z-anchor.z)>1.8f) return false;
        p.z+=.6f;
        return GET_INTERIOR_AT_COORDS(p)==room &&
            vh::invoke<int>(0xDE705969AFAB2E5Aull,p)==room &&
            !vh::invoke<bool>(0xAE81DA4D0D6EC694ull,p);
    }
    // Some ground-floor shops stream collision before they publish room IDs.
    // Probe the actual world collision from inside a standing person's space.
    // A ray cast down from above the building would return the roof.
    static bool shopRay(Vector3 from,Vector3 to,Vector3& end,Vector3& normal) {
        constexpr uint64_t cast=0x5CE1AA79C886F927ull,read=0xAEF704E212175383ull;
        if(!vh::runtime.exists(cast) || !vh::runtime.exists(read)) return false;
        const auto handle=vh::invoke<int>(cast,from,to,1,Entity{},7);
        alignas(16) uint64_t hit=0;
        alignas(16) Entity entity{};
        alignas(16) Vector3 at{},surface{};
        if(!handle || vh::invoke<unsigned>(read,handle,&hit,&at,&surface,&entity,FALSE)!=2 ||
           !hit || !gps::validDestination({at.x,at.y,at.z})) return false;
        const float dx=to.x-from.x,dy=to.y-from.y,dz=to.z-from.z;
        const float t=((at.x-from.x)*dx+(at.y-from.y)*dy+(at.z-from.z)*dz)/(dx*dx+dy*dy+dz*dz);
        if(!(t>=0.f && t<=1.f) || distance(at,{from.x+t*dx,from.y+t*dy,from.z+t*dz,0})>.2f) return false;
        end=at;normal=surface;return true;
    }
    enum class ShopProbe { NoFloor, NoCeiling, OpenSides, Enclosed };
    static ShopProbe coveredAisle(Vector3 sample,Vector3& floor) {
        const Vector3 from{sample.x,sample.y,sample.z+1.65f,0};
        Vector3 ceiling{},normal{};
        if(!shopRay(from,{sample.x,sample.y,sample.z-1.7f,0},floor,normal) ||
           normal.z<.65f || std::abs(floor.z-sample.z)>1.5f) return ShopProbe::NoFloor;
        if(!shopRay(from,{sample.x,sample.y,sample.z+10.f,0},ceiling,normal)) return ShopProbe::NoCeiling;
        const float height=ceiling.z-floor.z;
        if(normal.z>=-.5f || height<2.f || height>9.f) return ShopProbe::NoCeiling;
        // A roof over the pavement also passes the vertical rays. Require side walls
        // around the standing space, allowing one side to face an open shop door.
        constexpr Vector3 sides[]{{1,0,0,0},{-1,0,0,0},{0,1,0,0},{0,-1,0,0}};
        int walls=0;
        for(auto side:sides) {
            Vector3 wall{};
            if(shopRay(from,{from.x+side.x*14.f,from.y+side.y*14.f,from.z,0},wall,normal) &&
               distance(from,wall)>.65f && std::abs(normal.z)<.35f && normal.x*side.x+normal.y*side.y<-.4f)
                ++walls;
        }
        return walls>=3?ShopProbe::Enclosed:ShopProbe::OpenSides;
    }
    static constexpr Vector3 arrowForecourt{-2143.64f,-5226.41f,3.51f,0};
    static Vector3 pursuitAnchor(Vector3 source){
        if(std::hypot(source.x-arrowForecourt.x,source.y-arrowForecourt.y)<25.f)source.z=arrowForecourt.z;
        return source;
    }
    unsigned buffaloAttempts=0,blockedSiteChecks=0;
    static bool clearForBuffalo(Vector3 point,float radius){
        constexpr uint64_t occupied=0xBC7CEFEA7DA35C12ull;
        // Check people as well as traffic. Never move or delete ambient entities.
        return vh::runtime.exists(occupied) &&
               !vh::invoke<bool>(occupied,point,radius,FALSE,TRUE,TRUE,FALSE,FALSE,Entity{},FALSE);
    }
    // Room to pull away. A car parked a few metres ahead pins the driver before the chase begins.
    static bool clearAhead(Vector3 point,float heading){
        for(float step:{7.f,13.f})
            if(!clearForBuffalo({point.x-std::sin(heading)*step,point.y+std::cos(heading)*step,point.z,0},2.5f))return false;
        return true;
    }
    bool clearRoad(Vector3 anchor,Vector3 here,Vector3& road,float& heading,bool requireRoad=false) {
        constexpr Vector3 probes[]{{},{12.f,0,0,0},{-12.f,0,0,0},{0,12.f,0,0},{0,-12.f,0,0},
                                   {24.f,0,0,0},{-24.f,0,0,0},{0,24.f,0,0},{0,-24.f,0,0},
                                   {25.f,25.f,0,0},{-25.f,25.f,0,0},{25.f,-25.f,0,0},{-25.f,-25.f,0,0},
                                   {39.f,0,0,0},{-39.f,0,0,0},{0,39.f,0,0},{0,-39.f,0,0},
                                   {64.f,0,0,0},{-64.f,0,0,0},{0,64.f,0,0},{0,-64.f,0,0}};
        unsigned invalid=0,tooClose=0,blocked=0;
        if(requireRoad)++buffaloAttempts;
        const size_t count=requireRoad?std::size(probes):9;
        // Search inside the arrival radius first. Expand only when those lanes stay full.
        const float roadLimit=site && buffaloAttempts<=4 ? 40.f : call->incident==Incident::Pursuit?75.f:60.f;
        // On a failed creation or bad placement, don't keep picking exactly
        // the same node. Prefer the closest probes on the first attempt.
        const auto start=requireRoad?(buffaloAttempts-1)%count:0;
        for(size_t i=0;i<count;++i) {
            const auto offset=probes[(start+i)%count];
            Vector3 sample{anchor.x+offset.x,anchor.y+offset.y,anchor.z,0};
            alignas(16) Vector3 candidate{};
            alignas(16) float direction[4]{};
            // As with responder dispatch, a returned lane node is authoritative.
            // IS_POINT_ON_ROAD separately rejects lanes at forecourt boundaries.
            if(!GET_CLOSEST_VEHICLE_NODE_WITH_HEADING(sample,reinterpret_cast<Any>(&candidate),
                    reinterpret_cast<Any>(direction),1,3.f,FALSE) ||
               !gps::validDestination({candidate.x,candidate.y,candidate.z}) || !std::isfinite(direction[0]) ||
               std::hypot(anchor.x-candidate.x,anchor.y-candidate.y)>(requireRoad?roadLimit:45.f) ||
               (requireRoad && std::abs(candidate.z-anchor.z)>5.f)){++invalid;continue;}
            if(distance(here,candidate)<(requireRoad?8.f:4.f)){++tooClose;continue;}
            // On a full street a car with little room is still better than an empty call.
            if(requireRoad?!clearForBuffalo(candidate,3.5f) || (buffaloAttempts<=8 && !clearAhead(candidate,direction[0])):
                           vehicleAtPoint(candidate,3.5f)){++blocked;continue;}
            road=candidate;heading=direction[0];return true;
        }
        if(requireRoad && buffaloAttempts%10==1){
            char detail[128];
            sprintf_s(detail,"Stolen car / lane probes %zu / invalid %u / near officer %u / occupied %u / attempt %u",
                      count,invalid,tooClose,blocked,buffaloAttempts);
            fleetSample(detail);
        }
        return false;
    }
    void streamModels(uint64_t operation) const {
        auto apply=[operation](uint64_t key) {
            if(operation==FleetModel::request) vh::invoke<void>(operation,key,FALSE);
            else vh::invoke<void>(operation,key);
        };
        for(auto model:models) {
            if(vh::invoke<bool>(0x292E82253C0F6216ull,model)) apply(model);
        }
        if(call->incident==Incident::Pursuit) apply(stolen::cars[carIndex].model);
        if(marketCrew)apply(stolen::cars[0].model);
        const auto prop=bananaShop()?ShopBag::bananaModel:ShopBag::model;
        if(call->incident==Incident::StoreAlarm && vh::runtime.spawnObject &&
           vh::runtime.exists(ShopBag::isObjectModel) && vh::invoke<bool>(ShopBag::isObjectModel,prop))
            apply(prop);
    }
    void releaseModels() {
        if(!modelsRequested) return;
        streamModels(FleetModel::release);
        modelsRequested=false;
    }
    void streamScene(Vector3 anchor) {
        if(!modelsRequested && vh::runtime.exists(FleetModel::request) && vh::runtime.exists(FleetModel::release)) {
            streamModels(FleetModel::request);
            modelsRequested=true;
        }
        const bool market=call->incident==Incident::StoreAlarm && atMarket(anchor);
        requestSceneCollision(market?marketCenter:anchor);
        if(market && marketCrew && storePlan==1 && !driverWaiting)
            for(const auto& bay:marketBays)requestSceneCollision(bay.point);
        if(exteriorEscape || call->incident!=Incident::StoreAlarm || pinnedRoom || !vh::runtime.exists(pinRoom) || !vh::runtime.exists(unpinRoom)) return;
        if(market) {
            for(auto p:{marketCenter,marketRunner,marketLookout,marketClerk}) {
                p.z+=1.f;
                if(const int room=GET_INTERIOR_AT_COORDS(p)) {
                    vh::invoke<void>(pinRoom,room); pinnedRoom=room; break;
                }
            }
            return;
        }
        for(float x:storeOffsets) for(float y:storeOffsets) {
            auto room=GET_INTERIOR_AT_COORDS({anchor.x+x,anchor.y+y,anchor.z+1.f,0});
            if(!room) room=GET_INTERIOR_AT_COORDS({anchor.x+x,anchor.y+y,anchor.z,0});
            if(room) { vh::invoke<void>(pinRoom,room); pinnedRoom=room; return; }
        }
    }
    // Search the store's loaded floor from the dispatch point, even with the officer outside.
    static constexpr float storeOffsets[]{0.f,3.f,-3.f,6.f,-6.f,9.f,-9.f};
    bool marketFloor(Vector3 role,Vector3& spot,bool& covered,bool (*floorAt)(gps::Position,float&)=gps::collisionFloor) {
        if(!atMarketRole(role,role))return false;
        auto upper=role;upper.z+=1.f;
        const int room=GET_INTERIOR_AT_COORDS(upper);
        if(room && ((pinnedRoom && room!=pinnedRoom) || (storeInterior && room!=storeInterior)))return false;
        covered=!room;
        if(room){
            // A walkable result can snap across the counter or out to the sidewalk.
            // If that happens verify collision at the surveyed mark itself.
            if(!safeFloor(role,spot,room) || !atMarketRole(spot,role)){
                spot=role;
                if(!floorAt({role.x,role.y,role.z+1.65f},spot.z) &&
                   coveredAisle(role,spot)!=ShopProbe::Enclosed)return false;
            }
            if(!atMarketRole(spot,role) || !shopFloor(spot,marketCenter,room))return false;
            storeInterior=room;
        }else if(coveredAisle(role,spot)!=ShopProbe::Enclosed || !atMarketRole(spot,role))return false;
        return clearForBuffalo(spot,.5f);
    }
    bool storeFloor(Vector3 anchor,Vector3 here,size_t slot,Vector3& spot,
                    bool (*floorAt)(gps::Position,float&)=gps::collisionFloor) {
        if(atMarket(anchor)){
            if(marketFloor(marketRole(slot),spot,coveredStoreFloor[slot],floorAt) && distance(here,spot)>=1.6f &&
               std::none_of(incidentPeds.begin(),incidentPeds.begin()+slot,[&](Ped p){
                   return exists(p) && distance(position(p),spot)<1.6f;
               }))return true;
            instruction=L"Waiting for a clear floor at the 24/7 counter and entrance aisle.";
            return false;
        }
        for(float dx:storeOffsets) for(float dy:storeOffsets) {
            Vector3 sample{anchor.x+dx,anchor.y+dy,anchor.z,0};
            // A point at floor level can resolve to the exterior. Query inside the room volume.
            Vector3 upper=sample; upper.z+=1.f;
            auto room=GET_INTERIOR_AT_COORDS(upper);
            if(!room) room=GET_INTERIOR_AT_COORDS(sample);
            if(!room || (storeInterior && room!=storeInterior)) continue;
            if(!safeFloor(sample,spot,room)) {
                // An interior may have collision before its pedestrian navigation returns a point.
                // Reject terrain-only guesses, roofs, and surfaces outside the actual room.
                float floorZ=0;
                if(!floorAt({sample.x,sample.y,sample.z+1.8f},floorZ) || std::abs(sample.z-floorZ)>1.8f) continue;
                upper.z=floorZ+.8f;
                if(GET_INTERIOR_AT_COORDS(upper)!=room) continue;
                spot={sample.x,sample.y,floorZ,0};
            }
            if(!shopFloor(spot,anchor,room) || distance(here,spot)<1.6f ||
               (slot && distance(position(incidentPeds[0]),spot)<2.f)) continue;
            Vector3 physical{};
            if(checkStoreEnclosure && coveredAisle(spot,physical)!=ShopProbe::Enclosed) continue;
            storeInterior=room; coveredStoreFloor[slot]=false; return true;
        }
        // Limit the enclosed-space fallback to the measured 24/7 shop pin.
        constexpr float nearPin[]{0.f,2.6f,-2.6f};
        ShopProbe best=ShopProbe::NoFloor;
        for(float dx:nearPin) for(float dy:nearPin) {
            const auto probe=coveredAisle({anchor.x+dx,anchor.y+dy,anchor.z,0},spot);
            if(probe>best) best=probe;
            if(probe!=ShopProbe::Enclosed || distance(here,spot)<1.6f ||
               (slot && distance(position(incidentPeds[0]),spot)<2.f)) continue;
            coveredStoreFloor[slot]=true;
            return true;
        }
        switch(best) {
            case ShopProbe::NoFloor: instruction=L"Waiting for a confirmed shop floor or street-level floor collision."; break;
            case ShopProbe::NoCeiling: instruction=L"Ground found. Waiting for a confirmed shop interior or ceiling."; break;
            case ShopProbe::OpenSides: instruction=L"Covered outdoor space found. Waiting for shop walls or an interior."; break;
            case ShopProbe::Enclosed: instruction=L"Shop floor located. Waiting for room to place both suspects."; break;
        }
        return false;
    }
    bool tryStoreClerk(Ped me,Vector3 here,Vector3 anchor) {
        const auto now=GetTickCount64();
        if(clerkPlaced || now<nextClerkSearch || !vh::runtime.spawnPed) return false;
        const float range=std::hypot(here.x-anchor.x,here.y-anchor.y);
        if(range>50.f)return false;
        anchor.z=storeFloorZ[0];
        const auto runner=incidentPeds[runnerSlot()];
        const bool market=atMarket(anchor);
        // Set the scene before the officer walks in. Use the verified suspect
        // interior even when the officer is still driving past the front door.
        const bool enclosed=std::all_of(coveredStoreFloor.begin(),coveredStoreFloor.begin()+insideCrew,[](bool v){return v;});
        const bool staged=!shopContact && exists(runner) && !underOrder(runner) &&
            !IS_PED_DEAD_OR_DYING(runner,FALSE) && !hasCustodyRestraint(runner) &&
            (storeInterior ? (GET_INTERIOR_FROM_ENTITY(runner)==storeInterior &&
                              shopFloor(position(runner),anchor,storeInterior)) :
                              (enclosed && std::abs(position(runner).z-anchor.z)<=1.8f));
        if(!staged && (range>16.f || !IS_PED_ON_FOOT(me)))return false;
        const int room=staged?storeInterior:GET_INTERIOR_FROM_ENTITY(me);
        Vector3 floor{};
        if(room) {
            if(!staged && ((storeInterior && storeInterior!=room) || !shopFloor(here,anchor,room)))return false;
        } else if((storeInterior || !enclosed || (!staged &&
                  (std::abs(here.z-anchor.z)>1.8f || coveredAisle(here,floor)!=ShopProbe::Enclosed)))) return false;
        nextClerkSearch=now+1500;
        constexpr Vector3 offsets[]{{0,2.f,0,0},{2.f,1.f,0,0},{-2.f,1.f,0,0},
            {0,-2.f,0,0},{2.f,-1.f,0,0},{-2.f,-1.f,0,0},{0,3.f,0,0},{0,-3.f,0,0}};
        for(size_t i=0;i<(market?1u:std::size(offsets));++i) {
            const auto sample=market?marketClerk:GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(staged?runner:me,offsets[i]);
            Vector3 spot{};
            bool covered=false;
            if(market){
                if(!marketFloor(sample,spot,covered))continue;
            }else if(room) {
                if(!safeFloor(sample,spot,room) || !shopFloor(spot,anchor,room)) continue;
            } else if(coveredAisle(sample,spot)!=ShopProbe::Enclosed || std::abs(spot.z-anchor.z)>1.8f) continue;
            if((staged && !(distance(spot,position(runner))<=4.f)) ||
               distance(spot,here)<1.5f || std::any_of(incidentPeds.begin(),incidentPeds.end(),
                [&](Ped ped){return exists(ped) && distance(spot,position(ped))<1.5f;})) continue;
            Ped made{};
            if(!vh::runtime.spawnPed(models[2],spot,market?facing(spot,marketRunner):GET_ENTITY_HEADING(me),&made) || !exists(made)) return false;
            const int expectedRoom=market?(covered?0:storeInterior):room;
            if(!current() || (expectedRoom && GET_INTERIOR_FROM_ENTITY(made)!=expectedRoom) ||
               (market && !atMarketRole(position(made),marketClerk,true))) {
                vh::invoke<void>(0x066C9A3A33F10EBFull,&made); return false;
            }
            clerk=made; clerkPlaced=true;
            vh::invoke<void>(0x37B27ED0E86B4B03ull,clerk,TRUE);
            if(vh::runtime.exists(blockAmbientEvents)) vh::invoke<void>(blockAmbientEvents,clerk,TRUE);
            if(!shopContact && exists(runner) && !underOrder(runner) && !IS_PED_DEAD_OR_DYING(runner,FALSE)){
                noteScenario(clerk,"shop clerk");
                if(!atMarket(anchor))counter=spot;
                constexpr uint64_t approach=0x14F2E77D95F8EDBAull;
                if(!market && !closeTo(runner,clerk,2.2f) && vh::runtime.exists(approach)){
                    vh::invoke<void>(approach,runner,clerk,4500,1.6f,1.2f);
                    clerkApproach=true;
                }else TASK_TURN_PED_TO_FACE_ENTITY(runner,clerk,2500,0.f,0.f,0.f);
                clerkCompliance.start(clerk,runner,now);
                fleetSample("Shop / counter encounter started");
            }
            return true;
        }
        return false;
    }
    void setup(Ped me,Vector3 here,Vector3 anchor) {
        if(exteriorEscape && vh::runtime.spawnPed){
            actorSetup(me,here,anchor);
            if(started){
                insideCrew=static_cast<unsigned>(actorCount);
                if(!standoffOutside()){shopContact=true;shopMarkerUntil=GetTickCount64()+10000;}
                instruction=standoffOutside()?L"Armed robbers are holding outside the store. Approach with care.":
                    L"Robbers spotted outside. Stop the runner and secure the scene.";
                reportShop(instruction);
            }else if(modelsMissing || blockedLandings>=12){
                const bool missing=modelsMissing; // finish() clears it.
                finish();
                exteriorBlocked=true;
                instruction=missing?L"Robbery cancelled. Suspect models did not load.":
                    L"Robbery cancelled. No clear landing outside the shop.";
                reportShop(instruction);
            }
            return;
        }
        if(!vh::runtime.spawnPed) { instruction=L"Ped spawning unavailable on this build. Request relief."; return; }
        if(call->incident==Incident::Medical) {
            for(auto id:{MedicalScene::readHealth,MedicalScene::readMaximum,MedicalScene::setHealth})
                if(!vh::runtime.exists(id)) {instruction=L"Patient health interface unavailable on this build. Request relief."; return;}
            if(!exists(medicalScene.patient)) {
                Vector3 spot=arrowForecourt;
                auto clear=[&](Vector3 p){return distance(here,p)>1.6f && !vehicleAtPoint(p,2.5f);};
                if(!clear(spot)) {
                    bool found=false;
                    constexpr Vector3 offsets[]{{4,0,0,0},{-4,0,0,0},{0,4,0,0},{0,-4,0,0}};
                    for(auto offset:offsets) {
                        Vector3 sample{arrowForecourt.x+offset.x,arrowForecourt.y+offset.y,arrowForecourt.z,0};
                        if(safeFloor(sample,spot,0) && std::abs(spot.z-arrowForecourt.z)<1.5f && clear(spot)) {found=true;break;}
                    }
                    if(!found) {instruction=L"Forecourt blocked. Waiting for clear space for the patient.";return;}
                }
                if(!spawn(0,spot,0.f)) {instruction=L"Patient placement unconfirmed. Dispatch will retry.";return;}
                // Move the verified handle out of the suspect list before any other patrol work.
                medicalScene.patient=std::exchange(incidentPeds[0],Ped{});
            }
            if(!medicalScene.prepare(assignment,generation)) {
                instruction=L"Could not confirm a living injured patient. Request relief or retry.";return;
            }
            started=true;instruction=L"Patient located on the forecourt. Approach and request EMS.";
            report(instruction);return;
        }
        if(call->incident==Incident::StoreAlarm) {
            const bool market=atMarket(anchor);
            const int inside=GET_INTERIOR_FROM_ENTITY(me);
            const bool officerInStore=!market && inside && IS_PED_ON_FOOT(me) && std::hypot(here.x-anchor.x,here.y-anchor.y)<=20.f &&
                shopFloor(here,anchor,inside) && (!storeInterior || storeInterior==inside);
            if(officerInStore) { storeInterior=inside; checkStoreEnclosure=false; }
            for(size_t i=0;i<insideCrew;++i) {
                auto& ped=incidentPeds[i];
                if(!exists(ped)) {
                    Vector3 spot{};
                    const bool nearOfficer=officerInStore &&
                        safeFloor(GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(me,{i?2.f:-2.f,4.f,0,0}),spot,inside) &&
                        shopFloor(spot,anchor,inside) && distance(here,spot)>=1.5f &&
                        (!i || distance(position(incidentPeds[0]),spot)>=1.6f);
                    if(nearOfficer) coveredStoreFloor[i]=false;
                    if(!nearOfficer && !storeFloor(anchor,here,i,spot)) return;
                    const float heading=market?facing(spot,i==runnerSlot()?marketClerk:storefront):GET_ENTITY_HEADING(me);
                    if(!spawn(i,spot,heading)) return;
                    storeFloorZ[i]=spot.z;
                    storeRoomDeadline[i]=GetTickCount64()+3000;
                }
                const bool onFloor=market?atMarketRole(position(ped),marketRole(i),true):std::abs(position(ped).z-storeFloorZ[i])<=1.5f;
                const auto room=GET_INTERIOR_FROM_ENTITY(ped);
                if(onFloor && !coveredStoreFloor[i] && !room && GetTickCount64()<storeRoomDeadline[i]) {
                    instruction=L"Waiting for the 24/7 interior to finish loading."; return;
                }
                if(!onFloor || (!coveredStoreFloor[i] && room!=storeInterior)) {
                    vh::invoke<void>(0x066C9A3A33F10EBFull,&ped);
                    ped={};
                    instruction=L"Store interior still loading. Dispatch will retry."; return;
                }
                constexpr uint64_t isVisible=0x805BFB3500369134ull;
                if(vh::runtime.exists(isVisible) && !vh::invoke<bool>(isVisible,ped)) {
                    vh::invoke<void>(0x37B27ED0E86B4B03ull,ped,TRUE);
                    instruction=L"Waiting for a store suspect to become visible."; return;
                }
                if(storeRoomDeadline[i]) {
                    if(vh::runtime.exists(blockAmbientEvents)) vh::invoke<void>(blockAmbientEvents,ped,TRUE);
                    storeRoomDeadline[i]=0;
                }
            }
            if(marketCrew && !stageMarketCar(here))return;
            if(marketCrew)shopMarkerUntil=GetTickCount64()+10000;
            started=true;
            const auto runner=incidentPeds[runnerSlot()];
            const auto accomplice=incidentPeds[1-runnerSlot()];
            // The 24/7 alarm stays on the building, even when actors move.
            if(!counter)counter=position(runner);
            nextLookout=GetTickCount64()+2600;
            if(!market && insideCrew>1)TASK_TURN_PED_TO_FACE_ENTITY(accomplice,runner,2500,0.f,0.f,0.f);
            if(marketCrew){
                for(size_t i=0;i<actorCount;++i)prepareRobber(i,incidentPeds[i]);
            }else if(storePlan==2 && !IS_PED_ARMED(accomplice,4))gps::queueWeapon(accomplice,0x5875b5dcu,24);
            loot.give(runner,bananaShop());nextLootAttempt=GetTickCount64()+1000;
            if(!current()){loot.clear();return;}
            const bool witness=tryStoreClerk(me,here,anchor);
            instruction=witness?L"The clerk is inside. Locate the suspects.":L"Armed robbery. Approach the shop entrance on foot.";
            reportShop(instruction);
            return;
        }
        if(call->incident==Incident::Pursuit) {
            if(!vh::runtime.spawn) { instruction=L"Vehicle spawner unavailable. Request relief."; return; }
            alignas(16) Vector3 road{};
            alignas(16) float heading=0;
            if(!exists(vehicle)) {
                // Give passing traffic two checks to clear the surveyed position.
                if(site){
                    road={site->point.x,site->point.y,site->z,0};
                    heading=site->heading;
                    if(distance(here,road)<5.f || !clearForBuffalo(road,3.5f) || !clearAhead(road,heading)){
                        if(++blockedSiteChecks<=2) {
                            if(blockedSiteChecks==1) fleetSample("Stolen car / surveyed point occupied / rechecking");
                            instruction=L"Stolen car location occupied. Checking nearby lanes."; return;
                        }
                        if(!clearRoad(anchor,here,road,heading,true)){
                            instruction=L"No clear lane yet. Searching nearby roads."; return;
                        }
                        char diversion[120];
                        sprintf_s(diversion,"Stolen car / alternate lane %.1f m from blocked site / check %u",
                                  distance(anchor,road),blockedSiteChecks);
                        fleetSample(diversion);
                    } else blockedSiteChecks=0;
                } else if(!clearRoad(pursuitAnchor(anchor),here,road,heading,true)) {
                    if(std::hypot(anchor.x-arrowForecourt.x,anchor.y-arrowForecourt.y)>=25.f ||
                       distance(here,arrowForecourt)<8.f || !clearForBuffalo(arrowForecourt,4.5f)) {
                        if(buffaloAttempts%10==1)fleetSample("Stolen car / no safe forecourt, retrying");
                        instruction=L"Waiting for space on Route 1 or the Arrow Gas forecourt."; return;
                    }
                    road=arrowForecourt; heading=GET_ENTITY_HEADING(me);
                    fleetSample("Stolen car / forecourt spawn selected");
                }
                char spawnInfo[130];
                sprintf_s(spawnInfo,"Stolen car / %ls / XYZ %.3f %.3f %.3f / H %.6f / officer %.1f m away",
                          stolen::cars[carIndex].name,road.x,road.y,road.z,heading,distance(here,road));
                fleetSample(spawnInfo);
                if(!vh::runtime.spawn(stolen::cars[carIndex].model,road,heading,&vehicle) || !exists(vehicle)) {
                    instruction=L"Suspect vehicle still loading. Dispatch will retry."; return;
                }
                if(!current()) return;
                auto onRoad=[&] {
                    const auto point=position(vehicle);
                    return gps::validDestination({point.x,point.y,point.z}) &&
                           distance(point,road)<=7.f && std::abs(point.z-road.z)<=2.5f;
                };
                for(int frame=0;frame<12 && exists(vehicle) && current() && !onRoad();++frame) vh::runtime.wait(0);
                if(!current()) return;
                if(!exists(vehicle) || !onRoad()) {
                    if(exists(vehicle)) vh::invoke<void>(0x73B58F071DF56F62ull,&vehicle);
                    vehicle={};
                    instruction=L"Suspect vehicle missed the road. Dispatch will retry."; return;
                }
                incidentVehicle=vehicle;
                vh::invoke<void>(0x37B27ED0E86B4B03ull,vehicle,TRUE);
            }
            if(!exists(incidentPeds[0])) {
                const auto side=GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(vehicle,{-2.f,0,0,0});
                if(!spawn(0,side,GET_ENTITY_HEADING(vehicle))) return;
            }
            // Actor streaming can yield several frames after vehicle creation.
            if(!exists(vehicle) || !exists(incidentPeds[0])){
                instruction=L"Suspect vehicle or driver unavailable. Dispatch will retry.";return;
            }
            auto driver=incidentPeds[0];
            if(GET_PED_IN_VEHICLE_SEAT(vehicle,-1)!=driver) {
                if(!IS_VEHICLE_SEAT_FREE(vehicle,-1)) { instruction=L"Suspect vehicle occupied. Request relief."; return; }
                SET_PED_INTO_VEHICLE(driver,vehicle,-1);
                if(GET_PED_IN_VEHICLE_SEAT(vehicle,-1)!=driver) {
                    instruction=L"Waiting for the suspect to take the driver's seat."; return;
                }
            }
            if(vh::runtime.exists(blockAmbientEvents)) vh::invoke<void>(blockAmbientEvents,driver,TRUE);
            if(vh::runtime.exists(handbrake)) vh::invoke<void>(handbrake,vehicle,TRUE);
            static unsigned previousDriver=2;
            driverSurrenders=nextPlan(previousDriver,2)==0;
            sightTime=GetTickCount64(); lastSeen=position(driver);
            driverWaiting=true; started=true;
            fleetSample("Stolen car / vehicle and driver seat confirmed");
            const bool crash=isHitAndRun(call->id);
            if(!crash)startStolenAlarm();
            instruction=blockedSiteChecks>2 ? crash?L"Reported car located nearby. Follow the vehicle marker.":L"Stolen car located nearby. Follow the vehicle marker."
                                            : crash?L"Reported car located. Approach the vehicle marker.":L"Occupied stolen car located. Approach the vehicle marker.";
            report(instruction);
            return;
        }
        if(call->incident==Incident::Crash || call->incident==Incident::Assist){roadsideSetup(me,here,anchor);return;}
        actorSetup(me,here,anchor);
    }
    // Someone a caller reported. They wait for the officer or run, once per call. What they carry is up to the search.
    bool approached=false;
    void personTick(Ped me,Ped ped){
        const auto now=GetTickCount64();
        if(!approached){
            if(!closeTo(me,ped,12.f) || !IS_PED_ON_FOOT(ped))return;
            approached=true;
            if(evidenceDraw(100)<40){
                flight.foot.begin(ped,me,now);
                witnessed(ped,1u<<4);
                instruction=L"They are running. Follow on foot.";
            }else{
                TASK_TURN_PED_TO_FACE_ENTITY(ped,me,4000,0.f,0.f,0.f);
                instruction=L"They stopped for you. Freeze them, then talk or search.";
            }
            report(instruction);
            return;
        }
        flight.foot.update(ped,me,now);
    }
    // One person attacking civilians: with a knife, or with bare hands in a fight.
    bool attack()const{return call->incident==Incident::Stabbing || call->incident==Incident::Fight;}
    #include "scene-stories.inc"
    #include "incident-actors.inc"
    void shopWait() {
        if(lastShopWait!=instruction) { reportShop(instruction); lastShopWait=instruction; }
    }
    void update(const Dispatch& job,unsigned shiftId,Ped me) {
        const auto* next=job.duty && job.accepted?townStopById(job.incident):nullptr;
        if(next && next->incident==Incident::Report) next=nullptr;
        if(next!=call || generation!=shiftId || assignment!=job.assignment) {
            finish(); call=next; generation=shiftId; assignment=job.assignment;
            // Reset these only on reassignment. A seat timeout rebuilds the same car and site.
            carIndex=0;site=nullptr;
            if(call && onStreet(call->incident))
                site=dispatchSites::find(job.point);
            if(call && call->incident==Incident::Pursuit && job.carIndex<stolen::cars.size())carIndex=job.carIndex;
            else if(call)carIndex=evidenceDraw(unsigned(stolen::cars.size()));
            if(call && (call->incident==Incident::Drugs || call->incident==Incident::Domestic)){actorCount=2;nextModel[1]=1;}
            if(call && call->incident==Incident::Shooting){
                actorCount=std::clamp(job.actorCount,1u,dispatchSites::maxShooters);
                for(size_t i=0;i<actorCount;++i)nextModel[i]=i%std::size(models);
            }
            if(call && call->incident==Incident::StoreAlarm) {
                marketCrew=atMarket({job.point.x,job.point.y,0,0});
                site=dispatchSites::exteriorShop(job.point);
                exteriorEscape=site!=nullptr;
                insideCrew=(marketCrew || exteriorEscape)?std::clamp(job.actorCount,1u,3u):2u;
                actorCount=insideCrew;
                if(marketCrew){
                    counter=storefront;
                    reportShop(L"24/7 interior assigned.");
                }
                static std::mt19937 shopRng(std::random_device{}());
                static unsigned previousStore=3;
                const auto roll=std::uniform_int_distribution<unsigned>(0,9)(shopRng);
                getawayTest=marketCrew && requireMarketCar();
                storePlan=exteriorEscape?(dispatchSites::stateShop(job.point) && roll<3?2u:0u):marketCrew?marketPlan(roll,getawayTest):selectStore(roll,previousStore);
                if(getawayTest)fleetSample("Shop / local test / waiting driver required");
                if(marketCrew)fleetSample(storePlan==1?"Shop / selected waiting driver":"Shop / selected standoff");
                wchar_t where[120];
                swprintf_s(where,L"Assignment %u, tracking shop at X %.1f, Y %.1f. Suspects: %u.",assignment,job.point.x,job.point.y,insideCrew);
                reportShop(where);
            }
        }
        if(!call || !exists(me) || IS_PED_DEAD_OR_DYING(me,FALSE)) {shopAlarm.stop(); return;}
        const auto here=position(me);
        Vector3 origin{job.point.x,job.point.y,here.z,0};
        if(site)origin.z=site->z;
        if(exteriorBlocked){publish(instruction,true);return;}
        if(call->incident==Incident::StoreAlarm && !exteriorEscape && !shopContact && IS_PED_ON_FOOT(me)){
            const float d=std::hypot(origin.x-here.x,origin.y-here.y);
            if(d>=7.f && d<=22.f && !GET_INTERIOR_FROM_ENTITY(me))shopExit=here;
        }
        if(call->incident==Incident::StoreAlarm)playAlarm(origin,here);
        if(!started) {
            const auto range=std::hypot(here.x-origin.x,here.y-origin.y);
            const auto now=GetTickCount64();
            if(call->incident==Incident::StoreAlarm && std::isfinite(range)) {
                const auto metres=std::to_wstring(std::lround(range))+L" m from shop.";
                if(!shopTracked) { reportShop(L"First officer position: "+metres); shopTracked=true; }
                const auto radius=[](float r){return std::to_wstring(std::lround(r))+L" m ";};
                if(range<=shopStreamRadius() && !shopStreamReached) {
                    reportShop(L"Entered "+radius(shopStreamRadius())+L"streaming radius at "+metres); shopStreamReached=true;
                }
                if(range<=shopPlacementRadius() && !shopPlacementReached) {
                    reportShop(L"Entered "+radius(shopPlacementRadius())+L"suspect placement radius at "+metres);
                    shopPlacementReached=true;
                }
            }
            const bool stolenCall=call->incident==Incident::Pursuit || call->incident==Incident::Crash || call->incident==Incident::Assist;
            const bool shots=call->incident==Incident::Shooting;
            const float loadRadius=shots?shotsStreamRadius:stolenCall?stolenStreamRadius:shopStreamRadius();
            // A crash or a stopped car placed on the far side must stay inside the 165 m the officer may be away.
            const float spawnRadius=shots?shotsSpawnRadius:call->incident==Incident::Pursuit?stolenSpawnRadius:shopPlacementRadius();
            const bool stream=range<=loadRadius && now>=nextStream;
            // Scene placement is independent of the radio's 40 m arrival check.
            const bool place=range<=spawnRadius && now>=retry;
            if(shots && ((stream && !nextStream) || (place && !retry))) {
                char note[128];
                sprintf_s(note,"KL-SHOTS / first %s at %.1f m / %u requested",
                    place?"placement attempt":"stream request",range,unsigned(actorCount));
                fleetSample(note);
            }
            if(stream || place) {
                // The surveyed elevation is a search seed only. A room or
                // enclosed floor must still be verified before spawning.
                const bool market=call->incident==Incident::StoreAlarm && atMarket(origin);
                if(market)origin=storefront;
                else if(!site){
                    origin=sceneAnchor(job.point,here.z);
                    if(call->incident==Incident::Pursuit)origin=pursuitAnchor(origin);
                }
                checkStoreEnclosure=false;
                if(call->incident==Incident::StoreAlarm && !market && !exteriorEscape && !shopStreetLevel(origin)) {
                    // A map pin may report the roof while local roads are still streaming.
                    // Use the officer's elevation only as the seed for actual floor/room collision tests.
                    if(place && std::isfinite(here.z)) { origin.z=here.z; checkStoreEnclosure=true; }
                    else {
                        requestSceneCollision(origin); nextStream=now+1000; retry=now+500;
                        constexpr auto waiting=L"Waiting for street-level collision at the 24/7.";
                        instruction=waiting; shopWait(); publish(instruction); return;
                    }
                }
            }
            if(stream) { streamScene(origin); nextStream=now+1000; }
            if(place) {
                retry=now+500;
                const std::wstring_view before=instruction;
                setup(me,here,origin);
                if(exteriorBlocked){publish(instruction,true);return;}
                if(started) {
                    if(exteriorEscape || call->incident!=Incident::StoreAlarm || clerkPlaced) releaseModels();
                    const auto officerPos=position(me);
                    const auto placed=blockedSiteChecks>2 ? position(vehicle) : origin;
                    spawnMetres=static_cast<int>(std::lround(std::hypot(officerPos.x-placed.x,officerPos.y-placed.y)));
                }
                if(!started) {
                    if(marketCrew && driverWaiting)retry=now+150;
                    if(call->incident==Incident::StoreAlarm) shopWait();
                    else if(before!=instruction) report(instruction);
                }
            }
            // Even outside the crew placement radius or with no floor yet,
            // prepare the exterior. Once setup starts its own car retries
            // it owns the vehicle, so no attempt can run twice per tick.
            if(!started && marketCrew && storePlan==1 && !driverWaiting && !carTries &&
               range<=getawaySpawnRadius && now>=nextCarStage && current()){
                const auto prior=instruction;
                stageMarketCar(here,true);
                if(!current())return;
                instruction=prior;
                nextCarStage=GetTickCount64()+(exists(vehicle)?150:500);
            }
        }
        if(!started) { publish(instruction); return; }
        if(!current()) return;
        if(alarmCheck && GetTickCount64()>=alarmCheck){
            alarmCheck=0;
            if(exists(vehicle) && vh::runtime.exists(alarmActive))
                fleetSample(vh::invoke<bool>(alarmActive,vehicle)?"Stolen car / native alarm active":"Stolen car / native alarm not confirmed");
        }
        if(!exteriorEscape && call->incident==Incident::StoreAlarm && tryStoreClerk(me,here,origin)) {
            releaseModels();
            reportShop(L"The clerk is inside the store. Approach to ask about the alarm.");
        }
        if(call->incident==Incident::StoreAlarm){
            establishShopContact(me,marketCrew && driverWaiting?position(me):here,origin);
            if(!shopContact){
                const auto runner=incidentPeds[runnerSlot()],lookout=incidentPeds[1-runnerSlot()];
                auto available=[&](Ped p){return !underOrder(p) && exists(p) && !IS_PED_DEAD_OR_DYING(p,FALSE) &&
                    !hasCustodyRestraint(p) && IS_PED_ON_FOOT(p);};
                if(clerkCompliance.next && available(runner) && available(clerk))
                    clerkCompliance.update(clerk,runner,GetTickCount64());
                if(clerkApproach && available(runner) && exists(clerk) && closeTo(runner,clerk,2.2f)){
                    clerkApproach=false;
                    TASK_TURN_PED_TO_FACE_ENTITY(runner,clerk,2500,0.f,0.f,0.f);
                }
                const auto now=GetTickCount64();
                constexpr uint64_t turnTo=0xF53C7A8EE2256CF5ull;
                if(insideCrew>1 && shopExit && now>=nextLookout && available(lookout) && vh::runtime.exists(turnTo)){
                    nextLookout=now+4500;
                    vh::invoke<void>(turnTo,lookout,*shopExit,2500);
                }
            }
        }
        if(call->incident==Incident::Medical) {
            instruction=medicalScene.assess();
            const bool complete=medicalScene.outcome!=MedicalScene::Outcome::Waiting;
            nearestMetres=-1;
            if(!complete) {
                const auto p=position(medicalScene.patient);
                const auto metres=distance(here,p);
                if(std::isfinite(metres) && metres<100000.f) nearestMetres=static_cast<int>(std::lround(metres));
                markers[0].update("Medical patient",p,"blip_style_objective",false,"blip_plus",true);
            } else markers[0].update("",{},"blip_style_objective");
            publish(instruction,complete);return;
        }
        if(storyCall() && storyTick(me))return;
        const size_t count=actorCount;
        // Stage the group beyond the normal escape radius. Once approached,
        // backing away must not put the encounter back into staging.
        if(call->incident==Incident::Shooting && !shotsContact) {
            const auto range=std::hypot(here.x-origin.x,here.y-origin.y);
            if(range<=shotsContactRadius) {
                shotsContact=true;
                char note[96];
                sprintf_s(note,"KL-SHOTS / encounter activated at %.1f m / %u placed",range,unsigned(count));
                fleetSample(note);
            }
        }
        if(marketCrew && shopContact)updateMarketCar(me,GetTickCount64());
        bool finished=true;
        nearestMetres=-1;
        for(size_t i=0;i<count;++i) {
            const auto ped=incidentPeds[i];
            auto& result=results[i];
            if(releasedFromStop[i]) {
                if(call->incident==Incident::StoreAlarm)shopPoses[i].release();
                releasedFromStop[i]=false; result=Result::Pending; runnerMask&=~(1u<<i);surrenderMask&=~(1u<<i);armedMask&=~(1u<<i);
                if(marketCrew)boardingMask&=~(1u<<i);
                if(freeToLetGo() && !brokeFree[i] && exists(ped) && !IS_PED_DEAD_OR_DYING(ped,FALSE))result=Result::Cleared;
                if(call->incident==Incident::Shooting || call->incident==Incident::Fight || storyArmed) {encounterChecks[i]={};encounterChecks[i].released=true;}
            }
            // A wounded actor may recover, be cuffed and enter transport after first being reported down.
            // Anyone can also be caught after passing the escape boundary.
            if((result==Result::Down || result==Result::Cleared || result==Result::Escaped) &&
               underOrder(ped) && hasCustodyRestraint(ped)) result=Result::Cuffed;
            if(result==Result::Pending) {
                if(!exists(ped)) result=Result::Escaped;
                else if(IS_ENTITY_DEAD(ped) || IS_PED_DEAD_OR_DYING(ped,FALSE)){
                    result=Result::Down;
                    char note[128];
                    const bool burning=exists(vehicle) && vh::runtime.exists(0x31DA83C1E4283C8Eull) && vh::invoke<bool>(0x31DA83C1E4283C8Eull,vehicle);
                    sprintf_s(note,"Incident / actor %u down / %.1f m / marker retiring%s",unsigned(i+1),distance(here,position(ped)),burning?" / car on fire":"");
                    fleetSample(note);
                }
                else if(hasCustodyRestraint(ped)) result=Result::Cuffed;
                else if(call->incident==Incident::Pursuit) {
                    if(driverWaiting) { lastSeen=position(ped); sightTime=GetTickCount64(); }
                    else {
                        trackDriver(me,ped,GetTickCount64());
                        if(!hadVisual && GetTickCount64()-sightTime>=escapeAfter(me,ped)) result=Result::Escaped;
                    }
                } else {
                    // The crew can now appear outside the usual escape radius.
                    // Keep the staged crew and driver until contact or departure.
                    const bool staged=waitingDriverPlan() && driverWaiting && !shopContact;
                    if(call->incident==Incident::Shooting) {
                        // At 150 m from the centre, a far-side NPC may still be
                        // outside 165 m. Only apply the escape boundary after entry.
                        const auto separation=distance(here,position(ped));
                        if(shotsContact && separation<=165.f)shotsInRange|=1u<<i;
                        if(separation>((shotsInRange&(1u<<i))?165.f:shotsStreamRadius))result=Result::Escaped;
                    } else if(!closeTo(me,ped,staged?getawayStreamRadius:165.f))result=Result::Escaped;
                }
            }
            // encounter() is not reached for these, so end "always fight" here.
            if(result!=Result::Pending || underOrder(ped) || brokeFree[i])fightRoles[i].restore();
            if(result!=Result::Pending) {
                if(call->incident==Incident::StoreAlarm)shopPoses[i].release();
                if(call->incident==Incident::Pursuit) buffaloLocator.vehicle={};
                if(call->incident==Incident::StoreAlarm && i==runnerSlot())loot.clear();
                markers[i].update("",{},"blip_style_objective");continue;
            }
            finished=false;
            const auto trackedPoint=call->incident==Incident::Pursuit?lastSeen:position(ped);
            auto range=distance(here,trackedPoint);
            if(std::isfinite(range) && range<100000.f) {
                const int metres=static_cast<int>(std::lround(range));
                if(nearestMetres<0 || metres<nearestMetres) nearestMetres=metres;
            }
            if((call->incident==Incident::StoreAlarm && shopMarkerExpired(GetTickCount64())) ||
               (call->incident==Incident::Pursuit && buffaloLocator.expired(ped,GetTickCount64())))
                markers[i].update("",{},"blip_style_objective");
            else markers[i].update(storyCall()?storyMarker(i):call->incident==Incident::Shooting?"Armed suspect":call->incident==Incident::Stabbing?"Stabbing suspect":call->incident==Incident::Fight?"Attacker":call->incident==Incident::Suspicious?"Reported person":
                              call->incident==Incident::Pursuit?(driverWaiting?isHitAndRun(call->id)?"Hit and run car":"Stolen car":hadVisual?"Fleeing driver":"Driver last seen"):
                              i==insideCrew?"Getaway driver":i==2?"Store suspect 3":i?"Store suspect 2":"Store suspect 1",
                              trackedPoint,"blip_style_objective",false,nullptr,true);
            if(underOrder(ped)) {
                if(call->incident==Incident::StoreAlarm){
                    shopPoses[i].release();
                    sceneCompliance[i].confirmed=false;
                    if(i==runnerSlot())loot.drop();
                }
                if(freeToLetGo())brokeFree[i]=false; // caught again: letting them go ends the call
                continue;
            }
            // Broke out of an arrest: running on its own flee task. No scene
            // surrender, hands up or scripted reaction; the officer may reacquire.
            if(brokeFree[i])continue;
            // A hands-up or combat order here interrupts the patient's recovery.
            // Resume once EMS is done. A fleeing driver keeps the pursuit path.
            if((call->incident!=Incident::Pursuit || (surrenderMask&(1u<<i))) && underTreatment(ped) && Escort::downed(ped))continue;
            if(surrenderMask&(1u<<i)){
                if(call->incident==Incident::StoreAlarm)
                    sceneCompliance[i].update(ped,me,GetTickCount64(),shopPoses[i],true);
                else sceneCompliance[i].update(ped,me,GetTickCount64());
            }
            const bool stabbing=attack();
            const auto target=stabbing?actorTarget:me;
            if(!(documentedCombat&(1u<<i)) && (stabbing || storyArmed || call->incident==Incident::StoreAlarm || call->incident==Incident::Shooting) &&
               (stabbing?exists(target):IS_PED_ARMED(ped,4)!=0) && vh::runtime.exists(0x9959D871B7A60E03ull) &&
               vh::invoke<bool>(0x9959D871B7A60E03ull,ped,target) && visual(me,ped)){
                witnessed(ped,(1u<<6)|(call->incident==Incident::StoreAlarm?(1u<<5):0u));
                documentedCombat|=1u<<i;
            }
            if(call->incident==Incident::StoreAlarm){
                if(i==runnerSlot() && !(surrenderMask&(1u<<i)) && (!revealUntil || GetTickCount64()<revealUntil) &&
                   lootAttempts<5 && GetTickCount64()>=nextLootAttempt &&
                   (!exists(loot.object) || !IS_ENTITY_ATTACHED_TO_ENTITY(loot.object,ped))){
                    loot.clear();loot.give(ped,bananaShop());++lootAttempts;
                    if(!current()){loot.clear();return;}
                    nextLootAttempt=GetTickCount64()+1400;
                    if(lootAttempts==5 && !exists(loot.object))fleetSample("Shop / prop unavailable");
                }
                if(!bagObserved && i==runnerSlot() && exists(loot.object) && IS_ENTITY_ATTACHED_TO_ENTITY(loot.object,ped)){
                    bagObserved=true;fleetSample(bananaShop()?"Shop / banana attachment confirmed":"Shop / bag attachment confirmed");
                }
                if(marketCrew || standoffOutside()){
                    if(!driveIssued)prepareRobber(i,ped);
                    if(shopContact)reactAtMarket(i,me,ped);
                }else if(shopContact)reactAtShop(i,me,ped);
            }
            if(call->incident==Incident::Pursuit && driverWaiting && range<=stolenPursuitRadius) {
                // The seat can be temporarily unreadable during streaming.
                // Don't start the marker timer or tick an uninitialised drive.
                const bool seated=exists(vehicle) && GET_PED_IN_VEHICLE_SEAT(vehicle,-1)==ped;
                if(!seated && !IS_PED_ON_FOOT(ped)){
                    const auto now=GetTickCount64();
                    if(!seatMissingSince)seatMissingSince=now;
                    if(now-seatMissingSince<10000)continue;
                    // Release the old scene, including its handbrake. Never
                    // warp a passenger into the driver seat or task a stranger.
                    finish();retry=now+3000;
                    fleetSample("Stolen car / lost driver seat / retry placement");
                    instruction=L"Stolen car driver unavailable. Dispatch will retry.";
                    publish(instruction);return;
                }
                seatMissingSince=0;
                driverWaiting=false; driveIssued=true; buffaloLocator.start(ped,vehicle,GetTickCount64());
                if(seated) {
                    const bool crash=isHitAndRun(call->id);
                    flight.start(ped,vehicle,me,GetTickCount64(),(1ull<<(crash?11:isCarjacking(call->id)?35:3))|(1u<<4));
                    instruction=crash?L"The driver is fleeing! Keep them in sight.":L"Stolen car fleeing! Keep the driver in sight.";
                    report(instruction);
                } else if(exists(vehicle) && vh::runtime.exists(handbrake)) vh::invoke<void>(handbrake,vehicle,FALSE);
            }
            if(call->incident==Incident::Pursuit && driveIssued && exists(vehicle) && GET_PED_IN_VEHICLE_SEAT(vehicle,-1)==ped)
                flight.update(ped,vehicle,GetTickCount64());
            if(call->incident==Incident::Pursuit && driveIssued &&
               (!exists(vehicle) || GET_PED_IN_VEHICLE_SEAT(vehicle,-1)!=ped) && IS_PED_ON_FOOT(ped)) {
                driveIssued=false;buffaloLocator.vehicle={};
                FlightDrive::keep(ped,false);
                if(driverSurrenders) {
                    sceneCompliance[i].start(ped,me,GetTickCount64()); surrenderMask|=1u<<i;
                    instruction=L"Driver is surrendering. Approach to cuff.";
                } else {
                    flight.foot.begin(ped,me,GetTickCount64()); surrenderMask&=~(1u<<i);
                    instruction=L"Driver is running. Follow on foot.";
                }
                if(hadVisual) report(instruction);
                else instruction=L"Visual lost. Search the last known street.";
            }
            if(call->incident==Incident::Pursuit && !driveIssued && !driverWaiting && !driverSurrenders)
                flight.foot.update(ped,me,GetTickCount64());
            if(shotsContact || attack() || storyArmed)actorTick(i,me,ped);
            if(call->incident==Incident::Suspicious)personTick(me,ped);
        }
        if(!finished) {
            if(count==2 && (results[0]==Result::Cuffed || results[1]==Result::Cuffed))
                instruction=L"One detained. Account for the remaining suspect.";
            publish(instruction); return;
        }
        if(call->incident==Incident::StoreAlarm)shopAlarm.stop();
        bool down=false,escaped=false;
        for(size_t i=0;i<count;++i) { down|=results[i]==Result::Down; escaped|=results[i]==Result::Escaped; }
        // Nobody fled: the officer drove off. A lookout would keep the call open.
        if(escaped && waitsForOfficer()){
            for(auto& r:results)if(r==Result::Escaped)r=Result::Cleared;
            if(!storyEnd)storyEnd=L"You left the scene. Another unit took the call.";
        }
        if(storyEnd)publish(storyEnd,true);
        else if(count==2 && results[0]==Result::Cleared && results[1]==Result::Cleared)publish(L"No arrests made. Both people were let go.",true);
        else if(count==2 && call->incident==Incident::Drugs)publish(escaped?L"Drug call closed. One or more people got away.":L"Drug call closed. Everyone is accounted for.",true);
        else if(count==1 && results[0]==Result::Cleared) publish(L"No arrest made. The person was let go.",true);
        else if(count==1) publish(escaped?L"Suspect escaped. Dispatch issued a lookout.":down?L"Suspect down. Dispatch notified.":L"Suspect in custody.",true);
        else if(call->incident==Incident::Shooting || count>2)
            publish(escaped?L"Scene cleared. Lookout issued for escaped suspects.":down?L"Suspects accounted for. Check for injuries.":L"All suspects in custody.",true);
        else if(results[0]==results[1]) publish(escaped?L"Both robbers escaped. Lookout issued.":down?L"Both robbers down. Dispatch notified.":L"Both robbers in custody.",true);
        else publish(down && escaped?L"One robber down. One escaped.":down?L"One robber in custody. One down.":L"One robber in custody. One escaped.",true);
    }
};
