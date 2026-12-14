// The request must never release a prisoner into an unmarked van, an
// unverified guard's custody, or a van with no available seat.
{
    vh::runtime.spawnPed=[](uint64_t model,Vector3,float,Ped* out)->BOOL{
        pickupGuard=model;*out=unitDriver;return TRUE;
    };
    auto requestPickup=[&]{return act({Action::Pickup,0,shift,civilian,false,{},form},player,appearanceReady);};
    auto stillInCustody=[&]{return stage==Custody::Cuffed && !transportUnit.car.valid() &&
        !pickupPassenger.valid() && suspect==civilian && cuffs && unitRouteCount==0;};
    crewLoaded=false;
    expect(requestPickup().find(L"could not be loaded")!=std::wstring::npos && stillInCustody());
    crewLoaded=true;
    stationPreset=0xf8c7de61u;stationWhite=5;
    rejectTransportDecal=true;installedLivery=0x995a7b57u; // Coroner shares the model.
    expect(requestPickup().find(L"markings unavailable")!=std::wstring::npos && stillInCustody());
    expect(!pickupGuard && kitPresets.back()==0x6ee51d6au);
    rejectTransportDecal=false;passengers=0;
    expect(requestPickup().find(L"seat unavailable")!=std::wstring::npos && stillInCustody());
    expect(!pickupGuard && kitPresets.back()==0x58cef12eu);
    passengers=3;expect(TransportKit::seat(car)==1);
    passengers=1;occupied=0;expect(TransportKit::seat(car)<0);
    occupied=-2;
    auto spawnGuard=vh::runtime.spawnPed;
    vh::runtime.spawnPed=[](uint64_t,Vector3,float,Ped* out)->BOOL{
        pickupGuard=::fleet::keyLentoOfficer;*out=unitDriver;return TRUE;
    };
    expect(requestPickup().find(L"could not be placed")!=std::wstring::npos && stillInCustody());
    vh::runtime.spawnPed=spawnGuard;
    alternateTransportOnly=true;installedLivery=0;carPaint=2;
    auto oldClosestReads=closestVehicleReads;
    expect(requestPickup().find(L"dispatched")!=std::wstring::npos);
    expect(oldClosestReads==closestVehicleReads);
    expect(spawnedModel==0x6d2e53bdc0867be1ull && pickupGuard==0x0e08d3b4e1d1bd35ull);
    expect(kitPresets.back()==0x6ee51d6au && installedLivery==0x8cbae860u && carPaint==0x07446f7bu);
    alternateTransportOnly=false;
    installedLivery=0;carPaint=2;transportUnit.kit.nextCheck=1;
    transportUnit.update(player,true,shift);
    expect(installedLivery==0x8cbae860u && carPaint==0x07446f7bu && transportUnit.kit.checks==1);
    // Scene B: the assigned prisoner waited longer than the stand task.
    // Simulate a due renewal, a guard-owned walk and an interruption in place.
    const auto previousCar=officerCar;
    officerCar={};
    cuffedHold={1,0,position(civilian)};
    monitor(player);
    expect(cuffedHold.refresh>0 && pickupSubject==civilian && cuffs);
    transportUnit.escort.person=civilian;
    cuffedHold.check=1;cuffedHold.refresh=0;
    monitor(player);
    expect(cuffedHold.check==1 && !cuffedHold.refresh);
    transportUnit.escort={};
    monitor(player);
    expect(cuffedHold.refresh>0 && cuffs);
    // A missing native cuff bit cannot authorize another cuff command.
    cuffs=false;cuffedHold.check=1;
    monitor(player);
    expect(!cuffs && !cuffedHold.check);
    cuffs=true;officerCar=previousCar;
    puts("Corrections Burrito presets, prison guard identity, decal and paint recovery, seat availability and rejected dispatches passed.");
}
