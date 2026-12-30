// 0.8.0 K9 operations (patrol/k9-ops.inc): ride boarding/exit and hunts, through a local native mock.
// Deterministic: explicit times, the harness call() restored at the end. Simulated only, not live behaviour.
{
    static const Ped koMe{961,1},koDog{962,1},koSus{963,1},koOther{965,1};
    static const Vehicle koCar{964,1},koNext{966,1}; // koNext: a second car, only ever driven by the officer
    static bool koInNext=false,koExitSticks=false,koDetachSticks=false; // the exit task / the detach has no effect
    static Ped koOcc[4]{};                       // seats -1..2 of koCar
    static Vector3 koMePos{},koDogPos{},koSusPos{},koCarPos{};
    static float koCarSpeed=0.f,koSusSpeed=0.f;
    static uint64_t koCarModel=0x77ull;
    static int koSusHp=200;
    static bool koAttached=false,koSeatOnTask=true,koCuffed=false,koArrested=false,koSusInCar=false;
    static int koAttaches=0,koDetaches=0,koPlaces=0,koWarps=0,koEnters=0,koWarpOuts=0,koDogMoves=0,
        koSusWrites=0,koSusHolds=0,koBites=0,koFalls=0,koSits=0,koDamage=0,koBarks=0,koDogClears=0,koDrops=0;
    static bool koEntering=false,koDogGone=false; // still climbing in: the vehicle flags are set, no seat is held
    static bool koSusMission=false,koSusDown=false; // the suspect is a mission entity / in a ragdoll
    static bool koClipsSlow=false;                  // clip dictionaries never finish streaming
    static bool koDogMission=false;                 // the adopted dog is this script's mission entity
    static int koReleases=0,koDeletes=0,koEvents=0; // mission releases / deletes / ambient event writes, dog only
    static float koSusYaw=0.f,koDogYaw=0.f;         // headings in radians, zero north, positive west
    static int koYawWrites=0,koFlees=0,koOtherFlees=0,koRoutes=0; // dog heading writes / flee orders / shop exit routes
    static unsigned koFallClip=0;                   // the last fall clip played on the suspect
    static Vector3 koAim{};                         // the last straight pursuit's offset from its target
    static int koCalls=0;                           // every native call
    static bool koCarGone=false,koDogDead=false;    // the dog's car despawned / the dog died where it sits
    const auto koOriginal=vh::runtime.call;
    vh::runtime.call=[]()->uint64_t*{
        ++koCalls;
        std::fill(std::begin(ret),std::end(ret),0);
        auto ent=[](size_t i){Entity e;if(args.size()>i+1){e.a=args[i];e.b=args[i+1];}return e;};
        auto giveF=[](float f){std::memcpy(ret,&f,sizeof f);};
        auto giveV=[](Vector3 p){std::memcpy(ret,&p,sizeof p);};
        auto giveE=[](Entity e){std::memcpy(ret,&e,sizeof e);};
        auto known=[](Entity e){return e==koMe || (e==koDog && !koDogGone) || e==koSus || (e==koCar && !koCarGone) || e==koNext || e==koOther;};
        auto inSeat=[](Entity e){for(const Ped& p:koOcc)if(p==e)return true;return koInNext && e==koMe;};
        const Entity e0=ent(0),e1=ent(2);
        switch(current){
            case 0x6471F11FF69D8A77ull:giveE(koMe);break;                                   // PLAYER_PED_ID
            case 0xD1F0E9882BD42914ull:ret[0]=known(e0);break;                              // DOES_ENTITY_EXIST
            case 0xD225B15A307E896Eull:ret[0]=known(e0) && e0!=koCar;break;                 // IS_ENTITY_A_PED
            case 0x18AFB44582A4E077ull:case 0x7736AFC7CCE82124ull:ret[0]=(e0==koSus && koSusHp<=0) || (e0==koDog && koDogDead);break;
            case 0x73934974EDACB3CBull:ret[0]=e0==koMe;break;                               // IS_PED_A_PLAYER
            case 0x566D8862467FF9E2ull:ret[0]=e0!=koDog && e0!=koCar;break;                 // IS_PED_HUMAN
            case 0x158C3F087DC97878ull:{const int v=e0==koSus?koSusHp:200;std::memcpy(ret,&v,sizeof v);break;}
            case 0x6DEF2C9A2589560Cull:ret[0]=e0==koCar?koCarModel:e0==koDog?0x9358E3A84ADD3C63ull:0x1234ull;break;
            case 0xE2DA35F466854298ull:ret[0]=inSeat(e0) || (e0==koSus && koSusInCar) || (e0==koDog && koEntering);break;
            case 0xE5D157829F6B52FEull:if(koInNext && e0==koMe)giveE(koNext);else if(inSeat(e0) || (e0==koDog && koEntering))giveE(koCar);break; // vehicle in use
            case RecoveryUnit::isVehicle:ret[0]=e0==koCar;break;
            case 0x4C80A64DFE011982ull:ret[0]=!inSeat(e0);break;                            // on foot
            case 0xEA19D1F9563AA0E3ull:ret[0]=3;break;                                      // passenger capacity
            case 0x8F49AC9944BF22DDull:{const int s=static_cast<int>(args.at(2));if(e0==koCar && s>=-1 && s<=2)giveE(koOcc[s+1]);
                else if(e0==koNext && s==-1 && koInNext)giveE(koMe);break;}
            case 0x355B131B1FAD3E4Eull:{const int s=static_cast<int>(args.at(2));ret[0]=e0==koCar && s>=-1 && s<=2 && !koOcc[s+1].valid();break;}
            case 0x5ACC207E04945AEFull:giveF(e0==koCar?koCarSpeed:e0==koSus?koSusSpeed:0.f);break;
            case 0x6C660BB25792A0F9ull:giveV(e0==koMe?koMePos:e0==koDog?koDogPos:e0==koSus?koSusPos:koCarPos);break;
            case 0x4F1ED7B7E7660CD7ull:giveV(koCarPos);break;
            case 0x54F86920946442C7ull:expect(e0==koDog && e1==koCar);koAttached=true;++koAttaches;break;
            case 0x6B68FAC1EAB5C3ADull:ret[0]=e0==koDog && e1==koCar && koAttached;break;
            case 0x4071352C9B321629ull:expect(e0==koDog);if(!koDetachSticks)koAttached=false;++koDetaches;break;
            case 0x53E25C7ADC65CCAEull:expect(e0==koDog);++koPlaces;break;
            case 0xE9500D321E10C3EDull:                                                      // CLEAR_PED_TASKS
                if(e0==koSus)++koSusWrites;else if(e0==koDog){++koDogClears;koEntering=false;}
                break;
            case 0xEE3A097B6582F6EBull:{expect(e0==koDog && e1==koCar);++koWarps;
                const int s=static_cast<int>(args.at(4));if(koSeatOnTask)koOcc[s+1]=koDog;break;}
            case 0xB92F63573DF1AF55ull:{expect(e0==koDog && e1==koCar);++koEnters;
                const int s=static_cast<int>(args.at(5));if(koSeatOnTask)koOcc[s+1]=koDog;else koEntering=true;break;}
            case 0x44C88ED01F49E127ull:expect(e0==koDog);++koWarpOuts;if(!koExitSticks)for(Ped& p:koOcc)if(p==koDog)p={};break;
            case 0x14F2E77D95F8EDBAull:case 0x1FBF2ED19E1C9F48ull:if(e0==koSus)++koSusWrites;else ++koDogMoves;
                if(current==0x1FBF2ED19E1C9F48ull)std::memcpy(&koAim,&args.at(4),sizeof koAim);
                break;
            case 0x91D0AAF83DCF226Aull:giveF(e0==koSus?koSusYaw:e0==koDog?koDogYaw:0.f);break;  // GET_ENTITY_HEADING
            case 0xBA3B9AE430D463F9ull:expect(e0==koDog);std::memcpy(&koDogYaw,&args.at(2),sizeof koDogYaw);++koYawWrites;break;
            case 0x9202831602BAE8A5ull:if(e0==koSus){++koSusWrites;++koFlees;}else ++koOtherFlees;break; // TASK_FLEE_PED
            case 0x8705C177A43BB734ull:if(e0==koSus)++koSusWrites;++koRoutes;break;         // the shop runner's way out
            case 0x126CE6A66E641EC1ull:if(e0==koSus){++koSusWrites;++koSusHolds;}break;  // TASK_STAND_STILL
            case 0x436EF97A8B1AA64Cull:ret[0]=e0==koSus && koCuffed;break;
            case 0xBA0129776F5F60C5ull:ret[0]=e0==koSus && koArrested;break;
            case 0xD2DC5E5303200848ull:ret[0]=1;break;                                      // clear line of sight
            case 0x29C0E72B968EA831ull:expect(e0==koSus && ent(4)==koDog);++koDamage;koSusHp=0;break; // (ped,int,int,source,...)
            case 0xC94D0C0D7C403E07ull:++koBarks;break;
            case 0xB24B442EEC7E6F09ull:ret[0]=(e0==koSus && koSusMission) || (e0==koDog && koDogMission);break; // mission entity
            case Escort::ragdoll:ret[0]=e0==koSus && koSusDown;break;
            case custodyTaskStatus:ret[0]=7;break;                                          // no such task running
            default:
                if(current==CustodyClips::ready)ret[0]=!koClipsSlow;
                else if(current==CustodyClips::valid || current==CustodyClips::playing)ret[0]=1;
                else if(current==CustodyClips::drop)++koDrops;
                else if(current==TrafficStop::owned)ret[0]=e0==koDog && koDogMission;
                else if(current==TrafficStop::releaseTraffic){if(*reinterpret_cast<const Entity*>(args.at(0))==koDog)++koReleases;}
                else if(current==K9Unit::removePed){expect(*reinterpret_cast<const Entity*>(args.at(0))==koDog);++koDeletes;koDogGone=true;}
                else if(current==patrol::blockAmbientEvents){if(e0==koDog)++koEvents;}
                else if(current==CustodyClips::play){
                    const auto* clip=reinterpret_cast<const CustodyClips::Params*>(args.at(2));
                    if(e0==koSus){++koSusWrites;++koFalls;koFallClip=clip->clip;expect(clip->dict==K9Hunt::fallDict && clip->duration==1850);}
                    else if(clip->dict==K9Hunt::biteDict){++koBites;expect(e0==koDog && clip->duration==1050);}
                    else ++koSits;
                }
                break;
        }
        return ret;
    };
    koMePos={1,0,0};koDogPos={0,0,0};koCarPos={2,0,0};koOcc[0]=koMe;

    // Ride: a free front seat takes Dutch's cushion attachment, confirmed by the attachment readback.
    {
        K9Ride koRide;
        expect(koRide.step(koMe,koDog,1000,true));
        expect(koAttaches==1 && koRide.attached && koRide.reserved(koCar,0) && !koRide.reserved(koCar,1) && !koRide.aboard());
        expect(koRide.step(koMe,koDog,1100,true) && koRide.aboard() && koRide.status==L"K9 on board | Front placement");
        // Exit waits for a stopped car, then detaches and sets the dog beside its door.
        koCarSpeed=6.f;
        expect(koRide.command(Action::K9Exit,koMe,koDog,1200)==L"K9 exiting.");
        expect(koRide.step(koMe,koDog,1300,true) && koDetaches==0 && koRide.status==L"Stop the car before exiting");
        koCarSpeed=0.f;
        expect(koRide.step(koMe,koDog,2400,true) && koDetaches==1 && koPlaces==1 && !koAttached);
        expect(!koRide.step(koMe,koDog,2500,true) && !koRide.aboard() && !koRide.reserved(koCar,0));
        // An explicit Exit holds: no automatic reboarding while the officer stays in this car.
        expect(!koRide.step(koMe,koDog,6000,true) && koAttaches==1);
        // Leaving and re-entering re-arms the automatic ride; leaving again unloads the dog.
        koOcc[0]={};
        expect(!koRide.step(koMe,koDog,6100,true));
        koOcc[0]=koMe;
        expect(koRide.step(koMe,koDog,6200,true) && koAttaches==2);
        expect(koRide.step(koMe,koDog,6300,true) && koRide.aboard());
        koOcc[0]={};
        expect(koRide.step(koMe,koDog,6400,true) && koDetaches==2);
        expect(!koRide.step(koMe,koDog,6500,true) && !koRide.aboard());
        koOcc[0]=koMe;
        koRide.clear(koDog);
    }
    // Never displace anyone and never board a bike: no seat writes at all.
    {
        K9Ride koFull;
        koOcc[1]=koOcc[2]=koOcc[3]=koOther;
        const int koW=koWarps,koE=koEnters,koA=koAttaches;
        expect(!koFull.step(koMe,koDog,7000,true) && koFull.status==L"No free passenger seat");
        expect(koWarps==koW && koEnters==koE && koAttaches==koA);
        koOcc[1]=koOcc[2]=koOcc[3]={};
        koCarModel=0x303FCE14BF767611ull;
        expect(!koFull.step(koMe,koDog,8500,true) && koFull.status==L"K9 cannot board a bike" && koAttaches==koA);
        koCarModel=0x77ull;
    }
    // Rear seats: a seat task that never seats the dog times out and clears; the next method is confirmed
    // only by the seat readback. Orders wait for Exit; the officer leaving unloads through the exit task.
    {
        K9Ride koRear;
        koOcc[1]=koOther;koSeatOnTask=false;
        const int koW=koWarps,koE=koEnters;
        expect(koRear.step(koMe,koDog,9000,true) && koWarps==koW+1 && koRear.reserved(koCar,2) && !koRear.attached);
        expect(!koRear.step(koMe,koDog,9950,true) && !koRear.reserved(koCar,2) && koRear.status==L"Entry not confirmed");
        koSeatOnTask=true;
        expect(koRear.step(koMe,koDog,10100,true) && koEnters==koE+1 && koRear.reserved(koCar,1));
        expect(koRear.step(koMe,koDog,10200,true) && koRear.aboard() && koOcc[2]==koDog);
        expect(koRear.command(Action::K9Track,koMe,koDog,10300)==L"Have the K9 exit first.");
        koOcc[0]={};
        expect(koRear.step(koMe,koDog,10400,true) && koWarpOuts==1);
        expect(!koRear.step(koMe,koDog,10500,true) && !koRear.aboard() && !koOcc[2].valid());
        koOcc[1]={};
    }
    // The AI partner's front seat stays free: with a partner on duty the dog rides in the back.
    {
        K9Ride koBack;koOcc[0]=koMe;aiPartner.self.crew={1299,1};
        expect(koBack.step(koMe,koDog,45000,true) && koBack.reserved(koCar,2) && !koBack.reserved(koCar,0));
        aiPartner.self={};koBack.clear(koDog);koOcc[0]=koOcc[1]=koOcc[2]=koOcc[3]={};
    }
    // The officer steps out while the dog is still boarding or walking over: it never stays behind in the car.
    {
        K9Ride koLeave;
        koOcc[0]=koMe;
        int koWas=koDetaches;
        expect(koLeave.step(koMe,koDog,50000,true) && koLeave.attached && !koLeave.aboard());
        koOcc[0]={};
        expect(koLeave.step(koMe,koDog,50100,true) && koLeave.aboard());
        expect(koLeave.step(koMe,koDog,50200,true) && koDetaches==koWas+1);
        expect(!koLeave.step(koMe,koDog,50300,true) && !koLeave.aboard() && koDetaches==koWas+1 && !koAttached);
        koOcc[0]=koMe;koDogPos={30,0,0};koWas=koAttaches;
        expect(koLeave.step(koMe,koDog,51000,true) && koLeave.phase==K9Ride::Phase::Approach);
        koOcc[0]={};
        expect(!koLeave.step(koMe,koDog,51100,true) && koLeave.phase==K9Ride::Phase::Idle);
        koDogPos={0,0,0};
        expect(!koLeave.step(koMe,koDog,53000,true) && koAttaches==koWas);
    }
    // A slow entry past its deadline is cancelled although the in-vehicle flag is already set. A seat confirmed
    // after that, or a seat change, is tracked and reserved again, and Exit still works.
    {
        K9Ride koLate;
        koOcc[0]=koMe;koOcc[1]=koOther;koSeatOnTask=false;
        expect(koLate.step(koMe,koDog,55000,true) && !koLate.step(koMe,koDog,55950,true));
        const int koE=koEnters;
        expect(koLate.step(koMe,koDog,56100,true) && koEnters==koE+1 && koEntering);
        const int koC=koDogClears;
        expect(!koLate.step(koMe,koDog,58700,true) && koLate.phase==K9Ride::Phase::Idle);
        expect(koDogClears==koC+1 && !koEntering);
        koOcc[2]=koDog;
        expect(koLate.step(koMe,koDog,58750,true) && koLate.aboard() && koLate.reserved(koCar,1) && !koLate.wantsOut);
        koOcc[2]={};koOcc[3]=koDog;
        expect(koLate.step(koMe,koDog,58800,true) && koLate.reserved(koCar,2) && !koLate.reserved(koCar,1) && !koLate.wantsOut);
        const int koO=koWarpOuts;
        expect(koLate.command(Action::K9Exit,koMe,koDog,58900)==L"K9 exiting.");
        expect(koLate.step(koMe,koDog,59000,true) && koWarpOuts==koO+1 && !koOcc[3].valid());
        expect(!koLate.step(koMe,koDog,59100,true) && !koLate.aboard());
        // Told to stay outside: a dog that still ends up seated is unloaded.
        koOcc[2]=koDog;
        expect(koLate.step(koMe,koDog,59200,true) && koLate.aboard() && koLate.wantsOut);
        expect(koLate.step(koMe,koDog,59300,true) && !koOcc[2].valid() && koOcc[1]==koOther);
        koSeatOnTask=true;koOcc[0]=koOcc[1]={};
    }
    // Someone sits down on the attached dog's natively free seat: they keep it and the dog moves to a rear seat.
    {
        K9Ride koShare;
        koOcc[0]=koMe;
        const int koD=koDetaches;
        expect(koShare.step(koMe,koDog,60000,true) && koShare.step(koMe,koDog,60100,true) && koShare.reserved(koCar,0));
        koOcc[1]=koOther;
        expect(koShare.step(koMe,koDog,60200,true) && koDetaches==koD+1 && koOcc[1]==koOther);
        expect(!koShare.step(koMe,koDog,60300,true));
        expect(koShare.step(koMe,koDog,60400,true) && koShare.reserved(koCar,2) && koOcc[1]==koOther);
        for(Ped& p:koOcc)p={};
    }
    {
        const auto koUnit=k9;const Ped koHandle=k9Handle;const auto koShown=k9Published;
        // A car carrying an attached K9 is not empty for a tow, although every seat reads free.
        expect(RecoveryUnit::emptyVehicle(koCar));
        k9=K9Unit{};k9.assign(koDog,koMe,1,true);
        k9.ride.phase=K9Ride::Phase::Aboard;k9.ride.unit=koCar;k9.ride.seat=0;k9.ride.attached=true;
        expect(!RecoveryUnit::emptyVehicle(koCar));
        // Off duty with an adopted dog in a native seat: it is let out of the parked car, then released.
        k9.ride.seat=2;k9.ride.attached=false;koOcc[3]=koDog;
        const int koO=koWarpOuts;
        k9.clear(L"Off duty");
        expect(koWarpOuts==koO+1 && !koOcc[3].valid() && !k9.dog.valid());
        // The dog despawns during a hunt: both strike dictionaries are dropped, nothing is written to its handle.
        k9.assign(koDog,koMe,1,false);
        koSusPos={20,0,0};koSusHp=200;
        expect(k9.hunt.start(Action::K9Tackle,koDog,koSus,61000));
        const int koC=koDogClears,koR=koDrops;
        koDogGone=true;
        k9.tick(koMe,true,1,61100);
        expect(!k9.dog.valid() && !k9.hunt.target.valid() && koDrops==koR+2 && koDogClears==koC);
        koDogGone=false;koSusPos={};
        k9=koUnit;k9Handle=koHandle;k9Published=koShown;
    }
    // The dog cannot leave its seat and the officer drives another car with auto ride on: three attempts, then
    // nothing until a new order. It stays reserved and reported aboard, and a late exit makes it commandable.
    {
        const auto koUnit=k9;const Ped koHandle=k9Handle;const auto koShown=k9Published;
        for(Ped& p:koOcc)p={};
        koOcc[0]=koMe;koOcc[1]=koOther;koExitSticks=true;
        k9=K9Unit{};k9.assign(koDog,koMe,1,true);
        k9.tick(koMe,true,1,90000);k9.tick(koMe,true,1,90100);
        expect(k9.ride.aboard() && !k9.ride.attached && koOcc[3]==koDog && k9.autoRide);
        const int koO=koWarpOuts;
        koOcc[0]={};
        k9.tick(koMe,true,1,90200);                       // on foot: the first attempt
        expect(koWarpOuts==koO+1);
        koInNext=true;
        for(ULONGLONG koTick=90400;koTick<=120000;koTick+=200)k9.tick(koMe,true,1,koTick);
        expect(koWarpOuts==koO+3 && k9.ride.aboard() && k9.ride.reserved(koCar,2) && k9Published.riding &&
               k9Published.text==L"Exit not confirmed | Select Exit to retry");
        // Back in the dog's car and off to the other one again: that is a new unload, with its own limit.
        koInNext=false;koOcc[0]=koMe;
        k9.tick(koMe,true,1,120200);
        expect(koWarpOuts==koO+3 && k9.ride.aboard());
        koOcc[0]={};koInNext=true;
        for(ULONGLONG koTick=120400;koTick<=150000;koTick+=200)k9.tick(koMe,true,1,koTick);
        expect(koWarpOuts==koO+6 && k9.ride.aboard());
        // Orders are refused while it is stuck; Exit gets its own three attempts.
        Request koOrder{Action::K9Stay,k9.serial,1};koOrder.fromK9=true;koOrder.k9Dog=koDog;
        expect(k9.command(koOrder,koMe,150100)==L"Have the K9 exit first.");
        koOrder.action=Action::K9Exit;
        expect(k9.command(koOrder,koMe,150200)==L"K9 exiting.");
        for(ULONGLONG koTick=150400;koTick<=180000;koTick+=200)k9.tick(koMe,true,1,koTick);
        expect(koWarpOuts==koO+9 && k9.ride.aboard());
        // It gets out after the last attempt was given up.
        koOcc[3]={};
        k9.tick(koMe,true,1,180200);
        expect(!k9.ride.aboard() && !k9.ride.reserved(koCar,2) && !k9Published.riding && koWarpOuts==koO+9);
        koOrder.action=Action::K9Stay;
        expect(k9.command(koOrder,koMe,180300)==L"K9 stays." && k9.mode==K9Unit::Mode::Stay);
        koInNext=koExitSticks=false;
        for(Ped& p:koOcc)p={};
        k9=koUnit;k9Handle=koHandle;k9Published=koShown;
    }
    // A detach that does not take is held to the same limit, and noticed when it takes effect late.
    {
        K9Ride koStuck;
        koOcc[0]=koMe;koDetachSticks=true;
        expect(koStuck.step(koMe,koDog,190000,true) && koStuck.step(koMe,koDog,190100,true) && koStuck.aboard() && koStuck.attached);
        const int koD=koDetaches,koP=koPlaces;
        expect(koStuck.command(Action::K9Exit,koMe,koDog,190200)==L"K9 exiting.");
        for(ULONGLONG koTick=190400;koTick<=210000;koTick+=200)expect(koStuck.step(koMe,koDog,koTick,true));
        expect(koDetaches==koD+3 && koPlaces==koP+3 && koStuck.aboard() && koStuck.reserved(koCar,0));
        expect(koStuck.status==L"Exit not confirmed | Select Exit to retry");
        koAttached=koDetachSticks=false;
        expect(!koStuck.step(koMe,koDog,210200,true) && !koStuck.aboard() && !koStuck.reserved(koCar,0));
        expect(koStuck.command(Action::K9Stay,koMe,koDog,210300).empty());
        koOcc[0]={};
    }
    // An order cancels the boarding between the attachment and its confirmation, and the detach does not take: the
    // dog stays tracked and its seat reserved, with the usual three attempts, also while the sit clips still stream.
    {
        const auto koUnit=k9;const Ped koHandle=k9Handle;const auto koShown=k9Published;
        ULONGLONG koClock=220000;
        for(const bool koSlow:{false,true})for(const Action koAct:{Action::K9Exit,Action::K9Stay,Action::K9Track,Action::K9Recall}){
            koClock+=40000;
            for(Ped& p:koOcc)p={};
            koOcc[0]=koMe;koAttached=false;koDetachSticks=true;koClipsSlow=koSlow;
            k9=K9Unit{};k9.assign(koDog,koMe,1,true);
            k9.tick(koMe,true,1,koClock);
            expect(k9.ride.phase==K9Ride::Phase::Boarding && k9.ride.attached && k9SeatReserved(koCar,0));
            const int koD=koDetaches,koC=koDogClears;
            if(koAct==Action::K9Recall)koOcc[0]={}; // recalled from outside the car
            Request koOrder{koAct,k9.serial,1,koSus};koOrder.fromK9=true;koOrder.k9Dog=koDog;
            const std::wstring koSaid=k9.command(koOrder,koMe,koClock+100);
            expect(koSaid==(koAct==Action::K9Exit || koAct==Action::K9Recall?L"K9 exiting.":L"Have the K9 exit first."));
            expect(koAttached && k9.ride.aboard() && k9SeatReserved(koCar,0) && koDetaches==koD+1);
            expect(koDogClears==koC && !k9.hunt.target.valid() && k9.mode==K9Unit::Mode::Follow);
            for(ULONGLONG koTick=koClock+200;koTick<=koClock+30000;koTick+=200){
                k9.tick(koMe,true,1,koTick);
                expect(k9SeatReserved(koCar,0));
            }
            expect(koDetaches==koD+3 && k9Published.riding && k9Published.text==L"Exit not confirmed | Select Exit to retry");
            // A new Exit starts over. The seat is released only once the dog is really off the car.
            koDetachSticks=false;koOrder.action=Action::K9Exit;
            expect(k9.command(koOrder,koMe,koClock+30100)==L"K9 exiting." && k9SeatReserved(koCar,0));
            k9.tick(koMe,true,1,koClock+30200);k9.tick(koMe,true,1,koClock+30400);
            expect(!koAttached && !k9.ride.aboard() && !k9SeatReserved(koCar,0) && koDetaches==koD+4);
        }
        koClipsSlow=false;
        // A detach that takes still cancels the boarding at once.
        koClock+=40000;koOcc[0]=koMe;
        k9=K9Unit{};k9.assign(koDog,koMe,1,true);
        k9.tick(koMe,true,1,koClock);
        Request koOrder{Action::K9Exit,k9.serial,1};koOrder.fromK9=true;koOrder.k9Dog=koDog;
        expect(koAttached && k9.command(koOrder,koMe,koClock+100)==L"K9 boarding cancelled.");
        expect(!koAttached && k9.ride.phase==K9Ride::Phase::Idle && !k9SeatReserved(koCar,0));
        // Dismissing an adopted dog at that moment never releases it while it is still fixed to the seat.
        koClock+=40000;koDetachSticks=true;
        k9=K9Unit{};k9.assign(koDog,koMe,1,true);
        k9.tick(koMe,true,1,koClock);
        koOrder.action=Action::K9Dismiss;koOrder.key=k9.serial;
        expect(koAttached && k9.command(koOrder,koMe,koClock+100)==L"Have the K9 exit first.");
        expect(k9.dog==koDog && k9SeatReserved(koCar,0));
        koDetachSticks=false;
        for(ULONGLONG koTick=koClock+200;koTick<=koClock+2000;koTick+=200)k9.tick(koMe,true,1,koTick);
        expect(!koAttached && k9.ride.phase==K9Ride::Phase::Idle && !k9SeatReserved(koCar,0));
        expect(k9.command(koOrder,koMe,koClock+2100)==L"K9 dismissed." && !k9.dog.valid());
        for(Ped& p:koOcc)p={};
        k9=koUnit;k9Handle=koHandle;k9Published=koShown;
    }
    // Enter, or Recall from the dog's own car, replaces an exit that has not finished.
    {
        const auto koUnit=k9;const Ped koHandle=k9Handle;const auto koShown=k9Published;
        ULONGLONG koClock=700000;
        for(const Action koAct:{Action::K9Recall,Action::K9Enter}){
            const std::wstring koKept=koAct==Action::K9Recall?L"K9 on board.":L"K9 already on board.";
            // Ordered out while driving, then told to stay in: the next stop does not eject the dog.
            koClock+=40000;
            for(Ped& p:koOcc)p={};
            koOcc[0]=koMe;koAttached=koDetachSticks=false;
            k9=K9Unit{};k9.assign(koDog,koMe,1,true);
            k9.tick(koMe,true,1,koClock);k9.tick(koMe,true,1,koClock+100);
            expect(k9.ride.aboard() && k9.ride.attached);
            const int koD=koDetaches,koA=koAttaches;
            koCarSpeed=6.f;
            Request koOrder{Action::K9Exit,k9.serial,1};koOrder.fromK9=true;koOrder.k9Dog=koDog;
            expect(k9.command(koOrder,koMe,koClock+200)==L"K9 exiting.");
            k9.tick(koMe,true,1,koClock+300);
            expect(k9.text==L"Stop the car before exiting");
            koOrder.action=koAct;
            expect(k9.command(koOrder,koMe,koClock+400)==koKept);
            koCarSpeed=0.f;
            for(ULONGLONG koTick=koClock+1400;koTick<=koClock+6000;koTick+=200){
                k9.tick(koMe,true,1,koTick);
                expect(k9.ride.aboard() && k9SeatReserved(koCar,0));
            }
            expect(koDetaches==koD && koAttaches==koA && koAttached);
            // A new Exit still works, and the dog stays outside afterwards.
            koOrder.action=Action::K9Exit;
            expect(k9.command(koOrder,koMe,koClock+6100)==L"K9 exiting.");
            k9.tick(koMe,true,1,koClock+6200);k9.tick(koMe,true,1,koClock+6400);k9.tick(koMe,true,1,koClock+9000);
            expect(koDetaches==koD+1 && koAttaches==koA && !k9.ride.aboard());

            // The same after a cancelled boarding whose detach did not take. Leaving the car is then a new unload
            // with its own three attempts.
            koClock+=40000;
            k9=K9Unit{};k9.assign(koDog,koMe,1,true);
            k9.tick(koMe,true,1,koClock);
            expect(k9.ride.phase==K9Ride::Phase::Boarding && koAttached);
            koDetachSticks=true;
            koOrder.key=k9.serial;
            expect(k9.command(koOrder,koMe,koClock+100)==L"K9 exiting." && k9.ride.aboard() && koDetaches==koD+2);
            koDetachSticks=false;
            koOrder.action=koAct;
            expect(k9.command(koOrder,koMe,koClock+200)==koKept);
            for(ULONGLONG koTick=koClock+300;koTick<=koClock+6000;koTick+=200)k9.tick(koMe,true,1,koTick);
            expect(koDetaches==koD+2 && koAttached && k9.ride.aboard() && k9SeatReserved(koCar,0));
            koOcc[0]={};koDetachSticks=true;
            for(ULONGLONG koTick=koClock+6200;koTick<=koClock+20000;koTick+=200)k9.tick(koMe,true,1,koTick);
            expect(koDetaches==koD+5 && k9.ride.aboard());

            // Already getting out through the seat task. Still seated at the deadline: it stays, with no second exit.
            // Outside: it boards again, without auto ride.
            for(const bool koSeated:{true,false}){
                koClock+=40000;
                for(Ped& p:koOcc)p={};
                koOcc[0]=koMe;koOcc[1]=koOther;koAttached=koDetachSticks=false;koExitSticks=true;
                K9Ride koTurn;
                expect(koTurn.step(koMe,koDog,koClock,true) && koTurn.step(koMe,koDog,koClock+100,true));
                expect(koTurn.phase==K9Ride::Phase::Aboard && !koTurn.attached && koOcc[3]==koDog);
                const int koO=koWarpOuts,koW=koWarps;
                expect(koTurn.command(Action::K9Exit,koMe,koDog,koClock+200)==L"K9 exiting.");
                expect(koTurn.step(koMe,koDog,koClock+300,false) && koTurn.phase==K9Ride::Phase::Exiting && koWarpOuts==koO+1);
                expect(koTurn.command(koAct,koMe,koDog,koClock+400)==L"K9 boarding.");
                if(koSeated){
                    for(ULONGLONG koTick=koClock+500;koTick<=koClock+8000;koTick+=200)
                        expect(koTurn.step(koMe,koDog,koTick,false) && koTurn.reserved(koCar,2));
                    expect(koTurn.phase==K9Ride::Phase::Aboard && koWarpOuts==koO+1 && koWarps==koW);
                }else{
                    koOcc[3]={};
                    expect(!koTurn.step(koMe,koDog,koClock+500,false) && koTurn.phase==K9Ride::Phase::Idle);
                    expect(koTurn.step(koMe,koDog,koClock+600,false) && koTurn.step(koMe,koDog,koClock+700,false));
                    expect(koTurn.phase==K9Ride::Phase::Aboard && koOcc[3]==koDog && koWarps==koW+1 && koWarpOuts==koO+1);
                }
            }
        }
        // The last order wins: Exit, Enter, then Exit again from outside the car. The dog does not board again.
        {
            koClock+=40000;
            for(Ped& p:koOcc)p={};
            koOcc[0]=koMe;koOcc[1]=koOther;
            K9Ride koLast;
            expect(koLast.step(koMe,koDog,koClock,true) && koLast.step(koMe,koDog,koClock+100,true) && koLast.aboard());
            expect(koLast.command(Action::K9Exit,koMe,koDog,koClock+200)==L"K9 exiting.");
            expect(koLast.step(koMe,koDog,koClock+300,false));
            koOcc[0]={};
            expect(koLast.step(koMe,koDog,koClock+400,false) && koLast.phase==K9Ride::Phase::Exiting);
            const int koW=koWarps;
            expect(koLast.command(Action::K9Enter,koMe,koDog,koClock+500)==L"K9 boarding.");
            expect(koLast.command(Action::K9Exit,koMe,koDog,koClock+600)==L"K9 exiting.");
            koOcc[3]={};
            expect(!koLast.step(koMe,koDog,koClock+700,false) && !koLast.step(koMe,koDog,koClock+4000,false));
            expect(koWarps==koW && koLast.phase==K9Ride::Phase::Idle);
            koExitSticks=false;
        }
        // The officer already drives another car: the dog still has to leave the old one, so that exit stays pending.
        {
            koClock+=40000;
            for(Ped& p:koOcc)p={};
            koOcc[0]=koMe;
            K9Ride koOld;
            expect(koOld.step(koMe,koDog,koClock,true) && koOld.step(koMe,koDog,koClock+100,true) && koOld.aboard());
            koOcc[0]={};koInNext=true;koCarSpeed=6.f;
            expect(koOld.step(koMe,koDog,koClock+200,true) && koOld.wantsOut);
            expect(koOld.command(Action::K9Enter,koMe,koDog,koClock+300)==L"K9 already on board." && koOld.wantsOut);
            koInNext=koAttached=false;koCarSpeed=0.f;
        }
        for(Ped& p:koOcc)p={};
        k9=koUnit;k9Handle=koHandle;k9Published=koShown;
    }
    // Duty, shift or officer ends while an adopted dog is fixed to the car and the detach does not take: it stays
    // tracked with its seat reserved, three attempts, and is released exactly once when it is really off the car.
    {
        const auto koUnit=k9;const Ped koHandle=k9Handle;const auto koShown=k9Published;
        const auto koExists=vh::runtime.exists;
        ULONGLONG koClock=1500000;
        const auto koBoard=[&](bool koAdopted,bool koConfirmed){
            koClock+=60000;
            for(Ped& p:koOcc)p={};
            koOcc[0]=koMe;koAttached=koDetachSticks=koDogGone=false;koDogMission=true;
            k9=K9Unit{};k9.assign(koDog,koMe,1,koAdopted);k9.retained=koAdopted;
            k9.tick(koMe,true,1,koClock);
            if(koConfirmed)k9.tick(koMe,true,1,koClock+100);
            expect(koAttached && k9.ride.attached && k9.ride.aboard()==koConfirmed && k9SeatReserved(koCar,0));
            koDetachSticks=true;
        };
        const auto koKept=[&]{return k9.dog==koDog && k9Handle==koDog && k9SeatReserved(koCar,0);};
        // 0 off duty, 1 a new shift, 2 off duty before the boarding was confirmed, 3 another player ped.
        for(const int koWhy:{0,1,2,3}){
            koBoard(true,koWhy!=2);
            const bool koDuty=koWhy==1 || koWhy==3;
            const unsigned koGen=koWhy==1?2u:1u,koSerial=k9.serial;
            const Ped koWho=koWhy==3?koOther:koMe;
            const int koD=koDetaches,koR=koReleases,koC=koDogClears,koV=koEvents;
            for(ULONGLONG koTick=koClock+200;koTick<=koClock+20000;koTick+=200){
                k9.tick(koWho,koDuty,koGen,koTick);
                expect(koKept() && k9.serial==koSerial);
            }
            expect(koDetaches==koD+3 && koReleases==koR && koDogClears==koC && koEvents==koV);
            koAttached=koDetachSticks=false; // it comes off after the last attempt was given up
            k9.tick(koWho,koDuty,koGen,koClock+20200);
            expect(!k9.dog.valid() && !k9Handle.valid() && !k9SeatReserved(koCar,0) && koDetaches==koD+3);
            expect(koReleases==koR+1 && koDogClears==koC+1 && koEvents==koV+1);
            k9.tick(koWho,koDuty,koGen,koClock+20400);
            expect(koReleases==koR+1);
        }
        // Back on duty: the old dog is never resumed. A new shift and a new Exit each get three more attempts.
        {
            koBoard(true,true);
            const int koD=koDetaches,koR=koReleases,koA=koAttaches;
            for(ULONGLONG koTick=koClock+200;koTick<=koClock+20000;koTick+=200)k9.tick(koMe,false,1,koTick);
            expect(koKept() && koDetaches==koD+3);
            for(ULONGLONG koTick=koClock+20200;koTick<=koClock+40000;koTick+=200)k9.tick(koMe,true,2,koTick);
            expect(koKept() && koDetaches==koD+6 && koReleases==koR);
            expect(k9Published.riding && k9Published.generation==2 && k9Published.text==L"Exit not confirmed | Select Exit to retry");
            Request koOrder{Action::K9Stay,k9.serial,2};koOrder.fromK9=true;koOrder.k9Dog=koDog;
            for(const Action koAct:{Action::K9Stay,Action::K9Enter,Action::K9Recall}){
                koOrder.action=koAct;
                expect(k9.command(koOrder,koMe,koClock+40050)==L"Have the K9 exit first.");
            }
            k9.tick(koMe,true,2,koClock+40100);
            expect(koKept() && koDetaches==koD+6);
            koDetachSticks=false;koOrder.action=Action::K9Exit;
            expect(k9.command(koOrder,koMe,koClock+40150)==L"K9 exiting." && koKept());
            k9.tick(koMe,true,2,koClock+40200);k9.tick(koMe,true,2,koClock+42000);
            expect(!k9.dog.valid() && !koAttached && koDetaches==koD+7 && koReleases==koR+1 && koAttaches==koA);
        }
        // The dog despawns while it waits: forgotten without a write to its handle.
        {
            koBoard(true,true);
            k9.tick(koMe,false,1,koClock+200);
            expect(koKept());
            const int koD=koDetaches,koR=koReleases,koC=koDogClears,koV=koEvents;
            koDogGone=true;
            k9.tick(koMe,false,1,koClock+2000);
            expect(!k9.dog.valid() && !k9SeatReserved(koCar,0) && koDetaches==koD && koReleases==koR && koDogClears==koC && koEvents==koV);
        }
        // No detach native: nothing to release with, so the dog stays tracked, also through unavailable().
        {
            koBoard(true,true);
            const int koD=koDetaches,koP=koPlaces,koR=koReleases;
            vh::runtime.exists=[](uint64_t id)->BOOL{return id!=0x4071352C9B321629ull;};
            bool koThrew=false;
            for(ULONGLONG koTick=koClock+200;koTick<=koClock+6000;koTick+=200){
                try{k9.tick(koMe,false,1,koTick);}catch(const vh::Missing&){koThrew=true;k9.unavailable();}
            }
            vh::runtime.exists=koExists;
            expect(!koThrew && koKept() && koDetaches==koD && koPlaces==koP && koReleases==koR);
        }
        // Another missing native ends the K9 on duty: the same rule, then one release once it is free.
        {
            koBoard(true,true);
            const int koR=koReleases;
            k9.unavailable();
            expect(koKept() && koReleases==koR);
            koAttached=koDetachSticks=false;
            k9.tick(koMe,true,1,koClock+2000);
            expect(!k9.dog.valid() && koReleases==koR+1);
        }
        // A dog FFR spawned is still deleted at once, attached or not.
        {
            koBoard(false,true);
            const int koX=koDeletes,koR=koReleases;
            k9.tick(koMe,false,1,koClock+200);
            expect(!k9.dog.valid() && koDeletes==koX+1 && koReleases==koR);
        }
        // R9: never detached from a moving car. The wait uses up no attempt, and the first stop lets it out.
        {
            koBoard(true,true);koDetachSticks=false;koCarSpeed=6.f;
            const int koD=koDetaches,koP=koPlaces,koR=koReleases;
            for(ULONGLONG koTick=koClock+200;koTick<=koClock+10000;koTick+=200){
                k9.tick(koMe,false,1,koTick);
                expect(koKept());
            }
            expect(koDetaches==koD && koReleases==koR && !k9.ride.exitTries && k9Published.text==L"Stop the car before exiting");
            koCarSpeed=0.f;
            for(ULONGLONG koTick=koClock+10200;koTick<=koClock+11400;koTick+=200)k9.tick(koMe,false,1,koTick);
            expect(!k9.dog.valid() && !koAttached && koDetaches==koD+1 && koPlaces==koP+1 && koReleases==koR+1);
        }
        // Its car despawns while it waits: nothing holds it any more, so it is released.
        {
            koBoard(true,true);
            k9.tick(koMe,false,1,koClock+200);
            const int koD=koDetaches,koR=koReleases;
            expect(koKept());
            koCarGone=true;
            k9.tick(koMe,false,1,koClock+400);
            expect(!k9.dog.valid() && koDetaches==koD && koReleases==koR+1);
            koCarGone=false;
        }
        // R9: the same for a dog on a native seat, which has no attachment to read.
        const auto koSeat=[&](bool koAdopted){
            koClock+=60000;
            for(Ped& p:koOcc)p={};
            koOcc[0]=koMe;koOcc[3]=koDog;koAttached=koDetachSticks=koDogGone=koExitSticks=false;koDogMission=true;koCarSpeed=0.f;
            k9=K9Unit{};k9.assign(koDog,koMe,1,koAdopted);k9.retained=koAdopted;
            k9.tick(koMe,true,1,koClock);
            expect(k9.ride.aboard() && !k9.ride.attached && k9SeatReserved(koCar,2));
        };
        const auto koSeated=[&]{return k9.dog==koDog && k9Handle==koDog && k9SeatReserved(koCar,2) && k9Published.riding;};
        {
            koSeat(true);koCarSpeed=6.f;
            const int koO=koWarpOuts,koR=koReleases;
            for(ULONGLONG koTick=koClock+200;koTick<=koClock+10000;koTick+=200){
                k9.tick(koMe,false,1,koTick);
                expect(koSeated());
            }
            expect(koWarpOuts==koO && koReleases==koR && !k9.ride.exitTries && k9Published.text==L"Stop the car before exiting");
            koCarSpeed=0.f;
            for(ULONGLONG koTick=koClock+10200;koTick<=koClock+11400;koTick+=200)k9.tick(koMe,false,1,koTick);
            expect(!k9.dog.valid() && !koOcc[3].valid() && koWarpOuts==koO+1 && koReleases==koR+1);
        }
        // Stuck in the seat: three attempts, then no native call between two looks 200 ms apart. Exit starts over
        // at once, and a late exit releases the dog exactly once.
        {
            koSeat(true);koExitSticks=true;
            const int koO=koWarpOuts,koR=koReleases;
            for(ULONGLONG koTick=koClock+200;koTick<=koClock+20000;koTick+=200){
                k9.tick(koMe,false,1,koTick);
                expect(koSeated());
            }
            expect(koWarpOuts==koO+3 && koReleases==koR && k9Published.text==L"Exit not confirmed | Select Exit to retry");
            const int koIdle=koCalls;
            for(ULONGLONG koTick=koClock+20010;koTick<koClock+20200;koTick+=10)k9.tick(koMe,false,1,koTick);
            expect(koCalls==koIdle && koSeated());
            Request koOrder{Action::K9Exit,k9.serial,1};koOrder.fromK9=true;koOrder.k9Dog=koDog;
            expect(k9.command(koOrder,koMe,koClock+20195)==L"K9 exiting.");
            k9.tick(koMe,false,1,koClock+20196);
            expect(koWarpOuts==koO+4 && koSeated());
            koOcc[3]={};
            k9.tick(koMe,false,1,koClock+20396);
            expect(!k9.dog.valid() && !k9SeatReserved(koCar,2) && koWarpOuts==koO+4 && koReleases==koR+1);
            k9.tick(koMe,false,1,koClock+20600);
            expect(koReleases==koR+1);
        }
        // Gone while stuck: forgotten without a write to its handle.
        {
            koSeat(true);koExitSticks=true;
            k9.tick(koMe,false,1,koClock+200);
            expect(koSeated());
            const int koO=koWarpOuts,koR=koReleases,koC=koDogClears,koV=koEvents;
            koDogGone=true;
            k9.tick(koMe,false,1,koClock+400);
            expect(!k9.dog.valid() && koWarpOuts==koO && koReleases==koR && koDogClears==koC && koEvents==koV);
            koDogGone=false;
        }
        // Still climbing in: the entry is cancelled first, so a released dog does not end up on the seat.
        {
            koSeat(true);koOcc[3]={};koEntering=true;
            k9.ride.phase=K9Ride::Phase::Boarding;k9.ride.deadline=koClock+2600;
            const int koR=koReleases;
            k9.tick(koMe,false,1,koClock+200);
            expect(!koEntering && !k9.dog.valid() && koReleases==koR+1);
            koEntering=false;
        }
        // Unchanged: a dead dog is not waited for, and a dog FFR spawned is deleted at once in a moving car too.
        {
            koSeat(true);koExitSticks=koDogDead=true;
            const int koO=koWarpOuts,koR=koReleases;
            k9.tick(koMe,true,1,koClock+200);
            expect(!k9.dog.valid() && koWarpOuts==koO+1 && koReleases==koR+1);
            koDogDead=false;
            koSeat(false);koCarSpeed=6.f;
            const int koX=koDeletes;
            k9.tick(koMe,false,1,koClock+200);
            expect(!k9.dog.valid() && koDeletes==koX+1 && koReleases==koR+1);
        }
        koExitSticks=false;koCarSpeed=0.f;
        koAttached=koDetachSticks=koDogGone=koDogMission=false;
        for(Ped& p:koOcc)p={};
        k9=koUnit;k9Handle=koHandle;k9Published=koShown;
    }
    puts("K9 ride: an adopted dog stuck on its seat at duty end stays tracked until released once passed.");
    puts("K9 ride: an adopted dog leaves only a stopped car, attached or seated, and is polled every 200 ms while stuck passed.");
    puts("K9 ride: Enter and Recall replace a pending or running exit passed.");
    puts("K9 ride: boarding cancelled on a stuck attachment keeps the dog and its seat passed.");
    puts("K9 ride: failed exits stop after three attempts per order, late exits stay commandable passed.");
    puts("K9 ride: cushion and seat boarding confirmed by readback, stopped exits, no displacement or bikes passed.");
    puts("K9 ride: mid-entry officer exit, late seats, shared seats, tow and cleanup passed.");

    // Hunts: nonlethal tackle never damages; an arrest or cuffs end the hunt before another write to the suspect.
    {
        K9Hunt koHunt;
        koOcc[0]={};koSusPos={20,0,0};koSusHp=200;
        expect(koHunt.start(Action::K9Tackle,koDog,koSus,20000));
        expect(koHunt.step(koMe,koDog,20010) && koDogMoves>=1 && koBites==0);
        koSusPos={1.5f,0,0};
        expect(koHunt.step(koMe,koDog,20100) && koBites==1 && koFalls==1 && koDamage==0 && koHunt.mode==K9Hunt::Mode::Hold);
        expect(koHunt.step(koMe,koDog,22100) && koSusHolds>=1 && koDamage==0);
        koArrested=true;
        const int koBeforeArrest=koSusWrites;
        expect(!koHunt.step(koMe,koDog,22800) && !koHunt.target.valid() && koSusWrites==koBeforeArrest);
        koArrested=false;
        // K9Attack alone bites for damage, after a confirmed strike and at contact.
        expect(koHunt.start(Action::K9Attack,koDog,koSus,30000));
        expect(koHunt.step(koMe,koDog,30010) && koDamage==0 && koBites==2);
        expect(koHunt.step(koMe,koDog,30140) && koDamage==0);
        expect(!koHunt.step(koMe,koDog,30200) && koDamage==1 && !koHunt.target.valid() && koHunt.status==L"Target down");
        koSusHp=200;
        // Contain holds without a bite; cuffs end it with no further suspect writes.
        expect(koHunt.start(Action::K9Contain,koDog,koSus,40000));
        expect(koHunt.step(koMe,koDog,40010) && koHunt.mode==K9Hunt::Mode::Hold && koBites==2);
        // Holding has no time limit. Only a chase runs out.
        {auto koLong=koHunt;expect(koLong.step(koMe,koDog,41000) && koLong.step(koMe,koDog,141000) && koLong.step(koMe,koDog,241000) && koLong.mode==K9Hunt::Mode::Hold);}
        koCuffed=true;
        const int koBeforeCuffs=koSusWrites;
        expect(!koHunt.step(koMe,koDog,40100) && koSusWrites==koBeforeCuffs && koHunt.status==L"Suspect cuffed");
        koCuffed=false;
        // Never sent at a person in a vehicle or at the officer, and no hunt from a non-hunt order.
        koSusInCar=true;expect(!koHunt.start(Action::K9Track,koDog,koSus,41000));koSusInCar=false;
        expect(!koHunt.start(Action::K9Track,koDog,koMe,41000));
        expect(!koHunt.start(Action::K9Recall,koDog,koSus,41000) && !koHunt.target.valid());
        koHunt.clear(koDog);
    }
    // A failed tackle leaves the suspect Fled. Their scene can close during the hunt: they stay a mission entity
    // that only custody keeps. The K9 keeps working them until the next arrest begins.
    {
        const Ped koSuspectWas=suspect,koOfficerWas=officer,koReleasedWas=releasedWithCustody;
        const auto koStageWas=stage;
        koSusHp=200;koSusPos={1.5f,0,0};koSusMission=true;
        suspect=koSus;officer=koMe;stage=Custody::Fled;releasedWithCustody=koSus;
        K9Hunt koEscaped;
        expect(k9TargetEligible(koMe,koSus));
        expect(koEscaped.start(Action::K9Contain,koDog,koSus,50000) && koEscaped.step(koMe,koDog,50010));
        stage=Custody::Arresting;
        const int koWrites=koSusWrites;
        expect(!k9TargetEligible(koMe,koSus) && !koEscaped.step(koMe,koDog,50700) && koSusWrites==koWrites);
        // Without FFR's claim the same mission entity belongs to another script.
        stage=Custody::Fled;releasedWithCustody={};
        expect(!k9TargetEligible(koMe,koSus));
        suspect=koSuspectWas;officer=koOfficerWas;releasedWithCustody=koReleasedWas;stage=koStageWas;koSusMission=false;
    }
    // EMS working on a downed suspect: the hold ends without another write to them and no order starts. A
    // conscious runner EMS was called for stays a target.
    {
        auto& koMedic=responders.units[2];const auto koMedicWas=koMedic;
        K9Hunt koPatient;
        expect(koPatient.start(Action::K9Contain,koDog,koSus,51000) && koPatient.step(koMe,koDog,51010));
        koMedic={};koMedic.car=koCar;koMedic.kind=2;koMedic.phase=Responders::Phase::Working;koMedic.focus=koSus;
        expect(underTreatment(koSus) && k9TargetEligible(koMe,koSus));
        koSusDown=true;
        const int koWrites=koSusWrites;
        expect(!k9TargetEligible(koMe,koSus) && !koPatient.step(koMe,koDog,51700) && koSusWrites==koWrites);
        expect(!koPatient.start(Action::K9Attack,koDog,koSus,51800) && !koPatient.target.valid());
        koSusDown=false;koMedic=koMedicWas;
    }
    // A second Tackle or a Contain while the takedown still plays never restarts or cuts it. Afterwards a
    // deliberate Tackle is a new one.
    {
        K9Hunt koRepeat;
        const int koHurt=koDamage;
        expect(koRepeat.start(Action::K9Tackle,koDog,koSus,70000) && koRepeat.step(koMe,koDog,70010));
        const int koFell=koFalls,koBit=koBites,koHeld=koSusHolds;
        expect(koRepeat.start(Action::K9Tackle,koDog,koSus,70200) && koRepeat.step(koMe,koDog,70210));
        expect(koFalls==koFell && koBites==koBit && koRepeat.mode==K9Hunt::Mode::Hold);
        expect(koRepeat.start(Action::K9Contain,koDog,koSus,70400) && koRepeat.step(koMe,koDog,70410));
        expect(koFalls==koFell && koSusHolds==koHeld && koRepeat.mode==K9Hunt::Mode::Hold);
        expect(koRepeat.start(Action::K9Tackle,koDog,koSus,73000) && koRepeat.step(koMe,koDog,73010) && koFalls==koFell+1);
        expect(koDamage==koHurt);
        koRepeat.clear(koDog);
    }
    // The published text follows the hunt: holding, hold broken, and why it ended.
    {
        const auto koUnit=k9;const Ped koHandle=k9Handle;const auto koShown=k9Published;
        k9=K9Unit{};k9.assign(koDog,koMe,1,true);
        Request koOrder{Action::K9Contain,k9.serial,1,koSus};koOrder.fromK9=true;koOrder.k9Dog=koDog;
        expect(k9.command(koOrder,koMe,80000)==L"K9 containing the subject." && k9.text==L"Contain");
        k9.tick(koMe,true,1,80010);
        expect(k9.hunt.mode==K9Hunt::Mode::Hold && k9Published.text==L"Holding until cuffs | Recall to stop");
        koCuffed=true;
        k9.tick(koMe,true,1,80050);
        expect(!k9.hunt.target.valid() && k9Published.text==L"Suspect cuffed | Following");
        koCuffed=false;
        koOrder.action=Action::K9Tackle;
        expect(k9.command(koOrder,koMe,81000)==L"K9 tackle." && k9.text==L"Tackle");
        k9.tick(koMe,true,1,81010);
        expect(k9.command(koOrder,koMe,81200)==L"K9 already holding the subject." &&
               k9.text==L"Holding until cuffs | Recall to stop");
        koSusPos={6.f,0,0};
        k9.tick(koMe,true,1,84000);
        expect(k9.hunt.mode==K9Hunt::Mode::Contain && k9Published.text==L"Contain");
        koSusPos={1.5f,0,0};
        k9.hunt.clear(koDog);
        k9=koUnit;k9Handle=koHandle;k9Published=koShown;
    }
    // R9: headings are radians. For any suspect heading the dog turns to them and the fall matches the side it hit.
    {
        constexpr float koPi=3.14159265f;
        struct KoSide { float along,across; unsigned still,running; }; // the dog, in the suspect's own frame
        const KoSide koSides[]{{-1.5f,0.f,0x8FC39A91u,0xF5684151u},{1.5f,0.f,0xF799A192u,0x7BA88324u},
                               {0.f,1.5f,0x8EBBE11Cu,0x238F302Cu},{0.f,-1.5f,0x0E65FE3Du,0xA579CDE0u}};
        ULONGLONG koClock=2000000;
        koSusHp=200;koSusPos={};
        for(const float koYaw:{-koPi*.5f,0.f,koPi*.5f,koPi,.8f})for(const KoSide& koSide:koSides)for(const bool koRuns:{false,true}){
            koClock+=10000;
            koSusYaw=koYaw;koSusSpeed=koRuns?4.f:0.f;
            koDogPos={-std::sin(koYaw)*koSide.along+std::cos(koYaw)*koSide.across,
                      std::cos(koYaw)*koSide.along+std::sin(koYaw)*koSide.across,0};
            const float koFacing=std::atan2(koDogPos.x,-koDogPos.y); // from the dog to the suspect at the origin
            koDogYaw=koFacing+1.f;
            const int koTurns=koYawWrites,koFell=koFalls;
            K9Hunt koHit;
            expect(koHit.start(Action::K9Tackle,koDog,koSus,koClock) && koHit.step(koMe,koDog,koClock+10));
            expect(koYawWrites==koTurns+1 && std::fabs(std::remainder(koDogYaw-koFacing,2.f*koPi))<.001f);
            expect(koFalls==koFell+1 && koFallClip==(koRuns?koSide.running:koSide.still));
            koHit.clear(koDog);
        }
        // Two degrees of tolerance, measured the short way round. Nothing is written inside it.
        koSusSpeed=0.f;koSusPos={1.5f,0,0};koDogPos={};
        K9Hunt koTurn;koTurn.target=koSus;
        for(const float koOff:{.02f,-.02f,2.f*koPi-.02f}){
            koDogYaw=-koPi*.5f+koOff;
            const int koTurns=koYawWrites;
            koTurn.face(koDog);
            expect(koYawWrites==koTurns);
        }
        for(const float koOff:{.05f,-.05f,koPi}){
            koDogYaw=-koPi*.5f+koOff;
            const int koTurns=koYawWrites;
            koTurn.face(koDog);
            expect(koYawWrites==koTurns+1 && std::fabs(std::remainder(koDogYaw+koPi*.5f,2.f*koPi))<.001f);
        }
        // A runner heading east, away from the dog, is led. One running back at it is met head-on.
        koSusPos={20,0,0};koSusSpeed=4.f;
        for(const bool koAway:{true,false}){
            koClock+=10000;koSusYaw=koAway?-koPi*.5f:koPi*.5f;koAim={};
            K9Hunt koChase;
            const int koMoves=koDogMoves;
            expect(koChase.start(Action::K9Contain,koDog,koSus,koClock) && koChase.step(koMe,koDog,koClock+10));
            expect(koDogMoves==koMoves+1 && koChase.run==(koAway?K9Hunt::Run::Lead:K9Hunt::Run::Straight));
            expect(koAim.y==(koAway?5.5f:0.f));
            koChase.clear(koDog);
        }
        koSusSpeed=koSusYaw=koDogYaw=0.f;koSusPos={1.5f,0,0};
    }
    // R9: a flight retry never works against a K9 hold, and the hold does not use the retries up. Other people,
    // a dog still on its way, Recall and a lost dog leave the retries as they were.
    {
        const auto koUnit=k9;const Ped koHandle=k9Handle;const auto koShown=k9Published;
        ULONGLONG koClock=2500000;
        k9=K9Unit{};k9.assign(koDog,koMe,1,true);
        Request koOrder{Action::K9Contain,k9.serial,1,koSus};koOrder.fromK9=true;koOrder.k9Dog=koDog;
        const auto koSend=[&](Action koAct,K9Hunt::Mode koWant){
            koClock+=10000;koOrder.action=koAct;
            (void)k9.command(koOrder,koMe,koClock);
            k9.tick(koMe,true,1,koClock+10);
            expect(k9.hunt.mode==koWant);
        };
        PriorityScene koShop;
        const size_t koSlot=koShop.runnerSlot();
        koShop.shopExit=Vector3{12,0,0,0};
        const auto koStalled=[&](Ped koWho,bool koRouting){ // the next check of a runner who has not moved
            koShop.runnerMask=1u<<koSlot;koShop.shopRetries=0;koShop.routingOut=koRouting;
            koShop.retryFlight={};koShop.nextRunnerCheck=0;koShop.lastRunnerPoint=position(koWho);
            koShop.reactAtShop(koSlot,koMe,koWho);
        };
        FootFlight koRun,koElse;
        koRun.begin(koSus,koMe,1000);koElse.begin(koOther,koMe,1000);
        koSend(Action::K9Contain,K9Hunt::Mode::Hold);
        int koFled=koFlees,koOut=koRoutes;
        const int koWrites=koSusWrites,koElseFled=koOtherFlees;
        koRun.update(koSus,koMe,4500);koRun.update(koSus,koMe,8000);
        expect(koFlees==koFled && koSusWrites==koWrites && koRun.retries==0);
        koStalled(koSus,false);
        expect(koSusWrites==koWrites && koRoutes==koOut && koShop.shopRetries==0 && !koShop.routingOut);
        koStalled(koSus,true);
        expect(koSusWrites==koWrites && koFlees==koFled && koShop.routingOut);
        // The first flight order waits as well, and is still owed afterwards.
        koShop.runnerMask=0;koShop.reactAtShop(koSlot,koMe,koSus);
        FootFlight koFirst;koFirst.begin(koSus,koMe,4500);
        expect(koSusWrites==koWrites && koFlees==koFled && !koShop.runnerMask && koFirst.retries==0);
        // Someone else's stalled flight is still retried during that hold.
        koElse.update(koOther,koMe,4500);
        expect(koOtherFlees==koElseFled+1 && koElse.retries==1);
        koStalled(koOther,false);
        expect(koRoutes==koOut+1 && koShop.shopRetries==1 && koShop.routingOut);
        // Recall: both retries are still there, and no more than two.
        koSend(Action::K9Recall,K9Hunt::Mode::None);
        koRun.update(koSus,koMe,11500);
        expect(koFlees==koFled+1 && koRun.retries==1);
        koRun.update(koSus,koMe,15000);koRun.update(koSus,koMe,18500);
        expect(koFlees==koFled+2 && koRun.retries==2);
        koStalled(koSus,false);
        expect(koRoutes==koOut+2 && koShop.shopRetries==1 && koShop.routingOut);
        koStalled(koSus,true);
        expect(koFlees==koFled+3 && !koShop.routingOut);
        koShop.runnerMask=0;koShop.reactAtShop(koSlot,koMe,koSus);
        expect(koFlees==koFled+4 && koShop.runnerMask==(1u<<koSlot));
        koFirst.update(koSus,koMe,8000);
        expect(koFlees==koFled+5 && koFirst.retries==1);
        // Before contact nothing is held.
        koSusPos={20,0,0};
        for(const Action koAct:{Action::K9Track,Action::K9Contain}){
            koSend(koAct,koAct==Action::K9Track?K9Hunt::Mode::Track:K9Hunt::Mode::Contain);
            FootFlight koFar;koFar.begin(koSus,koMe,1000);
            koFled=koFlees;
            koFar.update(koSus,koMe,4500);
            expect(koFlees==koFled+1 && koFar.retries==1);
        }
        // The dog despawns during a hold: it holds nobody, already before the next K9 tick.
        koSusPos={1.5f,0,0};
        koSend(Action::K9Contain,K9Hunt::Mode::Hold);
        FootFlight koLoose;koLoose.begin(koSus,koMe,1000);
        koFled=koFlees;koOut=koRoutes;
        koDogGone=true;
        koLoose.update(koSus,koMe,4500);
        expect(koFlees==koFled+1);
        koStalled(koSus,false);
        expect(koRoutes==koOut+1);
        koDogGone=false;
        k9.hunt.clear(koDog);
        k9=koUnit;k9Handle=koHandle;k9Published=koShown;
    }
    vh::runtime.call=koOriginal;
    puts("K9 hunt: strike turn, fall side and pursuit lead in radians for every heading passed.");
    puts("K9 hunt: flight and shop runner retries wait for a hold and resume after Recall passed.");
    puts("K9 hunt: tackle without damage, lethal only by K9Attack, arrest and cuff handoffs without suspect writes passed.");
    puts("K9 hunt: closed-scene runner, EMS patient, repeated tackle and hunt status passed.");
}
