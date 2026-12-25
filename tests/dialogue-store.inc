{
    expect(!incident.clerk.valid() && incident.talkableShopMask()==0);
    incident.storePlan=0;
    const auto clerkOrders=standOrders;
    shopOfficerInCar=true;officerPosition={20.f,0,0,0};incident.update(desired,shift,player);
    expect(!incident.shopContact && incident.clerk.valid() && standOrders==clerkOrders+1);
    officerPosition={}; officerOutside=false;
    incident.update(desired,shift,player);
    expect(!incident.shopContact && createdActors.size()==3 && !incident.runnerMask);
    shopOfficerInCar=false;
    occludedShopPed=incidentPeds[1];incident.update(desired,shift,player);
    expect(incident.shopContact && incident.shopSightings==1 && incident.runnerMask==1);
    expect(incident.surrenderMask==2 && incident.talkableShopMask()==0);
    checkingHands=raised=true;
    incident.sceneCompliance[1].next=0;
    incident.update(desired,shift,player);
    expect(incident.talkableShopMask()==2);
    const auto runner=incidentPeds[incident.runnerSlot()];
    incident.shopExit=Vector3{12,0,0,0};
    incident.retryFlight[incident.runnerSlot()]=0;incident.nextRunnerCheck=0;
    const auto beforeMove=flightOrders;
    incident.lastRunnerPoint=position(runner);incident.lastRunnerPoint.x-=5.f;
    incident.reactAtShop(incident.runnerSlot(),player,runner);
    expect(flightOrders==beforeMove && !incident.routingOut);
    incident.nextRunnerCheck=0;
    incident.lastRunnerPoint=position(runner);
    incident.reactAtShop(incident.runnerSlot(),player,runner);
    expect(incident.routingOut);
    incident.nextRunnerCheck=0;incident.reactAtShop(incident.runnerSlot(),player,runner);
    expect(!incident.routingOut);
    occludedShopPed={};
    incident.update(desired,shift,player);
    expect(createdActors.size()==3 && incident.clerk==createdActors.back() && incident.talkableShopMask()==2 && incident.runnerMask==1);
    incident.update(desired,shift,player);
    expect(createdActors.size()==3);
    checkingID=true;
    auto talkTo=[&](Ped person) {
        endConversation();
        act({Action::Talk,uint64_t(conversation().epoch)<<32,shift,person},player);
        return conversation();
    };
    auto question=[&](Topic topic) {
        const auto view=conversation();
        act({Action::TalkChoice,(uint64_t(view.epoch)<<32)|unsigned(topic),shift,view.subject},player);
        return takeDialogueSpeech();
    };
    monitorTalk(player,desired,shift,incident.clerk,incident.talkableShopMask());
    expect(talkTo(incident.clerk).heading==L"24/7 clerk" && question(Topic::Alarm).has_value());
    // A hurt clerk is a scene patient too, though the scene created them.
    {
        const bool wasMission=mission;mission=true;
        expect(isIncidentCivilian(incident.clerk) && Responders::patientAllowed(incident.clerk,player) && !isIncidentPed(incident.clerk));
        expect(!Responders::patientAllowed(Ped{98,1},player));
        mission=wasMission;
    }
    expect(question(Topic::Description).value().find(L"Two came in")!=std::wstring::npos);
    expect(question(Topic::AlarmDetail).has_value());
    expect(talkTo(incidentPeds[1]).heading==L"Store suspect" && question(Topic::StoreAccount).has_value());
    expect(question(Topic::StorePartner).has_value());
    monitorTalk(player,desired,shift,incident.clerk,incident.talkableShopMask(),true);
    talkTo(incident.clerk);
    expect(question(Topic::Alarm).value().find(L"banana")!=std::wstring::npos);
    talkTo(incidentPeds[1]);
    expect(question(Topic::StoreAccount).has_value());
    expect(question(Topic::StorePartner).value().find(L"banana")!=std::wstring::npos);
    monitorTalk(player,desired,shift,incident.clerk,incident.talkableShopMask(),false);
    talkTo(incident.clerk);
    expect(question(Topic::Alarm).value().find(L"banana")==std::wstring::npos);
    talkTo(incidentPeds[1]);
    incident.storePlan=1;
    incident.runnerMask=incident.surrenderMask=0;checkingID=false;incident.update(desired,shift,player);checkingID=true;
    speaking.nextCheck=0;
    monitorTalk(player,desired,shift,incident.clerk,incident.talkableShopMask());
    expect(!conversation().subject.valid() && !talkTo(incidentPeds[1]).subject.valid());
    expect(talkTo(incidentPeds[0]).heading==L"Store suspect");
    endConversation();checkingID=checkingHands=raised=false;
    puts("24/7 spawned both robbers at 100 m, staged one clerk before entry and limited questions to surrendering suspects.");
}
