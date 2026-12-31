// Shared by a dispatched pursuit and a driver fleeing a traffic stop.
struct PursuitLocator {
    Ped driver{};
    Vehicle vehicle{};
    static constexpr ULONGLONG keep=5000; // the marker stays this long after the last sighting
    ULONGLONG until=0;
    void start(Ped ped,Vehicle car,ULONGLONG now) { driver=ped; vehicle=car; until=now+keep; }
    void seen(ULONGLONG now) { if(driver.valid())until=now+keep; }
    bool expired(Ped ped,ULONGLONG now) const { return driver.valid() && driver==ped && now>=until; }
};
PursuitLocator buffaloLocator,trafficLocator;
bool chaseMarked(Ped ped){return ped.valid() && (buffaloLocator.driver==ped || trafficLocator.driver==ped);}
bool unitSees(Ped p); // patrol/responders.inc: a backup car or the air unit has them in view

// Out of sight for this long and a driver has escaped. Someone still close by is hiding, not gone.
ULONGLONG escapeAfter(Ped me,Ped driver){return closeTo(me,driver,120.f)?90000:30000;}

struct FootFlight {
    static constexpr uint64_t fleeing=0xC7E07B7D44331FF4ull;
    static bool active(Ped p){return (vh::runtime.exists(fleeing) && vh::invoke<bool>(fleeing,p)) || taskRunning(p,55);}
    static void run(Ped p,Ped me){
        // dirtracermallrobbery 70fa, after the driver actually exits.
        TASK_FLEE_PED(p,me,18,0);
    }
    ULONGLONG next=0;
    Vector3 last{};
    unsigned retries=0;
    bool observed=false;
    void begin(Ped p,Ped me,ULONGLONG now){
        *this={};last=position(p);next=now+3500;
        noteScenario(p,"driver on foot");
        if(!active(p) && !k9Holding(p))run(p,me); // held by the K9: update() sends it after the hold
        fleetSample("Pursuit / driver on foot");
    }
    void update(Ped p,Ped me,ULONGLONG now){
        if(!next || now<next || underOrder(p) || !IS_PED_ON_FOOT(p) || IS_PED_DEAD_OR_DYING(p,FALSE) || IS_PED_CUFFED(p))return;
        next=now+3500;
        const auto at=position(p);
        const bool moving=distance(at,last)>1.5f;
        last=at;
        if(k9Holding(p))return; // stationary on purpose; no retry is spent
        const bool running=active(p);
        if(running && !observed)fleetSample("Pursuit / game reports fleeing on foot");
        observed=running;
        if(moving){retries=0;return;}
        if(running || retries>=2)return;
        ++retries;
        run(p,me);
        fleetSample("Pursuit / inactive stationary runner / retry");
    }
};
struct FlightDrive {
    FootFlight foot;
    bool getaway=false;
    // Swerve around moving traffic, steer around stopped cars, pedestrians and
    // objects, and allow lane changes. The old style also set StopForCars.
    static constexpr int avoidTraffic=4|8|16|32|524288; // No shortcut links through forecourts.
    // Both target variants in 3dbf3026 use this mission-8 style.
    // Keep responder routing independent.
    static constexpr int escapeStyle=0x00100014;
    static constexpr uint64_t estimatedTopSpeed=0x6EAD60F401AD0CBBull;
    static constexpr uint64_t ability=0xFBD03A3C4E6A0057ull,missionType=0x1A12B354ACB51459ull;
    Vehicle threat{},candidate{};
    ULONGLONG candidateSince=0,nextSample=0,nextCheck=0;
    Vector3 progressPoint{};
    ULONGLONG progressAt=0,lastOrder=0;
    bool triedEscape=false;
    // Preserve the script's speed only if the car's handling isn't readable.
    static constexpr float scriptSpeed=40.f;
    float missionSpeed=scriptSpeed;
    static constexpr uint64_t indicator=0x1561A233A564614Aull,brake=0x3B1668EF6E41AE51ull;
    static constexpr uint64_t driveable=0xF09D8C864792D64Eull;
    ULONGLONG disabledSince=0,overturnedSince=0;
    bool takingExit=false;
    ULONGLONG checkExitAt=0;
    unsigned exitRetries=0,otherMissionSamples=0;
    bool repairedGenericTask=false,restartedAtRest=false,trapped=false;
    void requestExit(Ped driver,Vehicle car,ULONGLONG now){
        TASK_LEAVE_VEHICLE(driver,car,0,{},0,0);
        takingExit=true;
        checkExitAt=now+6000;
    }
    uint64_t pendingObservation=0;
    Ped officer{};
    Ped keptDriver{}; // Told to keep the escape task. The owner clears it on release.
    static void keep(Ped ped,bool value) {
        constexpr uint64_t keepTask=0xF043FD1068E2C789ull;
        if(vh::runtime.exists(keepTask))vh::invoke<void>(keepTask,ped,value?TRUE:FALSE);
    }

    static void releaseControls(Vehicle car) {
        if(vh::runtime.exists(brake)) vh::invoke<void>(brake,car,FALSE);
        if(vh::runtime.exists(indicator)) {
            vh::invoke<void>(indicator,car,FALSE,FALSE);
            vh::invoke<void>(indicator,car,TRUE,FALSE);
        }
    }
    // Traffic stops alone inherit an existing civilian drive task. Match its
    // cruise request to the accepted escape mission once, without writing
    // velocity or overriding the native driver's later braking decisions.
    void releaseAmbientCruise(Ped ped) const {
        constexpr uint64_t maximum=0x460F48B9BFB5A556ull;
        constexpr uint64_t desiredCruise=0x82CE26F7A3647B42ull;
        if(vh::runtime.exists(maximum))vh::invoke<void>(maximum,ped,missionSpeed);
        vh::invoke<void>(desiredCruise,ped,missionSpeed);
        fleetSample("Traffic pursuit / initial cruise matched native escape");
    }
    Vehicle currentThreat(Vehicle car) const {
        const auto cruiser=GET_VEHICLE_PED_IS_USING(officer,FALSE);
        return cruiser!=car && exists(cruiser)?cruiser:Vehicle{};
    }
    void orderFlight(Ped ped,Vehicle car,ULONGLONG now) {
        releaseControls(car);
        threat=currentThreat(car);candidateSince=0;
        // Read the suspect vehicle only when issuing an escape task. Let
        // the native driver own throttle, braking and route choice after that.
        const float top=vh::runtime.exists(estimatedTopSpeed)?vh::invoke<float>(estimatedTopSpeed,car):0.f;
        const bool estimated=std::isfinite(top) && top>0.f;
        missionSpeed=estimated?top:scriptSpeed;
        if(threat.valid())
            vh::invoke<void>(0x10C943219A6BD81Full,ped,car,threat,8,missionSpeed,escapeStyle,-1.f,-1.f,TRUE);
        else vh::invoke<void>(0x0EA29A856BABAD72ull,ped,car,officer,8,missionSpeed,escapeStyle,-1.f,-1.f,TRUE);
        lastOrder=now;otherMissionSamples=0;
        char order[160];
        snprintf(order,sizeof(order),"Pursuit / native escape %s / %s %.2f m/s (%.0f mph)",
                 threat.valid()?"70fa / vehicle":"779c / pedestrian",
                 estimated?"vehicle estimate":"script fallback",missionSpeed,missionSpeed*2.23694f);
        fleetSample(order);
    }
    void start(Ped ped,Vehicle car,Ped pursuer,ULONGLONG now,uint64_t evidenceMask) {
        *this={};
        officer=pursuer;pendingObservation=evidenceMask;
        progressPoint=position(car);progressAt=now;nextSample=now+2000;
        keep(ped,true);keptDriver=ped;
        orderFlight(ped,car,now);
        queueUnitEvent(UnitEvent::Pursuit);
    }
    void update(Ped ped,Vehicle car,ULONGLONG now) {
        if(takingExit && now<checkExitAt)return;
        const auto at=position(car);
        const float speed=GET_ENTITY_SPEED(car);
        if(!std::isfinite(speed)) return;
        constexpr uint64_t upsideDown=0xBE5526B5EF621C25ull;
        const bool inverted=vh::runtime.exists(upsideDown) && vh::invoke<bool>(upsideDown,car);
        if(takingExit){
            // A leave request doesn't mean the driver actually got out. The
            // caller handles the on-foot transition once the seat is empty.
            if(GET_PED_IN_VEHICLE_SEAT(car,-1)!=ped)return;
            checkExitAt=now+6000;
            const bool usable=!inverted && (!vh::runtime.exists(driveable) || vh::invoke<bool>(driveable,car,FALSE,FALSE));
            if(usable && (speed>=1.5f || (exitRetries>=2 && !restartedAtRest))){
                // A newly righted car may be stationary with no driving task.
                // Allow one restart from rest until meaningful progress.
                fleetSample("Pursuit / exit aborted / resume native escape");
                start(ped,car,officer,now,pendingObservation);
                restartedAtRest=true;
            }else if(speed<1.5f && exitRetries<2){
                ++exitRetries;
                requestExit(ped,car,now);
                fleetSample("Pursuit / driver still seated / retry exit");
            }else if(!trapped && exitRetries>=2){
                trapped=true;
                fleetSample("Pursuit / driver trapped / automatic exit attempts stopped");
                report(L"Driver trapped in the vehicle. Check the scene.");
            }
            return;
        }
        if(inverted){
            // A transient roll may land back on the wheels. Do not re-task
            // the driver or accelerate during the roll.
            if(!overturnedSince)overturnedSince=now;
            if(speed<1.5f && now-overturnedSince>=3000){
                requestExit(ped,car,now);
            }
            return;
        }
        overturnedSince=0;
        if(now>=nextCheck) {
            nextCheck=now+250;
            const auto current=currentThreat(car);
            if(current==threat)candidateSince=0;
            else if(!candidateSince || current!=candidate){candidate=current;candidateSince=now;}
            if(candidateSince && now-candidateSince>=750)orderFlight(ped,car,now);
        }
        if(distance(at,progressPoint)>7.f) {
            progressPoint=at;progressAt=now;triedEscape=false;restartedAtRest=false;
        }
        if(now>=nextSample) {
            const auto mission=vh::invoke<int>(missionType,car);
            const bool fleeing=FootFlight::active(ped);
            const bool driving=taskRunning(ped,227);
            char sample[240];
            snprintf(sample,sizeof(sample),"Pursuit AI / %.0f mph / target %.0f mph / native escape / vehicle mission %d / fleeing %d / %.1f s since progress / task227 %d / %s",
                     speed*2.23694f,missionSpeed*2.23694f,mission,int(fleeing),float(now-progressAt)*.001f,
                     int(driving),getaway?"24/7 getaway":car==buffaloLocator.vehicle?"Stolen car":"traffic stop");
            // Series X task 227 is shared by several kinds of driving. A
            // persistent different mission can be hidden behind that task.
            // Ignore transient readings and never keep resetting a moving AI.
            if(mission==8 || fleeing){
                otherMissionSamples=0;repairedGenericTask=false;
            }else if(now-lastOrder>=4000 && !triedEscape){
                if(!driving){
                    orderFlight(ped,car,now);
                }else if(!repairedGenericTask && mission>=0 && speed>2.f){
                    if(++otherMissionSamples>=3){
                        fleetSample("Pursuit / task 227 lost escape mission / restore once");
                        orderFlight(ped,car,now);
                        repairedGenericTask=true;
                    }
                }else otherMissionSamples=0;
            }
            {std::lock_guard<std::mutex> lock(gate); pursuitSample=sample;}
            nextSample=now+2000;
        }
        if(speed>=13.5f && pendingObservation && closeTo(officer,car,145.f) &&
           HAS_ENTITY_CLEAR_LOS_TO_ENTITY(officer,car,TRUE,FALSE)){
            witnessed(ped,pendingObservation);pendingObservation=0;
        }
        if(speed<.5f && vh::runtime.exists(driveable) && !vh::invoke<bool>(driveable,car,FALSE,FALSE)) {
            if(!disabledSince)disabledSince=now;
        } else disabledSince=0;
        const auto stalled=now-progressAt;
        if((disabledSince && now-disabledSince>=3500) || (stalled>=12000 && speed<1.5f)) {
            requestExit(ped,car,now);
            return;
        }
        if(!triedEscape && !disabledSince && stalled>=3500 && speed<2.f) {
            triedEscape=true;
            if(now-lastOrder>=3000)orderFlight(ped,car,now);
        }
    }
};
