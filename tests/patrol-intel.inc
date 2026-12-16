// Existing traffic-stop fixture: one civilian leading an issued cruiser.
{
    using ReportKind=IntelReport::Kind;
    const auto oldPad=padPosition;
    PriorityScene intelScene;
    // Test the local text-key lookup separately from the mock native.
    wchar_t streetRoot[MAX_PATH]{},streetIni[MAX_PATH]{};
    expect(GetTempPathW(MAX_PATH,streetRoot) && GetTempFileNameW(streetRoot,L"frs",0,streetIni));
    expect(WritePrivateProfileStringW(L"Streets",L"72576a04",L"Example Lane",streetIni));
    IntelReport namedStreet{ReportKind::Pursuit,L"northbound, ",{"intel-n"}};
    const auto previousRoadCall=vh::runtime.call;
    vh::runtime.call=[]()->uint64_t*{
        expect(current==0x4B3E1B3FD14BEF8Dull && args.size()==4 && args[2] && args[3]);
        *reinterpret_cast<uint64_t*>(args[2])=0x72576a04u;
        *reinterpret_cast<uint64_t*>(args[3])=0x11111111u;
        return ret;
    };
    PatrolIntel::location(namedStreet,{},PatrolIntel::roadHash({}),streetIni);
    vh::runtime.call=previousRoadCall;
    expect(namedStreet.text==L"northbound, on Example Lane" && namedStreet.clips.back()=="intel-st-72576a04");
    IntelReport unresolved{ReportKind::Lost,L"Last seen "};
    PatrolIntel::location(unresolved,{-2140.f,-5225.f,4.f,0},0x11111111u,streetIni);
    expect(unresolved.clips.back()=="intel-gas" && unresolved.text.find(L"1111")==std::wstring::npos);
    expect(DeleteFileW(streetIni));
    padPosition.y=60.f;
    patrolIntel.tick(player,true,shift,intelScene,1000,knownPlate);
    expect(!takeIntel());
    patrolIntel.tick(player,true,shift,intelScene,11000,knownPlate);
    expect(!takeIntel() && !patrolIntel.lookoutPin.id); // Outside 43.75 m front reader range.
    padPosition.y=35.f;
    patrolIntel.nextLookout=11000;
    patrolIntel.tick(player,true,shift,intelScene,11000,knownPlate);
    const auto briefing=takeIntel();
    expect(briefing && briefing->kind==ReportKind::Bulletin && briefing->clips.front()=="intel-brief");
    expect(briefing->text.find(L"Lowline")!=std::wstring::npos && briefing->text.find(L"EST")!=std::wstring::npos);
    expect(briefing->text.find(L"KLTEST")==std::wstring::npos && !claimedDriver && !claimedCar);
    expect(briefing->text.find(L"35 m ahead")!=std::wstring::npos && patrolIntel.lookoutPin.id);
    expect(patrolIntel.matches(shift,car,L"KL TEST") && !patrolIntel.matches(shift+1,car,L"KLTEST"));
    expect(!patrolIntel.matches(shift,queuedCar,L"KLTEST") && !patrolIntel.matches(shift,car,L"ABTEST"));
    padPosition.y=60.f;
    scanTraffic(player,true,shift,knownPlate);
    expect(!takeIntel()); // Out of range.
    padPosition.y=-30.f;
    scanTraffic(player,true,shift,knownPlate);
    const auto hitNotice=takeIntel();
    expect(hitNotice && hitNotice->kind==ReportKind::Hit && hitNotice->text.find(L"Rear ALPR")!=std::wstring::npos);
    expect(result()==L"Rear plate scanner / KLTEST");
    scanTraffic(player,true,shift,knownPlate);
    expect(!takeIntel() && result().empty());
    trafficStop.generation=shift;
    trafficStop.driver=civilian;trafficStop.vehicle=car;trafficStop.pursuit=true;
    for(int j=0;j<=20;++j){
        padPosition={-2144.f,-5300.f+4.f*j,5.f,0};
        patrolIntel.tick(player,true,shift,intelScene,12000+500ull*j,knownPlate);
        if(j<20)expect(!takeIntel());
    }
    const auto headingNotice=takeIntel();
    expect(headingNotice && headingNotice->kind==ReportKind::Pursuit);
    expect(headingNotice->text.find(L"northbound")!=std::wstring::npos && headingNotice->clips.back()=="intel-gas");
    expect(!patrolIntel.lookoutPin.id && headingNotice->clips.size()==3 && headingNotice->text.find(L"Lowline")==std::wstring::npos);
    hasSight=false;
    padPosition={-2004.f,-5353.f,6.f,0}; // Different landmark while hidden.
    patrolIntel.tick(player,true,shift,intelScene,24000,knownPlate);
    expect(!takeIntel());
    patrolIntel.tick(player,true,shift,intelScene,25000,knownPlate);
    const auto visualLoss=takeIntel();
    expect(visualLoss && visualLoss->kind==ReportKind::Lost && visualLoss->clips.back()=="intel-gas");
    patrolIntel.tick(player,true,shift,intelScene,30000,knownPlate);
    expect(!takeIntel());
    hasSight=true;
    for(int second=31;second<=37;++second){
        padPosition.x-=5.f;
        patrolIntel.tick(player,true,shift,intelScene,1000ull*second,knownPlate);
        if(second<37)expect(!takeIntel());
    }
    const auto backInView=takeIntel();
    expect(backInView && backInView->text.find(L"westbound")!=std::wstring::npos && backInView->clips.back()=="intel-store");
    trafficStop={};
    patrolIntel.tick(player,true,shift,intelScene,38000,knownPlate);
    // Priority scenes share the same updates. Before the getaway begins there
    // is no pursuit, and the original call site does not override vehicle position.
    const auto originalActors=incidentPeds;
    for(bool getaway:{false,true}){
        intelScene.call=townStopById(getaway?"KL-ALARM":"KL-PURSUIT");
        intelScene.generation=shift;intelScene.marketCrew=getaway;
        intelScene.vehicle=car;intelScene.driveIssued=false;
        incidentPeds={};incidentPeds[getaway?intelScene.wheelman():0]=civilian;
        const ULONGLONG began=getaway?65000:40000;
        patrolIntel.tick(player,true,shift,intelScene,began-500,knownPlate);
        expect(!patrolIntel.chase.car.valid() && !takeIntel());
        intelScene.driveIssued=true;
        for(int j=0;j<=20;++j){
            padPosition={-2538.f,-5780.f-4.f*j,4.f,0};
            patrolIntel.tick(player,true,shift,intelScene,began+500ull*j,knownPlate);
        }
        const auto movedSouth=takeIntel();
        expect(movedSouth && movedSouth->text.find(L"southbound")!=std::wstring::npos &&
               movedSouth->clips.back()=="intel-marina");
        hasSight=intelScene.hadVisual=false;
        padPosition={-2004.f,-5353.f,6.f,0};
        patrolIntel.tick(player,true,shift,intelScene,began+13000,knownPlate);
        const auto lastDistrict=takeIntel();
        expect(lastDistrict && lastDistrict->kind==ReportKind::Lost && lastDistrict->clips.back()=="intel-marina");
        hasSight=intelScene.hadVisual=true;
        intelScene.driveIssued=false;
        patrolIntel.tick(player,true,shift,intelScene,began+14000,knownPlate);
        expect(!patrolIntel.chase.car.valid() && !takeIntel());
    }
    incidentPeds=originalActors;
    padPosition=oldPad;
    patrolIntel.tick(player,true,shift,intelScene,200000,knownPlate);
    expect(!patrolIntel.matches(shift,car,L"KLTEST") && !takeIntel()); // Expired, still cooling down.
    patrolIntel.tick(player,true,shift,intelScene,251000,knownPlate);
    const auto nextBulletin=takeIntel();
    expect(nextBulletin && nextBulletin->clips.front()=="intel-bolo");
    scanTraffic(player,true,shift,knownPlate);
    const auto frontHit=takeIntel();
    expect(frontHit && frontHit->text.find(L"Front ALPR")!=std::wstring::npos && result()==L"Plate scanner / KLTEST");
    lastScannedCar={};
    expect(patrolIntel.lookoutPin.id);
    patrolIntel.tick(player,true,shift,intelScene,266000,knownPlate);
    expect(!patrolIntel.lookoutPin.id);
    patrolIntel.tick(player,false,shift+1,intelScene,267000,knownPlate);
    expect(!patrolIntel.matches(shift,car,L"KLTEST") && !takeIntel());
    patrolIntel={};padPosition=oldPad;
    puts("Simulated traffic briefing, front and rear full ALPR matches, expiry, traffic, stolen and shop pursuit updates passed.");
}
