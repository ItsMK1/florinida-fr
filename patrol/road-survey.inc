// 1.1.0: how far the officer would really drive to each call point. The game's own route planner answers a few frames after
// it is asked, so the radio asks first and offers the call once the answers are in.
struct RoadSurvey {
    // Series X 1.0.2.1: the "ETA" adds up the metres between the route's points. An id of -1 is no route.
    static constexpr uint64_t start=0x547C02B702A44CA5ull,ready=0xC3486628DBF6EAFBull,length=0x6111FBB121476EE9ull,remove=0x04D9119AB6F82F1Bull,
        mapRoute=0x41605FF979625534ull,mapLength=0x0A37557A444BA3C3ull;
    struct Route {int id=-1;size_t at=0;ULONGLONG since=0;};
    gps::Position from{};
    std::vector<gps::Position> to;
    std::vector<float> road;
    std::array<Route,4> routes{};
    size_t next=0;
    ULONGLONG until=0,nextMap=0;

    static void drop(Route& r){if(r.id!=-1)vh::invoke<void>(remove,std::exchange(r.id,-1));}
    void tick(ULONGLONG now){
        const auto has=[](std::initializer_list<uint64_t> ids){return std::all_of(ids.begin(),ids.end(),[](uint64_t id){return vh::runtime.exists(id);});};
        if(now>=nextMap){
            nextMap=now+500;
            shownRouteMetres=has({mapRoute,mapLength}) && vh::invoke<bool>(mapRoute)?vh::invoke<int>(mapLength):-1;
            roadsWork=has({start,ready,length,remove});
        }
        if(!roadsWork)return;
        std::optional<RoadAsk> asked;
        {std::lock_guard<std::mutex> lock(gate);asked=std::exchange(roadAsk,std::nullopt);}
        if(asked){
            for(auto& r:routes)drop(r);
            from=asked->from;to=std::move(asked->to);road.assign(to.size(),-1.f);next=0;until=now+2500;
        }
        if(to.empty())return;
        bool working=false;
        for(auto& r:routes){
            if(r.id!=-1){
                const bool in=vh::invoke<bool>(ready,r.id);
                if(in)road[r.at]=vh::invoke<float>(length,r.id);
                else if(now<until && now-r.since<1000){working=true;continue;} // no road leads there, or it is still looking
                drop(r);
            }
            if(now>=until || next>=to.size())continue;
            const auto at=next++;
            const int id=vh::invoke<int>(start,Vector3{from.x,from.y,from.z,0},Vector3{to[at].x,to[at].y,to[at].z,0});
            if(id!=-1)r={id,at,now};
            working=true;
        }
        if(working)return;
        to.clear();
        std::lock_guard<std::mutex> lock(gate);
        if(!roadAsk)roadAnswer=std::move(road);
    }
} roadSurvey;
