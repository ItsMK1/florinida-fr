void exerciseFocusActions(){
    using F=patrol::FocusActions;
    using W=patrol::WorldInteraction;
    using A=patrol::Action;
    static bool live,despawned,talkDown,refuseTalkGroup,refuseTalkChild,revokeTalk;
    static int presses,removed,creates;
    static unsigned definition;
    static std::array<std::string,3> labels;
    static std::array<int,3> grants;
    const auto saved=vh::runtime.call;
    vh::runtime.call=[]()->uint64_t*{
        std::fill(std::begin(ret),std::end(ret),0);
        if(current==0xD1F0E9882BD42914ull)ret[0]=!despawned;
        else if(current==F::create){
            expect(!live && args.size()==12 && args[3]!=0 && args[7]==1);
            ++creates;definition=unsigned(args[0]);
            expect(definition==0x61FC3952u || definition==0xA56AF926u || definition==0x54E757F4u ||
                   (definition==0xB45525E9u && (refuseTalkGroup || refuseTalkChild))); // the earlier pair, only after a refusal
            if((definition==0x54E757F4u || definition==0xB45525E9u) && refuseTalkGroup)return ret; // runtime declines the 3-row group
            live=true;ret[0]=42;labels={};grants={};
        }else if(current==F::valid){expect(args[0]==42);ret[0]=live;}
        else if(current==F::remove){expect(live && args[0]==42);live=false;++removed;}
        else if(current==F::get){
            expect(live && args[0]==42);
            // Independent membership from playeractiongroups.zmt (5690834d63a5fbb3).
            if(args[1]==0xFA7CD27Fu)ret[0]=100;
            if(args[1]==0xB001E5EDu && (definition==0xA56AF926u || definition==0x54E757F4u))ret[0]=101;
            if(args[1]==0x7C4E820Au && definition==0x54E757F4u && !refuseTalkChild)ret[0]=102;
        }else if(current==W::valid)ret[0]=live && args[0]>=100 && args[0]<103 && !(args[0]==102 && revokeTalk);
        else if(current==W::grant){
            expect(live && !labels.at(args[0]-100).empty());
            ++grants.at(args[0]-100);
        }else if(current==W::completed)
            ret[0]=live && grants.at(args[0]-100) && (int(args[0])==presses || (args[0]==102 && talkDown));
        else expect(current==F::distance || current==F::modifier || current==F::preset);
        return ret;
    };
    auto label=[](int child,const char* text){labels.at(child-100)=text;return true;};
    F focus;
    patrol::FieldHint patient{A::RequestEMS,civilian,{},L"EMS",5};
    expect(!focus.poll(patient,{},5,1000,label) && definition==0x61FC3952u && labels[0]=="Call EMS");
    expect(grants[0]==1 && !grants[1]);
    presses=100;
    auto press=focus.poll(patient,{},5,1050,label);
    expect(press && press->action==A::RequestEMS && press->ped==civilian && !focus.poll(patient,{},5,1100,label));
    const Ped other{22,1};
    patrol::TargetPrompt options{patrol::FreezePrompt|patrol::CuffPrompt,other,{}};
    patrol::FieldHint id{A::AskID,other,{},L"ID",5};
    presses=0;
    expect(!focus.poll(id,options,5,2000,label) && removed==1 && labels[0]=="Freeze" && labels[1]=="Request ID");
    // 0.7.0 Test #6: without a talk grant no caption carries Talk, [H] or a merged line, and only the
    // zmt-listed slots are used (FA7CD27F Space, B001E5ED F; Talk trial B45525E9 / F0D89AC9).
    expect(labels[1].find("[H]")==std::string::npos && labels[1].find("~n~")==std::string::npos &&
           labels[0].find("Talk")==std::string::npos && labels[1].find("Talk")==std::string::npos && labels[2].empty());
    expect(std::size(F::keys)==2 && F::keys[0]==0xFA7CD27Fu && F::keys[1]==0xB001E5EDu &&
           F::definitions[1]==0x61FC3952u && F::definitions[2]==0xA56AF926u &&
           F::talkDefinitions[0]==0x54E757F4u && F::talkKeys[0]==0x7C4E820Au && F::talkDefinitions[1]==0xB45525E9u && F::talkKeys[1]==0xF0D89AC9u);
    expect(grants[0]==1 && grants[1]==1);
    grants={};
    expect(!focus.poll(id,options,5,2520,label) && grants[0]==1 && grants[1]==1);
    presses=101;press=focus.poll(id,options,5,2600,label);
    expect(press && press->action==A::AskID && press->ped==other);
    presses=0;
    expect(!focus.poll(id,options,5,2750,label));
    presses=100;press=focus.poll(id,options,5,2820,label);
    expect(press && press->action==A::Freeze && press->ped==other);
    options.mask|=patrol::SearchPrompt|patrol::FrozenPrompt; // contextFor after that person's freeze
    expect(!focus.poll(id,options,5,2900,label) && !live);
    presses=0;
    expect(!focus.poll(id,options,5,3400,label) && labels[0]=="Cuff" && labels[1]=="Search");
    presses=100;press=focus.poll(id,options,5,3450,label);
    expect(press && press->action==A::Cuff && press->ped==other);
    presses=0;options.mask=patrol::EscortPrompt|patrol::SearchPrompt;
    expect(!focus.poll({},options,5,4100,label) && labels[0]=="Escort" && labels[1]=="Search");
    options.mask=patrol::StopEscortPrompt;
    expect(!focus.poll({},options,5,4800,label) && labels[0]=="Stop escort" && labels[1].empty());
    expect(!focus.poll(id,{},6,4900,label) && !live);
    expect(!focus.poll(patient,{},5,5500,label) && live);
    despawned=true;
    expect(!focus.poll(patient,{},5,5600,label) && !live && removed==6);
    // 0.7.0 Test #5 21:14:29-21:15:29: "Cuff / 2" and "[H] Talk~n~Request ID / 1" alternated every
    // 1-3 s. A blink that only drops the Cuff row, or the whole focus, keeps the same group (no
    // remove, same slots, Space still cuffs) for holdMs; then it updates. Another person rebuilds now.
    despawned=false;
    const patrol::TargetPrompt cuffing{patrol::CuffPrompt|patrol::FrozenPrompt,other,{}};
    expect(!focus.poll(id,cuffing,5,7000,label) && live && labels[0]=="Cuff" && labels[1]=="Request ID");
    expect(!focus.poll(id,{},5,7300,label) && live && removed==6 && labels[0]=="Cuff");
    presses=100;press=focus.poll(id,{},5,7400,label);
    expect(press && press->action==A::Cuff && press->ped==other && removed==6);
    presses=0;
    expect(!focus.poll(id,{},5,7450,label) && !focus.poll({},{},5,7600,label) && live && removed==6);
    expect(!focus.poll(id,cuffing,5,8000,label) && live && removed==6); // back: hold renewed, nothing re-registered
    expect(!focus.poll(id,{},5,9100,label) && live && removed==6);      // within 1.2 s of 8000
    // Hold over: Request ID only, on its own F slot B001E5ED (Test 8 drew a lone FA7CD27F ID on Shift).
    expect(!focus.poll(id,{},5,9300,label) && removed==7 && live && definition==0xA56AF926u &&
           labels[0].empty() && labels[1]=="Request ID" && !grants[0] && grants[1]==1);
    const patrol::TargetPrompt another{patrol::CuffPrompt|patrol::FrozenPrompt,civilian,{}};
    // 0.8.0: the 9300 group was built, never pressed and is valid: another person replaces it at once.
    expect(!focus.poll({},another,5,9400,label) && live && removed==8 && labels[0]=="Cuff" && labels[1].empty());
    expect(!focus.poll({},another,5,10000,label) && live && labels[0]=="Cuff");
    focus.clear();
    // 0.8.0: a valid, unpressed group is replaced at once by another person or new rows (external freeze
    // -> Cuff/Search). Post-selection quiet (native, key fallback, and a native press whose deadline
    // equals the build's), failure backoff and an invalid group keep their delays.
    {
        static unsigned keyBits;
        constexpr unsigned up=F::Foreground,spacePressed=F::Foreground|F::SpaceDown;
        F r;r.input=[]()->unsigned{return keyBits;};
        presses=0;keyBits=up;
        const patrol::TargetPrompt freezing{patrol::FreezePrompt|patrol::CuffPrompt,other,{}};
        const patrol::TargetPrompt frozenRows{patrol::FreezePrompt|patrol::CuffPrompt|patrol::SearchPrompt|patrol::FrozenPrompt,other,{}};
        // A -> B 100 ms after a successful build: B's own rows at +100, and a press there names B.
        expect(!r.poll(id,cuffing,5,60000,label) && live && labels[0]=="Cuff" && labels[1]=="Request ID");
        int before=removed;
        expect(!r.poll({},another,5,60100,label) && live && removed==before+1 && labels[0]=="Cuff" && labels[1].empty());
        presses=100;press=r.poll({},another,5,60150,label);
        expect(press && press->action==A::Cuff && press->ped==civilian && !r.fromSpace);
        // Native selection: 500 ms quiet before A's rows return.
        presses=0;
        expect(!r.poll(id,cuffing,5,60200,label) && !live && !r.poll(id,cuffing,5,60649,label) && !live);
        expect(!r.poll(id,cuffing,5,60650,label) && live && labels[0]=="Cuff" && labels[1]=="Request ID");
        // Externally frozen 100 ms after the Freeze group was built: Cuff/Search at once.
        r.clear();
        expect(!r.poll(id,freezing,5,62000,label) && live && labels[0]=="Freeze" && labels[1]=="Request ID");
        before=removed;
        expect(!r.poll(id,frozenRows,5,62100,label) && live && removed==before+1 && labels[0]=="Cuff" && labels[1]=="Search");
        // Native Freeze at +100 (quiet ends exactly when the build's throttle would): still 500 ms quiet.
        r.clear();
        expect(!r.poll(id,freezing,5,63000,label) && live && labels[0]=="Freeze");
        presses=100;press=r.poll(id,freezing,5,63100,label);
        expect(press && press->action==A::Freeze && press->ped==other);
        presses=0;
        expect(!r.poll(id,frozenRows,5,63200,label) && !live && !r.poll(id,frozenRows,5,63599,label) && !live);
        expect(!r.poll(id,frozenRows,5,63600,label) && live && labels[0]=="Cuff" && labels[1]=="Search");
        // Space fallback Freeze: the same 500 ms quiet.
        r.clear();
        expect(!r.poll(id,freezing,5,64500,label) && live && labels[0]=="Freeze" && !r.poll(id,freezing,5,64550,label));
        keyBits=spacePressed;expect(!r.poll(id,freezing,5,64600,label));
        press=r.poll(id,freezing,5,64850,label);
        expect(press && press->action==A::Freeze && press->ped==other && r.fromSpace);
        keyBits=up;
        expect(!r.poll(id,frozenRows,5,64900,label) && !live && !r.poll(id,frozenRows,5,65349,label) && !live);
        expect(!r.poll(id,frozenRows,5,65350,label) && live && labels[0]=="Cuff");
        // A pending Space grace on A is dropped with A's group and never transfers to B; the still-held
        // key starts nothing on B. Only a fresh press on B's live row sends B's Cuff.
        r.clear();
        expect(!r.poll(id,cuffing,5,66000,label) && live && !r.poll(id,cuffing,5,66050,label));
        keyBits=spacePressed;expect(!r.poll(id,cuffing,5,66100,label));                    // grace starts on A
        before=removed;
        expect(!r.poll({},another,5,66200,label) && live && removed==before+1 && labels[0]=="Cuff");
        expect(std::any_of(patrol::fleetSamples.begin(),patrol::fleetSamples.end(),[](const std::string& s){
            return s=="Focus / key fallback / Space / Cuff / dropped / focus rows removed";}));
        expect(!r.poll({},another,5,66400,label) && !r.poll({},another,5,66700,label) && !r.fromSpace);  // held: nothing
        keyBits=up;expect(!r.poll({},another,5,66800,label));
        keyBits=spacePressed;expect(!r.poll({},another,5,66850,label));
        // R28: a row alone is drawn on Shift and Space is the game's Taunt, so Space sends nothing. The row itself does.
        expect(!r.poll({},another,5,67100,label) && !r.fromSpace);
        keyBits=up;expect(!r.poll({},another,5,67150,label));
        presses=100;press=r.poll({},another,5,67200,label);
        expect(press && press->action==A::Cuff && press->ped==civilian && !r.fromSpace);
        presses=0;
        // An invalid group is not replaced at once: the build throttle holds, no create/remove churn.
        r.clear();
        expect(!r.poll(id,cuffing,5,68000,label) && live);
        int made=creates;before=removed;
        live=false;                                                                          // engine dropped the group
        expect(!r.poll({},another,5,68100,label) && !live && creates==made && removed==before);
        expect(!r.poll({},another,5,68300,label) && !live && creates==made);
        expect(!r.poll({},another,5,68600,label) && live && creates==made+1 && labels[0]=="Cuff");
        live=false;                                                                          // same rows, invalid
        expect(!r.poll({},another,5,68700,label) && !live && !r.poll({},another,5,68900,label) && creates==made+1);
        expect(!r.poll({},another,5,69200,label) && live && creates==made+2);
        // Two unfrozen close people (FreezePrompt|CuffPrompt; Cuff there is only the explicit shortcut):
        // A -> B at +100 shows B's Freeze and Request ID at once, never Cuff, and a press names B.
        r.clear();
        const patrol::TargetPrompt freezeA{patrol::FreezePrompt|patrol::CuffPrompt,other,{}};
        const patrol::TargetPrompt freezeB{patrol::FreezePrompt|patrol::CuffPrompt,civilian,{}};
        const patrol::FieldHint idB{A::AskID,civilian,{},L"ID",5};
        expect(!r.poll(id,freezeA,5,70000,label) && live && labels[0]=="Freeze" && labels[1]=="Request ID");
        before=removed;
        expect(!r.poll(idB,freezeB,5,70100,label) && live && removed==before+1 &&
               labels[0]=="Freeze" && labels[1]=="Request ID" && labels[2].empty());
        presses=100;press=r.poll(idB,freezeB,5,70150,label);
        expect(press && press->action==A::Freeze && press->ped==civilian);
        presses=0;
        // Same person: Request ID alone, then Freeze offered (same unfrozen mask): ID + Freeze at once.
        r.clear();
        const patrol::TargetPrompt plain{0u,other,{}};
        expect(!r.poll(id,plain,5,71000,label) && live && labels[0].empty() && labels[1]=="Request ID");
        before=removed;
        expect(!r.poll(id,freezeA,5,71100,label) && live && removed==before+1 && labels[0]=="Freeze" && labels[1]=="Request ID");
        // A failed build during a switch backs off 600 ms from that attempt: no create churn.
        r.clear();
        expect(!r.poll(id,freezeA,5,72000,label) && live);
        auto declineLabels=[](int,const char*){return false;};
        made=creates;before=removed;
        expect(!r.poll(idB,freezeB,5,72100,declineLabels) && !live && creates==made+1 && removed==before+2);
        expect(!r.poll(idB,freezeB,5,72200,label) && !live && !r.poll(idB,freezeB,5,72699,label) && !live && creates==made+1);
        expect(!r.poll(idB,freezeB,5,72700,label) && live && creates==made+2 && labels[0]=="Freeze");
        r.clear();keyBits=0;presses=0;
    }
    // 0.7.0 Test #5 review 24-25 s: Cuff on Space never completed natively. A fresh physical Space
    // press on the live Cuff row sends Cuff once after the grace; pre-held keys, repeats, chords,
    // background, blinks, retargets and a native press that did arrive never send (or resend) it.
    {
        static unsigned keyBits;
        constexpr unsigned up=F::Foreground,spacePressed=F::Foreground|F::SpaceDown;
        F space;space.input=[]()->unsigned{return keyBits;};
        presses=0;keyBits=spacePressed;                                              // held before the prompt
        expect(!space.poll(id,cuffing,5,20000,label) && live && labels[0]=="Cuff");
        expect(!space.poll(id,cuffing,5,20050,label) && !space.poll(id,cuffing,5,20400,label));
        keyBits=up;expect(!space.poll(id,cuffing,5,20450,label));
        keyBits=spacePressed;expect(!space.poll(id,cuffing,5,20500,label) && !space.poll(id,cuffing,5,20700,label));
        auto sent=space.poll(id,cuffing,5,20760,label);
        expect(sent && sent->action==A::Cuff && sent->ped==other && space.fromSpace);
        expect(!space.poll(id,cuffing,5,21000,label) && !space.fromSpace);  // key still held: no repeat
        presses=100;expect(!space.poll(id,cuffing,5,21100,label));          // late native completion ignored
        presses=0;expect(!space.poll(id,cuffing,5,21500,label));
        // The native completion arrives inside the grace: it alone is sent.
        keyBits=up;expect(!space.poll(id,cuffing,5,22900,label));
        keyBits=spacePressed;expect(!space.poll(id,cuffing,5,23000,label));
        presses=100;sent=space.poll(id,cuffing,5,23100,label);
        expect(sent && sent->action==A::Cuff && !space.fromSpace);
        presses=0;expect(!space.poll(id,cuffing,5,23400,label) && !space.poll(id,cuffing,5,23900,label));
        // Alt+Space, then Alt released with Space still down.
        keyBits=up;expect(!space.poll(id,cuffing,5,24000,label));
        keyBits=spacePressed|F::Chord;expect(!space.poll(id,cuffing,5,24100,label));
        keyBits=spacePressed;expect(!space.poll(id,cuffing,5,24200,label) && !space.poll(id,cuffing,5,24600,label));
        // Game in the background.
        keyBits=0;expect(!space.poll(id,cuffing,5,25000,label));
        keyBits=F::SpaceDown;expect(!space.poll(id,cuffing,5,25100,label) && !space.poll(id,cuffing,5,25500,label));
        // Pressed during a focus blink: the kept row may take a native press, but no fallback starts.
        keyBits=up;expect(!space.poll(id,cuffing,5,26000,label));
        keyBits=spacePressed;expect(!space.poll(id,{},5,26100,label) && !space.poll(id,{},5,26400,label) && live);
        // Focus moves to someone else inside the grace: the press is dropped with the old group.
        keyBits=up;expect(!space.poll(id,cuffing,5,27000,label));
        keyBits=spacePressed;expect(!space.poll(id,cuffing,5,27050,label));
        expect(!space.poll({},another,5,27100,label) && !space.poll({},another,5,27400,label) && !space.fromSpace);
        // 0.7.0 Test #8: the unsent press says so (Test 7's duck dimmed the rows without a trace).
        expect(std::any_of(patrol::fleetSamples.begin(),patrol::fleetSamples.end(),[](const std::string& s){
            return s.rfind("Focus / key fallback / Space / Cuff / dropped / ",0)==0;}));
        // 0.7.0 Test 7 00:40:40-00:41:29: Freeze (Space) and Request ID (F) were shown and pressed, the rows
        // dimmed, and no native completion was ever logged. Space on a live Freeze row sends Freeze once.
        space.clear();keyBits=up;
        const patrol::TargetPrompt freezing{patrol::FreezePrompt,other,{}};
        expect(!space.poll(id,freezing,5,28000,label) && labels[0]=="Freeze" && !space.poll(id,freezing,5,28050,label));
        keyBits=spacePressed;expect(!space.poll(id,freezing,5,28100,label));
        sent=space.poll(id,freezing,5,28400,label);
        expect(sent && sent->action==A::Freeze && sent->ped==other && space.fromSpace);
        // F on the live Request ID row sends it once; held keys never repeat it.
        keyBits=up;expect(!space.poll(id,freezing,5,29000,label));
        keyBits=up|F::FDown;expect(!space.poll(id,freezing,5,29050,label));
        sent=space.poll(id,freezing,5,29350,label);
        expect(sent && sent->action==A::AskID && sent->ped==other && space.fromSpace);
        expect(!space.poll(id,freezing,5,29500,label));                                   // still held: once
        presses=101;expect(!space.poll(id,freezing,5,29600,label));                       // late native ID ignored
        // Native ID inside the grace (outside the quiet window): only the native one.
        presses=0;keyBits=up;expect(!space.poll(id,freezing,5,31000,label));
        keyBits=up|F::FDown;expect(!space.poll(id,freezing,5,31050,label));
        presses=101;sent=space.poll(id,freezing,5,31100,label);
        expect(sent && sent->action==A::AskID && !space.fromSpace);
        presses=0;expect(!space.poll(id,freezing,5,31300,label) && !space.poll(id,freezing,5,31600,label));
        // Focus moves to someone else inside the grace: nothing is sent.
        keyBits=up;expect(!space.poll(id,freezing,5,32000,label));
        keyBits=up|F::FDown;expect(!space.poll(id,freezing,5,32050,label));
        expect(!space.poll({},another,5,32100,label) && !space.poll({},another,5,32400,label) && !space.fromSpace);
        // Menu up (no hint, no choices): the kept rows are not live, F starts nothing.
        space.clear();keyBits=up;
        expect(!space.poll(id,freezing,5,33000,label) && live && !space.poll(id,freezing,5,33050,label));
        keyBits=up|F::FDown;
        expect(!space.poll({},{},5,33100,label) && !space.poll({},{},5,33400,label) && live && !space.fromSpace);
        // Request ID as the only row (Freeze unavailable): F still sends it.
        space.clear();keyBits=up;
        const patrol::TargetPrompt idOnly{patrol::CuffPrompt,other,{}};
        expect(!space.poll(id,idOnly,5,34000,label) && definition==0xA56AF926u && labels[0].empty() &&
               labels[1]=="Request ID" && !space.poll(id,idOnly,5,34050,label));
        keyBits=up|F::FDown;expect(!space.poll(id,idOnly,5,34100,label));
        sent=space.poll(id,idOnly,5,34400,label);
        expect(sent && sent->action==A::AskID && space.fromSpace);
        space.clear();keyBits=0;
    }
    // 0.7.0 Test #7: no Cuff before this exact person's freeze, even when Freeze is unavailable.
    // After the freeze Cuff takes Freeze's slot. Release or flight in reach ends a kept Cuff row at
    // once, and a Space grace that outlives the live Cuff row sends nothing.
    {
        static unsigned keyBits;
        constexpr unsigned up=F::Foreground,spacePressed=F::Foreground|F::SpaceDown;
        F order;order.input=[]()->unsigned{return keyBits;};
        presses=0;keyBits=up;
        const patrol::TargetPrompt unfrozen{patrol::CuffPrompt,other,{}};                 // Freeze unavailable
        expect(!order.poll(id,unfrozen,5,30000,label) && live && definition==0xA56AF926u &&
               labels[0].empty() && labels[1]=="Request ID" && !grants[0]);                   // no Cuff row, ID on F
        expect(!order.poll(id,unfrozen,5,30010,label));
        keyBits=spacePressed;
        expect(!order.poll(id,unfrozen,5,30050,label) && !order.poll(id,unfrozen,5,30400,label) && !order.fromSpace);
        keyBits=up;
        const patrol::TargetPrompt beforeFreeze{patrol::FreezePrompt|patrol::CuffPrompt,other,{}};
        expect(!order.poll(id,beforeFreeze,5,31000,label) && live && definition==0xA56AF926u &&
               labels[0]=="Freeze" && labels[1]=="Request ID");
        keyBits=spacePressed;
        expect(!order.poll(id,beforeFreeze,5,31050,label) && !order.poll(id,beforeFreeze,5,31400,label) && !order.fromSpace);
        keyBits=up;
        const patrol::TargetPrompt frozen{patrol::FreezePrompt|patrol::CuffPrompt|patrol::SearchPrompt|patrol::FrozenPrompt,other,{}};
        expect(!order.poll(id,frozen,5,32000,label) && live && labels[0]=="Cuff" && labels[1]=="Search"); // Freeze's slot
        const int before=removed;
        expect(!order.poll(id,unfrozen,5,32100,label) && !live && removed==before+1);      // released: not held
        expect(!order.poll(id,cuffing,5,33000,label) && live && labels[0]=="Cuff" && labels[1]=="Request ID");
        expect(!order.poll(id,cuffing,5,33010,label));
        keyBits=spacePressed;expect(!order.poll(id,cuffing,5,33050,label));               // fresh press, grace starts
        expect(!order.poll(id,{},5,33150,label) && live);                                 // blink keeps the row
        expect(!order.poll(id,{},5,33400,label) && !order.fromSpace);                      // grace ends off the live row
        keyBits=up;order.clear();keyBits=0;
    }
    // 0.7.0 Test #7 native Talk trial: B45525E9 carries Freeze (FA7CD27F), Request ID (B001E5ED) and
    // Talk (F0D89AC9) only while the caller says H would talk. The game draws glyph and order. Talk
    // completes once; with F or Space (same poll, held or just released) it never fires, keeps that
    // key's own row press and drops the person to two rows. Any refusal restores two rows at once.
    {
        static unsigned keyBits;
        constexpr unsigned up=F::Foreground;
        F t;t.input=[]()->unsigned{return keyBits;};
        const auto idAt=[&](unsigned g){return patrol::FieldHint{A::AskID,other,{},L"ID",g};};
        const patrol::TargetPrompt freezeOnly{patrol::FreezePrompt|patrol::CuffPrompt,other,{}};
        presses=0;talkDown=false;keyBits=up;
        expect(!t.poll(idAt(5),freezeOnly,5,40000,label,false) && live && definition==0xA56AF926u &&
               labels[0]=="Freeze" && labels[1]=="Request ID" && labels[2].empty());          // H unavailable
        int before=removed;
        expect(!t.poll(idAt(5),freezeOnly,5,40100,label,true) && live && removed==before+1 && definition==0x54E757F4u &&
               labels[0]=="Freeze" && labels[1]=="Request ID" && labels[2]=="Talk" && grants[2]==1); // no gap
        talkDown=true;press=t.poll(idAt(5),freezeOnly,5,40200,label,true);
        expect(press && press->action==A::Talk && press->ped==other && press->generation==5);
        expect(!t.poll(idAt(5),freezeOnly,5,40250,label,true));                              // held: once
        talkDown=false;expect(!t.poll(idAt(5),freezeOnly,5,40300,label,true) && live);
        // F completes Request ID and Talk together: Request ID only, Talk gone for this person.
        keyBits=up|F::FDown;presses=101;talkDown=true;press=t.poll(idAt(5),freezeOnly,5,40400,label,true);
        expect(press && press->action==A::AskID && press->ped==other && !live);
        presses=0;talkDown=false;keyBits=up;
        expect(!t.poll(idAt(5),freezeOnly,5,40450,label,true) && live && definition==0xA56AF926u && labels[2].empty());
        // Space completes Freeze and Talk together: Freeze only.
        t.clear();
        expect(!t.poll(idAt(6),freezeOnly,6,41100,label,true) && live && definition==0x54E757F4u);
        keyBits=up|F::SpaceDown;presses=100;talkDown=true;press=t.poll(idAt(6),freezeOnly,6,41200,label,true);
        expect(press && press->action==A::Freeze && !live);
        presses=0;talkDown=false;keyBits=up;
        // F released 100 ms before Talk completes: still F's, nothing is sent.
        t.clear();
        expect(!t.poll(idAt(7),freezeOnly,7,41800,label,true) && live && definition==0x54E757F4u);
        keyBits=up|F::FDown;expect(!t.poll(idAt(7),freezeOnly,7,41900,label,true));
        keyBits=up;talkDown=true;expect(!t.poll(idAt(7),freezeOnly,7,42000,label,true) && !live);
        talkDown=false;
        // The runtime refuses the Talk child in both Talk groups: the same poll registers the original two rows.
        t.clear();refuseTalkChild=true;before=removed;
        expect(!t.poll(idAt(8),freezeOnly,8,42100,label,true) && live && removed==before+2 && definition==0xA56AF926u &&
               labels[0]=="Freeze" && labels[1]=="Request ID" && labels[2].empty());
        refuseTalkChild=false;
        // The runtime refuses group B45525E9 itself.
        t.clear();refuseTalkGroup=true;before=removed;
        expect(!t.poll(idAt(9),freezeOnly,9,42800,label,true) && live && removed==before && definition==0xA56AF926u &&
               labels[1]=="Request ID" && labels[2].empty());
        refuseTalkGroup=false;
        // The runtime revokes the Talk child later: removed now, two rows on the next poll.
        t.clear();
        expect(!t.poll(idAt(10),freezeOnly,10,43500,label,true) && live && labels[2]=="Talk");
        revokeTalk=true;expect(!t.poll(idAt(10),freezeOnly,10,43600,label,true) && !live);
        revokeTalk=false;
        expect(!t.poll(idAt(10),freezeOnly,10,43650,label,true) && live && definition==0xA56AF926u && labels[2].empty());
        // A focus blink keeps the three rows like any other group.
        t.clear();
        expect(!t.poll(idAt(11),freezeOnly,11,44300,label,true) && live && labels[2]=="Talk");
        before=removed;
        expect(!t.poll(idAt(11),{},11,44400,label,false) && live && removed==before && labels[2]=="Talk");
        // Never beside Cuff/Search (no Request ID row there).
        t.clear();
        const patrol::TargetPrompt frozenPrompt{patrol::CuffPrompt|patrol::SearchPrompt|patrol::FrozenPrompt,other,{}};
        expect(!t.poll(idAt(12),frozenPrompt,12,45100,label,true) && live && definition==0xA56AF926u &&
               labels[0]=="Cuff" && labels[1]=="Search" && labels[2].empty());
        t.clear();
        // 0.7.0 Test #9: Talk no longer needs Freeze. Unfrozen (CuffPrompt alone): no Cuff row, Request ID
        // on F (B001E5ED) and Talk; FA7CD27F is neither requested nor granted.
        const patrol::TargetPrompt cuffOnly{patrol::CuffPrompt,other,{}};
        expect(!t.poll(idAt(13),cuffOnly,13,45800,label,true) && live && definition==0x54E757F4u && labels[0].empty() &&
               labels[1]=="Request ID" && labels[2]=="Talk" && !grants[0] && grants[1]==1 && grants[2]==1);
        // 0.7.0 Test #8: Test 7 drew the F0D89AC9 Talk row on R and it never completed. A fresh R on the
        // live Talk row sends Talk once after the grace; a late native Talk is ignored, a native Talk
        // inside the grace is sent alone, and R does nothing without the Talk row or once it is not live.
        t.clear();presses=0;talkDown=false;keyBits=up;
        expect(!t.poll(idAt(14),freezeOnly,14,46500,label,true) && live && labels[2]=="Talk");
        expect(!t.poll(idAt(14),freezeOnly,14,46550,label,true));
        keyBits=up|F::RDown;expect(!t.poll(idAt(14),freezeOnly,14,46600,label,true));
        press=t.poll(idAt(14),freezeOnly,14,46900,label,true);
        expect(press && press->action==A::Talk && press->ped==other && press->generation==14 && t.fromSpace);
        expect(!t.poll(idAt(14),freezeOnly,14,47000,label,true) && !t.fromSpace);           // held: once
        talkDown=true;expect(!t.poll(idAt(14),freezeOnly,14,47100,label,true) && live);       // late native Talk
        expect(patrol::fleetSamples.back()=="Focus / native Talk after R fallback ignored");
        talkDown=false;expect(!t.poll(idAt(14),freezeOnly,14,47200,label,true));
        keyBits=up;expect(!t.poll(idAt(14),freezeOnly,14,48500,label,true));
        keyBits=up|F::RDown;expect(!t.poll(idAt(14),freezeOnly,14,48550,label,true));
        talkDown=true;press=t.poll(idAt(14),freezeOnly,14,48600,label,true);
        expect(press && press->action==A::Talk && !t.fromSpace);
        talkDown=false;expect(!t.poll(idAt(14),freezeOnly,14,48700,label,true) && !t.poll(idAt(14),freezeOnly,14,49000,label,true));
        // H unavailable: two rows, no Talk row, R sends nothing.
        keyBits=up;expect(!t.poll(idAt(14),freezeOnly,14,49500,label,false) && live && labels[2].empty());
        keyBits=up|F::RDown;
        expect(!t.poll(idAt(14),freezeOnly,14,49550,label,false) && !t.poll(idAt(14),freezeOnly,14,49900,label,false) && !t.fromSpace);
        // Focus blinks inside the grace: kept rows are not live, nothing is sent and the drop is logged.
        t.clear();keyBits=up;
        expect(!t.poll(idAt(15),freezeOnly,15,50200,label,true) && labels[2]=="Talk" && !t.poll(idAt(15),freezeOnly,15,50250,label,true));
        keyBits=up|F::RDown;expect(!t.poll(idAt(15),freezeOnly,15,50300,label,true));
        expect(!t.poll(idAt(15),{},15,50400,label,false) && live);
        expect(!t.poll(idAt(15),{},15,50600,label,false) && live && !t.fromSpace &&
               patrol::fleetSamples.back()=="Focus / key fallback / R / Talk / dropped / row not live at grace end");
        // 0.7.0 Test #9 (Request ID alone on Shift, stock Warn on Space, no Talk). A focused
        // person with nothing coercive offered gets Request ID on F plus Talk. Space (Warn) sends nothing,
        // F sends Request ID once, the native Talk completion selects Talk once.
        t.clear();presses=0;talkDown=false;keyBits=up;
        const patrol::TargetPrompt nothingCoercive{0u,other,{}};
        expect(!t.poll(idAt(16),nothingCoercive,16,51000,label,true) && live && definition==0x54E757F4u &&
               labels[0].empty() && labels[1]=="Request ID" && labels[2]=="Talk" && !grants[0] && grants[1]==1 && grants[2]==1);
        expect(!t.poll(idAt(16),nothingCoercive,16,51050,label,true));
        keyBits=up|F::SpaceDown;
        expect(!t.poll(idAt(16),nothingCoercive,16,51100,label,true) && !t.poll(idAt(16),nothingCoercive,16,51400,label,true) &&
               !t.fromSpace && live && labels[2]=="Talk");
        keyBits=up;expect(!t.poll(idAt(16),nothingCoercive,16,51500,label,true));
        keyBits=up|F::FDown;expect(!t.poll(idAt(16),nothingCoercive,16,51550,label,true));
        press=t.poll(idAt(16),nothingCoercive,16,51850,label,true);
        expect(press && press->action==A::AskID && press->ped==other && t.fromSpace && live);
        keyBits=up;expect(!t.poll(idAt(16),nothingCoercive,16,52300,label,true));
        talkDown=true;press=t.poll(idAt(16),nothingCoercive,16,52400,label,true);
        expect(press && press->action==A::Talk && press->ped==other && press->generation==16 && !t.fromSpace);
        expect(!t.poll(idAt(16),nothingCoercive,16,52450,label,true));                       // held: once
        talkDown=false;
        // Another person's ID hint never joins this person's Freeze group, and gets no Talk row there.
        t.clear();
        const patrol::TargetPrompt otherFreeze{patrol::FreezePrompt,other,{}};
        expect(!t.poll(patrol::FieldHint{A::AskID,civilian,{},L"ID",16},otherFreeze,16,53000,label,true) && live &&
               definition==0x61FC3952u && labels[0]=="Freeze" && labels[1].empty() && labels[2].empty());
        // A three-row group kept through a blink still shows Talk for its old person. Once the live ID hint
        // names someone else, neither the native Talk completion nor R talks to anyone.
        t.clear();presses=0;talkDown=false;keyBits=up;
        expect(!t.poll(idAt(17),otherFreeze,17,54000,label,true) && live && labels[2]=="Talk");
        const patrol::FieldHint civilianId{A::AskID,civilian,{},L"ID",17};
        before=removed;
        expect(!t.poll(civilianId,otherFreeze,17,54050,label,true) && live && removed==before);    // kept
        keyBits=up|F::RDown;
        expect(!t.poll(civilianId,otherFreeze,17,54100,label,true) && !t.poll(civilianId,otherFreeze,17,54400,label,true) &&
               !t.fromSpace);                                                                    // R starts nothing
        keyBits=up;talkDown=true;
        expect(!t.poll(civilianId,otherFreeze,17,54500,label,true) && live && removed==before && labels[2]=="Talk");
        expect(patrol::fleetSamples.back()=="Focus / Talk / ignored / not the live ID target");
        talkDown=false;
        t.clear();keyBits=0;
    }
    // One held key is one request, also across a group rebuild. The native completion is a level: with
    // the key still down when the next group registers, it must be released before that group's row acts.
    {
        static unsigned keyBits;
        constexpr unsigned up=F::Foreground,spaceHeld=F::Foreground|F::SpaceDown,fHeld=F::Foreground|F::FDown,
            rHeld=F::Foreground|F::RDown;
        F carry;carry.input=[]()->unsigned{return keyBits;};
        const patrol::TargetPrompt freezing{patrol::FreezePrompt|patrol::CuffPrompt,other,{}};
        const patrol::TargetPrompt frozenRows{patrol::FreezePrompt|patrol::CuffPrompt|patrol::SearchPrompt|patrol::FrozenPrompt,other,{}};
        const patrol::TargetPrompt freezeB{patrol::FreezePrompt|patrol::CuffPrompt,civilian,{}};
        const patrol::FieldHint idB{A::AskID,civilian,{},L"ID",5};
        // Space held through Freeze: the same person's Cuff takes the slot after the 500 ms quiet.
        presses=0;talkDown=false;keyBits=up;
        expect(!carry.poll(id,freezing,5,80000,label) && live && labels[0]=="Freeze");
        keyBits=spaceHeld;presses=100;press=carry.poll(id,freezing,5,80100,label);
        expect(press && press->action==A::Freeze && press->ped==other);
        expect(!carry.poll(id,frozenRows,5,80200,label) && !live);
        expect(!carry.poll(id,frozenRows,5,80600,label) && live && labels[0]=="Cuff" && labels[1]=="Search");
        expect(!carry.poll(id,frozenRows,5,80650,label));                                    // was: Cuff, unasked
        expect(!carry.poll(id,frozenRows,5,81200,label) && grants[0]==1);
        keyBits=up;                                                                          // released, completion lingers
        expect(!carry.poll(id,frozenRows,5,81300,label) && grants[0]==2);                    // re-granted, not sent
        presses=0;expect(!carry.poll(id,frozenRows,5,81320,label));
        keyBits=spaceHeld;presses=100;press=carry.poll(id,frozenRows,5,81350,label);
        expect(press && press->action==A::Cuff && press->ped==other && !carry.fromSpace);    // a fresh press works
        // Space held through Freeze on A while the focus moves to B: B is not frozen by A's press.
        carry.clear();presses=0;keyBits=up;
        expect(!carry.poll(id,freezing,5,83000,label) && live && labels[0]=="Freeze");
        keyBits=spaceHeld;presses=100;press=carry.poll(id,freezing,5,83100,label);
        expect(press && press->action==A::Freeze && press->ped==other);
        expect(!carry.poll(idB,freezeB,5,83200,label) && !live);
        expect(!carry.poll(idB,freezeB,5,83600,label) && live && labels[0]=="Freeze");
        expect(!carry.poll(idB,freezeB,5,83650,label));                                      // was: Freeze on B
        presses=0;keyBits=up;expect(!carry.poll(idB,freezeB,5,83700,label));
        keyBits=spaceHeld;presses=100;press=carry.poll(idB,freezeB,5,83750,label);
        expect(press && press->action==A::Freeze && press->ped==civilian);
        // F completes Request ID and Talk together. The two rows return on the next poll, F still down.
        carry.clear();presses=0;keyBits=up;
        expect(!carry.poll(id,freezing,5,85000,label,true) && live && labels[2]=="Talk");
        keyBits=fHeld;presses=101;talkDown=true;press=carry.poll(id,freezing,5,85100,label,true);
        expect(press && press->action==A::AskID && press->ped==other && !live);
        expect(!carry.poll(id,freezing,5,85120,label,true) && live && definition==0xA56AF926u);
        expect(!carry.poll(id,freezing,5,85140,label,true));                                 // was: a second Request ID
        presses=0;talkDown=false;keyBits=up;expect(!carry.poll(id,freezing,5,85200,label,true));
        keyBits=fHeld;presses=101;press=carry.poll(id,freezing,5,85250,label,true);
        expect(press && press->action==A::AskID && press->ped==other);
        carry.clear();
        // R held through Talk to A never opens Talk with B.
        F voice;voice.input=[]()->unsigned{return keyBits;};
        presses=0;keyBits=up;
        expect(!voice.poll(id,freezing,5,87000,label,true) && live && labels[2]=="Talk");
        keyBits=rHeld;talkDown=true;press=voice.poll(id,freezing,5,87100,label,true);
        expect(press && press->action==A::Talk && press->ped==other);
        expect(!voice.poll(idB,freezeB,5,87200,label,true) && !live);
        expect(!voice.poll(idB,freezeB,5,87600,label,true) && live && labels[2]=="Talk");
        expect(!voice.poll(idB,freezeB,5,87650,label,true));                                 // was: Talk to B
        talkDown=false;keyBits=up;expect(!voice.poll(idB,freezeB,5,87700,label,true));
        keyBits=rHeld;talkDown=true;press=voice.poll(idB,freezeB,5,87750,label,true);
        expect(press && press->action==A::Talk && press->ped==civilian);
        talkDown=false;voice.clear();keyBits=0;
    }
    // The same for a controller. No keyboard key is down, so only the pad shows that the press is an old one.
    {
        static menuInput::PadSample padNow;
        const auto holdPad=[&](unsigned buttons){padNow.connected=true;padNow.pad.wButtons=WORD(buttons);};
        F stick;stick.input=[]()->unsigned{return F::Foreground;};
        stick.pad.read=[]()->menuInput::PadSample{return padNow;};
        const patrol::TargetPrompt freezing{patrol::FreezePrompt|patrol::CuffPrompt,other,{}};
        const patrol::TargetPrompt frozenRows{patrol::FreezePrompt|patrol::CuffPrompt|patrol::SearchPrompt|patrol::FrozenPrompt,other,{}};
        const patrol::TargetPrompt freezeB{patrol::FreezePrompt|patrol::CuffPrompt,civilian,{}};
        const patrol::FieldHint idB{A::AskID,civilian,{},L"ID",5};
        presses=0;talkDown=false;holdPad(0);
        expect(!stick.poll(id,freezing,5,90000,label) && live && labels[0]=="Freeze");
        holdPad(XINPUT_GAMEPAD_X);presses=100;press=stick.poll(id,freezing,5,90100,label);
        expect(press && press->action==A::Freeze && press->ped==other);
        expect(!stick.poll(id,frozenRows,5,90200,label) && !live);
        expect(!stick.poll(id,frozenRows,5,90600,label) && live && labels[0]=="Cuff" && labels[1]=="Search");
        expect(!stick.poll(id,frozenRows,5,90650,label));                                    // was: Cuff, unasked
        expect(!stick.poll(id,frozenRows,5,91200,label) && grants[0]==1);
        holdPad(0);                                                                          // released, completion lingers
        expect(!stick.poll(id,frozenRows,5,91300,label) && grants[0]==2);                    // re-granted, not sent
        presses=0;expect(!stick.poll(id,frozenRows,5,91320,label));
        holdPad(XINPUT_GAMEPAD_X);presses=100;press=stick.poll(id,frozenRows,5,91350,label);
        expect(press && press->action==A::Cuff && press->ped==other && !stick.fromSpace);    // a fresh press works
        // An unrelated button held since before the rows showed never blocks a fresh press.
        stick.clear();presses=0;holdPad(XINPUT_GAMEPAD_LEFT_SHOULDER);
        expect(!stick.poll(id,freezing,5,93000,label) && live && labels[0]=="Freeze");
        holdPad(XINPUT_GAMEPAD_LEFT_SHOULDER|XINPUT_GAMEPAD_X);presses=100;press=stick.poll(id,freezing,5,93100,label);
        expect(press && press->action==A::Freeze && press->ped==other);
        // Held while the focus moves to B: B is not frozen by A's press, nor after a pad dropout.
        expect(!stick.poll(idB,freezeB,5,93200,label) && !live);
        expect(!stick.poll(idB,freezeB,5,93600,label) && live && labels[0]=="Freeze");
        expect(!stick.poll(idB,freezeB,5,93650,label));                                      // was: Freeze on B
        padNow={};presses=0;expect(!stick.poll(idB,freezeB,5,93700,label));
        holdPad(XINPUT_GAMEPAD_X);presses=100;expect(!stick.poll(idB,freezeB,5,93750,label));
        holdPad(0);presses=0;expect(!stick.poll(idB,freezeB,5,93800,label));
        holdPad(XINPUT_GAMEPAD_X);presses=100;press=stick.poll(idB,freezeB,5,93850,label);
        expect(press && press->action==A::Freeze && press->ped==civilian);
        stick.clear();padNow={};presses=0;
    }
    // A second person frozen beside a held prisoner. contextFor always gives a frozen person Search with Cuff,
    // so a blink leaves the prisoner's (or their own) Request ID, which is no subset of Cuff/Search.
    {
        F beside;beside.input=[]()->unsigned{return F::Foreground;};
        beside.pad.read=[]()->menuInput::PadSample{return {};};
        const patrol::TargetPrompt frozenRows{patrol::CuffPrompt|patrol::SearchPrompt|patrol::FrozenPrompt,other,{}};
        const patrol::TargetPrompt prisonerOnly{0u,civilian,{}};
        const patrol::TargetPrompt prisonerRows{patrol::EscortPrompt|patrol::SearchPrompt,civilian,{}};
        const patrol::FieldHint prisonerId{A::AskID,civilian,{},L"ID",5};
        presses=0;talkDown=false;
        expect(!beside.poll(id,frozenRows,5,95000,label) && live && labels[0]=="Cuff" && labels[1]=="Search");
        int before=removed;
        beside.blink=true;
        expect(!beside.poll(prisonerId,prisonerOnly,5,95100,label) && live && removed==before && labels[0]=="Cuff"); // was: replaced
        expect(!beside.poll(id,{},5,95150,label) && live && removed==before && labels[0]=="Cuff");                   // was: replaced
        presses=100;press=beside.poll(prisonerId,prisonerOnly,5,95200,label);
        expect(press && press->action==A::Cuff && press->ped==other && !beside.fromSpace);
        presses=0;beside.blink=false;
        expect(!beside.poll(id,frozenRows,5,95300,label) && live && removed==before);                                // back: renewed
        beside.blink=true;                                                                                           // over: not kept
        expect(!beside.poll(prisonerId,prisonerOnly,5,96600,label) && live && removed==before+1 &&
               labels[0].empty() && labels[1]=="Request ID");
        // Really looking at the prisoner is not a blink: their rows replace the frozen person's at once.
        beside.clear();beside.blink=false;
        expect(!beside.poll(id,frozenRows,5,97300,label) && live && labels[0]=="Cuff");
        before=removed;
        expect(!beside.poll(prisonerId,prisonerRows,5,97400,label) && live && removed==before+1 && labels[0]=="Escort");
        beside.clear();
    }
    vh::runtime.call=saved;
    {
        // The press itself re-checks: a focus Cuff (row, kept row or Space) needs that person frozen now.
        using namespace patrol;
        const auto savedStage=stage;const auto savedSuspect=suspect;const auto savedDuty=desired.duty;
        expect(otherStops.empty() && !Request{Action::Cuff,0,0}.fromFocus);
        desired.duty=true;stage=Custody::None;suspect={};
        expect(!frozenNow(civilian) && !frozenNow(other));
        expect(act(Request{Action::Cuff,0,shift,civilian,true,{},{},false,false,true},player)==L"Order this person to freeze first." &&
               stage==Custody::None && !suspect.valid());
        stage=Custody::Stopped;suspect=civilian;
        expect(frozenNow(civilian) && !frozenNow(other));
        stage=Custody::Fled;expect(!frozenNow(civilian));
        expect(act(Request{Action::Cuff,0,shift,civilian,true,{},{},false,false,true},player)==L"Order this person to freeze first." &&
               stage==Custody::Fled);
        stage=Custody::None;suspect={};
        otherStops.push_back(FrozenSubject{other,player});
        expect(frozenNow(other) && !frozenNow(civilian));
        otherStops.clear();
        // 0.7.0 Test #9: choices come from the same focus entity as the ID hint (refreshChoices right after
        // guard.sample). With another prisoner cuffed, a freshly focused eligible person gets Freeze (no
        // native Cuff before the freeze) and the press-time check (custody(), aimed) accepts that person;
        // an empty or unrelated focus never names them.
        {
            const auto savedHighlighted=highlighted;const auto savedCar=highlightedCar;const auto savedOptions=aimOptions;
            const auto savedIdShift=idShift;const auto savedId=idSubject;const auto savedIntake=intakeSubject;
            const auto savedAimed=aimed;
            // {30,1} is the fixture car. The mock's arrestingSomeone (custody.cpp:558) only accepts player,
            // unitDriver and civilian, and Surrender::available asks it about the focused person; the prisoner
            // is only read through the custody branch, the other focus is the unit driver.
            const Ped prisoner{91,3},unrelated=unitDriver;
            stage=Custody::Cuffed;suspect=prisoner;
            highlighted=prisoner;aimOptions=0;                                   // stale: the retained prisoner
            refreshChoices(player,std::optional<Entity>(civilian),shift,true);
            expect(highlighted==civilian && idShift==shift && (aimOptions&FreezePrompt) && !(aimOptions&FrozenPrompt));
            aimed=civilian;
            const auto atPress=contextFor(player);
            expect(atPress.target==civilian && (atPress.mask&flagsFor(Action::Freeze)));
            refreshChoices(player,std::optional<Entity>(Entity{}),shift,true);
            expect(highlighted!=civilian && !(aimOptions&FreezePrompt));
            refreshChoices(player,std::optional<Entity>(unrelated),shift,true);
            // Another focused person never yields civilian; any Freeze offered is that focused person's own.
            expect(highlighted!=civilian && (!(aimOptions&FreezePrompt) || highlighted==unrelated));
            highlighted=savedHighlighted;highlightedCar=savedCar;aimOptions=savedOptions;
            idShift=savedIdShift;idSubject=savedId;intakeSubject=savedIntake;aimed=savedAimed;
        }
        // 0.7.0 Test #9 dispatch boundary (focusPressRefusal, run() admits every focus-group press through it).
        // The old check "press ped != choices ped" dropped every F/R fallback on a person shown with Request
        // ID alone. Now ID and Talk need the live ID hint for that person and that person in direct focus;
        // stale, unfocused or unrelated targets, jumps and cars still refuse.
        {
            const auto savedAimed=aimed;const auto savedCar=officerCar;
            const auto is=[](const char* why,const char* text){return why && !strcmp(why,text);};
            const Ped prisoner{91,3};
            const FieldHint idPress{Action::AskID,civilian,{},L"ID",shift};      // also the live ID hint
            const FieldHint talkPress{Action::Talk,civilian,{},nullptr,shift};
            const FieldHint freezePress{Action::Freeze,civilian,{},nullptr,shift};
            const TargetPrompt none{},withPrisoner{0u,prisoner,{}},freezeChoice{FreezePrompt,civilian,{}};
            stage=Custody::Cuffed;suspect=prisoner;
            aimed=civilian;officerCar={};
            expect(!focusPressRefusal(player,idPress,true,idPress,none));             // F on ID alone, no choices
            expect(!focusPressRefusal(player,talkPress,true,idPress,withPrisoner));   // R beside a retained prisoner
            expect(!focusPressRefusal(player,talkPress,false,idPress,none));          // native Talk completion
            expect(!focusPressRefusal(player,freezePress,true,idPress,freezeChoice)); // Space Freeze still admitted
            expect(is(focusPressRefusal(player,freezePress,true,idPress,none),"focus lost or menu up"));
            expect(is(focusPressRefusal(player,freezePress,true,idPress,withPrisoner),"focus moved to another person"));
            const FieldHint otherId{Action::AskID,unitDriver,{},L"ID",shift};
            expect(is(focusPressRefusal(player,talkPress,true,otherId,none),"not the live ID target"));
            expect(is(focusPressRefusal(player,talkPress,false,otherId,none),"not the live ID target"));
            expect(is(focusPressRefusal(player,idPress,true,FieldHint{},none),"not the live ID target")); // menu up: no hint
            expect(is(focusPressRefusal(player,FieldHint{Action::AskID,civilian,{},L"ID",shift+1},true,idPress,none),
                      "not the live ID target"));                                    // previous shift
            aimed={};
            expect(is(focusPressRefusal(player,idPress,true,idPress,none),"not the direct focus"));
            expect(is(focusPressRefusal(player,talkPress,false,idPress,none),"not the direct focus"));
            aimed=unitDriver;                                                        // focus on someone else
            expect(is(focusPressRefusal(player,idPress,true,idPress,none),"not the direct focus"));
            aimed=civilian;officerCar=Vehicle{30,1};
            expect(is(focusPressRefusal(player,idPress,true,idPress,none),"entering or in a vehicle"));
            expect(!focusPressRefusal(player,talkPress,false,idPress,none));          // car check is for keys only
            aimed=savedAimed;officerCar=savedCar;
        }
        stage=savedStage;suspect=savedSuspect;desired.duty=savedDuty;
    }
    puts("Native action groups checked against distinct input slots, blocked until grant, re-granted, retargeted and removed.");
}
