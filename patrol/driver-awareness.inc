// Driver-local observations. No task ownership, no actor handles kept across ticks.
// Only positively identified static street furniture is remembered. Absence may
// mean streaming has not caught up, so a clear result always expires immediately.
struct DriverAwareness {
    struct Signal { Vector3 at{}; uint64_t model=0; };
    std::array<Signal,6> recent{};
    size_t write=0;
    static constexpr uint64_t signals[]={
        0x025489a6440e433dull, // prop_am_trafficlight_10a
        0x0861849cb4673a40ull, // prop_am_trafficlight_13a
        0x09bee3e5ce7ca027ull, // prop_am_trafficlight_01d
        0x1b6ad4cfa1814959ull, // prop_am_trafficlight_09a
        0x3274e96f3841dd1bull, // prop_am_trafficlight_02d
        0x36d1805863fe8b60ull, // prop_am_trafficlight_05a
        0x431acb97e1427240ull, // prop_am_trafficlight_12d
        0x5c041b6516ad31eeull, // prop_am_trafficlight_01c
        0x5ffb1f8c7003c05bull, // prop_am_trafficlight_12a
        0x660483b33293a5b9ull, // prop_am_trafficlight_01a
        0x676373b23c7a89b0ull, // prop_am_trafficlight_07a
        0x67a0d0f5395e182full, // prop_am_pedcrossing_01a
        0x6cc7f61e0e3106aeull, // prop_am_trafficlight_02a
        0x6d6cb2926af63dd9ull, // prop_am_trafficlight_03a
        0x7cf66d6f461c5259ull, // prop_am_trafficlight_01e
        0x7fcf5f7343ca4967ull, // prop_am_trafficlight_12c
        0x96b1c3831319a25eull, // prop_am_trafficlight_02b
        0x98982daa73d7c719ull, // prop_am_trafficlight_04a
        0xa1d170e5b4f1ace5ull, // prop_am_trafficlight_08a
        0xb604628f5c21d256ull, // prop_am_trafficlight_11a
        0xc2617412a35cef79ull, // prop_am_trafficlight_01b
        0xc8b908f62829fc50ull, // prop_am_trafficlight_09c
        0xd90154ae90a31d26ull, // prop_am_trafficlight_14a
        0xdcadeb2d642f635dull, // prop_am_trafficlight_03b
        0xe992f2437f3290efull, // prop_am_pedcrossing_02a
        0xf48866afc4a53da4ull, // prop_am_trafficlight_15a
        0xf581b1f1a91c11c6ull, // prop_am_trafficlight_01f
    };
    static bool inRange(Vector3 a,Vector3 b,float radius){
        return std::abs(a.z-b.z)<2.5f && std::hypot(a.x-b.x,a.y-b.y)<radius;
    }
    uint64_t crossing(Vector3 at,float halfLength){
        const float radius=halfLength+4.f;
        for(const auto& s:recent)if(s.model && inRange(at,s.at,radius))return s.model;
        if(!vh::runtime.exists(ShopDoors::closest) || !vh::runtime.exists(ShopDoors::isObject) ||
           !vh::runtime.exists(ShopBag::isObjectModel) || !vh::runtime.exists(modelOf))return 0;
        for(const auto key:signals){
            if(!vh::invoke<bool>(ShopBag::isObjectModel,key))continue;
            const auto object=vh::invoke<Entity>(ShopDoors::closest,at,radius,key,TRUE,FALSE,TRUE);
            if(!exists(object) || !vh::invoke<bool>(ShopDoors::isObject,object) ||
               vh::invoke<uint64_t>(modelOf,object)!=key)continue;
            const auto p=position(object);
            if(!inRange(at,p,radius))continue;
            recent[write++%recent.size()]={p,key};
            return key;
        }
        return 0;
    }

    // Shared by civilian stops on the patrol fiber only. A remembered route
    // carries no entity handles or permission to skip today's scene checks.
    struct Experience {
        Vector3 approach{},place{};
        float course=0;
        ULONGLONG seen=0;
        unsigned shiftId=0;
        bool entrance=false,success=false;
    };
    static auto& history(){
        static std::array<Experience,32> items{};
        return items;
    }
    static bool matches(const Experience& e,unsigned shiftId,Vector3 approach,float course,bool entrance){
        return e.seen && e.shiftId==shiftId && e.entrance==entrance &&
               std::abs(std::remainder(e.course-course,6.283185307f))<.42f &&
               inRange(e.approach,approach,entrance?8.f:6.f);
    }
    static void learned(unsigned shiftId,ULONGLONG now,Vector3 approach,Vector3 place,float course,bool entrance,bool success){
        auto& items=history();
        auto* slot=&items.front();
        for(auto& item:items){
            if(matches(item,shiftId,approach,course,entrance)){slot=&item;break;}
            if(item.seen<slot->seen)slot=&item;
        }
        *slot={approach,place,course,now,shiftId,entrance,success};
    }
    static int experience(unsigned shiftId,ULONGLONG now,Vector3 approach,Vector3 place,float course,bool entrance){
        int result=0;
        for(const auto& item:history()){
            if(!matches(item,shiftId,approach,course,entrance) || now<item.seen)continue;
            const auto age=now-item.seen;
            if(!item.success && age<300000)return -1; // cool down a repeated bad approach
            if(item.success && age<900000 && inRange(item.place,place,6.f))result=1;
        }
        return result;
    }
    // Only compare places which passed the geometric and occupancy checks.
    // R17: the earliest sound place wins. Within one 6 m group of distance driven the
    // whole manoeuvre decides, including the second turn and the distance inside a
    // lot. brittle: no room for a 0.3 m miss. Below a fair score is a last resort.
    static constexpr float localGroup=6.f;
    struct Route { float ahead,score; bool entrance; float across=0,inside=0; bool familiar=false,brittle=false; };
    static float convenience(Route r){
        return r.score-.65f*(r.ahead+r.inside)-.4f*std::abs(r.across)-(r.entrance?6.f:0.f)+(r.familiar?3.f:0.f);
    }
    static bool prefer(Route a,Route b,float fair){
        // Fixed groups, not "within 6 m of each other": that would not be transitive.
        auto tier=[&](const Route& r){return r.score<fair?2:r.brittle?1:0;};
        const int first=tier(a),second=tier(b);
        if(first!=second)return first<second;
        // First turn plus the drive inside. By the first turn alone, an entrance 27 m on and 13 m deep beat a
        // direct stop 39 m on, though the car stands no sooner and has a second turn to make.
        auto group=[](const Route& r){return std::floor((r.ahead+r.inside)/localGroup);};
        const float groupA=group(a),groupB=group(b);
        if(groupA!=groupB)return groupA<groupB;
        const float left=convenience(a),right=convenience(b);
        return left!=right?left>right:a.ahead<b.ahead;
    }
};
