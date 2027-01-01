// 1.1.0: crimes met on patrol start by themselves, and a scene's next step is offered on the pickup key.
static void exerciseStreetRadio(){
    const auto savedState=state;const auto savedKeys=keys;const auto savedNotice=notice;const auto savedUntil=noticeUntil;
    const auto savedDispatch=dispatch();const bool savedPickup=nearPickup,savedGas=nearGas;const auto savedGps=gpsStatus;
    const gps::Position hamlet{-2568.2f,-3616.9f,10.f};
    opened=ownsHold=phoneRequested=false;gpsStatus=gps::Result::Idle;state=State::Available;encounters=true;nextEncounter=0;
    updateEncounters(1000,true,hamlet);
    const auto due=nextEncounter;
    require(due>=241000 && due<=481000); // four to eight minutes of quiet patrol
    updateEncounters(due-1,true,hamlet);require(state==State::Available);
    updateEncounters(due,false,hamlet);require(state==State::Available);
    patrol::simulatedRide=true;updateEncounters(due,true,hamlet);require(state==State::Available);patrol::simulatedRide=false;
    // Nothing recorded near this officer: try again soon, without a call.
    updateEncounters(due,true,{90000.f,90000.f,0.f});require(state==State::Available && nextEncounter==due+20000);
    ULONGLONG when=due;
    for(int i=0;i<200 && state==State::Available;++i)updateEncounters(when=nextEncounter,true,hamlet);
    require(state==State::EnRoute && !nextEncounter && notice.find(L"Near you / ")==0 && onStreet(stop().incident));
    require(notice.find(stop().report)!=std::wstring::npos && !spawnLogged && noticeUntil>when);
    updateEncounters(when+999999,true,hamlet);require(!nextEncounter); // never on top of a call
    state=State::Available;encounters=false;updateEncounters(when,true,hamlet);require(!nextEncounter);encounters=true;
    // A new subject for every call, never an empty one.
    for(const auto& call:keyLentoCalls)if(call.incident!=Incident::Report)require(subjectOf(call).size()>4);

    state=State::Scene;keys[FleetPickup]='E';nearPickup=nearGas=false;nearStep=nullptr;
    require(!pickupAvailable());
    nearStep=L"Talk calmly";require(pickupAvailable());
    require(capture('E',true) && capture('E',false));keyEvents={};
    opened=true;require(!pickupAvailable());opened=false;nearStep=nullptr;
    clearBindingInput();
    // A call waits until the roads are measured, and only goes where the drive is short.
    {
        namespace ds=dispatchSites;
        const auto savedAt=roadsAt;const auto savedOffer=nextOffer;const auto savedMenu=menu;const auto savedHere=gps::positionForTest;
        const auto savedWaypoint=assignedWaypoint;
        gps::positionForTest=hamlet;patrol::roadsWorkForTest=true;roadsAt=roadsAsked=0;state=State::Available;
        const auto answer=[&](size_t keep){ // everything a long way round, except one point
            std::vector<float> ways(patrol::askedRoads.size(),5460.f);ways[keep]=1100.f;patrol::roadsForTest=ways;};
        offerCall(false,0);require(state==State::Available && askedCall && *askedCall==size_t(0) && positionNote==L"Looking for a call near you...");
        require(patrol::askedRoads.size()>5 && !roadsKnown());
        size_t keep=0;while(!std::any_of(std::begin(ds::stateRoads),std::end(ds::stateRoads),[&](const ds::Road& r){
            return r.busy && ds::same(r.site.point,{patrol::askedRoads[keep].x,patrol::askedRoads[keep].y}) && ds::inRange(r.site.point,{hamlet.x,hamlet.y});}))++keep;
        answer(keep);require(roadsKnown());
        offerCall(false,*std::exchange(askedCall,std::nullopt));
        require(state==State::Offer && ds::same(stop().destination,{patrol::askedRoads[keep].x,patrol::askedRoads[keep].y}));
        // An answer that stopped halfway is no answer, and neither is a planner that stays silent.
        roadsAt=0;require(!roadsKnown());answer(keep);for(auto& m:*patrol::roadsForTest)m=m>5000.f?m:1.f;
        require(roadsKnown() && ds::drive({patrol::askedRoads[keep].x,patrol::askedRoads[keep].y},{hamlet.x,hamlet.y})==ds::noRoad);
        roadsAt=0;require(!roadsKnown());roadsAsked-=4001;require(roadsKnown() && ds::drives.empty() && !roadsAsked);
        // An answer nobody collected was measured somewhere else: ask again, whatever it says.
        roadsAt=0;require(!roadsKnown());answer(keep);roadsAsked-=6001;patrol::askedRoads.clear();
        require(!roadsKnown() && !patrol::askedRoads.empty() && roadsAsked);answer(keep);require(roadsKnown());
        // While it is measured again the last answer still holds, but not one from long ago.
        roadsAt=0;require(!roadsKnown() && !ds::drives.empty());answer(keep);require(roadsKnown());
        roadsAt=0;drivesAt-=10001;require(!roadsKnown() && ds::drives.empty());answer(keep);require(roadsKnown());
        // A plain request names no call. It is remembered as just that.
        state=State::Available;roadsAt=0;offerCall(false);require(askedCall && !askedCall->has_value() && state==State::Available);answer(keep);require(roadsKnown());
        nextOffer=5;nextEncounter=5;checkIncoming(5,true);updateEncounters(5,true,hamlet);require(state==State::Available && nextEncounter==5);askedCall.reset(); // the request goes first
        // Automatic offers and street encounters wait the same way.
        state=State::Available;nextOffer=5;roadsAt=0;checkIncoming(5,true);require(state==State::Available && roadsAsked);
        answer(keep);checkIncoming(5,true);require(state==State::Offer);
        state=State::Available;nextOffer=0;nextEncounter=5;roadsAt=0;updateEncounters(5,true,hamlet);require(nextEncounter==5 && roadsAsked);
        answer(keep);updateEncounters(5,true,hamlet);require(nextEncounter==20005 && state==State::Available);
        patrol::roadsWorkForTest=false;gps::positionForTest=savedHere;roadsAt=savedAt;roadsAsked=0;ds::drives.clear();
        nextOffer=savedOffer;menu=savedMenu;assignedWaypoint=savedWaypoint;
    }
    state=savedState;keys=savedKeys;notice=savedNotice;noticeUntil=savedUntil;dispatch()=savedDispatch;
    nearPickup=savedPickup;nearGas=savedGas;gpsStatus=savedGps;nextEncounter=0;
    puts("Street encounters start on quiet patrol only; the scene step uses the pickup key.");
}
