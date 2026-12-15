static void exerciseRadioHotkeys(){
    wchar_t temp[MAX_PATH]{},file[MAX_PATH]{};
    require(GetTempPathW(MAX_PATH,temp) && GetTempFileNameW(temp,L"ffr",0,file));
    const auto originalPath=settingsPath;
    settingsPath=file;
    const auto originalKeys=keys;
    const auto originalBindings=rowBindings;
    const auto press=[](UINT vk){
        require(editKey(vk,true));
        require(editKey(vk,false));
    };
    auto pick=[](const wchar_t* label){
        const auto& options=choices(state);
        auto row=std::find_if(options.begin(),options.end(),[&](const Choice& c){return std::wstring_view(c.label)==label;});
        require(row!=options.end());selected=size_t(row-options.begin());
    };
    opened=true; ownsHold=true; phoneRequested=false; state=State::Available; menu=Page::Requests;
    gpsStatus=gps::Result::Idle; positionNote.clear();
    patrol::captureActions=true;patrol::capturedAction.reset();
    pick(L"Fire department");
    require(!editKey(VK_F2,true) && !editKey(VK_F2,false) && !editingRow);
    require(WritePrivateProfileStringW(L"Keyboard",L"Freeze",L"0x76",file));
    require(WritePrivateProfileStringW(L"RadioActions",L"119",L"0|Legacy",file));
    loadRowBindings();require(!keyboardBinding(L"Freeze",0) && !rowBindings[VK_F8]);
    press(VK_F3);require(editingRow && !editingControl);
    for(UINT key:{VK_F7,VK_F8})require(!editKey(key,true) && !editKey(key,false) && editingRow);
    press(keys[Toggle]);require(editingRow && positionNote.find(L"already bound")!=positionNote.npos);
    press(VK_F9); require(!editingRow && rowBindings[VK_F9] && rowBindings[VK_F9]->page==Page::Requests);
    rowBindings={};loadRowBindings();require(rowBindings[VK_F9] && rowBindings[VK_F9]->label==L"Fire department");
    press(VK_F9);activateShortcut();
    require(patrol::capturedAction && patrol::capturedAction->action==patrol::Action::RequestFire);
    patrol::capturedAction.reset();
    closeRadio();releaseHold();
    press(VK_F9);activateShortcut();
    require(opened && menu==Page::Requests && patrol::capturedAction && patrol::capturedAction->action==patrol::Action::RequestFire);
    pick(L"Fire department");press(VK_F3);press(VK_DELETE);require(!rowBindings[VK_F9]);
    loadRowBindings();require(!rowBindings[VK_F9]);
    // Every row also has an accelerator even before the player customizes keys.
    require(!editKey(VK_LMENU,true));press('2');require(!editKey(VK_LMENU,false));
    activateShortcut();require(patrol::capturedAction && patrol::capturedAction->action==patrol::Action::RequestAir);
    changePage(Page::Traffic);pick(L"Radio plate check");
    press(VK_F3);press(VK_F9);closeRadio();releaseHold();
    patrol::capturedAction.reset();
    press(VK_F9);activateShortcut();
    require(!opened && !ownsHold && patrol::capturedAction && patrol::capturedAction->action==patrol::Action::RadioPlate);
    toggle(Page::Traffic);pick(L"Radio plate check");press(VK_F3);press(VK_DELETE);
    changePage(Page::Hotkeys);
    startControlEdit(FieldAction);press(VK_F9);require(keys[FieldAction]==VK_F9);
    require(GetPrivateProfileIntW(L"Keyboard",L"FieldAction",0,file)==VK_F9);
    startControlEdit(FieldAction);press(VK_ESCAPE);require(keys[FieldAction]==VK_F9 && !editingControl);
    clearBindingInput();settingsPath=originalPath;keys=originalKeys;rowBindings=originalBindings;refreshControlLabels();
    patrol::captureActions=false;patrol::capturedAction.reset();closeRadio();releaseHold();
    require(DeleteFileW(file)!=0);
    puts("Radio bindings passed: assign, conflict, reload, direct field dispatch, numbered selection, rebind, cancel and clear.");
}
