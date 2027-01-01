// 0.8.0 radio wheel backend, inside patrol.cpp's anonymous namespace after roadblock.inc.
// The script fiber publishes WheelState with each 180 ms field sample (beside guard.sample, on its
// cached vehicle list). The radio reads a snapshot under gate and sends one displayed sector with the
// targets it pinned. Each action goes through its existing request path and handler.
struct WheelState {
    unsigned generation=0;
    bool onFoot=false,driving=false;
    Vehicle stopCar{},plateCar{},chaseCar{};
    Vehicle stopPlate{}; // the stop car when act()'s reach rules allow reading it (ahead, or parked within 6 m)
    Ped stopDriver{},chasePerson{};
    bool stopPursuit=false,stopInspect=false;
    Ped held{}; // wheelPrisoner: the sole cuffed prisoner in reach with nobody else focused
    Action job=Action::Release; // the ticket or evidence step within reach on foot
    bool stopMove=false; // TrafficStop::canFindNewSpot: the parked driver can be sent to another spot
};
WheelState wheelState; // under gate

// Script fiber only. plateAhead is the car ahead when this sample's field hint already scanned for it.
WheelState wheelSnapshot(Ped me,unsigned generation,std::optional<Vehicle> plateAhead={}){
    WheelState w{generation};
    if(!exists(me) || IS_PED_DEAD_OR_DYING(me,FALSE))return w;
    const auto using_=GET_VEHICLE_PED_IS_USING(me,FALSE);
    w.onFoot=IS_PED_ON_FOOT(me) && !using_.valid();
    w.driving=exists(using_) && GET_PED_IN_VEHICLE_SEAT(using_,-1)==me;
    if(trafficStop.driver.valid() && trafficStop.generation==generation){
        w.stopCar=trafficStop.vehicle;w.stopDriver=trafficStop.driver;
        w.stopPursuit=trafficStop.pursuit;w.stopInspect=trafficStop.canInspectVehicle(me);
        // A missing interface hides this one choice, never the rest of the wheel.
        try{w.stopMove=!w.stopPursuit && trafficStop.canFindNewSpot(me);}catch(const vh::Missing&){w.stopMove=false;}
    }
    // act()'s RadioPlate order: the car directly ahead, else the parked stop within 6 m.
    w.plateCar=plateAhead?*plateAhead:TrafficStop::aheadOf(me,false,false).car;
    const bool stopNear=trafficStop.parked && exists(trafficStop.vehicle) && closeTo(me,trafficStop.vehicle,6.f);
    if(!w.plateCar.valid() && stopNear)w.plateCar=trafficStop.vehicle;
    // The stop wheel reads only the stop car, under the same reach, whatever else is ahead.
    if(w.stopCar.valid() && (w.plateCar==w.stopCar || stopNear))w.stopPlate=w.stopCar;
    // Roadblock::request's own target.
    if(patrolIntel.generation==generation){w.chaseCar=patrolIntel.chase.car;w.chasePerson=patrolIntel.chase.person;}
    if(w.onFoot)w.held=wheelPrisoner(me);
    if(w.onFoot)w.job=fieldJob(me);
    return w;
}

FieldHint talkFocusLocked(); // patrol.cpp, beside talkFocus()
WheelContext wheelContextLocked(){
    WheelContext c{};
    const auto& w=wheelState;
    if(!online || !desired.duty || w.generation!=shift)return c;
    c.generation=shift;
    c.mdc=mdcSeat.load();
    const bool idle=!busy; // assistance may queue; anything else waits for the current action
    auto add=[&](Action a,bool ok){if(ok)c.enabled|=1u<<c.count;c.sectors[c.count++]=a;};
    const FieldHint field=currentFieldHint.generation==shift && currentFieldHint.label?currentFieldHint:FieldHint{};
    auto pin=[&](Action a){
        if(field.action!=a || !field.ped.valid())return false;
        c.field=field;return true;
    };
    auto addTalk=[&]{const auto who=talkFocusLocked();c.talk=who;add(Action::Talk,idle && who.ped.valid());};
    unsigned custodyMask=idShift==shift && highlighted.valid()?aimOptions:0u;
    // Beside the sole prisoner without aim: the wheel offers what aiming at them would. aimOptions itself is
    // unchanged for the native rows, a running stop keeps its own wheel, and custody() checks again.
    if(idShift==shift && w.onFoot && !w.stopCar.valid() && w.held.valid() && highlighted==w.held &&
       !(custodyMask&StopEscortPrompt))custodyMask|=EscortPrompt|SearchPrompt;
    const bool atIntake=(custodyMask&BookPrompt) && highlighted==intakeSubject;
    const bool handling=w.onFoot && (custodyMask&(EscortPrompt|StopEscortPrompt|RearLeftPrompt|RearRightPrompt|FrontPrompt|TakeOutPrompt));
    if(atIntake || (handling && !w.stopPursuit && !w.chaseCar.valid())){
        // The same subject and mask as the field prompt. Never select a different passenger by proximity.
        c.mode=WheelMode::Custody;
        c.person={custodyMask,highlighted,highlightedCar};
        add(Action::Book,idle && atIntake);
        add(Action::AskID,idle && w.onFoot && !atIntake);
        add(Action::Search,idle && (custodyMask&SearchPrompt));
        add(Action::Drag,idle && (custodyMask&flagsFor(Action::Drag)));
        add(Action::Seat,idle && (custodyMask&flagsFor(Action::Seat)));
        add(Action::RequestGround,true);
        add(Action::RequestEMS,pin(Action::RequestEMS));
        addTalk();
    }else if(w.stopPursuit || w.chaseCar.valid()){
        c.mode=WheelMode::Pursuit;c.car=w.chaseCar;c.driver=w.chasePerson;
        add(Action::Roadblock,w.chaseCar.valid() && w.chasePerson.valid());
        add(Action::RequestGround,true);
        add(Action::RequestAir,true);
    }else if(w.stopCar.valid()){
        c.mode=WheelMode::TrafficStop;c.car=w.stopCar;c.driver=w.stopDriver;c.plate=w.stopPlate;c.tow=confirmedTowMark;
        c.inCar=w.driving;
        // The "Driver" sector: only this stop's driver at this stop's car, never a passenger or bystander.
        // Out of the car too: standing, frozen or cuffed beside the officer.
        const bool ask=field.ped==w.stopDriver && (field.car==w.stopCar || !field.car.valid()) && pin(Action::AskID);
        const bool beside=!ask && w.onFoot && (!field.ped.valid() || field.ped==w.stopDriver) && ((w.held.valid() && w.held==w.stopDriver) ||
            ((custodyMask&CuffPrompt) && highlighted==w.stopDriver && !highlightedCar.valid()));
        if(beside)c.person={custodyMask,w.stopDriver,{}};
        add(Action::AskID,idle && (ask || beside));
        add(Action::DriverOut,idle && w.stopInspect);
        add(Action::SearchVehicle,idle && w.stopInspect);
        add(Action::Tow,c.tow.valid());
        add(Action::EndTrafficStop,idle);
        add(Action::RequestGround,true);
        add(Action::RadioPlate,idle && c.plate.valid());
        if(w.stopMove)add(Action::FindNewSpot,idle); // absent, not muted, while the stop cannot be moved
        addTalk();
    }else if(w.driving){
        c.mode=WheelMode::Driving;c.plate=w.plateCar;
        const bool pullOver=pin(Action::TrafficStop);
        add(Action::TrafficStop,idle && pullOver);
        add(Action::RadioPlate,idle && c.plate.valid());
        add(Action::RequestGround,true);
        add(Action::RequestAir,true);
        add(Action::ToggleRadar,idle && radarDriver.valid());
        add(Action::LockRadar,idle && currentLidar.has_value());
    }else if(w.onFoot){
        c.mode=WheelMode::OnFoot;
        if(idShift==shift)c.person={aimOptions,highlighted,highlightedCar};
        const unsigned m=idle && c.person.ped.valid()?c.person.mask:0u;
        const bool ask=pin(Action::AskID),ems=!ask && pin(Action::RequestEMS);
        add(Action::AskID,idle && ask);
        add(Action::Freeze,(m&FreezePrompt)!=0);
        // Cuff only for the person under this freeze (FrozenPrompt); act() checks frozenNow again.
        add(Action::Cuff,(m&CuffPrompt) && (m&FrozenPrompt));
        add(Action::Search,(m&SearchPrompt)!=0);
        add(Action::Drag,(m&flagsFor(Action::Drag))!=0);
        add(Action::Seat,(m&flagsFor(Action::Seat))!=0);
        add(Action::RequestGround,true);
        add(Action::RequestEMS,ems);
        addTalk();
    }
    if(c.mode!=WheelMode::None && w.onFoot && w.job!=Action::Release){c.job=w.job;c.mdc=false;add(w.job,idle);} // beside a motorcycle too: the step at hand first
    else if((c.mode==WheelMode::OnFoot || c.mode==WheelMode::TrafficStop) && w.onFoot && !c.mdc){c.job=Action::Partner;c.partner=partnerOut;add(Action::Partner,idle);}
    return c;
}

// The displayed sector as a request, or nothing when the shift, mode, eligibility or that
// action's pinned target no longer matches what the script published.
std::optional<Request> wheelRequestLocked(Action action,const WheelContext& shown){
    const auto live=wheelContextLocked();
    // Backup has no target and EMS compares its own patient below: neither depends on the prisoner's prompt.
    const bool anyAim=action==Action::RequestGround || action==Action::RequestEMS;
    if(shown.generation!=shift || live.generation!=shift || !(anyAim?sameWheel(shown,live):shown.mode==live.mode) ||
       !shown.can(action) || !live.can(action))return std::nullopt;
    // Stop sectors that read the driver or plate belong to the stop shown; a replaced stop is refused.
    const bool stopPinned=live.mode==WheelMode::TrafficStop && (action==Action::AskID || action==Action::RadioPlate);
    if(stopPinned && (shown.car!=live.car || shown.driver!=live.driver))return std::nullopt;
    Request r{action,0,shift};
    r.fromWheel=true;
    switch(action){
        case Action::Talk:return std::nullopt; // the radio opens the conversation itself, as H does.
        case Action::Book:return std::nullopt; // MDT form only. Never queue an empty booking from the wheel.
        case Action::AskID: case Action::TrafficStop: case Action::RequestEMS: {
            if(action==Action::AskID && (live.mode==WheelMode::Custody || (live.mode==WheelMode::TrafficStop && live.person.ped.valid()))){ // the person shown; askID() checks reach
                if(shown.person.ped!=live.person.ped)return std::nullopt;
                r.target=live.person.ped;
                break;
            }
            const auto& a=shown.field;const auto& b=live.field;
            if(a.action!=b.action || a.ped!=b.ped || a.car!=b.car || a.generation!=b.generation)return std::nullopt;
            // sendField's request: act() resolves the field again and compares both handles.
            r.target=b.ped;r.doorCar=b.car;r.aimed=true;r.fromField=true;
            break;
        }
        case Action::Freeze: case Action::Cuff: case Action::Search: case Action::Drag: case Action::Seat: {
            const auto& a=shown.person;const auto& b=live.person;
            if(a.mask!=b.mask || a.ped!=b.ped || a.car!=b.car)return std::nullopt;
            // sendTarget's request; custody() rechecks the live focus. Cuff also takes the frozen-now guard.
            r.key=(b.mask&FrontPrompt)?0u:(b.mask&RearLeftPrompt)?1u:2u;
            r.target=b.ped;r.doorCar=b.car;r.aimed=true;r.fromFocus=action==Action::Cuff;
            break;
        }
        case Action::DriverOut: case Action::SearchVehicle: case Action::EndTrafficStop: case Action::Roadblock:
        case Action::FindNewSpot:
            if(shown.car!=live.car || shown.driver!=live.driver)return std::nullopt;
            r.target=live.driver;r.doorCar=live.car; // rechecked by wheelStale before the handler runs
            break;
        case Action::RadioPlate:
            if(shown.plate!=live.plate)return std::nullopt;
            r.doorCar=live.plate; // act() compares its own target
            if(stopPinned)r.target=live.driver; // marks a stop read for act() and wheelStale
            break;
        case Action::ToggleRadar:
            r.doorCar=radarDriver;
            break;
        case Action::Tow:
            if(shown.tow!=live.tow)return std::nullopt;
            r.doorCar=live.tow; // RecoveryUnit pins and revalidates this vehicle
            break;
        default: break; // RequestGround, RequestAir: no target
    }
    return r;
}

// Execution-time pin for wheel actions whose handlers act on whatever stop or chase is current.
const wchar_t* wheelStale(const Request& r){
    if(!r.fromWheel)return nullptr;
    switch(r.action){
        // Only the stop wheel sends AskID with a car or RadioPlate with a driver.
        case Action::AskID: if(!r.doorCar.valid())return nullptr; [[fallthrough]];
        case Action::RadioPlate: if(!r.target.valid())return nullptr; [[fallthrough]];
        case Action::DriverOut: case Action::SearchVehicle: case Action::EndTrafficStop:
            return !r.doorCar.valid() || trafficStop.vehicle!=r.doorCar || trafficStop.driver!=r.target ||
                trafficStop.generation!=r.shift?L"Traffic stop changed. Open the wheel again.":nullptr;
        case Action::FindNewSpot: // from the wheel or the radio menu
            return !r.doorCar.valid() || trafficStop.vehicle!=r.doorCar || trafficStop.driver!=r.target ||
                trafficStop.generation!=r.shift?L"Traffic stop changed. No vehicle was moved.":nullptr;
        case Action::Roadblock:
            return !r.doorCar.valid() || patrolIntel.generation!=r.shift || patrolIntel.chase.car!=r.doorCar ||
                patrolIntel.chase.person!=r.target?L"Pursuit target changed. Open the wheel again.":nullptr;
        default: return nullptr;
    }
}
