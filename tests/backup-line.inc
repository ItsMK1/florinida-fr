// Backup in a pursuit: the first car chases, the others follow the one in front. Local native mock, simulated only.
{
    using R=Responders;
    static const Ped blMe{1100,1},blSuspect{1101,1},blCrew[3]{{1111,1},{1112,1},{1113,1}};
    static const Vehicle blTarget{1102,1},blCars[3]{{1121,1},{1122,1},{1123,1}};
    static float blAt[3]{-30.f,-60.f,-90.f};static float blSpeed=20.f;static uint64_t blStill=0; // the car that is wedged
    static std::vector<std::pair<uint64_t,uint64_t>> blOrders; // crew, car followed (0: native chase)
    const auto blCall=vh::runtime.call;const auto blExists=vh::runtime.exists;
    const auto blPeds=incidentPeds;const auto blLocator=buffaloLocator;const auto blTraffic=trafficLocator;const auto blStage=std::exchange(stage,Custody::None);
    vh::runtime.exists=[](uint64_t)->BOOL{return TRUE;};
    vh::runtime.call=[]()->uint64_t*{
        std::fill(std::begin(ret),std::end(ret),0);
        const auto who=args.empty()?0:args[0];
        switch(current){
            case 0xD1F0E9882BD42914ull:ret[0]=1;break; // DOES_ENTITY_EXIST
            case 0x6C660BB25792A0F9ull:{Vector3 p{};for(int i=0;i<3;++i)if(who==blCars[i].a || who==blCrew[i].a)p.y=blAt[i];std::memcpy(ret,&p,sizeof p);break;}
            case 0x8F49AC9944BF22DDull:{Entity e{};if(who==blTarget.a)e=blSuspect;for(int i=0;i<3;++i)if(who==blCars[i].a)e=blCrew[i];std::memcpy(ret,&e,sizeof e);break;}
            case 0x5ACC207E04945AEFull:{const float v=who==blStill?0.f:blSpeed;std::memcpy(ret,&v,sizeof v);break;}
            case R::groundChase:blOrders.push_back({who,0});break;
            case R::followVehicle:blOrders.push_back({who,args.at(4)});break;
            default:break;
        }
        return ret;
    };
    incidentPeds={};incidentPeds[0]=blSuspect;trafficLocator={};
    ULONGLONG blNow=GetTickCount64();buffaloLocator.start(blSuspect,blTarget,blNow);
    expect(R::groundPursuit(blMe).driver==blSuspect);
    Responders line;while(line.units.size()<5)line.units.emplace_back();
    R::Unit* cars[3]{&line.units[0],&line.units[4],nullptr};line.units.emplace_back();cars[2]=&line.units[5];
    for(int i=0;i<3;++i){cars[i]->kind=0;cars[i]->car=blCars[i];cars[i]->crew=blCrew[i];cars[i]->phase=R::Phase::EnRoute;}
    const auto run=[&](ULONGLONG ms){blOrders.clear();blNow+=ms;for(auto* u:cars)if(u->car.valid())expect(line.pursueDriver(*u,blMe,blNow));};
    using Order=std::pair<uint64_t,uint64_t>;
    run(0);
    expect(blOrders==std::vector<Order>{{blCrew[0].a,0},{blCrew[1].a,blCars[0].a},{blCrew[2].a,blCars[1].a}});
    const auto checks=[&]{for(auto* u:cars)u->chaseCheck=blNow+60000;}; // the native chase task is not simulated
    checks();run(1100);expect(blOrders.empty()); // settled: no order is repeated
    // A small overtake changes nothing. A clear one swaps the order, and nobody follows in a circle.
    checks();blAt[1]=-22.f;run(1100);expect(blOrders.empty());
    checks();blAt[1]=-10.f;run(1100);run(1100);
    expect(!cars[1]->ahead.valid() && cars[0]->ahead==blCars[1] && !cars[1]->followingVehicle);
    // Now the follower is in front: the car it follows may not follow it back, directly or through a third car.
    {const auto kept=blAt[1];blAt[1]=-55.f;for(auto* u:cars)u->movedAt=blNow;
    expect(cars[0]->ahead==blCars[1] && !line.lineAhead(*cars[1],blTarget,blNow).valid());
    const auto third=std::exchange(cars[2]->ahead,blCars[0]);blAt[2]=-20.f;
    expect(!line.lineAhead(*cars[1],blTarget,blNow).valid());
    cars[0]->ahead={};cars[2]->ahead={};expect(line.lineAhead(*cars[1],blTarget,blNow)==blCars[0]);
    cars[0]->movedAt=blNow-5000;expect(line.lineAhead(*cars[1],blTarget,blNow)==blCars[2]); // one that stands still is skipped
    cars[0]->movedAt=blNow;cars[0]->ahead=blCars[1];cars[2]->ahead=third;blAt[1]=kept;blAt[2]=-90.f;}
    // The first car drops out: the next one takes over the chase.
    checks();cars[1]->phase=R::Phase::Working;blNow+=1100;blOrders.clear();
    expect(line.pursueDriver(*cars[0],blMe,blNow) && blOrders==std::vector<Order>{{blCrew[0].a,0}} && !cars[0]->ahead.valid());
    // A follower that gets stuck far behind leaves the line and chases by itself.
    cars[1]->car={};checks();run(1100);checks();expect(cars[2]->ahead==blCars[0]);
    cars[2]->lastProgress=blNow-6000;blStill=blCars[2].a;blOrders.clear();
    expect(line.pursueDriver(*cars[2],blMe,blNow) && blOrders==std::vector<Order>{{blCrew[2].a,0}} && !cars[2]->ahead.valid());
    checks();blStill=0;run(1100);checks();expect(!cars[2]->ahead.valid()); // and does not rejoin at once
    run(9500);expect(cars[2]->ahead==blCars[0]);
    // A wedged first car stays out of the line, although its own stuck orders look like progress.
    blAt[0]=-60.f;blStill=blCars[0].a;for(int i=0;i<4;++i){checks();run(1100);}
    for(int i=0;i<12;++i){checks();run(1100);expect(!cars[2]->ahead.valid());}
    blStill=0;checks();run(1100);checks();run(1100);expect(cars[2]->ahead==blCars[0]);
    // A car that rejoins between two others is followed again by the one behind it.
    *cars[1]=R::Unit{};cars[1]->car=blCars[1];cars[1]->crew=blCrew[1];cars[1]->phase=R::Phase::EnRoute;
    blAt[0]=-30.f;blAt[1]=-60.f;blAt[2]=-90.f;checks();run(1100);checks();run(1100);
    expect(cars[1]->ahead==blCars[0] && cars[2]->ahead==blCars[1]);
    for(auto* u:cars)*u={}; // nothing of the mock is left for the destructor
    incidentPeds=blPeds;buffaloLocator=blLocator;trafficLocator=blTraffic;stage=blStage;
    vh::runtime.call=blCall;vh::runtime.exists=blExists;
    puts("Backup line: order, overtakes, no circles, take-over and stuck cars passed.");
}
