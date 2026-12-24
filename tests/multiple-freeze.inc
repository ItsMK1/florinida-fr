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
    // Test 1: a failed tackle left an unrestrained Fled target while a different
    // person obeyed Freeze. Aimed input and the no-focus key must both select the order.
    for(bool direct:{true,false}){
        officer=player;suspect=civilian;stage=Custody::Fled;
        aimed=second;
        expect(custody(Action::Freeze,player,second,true)==L"Freeze order issued.");
        expect(suspect==civilian && frozenSubject(second));
        expect((contextFor(player).mask&(FrozenPrompt|CuffPrompt))==(FrozenPrompt|CuffPrompt));
        if(!direct)aimed={};
        expect(custody(Action::Cuff,player,direct?second:Ped{},direct).find(L"Arrest task started")==0);
        expect(suspect==second && stage==Custody::Arresting && otherStops.empty() && !underOrder(civilian));
        releaseAll();
    }
    // The failed tackle's own target: the native Cuff row needs a Freeze first, so that Freeze must
    // be offered and accepted. Without a focus it goes to them, not to the nearest bystander.
    for(bool direct:{true,false}){
        officer=player;suspect=second;stage=Custody::Fled;currentIntake.assignment=23;
        aimed=second;
        expect((contextFor(player).mask&(FreezePrompt|CuffPrompt|FrozenPrompt))==(FreezePrompt|CuffPrompt));
        if(!direct)aimed={};
        expect(custody(Action::Freeze,player,direct?second:Ped{},direct)==L"Freeze order issued.");
        expect(suspect==second && stage==Custody::Stopped && freezeOwnsTasks && otherStops.empty() && currentIntake.assignment==23);
        expect(custodyClips.subject==second && blockedStop[0]);
        aimed=second;
        expect(frozenNow(second) && (contextFor(player).mask&(FrozenPrompt|CuffPrompt))==(FrozenPrompt|CuffPrompt));
        expect(custody(Action::Cuff,player,second,true).find(L"Arrest task started")==0);
        expect(suspect==second && stage==Custody::Arresting);
        releaseAll();
    }
    // A Cuff press on someone else beside the retry target or the only stop never arrests that subject.
    for(auto held:{Custody::Fled,Custody::Stopped}){
        officer=player;suspect=civilian;stage=held;freezeOwnsTasks=held==Custody::Stopped;
        const auto refusal=L"Aim at the current subject, or order this person to freeze first.";
        aimed=second;
        expect(custody(Action::Cuff,player)==refusal);
        expect(toggleCustody(true,player,{},false,{},0)==refusal);
        aimed={}; // the row's person, kept through a focus blink
        expect(custody(Action::Cuff,player,second,true)==refusal);
        expect(suspect==civilian && stage==held && !custodyClips.dict && !underOrder(second));
        reset();
    }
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
    // A prisoner set aside for a tackle that then failed stays reachable. The loose target is let go.
    for(bool direct:{true,false}){
        cuffs=true;
        officer=player;suspect=civilian;stage=Custody::Cuffed;currentIntake.assignment=17;
        setAside();
        officer=player;suspect=second;stage=Custody::Fled;
        aimed=civilian;
        expect(contextFor(player).mask==(EscortPrompt|SearchPrompt));
        expect(custody(Action::Search,player,direct?civilian:Ped{},direct).find(L"Search ")==0);
        expect(suspect==civilian && stage==Custody::Cuffed && currentIntake.assignment==17);
        expect(waitingPrisoners.empty() && !underOrder(second));
        releaseAll();
    }
    // One prisoner held, a second person frozen, and the focus on them blinks. The choices fall back to the
    // prisoner. The Cuff press still belongs to the frozen person, never to anyone unfrozen or refocused.
    {
        const bool blinkDuty=desired.duty;
        const auto blinkTarget=highlighted;const auto blinkCar=highlightedCar;const auto blinkMask=aimOptions;
        const auto blinkShift=idShift;const auto blinkId=idSubject;const auto blinkIntake=intakeSubject;
        const auto blinkCandidates=intakeCandidates;
        desired.duty=true;
        cuffs=true;officer=player;suspect=civilian;stage=Custody::Cuffed;cuffFlagSet=true;currentIntake.assignment=61;
        aimed=second;
        expect(custody(Action::Freeze,player,second,true)==L"Freeze order issued.");
        const FieldHint cuffRow{Action::Cuff,second,{},nullptr,shift};
        const FieldHint prisonerHint{Action::AskID,civilian,{},L"ID",shift};
        constexpr unsigned frozenMask=CuffPrompt|SearchPrompt|FrozenPrompt;
        refreshChoices(player,std::optional<Entity>(second),shift,true);
        expect(highlighted==second && (aimOptions&frozenMask)==frozenMask);
        refreshChoices(player,std::optional<Entity>(Entity{}),shift,true);
        expect(highlighted==civilian && focusBlink(prisonerHint,cuffRow));
        expect(!focusBlink({Action::RequestEMS,civilian,{},L"EMS",shift},cuffRow));            // a casualty never waits
        expect(!focusBlink(prisonerHint,{Action::Cuff,third,{},nullptr,shift}));               // not frozen
        refreshChoices(player,std::optional<Entity>(civilian),shift,true);
        expect(highlighted==civilian && !focusBlink(prisonerHint,cuffRow));                    // really looking at them
        aimed=civilian;
        expect(custody(Action::Cuff,player,second,true)==L"Target changed or out of reach.");
        expect(suspect==civilian && stage==Custody::Cuffed && frozenSubject(second));
        aimed={};
        expect(custody(Action::Cuff,player,second,true).find(L"Arrest task started")==0);      // was: Target changed
        expect(suspect==second && stage==Custody::Arresting && waitingFor(civilian) &&
               waitingFor(civilian)->intake.assignment==61);
        releaseAll();
        // Never frozen: the same blink refuses and leaves both people alone.
        cuffs=true;officer=player;suspect=civilian;stage=Custody::Cuffed;
        aimed={};
        expect(custody(Action::Cuff,player,second,true)==L"Target changed or out of reach.");
        expect(suspect==civilian && stage==Custody::Cuffed && !underOrder(second));
        releaseAll();
        desired.duty=blinkDuty;
        highlighted=blinkTarget;highlightedCar=blinkCar;aimOptions=blinkMask;
        idShift=blinkShift;idSubject=blinkId;intakeSubject=blinkIntake;intakeCandidates=blinkCandidates;
        choiceFocus=hintFocus=fledSubject={};
    }
    cuffs=false;reset();aimed=priorAim;groupStops=false;
    puts("Four independent Freeze orders, pose ownership, directed cuff, release, shift cleanup and seated custody passed.");
}
