static void exerciseRadioRequests() {
    auto pick=[](const wchar_t* label) {
        const auto& rows=choices(state);
        auto row=std::find_if(rows.begin(),rows.end(),[&](const Choice& c){return std::wstring_view(c.label)==label;});
        require(row!=rows.end());selected=static_cast<size_t>(row-rows.begin());activate();
    };
    using A=patrol::Action;
    const std::pair<const wchar_t*,A> orders[]{
        {L"Patrol backup",A::RequestGround},{L"Airship",A::RequestAir},{L"EMS",A::RequestEMS},
        {L"Fire department",A::RequestFire},{L"Tow truck (hook)",A::Tow},{L"Load onto flatbed",A::Flatbed},{L"Coroner",A::Coroner},
        {L"Roadblock with spikes",A::Roadblock},{L"Partner, call or dismiss",A::Partner}
    };
    const auto previousCall=followUpStop;
    state=State::Available;gpsStatus=gps::Result::Idle;menu=Page::Radio;opened=true;
    patrol::captureActions=true;
    pick(L"Request assistance");require(menu==Page::Requests && requestsOrigin==Page::Radio);
    for(const auto& order:orders) {
        patrol::capturedAction.reset();pick(order.first);
        require(menu==Page::Requests && patrol::capturedAction && patrol::capturedAction->action==order.second &&
                patrol::capturedAction->key==0 && !patrol::capturedAction->target.valid());
    }
    patrol::capturedAction.reset();pick(L"Motorcycle backup");
    require(patrol::capturedAction && patrol::capturedAction->action==A::RequestGround && patrol::capturedAction->key==patrol::MotorcycleBackup);
    pick(L"Radio traffic");require(menu==Page::Transmissions);
    auto back=[] {require(capture(VK_LEFT,true) && capture(VK_LEFT,false));tick();};
    back();require(menu==Page::Requests);back();require(menu==Page::Radio);
    pick(L"Traffic stop");pick(L"Talk to person");
    require(menu==Page::Dialogue && dialogueOrigin==Page::Traffic && patrol::capturedAction->action==A::Talk &&
            unsigned(patrol::capturedAction->key)==1);
    back();require(menu==Page::Traffic);

    // A scene question uses the script-selected patient and its menu epoch.
    // A simultaneous GPS/service notice cannot replace their reply on the handset.
    followUpStop=townStopById("KL-MED");state=State::Scene;menu=Page::Radio;
    pick(L"Police services");pick(L"Talk to person");
    require(menu==Page::Dialogue && dialogueOrigin==Page::Patrol && patrol::capturedAction->action==A::Talk &&
            unsigned(patrol::capturedAction->key)==0);
    const Ped patient{81,2};
    patrol::simulatedReply=patrol::Conversation{44,patient,L"Medical patient",L"I feel dizzy.",{{L"When did it start?",3}}};
    positionNote=L"GPS updated";
    require(std::wstring_view(detail())==L"I feel dizzy.");
    expectRow(L"I feel dizzy.");pick(L"When did it start?");
    require(patrol::capturedAction->action==A::TalkChoice && patrol::capturedAction->key==((uint64_t(44)<<32)|3) &&
            patrol::capturedAction->target==patient);
    pick(L"End conversation");require(menu==Page::Patrol && state==State::Scene);
    patrol::simulatedReply.reset();patrol::captureActions=false;patrol::capturedAction.reset();
    followUpStop=previousCall;state=State::Available;menu=Page::Radio;opened=false;
    // 0.7.0 Test 7: an H press that cannot talk leaves one reason line, then nothing.
    patrol::focusForTest={};talkMiss=nullptr;
    require(!capture('H',true) && talkMiss && std::string_view(talkMiss).find("no talkable person")!=std::string_view::npos);
    capture('H',false);tick();
    require(!talkMiss && !opened && !pendingTalk.ped.valid());
    {
        // R9: an intake or report that finishes in the background keeps the highlighted row on unrelated
        // pages. The Radio page (its rows change) and the notebook (a new first entry) still reset.
        const auto savedNotebook=notebook;const auto savedRoute=assignedWaypoint;const auto* savedOutcome=filedOutcome;
        const auto savedNotice=notice;const auto savedNoticeUntil=noticeUntil,savedOffer=nextOffer;
        const unsigned savedCleared=shiftCleared,savedIntakes=shiftIntakes;
        opened=true;gpsStatus=gps::Result::Idle;assignedWaypoint.reset();
        auto finishIntake=[](State from,Page on,size_t row,bool forCall){
            state=from;menu=on;selected=row;
            if(from==State::Reported)filedOutcome=L"Subjects booked.";
            patrol::bookingForTest=forCall;
            const auto intakesBefore=shiftIntakes;
            tick();
            require(!patrol::bookingForTest && shiftIntakes==intakesBefore+1 && state==State::Available && menu==on);
        };
        // One suspect is booked while another got away: the call stays open. With nobody on the run it closes.
        for(bool away:{true,false}){
            state=State::Scene;menu=Page::Requests;selected=4;patrol::bookingForTest=true;
            patrol::statusForTest=patrol::IncidentStatus{L"One robber in custody. One escaped.",true,true,1,0,-1,-1,away};
            tick();require(state==(away?State::Scene:State::Available));
        }
        patrol::statusForTest.reset();
        for(State from:{State::Available,State::Busy,State::Reported}) {
            const bool forCall=from==State::Reported;
            for(Page on:{Page::Requests,Page::K9}) {finishIntake(from,on,4,forCall);require(selected==4);}
            finishIntake(from,Page::Radio,2,forCall);require(selected==0);
        }
        notebook={{L"First",L"One"},{L"Second",L"Two"}};refreshNotebook();
        finishIntake(State::Reported,Page::Notebook,1,true);
        require(selected==0 && notebook.size()==3 && notebook.front().outcome==L"Subjects booked.");
        state=State::Scene;menu=Page::Requests;selected=4;
        fileReport(L"Subjects booked.");require(state==State::Reported && selected==4);
        state=State::Scene;menu=Page::Radio;selected=2;
        fileReport(L"Subjects booked.");require(state==State::Reported && selected==0);
        notebook=savedNotebook;refreshNotebook();assignedWaypoint=savedRoute;filedOutcome=savedOutcome;
        notice=savedNotice;noticeUntil=savedNoticeUntil;nextOffer=savedOffer;
        shiftCleared=savedCleared;shiftIntakes=savedIntakes;positionNote.clear();
        followUpStop=previousCall;state=State::Available;menu=Page::Radio;selected=0;opened=false;
        puts("Background intake and report completion keep the highlighted row on other pages; Radio and notebook still reset.");
    }
    puts("Radio routed eight services including the spike roadblock, returned from radio traffic, and addressed the patient's follow-up.");
}
