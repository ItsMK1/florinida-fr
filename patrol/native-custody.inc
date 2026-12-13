// ViceHook only traces calls from game scripts. These observations are
// separately labelled, from the patrol fiber, and never replay a trace.
void fleetSample(const char* text);
unsigned style(const char* text);
void noteScenario(Ped p,const char* phase){
    constexpr uint64_t scenarioType=0xAA78625DD2FA8E44ull;
    if(!exists(p) || IS_ENTITY_DEAD(p) || !vh::runtime.exists(scenarioType))return;
    const auto id=vh::invoke<unsigned>(scenarioType,p);
    if(!id || id==UINT_MAX)return;
    char line[128];
    sprintf_s(line,"Observed scenario / %s / type 0x%08X",phase,id);
    fleetSample(line);
}
enum class HandPose { Unknown, Low, Raised };
HandPose handPose(Ped p){
    if(!vh::runtime.exists(0x3893EDB145357016ull) || !vh::runtime.exists(0xCB97E35A7D305AF1ull))return HandPose::Unknown;
    const int head=GET_ENTITY_BONE_INDEX_BY_NAME(p,static_cast<int>(style("SKEL_Head")));
    if(head<=0)return HandPose::Unknown;
    const auto face=GET_WORLD_POSITION_OF_ENTITY_BONE(p,head);
    if(!(distance(face,position(p))<2.3f))return HandPose::Unknown;
    int previous=-1,high=0,low=0;
    for(auto name:{"SKEL_L_Hand","SKEL_R_Hand"}){
        const int index=GET_ENTITY_BONE_INDEX_BY_NAME(p,static_cast<int>(style(name)));
        if(index<=0 || index==head || index==previous)return HandPose::Unknown;
        previous=index;
        const auto hand=GET_WORLD_POSITION_OF_ENTITY_BONE(p,index);
        const auto span=distance(face,hand);
        if(!(span>.06f && span<1.5f))return HandPose::Unknown;
        if(face.z-hand.z<.30f)++high;
        if(face.z-hand.z>.47f)++low;
    }
    return high==2?HandPose::Raised:low==2?HandPose::Low:HandPose::Unknown;
}
// Series X task_guards. These are task indices, not native function hashes.
bool taskRunning(Ped actor,unsigned task) {
    constexpr uint64_t status=0x79CD772A880E4147ull;
    if(!vh::runtime.exists(status))return false;
    const int state=vh::invoke<int>(status,actor,task,FALSE);
    return state==0 || state==1;
}
struct Surrender {
    ULONGLONG next=0;
    unsigned retries=0;
    bool confirmed=false,reported=false,resetPending=false,lowWhileRunning=false;
    static constexpr uint64_t keep=0xF043FD1068E2C789ull;
    static constexpr uint64_t duration=0x876C37CB56703502ull;
    ULONGLONG extendAt=0;
    static void retain(Ped p,bool on){
        if(vh::runtime.exists(keep))vh::invoke<void>(keep,p,on?TRUE:FALSE);
    }
    void request(Ped p,Ped me,ULONGLONG now){
        // Kerosene npc.cpp, Hands Up: lock ambient events and use a finite entry.
        // Renew a confirmed task in place instead of replaying the entry animation.
        passengerEvents(p,true);
        retain(p,true);
        const bool canExtend=vh::runtime.exists(duration);
        TASK_HANDS_UP(p,canExtend?10000:60000,me,-1,0);
        extendAt=canExtend?now+6000:0;
    }
    void start(Ped p,Ped me,ULONGLONG now){
        *this={};
        noteScenario(p,"before hands up");
        // Don't interrupt an existing surrender on a repeated command.
        confirmed=handPose(p)==HandPose::Raised;
        if(!confirmed && !taskRunning(p,97))request(p,me,now);
        else {
            passengerEvents(p,true);
            retain(p,true);
            extendAt=now+5600;
        }
        next=now+5600;
        fleetSample("Custody / hands up requested");
    }
    void update(Ped p,Ped me,ULONGLONG now){
        if(now<next || !exists(p) || !exists(me))return;
        next=now+1400;
        if(IS_PED_DEAD_OR_DYING(p,FALSE) || !IS_PED_ON_FOOT(p) || IS_PED_CUFFED(p))return;
        const auto pose=handPose(p);
        const bool active=taskRunning(p,97);
        if(extendAt && now>=extendAt && active && pose!=HandPose::Low && vh::runtime.exists(duration)){
            vh::invoke<void>(duration,p,60000);
            extendAt=now+40000;
            fleetSample("Custody / active hands up extended");
        }
        if(pose==HandPose::Raised){
            retries=0;reported=false;
            resetPending=lowWhileRunning=false;
            if(!confirmed)fleetSample("Custody / both hands observed raised");
            confirmed=true;
            return;
        }
        confirmed=false;
        if(active){
            // Never interrupt an entering pose on the first low sample.
            if(pose!=HandPose::Low){lowWhileRunning=false;return;}
            if(!lowWhileRunning){lowWhileRunning=true;return;}
        }
        if(resetPending){
            resetPending=lowWhileRunning=false;
            ++retries;next=now+5600;
            request(p,me,now);
            fleetSample("Custody / retry timed hands up");
            return;
        }
        if(retries>=2){
            if(!reported){
                reported=true;
                fleetSample("Custody / no raised hands after two retries");
                if(p==suspect)report(L"Hands up unconfirmed. Repeat Freeze or release the subject.");
            }
            return;
        }
        // Let a failed task drain before starting a new one on a later tick.
        CLEAR_PED_TASKS(p,TRUE,FALSE);
        resetPending=true;next=now+250;
    }
};
Surrender compliance;
bool arrestObserved=false;
ULONGLONG retryArrestAt=0;
bool arrestActive(Ped arresting,Ped subject){
    return (vh::runtime.exists(0xBA0129776F5F60C5ull) && IS_PED_BEING_ARRESTED(subject)) ||
        (vh::runtime.exists(0x2AD242DA563387A9ull) && vh::invoke<bool>(0x2AD242DA563387A9ull,arresting)) ||
        taskRunning(arresting,12);
}

// Let a standing prisoner walk and turn with the officer. Attachment
// is reserved for an incapacitated subject who cannot follow on foot.
struct Escort {
    static constexpr uint64_t follow=0xCA847381CFB51BD1ull;
    // Series X 80b5a349 / 1c449. The injured ped is the task's first
    // participant. The player is the carrier. Never apply this to walking peds.
    static constexpr unsigned injured=0xe6e49fbau;
    static constexpr uint64_t requestCarry=0xB91E61D3008BA4FCull,loadedCarry=0x7B5833A6470AD5C0ull,
        carryTask=0x0CA3380A0F4B08A6ull,carryState=0x3C9102249E6EBDF6ull,putDown=0x7E308D8712FF28D0ull;
    enum class Lift {None,Loading,Pickup,Held};
    Lift lift=Lift::None;
    ULONGLONG liftDeadline=0;
    bool lifting()const{return lift==Lift::Loading || lift==Lift::Pickup;}
    static bool supportsLift(){
        for(auto id:{requestCarry,loadedCarry,carryTask,carryState,putDown})
            if(!vh::runtime.exists(id))return false;
        return true;
    }
    Ped leader{},person{};
    bool carried=false,walking=false;
    ULONGLONG sampleAt=0,stalledSince=0;
    unsigned retries=0;
    bool active(Ped who,Ped p) const {return person.valid() && leader==who && person==p;}
    void walk() const {
        vh::invoke<void>(follow,person,leader,Vector3{-.65f,-.32f,0,0},1.55f,-1,.42f,FALSE,TRUE,FALSE,FALSE,FALSE);
    }
    bool begin(Ped who,Ped p,bool playerControlled=false){
        if(person.valid() || !closeTo(who,p,3.f) || !IS_PED_ON_FOOT(who) || IS_ENTITY_DEAD(p))return false;
        const bool down=IS_PED_DEAD_OR_DYING(p,FALSE) || !IS_PED_ON_FOOT(p);
        if(down){
            if(GET_VEHICLE_PED_IS_USING(p,FALSE).valid())return false;
            if(playerControlled && supportsLift()){
                if(vh::invoke<int>(carryState,p)!=0 || IS_ENTITY_ATTACHED_TO_ENTITY(p,who))return false;
                vh::invoke<void>(requestCarry,injured,Entity{});
                leader=who;person=p;carried=true;lift=Lift::Loading;liftDeadline=GetTickCount64()+3500;
                fleetSample("Escort / requested injured carry configuration");
                return true;
            }
            ATTACH_ENTITY_TO_ENTITY(p,who,-1,{-.44f,.22f,0,0},{},FALSE,FALSE,FALSE,TRUE,2);
            if(!IS_ENTITY_ATTACHED_TO_ENTITY(p,who))return false;
        }else if(!vh::runtime.exists(follow) || arrestActive(who,p))return false;
        leader=who;person=p;carried=down;
        if(!down){
            noteScenario(p,"before escort");
            passengerEvents(p,true);
            walk();
        }
        fleetSample(down?"Escort / downed drag attached":"Escort / native walk requested");
        return true;
    }
    void stop(){
        if(exists(person)){
            if(lift!=Lift::None){
                if(lift!=Lift::Loading){
                    if(exists(leader) && IS_ENTITY_ATTACHED_TO_ENTITY(person,leader))
                        vh::invoke<void>(putDown,person,TRUE,TRUE);
                    else if(lift==Lift::Pickup && !IS_ENTITY_DEAD(person) && !vh::invoke<int>(carryState,person))
                        CLEAR_PED_TASKS(person,TRUE,FALSE);
                }
            }else if(carried){
                if(exists(leader) && IS_ENTITY_ATTACHED_TO_ENTITY(person,leader))DETACH_ENTITY(person,TRUE,TRUE);
            }else if(!IS_PED_DEAD_OR_DYING(person,FALSE) && IS_PED_ON_FOOT(person)){
                CLEAR_PED_TASKS(person,TRUE,FALSE);
            }
        }
        *this={};
    }
    bool tick(ULONGLONG now){
        if(!exists(person) || !exists(leader) || !IS_PED_ON_FOOT(leader) || IS_ENTITY_DEAD(person))return false;
        if(lift!=Lift::None){
            if(GET_VEHICLE_PED_IS_USING(person,FALSE).valid())return false;
            if(lift==Lift::Loading){
                if(now>=liftDeadline || !closeTo(leader,person,3.f) || vh::invoke<int>(carryState,person)!=0)return false;
                if(!vh::invoke<bool>(loadedCarry,injured,Entity{}))return true;
                vh::invoke<void>(carryTask,person,injured,leader,0u,0);
                lift=Lift::Pickup;liftDeadline=now+8500;
                fleetSample("Escort / native injured pickup requested");
                return true;
            }
            if(IS_ENTITY_ATTACHED_TO_ENTITY(person,leader)){
                if(lift!=Lift::Held)fleetSample("Escort / injured passenger attached to officer");
                lift=Lift::Held;return true;
            }
            if(lift!=Lift::Pickup || !closeTo(leader,person,4.f))return false;
            if(now<liftDeadline)return true;
            // Never attach over an active native pickup. A failed, idle pickup
            // can still use the existing downed drag at arm's reach.
            if(!closeTo(leader,person,1.6f) || vh::invoke<int>(carryState,person)!=0 ||
               (IS_PED_ON_FOOT(person) && !IS_PED_DEAD_OR_DYING(person,FALSE)))return false;
            CLEAR_PED_TASKS(person,TRUE,FALSE);
            ATTACH_ENTITY_TO_ENTITY(person,leader,-1,{-.44f,.22f,0,0},{},FALSE,FALSE,FALSE,TRUE,2);
            if(!IS_ENTITY_ATTACHED_TO_ENTITY(person,leader))return false;
            lift=Lift::None;
            fleetSample("Escort / native pickup timed out / downed drag fallback");
            return true;
        }
        if(carried)return IS_ENTITY_ATTACHED_TO_ENTITY(person,leader);
        const auto gap=distance(position(leader),position(person));
        if(!(gap<9.f) || IS_PED_DEAD_OR_DYING(person,FALSE) || !IS_PED_ON_FOOT(person))return false;
        // The follow task owns locomotion. Repeated short IK targets snap the officer arm.
        if(now<sampleAt)return true;
        sampleAt=now+500;
        const bool steps=vh::runtime.exists(0xD464F8E521B3E7B4ull) && vh::invoke<bool>(0xD464F8E521B3E7B4ull,person);
        if(steps && !walking){walking=true;fleetSample("Escort / native walking observed");}
        if(gap<1.9f || steps || GET_ENTITY_SPEED(person)>.3f){stalledSince=0;retries=0;return true;}
        if(!stalledSince)stalledSince=now;
        if(now-stalledSince>=2500){
            if(retries>=2)return false;
            ++retries;stalledSince=now;walk();fleetSample("Escort / retry stationary follower");
        }
        return true;
    }
};
Escort playerEscort;
