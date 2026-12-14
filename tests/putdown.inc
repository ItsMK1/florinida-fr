{
    // Test 28 saw one positive native cuff read at 14:48:05, with no
    // following standing hold. Simulate delayed loss as well as intact
    // cuffs with separated hands. Neither case is proof of a visible prop.
    static const auto priorCall=vh::runtime.call;
    static std::vector<uint64_t> writes;
    static unsigned handReads=0;
    vh::runtime.call=[]()->uint64_t*{
        if(current==0x2A9ABD0520E5074Aull || current==0x69182E8B867EFC85ull)writes.push_back(current);
        if(current==0xCB97E35A7D305AF1ull)++handReads;
        return priorCall();
    };
    const auto oldCar=officerCar;
    const bool oldCuffs=cuffs,oldWounded=wounded,oldHands=checkingHands,oldRaised=raised;
    const auto oldFlag=cuffFlagSet;
    const int clearsBeforeDrop=subjectClears;
    officerCar={};checkingHands=true;raised=false;wounded=true;cuffs=false;
    CustodyCarry watch;
    using Drop=CustodyCarry::Result;
    bool ownedFlag=false;
    auto tickDrop=[&](ULONGLONG at,bool allow=true){return watch.update(player,civilian,at,ownedFlag,allow);};
    carrierTarget=civilian;
    expect(tickDrop(100)==Drop::Wait && watch.owns(civilian));
    carrierTarget={};collapsedOnFoot=true;
    expect(tickDrop(300)==Drop::Idle && !watch.owns(civilian) && !watch.after);
    collapsedOnFoot=false;risingFixture=true;
    expect(tickDrop(1200)==Drop::Idle && !watch.after && writes.empty());
    risingFixture=false;
    expect(tickDrop(1500,false)==Drop::Idle && !watch.after); // EMS still owns care
    expect(tickDrop(2500)==Drop::Idle && tickDrop(3149)==Drop::Idle && writes.empty());
    expect(tickDrop(3150)==Drop::Idle && ownedFlag && cuffFlagSet==oldFlag);
    expect(writes==std::vector<uint64_t>({0x2A9ABD0520E5074Aull,0x69182E8B867EFC85ull}));
    expect(tickDrop(3650)==Drop::Restored && watch.released==civilian && !watch.owns(civilian));
    expect(tickDrop(7650)==Drop::Idle && watch.reportedDown && !handReads);
    cuffs=false;
    expect(tickDrop(8650,false)==Drop::Idle && writes.size()==2);
    expect(tickDrop(10000)==Drop::Idle && tickDrop(10650)==Drop::Idle && writes.size()==4);
    expect(cuffs && watch.reasserted && !handReads);
    wounded=false;
    expect(tickDrop(11150)==Drop::Restored && !watch.released.valid() && handReads==2);
    expect(fleetSamples.back().find("cuff flag 1 / hand gap 0.70 m")!=std::string::npos);
    // No indefinite retries after a second failed read, no changes to
    // intact cuffs, and no delayed work carried across a subject change.
    carrierTarget=civilian;tickDrop(12000);carrierTarget={};tickDrop(12100);
    expect(tickDrop(12750)==Drop::Restored && writes.size()==4);
    cuffs=false;acceptCuffs=false;
    expect(tickDrop(16750)==Drop::Idle && writes.size()==6);
    expect(tickDrop(17250)==Drop::Failed && tickDrop(18250)==Drop::Idle && writes.size()==6);
    acceptCuffs=true;cuffs=true;
    carrierTarget=civilian;tickDrop(19000);carrierTarget={};tickDrop(19100);
    expect(tickDrop(19750)==Drop::Restored && watch.released==civilian);
    cuffs=false;
    expect(watch.update(player,{civilian.a,civilian.b+1},24000,ownedFlag)==Drop::Idle);
    expect(tickDrop(25000)==Drop::Idle && writes.size()==6 && !watch.released.valid());
    expect(subjectClears==clearsBeforeDrop && !attached);
    vh::runtime.call=priorCall;
    officerCar=oldCar;wounded=oldWounded;cuffs=oldCuffs;checkingHands=oldHands;raised=oldRaised;
    puts("Native put-down yielded to EMS and get-up, rechecked late cuff loss and measured hands separately.");
}
