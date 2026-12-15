namespace lightProbe {
using namespace patrol;
uint64_t id=0,result[16]{},model=::fleet::montagne.model;
std::vector<uint64_t> cells;
unsigned calls=0,frames=0,reads=0,resets=0;
bool available=true,alive=true,bar=true,lit=true,validBounds=true,badPos=false;
unsigned gameTick=1,expectedLevel=1,maskReads=0;
bool hidden=false,outOfFrame=false;
enum class Anchors { Unavailable, Valid, Duplicate, OneSide, BadHeight, BadRow, Invalid, Forward, Reversed };
Anchors anchors=Anchors::Unavailable;
unsigned lookups=0,boneReads=0;
float projectedLeft=0,projectedRight=0,projectedY=0,worldX=0;
struct Light {Vector3 p;int r,g,b;float range,power;};
std::vector<Light> draws;
unsigned char strip[64]{};
uint64_t stamp=0;
uint64_t readMask(unsigned char* dst,unsigned size){
    ++maskReads;
    expect(size==sizeof(strip));
    std::memcpy(dst,strip,sizeof(strip));
    return stamp;
}
void receive(float x1,float y1,float x2,float y2,float radius,unsigned level){
    if(!level){++resets;return;}
    expect(level==expectedLevel && x1<.5f && x2>.5f && y1==y2 && std::abs(radius-.02f)<.00001f);
    projectedLeft=x1;projectedRight=x2;projectedY=y1;
    ++frames;
}
void begin(uint64_t native){id=native;cells.clear();++calls;}
void push(uint64_t cell){cells.push_back(cell);}
uint64_t* call(){
    std::memset(result,0,sizeof(result));
    switch(id){
        case EmergencySpill::frameCount:result[0]=gameTick;break;
        case EmergencySpill::draw:{
            expect(cells.size()==7);
            Light light{};
            std::memcpy(&light.p,cells.data(),sizeof(Vector3));
            light.r=int(cells[2]);light.g=int(cells[3]);light.b=int(cells[4]);
            std::memcpy(&light.range,&cells[5],sizeof(float));
            std::memcpy(&light.power,&cells[6],sizeof(float));
            draws.push_back(light);break;
        }
        case 0xD1F0E9882BD42914ull:result[0]=alive;break;
        case PatrolSiren::lights:result[0]=lit;break;
        case modelOf:result[0]=model;++reads;break;
        case getPart:expect(cells.at(2)==roofSlot);result[0]=bar?::fleet::roofBar:0;break;
        case RecoveryUnit::bounds:
            if(validBounds){
                float lo[]{-1.1f,-2.5f,-.5f},hi[]{1.1f,2.5f,1.5f};
                std::memcpy(reinterpret_cast<void*>(cells.at(1)),lo,sizeof(lo));
                std::memcpy(reinterpret_cast<void*>(cells.at(2)),hi,sizeof(hi));
            }
            break;
        case 0x3893EDB145357016ull:{
            // Attachment hashes from the stock group, including all four centre lamps.
            constexpr unsigned names[]{0xa8366104,0xbab005f7,0x123334f8,0x2366d75f,0xf58e7bb3,0x06eb1e68,
                                       0x5a64c55a,0x744af926,0x3df80c81,0x81063f98,0x261509b7,0x5b71746f,
                                       0x3dcfbead,0x0d756428,0x9fc888cc,0xc4f8d32c};
            expect(anchors!=Anchors::Unavailable && unsigned(cells.at(2))==names[lookups%16]);
            const unsigned i=lookups++%16;
            if(anchors==Anchors::Forward || anchors==Anchors::Reversed)result[0]=21+i;
            else result[0]=i<3?21+i:i==12?24:i==4?21:i==5?0:i==6?65535:UINT_MAX;
            break;
        }
        case 0xCB97E35A7D305AF1ull:{
            const unsigned i=unsigned(cells.at(2))-21;
            if(anchors==Anchors::Forward || anchors==Anchors::Reversed){
                const bool white=i==1 || i==2 || i==12 || i==13;
                const float y=white==(anchors==Anchors::Forward)?.10f:-.10f;
                const Vector3 world{10.f-y,19.4f+.08f*i,3.4f,0};
                std::memcpy(result,&world,sizeof(world));break;
            }
            expect(i<4);++boneReads;
            float x=-.65f+.45f*i,y=.28f,z=1.4f;
            if(anchors==Anchors::OneSide)x=.1f+.2f*i;
            if(anchors==Anchors::Duplicate && i==2)x=-.2f;
            if(anchors==Anchors::BadHeight && !i)z=1.7f;
            if(anchors==Anchors::BadRow && !i)y=-.5f;
            if(anchors==Anchors::Invalid && !i)x=std::numeric_limits<float>::quiet_NaN();
            // The vehicle is at (10,20,2), rotated by 90 degrees.
            const Vector3 world{10.f-y,20.f+x,2.f+z,0};
            std::memcpy(result,&world,sizeof(world));break;
        }
        case 0xD3651963B68394E5ull:{
            Vector3 world{};
            std::memcpy(&world,cells.data()+2,sizeof(world));
            expect(std::isfinite(world.y));
            const Vector3 loc{world.y-20.f,10.f-world.x,world.z-2.f,0};
            std::memcpy(result,&loc,sizeof(loc));break;
        }
        case 0x4F1ED7B7E7660CD7ull:{
            Vector3 loc{};
            std::memcpy(&loc,cells.data()+2,sizeof(loc));
            const Vector3 world{10.f-loc.y,20.f+loc.x,2.f+loc.z,0};
            if(!badPos)std::memcpy(result,&world,sizeof(world));
            break;
        }
        case EmergencySpill::occluded:result[0]=hidden;break;
        case EmergencySpill::project:{
            expect(cells.size()==4);
            Vector3 world{};
            std::memcpy(&world,cells.data(),sizeof(world));
            worldX=world.x;
            expect(world.z>=3.19f && world.z<=3.51f);
            *reinterpret_cast<float*>(cells[2])=.5f+.1f*(world.y-20.f);
            *reinterpret_cast<float*>(cells[3])=.8f-.1f*world.z;
            result[0]=!outOfFrame;
            break;
        }
        default:expect(false && "unexpected native or state write");
    }
    return result;
}
void run(){
    vh::runtime.exists=[](uint64_t native)->BOOL{
        if(native==0x3893EDB145357016ull)return anchors!=Anchors::Unavailable;
        return available || native!=EmergencySpill::project;
    };
    vh::runtime.begin=begin;vh::runtime.push=push;vh::runtime.call=call;
    EmergencySpill spill;
    Vehicle a{30,1},b{30,2};
    expect(!spill.frame(true,a,1,0));
    configureBarProjection(receive);
    spill.frame(false,a,1,0);spill.frame(true,a,0,0);spill.frame(true,{},1,0);spill.frame(true,a,4,0);
    available=false;spill.frame(true,a,1,0);available=true;
    expect(calls==0);
    alive=false;spill.frame(true,a,1,1);alive=true;
    lit=false;spill.frame(true,a,1,2);lit=true;
    expect(frames==0 && reads==0);
    anchors=Anchors::Valid;
    spill.frame(true,a,1,3);expect(frames==1 && reads==1);
    expectedLevel=2;spill.frame(true,a,2,200);expect(frames==2 && reads==1);
    expectedLevel=3;spill.frame(true,a,3,470);expect(frames==3 && reads==1);
    bar=false;spill.frame(true,a,3,503);expect(frames==3 && reads==2 && resets==1);
    bar=true;model=1;spill.frame(true,b,3,510);expect(frames==3 && reads==3);
    model=::fleet::marked[0].model;spill.frame(true,a,3,511);expect(frames==4);
    badPos=true;spill.frame(true,a,3,512);expect(frames==4 && resets==2);badPos=false;
    validBounds=false;spill.frame(true,b,3,513);expect(frames==4);validBounds=true;
    lit=false;spill.frame(true,b,3,514);expect(frames==4);lit=true;
    spill.frame(true,b,3,515);expect(frames==5);
    spill.frame(false,b,3,516);expect(frames==5 && resets==3);
    setEmergencySpill(3);lastFleetCar=b;
    drawEmergencySpill(true);expect(frames==6 && emergencySpillActive());
    setEmergencySpill(1);expectedLevel=1;
    expect(!emergencySpillActive());
    drawEmergencySpill(true);expect(frames==7 && emergencySpillActive());
    lit=false;drawEmergencySpill(true);expect(frames==7 && !emergencySpillActive() && resets==4);
    lit=true;setEmergencySpill(2);expectedLevel=2;
    drawEmergencySpill(true);expect(frames==8 && emergencySpillActive());
    hidden=true;drawEmergencySpill(true);expect(frames==8 && !emergencySpillActive() && resets==5);
    hidden=false;drawEmergencySpill(true);expect(frames==9 && emergencySpillActive());
    outOfFrame=true;drawEmergencySpill(true);expect(frames==9 && !emergencySpillActive() && resets==6);
    outOfFrame=false;drawEmergencySpill(true);
    drawEmergencySpill(false);expect(frames==10 && !emergencySpillActive() && resets==7);
    setEmergencySpill(0);drawEmergencySpill(true);expect(frames==10 && !emergencySpillActive());
    setEmergencySpill(42);expect(emergencySpill()==0);
    auto closeFloat=[](float x,float y){return std::abs(x-y)<.00001f;};
    expect(lookups && boneReads);
    lookups=boneReads=0;
    anchors=Anchors::Valid;expectedLevel=2;
    EmergencySpill probe;
    fleetSamples.clear();
    expect(probe.frame(true,a,2,0));
    expect(closeFloat(projectedLeft,.435f) && closeFloat(projectedRight,.570f) && closeFloat(projectedY,.46f) && closeFloat(worldX,9.72f));
    expect(probe.frame(true,a,2,510));
    lit=false;expect(!probe.frame(true,a,2,520));lit=true;
    expect(probe.frame(true,a,2,530));
    expect(lookups==48 && boneReads==12);
    expect(std::count_if(fleetSamples.begin(),fleetSamples.end(),[](const auto& line){
        return line.find("Lighting / roof anchors 4 of 16 / measured")==0;
    })==1);
    model=::fleet::montagne.model;
    expect(probe.frame(true,b,2,540) && lookups==64 && boneReads==16 && closeFloat(worldX,9.72f));
    for(auto source:{Anchors::Duplicate,Anchors::OneSide,Anchors::BadHeight,Anchors::BadRow,Anchors::Invalid}){
        anchors=source;
        EmergencySpill rejected;
        const unsigned before=lookups;
        expect(!rejected.frame(true,a,2,0));
        expect(!rejected.frame(true,a,2,505));
        expect(lookups==before+32);
    }
    puts("PASS. Rotated roof anchors, repeated hardware checks and rejection of missing or inconsistent points.");
    expect(draws.empty());
    configureBarProjection(receive,readMask);
    anchors=Anchors::Valid;
    for(auto test:{Anchors::Forward,Anchors::Reversed}){
        anchors=test;
        EmergencySpill geometry;
        const auto before=fleetSamples.size();
        geometry.sampleRoof(a,2.2f,1.5f);
        expect(geometry.hardware && fleetSamples.size()>before);
        expect(geometry.hoodRow>.09f && geometry.tailRow<-.09f);
        expect(fleetSamples[before].find(test==Anchors::Forward?"white nearer hood":"white nearer trunk")!=std::string::npos);
    }
    anchors=Anchors::Valid;
    EmergencySpill ground;
    const auto savedSiren=dutySiren;
    dutySiren.driverCar=a;
    dutySiren.pattern=unsigned(Pattern::Cruise);
    strip[4]=strip[4*14+1]=255;
    strip[7]=strip[4*14+3]=255; // clipped cores
    float range=0,power=0;
    for(unsigned level:{1u,2u,3u}){
        expectedLevel=level;
        const auto now=level*1000;
        stamp=now-30;
        draws.clear();
        expect(ground.frame(true,a,level,now) && draws.empty());
        draws.clear();
        stamp=now;
        expect(ground.frame(true,a,level,now+50) && draws.size()==2);
        const auto l=draws[0],r=draws[1];
        expect(l.r==255 && r.b==255 && l.p.y<19.3f && r.p.y>20.7f && l.p.z>3.4f);
        constexpr float expectedRange[]{0,4.f,9.f,14.f};
        expect(l.range==expectedRange[level] && l.range>range && l.power>power && r.range==l.range && r.power==l.power);
        range=l.range;power=l.power;
    }
    draws.clear();
    gameTick=4;badPos=true;
    expect(!ground.frame(true,a,3,3090) && ground.noWorld==1 && ground.callbackGaps==2);
    gameTick=5;badPos=false;
    hidden=true;
    expect(ground.frame(true,a,3,3101) && draws.size()==2);
    expect(ground.missedFrames==3 && ground.callbackGaps==2);
    expect(ground.longestGap==2 && ground.callbacks==3);
    hidden=false;draws.clear();
    std::memset(strip,0,sizeof(strip));stamp=3120;
    expect(ground.frame(true,a,3,3130) && draws.size()==2 && maskReads);
    dutySiren.pattern=unsigned(Pattern::Scene);
    // Test 35's steady Scene lights flickered when the strip went dark,
    // went stale, or picked up red/blue from the surrounding scene.
    strip[2]=strip[6]=255;
    auto scene=[&](unsigned level,unsigned now){
        expectedLevel=level|0x100u;
        draws.clear();
        if(now<=3160)stamp=now;
        expect(ground.frame(true,a,level,now) && draws.size()==5);
        expect(draws[3].g==132 && draws[4].g==248 && draws[3].p.x>draws[4].p.x && draws[3].p.z>3.4f);
        expect(draws[0].g==132 && draws[0].p.x>13.f);
        expect(draws[1].g==248 && draws[1].p.x<7.f && draws[1].p.x>4.f);
        expect(draws[2].g==248 && draws[2].p.x<3.f);
        expect(draws[1].p.z<3.f && draws[2].p.z<3.f);
        return draws[2].power;
    };
    const auto low=scene(1,3140);
    strip[4]=strip[4*14+1]=255;stamp=3150;
    const auto medium=scene(2,3150);
    const auto high=scene(3,3160);
    expect(low<1.f && low<medium && medium<high && high<3.5f);
    hidden=true;scene(3,3170);hidden=false;
    outOfFrame=true;scene(3,3180);outOfFrame=false;
    stamp=1;scene(3,3190);
    configureBarProjection(nullptr);available=false;scene(3,3200);
    draws.clear();lit=false;expect(!ground.frame(true,a,3,3210) && draws.empty());lit=true;
    expect(!ground.frame(true,a,0,3211) && draws.empty());
    expect(!ground.frame(false,a,3,3212) && draws.empty());
    configureBarProjection(receive,readMask);available=true;expectedLevel=3;
    std::memset(strip,0,sizeof(strip));strip[2]=strip[6]=255;
    dutySiren.pattern=unsigned(Pattern::Pursuit);
    stamp=3230;
    expect(ground.frame(true,a,3,3230) && draws.size()==1 && draws[0].p.x>13);
    expect(ground.callbacks==1 && !ground.longestGap);
    gameTick+=4;
    expect(std::any_of(fleetSamples.begin(),fleetSamples.end(),[](const auto& line){
        return line.find("Lighting / world draws red 0 blue 0 amber 10 white 15 / dark 0 missing 0 stale 0 oldest 0 ms / mode 2 level 3")==0;
    }));
    draws.clear();std::memset(strip,0,sizeof(strip));
    strip[4]=strip[7]=strip[8]=strip[11]=255;
    stamp=3240;
    expect(ground.frame(true,a,3,3250) && draws.size()==1 && draws[0].r==255 && draws[0].p.y<20);
    expect(ground.callbacks==2 && ground.longestGap==3 && ground.callbackGaps==3);
    draws.clear();
    // Same tick, same brightness. An F2 switch must invalidate pending strips
    // even when both patterns have the same renderer mask flags.
    const auto beforeSwitch=resets;
    dutySiren.pattern=unsigned(Pattern::Parked);
    expect(ground.frame(true,a,3,3250) && resets==beforeSwitch+1 && draws.empty());
    stamp=3250;
    expect(ground.frame(true,a,3,3251) && resets==beforeSwitch+1 && draws.size()==1);
    draws.clear();
    std::memset(strip,0,sizeof(strip));stamp=3252;
    expect(ground.frame(true,a,3,3252) && draws.empty());
    // Parked on a rotated vehicle. The hood points to decreasing world X.
    strip[2]=strip[6]=strip[11]=strip[15]=255;stamp=3253;
    expect(ground.frame(true,a,3,3253) && draws.size()==2);
    expect(draws[0].g==132 && draws[0].p.x>13.f && draws[1].g==248 && draws[1].p.x<7.f);
    draws.clear();std::memset(strip,0,sizeof(strip));strip[4]=255;
    hidden=true;expect(!ground.frame(true,a,3,3260) && draws.empty());hidden=false;
    expect(ground.frame(true,a,3,3270) && draws.empty());
    stamp=3280;
    dutySiren.patternCar=b; // same mode and brightness on the second unit
    const auto beforeUnit=resets;
    expect(ground.frame(true,b,3,3290) && draws.empty());
    expect(resets==beforeUnit+1);
    stamp=3300;
    lit=false;expect(!ground.frame(true,b,3,3300) && draws.empty());lit=true;
    dutySiren.patternCar={};dutySiren.pattern=unsigned(Pattern::Cruise);
    EmergencySpill retry;
    std::memset(strip,0,sizeof(strip));
    stamp=4000;gameTick=100;
    expect(retry.frame(true,a,3,4000) && draws.empty());
    strip[4]=strip[4*14+1]=255;stamp=4020;
    expect(retry.frame(true,a,3,4060) && draws.size()==2);
    draws.clear();expectedLevel=2;stamp=4000;
    expect(retry.frame(true,a,2,4070) && draws.size()==2 && draws[0].range==9.f);
    expectedLevel=3;
    draws.clear();gameTick+=2;stamp=4110;retry.frame(true,a,3,4110);
    draws.clear();gameTick+=2;stamp=4160;retry.frame(true,a,3,4160);
    expect(draws.size()==2);
    draws.clear();gameTick+=2;retry.frame(true,a,3,4611);
    expect(draws.empty()); // stale evidence cannot keep a lost bar illuminated
    gameTick++;stamp=7200;retry.frame(true,a,3,7200);expect(draws.size()==2);
    draws.clear();anchors=Anchors::Unavailable;stamp=7800;
    expect(!retry.frame(true,a,3,7800) && draws.empty());
    anchors=Anchors::Valid;
    dutySiren=savedSiren;
    puts("PASS. Steady light evidence across callback gaps, recheck after bar loss and stale mask rejection.");
    configureBarProjection(nullptr);
    puts("PASS. Roof projection, all levels, both cars, hidden or stale positions, missing renderer, off-duty and siren-off cleanup.");
}
}
