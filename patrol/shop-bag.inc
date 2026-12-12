struct ShopBag {
    // prop_am_con_bag_player_duffle_01a, using ViceHook's 64-bit runtime model key.
    static constexpr uint64_t model=0xcc8b2ec5037e818dull;
    static constexpr uint64_t isObjectModel=0xF3059961D8B11E46ull,isObject=0x5C8A0210F5D85AB9ull,erase=0x78DD3D9C6CE6EBD9ull;
    Object object{};
    Ped holder{};
    void clear() {
        if(exists(object) && vh::invoke<bool>(isObject,object)){
            if(exists(holder) && IS_ENTITY_ATTACHED_TO_ENTITY(object,holder) && vh::runtime.exists(0x4071352C9B321629ull))
                DETACH_ENTITY(object,TRUE,FALSE);
            vh::invoke<void>(erase,&object);
        }
        holder={};object={};
    }
    void give(Ped carrier) {
        if(!vh::runtime.spawnObject || !exists(carrier))return;
        for(auto id:{isObjectModel,isObject,modelOf,erase,0x3893EDB145357016ull,0x54F86920946442C7ull,0x6B68FAC1EAB5C3ADull,0xF6BAC47309907DF6ull})
            if(!vh::runtime.exists(id))return;
        if(!vh::invoke<bool>(isObjectModel,model))return;
        const int hand=GET_ENTITY_BONE_INDEX_BY_NAME(carrier,static_cast<int>(style("SKEL_R_Hand")));
        if(hand<=0)return;
        if(!vh::runtime.spawnObject(model,position(carrier),&object) || !exists(object) || !vh::invoke<bool>(isObject,object) ||
           !exists(carrier) || vh::invoke<uint64_t>(modelOf,object)!=model) {clear();return;}
        vh::invoke<void>(0xF6BAC47309907DF6ull,object,FALSE,FALSE,FALSE);
        if(vh::runtime.exists(0x37B27ED0E86B4B03ull))vh::invoke<void>(0x37B27ED0E86B4B03ull,object,TRUE);
        holder=carrier;
        ATTACH_ENTITY_TO_ENTITY(object,carrier,hand,{.02f,0,-.14f,0},{},FALSE,FALSE,FALSE,FALSE,2);
        // Allow a streaming tick before the scene checks attachment.
    }
};
