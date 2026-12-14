// Simulated script fiber. Snap all samples to one point first, then stream
// the remaining pavement. No duplicate spawns or tasks on the retry.
{
    static const auto actorsCall=vh::runtime.call;
    const auto actorsSpawn=vh::runtime.spawnPed;
    static std::array<Vector3,15> actorFloors{};
    static std::array<unsigned,15> selectedPreset{};
    static std::array<unsigned,15> taskCount{};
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
    officerPosition={40.f,0,0,0};createdActors.clear();
    sync(true,"KL-SHOTS",{},true,false,0,15);
    incident.update(desired,shift,player);
    expect(createdActors.size()==1 && !incident.started && !incident.combatIssued);
    onePoint=false;incident.retry=0;incident.update(desired,shift,player);
    expect(incident.started && createdActors.size()==15 && incident.actorCount==15);
    incident.update(desired,shift,player);
    for(size_t j=0;j<15;++j) {
        expect(taskCount[j]==1 && incidentPeds[j]==createdActors[j] && !incident.markers[j].label.empty());
        expect(selectedPreset[j]==0x5875b5dcu || selectedPreset[j]==0x298d4e30u ||
               selectedPreset[j]==0x3b209582u || selectedPreset[j]==0x63900e61u);
    }
    down=createdActors.back();incident.update(desired,shift,player);
    expect(incident.results[14]==PriorityScene::Result::Down && !incidentStatus("KL-SHOTS").finished);
    down={};sync(false,nullptr,{});incident.update(desired,shift,player);
    expect(!incident.combatIssued && releases==15);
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
    officerPosition.x=60.f;startIncident("KL-STAB");
    expect(!incident.started && createdActors.empty());
    officerPosition.x=40.f;incident.update(desired,shift,player);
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
    officerPosition.x=60.f;startIncident("KL-STAB");
    expect(!incident.started && createdActors.empty());
    officerPosition.x=40.f;incident.update(desired,shift,player);
    expect(incident.started && !taskCount[0] && !selectedPreset[0] && incident.surrenderMask==1);
    sync(false,nullptr,{});incident.update(desired,shift,player);
    officerPosition={};
    vh::runtime.call=actorsCall;vh::runtime.spawnPed=actorsSpawn;
    puts("Incident actors: placement retries, 15 suspects, limited space, civilian-only knife call, failed inventory and cleanup passed.");
}
