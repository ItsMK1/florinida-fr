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
struct Surrender {
    ULONGLONG next=0,renew=0;
    unsigned retries=0;
    bool confirmed=false,reported=false;
    void start(Ped p,Ped me,ULONGLONG now){
        *this={};
        noteScenario(p,"before hands up");
        passengerEvents(p,true);
        // A second stop command on someone already cooperating should
        // extend the task without dropping their hands for a frame.
        if(handPose(p)==HandPose::Raised && vh::runtime.exists(0x876C37CB56703502ull))
            vh::invoke<void>(0x876C37CB56703502ull,p,60000);
        else {
            CLEAR_PED_TASKS(p,TRUE,FALSE);
            TASK_HANDS_UP(p,60000,me,1500,0);
        }
        next=now+1600;renew=now+45000;
        fleetSample("Custody / hands up requested");
    }
    void update(Ped p,Ped me,ULONGLONG now){
        if(now<next || !exists(p) || !exists(me))return;
        next=now+1400;
        if(IS_PED_DEAD_OR_DYING(p,FALSE) || !IS_PED_ON_FOOT(p) || IS_PED_CUFFED(p))return;
        const auto pose=handPose(p);
        if(pose==HandPose::Raised){
            if(!confirmed)fleetSample("Custody / both hands observed raised");
            confirmed=true;
            if(now>=renew && vh::runtime.exists(0x876C37CB56703502ull)){
                vh::invoke<void>(0x876C37CB56703502ull,p,60000);renew=now+45000;
            }
            return;
        }
        confirmed=false;
        if(pose==HandPose::Unknown && GET_ENTITY_SPEED(p)<=.65f){
            if(!reported){reported=true;fleetSample("Custody / hand pose unavailable");}
            return;
        }
        if(retries>=2){
            if(!reported){reported=true;fleetSample("Custody / no raised hands after two retries");}
            return;
        }
        ++retries;next=now+3000;renew=now+45000;
        CLEAR_PED_TASKS(p,TRUE,FALSE);
        TASK_HANDS_UP(p,60000,me,1500,0);
        fleetSample("Custody / retry hands up");
    }
};
Surrender compliance;
bool arrestObserved=false;
bool arrestActive(Ped arresting,Ped subject){
    return (vh::runtime.exists(0xBA0129776F5F60C5ull) && IS_PED_BEING_ARRESTED(subject)) ||
        (vh::runtime.exists(0x2AD242DA563387A9ull) && vh::invoke<bool>(0x2AD242DA563387A9ull,arresting));
}

// Let a standing prisoner walk and turn with the officer. Attachment
// is reserved for an incapacitated subject who cannot follow on foot.
struct Escort {
    static constexpr uint64_t follow=0xCA847381CFB51BD1ull;
    Ped leader{},person{};
    bool carried=false,walking=false;
    ULONGLONG sampleAt=0,stalledSince=0;
    unsigned retries=0;
    bool active(Ped who,Ped p) const {return person.valid() && leader==who && person==p;}
    void walk() const {
        vh::invoke<void>(follow,person,leader,Vector3{-.65f,-.32f,0,0},1.55f,-1,.42f,FALSE,FALSE,FALSE,FALSE,FALSE);
    }
    bool begin(Ped who,Ped p){
        if(person.valid() || !closeTo(who,p,3.f) || !IS_PED_ON_FOOT(who) || IS_ENTITY_DEAD(p))return false;
        const bool down=IS_PED_DEAD_OR_DYING(p,FALSE) || !IS_PED_ON_FOOT(p);
        if(down){
            if(GET_VEHICLE_PED_IS_USING(p,FALSE).valid())return false;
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
            if(carried){
                if(exists(leader) && IS_ENTITY_ATTACHED_TO_ENTITY(person,leader))DETACH_ENTITY(person,TRUE,TRUE);
            }else if(!IS_PED_DEAD_OR_DYING(person,FALSE) && IS_PED_ON_FOOT(person)){
                CLEAR_PED_TASKS(person,TRUE,FALSE);
            }
        }
        *this={};
    }
    bool tick(ULONGLONG now){
        if(!exists(person) || !exists(leader) || !IS_PED_ON_FOOT(leader) || IS_ENTITY_DEAD(person))return false;
        if(carried)return IS_ENTITY_ATTACHED_TO_ENTITY(person,leader);
        const auto gap=distance(position(leader),position(person));
        if(!(gap<9.f) || IS_PED_DEAD_OR_DYING(person,FALSE) || !IS_PED_ON_FOOT(person))return false;
        if(gap<1.45f)reachForWrist(leader,person);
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
