// Simulated script fiber. Snap all samples to one point first, then stream
// the remaining pavement. No duplicate spawns or tasks on the retry.
{
    static const auto actorsCall=vh::runtime.call;
    const auto actorsSpawn=vh::runtime.spawnPed;
    static std::array<Vector3,15> actorFloors{};
    static std::array<unsigned,15> selectedPreset{};
    static std::array<unsigned,15> taskCount{};
    static unsigned fleeingActors=0,activeActors=0;
    static unsigned releases=0;
    static bool onePoint=true,knifeCall=false,rejectInventory=false;
    static uint64_t lastTarget=0;
    // Lost handles, a limited number of landings, an unarmed crew and a second
    // player character, all inactive unless a case below sets them.
    static unsigned lostActors=0;
    static size_t floorLimit=actorFloors.size();
    static Vector3 snapPoint{4,0,0,0};
    static bool unarmed=false;
    static bool modelsStreaming=false;
    static unsigned traitsOn=0; // no-flee and always-fight, two bits per actor
    static size_t modelLimit=actorFloors.size();
    static uint64_t combatOfficer=player.a;
    static const Ped relief{11,1};
    sync(false,nullptr,{});incident.update(desired,shift,player);
    vh::runtime.spawnPed=[](uint64_t,Vector3 spot,float,Ped* out)->BOOL{
        if(modelsStreaming || createdActors.size()>=modelLimit)return FALSE;
        const size_t n=createdActors.size();
        expect(n<actorFloors.size());
        for(size_t j=0;j<n;++j)expect(((lostActors>>j)&1u) || distance(spot,actorFloors[j])>=2.f);
        actorFloors[n]=spot;*out={20+n,1};createdActors.push_back(*out);return TRUE;
    };
    vh::runtime.call=[]()->uint64_t*{
        if(current==0x75BE663549E37178ull) {
            if(createdActors.size()>=floorLimit){ret[0]=0;return ret;}
            if(onePoint)*reinterpret_cast<Vector3*>(args[3])=snapPoint;
            else memcpy(reinterpret_cast<void*>(args[3]),args.data(),sizeof(Vector3));
            ret[0]=1;return ret;
        }
        if(current==0xE9D4698BB68E2D07ull){++releases;return ret;}
        if(rejectInventory && current==0xA30CCB4C6C838EE9ull){ret[0]=0;return ret;}
        if(current==0x6C660BB25792A0F9ull && args[0]==relief.a){memcpy(ret,&officerPosition,sizeof(Vector3));return ret;}
        if(!args.empty() && args[0]>=20 && args[0]<35) {
            const auto n=size_t(args[0]-20);
            switch(current) {
            case 0xD1F0E9882BD42914ull:if((lostActors>>n)&1u){ret[0]=0;return ret;}break;
            case FootFlight::fleeing:ret[0]=(fleeingActors>>n)&1u;return ret;
            case ArrestRole::read:ret[0]=(traitsOn>>(n*2+(args[2]==7)))&1u;return ret;
            case ArrestRole::write:{
                const unsigned bit=1u<<(n*2+(args[2]==7));
                traitsOn=args[3]?traitsOn|bit:traitsOn&~bit;return ret;
            }
            case 0x9959D871B7A60E03ull:ret[0]=(activeActors>>n)&1u;return ret;
            case 0x6C660BB25792A0F9ull:memcpy(ret,&actorFloors[n],sizeof(Vector3));return ret;
            case patrol::blockAmbientEvents:return ret;
            case 0xAB6883F352096D4Dull:selectedPreset[n]=unsigned(args[2]);return ret;
            case 0xF5C1568E3496F097ull:ret[0]=!knifeCall && !unarmed;return ret;
            case 0xF8453B7B0E991B7Bull:
                lastTarget=args[2];
                expect(knifeCall?(n==0 && (lastTarget==21 || lastTarget==22)):lastTarget==combatOfficer);
                ++taskCount[n];return ret;
            }
        }
        return actorsCall();
    };
    officerPosition={200.f,0,0,0};createdActors.clear();
    sync(true,"KL-SHOTS",{},true,false,0,15);
    incident.update(desired,shift,player);
    expect(createdActors.size()==1 && !incident.started && !incident.combatIssued);
    // Distant pavement can stay partially streamed beyond the normal five passes.
    for(int pass=2;pass<=6;++pass) {
        incident.retry=0;incident.update(desired,shift,player);
        expect(!incident.started && incident.actorCount==5 && createdActors.size()==1);
    }
    onePoint=false;incident.retry=0;incident.update(desired,shift,player);
    expect(incident.started && createdActors.size()==5 && incident.actorCount==5);
    expect(incidentStatus("KL-SHOTS").outstanding==5 && !incident.combatIssued);
    // A landing on the far side of the scene is still outside 165 m at contact.
    actorFloors[4]={-18.f,0,0,0};
    officerPosition.x=150.f;incident.update(desired,shift,player);
    expect(incidentStatus("KL-SHOTS").outstanding==5 && taskCount[4]==1);
    officerPosition.x=40.f;
    incident.update(desired,shift,player);
    for(size_t j=0;j<5;++j) {
        expect(taskCount[j]==1 && incidentPeds[j]==createdActors[j] && !incident.markers[j].label.empty());
        expect(selectedPreset[j]==0x5875b5dcu || selectedPreset[j]==0x298d4e30u ||
               selectedPreset[j]==0x3b209582u || selectedPreset[j]==0x63900e61u);
    }
    // Only actor 0 has lost its task to confirmed flight. Actor 1 is still
    // active, 2 is idle, 3 is held and 4 is down. Check surrender separately.
    expect(traitsOn==0x3ffu);
    fleeingActors=0x1bu;activeActors=1u<<1;
    suspect=createdActors[3];down=createdActors.back();
    for(auto& check:incident.encounterChecks)check.next=1;
    incident.surrenderMask=1u;
    incident.actorTick(0,player,createdActors[0]);
    expect(taskCount[0]==1);
    incident.surrenderMask=0;
    incident.update(desired,shift,player);
    expect(taskCount[0]==2 && incident.encounterChecks[0].retries==1);
    for(size_t j=1;j<5;++j)expect(taskCount[j]==1);
    // Always-fight ended with the surrender of 0 above. It also ends for held 3, downed 4 and one who broke free.
    expect(traitsOn==0x3cu);
    brokeFree[1]=true;incident.update(desired,shift,player);expect(traitsOn==0x30u);brokeFree[1]=false;
    incident.update(desired,shift,player);
    expect(taskCount[0]==2 && taskCount[4]==1);
    incident.encounterChecks[0].next=1;incident.update(desired,shift,player);
    expect(taskCount[0]==3 && incident.encounterChecks[0].next>GetTickCount64());
    incident.update(desired,shift,player);expect(taskCount[0]==3);
    incident.encounterChecks[0].next=1;incident.update(desired,shift,player);expect(taskCount[0]==4);
    releasedFromStop[0]=true;incident.update(desired,shift,player);
    expect(taskCount[0]==4 && !incident.encounterChecks[0].next);
    suspect={};fleeingActors=activeActors=0;
    expect(incident.results[4]==PriorityScene::Result::Down && !incidentStatus("KL-SHOTS").finished);
    down={};sync(false,nullptr,{});incident.update(desired,shift,player);
    expect(!incident.combatIssued && releases==5 && !incident.encounterChecks[0].retries &&
           !incident.encounterChecks[1].next);
    // When a whole area resolves to one point, the others stand beside the first person.
    taskCount={};onePoint=true;createdActors.clear();
    sync(true,"KL-SHOTS",{},true,false,0,15);
    incident.update(desired,shift,player);
    expect(incident.started && createdActors.size()==5 && incidentStatus("KL-SHOTS").outstanding==5);
    for(size_t j=0;j<5;++j)expect(taskCount[j]==1 && distance(actorFloors[j],snapPoint)<8.f);
    sync(false,nullptr,{});incident.update(desired,shift,player);
    // If the game never creates them there either, start with the real count.
    taskCount={};createdActors.clear();modelLimit=1;
    sync(true,"KL-SHOTS",{},true,false,0,15);
    for(int pass=1;pass<=13;++pass) {
        incident.retry=0;incident.update(desired,shift,player);
        expect(incident.started==(pass==13) && createdActors.size()==1);
    }
    expect(taskCount[0]==1 && incident.actorCount==1 && incidentStatus("KL-SHOTS").outstanding==1);
    modelLimit=actorFloors.size();
    sync(false,nullptr,{});incident.update(desired,shift,player);
    // Failed passes at 200 m must not shrink the group on the first miss at 150 m.
    taskCount={};createdActors.clear();officerPosition.x=200.f;
    sync(true,"KL-SHOTS",{},true,false,0,15);
    for(int pass=1;pass<=6;++pass){incident.retry=0;incident.update(desired,shift,player);}
    expect(!incident.started && incident.actorCount==5 && createdActors.size()==1);
    officerPosition.x=150.f;incident.retry=0;incident.update(desired,shift,player);
    expect(incident.started && incidentStatus("KL-SHOTS").outstanding==5);
    onePoint=false;sync(false,nullptr,{});incident.update(desired,shift,player);
    // Lose the first of three partial placements. Its replacement cannot land on
    // a survivor, and both survivors stay counted when no other floor is found.
    taskCount={};createdActors.clear();officerPosition.x=200.f;floorLimit=3;
    sync(true,"KL-SHOTS",{},true,false,0,5);
    incident.update(desired,shift,player);
    expect(!incident.started && createdActors.size()==3);
    lostActors=1u;floorLimit=actorFloors.size();snapPoint=actorFloors[1];onePoint=true;noRoad=true;
    incident.retry=0;incident.update(desired,shift,player);
    expect(!incident.started && createdActors.size()==3);
    officerPosition.x=40.f;
    for(int pass=1;pass<=5;++pass) {
        incident.retry=0;incident.update(desired,shift,player);
        expect(incident.started==(pass==5) && createdActors.size()==3);
    }
    expect(incident.actorCount==2 && incidentStatus("KL-SHOTS").outstanding==2);
    expect(incidentPeds[0]==createdActors[1] && incidentPeds[1]==createdActors[2] && !incidentPeds[2].valid());
    expect(!taskCount[0] && taskCount[1]==1 && taskCount[2]==1);
    releases=0;sync(false,nullptr,{});incident.update(desired,shift,player);
    expect(releases==2);
    lostActors=0;snapPoint={4,0,0,0};onePoint=false;noRoad=false;
    // Freeze and release someone who has not been armed yet. They stay out of it.
    taskCount={};createdActors.clear();unarmed=true;
    sync(true,"KL-SHOTS",{},true,false,0,5);
    incident.update(desired,shift,player);
    expect(incident.started && createdActors.size()==5 && !incident.combatIssued);
    suspect=createdActors[0];officer=player;stage=Custody::Stopped;freezeOwnsTasks=true;
    incident.update(desired,shift,player);
    release();expect(stage==Custody::None && !suspect.valid());
    unarmed=false;incident.update(desired,shift,player);
    expect(!taskCount[0] && !(incident.surrenderMask&1u) && incidentStatus("KL-SHOTS").outstanding==5);
    for(size_t j=1;j<5;++j)expect(taskCount[j]==1);
    sync(false,nullptr,{});incident.update(desired,shift,player);
    // A lingering flight flag never overrides a fall, surrender or native arrest.
    taskCount={};createdActors.clear();
    sync(true,"KL-SHOTS",{},true,false,0,5);
    incident.update(desired,shift,player);
    expect(incident.started && taskCount[0]==1);
    fleeingActors=1u;
    const int priorTask=busyTask,priorStatus=simulatedTaskStatus;
    simulatedTaskStatus=1;
    for(int hold=0;hold<4;++hold) {
        collapsedOnFoot=hold==0;busyTask=hold==1?97:hold==2?106:-1;arrestPlaying=hold==3;
        incident.encounterChecks[0].next=1;incident.update(desired,shift,player);
        expect(taskCount[0]==1 && !incident.encounterChecks[0].retries);
    }
    collapsedOnFoot=arrestPlaying=false;busyTask=priorTask;simulatedTaskStatus=priorStatus;
    incident.encounterChecks[0].next=1;incident.update(desired,shift,player);
    expect(taskCount[0]==2 && incident.encounterChecks[0].retries==1);
    // A new player character gets one fresh order per active suspect. Someone
    // surrendering keeps surrendering, and an idle or covered suspect isn't re-tasked.
    fleeingActors=0;combatOfficer=relief.a;incident.surrenderMask=1u<<4;
    for(auto& check:incident.encounterChecks)check.next=1;
    incident.update(desired,shift,relief);
    expect(taskCount[0]==3 && taskCount[1]==2 && taskCount[2]==2 && taskCount[3]==2 && taskCount[4]==1);
    expect(incident.encounterChecks[0].retries==1 && !incident.encounterChecks[1].retries);
    for(auto& check:incident.encounterChecks)check.next=1;
    incident.update(desired,shift,relief);
    expect(taskCount[0]==3 && taskCount[1]==2 && taskCount[2]==2 && taskCount[3]==2 && taskCount[4]==1);
    combatOfficer=player.a;
    // Caught beyond the escape boundary: custody replaces the lookout.
    actorFloors[0]={-200.f,0,0,0};incident.update(desired,shift,relief);
    expect(incident.results[0]==PriorityScene::Result::Escaped && incidentStatus("KL-SHOTS").outstanding==4 && incidentStatus("KL-SHOTS").escaped);
    suspect=createdActors[0];officer=relief;stage=Custody::Cuffed;
    incident.update(desired,shift,relief);
    expect(incident.results[0]==PriorityScene::Result::Cuffed && !incidentStatus("KL-SHOTS").escaped && incidentStatus("KL-SHOTS").detained==1 &&
           incidentStatus("KL-SHOTS").outstanding==4);
    suspect={};officer={};stage=Custody::None;
    sync(false,nullptr,{});incident.update(desired,shift,player);
    puts("Shots Fired: distant passes, lost actors, early release, held suspects, officer change and late custody passed.");
    for(const auto& outdoor:dispatchSites::shopExits){
        createdActors.clear();releases=0;taskCount={};
        officerPosition={outdoor.point.x-35.f,outdoor.point.y,outdoor.z,0};
        sync(true,"KL-ALARM",outdoor.point,true,false,0,2);
        incident.update(desired,shift,player);
        expect(incident.exteriorEscape && incident.started && incident.shopContact && !incident.marketCrew);
        expect(!incident.clerk.valid() && !incident.pinnedRoom && createdActors.size()==2 &&
               incident.runnerMask==1 && incident.surrenderMask==2 && !taskCount[0]);
        expect(distance(actorFloors[0],{outdoor.point.x,outdoor.point.y,outdoor.z,0})<10.f);
        sync(false,nullptr,{});incident.update(desired,shift,player);
        expect(!incident.exteriorEscape && releases==2 && !incidentPeds[0].valid() && !incidentPeds[1].valid());
    }
    // Snapping into an unrelated area never substitutes a street for the shop.
    onePoint=true;createdActors.clear();
    sync(true,"KL-ALARM",dispatchSites::shopExits[1].point,true,false,0,2);
    for(int pass=0;pass<13;++pass){incident.retry=0;incident.update(desired,shift,player);}
    expect(!incident.started && incident.exteriorBlocked && createdActors.empty() && incidentStatus("KL-ALARM").finished);
    sync(false,nullptr,{});incident.update(desired,shift,player);onePoint=false;
    // Slow model streaming on scene, or pavement not yet loaded from 99 m away,
    // is not a blocked site. The call waits and keeps its full crew.
    for(const auto& outdoor:dispatchSites::shopExits)for(bool modelWait:{true,false}){
        createdActors.clear();releases=0;taskCount={};
        officerPosition={outdoor.point.x-(modelWait?35.f:99.f),outdoor.point.y,outdoor.z,0};
        modelsStreaming=modelWait;onePoint=!modelWait;
        sync(true,"KL-ALARM",outdoor.point,true,false,0,3);
        for(int pass=0;pass<13;++pass){incident.retry=0;incident.update(desired,shift,player);}
        expect(!incident.started && !incident.exteriorBlocked && createdActors.empty() && incident.actorCount==3);
        expect(!incidentStatus("KL-ALARM").finished);
        modelsStreaming=onePoint=false;
        incident.retry=0;incident.update(desired,shift,player);
        expect(incident.started && createdActors.size()==3 && incident.actorCount==3);
        sync(false,nullptr,{});incident.update(desired,shift,player);
        expect(releases==3 && !incident.blockedLandings);
    }
    // A model that never loads ends the call after a bounded wait on scene. Driving
    // off restarts the wait. A robber already placed is kept instead of cancelled.
    for(const auto& outdoor:dispatchSites::shopExits)for(size_t loaded:{0u,1u}){
        createdActors.clear();releases=0;taskCount={};modelLimit=loaded;
        officerPosition={outdoor.point.x-35.f,outdoor.point.y,outdoor.z,0};
        sync(true,"KL-ALARM",outdoor.point,true,false,0,3);
        for(int pass=0;pass<13;++pass){incident.retry=0;incident.update(desired,shift,player);}
        expect(!incident.started && !incident.exteriorBlocked && createdActors.size()==loaded && incident.actorCount==3);
        expect(incident.modelDeadline>GetTickCount64());
        officerPosition.x=outdoor.point.x-99.f;incident.retry=0;incident.update(desired,shift,player);
        expect(!incident.started && !incident.modelDeadline);
        officerPosition.x=outdoor.point.x-35.f;incident.retry=0;incident.update(desired,shift,player);
        expect(!incident.started && incident.modelDeadline>GetTickCount64());
        incident.modelDeadline=1;incident.retry=0;incident.update(desired,shift,player);
        if(loaded){
            expect(incident.started && !incident.exteriorBlocked && incident.actorCount==1 && incident.insideCrew==1);
            expect(incidentStatus("KL-ALARM").outstanding==1 && incident.runnerMask==1);
        }else{
            expect(!incident.started && incident.exteriorBlocked && incidentStatus("KL-ALARM").finished);
            expect(std::wstring_view(incident.instruction).find(L"did not load")!=std::wstring_view::npos);
            incident.retry=0;incident.update(desired,shift,player);
            expect(incident.exteriorBlocked && incidentStatus("KL-ALARM").finished && !incident.modelDeadline);
        }
        sync(false,nullptr,{});incident.update(desired,shift,player);
        expect(!incident.exteriorBlocked && !incident.modelsMissing && !incident.modelDeadline && releases==loaded);
    }
    modelLimit=actorFloors.size();
    {
        // A statewide store standoff: armed robbers wait around the store and fight once the officer is close.
        const auto& store=dispatchSites::stateShops[0].site;
        createdActors.clear();releases=0;taskCount={};
        officerPosition={store.point.x-150.f,store.point.y,store.z,0};
        sync(true,"KL-ALARM",store.point,true,false,0,3);
        incident.update(desired,shift,player);
        expect(incident.exteriorEscape && !incident.started);
        incident.storePlan=2;incident.retry=0;
        officerPosition.x=store.point.x-90.f;incident.update(desired,shift,player);
        expect(incident.started && createdActors.size()==3 && !incident.shopContact && !incident.armedMask);
        for(size_t i=0;i<3;++i){
            const float out=distance(actorFloors[i],{store.point.x,store.point.y,store.z,0});
            expect(out>=5.f && out<=16.f);
        }
        incident.update(desired,shift,player);expect(!incident.armedMask && !incident.runnerMask);
        officerPosition.x=store.point.x-50.f;incident.update(desired,shift,player);
        expect(incident.shopContact && incident.armedMask==7 && !incident.runnerMask && !incident.surrenderMask);
        expect(taskCount[0]==1 && taskCount[1]==1 && taskCount[2]==1);
        expect(std::wstring_view(incident.instruction).find(L"24/7")==std::wstring_view::npos);
        sync(false,nullptr,{});incident.update(desired,shift,player);
        expect(releases==3 && !incident.exteriorEscape);
    }
    puts("Robbery exteriors: a model that never loads cancels an empty scene or starts with the robber already placed.");
    puts("Robbery exteriors: Arrow Gas and Flip Flop House, runner, surrender, no room pin, blocked site, delayed streaming, cleanup passed.");
    officerPosition={40.f,0,0,0};
    knifeCall=true;taskCount={};selectedPreset={};releases=0;
    officerPosition.x=101.f;startIncident("KL-STAB");
    expect(!incident.started && createdActors.empty());
    officerPosition.x=100.f;incident.update(desired,shift,player);
    expect(incident.started && createdActors.size()==3 && incident.actorCount==1);
    expect(selectedPreset[0]==PriorityScene::knifePreset && lastTarget==21 && incident.actorTarget==createdActors[1]);
    expect(!incidentPeds[1].valid() && !incidentPeds[2].valid());
    // Mission-owned bystanders must remain eligible for EMS, without becoming suspects.
    const bool wasMission=mission;mission=true;
    for(size_t i:{1u,2u}){
        expect(!isIncidentPed(createdActors[i]));
        expect(Responders::patientAllowed(createdActors[i],player));
    }
    mission=wasMission;
    incident.update(desired,shift,player);
    expect(taskCount[0]==1);
    down=createdActors[1];incident.update(desired,shift,player);
    expect(taskCount[0]==2 && lastTarget==22 && !incidentStatus("KL-STAB").finished);
    pickupPassenger=createdActors[2];incident.update(desired,shift,player);
    expect(!incident.actorTarget.valid() && incident.surrenderMask==1 && taskCount[0]==2);
    pickupPassenger={};
    cuffs=true;incident.update(desired,shift,player);
    expect(incidentStatus("KL-STAB").finished && incidentStatus("KL-STAB").detained==1);
    // Caught again after getting away: custody replaces the lookout on every call.
    incident.results[0]=PriorityScene::Result::Escaped;suspect=createdActors[0];officer=player;stage=Custody::Cuffed;
    incident.update(desired,shift,player);
    expect(incidentStatus("KL-STAB").detained==1 && !incidentStatus("KL-STAB").escaped);
    suspect={};officer={};stage=Custody::None;
    sync(false,nullptr,{});incident.update(desired,shift,player);
    expect(releases==3 && !incident.actorTarget.valid() && !incidentCivilians[0].valid() && !incidentCivilians[1].valid());
    down={};cuffs=false;
    rejectInventory=true;taskCount={};selectedPreset={};
    officerPosition.x=101.f;startIncident("KL-STAB");
    expect(!incident.started && createdActors.empty());
    officerPosition.x=100.f;incident.update(desired,shift,player);
    expect(incident.started && !taskCount[0] && !selectedPreset[0] && incident.surrenderMask==1);
    sync(false,nullptr,{});incident.update(desired,shift,player);
    // A fight is the same scene with bare hands: no weapon is given, chosen or needed.
    taskCount={};selectedPreset={};
    officerPosition.x=100.f;startIncident("KL-FIGHT");
    expect(incident.started && taskCount[0]==1 && !selectedPreset[0] && !incident.surrenderMask && incident.actorTarget.valid());
    incident.update(desired,shift,player);expect(taskCount[0]==1);
    {   // One landing on the whole street: the others stand beside the first person, and the fight still starts.
        sync(false,nullptr,{});incident.update(desired,shift,player);
        const auto wasPoint=std::exchange(onePoint,true);const auto wasSnap=std::exchange(snapPoint,{50.f,0,0,0});
        taskCount={};startIncident("KL-FIGHT");
        for(int pass=0;pass<8 && !incident.started;++pass){incident.retry=0;incident.update(desired,shift,player);}
        expect(incident.started && createdActors.size()==3);
        for(size_t a=1;a<createdActors.size();++a)expect(distance(actorFloors[a],actorFloors[0])<6.f && distance(actorFloors[a],actorFloors[0])>=2.f);
        onePoint=wasPoint;snapPoint=wasSnap;sync(false,nullptr,{});incident.update(desired,shift,player);
        taskCount={};officerPosition.x=100.f;startIncident("KL-FIGHT");
    }
    // Let go with a warning: they do not start on the next person.
    releasedFromStop[0]=true;down=createdActors[1];incident.update(desired,shift,player);incident.update(desired,shift,player);
    expect(taskCount[0]==1 && !incident.surrenderMask);down={};
    sync(false,nullptr,{});incident.update(desired,shift,player);
    // A reported person: nobody is armed or attacked. They wait or run once the officer is close; letting them go ends the call.
    evidenceDesk.forced=99;taskCount={};
    officerPosition.x=100.f;startIncident("KL-SUSP");
    expect(incident.started && incident.actorCount==1 && !taskCount[0] && reportedPerson==incidentPeds[0] && !incident.approached);
    officerPosition=position(incidentPeds[0]);officerPosition.x+=8.f;incident.update(desired,shift,player);
    expect(incident.approached && !incident.flight.foot.next && !incidentStatus("KL-SUSP").finished);
    releasedFromStop[0]=true;incident.update(desired,shift,player);
    expect(incidentStatus("KL-SUSP").finished && !incidentStatus("KL-SUSP").detained);
    sync(false,nullptr,{});incident.update(desired,shift,player);expect(!reportedPerson.valid());
    evidenceDesk.forced=0;officerPosition={100.f,0,0,0};startIncident("KL-SUSP");
    officerPosition=position(incidentPeds[0]);officerPosition.x+=8.f;incident.update(desired,shift,player);
    expect(incident.approached && incident.flight.foot.next);
    releasedFromStop[0]=brokeFree[0]=true;incident.update(desired,shift,player);
    expect(!incidentStatus("KL-SUSP").finished); // broke out of the arrest, not let go
    suspect=incidentPeds[0];stage=Custody::Stopped;incident.update(desired,shift,player);expect(!brokeFree[0]); // caught again
    // An arrest that times out is not letting them go either; releasing them from the freeze is.
    stage=Custody::Arresting;release(true);incident.update(desired,shift,player);
    expect(!suspect.valid() && brokeFree[0] && !incidentStatus("KL-SUSP").finished);
    suspect=incidentPeds[0];stage=Custody::Stopped;incident.update(desired,shift,player);stage=Custody::Arresting;release();incident.update(desired,shift,player);
    expect(incidentStatus("KL-SUSP").finished && incident.results[0]==PriorityScene::Result::Cleared);
    // Dying while held is not being let go.
    releasedFromStop[0]=true;down=incidentPeds[0];incident.update(desired,shift,player);
    expect(incident.results[0]==PriorityScene::Result::Down);down={};
    sync(false,nullptr,{});incident.update(desired,shift,player);evidenceDesk.forced=99;
    officerPosition={};
    vh::runtime.call=actorsCall;vh::runtime.spawnPed=actorsSpawn;
    puts("Incident actors: placement retries, stale 15 clamped to 5 suspects, throttled interruption recovery, custody exemptions, 100 m civilian encounter and cleanup passed.");
}
