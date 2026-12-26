// The player's escort holds the prisoner's arm (Escort::hold, patrol/native-custody.inc), through a local native mock.
// Explicit times, the harness call() restored at the end. Simulated only, not live behaviour.
{
    static const Ped egMe{971,1},egHim{972,1},egGuard{973,1};
    static Vector3 egMePos{},egHimPos{};
    static float egYaw=0.f,egSpeed=0.f;
    static bool egAttached=false,egSticks=true,egWall=false,egWallBehind=false,egBehindRay=false,egArmed=false,egFalling=false,egDown=false,egInCar=false,egClips=true,egCarryBits=false;
    static int egAttaches=0,egDetaches=0,egFollows=0,egPlaces=0,egLoads=0,egDrops=0,egPoses=0,egSteps=0,egClears=0;
    static unsigned egArm=0,egLegs=0;   // the clip dictionary playing on the officer / the prisoner
    static float egArmPhase=0.f,egArmSpeed=0.f,egLegSpeed=0.f,egLegPhase=0.f;
    static Vector3 egOffset{},egRotation{};
    const auto egOriginal=vh::runtime.call;
    const auto egExists=vh::runtime.exists;
    vh::runtime.exists=[](uint64_t)->BOOL{return TRUE;};
    vh::runtime.call=[]()->uint64_t*{
        std::fill(std::begin(ret),std::end(ret),0);
        auto ent=[](size_t i){Entity e;if(args.size()>i+1){e.a=args[i];e.b=args[i+1];}return e;};
        auto giveF=[](float f){std::memcpy(ret,&f,sizeof f);};
        auto giveV=[](Vector3 p){std::memcpy(ret,&p,sizeof p);};
        auto world=[](Vector3 o){return Vector3{egMePos.x+o.x*std::cos(egYaw)-o.y*std::sin(egYaw),
                                                egMePos.y+o.x*std::sin(egYaw)+o.y*std::cos(egYaw),egMePos.z+o.z,0};};
        const Entity e0=ent(0);
        switch(current){
            case 0xD1F0E9882BD42914ull:ret[0]=e0==egMe || e0==egHim || e0==egGuard;break; // DOES_ENTITY_EXIST
            case 0x4C80A64DFE011982ull:ret[0]=1;break;                                    // on foot
            case 0xE5D157829F6B52FEull:if(egInCar && e0==egMe){ret[0]=974;ret[1]=1;}break; // vehicle in use
            case 0x6C660BB25792A0F9ull:giveV(e0==egHim?(egAttached?world(egOffset):egHimPos):egMePos);break;
            case 0x4F1ED7B7E7660CD7ull:{Vector3 o{};std::memcpy(&o,&args.at(2),sizeof o);giveV(world(o));break;}
            case 0x91D0AAF83DCF226Aull:giveF(e0==egMe?egYaw:0.f);break;                   // heading
            case 0x5ACC207E04945AEFull:giveF(e0==egMe?egSpeed:0.f);break;
            case 0xF5C1568E3496F097ull:ret[0]=e0==egMe && egArmed;break;                  // armed
            case 0x436EF97A8B1AA64Cull:ret[0]=e0==egHim;break;                            // cuffed
            case custodyTaskStatus:ret[0]=7;break;
            case Escort::ragdoll:ret[0]=(e0==egMe && egFalling) || (e0==egHim && egDown);break;
            case Escort::attachedAny:ret[0]=e0==egHim && egAttached;break;
            case Escort::carryState:ret[0]=e0==egHim && egAttached && egCarryBits;break;
            case Escort::carrier:case 0xB0D3D66927F932D5ull: // carried by / carrying, if the game reports our hold that way
                if(egAttached && egCarryBits){const Entity e=current==Escort::carrier?Entity(egMe):Entity(egHim);std::memcpy(ret,&e,sizeof e);}
                break;
            case Escort::follow:++egFollows;break;
            case 0xE9500D321E10C3EDull:if(e0==egHim)++egClears;break;
            case 0x54F86920946442C7ull:
                expect(e0==egHim && ent(2)==egMe && int(args.at(4))==-1);
                std::memcpy(&egOffset,&args.at(5),sizeof egOffset);std::memcpy(&egRotation,&args.at(7),sizeof egRotation);
                ++egAttaches;egAttached=egSticks;break;
            case 0x6B68FAC1EAB5C3ADull:ret[0]=e0==egHim && ent(2)==egMe && egAttached;break;
            case 0x4071352C9B321629ull:expect(e0==egHim);egHimPos=world(egOffset);egAttached=false;++egDetaches;break;
            case CustodyClips::atPoint:expect(e0==egHim && !egAttached);std::memcpy(&egHimPos,&args.at(2),sizeof egHimPos);++egPlaces;break;
            case 0x5CE1AA79C886F927ull:{ // map, objects and vehicles
                expect(args.at(4)==19);Vector3 to{};std::memcpy(&to,&args.at(2),sizeof to);
                egBehindRay=(to.y-egMePos.y)*std::cos(egYaw)-(to.x-egMePos.x)*std::sin(egYaw)<0.f;ret[0]=5;break;}
            case 0xAEF704E212175383ull:*reinterpret_cast<uint64_t*>(args.at(1))=egBehindRay?egWallBehind:egWall;ret[0]=2;break;
            case CustodyClips::valid:ret[0]=1;break;
            case CustodyClips::ready:ret[0]=egClips;break;
            case CustodyClips::load:++egLoads;break;
            case CustodyClips::drop:++egDrops;break;
            case CustodyClips::playing:ret[0]=(e0==egMe?egArm:egLegs)==unsigned(args.at(2));break;
            case CustodyClips::stop:(e0==egMe?egArm:egLegs)=0;break;
            case Escort::clipPhase:giveF(e0==egMe?egArmPhase:egLegPhase);break;
            case CustodyClips::play:{
                const auto& p=*reinterpret_cast<const CustodyClips::Params*>(args.at(2));
                float from=0.f;std::memcpy(&from,&p.field10,sizeof from);
                if(e0==egMe){
                    // One held frame, right arm only, as a secondary clip: the player keeps their legs.
                    expect(p.dict==CustodyClips::pair && p.clip==CustodyClips::officerClip && p.flags==49 && p.secondary==1 && p.field1c==0x72bc0f25u);
                    egArm=p.dict;egArmPhase=from;egArmSpeed=p.field14;++egPoses;
                }else{
                    expect(e0==egHim && p.flags==1 && !p.secondary && !p.field1c && p.duration==-1);
                    egLegs=p.dict;egLegPhase=from;egLegSpeed=p.field14;++egSteps;
                }
                break;}
            default:break;
        }
        return ret;
    };
    auto egStart=[&](Escort& e,ULONGLONG at){
        egMePos={10,20,0,0};egHimPos={10,21.2f,0,0};egYaw=0.f;egSpeed=0.f;
        expect(e.begin(egMe,egHim,true) && egFollows>0 && !egAttached);
        expect(e.tick(at) && Escort::gripped(egHim) && egAttached);
    };
    {
        Escort eg;
        egClips=false;
        egMePos={10,20,0,0};egHimPos={10,21.2f,0,0};
        expect(eg.begin(egMe,egHim,true) && eg.tick(900) && !egAttached && egLoads==4); // streaming: they follow meanwhile
        egClips=true;
        expect(eg.tick(1000) && egAttached && egLoads==4);
        // Starts where they stood and ends at the measured offset, facing the officer's way.
        expect(std::abs(egOffset.x)<.01f && std::abs(egOffset.y-1.2f)<.01f);
        expect(eg.tick(1175) && egOffset.x>.2f && egOffset.x<.4f);
        expect(eg.tick(1400) && std::abs(egOffset.x-.61f)<.001f && std::abs(egOffset.y-.5f)<.001f && egRotation.z==0.f);
        const int settled=egAttaches;
        expect(eg.tick(1500) && egAttaches==settled); // no more writes once in place
        expect(egPoses==1 && egArmSpeed==0.f && std::abs(egArmPhase-.4641f)<.0001f && egLegs==Escort::cuffedIdle);
        // The steps follow the officer's speed, and a change of speed alone keeps the stride.
        egSpeed=1.5f;expect(eg.tick(2000) && egLegs==Escort::cuffedWalk && std::abs(egLegSpeed-1.5f/1.81f)<.01f);
        egLegPhase=.4f;egSpeed=2.2f;expect(eg.tick(2400) && egLegs==Escort::cuffedWalk && egLegSpeed>1.1f && egLegPhase==.4f);
        const int steps=egSteps;expect(eg.tick(2800) && egSteps==steps);
        egSpeed=4.f;expect(eg.tick(3200) && egLegs==Escort::cuffedRun);
        egSpeed=0.f;expect(eg.tick(3600) && egLegs==Escort::cuffedIdle);
        // Our own attachment is not somebody else's hold, however the game reports it.
        egCarryBits=true;
        expect(!Escort::busy(egHim) && !Escort::occupiedElsewhere(egHim) && !Escort::heldBy(egMe).valid() && eg.tick(3700));
        CustodyCarry egCarry;expect(egCarry.update(egMe,egHim,3700)==CustodyCarry::Result::Idle && !egCarry.owns(egHim));
        egCarryBits=false;
        // A weapon takes the arm back; putting it away restores the hold.
        egArmed=true;expect(eg.tick(3800) && !egArm && egAttached);
        egArmed=false;expect(eg.tick(4600) && egArm==CustodyClips::pair);
        eg.stop();
        expect(!egAttached && egDetaches==1 && !egArm && !egLegs && egClears==2 && egDrops==4 && !eg.person.valid() && !Escort::grip.person.valid());
        eg.stop();expect(egDetaches==1 && egDrops==4);
    }
    {
        // A wall or door frame beside the officer: behind them, then held again once there is room.
        Escort eg;egStart(eg,10000);
        const int follows=egFollows,places=egPlaces;
        egWall=true;expect(eg.tick(10500) && !egAttached && egPlaces==places+1 && egFollows==follows+1 && !egArm && eg.person==egHim);
        expect(egHimPos.y<egMePos.y);
        egWall=false;expect(eg.tick(11000) && !egAttached);
        expect(eg.tick(12100) && egAttached);
        // Walled in on both sides: where the officer stands, never into the wall behind them.
        egWall=egWallBehind=true;expect(eg.tick(12150) && !egAttached && distance(egHimPos,egMePos)<.01f);
        egWall=egWallBehind=false;egHimPos={10.7f,19.2f,0,0};expect(eg.tick(13700) && egAttached);
        // The arm clip is interrupted: tried five times in a row, but a hold that lasted starts a new count.
        for(int i=0;i<8;++i){egArm=0;expect(eg.tick(14500+i*800));}
        expect(egArm==0 && eg.grip.poseTries==Escort::poseTriesMax);eg.stop();
        egStart(eg,22000);
        for(int i=0;i<8;++i){egArm=0;expect(eg.tick(23000+i*8000) && egArm);expect(eg.tick(27000+i*8000));}
        eg.stop();egStart(eg,100000);
        // The officer falls, or gets into a car: let go at once.
        egFalling=true;expect(eg.tick(100200) && !egAttached);egFalling=false;
        egHimPos={10,18.4f,0,0};expect(eg.tick(101800) && egAttached); // 1.6 m straight behind
        egInCar=true;expect(eg.tick(101900) && !egAttached && egPlaces==places+2);egInCar=false;
        egHimPos={10.7f,19.2f,0,0};expect(eg.tick(103500) && egAttached);
        // The prisoner goes down: the escort ends and stop() still detaches them.
        egDown=true;expect(!eg.tick(103600));eg.stop();expect(!egAttached && !Escort::grip.person.valid());egDown=false;
    }
    {
        // An attachment the game refuses is tried three times, then they simply follow.
        Escort eg;egSticks=false;
        egMePos={10,20,0,0};egHimPos={10.7f,19.2f,0,0};
        expect(eg.begin(egMe,egHim,true));
        for(ULONGLONG at=20000;at<30000;at+=100)expect(eg.tick(at));
        expect(eg.gripTries==Escort::gripTriesMax && !Escort::grip.person.valid());
        egSticks=true;const int attaches=egAttaches;expect(eg.tick(31000) && egAttaches==attaches);
        eg.stop();
    }
    {
        // The transport guard's escort never holds, and ending it leaves the player's prisoner alone.
        Escort eg;egStart(eg,40000);
        Escort guard;guard.leader=egGuard;guard.person=egGuard;guard.stop();
        expect(egAttached && Escort::gripped(egHim));
        eg.forget();expect(!egAttached && !eg.person.valid());
        // The custody record is wiped without a release: the player's escort still lets go.
        egStart(playerEscort,50000);const Ped was=suspect;suspect=egHim;reset();suspect=was;
        expect(!egAttached && !playerEscort.person.valid());
    }
    vh::runtime.call=egOriginal;
    vh::runtime.exists=egExists;
    puts("Escort hold: takes the arm, matches the walk, gives way to walls, falls and cars, and always lets go.");
}
