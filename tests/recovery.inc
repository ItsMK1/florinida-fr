// Compile as C++ with gps.cpp. Exercise the same service request and update methods as the radio.
#include <map>
#include "../patrol.cpp"
#include <stdexcept>
#include <cstdio>

namespace recovery_test {
using namespace patrol;
const Entity me{10,1}, car{11,1}, body{12,1}, rig{13,1}, worker{14,1};
const Entity secondBody{15,1};
bool twoCasualties=false,firstLoaded=false;
int groundCorrections=0;
Entity aimed{},load{},carrier{};
Vector3 rigAt{},workerAt{},rigOffset{},rigAngle{};
const Vector3 origin{20,30,2,0};
Vector3 officerAt=origin;
bool occupied=false,deceased=true,driving=false,allowAttach=true,roadClear=true;
bool paddedBounds=false,spawnInView=false,onFootReady=true,workerVisible=true,workerRendered=true;
bool noDeck=false,wrongRoll=false,deckPending=false,wrongDeckOwner=false,winchPending=false,rejectCarrier=false;
bool enterDuringProbe=false;
Vector3 deckTop{};
constexpr uint64_t burrito=0x6d2e53bdc0867be1ull;
std::array<uint64_t,6> vanKits{0,0,1,0,0,0x557b85f9u};
std::map<unsigned,unsigned> vanParts;
bool rejectDecal=false;
unsigned vanWrites=0;
bool offerTowKit=true,boxRoof=false,steppedBed=false;
bool rejectPreset=false,rejectBed=false,resetBedOnSeat=false;
unsigned fittedBed=0,bedWrites=0;
bool towArm=true,handbrakeOn=false;
unsigned requestedKit=0,deckHits=0;
std::array<uint64_t,8> truckKits{0,0,1,0,0,0x689467feu};
float truckSpeed=0;
float targetSpeed=0;
bool brokenLane=false,truckMarker=false;
bool angledLane=false,oppositeCurb=false,splitFront=false,curvedInbound=false,shortStreet=false;
bool dividedStreet=false,rearCrossStreet=false;
bool noseBlocked=false,bothBlocked=false,tightBay=false,asymmetric=false;
bool wallAtNose=false;
bool vanAhead=false,rearBlocked=false;
bool sparseRoad=false,frontageRoad=false;
bool queuedLane=false,opposingQueue=false;
float gapCenter=0;
bool lotProxy=false,lotOutside=false,lotRoof=false;
unsigned outsideQueries=0;
bool bumperOnly=false;
Vector3 wallPoint{};
unsigned frontChecks=0,rearChecks=0,emptyDepartures=0,keepDriving=0,maskSamples=0;
float visibleRadius=0;
float occupiedRadius=0.f,spawnHeading=0.f;
bool nearbyLaneTraffic=false;
unsigned corrections=0;
unsigned trafficWaits=0;
constexpr float streetHeading=.39269908f; // halfway between 45-degree radial probes
Vector3 markerPosition{};
unsigned markerMoves=0;
std::string markerLog; // A create, S sprite, C colour, Z scale, R remove
unsigned markerColour=0;
float markerScale=0;
float rigHeading=.15f,parkHeading=0,carHeading=6.15f,parkAngle=0;
uint64_t routeModel=0;
int routeStyle=0,navOrders=0;
Vector3 reverseGoal{};
int reverseOrders=0;
Vector3 parkBay{},navGoal{};
int parkOrders=0;
int brakeOrders=0,slowOrders=0;
bool flippedCar=false,missionCar=false,lotNodes=false,nodeOk=true,shoulderOk=false,surfaceOk=false,onRoad=true;
bool rayBlocked=false,missionBody=false,ownedBody=true,samplePeds=true,pedProbe=false;
bool bodyInSeat=false,pendingCapsule=false;
bool missingPeds=false;
unsigned pedProbeCalls=0;
Entity collisionHit{};
unsigned sweeps=0;
unsigned shoulderHits=0,surfaceHits=0,roadQueries=0;
uint64_t truckSubstitution=0,crewSubstitution=0;
int routes=0,departures=0,walks=0,released=0;
uint64_t fleetKey=0,native=0,cells[8]{};
std::array<uint64_t,7> nearby{};
uint64_t unavailableNative=0;
std::vector<uint64_t> args;
void check(bool ok,int line) {if(!ok) throw std::runtime_error("recovery regression at line "+std::to_string(line));}
#define verify(...) check((__VA_ARGS__),__LINE__)
Vector3 rotateXY(Vector3 p,float yaw){
    const float c=std::cos(yaw),s=std::sin(yaw);
    return {c*p.x-s*p.y,s*p.x+c*p.y,p.z,0};
}
float yawOf(uint64_t entity){
    if(entity==rig.a)return rigHeading;
    if(entity==load.a && carrier==rig)return rigHeading+rigAngle.z;
    return entity==car.a?carHeading:0.f;
}
Vector3 spot(uint64_t entity) {
    if(entity==me.a)return officerAt;
    if(entity==load.a && carrier==rig){
        const auto d=rotateXY(rigOffset,rigHeading);
        return {rigAt.x+d.x,rigAt.y+d.y,rigAt.z+d.z,0};
    }
    if(entity==rig.a)return rigAt;
    if(entity==worker.a || (entity==load.a && carrier==worker)) return workerAt;
    return origin;
}
template<class T> T get(size_t i) {T v{};memcpy(&v,args.data()+i,sizeof(v));return v;}
template<class T> void put(T v) {memcpy(cells,&v,sizeof(v));}
uint64_t* run() {
    std::fill(std::begin(cells),std::end(cells),0);
    switch(native) {
        case possiblePresets:
            verify(args[0]==rig.a);
            if(fleetKey==burrito)*reinterpret_cast<uintptr_t*>(args[2])=reinterpret_cast<uintptr_t>(vanKits.data());
            else if(offerTowKit)*reinterpret_cast<uintptr_t*>(args[2])=reinterpret_cast<uintptr_t>(truckKits.data());
            break;
        case applyFactoryPreset:
            if(fleetKey==RecoveryUnit::wrecker && (args[2]==0xc9bd063cu || args[2]==0xabcdu)){
                verify(!driving && args[0]==rig.a);
                requestedKit=unsigned(args[2]);
                if(!rejectPreset)fittedBed=0x1f527e9au;
                break;
            }
            verify(args[0]==rig.a && args[2]==(fleetKey==burrito?0x557b85f9u:0x689467feu));requestedKit=unsigned(args[2]);
            if(fleetKey!=burrito && !rejectPreset)fittedBed=0xe5ad64b7u;
            break;
        case itemSlot:
            if(fleetKey!=burrito){verify(args[0]==fittedBed || args[0]==0xe5ad64b7u || args[0]==0x1f527e9au);cells[0]=0x1c9dd6feu;break;}
            verify(fleetKey==burrito);cells[0]=liverySlot;break;
        case removePart:
            if(fleetKey!=burrito){verify(args[0]==rig.a && args[2]==fittedBed);fittedBed=0;break;}
            verify(fleetKey==burrito && args[0]==rig.a && vanParts[liverySlot]==args[2]);vanParts[liverySlot]=0;break;
        case installPart:{
            if(fleetKey!=burrito){
                verify(args[0]==rig.a && !fittedBed && !driving);
                ++bedWrites;
                if(!rejectBed || args[2]!=0xe5ad64b7u)fittedBed=unsigned(args[2]);
                break;
            }
            verify(fleetKey==burrito && args[0]==rig.a);++vanWrites;
            const auto id=unsigned(args[2]);
            if(id==0x995a7b57u && rejectDecal)break;
            if(id==0x123abc){vanParts[liverySlot]=id;break;}
            bool known=false;
            for(auto& part:RecoveryUnit::countyParts)if(part[1]==id){vanParts[part[0]]=id;known=true;}
            verify(known);break;
        }
        case getPart:
            if(fleetKey==burrito){verify(args[0]==rig.a);cells[0]=vanParts[unsigned(args[2])];break;}
            verify(args[0]==rig.a && args[2]==0x1c9dd6feu);
            cells[0]=resetBedOnSeat && driving?0x68a0f7a2u:fittedBed;break;
        case RecoveryUnit::hasTowArm:
            verify(get<Entity>(0)==rig && fleetKey==RecoveryUnit::wrecker && fittedBed==0x1f527e9au);
            cells[0]=0x123400u|static_cast<unsigned>(towArm);break;
        case 0xD1F0E9882BD42914: cells[0]=(args[0]>=me.a && args[0]<=worker.a) || (twoCasualties && args[0]==secondBody.a);break;
        case 0x6471F11FF69D8A77: put(me);break;
        case 0x6637598F5199C222: *reinterpret_cast<Entity*>(args[1])=aimed;cells[0]=aimed.valid();break;
        case 0x8173B594DC070A03: case 0x05DEF27D30079634:
            if(native==0x8173B594DC070A03 && missingPeds)break;
            nearby[2]=(native==0x8173B594DC070A03 && !samplePeds)?0:1;nearby[5]=native==0x8173B594DC070A03?body.a:car.a;nearby[6]=1;
            *reinterpret_cast<uintptr_t*>(args[2])=reinterpret_cast<uintptr_t>(nearby.data());break;
        case 0x58807E9B3CC54789:
            ++pedProbeCalls;
            if(pedProbe){*reinterpret_cast<Entity*>(args[5])=body;cells[0]=1;}
            break;
        case 0xBE5526B5EF621C25ull:cells[0]=flippedCar;break;
        case 0xB24B442EEC7E6F09:cells[0]=(missionBody && args[0]==body.a) || (missionCar && args[0]==car.a);break;
        case 0x341ECCCD9DD4E67F:cells[0]=ownedBody && args[0]==body.a;break;
        case 0x6C660BB25792A0F9: put(spot(args[0]));break;
        case 0x91D0AAF83DCF226A: put(yawOf(args[0]));break;
        case Responders::headingFromVector:put(std::atan2(-get<float>(0),get<float>(1)));break;
        case TrafficStop::park:
            verify(driving && args.size()==10 && get<Entity>(0)==worker && get<Entity>(2)==rig);
            parkBay=get<Vector3>(4);parkHeading=get<float>(6);parkAngle=get<float>(8);++parkOrders;break;
        case 0x4F1ED7B7E7660CD7: {auto p=spot(args[0]),d=get<Vector3>(2);
            if(carrier==rig && args[0]==car.a && wrongRoll)std::swap(d.x,d.z);
            d=rotateXY(d,yawOf(args[0]));
            p.x+=d.x;p.y+=d.y;p.z+=d.z;put(p);break;}
        case 0xD3651963B68394E5: {auto p=spot(args[0]),d=get<Vector3>(2);d.x-=p.x;d.y-=p.y;d.z-=p.z;put(rotateXY(d,-yawOf(args[0])));break;}
        case 0xA3B96F8F322C9361:cells[0]=lotProxy?389:0;break;
        case 0xAE81DA4D0D6EC694:
            verify(args.size()==2 && std::abs(get<Vector3>(0).z-origin.z-.9f)<.01f);
            ++outsideQueries;cells[0]=lotOutside;break;
        case 0x5CE1AA79C886F927:
            if(args[4]==1 && lotProxy && get<Vector3>(2).z>get<Vector3>(0).z+1.f){
                cells[0]=lotRoof?16:17;
                wallPoint=get<Vector3>(0);wallPoint.z+=1.f;break;
            }
            if(args[4]==1 && wallAtNose){
                const auto from=get<Vector3>(0),to=get<Vector3>(2);
                if(to.y>origin.y+2.5f && from.y<origin.y+2.5f){
                    const float t=(origin.y+2.5f-from.y)/(to.y-from.y);
                    wallPoint={from.x+t*(to.x-from.x),origin.y+2.5f,from.z};cells[0]=16;
                }
            }
            else if(args[4]==2){verify(get<Entity>(5)==car);deckTop=get<Vector3>(0);cells[0]=15;}
            else cells[0]=args[4]==31?14:0;
            break;
        case casualty_query::capsule:
            verify(args[5]==12 && get<Entity>(6)==me && get<float>(4)>1.f);
            cells[0]=collisionHit.valid()?40+ (++sweeps):0;break;
        case 0xAEF704E212175383:
            if(args[0]>40){
                if(pendingCapsule){pendingCapsule=false;cells[0]=1;break;}
                *reinterpret_cast<uint64_t*>(args[1])=1;*reinterpret_cast<Entity*>(args[4])=collisionHit;
            }else if(args[0]==16){
                *reinterpret_cast<uint64_t*>(args[1])=1;
                *reinterpret_cast<Vector3*>(args[2])=wallPoint;
            }else if(args[0]==15){
                if(deckPending){deckPending=false;cells[0]=1;break;}
                if(noDeck){cells[0]=2;break;}
                *reinterpret_cast<uint64_t*>(args[1])=1;
                const int stride=paddedBounds?2:1;
                auto at=reinterpret_cast<float*>(args[2]);auto normal=reinterpret_cast<float*>(args[3]);
                at[0]=deckTop.x;at[stride]=deckTop.y;at[2*stride]=rigAt.z+(boxRoof?1.28f:steppedBed?.46f+.14f*float(deckHits%4):.82f);++deckHits;normal[2*stride]=1.f;
                *reinterpret_cast<Entity*>(args[4])=wrongDeckOwner?car:rig;
            }else if(winchPending){winchPending=false;if(enterDuringProbe)occupied=true;cells[0]=1;break;}
            else *reinterpret_cast<uint64_t*>(args[1])=rayBlocked;
            cells[0]=2;break;
        case 0xE2DA35F466854298:cells[0]=args[0]==body.a && bodyInSeat;break;
        case 0x34DBCCABDC3002B3:
            if(queuedLane){
                auto p=get<Vector3>(0);
                const bool adjacent=p.x>=origin.x+2.f;
                p.x=origin.x+(adjacent?4.f:0.f);
                *reinterpret_cast<Vector3*>(args[2])=p;
                *reinterpret_cast<float*>(args[3])=adjacent && opposingQueue?RecoveryUnit::halfTurn:0.f;
                cells[0]=1;break;
            }
            if(sparseRoad){
                // Open northbound road through the pickup, nodes every 40 m (y = 6 + 40k).
                // frontageRoad: a parallel northbound road 12 m east, nodes at y = 20 + 40k.
                const auto probe=get<Vector3>(0);
                const float k=std::round((probe.y-origin.y-6.f)/40.f);
                Vector3 node{origin.x,origin.y+6.f+k*40.f,origin.z};
                if(frontageRoad){
                    const float j=std::round((probe.y-origin.y-20.f)/40.f);
                    const Vector3 side{origin.x+12.f,origin.y+20.f+j*40.f,origin.z};
                    if(distance(side,probe)<distance(node,probe))node=side;
                }
                *reinterpret_cast<Vector3*>(args[2])=node;
                *reinterpret_cast<float*>(args[3])=0.f;
                cells[0]=1;break;
            }
            if(rearCrossStreet){
                // A road crossing behind the car. The rig arrives at right angles to the bay.
                *reinterpret_cast<Vector3*>(args[2])={get<Vector3>(0).x,origin.y-6.f,origin.z};
                *reinterpret_cast<float*>(args[3])=-RecoveryUnit::halfTurn*.5f;
                cells[0]=1;break;
            }
            if(dividedStreet){
                // Upstream of the intersection the closest lane runs away from the car.
                // Only the parallel lane four metres to its right comes toward the pickup.
                auto probe=get<Vector3>(0);
                const bool split=probe.y<origin.y-30.f;
                const bool inbound=split && probe.x>=origin.x+2.f;
                const bool wrongWay=(split && !inbound) || (brokenLane && probe.y<origin.y-10.f && probe.y>origin.y-45.f);
                probe.x=origin.x+(inbound?4.f:0.f);
                *reinterpret_cast<Vector3*>(args[2])=probe;
                *reinterpret_cast<float*>(args[3])=wrongWay?RecoveryUnit::halfTurn:0.f;
                cells[0]=1;break;
            }
            if(shortStreet && distance(origin,get<Vector3>(0))>=75.f)break;
            if(curvedInbound && distance(origin,get<Vector3>(0))>=75.f && get<Vector3>(0).x<origin.x+30.f)break;
            if(angledLane){
                const auto probe=get<Vector3>(0);
                const Vector3 axis{-std::sin(streetHeading),std::cos(streetHeading),0};
                const float along=(probe.x-origin.x)*axis.x+(probe.y-origin.y)*axis.y;
                *reinterpret_cast<Vector3*>(args[2])=Responders::roadOffset(origin,axis,along);
                *reinterpret_cast<float*>(args[3])=streetHeading;
                cells[0]=!lotNodes || distance(origin,probe)>10.f;break;
            }
            *reinterpret_cast<Vector3*>(args[2])=get<Vector3>(0);
            *reinterpret_cast<float*>(args[3])=((brokenLane && distance(origin,get<Vector3>(0))>10.f &&
                get<Vector3>(0).y<origin.y && distance(origin,get<Vector3>(0))<34.f) ||
                ((oppositeCurb || (splitFront && get<Vector3>(0).y>origin.y)) &&
                 distance(origin,get<Vector3>(0))<=10.f))?3.14159f:0.f;
            cells[0]=nodeOk && (!lotNodes || distance(origin,get<Vector3>(0))>10.f);break;
        case 0x09692FFDAAB262AC:truckMarker=true;markerPosition=get<Vector3>(1);markerLog+='A';cells[0]=99;break;
        case 0xBF7F4C4E327D05E8:cells[0]=truckMarker && args[0]==99;break;
        case 0xF812ADA38B08B2CD:verify(truckMarker && args.size()==3 && args[0]==99 && args[1]==0x682549AAu);markerLog+='S';break;
        case 0xB8122E322D15FD34:
            verify(truckMarker && args.size()==3 && args[0]==99 && args[1]==1);markerColour=unsigned(args[2]);markerLog+='C';cells[0]=1;break;
        case 0x84D05DA82C78BBE9:
            verify(truckMarker && args.size()==2 && args[0]==99);markerScale=get<float>(1);markerLog+='Z';cells[0]=1;break;
        case 0x1DC2B631B0098B0A:
            verify(truckMarker && args.size()==3 && args[0]==99);
            ++markerMoves;markerPosition=get<Vector3>(1);cells[0]=1;break;
        case 0xB8555AB50D3C3625:verify(truckMarker);truckMarker=false;markerLog+='R';break;
        case TrafficStop::roadSide:
            *reinterpret_cast<Vector3*>(args[3])=angledLane ?
                Responders::roadOffset(origin,{-std::sin(streetHeading),std::cos(streetHeading),0},6.f):get<Vector3>(0);
            cells[0]=shoulderOk;if(shoulderOk)++shoulderHits;break;
        case 0x9CE61954D5D63565:
            *reinterpret_cast<float*>(args[2])=origin.z;reinterpret_cast<float*>(args[3])[2]=1.f;
            cells[0]=surfaceOk;if(surfaceOk)++surfaceHits;break;
        case 0x05D67639D16BE4A0: cells[0]=spawnInView || distance(origin,get<Vector3>(0))<visibleRadius;break;
        case 0xBC7CEFEA7DA35C12:{
            const auto at=get<Vector3>(0);
            if(queuedLane && !driving){
                // One 18 m opening in the adjacent lane. Include the radius
                // of each truck footprint probe when testing its boundaries.
                cells[0]=std::abs(at.x-origin.x-4.f)>1.5f ||
                    std::abs(origin.y-at.y-gapCenter)+get<float>(2)>9.f;
                break;
            }
            cells[0]=!roadClear || (occupiedRadius && distance(origin,at)<occupiedRadius);
            if(nearbyLaneTraffic && !driving && get<float>(2)>=3.f)cells[0]=1;
            if(args[6]){
                const auto ignored=get<Entity>(8);
                if(driving)verify(ignored==rig || ignored==car);
                const auto local=rotateXY({at.x-origin.x,at.y-origin.y,0},-carHeading);
                if(ignored!=car){
                    if(local.y>0)++frontChecks;else ++rearChecks;
                    if(bumperOnly && std::abs(local.y)<5.f)cells[0]=1;
                }
                // vanAhead: a parked van starting 13.5 m ahead of the car, in line with it.
                cells[0]|=bothBlocked || (local.y>0 && noseBlocked) || (local.y<0 && rearBlocked) ||
                    (vanAhead && local.y>13.5f && std::abs(local.x)<3.f) ||
                    (tightBay && (local.x<.1f*local.y || local.x>.25f*local.y));
            }else if(driving && fleetKey==RecoveryUnit::wrecker && get<float>(2)==2.1f){
                verify(get<Entity>(8)==rig);
            }else if(driving && fleetKey==RecoveryUnit::wrecker && get<Entity>(8)==rig){
                verify(!args[3] && args[4] && args[5] && !args[6] && !args[7] && !args[10]);
                ++maskSamples;
            }
            break;
        }
        case 0x03AC94F6EDA40B54: cells[0]=onRoad;++roadQueries;break;
        case 0xD21824F5CAB09D98: cells[0]=!rejectCarrier || args[0]!=RecoveryUnit::wrecker;break;
        case 0x292E82253C0F6216: case FleetModel::loaded: cells[0]=1;break;
        case 0x4C80A64DFE011982:cells[0]=args[0]==me.a || (args[0]==worker.a && !driving && onFootReady);break;
        case RecoveryUnit::isVehicle: cells[0]=args[0]==car.a || args[0]==rig.a;break;
        case 0xD225B15A307E896E: case 0x566D8862467FF9E2: cells[0]=args[0]==body.a || args[0]==secondBody.a || args[0]==me.a || args[0]==worker.a;break;
        case 0x18AFB44582A4E077: cells[0]=(args[0]==body.a || args[0]==secondBody.a) && deceased;break;
        case 0x6188D2D66A786EC4: verify(args[0]==worker.a);workerAt.z=origin.z;++groundCorrections;break;
        case 0xEA19D1F9563AA0E3: cells[0]=3;break;
        case 0xB050D415E44AFE9D: cells[0]=255;break;
        case 0x273014C35F437051: cells[0]=args[0]==worker.a && workerRendered;break;
        case 0x805BFB3500369134: cells[0]=args[0]==worker.a && workerVisible;break;
        case 0xB92F63573DF1AF55: verify(get<Entity>(0)==worker && get<Entity>(2)==rig && carrier==rig && !driving);break;
        case modelOf:
            cells[0]=args[0]==rig.a?(truckSubstitution?truckSubstitution:fleetKey):
                args[0]==worker.a?(crewSubstitution?crewSubstitution:fleetKey==RecoveryUnit::coronerVan?Responders::types[2].crew:RecoveryUnit::operatorModel):123;
            break;
        case RecoveryUnit::bounds: {
            const float len=args[0]==fleetKey || args[0]==RecoveryUnit::wrecker?4.6f:2.2f;
            int stride=paddedBounds?2:1;
            float* mn=reinterpret_cast<float*>(args[1]);float* mx=reinterpret_cast<float*>(args[2]);
            mn[0]=-1;mn[stride]=(asymmetric && args[0]!=fleetKey)?-1.7f:-len;
            mn[2*stride]=-.4f;mx[0]=1;mx[stride]=len;mx[2*stride]=1.3f;break;
        }
        case 0x8F49AC9944BF22DD:
            if(int(args[2])==-1 && args[0]==rig.a && driving) put(worker);
            if(int(args[2])==0 && args[0]==car.a && occupied) put(me);
            break;
        case 0x355B131B1FAD3E4E: cells[0]=!driving && args[0]==rig.a;break;
        case 0x61E3F9C208A4F29D: verify(get<Entity>(0)==worker && get<Entity>(2)==rig && int(args[4])==-1);driving=true;break;
        case 0xE5D157829F6B52FE: if(args[0]==worker.a && driving) put(rig);break;
        case 0x5ACC207E04945AEF:put(args[0]==rig.a?truckSpeed:args[0]==car.a?targetSpeed:0.f);break;
        case 0x61CD95DFD9F4170F:verify(args[0]==rig.a);++brakeOrders;break;
        case RecoveryUnit::placeRig:
            verify(get<Entity>(0)==rig && handbrakeOn && truckSpeed<=.35f && !carrier.valid() && args.size()==8);
            rigAt=get<Vector3>(2);++corrections;break;
        case RecoveryUnit::faceRig:
            verify(get<Entity>(0)==rig && handbrakeOn && corrections && args.size()==3);
            rigHeading=get<float>(2);break;
        case PriorityScene::handbrake:verify(args[0]==rig.a);handbrakeOn=args[2]!=0;break;
        case TrafficStop::cruiseSpeed:verify(args[0]==worker.a && get<float>(2)<=4.f);++slowOrders;break;
        case 0x5B6F41FD2C24319E: driving=false;break;
        case RecoveryUnit::walkTo: verify(args[0]==worker.a);++walks;break;
        case 0x9A6288581D5D55D0:
            verify(driving && args.size()==12);routeModel=args[8];routeStyle=get<int>(9);++routes;
            if(get<int>(7)==2){
                verify(get<Entity>(0)==worker && get<Entity>(2)==rig && !handbrakeOn && routeModel==RecoveryUnit::wrecker);
                verify(get<float>(6)==2.f && routeStyle==0x02800002 && get<float>(10)==1.f);
                reverseGoal=get<Vector3>(4);++reverseOrders;
            }
            break;
        case 0xC3101D11E6A5114E:
            verify(driving && args.size()==9 && get<Entity>(0)==worker && get<Entity>(2)==rig &&
                   get<float>(6)>0.f && get<int>(7)==0x104087 && get<float>(8)==1.5f);
            navGoal=get<Vector3>(4);++routes;++navOrders;break;
        case 0x62CC82FFB7FEBD6A:
            verify(driving && get<Entity>(0)==worker && get<Entity>(2)==rig && !handbrakeOn);
            if(carrier==rig)++departures;
            else {verify(!carrier.valid() && fleetKey==RecoveryUnit::wrecker);++emptyDepartures;}
            break;
        case 0xF043FD1068E2C789:
            verify(get<Entity>(0)==worker && args[2] && emptyDepartures>keepDriving);++keepDriving;break;
        case RecoveryUnit::attached: cells[0]=carrier.valid() && get<Entity>(0)==load;break;
        case 0x54F86920946442C7: if(allowAttach) {
            load=get<Entity>(0);carrier=get<Entity>(2);rigOffset=get<Vector3>(5);rigAngle=get<Vector3>(7);
            if(twoCasualties && load==body && carrier==rig)firstLoaded=true;
        } break;
        case 0x6B68FAC1EAB5C3AD: cells[0]=(get<Entity>(0)==load && get<Entity>(2)==carrier) ||
            (twoCasualties && get<Entity>(0)==body && get<Entity>(2)==rig && firstLoaded);break;
        case 0x4071352C9B321629: verify(get<Entity>(0)==load);carrier={};load={};break;
        case RecoveryUnit::releaseEntity: case 0xBE729DC69D64058B: {
            auto* e=reinterpret_cast<Entity*>(args[0]);verify(*e==worker || *e==rig);*e={};++released;break;
        }
        case 0x42E65B68B32C7387: case 0x066C9A3A33F10EBF: case 0x73B58F071DF56F62: verify(false);break;
    }
    return cells;
}
void setup(Entity selected) {
    lotProxy=lotOutside=lotRoof=false;outsideQueries=0;
    bumperOnly=false;
    carHeading=6.15f;parkAngle=0;routeModel=0;routeStyle=navOrders=reverseOrders=0;
    angledLane=oppositeCurb=splitFront=curvedInbound=shortStreet=false;occupiedRadius=spawnHeading=0.f;
    dividedStreet=rearCrossStreet=false;navGoal={};
    noseBlocked=bothBlocked=tightBay=asymmetric=wallAtNose=vanAhead=rearBlocked=false;visibleRadius=0;
    sparseRoad=frontageRoad=false;
    queuedLane=opposingQueue=false;
    frontChecks=rearChecks=emptyDepartures=keepDriving=maskSamples=0;
    brokenLane=truckMarker=false;markerPosition={};markerMoves=0;targetSpeed=0;markerLog.clear();markerColour=0;markerScale=0;
    rigHeading=.15f;parkOrders=0;parkBay={};parkHeading=0;officerAt=origin;
    handbrakeOn=false;corrections=trafficWaits=0;
    twoCasualties=false;firstLoaded=false;groundCorrections=0;spawnInView=false;onFootReady=workerVisible=workerRendered=true;
    aimed=selected;carrier={};load={};occupied=false;deceased=true;driving=false;allowAttach=true;roadClear=true;
    workerAt=rigAt={};routes=departures=walks=released=0;fleetKey=unavailableNative=truckSubstitution=crewSubstitution=0;paddedBounds=false;
    nodeOk=onRoad=true;shoulderOk=surfaceOk=false;shoulderHits=surfaceHits=roadQueries=0;
    truckSpeed=0;brakeOrders=slowOrders=0;rayBlocked=missionBody=pedProbe=enterDuringProbe=false;ownedBody=samplePeds=true;
    vanParts.clear();rejectDecal=false;vanWrites=0;
    fittedBed=0x1f527e9au;towArm=true;bedWrites=0;rejectPreset=rejectBed=resetBedOnSeat=false;
    offerTowKit=true;requestedKit=deckHits=0;steppedBed=boxRoof=noDeck=wrongRoll=deckPending=wrongDeckOwner=winchPending=rejectCarrier=false;
    sweeps=0;collisionHit={};bodyInSeat=pendingCapsule=false;
    patrol::sites[Workshop]={};medicalScene={};patrol::desired={};
    patrol::desired.duty=true;patrol::shift=5;
    vh::runtime.wait=[](DWORD){};
    vh::runtime.begin=[](uint64_t id){native=id;args.clear();};
    vh::runtime.push=[](uint64_t cell){args.push_back(cell);};
    vh::runtime.exists=[](uint64_t id)->BOOL{return id!=unavailableNative;};
    vh::runtime.call=run;
    vh::runtime.spawn=[](uint64_t model,Vector3 point,float heading,Vehicle* out)->BOOL {fleetKey=model;rigAt=point;spawnHeading=heading;*out=rig;return TRUE;};
    vh::runtime.spawnPed=[](uint64_t model,Vector3 point,float,Ped* out)->BOOL {
        verify(model==(fleetKey==RecoveryUnit::coronerVan?Responders::types[2].crew:RecoveryUnit::operatorModel));workerAt=point;*out=worker;return TRUE;
    };
}
void tick(RecoveryUnit& u) {u.nextCheck=0;u.update(me,true,5);}
void serviceCars() {
    for(auto action:{Action::Tow,Action::Flatbed}) {
        setup(car);RecoveryUnit u;paddedBounds=action==Action::Flatbed;
        u.request(action,me,5);verify(u.phase==RecoveryUnit::Phase::Approach && routes==1 && departures==0);
        verify(requestedKit==(action==Action::Tow?0u:0x689467feu));
        verify(fittedBed==(action==Action::Tow?0x1f527e9au:0xe5ad64b7u));
        verify(fleetKey==0x3f0d910b190db6fcull && RecoveryUnit::operatorModel==0x4a2710a23af0756aull);
        tick(u); verify(!carrier.valid());
        rigAt=u.approach;tick(u);
        verify(u.phase==RecoveryUnit::Phase::Winching && !departures && carrier==rig && handbrakeOn);
        verify(deckHits==(action==Action::Flatbed?4u:0u));
        const auto first=rigOffset;
        u.winchTime-=u.winchLength/2;tick(u);
        verify(!departures && distance(first,rigOffset)>.1f && distance(u.loadOffset,rigOffset)>.1f);
        u.winchTime-=u.winchLength;tick(u);
        verify(carrier==rig && load==car && departures==1 && u.phase==RecoveryUnit::Phase::Depart && !handbrakeOn);
        verify((action==Action::Tow?rigOffset.y< -3.f:std::abs(rigOffset.z-1.25f)<.01f) && rigOffset.y<0 && rigAngle.x==0 && rigAngle.y==0 && rigAngle.z==0);
        u.cancel();verify(carrier==rig && released==0);
        tick(u);verify(released==0);
        rigAt.x+=55;tick(u);verify(released==2 && carrier==rig && u.phase==RecoveryUnit::Phase::Idle);
    }
}
void countyVan() {
    setup(body);RecoveryUnit u;
    vanParts[liverySlot]=0x123abc;
    u.request(Action::Coroner,me,5);
    verify(fleetKey==burrito && requestedKit==0x557b85f9u && routes==1 && vanWrites==4);
    verify(vanParts[0x805d8f10]==0x995a7b57 && vanParts[0xf225a922]==0x8f0467fe &&
           vanParts[0x232d2b5f]==0x5eca4156 && vanParts[0x84fc20a8]==0x0da1fcc2);
    vanParts[liverySlot]=0;u.checkVanAt=1;tick(u);
    verify(vanParts[liverySlot]==0x995a7b57 && vanWrites==5);
    u.checkVanAt=1;tick(u);verify(vanWrites==5);u.cancel();
    setup(body);unavailableNative=possiblePresets;vanParts[liverySlot]=0x995a7b57;
    u.request(Action::Coroner,me,5);verify(routes==1 && vanWrites==3 && !requestedKit);u.cancel();
    setup(body);vanParts[liverySlot]=0x123abc;rejectDecal=true;
    u.request(Action::Coroner,me,5);
    for(int i=0;i<3;++i){u.checkVanAt=1;tick(u);}
    verify(vanParts[liverySlot]==0x123abc && !u.checkVanAt && routes==1 && fleetKey==burrito);u.cancel();
    setup(body);truckSubstitution=0x3b0670bea7102573ull;
    u.request(Action::Coroner,me,5);verify(!routes && !vanWrites && released==1);
    verify(Responders::types[2].model==0x3b0670bea7102573ull);
    puts("County Burrito group, streamed decal reset, rejected livery recovery and separate EMS model passed.");
}
void serviceBody() {
    setup(body);RecoveryUnit u;
    deceased=false;u.request(Action::Coroner,me,5);verify(u.phase==RecoveryUnit::Phase::Idle && routes==0);
    deceased=true;u.request(Action::Coroner,me,5);verify(routes==1 && fleetKey==RecoveryUnit::coronerVan);
    rigAt=u.approach;tick(u);verify(!driving && u.phase==RecoveryUnit::Phase::WalkToBody);
    onFootReady=false;tick(u);verify(u.phase==RecoveryUnit::Phase::WalkToBody && !released && !walks);
    onFootReady=true;workerRendered=false;tick(u);verify(!released && !walks);
    workerRendered=true;workerVisible=false;tick(u);verify(!released && !walks);
    workerVisible=true;tick(u);verify(walks==1 && !carrier.valid());
    workerAt=origin;tick(u);verify(walks==2 && carrier==worker && load==body);
    workerAt=rigAt;workerRendered=false;tick(u);verify(carrier==worker && u.carryPaused && !released && !departures);
    workerRendered=true;tick(u);verify(carrier==rig && u.phase==RecoveryUnit::Phase::BoardVan);
    tick(u);verify(!driving && !departures);
    driving=true;tick(u);verify(departures==1);
    rigAt.y+=60;tick(u);verify(released==2 && u.phase==RecoveryUnit::Phase::Idle && carrier==rig);

    setup(body);twoCasualties=true;surfaceOk=true;collisionHit=secondBody;
    u.request(Action::Coroner,me,5);rigAt=u.approach;tick(u);
    workerAt=origin;workerAt.z-=.7f;tick(u);
    verify(groundCorrections==1 && !carrier.valid());
    tick(u);workerAt=rigAt;tick(u);
    verify(u.target==secondBody && u.collected.size()==1 && u.phase==RecoveryUnit::Phase::WalkToBody && !departures);
    workerAt=origin;tick(u);workerAt=rigAt;tick(u);
    verify(u.collected.size()==2 && firstLoaded && carrier==rig && !departures);
    u.lastProgress-=12000;tick(u);verify(driving && !departures);tick(u);verify(departures==1);
    rigAt.y+=60;tick(u);verify(u.phase==RecoveryUnit::Phase::Idle && released==2);
    setup(body);twoCasualties=true;surfaceOk=true;collisionHit=secondBody;
    u.request(Action::Coroner,me,5);rigAt=u.approach;tick(u);
    workerAt=origin;tick(u);workerAt=rigAt;tick(u);
    verify(u.target==secondBody && u.collected.size()==1);
    u.deadline=0;tick(u);verify(u.phase==RecoveryUnit::Phase::BoardVan && u.target==body);
    driving=true;tick(u);verify(departures==1);
}
void cancellations() {
    setup(car);RecoveryUnit u;occupied=true;
    u.request(Action::Tow,me,5);verify(routes==0);occupied=false;
    roadClear=false;u.request(Action::Tow,me,5);verify(routes==0);roadClear=true;
    u.request(Action::Tow,me,5);verify(routes==1);occupied=true;tick(u);verify(!carrier.valid() && released==2);
    occupied=false;driving=false;u.request(Action::Flatbed,me,5);verify(routes==2);
    rigAt=u.approach;allowAttach=false;tick(u);verify(!carrier.valid() && released==4 && departures==0);
    driving=false;u.request(Action::Tow,me,5);u.deadline=0;tick(u);verify(released==6 && !carrier.valid());
    setup(body);u.request(Action::Coroner,me,5);rigAt=u.approach;tick(u);workerAt=origin;tick(u);
    verify(carrier==worker);u.update(me,false,6);verify(!carrier.valid() && released==2 && u.phase==RecoveryUnit::Phase::Idle);
}
void vicinity() {
    setup({});RecoveryUnit u;unavailableNative=RecoveryUnit::walkTo;
    u.request(Action::Tow,me,5);verify(u.target==car && routes==1);
    u.cancel();verify(released==2);
    setup({});unavailableNative=RecoveryUnit::bounds;
    u.request(Action::Coroner,me,5);verify(u.target==body);
    rigAt=u.approach;tick(u);workerAt=origin;tick(u);workerAt=rigAt;tick(u);
    verify(carrier==rig);deceased=false;tick(u);verify(!carrier.valid() && released==2);
    setup(car);unavailableNative=0x09692FFDAAB262ACull;
    u.request(Action::Flatbed,me,5);rigAt=u.approach;tick(u);verify(carrier==rig);
    occupied=true;tick(u);verify(!carrier.valid() && released==2);
}
void substitutions() {
    setup(car);RecoveryUnit u;
    truckSubstitution=0x37bbc46694970469ull; // Wastelander
    verify(u.request(Action::Flatbed,me,5)==L"Recovery vehicle model did not match the request.");
    verify(released==1 && !driving && routes==0 && u.phase==RecoveryUnit::Phase::Idle);
    setup(car);
    // A model from another variation can share its lower 32 bits.
    truckSubstitution=RecoveryUnit::wrecker^(1ull<<43);
    verify(u.request(Action::Tow,me,5)==L"Recovery vehicle model did not match the request.");
    verify(released==1 && !driving && routes==0 && u.phase==RecoveryUnit::Phase::Idle);
    truckSubstitution=0;crewSubstitution=RecoveryUnit::operatorModel^(1ull<<43);
    verify(u.request(Action::Tow,me,5)==L"Recovery operator model did not match the request.");
    verify(released==3 && !driving && routes==0 && u.phase==RecoveryUnit::Phase::Idle);
}
void markedTargets(){
    setup(car);RecoveryUnit u;
    allowFieldInteractions(true);
    const Request press{Action::MarkTowVehicle,0,5,{},true,car,{},true,true};
    const Request search{Action::SearchVehicle,0,5,{},true,car};
    verify(act(search,me).find(L"Vehicle search:")==0);
    aimed=rig;verify(act(search,me).find(L"Vehicle search:")==std::wstring::npos);aimed=car;
    occupied=true;act(press,me);verify(!confirmedTowMark.valid());
    occupied=false;aimed=rig;act(press,me);verify(!confirmedTowMark.valid());
    aimed={};officerAt={origin.x-1.4f,origin.y,origin.z,0};
    const auto door=resolveField(me,5,car);
    verify(door.action==Action::MarkTowVehicle && !door.native);
    aimed=car;verify(!resolveField(me,5,car).native);aimed={};
    currentFieldHint=door;online=true;
    verify(fieldHint().car==car && !fieldHint().native);
    allowFieldInteractions(true,true);grantedTow=door;grantedTow.native=true;
    verify(fieldHint().native);
    // Test 25F. A native completion at an unlocked door must still refer
    // to the original empty vehicle. Recheck both the seat and the target.
    occupied=true;act(press,me);verify(!confirmedTowMark.valid());
    occupied=false;aimed=rig;act(press,me);verify(!confirmedTowMark.valid());
    aimed={};act(press,me);verify(confirmedTowMark==car && recoveryUnit.marked==car);
    confirmedTowMark={};recoveryUnit={};
    allowFieldInteractions(true);grantedTow={};online=false;currentFieldHint={};
    act(press,me);verify(!confirmedTowMark.valid());
    officerAt={origin.x,origin.y-3.f,origin.z,0};
    verify(!resolveField(me,5,car).label);
    officerAt={origin.x,origin.y+3.f,origin.z,0};
    const auto front=resolveField(me,5,car);
    verify(front.action==Action::MarkTowVehicle && front.native && front.car==car);
    verify(front.anchorY>0 && front.anchorZ>0);
    missionCar=true;flippedCar=true;
    verify(!u.markCandidate(me).valid());
    incidentVehicle=car;verify(u.markCandidate(me)==car && resolveField(me,5,car).anchorZ<0.f);
    flippedCar=missionCar=false;incidentVehicle={};
    online=true;currentFieldHint=front;verify(!fieldHint().native);
    grantedTow=front;verify(fieldHint().native);grantedTow={};sendField(fieldHint());
    verify(pending && pending->action==Action::MarkTowVehicle && pending->doorCar==car);
    pending.reset();busy=false;online=false;currentFieldHint={};
    officerAt=origin;
    aimed=car;act(press,me);verify(confirmedTowMark==car && recoveryUnit.marked==car);
    allowFieldInteractions(false);
    occupied=true;
    verify(!resolveField(me,5,car).label);
    occupied=false;
    const auto dispatch=resolveField(me,5,car);verify(dispatch.action==Action::Tow && dispatch.car==car);
    confirmedTowMark=rig;enqueueLocked({Action::Tow,0,5,{},true,dispatch.car,{},true});
    verify(pending && pending->doorCar==car);
    pending.reset();busy=false;confirmedTowMark={};recoveryUnit={};
    allowFieldInteractions(true);aimed={};
    const Request shortcut{Action::MarkTowVehicle,0,5,{},true,car,{},true,false};
    act(shortcut,me);verify(confirmedTowMark==car && recoveryUnit.marked==car);
    allowFieldInteractions(false);aimed=car;confirmedTowMark={};recoveryUnit={};
    occupied=true;verify(u.mark(me,5,car,true).find(L"occupants exit")!=std::wstring::npos && u.marked==car);
    aimed=rig;verify(u.request(Action::Flatbed,me,5).find(L"still occupied")!=std::wstring::npos && u.phase==RecoveryUnit::Phase::Idle);
    occupied=false;u.request(Action::Tow,me,5);verify(u.target==car && u.phase==RecoveryUnit::Phase::Approach);
    u.cancel();setup(car);verify(u.mark(me,5,body,true).find(L"stationary civilian")!=std::wstring::npos && !u.marked.valid());
    verify(u.mark(me,5,car,true).find(L"Vehicle marked")!=std::wstring::npos);u.update(me,false,6);verify(!u.marked.valid());
    setup(body);verify(u.request(Action::Coroner,me,5,car).find(L"Selected body changed")!=std::wstring::npos && !u.unit.valid());
    deceased=true;suspect=body;
    aimed={};
    verify(!u.markCandidate(me,true).valid() && !resolveField(me,5,{},true).label);
    aimed=body;
    verify(resolveField(me,5,{},true).action==Action::Coroner);
    verify(u.bodyAllowed(body,me));suspect={};
}
void roadFallbacks() {
    setup(car);RecoveryUnit u;onRoad=false;unavailableNative=Responders::onRoad;
    u.request(Action::Tow,me,5);verify(routes==1 && roadQueries==0);u.cancel();
    // Test 37 rejected every start as missing or wrong-way. A nearby inbound
    // lane is acceptable only when its heading, route and clearance all pass.
    setup(car);carHeading=0;dividedStreet=true;
    u.request(Action::Tow,me,5);
    verify(routes==1 && rigAt.x==origin.x+4.f && rigAt.y<origin.y-35.f && spawnHeading==0.f && u.target==car);
    u.cancel();
    setup(car);carHeading=0;dividedStreet=true;roadClear=false;
    u.request(Action::Tow,me,5);verify(!routes && !fleetKey);
    setup(car);carHeading=0;dividedStreet=brokenLane=true;
    u.request(Action::Tow,me,5);verify(!routes && !fleetKey);
    for(const auto action:{Action::Tow,Action::Flatbed}){
        setup(car);angledLane=true;
        u.request(action,me,5);
        verify(routes==1 && std::abs(spawnHeading-streetHeading)<.001f && rigAt.y<origin.y);
        u.cancel();
        // The lot has only a shoulder at the destination. Prefer the
        // incoming street's actual heading over a guessed shoulder yaw.
        setup(car);angledLane=lotNodes=shoulderOk=true;
        u.request(action,me,5);
        verify(routes==1 && std::abs(spawnHeading-streetHeading)<.001f && rigAt.y<origin.y);
        u.cancel();lotNodes=false;
        setup(car);angledLane=true;occupiedRadius=75.f;
        u.request(action,me,5);
        verify(routes==1 && distance(origin,rigAt)>=75.f && distance(origin,rigAt)<=95.f);
        u.cancel();
        if(action==Action::Tow){
            setup(car);angledLane=true;occupiedRadius=100.f;
            u.request(action,me,5);
            verify(routes==1 && distance(origin,rigAt)>100.f && distance(origin,rigAt)<=145.f);
            u.cancel();
            setup(car);angledLane=true;occupiedRadius=155.f;
            u.request(action,me,5);verify(!routes && !fleetKey);
            setup(car);angledLane=nearbyLaneTraffic=true;
            u.request(action,me,5);
            verify(routes==1 && fleetKey==RecoveryUnit::wrecker);
            nearbyLaneTraffic=false;u.cancel();
        }
        setup(car);oppositeCurb=true;
        const auto refusal=u.request(action,me,5);verify(!routes && !fleetKey);
        verify(refusal.find(L"No safe truck spawn")==0);
        setup(car);splitFront=true;
        u.request(action,me,5);verify(routes==1 && u.approach.y<origin.y && u.target==car);
        u.cancel();
        setup(car);roadClear=false;
        u.request(action,me,5);verify(!routes && !fleetKey);
        verify(!fleetSamples.empty() && fleetSamples.back().find("Recovery / no truck start / pickup")==0 &&
               fleetSamples.back().find("occupied 0 ")==std::string::npos);
        setup(car);unavailableNative=0x05D67639D16BE4A0ull;
        u.request(action,me,5);verify(!routes && !fleetKey);
        verify(!fleetSamples.empty() && fleetSamples.back()=="Recovery / spawn search / visibility unavailable");
    }
    setup(car);lotNodes=true;
    u.request(Action::Flatbed,me,5);
    verify(routes==1 && distance(origin,u.approach)>8.f && distance(origin,u.approach)<=21.f && distance(u.start,origin)>=35.f);
    u.cancel();lotNodes=false;
    setup(car);nodeOk=false;shoulderOk=true;onRoad=false;
    u.request(Action::Flatbed,me,5);verify(routes==1 && shoulderHits>=2 && roadQueries==0);u.cancel();
    setup(body);nodeOk=false;surfaceOk=true;
    u.request(Action::Coroner,me,5);verify(routes==1 && surfaceHits>=1 && distance(u.start,origin)>=40.f);u.cancel();
    setup(body);spawnInView=true;u.request(Action::Coroner,me,5);verify(!routes && !fleetKey && u.phase==RecoveryUnit::Phase::Idle);
    for(const auto action:{Action::Tow,Action::Flatbed}){
        setup(car);spawnInView=true;u.mark(me,5,car,true);u.request(action,me,5);
        verify(routes==1 && fleetKey && distance(rigAt,origin)>=75.f && distance(rigAt,u.approach)>=75.f &&
               distance(rigAt,origin)<=95.f && rigAt.y<origin.y && u.phase==RecoveryUnit::Phase::Approach);
        u.cancel();
        // Test 33: all nearby nodes are visible. The distant lane bends
        // away from the pickup heading, leaving no straight start.
        setup(car);spawnInView=curvedInbound=true;u.request(action,me,5);
        verify(routes==1 && fleetKey && rigAt.x>=origin.x+30.f && rigAt.y<origin.y &&
               distance(origin,rigAt)>=75.f && distance(origin,rigAt)<=95.f &&
               distance(u.approach,rigAt)>=75.f && distance(u.approach,rigAt)<=95.f);
        u.cancel();
        setup(car);spawnInView=curvedInbound=brokenLane=true;u.request(action,me,5);
        verify(!routes && !fleetKey); // Wrong-way intermediate node on the curved route.
        // Test 33, 18:03:28 UTC: visible lanes with no occupancy or
        // connectivity rejection but no usable distant node at either end.
        setup(car);spawnInView=shortStreet=true;carHeading=0;u.request(action,me,5);
        verify(routes==1 && fleetKey && distance(origin,rigAt)>=45.f && distance(origin,rigAt)<75.f &&
               distance(u.approach,rigAt)>=45.f && distance(officerAt,rigAt)>=45.f && rigAt.y<origin.y);
        verify(std::any_of(fleetSamples.begin(),fleetSamples.end(),[](const auto& line){
            return line.find("Recovery / visible inbound fallback")==0;
        }));
        u.cancel();
        setup(car);spawnInView=shortStreet=brokenLane=true;u.request(action,me,5);
        verify(!routes && !fleetKey);
        // An offscreen start on the alternate curb beats even a cleared
        // distant visible lane on the original (front) approach.
        setup(car);carHeading=0;visibleRadius=89.f;u.request(action,me,5);
        verify(routes==1 && distance(origin,rigAt)>=89.f && u.approach.y<origin.y);u.cancel();
        setup(car);spawnInView=true;nodeOk=false;shoulderOk=true;
        u.request(action,me,5);verify(!routes && !fleetKey);
        setup(car);spawnInView=true;roadClear=false;
        u.request(action,me,5);verify(!routes && !fleetKey);
        setup(car);spawnInView=true;oppositeCurb=true;
        u.request(action,me,5);verify(!routes && !fleetKey);
    }
    setup(car);nodeOk=false;surfaceOk=true;onRoad=false;roadClear=false;
    u.request(Action::Tow,me,5);verify(routes==0 && roadQueries>0);
}
void openRoad(){
    // One geometry consistent with Test 8's alternating occupied and gap
    // counts. The field log did not record actual node spacing.
    auto dispatch=[](bool frontage,float traffic,bool continuous=true){
        setup(car);carHeading=0;sparseRoad=true;frontageRoad=frontage;occupiedRadius=traffic;
        onRoad=continuous;
        fleetSamples.clear(); // capped at 24, so index offsets are unreliable
        RecoveryUnit u;const auto reply=u.request(Action::Tow,me,5);
        if(!routes)verify(reply.find(L"No safe truck spawn")==0 && !fleetKey);
        else{
            verify(std::abs(rigAt.x-origin.x)<.01f && std::abs(rigAt.y-(origin.y-114.f))<.01f && spawnHeading==0.f);
            verify(std::any_of(fleetSamples.begin(),fleetSamples.end(),[](const auto& line){
                return line.find("Recovery / clear inbound lane beyond queued traffic")==0;
            }));
        }
        u.cancel();
        return routes;
    };
    verify(dispatch(false,100.f)==1);
    // A nearer parallel road 12 m east is not the chord: still refused.
    verify(dispatch(true,100.f)==0);
    // Traffic out to 155 m covers every start: still refused.
    verify(dispatch(false,155.f)==0);
    verify(dispatch(false,100.f,false)==0);
    puts("Open road with 40 m node spacing: clear lane beyond traffic used; parallel road and full traffic refused.");
    for(bool opposing:{false,true})for(int at=45;at<=130;++at){
        setup(car);carHeading=0;queuedLane=true;opposingQueue=opposing;gapCenter=float(at);
        RecoveryUnit u;u.request(Action::Tow,me,5);
        if(opposing)verify(!routes && !fleetKey);
        else verify(routes==1 && std::abs(rigAt.x-origin.x-4.f)<.1f &&
                    std::abs(origin.y-rigAt.y-gapCenter)<4.f);
        u.cancel();
    }
    puts("Hook truck found 86/86 openings in the adjacent inbound lane and rejected 86/86 opposing openings.");
}
void parkedRecovery() {
    setup(car);RecoveryUnit u;sites[Workshop]={true,{origin.x,origin.y,origin.z}};
    surfaceOk=true;u.request(Action::Tow,me,5);
    verify(routes==1 && u.target==car && driving && distance(rigAt,origin)>=35.f);
    rigAt=u.approach;
    tick(u);verify(u.phase==RecoveryUnit::Phase::Winching && carrier==rig && !departures);
    verify(std::abs(u.initialYaw+.2831853f)<.001f);
    u.winchTime-=u.winchLength;tick(u);verify(u.phase==RecoveryUnit::Phase::Depart && departures==1);
    setup(car);u={};sites[Workshop]={true,{origin.x,origin.y,origin.z}};surfaceOk=true;
    u.request(Action::Flatbed,me,5);rigAt=u.approach;rayBlocked=true;tick(u);
    verify(!carrier.valid() && u.alignmentRetry && u.phase==RecoveryUnit::Phase::Approach);
    verify(parkOrders==1);rigAt=parkBay;rigHeading=parkHeading;tick(u);
    verify(!carrier.valid() && u.bayRetries==1 && handbrakeOn);
    for(int i=0;i<3;++i){u.nextBayCheck=0;tick(u);}
    verify(!carrier.valid() && u.phase==RecoveryUnit::Phase::Idle && emptyDepartures==1);
    setup(car);u={};sites[Workshop]={true,{origin.x,origin.y,origin.z}};surfaceOk=true;
    u.request(Action::Flatbed,me,5);rigAt=u.approach;tick(u);occupied=true;tick(u);verify(!carrier.valid() && !departures);
    setup(car);u={};surfaceOk=true;u.request(Action::Tow,me,5);
    rigAt=origin;rigAt.y+=20;tick(u);u.lastProgress=0;tick(u);verify(u.redirected && routes==1 && parkOrders==1 && !departures);
    rigAt=parkBay;rigHeading=parkHeading;tick(u);verify(u.phase==RecoveryUnit::Phase::Winching);
}
void rotatedRecovery(){
    for(auto action:{Action::Tow,Action::Flatbed}){
        setup(car);RecoveryUnit u;surfaceOk=true;u.request(action,me,5);
        rigAt=u.approach;rigHeading=3.14159265f;tick(u);
        if(action==Action::Flatbed){
            verify(u.phase==RecoveryUnit::Phase::VerifyLoad && carrier==rig && !parkOrders && !departures);
            tick(u);verify(u.phase==RecoveryUnit::Phase::Depart && departures==1);
            continue;
        }
        verify(!u.alignmentRetry && parkOrders==1 && !carrier.valid());
        rigAt=parkBay;rigHeading=parkHeading+3.14159265f;tick(u);
        verify(u.phase==RecoveryUnit::Phase::Approach && !carrier.valid() && parkOrders==1);
        rigHeading=parkHeading;truckSpeed=2.f;tick(u);
        verify(!brakeOrders && !carrier.valid());
        truckSpeed=0;tick(u);
        verify(parkOrders==1 && reverseOrders==1 && !carrier.valid() && distance(reverseGoal,u.approach)<.01f);
        rigAt=reverseGoal;tick(u);
        verify(u.phase==RecoveryUnit::Phase::Winching && carrier==rig && u.initialOffset.y< -3.f && std::abs(u.initialOffset.x)<.01f);
        u.winchTime-=u.winchLength;tick(u);
        verify(u.phase==RecoveryUnit::Phase::Depart && departures==1 && carrier==rig);
    }
    setup(car);RecoveryUnit u;surfaceOk=true;u.request(Action::Tow,me,5);
    rigAt=u.approach;rigHeading=3.14159265f;tick(u);
    unavailableNative=RecoveryUnit::placeRig;
    verify(parkOrders==1);const auto firstBay=parkBay;u.alignUntil=1;tick(u);
    verify(navOrders==1 && u.rearPickup && !carrier.valid());
    u.alignUntil=1;tick(u);
    verify(parkOrders==2 && distance(firstBay,parkBay)>=3.f && !carrier.valid());
    u.alignUntil=1;tick(u);
    verify(!carrier.valid() && !departures && released==2 && u.phase==RecoveryUnit::Phase::Idle);
}
void missedTurn(){
    for(int scenario=0;scenario<3;++scenario){
        setup(car);roadClear=false;RecoveryUnit u;
        vh::runtime.wait=[](DWORD ms){if(ms==500 && ++trafficWaits==2)roadClear=true;};
        if(scenario==1)vh::runtime.wait=[](DWORD ms){if(ms==500){++trafficWaits;occupied=true;}};
        if(scenario==2)vh::runtime.wait=[](DWORD ms){if(ms==500)++trafficWaits;};
        u.request(Action::Tow,me,5);
        verify(trafficWaits==(scenario==1?1u:2u));
        verify(scenario==0?routes==1 && u.target==car:!fleetKey && !routes);
        if(!scenario)u.cancel();
    }
    for(int scenario=0;scenario<8;++scenario){
        setup(car);RecoveryUnit u;surfaceOk=true;
        u.request(Action::Tow,me,5);
        rigAt=u.approach;rigHeading=3.14159265f;tick(u);
        verify(parkOrders==1 && !corrections && !carrier.valid());
        u.alignUntil=1;truckSpeed=2.1f;tick(u);
        verify(u.correctingHook && handbrakeOn && !corrections && !carrier.valid());
        truckSpeed=0;
        noseBlocked=scenario==1;bothBlocked=scenario==2;occupied=scenario==3;
        tick(u);
        if(bothBlocked){
            verify(!corrections && !carrier.valid() && u.correctingHook);
            u.correctUntil=1;tick(u);
            verify(!corrections && !carrier.valid() && !u.correctingHook && !handbrakeOn);
            u.cancel();continue;
        }
        if(occupied){verify(!corrections && released==2 && !carrier.valid());continue;}
        verify(corrections==1 && !carrier.valid() && u.rearPickup==noseBlocked);
        verify(distance(u.approach,rigAt)<.01f && handbrakeOn);
        if(scenario==4)rigHeading+=3.14159265f;
        if(scenario==5)rayBlocked=true;
        if(scenario==6)winchPending=enterDuringProbe=true;
        if(scenario==7)rigAt.x+=1.6f; // inside the usual lateral winch margin, outside the checked position
        tick(u);
        if(scenario>=4){verify(!carrier.valid() && !departures);u.cancel();continue;}
        verify(u.phase==RecoveryUnit::Phase::Winching && carrier==rig && u.initialOffset.y<0);
        u.winchTime-=u.winchLength;tick(u);
        verify(u.phase==RecoveryUnit::Phase::Depart && departures==1 && carrier==rig && !handbrakeOn);
        rigAt.x+=55;tick(u);
        verify(released==2 && carrier==rig && u.phase==RecoveryUnit::Phase::Idle && corrections==1);
    }
    // Replay the actual missed turn samples at 16:19:45 and 16:21:44 UTC.
    struct Miss {float right,forward,yaw,speed;};
    for(auto miss:{Miss{-7.f,4.4f,2.36f,2.1f},Miss{9.8f,2.7f,-1.62f,2.8f}}){
        for(int angle=0;angle<16;++angle)for(bool frontBlocked:{false,true}){
            setup(car);surfaceOk=true;carHeading=angle*RecoveryUnit::halfTurn/8;
            RecoveryUnit u;u.request(Action::Tow,me,5);
            rigHeading=carHeading+miss.yaw;
            const auto delta=rotateXY({miss.right,miss.forward,0},rigHeading);
            rigAt={origin.x-delta.x,origin.y-delta.y,origin.z+.3f};
            u.redirected=u.turningOut=true;u.parkAttempts=1;u.alignUntil=1;
            u.bayHeading=carHeading;truckSpeed=miss.speed;tick(u);
            verify(u.correctingHook && !corrections && !carrier.valid());
            truckSpeed=0;noseBlocked=frontBlocked;tick(u);
            verify(corrections==1 && !carrier.valid() && u.rearPickup==frontBlocked);
            tick(u);verify(u.phase==RecoveryUnit::Phase::Winching && carrier==rig);
            u.winchTime-=u.winchLength;tick(u);
            verify(u.phase==RecoveryUnit::Phase::Depart && departures==1 && !handbrakeOn);
            rigAt.x+=55;tick(u);
            verify(released==2 && carrier==rig && u.phase==RecoveryUnit::Phase::Idle);
        }
    }
    std::puts("Test #7 missed turns replayed at 16 headings and both ends, 64 simulated loaded departures.");
}
void approachRecovery(){
    // Test #8. A nearby interior proxy overlapped every level bay at
    // the roadside lot. Verify both classifications and a low overhang.
    for(int scenario=0;scenario<5;++scenario){
        setup(car);surfaceOk=true;
        RecoveryUnit u;u.request(Action::Tow,me,5);
        lotProxy=true;lotOutside=scenario!=1;lotRoof=scenario==2;
        if(scenario==3)unavailableNative=0xAE81DA4D0D6EC694ull;
        if(scenario==4)bothBlocked=true;
        Vector3 bay{};float heading=0;
        verify(u.loadingSpot(me,RecoveryUnit::wrecker,bay,heading)==(scenario==0));
        verify(outsideQueries || scenario==3);
        u.cancel();
    }
    // Truck-local offsets. The log did not record the parked car's yaw.
    for(auto offset:{Vector3{25.8f,3.3f,.2f},Vector3{25.8f,3.4f,-.7f},Vector3{23.4f,-3.6f,-.7f}}){
        for(int angle=0;angle<16;++angle){
            setup(car);surfaceOk=true;carHeading=angle*RecoveryUnit::halfTurn/8;
            RecoveryUnit lot;lot.request(Action::Tow,me,5);
            rigHeading=0;rigAt={origin.x-offset.x,origin.y-offset.y,origin.z-offset.z};
            lotProxy=lotOutside=true;truckSpeed=0;tick(lot);
            lot.stationarySince-=4000;tick(lot);
            verify(corrections==1 && !carrier.valid() && !lot.approachRetries);
            tick(lot);verify(lot.phase==RecoveryUnit::Phase::Winching && carrier==rig);
            lot.winchTime-=lot.winchLength;tick(lot);
            verify(lot.phase==RecoveryUnit::Phase::Depart && departures==1);
            lot.cancel();
        }
    }
    std::puts("Test #8 exterior lot, roof, interior, missing collision check, obstruction and stopped approach covered.");
    // Test 33: two reroutes in 19 seconds, then a 171 s pause. Resuming
    // must neither consume the 120 s deadline nor trigger a third reroute.
    for(auto action:{Action::Tow,Action::Flatbed}){
        setup(car);RecoveryUnit paused;surfaceOk=true;
        paused.request(action,me,5);
        auto wall=paused.routeIssued;
        auto sample=[&](ULONGLONG elapsed){wall+=elapsed;paused.update(me,true,5,wall);};
        truckSpeed=11.8f;
        for(int i=0;i<13;++i)sample(500);
        rigAt.y-=19.f;sample(500);
        verify(routes==2 && paused.approachRetries==1);
        truckSpeed=6.6f;
        for(int i=0;i<24;++i)sample(500);
        verify(routes==3 && paused.approachRetries==2 && paused.deadline-paused.activeTime==101000);
        sample(171000);sample(500);
        verify(paused.phase==RecoveryUnit::Phase::Approach && routes==3 && truckMarker && !released);
        verify(paused.deadline-paused.activeTime==100500 && paused.activeTime-paused.lastProgress==500);
        rigAt=origin;rigAt.y+=8.f;truckSpeed=0;
        sample(500);
        verify(paused.phase==RecoveryUnit::Phase::Winching && carrier==rig);
        sample(171000);sample(100);
        verify(paused.phase==RecoveryUnit::Phase::Winching && paused.activeTime-paused.winchTime==100 && !departures);
        paused.cancel();
    }
    // A van on the wrong carriageway must reroute, then keep its route
    // as it heads back, even when it is still outside its spawn radius.
    for(const auto service:{Action::Coroner,Action::Tow,Action::Flatbed}){
        const auto item=service==Action::Coroner?body:car;
        setup(item);RecoveryUnit returning;
        returning.request(service,me,5);
        verify(routes==1 && truckMarker);
        const float outbound=distance(rigAt,origin)+62.f;
        truckSpeed=9.f;rigAt=origin;rigAt.y-=outbound;returning.routeIssued-=4000;
        tick(returning);verify(routes==2 && returning.approachRetries==1);
        for(int step=0;step<3;++step){
            rigAt.y+=9.f;returning.routeIssued-=4000;tick(returning);
            verify(routes==2 && returning.approachRetries==1 && truckMarker && distance(rigAt,markerPosition)<.01f);
        }
        rigAt=origin;rigAt.y+=8.f;truckSpeed=0.f;tick(returning);
        verify(returning.phase==(item==body?RecoveryUnit::Phase::WalkToBody:RecoveryUnit::Phase::Winching));
        returning.cancel();verify(!truckMarker);
    }
    for(auto action:{Action::Tow,Action::Flatbed}){
        // An apparent inbound road on the other carriageway turns away
        // halfway through. Never spawn the rig there.
        setup(car);RecoveryUnit split;brokenLane=true;
        split.request(action,me,5);
        verify(!fleetKey && !routes && !truckMarker);
        // Test 23: moving away fast, then circling at constant range. Do
        // not wait for a full stop, relocate the rig or lose the marker.
        setup(car);RecoveryUnit diverted;surfaceOk=true;
        diverted.request(action,me,5);
        verify(routes==1 && truckMarker && distance(markerPosition,rigAt)<.01f);
        // Our units are blue; the colour goes on after the car sprite (a sprite resets it), then the compact scale.
        verify(markerLog=="ASCZ" && markerColour==0x318069ABu && markerScale==.8f);
        verify(distance(origin,rigAt)>=35.f && distance(origin,rigAt)<=75.f && rigAt.y<origin.y);
        truckSpeed=10.f;rigAt.y-=19.f;const auto moving=rigAt;diverted.routeIssued-=4000;
        tick(diverted);verify(routes==2 && markerMoves==1 && distance(markerPosition,moving)<.01f && distance(rigAt,moving)<.01f);
        rigAt.x+=1.f;diverted.lastProgress-=13000;tick(diverted);
        verify(routes==3 && markerMoves==2 && diverted.approachRetries==2);
        rigAt=origin;rigAt.y+=8.f;truckSpeed=0;rigHeading=0;targetSpeed=1.2f;
        tick(diverted);verify(!carrier.valid() && diverted.movingSince && truckMarker);
        targetSpeed=0;tick(diverted);verify(carrier==rig && diverted.phase==RecoveryUnit::Phase::Winching);
        diverted.cancel();verify(!truckMarker && !carrier.valid());
        setup(car);diverted={};diverted.request(action,me,5);targetSpeed=2.f;tick(diverted);
        diverted.movingSince-=2000;tick(diverted);verify(!truckMarker && released==2 && !carrier.valid());
        // Without the in-place move native the followed marker is recreated, tinted and scaled again.
        setup(car);RecoveryUnit recreated;surfaceOk=true;unavailableNative=0x1DC2B631B0098B0Aull;
        recreated.request(action,me,5);verify(truckMarker && markerLog=="ASCZ");
        truckSpeed=10.f;rigAt.y-=19.f;recreated.routeIssued-=4000;markerLog.clear();markerColour=0;markerScale=0;
        tick(recreated);
        verify(truckMarker && markerLog=="RASCZ" && !markerMoves && markerColour==0x318069ABu && markerScale==.8f &&
               distance(markerPosition,rigAt)<.01f);
        recreated.cancel();verify(!truckMarker);
        // A road node on the lip of a parking lot is a staging point.
        // On arrival, take the local parking task without sitting at the entrance.
        setup(car);diverted={};lotNodes=true;diverted.request(action,me,5);lotNodes=false;
        surfaceOk=true;rigAt=diverted.approach;tick(diverted);
        verify(parkOrders==1 && !carrier.valid() && !brakeOrders);
        rigAt=parkBay;rigHeading=parkHeading;tick(diverted);
        verify(diverted.phase==RecoveryUnit::Phase::Winching && carrier==rig);diverted.cancel();
        setup(car);RecoveryUnit u;surfaceOk=true;u.request(action,me,5);
        const auto initial=u.approach;
        tick(u);verify(routes==1 && u.stationarySince && distance(rigAt,origin)>32.f);
        u.stationarySince=1;truckSpeed=3.f;tick(u);verify(routes==1 && !u.stationarySince);
        truckSpeed=0;u.stationarySince=1;tick(u);verify(routes==2 && distance(initial,u.approach)>=3.f);
        tick(u);verify(routes==2 && !parkOrders);
        u.stationarySince=1;tick(u);verify(routes==3);
        u.stationarySince=1;tick(u);verify(routes==3 && u.phase==RecoveryUnit::Phase::Idle && released==2 && !carrier.valid());

        // Truck driving beside the van on an oblique street. The driver
        // should continue past the van instead of slamming on the brakes.
        setup(car);u={};surfaceOk=true;u.request(action,me,5);
        rigHeading=.38f;truckSpeed=4.f;
        const auto side=rotateXY({3.3f,0,0},rigHeading);
        rigAt={origin.x+side.x,origin.y+side.y,origin.z};tick(u);
        verify(parkOrders==1 && !brakeOrders && !carrier.valid());
        verify(std::abs(std::remainder(parkHeading-carHeading,6.283185307f))<.01f);
        const auto ahead=rotateXY({parkBay.x-origin.x,parkBay.y-origin.y,0},-carHeading);
        verify(std::abs(ahead.x)<.01f && ahead.y>8.f);
        // A small heading error puts the load >2m off center even at the bay.
        rigAt=parkBay;rigHeading=parkHeading+.30f;truckSpeed=0;tick(u);
        if(action==Action::Flatbed){
            verify(deckHits==4 && carrier==rig && u.phase==RecoveryUnit::Phase::VerifyLoad);
            tick(u);verify(departures==1);continue;
        }
        verify(!carrier.valid() && u.alignUntil && parkOrders==1 && !deckHits);
        // Conversely a safe pass-through can finish 3m beyond the GPS point.
        const auto overshoot=rotateXY({0,3.f,0},parkHeading);
        rigAt.x+=overshoot.x;rigAt.y+=overshoot.y;rigHeading=parkHeading;tick(u);
        verify(carrier==rig && u.phase==RecoveryUnit::Phase::Winching && !brakeOrders);
        u.winchTime-=u.winchLength;tick(u);verify(departures==1);
    }
}
void frontPickup(){
    for(auto action:{Action::Tow,Action::Flatbed}){
        // A truck parallel to the car but 4.3 m to the side approached the wrong bay.
        setup(car);RecoveryUnit u;surfaceOk=true;carHeading=1.13f;
        u.request(action,me,5);
        rigHeading=carHeading;
        auto place=[&](float x,float y){
            const auto offset=rotateXY({x,y,0},carHeading);
            rigAt={origin.x+offset.x,origin.y+offset.y,origin.z};
        };
        place(-4.3f,-12.3f);truckSpeed=3.5f;tick(u);
        const auto bay=rotateXY({parkBay.x-origin.x,parkBay.y-origin.y,0},-carHeading);
        verify(parkOrders==1 && std::abs(bay.x)<.01f && bay.y>8.f && bay.y<14.f);
        verify(std::abs(parkHeading-carHeading)<.01f && std::abs(parkAngle-.174533f)<.0001f);
        verify(routeModel==RecoveryUnit::wrecker && routeStyle==0x100014);
        // Without position correction, a stalled hook must try the other end.
        // An off-center flatbed can transfer directly.
        place(-4.2f,3.2f);truckSpeed=0;tick(u);
        if(action==Action::Tow){
            verify(!carrier.valid() && !deckHits);
            unavailableNative=RecoveryUnit::placeRig;
            u.stationarySince=1;tick(u);
            verify(parkOrders==1 && !carrier.valid() && !handbrakeOn && navOrders==1 && u.rearPickup);
            rigAt=u.approach;rigHeading=u.bayHeading+.6f;tick(u);
            verify(parkOrders==2 && std::sin(parkAngle)*distance(parkBay,origin)<=2.f);
            rigAt=parkBay;rigHeading=parkHeading;tick(u);
            verify(u.phase==RecoveryUnit::Phase::Winching && carrier==rig && std::abs(u.initialYaw)<.01f);
            u.winchTime-=u.winchLength;
        }else verify(u.phase==RecoveryUnit::Phase::VerifyLoad && carrier==rig && deckHits==4);
        tick(u);verify(u.phase==RecoveryUnit::Phase::Depart);

        // The load may be behind the rig even though the rig is at the trunk.
        setup(car);u={};surfaceOk=true;carHeading=0;u.request(action,me,5);
        place(0,-8);rigHeading=3.14159265f;tick(u);
        if(action==Action::Tow)verify(!carrier.valid() && !deckHits && parkOrders==1 && parkBay.y>origin.y);
        else verify(carrier==rig && deckHits==4 && !parkOrders && !departures);
        u.cancel();

        // The stalled flatbed 35.7 m to the side never reached a loading task.
        setup(car);u={};carHeading=0;u.request(action,me,5);
        place(-35.7f,-6.5f);rigHeading=0;tick(u);
        u.stationarySince=GetTickCount64()-4000;tick(u);
        verify(navOrders==1 && routes==2 && !parkOrders && !carrier.valid());
        verify(std::abs(rigAt.x-origin.x+35.7f)<.01f);
        place(0,8);tick(u);verify(carrier==rig && u.phase==RecoveryUnit::Phase::Winching);
        u.cancel();
        setup(car);u={};unavailableNative=RecoveryUnit::navDrive;
        u.request(action,me,5);u.stationarySince=1;tick(u);
        verify(!navOrders && routes==2 && routeModel==RecoveryUnit::wrecker);
        u.cancel();
    }
}
void blockedNose(){
    for(auto action:{Action::Tow,Action::Flatbed}){
        auto arrived=[action](RecoveryUnit& u){
            setup(car);carHeading=0;surfaceOk=true;asymmetric=true;
            u.request(action,me,5);
            // Test 31, 17:18:44 UTC. The target is still ahead and to one
            // side when the truck slows down short of the parking task.
            rigHeading=0;rigAt={origin.x-4.7f,origin.y-6.7f,origin.z+.2f};truckSpeed=.6f;
        };
        if(action==Action::Tow){
            RecoveryUnit fallback;arrived(fallback);noseBlocked=true;unavailableNative=RecoveryUnit::navDrive;
            tick(fallback);verify(fallback.rearPickup && !navOrders && parkOrders==1 && !carrier.valid());fallback.cancel();
        }
        for(float correction:{-.08f,.08f}){
            RecoveryUnit u;arrived(u);noseBlocked=true;tick(u);
            verify(!maskSamples); // A clear rear bay needs no comparison.
            if(action==Action::Tow){
                verify(!navOrders && parkOrders==1 && u.turningOut && !carrier.valid());
                verify(parkBay.y<u.approach.y-3.9f);
            }
            verify(u.rearPickup && parkOrders==1 && parkBay.y<origin.y && frontChecks==14 && rearChecks &&
                   !carrier.valid() && !handbrakeOn);
            rigAt=parkBay;rigHeading=0;tick(u);
            verify(!carrier.valid() && !deckHits && u.alignUntil);
            rigHeading=parkHeading+correction;truckSpeed=0;tick(u);
            if(action==Action::Tow){
                verify(!u.turningOut && u.backing && reverseOrders==1 && !carrier.valid() && distance(reverseGoal,u.approach)<.01f);
                rigAt=reverseGoal;tick(u);
            }
            verify(u.phase==RecoveryUnit::Phase::Winching && carrier==rig && std::abs(u.initialYaw+correction)<.001f);
            if(action==Action::Tow)verify(std::abs(u.loadOffset.y+6.65f)<.001f);
            else verify(deckHits==4);
            u.winchTime-=u.winchLength/2;tick(u);
            verify(std::abs(rigAngle.z-RecoveryUnit::halfTurn)<.05f && !departures);
            u.winchTime-=u.winchLength;tick(u);
            verify(u.phase==RecoveryUnit::Phase::Depart && departures==1 && !emptyDepartures && !handbrakeOn &&
                   std::abs(rigAngle.z-RecoveryUnit::halfTurn)<.001f);
        }
        // No nearby node. Select and approve the clear rear bay at dispatch.
        setup(car);lotNodes=surfaceOk=noseBlocked=true;onRoad=false;carHeading=0;
        RecoveryUnit staged;staged.request(action,me,5);lotNodes=false;
        verify(routes==1 && staged.rearPickup && staged.approach.y<origin.y && frontChecks==14);
        rigAt=staged.approach;rigHeading=RecoveryUnit::halfTurn;tick(staged);
        verify(staged.phase==RecoveryUnit::Phase::Winching && !parkOrders && carrier==rig);staged.cancel();

        // A low wall lies beyond the hood but before the first truck
        // footprint probe. Clear nodes/bays beyond it must be rejected.
        setup(car);carHeading=0;surfaceOk=wallAtNose=true;
        RecoveryUnit wall;wall.request(action,me,5);
        verify(routes==1 && wall.approach.y<origin.y);
        rigAt=wall.approach;rigHeading=0;truckSpeed=.6f;tick(wall);
        verify(wall.rearPickup && parkOrders==1 && !frontChecks && rearChecks);
        rigAt=parkBay;rigHeading=parkHeading;truckSpeed=0;tick(wall);
        if(action==Action::Tow){
            verify(parkOrders==1 && reverseOrders==1 && !carrier.valid() && distance(reverseGoal,wall.approach)<.01f);
            rigAt=reverseGoal;tick(wall);
        }
        verify(wall.phase==RecoveryUnit::Phase::Winching && carrier==rig);wall.cancel();

        // A narrow front angle still wins over any rear bay.
        RecoveryUnit narrow;arrived(narrow);tightBay=true;tick(narrow);
        verify(parkOrders==1 && !narrow.rearPickup && !rearChecks && parkBay.y>origin.y &&
               std::abs(parkHeading+.19634954f)<.001f);narrow.cancel();

        RecoveryUnit waiting;arrived(waiting);bothBlocked=true;tick(waiting);
        verify(waiting.bayRetries==1 && !parkOrders && !carrier.valid() && !emptyDepartures);
        const auto checks=frontChecks;tick(waiting);verify(checks==frontChecks);
        bothBlocked=false;waiting.nextBayCheck=0;tick(waiting);
        verify(parkOrders==1 && !waiting.rearPickup && !handbrakeOn);
        // A rear-facing arrival is still wrong when a front bay was chosen.
        rigAt={origin.x,origin.y-8.f,origin.z};rigHeading=RecoveryUnit::halfTurn;tick(waiting);
        verify(!carrier.valid() && waiting.alignUntil);waiting.cancel();

        RecoveryUnit blocked;arrived(blocked);bothBlocked=true;
        // Stock flags report clear in this fixture. They must never override
        // a loading rejection or repeat the probes on every retry.
        for(int i=0;i<4;++i){blocked.nextBayCheck=0;tick(blocked);}
        verify(maskSamples==2);
        verify(blocked.phase==RecoveryUnit::Phase::Idle && !parkOrders && !carrier.valid() && !truckMarker &&
               !handbrakeOn && !departures && emptyDepartures==1 && keepDriving==1 && released==2);
    }
}
void noseFirstTurn(){
    for(bool traffic:{false,true}){
        setup(car);surfaceOk=true;carHeading=0.f;
        RecoveryUnit pickup;pickup.request(Action::Tow,me,5);
        pickup.rearPickup=true;pickup.parkAttempts=2;pickup.turningOut=true;
        pickup.alignUntil=pickup.activeTime+8000;
        rigHeading=RecoveryUnit::halfTurn+.13f;truckSpeed=.1f;
        const auto delta=rotateXY({2.4f,15.5f,0},rigHeading);
        rigAt={origin.x+delta.x,origin.y+delta.y,origin.z};
        rayBlocked=traffic;tick(pickup);
        if(traffic){
            verify(!carrier.valid() && pickup.bayRetries==1 && !parkOrders);
            rayBlocked=false;pickup.nextBayCheck=0;tick(pickup);
        }
        verify(carrier==rig && pickup.phase==RecoveryUnit::Phase::Winching && !parkOrders);
        pickup.cancel();
    }
    for(bool blocked:{false,true}){
        setup(car);surfaceOk=true;carHeading=0.f;
        RecoveryUnit parked;parked.request(Action::Tow,me,5);
        bumperOnly=true;bothBlocked=blocked;
        Vector3 bay{};float course=0;
        verify(parked.loadingSpot(me,RecoveryUnit::wrecker,bay,course)==!blocked);
        if(!blocked)verify(!parked.rearPickup && frontChecks>1 && !rearChecks && bay.y<origin.y+11.f);
        parked.cancel();
    }
    setup(car);surfaceOk=true;carHeading=0;
    RecoveryUnit u;u.request(Action::Tow,me,5);
    // Start outside the previous six-metre gate, cab toward the load.
    rigAt={origin.x-8.5f,origin.y+9.9f,origin.z};rigHeading=2.93f;
    truckSpeed=0.f;
    u.alignForLoad({origin.x,origin.y+9.f,origin.z+.35f},0,u.activeTime);
    verify(u.turningOut && u.sideApproach && !parkOrders && navOrders==1 && navGoal.x<origin.x-4.f && !carrier.valid());
    // Reaching the point with the cab facing the car must not engage the hook.
    rigAt=navGoal;tick(u);
    verify(u.turningOut && !carrier.valid() && parkOrders==1);
    rigAt=parkBay;rigHeading=.04f;tick(u);
    verify(!u.turningOut && u.backing && reverseOrders==1 && reverseGoal.y<rigAt.y && !carrier.valid());
    rigAt=reverseGoal;rigAt.y+=3.f;truckSpeed=2.f;tick(u);
    verify(u.backing && !brakeOrders && !carrier.valid());
    rigAt=reverseGoal;tick(u);
    verify(brakeOrders==1 && !carrier.valid());
    truckSpeed=0;tick(u);
    verify(u.phase==RecoveryUnit::Phase::Winching && carrier==rig);
    u.cancel();
    for(bool stalled:{true,false}){
        setup(car);surfaceOk=true;carHeading=0;
        RecoveryUnit retry;retry.request(Action::Tow,me,5);
        rigAt={origin.x,origin.y+16,origin.z};rigHeading=0;truckSpeed=0;
        retry.approach={origin.x,origin.y+9.f,origin.z+.35f};
        retry.backToBay(retry.activeTime);
        if(stalled)retry.alignUntil=1;
        else rigAt.y+=1.5f;
        tick(retry);
        verify(!retry.backing && parkOrders==1 && reverseOrders==1 && !carrier.valid());
        retry.cancel();
    }
    // Replay the Test #5 heading from farther up the approach and make
    // sure a new obstruction prevents the second leg of the turn.
    for(bool obstruct:{false,true}){
        setup(car);surfaceOk=true;carHeading=0;
        RecoveryUnit van;van.request(Action::Tow,me,5);
        rigAt={origin.x-20.f,origin.y+18.f,origin.z};rigHeading=-1.57f;truckSpeed=5.f;
        tick(van);
        verify(van.earlySurvey && !van.redirected && !navOrders);
        rigAt={origin.x+2.7f,origin.y+21.f,origin.z};rigHeading=-2.82f;truckSpeed=5.f;
        tick(van);
        verify(van.sideApproach && navOrders==1 && navGoal.x>origin.x+4.f && !parkOrders &&
               GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(rig,navGoal).y>4.f);
        rigAt=navGoal;bothBlocked=obstruct;tick(van);
        if(obstruct)verify(!parkOrders && !reverseOrders && van.approachRetries==1 && !van.sideApproach);
        else verify(parkOrders==1 && !van.sideApproach && parkBay.y>origin.y+10.f && !reverseOrders);
        van.cancel();
    }
    puts("Simulated side entry, blocked turn reroute, tail alignment, reverse, braking, timeout and wrong-way fallback.");
}
void rearApproach(){
    // Test 35 began parking nearly perpendicular to a clear rear bay. Simulate
    // a moving driver from the dispatch point in 500 ms steps, without snapping
    // the truck to the requested bay or setting the requested heading.
    setup(car);carHeading=0;surfaceOk=noseBlocked=rearCrossStreet=true;
    RecoveryUnit u;u.request(Action::Tow,me,5);
    verify(routes==1 && u.target==car && rigAt.x<origin.x-35.f);
    rigHeading=spawnHeading;
    auto move=[&](float metres,float turn){
        const float course=rigHeading+turn*.5f;
        rigAt.x-=std::sin(course)*metres;rigAt.y+=std::cos(course)*metres;
        rigHeading+=turn;truckSpeed=metres*2.f;
        u.update(me,true,5,u.lastUpdate+500);
        verify(!carrier.valid() && !departures);
    };
    for(int i=0;i<64 && rigAt.x<origin.x-6.01f;++i)move(1.5f,0.f);
    verify(u.rearPickup && u.parkAttempts==1 && navOrders==1 && !parkOrders && !handbrakeOn);
    verify(navGoal.y<origin.y && distance(navGoal,u.approach)<.01f);
    // Take a quarter turn around a six-metre radius, then brake in line.
    constexpr float step=RecoveryUnit::halfTurn/16.f;
    for(int i=0;i<8;++i)move(12.f*std::sin(step*.5f),-step);
    verify(parkOrders==1 && distance(parkBay,navGoal)<.01f && u.parkAttempts==1);
    truckSpeed=0;u.update(me,true,5,u.lastUpdate+500);
    verify(u.phase==RecoveryUnit::Phase::Winching && handbrakeOn && load==car && carrier==rig);
    for(int i=0;i<16 && !departures;++i)u.update(me,true,5,u.lastUpdate+500);
    verify(departures==1 && !emptyDepartures && !handbrakeOn);
}
void vanBeyondBay(){
    // Field report: nose-first arrival at a front bay with a parked van just
    // beyond it. No turn room, so the verified clear rear bay is used instead
    // of a native park that leaves the cab facing the load.
    for(bool rearClosed:{false,true}){
        setup(car);surfaceOk=true;carHeading=0;
        RecoveryUnit u;u.request(Action::Tow,me,5);
        Vector3 front{};float course=0;
        verify(u.loadingSpot(me,RecoveryUnit::wrecker,front,course) && !u.rearPickup && front.y>origin.y);
        vanAhead=true;rearBlocked=rearClosed;
        rigAt={origin.x,origin.y+22.f,origin.z};rigHeading=RecoveryUnit::halfTurn;truckSpeed=0;
        u.alignForLoad(front,course,u.activeTime);
        verify(!u.turningOut && !carrier.valid() && !reverseOrders);
        // Rear also blocked: front preference and the original park are kept.
        if(rearClosed)verify(!u.rearPickup && u.parkAttempts==1 && parkOrders==1 && !navOrders);
        else verify(u.rearPickup && u.parkAttempts==2 && navOrders==1 && navGoal.y<origin.y && !parkOrders);
        u.cancel();
    }
    // The turn park stops 4.5 m short of pullAhead, still in line with the
    // bay. It reverses from there instead of timing out into a correction.
    setup(car);surfaceOk=true;carHeading=0;
    RecoveryUnit s;s.request(Action::Tow,me,5);
    rigAt={origin.x-8.5f,origin.y+9.9f,origin.z};rigHeading=2.93f;truckSpeed=0;
    s.alignForLoad({origin.x,origin.y+9.f,origin.z+.35f},0,s.activeTime);
    verify(s.sideApproach && navOrders==1);
    rigAt=navGoal;tick(s);
    verify(s.turningOut && parkOrders==1 && distance(s.pullAhead,s.approach)>6.f);
    rigAt={s.approach.x,s.approach.y+2.5f,origin.z};rigHeading=.04f;tick(s);
    verify(!s.turningOut && s.backing && reverseOrders==1 && distance(reverseGoal,s.approach)<.01f && !carrier.valid());
    rigAt=reverseGoal;tick(s);
    verify(s.phase==RecoveryUnit::Phase::Winching && carrier==rig && !corrections);
    s.cancel();
    puts("Parked van beyond the front bay: rear bay chosen when clear, front kept otherwise, short turn reverses.");
}
void stalledParking(){
    // Test 33, 18:04:40 UTC. The hook's first parking order stalled
    // nose first, and the same end was targeted again for another 18 s.
    setup(car);RecoveryUnit hook;surfaceOk=true;carHeading=.65f;
    hook.request(Action::Tow,me,5);
    rigHeading=0;rigAt={origin.x-2.8f,origin.y-3.5f,origin.z+.1f};tick(hook);
    verify(parkOrders==1 && !hook.rearPickup && !hook.alignmentRetry);
    unavailableNative=RecoveryUnit::placeRig;
    hook.stationarySince=1;tick(hook);
    verify(hook.rearPickup && hook.parkAttempts==2 && navOrders==1 && !handbrakeOn && !carrier.valid());
    rigAt=hook.approach;rigHeading=hook.bayHeading;tick(hook);
    verify(hook.phase==RecoveryUnit::Phase::Winching && load==car);
    hook.winchTime-=hook.winchLength;tick(hook);
    verify(departures==1 && !emptyDepartures && std::abs(rigAngle.z-RecoveryUnit::halfTurn)<.001f);

    // Test 33, 18:05:35 UTC. The flatbed stopped with the car 2.9 m
    // left and 5.9 m ahead. Its old parking target was 16.9 m away.
    auto arrive=[](RecoveryUnit& u){
        setup(car);surfaceOk=true;carHeading=.70f;
        u.request(Action::Flatbed,me,5);
        rigHeading=0;rigAt={origin.x+4.6f,origin.y-7.f,origin.z+.3f};truckSpeed=2.f;tick(u);
        verify(parkOrders==1 && !carrier.valid() && !deckHits);
        rigAt={origin.x+2.9f,origin.y-5.9f,origin.z+.3f};truckSpeed=0;
    };
    RecoveryUnit rigLoad;arrive(rigLoad);bothBlocked=true;tick(rigLoad);
    verify(rigLoad.phase==RecoveryUnit::Phase::VerifyLoad && deckHits==4 && carrier==rig &&
           handbrakeOn && !departures && parkOrders==1);
    wrongRoll=true;tick(rigLoad);verify(!departures && handbrakeOn);
    wrongRoll=false;tick(rigLoad);verify(departures==1 && !handbrakeOn && carrier==rig);

    RecoveryUnit changed;arrive(changed);winchPending=enterDuringProbe=true;tick(changed);
    verify(occupied && !carrier.valid() && !departures && !handbrakeOn && emptyDepartures==1);
    RecoveryUnit rejected;arrive(rejected);allowAttach=false;tick(rejected);
    verify(!carrier.valid() && !departures && !handbrakeOn && emptyDepartures==1);
    RecoveryUnit blocked;arrive(blocked);rayBlocked=true;tick(blocked);
    verify(!carrier.valid() && !departures && !handbrakeOn && parkOrders==2 && blocked.rearPickup);
    rigAt=parkBay;rigHeading=parkHeading;tick(blocked);
    verify(!carrier.valid() && blocked.bayRetries==1 && handbrakeOn && !departures);
    const auto probes=deckHits;tick(blocked);verify(probes==deckHits);
    rayBlocked=false;blocked.nextBayCheck=0;tick(blocked);
    verify(deckHits==probes+4 && blocked.phase==RecoveryUnit::Phase::Winching && carrier==rig);
    blocked.cancel();
    RecoveryUnit retry;arrive(retry);rayBlocked=true;tick(retry);
    rayBlocked=false;tick(retry);verify(!carrier.valid() && retry.stationarySince);
    retry.stationarySince=1;tick(retry);
    verify(carrier==rig && !departures && retry.phase==RecoveryUnit::Phase::VerifyLoad);retry.cancel();
    RecoveryUnit deck;arrive(deck);wrongDeckOwner=true;tick(deck);
    verify(!carrier.valid() && !departures && deck.phase==RecoveryUnit::Phase::Approach);deck.cancel();
}
void verifyRecoveryKit(){
    {
        const auto saved=truckKits;
        truckKits={0,0,5,0,0,1,0x0000000300000002ull,0xabcdu};
        setup(car);RecoveryUnit u;
        u.request(Action::Tow,me,5);
        verify(requestedKit==0xabcdu && routes==1 && !bedWrites);
        u.cancel();
        truckKits[7]=0x689467feu;
        setup(car);u={};u.request(Action::Tow,me,5);
        verify(requestedKit==RecoveryUnit::hookPreset && routes==1 && fittedBed==RecoveryUnit::hookBed);
        u.cancel();truckKits=saved;
    }
    {
        RecoveryUnit u;
        setup(car);fittedBed=0xe5ad64b7u;
        u.request(Action::Tow,me,5);
        verify(requestedKit==0xc9bd063cu && fittedBed==0x1f527e9au && !bedWrites && routes==1);
        towArm=false;tick(u);verify(released==2 && !carrier.valid());
        setup(car);towArm=false;u={};
        verify(u.request(Action::Tow,me,5).find(L"Tow arm unconfirmed")!=std::wstring::npos);
        verify(!driving && !routes && released==1 && fleetKey==RecoveryUnit::wrecker);
        // No truck was sent, so the marked vehicle is still marked. A sent truck uses the mark up.
        setup(car);u={};u.mark(me,5,car,true);towArm=false;
        verify(u.request(Action::Tow,me,5).find(L"Tow arm unconfirmed")!=std::wstring::npos && u.marked==car && u.markedShift==5);
        towArm=true;u.request(Action::Tow,me,5);verify(u.phase==RecoveryUnit::Phase::Approach);u.cancel();verify(!u.marked.valid());
        setup(car);u={};unavailableNative=RecoveryUnit::hasTowArm;u.request(Action::Tow,me,5);
        verify(!requestedKit && !routes && !driving);
        setup(car);u={};resetBedOnSeat=true;u.request(Action::Tow,me,5);
        verify(!routes && released==2);
        setup(car);u={};fittedBed=0x68a0f7a2u;rejectPreset=true;u.request(Action::Tow,me,5);
        verify(bedWrites==1 && fittedBed==RecoveryUnit::hookBed && routes==1 && driving);u.cancel();
        setup(car);u={};fittedBed=RecoveryUnit::recoveryBed;rejectPreset=true;towArm=false;u.request(Action::Tow,me,5);
        verify(bedWrites==2 && fittedBed==RecoveryUnit::recoveryBed && !routes && !driving && released==1);
        setup(car);u={};fittedBed=0xabc12345u;rejectPreset=true;u.request(Action::Tow,me,5);
        verify(!bedWrites && !routes && !driving && released==1);
    }
    {
        const auto action=Action::Flatbed;
        setup(car);RecoveryUnit u;offerTowKit=false;unavailableNative=possiblePresets;
        u.request(action,me,5);verify(requestedKit==0x689467feu && fittedBed==0xe5ad64b7u && routes==1);
        fittedBed=0x1f527e9au;rigAt=u.approach;tick(u);
        verify(!carrier.valid() && !departures && u.phase==RecoveryUnit::Phase::Idle);
        setup(car);u={};rejectPreset=true;fittedBed=0x68a0f7a2u;
        u.request(action,me,5);verify(bedWrites==1 && fittedBed==0xe5ad64b7u && routes==1);
        setup(car);u={};rejectPreset=rejectBed=true;
        verify(u.request(action,me,5).find(L"bed unavailable")!=std::wstring::npos);
        verify(bedWrites==2 && fittedBed==0x1f527e9au && !routes && !driving && released==1);
        setup(car);u={};rejectPreset=true;fittedBed=0xabc12345u;
        u.request(action,me,5);verify(!bedWrites && !routes && released==1);
        setup(car);u={};unavailableNative=getPart;
        u.request(action,me,5);verify(!requestedKit && !routes && !driving);
        setup(car);u={};resetBedOnSeat=true;
        u.request(action,me,5);verify(!routes && released==2);
        setup(car);u={};fittedBed=0xe5ad64b7u;
        u.request(action,me,5);verify(!requestedKit && !bedWrites && routes==1);
    }
}
void verifyCarrierLoad() {
    verifyRecoveryKit();
    for(const auto action:{Action::Tow,Action::Flatbed}){
        setup(car);RecoveryUnit loading;surfaceOk=true;
        loading.request(action,me,5);
        rigAt=origin;rigAt.x+=7.f;truckSpeed=4.f;tick(loading);
        verify(parkOrders==1 && !handbrakeOn);
        const auto extra=rotateXY({0,1.8f,0},parkHeading);
        rigAt=parkBay;rigAt.x+=extra.x;rigAt.y+=extra.y;rigHeading=parkHeading;
        tick(loading);verify(brakeOrders==1 && !carrier.valid());
        truckSpeed=0;tick(loading);
        verify(handbrakeOn && loading.phase==RecoveryUnit::Phase::Winching && carrier==rig);
        if(action==Action::Tow)towArm=false;else fittedBed=0x68a0f7a2u;
        loading.winchTime-=loading.winchLength;tick(loading);
        verify(!carrier.valid() && !departures && !handbrakeOn && released==2);
    }
    setup(car);RecoveryUnit u;u.request(Action::Flatbed,me,5);rigAt=u.approach;deckPending=true;
    tick(u);verify(!departures && !carrier.valid() && u.deckRay==15);
    tick(u);verify(u.phase==RecoveryUnit::Phase::Winching);
    u.winchTime-=u.winchLength;wrongRoll=true;tick(u);verify(u.phase==RecoveryUnit::Phase::VerifyLoad && !departures && carrier==rig);
    wrongRoll=false;tick(u);verify(u.phase==RecoveryUnit::Phase::Depart && departures==1);
    setup(car);u={};u.request(Action::Flatbed,me,5);rigAt=u.approach;
    boxRoof=true;tick(u);verify(!carrier.valid() && !departures);u.cancel();
    setup(car);u={};u.request(Action::Flatbed,me,5);rigAt=u.approach;
    // Local rises under 15 cm can accumulate into an unusable surface.
    steppedBed=true;tick(u);tick(u);verify(!carrier.valid() && !departures);u.cancel();
    for(bool persistent:{false,true}){
        setup(car);u={};offerTowKit=false;surfaceOk=true;u.request(Action::Flatbed,me,5);rigAt=u.approach;
        verify(requestedKit==0x689467feu && fleetKey==0x3f0d910b190db6fcull);
        noDeck=true;tick(u);tick(u);tick(u);
        verify(!carrier.valid() && u.service==Action::Flatbed && parkOrders==1 && u.alignmentRetry);
        rigAt=parkBay;rigHeading=parkHeading;noDeck=persistent;
        tick(u);
        if(persistent){
            tick(u);tick(u);verify(!carrier.valid() && !departures && released==2 && u.phase==RecoveryUnit::Phase::Idle);
        }else{
            verify(u.service==Action::Flatbed && u.phase==RecoveryUnit::Phase::Winching && deckHits==4);
            u.winchTime-=u.winchLength;tick(u);verify(carrier==rig && departures==1 && rigOffset.z>1.f);
        }
    }
    setup(car);u={};surfaceOk=true;u.request(Action::Flatbed,me,5);
    rigAt=origin;rigAt.x+=7.f;tick(u);
    verify(deckHits==4 && carrier==rig && !parkOrders && !departures && u.phase==RecoveryUnit::Phase::VerifyLoad);
    setup(car);u={};u.request(Action::Flatbed,me,5);rigAt=u.approach;
    wrongDeckOwner=true;tick(u);u.deckDeadline=1;tick(u);
    verify(!departures && !carrier.valid() && u.phase==RecoveryUnit::Phase::Idle);
    setup(car);u={};surfaceOk=true;sites[Workshop]={true,{origin.x,origin.y,origin.z}};
    u.request(Action::Tow,me,5);rigAt=u.approach;winchPending=true;tick(u);verify(!winchPending && u.phase==RecoveryUnit::Phase::Winching);
    u.winchTime-=u.winchLength;wrongRoll=true;tick(u);
    verify(u.phase==RecoveryUnit::Phase::VerifyLoad && !departures);u.deadline=0;tick(u);
    verify(!carrier.valid() && !departures);
    setup(car);u={};rejectCarrier=true;
    verify(u.request(Action::Tow,me,5).find(L"model is unavailable")!=std::wstring::npos && fleetKey==0 && u.phase==RecoveryUnit::Phase::Idle);
}
void coronerPatient() {
    setup({});RecoveryUnit u;u.service=Action::Coroner;samplePeds=false;missionBody=true;
    medicalScene.patient=body;medicalScene.assignment=7;medicalScene.generation=5;
    desired.incident="KL-MED";desired.accepted=true;desired.assignment=7;
    verify(u.selectTarget(me)==body);desired.assignment=8;verify(!u.selectTarget(me).valid());
    desired.assignment=7;ownedBody=false;verify(!u.selectTarget(me).valid());
    setup(car);samplePeds=false;pedProbe=true;pedProbeCalls=0;
    verify(!u.selectTarget(me).valid() && !pedProbeCalls);
    missingPeds=true;verify(u.selectTarget(me)==body && pedProbeCalls>0);missingPeds=false;
    aimed=worker;verify(!u.selectTarget(me).valid());
    setup({});samplePeds=false;collisionHit=body;pendingCapsule=true;
    verify(u.selectTarget(me)==body && sweeps==9 && !pendingCapsule);
    missionBody=true;verify(!u.selectTarget(me).valid());missionBody=false;
    bodyInSeat=true;verify(!u.selectTarget(me).valid());bodyInSeat=false;
    collisionHit=worker;verify(!u.selectTarget(me).valid());
}
void braking() {
    setup(car);RecoveryUnit u;u.request(Action::Tow,me,5);
    rigAt=origin;rigAt.x+=25;truckSpeed=10.f;tick(u);verify(slowOrders==1 && !brakeOrders);
    rigAt.x=origin.x+8;tick(u);verify(brakeOrders==1 && !carrier.valid());
    rigAt.x=origin.x-13;tick(u);verify(brakeOrders==1 && !carrier.valid());
    u.nextBrake=0;tick(u);verify(brakeOrders==2);
    truckSpeed=0;tick(u);verify(routes==2 && !carrier.valid());
    rigAt=u.approach;tick(u);verify(!departures && u.phase==RecoveryUnit::Phase::Winching);
    u.winchTime-=u.winchLength;tick(u);verify(departures==1 && carrier==rig);
    setup(car);u={};u.request(Action::Flatbed,me,5);
    rigAt=origin;rigAt.x+=12;truckSpeed=5.f;tick(u);
    rigAt.x+=2;tick(u);verify(brakeOrders==1 && !carrier.valid());
}
}
#include "field-tow.inc"
#include "shop-doors.inc"
int main() {
    try {
        recovery_test::marketDoor();
        recovery_test::missedTurn();
        recovery_test::fieldTow();
        recovery_test::frontPickup();recovery_test::noseFirstTurn();recovery_test::rearApproach();recovery_test::vanBeyondBay();recovery_test::openRoad();recovery_test::blockedNose();recovery_test::stalledParking();
        recovery_test::serviceCars();recovery_test::countyVan();recovery_test::serviceBody();
        recovery_test::cancellations();recovery_test::vicinity();recovery_test::substitutions();
        recovery_test::markedTargets();recovery_test::roadFallbacks();recovery_test::braking();
        recovery_test::parkedRecovery();recovery_test::rotatedRecovery();recovery_test::approachRecovery();
        recovery_test::verifyCarrierLoad();recovery_test::coronerPatient();
    }
    catch(const std::exception& err){std::fprintf(stderr,"%s\n",err.what());return 1;}
    std::puts("Tow, flatbed and coroner dispatch, loading, departure and cancellation simulations passed.");
    return 0;
}
