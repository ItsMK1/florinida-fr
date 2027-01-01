// 1.1.0: now and then one driver in ordinary traffic breaks a rule in front of a patrolling officer. One car at a time,
// only on free patrol in a police car. Nothing is reported until the car was really seen doing it.
std::atomic<int> seenByOfficer{-1};      // what the stopped driver was seen doing, an index of violations::list
struct BadDrivers {
    enum Habit : unsigned { Speeding, RedLight, Weaving, Slow, Blocking, NoLights, HighBeams, FlatTire, Wreck, UTurn, WrongWay, HabitCount };
    struct Rule {const wchar_t* code;const wchar_t* seen;};
    static constexpr Rule rules[HabitCount]{
        {L"S-102",L"speeding"},{L"M-201",L"ran a red light"},{L"M-218",L"weaving in the lane"},{L"S-107",L"driving far too slowly"},
        {L"M-216",L"stopped in a traffic lane"},{L"E-301",L"no lights at night"},{L"E-312",L"high beams in traffic"},
        {L"E-305",L"driving on a flat tire"},{L"E-328",L"car not safe for the road"},{L"M-213",L"illegal U-turn"},{L"M-209",L"driving on the wrong side of the road"}};
    // Library Series X 1.0.2.1: argument lists read from the game's own calls. Health and dirt run from 0 to 1.
    static constexpr uint64_t atLights=0xA6F8F9EADD35F464ull,topCruise=0x460F48B9BFB5A556ull,steerBias=0x1611B03C7B2551EEull,
        engineHealth=0x74B9AB107423A466ull,dirt=0x116EA2F58A73CB9Full,lampMode=0x6AD351829D60F5F1ull,lamps=0xE2F865451423ED79ull,
        beams=0x9408EC238C9C66B2ull,dropWindow=0xEA0D220E8BA0EA5Dull,burstTire=0x7EBEF0D1E7E88C8Dull,
        tireGone=0x0522993D57192214ull,clockHours=0x3D4E6E6637D30DF7ull,steerTo=0xC3101D11E6A5114Eull;
    static constexpr int ordinary=0x104083,ignoreLights=ordinary&~0x80, // the game's own style, without StopAtLights
        overtaking=0x104080|FlightDrive::avoidTraffic, // around slower cars, not behind them
        intoOncoming=ignoreLights|0x200; // and with the game's own "drive into oncoming traffic"
    static constexpr unsigned gaps[][2]{{0,0},{60,110},{25,45},{10,20}};
    static constexpr float sightRange=130.f;
    struct Seen {Ped who{};int rule=-1;};
    std::array<Seen,8> seen{};
    size_t seenNext=0;
    Vehicle car{};
    Ped driver{};
    Habit habit=Speeding;
    bool keptCar=false,keptDriver=false,reported=false,ordered=false;
    unsigned generation=0;
    ULONGLONG next=0,since=0,orderedAt=0,until=0,look=0,steady=0,markUntil=0;
    float flow=0,firstHeading=0,swing=0,lastHeading=0;
    Vector3 startedAt{},leg{};
    unsigned legs=0;      // wrong way: stretches driven so far
    bool straight=false;  // the game's own option did not do it: steer there directly
    ULONGLONG legAt=0;
    Marker pin;
    int forced=-1; // tests
    // A fault that shows on the car is put on cars nobody can see yet: the officer comes across them already like that.
    struct Fault {Vehicle car{};Habit habit=FlatTire;ULONGLONG since=0;};
    std::array<Fault,3> faults{};
    ULONGLONG nextFault=0;
    Habit last=HabitCount,lastFault=HabitCount; // never the same twice in a row
    static constexpr bool isFault(Habit h){return h>=NoLights && h<=Wreck;}
    std::mt19937 rng{std::random_device{}()};

    unsigned draw(unsigned low,unsigned high){return std::uniform_int_distribution<unsigned>(low,high)(rng);}
    static bool night(){
        if(!vh::runtime.exists(clockHours))return false;
        const int hour=vh::invoke<int>(clockHours);
        return hour>=20 || hour<6;
    }
    static bool waiting(Vehicle v){return vh::runtime.exists(atLights) && vh::invoke<bool>(atLights,v);}
    bool holds(Entity e)const{return e.valid() && (e==car || e==driver);}
    int seenDoing(Ped who)const{
        for(const auto& s:seen)if(who.valid() && s.who==who)return s.rule;
        return -1;
    }
    static bool usable(Habit h){
        const auto has=[](std::initializer_list<uint64_t> ids){return std::all_of(ids.begin(),ids.end(),[](uint64_t id){return vh::runtime.exists(id);});};
        switch(h){
            case Speeding: case Slow: case Blocking: return has({topCruise,TrafficStop::cruiseSpeed});
            case RedLight: return has({atLights});
            case Weaving: return has({steerBias});
            case NoLights: return has({lampMode,lamps}) && night();
            case HighBeams: return has({beams}) && night();
            case FlatTire: return has({burstTire});
            case Wreck: return has({engineHealth,dirt,dropWindow});
            case UTurn: return has({steerTo});
            case WrongWay: return has({steerTo,Responders::onRoad,CuffProp::model,0x9A6288581D5D55D0ull});
            default: return false;
        }
    }
    void limit(float cruise)const{
        vh::invoke<void>(topCruise,driver,cruise);
        vh::invoke<void>(TrafficStop::cruiseSpeed,driver,cruise);
    }
    // What the driver was made to do ends here. A broken car or dark lamps stay as they were seen.
    void settle()const{
        if(exists(car) && habit==Weaving && vh::runtime.exists(steerBias))vh::invoke<void>(steerBias,car,0.f);
        if(exists(car) && habit==Blocking && vh::runtime.exists(TrafficStop::stopHalt))vh::invoke<void>(TrafficStop::stopHalt,car);
        if(exists(driver) && (habit==Speeding || habit==Slow || habit==Blocking))limit(12.f);
    }
    void forget(){
        pin.update("",{},"blip_style_mission");
        car={};driver={};keptCar=keptDriver=reported=ordered=false;
        since=orderedAt=until=steady=markUntil=legAt=0;swing=0;legs=0;straight=false;leg={};
    }
    void release(const char* why,bool drive=true){
        if(!car.valid())return;
        settle();
        const bool aboard=exists(car) && exists(driver) && GET_PED_IN_VEHICLE_SEAT(car,-1)==driver;
        if(drive && aboard && !underOrder(driver) && !IS_PED_DEAD_OR_DYING(driver,FALSE))TASK_VEHICLE_DRIVE_WANDER(driver,car,12.f,786603,FALSE);
        TrafficStop::releaseRunner(driver,keptDriver);
        TrafficStop::releaseRunner(car,keptCar);
        char line[128];sprintf_s(line,"Traffic offender / released / %s / seen %d",why,int(reported));fleetSample(line);
        forget();
    }
    // The officer pulls them over: the stop takes the car over exactly as it takes any other.
    void handOver(Entity target){
        for(auto& f:faults)if(f.car.valid() && f.car==target){ // stopped before a message could point it out
            const auto found=std::exchange(f,{});
            if(usable(found.habit) && broken(found))seen[seenNext++%seen.size()]={GET_PED_IN_VEHICLE_SEAT(target,-1),int(violations::find(rules[found.habit].code))};
        }
        if(!holds(target))return;
        const auto& gap=gaps[(std::min)(badDriverLevel.load(),3u)];
        next=GetTickCount64()+1000ull*draw(gap[0],gap[1]);
        release("pulled over",false);
    }

    // The lane for the other direction, `lead` metres ahead with open road all the way to it. A median or a kerb rules it out.
    static bool oncomingLane(Vehicle v,float lead,bool already,Vector3& to){
        const float mine=GET_ENTITY_HEADING(v);const auto here=position(v);
        Vector3 own{};float ownYaw=0; // only where the road data tells the two directions apart
        if(!already && (!PickupUnit::roadAt(here,own,ownYaw,5.f) || std::cos(turned(mine,ownYaw))<.9f))return false;
        for(const float left:{0.f,6.f,9.f,12.f}){
            if(!left && !already)continue;
            Vector3 node{};float yaw=0;
            if(!PickupUnit::roadAt(GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(v,{-left,lead,0,0}),node,yaw,6.f) ||
               std::cos(turned(mine,yaw))>-.9f || std::abs(node.z-here.z)>4.f)continue;
            const auto local=GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(v,node);
            if(local.y<15.f || local.x<-15.f || local.x>(already?6.f:-3.5f))continue;
            bool open=true;
            for(float part=.1f;part<.96f;part+=.05f) // every 2 m: a median is narrow
                open=open && vh::invoke<bool>(Responders::onRoad,Vector3{here.x+(node.x-here.x)*part,here.y+(node.y-here.y)*part,here.z+(node.z-here.z)*part,0},Entity{});
            if(open){to=node;return true;}
        }
        return false;
    }
    void driveLeg(ULONGLONG now){
        legAt=now;++legs;
        if(straight)vh::invoke<void>(steerTo,driver,car,leg,13.f,0x104087,3.f);
        else vh::invoke<void>(0x9A6288581D5D55D0ull,driver,car,leg,13.f,0,vh::invoke<uint64_t>(CuffProp::model,car),intoOncoming,3.f,0.f);
    }
    // The driver of an ordinary car in traffic that nothing else is using. Empty for any other car.
    Ped ordinaryDriver(Vehicle target,Vehicle cruiser)const{
        if(target==cruiser || target==lastFleetCar || target==reservedTransportCar() || target==incidentVehicle ||
           !exists(target) || IS_ENTITY_DEAD(target) || IS_ENTITY_A_MISSION_ENTITY(target))return {};
        const auto person=GET_PED_IN_VEHICLE_SEAT(target,-1);
        if(!exists(person) || IS_PED_A_PLAYER(person) || !IS_PED_HUMAN(person) || IS_PED_DEAD_OR_DYING(person,FALSE) ||
           IS_ENTITY_A_MISSION_ENTITY(person) || isIncidentPed(person) || underOrder(person) || seenDoing(person)>=0 ||
           (vh::runtime.exists(PatrolSiren::lawVehicle) && vh::invoke<bool>(PatrolSiren::lawVehicle,target)))return {};
        return person;
    }
    bool claim(Vehicle target,Ped who,ULONGLONG now){
        keptCar=TrafficStop::retainRunner(target);
        keptDriver=TrafficStop::retainRunner(who);
        car=target;driver=who;last=habit;
        if(!keptCar || !keptDriver){release("could not be claimed",false);return false;}
        since=now;until=now+45000;look=now;flow=GET_ENTITY_SPEED(car);
        startedAt=position(car);firstHeading=lastHeading=GET_ENTITY_HEADING(car);
        return true;
    }
    static void spoil(Vehicle v,Habit h){
        switch(h){
            case NoLights: vh::invoke<void>(lampMode,v,1);vh::invoke<void>(lamps,v,FALSE);break;
            case HighBeams: vh::invoke<void>(beams,v,TRUE);break;
            case FlatTire: vh::invoke<void>(burstTire,v,0,TRUE,1000.f);break;
            case Wreck: PriorityScene::wearEngine(v,.6f);vh::invoke<void>(dirt,v,1.f);vh::invoke<void>(dropWindow,v,0);break;
            default: break;
        }
    }
    static bool inView(Ped me,Vehicle v){return IS_ENTITY_ON_SCREEN(v) && HAS_ENTITY_CLEAR_LOS_TO_ENTITY(me,v,TRUE,FALSE);}
    // One car at a time gets its fault out of sight, and only one the officer is likely to meet.
    void prepare(Ped me,unsigned level,ULONGLONG now){
        if(now<nextFault)return;
        nextFault=now+2000;
        const auto cruiser=radarCarFor(me);
        if(!cruiser.valid())return;
        Fault* room=nullptr;
        std::vector<Habit> can;
        for(size_t i=0;i<level && i<faults.size();++i)if(!faults[i].car.valid())room=&faults[i];
        if(!room)return;
        for(const auto h:{NoLights,HighBeams,FlatTire,Wreck})
            if(usable(h) && std::none_of(faults.begin(),faults.end(),[h](const Fault& f){return f.car.valid() && f.habit==h;}))can.push_back(h);
        if(can.size()>1)can.erase(std::remove(can.begin(),can.end(),lastFault),can.end());
        if(can.empty())return;
        const auto pickOne=can[draw(0,unsigned(can.size())-1)];
        const bool rolling=GET_ENTITY_SPEED(cruiser)>4.f;
        Vehicle choice{};float best=350.f;
        for(auto target:transportCandidates(me,position(me))){
            if(std::any_of(faults.begin(),faults.end(),[&](const Fault& f){return f.car==target;}) || !ordinaryDriver(target,cruiser).valid())continue;
            const float away=distance(position(target),position(me));
            if(away<45.f || away>=best || (GET_ENTITY_SPEED(target)<5.f && !waiting(target)))continue;
            // Lamps switching show from afar. A tire or dirt does not.
            if(inView(me,target) && (away<130.f || pickOne==NoLights || pickOne==HighBeams))continue;
            const auto mine=GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(target,position(me)),theirs=GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(cruiser,position(target));
            const bool coming=mine.y>0.f && std::abs(mine.x)<mine.y;
            const bool ahead=rolling && theirs.y>0.f && std::abs(theirs.x)<theirs.y*.5f && std::cos(turned(GET_ENTITY_HEADING(cruiser),GET_ENTITY_HEADING(target)))>.7f;
            if(!coming && !ahead)continue;
            best=away;choice=target;
        }
        if(!choice.valid())return;
        spoil(choice,pickOne);
        *room={choice,pickOne,now};lastFault=pickOne;nextFault=now+8000;
        char line[96];sprintf_s(line,"Traffic offender / prepared out of sight / %ls / %.0f m away",rules[pickOne].code,best);fleetSample(line);
    }
    // One of those cars is now in front of the officer.
    static bool broken(const Fault& f){return f.habit!=FlatTire || !vh::runtime.exists(tireGone) || vh::invoke<bool>(tireGone,f.car,0,FALSE);}
    bool meet(Ped me,unsigned level,ULONGLONG now){
        const auto cruiser=radarCarFor(me);
        for(auto& f:faults){
            if(!f.car.valid())continue;
            const auto who=ordinaryDriver(f.car,cruiser);
            const float away=who.valid()?distance(position(f.car),position(me)):0.f;
            if(!who.valid() || away>500.f || now-f.since>240000 || !usable(f.habit)){ // the sun came up: lamps are no fault now
                f={};continue;}
            if(!cruiser.valid() || away>60.f || !inView(me,f.car))continue;
            const auto found=std::exchange(f,{});
            if(!broken(found)){
                fleetSample("Traffic offender / prepared tire is whole again");continue;}
            habit=found.habit;
            if(!claim(found.car,who,now))return true;
            if(habit==NoLights || habit==HighBeams)spoil(car,habit); // traffic may have set its lamps again
            ordered=true;orderedAt=now;nextFault=now+1000ull*draw(gaps[level][0],gaps[level][1]);
            char line[128];sprintf_s(line,"Traffic offender / met / %ls / %.0f m away / %llu s after it was prepared",rules[habit].code,away,(now-found.since)/1000);fleetSample(line);
            return true;
        }
        return false;
    }
    void pick(Ped me,ULONGLONG now){
        const auto cruiser=radarCarFor(me);
        if(!cruiser.valid())return;
        Vehicle choice{};Ped who{};float best=80.f;bool red=false;
        const bool rolling=GET_ENTITY_SPEED(cruiser)>4.f;
        for(auto target:transportCandidates(me,position(me))){
            const auto person=ordinaryDriver(target,cruiser);
            if(!person.valid() || std::any_of(faults.begin(),faults.end(),[&](const Fault& f){return f.car==target;}))continue;
            const auto local=GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(cruiser,position(target));
            if(!(local.y>=8.f && local.y<=best && std::abs(local.x)<=18.f && std::abs(local.z)<4.f) ||
               !IS_ENTITY_ON_SCREEN(target) || !HAS_ENTITY_CLEAR_LOS_TO_ENTITY(cruiser,target,TRUE,FALSE))continue;
            const bool stopped=waiting(target);
            if(!stopped && GET_ENTITY_SPEED(target)<5.f)continue; // parked or crawling: nothing to compare with
            // On the move, only cars going the same way: an oncoming one is gone before it can be seen doing anything.
            // Parked, one that is far off and driving away is just as quickly gone, as most were in test 7.
            const float same=std::cos(turned(GET_ENTITY_HEADING(cruiser),GET_ENTITY_HEADING(target)));
            if(rolling?same<.7f:same>.3f && local.y>40.f)continue;
            best=local.y;choice=target;who=person;red=stopped;
        }
        if(!choice.valid())return;
        std::vector<Habit> can;
        for(unsigned h=0;h<HabitCount;++h)if((h==RedLight)==red && !isFault(Habit(h)) && usable(Habit(h)) && (h!=WrongWay || oncomingLane(choice,40.f,false,leg)))can.push_back(Habit(h));
        if(can.size()>1)can.erase(std::remove(can.begin(),can.end(),last),can.end());
        if(can.empty())return;
        habit=forced>=0?Habit(forced):can[draw(0,unsigned(can.size())-1)];
        if(!claim(choice,who,now))return;
        begin(now);
        char line[128];sprintf_s(line,"Traffic offender / chosen / %ls / %.0f m away / %.1f m/s",rules[habit].code,best,flow);fleetSample(line);
    }
    void begin(ULONGLONG now){
        if(habit!=RedLight){ordered=true;orderedAt=now;}
        switch(habit){
            case Speeding:{
                const float fast=(std::min)(flow+13.f,36.f);
                TASK_VEHICLE_DRIVE_WANDER(driver,car,fast,overtaking,FALSE);limit(fast);
                if(vh::runtime.exists(Responders::aggression))vh::invoke<void>(Responders::aggression,driver,1.f);
                break;}
            case Slow: limit(4.f);break;
            case Blocking: limit(0.f);BRING_VEHICLE_TO_HALT(car,12.f,45000,FALSE,FALSE);break;
            case UTurn:{
                const auto back=GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(car,{-6.f,-28.f,0,0});
                vh::invoke<void>(steerTo,driver,car,back,9.f,0x104087,1.5f);break;}
            case WrongWay: driveLeg(now);break;
            default: break;
        }
    }
    static float turned(float from,float to){return std::remainder(to-from,6.283185307f);}
    // What the car is really doing, sampled five times a second.
    bool caught(ULONGLONG now){
        const float speed=GET_ENTITY_SPEED(car),heading=GET_ENTITY_HEADING(car);
        const float step=turned(lastHeading,heading);lastHeading=heading;
        const auto lasting=[&](bool on,ULONGLONG time){
            if(!on){steady=0;return false;}
            if(!steady)steady=now;
            return now-steady>=time;
        };
        switch(habit){
            case Speeding: return lasting(speed>=(std::max)(flow+5.f,15.f),800); // 11 mph faster than it drove before, and never just pulling away
            case RedLight:
                if(!ordered){
                    if(!waiting(car)){release("lights changed first");return false;}
                    if(now-since<2500)return false;
                    ordered=true;orderedAt=now;startedAt=position(car);
                    TASK_VEHICLE_DRIVE_WANDER(driver,car,12.f,ignoreLights,FALSE);
                    return false;
                }
                // shortcut: no way to read the light's colour is known, so a light that turns green in these 4 s counts as red.
                if(now-orderedAt>4000){release("did not leave the lights");return false;}
                return speed>2.f && distance(position(car),startedAt)>7.f;
            case Weaving:
                vh::invoke<void>(steerBias,car,.3f*std::sin(float(now-since)*.0035f));
                swing+=std::abs(step);
                return speed>5.f && swing>=.5f && now-since>=3000 && std::abs(turned(firstHeading,heading))<.6f;
            case Slow: return lasting(speed>1.f && speed<6.f && !waiting(car),5000);
            case Blocking: return lasting(speed<.3f && !waiting(car),6000);
            case UTurn:
                if(reported)return true;
                if(std::abs(turned(firstHeading,heading))>2.5f){TASK_VEHICLE_DRIVE_WANDER(driver,car,12.f,ordinary,FALSE);return true;}
                if(now-since>14000)release("no U-turn");
                return false;
            case WrongWay:{
                Vector3 node{};float yaw=0;
                const bool over=lasting(speed>4.f && PickupUnit::roadAt(position(car),node,yaw,5.f) && std::cos(turned(heading,yaw))<-.8f,1500);
                if(!legs)return false; // back on the right side
                const bool arrived=distance(position(car),leg)<14.f;
                if(!over && !steady && !straight && now-legAt>4500){straight=true;fleetSample("Traffic offender / wrong way / steering there directly");driveLeg(now);}
                else if(now-since>14000 || (arrived && !oncomingLane(car,38.f,true,leg))){
                    legs=0;TASK_VEHICLE_DRIVE_WANDER(driver,car,12.f,ordinary,FALSE);
                    if(!over && !reported){release("did not go the wrong way");return false;}
                }else if(arrived)driveLeg(now);
                return over;}
            default: return now-since>=2000; // it shows on the car
        }
    }
    void tick(Ped me,bool duty,unsigned shiftNow,bool freePatrol,ULONGLONG now){
        const unsigned level=(std::min)(badDriverLevel.load(),3u);
        if(!duty || shiftNow!=generation || !level){
            release("off");
            if(shiftNow!=generation || !duty)seen={};
            faults={};nextFault=now+5000;
            generation=shiftNow;next=now+20000;seenByOfficer=-1;
            return;
        }
        seenByOfficer=seenDoing(trafficStop.driver);
        if(!car.valid()){
            if(!freePatrol){next=(std::max)(next,now+10000);return;}
            if(meet(me,level,now))return;
            prepare(me,level,now);
            if(now<next)return;
            next=now+2000;pick(me,now);
            return;
        }
        // One nobody saw does not count: try another car soon (30 Dec: two seen of eight, with the full pause after every miss).
        const bool shown=reported;
        const auto later=[&]{next=now+(shown?1000ull*draw(gaps[level][0],gaps[level][1]):3000ull);};
        if(!freePatrol){later();release("patrol busy");return;}
        if(!exists(car) || !exists(driver) || !exists(me) || GET_PED_IN_VEHICLE_SEAT(car,-1)!=driver || underOrder(driver) ||
           IS_PED_DEAD_OR_DYING(driver,FALSE)){later();release("driver gone",false);return;}
        const float away=distance(position(car),position(me));
        const float reach=reported?220.f:sightRange+40.f;
        if(now>=until || away>reach){later();release(away>reach?"out of range":"time over");return;}
        if(markUntil){
            if(now>=markUntil){pin.update("",{},"blip_style_mission");markUntil=0;}
            else pin.update("Traffic violation",position(car),"blip_style_mission",false,"blip_car",true);
        }
        if(now<look)return;
        look=now+200;
        const bool done=caught(now);
        if(!car.valid()){later();return;}
        if(!done || reported || away>sightRange || !IS_ENTITY_ON_SCREEN(car) || !HAS_ENTITY_CLEAR_LOS_TO_ENTITY(me,car,TRUE,FALSE))return;
        reported=true;until=now+180000;markUntil=now+25000;
        offenderMark=car;offenderMarkUntil=now+5000; // station-icons.inc draws it over the car
        seen[seenNext++%seen.size()]={driver,int(violations::find(rules[habit].code))};
        const auto look2=describePlate(car,L"");
        reportUnit(L"Traffic violation / "+std::wstring(rules[habit].seen)+L" / "+look2.color+L" "+look2.make+L" "+look2.model);
        char line[96];sprintf_s(line,"Traffic offender / seen / %ls / %.0f m",rules[habit].code,away);fleetSample(line);
    }
} badDrivers;
bool offenderHolds(Entity e){return badDrivers.holds(e);}
void offenderHandOver(Entity e){badDrivers.handOver(e);}
bool offenderWeaving(Ped p){const int rule=badDrivers.seenDoing(p);return rule>=0 && rule==int(violations::find(L"M-218"));}
