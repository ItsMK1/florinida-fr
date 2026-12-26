// 0.8.2: cones and barriers the officer sets down on foot. Loose, so a car knocks them over instead of crashing.
// shortcut: traffic is not told about them, add a road block native once one is proven in game.
struct SceneProps {
    static constexpr uint64_t cone=0x084267254367d7aeull; // prop_am_roadcone_02a
    static constexpr uint64_t barrier=Roadblock::barrierModel;
    static constexpr size_t most=12;
    static constexpr float leftBehind=300.f;
    struct Item { Object prop; uint64_t model; };
    std::vector<Item> items;
    unsigned shift=0;
    ULONGLONG next=0;
    static void take(Item& i){if(Roadblock::owned(i.prop,i.model))vh::invoke<void>(CuffProp::erase,&i.prop);}
    void clear(){for(auto& i:items)take(i);items.clear();}
    std::wstring place(Ped me,uint64_t model,unsigned generation){
        if(!exists(me) || !IS_PED_ON_FOOT(me))return L"Get out of the car to set this down.";
        if(items.size()>=most)return L"All 12 are in use. Remove the cones and barriers first.";
        for(auto id:{CuffProp::objectCheck,CuffProp::objectType,CuffProp::erase,CuffProp::collision,modelOf,RecoveryUnit::bounds,RecoveryUnit::faceRig,Responders::occupiedAt})
            if(!vh::runtime.exists(id))return L"Cones and barriers unavailable on this build.";
        if(!vh::runtime.spawnObject || !vh::invoke<bool>(CuffProp::objectCheck,model))return L"Cones and barriers unavailable on this build.";
        auto at=GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(me,{0,model==barrier?1.8f:1.1f,-1.f,0});
        float x=0,y=0,bottom=0,top=0;
        if(!Roadblock::measure(model,x,y,bottom,top))return L"The game has not loaded this item. Try again.";
        if(!RecoveryUnit::ground(at,at.z))return L"No level ground in front of you.";
        bool taken=vh::invoke<bool>(Responders::occupiedAt,at,.5f,FALSE,TRUE,TRUE,FALSE,FALSE,me,FALSE); // the officer stands this close
        for(const auto& i:items)taken=taken || (exists(i.prop) && std::hypot(position(i.prop).x-at.x,position(i.prop).y-at.y)<(model==barrier || i.model==barrier?1.5f:.6f));
        if(taken)return L"Something is in the way. Step to a clear spot.";
        if(std::isfinite(bottom) && bottom<0.f)at.z+=(std::min)(-bottom,.6f); // a model centred on its origin
        const auto ahead=GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(me,{0,1.f,0,0}),here=position(me);
        Item made{{},model};
        if(!vh::runtime.spawnObject(model,at,&made.prop) || !Roadblock::owned(made.prop,model))return L"Could not set it down. Try again.";
        items.push_back(made);shift=generation;
        vh::invoke<void>(CuffProp::collision,made.prop,TRUE,FALSE,FALSE);
        // The long side lies across the officer's view.
        vh::invoke<void>(RecoveryUnit::faceRig,made.prop,std::atan2(here.x-ahead.x,ahead.y-here.y)+(y>x?1.5707963f:0.f));
        return (model==barrier?L"Barrier set down. ":L"Cone set down. ")+std::to_wstring(items.size())+L" of 12 in use.";
    }
    std::wstring removeAll(){
        if(items.empty())return L"No cones or barriers are out.";
        clear();return L"Cones and barriers removed.";
    }
    void tick(Ped me,bool duty,unsigned generation,ULONGLONG now){
        if(items.empty() || now<next)return;
        next=now+1000;
        if(!duty || generation!=shift){clear();return;}
        if(!exists(me))return;
        const auto here=position(me);
        items.erase(std::remove_if(items.begin(),items.end(),[&](Item& i){
            if(Roadblock::owned(i.prop,i.model) && distance(here,position(i.prop))<leftBehind)return false;
            take(i);return true;
        }),items.end());
    }
} sceneProps;
