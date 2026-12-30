static void exerciseRadioHotkeys(){
    wchar_t temp[MAX_PATH]{},file[MAX_PATH]{};
    require(GetTempPathW(MAX_PATH,temp) && GetTempFileNameW(temp,L"ffr",0,file));
    const auto originalPath=settingsPath;
    settingsPath=file;
    const auto originalKeys=keys;
    const auto originalBindings=rowBindings;
    const auto press=[](UINT vk){
        require(!typingHeld[vk]); // a key left down by an earlier case would be taken as a repeat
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
    {
        // A siren box key may double with one used on foot, at a station or in the radio, never with another driving key.
        const auto kept=keys;keys.fill(0);keys[SirenHorn]='E';keys[FleetPickup]='E';keys[QuickRadar]=VK_NUMPAD9;
        require(!resolveKeyConflict(SirenHorn,"Siren box") && mayShare(SignalHazards,PhoneBack) && !mayShare(SirenHorn,Phone));
        require(isRadioKey('E') && !(keys[FleetPickup]=0,isRadioKey('E'))); // the game keeps a siren key while the radio is open
        startControlEdit(SirenTone);press(VK_NUMPAD9);require(!keys[SirenTone] && positionNote.find(L"already bound")!=positionNote.npos);
        press(VK_ESCAPE);keys[SirenTone]=VK_NUMPAD9;require(resolveKeyConflict(SirenTone,"Siren box") && !keys[SirenTone] && keys[QuickRadar]==VK_NUMPAD9);
        // Left Alt can be put back on the siren, and nowhere else. H on a siren key leaves talking alone.
        startControlEdit(SirenSound);require(saveEditedKey(VK_LMENU) && keys[SirenSound]==VK_LMENU);
        startControlEdit(HighBeams);require(!saveEditedKey(VK_LMENU));clearBindingInput();
        keys[HighBeams]='H';require(hFree());keys[Phone]='H';require(!hFree());
        keys[Phone]=0;keys[Headlights]='H';require(resolveKeyConflict(Headlights,"Headlights") && !keys[Headlights] && keys[HighBeams]=='H');
        // No controller reads as every button: that is no siren key. Another trainer's open menu blocks them all.
        keys.fill(0);const auto keptChords=chords;const UINT keptPad=lastPadButtons;chords[SirenHorn]=XINPUT_GAMEPAD_B;
        lastPadButtons=padValid;sendSirenKeys();require(!patrol::lastSirenKeys);
        lastPadButtons=XINPUT_GAMEPAD_B;sendSirenKeys();require(patrol::lastSirenKeys==sirenBox::Horn);
        chords=keptChords;lastPadButtons=keptPad;
        keys=kept;refreshControlLabels();positionNote.clear();
    }
    {
        // My changed keys: only what differs from the defaults. Hotkeys itself still lists everything.
        const auto everything=choices(state).size();
        const auto keptKeys=keys,keptChords=chords;const auto keptRows=rowBindings;const auto keptPads=padRows;
        defaultKeys=keys;defaultKeys[FieldAction]=VK_NUMPAD0;defaultChords=chords;rowBindings={};padRows={};
        changePage(Page::Patrol);pick(L"My changed keys");activate();
        require(menu==Page::Hotkeys && choices(state).size()==1 && choices(state)[0].tool==Tool::EditBinding && choices(state)[0].arg==FieldAction);
        require(std::wstring(choices(state)[0].label).find(L"F9")!=std::wstring::npos);
        keys[FieldAction]=VK_NUMPAD0;require(choices(state).size()==1 && choices(state)[0].tool==Tool::Empty);
        keys=keptKeys;chords=keptChords;rowBindings=keptRows;padRows=keptPads;
        changePage(Page::Patrol);changePage(Page::Hotkeys);require(choices(state).size()==everything);
    }
    {
        // Through the real hook: Enter opens the editor on the tick after its key-down, so its repeat and
        // release arrive while editing. Neither is the new key, and the next Enter still works.
        const auto hook=[](UINT vk,bool down){
            KBDLLHOOKSTRUCT k{};k.vkCode=vk;
            return keyInput(HC_ACTION,down?WM_KEYDOWN:WM_KEYUP,reinterpret_cast<LPARAM>(&k))==1;
        };
        keyEvents.clear();selected=size_t(FieldAction);
        for(int visit=0;visit<2;++visit){
            require(hook(VK_RETURN,true));tick();require(editingControl==FieldAction);
            const auto prompt=positionNote;
            require(hook(VK_RETURN,true) && editingControl==FieldAction && positionNote==prompt);
            require(!hook('W',false)); // held since before the editor: the game gets its release
            require(hook(VK_RETURN,false) && !captured[VK_RETURN] && editingControl==FieldAction);
            require(hook(VK_ESCAPE,true) && hook(VK_ESCAPE,false));tick();require(opened && !editingControl);
        }
        require(keys[FieldAction]==VK_F9);
        // With no key being changed, Esc steps back in the radio instead of opening the game's pause menu over it.
        require(menu==Page::Hotkeys && hook(VK_ESCAPE,true) && hook(VK_ESCAPE,true) && hook(VK_ESCAPE,false));
        tick();require(opened && menu!=Page::Hotkeys && menu==hotkeysOrigin);
        for(int modifier:{VK_CONTROL,VK_MENU}){ // Windows shortcuts such as Ctrl+Shift+Esc
            heldPhysical=modifier;require(!hook(VK_ESCAPE,true) && !hook(VK_ESCAPE,false));heldPhysical=0;
        }
        // Radio closed: Esc is the game's again.
        opened=false;require(!hook(VK_ESCAPE,true) && !hook(VK_ESCAPE,false));
        // Unless the settings file binds it.
        const auto toggleKey=std::exchange(keys[Toggle],UINT(VK_ESCAPE));
        require(hook(VK_ESCAPE,true) && hook(VK_ESCAPE,false));keyEvents.clear();keys[Toggle]=toggleKey;
        opened=true;changePage(Page::Hotkeys);
    }
    {
        // R9: Browse up and Phone open share Up by default, so either can be moved and put back.
        keys[Up]=keys[Phone]=VK_UP;keys[Down]=VK_DOWN;keys[Back]=VK_LEFT;keys[PhoneBack]=VK_BACK;
        for(Control moved:{Up,Phone}){
            const Control other=moved==Up?Phone:Up;
            startControlEdit(moved);press(VK_F18);require(!editingControl && keys[moved]==VK_F18 && keys[other]==VK_UP);
            startControlEdit(moved);press(VK_UP);require(!editingControl && keys[moved]==VK_UP && keys[other]==VK_UP);
            require(GetPrivateProfileIntW(L"Keyboard",controlNames[moved],0,file)==VK_UP);
        }
        // Only that pair may share. Every other conflict is still refused, including a third user of Up.
        const auto refused=[&](Control control,UINT vk){
            const UINT kept=keys[control];
            startControlEdit(control);press(vk);
            require(editingControl==control && keys[control]==kept && positionNote.find(L"already bound")!=positionNote.npos);
            press(VK_ESCAPE);require(!editingControl);
        };
        refused(Down,VK_UP);refused(Up,VK_DOWN);refused(Up,VK_BACK);refused(Phone,VK_BACK);refused(Phone,VK_LEFT);
        refused(Phone,selectAlt);refused(QuickSeat,VK_UP);
        const auto savedRow=rowBindings[VK_F20];
        rowBindings[VK_F20]=RowBinding{Page::Requests,L"EMS"};
        refused(Up,VK_F20);refused(Phone,VK_F20);
        rowBindings[VK_F20]=savedRow;
        keys[Up]=VK_F18;keys[QuickSeat]=VK_UP;refused(Up,VK_UP);
    }
    clearBindingInput();settingsPath=originalPath;keys=originalKeys;rowBindings=originalBindings;refreshControlLabels();
    patrol::captureActions=false;patrol::capturedAction.reset();closeRadio();releaseHold();
    require(DeleteFileW(file)!=0);
    puts("Radio bindings passed: assign, conflict, reload, direct field dispatch, numbered selection, rebind, cancel and clear.");
}
