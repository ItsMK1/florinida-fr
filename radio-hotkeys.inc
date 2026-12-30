// Runs on the radio input thread. Store a page and action label so reordering a menu
// never changes what a saved shortcut does.
struct RowBinding { Page page; std::wstring label; };
static std::array<std::optional<RowBinding>,256> rowBindings;
static std::optional<RowBinding> editingRow;
static std::optional<Control> editingControl;
static Page hotkeysOrigin=Page::Radio;
static bool changedKeysOnly=false; // the Hotkeys page, without the controls still on their defaults
static bool enteringNumber=false;
static unsigned rowNumber=0;
static State numberState=State::Off;
static Page numberPage=Page::Radio;
struct ShortcutPress { Page page; State state; bool fromMenu; std::wstring label; };
static std::optional<ShortcutPress> pendingShortcut;
static UINT emergencyKey=VK_END; // [Keyboard] EmergencyAssist; used by dispatch-settings.inc.
// 0.8.0 controller bindings. [RadioPad] maps an XInput button mask to page|label, apart from [RadioActions].
struct PadRow { UINT chord; RowBinding row; std::wstring name; };
static std::vector<PadRow> padRows;
static menuInput::PadSample (*padSample)(ULONGLONG)=menuInput::sample; // tests substitute a scripted pad
static constexpr UINT padValid=0xF3FF,padBind=XINPUT_GAMEPAD_Y,padClearMs=1000;
struct PadCapture { bool armed; UINT chord; ULONGLONG since; };
static PadCapture padCapture{};
static UINT lastPadButtons=0;
static bool padDrain=false; // after a pad capture, ignore the published pad until it reads neutral

static bool releasedKey(UINT key){return key==VK_F7 || key==VK_F8;}
static bool reservedKey(UINT key){return releasedKey(key) || key==VK_F2 || key==VK_F3;}
static UINT keyboardBinding(const wchar_t* name,UINT fallback){
    const UINT key=binding(L"Keyboard",name,fallback,254);
    return reservedKey(key)?fallback:key;
}
static std::wstring keyLabel(UINT key) {
    if(!key) return L"Unbound";
    if(key>=VK_NUMPAD0 && key<=VK_NUMPAD9) return L"Num "+std::to_wstring(key-VK_NUMPAD0);
    if(key==VK_ADD) return L"Num +";
    wchar_t name[48]{};
    auto scan=MapVirtualKeyW(key,MAPVK_VK_TO_VSC_EX);
    const LONG code=((scan&255)<<16)|((scan>>8)?(1<<24):0);
    return GetKeyNameTextW(code,name,48)?std::wstring(name):L"Key "+std::to_wstring(key);
}
static std::wstring padLabel(UINT chord){
    if(!chord) return L"No controller";
    static constexpr std::pair<UINT,const wchar_t*> names[]{
        {XINPUT_GAMEPAD_LEFT_SHOULDER,L"LB"},{XINPUT_GAMEPAD_RIGHT_SHOULDER,L"RB"},
        {XINPUT_GAMEPAD_LEFT_THUMB,L"Left stick click"},{XINPUT_GAMEPAD_RIGHT_THUMB,L"Right stick click"},
        {XINPUT_GAMEPAD_DPAD_UP,L"D-pad Up"},{XINPUT_GAMEPAD_DPAD_DOWN,L"D-pad Down"},
        {XINPUT_GAMEPAD_DPAD_LEFT,L"D-pad Left"},{XINPUT_GAMEPAD_DPAD_RIGHT,L"D-pad Right"},
        {XINPUT_GAMEPAD_START,L"Start"},{XINPUT_GAMEPAD_BACK,L"View"},
        {XINPUT_GAMEPAD_A,L"A"},{XINPUT_GAMEPAD_B,L"B"},{XINPUT_GAMEPAD_X,L"X"},{XINPUT_GAMEPAD_Y,L"Y"}};
    std::wstring out;
    for(const auto& [mask,name]:names) if(chord&mask) out+=(out.empty()?L"":L" + ")+std::wstring(name);
    return out;
}
static std::wstring fieldHotkeyLabel(){
    if(keys[FieldAction])return keyLabel(keys[FieldAction]);
    if(chords[FieldAction])return padLabel(chords[FieldAction]);
    return {};
}
static void refreshControlLabels() {
    freezeKey=keys[Freeze]?keyLabel(keys[Freeze])+L" / ":L"";
    cuffKey=keys[Cuff]?keyLabel(keys[Cuff])+L" / ":L"";
    pickupHint=keys[FleetPickup]?L"Police motor pool | Press "+keyLabel(keys[FleetPickup])+L" for vehicles":L"Police motor pool | Station services";
}
static bool sameRow(const RowBinding& a,const RowBinding& b){return a.page==b.page && a.label==b.label;}
static UINT boundKey(const RowBinding& row){
    for(UINT k=1;k<rowBindings.size();++k) if(rowBindings[k] && sameRow(*rowBindings[k],row)) return k;
    return 0;
}
static PadRow* padRowFor(const RowBinding& row){
    for(auto& p:padRows) if(sameRow(p.row,row)) return &p;
    return nullptr;
}
static UINT boundChord(const RowBinding& row){const auto* p=padRowFor(row);return p?p->chord:0;}
static bool menuNav(int c){return c==Up || c==Down || c==Select || c==Back;}
// Pressing the larger of two nested chords would fire both, so equal or nested masks conflict.
static bool chordsOverlap(UINT a,UINT b){return a && b && ((a&b)==a || (a&b)==b);}
// Why a chord can't go to control self (-1 for a radio row) or the edited row; empty when free.
static std::wstring padConflict(UINT chord,int self,const RowBinding* row){
    if(chord&padBind) return L"Y starts controller binding. Choose another.";
    if(!menuNav(self) && (chord&(XINPUT_GAMEPAD_DPAD_LEFT|XINPUT_GAMEPAD_DPAD_RIGHT)))
        return L"D-pad Left and Right are target actions. Choose another.";
    for(int i=0;i<Count;++i){
        if(i==self || !chordsOverlap(chord,chords[i])) continue;
        // Menu navigation acts only while the radio is open, the phone only while it is closed.
        if((menuNav(self) && (i==Phone || i==PhoneBack)) || (menuNav(i) && (self==Phone || self==PhoneBack))) continue;
        if((self==QuickRadar && i==MarkTowKey) || (self==MarkTowKey && i==QuickRadar)) continue;
        if(self>=0 && mayShare(self,i)) continue;
        return L"Conflicts with "+std::wstring(controlLabels[i])+L". Choose another.";
    }
    for(const auto& p:padRows) if(!(row && sameRow(p.row,*row)) && chordsOverlap(chord,p.chord))
        return L"Conflicts with "+p.row.label+L". Choose another.";
    return {};
}
static std::optional<RowBinding> parseRow(const wchar_t* value){
    wchar_t* separator=nullptr;
    const auto pageId=wcstol(value,&separator,10);
    // Pages before Hotkeys, plus K9 (appended after Dispatch so saved page ids never move).
    if(separator==value || *separator!=L'|' || !separator[1] || pageId<0 ||
       (pageId>=int(Page::Hotkeys) && pageId!=int(Page::K9) && pageId!=int(Page::Scene))) return {};
    RowBinding row{Page(pageId),separator+1};
    if(row.page==Page::Requests && row.label==L"Rear tow (flatbed)") row.label=L"Tow truck (hook)";
    // 0.8.2 renamed the link to the driver and vehicle page, and moved these rows to their own pages.
    if((row.page==Page::Patrol && row.label==L"Search and evidence") || (row.page==Page::Traffic && row.label==L"Occupants and searches"))
        row.label=L"Driver and vehicle";
    if(row.page==Page::Patrol && (row.label==L"Search nearby vehicle" || row.label==L"Mark vehicle for tow")) row.page=Page::Occupants;
    for(const wchar_t* moved:{L"Place cone",L"Place barrier",L"Remove cones and barriers",L"Photograph evidence",L"Collect evidence",L"Take evidence bags"})
        if(row.label==moved) row.page=Page::Scene;
    if(row.page==Page::Workshop && row.label==L"Toggle ALPR and lidar") row.label=L"Toggle scanner hardware";
    if(row.page==Page::Custody && row.label==L"Put in car") row.label=L"Put in or take out of car";
    // 0.7.0 Test #4 removed the brightness rows and Test #5 the factory pattern rows. Old binds
    // are ignored in memory so none can fire a different preset; the INI is left as is.
    if(row.page==Page::Lighting)
        for(const wchar_t* gone:{L"Off",L"Low",L"Medium",L"High",L"Pattern / Default",L"Pattern / Scene",
                                 L"Pattern / Cruise",L"Pattern / Parked",L"Pattern / Pursuit"})
            if(row.label==gone) return {};
    return row;
}
// Load after [Controller]. Invalid, reserved or ambiguous hand edits are skipped in memory; the INI is left as is.
static void loadPadRows() {
    padRows.clear();
    std::vector<wchar_t> section(32768);
    const DWORD used=GetPrivateProfileSectionW(L"RadioPad",section.data(),DWORD(section.size()),settingsPath.c_str());
    for(const wchar_t* line=section.data();line<section.data()+used && *line;line+=wcslen(line)+1) {
        const wchar_t* equals=wcschr(line,L'=');
        if(!equals) continue;
        std::wstring name(line,equals);
        while(!name.empty() && iswspace(name.back())) name.pop_back();
        wchar_t* end=nullptr;
        const unsigned long chord=wcstoul(name.c_str(),&end,0);
        auto row=parseRow(equals+1);
        if(name.empty() || *end || !chord || (chord&~padValid) || !row || padRowFor(*row) ||
           !padConflict(UINT(chord),-1,&*row).empty()) continue;
        padRows.push_back({UINT(chord),std::move(*row),std::move(name)});
    }
}
static void loadRowBindings() {
    rowBindings={};
    wchar_t value[384]{};
    for(UINT key=1;key<255;++key) {
        if(reservedKey(key))continue;
        if(GetPrivateProfileStringW(L"RadioActions",std::to_wstring(key).c_str(),L"",value,384,settingsPath.c_str()))
            rowBindings[key]=parseRow(value);
    }
    loadPadRows();
}
static const std::vector<Choice>& hotkeyRows(){
    static std::vector<std::wstring> names;
    static std::vector<Choice> rows;
    // Rows point into names: reserve every entry up front so no reallocation moves them.
    names.clear(); rows.clear(); names.reserve(Count+rowBindings.size()+padRows.size());
    auto add=[&](std::wstring label,int id){
        names.push_back(std::move(label));
        rows.push_back({names.back().c_str(),{},"",Tool::EditBinding,id});
    };
    auto pad=[](UINT chord){return chord?L"  /  "+padLabel(chord):std::wstring();};
    for(int i=0;i<Count;++i) if(!changedKeysOnly || keys[i]!=defaultKeys[i] || chords[i]!=defaultChords[i]) add(std::wstring(controlLabels[i])+L"  /  "+
        (i==MarkTowKey && keys[i]=='F'?L"F (native)":keyLabel(keys[i]))+pad(chords[i]),i);
    for(UINT k=1;k<rowBindings.size();++k) if(rowBindings[k])
        add(rowBindings[k]->label+L"  /  "+keyLabel(k)+pad(boundChord(*rowBindings[k])),Count+static_cast<int>(k));
    for(size_t i=0;i<padRows.size();++i) if(!boundKey(padRows[i].row))
        add(padRows[i].row.label+L"  /  "+keyLabel(0)+pad(padRows[i].chord),Count+256+static_cast<int>(i));
    if(rows.empty())rows.push_back({L"Every key is on its default",{},"",Tool::Empty});
    return rows;
}
static void clearBindingInput(){
    editingRow.reset();editingControl.reset();enteringNumber=false;rowNumber=0;pendingShortcut.reset();padCapture={};
}
static void showBindingPrompt(const std::wstring& name,UINT key,UINT chord) {
    positionNote=name+L" ["+keyLabel(key)+L" | "+padLabel(chord)+
        L"]. Press a key or pad buttons. Esc/Y cancel, Del clears key, hold Y clears pad.";
}
static void startControlEdit(int id){
    clearBindingInput();
    if(id>=0 && id<Count) {
        editingControl=Control(id);
        showBindingPrompt(controlLabels[id],keys[id],chords[id]);
        if(id==MarkTowKey)positionNote=L"Tow works on foot. You can share this key with ALPR and lidar. F also enables tow at the doors.";
    } else if(id>=Count && id<Count+255 && rowBindings[id-Count]) {
        editingRow=rowBindings[id-Count];
        showBindingPrompt(editingRow->label,id-Count,boundChord(*editingRow));
    } else if(id>=Count+256 && size_t(id-Count-256)<padRows.size()) {
        editingRow=padRows[id-Count-256].row;
        showBindingPrompt(editingRow->label,0,padRows[id-Count-256].chord);
    }
}
static void startRowEdit(){
    const auto& rows=choices(state);
    if(selected>=rows.size()) return;
    const auto& row=rows[selected];
    if(row.tool==Tool::EditBinding){startControlEdit(row.arg);return;}
    // Settings labels change with their value, so a label binding could never match again.
    if(row.tool==Tool::DispatchSetting || row.tool==Tool::LightSetting || row.tool==Tool::RadarLimit || row.tool==Tool::Language){positionNote=L"Settings rows cannot be bound.";return;}
    if(row.tool==Tool::Empty || row.tool==Tool::Soon || !*row.label) {positionNote=L"Choose an action to bind.";return;}
    clearBindingInput();
    editingRow=RowBinding{menu,row.label};
    showBindingPrompt(editingRow->label,boundKey(*editingRow),boundChord(*editingRow));
}
static bool saveEditedKey(UINT key) {
    const bool clearing=key==VK_DELETE;
    if(clearing && editingControl && (*editingControl==Toggle || *editingControl==Select || *editingControl==Back ||
       *editingControl==Up || *editingControl==Down)){positionNote=L"Choose a replacement for this navigation key.";return false;}
    const UINT oldKey=editingControl?keys[*editingControl]:boundKey(*editingRow);
    if(!clearing) {
        if(key==VK_LMENU && editingControl==SirenSound); // its default, so it can be put back
        else if(key<=VK_XBUTTON2 || reservedKey(key) || key==VK_PACKET || key==VK_PROCESSKEY ||
           key==VK_LWIN || key==VK_RWIN || key==VK_MENU || key==VK_LMENU || key==VK_RMENU ||
           key==VK_CONTROL || key==VK_LCONTROL || key==VK_RCONTROL || key==VK_SHIFT || key==VK_LSHIFT || key==VK_RSHIFT) {
            positionNote=L"That key is unavailable. Choose another.";return false;
        }
        if(oldKey==key){clearBindingInput();positionNote=L"Binding kept.";return true;}
        bool taken=false;
        for(int i=0;i<Count;++i)if(keys[i]==key){
            if((editingControl==QuickRadar && i==MarkTowKey) || (editingControl==MarkTowKey && i==QuickRadar))continue;
            if(editingControl && mayShare(*editingControl,i))continue;
            // Both default to Up: Browse up acts only while the radio is open, Phone open only while it is closed.
            if((editingControl==Up && i==Phone) || (editingControl==Phone && i==Up))continue;
            taken=true;break;
        }
        // Any other action on the emergency key would disable emergency assist.
        if(key==selectAlt || key==selectMouse || key==emergencyKey || rowBindings[key] || taken) {
            positionNote=L"That key is already bound. Choose another.";return false;
        }
    }
    auto write=[&](const wchar_t* section,const std::wstring& name,const wchar_t* value){
        if(WritePrivateProfileStringW(section,name.c_str(),value,settingsPath.c_str())) return true;
        positionNote=L"Could not save hotkeys to the mod settings.";return false;
    };
    if(editingControl) {
        UINT next=clearing?0:key;
        if(!write(L"Keyboard",controlNames[*editingControl],std::to_wstring(next).c_str())) return false;
        keys[*editingControl]=next;refreshControlLabels();
    } else {
        if(!clearing) {
            std::wstring value=std::to_wstring(int(editingRow->page))+L"|"+editingRow->label;
            if(!write(L"RadioActions",std::to_wstring(key),value.c_str())) return false;
        }
        if(oldKey && !write(L"RadioActions",std::to_wstring(oldKey),nullptr)) {
            if(!clearing) write(L"RadioActions",std::to_wstring(key),nullptr);
            return false;
        }
        rowBindings[oldKey].reset();
        if(!clearing) rowBindings[key]=editingRow;
    }
    clearBindingInput();
    positionNote=clearing?L"Shortcut cleared.":L"Shortcut saved: "+keyLabel(key);
    return true;
}
// Saves a captured controller chord (0 clears) for the edited control or row; the key binding is untouched.
static bool savePadChord(UINT chord) {
    const UINT old=editingControl?chords[*editingControl]:boundChord(*editingRow);
    if(!chord && editingControl && (*editingControl==Toggle || menuNav(*editingControl)))
        {positionNote=L"Choose a replacement for this navigation button.";return false;}
    if(chord==old){clearBindingInput();padDrain=true;positionNote=L"Binding kept.";return true;}
    if(chord) {
        const auto why=padConflict(chord,editingControl?int(*editingControl):-1,editingRow?&*editingRow:nullptr);
        if(!why.empty()){positionNote=why;return false;}
    }
    auto write=[&](const wchar_t* section,const std::wstring& name,const wchar_t* value){
        if(WritePrivateProfileStringW(section,name.c_str(),value,settingsPath.c_str())) return true;
        positionNote=L"Could not save the controller binding to the mod settings.";return false;
    };
    wchar_t mask[8]{};
    swprintf_s(mask,L"0x%04X",chord);
    if(editingControl) {
        if(!write(L"Controller",controlNames[*editingControl],mask)) return false;
        chords[*editingControl]=chord;
    } else {
        const PadRow* existing=padRowFor(*editingRow);
        if(chord) {
            const std::wstring value=std::to_wstring(int(editingRow->page))+L"|"+editingRow->label;
            if(!write(L"RadioPad",mask,value.c_str())) return false;
        }
        if(existing && !write(L"RadioPad",existing->name,nullptr)) {
            if(chord) write(L"RadioPad",mask,nullptr);
            return false;
        }
        if(existing) padRows.erase(padRows.begin()+(existing-padRows.data()));
        if(chord) padRows.push_back({chord,*editingRow,mask});
    }
    clearBindingInput();
    padDrain=true;
    positionNote=chord?L"Controller saved: "+padLabel(chord):L"Controller binding cleared.";
    return true;
}
// Data entry, discussion replies and record actions stay inside their originating menu.
static bool isFieldPage(Page p) {
    return p==Page::Radio || p==Page::Patrol || p==Page::Custody || p==Page::Traffic || p==Page::Occupants ||
        p==Page::Requests || p==Page::Workshop || p==Page::StationServices || p==Page::Fleet || p==Page::Armory || p==Page::Locker || p==Page::Lighting || p==Page::K9 || p==Page::Scene;
}
// Shared by key and controller shortcuts: the same page+label routing and menu rules.
static bool queueRowShortcut(const RowBinding& binding) {
    if(phoneRequested || (!opened && ownsHold) || actionWheel::active()) return false;
    if(opened) {
        if(menu!=binding.page || menu==Page::Coordinates || (menu==Page::MDT && terminal::editing())) return false;
        const auto& rows=choices(state);
        if(std::none_of(rows.begin(),rows.end(),[&](const Choice& c){return c.label==binding.label;}))return false;
    } else if(!isFieldPage(binding.page) || (state==State::Off && binding.page!=Page::Radio))return false;
    pendingShortcut=ShortcutPress{binding.page,state,opened,binding.label};
    return true;
}
static bool handleBindingInput(UINT key,bool down) {
    const bool alt=key==VK_MENU || key==VK_LMENU || key==VK_RMENU;
    if(opened && (editingRow || editingControl)) {
        if(down) {
            if(key==VK_ESCAPE){clearBindingInput();positionNote=L"Binding cancelled.";}
            else saveEditedKey(key);
        }
        return down; // a release here belongs to a press from before the editor: capture() or the game
    }
    // editKey latches the key through key-up, including keyboard auto-repeat.
    // Leave the trainer's F2 alone outside an issued unit.
    if(down && key==VK_F2 && state!=State::Off && !phoneRequested && !enteringNumber && !actionWheel::active() &&
       (opened?menu==Page::Lighting:!ownsHold && patrol::issuedDriver())){
        patrol::send(patrol::Action::CyclePattern);
        return true;
    }
    if(opened && down && key==VK_F3) {startRowEdit();return true;}
    if(opened && alt) {
        if(down && !enteringNumber){enteringNumber=true;rowNumber=0;numberState=state;numberPage=menu;}
        if(!down && enteringNumber){
            enteringNumber=false;
            const auto& rows=choices(state);
            if(state!=numberState || menu!=numberPage){rowNumber=0;return false;}
            if(rowNumber && rowNumber<=rows.size()){
                pendingShortcut=ShortcutPress{menu,state,true,rows[rowNumber-1].label};
                selected=rowNumber-1;
            } else if(rowNumber) positionNote=L"No action with that row number.";
        }
        // Let Windows receive the modifier itself (e.g. Alt+Tab). Only the
        // numbered keystrokes belong to the radio.
        return false;
    }
    if(opened && enteringNumber) {
        if(down && ((key>='0' && key<='9')||(key>=VK_NUMPAD0 && key<=VK_NUMPAD9))){
            const unsigned digit=key>=VK_NUMPAD0?key-VK_NUMPAD0:key-'0';
            rowNumber=(std::min)(9999u,rowNumber*10+digit);
            positionNote=L"Action "+std::to_wstring(rowNumber)+L" / release Alt to select.";
            return true;
        }
        if(down){enteringNumber=false;rowNumber=0;}
        return false;
    }
    return down && rowBindings[key] && queueRowShortcut(*rowBindings[key]);
}
// Radio thread, once per focused tick (focused: the previous tick was focused too and the wheel did not
// use this one). Captures a controller
// chord while a binding is edited, starts binding on Y while open and queues [RadioPad] shortcuts.
// Returns true when tick() must take no other action this tick.
static bool padInput(const menuInput::PadSample& sample,ULONGLONG now,bool focused) {
    const UINT buttons=sample.connected?sample.pad.wButtons&padValid:0u;
    // A missing pad counts as all held: a chord still down at reconnect is not a fresh press.
    const UINT before=std::exchange(lastPadButtons,sample.connected?buttons:padValid);
    if(editingRow || editingControl) {
        // A lost pad drops the partial chord; capture re-arms only after a neutral reading.
        if(!sample.connected){padCapture={};return true;}
        if(!padCapture.armed){padCapture.armed=!buttons;return true;} // the press that opened the editor
        if(buttons) {
            if(!padCapture.chord) padCapture.since=now;
            padCapture.chord|=buttons;
            positionNote=padCapture.chord!=padBind?L"Release to bind "+padLabel(padCapture.chord)+L".":
                now-padCapture.since>=padClearMs?L"Release to clear the controller binding.":
                L"Release to cancel. Keep holding Y to clear the controller binding.";
            return true;
        }
        if(const UINT chord=std::exchange(padCapture.chord,0)) {
            if(chord!=padBind) savePadChord(chord);
            else if(now-padCapture.since>=padClearMs) savePadChord(0);
            else {clearBindingInput();padDrain=true;positionNote=L"Binding cancelled.";}
        }
        return true;
    }
    const UINT fresh=focused?buttons&~before:0u;
    if(!fresh || enteringNumber || actionWheel::active()) return false;
    if(opened && buttons==padBind && std::none_of(chords.begin(),chords.end(),[](UINT c){return (c&padBind)!=0;})) {
        startRowEdit();
        return editingRow || editingControl;
    }
    // Another trainer menu owns the pad while it is open.
    if(!ownsHold && page && InterlockedCompareExchange(&page->open,0,0)) return false;
    for(const auto& p:padRows)
        if((buttons&p.chord)==p.chord && (before&p.chord)!=p.chord){queueRowShortcut(p.row);break;}
    return false;
}
