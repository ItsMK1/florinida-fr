// The AI partner (patrol/partner.inc) and what patrol backup does at a quiet scene (patrol/scene-watch.inc).
// Local native mock with its own small world, simulated only.
{
    static const Ped apMe{1201,1},apCop{1202,1},apHeld{1203,1},apGunman{1204,1},apMade{1205,1},apOther{1206,1};
    static const Vehicle apCar{1211,1},apUnitCar{1212,1};
    struct ApOrder {uint64_t what,who,target;};
    static std::vector<ApOrder> apOrders;
    static std::map<uint64_t,Vector3> apAt;
    static std::map<uint64_t,int> apSeat; // who sits in apCar
    static uint64_t apDead,apShooter,apFull;
    static float apSpeed;
    static bool apSeen,apBlocked;
    static Vector3 apGoal;
    apOrders.clear();apAt.clear();apSeat.clear();apDead=apShooter=apFull=0;apSpeed=0;apSeen=apBlocked=false;apGoal={};
    static constexpr uint64_t goTo=0x14F2E77D95F8EDBAull,walkTo=0x8705C177A43BB734ull,face=0xEEACAC53A52DC2BFull,pause=0x4F356FBD18C5D992ull,
        fight=0xF8453B7B0E991B7Bull,leaveCar=0x5B6F41FD2C24319Eull,intoCar=0x61E3F9C208A4F29Dull,moved=0x53E25C7ADC65CCAEull,wander=0xD8B095E444631F88ull;
    const auto apCall=vh::runtime.call;const auto apExists=vh::runtime.exists;const auto apSpawn=vh::runtime.spawnPed;
    const auto apFloor=standFloor;const auto apPeds=incidentPeds;const auto apStops=otherStops;const auto apWaiting=waitingPrisoners;
    const auto apStage=std::exchange(stage,Custody::None);const auto apSuspect=std::exchange(suspect,Ped{});const auto apOfficer=std::exchange(officer,Ped{});
    const auto apDriver=std::exchange(trafficStop.driver,Ped{});const auto apTraffic=trafficLocator;const auto apBuffalo=buffaloLocator;
    const bool apOnline=std::exchange(online,true);const auto apDesired=desired;desired.duty=true;
    incidentPeds={};otherStops.clear();waitingPrisoners.clear();trafficLocator={};buffaloLocator={};Responders::shots={};
    vh::runtime.exists=[](uint64_t)->BOOL{return TRUE;};
    vh::runtime.spawnPed=[](uint64_t,Vector3 spot,float,Ped* made)->BOOL{*made=apMade;apAt[apMade.a]=spot;return TRUE;};
    standFloor=[](gps::Position at,float& z){z=at.z>-5.f?0.f:-20.f;return true;};
    vh::runtime.call=[]()->uint64_t*{
        std::fill(std::begin(ret),std::end(ret),0);
        const auto who=args.empty()?0:args[0];
        auto give=[](const auto& v){std::memcpy(ret,&v,sizeof v);};
        auto log=[&](uint64_t target){apOrders.push_back({current,who,target});};
        switch(current){
            case 0xD1F0E9882BD42914ull:ret[0]=who && apAt.count(who);break; // DOES_ENTITY_EXIST
            case 0x7736AFC7CCE82124ull:case 0x18AFB44582A4E077ull:ret[0]=who==apDead && who;break;
            case 0x4C80A64DFE011982ull:ret[0]=!apSeat.count(who);break; // on foot
            case 0xE5D157829F6B52FEull:if(apSeat.count(who))give(apCar);break;
            case 0x6C660BB25792A0F9ull:give(apAt[apSeat.count(who)?apCar.a:who]);break;
            case 0x4F1ED7B7E7660CD7ull:{Vector3 o{};std::memcpy(&o,&args.at(2),sizeof o);const auto p=apAt[apSeat.count(who)?apCar.a:who];
                give(Vector3{p.x+o.x,p.y+o.y,p.z+o.z,0});break;}
            case 0x8F49AC9944BF22DDull:for(const auto& [p,s]:apSeat)if(who==apCar.a && s==int(args.at(2)))give(Ped{p,1});break;
            case 0x355B131B1FAD3E4Eull:{const int s=int(args.at(2));ret[0]=!(apFull && s==0) &&
                std::none_of(apSeat.begin(),apSeat.end(),[&](const auto& e){return e.second==s;});break;}
            case 0xEA19D1F9563AA0E3ull:ret[0]=3;break;
            case 0x5ACC207E04945AEFull:if(who==apCar.a)give(apSpeed);break;
            case 0xD2DC5E5303200848ull:ret[0]=1;break; // clear line of sight
            case 0x6DEF2C9A2589560Cull:ret[0]=who==apCar.a?0x77ull:agency::current().male;break;
            case 0x622A2E49ED7C4747ull:case 0x805BFB3500369134ull:ret[0]=1;break; // model loaded, clothes shown
            case 0x6471F11FF69D8A77ull:give(apMe);break;
            case 0xBC7CEFEA7DA35C12ull:ret[0]=apBlocked;break;
            case 0x05D67639D16BE4A0ull:ret[0]=apSeen;break;
            case Responders::pedShooting:ret[0]=who==apShooter && who;break;
            case Responders::pedArmed:ret[0]=who==apGunman.a || who==apCop.a;break;
            case custodyTaskStatus:ret[0]=7;break; // no scripted task running
            case Responders::pedInCombat:ret[0]=1;break;
            case 0x066C9A3A33F10EBFull:{Ped p{};std::memcpy(&p,reinterpret_cast<void*>(who),sizeof p);
                apOrders.push_back({current,p.a,0});apAt.erase(p.a);apSeat.erase(p.a);break;} // deleted
            case 0xE9D4698BB68E2D07ull:{Ped p{};std::memcpy(&p,reinterpret_cast<void*>(who),sizeof p);apOrders.push_back({current,p.a,0});break;} // handed back
            case walkTo:std::memcpy(&apGoal,&args.at(2),sizeof apGoal);log(0);break;
            case moved:{Vector3 to{};std::memcpy(&to,&args.at(2),sizeof to);apAt[who]=to;log(0);break;}
            case intoCar:apSeat[who]=int(args.at(4));log(args.at(2));break;
            case goTo:case face:case fight:case Partner::enterCar:case leaveCar:log(args.at(2));break;
            case pause:case wander:case Partner::stand:log(0);break;
            default:break;
        }
        return ret;
    };
    const auto count=[&](uint64_t what,Ped who){return std::count_if(apOrders.begin(),apOrders.end(),[&](const ApOrder& o){return o.what==what && o.who==who.a;});};
    const auto told=[&](std::wstring_view text){std::lock_guard<std::mutex> lock(gate);
        return std::any_of(sceneNotices.begin(),sceneNotices.end(),[&](const std::wstring& n){return n.find(text)!=std::wstring::npos;});};
    ULONGLONG apNow=GetTickCount64();
    Partner mate;
    const auto steps=[&](int n,ULONGLONG each=250){for(int i=0;i<n;++i){apNow+=each;mate.tick(apMe,true,shift,apNow);}};
    const auto join=[&](Vector3 at){ // a partner already on duty, standing at a place
        mate.self={};mate.watch={};mate=Partner{};mate.self.crew=apCop;mate.handler=apMe;mate.generation=shift;mate.lastTick=mate.movingAt=apNow;
        apAt[apCop.a]=at;mate.lastAt=at;apOrders.clear();
    };
    const auto leave=[&]{mate.end("test");apSeat.clear();apOrders.clear();};

    // Call: one officer of the department, beside the player on real ground. A second press dismisses, it never adds another.
    apAt[apMe.a]={0,0,1.f,0};apAt[apCar.a]={4.f,0,.5f,0};
    apBlocked=true;expect(mate.toggle(apMe,shift)==L"No clear spot beside you. Move and try again." && !mate.out());apBlocked=false;
    expect(mate.toggle(apMe,shift)==L"Your partner is with you." && mate.self.crew==apMade && std::abs(apAt[apMade.a].z-.1f)<.01f && distance(apAt[apMade.a],apAt[apMe.a])<4.f);
    expect(partnerOut);apOrders.clear();
    expect(mate.toggle(apMe,shift)==L"Partner dismissed." && !mate.out() && !partnerOut && count(0xE9D4698BB68E2D07ull,apMade)==1 && !count(0x066C9A3A33F10EBFull,apMade));
    // From the driver's seat there is nowhere to join.
    apSeat[apMe.a]=-1;expect(mate.toggle(apMe,shift)==L"Step out of the car first." && !mate.out());apSeat.clear();

    // On foot: follow from a distance, stand still when near.
    join({0,-9.f,1.f,0});steps(1);expect(count(goTo,apCop)==1 && apOrders.back().target==apMe.a);
    apAt[apCop.a]={0,-2.f,1.f,0};apOrders.clear();steps(8);expect(!count(goTo,apCop) && count(Partner::stand,apCop)>=1);

    // A frozen person: walk to them, then face them. No order ever goes to the person.
    apAt[apHeld.a]={8.f,0,1.f,0};otherStops.push_back({apHeld,apMe});apOrders.clear();
    steps(1);expect(count(goTo,apCop)==1 && apOrders.back().target==apHeld.a);
    apAt[apCop.a]={5.f,0,1.f,0};steps(14);expect(count(face,apCop)>=1 && apOrders.back().target==apHeld.a);
    expect(std::none_of(apOrders.begin(),apOrders.end(),[](const ApOrder& o){return o.who==apHeld.a;}));
    otherStops.clear();apAt[apCop.a]={0,-2.f,1.f,0};apOrders.clear();steps(8);expect(!count(face,apCop) && count(Partner::stand,apCop)>=1);

    // Shooting back: a gun in hand is not enough, one shot at somebody nearby is.
    incidentPeds[0]=apGunman;apAt[apGunman.a]={15.f,0,1.f,0};apOrders.clear();
    steps(12);expect(!count(fight,apCop));
    mate.nextFire=apNow+5000;apShooter=apGunman.a;steps(1,10);apShooter=0;mate.nextFire=0;steps(2); // the shot shows for one frame, between two checks
    
    expect(count(fight,apCop)==1 && mate.doing==Partner::Doing::Fighting);
    steps(85);expect(mate.doing!=Partner::Doing::Fighting && count(fight,apCop)==1); // no shot for 15 s: over
    // Someone frozen is never fired at, whatever they did before.
    otherStops.push_back({apGunman,apMe});apOrders.clear();apShooter=apGunman.a;steps(4);apShooter=0;expect(!count(fight,apCop));
    otherStops.clear();incidentPeds={};apAt.erase(apGunman.a);Responders::shots={};leave();

    // The front passenger seat only, and only of the car the player drives.
    join({0,-2.f,1.f,0});apSeat[apMe.a]=-1;
    steps(1);expect(count(Partner::enterCar,apCop)==1 && apOrders.back().target==apCar.a);
    steps(20);expect(count(Partner::enterCar,apCop)==1); // not repeated every tick
    apSeat[apCop.a]=0;steps(2);expect(mate.doing==Partner::Doing::Riding && mate.toggle(apMe,shift)==L"Let your partner out of the car first." && mate.out());
    // The player gets out: so do they, once the car has stopped.
    apSeat.erase(apMe.a);apAt[apMe.a]={3.f,0,1.f,0};apSpeed=5.f;apOrders.clear();steps(2);expect(!count(leaveCar,apCop));
    apSpeed=0;steps(3);expect(count(leaveCar,apCop)==1);
    apSeat.erase(apCop.a);steps(1);expect(mate.doing==Partner::Doing::Following);
    // Front seat taken: they wait, and the player hears it once.
    leave();join({0,-2.f,1.f,0});apFull=1;apSeat[apMe.a]=-1;{std::lock_guard<std::mutex> lock(gate);sceneNotices.clear();}
    steps(20);expect(!count(Partner::enterCar,apCop) && !count(intoCar,apCop) && told(L"front seat is taken"));
    {std::lock_guard<std::mutex> lock(gate);expect(sceneNotices.size()==1);}
    apFull=0;
    // A prisoner held in the front seat keeps it, even while it reads as free.
    waitingPrisoners.push_back({apHeld,apMe});waitingPrisoners.back().car=apCar;waitingPrisoners.back().seat=0;apOrders.clear();
    steps(8);expect(!count(Partner::enterCar,apCop));waitingPrisoners.clear();
    // A blocked door: seated directly after 12 s beside the car, never from further away.
    apAt[apCop.a]={0,-20.f,1.f,0};apOrders.clear();steps(64);expect(!count(intoCar,apCop));
    apAt[apCop.a]={1.f,0,1.f,0};steps(4);expect(count(intoCar,apCop)==1 && apSeat[apCop.a]==0);
    leave();
    // The dog leaves the front seat to a partner on duty.
    aiPartner.self.crew=apCop;expect(partnerFront() && partnerPed(apCop) && serviceCrew(apCop));aiPartner.self={};expect(!partnerFront() && !serviceCrew(apCop));

    // Left behind: moved once, only out of sight, to a clear place near the player.
    apAt[apMe.a]={0,0,1.f,0};join({0,-80.f,1.f,0});apSeen=true;steps(12);expect(!count(moved,apCop));
    apSeen=false;steps(1);expect(count(moved,apCop)==1 && distance(apAt[apCop.a],apAt[apMe.a])<20.f);
    apAt[apCop.a]={0,-80.f,1.f,0};steps(40);expect(count(moved,apCop)==1); // not again within a minute
    leave();join({0,-30.f,1.f,0});steps(4);expect(!count(moved,apCop)); // 30 m away and only just stopped: they walk
    leave();

    // The pause menu stops the script for a while: nobody is moved or seated for that time.
    join({0,-40.f,1.f,0});steps(2);apNow+=600000;steps(2);expect(!count(moved,apCop) && mate.out());
    // The player's character missing for a moment keeps them. Another character, death or going off duty does not.
    mate.tick({},true,shift,apNow+=250);expect(mate.out());
    const auto ends=[&](Ped me,bool duty,unsigned gen){join({0,-2.f,1.f,0});mate.tick(me,duty,gen,apNow+=250);const bool gone=!mate.out();
        const bool freed=count(0xE9D4698BB68E2D07ull,apCop)==1;mate=Partner{};return gone && freed;};
    apAt[apOther.a]={1.f,0,1.f,0};
    expect(ends(apOther,true,shift));expect(ends(apMe,false,shift));expect(ends(apMe,true,shift+1));
    apDead=apMe.a;expect(ends(apMe,true,shift));
    apDead=apCop.a;{std::lock_guard<std::mutex> lock(gate);sceneNotices.clear();}expect(ends(apMe,true,shift) && told(L"partner is down"));apDead=0;
    // Off duty while riding: never left behind in the player's car.
    join({0,-2.f,1.f,0});apSeat[apMe.a]=-1;apSeat[apCop.a]=0;mate.tick(apMe,false,shift,apNow+=250);
    expect(!mate.out() && count(0x066C9A3A33F10EBFull,apCop)==1);apSeat.clear();mate=Partner{};

    // Patrol backup at a quiet scene. A held person is watched by one officer, the other takes a post by the scene.
    {
        apAt[apMe.a]={0,-5.f,1.f,0};apAt[apCop.a]={12.f,0,1.f,0};apAt[apOther.a]={-12.f,0,1.f,0};apAt[apUnitCar.a]={20.f,20.f,1.f,0};apAt[apHeld.a]={3.f,0,1.f,0};
        Responders post;while(post.units.size()<2)post.units.emplace_back();
        const Ped crews[2]{apCop,apOther};
        for(int i=0;i<2;++i){auto& u=post.units[size_t(i)];u={};u.kind=0;u.car=apUnitCar;u.crew=crews[i];u.phase=Responders::Phase::Working;u.scene={0,0,0,0};u.shiftId=shift;}
        otherStops.push_back({apHeld,apMe});apOrders.clear();
        for(int i=0;i<2;++i)post.work(post.units[size_t(i)],Action::RequestGround,apMe);
        expect(post.units[0].minding==apHeld && post.units[1].minding!=apHeld);
        expect(std::none_of(apOrders.begin(),apOrders.end(),[](const ApOrder& o){return o.who==apHeld.a;}));
        expect(count(walkTo,apOther)==1 && std::abs(std::hypot(apGoal.x,apGoal.y)-SceneWatch::ring)<.1f && apGoal.x<0);
        // Arrived: they stand there instead of walking on. Two officers never share a post.
        otherStops.clear();apAt[apOther.a]=apGoal;const auto first=apGoal;apOrders.clear();
        post.work(post.units[1],Action::RequestGround,apMe);expect(!count(walkTo,apOther) && count(pause,apOther)==1);
        apAt[apCop.a]=first;post.units[0].watch={};post.units[0].minding={};post.work(post.units[0],Action::RequestGround,apMe);
        expect(count(walkTo,apCop)==1 && distance(apGoal,first)>=4.f);
        // Nowhere clear, or no ground there: hold where they are.
        apBlocked=true;post.units[0].watch={};apOrders.clear();post.work(post.units[0],Action::RequestGround,apMe);
        expect(!count(walkTo,apCop) && count(pause,apCop)==1);apBlocked=false;
        for(auto& u:post.units)u={};
    }
    incidentPeds=apPeds;otherStops=apStops;waitingPrisoners=apWaiting;stage=apStage;suspect=apSuspect;officer=apOfficer;trafficStop.driver=apDriver;
    trafficLocator=apTraffic;buffaloLocator=apBuffalo;online=apOnline;desired=apDesired;standFloor=apFloor;Responders::shots={};partnerOut=false;
    vh::runtime.call=apCall;vh::runtime.exists=apExists;vh::runtime.spawnPed=apSpawn;
    puts("AI partner: call, follow, cover, shoot back, front seat, catch up and cleanup passed. Backup watches held people and takes posts.");
}
