// 0.8.0 K9 page of the action wheel: the pure slots, then the real capture()/tick() keyboard and pad paths.
// Include after tests/radio-radial.inc (needs captureHud, readScriptedPad and require). Every seam is mocked:
// no renderer, backend, hook or direction helper runs, and nothing reaches patrol::sendK9.
static patrol::WheelContext k9WheelLive;
static patrol::K9Status k9WheelStatus, k9WheelPinned;
static int k9WheelSends=0, k9WheelOrders=0, k9WheelDirection=-1, k9WheelRestarts=0;
static patrol::Action k9WheelSent=patrol::Action::Release, k9WheelOrder=patrol::Action::Release;
static FlorinidaRadialPayload k9WheelShown{};
static patrol::WheelContext k9WheelSnapshot() { return k9WheelLive; }
static bool k9WheelDispatch(patrol::Action a,const patrol::WheelContext&) { ++k9WheelSends; k9WheelSent=a; return true; }
static patrol::K9Status k9WheelStatusNow() { return k9WheelStatus; }
static bool k9WheelSendK9(patrol::Action a,const patrol::K9Status& k) { ++k9WheelOrders; k9WheelOrder=a; k9WheelPinned=k; return true; }
static void k9WheelBegin(HWND,bool) { ++k9WheelRestarts; }
static void k9WheelEnd() {}
static int k9WheelPoll(const XINPUT_GAMEPAD&) { return k9WheelDirection; }
static int k9WheelDraw(const FlorinidaRadialPayload* p) { k9WheelShown=*p; return 1; }
static bool k9WheelFooter(const wchar_t* part) { return wcsstr(k9WheelShown.footer,part)!=nullptr; }
static bool k9WheelNoAttack(const actionWheel::Slots& s) {
    for(const auto& slot:s) if(slot.kind==actionWheel::Kind::Command && slot.action==patrol::Action::K9Attack) return false;
    return true;
}

static void exerciseK9Wheel() {
    using A=patrol::Action;
    // Pure slots. No dog: Spawn north, Adopt beside it, the rest muted.
    patrol::K9Status k{}; k.generation=7; k.serial=1; k.onFoot=true;
    auto s=actionWheel::k9Layout(k);
    require(s[0].action==A::K9Spawn && s[0].enabled && !wcscmp(s[0].label,L"Spawn K9") && s[0].icon==FlorinidaIconDog);
    require(s[1].action==A::K9Adopt && !s[1].enabled && !wcscmp(s[1].target,L"Aim at a police dog"));
    for(size_t i=2;i<8;++i) require(!s[i].enabled && !wcscmp(s[i].target,L"No K9 deployed"));
    require(k9WheelNoAttack(s));
    k.adopt={21,1}; s=actionWheel::k9Layout(k); require(s[1].enabled && s[1].action==A::K9Adopt);
    k.onFoot=false; s=actionWheel::k9Layout(k); require(!s[0].enabled && !wcscmp(s[0].target,L"Step out on foot first"));
    // Dog out, nothing aimed: suspect orders muted with a hint, the rest live.
    k={}; k.generation=7; k.serial=1; k.onFoot=true; k.dog={31,1};
    s=actionWheel::k9Layout(k);
    const A k9Orders[8]{A::K9Recall,A::K9Track,A::K9Tackle,A::K9Contain,A::K9Enter,A::K9Lie,A::K9Stay,A::K9Sit};
    const wchar_t* k9Labels[8]{L"Recall K9",L"Track",L"Tackle",L"Contain",L"Enter Car",L"Lie Down",L"Stay",L"Sit"};
    for(size_t i=0;i<8;++i)
        require(s[i].kind==actionWheel::Kind::Command && s[i].action==k9Orders[i] && !wcscmp(s[i].label,k9Labels[i]));
    require(s[0].enabled && !s[1].enabled && !s[2].enabled && !s[3].enabled && s[4].enabled && s[5].enabled && s[6].enabled && s[7].enabled);
    require(!wcscmp(s[2].target,L"Aim at a suspect first") && k9WheelNoAttack(s));
    k.target={41,1}; s=actionWheel::k9Layout(k);
    require(s[1].enabled && s[2].enabled && s[3].enabled && !wcscmp(s[2].target,L"Aimed suspect") && k9WheelNoAttack(s));
    // Riding: Exit replaces Enter, ground orders wait.
    k.riding=true; s=actionWheel::k9Layout(k);
    require(s[4].action==A::K9Exit && s[4].enabled && !wcscmp(s[4].label,L"Exit Car"));
    require(!s[5].enabled && !s[6].enabled && !s[7].enabled && !wcscmp(s[5].target,L"K9 is in the car") && k9WheelNoAttack(s));
    // No shift: nothing at all.
    k.generation=0; s=actionWheel::k9Layout(k);
    for(const auto& slot:s) require(!slot.enabled);
    // Switch inputs never collide with the opener.
    constexpr UINT LB=XINPUT_GAMEPAD_LEFT_SHOULDER,LS=XINPUT_GAMEPAD_LEFT_THUMB,PA=XINPUT_GAMEPAD_A,PB=XINPUT_GAMEPAD_B,
        PX=XINPUT_GAMEPAD_X,PY=XINPUT_GAMEPAD_Y;
    require(actionWheel::k9Key('Y')=='K' && actionWheel::k9Key('K')=='J');
    require(actionWheel::k9Button(LB|LS)==PA && actionWheel::k9Button(LB|PA)==PY && actionWheel::k9Button(PA|PY)==PX &&
            !actionWheel::k9Button(PA|PX|PY) && !actionWheel::k9ButtonLabel(0));

    // Real input path.
    const auto savedKeys=keys; const auto savedChords=chords; const auto savedSample=padSample; const auto savedState=state;
    const auto savedDraw=actionWheel::draw; const auto savedSnapshot=actionWheel::snapshot; const auto savedDispatch=actionWheel::dispatch;
    const auto savedBegin=actionWheel::directionBegin; const auto savedEnd=actionWheel::directionEnd; const auto savedPoll=actionWheel::directionPoll;
    const auto savedK9=actionWheel::k9Snapshot; const auto savedSendK9=actionWheel::k9Dispatch; const auto savedHint=actionWheel::switchHint;
    actionWheel::draw=k9WheelDraw; actionWheel::snapshot=k9WheelSnapshot; actionWheel::dispatch=k9WheelDispatch;
    actionWheel::directionBegin=k9WheelBegin; actionWheel::directionEnd=k9WheelEnd; actionWheel::directionPoll=k9WheelPoll;
    actionWheel::k9Snapshot=k9WheelStatusNow; actionWheel::k9Dispatch=k9WheelSendK9;
    k9WheelLive={}; k9WheelLive.mode=patrol::WheelMode::TrafficStop; k9WheelLive.generation=7;
    for(A a:{A::AskID,A::DriverOut,A::SearchVehicle,A::Tow,A::EndTrafficStop,A::RequestGround,A::RadioPlate})
        k9WheelLive.sectors[k9WheelLive.count++]=a;
    k9WheelLive.enabled=0x7Fu;
    const auto fresh=[]{
        k9WheelStatus={}; k9WheelStatus.generation=7; k9WheelStatus.serial=3; k9WheelStatus.onFoot=true;
        k9WheelStatus.dog={31,1}; k9WheelStatus.target={41,1}; k9WheelStatus.text=L"K9 following";
    };
    fresh();
    hud=&captureHud; padSample=readScriptedPad; scriptedPad={};
    keys[Radial]=radialDefault; chords[Radial]=LB|LS;
    state=State::Available; opened=false; ownsHold=false; phoneRequested=false; page->open=0; page->buttons=0;
    keyEvents.clear(); tick();
    const auto wheelKey=[](bool down){return capture(radialDefault,down);};

    // Keyboard: K switches pages; the footer names it beside release and Esc.
    k9WheelDirection=-1;
    require(wheelKey(true)); tick();
    require(actionWheel::active() && !actionWheel::k9() && !wcscmp(k9WheelShown.context,L"Traffic stop"));
    require(k9WheelFooter(L"K K9") && k9WheelFooter(L"Esc to cancel") && k9WheelFooter(L"Release to select"));
    const int restarts=k9WheelRestarts;
    require(capture('K',true)); tick();
    require(actionWheel::k9() && !wcscmp(k9WheelShown.context,L"K9") && k9WheelShown.selected==-1 && k9WheelRestarts==restarts+1);
    require(!wcscmp(k9WheelShown.title,L"Choose a K9 command") && !wcscmp(k9WheelShown.target,L"K9 following"));
    require(k9WheelFooter(L"K Scene") && !wcscmp(k9WheelShown.slots[0].label,L"Recall K9"));
    require(k9WheelShown.slots[0].icon==FlorinidaIconDog && (k9WheelShown.slots[0].flags&FlorinidaRadialEnabled));
    // Auto-repeat never switches back; the release is taken too.
    require(capture('K',true)); tick(); require(actionWheel::k9());
    require(capture('K',false));
    k9WheelDirection=0; tick(); require(k9WheelShown.selected==0 && !wcscmp(k9WheelShown.target,L"Call the dog to heel"));
    require(wheelKey(false)); tick();
    require(!actionWheel::active() && k9WheelOrders==1 && k9WheelOrder==A::K9Recall && k9WheelPinned.serial==3 && !k9WheelSends);
    tick(); require(k9WheelOrders==1);
    // The third page: scene tools, sent without a pinned target. Muted from the driver's seat.
    {
        static std::vector<A> sceneSent; const auto savedScene=actionWheel::sceneDispatch;
        actionWheel::sceneDispatch=[](A a,uint64_t,Ped){sceneSent.push_back(a);};
        const auto scene=[&]{require(wheelKey(true)); tick();for(int i=0;i<2;++i){require(capture('K',true)); tick(); require(capture('K',false));}};
        k9WheelDirection=0; scene();
        require(!actionWheel::k9() && !wcscmp(k9WheelShown.context,L"Scene") && k9WheelFooter(L"K Back") && !wcscmp(k9WheelShown.slots[0].label,L"Place Cone"));
        require(wheelKey(false)); tick(); require(sceneSent==std::vector<A>{A::PlaceCone} && !k9WheelSends && k9WheelOrders==1);
        k9WheelDirection=3; scene(); require(wheelKey(false)); tick(); require(sceneSent.back()==A::BreathTest);
        k9WheelLive.inCar=true; scene(); require(!wcscmp(k9WheelShown.target,L"Step out on foot first"));
        require(wheelKey(false)); tick(); require(sceneSent.size()==2); k9WheelLive.inCar=false;
        actionWheel::sceneDispatch=savedScene;
    }
    // K three times returns to the context page; its own commands still go to sendWheel.
    k9WheelDirection=1;
    require(wheelKey(true)); tick();
    require(capture('K',true)); tick(); require(capture('K',false));
    require(capture('K',true)); tick(); require(capture('K',false));
    require(capture('K',true)); tick(); require(capture('K',false));
    require(!actionWheel::k9() && !wcscmp(k9WheelShown.context,L"Traffic stop") && k9WheelFooter(L"K K9"));
    require(wheelKey(false)); tick();
    require(k9WheelSends==1 && k9WheelSent==A::DriverOut && k9WheelOrders==1);
    // Aim pinned at open survives the player looking away; a stale serial sends nothing.
    k9WheelDirection=2;
    require(wheelKey(true)); tick();
    k9WheelStatus.target={};
    require(capture('K',true)); tick(); require(capture('K',false));
    require((k9WheelShown.slots[2].flags&FlorinidaRadialEnabled)!=0u);
    require(wheelKey(false)); tick();
    require(k9WheelOrders==2 && k9WheelOrder==A::K9Tackle && k9WheelPinned.target.valid());
    fresh(); k9WheelDirection=0;
    require(wheelKey(true)); tick(); require(capture('K',true)); tick(); require(capture('K',false));
    k9WheelStatus.serial=4;
    {
        // The dog changed mid-gesture: no order, and the player is told why.
        const auto priorNotice=notice; const auto priorUntil=noticeUntil;
        notice.clear(); noticeUntil=0;
        require(wheelKey(false)); tick(); require(k9WheelOrders==2 && !actionWheel::active());
        require(GetTickCount64()<noticeUntil && notice==L"K9 changed. Check the K9 status and try again.");
        notice=priorNotice; noticeUntil=priorUntil;
    }
    // Targetless: Track muted with a hint, release inert.
    fresh(); k9WheelStatus.target={}; k9WheelDirection=1;
    require(wheelKey(true)); tick(); require(capture('K',true)); tick(); require(capture('K',false));
    require(!(k9WheelShown.slots[1].flags&FlorinidaRadialEnabled) && !wcscmp(k9WheelShown.target,L"Aim at a suspect first"));
    require(wheelKey(false)); tick(); require(k9WheelOrders==2);
    // Esc on the K9 page cancels; neutral release sends nothing.
    fresh(); k9WheelDirection=0;
    require(wheelKey(true)); tick(); require(capture('K',true)); tick(); require(capture('K',false));
    require(capture(VK_ESCAPE,true)); tick(); require(!actionWheel::active());
    require(capture(VK_ESCAPE,false) && wheelKey(false)); tick(); require(k9WheelOrders==2);
    k9WheelDirection=-1;
    require(wheelKey(true)); tick(); require(capture('K',true)); tick(); require(capture('K',false));
    require(wheelKey(false)); tick(); require(k9WheelOrders==2 && k9WheelSends==1);
    // Outside the wheel K belongs to the game (unless the player bound it to something else).
    if(std::none_of(keys.begin(),keys.end(),[](UINT v){return v=='K';}) && !rowBindings['K'])
        require(!capture('K',true) && !capture('K',false));
    // Pursuit context switches too.
    const auto trafficLive=k9WheelLive;
    k9WheelLive={}; k9WheelLive.mode=patrol::WheelMode::Pursuit; k9WheelLive.generation=7;
    for(A a:{A::Roadblock,A::RequestGround,A::RequestAir}) k9WheelLive.sectors[k9WheelLive.count++]=a;
    k9WheelLive.enabled=0x7u;
    require(wheelKey(true)); tick(); require(!wcscmp(k9WheelShown.context,L"Pursuit"));
    require(capture('K',true)); tick(); require(capture('K',false)); require(actionWheel::k9());
    require(capture(VK_ESCAPE,true)); tick(); require(capture(VK_ESCAPE,false) && wheelKey(false)); tick();
    k9WheelLive=trafficLive;
    // K opens the wheel: J switches, K stays the opener.
    keys[Radial]='K'; k9WheelDirection=0;
    require(capture('K',true)); tick(); require(actionWheel::active() && k9WheelFooter(L"J K9"));
    require(capture('J',true)); tick(); require(capture('J',false)); require(actionWheel::k9() && k9WheelFooter(L"J Scene"));
    require(capture('K',false)); tick(); require(!actionWheel::active() && k9WheelOrders==3 && k9WheelOrder==A::K9Recall);
    keys[Radial]=radialDefault;

    // Controller: A switches while the chord is held, B cancels, holding A never repeats.
    const auto pad=[](UINT buttons){scriptedPad.connected=true;scriptedPad.pad.wButtons=WORD(buttons);tick();};
    pad(0); k9WheelDirection=0;
    pad(LB); pad(LB|LS);
    require(actionWheel::controller() && !actionWheel::k9() && k9WheelFooter(L"A K9") && k9WheelFooter(L"B to cancel"));
    pad(LB|LS|PA); require(actionWheel::k9() && k9WheelFooter(L"A Scene") && k9WheelShown.flags==FlorinidaRadialController);
    pad(LB|LS|PA); require(actionWheel::k9());
    pad(LB|LS); pad(LB);
    require(!actionWheel::active() && k9WheelOrders==4 && k9WheelOrder==A::K9Recall);
    pad(0);
    pad(LB|LS); pad(LB|LS|PA); pad(LB|LS); pad(LB|LS|PA); pad(LB|LS); pad(LB|LS|PA); require(actionWheel::active() && !actionWheel::k9());
    pad(LB|LS|PB); require(!actionWheel::active() && k9WheelOrders==4); pad(0);
    // An opener containing A: Y switches instead, and the opening A press never switches.
    chords[Radial]=LB|PA;
    pad(LB); pad(LB|PA); require(actionWheel::controller() && !actionWheel::k9() && k9WheelFooter(L"Y K9"));
    pad(LB|PA|PY); require(actionWheel::k9());
    pad(LB|PA); pad(0); require(!actionWheel::active() && k9WheelOrders==5 && k9WheelOrder==A::K9Recall);
    require(k9WheelSends==1);

    wheelAbort(); scriptedPad={}; page->buttons=0; hud=nullptr; closeRadio(); releaseHold();
    keys=savedKeys; chords=savedChords; padSample=savedSample; state=savedState; phoneRequested=false; keyEvents.clear();
    actionWheel::draw=savedDraw; actionWheel::snapshot=savedSnapshot; actionWheel::dispatch=savedDispatch;
    actionWheel::directionBegin=savedBegin; actionWheel::directionEnd=savedEnd; actionWheel::directionPoll=savedPoll;
    actionWheel::k9Snapshot=savedK9; actionWheel::k9Dispatch=savedSendK9; actionWheel::switchHint=savedHint;
    puts("K9 wheel passed: slots, no lethal, K/J and A/Y switch, footer, pinned aim, stale, targetless, cancel, contexts.");
}
