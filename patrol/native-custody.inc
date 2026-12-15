// ViceHook only traces calls from game scripts. These observations are
// separately labelled, from the patrol fiber, and never replay a trace.
void fleetSample(const char* text);
const char* lockerRig(Ped actor);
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
struct HandSample { float belowHead[2]{}; bool valid=false; };
HandPose handPose(Ped p,HandSample* sample=nullptr){
    if(!vh::runtime.exists(0x3893EDB145357016ull) || !vh::runtime.exists(0xCB97E35A7D305AF1ull))return HandPose::Unknown;
    const int head=GET_ENTITY_BONE_INDEX_BY_NAME(p,static_cast<int>(style("SKEL_Head")));
    if(head<=0)return HandPose::Unknown;
    const auto face=GET_WORLD_POSITION_OF_ENTITY_BONE(p,head);
    if(!(distance(face,position(p))<2.3f))return HandPose::Unknown;
    int previous=-1,high=0,low=0,count=0;
    for(auto name:{"SKEL_L_Hand","SKEL_R_Hand"}){
        const int index=GET_ENTITY_BONE_INDEX_BY_NAME(p,static_cast<int>(style(name)));
        if(index<=0 || index==head || index==previous)return HandPose::Unknown;
        previous=index;
        const auto hand=GET_WORLD_POSITION_OF_ENTITY_BONE(p,index);
        const auto span=distance(face,hand);
        if(!(span>.06f && span<1.5f))return HandPose::Unknown;
        const float below=face.z-hand.z;
        if(sample)sample->belowHead[count++]=below;
        if(below<.30f)++high;
        if(below>.47f)++low;
    }
    if(sample)sample->valid=true;
    return high==2?HandPose::Raised:low==2?HandPose::Low:HandPose::Unknown;
}
// Series X task_guards. These are task indices, not native function hashes.
constexpr uint64_t custodyTaskStatus=0x79CD772A880E4147ull;
int custodyTaskState(Ped actor,unsigned task) {
    return vh::runtime.exists(custodyTaskStatus)?vh::invoke<int>(custodyTaskStatus,actor,task,FALSE):-1;
}
bool activeTaskState(int state){return state==0 || state==1;}
bool taskRunning(Ped actor,unsigned task) {
    return activeTaskState(custodyTaskState(actor,task));
}
// Series X 1.0.2.1: the native reads an object header, then the script
// payload. b6cb0ceb:173e7a initializes it. 774bf99e:00d88c sets 5500 ms
// at payload +0x20 (object +0x28). See tests/test26.md and Animation-clips.csv.
struct CustodyClips {
    static constexpr uint64_t valid=0xF280EAF2AC80BB34ull,load=0xCDE06B4B579D5D52ull,
        ready=0xFF64BF35D8009017ull,drop=0xAC5CC2B9B89CEBAFull,play=0xB818030E885E113Aull,
        playing=0x593B6EB7211B62A3ull,stop=0x2BF15FF56800C95Eull;
    // Series X clip_inventory: gameplay@locomotion@{male,female}_type@
    // arrest@handsup@unarmed@normal. Both use a 2.667 s intro, then a loop.
    // Test 26's interaction_ped@surrender@idle was a different, low pose.
    static constexpr unsigned hands=0x4e8aa0c8u,handsFemale=0x9b529090u,
        intro=0xda8f5f53u,idle=0x4c633d07u,pair=0x2002eddcu;
    static constexpr int introMs=2667;
    static bool isHands(unsigned key){return key==hands || key==handsFemale;}
    struct alignas(16) Params {
        uint64_t reserved{};
        unsigned dict{},clip{};
        unsigned field10{};
        float field14=1.f,rate=1.f;
        unsigned field1c{};
        float fadeIn=.125f,fadeOut=.125f;
        int duration=-1;
        unsigned padding[3]{};
        uint64_t flags{},secondary{},ik{};
        float field50=-1.f;
        unsigned field54{};
        Vector3 origin{},rotation{};
        unsigned unused[6]{};
    };
    static_assert(sizeof(Params)==0x90 && offsetof(Params,dict)==8 && offsetof(Params,clip)==12 &&
        offsetof(Params,fadeIn)==0x20 && offsetof(Params,fadeOut)==0x24 &&
        offsetof(Params,duration)==0x28 && offsetof(Params,flags)==0x38 && offsetof(Params,field50)==0x50 &&
        offsetof(Params,origin)==0x58 && offsetof(Params,rotation)==0x68);
    unsigned dict=0,first=0,second=0;
    Ped actor{},subject{};
    ULONGLONG waitUntil=0,checkAt=0,finish=0;
    bool seen=false,groundPoseSeen=false;
    ULONGLONG stepUntil=0,turnSampleAt=0;
    bool turned=false,faced=false,waitingForTarget=false,waitingForMotion=false,closeRearStep=false;
    bool alignOnRetry=false;

    bool correctAfterWalk=false,fastEntry=false;
    ULONGLONG inputThrough=0;
    bool marksBlocked=false;
    unsigned placementCount=0;
    static constexpr uint64_t setYaw=0xBA3B9AE430D463F9ull,atPoint=0x53E25C7ADC65CCAEull,
        bearing=0x06D8E39DC72ADFD0ull,groundZ=0x9CE61954D5D63565ull,occupied=0xBC7CEFEA7DA35C12ull;
    bool alignEntry(Vector3 officerAt,Vector3 subjectAt,float gap,bool front,ULONGLONG now);
    // DISABLE_CONTROL_ACTION(0, action, true), as in 0fa08ab5:025a3b.
    // Renew for this frame only. Leave the camera, pause and cancel available.
    // Freezing entity physics would also suppress the motion in the arrest clips.
    void guardMovement(Ped me,ULONGLONG now,bool preparing=false) const {
        constexpr uint64_t disable=0xF863094301664992ull;
        if(!preparing && (dict!=pair || me!=actor || now>=inputThrough))return;
        if(!vh::runtime.exists(disable))return;
        // MOVE_LR, MOVE_UD, SPRINT, JUMP
        for(auto action:{0x4D8FB4C1u,0xFDA83190u,0x8FFC75D6u,0xD9D0E1C0u})
            vh::invoke<void>(disable,0,action,TRUE);
    }
    float minHorizontal=0;
    bool queue(Ped who,Ped target,unsigned key,ULONGLONG now) {
        if(dict)return false;
        for(auto id:{valid,load,ready,drop,play,playing,stop})if(!vh::runtime.exists(id))return false;
        if(!vh::invoke<bool>(valid,key))return false;
        vh::invoke<void>(load,key);
        dict=key;actor=who;subject=target;
        waitUntil=now+2200;
        return true;
    }
    void start(Ped p,unsigned clip,int length) const {
        Params arg;
        arg.dict=dict;arg.clip=clip;arg.duration=length;
        arg.flags=isHands(dict) && clip==idle?1u:0u;
        vh::invoke<void>(play,p,&arg);
    }
    bool active(Ped p,unsigned clip) const {
        return clip && exists(p) && !IS_ENTITY_DEAD(p) && vh::invoke<bool>(playing,p,dict,clip,1);
    }
    // GET_ENTITY_ANIM_CURRENT_TIME returns clip progress (see the 0.2 and
    // 0.6 comparisons in a65f57a9:00270a,0027f3). Wrist gaps alone cannot tell
    // playback drift from the motion authored into these independent roles.
    float nextPhaseSample=.30f;
    Vector3 entryAxis{};
    void samplePair(){
        constexpr uint64_t phase=0x61D7758C9D8ADFC7ull;
        if(nextPhaseSample>1.f || !vh::runtime.exists(phase))return;
        const float a=vh::invoke<float>(phase,actor,dict,first);
        const float b=vh::invoke<float>(phase,subject,dict,second);
        if(!(a>=0.f && a<=1.f && b>=0.f && b<=1.f && (std::max)(a,b)>=nextPhaseSample))return;
        nextPhaseSample+=.30f;
        float gap=-1.f,reach=-1.f;
        auto wrists=[](Ped who,Vector3& l,Vector3& r){
            const int left=GET_ENTITY_BONE_INDEX_BY_NAME(who,int(style("SKEL_L_Hand")));
            const int right=GET_ENTITY_BONE_INDEX_BY_NAME(who,int(style("SKEL_R_Hand")));
            if(left<=0 || left>=1024 || right<=0 || right>=1024 || left==right)return false;
            l=GET_WORLD_POSITION_OF_ENTITY_BONE(who,left);r=GET_WORLD_POSITION_OF_ENTITY_BONE(who,right);
            const auto root=position(who);
            return distance(l,root)<2.3f && distance(r,root)<2.3f && distance(l,r)>0.f;
        };
        Vector3 l{},r{},sl{},sr{};
        Vector3 mismatch{};
        if(vh::runtime.exists(0x3893EDB145357016ull) && vh::runtime.exists(0xCB97E35A7D305AF1ull) &&
           wrists(subject,sl,sr) && wrists(actor,l,r)){
            gap=distance(sl,sr);
            // Keep the original entry frame even when the root turns or falls.
            const float dx=((sl.x-l.x)+(sr.x-r.x))*.5f,dy=((sl.y-l.y)+(sr.y-r.y))*.5f;
            mismatch={dx*entryAxis.y-dy*entryAxis.x,dx*entryAxis.x+dy*entryAxis.y,
                      ((sl.z-l.z)+(sr.z-r.z))*.5f,0};
            reach=(std::min)((std::max)(distance(l,sl),distance(r,sr)),(std::max)(distance(l,sr),distance(r,sl)));
        }
        char line[256];
        sprintf_s(line,"Custody / pair phase / officer %.3f subject %.3f / wrist separation %.2f m / paired reach %.2f m / rig %s / roots %.2f / wrist delta right forward up %.2f %.2f %.2f / valid %d",
            a,b,gap,reach,lockerRig(actor),distance(position(actor),position(subject)),mismatch.x,mismatch.y,mismatch.z,int(gap>=0));
        fleetSample(line);
    }
    void release() {
        if(!dict)return;
        if(dict==pair && first){
            char line[96];
            sprintf_s(line,"Custody / pair minimum horizontal separation %.2f m",minHorizontal);
            fleetSample(line);
        }
        // Only end our own clip, never the whole task stack or a foreign grip.
        if(first && exists(actor) && !IS_ENTITY_DEAD(actor))vh::invoke<void>(stop,actor,dict,first,.0625f);
        if(second && exists(subject) && !IS_ENTITY_DEAD(subject))vh::invoke<void>(stop,subject,dict,second,.0625f);
        vh::invoke<void>(drop,dict);
        *this={};
    }
    bool advanceHands(Ped p,ULONGLONG now);
    bool advanceArrest(Ped who,Ped p,ULONGLONG now);
};
CustodyClips custodyClips;
bool canStandForArrest(Ped p);
struct Surrender {
    ULONGLONG next=0;
    unsigned retries=0;
    bool confirmed=false,reported=false,resetPending=false,lowWhileRunning=false,runner=false;
    static bool interruptAmbientTask(Ped subject,Ped actor,unsigned scenario);
    static bool available(Ped p,bool transitioning);
    static constexpr uint64_t keep=0xF043FD1068E2C789ull;
    static constexpr uint64_t duration=0x876C37CB56703502ull;
    ULONGLONG extendAt=0,entryUntil=0,flightUntil=0,blockedUntil=0;
    bool manual=false,poseTried=false,lostTarget=false,waitingForScenario=false;
    static constexpr uint64_t usingScenario=0x7F07AEBCA854B5CFull,exitScenario=0xADDBC5CF0E3FC5ACull,
        scenarioActive=0x7D37D33C55ECA06Bull,scenarioExiting=0xFF376882F3C34D19ull;
    int retryState=-2;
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
        // interaction_ped@surrender@enter ranges from 3.5 to 5.47 seconds.
        entryUntil=now+5600;
        extendAt=finite && vh::runtime.exists(duration)?now+6000:0;
    }
    bool queuePose(Ped p,Ped me,ULONGLONG now,CustodyClips& motion){
        // The caller owns a separate slot per subject. Try once per order.
        if(poseTried)return false;
        poseTried=true;
        constexpr uint64_t male=0x8B7745B99260A055ull;
        if(!vh::runtime.exists(male) ||
           !motion.queue(me,p,vh::invoke<bool>(male,p)?CustodyClips::hands:CustodyClips::handsFemale,now))return false;
        passengerEvents(p,true);
        // 08d17348:86f1b4–86f1d3 checks the actual scenario before clearing
        // the old task and requesting an immediate exit. A scenario type can
        // linger even on a free ped, so it cannot be used as the active flag.
        if(manual && !runner && !IS_ENTITY_A_MISSION_ENTITY(p) && !taskRunning(p,97) &&
           !taskRunning(p,106) && available(p,true)){
            const bool inScenario=vh::runtime.exists(usingScenario) && vh::invoke<bool>(usingScenario,p,FALSE);
            CLEAR_PED_TASKS(p,TRUE,FALSE);
            if(inScenario && vh::runtime.exists(exitScenario)){
                vh::invoke<void>(exitScenario,p);
                waitingForScenario=vh::runtime.exists(scenarioActive) && vh::runtime.exists(scenarioExiting);
                fleetSample("Custody / requested immediate ambient scenario exit");
            }
        }
        retain(p,true);
        resetPending=lowWhileRunning=reported=false;
        next=now+50;
        fleetSample("Custody / hands up requested / arrest pose streaming");
        return true;
    }
    void start(Ped p,Ped me,ULONGLONG now,bool explicitFreeze=false,CustodyClips& motion=custodyClips){
        if(explicitFreeze && CustodyClips::isHands(motion.dict) && motion.subject==p)motion.release();
        *this={};
        manual=explicitFreeze;
        const auto scenario=noteScenario(p,"before hands up");
        // Don't interrupt an existing surrender on a repeated command.
        confirmed=handPose(p)==HandPose::Raised;
        if(!confirmed && !taskRunning(p,97)){
            runner=explicitFreeze && interruptAmbientTask(p,me,scenario);
            if(runner){
                flightUntil=now+1200;
                if(!exists(p) || !available(p,true))return;
            }
            if(manual && queuePose(p,me,now,motion))return;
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
    void update(Ped p,Ped me,ULONGLONG now,CustodyClips& motion=custodyClips,bool shopOrder=false){
        if(now<next || !exists(p) || !exists(me))return;
        next=now+1400;
        if(IS_PED_CUFFED(p) || (shopOrder && taskRunning(p,106)) || (manual?!available(p,now<flightUntil):
                               IS_PED_DEAD_OR_DYING(p,FALSE) || !IS_PED_ON_FOOT(p))){
            confirmed=false;
            if(CustodyClips::isHands(motion.dict) && motion.subject==p)motion.release();
            if(manual){
                // A transient state during a flee transition can recover. If
                // another task owns this ped, never leave the officer stuck.
                if(!blockedUntil)blockedUntil=now+500;
                lostTarget=now>=blockedUntil;
                next=now+125;
            }
            return;
        }
        blockedUntil=0;
        const float poseRange=shopOrder?12.f:7.f;
        HandSample hands;
        const auto pose=handPose(p,&hands);
        const int status=custodyTaskState(p,97);
        const bool active=activeTaskState(status);
        if(manual && resetPending && retryState!=status){
            retryState=status;
            char line[96];
            sprintf_s(line,"Custody / retry check / task 97 status %d",status);
            fleetSample(line);
        }
        if((manual || shopOrder) && CustodyClips::isHands(motion.dict) && motion.subject==p){
            if(waitingForScenario && motion.subject==p && !active){
                // 6c653e50:024a63–024a78 waits for both active and exiting
                // to clear. Share the dictionary's deadline; never block a frame.
                const bool usingNow=vh::invoke<bool>(scenarioActive,p,FALSE);
                const bool exiting=vh::invoke<bool>(scenarioExiting,p,FALSE);
                if((usingNow || exiting) && now<motion.waitUntil){
                    next=now+80;
                    return;
                }
                waitingForScenario=false;
                fleetSample(usingNow || exiting?"Custody / scenario exit timed out":
                    "Custody / scenario exit confirmed before hands up");
            }
            if(motion.advanceHands(p,now)){
                if(!motion.seen || motion.second==CustodyClips::intro)next=now+80;
                if(pose==HandPose::Raised && !confirmed)fleetSample("Custody / both hands observed raised");
                // Test 27's looping pose sways through the uncertain band
                // at 0.30–0.34 m. Retain a positive reading only while the
                // same clip plays. A definite low reading still revokes it.
                confirmed=pose==HandPose::Raised || (confirmed && pose==HandPose::Unknown && motion.seen);
                // Test 29C repeatedly reported playback without a raised pose.
                // Only abandon a playing loop after two definite low samples
                // following blend-in. Never replace a native hands-up task.
                const bool idle=motion.second==CustodyClips::idle && motion.seen;
                const bool lowIdle=idle && pose==HandPose::Low;
                if(lowIdle && lowWhileRunning && now>=motion.checkAt+1400 && !active &&
                   closeTo(me,p,poseRange) && !taskRunning(p,106) && !taskRunning(p,97)){
                    motion.release();
                    lowWhileRunning=reported=false;
                    request(p,me,now);
                    fleetSample("Custody / both hands low twice during idle / requested native hands up");
                    return;
                }
                lowWhileRunning=lowIdle;
                if(confirmed)reported=false;
                else if(!reported && idle && now>=motion.checkAt+1400){
                    reported=true;
                    if(!hands.valid)fleetSample("Custody / arrest loop playing / hand bones unavailable");
                    else{
                        char sample[136];
                        sprintf_s(sample,"Custody / arrest loop playing / %s / hands below head %.2f %.2f m",
                            lowIdle?"both low":"inconclusive",hands.belowHead[0],hands.belowHead[1]);
                        fleetSample(sample);
                    }
                }
                return;
            }
            lowWhileRunning=false;
            // Streaming or playback can fail on a particular model. Never
            // fight a late native surrender by submitting a duplicate task.
            if(!active && pose!=HandPose::Raised && closeTo(me,p,poseRange) && !taskRunning(p,97)){
                confirmed=false;
                request(p,me,now);
                fleetSample("Custody / arrest pose unavailable / requested native hands up");
                return;
            }
        }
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
        // An existing task 97 took priority on entry. If it failed and is
        // now gone, play our pose before another clear or native retry.
        // Test 36 exhausted both native retries for both store suspects.
        // Wait for task 97 to drain and leave a live arrest (106) alone.
        if((manual || shopOrder) && !active && !poseTried && closeTo(me,p,poseRange) &&
           queuePose(p,me,now,motion))return;
        if(active){
            if(now<entryUntil)return;
            // Library Task-guards.csv: task 97 states 0 and 1 skip TASK_HANDS_UP.
            // A pending clear does not prove the old task has finished. Keep
            // the retry queued until the task ends or raised hands cancel it.
            if(resetPending){
                if(manual && !reported){
                    reported=true;
                    fleetSample("Custody / deferred hands-up retry / task 97 still active");
                }
                return;
            }
            // An unreadable skeleton is not proof of a frozen pose. Keep
            // the native task running, but allow the officer to reissue.
            if(pose!=HandPose::Low){
                lowWhileRunning=false;
                if(manual && !reported){
                    reported=true;
                    fleetSample("Custody / hands up active / hand pose unavailable");
                }
                return;
            }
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
                if(manual){
                    if(!active && vh::runtime.exists(0x126CE6A66E641EC1ull))
                        vh::invoke<void>(0x126CE6A66E641EC1ull,p,INT_MAX);
                    report(L"Hands up unconfirmed. Repeat Freeze or release the subject.");
                }
            }
            return;
        }
        // Let a failed task drain before starting a new one on a later tick.
        CLEAR_PED_TASKS(p,TRUE,FALSE);
        resetPending=true;retryState=-2;next=now+250;
    }
};
Surrender compliance;
bool arrestObserved=false,arrestAligned=false;
ULONGLONG retryArrestAt=0,lowerHandsUntil=0,settleUntil=0;
unsigned reportedSignals=0;
int arrestTaskState=-2;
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
    arrestTaskState=-2;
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
    const int status=custodyTaskState(actor,12);
    const bool firstIdle=arrestTaskState==-2 && status==7 && retryArrestAt!=0;
    if(status!=arrestTaskState){
        arrestTaskState=status;
        char line[96];
        sprintf_s(line,"Custody / officer task 12 status %d",status);
        fleetSample(line);
    }
    const unsigned signals=(detained(subject)?1u:0u) | (arrestingSomeone(actor)?2u:0u) |
        (activeTaskState(status)?4u:0u) | (held?8u:0u);
    if(signals & ~reportedSignals){
        reportedSignals|=signals;
        char line[124];
        sprintf_s(line,"Custody / arrest observations / target %u officer %u task12 %u grip %u",
            signals&1u,(signals>>1)&1u,(signals>>2)&1u,(signals>>3)&1u);
        fleetSample(line);
    }
    // Test 35 returned 7 twice for each of three standing arrests. Queue
    // the known pair on the first idle read instead of waiting 1.8 s for a
    // turn, 0.7 s for a retry and 1.3 s for its result. A late native grip
    // or task still wins on every update, including before either clip starts.
    if(firstIdle && !signals && !IS_PED_CUFFED(subject) && !taskRunning(subject,106) &&
       closeTo(actor,subject,2.5f) && IS_PED_ON_FOOT(actor) && canStandForArrest(subject)){
        const auto now=GetTickCount64();
        if(custodyClips.queue(actor,subject,CustodyClips::pair,now)){
            retryArrestAt=0;
            custodyClips.alignOnRetry=custodyClips.fastEntry=true;
            custodyClips.waitUntil=cuffAfter;
            custodyClips.checkAt=now+1;
            custodyClips.inputThrough=now+1200;
            // Hold only until the scripted pair takes over. A native grip
            // or cancellation must never leave an NPC permanently frozen.
            if(vh::runtime.exists(0x126CE6A66E641EC1ull))
                vh::invoke<void>(0x126CE6A66E641EC1ull,subject,1200);
            fleetSample("Custody / inactive native arrest / preparing paired entry");
        }
    }
    return signals!=0;
}
bool arrestActive(Ped arresting,Ped subject){
    return detained(subject) || grappled(subject) || grappled(arresting) ||
        arrestingSomeone(arresting) ||
        taskRunning(arresting,12);
}

// FR only assigns a walking escort. The game's own pickup prompt owns
// lifting, carrying and setting down an injured person.
struct Escort {
    static constexpr uint64_t follow=0xCA847381CFB51BD1ull;
    static constexpr uint64_t carryState=0x3C9102249E6EBDF6ull,clearNow=0x834CDF67555CB075ull,
        attachedAny=0x40A63F48119529C5ull;
    static constexpr uint64_t lying=0xDD4463DDB0170BA1ull,gettingUp=0x0D0FF113D58B1E2Aull;
    static bool rising(Ped p){return vh::runtime.exists(gettingUp) && vh::invoke<bool>(gettingUp,p);}
    static constexpr uint64_t knockedOut=0x153112DE9E89808Cull;
    static constexpr uint64_t ragdoll=0xA7E3A4AAB81B1688ull;
    static bool falling(Ped p){return vh::runtime.exists(ragdoll) && vh::invoke<bool>(ragdoll,p);}
    static constexpr uint64_t carrier=0x3720BA1186BBC2A9ull,forceMotion=0x0010E854B0FA91E5ull,
        approach=0x14F2E77D95F8EDBAull;
    static constexpr Vector3 offset{-.65f,-.32f,0,0},playerOffset{-1.f,-1.f,0,0};
    Vector3 priorGoal{},priorPosition{};
    bool sampled=false;
    // 80b5a349:00a6e3 checks the actual entity held by the player.
    static Entity heldBy(Ped who){
        constexpr uint64_t firstCarried=0xB0D3D66927F932D5ull;
        return vh::runtime.exists(firstCarried)?vh::invoke<Entity>(firstCarried,who):Entity{};
    }
    // 0fa08ab5:019add compares the character carrying the injured actor
    // with the expected carrier. A nonzero state alone gives no identity.
    static Ped carrierOf(Ped p){
        return vh::runtime.exists(carrier)?vh::invoke<Ped>(carrier,p):Ped{};
    }
    static int stateOf(Ped p){
        return vh::runtime.exists(carryState)?vh::invoke<int>(carryState,p):0;
    }
    static bool groundedKO(Ped p){
        // Test 27: inert actor, state 3, KO true, head 0.79 m below
        // entity origin. KO alone can outlast unconsciousness.
        if(!vh::runtime.exists(knockedOut) || !vh::invoke<bool>(knockedOut,p))return false;
        // During ragdoll the root follows the body, so the head can be at
        // root height. Require the knockout flag as well as physical evidence.
        if(falling(p))return true;
        if(!vh::runtime.exists(0x3893EDB145357016ull) || !vh::runtime.exists(0xCB97E35A7D305AF1ull))return false;
        const int index=GET_ENTITY_BONE_INDEX_BY_NAME(p,static_cast<int>(style("SKEL_Head")));
        if(index<=0)return false;
        const auto head=GET_WORLD_POSITION_OF_ENTITY_BONE(p,index),root=position(p);
        return head.z<root.z-.2f && distance(head,root)<1.8f;
    }
    static bool busy(Ped p){
        return occupiedElsewhere(p) || grappled(p) || stateOf(p)!=0 || carrierOf(p).valid();
    }
    Ped leader{},person{};
    bool walking=false,walkingWithPlayer=false,catchingUp=false;
    ULONGLONG sampleAt=0,stalledSince=0,catchUntil=0;
    unsigned retries=0;
    bool active(Ped who,Ped p) const {return person.valid() && leader==who && person==p;}
    static bool occupiedElsewhere(Ped p){
        return vh::runtime.exists(attachedAny) && vh::invoke<bool>(attachedAny,p);
    }
    static constexpr char lyingReason[]="DD4463DDB0170BA1";
    static const char* injuryReason(Ped p){
        if(vh::runtime.exists(0xA912A57F27C6BAF8ull) && vh::invoke<bool>(0xA912A57F27C6BAF8ull,p))return "fatally injured";
        if(taskRunning(p,7))return "task 7";
        return groundedKO(p)?"grounded KO":nullptr;
    }
    // Test 23 recorded ragdolls with both on-foot and alive flags. Check
    // posture separately from seat occupancy at every stage of the pickup.
    static const char* downReason(Ped p){
        // Test 26 recorded a knocked-out civilian with the ragdoll flag
        // already clear and on-foot still true. The knockout task is 7.
        if(IS_PED_DEAD_OR_DYING(p,FALSE))return "dead or dying";
        if(falling(p))return "ragdoll";
        if(rising(p))return "getting up";
        // 0206057f:0253e7 and 09c642ee:01ff8f test this separately.
        // Native-reference.csv has no confirmed name for this predicate.
        if(vh::runtime.exists(lying) && vh::invoke<bool>(lying,p))return lyingReason;
        return injuryReason(p);
    }
    static bool downed(Ped p){return downReason(p)!=nullptr;}
    void walk() const {
        // b5ddd565:0172d9..017322 and 017386..0173cf both reset
        // locomotion before assigning this exact follow to PLAYER_PED_ID.
        if(walkingWithPlayer){
            if(vh::runtime.exists(forceMotion))vh::invoke<void>(forceMotion,person,0xd827c3dbu,FALSE);
            vh::invoke<void>(follow,person,leader,playerOffset,.8f,-1,.1f,TRUE,TRUE,FALSE,FALSE,FALSE);
        }else vh::invoke<void>(follow,person,leader,offset,1.55f,-1,.42f,FALSE,TRUE,FALSE,FALSE,FALSE);
    }
    static bool outsideVehicle(Ped p){
        // Test 27's standing, cuffed actor walked with IS_PED_ON_FOOT
        // false throughout. Exclude entering a car as well as occupying one.
        if(IS_PED_ON_FOOT(p))return true;
        constexpr uint64_t inVehicle=0xE2DA35F466854298ull;
        return vh::runtime.exists(inVehicle) && vh::runtime.exists(0xE5D157829F6B52FEull) &&
            !vh::invoke<bool>(inVehicle,p,FALSE,FALSE,TRUE) && !GET_VEHICLE_PED_IS_USING(p,FALSE).valid();
    }
    bool begin(Ped who,Ped p,bool playerControlled=false){
        if(person.valid() || !closeTo(who,p,3.f) || !IS_PED_ON_FOOT(who) || IS_ENTITY_DEAD(p))return false;
        if(grappled(who) || detained(who) || detained(p))return false;
        if(downed(p) || busy(p) || !vh::runtime.exists(follow) || arrestActive(who,p))return false;
        if(playerControlled?(!outsideVehicle(p) || heldBy(who).valid()):!IS_PED_ON_FOOT(p))return false;
        leader=who;person=p;walkingWithPlayer=playerControlled;
        noteScenario(p,"before escort");
        passengerEvents(p,true);
        if(walkingWithPlayer){
            if(IS_PED_CUFFED(p) && !taskRunning(p,106))CLEAR_PED_TASKS(p,TRUE,FALSE);
            Surrender::retain(p,true);
        }
        walk();
        fleetSample("Escort / native walk requested");
        return true;
    }
    void stop(){
        if(exists(person) && !IS_ENTITY_DEAD(person) && !downed(person) && !busy(person) &&
           (walkingWithPlayer?outsideVehicle(person):IS_PED_ON_FOOT(person)) &&
           !detained(person) && !taskRunning(person,106) &&
           !(walkingWithPlayer && exists(leader) && heldBy(leader)==person)){
            if(walkingWithPlayer)Surrender::retain(person,false);
            CLEAR_PED_TASKS(person,TRUE,FALSE);
        }
        *this={};
    }
    bool tick(ULONGLONG now){
        if(!exists(person) || !exists(leader) || !IS_PED_ON_FOOT(leader) || IS_ENTITY_DEAD(person))return false;
        if(grappled(leader) || detained(leader) || detained(person) ||
           (walkingWithPlayer && heldBy(leader).valid()))return false;
        const auto current=position(person);
        const auto gap=distance(position(leader),current);
        if(!(gap<(walkingWithPlayer?15.f:9.f)) || busy(person) || downed(person) ||
           !(walkingWithPlayer?outsideVehicle(person):IS_PED_ON_FOOT(person)))return false;
        // The follow task owns locomotion. Repeated short IK targets snap the officer arm.
        if(now<sampleAt)return true;
        sampleAt=now+500;
        const bool steps=vh::runtime.exists(0xD464F8E521B3E7B4ull) && vh::invoke<bool>(0xD464F8E521B3E7B4ull,person);
        if(steps && !walking){walking=true;fleetSample("Escort / native walking observed");}
        // Judge the prisoner's own movement toward the requested side. Moving
        // with a walking leader counts even if the distance between them is flat.
        const auto goal=GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(leader,walkingWithPlayer?playerOffset:offset);
        const float error=distance(current,goal);
        const bool closing=sampled && (distance(priorPosition,priorGoal)-distance(current,priorGoal)>.10f ||
            distance(priorPosition,goal)-error>.10f);
        sampled=true;priorGoal=goal;priorPosition=current;
        if(catchingUp && (gap<1.5f || now>=catchUntil)){
            catchingUp=false;walk();stalledSince=0;
            if(gap<1.5f)retries=0;
            fleetSample(gap<1.5f?"Escort / catch-up confirmed within 1.5 m":
                "Escort / catch-up timed out / follow reissued");
            return true;
        }
        if(catchingUp)return true;
        // Test 26 confirmed that direct return closed the gap after all
        // three stalls. Use it after one stationary sample, without spending
        // five seconds reissuing the same failed follow order.
        if(walkingWithPlayer && gap>=1.5f && !closing && retries<2 &&
           (gap>3.5f || (stalledSince && now-stalledSince>=500)) && vh::runtime.exists(approach)){
            ++retries;catchingUp=true;catchUntil=now+5500;
            vh::invoke<void>(approach,person,leader,5500,1.f,2.1f);
            fleetSample("Escort / stalled follow / returning to officer");
            return true;
        }
        // A close follower can stand on either side during a turn, without
        // needing a new path through the officer.
        if((walkingWithPlayer?gap<1.5f:error<.95f) || closing){stalledSince=0;retries=0;return true;}
        if(!stalledSince)stalledSince=now;
        if(now-stalledSince>=2500){
            if(retries>=2)return false;
            ++retries;stalledSince=now;walk();fleetSample("Escort / retry stationary follower");
        }
        return true;
    }
};
Escort playerEscort;

// Watch the game's pickup, never supply a second task, attachment or drop.
// Eligibility for restoring cuffs requires an observed carry of this exact
// custody reference by this officer. Mere proximity or ragdoll is insufficient.
struct CustodyCarry {
    Ped person{},leader{},released{};
    ULONGLONG after=0;
    bool wrote=false,confirmed=false,reasserted=false,reportedDown=false;
    bool owns(Ped p) const {return person.valid() && person==p;}
    enum class Result {Idle, Wait, Restored, Failed};
    // A cuff bit says nothing about a visible wrist pose. Record one
    // measurement after get-up, never touch bones during the throw.
    static void logStandingHands(Ped p){
        float gap=-1.f;
        if(vh::runtime.exists(0x3893EDB145357016ull) && vh::runtime.exists(0xCB97E35A7D305AF1ull)){
            const int left=GET_ENTITY_BONE_INDEX_BY_NAME(p,static_cast<int>(style("SKEL_L_Hand")));
            const int right=GET_ENTITY_BONE_INDEX_BY_NAME(p,static_cast<int>(style("SKEL_R_Hand")));
            if(left>0 && right>0 && left!=right){
                const auto a=GET_WORLD_POSITION_OF_ENTITY_BONE(p,left),b=GET_WORLD_POSITION_OF_ENTITY_BONE(p,right);
                const auto root=position(p);
                if(distance(a,root)<2.3f && distance(b,root)<2.3f && distance(a,b)>0.f)gap=distance(a,b);
            }
        }
        if(gap<0){fleetSample("Custody / post-drop standing / cuff flag 1 / hand gap unavailable");return;}
        char sample[112];
        sprintf_s(sample,"Custody / post-drop standing / cuff flag 1 / hand gap %.2f m",gap);
        fleetSample(sample);
    }
    Result update(Ped who,Ped p,ULONGLONG now,bool& flag=cuffFlagSet,bool allowRecovery=true){
        if((person.valid() || released.valid()) && (leader!=who || (person!=p && released!=p)))*this={};
        const auto holder=Escort::carrierOf(p);
        const auto held=Escort::heldBy(who);
        if(holder.valid() && (holder!=who || (held.valid() && held!=p))){
            // Never act on a transfer or on conflicting carrier references.
            *this={};
            return Result::Wait;
        }
        // 0fa08ab5:019add compares the carrier, 80b5a349:00a6e3 the
        // reverse reference. Either can arrive first during the handoff.
        if(held==p || holder==who){
            if(!owns(p)){
                *this={};person=p;leader=who;
                fleetSample("Custody / native pickup observed");
            }
            return Result::Wait;
        }
        if(!owns(p) && released!=p)return Result::Idle;
        if(!exists(p) || IS_ENTITY_DEAD(p)){*this={};return Result::Idle;}
        const auto state=Escort::stateOf(p);
        // Test 27 logged 3 on a grounded, unclaimed KO. States 4 and 5
        // may still be active after both carrier references clear.
        if(Escort::occupiedElsewhere(p) || IS_ENTITY_ATTACHED_TO_ENTITY(p,who) ||
           (state && !(state==3 && Escort::downed(p)))){
            after=0;
            return owns(p)?Result::Wait:Result::Idle;
        }
        // Release carry ownership as soon as detached. EMS must be able
        // to treat an inert ragdoll while the cuff check is still pending.
        released=p;person={};
        if(!allowRecovery || Escort::falling(p) || Escort::rising(p) || grappled(p) ||
           detained(p) || taskRunning(p,106) || GET_VEHICLE_PED_IS_USING(p,FALSE).valid()){
            after=0;
            return Result::Idle;
        }
        if(!after){after=now+650;return Result::Idle;}
        if(now<after)return Result::Idle;
        if(IS_PED_CUFFED(p)){
            if(!confirmed){
                // Test 28 14:48:05 discarded the identity after one positive
                // read. Cuffed transitions in Animation-clips.csv:2-5,24-27
                // last up to 3.667 s. Recheck after the blend and on get-up.
                confirmed=true;after=now+4000;
                fleetSample(wrote?"Custody / cuffs restored after native put-down / initial flag only":
                    "Custody / native put-down retained cuffs / initial flag only");
                return Result::Restored;
            }
            if(!IS_PED_ON_FOOT(p) || Escort::downed(p) || state){
                if(!reportedDown)fleetSample("Custody / post-drop cuff flag 1 / awaiting standing pose");
                reportedDown=true;after=now+1000;
                return Result::Idle;
            }
            logStandingHands(p);
            *this={};return Result::Restored;
        }
        // ee3186af:014fea enables handcuffs on the same actor before
        // :01502f cuffs them. Retry once only after an observed late loss.
        constexpr uint64_t enable=0x2A9ABD0520E5074Aull,cuff=0x69182E8B867EFC85ull;
        if((confirmed?reasserted:wrote) || (!vh::runtime.exists(enable) && !vh::runtime.exists(cuff))){
            fleetSample("Custody / cuffs unconfirmed after native put-down");
            *this={};return Result::Failed;
        }
        if(confirmed){
            reasserted=true;
            fleetSample("Custody / post-drop cuff flag lost after confirmation / restoring once");
        }
        if(vh::runtime.exists(enable)){vh::invoke<void>(enable,p,TRUE,FALSE);flag=true;}
        if(vh::runtime.exists(cuff))vh::invoke<void>(cuff,p);
        wrote=true;after=now+500;
        return Result::Idle;
    }
} custodyCarry;

bool Surrender::available(Ped p,bool transitioning){
    if(Escort::busy(p) || detained(p) || arrestingSomeone(p))return false;
    if(canStandForArrest(p))return true;
    // Test 26 reported foot=false during flight. Clearing flight removes
    // the positive flight signal before on-foot has necessarily recovered.
    constexpr uint64_t inVehicle=0xE2DA35F466854298ull;
    return transitioning && !Escort::downed(p) && vh::runtime.exists(inVehicle) &&
        !vh::invoke<bool>(inVehicle,p,FALSE,FALSE,TRUE) && !GET_VEHICLE_PED_IS_USING(p,FALSE).valid();
}
bool CustodyClips::advanceHands(Ped p,ULONGLONG now){
    if(!isHands(dict))return false;
    if(subject!=p || !closeTo(actor,p,12.f) || taskRunning(p,97)){
        release();return false;
    }
    if(!second){
        if(now>=waitUntil){release();return false;}
        if(!vh::invoke<bool>(ready,dict))return true;
        second=intro;
        start(p,second,introMs);
        finish=now+introMs;
        checkAt=now+450;
        fleetSample(dict==hands?"Custody / arrest hands up intro / male":"Custody / arrest hands up intro / female");
        return true;
    }
    if(second==intro && now>=finish){
        // Both intro and loop are in the same streamed dictionary. Leave
        // the officer free and replace only the subject's completed intro.
        second=idle;seen=false;
        start(p,second,-1);
        checkAt=now+450;
        fleetSample("Custody / scripted surrender idle requested");
        return true;
    }
    if(now<checkAt || (second==intro && seen))return true;
    if(!active(p,second)){
        // An initial negative read while the old task blends out is not a
        // final result. Recheck the same submission, never restart the intro.
        if(second==intro && now<checkAt+450)return true;
        if(second==intro)noteScenario(p,"hands up intro unavailable");
        fleetSample(second==intro?"Custody / arrest hands up intro unavailable":"Custody / surrender idle unavailable");
        release();return false;
    }
    if(!seen)fleetSample(second==intro?"Custody / arrest hands up intro playback observed":"Custody / surrender idle playback observed");
    seen=true;
    return true;
}
// Series X pair entry marks measured in Tests 27-35. Validate both paths
// before either write, then read back the actual frames on the next tick.
static bool custodyFloor(Vector3 point,float& height);
bool CustodyClips::alignEntry(Vector3 a,Vector3 b,float gap,bool front,ULONGLONG now){
    if(!vh::runtime.exists(0x5ACC207E04945AEFull)){alignOnRetry=false;return false;}
    // A surrender exit can carry residual motion after task 12 ends.
    // Use this tick's positions, while both roles are still under the guard.
    alignOnRetry=false;
    if(custodyTaskState(actor,12)!=7 || gap<=.35f || std::abs(a.z-b.z)>.35f){
        fleetSample("Custody / placement skipped / native task, overlap or elevation");return false;
    }
    for(auto id:{setYaw,bearing,atPoint,occupied})if(!vh::runtime.exists(id)){
        fleetSample("Custody / placement API unavailable");return false;
    }
    unsigned floors=0,slopes=0,obstacles=0;
    auto clear=[&](Ped ped,Vector3 from,Vector3& to){
        const float travel=distance(from,to);
        if(travel<.001f)return true;
        if(!(travel<=1.55f))return false;
        float start=0,end=0;
        if(!custodyFloor(from,start) || !custodyFloor(to,end)){++floors;return false;}
        if(std::abs(start-end)>.16f){++slopes;return false;}
        to.z+=end-start;
        const int steps=int(std::ceil(travel/.32f));
        for(int i=1;i<=steps;++i){
            const float t=float(i)/steps;
            const Vector3 v{from.x+t*(to.x-from.x),from.y+t*(to.y-from.y),start+.92f+t*(end-start),0};
            if(vh::invoke<bool>(occupied,v,.32f,FALSE,TRUE,TRUE,FALSE,FALSE,ped,FALSE)){++obstacles;return false;}
        }
        return true;
    };
    const float dx=(b.x-a.x)/gap,dy=(b.y-a.y)/gap;
    const float required=front?1.77f:1.85f;
    const float delta=required-gap;
    // Officer alone, shared correction, subject alone, then move the
    // whole formation slightly sideways if both ends are constrained.
    struct Shift{float share,side,angle=0;};
    for(auto layout:{Shift{1,0},Shift{.5f,0},Shift{0,0},Shift{.5f,.55f},Shift{.5f,-.55f},
                     Shift{.5f,1.f},Shift{.5f,-1.f},
                     Shift{.5f,0,.523599f},Shift{.5f,0,-.523599f},
                     Shift{.5f,0,1.047198f},Shift{.5f,0,-1.047198f}}){
        const float ax=-delta*layout.share,bx=delta+ax;
        Vector3 officerMark{a.x+dx*ax-dy*layout.side,a.y+dy*ax+dx*layout.side,a.z,0};
        Vector3 subjectMark{b.x+dx*bx-dy*layout.side,b.y+dy*bx+dx*layout.side,b.z,0};
        // Opposite corners can block every parallel shift. Rotate about
        // the midpoint while preserving roles, separation and travel caps.
        const float ux=dx*std::cos(layout.angle)-dy*std::sin(layout.angle);
        const float uy=dy*std::cos(layout.angle)+dx*std::sin(layout.angle);
        if(layout.angle!=0){
            const float x=(a.x+b.x)*.5f,y=(a.y+b.y)*.5f;
            officerMark.x=x-ux*required*.5f;officerMark.y=y-uy*required*.5f;
            subjectMark.x=x+ux*required*.5f;subjectMark.y=y+uy*required*.5f;
        }
        if(!clear(actor,a,officerMark) || !clear(subject,b,subjectMark) ||
           std::abs(officerMark.z-subjectMark.z)>.25f)continue;
        const auto heading=vh::invoke<float>(bearing,ux,uy);
        const auto other=front?vh::invoke<float>(bearing,-ux,-uy):heading;
        if(!std::isfinite(heading) || !std::isfinite(other))return false;
        const float moveA=distance(a,officerMark),moveB=distance(b,subjectMark);
        if(moveA>.001f)vh::invoke<void>(atPoint,actor,officerMark,TRUE,TRUE,FALSE,0.f);
        if(moveB>.001f)vh::invoke<void>(atPoint,subject,subjectMark,TRUE,TRUE,FALSE,0.f);
        vh::invoke<void>(setYaw,actor,heading);
        vh::invoke<void>(setYaw,subject,other);
        char line[144];
        sprintf_s(line,"Custody / placed %s pair / officer %.2f m subject %.2f m / entry %.2f m",
                  front?"front":"rear",moveA,moveB,distance(officerMark,subjectMark));
        fleetSample(line);
        ++placementCount;
        inputThrough=now+900;checkAt=now+1;
        return true;
    }
    char line[120];
    sprintf_s(line,"Custody / rejected layouts / no floor %u slope %u obstruction %u gap %.2f",floors,slopes,obstacles,gap);
    fleetSample(line);
    marksBlocked=true;return false;
}
bool CustodyClips::advanceArrest(Ped who,Ped p,ULONGLONG now){
    if(dict!=pair)return false;
    auto cancel=[&](const char* reason){fleetSample(reason);release();return false;};
    if(actor!=who || subject!=p || now>=deadline)
        return cancel("Custody / pair unavailable / actors or deadline changed");
    if(!exists(who) || !exists(p))
        return cancel("Custody / pair unavailable / actor lost");
    const auto officerAt=position(who),subjectAt=position(p);
    if(!(distance(officerAt,subjectAt)<=2.5f))
        return cancel("Custody / pair unavailable / beyond arrest reach");
    const float gap=std::hypot(subjectAt.x-officerAt.x,subjectAt.y-officerAt.y);
    if(first)minHorizontal=(std::min)(minHorizontal,gap);
    if(detained(p) || detained(who) || arrestingSomeone(p) || grappled(p) || grappled(who))
        return cancel("Custody / pair unavailable / native interaction");
    // Test 29 15:29:44: both roles were playing before this guard. Log the
    // triggering participant and signal before releasing either clip.
    const char* subjectReason=Escort::downReason(p);
    // In 2002EDDC the subject reaches the floor at ~3.6 s (rear) or
    // ~3.1 s (front). Test 35 cancelled three rear pairs at 3.69–3.81 s.
    // Exempt posture alone during that phase, only while both roles play.
    // A final update can arrive after both clips end with the same pose.
    const bool endingPose=groundPoseSeen && now>=finish && now-finish<=350;
    if(subjectReason==Escort::lyingReason && seen && (endingPose ||
       (now<finish && ((first==0x4c33aed9u && second==0xd2dcc761u && finish-now<=1867) ||
                       (first==0x8f4adb7au && second==0x9d819c7eu && finish-now<=833)) &&
        active(who,first) && active(p,second)))){
        subjectReason=Escort::injuryReason(p);
        if(!subjectReason && !groundPoseSeen){
            groundPoseSeen=true;
            fleetSample("Custody / subject reached arrest ground pose / both clips active");
        }
    }
    if(const char* reason=subjectReason?subjectReason:Escort::downReason(who)){
        char sample[192];
        sprintf_s(sample,"Custody / pair unavailable / collapsed actor / %s / %s / %llu ms left / officer clip %d subject clip %d",
            subjectReason?"subject":"officer",reason,finish>now?finish-now:0ull,
            first?int(active(who,first)):-1,second?int(active(p,second)):-1);
        return cancel(sample);
    }
    if(!first){
        if(now>=waitUntil || (now>=cuffAfter && !waitingForMotion))
            return cancel(waitingForMotion?"Custody / pair unavailable / motion still active at last check":
                "Custody / pair unavailable / playback window expired");
        // A turn can be ignored or it can run without reaching its goal.
        // Record one early status as well as the final measured axes.
        if(turnSampleAt && now>=turnSampleAt){
            char sample[128];
            sprintf_s(sample,"Custody / turn check / officer task %d status %d / subject task 188 status %d",
                faced?187:188,custodyTaskState(who,faced?187:188),custodyTaskState(p,188));
            fleetSample(sample);
            turnSampleAt=0;
        }
        if(now<checkAt)return true;
        // Test 26, 12:29:43.269–44.598 UTC. Intimidation rotated and moved
        // the subject until task 106 stopped. Do not select an entry mid-turn.
        if(taskRunning(p,106)){
            if(!waitingForTarget)fleetSample("Custody / pair waiting for subject task 106");
            waitingForTarget=true;checkAt=now+120;return true;
        }
        if(waitingForTarget){
            waitingForTarget=false;checkAt=now+150;return true;
        }
    }
    if(!Escort::outsideVehicle(p) || !IS_PED_ON_FOOT(who))
        return cancel("Custody / pair unavailable / actor off foot");
    if(Escort::busy(p) || Escort::busy(who))
        return cancel("Custody / pair unavailable / carry or grip busy");
    if(!first){
        if(!vh::invoke<bool>(ready,dict)){checkAt=now+120;return true;}
        const auto local=GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(who,subjectAt);
        const auto side=GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(p,officerAt);
        if(!(gap>.35f && std::abs(local.z)<.40f && std::abs(side.z)<.40f))
            return cancel("Custody / pair unavailable / overlap or height difference");
        // Test 27: the shorter pt2 clips travelled over 3.5 m. Use the full
        // roles from Animation-clips.csv:82,85,94,97 with normal collisions.
        // The 1.77 m front and 1.85 m rear starts completed in the live tests.
        const bool front=side.y>0;
        if(closeRearStep && side.y>=0.f)
            return cancel("Custody / pair unavailable / subject turned across rear step");
        const float target=front?1.77f:1.85f;
        const int length=front?3933:5467;
        const auto playbackMs=static_cast<ULONGLONG>(length)+500;
        constexpr float axisTolerance=.20f;
        const bool facing=local.y>.35f && std::abs(local.x)<axisTolerance;
        const bool aligned=std::abs(side.y)>.35f && std::abs(side.x)<axisTolerance;
        constexpr uint64_t walkRelative=0x1FBF2ED19E1C9F48ull,turn=0xEEACAC53A52DC2BFull;
        constexpr uint64_t turnToCoord=0xF53C7A8EE2256CF5ull;
        // Series X Task-guards.csv: 0045711d:0030f4 (walk), :00fe15
        // (entity turn), 1689ef4b:00e08e (coordinate turn). A stopped
        // actor may still have an active walk or be rotating in place.
        const auto walkState=stepUntil?custodyTaskState(who,79):-1;
        // Test 29C: the completed 16 cm approach left both actors aligned
        // at 2.01 m. The full rear officer clip reaches 1.929 m forward
        // (test27-custody-investigation.md). Apply the existing 10 cm margin
        // to that reach only after a finished rear walk, never on approach.
        const bool rearStepEnded=!front && stepUntil && now>=stepUntil && walkState==7;
        const bool spaced=gap>=target-.08f && gap<=(rearStepEnded?1.929f:target)+.10f;
        const auto officerTurn=(faced || turned)?custodyTaskState(who,faced?187:188):-1;
        const auto subjectTurn=turned?custodyTaskState(p,188):-1;
        if(activeTaskState(walkState) || activeTaskState(officerTurn) || activeTaskState(subjectTurn)){
            // Test 29 15:29:28: at 1.77 m task 187 was still turning.
            // Allow observed motion to use the remaining arrest budget,
            // always reserving the full entry and its confirmation margin.
            if(deadline-now<=playbackMs)
                return cancel("Custody / pair unavailable / motion still active at last check");
            waitUntil=deadline-playbackMs;
            if(!waitingForMotion){
                char sample[128];
                sprintf_s(sample,"Custody / waiting for motion / walk %d officer turn %d subject turn %d",
                    walkState,officerTurn,subjectTurn);
                fleetSample(sample);
            }
            waitingForMotion=true;
            checkAt=now+100;
            return true;
        }
        // A passing distance sample while an actor is still moving is not
        // an entry position. Both waits expire at the existing playback limit.
        if((now<stepUntil && (!spaced || !aligned)) ||
           (!alignOnRetry && spaced && aligned && vh::runtime.exists(0x5ACC207E04945AEFull) &&
            (GET_ENTITY_SPEED(who)>.25f || GET_ENTITY_SPEED(p)>.25f))){
            checkAt=now+100;
            return true;
        }
        waitingForMotion=false;
        // Test #2 ended three rear walks at 2.05-2.20 m facing away.
        // Re-evaluate once from the stopped position with the same collision
        // and ground checks. Never follow an interrupted step across actors.
        if(correctAfterWalk && walkState==7 && !front){
            correctAfterWalk=false;
            if(std::abs(gap-target)<=.45f){
                alignOnRetry=true;
                fleetSample("Custody / correcting completed rear step");
            }
        }
        // A residual surrender turn can overwrite the first placement.
        // Correct it once before falling back to the slower native walk.
        if(placementCount==1 && !turned && !faced && !stepUntil && (!aligned || !spaced || !facing))
            alignOnRetry=true;
        if(alignOnRetry && (!aligned || !spaced || !facing || std::abs(gap-target)>.01f ||
           std::abs(local.x)>.02f || std::abs(side.x)>.02f) && deadline-now>playbackMs+100){
            if(alignEntry(officerAt,subjectAt,gap,front,now))return true;
            if(marksBlocked && !(spaced && aligned && facing)){
                cuffAfter=now;
                return cancel("Custody / no clear pair marks / direct cuffs");
            }
        }
        // Resolve lateral starts before choosing which side to stand on.
        if(!aligned && !turned && vh::runtime.exists(turn)){
            turned=true;
            // 0045711d:003287 supplies -1 for all three optional floats.
            TASK_TURN_PED_TO_FACE_ENTITY(p,who,650,-1.f,-1.f,-1.f);
            if(!facing)TASK_TURN_PED_TO_FACE_ENTITY(who,p,650,-1.f,-1.f,-1.f);
            turnSampleAt=now+100;
            checkAt=now+700;
            char line[144];
            sprintf_s(line,"Custody / aligning noncombat arrest roles / officer frame %.2f %.2f subject frame %.2f %.2f",
                      local.x,local.y,side.x,side.y);
            fleetSample(line);
            return true;
        }
        // 0045711d:003147 walks to a local offset. A plain approach cannot
        // back out of a close start. Move only the officer, once, then
        // remeasure both frames when placement natives are unavailable.
        constexpr int walkMs=2300,turnMs=800;
        constexpr float walkSpeed=1.f;
        const auto stagedBy=now+walkMs+turnMs+300;
        // Test 30, 16:49:51. Task 188 ended on both actors with the officer
        // still at (-1.70,-1.51) in subject space. A single 1.73 m step to
        // the rear mark stays behind the subject. Recheck both axes below.
        const bool farRear=side.y<-.35f && local.y>.35f && gap>target+.10f;
        // Test 31, 17:23:19. After the turn the officer faced the subject
        // from (-.90,-.27). The 1.82 m walk to (0,-1.85) stays behind them.
        // Require a clear rear side and lateral clearance before backing out.
        const bool closeRear=facing && gap<target-.08f && side.y<-axisTolerance && std::abs(side.x)>.35f;
        const bool rearCorrection=turned && !stepUntil && !aligned && (farRear || closeRear) &&
            officerTurn==7 && subjectTurn==7 &&
            std::hypot(side.x,side.y+target)<=walkSpeed*walkMs/1000.f &&
            vh::runtime.exists(0x5ACC207E04945AEFull) && GET_ENTITY_SPEED(who)<=.25f && GET_ENTITY_SPEED(p)<=.25f;
        if(((aligned && !spaced) || rearCorrection) && !stepUntil && vh::runtime.exists(walkRelative) &&
           vh::runtime.exists(turnToCoord) && stagedBy+playbackMs<deadline){
            const Vector3 goal{0.f,front?target:-target,0.f,0.f};
            vh::invoke<void>(walkRelative,who,p,goal,walkSpeed,walkMs,0);
            correctAfterWalk=fastEntry && !front && !retryArrestAt && arrestTaskState==7;
            stepUntil=now+walkMs;
            closeRearStep=rearCorrection && closeRear;
            // Preserve time for the final turn without moving the hard deadline.
            waitUntil=cuffAfter=(std::max)(cuffAfter,stagedBy);
            checkAt=now+200;
            char line[160];
            sprintf_s(line,"Custody / staging %s arrest / gap %.2f target %.2f / subject frame %.2f %.2f%s",
                      front?"front":"rear",gap,target,side.x,side.y,closeRearStep?" / close rear correction":"");
            fleetSample(line);
            return true;
        }
        if(aligned && spaced && !facing && !faced && vh::runtime.exists(turnToCoord)){
            faced=true;
            // Test 28 hit the exact rear offset twice but still faced away.
            // fb6941c8:02275b and 6c653e50:051583 turn PLAYER_PED_ID()
            // to a world point with argument 0. Recheck the live target below.
            vh::invoke<void>(turnToCoord,who,subjectAt,0);
            turnSampleAt=now+100;
            checkAt=now+turnMs+50;
            fleetSample("Custody / facing subject at cuffing distance");
            return true;
        }
        char geometry[200];
        sprintf_s(geometry,"Custody / pair positions / officer frame %.2f %.2f subject frame %.2f %.2f gap %.2f / walk %d officer turn %d subject turn %d",
                  local.x,local.y,side.x,side.y,gap,walkState,officerTurn,subjectTurn);
        fleetSample(geometry);
        // At this point no role has started, no task is active and there
        // is no further staging action. Avoid the remaining idle timer.
        if(fastEntry && (!facing || !aligned || !spaced) && !retryArrestAt && arrestTaskState==7)
            cuffAfter=now;
        if(!facing && !aligned)return cancel("Custody / pair unavailable / both out of alignment");
        if(!facing)return cancel("Custody / pair unavailable / officer out of alignment");
        if(!aligned)return cancel("Custody / pair unavailable / subject out of alignment");
        if(!spaced)return cancel("Custody / pair unavailable / spacing not reached");
        if(deadline-now<=playbackMs)
            return cancel("Custody / pair unavailable / insufficient time for both roles");
        first=front?0x8f4adb7au:0x4c33aed9u;
        second=front?0x9d819c7eu:0xd2dcc761u;
        minHorizontal=gap;
        entryAxis={(subjectAt.x-officerAt.x)/gap,(subjectAt.y-officerAt.y)/gap,0,0};
        start(who,first,length);start(p,second,length);
        finish=now+length;inputThrough=finish;checkAt=now+500;
        constexpr uint64_t male=0x8B7745B99260A055ull;
        const char* body=vh::runtime.exists(male)?(vh::invoke<bool>(male,p)?"male":"female"):"unknown";
        char line[160];
        sprintf_s(line,"Custody / scripted noncombat pair requested / officer %08X subject %08X / %d ms / %s %s",
            first,second,length,body,front?"front":"rear");
        fleetSample(line);
        return true;
    }
    if(now>=finish){
        if(seen){
            cuffAfter=now;
            char line[100];
            sprintf_s(line,"Custody / paired clips finished / separation %.2f m",distance(officerAt,subjectAt));
            fleetSample(line);
        }
        release();return false;
    }
    if(now>=checkAt){
        const bool officerPlaying=active(actor,first),subjectPlaying=active(subject,second);
        if(!officerPlaying || !subjectPlaying){
            // Both roles can exit together in the last blend-out. Record
            // that separately from a confirmed full-length completion.
            if(seen && !officerPlaying && !subjectPlaying && finish-now<=350){
                fleetSample("Custody / both roles ended in the final blend window");
                cuffAfter=now;
                release();return false;
            }
            char line[112];
            sprintf_s(line,"Custody / pair interrupted or incomplete / officer %d subject %d",int(officerPlaying),int(subjectPlaying));
            fleetSample(line);
            release();return false;
        }
        if(!seen)fleetSample("Custody / both noncombat clips observed");
        samplePair();
        seen=true;checkAt=now+350;
    }
    return true;
}

// Kerosene selftest.cpp clears a prior task immediately before hands up.
// Limit that interruption to an explicit Freeze on a still-fleeing pedestrian.
bool Surrender::interruptAmbientTask(Ped subject,Ped actor,unsigned scenario){
    // Test 23 recorded the ambient Stressed standing scenario. End that
    // specific activity on explicit Freeze before requesting the timed pose.
    const bool stressed=scenario==0x151ccb19u && !IS_ENTITY_A_MISSION_ENTITY(subject);
    constexpr uint64_t fleeing=0xC7E07B7D44331FF4ull;
    if(!vh::runtime.exists(Escort::clearNow) || !vh::runtime.exists(custodyTaskStatus) ||
       !(stressed || (vh::runtime.exists(fleeing) && vh::invoke<bool>(fleeing,subject)) || taskRunning(subject,55)) ||
       !canStandForArrest(subject) || IS_PED_CUFFED(subject) ||
       GET_VEHICLE_PED_IS_USING(subject,FALSE).valid() || Escort::busy(subject) ||
       arrestActive(actor,subject) || arrestingSomeone(subject))return false;
    vh::invoke<void>(Escort::clearNow,subject,FALSE,FALSE);
    fleetSample(stressed?"Custody / interrupted stressed idle for timed hands up":
        "Custody / interrupted active foot flight for timed hands up");
    return true;
}

void retryPairedArrest(Ped actor,Ped subject){
    // The extra intimidation task occupied the subject through the entire
    // arrest window in Test 27. Retry the native arrest without that task.
    TASK_ARREST_PED(actor,subject);
    arrestTaskState=-2;
    if(closeTo(actor,subject,2.5f)){
        const auto now=GetTickCount64();
        if(custodyClips.queue(actor,subject,CustodyClips::pair,now)){
            custodyClips.alignOnRetry=true;
            custodyClips.waitUntil=cuffAfter;
            custodyClips.checkAt=now+1300;
        }
        else fleetSample("Custody / pair unavailable / dictionary or player busy");
    }else fleetSample("Custody / pair unavailable / outside 2.5 m");
}
