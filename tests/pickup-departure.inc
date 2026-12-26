// Test 31: the prisoner was aboard and the guard returned, but the van
// stayed at the curb. Drive the same handoff once with a stalled route.
{
    const auto aboard=transportUnit;
    const auto parkedAt=padPosition;
    const auto previousNative=vh::runtime.call;
    static unsigned enters=0,brakeReleases=0,haltReleases=0,roadOrders=0,jailOrders=0;
    static float vanSpeed=0;
    static uint64_t vanModel=0;
    static unsigned passengerWrites=0,passengerReleases=0,rideHolds=0;
    vh::runtime.call=[]()->uint64_t*{
        // Clear tasks, uncuff, event block and cuff flag. The release takes a pointer to the handle.
        if((current==0xE9500D321E10C3EDull || current==0x707803B098BF90D3ull || current==blockAmbientEvents ||
            current==0x2A9ABD0520E5074Aull) && args[0]==civilian.a)++passengerWrites;
        if(current==blockAmbientEvents && args[0]==civilian.a && args[1])++rideHolds;
        if(current==0xE9D4698BB68E2D07ull && *reinterpret_cast<const Ped*>(args[0])==civilian)++passengerReleases;
        if(current==0xB92F63573DF1AF55ull && args[0]==unitDriver.a){
            ++enters;return ret; // Seat readback lags the entry task.
        }
        if(current==0x5ACC207E04945AEFull && args[0]==car.a){
            memcpy(ret,&vanSpeed,sizeof(vanSpeed));return ret;
        }
        if(current==PickupUnit::handbrake && args[0]==car.a && !args[2])++brakeReleases;
        if(current==0x0225E7D183F9CCF4ull && args[0]==car.a)++haltReleases;
        if(current==0x9A6288581D5D55D0ull || current==0xC3101D11E6A5114Eull){
            expect(!pickupOfficerOutside && args[0]==unitDriver.a && args[2]==car.a);
            Vector3 destination{};
            memcpy(&destination,&args[4],sizeof(destination));
            if(current==0x9A6288581D5D55D0ull){
                expect(args.size()==12 && distance(destination,transportUnit.jailRoad)<.01f);
                vanModel=args[8];++jailOrders;
            }else{
                expect(args.size()==9 && distance(destination,padPosition)>8.f);
                ++roadOrders;
            }
            return ret;
        }
        return call();
    };
    auto tickPickup=[](){transportUnit.update(player,true,shift);};
    booked=false; // Earlier scenarios also use the shared pedestrian removal mock.
    transportUnit.jailRoad={padPosition.x+180.f,padPosition.y,padPosition.z,0};
    tickPickup();tickPickup();
    expect(enters==1 && transportUnit.handoff==PickupUnit::Handoff::Returning && transportUnit.brakeHeld);
    expect(!brakeReleases && !haltReleases && !jailOrders && !roadOrders);
    pickupOfficerOutside=false;
    expect(!rideHolds);
    tickPickup();tickPickup();
    expect(rideHolds==1); // renewed once as the guard sat down
    expect(transportUnit.handoff==PickupUnit::Handoff::Driving && jailOrders==1 && !roadOrders);
    {
        // A drive over 4 minutes lost the prisoner. Getting closer renews the limit, standing still never does.
        const auto route=transportUnit;const auto at=padPosition;const auto speed=vanSpeed;
        vanSpeed=12.f;transportUnit.expires=GetTickCount64()+5000;
        tickPickup();expect(transportUnit.expires<=GetTickCount64()+5000);
        padPosition.x+=7.f;tickPickup();expect(transportUnit.expires<=GetTickCount64()+5000);
        padPosition.x+=5.f;tickPickup();expect(transportUnit.expires>GetTickCount64()+230000);
        padPosition=at;transportUnit.expires=GetTickCount64()+5000;
        tickPickup();expect(transportUnit.expires<=GetTickCount64()+5000); // driving back out does not count
        // A 100 s pause must not use the limit up either.
        transportUnit.expires=GetTickCount64()-1000;transportUnit.stillSince=0;
        transportUnit.lastUpdate=GetTickCount64()-100000;
        tickPickup();expect(transportUnit.car.valid() && pickupPassenger==civilian && transportUnit.expires>GetTickCount64()+90000);
        transportUnit=route;padPosition=at;vanSpeed=speed;jailOrders=1;brakeReleases=haltReleases=1;
    }
    expect(!transportUnit.brakeHeld && brakeReleases==1 && haltReleases==1 && vanModel==TransportKit::model);
    transportUnit.stillSince=1;
    tickPickup();tickPickup();
    expect(roadOrders==1 && jailOrders==1 && brakeReleases==2 && haltReleases==2);
    expect(alive && !booked && pickupPassenger==civilian && !takeBooking());
    // Once clear of the curb, resume the original intake route exactly once.
    vanSpeed=5.f;padPosition.x+=12.f;
    tickPickup();tickPickup();
    expect(roadOrders==1 && jailOrders==2 && !transportUnit.stillSince);
    {
        // Held still 25 m from the jail point: arrived. 40 m out, or still moving: not yet.
        const auto route=transportUnit;const auto at=padPosition;const auto speed=vanSpeed;
        transportUnit.intake={};
        for(const int pdStop:{0,1,2}){
            vanSpeed=pdStop==1?5.f:0.f;padPosition=transportUnit.jailRoad;padPosition.x-=pdStop?25.f:40.f;
            transportUnit.nextIntakeTry=0;transportUnit.stillSince=GetTickCount64()-12000;tickPickup();
            expect((transportUnit.nextIntakeTry!=0)==(pdStop==2) && transportUnit.car.valid() && !booked);
        }
        // Called right beside the jail, it never leaves the kerb: booked once both route retries are used up.
        vanSpeed=0.f;padPosition=transportUnit.jailRoad;padPosition.x-=25.f;
        for(const unsigned pdRetries:{0u,2u}){
            transportUnit.departed=false;transportUnit.parkedAt=padPosition;transportUnit.routeRetries=pdRetries;
            transportUnit.nextIntakeTry=0;transportUnit.stillSince=GetTickCount64()-12000;
            const auto pdRoad=roadOrders,pdJail=jailOrders;const auto pdBrakes=brakeReleases,pdHalts=haltReleases;
            tickPickup();
            expect((transportUnit.nextIntakeTry!=0)==(pdRetries==2));
            roadOrders=pdRoad;jailOrders=pdJail;brakeReleases=pdBrakes;haltReleases=pdHalts;
        }
        transportUnit=route;padPosition=at;vanSpeed=speed;
    }
    padPosition=transportUnit.jailRoad;
    tickPickup();
    expect(alive && !booked && pickupPassenger==civilian && !takeBooking());
    // A persistent obstruction must not spam drive orders or book a
    // prisoner who never reached intake. Losing either seat ends tracking.
    vanSpeed=0;padPosition=parkedAt;
    transportUnit=aboard;transportUnit.jailRoad.x=padPosition.x+180.f;
    tickPickup();
    for(unsigned attempt=0;attempt<4;++attempt){
        transportUnit.stillSince=1;
        tickPickup();
    }
    expect(roadOrders==2 && jailOrders==4 && transportUnit.routeRetries==2);
    const auto blocked=transportUnit;
    for(const bool guardLeft:{true,false}){
        pickupOfficerOutside=guardLeft;
        seated=guardLeft?civilian:Ped{};
        transportUnit=blocked;pickupPassenger=civilian;
        tickPickup();
        expect(!transportUnit.car.valid() && !pickupPassenger.valid() && alive && !booked && !takeBooking());
        expect(roadOrders==2 && jailOrders==4);
    }
    // 0.8.0 R9: the prisoner dies aboard and the body keeps the seat. The van drove on to intake and blocked
    // any other transport until then; the cleanup afterwards gave the corpse tasks.
    {
        const auto pdCases=bookingDb.query("SELECT id FROM cases").size();
        const Ped pdOther{61,1}; // another prisoner, in the officer's own custody
        suspect=pdOther;officer=player;stage=Custody::Cuffed;
        for(const int pdWhere:{0,1,2}){ // guard still outside, on the road, stopped at intake
            transportUnit=pdWhere?blocked:aboard;
            transportUnit.passengerFlag=true;
            if(pdWhere==2)transportUnit.jailRoad=padPosition;
            pickupOfficerOutside=pdWhere==0;pickupPassenger=seated=civilian;
            passengerWrites=passengerReleases=0;
            const auto pdEnters=enters;
            deadSubject=true;
            tickPickup();
            expect(!transportUnit.car.valid() && !transportUnit.driver.valid() && !pickupPassenger.valid());
            expect(fleetSamples.back().find("prisoner dead")!=std::string::npos);
            expect(passengerReleases==1 && !passengerWrites);
            expect(!booked && !takeBooking() && bookingDb.query("SELECT id FROM cases").size()==pdCases);
            expect(enters==pdEnters && roadOrders==2 && jailOrders==4);
            tickPickup(); // nothing left to track or release twice
            expect(passengerReleases==1 && !passengerWrites);
            deadSubject=false;
        }
        // Badly hurt is not dead: the transport carries on.
        transportUnit=blocked;transportUnit.passengerFlag=true;
        pickupOfficerOutside=false;pickupPassenger=seated=civilian;
        passengerWrites=passengerReleases=0;
        wounded=true;tickPickup();wounded=false;
        expect(transportUnit.car.valid() && pickupPassenger==civilian && !passengerWrites && !passengerReleases);
        // A living passenger still gets the full cleanup.
        pickupOfficerOutside=true;tickPickup();
        expect(!transportUnit.car.valid() && !pickupPassenger.valid() && passengerWrites==4 && passengerReleases==1);
        expect(suspect==pdOther && stage==Custody::Cuffed);
        suspect={};officer={};stage=Custody::None;
        puts("Corrections pickup: a prisoner who died aboard ended tracking without booking, corpse tasks or a stale pickup.");
    }
    vh::runtime.call=previousNative;
    transportUnit=aboard;pickupOfficerOutside=true;pickupPassenger=seated=civilian;
    puts("Corrections pickup: both seats, brake release, bounded road exit, intake route, seat loss and moving booking rejection passed.");
}
