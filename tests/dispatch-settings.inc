// 0.6.0 dispatch settings page, chatter, alternate replies, replay and the welfare check.
static void exerciseDispatchSettings(){
    wchar_t tmp[MAX_PATH]{},file[MAX_PATH]{};
    require(GetTempPathW(MAX_PATH,tmp) && GetTempFileNameW(tmp,L"frd",0,file));
    const auto previous=settingsPath;
    const auto savedOffer=offerSeconds;const auto savedChatter=chatterLevel;const auto savedHold=welfareHoldSeconds;
    const auto savedUnit=unit;const auto savedState=state;
    settingsPath=file;
    // Unrelated values in the same file must survive every save.
    require(WritePrivateProfileStringW(L"Keyboard",L"MarkTow",L"0x46",file));
    require(WritePrivateProfileStringW(L"Lighting",L"EmergencySpill",L"2",file));
    auto tap=[](UINT key){require(capture(key,true) && capture(key,false));tick();};
    auto pick=[](int row){selected=size_t(row);activate();};
    unit=&patrolAudio::callsigns[0];
    opened=true;state=State::Available;gpsStatus=gps::Result::Idle;positionNote.clear();
    // Reached from Police services: arrests and stops first, settings last.
    changePage(Page::Patrol);
    const auto& police=choices(state);
    const auto last=police.size()-3;
    require(std::wstring_view(police[last].label)==L"Hotkeys" && std::wstring_view(police[last-1].label)==L"Dispatch settings" && police[last+1].tool==Tool::ChangedKeys);
    require(police[4].arg==int(Page::Occupants) && police[5].arg==int(Page::Scene) && police[6].arg==int(Page::K9));
    changePage(Page::Scene);require(std::wstring_view(title())==L"SCENE AND EVIDENCE" && choices(state).size()==7);
    tap(VK_LEFT);require(menu==Page::Patrol);
    // The language row is last, saves its code and changes what is painted, never the rows themselves.
    {
        require(police[last+2].tool==Tool::Language && std::wstring_view(police[last+2].label)==L"Language: English");
        selected=last+2;startRowEdit();require(!editingRow);positionNote.clear();
        activate(); // no language files inside the test program: English stays, but the choice is not lost to a crash
        wchar_t code[8]{};GetPrivateProfileStringW(L"General",L"Language",L"",code,8,file);
        require(std::wstring_view(code)==L"en" && !language::selected);
        const auto plain=choices(state)[0].label;
        language::load("Ask for ID\tDemander les papiers\nHotkeys\t\xd8\xb3\xd9\x84\xd8\xa7\xd9\x85\n");
        const HudApi* direct=&captureHud;
        hud=translatedHud(direct);selected=last;drawn.clear();paintMenu(testForeground());hud=nullptr;
        require(std::find(drawn.begin(),drawn.end(),L"\uFEE1\uFEFC\uFEB3")!=drawn.end()); // joined and right to left
        require(std::find(drawn.begin(),drawn.end(),L"Hotkeys")==drawn.end() && choices(state)[0].label==plain);
        language::select(0,nullptr);
    }
    selected=last-1;activate();
    require(menu==Page::Dispatch && std::wstring_view(title())==L"DISPATCH SETTINGS");
    require(choices(state).size()==size_t(FirstCalloutRow)+std::size(calloutKeys));
    // Offer frequency cycles through manual only and saves in the existing key.
    for(const auto& entry:calloutKeys)dispatch().setEnabled(entry.first,true);
    offerSeconds=90;
    pick(FrequencyRow);
    require(offerSeconds==120 && GetPrivateProfileIntW(L"Dispatch",L"OfferIntervalSeconds",0,file)==120 && nextOffer);
    for(unsigned expected:{180u,300u,600u,0u})pick(FrequencyRow),require(offerSeconds==expected);
    require(!nextOffer && std::wstring_view(choices(state)[FrequencyRow].label)==L"Offer frequency: Manual only");
    require(GetPrivateProfileIntW(L"Dispatch",L"OfferIntervalSeconds",42,file)==0);
    pick(FrequencyRow);require(offerSeconds==60 && nextOffer);
    // Dispatch volume moves in steps of 10 within 0 to 100 and saves in [Audio].
    const auto startVolume=radioAudio.dispatchVolume();
    radioAudio.setDispatchVolume(95);
    pick(VolumeUpRow);require(radioAudio.dispatchVolume()==100 && GetPrivateProfileIntW(L"Audio",L"DispatchVolume",0,file)==100);
    pick(VolumeUpRow);require(radioAudio.dispatchVolume()==100);
    for(int i=0;i<11;++i)pick(VolumeDownRow);
    require(radioAudio.dispatchVolume()==0 && GetPrivateProfileIntW(L"Audio",L"DispatchVolume",42,file)==0);
    require(std::wstring_view(choices(state)[VolumeUpRow].label)==L"Dispatch volume up (0%)");
    // Chatter Off/Low/Medium/High, saved as 0 to 3.
    chatterLevel=Chatter::Low;
    pick(ChatterRow);require(chatterLevel==Chatter::Medium && GetPrivateProfileIntW(L"Dispatch",L"RadioChatter",9,file)==2);
    pick(ChatterRow);pick(ChatterRow);require(chatterLevel==Chatter::Off && !nextChatter);
    // Status check hold.
    welfareHoldSeconds=60;
    pick(HoldRow);require(welfareHoldSeconds==90 && GetPrivateProfileIntW(L"Dispatch",L"WelfareHoldSeconds",0,file)==90);
    pick(HoldRow);pick(HoldRow);require(!welfareHoldSeconds && std::wstring_view(choices(state)[HoldRow].label)==L"Status check hold: Off");
    welfareHoldSeconds=60;
    // Backup on serious calls: off until switched on, then one unit on arrival at shots fired only.
    require(!autoBackup);pick(AutoBackupRow);
    require(autoBackup && GetPrivateProfileIntW(L"Dispatch",L"AutoBackup",0,file)==1);
    {const auto was=state;patrol::captureActions=true;
    for(const char* id:{"KL-SHOTS","KL-STAB"}){
        dispatch().choose(size_t(townStopById(id)-keyLentoCalls));state=State::EnRoute;patrol::capturedAction.reset();
        const auto& to=stop().destination;
        require(checkArrival({to.x,to.y,0},{L"Placed.",true,false,0,1,5}));
        require(patrol::capturedAction.has_value()==(stop().incident==Incident::Shooting));
    }
    state=was;patrol::captureActions=false;patrol::capturedAction.reset();changePage(Page::Dispatch);}
    pick(AutoBackupRow);require(!autoBackup);
    // Each call type toggles in [Callouts]. Board choices stay unfiltered.
    for(const auto& entry:calloutKeys)dispatch().setEnabled(entry.first,true);
    for(size_t i=0;i<std::size(calloutKeys);++i){
        const auto type=calloutKeys[i].first;
        pick(FirstCalloutRow+int(i));
        require(!dispatch().enabled(type) && GetPrivateProfileIntW(L"Callouts",calloutKeys[i].second,9,file)==0);
    }
    require(!dispatch().anyEnabled() && !nextOffer);
    // Settings from 0.8.1 have no line for the last two types: all off stays all off, otherwise they are offered.
    for(size_t i=5;i<std::size(calloutKeys);++i)WritePrivateProfileStringW(L"Callouts",calloutKeys[i].second,nullptr,file);
    loadCallouts();require(!dispatch().anyEnabled());
    WritePrivateProfileStringW(L"Callouts",L"StolenCar",L"1",file);
    // Decided at the first start and saved: switching another type on later does not switch these on too.
    loadCallouts();require(dispatch().enabled(Incident::Pursuit) && !dispatch().enabled(Incident::Fight) && !dispatch().enabled(Incident::Suspicious));
    for(size_t i=5;i<std::size(calloutKeys);++i)WritePrivateProfileStringW(L"Callouts",calloutKeys[i].second,nullptr,file);
    loadCallouts();require(dispatch().enabled(Incident::Fight) && dispatch().enabled(Incident::Suspicious) && !dispatch().enabled(Incident::Stabbing));
    WritePrivateProfileStringW(L"Callouts",L"StolenCar",L"0",file);loadCallouts();require(dispatch().enabled(Incident::Fight));
    for(size_t i=5;i<std::size(calloutKeys);++i)WritePrivateProfileStringW(L"Callouts",calloutKeys[i].second,L"0",file);
    WritePrivateProfileStringW(L"Callouts",L"StolenCar",L"0",file);loadCallouts();
    for(size_t i=0;i<std::size(calloutKeys);++i)pick(FirstCalloutRow+int(i));
    require(dispatch().anyEnabled() && GetPrivateProfileIntW(L"Callouts",L"Stabbing",9,file)==1);
    require(GetPrivateProfileIntW(L"Keyboard",L"MarkTow",0,file)==0x46 && GetPrivateProfileIntW(L"Lighting",L"EmergencySpill",0,file)==2);
    // Replay with nothing sent yet says so; nothing is logged or resent.
    const auto logged=radioTraffic;
    pick(ReplayRow);require(!positionNote.empty() && radioTraffic==logged); // Volume is 0: nothing queued.
    // Settings rows cannot be bound; their labels change with the value.
    selected=ChatterRow;startRowEdit();require(!editingRow && positionNote.find(L"cannot be bound")!=std::wstring::npos);
    // A failed save keeps the change for the session and says so.
    settingsPath.clear();pick(ChatterRow);
    require(chatterLevel==Chatter::Low && positionNote.find(L"this session")!=std::wstring::npos);
    settingsPath=file;
    tap(VK_LEFT);require(menu==Page::Patrol);
    puts("Dispatch settings: frequency, dispatch volume, chatter, status hold and call types saved without touching other keys.");

    // Chatter: other units only, idle free patrol only, never logged as this unit's traffic.
    // Dispatch volume 0 drops queued lines, so the mock radio stays idle between draws.
    radioAudio.setDispatchVolume(0);chatterRng.seed(7);
    opened=false;ownsHold=false;phoneRequested=false;state=State::Available;chatterLevel=Chatter::Low;nextChatter=0;
    updateChatter(1000,true);
    require(nextChatter>=1000+240000ull && nextChatter<=1000+420000ull);
    const auto traffic=radioTraffic;
    std::array<bool,std::size(patrolAudio::chatter)> heard{};
    size_t previousLine=std::size(patrolAudio::chatter);
    for(int i=0;i<64;++i){
        updateChatter(nextChatter,true);
        require(lastChatter<std::size(patrolAudio::chatter) && lastChatter!=previousLine);
        previousLine=lastChatter;heard[lastChatter]=true;
    }
    require(std::count(heard.begin(),heard.end(),true)>=6 && radioTraffic==traffic);
    for(const auto& line:patrolAudio::chatter)
        for(const auto& sign:patrolAudio::callsigns)require(std::wstring_view(line.text).find(sign.spoken)==std::wstring_view::npos);
    // Another department hears only the lines that name no Key Lento place.
    {
        const auto was=agency::selected.load();agency::selected=agency::hamlet;
        std::array<bool,std::size(patrolAudio::chatter)> away{};
        for(int i=0;i<64;++i){
            updateChatter(nextChatter,true);
            require(lastChatter!=previousLine && patrolAudio::chatter[lastChatter].anywhere);
            previousLine=lastChatter;away[lastChatter]=true;
        }
        require(std::count(away.begin(),away.end(),true)==4);
        for(const auto& line:patrolAudio::chatter)if(line.anywhere)
            for(const auto* place:{L"Key Lento",L"Route 1",L"marina",L"Arrow",L"ferry"})require(std::wstring_view(line.text).find(place)==std::wstring_view::npos);
        agency::selected=was;
    }
    const auto due=nextChatter;
    opened=true;updateChatter(due,true);require(lastChatter==previousLine && nextChatter==due+5000);opened=false;
    updateChatter(nextChatter,false);require(lastChatter==previousLine); // Not in the world.
    state=State::EnRoute;updateChatter(nextChatter,true);require(!nextChatter);
    state=State::Available;chatterLevel=Chatter::Off;updateChatter(5000,true);require(!nextChatter);
    puts("Chatter rotated eight original lines from other units, only while available, closed and in the world.");

    // Alternate wording: both forms appear, each with its own bank key, current callsign.
    replyVariety=true;replyRng.seed(5);
    bool plain=false,alternate=false;
    for(int i=0;i<24;++i){
        transmitUnit(patrolAudio::onScene);
        const auto& line=radioTraffic.front();
        plain=plain || line.find(patrolAudio::onScene.text(unit->label))!=std::wstring::npos;
        alternate=alternate || line.find(patrolAudio::onSceneAlt.text(unit->label))!=std::wstring::npos;
    }
    require(plain && alternate);
    replyVariety=false;
    transmitUnit(patrolAudio::clearCall);require(radioTraffic.front().find(L"Code four. Showing you available.")!=std::wstring::npos);
    puts("Routine replies alternate between two wordings with the active callsign.");

    // Officer welfare: quiet on a call, status check, answer or one backup per hold.
    patrol::captureActions=true;patrol::capturedAction.reset();
    welfare={};welfareIdleMinutes=5;welfareHoldSeconds=60;state=State::EnRoute;opened=false;
    ULONGLONG now=100000;
    auto quietFor=[&](ULONGLONG seconds,float stepMetres=0.f){
        static float x=0;
        for(ULONGLONG s=0;s<seconds;++s){now+=1000;x+=stepMetres;updateWelfare(now,true,{x,0,0});}
    };
    quietFor(300);require(!welfare.pending && !patrol::capturedAction); // First tick starts the timer.
    quietFor(1);require(welfare.pending && radioTraffic.front().find(patrolAudio::statusCheck.text(unit->label))!=std::wstring::npos);
    quietFor(30,5.f); // Moving does not answer it.
    require(welfare.pending && !patrol::capturedAction);
    quietFor(30);
    require(!welfare.pending && patrol::capturedAction && patrol::capturedAction->action==patrol::Action::RequestGround);
    require(radioTraffic.front().find(patrolAudio::statusNoAnswer.text(unit->label))!=std::wstring::npos);
    patrol::capturedAction.reset();
    quietFor(299);require(!welfare.pending && !patrol::capturedAction); // One per hold, then a new quiet spell.
    quietFor(1);require(welfare.pending);
    opened=true;quietFor(1);
    require(!welfare.pending && !patrol::capturedAction && radioTraffic.front().find(patrolAudio::statusConfirmed.text(unit->label))!=std::wstring::npos);
    opened=false;
    // Movement keeps the timer quiet. A long gap (game unfocused) pauses it.
    quietFor(600,1.f);require(!welfare.pending && !patrol::capturedAction);
    now+=3600000;quietFor(1);require(!welfare.pending);
    // A radio selection answers a pending check.
    quietFor(300);require(welfare.pending);
    noteRadioActivity(now);require(!welfare.pending && !patrol::capturedAction);
    // Only on a call, only with a unit, never with the hold off.
    state=State::Available;quietFor(600);require(!welfare.pending && !welfare.lastActivity);
    state=State::EnRoute;welfareHoldSeconds=0;quietFor(600);require(!welfare.pending);
    welfareHoldSeconds=60;unit=nullptr;quietFor(600);require(!welfare.pending && !patrol::capturedAction);
    unit=&patrolAudio::callsigns[0];
    // Off duty clears everything.
    quietFor(301);require(welfare.pending);
    resetDispatchExtras();require(!welfare.pending && !nextChatter);
    updateEmergency(1000,true,false);
    updateEmergency(1100,true,true);updateEmergency(2299,true,true);
    require(!patrol::capturedAction);
    updateEmergency(2300,false,true);updateEmergency(3600,true,true);
    require(!patrol::capturedAction);
    updateEmergency(3700,true,false);updateEmergency(3800,true,true);
    welfare.pending=true;
    updateEmergency(5000,true,true);
    require(patrol::capturedAction && patrol::capturedAction->action==patrol::Action::RequestGround && !welfare.pending);
    patrol::capturedAction.reset();updateEmergency(7000,true,true);
    require(!patrol::capturedAction);
    state=State::Off;
    updateEmergency(7100,true,false);updateEmergency(7200,true,true);updateEmergency(9000,true,true);
    require(!patrol::capturedAction);
    patrol::captureActions=false;patrol::capturedAction.reset();
    puts("Status check after five quiet minutes; radio answers it, no answer sends one patrol backup per hold.");

    settingsPath=previous;offerSeconds=savedOffer;chatterLevel=savedChatter;welfareHoldSeconds=savedHold;
    unit=savedUnit;state=savedState;nextOffer=0;positionNote.clear();
    radioAudio.setDispatchVolume(startVolume);replyVariety=false;
    closeRadio();releaseHold();
    require(DeleteFileW(file)!=0);
}
