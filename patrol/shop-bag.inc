struct ShopBag {
    // prop_am_con_bag_player_duffle_01a, using ViceHook's 64-bit runtime model key.
    static constexpr uint64_t model=0xcc8b2ec5037e818dull;
    // prop_am_banana_01a (7e2afdb7), layout entity e26a849f.
    static constexpr uint64_t bananaModel=0x97007209bc5b542bull;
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
    void drop() {
        if(!holder.valid())return;
        if(!exists(object) || !exists(holder) || !IS_ENTITY_ATTACHED_TO_ENTITY(object,holder) ||
           !vh::runtime.exists(0x4071352C9B321629ull)){clear();return;}
        DETACH_ENTITY(object,TRUE,TRUE);
        if(IS_ENTITY_ATTACHED_TO_ENTITY(object,holder)){clear();return;}
        vh::invoke<void>(0xF6BAC47309907DF6ull,object,TRUE,TRUE,FALSE);
        holder={}; // Retain the object handle for scene cleanup.
    }
    void give(Ped carrier,bool fruit=false) {
        if(!vh::runtime.spawnObject || !exists(carrier))return;
        const auto key=fruit?bananaModel:model;
        for(auto id:{isObjectModel,isObject,modelOf,erase,0x3893EDB145357016ull,0x54F86920946442C7ull,0x6B68FAC1EAB5C3ADull,0xF6BAC47309907DF6ull})
            if(!vh::runtime.exists(id))return;
        if(!vh::invoke<bool>(isObjectModel,key))return;
        const int bone=GET_ENTITY_BONE_INDEX_BY_NAME(carrier,static_cast<int>(style(fruit?"SKEL_R_Hand":"SKEL_Spine3")));
        if(bone<=0)return;
        if(!vh::runtime.spawnObject(key,position(carrier),&object) || !exists(object) || !vh::invoke<bool>(isObject,object) ||
           !exists(carrier) || vh::invoke<uint64_t>(modelOf,object)!=key) {clear();return;}
        vh::invoke<void>(0xF6BAC47309907DF6ull,object,FALSE,FALSE,FALSE);
        if(vh::runtime.exists(0x37B27ED0E86B4B03ull))vh::invoke<void>(0x37B27ED0E86B4B03ull,object,TRUE);
        holder=carrier;
        const Vector3 offset=fruit?Vector3{.02f,.025f,-.02f,0}:Vector3{-.06f,-.24f,-.08f,0};
        ATTACH_ENTITY_TO_ENTITY(object,carrier,bone,offset,{},FALSE,FALSE,FALSE,FALSE,2);
        // Allow a streaming tick before the scene checks attachment.
    }
};
