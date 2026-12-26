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
    static constexpr float maxSpanMismatch=.100f;
    // Test 13. A settled fit is refitted only after the hands hold a new
    // plausible span. Width changes above poseDrift restart the wait.
    static constexpr float poseDrift=.010f;
    static constexpr unsigned maxRefits=3;
    static constexpr ULONGLONG refitCooldown=4000,refitSettle=1000,refitMeasure=3000;
    // Test 10: 2 s after a good fit, plausible hands (.052-.164 m) left a ring .141-.210 m off, beyond
    // any ringLimit (<= .070). A ring that far off skips the cooldown; stability, budget, rollback stay.
    static constexpr float farRing=.100f;
    Object item{};
    int wrist=0,leftWrist=0;
    ULONGLONG checkAt=0;
    enum class Fit { Measure, Check, CheckAlternate, Settled };
    Fit fit=Fit::Measure;
    Vector3 span{}; // right to left in the right hand's frame
    bool verified=false,logged=false;
    // Last accepted fit. A refit that can't complete restores it.
    Vector3 settledSpan{};
    bool settledBoth=false,settledAlternate=false;
    unsigned refits=0;
    ULONGLONG settledAt=0,staleSince=0,measureUntil=0;
    float staleWidth=-1.f;
    // Test 10: the left ring sat ~14 cm off on samples after a good fit, and the log only records a
    // change of fit, not why no refit followed. The chain is rigid on the right hand, so any change of
    // the left hand relative to it moves the left ring; the refit gates decide. Each gate that keeps a
    // settled fit that no longer fits is logged once per settled fit (at most four lines).
    unsigned heldLogged=0;
    void explainHeld(Ped holder,unsigned bit,const char* heldGate,float hands,float rightRing,float leftRing,float off,float allowed){
        if(heldLogged&bit)return;
        heldLogged|=bit;
        char line[136];
        sprintf_s(line,"settled fit off / %s / hands %.3f / rings %.3f %.3f / mismatch %.3f of %.3f / refits %u",
                  heldGate,hands,rightRing,leftRing,off,allowed,refits);
        note(holder,line);
    }

    static void note(Ped holder,const char* what){
        char line[200];
        sprintf_s(line,"Custody / cuff prop / ped %llu / %s",static_cast<unsigned long long>(holder.a),what);
        fleetSample(line);
    }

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
    void settle(ULONGLONG now,bool both){
        if(both){settledSpan=span;settledAlternate=fit==Fit::CheckAlternate;}
        settledBoth=both;
        fit=Fit::Settled;settledAt=now;staleSince=measureUntil=0;heldLogged=0;
    }
    // Reapply the last accepted attachment without another check.
    void restoreSettled(Ped holder,ULONGLONG now,const char* why){
        if(settledBoth){span=settledSpan;pinBoth(holder,now,settledAlternate);}
        else pinRight(holder,now);
        fit=Fit::Settled;settledAt=now;staleSince=measureUntil=0;heldLogged=0;
        note(holder,why);
    }
    void issue(Ped holder,ULONGLONG now){
        if(item.valid() || !vh::runtime.spawnObject || !exists(holder) || !IS_PED_CUFFED(holder))return;
        for(auto id:{objectCheck,objectType,model,erase,visible,show,collision,0x3893EDB145357016ull,
                0xCB97E35A7D305AF1ull,0x54F86920946442C7ull,0x6B68FAC1EAB5C3ADull,0x4071352C9B321629ull})
            if(!vh::runtime.exists(id)){note(holder,"native unavailable");return;}
        if(!vh::invoke<bool>(objectCheck,cuffsModel)){note(holder,"object unrecognized");return;}
        wrist=GET_ENTITY_BONE_INDEX_BY_NAME(holder,static_cast<int>(style("SKEL_R_Hand")));
        if(wrist<=0 || wrist>=1024){note(holder,"no wrist");return;}
        leftWrist=GET_ENTITY_BONE_INDEX_BY_NAME(holder,static_cast<int>(style("SKEL_L_Hand")));
        if(leftWrist<=0 || leftWrist>=1024 || leftWrist==wrist)leftWrist=0;
        const auto at=GET_WORLD_POSITION_OF_ENTITY_BONE(holder,wrist);
        if(!(distance(at,position(holder))<2.3f)){note(holder,"invalid wrist");return;}
        if(!vh::runtime.spawnObject(cuffsModel,at,&item) || !owned() || !exists(holder) || !IS_PED_CUFFED(holder)){
            clear(holder);note(holder,"spawn unconfirmed");return;
        }
        vh::invoke<void>(collision,item,FALSE,FALSE,FALSE);
        vh::invoke<void>(show,item,TRUE);
        pinRight(holder,now);
    }
    bool hiddenInSeat=false;
    void update(Ped holder,ULONGLONG now,bool seated=false){
        if(!item.valid() || now<checkAt)return;
        if(!owned() || !exists(holder) || !IS_ENTITY_ATTACHED_TO_ENTITY(item,holder)){
            clear(holder);note(holder,"attachment lost");return;
        }
        checkAt=now+500;
        const auto hand=GET_WORLD_POSITION_OF_ENTITY_BONE(holder,wrist);
        const auto pivot=position(item);
        const float gap=distance(pivot,hand);
        const bool checking=fit==Fit::Check || fit==Fit::CheckAlternate;
        if(!logged && !checking && !(gap<.25f)){clear(holder);return;}
        const auto left=leftWrist?GET_WORLD_POSITION_OF_ENTITY_BONE(holder,leftWrist):Vector3{};
        const float width=leftWrist?distance(hand,left):-1.f;
        // The rigid prop cannot bridge the seated pose (Test 1, wrists 318 mm apart).
        // Keep the native restraint. Hide only our prop until a plausible pose returns.
        const bool hide=seated && leftWrist && std::abs(width-2*ringCentre)>maxSpanMismatch+poseDrift;
        if(hide!=hiddenInSeat){
            vh::invoke<void>(show,item,hide?FALSE:TRUE);hiddenInSeat=hide;
            note(holder,hide?"seated wrist span / prop hidden":"seat pose ended / prop restored");
            // The attachment did not change while hidden. Keep its fit state: Measure is only valid
            // after pinRight, so a settled two-ring pin must go through the normal refit.
            if(!hide){staleSince=0;refits=0;}
        }
        if(hide){verified=false;return;}
        const bool canRead=vh::runtime.exists(0x4F1ED7B7E7660CD7ull);
        const float rightGap=canRead?
            distance(GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(item,{ringCentre,0,0,0}),hand):-1.f;
        const float leftGap=canRead && leftWrist?
            distance(GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(item,{-ringCentre,0,0,0}),left):-1.f;
        const bool shown=vh::invoke<bool>(visible,item);
        // Ditto's algemas.rs: centring a rigid pair shares the unavoidable
        // span mismatch between the two wrists. Allow 20 mm of pose error.
        const float mismatch=std::abs(width-2*ringCentre);
        const float ringLimit=fitTolerance+.5f*(std::min)(mismatch,maxSpanMismatch);
        // A centred chain shares the mismatch equally. Test 12 accepted 44/68 mm
        // as a fit, so an off-centre result also fails, without loosening either limit.
        const bool fits=shown && rightGap>=0 && rightGap<=ringLimit && leftGap>=0 && leftGap<=ringLimit &&
            std::abs(rightGap-leftGap)<=fitTolerance;
        if(!logged || fits!=verified){
            char line[160];
            sprintf_s(line,"visible flag %d / hands %.3f m / right ring %.3f m / left ring %.3f m / both fit %d / refits %u",
                      int(shown),width,rightGap,leftGap,int(fits),refits);
            note(holder,line);
            logged=true;
        }
        verified=fits;
        // Keep the original 228 mm first-fit limit. Once both rings have
        // been verified, allow one poseDrift of additional span for the
        // 234-236 mm escort pose. Ring error and symmetry checks still apply.
        const float spanLimit=maxSpanMismatch+(settledBoth?poseDrift:0.f);
        const bool possible=shown && mismatch<=spanLimit &&
            IS_PED_CUFFED(holder) && IS_PED_ON_FOOT(holder);
        if(fit==Fit::Settled){
            // Test 12 settled at about 0.216 m, then the escort pose held the
            // hands 0.236 m apart with one ring 82 mm away. Refit only a pose
            // that stays plausible at one width, within a per-prop budget.
            const bool farOff=rightGap>farRing || leftGap>farRing;
            if(fits || !possible || refits>=maxRefits || (now<settledAt+refitCooldown && !farOff)){
                staleSince=0;
                if(!fits){
                    if(!possible)explainHeld(holder,1,mismatch>spanLimit?"span implausible":!shown?"not shown":
                                             !IS_PED_CUFFED(holder)?"not cuffed":"not on foot",width,rightGap,leftGap,mismatch,spanLimit);
                    else if(refits>=maxRefits)explainHeld(holder,2,"refit budget used",width,rightGap,leftGap,mismatch,spanLimit);
                    else explainHeld(holder,4,"refit cooldown",width,rightGap,leftGap,mismatch,spanLimit);
                }
                return;
            }
            if(!staleSince || !(std::abs(width-staleWidth)<=poseDrift)){
                if(staleSince)explainHeld(holder,8,"pose not stable",width,rightGap,leftGap,mismatch,spanLimit);
                staleSince=now;staleWidth=width;return;
            }
            if(now<staleSince+refitSettle)return;
            ++refits;
            char line[96];
            sprintf_s(line,"refit %u after stable pose change / hands %.3f m",refits,width);
            note(holder,line);
            fit=Fit::Measure;span={};staleSince=0;measureUntil=now+refitMeasure;
            pinRight(holder,now);
            return;
        }
        if(fits){settle(now,checking);return;}
        if(checking){
            const Vector3 middle{(hand.x+left.x)*.5f,(hand.y+left.y)*.5f,(hand.z+left.z)*.5f,0};
            if(fit==Fit::Check && possible && distance(pivot,middle)<.010f && rightGap>ringLimit){
                pinBoth(holder,now,true);
            }else if(measureUntil){
                restoreSettled(holder,now,"refit check failed / restored previous fit");
            }else{
                pinRight(holder,now);
                settle(now,false);
                note(holder,"restored right wrist after fit check");
            }
            return;
        }
        if(measureUntil && now>=measureUntil){
            restoreSettled(holder,now,"refit pose unavailable / restored previous fit");
            return;
        }
        if(!possible || !(rightGap>=0 && rightGap<=fitTolerance+.005f) || !vh::runtime.exists(0xD3651963B68394E5ull)){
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
// Objects around a point, through the title's own item set (proven in game by the trunk search).
std::vector<Entity> objectsNear(Vector3 at,float radius,int most=64){
    constexpr uint64_t create=0xCCDFF9A55E50E9F7ull,valid=0xAC10A3892CF89A2Eull,near_=0xF9ACE1E1A64A83B4ull,size=0x539FE756AA0D1C8Aull,
        item=0xF05489EDD8A5D1D3ull,entity=0x2B1050F111FB3F50ull,destroy=0xEFAB646D8ED43960ull;
    constexpr int objects=3;
    std::vector<Entity> out;
    for(const auto call:{create,valid,near_,size,item,entity,destroy})if(!vh::runtime.exists(call))return out;
    const int set=vh::invoke<int>(create,TRUE);
    if(!vh::invoke<bool>(valid,set))return out;
    vh::invoke<int>(near_,at,radius,set,objects);
    const int count=(std::min)(vh::invoke<int>(size,set),most);
    for(int i=0;i<count;++i){
        const auto thing=vh::invoke<Entity>(entity,vh::invoke<int>(item,i,set));
        if(exists(thing) && vh::invoke<bool>(CuffProp::objectType,thing))out.push_back(thing);
    }
    vh::invoke<void>(destroy,set);
    return out;
}
