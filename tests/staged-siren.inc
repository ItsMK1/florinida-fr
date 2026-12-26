void exerciseStagedSiren() {
    using S=patrol::PatrolSiren;
    using C=S::Companion;
    static Vehicle fixture{900,45};
    static bool driving,emergencyClass,law,lit,audible,muted;
    static uint64_t model=0;static unsigned lightKit=0;
    static unsigned restores,writes,stops,factoryWrites,classReads;
    const auto original=vh::runtime.call;
    vh::runtime.call=[]()->uint64_t* {
        std::fill(std::begin(ret),std::end(ret),0);
        switch(current) {
            case 0xE5D157829F6B52FEull: std::memcpy(ret,&fixture,sizeof(fixture)); break;
            case 0x8F49AC9944BF22DDull: if(driving) std::memcpy(ret,&player,sizeof(player)); break;
            case S::vehicleClass: ++classReads; ret[0]=emergencyClass?18:1; break;
            case S::lawVehicle: ret[0]=law; break;
            case S::lights: ret[0]=lit; break;
            case S::audio: ret[0]=audible; break;
            case 0x6DEF2C9A2589560Cull: ret[0]=model; break;
            case patrol::getPart: ret[0]=args.at(2)==::fleet::emergencySlot?lightKit:0; break;
            case 0x23E82748BCEE97B8ull: ++factoryWrites; break; // retired factory pattern selector: never used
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
    vibrantLoaded=false;vibrantCalls.clear();
    auto cycle=[](){return patrol::act({patrol::Action::CyclePattern,0,patrol::shift},player);};
    auto pick=[](uint64_t key){return patrol::act({patrol::Action::FlashPattern,key,patrol::shift},player);};
    auto select=[&](uint64_t key){return patrol::requestPattern(controller,player,fixture,key);};
    auto last=[](unsigned stage,unsigned preset){
        return !vibrantCalls.empty() && vibrantCalls.back().lo==fixture.a && vibrantCalls.back().hi==fixture.b &&
               vibrantCalls.back().stage==stage && vibrantCalls.back().preset==preset;
    };
    expect(controller.supported());
    auto previousExists=vh::runtime.exists;
    vh::runtime.exists=[](uint64_t id)->BOOL{return id!=S::setLights;};
    expect(!controller.supported());
    vh::runtime.exists=previousExists;
    // Stock N cycle on the game's own toggle; the script only mutes and restores.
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
    // No companion: native lighting only, said plainly; nothing stored, no factory selector.
    expect(controller.companion==C::Absent && vibrantCalls.empty());
    expect(select(2)==L"VIbrant FR isn't loaded. Native lighting only." && cycle()==L"VIbrant FR isn't loaded. Native lighting only.");
    expect(controller.preset==1);
    lit=false; controller.update(true,40);
    controller.update(true,60);
    expect(restores==1 && !muted && controller.stage==S::Stage::StartingSiren);
    lit=true; controller.update(true,80);
    expect(controller.stage==S::Stage::Sound && !muted);
    lit=false; controller.update(true,90);
    expect(muted && controller.stage==S::Stage::Off && restores==1);
    controller.update(false,100);
    expect(!muted);
    // Hamlet's Stanier reads class 1 and law 0: its fitted police lights count, a civilian one stays alone.
    emergencyClass=false;agency::selected=agency::hamlet;model=::fleet::hamlet[0].model;lit=false;
    controller.update(true,101);expect(!muted);
    controller.update(false,101);lightKit=::fleet::hamlet[0].lights;controller.update(true,102);expect(muted);
    controller.update(false,103);expect(!muted);
    agency::selected=agency::keyLento;model=0;lightKit=0;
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
    // 0.7.0 Test #5: the VIbrant FR bridge, called every script tick with the full handle.
    vibrantLoaded=true;vibrantReply=0;
    driving=true;audible=false;lit=false;
    patrol::updateDutySiren(true,630);
    expect(controller.stage==S::Stage::Off && last(0,0) && controller.companion==C::Pending);
    expect(select(1)==L"VIbrant FR is still checking this vehicle. Try again shortly." && controller.preset==1);
    lit=true;patrol::updateDutySiren(true,640); // Code 2: lights only, W Split from the start
    expect(controller.stage==S::Stage::Lights && muted && last(1,1));
    vibrantReply=-1;patrol::updateDutySiren(true,645);
    expect(controller.companion==C::Unsupported && !controller.mask &&
           cycle()==L"VIbrant FR doesn't support this vehicle. Native lighting only." && controller.preset==1);
    vibrantReply=-2;patrol::updateDutySiren(true,646);
    expect(controller.companion==C::Fault && select(3)==L"VIbrant FR is unavailable. Native lighting only.");
    // Confirmed with every preset: picks are stored and sent on the next tick, never claimed applied.
    vibrantReply=0x7fff;patrol::updateDutySiren(true,650);
    expect(controller.companion==C::Ready && controller.mask==0x7fffu && last(1,1));
    expect(select(3)==L"W Double selected." && controller.preset==3);
    patrol::updateDutySiren(true,655);
    expect(last(1,3));
    expect(cycle()==L"W SigAlert selected." && pick(15)==L"DVI Ultra selected." && cycle()==L"W Split selected.");
    expect(pick(16)==L"Unknown lighting preset." && pick(0)==L"Unknown lighting preset." && controller.preset==1);
    // A partial mask: unavailable presets refused, F2 skips them, a lost selection falls back.
    expect(pick(4)==L"W SigAlert selected.");
    vibrantReply=0x5;patrol::updateDutySiren(true,660); // W Split and W Double only
    expect(controller.preset==1 && last(1,4));
    patrol::updateDutySiren(true,661);
    expect(last(1,1));
    expect(select(2)==L"Crossfire isn't available on this vehicle." && controller.preset==1);
    expect(cycle()==L"W Double selected." && cycle()==L"W Split selected.");
    vibrantReply=0x4;patrol::updateDutySiren(true,662); // no W Split: first allowed
    expect(controller.preset==3);
    vibrantReply=0x7fff;patrol::updateDutySiren(true,663);
    // N: Code 3 sends sound, Code 1 sends the release; the preset is kept for this car.
    lit=false;patrol::updateDutySiren(true,680);
    expect(controller.stage==S::Stage::StartingSiren && last(1,3));
    lit=true;patrol::updateDutySiren(true,690);
    expect(restores==3 && !muted && controller.stage==S::Stage::Sound && last(2,3));
    lit=false;patrol::updateDutySiren(true,700); // Code 1: off
    expect(!stops && muted && controller.stage==S::Stage::Off && last(0,0) && controller.preset==3);
    expect(cycle()==L"W SigAlert selected. Turn on the emergency lights with N.");
    lit=true;patrol::updateDutySiren(true,710);
    expect(last(1,4));
    // On foot: one release for that car, then silence. Back in the same car keeps its preset.
    const auto beforeExit=vibrantCalls.size();
    driving=false;patrol::updateDutySiren(true,720);
    expect(vibrantCalls.size()==beforeExit+1 && last(0,0) && controller.companion==C::Idle);
    patrol::updateDutySiren(true,730);patrol::updateDutySiren(true,740);
    expect(vibrantCalls.size()==beforeExit+1 && select(1)==L"Take the driver seat of your issued patrol vehicle.");
    driving=true;patrol::updateDutySiren(true,750);
    expect(last(1,4) && controller.preset==4);
    // Another car: the old one released, the new one starts on W Split.
    const Vehicle firstCar=fixture;
    fixture=Vehicle{901,45};patrol::lastFleetCar=fixture;
    patrol::updateDutySiren(true,760); // seat change
    patrol::updateDutySiren(true,770);
    bool released=false;
    for(const auto& c:vibrantCalls)if(c.lo==firstCar.a && c.hi==firstCar.b && !c.stage && !c.preset)released=true;
    expect(released && last(1,1) && controller.preset==1);
    // Off duty: released, nothing more sent; the companion gone means native only.
    const auto beforeOff=vibrantCalls.size();
    patrol::updateDutySiren(false,780);
    expect(vibrantCalls.size()==beforeOff+1 && last(0,0));
    patrol::updateDutySiren(false,790);
    expect(vibrantCalls.size()==beforeOff+1);
    vibrantLoaded=false;patrol::updateDutySiren(true,800);patrol::updateDutySiren(true,810);
    expect(controller.companion==C::Absent && vibrantCalls.size()==beforeOff+1);
    patrol::updateDutySiren(false,820);
    expect(!stops && !factoryWrites); // never the factory selector, never the lights switched off by script
    // 0.8.0 Lab: the R11 spawned Lowline read negative on the first frame in the seat and stayed idle all ride.
    const auto priorSamples=patrol::fleetSamples;
    const auto classLines=[](const char* what){
        return std::count_if(patrol::fleetSamples.begin(),patrol::fleetSamples.end(),[&](const std::string& s){
            return s.find("Lighting / driver car ")==0 && s.find(what)!=std::string::npos;});
    };
    patrol::fleetSamples.clear();
    fixture=Vehicle{902,45};
    vibrantLoaded=true;vibrantReply=0;vibrantCalls.clear();
    driving=true;emergencyClass=law=false;lit=audible=true; // siren already on while still negative
    auto priorWrites=writes;const auto priorRestores=restores;classReads=0;
    controller.update(true,1000);
    expect(classReads==1 && !controller.emergency && writes==priorWrites && vibrantCalls.empty() && controller.companion==C::Idle);
    controller.update(true,1099);expect(classReads==1); // not every tick
    controller.update(true,1100);expect(classReads==2 && classLines("first read")==1 && classLines("")==1);
    law=true;controller.update(true,1150);
    expect(!controller.emergency && writes==priorWrites); // the next read is due at 1200
    controller.update(true,1200);
    expect(controller.emergency && controller.stage==S::Stage::Sound && !muted && writes==priorWrites+1);
    expect(last(2,1) && controller.companion==C::Pending && classLines("changed")==1 && classLines("")==2);
    // Accepted once: a later negative neither drops the stage nor starts it again.
    law=false;controller.update(true,1400);controller.update(true,1600);
    expect(classReads==3 && controller.emergency && controller.stage==S::Stage::Sound && writes==priorWrites+1);
    driving=false;controller.update(true,1610);
    expect(!controller.emergency && last(0,0));
    // Left, or off duty, before acceptance: nothing written or sent, and the next ride is read afresh at once.
    vibrantCalls.clear();priorWrites=writes;classReads=0;
    driving=true;controller.update(true,1620);driving=false;law=true;controller.update(true,1720);
    expect(classReads==1 && !controller.emergency && !controller.driverCar.valid());
    law=false;driving=true;controller.update(true,1730);law=true;controller.update(false,1830);
    expect(classReads==2 && !controller.emergency);
    // One car's wait never delays or accepts another.
    law=false;controller.update(true,1840);fixture=Vehicle{903,45};
    controller.update(true,1850);
    expect(classReads==4 && controller.driverCar==fixture && !controller.emergency);
    // A civilian car stays rate limited, silent and unwritten for the whole ride.
    lit=audible=false;patrol::fleetSamples.clear();classReads=0;
    for(ULONGLONG t=1860;t<11860;t+=10)controller.update(true,t);
    expect(classReads==100 && classLines("")==0);
    expect(writes==priorWrites && restores==priorRestores && !stops && vibrantCalls.empty());
    // A kit accepted dark starts muted at Off, then follows N as usual.
    emergencyClass=true;controller.update(true,12000);
    expect(controller.emergency && controller.stage==S::Stage::Off && muted && writes==priorWrites+1);
    lit=true;controller.update(true,12010);
    expect(controller.stage==S::Stage::Lights && last(1,1));
    controller.update(false,12020);
    patrol::fleetSamples=priorSamples;
    fixture=firstCar;
    vibrantCalls.clear();vibrantReply=0;
    patrol::desired.duty=priorDuty;
    patrol::lastFleetCar=priorFleet;
    // R24: two bursts on a stop, from lights only and from a constant siren. Lights are never switched.
    controller={};vibrantLoaded=false;fixture=Vehicle{903,45};driving=true;emergencyClass=true;law=false;lit=true;audible=false;
    controller.update(true,2000);expect(controller.stage==S::Stage::Lights && muted);
    expect(controller.signalStop(2010,2) && muted);
    unsigned sounded=0;bool was=false;
    for(ULONGLONG t=2010;t<6000;t+=16){controller.update(true,t);if(!muted && !was)++sounded;was=!muted;}
    expect(sounded==2 && muted && controller.stage==S::Stage::Lights && !stops);
    audible=true;controller={};controller.update(true,6000);expect(controller.stage==S::Stage::Sound && !muted);
    expect(controller.signalStop(6010,2) && muted && controller.stage==S::Stage::Lights);
    sounded=0;was=false;
    for(ULONGLONG t=6010;t<9000;t+=16){controller.update(true,t);if(!muted && !was)++sounded;was=!muted;}
    expect(sounded==2 && muted);
    // The siren control during a burst still gives the constant siren, and no burst mutes it again.
    controller.signalStop(9000,2);controller.update(true,9001);expect(!muted);
    lit=false;controller.update(true,9020);lit=true;controller.update(true,9040);
    for(ULONGLONG t=9050;t<12000;t+=16)controller.update(true,t);
    expect(controller.stage==S::Stage::Sound && !muted && !controller.bursts);
    // Out of the car during a burst: lights only. Lights off: no burst, nothing written.
    controller.signalStop(12000,2);controller.update(true,12460);controller.update(true,12470);expect(!muted);
    driving=false;controller.update(true,12480);expect(muted && !controller.bursts);
    driving=true;lit=false;controller.update(true,13000);
    const auto quietWrites=writes;expect(!controller.signalStop(13010,2) && writes==quietWrites);
    controller=priorSiren;
    vh::runtime.call=original;
    puts("Late police classification accepted once, bounded reads, no writes while negative. Stock N Code 2/3/1, VIbrant FR bridge (pending, unsupported, fault, masks, W Split default), F2 and preset picks without overclaiming, releases on foot, swap and off duty.");
}
