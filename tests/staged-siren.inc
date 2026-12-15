void exerciseStagedSiren() {
    using S=patrol::PatrolSiren;
    static Vehicle fixture{900,45};
    static bool driving,emergencyClass,law,lit,audible,muted;
    static unsigned restores,writes,modeWrites,pattern,stops;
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
            case S::selectPattern:
                expect(args.size()==5 && args[0]==fixture.a && args[1]==fixture.b && !args[3] && !args[4]);
                pattern=unsigned(args[2]);++modeWrites;break;
            case S::mute: expect(args[0]==fixture.a && args[1]==fixture.b); muted=args.at(2)!=0; ++writes; break;
            case S::setLights:
                expect(args[0]==fixture.a && args[1]==fixture.b);
                if(args.at(2)){expect(!muted);++restores;}else ++stops;
                break;
            default: return call();
        }
        return ret;
    };
    auto& controller=patrol::dutySiren;
    const auto priorSiren=controller;
    const auto priorFleet=patrol::lastFleetCar;
    const bool priorDuty=patrol::desired.duty;
    patrol::lastFleetCar=fixture;
    patrol::desired.duty=true;
    auto cycle=[](){return patrol::act({patrol::Action::CyclePattern,0,patrol::shift},player);};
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
    auto select=[&](uint64_t key){return patrol::requestPattern(controller,player,fixture,key);};
    const auto initialWrites=writes;
    for(unsigned i=1;i<=5;++i) {
        expect(select(i).find(L"requested")!=std::wstring::npos);
        expect(pattern==i && modeWrites==i && !restores && muted && initialWrites==writes);
    }
    select(0);select(6);select(0x100000001ull);
    driving=false;select(2);driving=true;
    patrol::requestPattern(controller,player,Vehicle{901,45},2);
    vh::runtime.exists=[](uint64_t id)->BOOL{return id!=S::selectPattern;};
    expect(controller.supported());select(2);vh::runtime.exists=previousExists;
    expect(modeWrites==5);
    for(unsigned expected:{2u,3u,4u,5u,2u}){
        expect(cycle().find(L"requested")!=std::wstring::npos);
        expect(pattern==expected && controller.pattern==expected && muted && writes==initialWrites);
    }
    lit=false; controller.update(true,40);
    select(4);expect(modeWrites==10);
    controller.update(true,60);
    expect(restores==1 && !muted && controller.stage==S::Stage::StartingSiren);
    lit=true; controller.update(true,80);
    expect(controller.stage==S::Stage::Sound);
    controller.update(true,85);
    expect(modeWrites==11 && pattern==2 && !muted && restores==1 && writes==initialWrites+1);
    for(unsigned expected:{3u,4u,5u,2u,3u}){
        expect(cycle().find(L"requested")!=std::wstring::npos);
        expect(pattern==expected && !muted && writes==initialWrites+1);
    }
    lit=false; controller.update(true,90);
    expect(muted && controller.stage==S::Stage::Off && restores==1);
    cycle();expect(modeWrites==16 && controller.nextPattern()==2);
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
    const auto priorLevel=patrol::emergencySpillLevel.load();
    driving=true;audible=false;lit=false;
    patrol::emergencySpillLevel.store(0); // an INI default is not an Off command
    patrol::updateDutySiren(true,630);
    expect(!stops && controller.stage==S::Stage::Off);
    lit=true;patrol::updateDutySiren(true,640);
    expect(patrol::emergencySpill()==1 && controller.stage==S::Stage::Lights && muted);
    patrol::setEmergencySpill(3);patrol::updateDutySiren(true,650);
    expect(cycle().find(L"requested")!=std::wstring::npos && pattern==2);
    driving=false;patrol::updateDutySiren(true,660);
    expect(!controller.driverCar.valid() && controller.patternFor(fixture)==2 && controller.patternFor({901,45})==1);
    driving=true;patrol::updateDutySiren(true,670);
    expect(controller.patternFor(fixture)==2 && controller.stage==S::Stage::Lights);
    patrol::setEmergencySpill(0);
    expect(!stops && !patrol::emergencySpill()); // UI thread has made no native writes
    patrol::updateDutySiren(true,680);patrol::updateDutySiren(true,690);
    expect(stops==1 && restores==2 && !pattern && muted && controller.stage==S::Stage::Stopping && !patrol::emergencySpill());
    expect(cycle().find(L"Turn on")!=std::wstring::npos && controller.nextPattern()==2);
    patrol::updateDutySiren(true,1081);
    expect(stops==2 && restores==2 && muted && controller.stage==S::Stage::Stopping);
    lit=false;patrol::updateDutySiren(true,1100);
    expect(controller.stage==S::Stage::Off && controller.nextPattern()==2 && !patrol::emergencySpill());
    lit=true;patrol::updateDutySiren(true,1110);
    expect(patrol::emergencySpill()==3 && controller.stage==S::Stage::Lights && muted);
    expect(cycle().find(L"requested")!=std::wstring::npos && pattern==2);
    lit=false;patrol::updateDutySiren(true,1120);lit=true;patrol::updateDutySiren(true,1130);
    expect(restores==3 && !muted && controller.stage==S::Stage::Sound);
    patrol::setEmergencySpill(0);lit=false;patrol::updateDutySiren(true,1140);
    expect(stops==3 && restores==3 && muted && controller.stage==S::Stage::Off && !patrol::emergencySpill());
    patrol::setEmergencySpill(0);patrol::updateDutySiren(false,1150);
    expect(stops==3);
    patrol::emergencySpillLevel.store(priorLevel);
    patrol::desired.duty=priorDuty;
    patrol::lastFleetCar=priorFleet;
    controller=priorSiren;
    vh::runtime.call=original;
    puts("Stock siren cycle, explicit Off with delayed readback, N brightness restore, F2 and parked Scene passed.");
}
