// A hands-up order needs its own retries and clip lifetime, but no booking,
// transport or officer animation. Keep those exclusive to the current arrest.
struct FrozenSubject {
    Ped person{},owner{};
    Surrender pose{};
    CustodyClips motion{};
    bool fromClosedScene=false;
};
std::vector<FrozenSubject> otherStops;
FrozenSubject* frozenSubject(Ped p) {
    for(auto& order:otherStops)if(order.person==p)return &order;
    return nullptr;
}
// Only the active arrest needs the officer's animation state. Preserve
// completed arrests independently, including their evidence and seat.
struct WaitingPrisoner {
    Ped person{},owner{},scene{};
    Intake intake{};
    CuffedHold hold{};
    CustodyCarry carry{};
    bool flag=false;
    Vehicle car{};
    int seat=-2;
    ULONGLONG deadlineAt=0,retryAt=0;
    CuffProp prop{};
    Ped driver{};       // see checkSeat
    unsigned reclaims=0;
};
std::vector<WaitingPrisoner> waitingPrisoners;
WaitingPrisoner* waitingFor(Ped p) {
    for(auto& entry:waitingPrisoners)if(entry.person==p)return &entry;
    return nullptr;
}
bool underOrder(Ped p) {return p==suspect || frozenSubject(p) || waitingFor(p);}
bool canSetAside(){
    return (stage==Custody::Cuffed || stage==Custody::Seated) && pickupSubject!=suspect &&
        transportEscort().person!=suspect && !custodyCarry.owns(suspect) && !seatRetryDeadline;
}
bool canSelectStop() {return stage==Custody::None || (stage==Custody::Stopped && freezeOwnsTasks) || canSetAside();}
void setAside(){
    waitingPrisoners.push_back({suspect,officer,releasedWithCustody,currentIntake,cuffedHold,custodyCarry,
        cuffFlagSet,transport,prisonerSeat,seatRetryDeadline,nextSeatAttempt,cuffProp,seatDriver,seatReclaims});
    cuffProp={};
    releasedWithCustody={};
    reset();
    fleetSample("Custody / prior prisoner retained");
}
bool selectPrisoner(Ped p,Ped me){
    auto* found=waitingFor(p);
    if(!found || !canSelectStop() || found->owner!=me || !exists(p) || IS_ENTITY_DEAD(p))return false;
    const auto selected=*found;
    waitingPrisoners.erase(waitingPrisoners.begin()+(found-waitingPrisoners.data()));
    if(canSetAside())setAside();
    else if(stage==Custody::Stopped){
        otherStops.push_back({suspect,officer,compliance,custodyClips,releasedWithCustody==suspect});
        releasedWithCustody={};custodyClips={};
        reset();
    }
    suspect=p;officer=me;currentIntake=selected.intake;releasedWithCustody=selected.scene;
    cuffProp=selected.prop;
    cuffedHold=selected.hold;custodyCarry=selected.carry;cuffFlagSet=selected.flag;
    transport=selected.car;prisonerSeat=selected.seat;
    seatRetryDeadline=selected.deadlineAt;nextSeatAttempt=selected.retryAt;
    seatDriver=selected.driver;seatReclaims=selected.reclaims;
    stage=transport.valid()?Custody::Seated:Custody::Cuffed;
    fleetSample("Custody / selected retained prisoner");
    return true;
}
bool keepSceneSubject(Ped p) {
    if(p==suspect)releasedWithCustody=p;
    else if(auto* prior=waitingFor(p))prior->scene=p;
    else if(auto* order=frozenSubject(p))order->fromClosedScene=true;
    else return false;
    return true;
}
void selectFrozen(FrozenSubject& order) {
    // Transfer the running pose. Restarting it here interrupts a held idle.
    if(canSetAside())setAside();
    const auto selected=order;
    if(stage==Custody::None) {
        const auto index=&order-otherStops.data();
        otherStops.erase(otherStops.begin()+index);
    }else{
        order={suspect,officer,compliance,custodyClips,releasedWithCustody==suspect};
    }
    suspect=selected.person;officer=selected.owner;
    releasedWithCustody=selected.fromClosedScene?suspect:Ped{};
    compliance=selected.pose;custodyClips=selected.motion;
    freezeOwnsTasks=true;stage=Custody::Stopped;
}
void endFreeze(FrozenSubject& order,bool releaseHold) {
    const auto p=order.person;
    order.motion.release();
    if(!exists(p))return;
    if(!IS_ENTITY_DEAD(p)){
        Surrender::retain(p,false);
        passengerEvents(p,false);
        // An injured person, another officer's interaction or a new vehicle
        // task may already have taken over when the old order lapses.
        if(releaseHold && !IS_PED_CUFFED(p) && Surrender::available(p,false) &&
           !taskRunning(p,106) && !Escort::busy(p)){
            CLEAR_PED_TASKS(p,TRUE,FALSE);
            if(IS_PED_ON_FOOT(p))TASK_WANDER_STANDARD(p,1.f,0);
        }
    }
    for(size_t i=0;i<incidentPeds.size();++i)if(incidentPeds[i]==p)releasedFromStop[i]=true;
    if(order.fromClosedScene)vh::invoke<void>(0xE9D4698BB68E2D07ull,&order.person);
}
void monitorOtherStops(Ped me,ULONGLONG now) {
    if(otherStops.empty())return;
    const bool active=exists(me) && !IS_PED_DEAD_OR_DYING(me,FALSE);
    for(auto it=otherStops.begin();it!=otherStops.end();){
        const bool sameOfficer=active && me==it->owner;
        if(sameOfficer && now<it->pose.next){++it;continue;}
        if(sameOfficer && exists(it->person) && !IS_ENTITY_DEAD(it->person)){
            it->pose.update(it->person,me,now,it->motion);
            if(!it->pose.lostTarget){++it;continue;}
        }
        endFreeze(*it,!sameOfficer);
        it=otherStops.erase(it);
    }
    if(stage==Custody::None && !otherStops.empty())selectFrozen(otherStops.front());
}
