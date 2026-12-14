// Temporary script request at the Key Lento 24/7 only. The hours badge is
// independent of the physical lock. Never use a map GUID as a runtime ID.
struct ShopDoors {
    static constexpr uint64_t fromObject=0x00D31BCE46639701ull,registered=0xFE4F0AC3A113154Bull;
    static constexpr uint64_t physics=0x03F702CB2068322Bull,locked=0x3ADEA79DDF95AD81ull;
    static constexpr uint64_t request=0x395269F19E3F424Eull,clear=0xADC134C21B0AB75Dull;
    static constexpr uint64_t cast=0x5CE1AA79C886F927ull,read=0xAEF704E212175383ull;
    static constexpr uint64_t isObject=0x5C8A0210F5D85AB9ull;
    // ky_metadata / 774151ae78cac147, 1.12 m single hinged storefront door.
    static constexpr Vector3 hinge=PriorityScene::marketHinge;
    static constexpr uint64_t frontModel=0x6a4fe27d79dd3e99ull; // 0712DA85 in ztyp
    static constexpr uint64_t closest=0xB6C9BC961EBC05DDull;
    int ray=0;
    uint64_t owned=0,observed=0;
    unsigned generation=0,probes=0,checks=0,pendingReads=0,retries=0;
    bool unlocked=false,seen=false,missing=false,entered=false;
    static void trace(const char* action,uint64_t id) {
        char text[128];
        sprintf_s(text,"Store door / %s / %016llX",action,id);
        fleetSample(text);
    }
    Entity entrance(Ped me) {
        // 4f929213:004b82-004ba8 passes packed position, radius and the
        // full model key. Never pass the shorter archetype hash as a key.
        Entity obj{};
        if(!ray && vh::runtime.exists(closest) && vh::runtime.exists(ShopBag::isObjectModel) &&
           vh::invoke<bool>(ShopBag::isObjectModel,frontModel)){
            obj=vh::invoke<Entity>(closest,hinge,2.f,frontModel,TRUE,FALSE,TRUE);
            if(matches(obj))return obj;
        }
        // Cross the actual panel, alternating directions and heights for glass
        // and hardware. Ignore the officer and do not ignore see-through hits.
        const float dx=probes%2 ? .85f : -.85f;
        const float z=hinge.z+(probes%4<2 ? 1.03f : .32f);
        const Vector3 from{-2003.49f+dx,-5352.95f,z,0},to{from.x-2*dx,from.y,z,0};
        if(!ray)ray=vh::invoke<int>(cast,from,to,17,me,0);
        if(!ray)return {};
        alignas(16) uint64_t hit=0;
        alignas(16) Entity result{};
        alignas(16) std::array<float,8> at{},normal{};
        const auto state=vh::invoke<unsigned>(read,ray,&hit,at.data(),normal.data(),&result,FALSE);
        if(state==1 && ++pendingReads<4)return {};
        pendingReads=0;
        ray=0;
        return state==2 && hit && matches(result)?result:Entity{};
    }
    bool matches(Entity obj) const {
        if(!exists(obj) || !vh::invoke<bool>(isObject,obj) || !(distance(position(obj),hinge)<1.4f))return false;
        const auto model=vh::invoke<uint64_t>(modelOf,obj);
        if(model==frontModel)return true;
        if(probes<=4)trace("unexpected model",model);
        return false;
    }
    void update(Ped me,bool duty,unsigned shiftId) {
        const bool active=duty && exists(me) && !IS_PED_DEAD_OR_DYING(me,FALSE);
        const auto here=active?position(me):Vector3{};
        const float range=active?distance(here,hinge):100.f;
        if(!active || !(range<=32.f) || generation!=shiftId) {
            // 08d17348:2b8f2f releases the script request. Do not force the
            // original lock back on if normal opening hours began meanwhile.
            if(owned && vh::invoke<bool>(registered,owned)){
                vh::invoke<void>(clear,owned,TRUE);
                trace("released",owned);
            }
            *this={};
            generation=shiftId;
            if(!active || !(range<=32.f))return;
        }
        if(!entered && IS_PED_ON_FOOT(me) && PriorityScene::insideMarket(here)){
            fleetSample("Store door / officer inside KL sales room");
            entered=true;
        }
        if(owned) {
            if(!vh::invoke<bool>(registered,owned)){
                trace("unregistered",owned);
                owned=observed=0;checks=retries=0;unlocked=false;seen=false;
            } else {
                const bool now=!vh::invoke<bool>(locked,owned);
                if(now!=unlocked) {
                    trace(now?"unlock confirmed":"relocked",owned);
                    unlocked=now;
                }
                if(now){checks=0;return;}
                if(checks<4 && ++checks==4)trace("still locked",owned);
                // A schedule change can re-lock a previously confirmed door.
                // Revalidate at the actual entrance, never spam requests, and
                // keep ownership so departure still clears the script request.
                if(checks==4 && retries<2 && range<=5.f && (++probes%3)==0 && IS_PED_ON_FOOT(me) &&
                   vh::invoke<bool>(physics,owned)){
                    const auto panel=entrance(me);
                    if(panel.valid() && vh::invoke<uint64_t>(fromObject,panel)==owned){
                        vh::invoke<void>(request,owned,TRUE,1,0,0);
                        ++retries;checks=0;
                        trace("retry verified panel",owned);
                    }
                }
                return;
            }
        }
        if(range>14.f || !IS_PED_ON_FOOT(me))return;
        // While business hours keep the door open, a cheap readback replaces
        // a model lookup or shape cast. Reconfirm the panel before any write.
        if(observed && vh::invoke<bool>(registered,observed) &&
           vh::invoke<bool>(physics,observed) && !vh::invoke<bool>(locked,observed))return;
        observed=0;
        ++probes;
        if(probes==1)fleetSample("Store door / on duty at KL entrance");
        if(probes==10 && !seen)fleetSample("Store door / no confirmed entrance yet");
        if(probes>12 && probes%3)return;
        const auto obj=entrance(me);
        if(!obj.valid())return;
        const auto id=vh::invoke<uint64_t>(fromObject,obj);
        if(!id || !vh::invoke<bool>(registered,id) || !vh::invoke<bool>(physics,id)) {
            if(probes<=4)trace("waiting for registration or physics",id);
            return;
        }
        if(!vh::invoke<bool>(locked,id)){
            if(!seen)trace("already unlocked",id);
            seen=true;observed=id;
            return;
        }
        if(!vh::runtime.exists(clear))throw vh::Missing{clear};
        // 78bc8dd8:009be1 and d7fa93b8:02618e, mask 1 with lock bit clear.
        vh::invoke<void>(request,id,TRUE,1,0,0);
        owned=id;
        trace("unlock requested",id);
    }
};
