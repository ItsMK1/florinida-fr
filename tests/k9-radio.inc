// 0.8.0 K9 Patrol radio page (native port of DutchxArms' K9 Patrol 0.8.20). Uses the confirm.cpp
// k9Status/sendK9 seam: no backend, dog or game. Covers navigation, every command with the pinned status,
// refusal feedback, on-duty gating, lethal attack as its own row only, F3 and controller shortcuts
// (open and closed), reload across the Hotkeys page-id boundary and no E or F9 takeover.
static void exerciseK9Radio(){
    using A=patrol::Action;
    wchar_t temp[MAX_PATH]{},file[MAX_PATH]{};
    require(GetTempPathW(MAX_PATH,temp) && GetTempFileNameW(temp,L"ffr",0,file));
    const auto savedPath=settingsPath;const auto savedBindings=rowBindings;const auto savedPads=padRows;
    const auto savedSample=padSample;const auto savedChords=chords;const auto savedState=state;
    const bool savedPickup=nearPickup,savedGas=nearGas;
    settingsPath=file;rowBindings={};padRows.clear();
    patrol::k9Capture=true;patrol::k9Accept=true;patrol::k9Sent.clear();
    patrol::k9ForTest={};patrol::k9ForTest.generation=3;patrol::k9ForTest.serial=9;patrol::k9ForTest.dog={21,1};
    patrol::k9ForTest.onFoot=true;patrol::k9ForTest.text=L"K9 at heel. Auto ride on.";
    const auto press=[](UINT vk){require(editKey(vk,true));require(editKey(vk,false));};
    auto pick=[](const wchar_t* label){
        const auto& options=choices(state);
        auto row=std::find_if(options.begin(),options.end(),[&](const Choice& c){return std::wstring_view(c.label)==label;});
        require(row!=options.end());selected=size_t(row-options.begin());
    };
    const auto goBack=[]{require(capture(VK_LEFT,true) && capture(VK_LEFT,false));tick();};
    opened=true;ownsHold=true;phoneRequested=false;state=State::Available;menu=Page::Patrol;positionNote.clear();

    // Police services: K9 Patrol appended after the older rows, so earlier row numbers and shortcuts are unchanged.
    require(std::wstring_view(choices(state).front().label)==L"Ask for ID" && std::wstring_view(choices(state)[6].label)==L"K9 Patrol");
    pick(L"K9 Patrol");activate();
    require(menu==Page::K9 && std::wstring_view(title())==L"K9 PATROL" && std::wstring_view(detail())==L"K9 at heel. Auto ride on.");
    // Every command is its own stable row in contract order, sent once with the status on screen.
    const A order[]{A::K9Spawn,A::K9Adopt,A::K9Recall,A::K9Stay,A::K9Sit,A::K9Lie,A::K9Heal,A::K9Track,A::K9Contain,
                    A::K9Tackle,A::K9Attack,A::K9Enter,A::K9Exit,A::K9Auto,A::K9Distance,A::K9Dismiss};
    const auto& k9Rows=choices(state);
    require(k9Rows.size()==std::size(order));
    for(size_t i=0;i<k9Rows.size();++i){
        require(k9Rows[i].tool==Tool::K9Command && k9Rows[i].arg==int(order[i]));
        selected=i;activate();
        const auto& sent=patrol::k9Sent.back();
        require(patrol::k9Sent.size()==i+1 && sent.first==order[i] && sent.second.generation==3 &&
                sent.second.serial==9 && sent.second.dog==patrol::k9ForTest.dog && positionNote.empty());
    }
    // Lethal attack is one named row; repeated Tackle never escalates.
    require(std::count_if(k9Rows.begin(),k9Rows.end(),[](const Choice& c){return c.arg==int(A::K9Attack);})==1);
    pick(L"Attack target (lethal)");require(k9Rows[selected].arg==int(A::K9Attack));
    patrol::k9Sent.clear();pick(L"Tackle target");activate();activate();
    require(patrol::k9Sent.size()==2 && std::none_of(patrol::k9Sent.begin(),patrol::k9Sent.end(),[](const auto& s){return s.first==A::K9Attack;}));
    // Heal K9 restores the dog's health (Recall is the heel command): its own row, its own action.
    patrol::k9Sent.clear();pick(L"Heal K9");activate();
    require(patrol::k9Sent.size()==1 && patrol::k9Sent.front().first==A::K9Heal);
    // A refusal's reason goes to patrol::result() for tick(); the radio shows only a generic note and
    // never presents the dog's state text as the reason. Success clears it and the live state shows.
    patrol::k9Accept=false;patrol::k9ForTest.text=L"Following";
    pick(L"Track target");activate();
    require(positionNote==L"K9 command refused." && std::wstring_view(detail())==L"K9 command refused.");
    patrol::k9Accept=true;patrol::k9ForTest.text=L"Tracking";activate();
    require(positionNote.empty() && std::wstring_view(detail())==L"Tracking");
    // Back returns to Police services, or to the traffic stop it came from.
    goBack();require(menu==Page::Patrol);
    changePage(Page::Traffic);require(std::wstring_view(choices(state).back().label)==L"K9 Patrol");
    pick(L"K9 Patrol");activate();require(menu==Page::K9);goBack();require(menu==Page::Traffic);
    // On duty only.
    changePage(Page::K9);state=State::Off;patrol::k9Sent.clear();selected=0;activate();
    require(patrol::k9Sent.empty() && positionNote==L"Go on duty to work with a K9.");
    state=State::Available;positionNote.clear();

    // F3 binds a K9 row; it reloads past the Hotkeys page-id boundary and is listed on the Hotkeys page.
    pick(L"Recall K9");press(VK_F3);require(editingRow && editingRow->page==Page::K9);press(VK_F9);
    require(rowBindings[VK_F9] && rowBindings[VK_F9]->page==Page::K9 && rowBindings[VK_F9]->label==L"Recall K9");
    rowBindings={};loadRowBindings();
    require(rowBindings[VK_F9] && rowBindings[VK_F9]->page==Page::K9 && rowBindings[VK_F9]->label==L"Recall K9");
    changePage(Page::Hotkeys);
    const auto& listed=choices(state);
    require(std::any_of(listed.begin(),listed.end(),[](const Choice& c){return std::wstring_view(c.label).rfind(L"Recall K9  /  ",0)==0;}));
    // Closed: the shortcut commands the dog directly (Recall, never Spawn) without opening the radio.
    closeRadio();releaseHold();patrol::k9Sent.clear();
    press(VK_F9);activateShortcut();
    require(!opened && patrol::k9Sent.size()==1 && patrol::k9Sent.front().first==A::K9Recall);
    // A closed refusal adds no radio notice of its own (tick() shows the backend's reply); off duty the
    // shortcut is not taken at all.
    patrol::k9Accept=false;patrol::k9ForTest.text=L"Following";notice.clear();
    press(VK_F9);activateShortcut();
    require(!opened && patrol::k9Sent.size()==2 && notice.empty() && positionNote.empty());
    patrol::k9Accept=true;
    state=State::Off;require(!editKey(VK_F9,true) && !editKey(VK_F9,false));activateShortcut();
    require(patrol::k9Sent.size()==2);state=State::Available;

    // Controller: Y on a K9 row, then the chord commands it with the radio closed, once per press.
    padSample=readScriptedPad;chords={};
    const auto pad=[](UINT buttons){scriptedPad.connected=true;scriptedPad.pad.wButtons=WORD(buttons);tick();};
    constexpr UINT RB=XINPUT_GAMEPAD_RIGHT_SHOULDER,X=XINPUT_GAMEPAD_X;
    toggle(Page::Patrol);changePage(Page::K9);pick(L"Stay");
    pad(0);pad(XINPUT_GAMEPAD_Y);pad(0);pad(RB|X);pad(0);
    require(!editingRow && boundChord(RowBinding{Page::K9,L"Stay"})==(RB|X));
    closeRadio();releaseHold();patrol::k9Sent.clear();
    pad(RB|X);require(!opened && patrol::k9Sent.size()==1 && patrol::k9Sent.front().first==A::K9Stay);
    pad(RB|X);pad(0);require(patrol::k9Sent.size()==1);
    scriptedPad={};tick();

    // The standalone E and F9 listeners are not recreated: unbound, both reach the game.
    rowBindings={};nearPickup=false;nearGas=false;
    require(!editKey(VK_F9,true) && !capture(VK_F9,true) && !capture(VK_F9,false) && !editKey(VK_F9,false));
    require(!capture('E',true) && !capture('E',false) && keyEvents.empty());

    clearBindingInput();closeRadio();releaseHold();notice.clear();
    settingsPath=savedPath;rowBindings=savedBindings;padRows=savedPads;padSample=savedSample;chords=savedChords;state=savedState;
    nearPickup=savedPickup;nearGas=savedGas;
    patrol::k9Capture=false;patrol::k9Sent.clear();patrol::k9ForTest={};
    require(DeleteFileW(file)!=0);
    puts("K9 radio passed: Police services and traffic stop entry, 16 stable commands, refusal text, on duty only, lethal by name only, F3 and pad shortcuts closed, no E/F9 takeover.");
}
