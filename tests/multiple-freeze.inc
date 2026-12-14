{
    groupStops=true;testClips=clipReady=true;
    const Ped second{21,1},third{22,1},fourth{23,1};
    const auto priorAim=aimed;
    officerPosition={};followerPosition={1.8f,0,0,0};
    expect(stage==Custody::None && otherStops.empty());
    aimed=civilian;
    expect(custody(Action::Freeze,player,civilian,true)==L"Freeze order issued.");
    for(auto p:{second,third,fourth}){
        aimed=p;
        expect(contextFor(player).mask&FreezePrompt);
        expect(custody(Action::Freeze,player)==L"Freeze order issued.");
        expect(!(contextFor(player).mask&FreezePrompt));
        expect(frozenSubject(p) && frozenSubject(p)->motion.subject==p);
    }
    expect(otherStops.size()==3 && suspect==civilian && custodyClips.subject==civilian);
    expect(blockedStop[0] && blockedStop[1] && blockedStop[2]);
    const auto beforeRepeat=clipLoads;
    custody(Action::Freeze,player);
    expect(otherStops.size()==3 && beforeRepeat==clipLoads);
    monitorOtherStops(player,GetTickCount64()+200);
    for(const auto& item:otherStops)expect(item.motion.second==CustodyClips::intro);
    aimed={24,1};
    for(auto action:{Action::Release,Action::Search,Action::Cuff})
        expect(custody(action,player).find(L"Target changed")==0 && suspect==civilian && otherStops.size()==3);
    FootFlight flight;
    flight.next=1;
    flight.update(second,player,9999);
    expect(flight.next==1 && !flight.retries);
    aimed=third;
    expect(custody(Action::Release,player)==L"Subject released.");
    expect(!blockedStop[1] && !underOrder(third) && blockedStop[0] && blockedStop[2]);
    aimed=second;
    expect(contextFor(player).mask&CuffPrompt);
    expect(custody(Action::Cuff,player,second,true).find(L"Arrest task started")==0);
    expect(suspect==second && stage==Custody::Arresting && frozenSubject(civilian) &&
           frozenSubject(civilian)->motion.subject==civilian && frozenSubject(fourth));
    release();
    monitor(player);
    expect(suspect==civilian && stage==Custody::Stopped && otherStops.size()==1);
    monitorOtherStops({},GetTickCount64());
    expect(!blockedStop[2] && otherStops.empty());
    release();
    // A seated prisoner's seat and custody must survive another order.
    officer=player;suspect=civilian;stage=Custody::Seated;cuffs=true;transport=car;prisonerSeat=1;
    aimed=second;
    expect(custody(Action::Freeze,player,second,true)==L"Freeze order issued.");
    expect(transport==car && prisonerSeat==1 && suspect==civilian && stage==Custody::Seated);
    expect(contextFor(player).mask&CuffPrompt);
    currentIntake.assignment=91;
    expect(custody(Action::Cuff,player,second,true).find(L"Arrest task started")==0);
    expect(suspect==second && waitingFor(civilian) && waitingFor(civilian)->car==car &&
           waitingFor(civilian)->seat==1 && !currentIntake.assignment);
    releaseAll();
    expect(!blockedStop[0] && otherStops.empty() && clipLoads==clipDrops);
    // Test 28 stopped a second cuff command before it could start any task.
    // Confirm both orders, then switch the subject and release just one.
    officer=player;suspect=civilian;stage=Custody::Cuffed;cuffs=true;
    currentIntake.assignment=41;cuffFlagSet=true;
    aimed=second;
    expect(custody(Action::Freeze,player,second,true)==L"Freeze order issued.");
    pickupSubject=civilian;
    expect(!(contextFor(player).mask&CuffPrompt));
    pickupSubject={};
    expect(custody(Action::Cuff,player,second,true).find(L"Arrest task started")==0);
    expect(suspect==second && waitingFor(civilian) && waitingFor(civilian)->flag);
    lowerHandsUntil=settleUntil=0;groupCuffs[0]=true;monitor(player);
    expect(stage==Custody::Cuffed && suspect==second && cuffs && underOrder(civilian));
    currentIntake.assignment=42;
    aimed=civilian;
    expect(contextFor(player).mask&SearchPrompt);
    expect(custody(Action::Search,player,civilian,true).find(L"Search ")==0);
    expect(currentIntake.assignment==41 && cuffFlagSet && waitingFor(second)->intake.assignment==42);
    aimed=second;
    expect(custody(Action::Release,player)==L"Subject released.");
    expect(!groupCuffs[0] && cuffs && waitingFor(civilian));
    monitor(player);
    expect(suspect==civilian && currentIntake.assignment==41 && waitingPrisoners.empty());
    releaseAll();
    expect(stage==Custody::None && waitingPrisoners.empty());
    cuffs=false;reset();aimed=priorAim;groupStops=false;
    puts("Four independent Freeze orders, pose ownership, directed cuff, release, shift cleanup and seated custody passed.");
}
