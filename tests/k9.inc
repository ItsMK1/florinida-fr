// 0.8.0 K9 backend (patrol/k9.inc). Deterministic gate, pin, seat and cleanup checks; published state is
// written directly as the script fiber does. Live spawn, tasks and poses need a game session.
{
    const auto kDesired=desired;const auto kShift=shift;const bool kOnline=online,kBusy=busy;
    const auto kPending=pending;const auto kQueue=assistanceQueue;const auto kProcessing=processing;
    const auto kPublished=k9Published;const auto kUnit=k9;const Ped kHandle=k9Handle;
    const auto kTransport=transport;const int kSeat=prisonerSeat;const Ped kSuspect=suspect;
    const auto kWaiting=waitingPrisoners;
    const auto kSpawn=vh::runtime.spawnPed;
    const Ped kDog{91,1},kOtherDog{92,1},kPerson{93,1},kOther{94,1};
    const Vehicle kCar{95,1},kElse{96,1};
    auto kIdle=[&]{pending.reset();processing.reset();assistanceQueue.clear();busy=false;message.clear();};
    kIdle();
    online=true;desired.duty=true;
    const unsigned kOn=shift;

    // Only the K9 range is a K9 action; ordinary send() can never carry one past the pins.
    expect(k9Action(Action::K9Spawn) && k9Action(Action::K9Dismiss) && !k9Action(Action::ReadyStance) && !k9Action(Action::Freeze));
    send(Action::K9Attack,0,kPerson);
    expect(!pending && result()==L"Use the K9 commands.");
    {
        Request forged{Action::K9Attack,0,kOn,kPerson};
        expect(act(forged,player)==L"Use the K9 commands.");
    }

    // Spawn pins the shown shift and serial; nothing published for this shift refuses.
    k9Published={};k9Published.generation=kOn+1;
    K9Status kShown=k9Published;
    expect(!sendK9(Action::K9Spawn,kShown) && !pending);
    k9Published.generation=kOn;k9Published.serial=7;
    kShown=k9Status();
    expect(kShown.generation==kOn && kShown.serial==7 && !kShown.dog.valid());
    expect(!sendK9(Action::Freeze,kShown) && !pending);       // not a K9 action
    expect(sendK9(Action::K9Spawn,kShown) && pending && pending->fromK9 && pending->key==7 && !pending->k9Dog.valid());
    {
        // Execution: the serial moved on (another spawn or loss) between release and execution.
        auto kLate=*pending;kLate.key=6;
        k9.dog={};k9.serial=7;
        expect(act(kLate,player)==L"K9 changed. Check the K9 status and try again.");
        // No ped spawner on this host: refused cleanly, no dog.
        vh::runtime.spawnPed=nullptr;
        expect(act(*pending,player)==L"K9 unavailable on this build." && !k9.dog.valid());
        vh::runtime.spawnPed=kSpawn;
    }
    kIdle();
    // Off duty: no status, no sends.
    desired.duty=false;
    expect(!k9Status().generation && !sendK9(Action::K9Spawn,kShown) && !pending);
    desired.duty=true;message.clear();

    // Adopt pins the aimed Malinois shown.
    k9Published.adopt=kOtherDog;kShown=k9Status();
    k9Published.adopt=kDog;
    expect(!sendK9(Action::K9Adopt,kShown) && !pending);
    kShown=k9Status();
    expect(sendK9(Action::K9Adopt,kShown) && pending->target==kDog);
    kIdle();

    // With a dog: every order pins the dog; hunt orders also pin the focused person.
    k9Published.adopt={};k9Published.dog=kDog;k9Published.serial=8;k9Published.target=kPerson;
    kShown=k9Status();
    expect(!sendK9(Action::K9Spawn,kShown) && !pending);       // one K9 at a time
    k9Published.target=kOther;
    expect(!sendK9(Action::K9Tackle,kShown) && !pending && result()==L"K9 target changed. Aim at the person again.");
    expect(sendK9(Action::K9Stay,kShown) && pending->k9Dog==kDog && pending->key==8);  // no target needed
    kIdle();
    // Turning the stick or mouse to a wheel slot takes the camera off the pinned person: with nobody else in
    // focus the nonlethal orders keep them. Lethal Attack needs live focus, and nobody shown stays refused.
    k9Published.target={};
    for(const Action kNonlethal:{Action::K9Track,Action::K9Contain,Action::K9Tackle}){
        expect(sendK9(kNonlethal,kShown) && pending && pending->action==kNonlethal && pending->target==kPerson && pending->aimed);
        kIdle();
    }
    expect(!sendK9(Action::K9Attack,kShown) && !pending && result()==L"K9 target changed. Aim at the person again.");
    {
        K9Status kNobody=kShown;kNobody.target={};
        expect(!sendK9(Action::K9Tackle,kNobody) && !pending);
        k9Published.target=kPerson;                            // someone came into focus after the wheel opened
        expect(!sendK9(Action::K9Tackle,kNobody) && !pending);
    }
    kIdle();
    k9Published.target=kPerson;
    expect(sendK9(Action::K9Attack,kShown) && pending->action==Action::K9Attack && pending->target==kPerson && pending->k9Dog==kDog);
    {
        // Execution: a different dog is on duty now.
        k9.dog=kOtherDog;k9.serial=8;
        expect(act(*pending,player)==L"K9 changed. Check the K9 status and try again.");
        k9.dog={};
    }
    kIdle();
    k9Published.dog=kOtherDog;
    expect(!sendK9(Action::K9Recall,kShown) && !pending);       // the shown dog was replaced
    k9Published.dog=kDog;k9Published.serial=9;
    expect(!sendK9(Action::K9Recall,kShown) && !pending);       // same handle, new serial
    // Busy patrol action: K9 orders wait like any non-assistance action.
    kShown=k9Status();busy=true;
    expect(!sendK9(Action::K9Recall,kShown) && result()==L"Finish the current patrol action first.");
    kIdle();

    // The live dog is excluded from custody, field and service targeting, and is never a K9 target.
    k9Handle=kDog;
    expect(k9Dog(kDog) && !k9Dog(kOtherDog) && serviceCrew(kDog));
    expect(!k9TargetEligible(player,kDog) && !k9TargetEligible(player,player) && !k9TargetEligible(player,Ped{}));
    k9Handle={};
    expect(!k9Dog(kDog) && !k9SeatReserved(kCar,0)); // no dog: no reserved slot

    // Prisoner seats the K9 must never take: seated, retained, and queued Seat orders.
    suspect=kPerson;transport=kCar;prisonerSeat=1;
    expect(k9PrisonerSeat(kCar,1) && !k9PrisonerSeat(kCar,0) && !k9PrisonerSeat(kElse,1) && !k9PrisonerSeat(Vehicle{},1));
    transport={};prisonerSeat=-2;
    WaitingPrisoner kPrior{};kPrior.person=kOther;kPrior.car=kElse;kPrior.seat=2;
    waitingPrisoners.push_back(kPrior);
    expect(k9PrisonerSeat(kElse,2) && !k9PrisonerSeat(kElse,0));
    waitingPrisoners=kWaiting;
    pending=Request{Action::Seat,0,kOn,kPerson,true,kCar};
    expect(k9PrisonerSeat(kCar,0) && !k9PrisonerSeat(kCar,2));
    pending=Request{Action::Seat,0,kOn,kPerson};               // no door chosen yet: any seat
    expect(k9PrisonerSeat(kCar,2) && k9PrisonerSeat(kElse,0));
    pending.reset();
    assistanceQueue.push_back(Request{Action::RequestGround,0,kOn});
    expect(!k9PrisonerSeat(kCar,0));
    kIdle();

    // Shift end: the adopted dog is released, never deleted, and status drops it.
    k9=K9Unit{};k9.assign(kDog,player,kOn,true);
    expect(k9.dog==kDog && k9Handle==kDog && k9.adopted && k9.serial==1);
    k9.tick(player,false,kOn,GetTickCount64());
    expect(!k9.dog.valid() && !k9Handle.valid() && k9.serial==2 && k9.text==L"Off duty" && k9Published.serial==2 && !k9Published.dog.valid());
    // Without a dog the tick off duty issues nothing and keeps status quiet.
    const auto kCalls=nativeCalls;
    k9.tick(player,false,kOn,GetTickCount64());
    expect(nativeCalls==kCalls);

    {
        // A deterministic world for the K9 natives: 91 is a Malinois, 92 a dog of another model; everything
        // else goes to the shared mock. Counts every delete, release and task clear.
        static uint64_t* (*kBase)()=nullptr;
        static uint64_t kRet[16]{};
        static bool kFoot=true,kInCar=false,kMission=false,kSwapped=false,kDeleteSticks=true;
        static uint64_t kGone=0;
        static unsigned kDeletes=0,kReleases=0,kClears=0,kEvents=0;
        static unsigned kLookWorn=0,kLookWrites=0,kLookDrops=0;
        static bool kBlocked=true;
        kBase=vh::runtime.call;
        vh::runtime.call=[]()->uint64_t*{
            std::fill(std::begin(kRet),std::end(kRet),0);
            const uint64_t first=args.empty()?0:args[0];
            const bool dogHandle=first==91 || first==92;
            switch(current){
                case K9Unit::wearing: expect(first==91);kRet[0]=kLookWorn;return kRet;
                case JasonLocker::loaded: expect(first==991);kRet[0]=1;return kRet;
                case JasonLocker::putOn: expect(first==91 && args.size()==5 && args[2]==991 && !args[4]);++kLookWrites;kRet[0]=1;return kRet;
                case K9Unit::releaseLook: expect(first==991);++kLookDrops;return kRet;
                case 0x4C80A64DFE011982: kRet[0]=first==player.a?kFoot:1; return kRet;            // IS_PED_ON_FOOT
                case 0xE5D157829F6B52FE: if(first==player.a && kInCar){kRet[0]=95;kRet[1]=1;} return kRet;
                case 0x7736AFC7CCE82124: case 0x18AFB44582A4E077: return kRet;                        // dying, dead
                case 0xD1F0E9882BD42914: kRet[0]=first && first!=kGone; return kRet;                 // exists
                case 0xD225B15A307E896E: kRet[0]=1; return kRet;                                      // a ped
                case 0x6471F11FF69D8A77: kRet[0]=player.a;kRet[1]=player.b; return kRet;             // PLAYER_PED_ID
                case 0x73934974EDACB3CB: kRet[0]=first==player.a; return kRet;                       // a player
                case 0x566D8862467FF9E2: kRet[0]=!dogHandle; return kRet;                            // human
                case 0x6DEF2C9A2589560C: kRet[0]=first==91 && !kSwapped?K9Unit::model:first==92?0x1234ull:0x5678ull; return kRet;
                case 0xB24B442EEC7E6F09: kRet[0]=dogHandle && kMission; return kRet;                // mission entity
                case 0x26A8372BB81C7A4F: case 0x6637598F5199C222: case 0xF47CF152597E83EE: case 0x3CD0DB1EC11E0857:
                case 0x6C660BB25792A0F9: return kRet;                                                 // no aim; all at origin
                case 0x158C3F087DC97878: kRet[0]=200; return kRet;                                    // health
                case 0x066C9A3A33F10EBF:                                                              // delete
                    ++kDeletes;if(kDeleteSticks)kGone=91; return kRet;   // only dog 91 is ever deleted here
                case 0xE9D4698BB68E2D07: ++kReleases; return kRet;                                    // release
                case 0xE9500D321E10C3ED: ++kClears; return kRet;                                      // clear tasks
                case 0xE2DA35F466854298: return kRet;                                                 // dog not in a vehicle
                case patrol::blockAmbientEvents:                                                      // K9 passenger events
                    if(!dogHandle)return kBase();
                    ++kEvents;kBlocked=args.at(2)!=0; return kRet;
                default: return kBase();
            }
        };
        desired.duty=true;online=true;kIdle();

        // No dog: onFoot is the officer, sampled every 200 ms. Spawn enqueues from the real published status.
        k9=K9Unit{};k9Published={};k9Handle={};
        k9.tick(player,true,kOn,1000);
        auto kLive=k9Status();
        expect(kLive.generation==kOn && kLive.onFoot && !kLive.dog.valid() && !kLive.adopt.valid());
        expect(sendK9(Action::K9Spawn,kLive) && pending && pending->action==Action::K9Spawn && pending->key==kLive.serial);
        kIdle();
        kInCar=true;
        k9.tick(player,true,kOn,1100);   // inside the 200 ms window: no new sample
        expect(k9Status().onFoot);
        k9.tick(player,true,kOn,1200);
        expect(!k9Status().onFoot);
        kInCar=false;kFoot=false;
        k9.tick(player,true,kOn,1400);
        expect(!k9Status().onFoot);
        kFoot=true;
        k9.tick(player,true,kOn,1600);
        expect(k9Status().onFoot);

        // Adoption: only an ambient Malinois; any mission animal, even one this script owns, is refused.
        expect(K9Unit::adoptable(player,kDog) && !K9Unit::adoptable(player,kOtherDog) && !K9Unit::adoptable(player,player));
        kMission=true;
        expect(!K9Unit::adoptable(player,kDog));
        kMission=false;

        // Cleanup writes only to a handle that is still our dog.
        k9=K9Unit{};k9.assign(kOtherDog,player,kOn,false);                 // wrong model
        k9.tick(player,false,kOn,2000);
        expect(!k9.dog.valid() && !kDeletes && !kReleases && !kClears);
        k9=K9Unit{};k9.assign(player,player,kOn,false);                    // the player itself
        k9.tick(player,false,kOn,2000);
        expect(!k9.dog.valid() && !kDeletes && !kClears);
        k9=K9Unit{};k9.assign(kDog,player,kOn,true);                       // adopted: released, never deleted
        k9.tick(player,false,kOn,2000);
        expect(!k9.dog.valid() && !kDeletes && kClears==1 && kEvents==1 && !kBlocked);   // ambient events unblocked
        k9=K9Unit{};k9.assign(kDog,player,kOn,false);                      // spawned: deleted
        k9.tick(player,false,kOn,2000);
        expect(!k9.dog.valid() && kDeletes==1 && !kReleases);
        kGone=0;kDeleteSticks=false;
        k9=K9Unit{};k9.assign(kDog,player,kOn,false);                      // delete refused: released instead
        k9.tick(player,false,kOn,2000);
        expect(kDeletes==2 && kReleases==1);
        kDeleteSticks=true;

        k9=K9Unit{};k9.assign(kDog,player,kOn,false);
        k9.lookJob={991,1};k9.lookUntil=7000;
        k9.checkLook(1000);k9.checkLook(1200);
        expect(kLookWrites==1 && !kLookDrops);
        kLookWorn=K9Unit::policeOutfit;k9.checkLook(1400);k9.checkLook(1500);
        expect(kLookDrops==1 && !k9.lookJob.valid());
        kLookWorn=0;k9.lookJob={991,1};k9.lookUntil=2000;k9.checkLook(2000);
        expect(kLookDrops==2 && kLookWrites==1);
        k9.lookJob={991,1};k9.adopted=true;k9.checkLook(2001);
        expect(kLookDrops==3 && kLookWrites==1);
        {
            // Boarding before the outfit applied: the stream is released at the timeout, then requested once
            // more after the exit, applied once and released.
            using LookRetry=K9Unit::LookRetry;
            static unsigned kLookMade=0;
            kLookMade=kLookWrites=kLookDrops=kLookWorn=0;
            auto lookDog=[&]{
                k9=K9Unit{};k9.assign(kDog,player,kOn,false);k9.handlerOnFoot=true;
                k9.makeLook=[]()->Entity{++kLookMade;return Entity{991,1};};
            };
            lookDog();
            k9.requestLook(10000);
            expect(kLookMade==1 && k9.lookJob.valid() && k9.lookUntil==16000);
            k9.rideOwned=true;k9.handlerOnFoot=false;
            k9.checkLook(15900);
            expect(k9.lookJob.valid() && !kLookWrites && !kLookDrops);
            k9.checkLook(16000);
            expect(!k9.lookJob.valid() && kLookDrops==1 && !kLookWrites && k9.lookRetry==LookRetry::Waiting);
            k9.checkLook(30000);                                            // still riding: nothing streams
            k9.rideOwned=false;k9.dogOnFoot=false;k9.handlerOnFoot=true;
            k9.checkLook(30200);                                            // the dog is still in the car
            k9.dogOnFoot=true;k9.mode=K9Unit::Mode::Stay;
            k9.checkLook(30400);                                            // not following
            k9.mode=K9Unit::Mode::Follow;k9.handlerOnFoot=false;
            k9.checkLook(30600);                                            // the officer is still in the car
            expect(kLookMade==1 && !k9.lookJob.valid() && k9.lookRetry==LookRetry::Waiting);
            k9.handlerOnFoot=true;
            k9.checkLook(31000);
            expect(kLookMade==2 && k9.lookJob.valid() && k9.lookUntil==37000 && k9.lookRetry==LookRetry::Used);
            k9.checkLook(31200);k9.checkLook(31400);
            expect(kLookWrites==1 && kLookDrops==1);
            kLookWorn=K9Unit::policeOutfit;k9.checkLook(31600);
            expect(!k9.lookJob.valid() && kLookDrops==2);
            kLookWorn=0;k9.checkLook(40000);
            expect(kLookMade==2 && kLookWrites==1 && kLookDrops==2);
            // The retry also lost to a ride: released, no third request.
            lookDog();
            k9.requestLook(10000);k9.rideOwned=true;k9.checkLook(16000);
            k9.rideOwned=false;k9.checkLook(17000);
            k9.rideOwned=true;k9.checkLook(23000);
            k9.rideOwned=false;k9.checkLook(24000);
            expect(kLookMade==4 && kLookDrops==4 && kLookWrites==1 && !k9.lookJob.valid());
            // Timed out while eligible on foot: no retry.
            lookDog();
            k9.requestLook(10000);k9.checkLook(16000);k9.checkLook(17000);
            expect(kLookMade==5 && kLookDrops==5 && k9.lookRetry==LookRetry::Ready);
            // Applied but never read back, then boarded: no retry.
            lookDog();
            k9.requestLook(10000);k9.checkLook(10200);
            k9.rideOwned=true;k9.checkLook(16000);
            k9.rideOwned=false;k9.checkLook(17000);
            expect(kLookMade==6 && kLookWrites==2 && kLookDrops==6 && k9.lookRetry==LookRetry::Ready);
            // An adopted dog is never dressed, not even by a pending retry.
            lookDog();
            k9.adopted=true;k9.lookRetry=LookRetry::Waiting;k9.checkLook(17000);
            expect(kLookMade==6 && !k9.lookJob.valid());
            // Forgetting the dog releases a live stream; both that and a new dog reset the retry.
            lookDog();
            k9.requestLook(10000);k9.lookRetry=LookRetry::Used;
            k9.forget(L"K9 unavailable");
            expect(kLookMade==7 && kLookDrops==7 && !k9.lookJob.valid() && k9.lookRetry==LookRetry::Ready);
            k9.lookRetry=LookRetry::Waiting;k9.assign(kDog,player,kOn,false);
            expect(k9.lookRetry==LookRetry::Ready);
            // An order (Stay, or a hunt) right after the spawn outlasts the window: one more request once following.
            for(const bool kLookStay:{true,false}){
                const unsigned kMadeWas=kLookMade,kDropsWas=kLookDrops,kWritesWas=kLookWrites;
                lookDog();
                if(kLookStay)k9.mode=K9Unit::Mode::Stay;else k9.hunt.target=kPerson;
                k9.requestLook(10000);k9.checkLook(10200);
                expect(k9.lookJob.valid() && kLookWrites==kWritesWas);
                k9.checkLook(16000);k9.checkLook(17000);
                expect(!k9.lookJob.valid() && kLookMade==kMadeWas+1 && kLookDrops==kDropsWas+1 && k9.lookRetry==LookRetry::Waiting);
                k9.mode=K9Unit::Mode::Follow;k9.hunt.target=Ped{};
                k9.checkLook(18000);k9.checkLook(18200);
                expect(kLookMade==kMadeWas+2 && kLookWrites==kWritesWas+1 && k9.lookRetry==LookRetry::Used);
                k9.endLook();
                expect(kLookDrops==kDropsWas+2);
            }
            // Recalled between the last check and the timeout: the order still used up the window, so ask once more.
            {
                const unsigned kMadeWas=kLookMade,kDropsWas=kLookDrops,kWritesWas=kLookWrites;
                lookDog();
                k9.mode=K9Unit::Mode::Stay;
                k9.requestLook(10000);k9.checkLook(15900);
                k9.mode=K9Unit::Mode::Follow;
                k9.checkLook(16000);
                expect(!k9.lookJob.valid() && kLookDrops==kDropsWas+1 && k9.lookRetry==LookRetry::Waiting);
                k9.checkLook(16200);k9.checkLook(16400);
                expect(kLookMade==kMadeWas+2 && kLookWrites==kWritesWas+1 && k9.lookRetry==LookRetry::Used);
                k9.endLook();
            }
            // Enter starts boarding before the tick marks the ride as owner: never dressed in between.
            {
                const unsigned kWritesWas=kLookWrites;
                lookDog();
                k9.requestLook(10000);k9.ride.phase=K9Ride::Phase::Boarding;
                k9.checkLook(10200);
                expect(!k9.rideOwned && k9.lookJob.valid() && kLookWrites==kWritesWas);
                k9.ride.phase=K9Ride::Phase::Idle;
                k9.checkLook(10400);
                expect(kLookWrites==kWritesWas+1);
                k9.endLook();
            }
        }
        {
            // A fault in the dog's outfit lookup ends that lookup only: the shared engine must still restore Jason or Lucia.
            // Reserved, unreadable memory stands in for the image, so the first signature read faults.
            void* const kNoImage=VirtualAlloc(nullptr,0x2800000,MEM_RESERVE,PAGE_NOACCESS);
            expect(kNoImage!=nullptr);
            lockerLook::Engine kEngine;
            kEngine.image=static_cast<const BYTE*>(kNoImage);
            expect(!kEngine.modelLook(K9Unit::model,K9Unit::policeOutfit).valid() && kEngine.modelFailed && kEngine.ready());
            expect(!kEngine.modelLook(K9Unit::model,K9Unit::policeOutfit).valid() && kEngine.ready());
            VirtualFree(kNoImage,0,MEM_RELEASE);
        }
        // An order to a handle that stopped being our dog: forgotten, nothing written to it.
        k9=K9Unit{};k9.assign(kDog,player,kOn,false);
        kSwapped=true;
        {
            Request kOrder{Action::K9Stay,k9.serial,kOn};kOrder.fromK9=true;kOrder.k9Dog=kDog;
            const unsigned k9ClearsBefore=kClears;
            expect(k9.command(kOrder,player,3000)==L"K9 unavailable. Spawn or adopt again." && !k9.dog.valid() &&
                   kClears==k9ClearsBefore && kDeletes==2);
        }
        // The swapped handle is not deleted by the tick either.
        k9=K9Unit{};k9.assign(kDog,player,kOn,false);
        k9.tick(player,true,kOn,4000);
        expect(!k9.dog.valid() && kDeletes==2 && k9.text==L"K9 unavailable");
        kSwapped=false;

        // Ride handoff: a new order cancels a pending entry; aboard, a hunt is refused; Exit reaches the ride and
        // its feedback is published.
        k9=K9Unit{};k9.assign(kDog,player,kOn,false);
        k9.ride.phase=K9Ride::Phase::Boarding;k9.ride.unit=kCar;
        {
            Request kOrder{Action::K9Stay,k9.serial,kOn};kOrder.fromK9=true;kOrder.k9Dog=kDog;
            expect(k9.command(kOrder,player,5000)==L"K9 stays." && k9.ride.phase==K9Ride::Phase::Idle &&
                   k9.mode==K9Unit::Mode::Stay && !k9.ride.unit.valid());
        }
        k9.ride.phase=K9Ride::Phase::Aboard;k9.ride.unit=kCar;
        {
            Request kOrder{Action::K9Track,k9.serial,kOn,kPerson};kOrder.fromK9=true;kOrder.k9Dog=kDog;
            expect(k9.command(kOrder,player,5100)==L"Have the K9 exit first." && !k9.hunt.target.valid() &&
                   k9.ride.phase==K9Ride::Phase::Aboard);
            kOrder.action=Action::K9Stay;
            expect(k9.command(kOrder,player,5150)==L"Have the K9 exit first." && k9.ride.phase==K9Ride::Phase::Aboard);
            kOrder.action=Action::K9Exit;kOrder.target={};
            expect(k9.command(kOrder,player,5200)==L"K9 exiting." && k9.ride.wantsOut && k9.text==L"K9 exiting.");
        }
        k9=K9Unit{};

        vh::runtime.call=kBase;
        kIdle();
        puts("K9 identity: officer on-foot status, spawn from live status, mission adoption refused, guarded cleanup passed.");
    }

    vh::runtime.spawnPed=kSpawn;
    desired=kDesired;shift=kShift;online=kOnline;busy=kBusy;pending=kPending;assistanceQueue=kQueue;processing=kProcessing;
    k9Published=kPublished;k9=kUnit;k9Handle=kHandle;transport=kTransport;prisonerSeat=kSeat;suspect=kSuspect;
    waitingPrisoners=kWaiting;message.clear();
    puts("K9 backend: send pins, forged actions, spawn refusal, exclusions, prisoner seats and shift cleanup passed.");
}
