// 1.1.0: now and then one driver in ordinary traffic breaks a rule in front of a patrolling officer. One car at a time,
// only on free patrol in a police car. Nothing is reported until the car was really seen doing it.
std::atomic<int> seenByOfficer{-1};      // what the stopped driver was seen doing, an index of violations::list
struct BadDrivers {
    enum Habit : unsigned { Speeding, RedLight, Weaving, Slow, Blocking, NoLights, HighBeams, FlatTire, Wreck, UTurn, HabitCount };
    struct Rule {const wchar_t* code;const wchar_t* seen;};
    static constexpr Rule rules[HabitCount]{
        {L"S-103",L"speeding"},{L"M-201",L"ran a red light"},{L"M-218",L"weaving in the lane"},{L"S-107",L"driving far too slowly"},
        {L"M-216",L"stopped in a traffic lane"},{L"E-301",L"no lights at night"},{L"E-312",L"high beams in traffic"},
        {L"E-305",L"driving on a flat tire"},{L"E-328",L"car not safe for the road"},{L"M-213",L"illegal U-turn"}};
    // Library Series X 1.0.2.1: argument lists read from the game's own calls. Health and dirt run from 0 to 1.
    static constexpr uint64_t atLights=0xA6F8F9EADD35F464ull,topCruise=0x460F48B9BFB5A556ull,steerBias=0x1611B03C7B2551EEull,
        engineHealth=0x74B9AB107423A466ull,dirt=0x116EA2F58A73CB9Full,lampMode=0x6AD351829D60F5F1ull,lamps=0xE2F865451423ED79ull,
        beams=0x9408EC238C9C66B2ull,dropWindow=0xEA0D220E8BA0EA5Dull,burstTire=0x7EBEF0D1E7E88C8Dull,
        clockHours=0x3D4E6E6637D30DF7ull,steerTo=0xC3101D11E6A5114Eull;
    static constexpr int ordinary=0x104083,ignoreLights=ordinary&~0x80; // the game's own style, without StopAtLights
    static constexpr unsigned gaps[][2]{{0,0},{180,300},{90,150},{40,70}};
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
    Vector3 startedAt{};
    Marker pin;
    int forced=-1; // tests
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
        if(exists(driver) && (habit==Speeding || habit==Slow || habit==Blocking))limit(12.f);
    }
    void forget(){
        pin.update("",{},"blip_style_mission");
        car={};driver={};keptCar=keptDriver=reported=ordered=false;
        since=orderedAt=until=steady=markUntil=0;swing=0;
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
    void handOver(Entity target){if(holds(target))release("pulled over",false);}

    void pick(Ped me,ULONGLONG now){
        const auto cruiser=radarCarFor(me);
        if(!cruiser.valid())return;
        Vehicle choice{};Ped who{};float best=80.f;bool red=false;
        for(auto target:transportCandidates(me,position(me))){
            if(target==cruiser || target==lastFleetCar || target==reservedTransportCar() || target==incidentVehicle ||
               !exists(target) || IS_ENTITY_DEAD(target) || IS_ENTITY_A_MISSION_ENTITY(target))continue;
            const auto local=GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(cruiser,position(target));
            if(!(local.y>=8.f && local.y<=best && std::abs(local.x)<=18.f && std::abs(local.z)<4.f) ||
               !IS_ENTITY_ON_SCREEN(target) || !HAS_ENTITY_CLEAR_LOS_TO_ENTITY(cruiser,target,TRUE,FALSE))continue;
            const auto person=GET_PED_IN_VEHICLE_SEAT(target,-1);
            if(!exists(person) || IS_PED_A_PLAYER(person) || !IS_PED_HUMAN(person) || IS_PED_DEAD_OR_DYING(person,FALSE) ||
               IS_ENTITY_A_MISSION_ENTITY(person) || isIncidentPed(person) || underOrder(person) || seenDoing(person)>=0 ||
               (vh::runtime.exists(PatrolSiren::lawVehicle) && vh::invoke<bool>(PatrolSiren::lawVehicle,target)))continue;
            const bool stopped=waiting(target);
            if(!stopped && GET_ENTITY_SPEED(target)<5.f)continue; // parked or crawling: nothing to compare with
            best=local.y;choice=target;who=person;red=stopped;
        }
        if(!choice.valid())return;
        std::vector<Habit> can;
        for(unsigned h=0;h<HabitCount;++h)if((h==RedLight)==red && usable(Habit(h)))can.push_back(Habit(h));
        if(can.empty())return;
        habit=forced>=0?Habit(forced):can[draw(0,unsigned(can.size())-1)];
        keptCar=TrafficStop::retainRunner(choice);
        keptDriver=TrafficStop::retainRunner(who);
        car=choice;driver=who;
        if(!keptCar || !keptDriver){release("could not be claimed",false);return;}
        since=now;until=now+45000;look=now;flow=GET_ENTITY_SPEED(car);
        startedAt=position(car);firstHeading=lastHeading=GET_ENTITY_HEADING(car);
        begin(now);
        char line[128];sprintf_s(line,"Traffic offender / chosen / %ls / %.0f m away / %.1f m/s",rules[habit].code,best,flow);fleetSample(line);
    }
    void begin(ULONGLONG now){
        if(habit!=RedLight){ordered=true;orderedAt=now;}
        switch(habit){
            case Speeding:{
                const float fast=(std::min)(flow+13.f,36.f);
                TASK_VEHICLE_DRIVE_WANDER(driver,car,fast,ordinary,FALSE);limit(fast);
                if(vh::runtime.exists(Responders::aggression))vh::invoke<void>(Responders::aggression,driver,1.f);
                break;}
            case Slow: limit(4.f);break;
            case Blocking: limit(0.f);break;
            case NoLights: vh::invoke<void>(lampMode,car,1);vh::invoke<void>(lamps,car,FALSE);break;
            case HighBeams: vh::invoke<void>(beams,car,TRUE);break;
            case FlatTire: vh::invoke<void>(burstTire,car,0,TRUE,1000.f);break;
            case Wreck: vh::invoke<void>(engineHealth,car,.35f);vh::invoke<void>(dirt,car,1.f);vh::invoke<void>(dropWindow,car,0);break;
            case UTurn:{
                const auto back=GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(car,{-6.f,-28.f,0,0});
                vh::invoke<void>(steerTo,driver,car,back,9.f,0x104087,1.5f);break;}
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
            case Speeding: return lasting(speed>=flow+9.f,1200); // 20 mph faster than the traffic it was in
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
                if(std::abs(turned(firstHeading,heading))>2.5f){TASK_VEHICLE_DRIVE_WANDER(driver,car,12.f,ordinary,FALSE);return true;}
                if(now-since>14000)release("no U-turn");
                return false;
            default: return now-since>=2000; // it shows on the car
        }
    }
    void tick(Ped me,bool duty,unsigned shiftNow,bool freePatrol,ULONGLONG now){
        const unsigned level=(std::min)(badDriverLevel.load(),3u);
        if(!duty || shiftNow!=generation || !level){
            release("off");
            if(shiftNow!=generation || !duty)seen={};
            generation=shiftNow;next=now+45000;seenByOfficer=-1;
            return;
        }
        seenByOfficer=seenDoing(trafficStop.driver);
        if(!car.valid()){
            if(!freePatrol){next=(std::max)(next,now+20000);return;}
            if(now<next)return;
            next=now+2000;pick(me,now);
            return;
        }
        const auto later=[&]{next=now+1000ull*draw(gaps[level][0],gaps[level][1]);};
        if(!freePatrol){later();release("patrol busy");return;}
        if(!exists(car) || !exists(driver) || !exists(me) || GET_PED_IN_VEHICLE_SEAT(car,-1)!=driver || underOrder(driver) ||
           IS_PED_DEAD_OR_DYING(driver,FALSE)){later();release("driver gone",false);return;}
        const float away=distance(position(car),position(me));
        if(now>=until || away>220.f){later();release(away>220.f?"out of range":"time over");return;}
        if(markUntil){
            if(now>=markUntil){pin.update("",{},"blip_style_mission");markUntil=0;}
            else pin.update("Traffic violation",position(car),"blip_style_mission",false,"blip_car",true);
        }
        if(now<look)return;
        look=now+200;
        const bool done=caught(now);
        if(!car.valid()){later();return;}
        if(!done || reported || away>90.f || !IS_ENTITY_ON_SCREEN(car) || !HAS_ENTITY_CLEAR_LOS_TO_ENTITY(me,car,TRUE,FALSE))return;
        reported=true;until=now+180000;markUntil=now+25000;
        seen[seenNext++%seen.size()]={driver,int(violations::find(rules[habit].code))};
        const auto look2=describePlate(car,L"");
        reportUnit(L"Traffic violation / "+std::wstring(rules[habit].seen)+L" / "+look2.color+L" "+look2.make+L" "+look2.model);
        char line[96];sprintf_s(line,"Traffic offender / seen / %ls / %.0f m",rules[habit].code,away);fleetSample(line);
    }
} badDrivers;
bool offenderHolds(Entity e){return badDrivers.holds(e);}
void offenderHandOver(Entity e){badDrivers.handOver(e);}
bool offenderWeaving(Ped p){const int rule=badDrivers.seenDoing(p);return rule>=0 && rule==int(violations::find(L"M-218"));}
