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
Vector3 deckTop{};
constexpr uint64_t burrito=0x6d2e53bdc0867be1ull;
std::array<uint64_t,6> vanKits{0,0,1,0,0,0x557b85f9u};
std::map<unsigned,unsigned> vanParts;
bool rejectDecal=false;
unsigned vanWrites=0;
bool offerTowKit=true,boxRoof=false,steppedBed=false;
bool rejectPreset=false,rejectBed=false,resetBedOnSeat=false;
unsigned fittedBed=0,bedWrites=0;
bool towArm=true;
unsigned requestedKit=0,deckHits=0;
std::array<uint64_t,6> truckKits{0,0,1,0,0,0x689467feu};
float truckSpeed=0;
float targetSpeed=0;
bool brokenLane=false,truckMarker=false;
Vector3 markerPosition{};
unsigned markerMoves=0;
float rigHeading=.15f,parkHeading=0;
Vector3 parkBay{};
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
    return entity==car.a?6.15f:0.f;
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
            if(fleetKey==RecoveryUnit::wrecker && args[2]==0xc9bd063cu){
                verify(!driving && args[0]==rig.a);
                requestedKit=unsigned(args[2]);
                if(!rejectPreset)fittedBed=0x1f527e9au;
                break;
            }
            verify(args[0]==rig.a && args[2]==(fleetKey==burrito?0x557b85f9u:0x689467feu));requestedKit=unsigned(args[2]);
            if(fleetKey!=burrito && !rejectPreset)fittedBed=0xe5ad64b7u;
            break;
        case itemSlot:
            if(fleetKey!=burrito){verify(args[0]==fittedBed || args[0]==0xe5ad64b7u);cells[0]=0x1c9dd6feu;break;}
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
            parkBay=get<Vector3>(4);parkHeading=get<float>(6);++parkOrders;break;
        case 0x4F1ED7B7E7660CD7: {auto p=spot(args[0]),d=get<Vector3>(2);
            if(carrier==rig && args[0]==car.a && wrongRoll)std::swap(d.x,d.z);
            d=rotateXY(d,yawOf(args[0]));
            p.x+=d.x;p.y+=d.y;p.z+=d.z;put(p);break;}
        case 0xD3651963B68394E5: {auto p=spot(args[0]),d=get<Vector3>(2);d.x-=p.x;d.y-=p.y;d.z-=p.z;put(rotateXY(d,-yawOf(args[0])));break;}
        case 0x5CE1AA79C886F927:
            if(args[4]==2){verify(get<Entity>(5)==car);deckTop=get<Vector3>(0);cells[0]=15;}
            else cells[0]=args[4]==31?14:0;
            break;
        case casualty_query::capsule:
            verify(args[5]==12 && get<Entity>(6)==me && get<float>(4)>1.f);
            cells[0]=collisionHit.valid()?40+ (++sweeps):0;break;
        case 0xAEF704E212175383:
            if(args[0]>40){
                if(pendingCapsule){pendingCapsule=false;cells[0]=1;break;}
                *reinterpret_cast<uint64_t*>(args[1])=1;*reinterpret_cast<Entity*>(args[4])=collisionHit;
            }else if(args[0]==15){
                if(deckPending){deckPending=false;cells[0]=1;break;}
                if(noDeck){cells[0]=2;break;}
                *reinterpret_cast<uint64_t*>(args[1])=1;
                const int stride=paddedBounds?2:1;
                auto at=reinterpret_cast<float*>(args[2]);auto normal=reinterpret_cast<float*>(args[3]);
                at[0]=deckTop.x;at[stride]=deckTop.y;at[2*stride]=rigAt.z+(boxRoof?1.28f:steppedBed?.46f+.14f*float(deckHits%4):.82f);++deckHits;normal[2*stride]=1.f;
                *reinterpret_cast<Entity*>(args[4])=wrongDeckOwner?car:rig;
            }else if(winchPending){winchPending=false;cells[0]=1;break;}
            else *reinterpret_cast<uint64_t*>(args[1])=rayBlocked;
            cells[0]=2;break;
        case 0xE2DA35F466854298:cells[0]=args[0]==body.a && bodyInSeat;break;
        case 0x34DBCCABDC3002B3:
            *reinterpret_cast<Vector3*>(args[2])=get<Vector3>(0);
            *reinterpret_cast<float*>(args[3])=brokenLane && distance(origin,get<Vector3>(0))>10.f &&
                get<Vector3>(0).y<origin.y && distance(origin,get<Vector3>(0))<34.f?3.14159f:0.f;
            cells[0]=nodeOk && (!lotNodes || distance(origin,get<Vector3>(0))>10.f);break;
        case 0x09692FFDAAB262AC:truckMarker=true;markerPosition=get<Vector3>(1);cells[0]=99;break;
        case 0xBF7F4C4E327D05E8:cells[0]=truckMarker && args[0]==99;break;
        case 0x1DC2B631B0098B0A:
            verify(truckMarker && args.size()==3 && args[0]==99);
            ++markerMoves;markerPosition=get<Vector3>(1);cells[0]=1;break;
        case 0xB8555AB50D3C3625:verify(truckMarker);truckMarker=false;break;
        case TrafficStop::roadSide:
            *reinterpret_cast<Vector3*>(args[3])=get<Vector3>(0);cells[0]=shoulderOk;if(shoulderOk)++shoulderHits;break;
        case 0x9CE61954D5D63565:
            *reinterpret_cast<float*>(args[2])=origin.z;reinterpret_cast<float*>(args[3])[2]=1.f;
            cells[0]=surfaceOk;if(surfaceOk)++surfaceHits;break;
        case 0x05D67639D16BE4A0: cells[0]=spawnInView;break;
        case 0xBC7CEFEA7DA35C12:
            if(driving && args[6])verify(get<Entity>(8)==rig);
            cells[0]=!roadClear;break;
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
            const float len=args[0]==fleetKey?4.6f:2.2f;
            int stride=paddedBounds?2:1;
            float* mn=reinterpret_cast<float*>(args[1]);float* mx=reinterpret_cast<float*>(args[2]);
            mn[0]=-1;mn[stride]=-len;mn[2*stride]=-.4f;mx[0]=1;mx[stride]=len;mx[2*stride]=1.3f;break;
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
        case TrafficStop::cruiseSpeed:verify(args[0]==worker.a && get<float>(2)<=4.f);++slowOrders;break;
        case 0x5B6F41FD2C24319E: driving=false;break;
        case RecoveryUnit::walkTo: verify(args[0]==worker.a);++walks;break;
        case 0x9A6288581D5D55D0: verify(driving);++routes;break;
        case 0x62CC82FFB7FEBD6A: verify(driving && carrier==rig);++departures;break;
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
    brokenLane=truckMarker=false;markerPosition={};markerMoves=0;targetSpeed=0;
    rigHeading=.15f;parkOrders=0;parkBay={};parkHeading=0;officerAt=origin;
    twoCasualties=false;firstLoaded=false;groundCorrections=0;spawnInView=false;onFootReady=workerVisible=workerRendered=true;
    aimed=selected;carrier={};load={};occupied=false;deceased=true;driving=false;allowAttach=true;roadClear=true;
    workerAt=rigAt={};routes=departures=walks=released=0;fleetKey=unavailableNative=truckSubstitution=crewSubstitution=0;paddedBounds=false;
    nodeOk=onRoad=true;shoulderOk=surfaceOk=false;shoulderHits=surfaceHits=roadQueries=0;
    truckSpeed=0;brakeOrders=slowOrders=0;rayBlocked=missionBody=pedProbe=false;ownedBody=samplePeds=true;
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
    vh::runtime.spawn=[](uint64_t model,Vector3 point,float,Vehicle* out)->BOOL {fleetKey=model;rigAt=point;*out=rig;return TRUE;};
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
        verify(u.phase==RecoveryUnit::Phase::Winching && !departures && carrier==rig);
        verify(deckHits==(action==Action::Flatbed?4u:0u));
        const auto first=rigOffset;
        u.winchTime-=u.winchLength/2;tick(u);
        verify(!departures && distance(first,rigOffset)>.1f && distance(u.loadOffset,rigOffset)>.1f);
        u.winchTime-=u.winchLength;tick(u);
        verify(carrier==rig && load==car && departures==1 && u.phase==RecoveryUnit::Phase::Depart);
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
    allowFieldInteractions(true);grantedTow={};online=false;currentFieldHint={};
    act(press,me);verify(!confirmedTowMark.valid());
    officerAt={origin.x,origin.y-3.f,origin.z,0};
    const auto rear=resolveField(me,5,car);
    verify(rear.action==Action::MarkTowVehicle && rear.native && rear.car==car);
    verify(rear.anchorY<0 && rear.anchorZ>0);
    missionCar=true;flippedCar=true;
    verify(!u.markCandidate(me).valid());
    incidentVehicle=car;verify(u.markCandidate(me)==car && resolveField(me,5,car).anchorZ<0.f);
    flippedCar=missionCar=false;incidentVehicle={};
    online=true;currentFieldHint=rear;verify(!fieldHint().native);
    grantedTow=rear;verify(fieldHint().native);grantedTow={};sendField(fieldHint());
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
    setup(car);lotNodes=true;
    u.request(Action::Flatbed,me,5);
    verify(routes==1 && distance(origin,u.approach)>8.f && distance(origin,u.approach)<=21.f && distance(u.start,origin)>=35.f);
    u.cancel();lotNodes=false;
    setup(car);nodeOk=false;shoulderOk=true;onRoad=false;
    u.request(Action::Flatbed,me,5);verify(routes==1 && shoulderHits>=2 && roadQueries==0);u.cancel();
    setup(body);nodeOk=false;surfaceOk=true;
    u.request(Action::Coroner,me,5);verify(routes==1 && surfaceHits>=1 && distance(u.start,origin)>=40.f);u.cancel();
    setup(body);spawnInView=true;u.request(Action::Coroner,me,5);verify(!routes && !fleetKey && u.phase==RecoveryUnit::Phase::Idle);
    setup(car);spawnInView=true;u.mark(me,5,car,true);u.request(Action::Tow,me,5);
    verify(!routes && !fleetKey && u.phase==RecoveryUnit::Phase::Idle);
    setup(car);nodeOk=false;surfaceOk=true;onRoad=false;roadClear=false;
    u.request(Action::Tow,me,5);verify(routes==0 && roadQueries>0);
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
    verify(!carrier.valid() && u.phase==RecoveryUnit::Phase::Idle);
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
        verify(u.alignmentRetry && parkOrders==1 && !carrier.valid());
        rigAt=parkBay;rigHeading=parkHeading+3.14159265f;tick(u);
        verify(u.phase==RecoveryUnit::Phase::Approach && !carrier.valid() && parkOrders==1);
        rigHeading=parkHeading;truckSpeed=2.f;tick(u);
        verify(!brakeOrders && !carrier.valid());
        truckSpeed=0;tick(u);
        verify(u.phase==RecoveryUnit::Phase::Winching && carrier==rig && u.initialOffset.y< -3.f && std::abs(u.initialOffset.x)<.01f);
        u.winchTime-=u.winchLength;tick(u);
        verify(u.phase==RecoveryUnit::Phase::Depart && departures==1 && carrier==rig);
    }
    setup(car);RecoveryUnit u;surfaceOk=true;u.request(Action::Tow,me,5);
    rigAt=u.approach;rigHeading=3.14159265f;tick(u);
    verify(parkOrders==1);const auto firstBay=parkBay;u.alignUntil=1;tick(u);
    verify(parkOrders==2 && distance(firstBay,parkBay)>=3.f && !carrier.valid());
    u.alignUntil=1;tick(u);
    verify(!carrier.valid() && !departures && released==2 && u.phase==RecoveryUnit::Phase::Idle);
}
void approachRecovery(){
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
        verify(std::abs(parkHeading-rigHeading)<.01f);
        const auto ahead=rotateXY({parkBay.x-origin.x,parkBay.y-origin.y,0},-rigHeading);
        verify(std::abs(ahead.x)<.01f && ahead.y>8.f);
        // A small heading error puts the load >2m off center even at the bay.
        rigAt=parkBay;rigHeading=parkHeading+.30f;truckSpeed=0;tick(u);
        verify(!carrier.valid() && u.alignUntil && parkOrders==1 && !deckHits);
        // Conversely a safe pass-through can finish 3m beyond the GPS point.
        const auto overshoot=rotateXY({0,3.f,0},parkHeading);
        rigAt.x+=overshoot.x;rigAt.y+=overshoot.y;rigHeading=parkHeading;tick(u);
        verify(carrier==rig && u.phase==RecoveryUnit::Phase::Winching && !brakeOrders);
        u.winchTime-=u.winchLength;tick(u);verify(departures==1);
    }
}
void verifyRecoveryKit(){
    {
        RecoveryUnit u;
        setup(car);fittedBed=0xe5ad64b7u;
        u.request(Action::Tow,me,5);
        verify(requestedKit==0xc9bd063cu && fittedBed==0x1f527e9au && !bedWrites && routes==1);
        towArm=false;tick(u);verify(released==2 && !carrier.valid());
        setup(car);towArm=false;u={};
        verify(u.request(Action::Tow,me,5).find(L"Tow arm unconfirmed")!=std::wstring::npos);
        verify(!driving && !routes && released==1 && fleetKey==RecoveryUnit::wrecker);
        setup(car);u={};unavailableNative=RecoveryUnit::hasTowArm;u.request(Action::Tow,me,5);
        verify(!requestedKit && !routes && !driving);
        setup(car);u={};resetBedOnSeat=true;u.request(Action::Tow,me,5);
        verify(!routes && released==2);
        setup(car);u={};fittedBed=0x68a0f7a2u;rejectPreset=true;u.request(Action::Tow,me,5);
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
    verify(!deckHits && !carrier.valid() && parkOrders==1 && u.alignmentRetry);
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
        recovery_test::fieldTow();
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
