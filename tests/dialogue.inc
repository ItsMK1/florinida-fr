{
    using namespace patrol;
    checkingID=true; insideStop=false; officerPosition={};forcedMood=Mood::Easy;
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
        // 0.8.2 moods: the answer follows the mood, the same question later is noticed, and calming them changes both.
        auto say=[&](Topic topic){act(ask(topic),player);return takeDialogueSpeech().value_or(L"");};
        auto offers=[&](Topic topic){for(const auto& row:conversation().options)if(row.key==unsigned(topic))return true;return false;};
        forcedMood=Mood::Nervous;view=beginTalk(civilian);
        expect(view.heading==L"Pedestrian / nervous" && offers(Topic::Reassure) && evidenceDesk.jumpy==civilian);
        const auto nervous=say(Topic::Business);
        expect(nervous==L"Nothing. Just waiting. Is that okay?" && say(Topic::Business)==nervous); // repeated at once
        say(Topic::Main);expect(say(Topic::Business)==L"I already told you. Why are you asking again?");
        expect(say(Topic::Reassure).find(L"Okay.")==0 && conversation().heading==L"Pedestrian" && !offers(Topic::Reassure));
        const auto easy=say(Topic::Business);
        expect(easy!=nervous && easy.find(L"already")==std::wstring::npos);
        forcedMood=Mood::Annoyed;view=beginTalk(civilian);
        speaking.variant=1;expect(say(Topic::Reassure)==L"Don't tell me to relax. Just do your job." && speaking.mood==Mood::Annoyed && !offers(Topic::Reassure));
        // What is in the trunk decides the driver's answer, and the answer settles the search.
        TalkSession hider;hider.role=TalkRole::Driver;hider.hiding=true;
        expect(talkReply(hider,Topic::Contraband).find(L"There's something in the trunk")==0);
        hider.mood=Mood::Nervous;expect(talkReply(hider,Topic::Contraband)==L"No. Why? What did you hear?");
        hider.bac=8;expect(talkReply(hider,Topic::Drinking).find(L"swear")==std::wstring::npos); // drink shows whatever the mood
        const Vehicle asked{77,1};
        evidenceDesk.allow(asked,false);evidenceDesk.allow(asked,true);
        expect(evidenceDesk.consents.back().car==asked && !evidenceDesk.consents.back().agreed && !evidenceDesk.consents.back().told);
        evidenceDesk.consents.pop_back();evidenceDesk.jumpy={};
        unsigned moods[3]{};for(uint64_t n=1;n<=300;++n){forcedMood={};++moods[int(moodOf({n*8192,1},true))];}
        expect(moods[1]>150 && moods[0] && moods[2]);
        forcedMood=Mood::Easy;endConversation();monitorTalk(player,desired,shift,{});
        puts("Moods: nervous and annoyed answers, repeated questions, reassurance, honest drivers and spoken consent passed.");
    }
    {
        // 0.6.0 welfare check: one opener, a reply from the person's actual state,
        // follow-ups that branch on it, and no service request from any answer.
        auto keys=[](){
            std::vector<uint64_t> out;for(const auto& row:conversation().options)out.push_back(row.key);return out;
        };
        auto offers=[&](Topic topic){const auto k=keys();return std::find(k.begin(),k.end(),unsigned(topic))!=k.end();};
        auto welfareLine=[&](){act(ask(Topic::Welfare),player);return takeDialogueSpeech();};
        view=beginTalk(civilian);
        expect(offers(Topic::Local) && offers(Topic::Welfare) && offers(Topic::Business) && offers(Topic::Carrying) && !offers(Topic::Reassure) && view.options.size()==4);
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
        {
            // 0.7.0: after the person agrees, the officer's explicit choice is first. Only
            // selecting it requests EMS, pinned to this person, with no spoken reply.
            // The ambulance spawn is stubbed at compile time (custody.cpp); responders.inc runs the real request.
            welfareStubbed=true;welfareStubCalls=0;welfareStubPinned=0;welfareStubShift=0;
            expect(!conversation().options.empty() && conversation().options.front().key==unsigned(Topic::WelfareRequestEMS) &&
                   conversation().options.front().label==std::wstring(L"Request EMS for this person"));
            // Stale shift or another subject: ignored, nothing sent.
            auto staleShift=ask(Topic::WelfareRequestEMS);staleShift.shift=shift+1;act(staleShift,player);
            auto otherSubject=ask(Topic::WelfareRequestEMS);otherSubject.target=passenger;act(otherSubject,player);
            expect(welfareStubCalls==0 && !takeServiceDispatch() && offers(Topic::WelfareRequestEMS));
            // A temporary refusal from dispatch: shown, retry offered, nothing queued, hold kept.
            welfareStubReply=L"No clear service road near the patient.";
            act(ask(Topic::WelfareRequestEMS),player);
            expect(welfareStubCalls==1 && welfareStubPinned==civilian.a && welfareStubShift==shift && !takeDialogueSpeech() && !takeServiceDispatch());
            expect(conversation().line==L"EMS not requested. No clear service road near the patient." && offers(Topic::WelfareRequestEMS));
            expect(quietPerson==civilian.a && speaking.person==civilian);
            // Healed meanwhile: refused without calling dispatch, and no retry offered.
            injuredFieldSubject=false;
            act(ask(Topic::WelfareRequestEMS),player);
            expect(welfareStubCalls==1 && !takeDialogueSpeech() && !takeServiceDispatch() &&
                   conversation().line==L"EMS not requested. This person no longer needs treatment." && !offers(Topic::WelfareRequestEMS));
            injuredFieldSubject=true;
            // Asking again re-offers the choice; still nothing is dispatched by asking.
            act(ask(Topic::WelfareEMS),player);
            expect(takeDialogueSpeech().has_value() && offers(Topic::WelfareRequestEMS) && welfareStubCalls==1 && !takeServiceDispatch());
            // Accepted: one EMS acknowledgement queued, hold released, no replay or second request.
            welfareStubReply=L"EMS dispatched. Ambulance en route.";
            const auto accept=ask(Topic::WelfareRequestEMS);
            act(accept,player);
            expect(welfareStubCalls==2 && welfareStubPinned==civilian.a && !takeDialogueSpeech());
            const auto ack=takeServiceDispatch();
            expect(ack && *ack==Action::RequestEMS && !takeServiceDispatch());
            expect(conversation().line==welfareStubReply && conversation().options.empty() && conversation().subject==civilian);
            expect(!quietPerson && !speaking.person.valid());
            act(accept,player);
            expect(welfareStubCalls==2 && !takeServiceDispatch());
            monitorTalk(player,desired,shift,{});
            expect(!quietPerson && welfareStubCalls==2);
            welfareStubbed=false;welfareStubReply.clear();
            endConversation();
            puts("Welfare EMS: explicit pinned request only, stale shift/subject ignored, dispatch refusal retryable, healed not, one acknowledgement, hold released.");
        }
        {
            // 0.7.0: H on an EMS prompt only for the same talkable person; ID route unchanged.
            const FieldHint emsHint{Action::RequestEMS,civilian,{},L"Call EMS for this person",shift};
            expect(talkableCasualty(player,emsHint,desired,shift));
            dialogueFighting=true;expect(!talkableCasualty(player,emsHint,desired,shift));dialogueFighting=false;
            expect(!talkableCasualty(player,{Action::Coroner,civilian,{},L"Request coroner for this person",shift},desired,shift));
            officerPosition={30,0,0,0};expect(!talkableCasualty(player,emsHint,desired,shift));officerPosition={};
            const bool wasOnline=online,wasBusy=busy,wasAllowed=fieldInteractionsAllowed;
            const auto wasHint=currentFieldHint;
            online=true;busy=false;fieldInteractionsAllowed=true;
            currentFieldHint=emsHint;fieldHintTalkable=false;expect(!talkFocus().label);
            fieldHintTalkable=true;expect(talkFocus().ped==civilian && talkFocus().action==Action::RequestEMS);
            busy=true;expect(!talkFocus().label);busy=false;
            fieldInteractionsAllowed=false;expect(!talkFocus().label);fieldInteractionsAllowed=true;
            currentFieldHint.generation=shift+1;expect(!talkFocus().label);
            currentFieldHint={Action::Coroner,civilian,{},L"Request coroner for this person",shift};expect(!talkFocus().label);
            currentFieldHint={Action::AskID,passenger,{},L"Ask this person for ID",shift};fieldHintTalkable=false;
            expect(talkFocus().ped==passenger);
            {
                // A subject who fled refuses to talk (willingToTalk), so neither H nor the native row offers it.
                const auto fledStage=stage;const auto fledWas=suspect;const bool fledKey=talkKeyAllowed;
                const auto fledTarget=highlighted;const auto fledCar=highlightedCar;const auto fledMask=aimOptions;
                const auto fledShift=idShift;const auto fledId=idSubject;const auto fledIntake=intakeSubject;
                const auto fledCandidates=intakeCandidates;
                talkKeyAllowed=true;suspect=civilian;stage=Custody::Fled;
                currentFieldHint={Action::AskID,civilian,{},L"Ask this person for ID",shift};
                refreshChoices(player,std::optional<Entity>(Entity{}),shift,true);
                expect(!talkFocus().label && !talkOffered(currentFieldHint));                   // was: offered
                currentFieldHint.ped=passenger;
                expect(talkFocus().ped==passenger && talkOffered(currentFieldHint));            // a bystander still can
                currentFieldHint.ped=civilian;stage=Custody::Stopped;                           // frozen again
                refreshChoices(player,std::optional<Entity>(Entity{}),shift,true);
                expect(talkFocus().ped==civilian && talkOffered(currentFieldHint));
                stage=fledStage;suspect=fledWas;talkKeyAllowed=fledKey;
                highlighted=fledTarget;highlightedCar=fledCar;aimOptions=fledMask;
                idShift=fledShift;idSubject=fledId;intakeSubject=fledIntake;intakeCandidates=fledCandidates;
                choiceFocus=hintFocus=fledSubject={};
            }
            currentFieldHint=wasHint;fieldHintTalkable=false;online=wasOnline;busy=wasBusy;fieldInteractionsAllowed=wasAllowed;
            puts("H focus: EMS prompt only when that person can talk, not busy, off-shift or for a coroner prompt; ID prompt unchanged.");
        }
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
