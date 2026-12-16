// Series X playeractiongroups.zmt. Story hubs 074c5c69:0B1440 binds a group
// to the focused entity. Poll the group's authored children like 8833c1bc:02A347.
struct FocusActions {
    using Slots=std::array<FieldHint,2>;
    static constexpr uint64_t create=0x4C941FA2C85614FEull,valid=0x930F936E10AE013Eull,
        remove=0xD00BBC05BA38C563ull,modifier=0xCD4EDA6803090AFBull,preset=0x476D759F624BD885ull,
        get=0xE6BEECFBD2FD1986ull,distance=0x48226A6B6C29437Cull;
    // In Test 29 the first two social inputs both showed Space on VODKA.
    // playeractiongroups.zmt A56AF926 pairs the first input with the F slot.
    static constexpr unsigned definitions[]={0,0x61FC3952u,0xA56AF926u};
    static constexpr unsigned keys[]={0xFA7CD27Fu,0xB001E5EDu};
    int group=0;
    std::array<int,2> children{};
    Slots shown{};
    ULONGLONG retryAt=0,nextGrant=0;
    bool held=false;
    static Slots options(FieldHint hint,TargetPrompt prompt,unsigned generation) {
        Slots rows{};
        if(hint.native || hint.car.valid() || (hint.ped.valid() && hint.generation!=generation))return rows;
        if(hint.ped.valid() && (hint.action==Action::RequestEMS || hint.action==Action::Coroner)){
            rows[0]=hint;
            return rows;
        }
        size_t n=0;
        if(prompt.ped.valid()){
            const auto add=[&](Action a){rows[n++]={a,prompt.ped,{},nullptr,generation};};
            // Search becomes available on surrender. A failed hands-up
            // check can also offer a repeat Freeze at that point.
            if(prompt.mask&(EscortPrompt|StopEscortPrompt))add(Action::Drag);
            else if((prompt.mask&FreezePrompt) && !(prompt.mask&SearchPrompt))add(Action::Freeze);
            else if(prompt.mask&CuffPrompt)add(Action::Cuff);
            if(prompt.mask&SearchPrompt)add(Action::Search);
        }
        if(n<rows.size() && hint.ped.valid() && hint.action==Action::AskID &&
           (!n || rows[0].ped==hint.ped))rows[n]=hint;
        return rows;
    }
    static const char* name(Action a){
        switch(a){
        case Action::RequestEMS:return "Call EMS";
        case Action::Coroner:return "Request coroner";
        case Action::AskID:return "Request ID  |  [H] Talk";
        case Action::Freeze:return "Freeze";
        case Action::Cuff:return "Cuff";
        case Action::Drag:return "Escort";
        case Action::Search:return "Search";
        default:return "";
        }
    }
    void clear(){
        if(group && vh::invoke<bool>(valid,group))vh::invoke<void>(remove,group);
        group=0;children={};shown={};held=false;
    }
    std::optional<FieldHint> poll(FieldHint hint,TargetPrompt prompt,unsigned generation,ULONGLONG now,
                                  bool (*label)(int,const char*)=promptLabel::set){
        const auto rows=options(hint,prompt,generation);
        if(!rows[0].ped.valid() || !exists(rows[0].ped)){clear();return {};}
        if(group && (!std::equal(rows.begin(),rows.end(),shown.begin(),WorldInteraction::same) ||
                     !vh::invoke<bool>(valid,group)))clear();
        if(!group){
            if(now<retryAt)return {};
            retryAt=now+600;
            for(auto fn:{create,valid,remove,modifier,preset,get,distance,WorldInteraction::valid,WorldInteraction::completed,WorldInteraction::grant})
                if(!vh::runtime.exists(fn))return {};
            size_t n=0;
            while(n<rows.size() && rows[n].ped.valid())++n;
            group=vh::invoke<int>(create,definitions[n],Vector3{},rows[0].ped,Vector3{},TRUE,FALSE,0,FALSE,FALSE);
            if(!group || !vh::invoke<bool>(valid,group)){group=0;fleetSample("Focus / group declined");return {};}
            vh::invoke<void>(modifier,group,0xf98fe819u);
            vh::invoke<void>(preset,group,0xcda0f2c4u);
            for(size_t i=0;i<n;++i){
                const int child=vh::invoke<int>(get,group,keys[i]);
                const char* text=rows[i].action==Action::Drag && (prompt.mask&StopEscortPrompt)?"Stop escort":name(rows[i].action);
                if(!child || !vh::invoke<bool>(WorldInteraction::valid,child) || !label(child,text)){
                    clear();fleetSample("Focus / child or label declined");return {};
                }
                vh::invoke<void>(distance,child,0x2eeead62u);
                children[i]=child;
            }
            // A valid handle and a visible caption can still be disabled.
            // 074c5c69:139330/13933B and 07876A grant the individual children.
            for(int child:children)if(child)vh::invoke<void>(WorldInteraction::grant,child);
            nextGrant=now+500;
            shown=rows;
            fleetSample((std::string("Focus / registered / ")+name(rows[0].action)+" / "+std::to_string(n)).c_str());
            return {};
        }
        std::optional<FieldHint> pressed;
        for(size_t i=0;i<children.size() && children[i];++i){
            if(!vh::invoke<bool>(WorldInteraction::valid,children[i])){clear();retryAt=now+350;return {};}
            if(vh::invoke<bool>(WorldInteraction::completed,children[i]))pressed=shown[i];
        }
        if(!pressed && now>=nextGrant){
            for(int child:children)if(child)vh::invoke<void>(WorldInteraction::grant,child);
            nextGrant=now+500;
        }
        if(std::exchange(held,pressed.has_value()) || !pressed)return {};
        retryAt=now+500;
        fleetSample((std::string("Focus / selected / ")+name(pressed->action)).c_str());
        return pressed;
    }
};
