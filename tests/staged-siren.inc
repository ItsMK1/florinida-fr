void exerciseStagedSiren() {
    using S=patrol::PatrolSiren;
    static Vehicle fixture{900,45};
    static bool driving,emergencyClass,law,lit,audible,muted;
    static unsigned restores,writes;
    const auto original=vh::runtime.call;
    vh::runtime.call=[]()->uint64_t* {
        std::fill(std::begin(ret),std::end(ret),0);
        switch(current) {
            case 0xE5D157829F6B52FEull: std::memcpy(ret,&fixture,sizeof(fixture)); break;
            case 0x8F49AC9944BF22DDull: if(driving) std::memcpy(ret,&player,sizeof(player)); break;
            case S::vehicleClass: ret[0]=emergencyClass?18:1; break;
            case S::lawVehicle: ret[0]=law; break;
            case S::lights: ret[0]=lit; break;
            case S::audio: ret[0]=audible; break;
            case S::mute: expect(args[0]==fixture.a && args[1]==fixture.b); muted=args.at(2)!=0; ++writes; break;
            case S::setLights: expect(args[0]==fixture.a && args[1]==fixture.b && args.at(2) && !muted); ++restores; break;
            default: return call();
        }
        return ret;
    };
    S controller;
    expect(controller.supported());
    auto previousExists=vh::runtime.exists;
    vh::runtime.exists=[](uint64_t id)->BOOL{return id!=S::setLights;};
    expect(!controller.supported());
    vh::runtime.exists=previousExists;
    driving=true;
    controller.update(true,0); // civilian
    expect(!writes);
    driving=false; emergencyClass=true;
    controller.update(true,10); // passenger
    expect(!writes);
    driving=true; controller.update(true,20);
    expect(muted && writes==1);
    lit=true; controller.update(true,30);
    expect(muted && controller.stage==S::Stage::Lights);
    lit=false; controller.update(true,40);
    controller.update(true,60);
    expect(restores==1 && !muted && controller.stage==S::Stage::StartingSiren);
    lit=true; controller.update(true,80);
    expect(controller.stage==S::Stage::Sound);
    lit=false; controller.update(true,90);
    expect(muted && controller.stage==S::Stage::Off && restores==1);
    controller.update(false,100);
    expect(!muted);
    emergencyClass=false; law=true; lit=true; audible=true;
    controller.update(true,110); // re-enter with siren already sounding
    expect(controller.stage==S::Stage::Sound && !muted);
    lit=false; controller.update(true,120);
    lit=true; controller.update(true,130);
    lit=false; controller.update(true,140);
    controller.update(true,600); // no readback from the game
    expect(muted && controller.stage==S::Stage::Off && restores==2);
    lit=true; controller.update(true,610); driving=false; controller.update(true,620);
    expect(muted && !controller.driverCar.valid()); // parked with lights only
    vh::runtime.call=original;
    puts("Stock siren cycle, delayed and failed readback, seat, duty and emergency vehicle checks passed.");
}
