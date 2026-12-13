// ViceHook only traces calls from game scripts. These observations are
// separately labelled, from the patrol fiber, and never replay a trace.
void fleetSample(const char* text);
unsigned style(const char* text);
unsigned noteScenario(Ped p,const char* phase){
    constexpr uint64_t scenarioType=0xAA78625DD2FA8E44ull;
    if(!exists(p) || IS_ENTITY_DEAD(p) || !vh::runtime.exists(scenarioType))return 0;
    const auto id=vh::invoke<unsigned>(scenarioType,p);
    if(!id || id==UINT_MAX)return 0;
    char line[128];
    sprintf_s(line,"Observed scenario / %s / type 0x%08X",phase,id);
    fleetSample(line);
    return id;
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
constexpr uint64_t custodyTaskStatus=0x79CD772A880E4147ull;
bool taskRunning(Ped actor,unsigned task) {
    if(!vh::runtime.exists(custodyTaskStatus))return false;
    const int state=vh::invoke<int>(custodyTaskStatus,actor,task,FALSE);
    return state==0 || state==1;
}
struct Surrender {
    ULONGLONG next=0;
    unsigned retries=0;
    bool confirmed=false,reported=false,resetPending=false,lowWhileRunning=false,runner=false;
    static bool interruptAmbientTask(Ped subject,Ped actor,unsigned scenario);
    static constexpr uint64_t keep=0xF043FD1068E2C789ull;
    static constexpr uint64_t duration=0x876C37CB56703502ull;
    ULONGLONG extendAt=0;
    static void retain(Ped p,bool on){
        if(vh::runtime.exists(keep))vh::invoke<void>(keep,p,on?TRUE:FALSE);
    }
    void request(Ped p,Ped me,ULONGLONG now){
        // cf622c02:01fa80 guards the indefinite player-directed pose with
        // task 97. Use the timed trainer form first for a runner, otherwise on retry.
        passengerEvents(p,true);
        retain(p,true);
        const bool finite=retries==(runner?0u:1u);
        TASK_HANDS_UP(p,finite?10000:-1,me,-1,retries==2?1:0);
        extendAt=finite && vh::runtime.exists(duration)?now+6000:0;
    }
    void start(Ped p,Ped me,ULONGLONG now,bool explicitFreeze=false){
        *this={};
        const auto scenario=noteScenario(p,"before hands up");
        // Don't interrupt an existing surrender on a repeated command.
        confirmed=handPose(p)==HandPose::Raised;
        if(!confirmed && !taskRunning(p,97)){
            runner=explicitFreeze && interruptAmbientTask(p,me,scenario);
            if(runner && (!exists(p) || IS_PED_DEAD_OR_DYING(p,FALSE) || !IS_PED_ON_FOOT(p)))return;
            request(p,me,now);
        }
        else {
            passengerEvents(p,true);
            retain(p,true);
            extendAt=now+5600;
        }
        next=now+2200;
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
            ++retries;next=now+3000;
            request(p,me,now);
            fleetSample(retries==2?"Custody / retry alternate hands up":
                runner?"Custody / retry indefinite hands up":"Custody / retry timed hands up");
            return;
        }
        if(retries>=2){
            if(!reported){
                reported=true;
                fleetSample("Custody / no raised hands after two retries");
                if(p==suspect){
                    if(!active && vh::runtime.exists(0x126CE6A66E641EC1ull))
                        vh::invoke<void>(0x126CE6A66E641EC1ull,p,INT_MAX);
                    report(L"Hands up unconfirmed. Repeat Freeze or release the subject.");
                }
            }
            return;
        }
        // Let a failed task drain before starting a new one on a later tick.
        CLEAR_PED_TASKS(p,TRUE,FALSE);
        resetPending=true;next=now+250;
    }
};
Surrender compliance;
bool arrestObserved=false,arrestAligned=false;
ULONGLONG retryArrestAt=0,lowerHandsUntil=0,settleUntil=0;
unsigned reportedSignals=0;
// Kerosene b1794606036 maps CanArrest to 13. Limit the change to this
// officer's task and never turn off an attribute that was already enabled.
struct ArrestRole {
    static constexpr uint64_t read=0x91D61B1C33D4DFA6ull,write=0xF86A1FE660886B8Cull;
    Ped changed{};
    void restore(){
        if(changed.valid() && exists(changed))vh::invoke<void>(write,changed,13,FALSE);
        changed={};
    }
    void enable(Ped actor){
        if(!vh::runtime.exists(read) || !vh::runtime.exists(write)){
            fleetSample("Custody / officer attribute unavailable");return;
        }
        if(vh::invoke<bool>(read,actor,13)){
            fleetSample("Custody / officer CanArrest already enabled");return;
        }
        changed=actor;
        vh::invoke<void>(write,actor,13,TRUE);
        fleetSample(vh::invoke<bool>(read,actor,13)?"Custody / officer CanArrest enabled":"Custody / officer CanArrest rejected");
    }
};
ArrestRole arrestRole;
bool grappled(Ped p){
    return vh::runtime.exists(0x4A74FBEAC42030DAull) && vh::invoke<bool>(0x4A74FBEAC42030DAull,p);
}
bool foreignGrip(Ped p,Ped actor){
    if(!grappled(p))return false;
    if(!vh::runtime.exists(0x9DD62CE82F48514Aull))return true;
    return vh::invoke<Ped>(0x9DD62CE82F48514Aull,p)!=actor;
}
bool detained(Ped p){
    return vh::runtime.exists(0xBA0129776F5F60C5ull) && IS_PED_BEING_ARRESTED(p);
}
void requestArrest(Ped actor,Ped subject,ULONGLONG now){
    lowerHandsUntil=settleUntil=0;reportedSignals=0;arrestAligned=false;
    arrestRole.enable(actor);
    TASK_ARREST_PED(actor,subject);
    retryArrestAt=now+1800;
    cuffAfter=now+6500;
    deadline=cuffAfter+9000;
    fleetSample("Custody / native paired arrest requested");
}
bool arrestingSomeone(Ped actor){
    return vh::runtime.exists(0x2AD242DA563387A9ull) && vh::invoke<bool>(0x2AD242DA563387A9ull,actor);
}
bool observedArrest(Ped actor,Ped subject,bool held){
    const unsigned signals=(detained(subject)?1u:0u) | (arrestingSomeone(actor)?2u:0u) |
        (taskRunning(actor,12)?4u:0u) | (held?8u:0u);
    if(signals & ~reportedSignals){
        reportedSignals|=signals;
        char line[124];
        sprintf_s(line,"Custody / arrest observations / target %u officer %u task12 %u grip %u",
            signals&1u,(signals>>1)&1u,(signals>>2)&1u,(signals>>3)&1u);
        fleetSample(line);
    }
    return signals!=0;
}
bool arrestActive(Ped arresting,Ped subject){
    return detained(subject) || grappled(subject) || grappled(arresting) ||
        arrestingSomeone(arresting) ||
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
    static constexpr uint64_t ready=0xBC363069F33018D4ull,clearNow=0x834CDF67555CB075ull,
        attachedAny=0x40A63F48119529C5ull;
    static constexpr Vector3 offset{-.65f,-.32f,0,0};
    int lastState=-1;
    Vector3 priorGoal{},priorPosition{};
    bool sampled=false;
    enum class Lift {None,Loading,Pickup,Held,Releasing};
    bool releaseSent=false;
    bool releasing(Ped p)const{return lift==Lift::Releasing && p==person;}
    static bool busy(Ped p){
        return occupiedElsewhere(p) || grappled(p) ||
            (vh::runtime.exists(carryState) && vh::invoke<int>(carryState,p)!=0);
    }
    // A cancelled pickup can attach late. Keep ownership until the game
    // reports separation and an idle carry state. Never detach another carrier.
    void pollRelease(ULONGLONG now){
        if(lift!=Lift::Releasing)return;
        if(!exists(person) || !exists(leader)){*this={};return;}
        if(IS_ENTITY_ATTACHED_TO_ENTITY(person,leader) && !releaseSent){
            releaseSent=true;
            vh::invoke<void>(putDown,person,FALSE,FALSE);
        }
        if(!IS_ENTITY_ATTACHED_TO_ENTITY(person,leader) && !busy(person)){
            fleetSample("Escort / native release confirmed");
            *this={};
        }else if(now>=liftDeadline){
            fleetSample("Escort / release still busy / handoff blocked");
            // Stop watching stale handles. All new transfers recheck busy().
            *this={};
        }
    }
    Lift lift=Lift::None;
    ULONGLONG liftDeadline=0;
    bool lifting()const{return lift==Lift::Loading || lift==Lift::Pickup;}
    static bool supportsLift(){
        for(auto id:{requestCarry,loadedCarry,carryTask,carryState,putDown})
            if(!vh::runtime.exists(id))return false;
        return true;
    }
    Ped leader{},person{};
    bool carried=false,walking=false,walkingWithPlayer=false,catchingUp=false;
    ULONGLONG sampleAt=0,stalledSince=0,catchUntil=0;
    unsigned retries=0;
    bool active(Ped who,Ped p) const {return person.valid() && leader==who && person==p;}
    static bool occupiedElsewhere(Ped p){
        return vh::runtime.exists(attachedAny) && vh::invoke<bool>(attachedAny,p);
    }
    bool availableForLift() const {
        return closeTo(leader,person,3.f) && !IS_ENTITY_DEAD(person) &&
            (IS_PED_DEAD_OR_DYING(person,FALSE) ||
             (!IS_PED_ON_FOOT(person) && ((vh::runtime.exists(0xA912A57F27C6BAF8ull) && vh::invoke<bool>(0xA912A57F27C6BAF8ull,person)) ||
              (vh::runtime.exists(0xA7E3A4AAB81B1688ull) && vh::invoke<bool>(0xA7E3A4AAB81B1688ull,person))))) &&
            !GET_VEHICLE_PED_IS_USING(person,FALSE).valid() && !grappled(person) &&
            !occupiedElsewhere(person) && !IS_ENTITY_ATTACHED_TO_ENTITY(person,leader) &&
            vh::invoke<int>(carryState,person)==0;
    }
    void walk() const {
        vh::invoke<void>(follow,person,leader,offset,1.55f,-1,.42f,FALSE,TRUE,FALSE,FALSE,FALSE);
    }
    bool begin(Ped who,Ped p,bool playerControlled=false){
        if(person.valid() || !closeTo(who,p,3.f) || !IS_PED_ON_FOOT(who) || IS_ENTITY_DEAD(p))return false;
        if(busy(p) || grappled(who) || detained(who) || detained(p))return false;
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
            walkingWithPlayer=playerControlled;
            if(walkingWithPlayer)Surrender::retain(p,true);
            noteScenario(p,"before escort");
            passengerEvents(p,true);
            walk();
        }
        fleetSample(down?"Escort / downed drag attached":"Escort / native walk requested");
        return true;
    }
    void stop(){
        if(lift==Lift::Releasing)return;
        if(exists(person)){
            if(walkingWithPlayer)Surrender::retain(person,false);
            if(lift!=Lift::None){
                if(lift!=Lift::Loading){
                    if(exists(leader) && (IS_ENTITY_ATTACHED_TO_ENTITY(person,leader) ||
                        (lift==Lift::Pickup && vh::invoke<int>(carryState,person)!=0 && !occupiedElsewhere(person)))){
                        const auto now=GetTickCount64();
                        lift=Lift::Releasing;liftDeadline=now+10000;
                        pollRelease(now);
                        if(lift==Lift::Releasing)fleetSample("Escort / waiting for native put-down");
                        return;
                    }
                    if(lift==Lift::Pickup && availableForLift())
                        CLEAR_PED_TASKS(person,TRUE,FALSE);
                }
            }else if(carried){
                if(exists(leader) && IS_ENTITY_ATTACHED_TO_ENTITY(person,leader))DETACH_ENTITY(person,TRUE,TRUE);
            }else if(!IS_PED_DEAD_OR_DYING(person,FALSE) && IS_PED_ON_FOOT(person) && !busy(person) && !detained(person)){
                CLEAR_PED_TASKS(person,TRUE,FALSE);
            }
        }
        *this={};
    }
    bool tick(ULONGLONG now){
        if(!exists(person) || !exists(leader) || !IS_PED_ON_FOOT(leader) || IS_ENTITY_DEAD(person))return false;
        if(grappled(leader) || detained(leader) || detained(person))return false;
        if(lift!=Lift::None){
            if(GET_VEHICLE_PED_IS_USING(person,FALSE).valid())return false;
            if(lift==Lift::Loading){
                if(now>=liftDeadline || !availableForLift())return false;
                if(!vh::invoke<bool>(loadedCarry,injured,Entity{}))return true;
                // 80b5a349 / 021b61..021bbe prepares a downed non-carriable
                // subject once. Already prepared subjects keep their task stack.
                if(vh::runtime.exists(ready) && vh::runtime.exists(clearNow) && !vh::invoke<bool>(ready,person)){
                    vh::invoke<void>(clearNow,person,FALSE,TRUE);
                    if(!availableForLift())return false;
                    fleetSample("Escort / cleared injured subject for native carry");
                }
                vh::invoke<void>(carryTask,person,injured,leader,0u,0);
                lift=Lift::Pickup;liftDeadline=now+8500;
                fleetSample("Escort / native injured pickup requested");
                return true;
            }
            if(IS_ENTITY_ATTACHED_TO_ENTITY(person,leader)){
                if(lift!=Lift::Held)fleetSample("Escort / injured passenger attached to officer");
                lift=Lift::Held;return true;
            }
            if(lift!=Lift::Pickup || !closeTo(leader,person,4.f) || occupiedElsewhere(person) || grappled(person))return false;
            const int state=vh::invoke<int>(carryState,person);
            if(state!=lastState){
                lastState=state;
                char line[80];sprintf_s(line,"Escort / native pickup state %d / awaiting attachment",state);
                fleetSample(line);
            }
            if(!state && IS_PED_ON_FOOT(person) && !IS_PED_DEAD_OR_DYING(person,FALSE))return false;
            if(now<liftDeadline)return true;
            // Never attach over an active native pickup. A failed, idle pickup
            // can still use the existing downed drag at arm's reach.
            if(state || !closeTo(leader,person,1.6f) || !availableForLift())return false;
            CLEAR_PED_TASKS(person,TRUE,FALSE);
            if(!availableForLift())return false;
            ATTACH_ENTITY_TO_ENTITY(person,leader,-1,{-.44f,.22f,0,0},{},FALSE,FALSE,FALSE,TRUE,2);
            if(!IS_ENTITY_ATTACHED_TO_ENTITY(person,leader))return false;
            lift=Lift::None;
            fleetSample("Escort / native pickup timed out / downed drag fallback");
            return true;
        }
        if(carried)return IS_ENTITY_ATTACHED_TO_ENTITY(person,leader);
        const auto current=position(person);
        const auto gap=distance(position(leader),current);
        if(!(gap<(walkingWithPlayer?15.f:9.f)) || busy(person) || IS_PED_DEAD_OR_DYING(person,FALSE) || !IS_PED_ON_FOOT(person))return false;
        // The follow task owns locomotion. Repeated short IK targets snap the officer arm.
        if(now<sampleAt)return true;
        sampleAt=now+500;
        const bool steps=vh::runtime.exists(0xD464F8E521B3E7B4ull) && vh::invoke<bool>(0xD464F8E521B3E7B4ull,person);
        if(steps && !walking){walking=true;fleetSample("Escort / native walking observed");}
        // Judge the prisoner's own movement toward the requested side. Moving
        // with a walking leader counts even if the distance between them is flat.
        const auto goal=GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(leader,offset);
        const float error=distance(current,goal);
        const bool closing=sampled && (distance(priorPosition,priorGoal)-distance(current,priorGoal)>.10f ||
            distance(priorPosition,goal)-error>.10f);
        sampled=true;priorGoal=goal;priorPosition=current;
        if(catchingUp && (gap<1.5f || now>=catchUntil)){
            catchingUp=false;walk();stalledSince=0;
            fleetSample(gap<1.5f?"Escort / catch-up confirmed within 1.5 m":
                "Escort / catch-up timed out / follow reissued");
            return true;
        }
        if(catchingUp)return true;
        // A close follower can stand on either side during a turn, without
        // needing a new path through the officer.
        if((walkingWithPlayer && gap<1.5f) || error<.95f || closing){stalledSince=0;retries=0;return true;}
        if(!stalledSince)stalledSince=now;
        if(now-stalledSince>=2500){
            if(walkingWithPlayer && gap>1.5f && retries==1 && vh::runtime.exists(0x14F2E77D95F8EDBAull)){
                ++retries;catchingUp=true;catchUntil=now+5500;
                vh::invoke<void>(0x14F2E77D95F8EDBAull,person,leader,5500,1.f,2.1f);
                fleetSample("Escort / stalled follow / returning to officer");
                return true;
            }
            if(retries>=2)return false;
            ++retries;stalledSince=now;walk();fleetSample("Escort / retry stationary follower");
        }
        return true;
    }
};
Escort playerEscort;

// Kerosene selftest.cpp clears a prior task immediately before hands up.
// Limit that interruption to an explicit Freeze on a still-fleeing pedestrian.
bool Surrender::interruptAmbientTask(Ped subject,Ped actor,unsigned scenario){
    // Test 23 recorded the ambient Stressed standing scenario. End that
    // specific activity on explicit Freeze before requesting the timed pose.
    const bool stressed=scenario==0x151ccb19u && !IS_ENTITY_A_MISSION_ENTITY(subject);
    constexpr uint64_t fleeing=0xC7E07B7D44331FF4ull;
    if(!vh::runtime.exists(Escort::clearNow) || !vh::runtime.exists(custodyTaskStatus) ||
       !(stressed || (vh::runtime.exists(fleeing) && vh::invoke<bool>(fleeing,subject)) || taskRunning(subject,55)) ||
       !IS_PED_ON_FOOT(subject) || IS_PED_DEAD_OR_DYING(subject,FALSE) || IS_PED_CUFFED(subject) ||
       GET_VEHICLE_PED_IS_USING(subject,FALSE).valid() || Escort::busy(subject) ||
       arrestActive(actor,subject) || arrestingSomeone(subject))return false;
    vh::invoke<void>(Escort::clearNow,subject,FALSE,FALSE);
    fleetSample(stressed?"Custody / interrupted stressed idle for timed hands up":
        "Custody / interrupted active foot flight for timed hands up");
    return true;
}

constexpr uint64_t arrestLeadIn=0xE88E5D776CC533E5ull;
void retryPairedArrest(Ped actor,Ped subject){
    // Series X program 3401d520 at 02c74f..02c771 and four sibling sites.
    // ViceHook eeibbbbb. The game discards the result and reverses the two
    // actors for TASK_ARREST_PED. Only try this after the first idle request.
    if(vh::runtime.exists(arrestLeadIn) && vh::runtime.exists(custodyTaskStatus) && !taskRunning(subject,97) &&
       !Escort::busy(subject) && !Escort::busy(actor) && !arrestingSomeone(subject)){
        vh::invoke<void>(arrestLeadIn,subject,actor,2,FALSE,FALSE,FALSE,FALSE,FALSE);
        fleetSample("Custody / native intimidation requested before arrest retry");
    }
    TASK_ARREST_PED(actor,subject);
}
