// Runs on the radio input thread. Store a page and action label so reordering a menu
// never changes what a saved shortcut does.
struct RowBinding { Page page; std::wstring label; };
static std::array<std::optional<RowBinding>,256> rowBindings;
static std::optional<RowBinding> editingRow;
static std::optional<Control> editingControl;
static Page hotkeysOrigin=Page::Radio;
static bool enteringNumber=false;
static unsigned rowNumber=0;
static State numberState=State::Off;
static Page numberPage=Page::Radio;
struct ShortcutPress { Page page; State state; bool fromMenu; std::wstring label; };
static std::optional<ShortcutPress> pendingShortcut;
static UINT emergencyKey=VK_END; // [Keyboard] EmergencyAssist; used by dispatch-settings.inc.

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
static std::wstring fieldHotkeyLabel(){
    if(keys[FieldAction])return keyLabel(keys[FieldAction]);
    if(chords[FieldAction])return L"Controller shortcut";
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
static void loadRowBindings() {
    rowBindings={};
    wchar_t value[384]{};
    for(UINT key=1;key<255;++key) {
        if(reservedKey(key))continue;
        if(!GetPrivateProfileStringW(L"RadioActions",std::to_wstring(key).c_str(),L"",value,384,settingsPath.c_str())) continue;
        wchar_t* separator=nullptr;
        auto pageId=wcstol(value,&separator,10);
        if(separator!=value && *separator==L'|' && separator[1] && pageId>=0 && pageId<int(Page::Hotkeys))
        {
            rowBindings[key]=RowBinding{Page(pageId),separator+1};
            if(Page(pageId)==Page::Requests && rowBindings[key]->label==L"Rear tow (flatbed)")
                rowBindings[key]->label=L"Tow truck (hook)";
            if(Page(pageId)==Page::Workshop && rowBindings[key]->label==L"Toggle ALPR and lidar")
                rowBindings[key]->label=L"Toggle scanner hardware";
            // 0.7.0 Test #4 removed the brightness rows and Test #5 the factory pattern rows. Old binds
            // are ignored in memory so none can fire a different preset; the INI is left as is.
            if(Page(pageId)==Page::Lighting)
                for(const wchar_t* gone:{L"Off",L"Low",L"Medium",L"High",L"Pattern / Default",L"Pattern / Scene",
                                         L"Pattern / Cruise",L"Pattern / Parked",L"Pattern / Pursuit"})
                    if(rowBindings[key]->label==gone){rowBindings[key].reset();break;}
        }
    }
}
static const std::vector<Choice>& hotkeyRows(){
    static std::vector<std::wstring> names;
    static std::vector<Choice> rows;
    names.clear(); rows.clear(); names.reserve(Count+rowBindings.size());
    auto add=[&](std::wstring label,int id){
        names.push_back(std::move(label));
        rows.push_back({names.back().c_str(),{},"",Tool::EditBinding,id});
    };
    for(int i=0;i<Count;++i) add(std::wstring(controlLabels[i])+L"  /  "+
        (i==MarkTowKey && keys[i]=='F'?L"F (native)":keyLabel(keys[i])),i);
    for(UINT k=1;k<rowBindings.size();++k) if(rowBindings[k])
        add(rowBindings[k]->label+L"  /  "+keyLabel(k),Count+static_cast<int>(k));
    return rows;
}
static void clearBindingInput(){
    editingRow.reset();editingControl.reset();enteringNumber=false;rowNumber=0;pendingShortcut.reset();
}
static void showBindingPrompt(const std::wstring& name,UINT key) {
    positionNote=name+L" ["+keyLabel(key)+L"]. Press a new key, Esc to cancel or Del to clear.";
}
static void startControlEdit(int id){
    clearBindingInput();
    if(id>=0 && id<Count) {
        editingControl=Control(id);
        showBindingPrompt(controlLabels[id],keys[id]);
        if(id==MarkTowKey)positionNote=L"Tow works on foot. You can share this key with ALPR and lidar. F also enables tow at the doors.";
    } else if(id>=Count && id<Count+255 && rowBindings[id-Count]) {
        editingRow=rowBindings[id-Count];
        showBindingPrompt(editingRow->label,id-Count);
    }
}
static void startRowEdit(){
    const auto& rows=choices(state);
    if(selected>=rows.size()) return;
    const auto& row=rows[selected];
    if(row.tool==Tool::EditBinding){startControlEdit(row.arg);return;}
    // Settings labels change with their value, so a label binding could never match again.
    if(row.tool==Tool::DispatchSetting){positionNote=L"Settings rows cannot be bound.";return;}
    if(row.tool==Tool::Empty || row.tool==Tool::Soon || !*row.label) {positionNote=L"Choose an action to bind.";return;}
    clearBindingInput();
    editingRow=RowBinding{menu,row.label};
    showBindingPrompt(editingRow->label,boundKey(*editingRow));
}
static bool saveEditedKey(UINT key) {
    const bool clearing=key==VK_DELETE;
    if(clearing && editingControl && (*editingControl==Toggle || *editingControl==Select || *editingControl==Back ||
       *editingControl==Up || *editingControl==Down)){positionNote=L"Choose a replacement for this navigation key.";return false;}
    const UINT oldKey=editingControl?keys[*editingControl]:boundKey(*editingRow);
    if(!clearing) {
        if(key<=VK_XBUTTON2 || reservedKey(key) || key==VK_PACKET || key==VK_PROCESSKEY ||
           key==VK_LWIN || key==VK_RWIN || key==VK_MENU || key==VK_LMENU || key==VK_RMENU ||
           key==VK_CONTROL || key==VK_LCONTROL || key==VK_RCONTROL || key==VK_SHIFT || key==VK_LSHIFT || key==VK_RSHIFT) {
            positionNote=L"That key is unavailable. Choose another.";return false;
        }
        if(oldKey==key){clearBindingInput();positionNote=L"Binding kept.";return true;}
        bool taken=false;
        for(int i=0;i<Count;++i)if(keys[i]==key){
            if((editingControl==QuickRadar && i==MarkTowKey) || (editingControl==MarkTowKey && i==QuickRadar))continue;
            taken=true;break;
        }
        // Tackle on the emergency key would disable emergency assist (startup rejects it too).
        if((editingControl==QuickTackle || editingControl==QuickReady) && key==emergencyKey) taken=true;
        if(key==selectAlt || key==selectMouse || rowBindings[key] || taken) {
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
// Data entry, discussion replies and record actions stay inside their originating menu.
static bool isFieldPage(Page p) {
    return p==Page::Radio || p==Page::Patrol || p==Page::Custody || p==Page::Traffic || p==Page::Occupants ||
        p==Page::Requests || p==Page::Workshop || p==Page::StationServices || p==Page::Fleet || p==Page::Armory || p==Page::Locker || p==Page::Lighting;
}
static bool handleBindingInput(UINT key,bool down) {
    const bool alt=key==VK_MENU || key==VK_LMENU || key==VK_RMENU;
    if(opened && (editingRow || editingControl)) {
        if(down) {
            if(key==VK_ESCAPE){clearBindingInput();positionNote=L"Binding cancelled.";}
            else saveEditedKey(key);
        }
        return true;
    }
    // editKey latches the key through key-up, including keyboard auto-repeat.
    // Leave the trainer's F2 alone outside an issued unit.
    if(down && key==VK_F2 && state!=State::Off && !phoneRequested && !enteringNumber &&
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
    if(!down || !rowBindings[key] || phoneRequested || (!opened && ownsHold)) return false;
    const auto& binding=*rowBindings[key];
    if(opened) {
        if(menu!=binding.page || menu==Page::Coordinates || (menu==Page::MDT && terminal::editing())) return false;
        const auto& rows=choices(state);
        if(std::none_of(rows.begin(),rows.end(),[&](const Choice& c){return c.label==binding.label;}))return false;
    } else if(!isFieldPage(binding.page) || (state==State::Off && binding.page!=Page::Radio))return false;
    pendingShortcut=ShortcutPress{binding.page,state,opened,binding.label};
    return true;
}
