struct WorldInteraction {
    static constexpr uint64_t create=0x80354D9FD1E3C19Full, grant=0x1E2183CFA8476A5Bull,
        valid=0xBF3072E0CFFAE89Eull, completed=0xBBCAC00C33D6CC3Cull, remove=0x00F6E2618E1D85F7ull;
    // 0.7.0 Test #5 review 24-25 s: a merged "[H] Talk~n~Request ID" row vanished whenever Cuff
    // and Search filled the group. F stays Request ID; Talk is its own native row (focus-actions.inc
    // B45525E9 trial) and physical H stays the keyboard shortcut.
    static constexpr const char* talkLabel="Request ID";
    FieldHint shown{};
    int id=0;
    bool held=false;
    ULONGLONG retryAt=0,nextGrant=0;
    static bool same(const FieldHint& a,const FieldHint& b) {
        return a.action==b.action && a.ped==b.ped && a.car==b.car && a.generation==b.generation && a.native==b.native &&
            a.anchorY==b.anchorY && a.anchorZ==b.anchorZ;
    }
    void clear() {
        if(id && vh::invoke<bool>(valid,id)) vh::invoke<void>(remove,id);
        id=0; shown={}; held=false;
    }
    std::optional<FieldHint> poll(FieldHint target,ULONGLONG now,bool (*label)(int,const char*)=promptLabel::set) {
        if(id && (!same(shown,target) || !vh::invoke<bool>(valid,id))) clear();
        const bool tow=target.action==Action::MarkTowVehicle;
        if(!target.native || (!tow && target.action!=Action::AskID))return {};
        // The field snapshot can outlive the actor between script frames.
        // Never create, poll completion or re-grant on a vanished anchor.
        const Entity anchor=tow?target.car:target.ped;
        if(!exists(anchor)){clear();return {};}
        if(!id) {
            if(now<retryAt)return {};
            retryAt=now+300;
            // The definition is the game's single-press standalone interaction.
            id=vh::invoke<int>(create,0x86466347u,Vector3{},anchor,Vector3{0,target.anchorY,tow?target.anchorZ:.35f,0},TRUE,FALSE,0,FALSE);
            if(!id){
                if(tow)fleetSample("Tow / native registration declined");
                retryAt=now+1000;return {};
            }
            if(!label(id,tow?"Mark for tow":talkLabel)) {
                if(tow)fleetSample("Tow / native label unavailable");
                vh::invoke<void>(remove,id); id=0; retryAt=now+5000;return {};
            }
            vh::invoke<void>(grant,id);
            shown=target;nextGrant=now+500;
            if(tow)fleetSample("Tow / native interaction granted");
            return {};
        }
        const bool down=vh::invoke<bool>(completed,id);
        // The engine may revoke a grant while a stock door prompt has priority.
        if(!down && now>=nextGrant){vh::invoke<void>(grant,id);nextGrant=now+500;}
        const bool previouslyHeld=std::exchange(held,down);
        if(down && !previouslyHeld) {
            retryAt=now+500;
            return shown;
        }
        return {};
    }
};
