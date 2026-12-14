{
    // Rotated rows, opposite-facing parked units, and intervening stalls.
    for(int n=0;n<64;++n){
        const float angle=float(n)*6.283185307f/64.f;
        auto across=[&](float offset){
            return Vector3{pad.x+std::cos(angle)*offset,pad.y+std::sin(angle)*offset,pad.z,0};
        };
        const FleetBay nearEnd{across(3.f),angle},farEnd{across(9.f),angle+3.14159265f};
        const auto gaps=adjacentBays(pad,{nearEnd,farEnd});
        expect(gaps.size()==1 && distance(gaps[0].point,across(6.f))<.01f);
        expect(adjacentBays(pad,{nearEnd,farEnd,{across(6.f),angle}}).empty());
        expect(adjacentBays(pickup,{nearEnd,farEnd}).empty());
        expect(adjacentBays(pad,{{across(6.f),angle+1.57079633f}}).empty());
        const FleetBay last{across(18.f),angle};
        const auto longer=adjacentBays(pad,{nearEnd,last});
        expect(longer.size()==4 && distance(longer.front().point,across(6.f))<.01f &&
               distance(longer.back().point,across(15.f))<.01f);
        expect(adjacentBays(pad,{last}).empty());
    }
    const auto padRuntime=vh::runtime;
    const auto oldPadPosition=padPosition;
    static unsigned bayAttempts=0;
    static bool uneven=false;
    static Vector3 issuedBay{};
    vh::runtime.spawn=[](uint64_t,Vector3 point,float yaw,Vehicle*)->BOOL{
        expect(yaw==0.f);
        ++bayAttempts;issuedBay=point;return FALSE; // Verify selection before spawning anything.
    };
    vh::runtime.call=[]()->uint64_t*{
        if(current==0x9CE61954D5D63565ull){
            Vector3 probe{};memcpy(&probe,args.data(),sizeof(probe));
            *reinterpret_cast<float*>(args.at(2))=padPosition.z+(uneven && probe.y>padPosition.y+1.f?1.f:0.f);
            reinterpret_cast<float*>(args.at(3))[2]=1.f;
            ret[0]=1;return ret;
        }
        return call();
    };
    nearbyList={0,0,1,0,0,car.a,car.b};mission=true;occupied=-2;seated={};
    padPosition=pad;padPosition.x+=6.f;
    padBlocker=pad;padBlocker.y+=2.3f;
    auto middleBay=pad;middleBay.x+=3.f;
    act(request,player,appearanceReady);
    expect(bayAttempts==1 && distance(issuedBay,middleBay)<.01f);
    padBlocker=pad;
    act(request,player,appearanceReady);
    expect(bayAttempts==2 && distance(issuedBay,middleBay)<.01f);
    uneven=true;
    expect(act(request,player,appearanceReady).find(L"Vehicle pad blocked")==0 && bayAttempts==2);
    uneven=false;padOccupied=true;
    expect(act(request,player,appearanceReady).find(L"Vehicle pad blocked")==0 && bayAttempts==2);
    vh::runtime=padRuntime;padPosition=oldPadPosition;nearbyList={};padOccupied=false;mission=false;padBlocker={};
    const auto beforeChecks=paintInstalls;
    const auto beforeLocks=locks;
    seated=player;occupied=-1;carPaint=0;
    KeyDelivery deferredPaint{car,issued,1,shift,true,0x07446f7bu,issued+1500,0,true};
    checkDeliveryPaint(deferredPaint,issued+1500,false);
    expect(deferredPaint.preferred==5 && !deferredPaint.checkAfter && deferredPaint.verifyWhite);
    // Once the officer steps out, a later re-entry must not restart a repair.
    keyDeliveries.push_back(deferredPaint);
    occupied=-2;seated={};finishFleetKeys(issued+2000);
    expect(keyDeliveries.size()==1 && !keyDeliveries.front().verifyWhite);
    occupied=-1;seated=player;finishFleetKeys(issued+4000);
    expect(paintInstalls==beforeChecks && !carPaint);
    // A key refresh is also a write: drop it when the shift changed.
    keyDeliveries.push_back({car,issued,0,shift+1,true});
    finishFleetKeys(issued+4000);
    expect(locks==beforeLocks+1 && paintInstalls==beforeChecks && keyDeliveries.empty());
    occupied=-2;seated={};
    puts("Motor pool used an observed row gap after center and bumper blocks, rejected uneven or occupied gaps and preserved custom pads.");
}
