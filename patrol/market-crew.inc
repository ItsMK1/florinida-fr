// One independent roll per 24/7 assignment. Crew size excludes the driver.
static unsigned marketPlan(unsigned roll,bool required=false){return !required && roll==0?2u:1u;}
// The isolated launcher sets this for its game process only.
static bool requireMarketCar(){
    wchar_t setting[2]{};
    return GetEnvironmentVariableW(L"FFR_TEST_GETAWAY",setting,2)==1 && setting[0]==L'1';
}
bool getawayTest=false;
static constexpr unsigned maxCarTries=12;
// Waiting-driver plan only. Test 12 seated the driver at 81.6 m and boarded at
// 17.1 m because crew placement at 100 m gated contact. Standoffs and other
// calls keep the shared 175 m streaming and 100 m placement radii.
static constexpr float getawayStreamRadius=325.f, getawaySpawnRadius=250.f,
    getawayCrewRadius=175.f, getawayRunRadius=110.f;
static_assert(getawayStreamRadius>getawaySpawnRadius && getawaySpawnRadius>getawayCrewRadius &&
              getawayCrewRadius>getawayRunRadius);
// Robbers hold their ground around a store with no known interior.
bool standoffOutside() const {return exteriorEscape && storePlan==2;}
static constexpr float standoffRadius=60.f;
bool waitingDriverPlan() const {return marketCrew && storePlan==1;}
float shopStreamRadius() const {return waitingDriverPlan()?getawayStreamRadius:sceneStreamingRadius;}
float shopPlacementRadius() const {return waitingDriverPlan()?getawayCrewRadius:suspectSpawnRadius;}
ULONGLONG nextCarStage=0;
unsigned earlyCarTries=0;
unsigned carTries=0;
// Only attempts inside the boarding radius spend the standoff budget.
unsigned closeCarTries=0;
std::array<ULONGLONG,4> crewCheck{};
std::array<unsigned,4> exitOrders{};
bool marketCrew=false;
unsigned insideCrew=2,boardingMask=0;
ULONGLONG boardingUntil=0;
size_t wheelman() const {return insideCrew;}
int seatFor(size_t i) const {return i==wheelman()?-1:int(i);}

void prepareRobber(size_t i,Ped ped){
    if(!exists(ped) || IS_PED_DEAD_OR_DYING(ped,FALSE) || underOrder(ped) ||
       hasCustodyRestraint(ped) || (surrenderMask&(1u<<i)))return;
    auto& inventory=actorInventory[i];
    if(inventory.selected)return;
    if(IS_PED_ARMED(ped,4)){inventory.selected=true;return;}
    if(!inventory.deadline){
        inventory.item=shotPresets[0];
        inventory.deadline=GetTickCount64()+3000;
        gps::queueWeapon(ped,inventory.item,24);
        return;
    }
    if(HAS_PED_GOT_WEAPON(ped,inventory.item,0,FALSE) && vh::runtime.exists(0xAB6883F352096D4Dull)){
        vh::invoke<void>(0xAB6883F352096D4Dull,ped,inventory.item,TRUE,0,FALSE,FALSE,0);
        inventory.selected=IS_PED_ARMED(ped,4)!=0;
    }else if(!inventory.fallback && GetTickCount64()>=inventory.deadline){
        inventory.fallback=true;
        _GIVE_WEAPON_COLLECTION_TO_PED(ped,style("LOADOUT_CHEAT_BASIC_WEAPONS"),style("loadout"));
        fleetSample("Shop / crew loadout delayed / collection fallback");
    }
}

struct ParkingBay { Vector3 point; float heading; };
ParkingBay marketParking{};
static constexpr ParkingBay marketBays[]{
    {{-2011.984f,-5368.699f,5.965f,0},2.116584f},
    {{-2014.882f,-5354.526f,5.968f,0},1.783962f},
    {{-2014.616f,-5362.256f,5.970f,0},2.352865f}
};
ULONGLONG shopMarkerUntil=0;
bool shopMarkerExpired(ULONGLONG now)const{return (marketCrew || exteriorEscape) && shopMarkerUntil && now>=shopMarkerUntil;}
bool marketParkingClear(Vector3 here,Vector3& road,float& heading){
    // Only surveyed exterior positions. The store interior volume extends
    // over the forecourt, so test the car footprint at the supplied height.
    for(unsigned i=0;i<std::size(marketBays);++i){
        const auto index=(assignment%std::size(marketBays)+(carTries?carTries-1:0)+i)%std::size(marketBays);
        const auto& bay=marketBays[index];
        const auto& p=bay.point;
        const bool nearOfficer=distance(here,p)<5.f;
        bool clear=!nearOfficer;
        float blockedAt=0;
        if(clear)for(float step:{0.f,-1.2f,1.2f,-2.f,2.f}){
            const Vector3 point{p.x-std::sin(bay.heading)*step,p.y+std::cos(bay.heading)*step,p.z+.65f,0};
            if(!clearForBuffalo(point,1.45f)){blockedAt=step;clear=false;break;}
        }
        char line[128];
        sprintf_s(line,"Shop / surveyed bay %u / attempt %u / %s / offset %.1f",unsigned(index+1),
                  carTries?carTries:earlyCarTries,nearOfficer?"near officer":clear?"clear":"occupied",blockedAt);
        fleetSample(line);
        if(clear){road=p;heading=bay.heading;return true;}
    }
    return false;
}

bool stageMarketCar(Vector3 here,bool early=false){
    if(storePlan==2){fleetSample("Shop / standoff");return true;}
    // The interior can finish loading well after the driver. Reuse the
    // confirmed pair and never treat our own driver as an occupied seat.
    if(driverWaiting){
        const auto driver=incidentPeds[wheelman()];
        if(exists(vehicle) && exists(driver) && !IS_ENTITY_DEAD(vehicle) && !IS_PED_DEAD_OR_DYING(driver,FALSE) &&
           GET_PED_IN_VEHICLE_SEAT(vehicle,-1)==driver && distance(position(vehicle),marketParking.point)<=3.f)
            return true;
        if(exists(vehicle)){
            if(vh::runtime.exists(handbrake))vh::invoke<void>(handbrake,vehicle,FALSE);
            SET_VEHICLE_AS_NO_LONGER_NEEDED(reinterpret_cast<Any>(&vehicle));
        }
        if(exists(driver)){
            if(vh::runtime.exists(blockAmbientEvents))vh::invoke<void>(blockAmbientEvents,driver,FALSE);
            vh::invoke<void>(0xE9D4698BB68E2D07ull,&incidentPeds[wheelman()]);
        }
        incidentPeds[wheelman()]={};vehicle={};incidentVehicle={};
        driverWaiting=false;actorCount=insideCrew;
        fleetSample("Shop / staged car or driver lost before crew ready / retrying");
    }
    const float shopRange=std::hypot(here.x-storefront.x,here.y-storefront.y);
    if(!carTries && !earlyCarTries){
        char line[128];
        sprintf_s(line,"Shop / first getaway placement attempt / officer %.1f m from shop / car radius %.0f m",
                  shopRange,getawaySpawnRadius);
        fleetSample(line);
    }
    const unsigned attempt=early?++earlyCarTries:++carTries;
    // Far attempts only wait for streaming or a clear bay. The crew can't
    // run before getawayRunRadius, so don't fall back to a standoff early.
    if(!early && shopRange<=getawayRunRadius)++closeCarTries;
    auto retryCar=[&](const char* why,const wchar_t* detail,bool keepCar=false){
        fleetSample(why);
        instruction=detail;
        const bool again=early || getawayTest || closeCarTries<maxCarTries;
        if(!keepCar || !again){
            if(exists(vehicle))SET_VEHICLE_AS_NO_LONGER_NEEDED(reinterpret_cast<Any>(&vehicle));
            vehicle={};incidentVehicle={};
        }
        if(!current())return false;
        if(again){
            if(carTries>=maxCarTries)retry=GetTickCount64()+2000;
            return false;
        }
        storePlan=2;
        fleetSample("Shop / getaway setup exhausted within boarding radius / fallback standoff");
        reportShop(L"Getaway vehicle unavailable. The crew is staying inside.");
        return true;
    };
    if(!vh::runtime.spawn || !vh::runtime.spawnPed || !vh::runtime.exists(0xB92F63573DF1AF55ull) ||
       !vh::runtime.exists(0xBC7CEFEA7DA35C12ull))
        return retryCar("Shop / vehicle, clearance or boarding API unavailable",L"Getaway vehicle support unavailable. Request relief.");
    const auto& road=marketParking.point;
    if(!exists(vehicle)){
        if(!marketParkingClear(here,marketParking.point,marketParking.heading))
            return retryCar("Shop / all three surveyed bays unavailable",L"All three getaway spots blocked. Waiting for space.");
        if(!vh::runtime.spawn(stolen::cars[0].model,road,marketParking.heading,&vehicle) || !exists(vehicle))
            return retryCar("Shop / getaway vehicle creation failed",L"Getaway car still loading. Retrying.");
        incidentVehicle=vehicle;
    }
    // A driver can stream later than the car. Reuse that car rather than
    // leaving a duplicate to occupy one of the three surveyed positions.
    auto placed=[&](){
        const auto p=position(vehicle);
        return gps::validDestination({p.x,p.y,p.z}) && distance(p,road)<=3.f && std::abs(p.z-road.z)<=1.8f;
    };
    for(int i=0;i<12 && current() && exists(vehicle) && !placed();++i)vh::runtime.wait(0);
    if(!current() || !exists(vehicle) || !placed())
        return retryCar("Shop / vehicle placement unconfirmed",L"Getaway car missed the parking spot. Retrying.");
    // Match the Stolen Car visibility setup and confirm the engine's flag.
    vh::invoke<void>(0x37B27ED0E86B4B03ull,vehicle,TRUE);
    if(vh::runtime.exists(0x805BFB3500369134ull) && !vh::invoke<bool>(0x805BFB3500369134ull,vehicle))
        return retryCar("Shop / car visibility pending",L"Waiting for the getaway car to become visible.",true);
    for(int seat=-1;seat<int(insideCrew);++seat)if(!IS_VEHICLE_SEAT_FREE(vehicle,seat))
        return retryCar("Shop / crew seat unavailable",L"Getaway vehicle occupied. Checking another spot.");
    const auto slot=insideCrew;
    const auto side=GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(vehicle,{-2.f,0,0,0});
    const auto releaseDriver=[&](){
        if(exists(incidentPeds[slot]))vh::invoke<void>(0x066C9A3A33F10EBFull,&incidentPeds[slot]);
        incidentPeds[slot]={};
    };
    if(!spawn(slot,side,marketParking.heading) || !exists(vehicle) || !IS_VEHICLE_SEAT_FREE(vehicle,-1)){
        releaseDriver();
        return retryCar("Shop / waiting driver unavailable",L"Waiting for the getaway driver.",true);
    }
    const auto driver=incidentPeds[slot];
    if(vh::runtime.exists(blockAmbientEvents))vh::invoke<void>(blockAmbientEvents,driver,TRUE);
    SET_PED_INTO_VEHICLE(driver,vehicle,-1);
    for(int i=0;i<12 && current() && exists(vehicle) && GET_PED_IN_VEHICLE_SEAT(vehicle,-1)!=driver;++i)
        vh::runtime.wait(0);
    if(!current() || !exists(vehicle) || !exists(driver) || !placed() || GET_PED_IN_VEHICLE_SEAT(vehicle,-1)!=driver){
        releaseDriver();
        return retryCar("Shop / driver seat not confirmed",L"Waiting for the getaway driver to take the seat.",true);
    }
    actorCount=insideCrew+1;incidentVehicle=vehicle;
    driverWaiting=true;
    if(vh::runtime.exists(handbrake))vh::invoke<void>(handbrake,vehicle,TRUE);
    const auto p=position(vehicle);
    char line[200];
    const auto officerPos=position(PLAYER_PED_ID());
    sprintf_s(line,"Shop / getaway driver seated / XYZ %.3f %.3f %.3f / requested %.3f %.3f %.3f / attempt %u / officer %.1f m",
              p.x,p.y,p.z,road.x,road.y,road.z,attempt,std::hypot(officerPos.x-storefront.x,officerPos.y-storefront.y));
    fleetSample(line);
    return true;
}

bool crewActive(size_t i) const {
    const auto p=incidentPeds[i];
    return results[i]==Result::Pending && exists(p) && !underOrder(p) && !hasCustodyRestraint(p) &&
           !IS_PED_DEAD_OR_DYING(p,FALSE);
}
bool crewOutstanding() const {
    for(size_t i=0;i<actorCount;++i){
        const auto p=incidentPeds[i];
        if(results[i]==Result::Pending && exists(p) && !hasCustodyRestraint(p) && !IS_PED_DEAD_OR_DYING(p,FALSE))return true;
    }
    return false;
}
void updateMarketCar(Ped me,ULONGLONG now){
    // Don't ask the officer to account for a crew that is already accounted for.
    if(storePlan==2 || !crewOutstanding())return;
    const auto driver=incidentPeds[wheelman()];
    // Escaped at the wheel is not an interrupted getaway.
    if(driveIssued && results[wheelman()]==Result::Escaped && exists(vehicle) && exists(driver) &&
       GET_PED_IN_VEHICLE_SEAT(vehicle,-1)==driver)return;
    const bool usable=exists(vehicle) && !IS_ENTITY_DEAD(vehicle) && crewActive(wheelman());
    const bool seated=usable && GET_PED_IN_VEHICLE_SEAT(vehicle,-1)==driver;
    if(driveIssued && seated){flight.update(driver,vehicle,now);return;}
    if(!boardingUntil)boardingUntil=now+18000;
    bool together=true,boarded=false;
    if(usable)for(size_t i=0;i<insideCrew;++i){
        if(!crewActive(i))continue;
        const bool aboard=GET_PED_IN_VEHICLE_SEAT(vehicle,seatFor(i))==incidentPeds[i];
        together&=aboard;boarded|=aboard;
    }
    if(!driveIssued && usable && !(seated && boarded && together) && now<boardingUntil)return;
    if(driverWaiting && exists(vehicle) && vh::runtime.exists(handbrake))
        vh::invoke<void>(handbrake,vehicle,FALSE);
    driverWaiting=false;
    if(!driveIssued && seated && boarded && together){
        driveIssued=true;
        fleetSample("Shop / active crew aboard / starting Stolen Car pursuit");
        flight.start(driver,vehicle,me,now,1u<<5);
        flight.getaway=true;
        instruction=L"Getaway underway. Follow the getaway car.";
        reportShop(instruction);
    }else{
        storePlan=2;driveIssued=false;
        instruction=L"Getaway interrupted. Account for the remaining suspects.";
        reportShop(instruction);
    }
}

void reactAtMarket(size_t i,Ped me,Ped ped){
    if(!crewActive(i) || taskRunning(ped,106))return;
    const unsigned bit=1u<<i;
    if(storePlan!=2 && exists(vehicle)){
        if(GET_PED_IN_VEHICLE_SEAT(vehicle,seatFor(i))==ped)return;
        if(!driveIssued){
            if(!(boardingMask&bit) && IS_VEHICLE_SEAT_FREE(vehicle,seatFor(i))){
                CLEAR_PED_TASKS(ped,TRUE,FALSE);
                vh::invoke<void>(0xB92F63573DF1AF55ull,ped,vehicle,16000,seatFor(i),2.f,1);
                boardingMask|=bit;
            }
            return;
        }
    }
    if(ped==pickupPassenger)return;
    const auto now=GetTickCount64();
    if(storePlan==2 && i==wheelman()){
        // Same handoff as the Stolen Car driver once the car is abandoned.
        if(!IS_PED_ON_FOOT(ped))return;
        if(!flight.foot.next){
            FlightDrive::keep(ped,false);
            flight.foot.begin(ped,me,now);
        }else flight.foot.update(ped,me,now);
        return;
    }
    if(storePlan==2 && i<insideCrew && exists(vehicle) && GET_PED_IN_VEHICLE_SEAT(vehicle,seatFor(i))==ped){
        // Nobody left to drive. Get out once the car has stopped.
        const auto driver=incidentPeds[wheelman()];
        const bool driverless=!exists(driver) || IS_PED_DEAD_OR_DYING(driver,FALSE) ||
            GET_PED_IN_VEHICLE_SEAT(vehicle,-1)!=driver;
        if(driverless && GET_ENTITY_SPEED(vehicle)<1.5f && exitOrders[i]<3 && now>=crewCheck[i]){
            ++exitOrders[i];crewCheck[i]=now+6000;
            TASK_LEAVE_VEHICLE(ped,vehicle,0,{},0,0);
            fleetSample("Shop / getaway driver lost / passenger leaving car");
        }
        return;
    }
    if(i>=insideCrew || !IS_PED_ON_FOOT(ped) || !IS_PED_ARMED(ped,4))return;
    if(armedMask&bit){
        if(now<crewCheck[i])return;
        crewCheck[i]=now+2000;
        constexpr auto fighting=0x9959D871B7A60E03ull;
        if(!vh::runtime.exists(fighting) || vh::invoke<bool>(fighting,ped,me) ||
           !FootFlight::active(ped))return;
        fleetSample("Shop / standoff interrupted by flight / restoring defensive task");
    }
    {
        crewCheck[i]=now+2000;
        CLEAR_PED_TASKS(ped,TRUE,FALSE);
        // Give native AI space to take cover inside the sales room.
        constexpr auto area=0x8C68B7FB62CEAE5Cull,movement=0x65042FA8B2635EFFull;
        // A crew that bailed out down the road must not be pulled back to the shop.
        const Vector3 center=standoffOutside()?Vector3{site->point.x,site->point.y,site->z,0}:marketCenter;
        const bool atShop=distance(position(ped),center)<=40.f;
        if(atShop && vh::runtime.exists(area))vh::invoke<void>(area,ped,center,standoffOutside()?15.f:7.f,FALSE,FALSE,FALSE);
        if(vh::runtime.exists(movement))vh::invoke<void>(movement,ped,1);
        TASK_COMBAT_PED(ped,me,0,0,0,0);
        armedMask|=bit;
        if(!driveIssued && atShop)instruction=standoffOutside()?L"Armed standoff outside the store.":L"Armed standoff at the 24/7.";
    }
}
