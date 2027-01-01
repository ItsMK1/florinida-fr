// Icons over the station points and the station staff doors, through a local native mock. Simulated only.
{
    static const Ped spMe{971,1};
    static Vector3 spAt{};
    static bool spOnScreen=true,spFoot=true,spDoors=true;
    struct SpDoor {bool registered=true,locked=true,breachable=true;int requests=0,clears=0;};
    static std::map<uint64_t,SpDoor> spDoor;
    static uint64_t spFacing=0;static int spCasts=0;static int spRoom=0,spCalms=0;static bool spIgnored=false; // the door near the officer
    static std::vector<FlorinidaPoint> spIcons;static int spDraws=0;
    const auto spCall=vh::runtime.call;const auto spExists=vh::runtime.exists;
    const auto spAgency=agency::selected.load();
    vh::runtime.exists=[](uint64_t id)->BOOL{return spDoors || id!=StationDoors::breachable;};
    vh::runtime.call=[]()->uint64_t*{
        std::fill(std::begin(ret),std::end(ret),0);
        switch(current){
            case 0xD1F0E9882BD42914ull:ret[0]=1;break; // DOES_ENTITY_EXIST
            case 0x6C660BB25792A0F9ull:std::memcpy(ret,&spAt,sizeof spAt);break;
            case MdcScreen::toScreen:{
                Vector3 p{};std::memcpy(&p,&args.at(0),sizeof p);
                *reinterpret_cast<float*>(args.at(2))=.5f;*reinterpret_cast<float*>(args.at(3))=p.z/100.f;ret[0]=spOnScreen;break;}
            case 0xA89B909E4BE89767ull:ret[0]=spRoom;break; // GET_INTERIOR_FROM_ENTITY
            case StationCalm::noAgitation:++spCalms;break;
            case 0x4C80A64DFE011982ull:ret[0]=spFoot;break; // IS_PED_ON_FOOT
            case StationCalm::everyone:spIgnored=args.at(2)!=0;break;
            // The item set: a chair (no door id), then the door.
            case 0xCCDFF9A55E50E9F7ull:case 0xAC10A3892CF89A2Eull:ret[0]=1;break;
            case 0xF9ACE1E1A64A83B4ull:++spCasts;break;
            case 0x539FE756AA0D1C8Aull:ret[0]=spFacing?2:1;break;
            case 0xF05489EDD8A5D1D3ull:ret[0]=args.at(0);break;
            case 0x2B1050F111FB3F50ull:{const Entity thing{args.at(0)?spFacing:99,1};std::memcpy(ret,&thing,sizeof thing);break;}
            case CuffProp::objectType:ret[0]=1;break;
            case ShopDoors::fromObject:ret[0]=args.at(0)==99?0:args.at(0);break;
            case ShopDoors::registered:ret[0]=spDoor[args.at(0)].registered;break;
            case ShopDoors::locked:ret[0]=spDoor[args.at(0)].locked;break;
            case StationDoors::breachable:ret[0]=spDoor[args.at(0)].breachable;break;
            case ShopDoors::request:
                expect(args.at(1)==1 && args.at(2)==1 && !args.at(3) && !args.at(4));
                ++spDoor[args.at(0)].requests;spDoor[args.at(0)].locked=false;break;
            case ShopDoors::clear:expect(args.at(1)==1);++spDoor[args.at(0)].clears;spDoor[args.at(0)].locked=true;break;
            default:break;
        }
        return ret;
    };
    configurePoints([](const FlorinidaPoint* p,int n){++spDraws;spIcons.assign(p,p+n);});
    // Hamlet: only the clock off duty; the working points on duty; nothing far away, on another floor or behind the camera.
    agency::selected=agency::hamlet;
    StationIcons icons;
    const auto& duty=sites.rows[agency::hamlet][Duty].p;
    spAt={duty.x,duty.y,duty.z,0};
    icons.tick(spMe,false);expect(spIcons.size()==1 && spIcons[0].icon==FlorinidaPointClock && std::abs(spIcons[0].size-.06f)<.0001f && spIcons[0].alpha==1.f);
    icons.tick(spMe,true);expect(spIcons.size()==1 && spIcons[0].icon==FlorinidaPointShirt); // the armory is upstairs
    const auto& bay=sites.rows[agency::hamlet][Workshop].p;
    spAt={bay.x,bay.y,bay.z,0};
    offenderMark={77,1};offenderMarkUntil=GetTickCount64()+60000;icons.tick(spMe,true);expect(spIcons.size()==3 && spIcons[2].icon==FlorinidaPointAlert);
    offenderMarkUntil=1;icons.tick(spMe,true);expect(spIcons.size()==2 && spIcons[0].icon==FlorinidaPointCar && spIcons[1].icon==FlorinidaPointWrench && spIcons[0].size<spIcons[1].size);
    const auto& gun=sites.rows[agency::hamlet][Armory].p;
    spAt={gun.x,gun.y,gun.z,0};icons.tick(spMe,true);expect(spIcons.size()==1 && spIcons[0].icon==FlorinidaPointPistol);
    spAt.z-=4.3f;icons.tick(spMe,true);expect(spIcons.empty()); // the room below it
    spAt={bay.x,bay.y,bay.z,0};icons.tick(spMe,true);expect(spIcons.size()==2);
    spOnScreen=false;icons.tick(spMe,true);expect(spIcons.empty());
    const int cleared=spDraws;icons.tick(spMe,true);expect(spDraws==cleared); // cleared once
    spOnScreen=true;mdcScreen.cam=77;icons.tick(spMe,true);expect(spDraws==cleared);mdcScreen.cam=0;
    // Outside: the clock off duty; on duty pistol and shirt stacked on the one spot.
    agency::selected=agency::watsonBay;
    const auto spots=*spotsOf(agency::watsonBay);spAt=spots.duty;
    icons.tick(spMe,false);expect(spIcons.size()==1 && spIcons[0].icon==FlorinidaPointClock);
    icons.tick(spMe,true);expect(spIcons.size()>=3 && spIcons[0].icon==FlorinidaPointPistol && spIcons[1].icon==FlorinidaPointShirt && spIcons[1].y>spIcons[0].y+.003f);
    agency::selected=agency::hamlet;
    // Agitation is held back every tick inside the station only.
    StationCalm calm;spAt={duty.x,duty.y,duty.z,0};
    calm.tick(spMe,1000);expect(!calm.inside && !spCalms); // outside: no room
    spRoom=5;calm.tick(spMe,1050);calm.tick(spMe,1100);expect(calm.inside && spCalms==2 && spIgnored);
    spAt.x+=100.f;calm.tick(spMe,1150);expect(!calm.inside && spCalms==2 && !spIgnored);spAt.x-=100.f;
    calm.tick(spMe,1200);expect(spIgnored);calm.release();expect(!spIgnored); // the other character took over
    spRoom=0; // some other building
    // Staff doors: only a locked one the game offers to break is opened, once, and given back on leaving.
    StationDoors doors;ULONGLONG spNow=1000;
    const auto look=[&](uint64_t id){spFacing=id;for(int i=0;i<3;++i)doors.tick(spMe,spNow+=250);};
    spDoor[2].breachable=false;spDoor[3].locked=false;spDoor[4].registered=false;
    spAt={duty.x,duty.y,duty.z,0};
    for(uint64_t id:{1ull,2ull,3ull,4ull,0ull})look(id);
    expect(spDoor[1].requests==1 && !spDoor[1].locked && !spDoor[2].requests && !spDoor[3].requests && !spDoor[4].requests);
    spNow+=600;look(1);expect(spDoor[1].requests==1 && !spDoor[1].clears);
    spDoor[1].locked=true;look(1);expect(spDoor[1].requests==2 && !spDoor[1].locked); // locked again
    spDoor[1].locked=true;look(1);expect(spDoor[1].requests==2);spNow+=2000;look(1);expect(spDoor[1].requests==3 && !spDoor[1].locked); // not more often than 2 s
    spFoot=false;const int seen=spCasts;look(1);expect(spCasts==seen);spFoot=true; // not from a car
    spAt.x+=100.f;look(1);look(1);expect(spDoor[1].clears==1 && !spDoor[2].clears && !spDoor[3].clears && spCasts==seen);
    spAt.x-=100.f;look(1);expect(spDoor[1].requests==4);
    doors.release();doors.release();expect(spDoor[1].clears==2); // script stopped
    spDoors=false;const int before=spCasts;look(1);expect(spCasts==before && spDoor[1].requests==4);spDoors=true;
    configurePoints(nullptr);icons.tick(spMe,true);
    agency::selected=spAgency;
    vh::runtime.call=spCall;vh::runtime.exists=spExists;
    puts("Station points: icons by duty state, floor and distance. Staff doors: only breakable locked ones open, and they are given back.");
}
