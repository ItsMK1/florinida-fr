{
    Roadblock::Site spot{};
    auto road=[](Vector3 here,Vector3& out,float& yaw,float){
        out={0,here.y,4,0};yaw=3.14159265f;return true;
    };
    // Ordinary and wrong-way: the node heading points south either way.
    for(float side:{-1.8f,1.8f})for(float sign:{-1.f,1.f}){
        expect(Roadblock::project({side,0,4,0},{0,sign,0,0},200,spot,road));
        // Same lane in the world; the signed side is right of travel.
        expect(std::abs(spot.at.x-side)<.001f && std::abs(spot.at.y-200.f*sign)<.001f);
        expect(std::abs(spot.side-side*sign)<.001f);
    }
    auto bend=[](Vector3 p,Vector3& out,float& yaw,float){
        // Road bends east. A straight 500 m projection would miss by over 200 m.
        yaw=-std::atan2(p.y,500.f-p.x);
        out={500.f*(1-std::cos(yaw)),-500.f*std::sin(yaw),4,0};return true;
    };
    expect(Roadblock::project({0,0,4,0},{0,1,0,0},500,spot,bend));
    expect(distance(spot.at,{229.85f,420.74f,4,0})<1.f);
    expect(!Roadblock::project({0,0,4,0},{0,1,0,0},500,spot,
        [](Vector3,Vector3&,float&,float){return false;}));
    // Test 21: misses passed 18-21 m to the side. Own carriageway nodes every
    // 40 m at x=0, the opposite carriageway every 10 m at x=-12. A 26 m probe
    // is nearer the other carriageway; the walk must stay on its own.
    auto divided=[](Vector3 here,Vector3& out,float& yaw,float radius){
        const Vector3 own{0,std::round(here.y/40.f)*40.f,4,0},other{-12.f,std::round(here.y/10.f)*10.f,4,0};
        out=distance(here,own)<=distance(here,other)?own:other;yaw=0;
        return distance(here,out)<=radius;
    };
    expect(Roadblock::project({1.8f,110,4,0},{0,1,0,0},200,spot,divided));
    expect(std::abs(spot.at.x-1.8f)<.01f && std::abs(spot.at.y-310.f)<.01f);
    // Swept tyres against the placed strip span: a fast sample, a teleport, an
    // overpass, one tyre on the edge, a wide pass with its offset, reversing and
    // already past. The span is asymmetric, as a shifted span is.
    {
        Roadblock probe;
        probe.site={{0,0,4,0},{0,1,0,0},{1,0,0,0},0};probe.coverLo=-2.46f;probe.coverHi=4.1f;probe.stripDepth=.25f;
        float lateral=0,height=0;unsigned mask=0;
        auto tyres=[](float x,float y,float z){return std::array<Vector3,2>{Vector3{x-.8f,y,z,0},Vector3{x+.8f,y,z,0}};};
        expect(probe.sweep(tyres(0,-20,4.4f),tyres(0,20,4.4f),40.f,45.f,lateral,height,mask)==Roadblock::Cross::Hit && mask==3);
        expect(probe.sweep(tyres(0,-30,4.4f),tyres(0,30,4.4f),60.f,45.f,lateral,height,mask)==Roadblock::Cross::Gap && !mask);
        expect(probe.sweep(tyres(0,-5,11.f),tyres(0,5,11.f),10.f,18.f,lateral,height,mask)==Roadblock::Cross::Height && !mask);
        expect(probe.sweep(tyres(-2.1f,-5,4.4f),tyres(-2.1f,5,4.4f),10.f,18.f,lateral,height,mask)==Roadblock::Cross::Hit && mask==2);
        expect(probe.sweep(tyres(4.0f,-5,4.4f),tyres(4.0f,5,4.4f),10.f,18.f,lateral,height,mask)==Roadblock::Cross::Hit && mask==1);
        expect(probe.sweep(tyres(-19.f,-5,4.4f),tyres(-19.f,5,4.4f),10.f,18.f,lateral,height,mask)==Roadblock::Cross::Wide &&
               std::abs(lateral+18.2f)<.01f && !mask);
        expect(probe.sweep(tyres(0,5,4.4f),tyres(0,-5,4.4f),10.f,18.f,lateral,height,mask)==Roadblock::Cross::None);
        expect(probe.sweep(tyres(0,1,4.4f),tyres(0,5,4.4f),4.f,18.f,lateral,height,mask)==Roadblock::Cross::None);
    }
    // QA trace: when an expect throws inside a case, print the case and every
    // roadblock log line it produced before the exception leaves the block.
    struct RbTrace {
        const char* name;
        int armed=std::uncaught_exceptions();
        ~RbTrace(){
            if(std::uncaught_exceptions()<=armed)return;
            fprintf(stderr,"tests/roadblock.inc: FAILED in %s / %zu log lines:\n",name,fleetSamples.size());
            for(const auto& line:fleetSamples)fprintf(stderr,"  %s\n",line.c_str());
            fflush(stderr);
        }
    };
    const auto previousCall=vh::runtime.call;
    const auto previousSpawnObject=vh::runtime.spawnObject;
    const auto previousSpawn=vh::runtime.spawn;
    const auto oldPad=padPosition;
    const auto savedOfficer=officerPosition;
    // Mock world. The road runs north; a cross-section is road intervals,
    // kerbs (raised outer surface), walls or rails at fixed x, and drops.
    // Props are handles 700+, parked units 741-748.
    static std::array<Vector3,32> rbObjectAt{};
    static std::array<uint64_t,32> rbObjectKey{};
    static std::array<bool,32> rbSolid{},rbFrozen{},rbPropGone{};
    static unsigned rbCreated=0,rbCleared=0,rbCarSpawns=0,rbCarsDeleted=0,rbCarsReleased=0,
        rbModelRequests=0,rbModelReleases=0,rbBurstCalls=0,rbBurstsNeeded=1,rbSpawnFailFrom=0,rbRayCount=0;
    static unsigned rbBursts[2]{};
    static std::array<Vector3,8> rbCarAt{};
    static std::array<float,8> rbCarHeading{};
    static unsigned rbCarGone=0,rbCarBusy=0,rbCarForeign=0,rbCarLit=0; // Bit per unit handle.
    static float rbNodeYaw=0,rbBlockX=-1e9f,rbJunctionY=-1e9f,rbOuterZ=4.15f,rbBlockFrom=0,rbBlockTo=0;
    static Vector3 rbBlockSpot{1e9f,1e9f,0,0};
    static std::array<float,2> rbRoad{},rbRoad2{},rbWalls{};
    static std::array<std::array<Vector3,2>,16> rbRays{};
    static bool rbOccupied=false,rbDivided=false,rbDropL=false,rbDropR=false,rbCeiling=false,rbGhost=false,rbModelLoaded=true;
    // Test5: road not streamed over a y range; unit parts per slot (paint, decal,
    // bar, rims, lights, siren) and a bit per unit whose appearance is ready.
    static float rbUnloadedFrom=1e9f,rbUnloadedTo=-1e9f;
    static float rbSpawnAdvance=0; // Metres the suspect drives north while each unit spawns.
    // Test6 ramp beside an overpass: a y range where the surface found is a deck 1.6 m
    // above the route, and a y range with a structure 1 m above any upward ray.
    static float rbDeckFrom=1e9f,rbDeckTo=-1e9f,rbCeilingFrom=1e9f,rbCeilingTo=-1e9f;
    static unsigned rbAppear=0;
    // Units whose visible flag is off (bit per unit), whether showing them has no effect,
    // hidden barricades, metres driven per barricade spawn, and traffic that arrives on a
    // position while the next unit spawns.
    static unsigned rbHidden=0;
    static bool rbStuckHidden=false,rbBarrierHidden=false;
    static float rbBarrierAdvance=0;
    static Vector3 rbArrival{1e9f,1e9f,0,0};
    static std::array<std::array<unsigned,6>,8> rbParts{};
    static const auto rbSlotIndex=[](uint64_t slot)->int{
        const unsigned slots[]{primaryPaintSlot,liverySlot,roofSlot,rimSlot,::fleet::emergencySlot,Responders::sirenSlot};
        for(int k=0;k<6;++k)if(slots[k]==unsigned(slot))return k;
        return -1;
    };
    static const auto rbOnRoad=[](float x){return (x>=rbRoad[0] && x<=rbRoad[1]) || (x>=rbRoad2[0] && x<=rbRoad2[1]);};
    static const auto rbSurface=[](float x,float& z){
        z=4.f;
        if(rbOnRoad(x))return true;
        if((x<rbRoad[0] && rbDropL) || (x>rbRoad[1] && rbDropR))return false;
        z=rbOuterZ;return true;
    };
    auto resetWorld=[]{
        rbObjectAt={};rbObjectKey={};rbSolid={};rbFrozen={};rbPropGone={};
        rbCreated=rbCleared=rbCarSpawns=rbCarsDeleted=rbCarsReleased=rbModelRequests=rbModelReleases=rbBurstCalls=rbSpawnFailFrom=0;
        rbBurstsNeeded=1;rbBursts[0]=rbBursts[1]=0;rbCarAt={};rbCarHeading={};
        rbCarGone=rbCarBusy=rbCarForeign=rbCarLit=0;
        rbNodeYaw=0;rbBlockX=-1e9f;rbJunctionY=-1e9f;rbBlockFrom=rbBlockTo=0;rbBlockSpot={1e9f,1e9f,0,0};
        rbRoad={-7.4f,7.4f};rbRoad2={1.f,0.f};rbWalls={1e9f,1e9f};
        rbOccupied=rbDivided=rbDropL=rbDropR=rbCeiling=rbGhost=false;rbModelLoaded=true;
        rbUnloadedFrom=1e9f;rbUnloadedTo=-1e9f;rbAppear=0;rbSpawnAdvance=0;
        rbDeckFrom=rbCeilingFrom=1e9f;rbDeckTo=rbCeilingTo=-1e9f;
        rbHidden=0;rbStuckHidden=rbBarrierHidden=false;rbBarrierAdvance=0;rbArrival={1e9f,1e9f,0,0};
        for(auto& parts:rbParts)parts={0x11111111u,0,0,0,0,0}; // A plain factory paint, no trim.
        fleetSamples.clear();
    };
    vh::runtime.spawnObject=[](uint64_t key,Vector3 at,Object* out)->BOOL{
        expect((key==Roadblock::stripModel || key==Roadblock::barrierModel) && rbCreated<rbObjectAt.size());
        rbObjectAt[rbCreated]=at;rbObjectKey[rbCreated]=key;
        if(key==Roadblock::barrierModel)padPosition.y+=rbBarrierAdvance;
        *out=Object{700+rbCreated,1};++rbCreated;return TRUE;
    };
    vh::runtime.spawn=[](uint64_t model,Vector3 point,float facing,Vehicle* out)->BOOL{
        expect(model==Roadblock::unitModel());
        ++rbCarSpawns;
        if(rbSpawnFailFrom && rbCarSpawns>=rbSpawnFailFrom)return FALSE;
        const unsigned i=(rbCarSpawns-1)%8;
        rbCarAt[i]=point;rbCarHeading[i]=facing;rbCarGone&=~(1u<<i);
        padPosition.y+=rbSpawnAdvance; // A spawn takes frames; the suspect keeps driving.
        if(rbArrival.x<1e8f){rbBlockSpot=rbArrival;rbArrival={1e9f,1e9f,0,0};} // So does traffic.
        *out=Vehicle{741+i,1};return TRUE;
    };
    vh::runtime.call=[]()->uint64_t*{
        std::fill(std::begin(ret),std::end(ret),0);
        auto vec=[](size_t i){Vector3 v{};memcpy(&v,&args.at(i),sizeof(v));return v;};
        const bool prop=!args.empty() && args[0]>=700 && args[0]<732;
        const bool unitCar=!args.empty() && args[0]>=741 && args[0]<749;
        const size_t item=prop?size_t(args[0]-700):0;
        const unsigned bit=unitCar?1u<<(args[0]-741):0u;
        switch(current){
            case 0x34DBCCABDC3002B3ull:{ // Closest vehicle node with heading.
                const auto probe=vec(0);
                Vector3 node{0,probe.y,probe.z,0};
                float yaw=rbNodeYaw;
                if(rbDivided){
                    const Vector3 own{0,std::round(probe.y/40.f)*40.f,probe.z,0},other{-12.f,std::round(probe.y/10.f)*10.f,probe.z,0};
                    if(distance(probe,own)<=distance(probe,other))node=own;
                    else{node=other;yaw+=3.14159265f;} // One-way chains: the other carriageway runs the other way.
                }
                if(std::abs(probe.x)>5.f && std::abs(probe.y-rbJunctionY)<8.f){
                    node={probe.x,rbJunctionY,probe.z,0};yaw=rbNodeYaw+1.5707963f; // A crossing road.
                }
                *reinterpret_cast<Vector3*>(args[2])=node;
                *reinterpret_cast<float*>(args[3])=yaw;ret[0]=1;return ret;
            }
            case 0x9CE61954D5D63565ull:{ // Ground and normal below a point.
                float z=0;
                if(vec(0).y>=rbUnloadedFrom && vec(0).y<=rbUnloadedTo)return ret;
                if(!rbSurface(vec(0).x,z))return ret;
                if(vec(0).y>=rbDeckFrom && vec(0).y<=rbDeckTo)z+=1.6f;
                *reinterpret_cast<float*>(args[2])=z;
                reinterpret_cast<float*>(args[3])[2]=1.f;ret[0]=1;return ret;
            }
            case 0x5CE1AA79C886F927ull:{ // Shape test: keep the segment.
                rbRays[rbRayCount%16]={vec(0),vec(2)};
                ret[0]=900+(rbRayCount++%16);return ret;
            }
            case casualty_query::result:{
                if(args[0]<900 || args[0]>=916)break;
                const auto& r=rbRays[args[0]-900];
                Vector3 at{},normal{};bool hit=false;
                if(std::abs(r[1].z-r[0].z)<.01f){ // Level: walls and rails.
                    for(float w:rbWalls)if((r[0].x-w)*(r[1].x-w)<0){
                        const float t=(w-r[0].x)/(r[1].x-r[0].x);
                        at={w,r[0].y+t*(r[1].y-r[0].y),r[0].z,0};normal={r[0].x<w?-1.f:1.f,0,0,0};hit=true;
                    }
                }else if(r[1].z<r[0].z){ // Down: the surface, if any. Unstreamed road has none either.
                    float z=0;
                    const bool streamed=!(r[0].y>=rbUnloadedFrom && r[0].y<=rbUnloadedTo);
                    const bool surface=streamed && rbSurface(r[0].x,z);
                    if(r[0].y>=rbDeckFrom && r[0].y<=rbDeckTo)z+=1.6f;
                    hit=surface && z<=r[0].z && z>=r[1].z;
                    at={r[0].x,r[0].y,z,0};normal={0,0,1,0};
                }else{
                    hit=rbCeiling || (r[0].y>=rbCeilingFrom && r[0].y<=rbCeilingTo);
                    at={r[0].x,r[0].y,r[0].z+1.f,0};normal={0,0,-1,0};
                }
                *reinterpret_cast<uint64_t*>(args[1])=hit;
                memcpy(reinterpret_cast<void*>(args[2]),&at,sizeof(at));
                memcpy(reinterpret_cast<void*>(args[3]),&normal,sizeof(normal));
                ret[0]=2;return ret;
            }
            case Responders::onRoad:ret[0]=rbOnRoad(vec(0).x);return ret;
            case CuffProp::objectCheck:ret[0]=1;return ret;
            case Responders::occupiedAt:{
                const auto p=vec(0);
                ret[0]=rbOccupied || p.x<rbBlockX || (p.y>rbBlockFrom && p.y<rbBlockTo) || distance(p,rbBlockSpot)<1.f;
                return ret;
            }
            case FleetModel::request:if(args[0]==Roadblock::unitModel()){++rbModelRequests;return ret;}break;
            case FleetModel::loaded:if(args[0]==Roadblock::unitModel()){ret[0]=rbModelLoaded;return ret;}break;
            case FleetModel::release:if(args[0]==Roadblock::unitModel()){++rbModelReleases;return ret;}break;
            case RecoveryUnit::bounds:{
                auto lo=reinterpret_cast<float*>(args[1]),hi=reinterpret_cast<float*>(args[2]);
                if(args[0]==Roadblock::stripModel){lo[0]=-.82f;lo[1]=-.25f;lo[2]=-.02f;hi[0]=.82f;hi[1]=.25f;hi[2]=.05f;}
                else if(args[0]==Roadblock::barrierModel){lo[0]=-1.f;lo[1]=-.3f;lo[2]=0;hi[0]=1.f;hi[1]=.3f;hi[2]=1.1f;}
                else{lo[0]=-1.f;lo[1]=-2.4f;lo[2]=-.6f;hi[0]=1.f;hi[1]=2.6f;hi[2]=1.2f;}
                return ret;
            }
            case modelOf:
                if(prop){ret[0]=rbObjectKey[item];return ret;}
                if(unitCar){ret[0]=(rbCarForeign&bit)?0x1234ull:Roadblock::unitModel();return ret;}
                break;
            case 0xD1F0E9882BD42914ull:
                if(prop){ret[0]=!rbPropGone[item];return ret;}
                if(unitCar){ret[0]=!(rbCarGone&bit);return ret;}
                break;
            case CuffProp::objectType:if(prop){ret[0]=1;return ret;}break;
            case CuffProp::visible:
                if(prop){ret[0]=!(rbBarrierHidden && rbObjectKey[item]==Roadblock::barrierModel);return ret;}
                if(unitCar){ret[0]=!(rbHidden&bit);return ret;}
                break;
            case CuffProp::show:
                if(prop)return ret;
                if(unitCar){if(!rbStuckHidden)rbHidden&=~bit;return ret;}
                break;
            case 0x6C660BB25792A0F9ull:
                if(prop){memcpy(ret,&rbObjectAt[item],sizeof(Vector3));return ret;}
                if(unitCar){memcpy(ret,&rbCarAt[args[0]-741],sizeof(Vector3));return ret;}
                break;
            case CuffProp::erase:{
                const auto* o=reinterpret_cast<Object*>(args[0]);
                if(o->a>=700 && o->a<732){++rbCleared;return ret;}
                break;
            }
            case CuffProp::collision:if(prop){rbSolid[item]=args[2]!=0;return ret;}break;
            case collisionOff:if(prop){ret[0]=rbGhost || !rbSolid[item];return ret;}break;
            case freezePosition:if(prop){rbFrozen[item]=args[2]!=0;return ret;}break;
            case RecoveryUnit::faceRig:if(prop)return ret;break;
            case Roadblock::deleteVehicle:{
                const auto* v=reinterpret_cast<Vehicle*>(args[0]);
                if(v->a>=741 && v->a<749){++rbCarsDeleted;rbCarGone|=1u<<(v->a-741);return ret;}
                break;
            }
            case 0xBE729DC69D64058Bull:{
                const auto* v=reinterpret_cast<Vehicle*>(args[0]);
                if(v->a>=741 && v->a<749){++rbCarsReleased;return ret;}
                break;
            }
            case 0xEA19D1F9563AA0E3ull:if(unitCar){ret[0]=3;return ret;}break;
            case 0x355B131B1FAD3E4Eull:if(unitCar){ret[0]=!(rbCarBusy&bit);return ret;}break;
            case PatrolSiren::setLights:if(unitCar){if(args[2])rbCarLit|=bit;else rbCarLit&=~bit;return ret;}break;
            case getPart:if(unitCar){
                const int k=rbSlotIndex(args[2]);ret[0]=k<0?0:rbParts[args[0]-741][size_t(k)];return ret;
            }break;
            case installPart:if(unitCar){
                auto& parts=rbParts[args[0]-741];
                const unsigned part=unsigned(args[2]);
                if(part==0xec172ba9u)parts[0]=::fleet::stationPaint; // The white preset expands to its primary layer.
                else if(const auto* f=paintedBy(part))parts[0]=f->layer;
                else if(part==::fleet::stationDecal(Roadblock::unitTrim()))parts[1]=part;
                else if(part==Roadblock::unitTrim().bar)parts[2]=part;
                else if(part==Roadblock::unitTrim().rim)parts[3]=part;
                else if(part==Roadblock::unitTrim().lights)parts[4]=part;
                else if(part==Responders::stationSiren)parts[5]=part;
                return ret;
            }break;
            case 0x4F1ED7B7E7660CD7ull:{ // Offset in world: the target faces north.
                if(args[0]!=car.a)break;
                const auto local=vec(2);
                const Vector3 world{padPosition.x+local.x,padPosition.y+local.y,padPosition.z+local.z,0};
                memcpy(ret,&world,sizeof(world));return ret;
            }
            case 0x3893EDB145357016ull:if(args[0]==car.a)return ret;break; // No wheel bones: bounds estimate.
            case Roadblock::tyreState:
                expect(args.size()==4 && args[0]==car.a && args[2]<2);
                ret[0]=rbBursts[args[2]]>=rbBurstsNeeded;return ret;
            case Roadblock::burst:
                expect(args.size()==5 && args[0]==car.a && args[2]<2);
                ++rbBursts[args[2]];++rbBurstCalls;return ret;
            default:break;
        }
        if(unitCar)return ret; // Engine, siren and light calls on our own parked units.
        return ::call();
    };
    PriorityScene pursuitScene;
    serviceDispatches.clear();
    auto oneReply=[]{
        const bool once=serviceDispatches.size()==1 && serviceDispatches.front()==Action::Roadblock;
        serviceDispatches.clear();return once;
    };
    auto logged=[](const char* text){
        return std::any_of(fleetSamples.begin(),fleetSamples.end(),[&](const auto& line){return line.find(text)==0;});
    };
    auto has=[](const char* text){
        return std::any_of(fleetSamples.begin(),fleetSamples.end(),[&](const auto& line){return line.find(text)!=std::string::npos;});
    };
    auto count=[](const char* text){
        return std::count_if(fleetSamples.begin(),fleetSamples.end(),[&](const auto& line){return line.find(text)==0;});
    };
    bool (*noTrim)(Vehicle)=[](Vehicle){return false;};
    auto requestBlock=[&](float laneX,float startY,ULONGLONG at){
        padPosition={laneX,startY,4.f,0};
        patrolIntel={};patrolIntel.generation=shift;
        patrolIntel.track(car,civilian,true,at-500);
        padPosition.y+=10;
        patrolIntel.track(car,civilian,true,at);
        return act({Action::Roadblock,0,shift},player,noTrim);
    };
    // Ticks a stationary approach until a site is chosen and placement tried,
    // or the request stands down. Survey work is bounded per tick.
    auto survey=[&](ULONGLONG& t){
        unsigned ticks=0;
        for(;ticks<160 && roadblock.car.valid() && roadblock.chosen==Roadblock::maxSites && !roadblock.stripCount;++ticks){
            t+=60;roadblock.tick(true,shift,pursuitScene,t);
        }
        return ticks;
    };
    auto placedAt=[](Vector3 a,float x,float y){return std::abs(a.x-x)<.01f && std::abs(a.y-y)<.01f;};
    // Drives north at `laneX` over the site until the outcome resolves.
    auto driveOver=[&](float laneX,float z,ULONGLONG& t){
        padPosition={laneX,210.f,z,0};roadblock.tick(true,shift,pursuitScene,t+=150);
        for(int i=1;i<=16 && !roadblock.resolved;++i){
            padPosition.y=210.f+11.f*float(i);
            roadblock.tick(true,shift,pursuitScene,t+=150);
        }
    };
    // Menu and acknowledgement: only an accepted request speaks.
    expect(!roadblock.car.valid() && act({Action::Roadblock,0,shift},player,noTrim).find(L"active vehicle")!=std::wstring::npos);
    expect(serviceDispatches.empty());
    expect(serviceDispatched(Action::Roadblock,Roadblock::accepted));
    for(auto refusal:{L"A spike roadblock is already assigned.",L"Spikes require an active vehicle pursuit.",
            L"Keep the moving vehicle in sight for a moment and request again.",L"Roadblock object support unavailable.",
            L"Roadblock unavailable on this build.",L"Roadblock models unavailable.",L"Spike roadblock in position.",
            L"Spike roadblock stood down.",L"Roadblock site did not clear in time. Spikes stood down.",
            L"No safe roadblock site ahead. Spikes stood down.",L"Roadblock could not be deployed.",
            L"Suspect turned away. Spikes stood down.",
            L"Patrol backup dispatched. Follow the unit marker."})
        noteServiceDispatch(Action::Roadblock,shift,refusal);
    noteServiceDispatch(Action::RequestGround,shift,Roadblock::accepted);
    noteServiceDispatch(Action::Roadblock,shift+1,Roadblock::accepted);
    expect(serviceDispatches.empty());
    trafficStop.generation=shift;trafficStop.driver=civilian;trafficStop.vehicle=car;trafficStop.pursuit=true;
    // Run A: A wide undivided road (14.8 m, kerbs).
    // Planned at signed side 3.72, the car is at -1.40 when the survey starts;
    // the old fixed 3-strip, 4.91 m span missed it at +4.47 m. Now the strips
    // span the surveyed width and the same pass is a hit. Traffic on the strip
    // line waits; five lit units stagger downstream; barricades are solid and movable.
    {
        RbTrace rbCase{"Run A (clip 1, wide road)"};
        resetWorld();rbNodeYaw=3.14159265f;
        auto t=GetTickCount64();
        officerPosition={0,0,4.f,0};
        expect(requestBlock(3.72f,100.f,t)==Roadblock::accepted && oneReply() && rbModelRequests==1);
        expect(act({Action::Roadblock,0,shift},player,noTrim).find(L"already")!=std::wstring::npos && serviceDispatches.empty());
        roadblock.tick(true,shift,pursuitScene,t);
        // Test6: no blip for a plan, only for placed strips.
        expect(roadblock.planned && !roadblock.marker.id && !roadblock.stripCount && std::abs(roadblock.site.side-3.72f)<.01f);
        rbOccupied=true; // Traffic over the strip line: wait, never drop a strip under it.
        padPosition={-1.40f,140.f,4.f,0};roadblock.tick(true,shift,pursuitScene,t+=1000);
        expect(roadblock.chosen==Roadblock::maxSites && roadblock.surveyIndex<Roadblock::maxSites); // Bounded: not done in one tick.
        expect(survey(t)>=3 && roadblock.chosen==0);
        expect(logged("Roadblock / site revalidated / moved 5.1 m / signed side 3.72 -> -1.40"));
        expect(has("Roadblock / survey +0 m / width 13.50 m (kerb -5.40 .. 8.10 kerb) / grade 0% / undivided / "
                   "8 strips -5.40..7.72 / 5 cars at 0.35 rad / 2 barricades / traffic 5"));
        // Alternatives inside 150-200 m: at a 170 m lead, -25 m (145 m) is out, +15 m replaces it.
        expect(logged("Roadblock / survey +30 m / width") && logged("Roadblock / survey +15 m / width") &&
               !logged("Roadblock / survey -25 m"));
        expect(logged("Roadblock / site chosen +0 m / 8 strips / 5 cars"));
        expect(!roadblock.stripCount && roadblock.placeTries==1 && !rbCreated && !rbCarSpawns);
        rbOccupied=false;
        roadblock.tick(true,shift,pursuitScene,t+=400);
        const float siteX=roadblock.site.at.x,siteY=roadblock.site.at.y;
        expect(std::abs(siteX+1.40f)<.01f);
        expect(roadblock.stripCount==8 && rbCreated==10 && roadblock.patrolCount==5 && rbCarSpawns==5 && rbCarLit==0x1F);
        // Contiguous across the road, lifted onto the surface, drive-over and fixed.
        for(size_t i=0;i<8;++i)
            expect(placedAt(rbObjectAt[i],siteX-5.40f+.82f+1.64f*float(i),siteY) && std::abs(rbObjectAt[i].z-4.05f)<.01f &&
                   !rbSolid[i] && rbFrozen[i]);
        // Barricades downstream at both edges: solid, movable on a flat site.
        expect(placedAt(rbObjectAt[8],siteX-4.30f,siteY+4.f) && placedAt(rbObjectAt[9],siteX+7.00f,siteY+4.f) &&
               rbObjectKey[8]==Roadblock::barrierModel && rbSolid[8] && rbSolid[9] && !rbFrozen[8] && !rbFrozen[9]);
        // Two left, three right: angled inward, stepping in by row, right flank half a row on.
        expect(placedAt(rbCarAt[0],siteX-3.6034f,siteY+9.f) && placedAt(rbCarAt[1],siteX-2.6034f,siteY+16.f) &&
               placedAt(rbCarAt[2],siteX+6.3034f,siteY+12.5f) && placedAt(rbCarAt[4],siteX+4.3034f,siteY+26.5f));
        expect(std::abs(rbCarHeading[0]+.35f)<.01f && std::abs(rbCarHeading[2]-.35f)<.01f);
        expect(logged("Roadblock / deployed / 8 strips cover 13.12 m (-5.40..7.72) / 5 cars at 0.35 rad / "
                      "barricades 2 movable / signed side -1.40 / tyres from bounds"));
        expect(result()==L"Spike roadblock in position." && roadblock.marker.id && blipExists);
        driveOver(3.07f,4.f,t); // Clip #1: 4.47 m right of the site.
        expect(roadblock.resolved && roadblock.burstMask==3 && rbBurstCalls==2);
        expect(logged("Roadblock / target tyres crossed / wheels 3 / offset 5.27 m of cover -5.40..7.72") &&
               result()==L"Suspect crossed the spike strip.");
        const ULONGLONG hitAt=roadblock.holdUntil-Roadblock::holdPeriod;
        // The car drives on and back over the strips: disarmed, no second burst.
        padPosition.y=300.f;roadblock.tick(true,shift,pursuitScene,hitAt+300);
        expect(roadblock.tyreCheckAt && !logged("Roadblock / tyre check"));
        padPosition.y=320.f;roadblock.tick(true,shift,pursuitScene,hitAt+Roadblock::tyreDelay);
        expect(!roadblock.tyreCheckAt && rbBurstCalls==2 && logged("Roadblock / tyre check 750 ms after contact / mask 0 -> 3 / wheels 3"));
        // Test 20 hold radius: approach from 250 m, linger past the hold period, leave at 200 m.
        const auto siteAt=roadblock.site.at;
        auto placeOfficer=[&](float dy){officerPosition={siteAt.x,siteAt.y+dy,4.f,0};};
        placeOfficer(-250.f);roadblock.tick(true,shift,pursuitScene,hitAt+1000);
        expect(roadblock.resolved && !roadblock.officerNear && rbCleared==0);
        placeOfficer(-199.f);roadblock.tick(true,shift,pursuitScene,hitAt+1300);
        expect(roadblock.officerNear);
        placeOfficer(0);roadblock.tick(true,shift,pursuitScene,hitAt+Roadblock::holdPeriod+5000);
        placeOfficer(199.f);roadblock.tick(true,shift,pursuitScene,hitAt+Roadblock::holdPeriod+5300);
        expect(roadblock.resolved && rbCleared==0 && blipExists);
        placeOfficer(200.f);roadblock.tick(true,shift,pursuitScene,hitAt+Roadblock::holdPeriod+5600);
        expect(logged("Roadblock / site cleared / officer left 200 m radius / officer 200.0 m from site"));
        expect(!roadblock.car.valid() && rbCleared==rbCreated && rbCarsDeleted==5 && rbModelReleases==1 && !blipExists);
        expect(serviceDispatches.empty()); // Placement, outcome and cleanup: silent.
    }
    // Run B: clip #2, divided bridge. Rails at +/-5 m with nothing below, the
    // opposing carriageway's one-way chain at x=-12. Planned at -1.44, the
    // survey starts at 0.52; the old span missed the pass at -4.58 m, 0.61 m up.
    // No shoulder: three units in lane at a shallow angle with a pursuit gap.
    // The first tyre read stays 0 -> 0, so the burst is applied once more.
    // Occupied units are left to the game, never deleted.
    {
        RbTrace rbCase{"Run B (clip 2, divided bridge)"};
        resetWorld();rbDivided=true;rbBurstsNeeded=2;
        rbRoad={-4.95f,4.95f};rbWalls={-5.f,5.f};rbDropL=rbDropR=true;
        auto t=GetTickCount64();
        officerPosition={0,0,4.f,0};
        expect(requestBlock(-1.44f,100.f,t)==Roadblock::accepted && oneReply());
        roadblock.tick(true,shift,pursuitScene,t);
        expect(std::abs(roadblock.site.side+1.44f)<.01f && std::abs(roadblock.site.at.y-310.f)<.01f);
        // Own-chain nodes are 40 m apart here (120, 160): at y=140 the opposite chain
        // (10 m spacing, 12.5 m away) is nearer than the own one (20 m). Survey from
        // an own node, 190 m before the site, inside the 150-200 m window.
        padPosition={.52f,120.f,4.f,0};roadblock.tick(true,shift,pursuitScene,t+=1000);
        survey(t);
        expect(logged("Roadblock / site revalidated / moved 2.0 m / signed side -1.44 -> 0.52"));
        expect(has("Roadblock / survey +0 m / width 9.00 m (wall or rail -5.40 .. 3.60 wall or rail) / grade 0% / divided bridge / "
                   "5 strips -4.60..3.60 / 3 cars at 0.17 rad / 2 barricades / traffic 0"));
        expect(roadblock.chosen==0 && roadblock.stripCount==5 && roadblock.patrolCount==3 && !rbCarsDeleted);
        const float siteX=roadblock.site.at.x,siteY=roadblock.site.at.y;
        expect(placedAt(rbObjectAt[0],siteX-3.78f,siteY) && placedAt(rbObjectAt[4],siteX+2.78f,siteY));
        expect(placedAt(rbCarAt[0],siteX-3.9915f,siteY+9.f) && placedAt(rbCarAt[1],siteX-2.9915f,siteY+16.f) &&
               placedAt(rbCarAt[2],siteX+2.1915f,siteY+12.5f));
        expect(logged("Roadblock / deployed / 5 strips cover 8.20 m (-4.60..3.60) / 3 cars at 0.17 rad / barricades 2 movable / signed side 0.52"));
        driveOver(.52f-4.58f,4.61f,t);
        // Its left tyre is outside the strips, the right one runs over: only that one bursts.
        expect(roadblock.resolved && roadblock.burstMask==2 && rbBurstCalls==1 &&
               logged("Roadblock / target tyres crossed / wheels 2 / offset -3.78 m of cover -4.60..3.60"));
        expect(result()==L"Spike roadblock in position." && result()==L"Suspect crossed the spike strip.");
        const ULONGLONG hitAt=roadblock.holdUntil-Roadblock::holdPeriod;
        roadblock.tick(true,shift,pursuitScene,hitAt+Roadblock::tyreDelay);
        expect(logged("Roadblock / tyre check 750 ms after contact / mask 0 -> 0 / wheels 2") && rbBurstCalls==2);
        roadblock.tick(true,shift,pursuitScene,hitAt+2*Roadblock::tyreDelay);
        expect(logged("Roadblock / tyre check 750 ms after contact / mask 0 -> 2 / wheels 2 / after retry") && !roadblock.tyreCheckAt);
        roadblock.tick(true,shift,pursuitScene,hitAt+4*Roadblock::tyreDelay);
        expect(rbBurstCalls==2 && !logged("Roadblock / no tyre damage confirmed")); // Bounded: one retry.
        rbCarBusy=0xFF;
        roadblock.tick(false,shift,pursuitScene,hitAt+5000);
        expect(logged("Roadblock / site cleared / duty or shift ended") && !roadblock.car.valid());
        expect(rbCleared==rbCreated && !rbCarsDeleted && rbCarsReleased==3 && !rbCarLit && rbModelReleases==1);
    }
    // Run C: clip #3, elevated two-lane freeway: concrete median at -4.2 with
    // the opposing lanes beyond it, guardrail at +4.6 with a drop. The old
    // layout had no shoulder for its unit; now three units go in lane. The
    // real hit is kept: tyre mask 0 -> 3 750 ms after contact.
    {
        RbTrace rbCase{"Run C (clip 3, freeway)"};
        resetWorld();
        rbRoad={-4.15f,4.55f};rbRoad2={-12.f,-4.25f};rbWalls={-4.2f,4.6f};rbDropR=true;
        auto t=GetTickCount64();
        officerPosition={0,0,4.f,0};
        expect(requestBlock(-2.14f,100.f,t)==Roadblock::accepted && oneReply());
        roadblock.tick(true,shift,pursuitScene,t);
        padPosition.y=140.f;roadblock.tick(true,shift,pursuitScene,t+=1000);
        survey(t);
        expect(has("Roadblock / survey +0 m / width 8.10 m (wall or rail -1.80 .. 6.30 wall or rail) / grade 0% / bridge / "
                   "5 strips -1.85..6.35 / 3 cars at 0.00 rad / 2 barricades"));
        expect(!logged("Roadblock / site revalidated") && roadblock.stripCount==5 && roadblock.patrolCount==3);
        expect(placedAt(rbObjectAt[0],-3.17f,310.f) && placedAt(rbObjectAt[4],3.39f,310.f));
        expect(placedAt(rbCarAt[0],-2.94f,319.f) && placedAt(rbCarAt[1],3.16f,322.5f) && placedAt(rbCarAt[2],2.16f,329.5f));
        // Nothing beyond the median wall or the rail.
        for(size_t i=0;i<rbCreated;++i)expect(rbObjectAt[i].x>-4.2f && rbObjectAt[i].x<4.6f);
        expect(result()==L"Spike roadblock in position.");
        driveOver(-2.14f,4.f,t);
        expect(roadblock.resolved && roadblock.burstMask==3 && result()==L"Suspect crossed the spike strip.");
        const ULONGLONG hitAt=roadblock.holdUntil-Roadblock::holdPeriod;
        roadblock.tick(true,shift,pursuitScene,hitAt+Roadblock::tyreDelay);
        expect(logged("Roadblock / tyre check 750 ms after contact / mask 0 -> 3 / wheels 3") && rbBurstCalls==2);
        roadblock.tick(false,shift,pursuitScene,hitAt+2000);
        expect(!roadblock.car.valid() && rbCleared==rbCreated && rbCarsDeleted==3 && rbModelReleases==1);
    }
    // Run D: lane change before placement moves the site once. The car then
    // swerves ~20 m: a lateral miss with the values of its own contact sample.
    // A new request replaces the finished site, and dismissing units clears the new one.
    {
        RbTrace rbCase{"Run D (lane change, swerve miss)"};
        resetWorld();
        auto t=GetTickCount64();
        officerPosition={0,0,4.f,0};
        expect(requestBlock(1.8f,100.f,t)==Roadblock::accepted && oneReply());
        roadblock.tick(true,shift,pursuitScene,t);
        padPosition={-1.9f,140.f,4.f,0};roadblock.tick(true,shift,pursuitScene,t+=1000);
        survey(t);
        expect(logged("Roadblock / site revalidated / moved 3.7 m / signed side 1.80 -> -1.90"));
        expect(roadblock.stripCount==8 && std::abs(roadblock.site.side+1.9f)<.01f);
        padPosition={-21.9f,171.f,4.f,0};roadblock.tick(true,shift,pursuitScene,t+=150);
        for(int i=1;i<=16 && !roadblock.resolved;++i){
            padPosition.y=171.f+11.f*float(i);
            roadblock.tick(true,shift,pursuitScene,t+=150);
        }
        expect(roadblock.resolved && !rbBurstCalls);
        expect(logged("Roadblock / missed / lateral / offset -19.20 m of cover -5.40..7.72 / height -0.03 / step 11.0 m / dt 150 ms"));
        expect(result()==L"Spike roadblock in position." &&
               result()==L"Suspect missed the spikes. Strip stays out until you leave the area.");
        // A refused request leaves the finished site alone.
        expect(roadblock.request(patrolIntel.generation+1,t)==L"Spikes require an active vehicle pursuit." && roadblock.resolved && roadblock.car.valid());
        const auto again=GetTickCount64();
        expect(requestBlock(1.8f,700.f,again)==Roadblock::accepted && oneReply());
        expect(logged("Roadblock / site cleared / replaced by new request") && rbCleared==rbCreated && rbCarsDeleted==5);
        expect(roadblock.car.valid() && !roadblock.resolved && !roadblock.stripCount && rbModelRequests==2);
        act({Action::DismissResponders,0,shift},player,noTrim);
        expect(logged("Roadblock / site cleared / dismissed") && !roadblock.car.valid() && rbModelReleases==2);
        expect(serviceDispatches.empty());
    }
    // Run E: traffic never clears. Bounded retries, then a clean stand-down.
    {
        RbTrace rbCase{"Run E (traffic never clears)"};
        resetWorld();rbOccupied=true;
        auto t=GetTickCount64();
        expect(requestBlock(1.8f,100.f,t)==Roadblock::accepted && oneReply());
        roadblock.tick(true,shift,pursuitScene,t);
        padPosition.y=140.f;roadblock.tick(true,shift,pursuitScene,t+=1000);
        survey(t);
        for(unsigned k=0;k<Roadblock::maxPlaceTries && roadblock.car.valid();++k)
            roadblock.tick(true,shift,pursuitScene,t+=400);
        expect(!roadblock.car.valid() && !rbCreated && !rbCarSpawns && rbModelReleases==1);
        expect(logged("Roadblock / stood down / site not ready after 30 tries / traffic on the strip line"));
        expect(result()==L"Roadblock site did not clear in time. Spikes stood down.");
    }
    // Run F: off duty before placement stands down and releases the unit model.
    {
        RbTrace rbCase{"Run F (off duty)"};
        resetWorld();
        const auto base=GetTickCount64();
        expect(requestBlock(1.8f,100.f,base)==Roadblock::accepted && oneReply());
        roadblock.tick(true,shift,pursuitScene,base);
        expect(roadblock.planned && !roadblock.marker.id); // A plan has no blip.
        roadblock.tick(false,shift,pursuitScene,base+400);
        expect(logged("Roadblock / stood down / duty or shift ended") && !roadblock.car.valid() && !blipExists && rbModelReleases==1);
    }
    // Run G: narrow single-lane ramp between rails. Strips would fit, but no
    // unit fits beside a pursuit gap: never a zero-car scene. Bounded resurveys,
    // then a clear stand-down with nothing spawned.
    {
        RbTrace rbCase{"Run G (narrow ramp)"};
        resetWorld();rbRoad={-2.55f,2.55f};rbWalls={-2.6f,2.6f};rbDropL=rbDropR=true;
        auto t=GetTickCount64();
        expect(requestBlock(0.f,100.f,t)==Roadblock::accepted && oneReply());
        roadblock.tick(true,shift,pursuitScene,t);
        padPosition.y=140.f;roadblock.tick(true,shift,pursuitScene,t+=1000);
        survey(t);
        expect(logged("Roadblock / survey +0 m / rejected / no room for a unit and a pursuit gap"));
        expect(count("Roadblock / survey +0 m / rejected")==int(Roadblock::maxSurveyRounds));
        expect(logged("Roadblock / stood down / no safe site after 4 surveys") && !logged("Roadblock / site chosen"));
        expect(!roadblock.car.valid() && !rbCreated && !rbCarSpawns && rbModelReleases==1 && !blipExists);
        expect(result()==L"No safe roadblock site ahead. Spikes stood down.");
    }
    // Run H: the unit model never loads. No strips without a unit, no
    // "in position"; bounded waiting, then a stand-down.
    {
        RbTrace rbCase{"Run H (model never loads)"};
        resetWorld();rbModelLoaded=false;
        auto t=GetTickCount64();
        expect(requestBlock(1.8f,100.f,t)==Roadblock::accepted && oneReply());
        roadblock.tick(true,shift,pursuitScene,t);
        padPosition.y=140.f;roadblock.tick(true,shift,pursuitScene,t+=1000);
        survey(t);
        expect(roadblock.chosen==0 && !rbCreated);
        for(unsigned k=0;k<Roadblock::maxPlaceTries && roadblock.car.valid();++k)
            roadblock.tick(true,shift,pursuitScene,t+=400);
        expect(!roadblock.car.valid() && !rbCreated && !rbCarSpawns);
        expect(logged("Roadblock / stood down / site not ready after 30 tries / patrol car model loading"));
        expect(result()==L"Roadblock site did not clear in time. Spikes stood down.");
    }
    // Run I: a unit fails to spawn mid-deployment. Everything placed so far is
    // removed, the site is surveyed again; a second failure stands down. Never partial.
    {
        RbTrace rbCase{"Run I (partial spawn failure)"};
        resetWorld();rbSpawnFailFrom=2;
        auto t=GetTickCount64();
        expect(requestBlock(1.8f,100.f,t)==Roadblock::accepted && oneReply());
        roadblock.tick(true,shift,pursuitScene,t);
        padPosition.y=140.f;roadblock.tick(true,shift,pursuitScene,t+=1000);
        survey(t);
        expect(count("Roadblock / deployment failed / patrol car / owned items removed")==2);
        expect(count("Roadblock / replanning after failed deployment")==1);
        expect(!roadblock.car.valid() && rbCreated==16 && rbCleared==rbCreated && rbCarsDeleted==1 && rbModelReleases==1);
        for(size_t i=0;i<rbCreated;++i)expect(rbObjectKey[i]==Roadblock::stripModel); // Barricades only after every unit.
        expect(result()==L"Roadblock could not be deployed.");
    }
    // Run J: collision and ownership. The game leaves barricade collision off:
    // they are removed, not left as ghosts. A unit handle that now holds another
    // model is foreign and left alone; a unit the game removed is skipped; a
    // strip that despawns stands the roadblock down and clears what is ours.
    {
        RbTrace rbCase{"Run J (collision and ownership)"};
        resetWorld();rbGhost=true;
        auto t=GetTickCount64();
        expect(requestBlock(1.8f,100.f,t)==Roadblock::accepted && oneReply());
        roadblock.tick(true,shift,pursuitScene,t);
        padPosition.y=140.f;roadblock.tick(true,shift,pursuitScene,t+=1000);
        survey(t);
        expect(roadblock.stripCount==8 && roadblock.patrolCount==5 && rbCreated==10 && rbCleared==2);
        expect(count("Roadblock / barricade removed / collision not confirmed")==2);
        expect(logged("Roadblock / deployed / 8 strips cover 13.12 m (-7.72..5.40) / 5 cars at 0.61 rad / barricades 0 movable"));
        expect(result()==L"Spike roadblock in position.");
        rbCarForeign=1u<<1;rbCarGone=1u<<2;rbPropGone[3]=true;
        roadblock.tick(true,shift,pursuitScene,t+=100);
        expect(!roadblock.car.valid() && result()==L"Spike strip lost. Roadblock stood down.");
        expect(rbCleared==9 && rbCarsDeleted==3 && !rbCarsReleased && rbModelReleases==1);
    }
    // Run K: a crossing road at the projected site. The survey rejects it and
    // the nearer in-window downstream alternative is chosen: +15 m (185 m lead,
    // clear of the crossing) over +30 m (200 m).
    {
        RbTrace rbCase{"Run K (junction, +15 m site)"};
        resetWorld();rbJunctionY=310.f;
        auto t=GetTickCount64();
        expect(requestBlock(1.8f,100.f,t)==Roadblock::accepted && oneReply());
        roadblock.tick(true,shift,pursuitScene,t);
        padPosition.y=140.f;roadblock.tick(true,shift,pursuitScene,t+=1000);
        survey(t);
        expect(logged("Roadblock / survey +0 m / rejected / junction") && logged("Roadblock / survey +30 m / width"));
        expect(logged("Roadblock / site chosen +15 m") && has("/ lead 185 m / suspect 1.8 140.0 4.0"));
        expect(std::abs(roadblock.site.at.y-325.f)<.01f && roadblock.stripCount==8 && std::abs(rbObjectAt[0].y-325.f)<.01f);
        expect(result()==L"Spike roadblock in position.");
        roadblock.tick(false,shift,pursuitScene,t+=100);
        expect(!roadblock.car.valid() && rbCleared==rbCreated && rbCarsDeleted==5 && rbModelReleases==1);
    }
    // Run L: a car stopped on one unit position. The other four units are
    // placed; nothing spawns on the occupied spot. Left row 0 at the default
    // site: 1.8-9+4.5036/2 = -4.948 m, 9 m downstream.
    {
        RbTrace rbCase{"Run L (one unit slot blocked)"};
        resetWorld();rbModelLoaded=false; // The car stops there after the survey.
        auto t=GetTickCount64();
        expect(requestBlock(1.8f,100.f,t)==Roadblock::accepted && oneReply());
        roadblock.tick(true,shift,pursuitScene,t);
        padPosition.y=140.f;roadblock.tick(true,shift,pursuitScene,t+=1000);
        survey(t);
        expect(roadblock.chosen==0 && has("/ 5 cars at 0.61 rad / 2 barricades / traffic 0"));
        rbBlockSpot={-4.9482f,319.f,4.f,0};rbModelLoaded=true;
        roadblock.tick(true,shift,pursuitScene,t+=400);
        expect(logged("Roadblock / unit positions narrowed / 4 of 5 clear"));
        expect(roadblock.stripCount==8 && roadblock.patrolCount==4 && rbCarSpawns==4);
        for(size_t i=0;i<4;++i)expect(distance(rbCarAt[i],rbBlockSpot)>2.f);
        expect(logged("Roadblock / deployed / 8 strips cover 13.12 m (-7.72..5.40) / 4 cars at 0.61 rad"));
        expect(result()==L"Spike roadblock in position.");
        roadblock.tick(false,shift,pursuitScene,t+=100);
        expect(!roadblock.car.valid() && rbCleared==rbCreated && rbCarsDeleted==4);
    }
    // Run M: traffic arrives on every unit position of the chosen site after the
    // survey. The surveyed +30 m site has clear positions: switch there, never
    // place a zero-car scene or spawn on traffic.
    {
        RbTrace rbCase{"Run M (all unit slots blocked, +30 m switch)"};
        resetWorld();rbModelLoaded=false;
        auto t=GetTickCount64();
        expect(requestBlock(1.8f,100.f,t)==Roadblock::accepted && oneReply());
        roadblock.tick(true,shift,pursuitScene,t);
        padPosition.y=140.f;roadblock.tick(true,shift,pursuitScene,t+=1000);
        survey(t);
        expect(roadblock.chosen==0 && !rbCreated);
        rbBlockFrom=315.f;rbBlockTo=338.f;rbModelLoaded=true; // Unit rows of the +0 site only.
        roadblock.tick(true,shift,pursuitScene,t+=400);
        expect(logged("Roadblock / unit positions blocked / switching to +30 m") && roadblock.chosen==1 && !rbCreated && !rbCarSpawns);
        roadblock.tick(true,shift,pursuitScene,t+=400);
        expect(roadblock.stripCount==8 && roadblock.patrolCount==5 && std::abs(rbObjectAt[0].y-340.f)<.01f);
        for(size_t i=0;i<5;++i)expect(rbCarAt[i].y>=340.f);
        expect(result()==L"Spike roadblock in position.");
        roadblock.tick(false,shift,pursuitScene,t+=100);
        expect(!roadblock.car.valid() && rbCleared==rbCreated && rbCarsDeleted==5);
    }
    // Run N: the suspect never stops. 40 m/s north on the wide road in 60/80/100 ms
    // ticks from the request: lane change 3.72 -> -1.40 before the survey, the
    // survey and placement while moving, then drift to the clip offsets
    // (+4.47 and -4.58 m, the second 0.61 m up) and a hit with units in place.
    for(float clip:{4.47f,-4.58f}){
        RbTrace rbCase{clip>0.f?"Run N (40 m/s, clip +4.47)":"Run N (40 m/s, clip -4.58)"};
        resetWorld();
        auto t=GetTickCount64();
        officerPosition={0,0,4.f,0};
        expect(requestBlock(3.72f,100.f,t)==Roadblock::accepted && oneReply());
        float y=110.f,lead=-1.f,siteY=0.f;
        unsigned unitsAtHit=0,litAtHit=0;
        for(int i=0;i<400 && roadblock.car.valid() && !roadblock.resolved;++i){
            const unsigned step=60u+20u*unsigned(i%3);
            y+=40.f*float(step)/1000.f;t+=step;
            // The survey starts one sample after planning, so the lane change comes early.
            float x=y<114.f?3.72f:y<124.f?3.72f+(-1.40f-3.72f)*(y-114.f)/10.f:-1.40f;
            float z=4.f;
            if(lead>=0.f && y>siteY-100.f){
                x=-1.40f+clip*(std::min)(1.f,(y-(siteY-100.f))/60.f);
                if(clip<0.f)z=4.61f;
            }
            padPosition={x,y,z,0};
            roadblock.tick(true,shift,pursuitScene,t);
            if(roadblock.stripCount && lead<0.f){siteY=roadblock.site.at.y;lead=siteY-y;}
            if(roadblock.resolved){unitsAtHit=unsigned(roadblock.patrolCount);litAtHit=rbCarLit;}
        }
        expect(logged("Roadblock / site revalidated") && logged("Roadblock / site chosen +0 m"));
        // Placed 150-200 m ahead of the moving suspect (Test5: about 70 m at 29 m/s).
        expect(lead>=150.f && lead<=200.f && std::abs(roadblock.site.at.x+1.40f)<.05f);
        expect(roadblock.resolved && roadblock.burstMask && rbBurstCalls && unitsAtHit==5 && litAtHit==0x1F);
        expect(logged("Roadblock / target tyres crossed") && !logged("Roadblock / missed") && !logged("Roadblock / stood down"));
        expect(result()==L"Spike roadblock in position." && result()==L"Suspect crossed the spike strip.");
        roadblock.tick(false,shift,pursuitScene,t+=100);
        expect(!roadblock.car.valid() && rbCleared==rbCreated && rbCarsDeleted==5);
    }
    // Run O: an unambiguous U-turn after the survey, before placement (the unit
    // model is still loading). Without a direction guard the range check still
    // passes (180 m vs 160 m remaining + 85) and the next tick deploys behind the suspect.
    {
        RbTrace rbCase{"Run O (U-turn before placement)"};
        resetWorld();rbModelLoaded=false;
        auto t=GetTickCount64();
        expect(requestBlock(1.8f,100.f,t)==Roadblock::accepted && oneReply());
        roadblock.tick(true,shift,pursuitScene,t);
        padPosition.y=140.f;roadblock.tick(true,shift,pursuitScene,t+=1000);
        survey(t);
        expect(roadblock.chosen==0 && !rbCreated && roadblock.car.valid());
        rbModelLoaded=true; // Placement would succeed now.
        padPosition.y=130.f;roadblock.tick(true,shift,pursuitScene,t+=400);
        expect(logged("Roadblock / stood down / suspect turned away / site 180 m behind"));
        expect(!roadblock.car.valid() && !rbCreated && !rbCarSpawns && rbModelReleases==1 && !blipExists);
        expect(result()==L"Suspect turned away. Spikes stood down.");
    }
    // Run P: the officer is 600 m behind. Setup is measured from the fleeing
    // vehicle (logged with its position), cleanup from the officer: never within
    // 200 m, the site stays until the display expires.
    {
        RbTrace rbCase{"Run P (officer 600 m behind)"};
        resetWorld();
        auto t=GetTickCount64();
        officerPosition={0,-600.f,4.f,0};
        expect(requestBlock(1.8f,100.f,t)==Roadblock::accepted && oneReply());
        roadblock.tick(true,shift,pursuitScene,t);
        expect(std::abs(roadblock.site.at.y-310.f)<.01f && has("/ lead 200 m / suspect 1.8 110.0 4.0"));
        padPosition.y=140.f;roadblock.tick(true,shift,pursuitScene,t+=1000);
        survey(t);
        expect(roadblock.stripCount==8 && std::abs(rbObjectAt[0].y-310.f)<.01f);
        expect(has("Roadblock / site chosen +0 m") && has("/ lead 170 m / suspect 1.8 140.0 4.0"));
        driveOver(1.8f,4.f,t);
        expect(roadblock.resolved && result()==L"Spike roadblock in position." && result()==L"Suspect crossed the spike strip.");
        const ULONGLONG hitAt=roadblock.holdUntil-Roadblock::holdPeriod;
        roadblock.tick(true,shift,pursuitScene,hitAt+1000);
        expect(roadblock.resolved && !roadblock.officerNear && rbCleared==0);
        roadblock.tick(true,shift,pursuitScene,roadblock.holdUntil);
        expect(logged("Roadblock / site cleared / display expired / officer never within 200 m") && !roadblock.car.valid());
        expect(rbCleared==rbCreated && rbCarsDeleted==5);
    }
    // Run Q: the unit model is still loading when the suspect closes in. R25: a chosen site may start down to 120 m.
    // No late deployment at 115 m: plan again 200 m ahead of the suspect, then deploy there.
    {
        RbTrace rbCase{"Run Q (loading inside 150 m, replan)"};
        resetWorld();rbModelLoaded=false;
        auto t=GetTickCount64();
        expect(requestBlock(1.8f,100.f,t)==Roadblock::accepted && oneReply());
        roadblock.tick(true,shift,pursuitScene,t);
        padPosition.y=140.f;roadblock.tick(true,shift,pursuitScene,t+=1000);
        survey(t);
        expect(roadblock.chosen==0 && !rbCreated);
        padPosition.y=165.f;roadblock.tick(true,shift,pursuitScene,t+=400);
        expect(!rbCreated && roadblock.chosen==0 && !roadblock.replans); // 145 m: still waiting for this site.
        padPosition.y=195.f;roadblock.tick(true,shift,pursuitScene,t+=400);
        expect(logged("Roadblock / site 115 m ahead of suspect, inside 120 m / replanning 200 m ahead") && !rbCreated && !rbCarSpawns);
        rbModelLoaded=true;
        roadblock.tick(true,shift,pursuitScene,t+=400);
        expect(roadblock.planned && std::abs(roadblock.site.at.y-395.f)<.01f && count("Roadblock / planned")==2);
        survey(t);
        expect(roadblock.stripCount==8 && roadblock.patrolCount==5 && std::abs(rbObjectAt[0].y-395.f)<.01f);
        expect(has("/ lead 200 m / suspect 1.8 195.0 4.0") && result()==L"Spike roadblock in position.");
        roadblock.tick(false,shift,pursuitScene,t+=100);
        expect(!roadblock.car.valid() && rbCleared==rbCreated && rbCarsDeleted==5);
    }
    // Run R: Test5 21:18:17, every candidate "road not loaded". Retries do not use
    // survey rounds; once the road streams in the site deploys. Never loading is
    // bounded: ten retries, four counted surveys, a clear stand-down, nothing spawned.
    {
        RbTrace rbCase{"Run R1 (road streams in after two retries)"};
        resetWorld();rbUnloadedFrom=280.f;rbUnloadedTo=350.f;
        auto t=GetTickCount64();
        expect(requestBlock(1.8f,100.f,t)==Roadblock::accepted && oneReply());
        roadblock.tick(true,shift,pursuitScene,t);
        padPosition.y=140.f;roadblock.tick(true,shift,pursuitScene,t+=1000);
        for(int i=0;i<80 && count("Roadblock / road not loaded / retry")<2;++i)roadblock.tick(true,shift,pursuitScene,t+=60);
        expect(count("Roadblock / survey +0 m / rejected / road not loaded")==2 && !rbCreated && roadblock.car.valid());
        rbUnloadedFrom=1e9f;rbUnloadedTo=-1e9f; // The deck streams in.
        survey(t);
        expect(roadblock.stripCount==8 && roadblock.patrolCount==5 && !logged("Roadblock / stood down"));
        expect(result()==L"Spike roadblock in position.");
        roadblock.tick(false,shift,pursuitScene,t+=100);
        expect(!roadblock.car.valid() && rbCleared==rbCreated);
    }
    {
        RbTrace rbCase{"Run R2 (road never loads)"};
        resetWorld();rbUnloadedFrom=280.f;rbUnloadedTo=350.f;
        auto t=GetTickCount64();
        expect(requestBlock(1.8f,100.f,t)==Roadblock::accepted && oneReply());
        roadblock.tick(true,shift,pursuitScene,t);
        // fleetSamples keeps only the latest 24 lines: record each retry number as it is emitted.
        unsigned retrySeen=0; // Bit n: "retry n of 10" was logged.
        auto noteRetries=[&]{
            for(const auto& line:fleetSamples){
                unsigned n=0,of=0;
                if(sscanf_s(line.c_str(),"Roadblock / road not loaded / retry %u of %u",&n,&of)==2 && n>=1 && n<=31 &&
                   of==Roadblock::maxStreamRetries)retrySeen|=1u<<n;
            }
        };
        padPosition.y=140.f;roadblock.tick(true,shift,pursuitScene,t+=1000);
        noteRetries();
        for(unsigned i=0;i<160 && roadblock.car.valid();++i){
            roadblock.tick(true,shift,pursuitScene,t+=60);
            noteRetries();
        }
        expect(retrySeen==((1u<<(Roadblock::maxStreamRetries+1))-2u)); // Exactly retries 1..10, none beyond.
        expect(logged("Roadblock / stood down / no safe site after 4 surveys / last road not loaded"));
        expect(!roadblock.car.valid() && !rbCreated && !rbCarSpawns && rbModelReleases==1 && !blipExists);
        expect(result()==L"No safe roadblock site ahead. Spikes stood down.");
    }
    // Run S: Test5 mixed livery. Only the first fresh unit's appearance is ready at
    // placement. The 2.5 s readback fits KLPD white and station trim on the rest,
    // and the recheck refits a decal lost while streaming.
    {
        RbTrace rbCase{"Run S (mixed livery, delayed appearance)"};
        resetWorld();rbAppear=1;
        auto t=GetTickCount64();
        officerPosition={0,0,4.f,0};
        padPosition={1.8f,100.f,4.f,0};
        patrolIntel={};patrolIntel.generation=shift;
        patrolIntel.track(car,civilian,true,t-500);
        padPosition.y+=10;
        patrolIntel.track(car,civilian,true,t);
        bool (*ready)(Vehicle)=[](Vehicle v){return v.a>=741 && v.a<749 && ((rbAppear>>unsigned(v.a-741))&1u)!=0;};
        expect(act({Action::Roadblock,0,shift},player,ready)==Roadblock::accepted && oneReply());
        roadblock.tick(true,shift,pursuitScene,t);
        padPosition.y=140.f;roadblock.tick(true,shift,pursuitScene,t+=1000);
        survey(t);
        const unsigned decal=::fleet::stationDecal(::fleet::marked[0]);
        expect(roadblock.patrolCount==5 && has("/ livery 1 of 5 / lead 170 m"));
        expect(rbParts[0][0]==::fleet::stationPaint && rbParts[0][1]==decal && rbParts[1][0]==0x11111111u && !rbParts[1][1]);
        rbAppear=0x1F; // The other four finish streaming.
        roadblock.tick(true,shift,pursuitScene,t+Roadblock::liveryPeriod);
        for(size_t i=0;i<5;++i)expect(rbParts[i][0]==::fleet::stationPaint && rbParts[i][1]==decal &&
            rbParts[i][2]==::fleet::marked[0].bar && rbParts[i][4]==::fleet::keyLentoLights && rbParts[i][5]==Responders::stationSiren);
        expect(!logged("Roadblock / livery") && rbCarLit==0x1F);
        rbParts[2][1]=0; // A preset finishing late drops one decal.
        roadblock.tick(true,shift,pursuitScene,t+2*Roadblock::liveryPeriod);
        expect(rbParts[2][1]==decal && logged("Roadblock / livery confirmed / 5 of 5 units KLPD white and station trim / after 2 checks"));
        roadblock.tick(true,shift,pursuitScene,t+4*Roadblock::liveryPeriod);
        expect(count("Roadblock / livery")==1); // Bounded: no further checks.
        expect(result()==L"Spike roadblock in position.");
        {
            // A black department's car: its own markings, never white.
            const auto was=rbParts[0];agency::selected=agency::lummox;rbParts[0]={0x11111111u,0,0,0,0,0};
            expect(roadblock.fitLivery(Vehicle{741,1}) && rbParts[0][0]==::fleet::lummox.layer && rbParts[0][1]==::fleet::units().front()->livery);
            agency::selected=agency::keyLento;rbParts[0]=was;
        }
        rbCarGone=0x1f; // all units despawn after the livery checks have ended
        roadblock.tick(true,shift,pursuitScene,t+5*Roadblock::liveryPeriod);
        expect(!roadblock.car.valid() && rbCleared==rbCreated && !rbCarsDeleted);
        expect(logged("Roadblock / all units gone / removing strips"));result();
    }
    // Run S2: the appearance never becomes ready. The barricade still stands, but
    // plain cars are reported once after the five bounded checks.
    {
        RbTrace rbCase{"Run S2 (livery never confirmed)"};
        resetWorld();
        auto t=GetTickCount64();
        officerPosition={0,0,4.f,0};
        expect(requestBlock(1.8f,100.f,t)==Roadblock::accepted && oneReply());
        roadblock.tick(true,shift,pursuitScene,t);
        padPosition.y=140.f;roadblock.tick(true,shift,pursuitScene,t+=1000);
        survey(t);
        expect(roadblock.patrolCount==5 && result()==L"Spike roadblock in position.");
        for(unsigned round=1;round<Roadblock::maxLiveryRounds;++round)
            roadblock.tick(true,shift,pursuitScene,t+round*Roadblock::liveryPeriod);
        expect(result().empty());
        roadblock.tick(true,shift,pursuitScene,t+Roadblock::maxLiveryRounds*Roadblock::liveryPeriod);
        expect(logged("Roadblock / livery unconfirmed / 0 of 5 units"));
        expect(result()==L"Roadblock vehicle livery could not be confirmed." && result().empty());
        roadblock.tick(false,shift,pursuitScene,t+6*Roadblock::liveryPeriod);
        expect(!roadblock.car.valid() && rbCarsDeleted==5);
    }
    // Run S3: the officer takes a confirmed unit before the recheck. It is no longer
    // ours to refit; the other units are still repaired.
    {
        RbTrace rbCase{"Run S3 (unit entered before the livery recheck)"};
        resetWorld();rbAppear=0x1F;
        auto t=GetTickCount64();
        officerPosition={0,0,4.f,0};
        padPosition={1.8f,100.f,4.f,0};
        patrolIntel={};patrolIntel.generation=shift;
        patrolIntel.track(car,civilian,true,t-500);
        padPosition.y+=10;
        patrolIntel.track(car,civilian,true,t);
        bool (*ready)(Vehicle)=[](Vehicle v){return v.a>=741 && v.a<749 && ((rbAppear>>unsigned(v.a-741))&1u)!=0;};
        expect(act({Action::Roadblock,0,shift},player,ready)==Roadblock::accepted && oneReply());
        roadblock.tick(true,shift,pursuitScene,t);
        padPosition.y=140.f;roadblock.tick(true,shift,pursuitScene,t+=1000);
        survey(t);
        const unsigned decal=::fleet::stationDecal(::fleet::marked[0]);
        expect(roadblock.patrolCount==5 && rbParts[2][1]==decal && rbParts[3][1]==decal);
        rbCarBusy=1u<<2;rbParts[2][0]=0x22222222u;rbParts[2][1]=rbParts[3][1]=0;
        roadblock.tick(true,shift,pursuitScene,t+Roadblock::liveryPeriod);
        expect(rbParts[2][0]==0x22222222u && !rbParts[2][1] && rbParts[3][1]==decal);
        roadblock.tick(true,shift,pursuitScene,t+2*Roadblock::liveryPeriod);
        expect(!rbParts[2][1] && logged("Roadblock / livery confirmed / 5 of 5 units"));
        expect(result()==L"Spike roadblock in position." && result().empty());
        roadblock.tick(false,shift,pursuitScene,t+3*Roadblock::liveryPeriod);
        expect(!roadblock.car.valid() && rbCarsReleased==1 && rbCarsDeleted==4);
    }
    // Run T: the suspect turns onto a crossing road at y=142 after the survey, while
    // the unit model loads. The lead is still 160 m and the turn is no U-turn, but the
    // chosen site is no longer on its route: replan from the suspect, place nothing there.
    {
        RbTrace rbCase{"Run T (turn onto a crossing road before placement)"};
        resetWorld();rbModelLoaded=false;
        auto t=GetTickCount64();
        expect(requestBlock(1.8f,100.f,t)==Roadblock::accepted && oneReply());
        roadblock.tick(true,shift,pursuitScene,t);
        padPosition.y=140.f;roadblock.tick(true,shift,pursuitScene,t+=1000);
        survey(t);
        expect(roadblock.chosen==0 && !rbCreated);
        rbJunctionY=142.f;rbModelLoaded=true; // Placement would succeed now.
        padPosition={12.f,142.f,4.f,0};roadblock.tick(true,shift,pursuitScene,t+=400);
        expect(logged("Roadblock / route changed / site ") && has("m across from the suspect's route / replanning 200 m ahead"));
        expect(!rbCreated && !rbCarSpawns && roadblock.car.valid() && !roadblock.planned && roadblock.replans==1);
        roadblock.tick(false,shift,pursuitScene,t+=400);
        expect(!roadblock.car.valid() && !rbCreated && rbModelReleases==1 && !blipExists);
    }
    // Run U: Test6 22:42:23-24, the suspect moved 35 m inside one placement while the
    // deployed line still said 170 m. Unit spawns now take that distance off the lead.
    {
        RbTrace rbCase{"Run U1 (suspect drives 10 m during placement)"};
        resetWorld();rbSpawnAdvance=2.f;
        auto t=GetTickCount64();
        expect(requestBlock(1.8f,100.f,t)==Roadblock::accepted && oneReply());
        roadblock.tick(true,shift,pursuitScene,t);
        padPosition.y=140.f;roadblock.tick(true,shift,pursuitScene,t+=1000);
        survey(t);
        expect(roadblock.stripCount==8 && roadblock.patrolCount==5 && std::abs(padPosition.y-150.f)<.01f);
        expect(has("/ livery 0 of 5 / lead 160 m / suspect 1.8 150.0 4.0") && std::abs(roadblock.remaining-160.f)<.01f);
        expect(result()==L"Spike roadblock in position." && roadblock.marker.id && blipExists);
        roadblock.tick(false,shift,pursuitScene,t+=100);
        expect(!roadblock.car.valid() && rbCleared==rbCreated && rbCarsDeleted==5 && !blipExists);
    }
    {
        // 17 m per spawn: inside 90 m after the fifth unit (85 m). Everything placed is
        // removed, nothing is reported or marked, and the site is planned again 200 m ahead.
        RbTrace rbCase{"Run U2 (suspect closes inside 150 m during placement)"};
        resetWorld();rbSpawnAdvance=17.f;
        auto t=GetTickCount64();
        expect(requestBlock(1.8f,100.f,t)==Roadblock::accepted && oneReply());
        roadblock.tick(true,shift,pursuitScene,t);
        padPosition.y=140.f;roadblock.tick(true,shift,pursuitScene,t+=1000);
        for(int i=0;i<160 && roadblock.car.valid() && !logged("Roadblock / placement stopped");++i)
            roadblock.tick(true,shift,pursuitScene,t+=60);
        expect(logged("Roadblock / placement stopped / suspect 85 m from site / owned items removed"));
        expect(logged("Roadblock / site 85 m ahead of suspect during placement, inside 90 m / replanning 200 m ahead"));
        expect(rbCreated==8 && rbCleared==8 && rbCarSpawns==5 && rbCarsDeleted==5 && !roadblock.stripCount && !roadblock.patrolCount);
        expect(!roadblock.marker.id && !blipExists && result().empty() && !roadblock.planned && roadblock.replans==1);
        rbSpawnAdvance=0;
        survey(t);
        expect(roadblock.stripCount==8 && roadblock.patrolCount==5 && std::abs(rbObjectAt[8].y-425.f)<.01f);
        expect(has("/ lead 200 m / suspect 1.8 225.0 4.0") && result()==L"Spike roadblock in position." && blipExists);
        roadblock.tick(false,shift,pursuitScene,t+=100);
        expect(!roadblock.car.valid() && rbCleared==rbCreated && rbCarsDeleted==10 && !blipExists);
    }
    // R25: the log's 7.20 m road. One unit from each side, one behind the other, each row with its pursuit gap, and the
    // straight line through closed. The same lead projected further along the road is the same route.
    {
        const auto plan=[](float left,float right){
            Roadblock::Plan p;p.where={{0,0,4,0},{0,1,0,0},{1,0,0,0},0};p.left=left;p.right=right;
            Roadblock::layout(p);return p;
        };
        const auto two=plan(-3.6f,3.6f);
        expect(!two.reject && two.cars==2 && two.chicane && two.strips>=1);
        expect(two.carAt[0].x*two.carAt[1].x<0 && std::abs(two.carAt[1].y-two.carAt[0].y)>=8.f);
        for(int i=0;i<2;++i)expect(7.2f-2.f*two.unitHalf>=Roadblock::pursuitGap);
        expect(two.unitHalf*4.f>=7.2f-1.f);
        const auto shifted=plan(-1.8f,5.4f);expect(!shifted.reject && shifted.cars==2 && shifted.chicane);
        const auto wide=plan(-3.6f,7.2f);expect(!wide.reject && wide.cars>=2 && !wide.chicane);
        expect(plan(-2.3f,2.3f).reject); // Too narrow for a unit and a gap, as before.
        const Roadblock::Site at{{0,0,4,0},{0,1,0,0},{1,0,0,0},0};float ahead=0,across=0;
        expect(Roadblock::sameRoute(at,{{.6f,17.f,4,0},{0,1,0,0},{1,0,0,0},0},ahead,across));
        expect(Roadblock::sameRoute(at,{{3.6f,-21.f,4,0},{0,1,0,0},{1,0,0,0},0},ahead,across));
        expect(!Roadblock::sameRoute(at,{{-19.f,2.f,4,0},{0,1,0,0},{1,0,0,0},0},ahead,across));
        expect(!Roadblock::sameRoute(at,{{0,5.f,4,0},{1,0,0,0},{0,-1,0,0},0},ahead,across));
        puts("R25 roadblock: two staggered units on 7.2 m, wide roads as before, along-road shift kept, side road and turn refused.");
    }
    // Run V: A descending ramp beside a raised overpass. The
    // surface under the projected site is a deck 1.6 m above the route: rejected with
    // the measured value, and the in-window +15 m alternative is placed on the route.
    {
        RbTrace rbCase{"Run V1 (stacked deck at the projected site)"};
        resetWorld();rbDeckFrom=302.f;rbDeckTo=316.f;
        auto t=GetTickCount64();
        expect(requestBlock(1.8f,100.f,t)==Roadblock::accepted && oneReply());
        roadblock.tick(true,shift,pursuitScene,t);
        padPosition.y=140.f;roadblock.tick(true,shift,pursuitScene,t+=1000);
        survey(t);
        expect(logged("Roadblock / survey +0 m / rejected / surface 1.6 m above route height (stacked road)"));
        expect(logged("Roadblock / site chosen +15 m") && has("/ lead 185 m / suspect 1.8 140.0 4.0"));
        expect(roadblock.stripCount==8 && placedAt(rbObjectAt[0],1.8f-7.72f+.82f,325.f) && std::abs(rbObjectAt[0].z-4.05f)<.01f);
        for(size_t i=0;i<rbCreated;++i)expect(rbObjectAt[i].y>rbDeckTo); // Nothing on the deck.
        for(size_t i=0;i<roadblock.patrolCount;++i)expect(rbCarAt[i].y>rbDeckTo && std::abs(rbCarAt[i].z-4.f)<.7f);
        expect(result()==L"Spike roadblock in position." && roadblock.marker.id && blipExists);
        roadblock.tick(false,shift,pursuitScene,t+=100);
        expect(!roadblock.car.valid() && rbCleared==rbCreated && !blipExists);
    }
    {
        // Under the overpass: 1.3 m of measured headroom over the projected site.
        RbTrace rbCase{"Run V2 (low structure over the projected site)"};
        resetWorld();rbCeilingFrom=305.f;rbCeilingTo=315.f;
        auto t=GetTickCount64();
        expect(requestBlock(1.8f,100.f,t)==Roadblock::accepted && oneReply());
        roadblock.tick(true,shift,pursuitScene,t);
        padPosition.y=140.f;roadblock.tick(true,shift,pursuitScene,t+=1000);
        survey(t);
        expect(logged("Roadblock / survey +0 m / rejected / overhead clearance 1.3 m"));
        expect(logged("Roadblock / site chosen +15 m") && roadblock.stripCount==8 && std::abs(rbObjectAt[0].y-325.f)<.01f);
        expect(result()==L"Spike roadblock in position.");
        roadblock.tick(false,shift,pursuitScene,t+=100);
        expect(!roadblock.car.valid() && rbCleared==rbCreated && !blipExists);
    }
    {
        // The lead falls during the survey: 170 m at its start, 145 m once the suspect
        // has driven 25 m. The +0 m site is now out of bounds; the alternatives were
        // picked inside the window from the current lead (+30 m at 175 m, +15 m at 160 m),
        // so a second site is still placed, and the final lead is 160 m.
        RbTrace rbCase{"Run V3 (lead falls during the survey)"};
        resetWorld();
        auto t=GetTickCount64();
        expect(requestBlock(1.8f,100.f,t)==Roadblock::accepted && oneReply());
        roadblock.tick(true,shift,pursuitScene,t);
        padPosition.y=140.f;roadblock.tick(true,shift,pursuitScene,t+=1000);
        expect(roadblock.chosen==Roadblock::maxSites && roadblock.surveyIndex==0 && !roadblock.marker.id);
        padPosition.y=165.f;
        survey(t);
        expect(logged("Roadblock / survey +30 m / width") && logged("Roadblock / survey +15 m / width"));
        expect(logged("Roadblock / site chosen +15 m") && has("/ lead 160 m / suspect 1.8 165.0 4.0"));
        expect(roadblock.stripCount==8 && std::abs(rbObjectAt[0].y-325.f)<.01f && std::abs(roadblock.remaining-160.f)<.01f);
        expect(logged("Roadblock / deployed /") && has("/ livery 0 of 5 / lead 160 m / suspect 1.8 165.0 4.0"));
        expect(result()==L"Spike roadblock in position." && roadblock.marker.id && blipExists);
        roadblock.tick(false,shift,pursuitScene,t+=100);
        expect(!roadblock.car.valid() && rbCleared==rbCreated && rbCarsDeleted==5 && !blipExists);
    }
    // Requests, plans and surveys the default +0 m site at 310 m with the suspect at 140 m.
    auto approach=[&](ULONGLONG& t){
        expect(requestBlock(1.8f,100.f,t)==Roadblock::accepted && oneReply());
        roadblock.tick(true,shift,pursuitScene,t);
        padPosition.y=140.f;roadblock.tick(true,shift,pursuitScene,t+=1000);
        survey(t);
    };
    // Run W: the same turn as Run T, driven slowly. No sample moves 2 m, as in 50 ms survey
    // ticks below 40 m/s, so a per-tick heading stayed north and the old site stayed planned.
    {
        RbTrace rbCase{"Run W (slow turn, under 2 m per sample)"};
        resetWorld();rbModelLoaded=false;
        auto t=GetTickCount64();
        approach(t);
        expect(roadblock.chosen==0 && !rbCreated);
        rbJunctionY=142.f;
        padPosition.y=141.f;roadblock.tick(true,shift,pursuitScene,t+=400);
        padPosition.y=142.f;roadblock.tick(true,shift,pursuitScene,t+=400);
        for(int i=1;i<=8 && !roadblock.replans;++i){
            padPosition.x=1.8f+1.6f*float(i);
            roadblock.tick(true,shift,pursuitScene,t+=400);
        }
        expect(roadblock.car.valid() && roadblock.replans==1 && roadblock.heading.x>.9f);
        expect(logged("Roadblock / route changed / site ") && !rbCreated && !rbCarSpawns);
        roadblock.tick(false,shift,pursuitScene,t+=400);
        expect(!roadblock.car.valid() && rbModelReleases==1);
    }
    // Run X: a ramp loop. 200 m on, the site faces back towards the suspect, who is then
    // beyond the strip plane with the whole loop still to drive. No miss; the loop ends in a hit.
    {
        RbTrace rbCase{"Run X (site on a ramp loop)"};
        resetWorld();
        auto t=GetTickCount64();
        officerPosition={0,0,4.f,0};
        approach(t);
        expect(roadblock.stripCount==8 && result()==L"Spike roadblock in position.");
        Roadblock::Site ramp{};
        expect(Roadblock::project({0,0,4,0},{0,1,0,0},200,ramp,[](Vector3 from,Vector3& node,float& yaw,float){
            const float turn=std::atan2(from.y,50.f-from.x);
            node={50.f*(1-std::cos(turn)),50.f*std::sin(turn),4,0};yaw=-turn;return true;
        }));
        expect(Roadblock::along({0,0,4,0},ramp.at,ramp.forward)>12.f);
        ramp.at={1.8f+ramp.at.x,140.f+ramp.at.y,4.03f,0};
        roadblock.site=ramp;roadblock.remaining=200.f;
        roadblock.tick(true,shift,pursuitScene,t+=150);
        expect(!roadblock.resolved && result().empty() && !logged("Roadblock / missed"));
        for(int i=1;i<=24 && !roadblock.resolved;++i){
            const float turn=.2f*float(i); // 10 m of the 50 m radius loop.
            padPosition={1.8f+50.f*(1-std::cos(turn)),140.f+50.f*std::sin(turn),4.f,0};
            roadblock.tick(true,shift,pursuitScene,t+=150);
        }
        expect(roadblock.resolved && roadblock.burstMask && !logged("Roadblock / missed"));
        expect(result()==L"Suspect crossed the spike strip.");
        roadblock.tick(false,shift,pursuitScene,t+=300);
        expect(!roadblock.car.valid() && rbCleared==rbCreated && rbCarsDeleted==5);
    }
    // Run Y: an invisible unit. Never announced or marked; removed after the bounded wait and
    // placed again. One that only needed showing is announced at once, and barricades that
    // stay hidden are removed rather than left as invisible solid objects.
    {
        RbTrace rbCase{"Run Y1 (unit stays invisible, second deployment)"};
        resetWorld();rbHidden=1u<<2;rbStuckHidden=true;
        auto t=GetTickCount64();
        approach(t);
        expect(roadblock.stripCount==8 && roadblock.patrolCount==5 && !roadblock.announced);
        expect(!roadblock.marker.id && !blipExists && result().empty());
        roadblock.tick(true,shift,pursuitScene,t+=1000);
        expect(roadblock.stripCount==8 && !roadblock.marker.id && result().empty());
        roadblock.tick(true,shift,pursuitScene,t+=Roadblock::confirmPeriod-1000);
        expect(logged("Roadblock / deployment failed / patrol car not visible / owned items removed"));
        expect(roadblock.car.valid() && !roadblock.stripCount && !roadblock.patrolCount && rbCleared==10 && rbCarsDeleted==5);
        expect(!blipExists && result().empty());
        rbHidden=0;
        survey(t);
        expect(roadblock.stripCount==8 && roadblock.patrolCount==5 && roadblock.announced && roadblock.marker.id && blipExists);
        expect(result()==L"Spike roadblock in position.");
        roadblock.tick(false,shift,pursuitScene,t+=100);
        expect(!roadblock.car.valid() && rbCleared==rbCreated && rbCarsDeleted==10 && !blipExists);
    }
    {
        RbTrace rbCase{"Run Y2 (hidden unit shown, hidden barricades removed)"};
        resetWorld();rbHidden=1u<<1;rbBarrierHidden=true;
        auto t=GetTickCount64();
        approach(t);
        expect(!rbHidden && roadblock.announced && result()==L"Spike roadblock in position.");
        expect(count("Roadblock / barricade removed / not visible")==2 && rbCreated==10 && rbCleared==2);
        expect(roadblock.stripCount==8 && roadblock.patrolCount==5);
        roadblock.tick(false,shift,pursuitScene,t+=100);
        expect(!roadblock.car.valid() && rbCleared==rbCreated && rbCarsDeleted==5);
    }
    // Run Z: placement takes frames. Traffic reaches the second unit position while the first
    // unit spawns: nothing is dropped on it, and the clear +30 m site is used instead.
    {
        RbTrace rbCase{"Run Z1 (traffic arrives during placement)"};
        resetWorld();
        const Vector3 taken{-3.9482f,326.f,4.f,0}; // Left row 1 of the default site.
        rbArrival=taken;
        auto t=GetTickCount64();
        approach(t);
        expect(logged("Roadblock / traffic entered a unit position during placement / owned items removed"));
        expect(rbCarSpawns==1 && rbCarsDeleted==1 && rbCreated==8 && rbCleared==8 && !roadblock.stripCount);
        expect(!blipExists && result().empty() && roadblock.chosen==1);
        roadblock.tick(true,shift,pursuitScene,t+=400);
        expect(roadblock.stripCount==8 && roadblock.patrolCount==5 && std::abs(rbObjectAt[8].y-340.f)<.01f);
        for(size_t i=0;i<roadblock.patrolCount;++i)expect(distance(position(roadblock.patrolCars[i]),taken)>2.6f);
        expect(result()==L"Spike roadblock in position.");
        roadblock.tick(false,shift,pursuitScene,t+=100);
        expect(!roadblock.car.valid() && rbCleared==rbCreated && rbCarsDeleted==6);
    }
    {
        // 41 m per barricade: 88 m of lead left when the last one stands.
        RbTrace rbCase{"Run Z2 (suspect closes inside 150 m during barricades)"};
        resetWorld();rbBarrierAdvance=41.f;
        auto t=GetTickCount64();
        expect(requestBlock(1.8f,100.f,t)==Roadblock::accepted && oneReply());
        roadblock.tick(true,shift,pursuitScene,t);
        padPosition.y=140.f;roadblock.tick(true,shift,pursuitScene,t+=1000);
        for(int i=0;i<160 && roadblock.car.valid() && !roadblock.replans && !roadblock.stripCount;++i)
            roadblock.tick(true,shift,pursuitScene,t+=60);
        expect(logged("Roadblock / placement stopped / suspect 88 m from site / owned items removed"));
        expect(!roadblock.stripCount && !roadblock.patrolCount && rbCleared==10 && rbCarsDeleted==5);
        expect(!blipExists && result().empty() && roadblock.replans==1);
        roadblock.tick(false,shift,pursuitScene,t+=100);
        expect(!roadblock.car.valid() && rbModelReleases==1);
    }
    {
        // Cleanup needs the seat natives. Without them it threw from the handler that cleans up.
        RbTrace rbCase{"Run Z3 (cleanup native missing)"};
        resetWorld();
        const auto savedNatives=vh::runtime.exists;
        vh::runtime.exists=[](uint64_t id)->BOOL{return id!=0x355B131B1FAD3E4Eull;};
        const auto reply=requestBlock(1.8f,100.f,GetTickCount64());
        vh::runtime.exists=savedNatives;
        expect(reply==L"Roadblock unavailable on this build." && serviceDispatches.empty());
        expect(!roadblock.car.valid() && !rbModelRequests);
    }
    // Tyre recheck after a known read: retry only contacted wheels still intact, once.
    {
        RbTrace rbCase{"Tyre recheck cases"};
        const auto at=GetTickCount64();
        // resetWorld clears fleetSamples, so each case's log counts start from zero.
        auto readTyreCase=[&](unsigned contactedMask,unsigned left,unsigned right,unsigned needed){
            resetWorld();
            rbBursts[0]=left;rbBursts[1]=right;rbBurstsNeeded=needed;
            roadblock.car=car;roadblock.burstMask=contactedMask;roadblock.tyreBefore=0;roadblock.burstRetried=false;roadblock.tyreCheckAt=at;
            roadblock.checkTyres(at);
        };
        auto settle=[&]{
            roadblock.checkTyres(at+Roadblock::tyreDelay);
            roadblock.checkTyres(at+3*Roadblock::tyreDelay); // Bounded: nothing further.
        };
        // Both wheels crossed, only the left reads burst: the right alone is retried, then confirmed.
        readTyreCase(3,1,0,1);
        expect(rbBurstCalls==1 && rbBursts[0]==1 && rbBursts[1]==1 && roadblock.burstRetried && roadblock.tyreCheckAt);
        settle();
        expect(rbBurstCalls==1 && !roadblock.tyreCheckAt && !count("Roadblock / partial tyre damage confirmed"));
        // Mirror: only the right reads burst.
        readTyreCase(3,0,1,1);
        expect(rbBurstCalls==1 && rbBursts[0]==1 && rbBursts[1]==1);
        settle();expect(rbBurstCalls==1 && !roadblock.tyreCheckAt);
        // Persistent partial: the retried right never confirms. One retry, a partial log.
        readTyreCase(3,2,0,2);
        expect(rbBurstCalls==1 && rbBursts[0]==2 && rbBursts[1]==1);
        settle();
        expect(rbBurstCalls==1 && count("Roadblock / partial tyre damage confirmed / wheels 1 of 3")==1);
        // Single contact on the left, right already burst and uncontacted: only the left is retried.
        readTyreCase(1,0,1,1);
        expect(rbBurstCalls==1 && rbBursts[0]==1 && rbBursts[1]==1);
        settle();expect(rbBurstCalls==1);
        // Contacted wheel already confirmed: no retry, no log.
        readTyreCase(1,1,0,1);
        expect(!rbBurstCalls && !roadblock.tyreCheckAt && count("Roadblock / partial tyre damage confirmed")==0);
        // Unknown tyre state: no retry and no damage verdict either way.
        const auto savedExists=vh::runtime.exists;
        vh::runtime.exists=[](uint64_t id)->BOOL{return id!=Roadblock::tyreState;};
        readTyreCase(3,0,0,1);
        vh::runtime.exists=savedExists;
        expect(!rbBurstCalls && !roadblock.tyreCheckAt && !roadblock.burstRetried);
        expect(count("Roadblock / no tyre damage confirmed")==0 && count("Roadblock / partial tyre damage confirmed")==0);
        roadblock.car={};roadblock.burstMask=0;roadblock.tyreCheckAt=0;roadblock.burstRetried=false;
    }
    vh::runtime.spawnObject=previousSpawnObject;vh::runtime.spawn=previousSpawn;vh::runtime.call=previousCall;
    trafficStop={};patrolIntel={};padPosition=oldPad;officerPosition=savedOfficer;
    expect(serviceDispatches.empty());
    puts("Roadblock simulated: site survey (kerbs, rails, median, opposing carriageway, bridge, junction), both logged offsets, "
         "narrow and wide, 1-5 staggered units, solid movable barricades, traffic and loading waits, failed deployments, "
         "tyre hits and recheck, misses, despawn, ownership and cleanup.");
}
