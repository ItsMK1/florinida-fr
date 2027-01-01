// 0.8.0 radio wheel backend (patrol/menu-input.hpp, patrol/radial.inc). Deterministic: the published
// state is written directly, as the script fiber does under gate. Everything touched is restored.
{
    // Pad sample on both hosts: connected sticks and triggers; stale and missing pads read disconnected.
    {
        static XINPUT_GAMEPAD whFake{};
        static BOOL whPadUp=TRUE;
        static unsigned whBlocks=0;
        menuInput::Page whPage{};
        menuInput::Adapter whPad{};
        whPad.read=[](XINPUT_GAMEPAD* out)->BOOL{if(whPadUp)*out=whFake;return whPadUp;};
        whPad.block=[](uint32_t mask){expect(mask==2);++whBlocks;};
        whFake.wButtons=XINPUT_GAMEPAD_A;whFake.sThumbLX=-20000;whFake.sThumbRY=12000;whFake.bLeftTrigger=200;
        menuInput::wheelHold(0);
        whPad.poll(whPage,5000);
        auto whSample=menuInput::sample(5100);
        expect(whSample.connected && whSample.pad.wButtons==XINPUT_GAMEPAD_A && whSample.pad.sThumbLX==-20000 &&
               whSample.pad.sThumbRY==12000 && whSample.pad.bLeftTrigger==200);
        expect(menuInput::sample(4990).connected);   // a reader tick trailing the script's is fresh
        expect(!menuInput::sample(5500).connected);  // stale after 500 ms
        expect(whBlocks==0);                         // without a wheel: nothing blocked
        whPadUp=FALSE;whPad.poll(whPage,5600);
        whSample=menuInput::sample(5600);
        expect(!whSample.connected && whSample.pad.wButtons==0 && whSample.pad.sThumbLX==0);
        menuInput::Adapter whMissing{};whMissing.poll(whPage,5700);
        expect(!menuInput::sample(5700).connected && whBlocks==0);
        // The wheel hold blocks pad navigation per renewal and lapses 500 ms after the last one.
        whPadUp=TRUE;
        menuInput::wheelHold(6000);whPad.poll(whPage,6010);expect(whBlocks==1);
        whPad.poll(whPage,6499);expect(whBlocks==2);
        whPad.poll(whPage,6500);expect(whBlocks==2);
        menuInput::wheelHold(6600);whPad.poll(whPage,6600);expect(whBlocks==3);
        menuInput::wheelHold(0);whPad.poll(whPage,6610);expect(whBlocks==3);
        // The local page: the same button bits as before, closed menu unblocked, plus the wheel hold.
        whPad.poll(whPage,7000);
        expect(whPage.buttons==(1L<<2) && whBlocks==3 && menuInput::sample(7000).connected);
        menuInput::wheelHold(7000);whPad.poll(whPage,7010);expect(whBlocks==4);
        menuInput::wheelHold(0);whPad.poll(whPage,7020);expect(whBlocks==4);
        puts("Wheel pad: connected sticks and triggers, stale and missing pads, wheel-only navigation hold passed.");
    }
    const auto whDesired=desired;const auto whShift=shift;const bool whOnline=online,whBusy=busy;
    const auto whPending=pending;const auto whQueue=assistanceQueue;const auto whProcessing=processing;
    const auto whHint=currentFieldHint;const auto whState=wheelState;const auto whMark=confirmedTowMark;
    const unsigned whAim=aimOptions,whIdShift=idShift;const Ped whHighlighted=highlighted;const Vehicle whHighlightedCar=highlightedCar;
    const Ped whPerson{77,1},whOther{78,1};const Vehicle whCar{79,1},whElse{80,1},whTow{81,1};
    auto whIdle=[&]{pending.reset();processing.reset();assistanceQueue.clear();busy=false;message.clear();};
    whIdle();
    online=true;desired.duty=true;
    const unsigned whOn=shift;
    // Nothing published for this shift yet: no wheel.
    wheelState={whOn+1};
    expect(wheelContext().mode==WheelMode::None);

    // On foot: AskID from the field sample, custody sectors from the same focus choices.
    wheelState={whOn,true};
    currentFieldHint={Action::AskID,whPerson,{},L"Ask this person for ID",whOn};
    idShift=whOn;aimOptions=FreezePrompt|CuffPrompt;highlighted=whPerson;highlightedCar={};
    const auto whFoot=wheelContext();
    expect(whFoot.mode==WheelMode::OnFoot && whFoot.generation==whOn && whFoot.count==10 && whFoot.slot(Action::Talk)==8 &&
           whFoot.job==Action::Partner && whFoot.can(Action::Partner) && !whFoot.partner); // away from a car the MDC slot calls the partner
    expect(whFoot.slot(Action::AskID)==0 && whFoot.slot(Action::RequestEMS)==7 && whFoot.slot(Action::TrafficStop)<0);
    expect(whFoot.can(Action::AskID) && whFoot.can(Action::Freeze) && whFoot.can(Action::RequestGround));
    // CuffPrompt alone means no freeze yet: no wheel Cuff.
    expect(!whFoot.can(Action::Cuff) && !whFoot.can(Action::Search) && !whFoot.can(Action::RequestEMS));
    expect(!sendWheel(Action::Cuff,whFoot) && !pending);
    // Focus moved to another person between open and release: nothing sent, never retargeted.
    highlighted=whOther;
    expect(!sendWheel(Action::Freeze,whFoot) && !pending && result()==L"Wheel target changed. Open the wheel again.");
    highlighted=whPerson;
    expect(sendWheel(Action::Freeze,whFoot) && pending && pending->action==Action::Freeze && pending->target==whPerson &&
           pending->aimed && pending->shift==whOn && pending->fromWheel && !pending->fromField);
    // Busy: person actions wait, backup still queues.
    const auto whBusyFoot=wheelContext();
    expect(!whBusyFoot.can(Action::Freeze) && !whBusyFoot.can(Action::AskID) && whBusyFoot.can(Action::RequestGround));
    expect(sendWheel(Action::RequestGround,whBusyFoot) && assistanceQueue.size()==1 && !assistanceQueue.front().target.valid());
    // Opened while idle, released while busy: the same person is still there, so the reply names the wait.
    message.clear();
    expect(!sendWheel(Action::Freeze,whFoot) && assistanceQueue.size()==1 && result()==L"Finish the current patrol action first.");
    whIdle();
    // AskID takes sendField's request: act() resolves the field again before asking.
    expect(sendWheel(Action::AskID,whFoot) && pending->fromField && pending->target==whPerson && !pending->doorCar.valid());
    whIdle();
    // Cuff only for the person under this freeze; act() checks the freeze again at execution.
    aimOptions=CuffPrompt|SearchPrompt|FrozenPrompt;
    const auto whFrozen=wheelContext();
    expect(whFrozen.can(Action::Cuff) && whFrozen.can(Action::Search) && !whFrozen.can(Action::Freeze));
    expect(sendWheel(Action::Cuff,whFrozen) && pending->fromFocus && pending->target==whPerson);
    expect(!frozenNow(whPerson) && act(*pending,player)==L"Order this person to freeze first.");
    whIdle();
    // EMS pins the injured person from the field sample.
    currentFieldHint={Action::RequestEMS,whPerson,{},L"Call EMS for this person",whOn};
    const auto whHurt=wheelContext();
    expect(whHurt.can(Action::RequestEMS) && !whHurt.can(Action::AskID));
    expect(sendWheel(Action::RequestEMS,whHurt) && pending->target==whPerson && pending->fromField);
    whIdle();
    // A new shift between open and release, then off duty: refused.
    ++shift;wheelState.generation=shift;currentFieldHint.generation=shift;idShift=shift;
    expect(wheelContext().can(Action::RequestEMS) && !sendWheel(Action::RequestEMS,whHurt) && !pending);
    shift=whOn;wheelState.generation=whOn;currentFieldHint.generation=whOn;idShift=whOn;
    desired.duty=false;
    expect(wheelContext().mode==WheelMode::None && !sendWheel(Action::RequestGround,whFoot) && !pending);
    desired.duty=true;message.clear();

    // A seated prisoner's intake prompt takes priority over idle patrol controls.
    const auto intakeBeforeWheel=intakeSubject;
    const unsigned maskBeforeWheel=aimOptions;
    const auto personBeforeWheel=highlighted;
    wheelState={whOn,false,true}; highlighted=intakeSubject=whPerson; aimOptions=BookPrompt;
    const auto intakeWheel=wheelContext();
    expect(intakeWheel.mode==WheelMode::Custody && intakeWheel.can(Action::Book) && intakeWheel.person.ped==whPerson &&
           !intakeWheel.can(Action::TrafficStop) && !sendWheel(Action::Book,intakeWheel) && !pending);
    busy=true;expect(!wheelContext().can(Action::Book));whIdle();
    intakeSubject=whOther;expect(!wheelContext().can(Action::Book));
    intakeSubject=whPerson;wheelState={whOn,true};aimOptions=BookPrompt|EscortPrompt|SearchPrompt;
    expect(wheelContext().can(Action::Book) && wheelContext().can(Action::Drag) && wheelContext().can(Action::Search) && !wheelContext().can(Action::AskID));
    // Away from the jail desk a cuffed prisoner can be asked for ID. The request pins them.
    aimOptions=EscortPrompt|SearchPrompt;
    const auto whAsk=wheelContext();
    expect(whAsk.can(Action::AskID) && sendWheel(Action::AskID,whAsk) && pending && pending->target==whPerson && pending->fromWheel && !pending->fromField);whIdle();
    aimOptions=StopEscortPrompt|RearLeftPrompt;highlightedCar=whCar;
    expect(wheelContext().mode==WheelMode::Custody && wheelContext().can(Action::Seat) && !wheelContext().can(Action::Book));
    // Steering the wheel also turns the camera, so the prisoner's prompt can come or go before release.
    // Backup and the pinned EMS patient still go. Prisoner commands and another patient do not.
    const auto whCustody=wheelContext();
    highlighted={};highlightedCar={};aimOptions=0;
    const auto whUnaimed=wheelContext();
    expect(whUnaimed.mode==WheelMode::OnFoot);
    expect(whCustody.can(Action::Drag) && !sendWheel(Action::Drag,whCustody) && !pending);
    expect(sendWheel(Action::RequestGround,whCustody) && pending && !pending->target.valid());whIdle();
    expect(sendWheel(Action::RequestEMS,whCustody) && pending && pending->target==whPerson);whIdle();
    currentFieldHint.ped=whOther;expect(!sendWheel(Action::RequestEMS,whCustody) && !pending);currentFieldHint.ped=whPerson;
    highlighted=whPerson;highlightedCar=whCar;aimOptions=StopEscortPrompt|RearLeftPrompt;
    expect(sendWheel(Action::RequestGround,whUnaimed) && pending);whIdle();
    highlightedCar={};intakeSubject=intakeBeforeWheel;highlighted=personBeforeWheel;aimOptions=maskBeforeWheel;

    // Driving: pull over is the field sample's car ahead; RadioPlate pins the published plate car.
    wheelState={whOn,false,true};wheelState.plateCar=whCar;
    currentFieldHint={Action::TrafficStop,whPerson,whCar,L"Pull over vehicle ahead",whOn};
    const auto whDrive=wheelContext();
    expect(whDrive.mode==WheelMode::Driving && whDrive.count==6 && (whDrive.enabled&0xFu)==0xFu && whDrive.slot(Action::Freeze)<0);
    currentFieldHint.car=whElse;
    expect(!sendWheel(Action::TrafficStop,whDrive) && !pending);
    currentFieldHint.car=whCar;
    expect(sendWheel(Action::TrafficStop,whDrive) && pending->fromField && pending->target==whPerson && pending->doorCar==whCar);
    whIdle();
    wheelState.plateCar=whElse;
    expect(!sendWheel(Action::RadioPlate,whDrive) && !pending);
    wheelState.plateCar=whCar;
    expect(sendWheel(Action::RadioPlate,whDrive) && pending->doorCar==whCar);
    {
        // Execution never reads a plate other than the pinned car, whatever is ahead now.
        auto whPlate=*pending;whPlate.doorCar=whElse;
        expect(act(whPlate,player).rfind(L"Plate read",0)!=0);
    }
    whIdle();

    // Traffic stop: the published stop pins its car and driver; Tow pins the confirmed mark.
    wheelState={whOn,true};wheelState.stopCar=whCar;wheelState.stopDriver=whPerson;wheelState.stopInspect=true;
    wheelState.plateCar=whElse;wheelState.stopPlate=whCar; // an unrelated car is nearest ahead
    confirmedTowMark=whTow;
    currentFieldHint={Action::AskID,whPerson,whCar,L"Request driver's license",whOn,true};
    const auto whStop=wheelContext();
    expect(whStop.mode==WheelMode::TrafficStop && whStop.count==9 && whStop.slot(Action::Partner)==8 && (whStop.enabled&0x7Fu)==0x7Fu && whStop.plate==whCar);
    expect(sendWheel(Action::AskID,whStop) && pending->doorCar==whCar && pending->target==whPerson && pending->fromField);
    // Execution: AskID for a stop that is not the one running now.
    expect(trafficStop.vehicle!=whCar && act(*pending,player)==L"Traffic stop changed. Open the wheel again.");
    whIdle();
    // Request ID is the stop driver only: a passenger at the window, or a bystander, never fills it.
    currentFieldHint={Action::AskID,whOther,whCar,L"Request passenger ID",whOn};
    expect(!wheelContext().can(Action::AskID));
    currentFieldHint={Action::AskID,whOther,{},L"Ask this person for ID",whOn};
    expect(!wheelContext().can(Action::AskID) && !sendWheel(Action::AskID,whStop) && !pending);
    currentFieldHint={Action::AskID,whPerson,whCar,L"Request driver's license",whOn,true};
    // Out of the car and cuffed beside the officer, the driver can still be asked; another prisoner cannot.
    currentFieldHint={};wheelState.held=whPerson;
    {const auto whAimed=std::exchange(highlighted,Ped{});
    const auto cuffed=wheelContext();
    expect(cuffed.mode==WheelMode::TrafficStop && cuffed.can(Action::AskID) && cuffed.person.ped==whPerson);
    expect(sendWheel(Action::AskID,cuffed) && pending->target==whPerson && !pending->doorCar.valid() && !wheelStale(*pending));
    whIdle();
    wheelState.held=whOther;expect(!wheelContext().can(Action::AskID) && !sendWheel(Action::AskID,cuffed) && !pending);highlighted=whAimed;}
    wheelState.held={};
    currentFieldHint={Action::AskID,whPerson,whCar,L"Request driver's license",whOn,true};
    // Run Plate reads the stop car, not the car ahead, and only while the stop car is in reach.
    expect(sendWheel(Action::RadioPlate,whStop) && pending->doorCar==whCar && pending->target==whPerson);
    expect(act(*pending,player)==L"Traffic stop changed. Open the wheel again.");
    whIdle();
    wheelState.stopPlate={};
    expect(!wheelContext().can(Action::RadioPlate) && !sendWheel(Action::RadioPlate,whStop) && !pending);
    wheelState.stopPlate=whCar;
    // A different stop replaced the shown one between open and release: both refused.
    wheelState.stopCar=whElse;wheelState.stopPlate=whElse;
    currentFieldHint={Action::AskID,whPerson,whElse,L"Request driver's license",whOn,true};
    expect(!sendWheel(Action::AskID,whStop) && !sendWheel(Action::RadioPlate,whStop) && !pending);
    wheelState.stopCar=whCar;wheelState.stopPlate=whCar;
    currentFieldHint={Action::AskID,whPerson,whCar,L"Request driver's license",whOn,true};
    {
        // Manual and driving reads carry no stop pin and keep their own path.
        Request whManual{Action::RadioPlate,0,whOn};whManual.fromWheel=true;whManual.doorCar=whElse;
        expect(!wheelStale(whManual));
        Request whFootAsk{Action::AskID,0,whOn,whOther};whFootAsk.fromWheel=true;
        expect(!wheelStale(whFootAsk));
    }
    whIdle();
    expect(sendWheel(Action::Tow,whStop) && pending->doorCar==whTow);
    whIdle();
    expect(sendWheel(Action::DriverOut,whStop) && pending->target==whPerson && pending->doorCar==whCar);
    // Execution: the pinned stop is not the one running now.
    expect(trafficStop.vehicle!=whCar && act(*pending,player)==L"Traffic stop changed. Open the wheel again.");
    whIdle();
    wheelState.stopDriver=whOther;
    expect(!sendWheel(Action::EndTrafficStop,whStop) && !pending);
    wheelState.stopDriver=whPerson;wheelState.stopInspect=false;
    const auto whAway=wheelContext();
    expect(!whAway.can(Action::DriverOut) && !whAway.can(Action::SearchVehicle) && whAway.can(Action::EndTrafficStop));
    expect(!sendWheel(Action::SearchVehicle,whStop) && !pending);
    {
        // The running stop passes the execution pin; non-wheel requests never see it.
        Request whRunning{Action::EndTrafficStop,0,trafficStop.generation,trafficStop.driver,false,trafficStop.vehicle};
        whRunning.fromWheel=true;
        expect((wheelStale(whRunning)==nullptr)==trafficStop.vehicle.valid());
        whRunning.fromWheel=false;whRunning.doorCar=whElse;
        expect(!wheelStale(whRunning));
    }

    // Pursuit: Roadblock pins Roadblock::request's own chase target.
    wheelState={whOn,false,true};wheelState.chaseCar=whCar;wheelState.chasePerson=whPerson;
    const auto whChase=wheelContext();
    expect(whChase.mode==WheelMode::Pursuit && whChase.count==3 && whChase.enabled==7u);
    wheelState.chaseCar=whElse;
    expect(!sendWheel(Action::Roadblock,whChase) && !pending);
    expect(sendWheel(Action::RequestAir,whChase) && pending->action==Action::RequestAir);
    whIdle();
    wheelState.chaseCar=whCar;
    expect(sendWheel(Action::Roadblock,whChase) && pending->doorCar==whCar && pending->target==whPerson);
    expect(patrolIntel.chase.car!=whCar && act(*pending,player)==L"Pursuit target changed. Open the wheel again.");
    whIdle();
    // The runner left the car: still a pursuit, no spikes.
    wheelState.chaseCar={};wheelState.chasePerson={};wheelState.stopPursuit=true;
    const auto whOnFootChase=wheelContext();
    expect(whOnFootChase.mode==WheelMode::Pursuit && !whOnFootChase.can(Action::Roadblock) && whOnFootChase.can(Action::RequestGround));

    {
        // R10: standing beside a cuffed prisoner without aiming at them. The wheel named a person in reach but left
        // Search and Escort off. Published and executed by the real script-side code; the native choices stay as they were.
        const auto hwStage=stage;const auto hwSuspect=suspect,hwOfficer=officer,hwAimed=aimed,hwSeated=seated,hwDown=down;
        const auto hwMe=officerPosition,hwThem=followerPosition;const auto hwCar=officerCar;const auto hwJail=sites[Jail];
        const auto hwEscort=playerEscort;const auto hwHold=cuffedHold;const auto hwCarry=custodyCarry;
        const auto hwWaiting=waitingPrisoners;const auto hwStops=otherStops;const auto hwCandidates=intakeCandidates;
        const auto hwId=idSubject,hwIntake=intakeSubject,hwChoice=choiceFocus,hwFled=fledSubject,hwCarrier=otherCarrier;
        const auto hwHint=hintFocus,hwCarried=carrierTarget;
        const bool hwAlive=alive,hwCuffs=cuffs,hwWounded=wounded,hwDead=deadSubject,hwAttached=attached,hwForeign=foreignAttach;
        const bool hwGrip=subjectHeld,hwFallen=collapsedOnFoot,hwBlocked=reactionBlocked,hwKeeping=keepingCivilian;
        const int hwOccupied=occupied,hwLift=liftState,hwTask=busyTask;

        waitingPrisoners.clear();otherStops.clear();playerEscort={};cuffedHold={};custodyCarry={};
        sites[Jail].set=false; // no Book choice here
        alive=cuffs=true;wounded=deadSubject=attached=foreignAttach=subjectHeld=collapsedOnFoot=false;
        occupied=-2;liftState=0;busyTask=-1;seated=down=otherCarrier={};carrierTarget={};officerCar={};
        officerPosition={};followerPosition={1.5f,0,0,0};
        suspect=civilian;officer=player;stage=Custody::Cuffed;
        auto hwPublish=[&](Ped hwFocus){
            aimed=hwFocus;
            wheelState=wheelSnapshot(player,shift,std::optional<Vehicle>(Vehicle{}));
            wheelState.stopCar={};wheelState.stopPursuit=false;wheelState.chaseCar={}; // no stop or chase in this case
            refreshChoices(player,std::optional<Entity>(hwFocus),shift,true);
        };
        auto hwOffered=[&]{const auto hwNow=wheelContext();return hwNow.can(Action::Search) || hwNow.can(Action::Drag);};
        const std::wstring hwRefused=L"Target changed or out of reach.";
        constexpr unsigned hwBoth=EscortPrompt|SearchPrompt;

        hwPublish({});
        const auto hwShown=wheelContext();
        expect(hwShown.mode==WheelMode::Custody && hwShown.person.ped==civilian && hwShown.person.mask==hwBoth);
        expect(hwShown.can(Action::Search) && hwShown.can(Action::Drag) && !hwShown.can(Action::Seat) && !hwShown.can(Action::Book));
        // No focus is made up: native rows, keys and any request that is not the wheel's still need aim.
        expect(highlighted==civilian && !aimOptions && !choiceFocus.valid() && !contextFor(player).mask);
        expect(custody(Action::Search,player,civilian,true)==hwRefused && custody(Action::Drag,player,civilian,true)==hwRefused);
        busy=true;expect(!hwOffered());busy=false;
        // A running traffic stop keeps its own wheel.
        wheelState.stopCar=whCar;expect(wheelContext().mode==WheelMode::TrafficStop);wheelState.stopCar={};
        // Search goes to that prisoner. Aiming at them after opening is the same target and choices.
        expect(sendWheel(Action::Search,hwShown) && pending && pending->target==civilian);
        const auto hwSearch=*pending;whIdle();
        expect(act(hwSearch,player).rfind(L"Search ",0)==0 && stage==Custody::Cuffed);
        hwPublish(civilian);
        expect(aimOptions==hwBoth && sendWheel(Action::Drag,hwShown) && pending);
        const auto hwDrag=*pending;whIdle();

        // Someone or something else in focus wins, on the wheel, at release and when the request runs.
        for(const Entity hwElse:{Entity(whOther),Entity(whCar)}){
            hwPublish(hwElse);
            expect(!hwOffered() && !sendWheel(Action::Search,hwShown) && !sendWheel(Action::Drag,hwShown) && !pending);
            expect(act(hwSearch,player)==hwRefused && act(hwDrag,player)==hwRefused && stage==Custody::Cuffed);
        }
        // Walked off, or fell, before release and before the request ran.
        auto hwStale=[&]{
            hwPublish({});
            expect(!hwOffered() && !sendWheel(Action::Search,hwShown) && !pending);whIdle();
            expect(act(hwSearch,player)==hwRefused && act(hwDrag,player)==hwRefused);
            expect(suspect==civilian && !playerEscort.person.valid());
        };
        followerPosition.x=2.6f;hwStale();followerPosition.x=1.5f;
        collapsedOnFoot=true;hwStale();collapsedOnFoot=false;
        subjectHeld=true;hwStale();subjectHeld=false;
        // A second prisoner standing in reach, or a frozen person: aim decides. One in a car seat is no rival.
        WaitingPrisoner hwKept{};hwKept.person=Ped{24,1};hwKept.owner=player;
        waitingPrisoners.push_back(hwKept);hwStale();
        waitingPrisoners.front().car=whCar;waitingPrisoners.front().seat=1;hwPublish({});expect(hwOffered());
        waitingPrisoners.clear();
        FrozenSubject hwFrozen{};hwFrozen.person=Ped{24,1};hwFrozen.owner=player;
        otherStops.push_back(hwFrozen);hwStale();otherStops.clear();
        // Only a finished arrest of this officer's own. Freeze still comes before Cuff.
        for(const auto hwOther:{Custody::None,Custody::Stopped,Custody::Fled,Custody::Arresting,Custody::Dragging,Custody::Seated}){
            stage=hwOther;expect(!wheelPrisoner(player).valid());
        }
        stage=Custody::Cuffed;officer=whOther;expect(!wheelPrisoner(player).valid());officer=player;
        // A request pinned to anyone else never moves to this prisoner.
        aimed={};
        auto hwWrong=hwDrag;hwWrong.target=whOther;
        expect(act(hwWrong,player)==hwRefused && stage==Custody::Cuffed);
        // Escort starts once, without aim.
        expect(act(hwDrag,player)==L"Walking escort requested." && stage==Custody::Dragging && playerEscort.active(player,civilian));

        stage=hwStage;suspect=hwSuspect;officer=hwOfficer;aimed=hwAimed;seated=hwSeated;down=hwDown;
        officerPosition=hwMe;followerPosition=hwThem;officerCar=hwCar;sites[Jail]=hwJail;
        playerEscort=hwEscort;cuffedHold=hwHold;custodyCarry=hwCarry;
        waitingPrisoners=hwWaiting;otherStops=hwStops;intakeCandidates=hwCandidates;
        idSubject=hwId;intakeSubject=hwIntake;choiceFocus=hwChoice;fledSubject=hwFled;otherCarrier=hwCarrier;
        hintFocus=hwHint;carrierTarget=hwCarried;
        alive=hwAlive;cuffs=hwCuffs;wounded=hwWounded;deadSubject=hwDead;attached=hwAttached;foreignAttach=hwForeign;
        subjectHeld=hwGrip;collapsedOnFoot=hwFallen;reactionBlocked=hwBlocked;keepingCivilian=hwKeeping;
        occupied=hwOccupied;liftState=hwLift;busyTask=hwTask;
        whIdle();
        puts("Wheel beside a cuffed prisoner: Search and Escort without aim; other focus, distance, falls, rivals and stale requests refused.");
    }

    desired=whDesired;shift=whShift;online=whOnline;busy=whBusy;pending=whPending;assistanceQueue=whQueue;processing=whProcessing;
    currentFieldHint=whHint;wheelState=whState;confirmedTowMark=whMark;aimOptions=whAim;idShift=whIdShift;
    highlighted=whHighlighted;highlightedCar=whHighlightedCar;message.clear();
    puts("Wheel backend: per-mode sectors, eligibility, release and execution pins, shift and duty guards passed.");
}
