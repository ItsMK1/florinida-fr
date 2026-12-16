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
    puts("Manual radio ID stayed with the conversation. Duplicate and stale replies ignored. Live BOLO stayed with its scan.");
}
