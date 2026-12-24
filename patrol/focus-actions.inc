// Series X playeractiongroups.zmt. Story hubs 074c5c69:0B1440 binds a group
// to the focused entity. Poll the group's authored children like 8833c1bc:02A347.
struct FocusActions {
    using Slots=std::array<FieldHint,2>;
    static constexpr uint64_t create=0x4C941FA2C85614FEull,valid=0x930F936E10AE013Eull,
        remove=0xD00BBC05BA38C563ull,modifier=0xCD4EDA6803090AFBull,preset=0x476D759F624BD885ull,
        get=0xE6BEECFBD2FD1986ull,distance=0x48226A6B6C29437Cull;
    // In Test 29 the first two social inputs both showed Space on VODKA.
    // playeractiongroups.zmt A56AF926 pairs the first input with the F slot.
    static constexpr unsigned definitions[]={0,0x61FC3952u,0xA56AF926u};
    static constexpr unsigned keys[]={0xFA7CD27Fu,0xB001E5EDu};
    // 0.7.0 Test #7 native Talk trial. playeractiongroups.zmt (5690834d63a5fbb3) B45525E9 lists
    // FA7CD27F, B001E5ED, F0D89AC9. The third slot's input (D10A3A36) is unnamed; Test 7 drew it on R,
    // at the bottom of the stack: the game draws glyph and order. Any group with the talkable person's
    // Request ID row (Freeze or not) gets it. Any refusal restores the group without Talk for that person.
    // F0D89AC9 is drawn on Ctrl and the game's own Warn stands on R. A
    // person has four slots: FA7CD27F, B001E5ED, F0D89AC9 and 7C4E820A, the one FFR left to the game. R28: their inputs are
    // INPUT_INTERACT_LOCKON_POS, _Y, _A and _NEG (names hashed back). Beside a Y row the game lays them out as Space, F,
    // Ctrl and R. Without one, POS is Shift and NEG is Space, the game's Taunt or Warn. Group 54E757F4 lists FA7CD27F, 7C4E820A and
    // B001E5ED, so Talk takes that slot. That the game drops Warn for it, as its rows on Space and F give way, is
    // inferred. If the group is refused, the earlier Talk group is tried once before Talk goes.
    static constexpr unsigned talkDefinitions[]={0x54E757F4u,0xB45525E9u},talkKeys[]={0x7C4E820Au,0xF0D89AC9u};
    int talkSet=0; // which pair the shown group uses
    // A Talk completion with F or Space down (or within talkKeyGuardMs), or with another row
    // completing, shares their input: it never opens Talk and the person drops back to two rows.
    static constexpr ULONGLONG talkKeyGuardMs=300;
    int group=0,talkChild=0;
    std::array<int,2> children{};
    Slots shown{};
    ULONGLONG retryAt=0,nextGrant=0,keepUntil=0,keyQuietUntil=0;
    // 0.8.0: why retryAt is set. Built only throttles rebuilds (a valid group nobody pressed may be
    // replaced at once); Pressed is the post-selection quiet; Failed and Revoked are backoffs.
    enum class RetryCause {None,Built,Pressed,Failed,Revoked} retryCause=RetryCause::None;
    bool held=false,stopEscort=false,shownTalk=false,talkHeld=false;
    Ped talkDeclined{};
    unsigned talkDeclinedGeneration=0;
    // 0.7.0 Test #5 review 24-25 s: Cuff showed on Space, but only Freeze ever completed natively.
    // Test 6 and Test 7 logged no native completion at all (Test 7 00:40:40-00:41:29: F and Space
    // shown, rows dimmed, stock Taunt won). A fresh physical Space press on a live Freeze or Cuff row
    // in slot 0, or F on a live Request ID row, waits spaceGraceMs for the native completion; if none
    // arrives it sends that row once. A late native completion of the same row inside spaceQuietMs
    // is then ignored, so one press is one request.
    // with B45525E9 registered the stack gained "Talk" on R (Test 6's A56AF926
    // stack had no Talk row), so F0D89AC9 is drawn on R, never H. R on that live Talk row is watched
    // the same way and hands Talk to the H dialogue path (one conversation; radio re-checks).
    // shortcut: R is the glyph seen in Test 7, not read from the binding; read D10A3A36's key if it varies.
    enum : unsigned {SpaceDown=1,Chord=2,Foreground=4,FDown=8,RDown=16};
    static constexpr ULONGLONG spaceGraceMs=250,spaceQuietMs=1500;
    static unsigned readInput(){
        HWND w=GetForegroundWindow();DWORD pid=0;
        if(w)GetWindowThreadProcessId(w,&pid);
        return ((GetAsyncKeyState(VK_SPACE)&0x8000)?SpaceDown:0u) | ((GetAsyncKeyState('F')&0x8000)?FDown:0u) |
            ((GetAsyncKeyState('R')&0x8000)?RDown:0u) |
            (((GetAsyncKeyState(VK_MENU)|GetAsyncKeyState(VK_CONTROL))&0x8000)?Chord:0u) |
            (w && pid==GetCurrentProcessId() && !IsIconic(w)?Foreground:0u);
    }
    unsigned (*input)()=readInput;
    bool fromSpace=false; // this poll's row came from a physical key fallback (Space, F or R)
    // Keys already down when this group registered. completed() is a level, so a press that answered the
    // previous group (Freeze, or another person's row) would complete this one's row too. Such a key acts
    // here only after its release, as the key fallback already requires (KeyWatch::up).
    unsigned heldBefore=0;
    // The same for a controller press. padStale: rows (by key bit) whose completion only buttons from
    // before this group can explain. doneBefore: rows that already read completed on the last poll.
    HeldPad pad;
    unsigned padStale=0,doneBefore=0;
    // up: released seen since this group showed (no pre-held key). at: press start, row: its row.
    struct KeyWatch {unsigned bit;const char* key;bool up=false;ULONGLONG at=0,quietUntil=0;FieldHint row{};};
    KeyWatch spaceKey{SpaceDown,"Space"},fKey{FDown,"F"},rKey{RDown,"R"};
    // Space acts on a Freeze or Cuff row in slot 0, F on the Request ID row, R on the Talk row
    // (its person is slot 0's). -1: none shown.
    int keyRow(const KeyWatch& k)const{
        // R28: a row alone is drawn on Shift and Space is the game's Taunt. Its Space must not freeze anyone.
        if(k.bit==SpaceDown)return !shown[1].ped.valid()?-1:shown[0].action==Action::Freeze || shown[0].action==Action::Cuff?0:-1;
        if(k.bit==RDown)return talkChild && shown[0].ped.valid()?0:-1;
        for(int i=0;i<int(shown.size());++i)if(shown[i].ped.valid() && shown[i].action==Action::AskID)return i;
        return -1;
    }
    FieldHint keyHint(const KeyWatch& k,int i)const{
        return k.bit==RDown?FieldHint{Action::Talk,shown[0].ped,{},nullptr,shown[0].generation}:shown[i];
    }
    // Test 7 22-25 s: Space ducked the officer and the rows dimmed. A started press that ends unsent
    // says why, so the next log separates focus loss from a refused or absent press.
    void dropKey(KeyWatch& k,const char* why){
        fleetSample((std::string("Focus / key fallback / ")+k.key+" / "+name(k.row.action)+" / dropped / "+why).c_str());
        k.at=0;
    }
    std::optional<FieldHint> keyFallback(KeyWatch& k,unsigned in,const Slots& live,ULONGLONG now,bool talkLive){
        const int i=keyRow(k);
        if(!(in&Foreground) || (in&Chord) || i<0){
            if(k.at)dropKey(k,"chord, background or row gone");
            k.up=false;
            k.at=0;
            return {};
        }
        // Only a row that is live now (focused, frozen for Cuff, H able to talk), not one kept through a blink.
        const bool liveRow=WorldInteraction::same(live[i],shown[i]) && (k.bit!=RDown || talkLive);
        if(!(in&k.bit))k.up=true;
        else if(std::exchange(k.up,false) && liveRow && !k.at){k.at=now;k.row=keyHint(k,i);}
        if(!k.at || now<k.at+spaceGraceMs)return {};
        if(!liveRow || !WorldInteraction::same(k.row,keyHint(k,i))){dropKey(k,"row not live at grace end");return {};}
        k.at=0;
        k.quietUntil=now+spaceQuietMs;
        retryAt=now+500;retryCause=RetryCause::Pressed;
        fromSpace=true;
        fleetSample((std::string("Focus / key fallback / ")+k.key+" / "+name(k.row.action)+" / no native completion").c_str());
        return k.row;
    }
    // 0.7.0 Test #5 21:14:29-21:15:29: "Cuff / 2" and "[H] Talk~n~Request ID / 1" re-registered
    // every 1-3 s as the prompt mask or focus blinked; each rebuild hid both rows for up to 600 ms
    // and swapped Request ID between input slots, so Space presses landed on nothing. A group stays
    // up for holdMs after its rows were last current, while the same person exists and the new rows
    // only drop rows (or the focus blinks out). New rows or another person rebuild at once.
    static constexpr ULONGLONG holdMs=1200;
    // Set by the caller before each poll (focusBlink): nobody else is focused, so rows for a prisoner beside
    // the officer, or the Request ID left when Cuff/Search drop out, are a blink too and wait out the hold.
    bool blink=false;
    static bool fewer(const Slots& rows,const Slots& was){
        if(rows[0].ped.valid() && rows[0].ped!=was[0].ped)return false;
        for(const auto& r:rows)if(r.ped.valid() &&
            std::none_of(was.begin(),was.end(),[&](const FieldHint& w){return WorldInteraction::same(r,w);}))return false;
        return true;
    }
    static Slots options(FieldHint hint,TargetPrompt prompt,unsigned generation) {
        Slots rows{};
        if(hint.native || hint.car.valid() || (hint.ped.valid() && hint.generation!=generation))return rows;
        if(hint.ped.valid() && (hint.action==Action::RequestEMS || hint.action==Action::Coroner)){
            rows[0]=hint;
            return rows;
        }
        size_t n=0;
        if(prompt.ped.valid()){
            const auto add=[&](Action a){rows[n++]={a,prompt.ped,{},nullptr,generation};};
            // Search becomes available on surrender. A failed hands-up
            // check can also offer a repeat Freeze at that point.
            // 0.7.0 Test #7 rule: never Cuff before this exact person's freeze, even when Freeze is
            // unavailable. After the freeze Cuff takes the Freeze slot (FrozenPrompt, contextFor).
            if(prompt.mask&(EscortPrompt|StopEscortPrompt))add(Action::Drag);
            else if((prompt.mask&FreezePrompt) && !(prompt.mask&SearchPrompt))add(Action::Freeze);
            else if((prompt.mask&(CuffPrompt|FrozenPrompt))==(CuffPrompt|FrozenPrompt))add(Action::Cuff);
            if(prompt.mask&SearchPrompt)add(Action::Search);
        }
        if(n<rows.size() && hint.ped.valid() && hint.action==Action::AskID &&
           (!n || rows[0].ped==hint.ped))rows[n]=hint;
        return rows;
    }
    static const char* name(Action a){
        switch(a){
        case Action::RequestEMS:return "Call EMS";
        case Action::Coroner:return "Request coroner";
        case Action::AskID:return WorldInteraction::talkLabel;
        case Action::Freeze:return "Freeze";
        case Action::Cuff:return "Cuff";
        case Action::Drag:return "Escort";
        case Action::Search:return "Search";
        case Action::Talk:return "Talk";
        default:return "";
        }
    }
    void clear(){
        if(group && vh::invoke<bool>(valid,group))vh::invoke<void>(remove,group);
        group=0;talkChild=0;children={};shown={};held=false;talkHeld=false;shownTalk=false;heldBefore=0;padStale=doneBefore=0;
        for(auto* k:{&spaceKey,&fKey,&rKey}){if(k->at)dropKey(*k,"focus rows removed");k->up=false;}
    }
    void declineTalk(const FieldHint& row,const char* why){
        talkDeclined=row.ped;talkDeclinedGeneration=row.generation;
        fleetSample((std::string("Focus / Talk / ")+why+" / two rows restored").c_str());
    }
    // One registration attempt. On any refusal the partial group is removed and false returned.
    // a lone Request ID took slot FA7CD27F (61FC3952), drawn Shift beside
    // stock Warn on Space. Request ID always takes B001E5ED (F), the only slot it showed F on; a lone
    // ID uses A56AF926 (or B45525E9 with Talk) and leaves FA7CD27F unrequested and ungranted.
    static unsigned keyFor(const Slots& rows,size_t i){return rows[i].action==Action::AskID?keys[1]:keys[i];}
    bool build(const Slots& rows,size_t n,bool withTalk,TargetPrompt prompt,bool (*label)(int,const char*),int set=0){
        const unsigned definition=withTalk?talkDefinitions[set]:rows[0].action==Action::AskID?definitions[2]:definitions[n];
        group=vh::invoke<int>(create,definition,Vector3{},rows[0].ped,Vector3{},TRUE,FALSE,0,FALSE,FALSE);
        if(!group || !vh::invoke<bool>(valid,group)){
            group=0;fleetSample(!withTalk?"Focus / group declined":set?"Focus / Talk / group B45525E9 declined":"Focus / Talk / group 54E757F4 declined");return false;
        }
        vh::invoke<void>(modifier,group,0xf98fe819u);
        vh::invoke<void>(preset,group,0xcda0f2c4u);
        for(size_t i=0;i<n;++i){
            const int child=vh::invoke<int>(get,group,keyFor(rows,i));
            const char* text=rows[i].action==Action::Drag && (prompt.mask&StopEscortPrompt)?"Stop escort":name(rows[i].action);
            if(!child || !vh::invoke<bool>(WorldInteraction::valid,child) || !label(child,text)){
                clear();fleetSample(withTalk?"Focus / Talk / group child or label declined":"Focus / child or label declined");return false;
            }
            vh::invoke<void>(distance,child,0x2eeead62u);
            children[i]=child;
        }
        if(withTalk){
            // Registered last, as the XML lists it. Test 6 drew B001E5ED (2nd) above FA7CD27F (1st).
            const int child=vh::invoke<int>(get,group,talkKeys[set]);
            if(!child || !vh::invoke<bool>(WorldInteraction::valid,child) || !label(child,name(Action::Talk))){
                clear();fleetSample(set?"Focus / Talk / child F0D89AC9 declined":"Focus / Talk / child 7C4E820A declined");return false;
            }
            vh::invoke<void>(distance,child,0x2eeead62u);
            talkChild=child;
            talkSet=set;
        }
        shownTalk=withTalk;
        return true;
    }
    void grantAll(){
        for(int child:children)if(child)vh::invoke<void>(WorldInteraction::grant,child);
        if(talkChild)vh::invoke<void>(WorldInteraction::grant,talkChild);
    }
    // talk: the caller's live check that H would talk to this hint's person now (no menu, phone,
    // arrest, tackle or rebound H). Then any group carrying that person's Request ID row (with or
    // without Freeze) also carries native Talk.
    std::optional<FieldHint> poll(FieldHint hint,TargetPrompt prompt,unsigned generation,ULONGLONG now,
                                  bool (*label)(int,const char*)=promptLabel::set,bool talk=false){
        fromSpace=false;
        auto rows=options(hint,prompt,generation);
        // Only a row that is live now (not one kept through a blink) may start a key fallback.
        const Slots live=rows;
        // Cuff in reach without a freeze (released, fled, never frozen) ends any kept Cuff row now.
        const bool unfrozen=(prompt.mask&(CuffPrompt|FrozenPrompt))==CuffPrompt;
        bool kept=false;
        if(group && std::equal(rows.begin(),rows.end(),shown.begin(),WorldInteraction::same))keepUntil=now+holdMs;
        else if(group && !unfrozen && now<keepUntil && exists(shown[0].ped) && (blink || fewer(rows,shown)) && shown[0].generation==generation &&
                stopEscort==((prompt.mask&StopEscortPrompt)!=0)){rows=shown;kept=true;} // brief blink: keep the same group
        if(!rows[0].ped.valid() || !exists(rows[0].ped)){clear();return {};}
        // options() only adds Request ID for rows[0]'s person, so Talk always names that person.
        // Escort rows (custody) never carry it.
        const bool wantTalk=kept?shownTalk:talk && rows[0].action!=Action::Drag &&
            (rows[0].action==Action::AskID || rows[1].action==Action::AskID) &&
            !(rows[0].ped==talkDeclined && generation==talkDeclinedGeneration);
        // 0.7.0 Test #9: Talk (native row or R) acts only while the live ID hint still names this group's
        // person. A group kept through a blink may still show Talk for its old person; that never talks.
        const bool talkLive=talk && hint.action==Action::AskID && !hint.native && hint.generation==generation &&
            hint.ped==rows[0].ped;
        const bool sameRows=std::equal(rows.begin(),rows.end(),shown.begin(),WorldInteraction::same);
        if(group && (!sameRows || wantTalk!=shownTalk || !vh::invoke<bool>(valid,group))){
            if(sameRows && wantTalk!=shownTalk)retryAt=0; // Talk alone changed: swap groups without a gap
            // 0.8.0: another person or new rows (Freeze offered, an external freeze: Cuff/Search) replace a
            // valid group nobody pressed at once. Releasing this person's shown Cuff, dropped rows and
            // invalid groups keep the wait.
            else if(!sameRows && retryCause==RetryCause::Built && !fewer(rows,shown) &&
                    !(unfrozen && shown[0].action==Action::Cuff && shown[0].ped==rows[0].ped)){
                // One valid() read decides both the immediate replacement and the removal.
                if(vh::invoke<bool>(valid,group)){vh::invoke<void>(remove,group);retryAt=0;}
                group=0;
            }
            clear();
        }
        if(!group){
            if(now<retryAt)return {};
            retryAt=now+600;retryCause=RetryCause::Failed;
            for(auto fn:{create,valid,remove,modifier,preset,get,distance,WorldInteraction::valid,WorldInteraction::completed,WorldInteraction::grant})
                if(!vh::runtime.exists(fn))return {};
            size_t n=0;
            while(n<rows.size() && rows[n].ped.valid())++n;
            bool built=wantTalk && (build(rows,n,true,prompt,label) || build(rows,n,true,prompt,label,1));
            if(wantTalk && !built)declineTalk(rows[0],"refused"); // same poll: no wait for the two rows
            if(!built && !build(rows,n,false,prompt,label))return {};
            // A valid handle and a visible caption can still be disabled.
            // 074c5c69:139330/13933B and 07876A grant the individual children.
            grantAll();
            retryCause=RetryCause::Built; // retryAt stays now+600
            nextGrant=now+500;keepUntil=now+holdMs;stopEscort=(prompt.mask&StopEscortPrompt)!=0;
            shown=rows;
            heldBefore=input()&(SpaceDown|FDown|RDown);
            pad.update(true);
            std::string slots;
            for(size_t i=0;i<n;++i){
                char hex[12];
                sprintf_s(hex," %08X",keyFor(rows,i));
                slots+=hex;
            }
            fleetSample((std::string("Focus / registered / ")+name(rows[0].action)+" / "+std::to_string(n)+" /"+slots+
                         (!shownTalk?"":talkSet?" / B45525E9 Talk F0D89AC9":" / 54E757F4 Talk 7C4E820A")).c_str());
            return {};
        }
        const unsigned in=input();
        std::optional<FieldHint> pressed;
        unsigned done=0; // keys whose row reads completed, including a press from before this group
        pad.update(false);
        // Judged once, when the row first reads completed. A fresh press of the row's key is never earlier.
        const auto earlier=[&](unsigned bit){
            if(!(doneBefore&bit) && pad.carried() && !(in&bit&~heldBefore))padStale|=bit;
            return ((heldBefore|padStale)&bit)!=0;
        };
        for(size_t i=0;i<children.size() && children[i];++i){
            if(!vh::invoke<bool>(WorldInteraction::valid,children[i])){clear();retryAt=now+350;retryCause=RetryCause::Revoked;return {};}
            if(!vh::invoke<bool>(WorldInteraction::completed,children[i]))continue;
            const unsigned bit=keyFor(shown,i)==keys[1]?FDown:SpaceDown;
            done|=bit;
            if(!earlier(bit))pressed=shown[i];
        }
        bool talkDone=false;
        if(talkChild){
            if(!vh::invoke<bool>(WorldInteraction::valid,talkChild)){
                declineTalk(shown[0],"child revoked");clear();retryAt=0;return {};
            }
            if(vh::invoke<bool>(WorldInteraction::completed,talkChild)){done|=RDown;talkDone=!earlier(RDown);}
        }
        // An earlier press is over once its key is up and its completion has cleared.
        heldBefore&=in|done;
        padStale&=done;
        doneBefore=done;
        // Never re-grant under a press, except to clear a completion that outlived an earlier one.
        const unsigned padHeld=pad.down()?padStale:0u;
        if(!(done&(in|padHeld|~(heldBefore|padStale))) && now>=nextGrant){grantAll();nextGrant=now+500;}
        if(in & (SpaceDown|FDown))keyQuietUntil=now+talkKeyGuardMs;
        const bool talkFresh=talkDone && !talkHeld;
        talkHeld=talkDone;
        if(talkFresh){
            if(now<rKey.quietUntil){fleetSample("Focus / native Talk after R fallback ignored");return {};}
            // The native row answered R itself.
            rKey.at=0;
            rKey.up=false;
            if(pressed || now<keyQuietUntil){
                // F or Space completed Talk too. Keep their own press; Talk goes for this person.
                const std::optional<FieldHint> own=pressed && !held?pressed:std::nullopt;
                declineTalk(shown[0],"completed with F or Space");clear();retryAt=0;
                if(own)fleetSample((std::string("Focus / selected / ")+name(own->action)).c_str());
                return own;
            }
            if(!talkLive){
                fleetSample("Focus / Talk / ignored / not the live ID target");
                return {};
            }
            retryAt=now+500;retryCause=RetryCause::Pressed;
            held=false;
            fleetSample("Focus / selected / Talk");
            return FieldHint{Action::Talk,shown[0].ped,{},nullptr,shown[0].generation};
        }
        const bool fresh=pressed && !held;
        held=pressed.has_value();
        if(fresh)for(auto* k:{&spaceKey,&fKey}){
            const int i=keyRow(*k);
            // The native press answered this key; never send it twice.
            if(i>=0 && WorldInteraction::same(*pressed,shown[i])){k->at=0;k->up=false;}
            if(now<k->quietUntil && WorldInteraction::same(*pressed,k->row)){
                fleetSample((std::string("Focus / native ")+name(pressed->action)+" after "+k->key+" fallback ignored").c_str());
                return {};
            }
        }
        if(!fresh){
            // All watches advance every poll; one row per poll at most (Space, then F, then R).
            std::optional<FieldHint> sent;
            for(auto* k:{&spaceKey,&fKey,&rKey})if(auto row=keyFallback(*k,in,live,now,talkLive)){
                if(sent)fleetSample((std::string("Focus / key fallback / ")+k->key+" dropped / "+name(sent->action)+" sent this poll").c_str());
                else sent=row;
            }
            return sent;
        }
        retryAt=now+500;retryCause=RetryCause::Pressed;
        fleetSample((std::string("Focus / selected / ")+name(pressed->action)).c_str());
        return pressed;
    }
};
