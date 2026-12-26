// Cosmetic work only. The Armory owns item selection and inventory.
// GET_CONTROL_NORMAL (corroborated) with joaat INPUT_MOVE_LR / INPUT_MOVE_UD on pad 0, as stock scripts
// and tackle.inc pass them; W/A/S/D as a keyboard fallback. Walking always wins over our cosmetic clips.
static constexpr uint64_t moveControlNormal=0xACD84A9C13C36472ull;
static constexpr unsigned moveControlLR=0x4D8FB4C1u,moveControlUD=0xFDA83190u;
static bool playerMoveIntent(){
    if(vh::runtime.exists(moveControlNormal) &&
       ((std::abs)(vh::invoke<float>(moveControlNormal,0,moveControlLR))>.25f || (std::abs)(vh::invoke<float>(moveControlNormal,0,moveControlUD))>.25f))
        return true;
    DWORD front=0;GetWindowThreadProcessId(GetForegroundWindow(),&front);
    if(front!=GetCurrentProcessId())return false; // typing in another window
    for(int key:{'W','A','S','D'})if(GetAsyncKeyState(key)&0x8000)return true;
    return false;
}
// An arrest, custody clip, escort or tackle owns the player's animation: the one gate for every cosmetic clip here
// and in gear-visual.inc. Falls and carried items stay with the callers.
static bool playerClaimed(Ped me){
    return (stage==Custody::Arresting && officer==me) || (custodyClips.dict && custodyClips.actor==me) ||
        (stage==Custody::Dragging && playerEscort.active(me,suspect)) || tackle.step!=Tackle::Step::None;
}
bool storyJasonDressed(Ped ped); // jason-locker.inc
struct LockerVisual {
    // Reviewer.tsv, anim.rpf@6a4ae010, 3.400 s.
    // gameplay@ai_combat@cop_m@shortarm@base@standing@unholstering@belt_right@stance_n@rh_2h@on_spot/on_spot
    static constexpr unsigned service=0x5875b5dcu,dict=0xa354e861u,clip=0x2fc5a238u;
    // Test 19 asked for 1.921x and read phase 0.406 at 1391 ms, i.e. 1x: the rate field isn't honoured
    // and no verified speed control exists. Test 5 then froze the player for the full 3.4 s. So the
    // draw plays the authored clip's first 1.77 s at 1x (phase ~.52) and blends out; nothing is sped up.
    static constexpr int duration=1770,drawClipMs=3400;
    // Reviewer.tsv:93676, anim.rpf@6a3c5010, 4.500 s, the matching put-away:
    // gameplay@ai_combat@cop_m@shortarm@base@standing@holstering@belt_right@stance_n@rh_2h@on_spot/on_spot
    static constexpr unsigned holsterDict=0x845b5f0fu;
    static constexpr int holsterDuration=4500;
    // Native-reference.csv, both corroborated (uint weapon hash): any pistol or
    // revolver, so an ordinary on-duty pistol animates without the Armory.
    static constexpr uint64_t isPistol=0xCE1125492239B0A1ull,isRevolver=0xA57DCD443DED0E2Full;
    enum class Clip { None, Draw, Holster };
    Clip kind=Clip::None;
    unsigned activeDict=0;
    int activeDuration=0;
    int exitRetries=0;     // bounded re-reads after an unreadable exit
    ULONGLONG exitRetryAt=0;
    static constexpr int maxExitReads=3;
    const char* clipName() const {return kind==Clip::Holster?"holster":"draw";}
    // GET_CURRENT_PED_WEAPON (corroborated): attach point 0 hand, 2 and 3 belt.
    // SET_CURRENT_PED_WEAPON (corroborated) re-seats a weapon at one attach point.
    static constexpr uint64_t readSlot=0x465FE2ABC5781BB4ull,equip=0xAB6883F352096D4Dull,
        progress=0x61D7758C9D8ADFC7ull;
    // _SET_PED_WEAPON_ATTACH_POINT_VISIBILITY (ped, point, bool): guide-labelled, but the installed
    // 774bf99e:006978/00698c call it with (PLAYER_PED_ID, 3, TRUE) and (.., 2, TRUE). Tests 18/19
    // called it once on exit with no readback and saw no change; 0.7.0 Test #4 showed
    // SET_ENTITY_VISIBLE left the same belt object hidden 600 ms later. So it is now used only
    // after a read-back hide of our own still-confirmed belt object, once per exit, then read back.
    static constexpr uint64_t pointVisible=0xA3F368F3981DE533ull;
    // Not used: 774bf99e:008925 calls the guide-only _HIDE_PED_WEAPONS (ped,2,TRUE) after setting
    // attach-point visibility from weapon GUIDs, so it reads as a put-away, not a reveal (Test 7 review).
    bool beltFromExit=false; // this check follows a vehicle exit, which already re-seated the pistol
    // Test 6 (22:28:30, 22:28:58): the ES9 stayed hidden on foot after show + attach point, with no further
    // recovery. One same-slot re-seat (the exit's SET_CURRENT_PED_WEAPON) per hidden episode, on foot only,
    // after settling and fresh confirmation; then read back. Counts against maxBeltRecoveries.
    static constexpr ULONGLONG footReseatSettleMs=1000;
    static constexpr int maxFootReseatDefers=2; // busy (hand, aim, held item, scenario) re-checks, 1 s apart
    int footReseatSlot=0,footReseatDefers=0;
    unsigned footReseatItem=0;
    Entity footReseatObject{};
    ULONGLONG footReseatAt=0,footReseatVerifyAt=0;
    bool footReseatUsed=false; // this hidden episode already had its re-seat (reset once seen visible)
    // On-foot belt check after a put-away (Test 5: belt pistol missing without a vehicle too).
    ULONGLONG holsterCheckAt=0;
    int holsterReads=0;
    // Test 7 (00:34:45): the K17 was put away but the check read the ES9 at slot 2. Check the slot
    // holding the pistol just put away; 0 (uniform change) keeps the old slot 2, then 3 order.
    unsigned holsterItem=0;
    // Test 7 (00:34:24, 00:34:46): the ES9's belt object read alpha 0 (script flag 1), while the K17 just
    // put away read visible. Alpha 0 is a deliberate game fade (the other pistol), not a lost holster:
    // logged and watched, never shown or re-seated.
    bool fadedByGame(Entity weapon) const {
        return vh::runtime.exists(entityAlpha) && vh::invoke<int>(entityAlpha,weapon)==0;
    }
    bool outfitNow=false; // the locker uniform was worn at the last update (logged with a hidden belt)
    // A belt pistol (slot + item) is re-read every beltWatchMs on foot, whether last seen visible, hidden
    // after a failed recovery, or with its object unavailable. A hide (or a first hidden read) gets the same
    // bounded show/read-back, at most maxBeltRecoveries times per duty. A replaced object is followed once
    // slot and item are freshly confirmed; three unreadable reads in a row end the watch.
    enum WatchSeen {SeenUnknown,SeenVisible,SeenHidden};
    Entity beltWatch{};
    int beltWatchSlot=0,beltRecoveries=0,beltWatchMisses=0;
    WatchSeen beltWatchSeen=SeenUnknown;
    unsigned beltWatchItem=0;
    ULONGLONG beltWatchAt=0;
    static constexpr ULONGLONG beltWatchMs=10000;
    static constexpr int maxBeltRecoveries=3,maxWatchMisses=3;
    // false: not taken. The second belt point's exit check (secondSlot) never replaces a watch already on the other point.
    bool watchBelt(Entity weapon,int slot,unsigned item,ULONGLONG now,WatchSeen seen=SeenVisible){
        if(secondSlot==slot && beltWatchSlot && beltWatchSlot!=slot)return false;
        beltWatch=weapon;beltWatchSlot=slot;beltWatchItem=item;beltWatchAt=now+beltWatchMs;
        beltWatchSeen=seen;beltWatchMisses=0;watchFaded=false;
        if(seen==SeenVisible)footReseatUsed=false; // seen visible: a later hide is a new episode
        return true;
    }
    void stopWatch(){beltWatch={};beltWatchSlot=0;beltWatchSeen=SeenUnknown;beltWatchMisses=0;watchFaded=false;}
    // Test 7 investigation: a read-only belt snapshot at each divergence, before any show or re-seat,
    // capped per duty. Separates "our setter didn't take" (script flag 0) from another system hiding it
    // (script 1, visible 0), and a replaced object. Corroborated in Native-reference.csv:
    // IS_ENTITY_VISIBLE_TO_SCRIPT, GET_ENTITY_ALPHA, IS_ENTITY_ATTACHED_TO_ENTITY, IS_PED_USING_ANY_SCENARIO
    // (as GearVisual) and the carried entity (Escort::heldBy). "?" = unavailable or no valid object. Writes nothing.
    static constexpr uint64_t scriptVisible=0x1880CDE50DEC38DBull,entityAlpha=0xB050D415E44AFE9Dull,
        attachedTo=0x6B68FAC1EAB5C3ADull,usingScenario=0x7F07AEBCA854B5CFull,carried=0xB0D3D66927F932D5ull;
    static constexpr int maxProbes=8;
    int probes=0;
    static constexpr int maxRideProbes=3; // ride-start snapshots: own cap, so they never use up the divergence ones
    int rideProbes=0;
    void probe(const char* probeAt,int slot,Entity was,bool rideStart=false){
        int& used=rideStart?rideProbes:probes;
        if(used>=(rideStart?maxRideProbes:maxProbes))return;
        ++used;
        const Entity probed=vh::runtime.exists(slotEntity)?vh::invoke<Entity>(slotEntity,owner,slot):Entity{};
        const bool pLive=probed.valid() && !(probed==owner) && exists(probed);
        auto hex=[](char (&dst)[12],unsigned n){if(n==unknown)strcpy_s(dst,"?");else sprintf_s(dst,"%08x",n);};
        auto val=[](char (&dst)[12],int n){if(n<0)strcpy_s(dst,"?");else sprintf_s(dst,"%d",n);};
        char pItem[12],pHand[12],pVis[12],pScript[12],pAlpha[12],pAttached[12],pHeld[12],pScenario[12];
        hex(pItem,read(slot));hex(pHand,read(0));
        val(pVis,pLive && vh::runtime.exists(CuffProp::visible)?int(vh::invoke<bool>(CuffProp::visible,probed)):-1);
        val(pScript,pLive && vh::runtime.exists(scriptVisible)?int(vh::invoke<bool>(scriptVisible,probed)):-1);
        val(pAlpha,pLive && vh::runtime.exists(entityAlpha)?vh::invoke<int>(entityAlpha,probed):-1);
        val(pAttached,pLive && vh::runtime.exists(attachedTo)?int(vh::invoke<bool>(attachedTo,probed,owner)):-1);
        val(pHeld,vh::runtime.exists(carried)?int(Escort::heldBy(owner).valid()):-1);
        val(pScenario,vh::runtime.exists(usingScenario)?int(vh::invoke<bool>(usingScenario,owner,FALSE)):-1);
        const char* pObject=!pLive?"absent":!was.valid()?"current":probed==was?"same":"replaced";
        char pLine[256];
        sprintf_s(pLine,"Locker / belt probe / %s / slot %d / item %s / hand %s / object %s / visible %s / script %s / alpha %s / attached %s / outfit %d / held %s / scenario %s",
            probeAt,slot,pItem,pHand,pObject,pVis,pScript,pAlpha,pAttached,int(outfitNow),pHeld,pScenario);
        fleetSample(pLine);
    }
    // Test 9 investigation (read-only, own cap per duty, always before the site's existing line): both belt
    // points on one line at ride start, at the exit before any write, at the re-seat recheck, and once when
    // a game fade ends with the pistol still hidden. Item ffffffff = unreadable; -1 = no valid object or
    // read unavailable; object is against the previous line. Same reads as probe(); writes nothing.
    static constexpr int maxSlotLines=9;
    int slotLines=0;
    Entity slotsWas[2]{};
    unsigned stowItem=0; // the last pistol put away on foot, kept for this owner through rides and uniform checks
    int stowSlot=0;      // the point the put-away check found it on; 0 = not confirmed (never used as evidence)
    // Test 9: both belt points held a pistol at both exits (K17 at 3, ES9 at 2) and slot 2 was always taken,
    // so the ES9 was re-seated and checked while the K17 was the one last put away. With two pistols, act only
    // on the remembered confirmed stow, found at exactly one point by these live reads. One pistol: that point,
    // as before. 0 with `ambiguous`: two pistols and no such evidence, so nothing is written.
    int beltPick(unsigned s2,unsigned s3,bool& ambiguous) const {
        ambiguous=false;
        const bool two=pistol(s2),three=pistol(s3);
        if(!two || !three)return two?2:three?3:0;
        const unsigned remembered=stowSlot?stowItem:0;
        if(remembered && s2==remembered && s3!=remembered)return 2;
        if(remembered && s3==remembered && s2!=remembered)return 3;
        ambiguous=true;return 0;
    }
    // The slot our own draw takes from, 0: the game's draw.
    int drawSlot(unsigned s2,unsigned s3,bool& ambiguous) const {
        const int from=beltPick(s2,s3,ambiguous);
        return from==2 || (from==3 && !pistol(s2))?from:0;
    }
    void twoPistols(const char* where,unsigned s2,unsigned s3,const char* action="no write"){
        char twoLine[200];
        sprintf_s(twoLine,"Locker / %s / two belt pistols / slot 2 %08x / slot 3 %08x / remembered stow %08x confirmed %d / %s",
                  where,s2,s3,stowItem,int(stowSlot!=0),action);
        fleetSample(twoLine);
    }
    // Test 1 (Jason, 21:57): two different pistols on the belt after an exit. Only the chosen point was checked, and
    // neither when the last stow was ambiguous. The other point now gets the same visibility check (show, read-backs,
    // attach point, copy fallback) once the first point's exit check has ended and settled. Never a re-seat, restore
    // or equip of its own (beltFromExit), and it never takes over the first point's watch (watchBelt).
    static constexpr ULONGLONG beltOtherGapMs=600;
    int beltOther=0,secondSlot=0; // queued second point; the point whose check is running as the second
    unsigned beltOtherItem=0;     // the pistol read there at the exit: anything else skips the check
    ULONGLONG beltOtherAt=0;
    void otherCheck(ULONGLONG now){
        const int slot=beltOther;beltOther=0;
        const unsigned item=read(slot),first=read(slot==2?3:2);
        char line[128];
        if(item!=beltOtherItem || first==item){
            sprintf_s(line,"Locker / second belt point check skipped / slot %d / item %08x / exit read %08x / other %08x",
                      slot,item,beltOtherItem,first);
            fleetSample(line);return;
        }
        sprintf_s(line,"Locker / second belt point check / slot %d / item %08x",slot,item);
        fleetSample(line);
        secondSlot=slot;beltFromExit=true;
        checkVisible(slot,now);
        if(!shownWeapon.valid())secondSlot=0;
    }
    ULONGLONG rideAt=0,exitAt=0,fadedAt=0;
    bool watchFaded=false; // the watched pistol was last recorded hidden by an alpha-0 fade
    void slots(const char* when,ULONGLONG elapsed){
        if(slotLines>=maxSlotLines || !owner.valid() || !exists(owner) || !vh::runtime.exists(readSlot))return;
        ++slotLines;
        char bPart[2][104];
        for(int i=0;i<2;++i){
            const int bPoint=2+i;
            const Entity bObject=vh::runtime.exists(slotEntity)?vh::invoke<Entity>(slotEntity,owner,bPoint):Entity{};
            const bool bLive=bObject.valid() && !(bObject==owner) && exists(bObject);
            const char* bSame=!bLive?"absent":!slotsWas[i].valid()?"first":bObject==slotsWas[i]?"same":"replaced";
            slotsWas[i]=bLive?bObject:Entity{};
            _snprintf_s(bPart[i],sizeof(bPart[i]),_TRUNCATE,"slot %d item %08x object %s visible %d script %d alpha %d attached %d",
                bPoint,read(bPoint),bSame,
                bLive && vh::runtime.exists(CuffProp::visible)?int(vh::invoke<bool>(CuffProp::visible,bObject)):-1,
                bLive && vh::runtime.exists(scriptVisible)?int(vh::invoke<bool>(scriptVisible,bObject)):-1,
                bLive && vh::runtime.exists(entityAlpha)?vh::invoke<int>(entityAlpha,bObject):-1,
                bLive && vh::runtime.exists(attachedTo)?int(vh::invoke<bool>(attachedTo,bObject,owner)):-1);
        }
        char bLine[400];
        _snprintf_s(bLine,sizeof(bLine),_TRUNCATE,"Locker / belt slots / %s +%llu ms / hand %08x / %s / %s / service seen %d / last stow %08x slot %d / outfit %d",
            when,elapsed,read(0),bPart[0],bPart[1],seenSlot,stowItem,stowSlot,int(outfitNow));
        fleetSample(bLine);
    }
    // GET_CURRENT_PED_WEAPON_ENTITY_INDEX (ped, attach point) -> weapon object.
    // Native-reference.csv, 116 corroborated sites incl. ee3186af:051536 at point 2.
    static constexpr uint64_t slotEntity=0x650F4A03C4C6F56Cull;
    Ped owner{};
    // started: play submitted; live: playback observed. 0.7.0 Test #3's ES9 holster read
    // playing 0 at 1 s and phase .195 at 3 s, so the clip timer runs from the observed start.
    bool requested=false,started=false,live=false,riding=false;
    static constexpr ULONGLONG startGraceMs=2500;
    unsigned reseatItem=0; // the belt item re-seated on the last exit, read back once
    unsigned samples=0;
    ULONGLONG deadline=0,poll=0,settledAt=0,startedAt=0,recheckAt=0,missingAt=0,visibleAt=0;
    int reseated=0; // attach point re-seated on the last exit, read back once
    // Test 21: owned, but no known slot after the exit. Remember the belt point
    // the pistol was seen on when this ride began; restore only that point.
    int seenSlot=0,missingSlot=0;
    ULONGLONG exitHoldUntil=0; // this exit's belt write met an arrest, tackle or fall: one bound for the whole exit
    Entity shownWeapon{}; // belt pistol object made visible, read back (bounded)
    int shownSlot=0;
    unsigned shownItem=0;      // the pistol at shownSlot when it was shown
    bool pointTried=false;     // attach point re-enabled once this exit
    bool sustainPending=false; // next readback is the delayed "did it stay visible" check
    int beltSlot=0; // one delayed belt visibility check per exit, independent of re-seating
    ULONGLONG beltAt=0;
    unsigned lastHand=0xFFFFFFFFu;         // last confirmed hand item on foot (unknown until read)
    ULONGLONG lastHandAt=0;                // when lastHand was confirmed
    bool handMissed=false;                 // a hand read failed since then
    // 0.7.0 Test #4: 36 "hand watch reset" gaps of 391-1547 ms and no manual clip at all: the hand
    // read fails for the length of a weapon switch, so 350 ms dropped every transition. A gap up
    // to 2 s is bridged; longer ones still forget the hand. The vehicle still clears it.
    static constexpr ULONGLONG handHoldMs=2000;

    void release(bool interrupt){
        if(!requested)return;
        if(interrupt && started && exists(owner) && !IS_ENTITY_DEAD(owner) &&
           vh::invoke<bool>(CustodyClips::playing,owner,activeDict,clip,1))
            vh::invoke<void>(CustodyClips::stop,owner,activeDict,clip,.0625f);
        vh::invoke<void>(CustodyClips::drop,activeDict);
        requested=started=live=false;samples=0;kind=Clip::None;
    }
    void issued(Ped me,unsigned item,ULONGLONG now){
        manualStop("armory issue",now);
        release(true);
        // The Armory equips the pistol itself; don't count that as a manual draw too.
        if(!pistol(item))return;
        lastHand=item;lastHandAt=now;handMissed=false;
        if(!IS_PED_ON_FOOT(me) || GET_VEHICLE_PED_IS_USING(me,FALSE).valid())return;
        // The forced Armory equip has no motion of its own, so this is the one custom clip. Never while walking.
        if(playerMoveIntent()){fleetSample("Locker / armory draw skipped / moving");return;}
        if(playerClaimed(me)){fleetSample("Locker / armory draw skipped / custody action");return;}
        start(me,now);
    }
    bool start(Ped me,ULONGLONG now,Clip which=Clip::Draw){
        using C=CustodyClips;
        for(auto id:{C::load,C::valid,C::ready,C::play,C::playing,C::stop,C::drop})
            if(!vh::runtime.exists(id))return false;
        const unsigned key=which==Clip::Holster?holsterDict:dict;
        if(!vh::invoke<bool>(C::valid,key)){
            fleetSample(which==Clip::Holster?"Locker / holster dictionary unavailable":"Locker / draw dictionary unavailable");return false;
        }
        vh::invoke<void>(C::load,key);
        owner=me;requested=true;deadline=now+1200;
        kind=which;activeDict=key;activeDuration=which==Clip::Holster?holsterDuration:duration;
        return true;
    }
    // Any pistol or revolver, not only the service pistol. Unknown and empty never count.
    static bool pistol(unsigned item){
        if(item==service)return true;
        if(item==unknown || empty(item))return false;
        return (vh::runtime.exists(isPistol) && vh::invoke<bool>(isPistol,item)) ||
               (vh::runtime.exists(isRevolver) && vh::invoke<bool>(isRevolver,item));
    }
    // Corroborated in Native-reference.csv: GET_PLAYER_INDEX (used by aimTarget),
    // IS_PLAYER_FREE_AIMING, IS_PLAYER_TARGETTING_ANYTHING, IS_PED_SHOOTING.
    static constexpr uint64_t playerIndex=0x26A8372BB81C7A4Full,freeAiming=0xB41E31626C906982ull,
        targetting=0xF06CA07CB9FA3991ull,shooting=0x32F80E5ECB9E97D7ull;
    // nullptr when not aiming or shooting; a reason otherwise. Unreadable counts as busy.
    static const char* aimBusy(Ped me){
        for(auto id:{playerIndex,freeAiming,targetting,shooting})
            if(!vh::runtime.exists(id))return "aim state unavailable";
        const int index=vh::invoke<int>(playerIndex);
        if(vh::invoke<bool>(freeAiming,index) || vh::invoke<bool>(targetting,index))return "aiming";
        return vh::invoke<bool>(shooting,me)?"shooting":nullptr;
    }
    // Hand transitions on foot, both ways, any pistol: confirmed empty -> pistol draws,
    // pistol -> confirmed empty puts away. One clip per transition, never per tick.
    // Logged only: the game animates its own switch. A put-away during our Armory draw stops that draw.
    // Unknown reads never count.
    void watchHand(Ped me,ULONGLONG now){
        const unsigned hand=read(0);
        // A brief failed read keeps the last confirmed hand, so unarmed -> (unknown) -> pistol
        // is still one draw. Failures longer than handHoldMs forget it: no stale transition.
        if(hand==unknown){handMissed=true;return;}
        unsigned before=lastHand;
        if(handMissed && before!=unknown && now-lastHandAt>handHoldMs){
            char reset[64];sprintf_s(reset,"Locker / hand watch reset / unreadable %u ms",unsigned(now-lastHandAt));
            fleetSample(reset);before=unknown;
        }
        const bool bridged=handMissed && before!=unknown;
        const unsigned gap=unsigned(now-lastHandAt);
        lastHand=hand;lastHandAt=now;handMissed=false;
        if(bridged && before!=hand){
            char kept[80];sprintf_s(kept,"Locker / hand watch / bridged unreadable %u ms",gap);
            fleetSample(kept);
        }
        if(before==unknown)return;
        const Clip want=empty(before) && pistol(hand)?Clip::Draw:pistol(before) && empty(hand)?Clip::Holster:Clip::None;
        if(want==Clip::None)return;
        if(want==Clip::Holster){
            holsterCheckAt=now+600;holsterItem=before;stowItem=before;stowSlot=0;restoreArmed=false; // belt check, once per put-away
            holsterReads=0; // its own three reads, whatever an earlier, unfinished check already used
            if(restoreAt)restoreStop("newer stow");
            // A newer stow makes anything still deferred from the earlier belt state stale: no write from it.
            missingSlot=0;beltOther=0;
            if(exitHoldUntil){exitHoldUntil=0;exitRetryAt=0;exitRetries=0;seenSlot=0;}
            if(footReseatAt){footReseatSlot=0;footReseatAt=0;}
            if(!copy.valid())dropCopy("newer stow"); // a live copy is ended by copyBroken; a queued one is cleared silently
        }
        if(want==Clip::Holster && requested && kind==Clip::Draw){
            // Test 5: the hand emptied 1-3 s into our own full-body draw, every time, and the chained 4.5 s
            // put-away made the gun swap in place. Stop the draw; never chain a put-away clip onto it.
            char undone[112];
            sprintf_s(undone,"Locker / hand emptied during own draw / %u ms in / clip stopped, no put-away clip",
                      live?unsigned(now-startedAt):0u);
            fleetSample(undone);release(true);return;
        }
        // Test 5/6: a manual switch is already animated by the game; our full-body clip on top doubled the
        // draw/put-away, froze the player and made the game re-stow (22:28:29). One vanilla motion only,
        // unless this transition is the one transfer of our own holster-key clip (police ped only).
        (void)me;
        const bool ours=manualOwn==(want==Clip::Draw?Manual::Draw:Manual::Put) && manualOwnItem==(want==Clip::Draw?hand:before);
        if(ours)manualOwn=Manual::None;
        char line[112];
        if(ours)
            sprintf_s(line,want==Clip::Draw?"Locker / manual draw / from unarmed / holster key clip / item %08x":
                                            "Locker / manual holster / to unarmed / holster key clip / item %08x",want==Clip::Draw?hand:before);
        else
            sprintf_s(line,want==Clip::Draw?"Locker / manual draw / from unarmed / vanilla only / item %08x":
                                            "Locker / manual holster / to unarmed / vanilla only / item %08x",want==Clip::Draw?hand:before);
        fleetSample(line);
    }
    void sample(ULONGLONG now){
        const bool playing=vh::invoke<bool>(CustodyClips::playing,owner,activeDict,clip,1);
        const float phase=playing && vh::runtime.exists(progress)?
            vh::invoke<float>(progress,owner,activeDict,clip):-1.f;
        const unsigned elapsed=unsigned(now-startedAt);
        char line[150];
        sprintf_s(line,"Locker / %s / %u ms / playing %d / phase %.3f / 1x expects %.3f",
            clipName(),elapsed,int(playing),phase,float(elapsed)/float(kind==Clip::Holster?holsterDuration:drawClipMs));
        fleetSample(line);
    }
    void animate(ULONGLONG now){
        using C=CustodyClips;
        if(!started){
            if(now>=deadline){
                char line[64];sprintf_s(line,"Locker / %s stream timeout",clipName());
                fleetSample(line);release(false);return;
            }
            if(!vh::invoke<bool>(C::ready,activeDict))return;
            C::Params params;
            params.dict=activeDict;params.clip=clip;params.duration=activeDuration;
            vh::invoke<void>(C::play,owner,&params);
            started=true;startedAt=now;deadline=now+startGraceMs;
            const int full=kind==Clip::Holster?holsterDuration:drawClipMs;
            char line[80];
            if(activeDuration<full)sprintf_s(line,"Locker / %s requested / first %d of %d ms at 1x",clipName(),activeDuration,full);
            else sprintf_s(line,"Locker / %s requested / full %d ms at 1x",clipName(),activeDuration);
            fleetSample(line);
            if(!vh::invoke<bool>(C::playing,owner,activeDict,clip,1))return;
        }
        if(!live){
            // Time the clip from its observed start, within a bounded grace; never replay it.
            const unsigned waited=unsigned(now-startedAt);
            char line[64];
            if(vh::invoke<bool>(C::playing,owner,activeDict,clip,1)){
                live=true;startedAt=now;deadline=now+unsigned(activeDuration)+150;
                sprintf_s(line,"Locker / %s playing / after %u ms",clipName(),waited);fleetSample(line);
            }else if(now>=deadline){
                sprintf_s(line,"Locker / %s did not start / %u ms",clipName(),waited);fleetSample(line);release(true);
            }
            return;
        }
        if(now>=deadline)release(false);
        else if(samples==0 && now>=startedAt+1000){samples=1;sample(now);}
        else if(samples==1 && now>=startedAt+3000){samples=2;sample(now);}
    }
    // A failed or unwritten read is unknown, never "empty". Unknown matches no
    // item, so it can neither look like the service pistol nor an empty point.
    static constexpr unsigned unknown=0xFFFFFFFFu;
    unsigned read(int slot) const {
        uint64_t item=~0ull;
        if(!vh::invoke<bool>(readSlot,owner,&item,slot,TRUE) || item==~0ull)return unknown;
        return unsigned(item);
    }
    // 0x5595784F is this game's Unarmed (kerosene data/weapons.txt:265, Weapon-definitions.csv);
    // live 0.7 Test #1 exits read it in hand. joaat("weapon_unarmed") is kept for older reads.
    static constexpr unsigned unarmed=0x5595784Fu;
    static bool empty(unsigned item){return !item || item==unarmed || item==style("weapon_unarmed");}
    // true: this exit's belt write still waits for an arrest, tackle or fall (busyWaitMs in total, logged once).
    bool exitHeld(ULONGLONG now){
        if(!custodyBusy())return false;
        if(!exitHoldUntil){
            exitHoldUntil=now+busyWaitMs;
            char line[96];
            sprintf_s(line,"Locker / exit / belt write waiting / custody action / up to %u s",unsigned(busyWaitMs/1000));
            fleetSample(line);
        }
        return now<exitHoldUntil;
    }
    void refreshHolster(bool lockerOutfit,ULONGLONG now){
        // Series X 774bf99e:008753–00881e reads 0,3,2 after a vehicle exit.
        if(!vh::runtime.exists(readSlot))return;
        const unsigned hand=read(0),left=read(3),right=read(2);
        const bool owned=HAS_PED_GOT_WEAPON(owner,service,0,FALSE)!=0;
        reseated=0;
        // 0.7.0 Test #2: "read failed / hand 0 / slot 3 1 / slot 2 0". A pistol confirmed
        // on one belt point stands even if the other point is unreadable. Otherwise
        // read again, at most three times, 200 ms apart.
        const bool beltKnown=pistol(right) || pistol(left) || (left!=unknown && right!=unknown);
        // Armed, with the remembered pistol's slot lost: an unreadable point with no object is empty, as armRide and
        // exitRestore read it (Jason's empty slot 3 always reads ffffffff, Test #10). exitRestore re-validates everything.
        const bool cached=policeNow && restoreArmed && stowSlot==2 && pistol(stowItem) &&
            empty(settled(2,right)) && empty(settled(3,left));
        if(hand==unknown || (!beltKnown && !cached)){
            const bool last=++exitRetries>=maxExitReads;
            char failed[128];
            sprintf_s(failed,"Locker / exit / read failed / hand %d / slot 3 %d / slot 2 %d / %s %d of %d",
                int(hand==unknown),int(left==unknown),int(right==unknown),last?"nothing changed after read":"retry after read",
                exitRetries,maxExitReads);
            fleetSample(failed);
            if(last){seenSlot=0;exitRetries=0;exitRetryAt=0;}
            else exitRetryAt=now+200;
            return;
        }
        exitRetries=0;exitRetryAt=0;
        slots("exit before writes, since ride start",rideAt && now>=rideAt?now-rideAt:0);exitAt=now;
        bool ambiguous=false;
        const int belt=beltPick(right,left,ambiguous);
        const int slot=hand==service?0:belt;
        // Two pistols, no confirmed stow: still no re-seat, but both points get the visibility check (Test 1).
        const bool bothCheck=ambiguous && empty(hand) && !requested;
        if(ambiguous && hand!=service)twoPistols("exit",right,left,bothCheck?"no re-seat / both points checked":"no write");
        const unsigned item=slot==2?right:slot==3?left:hand;
        // 0.7.0 Test #3: an owned Girardi ES9 (362c337e) on the belt was never re-seated.
        // Re-seat any owned belt pistol at the point it already occupies, only with an
        // empty hand. Never draw, move, add or swap an item.
        const bool emptyHand=empty(hand);
        const bool beltOwned=slot>=2 && HAS_PED_GOT_WEAPON(owner,item,0,FALSE)!=0;
        // Test #11 (CopHolster 0.6.0), FFR's duty outfit only: the first eligible exit after a confirmed right (slot 2)
        // stow of this same pistol re-draws and puts it away in one tick (exitRestore) instead of the same-point re-seat.
        const bool restore=policeNow && restoreArmed && ((slot==2 && item==stowItem) || cached) && emptyHand && !requested;
        const bool reseat=!restore && beltOwned && emptyHand && !requested && vh::runtime.exists(equip);
        if(reseat && exitHeld(now)){exitRetryAt=now+500;return;} // the whole exit read is taken afresh afterwards
        if(restore){restoreArmed=false;restoreItem=stowItem;restoreDefers=0;restoreAt=now;restoreUntil=now+busyWaitMs;}
        else if(reseat && !custodyBusy() && IS_PED_ON_FOOT(owner) && !footReseatUsed){
            probe("before re-seat",slot,{});
            vh::invoke<void>(equip,owner,item,TRUE,slot,FALSE,FALSE,0);
            reseated=slot;reseatItem=item;recheckAt=now+600;
        }
        // Visibility is checked once per exit, re-seated or not, for any pistol on the belt (after the restore's own check).
        int firstCheck=restore?2:0;
        // A re-seat given up above leaves the on-foot re-seat available to this check.
        if(slot>=2 && !restore && emptyHand && (item!=service || owned) && !requested){beltSlot=slot;beltAt=now+600;beltFromExit=!reseat || reseated;firstCheck=slot;}
        else if(bothCheck){beltSlot=2;beltAt=now+600;beltFromExit=true;firstCheck=2;} // visibility only, nothing re-seated
        else if(!restore && !slot && !ambiguous && hand!=service && owned && emptyHand && seenSlot && !requested){
            // No guess now: read again after a delay before restoring anything. Never beside the exit restore: that is
            // this exit's one write.
            missingSlot=seenSlot;missingAt=now+600;
        }
        // Test 1: a different pistol on the other point is checked too, after the first point (see otherCheck).
        beltOther=0;secondSlot=0;
        if(firstCheck && pistol(right) && pistol(left) && right!=left){
            beltOther=firstCheck==2?3:2;beltOtherItem=firstCheck==2?left:right;beltOtherAt=now+beltOtherGapMs;
        }
        char line[220];
        sprintf_s(line,"Locker / exit / owned %d / hand %08x / slot 3 %d / slot 2 %d / re-seated %d / locker outfit %d / seen %d / belt %08x",
            int(slot>=2?beltOwned:owned),hand,int(left==service),int(right==service),reseated,int(lockerOutfit),seenSlot,slot>=2?item:0u);
        fleetSample(line);
        seenSlot=0;
    }
    // A belt point is empty only if both the item read and the weapon object agree.
    bool slotEmpty(int slot) const {
        if(read(slot)!=0 || !vh::runtime.exists(slotEntity))return false;
        return !vh::invoke<Entity>(slotEntity,owner,slot).valid();
    }
    // Second, delayed check for the Test 21 case. Restores the service pistol
    // to the belt point it was seen on only when every read confirms it.
    void recover(ULONGLONG now){
        if(exitHeld(now)){missingAt=now+500;return;}
        const int slot=missingSlot;missingSlot=0;
        const unsigned hand=read(0),other=read(slot==2?3:2),here=read(slot);
        const bool owned=HAS_PED_GOT_WEAPON(owner,service,0,FALSE)!=0;
        const char* why=!IS_PED_ON_FOOT(owner) || GET_VEHICLE_PED_IS_USING(owner,FALSE).valid()?"not on foot":
            requested?"drawing":custodyBusy()?"custody action":hand==unknown || other==unknown || here==unknown?"read failed":
            !owned?"not owned":!empty(hand)?"hand busy":here==service?"back at slot":
            other==service?"moved to other slot":!slotEmpty(slot)?"slot not confirmed empty":
            !vh::runtime.exists(equip)?"equip unavailable":nullptr;
        if(!why){
            vh::invoke<void>(equip,owner,service,TRUE,slot,FALSE,FALSE,0);
            reseated=slot;reseatItem=service;recheckAt=now+600;beltSlot=slot;beltAt=now+600;beltFromExit=true;
        }else if(exitHoldUntil && empty(hand) && (here==service || other==service)){
            // The game put it back during the wait: no write of ours, so the on-foot check and re-seat stay available.
            beltSlot=here==service?slot:slot==2?3:2;beltAt=now;beltFromExit=false;
        }
        char line[128];
        sprintf_s(line,"Locker / exit recovery / slot %d / %s",slot,why?why:"restored");
        fleetSample(line);
    }
    // Visibility, separate from assignment: show only our pistol's own object at
    // a belt point that holds the service pistol, and read it back once.
    void checkVisible(int slot,ULONGLONG now){
        if(!vh::runtime.exists(slotEntity) || !vh::runtime.exists(CuffProp::visible) || !vh::runtime.exists(CuffProp::show))return;
        // Nothing is shown mid-draw or with anything (or an unreadable item) in hand.
        const unsigned hand=read(0);
        if(requested || hand==unknown || !empty(hand)){
            fleetSample(requested?"Locker / belt pistol check skipped / drawing":
                        hand==unknown?"Locker / belt pistol check skipped / hand read failed":
                                      "Locker / belt pistol check skipped / hand busy");
            return;
        }
        const Entity weapon=vh::invoke<Entity>(slotEntity,owner,slot);
        if(!weapon.valid() || weapon==owner || !exists(weapon) || !pistol(read(slot))){
            probe("object unavailable",slot,{});
            fleetSample("Locker / belt pistol object unavailable");
            // A confirmed pistol without a readable object yet: watched, so a later hidden object is caught.
            if(const unsigned item=read(slot);pistol(item))watchBelt({},slot,item,now,SeenUnknown);
            return;
        }
        if(vh::invoke<bool>(CuffProp::visible,weapon)){fleetSample("Locker / belt pistol visible");watchBelt(weapon,slot,read(slot),now);return;}
        if(fadedByGame(weapon)){
            char fadeLine[96];sprintf_s(fadeLine,"Locker / belt pistol faded by game / alpha 0 / item %08x / slot %d / not shown",read(slot),slot);
            fleetSample(fadeLine);
            if(watchBelt(weapon,slot,read(slot),now,SeenHidden)){watchFaded=true;fadedAt=now;}
            return;
        }
        probe("before show",slot,weapon);
        vh::invoke<void>(CuffProp::show,weapon,TRUE);
        shownWeapon=weapon;shownSlot=slot;shownItem=read(slot);visibleAt=now+600;
        pointTried=false;sustainPending=false;
        // Read back at once: did the setter take at all, or is it hidden again later?
        const bool shown=vh::invoke<bool>(CuffProp::visible,weapon);
        char line[80];sprintf_s(line,"Locker / belt pistol hidden / shown / now visible %d",int(shown));
        fleetSample(line);
        if(!shown)enablePoint("attach point %d enabled / now visible %d");
    }
    // The stock attach-point re-enable, once per exit, for our own still-hidden belt point only.
    bool enablePoint(const char* format){
        if(pointTried || !vh::runtime.exists(pointVisible))return false;
        pointTried=true;
        vh::invoke<void>(pointVisible,owner,shownSlot,TRUE);
        char line[112],text[96];
        const bool vis=vh::invoke<bool>(CuffProp::visible,shownWeapon);
        sprintf_s(text,format,shownSlot,int(vis));
        sprintf_s(line,"Locker / belt pistol %s",text);
        fleetSample(line);
        return true;
    }
    // Delayed readbacks after a show: 600 ms, then a 1.5 s sustain check. A hide seen
    // there gets the one attach-point re-enable; nothing loops. Skipped if anything changed.
    void readBack(ULONGLONG now){
        const unsigned hand=read(0);
        const char* skip=requested?"drawing":!IS_PED_ON_FOOT(owner)?"not on foot":
            hand==unknown?"hand read failed":!empty(hand)?"hand busy":
            !(vh::invoke<Entity>(slotEntity,owner,shownSlot)==shownWeapon) || !exists(shownWeapon)?"object changed":
            read(shownSlot)!=shownItem?"pistol moved":nullptr;
        if(skip){
            if(!strcmp(skip,"object changed") || !strcmp(skip,"pistol moved"))probe("readback changed",shownSlot,shownWeapon);
            char line[80];sprintf_s(line,"Locker / belt pistol readback skipped / %s",skip);
            fleetSample(line);
            // Object swapped or a read failed: keep watching that exact slot and item, with no object
            // assumed. The watch writes nothing until it re-reads both.
            if(!strcmp(skip,"object changed") || !strcmp(skip,"hand read failed"))watchBelt({},shownSlot,shownItem,now,SeenUnknown);
            shownWeapon={};sustainPending=false;return;
        }
        const bool vis=vh::invoke<bool>(CuffProp::visible,shownWeapon);
        if(!vis)probe("readback hidden",shownSlot,shownWeapon);
        char line[96];
        if(sustainPending)sprintf_s(line,"Locker / belt pistol sustained / visible %d",int(vis));
        else sprintf_s(line,"Locker / belt pistol readback / same object 1 / visible %d",int(vis));
        fleetSample(line);
        if(vis){
            if(sustainPending){watchBelt(shownWeapon,shownSlot,shownItem,now);shownWeapon={};sustainPending=false;return;}
            sustainPending=true;visibleAt=now+1500;return;
        }
        if(enablePoint("re-hidden / attach point %d enabled / now visible %d")){sustainPending=false;visibleAt=now+600;return;}
        // Test 6: the ES9 was hidden before the duty uniform (22:28:30), the K17 visible after it. Context
        // for telling outfit-dependent hiding from a re-hide.
        char context[96];
        sprintf_s(context,"Locker / belt pistol hidden context / item %08x / slot %d / locker outfit %d",shownItem,shownSlot,int(outfitNow));
        fleetSample(context);
        if(!beltFromExit && !footReseatUsed && beltRecoveries<maxBeltRecoveries){
            // On foot only (an exit already re-seated it): one same-slot re-seat after settling.
            fleetSample("Locker / belt pistol still hidden / re-seat queued");
            footReseatUsed=true;footReseatSlot=shownSlot;footReseatItem=shownItem;footReseatObject=shownWeapon;
            footReseatAt=now+footReseatSettleMs;footReseatDefers=0;
        }else{
            fleetSample("Locker / belt pistol still hidden / gave up");
            // The exit's re-seat was this episode's one write. A second point not watched leaves the first point's episode alone.
            if(watchBelt(shownWeapon,shownSlot,shownItem,now,SeenHidden) && beltFromExit)footReseatUsed=true;
            queueCopy(shownWeapon,shownSlot,shownItem,now);
        }
        shownWeapon={};sustainPending=false;
    }
    // Same custody guard as GearVisual::blocked, plus a fall.
    bool custodyBusy() const {return playerClaimed(owner) || Escort::falling(owner);}
    // Test 9 visual-only fallback. Tests 7/8: the same belt object stayed attached, alpha 255, script 1,
    // visible 0 after show, attach point and re-seat (also after exits); no verified native reveals it.
    // Once the existing recovery has ended hidden, one non-colliding copy of that object's own model
    // (GET_ENTITY_MODEL of the slot object, never a guessed key) is spawned and parented to the hidden
    // original, so it follows the holster. Inventory, slots and the original are never written. Every read is
    // fresh before and after the spawn's yield; the copy must be ours (an object, same model, not carriable).
    // It is checked every tick and deleted on any change: hand, slot item, object, original visible again,
    // vehicle, uniform, duty, custody, death. _IS_MODEL_AN_OBJECT (objectCheck) is guide-only, so it is one
    // gate among corroborated ones (IS_ENTITY_AN_OBJECT, GET_IS_CARRIABLE_ENTITY, attachment readback).
    static constexpr uint64_t carriableCheck=0xBC363069F33018D4ull; // GET_IS_CARRIABLE_ENTITY, corroborated
    static constexpr int maxCopies=3;                // spawns per duty
    static constexpr ULONGLONG copySettleMs=1000;
    Entity copy{},copySource{};
    int copySlot=0,copies=0;
    unsigned copyItem=0;
    uint64_t copyModel=0;
    ULONGLONG copyAt=0;
    // Called where the existing recovery ends with the original still hidden. Silent; the attempt logs.
    void queueCopy(Entity weapon,int slot,unsigned item,ULONGLONG now){
        if(!outfitNow || copy.valid() || copySlot || copies>=maxCopies || !weapon.valid())return;
        // R10 (16:48:16): at slot 3 the copy hung as a flat gun on dressed Jason's back. He wears the duty outfit and the
        // game's own weapon object only, so none is queued, spawned (copyBlocked) or kept (copyBroken) for him.
        if(storyJasonDressed(owner)){
            char line[112];
            sprintf_s(line,"Locker / belt copy not used / story Jason / native weapon only / slot %d / item %08x",slot,item);
            fleetSample(line);return;
        }
        copySource=weapon;copySlot=slot;copyItem=item;copyAt=now+copySettleMs;copyDefers=0;copyBusyUntil=0;
    }
    // Test 9 review: "busy" (our clip or a custody action) ended the queued copy for good, although the same hidden
    // object was still there afterwards. Test 10: a tackle and arrest held the exit ~16 s, past three 1 s re-checks.
    // Busy now waits up to busyWaitMs in total (logged once), re-checked from scratch 1 s apart; nothing spawns meanwhile.
    int copyDefers=0;
    ULONGLONG copyBusyUntil=0;
    // Another pistol shown on the belt: the copy would be a second visible sidearm.
    bool otherPistolVisible(int otherSlot,unsigned other) const {
        if(!pistol(other))return false;
        const Entity other3d=vh::invoke<Entity>(slotEntity,owner,otherSlot);
        return other3d.valid() && !(other3d==owner) && exists(other3d) && vh::invoke<bool>(CuffProp::visible,other3d);
    }
    // All fresh reads; nullptr when every check passes. sourceModel = the source object's own model.
    // Writes no member: the model verified before the spawn (copyModel) never changes afterwards.
    const char* copyBlocked(uint64_t& sourceModel) const {
        sourceModel=0;
        for(uint64_t id:{readSlot,slotEntity,CuffProp::visible,CuffProp::show,CuffProp::model,CuffProp::objectType,
                         CuffProp::objectCheck,CuffProp::collision,CuffProp::erase,carriableCheck,attachedTo,scriptVisible,
                         entityAlpha,carried,usingScenario,0x54F86920946442C7ull /*ATTACH_ENTITY_TO_ENTITY*/})
            if(!vh::runtime.exists(id))return "natives unavailable";
        if(!vh::runtime.spawnObject)return "spawn unavailable";
        if(!outfitNow)return "not in uniform";
        if(storyJasonDressed(owner))return "story Jason";
        if(!exists(owner) || IS_PED_DEAD_OR_DYING(owner,FALSE))return "player unavailable";
        if(riding || !IS_PED_ON_FOOT(owner) || GET_VEHICLE_PED_IS_USING(owner,FALSE).valid())return "not on foot";
        if(requested || custodyBusy())return "busy";
        const unsigned hand=read(0);
        if(hand==unknown || !empty(hand))return "hand not empty";
        if(Escort::heldBy(owner).valid())return "item held";
        if(vh::invoke<bool>(usingScenario,owner,FALSE))return "scenario";
        const int otherSlot=copySlot==2?3:2;
        const unsigned item=read(copySlot),other=read(otherSlot);
        if(item!=copyItem || !pistol(item))return "pistol changed";
        // Test #10 (Jason): the other point read ffffffff with no weapon object on it. That is an empty point.
        if(other==unknown && objectAt(otherSlot))return "other slot unreadable";
        if(other==item)return "duplicate on other slot";
        if(!HAS_PED_GOT_WEAPON(owner,item,0,FALSE))return "not owned";
        if(otherPistolVisible(otherSlot,other))return "other pistol visible";
        const Entity weapon=vh::invoke<Entity>(slotEntity,owner,copySlot);
        if(!(weapon==copySource) || weapon==owner || !exists(weapon))return "object changed";
        if(vh::invoke<Entity>(slotEntity,owner,otherSlot)==weapon)return "duplicate on other slot";
        if(!vh::invoke<bool>(CuffProp::objectType,weapon))return "source not an object";
        if(vh::invoke<bool>(CuffProp::visible,weapon))return "original visible";
        if(!IS_ENTITY_ATTACHED_TO_ENTITY(weapon,owner))return "original detached";
        // Only the stubborn hide: script flag 1 and full alpha (alpha 0 is the game's own fade).
        if(!vh::invoke<bool>(scriptVisible,weapon) || vh::invoke<int>(entityAlpha,weapon)!=255)return "not the stubborn hide";
        if(vh::invoke<bool>(carriableCheck,weapon))return "source carriable";
        const uint64_t model=vh::invoke<uint64_t>(CuffProp::model,weapon);
        if(!model || !vh::invoke<bool>(CuffProp::objectCheck,model))return "model not a plain object";
        sourceModel=model;
        return nullptr;
    }
    // The copy handle must never be the original, a ped, or any weapon object held by the owner or, after a
    // player switch, the current player. Slot reads only on peds that still exist; unverifiable = aliased.
    bool copyAliased() const {
        const Ped active=PLAYER_PED_ID();
        if(copy==copySource || copy==owner || copy==active)return true;
        if(!vh::runtime.exists(slotEntity))return true;
        const Ped holders[2]={owner,active};
        for(int i=0;i<2;++i){
            const Ped holder=holders[i];
            if(!holder.valid() || (i==1 && holder==owner) || !exists(holder))continue;
            for(int point:{0,2,3})if(vh::invoke<Entity>(slotEntity,holder,point)==copy)return true;
        }
        return false;
    }
    // Ours: spawned by us, not aliasing a real weapon or ped, an object of the model verified before the spawn.
    bool copyOurs() const {
        return copy.valid() && copyModel && !copyAliased() && exists(copy) && vh::invoke<bool>(CuffProp::objectType,copy) &&
            vh::invoke<uint64_t>(CuffProp::model,copy)==copyModel;
    }
    // Deletes only our verified copy; anything else is left alone and only logged.
    void dropCopy(const char* why){
        if(copy.valid()){
            char line[112];
            if(copyOurs()){
                vh::invoke<void>(CuffProp::show,copy,FALSE);
                Entity target=copy;vh::invoke<void>(CuffProp::erase,&target);
                sprintf_s(line,"Locker / belt copy removed / %s",why);
            }else sprintf_s(line,"Locker / belt copy gone / %s / nothing deleted",why);
            fleetSample(line);
        }
        copy={};copySource={};copySlot=0;copyItem=0;copyModel=0;copyAt=0;copyBusyUntil=0;
    }
    void makeCopy(ULONGLONG now){
        copyAt=0;
        char line[160];
        uint64_t model=0;
        const char* why=copies>=maxCopies?"copies used":copyBlocked(model);
        if(why && !strcmp(why,"busy") && (!copyBusyUntil || now<copyBusyUntil)){
            copyAt=now+copySettleMs;++copyDefers;
            if(copyBusyUntil)return;
            copyBusyUntil=now+busyWaitMs;
            sprintf_s(line,"Locker / belt copy deferred / busy / slot %d / item %08x / up to %u s",copySlot,copyItem,unsigned(busyWaitMs/1000));
            fleetSample(line);return;
        }
        if(why){
            sprintf_s(line,"Locker / belt copy skipped / %s / slot %d / item %08x",why,copySlot,copyItem);
            fleetSample(line);dropCopy(why);return;
        }
        copyModel=model; // fixed from here on; re-checks only compare against it
        ++copies;
        Object made{};
        if(!vh::runtime.spawnObject(model,position(copySource),&made) || !made.valid()){
            sprintf_s(line,"Locker / belt copy skipped / spawn refused / model %016llx",static_cast<unsigned long long>(model));
            fleetSample(line);dropCopy("spawn refused");return;
        }
        copy=made;
        // The spawn yielded frames: same player, the copy ours, and every source check still holding.
        if(!(PLAYER_PED_ID()==owner)){dropCopy("player changed");return;}
        if(!copyOurs()){dropCopy("copy unverified");return;}
        vh::invoke<void>(CuffProp::show,copy,FALSE);
        vh::invoke<void>(CuffProp::collision,copy,FALSE,FALSE,FALSE);
        if(vh::invoke<bool>(carriableCheck,copy)){dropCopy("copy carriable");return;}
        uint64_t sourceNow=0;
        if(const char* after=copyBlocked(sourceNow)){dropCopy(after);return;}
        if(sourceNow!=copyModel){dropCopy("source model changed");return;}
        // Root of the hidden original, zero offset: the copy takes the holster's own transform.
        ATTACH_ENTITY_TO_ENTITY(copy,copySource,0,{0,0,0,0},{0,0,0,0},FALSE,FALSE,FALSE,FALSE,2);
        if(!IS_ENTITY_ATTACHED_TO_ENTITY(copy,copySource)){dropCopy("attach failed");return;}
        vh::invoke<void>(CuffProp::show,copy,TRUE);
        if(!vh::invoke<bool>(CuffProp::visible,copy)){dropCopy("copy not visible");return;}
        sprintf_s(line,"Locker / belt copy shown / slot %d / item %08x / model %016llx / copy %d of %d",
                  copySlot,copyItem,static_cast<unsigned long long>(model),copies,maxCopies);
        fleetSample(line);
    }
    // Every tick while a copy exists. Any change ends it.
    const char* copyBroken(Ped me,bool duty,bool lockerOutfit){
        if(!duty || !(me==owner))return "off duty";
        if(!(PLAYER_PED_ID()==owner))return "player changed";
        if(!copyOurs())return "copy lost";
        if(!exists(owner) || IS_PED_DEAD_OR_DYING(owner,FALSE))return "player unavailable";
        if(!lockerOutfit)return "uniform off";
        if(storyJasonDressed(owner))return "story Jason";
        if(!IS_PED_ON_FOOT(owner) || GET_VEHICLE_PED_IS_USING(owner,FALSE).valid())return "vehicle";
        if(requested || custodyBusy())return "busy";
        const unsigned hand=read(0);
        if(hand==unknown || !empty(hand))return "hand changed";
        if(read(copySlot)!=copyItem)return "pistol changed";
        const int otherSlot=copySlot==2?3:2;
        if(otherPistolVisible(otherSlot,read(otherSlot)))return "other pistol visible";
        const Entity weapon=vh::invoke<Entity>(slotEntity,owner,copySlot);
        if(!(weapon==copySource) || !exists(weapon))return "object replaced";
        if(vh::invoke<bool>(CuffProp::visible,weapon))return "original visible";
        if(vh::invoke<int>(entityAlpha,weapon)!=255)return "original faded";
        if(!IS_ENTITY_ATTACHED_TO_ENTITY(weapon,owner))return "original detached";
        if(vh::invoke<uint64_t>(CuffProp::model,weapon)!=copyModel)return "source model changed";
        if(!IS_ENTITY_ATTACHED_TO_ENTITY(copy,copySource))return "copy detached";
        return nullptr;
    }
    // The on-foot re-seat: every read fresh. Transient busy states are re-checked at most
    // maxFootReseatDefers times; anything changed or unsafe skips it. Never another slot or item.
    void footReseat(ULONGLONG now){
        const int slot=footReseatSlot;
        const unsigned hand=read(0),item=read(slot);
        const Entity weapon=vh::runtime.exists(slotEntity)?vh::invoke<Entity>(slotEntity,owner,slot):Entity{};
        const bool objectOk=weapon.valid() && !(weapon==owner) && exists(weapon);
        const char* aimWhy=aimBusy(owner);
        // Unreadable carried-item or scenario state counts as busy: no write without it.
        const bool itemHeld=!vh::runtime.exists(carried) || Escort::heldBy(owner).valid();
        const bool inScenario=!vh::runtime.exists(usingScenario) || vh::invoke<bool>(usingScenario,owner,FALSE);
        const bool custodyWork=custodyBusy();
        const char* busyReason=!IS_PED_ON_FOOT(owner) || GET_VEHICLE_PED_IS_USING(owner,FALSE).valid()?"not on foot":
            requested?"drawing":custodyWork?"custody action":hand==unknown?"hand read failed":!empty(hand)?"hand busy":
            aimWhy?aimWhy:itemHeld?"item held":inScenario?"scenario":playerMoveIntent()?"moving":nullptr;
        const char* why=busyReason?busyReason:item!=footReseatItem?"pistol changed":!objectOk || !(weapon==footReseatObject)?"object changed":
            !HAS_PED_GOT_WEAPON(owner,item,0,FALSE)?"not owned":vh::invoke<bool>(CuffProp::visible,weapon)?"already visible":
            beltRecoveries>=maxBeltRecoveries?"recoveries used":!vh::runtime.exists(equip)?"equip unavailable":nullptr;
        if(busyReason && footReseatDefers<maxFootReseatDefers){++footReseatDefers;footReseatAt=now+1000;return;}
        footReseatAt=0;
        char line[112];
        if(why){
            sprintf_s(line,"Locker / belt pistol re-seat on foot skipped / %s",why);
            fleetSample(line);footReseatSlot=0;
            if(objectOk && item==footReseatItem){
                const bool vis=vh::invoke<bool>(CuffProp::visible,weapon);
                watchBelt(weapon,slot,item,now,vis?SeenVisible:SeenHidden);
                if(!vis)queueCopy(weapon,slot,item,now); // the re-seat never ran; the copy re-checks everything itself
            }
            return;
        }
        probe("before foot re-seat",slot,weapon);
        vh::invoke<void>(equip,owner,item,TRUE,slot,FALSE,FALSE,0);
        ++beltRecoveries;footReseatVerifyAt=now+600;
        sprintf_s(line,"Locker / belt pistol re-seat on foot / slot %d / item %08x / recovery %d of %d",slot,item,beltRecoveries,maxBeltRecoveries);
        fleetSample(line);
    }
    // One readback after the re-seat. A replaced object is followed only with the same slot and item.
    void footReseatResult(ULONGLONG now){
        const int slot=footReseatSlot;footReseatSlot=0;footReseatVerifyAt=0;
        const unsigned item=read(slot);
        const Entity weapon=vh::runtime.exists(slotEntity)?vh::invoke<Entity>(slotEntity,owner,slot):Entity{};
        char line[112];
        if(item!=footReseatItem || !weapon.valid() || weapon==owner || !exists(weapon)){
            sprintf_s(line,"Locker / belt pistol re-seat on foot / result / pistol %d / object 0",int(item==footReseatItem));
            fleetSample(line);
            if(item==footReseatItem)watchBelt({},slot,item,now,SeenUnknown);
            return;
        }
        const bool vis=vh::invoke<bool>(CuffProp::visible,weapon);
        sprintf_s(line,"Locker / belt pistol re-seat on foot / result / same object %d / visible %d",int(weapon==footReseatObject),int(vis));
        fleetSample(line);
        watchBelt(weapon,slot,item,now,vis?SeenVisible:SeenHidden);
        if(!vis)queueCopy(weapon,slot,item,now);
    }
    // One watch period, hand already confirmed empty.
    void watchTick(ULONGLONG now){
        const int slot=beltWatchSlot;
        const unsigned item=read(slot);
        const Entity weapon=vh::runtime.exists(slotEntity)?vh::invoke<Entity>(slotEntity,owner,slot):Entity{};
        const bool objectOk=weapon.valid() && !(weapon==owner) && exists(weapon);
        if(item!=unknown && item!=beltWatchItem){
            probe("watch changed",slot,beltWatch);stopWatch(); // moved or another pistol: the next put-away re-arms it
            return;
        }
        if(item==unknown || !objectOk){
            // A brief unreadable item or object no longer ends the watch; three in a row do.
            if(++beltWatchMisses>=maxWatchMisses){
                probe("watch changed",slot,beltWatch);
                fleetSample("Locker / belt watch ended / unreadable 3 periods");stopWatch();
            }
            return;
        }
        beltWatchMisses=0;
        if(!(weapon==beltWatch)){
            // Same slot and item, freshly read: follow the new object.
            if(beltWatch.valid()){
                probe("watch changed",slot,beltWatch);
                char moved[80];sprintf_s(moved,"Locker / belt watch / following replaced object / slot %d",slot);
                fleetSample(moved);
            }
            // A different object starts unknown: if it is hidden it gets the bounded recovery, even after
            // the old one was known hidden. footReseatUsed is kept, so no second re-seat this episode.
            beltWatch=weapon;beltWatchSeen=SeenUnknown;watchFaded=false;
        }
        if(vh::invoke<bool>(CuffProp::visible,weapon)){
            if(beltWatchSeen==SeenHidden){
                char back[64];sprintf_s(back,"Locker / belt pistol visible again / slot %d",slot);fleetSample(back);
            }
            beltWatchSeen=SeenVisible;footReseatUsed=false;
            return;
        }
        if(beltWatchSeen==SeenHidden){
            // Known hidden after its recovery: no repeat. A game fade (alpha 0) spent nothing, though, and Test 9's
            // ES9 read alpha 255 / visible 0 after one: once alpha reads back exactly 255 with the same object still
            // hidden, that is a new hidden episode, handled once like any other. Alpha unreadable or mid-fade: wait.
            if(!watchFaded || !vh::runtime.exists(entityAlpha) || vh::invoke<int>(entityAlpha,weapon)!=255)return;
            watchFaded=false;
            slots("fade ended still hidden, since fade",fadedAt && now>=fadedAt?now-fadedAt:0);
            beltWatchSeen=SeenUnknown;
        }
        if(fadedByGame(weapon)){
            char fadeLine[96];sprintf_s(fadeLine,"Locker / belt pistol faded by game / alpha 0 / item %08x / slot %d / not shown",item,slot);
            fleetSample(fadeLine);beltWatchSeen=SeenHidden;watchFaded=true;fadedAt=now;return;
        }
        probe("watch hidden",slot,weapon);
        char lost[96];
        if(beltRecoveries<maxBeltRecoveries){
            sprintf_s(lost,"Locker / belt pistol %s on foot / recovery %d of %d",beltWatchSeen==SeenVisible?"lost":"found hidden",
                      ++beltRecoveries,maxBeltRecoveries);
            beltSlot=slot;beltAt=now;beltFromExit=false;
        }else{
            sprintf_s(lost,"Locker / belt pistol lost on foot / %d recoveries used",maxBeltRecoveries);
            queueCopy(weapon,slot,item,now);
        }
        fleetSample(lost);stopWatch();
    }
    // A weapon object on that point, or unverifiable (true). Only a confirmed absent object lets an unreadable point
    // count as empty: Test #10 read ffffffff for Jason's empty slot 3 (object absent), every time.
    bool objectAt(int slot) const {
        if(!vh::runtime.exists(slotEntity))return true;
        const Entity onPoint=vh::invoke<Entity>(slotEntity,owner,slot);
        return onPoint.valid() && !(onPoint==owner) && exists(onPoint);
    }
    unsigned settled(int slot,unsigned item) const {return item==unknown && !objectAt(slot)?0u:item;}
    // _GET_PED_CURRENT_HELD_WEAPON (guide-only, Native-reference.csv:6435), CopHolster's selection signal. Logged and
    // compared for a change only, never a reason to refuse. ffffffff = unavailable.
    static constexpr uint64_t heldWeapon=0xA8FED2547BDA3A0Full;
    unsigned selected() const {return vh::runtime.exists(heldWeapon)?vh::invoke<unsigned>(heldWeapon,owner):unknown;}
    // Holster key only. CopHolster passes FALSE as the final flag. When the TRUE hand read fails, the FALSE read is used
    // only if the hand's own weapon object agrees: unarmed with no object, or a pistol with one. Anything else: unknown.
    unsigned handRead(bool* viaFalse=nullptr) const {
        if(viaFalse)*viaFalse=false;
        const unsigned hand=read(0);
        if(hand!=unknown || !vh::runtime.exists(slotEntity))return hand;
        uint64_t alt=~0ull;
        if(!vh::invoke<bool>(readSlot,owner,&alt,0,FALSE) || alt==~0ull)return unknown;
        const unsigned item=unsigned(alt);
        const bool held=objectAt(0);
        if(!(empty(item) && !held) && !(pistol(item) && held))return unknown;
        if(viaFalse)*viaFalse=true;
        return item;
    }
    // ---- Test #11: CopHolster 0.6.0's ride/exit belt restore, FFR's actual duty outfit only (update's `police`) ----
    // In the vehicle: the remembered right stow's own attached object, re-read every 100 ms poll, shown if hidden at full
    // alpha (a fade is the game's) and with an empty hand. No equip, nothing given. Every ride re-arms the exit from a verified
    // stow unless fresh reads contradict it (armRide). On that exit: the same owned pistol to the hand and
    // _HIDE_PED_WEAPONS(ped,0,TRUE) in the same tick, then at +200 ms the slot and hand are confirmed before the existing
    // exit visibility check (show, 600 ms readback, sustain, copy fallback) runs.
    bool policeNow=false,gearNow=false; // update(): on FFR's duty outfit; radio or tablet up
    bool restoreArmed=false;            // this ride began with a remembered right stow and empty hand
    unsigned restoreItem=0,restoreSel=0,armSel=0;
    int restoreDefers=0,rideShows=0;
    int restoreReads=0; // re-reads of the restore's result while the game's own stow is still settling
    ULONGLONG restoreAt=0,restoreCheckAt=0,rideShowAt=0,restoreUntil=0;
    static constexpr int maxRideShows=3; // shows per ride, 1 s apart
    // Test 10: a tackle and arrest held the exit ~16 s. A busy exit (and a busy copy) waits up to this long in total,
    // re-checked silently, then gets one fully re-validated attempt; nothing is written while busy.
    static constexpr ULONGLONG busyWaitMs=30000;
    // The guide-only selection signal counts as changed only between two real readings (not 0 or unavailable).
    static bool selectionChanged(unsigned was,unsigned seen){return was && seen && was!=unknown && seen!=unknown && was!=seen;}
    void restoreStop(const char* why){
        char line[112];
        sprintf_s(line,"Locker / exit restore / cancelled / %s / item %08x",why,restoreItem);
        fleetSample(line);
        restoreAt=restoreCheckAt=0;
    }
    // 0.7.8 keeps a confirmed stow across a missing slot/object while boarding.
    // A different pistol or a draw invalidates the trip. Ownership is checked at exit.
    void armRide(){
        restoreArmed=false;
        if(!policeNow || stowSlot!=2 || !pistol(stowItem))return;
        const unsigned hand=read(0),s2=read(2),s3=settled(3,read(3));
        const bool missing=empty(s2) || s2==unknown;
        const char* why=requested || manual!=Manual::None?"clip active":hand==unknown?"hand unreadable":!empty(hand)?"hand busy":
            !missing && s2!=stowItem?"not at right belt":s3==unknown?"slot 3 unreadable with object":
            s3==stowItem?"also at slot 3":nullptr;
        armSel=selected();
        restoreArmed=!why;
        char line[160];
        sprintf_s(line,"Locker / ride belt / restore %s / item %08x / hand %08x / slot 3 %08x / selected %08x",
                  why?why:"armed",stowItem,hand,s3,armSel);
        fleetSample(line);
    }
    void rideMonitor(ULONGLONG now){
        if(!policeNow || stowSlot!=2 || !pistol(stowItem) || rideShows>=maxRideShows || now<rideShowAt)return;
        for(uint64_t id:{readSlot,slotEntity,CuffProp::visible,CuffProp::show,entityAlpha,attachedTo})
            if(!vh::runtime.exists(id))return;
        const Entity weapon=vh::invoke<Entity>(slotEntity,owner,2);
        if(!weapon.valid() || weapon==owner || !exists(weapon) || vh::invoke<bool>(CuffProp::visible,weapon))return;
        const unsigned rideHand=read(0);
        if(rideHand==unknown || !empty(rideHand))return; // never a belt pistol shown beside one in hand
        if(read(2)!=stowItem || read(3)==stowItem || !vh::invoke<bool>(attachedTo,weapon,owner) ||
           vh::invoke<int>(entityAlpha,weapon)!=255 || !HAS_PED_GOT_WEAPON(owner,stowItem,0,FALSE))return;
        vh::invoke<void>(CuffProp::show,weapon,TRUE);
        ++rideShows;rideShowAt=now+1000;
        char line[128];
        sprintf_s(line,"Locker / ride belt / slot 2 hidden / item %08x / shown / now visible %d / %d of %d",
                  stowItem,int(vh::invoke<bool>(CuffProp::visible,weapon)),rideShows,maxRideShows);
        fleetSample(line);
    }
    void exitRestore(ULONGLONG now){
        restoreAt=0;
        const char* aimWhy=aimBusy(owner);
        const bool itemHeld=!vh::runtime.exists(carried) || Escort::heldBy(owner).valid();
        const bool inScenario=!vh::runtime.exists(usingScenario) || vh::invoke<bool>(usingScenario,owner,FALSE);
        const char* busyReason=requested?"drawing":manual!=Manual::None?"holster key":custodyBusy()?"custody action":
            gearNow?"radio or tablet":aimWhy?aimWhy:itemHeld?"item held":inScenario?"scenario":nullptr;
        const bool onFoot=IS_PED_ON_FOOT(owner) && !GET_VEHICLE_PED_IS_USING(owner,FALSE).valid();
        char line[160];
        // An arrest, aim or held item at the exit waits (up to busyWaitMs in total) instead of being written through.
        if(onFoot && busyReason && now<restoreUntil){
            if(!restoreDefers++){
                sprintf_s(line,"Locker / exit restore / waiting / %s / item %08x / up to %u s",busyReason,restoreItem,unsigned(busyWaitMs/1000));
                fleetSample(line);
            }
            restoreAt=now+500;return;
        }
        // Every read fresh for the one attempt (after any wait): hand, both points, the slot object, ownership, selection.
        // Both points as refreshHolster read them: unreadable with no object there is empty (Jason, Test #10), else every
        // such exit is refused. Unreadable with an object stays unknown and refuses.
        const unsigned hand=read(0),right=settled(2,read(2)),left=settled(3,read(3)),sel=selected();
        const Entity weapon=vh::runtime.exists(slotEntity)?vh::invoke<Entity>(slotEntity,owner,2):Entity{};
        const bool attached=weapon.valid() && !(weapon==owner) && exists(weapon) && vh::runtime.exists(attachedTo) &&
            vh::invoke<bool>(attachedTo,weapon,owner);
        const char* why=!onFoot?"not on foot":busyReason?busyReason:hand==unknown?"hand unreadable":!empty(hand)?"hand busy":
            right!=restoreItem && !(empty(right) && empty(left))?"not at right belt":
            left==restoreItem || left==unknown?"other slot changed":weapon.valid() && !attached?"object not attached":
            selectionChanged(armSel,sel)?"selection changed":!HAS_PED_GOT_WEAPON(owner,restoreItem,0,FALSE)?"not owned":
            !vh::runtime.exists(equip) || !vh::runtime.exists(hideWeapons)?"unavailable":nullptr;
        if(why){
            sprintf_s(line,"Locker / exit restore / skipped / %s / item %08x / %d deferrals",why,restoreItem,restoreDefers);
            fleetSample(line);
            // No write of ours: the existing bounded check (with its on-foot re-seat and copy fallback) takes over.
            if(onFoot && right==restoreItem && hand!=unknown && empty(hand)){beltSlot=2;beltAt=now;beltFromExit=false;}
            return;
        }
        slots("exit restore before writes, since exit",exitAt && now>=exitAt?now-exitAt:0);
        vh::invoke<void>(equip,owner,restoreItem,TRUE,0,FALSE,FALSE,0);
        vh::invoke<void>(hideWeapons,owner,0,TRUE);
        restoreSel=selected();restoreCheckAt=now+200;restoreReads=0;
        sprintf_s(line,"Locker / exit restore / equip and hide / item %08x / selected %08x / %d deferrals",restoreItem,restoreSel,restoreDefers);
        fleetSample(line);
    }
    void restoreResult(ULONGLONG now){
        restoreCheckAt=0;
        const unsigned hand=read(0),right=read(2),sel=selected();
        const Entity weapon=vh::runtime.exists(slotEntity)?vh::invoke<Entity>(slotEntity,owner,2):Entity{};
        const bool objectOk=weapon.valid() && !(weapon==owner) && exists(weapon);
        const int vis=objectOk && vh::runtime.exists(CuffProp::visible)?int(vh::invoke<bool>(CuffProp::visible,weapon)):-1;
        const bool onFoot=IS_PED_ON_FOOT(owner) && !GET_VEHICLE_PED_IS_USING(owner,FALSE).valid();
        // The read races the game's own stow, as after a put-away (Test 6), and the hand can be unreadable for the length
        // of a switch (Test #4). The same two re-reads, 400 ms apart; read-only. A held item or another pistol ends it.
        const bool settling=onFoot && !selectionChanged(restoreSel,sel) &&
            (hand==unknown || (empty(hand) && (right==unknown || empty(right))));
        if(settling && restoreReads<2){++restoreReads;restoreCheckAt=now+400;return;}
        const char* why=!onFoot?"not on foot":
            hand==unknown?"hand unreadable":!empty(hand)?"hand not empty":
            selectionChanged(restoreSel,sel)?"selection changed":right!=restoreItem?"not at right belt":nullptr;
        char line[200];
        sprintf_s(line,"Locker / exit restore / +%d ms / hand %08x / slot 2 %08x / object %d / visible %d / selected %08x / %s",
                  200+400*restoreReads,hand,right,int(objectOk),vis,sel,why?why:"confirmed");
        fleetSample(line);
        // Visibility is requested and read back separately, by the existing exit check. The restore was this exit's write.
        if(!why){beltSlot=2;beltAt=now;beltFromExit=true;}
    }
    // Test #10: every refused press logs once (capped) each point's read with both final flags and its object.
    static constexpr int maxReadLines=6;
    int readLines=0;
    void readsLine(){
        if(readLines>=maxReadLines || !vh::runtime.exists(readSlot))return;
        ++readLines;
        char readPart[3][64];
        const int readPoint[3]={0,2,3};
        for(int i=0;i<3;++i){
            uint64_t withTrue=~0ull,withFalse=~0ull;
            const bool okTrue=vh::invoke<bool>(readSlot,owner,&withTrue,readPoint[i],TRUE);
            const bool okFalse=vh::invoke<bool>(readSlot,owner,&withFalse,readPoint[i],FALSE);
            sprintf_s(readPart[i],"T%d %08x F%d %08x object %d",int(okTrue),unsigned(withTrue),int(okFalse),unsigned(withFalse),
                      int(objectAt(readPoint[i])));
        }
        char line[256];
        sprintf_s(line,"Locker / holster key reads / hand %s / slot 2 %s / slot 3 %s / selected %08x",readPart[0],readPart[1],readPart[2],selected());
        fleetSample(line);
    }
    // ---- Holster key (INPUT_TOGGLE_HOLSTER) on FFR's duty outfit (patrol.cpp: station police ped, Jason/Lucia dressed) ----
    // Reference: CopHolster 0.5.0 (police peds, VISE 1.0.2.1), read locally, nothing copied. joaat("INPUT_TOGGLE_HOLSTER")
    // =b238fe0b (Script-enum-lists.csv:9302). IS_CONTROL_JUST_PRESSED / DISABLE_CONTROL_ACTION (pad 0) are
    // verified-high (Native-reference.csv:505, :127). The same two FFR clips, walkable layout: 0x10 start phase,
    // 0x14 1.25, 0x18 1.f, 0x1c transfer filter 72bc0f25 (CopHolster 0.7.8), 0x20/0x24 blends, flags 48, 0x40 1, 0x50 -1.f. One transfer:
    // draw SET_CURRENT_PED_WEAPON(ped,item,TRUE,0) at phase .30 or 360 ms; put _HIDE_PED_WEAPONS(ped,0,TRUE)
    // at phase .60 or 300 ms. No secondary-task clear, action mode or replay. Anything unsure goes to the game.
    static constexpr unsigned toggleHolster=0xB238FE0Bu,manualFilter=0xA2D3A818u;
    static constexpr uint64_t justPressed=0xE224B6D0A7FBE8EFull,disableControl=0xF863094301664992ull,
        hideWeapons=0x21C39C1303337791ull;
    static constexpr float manualMaxSpeed=12.f;
    enum class Manual {None,Draw,Put};
    Manual manual=Manual::None,manualOwn=Manual::None; // the clip playing; our last transfer (for watchHand)
    unsigned manualItem=0,manualOwnItem=0,manualRight=0; // manualRight: last pistol we drew from belt slot 2
    int manualFrom=2; // the belt slot a draw takes the pistol from
    unsigned manualKeep=0; // put beside another pistol: that pistol at slot 2, re-read before the transfer and after
    ULONGLONG manualAt=0,manualReadAt=0,manualLoadAt=0;
    bool manualMoved=false,manualLoaded=false;
    int manualLines=0;
    static constexpr int maxManualLines=48;
    struct ManualSpec {unsigned key;float from,fadeIn;int ms;float atPhase;unsigned atMs;const char* name;};
    // quick: a draw from the ready stance (hand already at the holster), from phase .22, transfer at .30 or 120 ms.
    static ManualSpec specFor(Manual m,bool quick=false){
        if(m==Manual::Put)return {holsterDict,.33f,.01f,850,.60f,300,"put"};
        return quick?ManualSpec{dict,.22f,.01f,560,.30f,120,"quick draw"}:ManualSpec{dict,0.f,.08f,720,.30f,360,"draw"};
    }
    bool manualQuick=false; // the playing draw started from the ready stance
    // ---- Ready stance (hand by the holster, toggled by the radio's QuickReady key, default Z) ----
    // Behaviour adapted with permission from CopHolster 0.7.5 by DutchxArms; this is FFR's own code. Game arrest idle
    // 587b440d/71c21326 looped (flags 49, secondary 1); walking swaps the filter to rightarm_nospine 72bc0f25 so the
    // game's own locomotion drives the body, standing uses a2d3a818. Pose only: no equip, hide or inventory change.
    // ReadyContact (INI [Holster], experimental): standing holds the draw clip at .22 instead, never while walking.
    static constexpr unsigned readyDict=0x587B440Du,readyClip=0x71C21326u,walkFilter=0x72BC0F25u;
    static constexpr float readyMoveSpeed=.18f,readyMaxSpeed=2.8f,contactPhase=.22f;
    static constexpr ULONGLONG readyHoldMs=120,readyConfirmMs=800,readyCheckMs=100;
    static inline bool readyContact=false;
    enum class Ready {None,Loading,Starting,On};
    Ready ready=Ready::None;
    bool readyRequest=false,readyWalk=false,readyContactNow=false,readyLoaded=false;
    ULONGLONG readyAt=0,readyPlayAt=0,readyMoveAt=0,readyCheckAt=0;
    unsigned readySelected=0;
    int readyLines=0;
    static constexpr int maxReadyLines=40;
    void readyNote(const char* text){if(readyLines<maxReadyLines){++readyLines;fleetSample(text);}}
    unsigned readyKey() const {return readyContactNow?dict:readyDict;}
    unsigned readyClipNow() const {return readyContactNow?clip:readyClip;}
    static bool readySprint(Ped p){return vh::runtime.exists(Tackle::sprinting) && vh::invoke<bool>(Tackle::sprinting,p);}
    // Stops only our own pose clip, on the ped it was played on.
    bool readyOut=false; // a pose clip of ours was submitted
    void readyStopClip(){
        // Without a playing check, as GearVisual::release: a pose submitted but not yet confirmed could still start, and it loops forever.
        if(!std::exchange(readyOut,false) || !exists(owner) || IS_ENTITY_DEAD(owner))return;
        vh::invoke<void>(CustodyClips::stop,owner,readyKey(),readyClipNow(),.15f);
    }
    void readyEnd(const char* why,ULONGLONG now){
        if(ready==Ready::None)return;
        readyStopClip();
        char line[112];
        sprintf_s(line,"Locker / ready / ended / %s / +%u ms",why,unsigned(now-readyAt));
        readyNote(line);
        ready=Ready::None;readyWalk=false;readyContactNow=false;
    }
    // Moving: speed above .18 m/s or movement input; held 120 ms after stopping so the layout doesn't flicker.
    bool readyMoving(Ped me,ULONGLONG now){
        if(GET_ENTITY_SPEED(me)>readyMoveSpeed || playerMoveIntent())readyMoveAt=now;
        return readyMoveAt && now-readyMoveAt<readyHoldMs;
    }
    void readyPlay(Ped me,bool walk,ULONGLONG now){
        readyStopClip(); // the previous layout, if any
        readyWalk=walk;
        readyContactNow=readyContact && !walk && vh::invoke<bool>(CustodyClips::ready,dict);
        const float from=readyContactNow?contactPhase:0.f;
        CustodyClips::Params p;
        p.dict=readyKey();
        p.clip=readyClipNow();
        p.duration=-1;
        std::memcpy(&p.field10,&from,sizeof(from));
        p.field14=readyContactNow?0.f:1.f; // contact holds its phase
        p.rate=1.f;
        p.field1c=walk?walkFilter:manualFilter;
        p.fadeIn=.12f;
        p.fadeOut=.15f;
        p.flags=49;
        p.secondary=1;
        p.field50=-1.f;
        vh::invoke<void>(CustodyClips::play,me,&p);
        readyOut=true;readyPlayAt=now;
    }
    const char* readyRefusal(Ped me,bool gearBusy) const {
        if(!me.valid() || !exists(me) || IS_PED_DEAD_OR_DYING(me,FALSE))return "player unavailable";
        for(auto id:{readSlot,CustodyClips::valid,CustodyClips::load,CustodyClips::ready,CustodyClips::play,
                     CustodyClips::playing,CustodyClips::stop})
            if(!vh::runtime.exists(id))return "unavailable";
        if(manual!=Manual::None)return "own clip active";
        if(const char* why=manualRefusal(me,gearBusy))return why;
        if(GET_ENTITY_SPEED(me)>readyMaxSpeed || readySprint(me))return "sprint";
        return nullptr;
    }
    void readyStart(Ped me,ULONGLONG now,bool gearBusy){
        char line[128];
        const char* why=readyRefusal(me,gearBusy);
        if(!why){
            const unsigned hand=handRead();
            why=hand==unknown?"hand unreadable":!empty(hand)?"hand not empty":
                !vh::invoke<bool>(CustodyClips::valid,readyDict)?"dictionary unavailable":nullptr;
        }
        if(why){sprintf_s(line,"Locker / ready / refused / %s",why);readyNote(line);return;}
        readySelected=selected();
        readyAt=now;readyMoveAt=0;readyCheckAt=now+readyCheckMs;
        if(!vh::invoke<bool>(CustodyClips::ready,readyDict)){
            vh::invoke<void>(CustodyClips::load,readyDict);
            readyLoaded=true;readyPlayAt=now;ready=Ready::Loading;
            readyNote("Locker / ready / streaming");
            return;
        }
        ready=Ready::Starting;
        readyPlay(me,readyMoving(me,now),now);
        sprintf_s(line,"Locker / ready / on / %s / selected %08x",readyWalk?"walking":readyContactNow?"contact":"standing",readySelected);
        readyNote(line);
    }
    // Every frame while the stance is wanted: cancels first, then streaming, confirmation and the layout.
    void readyTick(Ped me,ULONGLONG now,bool gearBusy){
        const char* why=nullptr;
        if(!exists(me) || IS_PED_DEAD_OR_DYING(me,FALSE))why="player unavailable";
        else if(!IS_PED_ON_FOOT(me) || GET_VEHICLE_PED_IS_USING(me,FALSE).valid())why="vehicle";
        else if(Escort::falling(me))why="ragdoll";
        else if(custodyBusy())why="custody or tackle";
        else if(requested)why="armory draw";
        else if(gearBusy)why="radio or tablet";
        else if(vh::runtime.exists(carried) && Escort::heldBy(me).valid())why="held item";
        else if(vh::runtime.exists(usingScenario) && vh::invoke<bool>(usingScenario,me,FALSE))why="scenario";
        else if(GET_ENTITY_SPEED(me)>readyMaxSpeed || readySprint(me))why="sprint";
        else if(const char* aim=aimBusy(me))why=aim;
        if(!why && now>=readyCheckAt){
            // Weapon switch: a confirmed item in hand, or a changed selection between two real readings.
            readyCheckAt=now+readyCheckMs;
            const unsigned hand=read(0),sel=selected();
            if(hand!=unknown && !empty(hand))why="weapon in hand";
            else if(sel!=unknown && readySelected!=unknown && sel!=readySelected)why="weapon selection";
        }
        if(why){readyEnd(why,now);return;}
        char line[112];
        if(ready==Ready::Loading){
            if(vh::invoke<bool>(CustodyClips::ready,readyDict)){
                ready=Ready::Starting;
                readyPlay(me,readyMoving(me,now),now);
                sprintf_s(line,"Locker / ready / on / %s / streamed +%u ms",readyWalk?"walking":readyContactNow?"contact":"standing",
                          unsigned(now-readyAt));
                readyNote(line);
            }else if(now-readyAt>=readyConfirmMs)readyEnd("dictionary not ready",now);
            return;
        }
        if(!vh::invoke<bool>(CustodyClips::playing,me,readyKey(),readyClipNow(),1)){
            // Bounded: one wait per play, never a replay of a clip the game ended.
            if(now-readyPlayAt>=readyConfirmMs)readyEnd(ready==Ready::Starting?"not confirmed":"clip ended",now);
            return;
        }
        if(ready==Ready::Starting){
            ready=Ready::On;
            sprintf_s(line,"Locker / ready / playing / +%u ms",unsigned(now-readyPlayAt));
            readyNote(line);
        }
        const bool walk=readyMoving(me,now);
        if(walk==readyWalk)return;
        readyPlay(me,walk,now);
        sprintf_s(line,"Locker / ready / %s",walk?"walking":readyContactNow?"standing / contact":"standing");
        readyNote(line);
    }
    void manualNote(const char* text){
        if(manualLines>=maxManualLines)return;
        ++manualLines;
        fleetSample(text);
    }
    // Drop what we preloaded (any owner); a dictionary the Armory clip is using stays with it.
    void manualUnload(){
        if(readyLoaded && ready==Ready::None){
            readyLoaded=false;
            if(vh::runtime.exists(CustodyClips::drop))vh::invoke<void>(CustodyClips::drop,readyDict);
        }
        if(!manualLoaded)return;
        manualLoaded=false;
        manualLoadAt=0; // eligible again: preload at once
        if(!vh::runtime.exists(CustodyClips::drop))return;
        for(unsigned key:{dict,holsterDict})
            if(!(requested && activeDict==key))vh::invoke<void>(CustodyClips::drop,key);
    }
    // Ends our clip (stops it if still playing on a live owner). why==nullptr: no log line.
    void manualStop(const char* why,ULONGLONG now){
        if(manual==Manual::None)return;
        const auto s=specFor(manual,manualQuick);
        if(exists(owner) && !IS_ENTITY_DEAD(owner) && vh::runtime.exists(CustodyClips::playing) &&
           vh::invoke<bool>(CustodyClips::playing,owner,s.key,clip,1))
            vh::invoke<void>(CustodyClips::stop,owner,s.key,clip,.0625f);
        if(why){
            char line[160];
            sprintf_s(line,"Locker / holster key / %s / aborted +%u ms / %s / %s",s.name,unsigned(now-manualAt),why,
                      manualMoved?"after transfer":"no transfer");
            manualNote(line);
        }
        manual=Manual::None;manualReadAt=0;
    }
    // Why the key goes to the game; nullptr: ours to animate.
    const char* manualRefusal(Ped me,bool gearBusy) const {
        if(riding || !IS_PED_ON_FOOT(me) || GET_VEHICLE_PED_IS_USING(me,FALSE).valid())return "not on foot";
        if(Escort::falling(me))return "ragdoll";
        if(requested)return "armory draw";
        if(custodyBusy())return "custody or tackle";
        if(gearBusy)return "radio or tablet";
        if(vh::runtime.exists(carried) && Escort::heldBy(me).valid())return "held item";
        if(vh::runtime.exists(usingScenario) && vh::invoke<bool>(usingScenario,me,FALSE))return "scenario";
        if(GET_ENTITY_SPEED(me)>manualMaxSpeed)return "too fast";
        if(const char* why=aimBusy(me))return why;
        // A pending exit read or delayed restore would fire mid-transfer: the game takes the key until it has run.
        if(shownWeapon.valid() || footReseatSlot || beltSlot || reseated || missingSlot || exitRetryAt)return "belt recovery";
        return nullptr;
    }
    void manualPress(Ped me,ULONGLONG now,bool gearBusy){
        char line[200];
        auto pass=[&](const char* why){
            sprintf_s(line,"Locker / holster key / %llu / passed to game / %s",now,why);
            manualNote(line);
        };
        // manualFrame runs ahead of update()'s existence check: no reads or control writes on a missing or dead player.
        if(!me.valid() || !exists(me) || IS_PED_DEAD_OR_DYING(me,FALSE)){pass("player unavailable");return;}
        for(auto id:{disableControl,hideWeapons,equip,readSlot,progress,CustodyClips::ready,CustodyClips::play,
                     CustodyClips::playing,CustodyClips::stop})
            if(!vh::runtime.exists(id)){pass("unavailable");return;}
        // A press during the exit restore is the player's input: the restore stops and the game takes the key.
        if(restoreAt || restoreCheckAt){restoreStop("holster key");pass("belt recovery");return;}
        if(const char* why=manualRefusal(me,gearBusy)){pass(why);return;}
        // Test #10: all nine station-ped presses read some point unreadable. A point reading ffffffff with no weapon
        // object is empty; with an object it stays unknown and refuses. The hand must read. Refusals log every read.
        bool handViaFalse=false;
        const unsigned hand=handRead(&handViaFalse),s2=settled(2,read(2)),s3=settled(3,read(3));
        auto refuse=[&](const char* why){pass(why);readsLine();};
        if(hand==unknown){refuse("hand unreadable");return;}
        if(handViaFalse){
            sprintf_s(line,"Locker / holster key / %llu / hand read with FALSE / %08x / object %d",now,hand,int(objectAt(0)));
            manualNote(line);
        }
        if(s2==unknown){refuse("slot 2 unreadable with object");return;}
        Manual want=Manual::None;
        unsigned item=0,keep=0;
        const char* basis="right belt";
        if(empty(hand)){
            // Right belt (slot 2) only; a slot 3 pistol, or two pistols with no stow evidence, stay the game's.
            if(s3==unknown){refuse("slot 3 unreadable with object");return;}
            bool ambiguous=false;
            const int from=drawSlot(s2,s3,ambiguous);
            // the pistol is put away at the hip but drawn from the waistband. With the stun gun at slot 2 the
            // game stows the pistol at slot 3 after our own put-away, and every draw was refused here ("no pistol on right
            // belt", slot 3 5875b5dc, log 23 Dec) and played by the game. Slot 3 alone, beside something that is not a
            // pistol, is now drawn with the same clip. Two pistols without stow evidence stay the game's.
            if(!from){refuse(ambiguous?"two belt pistols":"no pistol on right belt");return;}
            want=Manual::Draw;
            item=from==2?s2:s3;manualFrom=from;
            if(from==3)basis="belt slot 3";
        }else if(pistol(hand)){
            // Test #11 (CopHolster 0.6.0): a verified pistol in hand on FFR's duty outfit (police or dressed story ped) goes
            // to the right hip. Refused when this one reads at slot 3, or another pistol holds the right point and slot 3 isn't free.
            if(s3==hand){refuse("pistol also at slot 3");return;}
            if(pistol(s2) && s2!=hand){
                // Test 1 (Jason, 21:57:23): ES9 at slot 2, the service pistol in hand, slot 3 empty: the game's own put-away
                // stowed it with the ES9 kept. Same clip and transfer when slot 3 reads empty. The game places the pistol; no
                // slot is written. Both points are re-read before the transfer and read back after; the put-away check confirms.
                if(s3==unknown || !empty(s3)){refuse("right belt occupied / slot 3 not free");return;}
                keep=s2;basis="beside right belt";
            }else basis=(stowSlot==2 && stowItem==hand) || manualRight==hand || s2==hand?"right history":"duty outfit";
            want=Manual::Put;
            item=hand;
        }else{refuse("hand not a sidearm");return;}
        // From a confirmed ready stance the hand is already at the holster: the shorter draw (CopHolster 0.7.5).
        const bool quick=want==Manual::Draw && ready==Ready::On;
        const auto s=specFor(want,quick);
        if(!vh::invoke<bool>(CustodyClips::ready,s.key)){pass("dictionary not ready");return;}
        vh::invoke<void>(disableControl,0,toggleHolster,TRUE); // this frame, before the clip
        if(ready!=Ready::None)readyEnd(quick?"quick draw":"holster key",now); // our pose gives way before the draw plays
        CustodyClips::Params p;
        p.dict=s.key;
        p.clip=clip;
        p.duration=s.ms;
        std::memcpy(&p.field10,&s.from,sizeof(s.from)); // 0x10 start phase, as tackle passes it
        p.field14=1.25f;                                 // 0x14 per the reference; 0x18 (named rate) stays 1
        p.rate=1.f;
        p.field1c=walkFilter; // Right arm only. Keep leg locomotion during both transfers.
        p.fadeIn=s.fadeIn;
        p.fadeOut=.15f;
        p.flags=48;
        p.secondary=1;
        p.field50=-1.f;
        vh::invoke<void>(CustodyClips::play,me,&p);
        manual=want;
        manualQuick=quick;
        manualItem=item;
        manualKeep=keep;
        manualAt=now;
        manualMoved=false;
        manualReadAt=0;
        sprintf_s(line,"Locker / holster key / %llu / %s / played / item %08x / slot 2 %08x / slot 3 %08x / %s / selected %08x",
                  now,s.name,item,s2,s3,basis,selected());
        manualNote(line);
    }
    void manualTick(Ped me,ULONGLONG now,bool gearBusy){
        const auto s=specFor(manual,manualQuick);
        const unsigned age=unsigned(now-manualAt);
        const char* why=nullptr;
        if(!exists(me) || IS_PED_DEAD_OR_DYING(me,FALSE))why="player unavailable";
        else if(!IS_PED_ON_FOOT(me) || GET_VEHICLE_PED_IS_USING(me,FALSE).valid())why="vehicle";
        else if(Escort::falling(me))why="ragdoll";
        else if(custodyBusy())why="custody or tackle";
        else if(requested)why="armory draw";
        else if(!manualMoved){
            if(const char* manualAimReason=aimBusy(me))why=manualAimReason;
            else if(gearBusy)why="radio or tablet";
        }
        if(why){manualStop(why,now);return;}
        char line[160];
        if(!manualMoved){
            // Before the one transfer: the hand must still be exactly what the press saw.
            const unsigned hand=handRead();
            if(hand==unknown){manualStop("hand unreadable",now);return;}
            if(manual==Manual::Draw && !empty(hand)){manualStop(hand==manualItem?"game drew first":"hand changed",now);return;}
            if(manual==Manual::Put && hand!=manualItem){manualStop(empty(hand)?"game put away first":"hand changed",now);return;}
            const float phase=vh::invoke<bool>(CustodyClips::playing,me,s.key,clip,1)?vh::invoke<float>(progress,me,s.key,clip):-1.f;
            if(phase<s.atPhase && age<s.atMs)return;
            if(manual==Manual::Draw){
                if(read(manualFrom)!=manualItem){manualStop("belt slot changed",now);return;}
                vh::invoke<void>(equip,me,manualItem,TRUE,0,FALSE,FALSE,0);
                if(manualFrom==2)manualRight=manualItem;
            }else{
                if(manualKeep){
                    // Beside another pistol: it must still be at slot 2 and slot 3 still empty, or nothing moves.
                    const unsigned keep2=read(2),free3=settled(3,read(3));
                    if(keep2!=manualKeep || free3==unknown || !empty(free3)){manualStop("belt changed before transfer",now);return;}
                }
                vh::invoke<void>(hideWeapons,me,0,TRUE);
            }
            manualMoved=true;
            manualReadAt=now+300;
            manualOwn=manual;
            manualOwnItem=manualItem;
            sprintf_s(line,"Locker / holster key / %s / transfer +%u ms / phase %.2f / item %08x",s.name,age,phase,manualItem);
            manualNote(line);
            return;
        }
        if(manualReadAt && now>=manualReadAt){
            manualReadAt=0;
            if(manualKeep){
                const unsigned kept2=read(2);
                sprintf_s(line,"Locker / holster key / %s / readback +%u ms / hand %08x / slot 2 %08x / slot 3 %08x / other kept %d",
                          s.name,age,read(0),kept2,read(3),int(kept2==manualKeep));
            }else sprintf_s(line,"Locker / holster key / %s / readback +%u ms / hand %08x / slot 2 %08x",s.name,age,read(0),read(2));
            manualNote(line);
        }
        if(!manualReadAt && age>=unsigned(s.ms)+150)manual=Manual::None; // the clip ran out on its own
    }
    // Every frame, ahead of the 100 ms poll. police: the player wears FFR's duty outfit (station police ped, Jason/Lucia dressed).
    void manualFrame(Ped me,ULONGLONG now,bool police,bool gearBusy){
        if(!police){
            readyRequest=false;
            readyEnd("not on the duty outfit",now);
            manualStop("not on the duty outfit",now);
            manualUnload();
            return;
        }
        if(ready!=Ready::None)readyTick(me,now,gearBusy);
        if(std::exchange(readyRequest,false)){
            if(ready!=Ready::None)readyEnd("toggled off",now);
            else readyStart(me,now,gearBusy);
        }
        if(!vh::runtime.exists(justPressed))return;
        if(manual!=Manual::None)manualTick(me,now,gearBusy);
        else if(now>=manualLoadAt && !riding && vh::runtime.exists(CustodyClips::valid) &&
                vh::runtime.exists(CustodyClips::load) && vh::runtime.exists(CustodyClips::ready)){
            // Preload both clips while eligible, so a press never waits a frame for streaming. Re-asked 1 s apart.
            manualLoadAt=now+1000;
            manualLoaded=true;
            for(unsigned key:{dict,holsterDict})
                if(vh::invoke<bool>(CustodyClips::valid,key) && !vh::invoke<bool>(CustodyClips::ready,key))
                    vh::invoke<void>(CustodyClips::load,key);
        }
        if(!vh::invoke<bool>(justPressed,0,toggleHolster))return;
        if(manual!=Manual::None){
            char line[96];
            sprintf_s(line,"Locker / holster key / %llu / passed to game / own clip active",now);
            manualNote(line);
            return;
        }
        manualPress(me,now,gearBusy);
    }
    void update(Ped me,bool duty,ULONGLONG now,bool lockerOutfit=false,bool police=false,bool gearBusy=false){
        // Every tick, before any early return: the belt copy ends on the first change.
        if(copy.valid())
            if(const char* broken=copyBroken(me,duty,lockerOutfit))dropCopy(broken);
        if(!duty || !me.valid() || owner!=me){
            dropCopy("off duty");
            readyEnd("off duty or player changed",now);
            manualStop("off duty or player changed",now);
            manualUnload();
            release(true);
            *this={};
            if(!duty || !me.valid())return;
            owner=me;
        }
        // Uniform put on or taken off while on foot: the belt pistol may change without a draw or exit.
        if(lockerOutfit!=outfitNow && !riding && !holsterCheckAt && vh::runtime.exists(readSlot)){holsterCheckAt=now+600;holsterItem=0;}
        outfitNow=lockerOutfit;policeNow=police;gearNow=gearBusy;
        manualFrame(me,now,police,gearBusy);
        const bool due=now>=poll;
        if(!requested && !due)return;
        if(due)poll=now+100;
        if(!exists(me) || IS_PED_DEAD_OR_DYING(me,FALSE)){readyEnd("player unavailable",now);manualStop(nullptr,now);manualUnload();release(false);*this={};return;}
        if(GET_VEHICLE_PED_IS_USING(me,FALSE).valid()){
            // Once per ride: where the service pistol sits as the ride begins.
            if(!riding && vh::runtime.exists(readSlot)){
                // Boarding cancels a put-away's pending belt check. If the belt already holds that pistol, the stow is
                // confirmed by the same slot read now, so this trip can still arm (armRide re-reads it).
                if(holsterCheckAt && !stowSlot && holsterItem==stowItem && pistol(stowItem))
                    stowSlot=read(2)==stowItem?2:read(3)==stowItem?3:0;
                seenSlot=read(2)==service?2:read(3)==service?3:0;
                slots("ride start, since last exit",exitAt && now>=exitAt?now-exitAt:0);rideAt=now;
                // Test 7 00:37:01: hidden (alpha 255, script 1) before our exit re-seat. Was it already hidden on entry?
                const int beltAtEntry=pistol(read(2))?2:pistol(read(3))?3:0;
                if(beltAtEntry)probe("ride start",beltAtEntry,{},true);
            }
            if(restoreAt || restoreCheckAt)restoreStop("vehicle");
            if(!riding){
                rideShows=0;rideShowAt=0;restoreArmed=false;
                if(vh::runtime.exists(readSlot))armRide(); // each trip re-armed from fresh reads, never carried over
            }else if(restoreArmed){
                // A weapon in hand during the ride (or leaving the duty outfit) is new input: no restore on this exit.
                const unsigned rideHand=read(0);
                const auto rideItem=read(2);
                const bool swapped=rideItem!=unknown && !empty(rideItem) && rideItem!=stowItem;
                if(!policeNow || swapped || (rideHand!=unknown && !empty(rideHand))){
                    restoreArmed=false;
                    char disarmed[96];
                    sprintf_s(disarmed,"Locker / ride belt / restore disarmed / %s / hand %08x",swapped?"slot changed":policeNow?"hand":"duty outfit off",rideHand);
                    fleetSample(disarmed);
                }
            }
            rideMonitor(now);
            riding=true;settledAt=0;reseated=0;missingSlot=0;beltSlot=0;beltOther=0;secondSlot=0;holsterCheckAt=0;holsterReads=0;stopWatch();
            footReseatSlot=0;footReseatAt=footReseatVerifyAt=0;footReseatUsed=false;dropCopy("vehicle");
            shownWeapon={};sustainPending=false;lastHand=unknown;
            exitRetries=0;exitRetryAt=0;exitHoldUntil=0;release(true);return;
        }
        if(exitRetryAt && now>=exitRetryAt){
            if(exitHoldUntil && exitHeld(now))exitRetryAt=now+500;
            else{exitRetryAt=0;refreshHolster(lockerOutfit,now);}
        }
        if(!policeNow && (restoreAt || restoreCheckAt))restoreStop("duty outfit off");
        if(restoreAt && now>=restoreAt)exitRestore(now);
        if(restoreCheckAt && now>=restoreCheckAt)restoreResult(now);
        if(reseated && now>=recheckAt){
            // One readback: did the belt point keep the pistol after re-seating?
            const int slot=reseated;
            slots("re-seat recheck, since exit",exitAt && now>=exitAt?now-exitAt:0);
            const bool holds=read(slot)==reseatItem;
            char line[96];
            sprintf_s(line,"Locker / exit recheck / slot %d holds pistol %d / hand %08x",slot,int(holds),read(0));
            fleetSample(line);
            reseated=0;
        }
        // Belt checks and the copy wait while our holster-key clip runs (its own transfer moves the pistol).
        const bool manualIdle=manual==Manual::None;
        if(holsterCheckAt && now>=holsterCheckAt && !requested && manualIdle && !shownWeapon.valid()){
            // After the put-away clip (or none): the same bounded visibility check as an exit.
            holsterCheckAt=0;
            // Test 7 00:34:45: the K17 went to slot 3, but slot 2 (the ES9, faded) was checked. Read the slot
            // holding the pistol just put away; only without one (uniform change) the first pistol found.
            const unsigned slot2Item=read(2),slot3Item=read(3);
            bool ambiguous=false; // uniform change only: two pistols and no confirmed stow between them
            const int slot=holsterItem && pistol(holsterItem)?(slot2Item==holsterItem?2:slot3Item==holsterItem?3:0):
                beltPick(slot2Item,slot3Item,ambiguous);
            // Test 6 (22:32:23, 22:32:25): no pistol read on the belt right after a put-away, visible 2-4 s
            // later; the read races the game's own stow. Two more reads, 400 ms apart, before reporting.
            if(slot && holsterItem && pistol(holsterItem))stowSlot=slot; // confirmed: kept as exit evidence (armRide re-reads it)
            if(slot){beltSlot=slot;beltAt=now;beltFromExit=false;holsterReads=0;holsterItem=0;}
            else if(ambiguous){holsterReads=0;twoPistols("belt check",slot2Item,slot3Item);}
            else if(++holsterReads<3)holsterCheckAt=now+400;
            else{holsterReads=0;holsterItem=0;fleetSample("Locker / put-away belt check / no pistol read on belt after 3 reads");}
        }
        if(beltOther){
            // The second point waits while anything of the first point's exit check (or any clip) is pending, then beltOtherGapMs.
            if(beltSlot || reseated || shownWeapon.valid() || footReseatSlot || restoreAt || restoreCheckAt || requested || !manualIdle){
                if(beltOtherAt<now+beltOtherGapMs)beltOtherAt=now+beltOtherGapMs;
            }else if(now>=beltOtherAt)otherCheck(now);
        }
        if(beltWatchSlot && now>=beltWatchAt && !requested && manualIdle && !shownWeapon.valid() && !beltSlot && !footReseatSlot){
            // Periodic on-foot re-read. Only with a confirmed empty hand; otherwise just the next period.
            beltWatchAt=now+beltWatchMs;
            const unsigned hand=read(0);
            if(hand!=unknown && empty(hand))watchTick(now);
        }
        if(beltSlot && now>=beltAt && manualIdle){
            const int slot=beltSlot;beltSlot=0;
            if(pistol(read(slot)))checkVisible(slot,now);
            else fleetSample("Locker / belt pistol check skipped / not at slot");
        }
        if(missingSlot && now>=missingAt)recover(now);
        if(shownWeapon.valid() && now>=visibleAt)readBack(now);
        if(secondSlot && !shownWeapon.valid())secondSlot=0; // the second point's check has ended
        if(footReseatSlot && footReseatAt && now>=footReseatAt)footReseat(now);
        if(footReseatSlot && footReseatVerifyAt && now>=footReseatVerifyAt)footReseatResult(now);
        if(copySlot && !copy.valid() && copyAt && now>=copyAt && manualIdle && !shownWeapon.valid() && !footReseatSlot && !beltSlot)makeCopy(now);
        // Watched on every poll on foot, also while a clip plays, so a change of mind
        // mid-clip is followed. Not during the ride or the exit settle.
        if(due && !riding && IS_PED_ON_FOOT(me) && vh::runtime.exists(readSlot))watchHand(me,now);
        if(!riding && !requested)return;
        if(!IS_PED_ON_FOOT(me)){settledAt=0;release(true);return;}
        if(requested && custodyBusy()){
            // Queued or playing, the draw gives way before the cuff or tackle pair is staged on this player.
            char line[64];sprintf_s(line,"Locker / %s stopped / custody action",clipName());
            fleetSample(line);release(true);return;
        }
        if(requested && playerMoveIntent()){
            // No verified upper-body layer for this payload (Test 5 research), so walking stops our clip.
            char line[64];sprintf_s(line,"Locker / %s stopped / moving",clipName());
            fleetSample(line);release(true);return;
        }
        if(requested && started){
            // Aiming or firing wins over the cosmetic clip; the pistol stays in hand.
            if(const char* why=aimBusy(me); why && strcmp(why,"aim state unavailable")!=0){
                char line[64];sprintf_s(line,"Locker / %s interrupted / %s",clipName(),why);
                fleetSample(line);release(true);return;
            }
        }
        if(riding){
            if(!settledAt)settledAt=now+400;
            if(now>=settledAt){riding=false;settledAt=0;refreshHolster(lockerOutfit,now);}
        }
        if(requested)animate(now);
    }
    bool drawing(Ped me) const {return (requested || manual!=Manual::None) && owner==me;}
} lockerVisual;
