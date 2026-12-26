// MK, on or off duty: officers do not notice, shout at or bother the player. Clearing stars and the police-ignore
// flag left the detection outline and the shouting (0.8.2 test 3 and 4). The game's own scripts switch these four
// together, player and TRUE, then FALSE when done (afa2d8b2:00dc3f-00dd84).
struct OfficerCalm {
    static constexpr uint64_t switches[]{0xD8FBD72A131C3CB4ull,  // law detection
        0x7B8DBF7F6AEE79EDull,0x69669A8B7D0EE1EDull,0xB59B3DEC8EFBB72Bull,  // law reactions, witness reports, witnesses
        0xCC94A82A03884C23ull,0xB6D3463D3684A7C8ull}; // all police ignore, no wanted actions: missions switch both on the player
    static constexpr uint64_t mayArrest=0x3F4D07D3293F5738ull; // FALSE while a mission keeps police off (a71512e5, 73e0c081)
    static constexpr uint64_t aware=0xCCDE4ED762A365A5ull,trespassing=0xC5A271146D698CDFull,suspicion=0x54EB353FB695866Dull;
    static void set(Ped who,bool on){
        for(const auto id:switches)if(vh::runtime.exists(id))vh::invoke<void>(id,who,on?TRUE:FALSE);
        if(vh::runtime.exists(mayArrest))vh::invoke<void>(mayArrest,who,on?FALSE:TRUE);
    }
    // What the game still thinks of the player, once per change: names the cause if an outline ever shows again.
    int last=-1;unsigned lines=0;
    void watch(Ped me){
        for(const auto id:{aware,trespassing,suspicion})if(!vh::runtime.exists(id))return;
        const bool seen=vh::invoke<bool>(aware,me),area=vh::invoke<bool>(trespassing,me,7); // 7: 0e8e47d1:110439
        const float doubt=vh::invoke<float>(suspicion,me);
        const int state=int(seen)|int(area)<<1|int(doubt>0.f)<<2;
        if(state==std::exchange(last,state) || lines>=40)return;
        ++lines;
        char line[112];
        sprintf_s(line,"Police / officers aware %d / restricted area %d / suspicion %.2f",int(seen),int(area),doubt);
        fleetSample(line);
    }
};
bool nearbyRoster(Ped me,std::vector<Ped>& roster);
// Inside a station officers still warn, shout and shove at zero stars. The game's own scripts call this every frame
// where a scene must not provoke anyone (32bc00f2:040bbe, 99a94129). Unproven here: the log says whether anyone
// still turned on the player, and from how far.
struct StationCalm {
    static constexpr uint64_t noAgitation=0xAC6DFA7D490B7DAEull,inCombat=0x9959D871B7A60E03ull,
        everyone=0x76DA47ADCB9CF589ull; // SET_EVERYONE_IGNORE_PLAYER
    static constexpr float range=60.f;
    bool inside=false;
    Ped ignored{};
    ULONGLONG next=0;
    int last=0;unsigned lines=0;
    static bool within(Ped me){
        if(!vh::invoke<int>(0xA89B909E4BE89767ull,me))return false; // GET_INTERIOR_FROM_ENTITY
        const auto at=GET_ENTITY_COORDS(me,FALSE);
        const auto& desk=sites.rows[agency::hamlet][Duty].p; // shortcut: the one station with rooms, add the next one here
        return std::hypot(at.x-desk.x,at.y-desk.y,at.z-desk.z)<range;
    }
    void release(){
        const Ped who=std::exchange(ignored,Ped{});
        if(who.valid() && exists(who))vh::invoke<void>(everyone,who,FALSE);
    }
    void tick(Ped me,ULONGLONG now){
        const bool was=std::exchange(inside,within(me));
        if(was!=inside)fleetSample(inside?"Station police / entered / kept calm":"Station police / left");
        if(!inside){last=0;next=0;release();return;}
        if(vh::runtime.exists(noAgitation))vh::invoke<void>(noAgitation);
        if(now<next)return;
        next=now+1000;
        if(vh::runtime.exists(everyone)){vh::invoke<void>(everyone,me,TRUE);ignored=me;} // a mission can switch it back
        if(!vh::runtime.exists(inCombat))return;
        std::vector<Ped> people;
        if(!nearbyRoster(me,people))return;
        int hostile=0;float closest=0.f;
        const auto here=GET_ENTITY_COORDS(me,FALSE);
        for(const auto who:people)if(who!=suspect && !isIncidentPed(who) && vh::invoke<bool>(inCombat,who,me)){
            const auto at=GET_ENTITY_COORDS(who,FALSE);
            const float away=std::hypot(at.x-here.x,at.y-here.y,at.z-here.z);
            if(!hostile++ || away<closest)closest=away;
        }
        if(hostile==std::exchange(last,hostile) || lines>=40)return;
        ++lines;
        char line[112];
        sprintf_s(line,"Station police / %d turned on the player / nearest %.1f m",hostile,closest);
        fleetSample(line);
    }
};
