// Test 28. The two local frames are independent. Assuming that walking into
// place also turns the officer hid both rear failures in the previous mock.
{
    static const auto normalCall=vh::runtime.call;
    static Vector3 officerFrame{},subjectFrame{};
    static int pointTurns=0,entityTurns=0;
    static bool officerGettingUp=false,onlySubjectTurning=false;
    static bool officerProne=false,officerStopped=false,fatalInjury=false;
    static bool sampleArms=false;
    vh::runtime.call=[]()->uint64_t*{
        if(sampleArms && current==0x61D7758C9D8ADFC7ull){
            const bool primary=args[0]==player.a;
            expect(args.size()==4 && args[2]==CustodyClips::pair && args[3]==(primary?custodyClips.first:custodyClips.second));
            const float phase=primary?.50f:.48f;std::memcpy(ret,&phase,sizeof(phase));return ret;
        }
        if(sampleArms && current==0x3893EDB145357016ull){
            ret[0]=args[2]==style("SKEL_L_Hand")?6:7;return ret;
        }
        if(sampleArms && current==0xCB97E35A7D305AF1ull){
            const Vector3 p{args[2]==6?-.1f:.1f,args[0]==player.a?.8f:.9f,.15f,0};
            std::memcpy(ret,&p,sizeof(p));return ret;
        }
        if(current==Escort::gettingUp && officerGettingUp && args[0]==player.a){ret[0]=1;return ret;}
        if(current==Escort::lying && officerProne && args[0]==player.a){ret[0]=1;return ret;}
        if(current==CustodyClips::playing && officerStopped && args[0]==player.a){ret[0]=0;return ret;}
        if(current==0xA912A57F27C6BAF8ull && fatalInjury && args[0]==civilian.a){ret[0]=1;return ret;}
        if(current==0x79CD772A880E4147ull && onlySubjectTurning && args[2]==188){
            ret[0]=args[0]==civilian.a?1:7;
            return ret;
        }
        if(current==0xD3651963B68394E5ull){
            const auto& frame=args[0]==player.a?officerFrame:subjectFrame;
            memcpy(ret,&frame,sizeof(frame));
            return ret;
        }
        if(current==0xF53C7A8EE2256CF5ull){
            expect(args.size()==5 && args[0]==player.a && !args[4]);
            expect(!std::memcmp(&followerPosition,args.data()+2,sizeof(Vector3)));
            ++pointTurns;
        }
        if(current==0xEEACAC53A52DC2BFull){
            expect(args.size()==8 && args[4]==650);
            for(int i=5;i<8;++i)expect(args[i]==0xbf800000u);
            ++entityTurns;
        }
        return normalCall();
    };
    const auto oldPosition=followerPosition;
    const int oldTaskStatus=simulatedTaskStatus;
    const auto beginEntry=[&](float separation){
        officerPosition={};followerPosition={0,separation,0,0};
        deadline=64000;cuffAfter=53000;
        expect(custodyClips.queue(player,civilian,CustodyClips::pair,50000));
    };
    // 14:33:54 and 14:34:37 UTC. Preserve the measured frames through
    // the turn. In a separate positive control simulate an actual rotation.
    subjectFacesOfficer=false;
    // Test 29C, 15:48:51. Task 79 had ended but the officer was still
    // 2.01 m away. The same gate must reject a longer reach, an active
    // walk, and a stationary officer still outside the expected heading.
    for(int trial=0;trial<3;++trial){
        const auto starts=clipStarts,steps=pairSteps;
        const float gap=trial==1?2.04f:2.01f;
        beginEntry(gap);
        officerFrame={-.06f,gap,0,0};subjectFrame={.10f,-gap,0,0};
        expect(custodyClips.advanceArrest(player,civilian,50100) && pairSteps==steps+1);
        expect(custodyClips.advanceArrest(player,civilian,50700) && clipStarts==starts);
        busyTask=79;simulatedTaskStatus=1;
        expect(custodyClips.advanceArrest(player,civilian,52400) && clipStarts==starts);
        busyTask=-1;
        if(trial==2)subjectFrame.x=.21f;
        const auto playing=custodyClips.advanceArrest(player,civilian,52500);
        if(!trial){
            expect(playing && clipStarts==starts+2 && custodyClips.finish==52500+5467);
            expect(custodyClips.advanceArrest(player,civilian,53100) && custodyClips.seen);
            expect(!custodyClips.advanceArrest(player,civilian,custodyClips.finish));
        }else if(trial==1){
            expect(!playing && fleetSamples.back()=="Custody / pair unavailable / spacing not reached");
        }else{
            expect(playing && custodyClips.turned);
            expect(!custodyClips.advanceArrest(player,civilian,53300));
        }
        expect(clipStarts==starts+(trial?0:2) && pairSteps==steps+1 && !custodyClips.dict);
    }
    puts("Replayed Test 29C rear step, retained the heading and distance guards.");
    // Test 30, 16:49:51 UTC. Both entity turns ran and ended, but neither
    // actor was aligned. Only a stationary rear approach can take the step.
    enum class RearTrial { Settled, Blocked, Front, TooFar, Moving, UnknownTurn, TooLate };
    for(auto trial:{RearTrial::Settled,RearTrial::Blocked,RearTrial::Front,RearTrial::TooFar,
                    RearTrial::Moving,RearTrial::UnknownTurn,RearTrial::TooLate}){
        const auto starts=clipStarts,steps=pairSteps,turns=pointTurns;
        beginEntry(2.27f);
        officerFrame={-.31f,2.25f,0,0};
        subjectFrame={-1.70f,-1.51f,0,0};
        if(trial==RearTrial::Front)subjectFrame.y=1.51f;
        if(trial==RearTrial::TooFar)subjectFrame={-2.22f,-.47f,0,0};
        if(trial==RearTrial::TooLate)deadline=50900+3400+5467+500;
        expect(custodyClips.advanceArrest(player,civilian,50100) && custodyClips.turned);
        busyTask=188;simulatedTaskStatus=1;
        expect(custodyClips.advanceArrest(player,civilian,50200));
        expect(custodyClips.advanceArrest(player,civilian,50800) && pairSteps==steps);
        simulatedTaskStatus=trial==RearTrial::UnknownTurn?2:7;
        officerStepSpeed=trial==RearTrial::Moving?.5f:0.f;
        const bool running=custodyClips.advanceArrest(player,civilian,50900);
        busyTask=-1;officerStepSpeed=0.f;
        if(trial!=RearTrial::Settled && trial!=RearTrial::Blocked){
            expect(!running && !custodyClips.dict && pairSteps==steps && clipStarts==starts);
            continue;
        }
        expect(running && pairSteps==steps+1 && clipStarts==starts && deadline==64000);
        if(trial==RearTrial::Blocked){
            expect(!custodyClips.advanceArrest(player,civilian,53200));
            expect(pairSteps==steps+1 && clipStarts==starts && !custodyClips.dict);
            continue;
        }
        officerPosition.y=.42f;
        subjectFrame={0,-1.85f,0,0};officerFrame={-.31f,1.82f,0,0};
        expect(custodyClips.advanceArrest(player,civilian,52600) && pointTurns==turns+1 && clipStarts==starts);
        officerFrame={0,1.85f,0,0};
        expect(custodyClips.advanceArrest(player,civilian,53450) && clipStarts==starts+2);
        expect(custodyClips.finish==53450+5467 && deadline==64000 && pairSteps==steps+1);
        custodyClips.release();
    }
    puts("Replayed Test 30 off-axis rear approach with one walk and mandatory final alignment.");
    // Test 31, 17:23:18-19 UTC. Only the final frames were recorded.
    // Hold that geometry through the turn to model a stationary subject.
    enum class CloseRear { Settled, Blocked, WrongSide, Lateral, Moving, Late, UnknownTurn, ChangedSide };
    for(auto trial:{CloseRear::Settled,CloseRear::Blocked,CloseRear::WrongSide,CloseRear::Lateral,
                    CloseRear::Moving,CloseRear::Late,CloseRear::UnknownTurn,CloseRear::ChangedSide}){
        const auto starts=clipStarts,steps=pairSteps,turns=pointTurns;
        beginEntry(.94f);
        officerFrame={.01f,.94f,0,0};subjectFrame={-.90f,-.27f,0,0};
        if(trial==CloseRear::WrongSide)subjectFrame.y=.27f;
        if(trial==CloseRear::Lateral)subjectFrame={-.94f,0,0,0};
        if(trial==CloseRear::Late)deadline=50800+3400+5467+500;
        expect(custodyClips.advanceArrest(player,civilian,50100) && custodyClips.turned);
        onlySubjectTurning=true;
        expect(custodyClips.advanceArrest(player,civilian,50200) && pairSteps==steps);
        onlySubjectTurning=false;
        if(trial==CloseRear::UnknownTurn){busyTask=188;simulatedTaskStatus=2;}
        if(trial==CloseRear::Moving)officerStepSpeed=.5f;
        const bool running=custodyClips.advanceArrest(player,civilian,50800);
        busyTask=-1;officerStepSpeed=0;
        if(trial!=CloseRear::Settled && trial!=CloseRear::Blocked && trial!=CloseRear::ChangedSide){
            expect(!running && !custodyClips.dict && pairSteps==steps && clipStarts==starts);
            continue;
        }
        expect(running && pairSteps==steps+1 && clipStarts==starts && deadline==64000);
        if(trial==CloseRear::Blocked){
            expect(!custodyClips.advanceArrest(player,civilian,53100));
            expect(!custodyClips.dict && pairSteps==steps+1 && clipStarts==starts);
            continue;
        }
        officerPosition.y=.94f-1.85f;
        subjectFrame={0,-1.85f,0,0};officerFrame={.58f,-1.76f,0,0};
        busyTask=79;simulatedTaskStatus=1;
        expect(custodyClips.advanceArrest(player,civilian,52500) && pointTurns==turns);
        busyTask=-1;
        if(trial==CloseRear::ChangedSide){
            subjectFrame.y=1.85f;officerFrame={0,1.85f,0,0};
            expect(!custodyClips.advanceArrest(player,civilian,53100));
            expect(clipStarts==starts && pairSteps==steps+1 && !custodyClips.dict);
            continue;
        }
        expect(custodyClips.advanceArrest(player,civilian,52600) && pointTurns==turns+1 && clipStarts==starts);
        officerFrame={0,1.85f,0,0};
        expect(custodyClips.advanceArrest(player,civilian,53450) && clipStarts==starts+2);
        expect(custodyClips.finish==53450+5467 && deadline==64000 && pairSteps==steps+1);
        custodyClips.release();
    }
    puts("Replayed Test 31 close rear offset, one officer step and both final frames.");
    for(bool firstRear:{true,false})for(bool rotated:{false,true}){
        const auto starts=clipStarts,steps=pairSteps,priorTurns=pointTurns;
        const float startGap=firstRear?1.36f:.55f;
        beginEntry(startGap);
        officerFrame={0,startGap,0,0};subjectFrame={0,-startGap,0,0};
        expect(custodyClips.advanceArrest(player,civilian,50100) && pairSteps==steps+1);
        officerPosition.y=startGap-1.85f;
        officerFrame=firstRear?Vector3{.58f,-1.76f,0,0}:Vector3{.46f,-1.80f,0,0};
        subjectFrame={firstRear?0.f:-.03f,-1.85f,0,0};
        busyTask=79;simulatedTaskStatus=1;
        expect(custodyClips.advanceArrest(player,civilian,51500) && pointTurns==priorTurns);
        busyTask=-1;
        expect(custodyClips.advanceArrest(player,civilian,51600) && pointTurns==priorTurns+1);
        busyTask=187;simulatedTaskStatus=0;
        expect(custodyClips.advanceArrest(player,civilian,51700) && clipStarts==starts);
        if(rotated)officerFrame={0,1.85f,0,0};
        expect(custodyClips.advanceArrest(player,civilian,52500) && clipStarts==starts);
        busyTask=-1;
        expect(custodyClips.advanceArrest(player,civilian,52600)==rotated);
        if(!rotated)expect(fleetSamples.back()=="Custody / pair unavailable / officer out of alignment");
        expect(pointTurns==priorTurns+1 && pairSteps==steps+1 && clipStarts==starts+(rotated?2:0));
        custodyClips.release();
    }
    // A task that never clears may not extend the arrest budget, retry
    // the movement, or start the pair despite reaching the requested point.
    {
        const auto starts=clipStarts,priorTurns=pointTurns;
        beginEntry(1.85f);
        officerFrame={.58f,-1.76f,0,0};subjectFrame={0,-1.85f,0,0};
        expect(custodyClips.advanceArrest(player,civilian,50100) && pointTurns==priorTurns+1);
        busyTask=187;simulatedTaskStatus=1;
        expect(custodyClips.advanceArrest(player,civilian,51000) && custodyClips.waitingForMotion);
        expect(custodyClips.advanceArrest(player,civilian,52200));
        expect(custodyClips.waitUntil==deadline-5467-500);
        expect(!custodyClips.advanceArrest(player,civilian,deadline-5467-500));
        expect(fleetSamples.back()=="Custody / pair unavailable / motion still active at last check");
        expect(pointTurns==priorTurns+1 && clipStarts==starts && deadline==64000 && cuffAfter==53000);
        busyTask=-1;
    }
    // 14:32:27 and 14:35:10. Turning alone is insufficient if both actors
    // remain off axis. Also verify the subject-only diagnostic.
    subjectFacesOfficer=true;
    // Test 29 15:29:25-31 UTC. Reproduce the 0.97 m start and 180-degree
    // turn beyond the 3.4 s window. Simulate a stationary target through
    // the final turn, rather than moving it via the premature cuff write.
    {
        const auto starts=clipStarts,steps=pairSteps,priorTurns=pointTurns;
        beginEntry(.97f);
        officerFrame=subjectFrame={0,.97f,0,0};
        expect(custodyClips.advanceArrest(player,civilian,50100));
        busyTask=79;simulatedTaskStatus=1;
        expect(custodyClips.advanceArrest(player,civilian,50400));
        busyTask=-1;officerPosition.y=-.8f;
        officerFrame={0,-1.77f,0,0};subjectFrame={0,1.77f,0,0};
        expect(custodyClips.advanceArrest(player,civilian,52000) && custodyClips.faced);
        busyTask=187;
        expect(custodyClips.advanceArrest(player,civilian,52100));
        expect(custodyClips.advanceArrest(player,civilian,52900));
        expect(cuffAfter==53500 && custodyClips.waitUntil==deadline-3933-500);
        officerFrame={-.07f,-1.77f,0,0};
        expect(custodyClips.advanceArrest(player,civilian,53500) && clipStarts==starts);
        officerFrame={-.24f,1.75f,0,0};
        expect(custodyClips.advanceArrest(player,civilian,55200) && clipStarts==starts);
        busyTask=-1;officerFrame={-.02f,1.77f,0,0};officerStepSpeed=.45f;
        expect(custodyClips.advanceArrest(player,civilian,55400) && clipStarts==starts);
        officerStepSpeed=0;
        expect(custodyClips.advanceArrest(player,civilian,55500) && clipStarts==starts+2);
        expect(pairSteps==steps+1 && pointTurns==priorTurns+1 && deadline==64000);
        expect(custodyClips.advanceArrest(player,civilian,56100) && custodyClips.seen);
        expect(!custodyClips.advanceArrest(player,civilian,59433));
        expect(fleetSamples[fleetSamples.size()-2].find("paired clips finished")!=std::string::npos);
    }
    // Test 29 B had a combined collapse signal mid-pair. Distinguish two
    // possible causes without suppressing either of the existing guards.
    for(bool signalFromOfficer:{false,true}){
        beginEntry(1.77f);officerFrame=subjectFrame={0,1.77f,0,0};
        expect(custodyClips.advanceArrest(player,civilian,50100));
        expect(custodyClips.advanceArrest(player,civilian,50800) && custodyClips.seen);
        officerGettingUp=signalFromOfficer;collapsedOnFoot=!signalFromOfficer;
        const auto stopsBeforeGuard=clipStops;
        expect(!custodyClips.advanceArrest(player,civilian,53300));
        expect(clipStops==stopsBeforeGuard+2 && !custodyClips.dict);
        const auto& reason=fleetSamples[fleetSamples.size()-2];
        expect(reason.find(signalFromOfficer?"officer / getting up":"subject / ragdoll")!=std::string::npos);
        expect(reason.find("733 ms left / officer clip 1 subject clip 1")!=std::string::npos);
        officerGettingUp=collapsedOnFoot=false;
    }
    puts("Replayed Test 29 long turn and split officer/subject guard diagnostics without extending the arrest deadline.");
    // Test 35, 18:44:17 and 18:45:56 UTC. Both rear roles still played
    // as the subject reached the ground. The front entry has a shorter hold.
    for(bool front:{false,true}){
        subjectFacesOfficer=front;
        const float gap=front?1.77f:1.85f;
        beginEntry(gap);officerFrame={0,gap,0,0};subjectFrame={0,front?gap:-gap,0,0};
        expect(custodyClips.advanceArrest(player,civilian,50100));
        expect(custodyClips.advanceArrest(player,civilian,50800) && custodyClips.seen);
        const auto end=custodyClips.finish;
        const auto stops=clipStops;
        sampleArms=true;
        if(front)jasonLocker.owner=player;
        else uniformPed=player;
        expect(custodyClips.advanceArrest(player,civilian,end-(front?1966:2733)));
        expect(fleetSamples.back().find("officer 0.500 subject 0.480 / wrist separation 0.20 m / paired reach 0.10 m")!=std::string::npos);
        expect(fleetSamples.back().find(front?"rig Jason":"rig locker officer")!=std::string::npos);
        expect(fleetSamples.back().find("wrist delta right forward up 0.00 0.10 0.00 / valid 1")!=std::string::npos);
        jasonLocker.owner={};uniformPed={};
        sampleArms=false;
        proneFixture=true;
        expect(custodyClips.advanceArrest(player,civilian,end-(front?733:1670)));
        expect(custodyClips.advanceArrest(player,civilian,end-(front?700:1655)));
        expect(custodyClips.advanceArrest(player,civilian,end-1));
        expect(clipStops==stops && Escort::downed(civilian));
        // The final poll can land one frame after the clip deadline, with
        // the same posture still reported for the last animation frame.
        expect(!custodyClips.advanceArrest(player,civilian,end+24) && clipStops==stops+2);
        proneFixture=false;
        expect(fleetSamples[fleetSamples.size()-2].find("paired clips finished")!=std::string::npos);
    }
    subjectFacesOfficer=false;
    enum class DownTrial { Before, Early, Officer, MissingOfficer, MissingSubject, Ragdoll, Rising, Fatal, Task7, Knockout };
    for(auto trial:{DownTrial::Before,DownTrial::Early,DownTrial::Officer,DownTrial::MissingOfficer,
                    DownTrial::MissingSubject,DownTrial::Ragdoll,DownTrial::Rising,DownTrial::Fatal,
                    DownTrial::Task7,DownTrial::Knockout}){
        beginEntry(1.85f);officerFrame={0,1.85f,0,0};subjectFrame={0,-1.85f,0,0};
        if(trial!=DownTrial::Before){
            expect(custodyClips.advanceArrest(player,civilian,50100));
            expect(custodyClips.advanceArrest(player,civilian,50800) && custodyClips.seen);
        }
        proneFixture=true;officerProne=trial==DownTrial::Officer;
        officerStopped=trial==DownTrial::MissingOfficer;secondRole=trial!=DownTrial::MissingSubject;
        collapsedOnFoot=trial==DownTrial::Ragdoll;risingFixture=trial==DownTrial::Rising;
        fatalInjury=trial==DownTrial::Fatal;
        if(trial==DownTrial::Task7){busyTask=7;simulatedTaskStatus=1;}
        knockoutProne=knockoutFlag=trial==DownTrial::Knockout;
        const auto now=trial==DownTrial::Before?50100:trial==DownTrial::Early?51100:53912;
        expect(!custodyClips.advanceArrest(player,civilian,now) && !custodyClips.dict);
        proneFixture=officerProne=officerStopped=collapsedOnFoot=risingFixture=fatalInjury=false;
        knockoutProne=knockoutFlag=false;secondRole=true;busyTask=-1;
    }
    puts("Replayed Test 35 prone arrest poses with both roles active and retained interruption and injury guards.");
    for(int sample=0;sample<3;++sample){
        const auto starts=clipStarts,steps=pairSteps,priorTurns=entityTurns;
        beginEntry(sample==1?.52f:1.29f);
        officerFrame=sample==1?Vector3{-.30f,.42f,0,0}:Vector3{.35f,1.24f,0,0};
        subjectFrame=sample==1?Vector3{-.38f,.35f,0,0}:Vector3{.80f,1.f,0,0};
        expect(custodyClips.advanceArrest(player,civilian,50100) && entityTurns==priorTurns+2);
        busyTask=188;simulatedTaskStatus=1;
        expect(custodyClips.advanceArrest(player,civilian,50800));
        busyTask=-1;
        if(sample==2)officerFrame={0,1.29f,0,0};
        expect(!custodyClips.advanceArrest(player,civilian,50900) && !custodyClips.dict);
        expect(fleetSamples.back()==(sample==2?"Custody / pair unavailable / subject out of alignment":
            "Custody / pair unavailable / both out of alignment"));
        expect(clipStarts==starts && pairSteps==steps && entityTurns==priorTurns+2);
    }
    // Test 29C did not distinguish low hands from unreadable bones.
    // Simulate both along with a late native task and a successful blend.
    officerPosition={};followerPosition={0,1.f,0,0};
    for(int trial=0;trial<5;++trial){
        const auto starts=clipStarts,requests=orders,stops=clipStops;
        Surrender order;
        CustodyClips pose;
        checkingHands=true;raised=false;
        order.start(civilian,player,60000,true,pose);
        order.update(civilian,player,60100,pose);
        order.update(civilian,player,60600,pose);
        order.update(civilian,player,62767,pose);
        order.update(civilian,player,63300,pose);
        expect(pose.seen && pose.second==CustodyClips::idle && !order.confirmed && orders==requests);
        if(trial==1)checkingHands=false;
        if(trial==2)raised=true;
        if(trial==3)busyTask=97;
        if(trial==4)busyTask=106;
        order.update(civilian,player,64700,pose);
        expect(orders==requests+int(trial==0) && clipStarts==starts+2);
        expect(order.confirmed==(trial==2));
        if(trial==0 || trial==3)expect(!pose.dict && clipStops==stops+1);
        else expect(pose.second==CustodyClips::idle && clipStops==stops);
        if(trial==1){
            expect(fleetSamples.back()=="Custody / arrest loop playing / hand bones unavailable");
            checkingHands=true;
            order.update(civilian,player,66100,pose);
            expect(pose.seen && orders==requests);
        }
        pose.release();
        busyTask=-1;raised=false;checkingHands=false;
    }
    puts("Replayed Test 29C surrender with low, raised, unknown and externally controlled hand states.");
    expect(clipLoads==clipDrops);
    simulatedTaskStatus=oldTaskStatus;followerPosition=oldPosition;
    vh::runtime.call=normalCall;
    puts("Replayed Test 28 facing failures and simulated a successful officer turn after a completed walk.");
}
// Test 33 at 18:07:54, 18:08:52 and 18:12:22 UTC. Reproduce the real
// starting positions and a blocked correction. Derive each frame from its
// own measured heading instead of treating a turn request as successful.
{
    static const auto previous=vh::runtime.call;
    static float yaw[2]{};
    static bool blocked=false,officerBlocked=false,shortBay=false,corners=false;
    static int changes=0;
    static bool male=true;
    static int movementCalls=0;
    vh::runtime.call=[]()->uint64_t*{
        using Entry=CustodyClips;
        if(current==0x8B7745B99260A055ull && args[0]==civilian.a){ret[0]=male;return ret;}
        if(current==0xF863094301664992ull){
            constexpr unsigned controls[]{0x4D8FB4C1u,0xFDA83190u,0x8FFC75D6u,0xD9D0E1C0u};
            expect(args.size()==3 && args[0]==0 && unsigned(args[1])==controls[movementCalls%4] && args[2]==1);
            ++movementCalls;return ret;
        }
        if(current==Entry::groundZ){
            if(shopGeometry){ret[0]=0;return ret;}
            expect(args.size()==4);
            *reinterpret_cast<float*>(args[2])=-.9f;
            reinterpret_cast<float*>(args[3])[2]=1.f;
            ret[0]=1;return ret;
        }
        if(current==Entry::occupied){
            expect(args.size()==11 && (args[8]==player.a || args[8]==civilian.a));
            Vector3 probe{};memcpy(&probe,args.data(),sizeof(probe));
            ret[0]=blocked || (corners && (probe.y<-.2f || probe.y>1.47f)) ||
                (args[8]==player.a && (officerBlocked || (shortBay && probe.y<-.35f)));return ret;
        }
        if(current==Entry::bearing){
            float x=0,y=0;
            memcpy(&x,args.data(),4);memcpy(&y,args.data()+1,4);
            float h=std::atan2(-x,y);memcpy(ret,&h,4);return ret;
        }
        if(current==Entry::atPoint){
            expect(args.size()==8 && (args[0]==player.a || args[0]==civilian.a) && args[4]==1 && args[5]==1 && !args[6] && !args[7]);
            Vector3 next{};memcpy(&next,args.data()+2,sizeof(next));
            auto& pos=args[0]==player.a?officerPosition:followerPosition;
            expect(distance(next,pos)<=1.55f);
            pos=next;++changes;return ret;
        }
        if(current==Entry::setYaw){
            expect(args.size()==3);
            memcpy(&yaw[args[0]==player.a?0:1],args.data()+2,4);return ret;
        }
        if(current==0xD3651963B68394E5ull){
            const bool isOfficer=args[0]==player.a;
            const auto& org=isOfficer?officerPosition:followerPosition;
            const float h=yaw[isOfficer?0:1];
            Vector3 p{};memcpy(&p,args.data()+2,sizeof(p));
            const float x=p.x-org.x,y=p.y-org.y;
            const Vector3 frame{std::cos(h)*x+std::sin(h)*y,-std::sin(h)*x+std::cos(h)*y,0,0};
            memcpy(ret,&frame,sizeof(frame));return ret;
        }
        return previous();
    };
    const auto oldOfficer=officerPosition,oldSubject=followerPosition;
    const auto oldGeometry=shopGeometry;
    for(bool subjectMale:{true,false})for(int i=0;i<11;++i){
        corners=i==9;
        male=subjectMale;movementCalls=0;
        const auto starts=clipStarts;
        officerPosition={};followerPosition={0,i==0?1.15f:i==1?.97f:i==5?.53f:1.27f,0,0};
        yaw[0]=.8f;yaw[1]=i==1?3.06f:i==0?.07f:1.44f;
        subjectFacesOfficer=i==1;blocked=i==3;officerBlocked=i==6;shortBay=i==7;changes=0;
        shopGeometry=i==8;
        if(shopGeometry){
            officerPosition={100,100,.9f,0};followerPosition={100,101.37f,.9f,0};
        }
        deadline=65000;cuffAfter=55000;
        expect(custodyClips.queue(player,civilian,CustodyClips::pair,50000));
        if(i==4){
            followerPosition.y=2.18f;yaw[0]=3.1f;yaw[1]=0;
            custodyClips.fastEntry=custodyClips.correctAfterWalk=true;
            custodyClips.stepUntil=50050;
        }else custodyClips.alignOnRetry=true;
        custodyClips.guardMovement(player,50000);expect(!movementCalls);
        for(ULONGLONG now=50100;now<=51100 && !custodyClips.first;now+=40){
            if(!custodyClips.advanceArrest(player,civilian,now))break;
            if(i==10 && now==50100)yaw[0]=1.3f;
            custodyClips.guardMovement(player,now);
        }
        if(blocked){expect(!movementCalls && !changes && clipStarts==starts);custodyClips.release();continue;}
        expect(movementCalls>=8 && fleetSamples.back().find(male?" / male ":" / female ")!=std::string::npos);
        expect(changes && clipStarts==starts+2 && custodyClips.finish);
        if(i==6)expect(changes==1 && officerPosition.y==0 && followerPosition.y>1.8f);
        if(i==7)expect(changes==2 && officerPosition.y<0 && followerPosition.y>1.27f);
        if(i==9)expect(std::abs(officerPosition.x-.4625f)<.01f && std::abs(followerPosition.x+.4625f)<.01f);
        if(i==10)expect(custodyClips.placementCount==2);
        expect(custodyClips.finish<=50200+(i==1?3933u:5467u));
        expect(std::abs(distance(officerPosition,followerPosition)-(i==1?1.77f:1.85f))<.01f);
        expect(custodyClips.advanceArrest(player,civilian,52100) && custodyClips.seen);
        movementCalls=0;
        custodyClips.guardMovement(civilian,52100);expect(!movementCalls);
        custodyClips.guardMovement(player,52100);expect(movementCalls==4);
        if(i==0){
            // Test 35 rear arrests, including the earlier female ground pose at 18:48:58 UTC.
            proneFixture=true;
            expect(custodyClips.advanceArrest(player,civilian,custodyClips.finish-(male?1670:1780)));
            expect(custodyClips.groundPoseSeen);
            proneFixture=false;
        }
        custodyClips.guardMovement(player,custodyClips.finish);expect(movementCalls==4);
        expect(!custodyClips.advanceArrest(player,civilian,custodyClips.finish));
        custodyClips.guardMovement(player,52101);expect(movementCalls==4);
    }
    officerPosition=oldOfficer;followerPosition=oldSubject;vh::runtime.call=previous;
    shopGeometry=oldGeometry;
    puts("Male and female front, rear and side replay verified both roles, temporary movement guard, floor ray and blocked path.");
}
