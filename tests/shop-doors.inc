namespace recovery_test {
void marketDoor() {
    setup(car);
    using D=ShopDoors;
    static unsigned writes,clears,casts;
    static bool locked,isRegistered,physics,down;
    static uint64_t model;
    static bool byModel,pendingRay;
    static constexpr uint64_t id=0xABCDE12344556677ull;
    isRegistered=physics=locked=true;down=false;model=D::frontModel;
    writes=clears=casts=0;
    const auto original=vh::runtime.call;
    vh::runtime.call=[]()->uint64_t*{
        std::fill(std::begin(cells),std::end(cells),0);
        switch(native){
            case 0x7736AFC7CCE82124ull:cells[0]=down;break;
            case 0x6C660BB25792A0F9ull:put(get<Entity>(0)==me?officerAt:D::hinge);break;
            case ShopBag::isObjectModel:verify(args[0]==D::frontModel);cells[0]=1;break;
            case D::closest:
                verify(args.size()==7 && args[3]==D::frontModel && get<float>(2)==2.f);
                if(byModel)put(rig);
                break;
            case D::cast:
                verify(get<Entity>(5)==me && args[4]==17 && args[7]==0);
                verify((get<Vector3>(0).x+2003.49f)*(get<Vector3>(2).x+2003.49f)<0);
                ++casts;cells[0]=8;break;
            case D::read:
                if(pendingRay){cells[0]=1;pendingRay=false;break;}
                *reinterpret_cast<uint64_t*>(args[1])=1;
                *reinterpret_cast<Entity*>(args[4])=rig;
                cells[0]=2;break;
            case D::isObject:cells[0]=1;break;
            case 0x6DEF2C9A2589560Cull:cells[0]=model;break;
            case D::fromObject:verify(get<Entity>(0)==rig);cells[0]=id;break;
            case D::registered:verify(args[0]==id);cells[0]=isRegistered;break;
            case D::physics:verify(args[0]==id);cells[0]=physics;break;
            case D::locked:verify(args[0]==id);cells[0]=locked;break;
            case D::request:
                verify(args==std::vector<uint64_t>({id,1,1,0,0}));++writes;break;
            case D::clear:verify(args==std::vector<uint64_t>({id,1}));++clears;break;
            default:return run();
        }
        return cells;
    };
    D door;
    door.update(me,true,1);
    officerAt=D::hinge;door.update(me,false,1);
    verify(!casts);
    model=0x2970CA99;pendingRay=true;door.update(me,true,1);
    verify(door.ray==8);door.update(me,true,1);verify(!door.ray && casts==1);
    model=D::frontModel;isRegistered=false;door.update(me,true,1);
    isRegistered=true;physics=false;door.update(me,true,1);
    physics=true;locked=false;door.update(me,true,1);
    const auto unlockedCasts=casts;
    for(int i=0;i<8;++i)door.update(me,true,1);
    verify(casts==unlockedCasts && !writes);
    door.update(me,false,1);verify(!writes && !clears);
    locked=true;unavailableNative=D::clear;
    try{door.update(me,true,1);verify(false);}catch(vh::Missing m){verify(m.id==D::clear);}
    verify(!writes);
    unavailableNative=0;
    door.update(me,true,1);
    for(int i=0;i<3;++i)door.update(me,true,1);
    verify(writes==1 && !door.unlocked);
    locked=false;door.update(me,true,1);verify(door.unlocked);
    door.update(me,false,1);door.update(me,false,1);
    verify(clears==1 && !door.owned);
    locked=true;byModel=true;const auto prior=casts;door.update(me,true,2);
    verify(casts==prior && door.owned==id);officerAt=PriorityScene::marketCenter;
    door.update(me,true,2);verify(door.entered);officerAt=origin;door.update(me,true,2);
    verify(clears==2);
    officerAt=D::hinge;door.update(me,true,2);down=true;door.update(me,true,2);
    verify(clears==3);
    down=false;door.update(me,true,2);isRegistered=false;door.update(me,false,2);
    verify(clears==3 && writes==4 && !door.owned);
    isRegistered=true;locked=false;
    door.update(me,true,3);verify(door.observed==id && !door.owned);
    locked=true;door.update(me,true,3);verify(door.owned==id && writes==5);
    locked=false;door.update(me,true,3);verify(door.unlocked);
    locked=true;model=1;
    for(int i=0;i<6;++i)door.update(me,true,3);
    verify(writes==5 && !door.unlocked);
    model=D::frontModel;
    for(int i=0;i<30;++i)door.update(me,true,3);
    verify(writes==7 && door.retries==2);
    door.update(me,false,3);verify(clears==4 && !door.owned);
    vh::runtime.call=original;
    puts("24/7 door registration, model, duplicate suppression, readback and duty cleanup passed.");
}
}
