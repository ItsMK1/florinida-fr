// 0.8.0 action wheel through the real radio input: capture() for the keyboard, tick() for the scripted pad.
// Wheel seams are mocked (no renderer, backend or direction hook); everything else is the shipping path.
static patrol::WheelContext radialInputLive;
static int radialInputSends=0,radialInputBegins=0,radialInputDirection=-1,radialInputDraws=0;
static patrol::Action radialInputSent=patrol::Action::Release;
static patrol::WheelContext radialInputSnapshot(){return radialInputLive;}
static bool radialInputDispatch(patrol::Action a,const patrol::WheelContext&){++radialInputSends;radialInputSent=a;return true;}
static void radialInputBegin(HWND,bool){++radialInputBegins;}
static void radialInputEnd(){}
static int radialInputPoll(const XINPUT_GAMEPAD&){return radialInputDirection;}
static int radialInputDraw(const FlorinidaRadialPayload*){++radialInputDraws;return 1;}
// One script frame of the shipping adapter on the scripted pad, radio menu closed. True: pad navigation was
// blocked, so the game never saw the buttons held in that frame.
static unsigned radialInputBlocks=0;
static bool radialInputFrame(){
    static menuInput::Page closedPage{};
    menuInput::Adapter bridge{};
    bridge.read=[](XINPUT_GAMEPAD* output)->BOOL{*output=scriptedPad.pad;return scriptedPad.connected?TRUE:FALSE;};
    bridge.block=[](uint32_t mask){require(mask==2);++radialInputBlocks;};
    const unsigned before=radialInputBlocks;
    bridge.poll(closedPage,GetTickCount64());
    return radialInputBlocks!=before;
}
static void exerciseRadialInput(){
    using A=patrol::Action;
    const auto savedKeys=keys;const auto savedChords=chords;const auto savedSample=padSample;const auto savedState=state;
    const auto savedDraw=actionWheel::draw;const auto savedSnapshot=actionWheel::snapshot;const auto savedDispatch=actionWheel::dispatch;
    const auto savedBegin=actionWheel::directionBegin;const auto savedEnd=actionWheel::directionEnd;const auto savedPoll=actionWheel::directionPoll;
    const auto savedK9=actionWheel::k9Snapshot;actionWheel::k9Snapshot=[]{return patrol::K9Status{};};
    actionWheel::draw=radialInputDraw;actionWheel::snapshot=radialInputSnapshot;actionWheel::dispatch=radialInputDispatch;
    actionWheel::directionBegin=radialInputBegin;actionWheel::directionEnd=radialInputEnd;actionWheel::directionPoll=radialInputPoll;
    radialInputLive={};radialInputLive.mode=patrol::WheelMode::TrafficStop;radialInputLive.generation=7;
    for(A a:{A::AskID,A::DriverOut,A::SearchVehicle,A::Tow,A::EndTrafficStop,A::RequestGround,A::RadioPlate})
        radialInputLive.sectors[radialInputLive.count++]=a;
    radialInputLive.enabled=0x7Fu;
    constexpr UINT LB=XINPUT_GAMEPAD_LEFT_SHOULDER,LS=XINPUT_GAMEPAD_LEFT_THUMB,B=XINPUT_GAMEPAD_B;
    hud=&captureHud;padSample=readScriptedPad;scriptedPad={};
    keys[Radial]=radialDefault;chords[Radial]=LB|LS;keys[Phone]=VK_UP;chords[Phone]=XINPUT_GAMEPAD_DPAD_UP;
    state=State::Available;opened=false;ownsHold=false;phoneRequested=false;page->open=0;page->buttons=0;
    keyEvents.clear();patrol::focusForTest={};tick();
    LONG upBit=0;
    for(unsigned i=0;i<menuInput::count;++i) if(menuInput::buttons[i]==XINPUT_GAMEPAD_DPAD_UP) upBit=1L<<i;
    const auto key=[](bool down){return capture(radialDefault,down);};
    const auto holding=[]{return menuInput::wheelHeld(GetTickCount64());};
    const auto wheelShown=[]{return actionWheel::active();};

    // Offer responses share keys with the wheel and tackle. The whole press belongs to dispatch.
    const auto oldNotice=notice; const auto oldExpiry=noticeUntil;
    state=State::Offer;notice=L"Dispatch | Y Accept / N Decline | Test";noticeUntil=GetTickCount64()+9000;
    require(capture('N',true) && capture('N',true) && keyEvents.empty());
    tick(); require(state==State::Available && !wheelShown() && capture('N',false));
    state=State::Offer;notice=L"Dispatch | Y Accept / N Decline | Test";noticeUntil=GetTickCount64()+9000;
    require(key(true) && key(false));tick();require(state==State::EnRoute && !wheelShown());
    {
        const UINT savedTackle=keys[QuickTackle];const bool savedOnFoot=patrol::simulatedOnFoot;const auto savedRow=rowBindings['N'];
        keys[QuickTackle]='N';patrol::simulatedOnFoot=true;rowBindings['N'].reset();
        const auto showOffer=[]{
            state=State::Offer;gpsStatus=gps::Result::Idle;keyEvents.clear();
            notice=L"Dispatch | Y Accept / N Decline | Test";noticeUntil=GetTickCount64()+9000;
        };
        // Sprinting (Shift held) still answers: never a tackle or a wheel behind the banner.
        showOffer();heldPhysical=VK_SHIFT;
        require(capture('N',true) && capture('N',false) && keyEvents.empty());
        heldPhysical=0;tick();require(state==State::Available);
        showOffer();heldPhysical=VK_SHIFT;
        require(key(true) && key(false));
        heldPhysical=0;tick();require(state==State::EnRoute && !wheelShown());
        // A phone latch does not hide the banner, so it does not disable the answer either.
        showOffer();phoneRequested=true;
        require(capture('N',true) && capture('N',false) && keyEvents.empty());
        tick();require(state==State::Available);phoneRequested=false;
        // Focus lost while N is held: the answer is dropped, and the same press never becomes a tackle.
        showOffer();require(capture('N',true));
        testMinimized=true;tick();testMinimized=false;
        require(capture('N',true) && capture('N',false) && keyEvents.empty() && !captured['N']);
        tick();require(state==State::Offer);
        // A radio row bound to N yields to the visible banner, and only then.
        const auto hook=[](UINT vk,bool down){
            KBDLLHOOKSTRUCT k{};k.vkCode=vk;
            return keyInput(HC_ACTION,down?WM_KEYDOWN:WM_KEYUP,reinterpret_cast<LPARAM>(&k))==1;
        };
        rowBindings['N']=RowBinding{Page::Radio,L"Test"};
        showOffer();require(hook('N',true) && !pendingShortcut && hook('N',false));
        tick();require(state==State::Available);
        require(hook('N',true) && pendingShortcut);pendingShortcut.reset();
        // That press is still held when the next banner appears: its repeat is not an answer.
        showOffer();require(hook('N',true) && !dispatchReply && hook('N',false) && !pendingShortcut);
        tick();require(state==State::Offer);
        keys[QuickTackle]=savedTackle;patrol::simulatedOnFoot=savedOnFoot;rowBindings['N']=savedRow;keyEvents.clear();
    }
    state=State::Available;gpsStatus=gps::Result::Idle;notice=oldNotice;noticeUntil=oldExpiry;
    // Keyboard. A tap between two ticks shows and sends nothing.
    require(key(true) && key(false));tick();
    require(!wheelShown() && radialInputBegins==0 && !radialInputSends && !holding());
    // Hold: shown while held, repeats ignored, a neutral release sends nothing.
    radialInputDirection=-1;
    require(key(true));tick();
    require(wheelShown() && !actionWheel::controller() && radialInputBegins==1 && holding() && radialInputDraws>0);
    require(key(true));tick();require(radialInputBegins==1 && wheelShown());
    require(key(false));tick();require(!wheelShown() && !radialInputSends && !holding());
    // Aim and release: exactly one send of the highlighted action.
    radialInputDirection=1;
    require(key(true));tick();require(key(false));tick();
    require(!wheelShown() && radialInputSends==1 && radialInputSent==A::DriverOut);
    tick();require(radialInputSends==1);
    // Esc cancels; neither Esc edge nor the Y release reaches the game or acts.
    require(key(true));tick();require(capture(VK_ESCAPE,true));tick();
    require(!wheelShown() && !holding() && radialInputSends==1);
    require(capture(VK_ESCAPE,false) && key(false));tick();require(radialInputSends==1 && !wheelShown());
    // While open: arrows stay observable and Up never latches the phone; quick actions, Talk and
    // the pad D-pad do nothing.
    radialInputDirection=-1;
    require(key(true));tick();
    require(!capture(VK_UP,true) && !phoneRequested && keyEvents.empty());
    heldPhysical=VK_UP;tick();heldPhysical=0;require(!phoneRequested && wheelShown());
    require(!capture(VK_UP,false));
    require(!capture(VK_NUMPAD2,true) && !capture(VK_NUMPAD2,false) && keyEvents.empty());
    patrol::focusForTest={A::AskID,{14,1},{},L"Request ID",1};
    require(!capture('H',true) && !capture('H',false) && !pendingTalk.ped.valid());
    patrol::focusForTest={};
    page->buttons=upBit;tick();page->buttons=0;tick();require(!phoneRequested && wheelShown());
    require(key(false));tick();require(!wheelShown() && radialInputSends==1);
    // MDT slot: the existing MDT path, nothing dispatched.
    radialInputDirection=5;
    require(key(true));tick();require(key(false));tick();
    require(opened && menu==Page::MDT && radialInputSends==1);
    closeRadio();releaseHold();
    // Blocked mid-wheel (menu opened, duty ended): closes without acting; reopening needs a fresh press.
    radialInputDirection=1;
    require(key(true));tick();toggle(Page::Radio);tick();require(!wheelShown() && !holding() && opened);
    closeRadio();releaseHold();
    require(key(true));tick();require(!wheelShown()); // still the same held key
    require(key(false));tick();require(!wheelShown() && radialInputSends==1);
    require(key(true));tick();state=State::Off;tick();require(!wheelShown() && !holding());
    require(key(false));tick();state=State::Available;require(radialInputSends==1);
    // Not taken off duty, under another trainer menu, with the radio open or with an older renderer.
    state=State::Off;require(!key(true) && !key(false));tick();require(!wheelShown());state=State::Available;
    page->open=1;require(!key(true) && !key(false));tick();require(!wheelShown());page->open=0;
    opened=true;ownsHold=true;key(true);key(false);tick();require(!wheelShown());closeRadio();releaseHold();
    actionWheel::draw=nullptr;require(!key(true) && !key(false));tick();require(!wheelShown());actionWheel::draw=radialInputDraw;
    // A deliberate wheel press ends a stale phone latch, like Tackle.
    radialInputDirection=-1;phoneRequested=true;
    require(key(true));tick();require(wheelShown() && !phoneRequested);require(key(false));tick();

    // Controller on the connected sample. A chord already held when the pad appears is not fresh.
    const auto pad=[](UINT buttons){scriptedPad.connected=true;scriptedPad.pad.wButtons=WORD(buttons);tick();};
    pad(LB|LS);require(!wheelShown());pad(0);
    radialInputDirection=2;
    pad(LB);pad(LB|LS);require(wheelShown() && actionWheel::controller() && holding());
    pad(LB|LS);require(wheelShown());pad(LB); // releasing the chord confirms
    require(!wheelShown() && !holding() && radialInputSends==2 && radialInputSent==A::SearchVehicle);
    // B cancels; the chord still held does not reopen.
    radialInputDirection=1;
    pad(LB|LS);require(wheelShown());pad(LB|LS|B);require(!wheelShown() && radialInputSends==2);
    pad(LB|LS);require(!wheelShown());pad(0);
    {
        // With Phone back unbound a radio row may use LB + B. The B that cancels the wheel is not that shortcut.
        const auto savedPads=padRows;const UINT savedBack=std::exchange(chords[PhoneBack],0u);
        padRows.clear();padRows.push_back({LB|B,RowBinding{Page::Requests,L"Fire department"},L"0x2100"});
        pad(LB|LS);require(wheelShown());
        pad(LB|LS|B);require(!wheelShown() && !pendingShortcut);
        pad(LB|LS|B);require(!opened && !pendingShortcut);pad(0);
        padRows=savedPads;chords[PhoneBack]=savedBack;
    }
    {
        // R9: a B, A or D-pad press still down when the wheel closes stays blocked until it is let go.
        const int sendsBefore=radialInputSends;int fired=sendsBefore;
        constexpr UINT padA=XINPUT_GAMEPAD_A,dpadUp=XINPUT_GAMEPAD_DPAD_UP,dpadLeft=XINPUT_GAMEPAD_DPAD_LEFT;
        // B cancel, with and without the chord still held. The next B press is the game's.
        pad(LB|LS);require(wheelShown() && radialInputFrame());
        pad(LB|LS|B);require(!wheelShown() && radialInputFrame());
        pad(B);require(!wheelShown() && radialInputFrame());
        pad(0);require(!holding() && !radialInputFrame());
        pad(B);require(!radialInputFrame());pad(0);
        pad(LB|LS);pad(LB|LS|B);pad(LB|LS);require(!wheelShown() && !radialInputFrame());pad(0);
        require(radialInputSends==fired);
        // Chord released with a D-pad or A press still down: one send, no repeat while it drains.
        for(const UINT kept:{dpadUp,dpadLeft,padA}){
            pad(LB|LS);require(wheelShown());
            pad(kept);++fired;require(!wheelShown() && radialInputSends==fired && radialInputFrame());
            pad(kept);require(!wheelShown() && radialInputSends==fired && radialInputFrame());
            pad(0);require(!holding() && !radialInputFrame() && radialInputSends==fired);
        }
        // Only the press the wheel saw is drained; a different one after it is the game's.
        pad(LB|LS);pad(dpadUp);++fired;require(radialInputFrame());
        pad(padA);require(!radialInputFrame());pad(0);
        // Nothing held, or only the rest of the chord: free on the closing tick.
        pad(LB|LS);pad(0);++fired;require(!holding() && !radialInputFrame());
        pad(LB|LS);pad(LS);++fired;require(!holding() && !radialInputFrame());pad(0);
        // Disconnect and focus loss end the drain at once; the button still held does not restart it.
        pad(LB|LS);pad(LB|LS|B);require(radialInputFrame());
        scriptedPad.connected=false;tick();require(!holding() && !radialInputFrame());
        pad(B);require(!radialInputFrame());pad(0);
        pad(LB|LS);pad(LB|LS|B);require(radialInputFrame());
        testMinimized=true;tick();testMinimized=false;require(!holding() && !radialInputFrame());
        pad(B);require(!radialInputFrame());pad(0);
        // A keyboard wheel over a draining B keeps the drain; on its own it never starts one.
        pad(LB|LS);pad(LB|LS|B);require(key(true));tick();
        require(wheelShown() && !actionWheel::controller() && radialInputFrame());
        require(key(false));tick();++fired;require(!wheelShown() && radialInputSends==fired && radialInputFrame());
        pad(0);require(!holding() && !radialInputFrame());
        pad(dpadUp);require(key(true));tick();require(wheelShown());
        require(key(false));tick();++fired;require(!wheelShown() && !holding() && !radialInputFrame());
        pad(0);require(radialInputSends==fired);
        radialInputSends=sendsBefore;
        scriptedPad={};radialInputFrame(); // leaves the shared sample disconnected
    }
    // Disconnect or stale sample: closes without acting; a reconnect with the chord held stays closed.
    pad(LB|LS);require(wheelShown());scriptedPad.connected=false;tick();
    require(!wheelShown() && !holding() && radialInputSends==2);
    pad(LB|LS);require(!wheelShown());pad(0);
    pad(LB|LS);require(wheelShown());pad(0);require(radialInputSends==3 && radialInputSent==A::DriverOut);
    // Duty ends mid-wheel: nothing sent. Published D-pad Up while open never latches the phone.
    pad(LB|LS);state=State::Off;tick();require(!wheelShown());pad(0);state=State::Available;
    radialInputDirection=-1;
    pad(LB|LS);page->buttons=upBit;tick();require(wheelShown() && !phoneRequested);
    pad(0);require(!wheelShown() && !phoneRequested);page->buttons=0;tick();require(!phoneRequested && radialInputSends==3);

    // The situation changes between highlight and release: nothing opens or is sent, controls are free and
    // the player sees why. Same path for the key and the chord.
    {
        const auto stopLive=radialInputLive;const auto priorNotice=notice;const auto priorUntil=noticeUntil;
        patrol::WheelContext jail{};jail.mode=patrol::WheelMode::Custody;jail.generation=7;
        jail.sectors[jail.count++]=A::Book;jail.sectors[jail.count++]=A::RequestGround;jail.enabled=3u;
        jail.person={patrol::BookPrompt,Ped{77,1},{}};
        const auto releaseOn=[&](const patrol::WheelContext& atRelease,bool chord){
            notice.clear();noticeUntil=0;radialInputLive=jail;
            if(chord)pad(LB|LS);else {require(key(true));tick();}
            require(wheelShown() && holding());
            radialInputLive=atRelease;
            if(chord)pad(0);else {require(key(false));tick();}
            require(!wheelShown() && !holding() && !opened && !ownsHold && radialInputSends==3);
        };
        const auto told=[](const wchar_t* text){return GetTickCount64()<noticeUntil && notice==text;};
        auto otherPrisoner=jail;otherPrisoner.person.ped=Ped{78,1};
        auto working=jail;working.enabled=2u; // same prisoner, a patrol action is running
        auto nowhere=jail;nowhere.mode=patrol::WheelMode::None;nowhere.count=nowhere.enabled=0;
        for(const bool chord:{false,true}){
            radialInputDirection=0;
            releaseOn(otherPrisoner,chord);require(told(L"Booking target changed. Select the prisoner and open the wheel again."));
            releaseOn(stopLive,chord);require(told(L"Booking target changed. Select the prisoner and open the wheel again."));
            releaseOn(working,chord);require(told(L"Finish the current patrol action first."));
            radialInputDirection=5;
            releaseOn(nowhere,chord);require(told(L"Situation changed. Open the wheel again."));
            // Nothing was chosen, so there is nothing to explain.
            radialInputDirection=-1;
            releaseOn(otherPrisoner,chord);require(notice.empty() && !noticeUntil);
        }
        radialInputLive=stopLive;notice=priorNotice;noticeUntil=priorUntil;
    }

    // Feedback while an incoming call is on screen joins the card. It never takes the offer or Y/N away.
    {
        const auto liveBefore=radialInputLive;const auto textBefore=notice;const auto untilBefore=noticeUntil;
        const UINT tackleBefore=keys[QuickTackle];const bool onFootBefore=patrol::simulatedOnFoot;const auto rowBefore=rowBindings['N'];
        keys[QuickTackle]='N';patrol::simulatedOnFoot=true;rowBindings['N'].reset();
        const auto available=[]{state=State::Available;gpsStatus=gps::Result::Idle;noticeUntil=0;keyEvents.clear();};
        const auto incoming=[]{
            state=State::Offer;gpsStatus=gps::Result::Idle;keyEvents.clear();offerSideUntil=0;
            notice=L"Dispatch | Y Accept / N Decline | Test";noticeUntil=GetTickCount64()+9000;
        };
        // N with no offer to answer is the player's own tackle key.
        const auto ordinaryN=[]{
            keyEvents.clear();
            const bool own=capture('N',true) && keyEvents.size()==1 && keyEvents.front()==QuickTackle && !dispatchReply;
            const bool paired=capture('N',false);keyEvents.clear();
            return own && paired;
        };
        const std::wstring refusal=L"Situation changed. Open the wheel again.";
        for(const bool chord:{false,true}){
            // The call comes in while the wheel is held; the release is refused.
            available();radialInputLive=liveBefore;radialInputDirection=5;
            if(chord)pad(LB|LS);else {require(key(true));tick();}
            require(wheelShown());
            incoming();
            radialInputLive.mode=patrol::WheelMode::None;radialInputLive.count=radialInputLive.enabled=0;
            if(chord)pad(0);else {require(key(false));tick();}
            require(!wheelShown() && !opened && state==State::Offer); // nothing answered by the refusal
            require(offerVisible());
            require(closedNotice()==L"Dispatch | Y Accept / N Decline | "+refusal+L" | Test");
            if(chord){
                require(key(true) && key(false));tick();
                require(state==State::EnRoute && !wheelShown());
            }else{
                require(capture('N',true) && capture('N',false) && keyEvents.empty());tick();
                require(state==State::Available);
            }
            require(closedNotice()==refusal); // the feedback outlives the answered offer
        }
        // A service reply handled on the same tick as the answer does not discard that answer.
        incoming();require(key(true));
        patrol::send(A::RequestGround);tick(); // offline backend: refused through patrol::result()
        require(state==State::EnRoute && GetTickCount64()<offerSideUntil && !wheelShown() && key(false));
        // A reply on an earlier tick leaves the offer waiting and N still declines it.
        incoming();patrol::send(A::RequestGround);tick();
        require(state==State::Offer && offerVisible() && !offerSideNotice.empty());
        require(capture('N',true) && capture('N',false) && keyEvents.empty());tick();
        require(state==State::Available);
        // Every other closed-menu message takes the same path, for example a refused radio press.
        incoming();phoneRequested=true;toggle(Page::Radio);phoneRequested=false;
        require(!opened && offerVisible());
        // The offer still ends on its own time; feedback neither extends it nor keeps N captured.
        noticeUntil=0;
        require(!offerVisible() && !closedNotice().empty() && ordinaryN() && state==State::Offer);
        // Opening the radio replaces the card and its feedback. With no offer a reply is a plain notice.
        incoming();inform(L"Test reply");toggle(Page::Radio);require(opened && closedNotice().empty());
        closeRadio();releaseHold();require(!offerVisible());
        available();inform(L"Test reply");
        require(notice==L"Test reply" && closedNotice()==L"Test reply" && !offerVisible() && ordinaryN());
        // The banner stays on screen beside a held wheel, so the keyboard still answers it: N is not the
        // siren (in a car) or a tackle (on foot), Y is not a wheel press, and the wheel stays up, sending nothing.
        radialInputLive=liveBefore;radialInputDirection=-1;
        const int sentBefore=radialInputSends;
        const auto passes=[](UINT vk){return !capture(vk,true) && !capture(vk,false) && keyEvents.empty() && !dispatchReply;};
        for(const bool onFoot:{false,true})
            for(const UINT replyVk:{UINT('N'),UINT('Y')}){
                patrol::simulatedOnFoot=onFoot;
                available();pad(LB|LS);require(wheelShown() && actionWheel::controller());
                require(passes('N')); // no offer: an open wheel still leaves N to the game
                incoming();tick();
                require(wheelShown() && closedNotice().rfind(dispatchPrompt,0)==0);
                require(capture(replyVk,true) && capture(replyVk,true) && keyEvents.empty());tick();
                require(state==(replyVk=='Y'?State::EnRoute:State::Available) && wheelShown());
                require(capture(replyVk,false) && passes('N')); // answered: N is the game's again
                pad(0);require(!wheelShown() && !opened && radialInputSends==sentBefore);
            }
        // An answer on the tick the wheel opens or closes is not lost either.
        available();incoming();require(capture('N',true) && capture('N',false));
        pad(LB|LS);require(state==State::Available && wheelShown());
        incoming();require(capture('N',true) && capture('N',false));
        pad(0);require(state==State::Available && !wheelShown() && radialInputSends==sentBefore);
        // Same banner beside a keyboard wheel. The held opener's repeat is still the wheel's, never an accept.
        available();require(key(true));tick();require(wheelShown());
        incoming();require(key(true) && !dispatchReply);tick();require(state==State::Offer && wheelShown());
        require(capture('N',true) && capture('N',false) && keyEvents.empty());tick();
        require(state==State::Available && wheelShown());
        require(key(false));tick();require(!wheelShown() && radialInputSends==sentBefore);
        available();offerSideUntil=0;
        keys[QuickTackle]=tackleBefore;patrol::simulatedOnFoot=onFootBefore;rowBindings['N']=rowBefore;
        radialInputLive=liveBefore;notice=textBefore;noticeUntil=untilBefore;
    }

    wheelAbort();scriptedPad={};page->buttons=0;hud=nullptr;closeRadio();releaseHold();
    keys=savedKeys;chords=savedChords;padSample=savedSample;state=savedState;phoneRequested=false;keyEvents.clear();
    actionWheel::draw=savedDraw;actionWheel::snapshot=savedSnapshot;actionWheel::dispatch=savedDispatch;
    actionWheel::directionBegin=savedBegin;actionWheel::directionEnd=savedEnd;actionWheel::directionPoll=savedPoll;
    actionWheel::k9Snapshot=savedK9;
    puts("Action wheel input passed: Y hold/aim/release, tap, Esc, MDT, blocked states, fresh press, pad chord/B/disconnect, no leakage.");
}
