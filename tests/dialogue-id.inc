{
    // Exercise the live Talk row with the same genuine and false cards used above.
    patrol::captureActions=true;
    auto runByRadio=[] {
        const auto& options=choices(state);
        auto it=std::find_if(options.begin(),options.end(),[](const Choice& c){
            return std::wstring_view(c.label)==L"Run ID by radio";
        });
        require(it!=options.end());
        selected=static_cast<size_t>(it-options.begin());
        activate();
    };
    for(bool mismatch:{false,true}) {
        const Ped who{mismatch?92u:91u,4};
        patrol::simulatedReply=patrol::Conversation{mismatch?87u:86u,who,L"Civilian",L"Hello",{{L"Continue",1}}};
        changePage(Page::Dialogue);
        const auto checksBefore=shiftIDs;
        runByRadio();
        require(patrol::capturedAction && patrol::capturedAction->action==patrol::Action::AskID &&
                patrol::capturedAction->target==who);
        patrol::capturedAction.reset();
        runByRadio();require(!patrol::capturedAction);
        const patrol::PresentedSubject card{who,!mismatch,mismatch?54u:53u};
        terminal::receiveLicense(card);
        const auto expected=mismatch?L"does not match":L"No active warrants";
        require(menu==Page::Dialogue && shiftIDs==checksBefore+1 && std::wstring_view(detail()).find(expected)!=std::wstring_view::npos);
        require(radioTraffic.front().find(expected)!=std::wstring::npos);
        terminal::receiveLicense(card);require(shiftIDs==checksBefore+1);
        runByRadio();
        ++patrol::simulatedReply->epoch;
        terminal::receiveLicense(card);
        require(shiftIDs==checksBefore+1 && std::wstring_view(detail())==L"Hello");
    }
    patrol::capturedAction.reset();patrol::simulatedReply.reset();patrol::captureActions=false;
    changePage(Page::MDT);
    const std::wstring testPlate=L"BOL012";
    terminal::db.identify(testPlate,true);
    terminal::db.registration(testPlate);
    terminal::db.query("UPDATE registrations SET bolo='No active bulletin' WHERE plate=?",{testPlate});
    terminal::go(S::Plate);terminal::plateRequested=true;
    patrol::PlateScan liveScan;liveScan.plate=testPlate;liveScan.bulletin=true;
    terminal::receivePlate(liveScan);
    require(terminal::screen()==S::Registration && terminal::plateDetails.at(3).second==L"Active bulletin");
    require(radioTraffic.front().find(L"Active bulletin")!=std::wstring::npos);
    terminal::refresh();
    require(terminal::plateDetails.at(3).second==L"Active bulletin");
    require(terminal::db.registration(testPlate).at(3)==L"No active bulletin");
    require(terminal::back());terminal::plateRequested=true;
    liveScan.bulletin=false;
    terminal::receivePlate(liveScan);
    require(terminal::plateDetails.at(3).second==L"No active bulletin");
    // Persons: the driver of the vehicle ahead, the same record their ID gives, without a radio check or a plate.
    require(terminal::back());terminal::go(S::Name);terminal::refresh();
    const auto spoken=radioTraffic.front();
    const auto readDriver=[]{const auto& list=choices(state);selected=size_t(std::find_if(list.begin(),list.end(),[](const Choice& c){return std::wstring_view(c.label)==L"Look up driver of vehicle ahead";})-list.begin());activate();};
    readDriver();liveScan.driver={};terminal::receivePlate(liveScan);
    require(terminal::screen()==S::Name && positionNote.find(L"Nobody is driving")==0);
    terminal::receivePlate(liveScan);require(terminal::screen()==S::Name); // one press, one answer
    readDriver();liveScan.driver=Ped{8123,1};terminal::receivePlate(liveScan);
    require(terminal::screen()==S::Person && terminal::person==terminal::identifyContact(liveScan.driver) && terminal::plate.empty() && radioTraffic.front()==spoken);
    const auto driverRecord=terminal::person;
    require(terminal::back() && terminal::screen()==S::Name);readDriver();terminal::receivePlate(liveScan);
    require(terminal::person==driverRecord);
    puts("Manual radio ID stayed with the conversation. Duplicate and stale replies ignored. Live BOLO stayed with its scan.");
}
