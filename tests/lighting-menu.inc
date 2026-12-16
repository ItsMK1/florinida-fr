static void exerciseLightingMenu(){
    wchar_t tmp[MAX_PATH]{},file[MAX_PATH]{};
    require(GetTempPathW(MAX_PATH,tmp) && GetTempFileNameW(tmp,L"frl",0,file));
    const auto previous=settingsPath;
    const auto originalBindings=rowBindings;
    const auto initial=patrol::emergencySpill();
    settingsPath=file;
    require(WritePrivateProfileStringW(L"Keyboard",L"MarkTow",L"0x46",file));
    auto tap=[](UINT key){require(capture(key,true) && capture(key,false));tick();};
    opened=true;state=State::Available;gpsStatus=gps::Result::Idle;
    changePage(Page::Patrol);
    patrol::setEmergencySpill(1);
    tap(VK_UP);expectRow(L"Dispatch settings"); // 0.6.0 row appended after lighting.
    tap(VK_UP);expectRow(L"Emergency lighting");tap(VK_RETURN);
    require(menu==Page::Lighting && selected==1);
    expectRow(L"Brightness Low / Standby");
    for(auto scan:{L"Plate scanner / TEST 1",L"Rear plate scanner / TEST 2"}){
        showServiceReply(scan);
        expectRow(L"Brightness Low / Standby");
    }
    showServiceReply(L"Could not save the setting.");
    showServiceReply(L"Plate scanner / TEST 3");
    require(std::wstring_view(detail())==L"Could not save the setting.");
    positionNote.clear();
    patrol::simulatedSpill=true;expectRow(L"Brightness Low / Active");patrol::simulatedSpill=false;
    for(unsigned level:{2u,3u,0u,1u}){
        if(level==0){
            patrol::captureActions=true;
            for(unsigned mode=1;mode<=5;++mode){
                tap(VK_DOWN);require(selected==mode+3);
                patrol::capturedAction.reset();tap(VK_RETURN);
                require(patrol::capturedAction && patrol::capturedAction->action==patrol::Action::FlashPattern &&
                        patrol::capturedAction->key==mode && patrol::emergencySpill()==3);
            }
            patrol::captureActions=false;patrol::capturedAction.reset();
        }
        tap(VK_DOWN);require(selected==level);
        tap(VK_RETURN);
        require(menu==Page::Lighting && state==State::Available && patrol::emergencySpill()==level);
        require(GetPrivateProfileIntW(L"Lighting",L"EmergencySpill",42,file)==level);
        require(GetPrivateProfileIntW(L"Keyboard",L"MarkTow",0,file)==0x46);
        require(std::wstring_view(detail()).find(level?L"Standby":L"Off.")!=std::wstring_view::npos);
    }
    tap(VK_LEFT);require(menu==Page::Patrol);
    showServiceReply(L"Plate scanner / TEST 4");
    require(positionNote==L"Plate scanner / TEST 4");
    changePage(Page::Lighting);tap(VK_DOWN);tap(VK_DOWN);
    require(selected==3);
    const auto press=[](UINT key){require(editKey(key,true) && editKey(key,false));};
    // Preserve previously assigned brightness shortcuts. F2 now cycles patterns.
    startRowEdit();require(editingRow.has_value());press(VK_F9);
    rowBindings={};loadRowBindings();
    require(rowBindings[VK_F9] && rowBindings[VK_F9]->page==Page::Lighting && rowBindings[VK_F9]->label==L"High");
    closeRadio();releaseHold();
    press(VK_F9);activateShortcut();
    require(opened && menu==Page::Lighting && patrol::emergencySpill()==3);
    require(GetPrivateProfileIntW(L"Lighting",L"EmergencySpill",42,file)==3);
    tap(VK_DOWN);tap(VK_DOWN);require(selected==5);
    expectRow(L"Pattern / Scene");expectRow(L"F2 cycles four patterns.");expectRow(L"F2 Cycle");
    patrol::captureActions=true;patrol::capturedAction.reset();
    press(VK_F2);
    require(!editingRow && patrol::capturedAction && patrol::capturedAction->action==patrol::Action::CyclePattern);
    closeRadio();releaseHold();
    patrol::capturedAction.reset();
    require(!editKey(VK_F2,true) && !editKey(VK_F2,false));
    patrol::simulatedDriver=true;
    phoneRequested=true;require(!editKey(VK_F2,true) && !editKey(VK_F2,false));phoneRequested=false;
    state=State::Off;require(!editKey(VK_F2,true) && !editKey(VK_F2,false));state=State::Available;
    KBDLLHOOKSTRUCT key{};key.vkCode=VK_F2;
    auto raw=[&](WPARAM event){return keyInput(HC_ACTION,event,reinterpret_cast<LPARAM>(&key));};
    require(!patrol::capturedAction && raw(WM_KEYDOWN)==1);
    require(patrol::capturedAction && patrol::capturedAction->action==patrol::Action::CyclePattern);
    patrol::capturedAction.reset();
    require(raw(WM_KEYDOWN)==1 && raw(WM_KEYUP)==1 && !patrol::capturedAction);
    press(VK_F2);
    require(patrol::capturedAction && patrol::capturedAction->action==patrol::Action::CyclePattern &&
            !opened && !editingRow && !pendingShortcut && patrol::emergencySpill()==3);
    patrol::simulatedDriver=false;
    patrol::captureActions=false;patrol::capturedAction.reset();
    rowBindings=originalBindings;patrol::setEmergencySpill(1);
    settingsPath.clear();toggle(Page::Lighting);changePage(Page::Lighting);tap(VK_DOWN);tap(VK_RETURN);
    require(patrol::emergencySpill()==2 && positionNote.find(L"this session")!=positionNote.npos);
    settingsPath=previous;patrol::setEmergencySpill(initial);
    closeRadio();releaseHold();
    require(DeleteFileW(file)!=0);
    puts("Radio brightness, saved shortcuts and direct F2 cycling passed including held-key suppression, duty and driver checks.");
}
