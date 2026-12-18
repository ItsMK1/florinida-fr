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
        {L"Roadblock with spikes",A::Roadblock}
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
    puts("Radio routed eight services including the spike roadblock, returned from radio traffic, and addressed the patient's follow-up.");
}
