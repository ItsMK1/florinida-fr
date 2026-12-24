{
    // Simulate only streaming, animation submission, attach-point reads and re-seats.
    static const auto originalVisualCall=vh::runtime.call;
    static unsigned loads=0,plays=0,holsterPlays=0,drops=0,stops=0,handEquips=0,reseats=0,lastReseat=0;
    static unsigned slotWithService=2,handItem=0;
    static unsigned beltItem=0x5875b5dcu; // what sits at slotWithService (an ordinary pistol in later cases)
    static bool readyToDraw=false;
    // 0.7.0 Test #3: an ordinary pistol and a revolver, told apart only by the two weapon-type natives.
    static constexpr unsigned lvOrdinary=0x22d8fe39u,lvRevolver=0xc1b3c3d1u,lvEs9=0x362c337eu; // ES9: Test #3 exits
    static bool clipLive=true;     // CustodyClips::playing: false until the clip is observed running
    static unsigned lvNotOwned=0;  // HAS_PED_GOT_WEAPON is false for this item only
    // Belt weapon objects: which attach point has one, whether it is visible, and
    // which point a delayed recovery may restore.
    static unsigned objectSlot=0,otherItemSlot=0,recoverSlot=0,shows=0;
    static bool objectVisible=false;
    // 0.7.0 Test #4: the setter may not take (showSticks false), and the stock attach-point
    // re-enable may or may not bring the object back (pointFixes). Counts every point call.
    static bool showSticks=true,pointFixes=true;
    static unsigned pointShows=0,pointSlot=0;
    static int failSlot=-1,unwrittenSlot=-1;
    static unsigned lvFalseReads=0;     // reads passing FALSE as the final flag (CopHolster's form)
    static bool lvFalseReadsWork=false; // the FALSE form succeeds where failSlot fails the TRUE form
    // 0.7.0 Test #5's stock exit call (must stay at 0 calls), and walking input (INPUT_MOVE_UD).
    static unsigned stockCalls=0;
    static bool reseatShows=false,reseatReplaces=false; // what a re-seat does to the belt object
    static float lvMove=0.f;
    static bool handObject=false,handVisible=true; // the drawn pistol's own object (902) at attach point 0
    static unsigned handShows=0;
    // Test 7 belt probe reads (read-only): script flag, alpha, attachment, carried item, scenario.
    static bool lvScriptVisible=true,lvAttached=true,lvHeld=false,lvScenario=false;
    static bool lvReplaced=false; // the belt point now returns a different object (903)
    static bool lvReplacedVisible=true;
    // Test 7: what sits at otherItemSlot (normally a non-pistol), and object 901's alpha (0 = faded by the game).
    static unsigned otherItem=0x1b06d571u;
    static int lvAlpha=255;
    // Test 9 belt copy: the belt object's (901/903) own model, and the spawned copy (950).
    static constexpr uint64_t lvSourceModel=0x1122334455667788ull;
    static uint64_t lvSpawnModel=lvSourceModel;
    static bool lvCopyAlive=false,lvCopyShown=false,lvCopyAttached=false,lvCopyCarriable=false,lvSourceCarriable=false,
                lvModelObject=true,lvAttachWorks=true;
    static unsigned lvSpawns=0,lvCopyErases=0;
    static Entity lvSpawnHandle{950,1};     // what the spawn hands back (901 = aliasing the original)
    static bool lvSpawnSwapsPlayer=false;   // the player ped changes during the spawn's yield
    static bool lvOtherObject=false,lvOtherVisible=false; // a second pistol's object (904) at otherItemSlot
    static unsigned lvActiveSlotReads=0; // slot reads on a switched-to active ped other than `player`
    const auto priorVehicle=officerCar;
    lockerVisual={}; // the earlier refill check may have queued a draw on the base mock
    vh::runtime.call=[]()->uint64_t*{
        std::fill(std::begin(ret),std::end(ret),0);
        switch(current){
            case CustodyClips::valid:expect(args[0]==0xa354e861u || args[0]==0x845b5f0fu);ret[0]=1;return ret;
            case CustodyClips::load:expect(args[0]==0xa354e861u || args[0]==0x845b5f0fu);++loads;return ret;
            case CustodyClips::ready:ret[0]=readyToDraw;return ret;
            case CustodyClips::drop:expect(args[0]==0xa354e861u || args[0]==0x845b5f0fu);++drops;return ret;
            case LockerVisual::isPistol:ret[0]=args[0]==lvOrdinary || args[0]==lvEs9;return ret;
            case LockerVisual::isRevolver:ret[0]=args[0]==lvRevolver;return ret;
            case CustodyClips::playing:ret[0]=clipLive;return ret;
            case 0x770BD74372134FD0ull:ret[0]=unsigned(args[2])!=lvNotOwned;return ret; // HAS_PED_GOT_WEAPON
            case CustodyClips::stop:++stops;return ret;
            case LockerVisual::progress:{const float phase=.3f;memcpy(ret,&phase,sizeof(phase));return ret;}
            case CustodyClips::play:{
                expect(args.size()==3 && args[0]==player.a && args[2]);
                const auto& p=*reinterpret_cast<const CustodyClips::Params*>(args[2]);
                // Test 19: the rate field is ignored, so clips play at 1x: the first 1.77 s of the
                // 3.4 s draw (Test 5), or the whole 4.5 s put-away (Reviewer.tsv:93676), same on_spot clip.
                expect((p.dict==0xa354e861u && p.duration==1770) || (p.dict==0x845b5f0fu && p.duration==4500));
                expect(p.clip==style("on_spot") && p.rate==1.f && p.field14==1.f && !p.flags);
                if(p.dict==0x845b5f0fu)++holsterPlays;
                ++plays;return ret;
            }
            case LockerVisual::readSlot:
                // Final flag TRUE everywhere; FALSE only in the holster key's refusal comparison (counted).
                expect(args.size()==5 && args[0]==player.a && (args[4]==1 || args[4]==0));
                if(!args[4])++lvFalseReads;
                // A failed read returns false; an unwritten one returns true. Neither writes the item.
                if(int(args[3])==failSlot && !(lvFalseReadsWork && !args[4]))return ret;
                if(int(args[3])==unwrittenSlot){ret[0]=1;return ret;}
                *reinterpret_cast<uint64_t*>(args[2])=args[3]==slotWithService?beltItem:args[3]==0?handItem:
                    otherItemSlot && args[3]==otherItemSlot?otherItem:0;
                ret[0]=1;return ret;
            case LockerVisual::slotEntity:
                // The player, or after a switch the new active ped while it exists (civilian 20 exists only while
                // `alive`, as in the base DOES_ENTITY_EXIST mock). Never a ped that no longer exists. Only the
                // original player carries weapon objects in this fixture.
                expect(args.size()==3 &&
                       (args[0]==player.a || (args[0]==activePlayer.a && (activePlayer.a!=civilian.a || alive))));
                if(args[0]!=player.a){++lvActiveSlotReads;return ret;}
                if(objectSlot && args[2]==objectSlot){ret[0]=lvReplaced?903:901;ret[1]=1;}
                if(handObject && args[2]==0){ret[0]=902;ret[1]=1;}
                if(lvOtherObject && otherItemSlot && args[2]==otherItemSlot){ret[0]=904;ret[1]=1;}
                return ret;
            case CuffProp::visible:
                if(args[0]==950){ret[0]=lvCopyAlive && lvCopyShown;return ret;}
                if(args[0]==904){ret[0]=lvOtherVisible;return ret;}
                if(args[0]==901){ret[0]=objectVisible;return ret;}
                if(args[0]==902){ret[0]=handVisible;return ret;}
                if(args[0]==903){ret[0]=lvReplacedVisible;return ret;} // a replacement object
                return originalVisualCall();
            case CuffProp::show:
                if(args[0]==950){expect(lvCopyAlive);lvCopyShown=args[2]!=0;return ret;}
                if(args[0]==901){expect(args[2]==1);objectVisible=showSticks;++shows;return ret;}
                if(args[0]==904){expect(args[2]==1 && lvOtherObject);lvOtherVisible=showSticks;++shows;return ret;} // second belt point
                if(args[0]==902){expect(args[2]==1);handVisible=true;++handShows;return ret;}
                if(args[0]==903){expect(args[2]==1);lvReplacedVisible=showSticks;++shows;return ret;}
                return originalVisualCall();
            case 0xD1F0E9882BD42914ull:if(args[0]==950){ret[0]=lvCopyAlive;return ret;}if(args[0]==904){ret[0]=1;return ret;}if(args[0]==901 || args[0]==902 || args[0]==903){ret[0]=1;return ret;}return originalVisualCall();
            case LockerVisual::equip:
                // The Armory's service pistol, or a re-seat of the very item already at that belt point.
                expect(args[0]==player.a && args[3]==1 && (args[2]==0x5875b5dcu || (args[4] && args[2]==beltItem)));
                if(args[4]){
                    expect((args[4]==2 || args[4]==3) && (args[4]==slotWithService || args[4]==recoverSlot));
                    ++reseats;lastReseat=unsigned(args[4]);slotWithService=lastReseat; // re-seated or restored
                    if(reseatShows)objectVisible=true;     // the re-seat brings the same object back
                    if(reseatReplaces)lvReplaced=true;     // or the game swaps in a new (visible) object
                }
                else{++handEquips;handItem=0x5875b5dcu;} // the Armory's equip puts it in hand
                return ret;
            case LockerVisual::pointVisible:
                // (PLAYER_PED_ID, point, TRUE) as in 774bf99e:006978/00698c; only our own belt point.
                // Test 1: or the second belt point's own object (904) during its exit check.
                expect(args.size()==4 && args[0]==player.a && (args[2]==2 || args[2]==3) && args[3]==1 &&
                       (args[2]==objectSlot || (lvOtherObject && args[2]==otherItemSlot)));
                ++pointShows;pointSlot=unsigned(args[2]);
                if(pointFixes)(args[2]==objectSlot?objectVisible:lvOtherVisible)=true;
                return ret;
            case 0x21C39C1303337791ull:
                // Guide-only _HIDE_PED_WEAPONS: never called on these paths (Test 7 review); the holster key and the duty-outfit
                // exit restore call it under their own mock below. Counted so tests prove it.
                ++stockCalls;return ret;
            case GearVisual::controlNormal:{
                expect(args[0]==0);
                const float v=args[1]==GearVisual::moveUD?lvMove:0.f;memcpy(ret,&v,sizeof(v));return ret;
            }
            case LockerVisual::scriptVisible:if(args[0]==901 || args[0]==903 || args[0]==904){ret[0]=lvScriptVisible;return ret;}return originalVisualCall();
            case LockerVisual::entityAlpha:if(args[0]==901 || args[0]==903 || args[0]==904){ret[0]=args[0]==901?unsigned(lvAlpha):255u;return ret;}return originalVisualCall();
            case LockerVisual::attachedTo:
                if(args[0]==950){ret[0]=lvCopyAlive && lvCopyAttached && args[2]==901;return ret;} // copy on the original
                if(args[0]==901 || args[0]==903 || args[0]==904){expect(args.size()==4 && args[2]==player.a);ret[0]=lvAttached;return ret;}
                return originalVisualCall();
            case LockerVisual::carried:if(args[0]==player.a){if(lvHeld){ret[0]=777;ret[1]=1;}return ret;}return originalVisualCall();
            case LockerVisual::usingScenario:if(args[0]==player.a){expect(args.size()==3 && !args[2]);ret[0]=lvScenario;return ret;}return originalVisualCall();
            case CuffProp::objectType:
                if(args[0]==901 || args[0]==903){ret[0]=1;return ret;}
                if(args[0]==950){ret[0]=lvCopyAlive;return ret;}
                return originalVisualCall();
            case CuffProp::model:
                if(args[0]==901 || args[0]==903){ret[0]=lvSourceModel;return ret;}
                if(args[0]==950){ret[0]=lvCopyAlive?lvSpawnModel:0;return ret;}
                return originalVisualCall();
            case CuffProp::objectCheck:if(args[0]==lvSourceModel){ret[0]=lvModelObject;return ret;}return originalVisualCall();
            case LockerVisual::carriableCheck:
                if(args[0]==901 || args[0]==903){ret[0]=lvSourceCarriable;return ret;}
                if(args[0]==950){ret[0]=lvCopyCarriable;return ret;}
                return originalVisualCall();
            case CuffProp::collision:if(args[0]==950){expect(!args[2]);return ret;}return originalVisualCall();
            case 0x54F86920946442C7ull: // ATTACH_ENTITY_TO_ENTITY: only our copy, onto the original's root
                if(args[0]==950){expect(args[2]==901 && !args[4]);lvCopyAttached=lvAttachWorks;return ret;}
                return originalVisualCall();
            case CuffProp::erase:{
                const Entity target=*reinterpret_cast<const Entity*>(args[0]);
                expect(target.a!=901 && target.a!=903); // never the game's own belt object
                if(target.a==950){expect(!lvCopyShown);++lvCopyErases;lvCopyAlive=false;return ret;}
                return originalVisualCall();
            }
            default:return originalVisualCall();
        }
    };
    officerCar=car;
    issue(player,0x5875b5dcu);
    expect(!loads && handEquips==1);
    officerCar={};
    lockerVisual.issued(player,0x304358edu,50);
    expect(!loads);
    issue(player,0x5875b5dcu);
    expect(handEquips==2 && loads==1);
    const auto t=GetTickCount64();
    lockerVisual.update(player,true,t);
    expect(loads==1 && !plays);
    readyToDraw=true;
    lockerVisual.update(player,true,t+20);
    expect(plays==1 && lockerVisual.drawing(player));
    // Test 5: the first 1.77 s of the clip at 1x, then the blend-out; not the full 3.4 s freeze.
    expect(fleetSamples.back()=="Locker / draw playing / after 0 ms" &&
           std::any_of(fleetSamples.begin(),fleetSamples.end(),[](const auto& line){return line=="Locker / draw requested / first 1770 of 3400 ms at 1x";}));
    lockerVisual.update(player,true,t+1800);
    expect(!drops && lockerVisual.drawing(player));
    expect(std::any_of(fleetSamples.begin(),fleetSamples.end(),[](const auto& line){
        return line.find("Locker / draw / ")==0 && line.find("/ phase 0.300 / 1x expects")!=std::string::npos;
    }));
    lockerVisual.update(player,true,t+3100);
    lockerVisual.update(player,true,t+3580);
    expect(drops==1 && !stops && !lockerVisual.drawing(player));
    for(unsigned slot:{2u,3u,0u,99u}){
        slotWithService=slot;handItem=0; // holstered during the ride (watched only on foot)
        const auto before=reseats;
        const auto start=lockerVisual.poll;
        officerCar=car;
        lockerVisual.update(player,true,start);
        officerCar={};
        lockerVisual.update(player,true,start+200);
        expect(reseats==before);
        lockerVisual.update(player,true,start+600);
        lockerVisual.update(player,true,start+800);
        const bool belt=slot==2 || slot==3;
        expect(reseats==before+(belt?1u:0u) && (!belt || lastReseat==slot));
        expect(fleetSamples.back().find(belt?"re-seated":"Locker / exit / ")!=std::string::npos);
        if(belt){
            lockerVisual.update(player,true,start+1400);
            // The recheck is followed by the separate visibility check (no object in the base mock),
            // with the read-only probe just before the "unavailable" line.
            expect(std::any_of(fleetSamples.end()-3,fleetSamples.end(),[](const auto& line){
                return line.find("Locker / exit recheck / slot ")==0 && line.find("holds pistol 1")!=std::string::npos;}));
            expect(fleetSamples.back()=="Locker / belt pistol object unavailable" &&
                   fleetSamples.end()[-2].find("Locker / belt probe / object unavailable / slot ")==0 &&
                   fleetSamples.end()[-2].find("/ object absent / visible ? / script ? / alpha ? / attached ? /")!=std::string::npos);
        }
    }
    {
        // Another weapon in hand: never swap it for the holstered service pistol.
        slotWithService=2;handItem=0x1b06d571u;
        const auto before=reseats;
        const auto start=lockerVisual.poll;
        officerCar=car;lockerVisual.update(player,true,start);
        officerCar={};lockerVisual.update(player,true,start+200);lockerVisual.update(player,true,start+600);
        expect(reseats==before && handEquips==2);
        handItem=0;
    }
    {
        // Test 21: owned, no known slot after the exit. Seen at belt point 2 when
        // the ride began; restored there only after a delayed second check
        // confirms hand and point empty. Then the separate visibility check.
        auto logged=[](const char* text){
            return std::any_of(fleetSamples.begin(),fleetSamples.end(),[&](const auto& line){return line.find(text)==0;});
        };
        // Ride starts with the pistol on point 2; it is gone after the exit.
        auto exitWithout=[&](ULONGLONG start){
            slotWithService=2;
            officerCar=car;lockerVisual.update(player,true,start);
            slotWithService=99;
            officerCar={};lockerVisual.update(player,true,start+200);lockerVisual.update(player,true,start+600);
            expect(lockerVisual.missingSlot==2 && fleetSamples.back().find("/ re-seated 0 / locker outfit 0 / seen 2")!=std::string::npos);
        };
        recoverSlot=2;objectSlot=0;objectVisible=false;
        auto start=lockerVisual.poll+1000;
        auto before=reseats;
        exitWithout(start);
        expect(reseats==before); // No guess at the first read.
        lockerVisual.update(player,true,start+1200);
        expect(reseats==before+1 && lastReseat==2 && logged("Locker / exit recovery / slot 2 / restored"));
        objectSlot=2; // The restored pistol's object, hidden.
        lockerVisual.update(player,true,start+1800);
        expect(logged("Locker / belt pistol hidden / shown") && shows==1 && objectVisible);
        lockerVisual.update(player,true,start+2400);
        expect(fleetSamples.back()=="Locker / belt pistol readback / same object 1 / visible 1");
        // Already visible: nothing is shown.
        start=lockerVisual.poll+1000;
        slotWithService=2;
        officerCar=car;lockerVisual.update(player,true,start);
        officerCar={};lockerVisual.update(player,true,start+200);lockerVisual.update(player,true,start+600);
        lockerVisual.update(player,true,start+1200);
        expect(fleetSamples.back()=="Locker / belt pistol visible" && shows==1);
        // Refusals at the delayed check: never overwrite, never guess.
        struct Refusal {unsigned other,object,hand;const char* why;};
        for(const auto& refusal:{Refusal{3,0,0,"moved to other slot"},Refusal{0,2,0,"slot not confirmed empty"},
                                 Refusal{0,0,0x1b06d571u,"hand busy"}}){
            start=lockerVisual.poll+1000;before=reseats;objectSlot=0;
            exitWithout(start);
            if(refusal.other==3)slotWithService=3;
            objectSlot=refusal.object;handItem=refusal.hand;
            lockerVisual.update(player,true,start+1200);
            char expected[96];sprintf_s(expected,"Locker / exit recovery / slot 2 / %s",refusal.why);
            expect(reseats==before && fleetSamples.back()==expected && !lockerVisual.missingSlot);
            handItem=0;
        }
        // Another item on point 2: read as occupied, never overwritten.
        start=lockerVisual.poll+1000;before=reseats;objectSlot=0;
        exitWithout(start);
        otherItemSlot=2;
        lockerVisual.update(player,true,start+1200);
        expect(reseats==before && fleetSamples.back()=="Locker / exit recovery / slot 2 / slot not confirmed empty");
        otherItemSlot=0;
        // Re-entering the car before the delayed check cancels it.
        start=lockerVisual.poll+1000;before=reseats;
        exitWithout(start);
        officerCar=car;lockerVisual.update(player,true,start+1200);officerCar={};
        expect(!lockerVisual.missingSlot && reseats==before);
        lockerVisual.update(player,true,start+1400);lockerVisual.update(player,true,start+1800);
        // QA: a failed or unwritten read is unknown, never empty or the service pistol.
        failSlot=0;expect(lockerVisual.read(0)==LockerVisual::unknown);failSlot=-1;
        unwrittenSlot=3;expect(lockerVisual.read(3)==LockerVisual::unknown);unwrittenSlot=-1;
        expect(lockerVisual.read(3)==0);
        // Hand read fails on exit: nothing re-seated, nothing queued for recovery.
        start=lockerVisual.poll+1000;before=reseats;slotWithService=2;
        officerCar=car;lockerVisual.update(player,true,start);
        failSlot=0;
        officerCar={};lockerVisual.update(player,true,start+200);lockerVisual.update(player,true,start+600);
        expect(reseats==before && !lockerVisual.missingSlot && !lockerVisual.reseated &&
               fleetSamples.back()=="Locker / exit / read failed / hand 1 / slot 3 0 / slot 2 0 / retry after read 1 of 3");
        // Bounded: two more reads 200 ms apart, then it stops.
        lockerVisual.update(player,true,start+800);
        expect(fleetSamples.back()=="Locker / exit / read failed / hand 1 / slot 3 0 / slot 2 0 / retry after read 2 of 3");
        lockerVisual.update(player,true,start+1000);
        expect(reseats==before && !lockerVisual.reseated && !lockerVisual.exitRetryAt &&
               fleetSamples.back()=="Locker / exit / read failed / hand 1 / slot 3 0 / slot 2 0 / nothing changed after read 3 of 3");
        lockerVisual.update(player,true,start+1400);
        expect(fleetSamples.back().find("Locker / exit / read failed")==0 && !lockerVisual.exitRetryAt);
        failSlot=-1;
        // Test #2: slot 3 unreadable, slot 2 confirmed. The confirmed point stands.
        start=lockerVisual.poll+1000;before=reseats;slotWithService=2;
        officerCar=car;lockerVisual.update(player,true,start);
        failSlot=3;
        officerCar={};lockerVisual.update(player,true,start+200);lockerVisual.update(player,true,start+600);
        expect(reseats==before+1 && lastReseat==2 && fleetSamples.back().find("Locker / exit / owned 1 / hand 00000000 / slot 3 0 / slot 2 1 / re-seated 2")==0);
        failSlot=-1;
        lockerVisual.update(player,true,start+1400);
        // Test #2 exact read: hand 0 / slot 3 unreadable / slot 2 empty -> retry; the next read
        // finds an owned ordinary (not service) pistol at 3: re-seated as itself at 3, never swapped; belt shown.
        start=lockerVisual.poll+1000;before=reseats;slotWithService=3;beltItem=lvOrdinary;objectSlot=3;objectVisible=false;
        auto shownAt=shows;
        officerCar=car;lockerVisual.update(player,true,start);
        failSlot=3;
        officerCar={};lockerVisual.update(player,true,start+200);lockerVisual.update(player,true,start+600);
        expect(fleetSamples.back()=="Locker / exit / read failed / hand 0 / slot 3 1 / slot 2 0 / retry after read 1 of 3");
        failSlot=-1;
        lockerVisual.update(player,true,start+800);
        expect(reseats==before+1 && lastReseat==3 && fleetSamples.back()==
            "Locker / exit / owned 1 / hand 00000000 / slot 3 0 / slot 2 0 / re-seated 3 / locker outfit 0 / seen 0 / belt 22d8fe39");
        lockerVisual.update(player,true,start+1400);
        expect(shows==shownAt+1 && objectVisible && fleetSamples.back()=="Locker / belt pistol hidden / shown / now visible 1");
        lockerVisual.update(player,true,start+2000);
        expect(fleetSamples.back()=="Locker / belt pistol readback / same object 1 / visible 1" && reseats==before+1);
        beltItem=0x5875b5dcu;objectSlot=0;objectVisible=false;slotWithService=2;
        // Delayed recovery with an unreadable or unwritten point: skipped, no write.
        for(int bad:{0,2,3}){
            start=lockerVisual.poll+1000;before=reseats;objectSlot=0;
            exitWithout(start);
            (bad==3?unwrittenSlot:failSlot)=bad;
            lockerVisual.update(player,true,start+1200);
            expect(reseats==before && fleetSamples.back()=="Locker / exit recovery / slot 2 / read failed");
            failSlot=unwrittenSlot=-1;
        }
        // Weapon in hand by the delayed show: nothing is shown.
        start=lockerVisual.poll+1000;before=reseats;slotWithService=2;objectSlot=2;objectVisible=false;
        const auto shownBefore=shows;
        officerCar=car;lockerVisual.update(player,true,start);
        officerCar={};lockerVisual.update(player,true,start+200);lockerVisual.update(player,true,start+600);
        expect(reseats==before+1);
        handItem=0x1b06d571u;
        lockerVisual.update(player,true,start+1200);
        expect(shows==shownBefore && !objectVisible && fleetSamples.back()=="Locker / belt pistol check skipped / hand busy");
        handItem=0;
        {
            // R9: an arrest or tackle already running at the exit. The delayed recovery wrote through it; now it waits,
            // bounded, then re-reads everything for its one write.
            const auto lostKept=lockerVisual;
            const auto lostStage=stage;const auto lostOfficer=officer;const auto lostTackle=tackle.step;
            auto lostFree=[&](){stage=lostStage;officer=lostOfficer;tackle.step=lostTackle;};
            auto lostHeld=[&](bool tackled){
                start=lockerVisual.poll+1000;before=reseats;objectSlot=0;objectVisible=false;handItem=0;fleetSamples.clear();
                if(tackled)tackle.step=Tackle::Step::Tackling;
                else{stage=Custody::Arresting;officer=player;}
                exitWithout(start);
                for(unsigned waited=1200;waited<=2700;waited+=500)lockerVisual.update(player,true,start+waited);
                expect(reseats==before && lockerVisual.missingSlot==2);
                expect(std::count(fleetSamples.begin(),fleetSamples.end(),
                                  "Locker / exit / belt write waiting / custody action / up to 30 s")==1);
            };
            for(bool tackled:{false,true}){
                lostHeld(tackled);lostFree();
                lockerVisual.update(player,true,start+3200);
                expect(reseats==before+1 && lastReseat==2 && fleetSamples.back()=="Locker / exit recovery / slot 2 / restored");
                lockerVisual.update(player,true,start+3800);lockerVisual.update(player,true,start+4400);
                expect(reseats==before+1); // one write per exit
            }
            // The game put it back meanwhile: no write, but a hidden one still gets the on-foot visibility check.
            lostHeld(false);lostFree();
            slotWithService=2;objectSlot=2;
            const auto lostShows=shows;
            lockerVisual.update(player,true,start+3200);
            expect(reseats==before && fleetSamples.back()=="Locker / exit recovery / slot 2 / back at slot");
            lockerVisual.update(player,true,start+3300);
            expect(reseats==before && shows==lostShows+1 && objectVisible && !lockerVisual.beltFromExit);
            // A weapon in hand once it is over: refused.
            lostHeld(false);lostFree();
            handItem=0x1b06d571u;
            lockerVisual.update(player,true,start+3200);
            expect(reseats==before && fleetSamples.back()=="Locker / exit recovery / slot 2 / hand busy");
            // Back in the car while waiting: cancelled, also for the next exit.
            lostHeld(false);
            officerCar=car;lockerVisual.update(player,true,start+3200);officerCar={};lostFree();
            expect(!lockerVisual.missingSlot);
            for(unsigned later:{3400u,3800u,4400u,5000u})lockerVisual.update(player,true,start+later);
            expect(reseats==before);
            // Still busy after 30 s: given up, nothing written, not even once it is over.
            lostHeld(false);
            for(unsigned waited=3200;waited<=31200;waited+=500)lockerVisual.update(player,true,start+waited);
            expect(reseats==before && !lockerVisual.missingSlot && fleetSamples.back()=="Locker / exit recovery / slot 2 / custody action");
            lostFree();
            lockerVisual.update(player,true,start+31700);
            expect(reseats==before);
            lockerVisual=lostKept;handItem=0;objectVisible=false;
        }
        recoverSlot=0;objectSlot=0;slotWithService=2;
    }
    readyToDraw=false;
    lockerVisual.issued(player,0x5875b5dcu,20000);
    lockerVisual.update(player,true,21200);
    expect(loads==2 && drops==2 && plays==1);
    // Entering a vehicle mid-draw stops the clip and releases the dictionary.
    readyToDraw=true;
    lockerVisual.issued(player,0x5875b5dcu,30000);
    lockerVisual.update(player,true,30020);
    expect(plays==2);
    officerCar=car;lockerVisual.update(player,true,30240);officerCar={};
    expect(stops==1 && loads==3 && drops==3 && !lockerVisual.drawing(player));
    lockerVisual.issued(player,0x5875b5dcu,40000);
    lockerVisual.update(player,false,40010);
    expect(!lockerVisual.owner.valid() && loads==drops && plays==2);
    {
        // 0.7 Test #1: this game's Unarmed is 0x5595784F. Test #3: manual draw and put-away of any pistol.
        static bool aimingNow=false;
        static const auto lockerCall=vh::runtime.call;
        vh::runtime.call=[]()->uint64_t*{
            if(current==LockerVisual::freeAiming){std::fill(std::begin(ret),std::end(ret),0);ret[0]=aimingNow;return ret;}
            return lockerCall();
        };
        fleetSamples.clear(); // the log keeps 24 lines; count only this block's
        constexpr unsigned lvService=0x5875b5dcu,lvUnarmed=0x5595784Fu;
        expect(LockerVisual::empty(lvUnarmed) && LockerVisual::empty(0) && !LockerVisual::empty(0x1b06d571u) &&
               !LockerVisual::empty(LockerVisual::unknown) && !LockerVisual::empty(lvService));
        auto lvLines=[](const char* text){
            return std::count_if(fleetSamples.begin(),fleetSamples.end(),[&](const auto& line){return line==text;});
        };
        ULONGLONG lvNow=50000;
        auto lvAt=[&](ULONGLONG dt){lvNow+=dt;lockerVisual.update(player,true,lvNow);};
        handItem=lvUnarmed;slotWithService=3;readyToDraw=true;
        lvAt(0);
        // Test 5/6: a manual switch is already animated by the game. Our full-body clip on top doubled the
        // draw/put-away and froze the player. Any pistol, standing or walking: logged, no custom clip.
        const auto lvLoads=loads;const auto lvPlays=plays;const auto lvHolsters=holsterPlays;
        handItem=lvService;lvAt(100);
        expect(lvLines("Locker / manual draw / from unarmed / vanilla only / item 5875b5dc")==1 &&
               !lockerVisual.drawing(player) && loads==lvLoads && plays==lvPlays);
        handItem=lvUnarmed;lvAt(100);
        expect(lvLines("Locker / manual holster / to unarmed / vanilla only / item 5875b5dc")==1 &&
               plays==lvPlays && holsterPlays==lvHolsters && loads==lvLoads);
        lvAt(700);
        // An ordinary pistol and a revolver are followed too; pistol to pistol is not a transition.
        beltItem=lvRevolver; // the revolver goes to the belt: its own slot is the one checked and watched
        handItem=lvOrdinary;lvAt(100);handItem=lvRevolver;lvAt(100);handItem=lvUnarmed;lvAt(100);lvAt(700);
        expect(lvLines("Locker / manual draw / from unarmed / vanilla only / item 22d8fe39")==1 &&
               lvLines("Locker / manual holster / to unarmed / vanilla only / item c1b3c3d1")==1 && plays==lvPlays);
        expect(lockerVisual.beltWatchSlot==3 && lockerVisual.beltWatchItem==lvRevolver);
        // Stale slot: the ordinary pistol put away but not (yet) read on the belt, which holds the ES9. The
        // ES9 is never checked in its place; three reads, then the bounded "no pistol" line.
        beltItem=lvEs9;
        handItem=lvOrdinary;lvAt(100);handItem=lvUnarmed;lvAt(100);lvAt(700);lvAt(400);lvAt(400);
        expect(lvLines("Locker / put-away belt check / no pistol read on belt after 3 reads")==1 &&
               lockerVisual.beltWatchItem==lvRevolver && !lockerVisual.holsterCheckAt && !lockerVisual.holsterItem);
        beltItem=lvService;
        // Not a pistol: nothing either way. Unknown reads never count as a transition.
        handItem=0x99b507eau;lvAt(100);handItem=lvUnarmed;lvAt(100);
        failSlot=0;lvAt(100);failSlot=-1;lvAt(100);
        expect(plays==lvPlays && !lockerVisual.drawing(player));
        // Walking: the same single vanilla motion, never a clip that would freeze the player.
        fleetSamples.clear();
        lvMove=1.f;handItem=lvService;lvAt(100);handItem=lvUnarmed;lvAt(100);lvAt(700);lvMove=0.f;
        expect(plays==lvPlays && lvLines("Locker / manual draw / from unarmed / vanilla only / item 5875b5dc")==1 &&
               lvLines("Locker / manual holster / to unarmed / vanilla only / item 5875b5dc")==1);
        // The Armory's forced equip has no motion of its own: its draw is the one custom clip. Aiming mid-clip
        // interrupts it once; the weapon is left alone. Walking skips it.
        auto lvStops=stops;
        handItem=lvService;lvNow+=100;lockerVisual.issued(player,lvService,lvNow);lvAt(20);
        expect(plays==lvPlays+1 && lockerVisual.drawing(player));
        aimingNow=true;lvAt(20);aimingNow=false;
        expect(lvLines("Locker / draw interrupted / aiming")==1 && stops==lvStops+1 && !lockerVisual.drawing(player));
        lvMove=1.f;lvNow+=100;lockerVisual.issued(player,lvService,lvNow);lvAt(20);lvMove=0.f;
        expect(plays==lvPlays+1 && !lockerVisual.drawing(player) && lvLines("Locker / armory draw skipped / moving")==1);
        handItem=lvUnarmed;lvAt(100);lvAt(700);
        expect(!lockerVisual.drawing(player));
        // 0.7.0 Test #3: a failed hand read between unarmed and the pistol keeps the last
        // confirmed hand, so the redraw still plays once (it used to reset the watch).
        fleetSamples.clear();
        const auto lvTransient=plays;
        failSlot=0;lvAt(100);failSlot=-1;
        handItem=lvService;lvAt(100);
        expect(lvLines("Locker / manual draw / from unarmed / vanilla only / item 5875b5dc")==1 && plays==lvTransient);
        handItem=lvUnarmed;lvAt(100);lvAt(700);
        // The ES9 holster read playing 0 at 1 s (Test #3): our clip is timed from its observed start.
        // Kept for the Armory draw, the one remaining custom clip.
        fleetSamples.clear();
        clipLive=false;handItem=lvService;lvNow+=100;lockerVisual.issued(player,lvService,lvNow);lvAt(100);
        expect(lvLines("Locker / draw requested / first 1770 of 3400 ms at 1x")==1 && lockerVisual.drawing(player));
        lvAt(1000);lvAt(1000);
        expect(lockerVisual.drawing(player) && !lockerVisual.live);
        clipLive=true;lvAt(100);
        expect(lvLines("Locker / draw playing / after 2100 ms")==1 && lockerVisual.live);
        lvAt(1800); // past a submit-based deadline: still playing
        expect(lockerVisual.drawing(player));
        lvAt(200); // 2000 ms after the observed start
        expect(!lockerVisual.drawing(player) && plays==lvTransient+1);
        // Never starts: one bounded wait, released without a stop, no replay.
        fleetSamples.clear();
        const auto lvNoStartStops=stops;
        clipLive=false;lvNow+=100;lockerVisual.issued(player,lvService,lvNow);lvAt(100);
        lvAt(LockerVisual::startGraceMs);
        expect(lvLines("Locker / draw did not start / 2500 ms")==1 && !lockerVisual.drawing(player) && stops==lvNoStartStops);
        clipLive=true;lvAt(100);lvAt(100);
        expect(plays==lvTransient+2 && !lockerVisual.drawing(player));
        // R9: the Armory draw was the one player clip without a custody gate. An arrest, custody clip or tackle begun while it
        // streams: never played. Once playing: stopped once. Either way the dictionary is dropped once and nothing replays.
        {
            const auto claimStage=stage;const auto claimOfficer=officer;const auto claimTackle=tackle.step;const auto claimClips=custodyClips;
            for(int claimCase:{0,1,2})for(bool running:{false,true}){
                fleetSamples.clear();
                readyToDraw=running;lvNow+=100;lockerVisual.issued(player,lvService,lvNow);lvAt(20);
                expect(lockerVisual.drawing(player) && lockerVisual.started==running);
                const auto claimPlays=plays,claimStops=stops,claimDrops=drops,claimLoads=loads,claimEquips=handEquips;
                if(claimCase==0){stage=Custody::Arresting;officer=player;}
                else if(claimCase==1){custodyClips.dict=1;custodyClips.actor=player;}
                else tackle.step=Tackle::Step::Loading;
                readyToDraw=true;lvAt(20);
                expect(!lockerVisual.drawing(player) && plays==claimPlays && stops==claimStops+(running?1u:0u) &&
                       drops==claimDrops+1 && lvLines("Locker / draw stopped / custody action")==1);
                // Requested while claimed: refused before any native, so no grant, ammo or weapon in the officer's hand.
                const int claimCalls=nativeCalls;
                expect(issue(player,lvService)==L"Finish the arrest or escort first, then request this item.");
                expect(nativeCalls==claimCalls && handEquips==claimEquips && loads==claimLoads);
                // The gate in issued() itself: the draw is not even queued.
                lockerVisual.issued(player,lvService,lvNow);
                expect(loads==claimLoads && !lockerVisual.drawing(player) &&
                       lvLines("Locker / armory draw skipped / custody action")==1);
                stage=claimStage;officer=claimOfficer;tackle.step=claimTackle;custodyClips=claimClips;
                lvAt(100);lvAt(100);
                expect(plays==claimPlays && drops==claimDrops+1 && !lockerVisual.drawing(player));
            }
            // Someone else's arrest doesn't claim the player: the normal draw plays and ends unstopped.
            const auto otherPlays=plays,lvOtherStopCount=stops;
            stage=Custody::Arresting;officer=civilian;
            lvNow+=100;lockerVisual.issued(player,lvService,lvNow);lvAt(20);
            expect(plays==otherPlays+1 && lockerVisual.drawing(player));
            lvAt(2000);
            expect(!lockerVisual.drawing(player) && plays==otherPlays+1 && stops==lvOtherStopCount);
            stage=claimStage;officer=claimOfficer;
        }
        // Any pistol through the Armory path: an issued ES9 plays one draw, never a second manual one.
        fleetSamples.clear();
        const auto esPlays=plays;
        handItem=lvEs9;lvNow+=100;lockerVisual.issued(player,lvEs9,lvNow);
        lvAt(20);
        expect(plays==esPlays+1 && lockerVisual.drawing(player) && lvLines("Locker / draw requested / first 1770 of 3400 ms at 1x")==1);
        lvAt(3600);
        expect(!lockerVisual.drawing(player) && plays==esPlays+1 &&
               std::none_of(fleetSamples.begin(),fleetSamples.end(),[](const auto& line){return line.find("Locker / manual draw")==0;}));
        // Repeated manual cycles with the ES9 and a second pistol: one vanilla motion each, no clip ever.
        for(unsigned gun:{lvEs9,lvOrdinary,lvEs9}){
            fleetSamples.clear();
            const auto cyclePlays=plays;
            handItem=lvUnarmed;lvAt(100);lvAt(700);
            handItem=gun;lvAt(100);
            char cycleLine[96];sprintf_s(cycleLine,"Locker / manual draw / from unarmed / vanilla only / item %08x",gun);
            expect(plays==cyclePlays && !lockerVisual.drawing(player) && lvLines(cycleLine)==1 &&
                   lvLines("Locker / manual holster / to unarmed / vanilla only / item 362c337e")+
                   lvLines("Locker / manual holster / to unarmed / vanilla only / item 22d8fe39")==1);
        }
        // After a ride: holstered while seated (nothing), then a fresh draw of the other pistol on foot.
        const auto ridePlays=plays;
        officerCar=car;lvAt(100);handItem=lvUnarmed;lvAt(100);officerCar={};
        lvAt(100);lvAt(400);lvAt(100);
        expect(plays==ridePlays && !lockerVisual.drawing(player));
        fleetSamples.clear();
        handItem=lvOrdinary;lvAt(100);
        expect(plays==ridePlays && lvLines("Locker / manual draw / from unarmed / vanilla only / item 22d8fe39")==1);
        handItem=lvUnarmed;lvAt(100);lvAt(700);
        expect(!lockerVisual.drawing(player) && plays==ridePlays);
        // 0.7.0 Test #4: the hand read failed for 391-1547 ms across each switch, so every manual draw
        // and put-away was dropped. A 1.6 s unreadable switch is now bridged: one draw, then one put-away.
        fleetSamples.clear();
        const auto bridgePlays=plays;
        failSlot=0;for(int i=0;i<15;++i)lvAt(100);failSlot=-1;
        handItem=lvService;lvAt(100);
        expect(plays==bridgePlays && lvLines("Locker / hand watch / bridged unreadable 1600 ms")==1 &&
               lvLines("Locker / manual draw / from unarmed / vanilla only / item 5875b5dc")==1);
        failSlot=0;for(int i=0;i<4;++i)lvAt(100);failSlot=-1;
        handItem=lvUnarmed;lvAt(100);
        expect(plays==bridgePlays && lvLines("Locker / hand watch / bridged unreadable 500 ms")==1 &&
               lvLines("Locker / manual holster / to unarmed / vanilla only / item 5875b5dc")==1);
        lvAt(700);
        expect(!lockerVisual.drawing(player));
        // Hand unreadable for longer than the hold: the old hand is forgotten, so no stale draw.
        fleetSamples.clear();
        const auto gapPlays=plays;
        failSlot=0;for(int i=0;i<21;++i)lvAt(100);failSlot=-1;
        handItem=lvService;lvAt(100);
        expect(plays==gapPlays && !lockerVisual.drawing(player) && lvLines("Locker / hand watch reset / unreadable 2200 ms")==1);
        lvAt(100);
        expect(plays==gapPlays && !lockerVisual.drawing(player));
        // Holstered and drawn while seated: no manual clip after the exit.
        fleetSamples.clear();
        const auto lvSeatedPlays=plays;
        officerCar=car;lvAt(100);handItem=lvUnarmed;lvAt(100);handItem=lvService;lvAt(100);officerCar={};
        lvAt(100);lvAt(400);lvAt(100);lvAt(100);
        expect(plays==lvSeatedPlays && std::none_of(fleetSamples.begin(),fleetSamples.end(),[](const auto& line){
            return line.find("Locker / manual ")==0;}));
        expect(loads==drops && handEquips==2);
        {
            // 0.7.0 Test #5: the hand emptied ~1 s into our own draw, and a 4.5 s put-away was chained onto
            // it (the gun swapped in place). Now the draw stops and no put-away clip plays.
            handItem=lvUnarmed;lvAt(100);lvAt(700); // put away first (vanilla, then belt check)
            fleetSamples.clear();
            const auto undonePlays=plays;const auto undoneHolsters=holsterPlays;const auto undoneStops=stops;
            handItem=lvService;lvNow+=100;lockerVisual.issued(player,lvService,lvNow);lvAt(100); // the Armory draw
            expect(lvLines("Locker / draw requested / first 1770 of 3400 ms at 1x")==1 && lockerVisual.drawing(player));
            lvAt(1000);
            handItem=lvUnarmed;lvAt(100);
            expect(lvLines("Locker / hand emptied during own draw / 1100 ms in / clip stopped, no put-away clip")==1 &&
                   !lockerVisual.drawing(player) && stops==undoneStops+1 && plays==undonePlays+1 && holsterPlays==undoneHolsters);
            lvAt(100);lvAt(600);
            expect(plays==undonePlays+1 && holsterPlays==undoneHolsters && !lockerVisual.drawing(player) &&
                   lvLines("Locker / belt pistol object unavailable")==1); // the on-foot belt check still ran, once
            // Walking during the Armory draw stops it: movement always wins, no replay.
            const auto walkStops=stops;const auto walkPlays=plays;
            handItem=lvService;lvNow+=100;lockerVisual.issued(player,lvService,lvNow);lvAt(100);
            expect(plays==walkPlays+1 && lockerVisual.drawing(player));
            lvMove=1.f;lvAt(100);
            expect(lvLines("Locker / draw stopped / moving")==1 && stops==walkStops+1 && !lockerVisual.drawing(player));
            lvAt(100);lvMove=0.f;lvAt(800);
            expect(plays==walkPlays+1 && !lockerVisual.drawing(player) && loads==drops);
            handItem=lvUnarmed;lvAt(100);lvAt(700);
            // Test 5: the belt pistol was hidden with no vehicle involved. After an on-foot (vanilla) put-away
            // the same bounded show-and-read-back runs as after an exit, 600 ms later.
            fleetSamples.clear();
            objectSlot=3;objectVisible=false;
            const auto footShows=shows;
            handItem=lvService;lvAt(100);
            handItem=lvUnarmed;lvAt(100);
            lvAt(500);
            expect(shows==footShows); // not before the game's own stow settles
            lvAt(100);
            expect(lvLines("Locker / belt pistol hidden / shown / now visible 1")==1 && shows==footShows+1 && objectVisible);
            lvAt(600);lvAt(1500);
            expect(lvLines("Locker / belt pistol sustained / visible 1")==1 && !lockerVisual.shownWeapon.valid() &&
                   lockerVisual.beltWatch.valid());
            // Hidden again later while standing (no vehicle, no new put-away): the periodic re-read catches it,
            // with the same bounded show and read-back. Never the stock exit call on foot.
            const auto footStocks=stockCalls;
            objectVisible=false;lvAt(LockerVisual::beltWatchMs);
            expect(lvLines("Locker / belt pistol lost on foot / recovery 1 of 3")==1 && shows==footShows+2 && objectVisible &&
                   stockCalls==footStocks);
            lvAt(600);lvAt(1500);
            expect(lvLines("Locker / belt pistol sustained / visible 1")==2);
            // Still visible at the next re-read: nothing shown. Recoveries are capped per duty.
            lvAt(LockerVisual::beltWatchMs);
            expect(shows==footShows+2 && lockerVisual.beltWatch.valid());
            for(int round=2;round<=3;++round){
                objectVisible=false;lvAt(LockerVisual::beltWatchMs);lvAt(600);lvAt(1500);
            }
            objectVisible=false;lvAt(LockerVisual::beltWatchMs);
            expect(lvLines("Locker / belt pistol lost on foot / 3 recoveries used")==1 && shows==footShows+4 && !objectVisible &&
                   !lockerVisual.beltWatch.valid());
            lvAt(LockerVisual::beltWatchMs);
            expect(shows==footShows+4);
            // Showing it doesn't take on foot: one point re-enable, no stock exit call.
            showSticks=false;pointFixes=false;
            lockerVisual.beltRecoveries=0;
            handItem=lvService;lvAt(100);handItem=lvUnarmed;lvAt(100);lvAt(600);
            expect(lvLines("Locker / belt pistol attach point 3 enabled / now visible 0")==1 && stockCalls==footStocks);
            lvAt(600);
            // Test 6 (22:28:30) went no further. Now one same-slot re-seat, only after settling.
            {
                const auto footReseats=reseats;
                expect(fleetSamples.back()=="Locker / belt pistol still hidden / re-seat queued" && reseats==footReseats);
                lvAt(900);
                expect(reseats==footReseats); // not before the settle
                lvAt(100);
                expect(reseats==footReseats+1 && lastReseat==3 && handItem==lvUnarmed &&
                       lvLines("Locker / belt pistol re-seat on foot / slot 3 / item 5875b5dc / recovery 1 of 3")==1);
                lvAt(600); // the re-seat didn't bring it back: reported, watched as known hidden, no repeat
                expect(fleetSamples.back()=="Locker / belt pistol re-seat on foot / result / same object 1 / visible 0" &&
                       lockerVisual.beltWatchSlot==3 && lockerVisual.beltWatchSeen==LockerVisual::SeenHidden);
                for(int i=0;i<3;++i)lvAt(LockerVisual::beltWatchMs);
                expect(reseats==footReseats+1 && stockCalls==footStocks &&
                       lvLines("Locker / belt pistol re-seat on foot / slot 3 / item 5875b5dc / recovery 1 of 3")==1);
                // Visible again later (e.g. after the uniform): reported once, and a later hide is a new episode.
                objectVisible=true;lvAt(LockerVisual::beltWatchMs);
                expect(fleetSamples.back()=="Locker / belt pistol visible again / slot 3" && lockerVisual.beltWatchSeen==LockerVisual::SeenVisible &&
                       !lockerVisual.footReseatUsed);
                objectVisible=false;
            }
            showSticks=true;pointFixes=true;
            objectSlot=0;objectVisible=false;
            expect(loads==drops);
            // Test 6 (22:32:23, 22:32:25): right after a put-away the belt read missed the pistol, which read
            // visible seconds later. The check re-reads twice, 400 ms apart, before reporting.
            fleetSamples.clear();
            handItem=lvService;lvAt(100);
            slotWithService=99;handItem=lvUnarmed;lvAt(100);lvAt(600);
            slotWithService=3;lvAt(400);
            expect(lvLines("Locker / belt pistol object unavailable")==1 &&
                   lvLines("Locker / put-away belt check / no pistol read on belt after 3 reads")==0);
            handItem=lvService;lvAt(100);
            slotWithService=99;handItem=lvUnarmed;lvAt(100);lvAt(600);lvAt(400);lvAt(400);
            expect(lvLines("Locker / put-away belt check / no pistol read on belt after 3 reads")==1);
            slotWithService=3;lvAt(400);lvAt(400);
            expect(lvLines("Locker / put-away belt check / no pistol read on belt after 3 reads")==1 &&
                   lvLines("Locker / belt pistol object unavailable")==1); // bounded: no further reads
        }
        // Live exits read hand 5595784f / slot 3 1 / slot 2 0 / re-seated 0. Now re-seated at slot 3,
        // then the hidden belt object is shown and read back once.
        handItem=lvUnarmed;slotWithService=3;objectSlot=3;objectVisible=false;
        auto lvExit=[&](bool reseat){
            const auto lvReseats=reseats;const auto lvShows=shows;
            lvNow=lockerVisual.poll+1000;
            officerCar=car;lockerVisual.update(player,true,lvNow);
            officerCar={};lvAt(200);lvAt(400);
            char lvExpected[160];
            sprintf_s(lvExpected,"Locker / exit / owned 1 / hand 5595784f / slot 3 1 / slot 2 0 / re-seated %d",reseat?3:0);
            expect(fleetSamples.back().find(lvExpected)==0 && reseats==lvReseats+(reseat?1u:0u));
            lvAt(600);
            expect(fleetSamples.back()=="Locker / belt pistol hidden / shown / now visible 1" && shows==lvShows+1 && objectVisible);
            lvAt(600);
            expect(fleetSamples.back()=="Locker / belt pistol readback / same object 1 / visible 1");
            lvAt(600);lvAt(900);
            expect(fleetSamples.back()=="Locker / belt pistol sustained / visible 1");
            lvAt(600);lvAt(600);
            expect(shows==lvShows+1 && !lockerVisual.shownWeapon.valid()); // bounded: one check per exit
            objectVisible=false;
        };
        lvExit(true);
        // Visibility is checked even when the point can't be re-seated.
        const auto lvSavedExists=vh::runtime.exists;
        vh::runtime.exists=[](uint64_t id)->BOOL{return id!=LockerVisual::equip;};
        lvExit(false);
        vh::runtime.exists=lvSavedExists;
        {
            // R9: an arrest or tackle already running at the exit. The slot 3 re-seat wrote through it; now the whole
            // exit read waits, bounded, and is taken afresh for its one write.
            const auto heldKept=lockerVisual;const auto heldClock=lvNow;
            const auto heldStage=stage;const auto heldOfficer=officer;const auto heldTackle=tackle.step;
            unsigned heldReseats=0;
            auto heldFree=[&](){stage=heldStage;officer=heldOfficer;tackle.step=heldTackle;};
            auto lvExitHeld=[&](bool tackled){
                fleetSamples.clear();heldReseats=reseats;
                handItem=lvUnarmed;slotWithService=3;objectSlot=3;objectVisible=false;
                if(tackled)tackle.step=Tackle::Step::Tackling;
                else{stage=Custody::Arresting;officer=player;}
                lvNow=lockerVisual.poll+1000;
                officerCar=car;lockerVisual.update(player,true,lvNow);
                officerCar={};lvAt(200);lvAt(400);
                for(int i=0;i<4;++i)lvAt(500);
                expect(reseats==heldReseats && lvLines("Locker / exit / belt write waiting / custody action / up to 30 s")==1);
            };
            for(bool tackled:{false,true}){
                lvExitHeld(tackled);heldFree();
                lvAt(500);
                expect(reseats==heldReseats+1 && lastReseat==3 && fleetSamples.back().find(
                    "Locker / exit / owned 1 / hand 5595784f / slot 3 1 / slot 2 0 / re-seated 3")==0);
                lvAt(600);
                expect(fleetSamples.back()=="Locker / belt pistol hidden / shown / now visible 1" && objectVisible);
                lvAt(600);lvAt(1500);
                expect(reseats==heldReseats+1); // one write per exit
            }
            // Moved while waiting: re-seated where it is now, not where the exit first read it.
            lvExitHeld(false);heldFree();
            slotWithService=2;objectSlot=2;
            lvAt(500);lvAt(600);
            expect(reseats==heldReseats+1 && lastReseat==2);
            // A weapon in hand once it is over: nothing written.
            lvExitHeld(false);heldFree();
            handItem=0x1b06d571u;
            lvAt(500);lvAt(600);
            expect(reseats==heldReseats);
            // Drawn and put away while waiting: the old exit write is stale; the put-away's own check still runs.
            lvExitHeld(false);
            const auto heldShows=shows;
            handItem=lvService;lvAt(100);handItem=lvUnarmed;lvAt(100);
            heldFree();
            lvAt(500);lvAt(100);
            expect(reseats==heldReseats && shows==heldShows+1 && objectVisible);
            lvAt(600);lvAt(1500);
            expect(reseats==heldReseats);
            // Back in the car while waiting: cancelled; the next exit gets its own single write.
            lvExitHeld(false);
            officerCar=car;lvAt(500);officerCar={};heldFree();
            lvAt(200);
            expect(reseats==heldReseats);
            lvAt(400);lvAt(600);lvAt(600);
            expect(reseats==heldReseats+1 && lastReseat==3);
            // Still busy after 30 s: no exit write, so a still-hidden pistol keeps its one on-foot re-seat for later.
            lvExitHeld(false);
            showSticks=false;pointFixes=false;
            for(int i=0;i<56;++i)lvAt(500);
            expect(reseats==heldReseats && fleetSamples.back().find(
                "Locker / exit / owned 1 / hand 5595784f / slot 3 1 / slot 2 0 / re-seated 0")==0);
            lvAt(600);lvAt(600);
            expect(reseats==heldReseats && fleetSamples.back()=="Locker / belt pistol still hidden / re-seat queued");
            heldFree();
            lvAt(1000);
            expect(reseats==heldReseats+1 && lastReseat==3);
            lvAt(600);
            expect(reseats==heldReseats+1);
            showSticks=true;pointFixes=true;
            lockerVisual=heldKept;lvNow=heldClock;
            handItem=lvUnarmed;slotWithService=3;objectSlot=3;objectVisible=false;
        }
        // 0.7.0 Test #3 exact exits: an owned Girardi ES9 at slot 3, service pistol not owned,
        // never re-seated before. Now re-seated as itself at slot 3 and read back.
        beltItem=lvEs9;lvNotOwned=lvService;objectVisible=false;
        auto es9Exit=[&](bool owned){
            fleetSamples.clear();
            const auto es9Reseats=reseats;
            lvNow=lockerVisual.poll+1000;
            officerCar=car;lockerVisual.update(player,true,lvNow);
            officerCar={};lvAt(200);lvAt(400);
            char es9Expected[160];
            sprintf_s(es9Expected,"Locker / exit / owned %d / hand 5595784f / slot 3 0 / slot 2 0 / re-seated %d / locker outfit 0 / seen 0 / belt 362c337e",
                      int(owned),owned?3:0);
            expect(fleetSamples.back()==es9Expected && reseats==es9Reseats+(owned?1u:0u) && (!owned || lastReseat==3));
            lvAt(600);
            expect(lvLines("Locker / exit recheck / slot 3 holds pistol 1 / hand 5595784f")==(owned?1:0) &&
                   fleetSamples.back()=="Locker / belt pistol hidden / shown / now visible 1");
            lvAt(600);
            objectVisible=false;
        };
        es9Exit(true);
        lvNotOwned=lvEs9; // not owned: never re-seated; the belt visibility check still runs
        es9Exit(false);
        beltItem=0x5875b5dcu;lvNotOwned=0;
        // 0.7.0 Test #4 exact K17 exit: "owned 1 / hand 5595784f / slot 3 0 / slot 2 1 / re-seated 2 / seen 2 /
        // belt 5875b5dc", recheck holds 1, shown, then the same object read back hidden. Immediate and
        // delayed readbacks tell a setter that never took from a later re-hide; the stock
        // attach-point re-enable is used once, for that point only, and must hold.
        slotWithService=2;objectSlot=2;handItem=lvUnarmed;
        auto k17Exit=[&](){
            fleetSamples.clear();objectVisible=false;
            lvNow=lockerVisual.poll+1000;
            officerCar=car;lockerVisual.update(player,true,lvNow);
            officerCar={};lvAt(200);lvAt(400);
            expect(fleetSamples.back().find("Locker / exit / owned 1 / hand 5595784f / slot 3 0 / slot 2 1 / re-seated 2 / locker outfit 0 / seen 2 / belt 5875b5dc")==0);
            lvAt(600);
            expect(lvLines("Locker / exit recheck / slot 2 holds pistol 1 / hand 5595784f")==1);
        };
        auto lvLast=[](const char* text){return fleetSamples.back()==text;};
        // Re-hidden after a show that took: one point re-enable, then shown and sustained.
        {
            const auto points=pointShows,showCount=shows;
            showSticks=true;pointFixes=true;k17Exit();
            expect(lvLast("Locker / belt pistol hidden / shown / now visible 1") && pointShows==points);
            objectVisible=false; // the game hides it again
            lvAt(600);
            expect(lvLast("Locker / belt pistol re-hidden / attach point 2 enabled / now visible 1") && pointShows==points+1 && pointSlot==2 &&
                   lvLines("Locker / belt pistol readback / same object 1 / visible 0")==1);
            lvAt(600);
            expect(lvLast("Locker / belt pistol readback / same object 1 / visible 1"));
            lvAt(1500);
            expect(lvLast("Locker / belt pistol sustained / visible 1") && objectVisible);
            for(int i=0;i<4;++i)lvAt(600);
            expect(pointShows==points+1 && shows==showCount+1 && !lockerVisual.shownWeapon.valid());
        }
        // The setter never took (now visible 0): the point is re-enabled at once, then read back.
        {
            const auto points=pointShows;
            showSticks=false;pointFixes=true;k17Exit();
            expect(lvLines("Locker / belt pistol hidden / shown / now visible 0")==1 &&
                   lvLast("Locker / belt pistol attach point 2 enabled / now visible 1") && pointShows==points+1);
            lvAt(600);lvAt(1500);
            expect(lvLast("Locker / belt pistol sustained / visible 1") && pointShows==points+1);
        }
        // 0.7.0 Test #5 exact (21:13:01, 21:14:24): show and attach point both read visible 0. Nothing takes:
        // one point call, one readback, then it gives up. The guide-only _HIDE_PED_WEAPONS is never called,
        // and the exit already re-seated it, so no second (on-foot) re-seat: it is watched as known hidden.
        {
            const auto points=pointShows,showCount=shows,stocks=stockCalls;
            showSticks=false;pointFixes=false;k17Exit();
            const auto exitReseats=reseats;
            expect(lvLines("Locker / belt pistol hidden / shown / now visible 0")==1 &&
                   lvLast("Locker / belt pistol attach point 2 enabled / now visible 0") && pointShows==points+1 && stockCalls==stocks);
            lvAt(600);
            expect(lvLast("Locker / belt pistol still hidden / gave up") && !objectVisible &&
                   lvLines("Locker / belt pistol hidden context / item 5875b5dc / slot 2 / locker outfit 0")==1 &&
                   lockerVisual.beltWatchSlot==2 && lockerVisual.beltWatchSeen==LockerVisual::SeenHidden);
            for(int i=0;i<4;++i)lvAt(600);
            lvAt(LockerVisual::beltWatchMs);lvAt(LockerVisual::beltWatchMs);
            expect(pointShows==points+1 && shows==showCount+1 && stockCalls==stocks && reseats==exitReseats &&
                   !lvLines("Locker / belt pistol re-seat on foot / slot 2 / item 5875b5dc / recovery 1 of 3"));
        }
        // Guards at the readback: something in hand, the object gone, the pistol changed. Nothing written.
        struct LvGuard {unsigned hand,slot,item;const char* why;};
        for(const auto& lvCase:{LvGuard{0x1b06d571u,2,0x5875b5dcu,"hand busy"},LvGuard{lvUnarmed,3,0x5875b5dcu,"object changed"},
                               LvGuard{lvUnarmed,2,lvOrdinary,"pistol moved"}}){
            const auto points=pointShows;
            showSticks=true;pointFixes=true;k17Exit();
            objectVisible=false;handItem=lvCase.hand;objectSlot=lvCase.slot;beltItem=lvCase.item;
            lvAt(600);
            char lvWhy[80];sprintf_s(lvWhy,"Locker / belt pistol readback skipped / %s",lvCase.why);
            expect(lvLines(lvWhy)==1 && pointShows==points && !lockerVisual.shownWeapon.valid());
            handItem=lvUnarmed;objectSlot=2;beltItem=0x5875b5dcu;lvAt(600);
        }
        // Point native unavailable: no call, and an honest give-up.
        {
            const auto points=pointShows;
            const auto lvPointExists=vh::runtime.exists;
            vh::runtime.exists=[](uint64_t id)->BOOL{return id!=LockerVisual::pointVisible;};
            showSticks=false;k17Exit();
            expect(lvLast("Locker / belt pistol hidden / shown / now visible 0"));
            lvAt(600);
            expect(lvLast("Locker / belt pistol still hidden / gave up") && pointShows==points);
            vh::runtime.exists=lvPointExists;
        }
        // Test 7 read-only belt probe: one line at each divergence, taken before any show or re-seat,
        // capped per duty. Recovery behaviour and its call counts are unchanged.
        {
            auto lvIndex=[](const char* text){
                return std::find(fleetSamples.begin(),fleetSamples.end(),std::string(text))-fleetSamples.begin();};
            auto lvProbes=[](){ // divergence probes only; ride-start snapshots have their own cap
                return std::count_if(fleetSamples.begin(),fleetSamples.end(),[](const auto& line){
                    return line.find("Locker / belt probe / ")==0 && line.find("Locker / belt probe / ride start / ")!=0;});};
            // Hidden before mutation: the snapshot reads visible 0 although the show then takes (now visible 1).
            lockerVisual.probes=0;lockerVisual.rideProbes=0;lvHeld=true;lvScenario=true;
            showSticks=true;pointFixes=true;k17Exit();
            // Test 7 00:37:01: hidden before our exit re-seat. The ride-start snapshot says whether it was already
            // hidden as the ride began (here: yes), so a later run tells entry from ride from exit.
            const char* rideProbe="Locker / belt probe / ride start / slot 2 / item 5875b5dc / hand 5595784f / object current / visible 0 / script 1 / alpha 255 / attached 1 / outfit 0 / held 1 / scenario 1";
            expect(lvLines(rideProbe)==1 && lockerVisual.rideProbes==1 && lockerVisual.probes==2);
            lockerVisual.rideProbes=LockerVisual::maxRideProbes; // capped: no more ride snapshots
            const char* reseatProbe="Locker / belt probe / before re-seat / slot 2 / item 5875b5dc / hand 5595784f / object current / visible 0 / script 1 / alpha 255 / attached 1 / outfit 0 / held 1 / scenario 1";
            const char* showProbe="Locker / belt probe / before show / slot 2 / item 5875b5dc / hand 5595784f / object same / visible 0 / script 1 / alpha 255 / attached 1 / outfit 0 / held 1 / scenario 1";
            expect(lvLines(reseatProbe)==1 && lvIndex(reseatProbe)<lvIndex("Locker / exit / owned 1 / hand 5595784f / slot 3 0 / slot 2 1 / re-seated 2 / locker outfit 0 / seen 2 / belt 5875b5dc"));
            expect(lvLines(showProbe)==1 && lvIndex(showProbe)<lvIndex("Locker / belt pistol hidden / shown / now visible 1"));
            lvAt(600);lvAt(1500);
            expect(lvLast("Locker / belt pistol sustained / visible 1") && lvProbes()==2); // visible readbacks: no probe
            lvHeld=false;lvScenario=false;
            // Test 5 shape, nothing takes: same three calls as before, plus the hidden readback snapshot.
            {
                lockerVisual.probes=0;
                const auto points=pointShows,showCount=shows,stocks=stockCalls,reseatCount=reseats;
                showSticks=false;pointFixes=false;k17Exit();
                lvAt(600);
                expect(lvLines("Locker / belt probe / readback hidden / slot 2 / item 5875b5dc / hand 5595784f / object same / visible 0 / script 1 / alpha 255 / attached 1 / outfit 0 / held 0 / scenario 0")==1 &&
                       lvLast("Locker / belt pistol still hidden / gave up") && lvProbes()==3);
                expect(pointShows==points+1 && shows==showCount+1 && stockCalls==stocks && reseats==reseatCount+1);
                for(int i=0;i<4;++i)lvAt(600);
                expect(lvProbes()==3 && shows==showCount+1); // no per-tick reads
            }
            // Absent at readback: the object left the point. Entity reads are "?", never made on a stale handle.
            lockerVisual.probes=0;
            showSticks=true;pointFixes=true;k17Exit();
            objectSlot=3;lvAt(600);
            expect(lvLines("Locker / belt probe / readback changed / slot 2 / item 5875b5dc / hand 5595784f / object absent / visible ? / script ? / alpha ? / attached ? / outfit 0 / held 0 / scenario 0")==1 &&
                   lvLast("Locker / belt pistol readback skipped / object changed"));
            objectSlot=2;lvAt(600);
            // Replaced while watched: logged and followed (same slot, same item, freshly read); nothing shown.
            lockerVisual.probes=0;
            k17Exit();lvAt(600);lvAt(1500);
            expect(lockerVisual.beltWatch.valid());
            {
                const auto showCount=shows;
                lvReplaced=true;lvAt(LockerVisual::beltWatchMs);
                expect(lvLines("Locker / belt probe / watch changed / slot 2 / item 5875b5dc / hand 5595784f / object replaced / visible 1 / script 1 / alpha 255 / attached 1 / outfit 0 / held 0 / scenario 0")==1 &&
                       lvLast("Locker / belt watch / following replaced object / slot 2") &&
                       lockerVisual.beltWatch.a==903 && lockerVisual.beltWatchSeen==LockerVisual::SeenVisible && shows==showCount);
                lvAt(LockerVisual::beltWatchMs); // still the same followed object: silent
                expect(lvLines("Locker / belt watch / following replaced object / slot 2")==1 && lockerVisual.beltWatch.a==903);
                lvReplaced=false;
            }
            // Hidden while watched, recoveries already used: snapshot, then the same capped line.
            lockerVisual.probes=0;
            k17Exit();lvAt(600);lvAt(1500);
            {
                const auto showCount=shows;
                lockerVisual.beltRecoveries=LockerVisual::maxBeltRecoveries;
                objectVisible=false;lvAt(LockerVisual::beltWatchMs);
                expect(lvIndex("Locker / belt probe / watch hidden / slot 2 / item 5875b5dc / hand 5595784f / object same / visible 0 / script 1 / alpha 255 / attached 1 / outfit 0 / held 0 / scenario 0")<
                       lvIndex("Locker / belt pistol lost on foot / 3 recoveries used") &&
                       lvLines("Locker / belt pistol lost on foot / 3 recoveries used")==1 && shows==showCount);
            }
            // Optional reads unavailable: explicit "?", and the recovery path runs exactly as before.
            {
                lockerVisual.probes=0;
                const auto lvProbeExists=vh::runtime.exists;
                vh::runtime.exists=[](uint64_t id)->BOOL{
                    return id!=LockerVisual::scriptVisible && id!=LockerVisual::entityAlpha && id!=LockerVisual::attachedTo &&
                           id!=LockerVisual::carried && id!=LockerVisual::usingScenario;};
                showSticks=false;pointFixes=true;k17Exit();
                expect(lvLines("Locker / belt probe / before show / slot 2 / item 5875b5dc / hand 5595784f / object same / visible 0 / script ? / alpha ? / attached ? / outfit 0 / held ? / scenario ?")==1 &&
                       lvLast("Locker / belt pistol attach point 2 enabled / now visible 1"));
                vh::runtime.exists=lvProbeExists;
                lvAt(600);lvAt(1500);
                expect(lvLast("Locker / belt pistol sustained / visible 1"));
            }
            // Capped per duty: no further snapshots.
            lockerVisual.probes=LockerVisual::maxProbes;
            showSticks=false;pointFixes=true;k17Exit();
            expect(lvProbes()==0 && lvLines("Locker / belt pistol hidden / shown / now visible 0")==1);
            lvAt(600);lvAt(1500);
        }
        // Test 7: a hidden belt pistol on foot (Test 6 ES9, 22:28:30) after show + point fail gets ONE same-slot
        // re-seat per episode, after settling, with every read fresh. Never another slot, item or the hand.
        {
            auto footHidden=[&](unsigned item){
                fleetSamples.clear();lockerVisual.stopWatch();lockerVisual.footReseatUsed=false;lockerVisual.beltRecoveries=0;
                beltItem=item;slotWithService=2;objectSlot=2;objectVisible=false;showSticks=false;pointFixes=false;
                handItem=lvUnarmed;lvAt(100);
                handItem=item;lvAt(100);handItem=lvUnarmed;lvAt(100);lvAt(600); // vanilla put-away: show + point fail
                lvAt(600);
                expect(lvLast("Locker / belt pistol still hidden / re-seat queued") && lockerVisual.footReseatSlot==2 &&
                       !lvLines("Locker / belt pistol still hidden / gave up"));
            };
            // ES9: the re-seat brings the same object back.
            {
                const auto before=reseats,stocks=stockCalls,equips=handEquips;
                reseatShows=true;footHidden(lvEs9);
                lvAt(1000);
                expect(reseats==before+1 && lastReseat==2 && handItem==lvUnarmed && handEquips==equips &&
                       lvLines("Locker / belt pistol re-seat on foot / slot 2 / item 362c337e / recovery 1 of 3")==1);
                lvAt(600);
                expect(lvLast("Locker / belt pistol re-seat on foot / result / same object 1 / visible 1") && objectVisible &&
                       lockerVisual.beltWatchSeen==LockerVisual::SeenVisible && stockCalls==stocks);
                reseatShows=false;
            }
            // K17: the re-seat swaps in a new object; followed only because slot and item read back the same.
            {
                const auto before=reseats;
                reseatReplaces=true;footHidden(lvService);
                lvAt(1000);lvAt(600);
                expect(reseats==before+1 && lvLast("Locker / belt pistol re-seat on foot / result / same object 0 / visible 1") &&
                       lockerVisual.beltWatch.a==903 && lockerVisual.beltWatchSlot==2);
                reseatReplaces=false;lvReplaced=false;
            }
            // Still hidden after it: one re-seat per episode. Another failed put-away check doesn't repeat it.
            {
                const auto before=reseats;
                footHidden(lvService);
                lvAt(1000);lvAt(600);
                expect(reseats==before+1 && lvLast("Locker / belt pistol re-seat on foot / result / same object 1 / visible 0"));
                handItem=lvService;lvAt(100);handItem=lvUnarmed;lvAt(100);lvAt(600);lvAt(600);
                expect(lvLines("Locker / belt pistol still hidden / re-seat queued")==1 &&
                       lvLines("Locker / belt pistol still hidden / gave up")==1 && !lockerVisual.footReseatSlot);
                lvAt(1000);lvAt(600);lvAt(LockerVisual::beltWatchMs);
                expect(reseats==before+1 && lockerVisual.beltWatchSeen==LockerVisual::SeenHidden);
            }
            // Guards: busy states are re-checked twice, 1 s apart, then skipped; changes skip at once. No write.
            struct FootGuard {int kind;const char* why;bool busy;};
            for(const auto& guard:{FootGuard{0,"hand busy",true},FootGuard{1,"aiming",true},FootGuard{2,"item held",true},
                                   FootGuard{3,"scenario",true},FootGuard{4,"not owned",false},FootGuard{5,"already visible",false},
                                   FootGuard{6,"pistol changed",false},FootGuard{7,"object changed",false},
                                   FootGuard{8,"custody action",true},FootGuard{9,"recoveries used",false}}){
                const auto before=reseats,equips=handEquips;
                const auto savedStage=stage;const auto savedOfficer=officer;
                footHidden(lvService);
                switch(guard.kind){
                    case 8:stage=Custody::Arresting;officer=player;break; // an arrest by the player
                    case 9:lockerVisual.beltRecoveries=LockerVisual::maxBeltRecoveries;break; // budget spent meanwhile
                    case 0:handItem=0x1b06d571u;break;
                    case 1:aimingNow=true;break;
                    case 2:lvHeld=true;break;
                    case 3:lvScenario=true;break;
                    case 4:lvNotOwned=lvService;break;
                    case 5:objectVisible=true;break;
                    case 6:beltItem=lvOrdinary;break;
                    default:lvReplaced=true;break;
                }
                lvAt(1000);
                if(guard.busy){
                    expect(reseats==before && lockerVisual.footReseatSlot==2); // deferred, not skipped yet
                    lvAt(1000);lvAt(1000);
                }
                char skipped[96];sprintf_s(skipped,"Locker / belt pistol re-seat on foot skipped / %s",guard.why);
                expect(lvLines(skipped)==1 && reseats==before && handEquips==equips && !lockerVisual.footReseatSlot);
                lvAt(1000);lvAt(1000);
                expect(lvLines(skipped)==1 && reseats==before);
                handItem=lvUnarmed;aimingNow=false;lvHeld=false;lvScenario=false;lvNotOwned=0;beltItem=lvService;lvReplaced=false;
                objectVisible=false;stage=savedStage;officer=savedOfficer;
            }
            // Hidden, re-seated, still hidden; then the game swaps in a different object that is also hidden.
            // The new object starts unknown, so it gets the bounded show (not ignored), but no second re-seat.
            {
                const auto before=reseats;
                footHidden(lvService);
                lvAt(1000);lvAt(600);
                expect(reseats==before+1 && lockerVisual.beltWatchSeen==LockerVisual::SeenHidden && lockerVisual.beltWatch.a==901);
                const auto swapShows=shows;
                lvReplaced=true;lvReplacedVisible=false; // showSticks and pointFixes are still false
                lvAt(LockerVisual::beltWatchMs);
                expect(lvLines("Locker / belt watch / following replaced object / slot 2")==1 &&
                       lvLines("Locker / belt pistol found hidden on foot / recovery 2 of 3")==1 &&
                       lvLast("Locker / belt pistol attach point 2 enabled / now visible 0") && shows==swapShows+1);
                lvAt(600);
                expect(lvLast("Locker / belt pistol still hidden / gave up") && reseats==before+1 &&
                       lockerVisual.beltWatch.a==903 && lockerVisual.beltWatchSeen==LockerVisual::SeenHidden);
                lvAt(1000);lvAt(600);lvAt(LockerVisual::beltWatchMs);
                expect(reseats==before+1 && shows==swapShows+1); // known hidden again: no repeat, no equip
                lvReplaced=false;lvReplacedVisible=true;
            }
            // Readback skipped because the object changed: the exact slot and item stay watched (no object
            // assumed, nothing written then); the new object is read fresh and, hidden, gets the bounded show.
            {
                fleetSamples.clear();lockerVisual.stopWatch();lockerVisual.beltRecoveries=0;lockerVisual.footReseatUsed=false;
                showSticks=true;pointFixes=true;objectSlot=2;objectVisible=false;slotWithService=2;beltItem=lvService;
                handItem=lvService;lvAt(100);handItem=lvUnarmed;lvAt(100);lvAt(600);
                expect(lvLast("Locker / belt pistol hidden / shown / now visible 1"));
                const auto skipShows=shows,skipReseats=reseats;
                lvReplaced=true;lvReplacedVisible=false;lvAt(600);
                expect(lvLast("Locker / belt pistol readback skipped / object changed") && lockerVisual.beltWatchSlot==2 &&
                       lockerVisual.beltWatchItem==lvService && !lockerVisual.beltWatch.valid() &&
                       lockerVisual.beltWatchSeen==LockerVisual::SeenUnknown && shows==skipShows);
                lvAt(LockerVisual::beltWatchMs);
                expect(lvLines("Locker / belt pistol found hidden on foot / recovery 1 of 3")==1 &&
                       !lvLines("Locker / belt watch / following replaced object / slot 2") &&
                       lvLast("Locker / belt pistol hidden / shown / now visible 1") && shows==skipShows+1 && reseats==skipReseats);
                lvAt(600);lvAt(1500);
                expect(lvLast("Locker / belt pistol sustained / visible 1") && lockerVisual.beltWatch.a==903);
                lvReplaced=false;lvReplacedVisible=true;objectVisible=false;
            }
            // Uniform put on while standing unarmed: the belt is checked without a draw or exit.
            {
                fleetSamples.clear();lockerVisual.stopWatch();
                showSticks=true;pointFixes=true;objectSlot=2;objectVisible=false;slotWithService=2;beltItem=lvService;
                auto dressedAt=[&](ULONGLONG dt){lvNow+=dt;lockerVisual.update(player,true,lvNow,true);};
                dressedAt(100);
                expect(!lvLines("Locker / belt pistol hidden / shown / now visible 1"));
                dressedAt(600);
                expect(lvLines("Locker / belt pistol hidden / shown / now visible 1")==1 && objectVisible);
                dressedAt(600);dressedAt(1500);dressedAt(600);
                expect(lvLines("Locker / belt pistol hidden / shown / now visible 1")==1); // once per change
                lvAt(100);lvAt(600);lvAt(600);lvAt(1500); // taken off again: one more (visible) check
                expect(lvLines("Locker / belt pistol visible")==1);
            }
            // Watched from an unavailable object: a hidden object appearing later is caught, and brief
            // unreadable periods don't end the watch; three in a row do.
            {
                fleetSamples.clear();lockerVisual.stopWatch();lockerVisual.beltRecoveries=0;
                showSticks=true;objectSlot=0;objectVisible=false;
                handItem=lvService;lvAt(100);handItem=lvUnarmed;lvAt(100);lvAt(600);
                expect(lvLast("Locker / belt pistol object unavailable") && lockerVisual.beltWatchSlot==2 &&
                       lockerVisual.beltWatchSeen==LockerVisual::SeenUnknown);
                objectSlot=2;lvAt(LockerVisual::beltWatchMs);
                expect(lvLines("Locker / belt pistol found hidden on foot / recovery 1 of 3")==1 &&
                       lvLast("Locker / belt pistol hidden / shown / now visible 1") && objectVisible);
                lvAt(600);lvAt(1500);
                expect(lvLast("Locker / belt pistol sustained / visible 1") && lockerVisual.beltWatchSeen==LockerVisual::SeenVisible);
                failSlot=2;lvAt(LockerVisual::beltWatchMs);failSlot=-1;
                expect(lockerVisual.beltWatchSlot==2 && lockerVisual.beltWatchMisses==1);
                lvAt(LockerVisual::beltWatchMs);
                expect(lockerVisual.beltWatchMisses==0 && lockerVisual.beltWatchSlot==2);
                failSlot=2;
                for(int i=0;i<3;++i)lvAt(LockerVisual::beltWatchMs);
                failSlot=-1;
                expect(lvLines("Locker / belt watch ended / unreadable 3 periods")==1 && !lockerVisual.beltWatchSlot);
            }
            // Test 7 00:34:45: the K17 put away to slot 3 while the ES9 sits at slot 2. The check reads the slot
            // now holding the K17, not the first pistol found (it probed the ES9 at slot 2).
            {
                fleetSamples.clear();lockerVisual.stopWatch();lockerVisual.beltRecoveries=0;lockerVisual.footReseatUsed=false;
                showSticks=true;pointFixes=true;slotWithService=3;beltItem=lvService;otherItemSlot=2;otherItem=lvEs9;
                objectSlot=3;objectVisible=true;
                const auto twoShows=shows;
                handItem=lvService;lvAt(100);handItem=lvUnarmed;lvAt(100);lvAt(600);
                expect(lvLines("Locker / belt pistol visible")==1 && !lvLines("Locker / belt pistol object unavailable") &&
                       lockerVisual.beltWatchSlot==3 && lockerVisual.beltWatchItem==lvService && shows==twoShows);
                otherItemSlot=0;otherItem=0x1b06d571u;slotWithService=2;objectSlot=2;objectVisible=false;
            }
            // Test 7 00:34:24: alpha 0 with script 1 and attached 1 is the game's own fade. Not shown, not
            // re-seated, no recovery spent; watched, logged when shown again or faded again.
            {
                fleetSamples.clear();lockerVisual.stopWatch();lockerVisual.beltRecoveries=0;lockerVisual.footReseatUsed=false;
                showSticks=true;pointFixes=true;slotWithService=2;beltItem=lvEs9;objectSlot=2;objectVisible=false;lvAlpha=0;
                const auto fadeShows=shows,fadePoints=pointShows,fadeReseats=reseats;
                const char* fadedLine="Locker / belt pistol faded by game / alpha 0 / item 362c337e / slot 2 / not shown";
                handItem=lvEs9;lvAt(100);handItem=lvUnarmed;lvAt(100);lvAt(600);
                expect(lvLast(fadedLine) && lockerVisual.beltWatchSlot==2 &&
                       lockerVisual.beltWatchSeen==LockerVisual::SeenHidden && !lockerVisual.footReseatSlot);
                lvAt(600);lvAt(1000);lvAt(LockerVisual::beltWatchMs);
                expect(shows==fadeShows && pointShows==fadePoints && reseats==fadeReseats && !lockerVisual.beltRecoveries);
                lvAlpha=255;objectVisible=true;lvAt(LockerVisual::beltWatchMs);
                expect(lvLast("Locker / belt pistol visible again / slot 2") && lockerVisual.beltWatchSeen==LockerVisual::SeenVisible);
                lvAlpha=0;objectVisible=false;lvAt(LockerVisual::beltWatchMs);
                expect(lvLines(fadedLine)==2 && lockerVisual.beltWatchSeen==LockerVisual::SeenHidden &&
                       !lockerVisual.beltRecoveries && shows==fadeShows && reseats==fadeReseats);
                lvAlpha=255;beltItem=lvService;
            }
            // Test 9 02:11:53-02:12:00: after a game fade (no budget spent) the ES9 read alpha 255 / visible 0 and was never
            // re-checked. A sustained or partial fade and an unreadable alpha still spend nothing; alpha back at exactly 255
            // with the same object hidden is one new hidden episode (one recovery), then no repeat.
            {
                fleetSamples.clear();lockerVisual.stopWatch();lockerVisual.beltRecoveries=0;lockerVisual.footReseatUsed=false;
                showSticks=true;pointFixes=true;slotWithService=2;beltItem=lvEs9;objectSlot=2;objectVisible=false;lvAlpha=0;
                const auto fadeShows=shows,fadeReseats=reseats;
                handItem=lvEs9;lvAt(100);handItem=lvUnarmed;lvAt(100);lvAt(600);
                expect(lockerVisual.beltWatchSeen==LockerVisual::SeenHidden && lockerVisual.watchFaded);
                for(int i=0;i<3;++i)lvAt(LockerVisual::beltWatchMs); // sustained alpha 0
                lvAlpha=128;lvAt(LockerVisual::beltWatchMs);          // still fading
                const auto fadeExists=vh::runtime.exists;
                vh::runtime.exists=[](uint64_t id)->BOOL{return id!=LockerVisual::entityAlpha;};
                lvAlpha=255;lvAt(LockerVisual::beltWatchMs);          // alpha unreadable: no verdict
                vh::runtime.exists=fadeExists;
                expect(!lockerVisual.beltRecoveries && shows==fadeShows && reseats==fadeReseats && lockerVisual.watchFaded &&
                       lockerVisual.beltWatchSeen==LockerVisual::SeenHidden);
                lvAt(LockerVisual::beltWatchMs);                       // alpha 255 read, same object, still hidden
                expect(lvLines("Locker / belt pistol found hidden on foot / recovery 1 of 3")==1 && lockerVisual.beltRecoveries==1 &&
                       !lockerVisual.watchFaded && lvLast("Locker / belt pistol hidden / shown / now visible 1") && shows==fadeShows+1);
                lvAt(600);lvAt(1500);
                expect(lvLast("Locker / belt pistol sustained / visible 1") && reseats==fadeReseats);
                lvAt(LockerVisual::beltWatchMs);
                expect(lockerVisual.beltRecoveries==1 && shows==fadeShows+1);
                lockerVisual.stopWatch();beltItem=lvService;
            }
            // Test 9 exits (02:10:39, 02:12:00): K17 at slot 3, ES9 at slot 2. Slot 2 was always taken, so the ES9 was
            // re-seated and checked while the K17 was the one last put away. The remembered confirmed stow decides, in
            // either order; two pistols with no confirmed stow (a newer put-away never found) write nothing.
            {
                auto twoExit=[&](){
                    fleetSamples.clear();
                    lvNow=lockerVisual.poll+1000;
                    officerCar=car;lockerVisual.update(player,true,lvNow);
                    officerCar={};lvAt(200);lvAt(400);
                };
                lockerVisual.stopWatch();lockerVisual.beltRecoveries=0;lockerVisual.footReseatUsed=false;
                showSticks=true;pointFixes=true;handItem=lvUnarmed;
                // K17 put away last, confirmed at slot 3; the ES9 (object 904) at slot 2.
                slotWithService=3;beltItem=lvService;objectSlot=3;objectVisible=true;
                otherItemSlot=2;otherItem=lvEs9;lvOtherObject=true;lvOtherVisible=false;
                handItem=lvService;lvAt(100);handItem=lvUnarmed;lvAt(100);lvAt(600);
                expect(lockerVisual.stowItem==lvService && lockerVisual.stowSlot==3);
                auto twoBefore=reseats;
                twoExit(); // the equip mock fails any re-seat of the ES9 here
                expect(reseats==twoBefore+1 && lastReseat==3 && lockerVisual.stowSlot==3 &&
                       fleetSamples.back()=="Locker / exit / owned 1 / hand 5595784f / slot 3 1 / slot 2 0 / re-seated 3 / locker outfit 0 / seen 3 / belt 5875b5dc");
                lvAt(600);
                expect(lvLines("Locker / exit recheck / slot 3 holds pistol 1 / hand 5595784f")==1 && lvLast("Locker / belt pistol visible"));
                // Test 1 (Jason): only the chosen point was ever checked. The ES9's point gets the same visibility check
                // after the first ends (here hidden, then shown): no re-seat or equip of its own; the K17's watch is kept.
                expect(lockerVisual.beltOther==2 && lockerVisual.beltOtherItem==lvEs9 && lockerVisual.beltWatchSlot==3);
                {
                    const auto otherShows=shows,otherEquips=handEquips;
                    lvAt(600);
                    expect(lvLines("Locker / second belt point check / slot 2 / item 362c337e")==1 &&
                           lvLast("Locker / belt pistol hidden / shown / now visible 1") && shows==otherShows+1 && lvOtherVisible &&
                           lockerVisual.secondSlot==2);
                    lvAt(600);lvAt(1500);
                    expect(lvLast("Locker / belt pistol sustained / visible 1") && lockerVisual.beltWatchSlot==3 &&
                           lockerVisual.beltWatch.a==901 && !lockerVisual.secondSlot && !lockerVisual.beltOther &&
                           reseats==twoBefore+1 && handEquips==otherEquips && shows==otherShows+1);
                }
                // ES9 put away last (second trip): its point is taken; the K17 at slot 3 is left alone.
                slotWithService=2;beltItem=lvEs9;objectSlot=2;objectVisible=true;otherItemSlot=3;otherItem=lvService;
                handItem=lvEs9;lvAt(100);handItem=lvUnarmed;lvAt(100);lvAt(600);
                expect(lockerVisual.stowItem==lvEs9 && lockerVisual.stowSlot==2);
                twoBefore=reseats;
                twoExit();
                expect(reseats==twoBefore+1 && lastReseat==2 &&
                       fleetSamples.back()=="Locker / exit / owned 1 / hand 5595784f / slot 3 1 / slot 2 0 / re-seated 2 / locker outfit 0 / seen 3 / belt 362c337e");
                lvAt(600);
                // A newer put-away never confirmed on the belt: the older memory is stale, so no write and no restore.
                fleetSamples.clear();
                handItem=lvOrdinary;lvAt(100);handItem=lvUnarmed;lvAt(100);lvAt(600);lvAt(400);lvAt(400);
                expect(lvLines("Locker / put-away belt check / no pistol read on belt after 3 reads")==1 &&
                       lockerVisual.stowItem==lvOrdinary && !lockerVisual.stowSlot);
                // Test 1 (Jason): with no confirmed stow neither point was checked. Still no re-seat or restore, but both points
                // get the visibility check: slot 2 first, then slot 3 (the K17, hidden here) once slot 2's check has ended.
                twoBefore=reseats;
                const auto twoShows=shows,twoEquips=handEquips;
                lvOtherVisible=false;
                twoExit();
                expect(reseats==twoBefore && !lockerVisual.missingSlot && lockerVisual.beltSlot==2 && lockerVisual.beltOther==3 &&
                       lvLines("Locker / exit / two belt pistols / slot 2 362c337e / slot 3 5875b5dc / remembered stow 22d8fe39 confirmed 0 / no re-seat / both points checked")==1 &&
                       fleetSamples.back()=="Locker / exit / owned 1 / hand 5595784f / slot 3 1 / slot 2 0 / re-seated 0 / locker outfit 0 / seen 3 / belt 00000000");
                lvAt(600);
                expect(lvLast("Locker / belt pistol visible") && lockerVisual.beltWatchSlot==2 && shows==twoShows &&
                       !lvLines("Locker / second belt point check / slot 3 / item 5875b5dc")); // not in the same tick
                lvAt(600);
                expect(lvLines("Locker / second belt point check / slot 3 / item 5875b5dc")==1 &&
                       lvLast("Locker / belt pistol hidden / shown / now visible 1") && shows==twoShows+1 && lvOtherVisible);
                lvAt(600);lvAt(1500);
                expect(lvLast("Locker / belt pistol sustained / visible 1") && lockerVisual.beltWatchSlot==2 &&
                       reseats==twoBefore && handEquips==twoEquips && stockCalls==0);
                // Nothing takes on the second point: one attach-point call for that point, then it gives up. No re-seat or
                // equip; slot 2's watch and its re-seat episode are left as they were.
                {
                    showSticks=false;pointFixes=false;lvOtherVisible=false;
                    const auto points=pointShows;
                    twoExit();lvAt(600);lvAt(600);
                    expect(lvLast("Locker / belt pistol attach point 3 enabled / now visible 0") && pointShows==points+1 && pointSlot==3);
                    lvAt(600);
                    expect(lvLast("Locker / belt pistol still hidden / gave up") && lockerVisual.beltWatchSlot==2 &&
                           lockerVisual.beltWatchSeen==LockerVisual::SeenVisible && !lockerVisual.footReseatSlot &&
                           !lockerVisual.footReseatUsed && !lockerVisual.secondSlot && reseats==twoBefore && handEquips==twoEquips &&
                           !lvOtherVisible);
                    lvAt(1000);lvAt(600);
                    expect(reseats==twoBefore && handEquips==twoEquips && pointShows==points+1);
                    showSticks=true;pointFixes=true;
                }
                // The second point changed before its turn (the K17 drawn): skipped, nothing shown.
                {
                    const auto changedShows=shows;
                    twoExit();lvAt(600);
                    otherItemSlot=0;lvAt(600);
                    expect(lvLines("Locker / second belt point check skipped / slot 3 / item 00000000 / exit read 5875b5dc / other 362c337e")==1 &&
                           shows==changedShows && !lockerVisual.beltOther && !lockerVisual.secondSlot);
                    otherItemSlot=3;
                }
                lockerVisual.stopWatch();
                otherItemSlot=0;otherItem=0x1b06d571u;lvOtherObject=false;lvOtherVisible=false;
                slotWithService=2;beltItem=lvService;objectSlot=2;objectVisible=false;
            }
            // Test 7: the seven police models are new player peds (uniformPed), not Jason/Lucia dressed in place.
            // Only the latter counted as the locker uniform, so a switched-in police ped (a new owner, state reset)
            // never got the initial belt check. Each police ped now does, at its own slot; the parked story ped
            // is never read (the mock accepts reads only on the current player handle).
            {
                const Ped storyMe=player,savedUniform=uniformPed,savedOwner=jasonLocker.owner;
                jasonLocker.owner={};uniformPed={};
                expect(!wearsLockerUniform(storyMe) && !wearsLockerUniform(Ped{}));
                showSticks=true;pointFixes=true;objectSlot=0;otherItemSlot=0;slotWithService=3;beltItem=lvEs9;handItem=lvUnarmed;
                for(const Ped copPed:{Ped{4101,1},Ped{4102,1}}){
                    fleetSamples.clear();
                    uniformPed=copPed;player=copPed;
                    expect(wearsLockerUniform(copPed) && !wearsLockerUniform(storyMe));
                    lvNow+=100;lockerVisual.update(copPed,true,lvNow,wearsLockerUniform(copPed));
                    expect(lockerVisual.owner==copPed && lockerVisual.holsterCheckAt==lvNow+600);
                    lvNow+=600;lockerVisual.update(copPed,true,lvNow,wearsLockerUniform(copPed));
                    expect(lvLines("Locker / belt pistol object unavailable")==1 &&
                           lockerVisual.beltWatchSlot==3 && lockerVisual.beltWatchItem==lvEs9);
                }
                // Back in the story character: not a uniform, so no check on the switch.
                uniformPed={};player=storyMe;fleetSamples.clear();
                expect(!wearsLockerUniform(player));
                lvNow+=100;lockerVisual.update(player,true,lvNow,wearsLockerUniform(player));
                expect(lockerVisual.owner==player && !lockerVisual.holsterCheckAt);
                lvNow+=700;lockerVisual.update(player,true,lvNow,wearsLockerUniform(player));
                expect(!lvLines("Locker / belt pistol object unavailable") && !lockerVisual.beltWatchSlot);
                uniformPed=savedUniform;jasonLocker.owner=savedOwner;beltItem=lvService;slotWithService=2;
            }
            // Test 9: the stubborn hide (Tests 7/8: attached, alpha 255, script 1, visible 0 after show, attach point
            // and re-seat). Only after the existing recovery ends hidden: one cosmetic copy of the slot object's own
            // model, parented to it, deleted on any change. No equip, no further show of the original, no inventory.
            {
                const auto lvPriorSpawn=vh::runtime.spawnObject;
                vh::runtime.spawnObject=[](uint64_t key,Vector3,Object* out)->BOOL{
                    expect(key==lvSourceModel); // the slot object's own model, never a guessed key
                    ++lvSpawns;lvCopyAlive=true;lvCopyShown=true;lvCopyAttached=false;*out=lvSpawnHandle;
                    if(lvSpawnSwapsPlayer)activePlayer=civilian; // another ped became the player during the yield
                    return TRUE;};
                auto dressed=[&](ULONGLONG dt){lvNow+=dt;lockerVisual.update(player,true,lvNow,true);};
                auto beltReset=[&](){
                    lockerVisual.stopWatch();lockerVisual.beltRecoveries=0;lockerVisual.footReseatUsed=false;lockerVisual.copies=0;
                    lockerVisual.holsterCheckAt=0;lockerVisual.beltSlot=0;lockerVisual.footReseatSlot=0;lockerVisual.shownWeapon={};
                    lockerVisual.outfitNow=true;
                    showSticks=false;pointFixes=false;objectVisible=false;objectSlot=2;slotWithService=2;beltItem=lvService;
                    handItem=lvUnarmed;otherItemSlot=0;lvReplaced=false;lvAlpha=255;lvScriptVisible=true;lvAttached=true;
                    lvCopyCarriable=false;lvSourceCarriable=false;lvModelObject=true;lvAttachWorks=true;lvSpawnModel=lvSourceModel;
                };
                auto copyNow=[&](){lockerVisual.queueCopy(Entity{901,1},2,lvService,lvNow);dressed(1000);};
                // Test 7 00:37:01 in uniform: exit re-seat, show and point fail, read back hidden: gave up, then one copy.
                beltReset();fleetSamples.clear();
                const auto equips=handEquips,showCount=shows;
                lvNow=lockerVisual.poll+1000;
                officerCar=car;lockerVisual.update(player,true,lvNow,true);officerCar={};
                dressed(200);dressed(400);dressed(600);dressed(600);
                expect(lvLines("Locker / belt pistol still hidden / gave up")==1 && lockerVisual.copySlot==2 && !lockerVisual.copy.valid());
                const auto reseatCount=reseats,spawnCount=lvSpawns,erases=lvCopyErases;
                dressed(1000);
                expect(lvSpawns==spawnCount+1 && lockerVisual.copy.a==950 && lvCopyAttached && lvCopyShown &&
                       lvLast("Locker / belt copy shown / slot 2 / item 5875b5dc / model 1122334455667788 / copy 1 of 3"));
                expect(reseats==reseatCount && handEquips==equips && shows==showCount+1 && !objectVisible);
                // Checked every tick, not only on the 100 ms poll: a hand change deletes it at once.
                handItem=lvService;lvNow+=1;lockerVisual.update(player,true,lvNow,true);
                expect(!lvCopyAlive && lvCopyErases==erases+1 && lvLast("Locker / belt copy removed / hand changed") &&
                       !lockerVisual.copySlot);
                handItem=lvUnarmed;
                // The game shows the original again (native recovery): the copy goes.
                copyNow();
                expect(lockerVisual.copy.a==950 && lvLast("Locker / belt copy shown / slot 2 / item 5875b5dc / model 1122334455667788 / copy 2 of 3"));
                objectVisible=true;dressed(1);
                expect(!lvCopyAlive && lvLast("Locker / belt copy removed / original visible"));
                objectVisible=false;
                // A vehicle: gone before the ride.
                copyNow();
                officerCar=car;lvNow+=1;lockerVisual.update(player,true,lvNow,true);officerCar={};
                expect(!lvCopyAlive && lvLast("Locker / belt copy removed / vehicle"));
                // Capped per duty: a fourth isn't even queued.
                copyNow();
                expect(lvSpawns==spawnCount+3 && !lockerVisual.copySlot && !lockerVisual.copy.valid());
                // Off duty.
                beltReset();copyNow();
                lvNow+=1;lockerVisual.update(player,false,lvNow,true);
                expect(!lvCopyAlive && lvLast("Locker / belt copy removed / off duty"));
                lockerVisual.update(player,true,lvNow,true);
                // Refused before any spawn, both slots traced: each reason, nothing spawned, nothing written.
                struct CopyGuard {int kind;const char* why;};
                for(const auto& guard:{CopyGuard{0,"not the stubborn hide"},CopyGuard{1,"not the stubborn hide"},CopyGuard{2,"not owned"},
                                       CopyGuard{3,"hand not empty"},CopyGuard{4,"duplicate on other slot"},CopyGuard{5,"other slot unreadable"},
                                       CopyGuard{6,"model not a plain object"},CopyGuard{7,"source carriable"},CopyGuard{8,"item held"},
                                       CopyGuard{9,"object changed"},CopyGuard{10,"pistol changed"},CopyGuard{11,"original visible"},
                                       CopyGuard{12,"other pistol visible"}}){
                    beltReset();
                    const auto spawnsBefore=lvSpawns,reseatsBefore=reseats;
                    lockerVisual.queueCopy(Entity{901,1},2,lvService,lvNow);
                    switch(guard.kind){
                        case 0:lvAlpha=0;break;                                   // the game's own fade (ES9, Test 7)
                        case 1:lvScriptVisible=false;break;
                        case 2:lvNotOwned=lvService;break;
                        case 3:handItem=0x1b06d571u;break;
                        case 4:otherItemSlot=3;otherItem=lvService;break;         // the same pistol at both points
                        case 5:failSlot=3;otherItemSlot=3;lvOtherObject=true;break; // unreadable, with an object there
                        case 6:lvModelObject=false;break;
                        case 7:lvSourceCarriable=true;break;
                        case 8:lvHeld=true;break;
                        case 9:lvReplaced=true;break;
                        case 10:beltItem=0;break;                                 // the gun is gone from the slot
                        case 11:objectVisible=true;break;
                        default:otherItemSlot=3;otherItem=lvEs9;lvOtherObject=true;lvOtherVisible=true;break; // ES9 shown at 3
                    }
                    dressed(1000);
                    char skipped[112];sprintf_s(skipped,"Locker / belt copy skipped / %s / slot 2 / item 5875b5dc",guard.why);
                    expect(lvLast(skipped) && lvSpawns==spawnsBefore && reseats==reseatsBefore &&
                           !lockerVisual.copySlot && !lockerVisual.copy.valid());
                    lvNotOwned=0;handItem=lvUnarmed;otherItemSlot=0;otherItem=0x1b06d571u;failSlot=-1;lvHeld=false;
                    lvOtherObject=false;lvOtherVisible=false;
                }
                // Test #10 (Jason, quiet exit): the other point read ffffffff with no object on it. That is an empty
                // point, so the copy goes ahead instead of "other slot unreadable"; it stays up while that holds.
                {
                    beltReset();fleetSamples.clear();failSlot=3;
                    const auto spawnsBefore=lvSpawns;
                    copyNow();
                    expect(lvSpawns==spawnsBefore+1 && lockerVisual.copy.a==950 &&
                           !lvLines("Locker / belt copy skipped / other slot unreadable / slot 2 / item 5875b5dc") &&
                           lvLast("Locker / belt copy shown / slot 2 / item 5875b5dc / model 1122334455667788 / copy 1 of 3"));
                    dressed(100);
                    expect(lvCopyAlive && lockerVisual.copy.a==950);
                    failSlot=-1;handItem=lvService;dressed(1);handItem=lvUnarmed;
                    expect(!lvCopyAlive && lvLast("Locker / belt copy removed / hand changed"));
                }
                // After the spawn's yield: not ours (left alone), carriable or not attached (deleted).
                struct PostSpawn {int kind;const char* line;bool erased;};
                for(const auto& spawnCase:{PostSpawn{0,"Locker / belt copy gone / copy unverified / nothing deleted",false},
                                      PostSpawn{1,"Locker / belt copy removed / copy carriable",true},
                                      PostSpawn{2,"Locker / belt copy removed / attach failed",true}}){
                    beltReset();
                    const auto erasesBefore=lvCopyErases;
                    if(spawnCase.kind==0)lvSpawnModel=0x9999ull;
                    if(spawnCase.kind==1)lvCopyCarriable=true;
                    if(spawnCase.kind==2)lvAttachWorks=false;
                    copyNow();
                    expect(lvLast(spawnCase.line) && lvCopyErases==erasesBefore+(spawnCase.erased?1u:0u) && !lockerVisual.copy.valid());
                    lvCopyAlive=false;
                }
                // The spawn hands back the original's own handle: never hidden or deleted (the erase mock rejects 901).
                {
                    beltReset();
                    const auto erasesBefore=lvCopyErases;
                    lvSpawnHandle=Entity{901,1};copyNow();lvSpawnHandle=Entity{950,1};
                    expect(lvLast("Locker / belt copy gone / copy unverified / nothing deleted") && lvCopyErases==erasesBefore &&
                           !lockerVisual.copy.valid());
                    lvCopyAlive=false;
                }
                // Another ped became the player during the spawn's yield: our copy is deleted, nothing attached.
                {
                    beltReset();
                    const auto erasesBefore=lvCopyErases,activeReads=lvActiveSlotReads;
                    const bool aliveBefore=alive;
                    alive=true; // the new active ped (civilian) exists: its slots are checked for aliases too
                    lvSpawnSwapsPlayer=true;copyNow();lvSpawnSwapsPlayer=false;activePlayer=player;alive=aliveBefore;
                    expect(lvLines("Locker / belt copy removed / player changed")==1 && lvCopyErases==erasesBefore+1 &&
                           !lvCopyAttached && !lockerVisual.copy.valid() && lvActiveSlotReads==activeReads+3);
                }
                // Player switch with a stale owner: the old owner (civilian, 20) no longer exists, so its slots are never
                // read (the slot mock accepts only the current player). The new player's slots are checked instead.
                {
                    const bool savedAlive=alive;
                    auto staleSwitch=[&](Entity source,Entity made){
                        beltReset();fleetSamples.clear();
                        lockerVisual.owner=civilian;lockerVisual.copy=made;lockerVisual.copySource=source;
                        lockerVisual.copySlot=2;lockerVisual.copyItem=lvService;lockerVisual.copyModel=lvSourceModel;
                        lvCopyAlive=true;lvCopyShown=true;alive=false;activePlayer=player;
                        lvNow+=1;lockerVisual.update(player,true,lvNow,true);
                        alive=savedAlive;
                    };
                    // Our copy (950): verified and deleted. The stale civilian is never read (the slot mock fails on it).
                    const auto erasesBefore=lvCopyErases,activeReads=lvActiveSlotReads;
                    staleSwitch(Entity{901,1},Entity{950,1});
                    expect(lvLines("Locker / belt copy removed / off duty")==1 && lvCopyErases==erasesBefore+1 &&
                           !lvCopyAlive && lockerVisual.owner==player && !lockerVisual.copy.valid() &&
                           lvActiveSlotReads==activeReads);
                    // The handle is the new player's own slot-2 weapon object (901): never hidden or deleted.
                    staleSwitch(Entity{905,1},Entity{901,1});
                    expect(lvLines("Locker / belt copy gone / off duty / nothing deleted")==1 && lvCopyErases==erasesBefore+1 &&
                           !lockerVisual.copy.valid());
                    lvCopyAlive=false;
                }
                // While live: the original fades, detaches, or another pistol is shown: the copy goes at once.
                struct LiveDrop {int kind;const char* line;};
                for(const auto& liveDrop:{LiveDrop{0,"Locker / belt copy removed / original faded"},
                                      LiveDrop{1,"Locker / belt copy removed / original detached"},
                                      LiveDrop{2,"Locker / belt copy removed / other pistol visible"}}){
                    beltReset();copyNow();
                    expect(lockerVisual.copy.a==950 && lvCopyShown);
                    if(liveDrop.kind==0)lvAlpha=0;
                    if(liveDrop.kind==1)lvAttached=false;
                    if(liveDrop.kind==2){otherItemSlot=3;otherItem=lvEs9;lvOtherObject=true;lvOtherVisible=true;}
                    dressed(1);
                    expect(!lvCopyAlive && lvLast(liveDrop.line));
                    otherItemSlot=0;otherItem=0x1b06d571u;lvOtherObject=false;lvOtherVisible=false;
                }
                // Test 8 on foot (K17 stowed, same object hidden, show and point failed): the existing re-seat runs
                // first; when it reads back hidden too, the copy is queued and shown.
                {
                    beltReset();fleetSamples.clear();
                    const auto reseatsBefore=reseats;
                    handItem=lvUnarmed;dressed(100);
                    handItem=lvService;dressed(100);handItem=lvUnarmed;dressed(100);dressed(600); // put-away: show + point fail
                    dressed(600);
                    expect(lvLast("Locker / belt pistol still hidden / re-seat queued") && !lockerVisual.copySlot);
                    dressed(1000);dressed(600);
                    expect(reseats==reseatsBefore+1 && lockerVisual.copySlot==2 &&
                           lvLast("Locker / belt pistol re-seat on foot / result / same object 1 / visible 0"));
                    dressed(1000);
                    expect(lvLast("Locker / belt copy shown / slot 2 / item 5875b5dc / model 1122334455667788 / copy 1 of 3") &&
                           reseats==reseatsBefore+1);
                    handItem=lvService;dressed(1);handItem=lvUnarmed;
                    expect(!lvCopyAlive && lvLast("Locker / belt copy removed / hand changed"));
                }
                // Test 9 review: a custody action ("busy") ended the queued copy for good. Test 10: a tackle and arrest
                // held the exit ~16 s, past three 1 s re-checks. Busy now waits up to 30 s in total on the same hidden
                // object, logged once, nothing spawned meanwhile; a newer put-away clears a queued copy before any spawn.
                {
                    beltReset();fleetSamples.clear();
                    const auto savedStage=stage;const auto savedOfficer=officer;
                    const auto spawnsBefore=lvSpawns;
                    stage=Custody::Arresting;officer=player;
                    copyNow();
                    expect(lvLast("Locker / belt copy deferred / busy / slot 2 / item 5875b5dc / up to 30 s") &&
                           lockerVisual.copySlot==2 && lvSpawns==spawnsBefore);
                    stage=savedStage;officer=savedOfficer;
                    dressed(1000);
                    expect(lvSpawns==spawnsBefore+1 && lockerVisual.copy.a==950 &&
                           lvLast("Locker / belt copy shown / slot 2 / item 5875b5dc / model 1122334455667788 / copy 1 of 3"));
                    handItem=lvService;dressed(1);handItem=lvUnarmed;
                    expect(!lvCopyAlive && lvLast("Locker / belt copy removed / hand changed"));
                    // Test 10: an arrest busy for 16 s, then over: one copy, re-checked from scratch, after it.
                    beltReset();fleetSamples.clear();stage=Custody::Arresting;officer=player;
                    copyNow();
                    for(int i=0;i<16;++i)dressed(1000);
                    expect(lvSpawns==spawnsBefore+1 && lockerVisual.copySlot==2 && !lockerVisual.copy.valid() &&
                           lvLines("Locker / belt copy deferred / busy / slot 2 / item 5875b5dc / up to 30 s")==1);
                    stage=savedStage;officer=savedOfficer;
                    dressed(1000);
                    expect(lvSpawns==spawnsBefore+2 && lockerVisual.copy.a==950 &&
                           lvLast("Locker / belt copy shown / slot 2 / item 5875b5dc / model 1122334455667788 / copy 1 of 3"));
                    handItem=lvService;dressed(1);handItem=lvUnarmed;
                    // Busy past the 30 s bound: skipped as before, nothing spawned.
                    beltReset();fleetSamples.clear();stage=Custody::Arresting;officer=player;
                    copyNow();
                    for(int i=0;i<29;++i)dressed(1000);
                    expect(lockerVisual.copySlot==2 && !lvLines("Locker / belt copy skipped / busy / slot 2 / item 5875b5dc"));
                    dressed(1000);
                    expect(lvLines("Locker / belt copy deferred / busy / slot 2 / item 5875b5dc / up to 30 s")==1 &&
                           lvLast("Locker / belt copy skipped / busy / slot 2 / item 5875b5dc") &&
                           !lockerVisual.copySlot && lvSpawns==spawnsBefore+2);
                    stage=savedStage;officer=savedOfficer;
                    // A newer put-away: the queued copy is stale and cleared, never spawned.
                    beltReset();
                    lockerVisual.queueCopy(Entity{901,1},2,lvService,lvNow);
                    expect(lockerVisual.copySlot==2);
                    handItem=lvService;dressed(100);handItem=lvUnarmed;dressed(100);
                    expect(!lockerVisual.copySlot && !lockerVisual.copyAt && lvSpawns==spawnsBefore+2);
                }
                // R10 16:48:16 (Jason dressed): after the exit slot 3's 5875b5dc stayed hidden and the copy (live model
                // e612820e3be5e777) was shown there, a flat gun on his back. Same exit here: none for story Jason, on the exit or
                // a later put-away. The same exit in Lucia's outfit keeps the fallback (control).
                {
                    const Ped jcOwner=jasonLocker.owner;
                    const unsigned jcWho=jasonLocker.who;
                    auto jcWear=[&](uint64_t record){jasonLocker.owner=player;jasonLocker.who=unsigned(record);};
                    auto jcExit=[&](bool nativeShown){
                        beltReset();fleetSamples.clear();
                        slotWithService=3;objectSlot=3;objectVisible=nativeShown;
                        lvNow=lockerVisual.poll+1000;
                        officerCar=car;lockerVisual.update(player,true,lvNow,true);officerCar={};
                        dressed(200);dressed(400);dressed(600);dressed(600);
                    };
                    const char* jcRefused="Locker / belt copy not used / story Jason / native weapon only / slot 3 / item 5875b5dc";
                    const auto jcSpawns=lvSpawns,jcErases=lvCopyErases;
                    auto jcReseats=reseats;
                    jcWear(jasonChoice);jcExit(false);
                    expect(reseats==jcReseats+1 && lastReseat==3 && lvLines("Locker / belt pistol still hidden / gave up")==1);
                    dressed(1000);
                    expect(lvSpawns==jcSpawns && !lockerVisual.copySlot && !lockerVisual.copy.valid()); // R10: a copy was shown here
                    expect(lvLines(jcRefused)==1);
                    handItem=lvService;dressed(100);handItem=lvUnarmed;dressed(100);dressed(600);dressed(600);dressed(1000);
                    dressed(LockerVisual::beltWatchMs);dressed(LockerVisual::beltWatchMs);
                    expect(lvSpawns==jcSpawns && !lockerVisual.copySlot && !lockerVisual.copy.valid() && reseats==jcReseats+1 &&
                           slotWithService==3 && beltItem==lvService); // the pistol itself stays where the game has it
                    // A working native pistol: read as visible, nothing shown or spawned over it.
                    {
                        const auto jcShows=shows;
                        jcExit(true);dressed(1000);
                        expect(lvLines("Locker / belt pistol visible")==1 && objectVisible && shows==jcShows && lvSpawns==jcSpawns);
                    }
                    // Queued, or already shown, before he is dressed: never spawned, and an existing one is deleted at once.
                    jasonLocker.owner={};beltReset();
                    lockerVisual.queueCopy(Entity{901,1},2,lvService,lvNow);
                    expect(lockerVisual.copySlot==2);
                    jcWear(jasonChoice);dressed(1000);
                    expect(lvSpawns==jcSpawns && !lockerVisual.copySlot && lvLast("Locker / belt copy skipped / story Jason / slot 2 / item 5875b5dc"));
                    jasonLocker.owner={};beltReset();copyNow();
                    expect(lvSpawns==jcSpawns+1 && lockerVisual.copy.a==950 && lvCopyShown);
                    jcWear(jasonChoice);dressed(1);
                    expect(!lvCopyAlive && lvCopyErases==jcErases+1 && !lockerVisual.copy.valid() &&
                           lvLast("Locker / belt copy removed / story Jason"));
                    // Controls: this player in Lucia's outfit, then with another ped as the dressed Jason. Fallback unchanged.
                    for(const bool jcOther:{false,true}){
                        const auto jcSpawned=lvSpawns,jcErased=lvCopyErases;
                        jcReseats=reseats;
                        jcWear(jcOther?jasonChoice:luciaChoice);
                        if(jcOther)jasonLocker.owner=civilian;
                        jcExit(false);dressed(1000);
                        expect(reseats==jcReseats+1 && lvSpawns==jcSpawned+1 && lockerVisual.copy.a==950 && !lvLines(jcRefused) &&
                               lvLast("Locker / belt copy shown / slot 3 / item 5875b5dc / model 1122334455667788 / copy 1 of 3"));
                        handItem=lvService;dressed(1);handItem=lvUnarmed;
                        expect(!lvCopyAlive && lvCopyErases==jcErased+1);
                    }
                    jasonLocker.owner=jcOwner;jasonLocker.who=jcWho;
                }
                beltReset();
                showSticks=true;pointFixes=true;lockerVisual.outfitNow=false;lvCopyAlive=false;
                vh::runtime.spawnObject=lvPriorSpawn;
            }
            expect(stockCalls==0); // the guide-only _HIDE_PED_WEAPONS is never called
        }
        showSticks=true;pointFixes=true;objectVisible=false;objectSlot=0;handItem=0;
        expect(loads==drops);
        handItem=0;slotWithService=2;objectSlot=0;
        vh::runtime.call=lockerCall;
    }
    // Holster key (INPUT_TOGGLE_HOLSTER b238fe0b) on FFR's duty outfit only (station police ped, Jason/Lucia dressed): disabled the same frame,
    // before the walkable clip; one transfer each way; everything unsure passed to the game; cleanup on exit.
    {
        static const auto hkBase=vh::runtime.call;
        static bool hkPress=false,hkAim=false,hkRagdoll=false;
        static float hkSpeed=0.f,hkPhase=0.f;
        static unsigned hkSelected=0;
        static unsigned hkSeq=0,hkDisableSeq=0,hkPlaySeq=0,hkDisables=0,hkPlays=0,hkEquips=0,hkHides=0,hkPresses=0;
        static CustodyClips::Params hkLast{};
        static constexpr unsigned hkService=0x5875b5dcu,hkUnarmed=0x5595784Fu,hkOrdinary=0x22d8fe39u;
        // Test-only diagnostic: on a failed check in this block (mock included), print the flags and last locker lines.
        static const auto hkCheck=[](bool ok,int line){
            if(!ok){
                printf("Holster key check failed at line %d: manual %d loaded %d presses %u disables %u plays %u equips %u hides %u "
                       "stock %u hand %08x slot %u belt %08x other %u/%08x fail %d ready %d speed %.1f aim %d ragdoll %d held %d "
                       "scenario %d stage %d\n",line,int(lockerVisual.manual),int(lockerVisual.manualLoaded),hkPresses,hkDisables,
                       hkPlays,hkEquips,hkHides,stockCalls,handItem,slotWithService,beltItem,otherItemSlot,otherItem,failSlot,
                       int(readyToDraw),hkSpeed,int(hkAim),int(hkRagdoll),int(lvHeld),int(lvScenario),int(stage));
                const size_t from=fleetSamples.size()>12?fleetSamples.size()-12:0;
                for(size_t i=from;i<fleetSamples.size();++i)printf("  %s\n",fleetSamples[i].c_str());
            }
            check(ok,line);
        };
#pragma push_macro("expect")
#undef expect
#define expect(...) hkCheck((__VA_ARGS__),__LINE__)
        vh::runtime.call=[]()->uint64_t*{
            switch(current){
                case LockerVisual::justPressed:
                    std::fill(std::begin(ret),std::end(ret),0);
                    expect(args.size()==2 && args[0]==0 && args[1]==LockerVisual::toggleHolster);
                    ++hkPresses;ret[0]=hkPress;return ret;
                case LockerVisual::disableControl:
                    if(args.size()<2 || args[1]!=LockerVisual::toggleHolster)return hkBase();
                    std::fill(std::begin(ret),std::end(ret),0);
                    expect(args.size()==3 && args[0]==0 && args[2]==1);
                    ++hkDisables;hkDisableSeq=++hkSeq;return ret;
                case CustodyClips::play:{
                    const auto& p=*reinterpret_cast<const CustodyClips::Params*>(args[2]);
                    if(p.duration!=720 && p.duration!=850)return hkBase(); // the Armory draw keeps its own checks
                    std::fill(std::begin(ret),std::end(ret),0);
                    expect(args.size()==3 && args[0]==player.a);
                    hkLast=p;++hkPlays;hkPlaySeq=++hkSeq;return ret;
                }
                case LockerVisual::equip:
                    if(args[4])return hkBase(); // belt re-seats keep their own checks
                    std::fill(std::begin(ret),std::end(ret),0);
                    expect(args[0]==player.a && args[3]==1 && (args[2]==hkService || args[2]==hkOrdinary));
                    ++hkEquips;handItem=unsigned(args[2]);return ret;
                case LockerVisual::hideWeapons:
                    std::fill(std::begin(ret),std::end(ret),0);
                    expect(args.size()==4 && args[0]==player.a && args[2]==0 && args[3]==1);
                    ++hkHides;handItem=hkUnarmed;return ret;
                case LockerVisual::progress:
                    std::fill(std::begin(ret),std::end(ret),0);memcpy(ret,&hkPhase,sizeof(hkPhase));return ret;
                case 0x5ACC207E04945AEFull: // GET_ENTITY_SPEED
                    if(args[0]!=player.a)return hkBase();
                    std::fill(std::begin(ret),std::end(ret),0);memcpy(ret,&hkSpeed,sizeof(hkSpeed));return ret;
                case LockerVisual::heldWeapon: // guide-only selection signal: logged and compared, never a refusal
                    std::fill(std::begin(ret),std::end(ret),0);
                    expect(args.size()==2 && args[0]==player.a);
                    ret[0]=hkSelected;return ret;
                case LockerVisual::freeAiming:std::fill(std::begin(ret),std::end(ret),0);ret[0]=hkAim;return ret;
                case LockerVisual::targetting:case LockerVisual::shooting:std::fill(std::begin(ret),std::end(ret),0);return ret;
                case Escort::ragdoll:
                    if(args[0]!=player.a)return hkBase();
                    std::fill(std::begin(ret),std::end(ret),0);ret[0]=hkRagdoll;return ret;
                default:return hkBase();
            }
        };
        lockerVisual={};fleetSamples.clear();officerCar={};
        handItem=hkUnarmed;slotWithService=2;beltItem=hkService;otherItemSlot=0;failSlot=-1;clipLive=true;lvMove=0.f;
        // Earlier cases' fixture state, set explicitly: nothing carried, no scenario, every item owned, plain slot reads.
        otherItem=0x1b06d571u;unwrittenSlot=-1;lvNotOwned=0;lvHeld=false;lvScenario=false;lvReplaced=false;objectSlot=0;
        // No custody or tackle left on the player (custodyBusy's terms): a leak here would refuse every press below.
        expect(!(stage==Custody::Arresting && officer==player) && !(custodyClips.dict && custodyClips.actor==player) &&
               !(stage==Custody::Dragging && playerEscort.active(player,suspect)) && tackle.step==Tackle::Step::None &&
               !officerCar.valid());
        ULONGLONG hkNow=90000;
        auto hkFrame=[&](ULONGLONG dt,bool press=false,bool police=true,bool gear=false){
            hkNow+=dt;hkPress=press;lockerVisual.update(player,true,hkNow,false,police,gear);hkPress=false;
        };
        auto hkHas=[](const char* text){
            return std::any_of(fleetSamples.begin(),fleetSamples.end(),[&](const auto& hkLine){return hkLine.find(text)!=std::string::npos;});
        };
        const auto hkLoads=loads,hkStops=stops,hkStock=stockCalls,hkArmoryPlays=plays;
        // Not on FFR's duty outfit (patrol.cpp: station police ped, or Jason/Lucia dressed): the key is never read, nothing streams.
        readyToDraw=false;
        hkFrame(0,true,false);hkFrame(50,true,false);
        expect(!hkPresses && !hkDisables && !hkPlays && loads==hkLoads);
        // Police ped: both clips preloaded while eligible; a press before they stream goes to the game.
        hkFrame(50);
        expect(loads==hkLoads+2 && hkPresses==1 && !hkPlays);
        hkFrame(50,true);
        expect(!hkDisables && !hkPlays && hkHas("passed to game / dictionary not ready"));
        readyToDraw=true;
        // Draw while walking: disabled the same frame, before the walkable clip; one equip at 360 ms.
        lvMove=1.f;hkSpeed=2.f;hkPhase=0.f;
        hkFrame(50,true);
        expect(hkDisables==1 && hkPlays==1 && hkDisableSeq<hkPlaySeq && lockerVisual.manual==LockerVisual::Manual::Draw);
        float hkFrom=-1.f;
        memcpy(&hkFrom,&hkLast.field10,sizeof(hkFrom));
        expect(hkLast.dict==0xa354e861u && hkLast.clip==style("on_spot") && hkLast.duration==720 && hkFrom==0.f &&
               hkLast.field14==1.25f && hkLast.rate==1.f && hkLast.field1c==0x72BC0F25u && hkLast.fadeIn==.08f &&
               hkLast.fadeOut==.15f && hkLast.flags==48 && hkLast.secondary==1 && hkLast.field50==-1.f);
        hkFrame(100);hkFrame(100);hkFrame(100);
        expect(!hkEquips && lockerVisual.drawing(player));                       // 300 ms at phase 0: not yet
        hkFrame(60);
        expect(hkEquips==1 && handItem==hkService && hkHas("Locker / holster key / draw / transfer +360 ms"));
        for(int i=0;i<10;++i)hkFrame(100);
        expect(hkEquips==1 && !lockerVisual.drawing(player) && hkHas("Locker / holster key / draw / readback") &&
               hkHas("Locker / manual draw / from unarmed / holster key clip / item 5875b5dc"));
        // Put away: right-side history from our own draw; phase .60 comes first; one _HIDE_PED_WEAPONS(ped,0,TRUE).
        lvMove=0.f;hkSpeed=0.f;fleetSamples.clear();
        hkFrame(50,true);
        memcpy(&hkFrom,&hkLast.field10,sizeof(hkFrom));
        expect(hkDisables==2 && hkPlays==2 && hkLast.dict==0x845b5f0fu && hkLast.duration==850 && hkFrom==.33f && hkLast.fadeIn==.01f);
        hkPhase=.6f;hkFrame(50);hkPhase=0.f;
        expect(hkHides==1 && handItem==hkUnarmed && hkEquips==1);
        for(int i=0;i<12;++i)hkFrame(100);
        expect(hkHides==1 && hkEquips==1 && stockCalls==hkStock && !lockerVisual.drawing(player) &&
               hkHas("Locker / manual holster / to unarmed / holster key clip / item 5875b5dc"));
        // The game wins the race: no transfer, our clip stopped. A second press while ours runs is the game's.
        lockerVisual={};fleetSamples.clear();handItem=hkUnarmed;
        hkFrame(0);hkFrame(50,true);
        expect(hkPlays==3 && hkDisables==3);
        hkFrame(50,true);
        expect(hkDisables==3 && hkHas("passed to game / own clip active"));
        handItem=hkService;hkFrame(50);
        expect(hkEquips==1 && stops==hkStops+1 && !lockerVisual.drawing(player) &&
               hkHas("Locker / holster key / draw / aborted +100 ms / game drew first / no transfer"));
        // Test #11: a pistol in hand with no right-side history on FFR's duty outfit is ours to put away (CopHolster
        // 0.6.0); another pistol on the right point with slot 3 not free still sends it to the game, with every read logged.
        lockerVisual={};fleetSamples.clear();handItem=hkOrdinary;otherItemSlot=3;otherItem=0x362c337eu;
        hkFrame(0);hkFrame(50,true);
        expect(hkHas("passed to game / right belt occupied / slot 3 not free") && hkHas("Locker / holster key reads / hand T1 22d8fe39") &&
               hkPlays==3);
        otherItemSlot=0;otherItem=0x1b06d571u;
        lockerVisual={};fleetSamples.clear();slotWithService=99; // nothing on either belt point
        hkFrame(0);hkFrame(50,true);
        expect(hkPlays==4 && hkLast.dict==0x845b5f0fu && hkHas("/ put / played / item 22d8fe39 / slot 2 00000000") &&
               hkHas("/ duty outfit / selected"));
        lockerVisual={};slotWithService=2;
        // Test #10's station ped: an unreadable point with no object on it is empty. Draw with slot 3 ffffffff and
        // nothing there; put with slot 2 ffffffff while the pistol is in hand. Neither sends the key to the game.
        fleetSamples.clear();handItem=hkUnarmed;failSlot=3;
        hkFrame(0);hkFrame(50,true);
        expect(hkPlays==5 && hkLast.dict==0xa354e861u && hkHas("/ draw / played / item 5875b5dc / slot 2 5875b5dc / slot 3 00000000") &&
               !hkHas("passed to game"));
        lockerVisual={};fleetSamples.clear();failSlot=2;handItem=hkService;
        hkFrame(0);hkFrame(50,true);
        expect(hkPlays==6 && hkLast.dict==0x845b5f0fu && hkHas("/ put / played / item 5875b5dc / slot 2 00000000") &&
               !hkHas("/ right history / selected") && !hkHas("passed to game"));
        lockerVisual={};failSlot=-1;handItem=hkUnarmed;
        // Ambiguous or unsafe: two belt pistols, a slot 3 pistol only, an unreadable point that has an object, an
        // unreadable hand. Each refusal logs every point's read with both final flags (TRUE, then FALSE) and its object.
        fleetSamples.clear();
        const auto hkFalse=lvFalseReads;
        otherItemSlot=3;otherItem=0x362c337eu;hkFrame(0);hkFrame(50,true);otherItemSlot=0;otherItem=0x1b06d571u;
        expect(lvFalseReads==hkFalse+3); // FALSE only in the refusal's comparison line: hand, slot 2, slot 3
        slotWithService=9;hkFrame(50,true);slotWithService=2; // no belt pistol at all
        {   // a pistol alone at slot 3 is drawn by our own clip, taken from slot 3. Moved away: nothing.
            const auto keep=std::tuple(hkPlays,hkEquips,hkDisables,handItem);
            const auto keepLocker=lockerVisual;const auto keepLog=fleetSamples;const auto keepFalse=lvFalseReads;const auto keepNow=hkNow;
            fleetSamples.clear();slotWithService=3;hkFrame(50,true);
            expect(hkPlays==std::get<0>(keep)+1 && hkHas("/ draw / played / item 5875b5dc / slot 2 00000000 / slot 3 5875b5dc / belt slot 3"));
            for(int i=0;i<40 && hkEquips==std::get<1>(keep);++i)hkFrame(50);
            expect(hkEquips==std::get<1>(keep)+1 && hkHas("/ draw / transfer +"));
            lockerVisual=keepLocker;handItem=std::get<3>(keep);fleetSamples.clear();
            hkFrame(50,true);slotWithService=9;for(int i=0;i<40;++i)hkFrame(50);
            expect(hkEquips==std::get<1>(keep)+1 && hkHas("belt slot changed / no transfer"));
            slotWithService=2;lockerVisual=keepLocker;fleetSamples=keepLog;lvFalseReads=keepFalse;hkNow=keepNow;
            hkPlays=std::get<0>(keep);hkEquips=std::get<1>(keep);hkDisables=std::get<2>(keep);handItem=std::get<3>(keep);
        }
        failSlot=3;otherItemSlot=3;lvOtherObject=true;hkFrame(50,true);
        expect(hkHas("passed to game / slot 3 unreadable with object") &&
               hkHas("/ slot 3 T0 ffffffff F0 ffffffff object 1 / selected"));
        lvFalseReadsWork=true;hkFrame(50,true);lvFalseReadsWork=false; // CopHolster's FALSE form reads where TRUE fails
        expect(hkHas("/ slot 3 T0 ffffffff F1 1b06d571 object 1 / selected"));
        failSlot=-1;otherItemSlot=0;lvOtherObject=false;
        failSlot=0;hkFrame(50,true);failSlot=-1;
        expect(hkHas("passed to game / two belt pistols") && hkHas("passed to game / no pistol on right belt") &&
               hkHas("passed to game / hand unreadable") && hkPlays==6);
        // The comparison line is capped per duty (6): a seventh refusal still goes to the game, without it.
        otherItemSlot=3;otherItem=0x362c337eu;hkFrame(50,true);hkFrame(50,true);otherItemSlot=0;otherItem=0x1b06d571u;
        expect(std::count_if(fleetSamples.begin(),fleetSamples.end(),[](const auto& hkLine){
                   return hkLine.find("Locker / holster key reads / ")==0;})==6 && lvFalseReads==hkFalse+19 && hkPlays==6);
        // (+19: the unreadable hand also tried its one FALSE read before refusing, which failed as well.)
        lockerVisual={};fleetSamples.clear();
        hkFrame(0);
        hkSpeed=13.f;hkFrame(50,true);hkSpeed=0.f;
        hkAim=true;hkFrame(50,true);hkAim=false;
        hkRagdoll=true;hkFrame(50,true);hkRagdoll=false;
        hkFrame(50,true,true,true);
        expect(hkPlays==6 && hkDisables==6 && hkHas("passed to game / too fast") && hkHas("passed to game / aiming") &&
               hkHas("passed to game / ragdoll") && hkHas("passed to game / radio or tablet"));
        // Interrupted before the transfer by aiming: stopped, nothing moved.
        fleetSamples.clear();
        hkFrame(50,true);
        expect(hkPlays==7);
        hkAim=true;hkFrame(50);hkAim=false;
        expect(hkEquips==1 && !lockerVisual.drawing(player) && hkHas("draw / aborted +50 ms / aiming / no transfer"));
        // No longer on the duty outfit mid-clip, then off duty mid-clip: stopped, both preloads released each time.
        hkFrame(50,true);
        expect(hkPlays==8);
        const auto hkDrops=drops;
        hkFrame(50,false,false);
        expect(hkEquips==1 && !lockerVisual.drawing(player) && !lockerVisual.manualLoaded && drops==hkDrops+2 &&
               hkHas("aborted +50 ms / not on the duty outfit / no transfer"));
        hkFrame(50);hkFrame(50,true);
        expect(hkPlays==9 && lockerVisual.manualLoaded);
        hkNow+=50;lockerVisual.update(player,false,hkNow,false,true,false);
        expect(!lockerVisual.owner.valid() && drops==hkDrops+4 && hkEquips==1 && hkHides==1 && plays==hkArmoryPlays);
        // Test #11 preflight: the TRUE hand read fails. CopHolster's FALSE form is used only when the hand's own weapon
        // object agrees (unarmed without one, a pistol with one), and logged; a disagreement or two failures refuse.
        {
            const auto altPlays=hkPlays;
            lockerVisual={};fleetSamples.clear();failSlot=0;lvFalseReadsWork=true;handItem=hkUnarmed;handObject=false;
            hkFrame(0);hkFrame(50,true);
            expect(hkPlays==altPlays+1 && hkLast.dict==0xa354e861u && hkHas("/ hand read with FALSE / 5595784f / object 0") &&
                   !hkHas("passed to game"));
            lockerVisual={};fleetSamples.clear();handObject=true; // unarmed by FALSE, but a weapon object in the hand
            hkFrame(0);hkFrame(50,true);
            expect(hkPlays==altPlays+1 && hkHas("passed to game / hand unreadable") && !hkHas("hand read with FALSE"));
            lockerVisual={};fleetSamples.clear();handItem=hkService;slotWithService=99; // a pistol by FALSE, its object in hand
            hkFrame(0);hkFrame(50,true);
            expect(hkPlays==altPlays+2 && hkLast.dict==0x845b5f0fu && hkHas("/ hand read with FALSE / 5875b5dc / object 1"));
            lockerVisual={};fleetSamples.clear();handObject=false; // a pistol by FALSE with no object in hand: refused
            hkFrame(0);hkFrame(50,true);
            expect(hkPlays==altPlays+2 && hkHas("passed to game / hand unreadable"));
            lockerVisual={};failSlot=-1;lvFalseReadsWork=false;handItem=hkUnarmed;slotWithService=2;
        }
        // Test 1 (Jason, 21:57:23): ES9 at slot 2, the service pistol in hand, slot 3 empty. The key went to the game ("right
        // belt occupied"), which stowed it beside the ES9. Now our put clip and its one _HIDE_PED_WEAPONS; the game places the
        // pistol (here at slot 3), the ES9 is never written and reads back kept, and the put-away check confirms slot 3.
        {
            const auto opPlays=hkPlays,opHides=hkHides,opEquips=hkEquips,opReseats=reseats;
            lockerVisual={};fleetSamples.clear();
            slotWithService=2;beltItem=lvEs9;otherItemSlot=0;handItem=hkService;
            hkFrame(0);hkFrame(50,true);
            expect(hkPlays==opPlays+1 && hkLast.dict==0x845b5f0fu && !hkHas("passed to game") &&
                   hkHas("/ put / played / item 5875b5dc / slot 2 362c337e / slot 3 00000000 / beside right belt"));
            hkPhase=.6f;hkFrame(50);hkPhase=0.f;
            expect(hkHides==opHides+1 && handItem==hkUnarmed && hkEquips==opEquips);
            otherItemSlot=3;otherItem=hkService; // where the game stowed it (Test 1: both pistols on the belt afterwards)
            for(int i=0;i<4;++i)hkFrame(100);
            expect(hkHas("Locker / holster key / put / readback +350 ms / hand 5595784f / slot 2 362c337e / slot 3 5875b5dc / other kept 1") &&
                   hkHas("Locker / manual holster / to unarmed / holster key clip / item 5875b5dc"));
            for(int i=0;i<8;++i)hkFrame(100);
            expect(lockerVisual.stowItem==hkService && lockerVisual.stowSlot==3 && hkHides==opHides+1 && hkEquips==opEquips &&
                   reseats==opReseats && beltItem==lvEs9 && !lockerVisual.drawing(player));
            // The belt changes before the transfer (slot 3 now taken): stopped, nothing moved.
            lockerVisual={};fleetSamples.clear();otherItemSlot=0;handItem=hkService;
            hkFrame(0);hkFrame(50,true);
            expect(hkPlays==opPlays+2);
            otherItemSlot=3;otherItem=lvOrdinary;hkPhase=.6f;hkFrame(50);hkPhase=0.f;
            expect(hkHides==opHides+1 && handItem==hkService && !lockerVisual.drawing(player) &&
                   hkHas("Locker / holster key / put / aborted +50 ms / belt changed before transfer / no transfer"));
            // The same pistol also read at slot 3 (a duplicate): the game's, as before.
            lockerVisual={};fleetSamples.clear();otherItemSlot=3;otherItem=hkService;
            hkFrame(0);hkFrame(50,true);
            expect(hkPlays==opPlays+2 && hkHas("passed to game / pistol also at slot 3"));
            lockerVisual={};fleetSamples.clear();otherItemSlot=0;otherItem=0x1b06d571u;beltItem=hkService;handItem=hkUnarmed;
        }
        // Test #11, CopHolster 0.6.0's ride/exit restore on FFR's duty outfit. Test 10 (Jason): the K17 stowed at slot 2
        // stayed attached, alpha 255, script 1, visible 0 through the ride and after the same-point re-seat.
        {
            auto hkCount=[](const char* text){return std::count_if(fleetSamples.begin(),fleetSamples.end(),
                [&](const auto& hkLine){return hkLine.find(text)!=std::string::npos;});};
            const auto rsReseats=reseats;
            // The real put-away arms it: K17 in hand, then unarmed, then the 600 ms belt check confirms slot 2.
            lockerVisual={};fleetSamples.clear();
            handItem=hkService;objectSlot=2;objectVisible=true;showSticks=true;lvAlpha=255;lvAttached=true;lvScriptVisible=true;
            hkFrame(100);handItem=hkUnarmed;hkFrame(100);hkFrame(600);
            expect(lockerVisual.stowSlot==2 && lockerVisual.stowItem==hkService && !lockerVisual.restoreArmed); // armed per ride
            // Ride start re-reads it: armed. In the vehicle: hidden at full alpha, attached, hand empty: shown; at most once
            // a second and three times a ride.
            objectVisible=false;fleetSamples.clear();hkSelected=hkService;
            const auto rsEquips=hkEquips,rsHides=hkHides;
            officerCar=car;hkFrame(100);
            expect(lockerVisual.restoreArmed &&
                   hkHas("Locker / ride belt / restore armed / item 5875b5dc / hand 5595784f / slot 3 00000000 / selected 5875b5dc") &&
                   hkHas("Locker / ride belt / slot 2 hidden / item 5875b5dc / shown / now visible 1 / 1 of 3") && objectVisible);
            objectVisible=false;hkFrame(100);
            expect(hkCount("Locker / ride belt / slot 2 hidden")==1 && !objectVisible);
            hkFrame(1000);objectVisible=false;hkFrame(1000);objectVisible=false;hkFrame(1000);
            expect(hkCount("Locker / ride belt / slot 2 hidden")==3 && !objectVisible);
            expect(hkEquips==rsEquips && hkHides==rsHides && reseats==rsReseats); // never an equip in the vehicle
            // First exit after the stow: the same K17 to the hand and _HIDE_PED_WEAPONS(ped,0,TRUE) in one tick, instead
            // of the same-point re-seat. +200 ms confirms hand and slot 2; then the existing check shows and reads back.
            fleetSamples.clear();hkSelected=hkService;
            officerCar={};hkFrame(100);hkFrame(400);
            expect(lockerVisual.restoreAt && !lockerVisual.restoreArmed && reseats==rsReseats &&
                   hkHas("Locker / exit / owned 1 / hand 5595784f / slot 3 0 / slot 2 1 / re-seated 0"));
            hkFrame(100);
            expect(hkEquips==rsEquips+1 && hkHides==rsHides+1 && handItem==hkUnarmed && lockerVisual.restoreCheckAt &&
                   hkHas("Locker / exit restore / equip and hide / item 5875b5dc / selected 5875b5dc / 0 deferrals"));
            hkFrame(200);
            expect(hkHas("Locker / exit restore / +200 ms / hand 5595784f / slot 2 5875b5dc / object 1 / visible 0 / selected 5875b5dc / confirmed") &&
                   hkHas("Locker / belt pistol hidden / shown / now visible 1") && reseats==rsReseats && hkEquips==rsEquips+1);
            // Test #11 preflight: the next trip with the K17 still on the belt (no new put-away) is armed again from fresh
            // reads, as CopHolster checks every trip, and its exit restores again.
            fleetSamples.clear();
            officerCar=car;hkFrame(100);
            expect(lockerVisual.restoreArmed && hkHas("Locker / ride belt / restore armed / item 5875b5dc"));
            officerCar={};hkFrame(100);hkFrame(400);hkFrame(100);
            expect(hkEquips==rsEquips+2 && hkHides==rsHides+2 && reseats==rsReseats &&
                   hkHas("Locker / exit restore / equip and hide / item 5875b5dc / selected 5875b5dc / 0 deferrals"));
            hkFrame(200);
            auto rsArm=[&](){
                lockerVisual.stowItem=hkService;lockerVisual.stowSlot=2;objectVisible=false;
                fleetSamples.clear();officerCar=car;hkFrame(100);officerCar={};hkFrame(100);hkFrame(400);
            };
            // A pistol drawn during the ride is new input: disarmed, never shown beside it, and the exit gets the old re-seat.
            {
                fleetSamples.clear();objectVisible=false;
                const auto drawEquips=hkEquips,drawReseats=reseats;
                officerCar=car;hkFrame(100);
                expect(lockerVisual.restoreArmed && hkCount("Locker / ride belt / slot 2 hidden")==1);
                objectVisible=false;handItem=hkService;hkFrame(1000);
                expect(!lockerVisual.restoreArmed && !objectVisible && hkCount("Locker / ride belt / slot 2 hidden")==1 &&
                       hkHas("Locker / ride belt / restore disarmed / hand / hand 5875b5dc"));
                handItem=hkUnarmed;officerCar={};hkFrame(100);hkFrame(400);hkFrame(100);
                expect(hkEquips==drawEquips && reseats==drawReseats+1 && !hkHas("Locker / exit restore"));
                // A trip that starts with the pistol in hand is not armed, and nothing is shown.
                fleetSamples.clear();objectVisible=false;handItem=hkService;
                officerCar=car;hkFrame(100);
                expect(!lockerVisual.restoreArmed && !objectVisible && hkHas("Locker / ride belt / restore hand busy / item 5875b5dc") &&
                       !hkHas("Locker / ride belt / slot 2 hidden"));
                handItem=hkUnarmed;officerCar={};hkFrame(100);hkFrame(400);hkFrame(100);
                expect(hkEquips==drawEquips && !hkHas("Locker / exit restore"));
            }
            // A different weapon selected during the ride (guide-only signal, two real readings): skipped, nothing written.
            rsArm();hkSelected=hkOrdinary;hkFrame(100);hkSelected=hkService;
            expect(hkHas("Locker / exit restore / skipped / selection changed / item 5875b5dc / 0 deferrals") &&
                   !lockerVisual.restoreAt && !lockerVisual.restoreCheckAt);
            // An arrest at the exit waits, bounded: the restore runs once it is over, never through it.
            const auto savedStage=stage;const auto savedOfficer=officer;
            rsArm();stage=Custody::Arresting;officer=player;
            const auto arrestEquips=hkEquips;
            hkFrame(100);hkFrame(500);
            expect(hkEquips==arrestEquips && lockerVisual.restoreAt && lockerVisual.restoreDefers==2 &&
                   hkHas("Locker / exit restore / waiting / custody action / item 5875b5dc / up to 30 s"));
            stage=savedStage;officer=savedOfficer;
            hkFrame(500);
            expect(hkEquips==arrestEquips+1 && hkHas("Locker / exit restore / equip and hide / item 5875b5dc / selected 5875b5dc / 2 deferrals"));
            hkFrame(200);
            // Test 10: a tackle and arrest held the exit ~16 s. Still waiting at 16 s (one log line), then one attempt
            // with every read fresh once it is over.
            rsArm();stage=Custody::Arresting;officer=player;
            for(int i=0;i<32;++i)hkFrame(500);
            expect(hkEquips==arrestEquips+1 && lockerVisual.restoreAt && hkCount("Locker / exit restore / waiting")==1);
            stage=savedStage;officer=savedOfficer;
            hkFrame(500);
            expect(hkEquips==arrestEquips+2 && hkHas("Locker / exit restore / equip and hide / item 5875b5dc / selected 5875b5dc / 32 deferrals"));
            hkFrame(200);
            // Still busy at 30 s: skipped, nothing written; the existing bounded check takes over.
            rsArm();stage=Custody::Arresting;officer=player;
            for(int i=0;i<60;++i)hkFrame(500);
            stage=savedStage;officer=savedOfficer;
            expect(hkEquips==arrestEquips+2 && !lockerVisual.restoreAt && !lockerVisual.restoreCheckAt &&
                   hkCount("Locker / exit restore / waiting")==1 &&
                   hkHas("Locker / exit restore / skipped / custody action / item 5875b5dc / 59 deferrals"));
            // The selection changes before +200 ms: no visibility request from the restore.
            rsArm();hkFrame(100);
            hkSelected=hkOrdinary;hkFrame(200);hkSelected=hkService;
            expect(hkHas("/ selected 22d8fe39 / selection changed") && !lockerVisual.beltSlot);
            // Test #10 (Jason): the empty slot 3 always reads ffffffff with no object. The ride arms on that, so its exit
            // must restore too; an object appearing on the unreadable point still refuses, nothing written.
            {
                const auto blindEquips=hkEquips,blindHides=hkHides;
                failSlot=3;rsArm();
                expect(lockerVisual.restoreAt && hkHas("Locker / ride belt / restore armed / item 5875b5dc"));
                hkFrame(100);
                expect(hkEquips==blindEquips+1 && hkHides==blindHides+1 && !hkHas("Locker / exit restore / skipped") &&
                       hkHas("Locker / exit restore / equip and hide / item 5875b5dc / selected 5875b5dc / 0 deferrals"));
                hkFrame(200);
                rsArm();otherItemSlot=3;lvOtherObject=true;hkFrame(100);
                expect(hkEquips==blindEquips+1 && hkHides==blindHides+1 && !lockerVisual.restoreAt &&
                       hkHas("Locker / exit restore / skipped / other slot changed / item 5875b5dc / 0 deferrals"));
                failSlot=-1;otherItemSlot=0;lvOtherObject=false;
            }
            // The holster key while it is pending: cancelled, the key goes to the game, nothing written.
            rsArm();
            const auto keyEquips=hkEquips;
            hkFrame(50,true);hkFrame(100);hkFrame(200);
            expect(hkHas("Locker / exit restore / cancelled / holster key / item 5875b5dc") && hkHas("passed to game / belt recovery") &&
                   hkEquips==keyEquips && !lockerVisual.restoreAt && !lockerVisual.restoreCheckAt);
            // Back in a vehicle while pending: cancelled, and that new trip is armed afresh, so its exit restores.
            rsArm();
            officerCar=car;hkFrame(100);
            expect(hkHas("Locker / exit restore / cancelled / vehicle / item 5875b5dc") && lockerVisual.restoreArmed);
            const auto vehicleReseats=reseats;
            officerCar={};hkFrame(100);hkFrame(400);hkFrame(100);
            expect(reseats==vehicleReseats && hkEquips==keyEquips+1 && hkHas("Locker / exit restore / equip and hide / item 5875b5dc"));
            hkFrame(200);
            // Another pistol (ES9) now at slot 2: not the remembered stow, so not armed; the old same-point re-seat.
            beltItem=lvEs9;rsArm();hkFrame(100);
            expect(!lockerVisual.restoreAt && !lockerVisual.restoreCheckAt && hkEquips==keyEquips+1 && hkHas("re-seated 2") &&
                   hkHas("Locker / ride belt / restore not at right belt / item 5875b5dc") &&
                   !hkHas("Locker / ride belt / slot 2 hidden"));
            beltItem=hkService;
            // Enter and exit during a transient slot/object loss. One verified owned restore.
            const auto lostEquips=hkEquips;
            beltItem=0;objectSlot=0;rsArm();hkFrame(100);
            expect(hkEquips==lostEquips+1 && lockerVisual.restoreCheckAt);
            beltItem=hkService;objectSlot=2;hkFrame(200);
            expect(hkEquips==lostEquips+1 && !lockerVisual.restoreCheckAt);
            // Not FFR's duty outfit: no ride show, no restore; the old same-point re-seat.
            lockerVisual.stowItem=hkService;lockerVisual.stowSlot=2;lockerVisual.restoreArmed=true;objectVisible=false;fleetSamples.clear();
            const auto plainReseats=reseats;
            officerCar=car;hkFrame(100,false,false);officerCar={};hkFrame(100,false,false);hkFrame(400,false,false);hkFrame(100,false,false);
            expect(!hkHas("Locker / ride belt") && !hkHas("Locker / exit restore") && reseats==plainReseats+1 && hkEquips==lostEquips+1);
            // The same slot loss with a point that reads ffffffff and has no object (Jason's empty slot 3, Test #10; or slot 2
            // itself). The ride armed on it, but the exit's own read gave up after three reads and never restored.
            for(int lostPoint:{3,2}){
                lockerVisual={};handItem=hkUnarmed;hkSelected=hkService;beltItem=0;objectSlot=0;failSlot=lostPoint;
                hkFrame(100);
                const auto gapEquips=hkEquips,gapHides=hkHides,gapReseats=reseats;
                rsArm();
                expect(lockerVisual.restoreAt && !lockerVisual.exitRetryAt && !hkHas("Locker / exit / read failed"));
                hkFrame(100);
                expect(hkEquips==gapEquips+1 && hkHides==gapHides+1 && lockerVisual.restoreCheckAt);
                failSlot=-1;beltItem=hkService;objectSlot=2;hkFrame(200);
                expect(hkEquips==gapEquips+1 && reseats==gapReseats && !lockerVisual.restoreCheckAt && objectVisible);
            }
            // Slot 2 still unreadable, but an object appears on it before the attempt: not empty, so refused, nothing written.
            {
                const auto heldEquips=hkEquips,heldHides=hkHides,heldReseats=reseats;
                beltItem=0;objectSlot=0;failSlot=2;rsArm();
                expect(lockerVisual.restoreAt);
                objectSlot=2;hkFrame(100);
                expect(hkEquips==heldEquips && hkHides==heldHides && reseats==heldReseats && !lockerVisual.restoreAt &&
                       !lockerVisual.restoreCheckAt &&
                       hkHas("Locker / exit restore / skipped / not at right belt / item 5875b5dc / 0 deferrals"));
                failSlot=-1;beltItem=hkService;
            }
            // On the belt as the ride begins, lost during it, and an arrest at the exit. The delayed service-pistol recovery ran
            // beside the waiting restore: a slot 2 equip during the arrest, then a second transfer after it.
            {
                lockerVisual={};handItem=hkUnarmed;beltItem=hkService;objectSlot=2;objectVisible=true;hkFrame(100);
                lockerVisual.stowItem=hkService;lockerVisual.stowSlot=2;
                const auto onceEquips=hkEquips,onceHides=hkHides,onceReseats=reseats;
                officerCar=car;hkFrame(100);
                expect(lockerVisual.restoreArmed && lockerVisual.seenSlot==2);
                beltItem=0;objectSlot=0;hkFrame(100);
                stage=Custody::Arresting;officer=player;
                officerCar={};hkFrame(100);hkFrame(400);
                expect(lockerVisual.restoreAt && !lockerVisual.missingSlot);
                for(int i=0;i<4;++i)hkFrame(500);
                expect(reseats==onceReseats && hkEquips==onceEquips && hkHides==onceHides && lockerVisual.restoreAt);
                stage=savedStage;officer=savedOfficer;
                hkFrame(500);
                expect(hkEquips==onceEquips+1 && hkHides==onceHides+1 && reseats==onceReseats);
                beltItem=hkService;objectSlot=2;hkFrame(200);
                expect(hkEquips==onceEquips+1 && reseats==onceReseats && !lockerVisual.restoreCheckAt);
            }
            // The game's stow lands after +200 ms. One read ended the check, so the late, hidden object was never shown. Now two
            // more read-only reads, 400 ms apart, for an empty slot or an unreadable hand; then it stops, with nothing written.
            {
                lockerVisual={};handItem=hkUnarmed;beltItem=hkService;objectSlot=2;hkFrame(100);
                const auto lateEquips=hkEquips,lateReseats=reseats;
                rsArm();hkFrame(100);
                beltItem=0;objectSlot=0;hkFrame(200);
                expect(lockerVisual.restoreCheckAt && !lockerVisual.beltSlot && hkEquips==lateEquips+1);
                beltItem=hkService;objectSlot=2;objectVisible=false;hkFrame(400);
                expect(!lockerVisual.restoreCheckAt && objectVisible && hkHas("Locker / exit restore / +600 ms / hand 5595784f / slot 2 5875b5dc") &&
                       hkEquips==lateEquips+1 && reseats==lateReseats);
                rsArm();hkFrame(100);
                objectVisible=false;failSlot=0;hkFrame(200);
                expect(lockerVisual.restoreCheckAt && !objectVisible);
                failSlot=-1;hkFrame(400);
                expect(!lockerVisual.restoreCheckAt && objectVisible && hkEquips==lateEquips+2);
                rsArm();hkFrame(100);
                beltItem=0;objectSlot=0;hkFrame(200);hkFrame(400);hkFrame(400);
                expect(!lockerVisual.restoreCheckAt && !lockerVisual.beltSlot && hkHas("Locker / exit restore / +1000 ms /") &&
                       hkHas("/ not at right belt"));
                hkFrame(1000);
                expect(hkEquips==lateEquips+3 && reseats==lateReseats);
                // Another pistol on slot 2 is an answer, not a late stow: no further reads, never shown.
                beltItem=hkService;objectSlot=2;rsArm();hkFrame(100);
                beltItem=lvEs9;objectVisible=false;hkFrame(200);
                expect(!lockerVisual.restoreCheckAt && !objectVisible && hkEquips==lateEquips+4 && reseats==lateReseats);
                beltItem=hkService;
            }
            // Put away, then straight into the car, before the 600 ms belt check. Boarding dropped the check, so the stow was never
            // confirmed and the trip never armed. Slot 2 already reads that pistol: confirmed. Not on the belt: still not.
            for(const bool onBelt:{true,false}){
                lockerVisual={};fleetSamples.clear();beltItem=hkService;objectSlot=2;objectVisible=true;handItem=hkService;
                hkFrame(100);handItem=hkUnarmed;hkFrame(100);
                expect(lockerVisual.stowItem==hkService && !lockerVisual.stowSlot && lockerVisual.holsterCheckAt);
                if(!onBelt){beltItem=0;objectSlot=0;}
                const auto boardEquips=hkEquips,boardReseats=reseats;
                officerCar=car;hkFrame(100);
                expect(lockerVisual.stowSlot==(onBelt?2:0) && lockerVisual.restoreArmed==onBelt && !lockerVisual.holsterCheckAt);
                officerCar={};
                if(!onBelt)continue;
                hkFrame(100);hkFrame(400);hkFrame(100);
                expect(hkEquips==boardEquips+1 && reseats==boardReseats);
                hkFrame(200);
            }
            // Drawn again while the belt check was still re-reading: the next put-away inherited its two used reads and gave up
            // after one, unconfirmed. Each put-away has its own three; boarding clears them too.
            {
                lockerVisual={};fleetSamples.clear();beltItem=0;objectSlot=0;handItem=hkService;
                hkFrame(100);handItem=hkUnarmed;hkFrame(100);hkFrame(600);hkFrame(400);
                expect(lockerVisual.holsterReads==2 && lockerVisual.holsterCheckAt);
                handItem=hkService;hkFrame(100);handItem=hkUnarmed;hkFrame(100);hkFrame(600);
                expect(lockerVisual.holsterCheckAt && !hkHas("no pistol read on belt after 3 reads"));
                beltItem=hkService;objectSlot=2;objectVisible=true;hkFrame(400);
                expect(lockerVisual.stowSlot==2 && lockerVisual.stowItem==hkService);
                beltItem=0;objectSlot=0;handItem=hkService;hkFrame(100);handItem=hkUnarmed;hkFrame(100);hkFrame(600);
                expect(lockerVisual.holsterReads==1);
                officerCar=car;hkFrame(100);officerCar={};
                expect(!lockerVisual.holsterReads);
                beltItem=hkService;
            }
            lockerVisual={};objectSlot=0;objectVisible=false;hkSelected=0;
        }
        {
            // 0.7.0 ready stance, behaviour adapted with permission from CopHolster 0.7.5 by DutchxArms: a pose only
            // (no equip, hide or slot write), the walking filter while moving, the quick draw from the stance.
            static const auto rsPrev=vh::runtime.call;
            static bool rsStreamed=false,rsPlaying=false,rsSprint=false,rsContact=false;
            static unsigned rsLoads=0,rsDrops=0,rsPlays=0,rsStops=0,rsQuickPlays=0;
            static CustodyClips::Params rsLast{},rsQuick{};
            vh::runtime.call=[]()->uint64_t*{
                constexpr unsigned rd=LockerVisual::readyDict;
                auto zero=[]{std::fill(std::begin(ret),std::end(ret),0);};
                switch(current){
                    case CustodyClips::valid:if(args[0]==rd){zero();ret[0]=1;return ret;}break;
                    case CustodyClips::load:if(args[0]==rd){zero();++rsLoads;return ret;}break;
                    case CustodyClips::ready:if(args[0]==rd){zero();ret[0]=rsStreamed;return ret;}break;
                    case CustodyClips::drop:if(args[0]==rd){zero();++rsDrops;return ret;}break;
                    // (ped: two cells, dict, clip, ...): the dictionary is args[2].
                    case CustodyClips::playing:
                        if(args[2]==rd || (rsContact && args[2]==LockerVisual::dict)){zero();ret[0]=rsPlaying;return ret;}
                        break;
                    case CustodyClips::stop:
                        if(args[2]==rd || (rsContact && args[2]==LockerVisual::dict)){zero();++rsStops;return ret;}
                        break;
                    case CustodyClips::play:{
                        const auto& p=*reinterpret_cast<const CustodyClips::Params*>(args[2]);
                        if(p.duration==-1){
                            zero();expect(args[0]==player.a && (p.dict==rd || p.dict==LockerVisual::dict));
                            rsLast=p;++rsPlays;return ret;
                        }
                        if(p.duration==560){zero();expect(args[0]==player.a);rsQuick=p;++rsQuickPlays;return ret;}
                        break;
                    }
                    case Tackle::sprinting:zero();ret[0]=rsSprint;return ret;
                    default:break;
                }
                return rsPrev();
            };
            lockerVisual={};fleetSamples.clear();officerCar={};
            handItem=hkUnarmed;slotWithService=2;beltItem=hkService;otherItemSlot=0;failSlot=-1;objectSlot=0;objectVisible=false;
            lvMove=0.f;hkSpeed=0.f;hkPhase=0.f;hkSelected=0;hkAim=false;hkRagdoll=false;readyToDraw=true;
            const auto rsEquips=hkEquips,rsHides=hkHides,rsReseats=reseats,rsPlainPlays=hkPlays;
            auto rsOn=[&](){
                rsStreamed=true;rsPlaying=true;
                lockerVisual.readyRequest=true;hkFrame(16);hkFrame(16);
                expect(lockerVisual.ready==LockerVisual::Ready::On);
            };
            auto rsEnds=[&](const char* why){
                const std::string text=std::string("Locker / ready / ended / ")+why;
                return lockerVisual.ready==LockerVisual::Ready::None && hkHas(text.c_str());
            };
            auto rsFresh=[&](){lockerVisual={};fleetSamples.clear();handItem=hkUnarmed;hkFrame(0);};
            float rsFrom=-1.f;
            hkFrame(0);
            // Not on FFR's duty outfit: the request is dropped, nothing streams or plays.
            lockerVisual.readyRequest=true;hkFrame(16,false,false);
            expect(!lockerVisual.readyRequest && lockerVisual.ready==LockerVisual::Ready::None && !rsLoads && !rsPlays);
            // Streams on request, then one standing pose: arrest idle, standing filter, looped, secondary layer.
            lockerVisual.readyRequest=true;hkFrame(16);
            expect(lockerVisual.ready==LockerVisual::Ready::Loading && rsLoads==1 && !rsPlays && hkHas("Locker / ready / streaming"));
            hkFrame(300);
            expect(lockerVisual.ready==LockerVisual::Ready::Loading && rsLoads==1 && !rsPlays);
            rsStreamed=true;hkFrame(16);
            memcpy(&rsFrom,&rsLast.field10,sizeof(rsFrom));
            expect(rsPlays==1 && lockerVisual.ready==LockerVisual::Ready::Starting && rsLast.dict==0x587B440Du &&
                   rsLast.clip==0x71C21326u && rsLast.duration==-1 && rsFrom==0.f && rsLast.field14==1.f && rsLast.rate==1.f &&
                   rsLast.field1c==0xA2D3A818u && rsLast.fadeIn==.12f && rsLast.fadeOut==.15f && rsLast.flags==49 &&
                   rsLast.secondary==1 && rsLast.field50==-1.f && hkHas("Locker / ready / on / standing / streamed"));
            rsPlaying=true;hkFrame(16);
            expect(lockerVisual.ready==LockerVisual::Ready::On && hkHas("Locker / ready / playing"));
            // Walking input: one replay on the right-arm, no-spine filter; no replay while it continues.
            lvMove=1.f;hkSpeed=1.4f;hkFrame(16);
            expect(rsPlays==2 && rsStops==1 && rsLast.dict==0x587B440Du && rsLast.field1c==0x72BC0F25u && rsLast.flags==49 &&
                   lockerVisual.readyWalk && hkHas("Locker / ready / walking"));
            hkFrame(16);hkFrame(16);
            expect(rsPlays==2);
            // Stopping: walking held 120 ms against flicker, then one standing replay.
            lvMove=0.f;hkSpeed=0.f;hkFrame(60);
            expect(rsPlays==2 && lockerVisual.readyWalk);
            hkFrame(70);
            expect(rsPlays==3 && rsStops==2 && rsLast.field1c==0xA2D3A818u && !lockerVisual.readyWalk);
            // Speed alone: .1 m/s stays standing, .5 m/s walks, then standing again after the hold.
            hkSpeed=.1f;hkFrame(16);
            expect(rsPlays==3);
            hkSpeed=.5f;hkFrame(16);
            expect(rsPlays==4 && rsLast.field1c==0x72BC0F25u);
            hkSpeed=0.f;hkFrame(130);
            expect(rsPlays==5 && rsLast.field1c==0xA2D3A818u);
            // A pose only: no equip, hide, re-seat or holster-key clip.
            expect(hkEquips==rsEquips && hkHides==rsHides && reseats==rsReseats && hkPlays==rsPlainPlays && !rsQuickPlays);
            // Quick draw: the pose stops, then the draw starts at .22 for 560 ms (fade in .01) with one equip at 120 ms.
            const auto rsStopsBefore=rsStops;
            hkFrame(16,true);
            float rsQ=-1.f;
            memcpy(&rsQ,&rsQuick.field10,sizeof(rsQ));
            expect(rsQuickPlays==1 && rsStops==rsStopsBefore+1 && lockerVisual.ready==LockerVisual::Ready::None &&
                   rsQuick.dict==0xa354e861u && rsQuick.clip==style("on_spot") && rsQuick.duration==560 && rsQ==.22f &&
                   rsQuick.fadeIn==.01f && rsQuick.flags==48 && lockerVisual.manual==LockerVisual::Manual::Draw &&
                   lockerVisual.manualQuick && hkHas("Locker / ready / ended / quick draw") && hkHas("/ quick draw / played / item 5875b5dc"));
            hkFrame(100);
            expect(hkEquips==rsEquips);
            hkFrame(20);
            expect(hkEquips==rsEquips+1 && handItem==hkService && hkHas("Locker / holster key / quick draw / transfer +120 ms"));
            for(int i=0;i<10;++i)hkFrame(100);
            expect(hkEquips==rsEquips+1 && lockerVisual.manual==LockerVisual::Manual::None &&
                   hkHas("Locker / manual draw / from unarmed / holster key clip / item 5875b5dc"));
            // Without the stance the same key is the normal 720 ms draw, transfer at 360 ms.
            rsFresh();
            hkFrame(16,true);
            expect(hkLast.duration==720 && rsQuickPlays==1 && !lockerVisual.manualQuick);
            hkFrame(300);
            expect(hkEquips==rsEquips+1);
            hkFrame(60);
            expect(hkEquips==rsEquips+2 && hkHas("Locker / holster key / draw / transfer +360 ms"));
            // The game draws first during the quick draw: no transfer of ours.
            rsFresh();rsOn();
            const auto rsRace=hkEquips;
            hkFrame(16,true);
            expect(rsQuickPlays==2);
            handItem=hkService;hkFrame(50);
            expect(hkEquips==rsRace && lockerVisual.manual==LockerVisual::Manual::None &&
                   hkHas("Locker / holster key / quick draw / aborted +50 ms / game drew first / no transfer"));
            // No readable right belt: the pose still runs; the draw key goes to the game, the pose stays.
            rsFresh();slotWithService=99;failSlot=2;
            rsOn();
            hkFrame(16,true);
            expect(lockerVisual.ready==LockerVisual::Ready::On && rsQuickPlays==2 && hkEquips==rsRace &&
                   hkHas("passed to game / no pistol on right belt"));
            slotWithService=2;failSlot=-1;
            // Cancels: each stops our own pose once; none replays.
            rsFresh();
            rsOn();hkSpeed=3.f;hkFrame(16);hkSpeed=0.f;
            expect(rsEnds("sprint"));
            rsOn();rsSprint=true;hkFrame(16);rsSprint=false;
            expect(rsEnds("sprint"));
            rsOn();hkRagdoll=true;hkFrame(16);hkRagdoll=false;
            expect(rsEnds("ragdoll"));
            rsOn();hkFrame(16,false,true,true);
            expect(rsEnds("radio or tablet"));
            rsOn();stage=Custody::Arresting;officer=player;hkFrame(16);stage=Custody::None;officer={};
            expect(rsEnds("custody or tackle"));
            rsOn();hkSelected=0x1b06d571u;hkFrame(120);hkSelected=0;
            expect(rsEnds("weapon selection"));
            rsOn();lockerVisual.readyRequest=true;hkFrame(16);
            expect(rsEnds("toggled off"));
            rsFresh();
            rsOn();
            {
                const auto endedPlays=rsPlays;
                rsPlaying=false;hkFrame(500);
                expect(lockerVisual.ready==LockerVisual::Ready::On);
                hkFrame(400);
                expect(rsEnds("clip ended") && rsPlays==endedPlays);
            }
            // R9: the endless pose was submitted but never read as playing, and no stop was sent: a late start had no owner.
            const auto unseenStops=rsStops;
            rsPlaying=false;lockerVisual.readyRequest=true;hkFrame(16);hkFrame(400);
            expect(lockerVisual.ready==LockerVisual::Ready::Starting && rsStops==unseenStops);
            hkFrame(400);
            expect(rsEnds("not confirmed") && rsStops==unseenStops+1);
            // Cancelled before that confirmation by an arrest, a tackle, the radio, a second press or the holster key: one stop,
            // no replay. Still streaming (5): nothing was submitted, so nothing is stopped.
            for(int lateCase:{0,1,2,3,4,5}){
                rsFresh();
                rsStreamed=lateCase!=5;
                const auto latePlays=rsPlays+(lateCase==5?0u:1u),lateStops=rsStops;
                lockerVisual.readyRequest=true;hkFrame(16);
                expect(rsPlays==latePlays && rsStops==lateStops &&
                       lockerVisual.ready==(lateCase==5?LockerVisual::Ready::Loading:LockerVisual::Ready::Starting));
                if(lateCase==0 || lateCase==5){stage=Custody::Arresting;officer=player;}
                if(lateCase==1)tackle.step=Tackle::Step::Loading;
                if(lateCase==3)lockerVisual.readyRequest=true;
                hkFrame(16,lateCase==4,true,lateCase==2);
                stage=Custody::None;officer={};tackle.step=Tackle::Step::None;
                expect(lockerVisual.ready==LockerVisual::Ready::None && rsStops==lateStops+(lateCase==5?0u:1u));
                rsStreamed=true;hkFrame(16);hkFrame(900);
                expect(lockerVisual.ready==LockerVisual::Ready::None && rsPlays==latePlays && rsStops==lateStops+(lateCase==5?0u:1u));
            }
            rsFresh();
            {
                const auto streamPlays=rsPlays,dictLoads=rsLoads,dictDrops=rsDrops;
                rsStreamed=false;lockerVisual.readyRequest=true;hkFrame(16);hkFrame(400);
                expect(lockerVisual.ready==LockerVisual::Ready::Loading && rsLoads==dictLoads+1);
                hkFrame(400);
                expect(rsEnds("dictionary not ready") && rsPlays==streamPlays);
                // Off the duty outfit: ended, and the dictionary we streamed is released once.
                rsOn();hkFrame(16,false,false);
                expect(rsEnds("not on the duty outfit") && rsDrops==dictDrops+1);
                hkFrame(16,false,false);
                expect(rsDrops==dictDrops+1);
            }
            rsOn();hkNow+=16;lockerVisual.update(player,false,hkNow,false,true,false);
            expect(rsEnds("off duty or player changed"));
            rsFresh();
            rsOn();handItem=hkService;hkFrame(120);handItem=hkUnarmed;
            expect(rsEnds("weapon in hand"));
            rsFresh();
            rsOn();officerCar=car;hkFrame(16);officerCar={};
            expect(rsEnds("vehicle"));
            // R9: a fall while the Armory draw streams ends it before it plays.
            rsFresh();
            {
                const auto fallPlays=plays,fallKeyPlays=hkPlays;
                readyToDraw=false;handItem=hkService;lockerVisual.issued(player,hkService,hkNow);hkFrame(16);
                expect(lockerVisual.drawing(player));
                readyToDraw=true;hkRagdoll=true;hkFrame(16);hkRagdoll=false;
                expect(!lockerVisual.drawing(player));
                hkFrame(16);
                expect(plays==fallPlays && hkPlays==fallKeyPlays && !lockerVisual.drawing(player));
            }
            // R9: an Armory request refused during an arrest works once it is over: one equip, its draw queued.
            {
                const auto afterEquips=hkEquips;
                stage=Custody::Arresting;officer=player;
                expect(issue(player,hkService)==L"Finish the arrest or escort first, then request this item." && hkEquips==afterEquips);
                stage=Custody::None;officer={};
                expect(issue(player,hkService)==L"Item issued. Reserve ammo full." && hkEquips==afterEquips+1 && lockerVisual.drawing(player));
                lockerVisual.release(true);
            }
            // Refused at the press: pistol in hand, sprint, in a vehicle.
            lockerVisual={};fleetSamples.clear();handItem=hkService;hkFrame(0); // armed from the start: no draw transition
            lockerVisual.readyRequest=true;hkFrame(16);
            expect(lockerVisual.ready==LockerVisual::Ready::None && hkHas("Locker / ready / refused / hand not empty"));
            rsFresh();hkSpeed=3.f;lockerVisual.readyRequest=true;hkFrame(16);hkSpeed=0.f;
            expect(lockerVisual.ready==LockerVisual::Ready::None && hkHas("Locker / ready / refused / sprint"));
            rsFresh();officerCar=car;lockerVisual.readyRequest=true;hkFrame(16);officerCar={};
            expect(lockerVisual.ready==LockerVisual::Ready::None && hkHas("Locker / ready / refused / not on foot"));
            // Experimental contact pose (INI [Holster] ReadyContact=1): standing holds the draw clip at .22, walking never does.
            rsFresh();LockerVisual::readyContact=true;rsContact=true;
            rsOn();
            memcpy(&rsFrom,&rsLast.field10,sizeof(rsFrom));
            expect(rsLast.dict==0xa354e861u && rsLast.clip==style("on_spot") && rsFrom==.22f && rsLast.field14==0.f &&
                   rsLast.duration==-1 && rsLast.flags==49 && rsLast.field1c==0xA2D3A818u && hkHas("Locker / ready / on / contact"));
            lvMove=1.f;hkFrame(16);
            expect(rsLast.dict==0x587B440Du && rsLast.field1c==0x72BC0F25u && rsLast.field14==1.f);
            lvMove=0.f;hkFrame(130);
            expect(rsLast.dict==0xa354e861u && rsLast.field14==0.f);
            LockerVisual::readyContact=false;rsContact=false;
            expect(hkHides==rsHides && reseats==rsReseats);
            vh::runtime.call=rsPrev;
            lockerVisual={};officerCar={};handItem=hkUnarmed;lvMove=0.f;hkSpeed=0.f;rsStreamed=false;rsPlaying=false;
        }
        vh::runtime.call=hkBase;
        handItem=0;slotWithService=2;lvMove=0.f;readyToDraw=false;
#pragma pop_macro("expect")
        puts("Locker holster key: FFR duty outfit only (station police ped, Jason/Lucia dressed), preload before the press, disabled "
             "the same frame before the walkable clip, one equip (draw) and one _HIDE_PED_WEAPONS(ped,0,TRUE) (put) per transfer, "
             "game-first race and duplicate press, put without right-side history on the duty outfit, put beside another right-belt "
             "pistol only with slot 3 empty (re-read before the transfer, other pistol read back kept, Test 1), unreadable point with no "
             "object as empty (Test 10), FALSE hand read only when the hand object agrees, ambiguous/occupied/unreadable-with-object/"
             "fast/aim/ragdoll/radio passed to the game with capped TRUE/FALSE read comparison, aim/outfit/duty interrupts and "
             "cleanup, ride belt show (bounded, empty hand, no equip), every trip re-armed from fresh reads, one exit equip+hide "
             "restore per armed trip with a 30 s arrest wait (16 s Test 10 case), selection/hand/key/vehicle cancels, ES9 and "
             "off-outfit fallbacks.");
    }
    lockerVisual={};
    vh::runtime.call=originalVisualCall;
    officerCar=priorVehicle;
    puts("Locker visual: 1.77 s of the draw at 1x, no put-away chained onto our draw, walking first, on-foot belt check, stock exit call, timeout, vehicle and duty reset, verified belt re-seat only with an empty hand, Unarmed 5595784f exit, bounded exit re-reads, ordinary-pistol belt check, manual draw and put-away vanilla only (no stacked clip), Armory draw stopped by walking, aim guards, transient hand reads, observed clip start, owned ES9 belt re-seat, read-only belt probe before show/re-seat, at hidden or changed readback and watch, capped, unknown reads as ?, one guarded on-foot same-slot re-seat per hidden episode (ES9 and K17), watch follows replaced objects, starts on hidden/unavailable, tolerates brief unreadable reads, uniform change check, both belt points visibility-checked after an exit with two different pistols (ambiguous too; second point after the first, no re-seat, first point's watch kept, Test 1), no _HIDE_PED_WEAPONS outside the holster key's put-away and the duty-outfit exit restore, busy copy waits up to 30 s.");
}
