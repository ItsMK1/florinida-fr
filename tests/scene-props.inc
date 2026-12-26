// Cones and barriers set down on foot, through a local native mock. Simulated only.
{
    static const Ped spMe{991,1};static Vector3 spAt{};static bool spFoot=true;static int spMade=0,spGone=0;
    static std::map<int64_t,std::pair<uint64_t,Vector3>> spProps;
    const auto spCall=vh::runtime.call;const auto spExists=vh::runtime.exists;const auto spSpawn=vh::runtime.spawnObject;
    vh::runtime.exists=[](uint64_t)->BOOL{return TRUE;};
    vh::runtime.spawnObject=[](uint64_t model,Vector3 at,Object* out)->BOOL{
        *out=Object{};out->a=9000+ ++spMade;spProps[int64_t(out->a)]={model,at};return TRUE;};
    vh::runtime.call=[]()->uint64_t*{
        std::fill(std::begin(ret),std::end(ret),0);
        const auto put=[](Vector3 v){std::memcpy(ret,&v,sizeof v);};
        const auto prop=args.empty()?spProps.end():spProps.find(int64_t(args[0]));
        Vector3 p{};
        switch(current){
            case 0xD1F0E9882BD42914ull:ret[0]=args.at(0)==spMe.a || prop!=spProps.end();break; // DOES_ENTITY_EXIST
            case 0x6C660BB25792A0F9ull:put(prop!=spProps.end()?prop->second.second:spAt);break;
            case 0x4C80A64DFE011982ull:ret[0]=spFoot;break; // IS_PED_ON_FOOT
            case 0x4F1ED7B7E7660CD7ull:std::memcpy(&p,&args.at(2),sizeof p);p.x+=spAt.x;p.y+=spAt.y;p.z+=spAt.z;put(p);break;
            case CuffProp::objectCheck:case CuffProp::objectType:ret[0]=1;break;
            case Responders::occupiedAt:ret[0]=args.at(8)!=spMe.a;break; // only the officer stands here
            case modelOf:if(prop!=spProps.end())ret[0]=prop->second.first;break;
            case CuffProp::erase:{const auto* o=reinterpret_cast<Object*>(args.at(0));spProps.erase(int64_t(o->a));++spGone;break;}
            case 0x9CE61954D5D63565ull:{const float z=0.f,up[]{0,0,1.f};
                std::memcpy(reinterpret_cast<void*>(args.at(2)),&z,sizeof z);std::memcpy(reinterpret_cast<void*>(args.at(3)),up,sizeof up);ret[0]=1;break;}
            case RecoveryUnit::bounds:{const float lo[]{-.7f,-.2f,-.5f},hi[]{.7f,.2f,.5f};
                std::memcpy(reinterpret_cast<void*>(args.at(1)),lo,sizeof lo);std::memcpy(reinterpret_cast<void*>(args.at(2)),hi,sizeof hi);break;}
            default:break;
        }
        return ret;
    };
    SceneProps sp;spAt={10.f,20.f,1.f,0};
    expect(sp.removeAll().find(L"No cones")==0);
    spFoot=false;expect(sp.place(spMe,SceneProps::cone,3).find(L"Get out")==0 && sp.items.empty());spFoot=true;
    expect(sp.place(spMe,SceneProps::barrier,3).find(L"Barrier set down")==0);
    const auto stood=spProps.begin()->second;
    expect(stood.first==SceneProps::barrier && std::abs(stood.second.y-21.8f)<.01f && std::abs(stood.second.z-.5f)<.01f); // its bottom is on the ground
    expect(sp.place(spMe,SceneProps::cone,3).find(L"Something is in the way")==0 && spMade==1); // not inside the barrier
    for(int i=0;i<20;++i){spAt.x+=2.f;sp.place(spMe,SceneProps::cone,3);}
    expect(sp.items.size()==12 && spMade==12); // never more than twelve
    sp.tick(spMe,true,3,1000);expect(sp.items.size()==12);
    spAt.x=400.f;sp.tick(spMe,true,3,1500);expect(sp.items.size()==12);
    sp.tick(spMe,true,3,2000);expect(sp.items.empty() && spGone==12); // left behind
    sp.place(spMe,SceneProps::cone,3);sp.tick(spMe,true,4,4000);expect(sp.items.empty() && spProps.empty()); // another shift
    sp.place(spMe,SceneProps::cone,4);sp.tick(spMe,false,4,6000);expect(sp.items.empty() && spProps.empty()); // off duty
    sp.place(spMe,SceneProps::cone,4);expect(sp.removeAll().find(L"Cones and barriers removed")==0 && spProps.empty());
    vh::runtime.call=spCall;vh::runtime.exists=spExists;vh::runtime.spawnObject=spSpawn;
    puts("Cones and barriers: ground, limit, left behind, shift change, off duty and removal passed.");
}
