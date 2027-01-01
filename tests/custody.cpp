#include <set>
#include <string>
#include <cstdint>
// Test build only: the dialogue tests stand in for the ambulance spawn when welfareStubbed is
// set. Otherwise the real responders.request runs (see tests/responders.inc).
static bool welfareStubbed=false;
static unsigned welfareStubCalls=0,welfareStubShift=0;
static uint64_t welfareStubPinned=0;
static std::wstring welfareStubReply;
#define FFR_WELFARE_EMS_REQUEST(me,generation,ready,pinned) (welfareStubbed?\
    (++welfareStubCalls,welfareStubPinned=(pinned).a,welfareStubShift=(generation),welfareStubReply):\
    responders.request(Action::RequestEMS,me,generation,ready,pinned))
// Test build only: VIbrantFR.asi's FfrVibrantV1 export, present while vibrantLoaded is set.
#include <vector>
struct VibrantCall { unsigned long long lo,hi; unsigned stage,preset; };
static std::vector<VibrantCall> vibrantCalls;
static bool vibrantLoaded=false;
static int vibrantReply=0;
static int vibrantStub(unsigned long long lo,unsigned long long hi,unsigned stage,unsigned preset){
    vibrantCalls.push_back({lo,hi,stage,preset});return vibrantReply;
}
#define FFR_VIBRANT_EXPORT() (vibrantLoaded?&vibrantStub:static_cast<int(*)(unsigned long long,unsigned long long,unsigned,unsigned)>(nullptr))
// Test build only: what the siren box would play, per channel, and whether the recordings loaded.
static int sirenPlays[3]{-1,-1,-1};
static bool sirenReady=true,sirenShown=true;
#define FFR_SIREN_SHOWN() sirenShown
#define FFR_SIREN_SOUND(channel,clip,volume) (void(volume),void(sirenPlays[channel]=(clip)))
#define FFR_SIREN_READY() sirenReady
// No keys are held in here: the tests also run while someone is playing.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
static SHORT testNoKeys(int){return 0;}
#define GetAsyncKeyState testNoKeys
#include "../patrol.cpp"
#include <stdexcept>
#include <limits>
#include <map>
#include <cstdio>

// Exercise the patrol commands through the same typed calls as a ViceHook fiber.
// Use script references for one officer, a civilian and a two/four-seat test car.
namespace {
uint64_t current,ret[16];
bool testingStop=false,hasCurb=true,passengerOnStop=false;
// Traffic-stop geometry: a cross street's nodes between these world Y values,
// and a road-side answer displaced to the right by curbEdgeOffset.
float junctionFrom=0.f,junctionTo=0.f,curbEdgeOffset=0.f;
// When positive, road ends at this world X wherever the car is (not padPosition-relative).
float worldRoadEdge=0.f;
// When positive, the road-side answer is this world X (0.7 Test #2 replays). See the roadSide mock.
float roadSideLine=0.f,roadSideSnapBelow=-1e9f,roadSideGapFrom=1e9f,roadSideGapTo=-1e9f;
bool claimedCar=false,claimedDriver=false;
int stopHaltsReleased=0;
float trafficCruise=0;
bool signalLights=false;
bool pickupOfficerOutside=false,simulateHandoff=false;
Vector3 pickupOfficerPosition{},pickupPrisonerPosition{};
unsigned toPrisoner=0,toTransport=0,toGuard=0;
bool checkingID=false,insideStop=false;
bool fieldDriving=false;
bool injuredFieldSubject=false;
unsigned portraitRays=0,portraitsTaken=0,reframes=0;bool portraitCam=false;Vector3 portraitLens{};
bool tryingToEnter=false;
bool driverOnStop=true,trafficCarDriveable=true;
int trafficDoorLock=1;
unsigned pursuitIndicatorsOff=0;
bool rightIndicator=false,leftIndicator=false;
bool parkingBrake=false,crewLoaded=true;
bool rejectTransportDecal=false,alternateTransportOnly=false;
uint64_t pickupGuard=0;
unsigned parkingBrakeApplications=0;
float trafficSpeed=0,testTopSpeed=68.f,testHeading=0;
float lastMissionArgument=0;
unsigned estimateReads=0;
Vehicle estimatedCar{};
bool pursuitRoad=false,rejectRoadSurface=false;
Vector3 queuedAt{};
bool leadProbe=false;
unsigned pendingLeadReads=0,leadRayCount=0;
constexpr Vehicle queuedCar{78,1};
Vehicle missionTraffic{};    // a script-owned car in traffic: plate-readable, never stoppable
unsigned vehicleOffsets=0;   // world points measured from the officer's car
int holdOrders=0;
int parkingOrders=0,alignOrders=0;
int simulatedMission=8;
bool nativeFlight=false;
unsigned ambientScenario=0;
bool inAmbientScenario=false,leavingAmbientScenario=false;
int scenarioExits=0,clearsAtScenarioQuery=0;
int styleWrites=0;
int ambientPedQueries=0;
bool verifyLookup=false,centerGivesPlayer=false,runnerFootGap=false,runnerInCar=false;
int centeredQueries=0,rosterReads=0;
std::array<uint64_t,9> custodyRoster{};
int cruiseCaps=0,driveOverrides=0,arrests=0,subjectClears=0,wristChecks=0;
bool officerArrestPlaying=false;
int runnerClears=0,runnerTimedOrders=0,arrestLeadIns=0;
bool testClips=false,clipReady=false,secondRole=true;
bool groupStops=false;
bool blockedStop[3]{};
bool groupCuffs[3]{};
int clipLoads=0,clipDrops=0,clipStarts=0,clipStops=0,breakoutStarts=0;
float officerStepSpeed=0.f;
// Standing pair fixtures. Headings in radians, counter-clockwise, 0 faces +y.
float clipYaw[2]{};
int placements=0,noCollisionFrames=0,turnRequests=0;
bool carParked=false,bystanderStanding=false;
Vector3 carAt{},bystanderAt{};
bool awaitingRunnerPose=false;
int busyTask=-1,simulatedTaskStatus=1;
bool keepingCivilian=false;
int handRenewals=0;
bool officerRestrained=false,canArrest=false,subjectHeld=false,otherOfficer=false;
int roleChanges=0,liftState=0,restraintWrites=0,flagWrites=0;
bool foreignAttach=false,fakeSteps=false,proneFixture=false,risingFixture=false;
bool collapsedOnFoot=false;
bool knockoutFlag=false,knockoutProne=false;
Entity carrierTarget{};
Ped otherCarrier{};
Vector3 followerPosition{};
std::vector<uint64_t> args;
Ped player{10,1},civilian{20,1};
Vehicle car{30,1},officerCar{30,1};
bool cuffs=false,attached=false,alive=true,booked=false;
bool itemActive=false,itemSticky=false,subjectClaimed=false;
int secondaryClears=0,subjectClaims=0,subjectReleases=0;
bool factoryPaintTest=false;
int escortOrders=0,extensions=0;Ped escortLeader{};
bool intakeAccepts=true;
bool wounded=false,deadSubject=false,acceptCuffs=true;
bool officerDriving=false,seatTransition=false,ignoreSeatWrite=false;
bool reactionBlocked=false;
bool streetLoaded=true;
int closestVehicleReads=0;
int passengerExits=0;
bool claimedRider=false; // the passenger on the stop
Entity fullCar{32,1};
std::array<uint64_t,11> nearbyList{};
int seatWrites=0,passengerHolds=0;
bool seatExiting=false; // the civilian is getting out while the seat still reads theirs; an accepted placement ends it
int spawns=0,shown=0,reserve=0;
bool mission=false,arrestPlaying=false,priorityTest=false;
bool wallAhead=false,roofDown=false,checkingHands=false,raised=false;
float roadEndsAt=0;
bool noWalkablePoint=false,noRoad=false,officerOutside=false;
bool exteriorSurface=false,waitingForShopRoom=false;
bool shopGeometry=false,shopCeiling=false,shopWalls=false;
bool storeActorsVisible=true;
float pavedTo=-1e9f; // level paving off the road graph up to this x (a bike lane), then the kerb
Vector3 shapeFrom{},shapeTo{},stopRay[2]{};
int stopRolls=0;
int collisionRequests=0,roomPins=0,roomUnpins=0;
int interior=0,combatOrders=0,driveOrders=0;
Ped down{};
Vector3 actorSpots[2]{};
std::vector<Ped> createdActors;
uint64_t rejectedActorModel=0;
Vector3 officerPosition{},padPosition{},blipPosition{};
uint64_t spawnedModel=0;
unsigned blipStyle=0,blipSprite=0,blipTint=0;
float blipSize=0;
std::string blipLog; // A create, S sprite, C colour, Z scale
bool padOccupied=false,blipExists=false;
Vector3 padBlocker{};
bool marketBaysOccupied=false;
bool modelLoaded=true,acceptRoof=true,unitTest=false,hasSight=true,onCamera=true;
Ped unitDriver{45,1};
int unitRouteCount=0,flightOrders=0,standOrders=0;
unsigned lowlinePartA=0,lowlinePartB=0;
unsigned installedLivery=0,installedRoof=0;
unsigned installedLightMod=0;
bool acceptLightMod=true,acceptMontagneDecal=true,offerViceDale=false;
unsigned installedRim=0,locks=0,keysA=0,keysB=0;
bool wheelTest=false;
bool paintTest=false;
unsigned carPaint=1,paintInstalls=0;
bool rejectWhite=false;
// 0.7.0 Test #4: the station fit (paint swap plus individual parts) on a motor-pool Montagne.
bool stationFitTest=false;
unsigned stationSirenFit=0,installedSpecular=0,stationScannerFit=0;
bool lockerTest=false;
patrol::StoryState storyFlags{true,true,false};
std::array<uint64_t,6> kitPresets{};
bool acceptPreset=true,sirenMuted=true;
unsigned setupFrames=0,presetFrame=0,presetCount=0;
const ::fleet::Finish* paintedBy(unsigned preset){
    for(const auto* f:{&::fleet::black,&::fleet::sage,&::fleet::chalk,&::fleet::lummox,&::fleet::leonardGreen,&::fleet::riderA,&::fleet::riderB})if(f->preset==preset)return f;
    return nullptr;
}
bool rejectFirstLowline=false;
int removedCars=0;
bool appearanceReady(Vehicle target){return target==car;}
int modelRequests=0,modelReleases=0;
int wantedLimit=3,stars=2;
int nativeCalls=0, clears=0;
Ped occludedShopPed{};
bool shopWeaponAvailable=true,testShopBag=false,acceptBagModel=true,bagAttached=false,shopOfficerInCar=false;
int bagsRemoved=0;
uint64_t expectedShopProp=patrol::ShopBag::model;
unsigned bagBone=0;
const Object bagFixture{202,1};
Ped activePlayer=player;
struct LockerFixture {
    lockerLook::Look before,officer,worn,shop,rider; // rider: what the hidden Highway rider wears; shop: what the game has besides
    bool clings=false;   // a vest stays on when the new look has none
    bool dropShop=false; // takes the outfit, loses the shop pieces
    unsigned stuckAfter=0; // after this many changes nothing goes on any more
    lockerLook::Look collections[512];
    unsigned issued=0,released=0,removed=0,wearCalls=0,polls=0;
    bool otherStory=false,refused=false,interrupt=false,reject=false,rejectTag=false,mismatch=false;
    // The persistent record the player currently is, and the last spawned reference model.
    unsigned story=0x072b3ff4u;
    uint64_t spawned=fleet::keyLentoOfficer;
    bool ready() const{return true;}
    bool describe(unsigned id,lockerLook::Look& look){
        look=collections[id];return !look.empty();
    }
    bool load(unsigned id){return !refused && !collections[id].empty();}
} lockerFixture;
std::vector<Ped> immune,copsIgnore; int ignoreCalls=0;
unsigned installedBadge=0,refusedPart=0;
std::map<uint64_t,std::vector<Ped>> lawQuiet; // law switch, who has it on
int lawAware=0;
std::map<unsigned,unsigned> grangerBase; // slot, part
Vehicle displayCar{};unsigned displayLights=0;constexpr unsigned displayDecal=0xca9210u;
Ped aimed{},seated{};
unsigned focusReads=0,nearCarReads=0;
int passengers=3,occupied=-1,orders=0;
void check(bool v,int line){ if(!v) throw std::runtime_error("custody regression at line "+std::to_string(line)); }
// One failed expectation must not hide the scenarios after it: report it, carry on and fail at the end.
unsigned failures=0;
void expectAt(bool ok,const char* file,int line,const char* text){
    if(!ok){++failures;printf("FAILED %s:%d %s\n",file,line,text);fflush(stdout);}
}
#define expect(...) expectAt((__VA_ARGS__),__FILE__,__LINE__,#__VA_ARGS__)
void begin(uint64_t id){current=id;args.clear();++nativeCalls;}
void push(uint64_t cell){args.push_back(cell);}
uint64_t* call(){
    using namespace api;
    std::fill(std::begin(ret),std::end(ret),0);
    if(groupStops && !args.empty() && args[0]>=21 && args[0]<=23){
        if(current==patrol::blockAmbientEvents){blockedStop[args[0]-21]=args[2]!=0;return ret;}
        if(current==0x436EF97A8B1AA64C){ret[0]=groupCuffs[args[0]-21];return ret;}
        if(current==0x707803B098BF90D3){groupCuffs[args[0]-21]=false;return ret;}
        if(current==0x2AD242DA563387A9)return ret;
    }
    // Test 14: the pair's ambient item check and temporary subject claim.
    if(testClips && current==patrol::CustodyClips::itemInteraction){
        expect(args.size()==3 && args[0]==civilian.a && !args[2]);ret[0]=itemActive;return ret;
    }
    if(testClips && current==patrol::CustodyClips::clearSecondary){
        expect(args.size()==2 && args[0]==civilian.a);++secondaryClears;if(!itemSticky)itemActive=false;return ret;
    }
    if(testClips && current==patrol::TrafficStop::claimTraffic && args.at(0)==civilian.a){
        expect(!subjectClaimed);subjectClaimed=true;++subjectClaims;return ret;
    }
    // Hash first: zero-argument natives (PLAYER_PED_ID) also pass through while the subject is claimed.
    if(testClips && subjectClaimed && (current==0xB24B442EEC7E6F09ull || current==patrol::TrafficStop::owned) &&
       args.at(0)==civilian.a){ret[0]=1;return ret;}
    if(testClips && current==patrol::TrafficStop::releaseTraffic && reinterpret_cast<Entity*>(args.at(0))->a==civilian.a){
        expect(subjectClaimed);subjectClaimed=false;++subjectReleases;return ret;
    }
    if(knockoutFlag && current==0x3893EDB145357016ull){ret[0]=5;return ret;}
    if(knockoutFlag && current==0xCB97E35A7D305AF1ull){
        auto point=followerPosition;point.z+=knockoutProne?-.79f:.65f;memcpy(ret,&point,sizeof(point));return ret;
    }
    if(checkingHands && current==0x3893EDB145357016ull){
        ret[0]=args[2]==patrol::style("skel_head")?5:args[2]==patrol::style("skel_l_hand")?6:7;return ret;
    }
    if(checkingHands && current==0xCB97E35A7D305AF1ull){
        auto point=priorityTest && (args[0]==20 || args[0]==21)?actorSpots[args[0]-20]:officerPosition;
        point.z+=args[2]==5 || raised?1.6f:.9f;point.x+=args[2]==5?0.f:args[2]==6?-.35f:.35f;memcpy(ret,&point,sizeof(point));return ret;
    }
    if(testShopBag) switch(current){
        case patrol::ShopBag::isObjectModel:ret[0]=args[0]==expectedShopProp;return ret;
        case patrol::ShopBag::isObject:ret[0]=args[0]==bagFixture.a;return ret;
        case 0x3893EDB145357016ull:
            bagBone=unsigned(args[2]);
            ret[0]=6;return ret;
        case patrol::modelOf:if(args[0]==bagFixture.a){ret[0]=acceptBagModel?expectedShopProp:1;return ret;}break;
        case 0x54F86920946442C7ull:expect(args[0]==bagFixture.a && args[4]==6);bagAttached=true;return ret;
        case 0x6B68FAC1EAB5C3ADull:if(args[0]==bagFixture.a){ret[0]=bagAttached;return ret;}break;
        case 0x4071352C9B321629ull:expect(args[0]==bagFixture.a && bagAttached);bagAttached=false;return ret;
        case patrol::ShopBag::erase:expect(!bagAttached && *reinterpret_cast<Object*>(args[0])==bagFixture);++bagsRemoved;bagAttached=false;return ret;
    }
    if(simulateHandoff && current==0x6C660BB25792A0F9 && (args[0]==unitDriver.a || args[0]==civilian.a)){
        auto at=args[0]==unitDriver.a?pickupOfficerPosition:pickupPrisonerPosition;
        memcpy(ret,&at,sizeof(at));return ret;
    }
    if(simulateHandoff && current==0x14F2E77D95F8EDBA && args[0]==unitDriver.a){
        if(args[2]==civilian.a)++toPrisoner;else if(args[2]==car.a)++toTransport;
        return ret;
    }
    if(simulateHandoff && current==patrol::Escort::approach && args[0]==civilian.a){
        expect(args.size()==7 && args[2]==unitDriver.a && args[4]==20000);
        ++toGuard;return ret;
    }
    if(checkingID) {
        const Ped passenger{22,1};
        auto origin=[&](uint64_t id) {return id==player.a?officerPosition:Vector3{id==passenger.a?1.f:-1.f,1,0,0};};
        switch(current) {
            case 0xD225B15A307E896E:ret[0]=args[0]!=car.a;return ret;
            case patrol::Responders::health:ret[0]=injuredFieldSubject && args[0]==civilian.a?60:100;return ret;
            case 0x5ACC207E04945AEF:if(args[0]==car.a)memcpy(ret,&trafficSpeed,sizeof(trafficSpeed));return ret;
            case patrol::Responders::maxHealth:ret[0]=100;return ret;
            case 0x6C660BB25792A0F9: {auto v=origin(args[0]);memcpy(ret,&v,sizeof(v));return ret;}
            case 0xD3651963B68394E5: {memcpy(ret,args.data()+2,sizeof(Vector3));return ret;}
            case patrol::RecoveryUnit::isVehicle:ret[0]=args[0]==car.a;return ret;
            case 0x4C80A64DFE011982: ret[0]=args[0]==player.a || !insideStop;return ret;
            case 0x8F49AC9944BF22DD: {
                auto seat=static_cast<int>(args[2]); auto ped=!insideStop?Ped{}:seat==-1?civilian:seat==0?passenger:Ped{};
                memcpy(ret,&ped,sizeof(ped));return ret;
            }
            case 0xB7CB1BED799F158E:ret[0]=!portraitCam;return ret;
            case 0xA44F6468DBED263F:{Vector3 front{0,1,0,0};memcpy(ret,&front,sizeof(front));return ret;}
            case 0xD81D29F467466460:memcpy(&portraitLens,&args[1],sizeof(portraitLens));ret[0]=7;return ret;
            case 0x1B6BD1B0CCD7EE98:portraitCam=args[0]!=0;return ret;
            case 0x3AC92C60BBEA0759:ret[0]=portraitCam;return ret;
            case 0x611B6219061182BE:expect(args[0]==7);++reframes;memcpy(&portraitLens,args.data()+1,sizeof(portraitLens));return ret;
            case 0x13D4BE90ACAD1FDA:memcpy(ret,&portraitLens,sizeof(portraitLens));return ret;
            case 0x3893EDB145357016: expect(args[2]==patrol::style("skel_head"));ret[0]=5;return ret;
            case 0xCB97E35A7D305AF1: {auto p=origin(args[0]);p.z=insideStop?.95f:1.62f;if(portraitCam)p.x+=.12f;memcpy(ret,&p,sizeof(p));return ret;}
            case 0x5CE1AA79C886F927: ++portraitRays;return ret;
            case 0x8B7745B99260A055: ret[0]=args[0]==passenger.a;return ret;
        }
    }
    if(paintTest) {
        switch(current) {
            case patrol::getPart: expect(args[2]==patrol::primaryPaintSlot);ret[0]=carPaint;return ret;
            case patrol::removePart: expect(args[2]==carPaint); carPaint=0; return ret;
            case patrol::installPart:
                expect(args.size()==4 && args[3]==0 && carPaint==0);
                if(args[2]!=0xeeee) carPaint=unsigned(args[2]);
                return ret;
        }
    }
    if(lockerTest) {
        switch(current) {
            case patrol::modelOf:if(args[0]==civilian.a)ret[0]=lockerFixture.spawned;return ret;
            case patrol::JasonLocker::acquire:ret[0]=++lockerFixture.issued;expect(ret[0]<512);return ret;
            case patrol::JasonLocker::drop:
                ++lockerFixture.released;lockerFixture.collections[args[0]].clear();return ret;
            case patrol::JasonLocker::copy:
                lockerFixture.collections[args[2]]=args[0]==player.a?lockerFixture.worn:
                    !lockerFixture.rider.empty() && lockerFixture.spawned==patrol::ridersOf(agency::highway)->male?lockerFixture.rider:lockerFixture.officer;
                ret[0]=1;return ret;
            case patrol::JasonLocker::remove:{
                auto& v=lockerFixture.collections[args[0]];
                v.erase(std::remove_if(v.begin(),v.end(),[](const auto& piece){return piece.item==args[1];}),v.end());
                ret[0]=1;return ret;
            }
            case patrol::JasonLocker::insert:{
                // Known pieces only, from either outfit. A new variant replaces the item.
                auto& v=lockerFixture.collections[args[0]];
                for(const auto* look:{&lockerFixture.before,&lockerFixture.officer,&lockerFixture.shop})
                    for(auto item:*look)if(!ret[0] && (item.item|(uint64_t(item.variant)<<32))==args[1] && !lockerFixture.reject &&
                        (!lockerFixture.rejectTag || item.category!=patrol::JasonLocker::nameTag)){
                        v.erase(std::remove_if(v.begin(),v.end(),[&](const auto& piece){return piece.item==item.item;}),v.end());
                        v.push_back(item);ret[0]=1;
                    }
                return ret;
            }
            case patrol::JasonLocker::takeOffPiece:{
                auto& on=lockerFixture.worn;
                on.erase(std::remove_if(on.begin(),on.end(),[](const auto& piece){return piece.item==args[2];}),on.end());
                return ret;
            }
            case patrol::JasonLocker::appearance:ret[0]=args[0];ret[1]=42;return ret;
            case patrol::JasonLocker::loaded:expect(args[1]==42);ret[0]=++lockerFixture.polls>=3;return ret;
            case patrol::JasonLocker::putOn:{
                ++lockerFixture.wearCalls;
                expect(args.size()==5 && args[0]==player.a && args[1]==player.b && args[3]==42 && args[4]==FALSE);
                if(!lockerFixture.mismatch && (!lockerFixture.stuckAfter || lockerFixture.wearCalls<=lockerFixture.stuckAfter)){
                    auto& wornNow=lockerFixture.worn;const auto last=wornNow;wornNow=lockerFixture.collections[args[2]];
                    for(const auto& piece:last)if(lockerFixture.clings && piece.category==patrol::JasonLocker::vestSlot &&
                        std::none_of(wornNow.begin(),wornNow.end(),[&](const auto& on){return on.item==piece.item;}))wornNow.push_back(piece);
                    if(lockerFixture.dropShop)wornNow.erase(std::remove_if(wornNow.begin(),wornNow.end(),[](const auto& piece){
                        return std::any_of(lockerFixture.shop.begin(),lockerFixture.shop.end(),[&](const auto& extra){return extra.item==piece.item;});}),wornNow.end());
                }
                ret[0]=1;
                if(lockerFixture.interrupt)lockerFixture.otherStory=true;
                return ret;
            }
            case patrol::changePed:
                if(args[1]==player.a)expect(storyFlags.visible && storyFlags.collision && !storyFlags.frozen);
                memcpy(&activePlayer,args.data()+1,sizeof(activePlayer)); return ret;
            case patrol::visible: if(args[0]==player.a) storyFlags.visible=args[2]!=0; return ret;
            case patrol::setCollision: if(args[0]==civilian.a){expect(!args[2]);return ret;} expect(args[0]==player.a); storyFlags.collision=args[2]!=0; return ret;
            case patrol::freezePosition: if(args[0]==civilian.a){expect(args[2]);return ret;} expect(args[0]==player.a); storyFlags.frozen=args[2]!=0; return ret;
            case patrol::readVisible: ret[0]=storyFlags.visible; return ret;
            case patrol::collisionOff: ret[0]=!storyFlags.collision;return ret;
            case patrol::frozen: ret[0]=storyFlags.frozen;return ret;
            case 0x9A7C26AEB0891C98:
                if(!lockerFixture.otherStory && unsigned(args[0])==lockerFixture.story)memcpy(ret,&player,sizeof(player));
                return ret;
            case 0x9351E011CE38F58E: memcpy(ret,&player,sizeof(player));return ret;
            case patrol::removePed: ++lockerFixture.removed;return ret;
        }
    }
    if(testingStop) {
        Vector3 vec{};
        switch(current) {
            case patrol::TrafficStop::claimTraffic:
                if(args[0]==22){claimedRider=true;return ret;}
                expect(args[2] && !args[3] && (args[0]==civilian.a || args[0]==car.a));
                (args[0]==civilian.a?claimedDriver:claimedCar)=true;return ret;
            case 0xB24B442EEC7E6F09ull:
            case patrol::TrafficStop::owned:
                if(missionTraffic.valid() && args[0]==missionTraffic.a){ret[0]=1;return ret;}
                ret[0]=args[0]==22?claimedRider:args[0]==civilian.a?claimedDriver:args[0]==car.a && claimedCar;return ret;
            case patrol::TrafficStop::releaseTraffic:{
                if(reinterpret_cast<Ped*>(args.at(0))->a==22){claimedRider=false;return ret;}
                auto& handle=*reinterpret_cast<Entity*>(args[0]);
                bool& retained=handle.a==car.a?claimedCar:claimedDriver;
                expect(retained && (handle.a==car.a || handle.a==civilian.a));
                retained=false;handle={};return ret;
            }
            case patrol::TrafficStop::stopHalt:
                expect(args[0]==car.a);++stopHaltsReleased;return ret;
            case patrol::TrafficStop::cruiseSpeed:
                expect(args[0]==civilian.a);memcpy(&trafficCruise,&args[2],sizeof(float));++driveOverrides;return ret;
            case patrol::PatrolSiren::lights:ret[0]=signalLights;return ret;
            case 0x62CC82FFB7FEBD6A:
                expect(args[0]==civilian.a && args[2]==car.a);
                ++driveOrders; return ret;
            case 0x8F49AC9944BF22DD:
                if(int(args[2])==-1) {auto p=args[0]==car.a?(driverOnStop?civilian:Ped{}):player; memcpy(ret,&p,sizeof(p));}
                else if(passengerOnStop && int(args[2])==1 && args[0]==car.a) {Ped passenger{22,1}; memcpy(ret,&passenger,sizeof(passenger));}
                return ret;
            case 0xD3651963B68394E5:
                memcpy(&vec,args.data()+2,sizeof(vec));
                if(args[0]==officerCar.a)++vehicleOffsets;
                if(args[0]==car.a){vec.x-=padPosition.x;vec.y-=padPosition.y;}
                memcpy(ret,&vec,sizeof(vec));return ret;
            case 0x4F1ED7B7E7660CD7:
                memcpy(&vec,args.data()+2,sizeof(vec)); vec.x+=padPosition.x;vec.y+=padPosition.y; memcpy(ret,&vec,sizeof(vec));return ret;
            case patrol::TrafficStop::roadSide:
                memcpy(reinterpret_cast<void*>(args.at(3)),args.data(),sizeof(vec));
                reinterpret_cast<Vector3*>(args.at(3))->x+=curbEdgeOffset;
                if(roadSideLine>0.f){
                    // World-fixed right edge. Queries from inside the lane snap to the far side;
                    // a driveway mouth between gapFrom and gapTo reports an edge 4 m further out.
                    auto* edge=reinterpret_cast<Vector3*>(args.at(3));
                    memcpy(&vec,args.data(),sizeof(vec));
                    edge->x=vec.x<roadSideSnapBelow?-6.f:roadSideLine+(vec.y>=roadSideGapFrom && vec.y<=roadSideGapTo?4.f:0.f);
                }
                ret[0]=hasCurb;return ret;
            case 0x34DBCCABDC3002B3: // closest node with heading: cross-street nodes inside the junction
                memcpy(&vec,args.data(),sizeof(vec));
                if(junctionTo>junctionFrom && vec.y>=junctionFrom && vec.y<=junctionTo){
                    const float crossing=1.5707963f;
                    memcpy(reinterpret_cast<void*>(args.at(2)),&vec,sizeof(vec));
                    memcpy(reinterpret_cast<void*>(args.at(3)),&crossing,sizeof(crossing));
                    ret[0]=1;return ret;
                }
                break;
            case patrol::TrafficStop::park:
                expect(args[0]==civilian.a && args[2]==car.a && args.size()==10 && args[7]==1 && args[9]);
                ++alignOrders;return ret;
            case patrol::TrafficStop::driveTo:
                expect(args[0]==civilian.a && args[2]==car.a);
                if(args[9]==patrol::FlightDrive::avoidTraffic) ++unitRouteCount;
                else ++parkingOrders;
                return ret;
            case patrol::TrafficStop::standStill: ++holdOrders;return ret;
            case patrol::TrafficStop::handbrake:
                parkingBrake=args[2]!=0;if(parkingBrake)++parkingBrakeApplications;return ret;
            case patrol::TrafficStop::enteringCar: if(tryingToEnter) memcpy(ret,&car,sizeof(car));return ret;
            case 0x4C80A64DFE011982: ret[0]=!(fieldDriving && args[0]==player.a);return ret;
            case 0xE5D157829F6B52FE:
                if(args[0]==player.a) memcpy(ret,&officerCar,sizeof(officerCar));
                else if(driverOnStop && args[0]==civilian.a) memcpy(ret,&car,sizeof(car));
                return ret;
            case patrol::TrafficStop::readLock:ret[0]=trafficDoorLock;return ret;
            case 0xF8A2AA2669087595ull:trafficDoorLock=static_cast<int>(args[2]);return ret;
            case patrol::FlightDrive::indicator:
                if(!args[3])++pursuitIndicatorsOff;
                if(args[2])leftIndicator=args[3]!=0;
                else rightIndicator=args[3]!=0;
                return ret;
            case 0x5ACC207E04945AEF: {
                const float speed=args[0]==car.a?trafficSpeed:0.f;
                memcpy(ret,&speed,sizeof(speed));return ret;
            }
            case patrol::blockAmbientEvents: if(args[0]==civilian.a) reactionBlocked=args[2]!=0;return ret;
            case patrol::modelOf: ret[0]=::fleet::marked[0].model;return ret;
            case patrol::getPart: ret[0]=1;return ret;
        }
    }
    if(priorityTest && current==0x6C660BB25792A0F9 && (args[0]==20 || args[0]==21)) {
        memcpy(ret,&actorSpots[args[0]-20],sizeof(Vector3));return ret;
    }
    switch(current) {
        case 0xAA78625DD2FA8E44ull:ret[0]=ambientScenario;break;
        case 0x7F07AEBCA854B5CFull:
            expect(args.size()==3 && !args[2]);
            clearsAtScenarioQuery=subjectClears;
            ret[0]=inAmbientScenario;break;
        case 0xADDBC5CF0E3FC5ACull:
            expect(args.size()==2 && args[0]==civilian.a && inAmbientScenario && !mission);
            expect(subjectClears==clearsAtScenarioQuery+1);
            ++scenarioExits;break;
        case 0x7D37D33C55ECA06Bull:
        case 0xFF376882F3C34D19ull:
            expect(args.size()==3 && args[0]==civilian.a && !args[2]);
            ret[0]=current==0x7D37D33C55ECA06Bull?inAmbientScenario:leavingAmbientScenario;break;
        case patrol::FootFlight::fleeing:ret[0]=nativeFlight;break;
        case patrol::FlightDrive::missionType:ret[0]=simulatedMission;break;
        case 0xF15B4D68212A50A5:
        case 0x827750982531E41C: ++styleWrites;break;
        case 0x82CE26F7A3647B42: ++driveOverrides;break;
        case 0x91D0AAF83DCF226A:if((priorityTest || testingStop) && args[0]==car.a)memcpy(ret,&testHeading,sizeof(testHeading));break;
        case patrol::FlightDrive::estimatedTopSpeed:{
            ++estimateReads;memcpy(&estimatedCar,args.data(),sizeof(estimatedCar));
            memcpy(ret,&testTopSpeed,sizeof(testTopSpeed));break;
        }
        case 0x460F48B9BFB5A556:{
            ++cruiseCaps;
            float target=0;memcpy(&target,&args[2],sizeof(target));expect(target>0 && target<=testTopSpeed);break;
        }
        case 0x5ACC207E04945AEF:
            if(priorityTest && args[0]==car.a)memcpy(ret,&trafficSpeed,sizeof(trafficSpeed));
            if(testClips && args[0]==player.a)memcpy(ret,&officerStepSpeed,sizeof(officerStepSpeed));
            break;
        case 0xBE5526B5EF621C25ull:ret[0]=roofDown;break;
        case patrol::FlightDrive::driveable:ret[0]=trafficCarDriveable;break;
        case 0x9D5FCC36F5C8DF0E: ++collisionRequests; break;
        case 0x4097FE9742C2CC15: ++roomPins; break;
        case 0x7EB09FAAF802E5F4: ++roomUnpins; break;
        case 0x79CD772A880E4147:
            expect(args.size()==4 && args[3]==0);
            ret[0]=int(args[2])==busyTask?simulatedTaskStatus:7;break;
        case 0x8B7745B99260A055:ret[0]=args[0]==civilian.a;break;
        case patrol::CustodyClips::valid:ret[0]=testClips;break;
        case patrol::CustodyClips::load:expect(testClips);++clipLoads;break;
        case patrol::CustodyClips::drop:expect(clipDrops<clipLoads);++clipDrops;break;
        case patrol::CustodyClips::ready:ret[0]=clipReady;break;
        // Only the officer and subject of a placed pair, renewed one frame at a time.
        case patrol::CustodyClips::apart:
            expect(testClips && args.size()==5 && args[0]==player.a && args[2]==civilian.a && args[4]==1);
            ++noCollisionFrames;break;
        // The authored layout replaces the walk and turn staging.
        case 0x1FBF2ED19E1C9F48ull:case 0xF53C7A8EE2256CF5ull:expect(!testClips || args[0]!=player.a);break;
        case 0xEEACAC53A52DC2BFull:if(testClips && (args[0]==player.a || args[0]==civilian.a))++turnRequests;break;
        case patrol::CustodyClips::setYaw:
            if(testClips){expect(args.size()==3);memcpy(&clipYaw[args[0]==player.a?0:1],args.data()+2,4);}
            break;
        case patrol::CustodyClips::bearing:
            if(testClips){
                float x=0,y=0;memcpy(&x,args.data(),4);memcpy(&y,args.data()+1,4);
                const float h=std::atan2(-x,y);memcpy(ret,&h,4);
            }
            break;
        case patrol::CustodyClips::atPoint:
            if(testClips){
                expect(args.size()==8 && (args[0]==player.a || args[0]==civilian.a) && args[4]==1 && args[5]==1 && !args[6] && !args[7]);
                Vector3 next{};memcpy(&next,args.data()+2,sizeof(next));
                auto& at=args[0]==player.a?officerPosition:followerPosition;
                expect(std::hypot(next.x-at.x,next.y-at.y)<=1.55f);
                at=next;++placements;
            }
            break;
        case patrol::CustodyClips::groundZ:
            if(testClips){
                expect(args.size()==4);
                Vector3 above{};memcpy(&above,args.data(),sizeof(above));
                *reinterpret_cast<float*>(args[2])=above.z-2.5f-.9f;
                reinterpret_cast<float*>(args[3])[2]=1.f;ret[0]=1;
            }
            break;
        case patrol::CustodyClips::play: {
            expect(clipReady && args.size()==3 && args[2] && !(args[2]&15));
            const auto& data=*reinterpret_cast<const patrol::CustodyClips::Params*>(args[2]);
            // Independent of the struct definition. Script payload +0x20 is
            // duration, preceded by the eight-byte object header.
            auto word=[&](size_t offset){
                unsigned v=0;
                memcpy(&v,reinterpret_cast<const unsigned char*>(args[2])+offset,sizeof(v));
                return v;
            };
            const auto hands=patrol::CustodyClips::isHands(data.dict);
            const auto intro=data.clip==patrol::CustodyClips::intro;
            const patrol::CustodyClips::Breakout* escape=nullptr;
            for(const auto& entry:patrol::CustodyClips::breakouts)
                if(!hands && (data.clip==entry.att || data.clip==entry.vic))escape=&entry;
            expect(word(0x28)==(hands?(intro?2667u:0xffffffffu):escape?unsigned(escape->ms):6033u));
            expect(!word(0x10) && word(0x14)==0x3f800000u && word(0x18)==0x3f800000u && !word(0x1c));
            expect(word(0x20)==0x3e000000u && word(0x24)==0x3e000000u && word(0x50)==0xbf800000u);
            for(size_t offset=0x58;offset<=0x74;offset+=4)expect(!word(offset));
            if(hands){
                expect((args[0]==civilian.a || (groupStops && args[0]>=21 && args[0]<=23) ||
                       (testShopBag && (args[0]==20 || args[0]==21))) &&
                       (intro || data.clip==patrol::CustodyClips::idle));
                expect(data.flags==(intro?0u:1u) && data.duration==(intro?2667:-1));
            }else if(escape){
                // Resistance: the officer plays breakout ATT, the subject VIC.
                expect(data.dict==0xf89ec4e3u && !data.flags && (args[0]==player.a || args[0]==civilian.a));
                expect(data.clip==(args[0]==player.a?escape->att:escape->vic));
                ++breakoutStarts;
            }else{
                // stand_arrest_v1_att for the officer, stand_arrest_v1_vic for the subject.
                expect(data.dict==0xf89ec4e3u && !data.flags && (args[0]==player.a || args[0]==civilian.a));
                expect(data.clip==(args[0]==player.a?0x70de28adu:0x9bd7a810u));
            }
            ++clipStarts;break;
        }
        case patrol::CustodyClips::playing:expect(args.size()==5 && args[4]==1);ret[0]=args[0]==player.a || secondRole;break;
        case patrol::CustodyClips::stop:expect(args.size()==5 && args[3]);++clipStops;break;
        case patrol::ArrestRole::read:
            if(args[0]!=player.a){expect(args.size()==3 && (args[2]==43 || args[2]==7));break;} // a suspect's fight settings
            expect(args.size()==3 && args[2]==13);ret[0]=canArrest;break;
        case patrol::ArrestRole::write:
            if(args[0]!=player.a){expect(args.size()==4 && (args[2]==43 || args[2]==7));break;}
            expect(args.size()==4 && args[2]==13);
            canArrest=args[3]!=0;++roleChanges;break;
        case 0x4A74FBEAC42030DAull:ret[0]=subjectHeld && args[0]==civilian.a;break;
        case 0x9DD62CE82F48514Aull:memcpy(ret,otherOfficer?&unitDriver:&player,sizeof(player));break;
        case 0xD464F8E521B3E7B4ull:ret[0]=fakeSteps;break;
        case 0xBA0129776F5F60C5: ret[0]=args[0]==player.a?officerRestrained:arrestPlaying; break;
        case 0x2AD242DA563387A9:
            expect(args[0]==player.a || args[0]==unitDriver.a || args[0]==civilian.a);
            ret[0]=args[0]!=civilian.a && officerArrestPlaying;break;
        case 0xE9500D321E10C3ED: if(args[0]==civilian.a)++subjectClears;break;
        case 0x3893EDB145357016: ++wristChecks;break;
        case 0xE88E5D776CC533E5ull: ++arrestLeadIns;break; // Task 106 must never be started by our retry.
        case 0xE87A8D4E0C465875:
            expect(args.size()==4 && args[0]==player.a && args[1]==player.b &&
                ((args[2]==civilian.a && args[3]==civilian.b) || (groupStops && args[2]==21 && args[3]==1)));
            ++arrests;break;
        case 0xA89B909E4BE89767:
            ret[0]=((officerOutside && args[0]==player.a) || (waitingForShopRoom && args[0]==civilian.a))?0:interior; break;
        case 0xA3B96F8F322C9361: ret[0]=interior; break;
        case 0xDE705969AFAB2E5A: ret[0]=interior; break;
        case 0xAE81DA4D0D6EC694: ret[0]=exteriorSurface; break;
        case 0x805BFB3500369134: ret[0]=storeActorsVisible; break;
        case 0x5CE1AA79C886F927:
            if(wallAhead && args.at(4)==17){ret[0]=88;break;}
            if(leadProbe && args.at(4)==2){++leadRayCount;expect(args.at(5)==car.a);ret[0]=87;break;}
            if(shopGeometry) {memcpy(&shapeFrom,args.data(),sizeof(shapeFrom)); memcpy(&shapeTo,args.data()+2,sizeof(shapeTo)); ret[0]=12;}
            else if(testingStop) {memcpy(stopRay,args.data(),sizeof(stopRay)); ret[0]=13;}
            break;
        case 0xAEF704E212175383: {
            if(args.at(0)==88){
                *reinterpret_cast<uint64_t*>(args.at(1))=1;
                *reinterpret_cast<Vector3*>(args.at(2))={padPosition.x,padPosition.y+13.f,padPosition.z,0};
                *reinterpret_cast<Vector3*>(args.at(3))={0,-1,0,0};ret[0]=2;break;
            }
            if(args.at(0)==87 && leadProbe) {
                if(pendingLeadReads){--pendingLeadReads;ret[0]=1;break;}
                *reinterpret_cast<uint64_t*>(args.at(1))=1;
                *reinterpret_cast<Vehicle*>(args.at(4))=queuedCar;ret[0]=2;break;
            }
            if(args.at(0)==13){
                // A street: level paving wherever the road graph says road, then a 15 cm kerb, a 3 m pavement and
                // raised front yards. Nothing stands in the way.
                const auto read=args;const auto from=stopRay[0];
                *reinterpret_cast<uint64_t*>(read.at(1))=0;
                if(from.z>stopRay[1].z+1.f){
                    auto road=[&](float left){ // the running test's own road
                        const Vector3 at{from.x-left,from.y,from.z,0};
                        args.assign({0,0,0,0});memcpy(args.data(),&at,sizeof(at));current=0x03AC94F6EDA40B54;
                        return (vh::runtime.call()[0]&1)!=0;
                    };
                    const bool paved=from.x<pavedTo;
                    const float height=paved || road(0)?0.f:from.x<pavedTo+3.f || road(3.f)?.15f:.6f;
                    args=read;current=0xAEF704E212175383;
                    *reinterpret_cast<uint64_t*>(args.at(1))=1;
                    *reinterpret_cast<Vector3*>(args.at(2))={from.x,from.y,height,0};
                    *reinterpret_cast<Vector3*>(args.at(3))={0,0,1,0};
                }
                std::fill(std::begin(ret),std::end(ret),0);ret[0]=2;break;
            }
            const bool up=shapeTo.z>shapeFrom.z;
            if(!shopGeometry || (up&&!shopCeiling)) break;
            if(shapeTo.z==shapeFrom.z) {
                if(!shopWalls) break;
                const float dx=shapeTo.x-shapeFrom.x,dy=shapeTo.y-shapeFrom.y;
                const float length=std::hypot(dx,dy);
                *reinterpret_cast<uint64_t*>(args[1])=1;
                *reinterpret_cast<Vector3*>(args[2])={shapeFrom.x+.5f*dx,shapeFrom.y+.5f*dy,shapeFrom.z,0};
                *reinterpret_cast<Vector3*>(args[3])={-dx/length,-dy/length,0,0};
                ret[0]=2; break;
            }
            *reinterpret_cast<uint64_t*>(args[1])=1;
            *reinterpret_cast<Vector3*>(args[2])={shapeFrom.x,shapeFrom.y,up?6.f:0.f,0};
            *reinterpret_cast<Vector3*>(args[3])={0,0,up?-1.f:1.f,0};
            ret[0]=2; break;
        }
        case 0x03AC94F6EDA40B54: {
            Vector3 point{};memcpy(&point,args.data(),sizeof(point));
            if(testingStop){ret[0]=!noRoad && !rejectRoadSurface && (!roadEndsAt || point.y<roadEndsAt) && point.x<(worldRoadEdge>0.f?worldRoadEdge:4.5f);break;}
            ret[0]=!noRoad && !rejectRoadSurface && (!roadEndsAt || point.y<roadEndsAt);break;
        }
        case 0x272487E09EC3EA2A: ret[0]=hasSight && onCamera;break;
        case 0xD2DC5E5303200848: ret[0]=hasSight && (!occludedShopPed.valid() || args[2]!=occludedShopPed.a);break;
        case 0x9A6288581D5D55D0: ++unitRouteCount; break;
        case 0xD3651963B68394E5: {
            Vector3 offset{};memcpy(&offset,&args.at(2),sizeof(offset));
            if(priorityTest && args[0]==car.a){offset.x-=padPosition.x;offset.y-=padPosition.y;}
            if(testClips && (args[0]==civilian.a || args[0]==player.a)){
                // The entity's own frame: x right, y forward, from its heading.
                const bool isOfficer=args[0]==player.a;
                const auto& at=isOfficer?officerPosition:followerPosition;
                const float h=clipYaw[isOfficer?0:1],x=offset.x-at.x,y=offset.y-at.y;
                offset={std::cos(h)*x+std::sin(h)*y,-std::sin(h)*x+std::cos(h)*y,offset.z-at.z,0};
            }
            memcpy(ret,&offset,sizeof(offset));break;
        }
        case 0x4F1ED7B7E7660CD7: if(priorityTest || unitTest || args[0]==car.a || args[0]==player.a) {
            Vector3 sample{}; memcpy(&sample,&args.at(2),sizeof(sample));
            auto base=args[0]==car.a?padPosition:officerPosition;
            if(priorityTest && (args[0]==20 || args[0]==21))base=actorSpots[args[0]-20];
            sample.x+=base.x; sample.y+=base.y; sample.z+=base.z;
            memcpy(ret,&sample,sizeof(sample));
        } break;
        case 0x34DBCCABDC3002B3: if(noRoad) break;
            if(unitTest || pursuitRoad) memcpy(reinterpret_cast<void*>(args.at(2)),args.data(),sizeof(Vector3));
            else *reinterpret_cast<Vector3*>(args.at(2))={7,0,0,0}; ret[0]=1; break;
        case 0xF5C1568E3496F097: ret[0]=priorityTest && shopWeaponAvailable; break;
        case 0x338DA2FB7665FB50: expect(args.at(0)==civilian.a); break;
        case 0xF8453B7B0E991B7B: ++combatOrders; break;
        case 0x62CC82FFB7FEBD6A:
            if(priorityTest){expect(args[0]==civilian.a && args[2]==car.a && args[5]==patrol::FlightDrive::avoidTraffic);++driveOrders;}
            break;
        case 0x10C943219A6BD81F:
            expect(args.size()==12 && args[0]==civilian.a && args[2]==car.a && args[4]==officerCar.a);
            memcpy(&lastMissionArgument,&args[7],sizeof(lastMissionArgument));
            expect(args[6]==8 && estimatedCar==car && args[8]==0x00100014);
            expect(unsigned(args[9])==0xbf800000u && unsigned(args[10])==0xbf800000u && args[11]==1);
            ++driveOrders;break;
        case 0x0EA29A856BABAD72:
            expect(args.size()==12 && args[0]==civilian.a && args[2]==car.a && args[4]==player.a);
            memcpy(&lastMissionArgument,&args[7],sizeof(lastMissionArgument));
            expect(args[6]==8 && estimatedCar==car && args[8]==0x00100014);
            expect(unsigned(args[9])==0xbf800000u && unsigned(args[10])==0xbf800000u && args[11]==1);
            ++driveOrders; break;
        case 0x7736AFC7CCE82124: ret[0]=(down.valid() && args[0]==down.a) || (wounded && args[0]==civilian.a); break;
        case 0x18AFB44582A4E077: ret[0]=deadSubject && args[0]==civilian.a; break;
        case 0x29A34B68232D56CB: case 0x15769D055C723003: throw std::runtime_error("unexpected magazine native");
        case 0xA30CCB4C6C838EE9: case 0x770BD74372134FD0: ret[0]=1; break;
        case 0x85DF36CC23E9EDD3: *reinterpret_cast<uint64_t*>(args.at(2))=120; ret[0]=1; break;
        case 0xCD94608B80152C74: ret[0]=42; break;
        case 0xEE189281A02E1E0F: expect(args.at(2)==42); reserve=int(args.at(3)); break;
        case 0xAA86B93EC62DDFCE: ret[0]=reserve; break;
        case 0x6637598F5199C222:
            ++focusReads;*reinterpret_cast<Ped*>(args.at(1))=aimed; ret[0]=aimed.valid(); break;
        case 0x05DEF27D30079634:
            ++nearCarReads;*reinterpret_cast<uintptr_t*>(args.at(2))=reinterpret_cast<uintptr_t>(nearbyList.data()); break;
        case 0xA03313B33C26950B: ret[0]=args.at(0)==car.a || args.at(0)==queuedCar.a; break;
        case patrol::blockAmbientEvents:
            if(unitTest && args[0]==unitDriver.a)break;
            if(priorityTest && (args.at(0)==21 || args.at(0)==22)) break;
            expect(args.at(0)==civilian.a); reactionBlocked=args.at(2)!=0; break;
        case 0xB92F63573DF1AF55: if(unitTest && args[0]==unitDriver.a)pickupOfficerOutside=false;break;
        case 0x44C88ED01F49E127: throw std::runtime_error("traffic stop warped an occupant");
        case 0x5B6F41FD2C24319E: if(unitTest && args[0]==unitDriver.a)pickupOfficerOutside=true; ++passengerExits; break;
        case 0x69182E8B867EFC85:
            expect(args.at(0)==civilian.a); ++restraintWrites;cuffs=acceptCuffs; break;
        case 0x2A9ABD0520E5074A:
            if(args.at(2)){++flagWrites;expect(args[0]==civilian.a && !args.at(3));}
            break;
        case patrol::applyFactoryPreset:
            if(unitTest && spawnedModel==patrol::TransportKit::model){
                expect(args.size()==3 && args[0]==car.a && (args[2]==0x58cef12eu || args[2]==0x6ee51d6au));
                kitPresets.back()=args[2];
                if(!rejectTransportDecal && (!alternateTransportOnly || args[2]==0x6ee51d6au)){
                    installedLivery=0x8cbae860u;carPaint=0x07446f7bu;
                }
                break;
            }
            expect(args.at(0)==car.a && (args.at(2)==::fleet::marked[0].preset || args.at(2)==::fleet::alternateLowline || args.at(2)==0xb6213fb3u ||
                (unitTest && spawnedModel==0x58fc7079f9a30abaull) || // the helicopter tries each of its factory versions
                (agency::selected==agency::hamlet && args.at(2)==0xf6263ccau)));
            if(unitTest && spawnedModel==patrol::Responders::types[1].model){
                // Eleven factory versions of the helicopter: this one wears the police decal and carries the searchlight.
                const bool police=args[2]==patrol::Responders::airPresets[2];
                installedLivery=police?patrol::Responders::airDecal:0;
                grangerBase[patrol::Responders::airLightSlot]=police?patrol::Responders::airLight:0;
            }
            presetFrame=setupFrames;++presetCount;
            kitPresets={0,0,1,0,0,acceptPreset && !(rejectFirstLowline && args.at(2)==0x25a217e7u)?args.at(2):0x1234u}; break;
        case patrol::possiblePresets:
            if(offerViceDale)kitPresets.back()=0x38332f67u;
            *reinterpret_cast<uintptr_t*>(args.at(2))=reinterpret_cast<uintptr_t>(kitPresets.data()); break;
        case patrol::muteVehicleSirens: expect(args.at(0)==car.a); sirenMuted=args.at(2)!=0; break;
        case patrol::unlockDoor: expect(args.at(0)==car.a && args.at(2)==1); ++locks; break;
        case patrol::immobilizerA: expect(args.at(2)==0); ++keysA; break;
        case patrol::immobilizerB: expect(args.at(2)==0); ++keysB; break;
        case patrol::playerOwned: expect(args.at(2)==1); break;
        case patrol::stolenFlag: expect(args.at(2)==0); break;
        case patrol::itemSlot:
            if(stationFitTest && args[0]==0xbae6a806u){ret[0]=0x8a28644cu;break;}
            if(args[0]==0xfb76ceb1u){ret[0]=0xc22b0bd3u;break;}
            ret[0]=wheelTest?patrol::rimSlot:patrol::primaryPaintSlot; break;
        case patrol::paintRgb: {
            if(args[0]==0x07446f7bu && (factoryPaintTest || stationFitTest)){
                for(unsigned i=0;i<3;++i)*reinterpret_cast<unsigned*>(args[i+1])=232;
                ret[0]=1;break;
            }
            if(args[0]>6 || !args[0]) break;
            const auto target=args[0]==5?std::array<int,3>{232,232,232}:
                args[0]==6?std::array<int,3>{244,211,242}:patrol::paintTargets[args[0]-1];
            for(unsigned i=0;i<3;++i) *reinterpret_cast<unsigned*>(args[i+1])=static_cast<unsigned>(target[i]);
            ret[0]=1; break;
        }
        case patrol::OfficerCalm::switches[0]:case patrol::OfficerCalm::switches[1]:
        case patrol::OfficerCalm::switches[2]:case patrol::OfficerCalm::switches[3]:
        case patrol::OfficerCalm::switches[4]:case patrol::OfficerCalm::switches[5]:case patrol::OfficerCalm::mayArrest: {
            const Ped ped{args.at(0),args.at(1)};auto& quiet=lawQuiet[current];
            quiet.erase(std::remove(quiet.begin(),quiet.end(),ped),quiet.end());
            if((args.at(2)!=0)!=(current==patrol::OfficerCalm::mayArrest))quiet.push_back(ped);
            break;
        }
        case patrol::OfficerCalm::aware: ret[0]=lawAware; break;
        case patrol::OfficerCalm::trespassing: expect(args.at(2)==7); break;
        case patrol::OfficerCalm::suspicion: break;
        case patrol::removePart:
            for(auto& entry:grangerBase)if(entry.second==unsigned(args[2]))entry.second=0;
            if(args[2]==carPaint)carPaint=0;
            break;
        case patrol::installPart:
            if(unitTest && spawnedModel==patrol::TransportKit::model){
                expect(args[0]==car.a && (args[2]==0xec172ba9u || args[2]==0x8cbae860u));
                if(args[2]==0xec172ba9u){expect(args.size()==3);carPaint=0x07446f7bu;}
                else if(!rejectTransportDecal)installedLivery=unsigned(args[2]);
                break;
            }
            if(stationFitTest && args[2]==0xec172ba9u){
                // The station fit swaps paint before anyone is seated, as backup units do.
                expect(args.size()==3 && occupied==-2);
                ++paintInstalls;if(!rejectWhite){carPaint=0x07446f7bu;installedSpecular=0xbe2ab100u;}break;
            }
            if(stationFitTest && args[2]==0xe98f6ca0u){stationSirenFit=unsigned(args[2]);break;}
            if(stationFitTest && args[2]==0xbae6a806u){stationScannerFit=unsigned(args[2]);break;}
            if(args[2]==0xec172ba9u && factoryPaintTest){
                expect(args.size()==3);
                expect(seated==player && occupied==-1);
                ++paintInstalls;if(!rejectWhite)carPaint=0x07446f7bu;break;
            }
            if(args[2]>0 && args[2]<=6){
                ++paintInstalls;
                if(args[2]!=1 || !rejectWhite)carPaint=unsigned(args[2]);
                break;
            }
            expect(args.at(0)==car.a && args.at(1)==car.b);
            if(args.at(2)==::fleet::marked[0].livery || (args.at(2)==0x3d690294u && acceptMontagneDecal) ||
               (stationFitTest && args.at(2)==::fleet::stationMontagneDecal))installedLivery=unsigned(args[2]);
            if(args[2]==0x7e6c0562u && acceptLightMod)installedLightMod=unsigned(args[2]);
            if(agency::selected>agency::hamlet){
                // The other departments' cars: any part of theirs is accepted in its own slot.
                if(const auto* at=paintedBy(unsigned(args[2]))){if(!rejectWhite){carPaint=at->layer;installedSpecular=at->specular;}break;}
                for(const auto* unit: ::fleet::units()){
                    for(const auto& [slot,part]:unit->base)if(part==unsigned(args[2]) && part!=refusedPart)grangerBase[slot]=part;
                    for(const auto decal: ::fleet::liveries(*unit))if(args[2]==decal)installedLivery=decal;
                    if(args[2]==unit->lights && args[2]!=refusedPart)installedLightMod=unit->lights;
                    if(args[2]==unit->rim)installedRim=unit->rim;
                    if(args[2]==unit->bar)installedRoof=unit->bar;
                    if(args[2]==displayDecal)grangerBase[patrol::liverySlot]=displayDecal;
                }
                break;
            }
            if(agency::selected==agency::hamlet){
                if(args[2]==patrol::Responders::stationRadio)grangerBase[patrol::Responders::radioSlot]=patrol::Responders::stationRadio;
                if(args[2]==0x216u)grangerBase[0x216993eau]=0x216u; // the interior it came with
                for(const auto& unit: ::fleet::hamlet)for(const auto& [slot,part]:unit.base)if(part==unsigned(args[2]) && part!=refusedPart)grangerBase[slot]=part;
                if(args[2]==0xdec09781u || args[2]==0xb9bb6f73u)installedLivery=unsigned(args[2]);
                if(args[2]==0xeceabcd5u)installedLightMod=unsigned(args[2]);
                if(args[2]==0x9f2e474bu)installedRim=unsigned(args[2]);
                if(args[2]==0xf0e3409fu)installedBadge=unsigned(args[2]);
            }
            if(args[2]==::fleet::roofBar && acceptRoof) installedRoof=unsigned(args[2]);
            if(args[2]==0x82a28e34 || args[2]==0xad78e3e0 || (wheelTest && args[2]==0xabb1e036)) installedRim=unsigned(args[2]);
            break;
        case patrol::PriorityScene::alarmActive:break;
        case patrol::getPart:
            if(args.at(2)==patrol::PriorityScene::alarmSlot)break;
            if(displayCar.valid() && args[0]==displayCar.a){ret[0]=args[2]==0x2964c66au?displayLights:args[2]==patrol::liverySlot?displayDecal:0u;break;}
            if(args.at(2)==patrol::primaryPaintSlot){ret[0]=carPaint;break;}
            if(args.at(2)==0x2964c66au){ret[0]=installedLightMod;break;}
            if(const auto entry=grangerBase.find(unsigned(args.at(2)));entry!=grangerBase.end() && args.at(2)!=patrol::rimSlot){ret[0]=entry->second;break;}
            if(args.at(2)==0x3f7f3587u){ret[0]=installedBadge;break;}
            if(stationFitTest && args.at(2)==0x6bb95519u){ret[0]=stationSirenFit;break;}
            if(stationFitTest && args.at(2)==0x8a28644cu){ret[0]=stationScannerFit;break;}
            if(stationFitTest && args.at(2)==0xace68306u){ret[0]=installedSpecular;break;}
            if(args.at(2)==0xee6777a4u){ret[0]=lowlinePartA;break;}
            if(args.at(2)==0x07be9004u){ret[0]=lowlinePartB;break;}
            if(agency::selected!=agency::keyLento && args.at(2)!=patrol::rimSlot && args.at(2)!=patrol::liverySlot && args.at(2)!=patrol::roofSlot)break; // nothing fitted there
            ret[0]=args.at(2)==patrol::rimSlot?installedRim:args.at(2)==patrol::liverySlot?installedLivery:installedRoof; break;
        case 0x73B58F071DF56F62:
            expect(*reinterpret_cast<Vehicle*>(args.at(0))==car); ++removedCars; break;
        case 0x1D4867B52FB3052E: ret[0]=wantedLimit; break;
        case 0x11DC91E6D75B42D3: wantedLimit=int(args[0]); break;
        case patrol::DutyWanted::clear: expect(args.at(0)==activePlayer.a && args.at(1)==activePlayer.b); stars=0; ++clears; break;
        case patrol::DutyWanted::level: expect(args.at(0)==activePlayer.a && args.at(1)==activePlayer.b); ret[0]=stars; break;
        case patrol::DutyWanted::policeIgnore: {
            const Ped ped{args.at(0),args.at(1)};
            ++ignoreCalls;copsIgnore.erase(std::remove(copsIgnore.begin(),copsIgnore.end(),ped),copsIgnore.end());
            if(args.at(2))copsIgnore.push_back(ped);
            break;
        }
        case patrol::DutyWanted::disabled:
        case patrol::DutyWanted::ignoreActions: {
            Ped ped{args.at(0),args.at(1)};
            auto it=std::find(immune.begin(),immune.end(),ped);
            if(current==patrol::DutyWanted::disabled) ret[0]=it!=immune.end();
            else if(args.at(2)) { if(it==immune.end()) immune.push_back(ped); }
            else if(it!=immune.end()) immune.erase(it);
            break;
        }
        case 0x6471F11FF69D8A77: memcpy(ret,&activePlayer,sizeof(activePlayer)); break;
        case 0x6C660BB25792A0F9: if(args[0]==player.a) memcpy(ret,&officerPosition,sizeof(officerPosition));
            if(args[0]==civilian.a) memcpy(ret,&followerPosition,sizeof(followerPosition));
            if(args[0]==car.a) memcpy(ret,&padPosition,sizeof(padPosition));
            if(args[0]==queuedCar.a) memcpy(ret,&queuedAt,sizeof(queuedAt));
            if(testClips && args[0]==unitDriver.a) memcpy(ret,&bystanderAt,sizeof(bystanderAt));
            break;
        case 0xAD4630A3414E9FF6: ret[0]=streetLoaded; break;
        case 0x23CEEE22A1E33D17: ret[0]=!streetLoaded; break;
        case patrol::RecoveryUnit::bounds: {
            float* lo=reinterpret_cast<float*>(args[1]);float* hi=reinterpret_cast<float*>(args[2]);
            lo[0]=-1;lo[1]=-2.4f;lo[2]=-.5f;hi[0]=1;hi[1]=2.6f;hi[2]=1.4f;break;
        }
        case patrol::Responders::occupiedAt: {  // same native as CustodyClips::occupied
            Vector3 probe{};memcpy(&probe,args.data(),sizeof(probe));
            if(testClips){
                // Position, range, flags, the ignored entity (two cells), flag.
                expect(args.size()==11 && (args[8]==player.a || args[8]==civilian.a));
                float range=0;memcpy(&range,&args[2],4);
                auto within=[&](Vector3 at,float reach){return std::hypot(probe.x-at.x,probe.y-at.y)<range+reach;};
                const bool vehicles=args[4]!=0,people=args[5]!=0;
                const auto& partner=args[8]==player.a?followerPosition:officerPosition;
                ret[0]=(vehicles && carParked && within(carAt,.5f)) ||
                       (people && ((bystanderStanding && within(bystanderAt,.3f)) || within(partner,.3f)));
                break;
            }
            if(marketBaysOccupied && probe.x<-2010.f && probe.y<-5353.f){ret[0]=1;break;}
            // Only the low byte of the returned bool is defined.
            ret[0]=0x123400u | static_cast<unsigned>(padOccupied || (padBlocker.z>0 && patrol::distance(probe,padBlocker)<1.2f));break;
        }
        case 0xC9BAE7E4AD0BA2FC: ++closestVehicleReads; if(padOccupied) memcpy(ret,&car,sizeof(car)); break;
        case 0x09692FFDAAB262AC:
            blipStyle=static_cast<unsigned>(args[0]); memcpy(&blipPosition,args.data()+1,sizeof(blipPosition));
            blipExists=true; blipLog+='A'; ret[0]=12; break;
        case 0xBF7F4C4E327D05E8: ret[0]=blipExists; break;
        case 0xF812ADA38B08B2CD: if(blipExists && args[0]==12 && args[2]) blipSprite=unsigned(args[1]); blipLog+='S'; break;
        case 0xB8122E322D15FD34:
            expect(blipExists && args.size()==3 && args[0]==12 && args[1]==1); blipTint=unsigned(args[2]); blipLog+='C'; ret[0]=1; break;
        case 0x84D05DA82C78BBE9:
            expect(blipExists && args.size()==2 && args[0]==12); memcpy(&blipSize,&args[1],sizeof(blipSize)); blipLog+='Z'; ret[0]=1; break;
        case 0x9DB903CF05D701C5: ++modelRequests; break;
        case 0x622A2E49ED7C4747: ret[0]=modelLoaded && (!unitTest || args[0]!=0x0e08d3b4e1d1bd35ull || crewLoaded); break;
        case patrol::modelOf:
            if(args[0]==car.a || (displayCar.valid() && args[0]==displayCar.a))ret[0]=spawnedModel;
            if(unitTest)ret[0]=args[0]==car.a?spawnedModel:args[0]==unitDriver.a?pickupGuard:0;
            break;
        case 0xD742B065B5269106: ++modelReleases; break;
        case 0xB8555AB50D3C3625: blipExists=false; break;
        case 0x75BE663549E37178: if(noWalkablePoint) break;
            if(priorityTest && interior) memcpy(reinterpret_cast<void*>(args[3]),args.data(),sizeof(Vector3));
            else *reinterpret_cast<Vector3*>(args[3])={4,0,0,0};
            ret[0]=1; break;
        case 0x292E82253C0F6216: ret[0]=1; break;
        case 0x37B27ED0E86B4B03: ++shown; break;
        case 0x341ECCCD9DD4E67F:ret[0]=args[0]==civilian.a;break;
        case 0xB24B442EEC7E6F09: ret[0]=mission; break;
        case 0xD1F0E9882BD42914: ret[0]=args[0] && (args[0]!=20 || alive); break;
        case 0x8173B594DC070A03:
            if(verifyLookup){
                ++rosterReads;
                *reinterpret_cast<uintptr_t*>(args.at(2))=reinterpret_cast<uintptr_t>(custodyRoster.data());
            }
            else if(testClips)*reinterpret_cast<uintptr_t*>(args.at(2))=reinterpret_cast<uintptr_t>(custodyRoster.data());
            break;
        case 0xE2DA35F466854298:
            if(verifyLookup)expect(args.size()==5 && !args[2] && !args[3] && args[4]==1);
            ret[0]=runnerInCar;break;
        case 0x58807E9B3CC54789: {
            ++ambientPedQueries;
            if(verifyLookup){
                expect(args.size()==10 && args[3] && !args[6] && !args[7] && !args[9]);
                if(args[4]){expect(!args[8]);break;}
                expect(args[8] && !std::memcmp(&officerPosition,args.data(),sizeof(Vector3)));
                ++centeredQueries;
            }
            *reinterpret_cast<Ped*>(args[5])=centerGivesPlayer?player:civilian;
            ret[0]=1;break;
        }
        case 0xD225B15A307E896E: case 0x566D8862467FF9E2: ret[0]=1; break;
        case 0x4C80A64DFE011982: ret[0]=!(runnerFootGap && args[0]==civilian.a) && !(shopOfficerInCar && args[0]==player.a) &&
            !((wounded || attached || (occupied>=-1 && seated==civilian)) && args[0]==civilian.a); break;
        case patrol::Surrender::keep:
            if(args[0]==civilian.a)keepingCivilian=args.at(2)!=0;
            break;
        case 0x876C37CB56703502ull:
            expect(args.size()==3);
            if(args[2]==60000)++handRenewals;
            else if(args[2]!=4000){expect(args[2]==0);++extensions;}
            break;
        case 0x865806EF0D154CE6:
            expect(args.size()==7);
            if(awaitingRunnerPose){
                expect(args[0]==civilian.a && args[2]==10000 && args[3]==player.a && !args[6] && keepingCivilian);
                awaitingRunnerPose=false;++runnerTimedOrders;
            }
            if(args[3]==player.a){
                expect((int(args[2])==10000 || int(args[2])==-1) && int(args[5])==-1 && args[6]<=1);
            }
            ++orders; ++standOrders; break;
        case 0x9202831602BAE8A5:
            expect(args.size()==6 && args[4]==18 && args[5]==0);++orders; ++flightOrders; break;
        case 0x436EF97A8B1AA64C: ret[0]=cuffs && (!priorityTest || args[0]==civilian.a); break;
        case 0xB91E61D3008BA4FCull:case 0x7B5833A6470AD5C0ull:
        case 0x0CA3380A0F4B08A6ull:case 0x7E308D8712FF28D0ull:
            throw std::runtime_error("FR attempted to control native pickup");
        case patrol::Escort::attachedAny:ret[0]=foreignAttach || attached;break;
        case patrol::Escort::lying:ret[0]=proneFixture && args[0]==civilian.a;break;
        case patrol::Escort::gettingUp:ret[0]=risingFixture && args[0]==civilian.a;break;
        case patrol::Escort::knockedOut:ret[0]=knockoutFlag && args[0]==civilian.a;break;
        case patrol::Escort::carrier:
            if(args.at(0)==civilian.a)memcpy(ret,&otherCarrier,sizeof(otherCarrier));
            break;
        case patrol::Escort::clearNow:
            if(!args.at(3)){
                expect(args.size()==4 && args[0]==civilian.a && !args[2] && !wounded && !cuffs &&
                       !attached && !subjectHeld && (nativeFlight || busyTask==55 || ambientScenario==0x151ccb19u));
                ++runnerClears;awaitingRunnerPose=true;nativeFlight=false;break;
            }
            throw std::runtime_error("FR cleared a native injured pickup");
        case 0xA7E3A4AAB81B1688ull:ret[0]=collapsedOnFoot && args[0]==civilian.a;break;
        case 0xB0D3D66927F932D5ull:
            expect(args.size()==2 && args[0]==player.a);
            memcpy(ret,&carrierTarget,sizeof(carrierTarget));break;
        case patrol::Escort::carryState:ret[0]=liftState;break;
        case patrol::Escort::follow:
            expect(args.size()==14 && args[9]==(args[2]==player.a) && args[10]==1 && !args[11] && !args[12] && !args[13]);
            expect(args.size()==14 && args[0]==civilian.a && args[2]!=civilian.a);
            ++escortOrders;escortLeader={args[2],args[3]};break;
        case 0x54F86920946442C7:case 0x4071352C9B321629:
            if(args.at(0)==civilian.a)throw std::runtime_error("FR changed a civilian attachment");
            attached=current==0x54F86920946442C7;break;
        case 0x6B68FAC1EAB5C3AD: ret[0]=attached; break;
        case 0xE5D157829F6B52FE: if(!(wounded || collapsedOnFoot || knockoutProne) || args[0]!=civilian.a) memcpy(ret,&officerCar,sizeof(officerCar)); break;
        case 0xEA19D1F9563AA0E3: ret[0]=passengers; break;
        case 0x4F356FBD18C5D992: expect(args.at(0)==civilian.a && args.at(2)>0); ++passengerHolds; break;
        case 0x355B131B1FAD3E4E: ret[0]=args[0]!=fullCar.a && !seatTransition && int(args[2])!=occupied; break;
        case 0x61E3F9C208A4F29D: ++seatWrites; if(!ignoreSeatWrite) {occupied=int(args[4]); memcpy(&seated,args.data(),sizeof(seated)); if(args[0]==civilian.a)seatExiting=false;} break;
        case patrol::pedExitingTransport:
            expect(args.size()==4); // ped, transport
            ret[0]=0x5A00u | unsigned(seatExiting && args[0]==civilian.a && args[2]==car.a);break; // only the low byte is the result
        case 0x8F49AC9944BF22DD: if(unitTest && int(args[2])==-1 && unitRouteCount) {if(!pickupOfficerOutside)memcpy(ret,&unitDriver,sizeof(unitDriver));}
            else if(officerDriving && int(args[2])==-1) memcpy(ret,&player,sizeof(player));
            else if(int(args[2])==occupied) memcpy(ret,&seated,sizeof(seated)); break;
        case 0x066C9A3A33F10EBF: if(intakeAccepts) {alive=false; booked=true;} break;
    }
    return ret;
}
}
// A traffic stop reads a hole of over 1.5 s between two updates as the pause menu and leaves it out of its clock. The
// game ticks all the time: so do these, with the world standing as it is, up to `to`.
void tickTo(patrol::TrafficStop& stop,ULONGLONG to){
    auto last=[&]{return stop.lastReal?stop.lastReal:stop.requestedAt;};
    const auto update=[&](ULONGLONG at){
        const auto lost=[]{return std::count_if(patrol::fleetSamples.begin(),patrol::fleetSamples.end(),[](const auto& line){return std::string(line).find("no new point")!=std::string::npos;});};
        const auto lostSoFar=lost();const int ordersSoFar=driveOrders;
        stop.update(player,true,4,at);
        expect(lost()<=lostSoFar || stop.hasShoulder || driveOrders>ordersSoFar); // a lost place never stays the driver's goal
    };
    while(stop.driver.valid() && !stop.pursuit && to>last()+1500)update(last()+250);
    update(to);
}
// The way in as a driver takes it since R13 and R19: half a second of signalling in the lane, on in the lane to where the
// chosen line leaves it, and from there PARK. Returns the time of that one park order.
ULONGLONG steerIn(patrol::TrafficStop& stop,float speed=5.f){
    const auto from=(std::max)(stop.requestedAt,stop.lastReal);
    tickTo(stop,from+750);
    padPosition.y=(std::max)(padPosition.y,stop.curb.y-(std::max)(12.f,stop.plannedRun));trafficSpeed=speed;
    tickTo(stop,from+1000);
    const auto before=alignOrders;
    if(!stop.parking)tickTo(stop,from+1250);
    expect(stop.hasShoulder && stop.finalApproach && stop.parking && !stop.haltIssued && alignOrders<=before+1);
    return from+1250;
}
#include "responders.inc"
#include "medical-scene.inc"
#include "staged-siren.inc"
#include "siren-box.inc"
#include "world-interaction.inc"
#include "focus-actions.inc"
#include "cuff-prop.inc"
#include "gas-service.inc"
#include "map-markers.inc"
int main(){
    using namespace patrol;
    vh::runtime.wait=[](DWORD){};
    vh::runtime.begin=begin; vh::runtime.push=push; vh::runtime.call=call;
    vh::runtime.exists=[](uint64_t)->BOOL{return TRUE;};
    evidenceDesk.forced=99; // searches in the older checks never find anything illegal
    try {
        cuffProbe::run();
        {
            const auto original=vh::runtime.call;
            static uint64_t response[2]{0xDEADFE00ull,0};
            vh::runtime.call=[]()->uint64_t*{return response;};
            auto verifyNativeResult=[](bool expected){
                expect(exists(civilian)==expected);
                expect((IS_ENTITY_A_PED(civilian)!=FALSE)==expected);
                expect((IS_PED_HUMAN(civilian)!=FALSE)==expected);
                expect((IS_VEHICLE_SEAT_FREE(car,-1)!=FALSE)==expected);
                expect((GET_CLOSEST_VEHICLE_NODE_WITH_HEADING({},0,0,1,3.f,FALSE)!=FALSE)==expected);
                expect((DOES_BLIP_EXIST(1)!=FALSE)==expected);
                expect(vehicleAtPoint({},3.5f)==expected);
            };
            verifyNativeResult(false); response[0]|=1; verifyNativeResult(true);
            vh::runtime.call=original;
            puts("Native checks ignored stale upper bytes for missing and valid targets, roads and seats.");
        }
        {
            const auto oldOfficer=officerPosition,oldSubject=followerPosition;
            const auto oldCar=officerCar;
            verifyLookup=true; officerPosition={2,3,4,0}; officerCar={};
            for(float gap:{.51f,.52f,.74f,1.55f,2.55f,3.60f,4.69f,5.80f,6.91f}){
                followerPosition={2+gap,3,4,0};
                expect(nearby(player,7.f,TargetUse::Freeze,true)==civilian);
            }
            expect(centeredQueries==9 && rosterReads==0);
            followerPosition.x=9.98f;
            expect(!nearby(player,7.f,TargetUse::Freeze,true).valid());
            followerPosition.x=3;
            centerGivesPlayer=true;
            custodyRoster={0,0,2,0,0,player.a,player.b,civilian.a,civilian.b};
            const auto before=rosterReads;
            expect(!nearby(player,3.5f).valid() && rosterReads==before);
            expect(nearby(player,2.5f,TargetUse::Cuff,true)==civilian && rosterReads==before+1);
            mission=true;
            expect(!nearby(player,2.5f,TargetUse::Cuff,true).valid());
            mission=false;centerGivesPlayer=false;
            foreignAttach=true;
            expect(nearby(player,3.5f)==civilian);
            expect(!nearby(player,7.f,TargetUse::Freeze,true).valid());
            aimed=civilian;
            expect(!(contextFor(player).mask&FreezePrompt));
            custody(Action::Freeze,player,civilian,true);
            custody(Action::Freeze,player);
            expect(stage==Custody::None && !keepingCivilian);
            aimed={};foreignAttach=false;
            runnerFootGap=true;nativeFlight=true;
            expect(nearby(player,7.f,TargetUse::Freeze,true)==civilian);
            runnerInCar=true;expect(!canStandForArrest(civilian));
            runnerInCar=false;nativeFlight=false;
            expect(canStandForArrest(civilian) && nearby(player,7.f,TargetUse::Freeze,true)==civilian);
            runnerFootGap=false;verifyLookup=false;
            officerCar=oldCar;officerPosition=oldOfficer;followerPosition=oldSubject;
            puts("Test 27 verified centered native flags, range, player and mission exclusions, roster and fleeing guard.");
        }
        wchar_t reference[MAX_PATH]{};
        if(const auto length=GetEnvironmentVariableW(L"FLORINIDA_TEST15_ALARM",reference,MAX_PATH)){
            expect(length<MAX_PATH && BusinessAlarm::load(reference) && BusinessAlarm::recording.size()==108000);
            const auto loop=BusinessAlarm::loopBuffer();
            expect(loop.AudioBytes==216000 && !loop.LoopBegin && !loop.PlayBegin && loop.PlayLength==108000 &&
                   loop.LoopLength==108000 && loop.LoopCount==XAUDIO2_LOOP_INFINITE);
            expect(std::any_of(BusinessAlarm::recording.begin(),BusinessAlarm::recording.end(),[](short value){return std::abs(int(value))>500;}));
            if(GetEnvironmentVariableW(L"FR_TEST_MUTED_AUDIO",nullptr,0)){
                BusinessAlarm audio;
                if(!audio.play({0,0}))printf("Alarm initialization failed %08lX\n",audio.result);
                expect(SUCCEEDED(audio.result));
                Sleep(2700); // No game updates for longer than an entire clip.
                const auto played=audio.played();
                printf("Muted alarm played %llu samples without a game tick.\n",played);
                expect(played>108000 && audio.play({0,0}) && audio.played()>=played);
                audio.stop();expect(!audio.played());
            }
            BusinessAlarm::recording.clear();
            puts("Local business alarm WAV loaded and validated with full-length XAudio2 loop.");
        }
        const auto rightGain=BusinessAlarm::mix(10.f,1.f,70),leftGain=BusinessAlarm::mix(10.f,-1.f,70);
        expect(rightGain.right>rightGain.left && leftGain.left==rightGain.right && leftGain.right==rightGain.left);
        expect(BusinessAlarm::mix(60.f,1.f,70).right<rightGain.right && !BusinessAlarm::mix(90.f,1.f,70).right);
        expect(!BusinessAlarm::mix(1.f,0.f,0).left);
        exerciseStagedSiren();
        exerciseSirenBox();
        exerciseGasService();
        exerciseMapMarkers();
        exerciseWorldInteraction();exerciseFocusActions();
        paintTest=true;
        expect(fitPrimaryPaintItem(car,2) && carPaint==2);
        expect(!fitPrimaryPaintItem(car,0xeeee) && carPaint==2);
        paintTest=false;
        {
            lockerTest=true; auto spawn=vh::runtime.spawnPed;
            vh::runtime.spawnPed=[](uint64_t model,Vector3,float,Ped* result)->BOOL{
                lockerFixture.spawned=model;*result=civilian;return TRUE;
            };
            expect(wear(player,123)==L"Police model equipped.");
            expect(!strcmp(lockerRig(activePlayer),"locker officer"));
            expect(storyPed==player && activePlayer==civilian && !storyFlags.visible && !storyFlags.collision && storyFlags.frozen);
            stage=Custody::Cuffed; // switching back would free the prisoner
            expect(wear(civilian,0)==L"Finish the stop or arrest before restoring your character." && activePlayer==civilian && uniformPed.valid());
            stage=Custody::Fled;waitingPrisoners.push_back({}); // a second suspect ran, the first prisoner still waits
            expect(wear(civilian,0)==L"Finish the stop or arrest before restoring your character." && activePlayer==civilian);
            waitingPrisoners.clear();
            expect(wear(civilian,0)==L"Story character restored.");
            stage=Custody::None;
            expect(activePlayer==player && !parkedStory && storyFlags.visible && storyFlags.collision && !storyFlags.frozen);
            #include "jason-locker.inc"
            vh::runtime.spawnPed=spawn;lockerTest=false;
        }
        {
            // Test 13. One dispatcher reply per successful service request.
            const auto savedDesired=desired;const auto savedShift=shift;
            sync(true,nullptr,{});serviceDispatches.clear();
            const std::wstring successes[]{L"Patrol backup dispatched. Follow the unit marker.",
                L"Air support dispatched. Follow the unit marker.",L"EMS dispatched. Follow the unit marker.",
                L"Fire crew dispatched. Follow the unit marker."};
            static_assert(std::size(Responders::types)==4);
            for(size_t i=0;i<std::size(Responders::types);++i){
                expect(successes[i].rfind(Responders::types[i].name,0)==0);
                for(size_t j=0;j<std::size(successes);++j)
                    expect(serviceDispatched(Responders::types[i].action,successes[j])==(i==j));
                noteServiceDispatch(Responders::types[i].action,shift,successes[i]);
            }
            // All three Arrow Gas EMS staging variants are successes too.
            for(auto staged:{L"EMS dispatched. Ambulance approaching Arrow Gas on Route 1.",
                    L"EMS dispatched. Route 1 approach unavailable. Ambulance parked near Arrow Gas. Crew unloading.",
                    L"EMS dispatched. Route 1 approach unavailable. Ambulance parked near Arrow Gas. Paramedic approaching on foot."})
                noteServiceDispatch(Action::RequestEMS,shift,staged);
            // Refusals, queue notices, duplicates, later updates and stale shifts stay silent.
            for(auto refusal:{L"No clear air approach at this location.",L"Additional unit queued for dispatch.",
                    L"This request is already pending.",L"EMS departed with both paramedics aboard.",
                    L"EMS could not park safely near the forecourt. Request EMS again.",
                    L"Fire crew vehicle could not be created.",L"Patrol backup response interfaces unavailable on this build.",
                    L"Go on duty to request a unit.",L"Responding units stood down."})
                for(const auto& type:Responders::types)noteServiceDispatch(type.action,shift,refusal);
            noteServiceDispatch(Action::DismissResponders,shift,L"Responding units stood down.");
            noteServiceDispatch(Action::RequestGround,shift+1,successes[0]);
            // Prisoner transport: only PickupUnit::request's success, never a refusal,
            // duplicate, cancellation, progress notice or another service's success.
            const std::wstring pickupConfirmation=L"Transport dispatched. Stay with the prisoner for handoff.";
            for(const auto& type:Responders::types)expect(!serviceDispatched(type.action,pickupConfirmation));
            for(const auto& other:successes)expect(!serviceDispatched(Action::Pickup,other));
            for(auto refusal:{L"Transport already assigned. Meet the car at the curb.",L"Transport is taking a prisoner to intake.",
                    L"Transport dispatch cancelled.",L"Transport vehicle unavailable. Retry pickup.",
                    L"No clear approach for a transport unit. Try the next curb.",L"Booking subject changed. Select the prisoner again.",
                    L"Transport assigned",L"One in custody."})
                noteServiceDispatch(Action::Pickup,shift,refusal);
            noteServiceDispatch(Action::Pickup,shift+1,pickupConfirmation);
            noteServiceDispatch(Action::Pickup,shift,pickupConfirmation);
            for(auto expected:{Action::RequestGround,Action::RequestAir,Action::RequestEMS,Action::RequestFire,
                    Action::RequestEMS,Action::RequestEMS,Action::RequestEMS,Action::Pickup})
                expect(takeServiceDispatch()==expected);
            expect(!takeServiceDispatch());
            // Going off duty drops a pending reply. Nothing queues while off duty.
            noteServiceDispatch(Action::RequestFire,shift,successes[3]);
            sync(false,nullptr,{});
            expect(!takeServiceDispatch());
            noteServiceDispatch(Action::RequestFire,shift,successes[3]);
            expect(!takeServiceDispatch());
            desired=savedDesired;shift=savedShift;
            puts("Service replies queued once for backup, air, fire, transport and all EMS variants, never for refusals, stale shifts or off duty.");
        }
        {
            wchar_t dir[MAX_PATH]{},ini[MAX_PATH]{};
            expect(GetTempPathW(MAX_PATH,dir) && GetTempFileNameW(dir,L"ffr",0,ini));
            auto previous=path; path=ini;
            wheelTest=true; installedRim=0xad78e3e0;
            auto fitted=cycleWheels(car,::fleet::montagne);
            expect(fitted.find(L"Wheels saved")!=std::wstring::npos && observedFleetRim(::fleet::montagne)==0xabb1e036);
            expect(!observedFleetRim(::fleet::marked[0]));
            path=previous; DeleteFileW(ini); wheelTest=false; installedRim=0;
        }
        {
            checkingID=true; sync(true,nullptr,{});
            Ped passenger{22,1}; suspect=civilian; aimed=passenger;
            const auto nearbyID=resolveField(player,shift,{});
            expect(nearbyID.action==Action::AskID && nearbyID.ped==passenger && !nearbyID.car.valid());
            aimed=car;const auto mark=resolveField(player,shift,car);
            expect(mark.action==Action::MarkTowVehicle && mark.car==car && mark.native);
            insideStop=true;expect(!resolveField(player,shift,car).native);insideStop=false;
            aimed=civilian;injuredFieldSubject=true;
            expect(resolveField(player,shift,{}).action==Action::RequestEMS);
            {
                CasualtyGuard guard;
                Vehicle found=car;
                const auto reads=nearCarReads,queries=focusReads;
                for(unsigned step=0;step<6;++step){
                    aimed=(step%2==0)?civilian:Ped{};
                    std::optional<Entity> focus;
                    auto hint=guard.sample(player,shift,found,false,1000+step*180,&focus);
                    expect(focus && *focus==aimed);
                    contextFor(player,focus);
                    if(aimed.valid())expect(hint.action==Action::RequestEMS && hint.ped==civilian);
                    else expect(!hint.label);
                    expect(!found.valid() && nearCarReads==reads && focusReads==queries+step+1);
                }
                expect(guard.sample(player,shift,found,false,3500).action==Action::RequestEMS);
                expect(guard.sample(player,shift,found,false,3680).action==Action::RequestEMS);
                aimed=passenger;
                expect(guard.sample(player,shift,found,false,3860).ped==passenger);
                aimed=civilian;
                puts("Three casualty focus losses cleared stale actions, skipped vehicle scans and kept tracked EMS available.");
            }
            injuredFieldSubject=false;deadSubject=true;
            auto priorCar=officerCar;officerCar={};
            expect(resolveField(player,shift,{}).action==Action::Coroner);
            officerCar=priorCar;deadSubject=false;aimed=passenger;
            act({Action::AskID,0,shift},player);
            auto id=takePresentedSubject();
            expect(id && id->ped==passenger && id->male && id->token && portraitRays==0);
            askID(player,passenger,shift);
            auto repeat=takePresentedSubject();
            expect(repeat && repeat->ped==id->ped && repeat->token!=id->token && portraitRays==0);
            officerPosition={10.f,0,0,0};askID(player,passenger,shift);expect(!takePresentedSubject());
            aimed={};suspect={};insideStop=true;trafficStop.parked=true;trafficStop.vehicle=car;officerPosition={1.4f,1.f,0,0};
            trafficStop.driver=civilian;
            aimed=car;injuredFieldSubject=true;
            expect(resolveField(player,shift,car).action==Action::RequestEMS);
            injuredFieldSubject=false;
            auto searchCar=resolveField(player,shift,car);
            expect(searchCar.action==Action::SearchVehicle && searchCar.car==car);
            trafficSpeed=.5f;
            expect(resolveField(player,shift,{}).action!=Action::SearchVehicle && !atStopWindow(passenger,player));
            trafficSpeed=0;
            officerPosition={20,1,0,0};expect(resolveField(player,shift,{}).action!=Action::SearchVehicle);
            officerPosition={1.4f,1.f,0,0};aimed={};
            auto atWindow=resolveField(player,shift,car);
            expect(atWindow.action==Action::AskID && atWindow.ped==passenger && atWindow.car==car);
            currentFieldHint=atWindow;online=true;sendField(atWindow);expect(pending && busy);
            officerPosition={-1.4f,1.f,0,0};
            expect(act(*pending,player).find(L"changed")!=std::wstring::npos);
            pending.reset();busy=false;
            auto driverWindow=resolveField(player,shift,car);
            expect(driverWindow.ped==civilian && driverWindow.action==Action::AskID && driverWindow.native);
            allowFieldInteractions(true);
            const Request driverPress{Action::AskID,0,shift,civilian,true,car,{},true,true};
            act(driverPress,player);auto nativeCard=takePresentedSubject();
            expect(nativeCard && nativeCard->ped==civilian && nativeCard->fromWorld);
            officerPosition={1.4f,1.f,0,0};act(driverPress,player);expect(!takePresentedSubject());
            // Asked from the wheel, the full card opens too.
            officerPosition={-1.4f,1.f,0,0};{Request fromWheel{Action::AskID,0,shift,civilian};fromWheel.fromWheel=true;act(fromWheel,player);}nativeCard=takePresentedSubject();expect(nativeCard && nativeCard->fromWorld);
            officerPosition={1.4f,1.f,0,0};
            allowFieldInteractions(false);
            auto stale=atWindow;stale.generation=shift-1;sendField(stale);expect(!pending && result().find(L"target changed")!=std::wstring::npos);
            online=false;currentFieldHint={};officerPosition={1.4f,1.f,0,0};
            askID(player,{},shift); id=takePresentedSubject();expect(id && id->ped==passenger);
            configurePortrait([](uint64_t token){if(token)++portraitsTaken;return token;});
            officerPosition={-1.4f,1.f,0,0};askID(player,{},shift);id=takePresentedSubject();
            expect(id && id->ped==civilian && !id->male && id->portrait && portraitsTaken==1 && !portraitCam && reframes==1);
            configurePortrait(nullptr);
            officerPosition={0,1,0,0};askID(player,{},shift);expect(!takePresentedSubject());
            checkingID=false;insideStop=false;trafficStop={};officerPosition={};sync(false,nullptr,{});
            puts("ID requests honor aim, window side and live target; asking for ID issues no camera rays.");
            TrafficStop stop;
            testingStop=true; officerCar=fullCar;
            const auto scan=describePlate(car,L"KLTEST");
            expect(scan.make==L"Vapid" && scan.model==L"Lowline" && scan.color==L"White");
            {const bool was=std::exchange(driverOnStop,true);expect(driverIn(car)==civilian);
             driverOnStop=false;expect(!driverIn(car).valid());driverOnStop=was;}
            nearbyList={0,0,1,0,0,car.a,car.b};
            lastFleetCar=fullCar; padPosition={0,15.f,0,0};
            auto knownPlate=[](Vehicle target,std::wstring& plate){plate=L"KLTEST";return target==car;};
            sync(true,nullptr,{});
            Request radar{Action::ToggleRadar,0,shift};
            radar.doorCar=fullCar;
            expect(!scannerCar.valid() && radarCarFor(player)==fullCar);
            expect(act(radar,player)==L"ALPR and lidar on." && scannerCar==fullCar);
            fieldDriving=true;
            const auto leading=resolveField(player,shift,{});
            expect(leading.action==Action::TrafficStop && leading.ped==civilian && leading.car==car);
            {
                // R9: the field hint and the wheel snapshot of one script sample walked the same cars twice.
                // share=false is the old call pair; share=true is the script tick's.
                struct RoadSample { FieldHint hint{}; WheelState wheel{}; unsigned reads=0,wheelReads=0; bool shared=false; };
                auto roadSample=[&](bool share){
                    RoadSample s; CasualtyGuard fieldGuard; Vehicle towFound{}; std::optional<Vehicle> plateAhead;
                    const auto start=vehicleOffsets;
                    s.hint=fieldGuard.sample(player,shift,towFound,false,GetTickCount64(),nullptr,share?&plateAhead:nullptr);
                    const auto hinted=vehicleOffsets;
                    s.wheel=wheelSnapshot(player,shift,plateAhead);
                    s.reads=vehicleOffsets-start;s.wheelReads=vehicleOffsets-hinted;s.shared=plateAhead.has_value();
                    return s;
                };
                const auto drivenBefore=lastDrivenCar; lastDrivenCar={}; missionTraffic=queuedCar;
                // A mission car at 8 m, the stoppable car at 15 m, in either list order.
                for(const bool missionFirst:{false,true}){
                    const Vehicle one=missionFirst?queuedCar:car,two=missionFirst?car:queuedCar;
                    nearbyList={0,0,2,0,0,one.a,one.b,two.a,two.b}; queuedAt={0,8.f,0,0};
                    transportCandidates(player,officerPosition,true);
                    const auto twice=roadSample(false),once=roadSample(true);
                    for(const auto* s:{&twice,&once})
                        expect(s->hint.action==Action::TrafficStop && s->hint.car==car && s->hint.ped==civilian &&
                               s->wheel.driving && s->wheel.plateCar==queuedCar);
                    // Each car once, plus the stoppable car's direction of travel.
                    expect(twice.reads==4 && once.reads==3 && once.wheelReads==0);
                }
                // One winner asked for: the same reads as before, and the mission car is not measured for a stop.
                auto offsetsAt=vehicleOffsets;
                expect(TrafficStop::aheadOf(player,true,false).car==car && vehicleOffsets==offsetsAt+2);
                offsetsAt=vehicleOffsets;
                expect(TrafficStop::aheadOf(player,false,false).car==queuedCar && vehicleOffsets==offsetsAt+2);
                // The next sample follows the cars; nothing is kept from the last one.
                queuedAt={0,25.f,0,0};
                const auto moved=roadSample(true);
                expect(moved.hint.car==car && moved.wheel.plateCar==car && moved.reads==3);
                // An empty road is an answer too: the wheel does not look again.
                padPosition={9.f,15.f,0,0}; queuedAt={9.f,8.f,0,0};
                const auto emptyRoad=roadSample(true);
                expect(!emptyRoad.hint.label && !emptyRoad.wheel.plateCar.valid() && emptyRoad.shared && emptyRoad.wheelReads==0);
                // With a stop running the hint never looks ahead, so the wheel does its own plate scan.
                padPosition={0,15.f,0,0}; queuedAt={0,8.f,0,0};
                trafficStop.driver=civilian; trafficStop.generation=shift+1;
                const auto running=roadSample(true);
                expect(!running.hint.label && !running.shared && running.wheelReads==2 && running.wheel.plateCar==queuedCar);
                trafficStop={}; missionTraffic={}; queuedAt={}; lastDrivenCar=drivenBefore;
                nearbyList={0,0,1,0,0,car.a,car.b}; transportCandidates(player,officerPosition,true);
                puts("One road scan per driving sample: separate plate and stop cars, fresh each sample, single-use reads unchanged.");
            }
            fieldDriving=false;
            trafficSpeed=20.f; hasSight=true;
#include "patrol-intel.inc"
#include "roadblock.inc"
            scanTraffic(player,true,shift,knownPlate);
            expect(result()==L"Plate scanner / KLTEST");
            expect(lidarReading() && lidarReading()->front.mph==45 && lidarReading()->front.plate==L"KLTEST" && lidarReading()->patrolMph==0);
            trafficSpeed=0.f;
            scanTraffic(player,true,shift,knownPlate);
            expect(result().empty() && lidarReading()->front.mph==0);
            hasSight=false;
            scanTraffic(player,true,shift,knownPlate);
            expect(lidarReading() && !lidarReading()->front.hasTarget && !lidarReading()->front.mph && lidarReading()->front.plate.empty());
            hasSight=true; trafficSpeed=12.f;
            scanTraffic(player,true,shift,[](Vehicle,std::wstring&){return false;});
            expect(lidarReading()->front.mph==27 && lidarReading()->front.plate.empty());
            trafficSpeed=std::numeric_limits<float>::quiet_NaN();
            scanTraffic(player,true,shift,knownPlate);
            expect(!lidarReading()->front.mph && lidarReading()->front.plate==L"KLTEST");
            trafficSpeed=12.f;
            padPosition.y=43.75f; scanTraffic(player,true,shift,knownPlate);
            expect(lidarReading()->front.hasTarget && !lidarReading()->rear.hasTarget);
            expect(!TrafficStop::aheadOf(player,true).car.valid());
            padPosition.y=-43.75f; scanTraffic(player,true,shift,knownPlate);
            expect(!lidarReading()->front.hasTarget && lidarReading()->rear.mph==27 && lidarReading()->rear.plate==L"KLTEST");
            queuedAt={0,-25.f,0,0};
            nearbyList={0,0,2,0,0,car.a,car.b,queuedCar.a,queuedCar.b};
            padPosition.y=40.f;
            scanTraffic(player,true,shift,[](Vehicle v,std::wstring& plate){plate=v==car?L"NORTH":L"SOUTH";return true;});
            expect(lidarReading()->front.plate==L"NORTH" && lidarReading()->rear.plate==L"SOUTH");
            {
                // Fast lock: the faster antenna with its plate, kept while the live window goes on, one more press frees it.
                const Request hold{Action::LockRadar,0,shift};
                expect(act(hold,player)==L"Locked 27 mph / front / NORTH");
                padPosition.y=38.f;trafficSpeed=20.f;
                scanTraffic(player,true,shift,[](Vehicle,std::wstring& plate){plate=L"OTHER";return true;});
                const auto held=lidarReading();
                expect(held && held->lock && !held->lock->rear && held->lock->target.mph==27 && held->lock->target.plate==L"NORTH");
                expect(held->front.mph==45 && held->front.closing==1 && !held->rear.closing);
                padPosition.y=40.f;scanTraffic(player,true,shift,knownPlate);expect(lidarReading()->front.closing==-1);
                expect(act(hold,player)==L"Radar lock released." && !lidarReading()->lock);
                trafficSpeed=0.f;scanTraffic(player,true,shift,knownPlate);
                expect(act(hold,player)==L"No moving vehicle on the radar." && !lidarReading()->lock);
                // Auto lock: nothing at the limit, the car above it once with its plate, and not again after a release.
                const auto notice=[]{std::lock_guard<std::mutex> lock(gate);const auto last=sceneNotices.empty()?std::wstring{}:sceneNotices.back();sceneNotices.clear();return last;};
                trafficSpeed=20.f;radarHad[0]=radarHad[1]={};setRadarLimit(45);scanTraffic(player,true,shift,knownPlate);
                expect(!lidarReading()->lock && lidarReading()->limit==45);notice();
                setRadarLimit(40);scanTraffic(player,true,shift,knownPlate);
                expect(lidarReading()->lock && lidarReading()->lock->target.mph==45 && notice().find(L"Radar lock / 45 mph / ")==0);
                scanTraffic(player,true,shift,knownPlate);expect(notice().empty());
                expect(radarHad[0]==car && act(hold,player)==L"Radar lock released.");scanTraffic(player,true,shift,knownPlate);
                expect(!lidarReading()->lock);
                radarHad[1]=queuedCar;scanTraffic(player,true,shift,knownPlate);expect(!lidarReading()->lock); // a second speeder behind does not bring it back
                radarHad[0]=queuedCar;scanTraffic(player,true,shift,knownPlate);expect(lidarReading()->lock && radarHad[0]==car); // another car in front had it since
                expect(act(hold,player)==L"Radar lock released.");
                radarHad[0]=queuedCar;radarHad[1]={};nearbyList={0,0,1,0,0,car.a,car.b};padPosition.y=-40.f;scanTraffic(player,true,shift,knownPlate); // from behind: the rear antenna's own memory
                expect(lidarReading()->lock && lidarReading()->lock->rear && radarHad[0]==queuedCar && radarHad[1]==car);
                expect(act(hold,player)==L"Radar lock released.");padPosition.y=40.f;
                setRadarLimit(0);radarHad[0]=radarHad[1]={};scanTraffic(player,true,shift,knownPlate);expect(!lidarReading()->lock);notice();
                trafficSpeed=12.f;
            }
            nearbyList={0,0,1,0,0,car.a,car.b};queuedAt={};
            for(float y:{-43.76f,43.76f}) {
                padPosition.y=y;scanTraffic(player,true,shift,knownPlate);
                expect(!lidarReading()->front.hasTarget && !lidarReading()->rear.hasTarget);
            }
            while(!result().empty()){}
            trafficSpeed=std::numeric_limits<float>::quiet_NaN();
            officerCar={}; scanTraffic(player,true,shift,knownPlate);
            expect(!lidarReading());
            expect(act(radar,player)!=L"ALPR and lidar off." && scannerCar==fullCar);
            officerCar=fullCar;
            scanTraffic(player,true,shift,knownPlate);
            expect(lidarReading().has_value());
            radarLock=RadarLock{};expect(act(radar,player)==L"ALPR and lidar off." && !lidarReading() && !radarLock);
            expect(act({Action::LockRadar,0,shift},player)==L"Turn on the radar in your patrol car first.");
            scanTraffic(player,true,shift,knownPlate);
            expect(!lidarReading() && !scannerCar.valid());
            expect(act(radar,player)==L"ALPR and lidar on.");
            lastFleetCar={};
            sync(false,nullptr,{});
            scanTraffic(player,false,shift,knownPlate); expect(!scannerCar.valid() && !lidarReading());
            puts("Dual ALPR at 43.75 m, simultaneous returns, patrol mph, lost targets and unchanged traffic-stop range passed.");
            padPosition={0,-8.f,0,0}; stop.start(player,4); expect(!stop.driver.valid());
            padPosition.y=15.f; hasCurb=false; trafficSpeed=12;noRoad=true;
            stop.start(player,4,[]{++stopRolls; return false;}); expect(stop.driver==civilian && !stop.hasShoulder && parkingOrders==0);
            hasCurb=true;noRoad=false; stop.nextShoulderCheck=0; stop.update(player,true,4);
            expect(stop.hasShoulder && !stop.finalApproach && !stop.contact.valid());
            expect(stop.curb.y>padPosition.y+40 && reactionBlocked);
            stop.start(player,4,[]{++stopRolls; return true;}); expect(parkingOrders==0 && stopRolls==1);
            stop.update(player,true,4); expect(!stop.parked);
            // Braking takes time now (2.8 m/s2): two seconds of driving up to 16 m short.
            auto sampleTime=stop.requestedAt;
            for(int i=7;i>=0;--i){
                padPosition.y=stop.curb.y-16.f-2.25f*float(i);sampleTime+=250;tickTo(stop,sampleTime);
            }
            expect(!stop.parked && stop.cruise<10.f && stop.cruise>4.f);
            padPosition=stop.curb;padPosition.y-=8.f;trafficSpeed=.79f;sampleTime+=250;
            tickTo(stop,sampleTime);
            // 8 m short is still in the lane: no brake. Only a close arrival brakes.
            expect(!stop.haltIssued && !stop.parked && !parkingBrake && !stop.contact.valid());
            // R18: 3 m short and still rolling in is not judged yet. Nearly at rest it brakes.
            padPosition.y+=5.f;sampleTime+=250;tickTo(stop,sampleTime);
            expect(!stop.haltIssued && stop.parking && !parkingBrake);
            trafficSpeed=.45f;sampleTime+=250;tickTo(stop,sampleTime);
            expect(stop.haltIssued && !stop.parked && parkingBrake && !stop.contact.valid());
            auto sample=[&](float speed){
                trafficSpeed=speed;sampleTime+=250;tickTo(stop,sampleTime);
            };
            for(int i=0;i<4;++i)sample(.32f);
            expect(!stop.parked);
            sample(.04f);sample(.03f);sample(.21f);
            expect(!stop.parked);
            sample(.03f);sample(.02f);padPosition.y+=.25f;sample(.01f);sample(.01f);sample(0);
            expect(!stop.parked);
            const bool dutyBefore=desired.duty;
            desired.duty=true;while(takeUnitEvent()){}
            sample(0);
            expect(stop.parked && stop.contact==civilian && parkingBrake);
            // 0.6.0: one traffic-stop acknowledgement when the vehicle has actually stopped.
            expect(takeUnitEvent()==UnitEvent::TrafficStop && !takeUnitEvent());
            const auto applied=parkingBrakeApplications;
            officerPosition=padPosition;
            stop.nextBrake=stop.nextCheck=0;trafficSpeed=.35f;tickTo(stop,sampleTime+1);
            expect(parkingBrakeApplications==applied+1 && stop.parked && !stop.contact.valid());
            expect(!takeUnitEvent()); // Staying parked never repeats it.
            desired.duty=dutyBefore;
            expect(stop.inspect(Action::DriverOut,player)==L"Stand beside the stopped vehicle.");
            trafficSpeed=0;
            expect(stop.inspect(Action::SearchVehicle,player)==stop.inspect(Action::SearchVehicle,player));
            expect(stop.inspect(Action::SearchOccupants,player).find(L"Searched 1")!=std::wstring::npos);
            expect(stop.inspect(Action::DriverOut,player).find(L"issued")!=std::wstring::npos && stop.driverOrderedOut);
            expect(stop.inspect(Action::PassengersOut,player).find(L"No eligible")!=std::wstring::npos);
            passengerOnStop=true;
            expect(stop.inspect(Action::SearchOccupants,player).find(L"Searched 2")!=std::wstring::npos);
            const auto beforeExit=passengerExits;
            expect(stop.inspect(Action::PassengersOut,player).find(L"issued")!=std::wstring::npos && passengerExits==beforeExit+1);
            stop.inspect(Action::PassengersOut,player); expect(passengerExits==beforeExit+1);
            auto tickExit=[&](){stop.nextExitCheck=stop.nextCheck=0;stop.update(player,true,4);};
            const auto oldHolds=holdOrders;
            tryingToEnter=true;tickExit(); // Stale enter/foot flags during the exit must not cancel it.
            expect(holdOrders==oldHolds && trafficDoorLock==1);
            driverOnStop=false;tickExit();expect(holdOrders==oldHolds+1 && trafficDoorLock==1); // the trunk and doors stay usable
            // Test 10: whoever is still in, or gets back in, is ordered out again each time, and is ours meanwhile.
            stop.exitRetry[1]=0;tickExit();tickExit();expect(passengerExits==beforeExit+2);
            stop.exitRetry[1]=0;tickExit();
            expect(passengerExits==beforeExit+3 && holdOrders==oldHolds+1 && claimedRider && stop.holds({22,1}));
            passengerOnStop=false;tickExit();expect(holdOrders==oldHolds+2 && trafficDoorLock==1);
            tryingToEnter=false;tickExit();tickExit();
            expect(passengerExits==beforeExit+3 && holdOrders==oldHolds+2);
            // Custody takes over: our claim ends, and they are not ordered out of the car again.
            {
                const Ped rider{22,1};
                stop.handOver(rider);expect(!claimedRider && !stop.holds(rider));
                passengerOnStop=true;stop.exitRetry[1]=0;tickExit();expect(passengerExits==beforeExit+3);
                expect(stop.inspect(Action::PassengersOut,player).find(L"issued")!=std::wstring::npos && stop.holds(rider));
            }
            stop.update(player,false,5);expect(!claimedRider && !claimedDriver);passengerOnStop=false;
            expect(!stop.driver.valid() && !parkingBrake && trafficDoorLock==1);
            driverOnStop=true;
            officerPosition={}; padPosition={0,15.f,0,0};
            {
                TrafficStop bridge;hasCurb=false;trafficSpeed=20.f;
                bridge.start(player,4,[]{return false;});
                expect(bridge.hasShoulder && bridge.curb.x>2.5f && bridge.curb.y>padPosition.y+60.f);
                auto start=GetTickCount64();
                padPosition.y=bridge.curb.y-26.f; // R18: in the lane until 19 m before the place, so the final approach opens at 28 m
                tickTo(bridge,start+3000);
                expect(bridge.finalApproach && bridge.cruise<15.f && !bridge.haltIssued);
                // A driver who misses the shoulder gets a new forward point, never a U-turn.
                padPosition.y=bridge.curb.y+3.f;
                tickTo(bridge,start+5000);
                // R18: in the same check, not half a second later.
                expect(bridge.stopRejects==1 && !bridge.haltIssued && bridge.hasShoulder && bridge.curb.y>padPosition.y+40.f);
                bridge.end();padPosition.y=15.f;
                TrafficStop suv;trafficSpeed=16;
                suv.start(player,4,[]{return false;});
                // The road has become a lane wider and the car is in that lane, right of its point.
                padPosition.y=suv.curb.y-24.f;padPosition.x=suv.curb.x+3.f;worldRoadEdge=padPosition.x+4.5f;
                tickTo(suv,start+4000);
                expect(suv.finalApproach && suv.curb.x>padPosition.x && suv.curb.x<padPosition.x+5.f);
                padPosition.y=suv.curb.y-13.f;trafficSpeed=4.f;
                const auto aligns=alignOrders;
                tickTo(suv,start+4750);
                expect(suv.parking && alignOrders==aligns+1);
                // Sideways for 2 s. R19: from 3.5 s on the place itself is given up.
                trafficSpeed=0;testHeading=1.57f;
                tickTo(suv,start+6750);
                expect(!suv.parked && !suv.haltIssued);
                testHeading=0.f;
                tickTo(suv,start+7250);
                expect(!suv.haltIssued && !suv.parked);
                padPosition=suv.curb;
                tickTo(suv,start+7500);
                tickTo(suv,start+8250);
                expect(suv.parked && alignOrders==aligns+1);
                suv.end();worldRoadEdge=0.f;padPosition={0,15.f,0,0};
                trafficSpeed=16.f;suv.start(player,4,[]{return false;});
                // R18: the place runs out of time first, and only that place. The driver may look for 90 s in all,
                // and use up the 22 s of a place held by then.
                const auto suvPlace=suv.curb;const auto suvLimit=suv.requestedAt+90000;
                expect(suv.deadline==suv.requestedAt+22000);
                tickTo(suv,suv.deadline+1);
                expect(suv.driver==civilian && suv.nearRefused(suvPlace) && !suv.haltIssued);
                tickTo(suv,suvLimit-250);expect(suv.driver==civilian);
                tickTo(suv,suvLimit+22000);
                expect(!suv.driver.valid() && suv.timedOut.car==car && !parkingBrake);
                suv.start(player,4,[]{return true;});
                expect(suv.driver==civilian && !suv.pursuit);
                suv.end();trafficSpeed=20.f;
                puts("SUV: stale left shoulder, native parking, stopped short, sideways rejection and consistent retry passed.");
                TrafficStop missed;noRoad=true;
                missed.start(player,4,[]{return false;});
                auto t=GetTickCount64()+7500;
                tickTo(missed,t);
                expect(!missed.haltIssued && missed.cruise<20.f && !parkingBrake);
                trafficSpeed=.72f;t+=500;tickTo(missed,t);
                expect(!missed.haltIssued && !missed.parked && !parkingBrake);
                // No shoulder found. Keep searching until the officer is at the window.
                officerPosition=padPosition;
                tickTo(missed,t+750);
                expect(!missed.parked);
                trafficSpeed=0;tickTo(missed,t+1000);
                // An observation gap cannot certify a continuous rest interval.
                tickTo(missed,t+2500);expect(!missed.parked);
                for(auto dt:{2750,3000,3250})tickTo(missed,t+dt);
                expect(missed.parked && parkingBrake);
                officerPosition={};missed.end();expect(!parkingBrake);hasCurb=true;noRoad=false;
            }
            {
                signalLights=fieldDriving=true;trafficSpeed=13.f;padPosition={0,15.f,0,0};
                const auto drives=driveOrders,turns=parkingOrders;
                TrafficStop yield;
                yield.start(player,4,[]{return false;});
                // Only a driver already stopped at the edge is watched. One still moving gets a place and orders at once.
                expect(!yield.observeUntil && reactionBlocked && yield.hasShoulder && driveOrders==drives+1 && parkingOrders==turns);
                yield.end();
                expect(!reactionBlocked && driveOrders==drives+2);
                // Already stopped beside the curb before the request: watched, then accepted without a driving order.
                padPosition={2.6f,15.f,0,0};trafficSpeed=0;
                yield.start(player,4,[]{return false;});
                auto now=yield.lastProgress;
                expect(yield.observeUntil==now+2000 && !reactionBlocked);
                tickTo(yield,now+250);
                expect(reactionBlocked && yield.haltIssued && !yield.parked);
                tickTo(yield,now+1000);
                expect(yield.parked && driveOrders==drives+2 && parkingOrders==turns);
                const auto haltsBefore=stopHaltsReleased,clearsBeforeRelease=subjectClears;
                yield.end();
                expect(stopHaltsReleased==haltsBefore+1 && !parkingBrake && !reactionBlocked &&
                       subjectClears==clearsBeforeRelease+1 && driveOrders==drives+3);
                padPosition={0,15.f,0,0};
                // A red light or a left turn must not count as a right-side yield.
                yield.start(player,4,[]{return false;});
                now=yield.lastProgress;
                expect(!yield.observeUntil);
                tickTo(yield,now+1000);expect(!yield.haltIssued && reactionBlocked);
                padPosition.x=-2.f;
                tickTo(yield,now+2100);
                // R19: PARK is the one order that leaves the lane, never a straight drive.
                expect(!yield.haltIssued && !yield.parked && reactionBlocked && yield.parking && parkingOrders==turns);
                yield.end();
                // Stopped a full lane right, but still in traffic with no curb.
                hasCurb=false;padPosition={3.2f,15.f,0,0};
                yield.start(player,4,[]{return false;});now=yield.lastProgress;
                expect(!yield.observeUntil);
                tickTo(yield,now+1500);
                expect(!yield.haltIssued && !yield.parked);
                yield.end();
                hasCurb=true;yield.start(player,4,[]{return false;});
                tickTo(yield,yield.lastProgress+250);
                expect(yield.haltIssued && !yield.parked);
                yield.end();padPosition={0,15.f,0,0};
                puts("Lights: ambient yield, cancellation, in-lane stop and scripted fallback passed.");
            }
#include "traffic-stop.inc"
            testTopSpeed=59.46f;
            desired.duty=true;
            stop.start(player,4,[]{++stopRolls;return true;});
            expect(takeUnitEvent()==UnitEvent::Pursuit && !takeUnitEvent());
            expect(lastMissionArgument==59.46f && stop.flight.missionSpeed==59.46f);
            testTopSpeed=68.f;
            signalLights=fieldDriving=false;expect(!stop.observeUntil);
            expect(stopRolls==2 && stop.pursuit && trafficPursuit() && stop.driver==civilian && stop.vehicle==car);
            expect(claimedDriver && claimedCar);
            const auto fleeOrders=driveOrders; const auto startFlight=trafficLocator.until-5000;
            const auto ambientCaps=cruiseCaps,ambientSpeeds=driveOverrides;
            trafficSpeed=16; stop.update(player,true,4,startFlight+50);
            expect(stop.pursuit && driveOrders==fleeOrders && reactionBlocked && !stop.pursuitMarker.label.empty());
            trafficSpeed=5.5f;padPosition.y+=24.f;stop.update(player,true,4,startFlight+3999);expect(driveOrders==fleeOrders);
            expect(trafficCruise==59.46f && cruiseCaps==ambientCaps+1 && driveOverrides==ambientSpeeds+1);
            simulatedMission=0;
            stop.update(player,true,4,startFlight+4500);expect(driveOrders==fleeOrders);
            stop.update(player,true,4,startFlight+6250);expect(driveOrders==fleeOrders+1 && pursuitIndicatorsOff>=4);
            simulatedMission=8;
            // In view the marker stays. Out of view it lasts five seconds.
            expect(stop.pursuitMarker.id);
            trafficSpeed=14;stop.update(player,true,4,startFlight+6500);expect(stop.pursuitMarker.id);
            {const bool pmSight=hasSight;hasSight=false;trafficLocator.until=startFlight+6600;stop.update(player,true,4,startFlight+6800);
             expect(!stop.pursuitMarker.id);hasSight=pmSight;}
            expect(cruiseCaps==ambientCaps+1 && driveOverrides==ambientSpeeds+1);
            alive=false;stop.update(player,true,4,startFlight+7000);
            expect(stop.pursuit && claimedDriver && claimedCar);
            alive=true;stop.update(player,true,4,startFlight+7500);expect(!stop.missingSince);
            cuffs=true; stop.nextCheck=0; stop.update(player,true,4); cuffs=false;
            expect(!claimedDriver && !claimedCar);
            expect(!trafficPursuit() && takeTrafficOutcome()==L"Traffic pursuit ended. Driver in custody.");
            expect(!takeUnitEvent());desired.duty=false;
            // Even if road nodes are available, do not route to an arbitrary coordinate.
            pursuitRoad=true;trafficSpeed=18.f;padPosition={0,15.f,0,0};
            const auto routesBeforeStop=unitRouteCount;
            stop.start(player,4,[]{return true;});
            const auto beginFlight=trafficLocator.until-5000;
            const auto beforeFlight=driveOrders;
            padPosition.y+=85.f;
            stop.update(player,true,4,beginFlight+4600);
            expect(stop.pursuit && driveOrders==beforeFlight && unitRouteCount==routesBeforeStop);
            simulatedMission=0;nativeFlight=true;padPosition.y+=65.f;
            stop.update(player,true,4,beginFlight+6800);
            expect(driveOrders==beforeFlight);
            nativeFlight=false;busyTask=227;
            stop.update(player,true,4,beginFlight+9000);
            expect(driveOrders==beforeFlight);
            busyTask=-1;
            simulatedMission=8;nativeFlight=false;
            trafficSpeed=0.f;
            stop.update(player,true,4,beginFlight+11400);
            expect(stop.flight.triedEscape && driveOrders==beforeFlight+1);
            stop.update(player,true,4,beginFlight+15600);
            expect(driveOrders==beforeFlight+1 && !stop.flight.takingExit);
            stop.update(player,true,4,beginFlight+19500);
            expect(stop.flight.takingExit && unitRouteCount==routesBeforeStop);
            stop.end();pursuitRoad=false;
            expect(!claimedDriver && !claimedCar);
            // A driver out of sight but close by is hiding. Far away they have escaped after 30 s.
            for(float metres:{60.f,300.f}){
                const auto placedBefore=followerPosition;
                padPosition={0,15.f,0,0};trafficSpeed=9.835f;hasSight=true;
                stop.start(player,4,[]{return true;});
                expect(stop.pursuit);
                padPosition.y=metres;followerPosition={0,metres,0,0};hasSight=false;
                stop.update(player,true,4,stop.lastSeen+31000);
                expect(stop.pursuit==(metres<120.f));
                if(stop.pursuit)stop.update(player,true,4,stop.lastSeen+91000);
                expect(!stop.pursuit && takeTrafficOutcome()==L"Traffic pursuit ended. Driver escaped.");
                hasSight=true;stop.end();followerPosition=placedBefore;while(takeUnitEvent()){}
            }
            // Test 20 Blista stayed near 22 mph for ten seconds despite mission 8.
            padPosition={0,15.f,0,0};trafficSpeed=9.835f;
            stop.start(player,4,[]{return true;});
            const auto blistaStart=stop.lastProgress;
            const int capsBefore=cruiseCaps,requestsBefore=driveOrders,cruiseBefore=driveOverrides;
            for(unsigned i=1;i<=44;++i){
                padPosition.y+=2.46f;
                stop.update(player,true,4,blistaStart+i*250);
            }
            expect(trafficCruise==stop.flight.missionSpeed && driveOrders==requestsBefore &&
                   cruiseCaps==capsBefore+1 && driveOverrides==cruiseBefore+1);
            driverOnStop=false;nativeFlight=true;
            stop.update(player,true,4,blistaStart+11500);nativeFlight=false;
            expect(stop.leftVehicle && !claimedDriver && !claimedCar);
            suspect=civilian;stage=Custody::Cuffed;reactionBlocked=true;
            stop.end();driverOnStop=true;
            expect(reactionBlocked && !trafficLocator.vehicle.valid() && !trafficPursuit());
            passengerEvents(civilian,false);reset();
            expect(!reactionBlocked);
            puts("Ending a pursuit kept ambient suppression until custody released the driver.");
            puts("Traffic pursuit: continuous flight, one recovery, boxed-in exit and stand-down passed.");
            passengerExits=0;
            testingStop=false; trafficSpeed=0; officerCar=car; padPosition={}; nearbyList={}; driveOrders=0; passengerHolds=0;
            puts("Traffic stop target selection, curb validation, driver ID and off-duty dismissal passed.");
        }
        expect(issue(player,0x5875b5dc)==L"Item issued. Reserve ammo full." && reserve==120);
        puts("Service pistol refill and reserve readback passed without a magazine native.");
        #include "locker-visual.inc"
        #include "gear-visual.inc"
        DutyWanted wanted;
        // On or off duty alike: no stars, police ignore the player, re-applied once a second.
        const std::vector<Ped> justPlayer{player};
        const auto quietFor=[](const std::vector<Ped>& who){
            return lawQuiet[OfficerCalm::mayArrest]==who && std::all_of(std::begin(OfficerCalm::switches),std::end(OfficerCalm::switches),[&](uint64_t id){return lawQuiet[id]==who;});
        };
        const auto lawLines=[]{return std::count_if(fleetSamples.begin(),fleetSamples.end(),
            [](const std::string& entry){return entry.rfind("Police / officers aware",0)==0;});};
        fleetSamples.clear();
        wanted.update(1000); expect(wantedLimit==0 && stars==0 && clears==1 && immune==justPlayer && copsIgnore==justPlayer && ignoreCalls==1);
        expect(quietFor(justPlayer) && lawLines()==1);
        copsIgnore.clear();lawQuiet.clear(); // a mission switched them back
        wanted.update(1999); expect(clears==1 && copsIgnore.empty());
        wanted.update(2000); expect(copsIgnore==justPlayer && ignoreCalls==2 && quietFor(justPlayer) && lawLines()==1);
        stars=1; wantedLimit=5; immune.clear();
        wanted.update(2100); expect(wantedLimit==0 && stars==0 && clears==2 && immune==justPlayer);
        // The other story character takes over at once; the previous one goes back to normal.
        activePlayer={11,1}; wanted.update(2200);
        expect(immune==std::vector<Ped>{activePlayer} && copsIgnore==std::vector<Ped>{activePlayer} && quietFor({activePlayer}));
        activePlayer={}; wanted.update(2300); expect(immune.empty() && copsIgnore.empty() && quietFor({}));
        activePlayer=player; wanted.update(2400); expect(immune==justPlayer && copsIgnore==justPlayer && quietFor(justPlayer));
        lawAware=1;wanted.update(3400);wanted.update(4400);expect(lawLines()==2);lawAware=0; // one line per change
        // Drive the separately registered duty fiber through two gameplay ticks and an off-duty tick.
        struct Done {};
        desired.duty=true; wantedLimit=3; stars=2;
        vh::runtime.wait=[](DWORD delay){
            static int frame=0;
            expect(delay==0);
            expect(stars==0 && wantedLimit==0 && !immune.empty() && !copsIgnore.empty());
            stars=2; wantedLimit=4;
            if(++frame==2) desired.duty=false;
            else if(frame==3) throw Done{};
        };
        // Controller diagnostics on a fake clock: every pad read in the loop takes 140 ms, one line is logged.
        static ULONGLONG slowPadTick=0,slowPadMs=140;
        static BOOL slowPadUp=TRUE;
        menuInput::adapter.clock=[]()->ULONGLONG{return slowPadTick;};
        menuInput::adapter.read=[](XINPUT_GAMEPAD*)->BOOL{slowPadTick+=slowPadMs;return slowPadUp;};
        fleetSamples.clear();
        auto slowPadLines=[]{return std::count_if(fleetSamples.begin(),fleetSamples.end(),
            [](const std::string& entry){return entry.rfind("Input / slow pad read / 140 ms / connected 1 / tick ",0)==0;});};
        try {runDutyWanted();} catch(const Done&) {}
        vh::runtime.wait=[](DWORD){};
        expect(slowPadTick==3*140 && slowPadLines()==1);
        {
            menuInput::Adapter slowPad=menuInput::adapter;
            menuInput::adapter={};
            PadReadLog slowPadLog;
            auto slowPadPump=[&](ULONGLONG tickAt,ULONGLONG took){
                slowPadMs=took;slowPad.poll(menuInput::local,tickAt);slowPadLog.check(slowPad,tickAt);
            };
            fleetSamples.clear();
            slowPadPump(50000,0);slowPadPump(50100,100);expect(fleetSamples.empty()); // 100 ms is not over the limit
            slowPadPump(50200,101);
            expect(fleetSamples.size()==1 && fleetSamples.back()=="Input / slow pad read / 101 ms / connected 1 / tick 50200");
            // The sample still ages from the poll's tick, as before.
            expect(menuInput::sample(50699).connected && !menuInput::sample(50700).connected);
            slowPadUp=FALSE;
            slowPadPump(60199,900);expect(fleetSamples.size()==1); // within 10 s of the last line
            slowPadPump(60200,250);
            expect(fleetSamples.size()==2 && fleetSamples.back()=="Input / slow pad read / 250 ms / connected 0 / tick 60200");
            slowPad.read=nullptr;slowPadPump(80000,900);
            expect(!slowPad.readMs && fleetSamples.size()==2); // no call: the last duration is not repeated
            fleetSamples.clear();
        }
        puts("Slow pad reads: over 100 ms only, result and tick, 10 s limit, unchanged sample age passed.");
        puts("Police ignore the player on and off duty, through player swaps and mission changes.");
        {
            // Either script restarts after a fault or exception, three times in ten minutes.
            static int bodyStops=0;
            static bool gateBusy=false; // the radio thread holds the gate as the first fault lands
            vh::runtime.wait=[](DWORD){if(std::exchange(gateBusy,false))gate.unlock();};
            const auto failing=[]{
                if(++bodyStops==1){gate.lock();gateBusy=true;volatile int* volatile nowhere=nullptr;*nowhere=1;}
                throw std::runtime_error("stop");
            };
            const bool wasOnline=online;const auto wasMessage=message;
            for(bool patrolSide:{false,true}){
                (patrolSide?patrolBody:dutyBody)=failing;
                online=true;bodyStops=0;fleetSamples.clear();
                mdcScreen.cam=patrolSide?77:0; // an open laptop view is closed when the script stays stopped
                if(patrolSide)runPatrol();else runDuty();
                const auto lines=[](const char* part){return std::count_if(fleetSamples.begin(),fleetSamples.end(),
                    [&](const std::string& entry){return entry.find(part)!=std::string::npos;});};
                expect(bodyStops==4 && lines("fault C0000005")==1 && lines("exception / stop")==3);
                expect(lines("script restarting")==3 && lines("script not restarted")==1);
                expect(lines(patrolSide?"duty script":"patrol script")==0 && online==!patrolSide && !mdcScreen.cam);
            }
            vh::runtime.wait=[](DWORD){};
            patrolBody=run;dutyBody=runDutyWanted;online=wasOnline;message=wasMessage;fleetSamples.clear();
            puts("Script restart after a fault passed for the patrol and duty scripts.");
        }
        aimed=civilian;
        expect(aimTarget(player,7.f)==civilian);
        officerRestrained=true;
        expect(custody(Action::Cuff,player)==L"An arrest is already in progress." && stage==Custody::None && !arrests);
        officerRestrained=false;
        // 0.7.0 Test #7: before any freeze the native list may not offer Cuff (no FrozenPrompt);
        // CuffPrompt alone stays for the explicit Cuff keys.
        expect(!(contextFor(player).mask&FrozenPrompt));
        auto declined=custody(Action::Freeze,player,Ped{22,1},true);
        expect(!orders && declined==L"Target changed or out of reach.");
        custody(Action::Freeze,player,civilian,true); custody(Action::Freeze,player); expect(orders==1 && keepingCivilian);
        stage=Custody::Stopped;
        expect((contextFor(player).mask&(CuffPrompt|SearchPrompt|FrozenPrompt))==(CuffPrompt|SearchPrompt|FrozenPrompt));
        expect(custody(Action::Search,player,civilian,true).find(L"Klose")!=std::wstring::npos);
        stage=Custody::Fled;
        expect(!(contextFor(player).mask&FrozenPrompt)); // fled: no longer frozen
        expect(custody(Action::Search,player).find(L"Stop the subject")!=std::wstring::npos);
        const auto clearsBefore=subjectClears,wristsBefore=wristChecks;
        desired.duty=true;
        custody(Action::Cuff,player); expect(stage==Custody::Arresting);
        custody(Action::Cuff,player);monitor(player);
        expect(arrests==1 && orders==1 && subjectClears==clearsBefore && wristChecks==wristsBefore);
        custody(Action::Drag,player); expect(!attached);
        expect(canArrest && roleChanges==1);
        subjectHeld=true;cuffAfter=0;monitor(player);
        expect(!cuffs && arrestObserved && cuffAfter>GetTickCount64()+8000);subjectHeld=false;
        busyTask=12;cuffAfter=0;monitor(player);expect(!cuffs && arrestObserved);busyTask=-1;
        cuffAfter=0; arrestPlaying=true; monitor(player); expect(!cuffs && arrestObserved);
        arrestPlaying=false;officerArrestPlaying=true;monitor(player);expect(!cuffs);
        officerArrestPlaying=false; monitor(player); expect(!cuffs && stage==Custody::Arresting);
        expect(reportedSignals==15 && settleUntil);settleUntil=0;
        expect(!takeUnitEvent());
        cuffAfter=0; monitor(player); expect(cuffs); monitor(player); expect(stage==Custody::Cuffed);
        expect(takeUnitEvent()==UnitEvent::Custody && !takeUnitEvent());desired.duty=false;
        expect(!canArrest && roleChanges==2);
        subjectHeld=true;custody(Action::Drag,player);expect(!playerEscort.person.valid());subjectHeld=false;
        expect(contextFor(player).mask==(EscortPrompt|SearchPrompt));
        expect(custody(Action::Search,player,civilian,true).find(L"Klose")!=std::wstring::npos);
        custody(Action::Drag,player,civilian,true);
        expect(!attached && stage==Custody::Dragging && escortLeader==player && escortOrders==1);
        expect(playerEscort.active(player,civilian));
        {
            const auto initial=escortOrders;
            fakeSteps=true;followerPosition={3.f,0,0,0};
            expect(playerEscort.tick(100) && playerEscort.tick(800) && playerEscort.catchingUp && escortOrders==initial);
            followerPosition.x=1.f;
            expect(playerEscort.tick(1400) && !playerEscort.stalledSince && !playerEscort.retries && escortOrders==initial+1);
            followerPosition.x=2.5f;
            expect(keepingCivilian && playerEscort.tick(2000) && playerEscort.tick(2700) && playerEscort.catchingUp);
            followerPosition.x=1.f;
            expect(playerEscort.tick(3300) && !playerEscort.catchingUp && escortOrders==initial+2);
            followerPosition.x=4.5f;
            expect(playerEscort.tick(3900) && playerEscort.catchingUp);
            followerPosition.x=1.f;
            expect(playerEscort.tick(4500) && !playerEscort.catchingUp && escortOrders==initial+3);
            fakeSteps=false;followerPosition={};
            busyTask=7;
            expect(Escort::downed(civilian));
            busyTask=-1;
            expect(!Escort::downed(civilian));
            collapsedOnFoot=true;
            expect(!playerEscort.tick(12300));
            collapsedOnFoot=false;
            // Test 27B: cuffed actor walking away at 0.89 m with foot
            // false. Still reject vehicle handles and entering transitions.
            custody(Action::Drag,player);
            const auto parkedUnit=officerCar;
            runnerFootGap=true;
            expect(parkedUnit.valid() && !Escort::outsideVehicle(civilian));
            officerCar={};runnerInCar=true;
            custody(Action::Drag,player);
            expect(stage==Custody::Cuffed && !playerEscort.person.valid());
            runnerInCar=false;followerPosition.x=.89f;
            const auto beforeWalking=subjectClears;
            custody(Action::Drag,player);
            expect(stage==Custody::Dragging && playerEscort.tick(13000) && !attached && keepingCivilian);
            custody(Action::Drag,player);
            expect(stage==Custody::Cuffed && !playerEscort.person.valid() && subjectClears==beforeWalking+2);
            expect(cuffedHold.check!=0);
            holdCuffedSubject(cuffedHold.check);
            expect(subjectClears==beforeWalking+2);
            followerPosition.x+=.9f;
            holdCuffedSubject(cuffedHold.check);
            expect(subjectClears==beforeWalking+3);
            pickupPassenger=civilian;
            holdCuffedSubject(cuffedHold.check);
            expect(!cuffedHold.check && subjectClears==beforeWalking+3);
            pickupPassenger={};
            followerPosition.x=.89f;
            custody(Action::Drag,player);
            runnerInCar=true;expect(!playerEscort.tick(14000));runnerInCar=false;
            runnerFootGap=false;officerCar=parkedUnit;followerPosition={};
            puts("Standing escort checks real movement even with a walking task.");
        }
        officerDriving=true; rememberDriver(player); officerDriving=false;
        expect(lastDrivenCar==car);
        officerCar={}; // Neither "last vehicle" nor the ambient radius search returns this SUV on foot.
        aimed={}; officerPosition={-1,-1,0,0};
        auto door=contextFor(player);
        expect((door.mask&RearLeftPrompt) && !(door.mask&RearRightPrompt));
        officerPosition.x=1; expect((contextFor(player).mask&RearRightPrompt)!=0);
        expect(custody(Action::Seat,player,civilian,true,door.door)==L"Passenger door changed. Try again." && playerEscort.active(player,civilian));
        passengers=1; officerPosition.y=1; expect((contextFor(player).mask&FrontPrompt)!=0);
        passengers=3; aimed=civilian;
        // The game lists a borrowed SUV that's absent from driver history and the ambient search. No aiming needed.
        lastDrivenCar={}; aimed={}; officerPosition={1,-1,0,0}; occupied=-2;
        const auto previousQueries=closestVehicleReads;
        expect(transportCandidates(player,officerPosition,true).empty() && closestVehicleReads==previousQueries);
        nearbyList[2]=9000; streetLoaded=false;
        expect(transportCandidates(player,officerPosition,true).empty() && closestVehicleReads==previousQueries);
        streetLoaded=true; padOccupied=true;
        expect(transportCandidates(player,officerPosition,true).empty() && closestVehicleReads==previousQueries);
        padOccupied=false;
        nearbyList={0,0,3,0,0,civilian.a,civilian.b,car.a,car.b,car.a,car.b};
        expect(transportCandidates(player,officerPosition,true)==std::vector<Vehicle>{car});
        vh::runtime.wait=[](DWORD){seatTransition=true;};
        expect(custody(Action::Seat,player)==L"Passenger seat unavailable. Escort resumed." && !attached && playerEscort.active(player,civilian) && stage==Custody::Dragging);
        vh::runtime.wait=[](DWORD){}; seatTransition=false;
        custody(Action::Seat,player); expect(!attached && !playerEscort.person.valid() && occupied==2 && stage==Custody::Seated);
        expect(prisonerSeat==2 && passengerHolds==1 && reactionBlocked);
        nearbyList={};
        officerCar=car;
        officerDriving=true;
        auto seatWritesBefore=seatWrites;
        // Driver entry: renew the passenger hold once, before any exit reaction.
        monitor(player); expect(seatWrites==seatWritesBefore && passengerHolds==2);
        monitor(player); expect(passengerHolds==2);
        // Driver entry interrupts the passenger. The door animation briefly reserves the empty seat.
        seated={}; occupied=-2; seatTransition=true;
        monitor(player); expect(stage==Custody::Seated && seatWrites==seatWritesBefore);
        seatTransition=false; monitor(player); monitor(player);
        expect(seated==civilian && occupied==2 && seatWrites==seatWritesBefore+1 && passengerHolds==3);
        // Never displace a different passenger; an unconfirmed write also returns control to the officer.
        seated=Ped{24,1}; monitor(player); expect(stage==Custody::Cuffed && seatWrites==seatWritesBefore+1 && !reactionBlocked);
        officerPosition={}; lastDrivenCar=car; lastFleetCar=fullCar; // Closer/equidistant full car cannot mask an open rear seat.
        custody(Action::Seat,player); expect(prisonerSeat==1 && stage==Custody::Seated);
        seated={}; occupied=-2; ignoreSeatWrite=true; monitor(player);
        auto rejectedWrites=seatWrites; monitor(player); expect(seatWrites==rejectedWrites);
        nextSeatAttempt=0; monitor(player); expect(seatWrites==rejectedWrites+1 && seatReclaims==1 && seatIssued); // forced retry: not charged again
        seatRetryDeadline=1; monitor(player); monitor(player);
        expect(stage==Custody::Cuffed && seatWrites==rejectedWrites+1 && !reactionBlocked);
        ignoreSeatWrite=false; custody(Action::Seat,player); expect(stage==Custody::Seated);
        officerDriving=false;
        expect(transportSeat(3,[](int i){return i==0;})==-2);
        expect(transportSeat(1,[](int i){return i==0;})==0);
        sync(true,nullptr,{}); act({Action::Book,0,shift},player); expect(!booked);
        custody(Action::Release,player); expect(!reactionBlocked && passengerExits==1 && stage==Custody::None);
        occupied=-2; seated={}; cuffs=true; suspect=civilian; officer=player; stage=Custody::Cuffed;
        custody(Action::Seat,player); expect(stage==Custody::Seated);
        bookingDb.open(L":memory:");
        auto bookingID=std::stoll(bookingDb.identify(L"intake-test",false));
        BookingForm form{bookingID,(1u<<3)|(1u<<4),7};
        sites[Jail]={true,{0,0,0}};
        act({Action::Book,0,shift},player); expect(!booked);
        act({Action::Book,0,shift,fullCar,false,{},form},player); expect(!booked);
        auto bookRequest=Request{Action::Book,0,shift,civilian,false,{},form};
        intakeAccepts=false; act(bookRequest,player);
        expect(stage==Custody::Seated && !takeBooking() && bookingDb.query("SELECT id FROM cases").size()==2);
        intakeAccepts=true; act(bookRequest,player); expect(booked && stage==Custody::None);
        expect(takeBooking().has_value() && !takeBooking());
        expect(bookingDb.query("SELECT id FROM cases WHERE due-filed=420 AND evidence='officer''s report'").size()==2);
        #include "seated-prisoner.inc"
        lastFleetCar={}; seated={};
        alive=true;booked=false;cuffs=true;arrestPlaying=true;officer=player;suspect=civilian;
        stage=Custody::Arresting;cuffApplied=false;deadline=0;
        monitor(player);expect(stage==Custody::Cuffed && cuffs);
        arrestPlaying=false;reset();
        #include "native-carry.inc"
        #include "putdown.inc"
        suspect=civilian; officer=player; stage=Custody::Cuffed; custody(Action::Drag,player);
        deadSubject=true; monitor(player); expect(stage==Custody::None && !attached && deadSubject);
        // Injury first: do not ask the downed civilian to stand, and require genuine cuff readback.
        cuffs=false; aimed=civilian;
        expect(!(contextFor(player).mask&CuffPrompt));
        deadSubject=false; mission=false; acceptCuffs=false;
        expect(contextFor(player).mask==CuffPrompt);
        const int priorOrders=orders;
        custody(Action::Cuff,player,civilian,true); monitor(player);
        expect(stage==Custody::Arresting && orders==priorOrders && !hasCustodyRestraint(civilian));
        deadline=0; monitor(player); expect(stage==Custody::None && wounded);
        acceptCuffs=true; custody(Action::Cuff,player); monitor(player);
        expect(stage==Custody::Cuffed && wounded && !(contextFor(player).mask&EscortPrompt));
        custody(Action::Drag,player,civilian,true); expect(stage==Custody::Cuffed && !attached);
        release(); expect(!attached && wounded);
        wounded=false; deadSubject=false;
        cuffs=false;aimed=civilian;
        custody(Action::Cuff,player);
        expect(canArrest && stage==Custody::Arresting);
        const auto priorClears=subjectClears;
        subjectHeld=otherOfficer=true;release();
        expect(!canArrest && stage==Custody::None && priorClears==subjectClears);
        subjectHeld=otherOfficer=false;
        puts("Foreign grapple survives release and temporary arrest permission is restored.");
        {
            const auto previousCar=officerCar;
            officerCar={};ambientScenario=0x151ccb19u;
            const int beforeStress=runnerClears;
            custody(Action::Freeze,player,civilian,true);
            expect(runnerClears==beforeStress+1 && compliance.extendAt && !awaitingRunnerPose);
            ambientScenario=0;busyTask=97;
            custody(Action::Cuff,player);const auto priorArrests=arrests;
            lowerHandsUntil=1;monitor(player);
            expect(settleUntil && arrests==priorArrests && lowerHandsUntil);
            busyTask=-1;lowerHandsUntil=1;monitor(player);
            expect(arrests==priorArrests+1 && !lowerHandsUntil && !settleUntil);
            release();
            nativeFlight=true;
            const auto beforeRunner=runnerClears,beforePaired=arrests,beforeLead=arrestLeadIns;
            expect(custody(Action::Freeze,player,civilian,true)==L"Freeze order issued.");
            expect(runnerClears==beforeRunner+1 && runnerTimedOrders==runnerClears && !awaitingRunnerPose);
            expect(compliance.runner && compliance.extendAt && !nativeFlight);
            custody(Action::Freeze,player,civilian,true);
            expect(runnerClears==beforeRunner+1);
            custody(Action::Cuff,player);
            expect(arrests==beforePaired+1 && arrestLeadIns==beforeLead);
            retryArrestAt=1;monitor(player);
            expect(arrestAligned && arrestLeadIns==beforeLead);
            retryArrestAt=1;monitor(player);monitor(player);
            expect(arrests==beforePaired+2 && arrestLeadIns==beforeLead);
            release();
            const auto savedExists=vh::runtime.exists;
            vh::runtime.exists=[](uint64_t id)->BOOL{return id!=patrol::Escort::clearNow;};
            nativeFlight=true;
            custody(Action::Freeze,player,civilian,true);
            expect(!compliance.runner && runnerClears==beforeRunner+1);
            custody(Action::Cuff,player);retryArrestAt=1;monitor(player);retryArrestAt=1;monitor(player);
            expect(arrests==beforePaired+4 && arrestLeadIns==beforeLead);
            release();vh::runtime.exists=savedExists;
            for(int status:{0,1}){
                busyTask=106;simulatedTaskStatus=status;
                custody(Action::Cuff,player,civilian,true);
                const auto initial=arrests,leads=arrestLeadIns;
                const auto limit=cuffAfter;
                expect(stage==Custody::Arresting && retryArrestAt);
                retryArrestAt=1;monitor(player);monitor(player);
                expect(retryArrestAt>1 && retryArrestAt<limit && cuffAfter==limit);
                expect(!arrestObserved && arrests==initial && arrestLeadIns==leads);
                busyTask=-1;
                retryArrestAt=1;monitor(player);
                expect(arrestAligned && arrests==initial);
                busyTask=106;retryArrestAt=1;monitor(player);
                expect(retryArrestAt>1 && cuffAfter==limit && arrests==initial);
                if(status==0){
                    busyTask=-1;retryArrestAt=1;monitor(player);monitor(player);
                    expect(!retryArrestAt && arrests==initial+1 && arrestLeadIns==leads);
                }else{
                    cuffAfter=GetTickCount64()+100;retryArrestAt=1;monitor(player);
                    expect(!retryArrestAt && !cuffApplied && arrests==initial && arrestLeadIns==leads);
                }
                release();
            }
            puts("Task 106 deferred the single retry before and after turning, within the original cuff deadline.");
            busyTask=97;
            custody(Action::Freeze,player,civilian,true);
            expect(!compliance.runner && runnerClears==beforeRunner+1);
            release();nativeFlight=false;busyTask=55;
            subjectHeld=true;
            expect(!Surrender::interruptAmbientTask(civilian,player,0));
            subjectHeld=false;
            custody(Action::Freeze,player,civilian,true);
            expect(compliance.runner && runnerClears==beforeRunner+2 && !awaitingRunnerPose);
            release();busyTask=-1;
            nativeFlight=runnerFootGap=true;
            expect(custody(Action::Freeze,player)==L"Freeze order issued.");
            expect(compliance.runner && !nativeFlight && !awaitingRunnerPose);
            compliance.next=0;monitor(player);
            expect(stage==Custody::Stopped && !compliance.blockedUntil);
            runnerFootGap=false;
            const auto beforeBlock=subjectClears;
            foreignAttach=true;compliance.next=0;monitor(player);
            expect(stage==Custody::Stopped && compliance.blockedUntil && keepingCivilian);
            compliance.blockedUntil=1;compliance.next=0;monitor(player);
            expect(stage==Custody::None && !keepingCivilian && !reactionBlocked && subjectClears==beforeBlock);
            foreignAttach=false;officerCar=previousCar;
            puts("Freeze interrupted active flight once, preserved surrender and checked the optional arrest retry sequence.");
        }
        {
            const auto prevOfficer=officerPosition,prevFollower=followerPosition;
            officerPosition={};followerPosition={0,1.85f,0,0};
            testClips=true;
            const auto saved=vh::runtime.exists;
            vh::runtime.exists=[](uint64_t id)->BOOL{return id!=CustodyClips::stop;};
            expect(!custodyClips.queue(player,civilian,CustodyClips::hands,100) && !clipLoads);
            vh::runtime.exists=saved;
            expect(custodyClips.queue(player,civilian,CustodyClips::hands,100));
            expect(custodyClips.advanceHands(civilian,500) && !clipStarts);
            expect(!custodyClips.advanceHands(civilian,2400) && clipDrops==1);
            clipReady=true;
            expect(custodyClips.queue(player,civilian,CustodyClips::hands,3000));
            expect(custodyClips.advanceHands(civilian,3100) && !custodyClips.seen);
            expect(custodyClips.advanceHands(civilian,3700) && custodyClips.seen && clipStarts==1);
            custodyClips.release();expect(clipDrops==2 && clipStops==1);
            deadline=22000;cuffAfter=14000;clipYaw[0]=clipYaw[1]=0;
            expect(custodyClips.queue(player,civilian,CustodyClips::pair,4000));
            busyTask=106;simulatedTaskStatus=1;
            expect(custodyClips.advanceArrest(player,civilian,4000) && custodyClips.waitingForTarget && clipStarts==1);
            busyTask=-1;
            expect(custodyClips.advanceArrest(player,civilian,4130) && clipStarts==1);
            // The first ready check places both on the authored layout, the next starts both roles.
            expect(custodyClips.advanceArrest(player,civilian,4300) && clipStarts==1 && custodyClips.placementCount==1);
            expect(custodyClips.advanceArrest(player,civilian,4301) && clipStarts==3 && custodyClips.finish==4301+6033);
            secondRole=false;
            expect(!custodyClips.advanceArrest(player,civilian,5000) && clipStops==3 && !custodyClips.dict);
            secondRole=true;
            // Still on the layout. Both roles start without another placement.
            expect(custodyClips.queue(player,civilian,CustodyClips::pair,5500));
            expect(custodyClips.advanceArrest(player,civilian,5600) && clipStarts==5 && !custodyClips.placementCount);
            expect(custodyClips.advanceArrest(player,civilian,6300) && custodyClips.seen);
            expect(!custodyClips.advanceArrest(player,civilian,11633) && cuffAfter==11633 && clipStops==5);
            expect(clipDrops==clipLoads && !custodyClips.dict);
            // Exercise the actual Freeze -> Cuff -> native task handoff, too.
            officerPosition={};followerPosition={0,1.85f,0,0};clipYaw[0]=clipYaw[1]=0;
            aimed=civilian;checkingHands=true;raised=false;
            expect(custody(Action::Freeze,player,civilian,true)==L"Freeze order issued.");
            expect(custodyClips.dict==CustodyClips::hands);
            const auto introStart=compliance.next;
            compliance.update(civilian,player,introStart);
            expect(custodyClips.second==CustodyClips::intro && clipStarts==6);
            compliance.update(civilian,player,introStart+500);
            expect(custodyClips.seen && !compliance.confirmed);
            compliance.update(civilian,player,introStart+2667);
            expect(custodyClips.second==CustodyClips::idle && clipStarts==7);
            compliance.update(civilian,player,introStart+3200);
            expect(custodyClips.seen && !compliance.confirmed);
            const auto beforeStandingArrest=arrests;
            custody(Action::Cuff,player);
            expect(stage==Custody::Arresting && !custodyClips.dict && clipStops==6);
            lowerHandsUntil=1;monitor(player);
            // Scripted first: with task 12 idle the pair is queued directly and
            // TASK_ARREST_PED is never issued.
            expect(custodyClips.dict==CustodyClips::pair && !retryArrestAt);
            expect(arrests==beforeStandingArrest && !custodyClips.placementCount);
            expect(fleetSamples.back().find("native arrest not issued")!=std::string::npos);
            expect(custodyClips.checkAt<=GetTickCount64()+150);
            custodyClips.checkAt=0;monitor(player);expect(clipStarts==7 && custodyClips.placementCount==1 && subjectClaimed);
            custodyClips.checkAt=0;monitor(player);expect(clipStarts==9);
            officerArrestPlaying=true;monitor(player);officerArrestPlaying=false;
            expect(arrestObserved && clipStops==8 && !custodyClips.dict && clipLoads==clipDrops && !subjectClaimed);
            release();
            // No usable dictionary: the native request is the fallback.
            {
                const auto available=vh::runtime.exists;
                vh::runtime.exists=[](uint64_t id)->BOOL{return id!=CustodyClips::valid;};
                const auto nativeBefore=arrests;
                requestArrest(player,civilian,GetTickCount64());
                expect(arrests==nativeBefore+1 && retryArrestAt && !custodyClips.dict);
                {
                    const auto apSuspect=suspect,apOfficer=officer;const auto apAt=officerPosition;
                    suspect=civilian;officer=player;cuffApplied=arrestObserved=false;
                    expect(arrestPreparing(player));
                    officerPosition={0,-3.f,0,0}; // the suspect is out of reach: the officer may move
                    expect(!closeTo(player,civilian,2.5f) && !arrestPreparing(player));
                    officerPosition=apAt;suspect=apSuspect;officer=apOfficer;
                }
                expect(fleetSamples.back().find("native paired arrest requested")!=std::string::npos);
                vh::runtime.exists=available;
                release();
            }
            checkingHands=false;
            expect(custodyClips.queue(player,civilian,CustodyClips::handsFemale,12000));
            busyTask=97;const auto skipped=subjectClears;
            expect(!custodyClips.advanceHands(civilian,12100));
            expect(!custodyClips.dict && clipStarts==9 && subjectClears==skipped);
            busyTask=-1;
            expect(custodyClips.queue(player,civilian,CustodyClips::handsFemale,13000));
            expect(custodyClips.advanceHands(civilian,13100) && custodyClips.second==CustodyClips::intro);
            expect(custodyClips.advanceHands(civilian,15767) && custodyClips.second==CustodyClips::idle);
            custodyClips.release();expect(clipLoads==clipDrops);
            puts("Cuffing placed both standing roles on the authored layout, waited for task 106 and confirmed both roles.");
evidenceDesk.clear();
#include "arrest-alignment.inc"
#include "tackle.inc"
            officerPosition={};followerPosition={0,1,0,0};clipYaw[0]=clipYaw[1]=0;
            checkingHands=true;raised=false;
            for(int status:{0,1}){
                busyTask=97;simulatedTaskStatus=status;
                const auto loads=clipLoads,clearsBeforePose=subjectClears,tasks=orders;
                expect(custody(Action::Freeze,player,civilian,true)==L"Freeze order issued.");
                compliance.update(civilian,player,compliance.next);
                expect(!compliance.poseTried && clipLoads==loads && subjectClears==clearsBeforePose && orders==tasks);
                busyTask=-1;
                compliance.update(civilian,player,compliance.next);
                expect(compliance.poseTried && clipLoads==loads+1 && custodyClips.dict==CustodyClips::hands);
                compliance.update(civilian,player,compliance.next);
                expect(custodyClips.second==CustodyClips::intro && subjectClears==clearsBeforePose+1 && orders==tasks);
                release();expect(clipLoads==clipDrops);
            }
            puts("Manual Freeze respects an existing task 97, then streams the arrest pose once if the task fails.");
            // Test 27: standing and wall-leaning cellphone scenarios both
            // failed the old single playback read, even with the clip loaded.
            followerPosition={0,1,0,0};
            for(unsigned type:{0x7187f3f7u,0xa98783f1u}){
                const auto exits=scenarioExits,plays=clipStarts,requests=orders;
                ambientScenario=type;inAmbientScenario=true;
                custody(Action::Freeze,player,civilian,true);
                expect(compliance.waitingForScenario && scenarioExits==exits+1);
                compliance.update(civilian,player,compliance.next);
                inAmbientScenario=false;leavingAmbientScenario=true;
                compliance.update(civilian,player,compliance.next);
                expect(!custodyClips.second && clipStarts==plays);
                leavingAmbientScenario=false;
                const auto beginIntro=compliance.next;
                compliance.update(civilian,player,beginIntro);
                expect(!compliance.waitingForScenario && custodyClips.second==CustodyClips::intro);
                secondRole=false;compliance.update(civilian,player,beginIntro+480);
                expect(!custodyClips.seen && orders==requests && !compliance.confirmed);
                secondRole=true;raised=true;
                compliance.update(civilian,player,beginIntro+600);
                expect(custodyClips.seen && compliance.confirmed && clipStarts==plays+1 && orders==requests);
                release();raised=false;
                expect(clipLoads==clipDrops && scenarioExits==exits+1);
            }
            {
                const auto exits=scenarioExits,plays=clipStarts,requests=orders;
                inAmbientScenario=true;
                custody(Action::Freeze,player,civilian,true);
                compliance.update(civilian,player,custodyClips.waitUntil);
                expect(!custodyClips.dict && orders==requests+1 && scenarioExits==exits+1 && clipStarts==plays);
                release();
                custody(Action::Freeze,player,civilian,true);
                busyTask=97;
                compliance.update(civilian,player,compliance.next);
                expect(!custodyClips.dict && orders==requests+1 && clipStarts==plays);
                busyTask=-1;release();
                inAmbientScenario=false;
                custody(Action::Freeze,player,civilian,true);
                expect(!compliance.waitingForScenario && scenarioExits==exits+2);
                release();ambientScenario=0;
            }
            checkingHands=false;
            puts("Ambient Freeze waits for scenario exit, tolerates delayed playback, yields to task 97 and bounds an unresponsive scenario.");
#include "multiple-freeze.inc"
            testClips=clipReady=false;officerPosition=prevOfficer;followerPosition=prevFollower;
            puts("Custody animation payload bytes, dictionary timeout, missing native, streamed surrender and two-role playback checks passed.");
        }
        CallScene scene;
        alive=true; cuffs=false; mission=true;
        vh::runtime.spawnPed=[](uint64_t,Vector3,float,Ped* out)->BOOL{++spawns;*out=civilian;return TRUE;};
        sync(true,"KL-ATM",{},false);
        scene.update(desired,shift,player); expect(!spawns);
        officerPosition={101,0,0,0};
        sync(true,"KL-ATM",{},true);
        scene.update(desired,shift,player); expect(!spawns);
        officerPosition.x=100;
        scene.update(desired,shift,player); scene.update(desired,shift,player);
        officerPosition={};
        expect(spawns==1 && shown==1 && eligible(player,civilian,7.f));
        expect(witnessDistance("KL-ATM").has_value() && !witnessDistance("KL-COLD"));
        officerPosition={8,0,0,0}; blipExists=false;
        scene.update(desired,shift,player);
        expect(witnessDistance("KL-ATM")==8.f && blipExists && spawns==1);
        officerPosition={};
        sync(true,nullptr,{});
        expect(!witnessDistance("KL-ATM"));
        scene.update(desired,shift,player); expect(!alive && !contact.valid());
        alive=true; expect(!eligible(player,civilian,7.f));
        puts("Accepted nearby call shows one contact, permits targeting it, and clears only the spawned contact.");
        puts("Custody transitions, one roll per encounter, cuff confirmation, drag, seat order and jail gating passed.");
        init(nullptr,L".\\");
        // [Custody] ResistancePercent defaults to 20; later fixtures stay deterministic.
        expect(resistance.percent==(std::min)(100u,GetPrivateProfileIntW(L"Custody",L"ResistancePercent",20,L".\\Florinida FR.ini")));
        resistance.percent=0;
        expect(vehicles().size()==2 && vehicles()[1].key==::fleet::montagne.model);
        expect(uniforms().size()>=3 && uniforms().back().key==0);
        expect(nearSite(Workshop,{-2755.483f,-6266.500f,4.684f,0}));
        RoadsideSurvey survey;
        sync(true,"KL-TOW",{},true);
        nearbyList={0,0,1,0,0,car.a,car.b}; mission=false; occupied=-2;
        survey.update(desired,shift,player); survey.update(desired,shift,player);
        expect(!roadsideVehicle()); // Officer's own car.
        officerCar={}; occupied=0;
        survey.update(desired,shift,player); expect(!roadsideVehicle()); // Passenger on board.
        occupied=-2; survey.update(desired,shift,player); expect(!roadsideVehicle());
        padPosition.x=4; survey.update(desired,shift,player); expect(!roadsideVehicle()); // Moving.
        survey.update(desired,shift,player); expect(roadsideVehicle() && roadsideVehicle()->metres==4);
        sync(true,nullptr,{}); survey.update(desired,shift,player);
        expect(!roadsideVehicle() && !survey.blip.id && removedCars==0);
        officerCar=car; nearbyList={}; padPosition={};
        puts("Breakdown survey ignores the officer's car, occupied and moving vehicles, and removes only its map icon.");
        Marker lockerMarker,armoryMarker;
        const Vector3 locker{-2770.943f,-6237.186f,3.827f,0}, armory{-2762.336f,-6227.222f,3.827f,0};
        blipLog.clear();
        updateStationMarker(lockerMarker,Locker,"Police Locker");
        expect(lockerMarker.label=="Police Locker" && distance(blipPosition,locker)<0.001f && nearSite(Locker,locker));
        expect(blipLog=="A"); // no sprite: the style keeps its own colour, no tint or scale
        updateStationMarker(armoryMarker,Armory,"Police Armory");
        expect(armoryMarker.label=="Police Armory" && distance(blipPosition,armory)<0.001f && nearSite(Armory,armory));
        expect(!nearSite(Locker,armory) && !nearSite(Armory,locker));
        Marker pickupMarker;
        blipLog.clear();
        updateStationMarker(pickupMarker,MotorPool,"Police Motor Pool","blip_car");
        const Vector3 pickup{-2767.338f,-6233.175f,3.827f,0}, pad{-2749.557f,-6235.724f,3.661f,0};
        expect(blipExists && blipStyle==0x63B83205 && blipSprite==0x682549AA && distance(blipPosition,pickup)<0.001f);
        // Colour after the sprite (a sprite resets it), then the compact scale.
        expect(blipLog=="ASCZ" && blipTint==0x41DD2EAFu && blipSize==.8f);
        sync(false,nullptr,{}); updateStationMarker(pickupMarker,MotorPool,"Police Motor Pool","blip_car"); expect(blipExists);
        sync(true,nullptr,{});
        vh::runtime.spawn=[](uint64_t model,Vector3 point,float,Vehicle* out)->BOOL{
            spawnedModel=model;padPosition=point;*out=car;return TRUE;
        };
        vh::runtime.wait=[](DWORD){};
        auto request=Request{Action::Spawn,vehicles().at(0).key,shift};
        officerPosition=pad;
        act(request,player); expect(!spawnedModel);
        const int queries=ambientPedQueries;
        for(int i=0;i<6;++i)resolveField(player,shift,{});
        expect(ambientPedQueries==queries);
        officerPosition=pickup; padOccupied=true;
        act(request,player); expect(!spawnedModel);
        padOccupied=false; occupied=-2;
        modelLoaded=false;
        act(request,player); expect(!spawnedModel && modelRequests==1 && modelReleases==1);
        modelLoaded=true;
        expect(vehicles().front().label==L"Key Lento Police Lowline" && request.key==::fleet::marked[0].model);
        fleetPalette=matchPaints({5,1,2,3,4,1,6});
        for(size_t n=0;n<fleetPalette.size();++n)
            expect(!fleetPalette[n].empty() && fleetPalette[n].front().item==n+1);
        expect(fleetPalette[0].size()==2 && fleetPalette[0][1].item==5);
        carPaint=2;rejectWhite=true;paintInstalls=0;
        expect(act(request,player,appearanceReady)==L"Vehicle ready. You are in the driver seat.");
        expect(carPaint==5 && fleetPalette[0].front().item==5 && paintInstalls==3);
        rejectWhite=false;
        expect(installedRim==0x82a28e34 && locks==1 && keysA==1 && keysB==1);
        auto issued=keyDeliveries.front().issued;
        finishFleetKeys(issued+500); expect(locks==1);
        carPaint=2; // Late preset changes an already confirmed white car back to black.
        finishFleetKeys(issued+1000);expect(carPaint==5 && paintInstalls==4);
        finishFleetKeys(issued+4000);expect(carPaint==5 && paintInstalls==4);
        puts("Motor pool rejected tinted white, retried a rejected paint and repaired a late preset reset.");
        expect(locks==3 && keysA==3 && keysB==3 && keyDeliveries.empty() && !sirenMuted);
        expect(kitPresets.back()==::fleet::marked[0].preset && !sirenMuted);
        expect(modelRequests==2 && modelReleases==2);
        expect(spawnedModel==request.key && distance(padPosition,pad)<0.001f && occupied==-1 && seated==player);
        keyDeliveries.push_back({car,issued,0,shift,true});
        const auto previousOfficerCar=officerCar;officerCar=car;
        expect(workshop(Action::Paint,player,2,appearanceReady)==L"Primary paint fitted and confirmed.");
        finishFleetKeys(issued+4000);expect(carPaint==3 && keyDeliveries.empty());
        officerCar=previousOfficerCar;
        puts("Workshop paint overrides pending stock white at delivery.");
        nearbyList={0,0,1,0,0,car.a,car.b};occupied=-2;seated={};carPaint=0;
        const auto writes=paintInstalls;
        expect(act(request,player,appearanceReady).find(L"Station patrol")==0);
        expect(modelRequests==2 && paintInstalls==writes && occupied==-1 && seated==player);
        expect(!stationVehicle(player,pad,::fleet::marked[0]).valid());
        // The list still reports kit 2. Fitted kit 5 must take priority.
        lowlinePartA=0x6a19498du; lowlinePartB=0xd68406e6u;
        observeStationLowline(car);expect(stationPreset==::fleet::alternateLowline);
        lowlinePartA=0x102e7e4eu;expect(!fittedLowlineKit(car));
        lowlinePartB=0xc1bac4f5u;observeStationLowline(car);
        expect(stationPreset==::fleet::marked[0].preset && paintInstalls==writes);
        lowlinePartA=lowlinePartB=0;
        puts("Station Lowline matched two installed parts over a conflicting preset list without repainting.");
        nearbyList={};keyDeliveries.clear();
        padBlocker=pad;padBlocker.y+=2.3f;
        expect(!clearFleetPad(request.key,pad,0.f) && clearFleetPad(request.key,pad,1.57079633f));
        expect(act(request,player,appearanceReady).find(L"Vehicle pad blocked")==0);
        padBlocker.y-=4.3f;expect(!clearFleetPad(request.key,pad,0.f));padBlocker={};
#include "fleet-pad.inc"
        // Both standard models must retain the correct livery and rim when
        // issued with white paint. Never pause patrol logic to repair a late reset.
        occupied=-2;seated={};carPaint=0; // No initial PAINT1 item.
        const auto beforeMontagne=vh::runtime.wait;
        const auto beforeKitQuery=vh::runtime.exists;
        vh::runtime.exists=[](uint64_t id)->BOOL{return id!=patrol::possiblePresets;};
        vh::runtime.wait=[](DWORD ms){
            if(!ms)++setupFrames;
            if(presetCount==1 && setupFrames==presetFrame+3){
                installedLivery=0x95751f71;installedLightMod=0x5603ac09;installedRoof=0xb7ec0dd7;installedRim=0xad78e3e0;
            }
        };
        setupFrames=presetCount=0;
        expect(act({Action::Spawn,::fleet::montagne.model,shift},player,appearanceReady)==L"Vehicle ready. You are in the driver seat.");
        expect(installedLivery==0x3d690294u && installedLightMod==0x7e6c0562u &&
               installedRim==::fleet::stockRim(::fleet::montagne) && carPaint==5);
        expect(spawnedModel==0xab8a9425d879b1c4ull && kitPresets.back()==0xb6213fb3u);
        expect(presetCount==1 && presetFrame>=3 && setupFrames>=presetFrame+3);
        expect(!fitMarkedTrim(car,::fleet::marked[0],appearanceReady) && presetCount==1);
        vh::runtime.wait=beforeMontagne;
        installedLivery=installedRoof=installedRim=0;
        expect(fitMarkedTrim(car,::fleet::montagne,appearanceReady));
        expect(installedLivery==0x3d690294 && installedRoof==0xb7ec0dd7 && installedRim==0xad78e3e0);
        installedRoof=0;acceptRoof=false;
        expect(!fitMarkedTrim(car,::fleet::montagne,appearanceReady));
        acceptRoof=true;installedRoof=::fleet::roofBar;
        vh::runtime.exists=beforeKitQuery;
        offerViceDale=true;installedLivery=0x95751f71;installedLightMod=0x5603ac09;
        const auto beforeKL=presetCount;
        expect(fitMarkedTrim(car,::fleet::montagne,appearanceReady) && presetCount==beforeKL+1);
        expect(installedLivery==0x3d690294 && installedLightMod==0x7e6c0562 && carPaint==5);
        acceptLightMod=false;installedLightMod=0x5603ac09;
        expect(!fitMarkedTrim(car,::fleet::montagne,appearanceReady));
        acceptLightMod=true;acceptMontagneDecal=false;installedLivery=0x95751f71;
        expect(!fitMarkedTrim(car,::fleet::montagne,appearanceReady));
        acceptMontagneDecal=true;offerViceDale=false;
        puts("Trainer Montagne retained B6213FB3, replaced Vice-Dale markings and rejected mismatched lights or decals.");
        auto previousWait=vh::runtime.wait;
        vh::runtime.wait=[](DWORD){throw std::runtime_error("A delivery check blocked the patrol script");};
        issued=keyDeliveries.front().issued;
        finishFleetKeys(issued+1000);
        // Another model's catalog selection cannot replace this car's approved paint.
        std::swap(fleetPalette[0][0],fleetPalette[0][1]);
        carPaint=2;finishFleetKeys(issued+4000);
        std::swap(fleetPalette[0][0],fleetPalette[0][1]);
        expect(carPaint==5 && keyDeliveries.size()==1);
        finishFleetKeys(issued+4500);expect(keyDeliveries.empty());
        {
            // 0.7.0 Test #3: the trainer base left primary 0 (black) on 3 of 3 units and the
            // deferred white never confirmed. Such a unit is now removed, never handed out.
            factoryPaintTest=true;carPaint=0;occupied=-2;seated={};
            vh::runtime.wait=previousWait;
            const auto initialFits=paintInstalls;
            const std::wstring notWhite=L"Game did not confirm patrol white on this Montagne. Request the vehicle again.";
            auto removedBefore=removedCars;
            expect(act({Action::Spawn,::fleet::montagne.model,shift},player,appearanceReady)==notWhite);
            expect(keyDeliveries.empty() && paintInstalls==initialFits && removedCars==removedBefore+1 && seated.a!=player.a);
            factoryPaintTest=false;
            // Station approach, as backup Montagnes verified in 0.6.0: the spawn paint is swapped
            // to 07446F7B and the station parts fitted one by one; no whole-kit preset.
            stationFitTest=true;carPaint=2;occupied=-2;seated={};
            installedLivery=installedRoof=installedRim=installedLightMod=stationSirenFit=installedSpecular=0;
            const auto presetsBefore=presetCount;
            expect(act({Action::Spawn,::fleet::montagne.model,shift},player,appearanceReady)==L"Vehicle ready. You are in the driver seat.");
            expect(presetCount==presetsBefore && paintInstalls==initialFits+1 && carPaint==0x07446f7bu &&
                   installedSpecular==::fleet::stationSpecular && seated.a==player.a);
            expect(installedLivery==::fleet::stationMontagneDecal && installedRim==::fleet::stationRim &&
                   installedRoof==::fleet::roofBar && installedLightMod==::fleet::keyLentoLights && stationSirenFit==0xe98f6ca0u);
            {
                // A preset finishing after seating replaces confirmed equipment, not only the paint.
                const auto seatedWait=vh::runtime.wait;
                vh::runtime.wait=[](DWORD){throw std::runtime_error("A delivery check blocked the patrol script");};
                while(!patrol::result().empty()){}
                expect(keyDeliveries.size()==1 && stationScannerFit==0xbae6a806u);
                const auto handed=keyDeliveries.front();
                const auto handedAt=handed.issued;
                installedLivery=0x95751f71;installedLightMod=0x5603ac09;stationScannerFit=0;
                finishFleetKeys(handedAt+999);expect(installedLivery==0x95751f71u);
                finishFleetKeys(handedAt+1000);
                expect(installedLivery==::fleet::stationMontagneDecal && installedLightMod==::fleet::keyLentoLights &&
                       stationScannerFit==0xbae6a806u);
                installedLivery=0x95751f71; // Again before the last check.
                finishFleetKeys(handedAt+4000);
                expect(installedLivery==::fleet::stationMontagneDecal && keyDeliveries.empty() && patrol::result().empty());
                // The kit refuses the bar: two bounded attempts, then one notice.
                keyDeliveries.push_back(handed);installedRoof=0;acceptRoof=false;
                finishFleetKeys(handedAt+1000);finishFleetKeys(handedAt+1500);
                expect(patrol::result().empty());
                finishFleetKeys(handedAt+4000);expect(keyDeliveries.size()==1);
                finishFleetKeys(handedAt+4500);
                expect(keyDeliveries.empty() && patrol::result()==L"Patrol equipment unconfirmed. Check the vehicle.");
                expect(patrol::result().empty());
                acceptRoof=true;
                // The officer steps out: no write then, or after getting back in.
                keyDeliveries.push_back(handed);occupied=-2;seated={};
                finishFleetKeys(handedAt+1000);
                occupied=-1;seated=player;finishFleetKeys(handedAt+4000);
                expect(!installedRoof && keyDeliveries.empty());
                // Another fleet car was issued.
                keyDeliveries.push_back(handed);lastFleetCar=queuedCar;
                finishFleetKeys(handedAt+1000);
                expect(!installedRoof && keyDeliveries.empty());
                lastFleetCar=car;installedRoof=::fleet::roofBar;
                // A livery chosen in the workshop outranks the delivery check.
                keyDeliveries.push_back(handed);
                const auto carBefore=officerCar;officerCar=car;
                expect(workshop(Action::Livery,player,0,appearanceReady)==L"Equipment fitted.");
                officerCar=carBefore;
                finishFleetKeys(handedAt+1000);finishFleetKeys(handedAt+4000);
                expect(installedLivery==::fleet::montagne.livery && keyDeliveries.empty() && patrol::result().empty());
                vh::runtime.wait=seatedWait;
                puts("Motor pool restored late decal, light and scanner changes, reported a refused bar once and left released cars alone.");
            }
            keyDeliveries.clear();
            // Parts confirm but white never reads back: rejected and removed, not handed out black.
            rejectWhite=true;carPaint=2;occupied=-2;seated={};
            installedLivery=installedRoof=installedRim=installedLightMod=stationSirenFit=installedSpecular=0;
            removedBefore=removedCars;
            expect(act({Action::Spawn,::fleet::montagne.model,shift},player,appearanceReady)==notWhite);
            expect(removedCars==removedBefore+1 && keyDeliveries.empty() && seated.a!=player.a && presetCount==presetsBefore);
            {
                // A fresh Lowline the officer left is not repainted, as on the Montagne.
                rejectWhite=false;carPaint=2;occupied=-2;seated={};
                installedLivery=installedRoof=installedRim=installedLightMod=stationSirenFit=installedSpecular=0;
                expect(act(request,player,appearanceReady)==L"Vehicle ready. You are in the driver seat.");
                expect(spawnedModel==::fleet::marked[0].model && carPaint==::fleet::stationPaint && keyDeliveries.size()==1);
                const auto lowlineAt=keyDeliveries.front().issued;
                const auto lowlineWrites=paintInstalls;
                occupied=-2;seated={};carPaint=2;
                finishFleetKeys(lowlineAt+1000);finishFleetKeys(lowlineAt+4000);
                expect(carPaint==2 && paintInstalls==lowlineWrites && keyDeliveries.empty());
                spawnedModel=::fleet::montagne.model;
                puts("Lowline delivery stopped its paint check once the officer left.");
            }
            {
                // Hamlet issues at its own two bays with the given headings, never a parked or guessed one.
                static float spawnedAt=0;
                const auto spawnBefore=vh::runtime.spawn;const auto officerBefore=officerPosition,padBefore=padPosition;
                vh::runtime.spawn=[](uint64_t model,Vector3 point,float facing,Vehicle* out)->BOOL{
                    spawnedModel=model;padPosition=point;spawnedAt=facing;*out=car;return TRUE;
                };
                agency::selected=agency::hamlet;
                const auto desk=stationArrival().p;
                officerPosition={desk.x,desk.y,desk.z,0};
                const auto fresh=[&]{
                    grangerBase.clear();keyDeliveries.clear();rejectWhite=false;carPaint=2;occupied=-2;seated={};installedBadge=0;
                    installedLivery=installedRoof=installedRim=installedLightMod=stationSirenFit=installedSpecular=0;
                };
                expect(vehicles().size()==2 && uniforms().size()==7); // hat and vest rows
                const Request stanier{Action::Spawn,vehicles()[0].key,shift},granger{Action::Spawn,vehicles()[1].key,shift};
                fresh();
                expect(act(stanier,player,appearanceReady)==L"Vehicle ready. You are in the driver seat.");
                expect(spawnedModel==0xbf0a70c52349c98full && distance(padPosition,spotsOf(agency::hamlet)->bays[0].p)<.001f && spawnedAt==3.028789f);
                expect(installedLivery==0xdec09781u && installedLightMod==0xeceabcd5u && installedRim==0x9f2e474bu &&
                       installedRoof==::fleet::roofBar && carPaint==::fleet::stationPaint);
                for(const auto& [slot,part]: ::fleet::hamlet[0].base)expect(grangerBase[slot]==part);
                expect(grangerBase[0x7057084cu]==0xd59c6ac4u && grangerBase[0x8ac08784u]==0x9d6d6b4cu); // ram bar, rim colour
                fresh();padBlocker=spotsOf(agency::hamlet)->bays[0].p;
                expect(act(stanier,player,appearanceReady)==L"Vehicle ready. You are in the driver seat.");
                expect(distance(padPosition,spotsOf(agency::hamlet)->bays[1].p)<.001f && spawnedAt==3.675466f);
                fresh();spawnedModel=0;padBlocker={};padOccupied=true;
                expect(act(stanier,player,appearanceReady).find(L"Vehicle pad blocked")==0 && !spawnedModel);
                padOccupied=false;
                // The Granger is painted and fitted part by part like the others (its preset came out black).
                const auto based=[](unsigned missing){
                    for(const auto& [slot,part]: ::fleet::hamlet[1].base)if(slot!=patrol::rimSlot && slot!=missing && grangerBase[slot]!=part)return false;
                    return true;
                };
                fresh();kitPresets.back()=0;grangerBase[0x216993eau]=0x216u;grangerBase[0x47f5fa25u]=0x47fu; // a civilian extra: taken off
                expect(act(granger,player,appearanceReady)==L"Vehicle ready. You are in the driver seat.");
                expect(spawnedModel==0x1226efafee3cce80ull && kitPresets.back()!=0xf6263ccau && installedLivery==0xb9bb6f73u &&
                       installedBadge==0xf0e3409fu && installedRim==0x9f2e474bu && installedLightMod==0xeceabcd5u && installedRoof==::fleet::roofBar &&
                       carPaint==::fleet::stationPaint && based(0) &&
                       grangerBase[patrol::Responders::radioSlot]==patrol::Responders::stationRadio && grangerBase[0x7057084cu]==0x1a567caeu && grangerBase[0x8ac08784u]==0x9d6d6b4cu);
                finishFleetKeys(keyDeliveries.front().issued+1000);finishFleetKeys(keyDeliveries.front().issued+4000);
                expect(keyDeliveries.empty() && patrol::result().empty() && installedRoof==::fleet::roofBar && installedLivery==0xb9bb6f73u);
                expect(workshop(Action::LightBar,player,0,appearanceReady)!=L"This vehicle has no roof light bar.");
                // The game refuses the shared roof bar: the car still arrives white and marked.
                fresh();acceptRoof=false;refusedPart=::fleet::roofBar;grangerBase.clear();
                expect(act(granger,player,appearanceReady)==L"Vehicle ready. You are in the driver seat.");
                expect(!installedRoof && installedLivery==0xb9bb6f73u && carPaint==::fleet::stationPaint && based(roofSlot));
                acceptRoof=true;refusedPart=0;
                // The game refuses the police interior: the one it came with goes back in.
                fresh();grangerBase.clear();grangerBase[0x216993eau]=0x216u;refusedPart=0xad3eaeb5u;
                expect(act(granger,player,appearanceReady)==L"Vehicle ready. You are in the driver seat.");
                expect(based(0x216993eau) && grangerBase[0x216993eau]==0x216u);
                refusedPart=0;grangerBase.clear();
                // A parked Hamlet Stanier beside the bays is handed out as it is; one without a police decal is not.
                for(unsigned decal:{0xdec09781u,0x12345678u}){
                    fresh();installedLivery=decal;carPaint=decal==0xdec09781u?0:2;padPosition=spotsOf(agency::hamlet)->bays[1].p;padPosition.y+=12.f;
                    spawnedModel=stanier.key;nearbyList={0,0,1,0,0,car.a,car.b};
                    const auto writesBefore=paintInstalls;
                    const auto reply=act(stanier,player,appearanceReady);
                    expect((reply.find(L"Station patrol vehicle ready")==0)==(decal==0xdec09781u));
                    if(decal==0xdec09781u)expect(paintInstalls==writesBefore && seated==player && installedLivery==decal);
                }
                nearbyList={};
                officerPosition={desk.x+20.f,desk.y,desk.z,0};fresh();spawnedModel=0;
                expect(act(granger,player,appearanceReady)==L"Go to the MotorPool point." && !spawnedModel);
                keyDeliveries.clear();agency::selected=agency::keyLento;
                vh::runtime.spawn=spawnBefore;officerPosition=officerBefore;padPosition=padBefore;padBlocker={};
                spawnedModel=::fleet::montagne.model;
                puts("Hamlet motor pool: both bays and headings, Stanier and Granger kits, blocked bays and distance checked.");
            }
            {
                // Every other department: its own officers, cars and markings, at its own station or Key Lento's.
                const auto officerWas=officerPosition;
                const auto fresh=[&]{
                    grangerBase.clear();keyDeliveries.clear();rejectWhite=false;carPaint=2;occupied=-2;seated={};installedBadge=0;
                    installedLivery=installedRoof=installedRim=installedLightMod=stationSirenFit=stationScannerFit=installedSpecular=0;
                };
                unsigned handedOut=0,withMore=0;
                for(unsigned at=agency::viceCity;at<agency::readyCount;++at){
                    agency::selected=at;
                    officerPosition={sites[MotorPool].p.x,sites[MotorPool].p.y,sites[MotorPool].p.z,0};
                    const auto& home=agency::list[at];
                    expect(home.male && home.female && home.male!=home.female && !home.desk && *home.code && *home.mdc);
                    expect(uniforms()[0].key==home.male && uniforms()[1].label==home.area+std::wstring(L" patrol (F)"));
                    const auto cars=::fleet::units();
                    expect(!cars.empty() && vehicles().size()==cars.size() && &Roadblock::unitTrim()==cars.front());
                    for(const auto* unit:cars){
                        std::map<unsigned,unsigned> slots(unit->base.begin(),unit->base.end());
                        // The Coquette has two seats, no laptop and no lettering: never the department's backup or prisoner car.
                        const bool sports=unit->model==0x96f79e5e3405b7e9ull;
                        const bool bike=unit->bike();
                        expect(sports==!unit->livery && (!(sports || bike) || unit!=cars.front()));
                        expect(slots.count(::fleet::secondLivery) && !slots[::fleet::secondLivery]); // no random civilian design
                        expect(slots.size()==unit->base.size() && slots.count(patrol::liverySlot)==size_t(sports) && (!slots.count(patrol::rimSlot) || slots[patrol::rimSlot]==unit->rim));
                        expect(::fleet::trim(unit->model)==unit);
                        const auto decals=::fleet::liveries(*unit);
                        expect(decals.front()==unit->livery && std::set<unsigned>(decals.begin(),decals.end()).size()==decals.size());
                        withMore+=decals.size()>1;
                        // Every car but the plain old Bison has a laptop the MDC knows how to show.
                        const auto* screen=std::find_if(std::begin(MdcScreen::layouts),std::end(MdcScreen::layouts),[&](const auto& l){return l.model==unit->model;});
                        expect((screen==std::end(MdcScreen::layouts))==(at==agency::watsonBay || sports || bike));
                        if(screen!=std::end(MdcScreen::layouts))
                            expect(slots[MdcScreen::interiorSlot]==screen->interiors[0] && (screen->loose || slots[MdcScreen::laptopSlot]==0x9ccd770eu));
                        const Request take{Action::Spawn,unit->model,shift};
                        fresh();grangerBase[0x41842dc9u]=0x216u; // a civilian extra
                        grangerBase[::fleet::secondLivery]=0x1550aab0u; // and a stripe
                        if(sports)grangerBase[patrol::liverySlot]=0x51ec62afu;
                        expect(act(take,player,appearanceReady)==L"Vehicle ready. You are in the driver seat.");
                        if(ownStation())expect(distance(padPosition,ownStation()->bays[0].p)<.001f);
                        expect(spawnedModel==unit->model && installedLivery==unit->livery && installedLightMod==unit->lights && installedRim==unit->rim);
                        expect(carPaint==unit->paint() && installedSpecular==unit->finish->specular);
                        for(const auto& [slot,part]:unit->base)expect(patrol::fittedSlot(car,slot)==part);
                        finishFleetKeys(keyDeliveries.front().issued+1000);finishFleetKeys(keyDeliveries.front().issued+4000);
                        expect(keyDeliveries.empty() && patrol::result().empty() && carPaint==unit->paint()); // never turned white
                        const auto droveBefore=officerCar;officerCar=car;
                        // The workshop goes through this department's markings only, and back to the first.
                        for(size_t next=1;next<=decals.size() && decals.size()>1;++next){
                            expect(workshop(Action::NextLivery,player,0,appearanceReady)==L"Equipment fitted.");
                            expect(installedLivery==decals[next%decals.size()]);
                        }
                        if(decals.size()==1)expect(workshop(Action::NextLivery,player,0,appearanceReady)==L"This department has one livery for this car.");
                        expect(workshop(Action::Livery,player,0,appearanceReady)==(unit->livery?L"Patrol livery already fitted.":L"The game has no police livery for this car."));
                        expect(wheelKey(*unit)!=wheelKey(::fleet::hamlet[0]) && wheelKey(*unit).size()<24);
                        officerCar=droveBefore;
                        ++handedOut;
                        // Its own lights refused: no factory preset exists to fall back on, so the car goes back.
                        fresh();refusedPart=unit->lights;acceptLightMod=false;
                        {const auto gone=removedCars;const auto presets=presetCount;
                        expect(act(take,player,appearanceReady).find(L"Game did not confirm the factory police kit")==0 && removedCars==gone+1 && presetCount==presets);}
                        refusedPart=0;acceptLightMod=true;
                        if(sports){
                            // A station car without a finish of its own, issued earlier, must not take the Coquette's.
                            fresh();const auto seenWas=Responders::stationSeen;const auto surfaceWas=Responders::stationSurface;
                            Responders::stationSeen=true;Responders::stationSurface={};
                            expect(act(take,player,appearanceReady)==L"Vehicle ready. You are in the driver seat.");
                            expect(patrol::fittedSlot(car,0xc22b0bd3u)==0xfb76ceb1u);
                            Responders::stationSeen=seenWas;Responders::stationSurface=surfaceWas;
                        }
                        if(sports)for(bool police:{true,false}){
                            // The lettering comes off the police one on show, never off somebody's own.
                            fresh();displayCar=queuedCar;displayLights=police?unit->lights:0;nearbyList={0,0,1,0,0,queuedCar.a,queuedCar.b};
                            expect(act(take,player,appearanceReady)==L"Vehicle ready. You are in the driver seat.");
                            expect(patrol::fittedSlot(car,patrol::liverySlot)==(police?displayDecal:0u));
                            displayCar={};nearbyList={};
                        }
                        // One without police equipment is left alone, also where there is no decal to tell it by.
                        if(sports){fresh();padPosition=spotsOf(at)->bays[0].p;nearbyList={0,0,1,0,0,car.a,car.b};
                            expect(!stationVehicle(player,padPosition,*unit,appearanceReady).valid());
                            installedRoof=unit->bar;expect(stationVehicle(player,padPosition,*unit,appearanceReady)==car);nearbyList={};}
                        if(unit->finish==&::fleet::white)continue;
                        // Parked by its officer earlier: handed out again.
                        fresh();installedLivery=unit->livery;installedRoof=unit->bar;
                        {const auto kept=padPosition;const auto lot=sites[MotorPoolSpawn].p;padPosition={lot.x,lot.y+3.f,lot.z,0};nearbyList={0,0,1,0,0,car.a,car.b};
                        // Its decal is the department's own, so it is taken in the colour it stands there in.
                        const Vector3 spot{lot.x,lot.y,lot.z,0};
                        carPaint=2;expect(stationVehicle(player,spot,*unit,appearanceReady)==car);
                        expect(act(take,player,appearanceReady).find(L"Station patrol vehicle ready")==0);nearbyList={};padPosition=kept;}
                        // The Lummox Granger's silver lettering is not the department's gold: that one stays parked.
                        if(unit->livery==0x68d83958u){
                            fresh();installedLivery=0x3b6b781fu;installedRoof=unit->bar;const auto lot=sites[MotorPoolSpawn].p;
                            nearbyList={0,0,1,0,0,car.a,car.b};const auto kept=padPosition;padPosition={lot.x,lot.y+3.f,lot.z,0};
                            expect(!stationVehicle(player,{lot.x,lot.y,lot.z,0},*unit,appearanceReady).valid());padPosition=kept;nearbyList={};
                        }
                        // Its colour refused: never handed out in the one it came with. A motorcycle is: its decal says enough.
                        fresh();rejectWhite=true;const auto goneBefore=removedCars;
                        if(bike){
                            expect(act(take,player,appearanceReady).find(L"Vehicle ready")==0 && removedCars==goneBefore);
                            const auto droveBike=officerCar;officerCar=car;
                            for(auto fixed:{Action::CycleWheels,Action::SaveWheels,Action::Equipment,Action::LightBar})
                                expect(workshop(fixed,player,0,appearanceReady).find(fixed==Action::LightBar?L"no roof light bar":L"motorcycle")!=std::wstring::npos);
                            officerCar=droveBike;continue;
                        }
                        expect(act(take,player,appearanceReady).find(L"Game did not confirm patrol "+std::wstring(unit->finish->name)+L" on this ")==0);
                        expect(removedCars==goneBefore+1 && !seated.valid());
                    }
                }
                expect(withMore==9);
                {
                    // Vice Beach: all six of its bays are set, and each is a workshop.
                    const auto& s=*spotsOf(agency::viceBeach);agency::selected=agency::viceBeach;
                    officerPosition={s.pool.x,s.pool.y,s.pool.z,0};fresh();unsigned open=0;
                    for(const auto& bay:s.bays)open+=surveyed(bay.p) && nearSite(Workshop,bay.p);
                    expect(open==6);
                }
                expect(handedOut==std::size(::fleet::statewide));
                // A player's car came without a licence plate: some police versions leave the plate and its base out.
                for(const auto& unit: ::fleet::statewide)for(const auto& [slot,part]:unit.base)
                    if(slot==0xa239ac32u || slot==0xe6190438u)expect(part);
                // Any other main body leaves a motorcycle invisible.
                for(const auto& unit: ::fleet::statewide)if(unit.bike())
                    expect(std::find(unit.base.begin(),unit.base.end(),std::pair<unsigned,unsigned>{0xd418625eu,0x8d1271c0u})!=unit.base.end());
                officerPosition=officerWas;fresh();agency::selected=agency::keyLento;spawnedModel=::fleet::montagne.model;
                puts("Fifteen departments: officers, uniforms, 39 marked cars, seven motorcycles and their paint checked.");
            }
            // Leave the parts and paint as the old trainer-path case did for the blocks below.
            rejectWhite=false;stationFitTest=false;occupied=-2;seated={};carPaint=0;
            installedLivery=0x3d690294u;installedRoof=::fleet::roofBar;installedLightMod=0x7e6c0562u;
            installedRim=::fleet::stockRim(::fleet::montagne);stationSirenFit=installedSpecular=0;
            puts("Montagne: station fit keeps paint and verifies 07446F7B parts; a black (primary 0) or unwhitened unit is removed, never issued.");
        }
        {
            const auto previousModel=spawnedModel;
            const auto beforeStationWrites=paintInstalls;
            const auto beforeStationKits=presetCount;
            nearbyList={0,0,1,0,0,car.a,car.b};occupied=-2;seated={};carPaint=0;
            padPosition=pickup;padPosition.y+=3.f;
            expect(distance(padPosition,pad)>16.f);
            auto candidate=[&]{return stationVehicle(player,pad,::fleet::montagne,appearanceReady);};
            expect(candidate()==car);
            for(unsigned decal:{0x3d690294u,0xfec0d8cau,0xab9c92fdu,0x8e65deb6u}){
                installedLivery=decal;
                expect(candidate()==car && installedLivery==decal);
            }
            for(unsigned decal:{0x95751f71u,0x02e0f0adu,0x66413f71u}){
                installedLivery=decal;
                expect(!candidate().valid());
            }
            installedLivery=0xfec0d8ca;installedLightMod=0x5603ac09;expect(!candidate().valid());
            installedLightMod=0;expect(candidate()==car);
            spawnedModel=::fleet::marked[0].model;expect(!candidate().valid());
            spawnedModel=0x123456789abcdeffull; // Simulate an unmapped asset, not a spawn ID.
            installedRim=0;expect(!candidate().valid());installedRim=::fleet::stockRim(::fleet::montagne);
            installedRoof=0;expect(!candidate().valid());installedRoof=::fleet::roofBar;
            installedLivery=0;expect(!candidate().valid());installedLivery=::fleet::montagne.livery;
            installedLightMod=0x7e6c0562;installedLivery=0xab9c92fd;
            mission=true;expect(!candidate().valid());mission=false;
            occupied=-1;expect(!candidate().valid());occupied=-2;
            carPaint=2;expect(!candidate().valid());
            carPaint=0x07446f7bu;expect(candidate()==car);carPaint=0;
            padPosition.y+=30.f;expect(!candidate().valid());padPosition.y-=30.f;
            expect(act({Action::Spawn,::fleet::montagne.model,shift},player,appearanceReady).find(L"Station patrol")==0);
            expect(occupied==-1 && seated==player && paintInstalls==beforeStationWrites && presetCount==beforeStationKits);
            expect(installedLivery==0xab9c92fd && installedLightMod==0x7e6c0562);
            expect(keyDeliveries.size()==1 && !keyDeliveries.front().verifyWhite);
            keyDeliveries.clear();nearbyList={};padPosition=pad;spawnedModel=previousModel;carPaint=5;
            puts("Station Montagne retained original finish and checked the complete factory signature near the pickup.");
        }
        keyDeliveries.push_back({car,issued,0,shift,true});
        carPaint=2;finishFleetKeys(issued+1000);
        expect(carPaint==5);
        keyDeliveries.front().verifyWhite=false;carPaint=3;
        finishFleetKeys(issued+1500);finishFleetKeys(issued+4000);
        expect(carPaint==3 && keyDeliveries.empty());
        keyDeliveries.push_back({car,issued,0,shift+1,true});
        finishFleetKeys(issued+4000);expect(carPaint==3 && keyDeliveries.empty());
        keyDeliveries.push_back({car,issued,0,shift,true,1});
        rejectWhite=true;
        finishFleetKeys(issued+4000);expect(carPaint==0);
        finishFleetKeys(issued+4500);expect(carPaint==3 && keyDeliveries.empty());
        rejectWhite=false;
        // Vary frame cadence and late preset writes across the four-second
        // handoff. Run under the no-wait guard to catch any blocking retry.
        std::mt19937 sequence(8012);
        const auto padOrigin=pad;
        for(unsigned scenario=0;scenario<512;++scenario){
            const unsigned preferred=1+(scenario%2)*4;
            const unsigned resetAt=1+sequence()%3799;
            const unsigned manualAt=resetAt+sequence()%300;
            const bool manual=(scenario%3)==0;
            bool resetDone=false,resprayed=false;
            carPaint=preferred;
            keyDeliveries.push_back({car,issued,0,shift,true,preferred});
            for(unsigned elapsed=0;elapsed<=6500;elapsed+=40+sequence()%580){
                if(!resetDone && elapsed>=resetAt){carPaint=2;resetDone=true;}
                if(manual && !resprayed && elapsed>=manualAt){
                    if(!keyDeliveries.empty())keyDeliveries.front().verifyWhite=false;
                    carPaint=3;resprayed=true;
                }
                finishFleetKeys(issued+elapsed);
            }
            expect(keyDeliveries.empty() && carPaint==(manual?3u:preferred));
            const float angle=float(scenario)*6.283185307f/512.f;
            const float bumper=scenario%2?2.25f:-2.05f;
            padBlocker=padOrigin;
            padBlocker.x-=std::sin(angle)*bumper;padBlocker.y+=std::cos(angle)*bumper;
            expect(!clearFleetPad(request.key,padOrigin,angle));
            padBlocker.x+=std::cos(angle)*3.f;padBlocker.y+=std::sin(angle)*3.f;
            expect(clearFleetPad(request.key,padOrigin,angle));
        }
        padBlocker={};
        vh::runtime.wait=previousWait;
        puts("512 delayed preset resets, intermittent resprays and 1,024 rotated pad checks passed without waiting.");
        puts("Montagne and Lowline paint, delayed delivery, no patrol waits, respray and duty isolation passed.");
        seated=civilian; act(request,player,appearanceReady); expect(seated==civilian);
        occupied=-2; seated={}; installedRoof=0; acceptRoof=false;
        const int lowlineRemoved=removedCars; // the rejected black Montagnes above were removed too
        act(request,player,appearanceReady); expect(removedCars==lowlineRemoved+1 && !seated.valid());
        act(request,player); expect(removedCars==lowlineRemoved+2 && !seated.valid());
        acceptRoof=true; acceptPreset=false; sirenMuted=true; installedRoof=::fleet::roofBar;
        act(request,player,appearanceReady); expect(removedCars==lowlineRemoved+3 && !seated.valid() && sirenMuted);
        acceptPreset=true;
        puts("Marked fleet confirms livery and roof and declines incomplete equipment or missing appearance.");
        expect(nearSite(Jail,{-2785.168f,-6253.023f,3.162f,0}));
        PriorityScene incident;
        priorityTest=true; officerPosition={}; occupied=-2; seated={}; cuffs=false;
        vh::runtime.spawnPed=[](uint64_t model,Vector3 spot,float,Ped* out)->BOOL {
            if(model==rejectedActorModel) return FALSE;
            size_t index=createdActors.size();
            expect(index<3); *out={20+index,1}; if(index<2) actorSpots[index]=spot; createdActors.push_back(*out); return TRUE;
        };
        auto startIncident=[&](const char* id) {
            sync(true,id,{},true); createdActors.clear();
            incident.update(desired,shift,player);
        };
        noWalkablePoint=true; noRoad=true;
        startIncident("KL-SHOTS");
        expect(createdActors.empty() && !incident.started);
        officerPosition.x=5;
        incident.retry=0; incident.update(desired,shift,player);
        expect(actorSpots[0].x==0 && incident.started && incident.markers[0].label=="Armed suspect");
        noRoad=false; officerPosition={};
        expect(combatOrders==1 && createdActors.size()==1 && !incidentStatus("KL-SHOTS").finished);
        {
            const auto oldCar=officerCar; const auto oldAim=aimed; const auto oldMission=mission;
            const auto oldPos=officerPosition;
            officerCar={}; aimed={}; mission=true; deadSubject=true; down=civilian;
            for(float offset : {8.f,5.f,4.4f,3.f,1.f,.5f,0.f,1.f,6.f}) {
                officerPosition=actorSpots[0];officerPosition.x+=offset;
                incident.update(desired,shift,player);
                expect(incidentStatus("KL-SHOTS").finished);
                const auto hint=resolveField(player,shift,{});
                expect((hint.action==Action::Coroner)==(offset<=4.5f));
                if(offset<=4.5f)expect(hint.ped==civilian && !hint.native);
            }
            officerPosition=actorSpots[0];aimed=civilian;
            expect(resolveField(player,shift,{}).action==Action::Coroner);
            alive=false;
            incident.update(desired,shift,player);
            expect(resolveField(player,shift,{}).action!=Action::Coroner);
            alive=true; deadSubject=false; mission=oldMission; officerCar=oldCar;aimed=oldAim;officerPosition=oldPos;
            puts("Shots Fired simulation: mission-owned dead subject, walk in/out of 4.5m, targeted, despawn.");
        }
        down=civilian; incident.update(desired,shift,player);
        expect(incidentStatus("KL-SHOTS").finished);
        suspect=civilian; stage=Custody::Cuffed; incident.update(desired,shift,player);
        expect(incidentStatus("KL-SHOTS").detained==1); // injury hid the cuff bit
        suspect={}; stage=Custody::None; down={};
        sync(false,nullptr,{}); incident.update(desired,shift,player);
        noRoad=true;
        officerPosition={-2151.f,-5219.f,4.f,0};
        createdActors.clear();
        sync(true,"KL-SHOTS",{-2151.5f,-5219.f},true);
        incident.update(desired,shift,player);
        expect(incident.started && incident.combatIssued && std::abs(actorSpots[0].z-3.51f)<.01f);
        sync(false,nullptr,{}); incident.update(desired,shift,player);
        noRoad=false; officerPosition={};
        officerPosition.x=301.f;
        auto beforeStreaming=collisionRequests;
        startIncident("KL-SHOTS");
        expect(!incident.started && collisionRequests==beforeStreaming);
        officerPosition.x=300.f; incident.update(desired,shift,player);
        expect(createdActors.empty() && collisionRequests==beforeStreaming+1);
        officerPosition.x=201.f; incident.update(desired,shift,player);
        expect(createdActors.empty());
        officerPosition.x=200.f; incident.update(desired,shift,player);
        expect(incident.started && actorSpots[0].x==7.f && incidentStatus("KL-SHOTS").spawnMetres==200);
        expect(incidentStatus("KL-SHOTS").outstanding==1 && !incident.combatIssued);
        officerPosition.x=151.f; incident.update(desired,shift,player);
        expect(createdActors.size()==1 && !incident.combatIssued);
        officerPosition.x=150.f; incident.update(desired,shift,player);
        expect(createdActors.size()==1 && combatOrders==3 && incidentStatus("KL-SHOTS").spawnMetres==200);
        officerPosition.x=180.f; incident.update(desired,shift,player);
        expect(incident.results[0]==PriorityScene::Result::Escaped);
        // Finish and accept the same call between consecutive script updates.
        // The first call's confirmed actor cannot satisfy the second dispatch.
        const auto firstAssignment=desired.assignment;
        sync(true,nullptr,{});
        sync(true,"KL-SHOTS",{},true);
        expect(desired.assignment!=firstAssignment && !incidentStatus("KL-SHOTS").started);
        officerPosition.x=201.f;
        incident.update(desired,shift,player);
        expect(!incident.started && !incidentPeds[0].valid() && !incidentStatus("KL-SHOTS").started);
        createdActors.clear();
        rejectedActorModel=PriorityScene::models[0];
        officerPosition.x=100; incident.update(desired,shift,player);
        expect(!incident.started && createdActors.empty());
        incident.retry=0; incident.update(desired,shift,player);
        expect(incident.started && createdActors.size()==1);
        rejectedActorModel=0;
        noWalkablePoint=false;
        #include "incident-actors.inc"
        #include "street-life.inc"
        officerPosition.x=151.f;
        startIncident("KL-PURSUIT");
        expect(createdActors.empty() && !incident.started);
        officerPosition.x=150.f; incident.update(desired,shift,player);
        expect(incident.driverWaiting && driveOrders==0 && seated==civilian && occupied==-1);
        officerPosition={};
        occupied=0;incident.update(desired,shift,player);
        expect(incident.driverWaiting && incident.seatMissingSince && !incident.driveIssued && !buffaloLocator.driver.valid() && !driveOrders);
        expect(!takeUnitEvent());
        occupied=-1;
        incident.update(desired,shift,player);
        expect(!incident.driverWaiting && incident.driveIssued && driveOrders==1);
        expect(takeUnitEvent()==UnitEvent::Pursuit && !takeUnitEvent());
        // Looking away from a driver close by, or a car passing between, is not losing them.
        onCamera=false;incident.update(desired,shift,player);
        expect(incident.hadVisual && incident.markers[0].label=="Fleeing driver");
        hasSight=false;incident.update(desired,shift,player);
        expect(incident.hadVisual && incident.markers[0].label=="Fleeing driver");
        onCamera=true;
        actorSpots[0].x=200;incident.sightTime-=4000;buffaloLocator.until-=4000;incident.update(desired,shift,player);
        expect(incident.hadVisual && incident.markers[0].label=="Fleeing driver");
        // Lost: the message and the empty map come at the same moment.
        const auto lastMark=incident.markers[0].markedAt;
        incident.sightTime-=1000;buffaloLocator.until-=1000;incident.update(desired,shift,player);
        expect(!incidentStatus("KL-PURSUIT").finished && !incident.hadVisual && !incident.markers[0].id && lastMark.x!=200.f);
        expect(incident.markers[0].markedAt.x!=200.f);
        hasSight=true;actorSpots[0].x=2; incident.update(desired,shift,player);
        expect(incident.hadVisual && incident.markers[0].label=="Fleeing driver");
        // The marker lasts five seconds after the last sighting and comes back with the next one.
        buffaloLocator.until=GetTickCount64();
        incident.update(desired,shift,player);
        expect(chaseMarked(civilian) && incident.markers[0].id && buffaloLocator.until>GetTickCount64()+4000);
        hasSight=false;buffaloLocator.until=GetTickCount64();
        incident.update(desired,shift,player);
        expect(!incident.markers[0].id);
        hasSight=true;incident.update(desired,shift,player);
        expect(incident.markers[0].id && incident.markers[0].label=="Fleeing driver");
        const auto exitsBefore=passengerExits;
        // Reproduce the divided-road pursuit. Neither a turn, a passing officer,
        // nor streaming another road node should replace the active flight task.
        padPosition.x=2400;actorSpots[0].x=2400;trafficSpeed=18.f;
        incident.update(desired,shift,player);
        expect(incident.hadVisual && incident.flight.missionSpeed==68.f && lastMissionArgument==68.f);
        const unsigned readsAtStart=estimateReads;
        pursuitRoad=true;testTopSpeed=74.f;
        const auto t=GetTickCount64();
        const auto beforeRoutes=unitRouteCount;
        const auto initialCruiseWrites=driveOverrides;
        incident.flight.update(civilian,car,t+5000);
        expect(incident.flight.missionSpeed==68.f && driveOverrides==initialCruiseWrites);
        testHeading+=.4363323f;trafficSpeed=12;
        incident.flight.update(civilian,car,t+5500);
        officerPosition=padPosition;officerPosition.y+=40.f;trafficSpeed=65;
        for(unsigned leg=1;leg<=8;++leg) {
            padPosition.y+=585.f;
            incident.flight.update(civilian,car,t+5500+leg*9000);
        }
        expect(unitRouteCount==beforeRoutes && driveOrders==1 && !incident.flight.takingExit);
        officerPosition={};padPosition.y=0;
        // Test 12 plateau with a slow lead, turn and several kilometres of
        // travel. No FR task replacement, racing settings or speed writes.
        const int caps=cruiseCaps,styles=styleWrites;
        const auto reads=nearCarReads;
        nearbyList={0,0,1,0,0,queuedCar.a,queuedCar.b};queuedAt={0,5.f,0,0};
        trafficSpeed=9.835f;
        for(unsigned i=1;i<=44;++i){
            testHeading+=.13f;
            padPosition.y+=2.46f;
            incident.flight.update(civilian,car,t+80000+i*250);
        }
        expect(nearCarReads==reads && driveOverrides==initialCruiseWrites && cruiseCaps==caps && styleWrites==styles);
        expect(driveOrders==1 && unitRouteCount==beforeRoutes);
        expect(estimateReads==readsAtStart);
        const auto beforeSwap=driveOrders;
        officerCar=fullCar;incident.flight.update(civilian,car,t+91500);
        officerCar={};incident.flight.update(civilian,car,t+92000);
        expect(driveOrders==beforeSwap);
        officerCar=fullCar;
        incident.flight.update(civilian,car,t+92500);incident.flight.update(civilian,car,t+93500);
        expect(driveOrders==beforeSwap+1 && lastMissionArgument==74.f && estimateReads==readsAtStart+1);
        officerCar=car;
        puts("Native mission 8 only. No custom steering, traffic probes, cruise, race or style changes in the plateau replay.");
        const auto initialOrders=driveOrders;
        trafficSpeed=0;
        FlightDrive boxed;
        boxed.start(civilian,car,player,t,0);
        for(unsigned dt=500;dt<=14500;dt+=500) {
            boxed.update(civilian,car,t+dt);
            expect(unitRouteCount==beforeRoutes && driveOverrides==initialCruiseWrites);
        }
        expect(driveOrders==initialOrders+2 && boxed.takingExit && passengerExits==exitsBefore+1);
        nearbyList={};
        puts("Native flight: stationary recovery and boxed-in exit passed.");
        {
            FlightDrive trial;
            trial.officer=player;officerCar={};
            for(float invalid:{0.f,-1.f,std::numeric_limits<float>::infinity(),std::numeric_limits<float>::quiet_NaN()}){
                testTopSpeed=invalid;
                trial.orderFlight(civilian,car,t);
                expect(!trial.threat.valid() && trial.missionSpeed==40.f && lastMissionArgument==40.f);
            }
            testTopSpeed=32.25f;
            trial.orderFlight(civilian,car,t);
            expect(lastMissionArgument==32.25f);
            officerCar=car;
            puts("Native escape speed: stop 59.46, Buffalo 68, retarget 74, slow car 32.25 m/s. Invalid readings used 40.");
        }
        pursuitRoad=false;testTopSpeed=68.f;testHeading=0;
        trafficSpeed=0;trafficCarDriveable=false;incident.flight.disabledSince=GetTickCount64()-4000;incident.update(desired,shift,player);
        expect(incident.flight.takingExit && passengerExits==exitsBefore+2);trafficCarDriveable=true;
        FlightDrive rollover;roofDown=true;
        const auto beforeRollover=driveOrders;
        rollover.update(civilian,car,t+1000);
        expect(!rollover.takingExit && driveOrders==beforeRollover);
        rollover.update(civilian,car,t+4500);
        expect(rollover.takingExit && driveOrders==beforeRollover);roofDown=false;
        {
            const int beforeRecovery=driveOrders;
            FlightDrive stale;
            trafficSpeed=12.f;busyTask=227;simulatedMission=1;
            stale.start(civilian,car,player,t,0);
            for(unsigned dt=2000;dt<=18000;dt+=2000){
                padPosition.y+=24.f;
                stale.update(civilian,car,t+dt);
                expect(driveOrders==beforeRecovery+(dt<8000?1:2));
            }
            simulatedMission=8;stale.update(civilian,car,t+20000);
            expect(!stale.repairedGenericTask);
            nativeFlight=true;simulatedMission=1;
            for(unsigned dt=22000;dt<=30000;dt+=2000){
                padPosition.y+=24.f;stale.update(civilian,car,t+dt);
            }
            expect(driveOrders==beforeRecovery+2);
            nativeFlight=false;busyTask=-1;simulatedMission=8;
            trafficSpeed=0;
            const auto exitCount=passengerExits;
            boxed.update(civilian,car,t+17999);expect(passengerExits==exitCount);
            for(unsigned dt=18000;dt<=24000;dt+=6000)boxed.update(civilian,car,t+dt);
            expect(passengerExits==exitCount+2 && boxed.takingExit);
            boxed.update(civilian,car,t+30000);
            expect(!boxed.takingExit && boxed.officer==player && driveOrders==beforeRecovery+3);
            expect(boxed.restartedAtRest);
            trafficCarDriveable=false;
            for(unsigned dt=31000;dt<=60000;dt+=1000)boxed.update(civilian,car,t+dt);
            expect(boxed.trapped && passengerExits==exitCount+5 && driveOrders==beforeRecovery+3);
            trafficCarDriveable=true;trafficSpeed=1.7f;
            boxed.update(civilian,car,t+66000);
            expect(!boxed.takingExit && driveOrders==beforeRecovery+4);
            trafficSpeed=0;
            puts("Pursuit repaired one displaced mission, resumed at rest, bounded failed exits and recovered after repair.");
        }
        padPosition.x=0;
        for(bool surrender:{true,false}) {
            incident.driveIssued=true; incident.driverSurrenders=surrender; occupied=-2;
            auto previous=surrender?standOrders:flightOrders;
            incident.update(desired,shift,player);
            expect(!incident.driveIssued && (surrender?standOrders:flightOrders)==previous+1);
            expect(bool(incident.surrenderMask&1)==surrender);
            if(surrender) {
                const auto sceneOrders=orders,sceneClears=subjectClears,sceneArrests=arrests;
                actorSpots[0]=officerPosition;
                aimed=civilian;
                act({Action::Freeze,0,shift,civilian,true},player,::fleet::hasAppearance,incident.surrenderMask);
                expect(stage==Custody::Stopped && suspect==civilian && orders==sceneOrders+1 && freezeOwnsTasks);
                checkingHands=true;raised=false;
                expect(compliance.next>GetTickCount64()+1500 && !compliance.extendAt);
                busyTask=97;compliance.next=0;monitor(player);
                expect(orders==sceneOrders+1 && compliance.retries==0);
                busyTask=-1;compliance.next=0;monitor(player);
                expect(compliance.resetPending && orders==sceneOrders+1 && subjectClears==sceneClears+1);
                // The prior clear is asynchronous. A late task 97 can appear
                // while a retry is pending. Either active status must veto it.
                busyTask=97;
                for(int status:{0,1}){
                    simulatedTaskStatus=status;
                    compliance.update(civilian,player,compliance.next);
                    compliance.update(civilian,player,(std::max)(compliance.next,compliance.entryUntil));
                    expect(orders==sceneOrders+1 && subjectClears==sceneClears+1);
                    expect(compliance.resetPending && compliance.retries==0);
                }
                auto latePose=compliance;
                raised=true;latePose.update(civilian,player,latePose.next);
                expect(latePose.confirmed && !latePose.resetPending && orders==sceneOrders+1);
                raised=false;
                busyTask=-1;
                compliance.next=0;monitor(player);
                expect(orders==sceneOrders+2 && compliance.retries==1);
                puts("Task 97: suppressed pending retries for states 0/1, accepted a late pose, retried once at state 7.");
                raised=true;compliance.next=0;monitor(player);expect(compliance.confirmed && !compliance.retries);
                busyTask=97;
                const auto renewalAt=compliance.extendAt;
                const int beforeRenewal=handRenewals;
                compliance.update(civilian,player,renewalAt);
                compliance.update(civilian,player,renewalAt+2500);
                expect(handRenewals==beforeRenewal+1 && orders==sceneOrders+2 && keepingCivilian);
                busyTask=-1;
                const auto renewals=extensions;
                compliance.start(civilian,player,GetTickCount64());
                compliance.next=0;monitor(player);
                expect(extensions==renewals && compliance.confirmed && orders==sceneOrders+2);
                checkingHands=false;
                const int previousRoleChanges=roleChanges;canArrest=true;
                custody(Action::Cuff,player);monitor(player);
                expect(lowerHandsUntil && arrests==sceneArrests);
                lowerHandsUntil=1;monitor(player);
                expect(stage==Custody::Arresting && arrests==sceneArrests+1 && orders==sceneOrders+2 && subjectClears==sceneClears+1);
                expect(extensions==renewals+1 && !keepingCivilian);
                retryArrestAt=1;monitor(player);
                expect(arrestAligned && retryArrestAt && arrests==sceneArrests+1);
                retryArrestAt=1;monitor(player);monitor(player);
                expect(arrests==sceneArrests+2 && !retryArrestAt);
                cuffs=true;arrestPlaying=true;monitor(player);
                expect(stage==Custody::Arresting && !cuffApplied && !(contextFor(player).mask&EscortPrompt));
                custody(Action::Drag,player);expect(stage==Custody::Arresting && !playerEscort.person.valid());
                arrestPlaying=false;monitor(player);expect(stage==Custody::Arresting && settleUntil);
                settleUntil=0;monitor(player);expect(stage==Custody::Cuffed && !cuffApplied);
                expect(canArrest && roleChanges==previousRoleChanges);canArrest=false;
                cuffs=false;reset();aimed=civilian;
                checkingHands=true;raised=false;
                custody(Action::Freeze,player,civilian,true);
                expect(suspect==civilian && stage==Custody::Stopped && keepingCivilian);
                for(int phase=0;phase<5;++phase)compliance.update(civilian,player,compliance.next);
                expect(compliance.reported && compliance.retries==2 && (contextFor(player).mask&FreezePrompt));
                const auto wornOut=orders;
                custody(Action::Freeze,player,civilian,true);
                expect(orders==wornOut+1 && !compliance.reported && !(contextFor(player).mask&FreezePrompt));
                for(int phase=0;phase<5;++phase)compliance.update(civilian,player,compliance.next);
                expect(compliance.reported && compliance.retries==2);
                raised=true;compliance.update(civilian,player,compliance.next);
                expect(compliance.confirmed && !compliance.reported && !compliance.retries);
                raised=false;compliance.update(civilian,player,compliance.next);
                expect(compliance.resetPending);
                release();aimed={};expect(!keepingCivilian);
                checkingHands=false;
                puts("Hands up: timed entry, steady extension, recovered retry budget and unlocked arrest/release passed.");
            } else {
                auto& run=incident.flight.foot;
                nativeFlight=true;
                run.update(civilian,player,run.next);expect(run.observed && flightOrders==previous+1);
                nativeFlight=false;actorSpots[0].x+=4.f;run.update(civilian,player,run.next);
                expect(flightOrders==previous+1);
                for(int i=0;i<4;++i)run.update(civilian,player,run.next);
                expect(flightOrders==previous+3 && run.retries==2);
                run.retries=0;suspect=civilian;run.update(civilian,player,run.next);suspect={};
                expect(flightOrders==previous+3);
                puts("Foot pursuit: kept active and moving tasks, bounded stalled retries and respected custody.");
            }
        }
        // Hiding 60 m away for half a minute is not an escape. From 200 m away it is.
        hasSight=false;actorSpots[0].x=60;
        incident.sightTime=GetTickCount64()-31000; incident.update(desired,shift,player);
        expect(!incidentStatus("KL-PURSUIT").finished);
        actorSpots[0].x=200;
        incident.sightTime=GetTickCount64()-31000; incident.update(desired,shift,player);
        expect(incidentStatus("KL-PURSUIT").finished);
        sync(false,nullptr,{}); incident.update(desired,shift,player);
        hasSight=true;
        // Hit and run: the same scene with its own charge, label and report. The car is not a stolen one.
        occupied=-1;for(auto& spot:actorSpots)spot={};observations.clear();while(takeUnitEvent()){}
        officerPosition={150.f,0,0,0};startIncident("KL-HITRUN");
        expect(incident.driverWaiting && std::wstring_view(incident.instruction).find(L"olen")==std::wstring_view::npos);
        officerPosition={};incident.update(desired,shift,player);
        expect(incident.driveIssued && std::wstring_view(incident.instruction).find(L"olen")==std::wstring_view::npos);
        expect(incident.flight.pendingObservation==((1u<<11)|(1u<<4)));
        sync(false,nullptr,{});incident.update(desired,shift,player);
        for(float z:{14.03f,7.90f})
            expect(PriorityScene::pursuitAnchor({-2151.5f,-5219.f,z,0}).z==PriorityScene::arrowForecourt.z);
        expect(PriorityScene::pursuitAnchor({0,0,8.f,0}).z==8.f);
        // Test 12: no car despite visiting Arrow Gas twice. Simulate a blocked
        // forecourt with a valid lane that the separate point test rejects.
        officerPosition={-2143.64f,-5110.f,3.51f,0};
        pursuitRoad=true; rejectRoadSurface=true; padOccupied=true;
        createdActors.clear();
        sync(true,"KL-PURSUIT",{-2151.5f,-5219.f},true);incident.update(desired,shift,player);
        expect(!incident.started && createdActors.empty() && incident.buffaloAttempts==1);
        padOccupied=false; padBlocker=PriorityScene::arrowForecourt; incident.retry=0;
        incident.update(desired,shift,player);
        expect(incident.started && incident.driverWaiting && seated==civilian);
        expect(distance(padPosition,padBlocker)>4.5f && distance(padPosition,officerPosition)>=8.f);
        sync(false,nullptr,{});incident.update(desired,shift,player);
        expect(incident.buffaloAttempts==0);
        padBlocker={};rejectRoadSurface=false;pursuitRoad=false;
        puts("Buffalo waited for real obstructions, then seated a driver on a valid lane beside a blocked forecourt.");
        // A missing road node beside the measured forecourt must not leave the call empty.
        officerPosition={-2143.64f,-5110.f,3.51f,0}; noRoad=true; createdActors.clear();
        sync(true,"KL-PURSUIT",{-2151.5f,-5219.f},true); incident.update(desired,shift,player);
        expect(incident.started && incident.driverWaiting && occupied==-1 && seated==civilian);
        expect(distance(padPosition,PriorityScene::arrowForecourt)<.1f);
        sync(false,nullptr,{}); incident.update(desired,shift,player);
        noRoad=false;
        #include "stolen-spawn.inc"
        // The mock reuses the previous driver's ID for the first shop actor.
        occupied=-2;seated={};
        officerPosition={150,0,0,0}; officerOutside=true; interior=17;
        startIncident("KL-ALARM"); expect(createdActors.empty() && !incident.started && roomPins==1);
        const auto assignedPlan=incident.storePlan;
        officerPosition.x=101; incident.update(desired,shift,player); expect(createdActors.empty());
        officerPosition.x=100; noWalkablePoint=true; incident.update(desired,shift,player);
        expect(createdActors.empty() && !incident.started);
        Vector3 storeSpot{};
        // The map's store volume also covers its roof. Derive floor level from the lane.
        Vector3 roofAnchor{0,0,6.f,0};
        expect(incident.shopStreetLevel(roofAnchor) && roofAnchor.z==0.f);
        expect(!incident.shopFloor({0,0,6.f,0},roofAnchor,17));
        exteriorSurface=true;
        expect(!incident.storeFloor(roofAnchor,officerPosition,0,storeSpot,[](gps::Position,float& z){z=.25f;return true;}));
        exteriorSurface=false;
        expect(!incident.storeFloor({},officerPosition,0,storeSpot,[](gps::Position,float& z){z=7.f;return true;}));
        expect(incident.storeFloor({},officerPosition,0,storeSpot,[](gps::Position,float& z){z=.25f;return true;}));
        expect(storeSpot.z==.25f && incident.storeInterior==17);
        noWalkablePoint=false; waitingForShopRoom=true; incident.retry=0; incident.update(desired,shift,player);
        expect(createdActors.size()==1 && !incident.started);
        incident.retry=0; incident.update(desired,shift,player);
        expect(createdActors.size()==1 && !incident.started); // Preserve placed actor while streaming the room.
        waitingForShopRoom=false; incident.retry=0; incident.update(desired,shift,player);
        incident.update(desired,shift,player);
        expect(incident.started && createdActors.size()==2 && incidentStatus("KL-ALARM").outstanding==2);
        expect(incidentStatus("KL-ALARM").spawnMetres==100);
        expect(incident.storePlan==assignedPlan);
        expect(!incident.shopContact && !incident.runnerMask && !incident.surrenderMask);
#include "dialogue-store.inc"
        sync(false,nullptr,{}); incident.update(desired,shift,player);
        expect(roomUnpins==1);
        while(!patrol::result().empty()) {}
        interior=0; officerOutside=true; officerPosition={176,0,0,0}; noWalkablePoint=true;
        shopGeometry=true; shopCeiling=false;
        startIncident("KL-ALARM"); expect(!incident.started && createdActors.empty());
        expect(patrol::result().find(L"tracking shop")!=std::wstring::npos);
        expect(patrol::result().find(L"176 m")!=std::wstring::npos && patrol::result().empty());
        officerPosition.x=175; incident.update(desired,shift,player);
        expect(patrol::result().find(L"175 m streaming radius")!=std::wstring::npos);
        officerPosition.x=100; incident.update(desired,shift,player);
        expect(patrol::result().find(L"100 m suspect placement radius")!=std::wstring::npos);
        expect(patrol::result().find(L"ceiling")!=std::wstring::npos);
        incident.retry=0; incident.update(desired,shift,player); expect(patrol::result().empty());
        shopCeiling=true; incident.retry=0; incident.update(desired,shift,player);
        expect(!incident.started && createdActors.empty() && patrol::result().find(L"outdoor")!=std::wstring::npos);
        // The street network may remain unavailable throughout approach. Check room
        // geometry at the officer's height, then wait for the actor's visible flag.
        noRoad=true; storeActorsVisible=false;
        shopWalls=true; incident.retry=0; incident.update(desired,shift,player);
        expect(!incident.started && createdActors.size()==1);
        storeActorsVisible=true; incident.retry=0; incident.update(desired,shift,player);
        expect(incident.started && createdActors.size()==2 && incident.coveredStoreFloor[0] && incident.coveredStoreFloor[1]);
        expect(actorSpots[0].z==0 && actorSpots[1].z==0 && distance(actorSpots[0],actorSpots[1])>=2.f);
        shopOfficerInCar=true;officerPosition.x=42.f;
        incident.update(desired,shift,player);
        expect(!incident.shopContact && incident.clerk.valid() && createdActors.size()==3 && incident.clerkCompliance.next);
        shopOfficerInCar=false;
        puts("Enclosed store without room ID staged its clerk before officer entry.");
        sync(false,nullptr,{}); incident.update(desired,shift,player); shopGeometry=false; noWalkablePoint=false; noRoad=false;
        officerOutside=false; officerPosition={}; interior=0;
        startIncident("KL-ALARM");
        interior=17; incident.retry=0; incident.update(desired,shift,player);
        expect(createdActors.size()==3 && incident.clerk.valid() && incident.started && !incidentStatus("KL-ALARM").finished);
        for(unsigned plan:{0u,1u,2u,2u}) {
            shopWeaponAvailable=plan!=2 || incident.armedMask==0;
            incident.storePlan=plan;incident.runnerMask=incident.surrenderMask=incident.armedMask=0;
            const auto before=flightOrders, beforeCombat=combatOrders, beforeSurrender=standOrders;
            incident.update(desired,shift,player);
            expect(flightOrders==before+1 && incident.runnerMask==(1u<<incident.runnerSlot()));
            const bool resisted=plan==2 && shopWeaponAvailable;
            expect(combatOrders==beforeCombat+int(resisted) && standOrders==beforeSurrender+int(!resisted));
            incident.update(desired,shift,player);expect(flightOrders==before+1 && standOrders==beforeSurrender+int(!resisted));
        }
        shopWeaponAvailable=true;testShopBag=true;
        vh::runtime.spawnObject=[](uint64_t key,Vector3,Object* out)->BOOL{expect(key==ShopBag::model);*out=bagFixture;return TRUE;};
        ShopBag testBag;testBag.give(incidentPeds[0]);expect(testBag.object==bagFixture && bagAttached);
        expect(bagBone==style("SKEL_Spine3"));
        testBag.clear();expect(!testBag.object.valid() && !bagAttached && bagsRemoved==1);
        acceptBagModel=false;testBag.give(incidentPeds[0]);expect(!testBag.object.valid() && bagsRemoved==2);
        acceptBagModel=true;
        unsigned priorPlan=3,bananaCount=0;
        for(unsigned draw=0;draw<10;++draw) {
            const auto plan=PriorityScene::selectStore(draw,priorPlan);
            if(plan==PriorityScene::bananaPlan)++bananaCount;
            else expect(plan<3);
        }
        expect(bananaCount==1);
        expect(PriorityScene::selectStore(0,priorPlan)==PriorityScene::bananaPlan);
        expect(PriorityScene::selectStore(0,priorPlan)==PriorityScene::bananaPlan);
        expectedShopProp=ShopBag::bananaModel;
        vh::runtime.spawnObject=[](uint64_t key,Vector3,Object* out)->BOOL{expect(key==ShopBag::bananaModel);*out=bagFixture;return TRUE;};
        incident.storePlan=PriorityScene::bananaPlan;
        incident.surrenderMask=incident.armedMask=incident.runnerMask=0;
        incident.revealUntil=0;
        incident.loot.give(incidentPeds[0],true);
        expect(bagAttached);
        const auto beforeBanana=standOrders,oldFlights=flightOrders,oldCombat=combatOrders;
        busyTask=106;simulatedTaskStatus=1;
        incident.reactAtShop(1,player,incidentPeds[1]);
        expect(!incident.surrenderMask && standOrders==beforeBanana);
        busyTask=-1;
        incident.update(desired,shift,player);
        expect(incident.revealUntil && incident.surrenderMask==2 && bagAttached);
        incident.revealUntil=1;
        incident.update(desired,shift,player);
        expect(!bagAttached && incident.surrenderMask==3 && !incident.talkableShopMask() && !incident.runnerMask);
        // Test 36: both native orders failed after entering the shop. Each
        // suspect needs a separate clip. Keep the officer's arrest slot free.
        testClips=clipReady=checkingHands=true;raised=false;
        const auto priorLoads=clipLoads, priorStarts=clipStarts;
        auto tickShop=[&]{
            for(auto& state:incident.sceneCompliance)state.next=0;
            incident.update(desired,shift,player);
        };
        busyTask=97;simulatedTaskStatus=1;
        tickShop();
        expect(clipLoads==priorLoads && !incident.talkableShopMask());
        busyTask=106;
        tickShop();
        expect(clipLoads==priorLoads && !incident.talkableShopMask());
        busyTask=-1;
        tickShop();
        expect(IS_PED_ON_FOOT(incidentPeds[0]) && IS_PED_ON_FOOT(incidentPeds[1]));
        expect(clipLoads==priorLoads+2 && !custodyClips.dict && !incident.talkableShopMask());
        tickShop();
        expect(clipStarts==priorStarts+2);
        for(unsigned i=0;i<2;++i){
            auto& pose=incident.shopPoses[i];
            expect(pose.subject==incidentPeds[i] && pose.second==CustodyClips::intro);
            pose.finish=1;
        }
        tickShop();
        expect(clipStarts==priorStarts+4 && !incident.talkableShopMask());
        raised=true;
        incident.sceneCompliance[0].next=0;
        incident.update(desired,shift,player);
        expect(incident.talkableShopMask()==1);
        tickShop();
        expect(incident.talkableShopMask()==3);
        checkingHands=raised=false;
        incident.nextLootAttempt=0;
        incident.update(desired,shift,player);
        expect(!bagAttached && standOrders==beforeBanana+2 && oldFlights==flightOrders && oldCombat==combatOrders);
        // Store contact extends beyond the officer's manual freeze radius.
        // Both a stopped loop and a playing but ineffective loop must recover.
        checkingHands=true;
        const auto oldSpot=actorSpots[1];
        actorSpots[1]=officerPosition;actorSpots[1].x+=9.f;
        auto& storeLoop=incident.shopPoses[1];
        auto& storeOrder=incident.sceneCompliance[1];
        storeLoop.checkAt=1;storeOrder.next=0;
        const auto shopTime=GetTickCount64()+2000;
        storeOrder.update(incidentPeds[1],player,shopTime,storeLoop,true);
        expect(incident.talkableShopMask()==1 && storeLoop.dict && storeOrder.lowWhileRunning);
        storeOrder.update(incidentPeds[1],player,shopTime+1500,storeLoop,true);
        expect(!storeLoop.dict && incident.shopPoses[0].dict && standOrders==beforeBanana+3);
        actorSpots[1]=oldSpot;
        secondRole=false;
        incident.shopPoses[0].checkAt=1;incident.sceneCompliance[0].next=0;
        incident.sceneCompliance[0].update(incidentPeds[0],player,shopTime,incident.shopPoses[0],true);
        expect(!incident.talkableShopMask() && !incident.shopPoses[0].dict && standOrders==beforeBanana+4);
        secondRole=true;
        // Fresh orders for the independent cleanup test below.
        for(size_t i=0;i<2;++i)
            incident.sceneCompliance[i].start(incidentPeds[i],player,GetTickCount64(),false,incident.shopPoses[i]);
        tickShop();
        expect(incident.shopPoses[0].dict && incident.shopPoses[1].dict);
        checkingHands=false;
        incident.loot.clear();expect(bagsRemoved==3);
        expectedShopProp=ShopBag::model;
        puts("24/7 banana: one in ten, stable assignment, reveal, drop, both surrender, no reattachment.");
        testShopBag=false;vh::runtime.spawnObject=nullptr;
        down=createdActors[1]; incident.update(desired,shift,player);
        expect(!incident.shopPoses[1].dict && incident.shopPoses[0].dict);
        expect(!incidentStatus("KL-ALARM").finished && incident.nearCasualty(player));
        cuffs=true; incident.update(desired,shift,player);
        expect(!incident.shopPoses[0].dict && clipDrops==clipLoads);
        testClips=clipReady=false;
        expect(incidentStatus("KL-ALARM").finished && std::wstring(incidentStatus("KL-ALARM").detail)==L"One robber in custody. One down.");
        sync(false,nullptr,{}); incident.update(desired,shift,player);
        expect(!incidentPeds[0].valid() && !incidentPeds[1].valid());
        expect(townStopById("KL-ARROW")==nullptr && !isShopRobbery("KL-ARROW"));
        {
            // Fresh shop actors reuse the preceding mixed outcome's mock handles.
            down={};cuffs=false;
            #include "market-crew.inc"
            const auto* market=townStopById("KL-ALARM");
            constexpr auto entrance=PriorityScene::storefront;
            expect(market && market->destination.x==entrance.x && market->destination.y==entrance.y);
            const auto previousCall=vh::runtime.call;
            const auto previousSpawn=vh::runtime.spawnPed;
            static Vector3 clerkSpot{};
            // The native interior volume can also cover the awning or roof.
            // Simulate a walkable navmesh result beside the single hinged door.
            static Vector3 drift{};
            static float headings[3]{},rayHeight=0;
            constexpr auto center=PriorityScene::marketCenter;
            const Vector3 insideDoor{-2002.95f,-5352.94f,5.23f,0};
            expect(!PriorityScene::insideMarket(entrance) && PriorityScene::insideMarket(insideDoor));
            expect(!PriorityScene::atMarketRole(insideDoor,insideDoor));
            expect(!PriorityScene::insideMarket({-1997.7748f,-5345.1841f,5.23f,0}));
            expect(!PriorityScene::insideMarket({center.x,center.y,9.f,0}));
            vh::runtime.call=[]()->uint64_t*{
                if(current==0x75BE663549E37178ull){
                    Vector3 p{};memcpy(&p,args.data(),sizeof(p));
                    expect(PriorityScene::atMarketRole(p,p));
                    *reinterpret_cast<Vector3*>(args[3])=drift.z?drift:p;ret[0]=1;
                    return ret;
                }
                if(current==0xAEF704E212175383 && shopGeometry && shapeFrom.z!=shapeTo.z) {
                    auto result=call();
                    reinterpret_cast<Vector3*>(args[2])->z=rayHeight+(shapeTo.z>shapeFrom.z?3.f:0.f);
                    return result;
                }
                if(current==0x6C660BB25792A0F9ull && args[0]==22){
                    memcpy(ret,&clerkSpot,sizeof(clerkSpot));return ret;
                }
                return call();
            };
            vh::runtime.spawnPed=[](uint64_t,Vector3 spot,float heading,Ped* out)->BOOL{
                const size_t i=createdActors.size();expect(i<3 && PriorityScene::atMarketRole(spot,spot));
                headings[i]=heading;
                *out={20+i,1};createdActors.push_back(*out);
                if(i==2)clerkSpot=spot;else actorSpots[i]=spot;
                return TRUE;
            };
            noRoad=true;shopGeometry=false;
            const bool priorSight=hasSight;
            hasSight=true;
            for(int mode:{0,1,2}){
                const bool outside=mode!=1,covered=mode==2;
                const int pins=roomPins,unpins=roomUnpins;
                officerPosition=entrance;officerPosition.x+=outside?-34.f:4.f;
                createdActors.clear();interior=0;officerOutside=outside;marketBaysOccupied=true;
                sync(true,market->id,market->destination,true,false,0,2);incident.update(desired,shift,player);
                expect(!incident.started && createdActors.empty() && roomPins==pins);
                expect(incident.counter && distance(*incident.counter,entrance)<.01f);
                expect(incident.storePlan==1 || incident.storePlan==2);
                incident.getawayTest=false;
                incident.storePlan=1;
                marketBaysOccupied=true;
                if(covered) {
                    shopGeometry=shopCeiling=shopWalls=true;
                    rayHeight=center.z+.9f;
                }else {
                    interior=17;
                    drift=outside?entrance:insideDoor;
                }
                incident.retry=incident.nextStream=0;incident.update(desired,shift,player);
                expect(!incident.started && createdActors.empty());
                drift={};rayHeight=center.z;padOccupied=true;
                incident.retry=0;incident.update(desired,shift,player);
                expect(!incident.started && createdActors.empty());
                padOccupied=false;
                incident.retry=0;incident.update(desired,shift,player);
                for(unsigned attempt=1;attempt<PriorityScene::maxCarTries && !incident.started;++attempt){
                    expect(incident.carTries==attempt && createdActors.size()==2);
                    incident.retry=0;incident.update(desired,shift,player);
                }
                expect(incident.storePlan==2 && incident.carTries==PriorityScene::maxCarTries);
                marketBaysOccupied=false;
                expect(incident.shopMarkerUntil && !incident.shopMarkerExpired(incident.shopMarkerUntil-1));
                expect(incident.shopMarkerExpired(incident.shopMarkerUntil));
                padBlocker={};
                expect(incident.started && incident.storeInterior==interior && incident.pinnedRoom==interior && roomPins==pins+!covered);
                expect(createdActors.size()==3 && incident.clerkPlaced);
                const size_t runner=incident.runnerSlot();
                expect(distance(actorSpots[runner],{-2001.0069f,-5348.7108f,5.229f,0})<.01f);
                expect(distance(actorSpots[1-runner],{-2001.653f,-5353.3772f,5.229f,0})<.01f);
                expect(distance(clerkSpot,{-2001.1534f,-5346.6159f,5.229f,0})<.01f);
                expect(std::abs(headings[runner]-.06981f)<.01f && std::abs(headings[2]+3.07178f)<.01f);
                expect(std::sin(headings[1-runner])>.95f);
                if(outside){
                    officerOutside=false;officerPosition=entrance;
                    incident.establishShopContact(player,officerPosition,entrance,100);
                    incident.establishShopContact(player,officerPosition,entrance,2000);
                    expect(!incident.shopContact && !incident.shopSightings);
                    officerPosition=covered?insideDoor:PriorityScene::marketBays[1].point;
                    hasSight=false;
                    incident.establishShopContact(player,officerPosition,entrance,2100);
                    expect(!incident.shopContact);
                    hasSight=true;
                    incident.establishShopContact(player,officerPosition,entrance,4000);
                    expect(incident.shopContact);
                }
                actorSpots[incident.runnerSlot()].x-=10.f;officerPosition.z+=2.f;incident.update(desired,shift,player);
                expect(incident.counter && distance(*incident.counter,entrance)<.01f);
                sync(false,nullptr,{});incident.update(desired,shift,player);
                expect(!incident.counter && !incident.clerk.valid() && roomUnpins==unpins+!covered);
                shopGeometry=false;
            }
            officerOutside=false;noWalkablePoint=false;interior=0;hasSight=priorSight;
            puts("24/7: checked blocked parking, interior roles, forecourt sight and obstructed approach.");
            vh::runtime.call=previousCall;vh::runtime.spawnPed=previousSpawn;noRoad=false;
        }
        priorityTest=false; unitTest=true; unitRouteCount=0; sync(true,nullptr,{});
        alive=true; cuffs=true; aimed=civilian; suspect=civilian; officer=player; stage=Custody::Cuffed;
        interior=0; occupied=-2; acceptRoof=true; officerPosition={}; padOccupied=false;
        serviceDispatches.clear();
#include "transport-kit.inc"
        expect(distance(padPosition,officerPosition)<=70.f && distance(transportUnit.curb,officerPosition)<=28.f);
        expect(pickupSubject==civilian && stage==Custody::Cuffed && unitRouteCount==1);
        // The actual act() pickup path: four refused requests above stayed silent,
        // the one success queued exactly one reply, a duplicate queues none.
        expect(takeServiceDispatch()==Action::Pickup && !takeServiceDispatch());
        expect(act({Action::Pickup,0,shift,civilian,false,{},form},player,appearanceReady).find(L"already assigned")!=std::wstring::npos);
        expect(!takeServiceDispatch());
        transportUnit.update(player,true,shift); expect(stage==Custody::Cuffed);
        padPosition=transportUnit.curb;simulateHandoff=true;
        pickupOfficerPosition=padPosition;pickupPrisonerPosition=padPosition;pickupPrisonerPosition.x+=9.f;
        transportUnit.update(player,true,shift);transportUnit.nextWalk=0;transportUnit.update(player,true,shift);
        expect(toPrisoner==1 && !attached && !pickupPassenger.valid());
        {
            // 0.8.0 R9: the guard takes over from the player's escort, but the prisoner's on-foot flag reads false
            // (Test 27), so the guard cannot start. The ended escort left the prisoner with no hold.
            const auto plCar=officerCar;const auto plGuard=pickupOfficerPosition;
            const int plOrders=escortOrders;
            officerCar={};runnerFootGap=true;pickupOfficerPosition=pickupPrisonerPosition;
            playerEscort={};playerEscort.leader=player;playerEscort.person=civilian;playerEscort.walkingWithPlayer=true;
            stage=Custody::Dragging;cuffedHold={};
            transportUnit.update(player,true,shift);
            expect(stage==Custody::Cuffed && suspect==civilian && pickupSubject==civilian && !playerEscort.person.valid());
            expect(transportUnit.handoff==PickupUnit::Handoff::Collecting && !transportUnit.escort.person.valid() && escortOrders==plOrders);
            expect(cuffedHold.check && cuffedHold.refresh && cuffs);
            runnerFootGap=false;officerCar=plCar;pickupOfficerPosition=plGuard;
        }
        pickupOfficerPosition=pickupPrisonerPosition;transportUnit.update(player,true,shift);
        expect(toTransport==1 && !attached && escortLeader==unitDriver && !pickupPassenger.valid());
        expect(custody(Action::Drag,player).find(L"Transport assigned")!=std::wstring::npos);
        expect(!playerEscort.person.valid() && !(contextFor(player).mask&EscortPrompt));
        // Replay Scene C with the guard still walking and a confirmed
        // stationary follow retry. Exhaustion must return custody, never
        // put a distant prisoner into the van or restage an arrest.
        {
            const auto walking=transportUnit;
            const auto priorSeatWrites=seatWrites,priorRestraintWrites=restraintWrites;
            transportUnit.escort.retries=1;
            transportUnit.escort.sampleAt=GetTickCount64()+500;
            transportUnit.update(player,true,shift);
            expect(transportUnit.handoff==PickupUnit::Handoff::Loading && toGuard==1);
            transportUnit.nextWalk=1;
            transportUnit.update(player,true,shift);
            expect(!transportUnit.car.valid() && !pickupSubject.valid() && !pickupPassenger.valid());
            expect(seatWrites==priorSeatWrites && restraintWrites==priorRestraintWrites && suspect==civilian && cuffs && stage==Custody::Cuffed);
            transportUnit=walking;pickupSubject=civilian;toGuard=0;
        }
        pickupOfficerPosition=padPosition;pickupPrisonerPosition.x-=3.f;transportUnit.update(player,true,shift);
        expect(!pickupPassenger.valid() && transportUnit.escort.active(unitDriver,civilian));
        // The guard reached the van but the cuffed follower is still 6 m
        // away. Do not seat remotely or overwrite the final approach.
        const auto beforeLoad=seatWrites;
        expect(transportUnit.handoff==PickupUnit::Handoff::Loading && toGuard==1);
        transportUnit.escort.sampleAt=0;transportUnit.escort.stalledSince=1;transportUnit.escort.retries=2;
        transportUnit.update(player,true,shift);
        expect(toGuard==1 && seatWrites==beforeLoad && !pickupPassenger.valid() && pickupSubject==civilian);
        // A rejected native seat write must not transfer custody. Repeat
        // the same final step below with an acknowledged seat.
        {
            const auto loading=transportUnit;
            pickupPrisonerPosition=padPosition;ignoreSeatWrite=true;
            transportUnit.update(player,true,shift);
            expect(seatWrites==beforeLoad+1 && !pickupPassenger.valid() && !transportUnit.car.valid());
            expect(suspect==civilian && stage==Custody::Cuffed && cuffs && unitRouteCount==1);
            ignoreSeatWrite=false;transportUnit=loading;pickupSubject=civilian;
        }
        // Cases filed by earlier scenarios (including the seated-prisoner block) stay; transport files exactly two.
        const auto casesBeforeTransport=bookingDb.query("SELECT id FROM cases").size();
        pickupOfficerPosition=padPosition;pickupPrisonerPosition=padPosition;
        {
            // Handed over from a walk, a street prisoner was never claimed and could leave the van.
            const bool clips=testClips;const auto claims=subjectClaims;testClips=true;
            transportUnit.update(player,true,shift);
            expect(subjectClaims==claims+1 && subjectClaimed);
            testClips=clips;subjectClaimed=false;
        }
        expect(stage==Custody::None && pickupPassenger==civilian && seated==civilian && occupied==0 && pickupOfficerOutside && unitRouteCount==1);
#include "pickup-departure.inc"
        transportUnit.update(player,true,shift);transportUnit.update(player,true,shift);
        expect(!pickupOfficerOutside && unitRouteCount==2);simulateHandoff=false;
        padPosition=transportUnit.jailRoad; transportUnit.update(player,true,shift);
        expect(!transportUnit.car.valid() && !pickupPassenger.valid() && !alive);
        expect(!transportUnit.kit.nextCheck && !transportUnit.driver.valid());
        passengers=3;
        expect(takeBooking().has_value() && bookingDb.query("SELECT id FROM cases").size()==casesBeforeTransport+2);
        exerciseResponders();
        exerciseMedicalScene();
#include "dialogue.inc"
#include "radial-targets.inc"
#include "k9.inc"
#include "k9-ops.inc"
#include "escort-grip.inc"
#include "mdc-screen.inc"
#include "station-points.inc"
#include "ride-talk.inc"
#include "evidence.inc"
#include "scene-props.inc"
#include "backup-line.inc"
#include "partner.inc"
        puts("Targeted search and escort, door-side revalidation, pickup dispatch, seat handoff and intake passed.");
        puts("Priority scenes: armed combat, seated fleeing driver, escape, 24/7 interior, no obsolete KL-ARROW call and mixed outcomes passed.");
        puts("Motor pool config, car blip, pickup radius, blocked pad, exact spawn and driver seat passed.");
    } catch(const std::exception& e){puts(e.what());return 1;}
    if(failures)printf("%u failed expectations.\n",failures);
    return failures?1:0;
}
