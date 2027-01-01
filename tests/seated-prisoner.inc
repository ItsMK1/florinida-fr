{
    // 0.7.0 Test #1: hold renewal on driver changes, bounded seat reclaim, and
    // booking from the seat when the game reads the seated ped as attached.
    alive=true;booked=false;cuffs=true;foreignAttach=false;liftState=0;
    occupied=-2;seated={};suspect=civilian;officer=player;stage=Custody::Cuffed;officerDriving=false;
    {
        // 0.8.0 taskRetry with explicit times: reserved waits, one charge per episode, 500 ms pacing, 3 s window.
        unsigned long long trUntil=0,trAt=0;bool trIssued=false;
        expect(taskRetry::open(trUntil,trAt,trIssued,1000) && trUntil==4000 && !taskRetry::open(trUntil,trAt,trIssued,1200) && trUntil==4000);
        expect(taskRetry::step(1100,trUntil,trAt,trIssued,false,true)==taskRetry::Step::Wait);
        expect(taskRetry::step(1200,trUntil,trAt,trIssued,true,true)==taskRetry::Step::Write);
        expect(taskRetry::wrote(1200,trAt,trIssued) && trIssued && trAt==1700);
        // Spent budget does not block this episode's own retry, and the retry is not charged again.
        expect(taskRetry::step(1699,trUntil,trAt,trIssued,true,false)==taskRetry::Step::Wait);
        expect(taskRetry::step(1700,trUntil,trAt,trIssued,true,false)==taskRetry::Step::Write);
        expect(!taskRetry::wrote(1700,trAt,trIssued) && trAt==2200);
        expect(taskRetry::step(4000,trUntil,trAt,trIssued,true,true)==taskRetry::Step::Expired);
        taskRetry::close(trUntil,trAt,trIssued); expect(!trUntil && !trAt && !trIssued);
        // Reserved throughout still expires; truly free without budget is exhausted, never written.
        expect(taskRetry::open(trUntil,trAt,trIssued,2000));
        expect(taskRetry::step(4999,trUntil,trAt,trIssued,false,false)==taskRetry::Step::Wait);
        expect(taskRetry::step(5000,trUntil,trAt,trIssued,false,true)==taskRetry::Step::Expired);
        taskRetry::close(trUntil,trAt,trIssued);
        expect(taskRetry::open(trUntil,trAt,trIssued,6000) && taskRetry::step(6000,trUntil,trAt,trIssued,true,false)==taskRetry::Step::Exhausted);
    }
    custody(Action::Seat,player);
    expect(stage==Custody::Seated && !seatReclaims && !seatIssued && !seatDriver.valid());
    {
        // 1.1.0: the same key takes them out again. Not while driving, and they stand still once out.
        const auto tkMe=officerPosition;const auto tkExits=passengerExits;const auto tkWrites=seatWrites;
        static decltype(vh::runtime.call) tkCall;static float tkSpeed;tkCall=vh::runtime.call;tkSpeed=0;
        vh::runtime.call=[]()->uint64_t*{
            static uint64_t out[4]{};
            if(current==0x5ACC207E04945AEFull && args[0]==car.a){std::memcpy(out,&tkSpeed,sizeof tkSpeed);return out;}
            return tkCall();
        };
        expect(contextFor(player,Entity{civilian}).mask&TakeOutPrompt);
        officerPosition.x+=40.f;expect(!(contextFor(player).mask&TakeOutPrompt) && custody(Action::Seat,player).find(L"Stand beside")==0);
        officerPosition=tkMe;tkSpeed=9.f;expect(custody(Action::Seat,player).find(L"Stop the car")==0 && stage==Custody::Seated);
        tkSpeed=0;
        expect(custody(Action::Seat,player)==L"Prisoner stepping out." && passengerExits==tkExits+1);
        expect(stage==Custody::Cuffed && !transport.valid() && suspect==civilian && cuffedHold.check && seatWrites==tkWrites);
        monitor(player);expect(stage==Custody::Cuffed && seatWrites==tkWrites); // never put back
        seated={};occupied=-2;vh::runtime.call=tkCall;stage=Custody::Cuffed;cuffedHold={};
        custody(Action::Seat,player);expect(stage==Custody::Seated);
    }
    const auto spHolds=passengerHolds;
    monitor(player); expect(passengerHolds==spHolds);
    officerDriving=true; monitor(player); expect(passengerHolds==spHolds+1 && seatDriver==player);
    monitor(player); expect(passengerHolds==spHolds+1); // once per change, not every tick
    officerDriving=false; monitor(player); expect(passengerHolds==spHolds+2 && !seatDriver.valid());
    {
        // 0.8.0: the seat reads empty but stays reserved (seatTransition: not free), then the same passenger
        // is back without any write. Not a recovery episode: no budget spent, no write, however often it repeats.
        const auto spTransientWrites=seatWrites;
        for(int spT=0;spT<5;++spT){
            seated={};seatTransition=true;nextSeatAttempt=0; // occupied keeps the selected seat: reserved
            monitor(player); monitor(player);
            expect(stage==Custody::Seated && !seatReclaims && seatWrites==spTransientWrites);
            seated=civilian;seatTransition=false;
            monitor(player);
            expect(stage==Custody::Seated && !seatReclaims && !seatRetryDeadline && seatWrites==spTransientWrites && seated==civilian);
        }
    }
    // Each exit is reclaimed and confirmed, but only three times per seating.
    const auto spWrites=seatWrites;
    for(unsigned spN=1;spN<=3;++spN){
        seated={};occupied=-2;nextSeatAttempt=0;
        monitor(player);
        expect(stage==Custody::Seated && seatReclaims==spN && seatWrites==spWrites+static_cast<decltype(spWrites)>(spN) && seatRetryDeadline);
        monitor(player);
        expect(!seatRetryDeadline && seated==civilian && reactionBlocked);
    }
    // At the limit a reserved transient with the same passenger returning still keeps the seat, with no write.
    seated={};seatTransition=true;monitor(player);
    expect(stage==Custody::Seated && seatReclaims==3 && seatWrites==spWrites+3);
    seated=civilian;seatTransition=false;monitor(player);
    expect(stage==Custody::Seated && seatReclaims==3 && !seatRetryDeadline && seatWrites==spWrites+3 && reactionBlocked);
    seated={};occupied=-2;
    monitor(player);
    expect(stage==Custody::Cuffed && seatWrites==spWrites+3 && !reactionBlocked);
    expect(std::any_of(fleetSamples.begin(),fleetSamples.end(),[](const auto& line){
        return line.find("Custody / passenger seat lost / reclaim limit")==0;
    }));
    {
        // The lost passenger is still cuffed. They had no hold at all and could walk off.
        const auto spExitCar=officerCar;const bool spBlocked=reactionBlocked,spKeeping=keepingCivilian;
        expect(cuffedHold.check && !cuffedHold.refresh);
        officerCar=car;cuffedHold.check=1; // still climbing out: wait, do not drop the hold
        monitor(player); expect(cuffedHold.check>1 && !cuffedHold.refresh && !reactionBlocked);
        officerCar={};cuffedHold.check=1;
        monitor(player); expect(cuffedHold.refresh && reactionBlocked && keepingCivilian && stage==Custody::Cuffed);
        // A retained prisoner carries the same hold when the empty active slot picks them up.
        WaitingPrisoner spKept{};
        spKept.person=civilian;spKept.owner=player;spKept.car=car;spKept.seat=2;spKept.reclaims=maxSeatReclaims;
        spKept.scene=releasedWithCustody;spKept.intake=currentIntake;spKept.carry=custodyCarry;spKept.flag=cuffFlagSet;spKept.prop=cuffProp;
        suspect={};officer={};stage=Custody::None;cuffedHold={};
        waitingPrisoners.push_back(spKept);
        monitorWaiting(player,GetTickCount64());
        expect(waitingPrisoners.empty() && suspect==civilian && officer==player && stage==Custody::Cuffed && !transport.valid());
        expect(cuffedHold.check && !cuffedHold.refresh && !reactionBlocked);
        officerCar=spExitCar;cuffedHold={};reactionBlocked=spBlocked;keepingCivilian=spKeeping;
    }
    {
        // A set-aside passenger shares the renewal and the bound.
        Vehicle spCar=car;int spSeat=2;ULONGLONG spUntil=0,spAt=0;bool spIssued=false;Ped spDriver{};unsigned spReclaims=maxSeatReclaims;SeatExit spExit{};
        seated=civilian;occupied=2;officerDriving=true;
        const auto spWaitHolds=passengerHolds;
        checkSeat(civilian,spCar,spSeat,spUntil,spAt,spIssued,spDriver,spReclaims,spExit);
        expect(passengerHolds==spWaitHolds+1 && spDriver==player && spCar==car);
        // Reserved transient at the limit: the same passenger returns; kept, not charged, nothing written.
        const auto spWaitWrites=seatWrites;
        seated={};seatTransition=true; // occupied stays 2
        checkSeat(civilian,spCar,spSeat,spUntil,spAt,spIssued,spDriver,spReclaims,spExit);
        checkSeat(civilian,spCar,spSeat,spUntil,spAt,spIssued,spDriver,spReclaims,spExit);
        // Episode open but pending (reserved): nothing issued yet.
        expect(spCar==car && spSeat==2 && spReclaims==maxSeatReclaims && spUntil && !spIssued && seatWrites==spWaitWrites);
        seated=civilian;seatTransition=false;
        checkSeat(civilian,spCar,spSeat,spUntil,spAt,spIssued,spDriver,spReclaims,spExit);
        expect(spCar==car && spSeat==2 && spReclaims==maxSeatReclaims && !spUntil && !spIssued && seatWrites==spWaitWrites);
        expect(passengerHolds==spWaitHolds+2); // renewed once on the return
        checkSeat(civilian,spCar,spSeat,spUntil,spAt,spIssued,spDriver,spReclaims,spExit);
        expect(passengerHolds==spWaitHolds+2);
        // Truly free at the limit: released.
        seated={};occupied=-2;
        checkSeat(civilian,spCar,spSeat,spUntil,spAt,spIssued,spDriver,spReclaims,spExit);
        expect(!spCar.valid() && spSeat==-2 && !spReclaims && !spUntil && !spIssued && seatWrites==spWaitWrites);
        officerDriving=false;result();
    }
    occupied=-2;seated={};
    {
        // A retained prisoner is out of rear seat 1 inside their reclaim window, so it reads free.
        // Seating the current prisoner there made the retained one lose the seat as "seat taken".
        const auto spStood=officerPosition;
        officerPosition={-1,-1,0,0};
        expect(nearestDoor(player,{car}).seat==1);
        WaitingPrisoner spOut{};
        spOut.person=unitDriver;spOut.owner=player;spOut.car=car;spOut.seat=1;spOut.deadlineAt=GetTickCount64()+3000;
        waitingPrisoners.push_back(spOut);
        // The held seat itself is never offered. From its door the other rear seat is, if the car has one.
        expect(nearestDoor(player,{car}).seat==2);
        passengers=2;expect(!nearestDoor(player,{car}).car.valid());passengers=3;
        {
            // The one passenger place of a two-seat car is offered, a police motorcycle's never.
            const auto spModel=spawnedModel;const auto spSide=officerPosition;officerPosition={1,.8f,0,0};passengers=1;
            const bool spOffered=nearestDoor(player,{car}).car.valid();
            spawnedModel=::fleet::policeBike;expect(spOffered && !nearestDoor(player,{car}).car.valid());
            spawnedModel=spModel;officerPosition=spSide;passengers=3;
        }
        officerPosition=spStood;
        const auto spHeldWrites=seatWrites;
        passengers=2; // the held seat is the only rear seat
        expect(custody(Action::Seat,player)==L"No eligible passenger seat is free." && seatWrites==spHeldWrites && stage==Custody::Cuffed);
        passengers=3;
        custody(Action::Seat,player);
        expect(stage==Custody::Seated && suspect==civilian && prisonerSeat==2 && seatWrites==spHeldWrites+1);
        expect(waitingPrisoners.size()==1 && waitingPrisoners.front().car==car && waitingPrisoners.front().seat==1);
        waitingPrisoners.pop_back();
        forgetPrisonerSeat();stage=Custody::Cuffed;occupied=-2;seated={};
    }
    custody(Action::Seat,player); expect(stage==Custody::Seated && !seatReclaims);
    {
        // Ignored write: the episode is charged once, on its first write; paced and forced retries are not charged again.
        // The active fixture's seat comes from transportSeat (first free from 1), not a fixed 2.
        const int spActiveSeat=prisonerSeat;
        expect(spActiveSeat>=0 && occupied==spActiveSeat && seated==civilian);
        const auto spIgn=seatWrites;
        ignoreSeatWrite=true;seated={};occupied=-2;
        monitor(player); expect(seatReclaims==1 && seatIssued && seatRetryDeadline && seatWrites==spIgn+1);
        nextSeatAttempt=seatRetryDeadline; // immediate second poll: still paced (exact 499/500 is in the pure tests)
        monitor(player); expect(seatReclaims==1 && seatWrites==spIgn+1);
        nextSeatAttempt=0; monitor(player); expect(seatReclaims==1 && seatIssued && seatWrites==spIgn+2);
        nextSeatAttempt=0; monitor(player); expect(seatReclaims==1 && seatWrites==spIgn+3);
        ignoreSeatWrite=false;nextSeatAttempt=0; monitor(player);
        expect(seatReclaims==1 && seatWrites==spIgn+4 && occupied==spActiveSeat && prisonerSeat==spActiveSeat && seated==civilian);
        monitor(player); expect(stage==Custody::Seated && !seatRetryDeadline && !seatIssued && seatReclaims==1 && reactionBlocked);
        // Reserved throughout: the 3 s window still ends it, with no write and no charge.
        seated={};seatTransition=true; // occupied keeps spActiveSeat: reserved
        monitor(player); expect(stage==Custody::Seated && seatRetryDeadline && !seatIssued && seatReclaims==1);
        seatRetryDeadline=1; monitor(player);
        expect(stage==Custody::Cuffed && seatWrites==spIgn+4 && !seatIssued && !reactionBlocked);
        expect(std::any_of(fleetSamples.begin(),fleetSamples.end(),[](const auto& line){
            return line.find("Custody / passenger seat lost / reclaim timed out / seat stayed reserved")==0;
        }));
        seatTransition=false;result();
        occupied=-2;seated={};
        custody(Action::Seat,player); expect(stage==Custody::Seated && !seatReclaims && !seatIssued);
    }
    {
        // 0.8.0 R11: the exit reads true while the seat still reads taken, before it empties (R10 16:50:49-58).
        const auto exLog=fleetSamples;
        const auto exExists=vh::runtime.exists;
        auto exLogs=[&](const char* exText){
            return std::count_if(fleetSamples.begin(),fleetSamples.end(),
                                 [&](const auto& line){return line.find(exText)!=std::string::npos;});
        };
        auto exSeat=[&]{
            if(stage==Custody::Seated){forgetPrisonerSeat();stage=Custody::Cuffed;}
            seatExiting=ignoreSeatWrite=officerDriving=false;occupied=-2;seated={};
            custody(Action::Seat,player);
            expect(stage==Custody::Seated && seated==civilian && !seatReclaims && !seatExit.since && !seatExit.stops);
            fleetSamples.clear();
        };
        // One exit after another: a few ticks still in the seat, then it empties unless something ended the exit.
        auto exReplay=[&](int exCount){
            for(int exN=0;exN<exCount && stage==Custody::Seated;++exN){
                seatExiting=true;seatExit.nextAt=0;
                for(int exT=0;exT<4 && seatExiting;++exT)monitor(player);
                if(seatExiting){seatExiting=false;seated={};occupied=-2;nextSeatAttempt=0;monitor(player);}
                if(stage==Custody::Seated)monitor(player);
            }
        };
        // Control, the R10 path: with no exit read, three reclaims and then the prisoner is lost.
        exSeat();
        auto exWrites=seatWrites;
        vh::runtime.exists=[](uint64_t id)->BOOL{return id!=pedExitingTransport;};
        exReplay(4);
        vh::runtime.exists=exExists;
        expect(stage==Custody::Cuffed && seatWrites==exWrites+3 && exLogs("seat lost / reclaim limit")==1);
        expect(exLogs("seat loss / exit read unavailable")==4 && !exLogs("exit stop"));
        // The same exits with the read: three ended in the seat, and only the fourth costs a reclaim.
        exSeat();exWrites=seatWrites;
        exReplay(3);
        expect(stage==Custody::Seated && seated==civilian && !seatReclaims && seatWrites==exWrites+3 && !exLogs("left seat"));
        exReplay(1);
        expect(stage==Custody::Seated && seated==civilian && seatReclaims==1 && seatWrites==exWrites+4 && reactionBlocked);

        // Nothing is forced on a prisoner who stays put. One exit: one placement, then one hold once it reads over.
        exSeat();exWrites=seatWrites;
        const auto exHolds=passengerHolds;const auto exClears=subjectClears;const auto exOuts=passengerExits;
        for(int exT=0;exT<5;++exT)monitor(player);
        expect(seatWrites==exWrites && passengerHolds==exHolds && fleetSamples.empty());
        seatExiting=true;monitor(player);
        expect(seatWrites==exWrites+1 && occupied==prisonerSeat && seated==civilian && !seatRetryDeadline && passengerHolds==exHolds);
        for(int exT=0;exT<5;++exT)monitor(player);
        expect(seatWrites==exWrites+1 && passengerHolds==exHolds+1 && !seatReclaims && reactionBlocked);
        expect(exLogs("exit started / still in seat")==1 && exLogs("exit stop / placement 1 of 3")==1 && exLogs("exit over / still in seat")==1);
        // The driver gets in as the exit starts, in a moving car. A new driver also starts a new count.
        const auto exSpeed=trafficSpeed;const bool exPriority=priorityTest;
        priorityTest=true;trafficSpeed=25.f;
        seatExit.stops=maxExitStops;officerDriving=true;seatExiting=true;monitor(player);
        expect(seatWrites==exWrites+2 && seatExit.stops==1 && passengerHolds==exHolds+2);
        monitor(player);monitor(player);
        expect(stage==Custody::Seated && seatWrites==exWrites+2 && passengerHolds==exHolds+3 && !seatReclaims);
        priorityTest=exPriority;trafficSpeed=exSpeed;
        expect(subjectClears==exClears && passengerExits==exOuts); // never cleared or sent out

        // Placements that do not take: spaced, three at most, each reason logged once. The reclaim still follows.
        exSeat();exWrites=seatWrites;
        ignoreSeatWrite=true;seatExiting=true;monitor(player);
        seatExit.nextAt=GetTickCount64()+60000;
        for(int exT=0;exT<5;++exT)monitor(player);
        expect(seatWrites==exWrites+1);
        for(int exT=0;exT<10;++exT){seatExit.nextAt=0;monitor(player);}
        expect(seatWrites==exWrites+3 && stage==Custody::Seated && !seatRetryDeadline && !seatReclaims);
        expect(exLogs("exit started")==1 && exLogs("exit stop / placement")==3 && exLogs("not stopped / placement limit")==1);
        ignoreSeatWrite=seatExiting=false;seated={};occupied=-2;monitor(player);
        expect(seatWrites==exWrites+4 && seatReclaims==1 && exLogs("seat loss after exit read")==1 && !seatExit.since);
        monitor(player);expect(seated==civilian && !seatRetryDeadline && seatExit.stops==maxExitStops);
        // An exit read left over at the reclaim's readback is given a moment before any placement.
        exSeat();exWrites=seatWrites;
        seated={};occupied=-2;monitor(player);expect(seatWrites==exWrites+1 && exLogs("seat loss without exit read")==1);
        seatExiting=true;monitor(player);expect(seatWrites==exWrites+1 && !seatRetryDeadline && seatExit.since);
        seatExit.nextAt=0;monitor(player);expect(seatWrites==exWrites+2 && !seatExiting);

        // Someone pulling them out, a carrier or a K9 holding the seat: left alone until that ends.
        const auto exK9=k9;const auto exCarrier=otherCarrier;
        for(int exKind=0;exKind<3;++exKind){
            exSeat();exWrites=seatWrites;
            const auto exHeld=passengerHolds;
            if(exKind==0)subjectHeld=true;
            if(exKind==1)otherCarrier=Ped{31,1};
            if(exKind==2){k9.dog=Ped{77,1};k9.ride.phase=K9Ride::Phase::Aboard;k9.ride.unit=car;k9.ride.seat=prisonerSeat;}
            seatExiting=true;
            for(int exT=0;exT<5;++exT)monitor(player);
            expect(seatWrites==exWrites && passengerHolds==exHeld && exLogs("exit not stopped")==1);
            subjectHeld=false;otherCarrier=exCarrier;k9=exK9;
            monitor(player);expect(seatWrites==exWrites+1 && !seatExiting && stage==Custody::Seated);
        }
        // Another person in the seat is never displaced, whatever the exit reads.
        exSeat();exWrites=seatWrites;
        seatExiting=true;seated=Ped{24,1};monitor(player);
        expect(stage==Custody::Cuffed && seatWrites==exWrites && seated==(Ped{24,1}));

        // Set aside in the middle of an exit: the count goes with that prisoner and comes back with them.
        exSeat();exWrites=seatWrites;
        ignoreSeatWrite=true;seatExiting=true;monitor(player);
        setAside();
        expect(waitingPrisoners.size()==1 && waitingPrisoners.front().exit.stops==1 && !seatExit.since && !seatExit.stops);
        ignoreSeatWrite=false;waitingPrisoners.front().exit.nextAt=0;
        monitorWaiting(player,GetTickCount64());
        expect(waitingPrisoners.empty() && suspect==civilian && stage==Custody::Seated && seatWrites==exWrites+2 && seatExit.stops==2);

        // 0.8.1: a street prisoner is claimed for the ride, set aside or not, and let go once with the seat or custody.
        const bool exClips=testClips;const auto exClaims=subjectClaims,exLetGo=subjectReleases;
        testClips=true;
        exSeat();
        expect(subjectClaims==exClaims+1 && subjectClaimed && seatExit.claimed && releasedWithCustody==civilian);
        setAside();
        expect(subjectClaimed && waitingPrisoners.front().scene==civilian && !releasedWithCustody.valid());
        monitorWaiting(player,GetTickCount64());
        expect(suspect==civilian && stage==Custody::Seated && subjectClaimed && releasedWithCustody==civilian);
        seated=Ped{24,1};monitor(player); // seat lost
        expect(stage==Custody::Cuffed && !subjectClaimed && subjectReleases==exLetGo+1 && !releasedWithCustody.valid());
        exSeat();setAside();
        seated=Ped{24,1};monitorWaiting(player,GetTickCount64()); // seat lost while set aside
        expect(suspect==civilian && stage==Custody::Cuffed && !subjectClaimed && subjectReleases==exLetGo+2 && !releasedWithCustody.valid());
        exSeat();custody(Action::Release,player);
        expect(stage==Custody::None && !subjectClaimed && subjectClaims==exClaims+3 && subjectReleases==exLetGo+3);
        suspect=civilian;officer=player;stage=Custody::Cuffed;
        exSeat();setAside();
        const bool exDead=deadSubject;deadSubject=true;releaseAll();deadSubject=exDead; // died while set aside, then off duty
        expect(waitingPrisoners.empty() && !subjectClaimed && subjectReleases==exLetGo+4);
        testClips=exClips;suspect=civilian;officer=player;stage=Custody::Cuffed;

        // Release while the exit reads true: the ordered exit is issued once and nobody is put back.
        exSeat();exWrites=seatWrites;
        const auto exReleased=passengerExits;
        seatExiting=true;custody(Action::Release,player);monitor(player);
        expect(stage==Custody::None && passengerExits==exReleased+1 && seatWrites==exWrites);
        suspect=civilian;officer=player;stage=Custody::Cuffed;
        // The prisoner no longer exists: let go without a write.
        exSeat();exWrites=seatWrites;
        seatExiting=true;alive=false;monitor(player);alive=true;
        expect(stage==Custody::None && seatWrites==exWrites);
        suspect=civilian;officer=player;stage=Custody::Cuffed;
        exSeat();
        fleetSamples=exLog;
        puts("Seat exit: read before the seat empties, bounded placements, hold after; no-read fallback, grip, carrier, K9, other occupant, set-aside, release and lost handle passed.");
    }
    // The MDT holds the booking subject across a focus change. Losing
    // custody, unlike losing focus, must invalidate that request.
    {
        const auto priorOnline=online,priorDuty=desired.duty,priorBusy=busy;
        const auto priorPending=pending;
        const auto priorIntake=intakeSubject;
        const auto priorCandidates=intakeCandidates;
        const auto priorIdShift=idShift;
        online=desired.duty=true;busy=false;pending.reset();
        WaitingPrisoner passenger{};
        passenger.person=unitDriver;passenger.owner=player;passenger.car=transport;passenger.seat=1;
        waitingPrisoners.push_back(passenger);
        refreshChoices(player,std::optional<Entity>(Entity{}),shift,true);
        expect(intakeSubject==civilian && submitBooking(Action::Book,unitDriver,form).empty() &&
               pending && pending->target==unitDriver && stage==Custody::Seated);
        pending.reset();busy=false;
        waitingPrisoners.pop_back();
        refreshChoices(player,std::optional<Entity>(Entity{}),shift,true);
        expect(!submitBooking(Action::Book,unitDriver,form).empty() && !pending);
        online=priorOnline;desired.duty=priorDuty;busy=priorBusy;pending=priorPending;
        intakeCandidates=priorCandidates;intakeSubject=priorIntake;idShift=priorIdShift;
    }
    // The seated prisoner reads attached and carry-busy. A real carrier or grip still blocks.
    foreignAttach=true;liftState=2;
    const auto spCases=bookingDb.query("SELECT id FROM cases").size();
    const auto spCarrier=otherCarrier;otherCarrier=Ped{31,1};
    expect(act(bookRequest,player)==L"Wait for the subject to be put down before booking." && !booked && stage==Custody::Seated);
    expect(std::any_of(fleetSamples.begin(),fleetSamples.end(),[](const auto& line){
        return line.find("Custody / booking refused / ")==0 && line.find("carrier 1 / seated 1")!=std::string::npos;
    }));
    otherCarrier=spCarrier;
    subjectHeld=true;
    expect(act(bookRequest,player)==L"Wait for the subject to be put down before booking." && !booked);
    subjectHeld=false;
    // The slot briefly reads empty while the officer and prisoner are still in the same transport.
    const auto spFormerCar=officerCar;
    officerCar=transport;seated={};seatTransition=true;
    expect(seatedPrisoner(civilian) && !movedByOther(civilian));
    expect(bookingDb.query("SELECT id FROM cases").size()==spCases);
    const auto spBookWrites=seatWrites;
    seatExiting=true; // getting out as they are booked: custody has ended, so nobody is put back
    expect(act(bookRequest,player)==L"Prisoner booked. Charges and hearing dates are in the MDT.");
    monitor(player); expect(seatWrites==spBookWrites); seatExiting=false;
    officerCar=spFormerCar;seatTransition=false;
    expect(booked && !alive && stage==Custody::None && !suspect.valid() && !transport.valid());
    expect(takeBooking().has_value() && !takeBooking());
    expect(bookingDb.query("SELECT id FROM cases").size()==spCases+2);
    // No duplicate: nothing left to book.
    booked=false;
    expect(act(bookRequest,player)!=L"Prisoner booked. Charges and hearing dates are in the MDT." && !booked && !takeBooking());
    expect(bookingDb.query("SELECT id FROM cases").size()==spCases+2);
    foreignAttach=false;liftState=0;
    {
        // 0.8.0: two prisoners in the patrol car at intake. Focus on the retained one published them as the
        // target with no Book choice, so neither prisoner could be booked from the prompt or the wheel.
        const auto jiOnline=online,jiDuty=desired.duty,jiBusy=busy,jiAlive=alive,jiAccepts=intakeAccepts;
        const auto jiPending=pending;const auto jiWheel=wheelState;const auto jiIdShift=idShift;
        const auto jiId=idSubject,jiLit=highlighted,jiIntake=intakeSubject;const auto jiLitCar=highlightedCar;
        const auto jiAim=aimOptions;const auto jiCandidates=intakeCandidates;
        const auto jiMe=officerPosition,jiThem=followerPosition;const auto jiCar=officerCar;
        const auto jiOccupied=occupied;const auto jiSeated=seated;const auto jiCarrier=otherCarrier;
        online=desired.duty=true;busy=false;pending.reset();
        alive=true;booked=false;cuffs=true;intakeAccepts=true;otherCarrier={};
        officerPosition=followerPosition={};officerCar=car;occupied=1;seated=unitDriver;
        reset();
        {
            // Two seated: the key takes out one, then the other, and never puts the first one back in.
            suspect=unitDriver;officer=player;stage=Custody::Seated;transport=car;prisonerSeat=1;
            WaitingPrisoner twIn{};twIn.person=civilian;twIn.owner=player;twIn.car=car;twIn.seat=2;
            waitingPrisoners.push_back(twIn);
            const auto twWrites=seatWrites;
            expect(custody(Action::Seat,player)==L"Prisoner stepping out." && suspect==unitDriver && stage==Custody::Cuffed);
            officerPosition=followerPosition={1.f,0,0,0}; // now at the other prisoner's door
            expect(contextFor(player,Entity{}).target==civilian && contextFor(player,Entity{}).mask==(TakeOutPrompt|BookPrompt));
            expect(custody(Action::Seat,player)==L"Prisoner stepping out." && suspect==civilian && stage==Custody::Cuffed && !transport.valid());
            expect(waitingPrisoners.size()==1 && waitingPrisoners[0].person==unitDriver && !waitingPrisoners[0].car.valid() && seatWrites==twWrites);
            waitingPrisoners.clear();reset();officerPosition=followerPosition={};
        }
        suspect=unitDriver;officer=player;stage=Custody::Seated;transport=car;prisonerSeat=1;
        WaitingPrisoner jiKept{};
        jiKept.person=civilian;jiKept.owner=player;jiKept.car=car;jiKept.seat=2;
        waitingPrisoners.push_back(jiKept);
        wheelState={shift,true};
        auto jiFocus=[&](Ped who){refreshChoices(player,std::optional<Entity>(who),shift,true);};
        jiFocus(civilian);
        expect(highlighted==civilian && bookingSubject()==civilian && aimOptions==(BookPrompt|TakeOutPrompt));
        const auto jiShown=wheelContext();
        expect(jiShown.mode==WheelMode::Custody && jiShown.can(Action::Book) && jiShown.person.ped==civilian);
        // Focus elsewhere names the active prisoner, never the one shown before.
        jiFocus({});
        expect(highlighted==unitDriver && bookingSubject()==unitDriver && aimOptions==BookPrompt);
        // Looking and cancelling sends nothing and moves nobody.
        expect(!pending && suspect==unitDriver && waitingFor(civilian) && !currentIntake.filed);
        // Focus reach (7 m) is met, but the prisoner is outside the 12 m intake area.
        officerPosition={6.f,0,0,0};followerPosition={12.5f,0,0,0};
        jiFocus(civilian);
        expect(highlighted==civilian && !aimOptions);
        officerPosition=followerPosition={};
        jiFocus(civilian);

        const auto jiCases=bookingDb.query("SELECT id FROM cases").size();
        auto jiCount=[&]{return bookingDb.query("SELECT id FROM cases").size();};
        auto jiBook=[&](const BookingForm& chosen){
            expect(submitBooking(Action::Book,civilian,chosen).empty() && pending && pending->target==civilian);
            const auto request=*pending;
            pending.reset();busy=false;
            return act(request,player);
        };
        // The exact retained prisoner is selected. A real carrier still blocks, before anything is filed.
        otherCarrier=Ped{31,1};
        expect(jiBook(form)==L"Wait for the subject to be put down before booking." && jiCount()==jiCases);
        otherCarrier={};
        expect(suspect==civilian && stage==Custody::Seated && prisonerSeat==2 &&
               waitingFor(unitDriver) && waitingFor(unitDriver)->car==car && waitingFor(unitDriver)->seat==1);
        // The second of two charges fails to write: neither stays, and the prisoner is kept.
        bookingDb.query(("CREATE TEMP TRIGGER ji_refuse BEFORE INSERT ON cases WHEN (SELECT count(*) FROM cases)>"+
                         std::to_string(jiCases)+" BEGIN SELECT RAISE(ABORT,'refused'); END").c_str());
        expect(jiBook(form)==L"MDT could not file charges. Intake paused; subject retained.");
        bookingDb.query("DROP TRIGGER ji_refuse");
        expect(jiCount()==jiCases && !currentIntake.filed && alive && suspect==civilian && !takeBooking());
        // Filed, but the game keeps the ped: retained, no receipt, and other charges are refused.
        intakeAccepts=false;
        expect(jiBook(form)==L"Charges filed. Intake transfer unconfirmed; retry with the same charges.");
        expect(jiCount()==jiCases+2 && currentIntake.filed && suspect==civilian && stage==Custody::Seated && !takeBooking());
        auto jiOther=form;jiOther.charges=1u<<3;
        expect(jiBook(jiOther)==L"Charges already filed. Retry the original booking." && jiCount()==jiCases+2);
        // Switching prisoners keeps the filed record with its own person. The retry files nothing more.
        expect(selectPrisoner(unitDriver,player) && !currentIntake.filed && waitingFor(civilian)->intake.filed);
        jiFocus(civilian);
        expect(aimOptions==(BookPrompt|TakeOutPrompt) && bookingSubject()==civilian);
        intakeAccepts=true;
        expect(jiBook(form)==L"Prisoner booked. Charges and hearing dates are in the MDT.");
        expect(booked && jiCount()==jiCases+2 && takeBooking().has_value() && !takeBooking());
        // The other prisoner keeps the seat and becomes the active one, with an unfiled intake.
        expect(stage==Custody::None && waitingPrisoners.size()==1);
        monitorWaiting(player,GetTickCount64());
        expect(waitingPrisoners.empty() && suspect==unitDriver && stage==Custody::Seated && transport==car &&
               prisonerSeat==1 && !currentIntake.filed);
        // A form still open on the booked person is refused, not redirected.
        jiFocus({});
        expect(!submitBooking(Action::Book,civilian,form).empty() && !pending && bookingSubject()==unitDriver);

        // One prisoner was left cuffed at the scene, the other rode along: at the jail nobody has to be aimed at to book them.
        reset();waitingPrisoners.clear();
        alive=true;booked=false;
        const auto jiClips=testClips;const auto jiFar=bystanderAt;
        testClips=true;bystanderAt={500.f,0,0,0};
        suspect=unitDriver;officer=player;stage=Custody::Cuffed;
        jiKept.person=civilian;jiKept.owner=player;jiKept.car=car;jiKept.seat=2;
        waitingPrisoners.push_back(jiKept);
        officerPosition=followerPosition={};
        jiFocus({});
        expect(highlighted==civilian && bookingSubject()==civilian && aimOptions==BookPrompt);
        expect(prisonerInCar);
        officerPosition={40.f,0,0,0};followerPosition={44.f,0,0,0};
        jiFocus({});
        expect(highlighted==unitDriver && !aimOptions);
        officerPosition=followerPosition={};
        waitingPrisoners.clear();testClips=jiClips;bystanderAt=jiFar;
        jiFocus({});expect(!prisonerInCar); // the one cuffed at the scene is not riding
        // The active prisoner: officer 5 m from the point, prisoner 13 m from it. custody() refuses that, so no form.
        reset();
        alive=true;booked=false;
        suspect=civilian;officer=player;stage=Custody::Seated;transport=car;prisonerSeat=2;
        officerPosition={5.f,0,0,0};followerPosition={13.f,0,0,0};
        jiFocus({});
        expect(highlighted==civilian && !(aimOptions&BookPrompt));
        expect(prisonerInCar);
        officerPosition={60.f,0,0,0};jiFocus({});expect(!prisonerInCar); // left in a parked car
        officerPosition={5.f,0,0,0};
        followerPosition={11.f,0,0,0};
        jiFocus({});
        expect(highlighted==civilian && (aimOptions&BookPrompt));

        // Escorting one prisoner to intake past the retained one: nobody else can be selected, so the
        // escorted prisoner keeps Book and Stop escort.
        reset();
        officerPosition=followerPosition={};officerCar={};
        suspect=civilian;officer=player;stage=Custody::Dragging;
        const auto jiEscort=playerEscort;
        playerEscort={};playerEscort.leader=player;playerEscort.person=civilian;playerEscort.walkingWithPlayer=true;
        jiKept.person=unitDriver;jiKept.seat=1;
        waitingPrisoners.push_back(jiKept);
        jiFocus(unitDriver);
        expect(highlighted==civilian && bookingSubject()==civilian &&
               (aimOptions&(BookPrompt|StopEscortPrompt))==(BookPrompt|StopEscortPrompt));
        {
            // 0.8.0 R9: Book and Seat end the escort, which had already cleared the standing hold. When the next
            // step then failed, the cuffed prisoner was left with no hold at all.
            static const auto ehCall=vh::runtime.call;
            static int ehStands=0;
            vh::runtime.call=[]()->uint64_t*{
                if(current==0x126CE6A66E641EC1ull && args.at(0)==civilian.a)++ehStands;
                return ehCall();
            };
            const auto ehWait=vh::runtime.wait;
            const auto ehDriven=lastDrivenCar;
            const bool ehBlocked=reactionBlocked,ehKeeping=keepingCivilian;
            auto ehBegin=[&]{
                reset();playerEscort={};
                alive=true;booked=false;cuffs=true;intakeAccepts=true;
                officerPosition=followerPosition={};officerCar={};occupied=-2;seated={};
                suspect=civilian;officer=player;stage=Custody::Cuffed;
                expect(beginEscort(player) && stage==Custody::Dragging && !cuffedHold.check);
                ehStands=0;
                jiFocus({});
            };
            // The retained prisoner keeps their seat and an unfiled intake throughout.
            auto ehOther=[&]{
                return waitingPrisoners.size()==1 && waitingPrisoners.front().person==unitDriver &&
                       waitingPrisoners.front().car==car && waitingPrisoners.front().seat==1 &&
                       !waitingPrisoners.front().hold.check && !waitingPrisoners.front().intake.filed;
            };
            auto ehHeld=[&]{
                return stage==Custody::Cuffed && suspect==civilian && !playerEscort.person.valid() &&
                       cuffedHold.check && cuffedHold.refresh && ehStands==1 && reactionBlocked && keepingCivilian;
            };
            const auto ehCases=jiCount();
            // The charges cannot be saved.
            ehBegin();
            bookingDb.query("CREATE TEMP TRIGGER eh_refuse BEFORE INSERT ON cases BEGIN SELECT RAISE(ABORT,'refused'); END");
            const auto ehRefused=jiBook(form);
            bookingDb.query("DROP TRIGGER eh_refuse");
            expect(ehRefused==L"MDT could not file charges. Intake paused; subject retained.");
            expect(jiCount()==ehCases && !currentIntake.filed && alive && !takeBooking());
            expect(ehHeld() && ehOther());
            // Filed, but the game keeps the ped. The retry then books them and files nothing more.
            ehBegin();
            intakeAccepts=false;
            expect(jiBook(form)==L"Charges filed. Intake transfer unconfirmed; retry with the same charges.");
            expect(jiCount()==ehCases+2 && currentIntake.filed && !takeBooking());
            expect(ehHeld() && ehOther());
            intakeAccepts=true;
            expect(jiBook(form)==L"Prisoner booked. Charges and hearing dates are in the MDT.");
            expect(booked && jiCount()==ehCases+2 && takeBooking().has_value() && !takeBooking());
            expect(stage==Custody::None && !cuffedHold.check && ehOther());
            // Booked straight from the escort: nothing is left behind.
            ehBegin();
            expect(jiBook(form)==L"Prisoner booked. Charges and hearing dates are in the MDT.");
            expect(booked && jiCount()==ehCases+4 && takeBooking().has_value() && !takeBooking());
            expect(stage==Custody::None && !suspect.valid() && !playerEscort.person.valid() && !cuffedHold.check && ehOther());

            // Seat: the door closes and the prisoner is out of escort reach, so the escort cannot resume.
            const auto ehSeats=seatWrites;
            ehBegin();lastDrivenCar=car;
            vh::runtime.wait=[](DWORD){seatTransition=true;followerPosition.x=3.5f;};
            expect(custody(Action::Seat,player)==L"Passenger placement unconfirmed. Check the subject.");
            seatTransition=false;
            expect(stage==Custody::Cuffed && !playerEscort.person.valid() && seatWrites==ehSeats);
            expect(cuffedHold.check && !cuffedHold.refresh && !ehStands);
            holdCuffedSubject(cuffedHold.check);
            expect(ehHeld() && ehOther());
            // Gripped as the escort ends: held once the grip is gone, never while it lasts.
            for(const bool ehStays:{false,true}){
                ehBegin();
                vh::runtime.wait=[](DWORD){subjectHeld=true;};
                expect(custody(Action::Seat,player)==L"Subject is still being moved." && cuffedHold.check && !ehStands);
                subjectHeld=ehStays;
                holdCuffedSubject(cuffedHold.check);
                expect(ehStays?(!cuffedHold.check && !ehStands):ehHeld());
                subjectHeld=false;
            }
            // Within reach the escort resumes and owns them again. A seated prisoner has no standing hold.
            ehBegin();
            vh::runtime.wait=[](DWORD){seatTransition=true;};
            expect(custody(Action::Seat,player)==L"Passenger seat unavailable. Escort resumed.");
            seatTransition=false;
            expect(stage==Custody::Dragging && playerEscort.active(player,civilian) && !cuffedHold.check && !ehStands);
            ehBegin();
            vh::runtime.wait=ehWait;
            custody(Action::Seat,player);
            expect(stage==Custody::Seated && prisonerSeat==2 && !cuffedHold.check && !ehStands && ehOther());

            lastDrivenCar=ehDriven;reactionBlocked=ehBlocked;keepingCivilian=ehKeeping;
            vh::runtime.call=ehCall;
            puts("Escort handoff: refused booking, unconfirmed intake and failed seating keep the prisoner held; success and the retained prisoner unchanged.");
        }
        waitingPrisoners.clear();playerEscort=jiEscort;
        reset();

        online=jiOnline;desired.duty=jiDuty;busy=jiBusy;alive=jiAlive;booked=false;intakeAccepts=jiAccepts;
        pending=jiPending;wheelState=jiWheel;idShift=jiIdShift;idSubject=jiId;highlighted=jiLit;intakeSubject=jiIntake;
        highlightedCar=jiLitCar;aimOptions=jiAim;intakeCandidates=jiCandidates;
        officerPosition=jiMe;followerPosition=jiThem;officerCar=jiCar;occupied=jiOccupied;seated=jiSeated;otherCarrier=jiCarrier;
        puts("Jail intake: retained and escorted prisoner choices, reach, carrier, atomic filing, retry and second prisoner passed.");
    }
    puts("Seated prisoner: hold renewed per driver change, reserved transients with the same passenger returning cost "
         "no reclaim or write (active and waiting, also at the limit), three reclaims then release, ignored writes charged once, reserved-throughout times out, booked from the seat while reading attached; carrier and grip still refused.");
}
