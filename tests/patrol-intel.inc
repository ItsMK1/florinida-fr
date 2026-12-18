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
    // 0.7.0: the native returns road ids. [RoadIds] maps them to [Streets] label keys.
    struct StreetRow {const wchar_t* section;const wchar_t* key;const wchar_t* value;};
    const StreetRow streetRows[]{
        {L"RoadIds",L"37b245a5",L"d3753add"},{L"RoadIds",L"5eadf836",L"eeb86544"},
        {L"RoadIds",L"ffe5560c",L"02dd0428"},{L"RoadIds",L"22222222",L"0badf00d"},{L"RoadIds",L"33333333",L"xyz"},
        {L"Streets",L"d3753add",L"Sunbelt Hwy"},{L"Streets",L"eeb86544",L"I-97"},{L"Streets",L"02dd0428",L"Peach Palm Dr"},
        {L"Streets",L"099123bb",L"the highway between Key Lento and US-1"},
        {L"Streets",L"22222222",L"Old Table Rd"},{L"Streets",L"33333333",L"Bad Alias Rd"}};
    for(const auto& streetRow:streetRows)
        expect(WritePrivateProfileStringW(streetRow.section,streetRow.key,streetRow.value,streetIni));
    auto spokenStreet=[&](unsigned road){
        IntelReport aliasEvent{ReportKind::Pursuit,L"",{}};
        PatrolIntel::location(aliasEvent,{-2140.f,-5225.f,4.f,0},road,streetIni);
        return std::pair{aliasEvent.text,aliasEvent.clips.back()};
    };
    expect(spokenStreet(0x37b245a5u)==std::pair{std::wstring(L"on Sunbelt Hwy"),std::string("intel-st-d3753add")});
    expect(spokenStreet(0x5eadf836u)==std::pair{std::wstring(L"on I-97"),std::string("intel-st-eeb86544")});
    expect(spokenStreet(0xffe5560cu)==std::pair{std::wstring(L"on Peach Palm Dr"),std::string("intel-st-02dd0428")});
    // Descriptive entry with no alias, alias to a missing label, and a malformed alias keep the road key.
    expect(spokenStreet(0x099123bbu)==std::pair{std::wstring(L"on the highway between Key Lento and US-1"),std::string("intel-st-099123bb")});
    expect(spokenStreet(0x22222222u)==std::pair{std::wstring(L"on Old Table Rd"),std::string("intel-st-22222222")});
    expect(spokenStreet(0x33333333u)==std::pair{std::wstring(L"on Bad Alias Rd"),std::string("intel-st-33333333")});
    expect(spokenStreet(0x44444444u)==std::pair{std::wstring(L"near Arrow Gas"),std::string("intel-gas")}); // Unknown: landmark, no hex.
    // Shared offer survey: "near" street for surveyed points, nothing elsewhere.
    expect(dispatchSites::nearStreet({-2003.62f,-5352.98f}) && std::string(dispatchSites::nearStreet({-2003.62f,-5352.98f})->key)=="near-cc3b5cd0");
    expect(std::wstring(dispatchSites::nearStreet(dispatchSites::sites[13].point)->text)==L"Near Sunset Dr");
    expect(!dispatchSites::nearStreet({-2538.6f,-5858.3f}));
    for(const auto& site:dispatchSites::sites)expect(dispatchSites::nearStreet(site.point));
    // BOLO announces the street from the same table next to the plugin.
    wchar_t streetDir[MAX_PATH]{};
    expect(GetTempFileNameW(streetRoot,L"frd",0,streetDir) && DeleteFileW(streetDir) && CreateDirectoryW(streetDir,nullptr));
    const std::wstring boloTable=std::wstring(streetDir)+L"\\Florinida FR-streets.ini";
    expect(CopyFileW(streetIni,boloTable.c_str(),FALSE));
    expect(DeleteFileW(streetIni));
    padPosition.y=60.f;
    patrolIntel.tick(player,true,shift,intelScene,1000,knownPlate);
    expect(!takeIntel());
    patrolIntel.tick(player,true,shift,intelScene,11000,knownPlate);
    expect(!takeIntel() && !patrolIntel.lookoutPin.id); // Outside 43.75 m front reader range.
    padPosition.y=35.f;
    patrolIntel.nextLookout=11000;
    static const auto boloCall=vh::runtime.call;
    vh::runtime.call=[]()->uint64_t*{
        if(current!=0x4B3E1B3FD14BEF8Dull)return boloCall();
        *reinterpret_cast<uint64_t*>(args[2])=0x37b245a5u; // Real alias in [RoadIds].
        *reinterpret_cast<uint64_t*>(args[3])=0;
        std::fill(std::begin(ret),std::end(ret),0);
        return ret;
    };
    const auto boloRecords=recordsPath;
    recordsPath=std::wstring(streetDir)+L"\\records.sqlite3";
    patrolIntel.tick(player,true,shift,intelScene,11000,knownPlate);
    recordsPath=boloRecords;vh::runtime.call=boloCall;
    expect(DeleteFileW(boloTable.c_str()) && RemoveDirectoryW(streetDir));
    const auto briefing=takeIntel();
    expect(briefing && briefing->text.find(L"m ahead, on Sunbelt Hwy.")!=std::wstring::npos &&
           briefing->clips.back()=="intel-st-d3753add");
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
