// Tickets handed over at the window, then searches, bags and photos, through a local native mock. Simulated only.
{
    static const Ped evMe{981,1},evDriver{982,1};static const Vehicle evCar{983,1},evOwn{984,1};
    static Vector3 evAt{};static bool evCuffed=false,evStolen=false,evGone=false,evArmed=false,evFled=false,evLaw=false,evTowed=false;
    static int evDoors=0,evShut=0;static float evSpeed=0.f;
    static uint64_t evItems[]{0,0,3,0,0,0x11u,0x12u,0xf30b0622u};static bool evLoot=false;static unsigned evPart=0,evOff=0,evOn=0;
    static bool evFloor=false;static std::vector<std::pair<Object,uint64_t>> evLaid;static int evErased=0;static const Object evGameBox{1990,1};
    // Both cars face +y. The stopped one is at the origin, the patrol car 40 m behind it.
    const auto evCall=vh::runtime.call;const auto evExists=vh::runtime.exists;const auto evSpawn=vh::runtime.spawnObject;
    const auto evStop=std::make_pair(trafficStop.vehicle,trafficStop.driver);const auto evFleet=lastFleetCar;const bool evPursuit=trafficStop.pursuit;
    const auto evPeds=incidentPeds;const auto evStage=std::exchange(stage,Custody::None);
    vh::runtime.exists=[](uint64_t)->BOOL{return TRUE;};
    vh::runtime.spawnObject=nullptr;
    vh::runtime.call=[]()->uint64_t*{
        std::fill(std::begin(ret),std::end(ret),0);
        const auto put=[](Vector3 v){std::memcpy(ret,&v,sizeof v);};
        const float carY=!args.empty() && args[0]==evOwn.a?-40.f:0.f;
        Vector3 p{};
        switch(current){
            case 0xD1F0E9882BD42914ull:ret[0]=args.at(0)==evDriver.a?!evGone:args.at(0)!=evCar.a || !evTowed;break; // DOES_ENTITY_EXIST
            case 0x6C660BB25792A0F9ull:put(args.at(0)==evMe.a?evAt:args.at(0)==evGameBox.a?Vector3{0,-1.9f,.1f,0}:args.at(0)==evDriver.a?Vector3{evFled?60.f:-.5f,.3f,0,0}:Vector3{0,carY,0,0});break;
            case 0xD3651963B68394E5ull:std::memcpy(&p,&args.at(2),sizeof p);p.y-=carY;put(p);break; // world to car
            case 0x4C80A64DFE011982ull:ret[0]=args.at(0)==evMe.a;break; // IS_PED_ON_FOOT
            case 0x436EF97A8B1AA64Cull:ret[0]=evCuffed;break;
            case 0x5ACC207E04945AEFull:std::memcpy(ret,&evSpeed,sizeof evSpeed);break;
            case EvidenceDesk::stolenFlag:ret[0]=evStolen;break;
            case EvidenceDesk::openDoor:++evDoors;break;
            case PatrolSiren::lawVehicle:ret[0]=evLaw;break;
            case RecoveryUnit::isVehicle:ret[0]=args.at(0)==evCar.a;break;
            case EvidenceDesk::shutDoor:++evShut;break;
            case 0x4F1ED7B7E7660CD7ull:std::memcpy(&p,&args.at(2),sizeof p);p.y+=carY;put(p);break; // car to world
            case 0xF5C1568E3496F097ull:ret[0]=evArmed;break; // IS_PED_ARMED
            case RecoveryUnit::bounds:{
                const float lo[]{-1.f,-2.5f,-.7f},hi[]{1.f,2.5f,.7f};
                std::memcpy(reinterpret_cast<void*>(args.at(1)),lo,sizeof lo);std::memcpy(reinterpret_cast<void*>(args.at(2)),hi,sizeof hi);break;}
            case 0x1AAE56AB524CF015ull:if(evLoot)*reinterpret_cast<uint64_t**>(args.at(2))=evItems;break;
            case 0x114246A28FA41D68ull:ret[0]=args.at(0)==0xf30b0622u;break;
            case getPart:ret[0]=evPart;break;
            case 0x3893EDB145357016ull:ret[0]=evFloor?7:0;break; // the trunk floor bone
            case 0xCB97E35A7D305AF1ull:put({0,carY-1.8f,.1f,0});break;
            case CuffProp::objectCheck:case CuffProp::objectType:case 0xAC10A3892CF89A2Eull:ret[0]=1;break;
            case CuffProp::erase:++evErased;break;
            case CuffProp::model:ret[0]=args.at(0)==evGameBox.a?0x5028f5b83e364d18ull:0;break;
            case 0x539FE756AA0D1C8Aull:ret[0]=evLaid.empty()?0:2;break; // near the trunk: one of ours and one of the game's
            case 0xF05489EDD8A5D1D3ull:ret[0]=args.at(0)+1;break;
            case 0x2B1050F111FB3F50ull:{const Entity e=args.at(0)==1?Entity(evLaid.front().first):Entity(evGameBox);std::memcpy(ret,&e,sizeof e);break;}
            case removePart:evOff=unsigned(args.at(2));break;
            case installPart:evOn=unsigned(args.at(2));break;
            default:break;
        }
        return ret;
    };
    // The game's own trunk list, and a recipe slot that must end up empty: taken off, and nothing 0 installed.
    expect(!EvidenceDesk::gameGuns(evCar));evLoot=true;expect(EvidenceDesk::gameGuns(evCar)==1);evLoot=false;
    evPart=0x55;evOn=0x99;expect(fitBasePart(evCar,0x1234,0)==0x55 && evOff==0x55 && evOn==0x99);
    evOff=0;expect(fitBasePart(evCar,0x1234,0x66)==0x55 && evOff==0x55 && evOn==0x66);evOff=evOn=0;expect(!fitBasePart(evCar,0x1234,0x55) && !evOff && !evOn);
    evPart=0;expect(!fitBasePart(evCar,0x1234,0) && !evOff && !evOn);
    trafficStop.vehicle=evCar;trafficStop.driver=evDriver;trafficStop.pursuit=false;lastFleetCar=evOwn;
    {std::lock_guard<std::mutex> lock(gate);ticketEvents.clear();evidenceEvents.clear();}
    using Step=TicketEvent::Step;
    static unsigned printed=0;
    const auto steps=[]{std::vector<Step> out;while(auto e=takeTicketEvent())if(e->step==Step::Printed)++printed;else out.push_back(e->step);return out;};
    TicketDesk desk;ULONGLONG evNow=1000;
    const auto print=[&](bool court,bool warning){
        std::lock_guard<std::mutex> lock(gate);ticketShift=5;ticketOut=true;
        TicketOrder o{};o.id=7;o.driver=evDriver;o.court=court;o.warning=warning;ticketOrder=o;
    };
    const auto serve=[&](unsigned roll){
        desk.forced=roll;desk.tick(evMe,true,5,evNow+=50);desk.serve(evMe,5,evNow);
        desk.tick(evMe,true,5,evNow+=1000);expect(desk.open()); // still signing
        desk.tick(evMe,true,5,evNow+=2500);
    };
    print(false,false);desk.tick(evMe,true,5,evNow);evAt={0,-9,0,0};
    expect(!desk.within(evMe) && desk.serve(evMe,5,evNow).find(L"Stand beside")==0 && steps().empty());
    expect(printed==1 && padWanted==GearVisual::PadWalk); // in hand from the printer on
    evAt={-1.2f,.3f,0,0};expect(desk.within(evMe));
    evSpeed=1.4f;desk.tick(evMe,true,5,evNow+=700);evSpeed=0.f;desk.tick(evMe,true,5,evNow+=300);expect(padWanted==GearVisual::PadWalk);
    desk.tick(evMe,true,5,evNow+=700);expect(padWanted==GearVisual::Pad); // written on while standing
    padWalkOff=true;evSpeed=1.4f;desk.tick(evMe,true,5,evNow+=50);expect(!padWanted);evSpeed=0.f;padWalkOff=false;desk.tick(evMe,true,5,evNow+=700);
    serve(50);expect(!desk.open() && !padWanted && steps()==std::vector<Step>{Step::Asked,Step::Signed});
    print(false,false);serve(9);expect(!desk.open() && steps()==std::vector<Step>{Step::Asked,Step::Refused}); // 10 in 100
    print(false,true);serve(0);expect(steps()==std::vector<Step>{Step::Asked,Step::Signed}); // a warning is never refused
    // A court violation: one final warning first, then the refusal is resisting.
    const bool evDuty=std::exchange(desired.duty,true);
    print(true,false);serve(0);expect(desk.open() && steps()==std::vector<Step>{Step::Asked} && !(observedCharges(evDriver)&TicketDesk::resisting));
    serve(49);expect(!desk.open() && steps()==std::vector<Step>{Step::Asked,Step::Refused} && observedCharges(evDriver)&TicketDesk::resisting);
    desired.duty=evDuty;
    print(false,false);desk.tick(evMe,true,5,evNow);evGone=true;desk.tick(evMe,true,5,evNow);evGone=false;
    expect(!desk.open() && steps()==std::vector<Step>{Step::Void});
    print(false,false);desk.tick(evMe,true,6,evNow);expect(!desk.open() && steps()==std::vector<Step>{Step::Void}); // another shift

    const auto found=[]{std::vector<EvidenceEvent> out;while(auto e=takeEvidence())out.push_back(*e);return out;};
    EvidenceDesk ev;const PriorityScene quiet{};
    const auto tick=[&]{ev.tick(evMe,true,5,quiet,0,evNow+=300);};
    tick();
    // draw 0: one legal item, always illegal, a second illegal one, and the driver agrees.
    ev.forced=0;
    auto text=ev.searchCar(evMe,evCar);
    auto events=found();
    expect(text.find(L"The driver agrees.")==0 && text.find(L"Cabin: ")!=text.npos && events.size()==2 && events[0].lawful && !events[0].collected && !evDoors);
    expect(ev.searchCar(evMe,evCar).find(L"Cabin: ")!=std::wstring::npos && found().empty()); // the same answer, no new items
    // Bags come from the patrol car's own trunk.
    expect(ev.job(evMe)==Action::Photograph && ev.collect(evMe,evNow).find(L"Get evidence bags")==0 && ev.open.size()==2);
    ev.photograph(evMe,evNow);events=found();
    expect(events.size()==2 && events[0].photo && !events[0].collected && ev.job(evMe)==Action::CollectEvidence);
    expect(ev.takeBags(evMe,evNow).find(L"Stand at the trunk")==0 && !ev.bags);
    evAt={0,-43.f,0,0};
    expect(ev.job(evMe)==Action::TakeBags && ev.takeBags(evMe,evNow).find(L"10 evidence bags")==0 && evDoors==1);
    evNow+=5000;tick();expect(evShut==1 && !ev.trunkCar.valid()); // shuts by itself
    expect(ev.collect(evMe,evNow)==L"No evidence within reach." && ev.bags==EvidenceDesk::fullBags);
    evAt={-1.2f,.3f,0,0};
    expect(ev.collect(evMe,evNow).find(L"Bagged: ")==0);events=found();
    expect(events.size()==1 && events[0].collected && events[0].photo && events[0].person==evDriver && ev.open.size()==1 && ev.bags==9);
    // A parked car nobody was stopped in: the prisoner beside you is not blamed for it, the last driver of a stop still is.
    {const auto had=std::make_pair(stage,suspect);const Vehicle parkedCar{985,1};
    stage=Custody::Cuffed;suspect=evMe;ev.searchCar(evMe,parkedCar);found();
    ev.open.erase(ev.open.begin(),ev.open.end()-1);expect(ev.collect(evMe,evNow).find(L"Nobody is linked")!=std::wstring::npos && !found().front().person.valid());
    stage=had.first;suspect=had.second;}
    trafficStop.vehicle={};trafficStop.driver={};ev.open.clear();ev.searched.clear();ev.searchCar(evMe,evCar);events=found();
    expect(!events.empty() && events[0].person==evDriver);trafficStop.vehicle=evCar;trafficStop.driver=evDriver;
    // Collecting at a trunk nobody searched searches it first and bags what turns up; the bag goes in the patrol car.
    ev.clear();ev.forced=0;ev.bags=5;evAt={0,-3.f,0,0};
    {const auto got=ev.collect(evMe,evNow);expect(got.find(L"Trunk: ")!=got.npos && got.find(L"Bagged: ")!=got.npos && ev.carried==1 && ev.bags==4);}
    evAt={0,-43.f,0,0};expect(ev.job(evMe)==Action::TakeBags && ev.takeBags(evMe,evNow).find(L"1 filled bag stored")==0 && !ev.carried);
    ev.clear();ev.forced=0;evDoors=1;evShut=1;found();
    // Behind the stopped car the same search opens the trunk, and leaving closes it.
    evAt={0,-3.f,0,0};
    expect(ev.searchCar(evMe,evCar).find(L"Trunk: ")!=std::wstring::npos && evDoors==2 && ev.trunkCar==evCar);
    evAt={0,-20.f,0,0};tick();expect(evShut==2 && !ev.trunkCar.valid());
    evAt={-1.2f,.3f,0,0};found();
    // What lies in the trunk is decided and put there when the car stops; the search names exactly that, and the game's own toolbox.
    ev.clear();ev.forced=0;ev.bags=5;evFloor=true;evLaid.clear();evErased=0;
    vh::runtime.spawnObject=[](uint64_t key,Vector3,Object* out)->BOOL{*out=Object{1900+evLaid.size(),1};evLaid.push_back({*out,key});return TRUE;};
    evAt={0,-20.f,0,0};evSpeed=9.f;tick();expect(evLaid.empty());evSpeed=0.f;
    const int evOpened=evDoors;tick();tick();
    expect(evLaid.size()==3 && evDoors==evOpened && ev.searched.empty() && found().empty());
    ev.forced=1;evAt={0,-3.f,0,0};text=ev.searchCar(evMe,evCar);ev.forced=0; // a new draw would find other things
    for(const auto& laid:evLaid)expect(std::any_of(std::begin(evidence::items),std::end(evidence::items),[&](const evidence::Item& i){return i.model==laid.second && text.find(i.label)!=text.npos;}));
    expect(evLaid.size()==3 && evDoors==evOpened+1 && text.find(L"toolbox")!=text.npos && found().size()==2);
    ev.collect(evMe,evNow);expect(evErased==1); // bagged: gone from the trunk
    evAt={0,-300.f,0,0};tick();expect(evErased==1 && ev.loads.size()==1); // still what it was when you come back
    evTowed=true;tick();expect(evErased==3 && ev.loads.empty());evTowed=false;
    evAt={0,-3.f,0,0};tick();expect(evLaid.size()==4 && evLaid.back().second==EvidenceDesk::bagModel && ev.searchCar(evMe,evCar)==L"Vehicle search: "+text.substr(text.find(L"Trunk: "))); // never filled again: the fourth is the bag in hand
    evAt={0,-43.f,0,0};ev.takeBags(evMe,evNow);expect(evLaid.back().second==EvidenceDesk::bagModel);ev.clear();expect(evErased==4); // the filled bag stays in the patrol car until the shift ends
    for(const auto& i:evidence::items)expect(!(i.places&evidence::Trunk) || i.model);
    // Every trunk object is named once; the beach things come from the test 11 log.
    for(const auto& k:evidence::known)expect(std::count_if(std::begin(evidence::known),std::end(evidence::known),[&](const auto& o){return o.model==k.model;})==1);
    expect(evidence::nameOf(0xd0dcaaca3a99fb77ull)==std::wstring(L"beach bag"));
    evFloor=false;vh::runtime.spawnObject=nullptr;found();evAt={-1.2f,.3f,0,0};
    // Refused: the first press only asks. Going ahead makes the finds worthless, unless there is cause.
    ev.clear();ev.forced=99;
    expect(ev.searchCar(evMe,evCar).find(L"The driver says no")==0 && ev.searched.empty());
    ev.forced=0;ev.searchCar(evMe,evCar);events=found();
    expect(events.size()==2 && !events[0].lawful && !ev.cause(evCar,evDriver)); // an unlawful find is no cause either
    evCuffed=true;expect(ev.cause(evCar,evDriver));evCuffed=false;evStolen=true;expect(ev.cause(evCar,evDriver));evStolen=false;
    ev.clear();ev.forced=0;ev.searchPerson(evDriver);expect(!found().empty() && ev.cause(evCar,evDriver)); // found on the driver
    evGone=true;tick();expect(ev.open.empty());evGone=false;
    // The breath test: one level per driver all shift, and only a failed one is evidence, once.
    evidenceDesk.clear();evidenceDesk.forced=0;
    expect(bloodAlcohol(evDriver)==8);evidenceDesk.forced=99;expect(bloodAlcohol(evDriver)==8 && bloodAlcohol(evMe)==0);
    {std::lock_guard<std::mutex> lock(gate);breathTestLocked(evDriver,8);breathTestLocked(evDriver,8);expect(breathTestLocked(evMe,0)==L"Breath test 0.00, under the limit" && breathTestLocked(evDriver,8)==L"Breath test 0.08, over the 0.08 limit");evidenceEvents.pop_back();sceneNotices.clear();}
    events=found();expect(events.size()==2 && events[0].kind==evidence::Breath && events[0].token==events[1].token && events[0].collected);
    // Asked for directly: only the driver of the stop, and the reading is the notice.
    expect(breathTest(evMe,evMe).find(L"Stand beside")==0);
    // The tester goes out first, then five seconds of blowing; walking off ends it without a reading.
    {const bool on=std::exchange(desired.duty,true);const auto at=evAt;const auto notices=[]{std::lock_guard<std::mutex> lock(gate);return sceneNotices.size();};
    evAt={-1.2f,.3f,0,0};
    {std::lock_guard<std::mutex> lock(gate);sceneNotices.clear();breathTests.startLocked(evDriver,8,1000);}
    breathTests.tick(evMe,true,1000+breathRaiseMs-1);expect(!breathTester().since && testerWanted);breathTests.tick(evMe,true,6000);breathTests.tick(evMe,true,10900);expect(breathTester().since==6000 && !breathTester().done && !notices() && testerWanted && GearVisual::wantedItem()==GearVisual::Tester);
    breathTests.tick(evMe,true,11000);{std::lock_guard<std::mutex> lock(gate);expect(breathView.done==11000 && breathView.bac==8);}expect(notices()==1 && found().size()==1 && !breathTests.since);
    breathTests.tick(evMe,true,11000+breathReadMs-1);expect(testerWanted && breathTests.busy(11000+breathReadMs-1) && !breathTests.busy(11000+breathReadMs));breathTests.tick(evMe,true,11000+breathReadMs);expect(!testerWanted); // held up until the reading is gone
    {std::lock_guard<std::mutex> lock(gate);sceneNotices.clear();breathTests.startLocked(evDriver,8,1000);}
    evAt={-7.f,.3f,0,0};breathTests.tick(evMe,true,2900);expect(breathTests.since==1000); // as far as it can start
    evAt={0,-20.f,0,0};breathTests.tick(evMe,true,3000);expect(!breathTests.since && !breathTester().since && found().empty());
    {std::lock_guard<std::mutex> lock(gate);sceneNotices.clear();}desired.duty=on;evAt=at;}
    // A car whose driver fled the stop: the stop is over, the car can still be searched.
    trafficStop.vehicle={};trafficStop.driver={};evidenceDesk.stopCar=evCar;evidenceDesk.stopDriver=evDriver;evidenceDesk.forced=99;evFled=true; // 99: a driver still there would refuse
    const bool evOnDuty=std::exchange(desired.duty,true);
    Request evSearch{Action::SearchVehicle,0,shift};
    evAt={-1.2f,.3f,0,0};expect(act(evSearch,evMe).find(L"Cabin: ")!=std::wstring::npos);
    evLaw=true;expect(act(evSearch,evMe).find(L"Stand beside a stationary")==0);evLaw=evFled=false; // not a police car
    evAt={0,-20.f,0,0};expect(act(evSearch,evMe).find(L"Stand beside a stationary")==0);
    desired.duty=evOnDuty;evAt={-1.2f,.3f,0,0};evidenceDesk.clear();evidenceDesk.forced=99;found();trafficStop.vehicle=evCar;trafficStop.driver=evDriver;
    TalkSession evTalk{};evTalk.role=TalkRole::Driver;evTalk.bac=8;
    const auto asks=[&](Topic after,Topic want){const auto rows=talkTopics(evTalk,after);return std::any_of(rows.begin(),rows.end(),[&](const Entry& e){return e.key==unsigned(want);});};
    expect(asks(Topic::Main,Topic::Drinking) && asks(Topic::Drinking,Topic::BreathTest) && !asks(Topic::Main,Topic::BreathTest));
    // Reasons to run or fight: a stolen car, or something illegal found on them.
    evidenceDesk.forced=44;expect(!stolenRisk(evCar));evStolen=true;expect(stolenRisk(evCar));evidenceDesk.forced=45;expect(!stolenRisk(evCar));evStolen=false;
    expect(!caughtWith(evDriver));evidenceDesk.forced=0;evidenceDesk.searchPerson(evDriver);expect(caughtWith(evDriver) && !caughtWith(evMe));
    evidenceDesk.open.clear();expect(caughtWith(evDriver));evidenceDesk.clear();evidenceDesk.forced=99;found();
    {Resistance r;r.forced=70;r.percent=20;expect(!r.roll());r.forced=70;expect(r.roll(20)!=0);r.percent=0;r.forced=0;expect(!r.roll(20));}
    // Armed suspects leave the gun where they were stopped, once.
    PriorityScene shots{};static TownCall evCallOut{};evCallOut.incident=Incident::Shooting;
    shots.call=&evCallOut;shots.started=true;shots.results[0]=PriorityScene::Result::Pending;
    incidentPeds={};incidentPeds[0]=evDriver;evArmed=true;ev.scene(shots,3);expect(found().empty());
    evArmed=false;shots.results[0]=PriorityScene::Result::Down;ev.scene(shots,3);ev.scene(shots,3);events=found();
    expect(events.size()==1 && events[0].kind==evidence::Gun && events[0].person==evDriver && ev.open.size()==1);
    witnessGiven=true;ev.scene(shots,3);events=found();expect(events.size()==1 && events[0].witness && !witnessGiven);
    witnessGiven=true;ev.scene(shots,3);expect(found().empty()); // one statement a call
    evidenceDesk.scene(shots,3);expect(scenePlaced(3) && !scenePlaced(4) && !scenePlaced(0));evidenceDesk.clear();found();
    // Off duty: everything is dropped.
    ev.tick(evMe,false,5,quiet,0,evNow);expect(ev.open.empty() && !ev.bags && evidencePoints.empty());
    incidentPeds=evPeds;stage=evStage;trafficStop.vehicle=evStop.first;trafficStop.driver=evStop.second;trafficStop.pursuit=evPursuit;lastFleetCar=evFleet;
    vh::runtime.call=evCall;vh::runtime.exists=evExists;vh::runtime.spawnObject=evSpawn;
    puts("Tickets served, refused and voided; searches, consent, bags, photos and dropped guns passed.");
}
