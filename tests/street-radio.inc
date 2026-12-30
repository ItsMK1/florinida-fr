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
    state=savedState;keys=savedKeys;notice=savedNotice;noticeUntil=savedUntil;dispatch()=savedDispatch;
    nearPickup=savedPickup;nearGas=savedGas;gpsStatus=savedGps;nextEncounter=0;
    puts("Street encounters start on quiet patrol only; the scene step uses the pickup key.");
}
