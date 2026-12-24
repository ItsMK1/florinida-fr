#include "../vibrant/preset_pack.hpp"
static void exerciseLightingMenu(){
    // 0.7.0 Test #5: the page lists the VIbrant FR presets by name (presets36 order), scrolls, and F2 cycles.
    wchar_t tmp[MAX_PATH]{},file[MAX_PATH]{};
    require(GetTempPathW(MAX_PATH,tmp) && GetTempFileNameW(tmp,L"frl",0,file));
    const auto previous=settingsPath;
    const auto originalBindings=rowBindings;
    settingsPath=file;
    require(WritePrivateProfileStringW(L"Keyboard",L"MarkTow",L"0x46",file));
    // A legacy profile: the old brightness value, a brightness shortcut and a factory pattern shortcut stay on disk, ignored.
    require(WritePrivateProfileStringW(L"Lighting",L"EmergencySpill",L"2",file));
    const auto lightingPage=std::to_wstring(int(Page::Lighting));
    require(WritePrivateProfileStringW(L"RadioActions",std::to_wstring(VK_F10).c_str(),(lightingPage+L"|High").c_str(),file));
    require(WritePrivateProfileStringW(L"RadioActions",std::to_wstring(VK_F11).c_str(),(lightingPage+L"|Pattern / Scene").c_str(),file));
    auto tap=[](UINT key){require(capture(key,true) && capture(key,false));tick();};
    opened=true;state=State::Available;gpsStatus=gps::Result::Idle;
    changePage(Page::Patrol);
    tap(VK_UP);expectRow(L"K9 Patrol"); // 0.8.0 row appended last; earlier rows keep their positions.
    require(selected==choices(state).size()-1 && choices(state)[selected].tool==Tool::Navigate && choices(state)[selected].arg==int(Page::K9));
    tap(VK_UP);expectRow(L"Dispatch settings"); // 0.6.0 row appended after lighting.
    tap(VK_UP);expectRow(L"Emergency lighting");tap(VK_RETURN);
    // 2026-12-18: two reflected-light settings rows follow the presets.
    require(menu==Page::Lighting && selected==0 && choices(state).size()==presetCount36+2 && presetCount36==patrol::lightPresetCount);
    // Same names, same order as the companion's preset pack.
    for(unsigned i=0;i<presetCount36;++i){
        const std::string name(presets36[i].name);
        require(std::wstring(name.begin(),name.end())==choices(state)[i].label);
    }
    for(const wchar_t* gone:{L"Off",L"Low",L"Medium",L"High",L"Pattern / Default",L"Pattern / Scene"})
        for(const auto& row:choices(state))require(std::wstring_view(row.label)!=gone);
    expectRow(L"F2 cycles presets.");expectRow(L"N cycles siren stages.");
    for(auto scan:{L"Plate scanner / TEST 1",L"Rear plate scanner / TEST 2"}){
        showServiceReply(scan);
        require(positionNote.empty());
    }
    showServiceReply(L"Could not save the setting.");
    require(std::wstring_view(detail())==L"Could not save the setting.");
    positionNote.clear();
    // Each preset row sends its 1-based preset; the list scrolls to the last one.
    patrol::captureActions=true;
    for(unsigned preset=1;preset<=presetCount36;++preset){
        require(selected==preset-1);
        expectRow(patrol::lightPresets[preset-1]);
        patrol::capturedAction.reset();tap(VK_RETURN);
        require(patrol::capturedAction && patrol::capturedAction->action==patrol::Action::FlashPattern &&
                patrol::capturedAction->key==preset && menu==Page::Lighting);
        if(preset<presetCount36)tap(VK_DOWN);
    }
    expectRow(L"DVI Ultra");
    patrol::capturedAction.reset();
    {
        // Optional reflected light (2026-12-18). Off and Medium by default, saved under new keys only.
        // Changing them sends no patrol action, and on duty the radio passes the levels to the
        // companion's separate export.
        static std::vector<std::pair<unsigned,unsigned>> sent;
        static int reply=0;
        const auto priorLookup=vibrantLightLookup;
        const auto sentLast=[](unsigned b,unsigned r){return !sent.empty() && sent.back().first==b && sent.back().second==r;};
        require(lightLevels==ffrlight::packLevels(0,ffrlight::defaultRange) && lightStatus==ffrlight::notLoaded);
        // Every settings label fits one radio row (272 px face minus the 55 px number column, 18 px font).
        for(const wchar_t* label:reflectionLabels)require(fitLabel(label,272-55,18)==label && wrapHud(label,272-55,18,2).size()==1);
        for(const wchar_t* label:reachLabels)require(fitLabel(label,272-55,18)==label && wrapHud(label,272-55,18,2).size()==1);
        // Stable backing: repeated calls keep the same rows and label pointers. Only an explicit pick changes them.
        const Choice* rowsBefore=choices(state).data();
        const wchar_t* offLabel=choices(state)[presetCount36].label;
        for(int i=0;i<3;++i)require(choices(state).data()==rowsBefore && choices(state)[presetCount36].label==offLabel &&
                                    choices(state).size()==presetCount36+2);
        require(std::wstring_view(offLabel)==L"Reflections: Off" && std::wstring_view(choices(state)[presetCount36+1].label)==L"Light reach: Medium");
        require(GetPrivateProfileIntW(L"Lighting",L"ReflectedBrightness",9,file)==9 && GetPrivateProfileIntW(L"Lighting",L"ReflectedRange",9,file)==9);
        tap(VK_DOWN);
        require(selected==presetCount36 && choices(state)[selected].tool==Tool::LightSetting);
        expectRow(L"Reflections: Off"); // the selected row is always on screen; row 17 may be scrolled off
        positionNote.clear();
        require(std::wstring_view(detail())==L"Needs a VIbrant FR build with reflected light. Off keeps the light bar alone.");
        const unsigned brightnessSteps[]{1,2,3,0};
        const wchar_t* brightnessRows[]{L"Reflections: Low",L"Reflections: Medium",L"Reflections: High",L"Reflections: Off"};
        for(unsigned i=0;i<4;++i){
            tap(VK_RETURN);
            require(!patrol::capturedAction && menu==Page::Lighting && selected==presetCount36);
            expectRow(brightnessRows[i]);
            require(GetPrivateProfileIntW(L"Lighting",L"ReflectedBrightness",9,file)==brightnessSteps[i]);
            require(std::wstring_view(offLabel)==L"Reflections: Off" && choices(state).data()==rowsBefore); // old pointer still valid
        }
        require(GetPrivateProfileIntW(L"Lighting",L"ReflectedRange",9,file)==9); // untouched until picked
        // A companion with the export. The stub answers the way FfrVibrantLightV1 does: Off is always
        // 0 (never active), out-of-range input is -1, otherwise the playback state set in `reply`.
        sent.clear();reply=0;
        vibrantLightLookup=[]()->VibrantLightFn{return [](unsigned b,unsigned r)->int{
            sent.emplace_back(b,r);return !ffrlight::valid(b,r)?int(ffrlight::invalid):!b?int(ffrlight::inactive):reply;};};
        sendReflectedLight();
        require(sentLast(0,0) && lightStatus==ffrlight::inactive);
        positionNote.clear();
        require(std::wstring_view(detail())==L"Off by default. Adds red and blue light around your own unit, timed to confirmed VIbrant FR flashes.");
        // A pick is applied in the same tap: the tick sends the old level first, then the change sends the new one.
        auto pick=[&](unsigned b,unsigned r){
            const auto count=sent.size();
            tap(VK_RETURN);
            require(!patrol::capturedAction && sent.size()==count+2 && sentLast(b,r));
        };
        pick(200,25); // Low
        positionNote.clear();
        require(lightStatus==ffrlight::inactive && std::wstring_view(detail()).rfind(L"Waiting for a confirmed VIbrant FR pattern",0)==0);
        expectRow(L"Reflections: Low"); // longest detail: the selected row still shows
        reply=ffrlight::active;sendReflectedLight();
        require(lightStatus==ffrlight::active && std::wstring_view(detail())==L"Reflected light is following the confirmed red and blue flashes on your unit.");
        expectRow(L"Reflections: Low");
        reply=ffrlight::unavailable;sendReflectedLight();
        require(lightStatus==ffrlight::unavailable && std::wstring_view(detail()).rfind(L"Reflected light is unavailable.",0)==0);
        expectRow(L"Reflections: Low");
        reply=0;
        tap(VK_DOWN);
        require(selected==presetCount36+1 && choices(state)[selected].tool==Tool::LightSetting);
        expectRow(L"Light reach: Medium");
        const unsigned rangeSteps[]{2,0,1};
        const unsigned rangeSent[]{38,12,25};
        const wchar_t* rangeRows[]{L"Light reach: Long",L"Light reach: Short",L"Light reach: Medium"};
        for(unsigned i=0;i<3;++i){
            pick(200,rangeSent[i]);
            require(selected==presetCount36+1);
            expectRow(rangeRows[i]);
            require(GetPrivateProfileIntW(L"Lighting",L"ReflectedRange",9,file)==rangeSteps[i]);
        }
        // Following flashes, cycling up to Off stops at once: 0, 0 sent and status inactive in the same tap.
        tap(VK_UP);
        require(selected==presetCount36);
        reply=ffrlight::active;
        pick(400,25);require(lightStatus==ffrlight::active);  // Medium
        pick(800,25);require(lightStatus==ffrlight::active);  // High
        pick(0,0);                                            // Off
        require(lightStatus==ffrlight::inactive && GetPrivateProfileIntW(L"Lighting",L"ReflectedBrightness",9,file)==0);
        expectRow(L"Reflections: Off");
        positionNote.clear();
        require(std::wstring_view(detail()).rfind(L"Off by default.",0)==0);
        reply=0;
        // Off duty always sends off, whatever is saved. Every value sent stays within bounds.
        pick(200,25); // Low again
        state=State::Off;sendReflectedLight();state=State::Available;
        require(sentLast(0,0) && lightStatus==ffrlight::inactive);
        for(const auto& [b,r]:sent)require(ffrlight::valid(b,r) && b<=800 && (!b || (r>=12 && r<=38)));
        // An older companion without the export: not supported, nothing sent, and a pick is still saved.
        const auto before=sent.size();
        vibrantLightLookup=[]()->VibrantLightFn{return nullptr;};
        sendReflectedLight();
        require(sent.size()==before && lightStatus==ffrlight::notLoaded);
        tap(VK_RETURN); // Medium
        require(sent.size()==before && lightStatus==ffrlight::notLoaded && !patrol::capturedAction &&
                GetPrivateProfileIntW(L"Lighting",L"ReflectedBrightness",9,file)==2);
        expectRow(L"Reflections: Medium");
        // The legacy brightness value is never rewritten. Back to the defaults for the rest of the run.
        require(GetPrivateProfileIntW(L"Lighting",L"EmergencySpill",0,file)==2);
        vibrantLightLookup=priorLookup;
        lightLevels=ffrlight::packLevels(0,ffrlight::defaultRange);lightStatus=ffrlight::notLoaded;
        positionNote.clear();
    }
    require(GetPrivateProfileIntW(L"Keyboard",L"MarkTow",0,file)==0x46);
    tap(VK_LEFT);require(menu==Page::Patrol);
    showServiceReply(L"Plate scanner / TEST 4");
    require(positionNote==L"Plate scanner / TEST 4");
    // Old brightness and factory pattern shortcuts are dropped on load; neither can fire a preset.
    rowBindings={};loadRowBindings();
    require(!rowBindings[VK_F10] && !rowBindings[VK_F11]);
    const auto press=[](UINT key){require(editKey(key,true) && editKey(key,false));};
    // A preset shortcut persists and runs its own row.
    changePage(Page::Lighting);tap(VK_DOWN);
    require(selected==1);expectRow(L"Crossfire");expectRow(L"F2 Cycle");
    startRowEdit();require(editingRow.has_value());press(VK_F9);
    rowBindings={};loadRowBindings();
    require(rowBindings[VK_F9] && rowBindings[VK_F9]->page==Page::Lighting && rowBindings[VK_F9]->label==L"Crossfire" && !rowBindings[VK_F10]);
    closeRadio();releaseHold();
    patrol::capturedAction.reset();
    press(VK_F9);activateShortcut();
    require(opened && menu==Page::Lighting && patrol::capturedAction &&
            patrol::capturedAction->action==patrol::Action::FlashPattern && patrol::capturedAction->key==2);
    patrol::capturedAction.reset();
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
            !opened && !editingRow && !pendingShortcut);
    patrol::simulatedDriver=false;
    patrol::captureActions=false;patrol::capturedAction.reset();
    // Legacy values are left intact on disk.
    require(GetPrivateProfileIntW(L"Lighting",L"EmergencySpill",0,file)==2);
    wchar_t legacy[64]{};
    GetPrivateProfileStringW(L"RadioActions",std::to_wstring(VK_F10).c_str(),L"",legacy,64,file);
    require(lightingPage+L"|High"==legacy);
    GetPrivateProfileStringW(L"RadioActions",std::to_wstring(VK_F11).c_str(),L"",legacy,64,file);
    require(lightingPage+L"|Pattern / Scene"==legacy);
    rowBindings=originalBindings;settingsPath=previous;
    closeRadio();releaseHold();
    require(DeleteFileW(file)!=0);
    puts("Emergency lighting: 15 VIbrant FR preset rows matching the preset pack, scrolling, optional reflected light rows (Off default, saved, bounded, off duty off, older companion), legacy brightness and pattern shortcuts ignored but kept, preset shortcut and direct F2 cycling with held-key, duty and driver checks.");
}
