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
    // Model the other ring as its mirror about the chain pivot.
    static constexpr float ringCentre=.064f,fitTolerance=.020f;
    Object item{};
    int wrist=0,leftWrist=0;
    ULONGLONG checkAt=0;
    enum class Fit { Measure, Check, CheckAlternate, Settled, Restored };
    Fit fit=Fit::Measure;
    Vector3 span{}; // right to left in the right hand's frame
    bool verified=false,logged=false;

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
    void pin(Ped holder,Vector3 offset,Vector3 rotation,ULONGLONG now){
        ATTACH_ENTITY_TO_ENTITY(item,holder,wrist,offset,rotation,FALSE,FALSE,FALSE,FALSE,2);
        verified=false;
        logged=false;
        checkAt=now+150;
    }
    void pinRight(Ped holder,ULONGLONG now){
        // Test 37 measured a 2 mm right-ring gap with this quarter-turn.
        pin(holder,{0,0,ringCentre,0},{0,1.5707963f,0,0},now);
    }
    void pinBoth(Ped holder,ULONGLONG now,bool alternate){
        // Centre the rigid chain and point its +X ring back at the right hand.
        // Pure Y already works in radians. For a compound turn, check the
        // observed result before trusting the engine's axis order.
        const float x=-span.x,y=-span.y,z=-span.z;
        Vector3 turn{};
        if(!alternate){
            turn.x=std::atan2(y,-z);
            turn.y=std::atan2(std::hypot(y,z),x);
        }else{
            turn.y=std::atan2(-z,x);
            turn.z=std::atan2(y,std::hypot(x,z));
        }
        fit=alternate?Fit::CheckAlternate:Fit::Check;
        pin(holder,{span.x*.5f,span.y*.5f,span.z*.5f,0},turn,now);
    }
    void issue(Ped holder,ULONGLONG now){
        if(item.valid() || !vh::runtime.spawnObject || !exists(holder) || !IS_PED_CUFFED(holder))return;
        for(auto id:{objectCheck,objectType,model,erase,visible,show,collision,0x3893EDB145357016ull,
                0xCB97E35A7D305AF1ull,0x54F86920946442C7ull,0x6B68FAC1EAB5C3ADull,0x4071352C9B321629ull})
            if(!vh::runtime.exists(id)){fleetSample("Custody / cuff prop / native unavailable");return;}
        if(!vh::invoke<bool>(objectCheck,cuffsModel)){fleetSample("Custody / cuff prop / object unrecognized");return;}
        wrist=GET_ENTITY_BONE_INDEX_BY_NAME(holder,static_cast<int>(style("SKEL_R_Hand")));
        if(wrist<=0 || wrist>=1024){fleetSample("Custody / cuff prop / no wrist");return;}
        leftWrist=GET_ENTITY_BONE_INDEX_BY_NAME(holder,static_cast<int>(style("SKEL_L_Hand")));
        if(leftWrist<=0 || leftWrist>=1024 || leftWrist==wrist)leftWrist=0;
        const auto at=GET_WORLD_POSITION_OF_ENTITY_BONE(holder,wrist);
        if(!(distance(at,position(holder))<2.3f)){fleetSample("Custody / cuff prop / invalid wrist");return;}
        if(!vh::runtime.spawnObject(cuffsModel,at,&item) || !owned() || !exists(holder) || !IS_PED_CUFFED(holder)){
            clear(holder);fleetSample("Custody / cuff prop / spawn unconfirmed");return;
        }
        vh::invoke<void>(collision,item,FALSE,FALSE,FALSE);
        vh::invoke<void>(show,item,TRUE);
        pinRight(holder,now);
    }
    void update(Ped holder,ULONGLONG now){
        if(!item.valid() || now<checkAt)return;
        if(!owned() || !exists(holder) || !IS_ENTITY_ATTACHED_TO_ENTITY(item,holder)){
            clear(holder);fleetSample("Custody / cuff prop / attachment lost");return;
        }
        checkAt=now+500;
        const auto hand=GET_WORLD_POSITION_OF_ENTITY_BONE(holder,wrist);
        const auto pivot=position(item);
        const float gap=distance(pivot,hand);
        const bool checking=fit==Fit::Check || fit==Fit::CheckAlternate;
        if(!logged && !checking && !(gap<.25f)){clear(holder);return;}
        const auto left=leftWrist?GET_WORLD_POSITION_OF_ENTITY_BONE(holder,leftWrist):Vector3{};
        const float width=leftWrist?distance(hand,left):-1.f;
        const bool canRead=vh::runtime.exists(0x4F1ED7B7E7660CD7ull);
        const float rightGap=canRead?
            distance(GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(item,{ringCentre,0,0,0}),hand):-1.f;
        const float leftGap=canRead && leftWrist?
            distance(GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(item,{-ringCentre,0,0,0}),left):-1.f;
        const bool shown=vh::invoke<bool>(visible,item);
        const bool fits=shown && rightGap>=0 && rightGap<=fitTolerance && leftGap>=0 && leftGap<=fitTolerance;
        if(!logged || fits!=verified){
            char line[196];
            sprintf_s(line,"Custody / cuff prop / visible flag %d / hands %.3f m / right ring %.3f m / left ring %.3f m / both fit %d",
                      int(shown),width,rightGap,leftGap,int(fits));
            fleetSample(line);
            logged=true;
        }
        verified=fits;
        if(fit==Fit::Settled || fit==Fit::Restored)return;
        if(fits){fit=Fit::Settled;return;}
        // Never chase an animation, change custody or add a second pair. If
        // the hand spacing exceeds the rigid span, keep the proven right fit.
        const bool possible=shown && std::abs(width-2*ringCentre)<=2*fitTolerance &&
            IS_PED_CUFFED(holder) && IS_PED_ON_FOOT(holder);
        if(checking){
            const Vector3 middle{(hand.x+left.x)*.5f,(hand.y+left.y)*.5f,(hand.z+left.z)*.5f,0};
            if(fit==Fit::Check && possible && distance(pivot,middle)<.010f && rightGap>fitTolerance){
                pinBoth(holder,now,true);
            }else{
                fit=Fit::Restored;
                pinRight(holder,now);
                fleetSample("Custody / cuff prop / restored right wrist after fit check");
            }
            return;
        }
        if(!possible || !(rightGap>=0 && rightGap<=fitTolerance) || !vh::runtime.exists(0xD3651963B68394E5ull)){
            span={};return;
        }
        // Use the attached object as a probe. Its known +90 degree Y turn
        // maps local (x,y,z) into hand (z,y,-x), independent of world heading.
        const auto r=GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(item,hand);
        const auto l=GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(item,left);
        const Vector3 measured{l.z-r.z,l.y-r.y,r.x-l.x,0};
        if(!(std::abs(distance(r,l)-width)<.005f)){span={};return;}
        const bool stable=distance(span,measured)<.015f;
        span=measured;
        if(stable)pinBoth(holder,now,false);
    }
} cuffProp;
