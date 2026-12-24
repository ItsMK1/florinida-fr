// Standing arrest: gameplay@grapple@unarmed@arrest@combat/stand_arrest_v1.
// One authored layout for both roles from any standing angle. The base mock
// supplies headings, placement, ground and occupancy (custody.cpp).
{
    static const auto normalCall=vh::runtime.call;
    static bool sampleArms=false,officerGettingUp=false,officerProne=false,officerStopped=false;
    static bool fatalInjury=false,female=false;
    static int controlFrames=0,standHolds=0;
    vh::runtime.call=[]()->uint64_t*{
        if(current==0x126CE6A66E641EC1ull && args[0]==civilian.a && args.at(2)==1200)++standHolds;
        if(current==0x8B7745B99260A055ull && args[0]==civilian.a){ret[0]=!female;return ret;}
        if(current==0xF863094301664992ull){
            expect(args.size()==3 && !args[0] && args[2]==1);++controlFrames;return ret;
        }
        if(sampleArms && current==0x61D7758C9D8ADFC7ull){
            const bool primary=args[0]==player.a;
            expect(args.size()==4 && args[2]==CustodyClips::pair && args[3]==(primary?CustodyClips::officerClip:CustodyClips::subjectClip));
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
        return normalCall();
    };
    const auto oldSubject=followerPosition,oldOfficer=officerPosition;
    const int oldTaskStatus=simulatedTaskStatus;
    // Officer and subject frames from positions and headings, as the game reports them.
    auto frame=[](Vector3 from,float yaw,Vector3 to){
        const float x=to.x-from.x,y=to.y-from.y;
        return Vector3{std::cos(yaw)*x+std::sin(yaw)*y,-std::sin(yaw)*x+std::cos(yaw)*y,0,0};
    };
    auto authored=[&]{
        const auto local=frame(officerPosition,clipYaw[0],followerPosition);
        const auto side=frame(followerPosition,clipYaw[1],officerPosition);
        return std::abs(local.x-CustodyClips::pairX)<.005f && std::abs(local.y-CustodyClips::pairY)<.005f &&
               std::abs(side.x-CustodyClips::backX)<.005f && std::abs(side.y-CustodyClips::backY)<.005f;
    };
    auto beginEntry=[&](Vector3 subjectAt,float officerYaw,float subjectYaw){
        officerPosition={};followerPosition=subjectAt;clipYaw[0]=officerYaw;clipYaw[1]=subjectYaw;
        deadline=64000;cuffAfter=57000;
        expect(custodyClips.queue(player,civilian,CustodyClips::pair,50000));
    };
    // Placement on the first ready check, both roles on the next.
    auto startEntry=[&](Vector3 subjectAt,float officerYaw,float subjectYaw){
        beginEntry(subjectAt,officerYaw,subjectYaw);
        const auto starts=clipStarts;
        expect(custodyClips.advanceArrest(player,civilian,50100) && custodyClips.placementCount==1 && clipStarts==starts);
        expect(custodyClips.advanceArrest(player,civilian,50101) && clipStarts==starts+2);
        expect(custodyClips.finish==50101+6033 && custodyClips.inputThrough==custodyClips.finish);
    };
    auto has=[](const char* text,size_t back){
        return fleetSamples.size()>back && fleetSamples[fleetSamples.size()-1-back].find(text)!=std::string::npos;
    };

    // The OH_Mover transform (Arrest previews/Cache/paired-roles.glb, frame 0): the
    // subject 0.23 m ahead-left, turned +91.38 deg, and the exact reciprocal back.
    {
        const float c=CustodyClips::pairCos,s=CustodyClips::pairSin;
        expect(std::abs(c*c+s*s-1.f)<1e-5f && std::abs(std::atan2(s,c)*57.29578f-91.38f)<.02f);
        expect(std::abs(std::hypot(CustodyClips::pairX,CustodyClips::pairY)-.2318f)<.0005f);
        const float bx=CustodyClips::backX,by=CustodyClips::backY;
        expect(std::hypot(CustodyClips::pairX+bx*c-by*s,CustodyClips::pairY+bx*s+by*c)<1e-5f);
        expect(bx<-.15f && by<-.15f); // The officer starts behind the subject's left side.
        // The bodies, not the origins, are what touch: SKEL_ROOT at frame 0 puts
        // the two pelvises 0.41 m apart (glTF x, -z become game x, y).
        const float ax=.0501772f,ay=-.1494967f,vx=.0610432f,vy=-.0398349f;
        const float px=CustodyClips::pairX+vx*c-vy*s,py=CustodyClips::pairY+vx*s+vy*c;
        const float pelvis=std::hypot(px-ax,py-ay);
        expect(pelvis>.38f && pelvis<.44f && py>ay);
    }
    puts("Authored stand_arrest_v1 layout is reciprocal, 0.23 m between origins and 0.41 m between pelvises.");

    // Any standing angle, any facing, close and far, male and female.
    for(int k=0;k<8;++k)for(float gap:{.45f,.94f,1.85f,2.4f}){
        const float a=k*.785398f;
        female=k%2!=0;
        const auto turns=turnRequests;
        startEntry({-std::sin(a)*gap,std::cos(a)*gap,0,0},k*.7f-2.f,k*1.3f+gap);
        expect(authored() && turnRequests==turns);
        // The straight layouts keep the approach direction.
        const float d=std::hypot(followerPosition.x-officerPosition.x,followerPosition.y-officerPosition.y);
        expect(((followerPosition.x-officerPosition.x)*-std::sin(a)+(followerPosition.y-officerPosition.y)*std::cos(a))/d>.999f);
        expect(has(female?" / female / ":" / male / ",0) && has("authored standing pair requested / officer 70DE28AD subject 9BD7A810 / 6033 ms",0));
        custodyClips.release();
    }
    female=false;
    expect(clipLoads==clipDrops);
    puts("Front, rear, side and diagonal starts from 0.45 to 2.4 m reached the authored layout without walks or turns.");

    // Tests 12/13: every layout was rejected as obstructed at 0.51-0.94 m. Working
    // hypothesis: the partner filled the people probe. Here it does, so check that
    // the contact rule gets past it.
    for(float gap:{.51f,.54f,.68f,.94f}){
        followerPosition={0,gap,0,0};
        expect(vh::invoke<bool>(CustodyClips::occupied,Vector3{0,gap-.2f,.92f,0},.32f,FALSE,TRUE,TRUE,FALSE,FALSE,player,FALSE));
        startEntry({0,gap,0,0},0,0);
        expect(authored());
        custodyClips.release();
    }
    puts("Replayed Test 12/13 starts at 0.51-0.94 m without a false self-block.");

    // A bystander in every approach. No write, no clip, direct cuffs now.
    {
        bystanderStanding=true;bystanderAt={0,.25f,0,0};
        beginEntry({0,2.4f,0,0},0,0);
        const auto moved=placements,starts=clipStarts;
        expect(!custodyClips.advanceArrest(player,civilian,50100) && !custodyClips.dict && cuffAfter==50100);
        expect(placements==moved && clipStarts==starts && has("no clear pair marks / direct cuffs",0) && has("rejected layouts",1));
        // Test 16: the blocker is named. A person on the officer's path, no car.
        expect(has("obstruction vehicle 0 person",1) && !has(" person 0 ",1) && !has("officer path 0 ",1));
        // Control returns after the fallback: no movement guard is left behind.
        const int frames=controlFrames;
        custodyClips.guardMovement(player,50200);
        expect(controlFrames==frames);
        bystanderStanding=false;
    }
    // Same gap as Test 15. A vehicle between the two bodies blocks every path.
    {
        carParked=true;carAt={.1f,.38f,0,0};
        beginEntry({0,.76f,0,0},0,0);
        expect(!custodyClips.advanceArrest(player,civilian,50100));
        expect(has("rejected layouts",1) && has(" person 0 ",1) && !has("obstruction vehicle 0 ",1) && has("no clear pair marks / direct cuffs",0));
        // A car to either side may obstruct footsteps or only the clip sweep.
        // Both roles must move away, then actually start both clips.
        for(float x:{.62f,-.62f,1.05f,-1.05f}){
            carAt={x,.38f,0,0};
            startEntry({0,.76f,0,0},0,0);
            expect(authored() && officerPosition.x*x<0 && followerPosition.x*x<0);
            expect(std::abs(officerPosition.x-x)>=1.4f && std::abs(followerPosition.x-x)>=1.4f);
            custodyClips.release();
        }
        puts("Standing arrest starts both clips beside a car on either side; a fully blocked pair stays put.");
        carParked=false;
    }
    // Skips that used to share one line are now distinct.
    {
        beginEntry({0,.02f,0,0},0,0);
        expect(!custodyClips.advanceArrest(player,civilian,50100) && has("placement skipped / actors overlap",1) && !custodyClips.dict);
        beginEntry({0,1.f,.38f,0},0,0);
        expect(!custodyClips.advanceArrest(player,civilian,50100) && has("placement skipped / elevation 0.38 m",1) && !custodyClips.dict);
    }
    // QA: a third person between a 0.68 m pair sits in the partner zone where the
    // people probe is skipped. The listed position still rejects every layout.
    {
        bystanderAt={0,.34f,0,0};
        custodyRoster={0,0,1,0,0,unitDriver.a,unitDriver.b,0,0};
        beginEntry({0,.68f,0,0},0,0);
        const auto moved=placements,starts=clipStarts;
        expect(!custodyClips.advanceArrest(player,civilian,50100) && !custodyClips.dict && cuffAfter==50100);
        expect(placements==moved && clipStarts==starts && has("no clear pair marks / direct cuffs",0));
        expect(has("rejected layouts",1) && !has("bystander 0 ",1));
        // Test 15 gap. A person just beside the midpoint blocks the nine
        // original marks. Both actors can step away on the other side.
        bystanderAt={.54f,.30f,0,0};
        startEntry({0,.60f,0,0},0,0);
        expect(authored() && officerPosition.x<-.6f && followerPosition.x<-.6f);
        custodyClips.release();
        // The same person clear of every path no longer blocks.
        bystanderAt={3,3,0,0};
        startEntry({0,.68f,0,0},0,0);
        expect(authored());
        custodyClips.release();
        custodyRoster={};bystanderAt={};
    }
    // A parked car beside the subject leaves no room for the clip's own motion
    // in the officer-only layout. The shared layout clears it.
    {
        carParked=true;carAt={1.2f,1.6f,0,0};
        startEntry({0,1.5f,0,0},0,0);
        expect(authored() && has("layout 2 / officer 0.63 m subject 0.63 m",1));
        custodyClips.release();carParked=false;
    }
    puts("Bystanders and vehicles block real paths and clip space. A blocked arrest cuffs directly.");

    // Native task 12 is never displaced: wait for it, place, then start.
    {
        beginEntry({0,1.f,0,0},0,0);
        busyTask=12;simulatedTaskStatus=1;
        const auto moved=placements;
        expect(custodyClips.advanceArrest(player,civilian,50100) && placements==moved && !custodyClips.placementCount);
        busyTask=-1;
        expect(custodyClips.advanceArrest(player,civilian,50200) && custodyClips.placementCount==1);
        expect(custodyClips.advanceArrest(player,civilian,50201) && custodyClips.first);
        custodyClips.release();
        beginEntry({0,1.f,0,0},0,0);
        busyTask=12;
        expect(custodyClips.advanceArrest(player,civilian,50100) && !custodyClips.placementCount);
        expect(!custodyClips.advanceArrest(player,civilian,52200) && !custodyClips.dict && has("playback window expired",0));
        busyTask=-1;
    }
    // Missing placement API, height difference, residual turn, moving actor, no time left.
    {
        const auto available=vh::runtime.exists;
        vh::runtime.exists=[](uint64_t id)->BOOL{return id!=CustodyClips::atPoint;};
        beginEntry({0,1.f,0,0},0,0);
        expect(!custodyClips.advanceArrest(player,civilian,50100) && cuffAfter==50100 && has("placement API unavailable",1));
        vh::runtime.exists=available;
        beginEntry({0,1.f,.5f,0},0,0);
        const auto moved=placements;
        expect(!custodyClips.advanceArrest(player,civilian,50100) && placements==moved && has("height difference",0));
        // One correction after a residual turn, then direct cuffs.
        for(bool settles:{true,false}){
            beginEntry({.7f,.7f,0,0},1.f,-2.f);
            const auto starts=clipStarts;
            expect(custodyClips.advanceArrest(player,civilian,50100) && authored());
            clipYaw[1]+=.6f;
            expect(custodyClips.advanceArrest(player,civilian,50101) && custodyClips.placementCount==2);
            expect(has("authored layout not held",1));
            if(!settles)clipYaw[1]+=.6f;
            const bool running=custodyClips.advanceArrest(player,civilian,50102);
            expect(running==settles && clipStarts==starts+(settles?2:0));
            if(!settles)expect(cuffAfter==50102 && has("authored pair layout unavailable / direct cuffs",0));
            custodyClips.release();
        }
        // Test 15 v2: a ~4 cm offset after placement waits once, then starts
        // if it settles, or spends the single correction if it does not.
        for(bool recovers:{true,false}){
            beginEntry({0,1.f,0,0},0,0);
            const auto starts=clipStarts;
            expect(custodyClips.advanceArrest(player,civilian,50100) && custodyClips.placementCount==1 && authored());
            followerPosition.x+=.04f;
            expect(custodyClips.advanceArrest(player,civilian,50101) && custodyClips.placementCount==1 && clipStarts==starts);
            expect(has("near miss / settling once",0) && has("miss 0.0",1) && custodyClips.checkAt==50351);
            if(recovers)followerPosition.x-=.04f;
            expect(custodyClips.advanceArrest(player,civilian,50351));
            expect(recovers?clipStarts==starts+2 && custodyClips.placementCount==1:custodyClips.placementCount==2);
            custodyClips.release();
        }
        beginEntry({0,1.f,0,0},0,0);
        expect(custodyClips.advanceArrest(player,civilian,50100));
        officerStepSpeed=.8f;
        const auto starts=clipStarts;
        expect(custodyClips.advanceArrest(player,civilian,50101) && clipStarts==starts);
        officerStepSpeed=0;
        expect(custodyClips.advanceArrest(player,civilian,50161) && clipStarts==starts+2);
        custodyClips.release();
        beginEntry({0,1.f,0,0},0,0);
        expect(custodyClips.advanceArrest(player,civilian,50100));
        deadline=50101+6533;
        expect(!custodyClips.advanceArrest(player,civilian,50101) && has("insufficient time for both roles",0));
    }
    expect(clipLoads==clipDrops);
    puts("Task 12, missing placement, height, a residual turn, motion and time limits never start a partial pair.");

    // Movement guard and the pair-only collision exemption, frame by frame.
    {
        beginEntry({0,1.f,0,0},0,0);
        custodyClips.inputThrough=51200; // The fast entry guards input before placement.
        const auto frames=noCollisionFrames;
        controlFrames=0;
        custodyClips.guardMovement(player,50050);
        expect(controlFrames==12 && noCollisionFrames==frames);
        // Placement itself exempts the pair before the first position write.
        expect(custodyClips.advanceArrest(player,civilian,50100) && noCollisionFrames==frames+1);
        custodyClips.guardMovement(player,50100);
        expect(controlFrames==24 && noCollisionFrames==frames+2);
        custodyClips.guardMovement(civilian,50100);
        expect(controlFrames==24 && noCollisionFrames==frames+2);
        expect(custodyClips.advanceArrest(player,civilian,50101) && custodyClips.first);
        custodyClips.guardMovement(player,53000);
        expect(controlFrames==36 && noCollisionFrames==frames+3);
        custodyClips.guardMovement(player,custodyClips.finish);
        expect(controlFrames==36 && noCollisionFrames==frames+3);
        custodyClips.release();
        custodyClips.guardMovement(player,53001);
        expect(controlFrames==36 && noCollisionFrames==frames+3);
    }
    puts("Input guard covers placement and playback. Only the two actors skip collision, only while placed or playing.");

    // 0.8.0: the clips stream for 3 s. The 1.2 s entry guard lapsed, so the officer could walk off and the
    // subject's finite stand-still ended before the pair was placed. Both now last until it starts.
    {
        officerPosition={};followerPosition={0,1.f,0,0};clipYaw[0]=clipYaw[1]=0;
        deadline=66000;cuffAfter=56500;standHolds=0;
        const auto starts=clipStarts;
        expect(preparePairedEntry(player,civilian,50000) && custodyClips.inputThrough==51200 && standHolds==1);
        clipReady=false;
        for(ULONGLONG t=50100;t<=53100;t+=100){
            controlFrames=0;
            expect(custodyClips.advanceArrest(player,civilian,t));
            custodyClips.guardMovement(player,t);
            expect(controlFrames==12);
        }
        expect(standHolds==4 && clipStarts==starts && !custodyClips.placementCount); // renewed, not repeated per tick
        clipReady=true;
        expect(custodyClips.advanceArrest(player,civilian,53300) && custodyClips.placementCount==1);
        expect(custodyClips.advanceArrest(player,civilian,53301) && clipStarts==starts+2 &&
               custodyClips.inputThrough==custodyClips.finish && standHolds==4);
        custodyClips.release();
        controlFrames=0;
        custodyClips.guardMovement(player,53302);
        expect(!controlFrames);
        // Never streamed: controls return exactly when the window closes, with no hold issued after it.
        deadline=66000;cuffAfter=56500;
        expect(preparePairedEntry(player,civilian,50000));
        clipReady=false;
        expect(custodyClips.advanceArrest(player,civilian,56400) && custodyClips.inputThrough==56500);
        const int holds=standHolds;
        expect(!custodyClips.advanceArrest(player,civilian,56500) && !custodyClips.dict && has("playback window expired",0));
        custodyClips.guardMovement(player,56500);
        expect(!controlFrames && standHolds==holds);
        clipReady=true;
    }
    expect(clipLoads==clipDrops);
    puts("A slow stream keeps the officer's input guard and the subject's finite hold until the pair starts or its window closes.");

    // Full playback confirms both roles, samples the motion and hands over at the end.
    {
        startEntry({0,1.f,0,0},0,0);
        expect(custodyClips.advanceArrest(player,civilian,50601) && custodyClips.seen && has("both standing arrest roles observed",0));
        sampleArms=true;jasonLocker.owner=player;
        expect(custodyClips.advanceArrest(player,civilian,51000));
        expect(has("officer 0.500 subject 0.480 / subject wrist separation 0.20 m / officer to subject wrist reach 0.10 m / rig Jason",0) && has("valid 1",0));
        jasonLocker.owner={};sampleArms=false;
        const auto stops=clipStops;
        const auto end=custodyClips.finish;
        expect(custodyClips.advanceArrest(player,civilian,end-1));
        expect(!custodyClips.advanceArrest(player,civilian,end) && cuffAfter==end && clipStops==stops+2);
        expect(has("paired clips finished",1) && !custodyClips.dict);
        // An early cut is not a completion. The fallback timer stays.
        startEntry({0,1.f,0,0},0,0);
        expect(custodyClips.advanceArrest(player,civilian,50601) && custodyClips.seen);
        officerStopped=true;
        expect(!custodyClips.advanceArrest(player,civilian,53000) && cuffAfter==57000 && has("officer 0 subject 1",1));
        officerStopped=false;
        // Both roles ending together in the final blend is a completion.
        startEntry({0,1.f,0,0},0,0);
        expect(custodyClips.advanceArrest(player,civilian,50601));
        officerStopped=true;secondRole=false;
        const auto late=custodyClips.finish-200;
        expect(!custodyClips.advanceArrest(player,civilian,late) && cuffAfter==late && has("final blend window",1));
        officerStopped=false;secondRole=true;
    }
    expect(clipLoads==clipDrops);
    puts("Both roles confirmed, wrist motion sampled, full and final-blend completions handed over, early cuts rejected.");

    // Test 29 B: a collapse names the participant and the time left.
    for(bool signalFromOfficer:{false,true}){
        startEntry({0,1.f,0,0},0,0);
        expect(custodyClips.advanceArrest(player,civilian,50601) && custodyClips.seen);
        officerGettingUp=signalFromOfficer;collapsedOnFoot=!signalFromOfficer;
        const auto stopsBeforeGuard=clipStops;
        expect(!custodyClips.advanceArrest(player,civilian,custodyClips.finish-733));
        expect(clipStops==stopsBeforeGuard+2 && !custodyClips.dict);
        expect(has(signalFromOfficer?"officer / getting up":"subject / ragdoll",1));
        expect(has("733 ms left / officer clip 1 subject clip 1",1));
        officerGettingUp=collapsedOnFoot=false;
    }
    // The standing pair has no floor phase. Every down signal ends it.
    enum class DownTrial { Before, Early, Officer, MissingOfficer, MissingSubject, Ragdoll, Rising, Fatal, Task7, Knockout };
    for(auto trial:{DownTrial::Before,DownTrial::Early,DownTrial::Officer,DownTrial::MissingOfficer,
                    DownTrial::MissingSubject,DownTrial::Ragdoll,DownTrial::Rising,DownTrial::Fatal,
                    DownTrial::Task7,DownTrial::Knockout}){
        if(trial==DownTrial::Before)beginEntry({0,1.f,0,0},0,0);
        else{
            startEntry({0,1.f,0,0},0,0);
            expect(custodyClips.advanceArrest(player,civilian,50601) && custodyClips.seen);
        }
        proneFixture=true;officerProne=trial==DownTrial::Officer;
        officerStopped=trial==DownTrial::MissingOfficer;secondRole=trial!=DownTrial::MissingSubject;
        collapsedOnFoot=trial==DownTrial::Ragdoll;risingFixture=trial==DownTrial::Rising;
        fatalInjury=trial==DownTrial::Fatal;
        if(trial==DownTrial::Task7){busyTask=7;simulatedTaskStatus=1;}
        knockoutProne=knockoutFlag=trial==DownTrial::Knockout;
        const ULONGLONG now=trial==DownTrial::Before?50100:trial==DownTrial::Early?51100:53900;
        expect(!custodyClips.advanceArrest(player,civilian,now) && !custodyClips.dict);
        proneFixture=officerProne=officerStopped=collapsedOnFoot=risingFixture=fatalInjury=false;
        knockoutProne=knockoutFlag=false;secondRole=true;busyTask=-1;simulatedTaskStatus=oldTaskStatus;
    }
    expect(clipLoads==clipDrops);
    puts("Officer and subject collapse, injury, knockout and missing roles end the pair with a diagnostic.");

    // Test 14 14:57:56: an ambient subject holding a leash vanished on placement.
    {
        auto logged=[](const char* text){
            for(const auto& sample:fleetSamples)if(sample.find(text)!=std::string::npos)return true;
            return false;
        };
        const auto itemClearBaseline=secondaryClears,claims=subjectClaims,releases=subjectReleases;
        // Normal idle: no item, no settle delay, one claim released exactly once.
        startEntry({0,1.f,0,0},0,0);
        expect(secondaryClears==itemClearBaseline && subjectClaims==claims+1 && subjectClaimed);
        expect(has("subject present before 1 after 1 / retained 1 mission readback 1",1));
        custodyClips.release();
        expect(!subjectClaimed && subjectReleases==releases+1);
        custodyClips.release();
        expect(subjectReleases==releases+1);
        // A confirmed item interaction is stopped once, then placement after the recheck.
        itemActive=true;
        beginEntry({0,1.f,0,0},0,0);
        expect(custodyClips.advanceArrest(player,civilian,50100) && !custodyClips.placementCount && secondaryClears==itemClearBaseline+1);
        expect(has("requested item interaction stop before placement",0) && has("item 1 scenario 0 / mission 0",1));
        expect(subjectClaims==claims+1 && !subjectClaimed);
        expect(custodyClips.advanceArrest(player,civilian,50200) && custodyClips.placementCount==1 && subjectClaimed);
        expect(has("ambient state after settle / item 0 scenario 0",1) && has("retained 1",0));
        expect(custodyClips.advanceArrest(player,civilian,50201) && custodyClips.first && secondaryClears==itemClearBaseline+1);
        custodyClips.release();
        expect(!subjectClaimed && subjectReleases==releases+2);
        // Still active after the bounded settle: no claim, no write, direct cuffs.
        itemActive=itemSticky=true;
        beginEntry({0,1.f,0,0},0,0);
        const auto moved=placements;
        expect(custodyClips.advanceArrest(player,civilian,50100) && secondaryClears==itemClearBaseline+2);
        expect(custodyClips.advanceArrest(player,civilian,50200) && !custodyClips.placementCount);
        expect(!custodyClips.advanceArrest(player,civilian,50700) && !custodyClips.dict && cuffAfter==50700);
        expect(has("ambient interaction still active / direct cuffs",0) && has("after settle / item 1",1));
        expect(placements==moved && subjectClaims==claims+2 && !subjectClaimed && secondaryClears==itemClearBaseline+2);
        itemSticky=false;
        // Another owner's actor keeps its tasks and is never claimed or released by us.
        mission=true;
        beginEntry({0,1.f,0,0},0,0);
        expect(custodyClips.advanceArrest(player,civilian,50100) && custodyClips.placementCount==1);
        expect(has("item 1 scenario 0 / mission 1",1) && has("retained 0 mission readback 1",0));
        expect(secondaryClears==itemClearBaseline+2 && subjectClaims==claims+2);
        custodyClips.release();
        expect(subjectReleases==releases+2);
        mission=itemActive=false;
        // Lost after placement: monitor logs it, returns before any pair step,
        // and never restores the missing person or releases a deleted handle.
        for(bool alreadyPlaying:{false,true}){
            const auto startsBefore=clipStarts;
            beginEntry({0,.49f,0,0},0,0);
            expect(custodyClips.advanceArrest(player,civilian,50100) && custodyClips.placementCount==1);
            expect(clipStarts==startsBefore && subjectClaimed && has("layout 1",0));
            if(alreadyPlaying)expect(custodyClips.advanceArrest(player,civilian,50101) && clipStarts==startsBefore+2);
            stage=Custody::Arresting;suspect=civilian;officer=player;lowerHandsUntil=0;
            const auto writes=placements,starts=clipStarts;
            alive=false;
            monitor(player);
            expect(logged(alreadyPlaying?"subject lost during arrest / pair 1 placements 1 playing 1 retained 1":
                                         "subject lost during arrest / pair 1 placements 1 playing 0 retained 1"));
            expect(stage==Custody::None && !custodyClips.dict && placements==writes && clipStarts==starts);
            expect(subjectReleases==releases+2);
            alive=true;subjectClaimed=false; // The game deleted the claimed entity.
        }
        // An exit in progress must finish even when the scenario is already inactive.
        const auto priorExits=scenarioExits;
        leavingAmbientScenario=true;
        beginEntry({0,.49f,0,0},0,0);
        expect(custodyClips.advanceArrest(player,civilian,50100) && !custodyClips.placementCount);
        expect(custodyClips.advanceArrest(player,civilian,50200) && !custodyClips.placementCount);
        leavingAmbientScenario=false;
        expect(custodyClips.advanceArrest(player,civilian,50300) && custodyClips.placementCount==1);
        expect(scenarioExits==priorExits && secondaryClears==itemClearBaseline+2);
        custodyClips.release();
    }
    expect(clipLoads==clipDrops);
    puts("Test 14: idle subjects place at once, item interactions stop once or block, mission actors untouched, losses logged.");

    // Test 29C did not distinguish low hands from unreadable bones.
    // Simulate both along with a late native task and a successful blend.
    officerPosition={};followerPosition={0,1.f,0,0};clipYaw[0]=clipYaw[1]=0;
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

    // 0.8.0 R8: in the last 350 ms one role's clip can end a tick before the other's. R8 then stops the clip
    // still playing and ends the pair: movement returns early, a finished arrest logs as interrupted and a
    // breakout escapes early. By construction from advanceArrest(); not seen in a live trace.
    {
        auto fbLose=[](bool officerFirst){officerStopped=officerFirst;secondRole=officerFirst;};
        auto fbBothGone=[]{officerStopped=true;secondRole=false;};
        auto fbRestore=[]{officerStopped=false;secondRole=true;};
        // Placed, started and both roles seen; variant 0 is the normal arrest. Returns the authored end.
        auto fbStart=[&](unsigned variant){
            beginEntry({0,1.f,0,0},0,0);
            custodyClips.breakout=variant;resistance.variant=variant;resistance.escaped=false;
            expect(custodyClips.advanceArrest(player,civilian,50100) && custodyClips.advanceArrest(player,civilian,50101) && custodyClips.first);
            expect(custodyClips.advanceArrest(player,civilian,50601) && custodyClips.seen);
            return custodyClips.finish;
        };
        // Controls, the same before and after any fix.
        for(bool officerFirst:{true,false}){
            // Both confirmed 350 ms earlier, but 351 ms left: outside the final blend, an interruption.
            auto fbEnd=fbStart(0);
            auto fbStops=clipStops;
            expect(custodyClips.advanceArrest(player,civilian,fbEnd-701));
            fbLose(officerFirst);
            expect(!custodyClips.advanceArrest(player,civilian,fbEnd-351) && !custodyClips.dict && clipStops==fbStops+2);
            expect(cuffAfter==57000 && has("pair interrupted or incomplete",1));
            fbRestore();
            // Inside the final blend, but the last joint confirmation is seconds old: also an interruption.
            fbEnd=fbStart(0);fbStops=clipStops;
            fbLose(officerFirst);
            expect(!custodyClips.advanceArrest(player,civilian,fbEnd-200) && !custodyClips.dict && clipStops==fbStops+2);
            expect(cuffAfter==57000 && has("pair interrupted or incomplete",1));
            fbRestore();
        }
        // RED on R8: both confirmed 600 ms before the end, one gone at 250 ms. The other plays on, movement
        // stays held, no result yet. Done when it ends too, or at the original end; never later.
        for(bool officerFirst:{true,false})for(int ending=0;ending<3;++ending){
            const auto fbEnd=fbStart(0);
            const auto fbStops=clipStops;
            expect(custodyClips.advanceArrest(player,civilian,fbEnd-600));
            fbLose(officerFirst);
            expect(custodyClips.advanceArrest(player,civilian,fbEnd-250));
            expect(custodyClips.dict==CustodyClips::pair && clipStops==fbStops && cuffAfter==57000 && custodyClips.finish==fbEnd);
            const auto fbFrames=noCollisionFrames;
            controlFrames=0;
            custodyClips.guardMovement(player,fbEnd-249);
            expect(controlFrames==12 && noCollisionFrames==fbFrames+1);
            if(ending==0){
                expect(custodyClips.advanceArrest(player,civilian,fbEnd-1) && clipStops==fbStops && cuffAfter==57000);
                expect(!custodyClips.advanceArrest(player,civilian,fbEnd) && cuffAfter==fbEnd);
            }else if(ending==1){
                fbBothGone();
                expect(!custodyClips.advanceArrest(player,civilian,fbEnd-100) && cuffAfter==fbEnd-100);
            }else{
                // A collapse while waiting is still a loss, not a completion.
                collapsedOnFoot=true;
                expect(!custodyClips.advanceArrest(player,civilian,fbEnd-200) && cuffAfter==57000);
                collapsedOnFoot=false;
            }
            expect(!custodyClips.dict && !subjectClaimed);
            controlFrames=0;
            custodyClips.guardMovement(player,fbEnd+1);
            expect(!controlFrames);
            fbRestore();
        }
        // RED on R8 for each breakout: the escape is kept today, but declared early. No cuff timer either way.
        for(unsigned variant:{2u,3u,4u})for(bool officerFirst:{true,false}){
            const auto fbEnd=fbStart(variant);
            const auto fbStops=clipStops;
            expect(custodyClips.advanceArrest(player,civilian,fbEnd-600));
            fbLose(officerFirst);
            expect(custodyClips.advanceArrest(player,civilian,fbEnd-250));
            expect(custodyClips.dict==CustodyClips::pair && clipStops==fbStops && !resistance.escaped);
            if(variant==3){
                fbBothGone();
                expect(!custodyClips.advanceArrest(player,civilian,fbEnd-100));
            }else{
                expect(custodyClips.advanceArrest(player,civilian,fbEnd-1) && !resistance.escaped);
                expect(!custodyClips.advanceArrest(player,civilian,fbEnd) && has("resistance breakout finished",1));
            }
            expect(resistance.escaped && cuffAfter==57000 && !custodyClips.dict);
            resistance.clear();fbRestore();
        }
        // RED on R8 through Cuff and monitor(): no cuffs, flight or stage change while the other role plays.
        const auto fbPercent=resistance.percent;
        resistance.percent=20;
        for(bool resists:{false,true}){
            officerPosition={};followerPosition={0,1.f,0,0};clipYaw[0]=clipYaw[1]=0;
            stage=Custody::Stopped;suspect=civilian;officer=player;freezeOwnsTasks=false;compliance={};
            resistance.forced=resists?0u:60u;
            const auto fbWrites=restraintWrites;
            const auto fbFlights=flightOrders;
            auto fbTick=[]{custodyClips.checkAt=0;monitor(player);};
            expect(custody(Action::Cuff,player)==L"Arrest task started. Waiting for cuffs.");
            fbTick();fbTick();fbTick();
            expect(custodyClips.seen && (resistance.variant!=0)==resists);
            custodyClips.finish=GetTickCount64()+300;
            fbTick();
            expect(custodyClips.dict==CustodyClips::pair);
            const auto fbStops=clipStops;
            fbLose(true);fbTick();
            expect(stage==Custody::Arresting && custodyClips.dict==CustodyClips::pair && clipStops==fbStops &&
                   restraintWrites==fbWrites && flightOrders==fbFlights && !resistance.escaped);
            if(resists){
                custodyClips.finish=GetTickCount64();monitor(player);
                expect(stage==Custody::None && flightOrders==fbFlights+1 && restraintWrites==fbWrites);
            }else release();
            fbRestore();cuffs=false;
        }
        resistance.percent=fbPercent;
    }
    expect(clipLoads==clipDrops);
    puts("Final blend: one role ending first leaves the other playing and movement held until it ends or the authored end; early, stale and collapsed losses still interrupt.");
#include "resistance.inc"
    simulatedTaskStatus=oldTaskStatus;followerPosition=oldSubject;officerPosition=oldOfficer;
    clipYaw[0]=clipYaw[1]=0;
    vh::runtime.call=normalCall;
}
