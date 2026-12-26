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
// TrafficStop::retainRunner/releaseRunner, wrapped in patrol.cpp.
static bool custodyRetain(Ped p);
static void custodyRelease(Ped p,bool& retained);
struct CustodyClips {
    static constexpr uint64_t valid=0xF280EAF2AC80BB34ull,load=0xCDE06B4B579D5D52ull,
        ready=0xFF64BF35D8009017ull,drop=0xAC5CC2B9B89CEBAFull,play=0xB818030E885E113Aull,
        playing=0x593B6EB7211B62A3ull,stop=0x2BF15FF56800C95Eull;
    // Series X clip_inventory: gameplay@locomotion@{male,female}_type@
    // arrest@handsup@unarmed@normal. Both use a 2.667 s intro, then a loop.
    // Test 26's interaction_ped@surrender@idle was a different, low pose.
    // Arrest clips.csv rows 0001/0002, anim.rpf@7e8dc010:
    // gameplay@grapple@unarmed@arrest@combat/stand_arrest_v1_att (officer)
    // and stand_arrest_v1_vic (subject), 6.0333 s each.
    static constexpr unsigned hands=0x4e8aa0c8u,handsFemale=0x9b529090u,
        intro=0xda8f5f53u,idle=0x4c633d07u,pair=0xf89ec4e3u,
        officerClip=0x70de28adu,subjectClip=0x9bd7a810u;
    static constexpr int introMs=2667,pairMs=6033;
    // Series-X-1.0.2.1 Animation-clips.csv, same dictionary f89ec4e3:
    // trans_prone_arrest_breakout_v2/v3/v4. Test 15 retest: the officer plays
    // ATT and the subject VIC, the same role order as stand_arrest_v1.
    // x,y,qy,qw: OH_Mover at t=0 on each breakout ATT (MK's measurements), the
    // subject's origin and turn in the officer's frame, pairX/pairY convention.
    // vicX,vicY: the officer's origin in the subject's frame from each _vic.glb,
    // kept only as an independent check of the reciprocal (tests/resistance.inc).
    struct Breakout { unsigned att,vic; int ms; float x,y,qy,qw,vicX,vicY; };
    static constexpr Breakout breakouts[]{
        {0x89f0b697u,0xc2a5d459u,5900,-.1634887f,.1643010f,.7071841f,.7070295f,-.1643275f,-.1635015f},
        {0x3daaa3c8u,0xcacd2399u,3700,-.1634953f,.1643244f,.7070689f,.7071447f,-.1643194f,-.1635063f},
        {0xa76fc287u,0x0050a21cu,4800,-.1645037f,.1642596f,.7070816f,.7071320f,-.1643108f,-.1644849f}};
    static const Breakout* breakoutFor(unsigned variant){
        return variant>=2 && variant<=4?&breakouts[variant-2]:nullptr;
    }
    // stand_arrest_v1_att OH_Mover at frame 0 (Cache/paired-roles.glb, Y up,
    // -Z forward). Game axes: x right, y forward, heading counter-clockwise.
    // The subject's origin in the officer's starting frame, and its heading.
    static constexpr float pairX=-.16348875f,pairY=.16430098f;
    static constexpr float pairQy=.71556312f,pairQw=.69854808f; // +91.38 deg about up
    static constexpr float pairCos=pairQw*pairQw-pairQy*pairQy,pairSin=2.f*pairQw*pairQy;
    // The reciprocal, the officer's origin in the subject's starting frame.
    static constexpr float backX=-pairX*pairCos-pairY*pairSin,backY=pairX*pairSin-pairY*pairCos;
    struct Marks {float x,y,c,s,reverseX,reverseY;};
    Marks startMarks() const {
        const auto* info=breakoutFor(breakout);
        if(!info)return {pairX,pairY,pairCos,pairSin,backX,backY};
        const float c=info->qw*info->qw-info->qy*info->qy,s=2.f*info->qw*info->qy;
        return {info->x,info->y,c,s,-info->x*c-info->y*s,info->x*s-info->y*c};
    }
    // Both read-back frames must hold the authored layout within this.
    static constexpr float layoutTolerance=.025f; // ~6 deg at the 0.23 m span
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
    bool seen=false,waitingForTarget=false;
    ULONGLONG bothSeenAt=0; // Last check with both pair roles playing.
    bool finalBlend=false;  // One role ended first in the last 350 ms; logged once.
    ULONGLONG inputThrough=0;
    ULONGLONG holdThrough=0; // end of the subject's finite stand-still from preparePairedEntry
    unsigned placementCount=0;
    unsigned breakout=0; // Resistance variant for this pair, 0 for the normal arrest.
    const char* obstructionIdentity=nullptr; // R11: the one obstructionProbe of this attempt. Log only.
    bool layoutSettled=false; // One short wait before re-placing a near miss.
    // Our temporary claim on an ambient subject, from placement to release().
    bool retainedSubject=false,ambientChecked=false;
    ULONGLONG ambientSettleUntil=0;
    // Series X Native-reference.csv:635 and :69, both corroborated.
    static constexpr uint64_t itemInteraction=0x0742F4121381B7F0ull,clearSecondary=0x06DF28F8E8931309ull;
    static constexpr uint64_t setYaw=0xBA3B9AE430D463F9ull,atPoint=0x53E25C7ADC65CCAEull,
        bearing=0x06D8E39DC72ADFD0ull,groundZ=0x9CE61954D5D63565ull,occupied=0xBC7CEFEA7DA35C12ull;
    // SET_ENTITY_NO_COLLISION_ENTITY(entity, entity, this frame only), Series X
    // Native-reference.csv:983 (corroborated, VISE exact match).
    static constexpr uint64_t apart=0x7DDC3C721FC840F9ull;
    bool alignEntry(Vector3 officerAt,Vector3 subjectAt,ULONGLONG now);
    // DISABLE_CONTROL_ACTION(0, action, true), as in 0fa08ab5:025a3b.
    // Renew for this frame only. Leave the camera, pause and cancel available.
    // Freezing entity physics would also suppress the motion in the arrest clips.
    // Series-X Script-enum-lists and INPUT_* control names. Only suppress
    // actions that can replace the paired task. NPC task ownership is separate.
    static void guardPairInputs(){
        constexpr uint64_t disable=0xF863094301664992ull;
        if(!vh::runtime.exists(disable))return;
        for(auto action:{0x4D8FB4C1u,0xFDA83190u,0x8FFC75D6u,0xD9D0E1C0u, // move, sprint, jump
                         0x07CE1E61u,0xF84FA74Fu,0xE30CD707u,0xCEFD9220u, // attack, aim, reload, enter
                         0xDB096B85u,0xB2F377E8u,0x215BD5F2u,0x72C288E6u}) // duck, melee, light, heavy
            vh::invoke<void>(disable,0,action,TRUE);
    }
    void guardMovement(Ped me,ULONGLONG now,bool preparing=false) const {
        if(!preparing && (dict!=pair || me!=actor || now>=inputThrough))return;
        guardPairInputs();
        // The authored origins start 0.23 m apart. Two capsules would push each
        // other off the layout, so only these two skip each other, this frame only.
        if(dict==pair && me==actor && now<inputThrough && (placementCount || first) && exists(subject) &&
           vh::runtime.exists(apart))
            vh::invoke<void>(apart,actor,subject,TRUE);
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
            gap=distance(sl,sr); // The subject's own two wrists, not officer contact.
            // Keep the original entry frame even when the root turns or falls.
            const float dx=((sl.x-l.x)+(sr.x-r.x))*.5f,dy=((sl.y-l.y)+(sr.y-r.y))*.5f;
            mismatch={dx*entryAxis.y-dy*entryAxis.x,dx*entryAxis.x+dy*entryAxis.y,
                      ((sl.z-l.z)+(sr.z-r.z))*.5f,0};
            // Cross-role: officer hands to subject wrists, best pairing.
            reach=(std::min)((std::max)(distance(l,sl),distance(r,sr)),(std::max)(distance(l,sr),distance(r,sl)));
        }
        char line[256];
        sprintf_s(line,"Custody / pair phase / officer %.3f subject %.3f / subject wrist separation %.2f m / officer to subject wrist reach %.2f m / rig %s / roots %.2f / wrist delta right forward up %.2f %.2f %.2f / valid %d",
            a,b,gap,reach,lockerRig(actor),distance(position(actor),position(subject)),mismatch.x,mismatch.y,mismatch.z,int(gap>=0));
        fleetSample(line);
    }
    void release() {
        if(!dict)return;
        // Once both breakout roles played, the subject has broken free however it ends.
        if(dict==pair && breakout && first && seen)resistance.escaped=true;
        if(dict==pair && first){
            char line[96];
            sprintf_s(line,"Custody / pair minimum horizontal separation %.2f m",minHorizontal);
            fleetSample(line);
        }
        // Only end our own clip, never the whole task stack or a foreign grip.
        if(first && exists(actor) && !IS_ENTITY_DEAD(actor))vh::invoke<void>(stop,actor,dict,first,.0625f);
        if(second && exists(subject) && !IS_ENTITY_DEAD(subject))vh::invoke<void>(stop,subject,dict,second,.0625f);
        custodyRelease(subject,retainedSubject); // No-op unless we claimed it.
        vh::invoke<void>(drop,dict);
        *this={};
    }
    bool advanceHands(Ped p,ULONGLONG now);
    bool advanceArrest(Ped who,Ped p,ULONGLONG now);
};
CustodyClips custodyClips;
bool readNearbyVehicles(Ped me,std::vector<Vehicle>& cars); // patrol.cpp
// IS_POSITION_OCCUPIED with only its vehicle flag set does not prove that a vehicle answered (R10). R11 compared
// one positive sample with a capsule read in the tick that launched it: all 19 reads were still pending and the
// handle was dropped. R12 keeps that one sample with its place, both roles and where they stood, and reads it on
// later ticks (casualty_query::scan also allows 6 reads). Two upright capsules contain the sampled sphere:
// vehicles (mask 2), then people and ragdolls (mask 12, as casualty_query). What each mask covers is not proven,
// so the nearest listed vehicle's box is measured as well. Pending, expired or unread is never clear.
struct ObstructionProbe {
    enum class Read { Unread, Pending, Clear, Hit };
    static constexpr unsigned maxReads=6;
    static constexpr ULONGLONG maxAge=250;
    static constexpr float settled=.05f; // a role further than this from where it was sampled voids the result
    const char* owner="";const char* where="";
    Ped officer{},subject{},ignored{};
    Vector3 at{},officerAt{},subjectAt{};
    float range=0,carGap=-1.f;
    bool otherClears=false,expired=false;
    int rays[2]{};
    Read state[2]{};
    Entity hit[2]{};
    float hitOff[2]{-1.f,-1.f}; // hit point to sample, horizontal
    unsigned reads=0;
    ULONGLONG since=0;

    static bool isCar(Entity e){
        constexpr uint64_t isVehicle=0xA03313B33C26950Bull;
        return e.valid() && exists(e) && vh::runtime.exists(isVehicle) && vh::invoke<bool>(isVehicle,e);
    }
    // Horizontal distance from a point to the nearest listed vehicle's oriented box, 0 inside it, 99 with none
    // near. -1: the list or a near vehicle's size could not be read. Bounds as RecoveryUnit::modelDimensions.
    static float nearestCar(Ped me,Vector3 spot){
        constexpr uint64_t bounds=0x2FAB58182347222Aull,model=0x6DEF2C9A2589560Cull;
        std::vector<Vehicle> cars;
        if(!vh::runtime.exists(bounds) || !vh::runtime.exists(model) || !readNearbyVehicles(me,cars))return -1.f;
        float best=99.f;
        for(auto car:cars){
            if(distance(position(car),spot)>20.f)continue;
            alignas(16) std::array<float,8> mn{},mx{};
            vh::invoke<void>(bounds,vh::invoke<uint64_t>(model,car),mn.data(),mx.data());
            bool sized=false;
            for(int stride:{1,2}){
                const Vector3 lo{mn[0],mn[stride],mn[2*stride],0},hi{mx[0],mx[stride],mx[2*stride],0};
                if(!(hi.x>lo.x+.4f && hi.y>lo.y+.5f && hi.z>lo.z+.2f && distance(lo,hi)<30.f &&
                     lo.x<0.f && hi.x>0.f && lo.y<0.f && hi.y>0.f))continue;
                const auto local=GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(car,spot);
                const float dx=(std::max)(0.f,(std::max)(lo.x-local.x,local.x-hi.x));
                const float dy=(std::max)(0.f,(std::max)(lo.y-local.y,local.y-hi.y));
                best=(std::min)(best,std::hypot(dx,dy));sized=true;break;
            }
            if(!sized)return -1.f;
        }
        return best;
    }
    bool pending() const {return state[0]==Read::Pending || state[1]==Read::Pending;}
    bool vehicle() const {return (carGap>=0.f && carGap<=range) || (state[0]==Read::Hit && isCar(hit[0]));}
    // Both completed: the role that was not ignored answered the people capsule, nothing the vehicle capsule.
    bool onlyPartner() const {
        const auto partner=ignored==officer?subject:officer;
        return state[0]==Read::Clear && state[1]==Read::Hit && hit[1].valid() && hit[1]==partner && exists(partner);
    }
    // One sample at a time. A newer one replaces a pending one and never inherits its answer.
    // skipped: the role that the positive query ignored.
    void launch(const char* who,const char* place,Vector3 sample,float radius,Ped me,Ped p,Ped skipped){
        if(pending())report(" / replaced by a new sample");
        *this={};
        owner=who;where=place;at=sample;range=radius;officer=me;subject=p;ignored=skipped;
        officerAt=position(me);subjectAt=position(p);since=GetTickCount64();
        otherClears=!vh::invoke<bool>(CustodyClips::occupied,at,range,FALSE,TRUE,FALSE,FALSE,FALSE,
                                      ignored==officer?subject:officer,FALSE);
        carGap=nearestCar(me,at);
        if(vh::runtime.exists(casualty_query::capsule) && vh::runtime.exists(casualty_query::result)){
            auto low=at,high=at;
            low.z-=.3f;high.z+=.3f;
            for(int i=0;i<2;++i){
                rays[i]=vh::invoke<int>(casualty_query::capsule,low,high,range,i?12:2,i?ignored:Entity{},7);
                if(rays[i])state[i]=Read::Pending;
            }
        }
        if(!pending())report("");
    }
    // Once per tick while pending. The first read may fall in the launching tick, as in casualty_query::scan.
    void poll(){
        if(!pending())return;
        ++reads;
        const bool late=GetTickCount64()-since>maxAge; // e.g. ticks stopped off duty: the handle is not trusted
        for(int i=0;i<2;++i){
            if(state[i]!=Read::Pending)continue;
            if(late){state[i]=Read::Unread;expired=true;continue;}
            alignas(16) uint64_t solid=0;
            alignas(16) std::array<float,8> point{},normal{};
            alignas(16) Entity object{};
            const auto got=vh::invoke<unsigned>(casualty_query::result,rays[i],&solid,point.data(),normal.data(),&object,FALSE);
            if(got==1){
                if(reads>=maxReads){state[i]=Read::Unread;expired=true;}
                continue;
            }
            state[i]=got!=2?Read::Unread:solid?Read::Hit:Read::Clear;
            if(state[i]==Read::Hit){hit[i]=object;hitOff[i]=std::hypot(point[0]-at.x,point[1]-at.y);}
        }
        if(!pending())report("");
    }
    const char* text(int i) const {
        switch(state[i]){
            case Read::Pending:return "pending";
            case Read::Clear:return "clear";
            case Read::Hit:return !hit[i].valid()?"hit without entity":hit[i]==officer?"officer":hit[i]==subject?"subject":
                isCar(hit[i])?"vehicle":"other entity";
            default:return expired?"expired":"unread";
        }
    }
    void report(const char* note) const {
        const bool own=ignored==officer;
        char line[400];
        _snprintf_s(line,sizeof(line),_TRUNCATE,"%s / obstruction check / %s / ignoring %s hit / ignoring %s clears %d"
                    " / vehicle capsule %s / people capsule %s / hit points %.2f %.2f m / nearest vehicle box %.2f m"
                    " / %u reads / officer moved %.2f subject %.2f m%s",
                    owner,where,own?"officer":"subject",own?"subject":"officer",int(otherClears),text(0),text(1),
                    hitOff[0],hitOff[1],carGap,reads,exists(officer)?distance(position(officer),officerAt):-1.f,
                    exists(subject)?distance(position(subject),subjectAt):-1.f,note);
        fleetSample(line);
    }
};
ObstructionProbe obstructionProbe;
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
bool arrestingSomeone(Ped actor){
    return vh::runtime.exists(0x2AD242DA563387A9ull) && vh::invoke<bool>(0x2AD242DA563387A9ull,actor);
}
// Queue the authored standing pair for an eligible standing subject. Needs
// cuffAfter set; false leaves everything as it was.
bool preparePairedEntry(Ped actor,Ped subject,ULONGLONG now){
    if(IS_PED_CUFFED(subject) || taskRunning(subject,106) || !closeTo(actor,subject,2.5f) ||
       !IS_PED_ON_FOOT(actor) || !canStandForArrest(subject) ||
       !custodyClips.queue(actor,subject,CustodyClips::pair,now))return false;
    retryArrestAt=0;
    custodyClips.breakout=resistance.variant;
    custodyClips.waitUntil=cuffAfter;
    custodyClips.checkAt=now+1;
    custodyClips.inputThrough=now+1200;
    // Hold only until the scripted pair takes over. A native grip
    // or cancellation must never leave an NPC permanently frozen.
    // Finite: advanceArrest() renews both only while the pair is still pending.
    if(vh::runtime.exists(0x126CE6A66E641EC1ull)){
        vh::invoke<void>(0x126CE6A66E641EC1ull,subject,1200);
        custodyClips.holdThrough=now+1200;
    }
    return true;
}
bool arrestActive(Ped arresting,Ped subject);
void requestArrest(Ped actor,Ped subject,ULONGLONG now){
    lowerHandsUntil=settleUntil=0;reportedSignals=0;arrestAligned=false;
    arrestTaskState=-2;
    arrestRole.enable(actor);
    retryArrestAt=now+1800;
    cuffAfter=now+6500;
    deadline=cuffAfter+9000;
    // Scripted first: with task 12 idle and no grip, the authored pair runs
    // without TASK_ARREST_PED. Anything else keeps the native request.
    if(!arrestActive(actor,subject) && preparePairedEntry(actor,subject,now)){
        fleetSample(resistance.variant?"Custody / resistance breakout requested / native arrest not issued":
                                       "Custody / scripted standing pair requested / native arrest not issued");
        return;
    }
    // A resisting subject never gets the native arrest. monitor() ends the
    // attempt without cuffs on its next tick.
    if(resistance.variant){
        retryArrestAt=0;
        fleetSample("Custody / resistance breakout unavailable / native arrest not issued");
        return;
    }
    TASK_ARREST_PED(actor,subject);
    fleetSample("Custody / native paired arrest requested");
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
    if(firstIdle && !signals && preparePairedEntry(actor,subject,GetTickCount64()))
        fleetSample("Custody / inactive native arrest / preparing paired entry");
    return signals!=0;
}
bool arrestActive(Ped arresting,Ped subject){
    return detained(subject) || grappled(subject) || grappled(arresting) ||
        arrestingSomeone(arresting) ||
        taskRunning(arresting,12);
}

// FR walks a standing prisoner only. The game's own pickup prompt owns
// lifting, carrying and setting down an injured person.
static bool escortBlocked(Vector3 from,Vector3 to); // Map, objects and vehicles: TrafficStop::solidBetween, wrapped in patrol.cpp.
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
    static constexpr Vector3 offset{-.65f,-.32f,0,0},playerOffset{.7f,-.8f,0,0};
    Vector3 priorGoal{},priorPosition{};
    bool sampled=false;
    // 80b5a349:00a6e3 checks the actual entity held by the player.
    static Entity heldBy(Ped who){
        constexpr uint64_t firstCarried=0xB0D3D66927F932D5ull;
        const Entity held=vh::runtime.exists(firstCarried)?vh::invoke<Entity>(firstCarried,who):Entity{};
        return gripped(held)?Entity{}:held;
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
        if(gripped(p))return grappled(p); // our own attachment is not somebody else's hold
        return occupiedElsewhere(p) || grappled(p) || stateOf(p)!=0 || carrierOf(p).valid();
    }
    // The player's escort: a hand on the arm. The prisoner is attached a step ahead on the officer's right and plays the
    // game's own cuffed idle, walk or run. The officer's right arm holds one frame of the arrest clip through the ready
    // stance's walking filter, so the legs stay the player's. Until it takes hold, or if it can't, they follow as before.
    // gripPhase and gripOffset are one measurement: the palm in stand_arrest_v1_att at 2.80 s, on the left elbow of the
    // cuffed walk. Change both together.
    static constexpr float gripPhase=.4641f,gripReach=2.6f; // reach: a follower 1.6 m straight behind is 2.2 m from the grip
    static constexpr Vector3 gripOffset{.61f,.50f,0,0};
    // Animation-clips.csv: gameplay@locomotion@male_type@arrest@handcuffs@back @idle@stance_left, @walk and
    // @run@stance_neutral. The walk covers 1.81 m/s and the run 4.50 m/s.
    static constexpr unsigned cuffedIdle=0xf672de2bu,cuffedWalk=0x7378d35eu,cuffedRun=0xf9459591u,
        idleClip=0x71c21326u,moveClip=0xe61dc582u,armFilter=0x72bc0f25u;
    static constexpr float walkCovers=1.81f,runCovers=4.5f;
    static constexpr int gripTriesMax=3,poseTriesMax=5;
    static constexpr ULONGLONG gripBlendMs=350,gripConfirmMs=900,gripAgainMs=1500;
    static constexpr uint64_t clipPhase=0x61D7758C9D8ADFC7ull;
    struct Grip {
        Ped person{},leader{};
        unsigned steps=0; // the cuffed dictionary the prisoner is playing
        float rate=0.f,turn=0.f;
        Vector3 from{};   // where they stood in the officer's frame, blended to gripOffset
        bool settled=false,posed=false,logged=false;
        int poseTries=0;
        ULONGLONG since=0,stepAt=0,poseAt=0,wallAt=0;
    };
    static inline Grip grip;
    bool gripLoaded=false;
    int gripTries=0;
    ULONGLONG gripAt=0;
    static bool gripped(Entity p){return grip.person.valid() && p==grip.person;}
    static unsigned clipFor(unsigned dict){return dict==cuffedIdle?idleClip:moveClip;}
    static bool clipOn(Ped p,unsigned dict,unsigned clip){return vh::invoke<bool>(CustodyClips::playing,p,dict,clip,1);}
    static void playLoop(Ped p,unsigned dict,unsigned clip,float phase,float speed,bool arm){
        CustodyClips::Params params;
        params.dict=dict;params.clip=clip;
        std::memcpy(&params.field10,&phase,sizeof(phase));
        params.field14=speed; // the playback speed: the holster draw's 1.25 logs phase .14 after 375 ms of 3.4 s
        params.fadeIn=params.fadeOut=.2f;
        if(arm){params.flags=49;params.secondary=1;params.field1c=armFilter;}
        else params.flags=1;
        vh::invoke<void>(CustodyClips::play,p,&params);
    }
    // Safe on every exit, also when nobody is held.
    static void letGo(){
        const Grip held=std::exchange(grip,{});
        if(!held.person.valid())return;
        if(held.posed && exists(held.leader) && !IS_ENTITY_DEAD(held.leader))
            vh::invoke<void>(CustodyClips::stop,held.leader,CustodyClips::pair,CustodyClips::officerClip,.2f);
        if(!exists(held.person))return;
        if(held.steps && !IS_ENTITY_DEAD(held.person))
            vh::invoke<void>(CustodyClips::stop,held.person,held.steps,clipFor(held.steps),.2f);
        if(IS_ENTITY_ATTACHED_TO_ENTITY(held.person,held.leader))DETACH_ENTITY(held.person,TRUE,TRUE);
    }
    bool gripReady(){
        if(!gripLoaded){
            for(auto id:{CustodyClips::valid,CustodyClips::load,CustodyClips::ready,CustodyClips::play,CustodyClips::playing,
                         CustodyClips::stop,CustodyClips::drop,CustodyClips::atPoint,clipPhase,0x54F86920946442C7ull,
                         0x4071352C9B321629ull,0x6B68FAC1EAB5C3ADull})
                if(!vh::runtime.exists(id)){gripTries=gripTriesMax;return false;}
            for(unsigned dict:{cuffedIdle,cuffedWalk,cuffedRun,CustodyClips::pair})
                if(!vh::invoke<bool>(CustodyClips::valid,dict)){gripTries=gripTriesMax;return false;}
            for(unsigned dict:{cuffedIdle,cuffedWalk,cuffedRun,CustodyClips::pair})vh::invoke<void>(CustodyClips::load,dict);
            gripLoaded=true;
        }
        for(unsigned dict:{cuffedIdle,cuffedWalk,cuffedRun,CustodyClips::pair})
            if(!vh::invoke<bool>(CustodyClips::ready,dict))return false;
        return true;
    }
    // From the officer's waist (a car's bonnet counts) to a point in their own frame.
    bool blockedTo(float x,float y) const {
        return escortBlocked(position(leader),GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(leader,{x,y,0,0}));
    }
    // Past the prisoner's far shoulder, so they never end up inside a wall, door frame or car.
    bool gripBlocked() const {return blockedTo(gripOffset.x*1.4f,gripOffset.y*1.4f);}
    // Back to the follow order. A blocked prisoner is put behind the officer, or where the officer stands if that is blocked too.
    void loseGrip(const char* why,bool behind,ULONGLONG now){
        letGo();
        if(behind)vh::invoke<void>(CustodyClips::atPoint,person,blockedTo(.4f,-1.1f)?position(leader):
                                   GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(leader,{.3f,-.8f,0,0}),TRUE,TRUE,FALSE,0.f);
        gripAt=now+gripAgainMs;sampled=false;stalledSince=0;catchingUp=false;
        walk();
        char line[112];
        sprintf_s(line,"Escort / hand off the arm / %s / following",why);
        fleetSample(line);
    }
    void gripAttach(ULONGLONG now){
        const float t=(std::min)(1.f,float(now-grip.since)/float(gripBlendMs));
        // turn is in radians, as the tow winch passes it. The unit is unproven: if it is degrees they turn at once.
        ATTACH_ENTITY_TO_ENTITY(person,leader,-1,{grip.from.x+(gripOffset.x-grip.from.x)*t,
            grip.from.y+(gripOffset.y-grip.from.y)*t,0,0},{0,0,grip.turn*(1.f-t),0},FALSE,FALSE,FALSE,TRUE,2);
        grip.settled=t>=1.f;
    }
    void gripSteps(ULONGLONG now){
        const float speed=GET_ENTITY_SPEED(leader);
        const unsigned dict=!(speed>.25f)?cuffedIdle:speed<2.6f?cuffedWalk:cuffedRun;
        const float rate=dict==cuffedIdle?1.f:std::clamp(speed/(dict==cuffedWalk?walkCovers:runCovers),.5f,1.5f);
        if(grip.steps && now<grip.stepAt+300)return;
        const bool on=grip.steps && clipOn(person,grip.steps,clipFor(grip.steps));
        if(on && dict==grip.steps && std::abs(rate-grip.rate)<.2f)return;
        // Keep the stride when only the speed changes.
        const float phase=on && dict==grip.steps?vh::invoke<float>(clipPhase,person,dict,clipFor(dict)):0.f;
        playLoop(person,dict,clipFor(dict),phase>=0.f && phase<1.f?phase:0.f,rate,false);
        grip.steps=dict;grip.rate=rate;grip.stepAt=now;
    }
    void gripPose(ULONGLONG now){
        if(IS_PED_ARMED(leader,4)){ // a weapon needs that arm
            if(std::exchange(grip.posed,false))
                vh::invoke<void>(CustodyClips::stop,leader,CustodyClips::pair,CustodyClips::officerClip,.2f);
            grip.poseTries=0;
            return;
        }
        if(now<grip.poseAt+700)return;
        if(grip.posed && clipOn(leader,CustodyClips::pair,CustodyClips::officerClip)){
            if(now>=grip.poseAt+3000)grip.poseTries=0; // it stayed on: a later interruption starts a new count
            return;
        }
        if(grip.poseTries>=poseTriesMax)return;
        playLoop(leader,CustodyClips::pair,CustodyClips::officerClip,gripPhase,0.f,true);
        grip.posed=true;grip.poseAt=now;++grip.poseTries;
    }
    // True while the prisoner is held. Every tick, since the first steps blend them into place.
    bool hold(ULONGLONG now){
        const bool unsteady=falling(leader) || GET_VEHICLE_PED_IS_USING(leader,FALSE).valid();
        if(!grip.person.valid()){
            if(gripTries>=gripTriesMax || now<gripAt || unsteady || !gripReady())return false;
            const auto here=position(person),origin=position(leader);
            if(distance(here,GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(leader,gripOffset))>gripReach || gripBlocked()){
                gripAt=now+250;
                return false;
            }
            const float yaw=GET_ENTITY_HEADING(leader),dx=here.x-origin.x,dy=here.y-origin.y;
            grip.person=person;grip.leader=leader;grip.since=now;
            grip.from={dx*std::cos(yaw)+dy*std::sin(yaw),dy*std::cos(yaw)-dx*std::sin(yaw),0,0};
            grip.turn=std::remainder(GET_ENTITY_HEADING(person)-yaw,6.283185307f);
            catchingUp=false;stalledSince=0;
            gripAttach(now);
            fleetSample("Escort / hand on the arm");
        }else if(unsteady){
            loseGrip("officer unsteady or entering a vehicle",false,now);
            return false;
        }else if(now>=grip.wallAt){
            grip.wallAt=now+100;
            if(gripBlocked()){loseGrip("no room beside the officer",true,now);return false;}
        }
        if(!grip.settled)gripAttach(now);
        else if(now>=grip.since+gripConfirmMs && !IS_ENTITY_ATTACHED_TO_ENTITY(person,leader)){
            ++gripTries;
            loseGrip("attachment not confirmed",false,now);
            return false;
        }
        gripSteps(now);
        gripPose(now);
        if(!grip.logged && now>=grip.since+2000){
            grip.logged=true;
            char line[176];
            sprintf_s(line,"Escort / held / arm clip %d phase %.3f of %.3f / steps %08x %d / officer %.1f m/s / apart %.2f m",
                      int(clipOn(leader,CustodyClips::pair,CustodyClips::officerClip)),
                      double(vh::invoke<float>(clipPhase,leader,CustodyClips::pair,CustodyClips::officerClip)),double(gripPhase),
                      grip.steps,int(clipOn(person,grip.steps,clipFor(grip.steps))),double(GET_ENTITY_SPEED(leader)),
                      double(distance(position(person),position(leader))));
            fleetSample(line);
        }
        return true;
    }
    // Ends the hold and forgets the escort without touching anyone's tasks.
    void forget(){
        if(grip.person==person)letGo(); // never the player's hold from the transport guard's escort
        if(gripLoaded)for(unsigned dict:{cuffedIdle,cuffedWalk,cuffedRun,CustodyClips::pair})
            vh::invoke<void>(CustodyClips::drop,dict);
        *this={};
    }
    Ped leader{},person{};
    bool walking=false,walkingWithPlayer=false,catchingUp=false;
    ULONGLONG sampleAt=0,stalledSince=0,catchUntil=0;
    unsigned retries=0;
    // R29: 4 of the 5 logged player escorts stalled. The place asked for was 1.41 m behind the officer, and a follower
    // standing there was called stalled from 1.5 m (one catch-up timed out at 1.58 m). The order was also always a slow
    // walk of .8. Close is now 2.1 m, and the pace follows the officer's own speed and the gap.
    static constexpr float closeGap=2.1f;
    float pace=.8f;
    unsigned paceLines=0;
    ULONGLONG paceAt=0;
    static float paceFor(float leaderSpeed,float gap,float now){
        // A faster pace is kept until the follower is close and the officer is slow again.
        if(gap>6.f || leaderSpeed>3.f)return 2.1f;
        if(gap>3.f || leaderSpeed>1.5f)return (std::max)(1.5f,now>2.f && gap>3.f?now:1.5f);
        return gap<closeGap?(leaderSpeed>.9f?1.2f:.8f):now;
    }
    bool active(Ped who,Ped p) const {return person.valid() && leader==who && person==p;}
    static bool occupiedElsewhere(Ped p){
        return !gripped(p) && vh::runtime.exists(attachedAny) && vh::invoke<bool>(attachedAny,p);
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
            vh::invoke<void>(follow,person,leader,playerOffset,pace,-1,.1f,TRUE,TRUE,FALSE,FALSE,FALSE);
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
        if(grip.person==person)letGo();
        if(exists(person) && !IS_ENTITY_DEAD(person) && !downed(person) && !busy(person) &&
           (walkingWithPlayer?outsideVehicle(person):IS_PED_ON_FOOT(person)) &&
           !detained(person) && !taskRunning(person,106) &&
           !(walkingWithPlayer && exists(leader) && heldBy(leader)==person)){
            if(walkingWithPlayer)Surrender::retain(person,false);
            CLEAR_PED_TASKS(person,TRUE,FALSE);
        }
        forget();
    }
    bool tick(ULONGLONG now){
        if(!exists(person) || !exists(leader) || !IS_PED_ON_FOOT(leader) || IS_ENTITY_DEAD(person))return false;
        if(grappled(leader) || detained(leader) || detained(person) ||
           (walkingWithPlayer && heldBy(leader).valid()))return false;
        const auto current=position(person);
        const auto gap=distance(position(leader),current);
        if(!(gap<(walkingWithPlayer?15.f:9.f)) || busy(person) || downed(person) ||
           !(walkingWithPlayer?outsideVehicle(person):IS_PED_ON_FOOT(person)))return false;
        if(walkingWithPlayer && hold(now))return true;
        // Until then the follow task owns locomotion.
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
        if(catchingUp && (gap<closeGap || now>=catchUntil)){
            catchingUp=false;stalledSince=0;
            if(walkingWithPlayer){pace=paceFor(float(GET_ENTITY_SPEED(leader)),gap,pace);paceAt=now;}
            walk();
            if(gap<closeGap)retries=0;
            if(gap<closeGap)fleetSample("Escort / catch-up confirmed within 2.1 m");
            else{
                // Sampled before the reissue: walking is this tick, observed is any time in this escort.
                char line[224];
                sprintf_s(line,"Escort / catch-up timed out / follow reissued / gap %.2f m error %.2f m / walking %d observed %d",
                          gap,error,int(steps),int(walking));
                fleetSample(line);
            }
            return true;
        }
        if(catchingUp)return true;
        if(walkingWithPlayer && now>=paceAt+1000){
            const float speed=GET_ENTITY_SPEED(leader);
            const float wanted=std::isfinite(speed)?paceFor(speed,gap,pace):pace;
            if(std::abs(wanted-pace)>.25f){
                pace=wanted;paceAt=now;stalledSince=0;
                // The same order with a new speed. The locomotion reset in walk() belongs to the first order only.
                vh::invoke<void>(follow,person,leader,playerOffset,pace,-1,.1f,TRUE,TRUE,FALSE,FALSE,FALSE);
                if(paceLines<12){
                    ++paceLines;
                    char line[112];
                    sprintf_s(line,"Escort / pace %.1f / officer %.1f m/s / gap %.1f m",double(pace),double(speed),double(gap));
                    fleetSample(line);
                }
                return true;
            }
        }
        // Test 26 confirmed that direct return closed the gap after all
        // three stalls. Use it after one stationary sample, without spending
        // five seconds reissuing the same failed follow order.
        if(walkingWithPlayer && gap>=closeGap && !closing && retries<2 &&
           (gap>3.5f || (stalledSince && now-stalledSince>=500)) && vh::runtime.exists(approach)){
            ++retries;catchingUp=true;catchUntil=now+5500;
            vh::invoke<void>(approach,person,leader,5500,1.f,2.1f);
            char line[112];
            sprintf_s(line,"Escort / stalled follow / returning to officer / gap %.1f m / officer %.1f m/s",double(gap),
                      double(GET_ENTITY_SPEED(leader)));
            fleetSample(line);
            return true;
        }
        // A close follower can stand on either side during a turn, without
        // needing a new path through the officer.
        if((walkingWithPlayer?gap<closeGap:error<.95f) || closing){stalledSince=0;retries=0;return true;}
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
        if(Escort::gripped(p))return Result::Idle; // walked by the arm, not carried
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
// stand_arrest_v1 starts both roles from one authored layout. Keep the
// current direction between them, place both origins on that layout and turn
// each to its authored heading, so any standing angle uses the same pair.
// Validate both paths before either write, then read back both frames.
static bool custodyFloor(Vector3 point,float& height);
static bool custodyWall(Vector3 from,Vector3 to);
bool nearbyRoster(Ped me,std::vector<Ped>& roster);
bool retainedPrisoner(Ped p);
bool CustodyClips::alignEntry(Vector3 a,Vector3 b,ULONGLONG now){
    const float gap=std::hypot(b.x-a.x,b.y-a.y);
    // A surrender exit can carry residual motion after task 12 ends.
    // Use this tick's positions, while both roles are still under the guard.
    {
        // One distinct reason each: these three used to share a single line.
        char skipped[112]{};
        const int task=custodyTaskState(actor,12);
        if(task!=7)sprintf_s(skipped,"Custody / placement skipped / officer task 12 status %d",task);
        else if(gap<.05f)sprintf_s(skipped,"Custody / placement skipped / actors overlap / gap %.2f",gap);
        else if(std::abs(a.z-b.z)>.35f)sprintf_s(skipped,"Custody / placement skipped / elevation %.2f m",std::abs(a.z-b.z));
        if(skipped[0]){fleetSample(skipped);return false;}
    }
    for(auto id:{setYaw,bearing,atPoint,occupied})if(!vh::runtime.exists(id)){
        fleetSample("Custody / placement API unavailable");return false;
    }
    const auto marks=startMarks();
    const float span=std::hypot(marks.x,marks.y),across=marks.x/span,along=marks.y/span;
    unsigned floors=0,slopes=0,obstacles=0,contactSamples=0,motion=0,walls=0,people=0,prisoners=0;
    // Test 15 16:54:11/16:54:29: "obstruction 9" with no way to tell a car from a person.
    unsigned carBlocks=0,personBlocks=0,officerPath=0,subjectPath=0;
    auto flat=[](Vector3 p,Vector3 q){return std::hypot(p.x-q.x,p.y-q.y);};
    // Hypothesis from Test 12/13 (every layout rejected): the people probe may
    // have hit the partner itself. Near the partner the probe skips people, so
    // other listed people are checked by position there instead. Vehicles always
    // count; people count everywhere else through the probe.
    std::vector<Ped> roster;
    const bool listed=nearbyRoster(actor,roster);
    std::vector<Vector3> others;
    std::vector<bool> ownPrisoner; // Test 15 16:56:50: bystander 9 beside a just-retained prisoner.
    for(auto p:roster)if(p!=subject && p!=actor){others.push_back(position(p));ownPrisoner.push_back(retainedPrisoner(p));}
    // R11: evidence only, the layout stays refused. Each path already ignores its own role, so a self hit
    // cannot explain a sample here; the partner could, but nothing proves the partner's body harmless.
    auto identify=[&](const char* where,Vector3 sample,float range,Ped ignored){
        if(obstructionIdentity)return;
        // R12: the capsules answer on a later tick, after this refusal; tackle.guard() reads and logs them.
        obstructionProbe.launch("Custody",where,sample,range,actor,subject,ignored);
        obstructionIdentity=obstructionProbe.vehicle()?"box contact":"unconfirmed";
    };
    auto clear=[&](Ped ped,Vector3 from,Vector3& to,Vector3 partnerFrom,Vector3 partnerTo){
        const float travel=flat(from,to);
        if(!(travel<=1.55f))return false;
        float start=0,end=0;
        if(!custodyFloor(from,start) || !custodyFloor(to,end)){++floors;return false;}
        if(std::abs(start-end)>.16f){++slopes;return false;}
        to.z=from.z+end-start;
        if(travel>.05f && custodyWall(from,to)){++walls;return false;}
        const int steps=(std::max)(1,int(std::ceil(travel/.32f)));
        for(int i=1;i<=steps;++i){
            const float t=float(i)/steps;
            const Vector3 v{from.x+t*(to.x-from.x),from.y+t*(to.y-from.y),start+.92f+t*(end-start),0};
            const bool partner=flat(v,partnerFrom)<.75f || flat(v,partnerTo)<.75f;
            contactSamples+=partner;
            if(partner){
                // Unlisted area: fail closed rather than skip people blindly.
                if(!listed){++people;return false;}
                for(size_t k=0;k<others.size();++k){
                    const auto& o=others[k];
                    if(flat(v,o)<.6f && std::abs(o.z-from.z)<1.8f){++people;prisoners+=ownPrisoner[k];return false;}
                }
            }
            if(vh::invoke<bool>(occupied,v,.32f,FALSE,TRUE,partner?FALSE:TRUE,FALSE,FALSE,ped,FALSE)){
                ++obstacles;++(ped==actor?officerPath:subjectPath);
                // Near the partner the people flag is off. Elsewhere, ask again with
                // vehicles alone. Either is a flag result, not an identity: see identify().
                if(partner || vh::invoke<bool>(occupied,v,.32f,FALSE,TRUE,FALSE,FALSE,FALSE,ped,FALSE)){
                    ++carBlocks;identify(ped==actor?"officer path":"subject path",v,.32f,ped);
                }else ++personBlocks;
                return false;
            }
        }
        return true;
    };
    // Share of the closing done by the officer, then the whole layout turned
    // about the midpoint when the straight approach is blocked.
    struct Layout{float share,angle,lateral=0.f;};
    unsigned tried=0;
    for(auto layout:{Layout{1,0},Layout{.5f,0},Layout{0,0},Layout{.5f,.523599f},Layout{.5f,-.523599f},
                     Layout{.5f,1.047198f},Layout{.5f,-1.047198f},Layout{.5f,1.570796f},Layout{.5f,-1.570796f},
                     Layout{.5f,0,.72f},Layout{.5f,0,-.72f},
                     Layout{.5f,0,1.18f},Layout{.5f,0,-1.18f}}){
        // Test 15 16:56:50. Rotating about the same crowded midpoint
        // rejected all nine starts. Try moving both sideways on clear paths.
        // Test 15 16:54:29 (0.76 m): every sample was in the partner zone,
        // so a vehicle blocked all nine. Step away from it the same way.
        // A car can clear a footstep but still obstruct the wider clip sweep.
        // Try the longer move only for vehicle clearance, with both paths checked.
        if(layout.lateral && (gap>1.5f || !(carBlocks || motion || (listed && people && std::abs(layout.lateral)<1.f))))continue;
        ++tried;
        const float ux=(b.x-a.x)/gap,uy=(b.y-a.y)/gap;
        const float wx=ux*std::cos(layout.angle)-uy*std::sin(layout.angle);
        const float wy=uy*std::cos(layout.angle)+ux*std::sin(layout.angle);
        Vector3 officerMark=a,subjectMark=b;
        if(layout.angle==0){
            const float closing=layout.share*(gap-span);
            officerMark.x=a.x+wx*closing;officerMark.y=a.y+wy*closing;
        }else{
            officerMark.x=(a.x+b.x)*.5f-wx*span*.5f;officerMark.y=(a.y+b.y)*.5f-wy*span*.5f;
        }
        officerMark.x-=wy*layout.lateral;officerMark.y+=wx*layout.lateral;
        subjectMark.x=officerMark.x+wx*span;subjectMark.y=officerMark.y+wy*span;
        if(!clear(actor,a,officerMark,b,subjectMark) || !clear(subject,b,subjectMark,a,officerMark) ||
           std::abs(officerMark.z-subjectMark.z)>.25f)continue;
        // Room for the clip's own motion around both bodies. Vehicles only,
        // the two actors overlap by design.
        const Vector3 middle{(officerMark.x+subjectMark.x)*.5f,(officerMark.y+subjectMark.y)*.5f,
                             (officerMark.z+subjectMark.z)*.5f,0};
        if(vh::invoke<bool>(occupied,middle,.9f,FALSE,TRUE,FALSE,FALSE,FALSE,actor,FALSE)){
            ++motion;identify("clip space",middle,.9f,actor);continue;
        }
        // Officer forward: the layout direction turned back by the authored
        // bearing. Subject forward: the officer's turned by the authored heading.
        const float fx=along*wx-across*wy,fy=across*wx+along*wy;
        const float sx=fx*marks.c-fy*marks.s,sy=fx*marks.s+fy*marks.c;
        const auto heading=vh::invoke<float>(bearing,fx,fy);
        const auto other=vh::invoke<float>(bearing,sx,sy);
        if(!std::isfinite(heading) || !std::isfinite(other))return false;
        const float moveA=distance(a,officerMark),moveB=distance(b,subjectMark);
        // Keep an ambient subject from being culled while we hold it in place.
        // retainRunner refuses any existing mission actor, so no ownership changes.
        const bool presentBefore=exists(subject);
        if(!retainedSubject && presentBefore && !IS_ENTITY_A_MISSION_ENTITY(subject))retainedSubject=custodyRetain(subject);
        // Yield to monitor's loss path without issuing another task on a missing handle.
        if(!presentBefore || !exists(subject)){
            fleetSample("Custody / subject lost before placement");
            return true;
        }
        // Pair-only exemption from before the first write, not only from the next frame.
        if(vh::runtime.exists(apart))vh::invoke<void>(apart,actor,subject,TRUE);
        if(moveA>.001f)vh::invoke<void>(atPoint,actor,officerMark,TRUE,TRUE,FALSE,0.f);
        if(moveB>.001f && exists(subject))vh::invoke<void>(atPoint,subject,subjectMark,TRUE,TRUE,FALSE,0.f);
        vh::invoke<void>(setYaw,actor,heading);
        if(exists(subject))vh::invoke<void>(setYaw,subject,other);
        ++placementCount;
        const bool presentAfter=exists(subject);
        char line[240];
        sprintf_s(line,"Custody / placed authored pair / layout %u / officer %.2f m subject %.2f m / start gap %.2f / attempt %u"
                       " / subject present before %d after %d / retained %d mission readback %d",
                  tried,moveA,moveB,gap,placementCount,int(presentBefore),int(presentAfter),int(retainedSubject),
                  int(presentAfter && IS_ENTITY_A_MISSION_ENTITY(subject)));
        fleetSample(line);
        inputThrough=now+900;checkAt=now+1;
        return true;
    }
    char line[400];
    sprintf_s(line,"Custody / rejected layouts / no floor %u slope %u wall %u obstruction %u bystander %u clip space %u gap %.2f / partner contact samples %u / own prisoner %u"
                   " / obstruction vehicle %u person %u / officer path %u subject path %u / layouts %u / vehicle identity %s",
              floors,slopes,walls,obstacles,people,motion,gap,contactSamples,prisoners,carBlocks,personBlocks,officerPath,subjectPath,tried,
              obstructionIdentity?obstructionIdentity:"not checked");
    fleetSample(line);
    return false;
}
bool CustodyClips::advanceArrest(Ped who,Ped p,ULONGLONG now){
    if(dict!=pair)return false;
    auto cancel=[&](const char* reason){
        std::string event(reason);
        const auto suffix=event.find(" / direct cuffs");
        if(breakout && suffix!=std::string::npos)event.replace(suffix,std::string::npos," / resistance cancelled");
        fleetSample(event.c_str());release();return false;
    };
    if(actor!=who || subject!=p || now>=deadline)
        return cancel("Custody / pair unavailable / actors or deadline changed");
    if(!exists(who) || !exists(p))
        return cancel("Custody / pair unavailable / actor lost");
    const auto officerAt=position(who),subjectAt=position(p);
    // Both roles playing: finish, confirm or detect an interrupted pair.
    auto playback=[&]()->bool{
        if(now>=finish){
            if(seen && breakout){
                // The escape, not an arrest: no cuff timer. monitor() hands over to flight.
                resistance.escaped=true;
                fleetSample("Custody / resistance breakout finished / both roles observed");
            }else if(seen){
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
                    if(breakout)resistance.escaped=true;
                    else cuffAfter=now;
                    release();return false;
                }
                // One role ended a little before the other (both confirmed within Tackle's 700 ms of the end).
                // Leave the survivor and the movement guard alone; checkAt stays due, so every tick looks again
                // until it ends too or the shared finish. Neither is extended.
                if(seen && officerPlaying!=subjectPlaying && finish-now<=350 && bothSeenAt+700>=finish){
                    if(!finalBlend){
                        finalBlend=true;
                        char held[112];
                        sprintf_s(held,"Custody / one role in the final blend / officer %d subject %d / %llu ms left",
                                  int(officerPlaying),int(subjectPlaying),finish-now);
                        fleetSample(held);
                    }
                    return true;
                }
                char line[112];
                sprintf_s(line,"Custody / pair interrupted or incomplete / officer %d subject %d",int(officerPlaying),int(subjectPlaying));
                fleetSample(line);
                release();return false;
            }
            if(!seen)fleetSample(breakout?"Custody / both resistance roles observed":"Custody / both standing arrest roles observed");
            samplePair();
            seen=true;bothSeenAt=now;checkAt=now+350;
        }
        return true;
    };
    // Test 15 16:57:15 and 17:03:02: the v4 breakout itself carried the pair past
    // 2.5 m and the reach guard cut it. Once both breakout roles have started,
    // its own motion, floor poses and distance are expected. Only death, a native
    // interaction or the clips ending stop it.
    if(breakout && first){
        if(IS_PED_DEAD_OR_DYING(p,FALSE) || IS_PED_DEAD_OR_DYING(who,FALSE))
            return cancel("Custody / breakout ended / actor dead or dying");
        if(detained(p) || detained(who) || grappled(p) || grappled(who))
            return cancel("Custody / breakout ended / native interaction");
        return playback();
    }
    if(!(distance(officerAt,subjectAt)<=2.5f))
        return cancel("Custody / pair unavailable / beyond arrest reach");
    const float gap=std::hypot(subjectAt.x-officerAt.x,subjectAt.y-officerAt.y);
    if(first)minHorizontal=(std::min)(minHorizontal,gap);
    if(detained(p) || detained(who) || arrestingSomeone(p) || grappled(p) || grappled(who))
        return cancel("Custody / pair unavailable / native interaction");
    // Test 29 15:29:44: both roles were playing before this guard. Log the
    // triggering participant and signal before releasing either clip. The
    // standing pair has no floor phase, so any collapse ends it.
    const char* subjectReason=Escort::downReason(p);
    if(const char* reason=subjectReason?subjectReason:Escort::downReason(who)){
        char sample[192];
        sprintf_s(sample,"Custody / pair unavailable / collapsed actor / %s / %s / %llu ms left / officer clip %d subject clip %d",
            subjectReason?"subject":"officer",reason,finish>now?finish-now:0ull,
            first?int(active(who,first)):-1,second?int(active(p,second)):-1);
        return cancel(sample);
    }
    if(!first){
        if(now>=waitUntil || now>=cuffAfter)
            return cancel("Custody / pair unavailable / playback window expired");
        // A slow stream, task 106 or the ambient settle can outlast the 1.2 s entry guard. Controls came
        // back mid-entry and were taken again at placement. Keep it while pending, never past the window.
        if(inputThrough && inputThrough<now+300)inputThrough=(std::min)(now+300,(std::min)(waitUntil,cuffAfter));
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
        if(!vh::invoke<bool>(ready,dict)){
            // Every interruption was excluded above. Renew the subject's finite hold before it lapses.
            if(holdThrough && now+300>=holdThrough && vh::runtime.exists(0x126CE6A66E641EC1ull)){
                vh::invoke<void>(0x126CE6A66E641EC1ull,p,1200);
                holdThrough=now+1200;
            }
            checkAt=now+120;return true;
        }
        // An active native arrest would take over either role. Start only
        // once task 12 has stopped, within the same playback window.
        if(activeTaskState(custodyTaskState(who,12))){checkAt=now+100;return true;}
        // Test 14 14:57:56: a dog walker still holding a taut leash vanished as
        // the pair was placed. Cause unconfirmed. Before any position write, stop
        // only a confirmed item interaction or ambient scenario, once, on an
        // ambient subject (the checks above exclude vehicle, carry, grip, downed),
        // then recheck after a short settle. A normal idle subject costs nothing.
        if(!placementCount && !ambientChecked){
            // The bool's meaning is unconfirmed; FALSE as the common call form.
            const bool holdsItem=vh::runtime.exists(itemInteraction) && vh::invoke<bool>(itemInteraction,p,FALSE);
            const bool inScenarioNow=vh::runtime.exists(Surrender::scenarioActive) &&
                vh::invoke<bool>(Surrender::scenarioActive,p,FALSE);
            // The active flag can clear before the scenario exit has finished.
            const bool exitingNow=vh::runtime.exists(Surrender::scenarioExiting) &&
                vh::invoke<bool>(Surrender::scenarioExiting,p,FALSE);
            const bool ambientBusy=holdsItem || inScenarioNow || exitingNow;
            const bool missionActor=IS_ENTITY_A_MISSION_ENTITY(p);
            char state[160];
            if(!ambientSettleUntil){
                sprintf_s(state,"Custody / pair subject ambient state / item %d scenario %d / mission %d exiting %d",
                          int(holdsItem),int(inScenarioNow),int(missionActor),int(exitingNow));
                fleetSample(state);
                if(!ambientBusy || missionActor){
                    ambientChecked=true; // Idle, or another owner's actor: leave its tasks alone.
                }else if(holdsItem && !vh::runtime.exists(clearSecondary)){
                    cuffAfter=now;
                    return cancel("Custody / ambient item interaction cannot be stopped / direct cuffs");
                }else{
                    if(holdsItem)vh::invoke<void>(clearSecondary,p);
                    if(inScenarioNow && !exitingNow && vh::runtime.exists(Surrender::exitScenario))vh::invoke<void>(Surrender::exitScenario,p);
                    ambientSettleUntil=now+600;checkAt=now+100;
                    fleetSample(holdsItem?"Custody / requested item interaction stop before placement":
                                          "Custody / waiting for ambient scenario exit before placement");
                    return true;
                }
            }else{
                if(ambientBusy && now<ambientSettleUntil){checkAt=now+100;return true;}
                sprintf_s(state,"Custody / pair subject ambient state after settle / item %d scenario %d exiting %d",
                          int(holdsItem),int(inScenarioNow),int(exitingNow));
                fleetSample(state);
                if(ambientBusy){
                    cuffAfter=now;
                    return cancel("Custody / ambient interaction still active / direct cuffs");
                }
                ambientChecked=true;
            }
        }
        const auto local=GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(who,subjectAt);
        const auto side=GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(p,officerAt);
        if(!(std::abs(local.z)<.40f && std::abs(side.z)<.40f))
            return cancel("Custody / pair unavailable / height difference");
        // Both frames, not a distance. The old 1.85 m and 1.77 m marks came
        // from the root travel of other, unanchored clips.
        const auto marks=startMarks();
        const bool authored=std::abs(local.x-marks.x)<=layoutTolerance && std::abs(local.y-marks.y)<=layoutTolerance &&
                            std::abs(side.x-marks.reverseX)<=layoutTolerance && std::abs(side.y-marks.reverseY)<=layoutTolerance;
        constexpr auto playbackMs=static_cast<ULONGLONG>(pairMs)+500;
        if(!authored){
            // Test 15 16:56:33 (v2): both read-backs missed by ~4 cm along one
            // axis, twice, the second after a 0.03 m correction. A pure offset,
            // not a turn, consistent with residual motion after the hands-up
            // exit. Wait once briefly before spending the single correction.
            const float miss=(std::max)((std::max)(std::abs(local.x-marks.x),std::abs(local.y-marks.y)),
                                        (std::max)(std::abs(side.x-marks.reverseX),std::abs(side.y-marks.reverseY)));
            if(placementCount){
                char line[200];
                sprintf_s(line,"Custody / authored layout not held / officer frame %.2f %.2f subject frame %.2f %.2f / expected %.2f %.2f / %.2f %.2f / miss %.3f / attempt %u",
                          local.x,local.y,side.x,side.y,marks.x,marks.y,marks.reverseX,marks.reverseY,miss,placementCount);
                fleetSample(line);
                if(!layoutSettled && miss<=.06f && deadline-now>playbackMs+400){
                    layoutSettled=true;checkAt=now+250;
                    fleetSample("Custody / authored layout near miss / settling once");
                    return true;
                }
            }
            // One correction after a residual turn. Never chase a moving layout.
            if(placementCount>=2 || deadline-now<=playbackMs+100){
                cuffAfter=now;
                return cancel("Custody / authored pair layout unavailable / direct cuffs");
            }
            if(alignEntry(officerAt,subjectAt,now))return true;
            cuffAfter=now;
            return cancel("Custody / no clear pair marks / direct cuffs");
        }
        if(vh::runtime.exists(0x5ACC207E04945AEFull) && (GET_ENTITY_SPEED(who)>.25f || GET_ENTITY_SPEED(p)>.25f)){
            checkAt=now+60;return true;
        }
        if(deadline-now<=playbackMs)
            return cancel("Custody / pair unavailable / insufficient time for both roles");
        // Both staging and playback use the same role order.
        const Breakout* escape=breakoutFor(breakout);
        const int length=escape?escape->ms:pairMs;
        first=escape?escape->att:officerClip;second=escape?escape->vic:subjectClip;
        minHorizontal=gap;
        entryAxis={(subjectAt.x-officerAt.x)/gap,(subjectAt.y-officerAt.y)/gap,0,0};
        // Both roles on the same tick, each for the full authored length.
        start(who,first,length);start(p,second,length);
        finish=now+length;inputThrough=finish;checkAt=now+500;
        constexpr uint64_t male=0x8B7745B99260A055ull;
        const char* body=vh::runtime.exists(male)?(vh::invoke<bool>(male,p)?"male":"female"):"unknown";
        char line[220];
        if(escape)
            sprintf_s(line,"Custody / resistance breakout v%u requested / officer ATT %08X subject VIC %08X / %d ms / %s / officer frame %.2f %.2f subject frame %.2f %.2f / placements %u",
                breakout,first,second,length,body,local.x,local.y,side.x,side.y,placementCount);
        else
            sprintf_s(line,"Custody / authored standing pair requested / officer %08X subject %08X / %d ms / %s / officer frame %.2f %.2f subject frame %.2f %.2f / placements %u",
                first,second,pairMs,body,local.x,local.y,side.x,side.y,placementCount);
        fleetSample(line);
        return true;
    }
    return playback();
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
            custodyClips.waitUntil=cuffAfter;
            custodyClips.checkAt=now+1300;
        }
        else fleetSample("Custody / pair unavailable / dictionary or player busy");
    }else fleetSample("Custody / pair unavailable / outside 2.5 m");
}
