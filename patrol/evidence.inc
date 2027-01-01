// Searches and what they leave to collect. A person or car holds the same things for the whole shift. What is
// illegal stays open here until it is bagged; the MDC keeps the record and the court weighs it (evidence.hpp).
struct EvidenceDesk {
    static constexpr uint64_t openDoor=0x5B98DBEDAAF31C6Dull,shutDoor=0xE02F15F695C3DB46ull,doorOpen=0xC3856EF8851E6EEBull;
    static constexpr uint64_t stolenFlag=0x14E9193CDDCCA2CFull;
    static constexpr uint64_t phoneModel=0xfb17b352b1f20cb8ull; // prop_am_cell_phone_01a
    static constexpr int trunkDoor=5; // shortcut: the number from earlier games; the log says whether it opened
    static constexpr float reach=2.6f,photoRange=6.f,iconRange=12.f;
    static constexpr size_t maxOpen=20,maxSearched=64;
    static constexpr unsigned fullBags=10;
    struct Item {
        std::wstring token,what;
        unsigned kind=0,place=0; // place 0: on the ground at `spot`
        Entity carrier{};
        Vector3 spot{};          // ground: world. Car: local to it.
        Ped person{};
        bool photo=false,lawful=true;
    };
    struct Searched { Entity who; unsigned place; std::wstring text; };
    struct Consent { Vehicle car; bool agreed; bool told=true; };
    struct Breath { Ped who; int bac; std::wstring token; };
    struct Shown { Object prop; std::wstring token; };
    std::vector<Item> open;
    std::vector<Searched> searched;
    std::vector<Consent> consents;
    static constexpr const wchar_t* refusal=L"The driver says no to a search. Search again to do it anyway, but the court will throw out what you find.";
    std::vector<Breath> breaths;
    // What lies in a trunk: decided once, when the car stops, and put there before anyone looks in.
    struct Load { Vehicle car; std::vector<size_t> items; std::vector<Shown> props; };
    std::vector<Load> loads;
    Ped jumpy{};            // sounded nervous when questioned: likelier to carry something
    static constexpr size_t maxLoads=8,maxInTrunk=3;
    unsigned epoch=0; // clear() while a spawn yields
    Vehicle trunkCar{};
    bool trunkLogged=false;
    HandProp bag;           // the filled one, in hand until it is in the patrol car's trunk
    unsigned carried=0;
    static constexpr uint64_t bagModel=0x2ae19e0e982fd945ull; // prop_am_drug_bag_empty_01a, a clear bag
    // Picking up or putting down: the game's own container search, 3.4 s. Walking ends it.
    struct Reach {
        static constexpr int ms=3400;
        Ped owner{};
        unsigned dict=0;
        bool playing=false;
        ULONGLONG until=0;
        static unsigned clip(){return style("single_rf_base");}
        void clear(){
            if(playing && exists(owner) && !IS_ENTITY_DEAD(owner))vh::invoke<void>(CustodyClips::stop,owner,dict,clip(),.125f);
            if(dict)vh::invoke<void>(CustodyClips::drop,dict);
            *this={};
        }
        void start(Ped me,bool ground,ULONGLONG now){
            clear();
            const unsigned wanted=style(ground?"gameplay@interaction_prop@looting@container@vertical@sml_item@stand@unarmed@duffle@rh@ground":
                "gameplay@interaction_prop@looting@container@vertical@sml_item@stand@unarmed@duffle@rh@low");
            if(!GearVisual::available() || !HandProp::free(me) || !vh::invoke<bool>(CustodyClips::valid,wanted))return;
            vh::invoke<void>(CustodyClips::load,wanted);
            owner=me;dict=wanted;until=now+1500;
        }
        void tick(Ped me,ULONGLONG now){
            if(!dict)return;
            if(me!=owner || !GearVisual::eligible(me,true) || playerMoveIntent() || now>=until){clear();return;}
            if(playing || !vh::invoke<bool>(CustodyClips::ready,dict))return;
            CustodyClips::Params params;
            params.dict=dict;params.clip=clip();params.duration=ms;
            vh::invoke<void>(CustodyClips::play,owner,&params);
            playing=true;until=now+ms;
        }
    } hands;
    ULONGLONG shutAt=0,photoUntil=0,nextCheck=0;
    HandProp phone;
    unsigned generation=0,bags=0,serial=0;
    unsigned sceneCall=0,sceneArmed=0,sceneTaken=0;
    bool sceneStatement=false;
    Vehicle stopCar{};Ped stopDriver{}; // the last stop, also after it ended
    std::optional<unsigned> forced; // tests: every draw
    std::mt19937 rng{std::random_device{}()};
    unsigned draw(unsigned n){return n?(forced?*forced:rng())%n:0;}

    static void publish(const Item& item,bool collected){
        std::lock_guard<std::mutex> lock(gate);
        evidenceEvents.push_back({item.token,item.person,item.kind,item.what,
            item.place?evidence::placeName(item.place):L"at the scene",collected,item.photo,item.lawful,false});
    }
    std::wstring nextToken(){return std::to_wstring(time(nullptr))+L"-"+std::to_wstring(++serial);}
    std::wstring keep(Item item){
        if(open.size()>=maxOpen)open.erase(open.begin());
        item.token=nextToken();
        publish(item,false);
        open.push_back(item);
        return item.token;
    }
    static Vector3 where(const Item& item){
        if(!item.place)return item.spot;
        if(item.place==evidence::Person)return position(item.carrier);
        return GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(item.carrier,item.spot);
    }
    const Searched* before(Entity who,unsigned place) const {
        for(const auto& s:searched)if(s.who==who && s.place==place)return &s;
        return nullptr;
    }
    std::wstring remember(Entity who,unsigned place,std::wstring text){
        if(searched.size()>=maxSearched)searched.erase(searched.begin());
        searched.push_back({who,place,text});
        return text;
    }
    static std::wstring list(const std::vector<std::wstring>& legal,const std::vector<std::wstring>& bad){
        auto join=[](const std::vector<std::wstring>& v){std::wstring s;for(const auto& t:v)s+=(s.empty()?L"":L", ")+t;return s;};
        std::wstring text=legal.empty()?L"":join(legal)+L".";
        if(!bad.empty())text+=(text.empty()?L"Illegal: ":L" Illegal: ")+join(bad)+L".";
        return text;
    }
    std::wstring searchPerson(Ped who){
        if(const auto* done=before(who,evidence::Person))return done->text;
        std::vector<std::wstring> legal,bad;
        for(const auto& gun:kit)if(HAS_PED_GOT_WEAPON(who,static_cast<unsigned>(gun.key),0,FALSE)){
            bad.push_back(gun.label);
            keep({{},gun.label,evidence::Gun,evidence::Person,who,{},who});
        }
        const bool dealing=activeScene && activeScene->call && activeScene->call->incident==Incident::Drugs && isIncidentPed(who);
        const unsigned chance=dealing?85u:who==reportedPerson?70u:who==jumpy?50u:IS_PED_CUFFED(who)?35u:20u;
        for(const auto i:evidence::pack(evidence::Person,chance,[&](unsigned n){return draw(n);})){
            const auto& item=evidence::items[i];
            (item.kind?bad:legal).push_back(item.label);
            if(item.kind)keep({{},item.label,item.kind,evidence::Person,who,{},who});
        }
        return remember(who,evidence::Person,list(legal,bad));
    }
    // Something illegal already lies in this car's trunk.
    bool hides(Vehicle car) const {
        for(const auto& l:loads)if(l.car==car)return std::any_of(l.items.begin(),l.items.end(),[](size_t i){return evidence::items[i].kind!=0;});
        return false;
    }
    // The driver's own words settle a search, once.
    void allow(Vehicle car,bool agreed){
        if(!car.valid() || std::any_of(consents.begin(),consents.end(),[&](const Consent& c){return c.car==car;}))return;
        if(consents.size()>=maxSearched)consents.erase(consents.begin());
        consents.push_back({car,agreed,agreed});
    }
    static bool stolen(Vehicle car){return vh::runtime.exists(stolenFlag) && vh::invoke<bool>(stolenFlag,car);}
    static bool atRear(Ped me,Vehicle car){
        Vector3 lo{},hi{};
        if(!exists(car) || !exists(me) || !IS_PED_ON_FOOT(me) || !closeTo(me,car,6.f) || !RecoveryUnit::dimensions(car,lo,hi))return false;
        const auto at=GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(car,position(me));
        return at.y<lo.y+.35f && at.y>lo.y-2.f && std::abs(at.x)<hi.x+.5f;
    }
    void shutTrunk(){
        if(exists(trunkCar) && vh::runtime.exists(shutDoor))vh::invoke<void>(shutDoor,trunkCar,trunkDoor,FALSE);
        trunkCar={};shutAt=0;
    }
    void openTrunk(Vehicle car){
        if(trunkCar==car)return;
        shutTrunk();
        trunkCar=car;trunkLogged=false;
        if(vh::runtime.exists(openDoor))vh::invoke<void>(openDoor,car,trunkDoor,FALSE,FALSE);
    }
    static void erase(std::vector<Shown>& props){
        for(auto& s:props)if(exists(s.prop))vh::invoke<void>(CuffProp::erase,&s.prop);
        props.clear();
    }
    // The car's own mark for its trunk floor, local to it. Cars without one (bikes, pickups) show nothing.
    static bool trunkFloor(Vehicle car,Vector3& floor){
        const int bone=GET_ENTITY_BONE_INDEX_BY_NAME(car,static_cast<int>(style("cargo_volume")));
        if(bone<=0 || bone>=1024)return false;
        floor=GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(car,GET_WORLD_POSITION_OF_ENTITY_BONE(car,bone));
        return std::abs(floor.x)<.5f && floor.y<0.f && floor.y>-6.f && std::abs(floor.z)<2.f;
    }
    static Vector3 spot(Vehicle car,size_t n){
        Vector3 at{},lo{},hi{};
        if(!trunkFloor(car,at)){
            if(!RecoveryUnit::dimensions(car,lo,hi)){lo={-.9f,-2.3f,-.7f,0};hi={.9f,2.3f,.7f,0};}
            at={0,lo.y+.6f,lo.z+(hi.z-lo.z)*.45f,0};
        }
        constexpr float across[]{0,-.37f,.37f};
        at.x+=across[n%3];
        return at;
    }
    static Object lay(Vehicle car,uint64_t model,size_t n){
        Vector3 floor{};
        if(!model || !vh::runtime.spawnObject || !trunkFloor(car,floor) || !vh::invoke<bool>(CuffProp::objectCheck,model))return {};
        auto at=spot(car,n);
        Object prop{};
        if(!vh::runtime.spawnObject(model,GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(car,at),&prop) || !exists(prop))return {};
        if(!exists(car)){vh::invoke<void>(CuffProp::erase,&prop);return {};} // the spawn can yield frames
        // Standing on its base, long side along the car, or on its back when too tall for a trunk lid.
        Vector3 turn{};
        alignas(16) std::array<float,8> mn{},mx{};
        vh::invoke<void>(RecoveryUnit::bounds,model,mn.data(),mx.data());
        for(const int k:{1,2})if(mx[k]>mn[k] && mx[2*k]>mn[2*k] && mx[0]>mn[0]){ // packed, or a cell each
            const bool tall=mx[2*k]-mn[2*k]>.4f;
            at.z-=tall?mn[k]:mn[2*k];
            if(tall)turn.x=1.5708f;
            else if(mx[0]-mn[0]>.38f && mx[0]-mn[0]>mx[k]-mn[k])turn.z=1.5708f;
            break;
        }
        vh::invoke<void>(CuffProp::collision,prop,FALSE,FALSE,FALSE);
        vh::invoke<void>(CuffProp::show,prop,TRUE);
        ATTACH_ENTITY_TO_ENTITY(prop,car,-1,at,turn,FALSE,FALSE,FALSE,FALSE,2);
        return prop;
    }
    Load* loadOf(Vehicle car){
        for(auto& l:loads)if(l.car==car)return &l;
        return nullptr;
    }
    void store(Load load){
        if(loads.size()>=maxLoads){erase(loads.front().props);loads.erase(loads.begin());}
        loads.push_back(std::move(load));
    }
    std::vector<size_t> stock(Vehicle car){
        if(const auto* had=loadOf(car))return had->items;
        Load load{car,evidence::pack(evidence::Trunk,stolen(car)?45u:20u,[&](unsigned n){return draw(n);}),{}};
        if(load.items.size()>maxInTrunk)load.items.erase(load.items.begin(),load.items.end()-maxInTrunk); // what is illegal comes last
        const auto began=epoch;unsigned laid=0;
        for(size_t n=0;n<load.items.size();++n){
            load.props.push_back({lay(car,evidence::items[load.items[n]].model,n),{}});
            laid+=load.props.back().prop.valid();
        }
        if(began!=epoch){erase(load.props);return load.items;}
        char line[96];sprintf_s(line,"Evidence / trunk filled / items %zu / shown %u",load.items.size(),laid);fleetSample(line);
        const auto items=load.items;
        store(std::move(load));
        return items;
    }
    // Objects the game put in the trunk itself, named when the model is known. The others go in the log.
    std::vector<std::wstring> gameThings(Vehicle car) const {
        std::vector<std::wstring> out;
        Vector3 floor{};
        if(!trunkFloor(car,floor))return out;
        for(const auto thing:objectsNear(GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(car,floor),1.5f)){
            if(std::any_of(loads.begin(),loads.end(),[&](const Load& l){return std::any_of(l.props.begin(),l.props.end(),[&](const Shown& s){return s.prop==thing;});}))continue;
            const auto at=GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(car,position(thing));
            if(std::abs(at.x)>.8f || std::abs(at.y-floor.y)>.7f || at.z<floor.z-.2f || at.z>floor.z+.9f)continue;
            const auto model=vh::invoke<uint64_t>(CuffProp::model,thing);
            const auto* name=evidence::nameOf(model);
            char line[96];sprintf_s(line,"Evidence / the game's own trunk object %016llX / %s",model,name?"named":"not known");fleetSample(line);
            if(name)out.push_back(name);
        }
        return out;
    }
    // Guns the game itself put in this car. The list is the title's own (as readNearbyVehicles): a count, then one 8-byte cell an item.
    // shortcut: read only, the game's copy stays in the trunk; upgrade when its remove call is verified.
    static unsigned gameGuns(Vehicle car){
        constexpr uint64_t inventory=0x1AAE56AB524CF015ull,isGun=0x114246A28FA41D68ull;
        if(!vh::runtime.exists(inventory) || !vh::runtime.exists(isGun))return 0;
        alignas(16) uintptr_t out[64]{};
        vh::invoke<void>(inventory,car,reinterpret_cast<Any>(out));
        std::array<uint64_t,5> header{};SIZE_T copied=0;
        const auto read=[&](uintptr_t from,void* to,size_t size){
            return ReadProcessMemory(GetCurrentProcess(),reinterpret_cast<void*>(from),to,size,&copied) && copied==size;
        };
        if(!out[0] || out[0]>UINTPTR_MAX-4096 || !read(out[0],header.data(),sizeof header) || header[2]>64)return 0;
        std::vector<uint64_t> names(static_cast<size_t>(header[2]));
        if(names.empty() || !read(out[0]+sizeof header,names.data(),names.size()*sizeof(uint64_t)))return 0;
        const auto guns=unsigned(std::count_if(names.begin(),names.end(),[&](uint64_t n){return unsigned(n) && vh::invoke<bool>(isGun,unsigned(n));}));
        char line[224];sprintf_s(line,"Evidence / game items in the car %zu / guns %u / head %llX %llX %llX %llX / first %016llX %016llX",
            names.size(),guns,header[0],header[1],header[3],header[4],names[0],names.size()>1?names[1]:0ull);
        fleetSample(line);
        return guns;
    }
    // Why this car may be searched without a yes: stolen, its driver gone or under arrest, or something illegal already found on them.
    bool cause(Vehicle car,Ped driver) const {
        return !exists(driver) || IS_ENTITY_DEAD(driver) || !closeTo(driver,car,15.f) || stolen(car) || IS_PED_CUFFED(driver) ||
            std::any_of(open.begin(),open.end(),[&](const Item& i){return i.person==driver && i.lawful;});
    }
    std::wstring searchCar(Ped me,Vehicle car){
        const unsigned place=atRear(me,car)?evidence::Trunk:evidence::Cabin;
        const auto driver=car==trafficStop.vehicle?trafficStop.driver:car==stopCar?stopDriver:Ped{};
        std::wstring lead=L"Vehicle search: ";
        if(const auto* done=before(car,place)){
            if(place==evidence::Trunk)openTrunk(car);
            return lead+done->text;
        }
        bool lawful=true;
        if(!cause(car,driver)){
            auto asked=std::find_if(consents.begin(),consents.end(),[&](const Consent& c){return c.car==car;});
            if(asked==consents.end()){
                if(consents.size()>=maxSearched)consents.erase(consents.begin());
                consents.push_back({car,draw(100)<70});
                if(!consents.back().agreed)return refusal;
                lead=L"The driver agrees. "+lead;
            }else if(!std::exchange(asked->told,true))return refusal;
            else lawful=asked->agreed;
        }
        const bool hot=stolen(car);
        const bool trunk=place==evidence::Trunk;
        const auto inside=trunk?stock(car):evidence::pack(evidence::Cabin,hot?45u:20u,[&](unsigned size){return draw(size);});
        if(!exists(car))return L"The car is gone.";
        if(trunk)openTrunk(car);
        std::vector<std::wstring> legal,bad;
        for(size_t n=0;n<inside.size();++n){
            const auto& item=evidence::items[inside[n]];
            (item.kind?bad:legal).push_back(item.label);
            if(!item.kind)continue;
            const Vector3 at=trunk?spot(car,n):Vector3{(float(n%3)-1.f)*.32f,.2f,.1f,0};
            const auto token=keep({{},item.label,item.kind,place,car,at,driver,false,lawful});
            if(auto* load=trunk?loadOf(car):nullptr;load && n<load->props.size())load->props[n].token=token;
        }
        if(trunk)for(auto& thing:gameThings(car))legal.push_back(std::move(thing));
        if(place==evidence::Trunk)for(unsigned left=(std::min)(gameGuns(car),3u);left;--left){
            bad.push_back(L"gun");
            keep({{},L"gun",evidence::Gun,place,car,spot(car,0),driver,false,lawful});
        }
        auto text=std::wstring(place==evidence::Trunk?L"Trunk: ":L"Cabin: ")+list(legal,bad);
        if(hot)text+=L" Vehicle is flagged stolen.";
        return lead+remember(car,place,std::move(text));
    }
    static Vehicle ownTrunk(Ped me){
        for(const auto car:{lastFleetCar,lastDrivenCar})
            if(car.valid() && car!=trafficStop.vehicle && (car==lastFleetCar || MdcScreen::policeCar(car)) && atRear(me,car))return car;
        return {};
    }
    Item* nearest(Ped me){
        Item* best=nullptr;float away=reach;
        for(auto& item:open){const float d=distance(position(me),where(item));if(d<away){away=d;best=&item;}}
        return best;
    }
    std::wstring takeBags(Ped me,ULONGLONG now){
        const auto car=ownTrunk(me);
        if(!car.valid())return L"Stand at the trunk of your patrol car.";
        openTrunk(car);shutAt=now+4000;
        std::wstring stored;
        if(carried){
            bag.clear();
            const auto began=epoch;
            if(!loadOf(car))store({car,{},{}});
            if(const auto n=loadOf(car)->props.size();n<maxInTrunk){ // they stay there for the shift
                const auto filled=lay(car,bagModel,n);
                if(auto* load=began==epoch?loadOf(car):nullptr)load->props.push_back({filled,{}});
                else if(Object lost=filled;exists(lost))vh::invoke<void>(CuffProp::erase,&lost);
            }
            stored=std::to_wstring(carried)+(carried==1?L" filled bag":L" filled bags")+L" stored in the trunk. ";
            carried=0;
        }
        hands.start(me,false,now);
        bags=fullBags;
        return stored+std::to_wstring(bags)+L" evidence bags taken.";
    }
    // The civilian car whose trunk the officer stands at, if it was not searched yet.
    Vehicle unsearchedTrunk(Ped me) const {
        for(const auto car:{trafficStop.vehicle,stopCar,incidentVehicle,recoveryUnit.markCandidate(me)})
            if(car.valid() && atRear(me,car) && !MdcScreen::policeCar(car) && GET_ENTITY_SPEED(car)<=1.f && !before(car,evidence::Trunk))return car;
        return {};
    }
    std::wstring collect(Ped me,ULONGLONG now){
        auto* item=nearest(me);
        std::wstring found;
        if(!item){
            const auto car=unsearchedTrunk(me);
            if(!car.valid())return L"No evidence within reach.";
            found=searchCar(me,car)+L" ";
            item=nearest(me);
            if(!item)return found;
        }
        if(!bags)return found+L"Get evidence bags from the trunk of your patrol car first.";
        --bags;
        if(!item->person.valid() && stage!=Custody::None && item->carrier.valid() && item->carrier==incidentVehicle && isIncidentPed(suspect))item->person=suspect;
        publish(*item,true);
        for(auto& load:loads)for(auto& s:load.props)
            if(s.token==item->token && exists(s.prop)){vh::invoke<void>(CuffProp::erase,&s.prop);s.prop={};}
        hands.start(me,!item->place,now);++carried;
        auto text=found+L"Bagged: "+item->what+L". "+std::to_wstring(bags)+L" bags left. Put it in your trunk.";
        if(!item->person.valid())text+=L" Nobody is linked to it.";
        open.erase(open.begin()+(item-open.data()));
        return text;
    }
    std::wstring photograph(Ped me,ULONGLONG now){
        unsigned taken=0;
        for(auto& item:open)if(distance(position(me),where(item))<photoRange){item.photo=true;publish(item,false);++taken;}
        if(!taken)return L"No evidence to photograph here.";
        photoUntil=now+1800;photoStamp=now;
        return L"Photo saved as evidence. Items in it: "+std::to_wstring(taken)+L".";
    }
    Action job(Ped me){
        if(!exists(me))return Action::Release;
        if((bags<3 || carried) && ownTrunk(me).valid())return Action::TakeBags;
        for(const auto& item:open)if(!item.photo && distance(position(me),where(item))<photoRange)return Action::Photograph;
        return nearest(me)?Action::CollectEvidence:Action::Release;
    }
    // A suspect who was armed leaves the weapon where they went down or were cuffed.
    void scene(const PriorityScene& priority,unsigned call){
        if(!priority.call || !priority.started)return;
        if(sceneCall!=call){sceneCall=call;sceneArmed=sceneTaken=0;sceneStatement=witnessGiven=false;}
        const bool knife=priority.call->incident==Incident::Stabbing;
        for(size_t i=0;i<incidentPeds.size();++i){
            const auto ped=incidentPeds[i];
            if(!exists(ped))continue;
            const unsigned bit=1u<<i;
            const auto result=priority.results[i];
            if(result==PriorityScene::Result::Pending){if(knife?i==0:IS_PED_ARMED(ped,4)!=0)sceneArmed|=bit;continue;}
            if(result==PriorityScene::Result::Escaped || !(sceneArmed&bit) || (sceneTaken&bit))continue;
            sceneTaken|=bit;
            keep({{},knife?L"knife":L"gun",knife?evidence::Knife:evidence::Gun,0,{},position(ped),ped});
            reportUnit(knife?L"The knife is on the ground. Collect it as evidence.":L"The suspect's gun is on the ground. Collect it as evidence.");
        }
        if(witnessGiven.exchange(false) && !std::exchange(sceneStatement,true))
            for(const auto ped:incidentPeds)if(exists(ped)){
                std::lock_guard<std::mutex> lock(gate);
                evidenceEvents.push_back({nextToken(),ped,0,L"Witness statement",L"given at the scene",false,false,true,true});
            }
    }
    Breath& breath(Ped who){
        for(auto& b:breaths)if(b.who==who)return b;
        if(breaths.size()>=maxSearched)breaths.erase(breaths.begin());
        const bool bottle=std::any_of(open.begin(),open.end(),[&](const Item& i){return i.person==who && i.kind==evidence::Alcohol;});
        const bool likely=bottle || offenderWeaving(who);
        const unsigned roll=draw(100);
        const int bac=roll<(likely?60u:12u)?8+int(draw(12)):roll<(likely?80u:25u)?1+int(draw(7)):0;
        breaths.push_back({who,bac,nextToken()});
        return breaths.back();
    }
    void clear(){
        ++epoch;for(auto& load:loads)erase(load.props);
        loads.clear();
        shutTrunk();phone.clear();bag.clear();hands.clear();carried=0;
        open.clear();searched.clear();consents.clear();jumpy={};breaths.clear();evidencePoints.clear();
        stopCar={};stopDriver={};
        bags=0;photoUntil=0;sceneCall=sceneArmed=sceneTaken=0;witnessGiven=false;
    }
    void tick(Ped me,bool duty,unsigned shiftNow,const PriorityScene& priority,unsigned call,ULONGLONG now){
        if(!duty || shiftNow!=generation){
            if(generation || !open.empty())clear();
            generation=duty?shiftNow:0;
            if(!duty)return;
        }
        if(!exists(me))return;
        if(trafficStop.vehicle.valid() && trafficStop.driver.valid()){stopCar=trafficStop.vehicle;stopDriver=trafficStop.driver;}
        if(photoUntil){
            if(now<photoUntil)phone.hold(me,phoneModel,now);
            else{phone.clear();photoUntil=0;}
        }else if(carried)bag.hold(me,bagModel,now);
        hands.tick(me,now);
        evidencePoints.clear();
        for(const auto& item:open)
            if((!item.place || exists(item.carrier)) && evidencePoints.size()<3 && distance(position(me),where(item))<iconRange)
                evidencePoints.push_back(where(item));
        if(now<nextCheck)return;
        nextCheck=now+250;
        open.erase(std::remove_if(open.begin(),open.end(),[](const Item& i){return i.place && !exists(i.carrier);}),open.end());
        scene(priority,call);
        for(auto l=loads.begin();l!=loads.end();)
            if(!exists(l->car)){erase(l->props);l=loads.erase(l);}else ++l;
        for(const auto car:{trafficStop.vehicle,stopCar,incidentVehicle})
            if(car.valid() && exists(car) && !loadOf(car) && !before(car,evidence::Trunk) && !MdcScreen::policeCar(car) && GET_ENTITY_SPEED(car)<=1.f && closeTo(me,car,40.f)){stock(car);break;}
        if(trunkCar.valid()){
            if(!trunkLogged && vh::runtime.exists(doorOpen) && exists(trunkCar)){
                trunkLogged=true;
                fleetSample(vh::invoke<bool>(doorOpen,trunkCar,trunkDoor)?"Evidence / trunk open":"Evidence / trunk not fully open yet");
            }
            if(!exists(trunkCar) || GET_ENTITY_SPEED(trunkCar)>1.f || !closeTo(me,trunkCar,8.f) || (shutAt && now>=shutAt))shutTrunk();
        }
    }
} evidenceDesk;
int bloodAlcohol(Ped who){return evidenceDesk.breath(who).bac;}
std::wstring breathTestLocked(Ped who,int bac){
    wchar_t text[160];
    swprintf_s(text,L"Breath test 0.%02d. %ls",bac,bac>=8?L"The limit is 0.08. You can arrest the driver for driving under the influence.":
        bac?L"Under the 0.08 limit.":L"No alcohol.");
    if(sceneNotices.size()>=48)sceneNotices.pop_front();
    sceneNotices.push_back(text);
    swprintf_s(text,L"Breath test 0.%02d",bac);
    if(bac>=8)evidenceEvents.push_back({evidenceDesk.breath(who).token,who,evidence::Breath,text,L"at the roadside",true,false,true,false});
    return std::wstring(text)+(bac>=8?L", over the 0.08 limit":L", under the limit");
}
// The officer fits the mouthpiece and holds the tester out, the driver blows for five seconds, sounded by the radio, then the reading.
struct BreathTester {
    static constexpr float reach=chosenReach+1.f; // wider than where one can start
    Ped who{};
    int bac=0;
    ULONGLONG since=0,until=0; // the test, then the reading held up to see
    bool busy(ULONGLONG now)const{return since || now<until;} // the tester is still in hand
    void startLocked(Ped person,int level,ULONGLONG now){who=person;bac=level;since=now;breathView={};}
    void stop(){
        since=until=0;testerWanted=false;
        std::lock_guard<std::mutex> lock(gate);breathView={};
    }
    void tick(Ped me,bool duty,ULONGLONG now){
        testerWanted=duty && (since || now<until);
        if(!since)return;
        if(!duty){stop();return;}
        if(!exists(me) || !exists(who) || IS_PED_DEAD_OR_DYING(who,FALSE) || !closeTo(me,who,reach)){
            stop();reportUnit(L"Breath test stopped. Stay beside the driver.");return;
        }
        if(now-since<breathRaiseMs)return;
        std::lock_guard<std::mutex> lock(gate);
        if(!breathView.since)breathView.since=now; // the arm is out: blowing starts
        if(now-breathView.since<breathBlowMs)return;
        since=0;until=now+breathReadMs;
        breathView.done=now;breathView.bac=bac;
        breathTestLocked(who,bac); // the notice, and the evidence if it is over the limit
    }
} breathTests;
std::wstring breathTest(Ped me,Ped pinned){
    if(breathTests.busy(GetTickCount64()))return L"The breath test is still running.";
    for(const auto who:{trafficStop.driver,evidenceDesk.stopDriver}){
        if(!who.valid() || (pinned.valid() && pinned!=who) || !idEligible(me,who))continue;
        const int bac=bloodAlcohol(who);
        TASK_TURN_PED_TO_FACE_ENTITY(me,who,650,0.f,0.f,0.f);
        std::lock_guard<std::mutex> lock(gate);
        breathTests.startLocked(who,bac,GetTickCount64());
        return L"Breath test: the driver blows until it beeps.";
    }
    return L"Stand beside the driver you stopped to give a breath test.";
}
bool scenePlaced(unsigned assignment){return assignment && evidenceDesk.sceneCall==assignment;}
unsigned evidenceDraw(unsigned n){return evidenceDesk.draw(n);}
bool caughtWith(Ped who){
    const auto& desk=evidenceDesk;
    return std::any_of(desk.open.begin(),desk.open.end(),[&](const EvidenceDesk::Item& i){return i.person==who;}) ||
        std::any_of(desk.searched.begin(),desk.searched.end(),[&](const EvidenceDesk::Searched& s){return s.who==who && s.text.find(L"Illegal:")!=std::wstring::npos;});
}
bool stolenRisk(Vehicle car){return EvidenceDesk::stolen(car) && evidenceDesk.draw(100)<45;}
void sceneClue(const wchar_t* what,Vector3 at,Ped who){evidenceDesk.keep({{},what,evidence::Tools,0,{},at,who});}
std::wstring searchPerson(Ped who){return evidenceDesk.searchPerson(who);}
std::wstring searchVehicle(Ped me,Vehicle car){return evidenceDesk.searchCar(me,car);}
Action fieldJob(Ped me){return scenePrompt.load()?Action::SceneStep:ticketDesk.within(me)?Action::ServeTicket:evidenceDesk.job(me);}
