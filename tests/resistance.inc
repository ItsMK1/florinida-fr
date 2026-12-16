// Test 15: standing arrest resistance and the custody quick keys. Included by
// arrest-alignment.inc, which supplies frame, beginEntry, has, controlFrames
// and the officerStopped/collapse fixtures.
{
    // Exactly one in five at the default, evenly over v2, v3 and v4. No randomness.
    unsigned counts[5]{};
    for(unsigned draw=0;draw<Resistance::draws;++draw)++counts[Resistance::outcome(20,draw)];
    expect(counts[0]==240 && !counts[1] && counts[2]==20 && counts[3]==20 && counts[4]==20);
    expect(!Resistance::outcome(0,0) && Resistance::outcome(100,Resistance::draws-1)==4 && Resistance::outcome(250,299)==4);
    Resistance fresh; // Before init() the chance is zero.
    for(int i=0;i<40;++i)expect(!fresh.roll());
    fresh.percent=20;fresh.forced=59;expect(fresh.roll()==4 && !fresh.forced);
    fresh.forced=60;expect(!fresh.roll() && fresh.rolls==42);
    // Both role hashes and lengths, Series-X Animation-clips.csv.
    const auto* breakout2=CustodyClips::breakoutFor(2);
    const auto* breakout3=CustodyClips::breakoutFor(3);
    const auto* breakout4=CustodyClips::breakoutFor(4);
    expect(breakout2 && breakout2->att==0x89f0b697u && breakout2->vic==0xc2a5d459u && breakout2->ms==5900);
    expect(breakout3 && breakout3->att==0x3daaa3c8u && breakout3->vic==0xcacd2399u && breakout3->ms==3700);
    expect(breakout4 && breakout4->att==0xa76fc287u && breakout4->vic==0x0050a21cu && breakout4->ms==4800);
    expect(!CustodyClips::breakoutFor(0) && !CustodyClips::breakoutFor(1) && !CustodyClips::breakoutFor(5));
    // MK's ATT movers, converted like the normal pair: about +90 degrees, and the
    // reciprocal agrees with the independent _vic.glb offsets within 1 mm.
    for(const auto& mover:CustodyClips::breakouts){
        const float cosY=mover.qw*mover.qw-mover.qy*mover.qy,sinY=2.f*mover.qw*mover.qy;
        expect(std::abs(cosY*cosY+sinY*sinY-1.f)<1e-4f && std::abs(std::atan2(sinY,cosY)*57.29578f-90.f)<.1f);
        expect(std::abs(std::hypot(mover.x,mover.y)-.2318f)<.002f && mover.x<0 && mover.y>0);
        const float reciprocalX=-mover.x*cosY-mover.y*sinY,reciprocalY=mover.x*sinY-mover.y*cosY;
        expect(std::hypot(reciprocalX-mover.vicX,reciprocalY-mover.vicY)<.001f);
    }
}
puts("Resistance roll: exactly 1 in 5 at 20 percent, v2/v3/v4 equal; ATT movers match the independent VIC offsets.");

// Officer ATT, subject VIC on the staged layout. Completion escapes with no cuff timer.
for(unsigned variant:{2u,3u,4u}){
    const auto* escape=CustodyClips::breakoutFor(variant);
    beginEntry({0,1.f,0,0},0,0);
    custodyClips.breakout=variant;resistance.variant=variant;resistance.escaped=false;
    const auto starts=clipStarts,flips=breakoutStarts,stops=clipStops;
    expect(custodyClips.advanceArrest(player,civilian,50100) && custodyClips.placementCount==1 && clipStarts==starts);
    // Placed from the ATT mover; read back against the independent VIC offset.
    const auto subjectInOfficer=frame(officerPosition,clipYaw[0],followerPosition);
    const auto officerInSubject=frame(followerPosition,clipYaw[1],officerPosition);
    expect(std::hypot(subjectInOfficer.x-escape->x,subjectInOfficer.y-escape->y)<.001f &&
           std::hypot(officerInSubject.x-escape->vicX,officerInSubject.y-escape->vicY)<.002f);
    expect(custodyClips.advanceArrest(player,civilian,50101) && clipStarts==starts+2 && breakoutStarts==flips+2);
    expect(custodyClips.first==escape->att && custodyClips.second==escape->vic);
    expect(custodyClips.finish==50101+ULONGLONG(escape->ms) && custodyClips.inputThrough==custodyClips.finish);
    expect(has("resistance breakout v",0) && has("officer ATT",0));
    expect(custodyClips.advanceArrest(player,civilian,50601) && custodyClips.seen);
    // Test 15 v4: the breakout carries both apart and through floor poses. No reach or collapse cut.
    followerPosition={0,4.f,0,0};collapsedOnFoot=true;
    expect(custodyClips.advanceArrest(player,civilian,51000) && custodyClips.dict);
    collapsedOnFoot=false;
    expect(!custodyClips.advanceArrest(player,civilian,custodyClips.finish) && resistance.escaped);
    expect(cuffAfter==57000 && clipStops==stops+2 && !custodyClips.dict && has("resistance breakout finished",1));
    resistance.clear();
}
{
    // Cut before both roles were seen: not an escape.
    beginEntry({0,1.f,0,0},0,0);
    custodyClips.breakout=3;resistance.variant=3;
    expect(custodyClips.advanceArrest(player,civilian,50100) && custodyClips.advanceArrest(player,civilian,50101));
    officerStopped=true;
    expect(!custodyClips.advanceArrest(player,civilian,50601) && !resistance.escaped && cuffAfter==57000 && has("officer 0 subject 1",1));
    officerStopped=false;
    // Cut after both were seen: the subject broke the hold, so it is an escape.
    beginEntry({0,1.f,0,0},0,0);
    custodyClips.breakout=3;resistance.variant=3;
    expect(custodyClips.advanceArrest(player,civilian,50100) && custodyClips.advanceArrest(player,civilian,50101));
    expect(custodyClips.advanceArrest(player,civilian,50601) && custodyClips.seen);
    officerStopped=true;
    expect(!custodyClips.advanceArrest(player,civilian,52000) && resistance.escaped && cuffAfter==57000);
    officerStopped=false;resistance.clear();
    // Both roles ending together in the final blend still counts as the escape.
    beginEntry({0,1.f,0,0},0,0);
    custodyClips.breakout=4;resistance.variant=4;
    expect(custodyClips.advanceArrest(player,civilian,50100) && custodyClips.advanceArrest(player,civilian,50101));
    expect(custodyClips.advanceArrest(player,civilian,50601));
    officerStopped=true;secondRole=false;
    expect(!custodyClips.advanceArrest(player,civilian,custodyClips.finish-200) && resistance.escaped && cuffAfter==57000);
    officerStopped=false;secondRole=true;resistance.clear();
}
expect(clipLoads==clipDrops);
puts("Breakout v2/v3/v4 as officer ATT, subject VIC; free motion once seen, escape on completion or late cut.");

// Through the Cuff command and monitor(): one roll, no native arrest, no cuffs.
{
    const auto oldPercent=resistance.percent;
    resistance.percent=20;
    auto cuffAt=[&](unsigned draw){
        officerPosition={};followerPosition={0,1.f,0,0};clipYaw[0]=clipYaw[1]=0;
        stage=Custody::Stopped;suspect=civilian;officer=player;freezeOwnsTasks=false;compliance={};
        resistance.forced=draw;
        return custody(Action::Cuff,player);
    };
    auto step=[]{custodyClips.checkAt=0;monitor(player);};
    auto recent=[](const char* text){
        for(size_t i=0;i<6 && i<fleetSamples.size();++i)
            if(fleetSamples[fleetSamples.size()-1-i].find(text)!=std::string::npos)return true;
        return false;
    };
    const auto nativeBefore=arrests,cuffWrites=restraintWrites,flights=flightOrders;
    // Completed escape: holds cleared, flight ordered, custody let go for reacquisition.
    {
        const auto rolls=resistance.rolls;
        const auto flips=breakoutStarts;
        expect(cuffAt(0)==L"Arrest task started. Waiting for cuffs.");
        expect(resistance.rolls==rolls+1 && resistance.variant==2 && custodyClips.breakout==2 && arrests==nativeBefore);
        expect(has("resistance breakout requested / native arrest not issued",0) && recent("subject resists / breakout v2"));
        step();expect(custodyClips.placementCount==1 && subjectClaimed);
        step();expect(breakoutStarts==flips+2 && custodyClips.first==CustodyClips::breakoutFor(2)->att);
        step();expect(custodyClips.seen && resistance.rolls==rolls+1);
        followerPosition={0,3.f,0,0}; // Past the ordinary reach, as in Test 15.
        step();expect(custodyClips.dict && stage==Custody::Arresting);
        const auto breakoutClearsAtStart=subjectClears;
        custodyClips.finish=GetTickCount64();monitor(player);
        expect(stage==Custody::None && !suspect.valid() && !underOrder(civilian) && !resistance.variant && !custodyClips.dict && !subjectClaimed);
        expect(flightOrders==flights+1 && subjectClears==breakoutClearsAtStart+1 && restraintWrites==cuffWrites && arrests==nativeBefore && !cuffs && !cuffApplied);
        expect(has("resistance ended / breakout v2 / completed / flight ordered / scene actor 0 / no cuffs",0));
        const auto frames=controlFrames;
        custodyClips.guardMovement(player,GetTickCount64());
        expect(controlFrames==frames); // Controls free again.
        // A new Cuff command rolls again; this one does not resist and uses the normal pair.
        const auto normalStarts=clipStarts;
        expect(cuffAt(60)==L"Arrest task started. Waiting for cuffs.");
        expect(resistance.rolls==rolls+2 && !resistance.variant && custodyClips.dict==CustodyClips::pair && !custodyClips.breakout);
        step();step();
        expect(clipStarts==normalStarts+2 && breakoutStarts==flips+2 && custodyClips.first==CustodyClips::officerClip);
        release();
    }
    // Our own scene actor: flees too, and the scene will not order a new surrender.
    {
        const auto savedActor=incidentPeds[0];
        incidentPeds[0]=civilian;releasedFromStop[0]=brokeFree[0]=false;mission=true;
        const auto flightsBefore=flightOrders;
        cuffAt(1);
        step();step();step();expect(custodyClips.seen);
        custodyClips.finish=GetTickCount64();monitor(player);
        expect(flightOrders==flightsBefore+1 && releasedFromStop[0] && brokeFree[0] && stage==Custody::None);
        expect(has("breakout v3 / completed / flight ordered / scene actor 1",0));
        incidentPeds[0]=savedActor;releasedFromStop[0]=brokeFree[0]=false;mission=false;
    }
    // Another script's actor keeps its own AI: no clear, no flee task.
    {
        mission=true;
        const auto flightsBefore=flightOrders,breakoutClearsAtStart=subjectClears;
        cuffAt(2);
        step();step();step();expect(custodyClips.seen);
        custodyClips.finish=GetTickCount64();monitor(player);
        expect(flightOrders==flightsBefore && subjectClears==breakoutClearsAtStart && has("breakout v4 / completed / flight own AI",0));
        mission=false;
    }
    // Interrupted before both roles played: no flight, still in reach for Cuff.
    {
        const auto flightsBefore=flightOrders;
        cuffAt(1);
        expect(resistance.variant==3);
        step();step();
        officerStopped=true;step();officerStopped=false;
        expect(stage==Custody::Fled && suspect==civilian && !custodyClips.dict && !subjectClaimed && !resistance.variant);
        expect(flightOrders==flightsBefore && restraintWrites==cuffWrites && arrests==nativeBefore && !cuffs);
        expect(has("breakout v3 / interrupted or unavailable / flight none",0));
        release();
    }
    // No usable dictionary: no native arrest fallback, no cuffs.
    {
        const auto available=vh::runtime.exists;
        vh::runtime.exists=[](uint64_t id)->BOOL{return id!=CustodyClips::valid;};
        cuffAt(2);
        expect(resistance.variant==4 && !custodyClips.dict && arrests==nativeBefore);
        expect(has("breakout unavailable / native arrest not issued",0));
        vh::runtime.exists=available;
        monitor(player);
        expect(stage==Custody::Fled && restraintWrites==cuffWrites && has("breakout v4 / interrupted or unavailable",0));
        release();
    }
    // Cancelled mid-playback: clips, claim and resistance cleared exactly once.
    {
        cuffAt(0);
        step();step();expect(custodyClips.first==CustodyClips::breakoutFor(2)->att);
        const auto releases=subjectReleases;
        release();
        expect(stage==Custody::None && !resistance.variant && !custodyClips.dict && !subjectClaimed && subjectReleases==releases+1);
        expect(restraintWrites==cuffWrites && arrests==nativeBefore);
    }
    // Injured: no roll at all.
    {
        busyTask=7;simulatedTaskStatus=1;
        const auto rolls=resistance.rolls;
        cuffAt(0);
        expect(resistance.rolls==rolls && resistance.forced && !resistance.variant);
        busyTask=-1;simulatedTaskStatus=oldTaskStatus;
        resistance.forced.reset();release();cuffs=false;
    }
    resistance.percent=oldPercent;
    expect(clipLoads==clipDrops);
}
puts("Resisting Cuff: one roll, officer ATT breakout, flight past reach incl. scene actors, foreign AI kept, no cuffs.");

// Quick keys: freeze/free and cuff/uncuff the same targeted person only.
{
    const auto oldAim=aimed;
    officerPosition={};followerPosition={0,1.85f,0,0};clipYaw[0]=clipYaw[1]=0;
    aimed=civilian;
    expect(flagsFor(Action::ToggleFreeze)&FreezePrompt && flagsFor(Action::ToggleCuff)&EscortPrompt);
    // Freeze, then the same key frees the same person.
    const bool dutyForToggle=desired.duty;
    desired.duty=true;
    const Request toggleOrder{Action::ToggleFreeze,0,shift,civilian,true};
    expect(act(toggleOrder,player)==L"Freeze order issued.");
    expect(stage==Custody::Stopped && suspect==civilian && freezeOwnsTasks);
    // A stale or changed target never releases anyone.
    aimed={};
    expect(toggleCustody(false,player,civilian,true,{},0)==L"Target changed or out of reach." && stage==Custody::Stopped);
    aimed=civilian;
    expect(act(toggleOrder,player)==L"Freeze released.");
    expect(stage==Custody::None && !underOrder(civilian));
    // Mid-arrest: neither key acts.
    stage=Custody::Arresting;suspect=civilian;officer=player;
    expect(toggleCustody(false,player,{},false,{},0)==L"Wait for the arrest to finish." &&
           toggleCustody(true,player,{},false,{},0)==L"Wait for the arrest to finish.");
    reset();
    // Someone else's cuffed person is never a target, so never uncuffed.
    cuffs=true;
    const auto writes=restraintWrites;
    expect(toggleCustody(true,player,civilian,true,{},0)==L"Target changed or out of reach.");
    expect(stage==Custody::None && restraintWrites==writes);
    cuffs=false;
    // Our cuffed prisoner: uncuff; in escort or transport: refused.
    for(auto busyStage:{Custody::Dragging,Custody::Seated}){
        stage=busyStage;suspect=civilian;officer=player;
        expect(toggleCustody(true,player,{},false,{},0)==L"Prisoner is in escort or transport." && stage==busyStage);
        reset();
    }
    stage=Custody::Cuffed;suspect=civilian;officer=player;
    expect(toggleCustody(false,player,{},false,{},0)==L"Subject is in custody. Use the cuff key.");
    expect(act({Action::ToggleCuff,0,shift,civilian,true},player)==L"Subject released." && stage==Custody::None);
    // A stowed nearby prisoner: uncuff by the same key, but never one seated in transport.
    WaitingPrisoner stowed{};stowed.person=civilian;stowed.owner=player;
    waitingPrisoners.push_back(stowed);
    waitingPrisoners.back().car=car;
    expect(toggleCustody(true,player,{},false,{},0)==L"Prisoner is in escort or transport." && waitingFor(civilian));
    waitingPrisoners.back().car={};
    expect(toggleCustody(false,player,{},false,{},0)==L"Subject is in custody. Use the cuff key.");
    expect(toggleCustody(true,player,{},false,{},0)==L"Subject released." && !waitingFor(civilian) && stage==Custody::None);
    waitingPrisoners.clear();
    desired.duty=dutyForToggle;
    aimed=oldAim;
}
puts("Quick keys toggle freeze and cuffs on the same target; stale, foreign, mid-arrest, escort and transport refused.");


