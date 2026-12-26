{
    // Handheld radio and MDT props: streaming, prop spawn, attachment and clips only.
    static const auto originalGearCall=vh::runtime.call;
    static const auto originalSpawn=vh::runtime.spawnObject;
    static unsigned gearLoads=0,gearDrops=0,gearStops=0,gearSpawns=0,gearErased=0,gearAttaches=0,gearDetaches=0;
    static std::vector<std::pair<unsigned,int>> gearPlays; // clip, flags
    static unsigned gearDict=0,gearBoneName=0;
    static int gearDuration=0;
    static float gearMove=0.f,gearMoveLR=0.f; // INPUT_MOVE_UD / INPUT_MOVE_LR as read through GET_CONTROL_NORMAL
    // MDT: the stock Stand Tablet scenario. Whether it runs, starts on request, or someone else's runs.
    static bool gearScenario=false,gearScenarioStarts=true,gearOtherScenario=false;
    static unsigned gearScenarioRequests=0,gearClears=0;
    // The scenario's own carried tablet, and an unrelated carried object.
    static const Entity gearTablet{88,1},gearOtherItem{93,1};
    static Entity gearHeld{};
    static bool gearTabletAlive=false,gearTabletErasable=true;
    static uint64_t gearTabletModel=0x159136a21a7045fcull;
    static unsigned gearTabletErases=0,gearTabletDetaches=0;
    static bool gearTabletHidden=false,gearTabletClaimed=false,gearTurned=false,gearPropShown=false;
    static uint64_t gearModel=0;
    static bool gearReady=false,gearPlaying=true,gearPropAlive=false,gearInCar=false,gearArmed=false,gearDead=false;
    static const Object gearProp{77,1};
    static float gearSpeed=0.f; // the player's GET_ENTITY_SPEED, m/s
    static int gearBoneMissing=0;
    // A replacement player ped (model swap): alive, on foot, not ragdolled, carrying nothing.
    static const Ped gearSwapPed{66,1};
    // The ped our clips, bones, speed and attachment must target (the player, or the swapped-in police ped).
    static Ped gearOwner{};
    static uint64_t gearAttachedTo=0;
    // What changes while the prop spawn yields: 1 the player enters a car, 2 the menu closes, 3 another player ped.
    static int gearSpawnYield=0;
    static Ped gearActive{}; // PLAYER_PED_ID; empty = gearOwner
    gearOwner=player;
    vh::runtime.spawnObject=[](uint64_t key,Vector3,Object* out)->BOOL{
        expect(key==GearVisual::modelFor(gearVisual.item));
        if(gearSpawnYield==1)gearInCar=true;
        if(gearSpawnYield==2)setHandheld(0);
        if(gearSpawnYield==3)gearActive=gearSwapPed;
        gearModel=key;gearPropAlive=true;++gearSpawns;*out=gearProp;return TRUE;
    };
    vh::runtime.call=[]()->uint64_t*{
        std::fill(std::begin(ret),std::end(ret),0);
        switch(current){
            case 0x6471F11FF69D8A77ull:{ // PLAYER_PED_ID
                const Ped gearNow=gearActive.valid()?gearActive:gearOwner;memcpy(ret,&gearNow,sizeof(gearNow));return ret;
            }
            case CustodyClips::valid:ret[0]=1;return ret;
            case CustodyClips::load:gearDict=unsigned(args[0]);++gearLoads;return ret;
            case CustodyClips::ready:ret[0]=gearReady;return ret;
            case CustodyClips::drop:expect(unsigned(args[0])==gearDict);++gearDrops;return ret;
            case CustodyClips::playing:expect(args[0]==gearOwner.a);ret[0]=gearPlaying;return ret;
            case CustodyClips::stop:expect(args[0]==gearOwner.a);++gearStops;return ret;
            case GearVisual::controlNormal:{
                expect(args[0]==0 && (args[1]==GearVisual::moveLR || args[1]==GearVisual::moveUD));
                const float v=args[1]==GearVisual::moveUD?gearMove:gearMoveLR;memcpy(ret,&v,sizeof(v));return ret;
            }
            case CustodyClips::play:{
                expect(args.size()==3 && args[0]==gearOwner.a && args[2]);
                const auto& p=*reinterpret_cast<const CustodyClips::Params*>(args[2]);
                expect(p.dict==gearDict);
                gearDuration=p.duration;
                {
                    // Story radio layout (da8b7054 0x105dd), read at the raw payload offsets (VM offset + 8).
                    const auto* raw=reinterpret_cast<const unsigned char*>(args[2]);
                    auto u32=[raw](size_t at){uint32_t v;memcpy(&v,raw+at,sizeof(v));return v;};
                    auto u64=[raw](size_t at){uint64_t v;memcpy(&v,raw+at,sizeof(v));return v;};
                    auto f32=[raw](size_t at){float v;memcpy(&v,raw+at,sizeof(v));return v;};
                    expect(u32(0x08)==gearDict && u32(0x0c)==p.clip && f32(0x14)==1.f && f32(0x18)==1.f &&
                           u32(0x1c)==0x52768ef6u && f32(0x20)==1.f && f32(0x24)==.125f && u32(0x34)==0 &&
                           u64(0x40)==1 && u64(0x48)==0 && f32(0x50)==-1.f && u32(0x84)==2 && !raw[0x89] && !raw[0x8a]);
                    expect(u64(0x38)<=1); // primary: 0, or 1 for the looping base only
                }
                gearPlays.push_back({p.clip,int(p.flags)});return ret;
            }
            case 0x5ACC207E04945AEFull: // GET_ENTITY_SPEED
                if(args[0]==gearOwner.a){memcpy(ret,&gearSpeed,sizeof(gearSpeed));return ret;}
                return originalGearCall();
            case 0x6C660BB25792A0F9ull: // GET_ENTITY_COORDS: the swapped-in ped stands where the player stood
                if(args[0]==gearSwapPed.a){memcpy(ret,&officerPosition,sizeof(officerPosition));return ret;}
                return originalGearCall();
            case CuffProp::objectCheck:expect(args[0]==GearVisual::walkieModel || args[0]==GearVisual::modelFor(GearVisual::PadWalk) || args[0]==GearVisual::testerModel);ret[0]=1;return ret;
            case GearVisual::startScenario:{
                // (ped, 671519d0, 0, FALSE, 0, -1.f, FALSE) as in 3c80c1e9 and a65f57a9.
                float wait=0;memcpy(&wait,&args.at(6),sizeof(wait));
                expect(args.size()==8 && args[0]==player.a && args[2]==(padWanted?0x34609dacu:0x671519d0u) && !args[3] && !args[4] && !args[5] && wait==-1.f && !args[7]);
                ++gearScenarioRequests;if(gearScenarioStarts)gearScenario=true;return ret;
            }
            case GearVisual::usingScenarioHash:expect(args[0]==player.a && args[2]==GearVisual::scenarioOf(gearVisual.item));ret[0]=gearScenario;return ret;
            case GearVisual::anyScenario:if(args[0]==player.a){ret[0]=gearScenario || gearOtherScenario;return ret;}return originalGearCall();
            case 0xE9500D321E10C3EDull:
                if(args[0]==player.a){++gearClears;gearScenario=false;return ret;}
                return originalGearCall();
            case CuffProp::objectType:
                if(args[0]==gearTablet.a){ret[0]=gearTabletAlive;return ret;}
                if(args[0]==gearOtherItem.a){ret[0]=1;return ret;}
                ret[0]=args[0]==gearProp.a && gearPropAlive;return ret;
            case CuffProp::model:
                if(args[0]==gearProp.a){ret[0]=gearModel;return ret;}
                if(args[0]==gearTablet.a){ret[0]=gearTabletModel;return ret;}
                if(args[0]==gearOtherItem.a){ret[0]=0x1234abcdull;return ret;}
                return originalGearCall();
            case CuffProp::erase:{
                const Entity target=*reinterpret_cast<const Entity*>(args[0]);
                expect(target.a!=gearOtherItem.a);
                if(target.a==gearTablet.a){
                    expect(gearTabletHidden); // never deleted (or dropped) while still visible
                    ++gearTabletErases;if(gearTabletErasable){gearTabletAlive=false;gearHeld={};gearTabletHidden=gearTabletClaimed=false;}
                    return ret;
                }
                ++gearErased;gearPropAlive=false;return ret;
            }
            case 0xB0D3D66927F932D5ull: // the entity the player carries (Escort::heldBy)
                if(args[0]==player.a){memcpy(ret,&gearHeld,sizeof(gearHeld));return ret;}
                if(args[0]==gearSwapPed.a)return ret; // carries nothing
                return originalGearCall();
            case GearVisual::detachCarriable:
                // Test 6: the released tablet was thrown. It must already be hidden, solid-less and claimed.
                expect(args.size()==4 && args[0]==gearTablet.a && !args[2] && !args[3] && gearTabletHidden && gearTabletClaimed);
                ++gearTabletDetaches;gearHeld={};return ret;
            case GearVisual::claimEntity:
                expect(args.size()==4 && args[0]==gearTablet.a && args[2]==1 && args[3]==1 && gearTabletHidden);
                gearTabletClaimed=true;return ret;
            case CuffProp::show:
                if(args[0]==gearTablet.a){expect(!args[2]);gearTabletHidden=true;return ret;}
                expect(args[0]==gearProp.a);gearPropShown=args[2]!=0;return ret;
            case CuffProp::collision:
                if(args[0]==gearTablet.a){expect(!args[2]);return ret;}
                expect(args[0]==gearProp.a);return ret;
            case GearVisual::boneIndex:{
                // Other player models: 1 = no PH_R_Hand (prop-handle bone), 2 = neither hand bone; -1 = missing.
                expect(args[0]==gearOwner.a);
                gearBoneName=unsigned(args[2]);
                const bool missing=gearBoneMissing==2 || (gearBoneMissing==1 && gearBoneName==style("PH_R_Hand"));
                ret[0]=missing?0xffffffffull:40;return ret;
            }
            case GearVisual::bonePosition:expect(args[0]==gearOwner.a);memcpy(ret,&officerPosition,sizeof(officerPosition));return ret;
            case GearVisual::attach:
                expect(args[0]==gearProp.a && args[2]==gearOwner.a);++gearAttaches;gearAttachedTo=args[2];
                // Test 6: speaker faced out; rotation z (low lane of the rotation's second cell) is 180 degrees.
                gearTurned=std::any_of(args.begin(),args.end(),[](uint64_t cell){return uint32_t(cell)==0x43340000u;});
                return ret;
            case GearVisual::attachedTo:ret[0]=args[0]==gearProp.a && gearPropAlive && args[2]==gearAttachedTo;return ret;
            case GearVisual::detach:++gearDetaches;return ret;
            case 0xD1F0E9882BD42914ull:
                if(args[0]==gearProp.a){ret[0]=gearPropAlive;return ret;}
                if(args[0]==gearTablet.a){ret[0]=gearTabletAlive;return ret;}
                if(args[0]==gearOtherItem.a || args[0]==gearSwapPed.a){ret[0]=1;return ret;}
                return originalGearCall();
            case 0xA7E3A4AAB81B1688ull: // ragdoll (Escort::falling)
                if(args[0]==gearSwapPed.a)return ret;
                return originalGearCall();
            case 0x18AFB44582A4E077ull: // IS_ENTITY_DEAD
                if(args[0]==gearSwapPed.a)return ret;
                return originalGearCall();
            case 0x4C80A64DFE011982ull:ret[0]=!gearInCar;return ret;
            case 0xE5D157829F6B52FEull:if(gearInCar)memcpy(ret,&car,sizeof(car));return ret;
            case 0xF5C1568E3496F097ull:ret[0]=gearArmed;return ret;
            case 0x7736AFC7CCE82124ull:
                if(args[0]==player.a){ret[0]=gearDead;return ret;}
                if(args[0]==gearSwapPed.a)return ret;
                return originalGearCall();
            default:return originalGearCall();
        }
    };
    const auto priorStage=stage;
    const auto priorOfficer=officer;
    const auto priorClips=custodyClips;custodyClips={};
    stage=Custody::None;gearVisual={};lockerVisual={};
    const unsigned walkie=style("ambient@iteminteraction@clothing@rh@from_hip@walkietalkie");
    auto clipIs=[](size_t i,const char* name,int flags){
        return gearPlays.size()>i && gearPlays[i].first==style(name) && gearPlays[i].second==flags;
    };
    // 0.7.0 Test #4: the MDT is the stock Stand Tablet scenario (stand.zmt #56); only the walkie is our prop.
    expect(GearVisual::tabletScenario==0x671519d0u && GearVisual::walkieModel==0x811a343152ca7cafull);
    auto lastIs=[](const char* text){return !fleetSamples.empty() && fleetSamples.back()==text;};
    // Story radio layout (checked on every play): intro and outro primary 0, the held loop primary 1.
    ULONGLONG g=100000;
    // Closed: nothing streams or spawns.
    gearVisual.update(player,true,g);
    expect(!gearLoads && !gearSpawns);
    // T opens the radio: intro, then the looping base.
    setHandheld(1);
    gearVisual.update(player,true,g);
    expect(gearLoads==1 && gearDict==walkie && !gearSpawns);
    gearReady=true;g+=50;gearVisual.update(player,true,g);
    expect(gearSpawns==1 && gearModel==GearVisual::walkieModel && gearAttaches==1 && gearBoneName==style("PH_R_Hand"));
    expect(gearTurned && GearVisual::walkieTurn==180.f);
    expect(clipIs(0,"intro",0) && gearDuration==1867);
    g+=1867;gearVisual.update(player,true,g);
    expect(clipIs(1,"base",1) && gearDuration==-1);
    g+=600;gearVisual.update(player,true,g);
    expect(gearPlays.size()==2 && gearVisual.item==GearVisual::Radio);
    // Closing plays the outro with the prop still in hand, then removes it.
    setHandheld(0);
    g+=10;gearVisual.update(player,true,g);
    expect(clipIs(2,"outro",0) && gearDuration==2133 && !gearErased);
    g+=2133;gearVisual.update(player,true,g);
    expect(gearErased==1 && gearDetaches==1 && gearDrops==1 && gearStops==1 && !gearVisual.item);
    // Numpad 5 opens the MDT: the stock scenario owns its prop and grip. No stream, spawn or clip of ours.
    setHandheld(2);
    g+=10;gearVisual.update(player,true,g);
    expect(gearScenarioRequests==1 && gearVisual.item==GearVisual::Tablet && lastIs("Gear / tablet / scenario 671519d0 requested"));
    g+=10;gearVisual.update(player,true,g);
    expect(lastIs("Gear / tablet / scenario confirmed") && gearLoads==1 && gearSpawns==1 && gearPlays.size()==3);
    for(int i=0;i<4;++i){g+=500;gearVisual.update(player,true,g);}
    expect(gearScenarioRequests==1 && !gearClears && gearVisual.item==GearVisual::Tablet);
    // A menu change to another page ends our verified scenario once and swaps straight to the radio.
    setHandheld(1);
    g+=10;gearVisual.update(player,true,g);
    expect(gearClears==1 && !gearScenario && gearLoads==2 && gearDict==walkie && gearErased==1 && gearDrops==1);
    g+=10;gearVisual.update(player,true,g);
    expect(gearSpawns==2 && clipIs(3,"intro",0));
    // Getting into a vehicle stops at once and stays down until the menu changes.
    gearInCar=true;g+=10;gearVisual.update(player,true,g);
    expect(gearErased==2 && gearDrops==2 && !gearVisual.item);
    gearInCar=false;
    for(int i=0;i<4;++i){g+=500;gearVisual.update(player,true,g);}
    expect(gearLoads==2 && gearSpawns==2);
    // Closing and reopening re-arms it.
    setHandheld(0);g+=10;gearVisual.update(player,true,g);
    setHandheld(1);g+=10;gearVisual.update(player,true,g);
    g+=10;gearVisual.update(player,true,g);
    expect(gearLoads==3 && gearSpawns==3);
    // Walking away or another task ends the clip: stop once, never thrash.
    g+=1867;gearVisual.update(player,true,g);
    gearPlaying=false;g+=600;gearVisual.update(player,true,g);
    expect(gearErased==3 && !gearVisual.item);
    for(int i=0;i<6;++i){g+=500;gearVisual.update(player,true,g);}
    expect(gearLoads==3 && gearSpawns==3);
    gearPlaying=true;
    // A gun in hand, custody work or the Armory draw take priority.
    setHandheld(0);g+=10;gearVisual.update(player,true,g);
    auto blockedLines=[](const char* text){
        return std::count_if(fleetSamples.begin(),fleetSamples.end(),[&](const auto& line){return line==text;});
    };
    const auto armedLines=blockedLines("Gear / radio / blocked / weapon in hand");
    gearArmed=true;setHandheld(1);g+=10;gearVisual.update(player,true,g);g+=10;gearVisual.update(player,true,g);
    expect(gearLoads==3 && blockedLines("Gear / radio / blocked / weapon in hand")==armedLines+1); // once per open
    gearArmed=false;stage=Custody::Arresting;officer=player;g+=10;gearVisual.update(player,true,g);
    expect(gearLoads==3);
    // R9: nor during a tackle, whatever the arrest stage says.
    stage=Custody::None;tackle.step=Tackle::Step::Tackling;g+=10;gearVisual.update(player,true,g);
    expect(gearLoads==3 && !gearVisual.item);
    tackle.step=Tackle::Step::None;
    stage=Custody::None;lockerVisual.owner=player;lockerVisual.requested=true;g+=10;gearVisual.update(player,true,g);
    expect(gearLoads==3);
    lockerVisual={};
    // Off duty and death clean up mid-loop.
    g+=10;gearVisual.update(player,true,g);g+=10;gearVisual.update(player,true,g);
    expect(gearLoads==4 && gearSpawns==4);
    gearVisual.update(player,false,g+10);
    expect(gearErased==4 && gearDrops==4 && !gearVisual.item);
    // The ticket pad: its own stock scenario, ended once when the officer steps away.
    setHandheld(0);g+=20;gearVisual.update(player,true,g);
    {
        const auto padRequests=gearScenarioRequests,padClears=gearClears;
        padWanted=GearVisual::Pad;g+=10;gearVisual.update(player,true,g);g+=10;gearVisual.update(player,true,g);
        expect(gearScenarioRequests==padRequests+1 && gearVisual.item==GearVisual::Pad && lastIs("Gear / ticket pad / scenario confirmed"));
        padWanted=0;g+=10;gearVisual.update(player,true,g);
        expect(gearClears==padClears+1 && !gearScenario && !gearVisual.item);
        g+=6000;gearVisual.update(player,true,g);gearScenarioRequests=padRequests;gearClears=padClears;
        // Walking: a pad in the left hand once the standing pose is gone. A stall frees the hands for this ticket.
        const auto was=std::make_tuple(gearLoads,gearDrops,gearStops,gearSpawns,gearErased,gearAttaches,gearDetaches,gearPlays,gearSpeed,gearMove);
        const unsigned loads=gearLoads;
        gearOtherScenario=true;padWanted=GearVisual::PadWalk;g+=10;gearVisual.update(player,true,g);expect(!gearVisual.item && gearLoads==loads);
        gearOtherScenario=false;gearMove=1.f;gearSpeed=1.6f;g+=10;gearVisual.update(player,true,g);g+=10;gearVisual.update(player,true,g);
        expect(gearVisual.item==GearVisual::PadWalk && gearVisual.step==GearVisual::Step::Loop && gearModel==GearVisual::padModels[4] && gearBoneName==style("PH_L_Hand"));
        gearSpeed=0.f;g+=10;gearVisual.update(player,true,g);g+=GearVisual::stallMs;gearVisual.update(player,true,g);expect(padWalkOff);
        padWalkOff=false;padWanted=0;gearMove=0.f;g+=10;gearVisual.update(player,true,g);expect(!gearVisual.item && !gearPropAlive);
        testerWanted=true;g+=10;gearVisual.update(player,true,g);g+=10;gearVisual.update(player,true,g);
        expect(gearVisual.item==GearVisual::Tester && gearModel==GearVisual::testerModel && gearBoneName==style("PH_R_Hand") &&
            gearVisual.clip==style("action_ped_00") && gearVisual.dict!=style("ambient@iteminteraction@clothing@rh@from_hip@walkietalkie"));
        testerWanted=false;g+=10;gearVisual.update(player,true,g);expect(!gearVisual.item && !gearPropAlive);
        std::tie(gearLoads,gearDrops,gearStops,gearSpawns,gearErased,gearAttaches,gearDetaches,gearPlays,gearSpeed,gearMove)=was;
    }
    // Off duty with the MDT open ends our verified scenario once.
    setHandheld(2);g+=20;gearVisual.update(player,true,g);g+=10;gearVisual.update(player,true,g);
    expect(gearScenarioRequests==2 && gearScenario && gearVisual.item==GearVisual::Tablet);
    gearVisual.update(player,false,g+10);
    expect(gearClears==2 && !gearScenario && !gearVisual.item);
    // Death: nothing to end (the game ends it), and nothing is cleared on a dead ped.
    setHandheld(0);g+=20;gearVisual.update(player,true,g);
    setHandheld(2);g+=10;gearVisual.update(player,true,g);g+=10;gearVisual.update(player,true,g);
    expect(gearScenarioRequests==3);
    gearDead=true;g+=10;gearVisual.update(player,true,g);gearDead=false;gearScenario=false;
    expect(gearClears==2 && !gearVisual.item && gearSpawns==4);
    // A slow stream times out once without spawning.
    setHandheld(0);g+=10;gearVisual.update(player,true,g);
    gearReady=false;setHandheld(1);g+=10;gearVisual.update(player,true,g);
    g+=1500;gearVisual.update(player,true,g);
    expect(gearLoads==5 && gearDrops==5 && gearSpawns==4);
    // MDT closed before the scenario starts: a late start is ended once, never left running.
    setHandheld(0);g+=10;gearReady=true;gearVisual.update(player,true,g);
    gearScenarioStarts=false;setHandheld(2);g+=10;gearVisual.update(player,true,g);
    setHandheld(0);g+=10;gearVisual.update(player,true,g);
    expect(lastIs("Gear / tablet / closed before scenario start") && gearVisual.item==GearVisual::Tablet);
    gearScenario=true;g+=10;gearVisual.update(player,true,g);
    expect(gearClears==3 && !gearScenario && !gearVisual.item && gearScenarioRequests==4);
    // Never starts: one bounded timeout, no retry while the MDT stays open.
    setHandheld(2);g+=10;gearVisual.update(player,true,g);
    g+=GearVisual::scenarioStartMs;gearVisual.update(player,true,g);
    expect(lastIs("Gear / tablet / scenario timeout / unsupported") && !gearVisual.item && gearClears==3);
    for(int i=0;i<4;++i){g+=500;gearVisual.update(player,true,g);}
    expect(gearScenarioRequests==5);
    setHandheld(0);g+=10;gearVisual.update(player,true,g);gearScenarioStarts=true;
    // Someone else's scenario is never replaced or ended.
    gearOtherScenario=true;setHandheld(2);g+=10;gearVisual.update(player,true,g);g+=10;gearVisual.update(player,true,g);
    expect(lastIs("Gear / tablet / blocked / scenario already running") && gearScenarioRequests==5 && gearClears==3 && !gearVisual.item);
    setHandheld(0);g+=10;gearVisual.update(player,true,g);gearOtherScenario=false;
    // Walking off ends it: logged once, not restarted while open, nothing cleared.
    setHandheld(2);g+=10;gearVisual.update(player,true,g);g+=10;gearVisual.update(player,true,g);
    gearScenario=false;g+=600;gearVisual.update(player,true,g);
    expect(lastIs("Gear / tablet / scenario interrupted") && !gearVisual.item);
    for(int i=0;i<4;++i){g+=500;gearVisual.update(player,true,g);}
    expect(gearScenarioRequests==6 && gearClears==3);
    setHandheld(0);g+=10;gearVisual.update(player,true,g);
    // Opened while in the car: blocked is logged once, then the scenario follows on foot with the menu still open.
    const auto carLines=blockedLines("Gear / tablet / blocked / not on foot");
    gearInCar=true;setHandheld(2);g+=10;gearVisual.update(player,true,g);g+=10;gearVisual.update(player,true,g);
    expect(gearScenarioRequests==6 && blockedLines("Gear / tablet / blocked / not on foot")==carLines+1);
    gearInCar=false;g+=10;gearVisual.update(player,true,g);g+=10;gearVisual.update(player,true,g);
    expect(gearScenarioRequests==7 && gearVisual.item==GearVisual::Tablet && gearLoads==5 && gearSpawns==4);
    setHandheld(0);g+=10;gearVisual.update(player,true,g);
    expect(gearClears==4 && !gearScenario && !gearVisual.item);
    {
        // after close the scenario's tablet stayed in hand (DROP prompt) and
        // reopening littered more. The new carried tablet is recorded, released and removed on close.
        auto openTablet=[&](bool appears){
            setHandheld(2);g+=10;gearVisual.update(player,true,g);
            if(appears){gearTabletAlive=true;gearHeld=gearTablet;}
            g+=10;gearVisual.update(player,true,g);
        };
        auto closeTablet=[&](){setHandheld(0);g+=10;gearVisual.update(player,true,g);};
        for(int round=0;round<2;++round){ // repeated opens: one removal each, nothing left behind
            const auto erases=gearTabletErases,detaches=gearTabletDetaches,clearsBefore=gearClears;
            openTablet(true);
            expect(gearVisual.item==GearVisual::Tablet && gearVisual.tabletProp==gearTablet);
            for(int i=0;i<4;++i){g+=500;gearVisual.update(player,true,g);} // a held tablet is not custody
            expect(gearVisual.item==GearVisual::Tablet && gearTabletErases==erases);
            closeTablet();
            expect(gearClears==clearsBefore+1 && gearTabletDetaches==detaches+1 && gearTabletErases==erases+1 &&
                   !gearHeld.valid() && !gearVisual.item);
            g+=10;gearVisual.update(player,true,g);
            expect(lastIs("Gear / tablet / tablet prop removed") && !gearVisual.leftover.valid());
        }
        // Closed before the start; the scenario then starts late and hands over its tablet: removed.
        gearScenarioStarts=false;openTablet(false);closeTablet();
        expect(lastIs("Gear / tablet / closed before scenario start"));
        gearScenario=true;gearTabletAlive=true;gearHeld=gearTablet;
        const auto lateErases=gearTabletErases;
        g+=10;gearVisual.update(player,true,g);
        expect(!gearVisual.item && gearTabletErases==lateErases+1 && !gearHeld.valid() && !gearScenario);
        g+=10;gearVisual.update(player,true,g);gearScenarioStarts=true;
        // Removal doesn't take: retries spaced 400 ms apart (Test 6 gave up within a second), the tablet
        // stays hidden throughout, then it stops trying.
        gearTabletErasable=false;
        const auto stuckErases=gearTabletErases;
        openTablet(true);closeTablet();
        expect(gearTabletHidden && gearTabletClaimed && gearTabletErases==stuckErases+1);
        for(int i=0;i<6;++i){g+=10;gearVisual.update(player,true,g);}
        expect(gearTabletErases==stuckErases+1); // not hammered every tick
        for(int i=0;i<4;++i){g+=GearVisual::leftoverRetryMs;gearVisual.update(player,true,g);}
        expect(gearTabletErases==stuckErases+GearVisual::leftoverReads && gearTabletHidden &&
               lastIs("Gear / tablet / tablet prop still present / hidden / gave up"));
        gearTabletErasable=true;gearTabletAlive=false;gearHeld={};gearTabletHidden=gearTabletClaimed=false;
        // A tablet already in hand before opening is not ours: never released or removed.
        gearTabletAlive=true;gearHeld=gearTablet;
        const auto ownedErases=gearTabletErases,ownedDetaches=gearTabletDetaches;
        openTablet(false);
        expect(gearVisual.item==GearVisual::Tablet && !gearVisual.tabletProp.valid());
        closeTablet();
        expect(gearTabletErases==ownedErases && gearTabletDetaches==ownedDetaches && gearHeld==gearTablet);
        gearTabletAlive=false;gearHeld={};
        // Any other carried object blocks the MDT and is never touched.
        gearHeld=gearOtherItem;
        const auto otherRequests=gearScenarioRequests;
        setHandheld(2);g+=10;gearVisual.update(player,true,g);
        expect(lastIs("Gear / tablet / blocked / custody action") && gearScenarioRequests==otherRequests);
        setHandheld(0);g+=10;gearVisual.update(player,true,g);gearHeld={};
        // A non-tablet object handed over mid-scenario: logged, left alone, ends the MDT visual.
        openTablet(false);
        gearHeld=gearOtherItem;g+=10;gearVisual.update(player,true,g);
        expect(!gearVisual.item && gearTabletErases==ownedErases);
        closeTablet();gearHeld={};
        // Scenario never confirmed: a tablet the player picks up meanwhile is not ours, before or after the timeout.
        const auto foreignErases=gearTabletErases,foreignDetaches=gearTabletDetaches;
        gearScenarioStarts=false;openTablet(false);
        gearTabletAlive=true;gearHeld=gearTablet;
        g+=10;gearVisual.update(player,true,g);
        expect(gearVisual.item==GearVisual::Tablet && !gearVisual.tabletProp.valid());
        g+=GearVisual::scenarioStartMs;gearVisual.update(player,true,g);
        for(int i=0;i<4;++i){g+=10;gearVisual.update(player,true,g);}
        expect(!gearVisual.item && gearTabletErases==foreignErases && gearTabletDetaches==foreignDetaches && gearHeld==gearTablet);
        closeTablet();gearScenarioStarts=true;gearTabletAlive=false;gearHeld={};
        // Replaced by another scenario, which hands over a tablet: not recorded, not removed.
        openTablet(false);
        gearScenario=false;gearOtherScenario=true;gearTabletAlive=true;gearHeld=gearTablet;
        g+=600;gearVisual.update(player,true,g);
        for(int i=0;i<4;++i){g+=10;gearVisual.update(player,true,g);}
        expect(!gearVisual.item && gearTabletErases==foreignErases && gearHeld==gearTablet && lastIs("Gear / tablet / scenario interrupted"));
        closeTablet();gearOtherScenario=false;gearTabletAlive=false;gearHeld={};
        // 0.7.0 Test #5 (21:07:00, 21:07:43): right after our clear the scenario still reads as running
        // (its exit) and the tablet reaches the hand only later. The watch waits it out, then removes it.
        const auto lateClears=gearClears;
        openTablet(false);closeTablet();
        const auto closedAt=g;
        expect(gearClears==lateClears+1 && gearVisual.lateUntil==closedAt+GearVisual::lateWindowMs);
        gearOtherScenario=true; // the scenario exit, still "any scenario"
        for(int i=0;i<10;++i){g+=100;gearVisual.update(player,true,g);}
        expect(gearVisual.lateUntil && lastIs("Gear / tablet / late watch / scenario still exiting") &&
               gearTabletErases==foreignErases && gearTabletDetaches==foreignDetaches);
        gearOtherScenario=false;gearTabletAlive=true;gearHeld=gearTablet;
        g+=100;gearVisual.update(player,true,g);
        expect(lastIs("Gear / tablet / late tablet prop released after 1100 ms") && gearTabletDetaches==foreignDetaches+1 &&
               gearTabletErases==foreignErases+1 && !gearHeld.valid() && !gearVisual.lateUntil);
        g+=10;gearVisual.update(player,true,g);
        expect(lastIs("Gear / tablet / tablet prop removed"));
        // Walked out of our confirmed scenario: its tablet is released the same way once carried.
        const auto walkErases=gearTabletErases;
        openTablet(false);
        gearScenario=false;g+=600;gearVisual.update(player,true,g);
        expect(lastIs("Gear / tablet / scenario interrupted") && gearVisual.lateUntil);
        gearTabletAlive=true;gearHeld=gearTablet;g+=100;gearVisual.update(player,true,g);
        expect(lastIs("Gear / tablet / late tablet prop released after 100 ms") && gearTabletErases==walkErases+1 && !gearHeld.valid());
        g+=10;gearVisual.update(player,true,g);closeTablet();
        // Bounded: nothing carried within the window; a tablet picked up afterwards is never touched.
        openTablet(false);closeTablet();
        g+=GearVisual::lateWindowMs;gearVisual.update(player,true,g);
        expect(lastIs("Gear / tablet / no late tablet after 5000 ms") && !gearVisual.lateUntil);
        gearTabletAlive=true;gearHeld=gearTablet;
        for(int i=0;i<4;++i){g+=10;gearVisual.update(player,true,g);}
        expect(gearTabletErases==walkErases+1 && gearHeld==gearTablet);
        gearTabletAlive=false;gearHeld={};
        // An exit that never finishes within the window: logged once, nothing removed.
        openTablet(false);closeTablet();gearOtherScenario=true;
        g+=GearVisual::lateWindowMs;gearVisual.update(player,true,g);
        expect(lastIs("Gear / tablet / late watch ended / scenario still active after 5000 ms") && !gearVisual.lateUntil &&
               gearTabletErases==walkErases+1);
        gearOtherScenario=false;
        // Already carrying the player's own tablet when ours ends: that object is never ours.
        gearTabletAlive=true;gearHeld=gearTablet;
        openTablet(false);closeTablet();
        for(int i=0;i<3;++i){g+=100;gearVisual.update(player,true,g);}
        expect(gearTabletErases==walkErases+1 && gearHeld==gearTablet);
        gearTabletAlive=false;gearHeld={};
        // Walking from a standstill with the MDT open: our stationary scenario ends at once (never trapped),
        // its tablet is released once carried, and the scenario isn't restarted while the MDT stays open.
        {
            const auto mvClears=gearClears,mvRequests=gearScenarioRequests,mvErases=gearTabletErases;
            openTablet(false);
            gearMove=1.f;g+=10;gearVisual.update(player,true,g);
            expect(lastIs("Gear / tablet / moving / scenario ended") && gearClears==mvClears+1 && !gearScenario && !gearVisual.item);
            gearTabletAlive=true;gearHeld=gearTablet;g+=100;gearVisual.update(player,true,g);
            expect(gearTabletErases==mvErases+1 && !gearHeld.valid() && !gearVisual.lateUntil);
            for(int i=0;i<4;++i){g+=500;gearVisual.update(player,true,g);}
            expect(gearScenarioRequests==mvRequests+1);
            gearMove=0.f;closeTablet();
        }
        // Our tablet first carried exactly as our scenario ends (walked out): released at once, never
        // taken for something the player already held (it was not held at the open).
        {
            const auto endErases=gearTabletErases;
            const auto endLines=blockedLines("Gear / tablet / tablet prop released at scenario end");
            openTablet(false);
            gearScenario=false;gearTabletAlive=true;gearHeld=gearTablet;g+=600;gearVisual.update(player,true,g);
            expect(lastIs("Gear / tablet / scenario interrupted") && gearTabletErases==endErases+1 && !gearHeld.valid() &&
                   !gearVisual.lateUntil && blockedLines("Gear / tablet / tablet prop released at scenario end")==endLines+1);
            g+=10;gearVisual.update(player,true,g);closeTablet();
        }
        // Rapid reopen while our previous scenario is still exiting: no new scenario and no suppression until
        // the old tablet is released, so it can't leak into the new open.
        {
            const auto reRequests=gearScenarioRequests,reErases=gearTabletErases;
            openTablet(false);closeTablet();
            gearOtherScenario=true;
            setHandheld(2);g+=10;gearVisual.update(player,true,g);g+=10;gearVisual.update(player,true,g);
            expect(gearScenarioRequests==reRequests+1 && !gearVisual.item && gearVisual.lateUntil && !gearVisual.suppressedFor);
            gearOtherScenario=false;gearTabletAlive=true;gearHeld=gearTablet;
            g+=10;gearVisual.update(player,true,g);
            expect(gearTabletErases==reErases+1 && gearScenarioRequests==reRequests+2 && gearVisual.item==GearVisual::Tablet &&
                   !gearVisual.heldBefore.valid());
            g+=10;gearVisual.update(player,true,g);closeTablet();
            g+=GearVisual::lateWindowMs;gearVisual.update(player,true,g);
            expect(!gearVisual.lateUntil && gearTabletErases==reErases+1);
        }
        expect(gearLoads==5 && gearSpawns==4); // the tablet never streams or spawns anything of ours
    }
    {
        // Test 8: the story radio layout (secondary 1) is kept through walking and standing. Only a real stall
        // (movement held, under walkSpeed for stallMs) stops our clip and hides the walkie for that open.
        const auto movePlays=gearPlays.size();const auto moveStops=gearStops;const auto moveErased=gearErased;
        auto walkOpen=[&]{setHandheld(1);g+=10;gearVisual.update(player,true,g);g+=10;gearVisual.update(player,true,g);};
        auto radioLogged=[](const char* part){
            return std::any_of(fleetSamples.begin(),fleetSamples.end(),[part](const std::string& radioLine){return radioLine.find(part)!=std::string::npos;});
        };
        const auto walkLines=blockedLines("Gear / radio / walking / clip playing / 1.4 m/s");
        gearMove=0.f;gearMoveLR=0.f;gearSpeed=0.f;gearPlaying=true;
        // Standstill open, then walking during the intro: nothing stopped or hidden, one walk line.
        walkOpen();
        expect(gearVisual.item==GearVisual::Radio && clipIs(movePlays,"intro",0) && gearPropShown);
        gearMove=1.f;gearSpeed=1.4f;g+=10;gearVisual.update(player,true,g);
        expect(gearStops==moveStops && !gearVisual.lowered && gearPropShown && lastIs("Gear / radio / walking / clip playing / 1.4 m/s"));
        expect(gearPlays.size()==movePlays+2 && clipIs(movePlays+1,"base",1) && gearVisual.step==GearVisual::Step::Loop);
        // Still walking when the intro ends: the looping base (primary 1) follows, still unstopped.
        for(int i=0;i<6;++i){g+=500;gearVisual.update(player,true,g);}
        expect(gearPlays.size()==movePlays+2 && clipIs(movePlays+1,"base",1) && gearStops==moveStops && gearPropShown &&
               blockedLines("Gear / radio / walking / clip playing / 1.4 m/s")==walkLines+1);
        // Stopping logs the walk once with its duration, slowest pace and playback; the loop continues.
        gearMove=0.f;gearSpeed=0.f;g+=10;gearVisual.update(player,true,g);
        expect(lastIs("Gear / radio / walk ended / 3010 ms / min 1.4 m/s / clip playing") && gearStops==moveStops && gearPropShown);
        // Starting from rest with speed lagging the input for under stallMs: not a stall.
        gearMove=1.f;g+=10;gearVisual.update(player,true,g);
        g+=GearVisual::stallMs-10;gearVisual.update(player,true,g);
        gearSpeed=1.2f;g+=10;gearVisual.update(player,true,g);
        expect(gearStops==moveStops && !gearVisual.lowered && lastIs("Gear / radio / walking / clip playing / 1.2 m/s"));
        gearMove=0.f;gearSpeed=0.f;
        for(int i=0;i<4;++i){g+=500;gearVisual.update(player,true,g);}
        expect(radioLogged("min 1.2 m/s / clip playing") && gearPlays.size()==movePlays+2 && gearStops==moveStops && gearPropShown);
        // Closing from a standstill plays the outro (primary 0).
        setHandheld(0);g+=10;gearVisual.update(player,true,g);
        expect(clipIs(movePlays+2,"outro",0) && gearVisual.item==GearVisual::Radio);
        g+=GearVisual::outroMs;gearVisual.update(player,true,g);
        expect(!gearVisual.item && gearErased==moveErased+1);
        // Opened while already walking: straight to the raised hold, walkie shown.
        gearMove=1.f;gearSpeed=1.4f;
        auto walkPlays=gearPlays.size();
        auto walkStops=gearStops;
        walkOpen();
        expect(gearPlays.size()==walkPlays+1 && clipIs(walkPlays,"base",1) && gearDuration==-1 && gearPropShown &&
               !gearVisual.lowered && lastIs("Gear / radio / moving / hold started"));
        for(int i=0;i<4;++i){g+=500;gearVisual.update(player,true,g);}
        expect(gearPlays.size()==walkPlays+1 && gearStops==walkStops && gearPropShown && gearVisual.item==GearVisual::Radio);
        // Closing mid-walk: no outro, our clip stopped and the walkie removed.
        setHandheld(0);g+=10;gearVisual.update(player,true,g);
        expect(!gearVisual.item && gearPlays.size()==walkPlays+1 && gearStops==walkStops+1 && gearErased==moveErased+2);
        // A real stall (Test 7: 1.4 m/s to 0 under the clip): released after stallMs, hidden, never restarted this open.
        walkPlays=gearPlays.size();
        walkOpen();
        walkStops=gearStops;
        gearSpeed=.1f;g+=10;gearVisual.update(player,true,g);
        g+=GearVisual::stallMs-1;gearVisual.update(player,true,g);
        expect(gearStops==walkStops && gearPropShown); // not yet
        g+=1;gearVisual.update(player,true,g);
        expect(gearStops==walkStops+1 && gearVisual.lowered && !gearVisual.clip && gearPropAlive && !gearPropShown &&
               gearVisual.item==GearVisual::Radio && lastIs("Gear / radio / stalled 0.1 m/s for 500 ms / clip stopped, walkie hidden"));
        gearSpeed=1.4f;
        for(int i=0;i<4;++i){g+=500;gearVisual.update(player,true,g);}
        gearMove=0.f;gearSpeed=0.f;
        for(int i=0;i<4;++i){g+=500;gearVisual.update(player,true,g);}
        expect(gearPlays.size()==walkPlays+1 && gearStops==walkStops+1 && !gearPropShown && gearVisual.item==GearVisual::Radio);
        setHandheld(0);g+=10;gearVisual.update(player,true,g);
        expect(!gearVisual.item && gearPlays.size()==walkPlays+1 && gearErased==moveErased+3);
        // Per open: the next walking open holds the radio again; playback lost while walking is the usual abandon.
        gearMove=1.f;gearSpeed=1.4f;
        walkPlays=gearPlays.size();
        walkOpen();
        expect(clipIs(walkPlays,"base",1) && !gearVisual.lowered && gearPropShown);
        gearPlaying=false;g+=600;gearVisual.update(player,true,g);
        expect(!gearVisual.item && lastIs("Gear / radio / clip interrupted / while moving") && gearErased==moveErased+4);
        for(int i=0;i<4;++i){g+=500;gearVisual.update(player,true,g);}
        expect(gearPlays.size()==walkPlays+1 && !gearVisual.item);
        gearPlaying=true;setHandheld(0);g+=10;gearVisual.update(player,true,g);
        // A weapon drawn mid-walk: the usual interruption cleanup stops our clip.
        walkOpen();
        walkStops=gearStops;
        gearArmed=true;g+=10;gearVisual.update(player,true,g);
        expect(!gearVisual.item && gearStops==walkStops+1 && gearErased==moveErased+5);
        gearArmed=false;setHandheld(0);g+=10;gearVisual.update(player,true,g);
        // Walking during the outro still ends it at once.
        gearMove=0.f;gearSpeed=0.f;
        walkOpen();
        setHandheld(0);g+=10;gearVisual.update(player,true,g);
        expect(clipIs(gearPlays.size()-1,"outro",0) && gearVisual.item==GearVisual::Radio);
        gearMove=1.f;g+=10;gearVisual.update(player,true,g);
        expect(!gearVisual.item && gearErased==moveErased+6);
        gearMove=0.f;
        // The real control hashes (joaat INPUT_MOVE_LR / INPUT_MOVE_UD), not enum indices.
        expect(GearVisual::moveLR==0x4D8FB4C1u && GearVisual::moveUD==0xFDA83190u);
        // Sideways alone is intent; a stall on a clip submitted but not yet confirmed playing still stops it.
        walkOpen();
        gearPlaying=false;
        walkStops=gearStops;
        gearMoveLR=-1.f;g+=10;gearVisual.update(player,true,g);
        g+=GearVisual::stallMs;gearVisual.update(player,true,g);
        expect(gearVisual.lowered && gearStops==walkStops+1 && gearVisual.item==GearVisual::Radio && gearPropAlive && !gearPropShown &&
               lastIs("Gear / radio / stalled 0.0 m/s for 500 ms / clip stopped, walkie hidden"));
        gearMoveLR=0.f;gearPlaying=true;
        setHandheld(0);g+=10;gearVisual.update(player,true,g);
        expect(!gearVisual.item && gearErased==moveErased+7);
        // Test 2: the first stride (0.3 m/s, under walkSpeed) cancels the intro just as the poll falls due:
        // the raised hold takes over instead of an abandon.
        walkPlays=gearPlays.size();
        walkOpen();
        walkStops=gearStops;
        expect(clipIs(walkPlays,"intro",0) && gearVisual.step==GearVisual::Step::Intro);
        gearPlaying=false;gearMove=1.f;gearSpeed=.3f;
        g+=GearVisual::checkMs;
        expect(g>=gearVisual.checkAt);
        gearVisual.update(player,true,g);
        expect(gearVisual.item==GearVisual::Radio && gearVisual.step==GearVisual::Step::Loop && !gearVisual.lowered &&
               gearPlays.size()==walkPlays+2 && clipIs(walkPlays+1,"base",1) && gearDuration==-1 &&
               gearStops==walkStops && gearPropShown && lastIs("Gear / radio / walking / intro to raised hold"));
        // The hold plays: the next poll keeps it. The switch does not restart or disarm the stall watchdog.
        gearPlaying=true;
        g+=GearVisual::checkMs;gearVisual.update(player,true,g);
        expect(gearVisual.item==GearVisual::Radio && !gearVisual.lowered && gearPlays.size()==walkPlays+2 && gearStops==walkStops);
        g+=GearVisual::stallMs-GearVisual::checkMs;gearVisual.update(player,true,g);
        expect(gearVisual.lowered && gearStops==walkStops+1 && !gearPropShown &&
               lastIs("Gear / radio / stalled 0.3 m/s for 500 ms / clip stopped, walkie hidden"));
        gearMove=0.f;gearSpeed=0.f;
        setHandheld(0);g+=10;gearVisual.update(player,true,g);
        expect(!gearVisual.item && gearErased==moveErased+8);
        // A gently held stick really walking under walkSpeed is not a stall; the same stick with no motion is.
        walkOpen();
        walkStops=gearStops;
        gearMove=.4f;gearSpeed=.3f;g+=10;gearVisual.update(player,true,g);
        expect(lastIs("Gear / radio / walking / clip playing / 0.3 m/s"));
        for(int i=0;i<4;++i){g+=500;gearVisual.update(player,true,g);}
        expect(gearVisual.item==GearVisual::Radio && !gearVisual.lowered && gearStops==walkStops && gearPropShown);
        gearSpeed=0.f;g+=10;gearVisual.update(player,true,g);
        g+=GearVisual::stallMs;gearVisual.update(player,true,g);
        expect(gearVisual.lowered && gearStops==walkStops+1 && !gearPropShown &&
               lastIs("Gear / radio / stalled 0.0 m/s for 500 ms / clip stopped, walkie hidden"));
        gearMove=0.f;
        setHandheld(0);g+=10;gearVisual.update(player,true,g);
        expect(!gearVisual.item && gearErased==moveErased+9);
    }
    {
        // Other player models (any ped as the player, not only Jason / Lucia): hand bones are looked up per ped.
        gearMove=0.f;gearMoveLR=0.f;gearSpeed=0.f;gearPlaying=true;
        const auto bonePlays=gearPlays.size();const auto boneSpawns=gearSpawns;const auto boneErased=gearErased;
        auto boneLogged=[](const char* boneText){
            return std::any_of(fleetSamples.begin(),fleetSamples.end(),[boneText](const std::string& boneLine){return boneLine==boneText;});
        };
        // No PH_R_Hand prop-handle bone: SKEL_R_Hand is used, the walkie attaches and the intro plays as usual.
        gearBoneMissing=1;
        setHandheld(1);g+=10;gearVisual.update(player,true,g);g+=10;gearVisual.update(player,true,g);
        expect(gearVisual.item==GearVisual::Radio && gearVisual.owner==player && gearSpawns==boneSpawns+1 &&
               gearBoneName==style("SKEL_R_Hand") && clipIs(bonePlays,"intro",0) && gearPropShown &&
               boneLogged("Gear / radio / attached / hand bone fallback"));
        setHandheld(0);g+=10;gearVisual.update(player,true,g);
        g+=GearVisual::outroMs;gearVisual.update(player,true,g);
        expect(!gearVisual.item && gearErased==boneErased+1);
        // Neither hand bone: fails before any spawn or clip, stream released, no retry while the radio stays open.
        gearBoneMissing=2;
        const auto boneLoads=gearLoads;const auto boneStops=gearStops;const auto bonePlayed=gearPlays.size();
        setHandheld(1);g+=10;gearVisual.update(player,true,g);g+=10;gearVisual.update(player,true,g);
        expect(!gearVisual.item && gearLoads==boneLoads+1 && gearDrops==gearLoads && gearSpawns==boneSpawns+1 &&
               gearPlays.size()==bonePlayed && gearStops==boneStops && gearVisual.suppressedFor==GearVisual::Radio &&
               lastIs("Gear / radio / prop unconfirmed"));
        for(int i=0;i<4;++i){g+=500;gearVisual.update(player,true,g);}
        expect(gearLoads==boneLoads+1 && gearSpawns==boneSpawns+1 && !gearVisual.item);
        setHandheld(0);g+=10;gearVisual.update(player,true,g);
        gearBoneMissing=0;
        // The player ped handle changes with the radio up, as the locker does for a [PoliceModels] officer:
        // the locker records the new ped as uniformPed and it becomes the player. The radio only sees handles.
        setHandheld(1);g+=10;gearVisual.update(player,true,g);g+=10;gearVisual.update(player,true,g);
        expect(gearVisual.item==GearVisual::Radio && gearVisual.owner==player && gearPropAlive && gearAttachedTo==player.a);
        const auto savedUniform=uniformPed;
        uniformPed=gearSwapPed;
        const auto swapStops=gearStops;const auto swapErased=gearErased;const auto swapDetaches=gearDetaches;
        const auto swapLoads=gearLoads;const auto swapAttaches=gearAttaches;const auto swapPlays=gearPlays.size();
        g+=10;gearVisual.update(gearSwapPed,true,g); // old ped's stop/detach checked against gearOwner (still the player)
        // Old ped: clip stopped, walkie detached and deleted. New ped: eligible, so the open restarts on it (streaming).
        expect(gearStops==swapStops+1 && gearErased==swapErased+1 && gearDetaches==swapDetaches+1 && !gearPropAlive &&
               boneLogged("Gear / radio / player changed") && gearVisual.item==GearVisual::Radio &&
               gearVisual.owner==gearSwapPed && gearVisual.step==GearVisual::Step::Loading && gearLoads==swapLoads+1);
        // From here every bone, attachment, clip and speed call must target the police ped.
        gearOwner=gearSwapPed;
        // Equip while already walking: walkie on the police ped's prop-handle bone, the held loop (primary 1) on it.
        gearMove=1.f;gearSpeed=1.4f;
        g+=10;gearVisual.update(gearSwapPed,true,g);
        expect(gearAttaches==swapAttaches+1 && gearAttachedTo==gearSwapPed.a && gearBoneName==style("PH_R_Hand") &&
               gearPropAlive && gearPropShown && gearPlays.size()==swapPlays+1 && clipIs(swapPlays,"base",1) &&
               gearDuration==-1 && lastIs("Gear / radio / moving / hold started"));
        // Walking keeps the hold on the new ped; the periodic checks find it playing and attached to that ped.
        for(int i=0;i<4;++i){g+=500;gearVisual.update(gearSwapPed,true,g);}
        expect(gearVisual.item==GearVisual::Radio && !gearVisual.lowered && gearStops==swapStops+1 && gearPropShown &&
               boneLogged("Gear / radio / walking / clip playing / 1.4 m/s") && gearPlays.size()==swapPlays+1);
        // Closing mid-walk: no outro; the new ped's clip stopped, walkie detached and deleted, stream released.
        setHandheld(0);g+=10;gearVisual.update(gearSwapPed,true,g);
        expect(!gearVisual.item && gearPlays.size()==swapPlays+1 && gearStops==swapStops+2 && gearDetaches==swapDetaches+2 &&
               gearErased==swapErased+2 && !gearPropAlive && gearLoads==gearDrops && gearSpawns==gearErased);
        // Back to the usual player, and the locker's state as it was.
        gearOwner=player;uniformPed=savedUniform;gearMove=0.f;gearSpeed=0.f;
        g+=10;gearVisual.update(player,true,g);
        expect(!gearVisual.item && gearLoads==gearDrops && gearSpawns==gearErased);
    }
    {
        // Continuity and ownership: slow walking, unconfirmed clips, a quick reopen, a player change and a yielding spawn.
        gearMove=0.f;gearMoveLR=0.f;gearSpeed=0.f;gearPlaying=true;
        auto contTick=[&](Ped contPed,ULONGLONG contMs){g+=contMs;gearVisual.update(contPed,true,g);};
        auto contOpen=[&]{setHandheld(1);contTick(player,10);contTick(player,10);};
        // A gentle diagonal stick: under .25 on each axis, yet the player walks and the stride cancels the intro.
        auto contPlays=gearPlays.size();auto contStops=gearStops;auto contErased=gearErased;
        contOpen();
        expect(clipIs(contPlays,"intro",0));
        gearMove=.24f;gearMoveLR=.24f;gearSpeed=.3f;gearPlaying=false;
        contTick(player,GearVisual::checkMs);
        expect(gearVisual.item==GearVisual::Radio && gearVisual.step==GearVisual::Step::Loop && gearPlays.size()==contPlays+2 &&
               clipIs(contPlays+1,"base",1) && gearErased==contErased && gearPropShown);
        gearPlaying=true;
        for(int i=0;i<4;++i)contTick(player,500);
        expect(gearVisual.item==GearVisual::Radio && !gearVisual.lowered && gearPlays.size()==contPlays+2 && gearStops==contStops);
        gearMove=1.f;gearMoveLR=0.f;gearSpeed=1.4f;setHandheld(0);contTick(player,10);
        expect(!gearVisual.item && gearErased==contErased+1);
        // Opened at that same slow walk: straight to the hold, never the intro.
        gearMove=.24f;gearMoveLR=.24f;gearSpeed=.3f;contPlays=gearPlays.size();
        contOpen();
        expect(gearPlays.size()==contPlays+1 && clipIs(contPlays,"base",1));
        gearMove=1.f;gearMoveLR=0.f;gearSpeed=1.4f;setHandheld(0);contTick(player,10);
        expect(!gearVisual.item);
        // Closed before the endless hold reads as playing: it is stopped anyway, or it would start with no walkie.
        contOpen();
        contStops=gearStops;gearPlaying=false;setHandheld(0);contTick(player,10);
        expect(!gearVisual.item && gearStops==contStops+1);
        gearPlaying=true;gearMove=0.f;gearSpeed=0.f;
        // Reopened during the put-away: the same walkie goes back up, and an interrupted outro can't keep it down.
        contOpen();
        setHandheld(0);contTick(player,10);
        expect(gearVisual.step==GearVisual::Step::Outro);
        contPlays=gearPlays.size();contErased=gearErased;
        const auto contSpawns=gearSpawns;
        setHandheld(1);gearPlaying=false;contTick(player,GearVisual::checkMs);gearPlaying=true;
        expect(gearVisual.item==GearVisual::Radio && gearVisual.step==GearVisual::Step::Loop && gearPlays.size()==contPlays+1 &&
               clipIs(contPlays,"base",1) && gearSpawns==contSpawns && gearErased==contErased);
        contTick(player,GearVisual::outroMs);
        expect(gearVisual.item==GearVisual::Radio && gearPropAlive && gearErased==contErased);
        // Lost on this ped: down for the rest of the open, but only for this ped. A locker swap raises it on the new one.
        gearPlaying=false;contTick(player,600);gearPlaying=true;
        expect(!gearVisual.item && lastIs("Gear / radio / clip interrupted"));
        auto contLoads=gearLoads;
        for(int i=0;i<4;++i)contTick(player,500);
        contTick(Ped{},10);contTick(player,10); // a moment without a player is not a new one
        expect(!gearVisual.item && gearLoads==contLoads);
        gearOwner=gearSwapPed;contTick(gearSwapPed,10);
        expect(gearVisual.item==GearVisual::Radio && gearVisual.owner==gearSwapPed && gearLoads==contLoads+1);
        setHandheld(0);contTick(gearSwapPed,10);
        gearOwner=player;contTick(player,10);
        expect(!gearVisual.item);
        // The spawn yields and something changes meanwhile: our prop is deleted, nothing attached or played.
        for(int contCase:{1,2,3}){
            contPlays=gearPlays.size();contErased=gearErased;contLoads=gearLoads;
            const auto contAttaches=gearAttaches;
            gearSpawnYield=contCase;contOpen();gearSpawnYield=0;
            expect(!gearVisual.item && !gearPropAlive && gearErased==contErased+1 && gearAttaches==contAttaches &&
                   gearPlays.size()==contPlays && gearLoads==contLoads+1 &&
                   lastIs(contCase==1?"Gear / radio / interrupted during spawn":contCase==2?"Gear / radio / closed during spawn":
                                      "Gear / radio / player changed during spawn"));
            if(contCase==3){
                // The menu is still open: the next tick starts on the new player.
                gearOwner=gearSwapPed;contTick(gearSwapPed,10);
                expect(gearVisual.item==GearVisual::Radio && gearVisual.owner==gearSwapPed);
                setHandheld(0);contTick(gearSwapPed,10);
                gearOwner=player;gearActive={};
            }
            gearInCar=false;setHandheld(0);contTick(player,10);
            expect(!gearVisual.item && gearLoads==gearDrops && gearSpawns==gearErased);
        }
    }
    {
        // R9: a tackle starting with the radio or MDT up takes the player: ended once, not raised again during it, nor after
        // it while the same menu stays open. The next open works.
        gearMove=0.f;gearMoveLR=0.f;gearSpeed=0.f;gearPlaying=true;
        gearScenario=false;gearScenarioStarts=true;gearOtherScenario=false;gearHeld={};
        auto tackleTick=[&](ULONGLONG tackleMs){g+=tackleMs;gearVisual.update(player,true,g);};
        setHandheld(1);tackleTick(10);tackleTick(10);
        expect(gearVisual.item==GearVisual::Radio && gearPropAlive);
        const auto tackleStops=gearStops,tackleErased=gearErased,tackleLoads=gearLoads,tackleClears=gearClears;
        tackle.step=Tackle::Step::Loading;tackleTick(10);
        expect(!gearVisual.item && !gearPropAlive && gearStops==tackleStops+1 && gearErased==tackleErased+1 &&
               lastIs("Gear / radio / interrupted"));
        for(int i=0;i<4;++i)tackleTick(500);
        tackle.step=Tackle::Step::None;tackleTick(500);
        expect(!gearVisual.item && gearLoads==tackleLoads && gearStops==tackleStops+1 && gearClears==tackleClears);
        setHandheld(0);tackleTick(10);
        setHandheld(2);tackleTick(10);tackleTick(10);
        expect(gearVisual.item==GearVisual::Tablet && gearScenario);
        tackle.step=Tackle::Step::Loading;tackleTick(10);
        expect(!gearVisual.item && !gearScenario && gearClears==tackleClears+1);
        tackleTick(500);
        expect(gearClears==tackleClears+1);
        tackle.step=Tackle::Step::None;
        setHandheld(0);tackleTick(10);
        setHandheld(1);tackleTick(10);
        expect(gearVisual.item==GearVisual::Radio && gearLoads==tackleLoads+1);
        setHandheld(0);tackleTick(10);
        expect(!gearVisual.item);
    }
    // Every stream released and every prop removed.
    expect(gearLoads==gearDrops && gearSpawns==gearErased);
    setHandheld(0);gearVisual={};
    stage=priorStage;officer=priorOfficer;custodyClips=priorClips;
    vh::runtime.call=originalGearCall;
    vh::runtime.spawnObject=originalSpawn;
    puts("Handheld gear: radio intro, loop and outro, MDT tablet, page switch, vehicle, armed, custody, draw, off-duty, death, timeout and stale-close cleanup without leaks.");
}
