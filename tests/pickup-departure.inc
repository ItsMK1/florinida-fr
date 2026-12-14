// Test 31: the prisoner was aboard and the guard returned, but the van
// stayed at the curb. Drive the same handoff once with a stalled route.
{
    const auto aboard=transportUnit;
    const auto parkedAt=padPosition;
    const auto previousNative=vh::runtime.call;
    static unsigned enters=0,brakeReleases=0,haltReleases=0,roadOrders=0,jailOrders=0;
    static float vanSpeed=0;
    static uint64_t vanModel=0;
    vh::runtime.call=[]()->uint64_t*{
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
    tickPickup();tickPickup();
    expect(transportUnit.handoff==PickupUnit::Handoff::Driving && jailOrders==1 && !roadOrders);
    expect(!transportUnit.brakeHeld && brakeReleases==1 && haltReleases==1 && vanModel==TransportKit::model);
    transportUnit.stillSince=1;
    tickPickup();tickPickup();
    expect(roadOrders==1 && jailOrders==1 && brakeReleases==2 && haltReleases==2);
    expect(alive && !booked && pickupPassenger==civilian && !takeBooking());
    // Once clear of the curb, resume the original intake route exactly once.
    vanSpeed=5.f;padPosition.x+=12.f;
    tickPickup();tickPickup();
    expect(roadOrders==1 && jailOrders==2 && !transportUnit.stillSince);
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
    vh::runtime.call=previousNative;
    transportUnit=aboard;pickupOfficerOutside=true;pickupPassenger=seated=civilian;
    puts("Corrections pickup: both seats, brake release, bounded road exit, intake route, seat loss and moving booking rejection passed.");
}
