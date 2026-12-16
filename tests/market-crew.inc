{
    const auto savedNative=vh::runtime.call;
    {
        PriorityScene robbery;
        auto oldBlock=padBlocker;bool oldOccupied=padOccupied;
        const auto oldInterior=interior;
        padBlocker={};padOccupied=false;interior=0;
        Vector3 road{};float heading=0;
        constexpr Vector3 farAway{-2050.f,-5340.f,6.f,0};
        static_assert(std::size(PriorityScene::marketBays)==3);
        for(unsigned i=0;i<3;++i){
            robbery.assignment=i;robbery.carTries=1;padBlocker={};
            const auto& bay=PriorityScene::marketBays[i];
            expect(robbery.marketParkingClear(farAway,road,heading));
            expect(distance(road,bay.point)<.001f && heading==bay.heading);
            const auto next=PriorityScene::marketBays[(i+1)%3].point;
            expect(robbery.marketParkingClear(bay.point,road,heading) && distance(road,next)<.001f);
            robbery.carTries=2;
            expect(robbery.marketParkingClear(farAway,road,heading) && distance(road,next)<.001f);
            robbery.carTries=1;
            padBlocker={bay.point.x-std::sin(bay.heading)*2.f,bay.point.y+std::cos(bay.heading)*2.f,bay.point.z,0};
            expect(robbery.marketParkingClear(farAway,road,heading) && distance(road,next)<.001f);
        }
        padOccupied=true;
        expect(!robbery.marketParkingClear(farAway,road,heading));
        padBlocker=oldBlock;padOccupied=oldOccupied;interior=oldInterior;
    }
    static Ped seats[4];
    static unsigned enters,missions;
    vh::runtime.call=[]()->uint64_t*{
        if(current==0x8F49AC9944BF22DDull || current==0x355B131B1FAD3E4Eull){
            const int n=int(args[2])+1;expect(n>=0 && n<4);
            if(current==0x8F49AC9944BF22DDull)memcpy(ret,&seats[n],sizeof(Ped));
            else ret[0]=!seats[n].valid();
            return ret;
        }
        if(current==0xB92F63573DF1AF55ull){
            const auto n=int(args[5])+1;
            expect(n>=0 && n<4 && !(enters&(1u<<n)));
            enters|=1u<<n;
            return ret;
        }
        if(current==0x0EA29A856BABAD72ull || current==0x10C943219A6BD81Full){
            expect(args[0]==seats[0].a && args[2]==car.a);
            ++missions;return ret;
        }
        return call();
    };
    {
        const auto savedDispatch=desired;
        const auto savedCar=vh::runtime.spawn;
        const auto savedPed=vh::runtime.spawnPed;
        const auto savedCall=vh::runtime.call;
        const auto savedVehicle=incidentVehicle;
        const auto savedPeds=incidentPeds;
        static Vector3 bayCar{},bayDriver{};
        static float bayAngle;
        static unsigned vehicles,drivers;
        static bool driverReady=true,acceptSeat=true;
        static decltype(vh::runtime.call) base;
        base=savedCall;
        vh::runtime.spawn=[](uint64_t,Vector3 at,float angle,Vehicle* out)->BOOL{
            ++vehicles;bayCar=at;bayAngle=angle;*out=car;return TRUE;
        };
        vh::runtime.spawnPed=[](uint64_t,Vector3 at,float,Ped* out)->BOOL{
            if(!driverReady)return FALSE;
            ++drivers;bayDriver=at;*out=unitDriver;return TRUE;
        };
        vh::runtime.call=[]()->uint64_t*{
            if(current==0x6C660BB25792A0F9ull && (args[0]==car.a || args[0]==unitDriver.a)){
                auto at=args[0]==car.a?bayCar:bayDriver;
                memcpy(ret,&at,sizeof(at));return ret;
            }
            if(current==0x4F1ED7B7E7660CD7ull){
                auto side=bayCar;side.x-=2*std::cos(bayAngle);side.y-=2*std::sin(bayAngle);
                memcpy(ret,&side,sizeof(side));return ret;
            }
            if(current==patrol::blockAmbientEvents && args[0]==unitDriver.a){
                expect(args[0]==unitDriver.a && args[2]);return ret;
            }
            if(current==0x61E3F9C208A4F29Dull){
                expect(args[0]==unitDriver.a && args[2]==car.a && int(args[4])==-1);
                if(acceptSeat)seats[0]=unitDriver;
                return ret;
            }
            if(current==0x066C9A3A33F10EBFull){
                expect(*reinterpret_cast<Ped*>(args[0])==unitDriver);
                return ret;
            }
            return base();
        };
        for(unsigned i=0;i<3;++i){
            PriorityScene shop;
            shop.call=townStopById("KL-ALARM");shop.generation=shift;shop.assignment=i+1;
            desired={true,shop.call->id,shop.call->destination,true,shop.assignment,false,0,3};
            shop.marketCrew=true;shop.insideCrew=3;shop.actorCount=3;shop.storePlan=1;
            std::fill(std::begin(seats),std::end(seats),Ped{});
            vehicles=drivers=0;
            expect(shop.stageMarketCar({-2050.f,-5340.f,6.f,0}));
            const auto& expected=PriorityScene::marketBays[(i+1)%3];
            expect(vehicles==1 && drivers==1 && distance(bayCar,expected.point)<.001f && bayAngle==expected.heading);
            expect(shop.driverWaiting && shop.actorCount==4 && incidentPeds[3]==unitDriver && seats[0]==unitDriver);
        }
        // Use the dispatch update, with no interior available. The driver
        // should already be seated before the robber placement radius.
        {
            const auto* key=L"FFR_TEST_GETAWAY";
            const auto oldTest=PriorityScene::requireMarketCar();
            expect(SetEnvironmentVariableW(key,L"1"));
            const auto* marketCall=townStopById("KL-ALARM");
            desired={true,marketCall->id,marketCall->destination,true,17,false,0,2};
            PriorityScene shop;
            incidentVehicle={};incidentPeds={};seats[0]={};
            vehicles=drivers=0;
            const auto oldOfficer=officerPosition;
            // Test 13 boundaries, each 0.5 m either side of the radius.
            const auto approach=[&](float metres){
                officerPosition=PriorityScene::storefront;officerPosition.y-=metres;
                shop.update(desired,shift,player);
            };
            approach(PriorityScene::getawayStreamRadius+.5f);
            expect(shop.storePlan==1 && shop.waitingDriverPlan() && !shop.modelsRequested && !shop.shopStreamReached);
            approach(PriorityScene::getawayStreamRadius-.5f);
            expect(shop.modelsRequested && shop.shopStreamReached && !vehicles && !drivers);
            approach(PriorityScene::getawaySpawnRadius+.5f);
            expect(!vehicles && !drivers && !shop.earlyCarTries);
            approach(PriorityScene::getawaySpawnRadius-.5f);
            expect(vehicles==1 && drivers==1 && shop.driverWaiting && !shop.started && !shop.shopPlacementReached);
            expect(!incidentPeds[0].valid() && !incidentPeds[1].valid() && seats[0]==unitDriver);
            approach(PriorityScene::getawayCrewRadius+.5f);
            expect(!shop.started && shop.stageMarketCar(officerPosition));
            expect(vehicles==1 && drivers==1 && shop.actorCount==3 && !shop.boardingUntil);
            expect(!shop.carTries && shop.earlyCarTries==1);
            // A blocked forecourt before the interior loads must not
            // consume the normal standoff fallback attempts.
            marketBaysOccupied=true;
            PriorityScene waiting;
            waiting.call=shop.call;waiting.generation=shift;waiting.assignment=shop.assignment;
            waiting.marketCrew=true;waiting.insideCrew=2;waiting.actorCount=2;waiting.storePlan=1;
            for(unsigned i=0;i<PriorityScene::maxCarTries;++i){
                waiting.nextCarStage=0;
                waiting.update(desired,shift,player);
            }
            expect(waiting.earlyCarTries==PriorityScene::maxCarTries && !waiting.carTries && waiting.storePlan==1);
            marketBaysOccupied=false;
            // Crew placement starts at 175 m for this plan. Refuse any actor
            // spawn so the boundary is observed without changing the scene.
            driverReady=false;
            expect(!shop.retry && !shop.shopPlacementReached);
            approach(PriorityScene::getawayCrewRadius-.5f);
            expect(shop.shopPlacementReached && shop.retry && !shop.started && vehicles==1 && shop.storePlan==1);
            driverReady=true;
            // Load the surveyed floor on the next tick of the SAME approach.
            // Exercise dispatch through passenger orders, including the early driver.
            const auto priorActors=createdActors;
            const auto priorInterior=interior;
            const bool priorWalk=noWalkablePoint,priorOutside=officerOutside;
            const auto driverSpawn=vh::runtime.spawnPed;
            vh::runtime.spawnPed=savedPed;
            interior=17;noWalkablePoint=false;officerOutside=true;
            createdActors.clear();enters=missions=0;
            shop.retry=0;
            approach(174.f);
            expect(shop.started && createdActors.size()==2 && shop.driverWaiting && seats[0]==unitDriver);
            expect(shop.crewActive(0) && shop.crewActive(1) && shop.crewActive(2));
            expect(vehicles==1 && drivers==1 && !shop.shopContact && !enters);
            approach(110.5f);
            expect(!shop.shopContact && !enters && !missions);
            approach(109.5f);
            expect(shop.shopContact && shop.boardingUntil && enters==6 && !missions);
            seats[1]=incidentPeds[0];seats[2]=incidentPeds[1];
            approach(109.f);
            expect(shop.driveIssued && shop.flight.getaway && missions==1 && vehicles==1 && drivers==1);
            puts("24/7 continuous approach passed. Driver seated at 249.5 m, crew placed at 174 m, both called to board at 109.5 m, departure after seat confirmation.");
            seats[1]=seats[2]={};
            vh::runtime.spawnPed=driverSpawn;createdActors=priorActors;
            interior=priorInterior;noWalkablePoint=priorWalk;officerOutside=priorOutside;
            officerPosition=oldOfficer;
            expect(SetEnvironmentVariableW(key,oldTest?L"1":nullptr));
        }
        // Simulate a delayed driver on an assignment from the isolated launcher.
        // Keep the actual car while visibility, model and seat readback resolve.
        {
            const auto* key=L"FFR_TEST_GETAWAY";
            const auto oldTest=PriorityScene::requireMarketCar();
            expect(SetEnvironmentVariableW(key,L"1"));
            const auto* marketCall=townStopById("KL-ALARM");
            desired={true,marketCall->id,marketCall->destination,true,4,false,0,2};
            PriorityScene shop;
            incidentVehicle={};incidentPeds={};seats[0]={};
            vehicles=drivers=0;
            const auto oldOfficer=officerPosition;
            officerPosition={-2300.f,-5300.f,6.f,0};
            shop.update(desired,shift,player);
            officerPosition=oldOfficer;
            expect(shop.getawayTest && shop.storePlan==1 && shop.insideCrew==2 && !shop.started);
            expect(SetEnvironmentVariableW(key,oldTest?L"1":nullptr));
            constexpr Vector3 farAway{-2050.f,-5340.f,6.f,0};
            marketBaysOccupied=true;
            for(unsigned i=0;i<=PriorityScene::maxCarTries;++i)
                expect(!shop.stageMarketCar(farAway) && !vehicles && !drivers && shop.storePlan==1);
            expect(std::wstring_view(shop.instruction).find(L"All three")==0);
            marketBaysOccupied=false;storeActorsVisible=false;
            expect(!shop.stageMarketCar(farAway) && vehicles==1 && !drivers);
            storeActorsVisible=true;driverReady=false;
            expect(!shop.stageMarketCar(farAway) && vehicles==1 && !drivers);
            driverReady=true;acceptSeat=false;
            expect(!shop.stageMarketCar(farAway) && vehicles==1 && drivers==1 && !shop.driverWaiting);
            expect(!incidentPeds[2].valid() && !seats[0].valid() && shop.actorCount==2);
            acceptSeat=true;
            expect(shop.stageMarketCar(farAway) && vehicles==1 && drivers==2 && shop.driverWaiting);
            expect(shop.actorCount==3 && incidentPeds[2]==unitDriver && seats[0]==unitDriver);
            puts("24/7 isolated assignment held for blocked bays, delayed visibility, driver streaming and seat rejection without duplicating the car.");
        }
        // Test 13. Attempts beyond the boarding radius only wait. The standoff
        // fallback needs maxCarTries failures with the officer inside it.
        {
            const auto* marketCall=townStopById("KL-ALARM");
            PriorityScene shop;
            shop.call=marketCall;shop.generation=shift;shop.assignment=5;
            desired={true,marketCall->id,marketCall->destination,true,shop.assignment,false,0,2};
            shop.marketCrew=true;shop.insideCrew=2;shop.actorCount=2;shop.storePlan=1;
            incidentVehicle={};incidentPeds={};seats[0]={};
            vehicles=drivers=0;
            auto outside=PriorityScene::storefront;outside.y-=PriorityScene::getawayRunRadius+.5f;
            auto inside=PriorityScene::storefront;inside.y-=PriorityScene::getawayRunRadius-.5f;
            marketBaysOccupied=true;
            for(unsigned i=0;i<2*PriorityScene::maxCarTries;++i)
                expect(!shop.stageMarketCar(outside) && shop.storePlan==1);
            expect(shop.carTries==2*PriorityScene::maxCarTries && !shop.closeCarTries);
            for(unsigned i=1;i<PriorityScene::maxCarTries;++i)
                expect(!shop.stageMarketCar(inside) && shop.storePlan==1 && shop.closeCarTries==i);
            expect(shop.stageMarketCar(inside) && shop.storePlan==2 && shop.closeCarTries==PriorityScene::maxCarTries);
            expect(!vehicles && !drivers && !shop.waitingDriverPlan());
            expect(shop.shopStreamRadius()==175.f && shop.shopPlacementRadius()==100.f);
            marketBaysOccupied=false;
            // Other calls and the ordinary store plans keep the shared radii.
            PriorityScene other;
            other.storePlan=1;
            expect(other.shopStreamRadius()==175.f && other.shopPlacementRadius()==100.f);
            puts("24/7 Test 13 kept the standoff budget for attempts inside the 110 m boarding radius.");
        }
        desired=savedDispatch;incidentVehicle=savedVehicle;incidentPeds=savedPeds;
        vh::runtime.call=savedCall;vh::runtime.spawn=savedCar;vh::runtime.spawnPed=savedPed;
        puts("24/7 simulated vehicle creation, heading and driver seat confirmation in all three surveyed bays.");
    }
    unsigned getawayRolls=0;
    for(unsigned roll=0;roll<10;++roll){
        getawayRolls+=PriorityScene::marketPlan(roll)==1;
        expect(PriorityScene::marketPlan(roll,true)==1);
    }
    expect(getawayRolls==9 && PriorityScene::marketPlan(0)==2);
    for(unsigned crew=1;crew<=3;++crew)for(unsigned plan:{1u,2u}){
        PriorityScene robbery;
        robbery.marketCrew=true;robbery.insideCrew=crew;robbery.actorCount=crew+(plan==1);
        robbery.storePlan=plan;robbery.vehicle=car;robbery.driverWaiting=plan!=2;
        enters=missions=0;std::fill(std::begin(seats),std::end(seats),Ped{});
        for(size_t i=0;i<robbery.actorCount;++i)incidentPeds[i]={20+i,1};
        if(plan==1)seats[0]=incidentPeds[crew];
        for(float sign:{-1.f,1.f}){
            auto here=PriorityScene::storefront;
            here.y+=sign*(PriorityScene::getawayRunRadius+.5f);
            robbery.establishShopContact(player,here,PriorityScene::storefront,50);
            expect(!robbery.shopContact && !robbery.boardingUntil);
            // Test 12 boarded at 17.1 m. The run now starts inside 110 m.
            here.y-=sign*1.f;
            robbery.establishShopContact(player,here,PriorityScene::storefront,75);
            expect(robbery.shopContact==(plan==1));
            robbery.shopContact=false;
        }
        const auto before=combatOrders;
        robbery.updateMarketCar(player,100);
        for(size_t i=0;i<robbery.actorCount;++i)robbery.reactAtMarket(i,player,incidentPeds[i]);
        expect(!robbery.driveIssued && !robbery.surrenderMask && !missions);
        if(plan==2)expect(!enters && combatOrders==before+int(crew));
        else{
            expect(enters==(((1u<<crew)-1)<<plan));
            for(size_t i=0;i<crew;++i){
                if(i){robbery.updateMarketCar(player,150);expect(!missions);}
                seats[robbery.seatFor(i)+1]=incidentPeds[i];
            }
            robbery.updateMarketCar(player,200);
            expect(robbery.driveIssued && robbery.flight.getaway && !robbery.driverWaiting && missions==1);
        }
        incidentPeds={};
    }
    // An empty car or a waiting driver alone must never launch a pursuit.
    for(unsigned plan:{1u}){
        PriorityScene blocked;
        blocked.marketCrew=true;blocked.insideCrew=1;blocked.actorCount=1+plan;
        blocked.storePlan=plan;blocked.vehicle=car;blocked.driverWaiting=true;
        std::fill(std::begin(seats),std::end(seats),Ped{});
        incidentPeds[0]=civilian;
        if(plan)seats[0]=incidentPeds[1]={21,1};
        missions=0;
        blocked.updateMarketCar(player,100);
        blocked.updateMarketCar(player,blocked.boardingUntil);
        expect(!missions && !blocked.driveIssued && !blocked.driverWaiting && blocked.storePlan==2);
        incidentPeds={};
    }
    vh::runtime.call=savedNative;
    puts("24/7 simulated 325 m streaming, 250 m exterior staging, 175 m crew placement, 110 m run, one to three robbers, standoff, 90/10 roll and confirmed boarding before pursuit.");
}
