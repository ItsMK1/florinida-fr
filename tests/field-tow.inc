// Shares the recovery fixture with the radio and service tests.
namespace recovery_test {
void fieldTow(){
    setup(car);
    static int lockState;
    static Vector3 grantedAt;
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
                lo[0]=-1.1f;lo[stride]=-3.15f;lo[stride*2]=-.55f;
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
    prompt.poll(stand(0,-3.7f),1800,label);
    verify(live && grantedAt.y< -3.15f);
    paddedBounds=true;
    prompt.poll(stand(0,3.4f),2200,label);
    verify(live && grantedAt.y>2.85f);
    occupied=true;prompt.poll(stand(0,3.4f),2600,label);
    verify(!live);
    vh::runtime.call=original;
    setup({});
}
}
