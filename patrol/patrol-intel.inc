// Vehicle observations belong to the script fiber. Only immutable descriptions
// and voice keys cross the gate. No traffic entity is claimed, spawned or tasked.
std::deque<IntelReport> intelQueue;
struct PatrolIntel {
    using Kind=IntelReport::Kind;
    using Reader=bool (*)(Vehicle,std::wstring&);
    unsigned generation=0;
    struct Bulletin {
        Vehicle car{};
        std::wstring plate;
        ULONGLONG expires=0;
        bool announced=false;
    } bulletin;
    ULONGLONG nextLookout=0,markThrough=0,refreshAt=0;
    Marker lookoutPin;
    bool briefed=false;
    struct Chase {
        Vehicle car{};
        Ped person{};
        Vector3 last{};
        ULONGLONG sight=0,next=0;
        bool lost=false;
        Vector3 travel{};
    } chase;

    void submit(IntelReport event) const {
        std::lock_guard<std::mutex> lock(gate);
        if(desired.duty && generation==shift)intelQueue.push_back(std::move(event));
    }
    static std::wstring identifier(const std::wstring& value){
        std::wstring out;
        for(wchar_t ch:value){
            if(ch==L' ')continue;
            if((ch<L'0' || ch>L'9') && (ch<L'A' || ch>L'Z'))return {};
            out+=ch;
        }
        return out.size()>=4 && out.size()<=8?out:L"";
    }
    bool matches(unsigned id,Vehicle target,const std::wstring& plate) const {
        return id==generation && target.valid() && target==bulletin.car &&
               !bulletin.plate.empty() && identifier(plate)==bulletin.plate;
    }
    void scan(unsigned id,Vehicle front,const RadarTarget& ahead,Vehicle rear,const RadarTarget& behind){
        if(!bulletin.car.valid() || bulletin.announced)return;
        const bool hitFront=ahead.hasTarget && matches(id,front,ahead.plate);
        if(!hitFront && !(behind.hasTarget && matches(id,rear,behind.plate)))return;
        bulletin.announced=true;
        submit({Kind::Hit,std::wstring(hitFront?L"Front":L"Rear")+L" ALPR hit. Plate "+bulletin.plate+
                          L" matches the current vehicle bulletin.",{"intel-hit"}});
        fleetSample(hitFront?"BOLO / front ALPR hit":"BOLO / rear ALPR hit");
    }
    struct Phrase {const wchar_t* text;const char* key;};
    static unsigned roadHash(Vector3 point){
        if(!vh::runtime.exists(0x4B3E1B3FD14BEF8Dull))return 0;
        alignas(16) uint64_t road=0,crossing=0;
        GET_STREET_NAME_AT_COORD(point,reinterpret_cast<Any>(&road),reinterpret_cast<Any>(&crossing));
        return static_cast<unsigned>(road);
    }
    static std::wstring streetFile(){
        const auto slash=recordsPath.find_last_of(L"/\\");
        if(slash==std::wstring::npos)return {};
        return recordsPath.substr(0,slash+1)+L"Florinida FR-streets.ini";
    }
    // GET_STREET_NAME_AT_COORD returns road ids. [RoadIds] maps them to the
    // label keys of [Streets]; older tables and descriptive entries key
    // [Streets] by road id. Never recite raw keys or invent an address.
    static void location(IntelReport& event,Vector3 point,unsigned road,const std::wstring& table){
        if(road && !table.empty()){
            wchar_t id[9]{},alias[16]{},name[96]{};
            auto street=[&](unsigned key){
                swprintf_s(id,L"%08x",key);
                const auto n=GetPrivateProfileStringW(L"Streets",id,L"",name,96,table.c_str());
                return n && n<95;
            };
            swprintf_s(id,L"%08x",road);
            unsigned label=0;
            if(GetPrivateProfileStringW(L"RoadIds",id,L"",alias,16,table.c_str())==8 &&
               std::all_of(alias,alias+8,[](wchar_t c){return wcschr(L"0123456789abcdefABCDEF",c)!=nullptr;}))
                label=static_cast<unsigned>(wcstoul(alias,nullptr,16));
            unsigned spoken=label && street(label)?label:0;
            if(!spoken && street(road))spoken=road;
            if(spoken){
                event.text+=L"on ";event.text+=name;
                char key[32]{};sprintf_s(key,"intel-st-%08x",spoken);
                event.clips.push_back(key);
                return;
            }
            char streetTrace[100]{};
            sprintf_s(streetTrace,"Pursuit / unknown street %08x / landmark fallback",road);
            fleetSample(streetTrace);
        }
        const auto place=district(point);
        event.text+=place.text;event.clips.push_back(place.key);
    }
    static Phrase district(Vector3 p){
        // Small radii around surveyed landmarks. Don't invent a street name
        // from an unresolved hash or announce Key Lento across the map.
        struct Landmark {float x,y;Phrase phrase;};
        static constexpr Landmark points[]{
            {-2143.64f,-5226.41f,{L"near Arrow Gas","intel-gas"}},
            {-2003.62f,-5352.98f,{L"near the 24/7","intel-store"}},
            {-2538.6f,-5858.3f,{L"near the marina","intel-marina"}},
            {-2351.5f,-5530.f,{L"near the residential blocks","intel-home"}},
            {-2767.338f,-6233.175f,{L"near the police station","intel-station"}}
        };
        const Landmark* best=nullptr;
        float range=140.f;
        for(const auto& point:points){
            const float d=std::hypot(p.x-point.x,p.y-point.y);
            if(d<range){range=d;best=&point;}
        }
        if(best)return best->phrase;
        for(const auto& site:dispatchSites::sites)
            if(std::hypot(p.x-site.point.x,p.y-site.point.y)<300.f)return {L"in Key Lento","intel-town"};
        return {L"location unconfirmed","intel-unknown"};
    }
    static Phrase movement(Vector3 from,Vector3 to){
        const float dx=to.x-from.x,dy=to.y-from.y;
        if(std::hypot(dx,dy)<.5f)return {L"stopped","intel-hold"};
        if(std::abs(dx)>std::abs(dy))return dx>0?Phrase{L"eastbound","intel-e"}:Phrase{L"westbound","intel-w"};
        return dy>0?Phrase{L"northbound","intel-n"}:Phrase{L"southbound","intel-s"};
    }
    static void describe(IntelReport& event,Vehicle car){
        const auto info=describePlate(car,L"");
        if(!info.color.empty()){
            event.text+=info.color+L" ";
            std::string colorKey="intel-";
            for(auto c:info.color)colorKey+=static_cast<char>(c); // Fixed ASCII palette in vehicle-report.inc.
            event.clips.push_back(std::move(colorKey));
        }
        event.text+=info.model.empty()?L"vehicle":info.model;
        for(size_t i=0;i<stolen::cars.size();++i)
            if(info.model==stolen::cars[i].name){
                event.clips.push_back("car-"+std::to_string(i));
                return;
            }
        if(info.color.empty())event.clips.push_back("intel-vehicle");
    }
    // Keep a single real, observed plate for this shift. Match the full
    // identifier and vehicle reference even though only three characters air.
    void lookout(Ped me,ULONGLONG now,Reader read){
        if(now<nextLookout || bulletin.car.valid())return;
        nextLookout=now+5000;
        const auto cruiser=radarCarFor(me);
        if(!cruiser.valid())return;
        // Use the same forward corridor as scanTraffic. A car 115 m ahead
        // or 18 m across could never be read without changing lanes.
        float best=43.75f;
        Vehicle choice{};
        std::wstring plate;
        for(auto target:transportCandidates(me,position(me))){
            if(target==cruiser || target==lastFleetCar || target==reservedTransportCar() ||
               target==incidentVehicle || !exists(target) || IS_ENTITY_DEAD(target) ||
               IS_ENTITY_A_MISSION_ENTITY(target))continue;
            const auto local=GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(cruiser,position(target));
            if(!(local.y>=5.f && local.y<=best && std::abs(local.x)<=3.5f && std::abs(local.z)<3.f))continue;
            if(!IS_ENTITY_ON_SCREEN(target) || !HAS_ENTITY_CLEAR_LOS_TO_ENTITY(cruiser,target,TRUE,FALSE))continue;
            const auto who=GET_PED_IN_VEHICLE_SEAT(target,-1);
            if(!exists(who) || who==me || IS_PED_A_PLAYER(who) || !IS_PED_HUMAN(who) ||
               IS_PED_DEAD_OR_DYING(who,FALSE) || IS_ENTITY_A_MISSION_ENTITY(who) || isIncidentPed(who) ||
               underOrder(who) || (vh::runtime.exists(PatrolSiren::lawVehicle) &&
                   vh::invoke<bool>(PatrolSiren::lawVehicle,target)))continue;
            const auto nose=GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(target,{0,1.f,0,0});
            if(GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(cruiser,nose).y-local.y<=.5f)continue;
            std::wstring raw;
            if(!read(target,raw))continue;
            auto key=identifier(raw);
            if(key.empty())continue;
            best=local.y;choice=target;plate=std::move(key);
        }
        if(!choice.valid())return;
        IntelReport event{Kind::Bulletin,briefed?L"All units, BOLO. ":L"Shift briefing. BOLO. ",
                          {briefed?"intel-bolo":"intel-brief"}};
        describe(event,choice);
        const auto suffix=plate.substr(plate.size()-3);
        event.text+=L", plate ending in "+suffix+L", "+std::to_wstring(std::lround(best))+L" m ahead, ";
        event.clips.push_back("intel-plate");
        for(auto c:suffix)event.clips.push_back(std::string("letter-")+static_cast<char>(c));
        const auto seen=position(choice);
        location(event,seen,roadHash(seen),streetFile());
        event.text+=L".";
        submit(std::move(event));
        bulletin={choice,std::move(plate),now+180000,false};
        markThrough=now+15000;refreshAt=now+500;
        lookoutPin.update("BOLO vehicle",position(choice),"blip_style_mission",false,"blip_car",true);
        nextLookout=now+240000;briefed=true;
        char details[112]{};sprintf_s(details,"BOLO / visible traffic %.1f m ahead / ending %ls / marked for 15 s",best,suffix.c_str());
        fleetSample(details);
    }
    void track(Vehicle car,Ped driver,bool inView,ULONGLONG now){
        if(chase.car!=car || chase.person!=driver)chase={car,driver,{},0,now+10000,false};
        if(!inView){
            if(chase.sight && now-chase.sight>=3000 && !chase.lost){
                IntelReport event{Kind::Lost,L"Visual lost. Last seen ",{"intel-lost"}};
                location(event,chase.last,roadHash(chase.last),streetFile());
                event.text+=L".";submit(std::move(event));
                chase.lost=true;
            }
            return; // Never reveal live coordinates or a bearing through cover.
        }
        const auto at=position(car);
        if(!std::isfinite(at.x) || !std::isfinite(at.y))return;
        if(!chase.sight || now-chase.sight>1600){
            if(chase.lost)chase.next=(std::max)(chase.next,now+1000);
        }else if(now>=chase.next){
            const auto direction=movement(chase.last,at);
            IntelReport event{Kind::Pursuit,L"Pursuit update. ",{"intel-move",direction.key}};
            event.text+=direction.text;event.text+=L", ";
            location(event,at,roadHash(at),streetFile());
            event.text+=L".";
            submit(std::move(event));
            chase.next=now+15000;
        }
        chase.travel=chase.sight && now-chase.sight<=1600?
            Vector3{at.x-chase.last.x,at.y-chase.last.y,0,0}:Vector3{};
        chase.sight=now;chase.last=at;chase.lost=false;
    }
    void tick(Ped me,bool duty,unsigned id,const PriorityScene& scene,ULONGLONG now,Reader read=readPlate){
        if(!duty || id!=generation){
            if(lookoutPin.id)lookoutPin.update("",{},"blip_style_mission");
            *this={};generation=id;nextLookout=now+10000;
        }
        if(!duty)return;
        const bool ready=exists(me) && !IS_PED_DEAD_OR_DYING(me,FALSE);
        if(bulletin.car.valid() && (now>=bulletin.expires || !exists(bulletin.car))){
            if(!bulletin.announced && now<markThrough)nextLookout=now+30000;
            fleetSample(bulletin.announced?"BOLO / closed after hit":"BOLO / expired or vehicle left before hit");
            bulletin={};
        }
        if(markThrough && (!ready || !bulletin.car.valid() || now>=markThrough || trafficStop.driver.valid() || scene.call)){
            markThrough=0;
        }
        if(!markThrough && lookoutPin.id)lookoutPin.update("",{},"blip_style_mission");
        if(!ready)return;
        if(markThrough && now>=refreshAt){
            refreshAt=now+500;
            if(HAS_ENTITY_CLEAR_LOS_TO_ENTITY(me,bulletin.car,TRUE,FALSE)){
                std::wstring current;
                if(read(bulletin.car,current) && matches(id,bulletin.car,current))
                    lookoutPin.update("BOLO vehicle",position(bulletin.car),"blip_style_mission",false,"blip_car",true);
            }
        }
        if(trafficStop.pursuit && !trafficStop.leftVehicle && trafficStop.generation==id && trafficStop.sameDriver()){
            const auto ped=trafficStop.driver;
            track(trafficStop.vehicle,ped,HAS_ENTITY_CLEAR_LOS_TO_ENTITY(me,ped,TRUE,FALSE),now);
            return;
        }
        if(scene.call && scene.generation==id && scene.driveIssued && exists(scene.vehicle)){
            const auto index=scene.marketCrew?scene.wheelman():size_t{0};
            if(index<incidentPeds.size() && scene.results[index]==PriorityScene::Result::Pending){
                const auto ped=incidentPeds[index];
                if(exists(ped) && GET_PED_IN_VEHICLE_SEAT(scene.vehicle,-1)==ped){
                    track(scene.vehicle,ped,scene.marketCrew?scene.visual(me,ped):scene.hadVisual,now);
                    return;
                }
            }
        }
        chase={};
        if(trafficStop.driver.valid() || stage!=Custody::None || now<nextLookout)return;
        {std::lock_guard<std::mutex> lock(gate);if(id!=shift || !desired.duty || !desired.incident.empty())return;}
        lookout(me,now,read);
    }
};
PatrolIntel patrolIntel;
