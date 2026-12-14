// ViceHook menu/spawnlist.h:8553, prop_am_ped_handcuffs_01a. The restraint
// comes from the game. This object never sets or substitutes for that state.
struct CuffProp {
    static constexpr uint64_t cuffsModel=0x920224233e69e206ull;
    static constexpr uint64_t objectCheck=0xF3059961D8B11E46ull,objectType=0x5C8A0210F5D85AB9ull;
    static constexpr uint64_t model=0x6DEF2C9A2589560Cull,erase=0x78DD3D9C6CE6EBD9ull;
    static constexpr uint64_t visible=0x805BFB3500369134ull,show=0x37B27ED0E86B4B03ull;
    static constexpr uint64_t collision=0xF6BAC47309907DF6ull;
    // am_ld_ped.rpf/920224233e69e206.zdr spans 236 x 84 x 11 mm.
    // Right ring centre is midway between Handcuff_R and Ratchet_R.
    static constexpr float ringCentre=.064f;
    Object item{};
    int wrist=0;
    ULONGLONG checkAt=0;
    bool verified=false;

    bool owned() const {
        return exists(item) && vh::invoke<bool>(objectType,item) && vh::invoke<uint64_t>(model,item)==cuffsModel;
    }
    void clear(Ped holder){
        if(owned()){
            if(exists(holder) && IS_ENTITY_ATTACHED_TO_ENTITY(item,holder))DETACH_ENTITY(item,TRUE,FALSE);
            vh::invoke<void>(erase,&item);
        }
        *this={};
    }
    void issue(Ped holder,ULONGLONG now){
        if(item.valid() || !vh::runtime.spawnObject || !exists(holder) || !IS_PED_CUFFED(holder))return;
        for(auto id:{objectCheck,objectType,model,erase,visible,show,collision,0x3893EDB145357016ull,
                0xCB97E35A7D305AF1ull,0x54F86920946442C7ull,0x6B68FAC1EAB5C3ADull,0x4071352C9B321629ull})
            if(!vh::runtime.exists(id)){fleetSample("Custody / cuff prop / native unavailable");return;}
        if(!vh::invoke<bool>(objectCheck,cuffsModel)){fleetSample("Custody / cuff prop / object unrecognized");return;}
        wrist=GET_ENTITY_BONE_INDEX_BY_NAME(holder,static_cast<int>(style("SKEL_R_Hand")));
        if(wrist<=0 || wrist>=1024){fleetSample("Custody / cuff prop / no wrist");return;}
        const auto at=GET_WORLD_POSITION_OF_ENTITY_BONE(holder,wrist);
        if(!(distance(at,position(holder))<2.3f)){fleetSample("Custody / cuff prop / invalid wrist");return;}
        if(!vh::runtime.spawnObject(cuffsModel,at,&item) || !owned() || !exists(holder) || !IS_PED_CUFFED(holder)){
            clear(holder);fleetSample("Custody / cuff prop / spawn unconfirmed");return;
        }
        vh::invoke<void>(collision,item,FALSE,FALSE,FALSE);
        vh::invoke<void>(show,item,TRUE);
        // The pivot is the chain, not the wrist. SKEL_R_Hand points along
        // local X. Turn the ring normal onto X and place the pivot toward
        // PH_R_WristTop. Attachment rotations are radians (0045711d:002fa5).
        ATTACH_ENTITY_TO_ENTITY(item,holder,wrist,{0,0,ringCentre,0},{0,1.5707963f,0,0},
                                FALSE,FALSE,FALSE,FALSE,2);
        checkAt=now+150;
    }
    void update(Ped holder,ULONGLONG now){
        if(!item.valid() || now<checkAt)return;
        if(!owned() || !exists(holder) || !IS_ENTITY_ATTACHED_TO_ENTITY(item,holder)){
            clear(holder);fleetSample("Custody / cuff prop / attachment lost");return;
        }
        if(!verified){
            const auto hand=GET_WORLD_POSITION_OF_ENTITY_BONE(holder,wrist);
            const float gap=distance(position(item),hand);
            const float ringGap=vh::runtime.exists(0x4F1ED7B7E7660CD7ull)?
                distance(GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(item,{ringCentre,0,0,0}),hand):-1.f;
            const bool shown=vh::invoke<bool>(visible,item);
            char line[160];
            sprintf_s(line,"Custody / cuff prop / attached / visible flag %d / wrist gap %.3f m / ring gap %.3f m",
                      int(shown),gap,ringGap);
            fleetSample(line);
            if(!(gap<.25f)){clear(holder);return;}
            verified=true;
        }
        checkAt=now+500;
    }
} cuffProp;
