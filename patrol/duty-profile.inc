// Series X 1.0.2.1 temperament calls. Character name keys differ from
// persistent ped records. See Kerosene criminal.cpp and Native-label-review.csv.
struct DutyProfile {
    static constexpr unsigned jason=0x257E5BACu;
    static constexpr uint64_t scoreOf=0xDBC5FD94E329B1B7ull,conditionOf=0x8E7E5529D775CC9Full,
        setScore=0x4FA3A918D3A62600ull,setCondition=0xB99BA0E3611EFFBBull;
    static constexpr uint64_t tierOf=0x6FD083FFCF8D1155ull;
    struct Values {float score;int condition;};
    static bool ready(){
        // An unresolved story record also returns score 0, condition 0.
        const int tier=vh::invoke<int>(tierOf,jason);
        return tier==2 || tier==4 || tier==5 || tier==7;
    }
    static Values read(){
        return {vh::invoke<float>(scoreOf,jason),vh::invoke<int>(conditionOf,jason)};
    }
    static bool valid(Values value){
        return value.score>=-100.f && value.score<=10.f && value.condition>=0 && value.condition<=3;
    }
    Ped owner{};
    Values baseline{};
    unsigned generation=0;
    ULONGLONG next=0;
    bool disabled=false;

    void unavailable(unsigned shiftId){
        if(!disabled)fleetSample("Profile / Jason lock unavailable / no more writes this shift");
        owner={};disabled=true;generation=shiftId;
    }
    void update(bool duty,unsigned shiftId,ULONGLONG now){
        if(!duty && !owner.valid())return;
        if(shiftId!=generation){disabled=false;next=0;}
        if(disabled || (duty && now<next))return;
        next=now+150;
        if(!owner.valid()){
            generation=shiftId;
            for(auto id:{scoreOf,conditionOf,setScore,setCondition,tierOf,0x9A7C26AEB0891C98ull,0x9351E011CE38F58Eull})
                if(!vh::runtime.exists(id)){unavailable(shiftId);return;}
        }
        const auto actor=PLAYER_PED_ID();
        const auto story=persistentPed(0x072b3ff4u);
        if(owner.valid() && (owner!=story || !exists(owner))){
            // Never replay a saved value into a different game session.
            fleetSample("Profile / Jason record changed / discarded lock");
            owner={};return;
        }
        if(!owner.valid()){
            if(actor!=story || !exists(actor) || !ready())return;
            baseline=read();
            if(!valid(baseline)){unavailable(shiftId);return;}
            owner=actor;
            next=0;
            fleetSample("Profile / Jason duty lock acquired");
            return;
        }
        // One final comparison on exit, even inside the polling interval.
        const bool release=!duty || shiftId!=generation || actor!=owner;
        if(!ready()){
            if(release)unavailable(shiftId);
            return;
        }
        next=0; // Check once per duty fiber frame while locked.
        const auto current=read();
        if(!valid(current)){unavailable(shiftId);return;}
        const bool changed=current.condition!=baseline.condition;
        if(changed || current.score!=baseline.score){
            if(changed)vh::invoke<void>(setCondition,jason,baseline.condition);
            if(current.score!=baseline.score || vh::invoke<float>(scoreOf,jason)!=baseline.score)
                vh::invoke<void>(setScore,jason,baseline.score);
            const auto after=read();
            if(after.condition!=baseline.condition || after.score!=baseline.score){
                fleetSample("Profile / Jason restore failed readback");
                unavailable(shiftId);return;
            }
            fleetSample("Profile / Jason drift restored and verified");
        }
        if(release){
            owner={};next=0;
            fleetSample("Profile / Jason duty lock released / original values verified");
        }
    }
};
