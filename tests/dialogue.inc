{
    using namespace patrol;
    checkingID=true; insideStop=false; officerPosition={};
    sync(true,nullptr,{});
    const Ped passenger{22,1};
    static auto previousDialogueNative=vh::runtime.call;
    static bool dialogueFighting=false;
    static uint64_t quietPerson=0;
    static unsigned quietWrites=0;
    vh::runtime.call=[]()->uint64_t*{
        if(current==patrol::blockAmbientEvents){
            expect(args.size()==3 && args[0]!=player.a);
            if(args[2]){expect(!quietPerson);quietPerson=args[0];}
            else {expect(quietPerson==args[0]);quietPerson=0;}
            ++quietWrites;
            std::fill(std::begin(ret),std::end(ret),0);return ret;
        }
        if(current==0x9959D871B7A60E03ull && args[0]==civilian.a){
            std::fill(std::begin(ret),std::end(ret),0);
            ret[0]=dialogueFighting;return ret;
        }
        return previousDialogueNative();
    };
    auto beginTalk=[&](Ped who,bool traffic=false) {
        endConversation();
        auto epoch=conversation().epoch;
        act({Action::Talk,(uint64_t(epoch)<<32)|unsigned(traffic),shift,who},player);
        return conversation();
    };
    auto ask=[&](Topic topic) {
        const auto before=conversation();
        return Request{Action::TalkChoice,(uint64_t(before.epoch)<<32)|unsigned(topic),shift,before.subject};
    };
    auto view=beginTalk(civilian);
    expect(view.heading==L"Pedestrian" && view.subject==civilian);
    expect(quietPerson==civilian.a && quietWrites==1);
    monitorTalk(player,desired,shift,{});
    expect(quietWrites==1);
    endConversation();monitorTalk(player,desired,shift,{});
    expect(!quietPerson && quietWrites==2);
    dialogueFighting=true;
    expect(!beginTalk(civilian).subject.valid() && quietWrites==2);
    dialogueFighting=false;
    expect(beginTalk(civilian).subject==civilian && quietPerson==civilian.a);
    dialogueFighting=true;
    monitorTalk(player,desired,shift,{});
    expect(!conversation().subject.valid() && !quietPerson && quietWrites==4);
    dialogueFighting=false;
    view=beginTalk(civilian);
    auto invalid=ask(Topic::Alarm);
    act(invalid,player);expect(!takeDialogueSpeech() && conversation().epoch==view.epoch);
    auto initial=ask(Topic::Local);
    aimed=passenger;act(initial,player);
    auto line=takeDialogueSpeech();
    expect(line && conversation().subject==civilian && conversation().line==*line);
    act(initial,player);expect(!takeDialogueSpeech());
    act(ask(Topic::Local),player);expect(takeDialogueSpeech()==line); // repeat stays consistent
    auto wrong=ask(Topic::Clarify);wrong.target=passenger;act(wrong,player);expect(!takeDialogueSpeech());
    hasSight=false;act(ask(Topic::Clarify),player);expect(!conversation().subject.valid() && !takeDialogueSpeech());
    hasSight=true;view=beginTalk(civilian);
    officerPosition={30,0,0,0};monitorTalk(player,desired,shift,{});
    expect(!conversation().subject.valid() && !quietPerson);
    officerPosition={};aimed={};
    {
        // 0.6.0 welfare check: one opener, a reply from the person's actual state,
        // follow-ups that branch on it, and no service request from any answer.
        auto keys=[](){
            std::vector<uint64_t> out;for(const auto& row:conversation().options)out.push_back(row.key);return out;
        };
        auto offers=[&](Topic topic){const auto k=keys();return std::find(k.begin(),k.end(),unsigned(topic))!=k.end();};
        auto welfareLine=[&](){act(ask(Topic::Welfare),player);return takeDialogueSpeech();};
        view=beginTalk(civilian);
        expect(offers(Topic::Local) && offers(Topic::Welfare) && view.options.size()==2);
        auto fine=welfareLine();
        expect(fine && (fine->find(L"I'm fine")==0 || fine->find(L"I'm doing alright")==0));
        expect(offers(Topic::WelfareHelp) && offers(Topic::Saw) && !offers(Topic::WelfareEMS) && !offers(Topic::WelfareCause));
        act(ask(Topic::Welfare),player);expect(takeDialogueSpeech()==fine); // Same person, same answer.
        // Injured: the answer and the branch change; asking about EMS requests nothing.
        injuredFieldSubject=true;
        view=beginTalk(civilian);
        auto hurt=welfareLine();
        expect(hurt && hurt->find(L"hurts")!=std::wstring::npos);
        expect(offers(Topic::WelfareInjury) && offers(Topic::WelfareEMS) && !offers(Topic::WelfareHelp));
        act(ask(Topic::WelfareInjury),player);expect(takeDialogueSpeech().has_value() && offers(Topic::WelfareEMS));
        const auto queued=takeServiceDispatch();expect(!queued);
        act(ask(Topic::WelfareEMS),player);
        expect(takeDialogueSpeech().has_value() && !takeServiceDispatch());
        injuredFieldSubject=false;
        // An active traffic stop close by (not this person's): shaken, with its cause.
        const auto savedDriver=trafficStop.driver;const auto savedVehicle=trafficStop.vehicle;const bool savedParked=trafficStop.parked;
        trafficStop.driver=passenger;trafficStop.vehicle=car;trafficStop.parked=false;
        view=beginTalk(civilian);
        auto shaken=welfareLine();
        expect(view.heading==L"Pedestrian" && shaken && shaken->find(L"rattled")!=std::wstring::npos);
        expect(offers(Topic::WelfareCause) && offers(Topic::WelfareSafe));
        act(ask(Topic::WelfareCause),player);
        auto cause=takeDialogueSpeech();expect(cause && cause->find(L"traffic stop")!=std::wstring::npos);
        trafficStop.driver=savedDriver;trafficStop.vehicle=savedVehicle;trafficStop.parked=savedParked;
        endConversation();monitorTalk(player,desired,shift,{});
        puts("Welfare check: consistent fine, hurt and shaken answers with branching follow-ups and no automatic EMS.");
    }
    {
        expect(beginTalk(civilian).subject==civilian && quietPerson==civilian.a);
        otherStops.emplace_back();otherStops.back().person=civilian;
        endConversation();monitorTalk(player,desired,shift,{});
        expect(quietPerson==civilian.a && !speaking.person.valid()); // Freeze owns it now.
        otherStops.pop_back();passengerEvents(civilian,false);
    }
    trafficStop.parked=true;trafficStop.vehicle=car;trafficStop.driver=civilian;insideStop=true;
    expect(beginTalk(passenger,true).heading==L"Passenger");
    expect(!quietPerson);
    act(ask(Topic::PassengerView),player);expect(takeDialogueSpeech().has_value());
    act(ask(Topic::PassengerDetail),player);expect(takeDialogueSpeech().has_value());
    act(ask(Topic::Main),player);
    act(ask(Topic::Destination),player);
    const auto passengerTrip=takeDialogueSpeech();
    expect(passengerTrip.has_value());
    const auto timeQuestion=conversation().options.at(0).label;
    expect(beginTalk(civilian,true).heading==L"Driver");
    act(ask(Topic::Destination),player);
    const auto driverTrip=takeDialogueSpeech();
    expect(driverTrip && (*driverTrip!=*passengerTrip) && conversation().options.at(0).label==timeQuestion);
    expect((driverTrip->find(L"marina")!=std::wstring::npos)==(passengerTrip->find(L"marina")!=std::wstring::npos));
    act(ask(Topic::TripTime),player);expect(takeDialogueSpeech().has_value());
    act(ask(Topic::Main),player);
    act(ask(Topic::Stop),player);expect(takeDialogueSpeech().has_value());
    act(ask(Topic::Vehicle),player);expect(takeDialogueSpeech().has_value());
    act(ask(Topic::DriverPapers),player);expect(takeDialogueSpeech().has_value());
    trafficStop={};insideStop=false;monitorTalk(player,desired,shift,{});expect(!conversation().subject.valid());
    sync(true,"KL-ALARM",{},true,true);monitorTalk(player,desired,shift,passenger);
    expect(currentIDClerk()==passenger && selectIDSubject(player,{})==passenger);
    expect(beginTalk(passenger).heading==L"24/7 clerk");
    act(ask(Topic::Alarm),player);line=takeDialogueSpeech();
    expect(line && line->find(L"robbery")!=std::wstring::npos && !takeInterviewStatement());
    sync(true,"KL-SWIPE-2",{},true,true);monitorTalk(player,desired,shift,{});expect(!conversation().subject.valid());
    expect(!currentIDClerk().valid());
    contact=civilian;expect(beginTalk(civilian).heading==L"Reporting party");
    act(ask(Topic::Statement),player);line=takeDialogueSpeech();
    expect(line && line->find(L"blue delivery van")!=std::wstring::npos && takeInterviewStatement()=="KL-SWIPE-2");
    expect(conversation().options.front().label.find(L"van passed")!=std::wstring::npos);
    act(ask(Topic::Statement),player);expect(takeDialogueSpeech()==line && !takeInterviewStatement());
    auto stale=ask(Topic::Detail);endConversation();act(stale,player);expect(!takeDialogueSpeech());
    endConversation();
    Request closedBeforeDelivery{Action::Talk,uint64_t(conversation().epoch)<<32,shift,civilian};
    endConversation();act(closedBeforeDelivery,player);expect(!conversation().subject.valid());
    sync(true,"KL-TOW",{},true,true);beginTalk(civilian);act(ask(Topic::Statement),player);
    expect(takeDialogueSpeech().has_value() && !takeInterviewStatement());
    expect(conversation().options.front().label.find(L"move the vehicle")!=std::wstring::npos);
    sync(true,"KL-KEYS-2",{},true,true);beginTalk(civilian);act(ask(Topic::Statement),player);
    sync(true,"KL-SWIPE-2",{},true,true);expect(!takeInterviewStatement());
    sync(true,"KL-MED",{},true,true);wounded=true;
    medicalScene.patient=civilian;medicalScene.generation=shift;medicalScene.assignment=desired.assignment;
    expect(idEligible(player,civilian) && beginTalk({}).heading==L"Medical patient");
    expect(selectIDSubject(player,{})==civilian);
    hasSight=false;expect(!idEligible(player,civilian));hasSight=true;
    ++medicalScene.assignment;expect(!idEligible(player,civilian));--medicalScene.assignment;
    expect(askID(player,{},shift)==L"Subject presented identification.");
    const auto patientCard=takePresentedSubject();
    expect(patientCard && patientCard->ped==civilian);
    act(ask(Topic::Symptoms),player);line=takeDialogueSpeech();expect(line && line->find(L"vision")!=std::wstring::npos);
    act(ask(Topic::Onset),player);line=takeDialogueSpeech();expect(line && line->find(L"pumps")!=std::wstring::npos);
    act(ask(Topic::FeelingNow),player);
    act(ask(Topic::Ambulance),player);line=takeDialogueSpeech();expect(line && line->find(L"ask an ambulance")!=std::wstring::npos);
    auto& ems=responders.units[2];
    ems.kind=2;ems.crew=unitDriver;ems.focus=civilian;ems.shiftId=shift;ems.medicalAssignment=desired.assignment+1;
    act(ask(Topic::Ambulance),player);expect(takeDialogueSpeech()==line);
    ems.medicalAssignment=desired.assignment;act(ask(Topic::Ambulance),player);
    line=takeDialogueSpeech();expect(line && line->find(L"wait here")!=std::wstring::npos);
    ems.phase=Responders::Phase::Working;act(ask(Topic::Ambulance),player);
    line=takeDialogueSpeech();expect(line && line->find(L"tell the medic")!=std::wstring::npos);
    medicalScene.outcome=MedicalScene::Outcome::Treated;act(ask(Topic::FeelingNow),player);
    line=takeDialogueSpeech();expect(line && line->find(L"since the medic")!=std::wstring::npos);
    act(ask(Topic::PatientAfter),player);expect(takeDialogueSpeech().has_value());
    aimed=passenger;expect(beginTalk({}).subject==passenger);aimed={};
    expect(beginTalk(civilian).subject==civilian);
    deadSubject=true;act(ask(Topic::Symptoms),player);expect(!conversation().subject.valid() && !takeDialogueSpeech());
    deadSubject=false;wounded=false;medicalScene={};ems={};
    contact={};sync(false,nullptr,{});monitorTalk(player,desired,shift,{});
    expect(!quietPerson);
    vh::runtime.call=previousDialogueNative;
    puts("Dialogue scoped ambient events to the willing pedestrian and released on menu close, combat and distance.");
    checkingID=false;
    puts("Dialogue shared the trip between occupants, branched on role, scene and treatment, and rejected stale questions.");
}
