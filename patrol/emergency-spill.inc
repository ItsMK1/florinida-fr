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
    Vehicle cached{},sampled{};
    Vector3 leftLocal{},rightLocal{};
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
        if(vh::runtime.exists(0x3893EDB145357016ull) && vh::runtime.exists(0xCB97E35A7D305AF1ull) &&
           vh::runtime.exists(0xD3651963B68394E5ull)){
            for(auto name:anchors){
                const int index=GET_ENTITY_BONE_INDEX_BY_NAME(car,static_cast<int>(style(name)));
                if(index<=0 || index>=1024 || std::find(indices,indices+count,index)!=indices+count)continue;
                const auto world=GET_WORLD_POSITION_OF_ENTITY_BONE(car,index);
                if(!std::isfinite(world.x) || !std::isfinite(world.y) || !std::isfinite(world.z))continue;
                const auto p=GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(car,world);
                if(!(std::abs(p.x)<=width*.5f && std::abs(p.y)<=1.5f && std::abs(p.z-top)<=.35f))continue;
                if(std::any_of(points,points+count,[&](Vector3 prior){return distance(prior,p)<.025f;}))continue;
                indices[count]=index;points[count++]=p;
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
        const float y=measured?(lo.y+hi.y)*.5f:0.f,z=measured?(lo.z+hi.z)*.5f:top;
        leftLocal={measured?lo.x:-width*.4f,y,z,0};
        rightLocal={measured?hi.x:width*.4f,y,z,0};
        sampled=car;
        char line[128];
        sprintf_s(line,"Lighting / roof anchors %d of %zu / %s / x %.2f..%.2f y %.2f z %.2f",
                  count,std::size(anchors),measured?"measured":"bounds fallback",leftLocal.x,rightLocal.x,y,z);
        fleetSample(line);
    }

    // Only the script fiber may submit world lights. The renderer publishes
    // the last completed 16-cell detector strip, ordered left to right on
    // the car even when viewing it from the front. Never wait on its fence.
    Vehicle lightCar{};
    unsigned lightLevel=0,mode=0;
    ULONGLONG acceptFrom=0,nextReport=0;
    unsigned missing=0,stale=0,dark=0,hits[4]{},oldest=0;
    void surfaceLights(Vehicle issued,unsigned level,unsigned selected,ULONGLONG now){
        const bool scene=selected==unsigned(Pattern::Scene);
        // Keep counters from a previous pattern out of the Scene diagnostics.
        const bool changed=issued!=lightCar || level!=lightLevel || selected!=mode;
        if(changed || now>=nextReport){
            if(missing || stale || dark || hits[0] || hits[1] || hits[2] || hits[3]){
                char line[200];
                sprintf_s(line,"Lighting / world draws red %u blue %u amber %u white %u / dark %u missing %u stale %u oldest %u ms / mode %u level %u",
                          hits[0],hits[1],hits[2],hits[3],dark,missing,stale,oldest,mode,lightLevel);
                fleetSample(line);
            }
            missing=stale=dark=oldest=0;
            for(auto& hit:hits)hit=0;
            nextReport=now+4000;
        }
        if(changed || (!scene && !submitted)){
            lightCar=issued;lightLevel=level;mode=selected;
            acceptFrom=now;
        }
        constexpr int rgb[][3]{{255,12,8},{12,58,255},{255,132,12},{242,248,255}};
        // Keep High's 11 m reach, with less intensity than Test 35 (3.5).
        // Scene overlaps two white sources near the front bumper.
        constexpr float ranges[]{0,4.f,8.f,11.f},power[]{0,.5f,2.f,3.f};
        auto emit=[&](int c,Vector3 local,float spread=1.f){
            const auto point=GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(issued,local);
            if(!std::isfinite(point.x) || !std::isfinite(point.y) || !std::isfinite(point.z))return;
            vh::invoke<void>(draw,point,rgb[c][0],rgb[c][1],rgb[c][2],ranges[level]*spread,power[level]);
            ++hits[c];
        };
        if(scene){
            // Stock 4a25766d has steady amber rear and white takedowns.
            // Draw both faces every frame, even with the roof off camera.
            // Two pools in front approximate the push bar and work lights.
            emit(2,{0,tail-1.1f,.65f,0},.7f);
            emit(3,{0,nose+1.5f,.55f,0},.55f);
            emit(3,{0,nose+6.f,.65f,0});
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
        const bool cruise=mode==unsigned(Pattern::Cruise);
        const bool rear=!cruise && amber>=2,front=!cruise && white>=2;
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
        if(rear)emit(2,{0,-3.6f,.65f,0});
        if(front)emit(3,{0,4.8f,.65f,0});
        if(!active && !front && !rear)++dark;
    }
    bool frame(bool duty, Vehicle issued, unsigned level, ULONGLONG now) {
        const auto submit=barProjection.load();
        const unsigned selected=dutySiren.patternFor(issued);
        const bool scene=selected==unsigned(Pattern::Scene);
        const bool projector=duty && level && level<=3 && issued.valid() && submit && vh::runtime.exists(project);
        bool projected=false,world=false;
        if((projector || scene) && prepare(duty,issued,level,now)){
            const auto left=GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(issued,leftLocal);
            const auto right=GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(issued,rightLocal);
            const auto gap=distance(left,right);
            if(std::isfinite(gap) && std::abs(gap-span)<=.1f){
                projected=projector && projectBar(submit,issued,left,right,scene?level|0x100u:level);
                world=(scene || projected) && vh::runtime.exists(draw);
                if(world)surfaceLights(issued,level,selected,now);
            }
        }
        if(submit && submitted && !projected)submit(0,0,0,0,0,0);
        submitted=projected;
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
            const auto roof=model==::fleet::montagne.model?montagnePart(issued,roofSlot):
                vh::invoke<unsigned>(getPart,issued,roofSlot);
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
            // Part and model checks continue every 500 ms. Bone queries only
            // run once per issued vehicle, including across siren mode changes.
            if(sampled!=issued)sampleRoof(issued,width,hi.z);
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
