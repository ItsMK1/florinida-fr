// Cosmetic handheld props while the radio menu is open on foot. The radio
// thread only publishes the wanted item; every native runs on the script tick.
// Asset-list-names.csv: prop_am_walkie_talkie_01a 811a343152ca7caf (e217e10c).
// Reviewer.tsv: walkietalkie rh from_hip intro 1.867 s, base and outro
// 2.133 s (anim.rpf@276d4010).
// MDT: 0.7.0 Test #2 (tablet_02a) and Test #3 (tablet_01a) both looked wrong held at a
// zero offset. The stock scenario owns its own prop and grip instead: Scenario-definitions.csv
// stand.zmt #56 Stand Tablet (Male) 671519d0, started as in 3c80c1e9:003cac/003cd5 and
// a65f57a9:0250e8 with TASK_START_SCENARIO_IN_PLACE_HASH and checked with
// IS_PED_USING_SCENARIO_HASH (both corroborated in Native-reference.csv).
std::atomic<unsigned> handheldWanted{0};
// 0.8.2: a printed ticket is out (ticket.inc). Standing, the stock Write Notebook scenario (stand.zmt #78, 34609dac)
// brings its own pad and pose. It cannot walk, so walking plays that scenario's own clip with a pad in the left hand.
unsigned padWanted=0; // GearVisual::Pad or PadWalk
bool testerWanted=false; // a breath test is running, or its reading is still up
bool padWalkOff=false; // the walking clip held the officer in place: hands free while walking for the rest of this ticket
struct GearVisual {
    enum Item : unsigned { None=0, Radio=1, Tablet=2, Pad=3, PadWalk=4, Tester=5 };
    static bool staged(unsigned i){return i==Tablet || i==Pad;} // posed by a stock scenario
    static unsigned wantedItem(){const unsigned hand=handheldWanted.load();return hand?hand:testerWanted?unsigned(Tester):padWanted;}
    enum class Step { Idle, Loading, Intro, Loop, Outro };
    static constexpr uint64_t walkieModel=0x811a343152ca7cafull;
    static constexpr float walkieTurn=180.f;
    static constexpr uint64_t testerModel=0x1d6a46e6dad581d1ull; // prop_am_breathalyser_01a, its display on the -y side
    static constexpr uint64_t startScenario=0xEDD6EAB0ADB4ABC9ull,usingScenarioHash=0xA837DD93CB2953EEull,
        anyScenario=0x7F07AEBCA854B5CFull; // IS_PED_USING_ANY_SCENARIO, already used by custody
    static constexpr unsigned tabletScenario=0x671519d0u,padScenario=0x34609dacu;
    static unsigned scenarioOf(unsigned i){return i==Pad?padScenario:tabletScenario;}
    // Police notepad 01a, notebook 01a/02b/03a, notepad 01a, ped notepad and its paper (Asset-list-names.csv).
    static constexpr uint64_t padModels[]{0x5b104c577539cac5ull,0x823c48442a7513dcull,0xf4479af978399d65ull,0x977a9dba88fe8874ull,0x3d31aa2fe8919ca0ull,0xf4a287c2b19a9f0cull,0xf5b0a76ccb505066ull};
    static constexpr ULONGLONG scenarioStartMs=1500,scenarioEndMs=1500;
    // 0.7.0 Test #4: the scenario's own tablet stayed in hand after close (DROP prompt), and
    // tablets littered after reopening. Its carried object is recorded once it appears and
    // released and removed on close. Models: Asset-list-names.csv (prop_am_tablet_01a, _02a,
    // tablet_screen_01a). DETACH_CARRIABLE_ENTITY (entity,FALSE,FALSE) as in a65f57a9:00c744.
    static constexpr uint64_t tablet01a=0x159136a21a7045fcull,tablet02a=0x9ddfed0f1218e5feull,tabletScreen=0xe4edbf3d6edf1ec4ull;
    static constexpr uint64_t detachCarriable=0x7E308D8712FF28D0ull;
    static constexpr int leftoverReads=3;
    Entity heldBefore{},tabletProp{};
    bool heldLogged=false;
    static bool tabletObject(Entity e){
        if(!e.valid() || !exists(e) || !vh::runtime.exists(CuffProp::objectType) || !vh::runtime.exists(CuffProp::model) ||
           !vh::invoke<bool>(CuffProp::objectType,e))return false;
        const auto key=vh::invoke<uint64_t>(CuffProp::model,e);
        return key==tablet01a || key==tablet02a || key==tabletScreen || std::find(std::begin(padModels),std::end(padModels),key)!=std::end(padModels);
    }
    // Record only a new carried tablet, and only while our scenario is verifiably running: a
    // tablet picked up while it never started, or after another scenario replaced it, is not ours.
    // Anything else is logged and left alone.
    void watchHeld(){
        if(tabletProp.valid() || !exists(owner))return;
        const Entity held=Escort::heldBy(owner);
        if(!held.valid() || held==heldBefore)return;
        if(tabletObject(held)){
            if(usingTablet()){tabletProp=held;note("tablet prop recorded",item);}
            return;
        }
        if(heldLogged)return;
        heldLogged=true;
        char line[96];
        sprintf_s(line,"held object %016llx is not a tablet / left alone",
            static_cast<unsigned long long>(exists(held) && vh::runtime.exists(CuffProp::model)?vh::invoke<uint64_t>(CuffProp::model,held):0ull));
        note(line,item);
    }
    // SET_ENTITY_AS_MISSION_ENTITY (corroborated; stock DELETE_ENTITY sites pair it 28 times).
    static constexpr uint64_t claimEntity=0xF7D1A79123E63D77ull;
    // Test 6 (22:30:04): released, then "still present / gave up" in the same second, and the tablet was
    // thrown. So: hidden and non-colliding first, claimed so the delete applies to the scenario's object,
    // and only then released and deleted (stock order: SET_ENTITY_VISIBLE, DETACH_CARRIABLE_ENTITY,
    // DELETE_OBJECT). If the release still drops it, it falls invisibly. Only the recorded tablet.
    static bool removeTablet(Ped who,Entity prop){
        if(!tabletObject(prop))return false;
        vh::invoke<void>(CuffProp::show,prop,FALSE);
        vh::invoke<void>(CuffProp::collision,prop,FALSE,FALSE,FALSE);
        if(vh::runtime.exists(claimEntity))vh::invoke<void>(claimEntity,prop,TRUE,TRUE);
        if(exists(who) && Escort::heldBy(who)==prop && vh::runtime.exists(detachCarriable))
            vh::invoke<void>(detachCarriable,prop,FALSE,FALSE);
        Entity target=prop;
        vh::invoke<void>(CuffProp::erase,&target);
        return true;
    }
    // Bounded readback after close: survives the reset in cleanup().
    Ped leftoverOwner{};
    Entity leftover{};
    int leftoverLeft=0;
    ULONGLONG leftoverAt=0;
    static constexpr ULONGLONG leftoverRetryMs=400; // Test 6 gave up within one second; space the retries
    void checkLeftover(ULONGLONG now){
        if(!leftover.valid())return;
        if(!exists(leftover)){note("tablet prop removed",Tablet);leftover={};leftoverLeft=0;leftoverAt=0;return;}
        if(!tabletObject(leftover)){note("tablet prop changed / left alone",Tablet);leftover={};leftoverLeft=0;leftoverAt=0;return;}
        if(!leftoverAt)leftoverAt=now+leftoverRetryMs;
        if(now<leftoverAt)return;
        leftoverAt=now+leftoverRetryMs;
        if(--leftoverLeft>0){removeTablet(leftoverOwner,leftover);return;}
        note(Escort::heldBy(leftoverOwner)==leftover?"tablet prop still held / hidden / gave up":"tablet prop still present / hidden / gave up",Tablet);
        leftover={};leftoverAt=0;
    }
    // After our own verified scenario ends (closed by us, or walked out of) with no tablet recorded,
    // its tablet reaches the hand later. Test 5 (21:07:00, 21:07:43): right after our clear the
    // scenario was still exiting (any-scenario true), the old 3-update watch quit as "player busy",
    // and the tablet stayed carried (DROP prompt). Now: time-bounded, waits through the exit, then
    // removes only the first new carried object, only if it is a tablet model. Survives cleanup().
    static constexpr ULONGLONG lateWindowMs=5000;
    Ped lateOwner{};
    Entity lateBefore{};
    ULONGLONG lateSince=0,lateUntil=0;
    bool lateWaitLogged=false;
    void armLate(ULONGLONG now){
        const Entity held=Escort::heldBy(owner);
        // A tablet that is new since the open, first seen at our scenario's end, is ours: release it now.
        // Callers arm only for our own confirmed scenario with no other scenario running.
        if(held.valid() && held!=heldBefore && tabletObject(held)){
            if(removeTablet(owner,held)){leftover=held;leftoverOwner=owner;leftoverLeft=leftoverReads;note("tablet prop released at scenario end",Tablet);}
            return;
        }
        // Anything else carried now (a non-tablet, or a tablet held before the open) is never ours.
        lateOwner=owner;lateBefore=held.valid()?held:heldBefore;lateSince=now;lateUntil=now+lateWindowMs;lateWaitLogged=false;
    }
    void checkLate(ULONGLONG now){
        if(!lateUntil)return;
        char line[96];
        const unsigned waited=unsigned(now-lateSince);
        if(!exists(lateOwner) || IS_PED_DEAD_OR_DYING(lateOwner,FALSE)){lateUntil=0;note("late watch ended / player unavailable",Tablet);return;}
        if(vh::invoke<bool>(anyScenario,lateOwner,FALSE)){
            if(!lateWaitLogged){lateWaitLogged=true;note("late watch / scenario still exiting",Tablet);}
            if(now>=lateUntil){lateUntil=0;sprintf_s(line,"late watch ended / scenario still active after %u ms",waited);note(line,Tablet);}
            return;
        }
        const Entity held=Escort::heldBy(lateOwner);
        if(!held.valid() || held==lateBefore){
            if(now>=lateUntil){lateUntil=0;sprintf_s(line,"no late tablet after %u ms",waited);note(line,Tablet);}
            return;
        }
        lateUntil=0;
        if(!tabletObject(held)){note("late held object is not a tablet / left alone",Tablet);return;}
        if(removeTablet(lateOwner,held)){
            leftover=held;leftoverOwner=lateOwner;leftoverLeft=leftoverReads;
            sprintf_s(line,"late tablet prop released after %u ms",waited);note(line,Tablet);
        }
    }
    bool tabletConfirmed=false; // our scenario was seen running this open
    ULONGLONG tickNow=0;        // the current update's time, for cleanup() callers without one
    // Stock police radio (e37e6c8f 005c67/005cbc/005d11, rifle variant 005ad5/005b2a/005b7f, via
    // b6cb0ceb:173f5b: script +0x30 = our flags, +0x38 = secondary): intro and outro primary 0, the hold
    // primary 1, secondary 0 and ik 0 on all. Test 2-6 put 0x10|0x20 into +0x30, which no stock radio call
    // does. Test 7 (00:33:17, 00:34:06, 00:34:13): with that layout the intro and the hold both brought the
    // player from 1.0-1.4 m/s to 0 within a second, so this scripted clip is a full-body movement lock.
    // No script plays the walkie dictionary (3c635ab7) or its lh twin; the game drives it (like phone, eat and
    // drink) from its item interaction task. This build has only queries for that task (IS_PED_RUNNING_TASK_
    // ITEM_INTERACTION, GET_ITEM_INTERACTION_*), no verified walkie task starter, and no named play-anim task
    // (Kerosene npc.cpp). Ped-agnostic: bones are looked up on whatever ped is the player (PH_R_Hand, else
    // SKEL_R_Hand); the radio is cleaned up if the player ped handle changes.
    // Test 8: the story radio (da8b7054 function 0x105dd, radios_jason_lucia 8d2acb74 / e78f5494) plays through
    // the same native (0x44c15b0) with a different layout, and its stop path (function 0x10721) clears the
    // actor's SECONDARY task (0x44bd4d0), suggesting (unproven) it runs as a secondary task. VM offsets (+8 here):
    // +0x0c/+0x10 1.0f, +0x14 52768ef6, +0x18 1.0f (overwrites the 0.125 default), +0x1c 0.125f, +0x20 -1,
    // +0x2c 0, +0x30 0, +0x38 1, +0x40 0, +0x48 -1.0f, +0x7c 2, +0x81/+0x82 0. Used for intro/base/outro;
    // only the base keeps primary 1 (its loop, as the police radio hold). Not proof that walking keeps it,
    // so a bounded watchdog checks real speed. We stop only our own clip, never the secondary task.
    static constexpr unsigned radioField1c=0x52768ef6u; // VM +0x14; probably a filter, unproven
    static constexpr float radioFadeIn=1.f;
    static constexpr uint64_t radioSecondary=1;
    static constexpr unsigned radioField84=2;         // VM +0x7c
    static_assert(offsetof(CustodyClips::Params,field14)==0x14 && offsetof(CustodyClips::Params,rate)==0x18 &&
        offsetof(CustodyClips::Params,field1c)==0x1c && offsetof(CustodyClips::Params,fadeIn)==0x20 &&
        offsetof(CustodyClips::Params,padding)==0x2c && offsetof(CustodyClips::Params,secondary)==0x40 &&
        offsetof(CustodyClips::Params,ik)==0x48 && offsetof(CustodyClips::Params,unused)+3*sizeof(unsigned)==0x84,
        "story radio layout: VM offset + 8");
    static constexpr uint64_t controlNormal=moveControlNormal;
    static constexpr unsigned moveLR=moveControlLR,moveUD=moveControlUD;
    // Watchdog: movement held but slower than walkSpeed (scaled by the stick) for stallMs (also when starting from rest) = the
    // clip is holding the player. Then our clip stops and the walkie is hidden for the rest of this open.
    static constexpr ULONGLONG stallMs=500;
    static constexpr float walkSpeed=.5f; // m/s
    bool lowered=false,walking=false;
    ULONGLONG slowSince=0,walkSince=0;
    float walkMin=0.f;
    static bool moveIntent(){return playerMoveIntent();}
    // moveIntent needs .25 on one axis, so a gentle or diagonal stick can walk the player without it. For choosing
    // the hold over the intro (which walking cancels), real motion counts too, as in LockerVisual::readyMoving.
    bool walkingNow() const {return moveIntent() || GET_ENTITY_SPEED(owner)>LockerVisual::readyMoveSpeed;}
    // A gently held stick walks slower than walkSpeed on its own: the pace expected scales with it. Keys are full input.
    static float expectedPace(){
        for(int key:{'W','A','S','D'})if(GetAsyncKeyState(key)&0x8000)return walkSpeed;
        if(!vh::runtime.exists(controlNormal))return walkSpeed;
        const float across=vh::invoke<float>(controlNormal,0,moveLR),along=vh::invoke<float>(controlNormal,0,moveUD);
        return walkSpeed*(std::min)(1.f,std::hypot(across,along));
    }
    void showProp(bool on){if(ownsProp())vh::invoke<void>(CuffProp::show,prop,on?TRUE:FALSE);}
    // Stop only our own clip; the walkie stays attached but hidden. No restart this open.
    void release(const char* why){
        // Stop even if playback isn't confirmed yet: a just-submitted clip would start and lock walking.
        if(clip && exists(owner) && !IS_ENTITY_DEAD(owner))vh::invoke<void>(CustodyClips::stop,owner,dict,clip,.125f);
        clip=0;lowered=true;
        if(item==PadWalk)padWalkOff=true;
        showProp(false);
        note(why,item);
    }
    // One line when a walk starts with our clip playing, one when it ends; a stall releases. True if released.
    bool watchWalk(ULONGLONG now){
        if(!moveIntent()){
            if(walking){
                char line[96];
                sprintf_s(line,"walk ended / %llu ms / min %.1f m/s / clip %s",static_cast<unsigned long long>(now-walkSince),
                    walkMin,clipPlaying()?"playing":"not playing");
                note(line,item);
            }
            walking=false;slowSince=0;return false;
        }
        const float speed=GET_ENTITY_SPEED(owner);
        if(speed>=expectedPace()){
            slowSince=0;
            if(!walking && clipPlaying()){
                walking=true;walkSince=now;walkMin=speed;
                char line[64];sprintf_s(line,"walking / clip playing / %.1f m/s",speed);note(line,item);
            }else if(walking)walkMin=(std::min)(walkMin,speed);
            return false;
        }
        if(!slowSince){slowSince=now;return false;}
        if(now-slowSince<stallMs)return false;
        char line[80];sprintf_s(line,"stalled %.1f m/s for %llu ms / clip stopped, walkie hidden",speed,
            static_cast<unsigned long long>(now-slowSince));
        walking=false;
        release(line);
        return true;
    }
    static constexpr int introMs=1867,outroMs=2133;
    static constexpr ULONGLONG streamMs=1500,checkMs=300;
    static constexpr uint64_t boneIndex=0x3893EDB145357016ull,bonePosition=0xCB97E35A7D305AF1ull,
        attach=0x54F86920946442C7ull,attachedTo=0x6B68FAC1EAB5C3ADull,detach=0x4071352C9B321629ull;
    Ped owner{};
    Object prop{};
    unsigned item=None,dict=0,clip=0,suppressedFor=None,blockedFor=None;
    Ped suppressedOwner{}; // the ped an abandoned radio stays down for; empty = any ped
    Step step=Step::Idle;
    ULONGLONG deadline=0,checkAt=0;

    static unsigned dictFor(unsigned i,Ped me){
        // The game's own roadside breath test, officer's part: the arm goes out to the driver at 4.6 s, the display is read at 11.7 s.
        if(i==Tester)return style("scripted@non_interactive_events@vehicle@police_pulled_over@sobriety_test@breathalyzer_sober_g");
        if(i!=PadWalk)return style("ambient@iteminteraction@clothing@rh@from_hip@walkietalkie");
        return vh::invoke<bool>(0x8B7745B99260A055ull,me)?0xbdfe9e43u:0xd89ad6bfu; // stand@write@notebook, male and female
    }
    static uint64_t modelFor(unsigned i){return i==PadWalk?padModels[4]:i==Tester?testerModel:walkieModel;}
    bool usingTablet() const {
        return exists(owner) && !IS_PED_DEAD_OR_DYING(owner,FALSE) && vh::invoke<bool>(usingScenarioHash,owner,scenarioOf(item));
    }
    // Ends only our own scenario, and only while it is verifiably the one running.
    bool endTablet(){
        if(staged(item) && usingTablet()){CLEAR_PED_TASKS(owner,TRUE,FALSE);note("scenario ended",item);return true;}
        return false;
    }
    void beginTablet(Ped me,unsigned wanted,ULONGLONG now){
        for(auto id:{startScenario,usingScenarioHash,anyScenario})
            if(!vh::runtime.exists(id)){suppressedFor=wanted;note("scenario natives unavailable",wanted);return;}
        // Someone else's scenario (a bench, a lean) is never replaced or ended.
        if(vh::invoke<bool>(anyScenario,me,FALSE)){
            // Our previous scenario is still exiting: wait (no suppression), so its tablet can't leak into this open.
            if(lateUntil && lateOwner==me){
                if(!lateWaitLogged){lateWaitLogged=true;note("reopen waits / previous scenario exiting",Tablet);}
                return;
            }
            if(wanted==Pad)return; // a step away and back: our last one may still be ending, so try again
            suppressedFor=wanted;note("blocked / scenario already running",wanted);return;
        }
        if(lateUntil)note("late watch ended / reopened",Tablet);
        const Entity before=Escort::heldBy(me); // anything already in hand is never ours
        vh::invoke<void>(startScenario,me,scenarioOf(wanted),0,FALSE,0u,-1.f,FALSE);
        owner=me;item=wanted;step=Step::Loading;deadline=now+scenarioStartMs;heldBefore=before;lateUntil=0;tabletConfirmed=false;
        note(wanted==Pad?"scenario 34609dac requested":"scenario 671519d0 requested",wanted);
    }
    void advanceTablet(unsigned wanted,ULONGLONG now){
        watchHeld();
        switch(step){
        case Step::Loading:
            if(wanted!=item){
                // Closed before it started: watch briefly and end it if it appears late.
                step=Step::Outro;deadline=now+scenarioEndMs;note("closed before scenario start",item);return;
            }
            if(usingTablet()){step=Step::Loop;checkAt=now+checkMs;tabletConfirmed=true;note("scenario confirmed",item);return;}
            if(now>=deadline)abandon("scenario timeout / unsupported",wanted);
            return;
        case Step::Loop:
            if(wanted!=item){cleanup(wanted?"switched":"closed");return;}
            // The stock scenario is stationary and no verified walking variant exists: movement input ends
            // our own verified scenario at once, so walking from a standstill is never trapped. Its tablet is
            // then released by the late watch; not restarted while the MDT stays open.
            if(moveIntent() && usingTablet()){abandon("moving / scenario ended",wanted);return;}
            if(now<checkAt)return;
            checkAt=now+500;
            // Walking off or another task ended it: never restart it while open.
            if(!usingTablet())abandon("scenario interrupted",wanted);
            return;
        case Step::Outro:
            if(usingTablet()){cleanup("closed");return;}
            if(now>=deadline)cleanup("closed");
            return;
        default:
            return;
        }
    }
    static void note(const char* what,unsigned wanted){
        char line[120];
        sprintf_s(line,"Gear / %s / %s",wanted==Tablet?"tablet":wanted==Pad?"ticket pad":wanted==PadWalk?"ticket pad walking":wanted==Tester?"breath tester":"radio",what);
        fleetSample(line);
    }
    static bool available(){
        if(!vh::runtime.spawnObject)return false;
        using C=CustodyClips;
        for(auto id:{C::valid,C::load,C::ready,C::play,C::playing,C::stop,C::drop,
                CuffProp::objectCheck,CuffProp::objectType,CuffProp::model,CuffProp::erase,CuffProp::show,
                CuffProp::collision,boneIndex,bonePosition,attach,attachedTo,detach})
            if(!vh::runtime.exists(id))return false;
        return true;
    }
    bool ownsProp() const {
        return item && exists(prop) && vh::invoke<bool>(CuffProp::objectType,prop) &&
            vh::invoke<uint64_t>(CuffProp::model,prop)==modelFor(item);
    }
    // A carried tablet is the MDT scenario's own prop, not custody (Test #4 logged
    // "blocked / custody action" from it). Anything else carried still blocks.
    static bool heldNonTablet(Ped me){
        const Entity held=Escort::heldBy(me);
        return held.valid() && !tabletObject(held);
    }
    // Never take over a real task: driving, combat, custody work or the Armory draw.
    static const char* blocked(Ped me,bool duty){
        if(!duty)return "off duty";
        if(!exists(me) || IS_PED_DEAD_OR_DYING(me,FALSE))return "player unavailable";
        if(!IS_PED_ON_FOOT(me) || GET_VEHICLE_PED_IS_USING(me,FALSE).valid())return "not on foot";
        if(Escort::falling(me))return "falling";
        if(IS_PED_ARMED(me,4))return "weapon in hand";
        if(playerClaimed(me) || heldNonTablet(me))return "custody action";
        return lockerVisual.drawing(me)?"draw playing":nullptr;
    }
    static bool eligible(Ped me,bool duty){return !blocked(me,duty);}
    void play(unsigned name,int ms,bool loop){
        CustodyClips::Params params;
        params.dict=dict;params.clip=name;params.duration=loop?-1:ms;
        params.flags=loop?1u:0u; // story radio: primary 0; the base keeps its loop
        params.secondary=radioSecondary;params.ik=0;
        params.field1c=radioField1c;params.fadeIn=radioFadeIn;params.unused[3]=radioField84;
        vh::invoke<void>(CustodyClips::play,owner,&params);
        clip=name;
        char line[80];sprintf_s(line,"clip %08x / primary %llu / secondary %llu",name,
            static_cast<unsigned long long>(params.flags),static_cast<unsigned long long>(params.secondary));
        note(line,item);
    }
    bool clipPlaying() const {
        return clip && exists(owner) && !IS_ENTITY_DEAD(owner) &&
            vh::invoke<bool>(CustodyClips::playing,owner,dict,clip,1);
    }
    void cleanup(const char* why){
        if(!item)return;
        if(staged(item))watchHeld(); // before ending: a late start may have just handed it over
        const bool ended=endTablet(); // our verified scenario only; nothing else is cleared
        if(staged(item)){
            if(tabletProp.valid()){
                if(removeTablet(owner,tabletProp)){leftover=tabletProp;leftoverOwner=owner;leftoverLeft=leftoverReads;note("tablet prop released",Tablet);}
                else note("tablet prop changed / left alone",Tablet);
            }else if(exists(owner) && !IS_PED_DEAD_OR_DYING(owner,FALSE) &&
                     (ended || (tabletConfirmed && !vh::invoke<bool>(anyScenario,owner,FALSE))))
                armLate(tickNow); // not when another scenario replaced ours: its tablet isn't ours
        }
        // As in release(): a clip submitted but not yet confirmed would still start, and the hold loops forever.
        if(clip && exists(owner) && !IS_ENTITY_DEAD(owner))vh::invoke<void>(CustodyClips::stop,owner,dict,clip,.125f);
        if(dict)vh::invoke<void>(CustodyClips::drop,dict);
        if(ownsProp()){
            if(exists(owner) && vh::invoke<bool>(attachedTo,prop,owner))vh::invoke<void>(detach,prop,TRUE,FALSE);
            vh::invoke<void>(CuffProp::erase,&prop);
        }
        note(why,item);
        const auto keep=suppressedFor;const Ped keepSuppressed=suppressedOwner;
        const Ped keepOwner=leftoverOwner;const Entity keepLeftover=leftover;const int keepLeft=leftoverLeft;
        const Ped keepLateOwner=lateOwner;const Entity keepLateBefore=lateBefore;
        const ULONGLONG keepLateSince=lateSince,keepLateUntil=lateUntil,keepNow=tickNow;const bool keepWait=lateWaitLogged;
        *this={};
        suppressedFor=keep;suppressedOwner=keepSuppressed;leftoverOwner=keepOwner;leftover=keepLeftover;leftoverLeft=keepLeft;
        lateOwner=keepLateOwner;lateBefore=keepLateBefore;lateSince=keepLateSince;lateUntil=keepLateUntil;
        lateWaitLogged=keepWait;tickNow=keepNow;
    }
    // Stop and stay down until the menu closes or changes item. No retries. The radio stays down only for the
    // ped it was lost on: the locker swaps the player ped with the menu still open.
    void abandon(const char* why,unsigned wanted){
        const Ped lostOn=owner;
        cleanup(why);
        suppressedFor=wanted;suppressedOwner=wanted==Radio?lostOn:Ped{};
    }
    void begin(Ped me,unsigned wanted,ULONGLONG now){
        if(staged(wanted)){beginTablet(me,wanted,now);return;}
        if(!available()){suppressedFor=wanted;note("natives unavailable",wanted);return;}
        if(wanted==PadWalk && vh::runtime.exists(anyScenario) && vh::invoke<bool>(anyScenario,me,FALSE))return; // the standing pose is still ending
        const unsigned key=dictFor(wanted,me);
        if(!vh::invoke<bool>(CustodyClips::valid,key)){suppressedFor=wanted;note("dictionary unavailable",wanted);return;}
        if(!vh::invoke<bool>(CuffProp::objectCheck,modelFor(wanted))){suppressedFor=wanted;note("model unrecognized",wanted);return;}
        vh::invoke<void>(CustodyClips::load,key);
        owner=me;item=wanted;dict=key;step=Step::Loading;deadline=now+streamMs;
    }
    // False with item still set: no confirmed prop. False with item cleared: ended here, already cleaned up.
    bool equip(unsigned wanted,ULONGLONG now){
        // Prop-handle bones hold props at a zero offset. Fall back to the hand.
        const bool pad=wanted==PadWalk; // the pen hand is the right one
        int bone=GET_ENTITY_BONE_INDEX_BY_NAME(owner,static_cast<int>(style(pad?"PH_L_Hand":"PH_R_Hand")));
        const bool handle=bone>0 && bone<1024;
        if(!handle)bone=GET_ENTITY_BONE_INDEX_BY_NAME(owner,static_cast<int>(style(pad?"SKEL_L_Hand":"SKEL_R_Hand")));
        if(bone<=0 || bone>=1024)return false;
        const auto at=GET_WORLD_POSITION_OF_ENTITY_BONE(owner,bone);
        if(!(distance(at,position(owner))<2.3f))return false;
        if(!vh::runtime.spawnObject(modelFor(item),at,&prop) || !ownsProp())return false;
        // The spawn can yield frames (as LockerVisual::makeCopy): never attach or play on what changed meanwhile.
        if(PLAYER_PED_ID()!=owner){cleanup("player changed during spawn");return false;}
        if(!eligible(owner,true)){abandon("interrupted during spawn",wanted);return false;}
        if(wantedItem()!=wanted){cleanup("closed during spawn");return false;}
        vh::invoke<void>(CuffProp::collision,prop,FALSE,FALSE,FALSE);
        vh::invoke<void>(CuffProp::show,prop,TRUE);
        // Test 6 photo: the speaker faced outward. Turned 180 degrees about the prop's long (Z) axis;
        // assumes the model's antenna runs along Z, unverified for this model.
        ATTACH_ENTITY_TO_ENTITY(prop,owner,bone,{0,0,0,0},{0,0,pad || wanted==Tester?0.f:walkieTurn,0},FALSE,FALSE,FALSE,FALSE,2);
        note(handle?"attached / prop handle bone":"attached / hand bone fallback",item);
        checkAt=now+checkMs;
        return true;
    }
    void advance(unsigned wanted,ULONGLONG now){
        if(staged(item)){advanceTablet(wanted,now);return;}
        switch(step){
        case Step::Loading:
            if(wanted!=item){cleanup("closed before streaming");return;}
            if(now>=deadline){abandon("stream timeout",wanted);return;}
            if(!vh::invoke<bool>(CustodyClips::ready,dict))return;
            if(!equip(wanted,now)){if(item)abandon("prop unconfirmed",wanted);return;}
            // Opened while moving: straight to the held loop (no intro); the watchdog checks the pace.
            if(item==Radio && walkingNow()){play(style("base"),-1,true);step=Step::Loop;note("moving / hold started",item);}
            else if(item==Radio){play(style("intro"),introMs,false);step=Step::Intro;deadline=now+introMs;}
            else{play(style(item==Tester?"action_ped_00":"base"),-1,true);step=Step::Loop;}
            return;
        case Step::Intro:
        case Step::Loop:
            if(wanted!=item){
                // The outro only from a standstill: closing mid-walk or while lowered just ends it.
                if(item==Radio && !wanted && !lowered && !moveIntent()){
                    play(style("outro"),outroMs,false);step=Step::Outro;deadline=now+outroMs;checkAt=now+checkMs;
                }else cleanup(wanted?"switched":"closed");
                return;
            }
            // Walking and standing keep the clip; only a real stall releases it (then hidden for this open).
            // Test 1: the game cancelled intro during the first walking stride.
            // Use the already-walking path before polling that one-shot clip again. Test 2: on intent alone, as
            // the first stride is still under walkSpeed when the poll falls due; watchWalk still catches a stall.
            if(item==Radio && step==Step::Intro && !lowered && walkingNow()){
                play(style("base"),-1,true);step=Step::Loop;checkAt=now+checkMs;
                note("walking / intro to raised hold",item);
            }
            if(!lowered && watchWalk(now))return;
            if(step==Step::Intro && !lowered && now>=deadline){play(style("base"),-1,true);step=Step::Loop;checkAt=now+checkMs;return;}
            break;
        case Step::Outro:
            // Reopened before the put-away finished: raise the same walkie again. Letting the outro run on could end
            // in "clip interrupted", which then kept the radio down for the whole new open.
            if(wanted==item){
                play(style("base"),-1,true);step=Step::Loop;checkAt=now+checkMs;
                note("reopened / raised hold",item);return;
            }
            if(now>=deadline){cleanup("closed");return;}
            if(moveIntent()){cleanup("closed / moving");return;}
            break;
        case Step::Idle:
        default:
            return;
        }
        if(now<checkAt)return;
        checkAt=now+500;
        // Another task replaced the clip. Don't fight it; the log says whether the player was moving.
        if(!lowered && !clipPlaying()){abandon(moveIntent()?"clip interrupted / while moving":"clip interrupted",wanted);return;}
        if(!ownsProp() || !vh::invoke<bool>(attachedTo,prop,owner))abandon("prop lost",wanted);
    }
    void update(Ped me,bool duty,ULONGLONG now){
        const unsigned wanted=wantedItem();
        tickNow=now;
        checkLeftover(now);
        checkLate(now);
        if(wanted!=suppressedFor || (suppressedOwner.valid() && me.valid() && suppressedOwner!=me)){
            suppressedFor=None;suppressedOwner={};
        }
        if(item && owner!=me){cleanup("player changed");}
        if(item && !eligible(me,duty)){abandon("interrupted",wanted);return;}
        if(item){
            advance(wanted,now);
            // A spawn in there can yield: with another player or page by now, start over from fresh values next tick.
            if(item || wantedItem()!=wanted || PLAYER_PED_ID()!=me)return;
        }
        if(!wanted || wanted>Tester){blockedFor=None;return;}
        if(suppressedFor)return;
        if(const char* why=blocked(me,duty)){
            // Once per open/item, so a blocked open is visible in the log without per-tick spam.
            if(blockedFor!=wanted){char line[64];sprintf_s(line,"blocked / %s",why);note(line,wanted);blockedFor=wanted;}
            return;
        }
        blockedFor=None;
        begin(me,wanted,now);
    }
} gearVisual;
// patrol::setHandheld is defined at public patrol scope in patrol.cpp.
