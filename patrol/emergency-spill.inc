// Project the issued roof bar. The HUD samples the current scene for flash
// colour and brightness. The siren switch alone says nothing about LED phase.
struct EmergencySpill {
    static constexpr uint64_t draw=0xF206D80B2D261FB3ull;
    static constexpr uint64_t project=0x3374F13934AF2850ull,occluded=0x7B9BA9DBEBFE7717ull;
    static bool screen(Vector3 world,float& x,float& y){
        alignas(16) float u[4]{},v[4]{};
        if(!vh::invoke<bool>(project,world,u,v) || !(u[0]>=0 && u[0]<=1 && v[0]>=0 && v[0]<=1))return false;
        x=u[0];y=v[0];return true;
    }
    bool submitted=false;
    Vehicle submittedCar{};
    unsigned submittedMode=0;
    Vehicle cached{},sampled{};
    bool hardware=false;
    Vehicle proofCar{};
    unsigned proofMode=0,proofLevel=0;
    ULONGLONG confirmedUntil=0;
    Vector3 leftLocal{},rightLocal{};
    float hoodRow=0,tailRow=0;
    float span=0.f,nose=0.f,tail=0.f;
    ULONGLONG recheck=0;
    const char* status=nullptr;
    void reportOnce(const char* text){
        if(status!=text){status=text;fleetSample(text);}
    }
    // Roofbar Siren 1 (b7ec0dd7), lamp group cc885907. These are attachment
    // positions only. The same hardware supports several flash patterns.
    void sampleRoof(Vehicle car,float width,float top) {
        static constexpr const char* anchors[]{
            "roof_siren1","roof_siren2","roof_siren3","roof_siren4","roof_siren5","roof_siren6",
            "roof_siren7","roof_siren8","roof_siren9","roof_siren10","roof_siren11","roof_siren12",
            "roof_siren_m","roof_siren_m1","roof_siren_m2","roof_siren_m3"};
        Vector3 points[std::size(anchors)]{};
        int indices[std::size(anchors)]{},count=0;
        // Scene maps 2/3/m/m1 to white and 8/9 to amber. Retain the
        // two rows separately for live orientation checks on each kit.
        float whiteY=0,amberY=0;
        unsigned whites=0,ambers=0;
        if(vh::runtime.exists(0x3893EDB145357016ull) && vh::runtime.exists(0xCB97E35A7D305AF1ull) &&
           vh::runtime.exists(0xD3651963B68394E5ull)){
            for(size_t slot=0;slot<std::size(anchors);++slot){
                const auto name=anchors[slot];
                const int index=GET_ENTITY_BONE_INDEX_BY_NAME(car,static_cast<int>(style(name)));
                if(index<=0 || index>=1024 || std::find(indices,indices+count,index)!=indices+count)continue;
                const auto world=GET_WORLD_POSITION_OF_ENTITY_BONE(car,index);
                if(!std::isfinite(world.x) || !std::isfinite(world.y) || !std::isfinite(world.z))continue;
                const auto p=GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(car,world);
                if(!(std::abs(p.x)<=width*.5f && std::abs(p.y)<=1.5f && std::abs(p.z-top)<=.35f))continue;
                if(std::any_of(points,points+count,[&](Vector3 prior){return distance(prior,p)<.025f;}))continue;
                indices[count]=index;points[count++]=p;
                if(slot==1 || slot==2 || slot==12 || slot==13){whiteY+=p.y;++whites;}
                if(slot==7 || slot==8){amberY+=p.y;++ambers;}
            }
        }
        auto lo=points[0],hi=points[0];
        for(int i=1;i<count;++i){
            const auto p=points[i];
            lo.x=(std::min)(lo.x,p.x);lo.y=(std::min)(lo.y,p.y);lo.z=(std::min)(lo.z,p.z);
            hi.x=(std::max)(hi.x,p.x);hi.y=(std::max)(hi.y,p.y);hi.z=(std::max)(hi.z,p.z);
        }
        const bool measured=count>=4 && lo.x< -width*.15f && hi.x>width*.15f &&
            hi.y-lo.y<=.45f && hi.z-lo.z<=.20f;
        const bool changed=sampled!=car || hardware!=measured;
        sampled=car;hardware=measured;
        if(!measured){
            reportOnce("Lighting / roof anchors unconfirmed / stock lamps only");
            return;
        }
        const float y=(lo.y+hi.y)*.5f,z=(lo.z+hi.z)*.5f;
        leftLocal={lo.x,y,z,0};
        rightLocal={hi.x,y,z,0};
        // Local +Y is always the hood. Equipment can list the two faces
        // in either order. Use their measured locations, even on a rotated car.
        hoodRow=tailRow=y;
        if(whites==4 && ambers==2){
            hoodRow=(std::max)(whiteY/whites,amberY/ambers);
            tailRow=(std::min)(whiteY/whites,amberY/ambers);
        }
        if(!changed)return;
        char line[160];
        if(whites==4 && ambers==2){
            const float dy=whiteY/whites-amberY/ambers;
            sprintf_s(line,"Lighting / Scene rows / white minus amber Y %.3f m / %s",dy,
                      dy>.025f?"white nearer hood":dy<-.025f?"white nearer trunk":"indistinct");
            fleetSample(line);
        }
        sprintf_s(line,"Lighting / roof anchors %d of %zu / %s / x %.2f..%.2f y %.2f z %.2f",
                  count,std::size(anchors),"measured",leftLocal.x,rightLocal.x,y,z);
        fleetSample(line);
    }

    // Only the script fiber may submit world lights. The renderer publishes
    // the last completed 16-cell detector strip, ordered left to right on
    // the car even when viewing it from the front. Never wait on its fence.
    Vehicle lightCar{};
    unsigned lightLevel=0,mode=0;
    ULONGLONG acceptFrom=0,nextReport=0;
    unsigned missing=0,stale=0,dark=0,hits[4]{},oldest=0;
    static constexpr uint64_t frameCount=0x030EFF3E882056A7ull;
    unsigned lastFrame=0,missedFrames=0,callbackFrame=0,callbackGaps=0,noWorld=0;
    unsigned callbacks=0,longestGap=0;
    void surfaceLights(Vehicle issued,unsigned level,unsigned selected,ULONGLONG now){
        const bool scene=selected==unsigned(Pattern::Scene);
        // Keep counters from a previous pattern out of the Scene diagnostics.
        const bool changed=issued!=lightCar || level!=lightLevel || selected!=mode;
        if(changed || now>=nextReport){
            if(missing || stale || dark || hits[0] || hits[1] || hits[2] || hits[3]){
                char line[360];
                sprintf_s(line,"Lighting / world draws red %u blue %u amber %u white %u / dark %u missing %u stale %u oldest %u ms / mode %u level %u / skipped game frames %u / script gaps %u / ticks without world %u / callbacks %u / longest gap %u",
                          hits[0],hits[1],hits[2],hits[3],dark,missing,stale,oldest,mode,lightLevel,missedFrames,callbackGaps,noWorld,callbacks,longestGap);
                fleetSample(line);
            }
            missing=stale=dark=oldest=missedFrames=callbackGaps=noWorld=0;
            callbacks=longestGap=0;
            for(auto& hit:hits)hit=0;
            nextReport=now+4000;
        }
        const bool cruise=selected==unsigned(Pattern::Cruise);
        if(changed || (!scene && !submitted)){
            lightCar=issued;lightLevel=level;mode=selected;
            acceptFrom=now;
        }
        constexpr int rgb[][3]{{255,12,8},{12,58,255},{255,132,12},{242,248,255}};
        // Increase reach without adding extra glare to the overlapping work lights.
        constexpr float ranges[]{0,4.f,9.f,14.f},power[]{0,.5f,2.f,3.f};
        auto emit=[&](int c,Vector3 local,float spread=1.f){
            const auto point=GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(issued,local);
            if(!std::isfinite(point.x) || !std::isfinite(point.y) || !std::isfinite(point.z))return;
            vh::invoke<void>(draw,point,rgb[c][0],rgb[c][1],rgb[c][2],ranges[level]*spread,power[level]);
            ++hits[c];
        };
        if(cruise){
            // Stock 88d44275 has steady left red and right blue end lamps.
            // Never drop or swap them as the camera crosses the vehicle.
            auto left=leftLocal,right=rightLocal;
            left.x-=.22f;right.x+=.22f;left.z+=.14f;right.z+=.14f;
            emit(0,left);emit(1,right);
            return;
        }
        if(scene){
            // Stock 4a25766d has steady amber rear and white takedowns.
            // Keep both faces steady through short camera or readback gaps.
            // Two pools in front approximate the push bar and work lights.
            emit(2,{0,tail-1.1f,.65f,0},.7f);
            emit(3,{0,nose+1.5f,.55f,0},.55f);
            emit(3,{0,nose+6.f,.65f,0});
            // The ground lights beyond the bumpers cannot illuminate the
            // roof at Low. Keep each face local to its own side of the bar.
            const float z=leftLocal.z+.14f;
            emit(2,{0,tailRow-.32f,z,0},.18f);
            emit(3,{0,hoodRow+.32f,z,0},.18f);
            return;
        }
        const auto read=lampReader.load();
        if(!read)return;
        unsigned char strip[64]{};
        const auto stamp=read(strip,sizeof(strip));
        if(!stamp){++missing;return;}
        if(stamp<=now)oldest=(std::max)(oldest,unsigned(now-stamp));
        if(stamp<acceptFrom || stamp>now || now-stamp>100){++stale;return;}
        int side[2][2]{},amber=0,white=0;
        for(int i=0;i<16;++i){
            const auto* cell=strip+i*4;
            for(int c=0;c<2;++c)if(cell[c]>=64)side[i/8][c]+=cell[c];
            if(cell[2]>=128)++amber;
            // Bright coloured LEDs clip to white in the centre. Require
            // separate neutral cells before lighting the road ahead.
            if(cell[3]>=128 && (std::max)({cell[0],cell[1],cell[2]})<64)++white;
        }
        const bool rear=amber>=2,front=white>=2;
        bool active=false;
        for(int i=0;i<2;++i){
            if(!side[i][0] && !side[i][1])continue;
            auto p=i?rightLocal:leftLocal;
            p.x+=i?.22f:-.22f;p.z+=.14f;
            emit(side[i][1]>side[i][0]?1:0,p);
            active=true;
        }
        // Place the pools beyond the bumpers in vehicle space. Like the
        // helicopter's ground light, these are point lights, not lens flares.
        if(rear)emit(2,{0,tail-1.1f,.65f,0});
        if(front)emit(3,{0,nose+1.5f,.65f,0});
        if(!active && !front && !rear)++dark;
    }
    // A preset alone cannot prove a bar is still there. Start without
    // synthetic light so it cannot supply its own first positive sample.
    bool steadySource(bool scene,ULONGLONG now,bool projected){
        // A skipped callback says nothing about the lamps. Require fresh
        // evidence, but don't let a slow host extend a blackout indefinitely.
        auto read=lampReader.load();
        if(projected && read){
            unsigned char strip[64]{};
            const auto stamp=read(strip,sizeof(strip));
            if(stamp && stamp>=acceptFrom && stamp<=now && now-stamp<=100){
                unsigned left=0,right=0,amber=0,white=0;
                for(int i=0;i<16;++i){
                    auto cell=strip+4*i;
                    if(i<8 && cell[0]>=128)++left;
                    if(i>=8 && cell[1]>=128)++right;
                    if(cell[2]>=128)++amber;
                    if(cell[3]>=128)++white;
                }
                if(scene?(amber>=2 || white>=2):(left && right))confirmedUntil=stamp+450;
            }
        }
        return confirmedUntil>now;
    }
    bool frame(bool duty, Vehicle issued, unsigned level, ULONGLONG now) {
        const auto submit=barProjection.load();
        const unsigned selected=dutySiren.patternFor(issued);
        const bool scene=selected==unsigned(Pattern::Scene);
        const bool steady=scene || selected==unsigned(Pattern::Cruise);
        // Count script opportunities separately from accepted world submissions.
        // Resume sampling on the first draw after a siren or pattern change.
        const bool active=duty && level && level<=3 && issued.valid();
        const bool projector=active && submit && vh::runtime.exists(project);
        const bool track=active && (steady || projector) && vh::runtime.exists(frameCount);
        const unsigned tick=track?vh::invoke<unsigned>(frameCount):0;
        const bool continuing=track && issued==lightCar && selected==mode && level==lightLevel;
        if(!continuing)lastFrame=callbackFrame=0;
        // Brightness changes do not detach the bar. Carry only unexpired
        // steady evidence across a level change on this car and pattern.
        if(!active || issued!=proofCar || selected!=proofMode || level!=proofLevel){
            if(!active || issued!=proofCar || selected!=proofMode || !steady)confirmedUntil=0;
            proofCar=active?issued:Vehicle{};proofMode=selected;proofLevel=level;
            acceptFrom=now;
        }
        // Different F2 patterns can have identical brightness and clock ticks.
        // Retire even in-flight masks from the last pattern or patrol unit.
        if(submit && submitted && (issued!=submittedCar || selected!=submittedMode)){
            submit(0,0,0,0,0,0);
            submitted=false;
        }
        bool projected=false,world=false;
        const bool ready=(projector || steady) && prepare(duty,issued,level,now);
        if(!ready){confirmedUntil=0;acceptFrom=now+1;proofCar={};}
        if(ready){
            const auto left=GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(issued,leftLocal);
            const auto right=GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(issued,rightLocal);
            const auto gap=distance(left,right);
            if(std::isfinite(gap) && std::abs(gap-span)<=.1f){
                projected=projector && projectBar(submit,issued,left,right,scene?level|0x100u:level);
                world=(steady?steadySource(scene,now,projected):projected) && vh::runtime.exists(draw);
                if(world)surfaceLights(issued,level,selected,now);
            }
        }
        if(track && (world || (continuing && lastFrame && cached==issued))){
            ++callbacks;
            if(callbackFrame && tick>callbackFrame){
                const unsigned gap=tick-callbackFrame-1;
                callbackGaps+=gap;
                longestGap=(std::max)(longestGap,gap);
            }
        }
        if(track && world){
            if(lastFrame && tick>lastFrame)missedFrames+=tick-lastFrame-1;
            lastFrame=callbackFrame=tick;
        }else if(continuing && lastFrame && cached==issued){
            ++noWorld;callbackFrame=tick;
        }else lastFrame=callbackFrame=0;
        if(submit && submitted && !projected)submit(0,0,0,0,0,0);
        submitted=projected;
        if(projected){submittedCar=issued;submittedMode=selected;}
        return projected || world;
    }
    bool prepare(bool duty,Vehicle issued,unsigned level,ULONGLONG now) {
        if(!duty || !level || level>3 || !issued.valid()
           || !exists(issued) || !vh::invoke<bool>(PatrolSiren::lights,issued)){
            cached={};status=nullptr;
            return false;
        }
        if(issued!=cached || now>=recheck) {
            cached=issued;
            recheck=now+500;
            span=0.f;
            const auto model=vh::invoke<uint64_t>(modelOf,issued);
            if(model!=::fleet::marked[0].model && model!=::fleet::montagne.model)return false;
            // An empty live equipment slot must not fall back to the
            // Montagne's factory preset, which still lists the removed bar.
            const auto roof=fittedSlot(issued,roofSlot);
            if(roof!=::fleet::roofBar){
                reportOnce("Lighting / roof bar unconfirmed");return false;
            }
            Vector3 lo{},hi{};
            if(!RecoveryUnit::modelDimensions(model,lo,hi)){
                reportOnce("Lighting / dimensions unavailable");return false;
            }
            const float width=hi.x-lo.x;
            if(width<1.4f || width>3.2f || hi.z<.3f || hi.z>2.6f){
                reportOnce("Lighting / dimensions out of range");return false;
            }
            // A collision can detach the assembly without changing the car.
            sampleRoof(issued,width,hi.z);
            if(!hardware)return false;
            nose=hi.y;tail=lo.y;
            span=rightLocal.x-leftLocal.x;
        }
        return span>0.f;
    }
    bool projectBar(BarProjection submit,Vehicle issued,Vector3 left,Vector3 right,unsigned level){
        if(vh::runtime.exists(occluded) && vh::invoke<bool>(occluded,issued))return false;
        float x1,y1,x2,y2,x3,y3;
        auto below=left;below.z-=.2f;
        if(!screen(left,x1,y1) || !screen(right,x2,y2) || !screen(below,x3,y3))return false;
        // Screen-height units. Never reuse a last-known position while the
        // car is behind the camera, out of frame or hidden by scenery.
        const float radius=std::abs(y3-y1);
        if(!(radius>.0005f && radius<.09f) || (x1==x2 && y1==y2))return false;
        submit(x1,y1,x2,y2,radius,level);
        reportOnce("Lighting / visible roof bar projected");
        return true;
    }
};
