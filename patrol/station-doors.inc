// MK: Hamlet PD's locked staff doors open normally, with no break-in prompt. Same script request as the 24/7 door
// (shop-doors.inc). A ray never returned a door in any session, so nearby objects are searched. Only a door the game itself offers to break; cells and other locked doors stay as they are.
struct StationDoors {
    using Shop=ShopDoors;
    static constexpr uint64_t breachable=0xFB6559CAAF4BB56Bull;
    static constexpr float range=60.f,reach=5.f;
    struct Door {uint64_t id;ULONGLONG asked;bool ours,told;};
    std::vector<Door> doors;
    size_t most=0;
    bool swept=false;
    ULONGLONG next=0;
    static void trace(const char* what,uint64_t id){
        char line[96];
        sprintf_s(line,"Station door / %s / %016llX",what,id);
        fleetSample(line);
    }
    void release(){
        const auto held=std::exchange(doors,{});
        most=0;swept=false;
        for(const auto& door:held)if(door.ours && vh::invoke<bool>(Shop::registered,door.id)){
            vh::invoke<void>(Shop::clear,door.id,TRUE);
            trace("released",door.id);
        }
    }
    void found(uint64_t id,ULONGLONG now){
        if(!id || !vh::invoke<bool>(Shop::registered,id))return;
        const bool locked=vh::invoke<bool>(Shop::locked,id);
        const auto known=std::find_if(doors.begin(),doors.end(),[&](const Door& door){return door.id==id;});
        if(known!=doors.end()){
            if(known->ours && !known->told && now-known->asked>=500){
                known->told=true;
                trace(locked?"still locked":"open",id);
            }
            if(known->ours && locked && now-known->asked>=2000){ // locked again, or streamed out and back
                known->asked=now;
                vh::invoke<void>(Shop::request,id,TRUE,1,0,0);
            }
            return;
        }
        if(!locked)return;
        const bool ours=vh::invoke<bool>(breachable,id);
        doors.push_back({id,now,ours,false});
        if(ours)vh::invoke<void>(Shop::request,id,TRUE,1,0,0); // lock bit clear, as in shop-doors.inc
        trace(ours?"unlock requested":"locked, no break-in option, left alone",id);
    }
    void tick(Ped me,ULONGLONG now){
        if(now<next)return;
        next=now+250;
        if(!exists(me))return;
        const auto& desk=sites.rows[agency::hamlet][Duty].p;
        if(distance(position(me),{desk.x,desk.y,desk.z,0})>range){if(swept)release();return;}
        for(const auto id:{Shop::fromObject,Shop::registered,Shop::locked,Shop::request,Shop::clear,breachable})if(!vh::runtime.exists(id))return;
        if(!IS_PED_ON_FOOT(me) || IS_PED_DEAD_OR_DYING(me,FALSE))return;
        const auto things=objectsNear(position(me),reach,256);
        size_t seen=0;
        for(const auto thing:things)if(const auto id=vh::invoke<uint64_t>(Shop::fromObject,thing)){++seen;found(id,now);}
        if(!std::exchange(swept,true) || seen>most){
            most=(std::max)(most,seen);
            char line[96];
            sprintf_s(line,"Station door / sweep / objects %zu / doors %zu",things.size(),seen);
            fleetSample(line);
        }
    }
} stationDoors;
