// Runs on the ViceHook script fiber. Only entities created here belong to this call.
#include "medical-scene.inc"
#include "vehicle-pursuit.inc"
#include "shop-bag.inc"
// Keep the mod-created car identifiable during recovery after tracking ends.
Vehicle incidentVehicle{};
struct PriorityScene {
    const TownCall* call=nullptr;
    unsigned generation=0;
    unsigned assignment=0;
    std::array<Marker,2> markers;
    enum class Result { Pending, Cuffed, Down, Escaped };
    std::array<Result,2> results{};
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
    Ped clerk{};
    bool clerkPlaced=false;
    std::array<Surrender,2> sceneCompliance{};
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
        const bool unresolved=results[0]==Result::Pending || results[1]==Result::Pending;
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
    std::array<ULONGLONG,2> retryFlight{};
    bool started=false,driveIssued=false,combatIssued=false,weaponRequested=false,pistolRequested=false;
    ULONGLONG retry=0,weaponTimeout=0,nextStream=0;
    int pinnedRoom=0;
    // Two suspects followed by the optional store clerk.
    static constexpr uint64_t models[]{0x7a6604249727b63full,0xfd8be3600d59cc8bull,0x70831d2253db2ca9ull};
    std::array<size_t,2> nextModel{{0,1}};
    bool modelsRequested=false;
    static constexpr uint64_t pinRoom=0x4097FE9742C2CC15ull,unpinRoom=0x7EB09FAAF802E5F4ull;
    int storeInterior=0;
    std::array<float,2> storeFloorZ{};
    std::array<bool,2> coveredStoreFloor{};
    std::array<ULONGLONG,2> storeRoomDeadline{};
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
    bool forecourtShop() const {return call && isArrowRobbery(call->id);}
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
    size_t runnerSlot() const {return storePlan==1?1:0;}
    unsigned talkableShopMask() const {
        if(!started || !call || call->incident!=Incident::StoreAlarm || !shopContact) return 0;
        unsigned mask=0;
        for(unsigned i=0;i<results.size();++i) {
            if(results[i]==Result::Pending && (surrenderMask&(1u<<i)))
                mask|=1u<<i;
        }
        return mask;
    }
    void establishShopContact(Ped me,Vector3 here,Vector3 anchor,ULONGLONG now=GetTickCount64()) {
        if(shopContact)return;
        // Visibility through the front glass is not an entry.
        const bool market=!forecourtShop() && atMarket(anchor);
        if((market && !insideMarket(here)) || !IS_PED_ON_FOOT(me) || std::hypot(here.x-anchor.x,here.y-anchor.y)>14.f ||
           std::abs(here.z-storeFloorZ[0])>2.5f) {shopSightings=0;shopContactSince=0;return;}
        unsigned visibleSubjects=0;
        for(unsigned i=0;i<2;++i) {
            const auto ped=incidentPeds[i];
            if(results[i]!=Result::Pending || !exists(ped) || IS_PED_DEAD_OR_DYING(ped,FALSE) || hasCustodyRestraint(ped))continue;
            if(closeTo(me,ped,17.f) && IS_ENTITY_ON_SCREEN(ped) && HAS_ENTITY_CLEAR_LOS_TO_ENTITY(me,ped,TRUE,FALSE))
                visibleSubjects|=1u<<i;
        }
        // Looking away or a shelf blocking the camera must not freeze an
        // encounter once the officer is actually in the same shop.
        const bool inside=market || (storeInterior && GET_INTERIOR_FROM_ENTITY(me)==storeInterior);
        if(!visibleSubjects && !inside){shopContactSince=0;return;}
        shopSightings|=visibleSubjects;
        if(!shopContactSince)shopContactSince=now;
        if(visibleSubjects || now-shopContactSince>=1500) {
            shopContact=true;
            if(clerkCompliance.next && exists(clerk) && !IS_ENTITY_DEAD(clerk)){
                Surrender::retain(clerk,false);
                if(taskRunning(clerk,97) && vh::runtime.exists(Surrender::duration))
                    vh::invoke<void>(Surrender::duration,clerk,4000);
            }
            clerkCompliance={};
            reportShop(forecourtShop()?L"Officer has visual contact at Arrow Gas.":L"Officer has visual contact at the 24/7.");
        }
    }
    void reactAtShop(size_t i,Ped me,Ped ped) {
        const unsigned bit=1u<<i;
        if(bananaShop()){
            if(surrenderMask&bit)return;
            const auto now=GetTickCount64();
            if(i==runnerSlot()){
                if(!revealUntil){
                    revealUntil=now+1900;
                    TASK_TURN_PED_TO_FACE_ENTITY(ped,me,1500,0.f,0.f,0.f);
                    instruction=exists(clerk)?L"Clerk reports a banana. Check both suspects.":
                        forecourtShop()?L"Dispatch reports a banana by the pumps.":L"Dispatch reports a banana at the counter.";
                    reportShop(instruction);
                    return;
                }
                if(now<revealUntil)return;
                loot.drop();
                instruction=exists(clerk)?L"Surrender requested. Interview the clerk.":
                    forecourtShop()?L"Surrender requested. Check the forecourt.":L"Surrender requested. Check the counter.";
            }
            sceneCompliance[i].start(ped,me,now);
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
                shopRetries=0;routingOut=false;
                noteScenario(ped,"shop contact");
                lastRunnerPoint=position(ped);
            }
            if(sent || !FootFlight::active(ped)){
                CLEAR_PED_TASKS(ped,TRUE,FALSE);
                FootFlight::run(ped,me);
            }
            runnerMask|=bit;retryFlight[i]=now+3500;
            if(!sent)reportShop(forecourtShop()?L"Runner leaving the forecourt.":L"Watch the shop exit for the runner.");
            return;
        }
        if((surrenderMask|armedMask)&bit)return;
        if(storePlan==2 && !IS_PED_ARMED(ped,4) && HAS_PED_GOT_WEAPON(ped,0x5875b5dcu,0,FALSE) &&
           vh::runtime.exists(0xAB6883F352096D4Dull))vh::invoke<void>(0xAB6883F352096D4Dull,ped,0x5875b5dcu,TRUE,0,FALSE,FALSE,0);
        if(storePlan==2 && IS_PED_ARMED(ped,4)){
            CLEAR_PED_TASKS(ped,TRUE,FALSE);
            TASK_COMBAT_PED(ped,me,0,0,0,0);armedMask|=bit;
            instruction=forecourtShop()?L"Armed accomplice by the pumps.":L"Armed accomplice at the counter.";
        } else {
            sceneCompliance[i].start(ped,me,GetTickCount64());surrenderMask|=bit;
            instruction=L"Surrender order given to the accomplice.";
        }
        reportShop(instruction);
    }
    bool driverSurrenders=false,hadVisual=true;
    Vector3 lastSeen{};
    ULONGLONG sightTime=0,streetUpdate=0;
    Hash street=0;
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
        bool inSight=IS_ENTITY_ON_SCREEN(driver) && HAS_ENTITY_CLEAR_LOS_TO_ENTITY(me,driver,TRUE,FALSE);
        if(inSight) {
            lastSeen=position(driver); sightTime=now;
            if(!hadVisual) {instruction=L"Dispatch: visual regained."; report(instruction);}
            alignas(16) uint64_t road=0,crossing=0;
            GET_STREET_NAME_AT_COORD(lastSeen,reinterpret_cast<Any>(&road),reinterpret_cast<Any>(&crossing));
            if(road && street && road!=street && now>=streetUpdate) {
                report(L"Pursuit update: suspect turned onto another street."); streetUpdate=now+6000;
            }
            if(road) street=static_cast<Hash>(road);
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
            const int count=call->incident==Incident::StoreAlarm?2:1;
            for(int i=0;i<count;++i) {
                activeStatus.detained+=results[i]==Result::Cuffed;
                activeStatus.outstanding+=results[i]==Result::Pending;
            }
        }
    }
    void finish() {
        medicalScene.finish();
        sceneCompliance={};shopRetries=0;bagObserved=false;revealUntil=0;
        loot.clear();shopExit.reset();routingOut=false;lootAttempts=0;nextLootAttempt=nextRunnerCheck=0;
        if(driverWaiting && exists(vehicle) && vh::runtime.exists(handbrake)) vh::invoke<void>(handbrake,vehicle,FALSE);
        shopAlarm.stop();counter.reset();nextLookout=0;clerkApproach=false;
        seatMissingSince=0;driverWaiting=false; shopContact=false; checkStoreEnclosure=false; retryFlight={};
        releaseModels();storePlan=0;documentedCombat=0;
        for(size_t i=0;i<incidentPeds.size();++i) {
            markers[i].update("",{},"blip_style_objective");
            auto& ped=incidentPeds[i];
            if(exists(ped)) {
                if((surrenderMask&(1u<<i)) && ped!=suspect && ped!=pickupPassenger && !IS_ENTITY_DEAD(ped))
                    Surrender::retain(ped,false);
                if(ped!=suspect && ped!=pickupPassenger && !IS_ENTITY_DEAD(ped) && vh::runtime.exists(blockAmbientEvents))
                    vh::invoke<void>(blockAmbientEvents,ped,FALSE);
                if(ped==pickupPassenger) { /* Transport owns the passenger until delivery. */ }
                else if(ped==suspect) releasedWithCustody=ped;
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
            vh::invoke<void>(0xE9D4698BB68E2D07ull,&clerk);
        }
        clerkCompliance={};clerk={}; clerkPlaced=false; nextClerkSearch=0; releasedFromStop={};
        if(exists(vehicle)) SET_VEHICLE_AS_NO_LONGER_NEEDED(reinterpret_cast<Any>(&vehicle));
        vehicle={}; incidentVehicle={}; started=false; driveIssued=false; combatIssued=false; weaponRequested=false; pistolRequested=false;
        runnerMask=surrenderMask=armedMask=shopSightings=0; shopContactSince=0; flight={}; buffaloLocator={}; hadVisual=true; sightTime=0; street=0; streetUpdate=0;
        if(pinnedRoom) vh::invoke<void>(unpinRoom,pinnedRoom);
        pinnedRoom=0; nextStream=0; retry=0; buffaloAttempts=0; spawnMetres=-1; walked.reset(); storeInterior=0; closeCasualties=0; results={}; nextModel={0,1};
        shopTracked=shopStreamReached=shopPlacementReached=false; lastShopWait={};
        instruction=L"Approach the assigned location.";
        std::lock_guard<std::mutex> lock(gate);
        statusId.clear(); activeStatus={};
    }
    bool current() const {
        std::lock_guard<std::mutex> lock(gate);
        return desired.accepted && desired.duty && shift==generation && desired.assignment==assignment && desired.incident==call->id;
    }
    bool spawn(size_t slot,Vector3 spot,float heading) {
        Ped made{};
        // Each slot advances independently if the runtime rejects its preferred model.
        const size_t first=nextModel[slot];
        for(size_t i=0;i<std::size(models);++i) {
            const size_t index=(first+i)%std::size(models);
            if(!vh::invoke<bool>(0x292E82253C0F6216ull,models[index])) continue;
            if(vh::runtime.spawnPed(models[index],spot,heading,&made) && exists(made)) break;
            nextModel[slot]=(index+1)%std::size(models);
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
    unsigned buffaloAttempts=0;
    static bool clearForBuffalo(Vector3 point,float radius){
        constexpr uint64_t occupied=0xBC7CEFEA7DA35C12ull;
        // Check people as well as traffic. Never move or delete ambient entities.
        return vh::runtime.exists(occupied) &&
               !vh::invoke<bool>(occupied,point,radius,FALSE,TRUE,TRUE,FALSE,FALSE,Entity{},FALSE);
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
               std::hypot(anchor.x-candidate.x,anchor.y-candidate.y)>(requireRoad?75.f:45.f) ||
               (requireRoad && std::abs(candidate.z-anchor.z)>5.f)){++invalid;continue;}
            if(distance(here,candidate)<(requireRoad?8.f:4.f)){++tooClose;continue;}
            if(requireRoad?!clearForBuffalo(candidate,3.5f):vehicleAtPoint(candidate,3.5f)){++blocked;continue;}
            road=candidate;heading=direction[0];return true;
        }
        if(requireRoad && buffaloAttempts%10==1){
            char detail[128];
            sprintf_s(detail,"Buffalo / lane probes %zu / invalid %u / near officer %u / occupied %u / attempt %u",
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
        if(call->incident==Incident::Pursuit) apply(::fleet::marked[2].model);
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
        const bool market=call->incident==Incident::StoreAlarm && !forecourtShop() && atMarket(anchor);
        requestSceneCollision(market?marketCenter:anchor);
        if(call->incident!=Incident::StoreAlarm || forecourtShop() || pinnedRoom || !vh::runtime.exists(pinRoom) || !vh::runtime.exists(unpinRoom)) return;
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
               (!slot || distance(position(incidentPeds[0]),spot)>=2.f))return true;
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
    // The dispatch pin sits near the shop. Use the surveyed forecourt elevation
    // and an actual outdoor navmesh point so locked doors and roof heights don't matter.
    bool forecourtFloor(Vector3 sample,Vector3 anchor,Vector3& spot) const {
        sample.z=arrowForecourt.z;
        if(!safeFloor(sample,spot,0) || std::abs(spot.z-arrowForecourt.z)>1.5f ||
           std::hypot(spot.x-anchor.x,spot.y-anchor.y)>8.f || distance(sample,spot)>3.f)return false;
        auto chest=spot;chest.z+=1.f;
        return !GET_INTERIOR_AT_COORDS(chest) && clearForBuffalo(spot,1.f);
    }
    bool onForecourt(Ped actor,Vector3 anchor) const {
        auto p=position(actor);
        if(!(std::abs(p.z-arrowForecourt.z)<=1.5f && std::hypot(p.x-anchor.x,p.y-anchor.y)<=8.f))return false;
        p.z+=.8f;
        return !GET_INTERIOR_FROM_ENTITY(actor) && !GET_INTERIOR_AT_COORDS(p);
    }
    bool forecourtSuspect(Vector3 anchor,Vector3 here,size_t slot,Vector3& spot) const {
        constexpr Vector3 offsets[]{{0,0},{3,-2},{-3,-2},{2,2},{-2,2},{4,-4},{-4,3},{0,-5},{5,0},{-5,0}};
        for(auto offset:offsets){
            const Vector3 sample{anchor.x+offset.x,anchor.y+offset.y,arrowForecourt.z,0};
            if(!forecourtFloor(sample,anchor,spot) || distance(spot,here)<1.6f)continue;
            if(!slot || distance(position(incidentPeds[0]),spot)>2.f)return true;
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
        const bool outside=forecourtShop();
        const bool market=!outside && atMarket(anchor);
        if(outside && (shopContact || !exists(runner) || IS_PED_DEAD_OR_DYING(runner,FALSE) ||
           hasCustodyRestraint(runner) || runner==suspect || GET_INTERIOR_FROM_ENTITY(runner)))return false;
        // Set the scene before the officer walks in. Use the verified suspect
        // interior even when the officer is still driving past the front door.
        const bool enclosed=coveredStoreFloor[0] && coveredStoreFloor[1];
        const bool staged=!shopContact && exists(runner) && runner!=suspect &&
            !IS_PED_DEAD_OR_DYING(runner,FALSE) && !hasCustodyRestraint(runner) &&
            (storeInterior ? (GET_INTERIOR_FROM_ENTITY(runner)==storeInterior &&
                              shopFloor(position(runner),anchor,storeInterior)) :
                              ((outside || enclosed) && std::abs(position(runner).z-anchor.z)<=1.8f));
        if(outside && !staged)return false;
        if(!staged && (range>16.f || !IS_PED_ON_FOOT(me)))return false;
        const int room=staged?storeInterior:GET_INTERIOR_FROM_ENTITY(me);
        Vector3 floor{};
        if(room) {
            if(!staged && ((storeInterior && storeInterior!=room) || !shopFloor(here,anchor,room)))return false;
        } else if(!outside && (storeInterior || !enclosed || (!staged &&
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
            }else if(outside){
                if(!forecourtFloor(sample,anchor,spot))continue;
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
               (market && !atMarketRole(position(made),marketClerk,true)) ||
               (outside && (!onForecourt(made,anchor) || !(distance(position(made),spot)<1.5f)))) {
                vh::invoke<void>(0x066C9A3A33F10EBFull,&made); return false;
            }
            clerk=made; clerkPlaced=true;
            vh::invoke<void>(0x37B27ED0E86B4B03ull,clerk,TRUE);
            if(vh::runtime.exists(blockAmbientEvents)) vh::invoke<void>(blockAmbientEvents,clerk,TRUE);
            if(!shopContact && exists(runner) && runner!=suspect && !IS_PED_DEAD_OR_DYING(runner,FALSE)){
                noteScenario(clerk,"shop clerk");
                if(!outside && !atMarket(anchor))counter=spot;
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
            const bool outside=forecourtShop();
            const bool market=!outside && atMarket(anchor);
            const int inside=GET_INTERIOR_FROM_ENTITY(me);
            const bool officerInStore=!market && !outside && inside && IS_PED_ON_FOOT(me) && std::hypot(here.x-anchor.x,here.y-anchor.y)<=20.f &&
                shopFloor(here,anchor,inside) && (!storeInterior || storeInterior==inside);
            if(officerInStore) { storeInterior=inside; checkStoreEnclosure=false; }
            for(size_t i=0;i<2;++i) {
                auto& ped=incidentPeds[i];
                if(!exists(ped)) {
                    Vector3 spot{};
                    const bool nearOfficer=officerInStore &&
                        safeFloor(GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(me,{i?2.f:-2.f,4.f,0,0}),spot,inside) &&
                        shopFloor(spot,anchor,inside) && distance(here,spot)>=1.5f &&
                        (!i || distance(position(incidentPeds[0]),spot)>=1.6f);
                    if(nearOfficer) coveredStoreFloor[i]=false;
                    if(outside){
                        if(!forecourtSuspect(anchor,here,i,spot)){
                            instruction=L"Waiting for clear walkable ground near the Arrow Gas pumps.";return;
                        }
                        coveredStoreFloor[i]=false;
                    }else if(!nearOfficer && !storeFloor(anchor,here,i,spot)) return;
                    const float heading=market?facing(spot,i==runnerSlot()?marketClerk:storefront):GET_ENTITY_HEADING(me);
                    if(!spawn(i,spot,heading)) return;
                    if(outside && !(distance(position(ped),spot)<1.25f)){
                        vh::invoke<void>(0x066C9A3A33F10EBFull,&ped);ped={};
                        instruction=L"Waiting for a clear position on the forecourt.";return;
                    }
                    storeFloorZ[i]=spot.z;
                    storeRoomDeadline[i]=GetTickCount64()+3000;
                }
                const bool onFloor=market?atMarketRole(position(ped),marketRole(i),true):std::abs(position(ped).z-storeFloorZ[i])<=1.5f;
                const auto room=GET_INTERIOR_FROM_ENTITY(ped);
                if(!outside && onFloor && !coveredStoreFloor[i] && !room && GetTickCount64()<storeRoomDeadline[i]) {
                    instruction=L"Waiting for the 24/7 interior to finish loading."; return;
                }
                if(!onFloor || (!coveredStoreFloor[i] && room!=storeInterior) ||
                   (outside && (!onForecourt(ped,anchor) || (i && distance(position(ped),position(incidentPeds[0]))<1.5f)))) {
                    vh::invoke<void>(0x066C9A3A33F10EBFull,&ped);
                    ped={};
                    instruction=outside?L"Forecourt placement changed. Dispatch will retry.":L"Store interior still loading. Dispatch will retry."; return;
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
            started=true;
            const auto runner=incidentPeds[runnerSlot()];
            const auto accomplice=incidentPeds[1-runnerSlot()];
            // The 24/7 alarm stays on the building, even when actors move.
            // At Arrow Gas use the first verified forecourt position.
            if(!counter)counter=position(outside?incidentPeds[0]:runner);
            nextLookout=GetTickCount64()+2600;
            if(!market)TASK_TURN_PED_TO_FACE_ENTITY(accomplice,runner,2500,0.f,0.f,0.f);
            if(storePlan==2 && !IS_PED_ARMED(accomplice,4))gps::queueWeapon(accomplice,0x5875b5dcu,24);
            loot.give(runner,bananaShop());nextLootAttempt=GetTickCount64()+1000;
            if(!current()){loot.clear();return;}
            const bool witness=tryStoreClerk(me,here,anchor);
            if(outside)instruction=witness?L"Clerk and two suspects outside at Arrow Gas.":L"Two suspects by the pumps. Approach on foot.";
            else instruction=witness?L"The clerk is inside. Locate both robbers.":L"Two robbers inside. Approach the shop entrance on foot.";
            reportShop(instruction);
            return;
        }
        if(call->incident==Incident::Pursuit) {
            if(!vh::runtime.spawn) { instruction=L"Vehicle spawner unavailable. Request relief."; return; }
            alignas(16) Vector3 road{};
            alignas(16) float heading=0;
            if(!exists(vehicle)) {
                anchor=pursuitAnchor(anchor);
                if(!clearRoad(anchor,here,road,heading,true)) {
                    if(std::hypot(anchor.x-arrowForecourt.x,anchor.y-arrowForecourt.y)>=25.f ||
                       distance(here,arrowForecourt)<8.f || !clearForBuffalo(arrowForecourt,4.5f)) {
                        if(buffaloAttempts%10==1)fleetSample("Buffalo / no safe forecourt, retrying");
                        instruction=L"Waiting for space on Route 1 or the Arrow Gas forecourt."; return;
                    }
                    road=arrowForecourt; heading=GET_ENTITY_HEADING(me);
                    fleetSample("Buffalo / forecourt spawn selected");
                }
                char spawnInfo[130];
                sprintf_s(spawnInfo,"Buffalo / clear location %.1f %.1f %.1f / officer %.1f m away",road.x,road.y,road.z,distance(here,road));
                fleetSample(spawnInfo);
                if(!vh::runtime.spawn(::fleet::marked[2].model,road,heading,&vehicle) || !exists(vehicle)) {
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
            fleetSample("Buffalo / vehicle and driver seat confirmed");
            instruction=L"Occupied stolen Buffalo located. Approach the vehicle marker.";
            report(instruction);
            return;
        }
        Vector3 spot{};
        auto clearSpot=[&](Vector3 p) {
            return distance(here,p)>=3.f && !vehicleAtPoint(p,2.5f);
        };
        bool found=false;
        constexpr Vector3 offsets[]{{},{7,0,0,0},{-7,0,0,0},{0,7,0,0},{0,-7,0,0}};
        {
            // Sampled at ground level during the Arrow Gas playtest, independent of the canopy waypoint height.
            constexpr auto forecourt=arrowForecourt;
            if(std::hypot(anchor.x-forecourt.x,anchor.y-forecourt.y)<25.f) {
                if(clearSpot(forecourt)) { spot=forecourt; found=true; }
                else for(auto offset:offsets) {
                    Vector3 nearby{forecourt.x+offset.x,forecourt.y+offset.y,0,0};
                    if(gps::destinationHeight({nearby.x,nearby.y},nearby.z)==gps::Result::Set &&
                       std::abs(nearby.z-forecourt.z)<1.5f && clearSpot(nearby) && !GET_INTERIOR_AT_COORDS(nearby)) {
                        spot=nearby; found=true; break;
                    }
                }
            }
        }
        if(!found) for(auto offset:offsets) {
            Vector3 sample{anchor.x+offset.x,anchor.y+offset.y,anchor.z,0};
            if(safeFloor(sample,spot,0) && clearSpot(spot)) {found=true;break;}
        }
        if(!found) {
            alignas(16) Vector3 road{};
            alignas(16) float heading=0;
            if(clearRoad(anchor,here,road,heading) && !GET_INTERIOR_AT_COORDS(road)) {
                spot=road;
                found=true;
            }
        }
        if(!found) {
            if(distance(here,anchor)>20.f || !IS_PED_ON_FOOT(me) || GET_INTERIOR_FROM_ENTITY(me) ||
               !gps::validDestination({here.x,here.y,here.z})) {
                walked.reset();
                instruction=L"Walk onto the forecourt near the call marker."; return;
            }
            if(!walked || distance(*walked,here)>16.f || std::abs(walked->z-here.z)>2.f) walked=here;
            spot=*walked;
            if(!clearSpot(spot)) {
                if(distance(here,spot)>=3.f) walked=here;
                instruction=L"Walk a few metres across the forecourt, clear of parked cars."; return;
            }
        }
        if(!exists(incidentPeds[0]) && !spawn(0,spot,GET_ENTITY_HEADING(me))) return;
        started=true;
        instruction=L"Gunman located on the forecourt.";
        report(instruction);
    }
    void shopWait() {
        if(lastShopWait!=instruction) { reportShop(instruction); lastShopWait=instruction; }
    }
    void update(const Dispatch& job,unsigned shiftId,Ped me) {
        const auto* next=job.duty && job.accepted?townStopById(job.incident):nullptr;
        if(next && next->incident==Incident::Report) next=nullptr;
        if(next!=call || generation!=shiftId || assignment!=job.assignment) {
            finish(); call=next; generation=shiftId; assignment=job.assignment;
            if(call && call->incident==Incident::StoreAlarm) {
                if(!forecourtShop() && atMarket({job.point.x,job.point.y,0,0})){
                    counter=storefront;
                    reportShop(L"24/7 interior assigned.");
                }
                static std::mt19937 shopRng(std::random_device{}());
                static unsigned previousStore=3;
                storePlan=selectStore(std::uniform_int_distribution<unsigned>(0,9)(shopRng),previousStore);
                wchar_t where[120];
                swprintf_s(where,L"Assignment %u, tracking shop at X %.1f, Y %.1f.",assignment,job.point.x,job.point.y);
                reportShop(where);
            }
        }
        if(!call || !exists(me) || IS_PED_DEAD_OR_DYING(me,FALSE)) {shopAlarm.stop(); return;}
        const auto here=position(me);
        Vector3 origin{job.point.x,job.point.y,here.z,0};
        const bool outsideShop=forecourtShop();
        if(outsideShop)origin.z=arrowForecourt.z;
        if(call->incident==Incident::StoreAlarm && !outsideShop && !shopContact && IS_PED_ON_FOOT(me)){
            const float d=std::hypot(origin.x-here.x,origin.y-here.y);
            if(d>=7.f && d<=22.f && !GET_INTERIOR_FROM_ENTITY(me))shopExit=here;
        }
        if(call->incident==Incident::StoreAlarm && !outsideShop)playAlarm(origin,here);
        if(!started) {
            const auto range=std::hypot(here.x-origin.x,here.y-origin.y);
            const auto now=GetTickCount64();
            if(call->incident==Incident::StoreAlarm && std::isfinite(range)) {
                const auto metres=std::to_wstring(std::lround(range))+L" m from shop.";
                if(!shopTracked) { reportShop(L"First officer position: "+metres); shopTracked=true; }
                if(range<=sceneStreamingRadius && !shopStreamReached) {
                    reportShop(L"Entered 175 m streaming radius at "+metres); shopStreamReached=true;
                }
                if(range<=suspectSpawnRadius && !shopPlacementReached) {
                    reportShop(L"Entered 100 m suspect placement radius at "+metres); shopPlacementReached=true;
                }
            }
            const bool stream=range<=sceneStreamingRadius && now>=nextStream;
            const bool place=range<=suspectSpawnRadius && now>=retry;
            if(stream || place) {
                // The surveyed elevation is a search seed only. A room or
                // enclosed floor must still be verified before spawning.
                const bool market=call->incident==Incident::StoreAlarm && !outsideShop && atMarket(origin);
                if(market)origin=storefront;
                else if(!outsideShop)origin=sceneAnchor(job.point,here.z);
                // Both Test 12 waypoint heights were above the actual road.
                // Stream collision at the same height used by placement.
                if(call->incident==Incident::Pursuit)origin=pursuitAnchor(origin);
                checkStoreEnclosure=false;
                if(call->incident==Incident::StoreAlarm && !outsideShop && !market && !shopStreetLevel(origin)) {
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
                if(started) {
                    if(call->incident!=Incident::StoreAlarm || clerkPlaced) releaseModels();
                    const auto officerPos=position(me);
                    spawnMetres=static_cast<int>(std::lround(std::hypot(officerPos.x-origin.x,officerPos.y-origin.y)));
                }
                if(!started) {
                    if(call->incident==Incident::StoreAlarm) shopWait();
                    else if(before!=instruction) report(instruction);
                }
            }
        }
        if(!started) { publish(instruction); return; }
        if(!current()) return;
        if(outsideShop)playAlarm(origin,here);
        if(call->incident==Incident::StoreAlarm && tryStoreClerk(me,here,origin)) {
            releaseModels();
            reportShop(outsideShop?L"Arrow Gas clerk located by the pumps. Ask about the alarm.":
                L"The clerk is inside the store. Approach to ask about the alarm.");
        }
        if(call->incident==Incident::StoreAlarm){
            establishShopContact(me,here,origin);
            if(!shopContact){
                const auto runner=incidentPeds[runnerSlot()],lookout=incidentPeds[1-runnerSlot()];
                auto available=[&](Ped p){return p!=suspect && exists(p) && !IS_PED_DEAD_OR_DYING(p,FALSE) &&
                    !hasCustodyRestraint(p) && IS_PED_ON_FOOT(p);};
                if(clerkCompliance.next && available(runner) && available(clerk))
                    clerkCompliance.update(clerk,runner,GetTickCount64());
                if(clerkApproach && available(runner) && exists(clerk) && closeTo(runner,clerk,2.2f)){
                    clerkApproach=false;
                    TASK_TURN_PED_TO_FACE_ENTITY(runner,clerk,2500,0.f,0.f,0.f);
                }
                const auto now=GetTickCount64();
                constexpr uint64_t turnTo=0xF53C7A8EE2256CF5ull;
                if(shopExit && now>=nextLookout && available(lookout) && vh::runtime.exists(turnTo)){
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
                markers[0].update("Medical patient",p,"blip_style_objective",false,nullptr,true);
            } else markers[0].update("",{},"blip_style_objective");
            publish(instruction,complete);return;
        }
        const size_t count=call->incident==Incident::StoreAlarm?2:1;
        bool finished=true;
        nearestMetres=-1;
        for(size_t i=0;i<count;++i) {
            const auto ped=incidentPeds[i];
            auto& result=results[i];
            if(releasedFromStop[i]) {
                releasedFromStop[i]=false; result=Result::Pending; runnerMask&=~(1u<<i);surrenderMask&=~(1u<<i);armedMask&=~(1u<<i);
            }
            // A wounded actor may recover, be cuffed and enter transport after first being reported down.
            if(result==Result::Down && ped==suspect && hasCustodyRestraint(ped)) result=Result::Cuffed;
            if(result==Result::Pending) {
                if(!exists(ped)) result=Result::Escaped;
                else if(IS_ENTITY_DEAD(ped) || IS_PED_DEAD_OR_DYING(ped,FALSE)){
                    result=Result::Down;
                    char note[128];
                    sprintf_s(note,"Incident / actor %u down / %.1f m / marker retiring",unsigned(i+1),distance(here,position(ped)));
                    fleetSample(note);
                }
                else if(hasCustodyRestraint(ped)) result=Result::Cuffed;
                else if(call->incident==Incident::Pursuit) {
                    if(driverWaiting) { lastSeen=position(ped); sightTime=GetTickCount64(); }
                    else {
                        trackDriver(me,ped,GetTickCount64());
                        if(!hadVisual && GetTickCount64()-sightTime>=30000) result=Result::Escaped;
                    }
                } else if(!closeTo(me,ped,165.f)) result=Result::Escaped;
            }
            if(result!=Result::Pending) {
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
            if(call->incident==Incident::Pursuit && buffaloLocator.expired(ped,GetTickCount64()))
                markers[i].update("",{},"blip_style_objective");
            else markers[i].update(call->incident==Incident::Shooting?"Gunman":call->incident==Incident::Pursuit?(driverWaiting?"Stolen Buffalo":hadVisual?"Fleeing driver":"Driver last seen"):i?"Store suspect 2":"Store suspect 1",
                              trackedPoint,"blip_style_objective",false,nullptr,true);
            if(ped==suspect) {
                if(call->incident==Incident::StoreAlarm && i==runnerSlot())loot.drop();
                continue;
            }
            if(surrenderMask&(1u<<i))sceneCompliance[i].update(ped,me,GetTickCount64());
            if(!(documentedCombat&(1u<<i)) && (call->incident==Incident::StoreAlarm || call->incident==Incident::Shooting) &&
               IS_PED_ARMED(ped,4) && vh::runtime.exists(0x9959D871B7A60E03ull) && vh::invoke<bool>(0x9959D871B7A60E03ull,ped,me) &&
               visual(me,ped)){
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
                if(shopContact)reactAtShop(i,me,ped);
            }
            if(call->incident==Incident::Pursuit && driverWaiting && range<=45.f) {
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
                    fleetSample("Buffalo / lost driver seat / retry placement");
                    instruction=L"Buffalo driver unavailable. Dispatch will retry.";
                    publish(instruction);return;
                }
                seatMissingSince=0;
                driverWaiting=false; driveIssued=true; buffaloLocator.start(ped,vehicle,GetTickCount64());
                if(seated) {
                    flight.start(ped,vehicle,me,GetTickCount64(),(1u<<3)|(1u<<4));
                    instruction=L"Buffalo fleeing! Keep the driver in sight.";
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
            if(call->incident==Incident::Shooting && !combatIssued) {
                if(!weaponRequested) {
                    weaponRequested=true; weaponTimeout=GetTickCount64()+4000;
                    _GIVE_WEAPON_COLLECTION_TO_PED(ped,style("LOADOUT_CHEAT_BASIC_WEAPONS"),style("loadout"));
                }
                if(!IS_PED_ARMED(ped,4)) {
                    bool hasFirearm=false;
                    for(unsigned item:{0x5875b5dcu,0xf238661cu,0x298d4e30u}) {
                        if(HAS_PED_GOT_WEAPON(ped,item,0,FALSE)) {
                            hasFirearm=true;
                            vh::invoke<void>(0xAB6883F352096D4Dull,ped,item,TRUE,0,FALSE,FALSE,0); break;
                        }
                    }
                    // Some civilian inventories receive no firearm from the generic loadout.
                    // Submit the same guarded inventory transaction used by the armory once.
                    if(!hasFirearm && !pistolRequested && GetTickCount64()>=weaponTimeout) {
                        pistolRequested=true;
                        if(gps::queueWeapon(ped,0x5875b5dcu,24)) weaponTimeout=GetTickCount64()+3000;
                    }
                }
                if(IS_PED_ARMED(ped,4)) {
                    TASK_COMBAT_PED(ped,me,0,0,0,0); combatIssued=true;
                    instruction=L"Armed suspect engaging. Resolve the encounter.";
                    report(instruction);
                } else if(GetTickCount64()>=weaponTimeout) {
                    sceneCompliance[i].start(ped,me,GetTickCount64()); surrenderMask|=1u<<i; combatIssued=true;
                    instruction=L"Weapon issue unconfirmed. Suspect is surrendering.";
                }
            }
        }
        if(!finished) {
            if(count==2 && (results[0]==Result::Cuffed || results[1]==Result::Cuffed))
                instruction=L"One detained. Account for the remaining suspect.";
            publish(instruction); return;
        }
        if(call->incident==Incident::StoreAlarm)shopAlarm.stop();
        bool down=false,escaped=false;
        for(size_t i=0;i<count;++i) { down|=results[i]==Result::Down; escaped|=results[i]==Result::Escaped; }
        if(count==1) publish(escaped?L"Suspect escaped. Dispatch issued a lookout.":down?L"Suspect down. Dispatch notified.":L"Suspect in custody.",true);
        else if(results[0]==results[1]) publish(escaped?L"Both robbers escaped. Lookout issued.":down?L"Both robbers down. Dispatch notified.":L"Both robbers in custody.",true);
        else publish(down && escaped?L"One robber down. One escaped.":down?L"One robber in custody. One down.":L"One robber in custody. One escaped.",true);
    }
};
