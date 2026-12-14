// Shares the recovery fixture with the radio and service tests.
namespace recovery_test {
void fieldTow(){
    setup(car);
    static int lockState;
    static Vector3 grantedAt;
    static float rearEdge=-3.15f;
    static bool live;
    lockState=2;live=false;grantedAt={};
    const auto original=vh::runtime.call;
    vh::runtime.call=[]()->uint64_t*{
        using W=WorldInteraction;
        std::fill(std::begin(cells),std::end(cells),0);
        switch(native){
            case TrafficStop::readLock:verify(get<Entity>(0)==car);cells[0]=lockState;break;
            case TrafficStop::writeLock:verify(false);break;
            case RecoveryUnit::bounds:{
                const int stride=paddedBounds?2:1;
                auto lo=reinterpret_cast<float*>(args[1]),hi=reinterpret_cast<float*>(args[2]);
                lo[0]=-1.1f;lo[stride]=rearEdge;lo[stride*2]=-.55f;
                hi[0]=1.1f;hi[stride]=2.85f;hi[stride*2]=1.95f;break;
            }
            case W::create:
                verify(!live && args[0]==0x86466347u && get<Entity>(3)==car);
                grantedAt=get<Vector3>(5);live=true;cells[0]=17;break;
            case W::valid:cells[0]=live;break;
            case W::grant:verify(live && args[0]==17);break;
            case W::remove:verify(live);live=false;break;
            default:return run();
        }
        return cells;
    };
    const auto label=[](int id,const char* text){return id==17 && !std::strcmp(text,"Mark for tow");};
    auto stand=[](float x,float y){
        const auto delta=rotateXY({x,y,0},yawOf(car.a));
        officerAt={origin.x+delta.x,origin.y+delta.y,origin.z};
        return resolveField(me,5,car);
    };
    WorldInteraction prompt;
    auto door=stand(-1.55f,.2f);
    verify(door.native && door.action==Action::MarkTowVehicle);
    prompt.poll(door,1000,label);
    verify(live && grantedAt.z>1.95f);
    lockState=1;
    door=stand(-1.55f,.2f);
    prompt.poll(door,1400,label);
    verify(!live && !door.native && door.action==Action::MarkTowVehicle && door.car==car);
    lockState=2;unavailableNative=TrafficStop::readLock;
    verify(!stand(1.55f,0).native);
    unavailableNative=0;lockState=0;aimed={};
    // Test 29C: a centered trunk approach received a native F prompt.
    // The side of this van still extends well behind the rear doors.
    prompt.poll(stand(-1.55f,-2.7f),1800,label);
    verify(live && !grantedAt.y && grantedAt.z>1.95f);
    const auto rear=stand(0,-3.7f);
    verify(!rear.label && !prompt.poll(rear,1820,label) && !live);
    rearEdge=-1.f;
    verify(!stand(0,-1.25f).label);
    rearEdge=-3.15f;
    aimed=car;
    verify(!stand(.85f,-3.7f).label && recoveryUnit.markCandidate(me)==car);
    // An F completion can arrive during the 180 ms between samples.
    // Re-resolve before committing it, including when F is enabled at doors.
    allowFieldInteractions(true,true);
    for(bool nativePress:{true,false}){
        act({Action::MarkTowVehicle,0,5,{},true,car,{},true,nativePress},me);
        verify(!recoveryUnit.marked.valid() && !confirmedTowMark.valid());
    }
    allowFieldInteractions(false);
    act({Action::MarkTowVehicle,0,5,{},true,car},me);
    verify(recoveryUnit.marked==car && confirmedTowMark==car);
    recoveryUnit={};confirmedTowMark={};aimed={};
    paddedBounds=true;
    prompt.poll(stand(0,3.4f),2200,label);
    verify(live && grantedAt.y>2.85f);
    verify(!prompt.poll(stand(0,-3.7f),2300,label) && !live);
    prompt.poll(stand(1.55f,-2.7f),2550,label);
    verify(live && !grantedAt.y && grantedAt.z>1.95f);
    occupied=true;prompt.poll(stand(0,3.4f),2600,label);
    verify(!live);
    // Occupied car in the next stall, closer by center than the van's bumper.
    aimed={};driving=false;rigAt=officerAt;rigAt.x+=2.2f;
    trafficStop.vehicle=rig;
    transportCandidates(me,officerAt,true);
    verify(recoveryUnit.markCandidate(me)==rig);
    occupied=false;
    verify(recoveryUnit.markCandidate(me)==car);
    driving=true;
    verify(recoveryUnit.markCandidate(me)==car);
    driving=false;
    aimed=rig;verify(recoveryUnit.markCandidate(me)==rig);
    aimed={};trafficStop.vehicle={};
    vh::runtime.call=original;
    setup({});
}
}
