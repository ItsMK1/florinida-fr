// Included by tests/confirm.cpp after radio.cpp and the require macro. Every seam is mocked:
// no renderer, backend, hook or direction helper runs here.
static patrol::WheelContext wheelTestLive;
static patrol::WheelContext wheelTestSnapshot() { return wheelTestLive; }
static int wheelTestSends=0;
static patrol::Action wheelTestAction=patrol::Action::Release;
static patrol::WheelContext wheelTestSent;
static bool wheelTestDispatch(patrol::Action a,const patrol::WheelContext& c) { ++wheelTestSends; wheelTestAction=a; wheelTestSent=c; return true; }
static int wheelTestDirection=-1, wheelTestBegins=0, wheelTestEnds=0;
static bool wheelTestPad=false;
static void wheelTestBegin(HWND,bool pad) { ++wheelTestBegins; wheelTestPad=pad; }
static void wheelTestEnd() { ++wheelTestEnds; }
static int wheelTestPoll(const XINPUT_GAMEPAD&) { return wheelTestDirection; }
static int wheelTestDraws=0, wheelTestDrawResult=1;
static FlorinidaRadialPayload wheelTestShown{};
static int wheelTestDraw(const FlorinidaRadialPayload* p) { ++wheelTestDraws; wheelTestShown=*p; return wheelTestDrawResult; }

// Sectors in the backend's own order, so the fixed directions are proven to map by action.
static patrol::WheelContext wheelTestContext(patrol::WheelMode mode,std::initializer_list<patrol::Action> actions,unsigned enabled) {
    patrol::WheelContext c{};
    c.mode=mode; c.generation=7; c.enabled=enabled;
    for(auto a:actions) c.sectors[c.count++]=a;
    return c;
}
static bool wheelTestSlot(unsigned i,const wchar_t* label,uint32_t icon,bool enabled) {
    const auto& s=wheelTestShown.slots[i];
    return wcscmp(s.label,label)==0 && s.icon==icon && ((s.flags&FlorinidaRadialEnabled)!=0)==enabled;
}
// Opens on the mocked live context, sets a direction and paints once.
static bool wheelTestOpen(const patrol::WheelContext& c,int direction,bool pad=false) {
    wheelTestLive=c; wheelTestDirection=direction;
    if(!actionWheel::begin(nullptr,pad)) return false;
    actionWheel::update(XINPUT_GAMEPAD{});
    return actionWheel::paint();
}

static void exerciseRadioRadial() {
    using A=patrol::Action; using M=patrol::WheelMode;
    const auto savedDraw=actionWheel::draw; const auto savedSnapshot=actionWheel::snapshot;
    const auto savedDispatch=actionWheel::dispatch; const auto savedBegin=actionWheel::directionBegin;
    const auto savedEnd=actionWheel::directionEnd; const auto savedPoll=actionWheel::directionPoll;
    const auto savedK9=actionWheel::k9Snapshot; const auto savedHint=actionWheel::switchHint;
    actionWheel::k9Snapshot=[]{return patrol::K9Status{};}; actionWheel::switchHint=nullptr; // context pages only
    actionWheel::draw=wheelTestDraw; actionWheel::snapshot=wheelTestSnapshot; actionWheel::dispatch=wheelTestDispatch;
    actionWheel::directionBegin=wheelTestBegin; actionWheel::directionEnd=wheelTestEnd; actionWheel::directionPoll=wheelTestPoll;

    auto stopCase=wheelTestContext(M::TrafficStop,{A::AskID,A::DriverOut,A::SearchVehicle,A::Tow,A::EndTrafficStop,A::RequestGround,A::RadioPlate},0x7Fu);
    stopCase.tow={90,1}; // without a marked vehicle this direction offers Talk
    auto footCase=wheelTestContext(M::OnFoot,{A::AskID,A::Freeze,A::Cuff,A::Search,A::Drag,A::Seat,A::RequestGround,A::RequestEMS},0xFBu); // Cuff off
    const auto drivingCase=wheelTestContext(M::Driving,{A::TrafficStop,A::RadioPlate,A::RequestGround,A::RequestAir,A::ToggleRadar,A::LockRadar},0x1Fu); // no reading to lock yet
    const auto pursuitCase=wheelTestContext(M::Pursuit,{A::Roadblock,A::RequestGround,A::RequestAir},0x6u); // no roadblock target

    // Traffic stop: exact eight slots, neutral hub, keyboard footer.
    require(wheelTestOpen(stopCase,-1) && actionWheel::active() && !actionWheel::controller() && wheelTestBegins==1 && !wheelTestPad);
    require(wheelTestShown.version==FlorinidaRadialVersion && wheelTestShown.size==sizeof(FlorinidaRadialPayload));
    require(wheelTestShown.selected==-1 && wheelTestShown.flags==0u && wcscmp(wheelTestShown.context,L"Traffic stop")==0);
    require(wcscmp(wheelTestShown.title,L"Choose an action")==0 && wcscmp(wheelTestShown.target,L"Stopped vehicle")==0);
    require(wheelTestSlot(0,L"Request ID",FlorinidaIconIdCard,true) && wheelTestSlot(1,L"Driver Out",FlorinidaIconPersonOut,true));
    require(wheelTestSlot(2,L"Search Vehicle",FlorinidaIconSearchVehicle,true) && wheelTestSlot(3,L"Tow Truck",FlorinidaIconTowHook,true));
    require(wheelTestSlot(4,L"End Stop",FlorinidaIconEndStop,true) && wheelTestSlot(5,L"Open MDT",FlorinidaIconTablet,true));
    require(wheelTestSlot(6,L"Backup",FlorinidaIconPatrolCar,true) && wheelTestSlot(7,L"Run Plate",FlorinidaIconPlate,true));
    // Neutral release: closes, sends nothing.
    require(!actionWheel::release() && !actionWheel::active() && wheelTestSends==0 && wheelTestEnds==1);

    // Single dispatch of the painted direction with the pinned snapshot; title left to the renderer.
    require(wheelTestOpen(stopCase,1) && wheelTestShown.selected==1 && wheelTestShown.title[0]==0 && wcscmp(wheelTestShown.target,L"Driver")==0);
    wheelTestLive.generation=99; // the backend's own recheck sees this; the wheel never retargets
    require(!actionWheel::release() && wheelTestSends==1 && wheelTestAction==A::DriverOut && wheelTestSent.generation==7);
    require(!actionWheel::release() && wheelTestSends==1 && !actionWheel::active());

    // The pinned snapshot does not change under the cursor, and release uses the painted highlight.
    require(wheelTestOpen(stopCase,2));
    wheelTestLive=wheelTestContext(M::TrafficStop,{A::AskID},0u);
    wheelTestDirection=4; actionWheel::update(XINPUT_GAMEPAD{}); // moved after the last paint
    require(actionWheel::paint() && wheelTestShown.selected==4 && wheelTestSlot(4,L"End Stop",FlorinidaIconEndStop,true));
    wheelTestDirection=7; actionWheel::update(XINPUT_GAMEPAD{}); // never painted
    require(!actionWheel::release() && wheelTestSends==2 && wheelTestAction==A::EndTrafficStop);

    // Disabled slot: muted, hub says so, release is inert.
    auto noTow=stopCase; noTow.enabled&=~(1u<<3);
    require(wheelTestOpen(noTow,3) && wheelTestSlot(3,L"Tow Truck",FlorinidaIconTowHook,false));
    require(wcscmp(wheelTestShown.target,L"Not available now")==0 && !actionWheel::release() && wheelTestSends==2);

    // Release before any paint sends nothing.
    wheelTestLive=stopCase; wheelTestDirection=1;
    require(actionWheel::begin(nullptr,false));
    actionWheel::update(XINPUT_GAMEPAD{});
    require(!actionWheel::release() && wheelTestSends==2);

    // MDT: true only while the live mode and shift still match; never dispatched.
    require(wheelTestOpen(stopCase,5) && actionWheel::release() && wheelTestSends==2);
    require(wheelTestOpen(stopCase,5));
    wheelTestLive.mode=M::OnFoot;
    require(!actionWheel::release() && wheelTestSends==2);
    require(wheelTestOpen(stopCase,5));
    wheelTestLive.generation=8;
    require(!actionWheel::release() && wheelTestSends==2);

    // On foot: Freeze until the backend enables Cuff; Cuff is never shown on an unfrozen person.
    footCase.person.mask=patrol::FreezePrompt|patrol::CuffPrompt|patrol::EscortPrompt; // no FrozenPrompt: backend left Cuff off
    require(wheelTestOpen(footCase,-1) && wcscmp(wheelTestShown.context,L"On foot")==0);
    require(wheelTestSlot(0,L"Request ID",FlorinidaIconIdCard,true) && wheelTestSlot(1,L"Freeze",FlorinidaIconFreeze,true));
    require(wheelTestSlot(2,L"Search",FlorinidaIconSearchPerson,true) && wheelTestSlot(3,L"Escort",FlorinidaIconEscort,true));
    require(wheelTestSlot(4,L"Seat",FlorinidaIconSeat,true) && wheelTestSlot(5,L"Open MDT",FlorinidaIconTablet,true));
    require(wheelTestSlot(6,L"Backup",FlorinidaIconPatrolCar,true) && wheelTestSlot(7,L"EMS",FlorinidaIconMedical,true));
    actionWheel::cancel();
    require(!actionWheel::active() && !actionWheel::release() && wheelTestSends==2);
    footCase.enabled=0xFFu; footCase.person.mask|=patrol::FrozenPrompt|patrol::StopEscortPrompt;
    require(wheelTestOpen(footCase,1) && wheelTestSlot(1,L"Cuff",FlorinidaIconCuffs,true) && wheelTestSlot(3,L"Stop Escort",FlorinidaIconEscort,true));
    require(!actionWheel::release() && wheelTestSends==3 && wheelTestAction==A::Cuff);
    // The job at hand takes the MDC's place on foot, and only while there is one.
    const std::tuple<A,const wchar_t*,FlorinidaRadialIcon> jobs[]{{A::ServeTicket,L"Serve",FlorinidaIconTicket},{A::Photograph,L"Photo",FlorinidaIconCamera},
        {A::CollectEvidence,L"Collect",FlorinidaIconEvidence},{A::TakeBags,L"Bags",FlorinidaIconEvidence}};
    for(const auto& [job,label,icon]:jobs) {
        auto jobCase=wheelTestContext(M::OnFoot,{job},1u);jobCase.mdc=false;jobCase.job=job;
        require(wheelTestOpen(jobCase,5) && wheelTestSlot(5,label,icon,true));
        jobCase.mdc=true;require(wheelTestOpen(jobCase,5) && wheelTestSlot(5,L"Open MDT",FlorinidaIconTablet,true));
    }
    for(const bool out:{false,true}){
        auto partnerCase=wheelTestContext(M::OnFoot,{A::Partner},1u);partnerCase.mdc=false;partnerCase.job=A::Partner;partnerCase.partner=out;
        require(wheelTestOpen(partnerCase,5) && wheelTestSlot(5,out?L"Dismiss Partner":L"Call Partner",out?FlorinidaIconPersonOut:FlorinidaIconEscort,true));
    }
    footCase.enabled=0x40u; // only Backup: Freeze muted, EMS muted
    require(wheelTestOpen(footCase,7) && wheelTestSlot(1,L"Freeze",FlorinidaIconFreeze,false) && wheelTestSlot(7,L"EMS",FlorinidaIconMedical,false));
    require(!actionWheel::release() && wheelTestSends==3);

    // Driving: real commands only, MDT 5 and Backup 6 kept, other directions empty and neutral.
    require(wheelTestOpen(drivingCase,-1, true) && actionWheel::controller() && wheelTestPad);
    require(wheelTestShown.flags==FlorinidaRadialController && wcscmp(wheelTestShown.context,L"Patrol")==0);
    require(wheelTestSlot(0,L"Pull Over",FlorinidaIconPullOver,true) && wheelTestSlot(2,L"Air Support",FlorinidaIconHelicopter,true));
    require(wheelTestSlot(5,L"Open MDT",FlorinidaIconTablet,true) && wheelTestSlot(6,L"Backup",FlorinidaIconPatrolCar,true));
    require(wheelTestSlot(7,L"Run Plate",FlorinidaIconPlate,true));
    require(wheelTestSlot(1,L"Radar",FlorinidaIconRadar,true) && wheelTestSlot(4,L"Lock Speed",FlorinidaIconLock,false));
    require(wheelTestSlot(3,L"",FlorinidaIconNone,false));
    wheelTestDirection=3; actionWheel::update(XINPUT_GAMEPAD{});
    require(actionWheel::paint() && wheelTestShown.selected==-1 && !actionWheel::release() && wheelTestSends==3);
    require(wheelTestOpen(drivingCase,2,true) && !actionWheel::release() && wheelTestSends==4 && wheelTestAction==A::RequestAir);

    // Pursuit: Roadblock muted without a target, Air and Backup live.
    require(wheelTestOpen(pursuitCase,0) && wcscmp(wheelTestShown.context,L"Pursuit")==0);
    require(wheelTestSlot(0,L"Roadblock",FlorinidaIconRoadblock,false) && wheelTestSlot(2,L"Air Support",FlorinidaIconHelicopter,true));
    require(wheelTestSlot(5,L"Open MDT",FlorinidaIconTablet,true) && wheelTestSlot(6,L"Backup",FlorinidaIconPatrolCar,true));
    for(unsigned i:{1u,3u,4u,7u}) require(wheelTestSlot(i,L"",FlorinidaIconNone,false));
    require(!actionWheel::release() && wheelTestSends==4);
    require(wheelTestOpen(pursuitCase,6) && !actionWheel::release() && wheelTestSends==5 && wheelTestAction==A::RequestGround);

    // Intake must open the charge form for the original prisoner, never dispatch Book directly.
    auto jailCase=wheelTestContext(M::Custody,{A::Book,A::RequestGround},3u);
    const Ped arrested{77,1},otherPrisoner{78,1};
    jailCase.person={patrol::BookPrompt,arrested,{}};
    Ped bookingPick{};
    require(wheelTestOpen(jailCase,0,true) && wheelTestSlot(0,L"Book at Jail",FlorinidaIconCuffs,true));
    require(!actionWheel::release(&bookingPick) && bookingPick==arrested && wheelTestSends==5);
    require(!actionWheel::release(&bookingPick) && !bookingPick.valid());
    require(wheelTestOpen(jailCase,0));wheelTestLive.person.ped=otherPrisoner;
    require(!actionWheel::release(&bookingPick) && !bookingPick.valid());
    require(wheelTestOpen(jailCase,0));wheelTestLive=drivingCase;
    require(!actionWheel::release(&bookingPick) && !bookingPick.valid() && wheelTestSends==5);
    // The reason is set only for a refused pick, and never left over from an earlier release.
    const wchar_t* refusedWhy=nullptr;
    require(wheelTestOpen(jailCase,0));wheelTestLive.person.ped=otherPrisoner;
    require(!actionWheel::release(&bookingPick,&refusedWhy) && !bookingPick.valid() && refusedWhy);
    require(wheelTestOpen(jailCase,0) && !actionWheel::release(&bookingPick,&refusedWhy) && bookingPick==arrested && !refusedWhy);
    // Open MDT has no target: a prisoner prompt that came or went with the camera does not refuse it.
    require(wheelTestOpen(jailCase,5));wheelTestLive=drivingCase;require(actionWheel::release());
    require(wheelTestOpen(drivingCase,5));wheelTestLive=jailCase;require(actionWheel::release());
    require(wheelTestOpen(jailCase,5));wheelTestLive=drivingCase;wheelTestLive.generation=8;require(!actionWheel::release());
    require(wheelTestOpen(jailCase,5));wheelTestLive.mode=M::None;require(!actionWheel::release() && wheelTestSends==5);

    // Nothing opens without a context, a shift or a renderer; a refusing renderer closes the wheel.
    const int begins=wheelTestBegins;
    wheelTestLive=patrol::WheelContext{};
    require(!actionWheel::begin(nullptr,false) && !actionWheel::active());
    wheelTestLive=stopCase; wheelTestLive.generation=0;
    require(!actionWheel::begin(nullptr,false) && !actionWheel::active() && wheelTestBegins==begins);
    actionWheel::draw=nullptr;
    require(!wheelTestOpen(stopCase,1) && !actionWheel::active() && wheelTestBegins==begins);
    actionWheel::draw=wheelTestDraw; wheelTestDrawResult=0;
    require(!wheelTestOpen(stopCase,1) && !actionWheel::active() && !actionWheel::paint() && !actionWheel::release() && wheelTestSends==5);
    wheelTestDrawResult=1;
    // Long translations are shortened to the payload, never written past it.
    language::load("Scene\tEINSATZORT\nRelease to select\tLoslassen, um zu w\xc3\xa4hlen\nto cancel\tzum Abbrechen\n");language::selected=1;
    actionWheel::switchHint=L"K";
    require(wheelTestOpen(stopCase,1) && actionWheel::nextPage() && actionWheel::paint());
    require(std::wstring_view(wheelTestShown.footer).find(L"EINSATZORT")!=std::wstring_view::npos && wheelTestShown.footer[46]==L'\u2026');
    language::load("Scene\tEINSATZORT\nRelease to select\tWahl\nto cancel\tEnde\n");
    require(actionWheel::paint() && wcscmp(wheelTestShown.footer,L"Wahl   K EINSATZORT   Esc Ende")==0); // translated whole, then cut
    actionWheel::cancel();language::select(0,nullptr);
    require(wheelTestOpen(stopCase,1) && actionWheel::nextPage() && actionWheel::paint() && wcscmp(wheelTestShown.footer,L"Release to select   K Scene   Esc to cancel")==0);
    actionWheel::cancel();

    actionWheel::draw=savedDraw; actionWheel::snapshot=savedSnapshot; actionWheel::dispatch=savedDispatch;
    actionWheel::directionBegin=savedBegin; actionWheel::directionEnd=savedEnd; actionWheel::directionPoll=savedPoll;
    actionWheel::k9Snapshot=savedK9; actionWheel::switchHint=savedHint;
}
