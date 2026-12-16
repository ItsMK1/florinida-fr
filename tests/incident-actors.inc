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
    sync(false,nullptr,{});incident.update(desired,shift,player);
    vh::runtime.spawnPed=[](uint64_t,Vector3 spot,float,Ped* out)->BOOL{
        const size_t n=createdActors.size();
        expect(n<actorFloors.size());
        for(size_t j=0;j<n;++j)expect(distance(spot,actorFloors[j])>=2.f);
        actorFloors[n]=spot;*out={20+n,1};createdActors.push_back(*out);return TRUE;
    };
    vh::runtime.call=[]()->uint64_t*{
        if(current==0x75BE663549E37178ull) {
            if(onePoint)*reinterpret_cast<Vector3*>(args[3])={4,0,0,0};
            else memcpy(reinterpret_cast<void*>(args[3]),args.data(),sizeof(Vector3));
            ret[0]=1;return ret;
        }
        if(current==0xE9D4698BB68E2D07ull){++releases;return ret;}
        if(rejectInventory && current==0xA30CCB4C6C838EE9ull){ret[0]=0;return ret;}
        if(!args.empty() && args[0]>=20 && args[0]<35) {
            const auto n=size_t(args[0]-20);
            switch(current) {
            case FootFlight::fleeing:ret[0]=(fleeingActors>>n)&1u;return ret;
            case 0x9959D871B7A60E03ull:ret[0]=(activeActors>>n)&1u;return ret;
            case 0x6C660BB25792A0F9ull:memcpy(ret,&actorFloors[n],sizeof(Vector3));return ret;
            case patrol::blockAmbientEvents:return ret;
            case 0xAB6883F352096D4Dull:selectedPreset[n]=unsigned(args[2]);return ret;
            case 0xF5C1568E3496F097ull:ret[0]=!knifeCall;return ret;
            case 0xF8453B7B0E991B7Bull:
                lastTarget=args[2];
                expect(knifeCall?(n==0 && (lastTarget==21 || lastTarget==22)):lastTarget==player.a);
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
        expect(!incident.started && incident.actorCount==15 && createdActors.size()==1);
    }
    onePoint=false;incident.retry=0;incident.update(desired,shift,player);
    expect(incident.started && createdActors.size()==15 && incident.actorCount==15);
    expect(incidentStatus("KL-SHOTS").outstanding==15 && !incident.combatIssued);
    // A landing on the far side of the scene is still outside 165 m at contact.
    actorFloors[14]={-18.f,0,0,0};
    officerPosition.x=150.f;incident.update(desired,shift,player);
    expect(incidentStatus("KL-SHOTS").outstanding==15 && taskCount[14]==1);
    officerPosition.x=40.f;
    incident.update(desired,shift,player);
    for(size_t j=0;j<15;++j) {
        expect(taskCount[j]==1 && incidentPeds[j]==createdActors[j] && !incident.markers[j].label.empty());
        expect(selectedPreset[j]==0x5875b5dcu || selectedPreset[j]==0x298d4e30u ||
               selectedPreset[j]==0x3b209582u || selectedPreset[j]==0x63900e61u);
    }
    // Only actor 0 has lost its task to confirmed flight. Actor 1 is still
    // active, 2 is idle, 3 is held, 4 released, 5 surrendering and 14 down.
    fleeingActors=0x3bu|(1u<<14);activeActors=1u<<1;
    suspect=createdActors[3];releasedFromStop[4]=true;down=createdActors.back();
    for(auto& check:incident.encounterChecks)check.next=1;
    incident.surrenderMask=1u<<5;
    incident.actorTick(5,player,createdActors[5]);
    expect(taskCount[5]==1);
    incident.surrenderMask=0;fleeingActors&=~(1u<<5);
    incident.update(desired,shift,player);
    expect(taskCount[0]==2 && incident.encounterChecks[0].retries==1 && !incident.encounterChecks[4].next);
    for(size_t j=1;j<15;++j)expect(taskCount[j]==1);
    incident.update(desired,shift,player);
    expect(taskCount[0]==2 && taskCount[4]==1);
    incident.encounterChecks[0].next=1;incident.update(desired,shift,player);
    expect(taskCount[0]==3 && !incident.encounterChecks[0].next);
    suspect={};fleeingActors=activeActors=0;
    expect(incident.results[14]==PriorityScene::Result::Down && !incidentStatus("KL-SHOTS").finished);
    down={};sync(false,nullptr,{});incident.update(desired,shift,player);
    expect(!incident.combatIssued && releases==15 && !incident.encounterChecks[0].retries &&
           !incident.encounterChecks[1].next);
    // When a whole area resolves to one point, finish with the real count.
    taskCount={};onePoint=true;createdActors.clear();
    sync(true,"KL-SHOTS",{},true,false,0,15);
    for(int pass=1;pass<=5;++pass) {
        incident.retry=0;incident.update(desired,shift,player);
        expect(incident.started==(pass==5) && createdActors.size()==1);
    }
    expect(taskCount[0]==1 && incident.actorCount==1 && incidentStatus("KL-SHOTS").outstanding==1);
    sync(false,nullptr,{});incident.update(desired,shift,player);
    onePoint=false;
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
    sync(false,nullptr,{});incident.update(desired,shift,player);
    expect(releases==3 && !incident.actorTarget.valid() && !incidentCivilians[0].valid() && !incidentCivilians[1].valid());
    down={};cuffs=false;
    rejectInventory=true;taskCount={};selectedPreset={};
    officerPosition.x=101.f;startIncident("KL-STAB");
    expect(!incident.started && createdActors.empty());
    officerPosition.x=100.f;incident.update(desired,shift,player);
    expect(incident.started && !taskCount[0] && !selectedPreset[0] && incident.surrenderMask==1);
    sync(false,nullptr,{});incident.update(desired,shift,player);
    officerPosition={};
    vh::runtime.call=actorsCall;vh::runtime.spawnPed=actorsSpawn;
    puts("Incident actors: placement retries, 15 suspects, bounded interruption recovery, custody exemptions, 100 m civilian encounter and cleanup passed.");
}
