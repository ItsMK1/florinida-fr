// Extend the custody fixture with four service crews, including response
// endpoints that change state only when their specific native was issued.
namespace responder_test {
int patientHealth=35,sceneFires=1;
uint64_t retainedDriver=0;
int patientMaximum=100;
bool rising=false;
bool ragdollActive=false;
bool unknownPose=false;
bool patientFootGap=false; // on-foot flag false outside any vehicle (Test 27)
float ragdollSpeed=0;
unsigned recoverySteps=0;
unsigned recoveryResets=0,recoveryWalks=0,supportWalks=0,supportTurns=0,victimReleases=0;
std::optional<Vector3> partnerPosition,medicPosition;
Ped supportFocus{};
bool aboard=false,refuseSeat=false,playerAboard=false;
bool blockedRoad=false,blockSouth=false;
int spawnChecks=0,fireWalks=0;bool remoteFire=false;Vector3 firefighter{};
bool fireLingers=false; // the count still reads active right after the extinguish call
unsigned airOrders=0,crewRemovals=0,carRemovals=0,carReleases=0;
uint64_t crewModel=0;Ped partner{46,1};bool pairSpawned=false;int partnerSeat=-2;unsigned serviceLivery=0;
constexpr unsigned fittings[][2]={{0x659da09b,0x019debe8},{0xe7a4b1f5,0x2a264b7c},
    {0xf6d94904,0x70635e91},{0x15c4ca9b,0x06498244},{0x32418394,0xeae097db},
    {0x8d48fd33,0xfd0a6811},{0xf7df3bd4,0xbda35db4}};
unsigned fitted=0,blockedPart=0;
unsigned installedSiren=0,preSeatWhites=0;
constexpr unsigned stationEquipment[][2]={{0x08c08bc7u,0xa20f4fc3u},{0x8a28644cu,0xbae6a806u},{0xa3f3538au,0x454727a6u}};
unsigned extraFits=0,extraWrites=0;
bool blockDirectLights=false;
bool prone=false,dying=false,hostile=false;unsigned revived=0,boardOrders=0,wanderOrders=0,lightDraws=0,heldScene=0,sirenOn=0;
unsigned backupCombat=0,sidearmSelections=0,crewClears=0;
bool suspectFiring=false,suspectArmed=false,officerFiring=false,officerArmed=false,officerOwnsSidearm=false;
bool sidearmSelects=true,combatTaskTakes=true,officerFighting=false;
uint64_t combatSubject=0,secondShooter=0;
float crewStop=0;
Ped seatThief{};          // someone else at the wheel of the unit's car
float unitCarSpeed=0;
unsigned unitHalts=0;
unsigned followOrders=0;
unsigned chaseOrders=0;
unsigned crewWalks=0,crewHaltReleases=0;
const Vehicle fleeingVehicle{80,1};
bool driverSeated=false;
const Ped crashPassenger{83,1};
const Ped thirdPatient{84,1};
int thirdHealth=20;
bool twoInCar=false,passengerSeated=false;
int passengerHealth=40;
std::array<uint64_t,15> patientRoster{};
bool provideRoster=false;
unsigned nativeSirenStarts=0;
int lampMode=0;
bool missingExitRoad=false;
Ped rider{}; // someone in the front passenger seat
bool carSeen=false,laneSeen=false;unsigned setDowns=0; // what the camera covers; units set down nearer the scene
std::optional<Vector3> exitPoint;
uint64_t* invoke() {
    std::fill(std::begin(ret),std::end(ret),0);
    using R=patrol::Responders;
    if(partnerPosition && current==0x6C660BB25792A0F9ull && args[0]==partner.a){
        memcpy(ret,&*partnerPosition,sizeof(Vector3));return ret;
    }
    if(current==0x05D67639D16BE4A0ull){
        Vector3 at{};memcpy(&at,&args[0],sizeof at);
        ret[0]=patrol::distance(at,padPosition)<1.f?carSeen:laneSeen;return ret;
    }
    if(rider.valid() && (current==0x355B131B1FAD3E4Eull || current==0x8F49AC9944BF22DDull) && args[0]==car.a && int(args.at(2))==0){
        if(current==0x8F49AC9944BF22DDull)memcpy(ret,&rider,sizeof rider);
        return ret;
    }
    if(current==R::placeCar && args[0]==car.a){memcpy(&padPosition,&args[2],sizeof(Vector3));++setDowns;return ret;}
    if(current==R::faceCar && args[0]==car.a)return ret;
    if(medicPosition && current==0x6C660BB25792A0F9ull && args[0]==unitDriver.a){
        memcpy(ret,&*medicPosition,sizeof(Vector3));return ret;
    }
    if(missingExitRoad){
        if(current==0x34DBCCABDC3002B3ull || current==patrol::TrafficStop::roadSide || current==R::onRoad)return ret;
    }
    if(exitPoint && current==0x6C660BB25792A0F9ull && args[0]==civilian.a){
        memcpy(ret,&*exitPoint,sizeof(Vector3));return ret;
    }
    if(current==patrol::PatrolSiren::setLights){if(args[2])++nativeSirenStarts;return ret;}
    if(twoInCar){
        const bool passenger=args[0]==crashPassenger.a;
        if(current==0xE5D157829F6B52FEull && (passenger?passengerSeated:driverSeated)){memcpy(ret,&fleeingVehicle,sizeof(fleeingVehicle));return ret;}
        if(current==0x8F49AC9944BF22DDull && args[0]==fleeingVehicle.a && int(args[2])==0 && passengerSeated){memcpy(ret,&crashPassenger,sizeof(crashPassenger));return ret;}
        if(current==0x4C80A64DFE011982ull && ((passenger && passengerSeated) || (args[0]==civilian.a && driverSeated)))return ret;
        if(current==0xEA19D1F9563AA0E3ull){ret[0]=3;return ret;}
        if(current==0x5B6F41FD2C24319Eull && args[2]==fleeingVehicle.a){
            (passenger?passengerSeated:driverSeated)=false;return ret;
        }
        if(current==R::health && passenger){ret[0]=passengerHealth;return ret;}
        if(current==R::heal && passenger){passengerHealth=int(args[2]);return ret;}
    }
    if(remoteFire){
        if(current==0x6C660BB25792A0F9ull && args[0]==unitDriver.a){memcpy(ret,&firefighter,sizeof(firefighter));return ret;}
        if(current==0x80BB7D9E49B9049Aull){*reinterpret_cast<Vector3*>(args[0])=officerPosition;ret[0]=1;return ret;}
        if(current==0x9CE61954D5D63565ull){*reinterpret_cast<float*>(args[2])=officerPosition.z;reinterpret_cast<float*>(args[3])[2]=1;ret[0]=1;return ret;}
        if(current==0x1FBF2ED19E1C9F48ull){++fireWalks;return ret;}
    }
    switch(current) {
        case 0x8173B594DC070A03ull:
            expect(args.size()==4 && args[0]==player.a && int(args[3])==-1);
            if(provideRoster)*reinterpret_cast<uintptr_t*>(args.at(2))=reinterpret_cast<uintptr_t>(patientRoster.data());
            return ret;
        case 0xE5D157829F6B52FEull:
            if(provideRoster && (args[0]==civilian.a || args[0]==crashPassenger.a || args[0]==thirdPatient.a))return ret;
            return call();
        case R::health:
            if(provideRoster && args[0]==thirdPatient.a){ret[0]=thirdHealth;return ret;}
            if(provideRoster && args[0]==crashPassenger.a){ret[0]=passengerHealth;return ret;}
            ret[0]=args.at(0)==civilian.a?patientHealth:100;return ret;
        case 0x0D0FF113D58B1E2Aull:ret[0]=rising && args[0]==civilian.a;return ret;
        case 0xA7E3A4AAB81B1688ull:ret[0]=ragdollActive && args[0]==civilian.a;return ret;
        case 0x5ACC207E04945AEFull:
            if(ragdollActive && args[0]==civilian.a){memcpy(ret,&ragdollSpeed,sizeof(float));return ret;}
            if(unitCarSpeed>0 && args[0]==car.a){memcpy(ret,&unitCarSpeed,sizeof(float));return ret;}
            return call();
        case 0x61CD95DFD9F4170Full:++unitHalts;return ret;
        case R::approach:
            if(args[2]==car.a && (args[0]==partner.a || args[0]==unitDriver.a)){
                expect(args[4]==9000);return ret;
            }
            if(args[0]==partner.a && (args[4]==9000 || args[4]==16000)){
                expect(args.size()==7 && (!supportFocus.valid() || args[2]==supportFocus.a));
                ++supportWalks;return ret;
            }
            if(args[0]==unitDriver.a){++crewWalks;memcpy(&crewStop,&args.at(5),sizeof(crewStop));}
            if(args[0]!=civilian.a)return call();
            expect(args.size()==7 && args[2]==unitDriver.a && args[4]==3000);
            ++recoverySteps;return ret;
        case 0xEEACAC53A52DC2BFull:
            if(args[0]==partner.a){
                expect(args.size()==8 && (!supportFocus.valid() || args[2]==supportFocus.a));
                ++supportTurns;return ret;
            }
            return call();
        case patrol::Escort::clearNow:
            expect(args.size()==4 && args[0]==civilian.a && !args[2] && !args[3] &&
                   prone && !rising && !dying && patientHealth==patientMaximum);
            if(cuffs)expect(patrol::stage==patrol::Custody::Cuffed && patrol::suspect==civilian &&
                patrol::officer==player && ragdollActive && !foreignAttach && !carrierTarget.valid() &&
                !otherCarrier.valid() && !patrol::playerEscort.person.valid() && !mission);
            ++recoveryResets;return ret;
        case 0xD8B095E444631F88ull:
            expect(args[0]==civilian.a && recoveryResets>recoveryWalks);
            ++recoveryWalks;return ret;
        case R::groundChase:
            expect(args.size()==5 && args[0]==unitDriver.a && args[2]==civilian.a && args[4]==0);
            ++chaseOrders;return ret;
        case 0x0225E7D183F9CCF4ull:expect(args[0]==car.a);++crewHaltReleases;return ret;
        case R::chaseGap:expect(args[0]==unitDriver.a && args.size()==3);return ret;
        case R::followVehicle: {
            float speed=0;memcpy(&speed,&args.at(6),sizeof(speed));
            expect(args.size()==10 && args[0]==unitDriver.a && args[2]==car.a && args[4]==fleeingVehicle.a);
            expect(speed==testTopSpeed && args[7]==patrol::FlightDrive::avoidTraffic && args[8]==20);
            ++followOrders;return ret;
        }
        case 0xA912A57F27C6BAF8ull:ret[0]=dying && args[0]==civilian.a;return ret;
        case 0x3893EDB145357016ull:
            if(args[0]==civilian.a){if(!unknownPose)ret[0]=args[2]==patrol::style("skel_head")?1:2;return ret;}return call();
        case 0xCB97E35A7D305AF1ull:
            if(args[0]==civilian.a){Vector3 at{prone && args[2]==1?1.3f:0.f,0,!prone && args[2]==1?1.7f:.2f,0};memcpy(ret,&at,sizeof(at));return ret;}return call();
        case R::revive:expect(args[0]==civilian.a);dying=false;++revived;return ret;
        case 0xB92F63573DF1AF55ull:
            if(args[0]==partner.a)partnerSeat=int(args[5]);else aboard=!refuseSeat;
            ++boardOrders;return ret;
        case 0x62CC82FFB7FEBD6Aull:++wanderOrders;return ret;
        case 0xE9D4698BB68E2D07ull: // set as no longer needed
            if(*reinterpret_cast<const Ped*>(args.at(0))==civilian)++victimReleases;
            return call();
        case 0xF043FD1068E2C789ull:retainedDriver=args[2]?args[0]:0;return ret;
        case 0xF206D80B2D261FB3ull:++lightDraws;return ret;
        case R::pedInCombat:ret[0]=args[0]==unitDriver.a?officerFighting:hostile && args[0]==civilian.a;return ret;
        case R::pedShooting:
            ret[0]=args[0]==unitDriver.a?officerFiring:(suspectFiring && args[0]==civilian.a) || (secondShooter && args[0]==secondShooter);
            return ret;
        case R::pedArmed:
            if(args[0]==unitDriver.a)ret[0]=officerArmed;
            else ret[0]=(suspectArmed && args[0]==civilian.a) || (secondShooter && args[0]==secondShooter);
            return ret;
        case R::pedOwnsWeapon:if(args[0]==unitDriver.a){ret[0]=officerOwnsSidearm;return ret;}return call();
        case R::selectWeapon:
            if(args[0]!=unitDriver.a)return call();
            expect(officerOwnsSidearm && args.size()==8 && args[2]==R::serviceSidearm && args[3]==1);
            ++sidearmSelections;officerArmed=sidearmSelects;return ret;
        case 0xE9500D321E10C3EDull:
            if(args[0]==unitDriver.a){++crewClears;officerFighting=false;return ret;}
            return call();
        case 0xF8453B7B0E991B7Bull:
            if(args[0]!=unitDriver.a)return call();
            expect(officerArmed); // Never sent to fight without a confirmed firearm.
            ++backupCombat;combatSubject=args[2];officerFighting=combatTaskTakes;return ret;
        case 0x4F356FBD18C5D992ull:if(args[0]==unitDriver.a){++heldScene;return ret;}return call();
        case 0x656F4E4D7BF52DB0ull:expect(!args[2] && !args[3] && !args[4]);return ret;
        case 0xE2F865451423ED79ull:expect(args[2]==1);return ret;
        case 0x6AD351829D60F5F1ull:lampMode=int(args[2]);return ret;
        case 0x313396396BBC68B5ull:expect(lampMode==(args[2]?2:0));if(args[2])++sirenOn;return ret;
        case 0x805BFB3500369134ull:ret[0]=1;return ret;
        case patrol::itemSlot:
            for(const auto& extra:stationEquipment)if(args[0]==extra[1]){ret[0]=extra[0];return ret;}
            if(args[0]==0x123abc || args[0]==0xf2ab3402u){ret[0]=patrol::liverySlot;return ret;}return call();
        case patrol::removePart:
            if(args[2]==0x123abc){serviceLivery=0;return ret;}return call();
        case patrol::installPart:
            expect(spawnedModel!=0x58fc7079f9a30abaull);
            for(unsigned e=0;e<std::size(stationEquipment);++e)if(args[2]==stationEquipment[e][1]){
                expect(!aboard && !playerAboard);extraFits|=1u<<e;++extraWrites;return ret;
            }
            if(args[2]==R::stationSiren || args[2]==0xdf00dd2cu){installedSiren=unsigned(args[2]);return ret;}
            if(args[2]==::fleet::keyLentoLights && blockDirectLights && !presetCount)return ret;
            if(args[2]==0xfec0d8cau){
                expect(spawnedModel==::fleet::montagne.model);
                if(acceptMontagneDecal)installedLivery=unsigned(args[2]);
                return ret;
            }
            if(args[2]==0xec172ba9u && !aboard){
                expect(args.size()==3 && args[0]==car.a && !playerAboard);
                ++preSeatWhites;
                if(factoryPaintTest && !rejectWhite)carPaint=::fleet::stationPaint;
                return ret;
            }
            if(args[2]==0xec172ba9u && factoryPaintTest){
                expect(args.size()==3);
                expect(aboard && crewModel==::fleet::keyLentoOfficer);
                ++paintInstalls;if(!rejectWhite)carPaint=0x07446f7bu;return ret;
            }
            if(args[2]==0x123abc){serviceLivery=0x123abc;return ret;}
            if(args[2]==0xf2ab3402u && (serviceLivery || blockedPart==args[2]))return ret;
            if(spawnedModel==R::types[2].model)for(unsigned i=0;i<std::size(fittings);++i)
                if(args[2]==fittings[i][1]){if(args[2]!=blockedPart)fitted|=1u<<i;return ret;}
            if(args[2]==0xf2ab3402u || args[2]==0xcdd37f04u){serviceLivery=static_cast<unsigned>(args[2]);return ret;}return call();
        case patrol::getPart:
            if(spawnedModel==R::types[1].model && args[2]==R::airLightSlot)return call(); // the helicopter's own searchlight
            for(unsigned e=0;e<std::size(stationEquipment);++e)if(args[2]==stationEquipment[e][0]){
                if(extraFits&(1u<<e))ret[0]=stationEquipment[e][1];
                return ret;
            }
            if(args[2]==R::sirenSlot){ret[0]=installedSiren;return ret;}
            if(args[2]==0xace68306u){ret[0]=carPaint==0x07446f7bu?0xbe2ab100u:carPaint==::fleet::stationBlack?::fleet::blackSpecular:carPaint==::fleet::riderA.layer?::fleet::riderA.specular:0;return ret;}
            if(spawnedModel==R::types[2].model)for(unsigned i=0;i<std::size(fittings);++i)
                if(args[2]==fittings[i][0]){if(fitted&(1u<<i))ret[0]=fittings[i][1];return ret;}
            if(args[2]==patrol::liverySlot && (spawnedModel==R::types[2].model || spawnedModel==R::types[3].model)){ret[0]=serviceLivery;return ret;}return call();
        case patrol::blockAmbientEvents: if(args.at(0)==unitDriver.a || args.at(0)==partner.a)return ret;return call();
        case R::occupiedAt: {
            Vector3 probe{};memcpy(&probe,args.data(),sizeof(probe));
            if(!args[5])return call(); // Vehicle-only placement query
            expect(args.size()==11 && !args[3] && args[4] && args[5] && !args[6] && !args[7]);
            ++spawnChecks;ret[0]=blockedRoad || (blockSouth && probe.y<officerPosition.y);
            return ret;
        }
        case R::headingFromVector: {
            float dx=0,dy=0;memcpy(&dx,&args[0],sizeof(dx));memcpy(&dy,&args[1],sizeof(dy));
            const float heading=std::atan2(-dx,dy);
            memcpy(ret,&heading,sizeof(heading));return ret;
        }
        case patrol::modelOf: ret[0]=args.at(0)==car.a?spawnedModel:crewModel;return ret;
        case R::chase: expect(args.at(0)==unitDriver.a); ++airOrders; return ret;
        case R::maxHealth: ret[0]=args[0]==civilian.a?patientMaximum:100;return ret;
        case R::heal:
            if(provideRoster && args.at(0)==thirdPatient.a){thirdHealth=int(args.at(2));return ret;}
            if(provideRoster && args.at(0)==crashPassenger.a){passengerHealth=int(args.at(2));return ret;}
            expect(args.at(0)==civilian.a); patientHealth=int(args.at(2));return ret;
        case R::fires: ret[0]=sceneFires;return ret;
        case R::extinguish: if(!fireLingers)sceneFires=0;return ret;
        case 0x61E3F9C208A4F29D: if(args[0]==partner.a)partnerSeat=int(args[4]);else aboard=!refuseSeat;return ret;
        case 0x8F49AC9944BF22DD:
            if(args[0]==fleeingVehicle.a) {
                if(driverSeated && int(args[2])==-1)memcpy(ret,&civilian,sizeof(civilian));
            }
            else if(seatThief.valid() && int(args[2])==-1)memcpy(ret,&seatThief,sizeof(seatThief));
            else if(int(args[2])==partnerSeat && partnerSeat>=-1)memcpy(ret,&partner,sizeof(partner));
            else if(int(args.at(2))==-1 && aboard) memcpy(ret,&unitDriver,sizeof(unitDriver));
            return ret;
        case 0x5B6F41FD2C24319E: if(args[0]==partner.a)partnerSeat=-2;else aboard=false;return ret;
        case 0x4C80A64DFE011982: ret[0]=!(patientFootGap && args[0]==civilian.a) && !(args.at(0)==unitDriver.a && aboard) && !(args[0]==partner.a && partnerSeat>=-1);return ret;
        case 0x355B131B1FAD3E4E: ret[0]=!(((aboard || seatThief.valid()) && int(args.at(2))==-1) ||(playerAboard && int(args.at(2))==0));return ret;
        case 0x066C9A3A33F10EBF: if(reinterpret_cast<Ped*>(args[0])->a==partner.a)partnerSeat=-2;else{++crewRemovals;aboard=false;}return ret;
        case 0x73B58F071DF56F62: ++carRemovals;return ret;
        case 0xBE729DC69D64058B: ++carReleases;return ret;
        default:return call();
    }
}
}
// Recovery takes two upright looks 3 s apart. The first never ends care.
static void secondLook(patrol::Responders::Assignment& a){expect(a.uprightSince && !a.aided);if(a.uprightSince)a.uprightSince-=3000;}
static void exerciseResponders() {
    using namespace patrol;
    using namespace responder_test;
    const auto previous=vh::runtime; auto oldPath=path;path.clear();
    {
        const auto oldPending=pending,oldProcessing=processing;
        const auto oldQueue=assistanceQueue;
        const auto oldBusy=busy;const auto oldMessage=message;
        processing=Request{Action::Drag,0,shift};pending.reset();assistanceQueue.clear();busy=true;
        enqueueLocked(Request{Action::MarkTowVehicle,0,shift,{},true,car});
        enqueueLocked(Request{Action::Tow,0,shift});
        enqueueLocked(Request{Action::Tow,0,shift});
        enqueueLocked(Request{Action::RequestEMS,0,shift,unitDriver});
        enqueueLocked(Request{Action::RequestEMS,0,shift,partner});
        expect(assistanceQueue.size()==4 && assistanceQueue[1].doorCar==car && assistanceQueue[2].target==unitDriver);
        for(auto action:{Action::RequestFire,Action::RequestGround,Action::RequestAir,Action::Coroner,Action::Flatbed})
            enqueueLocked(Request{action,0,shift});
        expect(assistanceQueue.size()==8 && message.find(L"full")!=std::wstring::npos);
        for(int n=0;n<12;++n)enqueueLocked(Request{Action::RequestGround,0,shift});
        expect(assistanceQueue.size()==20);
        completeRequestLocked();expect(busy && pending && pending->action==Action::MarkTowVehicle);
        processing=std::exchange(pending,{});completeRequestLocked();expect(pending && pending->action==Action::Tow && pending->doorCar==car);
        pending=oldPending;processing=oldProcessing;assistanceQueue=oldQueue;busy=oldBusy;message=oldMessage;
    }
    vh::runtime.call=invoke;
    vh::runtime.spawn=[](uint64_t model,Vector3 p,float,Vehicle* out)->BOOL {
        spawnedModel=model;pairSpawned=false;aboard=false;partnerSeat=-2;serviceLivery=0;fitted=0;padPosition=p;*out=car;return TRUE;
    };
    vh::runtime.spawnPed=[](uint64_t key,Vector3,float,Ped* out)->BOOL {crewModel=key;*out=pairSpawned?partner:unitDriver;pairSpawned=true;return TRUE;};
    sync(true,nullptr,{});alive=true;officerPosition={};padOccupied=false;noRoad=false;unitTest=true;
    modelLoaded=true; acceptPreset=true;acceptRoof=true;installedRim=::fleet::stockRim(::fleet::marked[0]);
    Responders service;
    {
        Responders::Unit walking;
        using Order=Responders::Unit::FootOrder;
        expect(walking.approachOrder(civilian,24.f,1000)==Order::Walk);
        expect(walking.approachOrder(civilian,19.f,4500)==Order::Continue);
        expect(walking.approachOrder(civilian,14.f,8000)==Order::Continue);
        expect(walking.approachOrder(civilian,14.f,14000)==Order::Walk);
        expect(walking.approachOrder(civilian,14.f,20000)==Order::Walk);
        expect(walking.approachOrder(civilian,14.f,26000)==Order::Blocked);
        expect(walking.approachOrder(player,12.f,27000)==Order::Walk && walking.footRetries==0);
    }
    Vector3 curb{},start{};float direction=0;
    expect(Responders::roadApproach(player,curb,start,direction) && start.y<curb.y && direction==0.f);
    blockSouth=true;
    expect(Responders::roadApproach(player,curb,start,direction) && start.y>=curb.y && distance(start,curb)>=20.f);
    blockSouth=false;blockedRoad=true;
    expect(!Responders::roadApproach(player,curb,start,direction));
    blockedRoad=false;
    {
        // 0.6.0: ground backup searches roads around a validated live suspect,
        // separated from the officer, and falls back to the officer otherwise.
        const auto savedPeds=incidentPeds;const auto savedSuspect=suspect;const auto savedFollower=followerPosition;
        const auto savedStage=stage;const auto savedDriver=trafficStop.driver;const bool savedCuffs=cuffs;
        incidentPeds={};trafficStop.driver={};stage=Custody::None;cuffs=false;suspect={};
        expect(!Responders::backupSubject(player).valid());
        suspect=civilian;followerPosition={0,80.f,0,0};
        expect(Responders::backupSubject(player)==civilian);
        Vector3 nearSuspect{},suspectStart{};float course=0;
        expect(Responders::roadApproachAt(followerPosition,nearSuspect,suspectStart,course));
        expect(distance(nearSuspect,followerPosition)<distance(nearSuspect,officerPosition));
        followerPosition={0,200.f,0,0};
        expect(!Responders::backupSubject(player).valid()); // Not plausibly this scene.
        // A moving pursuit has its own seat-verified target. The timed
        // tracker blip, a distant officer and an empty incident list must
        // not pull the crew back to the player.
        const auto savedLocator=trafficLocator;
        suspect={};trafficLocator.start(civilian,fleeingVehicle,0);
        expect(!Responders::backupSubject(player).valid());
        driverSeated=true;
        expect(Responders::backupSubject(player)==civilian);
        cuffs=true;expect(!Responders::backupSubject(player).valid());cuffs=false;
        // With the best lane occupied by the officer, another suspect-side
        // lane must win rather than falling back to an officer spawn.
        followerPosition={0,45.f,0,0};
        Responders::Unit assignment{};
        expect(Responders::patrolRoad(player,assignment,suspectStart,course));
        expect(distance(assignment.scene,followerPosition)<.01f && distance(suspectStart,officerPosition)>=20.f &&
               distance(suspectStart,followerPosition)<distance(suspectStart,officerPosition));
        trafficLocator={};
        const auto savedIncidentCar=incidentVehicle;
        const auto savedTaskId=busyTask;
        incidentVehicle=fleeingVehicle;incidentPeds[0]=civilian;busyTask=-1;
        expect(!Responders::groundPursuit(player).driver.valid()); // Waiting at the store.
        busyTask=227;
        expect(Responders::groundPursuit(player).driver==civilian);
        driverSeated=false;
        expect(!Responders::groundPursuit(player).driver.valid());
        busyTask=savedTaskId;incidentVehicle=savedIncidentCar;incidentPeds={};
        trafficLocator=savedLocator;suspect=civilian;
        followerPosition={0,80.f,25.f,0};
        expect(!Responders::backupSubject(player).valid()); // Another level.
        followerPosition={0,80.f,0,0};cuffs=true;
        expect(!Responders::backupSubject(player).valid()); // Already restrained.
        cuffs=false;alive=false;
        expect(!Responders::backupSubject(player).valid()); // Gone.
        alive=true;
        incidentPeds=savedPeds;suspect=savedSuspect;followerPosition=savedFollower;
        stage=savedStage;trafficStop.driver=savedDriver;cuffs=savedCuffs;
        puts("Ground backup anchors its road search at a live, nearby, unrestrained suspect, else at the officer.");
    }
    blockedRoad=true;
    expect(!Responders::ambulanceApproach(player,{11,0,0,0},curb,start,direction));
    expect(service.request(Action::RequestEMS,player,shift,appearanceReady).find(L"No clear service road")!=std::wstring::npos);
    expect(!service.units[2].car.valid() && spawnChecks>=12);blockedRoad=false;
    {
        // The mock road accepts every point, including an occupied lane
        // directly under the casualty. Reject it and use the closest clear ring.
        const Vector3 casualty{11.f,0.f,0.f,0};
        blockSouth=true;
        expect(Responders::ambulanceApproach(player,casualty,curb,start,direction));
        expect(curb.y>=0.f && std::abs(distance(casualty,curb)-7.f)<.01f &&
               distance(curb,officerPosition)>=4.f && distance(start,curb)>=20.f);
        blockSouth=false;
    }
    patientHealth=0;expect(!Responders::injured(civilian) && !service.selectPatient(player,{},false).valid());
    dying=true;expect(Responders::injured(civilian));dying=false;
    patientHealth=35;mission=true;expect(!service.selectPatient(player,{},false).valid());mission=false;
    const auto oldStory=storyPed;storyPed=civilian;expect(!service.selectPatient(player,{},false).valid());storyPed=oldStory;
    {
        // Reported pattern: 10 -> 150 followed by two 150 -> 150 revives.
        // Restored health alone must neither restart treatment nor clear EMS.
        const auto prevSuspect=suspect;
        const auto prevVehicle=officerCar;
        const bool prevCuffs=cuffs;
        suspect={};officerCar={};cuffs=false;
        Responders::Unit patient;
        patient.focus=civilian;patient.crew=unitDriver;patient.scene=position(civilian);
        patientHealth=10;patientMaximum=150;dying=true;prone=true;
        auto assessPatient=[&]{service.work(patient,Action::RequestEMS,player);};
        assessPatient();assessPatient();
        expect(patientHealth==150 && !patient.aided && revived==1 && patient.nextRevive);
        assessPatient();expect(!recoverySteps && revived==1);
        patient.nextRevive=1;
        rising=true;prone=false;
        assessPatient();expect(!recoverySteps && !patient.aided && revived==1);
        rising=false;prone=true;cuffs=true;
        assessPatient();expect(!recoverySteps && !patient.aided && revived==1);
        cuffs=false;
        assessPatient();assessPatient();
        expect(recoverySteps==1 && !patient.aided && revived==1);
        expect(!recoveryResets && !recoveryWalks && patient.recoveryCheck);
        patient.recoveryCheck=1;
        rising=true;assessPatient();rising=false;
        cuffs=true;assessPatient();cuffs=false;
        suspect=civilian;assessPatient();suspect={};
        officerCar=car;assessPatient();officerCar={};
        expect(!recoveryResets && !recoveryWalks && !patient.aided);
        assessPatient();assessPatient();
        expect(recoveryResets==1 && recoveryWalks==1 && !patient.recoveryCheck &&
               !patient.aided && revived==1 && recoverySteps==1);
        expect(!service.needsCare(civilian)); // No general dispatch to healthy bystanders.
        auto expired=patient;
        expired.phase=Responders::Phase::Working;expired.shiftId=shift;
        expired.partner=partner;expired.car=car;expired.kind=2;expired.markings=true;
        // The 30 s window now runs from the latest revive or reset.
        service.tick(expired,Responders::types[2],player,(std::max)(expired.assessment,expired.lastAid)+30001);
        expect(!expired.aided && expired.phase==Responders::Phase::Boarding && service.needsCare(civilian));
        aboard=false;partnerSeat=-2;boardOrders=0;
        auto retry=Responders::Unit{};
        retry.focus=civilian;retry.crew=unitDriver;retry.scene=position(civilian);
        service.work(retry,Action::RequestEMS,player);
        service.work(retry,Action::RequestEMS,player);
        expect(!retry.aided && retry.recoveryStep && revived==1 && recoveryResets==1 && recoverySteps==2);
        prone=false;
        assessPatient();secondLook(patient);assessPatient();expect(patient.aided && revived==1 && !service.needsCare(civilian));
        service.unconfirmed.clear();
        // Test 23: health rose from 10 to 150 but physics remained active.
        patient={};patient.focus=civilian;patient.crew=unitDriver;patient.scene=position(civilian);
        patientHealth=10;prone=true;ragdollActive=true;
        assessPatient();assessPatient();
        expect(patientHealth==150 && revived==2 && !patient.ragdollSince && !patient.aided);
        patient.nextRevive=1;assessPatient();assessPatient();
        expect(patient.ragdollSince && !patient.recoveryStep && !patient.recoveryReset);
        auto elapsed=[&]{patient.ragdollSince=GetTickCount64()-7000;assessPatient();};
        rising=true;elapsed();rising=false;expect(!patient.ragdollSince);
        ragdollSpeed=1.f;elapsed();ragdollSpeed=0.f;expect(!patient.ragdollSince);
        dying=true;elapsed();dying=false;expect(!patient.ragdollSince);
        cuffs=true;elapsed();cuffs=false;expect(!patient.ragdollSince);
        suspect=civilian;elapsed();suspect={};expect(!patient.ragdollSince);
        officerCar=car;elapsed();officerCar={};expect(!patient.ragdollSince);
        patient.ragdollPosition.x+=1.f;elapsed();expect(patient.ragdollSince && !patient.recoveryReset);
        expect(recoveryResets==1 && recoveryWalks==1 && recoverySteps==2);
        elapsed();elapsed();
        expect(patient.recoveryReset && !patient.aided && recoveryResets==2 && recoveryWalks==1 &&
               recoverySteps==2 && revived==2);
        ragdollActive=false;rising=true;prone=false;
        assessPatient();expect(!patient.aided);
        rising=false;unknownPose=true;
        assessPatient();expect(!patient.aided && recoveryResets==2 && revived==2);
        unknownPose=false;assessPatient();secondLook(patient);assessPatient();expect(patient.aided && recoveryResets==2);
        // Test 27: 10 -> 150, feet flagged on the ground, still ragdolled and cuffed.
        // A prisoner must never receive the ambient step/wander or a task clear mid-carry.
        const auto oldOfficer=officer;const auto oldStage=stage;const auto oldHold=cuffedHold;
        const auto priorBlock=reactionBlocked,priorKeep=keepingCivilian;
        patient={};patient.focus=civilian;patient.crew=unitDriver;patient.scene=position(civilian);
        suspect=civilian;officer=player;stage=Custody::Cuffed;cuffs=true;cuffedHold={};
        patientHealth=10;ragdollActive=prone=true;
        stage=Custody::Dragging;assessPatient();assessPatient();stage=Custody::Cuffed;
        carrierTarget=civilian;assessPatient();assessPatient();carrierTarget={};
        expect(revived==2 && patientHealth==10);
        assessPatient();assessPatient();
        expect(revived==3 && patientHealth==150 && !patient.aided);
        patient.nextRevive=1;assessPatient();expect(patient.ragdollSince);
        auto protectedPatient=[&]{elapsed();expect(!patient.ragdollSince && !patient.recoveryReset && !patient.aided);};
        mission=true;protectedPatient();mission=false;
        otherCarrier=unitDriver;protectedPatient();otherCarrier={};
        carrierTarget=civilian;protectedPatient();carrierTarget={};
        subjectHeld=true;protectedPatient();subjectHeld=false;
        foreignAttach=true;protectedPatient();foreignAttach=false;
        custodyCarry.person=civilian;protectedPatient();custodyCarry={};
        playerEscort.person=civilian;protectedPatient();playerEscort={};
        transportEscort().person=civilian;protectedPatient();transportEscort()={};
        pickupSubject=civilian;protectedPatient();pickupSubject={};
        officer=unitDriver;protectedPatient();officer=player;
        cuffs=false;protectedPatient();cuffs=true;
        liftState=4;protectedPatient();liftState=3;protectedPatient();liftState=0;
        expect(recoveryResets==2 && revived==3);
        assessPatient();expect(patient.ragdollSince && !patient.recoveryReset);
        elapsed();elapsed();
        expect(patient.recoveryReset && !patient.aided && recoveryResets==3 && revived==3 &&
               recoverySteps==2 && recoveryWalks==1 && cuffs && !cuffedHold.check);
        ragdollActive=false;assessPatient();expect(!patient.aided && !cuffedHold.check);
        prone=false;assessPatient();
        expect(cuffedHold.check); // held from the first look, or they could walk off
        secondLook(patient);assessPatient();
        expect(patient.aided && cuffs && stage==Custody::Cuffed && cuffedHold.check);
        suspect={};officer=oldOfficer;stage=oldStage;cuffedHold=oldHold;cuffs=false;
        reactionBlocked=priorBlock;keepingCivilian=priorKeep;
        puts("EMS reset only the officer's unclaimed cuffed ragdoll once and restored the hold after standing.");
        Responders::Assignment escaped;
        escaped.focus=civilian;escaped.crew=unitDriver;escaped.scene=position(civilian);
        escaped.scene.x+=26.f;patientHealth=35;
        Responders::treat(escaped,player,1);
        expect(escaped.unavailable && !escaped.aided && patientHealth==35);
        puts("EMS required an upright pose after collapse and rejected a still-injured runaway.");
        puts("EMS reset a stationary full-health ragdoll once and ignored motion, custody, vehicles and get-up.");
        patientMaximum=100;patientHealth=35;revived=0;recoverySteps=0;
        suspect=prevSuspect;officerCar=prevVehicle;cuffs=prevCuffs;
        puts("EMS waited for get-up, reset a failed ambient step once and allowed a prone retry without reviving twice.");
    }
    {
        // 0.6.0 KL-STAB: our stabbing victim is a mission entity. After the revive,
        // 150 -> 149/148 losses re-ran it and the stationary ragdoll reset never fired.
        const auto prevSuspect=suspect;const auto prevVehicle=officerCar;const bool prevCuffs=cuffs;
        const auto prevCivilians=incidentCivilians;const bool prevMission=mission;
        suspect={};officerCar={};cuffs=false;
        incidentCivilians={civilian,Ped{}};mission=true;
        // Later blocks count from these; restore them at the end.
        const auto baseRevived=revived;const auto baseResets=recoveryResets;
        const auto baseSteps=recoverySteps;const auto baseWalks=recoveryWalks;const auto baseWanders=wanderOrders;
        Responders::Unit victim;
        victim.focus=civilian;victim.crew=unitDriver;victim.scene=position(civilian);
        patientHealth=10;patientMaximum=150;dying=true;prone=true;ragdollActive=true;ragdollSpeed=0.f;
        auto assessVictim=[&]{service.work(victim,Action::RequestEMS,player);};
        assessVictim();assessVictim();
        expect(patientHealth==150 && revived==baseRevived+1 && victim.lastAid && !victim.aided);
        // Live sequence 10 -> 150 -> 149 -> 148 with no re-collapse: topped up, never revived again.
        patientHealth=149;victim.nextRevive=1;assessVictim();
        expect(patientHealth==150 && revived==baseRevived+1 && victim.minorLosses==1 && victim.ragdollSince);
        expect(recoveryResets==baseResets && !victim.recoveryReset);
        // 148 while still for 4 s: our own mission victim gets the one-time reset.
        patientHealth=148;victim.nextRevive=1;victim.ragdollSince=GetTickCount64()-7000;
        victim.ragdollPosition=position(civilian);
        const auto beforeReset=victim.lastAid;
        assessVictim();
        expect(victim.recoveryReset && recoveryResets==baseResets+1 && revived==baseRevived+1 &&
               victim.minorLosses==2 && patientHealth==150 && victim.lastAid>=beforeReset);
        // Upright proof is still required before EMS reports the patient mobile.
        ragdollActive=false;prone=false;unknownPose=true;
        assessVictim();expect(!victim.aided);
        unknownPose=false;assessVictim();
        secondLook(victim);assessVictim();
        expect(victim.aided && recoveryResets==baseResets+1 && revived==baseRevived+1);
        // Genuine re-collapse is revived again: fatal flag, then a >10% loss.
        Responders::Unit relapse;
        relapse.focus=civilian;relapse.crew=unitDriver;relapse.scene=position(civilian);
        patientHealth=10;dying=true;prone=true;ragdollActive=true;
        auto assessRelapse=[&]{service.work(relapse,Action::RequestEMS,player);};
        assessRelapse();assessRelapse();
        expect(revived==baseRevived+2 && relapse.lastAid && patientHealth==150);
        patientHealth=149;dying=true;relapse.nextRevive=1;assessRelapse();
        expect(revived==baseRevived+3 && patientHealth==150 && !relapse.minorLosses);
        patientHealth=120;relapse.nextRevive=1;assessRelapse();
        expect(revived==baseRevived+4 && patientHealth==150 && !relapse.minorLosses);
        ragdollActive=false;prone=false;dying=false;
        // Reset is limited to our own victims: never other scripts, the suspect or custody.
        expect(Responders::resettablePatient(civilian));
        incidentCivilians={};expect(!Responders::resettablePatient(civilian));
        const auto oldScenePatient=incidentPeds[0];incidentPeds[0]=civilian;
        expect(Responders::resettablePatient(civilian));
        Responders::Unit shot;shot.focus=civilian;shot.crew=unitDriver;shot.scene=position(civilian);
        patientHealth=10;prone=true;ragdollActive=true;
        auto assessShot=[&]{service.work(shot,Action::RequestEMS,player);};
        assessShot();assessShot();expect(patientHealth==150 && !shot.aided);
        shot.nextRevive=1;assessShot();expect(shot.ragdollSince);
        shot.ragdollSince=GetTickCount64()-7000;assessShot();expect(shot.recoveryReset && !shot.aided);
        ragdollActive=false;prone=false;assessShot();secondLook(shot);assessShot();expect(shot.aided);
        suspect=civilian;expect(!Responders::resettablePatient(civilian));suspect={};
        incidentPeds[0]=oldScenePatient;
        mission=false;expect(Responders::resettablePatient(civilian));mission=true;
        incidentCivilians={civilian,Ped{}};
        suspect=civilian;expect(!Responders::resettablePatient(civilian));suspect={};
        cuffs=true;expect(!Responders::resettablePatient(civilian));cuffs=false;
        {
            // A failed tackle leaves our Shots Fired suspect Fled, uncuffed and still the
            // current suspect. EMS healed them but the suspect guard skipped the reset.
            const auto fledPeds=incidentPeds;const auto fledVictims=incidentCivilians;
            const auto fledOfficer=officer,fledReleased=releasedWithCustody;const auto fledStage=stage;
            const auto fledTask=busyTask,fledTaskStatus=simulatedTaskStatus;
            incidentCivilians={};incidentPeds={};incidentPeds[0]=civilian;releasedWithCustody={};
            suspect=civilian;officer=player;stage=Custody::Fled;
            Responders::Unit fledCase;
            auto assessFled=[&]{service.work(fledCase,Action::RequestEMS,player);};
            auto healFled=[&](bool limp){
                fledCase={};fledCase.focus=civilian;fledCase.crew=unitDriver;fledCase.scene=position(civilian);
                patientHealth=10;prone=true;ragdollActive=limp;
                assessFled();assessFled();
                expect(patientHealth==150 && !fledCase.aided && !fledCase.recoveryReset);
                fledCase.nextRevive=1;
            };
            auto matureFled=[&]{
                fledCase.ragdollSince=GetTickCount64()-7000;fledCase.ragdollPosition=position(civilian);assessFled();
            };
            auto fledResets=recoveryResets;const auto fledWalks=recoveryWalks;auto fledSteps=recoverySteps;
            expect(Responders::resettablePatient(civilian));
            healFled(true);assessFled();
            expect(fledCase.ragdollSince && !fledCase.recoveryReset && recoveryResets==fledResets);
            // Everyone else who may own this person keeps them, and restarts the four seconds.
            auto keptFled=[&]{
                matureFled();
                expect(!fledCase.ragdollSince && !fledCase.recoveryReset && !fledCase.aided && recoveryResets==fledResets);
            };
            for(auto held:{Custody::Stopped,Custody::Arresting,Custody::Cuffed,Custody::Dragging,Custody::Seated}){
                stage=held;expect(!Responders::resettablePatient(civilian));keptFled();
            }
            stage=Custody::Fled;
            officer=unitDriver;keptFled();officer=player;
            cuffs=true;expect(!Responders::resettablePatient(civilian));keptFled();cuffs=false;
            foreignAttach=true;keptFled();foreignAttach=false;
            otherCarrier=unitDriver;keptFled();otherCarrier={};
            carrierTarget=civilian;keptFled();carrierTarget={};
            subjectHeld=true;keptFled();subjectHeld=false;
            arrestPlaying=true;keptFled();arrestPlaying=false;
            busyTask=106;simulatedTaskStatus=1;keptFled();busyTask=fledTask;simulatedTaskStatus=fledTaskStatus;
            liftState=4;keptFled();liftState=0;
            custodyCarry.person=civilian;keptFled();custodyCarry={};
            playerEscort.person=civilian;keptFled();playerEscort={};
            transportEscort().person=civilian;keptFled();transportEscort()={};
            pickupSubject=civilian;keptFled();pickupSubject={};
            officerCar=car;keptFled();officerCar={};
            ragdollSpeed=1.f;keptFled();ragdollSpeed=0.f;
            rising=true;keptFled();rising=false;
            dying=true;keptFled();dying=false;
            // Another script's mission actor is never reset, even as our Fled retry target.
            incidentPeds={};expect(!Responders::resettablePatient(civilian));keptFled();incidentPeds[0]=civilian;
            assessFled();expect(fledCase.ragdollSince && recoveryResets==fledResets);
            matureFled();
            expect(fledCase.recoveryReset && !fledCase.aided && recoveryResets==++fledResets);
            matureFled();expect(recoveryResets==fledResets && !fledCase.aided);
            ragdollActive=false;prone=false;assessFled();secondLook(fledCase);assessFled();
            expect(fledCase.aided && stage==Custody::Fled && suspect==civilian && officer==player);
            // The scene can close around the retry target. Limp or merely prone, they get
            // one reset and never the ambient wander.
            for(bool closed:{false,true}){
                incidentPeds={};releasedWithCustody={};
                if(closed)releasedWithCustody=civilian;else incidentPeds[0]=civilian;
                expect(Responders::resettablePatient(civilian));
                healFled(true);assessFled();matureFled();
                expect(fledCase.recoveryReset && !fledCase.aided && recoveryResets==++fledResets);
                healFled(false);assessFled();
                expect(fledCase.recoveryStep && recoverySteps==++fledSteps && recoveryResets==fledResets);
                fledCase.recoveryCheck=1;assessFled();
                expect(fledCase.recoveryReset && !fledCase.aided && recoveryResets==++fledResets);
                expect(recoveryWalks==fledWalks && recoverySteps==fledSteps);
            }
            ragdollActive=false;prone=false;
            suspect={};officer=fledOfficer;stage=fledStage;releasedWithCustody=fledReleased;
            incidentPeds=fledPeds;incidentCivilians=fledVictims;
            puts("EMS reset our own uncuffed Fled suspect once, without wander, and yielded to every other hold.");
        }
        // Timeout window: 30 s from the latest aid, hard cap 60 s from assessment.
        Responders::Assignment timed;timed.assessment=1000;
        expect(!service.treatmentTimeout(timed,31000) && service.treatmentTimeout(timed,31001));
        timed.lastAid=20000;
        expect(!service.treatmentTimeout(timed,31001) && !service.treatmentTimeout(timed,50000));
        expect(service.treatmentTimeout(timed,50001));
        expect(fleetSamples.back().find("EMS / recovery unconfirmed after 49 s")!=std::string::npos);
        timed.lastAid=55000;
        expect(!service.treatmentTimeout(timed,61000) && service.treatmentTimeout(timed,61001));
        service.unconfirmed.clear();
        // The queue skips a dead second patient and says why.
        mission=false;
        Responders::Unit queue;queue.crew=unitDriver;queue.scene=position(civilian);
        queue.additionalPatients={civilian};deadSubject=true;patientHealth=35;
        expect(!service.nextPatient(queue,player,GetTickCount64()) && queue.additionalPatients.empty());
        expect(fleetSamples.back()=="EMS / next patient skipped / dead");
        deadSubject=false;queue.additionalPatients={civilian};
        {
            Responders competing;
            auto& claim=competing.units[2];
            claim.kind=2;claim.car=car;claim.focus=civilian;claim.phase=Responders::Phase::Working;
            expect(!competing.nextPatient(queue,player,GetTickCount64()) && !queue.focus.valid());
            expect(fleetSamples.back()=="EMS / next patient skipped / claimed");
            queue.additionalPatients={civilian};
        }
        expect(service.nextPatient(queue,player,GetTickCount64()) && queue.focus==civilian);
        // A patient who dies under treatment is logged before the crew stands down.
        Responders::Unit lost=queue;
        lost.phase=Responders::Phase::Working;lost.shiftId=shift;lost.partner=partner;lost.car=car;
        lost.kind=2;lost.markings=true;lost.additionalPatients.clear();
        deadSubject=true;
        service.tick(lost,Responders::types[2],player,GetTickCount64());
        deadSubject=false;
        bool logged=false;
        for(const auto& sample:fleetSamples)if(sample=="EMS / patient lost / closed 0 / exists 1 / dead 1")logged=true;
        expect(logged && lost.unavailable);
        aboard=false;partnerSeat=-2;boardOrders=0;
        {
            // Scene clear keeps our own victim while EMS treats or queues them,
            // keeps them eligible and resettable, then releases them exactly once.
            mission=true;
            const auto prevLive=responders.units[2];
            auto& liveUnit=responders.units[2];
            auto treatQueued=[&]{
                liveUnit={};liveUnit.car=car;liveUnit.kind=2;liveUnit.phase=Responders::Phase::Working;
                liveUnit.focus=crashPassenger;liveUnit.additionalPatients={civilian};
            };
            PriorityScene clearScene;
            auto clearWithVictim=[&]{incidentCivilians={civilian,Ped{}};clearScene.resetActors();};
            victimReleases=0;treatQueued();
            expect(underTreatment(civilian));
            clearWithVictim();
            expect(!incidentCivilians[0].valid() && heldForEms(civilian) && !victimReleases);
            expect(Responders::patientAllowed(civilian,player) && Responders::resettablePatient(civilian));
            releaseEmsHeld(true);expect(heldForEms(civilian) && !victimReleases);
            // Treatment ended: released once, never twice.
            liveUnit.additionalPatients.clear();
            releaseEmsHeld(true);expect(!heldForEms(civilian) && victimReleases==1);
            releaseEmsHeld(true);expect(victimReleases==1);
            // Off duty releases even mid-treatment.
            treatQueued();clearWithVictim();expect(heldForEms(civilian));
            releaseEmsHeld(false);expect(!heldForEms(civilian) && victimReleases==2);
            // A clerk under treatment is kept the same way when the robbery closes.
            treatQueued();clearScene.clerk=civilian;clearScene.finish();
            expect(heldForEms(civilian) && victimReleases==2);
            releaseEmsHeld(false);expect(!heldForEms(civilian) && victimReleases==3);victimReleases=2;
            // Timeout marks the focus unavailable, which ends the hold.
            treatQueued();liveUnit.focus=civilian;liveUnit.additionalPatients.clear();
            clearWithVictim();expect(heldForEms(civilian));
            liveUnit.unavailable=true;releaseEmsHeld(true);expect(!heldForEms(civilian) && victimReleases==3);
            // Dismissal clears the unit, which ends the hold.
            treatQueued();clearWithVictim();expect(heldForEms(civilian));
            liveUnit={};releaseEmsHeld(true);expect(!heldForEms(civilian) && victimReleases==4);
            // Not under treatment, or kept by custody: unchanged scene-clear behaviour.
            clearWithVictim();expect(!heldForEms(civilian) && victimReleases==5);
            const auto prevReleased=releasedWithCustody;
            treatQueued();suspect=civilian;
            clearWithVictim();expect(!heldForEms(civilian) && victimReleases==5);
            suspect={};releasedWithCustody=prevReleased;liveUnit=prevLive;
        }
        {
            // Closing a call released its suspects and cleared their tasks even while
            // EMS was treating or had queued them. Hold them like the civilians.
            const auto priorUnit=responders.units[2];const auto priorPeds=incidentPeds;
            const auto priorMedical=medicalScene;const auto priorDispatch=desired;
            const auto priorStatus=activeStatus;const auto priorStatusId=statusId;
            const auto priorReleased=releasedFromStop,priorBroke=brokeFree;
            const auto priorCar=incidentVehicle;const auto priorLocator=buffaloLocator;
            const auto priorCustody=releasedWithCustody;const auto priorRetained=retainedDriver;
            const bool priorReaction=reactionBlocked,priorBlip=blipExists;
            medicalScene={};mission=true;
            auto& medicUnit=responders.units[2];
            auto treatPatients=[&](Ped first,const std::vector<Ped>& others){
                medicUnit={};medicUnit.car=car;medicUnit.kind=2;medicUnit.phase=Responders::Phase::Working;
                medicUnit.focus=first;medicUnit.additionalPatients=others;
            };
            PriorityScene closing;
            auto closeWithSuspect=[&](unsigned surrendered){
                incidentCivilians={};incidentPeds={};incidentPeds[0]=civilian;
                closing.surrenderMask=surrendered;closing.finish();
            };
            victimReleases=0;auto taskClears=subjectClears;
            // Queued and down: no release or task clear, and still a valid, resettable patient.
            ragdollActive=true;reactionBlocked=true;
            treatPatients(crashPassenger,{civilian});closeWithSuspect(0);
            expect(!incidentPeds[0].valid() && heldForEms(civilian) && !victimReleases && subjectClears==taskClears && !reactionBlocked);
            expect(Responders::patientAllowed(civilian,player) && Responders::resettablePatient(civilian));
            releaseEmsHeld(true);expect(heldForEms(civilian) && !victimReleases);
            // Still held as the medic's current patient, then freed exactly once.
            treatPatients(civilian,{});releaseEmsHeld(true);
            expect(heldForEms(civilian) && !victimReleases && subjectClears==taskClears);
            medicUnit.aided=true;ragdollActive=false;
            releaseEmsHeld(true);expect(!heldForEms(civilian) && victimReleases==1 && subjectClears==++taskClears);
            releaseEmsHeld(true);expect(victimReleases==1 && subjectClears==taskClears);
            // Surrendered: the hands-up task outlives the scene, but never the hold. Off duty ends it.
            retainedDriver=civilian.a;
            treatPatients(civilian,{});closeWithSuspect(1);
            expect(heldForEms(civilian) && !retainedDriver && victimReleases==1 && subjectClears==taskClears);
            releaseEmsHeld(false);expect(!heldForEms(civilian) && victimReleases==2 && subjectClears==++taskClears);
            // Up and never surrendered: stood down at once, but not released. Dismissal ends it.
            treatPatients(crashPassenger,{civilian});closeWithSuspect(0);
            expect(heldForEms(civilian) && victimReleases==2 && subjectClears==++taskClears);
            medicUnit={};releaseEmsHeld(true);
            expect(!heldForEms(civilian) && victimReleases==3 && subjectClears==++taskClears);
            // Untreated, dead or in custody: unchanged scene-clear behaviour.
            closeWithSuspect(0);expect(!heldForEms(civilian) && victimReleases==4 && subjectClears==++taskClears);
            treatPatients(civilian,{});deadSubject=true;closeWithSuspect(0);deadSubject=false;
            expect(!heldForEms(civilian) && victimReleases==5);
            taskClears=subjectClears;suspect=civilian;closeWithSuspect(0);
            expect(!heldForEms(civilian) && victimReleases==5 && subjectClears==taskClears && releasedWithCustody==civilian);
            suspect={};releasedWithCustody=priorCustody;
            // Suspects never take a civilian's slot, and only suspects have tasks to clear.
            static unsigned otherReleases=0,otherClears=0;otherReleases=otherClears=0;
            vh::runtime.call=[]()->uint64_t*{
                if(current==patrol::blockAmbientEvents && args[0]>=83 && args[0]<=86)return ret;
                if(current==0xE9500D321E10C3EDull && args[0]>=83 && args[0]<=86)++otherClears;
                if(current==0xE9D4698BB68E2D07ull && reinterpret_cast<const Ped*>(args.at(0))->a>=83)++otherReleases;
                return responder_test::invoke();
            };
            const Ped bystanders[]{{85,1},{86,1}};
            incidentPeds={};incidentPeds[0]=civilian;incidentPeds[1]=crashPassenger;incidentPeds[2]=thirdPatient;
            incidentCivilians={bystanders[0],bystanders[1]};
            treatPatients(civilian,{crashPassenger,thirdPatient,bystanders[0],bystanders[1]});
            closing.finish();
            for(auto p:{civilian,crashPassenger,thirdPatient,bystanders[0],bystanders[1]})expect(heldForEms(p));
            expect(victimReleases==5 && !otherReleases && otherClears==2);
            medicUnit={};releaseEmsHeld(true);
            for(auto p:{civilian,crashPassenger,thirdPatient,bystanders[0],bystanders[1]})expect(!heldForEms(p));
            expect(victimReleases==6 && otherReleases==4 && otherClears==4);
            vh::runtime.call=responder_test::invoke;
            {
                // A held suspect was a foreign mission actor to the officer, and letting go of a
                // closed scene's prisoner released them in the middle of treatment.
                const auto keepStage=stage;const auto keepOfficer=officer,keepAim=aimed,keepPassenger=pickupPassenger;
                const auto keepAt=officerPosition,keepSubjectAt=followerPosition;
                const auto keepTask=busyTask;const auto keepPercent=resistance.percent;
                expect(otherStops.empty() && waitingPrisoners.empty() && !cuffs && !ragdollActive);
                suspect={};officer={};stage=Custody::None;releasedWithCustody={};pickupPassenger={};
                officerPosition={};followerPosition={1.5f,0,0,0};aimed=civilian;busyTask=-1;resistance.percent=0;
                auto freed=victimReleases;
                auto orderable=[&](bool wanted){
                    for(auto purpose:{TargetUse::Freeze,TargetUse::FreezeCommand,TargetUse::NewFreeze,TargetUse::Cuff})
                        expect(eligible(player,civilian,2.5f,purpose)==wanted);
                };
                // Queued, recovered and loose: Freeze, Cuff, then custody takes over from the EMS hold.
                treatPatients(crashPassenger,{civilian});closeWithSuspect(0);
                expect(heldForEms(civilian) && !underOrder(civilian));orderable(true);
                expect(custody(Action::Freeze,player,civilian,true)==L"Freeze order issued.");
                expect(stage==Custody::Stopped && suspect==civilian);
                expect((contextFor(player).mask&(FrozenPrompt|CuffPrompt))==(FrozenPrompt|CuffPrompt));
                expect(custody(Action::Cuff,player,civilian,true).find(L"Arrest task started")==0);
                cuffAfter=0;monitor(player);expect(cuffs);
                monitor(player);expect(stage==Custody::Cuffed && heldForEms(civilian));
                while(takeUnitEvent()){}
                medicUnit={};releaseEmsHeld(true);
                expect(!heldForEms(civilian) && releasedWithCustody==civilian && victimReleases==freed);
                cuffs=false;release();expect(victimReleases==++freed && !releasedWithCustody.valid());
                releaseEmsHeld(true);expect(victimReleases==freed);
                // Downed patients still cannot be frozen. A held civilian or another script's
                // mission actor never becomes a suspect.
                treatPatients(crashPassenger,{civilian});closeWithSuspect(0);
                ragdollActive=true;expect(!eligible(player,civilian,2.5f,TargetUse::NewFreeze));ragdollActive=false;
                medicUnit={};releaseEmsHeld(true);expect(victimReleases==++freed);orderable(false);
                treatPatients(crashPassenger,{civilian});
                incidentPeds={};incidentCivilians={civilian,Ped{}};closing.finish();
                expect(heldForEms(civilian));orderable(false);
                for(auto refused:{Action::Freeze,Action::Cuff})
                    expect(custody(refused,player,civilian,true)==L"Target changed or out of reach." && stage==Custody::None);
                medicUnit={};releaseEmsHeld(true);expect(!heldForEms(civilian) && victimReleases==++freed);
                // The scene closes around a stopped patient. Release returns them to EMS, clear of the
                // civilian slots, and the end of treatment frees them once.
                auto stopPatient=[&]{
                    suspect=civilian;officer=player;stage=Custody::Stopped;freezeOwnsTasks=true;
                    treatPatients(crashPassenger,{civilian});closeWithSuspect(0);
                    expect(!heldForEms(civilian) && releasedWithCustody==civilian && victimReleases==freed);
                };
                stopPatient();
                expect(custody(Action::Release,player)==L"Subject released." && stage==Custody::None);
                expect(heldForEms(civilian) && !releasedWithCustody.valid() && victimReleases==freed);
                expect(!emsHeldVictims[0].valid() && !emsHeldVictims[1].valid());orderable(true);
                releaseEmsHeld(true);expect(heldForEms(civilian) && victimReleases==freed);
                medicUnit={};releaseEmsHeld(true);expect(!heldForEms(civilian) && victimReleases==++freed);
                releaseEmsHeld(true);expect(victimReleases==freed);
                // Shift teardown lets go of custody first, then ends the EMS hold in the same pass.
                stopPatient();releaseAll();expect(heldForEms(civilian) && victimReleases==freed);
                releaseEmsHeld(false);expect(!heldForEms(civilian) && victimReleases==++freed);
                // The same patient as a secondary Freeze, released by the officer or by teardown.
                for(bool teardown:{false,true}){
                    auto& extra=otherStops.emplace_back();extra.person=civilian;extra.owner=player;
                    treatPatients(crashPassenger,{civilian});closeWithSuspect(0);
                    expect(otherStops.front().fromClosedScene && !heldForEms(civilian));
                    if(teardown)releaseAll();
                    else expect(custody(Action::Release,player)==L"Subject released.");
                    expect(otherStops.empty() && heldForEms(civilian) && victimReleases==freed);
                    if(!teardown)medicUnit={};
                    releaseEmsHeld(!teardown);expect(!heldForEms(civilian) && victimReleases==++freed);
                }
                // Untreated or dead: custody still releases at once.
                stopPatient();medicUnit={};release();expect(!heldForEms(civilian) && victimReleases==++freed);
                stopPatient();deadSubject=true;release();deadSubject=false;
                expect(!heldForEms(civilian) && victimReleases==++freed);
                // Boarding gives a queued prisoner to transport, the only owner left to free them.
                auto cuffHeld=[&]{
                    treatPatients(crashPassenger,{civilian});closeWithSuspect(0);expect(heldForEms(civilian));
                    suspect=civilian;officer=player;stage=Custody::Cuffed;
                };
                cuffHeld();pickupPassenger=suspect;reset();
                expect(!heldForEms(civilian) && victimReleases==freed);
                PickupUnit delivery;delivery.finish();expect(!pickupPassenger.valid() && victimReleases==++freed);
                medicUnit={};releaseEmsHeld(true);expect(victimReleases==freed);
                // Booking removed the person: nothing is left to release.
                cuffHeld();alive=false;reset();releaseEmsHeld(true);alive=true;
                expect(!heldForEms(civilian) && victimReleases==freed);
                stage=keepStage;officer=keepOfficer;aimed=keepAim;pickupPassenger=keepPassenger;
                officerPosition=keepAt;followerPosition=keepSubjectAt;busyTask=keepTask;resistance.percent=keepPercent;
                releasedWithCustody=priorCustody;
                puts("A held suspect could be frozen and cuffed, custody returned patients to EMS, and every owner released once.");
            }
            // During the call: no hands-up retry while EMS works on a downed suspect, then it resumes.
            desired={true,"KL-SHOTS",{},true,1};
            closing.call=townStopById("KL-SHOTS");closing.generation=shift;closing.assignment=desired.assignment;
            closing.started=closing.shotsContact=true;closing.surrenderMask=1;
            incidentCivilians={};incidentPeds={};incidentPeds[0]=civilian;
            ragdollActive=true;treatPatients(civilian,{});taskClears=subjectClears;
            closing.update(desired,shift,player);
            expect(closing.results[0]==PriorityScene::Result::Pending && subjectClears==taskClears);
            medicUnit.aided=true;closing.update(desired,shift,player);
            expect(closing.results[0]==PriorityScene::Result::Pending && subjectClears==taskClears+1);
            closing.finish();ragdollActive=false;
            responders.units[2]=priorUnit;incidentPeds=priorPeds;medicalScene=priorMedical;desired=priorDispatch;
            activeStatus=priorStatus;statusId=priorStatusId;releasedFromStop=priorReleased;brokeFree=priorBroke;
            incidentVehicle=priorCar;buffaloLocator=priorLocator;retainedDriver=priorRetained;
            reactionBlocked=priorReaction;blipExists=priorBlip;
            puts("EMS kept treated and queued scene suspects after the call closed, then stood them down and released them once.");
        }
        revived=baseRevived;recoveryResets=baseResets;recoverySteps=baseSteps;recoveryWalks=baseWalks;
        wanderOrders=baseWanders;unknownPose=false;ragdollSpeed=0.f;
        patientMaximum=100;patientHealth=35;prone=false;ragdollActive=false;dying=false;
        incidentCivilians=prevCivilians;mission=prevMission;
        suspect=prevSuspect;officerCar=prevVehicle;cuffs=prevCuffs;
        puts("EMS topped up minor losses, reset our own mission victim once, revived a real re-collapse and skipped a dead patient.");
    }
    {
        // 0.8.0 Test 2: five ways care ended with the patient still on the ground.
        const auto mcSuspect=suspect;const auto mcVehicle=officerCar;const bool mcCuffs=cuffs,mcMission=mission,mcBlip=blipExists;
        const auto mcRevived=revived,mcResets=recoveryResets,mcSteps=recoverySteps,mcWalks=recoveryWalks,mcWanders=wanderOrders;
        const auto mcUnit=responders.units[2];const auto mcMedical=medicalScene;const auto mcDispatch=desired;
        suspect={};officerCar={};cuffs=false;mission=false;patientMaximum=150;
        auto assign=[&](Responders::Assignment& a){
            a.focus=civilian;a.crew=unitDriver;a.scene=position(civilian);a.shiftId=shift;
        };
        {
            // Hurt again two seconds after the revive. Only their health was topped up, and
            // a full-health patient who is still dying never got another revive.
            Responders::Assignment mcAgain;assign(mcAgain);
            patientHealth=10;dying=prone=true;
            Responders::treat(mcAgain,player,1);Responders::treat(mcAgain,player,1);
            expect(patientHealth==150 && !dying && revived==mcRevived+1 && !mcAgain.aided);
            patientHealth=20;dying=true;
            Responders::treat(mcAgain,player,1);
            expect(patientHealth==20 && revived==mcRevived+1 && !mcAgain.aided);
            mcAgain.nextRevive=1;Responders::treat(mcAgain,player,1);
            expect(patientHealth==150 && !dying && revived==mcRevived+2 && !mcAgain.aided);
            prone=false;Responders::treat(mcAgain,player,1);
            // 0.8.1: hurt again between the looks, so the count starts over.
            secondLook(mcAgain);patientHealth=140;Responders::treat(mcAgain,player,1);
            expect(patientHealth==150 && !mcAgain.aided);
            Responders::treat(mcAgain,player,1);expect(!mcAgain.aided); // too soon
            secondLook(mcAgain);Responders::treat(mcAgain,player,1);expect(mcAgain.aided);
        }
        {
            // Outside any vehicle with the on-foot flag false: no reset, and no
            // confirmation even once they stood up.
            Responders::Assignment mcGap;assign(mcGap);
            patientHealth=10;prone=ragdollActive=patientFootGap=true;ragdollSpeed=0.f;
            Responders::treat(mcGap,player,1);Responders::treat(mcGap,player,1);
            expect(patientHealth==150 && !mcGap.aided);
            mcGap.nextRevive=1;Responders::treat(mcGap,player,1);expect(mcGap.ragdollSince);
            // Really using a vehicle still blocks it.
            officerCar=car;Responders::treat(mcGap,player,1);officerCar={};expect(!mcGap.ragdollSince);
            Responders::treat(mcGap,player,1);expect(mcGap.ragdollSince && !mcGap.recoveryReset);
            mcGap.ragdollSince=GetTickCount64()-7000;Responders::treat(mcGap,player,1);
            expect(mcGap.recoveryReset && recoveryResets==mcResets+1 && !mcGap.aided);
            prone=ragdollActive=false;Responders::treat(mcGap,player,1);secondLook(mcGap);Responders::treat(mcGap,player,1);
            expect(mcGap.aided);patientFootGap=false;
        }
        {
            // Second visit to a healed patient who is still lying there. One unreadable
            // pose reported them recovered before the medic arrived.
            Responders::Unit mcRetry;mcRetry.crew=unitDriver;mcRetry.scene=position(civilian);
            mcRetry.additionalPatients={civilian};patientHealth=150;prone=true;
            expect(service.nextPatient(mcRetry,player,GetTickCount64()) && mcRetry.focus==civilian);
            unknownPose=true;
            for(int look=0;look<3;++look)Responders::treat(mcRetry,player,1);
            expect(!mcRetry.aided && !mcRetry.unavailable);
            unknownPose=prone=false;Responders::treat(mcRetry,player,1);secondLook(mcRetry);Responders::treat(mcRetry,player,1);expect(mcRetry.aided);
        }
        {
            // Medical assist: the medic's health write closed the call as a natural
            // recovery, and the crew left the patient on the forecourt.
            desired={true,"KL-MED",{},true,1};mission=true;
            medicalScene={};medicalScene.patient=civilian;medicalScene.assignment=desired.assignment;
            medicalScene.generation=shift;medicalScene.baseline=75;
            auto& mcCrew=responders.units[2];mcCrew={};assign(mcCrew);
            mcCrew.kind=2;mcCrew.car=car;mcCrew.partner=partner;mcCrew.markings=mcCrew.reportedContact=true;
            mcCrew.phase=Responders::Phase::Working;mcCrew.medicalAssignment=desired.assignment;
            const auto mcNow=GetTickCount64();
            mcCrew.nextSupport=mcCrew.nextSirenCheck=mcNow+1000000;
            patientHealth=75;dying=prone=true;
            Responders::treat(mcCrew,player,1);Responders::treat(mcCrew,player,1);
            expect(patientHealth==150 && !dying && !mcCrew.aided);
            medicalScene.assess();
            expect(medicalScene.outcome==MedicalScene::Outcome::Waiting);
            mcCrew.nextTask=mcNow+1000000;
            responders.tick(mcCrew,Responders::types[2],player,GetTickCount64());
            expect(mcCrew.phase==Responders::Phase::Working && !mcCrew.unavailable && responders.treating(civilian));
            unknownPose=true;medicalScene.assess();unknownPose=false;
            expect(medicalScene.outcome==MedicalScene::Outcome::Waiting);
            // Upright: the medic who gave aid confirms it, not the health bar.
            prone=false;medicalScene.assess();
            expect(medicalScene.outcome==MedicalScene::Outcome::Waiting);
            Responders::treat(mcCrew,player,1);medicalScene.assess();
            expect(medicalScene.outcome==MedicalScene::Outcome::Waiting);
            secondLook(mcCrew);Responders::treat(mcCrew,player,1);
            expect(mcCrew.aided && medicalScene.outcome==MedicalScene::Outcome::Treated);
            // A second crew starts at full health with the patient still prone. Getting
            // them up is treatment, although their health never rises.
            Responders::Assignment mcSecondVisit;assign(mcSecondVisit);
            mcSecondVisit.medicalAssignment=desired.assignment;
            medicalScene.outcome=MedicalScene::Outcome::Waiting;prone=true;
            Responders::treat(mcSecondVisit,player,1);Responders::treat(mcSecondVisit,player,1);
            expect(mcSecondVisit.recoveryStep && !mcSecondVisit.aided &&
                   medicalScene.outcome==MedicalScene::Outcome::Waiting);
            prone=false;Responders::treat(mcSecondVisit,player,1);
            static_cast<Responders::Assignment&>(mcCrew)=mcSecondVisit; // the call reads the live units
            medicalScene.assess();expect(!mcSecondVisit.lastAid && medicalScene.outcome==MedicalScene::Outcome::Waiting);
            secondLook(mcSecondVisit);Responders::treat(mcSecondVisit,player,1);
            expect(mcSecondVisit.aided && medicalScene.outcome==MedicalScene::Outcome::Treated);
            // With no crew, a patient who gets up alone still closes the call.
            mcCrew={};medicalScene.outcome=MedicalScene::Outcome::Waiting;
            prone=true;medicalScene.assess();expect(medicalScene.outcome==MedicalScene::Outcome::Waiting);
            prone=false;medicalScene.assess();expect(medicalScene.outcome==MedicalScene::Outcome::Recovered);
            mission=false;
        }
        {
            // The second medic reached their patient late. The unit limit expired inside
            // the treatment window and removed both medics and the ambulance.
            Responders mcSlow;auto& mcLate=mcSlow.units[2];
            const auto mcNow=GetTickCount64();
            assign(mcLate);assign(mcLate.second);
            mcLate.kind=2;mcLate.car=car;mcLate.partner=partner;mcLate.markings=mcLate.reportedContact=true;
            mcLate.phase=Responders::Phase::Working;mcLate.focus=crashPassenger;mcLate.aided=true;
            mcLate.nextSirenCheck=mcLate.second.nextTask=mcNow+1000000;
            mcLate.second.crew=partner;mcLate.second.beforeAid=10;mcLate.second.treatedDown=true;
            mcLate.second.nextRevive=1;mcLate.second.assessment=mcNow-20000;mcLate.second.lastAid=mcNow-1000;
            mcLate.expires=mcNow+1000;
            mcSlow.tick(mcLate,Responders::types[2],player,mcNow);
            const auto mcLimit=mcLate.second.assessment+75000;
            expect(mcLate.second.focus==civilian && mcLate.phase==Responders::Phase::Working && mcLate.expires==mcLimit);
            // Bounded: the same treatment never extends it twice.
            mcSlow.tick(mcLate,Responders::types[2],player,mcNow+500);
            expect(mcLate.expires==mcLimit);
        }
        {
            // The pause menu stops the script for 100 s. Every limit used to run out behind it.
            Responders held;auto& unit=held.units[2];
            const auto real=GetTickCount64();
            const auto cars=carRemovals,crews=crewRemovals;
            assign(unit);unit.kind=2;unit.car=car;unit.partner=partner;unit.markings=unit.reportedContact=true;
            unit.phase=Responders::Phase::Working;unit.nextTask=unit.nextSirenCheck=unit.nextSupport=real+1000000;
            unit.beforeAid=10;unit.assessment=real-105000;unit.lastAid=real-104000;unit.lastFootProgress=real-103000;
            unit.expires=real-1000;held.lastUpdate=real-100000;
            held.update(player,true,shift);
            expect(unit.car.valid() && unit.phase==Responders::Phase::Working && !unit.unavailable);
            expect(unit.expires>=real+99000 && unit.assessment>=real-5100 && unit.lastFootProgress>=real-3100);
            expect(fleetSamples.back().find("timers held")!=std::string::npos);
            // First upright just before the 60 s cap: the second look still gets its turn, once.
            Responders::Assignment late;late.assessment=real-61000;late.uprightSince=real-2500;
            expect(!held.treatmentTimeout(late,real) && held.treatmentTimeout(late,real+6000));
            late.uprightSince=0;late.lastAid=real-2500;expect(held.treatmentTimeout(late,real));
            // A unit sent while the script was busy must not get a start time in the future.
            unit.assessment=unit.lastAid=unit.lastFootProgress=GetTickCount64();
            held.lastUpdate=GetTickCount64()-5000;held.nextTick=0;held.update(player,true,shift);
            expect(unit.lastFootProgress<=GetTickCount64() && unit.assessment<=GetTickCount64() && unit.car.valid());
            // Without a gap the limit still ends the unit.
            const auto notices=sceneNotices;desired.duty=true;
            unit.expires=1;held.nextTick=0;held.update(player,true,shift);
            expect(!unit.car.valid() && sceneNotices.back()==L"EMS could not confirm patient recovery.");
            // An ambulance that never arrived says so, and the log shows where it was. It is not the patient's recovery.
            assign(unit);unit.kind=2;unit.car=car;unit.partner=partner;unit.phase=Responders::Phase::EnRoute;unit.expires=1;
            held.nextTick=0;held.update(player,true,shift);
            expect(!unit.car.valid() && sceneNotices.back()==L"EMS could not reach the scene. Unit stood down.");
            expect(std::any_of(fleetSamples.begin(),fleetSamples.end(),[](const std::string& s){return s.find("EMS / stood down on the way / time limit / phase 0")==0;}));
            sceneNotices=notices;
            carRemovals=cars;crewRemovals=crews;
        }
        responders.units[2]=mcUnit;medicalScene=mcMedical;desired=mcDispatch;
        suspect=mcSuspect;officerCar=mcVehicle;cuffs=mcCuffs;mission=mcMission;blipExists=mcBlip;
        revived=mcRevived;recoveryResets=mcResets;recoverySteps=mcSteps;recoveryWalks=mcWalks;wanderOrders=mcWanders;
        patientMaximum=100;patientHealth=35;prone=ragdollActive=dying=false;
        service.unconfirmed.clear();
        puts("EMS revived a re-injured patient, needed an upright pose to close a call and stayed for a late second treatment.");
    }
    {
        const auto oldAim=aimed,oldSuspect=suspect,oldDriver=trafficStop.driver;
        const auto priorCuffs=cuffs;cuffs=false;
        const auto oldIncident=incidentPeds;
        aimed={};suspect={};trafficStop.driver={};incidentPeds={};
        provideRoster=true;patientRoster={};
        const auto probes=ambientPedQueries;
        std::vector<Ped> roster;
        expect(Responders::readNearbyPeds(player,roster) && roster.empty());
        expect(!service.selectPatient(player,roster,true).valid() && ambientPedQueries==probes);
        // Two strangers without aim, incident handles, seat or capsule hits.
        patientRoster={0,0,5,0,0,player.a,player.b,civilian.a,civilian.b,0,0,
            crashPassenger.a,crashPassenger.b,crashPassenger.a,crashPassenger.b};
        Responders::Unit pair;
        expect(Responders::readNearbyPeds(player,roster) && roster.size()==2);
        pair.focus=service.selectPatient(player,roster,true);
        expect(pair.focus==civilian || pair.focus==crashPassenger);
        pair.scene=position(pair.focus);
        service.collectGroundPatients(pair,player,roster);
        const auto other=pair.focus==civilian?crashPassenger:civilian;
        expect(pair.additionalPatients.size()==1 && pair.additionalPatients.front()==other);
        pair.partner=partner;pair.crew=unitDriver;supportFocus=other;
        auto pendingPair=pair;
        partnerPosition=position(other);partnerPosition->x+=8.f;
        const auto supportAt=GetTickCount64();
        service.supportPatient(pair,player,supportAt);
        service.supportPatient(pair,player,supportAt+500);
        expect(supportWalks==1 && !supportTurns && !pair.aided && pair.second.focus==other &&
               pair.additionalPatients.empty() && pair.second.beforeAid<0 && pair.second.crew==partner);
        expect(!service.nextPatient(pair,player,supportAt));
        partnerPosition=position(other);
        service.supportPatient(pair,player,supportAt+1200);
        expect(supportWalks==1 && supportTurns==1 && !pair.aided && pair.second.beforeAid>0);
        // The first patient has recovered. The ambulance cannot leave until
        // the other medic's patient is treated independently and checked.
        pair.phase=Responders::Phase::Working;pair.kind=2;pair.car=car;pair.markings=true;pair.aided=true;
        // Never treated the moment the medic arrives.
        expect(pair.second.nextTask>=pair.second.assessment+6000);
        pair.second.nextTask=supportAt+3000;
        auto& running=service.units[2];running=pair;
        service.tick(running,Responders::types[2],player,supportAt+2000);
        expect(service.treating(other) && !service.treating(pair.focus) && running.phase==Responders::Phase::Working);
        service.tick(running,Responders::types[2],player,supportAt+3100);
        secondLook(running.second);running.second.nextTask=0;
        service.tick(running,Responders::types[2],player,supportAt+3200);
        expect(!running.second.focus.valid() && !service.treating(other) && running.phase==Responders::Phase::Boarding);
        expect((other==civilian?patientHealth:passengerHealth)==100 &&
               (pair.focus==civilian?patientHealth:passengerHealth)<100);
        running={};aboard=false;partnerSeat=-2;boardOrders=0;patientHealth=35;passengerHealth=40;
        // A secondary patient who becomes restrained is left untouched.
        pair=pendingPair;service.supportPatient(pair,player,supportAt);
        expect(pair.second.focus==other);
        suspect=other;service.supportPatient(pair,player,supportAt+2500);suspect={};
        expect(!pair.second.focus.valid() && !pair.aided && patientHealth==35 && passengerHealth==40);
        // They used to leave the queue for good here, so the crew boarded without treating them.
        expect(pair.additionalPatients.size()==1 && pair.additionalPatients.front()==other);
        suspect=other;pair.nextSupport=supportAt+10000;
        service.supportPatient(pair,player,supportAt+2600);
        expect(!pair.second.focus.valid()); // Still the lead's, never reassigned to the second medic.
        expect(service.nextPatient(pair,player,supportAt+2700) && pair.focus==other && pair.additionalPatients.empty());
        suspect={};
        // Aid already given goes with them: no second revive or reset, and a fresh time limit.
        pair=pendingPair;service.supportPatient(pair,player,supportAt);
        expect(pair.second.focus==other);
        pair.second.beforeAid=10;pair.second.treatedDown=pair.second.recoveryReset=true;
        pair.second.nextRevive=supportAt+4000;pair.second.lastAid=supportAt;pair.second.assessment=supportAt;
        suspect=other;service.supportPatient(pair,player,supportAt+2500);
        expect(service.nextPatient(pair,player,supportAt+2600) && pair.focus==other && pair.crew==unitDriver);
        suspect={};
        expect(pair.beforeAid==10 && pair.treatedDown && pair.recoveryReset && pair.nextRevive==supportAt+4000 &&
               pair.lastAid==supportAt && pair.assessment==supportAt+2600 && !pair.unavailable && !pair.handedOver.focus.valid());
        pair=pendingPair;
        pair.recoveryStep=true;pair.recoveryCheck=100;pair.nextRevive=100;
        pair.ragdollSince=100;pair.recoveryReset=true;
        expect(service.nextPatient(pair,player,GetTickCount64()) && pair.focus==other);
        expect(!pair.recoveryStep && !pair.recoveryCheck && !pair.nextRevive && !pair.ragdollSince &&
               !pair.recoveryReset && !pair.supportTarget.valid() &&
               !pair.nextSupport && !pair.supportFacing);
        // Three simultaneous casualties. An unresolved second patient must not
        // prevent the lead from moving on, or disappear during that handoff.
        running={};running.phase=Responders::Phase::Working;running.kind=2;running.markings=true;
        running.car=car;running.crew=unitDriver;running.partner=partner;running.shiftId=shift;
        running.focus=crashPassenger;running.scene=position(crashPassenger);
        running.additionalPatients={civilian,thirdPatient};
        supportFocus=civilian;partnerPosition=position(civilian);
        patientHealth=10;patientMaximum=150;prone=true;ragdollActive=true;
        const auto sceneAt=GetTickCount64();
        auto visit=[&](ULONGLONG delta){service.tick(running,Responders::types[2],player,sceneAt+delta);};
        visit(0);
        expect(running.beforeAid==40 && running.second.beforeAid==10 && running.second.focus==civilian &&
               service.treating(civilian) && service.treating(crashPassenger) && service.treating(thirdPatient));
        visit(1800);
        expect(passengerHealth==40 && patientHealth==10); // still assessing
        visit(6200);
        secondLook(running);visit(9300);
        expect(passengerHealth==100 && patientHealth==150 && thirdHealth==20 && running.aided &&
               !running.second.aided && running.second.nextRevive);
        visit(9400);
        expect(running.focus==thirdPatient && !running.aided && running.second.focus==civilian &&
               !service.treating(crashPassenger) && service.treating(civilian));
        visit(9900);visit(16000);secondLook(running);visit(19100);
        expect(thirdHealth==100 && running.aided && running.phase==Responders::Phase::Working);
        visit(19200);
        expect(running.phase==Responders::Phase::Working && service.treating(civilian));
        visit(31000);
        expect(running.phase==Responders::Phase::Boarding && !service.treating(civilian) && revived==1);
        running={};aboard=false;partnerSeat=-2;boardOrders=0;patientHealth=35;passengerHealth=40;
        patientMaximum=100;revived=0;prone=false;ragdollActive=false;
        puts("Three casualties shared two medics, independent treatment, queue handoff and bounded secondary timeout.");
        partnerPosition.reset();supportFocus={};
        cuffs=priorCuffs;
        puts("Separate medic walked to a second patient, treated them before boarding and stood down on custody.");
        expect(ambientPedQueries==probes);
        patientRoster[2]=513;
        std::vector<Ped> invalid{civilian};
        expect(!Responders::readNearbyPeds(player,invalid) && invalid.empty());
        provideRoster=false;aimed=oldAim;suspect=oldSuspect;trafficStop.driver=oldDriver;incidentPeds=oldIncident;
        puts("EMS found both untracked patients once, skipped empty-list probes and rejected an oversized roster.");
    }
    {
        Responders::Unit crash;
        crash.crew=unitDriver;crash.focus=civilian;crash.shiftId=shift;crash.phase=Responders::Phase::Working;
        twoInCar=driverSeated=passengerSeated=true;
        service.collectOccupants(crash,player);
        expect(crash.accidentCar==fleeingVehicle && crash.additionalPatients.size()==1);
        for(auto p:{civilian,crashPassenger}){
            expect(crash.focus==p);
            service.work(crash,Action::RequestEMS,player);
            service.work(crash,Action::RequestEMS,player);
            expect(!crash.aided && !Responders::seatedIn(p,fleeingVehicle));
            service.work(crash,Action::RequestEMS,player);
            secondLook(crash);service.work(crash,Action::RequestEMS,player);
            expect(crash.aided);
            expect(service.nextPatient(crash,player,GetTickCount64())==(p==civilian));
        }
        expect(patientHealth==100 && passengerHealth==100);
        {
            // Injured prisoners in the cruiser, one current and one retained. EMS ordered each out after
            // treatment while custody kept reclaiming the seat. Both must be treated without an exit.
            const auto cpSuspect=suspect,cpOfficer=officer;const auto cpStage=stage;
            const auto cpWaiting=waitingPrisoners;const auto cpRevived=revived;
            suspect=civilian;officer=player;stage=Custody::Seated;
            WaitingPrisoner cpRear{};
            cpRear.person=crashPassenger;cpRear.owner=player;cpRear.car=fleeingVehicle;cpRear.seat=0;
            waitingPrisoners.clear();waitingPrisoners.push_back(cpRear);
            patientHealth=10;passengerHealth=40;dying=driverSeated=passengerSeated=true;
            Responders::Unit cpUnit;
            cpUnit.crew=unitDriver;cpUnit.focus=civilian;cpUnit.shiftId=shift;cpUnit.phase=Responders::Phase::Working;
            service.collectOccupants(cpUnit,player);
            expect(cpUnit.accidentCar==fleeingVehicle && cpUnit.additionalPatients.size()==1);
            for(auto p:{civilian,crashPassenger}){
                expect(cpUnit.focus==p);
                for(int visit=0;visit<3 && !cpUnit.uprightSince;++visit)service.work(cpUnit,Action::RequestEMS,player);
                secondLook(cpUnit);service.work(cpUnit,Action::RequestEMS,player);
                expect(cpUnit.aided && !cpUnit.exitRequested && Responders::seatedIn(p,fleeingVehicle));
                expect(service.nextPatient(cpUnit,player,GetTickCount64())==(p==civilian));
            }
            expect(patientHealth==100 && passengerHealth==100 && revived==cpRevived+1);
            suspect=cpSuspect;officer=cpOfficer;stage=cpStage;waitingPrisoners=cpWaiting;revived=cpRevived;
            dying=driverSeated=passengerSeated=false;
            puts("EMS treated current and retained prisoners in their seats without ordering them out.");
        }
        {
            // The patient changes hands or seats after EMS already started, or queued, their care.
            const auto ohSuspect=suspect,ohOfficer=officer;const auto ohStage=stage;
            const auto ohVehicle=officerCar;const auto ohAt=followerPosition;const auto ohMedic=medicPosition;
            const bool ohCuffs=cuffs,ohMission=mission,ohFootGap=patientFootGap;
            const auto ohRevived=revived;const auto ohWaiting=waitingPrisoners;const auto ohStops=otherStops;
            officerCar={};followerPosition={};medicPosition.reset();cuffs=mission=patientFootGap=false;
            waitingPrisoners.clear();otherStops.clear();
            Responders::Unit ohCrew;
            auto ohFound=[&](Vehicle crashCar){
                ohCrew=Responders::Unit{};
                ohCrew.crew=unitDriver;ohCrew.focus=civilian;ohCrew.shiftId=shift;
                ohCrew.scene=position(civilian);ohCrew.accidentCar=crashCar;
                suspect={};officer={};stage=Custody::None;driverSeated=false;
                patientHealth=10;dying=prone=true;
                Responders::treat(ohCrew,player,1);
                expect(ohCrew.beforeAid==10 && ohCrew.treatedDown && !ohCrew.aided);
            };
            auto ohSeated=[&]{suspect=civilian;officer=player;stage=Custody::Seated;driverSeated=true;prone=false;};
            // An ordinary patient has no crash car. A crash casualty has one, but it is not the cruiser.
            for(auto crashCar:{Vehicle{},car}){
                // Revived on the ground, then seated by the officer before the medic confirmed them.
                ohFound(crashCar);
                auto revives=revived;
                Responders::treat(ohCrew,player,1);
                expect(patientHealth==100 && revived==revives+1 && !ohCrew.aided);
                ohSeated();
                if(crashCar.valid())ohCrew.exitRequested=GetTickCount64()-16000; // Left the crash car earlier.
                auto taskClears=subjectClears;
                Responders::treat(ohCrew,player,1);secondLook(ohCrew);Responders::treat(ohCrew,player,1);
                expect(ohCrew.aided && !ohCrew.unavailable && Responders::seatedIn(civilian,fleeingVehicle));
                expect(revived==revives+1 && subjectClears==taskClears && ohCrew.accidentCar==crashCar);
                // Seated between assessment and first aid: revived there, with the seat task left alone.
                ohFound(crashCar);ohSeated();
                revives=revived;taskClears=subjectClears;
                Responders::treat(ohCrew,player,1);
                expect(patientHealth==100 && revived==revives+1 && subjectClears==taskClears);
                Responders::treat(ohCrew,player,1);secondLook(ohCrew);Responders::treat(ohCrew,player,1);
                expect(ohCrew.aided && !ohCrew.exitRequested && revived==revives+1 && subjectClears==taskClears &&
                       Responders::seatedIn(civilian,fleeingVehicle));
            }
            // Seated while still queued. Only a custody seat is accepted, not any other vehicle.
            ohCrew=Responders::Unit{};ohCrew.crew=unitDriver;ohCrew.shiftId=shift;ohCrew.scene=position(civilian);
            ohSeated();dying=false;patientHealth=10;
            suspect={};stage=Custody::None;ohCrew.additionalPatients={civilian};
            expect(!service.nextPatient(ohCrew,player,GetTickCount64()));
            ohSeated();ohCrew.additionalPatients={civilian};
            expect(service.nextPatient(ohCrew,player,GetTickCount64()) && ohCrew.focus==civilian && !ohCrew.accidentCar.valid());
            Responders::treat(ohCrew,player,1);Responders::treat(ohCrew,player,1);
            secondLook(ohCrew);Responders::treat(ohCrew,player,1);
            expect(patientHealth==100 && ohCrew.aided && !ohCrew.exitRequested && driverSeated);
            // A crash occupant who gets out with the on-foot flag still false.
            suspect={};officer={};stage=Custody::None;patientHealth=10;driverSeated=true;
            ohCrew=Responders::Unit{};ohCrew.crew=unitDriver;ohCrew.focus=civilian;ohCrew.shiftId=shift;
            ohCrew.scene=position(civilian);ohCrew.accidentCar=fleeingVehicle;
            Responders::treat(ohCrew,player,1);Responders::treat(ohCrew,player,1);
            expect(patientHealth==100 && ohCrew.exitRequested && !driverSeated && !ohCrew.aided);
            patientFootGap=true;Responders::treat(ohCrew,player,1);secondLook(ohCrew);Responders::treat(ohCrew,player,1);
            expect(ohCrew.aided);patientFootGap=false;
            {
                // A closed scene leaves its prisoners and frozen subjects as mission actors. Care continues.
                const auto ohPeds=incidentPeds;const auto ohVictims=incidentCivilians;const auto ohMedical=medicalScene;
                const auto ohDriver=trafficStop.driver,ohContact=trafficStop.contact;
                incidentPeds={};incidentCivilians={};medicalScene={};trafficStop.driver={};trafficStop.contact={};
                mission=true;expect(!Responders::patientAllowed(civilian,player));
                WaitingPrisoner ohKept{};ohKept.person=civilian;ohKept.owner=player;
                waitingPrisoners.push_back(ohKept);
                expect(Responders::patientAllowed(civilian,player) && !Responders::resettablePatient(civilian));
                waitingPrisoners.clear();
                otherStops.emplace_back().person=civilian;
                expect(Responders::patientAllowed(civilian,player));
                otherStops.clear();expect(!Responders::patientAllowed(civilian,player));
                incidentPeds=ohPeds;incidentCivilians=ohVictims;medicalScene=ohMedical;
                trafficStop.driver=ohDriver;trafficStop.contact=ohContact;
            }
            suspect=ohSuspect;officer=ohOfficer;stage=ohStage;officerCar=ohVehicle;followerPosition=ohAt;medicPosition=ohMedic;
            cuffs=ohCuffs;mission=ohMission;patientFootGap=ohFootGap;revived=ohRevived;
            waitingPrisoners=ohWaiting;otherStops=ohStops;dying=prone=driverSeated=false;
            puts("EMS finished care after custody seated the patient, for queued prisoners and after the scene closed.");
        }
        twoInCar=false;patientHealth=35;
        const bool previouslyWounded=wounded;
        wounded=true; // A downed person in the base fixture has no vehicle.
        Responders::Unit pair;
        pair.focus=crashPassenger;pair.scene=position(civilian);
        const auto previousPeds=incidentPeds;
        incidentPeds={civilian,civilian};
        service.collectGroundPatients(pair,player,{});
        expect(pair.additionalPatients.size()==1 && pair.additionalPatients.front()==civilian);
        expect(service.nextPatient(pair,player,GetTickCount64()) && pair.focus==civilian);
        incidentPeds=previousPeds;wounded=previouslyWounded;
        puts("EMS queued a second ground patient once across duplicate observations.");
        puts("EMS checked both injured occupants and waited for seat exits before clearance.");
    }
    static unsigned patrolRolls=0;
    const auto roll=[](){return ++patrolRolls==3;}; // Lowline, Lowline, Montagne
    for(size_t i=0;i<std::size(Responders::types);++i) {
        const auto& spec=Responders::types[i];auto& unit=service.units[i];
        if(spec.action==Action::RequestGround){
            carPaint=2;stationPreset=stationWhite=0;rejectWhite=false;
            installedLightMod=installedSiren=presetCount=preSeatWhites=0;
        }
        // Replay Test 28's late obstruction only after the crew model loads.
        // First block every replacement, then leave other road starts free.
        static bool streamed=false,blockAllStarts=false;
        static std::vector<Vector3> lateProbes;
        if(spec.action==Action::RequestEMS){
            vh::runtime.call=[]()->uint64_t*{
                if(current==FleetModel::loaded && args[0]==Responders::types[2].crew)streamed=true;
                auto* result=responder_test::invoke();
                if(streamed && current==Responders::occupiedAt && args[5]){
                    expect(args[2]==0x40c00000u); // 6 metre exclusion
                    Vector3 point{};memcpy(&point,args.data(),sizeof(point));
                    lateProbes.push_back(point);
                    if(blockAllStarts || distance(lateProbes.front(),point)<6.f)result[0]=1;
                }
                return result;
            };
            blockAllStarts=true;
            const auto blocked=service.request(spec.action,player,shift,appearanceReady);
            expect(blocked.find(L"approach became occupied")!=std::wstring::npos && !unit.car.valid());
            expect(!serviceDispatched(spec.action,blocked));
            expect(lateProbes.size()>1 && lateProbes.size()<=25); // final check + one 3 x 8 direction search
            lateProbes.clear();streamed=false;blockAllStarts=false;
        }
        const bool suspectAnchor=spec.action==Action::RequestGround && Responders::backupSubject(player).valid();
        const auto dispatched=service.request(spec.action,player,shift,appearanceReady,{},roll);
        if(spec.action==Action::RequestEMS){
            vh::runtime.call=responder_test::invoke;
            expect(lateProbes.size()>=3 && lateProbes.size()<=26 && distance(lateProbes.front(),padPosition)>=6.f);
            expect(distance(lateProbes.back(),padPosition)<.01f && distance(unit.returnPoint,padPosition)<.01f);
            expect(std::count_if(lateProbes.begin(),lateProbes.end(),[](Vector3 p){return distance(p,padPosition)<.01f;})>=2);
            puts("EMS retried a late road obstruction once and rechecked the replacement before dispatch.");
        }
        if(spec.action==Action::RequestGround)expect(carPaint==5 && unit.patrolNumber==1 && dispatched.find(L"17A1")!=std::wstring::npos);
        if(dispatched.find(L"dispatched")==std::wstring::npos)fwprintf(stderr,L"%ls: %ls\n",spec.name,dispatched.c_str());
        expect(dispatched.find(L"dispatched")!=std::wstring::npos);
        expect(serviceDispatched(spec.action,dispatched));
        expect(spawnedModel==(unit.patrolKit?unit.patrolKit->model:spec.model) && unit.car==car && unit.crew==unitDriver && aboard);
        if(spec.action==Action::RequestGround){
            // A rejected white must not erase a live finish when the police hardware works.
            expect(spawnedModel==0xe72c86983fef4c16ull && !presetCount && preSeatWhites==1);
            expect(installedLightMod==::fleet::keyLentoLights && installedSiren==Responders::stationSiren);
            expect(unit.patrolKit==&::fleet::marked[0] && fleetSamples.back().find("Backup / dispatched Lowline")==0);
            // The real request path logged the anchor it actually used.
            const char* anchorLog=suspectAnchor?"Backup / spawn road search anchored at suspect":
                                               "Backup / no valid suspect / anchored at officer";
            expect(std::any_of(fleetSamples.begin(),fleetSamples.end(),[&](const std::string& sample){return sample==anchorLog;}));
            unit.finishPaint.update(unit.finishPaint.nextPaint);
            carPaint=2;
            unit.finishPaint.update(unit.finishPaint.nextPaint);
            expect(carPaint==5 && unit.finishPaint.paint.checkAfter);
            carPaint=2; // The first finish did not stick. Try another eligible white.
            unit.finishPaint.update(unit.finishPaint.nextPaint);
            expect(unit.finishPaint.paint.preferred==1);
            unit.finishPaint.update(unit.finishPaint.nextPaint);
            expect(carPaint==1);
            rejectFirstLowline=true;presetCount=0;
            factoryPaintTest=true;carPaint=0;
            const bool priorRestraint=cuffs;
            const auto beforeChase=followerPosition;
            cuffs=false;driverSeated=true;
            followerPosition={0,350.f,0,0};
            buffaloLocator.start(civilian,fleeingVehicle,0);
            expect(service.request(spec.action,player,shift,appearanceReady,{},roll).find(L"dispatched")!=std::wstring::npos);
            const auto& secondUnit=service.units.back();
            expect(distance(secondUnit.scene,followerPosition)<.01f && distance(secondUnit.curb,followerPosition)<.01f);
            expect(distance(padPosition,followerPosition)<=120.f && distance(padPosition,officerPosition)>225.f &&
                   distance(secondUnit.returnPoint,padPosition)<.01f);
            puts("Backup 17A2 spawned on a road near the pursuit driver 350 m from the officer, with matching curb and scene.");
            buffaloLocator={};driverSeated=false;cuffs=priorRestraint;followerPosition=beforeChase;
            expect(kitPresets.back()==0xf8c7de61u && presetCount==2 && carPaint==0x07446f7bu);
            rejectFirstLowline=false;
            expect(service.units.size()==5 && service.units.back().car.valid() && unit.car.valid());
            service.units.pop_back(); // Fixture reuses the same native car and driver handles.
            installedLivery=0x95751f71;installedRim=0xad78e3e0;installedLightMod=0x5603ac09;carPaint=2;
            // A fresh Montagne with unsupported direct lights still needs
            // the full kit. Its late white should survive the fallback.
            const auto restoreWait=vh::runtime.wait;
            const auto previousPaintInstalls=paintInstalls;
            setupFrames=presetCount=0;blockDirectLights=true;rejectWhite=true;
            vh::runtime.wait=[](DWORD ms){
                if(!ms)++setupFrames;
                if(presetCount==1 && setupFrames==presetFrame+3)carPaint=0x07446f7bu;
            };
            expect(service.request(spec.action,player,shift,appearanceReady,{},roll).find(L"dispatched")!=std::wstring::npos);
            vh::runtime.wait=restoreWait;blockDirectLights=false;rejectWhite=false;
            expect(presetFrame>=3 && setupFrames>=presetFrame+3 && paintInstalls==previousPaintInstalls);
            const auto logged=[](const char* prefix){
                return std::any_of(fleetSamples.begin(),fleetSamples.end(),[&](const std::string& line){return line.find(prefix)==0;});
            };
            expect(logged("Backup / before base / preset B6213FB3 / primary 00000002"));
            expect(logged("Backup / station equipment unconfirmed / decal FEC0D8CA / wheels 82A28E34 / bar B7EC0DD7 / emergency 5603AC09"));
            expect(logged("Backup / after base / preset B6213FB3 / primary 07446F7B / specular BE2AB100"));
            expect(logged("Backup / after trim / primary 07446F7B / specular BE2AB100"));
            auto& suv=service.units.back();
            expect(suv.patrolKit==&::fleet::montagne && unit.patrolKit==&::fleet::marked[0] && suv.markings);
            expect(spawnedModel==0xab8a9425d879b1c4ull && kitPresets.back()==0xb6213fb3u && carPaint==0x07446f7bu);
            expect(installedLivery==0xfec0d8ca && installedRim==0x82a28e34 && installedRoof==0xb7ec0dd7 && installedLightMod==0x7e6c0562);
            expect(fleetSamples.back().find("Backup / dispatched Montagne")==0);
            // Simulate a late preset overwriting the livery and emergency module.
            installedLivery=0x95751f71;installedLightMod=0x5603ac09;
            service.tick(suv,spec,player,suv.checkMarkingsAt);
            expect(suv.markings && installedLivery==0xfec0d8ca && installedLightMod==0x7e6c0562 && patrolRolls==3);
            expect(fleetSamples.back().find("Backup / kit verified / Montagne")==0);
            installedLightMod=0x5603ac09;acceptLightMod=false;
            expect(!Responders::serviceTrim(suv.car,spec.action,suv.patrolKit) && installedLivery==0xfec0d8ca);
            Responders::logPatrolKit(suv,false);
            expect(fleetSamples.back().find("Backup / kit unconfirmed / Montagne")==0);
            acceptLightMod=true;installedLightMod=0x7e6c0562;
            // Actual initial primary colours from the three Test 35 dispatches.
            // The old path erased both paint slots by changing the entire base.
            aboard=false;
            for(unsigned initial:{0x8c773885u,0xe99c8fa2u,0x6b8733fau}){
                const auto& patrolTrim=initial==0xe99c8fa2u?::fleet::marked[0] : ::fleet::montagne;
                spawnedModel=patrolTrim.model;carPaint=initial;
                installedLightMod=installedLivery=installedRoof=installedRim=installedSiren=0;
                extraFits=extraWrites=0;
                const auto before=presetCount,whites=preSeatWhites;
                playerAboard=true;
                expect(!Responders::fitStationUnit(car,patrolTrim,shift,appearanceReady));
                expect(!installedLivery && carPaint==initial && preSeatWhites==whites);
                playerAboard=false;
                expect(Responders::fitStationUnit(car,patrolTrim,shift,appearanceReady));
                expect(presetCount==before && preSeatWhites==whites+1);
                expect(stationKitMatches(car,patrolTrim.model,patrolTrim) && carPaint==::fleet::stationPaint);
                expect(installedLivery==::fleet::stationDecal(patrolTrim) && installedRim==::fleet::stationRim &&
                    installedLightMod==::fleet::keyLentoLights && installedSiren==Responders::stationSiren);
                expect(Responders::fitStationUnit(car,patrolTrim,shift,appearanceReady));
                expect(presetCount==before && preSeatWhites==whites+1 && extraFits==7 && extraWrites==3);
            }
            aboard=true;
            puts("Test 35 Lowline and Montagne: station hardware and white without base swaps, occupied cars untouched.");
            carPaint=0;Responders::logPatrolKit(suv,false);
            expect(fleetSamples.back().find("Backup / kit unconfirmed / Montagne")==0);
            // Replay Test 33: both police kits stripped primary + specular
            // and all three standalone paint preset attempts failed.
            static int layerFits=0;
            const auto queueLayers=[](Vehicle v){expect(v==car);++layerFits;return true;};
            for(auto patrolTrim:{&::fleet::montagne,&::fleet::marked[0]}){
                Responders::Unit blank{};
                blank.car=car;blank.markings=true;blank.patrolKit=patrolTrim;
                spawnedModel=patrolTrim->model;installedLivery=::fleet::stationDecal(*patrolTrim);
                carPaint=0;rejectWhite=true;layerFits=0;
                blank.finishPaint.begin(car);
                const auto due=blank.finishPaint.nextPaint;
                expect(due && blank.finishPaint.paint.checkAfter==due && carPaint==0);
                Responders::checkPatrolFinish(blank,due-1,queueLayers);
                expect(!layerFits);
                Responders::checkPatrolFinish(blank,due,queueLayers);
                expect(layerFits==1 && blank.finishPaint.nextPaint==due+500);
                Responders::logPatrolKit(blank,false);
                expect(fleetSamples.back().find("Backup / kit unconfirmed / ")==0);
                carPaint=0x07446f7bu;
                Responders::checkPatrolFinish(blank,due+500,queueLayers);
                Responders::logPatrolKit(blank,false);
                expect(layerFits==1 && fleetSamples.back().find("Backup / kit verified / ")==0);
                // A delayed failure can't re-enter the same repair loop.
                carPaint=0;blank.finishPaint.begin(car);
                Responders::checkPatrolFinish(blank,blank.finishPaint.nextPaint,queueLayers);
                expect(layerFits==1);
                rejectWhite=false;
            }
            puts("Both backup models request missing paint layers once and wait for readback.");
            {
                // Every white was rejected: the player hears it once, not only the log.
                const auto noticesBefore=sceneNotices;
                const bool dutyBefore=desired.duty;
                sceneNotices.clear();desired.duty=true;
                Responders::Unit unpainted{};
                unpainted.car=car;unpainted.triedLayerRepair=true;
                carPaint=0;rejectWhite=true;
                unpainted.finishPaint.begin(car);
                unpainted.finishPaint.whiteItems={::fleet::stationPaint};
                const auto lastCheck=unpainted.finishPaint.nextPaint;
                expect(lastCheck && sceneNotices.empty());
                Responders::checkPatrolFinish(unpainted,lastCheck,queueLayers);
                expect(!unpainted.finishPaint.nextPaint && sceneNotices.size()==1 &&
                       sceneNotices.front()==L"Patrol backup vehicle white could not be confirmed.");
                Responders::checkPatrolFinish(unpainted,lastCheck+5000,queueLayers);
                expect(sceneNotices.size()==1);
                rejectWhite=false;desired.duty=dutyBefore;sceneNotices=noticesBefore;
                puts("Backup reported an exhausted patrol white once.");
            }
            service.units.pop_back();factoryPaintTest=false;
            {
                // A sage department's backup keeps its colour: no white before or after seating, no factory preset.
                agency::selected=agency::belville;carPaint=2;presetCount=0;
                const auto whites=preSeatWhites+paintInstalls;
                expect(service.request(spec.action,player,shift,appearanceReady,{},roll).find(L"dispatched")!=std::wstring::npos);
                auto& black=service.units.back();
                expect(black.patrolKit==::fleet::units().front() && black.patrolKit->finish==&::fleet::sage && black.markings && carPaint==::fleet::sage.layer);
                expect(!black.finishPaint.nextPaint && preSeatWhites+paintInstalls==whites && !presetCount);
                Responders::logPatrolKit(black,false);
                expect(fleetSamples.back().find("Backup / kit verified / Belville Buffalo")==0);
                service.units.pop_back();
                // Its lights refused: still no factory preset, there is none for it.
                refusedPart=::fleet::units().front()->lights;acceptLightMod=false;installedLightMod=0;carPaint=2;
                expect(service.request(spec.action,player,shift,appearanceReady,{},roll).find(L"dispatched")!=std::wstring::npos && !presetCount);
                refusedPart=0;acceptLightMod=true;
                service.units.pop_back();
                // Motorcycle backup: its own rider and bike, never as the ordinary answer, and refused where there is none.
                agency::selected=agency::viceCity;carPaint=2;
                const auto before=service.units.size();
                expect(service.request(spec.action,player,shift,appearanceReady,{},[]{return false;},true).find(L"on a motorcycle")!=std::wstring::npos);
                auto& bike=service.units.back();
                expect(crewModel==ridersOf(agency::viceCity)->male);
                expect(bike.patrolKit->bike() && spawnedModel==::fleet::policeBike && bike.markings && installedLivery==0x24157728u);
                Responders::logPatrolKit(bike,false);
                expect(fleetSamples.back().find("Backup / kit verified / Vice City Motorcycle")==0);
                service.units.pop_back();expect(!::fleet::units().front()->bike());
                carPaint=2;pairSpawned=false;
                expect(service.request(spec.action,player,shift,appearanceReady,{},[]{return true;},true).find(L"on a motorcycle")!=std::wstring::npos);
                expect(crewModel==ridersOf(agency::viceCity)->female);service.units.pop_back();
                // No rider in the game: the department's officer, and the helmet is asked for.
                agency::selected=agency::leonard;carPaint=2;pairSpawned=false;fleetSamples.clear();
                expect(service.request(spec.action,player,shift,appearanceReady,{},[]{return false;},true).find(L"on a motorcycle")!=std::wstring::npos);
                expect(crewModel==agency::list[agency::leonard].male && service.units.back().patrolKit->livery==0x8d61f695u);
                expect(std::count(fleetSamples.begin(),fleetSamples.end(),"Backup / motorcycle helmet not confirmed")==1); // no wardrobe in this fixture
                service.units.pop_back();
                agency::selected=agency::keyLento;
                expect(service.request(spec.action,player,shift,appearanceReady,{},[]{return false;},true)==L"Key Lento has no motorcycle unit.");
                service.units.resize(before);
            }
            spawnedModel=unit.patrolKit->model;installedLivery=unit.patrolKit->livery;carPaint=1;
            puts("Patrol backup: independent Lowline, Lowline, Montagne choices, seated station paint, per-unit repairs and readbacks passed.");
        }
        if(spec.action==Action::RequestEMS){
            expect(fitted==127 && unit.checkMarkingsAt);
            serviceLivery=0x123abc;blockedPart=0xf2ab3402u;
            expect(!Responders::serviceTrim(unit.car,spec.action) && serviceLivery==0x123abc);
            blockedPart=0;
            expect(Responders::serviceTrim(unit.car,spec.action) && serviceLivery==0xf2ab3402u);
            puts("EMS replaced an occupied decal and restored the old decal on rejection.");
            fitted=0;blockedPart=fittings[3][1];expect(!Responders::serviceTrim(unit.car,spec.action));
            blockedPart=0;expect(Responders::serviceTrim(unit.car,spec.action));
        }
        if(spec.action==Action::RequestEMS)expect(serviceLivery==0xf2ab3402u);
        if(Responders::twoPerson(spec.action))expect(unit.partner==partner && partnerSeat==0 && unit.markings && serviceLivery!=0);
        if(spec.action==Action::RequestGround) {
            const bool wasCuffed=cuffs;cuffs=false;
            const auto now=GetTickCount64();
            driverSeated=true;
            buffaloLocator.start(civilian,fleeingVehicle,now);
            service.tick(unit,spec,player,now);
            expect(chaseOrders==1 && !followOrders && unit.focus==civilian && unit.phase==Responders::Phase::EnRoute);
            service.tick(unit,spec,player,now+500);
            busyTask=203;service.tick(unit,spec,player,now+3600);busyTask=-1;
            expect(chaseOrders==1 && !followOrders);
            service.tick(unit,spec,player,now+5500);
            expect(followOrders==1 && unit.focus==civilian && unit.followingVehicle);
            driverSeated=false;
            const auto original=incidentPeds[0];
            incidentPeds[0]=civilian;missingExitRoad=true;
            padPosition=unit.curb;
            exitPoint=padPosition;exitPoint->x+=90.f;
            service.tick(unit,spec,player,now+6000);
            expect(unit.focus==civilian && !unit.pursuitCar.valid() && unit.needsCurb &&
                   unit.phase==Responders::Phase::EnRoute && aboard);
            missingExitRoad=false;
            service.tick(unit,spec,player,now+10500);
            expect(unit.focus==civilian && !unit.needsCurb && unit.phase==Responders::Phase::EnRoute &&
                   distance(unit.curb,*exitPoint)<43.f);
            exitPoint.reset();
            incidentPeds[0]=original;buffaloLocator={};cuffs=wasCuffed;
        }
        if(spec.action==Action::RequestAir) {
            {
                // A player saw it hang in the air. It is released again while it does not move, then given up.
                static decltype(vh::runtime.call) hangCall;static int hangFree,hangWake;hangCall=vh::runtime.call;hangFree=hangWake=0;
                vh::runtime.call=[]()->uint64_t*{
                    static uint64_t none[4]{};
                    if(current==patrol::freezePosition && args[0]==car.a && !args.at(2)){++hangFree;return none;}
                    if(current==Responders::wakePhysics){++hangWake;return none;}
                    return hangCall();
                };
                Responders hang;hang.units.assign(1,unit);auto& stuck=hang.units[0];
                stuck.phase=Responders::Phase::EnRoute;stuck.hoverSince=0;stuck.launches=0;
                const ULONGLONG from=GetTickCount64();Vector3 at{5,5,60,0};
                expect(hang.launched(stuck,at,from) && hang.launched(stuck,at,from+3900) && !hangFree);
                expect(hang.launched(stuck,at,from+4100) && hangFree==1 && hangWake==1 && !stuck.nextTask);
                at.x+=30.f;expect(hang.launched(stuck,at,from+8300) && hangFree==1); // it flies: left alone
                for(int again=1;again<=3;++again)expect(hang.launched(stuck,at,from+8300+4000*again) && hangFree==1+again);
                const auto kept=desired.duty;desired.duty=false;stuck.car=stuck.pursuitCar={};stuck.crew=stuck.partner=stuck.helmetLender={}; // the give-up must not remove the shared unit
                expect(!hang.launched(stuck,at,from+8300+16000) && hangFree==4);desired.duty=kept;
                vh::runtime.call=hangCall;
            }
            padPosition={0,0,50,0};service.nextTick=0;service.update(player,true,shift);
            expect(airOrders>0 && unit.phase==Responders::Phase::Working);
            expect(spec.model==0x58fc7079f9a30abaull && unit.markings && !unit.trimRetries);
            const bool oldCuffs=cuffs;const auto originalActor=incidentPeds[0];cuffs=false;
            incidentPeds[0]=civilian;hasSight=true;service.tick(unit,spec,player,GetTickCount64());
            expect(unit.visual && unit.focus==civilian);
            expect(service.sees(civilian));hasSight=false;expect(service.sees(civilian));unit.visual=false;expect(!service.sees(civilian));hasSight=unit.visual=true;
            service.drawSearchlight(true,shift);expect(lightDraws==1);
            hasSight=false;service.tick(unit,spec,player,GetTickCount64()+500);
            expect(unit.visual && unit.focus==civilian);
            unit.lastSighting=GetTickCount64()-2000;service.drawSearchlight(true,shift);expect(lightDraws==1);
            unit.lastSighting-=3000;hasSight=false;service.tick(unit,spec,player,GetTickCount64());
            expect(!unit.visual && unit.focus==civilian); // still searching for them
            {
                const auto airOfficer=officerPosition;officerPosition.x+=900.f;unit.lastSighting=GetTickCount64()-21000;
                service.tick(unit,spec,player,GetTickCount64());expect(!unit.visual && unit.focus==player);
                // Test 7: someone on the run, far off and out of sight, is still who it goes after.
                const auto calmBefore=nativeFlight;nativeFlight=true;service.tick(unit,spec,player,GetTickCount64());
                expect(!unit.visual && unit.focus==civilian);
                // Once they have escaped, it comes back to the officer.
                PriorityScene over;auto* const sceneBefore=std::exchange(activeScene,&over);
                expect(Responders::activeRunner()==civilian);over.results[0]=PriorityScene::Result::Escaped;
                unit.lastSighting=GetTickCount64()-21000;service.tick(unit,spec,player,GetTickCount64());
                expect(!Responders::activeRunner().valid() && unit.focus==player);
                activeScene=sceneBefore;nativeFlight=calmBefore;officerPosition=airOfficer;
            }
            service.drawSearchlight(true,shift);expect(lightDraws==1);
            hasSight=true;
            {
                // Test 7: it came in over the officer while the driver was 500 m away. It starts behind who is on the run.
                static decltype(vh::runtime.call) nearCall;static uint64_t behind;nearCall=vh::runtime.call;behind=0;
                vh::runtime.call=[]()->uint64_t*{
                    if(current==0x4F1ED7B7E7660CD7ull && args.size()>3){Vector3 v{};std::memcpy(&v,&args.at(2),sizeof v);if(v.z>=70.f)behind=args[0];}
                    return nearCall();
                };
                Responders late;const auto calmBefore=nativeFlight,dutyBefore=desired.duty;nativeFlight=true;desired.duty=true;
                const auto counted=std::make_tuple(crewRemovals,carRemovals,carReleases);const auto padBefore=padPosition;const auto modelBefore=spawnedModel;
                late.request(Action::RequestAir,player,shift,appearanceReady);
                const auto made=std::find_if(late.units.begin(),late.units.end(),[](const auto& u){return u.car.valid();});
                expect(made!=late.units.end() && behind==civilian.a && made->focus==civilian);
                down=unitDriver;late.nextTick=0;late.update(player,true,shift);down={};
                expect(sceneNotices.back()==L"Air support is down. Request another unit.");
                nativeFlight=calmBefore;desired.duty=dutyBefore;vh::runtime.call=nearCall;
                std::tie(crewRemovals,carRemovals,carReleases)=counted;padPosition=padBefore;spawnedModel=modelBefore;
            }
            incidentPeds[0]=originalActor;cuffs=oldCuffs;
        } else {
            padPosition=unit.curb;service.nextTick=0;service.update(player,true,shift);
            expect(unit.phase==Responders::Phase::Parking && !aboard);
            if(spec.action==Action::RequestEMS) mission=true;
            if(spec.action==Action::RequestFire){remoteFire=true;firefighter=officerPosition;firefighter.x+=45.f;}
            const bool previousDuty=desired.duty;
            if(spec.action==Action::RequestGround){desired.duty=true;while(takeIntel()){}}
            service.nextTick=0;service.update(player,true,shift);
            expect(unit.phase==Responders::Phase::Working);
            if(spec.action==Action::RequestGround){
                const auto arrivalReport=takeIntel();
                expect(arrivalReport && arrivalReport->kind==IntelReport::Kind::Backup &&
                    arrivalReport->clips==std::vector<std::string>({"unit-alpha","letter-1","unit-arrival"}) && !takeIntel());
                backupTransmission(shift+1,1,false);
                expect(!takeIntel());
                backupTransmission(shift,0,true);
                const auto failedReport=takeIntel();
                expect(failedReport && failedReport->clips==std::vector<std::string>({"backup-unavailable"}));
                desired.duty=previousDuty;
                const auto oldActor=incidentPeds[0];const bool oldCuffs=cuffs;
                incidentPeds[0]=civilian;cuffs=false;hostile=true;hasSight=false;
                service.work(unit,spec.action,player);expect(backupCombat==0);
                // A combat flag alone is not an active shooter.
                hasSight=true;service.work(unit,spec.action,player);expect(backupCombat==0);
                cuffs=true;unit.expires=GetTickCount64()+1;service.work(unit,spec.action,player);
                expect(backupCombat==0 && heldScene>0 && unit.expires>GetTickCount64()+110000);
                hostile=false;cuffs=oldCuffs;incidentPeds[0]=oldActor;
            }
            if(spec.action==Action::RequestEMS) {
                expect(patientHealth==35 && !unit.aided);
                dying=true;patientHealth=0;
                mission=false;unit.nextTask=0;service.nextTick=0;service.update(player,true,shift);
                expect(!unit.aided && patientHealth==0);prone=true;
                unit.nextTask=0;service.nextTick=0;service.update(player,true,shift);
                expect(patientHealth==100 && !unit.aided && unit.phase==Responders::Phase::Working && revived==1);
                {
                    auto stalled=unit;
                    service.tick(stalled,spec,player,(std::max)(stalled.assessment,stalled.lastAid)+30001);
                    expect(!stalled.aided && stalled.phase==Responders::Phase::Boarding);
                    aboard=false;partnerSeat=-2;boardOrders=0;
                }
                prone=false;unit.nextTask=0;service.nextTick=0;service.update(player,true,shift);
                expect(unit.phase==Responders::Phase::Working && unit.nextTask>=unit.uprightSince+3000);
                secondLook(unit);unit.nextTask=0;service.nextTick=0;service.update(player,true,shift);
                expect(unit.aided && revived==1 && sirenOn>0 && nativeSirenStarts>0);
                partnerPosition=padPosition;medicPosition=padPosition;medicPosition->x+=9.f;refuseSeat=true;
                service.nextTick=0;service.update(player,true,shift);
                expect(unit.phase==Responders::Phase::Boarding && boardOrders==2 && !aboard && partnerSeat==0);
                refuseSeat=false;
                service.tick(unit,spec,player,unit.boardSince+11000);
                expect(boardOrders==2 && !aboard && unit.nextBoard[0]>unit.boardSince+11000);
                medicPosition=padPosition;
                service.tick(unit,spec,player,unit.boardSince+14500);
                expect(boardOrders==3 && aboard && partnerSeat==0);
                medicPosition.reset();partnerPosition.reset();
                puts("Medics boarded independently, without repeating the passenger task or waiting 21 seconds.");
                const auto routes=unitRouteCount;
                const auto priorWander=wanderOrders;
                const auto pilot=unit.driverIsPartner?unit.partner:unit.crew;
                retainedDriver=0;
                service.nextTick=0;service.update(player,true,shift);
                expect(unit.phase==Responders::Phase::Departing && unitRouteCount>routes);
                service.tick(unit,spec,player,unit.nextDrive+1);
                expect(unitRouteCount>routes+1 && unit.car.valid() && !retainedDriver && unit.exitOrders==2);
                const auto lastExit=unit.lastExit;
                service.tick(unit,spec,player,unit.nextDrive+1);
                expect(unit.exitOrders==3 && distance(lastExit,unit.lastExit)>10.f && !retainedDriver);
                padPosition.x+=20;service.nextTick=0;service.update(player,true,shift);
                expect(!unit.car.valid() && wanderOrders>priorWander && retainedDriver==pilot.a);
            }
            if(spec.action==Action::RequestFire) {
                expect(fireWalks==1 && sceneFires==1 && !unit.aided);
                unit.lastFootProgress=GetTickCount64()-41000;unit.nextTask=0;service.nextTick=0;service.update(player,true,shift);
                expect(!unit.car.valid() && sceneFires==1);
                expect(service.request(spec.action,player,shift,appearanceReady).find(L"dispatched")!=std::wstring::npos);
                padPosition=unit.curb;service.nextTick=0;service.update(player,true,shift);
                firefighter=officerPosition;firefighter.x+=9.f;service.nextTick=0;service.update(player,true,shift);
                expect(sceneFires==0 && unit.aided);
                {
                    // The fire can go out between two crew orders: confirmed once, and only if this crew saw it burning.
                    const auto fireNotices=sceneNotices;const bool fireDuty=desired.duty;const auto fireCrewAt=firefighter;
                    desired.duty=true;
                    auto arrive=[&](float range){
                        sceneNotices.clear();firefighter=officerPosition;firefighter.x+=range;
                        Responders::Unit made{};
                        made.kind=unit.kind;made.car=unit.car;made.crew=unit.crew;made.scene=unit.scene;
                        made.shiftId=unit.shiftId;made.phase=Responders::Phase::Working;
                        return made;
                    };
                    auto confirmations=[&]{
                        return std::count(sceneNotices.begin(),sceneNotices.end(),std::wstring(L"Fire crew confirms the scene fire is out."));
                    };
                    // Out during the walk.
                    auto walkingCrew=arrive(45.f);
                    const auto walksBefore=fireWalks;
                    sceneFires=1;service.work(walkingCrew,spec.action,player);
                    expect(fireWalks==walksBefore+1 && !walkingCrew.aided && !confirmations());
                    sceneFires=0;service.work(walkingCrew,spec.action,player);
                    expect(walkingCrew.aided && confirmations()==1);
                    service.work(walkingCrew,spec.action,player);
                    expect(confirmations()==1 && fireWalks==walksBefore+1);
                    // Still counted right after the extinguish call, gone by the next order.
                    auto sprayingCrew=arrive(9.f);
                    fireLingers=true;sceneFires=1;service.work(sprayingCrew,spec.action,player);fireLingers=false;
                    expect(sceneFires==1 && !sprayingCrew.aided && !confirmations());
                    sceneFires=0;service.work(sprayingCrew,spec.action,player);
                    service.work(sprayingCrew,spec.action,player);
                    expect(sprayingCrew.aided && confirmations()==1);
                    // Never a fire here, with or without an invalid count first: nothing to confirm.
                    auto idleCrew=arrive(9.f);
                    for(int count:{0,-1,0}){
                        sceneFires=count;service.work(idleCrew,spec.action,player);
                        expect(!idleCrew.aided && !confirmations());
                    }
                    // An invalid count is not "out", and does not restart the blocked-approach clock.
                    auto waitingCrew=arrive(45.f);
                    sceneFires=1;service.work(waitingCrew,spec.action,player);
                    const auto stalledSince=GetTickCount64()-20000;
                    waitingCrew.lastFootProgress=stalledSince;
                    sceneFires=-1;service.work(waitingCrew,spec.action,player);
                    expect(!waitingCrew.aided && !confirmations() && waitingCrew.lastFootProgress==stalledSince);
                    sceneFires=0;service.work(waitingCrew,spec.action,player);
                    expect(waitingCrew.aided && confirmations()==1);
                    sceneFires=0;firefighter=fireCrewAt;desired.duty=fireDuty;sceneNotices=fireNotices;
                }
                remoteFire=false;
            }
        }
        if(spec.action==Action::RequestGround) playerAboard=true;
        service.update(player,false,shift);
        expect(!unit.car.valid() && !unit.crew.valid());
        playerAboard=false;
    }
    expect(patrolRolls==3 && carReleases==2 && carRemovals==3 && crewRemovals==4);
    expect(service.request(Action::RequestEMS,player,shift,appearanceReady).find(L"injured person")!=std::wstring::npos);
    patientHealth=35;
    refuseSeat=true;
    expect(service.request(Action::RequestEMS,player,shift,appearanceReady).find(L"assignment failed")!=std::wstring::npos);
    expect(!service.units[2].car.valid() && !service.units[2].crew.valid() && carRemovals==4);
    refuseSeat=false;
    {
        // 0.7.0 welfare EMS through the real global responders.request: a hurt pedestrian
        // agreed, the officer chose "Request EMS for this person".
        expect(!welfareStubbed && !responders.units[2].car.valid());
        serviceDispatches.clear();
        TalkSession seeded;
        seeded.person=civilian;seeded.generation=shift;seeded.role=TalkRole::Pedestrian;seeded.welfare=WelfareState::Hurt;
        speaking=seeded;
        const Request choice{Action::TalkChoice,0,shift,civilian};
        // Refused by the real request (crew assignment): shown, retry kept, nothing queued.
        refuseSeat=true;
        welfareEMS(choice,player,conversation().epoch,appearanceReady);
        refuseSeat=false;
        expect(!takeServiceDispatch() && !responders.units[2].car.valid() && speaking.person==civilian);
        const auto refused=conversation(); // One copy: begin and end from the same vector.
        expect(refused.line.find(L"EMS not requested. ")==0 && refused.line.find(L"assignment failed")!=std::wstring::npos);
        expect(std::any_of(refused.options.begin(),refused.options.end(),
            [](const Entry& e){return e.key==unsigned(Topic::WelfareRequestEMS);}));
        // Accepted: a unit pinned on this person, one acknowledgement, hold released, closing page.
        welfareEMS(choice,player,conversation().epoch,appearanceReady);
        expect(responders.units[2].car.valid() && responders.units[2].focus==civilian && responders.treating(civilian));
        const auto ack=takeServiceDispatch();
        expect(ack && *ack==Action::RequestEMS && !takeServiceDispatch());
        const auto accepted=conversation();
        expect(serviceDispatched(Action::RequestEMS,accepted.line) && accepted.options.empty() && !speaking.person.valid());
        // The same person again, now treated: refused before any request, no retry.
        speaking=seeded;
        welfareEMS(choice,player,accepted.epoch,appearanceReady);
        const auto treated=conversation();
        expect(!takeServiceDispatch() && treated.line==L"EMS not requested. A paramedic is already with this person." &&
               !treated.options.empty() && std::none_of(treated.options.begin(),treated.options.end(),
               [](const Entry& e){return e.key==unsigned(Topic::WelfareRequestEMS);}));
        releaseTalkHold();endConversation();
        responders.update(player,false,shift);
        expect(!responders.units[2].car.valid() && !responders.units[2].crew.valid() && !takeServiceDispatch());
        puts("Welfare EMS via the real responders.request: crew refusal retryable, pinned unit dispatched once, treated person refused.");
    }
    {
        // 0.8.0 Test 2 ground backup: the right person, one order at a time, and
        // a blocked approach told apart from a slow one.
        const auto savedPeds=incidentPeds;
        const auto savedSuspect=suspect,savedDriver=trafficStop.driver;
        const auto savedStage=stage;
        const auto savedStolen=buffaloLocator,savedTraffic=trafficLocator;
        const auto savedFollower=followerPosition,savedOfficer=officerPosition,savedPad=padPosition;
        const auto savedNotices=sceneNotices;
        const auto savedMedic=medicPosition;
        const bool savedCuffs=cuffs,savedSight=hasSight,savedAboard=aboard,savedHostile=hostile,savedSeated=driverSeated;
        const bool savedDuty=desired.duty,savedPursuit=trafficStop.pursuit,savedMissing=missingExitRoad;
        const int savedTask=busyTask,savedPartnerSeat=partnerSeat;
        const auto savedDown=down;
        const auto& backupSpec=Responders::types[0];
        const auto t=GetTickCount64();
        trafficStop.driver={};trafficStop.pursuit=false;trafficLocator={};
        busyTask=-1;partnerSeat=-2;down={};officerPosition={};refuseSeat=false;
        auto fresh=[&](Responders::Phase phase,Ped target){
            incidentPeds={};suspect={};stage=Custody::None;buffaloLocator={};
            cuffs=hostile=driverSeated=missingExitRoad=false;hasSight=true;
            suspectFiring=suspectArmed=officerFiring=officerArmed=officerOwnsSidearm=officerFighting=false;
            sidearmSelects=combatTaskTakes=true;secondShooter=combatSubject=0;
            aboard=phase!=Responders::Phase::Working;
            medicPosition=Vector3{};followerPosition={0,30.f,0,0};
            Responders::Unit made;
            made.car=car;made.crew=unitDriver;made.shiftId=shift;made.markings=true;made.phase=phase;
            made.focus=target;made.scene=followerPosition;made.expires=t+120000;
            made.nextSirenCheck=t+1000000;
            return made;
        };
        {
            // Assignment. The request rules out a retry target 200 m away and
            // anchors at the officer. The first tick used to drive to them anyway.
            auto unit=fresh(Responders::Phase::EnRoute,{});
            suspect=civilian;stage=Custody::Fled;unit.scene=officerPosition;
            followerPosition={0,200.f,0,0};padPosition={0,-60.f,0,0};
            expect(!Responders::backupSubject(player).valid());
            service.tick(unit,backupSpec,player,t);
            expect(unit.focus!=civilian && distance(unit.scene,officerPosition)<.01f);
            followerPosition={0,100.f,0,0};
            service.tick(unit,backupSpec,player,t+500);
            expect(unit.focus==civilian && distance(unit.scene,followerPosition)<.01f);
            // Once assigned, keep them when the officer falls behind.
            followerPosition={0,200.f,0,0};
            service.tick(unit,backupSpec,player,t+5000);
            expect(unit.focus==civilian && distance(unit.scene,followerPosition)<.01f);
        }
        {
            // Blocked car, moving subject. Every new curb restarted the ten second
            // clock, so the officer never got out.
            auto unit=fresh(Responders::Phase::EnRoute,{});
            suspect=civilian;stage=Custody::Fled;padPosition={0,-60.f,0,0};
            followerPosition={0,-20.f,0,0};service.tick(unit,backupSpec,player,t);
            followerPosition.x=14.f;service.tick(unit,backupSpec,player,t+4500);
            followerPosition.x=0.f;service.tick(unit,backupSpec,player,t+9000);
            expect(unit.phase==Responders::Phase::EnRoute && aboard);
            service.tick(unit,backupSpec,player,t+10500);
            expect(unit.phase==Responders::Phase::Parking && !aboard);
            // No street near the subject: the same car waited at 45 m until it expired.
            unit=fresh(Responders::Phase::EnRoute,{});
            suspect=civilian;stage=Custody::Fled;missingExitRoad=true;
            followerPosition={0,-15.f,0,0};
            service.tick(unit,backupSpec,player,t);
            service.tick(unit,backupSpec,player,t+5000);
            expect(unit.needsCurb && unit.phase==Responders::Phase::EnRoute && aboard);
            service.tick(unit,backupSpec,player,t+10500);
            expect(!unit.needsCurb && unit.phase==Responders::Phase::Parking && !aboard);
        }
        {
            // Slow but closing: do not stand down on the fixed two minute limit.
            auto unit=fresh(Responders::Phase::EnRoute,civilian);
            suspect=civilian;stage=Custody::Fled;followerPosition={};unit.scene={};unit.curb={};
            unit.expires=t+700;
            padPosition={0,-100.f,0,0};service.tick(unit,backupSpec,player,t);
            expect(unit.expires==t+700); // The first sample proves nothing.
            service.tick(unit,backupSpec,player,t+250);
            expect(unit.expires==t+700);
            padPosition.y=-90.f;service.tick(unit,backupSpec,player,t+500);
            expect(unit.phase==Responders::Phase::EnRoute && unit.expires==t+60500);
            service.tick(unit,backupSpec,player,t+1000);
            expect(unit.expires==t+60500);
        }
        for(const size_t kind:{size_t(0),size_t(2)}){
            // Boxed in on the way. Drive orders come first; then, once and only out of sight, a clear lane nearer the scene.
            const auto& spec=Responders::types[kind];
            const auto stuck=[&]{
                auto made=fresh(Responders::Phase::EnRoute,civilian);
                made.kind=kind;if(kind==2){made.partner=partner;made.reportedContact=true;}
                suspect=civilian;stage=Custody::Fled;followerPosition={};made.scene={};made.curb={};
                padPosition={0,-130.f,0,0};setDowns=0;carSeen=laneSeen=false;unitCarSpeed=0;
                service.tick(made,spec,player,t);return made;
            };
            auto unit=stuck();
            if(kind==0){
                // Backup: a second order after four seconds standing still, the clear lane after ten.
                service.tick(unit,spec,player,t+3500);expect(!unit.stuckOrders);
                service.tick(unit,spec,player,t+4500);expect(unit.stuckOrders==1 && !setDowns);
                service.tick(unit,spec,player,t+9000);expect(!setDowns);
            }else{service.tick(unit,spec,player,t+10500);expect(!setDowns && unit.nextDrive>t+10500);}
            unit.expires=t+20000;
            service.tick(unit,spec,player,t+(kind==0?10500:19000));
            const float left=distance(padPosition,{});
            expect(setDowns==1 && unit.phase==Responders::Phase::EnRoute && left>=35.f && left<130.f && unit.expires>=t+70000);
            // Never twice, even when it ends up boxed in far away again.
            padPosition={0,-130.f,0,0};
            for(unsigned later=19500;later<=67500;later+=3000)service.tick(unit,spec,player,t+later);
            expect(setDowns==1);
            // Someone rides in the back: their car is never moved.
            unit=stuck();rider=civilian;
            service.tick(unit,spec,player,t+10500);service.tick(unit,spec,player,t+19000);service.tick(unit,spec,player,t+28000);
            expect(!setDowns);rider={};
            // The crew's own partner is not a passenger.
            if(kind==2){unit=stuck();rider=partner;service.tick(unit,spec,player,t+10500);unit.expires=t+20000;service.tick(unit,spec,player,t+19000);expect(setDowns==1);rider={};}
            // The player can see the car, the lane, or is right there: nothing moves.
            for(int reason=0;reason<3;++reason){
                unit=stuck();carSeen=reason==0;laneSeen=reason==1;
                if(reason==2)officerPosition={0,-110.f,0,0};
                service.tick(unit,spec,player,t+10500);service.tick(unit,spec,player,t+19000);service.tick(unit,spec,player,t+28000);
                expect(!setDowns && distance(padPosition,{0,-130.f,0,0})<.01f);
                officerPosition={};
            }
            // Driving around without getting closer: brought to a stop first, then moved.
            unit=stuck();unitCarSpeed=9.f;const auto stops=unitHalts;
            service.tick(unit,spec,player,t+20000);expect(!setDowns && unitHalts==stops);
            service.tick(unit,spec,player,t+41000);expect(!setDowns && unitHalts==stops+1);
            unitCarSpeed=0;service.tick(unit,spec,player,t+44000);expect(setDowns==1);
            if(kind==0){
                // In plain view 80 m away: the officer gets out and comes on foot instead.
                unit=stuck();padPosition={0,-80.f,0,0};carSeen=true;unitCarSpeed=0;
                service.tick(unit,spec,player,t+5000);expect(unit.phase==Responders::Phase::EnRoute && aboard);
                service.tick(unit,spec,player,t+10500);expect(!setDowns && unit.phase==Responders::Phase::Parking && !aboard);
            }
            unitCarSpeed=0;carSeen=laneSeen=false;
        }
        {
            // Driver bails out while the officer is getting back in.
            auto unit=fresh(Responders::Phase::Working,civilian);
            padPosition={};incidentPeds[0]=civilian;buffaloLocator.start(civilian,fleeingVehicle,0);
            auto walks=crewWalks;const auto boards=boardOrders;
            service.work(unit,Action::RequestGround,player);
            expect(crewWalks==++walks && unit.approachTarget==civilian);
            driverSeated=true;
            service.tick(unit,backupSpec,player,t);
            expect(boardOrders==boards+1 && aboard && !unit.approachTarget.valid());
            driverSeated=false;
            service.tick(unit,backupSpec,player,t+500);
            expect(unit.phase==Responders::Phase::Parking && !aboard && crewWalks==walks);
            service.tick(unit,backupSpec,player,t+1000);
            expect(unit.phase==Responders::Phase::Working && crewWalks==++walks && unit.approachTarget==civilian);
            // Back in pursuit straight from parking: release the arrival halt first.
            unit=fresh(Responders::Phase::Parking,civilian);
            incidentPeds[0]=civilian;buffaloLocator.start(civilian,fleeingVehicle,0);driverSeated=true;
            const auto halts=crewHaltReleases,chases=chaseOrders;
            service.tick(unit,backupSpec,player,t);
            expect(unit.phase==Responders::Phase::EnRoute && crewHaltReleases==halts+1 && chaseOrders==chases+1);
        }
        {
            // The assigned subject is around the corner. The officer used to
            // report the scene covered from beside the car.
            auto unit=fresh(Responders::Phase::Working,civilian);
            suspect=civilian;stage=Custody::Fled;hasSight=false;
            const auto walks=crewWalks,pauses=heldScene;
            service.work(unit,Action::RequestGround,player);
            expect(crewWalks==walks+1 && heldScene==pauses && !unit.reportedContact);
            // Unreachable and never seen: hold the scene instead of deleting the unit.
            unit.footRetries=2;unit.footProgress=GetTickCount64()-7000;
            service.work(unit,Action::RequestGround,player);
            expect(unit.car==car && unit.crew==unitDriver && heldScene==pauses+1 && crewWalks==walks+1 && !unit.focus.valid());
            // Another hidden person is not this unit's assignment.
            unit=fresh(Responders::Phase::Working,{});
            suspect=civilian;stage=Custody::Fled;hasSight=false;
            service.work(unit,Action::RequestGround,player);
            expect(crewWalks==walks+1 && heldScene==pauses+2);
        }
        {
            // A detour widens the gap while the officer walks normally.
            auto unit=fresh(Responders::Phase::Working,civilian);
            suspect=civilian;stage=Custody::Fled;
            auto walks=crewWalks;
            service.work(unit,Action::RequestGround,player);
            expect(crewWalks==++walks);
            medicPosition=Vector3{6.f,0,0,0};unit.footProgress=GetTickCount64()-7000;
            service.work(unit,Action::RequestGround,player);
            expect(crewWalks==walks && !unit.footRetries);
            // Standing still is still a stall, and so is pacing with no gain.
            unit.footProgress=GetTickCount64()-7000;
            service.work(unit,Action::RequestGround,player);
            expect(crewWalks==++walks && unit.footRetries==1);
            medicPosition=Vector3{};unit.footProgress=GetTickCount64()-7000;unit.footGain=GetTickCount64()-46000;
            service.work(unit,Action::RequestGround,player);
            expect(crewWalks==++walks && unit.footRetries==2);
            // The same officer chasing someone who keeps moving is not blocked.
            medicPosition=Vector3{0,10.f,0,0};followerPosition={0,45.f,0,0};
            unit.footProgress=GetTickCount64()-7000;
            service.work(unit,Action::RequestGround,player);
            expect(crewWalks==walks && !unit.footRetries && unit.car.valid());
        }
        {
            // Only a shot seen from an armed suspect authorizes combat.
            const bool flightBefore=nativeFlight,ragdollBefore=ragdollActive;
            const auto occludedBefore=occludedShopPed;
            ragdollActive=false;
            auto run=[&](Responders::Unit& who,ULONGLONG from,ULONGLONG to){
                for(auto at=from;at<=to;at+=500)service.tick(who,backupSpec,player,t+at);
            };
            auto armedScene=[&](bool drawn){
                Responders::shots={};
                auto made=fresh(Responders::Phase::Working,civilian);
                incidentPeds[0]=civilian;suspectArmed=suspectFiring=true;officerArmed=drawn;
                return made;
            };
            auto combatLogged=[](const char* text){
                return std::any_of(fleetSamples.begin(),fleetSamples.end(),[&](const std::string& entry){return entry.find(text)!=std::string::npos;});
            };
            struct Quiet {bool melee,armed,firing,sight,flight;};
            for(const auto& quiet:{Quiet{true,false,false,true,false},   // melee
                                   Quiet{true,true,false,true,false},    // in combat, armed, no shot
                                   Quiet{false,true,false,true,true},    // armed runner
                                   Quiet{false,false,true,true,false}}){ // no firearm
                auto unit=armedScene(true);
                hostile=quiet.melee;suspectArmed=quiet.armed;suspectFiring=quiet.firing;
                hasSight=quiet.sight;nativeFlight=quiet.flight;
                const auto fights=backupCombat;
                run(unit,0,8000);
                expect(backupCombat==fights && !unit.combatTarget.valid() && !unit.threat.valid());
            }
            nativeFlight=false;
            {
                // Disarmed officer: draw first, keep the authorization through the pause between bursts.
                auto unit=armedScene(false);fleetSamples.clear();
                const auto fights=backupCombat,picks=sidearmSelections,clearsBefore=crewClears,walks=crewWalks;
                service.tick(unit,backupSpec,player,t);
                expect(unit.combatTarget==civilian && backupCombat==fights && combatLogged("combat authorized"));
                suspectFiring=false;officerOwnsSidearm=true;
                run(unit,500,1000);
                expect(sidearmSelections==picks+1 && officerArmed && backupCombat==fights+1 && combatSubject==civilian.a);
                expect(combatLogged("firearm readback confirmed") && combatLogged("combat order 1 issued"));
                // An order is not a shot.
                run(unit,1500,2000);
                expect(!unit.fight.fired && !combatLogged("officer shooting confirmed"));
                officerFiring=true;run(unit,2500,2500);
                expect(unit.fight.fired && combatLogged("officer shooting confirmed"));
                run(unit,3000,5500);
                expect(backupCombat==fights+1 && unit.combatTarget==civilian && crewClears==clearsBefore && crewWalks==walks);
                // No further shot: stop, then cover from a distance.
                run(unit,15000,15000);
                expect(!unit.combatTarget.valid() && crewClears==clearsBefore+1 && !officerFighting);
                expect(crewWalks==walks+1 && crewStop==15.f && combatLogged("no recent shot"));
                medicPosition=Vector3{0,15.f,0,0};
                service.work(unit,Action::RequestGround,player);
                expect(crewWalks==walks+1 && !unit.approachTarget.valid());
                // Recovery: a new shot authorizes again, without another draw.
                suspectFiring=true;run(unit,15500,15500);
                expect(backupCombat==fights+2 && sidearmSelections==picks+1);
            }
            {
                // The officer only stands there: two follow-ups, a report, then a pause.
                auto unit=armedScene(true);fleetSamples.clear();combatTaskTakes=false;
                const auto fights=backupCombat,walks=crewWalks;
                run(unit,0,10500);
                expect(backupCombat==fights+3 && !unit.combatTarget.valid() && crewWalks==walks);
                expect(combatLogged("no officer shot seen") && combatLogged("officer did not engage"));
                run(unit,11000,11000);
                expect(backupCombat==fights+4 && unit.combatTarget==civilian);
            }
            {
                // A sidearm that never reads back must not leave the officer waiting to draw.
                auto unit=armedScene(false);officerOwnsSidearm=true;sidearmSelects=false;
                const auto fights=backupCombat,picks=sidearmSelections;
                run(unit,0,8000);
                expect(backupCombat==fights && !unit.combatTarget.valid() && sidearmSelections==picks+7);
            }
            {
                // Test 7: a shot from behind a corner is heard, and losing sight never takes the order back.
                auto unit=armedScene(true);
                const auto fights=backupCombat,clearsBefore=crewClears,pauses=heldScene;
                hasSight=false;run(unit,0,0);
                expect(unit.combatTarget==civilian && backupCombat==fights+1);
                hasSight=true;run(unit,500,500);hasSight=false;run(unit,1000,1500);
                suspectFiring=false;run(unit,2000,16000);
                expect(unit.combatTarget==civilian && officerFighting && crewClears==clearsBefore && heldScene==pauses && backupCombat==fights+1);
                run(unit,16500,16500); // quiet for 15 s
                expect(!unit.combatTarget.valid() && !officerFighting && crewClears==clearsBefore+1);
            }
            {
                // The gun goes away and comes back without firing: nobody may shoot them for the old shot.
                auto unit=armedScene(true);const auto fights=backupCombat;
                hasSight=false;run(unit,0,500);suspectFiring=false;suspectArmed=false;run(unit,1000,1000);
                expect(!unit.combatTarget.valid());
                suspectArmed=true;hasSight=true;run(unit,1500,2500);
                expect(backupCombat==fights+1 && !unit.combatTarget.valid());
            }
            // Under order, hands up, restrained, down, disarmed, lost and out of range each stop
            // the fight on the next tick, even while the shooting flag lingers.
            for(int ending=0;ending<7;++ending){
                auto unit=armedScene(true);
                const auto fights=backupCombat,clearsBefore=crewClears;
                run(unit,0,0);
                expect(backupCombat==fights+1 && unit.combatTarget==civilian);
                switch(ending){
                    case 0:suspect=civilian;stage=Custody::Stopped;break;
                    case 1:busyTask=97;break;
                    case 2:cuffs=true;break;
                    case 3:ragdollActive=true;break;
                    case 4:suspectArmed=false;break;
                    case 5:incidentPeds={};break;
                    default:followerPosition={0,70.f,0,0};break;
                }
                run(unit,500,1000);
                expect(backupCombat==fights+1 && !unit.combatTarget.valid() && crewClears==clearsBefore+1);
                busyTask=-1;ragdollActive=false;
            }
            {
                // The shooter comes before an unrelated runner. Only a hidden one gives way to another shooter.
                auto unit=armedScene(true);
                incidentPeds[0]=crashPassenger;incidentPeds[1]=civilian;nativeFlight=true;
                const auto fights=backupCombat,walks=crewWalks;
                run(unit,0,0);
                expect(backupCombat==fights+1 && combatSubject==civilian.a && crewWalks==walks);
                secondShooter=crashPassenger.a;run(unit,500,2000);
                expect(backupCombat==fights+1 && unit.combatTarget==civilian);
                occludedShopPed=civilian;run(unit,2500,2500);
                expect(backupCombat==fights+2 && combatSubject==crashPassenger.a && unit.combatTarget==crashPassenger);
                occludedShopPed=occludedBefore;nativeFlight=false;
            }
            {
                // A vehicle pursuit ends the fight before the officer boards.
                auto unit=armedScene(true);
                const auto fights=backupCombat,clearsBefore=crewClears,boards=boardOrders;
                run(unit,0,0);
                buffaloLocator.start(civilian,fleeingVehicle,0);driverSeated=true;
                run(unit,500,500);
                expect(backupCombat==fights+1 && !unit.combatTarget.valid() && crewClears==clearsBefore+1 && boardOrders==boards+1);
            }
            {
                // Finding 8: any shot by a backup officer is logged with its order, whoever fired first. It changes nothing.
                Responders watched;incidentPeds[0]=civilian;suspectFiring=true;
                watched.logShots(player,true,shift,t);expect(watched.subjectShot==t); // before any backup was called
                watched.subjectShot=0;watched.units[0]=fresh(Responders::Phase::EnRoute,civilian);
                auto& unit=watched.units[0];unit.pursuitCar=fleeingVehicle;incidentPeds[0]=civilian;
                const auto fights=backupCombat,crewStops=crewClears;
                fleetSamples.clear();suspectFiring=officerFiring=hostile=officerFighting=false;
                watched.logShots(player,true,shift,t);expect(!combatLogged("officer shot"));
                officerFiring=true;watched.logShots(player,false,shift,t);expect(!combatLogged("officer shot"));
                watched.logShots(player,true,shift,t);
                expect(combatLogged("officer shot / order chase / phase 0") && combatLogged("target unknown") &&
                       combatLogged("subject shot -1 ms ago"));
                fleetSamples.clear();watched.logShots(player,true,shift,t+1000);expect(fleetSamples.empty());
                officerFiring=false;suspectFiring=true;watched.logShots(player,true,shift,t+2000);
                unit.phase=Responders::Phase::Working;unit.fight.tasked=officerFiring=officerFighting=true;suspectFiring=false;
                watched.logShots(player,true,shift,t+2400);
                expect(combatLogged("officer shot / order combat / phase 2") && combatLogged("target subject") &&
                       combatLogged("subject shot 400 ms ago"));
                expect(backupCombat==fights && crewClears==crewStops);
                officerFiring=officerFighting=false;
            }
            {
                // R10: shots shorter than the 500 ms cadence, and a surrender between two ticks.
                Responders r10Fast;auto& r10Unit=r10Fast.units[0];
                desired.duty=true;
                auto r10Arm=[&]{r10Unit=armedScene(true);r10Fast.nextTick=t+500;r10Fast.nextWatch=0;};
                auto r10Watch=[&](ULONGLONG after,bool onDuty=true){r10Fast.watchFire(player,onDuty,shift,t+after);};
                r10Arm();suspectFiring=false;
                auto r10Fights=backupCombat,r10Clears=crewClears;
                r10Watch(50);expect(backupCombat==r10Fights && !r10Unit.combatTarget.valid());
                // One frame only, before the next 50 ms sample is due.
                suspectFiring=true;r10Watch(66);suspectFiring=false;
                expect(backupCombat==r10Fights+1 && r10Unit.combatTarget==civilian);
                for(ULONGLONG frame=82;frame<300;frame+=16)r10Watch(frame);
                expect(backupCombat==r10Fights+1 && crewClears==r10Clears); // No task spam.
                // Surrender while the shooting flag lingers. A brief gap in the pose must not restart the fight.
                suspectFiring=true;busyTask=97;r10Watch(310);
                expect(!r10Unit.combatTarget.valid() && !officerFighting && crewClears==r10Clears+1);
                busyTask=-1;r10Watch(360);
                expect(!r10Unit.combatTarget.valid() && backupCombat==r10Fights+1);
                // Nor does the shot they fired before giving up, however recent. A new one does.
                suspectFiring=false;r10Fast.nextTick=t+5000;r10Watch(950);
                expect(!r10Unit.combatTarget.valid() && backupCombat==r10Fights+1);
                suspectFiring=true;r10Watch(1010);expect(r10Unit.combatTarget==civilian && backupCombat==r10Fights+2);
                // Flickering sight changes nothing about a running fight.
                r10Arm();r10Fights=backupCombat;r10Clears=crewClears;const auto r10Pauses=heldScene;
                r10Watch(10);suspectFiring=false;
                hasSight=false;r10Watch(60);
                hasSight=true;r10Watch(120);hasSight=false;r10Watch(180);
                expect(officerFighting && backupCombat==r10Fights+1 && crewClears==r10Clears && heldScene==r10Pauses);
                // Off duty, stale shift, expired, seated, leaving and a due 500 ms tick are all left alone.
                for(int skip=0;skip<6;++skip){
                    r10Arm();r10Fights=backupCombat;
                    if(skip==1)r10Unit.shiftId=shift+1;
                    if(skip==2)r10Unit.expires=t+10;
                    if(skip==3)aboard=true;
                    if(skip==4)r10Unit.phase=Responders::Phase::Boarding;
                    r10Watch(skip==5?500ull:50ull,skip!=0);
                    expect(backupCombat==r10Fights && !r10Unit.combatTarget.valid());
                }
                // A missing native ends the fast watch only.
                r10Arm();r10Watch(5);
                const auto r10Exists=vh::runtime.exists;
                vh::runtime.exists=[](uint64_t id)->BOOL{return id!=0xD2DC5E5303200848ull;};
                r10Watch(60);vh::runtime.exists=r10Exists;
                expect(r10Fast.watchMissing && r10Unit.car.valid());
                puts("Ground backup caught a one-frame shot between ticks and held fire on surrender.");
            }
            {
                // In combat by the game's flag, but never firing: one fresh order, then no more.
                auto unit=armedScene(true);fleetSamples.clear();
                auto r10Fights=backupCombat,r10Clears=crewClears;
                run(unit,0,4500);expect(backupCombat==r10Fights+1);
                run(unit,5000,12000);
                expect(backupCombat==r10Fights+2 && crewClears==r10Clears+1 && unit.combatTarget==civilian);
                expect(combatLogged("no officer shot seen") && combatLogged("one fresh order"));
                // The shooter has gone quiet: no second order.
                unit=armedScene(true);r10Fights=backupCombat;
                run(unit,0,0);suspectFiring=false;run(unit,500,5500);
                expect(backupCombat==r10Fights+1 && unit.fight.silent && !unit.fight.retried);
            }
            nativeFlight=flightBefore;ragdollActive=ragdollBefore;
            puts("Ground backup fired only at a confirmed shooter, drew first, kept after them out of sight and stopped on surrender.");
        }
        {
            // A dead officer did not clear the scene. Off duty drops every assignment.
            Responders crews;
            desired.duty=true;
            crews.units[0]=fresh(Responders::Phase::Working,civilian);down=unitDriver;
            crews.update(player,true,shift);
            expect(!crews.units[0].car.valid() && sceneNotices.back()==L"Patrol backup officer down. Request another unit.");
            down={};
            crews.units[0]=fresh(Responders::Phase::Working,civilian);
            crews.units[0].approachTarget=crews.units[0].combatTarget=civilian;
            crews.update(player,false,shift);
            const auto& cleared=crews.units[0];
            expect(!cleared.car.valid() && !cleared.crew.valid() && !cleared.focus.valid() &&
                   !cleared.approachTarget.valid() && !cleared.combatTarget.valid());
        }
        {
            // R10: a dismissed officer walks back to their own car and drives off instead of vanishing.
            Responders r10Crews;auto& r10Away=r10Crews.units[0];
            using R10Phase=Responders::Phase;
            const auto r10Retained=retainedDriver;
            desired.duty=true;
            auto r10Place=[&](R10Phase phase){
                r10Away=fresh(phase,civilian);incidentPeds[0]=civilian;
                padPosition={};seatThief={};unitCarSpeed=0;playerAboard=refuseSeat=false;
            };
            auto r10Dismiss=[&]{return r10Crews.request(Action::DismissResponders,player,shift,appearanceReady);};
            auto r10Tick=[&](ULONGLONG when){r10Crews.tick(r10Away,backupSpec,player,when);};
            auto r10Expire=[&]{
                r10Away.expires=GetTickCount64();r10Crews.nextTick=0;r10Crews.update(player,true,shift);
            };
            auto r10Removed=crewRemovals,r10Deleted=carRemovals,r10Released=carReleases;
            auto r10Same=[&]{return crewRemovals==r10Removed && carRemovals==r10Deleted;};
            {
                // Normal, from the middle of a fight.
                r10Place(R10Phase::Working);suspectArmed=suspectFiring=officerArmed=true;
                r10Tick(t);expect(r10Away.combatTarget==civilian && officerFighting);
                fleetSamples.clear();retainedDriver=0;refuseSeat=true;medicPosition=Vector3{9.f,0,0,0};
                const auto r10Boards=boardOrders,r10Clears=crewClears,r10Fights=backupCombat;
                const auto r10Routes=unitRouteCount;
                expect(r10Dismiss()==L"Responding units stood down.");
                expect(!r10Away.combatTarget.valid() && !officerFighting && crewClears==r10Clears+1);
                expect(r10Away.phase==R10Phase::Boarding && boardOrders==r10Boards+1 && r10Same());
                // Repeated dismissal changes nothing.
                const auto r10Limit=r10Away.expires,r10Since=r10Away.boardSince;
                expect(r10Dismiss()==L"Patrol backup is already leaving.");
                expect(r10Away.expires==r10Limit && r10Away.boardSince==r10Since && boardOrders==r10Boards+1 && crewClears==r10Clears+1);
                // The suspect is still firing. A dismissed officer never re-engages.
                r10Crews.nextTick=r10Since+1000;r10Crews.watchFire(player,true,shift,r10Since+50);
                r10Tick(r10Since+500);
                expect(!r10Away.combatTarget.valid() && backupCombat==r10Fights);
                refuseSeat=false;medicPosition=Vector3{};
                r10Tick(r10Since+10500);expect(aboard && boardOrders==r10Boards+2);
                r10Tick(r10Since+11000);
                expect(r10Away.phase==R10Phase::Departing && unitRouteCount==r10Routes+1 && r10Away.expires<=r10Since+120000);
                // Blocked at first: a bounded retry, never a deletion in front of the player.
                r10Tick(r10Away.nextDrive+1);
                expect(r10Away.exitOrders==2 && r10Away.car.valid() && r10Same());
                padPosition.y+=20.f;r10Tick(r10Away.nextDrive-1);
                expect(!r10Away.car.valid() && retainedDriver==unitDriver.a && carReleases==++r10Released && r10Same());
                expect(std::any_of(fleetSamples.begin(),fleetSamples.end(),[](const std::string& s){return s=="Backup / crew seated / driving to road";}));
                expect(std::none_of(fleetSamples.begin(),fleetSamples.end(),[](const std::string& s){return s.find("EMS")==0;}));
            }
            {
                // Dismissed while driving: the new route replaces the old one without a task clear or a halt.
                r10Place(R10Phase::EnRoute);unitCarSpeed=15.f;
                const auto r10Clears=crewClears,r10Boards=boardOrders,r10Halts=unitHalts;
                const auto r10Routes=unitRouteCount;
                r10Dismiss();
                expect(r10Away.phase==R10Phase::Departing && unitRouteCount==r10Routes+1 && crewClears==r10Clears &&
                       boardOrders==r10Boards && unitHalts==r10Halts && r10Same());
                // Out of time but moving: released, not deleted.
                r10Expire();expect(!r10Away.car.valid() && carReleases==++r10Released && r10Same());
                // Out of time and stuck: removed once, with a ground report.
                r10Place(R10Phase::EnRoute);r10Dismiss();r10Expire();
                expect(!r10Away.car.valid() && crewRemovals==++r10Removed && carRemovals==++r10Deleted);
                expect(sceneNotices.back()==L"Patrol backup could not drive away. Unit stood down.");
            }
            {
                // Never got the door open: seated beside the car after 30 s, as the medics are.
                r10Place(R10Phase::Working);refuseSeat=true;r10Dismiss();refuseSeat=false;
                const auto r10Boards=boardOrders;
                r10Tick(r10Away.boardSince+30000);expect(aboard && boardOrders==r10Boards);
                // Someone else took the car: no order to pull them out, and their car is not deleted.
                r10Place(R10Phase::Working);seatThief=crashPassenger;r10Dismiss();
                r10Tick(r10Away.boardSince+31000);
                expect(boardOrders==r10Boards && !aboard && r10Away.phase==R10Phase::Boarding && r10Same());
                r10Expire();
                expect(!r10Away.car.valid() && crewRemovals==++r10Removed && carRemovals==r10Deleted && carReleases==++r10Released);
            }
            {
                // The player rides along: stop, wait for them to get out, then leave.
                r10Place(R10Phase::EnRoute);playerAboard=true;unitCarSpeed=10.f;
                const auto r10Halts=unitHalts;const auto r10Routes=unitRouteCount;
                r10Dismiss();expect(unitHalts==r10Halts+1 && unitRouteCount==r10Routes);
                unitCarSpeed=0;r10Tick(r10Away.boardSince+5000);
                expect(unitRouteCount==r10Routes && r10Away.phase==R10Phase::Boarding);
                playerAboard=false;r10Tick(r10Away.boardSince+5500);
                expect(unitRouteCount==r10Routes+1 && r10Away.phase==R10Phase::Departing && r10Same());
                // Off duty on the way out.
                r10Crews.update(player,false,shift);
                expect(!r10Away.car.valid() && crewRemovals==++r10Removed && carRemovals==++r10Deleted);
            }
            {
                // Out of time while moving with the player inside: halt, then stand down once stopped.
                r10Place(R10Phase::EnRoute);unitCarSpeed=10.f;r10Dismiss();
                expect(r10Away.phase==R10Phase::Departing);
                playerAboard=true;retainedDriver=0;
                const auto r10Halts=unitHalts,r10Wanders=wanderOrders;const auto r10Routes=unitRouteCount;
                for(int pass=0;pass<2;++pass){
                    r10Expire(); // The second pass is inside the brake interval: no new halt, no extension.
                    expect(r10Away.car.valid() && r10Away.expires<=GetTickCount64() && unitHalts==r10Halts+1);
                    expect(aboard && carReleases==r10Released && r10Same());
                }
                unitCarSpeed=0;r10Expire();
                expect(!r10Away.car.valid() && crewRemovals==++r10Removed && carRemovals==r10Deleted && carReleases==++r10Released);
                expect(wanderOrders==r10Wanders && unitRouteCount==r10Routes && !retainedDriver);
            }
            // Dead, expired or from another shift: immediate cleanup as before.
            for(int stale=0;stale<3;++stale){
                r10Place(R10Phase::Working);
                if(stale==0)down=unitDriver;
                if(stale==1)r10Away.expires=1;
                if(stale==2)r10Away.shiftId=shift+1;
                r10Dismiss();down={};
                expect(!r10Away.car.valid() && crewRemovals==++r10Removed && carRemovals==++r10Deleted);
            }
            {
                // Dismissed medics keep the immediate stand-down.
                auto& r10Medics=r10Crews.units[2];
                r10Medics=fresh(R10Phase::Working,{});r10Medics.kind=2;r10Medics.partner=partner;
                const auto r10Boards=boardOrders;
                expect(r10Dismiss()==L"Responding units stood down." && !r10Medics.car.valid() && boardOrders==r10Boards);
            }
            seatThief={};unitCarSpeed=0;playerAboard=refuseSeat=false;retainedDriver=r10Retained;
            suspectFiring=suspectArmed=officerArmed=officerFighting=false;
            puts("Dismissed ground backup returned to its own car and left, blocked departures stayed bounded, nobody was pulled out.");
        }
        incidentPeds=savedPeds;suspect=savedSuspect;trafficStop.driver=savedDriver;stage=savedStage;
        buffaloLocator=savedStolen;trafficLocator=savedTraffic;
        followerPosition=savedFollower;officerPosition=savedOfficer;padPosition=savedPad;
        sceneNotices=savedNotices;medicPosition=savedMedic;
        cuffs=savedCuffs;hasSight=savedSight;aboard=savedAboard;hostile=savedHostile;driverSeated=savedSeated;
        desired.duty=savedDuty;trafficStop.pursuit=savedPursuit;missingExitRoad=savedMissing;
        busyTask=savedTask;partnerSeat=savedPartnerSeat;down=savedDown;
        puts("Ground backup kept its assignment, left a blocked car, got out after a cancelled pursuit, walked detours and stopped fighting a frozen suspect.");
    }
    vh::runtime.exists=[](uint64_t id)->BOOL{return id!=Responders::chase;};
    expect(service.request(Action::RequestAir,player,shift,appearanceReady).find(L"unavailable")!=std::wstring::npos);
    expect(!service.units[1].car.valid());
    vh::runtime=previous;path=oldPath;
    puts("Police backup, helicopter, EMS and fire dispatch, arrival, treatment, extinguishing and cleanup passed.");
}
