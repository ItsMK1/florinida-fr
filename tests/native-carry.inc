{
    // Test 27 falsely started a walking task on a prone cuffed subject
    // with on-foot true, state 0 and no KO. No FR interaction should fire.
    alive=true;booked=false;cuffs=true;aimed=civilian;suspect=civilian;officer=player;stage=Custody::Cuffed;
    const auto priorCar=officerCar;
    officerCar={};
    const int walks=escortOrders,clearsBeforePickup=subjectClears,writes=restraintWrites;
    proneFixture=true;
    expect(Escort::downed(civilian) && !contextFor(player).mask);
    expect(custody(Action::Drag,player).find(L"Pick up")!=std::wstring::npos);
    custody(Action::Drag,player,civilian,true);
    expect(!playerEscort.person.valid() && !attached && stage==Custody::Cuffed);
    proneFixture=false;knockoutFlag=true;
    expect(!Escort::downed(civilian));
    knockoutProne=true;liftState=3;
    expect(Escort::downed(civilian));
    custody(Action::Drag,player);monitor(player);
    expect(!attached && !playerEscort.person.valid() && !custodyCarry.person.valid());
    knockoutProne=knockoutFlag=false;wounded=true;
    // Other targets and generic attachments are not proof of a pickup.
    cuffs=false;carrierTarget=car;attached=true;
    monitor(player);expect(!custodyCarry.owns(civilian));
    otherCarrier=player;monitor(player);expect(!custodyCarry.owns(civilian));
    carrierTarget=civilian;otherCarrier={42,1};monitor(player);
    expect(!custodyCarry.owns(civilian) && !cuffs);
    otherCarrier=player;liftState=5;monitor(player);
    expect(custodyCarry.owns(civilian) && !contextFor(player).mask);
    expect(custody(Action::Seat,player).find(L"put down")!=std::wstring::npos);
    custody(Action::Drag,player);monitor(player);
    expect(attached && stage==Custody::Cuffed && !cuffs && escortOrders==walks && subjectClears==clearsBeforePickup);
    carrierTarget={};otherCarrier={};liftState=3;
    monitor(player);expect(!custodyCarry.after);
    attached=false;liftState=4;monitor(player);expect(!custodyCarry.after);
    liftState=3;collapsedOnFoot=true;monitor(player);expect(!custodyCarry.after);
    collapsedOnFoot=false;risingFixture=true;monitor(player);expect(!custodyCarry.after);
    risingFixture=false;monitor(player);expect(custodyCarry.after && restraintWrites==writes);
    // A momentary release followed by renewed ownership resets the clock.
    carrierTarget=civilian;custodyCarry.after=1;monitor(player);
    expect(!custodyCarry.after && !cuffs);
    carrierTarget={};monitor(player);
    custodyCarry.after=1;monitor(player);
    expect(cuffs && restraintWrites==writes+1 && subjectClears==clearsBeforePickup);
    custodyCarry.after=1;monitor(player);
    expect(!custodyCarry.person.valid() && stage==Custody::Cuffed && wounded && restraintWrites==writes+1);
    // Both native identities may arrive separately. Intact cuffs require no write.
    otherCarrier=player;monitor(player);
    otherCarrier={};liftState=0;monitor(player);custodyCarry.after=1;monitor(player);
    expect(!custodyCarry.person.valid() && restraintWrites==writes+1);
    // A live follow must yield immediately when a native pickup starts.
    wounded=false;custody(Action::Drag,player);
    expect(stage==Custody::Dragging && playerEscort.active(player,civilian));
    const auto clearsWhileWalking=subjectClears;
    carrierTarget=civilian;monitor(player);
    expect(stage==Custody::Cuffed && !playerEscort.person.valid() && !cuffedHold.check);
    expect(custodyCarry.owns(civilian) && subjectClears==clearsWhileWalking);
    wounded=true;otherCarrier={42,1};monitor(player);
    carrierTarget={};otherCarrier={};monitor(player);
    expect(!custodyCarry.person.valid() && restraintWrites==writes+1);
    // Unconfirmed readback is bounded and never causes repeated cuff spam.
    cuffs=acceptCuffs=false;carrierTarget=civilian;monitor(player);
    carrierTarget={};monitor(player);
    const int flagsBefore=flagWrites;
    for(int step=0;step<3;++step){custodyCarry.after=1;monitor(player);}
    monitor(player);
    expect(!cuffs && !custodyCarry.person.valid() && flagWrites==flagsBefore+1 && restraintWrites==writes+2);
    acceptCuffs=true;
    // Reset cancels all pending work. A different generation of the same
    // entity slot must not inherit a delayed cuff attempt.
    carrierTarget=civilian;monitor(player);carrierTarget={};monitor(player);
    expect(custodyCarry.after);
    const Ped replacement{civilian.a,civilian.b+1};
    expect(custodyCarry.update(player,replacement,GetTickCount64()+1000)==CustodyCarry::Result::Idle);
    expect(!custodyCarry.person.valid() && restraintWrites==writes+2);
    carrierTarget=civilian;monitor(player);
    release();expect(!custodyCarry.person.valid() && carrierTarget==civilian && stage==Custody::None);
    carrierTarget={};officerCar=priorCar;aimed={};
    puts("Native pickup owns lifting and set-down. Only a matching released subject gets bounded cuff recovery.");
}
