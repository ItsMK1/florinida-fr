// 0.7.0 Test #1: running tackle -> prone cuff -> optional mid-cuff escape.
// Officer ATT, subject VIC throughout; one roll, only as the prone cuff starts.
// Included by custody.cpp inside the animation fixture (testClips, clipReady).
{
    using TR=Tackle::Result;
    using TS=Tackle::Step;
    // R25: the blocks written for the full-length cuff keep it; the last block tests the shipped 2 s shorter one.
    const auto tkSkipShipped=std::exchange(Tackle::cuffSkipMs,0);expect(tkSkipShipped==2000);
    // from/hold: script payload +8 and +0xc, read at object +0x10 and +0x14.
    struct TkStart { uint64_t ped; unsigned dict,clip; int ms; float fade,from,hold; };
    static const auto tkBase=vh::runtime.call;
    static bool tkOfficerRuns=false,tkSubjectRuns=false,tkOfficerStopped=false,tkOfficerProneStopped=false;
    static float tkPhase[2]{-1.f,-1.f};
    static int tkControls=0,tkStops=0,tkExits=0;
    static bool tkScene=false,tkLeaving=false; // the tackle subject's ambient scenario (Test 6)
    static std::vector<TkStart> tkStarts;
    // Test 7: the subject's ragdoll switches, calls per switch, any other ped touched, IS_PED_FLEEING.
    static bool tkCanRagdoll=true,tkImpactRagdoll=true,tkRagdollOther=false,tkFleeing=false;
    static int tkCanCalls=0,tkImpactCalls=0;
    static int tkYawIgnored=0,tkTreeRays=0,tkFrames=0;
    static float tkOfficerSpeed=-1.f; // < 0: custody.cpp answers GET_ENTITY_SPEED
    static ULONGLONG tkClock=0; // Tackle::clock: stage()'s yield time, advanced only by wait hooks
    static bool tkTree=false;
    static Vector3 tkTreeAt{},tkTreeHit{};
    // Test 10: the subject's task clear (count, placements when issued), its speed, an arrest it makes.
    static int tkClears=0,tkClearPlaced=-1;
    static float tkSubjectSpeed=-1.f; // < 0: custody.cpp answers
    static bool tkSubjectArresting=false;
    static unsigned tkPlayReads[2]{}; // R9: native playback reads of our clips, officer and subject
    // R11: a person answering the vehicle-only occupied query. tkLeak: reach around the subject while the officer
    // is ignored; tkLeakOther: also hit with the subject ignored; tkLeakAll: every query.
    static float tkLeak=0.f;
    static bool tkLeakOther=false,tkLeakAll=false,tkCapsuleCar=false,tkNoHandle=false;
    // R12: a capsule answers only when its own handle is read, after tkRayWait pending reads; tkCapsuleState 1
    // never answers, 0 is invalid. tkAnswer, the people capsule's hit: 0 the role not ignored, when within reach,
    // 1 a third person, 2 a hit without an entity, 3 nothing.
    struct TkRay { bool hit; Entity who; int wait; };
    static std::vector<TkRay> tkRays;
    static int tkCapsules=0,tkRayWait=0,tkAnswer=0;
    static unsigned tkCapsuleState=2;
    static bool tkCarListed=false,tkListBroken=false; // a listed car the occupied query misses; no readable list
    static bool tkItem=false,tkOfficerDown=false;
    static int tkFloor=0; // under any mark: 1 the ground native misses, 2 too steep, 3 miss with the ray pending
    vh::runtime.call=[]()->uint64_t*{
        // A parked car is listed too, 1 m square about carAt, so the box and the occupied query agree.
        if((carParked || tkCarListed || tkListBroken) && current==0x05DEF27D30079634ull){
            static std::array<uint64_t,7> tkCars{0,0,1,0,0,car.a,car.b};
            std::fill(std::begin(ret),std::end(ret),0);
            *reinterpret_cast<uintptr_t*>(args.at(2))=tkListBroken?0:reinterpret_cast<uintptr_t>(tkCars.data());return ret;
        }
        if((carParked || tkCarListed) && !args.empty() && args[0]==car.a){
            if(current==0x6C660BB25792A0F9ull){
                std::fill(std::begin(ret),std::end(ret),0);std::memcpy(ret,&carAt,sizeof(carAt));return ret;
            }
            if(current==0xD3651963B68394E5ull){
                Vector3 tkSpot{};std::memcpy(&tkSpot,&args.at(2),sizeof(tkSpot));
                tkSpot.x-=carAt.x;tkSpot.y-=carAt.y;tkSpot.z-=carAt.z;
                std::fill(std::begin(ret),std::end(ret),0);std::memcpy(ret,&tkSpot,sizeof(tkSpot));return ret;
            }
        }
        if((carParked || tkCarListed) && current==0x2FAB58182347222Aull){
            float* lo=reinterpret_cast<float*>(args.at(1));float* hi=reinterpret_cast<float*>(args.at(2));
            std::fill(std::begin(ret),std::end(ret),0);
            for(int i=0;i<3;++i){lo[i]=-.5f;hi[i]=.5f;}
            return ret;
        }
        if(tkFloor && current==CustodyClips::groundZ){
            std::fill(std::begin(ret),std::end(ret),0);
            if(tkFloor==2){
                Vector3 above{};std::memcpy(&above,args.data(),sizeof(above));
                *reinterpret_cast<float*>(args.at(2))=above.z-2.5f-.9f;
                reinterpret_cast<float*>(args.at(3))[2]=.5f;ret[0]=1;
            }
            return ret;
        }
        if(tkFloor==3 && current==0x5CE1AA79C886F927ull){std::fill(std::begin(ret),std::end(ret),0);ret[0]=96;return ret;}
        if(tkFloor==3 && current==casualty_query::result && args.at(0)==96){
            std::fill(std::begin(ret),std::end(ret),0);ret[0]=1;return ret;
        }
        if(tkOfficerDown && current==Escort::ragdoll && args.at(0)==player.a){
            std::fill(std::begin(ret),std::end(ret),0);ret[0]=1;return ret;
        }
        if(current==CustodyClips::occupied && (tkLeakAll || tkLeak>0.f)){
            expect(args.size()==11);
            Vector3 tkSpot{};std::memcpy(&tkSpot,args.data(),sizeof(tkSpot));
            const bool tkNear=std::hypot(tkSpot.x-followerPosition.x,tkSpot.y-followerPosition.y)<tkLeak;
            if(tkLeakAll || (tkNear && (args[8]==player.a || tkLeakOther))){
                std::fill(std::begin(ret),std::end(ret),0);ret[0]=1;return ret;
            }
        }
        if(current==casualty_query::capsule){
            // Upright: vehicles (mask 2, nobody ignored) or people and ragdolls (mask 12, the refused role ignored).
            const bool tkPeople=args.at(5)==12;
            expect(args.size()==9 && args[8]==7);
            expect(tkPeople?(args[6]==player.a || args[6]==civilian.a):(args[5]==2 && !args[6] && !args[7]));
            Vector3 tkLow{},tkHigh{};float tkWide=0.f;
            std::memcpy(&tkLow,args.data(),sizeof(tkLow));std::memcpy(&tkHigh,args.data()+2,sizeof(tkHigh));
            std::memcpy(&tkWide,&args[4],sizeof(tkWide));
            expect(tkLow.x==tkHigh.x && tkLow.y==tkHigh.y && tkHigh.z>tkLow.z && tkWide>0.f);
            TkRay tkRay{tkCapsuleCar || (carParked && std::hypot(tkLow.x-carAt.x,tkLow.y-carAt.y)<tkWide+.5f),car,tkRayWait};
            if(tkPeople){
                const bool tkSubject=args[6]==player.a;
                const Vector3& tkBody=tkSubject?followerPosition:officerPosition;
                tkRay.hit=tkAnswer?tkAnswer!=3:std::hypot(tkLow.x-tkBody.x,tkLow.y-tkBody.y)<tkWide+.35f;
                tkRay.who=tkAnswer==1?unitDriver:tkAnswer==2?Entity{}:tkSubject?civilian:player;
            }
            ++tkCapsules;
            std::fill(std::begin(ret),std::end(ret),0);
            if(!tkNoHandle){tkRays.push_back(tkRay);ret[0]=1000+tkRays.size()-1;}
            return ret;
        }
        if(current==casualty_query::result && args.at(0)>=1000 && args.at(0)-1000<tkRays.size()){
            expect(args.size()==6);
            for(size_t i=1;i<5;++i)expect(args[i] && !(args[i]&15));
            std::fill(std::begin(ret),std::end(ret),0);
            auto& tkRay=tkRays[size_t(args[0]-1000)];
            if(tkRay.wait>0){--tkRay.wait;ret[0]=1;return ret;}
            if(tkCapsuleState==2 && tkRay.hit){
                *reinterpret_cast<uint64_t*>(args[1])=1;*reinterpret_cast<Entity*>(args[4])=tkRay.who;
            }
            ret[0]=tkCapsuleState;return ret;
        }
        const bool ours=args.size()>2 && (args[2]==Tackle::runDict || args[2]==Tackle::proneDict);
        if(current==CustodyClips::playing && ours)++tkPlayReads[args[0]==player.a?0:1];
        if(current==Escort::clearNow){
            std::fill(std::begin(ret),std::end(ret),0);
            expect(args.size()==4 && args[0]==civilian.a && !args[2] && !args[3]);
            ++tkClears;tkClearPlaced=int(placements);nativeFlight=false;return ret; // a clear ends flight, as custody.cpp's
        }
        if(current==0x5ACC207E04945AEFull && tkSubjectSpeed>=0.f && args.at(0)==civilian.a){
            std::fill(std::begin(ret),std::end(ret),0);std::memcpy(ret,&tkSubjectSpeed,sizeof(tkSubjectSpeed));return ret;
        }
        if(current==0x2AD242DA563387A9ull && tkSubjectArresting && args.at(0)==civilian.a){
            std::fill(std::begin(ret),std::end(ret),0);ret[0]=1;return ret;
        }
        if(current==Tackle::canRagdoll || current==Tackle::impactRagdoll){
            std::fill(std::begin(ret),std::end(ret),0);
            if(args.size()>2 && args[0]==civilian.a){
                (current==Tackle::canRagdoll?tkCanRagdoll:tkImpactRagdoll)=args[2]!=0;
                ++(current==Tackle::canRagdoll?tkCanCalls:tkImpactCalls);
            }else tkRagdollOther=true;
            return ret;
        }
        // Test 8 staging: the officer's turn ignored by the game, residual speed, a trunk off the line.
        if(current==CustodyClips::setYaw && tkYawIgnored>0 && args.at(0)==player.a){
            --tkYawIgnored;std::fill(std::begin(ret),std::end(ret),0);return ret;
        }
        if(current==0x5ACC207E04945AEFull && tkOfficerSpeed>=0.f && args.at(0)==player.a){
            std::fill(std::begin(ret),std::end(ret),0);std::memcpy(ret,&tkOfficerSpeed,sizeof(tkOfficerSpeed));return ret;
        }
        if(current==0x5CE1AA79C886F927ull && tkTree){
            std::fill(std::begin(ret),std::end(ret),0);
            Vector3 from{},to{};
            std::memcpy(&from,args.data(),sizeof(from));std::memcpy(&to,args.data()+2,sizeof(to));
            const float dx=to.x-from.x,dy=to.y-from.y,len2=dx*dx+dy*dy;
            const float t=len2>0.f?(std::max)(0.f,(std::min)(1.f,((tkTreeAt.x-from.x)*dx+(tkTreeAt.y-from.y)*dy)/len2)):0.f;
            const Vector3 closest{from.x+t*dx,from.y+t*dy,from.z+t*(to.z-from.z),0};
            if(std::hypot(closest.x-tkTreeAt.x,closest.y-tkTreeAt.y)<=.2f){tkTreeHit=closest;++tkTreeRays;ret[0]=93;}
            return ret;
        }
        if(current==0xAEF704E212175383ull && args.at(0)==93){
            std::fill(std::begin(ret),std::end(ret),0);
            *reinterpret_cast<uint64_t*>(args[1])=1;
            *reinterpret_cast<Vector3*>(args[2])=tkTreeHit;
            *reinterpret_cast<Vector3*>(args[3])={1,0,0,0};
            ret[0]=2;return ret;
        }
        // Otherwise custody.cpp's FootFlight::fleeing (nativeFlight) answers, as before.
        if(current==Tackle::fleeing && tkFleeing){
            std::fill(std::begin(ret),std::end(ret),0);
            ret[0]=args[0]==civilian.a;return ret;
        }
        if(current==Surrender::scenarioActive || current==Surrender::scenarioExiting || current==CustodyClips::itemInteraction){
            std::fill(std::begin(ret),std::end(ret),0);
            ret[0]=current==Surrender::scenarioActive?tkScene:current==Surrender::scenarioExiting?tkLeaving:tkItem;
            return ret;
        }
        if(current==Surrender::exitScenario){
            std::fill(std::begin(ret),std::end(ret),0);
            expect(args[0]==civilian.a);++tkExits;
            if(tkScene){tkScene=false;tkLeaving=true;}
            return ret;
        }
        // The officer's tackle clip already ended (Test #4 19:32:27); prone clips unaffected.
        // tkOfficerProneStopped: the officer's prone/V4 clip gone (Test 10 13:16:08).
        if(current==CustodyClips::playing && args[0]==player.a && args.size()>2 &&
           ((tkOfficerStopped && args[2]==Tackle::runDict) || (tkOfficerProneStopped && args[2]==Tackle::proneDict))){
            std::fill(std::begin(ret),std::end(ret),0);return ret;
        }
        if(current==Tackle::running || current==Tackle::sprinting){
            std::fill(std::begin(ret),std::end(ret),0);
            ret[0]=current==Tackle::running && ((args[0]==player.a && tkOfficerRuns) || (args[0]==civilian.a && tkSubjectRuns));
            return ret;
        }
        if(current==0xF863094301664992ull){std::fill(std::begin(ret),std::end(ret),0);++tkControls;return ret;}
        if(current==Tackle::phase && ours){
            std::fill(std::begin(ret),std::end(ret),0);
            const float v=tkPhase[args[0]==player.a?0:1];
            std::memcpy(ret,&v,sizeof(v));return ret;
        }
        if(current==CustodyClips::play && args.size()==3 && args[2]){
            const auto& data=*reinterpret_cast<const CustodyClips::Params*>(args[2]);
            if(data.dict==Tackle::runDict || data.dict==Tackle::proneDict){
                std::fill(std::begin(ret),std::end(ret),0);
                expect(clipReady && !data.flags && (args[0]==player.a || args[0]==civilian.a));
                float from=0,hold=0;
                std::memcpy(&from,reinterpret_cast<const unsigned char*>(args[2])+0x10,sizeof(from));
                std::memcpy(&hold,reinterpret_cast<const unsigned char*>(args[2])+0x14,sizeof(hold));
                tkStarts.push_back({args[0],data.dict,data.clip,data.duration,data.fadeIn,from,hold});
                return ret;
            }
        }
        if(current==CustodyClips::stop && ours){
            std::fill(std::begin(ret),std::end(ret),0);
            expect(args.size()==5 && args[4]);++tkStops;return ret;
        }
        return tkBase();
    };
    const auto tkOldAim=aimed;
    const auto tkOldPercent=resistance.percent;
    const auto tkOldIncident=incidentPeds[0];
    auto tkFrame=[](Vector3 from,float yaw,Vector3 to){
        const float x=to.x-from.x,y=to.y-from.y;
        return Vector3{std::cos(yaw)*x+std::sin(yaw)*y,-std::sin(yaw)*x+std::cos(yaw)*y,0,0};
    };
    auto tkRecent=[](const char* text){
        for(size_t i=0;i<6 && i<fleetSamples.size();++i)
            if(fleetSamples[fleetSamples.size()-1-i].find(text)!=std::string::npos)return true;
        return false;
    };
    // Officer ATT first, subject VIC second, same tick, one dictionary.
    auto tkPair=[](size_t from,unsigned dict,const Tackle::Clip& c,float fade){
        if(tkStarts.size()!=from+2)return false;
        const auto& a=tkStarts[from];const auto& b=tkStarts[from+1];
        return a.ped==player.a && a.clip==c.att && b.ped==civilian.a && b.clip==c.vic &&
               a.dict==dict && b.dict==dict && a.ms==c.ms && b.ms==c.ms && a.fade==fade && b.fade==fade;
    };
    // Officer at the origin facing +y; the subject ahead, heading as given.
    auto tkArm=[](Vector3 at,float subjectYaw,ULONGLONG t){
        officerPosition={};followerPosition=at;clipYaw[0]=0;clipYaw[1]=subjectYaw;
        tkOfficerRuns=tkSubjectRuns=true;tkPhase[0]=tkPhase[1]=-1.f;
        return tackle.begin(player,civilian,t);
    };
    // Where the tackle's own root motion ends in game: the authored prone layout.
    auto tkProne=[]{
        const auto& c=Tackle::cuffs[tackle.cuff];
        officerPosition={};clipYaw[0]=0;
        followerPosition={c.x,c.y,0,0};clipYaw[1]=Tackle::turnOf(c);
    };
    auto tkAuthored=[&](const Tackle::Clip& c,float tolerance){
        const auto lo=tkFrame(officerPosition,clipYaw[0],followerPosition);
        const auto ls=tkFrame(followerPosition,clipYaw[1],officerPosition);
        return std::hypot(lo.x-c.x,lo.y-c.y)<tolerance && std::hypot(ls.x-c.vicX,ls.y-c.vicY)<tolerance;
    };
    resistance.percent=20;clipReady=true;
    Tackle::clock=[]()->ULONGLONG{return tkClock;};

    // Tables: reciprocal of every ATT mover matches the independent VIC row,
    // durations from 01 - Tackles.csv, cut points from mid-cuff.json.
    {
        const int tkMs[8]{3300,4533,3867,3200,3900,3900,4033,3400};
        for(unsigned k=0;k<8;++k)expect(Tackle::tackles[k].ms==tkMs[k]);
        expect(!strcmp(Tackle::tackles[0].name,"front") && !strcmp(Tackle::tackles[2].name,"right") &&
               !strcmp(Tackle::tackles[4].name,"back") && !strcmp(Tackle::tackles[6].name,"left"));
        auto tkCheck=[](const Tackle::Clip& c){
            const float cs=c.qw*c.qw-c.qy*c.qy,sn=2.f*c.qw*c.qy;
            float rx=0,ry=0;Tackle::reverse(c,rx,ry);
            return std::abs(cs*cs+sn*sn-1.f)<1e-3f && std::hypot(rx-c.vicX,ry-c.vicY)<.003f;
        };
        for(const auto& c:Tackle::tackles)expect(tkCheck(c));
        for(const auto& c:Tackle::cuffs)expect(tkCheck(c));
        expect(tkCheck(Tackle::escape));
        expect(Tackle::cuffs[0].ms==12233 && Tackle::cuffs[1].ms==11333 && Tackle::escape.ms==4533);
        expect(Tackle::cuffs[1].att==0x25c329d9u && Tackle::cuffs[1].vic==0x746cdc7du &&
               Tackle::escape.att==0xcf1eab7fu && Tackle::escape.vic==0xd50ea890u);
        for(unsigned i=0;i<2;++i)expect(std::abs(Tackle::cutPhase[i]*float(Tackle::cuffs[i].ms)-float(Tackle::cutMs[i]))<2.f);
        // The escape keeps the prone layout, so nothing is re-placed at the cut.
        expect(std::abs(Tackle::turnOf(Tackle::escape)-Tackle::turnOf(Tackle::cuffs[1]))<1e-3f &&
               Tackle::escape.x==Tackle::cuffs[1].x && Tackle::escape.y==Tackle::cuffs[1].y);
    }
    // Sectors: +/-22.5 deg about front 0, right 90, back 180, left 270, clockwise.
    {
        auto at=[](float deg){const float r=deg/57.2957795f;return Tackle::sectorOf(std::sin(r),std::cos(r));};
        for(unsigned k=0;k<8;++k){
            const float centre=45.f*float(k);
            expect(at(centre)==k && at(centre+22.4f)==k && at(centre-22.4f)==k);
            expect(at(centre+22.6f)==(k+1)%8u && at(centre-22.6f)==(k+7)%8u);
        }
        expect(at(359.9f)==0 && at(90.f)==2 && at(180.f)==4 && at(270.f)==6);
        // Frozen at the command from the officer's place around the subject.
        for(unsigned k=0;k<8;++k){
            const float yaw=(45.f*float(k)+180.f)/57.2957795f;
            expect(tkArm({0,3.f,0,0},yaw,1000) && tackle.sector==k);
            expect(tkRecent(Tackle::tackles[k].name));
            tackle.release();
        }
        expect(clipLoads==clipDrops && tkStarts.empty());
    }
    puts("Running tackle: movers reciprocal, durations and cut frames match, eight 45 degree sectors with exact boundaries.");

    // Back tackle, no resistance: tackle, held prone layout, full v2 cuff, cuffs once.
    {
        const auto rolls=resistance.rolls;
        const auto stops=tkStops;
        const auto loads=clipLoads;
        expect(tkArm({0,5.f,0,0},0,100000) && tackle.step==TS::Loading && tackle.sector==4 && clipLoads==loads+2);
        clipReady=false;
        expect(tackle.advance(player,civilian,100100)==TR::Running && tkStarts.empty());
        clipReady=true;
        // Still closing at 5 m on a 1.70 m clip: wait, nothing placed.
        const auto moved=placements;
        expect(tackle.advance(player,civilian,100200)==TR::Running && tackle.step==TS::Loading && placements==moved);
        followerPosition={0,2.f,0,0};
        expect(tackle.advance(player,civilian,100300)==TR::Running && tackle.step==TS::Tackling && placements==moved+2);
        expect(tkPair(0,Tackle::runDict,Tackle::tackles[4],.125f) && tackle.finish==100300+3900);
        expect(tkAuthored(Tackle::tackles[4],.005f) && tkRecent("Tackle / started / back / officer ATT EBA60BB8 subject VIC 37811B62"));
        expect(resistance.rolls==rolls && subjectClaimed);
        // Per frame: movement held, the pair exempt from each other's capsule.
        const auto controls=tkControls;
        const auto frames=noCollisionFrames;
        tackle.guard(player);
        expect(tkControls==controls+12 && noCollisionFrames==frames+1);
        expect(tackle.advance(player,civilian,100650)==TR::Running && tackle.seen && tkRecent("Tackle / both roles observed / back"));
        expect(tackle.advance(player,civilian,103900)==TR::Running && tackle.lastSeen==103900);
        tkProne();resistance.forced=60;
        const auto held=placements;
        expect(tackle.advance(player,civilian,104200)==TR::Running && tackle.step==TS::Cuffing && placements==held);
        expect(resistance.rolls==rolls+1 && !tackle.resists && !resistance.variant);
        expect(tkPair(2,Tackle::proneDict,Tackle::cuffs[1],.125f) && tkRecent("prone cuff started / prone_arrest_v2 / resists 0 of 20%"));
        tkPhase[0]=tkPhase[1]=.5f; // Past the cut frame: no escape without the roll.
        expect(tackle.advance(player,civilian,104550)==TR::Running && tackle.seen && tackle.step==TS::Cuffing && tkStarts.size()==4);
        expect(tackle.advance(player,civilian,115300)==TR::Running && tackle.step==TS::Cuffing);
        // Test 6 22:52:20: at the authored end the pair is still mid-clip (ground motion): wait.
        expect(tackle.advance(player,civilian,104200+11333)==TR::Running && tackle.step==TS::Cuffing &&
               tkRecent("prone cuff end waits / officer 0.500 subject 0.500"));
        tkPhase[0]=.99f;tkPhase[1]=.98f;
        expect(tackle.advance(player,civilian,104200+11333+200)==TR::Cuffed && tackle.step==TS::None);
        // Only the officer's clip is stopped; the subject's ends on its own.
        expect(tkStops==stops+1 && clipLoads==clipDrops && !subjectClaimed && resistance.rolls==rolls+1);
        tkStarts.clear();tkPhase[0]=tkPhase[1]=-1.f;
    }
    puts("Back tackle: waits for the entry distance, one shared layout, prone pose held, single roll at cuff start, full cuff.");

    // R9: one playback read per role and tick while the tackle clip runs. Before: 2 between checks, 4 at the first
    // check, 3 at later ones. A loss is still acted on in its own tick, and nothing read before a restart is reused.
    {
        auto tkPairTick=[&](ULONGLONG when,TR expected){
            tkPlayReads[0]=tkPlayReads[1]=0;
            const bool asExpected=tackle.advance(player,civilian,when)==expected;
            return asExpected && tkPlayReads[0]==1 && tkPlayReads[1]==1;
        };
        expect(tkArm({0,2.f,0,0},0,150000) && tackle.advance(player,civilian,150100)==TR::Running && tackle.step==TS::Tackling);
        expect(tkPairTick(150400,TR::Running) && !tackle.seen);
        expect(tkPairTick(150450,TR::Running) && tackle.seen && tackle.lastSeen==150450);
        expect(tkPairTick(150500,TR::Running) && tackle.lastSeen==150450);
        expect(tkPairTick(150800,TR::Running) && tackle.lastSeen==150800 && tkStarts.size()==2);
        // The subject's clip lost between two checks: both restarted in that tick.
        secondRole=false;
        expect(tkPairTick(150850,TR::Running) && tackle.resynced && !tackle.seen && tkStarts.size()==4);
        expect(tkPairTick(150900,TR::Running) && !tackle.seen);
        // Playing again at the next check: confirmed from that tick's read, not the loss before the restart.
        secondRole=true;
        expect(tkPairTick(151200,TR::Running) && tackle.seen && tackle.lastSeen==151200);
        // The officer's clip lost after a confirmed tick: ended at the check, no second restart.
        tkOfficerStopped=true;
        expect(tkPairTick(151550,TR::Failed) && !strcmp(tackle.reason,"tackle interrupted") && tkStarts.size()==4);
        tkOfficerStopped=false;
        expect(tackle.step==TS::None && clipLoads==clipDrops && !subjectClaimed);
        tkStarts.clear();
    }
    puts("Tackle pair status: one playback read per role and tick; losses, restart and re-confirmation unchanged.");

    // Escapes: v2 at frame 57, v1 at frame 40, and the timed fallback with no phase.
    {
        const auto rolls=resistance.rolls;
        const auto writes=restraintWrites;
        expect(tkArm({0,2.f,0,0},0,200000));
        expect(tackle.advance(player,civilian,200100)==TR::Running && tackle.step==TS::Tackling);
        expect(tackle.advance(player,civilian,200450)==TR::Running && tackle.seen && tackle.advance(player,civilian,203700)==TR::Running);
        // A small residual from the tackle: one bounded correction to the prone layout.
        tkProne();followerPosition.y+=.2f;resistance.forced=0;
        const auto corrected=placements;
        expect(tackle.advance(player,civilian,204000)==TR::Running && tackle.step==TS::Cuffing && tackle.resists);
        expect(placements==corrected+2 && tkAuthored(Tackle::cuffs[1],.005f) && resistance.rolls==rolls+1);
        tkPhase[0]=tkPhase[1]=.5f; // Roles not yet confirmed: no cut.
        expect(tackle.advance(player,civilian,204001)==TR::Running && tackle.step==TS::Cuffing && tkStarts.size()==4);
        expect(tackle.advance(player,civilian,204350)==TR::Running && tackle.seen);
        tkPhase[0]=.1676f;tkPhase[1]=.17f;
        expect(tackle.advance(player,civilian,204400)==TR::Running && tackle.step==TS::Cuffing && tkStarts.size()==4);
        const auto atCut=placements;
        tkPhase[0]=.1677f;
        expect(tackle.advance(player,civilian,204410)==TR::Running && tackle.step==TS::Bridging && placements==atCut);
        // Both V4 roles requested from frame 9 (+8), playing (hold 1, +0xc), 0.4 s blend. Test 6: the
        // held request (hold 0) worked, but resuming it dropped the officer's clip both times.
        auto tkBridge=[&](size_t from,float phase,float hold,float fade){
            return tkPair(from,Tackle::proneDict,Tackle::escape,fade) && tkStarts[from].from==phase &&
                   tkStarts[from+1].from==phase && tkStarts[from].hold==hold && tkStarts[from+1].hold==hold;
        };
        expect(tkBridge(4,Tackle::frame9,1.f,.4f) && tackle.bridgeEnd==204810);
        expect(tkRecent("mid-cuff escape / prone_arrest_v2 cut at officer 0.1677 subject 0.1700 target 0.1676") &&
               tkRecent("requested from 0.0662, hold 1"));
        // A mid-blend reading is logged only; nothing restarts before 400 ms.
        tkPhase[0]=tkPhase[1]=.07f;
        expect(tackle.advance(player,civilian,204610)==TR::Running && tackle.step==TS::Bridging && tkRecent("bridge sample / officer 0.0700"));
        // Test 10 read .110 here: that is the requested-playing phase after 200 ms, not a fault.
        expect(tkRecent("requested 0.0662 / expected playing 0.1103"));
        expect(tackle.advance(player,civilian,204809)==TR::Running && tackle.step==TS::Bridging && tkStarts.size()==6);
        // Still read at frame 9 anyway (fallback): both resume from frame 9 together.
        tkPhase[0]=.0662f;tkPhase[1]=.0655f;
        expect(tackle.advance(player,civilian,204810)==TR::Running && tackle.step==TS::Escaping && tkBridge(6,Tackle::frame9,1.f,.0625f));
        expect(tackle.finish==204810+ULONGLONG(4533.f*(1.f-Tackle::frame9)) && tkRecent("held near frame 9 / resumed both"));
        expect(tackle.advance(player,civilian,tackle.finish-300)==TR::Running && tackle.seen);
        expect(tackle.advance(player,civilian,tackle.finish)==TR::Escaped && tackle.step==TS::None);
        expect(restraintWrites==writes && clipLoads==clipDrops && !subjectClaimed);
        tkStarts.clear();
        // Arm, tackle, resisting prone cuff confirmed (v2 unless cuff is set).
        auto tkToCuff=[&](ULONGLONG t){
            expect(tkArm({0,2.f,0,0},0,t) && tackle.advance(player,civilian,t+100)==TR::Running && tackle.step==TS::Tackling);
            expect(tackle.advance(player,civilian,t+450)==TR::Running && tackle.advance(player,civilian,t+3700)==TR::Running);
            tkProne();resistance.forced=0;
            expect(tackle.advance(player,civilian,t+4000)==TR::Running && tackle.step==TS::Cuffing && tackle.resists);
            expect(tackle.advance(player,civilian,t+4350)==TR::Running && tackle.seen);
        };
        // Alternate v1 (tests only): frame 40 by phase; V4 already advancing is not restarted.
        tackle.cuff=0;
        tkToCuff(300000);
        expect(tkPair(2,Tackle::proneDict,Tackle::cuffs[0],.125f));
        tkPhase[0]=tkPhase[1]=.1089f;
        expect(tackle.advance(player,civilian,304400)==TR::Running && tackle.step==TS::Cuffing);
        tkPhase[0]=tkPhase[1]=.1090f;
        expect(tackle.advance(player,civilian,304410)==TR::Running && tackle.step==TS::Bridging && tkBridge(4,Tackle::frame9,1.f,.4f));
        tkPhase[0]=.12f;tkPhase[1]=.125f;
        expect(tackle.advance(player,civilian,304810)==TR::Running && tackle.step==TS::Escaping && tkStarts.size()==6);
        expect(tackle.finish==304810+ULONGLONG(4533.f*(1.f-.12f)) && tkRecent("already advancing / not restarted"));
        tackle.release();tkStarts.clear();
        // No readable phase: cut at the authored 1333 ms, never earlier; both resumed together.
        tkToCuff(400000);
        expect(tackle.cutAt==404000+1333);
        expect(tackle.advance(player,civilian,405332)==TR::Running && tackle.step==TS::Cuffing);
        expect(tackle.advance(player,civilian,405333)==TR::Running && tackle.step==TS::Bridging);
        expect(tackle.advance(player,civilian,405733)==TR::Running && tackle.step==TS::Escaping && tkBridge(6,Tackle::frame9,1.f,.0625f));
        expect(tkRecent("phase unreadable / resumed both from frame 9"));
        // Interrupted after the cut: the subject is still free, never cuffed.
        expect(tackle.advance(player,civilian,406083)==TR::Running && tackle.seen);
        secondRole=false;
        expect(tackle.advance(player,civilian,406433)==TR::Escaped && restraintWrites==writes);
        secondRole=true;tackle.cuff=1;tkStarts.clear();
        // Held at frame 0 (start phase unsupported): both play from 0 together, full length.
        tkToCuff(600000);
        tkPhase[0]=tkPhase[1]=.5f;
        expect(tackle.advance(player,civilian,604400)==TR::Running && tackle.step==TS::Bridging);
        tkPhase[0]=0.f;tkPhase[1]=.01f;
        expect(tackle.advance(player,civilian,604800)==TR::Running && tackle.step==TS::Escaping && tkBridge(6,0.f,1.f,.0625f));
        expect(tackle.finish==604800+4533 && tkRecent("held at frame 0"));
        tackle.release();tkStarts.clear();
        // Roles disagree, or one stopped: safe uncuffed exit, no restart.
        tkToCuff(610000);
        tkPhase[0]=tkPhase[1]=.5f;
        expect(tackle.advance(player,civilian,614400)==TR::Running && tackle.step==TS::Bridging);
        tkPhase[0]=.0662f;tkPhase[1]=.12f;
        expect(tackle.advance(player,civilian,614800)==TR::Escaped && !strcmp(tackle.reason,"bridge phases disagree") && tkStarts.size()==6);
        tkStarts.clear();
        tkToCuff(620000);
        tkPhase[0]=tkPhase[1]=.5f;
        expect(tackle.advance(player,civilian,624400)==TR::Running && tackle.step==TS::Bridging);
        secondRole=false;
        expect(tackle.advance(player,civilian,624800)==TR::Escaped && !strcmp(tackle.reason,"bridge roles not playing") && tkStarts.size()==6);
        secondRole=true;tkStarts.clear();
        // A pair that stopped before the cut frame never bridges into a breakout.
        tkToCuff(630000);
        tkPhase[0]=tkPhase[1]=.5f;secondRole=false;
        expect(tackle.advance(player,civilian,634400)==TR::Failed && !strcmp(tackle.reason,"prone cuff interrupted") && tkStarts.size()==4);
        secondRole=true;tkStarts.clear();
        // During the cuff: roots drifting apart or roles out of step end it.
        tkToCuff(640000);
        tkPhase[0]=tkPhase[1]=.1f;followerPosition={0,2.f,0,0};
        expect(tackle.advance(player,civilian,644700)==TR::Failed && !strcmp(tackle.reason,"pair drifted apart"));
        tkToCuff(650000);
        tkPhase[0]=.10f;tkPhase[1]=.16f;
        expect(tackle.advance(player,civilian,654700)==TR::Failed && !strcmp(tackle.reason,"pair out of phase"));
        tkStarts.clear();
        // Completion needs a confirmation near the end: a late frame never cuffs a stale pair.
        expect(tkArm({0,2.f,0,0},0,660000) && tackle.advance(player,civilian,660100)==TR::Running);
        expect(tackle.advance(player,civilian,660450)==TR::Running && tackle.advance(player,civilian,663700)==TR::Running);
        tkProne();resistance.forced=60;
        expect(tackle.advance(player,civilian,664000)==TR::Running && tackle.step==TS::Cuffing && !tackle.resists);
        expect(tackle.advance(player,civilian,664350)==TR::Running && tackle.seen);
        expect(tackle.advance(player,civilian,664000+11333)==TR::Failed && tkRecent("prone_arrest_v2 completion not observed"));
        tkStarts.clear();
        expect(resistance.rolls==rolls+10 && restraintWrites==writes && clipLoads==clipDrops && !subjectClaimed);
    }
    puts("Mid-cuff escape: cut at v2 frame 57 / v1 frame 40 / 1333 ms, 0.4 s held bridge decided from both phases, no cuffs.");

    // Failures: nothing placed or played unless safe, no roll before the cuff, clean up.
    {
        const auto rolls=resistance.rolls;
        const auto moved=placements;
        clipReady=false;
        expect(tkArm({0,2.f,0,0},0,500000) && tackle.advance(player,civilian,502500)==TR::Failed);
        expect(!strcmp(tackle.reason,"streaming timeout") && tackle.step==TS::None);
        clipReady=true;
        expect(tkArm({0,5.f,0,0},0,510000) && tackle.advance(player,civilian,510100)==TR::Running);
        // 0.7.0 Test #5: a moving subject caught at 0.80 m (inside the 1.70 m back span) is staged
        // on the back clip, 0.45 m each; only one closer than minEntry is passed.
        followerPosition={0,.8f,0,0};
        expect(tackle.advance(player,civilian,510200)==TR::Running && tackle.step==TS::Tackling && tackle.sector==4);
        expect(tkRecent("close staging / authored back span 1.70 / gap 0.80 / using back / subject still 0") &&
               tkRecent("move 0.45 m each") && tkAuthored(Tackle::tackles[4],.01f));
        tackle.release();tkStarts.clear();
        expect(tkArm({0,5.f,0,0},0,512000) && tackle.advance(player,civilian,512100)==TR::Running);
        followerPosition={0,.1f,0,0};
        expect(tackle.advance(player,civilian,512200)==TR::Failed && !strcmp(tackle.reason,"running entry lost") &&
               tkRecent("Tackle / entry lost / out of reach") && tkStarts.empty());
        expect(tkArm({0,5.f,0,0},0,520000));
        // A subject who stops running is still tackled; the officer stopping ends it.
        tkSubjectRuns=false;
        expect(tackle.advance(player,civilian,520100)==TR::Running && tackle.step==TS::Loading);
        tkOfficerRuns=false;
        expect(tackle.advance(player,civilian,520200)==TR::Failed && !strcmp(tackle.reason,"running entry lost") &&
               tkRecent("Tackle / entry lost / officer not running"));
        tkOfficerRuns=tkSubjectRuns=true;
        // Streamed but never closed: the chase ends at chaseMs (6 s), not the 2.5 s streaming limit.
        expect(tkArm({0,5.f,0,0},0,525000));
        expect(tackle.advance(player,civilian,527500)==TR::Running && tackle.step==TS::Loading);
        expect(tackle.advance(player,civilian,530999)==TR::Running && tackle.step==TS::Loading);
        expect(tackle.advance(player,civilian,531000)==TR::Failed && !strcmp(tackle.reason,"entry distance not reached"));
        // A parked car or a third person on the tackle's path.
        carParked=true;carAt={0,1.f,0,0};
        expect(tkArm({0,2.f,0,0},0,530000) && tackle.advance(player,civilian,530100)==TR::Failed);
        expect(tkRecent("layout rejected / back / vehicle on path") && !strcmp(tackle.reason,"unsafe tackle layout"));
        carParked=false;
        custodyRoster={0,0,1,0,0,unitDriver.a,unitDriver.b,0,0};bystanderAt={.2f,1.f,0,0};
        expect(tkArm({0,2.f,0,0},0,540000) && tackle.advance(player,civilian,540100)==TR::Failed);
        expect(tkRecent("layout rejected / back / bystander on path"));
        bystanderAt={3.f,-3.f,0,0}; // Clear of the path: no longer blocks.
        expect(tkArm({0,2.f,0,0},0,545000) && tackle.advance(player,civilian,545100)==TR::Running && tackle.step==TS::Tackling);
        tackle.release();tkStarts.clear();
        custodyRoster={};bystanderAt={};
        expect(placements==moved+4);
        // Interrupted tackle or prone cuff: no roll (tackle), no cuffs, clips stopped.
        expect(tkArm({0,2.f,0,0},0,550000) && tackle.advance(player,civilian,550100)==TR::Running);
        const auto stops=tkStops;
        secondRole=false;
        // Test 6: the subject's clip gone at the first check, both still on their marks: one
        // synchronized restart, nothing stopped; gone again at the next check: ended, no cuffs.
        const auto beforeRestart=placements;
        expect(tackle.advance(player,civilian,550450)==TR::Running && tackle.resynced && tkStops==stops &&
               placements==beforeRestart+2 && tkRecent("subject clip dropped / back / officer") && tkRecent("restarted 1"));
        expect(tackle.advance(player,civilian,550800)==TR::Failed && !strcmp(tackle.reason,"tackle interrupted") && tkStops==stops+2);
        secondRole=true;
        expect(tkArm({0,2.f,0,0},0,560000) && tackle.advance(player,civilian,560100)==TR::Running);
        expect(tackle.advance(player,civilian,560450)==TR::Running && tackle.advance(player,civilian,563700)==TR::Running);
        tkProne();resistance.forced=60;
        expect(tackle.advance(player,civilian,564000)==TR::Running && tackle.step==TS::Cuffing);
        expect(tackle.advance(player,civilian,564350)==TR::Running);
        secondRole=false;
        expect(tackle.advance(player,civilian,565000)==TR::Failed && !strcmp(tackle.reason,"prone cuff interrupted"));
        secondRole=true;
        // A prone layout far off after the tackle is not snapped into place.
        expect(tkArm({0,2.f,0,0},0,570000) && tackle.advance(player,civilian,570100)==TR::Running);
        expect(tackle.advance(player,civilian,570450)==TR::Running && tackle.advance(player,civilian,573700)==TR::Running);
        const auto beforeProne=placements;
        expect(tackle.advance(player,civilian,574000)==TR::Failed && !strcmp(tackle.reason,"prone layout unavailable") && placements==beforeProne);
        // Another person in the call ends it, without touching them.
        expect(tkArm({0,2.f,0,0},0,580000) && tackle.advance(player,unitDriver,580100)==TR::Failed && !strcmp(tackle.reason,"actors changed"));
        expect(resistance.rolls==rolls+1 && clipLoads==clipDrops && !subjectClaimed);
        tkStarts.clear();
    }
    puts("Tackle failures: streaming, passed entry, lost run, car or person on path, interruptions and far prone pose, all cleaned up.");

    // 0.7.0 Test #4 live traces, replayed with their numbers (simulated geometry and phases).
    // These test the frame-0 rear-clip fallback: measured mid-clip entries off (see the directional
    // replays below for the same geometry with them on).
    {
        tackle.directional=false;
        const auto rolls=resistance.rolls;
        const float deg=1.f/57.2957795f;
        // Standing subject facing the officer; the officer `bearing` degrees right of their front.
        auto tkFacing=[&](float gap,float bearing,ULONGLONG t){
            const bool ok=tkArm({0,gap,0,0},3.14159265f+bearing*deg,t);
            tkSubjectRuns=false;
            return ok;
        };
        // 19:32:23: requested at 2.87 m, 15.8 deg front; streaming let the officer close to 1.90.
        // Old: back clip with a 145 deg subject pivot. Now: back-right, 71 deg, 0.40 m each.
        clipReady=false;
        expect(tkFacing(2.87f,15.8f,590000) && tackle.sector==0 && tkRecent("officer at 15.8 deg / gap 2.87"));
        expect(tackle.advance(player,civilian,590100)==TR::Running && tkStarts.empty());
        followerPosition={0,1.90f,0,0};clipReady=true;
        expect(tackle.advance(player,civilian,590400)==TR::Running && tackle.step==TS::Tackling && tackle.sector==3);
        expect(tkPair(0,Tackle::runDict,Tackle::tackles[3],.125f) && tkAuthored(Tackle::tackles[3],.01f));
        expect(tkRecent("close staging / authored front span 5.92 / gap 1.90 / using backright_135 / subject still 1"));
        expect(tkRecent("backright_135 / officer ATT 6192724C subject VIC CE1372F5 / 3200 ms / move 0.40 m each / turn officer 39 subject 71 deg"));
        // Start skew: officer .093, subject .009 at the first check, neither displaced: both
        // restart together on the staged marks.
        tkPhase[0]=.093f;tkPhase[1]=.009f;
        const auto skewPlaced=placements;
        expect(tackle.advance(player,civilian,590750)==TR::Running && !tackle.seen && tackle.resynced);
        expect(tkPair(2,Tackle::runDict,Tackle::tackles[3],.125f) && tkAuthored(Tackle::tackles[3],.01f));
        expect(tackle.finish==590750+3200 && placements==skewPlaced+2);
        expect(tkRecent("Tackle / start skew / backright_135 / officer 0.093 subject 0.009 / officer restarted 1 / drift 0.00 m"));
        // Never twice: a later skew is a normal check.
        tkPhase[0]=.2f;tkPhase[1]=.12f;
        expect(tackle.advance(player,civilian,591100)==TR::Running && tackle.seen && tkStarts.size()==4);
        // Handoff: the subject still mid-clip at .921 waits; once settled, the prone layout fits.
        expect(tackle.advance(player,civilian,593650)==TR::Running);
        tkPhase[0]=.99f;tkPhase[1]=.921f;
        expect(tackle.advance(player,civilian,593950)==TR::Running && tackle.step==TS::Tackling &&
               tkRecent("Tackle / handoff waits / officer 0.990 subject 0.921") && resistance.rolls==rolls);
        tkPhase[1]=.99f;tkProne();resistance.forced=60;
        expect(tackle.advance(player,civilian,594100)==TR::Running && tackle.step==TS::Cuffing && resistance.rolls==rolls+1);
        expect(tkPair(4,Tackle::proneDict,Tackle::cuffs[1],.125f));
        tackle.release();tkStarts.clear();
        // A lagging role stalled before takeoverPhase ends with no cuffs and no roll.
        expect(tkArm({0,2.f,0,0},0,600000) && tackle.advance(player,civilian,600100)==TR::Running);
        expect(tackle.advance(player,civilian,600450)==TR::Running && tackle.seen && tackle.advance(player,civilian,603700)==TR::Running);
        tkPhase[0]=.99f;tkPhase[1]=.5f;
        expect(tackle.advance(player,civilian,604000)==TR::Running && tackle.advance(player,civilian,604500)==TR::Failed);
        expect(!strcmp(tackle.reason,"tackle roles out of phase at handoff") && tkStarts.size()==2 && resistance.rolls==rolls+1);
        tkStarts.clear();
        // A skew with the late role already well under way, or the leader pushed off its mark: end.
        expect(tkArm({0,2.f,0,0},0,610000) && tackle.advance(player,civilian,610100)==TR::Running);
        tkPhase[0]=.2f;tkPhase[1]=.1f;
        expect(tackle.advance(player,civilian,610450)==TR::Failed && !strcmp(tackle.reason,"tackle roles out of phase") &&
               tkRecent("officer restarted 0") && tkStarts.size()==2);
        tkStarts.clear();
        expect(tkArm({0,2.f,0,0},0,615000) && tackle.advance(player,civilian,615100)==TR::Running);
        officerPosition={0,-.8f,0,0};tkPhase[0]=.1f;tkPhase[1]=.01f;
        expect(tackle.advance(player,civilian,615450)==TR::Failed && !strcmp(tackle.reason,"tackle roles out of phase") &&
               tkRecent("drift 0.95 m") && tkStarts.size()==2);
        tkStarts.clear();
        // 19:32:23 as logged, on the back clip: officer .093 subject .009, subject in the officer's
        // frame -.43 +.68 against the authored -.43 +1.64. The officer ran .96 m along its own
        // path: both go back to the verified marks, the path is rechecked, both restart on one tick.
        auto tkSkew=[&](ULONGLONG t,float along,float side,float turn){
            expect(tkArm({0,2.f,0,0},0,t) && tackle.advance(player,civilian,t+100)==TR::Running && tackle.sector==4);
            const auto& s=tackle.staged;
            officerPosition={s.a.x+along*s.fx+side*s.fy,s.a.y+along*s.fy-side*s.fx,s.a.z,0};clipYaw[0]+=turn*deg;
            tkPhase[0]=.093f;tkPhase[1]=.009f;
        };
        const auto skewStart=placements;
        tkSkew(660000,.96f,0,0);
        expect(tackle.advance(player,civilian,660450)==TR::Running && tackle.resynced && !tackle.seen && tackle.step==TS::Tackling);
        expect(tkRecent("start skew / back / officer 0.093 subject 0.009 / officer restarted 1 / drift 0.96 m / along 0.96"));
        expect(tkRecent("other moved 0.00 / other in leader frame -0.43 0.68 expected -0.43 1.64"));
        expect(tkPair(2,Tackle::runDict,Tackle::tackles[4],.125f) && tkAuthored(Tackle::tackles[4],.01f) && placements==skewStart+4);
        expect(tackle.finish==660450+3900 && resistance.rolls==rolls+1);
        // 19:32:27: the officer's clip already ended (phase .000) with the subject at .921: wait.
        expect(tackle.advance(player,civilian,660800)==TR::Running && tackle.seen);
        expect(tackle.advance(player,civilian,663700)==TR::Running && tackle.lastSeen==663700);
        tkOfficerStopped=true;tkPhase[0]=0.f;tkPhase[1]=.921f;
        expect(tackle.advance(player,civilian,664100)==TR::Running && tackle.step==TS::Tackling &&
               tkRecent("handoff waits / officer 0.000 subject 0.921") && resistance.rolls==rolls+1);
        // Settled at the measured end pose: subject .61 -.73 in the officer's frame, turns 179 / 157.
        // Coherent mirrored end, clear: each slides ~.73 m about the midpoint and turns ~11 deg,
        // one roll, then the authored cuff pair.
        tkPhase[1]=.99f;resistance.forced=60;
        officerPosition={};clipYaw[0]=0;followerPosition={.61f,-.73f,0,0};clipYaw[1]=-19.5f*deg;
        const auto slidPlaced=placements;
        expect(tackle.advance(player,civilian,664300)==TR::Running && tackle.step==TS::Cuffing && !tackle.resists);
        expect(placements==slidPlaced+2 && tkAuthored(Tackle::cuffs[1],.01f) && resistance.rolls==rolls+2);
        expect(tkPair(4,Tackle::proneDict,Tackle::cuffs[1],.125f));
        expect(tkRecent("prone fit refused / mirrored handoff realigned / turn officer") && tkRecent("subject at 0.61 -0.73 expected -0.33 0.38"));
        expect(tkRecent("prone cuff started / prone_arrest_v2 / resists 0 of 20% / correction 0.72 m / turn 11 11 deg"));
        tkOfficerStopped=false;tkPhase[0]=tkPhase[1]=.5f;
        expect(tackle.advance(player,civilian,664650)==TR::Running && tackle.seen);
        expect(tackle.advance(player,civilian,664300+11333-300)==TR::Running && tackle.step==TS::Cuffing);
        tkPhase[0]=tkPhase[1]=.99f; // Both settled at the authored end.
        expect(tackle.advance(player,civilian,664300+11333)==TR::Cuffed && resistance.rolls==rolls+2);
        tkStarts.clear();tkPhase[0]=tkPhase[1]=-1.f;
        // Leader not on its path (sideways, or turned 35 deg) or the way back blocked: end, no roll.
        tkSkew(670000,.96f,.4f,0);
        expect(tackle.advance(player,civilian,670450)==TR::Failed && !strcmp(tackle.reason,"tackle roles out of phase") &&
               tkRecent("officer restarted 0") && tkRecent("lateral 0.40") && tkStarts.size()==2);
        tkStarts.clear();
        tkSkew(675000,.96f,0,35.f);
        expect(tackle.advance(player,civilian,675450)==TR::Failed && !strcmp(tackle.reason,"tackle roles out of phase") &&
               tkRecent("officer restarted 0") && tkStarts.size()==2);
        tkStarts.clear();
        tkSkew(680000,.96f,0,0);
        custodyRoster={0,0,1,0,0,unitDriver.a,unitDriver.b,0,0};bystanderAt={.2f,1.f,0,0}; // Stepped in after the start.
        expect(tackle.advance(player,civilian,680450)==TR::Failed && !strcmp(tackle.reason,"tackle restart blocked") &&
               tkRecent("officer restarted 0") && tkRecent("bystander on path") && tkStarts.size()==2);
        custodyRoster={};bystanderAt={};tkStarts.clear();
        // Mirrored end not clear, out of range or skewed: refused as before, nothing placed, no roll.
        auto tkToEnd=[&](ULONGLONG t,Vector3 subjectAt,float subjectYaw){
            expect(tkArm({0,2.f,0,0},0,t) && tackle.advance(player,civilian,t+100)==TR::Running);
            expect(tackle.advance(player,civilian,t+450)==TR::Running && tackle.advance(player,civilian,t+3700)==TR::Running);
            officerPosition={};clipYaw[0]=0;followerPosition=subjectAt;clipYaw[1]=subjectYaw*deg;
        };
        auto tkRefused=[&](ULONGLONG t,const char* why){
            const auto before=placements;
            const bool ok=tackle.advance(player,civilian,t)==TR::Failed && !strcmp(tackle.reason,"prone handoff mirrored") &&
                placements==before && tkStarts.size()==2 && tkRecent("prone fit refused / mirrored handoff / ") && tkRecent(why);
            tkStarts.clear();
            return ok;
        };
        tkToEnd(690000,{.61f,-.73f,0,0},-19.5f);carParked=true;carAt={.1f,-.2f,0,0};
        expect(tkRefused(694000,"realign refused / vehicle on path"));
        carParked=false;
        tkToEnd(700000,{.61f,-.73f,0,0},-19.5f);
        custodyRoster={0,0,1,0,0,unitDriver.a,unitDriver.b,0,0};bystanderAt={.3f,-.35f,0,0};
        expect(tkRefused(704000,"realign refused / bystander on path"));
        custodyRoster={};bystanderAt={};
        tkToEnd(710000,{1.2f,-1.45f,0,0},-19.5f);
        expect(tkRefused(714000,"realign refused / slide 1.19 m"));
        tkToEnd(720000,{.61f,-.73f,0,0},40.f);
        expect(tkRefused(724000,"realign refused / relative heading off"));
        expect(resistance.rolls==rolls+2);
        // 19:33:14: standing, 0.9 deg front at 2.22 m. Staged at once on back-right (86 deg),
        // not left waiting for the running officer to reach them.
        expect(tkFacing(2.22f,.9f,630000) && tackle.advance(player,civilian,630100)==TR::Running);
        expect(tackle.step==TS::Tackling && tackle.sector==3 && tkRecent("gap 2.22 / using backright_135 / subject still 1"));
        tackle.release();tkStarts.clear();
        // Too short in front (1.20 m): back needs a 159 deg pivot, nothing shorter exists. Refused now.
        const auto shortPlaced=placements;
        expect(tkFacing(1.2f,0,640000) && tackle.advance(player,civilian,640100)==TR::Failed);
        expect(!strcmp(tackle.reason,"no close layout for standing subject") && tkStarts.empty() && placements==shortPlaced);
        expect(tkRecent("close staging unavailable / gap 1.20 / officer at 0 deg / subject still 1 / last turn officer"));
        // Blocked: the trace-1 layout that fits above is refused with a parked car between them.
        carParked=true;carAt={0,1.f,0,0};
        const auto blockedPlaced=placements;
        expect(tkFacing(1.9f,15.8f,650000) && tackle.advance(player,civilian,650100)==TR::Failed);
        expect(!strcmp(tackle.reason,"no close layout for standing subject") && tkStarts.empty() && placements==blockedPlaced);
        carParked=false;
        tkPhase[0]=tkPhase[1]=-1.f;
        expect(resistance.rolls==rolls+2 && clipLoads==clipDrops && !subjectClaimed);
    }
    tackle.directional=true;
    puts("Tackle Test #4 replays (rear fallback): 1.90 m standing front staged on back-right, logged .96 m skew restarted both once, stopped officer / .921 subject waits, measured mirrored end slid into one cuff; sideways, turned, blocked, far or skewed pairs refused.");

    // 0.7.0 Test #5 21:13:04 replay: requested at 1.91 m with the officer 59 deg right of the
    // standing subject's front (sector right_45, span 7.98); the clips streamed while the officer
    // closed to 1.26 m, officer now 49 deg right, subject 15 deg left of the officer's line. Old:
    // only "back" was in the 1.0 m window and needed a 110 deg pivot -> refused. Now back-right
    // (subject turns ~37 deg, officer ~24 deg) is staged, under 0.75 m each. Rear-clip fallback:
    // measured entries off (the directional replays below use right_45 frame 26 here).
    {
        tackle.directional=false;
        const float deg=1.f/57.2957795f;
        const auto rolls=resistance.rolls;
        // Officer at the origin facing +y; subject 15 deg left of that line, its own heading placing
        // the officer `bearing` deg right of its front (mock frame: forward = (-sin h, cos h)).
        auto tkAt=[&](float gap,float bearing,ULONGLONG t){
            const Vector3 at{gap*std::sin(-15.f*deg),gap*std::cos(-15.f*deg),0,0};
            const bool ok=tkArm(at,(195.f+bearing)*deg,t);
            tkSubjectRuns=false;
            return ok;
        };
        clipReady=false;
        expect(tkAt(1.91f,59.3f,700000) && tackle.sector==1 && tkRecent("sector 1 right_45 / officer at 59.3 deg / gap 1.91"));
        expect(tackle.advance(player,civilian,700100)==TR::Running && tkStarts.empty());
        followerPosition={1.26f*std::sin(-15.f*deg),1.26f*std::cos(-15.f*deg),0,0};clipYaw[1]=(195.f+49.f)*deg;
        clipReady=true;
        const auto before=placements;
        expect(tackle.advance(player,civilian,700400)==TR::Running && tackle.step==TS::Tackling && tackle.sector==3);
        expect(tkRecent("close staging / authored right_45 span 7.98 / gap 1.26 / using backright_135 / subject still 1"));
        expect(tkPair(0,Tackle::runDict,Tackle::tackles[3],.125f) && tkAuthored(Tackle::tackles[3],.01f) && placements==before+2);
        expect(tackle.staged.move<=Tackle::closeWindow*.5f+.001f && tackle.staged.turnB<=40.f*deg && resistance.rolls==rolls);
        tackle.release();tkStarts.clear();
        // The same request at 0.30 m left nothing in reach before; back is now staged, 0.70 m each.
        expect(tkArm({0,.3f,0,0},0,710000) && tackle.advance(player,civilian,710100)==TR::Running &&
               tackle.step==TS::Tackling && tackle.sector==4 && tkRecent("using back / subject still 0"));
        tackle.release();tkStarts.clear();
        expect(clipLoads==clipDrops && resistance.rolls==rolls);
    }
    tackle.directional=true;
    puts("Tackle Test #5 replays (rear fallback): standing subject reached during streaming staged on back-right not refused; fleeing subject at 0.30 m staged on back.");

    // 0.7.0 Test 6 replays (log 22:38-22:55Z; simulated geometry and phases, not in-game proof).
    {
        const float deg=1.f/57.2957795f;
        const auto writes=restraintWrites;
        // Officer at the origin facing +y after the tackle; subject at `at` with heading `yaw`.
        auto tkEnd=[&](ULONGLONG t,Vector3 at,float yaw){
            expect(tkArm({0,2.f,0,0},0,t) && tackle.advance(player,civilian,t+100)==TR::Running);
            expect(tackle.advance(player,civilian,t+450)==TR::Running && tackle.advance(player,civilian,t+3700)==TR::Running);
            officerPosition={};clipYaw[0]=0;followerPosition=at;clipYaw[1]=yaw*deg;
        };
        // Test 11 handoff rejected at 59/83 degrees despite only 24 degrees of relative yaw error.
        tkEnd(780000,{-.39f,-.07f,0,0},-66.f);
        resistance.forced=60;
        expect(tackle.advance(player,civilian,784000)==TR::Running && tackle.step==TS::Cuffing &&
               tkAuthored(Tackle::cuffs[1],.01f) && tkRecent("diagonal handoff realigned"));
        tackle.release();tkStarts.clear();
        const auto rolls=resistance.rolls;
        // 22:49:48: officer's clip over (.000), subject held at .633 on both reads. A stalled role past
        // takeoverPhase hands over; the prone fit still decides (here the layout fits).
        expect(tkArm({0,2.f,0,0},0,800000) && tackle.advance(player,civilian,800100)==TR::Running);
        expect(tackle.advance(player,civilian,800450)==TR::Running && tackle.advance(player,civilian,803700)==TR::Running);
        tkOfficerStopped=true;tkPhase[0]=0.f;tkPhase[1]=.633f;
        expect(tackle.advance(player,civilian,804000)==TR::Running && tackle.step==TS::Tackling &&
               tkRecent("handoff waits / officer 0.000 subject 0.633"));
        tkProne();resistance.forced=60;
        expect(tackle.advance(player,civilian,804500)==TR::Running && tackle.step==TS::Cuffing && resistance.rolls==rolls+1);
        expect(tkRecent("handoff takes over stalled subject at 0.633") && tkPair(2,Tackle::proneDict,Tackle::cuffs[1],.125f));
        tkOfficerStopped=false;tackle.release();tkStarts.clear();
        // A role still advancing gets its remaining authored time (bounded), then hands over settled.
        expect(tkArm({0,2.f,0,0},0,810000) && tackle.advance(player,civilian,810100)==TR::Running);
        expect(tackle.advance(player,civilian,810450)==TR::Running && tackle.advance(player,civilian,813700)==TR::Running);
        tkPhase[0]=.99f;tkPhase[1]=.80f;
        expect(tackle.advance(player,civilian,814000)==TR::Running);
        tkPhase[1]=.88f;
        expect(tackle.advance(player,civilian,814500)==TR::Running && tackle.extended &&
               tkRecent("handoff wait extended / officer 0.990 subject 0.880 / 568 ms"));
        tkPhase[1]=.99f;tkProne();
        expect(tackle.advance(player,civilian,814700)==TR::Running && tackle.step==TS::Cuffing && resistance.rolls==rolls+2);
        tackle.release();tkStarts.clear();tkPhase[0]=tkPhase[1]=-1.f;
        // 22:54:30: prone fit refused at 1.16 m for .50 (subject .72 .90 in the officer's frame,
        // officer .07 -1.16 in the subject's). Now one checked correction of .324 m each
        // ((1.1526 - .5045) / 2, logged 0.32).
        tkEnd(820000,{.72f,.90f,0,0},-42.2f);
        resistance.forced=60; // roll() consumes forced once: this cuff must not resist.
        const auto before=placements;
        expect(tackle.advance(player,civilian,824000)==TR::Running && tackle.step==TS::Cuffing && placements==before+2);
        expect(tkAuthored(Tackle::cuffs[1],.01f) && tkRecent("prone cuff started / prone_arrest_v2 / resists 0 of 20% / correction 0.32 m"));
        // The cuff completes only once both clips settled; held mid-clip past extendMs: no cuffs.
        expect(tackle.advance(player,civilian,824350)==TR::Running && tackle.seen);
        tkPhase[0]=tkPhase[1]=.5f;
        expect(tackle.advance(player,civilian,835000)==TR::Running);
        expect(tackle.advance(player,civilian,824000+11333)==TR::Running && tkRecent("prone cuff end waits / officer 0.500 subject 0.500"));
        expect(tackle.advance(player,civilian,824000+11333+1499)==TR::Running);
        expect(tackle.advance(player,civilian,824000+11333+1500)==TR::Failed && !strcmp(tackle.reason,"prone cuff end not reached"));
        expect(restraintWrites==writes && tkRecent("prone cuff end not reached / officer 0.500 subject 0.500"));
        tkStarts.clear();tkPhase[0]=tkPhase[1]=-1.f;
        // The same correction with a person on a slide path: refused, nothing placed, no roll.
        tkEnd(840000,{.72f,.90f,0,0},-42.2f);
        custodyRoster={0,0,1,0,0,unitDriver.a,unitDriver.b,0,0};bystanderAt={.1f,.13f,0,0};
        const auto blockedAt=placements;
        expect(tackle.advance(player,civilian,844000)==TR::Failed && !strcmp(tackle.reason,"prone layout blocked") &&
               placements==blockedAt && tkStarts.size()==2 && resistance.rolls==rolls+3 &&
               tkRecent("prone fit refused / slide blocked / bystander on path / correction 0.32 m"));
        custodyRoster={};bystanderAt={};tkStarts.clear();
        // Test 1: small residual gap at handoff. No slide through a third party.
        tkEnd(845000,{.45f,.56f,0,0},-42.2f);
        custodyRoster={0,0,1,0,0,unitDriver.a,unitDriver.b,0,0};bystanderAt={.1f,.13f,0,0};
        const auto inPlaceAt=placements;
        resistance.forced=60;
        expect(tackle.advance(player,civilian,849000)==TR::Running && tackle.step==TS::Cuffing &&
               inPlaceAt==placements && tkRecent("prone cuff in place"));
        tackle.release();custodyRoster={};bystanderAt={};tkStarts.clear();
        // 0.8.0 R8: a person standing behind the role that slides. The .324 m correction takes that role
        // from .45 m to .77 m away and the other never comes near, yet R8 refuses the cuff.
        // By construction from blocked(); no live trace recorded where a bystander stood.
        {
            auto tkCrowd=[&](ULONGLONG when,Vector3 at){
                tkEnd(when,{.72f,.90f,0,0},-42.2f);
                custodyRoster={0,0,1,0,0,unitDriver.a,unitDriver.b,0,0};bystanderAt=at;
            };
            auto tkCrowdClear=[]{custodyRoster={};bystanderAt={};carParked=tkTree=tkOfficerProneStopped=false;tkStarts.clear();};
            auto tkKeptOut=[&](ULONGLONG when,const char* reason){
                const auto placed=placements;
                const auto rolled=resistance.rolls;
                const bool ok=tackle.advance(player,civilian,when+4000)==TR::Failed && !strcmp(tackle.reason,"prone layout blocked") &&
                    placements==placed && tkStarts.size()==2 && resistance.rolls==rolled && restraintWrites==writes && tkRecent(reason);
                tkCrowdClear();
                return ok;
            };
            // Controls, refused before and after any fix. Between the two roles: the slide closes on them.
            tkCrowd(1900000,{.36f,.45f,0,0});
            expect(tkKeptOut(1900000,"slide blocked / bystander on path / correction 0.32 m"));
            // Behind the officer, but still only .52 m away once the slide ends.
            tkCrowd(1910000,{-.125f,-.156f,0,0});
            expect(tkKeptOut(1910000,"slide blocked / bystander on path / correction 0.32 m"));
            // The person is clear of the slide; a car beside its start or a trunk across it is not.
            tkCrowd(1920000,{-.28f,-.35f,0,0});carParked=true;carAt={-.5f,-.6f,0,0};
            expect(tkKeptOut(1920000,"slide blocked / vehicle on path"));
            tkCrowd(1930000,{-.28f,-.35f,0,0});tkTree=true;tkTreeAt={.1f,.125f,0,0};
            expect(tkKeptOut(1930000,"slide blocked / wall on path"));
            // Entry stays strict: a person behind the officer still refuses the tackle itself.
            custodyRoster={0,0,1,0,0,unitDriver.a,unitDriver.b,0,0};bystanderAt={0,-.08f,0,0};
            const auto entryPlaced=placements;
            expect(tkArm({0,2.f,0,0},0,1940000) && tackle.advance(player,civilian,1940100)==TR::Failed &&
                   tkRecent("layout rejected / back / bystander on path") && tkStarts.empty() && placements==entryPlaced);
            tkCrowdClear();
            // RED on R8: behind the officer, then behind the subject. One slide, one roll, cuffed at the end.
            for(bool behindSubject:{false,true}){
                const ULONGLONG when=behindSubject?1970000:1950000;
                tkCrowd(when,behindSubject?Vector3{1.f,1.25f,0,0}:Vector3{-.28f,-.35f,0,0});
                auto tkOff=[](Vector3 at){return std::hypot(at.x-bystanderAt.x,at.y-bystanderAt.y);};
                const float startOff=tkOff(behindSubject?followerPosition:officerPosition);
                const auto placed=placements;
                const auto rolled=resistance.rolls;
                expect(startOff<.6f);
                resistance.forced=60;
                expect(tackle.advance(player,civilian,when+4000)==TR::Running && tackle.step==TS::Cuffing);
                expect(tkOff(behindSubject?followerPosition:officerPosition)>startOff &&
                       tkOff(officerPosition)>=.6f && tkOff(followerPosition)>=.6f);
                expect(placements==placed+2 && resistance.rolls==rolled+1 && !tackle.resists && tkAuthored(Tackle::cuffs[1],.01f) &&
                       tkPair(2,Tackle::proneDict,Tackle::cuffs[1],.125f) && tkRecent("correction 0.32 m"));
                expect(tackle.advance(player,civilian,when+4350)==TR::Running && tackle.seen);
                const auto cuffEnd=tackle.finish;
                tkPhase[0]=tkPhase[1]=.8235f;
                expect(tackle.advance(player,civilian,cuffEnd-2000)==TR::Running && tackle.officerFreed);
                tkOfficerProneStopped=true;tkPhase[1]=.99f;
                expect(tackle.advance(player,civilian,cuffEnd-300)==TR::Running);
                expect(tackle.advance(player,civilian,cuffEnd)==TR::Cuffed && tackle.step==TS::None &&
                       placements==placed+2 && resistance.rolls==rolled+1 && clipLoads==clipDrops);
                tkCrowdClear();tkPhase[0]=tkPhase[1]=-1.f;
            }
            puts("Prone slide away from a person behind either role cuffs once; approaching, still too close, car, wall and entry refused.");
        }
        // 22:52:39: 2.69 m apart after the tackle (subject -.48 2.64): still refused, no far warp.
        tkEnd(850000,{-.48f,2.64f,0,0},-37.f);
        const auto farAt=placements;
        expect(tackle.advance(player,civilian,854000)==TR::Failed && !strcmp(tackle.reason,"prone layout unavailable") &&
               placements==farAt && tkRecent("entry distance 2.68 m for 0.50 m"));
        tkStarts.clear();
        // 22:50:51 / 22:53:24: v2 cut near 1.9 s, V4 from frame 9 with a 0.4 s blend, now playing (hold
        // 1). Advancing on both after the blend: not restarted, so the officer's clip is never re-sent.
        expect(tkArm({0,2.f,0,0},0,860000) && tackle.advance(player,civilian,860100)==TR::Running);
        expect(tackle.advance(player,civilian,860450)==TR::Running && tackle.advance(player,civilian,863700)==TR::Running);
        tkProne();resistance.forced=0;
        expect(tackle.advance(player,civilian,864000)==TR::Running && tackle.step==TS::Cuffing && tackle.resists);
        expect(tackle.advance(player,civilian,864350)==TR::Running && tackle.seen);
        tkPhase[0]=tkPhase[1]=.1681f;
        expect(tackle.advance(player,civilian,864700)==TR::Running && tackle.step==TS::Bridging && tkStarts.size()==6);
        expect(tkStarts[4].from==Tackle::frame9 && tkStarts[5].from==Tackle::frame9 && tkStarts[4].hold==1.f &&
               tkStarts[5].hold==1.f && tkStarts[4].fade==.4f && tkStarts[5].fade==.4f);
        tkPhase[0]=tkPhase[1]=.154f;
        expect(tackle.advance(player,civilian,865100)==TR::Running && tackle.step==TS::Escaping && tkStarts.size()==6 &&
               tkRecent("already advancing / not restarted"));
        expect(tackle.finish==865100+ULONGLONG(4533.f*(1.f-.154f)));
        expect(tackle.advance(player,civilian,tackle.finish-300)==TR::Running && tkStarts.size()==6);
        expect(tackle.advance(player,civilian,tackle.finish)==TR::Escaped && restraintWrites==writes);
        tkStarts.clear();tkPhase[0]=tkPhase[1]=-1.f;
        // Keypress sector kept where possible: from behind (back), the officer then curves to the
        // back-left; back still fits (turns 60 / 66 deg), so it is staged, not the live sector.
        expect(tkArm({0,5.f,0,0},0,870000) && tackle.sector==4);
        followerPosition={1.5f,1.5f,0,0};
        expect(tackle.advance(player,civilian,870100)==TR::Running && tackle.step==TS::Tackling && tackle.sector==4);
        expect(!tkRecent("approach now") && tkPair(0,Tackle::runDict,Tackle::tackles[4],.125f) && tackle.entryFrom==0.f);
        tackle.release();tkStarts.clear();
        // Ambient scenario on the subject: stop requested at the keypress, staging waits until it ended.
        tkScene=true;tkLeaving=false;
        const auto exits=tkExits;
        expect(tkArm({0,5.f,0,0},0,880000) && tkExits==exits+1 && tkRecent("ambient task stop requested before staging"));
        followerPosition={0,2.f,0,0};
        expect(tackle.advance(player,civilian,880100)==TR::Running && tackle.step==TS::Loading && tkStarts.empty());
        tkLeaving=false;
        expect(tackle.advance(player,civilian,880200)==TR::Running && tackle.step==TS::Tackling && tkRecent("subject ambient task ended"));
        tackle.release();tkStarts.clear();
        // Still ending at ambientMs: staged anyway, logged.
        tkScene=true;
        expect(tkArm({0,5.f,0,0},0,890000) && tkExits==exits+2);
        followerPosition={0,2.f,0,0};
        expect(tackle.advance(player,civilian,890599)==TR::Running && tackle.step==TS::Loading);
        expect(tackle.advance(player,civilian,890600)==TR::Running && tackle.step==TS::Tackling &&
               tkRecent("subject ambient task still active at staging"));
        tackle.release();tkStarts.clear();tkLeaving=false;
        expect(clipLoads==clipDrops && !subjectClaimed);
    }
    // Measured directional entries (all.glb OH_Mover node 529, 30 fps), simulated geometry and phases.
    {
        const float deg=1.f/57.2957795f;
        // The table: 30 fps frame counts, gap = |x,y|, unit turn, the subject's measured row is the
        // reciprocal of the officer's, gaps shrink frame by frame, front and side sectors only.
        unsigned rows[8]{};
        float lastGap[8]{1e9f,1e9f,1e9f,1e9f,1e9f,1e9f,1e9f,1e9f};
        for(const auto& e:Tackle::entries){
            const auto& c=Tackle::tackles[e.sector];
            const auto mid=Tackle::entryClip(e);
            float rx=0,ry=0;Tackle::reverse(mid,rx,ry);
            expect(e.sector<3 || e.sector>5);
            expect(e.last==int(std::lround(float(c.ms)*.03f)) && e.frame>=0 && e.frame<e.last);
            expect(std::abs(std::hypot(e.x,e.y)-e.gap)<.01f && std::abs(e.qy*e.qy+e.qw*e.qw-1.f)<.01f);
            expect(std::hypot(rx-e.vicX,ry-e.vicY)<.02f && e.gap<lastGap[e.sector]);
            expect(mid.att==c.att && mid.vic==c.vic && mid.ms==c.ms && !strcmp(mid.name,c.name));
            lastGap[e.sector]=e.gap;++rows[e.sector];
        }
        expect(rows[0]==8 && rows[7]==7 && rows[6]==10 && rows[1]==8 && rows[2]==9);
        // Standing subject 1.90 m ahead, officer 15.8 deg right of their front (Test 4 19:32:23 at
        // staging). Before: a back-right pivot. Now front frame 18 of 99 (2.06 m), 0.08 m each, both
        // roles from 18/99, for the remaining 82% of the clip.
        auto tkFront=[&](ULONGLONG t){
            const bool ok=tkArm({0,1.9f,0,0},3.14159265f+15.8f*deg,t);
            tkSubjectRuns=false;
            return ok && tackle.advance(player,civilian,t+100)==TR::Running;
        };
        const float from18=18.f/99.f;
        expect(tkFront(900000) && tackle.step==TS::Tackling && tackle.sector==0 && tackle.entryFrom==from18);
        expect(tkRecent("directional entry / front frame 18 of 99 / measured gap 2.06 / gap 1.90 / phase 0.1818") &&
               tkRecent("started / front / officer ATT D9478144 subject VIC 7FBD7064 / 3300 ms / move 0.08 m each"));
        expect(tkPair(0,Tackle::runDict,Tackle::tackles[0],.125f) && tkStarts[0].from==from18 && tkStarts[1].from==from18 &&
               tkStarts[0].hold==1.f && tkStarts[1].hold==1.f && tkAuthored(tackle.tackleClip,.01f));
        expect(tackle.finish==900100+ULONGLONG(3300.f*(1.f-from18)));
        // Both read past the requested start at the first check: normal playback.
        tkPhase[0]=tkPhase[1]=from18+350.f/3300.f;
        expect(tackle.advance(player,civilian,900450)==TR::Running && tackle.seen);
        tackle.release();tkStarts.clear();tkPhase[0]=tkPhase[1]=-1.f;
        // Read back as a frame-0 start (350 ms into 3.3 s): wrong contact point, ended, no restart.
        expect(tkFront(901000));
        tkPhase[0]=tkPhase[1]=350.f/3300.f;
        tkPlayReads[0]=tkPlayReads[1]=0;
        expect(tackle.advance(player,civilian,901450)==TR::Failed && !strcmp(tackle.reason,"directional start not honoured") &&
               tkStarts.size()==2 && tkRecent("directional start not honoured / front from 0.1818"));
        expect(tkPlayReads[0]==1 && tkPlayReads[1]==1);
        tkStarts.clear();tkPhase[0]=tkPhase[1]=-1.f;
        // A dropped subject clip restarts both once from the same measured frame.
        expect(tkFront(902000));
        tkPhase[0]=from18+350.f/3300.f;secondRole=false;
        expect(tackle.advance(player,civilian,902450)==TR::Running && tackle.resynced && tkStarts.size()==4 &&
               tkStarts[2].from==from18 && tkStarts[3].from==from18 && tackle.finish==902450+ULONGLONG(3300.f*(1.f-from18)));
        secondRole=true;tackle.release();tkStarts.clear();tkPhase[0]=tkPhase[1]=-1.f;
        // A car between them: every measured front frame and every rear clip refused, nothing placed.
        carParked=true;carAt={0,1.f,0,0};
        const auto blockedAt=placements;
        expect(tkArm({0,1.9f,0,0},3.14159265f+15.8f*deg,903000));
        tkSubjectRuns=false;
        expect(tackle.advance(player,civilian,903100)==TR::Failed && !strcmp(tackle.reason,"no close layout for standing subject") &&
               tkStarts.empty() && placements==blockedAt);
        carParked=false;
        // Test 5 21:13:04 at staging: right_45 keypress, 1.26 m, subject 15 deg left of the officer's
        // line, officer 49 deg right of their front. Before: back-right. Now right_45 frame 26 of 136.
        const Vector3 at{1.26f*std::sin(-15.f*deg),1.26f*std::cos(-15.f*deg),0,0};
        expect(tkArm(at,(195.f+49.f)*deg,904000) && tackle.sector==1);
        tkSubjectRuns=false;
        expect(tackle.advance(player,civilian,904100)==TR::Running && tackle.step==TS::Tackling && tackle.sector==1 &&
               tackle.entryFrom==26.f/136.f && tkRecent("directional entry / right_45 frame 26 of 136 / measured gap 1.48 / gap 1.26"));
        expect(tkPair(0,Tackle::runDict,Tackle::tackles[1],.125f) && tkAuthored(tackle.tackleClip,.01f));
        tackle.release();tkStarts.clear();
        // Keypress sector cannot fit (back needs a 111 deg subject turn); the officer is now at the
        // subject's left at 2.0 m: left frame 18 of 121 (1.93 m) instead of a rear pivot.
        expect(tkArm({0,5.f,0,0},0,905000) && tackle.sector==4);
        clipYaw[0]=-90.f*deg;followerPosition={2.f,0,0,0};clipYaw[1]=0;
        expect(tackle.advance(player,civilian,905100)==TR::Running && tackle.step==TS::Tackling && tackle.sector==6 &&
               tackle.entryFrom==18.f/121.f);
        expect(tkRecent("approach now sector 6 left") && tkRecent("keypress back turn officer 15 subject 111 deg") &&
               tkRecent("directional entry / left frame 18 of 121 / measured gap 1.93 / gap 2.00"));
        expect(tkPair(0,Tackle::runDict,Tackle::tackles[6],.125f) && tkAuthored(tackle.tackleClip,.01f));
        tackle.release();tkStarts.clear();
        // Full start still preferred when it fits: front at 5.9 m is the frame-0 clip.
        expect(tkArm({0,5.9f,0,0},3.14159265f,906000) && tackle.advance(player,civilian,906100)==TR::Running &&
               tackle.step==TS::Tackling && tackle.sector==0 && tackle.entryFrom==0.f && tkStarts[0].from==0.f);
        tackle.release();tkStarts.clear();
        expect(clipLoads==clipDrops && !subjectClaimed);
    }
    puts("Tackle directional entries: measured table reciprocal, front 1.90 m from frame 18, right_45 1.26 m from frame 26, live left from frame 18; frame-0 readback refused, retry keeps the frame, blocked refused, full start kept.");

    // 0.7.0 Test 7 (log 00:37:04-00:39:20Z): all 7 starts lost the subject's clip, 5 at the first
    // check, 2 later; cause unproven (only 2 share a second with a Field casualty). Simulated switches
    // and phases, not in-game proof.
    {
        const float deg=1.f/57.2957795f,from18=18.f/99.f;
        auto tkStanding=[&](ULONGLONG t){
            const bool ok=tkArm({0,1.9f,0,0},3.14159265f+15.8f*deg,t);
            tkSubjectRuns=false;
            return ok;
        };
        auto tkCalls=[](int can,int impact){return tkCanCalls==can && tkImpactCalls==impact && !tkRagdollOther;};
        tkCanRagdoll=tkImpactRagdoll=true;tkCanCalls=tkImpactCalls=0;tkRagdollOther=false;
        // Keypress: only the officer-impact switch, on the subject only.
        expect(tkStanding(910000) && !tkImpactRagdoll && tkCanRagdoll && tkCalls(0,1));
        // Staged: no ragdoll at all while our clips play; the line records the subject's state.
        expect(tackle.advance(player,civilian,910100)==TR::Running && tackle.step==TS::Tackling && tackle.entryFrom==from18 &&
               !tkCanRagdoll && !tkImpactRagdoll && tkCalls(1,1) && tkRecent("move 0.08 m each / turn officer") &&
               tkRecent("deg / subject ragdoll 0 fleeing 0 upright"));
        // Release restores each switch once; a second release changes nothing.
        tackle.release();
        expect(tkCanRagdoll && tkImpactRagdoll && tkCalls(2,2) && !tackle.impactOff && !tackle.ragdollOff);
        tackle.release();
        expect(tkCalls(2,2));
        tkStarts.clear();
        // Early exit before staging: only the impact switch was changed, so only it is restored. (Test 10:
        // an officer who stops at 1.90 m is staged now, so the exit is the subject going down.)
        tkCanCalls=tkImpactCalls=0;
        expect(tkStanding(910500));
        collapsedOnFoot=true;
        expect(tackle.advance(player,civilian,910800)==TR::Failed && tkStarts.empty() && tkCalls(0,2) &&
               tkRecent("entry lost / subject not upright / gap 1.90 / 300 ms after keypress / subject ragdoll 1 fleeing 0 ragdoll"));
        collapsedOnFoot=false;
        // A new attempt starts clean: nothing left over from the last one.
        tkCanCalls=tkImpactCalls=0;
        expect(tkStanding(910900) && tkCalls(0,1) && tackle.impactOff && !tackle.ragdollOff);
        tackle.release();
        expect(tkCalls(0,2) && tkImpactRagdoll);
        // A first-check drop with IS_PED_RAGDOLL true: never restarted onto it; the line says so.
        expect(tkStanding(911000) && tackle.advance(player,civilian,911100)==TR::Running);
        tkPhase[0]=from18+350.f/3300.f;secondRole=false;collapsedOnFoot=true;
        expect(tackle.advance(player,civilian,911450)==TR::Failed && !strcmp(tackle.reason,"tackle interrupted") &&
               tkStarts.size()==2 && tkRecent("subject clip dropped / front / officer 0.288") &&
               tkRecent("subject ragdoll 1 fleeing 0 ragdoll / restarted 0") && tkCanRagdoll && tkImpactRagdoll);
        tkStarts.clear();tkPhase[0]=tkPhase[1]=-1.f;
        // The same drop on an upright, fleeing subject (AI takeover, not a knockdown): the line tells
        // them apart; the existing one synchronized restart applies.
        collapsedOnFoot=false;tkFleeing=true;
        expect(tkStanding(912000) && tackle.advance(player,civilian,912100)==TR::Running);
        tkPhase[0]=from18+350.f/3300.f;
        expect(tackle.advance(player,civilian,912450)==TR::Running && tackle.resynced && tkStarts.size()==4 &&
               tkRecent("subject ragdoll 0 fleeing 1 upright / restarted 1"));
        secondRole=true;tkFleeing=false;tackle.release();tkStarts.clear();tkPhase[0]=tkPhase[1]=-1.f;
        // 00:37:19 / 00:37:29 / 00:38:41: "subject not upright" while closing, now with IS_PED_RAGDOLL.
        collapsedOnFoot=true;
        expect(tkStanding(913000));
        expect(tackle.advance(player,civilian,913100)==TR::Failed && !strcmp(tackle.reason,"running entry lost") && tkStarts.empty() &&
               tkRecent("entry lost / subject not upright / gap 1.90 / 100 ms after keypress / subject ragdoll 1 fleeing 0 ragdoll") &&
               tkCanRagdoll && tkImpactRagdoll);
        collapsedOnFoot=false;
        // Test 8 tree case: both seen, then the officer's clip lost with the subject's at .777 (a subject
        // loss now goes to the per-tick restart check, Test 9 below): the line keeps both phases, time
        // left and the last confirmation.
        expect(tkStanding(914000) && tackle.advance(player,civilian,914100)==TR::Running);
        tkPhase[0]=tkPhase[1]=from18+350.f/3300.f;
        expect(tackle.advance(player,civilian,914450)==TR::Running && tackle.seen);
        tkPhase[0]=-1.f;tkPhase[1]=.777f;tkOfficerStopped=true;
        expect(tackle.advance(player,civilian,914800)==TR::Failed && !strcmp(tackle.reason,"tackle interrupted") &&
               tkRecent("front interrupted / officer 0 subject 1 / seen 1 / phases -1.000 0.777 / ") &&
               tkRecent(" ms before finish / last seen 350 ms ago / subject ragdoll 0 fleeing 0 upright") &&
               tkCanRagdoll && tkImpactRagdoll && !tkRagdollOther);
        tkOfficerStopped=false;tkStarts.clear();tkPhase[0]=tkPhase[1]=-1.f;
        expect(clipLoads==clipDrops && !subjectClaimed);
    }
    puts("Tackle Test 7: subject-only ragdoll switches, each restored once only if changed (early exit too); loss lines read IS_PED_RAGDOLL, IS_PED_FLEEING, posture, phases and time left.");

    // 0.7.0 Test 8: placed and started on one tick, never read back. Now stage(): place, a game frame
    // under the guard, both frames read back, bounded correction. Front frame 18 at 1.90 m standing
    // (officer turns 36 deg onto the authored bearing). Simulated frames, not in-game proof.
    {
        const float deg=1.f/57.2957795f;
        const auto tkOldWait=vh::runtime.wait;
        auto tkStanding=[&](ULONGLONG t){
            const bool ok=tkArm({0,1.9f,0,0},3.14159265f+15.8f*deg,t);
            tkSubjectRuns=false;tkFrames=0;
            return ok;
        };
        // Normal: held on the first read-back, one placement, one frame under the guard, then played.
        auto controls=tkControls;
        expect(tkStanding(920000) && tackle.advance(player,civilian,920100)==TR::Running && tackle.step==TS::Tackling &&
               tkStarts.size()==2 && tkControls==controls+12 &&
               tkRecent("staged miss 0.00 m, 1 placements, 1 frames") && !tkRecent("Tackle / staging"));
        tackle.release();tkStarts.clear();
        // Ignored placement: the game never applies the officer's turn. Old: played on the spot.
        // Now: re-placed once, still off, refused before any clip; nothing to cuff.
        tkYawIgnored=99;
        auto before=placements;
        expect(tkStanding(921000) && tackle.advance(player,civilian,921100)==TR::Failed &&
               !strcmp(tackle.reason,"staged layout not held") && tkStarts.empty() && placements==before+4 &&
               tkRecent("staging refused / front / placements 2 frames 2 / ") &&
               tkRecent("ended / staged layout not held / step 6 / no cuffs") && tkCanRagdoll && tkImpactRagdoll);
        // The turn applied late (ignored once): the correction holds, played once.
        tkYawIgnored=1;before=placements;
        expect(tkStanding(922000) && tackle.advance(player,civilian,922100)==TR::Running && tackle.step==TS::Tackling &&
               tkStarts.size()==2 && placements==before+4 && tkRecent("staging corrected / front / placements 2 frames 2") &&
               tkRecent("staged miss 0.00 m, 2 placements, 2 frames") && tkAuthored(tackle.tackleClip,.01f));
        tkYawIgnored=0;tackle.release();tkStarts.clear();
        // Recoverable displacement: residual sprint carries the officer .3 m sideways at 3 m/s for one
        // frame. Waited out under the guard (speed gate), then re-placed on a clear .3 m path.
        tkOfficerSpeed=3.f;
        vh::runtime.wait=[](DWORD){if(++tkFrames==1)officerPosition.x+=.3f;else tkOfficerSpeed=0.f;};
        controls=tkControls;
        expect(tkStanding(923000) && tackle.advance(player,civilian,923100)==TR::Running && tackle.step==TS::Tackling &&
               tkStarts.size()==2 && tkFrames==3 && tkControls==controls+36 &&
               tkRecent("staging corrected / front / placements 2 frames 3") && tkAuthored(tackle.tackleClip,.01f));
        tackle.release();tkStarts.clear();
        // Displaced beyond a safe correction (1.0 m): refused, never dragged back.
        tkOfficerSpeed=3.f;
        vh::runtime.wait=[](DWORD){if(++tkFrames==1)officerPosition.x+=1.f;else tkOfficerSpeed=0.f;};
        before=placements;
        expect(tkStanding(924000) && tackle.advance(player,civilian,924100)==TR::Failed &&
               !strcmp(tackle.reason,"staging displaced beyond correction") && tkStarts.empty() && placements==before+2);
        // Residual speed never settles: bounded at stageFrames, no clip.
        tkOfficerSpeed=3.f;
        vh::runtime.wait=[](DWORD){++tkFrames;officerPosition.x+=.2f;};
        expect(tkStanding(925000) && tackle.advance(player,civilian,925100)==TR::Failed &&
               !strcmp(tackle.reason,"staged layout not held") && tkStarts.empty() && tkFrames==int(Tackle::stageFrames));
        tkOfficerSpeed=-1.f;
        // Lost actor during the staging frame: ended, no clip, no cuffs.
        vh::runtime.wait=[](DWORD){++tkFrames;alive=false;};
        expect(tkStanding(926000) && tackle.advance(player,civilian,926100)==TR::Failed &&
               !strcmp(tackle.reason,"actor lost during staging") && tkStarts.empty() && tackle.step==TS::None);
        vh::runtime.wait=tkOldWait;
        alive=true;subjectClaimed=false;tkCanRagdoll=tkImpactRagdoll=true; // the gone subject could not be restored
        // Path obstruction: a trunk .3 m beside the centre line, 1 m ahead. The .4 m centre ray misses
        // it (old: played); a body-height side ray hits it: every layout refused, nothing placed.
        tkTree=true;tkTreeAt={.3f,.95f,0,0};tkTreeRays=0;
        before=placements;
        expect(tkStanding(927000) && tackle.advance(player,civilian,927100)==TR::Failed &&
               !strcmp(tackle.reason,"no close layout for standing subject") && tkStarts.empty() && placements==before && tkTreeRays>0);
        // The same trunk 1.5 m to the side: clear, played.
        tkTreeAt={1.5f,.95f,0,0};
        expect(tkStanding(928000) && tackle.advance(player,civilian,928100)==TR::Running && tackle.step==TS::Tackling && tkStarts.size()==2);
        tkTree=false;tackle.release();tkStarts.clear();
        expect(clipLoads==clipDrops && !subjectClaimed);
    }
    puts("Tackle Test 8 staging: read back after a guarded frame before play; ignored turn refused, late turn and residual sprint corrected, far displacement, endless speed and lost actor refused with no clip; body-height trunk refused.");

    // Test 9 QA: stage()'s yield is real time; the player may change; aligned but sprinting is not
    // held; a subject loss is read every tick (not every 350 ms) for the one safe restart; the layout
    // line compares with the measured pose at that phase. Simulated, not in-game proof.
    {
        const float deg=1.f/57.2957795f,from18=18.f/99.f;
        const auto tkOldWait=vh::runtime.wait;
        const ULONGLONG remaining=ULONGLONG(3300.f*(1.f-from18));
        auto tkStanding=[&](ULONGLONG t){
            const bool ok=tkArm({0,1.9f,0,0},3.14159265f+15.8f*deg,t);
            tkSubjectRuns=false;tkFrames=0;
            return ok;
        };
        // Aligned at once but still at 6 m/s: 33 ms frames make .20 m of travel, over the tolerance;
        // held only once the guard has stopped the sprint (frame 3). Timings run from after the yield.
        tkClock=0;tkOfficerSpeed=6.f;
        vh::runtime.wait=[](DWORD){tkClock+=33;if(++tkFrames>=3)tkOfficerSpeed=0.f;};
        expect(tkStanding(930000) && tackle.advance(player,civilian,930100)==TR::Running && tackle.step==TS::Tackling &&
               tkFrames==3 && tackle.stagedMs==99 && tackle.startedAt==930199 && tackle.finish==930199+remaining &&
               tackle.checkAt==930199+350 && tkRecent("staging settled / front / placements 1 frames 3 / 99 ms") &&
               tkRecent("staged miss 0.00 m, 1 placements, 3 frames, 99 ms"));
        tackle.release();tkStarts.clear();
        // Never slows: refused at the frame budget, no clip.
        tkOfficerSpeed=6.f;
        vh::runtime.wait=[](DWORD){tkClock+=33;++tkFrames;};
        expect(tkStanding(931000) && tackle.advance(player,civilian,931100)==TR::Failed &&
               !strcmp(tackle.reason,"officer still moving at staging") && tkStarts.empty() && tkFrames==int(Tackle::stageFrames));
        tkOfficerSpeed=-1.f;
        // The player switched character during the yield: nothing played for either ped.
        vh::runtime.wait=[](DWORD){++tkFrames;activePlayer=Ped{31,1};};
        expect(tkStanding(932000) && tackle.advance(player,civilian,932100)==TR::Failed &&
               !strcmp(tackle.reason,"officer changed during staging") && tkStarts.empty());
        activePlayer=player;vh::runtime.wait=tkOldWait;
        // Subject clip lost 120 ms in, officer .30 m on: restarted at once from the same entry (old:
        // nothing until the 350 ms check). Events held on our claimed ambient subject while playing.
        reactionBlocked=false;
        expect(tkStanding(933000) && tackle.advance(player,civilian,933100)==TR::Running && reactionBlocked &&
               tkRecent("events held 1"));
        officerPosition.y+=.3f;secondRole=false;tkPhase[0]=from18+120.f/3300.f;
        expect(tackle.advance(player,civilian,933220)==TR::Running && tackle.resynced && tkStarts.size()==4 &&
               tkStarts[2].from==from18 && tkRecent("subject clip dropped / front / officer 0.218 / 120 ms after start / officer drift 0.30 m") &&
               tkRecent("restarted 1"));
        secondRole=true;tackle.release();tkStarts.clear();tkPhase[0]=tkPhase[1]=-1.f;
        expect(!reactionBlocked);
        // Lost after the officer ran 1.5 m on: never dragged back, ended uncuffed at once.
        expect(tkStanding(934000) && tackle.advance(player,civilian,934100)==TR::Running);
        tkPhase[0]=tkPhase[1]=from18+350.f/3300.f;
        expect(tackle.advance(player,civilian,934450)==TR::Running && tackle.seen);
        officerPosition.y+=1.5f;secondRole=false;tkPhase[0]=.5f;tkPhase[1]=-1.f;
        expect(tackle.advance(player,civilian,935000)==TR::Failed && !strcmp(tackle.reason,"tackle interrupted") && tkStarts.size()==2 &&
               tkRecent("subject clip dropped / front / officer 0.500 / 900 ms after start / officer drift 1.50 m") && tkRecent("restarted 0"));
        secondRole=true;tkStarts.clear();tkPhase[0]=tkPhase[1]=-1.f;
        // The subject's clip ending in the last 350 ms after a near-end confirmation stays the normal
        // handoff (late false-success guard unchanged), not a loss.
        expect(tkStanding(936000) && tackle.advance(player,civilian,936100)==TR::Running);
        const ULONGLONG finishAt=tackle.finish;
        tkPhase[0]=tkPhase[1]=from18+350.f/3300.f;
        expect(tackle.advance(player,civilian,936450)==TR::Running && tackle.seen);
        tkPhase[0]=tkPhase[1]=.9f;
        expect(tackle.advance(player,civilian,finishAt-400)==TR::Running && tackle.lastSeen==finishAt-400);
        tkProne();resistance.forced=60;secondRole=false;tkPhase[0]=.99f;tkPhase[1]=-1.f;
        expect(tackle.advance(player,civilian,finishAt-40)==TR::Running && tackle.step==TS::Cuffing && !tkRecent("subject clip dropped"));
        secondRole=true;tackle.release();tkStarts.clear();tkPhase[0]=tkPhase[1]=-1.f;
        // Layout line: the measured pose at the officer's phase (front frame 20), not the start layout.
        expect(tkStanding(937000) && tackle.advance(player,civilian,937100)==TR::Running);
        tkPhase[0]=tkPhase[1]=20.f/99.f;
        expect(tackle.advance(player,civilian,937450)==TR::Running && tackle.seen &&
               tkRecent("both roles observed / front / officer 0.202 subject 0.202 / subject in officer frame 1.21 1.67 / measured at officer phase 0.93 1.29, off 0.47 m"));
        tackle.release();tkStarts.clear();tkPhase[0]=tkPhase[1]=-1.f;
        // No measured rows (back): stated, no false comparison.
        expect(tkArm({0,2.f,0,0},0,938000) && tackle.advance(player,civilian,938100)==TR::Running && tackle.sector==4);
        expect(tackle.advance(player,civilian,938450)==TR::Running &&
               tkRecent("both roles observed / back / officer -1.000 subject -1.000 / subject in officer frame -0.43 1.64 / no measured layout at this phase"));
        tackle.release();tkStarts.clear();
        expect(clipLoads==clipDrops && !subjectClaimed && !reactionBlocked);
    }
    puts("Tackle Test 9: timings after stage()'s yield, player re-checked, sprint not held when aligned; subject loss read every tick (restart at 120 ms, none after a 1.5 m run, near-end handoff kept); layout line at the measured phase; events held while playing.");

    // Test 10, from the Test 9 field log (02:10:42-02:11:36Z): accepted tackles ended on keypress gates
    // after streaming, 0.81 m fell below the left_45 rows, front subject clips were never seen playing.
    // Simulated geometry, frames and phases, not in-game proof.
    {
        const float deg=1.f/57.2957795f,from18=18.f/99.f;
        const auto tkOldWait=vh::runtime.wait;
        const auto rolls=resistance.rolls;
        auto tkStanding=[&](ULONGLONG t){
            const bool ok=tkArm({0,1.9f,0,0},3.14159265f+15.8f*deg,t);
            tkSubjectRuns=false;tkFrames=0;
            return ok;
        };
        // 02:10:42: the officer stopped running 219 ms after the keypress, already close. Old: "entry
        // lost / officer not running". Now staged and played: the keypress was the consent.
        expect(tkStanding(940000));
        tkOfficerRuns=false;
        expect(tackle.advance(player,civilian,940219)==TR::Running && tackle.step==TS::Tackling && tkStarts.size()==2 &&
               !tkRecent("entry lost"));
        tkOfficerRuns=true;tackle.release();tkStarts.clear();
        // 02:11:10 / :23 / :29: the subject left the officer's 60 deg cone (now 65 deg right) 109 ms in.
        // Old: "not in front". Now front frame 18 is staged with the officer turned onto it.
        expect(tkStanding(941000));
        clipYaw[0]=65.f*deg;
        expect(tackle.advance(player,civilian,941109)==TR::Running && tackle.step==TS::Tackling && tackle.sector==0 &&
               tackle.entryFrom==from18 && tkAuthored(tackle.tackleClip,.01f));
        tackle.release();tkStarts.clear();
        // Still chasing from beyond the entry range (back, 5 m): the chase gates stand.
        expect(tkArm({0,5.f,0,0},0,942000) && tackle.sector==4);
        clipYaw[0]=90.f*deg;
        expect(tackle.advance(player,civilian,942100)==TR::Failed && !strcmp(tackle.reason,"running entry lost") &&
               tkRecent("entry lost / not in front / gap 5.00") && tkStarts.empty());
        // 02:11:29: left_45 at 1.00 m on the keypress (frame 20, 1.37 m, in window), 0.81 m once streamed:
        // 0.56 m off the shortest row. Old: rear full starts only, "no close layout". Now that row,
        // 0.28 m each, from frame 20 of 102.
        {
            const auto& e=Tackle::entries[14];
            const auto mid=Tackle::entryClip(e);
            const float s=.81f/std::hypot(mid.x,mid.y);
            expect(e.sector==7 && e.frame==20 && e.last==102);
            const auto before=placements;
            expect(tkArm({mid.x*s,mid.y*s,0,0},Tackle::turnOf(mid),943000) && tackle.sector==7);
            tkSubjectRuns=false;
            expect(tackle.advance(player,civilian,943100)==TR::Running && tackle.step==TS::Tackling && tackle.sector==7 &&
                   tackle.entryFrom==20.f/102.f && placements==before+2 && tkAuthored(tackle.tackleClip,.01f));
            expect(tkRecent("directional entry / left_45 frame 20 of 102 / measured gap 1.37 / gap 0.81") &&
                   tkRecent("move 0.28 m each"));
            tackle.release();tkStarts.clear();
            // The same with a parked car between them: refused, nothing placed (path checks kept).
            carParked=true;carAt={mid.x*s*.5f,mid.y*s*.5f,0,0};
            const auto blockedAt=placements;
            expect(tkArm({mid.x*s,mid.y*s,0,0},Tackle::turnOf(mid),944000));
            tkSubjectRuns=false;
            expect(tackle.advance(player,civilian,944100)==TR::Failed && !strcmp(tackle.reason,"no close layout for standing subject") &&
                   tkStarts.empty() && placements==blockedAt);
            carParked=false;
        }
        // The subject's task is cleared once before the first placement (as the pair cuffs settle theirs),
        // and its residual run is waited out like the officer's. Old: played on frame 1 at 6 m/s.
        tkClock=0;tkSubjectSpeed=6.f;
        vh::runtime.wait=[](DWORD){tkClock+=33;if(++tkFrames>=2)tkSubjectSpeed=0.f;};
        auto tkClearBaseline=tkClears;
        auto before=placements;
        expect(tkStanding(945000) && tackle.advance(player,civilian,945100)==TR::Running && tackle.step==TS::Tackling &&
               tkClears==tkClearBaseline+1 && tkClearPlaced==before && tkFrames==2 && tackle.subjectCleared &&
               tkRecent("staging settled / front / placements 1 frames 2") && tkRecent("task cleared 1"));
        tackle.release();tkStarts.clear();
        // Never slows: refused at the frame budget, named, no clip.
        tkSubjectSpeed=6.f;
        vh::runtime.wait=[](DWORD){tkClock+=33;++tkFrames;};
        expect(tkStanding(946000) && tackle.advance(player,civilian,946100)==TR::Failed &&
               !strcmp(tackle.reason,"subject still moving at staging") && tkStarts.empty() && tkFrames==int(Tackle::stageFrames));
        tkSubjectSpeed=-1.f;vh::runtime.wait=tkOldWait;
        // A subject making a native arrest is never cleared.
        tkSubjectArresting=true;tkClearBaseline=tkClears;
        expect(tkStanding(947000) && tackle.advance(player,civilian,947100)==TR::Running && tackle.step==TS::Tackling &&
               tkClears==tkClearBaseline && !tackle.subjectCleared);
        tkSubjectArresting=false;tackle.release();tkStarts.clear();
        // 02:10:59 / 02:11:27: the front subject never read playing (first -1) 125 ms in, nor after the
        // one restart. Its task is now cleared before that restart (old: restarted as it was); the second
        // loss ends with no cuffs and no roll.
        tkClearBaseline=tkClears;
        expect(tkStanding(948000) && tackle.advance(player,civilian,948100)==TR::Running && tkClears==tkClearBaseline+1);
        secondRole=false;tkPhase[0]=from18+125.f/3300.f;
        expect(tackle.advance(player,civilian,948225)==TR::Running && tackle.resynced && tkStarts.size()==4 &&
               tkClears==tkClearBaseline+2 && tkRecent("subject first -1 ms") && tkRecent("restart / subject task cleared 1"));
        expect(tackle.advance(player,civilian,948575)==TR::Failed && !strcmp(tackle.reason,"tackle interrupted") &&
               tkStarts.size()==4 && resistance.rolls==rolls);
        secondRole=true;tkStarts.clear();tkPhase[0]=tkPhase[1]=-1.f;
        expect(clipLoads==clipDrops && !subjectClaimed && tkCanRagdoll && tkImpactRagdoll);
    }
    puts("Tackle Test 10: close entry kept after the officer stops or the cone is lost (chase gates kept far out); 0.81 m left_45 from its shortest row, blocked refused; subject task cleared before placing and before the one restart, its run waited out; arresting subject untouched.");

    // Test 11, from the Test 10 notes (13:13-13:17Z). Simulated geometry, frames and phases, not in-game proof.
    {
        const float deg=1.f/57.2957795f,from18=18.f/99.f;
        const auto rolls=resistance.rolls;
        auto tkStanding=[&](ULONGLONG t){
            const bool ok=tkArm({0,1.9f,0,0},3.14159265f+15.8f*deg,t);
            tkSubjectRuns=false;tkFrames=0;
            return ok;
        };
        // Split upright reads: the failing one is named.
        collapsedOnFoot=true;
        expect(Tackle::uprightWhy(civilian) && !strcmp(Tackle::uprightWhy(civilian),"ragdoll"));
        collapsedOnFoot=false;
        expect(!Tackle::uprightWhy(civilian) && !Tackle::uprightWhy(player));
        // Close overrun: the officer ran past and faces away (180 deg) from the standing subject 1.90 m
        // behind. Old: every layout refused on the officer's turn (91-179 deg in Test 10). Now the officer
        // is turned 144 deg onto front frame 18; the subject's limits are unchanged.
        expect(tkStanding(950000));
        clipYaw[0]=3.14159265f;
        expect(tackle.advance(player,civilian,950100)==TR::Running && tackle.step==TS::Tackling && tackle.sector==0 &&
               tackle.entryFrom==from18 && tkAuthored(tackle.tackleClip,.01f) && tkRecent("turn officer 144 subject"));
        tackle.release();tkStarts.clear();
        // "Vehicle on path at 0.0 m": still refused; the line says whether a car is on the mark or beside it.
        carParked=true;carAt={0,0,0,0};
        expect(tkStanding(951000) && tackle.advance(player,civilian,951100)==TR::Failed && tkStarts.empty() &&
               tkRecent("directed front obstruction on path at 0.0 m / within .25 m 1")); // second row: check already spent
        tackle.guard(player); // The attempt is over; the patrol loop's next guard reads its answer.
        expect(tkRecent("obstruction check / start mark / ignoring officer hit / ignoring subject clears 0 / vehicle capsule vehicle"));
        carAt={.8f,0,0,0};
        expect(tkStanding(952000) && tackle.advance(player,civilian,952100)==TR::Failed && tkStarts.empty() &&
               tkRecent("directed front obstruction on path at 0.0 m / within .25 m 0"));
        carParked=false;
        // 13:15:53-style drop on a measured clip: the subject's clip gone 667 ms into a full front start,
        // both off their marks (no mark restart) but on the measured frame-20 layout. The subject's clip
        // resumes from the officer's phase where it stands; nobody moves; the next check reads both in step.
        const auto& row20=Tackle::entries[6];
        expect(row20.sector==0 && row20.frame==20);
        const auto mid20=Tackle::entryClip(row20);
        auto tkFull=[&](ULONGLONG t){
            expect(tkArm({0,5.9f,0,0},3.14159265f,t) && tackle.advance(player,civilian,t+100)==TR::Running &&
                   tackle.step==TS::Tackling && tackle.sector==0 && tackle.entryFrom==0.f);
            officerPosition={};clipYaw[0]=0;followerPosition={mid20.x,mid20.y,0,0};clipYaw[1]=Tackle::turnOf(mid20);
            secondRole=false;tkPhase[0]=20.f/99.f;tkPhase[1]=-1.f;
        };
        const auto placedBefore=placements;
        tkFull(953000);
        expect(tackle.advance(player,civilian,953767)==TR::Running && tackle.resynced && tkStarts.size()==3 &&
               tkStarts[2].ped==civilian.a && tkStarts[2].clip==Tackle::tackles[0].vic && tkStarts[2].from==20.f/99.f &&
               tkStarts[2].hold==1.f && placements==placedBefore+2 && tkRecent("restarted 0") &&
               tkRecent("subject continuation in place / front from 0.2020"));
        secondRole=true;tkPhase[0]=tkPhase[1]=20.f/99.f+350.f/3300.f;
        expect(tackle.advance(player,civilian,954117)==TR::Running && tackle.seen && !tackle.rejoinPending &&
               tkRecent("rejoined pair in step") && resistance.rolls==rolls);
        tackle.release();tkStarts.clear();tkPhase[0]=tkPhase[1]=-1.f;
        // .3 m off the measured layout: refused, ended, nothing replayed.
        tkFull(955000);
        followerPosition.x+=.3f;
        expect(tackle.advance(player,civilian,955767)==TR::Failed && !strcmp(tackle.reason,"tackle interrupted") &&
               tkStarts.size()==2 && tkRecent("subject continuation refused / front from 0.2020") && tkRecent("off the measured layout"));
        secondRole=true;tkStarts.clear();tkPhase[0]=tkPhase[1]=-1.f;
        // Subject down: refused, never a clip onto a ragdoll.
        tkFull(956000);
        collapsedOnFoot=true;
        expect(tackle.advance(player,civilian,956767)==TR::Failed && tkStarts.size()==2 &&
               tkRecent("subject continuation refused") && tkRecent("miss -1.00 m / ragdoll"));
        collapsedOnFoot=false;secondRole=true;tkStarts.clear();tkPhase[0]=tkPhase[1]=-1.f;
        // Continued, then read apart at the next check: ended, no cuffs, no roll.
        tkFull(957000);
        expect(tackle.advance(player,civilian,957767)==TR::Running && tkStarts.size()==3);
        secondRole=true;tkPhase[0]=.308f;tkPhase[1]=.40f;
        expect(tackle.advance(player,civilian,958117)==TR::Failed && !strcmp(tackle.reason,"rejoined roles out of phase") &&
               tkRecent("rejoined pair out of step") && resistance.rolls==rolls);
        tkStarts.clear();tkPhase[0]=tkPhase[1]=-1.f;
        // 13:16:23-style (back): the officer's clip ended at .781 with the subject at .795, both confirmed
        // together: handed over to the settle wait and prone fit; the full prone cuff and its one roll follow.
        expect(tkArm({0,2.f,0,0},0,960000) && tackle.advance(player,civilian,960100)==TR::Running && tackle.sector==4);
        tkPhase[0]=tkPhase[1]=.09f;
        expect(tackle.advance(player,civilian,960450)==TR::Running && tackle.seen);
        tkPhase[0]=.781f;tkPhase[1]=.795f;
        expect(tackle.advance(player,civilian,963150)==TR::Running);
        tkOfficerStopped=true;
        expect(tackle.advance(player,civilian,963500)==TR::Running && tackle.step==TS::Tackling && tackle.earlyEnd &&
               tkRecent("back officer clip ended early / last officer 0.781 subject 0.795 / 500 ms before finish / handoff") &&
               tkRecent("handoff waits / officer 0.781 subject 0.795"));
        tkPhase[1]=.99f;tkProne();resistance.forced=60;
        expect(tackle.advance(player,civilian,964000)==TR::Running && tackle.step==TS::Cuffing && resistance.rolls==rolls+1 &&
               tkPair(2,Tackle::proneDict,Tackle::cuffs[1],.125f));
        tkOfficerStopped=false;tackle.release();tkStarts.clear();tkPhase[0]=tkPhase[1]=-1.f;
        // The same loss with the officer only at .55: an interruption, as before.
        expect(tkArm({0,2.f,0,0},0,966000) && tackle.advance(player,civilian,966100)==TR::Running);
        tkPhase[0]=tkPhase[1]=.09f;
        expect(tackle.advance(player,civilian,966450)==TR::Running && tackle.seen);
        tkPhase[0]=.55f;tkPhase[1]=.795f;
        expect(tackle.advance(player,civilian,969150)==TR::Running);
        tkOfficerStopped=true;
        expect(tackle.advance(player,civilian,969500)==TR::Failed && !strcmp(tackle.reason,"tackle interrupted") &&
               !tkRecent("ended early") && resistance.rolls==rolls+1);
        tkOfficerStopped=false;tkStarts.clear();tkPhase[0]=tkPhase[1]=-1.f;
        // 13:16:08-style: after the bridge the officer's V4 clip is gone, the subject's playing. Once, the
        // officer's role replays from the subject's phase, verified in step; completion is logged as such.
        auto tkToEscape=[&](ULONGLONG t){
            expect(tkArm({0,2.f,0,0},0,t) && tackle.advance(player,civilian,t+100)==TR::Running && tackle.step==TS::Tackling);
            expect(tackle.advance(player,civilian,t+450)==TR::Running && tackle.advance(player,civilian,t+3700)==TR::Running);
            tkProne();resistance.forced=0;
            expect(tackle.advance(player,civilian,t+4000)==TR::Running && tackle.step==TS::Cuffing && tackle.resists);
            expect(tackle.advance(player,civilian,t+4350)==TR::Running && tackle.seen);
            tkPhase[0]=tkPhase[1]=.5f;
            expect(tackle.advance(player,civilian,t+4400)==TR::Running && tackle.step==TS::Bridging);
            tkPhase[0]=.12f;tkPhase[1]=.125f;
            expect(tackle.advance(player,civilian,t+4800)==TR::Running && tackle.step==TS::Escaping && tkStarts.size()==6);
        };
        auto r0=resistance.rolls;
        const auto writes=restraintWrites;
        tkToEscape(970000);
        tkOfficerProneStopped=true;tkPhase[1]=.16f;
        expect(tackle.advance(player,civilian,975222)==TR::Running && tackle.reacquired && tkStarts.size()==7 &&
               tkStarts[6].ped==player.a && tkStarts[6].clip==Tackle::escape.att && tkStarts[6].from==.16f && tkStarts[6].hold==1.f &&
               tkRecent("breakout officer clip lost") && tkRecent("reacquired from subject phase"));
        expect(tackle.finish==975222+ULONGLONG(4533.f*(1.f-.16f)));
        tkOfficerProneStopped=false;tkPhase[0]=tkPhase[1]=.24f;
        expect(tackle.advance(player,civilian,975572)==TR::Running && tackle.seen && tkRecent("rejoined pair in step"));
        expect(tackle.advance(player,civilian,tackle.finish-300)==TR::Running);
        expect(tackle.advance(player,civilian,tackle.finish)==TR::Escaped && !strcmp(tackle.reason,"breakout completed") &&
               restraintWrites==writes && resistance.rolls==r0+1);
        tkStarts.clear();tkPhase[0]=tkPhase[1]=-1.f;
        // Roots apart: not reacquired, ended as an interrupted breakout; still one roll, no cuffs.
        r0=resistance.rolls;
        tkToEscape(980000);
        tkOfficerProneStopped=true;tkPhase[1]=.16f;officerPosition={0,-2.f,0,0};
        expect(tackle.advance(player,civilian,985222)==TR::Escaped && !strcmp(tackle.reason,"roots apart") && tkStarts.size()==6 &&
               tkRecent("not reacquired / roots apart") && resistance.rolls==r0+1 && restraintWrites==writes);
        expect(tkRecent("breakout evidence / ms after the cut, -1 never / officer ragdoll -1 / officer clip lost 822 / ended 822"));
        tkOfficerProneStopped=false;tkStarts.clear();tkPhase[0]=tkPhase[1]=-1.f;
        // R11 18:02:31: the officer down before their clip went. The log now gives the order; the result is unchanged.
        tkToEscape(980000);
        tkOfficerDown=true;
        expect(tackle.advance(player,civilian,984850)==TR::Running);
        tkOfficerProneStopped=true;tkPhase[1]=.16f;officerPosition={0,-2.f,0,0};
        expect(tackle.advance(player,civilian,984882)==TR::Escaped && restraintWrites==writes &&
               tkRecent("officer ragdoll 450 / officer clip lost 482 / ended 482"));
        tkOfficerDown=tkOfficerProneStopped=false;tkStarts.clear();tkPhase[0]=tkPhase[1]=-1.f;
        // Follow-up, 13:16:08 exactly: the first Bridging-end tick (+422 ms since the cut, no read between)
        // already has the officer's V4 stopped and the subject's playing at .160. Old: "bridge roles not
        // playing". Now the same one-shot reacquire, then Escaping, verified in step, completion named.
        auto tkToBridge=[&](ULONGLONG t){
            expect(tkArm({0,2.f,0,0},0,t) && tackle.advance(player,civilian,t+100)==TR::Running && tackle.step==TS::Tackling);
            expect(tackle.advance(player,civilian,t+450)==TR::Running && tackle.advance(player,civilian,t+3700)==TR::Running);
            tkProne();resistance.forced=0;
            expect(tackle.advance(player,civilian,t+4000)==TR::Running && tackle.step==TS::Cuffing && tackle.resists);
            expect(tackle.advance(player,civilian,t+4350)==TR::Running && tackle.seen);
            tkPhase[0]=tkPhase[1]=.5f;
            expect(tackle.advance(player,civilian,t+4400)==TR::Running && tackle.step==TS::Bridging && tkStarts.size()==6);
        };
        r0=resistance.rolls;
        tkToBridge(986000);
        tkOfficerProneStopped=true;tkPhase[1]=.160f;
        expect(tackle.advance(player,civilian,990822)==TR::Running && tackle.step==TS::Escaping && tackle.reacquired &&
               tkStarts.size()==7 && tkStarts[6].ped==player.a && tkStarts[6].clip==Tackle::escape.att &&
               tkStarts[6].from==.160f && tkStarts[6].hold==1.f && tkRecent("reacquired from subject phase") &&
               !tkRecent("bridge roles not playing"));
        expect(tackle.finish==990822+ULONGLONG(4533.f*(1.f-.160f)));
        tkOfficerProneStopped=false;tkPhase[0]=tkPhase[1]=.24f;
        expect(tackle.advance(player,civilian,991172)==TR::Running && tackle.seen && tkRecent("rejoined pair in step"));
        expect(tackle.advance(player,civilian,tackle.finish-300)==TR::Running);
        expect(tackle.advance(player,civilian,tackle.finish)==TR::Escaped && !strcmp(tackle.reason,"breakout completed") &&
               restraintWrites==writes && resistance.rolls==r0+1);
        tkStarts.clear();tkPhase[0]=tkPhase[1]=-1.f;
        // Unsafe at that tick (roots 2 m apart): no recovery, an interrupted breakout, one roll, no cuffs.
        r0=resistance.rolls;
        tkToBridge(996000);
        tkOfficerProneStopped=true;tkPhase[1]=.160f;officerPosition={0,-2.f,0,0};
        expect(tackle.advance(player,civilian,1000822)==TR::Escaped && !strcmp(tackle.reason,"roots apart") && tkStarts.size()==6 &&
               tkRecent("not reacquired / roots apart") && resistance.rolls==r0+1 && restraintWrites==writes);
        tkOfficerProneStopped=false;tkStarts.clear();tkPhase[0]=tkPhase[1]=-1.f;
        // Follow-up, 13:15:53 exactly: left_45 from frame 20 (0.81 m), the subject's clip gone 297 ms in, officer
        // .281, subject last .271, both moved off their marks. Measured frames 28-29 (continuation-only rows):
        // subject in the officer's frame and the officer in the subject's frame both on them: resumed in place.
        {
            const auto& e=Tackle::entries[14];
            const auto mid=Tackle::entryClip(e);
            const float s=.81f/std::hypot(mid.x,mid.y);
            const float w=.281f*102.f-28.f; // independent of authoredAt(): the supplied OH_Mover rows
            const float ex=-.222426f+w*(-.254357f+.222426f),ey=.286382f+w*(.269418f-.286382f);
            const float vx=-.328967f+w*(-.302584f+.328967f),vy=-.152452f+w*(-.213995f+.152452f);
            const float onYaw=std::atan2(-ey,-ex)-std::atan2(vy,vx);
            const auto leftRolls=resistance.rolls;
            const auto leftFrameCheck=tkFrame({ex,ey,0,0},onYaw,{});
            expect(std::hypot(leftFrameCheck.x-vx,leftFrameCheck.y-vy)<.001f);
            auto tkLeft45=[&](ULONGLONG t,Vector3 at,float yaw){
                expect(tkArm({mid.x*s,mid.y*s,0,0},Tackle::turnOf(mid),t));
                tkSubjectRuns=false;
                expect(tackle.advance(player,civilian,t+100)==TR::Running && tackle.step==TS::Tackling && tackle.sector==7 &&
                       tackle.entryFrom==20.f/102.f && tkStarts.size()==2);
                officerPosition={};clipYaw[0]=0;followerPosition=at;clipYaw[1]=yaw;
                secondRole=false;tkPhase[0]=.281f;tkPhase[1]=.271f;
            };
            tkLeft45(1001000,{ex,ey,0,0},onYaw);
            expect(tackle.advance(player,civilian,1001397)==TR::Running && tackle.resynced && tkStarts.size()==3 &&
                   tkStarts[2].ped==civilian.a && tkStarts[2].clip==Tackle::tackles[7].vic && tkStarts[2].from==.281f &&
                   tkStarts[2].hold==1.f && tkRecent("subject continuation in place / left_45 from 0.2810"));
            secondRole=true;tkPhase[0]=tkPhase[1]=.281f+350.f/3400.f;
            expect(tackle.advance(player,civilian,1001747)==TR::Running && tackle.seen && !tackle.rejoinPending &&
                   tkRecent("rejoined pair in step") && resistance.rolls==leftRolls);
            tackle.release();tkStarts.clear();tkPhase[0]=tkPhase[1]=-1.f;
            // Subject on the measured spot but turned 40 deg: the officer-in-subject read is ~.25 m off. Refused.
            tkLeft45(1003000,{ex,ey,0,0},onYaw+40.f*deg);
            expect(tackle.advance(player,civilian,1003397)==TR::Failed && !strcmp(tackle.reason,"tackle interrupted") &&
                   tkStarts.size()==2 && tkRecent("subject continuation refused / left_45 from 0.2810") && tkRecent("off the measured layout"));
            secondRole=true;tkStarts.clear();tkPhase[0]=tkPhase[1]=-1.f;
            // Off the marks by .3 m: refused, nothing replayed.
            tkLeft45(1005000,{ex+.3f,ey,0,0},onYaw);
            expect(tackle.advance(player,civilian,1005397)==TR::Failed && tkStarts.size()==2 && tkRecent("off the measured layout"));
            secondRole=true;tkStarts.clear();tkPhase[0]=tkPhase[1]=-1.f;
        }
        // The officer may turn any amount only in close placement (<= 2.45 m). Facing away 3.0 m from a
        // standing subject: front frame 14 would need ~150 deg, so it is refused, nothing placed.
        {
            const auto placedAt=placements;
            expect(tkArm({0,3.f,0,0},3.14159265f+15.8f*deg,1007000));
            tkSubjectRuns=false;tkFrames=0;clipYaw[0]=3.14159265f;
            expect(tackle.advance(player,civilian,1007100)==TR::Failed && tkStarts.empty() && placements==placedAt &&
                   tkRecent("close staging unavailable / gap 3.00") && tkRecent("directed front turn officer"));
        }
        expect(clipLoads==clipDrops && !subjectClaimed);
    }
    puts("Tackle Test 11: officer turned onto a close layout after an overrun; car-at-mark refusals say on or beside; measured continuation in place (refused off layout, down, or out of step); officer loss past .6 handed over, earlier interrupted; V4 officer reacquired once in step, or refused apart; completion named.");

    puts("Tackle Test 6 replays: stalled handoff taken over, advancing role waited, 1.16 m prone fit corrected and blocked slide refused, 2.69 m refused, cuff completes only when settled, V4 bridge not restarted, live sector, ambient stop before staging.");

    // R9: standing subject at .73 m, officer 125 deg left of their front (backleft: no measured rows). Only the
    // back full start is in the close window (1.70 m, .48 m each). Simulated geometry, not in-game proof.
    {
        const float deg=1.f/57.2957795f;
        auto tkRear=[&](ULONGLONG t,Vector3 tkCarAt){
            carParked=true;carAt=tkCarAt;
            expect(tkArm({0,.73f,0,0},3.14159265f-125.f*deg,t) && tackle.sector==5);
            tkSubjectRuns=false;
            return tackle.advance(player,civilian,t+100);
        };
        // No car near: the back start is still preferred, no alternate.
        expect(tkRear(1380000,{9.f,9.f,0,0})==TR::Running && tackle.step==TS::Tackling && tackle.sector==4 &&
               tackle.entryFrom==0.f && !tkRecent("measured alternate"));
        tackle.release();tkStarts.clear();
        // Car 1.39 m past the back start's landing (needs 1.5 here), 1.63 m past that of left frame 22 (1.21 m,
        // .24 m each, subject turns 60 deg): the shorter layout is clear and starts on both roles from its row.
        auto placed=placements;
        expect(tkRear(1382000,{0,2.6f,0,0})==TR::Running && tackle.step==TS::Tackling && tackle.sector==6 &&
               tackle.entryFrom==22.f/121.f && placements==placed+2);
        expect(tkRecent("using left / subject still 1 / measured alternate") &&
               tkRecent("directional entry / left frame 22 of 121 / measured gap 1.21 / gap 0.73"));
        expect(tkPair(0,Tackle::runDict,Tackle::tackles[6],.125f) && tkStarts[0].from==22.f/121.f &&
               tkStarts[1].from==22.f/121.f && tkAuthored(tackle.tackleClip,.01f));
        tackle.release();tkStarts.clear();
        // The logged R9 refusal: 1.1 m along the back start is .08 m short of the subject, so that car is beside
        // them and on the alternate's path too. Refused with both reasons, nothing placed.
        placed=placements;
        expect(tkRear(1384000,{0,1.1f,0,0})==TR::Failed && !strcmp(tackle.reason,"no close layout for standing subject") &&
               tkStarts.empty() && placements==placed);
        expect(tkRecent("last vehicle on path at 1.1 m") && tkRecent("alternate left obstruction on path at 0.4 m"));
        carParked=false;
        expect(clipLoads==clipDrops && !subjectClaimed);
    }
    puts("Tackle R9 close staging: rear start preferred; a clear measured alternate starts for a standing subject; a car beside them refuses both.");

    // R11: the vehicle-only occupied query answered by a person. Simulated leak, not proof of what the game does.
    {
        const float deg=1.f/57.2957795f;
        const auto writes=restraintWrites;
        // Tackle done, then the 1.16 m prone handoff: .324 m per role, subject from (.72,.90) to about (.52,.65).
        auto tkHandoff=[&](ULONGLONG t){
            expect(tkArm({0,2.f,0,0},0,t) && tackle.advance(player,civilian,t+100)==TR::Running);
            expect(tackle.advance(player,civilian,t+450)==TR::Running && tackle.advance(player,civilian,t+3700)==TR::Running);
            officerPosition={};clipYaw[0]=0;followerPosition={.72f,.90f,0,0};clipYaw[1]=-42.2f*deg;
            tkCapsules=0;resistance.forced=60;
        };
        auto tkClear=[&]{
            tkLeak=0.f;tkLeakOther=tkLeakAll=tkCapsuleCar=tkTree=carParked=tkCarListed=tkListBroken=tkNoHandle=false;
            tkCapsuleState=2;tkRayWait=tkAnswer=tkFloor=0;tkRays.clear();obstructionProbe=ObstructionProbe{};
            custodyRoster={};bystanderAt={};resistance.forced.reset();tackle.release();tkStarts.clear();
        };
        // The handoff's ticks, 16 ms apart, until it ends or cuffs: how many it took.
        auto tkTicks=[&](ULONGLONG t,TR& result){
            for(int n=1;n<=20;++n){
                result=tackle.advance(player,civilian,t+4000+16*ULONGLONG(n-1));
                if(result!=TR::Running || tackle.step==TS::Cuffing)return n;
            }
            return 0;
        };
        TR ended=TR::Running;
        // Nothing answers: no extra query at all.
        tkHandoff(2000000);
        expect(tackle.advance(player,civilian,2004000)==TR::Running && tackle.step==TS::Cuffing && !tkCapsules);
        tkClear();
        // RED on R10 ("slide blocked / vehicle on path at 0.0 m"): only the subject, on their own spot, answers.
        // RED on R11: the handle was read in its launching tick only, always pending in game (19 of 19), then dropped.
        // The same handle is read on the next tick; nothing is placed or rolled before its answer.
        tkHandoff(2010000);tkLeak=.2f;
        const auto slid=placements;
        const auto slidRolls=resistance.rolls;
        expect(tackle.advance(player,civilian,2014000)==TR::Running && tackle.step==TS::Tackling && tkCapsules==2 &&
               placements==slid && resistance.rolls==slidRolls && tkStarts.size()==2);
        expect(tackle.advance(player,civilian,2014016)==TR::Running && tackle.step==TS::Cuffing && tkCapsules==2 &&
               placements==slid+2 && resistance.rolls==slidRolls+1 && tkAuthored(Tackle::cuffs[1],.01f));
        expect(tkRecent("obstruction check / subject's own start / ignoring officer hit / ignoring subject clears 1 / vehicle capsule clear / people capsule subject") &&
               tkRecent("slide hit only the subject"));
        tkClear();
        // Two pending reads, and the slide's end sample hit as well: both asked at once, still one placement, one roll.
        tkHandoff(2015000);tkLeak=.5f;tkRayWait=2;
        const auto bothAt=placements;
        const auto bothRolls=resistance.rolls;
        expect(tkTicks(2015000,ended)==4 && ended==TR::Running && tackle.step==TS::Cuffing && tkCapsules==4 &&
               placements==bothAt+2 && resistance.rolls==bothRolls+1 && tkStarts.size()==4);
        tkClear();
        // Anything short of that proof, or anything else on the way, still refuses. Nothing placed, no roll.
        // ticks: a measured car, a wall and a missing handle need no wait; an unanswered one ends after 6 reads.
        struct TkKept { const char* why; const char* evidence; int ticks; void (*arm)(); };
        const TkKept kept[]{
            {"obstruction on path at 0.0 m","vehicle capsule expired / people capsule expired",7,[]{tkCapsuleState=1;}},
            {"obstruction on path at 0.0 m","vehicle capsule unread / people capsule unread",2,[]{tkCapsuleState=0;}},
            {"obstruction on path at 0.0 m","vehicle capsule unread / people capsule unread",1,[]{tkNoHandle=true;}},
            // Still hit with the subject ignored, the officer 1.15 m away: something else is there.
            {"obstruction on path at 0.0 m","clears 0 / vehicle capsule clear / people capsule subject",2,[]{tkLeakOther=true;}},
            {"obstruction on path at 0.0 m","vehicle capsule vehicle",2,[]{tkCapsuleCar=true;}},
            {"obstruction on path at 0.0 m","people capsule other entity",2,[]{tkAnswer=1;}},
            {"obstruction on path at 0.0 m","people capsule hit without entity",2,[]{tkAnswer=2;}},
            {"obstruction on path at 0.0 m","people capsule clear",2,[]{tkAnswer=3;}},
            {"obstruction on path at 0.0 m","nearest vehicle box -1.00 m",2,[]{tkListBroken=true;}},
            {"vehicle on path at 0.0 m","slide blocked",1,[]{carParked=true;carAt={1.3f,1.6f,0,0};}},
            {"vehicle on path at 0.0 m","slide blocked",1,[]{tkCarListed=true;carAt={1.3f,1.6f,0,0};}},
            {"bystander on path","slide hit only the subject",2,[]{
                custodyRoster={0,0,1,0,0,unitDriver.a,unitDriver.b,0,0};bystanderAt={.832f,.402f,0,0};}},
            {"wall on path","slide blocked",1,[]{tkTree=true;tkTreeAt={.62f,.77f,0,0};}}};
        ULONGLONG at=2020000;
        for(const auto& k:kept){
            tkHandoff(at);tkLeak=.2f;k.arm();
            const auto placed=placements;
            const auto rolled=resistance.rolls;
            expect(tkTicks(at,ended)==k.ticks && ended==TR::Failed && !strcmp(tackle.reason,"prone layout blocked"));
            expect(placements==placed && tkStarts.size()==2 && resistance.rolls==rolled);
            expect(tkRecent((std::string("slide blocked / ")+k.why).c_str()) && tkRecent(k.evidence));
            tkClear();at+=10000;
        }
        // The officer moved while it was pending: that answer is about another layout, refused.
        tkHandoff(at);tkLeak=.2f;
        auto held=placements;
        expect(tackle.advance(player,civilian,at+4000)==TR::Running && tkCapsules==2);
        officerPosition={0,-.1f,0,0};
        expect(tackle.advance(player,civilian,at+4016)==TR::Failed && !strcmp(tackle.reason,"prone layout blocked") && placements==held);
        tkClear();at+=10000;
        // The subject moved: their new spot gets its own question, the old answer is not used for it.
        tkHandoff(at);tkLeak=.2f;
        expect(tackle.advance(player,civilian,at+4000)==TR::Running && tkCapsules==2);
        followerPosition={.72f,1.f,0,0};
        expect(tackle.advance(player,civilian,at+4016)==TR::Running && tackle.step==TS::Tackling && tkCapsules==4);
        expect(tackle.advance(player,civilian,at+4032)==TR::Running && tackle.step==TS::Cuffing && tkCapsules==4);
        tkClear();at+=10000;
        // Released, or the subject grappled, while an answer is due: nothing placed, and the next attempt inherits none.
        for(bool grabbed:{false,true}){
            tkHandoff(at);tkLeak=.2f;tkRayWait=3;
            held=placements;
            const auto rolled=resistance.rolls;
            expect(tackle.advance(player,civilian,at+4000)==TR::Running && tackle.step==TS::Tackling && tkCapsules==2);
            if(grabbed){
                subjectHeld=true;
                expect(tackle.advance(player,civilian,at+4016)==TR::Failed && !strcmp(tackle.reason,"native interaction"));
                subjectHeld=false;
            }else tackle.release();
            expect(tackle.step==TS::None && !tackle.handoff && !tackle.probeWait && !tackle.slideProbes[0].since);
            expect(placements==held && resistance.rolls==rolled && clipLoads==clipDrops && !subjectClaimed);
            tkClear();at+=10000;
            tkHandoff(at);
            expect(tkTicks(at,ended)==1 && ended==TR::Running && tackle.step==TS::Cuffing && !tkCapsules);
            tkClear();at+=10000;
        }
        // R11 18:05:14: mirrored handoff, subject at .12 -.59, authored relative heading. The officer's own spot and
        // both new marks lie within reach of the subject; ignoring the subject still hits (the officer is there).
        // RED on R11: "realign refused / vehicle on path at 0.0 m". Both roles asked in turn, then one cuff pair.
        auto tkMirrored=[&](ULONGLONG t){
            tkHandoff(t);
            followerPosition={.12f,-.59f,0,0};clipYaw[1]=-42.f*deg;tkLeak=.7f;tkLeakOther=true;
        };
        tkMirrored(at);
        held=placements;
        const auto mirroredRolls=resistance.rolls;
        expect(tackle.advance(player,civilian,at+4000)==TR::Running && tackle.step==TS::Tackling && tkCapsules==4);
        expect(tackle.advance(player,civilian,at+4016)==TR::Running && tackle.step==TS::Tackling && tkCapsules==8 && placements==held);
        expect(tkRecent("officer's own start / ignoring officer hit / ignoring subject clears 0 / vehicle capsule clear / people capsule subject"));
        expect(tackle.advance(player,civilian,at+4032)==TR::Running && tackle.step==TS::Cuffing && tkCapsules==8 &&
               placements==held+2 && resistance.rolls==mirroredRolls+1 && tkAuthored(Tackle::cuffs[1],.01f));
        expect(tkRecent("prone fit refused / mirrored handoff realigned"));
        tkClear();at+=10000;
        // The same pair with a car's box .4 m from the officer's spot: refused in that tick.
        tkMirrored(at);tkCarListed=true;carAt={0,.9f,0,0};
        held=placements;
        expect(tkTicks(at,ended)==1 && ended==TR::Failed && !strcmp(tackle.reason,"prone handoff mirrored") && placements==held &&
               tkRecent("realign refused / vehicle on path at 0.0 m"));
        tkClear();at+=10000;

        // Entry: a car across several layouts is identified once, not once per layout. Refused in that tick; the
        // answer is read and logged by the patrol loop's guard afterwards.
        carParked=true;carAt={0,1.1f,0,0};tkCapsules=0;
        expect(tkArm({0,.73f,0,0},3.14159265f-125.f*deg,at));
        tkSubjectRuns=false;
        expect(tackle.advance(player,civilian,at+100)==TR::Failed && tkCapsules==2 && obstructionProbe.pending());
        tackle.guard(player);
        expect(!obstructionProbe.pending() && tkRecent("vehicle capsule vehicle"));
        tkClear();at+=10000;
        // R19: RED on R12 ("no close layout for standing subject", 42 of 60 failures). The query answers everywhere
        // with no car near: the entry goes on in the same tick, without a capsule. Said once.
        tkLeakAll=true;tkCapsules=0;
        held=placements;
        expect(tkArm({0,2.f,0,0},0,at) && tackle.advance(player,civilian,at+100)==TR::Running && tackle.step==TS::Tackling &&
               placements==held+2 && !tkCapsules && tkRecent("entry sample answered with no car within 0.45 m"));
        tkClear();at+=10000;
        // The same answer with a listed car on the officer's mark, at the landing, a wall or a bystander: refused.
        struct TkReal { const char* why; void (*arm)(); };
        const TkReal real[]{
            {"vehicle on path at 0.0 m",[]{tkCarListed=true;carAt={0,-.6f,0,0};}},
            {"vehicle at landing",[]{tkCarListed=true;carAt={0,3.2f,0,0};}},
            {"wall on path",[]{tkTree=true;tkTreeAt={0,1.f,0,0};}},
            {"bystander on path",[]{custodyRoster={0,0,1,0,0,unitDriver.a,unitDriver.b,0,0};bystanderAt={.2f,1.f,0,0};}}};
        for(const auto& r:real){
            expect(tkArm({0,2.f,0,0},0,at));
            tkLeakAll=true;r.arm();held=placements;
            expect(tackle.advance(player,civilian,at+100)==TR::Failed && placements==held && tkStarts.empty() && tkRecent(r.why));
            tkClear();at+=10000;
        }
        // Unreadable cars prove nothing: refused as before; an unanswered handle is given up after 6 reads.
        tkLeakAll=true;tkListBroken=true;tkCapsuleState=1;tkCapsules=0;
        held=placements;
        expect(tkArm({0,2.f,0,0},0,at) && tackle.advance(player,civilian,at+100)==TR::Failed && placements==held &&
               !strcmp(tackle.reason,"unsafe tackle layout") && tkRecent("layout rejected / back / obstruction on path") && tkCapsules==2);
        for(int n=0;n<5;++n)tackle.guard(player);
        expect(obstructionProbe.pending());
        tackle.guard(player);
        expect(!obstructionProbe.pending() && tkRecent("Tackle / obstruction check / start mark") &&
               tkRecent("vehicle capsule expired / people capsule expired"));
        tkClear();at+=10000;

        // R11 ambient waits: a scenario alone stops the wait once the keypress sector is about to run out (back
        // 1.70 m span: 1.45 m; front: shortest row 1.09 m, so 1.59 m) and only on an approach that passes now.
        auto tkAmbient=[&](float gap,float yaw,bool item){
            tkScene=true;tkLeaving=false;
            expect(tkArm({0,5.f,0,0},yaw,at));
            tkItem=item;followerPosition={0,gap,0,0};
            const bool running=tackle.advance(player,civilian,at+100)==TR::Running;
            return running && tackle.step==TS::Tackling;
        };
        auto tkAmbientDone=[&]{tkItem=tkScene=tkLeaving=false;tkClear();at+=10000;};
        expect(tkAmbient(1.4f,0,false) && tkRecent("still active / staged before the overrun / gap 1.40") && tkAuthored(Tackle::tackles[4],.01f));
        tkAmbientDone();
        expect(tkAmbient(1.55f,3.14159265f,false) && tackle.sector==0 && tackle.entryFrom==20.f/99.f);
        tkAmbientDone();
        expect(!tkAmbient(1.5f,0,false) && tackle.step==TS::Loading); // farther: waits as before
        tkAmbientDone();
        expect(!tkAmbient(1.4f,0,true) && tackle.step==TS::Loading);  // an item interaction: waits as before
        tkAmbientDone();
        custodyRoster={0,0,1,0,0,unitDriver.a,unitDriver.b,0,0};bystanderAt={.2f,.7f,0,0};
        expect(!tkAmbient(1.4f,0,false) && tackle.step==TS::Loading && tkStarts.empty()); // blocked: waits as before
        tkAmbientDone();

        // "no floor" still refuses; one line now says which source refused it.
        const char* const floors[]{"ground miss / ray not launched","ground -0.90 m normal 0.50 / ray not launched","ground miss / ray pending"};
        for(int n=1;n<=3;++n){
            tkFloor=n;held=placements;
            expect(tkArm({0,2.f,0,0},0,at) && tackle.advance(player,civilian,at+100)==TR::Failed && placements==held &&
                   tkRecent("layout rejected / back / no floor") && tkRecent("no floor / current mark") && tkRecent(floors[n-1]));
            tkClear();at+=10000;
        }
        expect(restraintWrites==writes && clipLoads==clipDrops && !subjectClaimed);

        // Standing pair, R10: every path refused as "vehicle". Still refused; one check says whether that is proven.
        const auto oldDeadline=deadline,oldCuffAfter=cuffAfter;
        for(bool realCar:{false,true}){
            officerPosition={};followerPosition={0,.76f,0,0};clipYaw[0]=clipYaw[1]=0;
            deadline=64000;cuffAfter=57000;tkCapsules=0;
            tkLeakAll=!realCar;carParked=realCar;carAt={.1f,.38f,0,0};
            const auto placed=placements;
            expect(custodyClips.queue(player,civilian,CustodyClips::pair,50000));
            expect(!custodyClips.advanceArrest(player,civilian,50100) && !custodyClips.dict && cuffAfter==50100);
            expect(placements==placed && tkStarts.empty() && tkCapsules==2);
            expect(tkRecent(realCar?"/ vehicle identity box contact":"/ layouts 13 / vehicle identity unconfirmed"));
            tackle.guard(player);
            expect(tkRecent(realCar?"clears 0 / vehicle capsule vehicle":"clears 0 / vehicle capsule clear"));
            tkClear();
        }
        deadline=oldDeadline;cuffAfter=oldCuffAfter;
        expect(clipLoads==clipDrops && !subjectClaimed);
    }
    puts("R12 obstruction identity: handoff slide samples passed only on their own completed proof, read on later ticks (18:05:14 replay); expired, invalid, unread, shared, vehicle, other or unknown hit, moved officer, person and wall refused; cancelled waits leave nothing; entry and standing pair diagnostic only; ambient overrun staged in time; floor refusal explained.");

    // Test 11: the officer stood frozen through the prone cuff's tail. In step and not resisting, the
    // officer's clip stops once 2 s before finish and controls return; the subject finishes and the cuff
    // result comes at finish as before. Anything unverified keeps the full-length path.
    {
        const auto writes=restraintWrites;
        // Tackle, held prone layout, confirmed non-resisting cuff k (0 v1, 1 v2). Returns its finish.
        auto tkTail=[&](ULONGLONG t,unsigned k){
            tackle.cuff=k;
            expect(tkArm({0,2.f,0,0},0,t) && tackle.advance(player,civilian,t+100)==TR::Running && tackle.step==TS::Tackling);
            expect(tackle.advance(player,civilian,t+450)==TR::Running && tackle.advance(player,civilian,t+3700)==TR::Running);
            tkProne();resistance.forced=60;
            expect(tackle.advance(player,civilian,t+4000)==TR::Running && tackle.step==TS::Cuffing && !tackle.resists);
            expect(tackle.advance(player,civilian,t+4350)==TR::Running && tackle.seen && tackle.finish==t+4000+ULONGLONG(Tackle::cuffs[k].ms));
            return tackle.finish;
        };
        auto tkClean=[&]{tkOfficerProneStopped=false;secondRole=true;tackle.release();tkStarts.clear();tkPhase[0]=tkPhase[1]=-1.f;};
        // V2: at 2.2 s nothing; at exactly 2 s, in step at .8235: the officer's clip stopped once, no award.
        {
            const auto rolls=resistance.rolls;
            const auto f=tkTail(1100000,1);
            const auto stops=tkStops;
            tkPhase[0]=tkPhase[1]=.80f;
            expect(tackle.advance(player,civilian,f-2200)==TR::Running && !tackle.officerFreed && tkStops==stops);
            tkPhase[0]=tkPhase[1]=1.f-2000.f/11333.f;
            expect(tackle.advance(player,civilian,f-2000)==TR::Running && tackle.officerFreed && tackle.step==TS::Cuffing && tkStops==stops+1 &&
                   tkRecent("prone cuff officer released / prone_arrest_v2 / officer 0.8235 subject 0.8235 / 2000 ms before finish"));
            // Movement back; the pair still skips each other's capsule.
            const auto controls=tkControls;
            const auto frames=noCollisionFrames;
            tackle.guard(player);
            expect(tkControls==controls && noCollisionFrames==frames+1);
            // The officer walks 3 m off: no drift end; the subject plays on; still no cuffs before finish.
            tkOfficerProneStopped=true;officerPosition={0,-3.f,0,0};tkPhase[1]=.90f;
            expect(tackle.advance(player,civilian,f-1000)==TR::Running && tackle.step==TS::Cuffing);
            tkPhase[1]=.99f;
            expect(tackle.advance(player,civilian,f-1)==TR::Running && tackle.step==TS::Cuffing);
            // At finish as before; the officer's clip is not stopped again, the subject's left to end.
            expect(tackle.advance(player,civilian,f)==TR::Cuffed && tkStops==stops+1 && resistance.rolls==rolls+1);
            tkClean();
        }
        // V1 (trim .8365, one check of lag allowed): .78 waits, .79 releases at 1990 ms left; award at finish.
        {
            const auto f=tkTail(1120000,0);
            tkPhase[0]=tkPhase[1]=.78f;
            expect(tackle.advance(player,civilian,f-2000)==TR::Running && !tackle.officerFreed);
            tkPhase[0]=tkPhase[1]=.79f;
            expect(tackle.advance(player,civilian,f-1990)==TR::Running && tackle.officerFreed &&
                   tkRecent("prone cuff officer released / prone_arrest_v1 / officer 0.7900 subject 0.7900 / 1990 ms before finish"));
            tkOfficerProneStopped=true;tkPhase[1]=.99f;
            expect(tackle.advance(player,civilian,f-300)==TR::Running);
            expect(tackle.advance(player,civilian,f)==TR::Cuffed);
            tkClean();tackle.cuff=1;
        }
        // Officer phase unreadable: never released; the full-length path completes and stops the officer at the end.
        {
            const auto f=tkTail(1140000,1);
            const auto stops=tkStops;
            tkPhase[0]=-1.f;tkPhase[1]=.80f;
            expect(tackle.advance(player,civilian,f-2200)==TR::Running);
            tkPhase[1]=.8235f;
            expect(tackle.advance(player,civilian,f-2000)==TR::Running && !tackle.officerFreed);
            tkPhase[1]=.99f;
            expect(tackle.advance(player,civilian,f-300)==TR::Running && !tackle.officerFreed);
            expect(tackle.advance(player,civilian,f)==TR::Cuffed && tkStops==stops+1);
            tkClean();
        }
        // Behind schedule at 2 s left (.70): not released.
        {
            const auto f=tkTail(1160000,1);
            tkPhase[0]=tkPhase[1]=.70f;
            expect(tackle.advance(player,civilian,f-2000)==TR::Running && !tackle.officerFreed);
            tkClean();
        }
        // Subject's clip already gone at 2 s left: not released, interrupted as before.
        {
            const auto f=tkTail(1180000,1);
            tkPhase[0]=tkPhase[1]=.8235f;secondRole=false;
            expect(tackle.advance(player,civilian,f-2000)==TR::Failed && !strcmp(tackle.reason,"prone cuff interrupted") &&
                   !tkRecent("officer released"));
            tkClean();
        }
        // Released, then the subject's clip lost 1.5 s before finish: no cuffs, the officer not stopped twice.
        {
            const auto f=tkTail(1200000,1);
            tkPhase[0]=tkPhase[1]=.8235f;
            expect(tackle.advance(player,civilian,f-2000)==TR::Running && tackle.officerFreed);
            const auto stops=tkStops;
            tkOfficerProneStopped=true;secondRole=false;
            expect(tackle.advance(player,civilian,f-1500)==TR::Failed && !strcmp(tackle.reason,"prone cuff interrupted") &&
                   tkRecent("prone cuff subject lost after officer release / subject 0.823 / 1500 ms before finish") &&
                   tkStops==stops+1); // the subject's clip only
            tkClean();
        }
        // Released, then no confirmation in the last 700 ms (stale): no cuffs.
        {
            const auto f=tkTail(1220000,1);
            tkPhase[0]=tkPhase[1]=.80f;
            expect(tackle.advance(player,civilian,f-2200)==TR::Running);
            tkPhase[0]=tkPhase[1]=.8235f;
            expect(tackle.advance(player,civilian,f-2000)==TR::Running && tackle.officerFreed);
            tkOfficerProneStopped=true;
            expect(tackle.advance(player,civilian,f)==TR::Failed && !strcmp(tackle.reason,"prone cuff interrupted") &&
                   tkRecent("prone_arrest_v2 completion not observed / last confirmed 2200 ms before the end"));
            tkClean();
        }
        // Resisting: the 20% breakout cuts as before; the officer is never released.
        {
            const auto rolls=resistance.rolls;
            expect(tkArm({0,2.f,0,0},0,1240000) && tackle.advance(player,civilian,1240100)==TR::Running);
            expect(tackle.advance(player,civilian,1240450)==TR::Running && tackle.advance(player,civilian,1243700)==TR::Running);
            tkProne();resistance.forced=0;
            expect(tackle.advance(player,civilian,1244000)==TR::Running && tackle.step==TS::Cuffing && tackle.resists);
            expect(tackle.advance(player,civilian,1244350)==TR::Running && tackle.seen);
            tkPhase[0]=tkPhase[1]=.8235f;
            expect(tackle.advance(player,civilian,1244000+11333-2000)==TR::Running && tackle.step==TS::Bridging &&
                   !tackle.officerFreed && tkStarts.size()==6 && resistance.rolls==rolls+1);
            tkClean();
        }
        // 0.8.0: both clips in step but behind the wall clock at the end. The wait was 1500 ms flat, so a
        // cuff still playing out was cancelled. It now gets its remaining authored time, once, bounded.
        for(bool finishes:{true,false}){
            const auto f=tkTail(finishes?1260000:1280000,1);
            tkPhase[0]=tkPhase[1]=.70f;
            expect(tackle.advance(player,civilian,f-300)==TR::Running && !tackle.officerFreed);
            expect(tackle.advance(player,civilian,f)==TR::Running && tkRecent("prone cuff end waits / officer 0.700 subject 0.700"));
            tkPhase[0]=tkPhase[1]=.835f;
            expect(tackle.advance(player,civilian,f+1500)==TR::Running && tackle.extended &&
                   tkRecent("prone cuff end wait extended / officer 0.835 subject 0.835 / 1500 ms"));
            if(finishes){
                tkPhase[0]=tkPhase[1]=.98f;
                expect(tackle.advance(player,civilian,f+2800)==TR::Cuffed);
            }else{
                tkPhase[0]=tkPhase[1]=.90f; // advancing again, but only one extension
                expect(tackle.advance(player,civilian,f+3000)==TR::Failed && !strcmp(tackle.reason,"prone cuff end not reached"));
            }
            tkClean();
        }
        // A clip lost mid-motion during that wait read as "settled" and earned the cuffs. Subject alone
        // after the officer's release, then both roles.
        for(bool freed:{true,false}){
            const auto f=tkTail(freed?1300000:1320000,1);
            tkPhase[0]=tkPhase[1]=freed?.80f:.75f;
            expect(tackle.advance(player,civilian,f-2000)==TR::Running && tackle.officerFreed==freed);
            tkOfficerProneStopped=freed;if(freed)tkPhase[1]=.86f;
            expect(tackle.advance(player,civilian,f-300)==TR::Running);
            expect(tackle.advance(player,civilian,f)==TR::Running && tkRecent("prone cuff end waits"));
            tkOfficerProneStopped=true;secondRole=false;
            expect(tackle.advance(player,civilian,f+200)==TR::Failed && !strcmp(tackle.reason,"prone cuff interrupted") &&
                   tkRecent(freed?"prone cuff subject lost during end wait / last moved 0.860":
                                  "prone cuff officer lost during end wait / last moved 0.750"));
            tkClean();
        }
        // The released officer steps into a car: the subject's clip still decides. Before the release, or
        // with the subject in one, a vehicle ends it as before.
        for(bool freed:{true,false}){
            const auto f=tkTail(freed?1340000:1360000,1);
            tkPhase[0]=tkPhase[1]=freed?.8235f:.70f;
            expect(tackle.advance(player,civilian,f-2000)==TR::Running && tackle.officerFreed==freed);
            shopOfficerInCar=runnerInCar=true;
            expect(!Escort::outsideVehicle(player) && Escort::outsideVehicle(civilian));
            tkOfficerProneStopped=freed;
            if(freed){
                tkPhase[1]=.99f;
                expect(tackle.advance(player,civilian,f-300)==TR::Running && tackle.advance(player,civilian,f)==TR::Cuffed);
            }else expect(tackle.advance(player,civilian,f-1900)==TR::Failed && !strcmp(tackle.reason,"vehicle"));
            shopOfficerInCar=runnerInCar=false;
            tkClean();
        }
        // R9: released at .8252 with 1989 ms left; 735 ms later the subject's clip is gone, last read at .888.
        auto tkLost=[&](ULONGLONG t){
            const auto f=tkTail(t,1);
            tkPhase[0]=tkPhase[1]=.8252f;
            expect(tackle.advance(player,civilian,f-1989)==TR::Running && tackle.officerFreed);
            tkOfficerProneStopped=true;officerPosition={0,-2.f,0,0};tkPhase[1]=.888f;
            expect(tackle.advance(player,civilian,f-1270)==TR::Running && tackle.step==TS::Cuffing);
            return f;
        };
        auto tkResumed=[&](ULONGLONG f){
            secondRole=false;tkPhase[1]=0.f;
            expect(tackle.advance(player,civilian,f-1254)==TR::Running && tkStarts.size()==5 && tkStarts[4].ped==civilian.a &&
                   tkStarts[4].dict==Tackle::proneDict && tkStarts[4].clip==Tackle::cuffs[1].vic && tkStarts[4].from==.888f &&
                   tkStarts[4].hold==1.f && tkRecent("prone cuff subject resumed once / last phase 0.8880"));
        };
        // Resumed alone, in the lying pose: officer free, nobody placed, no clear, no roll. Cuffs only at its end.
        {
            const auto f=tkLost(1400000);
            const auto placed=placements;
            const auto rolls=resistance.rolls;
            const auto stops=tkStops,tkClearsBefore=tkClears,controls=tkControls;
            proneFixture=true;
            tkResumed(f);
            tackle.guard(player);
            expect(tkControls==controls && tackle.officerFreed && !tackle.resists);
            expect(tackle.advance(player,civilian,f-1200)==TR::Running && tackle.rejoinPending); // start-up
            secondRole=true;tkPhase[1]=.893f;
            expect(tackle.advance(player,civilian,f-1190)==TR::Running && !tackle.rejoinPending &&
                   tkRecent("prone cuff resume confirmed / subject 0.8930"));
            const auto end=tackle.finish;
            expect(end==f-1254+ULONGLONG(11333.f*(1.f-.888f)));
            tkPhase[1]=.97f;
            expect(tackle.advance(player,civilian,end-300)==TR::Running && tackle.advance(player,civilian,end-1)==TR::Running);
            tkPhase[1]=.99f;
            expect(tackle.advance(player,civilian,end)==TR::Cuffed && tkStarts.size()==5 && placements==placed &&
                   resistance.rolls==rolls && tkStops==stops && tkClears==tkClearsBefore);
            proneFixture=false;
            tkClean();
        }
        // Refused, each named: nothing replayed, no cuffs.
        {
            struct TkRefusal { const char* why; ULONGLONG left; void (*arm)(); };
            const TkRefusal refusals[]{
                {"ragdoll",1254,[]{collapsedOnFoot=true;}},
                {"getting up",1254,[]{risingFixture=true;}},
                {"ambient task",1254,[]{tkScene=true;}},
                {"native arrest",1254,[]{tkSubjectArresting=true;}},
                {"subject moved",1254,[]{followerPosition.x+=.5f;}},
                {"officer too far",1254,[]{officerPosition={0,-8.f,0,0};}},
                {"last phase stale",880,[]{}}};
            ULONGLONG at=1420000;
            for(const auto& r:refusals){
                const auto f=tkLost(at);at+=20000;
                secondRole=false;tkPhase[1]=0.f;r.arm();
                expect(tackle.advance(player,civilian,f-r.left)==TR::Failed && !strcmp(tackle.reason,"prone cuff interrupted") &&
                       tkStarts.size()==4 && tkRecent((std::string("prone cuff subject not resumed / ")+r.why).c_str()));
                collapsedOnFoot=risingFixture=tkScene=tkSubjectArresting=false;
                tkClean();
            }
            // The phase went back while still playing, then the clip was lost.
            auto f=tkLost(at);
            tkPhase[1]=.5f;
            expect(tackle.advance(player,civilian,f-1262)==TR::Running);
            secondRole=false;
            expect(tackle.advance(player,civilian,f-1254)==TR::Failed && tkStarts.size()==4 && tkRecent("not resumed / phase went back"));
            tkClean();
            // Dead or dying, or another person: the existing guards end it first.
            f=tkLost(at+20000);
            secondRole=false;wounded=true;
            expect(tackle.advance(player,civilian,f-1254)==TR::Failed && !strcmp(tackle.reason,"actor dead or dying") && tkStarts.size()==4);
            wounded=false;tkClean();
            f=tkLost(at+40000);
            secondRole=false;
            expect(tackle.advance(player,unitDriver,f-1254)==TR::Failed && !strcmp(tackle.reason,"actors changed") && tkStarts.size()==4);
            tkClean();
        }
        // Resumed but never played, or played from frame 0: ended at the 350 ms check.
        for(bool plays:{false,true}){
            const auto f=tkLost(plays?1660000:1640000);
            tkResumed(f);
            secondRole=plays;tkPhase[1]=.03f;
            expect(tackle.advance(player,civilian,f-1254+349)==TR::Running);
            expect(tackle.advance(player,civilian,f-1254+350)==TR::Failed && !strcmp(tackle.reason,"prone cuff interrupted") &&
                   tkStarts.size()==5 && tkRecent("prone cuff resume not held"));
            tkClean();
        }
        // Confirmed, then lost again or gone back: never a second resume.
        for(bool plays:{false,true}){
            const auto f=tkLost(plays?1700000:1680000);
            tkResumed(f);
            secondRole=true;tkPhase[1]=.893f;
            expect(tackle.advance(player,civilian,f-1190)==TR::Running && !tackle.rejoinPending);
            secondRole=plays;tkPhase[1]=.4f;
            expect(tackle.advance(player,civilian,f-1050)==TR::Failed && !strcmp(tackle.reason,"prone cuff interrupted") &&
                   tkStarts.size()==5 && tkRecent(plays?"prone cuff resume not held":"not resumed / already resumed once"));
            tkClean();
        }
        // R10: reading only the resumed phase is no progress. Held there or dropped from it: ended at the check.
        for(bool tkGone:{false,true}){
            const auto f=tkLost(tkGone?1740000:1720000);
            tkResumed(f);
            secondRole=true;tkPhase[1]=.888f;
            expect(tackle.advance(player,civilian,f-1200)==TR::Running && tackle.rejoinPending);
            secondRole=!tkGone;
            expect(tackle.advance(player,civilian,f-1254+349)==TR::Running && tackle.rejoinPending);
            expect(tackle.advance(player,civilian,f-1254+350)==TR::Failed && !strcmp(tackle.reason,"prone cuff interrupted") &&
                   tkStarts.size()==5 && tkRecent("prone cuff resume not held"));
            tkClean();
        }
        // R10: moved away before the confirmation: an advancing phase does not confirm it.
        {
            const auto f=tkLost(1760000);
            tkResumed(f);
            secondRole=true;tkPhase[1]=.893f;followerPosition.x+=.5f;
            expect(tackle.advance(player,civilian,f-1190)==TR::Failed && !strcmp(tackle.reason,"prone cuff interrupted") &&
                   tkStarts.size()==5 && tkRecent("prone cuff resume refused / subject moved"));
            tkClean();
        }
        // R10: confirmed at .893, then frozen; in the last 350 ms the clip drops or its phase is unreadable.
        // The timer alone gives no cuffs.
        for(bool tkGone:{false,true}){
            const auto f=tkLost(tkGone?1800000:1780000);
            tkResumed(f);
            secondRole=true;tkPhase[1]=.893f;
            expect(tackle.advance(player,civilian,f-1190)==TR::Running && !tackle.rejoinPending);
            const auto tkEnd=tackle.finish;
            expect(tackle.advance(player,civilian,tkEnd-400)==TR::Running);
            secondRole=!tkGone;if(!tkGone)tkPhase[1]=-1.f;
            expect(tackle.advance(player,civilian,tkEnd-200)==TR::Running);
            expect(tackle.advance(player,civilian,tkEnd)==TR::Failed && !strcmp(tackle.reason,"prone cuff interrupted") &&
                   tkStarts.size()==5 && tkRecent("prone cuff resume not settled"));
            tkClean();
        }
        // R10: measured settled (.975), then its natural end inside the last 350 ms: still completes.
        {
            const auto f=tkLost(1820000);
            tkResumed(f);
            secondRole=true;tkPhase[1]=.893f;
            expect(tackle.advance(player,civilian,f-1190)==TR::Running && !tackle.rejoinPending);
            const auto tkEnd=tackle.finish;
            tkPhase[1]=.975f;
            expect(tackle.advance(player,civilian,tkEnd-300)==TR::Running);
            secondRole=false;
            expect(tackle.advance(player,civilian,tkEnd-200)==TR::Running);
            expect(tackle.advance(player,civilian,tkEnd)==TR::Cuffed && tkStarts.size()==5);
            tkClean();
        }
        puts("Tackle R10 resumed subject: confirmed only by a measured advance in place; frozen, moved, dropped or unreadable tails refused; settled end kept.");
        puts("Tackle R9 late subject loss: resumed once from .888 for the subject only, cuffs at its end; unsafe, stale, rewound, unconfirmed and repeated losses refused.");
        expect(restraintWrites==writes && clipLoads==clipDrops && !subjectClaimed);
    }
    // R25: 2 s off the whole cuff. Officer free 4 s before the clip's end (7.33 s, standing since 6 s in all.glb), cuffs
    // 2 s before it (9.33 s) with the subject's clip still playing. A resist and its escape cut are unchanged.
    {
        Tackle::cuffSkipMs=tkSkipShipped;
        auto arm=[&](ULONGLONG t,int forced){
            tackle.cuff=1;
            expect(tkArm({0,2.f,0,0},0,t) && tackle.advance(player,civilian,t+100)==TR::Running);
            expect(tackle.advance(player,civilian,t+450)==TR::Running && tackle.advance(player,civilian,t+3700)==TR::Running);
            tkProne();resistance.forced=forced;
            expect(tackle.advance(player,civilian,t+4000)==TR::Running && tackle.step==TS::Cuffing);
        };
        auto clean=[&]{tkOfficerProneStopped=false;secondRole=true;tackle.release();tkStarts.clear();tkPhase[0]=tkPhase[1]=-1.f;};
        const ULONGLONG c=1300000+4000;
        arm(1300000,60);expect(tackle.finish==c+9333);
        tkPhase[0]=tkPhase[1]=.10f;expect(tackle.advance(player,civilian,c+350)==TR::Running && tackle.seen);
        // Still on the wrists at 5.5 s: never free.
        tkPhase[0]=tkPhase[1]=.485f;expect(tackle.advance(player,civilian,c+5500)==TR::Running && !tackle.officerFreed);
        tkPhase[0]=tkPhase[1]=.64f;expect(tackle.advance(player,civilian,c+7300)==TR::Running && !tackle.officerFreed);
        tkPhase[0]=tkPhase[1]=.647f;expect(tackle.advance(player,civilian,c+7333)==TR::Running && tackle.officerFreed);
        tkOfficerProneStopped=true;officerPosition={0,-3.f,0,0};tkPhase[1]=.75f;
        const auto stops=tkStops;
        expect(tackle.advance(player,civilian,c+8500)==TR::Running);
        tkPhase[1]=.8235f;expect(tackle.advance(player,civilian,c+9332)==TR::Running);
        expect(tackle.advance(player,civilian,c+9333)==TR::Cuffed && tkStops==stops); // the subject's clip is not stopped
        clean();
        // The clips run 1.2 s late: not free until the officer is up, and no cuffs before the subject reaches the mark.
        const ULONGLONG d=1340000+4000;
        arm(1340000,60);tkPhase[0]=tkPhase[1]=.10f;expect(tackle.advance(player,civilian,d+350)==TR::Running);
        tkPhase[0]=tkPhase[1]=.54f;expect(tackle.advance(player,civilian,d+7333)==TR::Running && !tackle.officerFreed);
        expect(tackle.advance(player,civilian,d+7700)==TR::Running && !tackle.officerFreed);
        tkPhase[0]=tkPhase[1]=.62f;expect(tackle.advance(player,civilian,d+8000)==TR::Running && tackle.officerFreed);
        tkOfficerProneStopped=true;tkPhase[1]=.70f;
        expect(tackle.advance(player,civilian,d+9000)==TR::Running);
        expect(tackle.advance(player,civilian,d+9333)==TR::Running && tkRecent("prone cuff end waits"));
        tkPhase[1]=.80f;expect(tackle.advance(player,civilian,d+10400)==TR::Cuffed);
        clean();
        // Resisting: full-length finish and the same cut.
        arm(1380000,10);expect(!tackle.resists || tackle.finish==1384000+11333);
        clean();tackle.cuff=1;
        Tackle::cuffSkipMs=0;
        puts("R25 shorter cuff: officer free at 7.33 s, never while on the wrists; cuffs at 9.33 s with the subject's clip playing; late clips wait; resist unchanged.");
    }
    puts("Tackle Test 11 cuff tail: v1/v2 officer released once 2 s early when in step, controls back, capsules apart, walk-away kept; cuffs only at finish; unreadable, late, lost, stale or resisting pairs unchanged.");

    // Through the Tackle action and monitor(); Cuff/ToggleCuff and standing behaviour unchanged.
    {
        auto tkReady=[](Vector3 at){
            release();
            officerPosition={};followerPosition=at;clipYaw[0]=clipYaw[1]=0;
            tkOfficerRuns=tkSubjectRuns=true;tkPhase[0]=tkPhase[1]=-1.f;aimed=civilian;
        };
        auto tkStep=[]{tackle.checkAt=0;monitor(player);};
        const auto natives=arrests;
        const auto flights=flightOrders;
        // Success: cuffs applied once, after the full prone cuff.
        {
            tkReady({0,2.f,0,0});
            const auto rolls=resistance.rolls;
            const auto writes=restraintWrites;
            // Through act() exactly as the Num 6 hotkey sends it: no target, live aim on the runner.
            bool tkDuty;unsigned tkShift;
            {std::lock_guard<std::mutex> lock(gate);tkDuty=desired.duty;desired.duty=true;tkShift=shift;}
            expect(act({Action::Tackle,0,tkShift},player)==L"Running tackle. Stay on the subject.");
            {std::lock_guard<std::mutex> lock(gate);desired.duty=tkDuty;}
            expect(stage==Custody::Arresting && suspect==civilian && tackle.step==TS::Loading && resistance.rolls==rolls && arrests==natives);
            monitor(player);
            expect(tackle.step==TS::Tackling && tkPair(0,Tackle::runDict,Tackle::tackles[4],.125f));
            tkStep();expect(tackle.seen);
            tkProne();resistance.forced=60;tackle.finish=GetTickCount64();monitor(player);
            expect(tackle.step==TS::Cuffing && resistance.rolls==rolls+1 && restraintWrites==writes);
            tkStep();expect(tackle.seen);
            tackle.finish=GetTickCount64();monitor(player);
            expect(tackle.step==TS::None && cuffApplied && restraintWrites==writes+1 && tkRecent("running tackle cuff applied once"));
            monitor(player);
            expect(restraintWrites==writes+1 && arrests==natives && resistance.rolls==rolls+1);
            release();tkStarts.clear();cuffs=false; // The mock keeps the applied restraint.
        }
        // 0.8.0: cancelled while the clips stream. The event block from the keypress was never undone.
        {
            tkReady({0,2.f,0,0});reactionBlocked=false;
            expect(tackleCommand(player,civilian,true)==L"Running tackle. Stay on the subject.");
            expect(tackle.step==TS::Loading && reactionBlocked);
            release();
            expect(stage==Custody::None && tackle.step==TS::None && !reactionBlocked && clipLoads==clipDrops);
            tkStarts.clear();
        }
        // A full, non-resisting tackle up to the single cuff request.
        auto tkCuffed=[&]{
            tkReady({0,2.f,0,0});
            expect(tackleCommand(player,civilian,true)==L"Running tackle. Stay on the subject.");
            monitor(player);tkStep();
            tkProne();resistance.forced=60;tackle.finish=GetTickCount64();monitor(player);
            expect(tackle.step==TS::Cuffing && !tackle.resists);
            tkStep();tackle.finish=GetTickCount64();monitor(player);
            expect(tackle.step==TS::None && cuffApplied && stage==Custody::Arresting);
        };
        // 0.8.0: the prisoner is still on the ground when the cuffs are confirmed. The standing hold was
        // dropped at once and never armed again, so they could walk off after getting up.
        {
            const auto tkCar=officerCar;
            officerCar={};
            tkCuffed();
            expect(reactionBlocked);
            collapsedOnFoot=true;
            monitor(player);
            expect(stage==Custody::Cuffed && cuffedHold.check && !cuffedHold.refresh);
            const auto clearsDown=subjectClears;
            cuffedHold.check=1;monitor(player);
            expect(cuffedHold.check>1 && !cuffedHold.refresh && reactionBlocked);
            collapsedOnFoot=false;risingFixture=true;cuffedHold.check=1;monitor(player);
            expect(cuffedHold.check>1 && !cuffedHold.refresh);
            risingFixture=false;cuffedHold.check=1;monitor(player);
            expect(cuffedHold.refresh && reactionBlocked && keepingCivilian && subjectClears==clearsDown &&
                   tkRecent("cuffed subject standing by"));
            release();
            expect(!reactionBlocked && !cuffedHold.check);
            tkStarts.clear();cuffs=false;officerCar=tkCar;
        }
        // 0.8.0 R9: a prisoner already held standing is knocked down. One check during the fall or the get-up
        // dropped the hold for good, so nothing held them once they stood again.
        {
            static const auto khCall=vh::runtime.call;
            static int khStands=0;
            vh::runtime.call=[]()->uint64_t*{
                if(current==0x126CE6A66E641EC1ull && args.at(0)==civilian.a)++khStands;
                return khCall();
            };
            const auto khCar=officerCar;
            auto khStanding=[&]{
                reset();
                officerCar={};officerPosition={};followerPosition={0,1.f,0,0};cuffs=true;
                suspect=civilian;officer=player;stage=Custody::Cuffed;
                khStands=0;holdCuffedSubject(GetTickCount64());
                expect(khStands==1 && cuffedHold.check && cuffedHold.refresh && !cuffedHold.fromFloor);
            };
            auto khTick=[]{cuffedHold.check=1;monitor(player);};
            khStanding();
            const auto khClears=subjectClears;
            collapsedOnFoot=true;khTick();
            expect(cuffedHold.check>1 && !cuffedHold.refresh && khStands==1);
            // The native cuff readback can drop out during a ragdoll. Custody has not ended.
            cuffs=false;khTick();cuffs=true;
            expect(cuffedHold.check>1 && khStands==1);
            collapsedOnFoot=false;risingFixture=true;khTick();
            expect(cuffedHold.check>1 && !cuffedHold.refresh && khStands==1 && subjectClears==khClears);
            // Up again on the same spot: one new stand order, not one per check.
            risingFixture=false;khTick();
            expect(stage==Custody::Cuffed && cuffedHold.refresh && khStands==2 && subjectClears==khClears &&
                   reactionBlocked && keepingCivilian);
            khTick();expect(khStands==2);
            // Somebody else's grip, or the game's own pickup, takes over while they are down.
            khStanding();
            collapsedOnFoot=subjectHeld=true;khTick();
            expect(!cuffedHold.check && khStands==1);
            subjectHeld=false;collapsedOnFoot=false;
            khStanding();
            collapsedOnFoot=true;carrierTarget=civilian;khTick();
            expect(!cuffedHold.check && custodyCarry.owns(civilian) && khStands==1);
            carrierTarget={};custodyCarry={};
            // Never armed: a fall does not arm it.
            cuffedHold={};monitor(player);
            expect(!cuffedHold.check && khStands==1);
            collapsedOnFoot=false;
            // They fell during an escort. Ending it arms the hold, and they are held once up.
            khStanding();
            cuffedHold={};stage=Custody::Dragging;collapsedOnFoot=true;endEscortOnFoot();
            expect(stage==Custody::Cuffed && cuffedHold.check && !cuffedHold.refresh && khStands==1);
            collapsedOnFoot=false;khTick();
            expect(cuffedHold.refresh && khStands==2 && reactionBlocked && keepingCivilian);
            // A retained prisoner keeps their own hold through a fall. The active one is untouched.
            khStanding();
            setAside();
            suspect=unitDriver;officer=player;stage=Custody::Cuffed;
            expect(waitingPrisoners.size()==1 && waitingPrisoners.front().person==civilian);
            collapsedOnFoot=true;waitingPrisoners.front().hold.check=1;monitorWaiting(player,GetTickCount64());
            expect(waitingPrisoners.front().hold.check>1 && !waitingPrisoners.front().hold.refresh && khStands==1);
            collapsedOnFoot=false;waitingPrisoners.front().hold.check=1;monitorWaiting(player,GetTickCount64());
            expect(waitingPrisoners.front().hold.refresh && khStands==2 && suspect==unitDriver && !cuffedHold.check);
            waitingPrisoners.clear();suspect={};officer={};stage=Custody::None;
            reactionBlocked=keepingCivilian=cuffs=false;officerCar=khCar;
            vh::runtime.call=khCall;
            puts("Cuffed hold: kept through a knockdown, renewed once when up; grip, pickup, unarmed and retained prisoner cases passed.");
        }
        // 0.8.0: the first cuff request is not confirmed and the released officer has walked 3 m off. The
        // one retry waited for them to come back, and the 3 s deadline then freed the prisoner.
        {
            acceptCuffs=false;
            const auto writes=restraintWrites;
            const auto flags=flagWrites;
            tkCuffed();
            officerPosition={0,-3.f,0,0};
            monitor(player);
            expect(!closeTo(player,civilian,2.5f) && flagWrites==flags && stage==Custody::Arresting);
            cuffAfter-=600;monitor(player);
            expect(cuffFlagSet && flagWrites==flags+1 && restraintWrites==writes+1);
            cuffs=true;monitor(player);
            expect(stage==Custody::Cuffed && flagWrites==flags+1);
            release();tkStarts.clear();cuffs=false;acceptCuffs=true;
        }
        // Test 9 02:11:36: a prone cuff ended by the shared arrest guard. A foreign grip on the subject:
        // the line names it, the step and the grappler before reset(); no cuffs, switches restored.
        {
            tkReady({0,2.f,0,0});
            const auto rolls=resistance.rolls;
            const auto writes=restraintWrites;
            bool tkDuty;unsigned tkShift;
            {std::lock_guard<std::mutex> lock(gate);tkDuty=desired.duty;desired.duty=true;tkShift=shift;}
            expect(act({Action::Tackle,0,tkShift},player)==L"Running tackle. Stay on the subject.");
            {std::lock_guard<std::mutex> lock(gate);desired.duty=tkDuty;}
            monitor(player);tkStep();
            tkProne();resistance.forced=60;tackle.finish=GetTickCount64();monitor(player);
            expect(tackle.step==TS::Cuffing && resistance.rolls==rolls+1);
            subjectHeld=otherOfficer=true;
            monitor(player);
            expect(tackle.step==TS::None && stage==Custody::None && !cuffApplied && restraintWrites==writes &&
                   tkCanRagdoll && tkImpactRagdoll && resistance.rolls==rolls+1 &&
                   tkRecent("arrest guard / subject held by another / tackle step 3 / grappler other"));
            subjectHeld=otherOfficer=false;
            release();tkStarts.clear();
        }
        // Escape: flight, controls free, no cuffs or custody event, then reacquired.
        {
            tkReady({0,2.f,0,0});
            const auto writes=restraintWrites;
            const auto flags=flagWrites;
            expect(tackleCommand(player,civilian,true)==L"Running tackle. Stay on the subject.");
            monitor(player);tkStep();
            tkProne();resistance.forced=0;tackle.finish=GetTickCount64();monitor(player);
            expect(tackle.step==TS::Cuffing && tackle.resists);
            tkStep();tkPhase[0]=tkPhase[1]=.2f;monitor(player);
            expect(tackle.step==TS::Bridging);
            tackle.bridgeEnd=GetTickCount64();tkPhase[0]=tkPhase[1]=Tackle::frame9;monitor(player);
            expect(tackle.step==TS::Escaping);
            tkStep();tackle.finish=GetTickCount64();monitor(player);
            expect(stage==Custody::None && !suspect.valid() && tackle.step==TS::None && !cuffApplied);
            expect(flightOrders==flights+1 && restraintWrites==writes && flagWrites==flags && !subjectClaimed);
            expect(tkRecent("resistance ended / breakout v4 / completed / flight ordered"));
            const auto controls=tkControls;
            tackle.guard(player);
            expect(tkControls==controls);
            tkPhase[0]=tkPhase[1]=-1.f;
            expect(tackleCommand(player,civilian,true)==L"Running tackle. Stay on the subject.");
            release();tkStarts.clear();
        }
        // Test 10 13:16:08: the breakout pair ended early. Same outcome (broke free, flight, no cuffs),
        // but logged as interrupted, not completed.
        {
            tkReady({0,2.f,0,0});
            const auto writes=restraintWrites;
            const auto fled=flightOrders;
            expect(tackleCommand(player,civilian,true)==L"Running tackle. Stay on the subject.");
            monitor(player);tkStep();
            tkProne();resistance.forced=0;tackle.finish=GetTickCount64();monitor(player);
            expect(tackle.step==TS::Cuffing && tackle.resists);
            tkStep();tkPhase[0]=tkPhase[1]=.2f;monitor(player);
            expect(tackle.step==TS::Bridging);
            tackle.bridgeEnd=GetTickCount64();tkPhase[0]=tkPhase[1]=Tackle::frame9;monitor(player);
            expect(tackle.step==TS::Escaping);
            secondRole=false;tkStep();
            expect(stage==Custody::None && tackle.step==TS::None && !cuffApplied && restraintWrites==writes && flightOrders==fled+1);
            expect(tkRecent("resistance ended / breakout v4 / broke free, pair interrupted / flight ordered"));
            secondRole=true;tkPhase[0]=tkPhase[1]=-1.f;
            release();tkStarts.clear();
        }
        // Interrupted: no cuffs, no flight order, still the suspect for a new Cuff.
        {
            // Own baseline: the breakout cases above each added one flight order; this attempt must add none.
            const auto interruptedFlights=flightOrders;
            tkReady({0,2.f,0,0});
            expect(tackleCommand(player,civilian,true)==L"Running tackle. Stay on the subject.");
            monitor(player);
            // First drop: one synchronized restart (Test 6); the second ends it.
            secondRole=false;tkStep();
            expect(stage==Custody::Arresting && tackle.step==TS::Tackling && tackle.resynced);
            tkStep();secondRole=true;
            expect(stage==Custody::Fled && suspect==civilian && tackle.step==TS::None && flightOrders==interruptedFlights);
            expect(tkRecent("running tackle ended / tackle interrupted / no cuffs"));
            aimed={}; // Our fleeing suspect without aim.
            expect(tackleCommand(player,{},false)==L"Running tackle. Stay on the subject." && tackle.step==TS::Loading &&
                   flightOrders==interruptedFlights);
            release();tkStarts.clear();
        }
        // 0.7.0 Test #5 21:13:14 / 21:15:07: a fled subject, a freeze order or a cuffed prisoner
        // (unitDriver here) no longer blocks tackling someone else. The prior person steps aside
        // and stays tracked, also when the new tackle then fails. Arrests, escorts and seat
        // retries still refuse, and nothing is tackled or cuffed while they run.
        {
            const auto tkStopsBefore=otherStops.size();
            // unitDriver is only a label for the prior state; it was never frozen, cuffed or escorted in
            // the mock world. Drop it with reset(), not release(), whose ambient-event and uncuff
            // natives the mock accepts for civilian only (custody.cpp blockAmbientEvents).
            auto tkHolding=[&](Custody s,bool freeze){
                if(suspect==unitDriver)reset();
                tkReady({0,2.f,0,0});bystanderAt={3.f,-3.f,0,0};
                stage=s;suspect=unitDriver;officer=player;freezeOwnsTasks=freeze;
            };
            // Cuffed prisoner retained independently; tackle on civilian; failure keeps the prisoner.
            tkHolding(Custody::Cuffed,false);
            expect(tackleCommand(player,civilian,true)==L"Running tackle. Stay on the subject.");
            expect(stage==Custody::Arresting && suspect==civilian && tackle.step==TS::Loading);
            expect(waitingFor(unitDriver) && waitingFor(unitDriver)->owner==player && tkRecent("Custody / prior prisoner retained"));
            endTackle();
            expect(stage==Custody::Fled && suspect==civilian && waitingFor(unitDriver) && waitingPrisoners.size()==1);
            waitingPrisoners.clear();release();tkStarts.clear();
            // Seated prisoner likewise.
            tkHolding(Custody::Seated,false);
            expect(tackleCommand(player,civilian,true)==L"Running tackle. Stay on the subject." && waitingFor(unitDriver));
            waitingPrisoners.clear();release();tkStarts.clear();
            // A freeze order is kept as another stop, still owned by the officer.
            tkHolding(Custody::Stopped,true);
            expect(tackleCommand(player,civilian,true)==L"Running tackle. Stay on the subject.");
            expect(suspect==civilian && frozenSubject(unitDriver) && frozenSubject(unitDriver)->owner==player &&
                   otherStops.size()==tkStopsBefore+1 && tkRecent("Tackle / prior freeze kept as another stop"));
            otherStops.pop_back();release();tkStarts.clear();
            // A fled subject is let go so another person can be tackled.
            tkHolding(Custody::Fled,false);
            expect(tackleCommand(player,civilian,true)==L"Running tackle. Stay on the subject.");
            expect(suspect==civilian && !underOrder(unitDriver) && tkRecent("Tackle / prior fled subject released"));
            release();tkStarts.clear();
            // Still refused: an active arrest, an escort, a seat retry; nothing started or set aside.
            const auto loads=clipLoads;
            tkHolding(Custody::Arresting,false);
            expect(tackleCommand(player,civilian,true)==L"Wait for the arrest to finish." && suspect==unitDriver);
            tkHolding(Custody::Dragging,false);
            expect(tackleCommand(player,civilian,true)==L"Finish the current stop or handoff first." && suspect==unitDriver);
            tkHolding(Custody::Cuffed,false);seatRetryDeadline=1;
            expect(tackleCommand(player,civilian,true)==L"Finish the current stop or handoff first." && suspect==unitDriver);
            seatRetryDeadline=0;
            expect(tackle.step==TS::None && clipLoads==loads && waitingPrisoners.empty() && otherStops.size()==tkStopsBefore);
            reset();bystanderAt={};
        }
        // Tackle refuses a second press mid-tackle; ToggleCuff refuses instead of uncuffing anything.
        {
            tkReady({0,2.f,0,0});
            expect(tackleCommand(player,civilian,true)==L"Running tackle. Stay on the subject.");
            expect(tackleCommand(player,civilian,true)==L"Wait for the arrest to finish." && tackle.step==TS::Loading);
            expect(toggleCustody(true,player,civilian,true,{},0)==L"Wait for the arrest to finish." && tackle.step==TS::Loading);
            // 0.7.0 Test #5: the same key still being pressed once cuffs confirm keeps them on;
            // after a 1.5 s rest one press releases.
            tackle.release();stage=Custody::Cuffed;
            expect(toggleCustody(true,player,civilian,true,{},0)==L"Cuffs kept. Pause, then press again to release." &&
                   stage==Custody::Cuffed && suspect==civilian && tkRecent("quick key repeat ignored / cuffs kept"));
            expect(toggleCustody(true,player,civilian,true,{},0)==L"Cuffs kept. Pause, then press again to release." && stage==Custody::Cuffed);
            cuffKeyAt-=cuffKeyRestMs;
            expect(toggleCustody(true,player,civilian,true,{},0)==L"Subject released." && stage==Custody::None);
            expect(!cuffKeyDuringArrest.valid());
            release();
            expect(tackle.step==TS::None && clipLoads==clipDrops);
        }
        // Invalid tackles explain why and never fall back to cuffs.
        {
            tkReady({0,4.f,0,0});aimed={};
            const auto loads=clipLoads;
            const auto writes=restraintWrites;
            expect(tackleCommand(player,{},false)==L"No one to tackle ahead within reach. Run straight at the person.");
            expect(tackle.step==TS::None && clipLoads==loads && stage!=Custody::Arresting && restraintWrites==writes);
            tkOfficerRuns=false;
            expect(tackleCommand(player,civilian,false)==L"Run at the person to tackle.");
            expect(tackle.step==TS::None && clipLoads==loads && restraintWrites==writes && arrests==natives);
            tkOfficerRuns=true;
            release();
            incidentPeds[0]=civilian;
            expect(tackleCommand(player,{},false)==L"Running tackle. Stay on the subject.");
            release();
            // 0.7.0 Test #4: a real phone in use refuses before any targeting; an idle phone or
            // an unavailable native never denies.
            {
                static bool tkPhone=false,tkPhoneKnown=true;
                static const auto tkPhoneCall=vh::runtime.call;
                static const auto tkPhoneExists=vh::runtime.exists;
                vh::runtime.call=[]()->uint64_t*{
                    if(current==phoneTask){std::fill(std::begin(ret),std::end(ret),0);expect(args[0]==player.a && !args[2]);ret[0]=tkPhone;return ret;}
                    return tkPhoneCall();
                };
                vh::runtime.exists=[](uint64_t id)->BOOL{return id==phoneTask?tkPhoneKnown:tkPhoneExists(id);};
                tkPhone=true;
                const auto phoneLoads=clipLoads;
                expect(tackleCommand(player,{},false)==L"Put the phone away to tackle." && tackle.step==TS::None &&
                       clipLoads==phoneLoads && fleetSamples.back()=="Tackle / refused / phone in use");
                tkPhoneKnown=false; // native missing: no false denial
                expect(tackleCommand(player,{},false)==L"Running tackle. Stay on the subject.");
                release();
                tkPhoneKnown=true;tkPhone=false;
                expect(tackleCommand(player,{},false)==L"Running tackle. Stay on the subject.");
                release();
                vh::runtime.call=tkPhoneCall;vh::runtime.exists=tkPhoneExists;
            }
            incidentPeds[0]=tkOldIncident;
        }
        // Live Test #1: Num 6 with no aim and no call. An ordinary person from the nearby
        // roster, standing still or moving, is tackled; protected people never are.
        {
            const bool tkMission=mission;
            // Ambient only: no scene actors or contact, so the roster alone decides.
            const auto tkIncidents=incidentPeds;const auto tkContact=contact;
            incidentPeds={};contact={};
            for(bool subjectMoving:{false,true}){
                tkReady({0,2.f,0,0});aimed={};tkSubjectRuns=subjectMoving;
                custodyRoster={0,0,1,0,0,civilian.a,civilian.b,0,0};
                expect(tackleCommand(player,{},false)==L"Running tackle. Stay on the subject.");
                expect(tkRecent("Tackle / target / nearest ahead") && suspect==civilian && tackle.step==TS::Loading);
                monitor(player);
                expect(tackle.step==TS::Tackling && tkPair(0,Tackle::runDict,Tackle::tackles[4],.125f));
                release();tkStarts.clear();
            }
            // Standing still a few metres ahead, facing the officer: inside the 5.9 m front
            // span. A shorter authored tackle is staged in place, the subject turned, nothing slid.
            tkReady({0,3.f,0,0});aimed={};tkSubjectRuns=false;clipYaw[1]=3.14159265f;
            custodyRoster={0,0,1,0,0,civilian.a,civilian.b,0,0};
            expect(tackleCommand(player,{},false)==L"Running tackle. Stay on the subject." && tackle.sector==0);
            const auto beforeClose=placements;
            monitor(player);
            // Was a back-right pivot; now the front clip's own measured frame 14 (3.16 m), from 14/99.
            expect(tkRecent("Tackle / directional entry / front frame 14 of 99 / measured gap 3.16 / gap 3.00"));
            expect(tackle.step==TS::Tackling && tackle.sector==0 && tkPair(0,Tackle::runDict,Tackle::tackles[0],.125f) &&
                   tkStarts[0].from==14.f/99.f && tkStarts[1].from==14.f/99.f);
            expect(placements>beforeClose && distance(followerPosition,{0,3.f,0,0})<.2f);
            release();tkStarts.clear();
            // Rear fallback (measured entries off): the same layout while the subject is running keeps
            // the 80 degree limit, so it waits.
            tackle.directional=false;
            tkReady({0,3.f,0,0});aimed={};clipYaw[1]=3.14159265f;
            custodyRoster={0,0,1,0,0,civilian.a,civilian.b,0,0};
            expect(tackleCommand(player,{},false)==L"Running tackle. Stay on the subject.");
            monitor(player);
            expect(tackle.step==TS::Loading && tkStarts.empty());
            release();tackle.directional=true;
            // Protected or unsuitable: another script's actor, behind the officer, officer walking.
            const auto refusedLine=L"No one to tackle ahead within reach. Run straight at the person.";
            tkReady({0,2.f,0,0});aimed={};mission=true;
            custodyRoster={0,0,1,0,0,civilian.a,civilian.b,0,0};
            expect(tackleCommand(player,{},false)==refusedLine && tackle.step==TS::None &&
                   tkRecent("/ considered 1 / protected or out of reach 1") && tkRecent("Tackle / no target / "));
            mission=tkMission;
            tkReady({0,-2.f,0,0});aimed={};
            custodyRoster={0,0,1,0,0,civilian.a,civilian.b,0,0};
            expect(tackleCommand(player,{},false)==refusedLine && tackle.step==TS::None && tkRecent("/ not in front 1"));
            // Test 10: the nearest refusal is named with where that person was.
            expect(tkRecent("/ not in front 1 / nearest refused 2.0 m at ") && tkRecent("80 deg / not in front"));
            tkReady({0,2.f,0,0});aimed={};
            custodyRoster={0,0,2,0,0,player.a,player.b,0,0};
            expect(tackleCommand(player,{},false)==refusedLine && tkRecent("/ considered 0") && tackle.step==TS::None);
            tkReady({0,2.f,0,0});aimed={};tkOfficerRuns=false;
            custodyRoster={0,0,1,0,0,civilian.a,civilian.b,0,0};
            expect(tackleCommand(player,{},false)==L"Run at the person to tackle." && tackle.step==TS::None &&
                   tkRecent("Tackle / refused / officer not running"));
            tkOfficerRuns=true;
            // A frozen (detained) person is never tackled, even standing in front.
            tkReady({0,2.f,0,0});aimed={};
            custodyRoster={0,0,1,0,0,civilian.a,civilian.b,0,0};
            otherStops.emplace_back();otherStops.back().person=civilian;
            expect(tackleCommand(player,{},false)==refusedLine && tackle.step==TS::None && tkRecent("already detained 1"));
            otherStops.pop_back();
            custodyRoster={};release();
            incidentPeds=tkIncidents;contact=tkContact;
            expect(arrests==natives && clipLoads==clipDrops);
            puts("Tackle key (N) unaimed: standing and moving ambient people tackled, close front staging, protected and detained refused with reasons.");
        }
        // Standing subject, or a walking officer: the normal standing arrest.
        for(bool officerRuns:{false,true}){
            tkReady({0,1.f,0,0});
            tkOfficerRuns=officerRuns;tkSubjectRuns=false;
            // A standing subject qualifies for a tackle only while the officer runs.
            expect(Tackle::candidate(player,civilian)==officerRuns);
            stage=Custody::Stopped;suspect=civilian;officer=player;freezeOwnsTasks=false;compliance={};
            resistance.forced=60;
            expect(custody(Action::Cuff,player)==L"Arrest task started. Waiting for cuffs.");
            expect(tackle.step==TS::None && custodyClips.dict==CustodyClips::pair && tkStarts.empty());
            release();
        }
        expect(arrests==natives && clipLoads==clipDrops);
        // Cuff and ToggleCuff (Num 2) never tackle, even with both actors running.
        for(bool toggle:{false,true}){
            tkReady({0,2.f,0,0});
            if(toggle)toggleCustody(true,player,civilian,true,{},0);
            else custody(Action::Cuff,player,civilian,true);
            expect(tackle.step==TS::None && tkStarts.empty());
            release();tkStarts.clear();
        }
    }
    puts("Tackle action starts the running tackle; Cuff and ToggleCuff never do; invalid tackles explain and never cuff; a real phone in use refuses, an unavailable phone check never does.");

    tkOfficerRuns=tkSubjectRuns=false;
    aimed=tkOldAim;resistance.percent=tkOldPercent;resistance.forced.reset();
    vh::runtime.call=tkBase;
    Tackle::clock=nullptr;
    Tackle::cuffSkipMs=tkSkipShipped;
}
