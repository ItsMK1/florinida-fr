// 1.1.0: a small street of its own. Story calls from start to outcome, then drivers who break traffic rules.
{
    struct Thing {Vector3 at{};float heading=0,speed=0;uint64_t in=0;bool dead=false,mission=false,armed=false,cuffed=false;int hp=100;};
    static std::map<uint64_t,Thing> town;
    static uint64_t nextId=5000;
    static bool clipsReady=false;static bool red=false,oneSpot=false,twoWay=false,median=false;static int hour=12;
    static std::map<uint64_t,unsigned> calls;
    static float cruiseSet=0,steered=0;
    static uint64_t left=0,shooter=0,knocked=0;static bool unseen=false,tireWhole=false;static bool laneless=false,noTasks=false,safe=false;static float engineLeft=1.f;
    static const Ped slMe{4001,1};static const Vehicle slCar{4002,1};
    const auto keepCall=vh::runtime.call;const auto keepExists=vh::runtime.exists;
    const auto keepPed=vh::runtime.spawnPed;const auto keepCar=vh::runtime.spawn;const auto keepForced=evidenceDesk.forced;
    const auto keepPlayer=player;const auto keepStage=stage;const auto keepSuspect=suspect;const auto keepScene=activeScene;
    const auto keepFleetCar=lastFleetCar;const auto keepDriven=lastDrivenCar;
    vh::runtime.exists=[](uint64_t id)->BOOL{return id!=0x4B3E1B3FD14BEF8Dull;};
    vh::runtime.spawnPed=[](uint64_t,Vector3 spot,float h,Ped* out)->BOOL{*out={++nextId,1};town[nextId]={spot,h};town[nextId].mission=true;return TRUE;};
    vh::runtime.spawn=[](uint64_t,Vector3 spot,float h,Vehicle* out)->BOOL{*out={++nextId,1};town[nextId]={spot,h};town[nextId].mission=true;return TRUE;};
    vh::runtime.call=[]()->uint64_t*{
        std::fill(std::begin(ret),std::end(ret),0);++calls[current];
        const auto it=args.empty()?town.end():town.find(args[0]);
        const auto give=[](const auto& v){std::memcpy(ret,&v,sizeof v);return ret;};
        const auto number=[](size_t i){float f=0;std::memcpy(&f,&args.at(i),sizeof f);return f;};
        const auto vec=[](size_t i){Vector3 v{};std::memcpy(&v,&args.at(i),sizeof v);return v;};
        switch(current){
            case 0x75BE663549E37178ull:*reinterpret_cast<Vector3*>(args[3])=oneSpot?Vector3{3.f,0,0,0}:vec(0);ret[0]=1;return ret;
            case 0x34DBCCABDC3002B3ull:if(laneless)return ret;*reinterpret_cast<Vector3*>(args[2])=vec(0);*reinterpret_cast<float*>(args[3])=twoWay && vec(0).x<-2.f?3.1416f:0.f;ret[0]=1;return ret;
            case 0x272487E09EC3EA2Aull: ret[0]=!unseen;return ret;
            case 0x292E82253C0F6216ull: case 0xD2DC5E5303200848ull: case 0x566D8862467FF9E2ull:
                ret[0]=1;return ret;
            case 0x03AC94F6EDA40B54ull: ret[0]=!(median && vec(0).x<0.f && vec(0).x>-1.5f);return ret;
            case CustodyClips::valid: ret[0]=1;return ret;
            case CustodyClips::ready: ret[0]=clipsReady;return ret;
            case BadDrivers::clockHours: ret[0]=unsigned(hour);return ret;
            default: break;
        }
        if(it==town.end()){
            if(current==TrafficStop::releaseTraffic && args.size()){const auto h=reinterpret_cast<const Entity*>(args[0]);if(town.count(h->a))town[h->a].mission=false;}
            return ret;
        }
        auto& t=it->second;
        switch(current){
            case 0xD1F0E9882BD42914ull: ret[0]=1;break;
            case 0x6C660BB25792A0F9ull:{auto v=t.in?town[t.in].at:t.at;return give(v);}
            case 0x91D0AAF83DCF226Aull: return give(t.heading);
            case 0x5ACC207E04945AEFull: return give(t.speed);
            case 0x4F1ED7B7E7660CD7ull:{auto v=vec(2);v.x+=t.at.x;v.y+=t.at.y;v.z+=t.at.z;return give(v);}
            case 0xD3651963B68394E5ull:{auto v=vec(2);v.x-=t.at.x;v.y-=t.at.y;v.z-=t.at.z;return give(v);}
            case 0x4C80A64DFE011982ull: ret[0]=!t.in;break;
            case 0xE5D157829F6B52FEull: if(t.in){const Vehicle v{t.in,1};return give(v);}break;
            case 0x8F49AC9944BF22DDull: if(int(args[2])==-1)for(const auto& [id,o]:town)if(o.in==args[0]){const Ped p{id,1};return give(p);}break;
            case 0x355B131B1FAD3E4Eull: ret[0]=1;break;
            case 0x61E3F9C208A4F29Dull: t.in=args[2];break;
            case 0x5B6F41FD2C24319Eull: left=args[0];t.in=0;break;
            case 0x18AFB44582A4E077ull: case 0x7736AFC7CCE82124ull: ret[0]=t.dead;break;
            case 0xB24B442EEC7E6F09ull: case TrafficStop::owned: ret[0]=t.mission;break;
            case TrafficStop::claimTraffic: t.mission=true;break;
            case 0xF5C1568E3496F097ull: ret[0]=t.armed;break;
            case 0x73934974EDACB3CBull: ret[0]=args[0]==slMe.a;break;
            case 0x436EF97A8B1AA64Cull: ret[0]=t.cuffed;break;
            case MedicalScene::readHealth: ret[0]=unsigned(t.hp);break;
            case MedicalScene::readMaximum: ret[0]=100;break;
            case MedicalScene::setHealth: t.hp=int(args[2]);break;
            case BadDrivers::atLights: ret[0]=red;break;
            case custodyTaskStatus: ret[0]=noTasks && args[0]!=knocked?7:0;break;
            case Responders::pedShooting: ret[0]=args[0]==shooter;break;
            case TrafficStop::cruiseSpeed: cruiseSet=number(2);break;
            case BadDrivers::tireGone: ret[0]=!tireWhole;break;
            case BadDrivers::steerBias: steered=number(2);break;
            case PriorityScene::invincible: safe=args[2]!=0;break;
            case BadDrivers::engineHealth: engineLeft=number(2);break;
            default: break;
        }
        return ret;
    };
    stage=Custody::None;suspect={};
    PriorityScene story;activeScene=&story;
    const auto at=[&](Ped p)->Thing&{return town[p.a];};
    const auto begin=[&](const char* id,int roll){
        story.update({},shift,slMe);town.clear();evidenceDesk.clear();evidenceDesk.forced=roll;
        town[slMe.a]={{60.f,0,0,0}};
        sync(true,id,{},true,false,0,2);
        for(int i=0;i<60 && !story.started;++i){story.retry=story.nextStream=0;story.update(desired,shift,slMe);}
        expect(story.started);
        return incidentPeds[0];
    };
    const auto pass=[&]{story.update(desired,shift,slMe);return incidentStatus(story.call->id);};
    const auto go=[&](Vector3 p,float gap){p.x+=gap;at(slMe).at=p;pass();};
    const auto prompt=[]{const auto* p=scenePrompt.load();return std::wstring(p?p:L"");};

    // Domestic: both accounts, a clue on the ground, then the arrest decides how strong the case is.
    auto one=begin("KL-DOMESTIC",0);auto two=incidentPeds[1]; // 0: argument only
    expect(two.valid() && story.truth==2 && prompt().empty());
    go(position(one),-5.f);expect(prompt().empty()); // too far to talk
    go(position(one),-1.f);expect(prompt()==L"Ask what happened");story.takeStep(slMe);
    expect(story.told==1);go(position(two),1.f);story.takeStep(slMe);pass();
    expect(story.told==3 && prompt()==L"Leave with no arrest");
    story.takeStep(slMe);auto status=pass();
    expect(status.finished && !status.detained && std::wstring(status.detail).find(L"only an argument")!=std::wstring::npos);
    one=begin("KL-DOMESTIC",99);two=incidentPeds[1];
    expect(story.truth<2 && std::any_of(evidenceDesk.open.begin(),evidenceDesk.open.end(),[](const auto& i){return i.what==L"broken phone";}));
    const auto guilty=incidentPeds[story.truth];
    suspect=guilty;stage=Custody::Cuffed;at(guilty).cuffed=true;status=pass();
    expect(status.finished && status.detained==1 && (observedCharges(guilty)>>37&1) && std::wstring(status.detail).find(L"right person")!=std::wstring::npos);
    // With the arrest made, the other person is not a way to close it as "no arrest".
    go(position(incidentPeds[1-story.truth]),1.f);story.told=3;pass();expect(prompt().empty());
    suspect={};stage=Custody::None;
    // Driving off is no escape: the call closes with its own words and nobody on the run.
    for(auto id:{"KL-DOMESTIC","KL-ASSIST","KL-WELFARE"}){
        one=begin(id,0);go(position(one),900.f);status=pass();
        expect(status.finished && !status.escaped && std::wstring(status.detail).find(L"You left the scene")!=std::wstring::npos);
    }
    // Someone who broke the cuffs and ran did escape: the call must not say the officer left.
    one=begin("KL-WELFARE",0);brokeFree[0]=true;at(one).at.x+=900.f;status=pass();
    expect(std::wstring(status.detail).find(L"You left the scene")==std::wstring::npos);brokeFree[0]=false;
    // One spot to stand on, found late: the second person of a pair still gets a place beside the first.
    story.update({},shift,slMe);town.clear();town[slMe.a]={{900.f,0,0,0}};sync(true,"KL-DRUGS",{},true,false,0,2);
    story.update(desired,shift,slMe);expect(!incidentPeds[0].valid());
    town[slMe.a].at.x=60.f;story.nearbyPasses=50;oneSpot=true;
    for(int i=0;i<20 && !story.started;++i){story.retry=story.nextStream=0;story.update(desired,shift,slMe);}
    expect(story.started && incidentPeds[1].valid());oneSpot=false;
    one=begin("KL-DOMESTIC",99);const auto innocent=incidentPeds[1-story.truth];
    suspect=innocent;stage=Custody::Cuffed;at(innocent).cuffed=true;status=pass();
    expect(status.finished && !(observedCharges(innocent)>>37&1) && std::wstring(status.detail).find(L"other person")!=std::wstring::npos);
    suspect={};stage=Custody::None;

    // Drug deal: both run or both stay, and either ends the call.
    one=begin("KL-DRUGS",0);go(position(one),6.f);
    expect(story.approached && story.storyFlights[0].next && story.storyFlights[1].next);
    one=begin("KL-DRUGS",99);two=incidentPeds[1];go(position(one),6.f);
    expect(story.approached && !story.storyFlights[0].next && !story.storyFlights[1].next);
    releasedFromStop[0]=releasedFromStop[1]=true;status=pass();expect(status.finished && !status.detained);

    // Welfare: fine, ill, or hiding something.
    one=begin("KL-WELFARE",0);go(position(one),1.5f);expect(prompt()==L"Ask if they are okay");
    story.takeStep(slMe);expect(pass().finished);
    one=begin("KL-WELFARE",1);go(position(one),1.5f);story.takeStep(slMe);status=pass();
    expect((claimState(one)&1) && story.patientPhase && medicalScene.patient==one && at(one).hp<100 && !status.finished && prompt().empty());
    at(one).hp=100;expect(pass().finished); // treated
    one=begin("KL-WELFARE",2);go(position(one),1.5f);story.takeStep(slMe);
    expect(reportedPerson==one && !pass().finished);

    // Crisis: patience works, a drawn weapon sets it back.
    one=begin("KL-CRISIS",0);go(position(one),4.f);expect(prompt()==L"Talk calmly");
    story.takeStep(slMe);expect(story.calm==1 && pass().finished==false && prompt().empty()); // give them a moment
    at(slMe).armed=true;pass();expect(story.calm==0 && std::wstring(story.instruction).find(L"weapon")!=std::wstring::npos);
    at(slMe).armed=false;
    for(int i=0;i<3;++i){story.storyAt=0;pass();story.takeStep(slMe);}
    expect(pass().finished);

    // Crash: the door takes time, letting go starts over, then the driver needs a medic.
    calls[PriorityScene::noEngineFire]=calls[PriorityScene::noTankFire]=0;
    one=begin("KL-CRASH",0);const auto crashed=story.vehicle;
    // Test 7: the driver burned to death before the officer arrived.
    expect(calls[PriorityScene::noEngineFire]==1 && calls[PriorityScene::noTankFire]==1 && safe && engineLeft>=.5f);
    expect(at(one).in==crashed.a);go(town[crashed.a].at,-1.5f);
    at(one).dead=true;expect(story.stepHere(slMe)==PriorityScene::Step::None);at(one).dead=false; // nobody dead is "awake and breathing"
    expect(prompt()==L"Check the driver");story.takeStep(slMe);pass();expect(prompt()==L"Pull the door open");
    go(town[crashed.a].at,1.5f);expect(prompt().empty()); // the passenger side
    go(town[crashed.a].at,-1.5f);
    story.takeStep(slMe);expect(story.storyAt!=0 && story.doorPull.dict);
    calls[CustodyClips::play]=calls[CustodyClips::stop]=0;
    pass();expect(!calls[CustodyClips::play]); // turning to the door first
    story.doorPull.from=0;pass();expect(!story.doorPull.dict); // never loaded: no animation, the door still opens
    story.storyAt=0;story.takeStep(slMe);clipsReady=true;pass();expect(!story.doorPull.playing);story.doorPull.from=GetTickCount64(); // turns to the door first
    pass();expect(story.doorPull.playing && calls[CustodyClips::play]==1);pass();expect(calls[CustodyClips::play]==1);
    go(town[crashed.a].at,-9.f);expect(!story.storyAt && !story.leavingCar && !story.doorPull.dict && calls[CustodyClips::stop]==1);
    go(town[crashed.a].at,-1.5f);story.takeStep(slMe);story.doorPull.from=GetTickCount64();pass();expect(story.doorPull.playing);
    story.doorPull.owner=one;pass();expect(!story.storyAt && !story.leavingCar && !story.doorPull.dict); // the player changed character
    story.takeStep(slMe);story.doorPull.from=GetTickCount64();pass();expect(story.doorPull.playing);story.storyAt=1;pass();
    expect(left==one.a && !story.doorPull.dict && calls[CustodyClips::stop]==3);clipsReady=false;expect(safe);pass();expect(story.patientPhase && medicalScene.patient==one && safe); // a patient waits for the medic, however long that takes
    story.update({},shift,slMe);expect(!safe && !medicalScene.patient.valid());
    one=begin("KL-CRASH",0);expect(safe);story.update({},shift,slMe);expect(!safe); // a cleared call leaves nobody unbreakable

    // Assist: an officer and their car, four ways it can go.
    for(const auto& [id,roll]:{std::pair{"KL-ASSIST",0},{"KL-ASSIST",50},{"KL-ASSIST",80},{"KL-ASSIST",95},{"KL-FELONY",10}}){
        one=begin(id,roll);const auto partnerCop=incidentCivilians[0];
        expect(partnerCop.valid() && story.sceneCars[0].valid() && isIncidentCivilian(partnerCop));
        go(position(partnerCop),1.5f);expect(prompt()==L"Talk to the officer");story.takeStep(slMe);pass();
        if(isFelonyStop(id)){expect(prompt()==L"Order the driver out" && !story.leavingCar);story.takeStep(slMe);pass();}
        if(roll==0){story.storyAt=0;expect(pass().finished);continue;}
        pass();
        expect(story.storyRunning && (roll!=50 || story.storyFlights[0].next) && (roll!=95 || story.storyArmed) &&
               ((roll!=80 && roll!=10) || story.surrenderMask==1));
    }
    // The officer at the stop shoots back, once the driver fired and not before.
    one=begin("KL-ASSIST",95);const auto stopCop=incidentCivilians[0];
    go(position(stopCop),1.5f);story.takeStep(slMe);pass();pass();expect(story.storyArmed);
    noTasks=at(one).armed=at(stopCop).armed=true;calls[0xF8453B7B0E991B7Bull]=0;
    ULONGLONG later=GetTickCount64();sceneOfficer.tick(slMe,later);expect(sceneOfficer.self.crew==stopCop && !sceneOfficer.self.combatTarget.valid());
    shooter=one.a;sceneOfficer.tick(slMe,later+=50);expect(sceneOfficer.self.combatTarget==one && calls[0xF8453B7B0E991B7Bull]==1);
    sceneOfficer.self={};knocked=stopCop.a;calls[0xF8453B7B0E991B7Bull]=0;sceneOfficer.tick(slMe,later+=50);expect(!calls[0xF8453B7B0E991B7Bull]);knocked=0; // knocked out: no orders
    sceneOfficer.tick(slMe,later+=50);expect(sceneOfficer.self.combatTarget==one);
    // EMS on the way for the officer ends the fight, and so does a call that is cleared in the middle of it.
    {auto& ems=responders.units[2];const auto idle=ems;ems={};ems.kind=2;ems.car={5,1};ems.focus=stopCop;expect(underTreatment(stopCop));
    sceneOfficer.tick(slMe,later+=50);expect(!sceneOfficer.self.combatTarget.valid());ems=idle;}
    sceneOfficer.tick(slMe,later+=50);expect(sceneOfficer.self.combatTarget==one && sceneOfficer.self.fight.tasked);
    calls[0xE9500D321E10C3EDull]=0;incidentCivilians[0]={};sceneOfficer.tick(slMe,later+=50);expect(calls[0xE9500D321E10C3EDull]==1 && !sceneOfficer.self.combatTarget.valid());
    incidentCivilians[0]=stopCop;sceneOfficer.tick(slMe,later+=50);expect(sceneOfficer.self.combatTarget==one);
    shooter=0;at(one).dead=true;sceneOfficer.tick(slMe,later+=50);expect(!sceneOfficer.self.combatTarget.valid());
    story.update({},shift,slMe);sceneOfficer.tick(slMe,later+=50);expect(!sceneOfficer.self.crew.valid());
    noTasks=false;
    // A farm track without a lane: the call stands on its own recorded point instead of nowhere.
    story.update({},shift,slMe);town.clear();town[slMe.a]={{60.f,0,0,0}};laneless=true;
    static const dispatchSites::Site track{{0,0},1.f,2.f};
    sync(true,"KL-CRASH",{},true,false,0,2);story.update(desired,shift,slMe);
    for(int i=0;i<6;++i){story.retry=story.nextStream=0;story.update(desired,shift,slMe);}
    expect(!story.started);story.site=&track;
    const auto keepFloor=standFloor;static float dirt;standFloor=[](gps::Position,float& z){z=dirt;return true;};dirt=9.f;
    for(int i=0;i<6;++i){story.retry=story.nextStream=0;story.update(desired,shift,slMe);}
    expect(!story.vehicle.valid());dirt=1.5f; // no ground there, then a little higher than recorded
    for(int i=0;i<60 && !story.started;++i){story.retry=story.nextStream=0;story.update(desired,shift,slMe);}
    expect(story.started && story.vehicle.valid() && town[story.vehicle.a].at.z==1.5f && std::abs(town[story.vehicle.a].heading-2.7f)<.01f);laneless=false;standFloor=keepFloor;
    // Street robbery: the victims hold their hands up until the officer is close.
    one=begin("KL-MUG",0);expect(incidentCivilians[0].valid() && calls[0x865806EF0D154CE6ull]);
    go(position(one),20.f);expect(story.approached && story.storyFlights[0].next && (observedCharges(one)>>36&1));
    one=begin("KL-MUG",90);go(position(one),20.f);expect(story.storyArmed);
    // Nothing of a story outlives its call.
    story.update({},shift,slMe);expect(!story.storyArmed && !scenePrompt.load() && !story.sceneCars[0].valid());

    // Other mods are told who is ours, and nobody else.
    one=begin("KL-ASSIST",80);
    town[7001]={{3.f,3.f,0,0}};town[7002]={};town[7003]={};town[7003].in=7002;town[7004]={};town[7004].in=story.sceneCars[0].a;
    expect(claimState(one)==3 && claimState(incidentCivilians[0])==3 && claimState(story.sceneCars[0])==3 && claimState({7004,1})==3);
    expect(claimState({7001,1})==2 && claimState({7003,1})==2 && claimState({})==2 && claimState(slMe)==2);
    town[slCar.a]={};lastFleetCar=slCar;town[slMe.a].in=slCar.a;expect(claimState(slCar)==3 && claimState(slMe)==2);town[slMe.a].in=0; // never the officer
    suspect={7001,1};expect(claimState({7001,1})==3);suspect={};
    scriptThread=1;expect(claimState({7001,1})==3);scriptThread=0;
    desired.duty=false;expect(claimState({7001,1})==0 && claimState({})==0);desired.duty=true;
    story.update({},shift,slMe);

    // The voice mod: one name per person, their own side of the call, and it outlives the call.
    const auto facts=[](Ped p){char text[2048];const int n=personFacts(p.a,p.b,text,sizeof text);return std::string(text,size_t(n));};
    const auto says=[&](Ped p,const char* what){return facts(p).find(what)!=std::string::npos;};
    one=begin("KL-DOMESTIC",99);
    const auto hitter=incidentPeds[story.truth],hurt=incidentPeds[1-story.truth];
    const auto name=identityOf(hitter);
    std::string shortName;for(const wchar_t letter:name.first)shortName+=char(letter);
    expect(facts(hitter).rfind(shortName+"\nYour full name is "+shortName,0)==0 && identityOf(hitter).birth==name.birth && name.age>=25 && name.age<67);
    expect(says(hurt,"Your partner hit you") && !says(hurt,"You hit your partner"));
    // Nobody talked to the suspect before: the patrol loop's own call has to remember.
    suspect=hitter;stage=Custody::Cuffed;at(hitter).cuffed=true;rememberSide(suspect,desired);pass();
    story.update({},shift,slMe);desired.accepted=false; // closed, on the way to jail
    expect(!isIncidentPed(hitter) && says(hitter,"Earlier, and over now: You hit your partner") && says(hitter,"under arrest and handcuffed") && says(hitter,"suspects you of"));
    suspect={};stage=Custody::None;
    // An officer at the scene is a colleague, and a stranger knows nothing.
    one=begin("KL-ASSIST",80);
    expect(says(incidentCivilians[0],"The player is a colleague") && says(one,"stopped your car") && !says(incidentCivilians[0],"under arrest"));
    story.started=false;expect(!says(one,"stopped your car") || says(one,"Earlier"));story.started=true;
    one=begin("KL-RAGE",1);expect(says(incidentCivilians[0],"You crashed with another driver") && (!incidentCivilians[1].valid() || says(incidentCivilians[1],"You saw two drivers")));
    expect(incidentCivilians[1].valid());
    town[7001]={{900.f,3.f,0,0}};expect(says({7001,1},"police officer on duty") && !says({7001,1},"happened close"));
    // The driver of a stop: why, what they drank and what they hide.
    const auto keepStop=trafficStop.driver;const auto keepStopCar=trafficStop.vehicle;
    town[7005]={};town[7006]={};town[7005].in=7006;trafficStop.driver={7005,1};trafficStop.vehicle={7006,1};evidenceDesk.forced=0;
    rememberSide({7005,1},desired);expect(evidenceDesk.breaths.empty()); // the loop never rolls the breath test
    expect(says({7005,1},"pulled you over") && says({7005,1},"drank too much"));
    trafficStop.driver=keepStop;trafficStop.vehicle=keepStopCar;
    expect(says({7005,1},"Earlier, and over now: You were driving"));
    desired.duty=false;sync(true,"",{},false,false,0,1);expect(!says({7005,1},"Earlier")); // a new shift
    // Too small a buffer cuts the text, another thread and nobody get none, and off duty there is no case.
    char tiny[24];const int fits=personFacts(7005,1,tiny,sizeof tiny);expect(fits>0 && fits<24 && !tiny[fits]);
    const int whole=int(facts({7005,1}).size());char exact[2048];
    expect(personFacts(7005,1,exact,whole+1)==whole && personFacts(7005,1,exact,whole)==whole-1);
    scriptThread=1;expect(facts({7005,1}).empty());scriptThread=0;expect(facts({}).empty());
    desired.duty=false;expect(says({7005,1},"Your full name is") && !says({7005,1},"police"));desired.duty=true;
    story.update({},shift,slMe);

    activeScene=keepScene;

    // The game's own street events are only written to the log, each once until it ends.
    {
        static std::vector<uint32_t> running;static size_t nextScript;
        const auto before=vh::runtime.call;
        vh::runtime.call=[]()->uint64_t*{
            std::fill(std::begin(ret),std::end(ret),0);
            if(current==GameEvents::reset)nextScript=0;
            else if(current==GameEvents::following)ret[0]=nextScript<running.size()?++nextScript:0;
            else if(current==GameEvents::nameHash)ret[0]=running.at(size_t(args.at(0))-1);
            return ret;
        };
        GameEvents events;fleetSamples.clear();
        const auto keepShift=patrolIntel.generation;patrolIntel.generation=shift;
        running={0x12345678u,0x9055121au};events.tick(40000,false);
        expect(fleetSamples.size()==1 && fleetSamples.back()=="Street event / game / ATM mugging");
        events.tick(80000,true);expect(fleetSamples.size()==1);
        running.clear();events.tick(120000,true);running={0x9055121au};events.tick(125000,true);expect(fleetSamples.size()==1);
        events.tick(160000,true);expect(fleetSamples.size()==2);
        // On free patrol dispatch passes it on, once in four minutes and never what happens to the player.
        const auto told=[]{size_t n=0;std::lock_guard<std::mutex> lock(gate);for(const auto& r:intelQueue)n+=r.text.find(L"close to you")!=std::wstring::npos;return n;};
        const auto first=told();expect(fleetSamples.back()=="Street event / game / ATM mugging / officer told" && first);
        running={0x9513bb24u};events.tick(180000,true);expect(fleetSamples.back()=="Street event / game / robbery" && told()==first);
        running={0x82159dafu};events.tick(900000,true);expect(fleetSamples.back()=="Street event / game / player carjacking" && told()==first);
        running={0x72708a7du};events.tick(1000000,true);expect(told()==first+1);
        patrolIntel.generation=keepShift;
        fleetSamples.clear();vh::runtime.call=before;
    }

    // The route planner: four at a time, every one given back, and no answer where no road was found.
    {
        struct Planned {float metres=0;int polls=0;};
        static std::map<int,Planned> live;static int lastId,most;static size_t starts;static bool full;
        live.clear();lastId=most=0;starts=0;full=false;
        const auto before=vh::runtime.call;const auto beforeExists=vh::runtime.exists;
        vh::runtime.exists=[](uint64_t)->BOOL{return TRUE;};
        vh::runtime.call=[]()->uint64_t*{
            std::fill(std::begin(ret),std::end(ret),0);
            const auto put=[](const auto& v){std::memcpy(ret,&v,sizeof v);};
            if(current==RoadSurvey::start){
                ++starts;Vector3 to{};std::memcpy(&to,&args.at(2),sizeof to);
                if(full || to.x==3.f){put(int(-1));return ret;}
                live[++lastId]={to.x*100.f,to.x==5.f?1000000:2};most=(std::max)(most,int(live.size()));put(lastId);
            }else if(current==RoadSurvey::ready)ret[0]=--live.at(int(args.at(0))).polls<=0;
            else if(current==RoadSurvey::length)put(live.at(int(args.at(0))).metres);
            else if(current==RoadSurvey::remove)expect(live.erase(int(args.at(0)))==1);
            else if(current==RoadSurvey::mapRoute)ret[0]=1;
            else if(current==RoadSurvey::mapLength)put(int(5460));
            return ret;
        };
        RoadSurvey planner;ULONGLONG s=5000;roadsWork=false;
        expect(!surveyRoads({},{{1,0,0}}) && !takeRoads()); // nothing promised before the natives were found
        planner.tick(s);expect(roadsWork && shownRoute()==5460);
        const std::vector<gps::Position> seven{{1,0,0},{2,0,0},{3,0,0},{4,0,0},{5,0,0},{6,0,0},{7,0,0}};
        expect(surveyRoads({9,9,9},seven));
        std::optional<std::vector<float>> got;
        for(int i=0;i<100 && !got;++i){planner.tick(s+=16);got=takeRoads();}
        expect(got && *got==(std::vector<float>{100.f,200.f,-1.f,400.f,-1.f,600.f,700.f}) && most==4 && live.empty() && !takeRoads());
        expect(surveyRoads({},seven));planner.tick(s+=16);expect(live.size()>1);
        expect(surveyRoads({},{{8,0,0}}));planner.tick(s+=16);expect(live.size()==1); // asked again from somewhere else
        for(got.reset();!got;got=takeRoads())planner.tick(s+=16);
        expect(got->size()==1 && got->front()==800.f && live.empty());
        full=true;starts=0;expect(surveyRoads({},seven));for(got.reset();!got;got=takeRoads())planner.tick(s+=16);
        expect(starts==7 && *got==std::vector<float>(7,-1.f));full=false;
        expect(surveyRoads({},{{5,0,0},{5,0,0},{5,0,0},{5,0,0},{1,0,0}}));planner.tick(s+=16);planner.tick(s+=2600);
        got=takeRoads();expect(got && *got==std::vector<float>(5,-1.f) && live.empty()); // out of time
        roadsWork=false;shownRouteMetres=-1;vh::runtime.call=before;vh::runtime.exists=beforeExists;
    }

    // Bad drivers. One car ahead on free patrol; seen only once it really does it.
    const Vehicle target{4100,1};const Ped wheel{4101,1};
    BadDrivers bad;ULONGLONG t=1000;
    const auto street=[&](BadDrivers::Habit habit,bool atRed){
        town.clear();town[slCar.a]={};town[slMe.a]={};town[slMe.a].in=slCar.a;
        town[target.a]={{2.f,30.f,0,0}};town[target.a].speed=atRed?0.f:14.f;town[wheel.a]={};town[wheel.a].in=target.a;
        red=atRed;bad.forget();bad.seen={};bad.forced=habit;bad.generation=shift;bad.next=t;lastFleetCar=slCar;lastDrivenCar=target;
        transportCandidates(slMe,{},true);
        bad.tick(slMe,true,shift,true,t);
        expect(bad.car==target && bad.driver==wheel && town[target.a].mission && town[wheel.a].mission && bad.seenDoing(wheel)<0);
    };
    const auto wait=[&](ULONGLONG ms){for(const auto end=t+ms;t<end && bad.car.valid();)bad.tick(slMe,true,shift,true,t+=200);};
    const auto rule=[&]{const int r=bad.seenDoing(wheel);return r<0?std::wstring{}:std::wstring(violations::list[r].code);};
    badDriverLevel=2;
    street(BadDrivers::Speeding,false);wait(3000);expect(rule().empty() && cruiseSet>20.f); // told to, not doing it yet
    town[target.a].speed=26.f;wait(800);town[target.a].speed=14.f;wait(800);expect(rule().empty()); // one short burst is nothing
    town[target.a].speed=20.f;wait(2000);expect(rule()==L"S-102" && bad.reported);
    expect(offenderMark==target && offenderMarkUntil>t+2000 && offenderMarkUntil<=t+5000);
    expect(bad.holds(target) && !bad.holds(slCar));
    bad.next=0;bad.handOver(target);expect(bad.next>GetTickCount64()+20000 && !bad.car.valid() && !town[target.a].mission && rule()==L"S-102"); // the stop takes a normal car over
    street(BadDrivers::Speeding,false);bad.flow=5.f;town[target.a].speed=12.f;wait(3000);expect(rule().empty()); // only pulling away
    street(BadDrivers::RedLight,true);wait(3000);expect(bad.ordered && rule().empty());
    red=false;town[target.a].speed=6.f;town[target.a].at.y+=12.f;wait(400);expect(rule()==L"M-201");
    street(BadDrivers::RedLight,true);wait(1000);red=false;wait(400);expect(!bad.car.valid() && rule().empty()); // it turned green
    street(BadDrivers::Slow,false);town[target.a].speed=3.f;wait(6000);expect(rule()==L"S-107");
    calls[0x61CD95DFD9F4170Full]=calls[TrafficStop::stopHalt]=0;
    street(BadDrivers::Blocking,false);expect(calls[0x61CD95DFD9F4170Full]==1);town[target.a].speed=0.f;red=true;wait(8000);expect(rule().empty()); // only waiting at the lights
    red=false;wait(8000);expect(rule()==L"M-216" && !calls[TrafficStop::stopHalt]);bad.release("test");expect(calls[TrafficStop::stopHalt]==1);
    street(BadDrivers::Weaving,false);
    for(int i=0;i<30;++i){town[target.a].heading=i%2?.06f:-.06f;wait(200);}
    expect(rule()==L"M-218");bad.release("test");expect(steered==0.f && !town[target.a].mission);
    street(BadDrivers::UTurn,false);wait(1000);expect(rule().empty());town[target.a].heading=3.1f;wait(200);expect(rule()==L"M-213");
    // Wrong way: only where the other lane is open, first with the game's own option, and only when it is really there.
    {
        Vector3 to{};town[target.a]={{2.f,30.f,0,0}};
        expect(!BadDrivers::oncomingLane(target,40.f,false,to)); // one-way road
        twoWay=true;expect(BadDrivers::oncomingLane(target,40.f,false,to) && to.x<-2.f && to.y>60.f);
        median=true;expect(!BadDrivers::oncomingLane(target,40.f,false,to));median=false;
        town[target.a].at.x=-4.f;expect(!BadDrivers::oncomingLane(target,40.f,false,to));town[target.a].at.x=2.f; // the data gives its own lane the other way
    }
    calls[0x9A6288581D5D55D0ull]=calls[BadDrivers::steerTo]=0;
    street(BadDrivers::WrongWay,false);bad.leg={-4.f,70.f,0,0};
    wait(2000);expect(rule().empty() && calls[0x9A6288581D5D55D0ull]==1 && !calls[BadDrivers::steerTo]);
    town[target.a].at.x=-4.f;wait(1000);expect(rule().empty()); // over the line for a moment is not it
    wait(1200);expect(rule()==L"M-209" && !bad.straight);
    town[target.a].at.y=60.f;wait(200);expect(bad.legs==2);
    twoWay=false;town[target.a].at=bad.leg;wait(200);expect(!bad.legs && bad.car.valid()); // the road ends: back in line
    bad.release("test");twoWay=true;street(BadDrivers::WrongWay,false);bad.leg={-4.f,70.f,0,0};
    wait(5000);expect(bad.straight && calls[BadDrivers::steerTo]==1);
    wait(12000);expect(!bad.car.valid() && rule().empty()); // it never went over: nothing is claimed
    twoWay=false;
    // Somebody the officer holds is never sent off again.
    street(BadDrivers::Speeding,false);const auto sent=calls[0x62CC82FFB7FEBD6Aull];
    suspect=wheel;bad.release("test");expect(calls[0x62CC82FFB7FEBD6Aull]==sent);suspect={};
    hour=12;expect(!BadDrivers::usable(BadDrivers::NoLights));hour=23;expect(BadDrivers::usable(BadDrivers::NoLights));
    street(BadDrivers::Speeding,false);bad.tick(slMe,true,shift,false,t+=200);expect(!bad.car.valid() && !town[target.a].mission); // a call came in
    street(BadDrivers::Speeding,false);town[target.a].at.y=200.f;wait(400);expect(!bad.car.valid() && bad.next<=t+3000); // nobody saw it: the next one soon
    street(BadDrivers::Speeding,false);town[target.a].speed=26.f;wait(2000);town[target.a].at.y=140.f;wait(400);expect(bad.car.valid());
    town[target.a].at.y=300.f;wait(400);expect(!bad.car.valid() && bad.next>=t+24000);
    // From a parked car, one far off and driving away is no use. One coming closer is.
    street(BadDrivers::Speeding,false);bad.release("test");bad.next=t;town[target.a].at.y=60.f;
    bad.tick(slMe,true,shift,true,t+=3000);expect(!bad.car.valid());
    town[target.a].heading=3.1416f;bad.tick(slMe,true,shift,true,t+=3000);expect(bad.car==target);bad.release("test");
    bad.next=t;town[target.a].at.y=30.f;town[target.a].heading=3.1f;town[slCar.a].speed=10.f;bad.seen={};bad.tick(slMe,true,shift,true,t);expect(!bad.car.valid()); // oncoming
    bad.next=t;town[slCar.a].speed=0.f;bad.tick(slMe,true,shift,true,t);expect(bad.car==target);bad.release("test"); // parked: any direction
    street(BadDrivers::Speeding,false);bad.tick(slMe,false,shift,true,t+=200);expect(!bad.car.valid() && bad.seenDoing(wheel)<0); // off duty
    // A flat tire or a wreck is never made in front of the officer. It is put on a car out of sight and met later.
    {
        const auto traffic=[&](float y,float mySpeed){
            bad.release("test");town.clear();town[slCar.a]={};town[slCar.a].speed=mySpeed;town[slMe.a]={};town[slMe.a].in=slCar.a;
            town[target.a]={{2.f,y,0,0}};town[target.a].speed=14.f;town[wheel.a]={};town[wheel.a].in=target.a;
            red=false;bad.seen={};bad.faults={};bad.nextFault=0;bad.forced=-1;bad.lastFault=BadDrivers::Wreck;bad.next=t+1000000000;
            calls[BadDrivers::burstTire]=calls[PriorityScene::wearDown]=0;lastFleetCar=slCar;lastDrivenCar=target;
        };
        const auto step=[&]{bad.tick(slMe,true,shift,true,t+=2500);};
        hour=12;badDriverLevel=2;
        traffic(100.f,10.f);unseen=false;step();expect(!calls[BadDrivers::burstTire]); // the officer would see it pop
        traffic(30.f,10.f);unseen=true;step();expect(!calls[BadDrivers::burstTire]); // too close
        traffic(100.f,0.f);step();expect(!calls[BadDrivers::burstTire]); // driving away from a parked officer
        traffic(-100.f,0.f);step();expect(calls[BadDrivers::burstTire]==1); // on its way to one
        traffic(100.f,10.f);step();expect(calls[BadDrivers::burstTire]==1 && !bad.car.valid() && !town[target.a].mission && rule().empty());
        town[target.a].at.y=40.f;step();expect(!bad.car.valid()); // round the corner still
        town[target.a].at.y=90.f;unseen=false;step();expect(!bad.car.valid());
        town[target.a].at.y=50.f;step();expect(bad.car==target && town[target.a].mission && rule().empty() && calls[BadDrivers::burstTire]==1);
        wait(2600);expect(rule()==L"E-305" && offenderMark==target && calls[BadDrivers::burstTire]==1);
        bad.seen={};bad.release("test");town[target.a].at.y=100.f;unseen=true;bad.nextFault=0;step();
        expect(calls[BadDrivers::burstTire]==1 && calls[PriorityScene::wearDown]==1); // not two flat tires in a row
        traffic(100.f,10.f);step();unseen=false;tireWhole=true;town[target.a].at.y=50.f;step();expect(!bad.car.valid() && !bad.faults[0].car.valid() && !bad.faults[1].car.valid());tireWhole=false;
        // Stopped while another offender has the message: it still counts as seen.
        traffic(100.f,10.f);unseen=true;step();expect(rule().empty());bad.handOver(target);expect(rule()==L"E-305" && !bad.faults[0].car.valid() && !bad.faults[1].car.valid());
        traffic(100.f,10.f);unseen=true;step();tireWhole=true;bad.handOver(target);expect(rule().empty());tireWhole=false;
        // Lamps switched off at night are no fault once it is day.
        traffic(100.f,10.f);unseen=true;hour=23;bad.faults[0]={target,BadDrivers::NoLights,t};hour=12;unseen=false;town[target.a].at.y=50.f;step();expect(!bad.car.valid() && !bad.faults[0].car.valid());
        traffic(100.f,10.f);unseen=true;step();town[wheel.a].in=0;unseen=false;town[target.a].at.y=50.f;step();expect(!bad.car.valid()); // the driver left it
        traffic(100.f,10.f);town[target.a].speed=14.f;unseen=false;hour=23;
        for(auto before=BadDrivers::HabitCount;t%7777!=0;before=bad.habit){
            bad.release("test");town[target.a].at.y=30.f;town[target.a].heading=0;bad.seen={};bad.faults={};bad.nextFault=t+1000000;bad.next=t;step();
            expect(bad.car==target && !BadDrivers::isFault(bad.habit) && bad.habit!=before);
            if(++calls[1]>=60)break;
        }
        bad.release("test");bad.faults={};bad.next=t;hour=12;
    }
    badDriverLevel=0;bad.next=0;bad.tick(slMe,true,shift,true,t+=100000);expect(!bad.car.valid());badDriverLevel=2;

    story.update({},shift,slMe);sync(false,nullptr,{});
    vh::runtime.call=keepCall;vh::runtime.exists=keepExists;vh::runtime.spawnPed=keepPed;vh::runtime.spawn=keepCar;
    evidenceDesk.clear();evidenceDesk.forced=keepForced;player=keepPlayer;stage=keepStage;suspect=keepSuspect;
    lastFleetCar=keepFleetCar;lastDrivenCar=keepDriven;transportCandidates(player,officerPosition,true);
    puts("Street life: six story calls, assists, street robbery and eleven kinds of bad drivers passed.");
}
