// The MDC on a patrol car's laptop (patrol/mdc-screen.inc), through a local native mock. Simulated only.
{
    static const Ped mdMe{981,1};
    static const Vehicle mdCar{982,1};
    static uint64_t mdModel=0xe72c86983fef4c16ull; // what the game returned in the test 2 log
    static unsigned mdPart=0;
    static int mdClass=18;
    static unsigned mdInterior=0xfd9bdb81u,mdLaptop=0x9ccd770eu;
    static float mdSpeed=0.f;
    static float mdAway=0.f;
    static bool mdFoot=false,mdSeated=true,mdOnScreen=true,mdArrived=true,mdReady=true;
    static int mdHealth=200,mdMade=0,mdDestroyed=0,mdRenders=0,mdSent=0,mdCleared=0,mdErased=0;static Ped mdPassenger{};
    static float mdQuad[8]{};
    static const auto mdLayout=[]()->const MdcScreen::Layout&{
        const auto* l=std::find_if(std::begin(MdcScreen::layouts),std::end(MdcScreen::layouts),[](const auto& x){return x.model==mdModel;});
        return l==std::end(MdcScreen::layouts)?MdcScreen::layouts[0]:*l;
    };
    const auto mdCall=vh::runtime.call;
    const auto mdExists=vh::runtime.exists;
    vh::runtime.exists=[](uint64_t)->BOOL{return TRUE;};
    vh::runtime.call=[]()->uint64_t*{
        std::fill(std::begin(ret),std::end(ret),0);
        auto giveV=[](Vector3 p){std::memcpy(ret,&p,sizeof p);};
        switch(current){
            case 0xD1F0E9882BD42914ull:ret[0]=1;break; // DOES_ENTITY_EXIST
            case 0xE5D157829F6B52FEull:ret[0]=mdCar.a;ret[1]=mdCar.b;break;
            case 0x8F49AC9944BF22DDull:if(mdSeated && int(args.at(2))==-1){ret[0]=mdMe.a;ret[1]=mdMe.b;}else if(!int(args.at(2))){ret[0]=mdPassenger.a;ret[1]=mdPassenger.b;}break;
            case 0x6DEF2C9A2589560Cull:ret[0]=args.at(0)==986?TicketPrinter::printerModel:mdModel;break;
            case 0x3893EDB145357016ull:ret[0]=9;break; // a bone
            case 0x4C80A64DFE011982ull:ret[0]=mdFoot;break; // on foot
            case 0x6C660BB25792A0F9ull:giveV({args.at(0)==mdCar.a?mdAway:0.f,0,0,0});break; // position
            case CuffProp::erase:++mdErased;break;
            case 0x5ACC207E04945AEFull:std::memcpy(ret,&mdSpeed,sizeof mdSpeed);break;
            case getPart:ret[0]=unsigned(args.at(2))==MdcScreen::laptopSlot?mdLaptop:unsigned(args.at(2))==::fleet::emergencySlot?mdPart:mdInterior;break;
            case PatrolSiren::vehicleClass:ret[0]=unsigned(mdClass);break;
            case MdcScreen::health:ret[0]=unsigned(mdHealth);break;
            case MdcScreen::screenReady:ret[0]=mdReady && mdRenders<=0;break; // false while our own camera shows
            case MdcScreen::createCam:++mdMade;ret[0]=77;break;
            case MdcScreen::destroyCam:expect(args.at(0)==77);++mdDestroyed;break;
            case MdcScreen::renderCam:mdRenders+=args.at(0)?1:-1;break;
            case MdcScreen::camActive:ret[0]=mdRenders>0;break;
            case 0x4F1ED7B7E7660CD7ull:{Vector3 o{};std::memcpy(&o,&args.at(2),sizeof o);giveV(o);break;} // car at the origin
            case CuffProp::objectCheck:ret[0]=1;break;
            case MdcScreen::lensAt:giveV(mdArrived?mdLayout().lens():Vector3{0,-4,1,0});break;
            case MdcScreen::toScreen:{
                Vector3 p{};std::memcpy(&p,&args.at(0),sizeof p);
                *reinterpret_cast<float*>(args.at(2))=.5f+p.x;*reinterpret_cast<float*>(args.at(3))=1.f-p.z;
                ret[0]=mdOnScreen;break;}
            default:break;
        }
        return ret;
    };
    configureScreen([](const float* q){if(q){++mdSent;std::copy(q,q+8,mdQuad);}else ++mdCleared;});
    MdcScreen md;
    auto closed=[&]{return !md.cam && mdMade==mdDestroyed && !mdRenders && mdcView()==MdcView::Tablet;};
    // The lens sits in front of the glass, on the side the measured corners face, level left to right.
    for(const auto& l:MdcScreen::layouts){
        const auto& c=l.corners;
        const auto n=l.normal();
        for(auto edge:{Vector3{c[1].x-c[0].x,c[1].y-c[0].y,c[1].z-c[0].z,0},Vector3{c[3].x-c[0].x,c[3].y-c[0].y,c[3].z-c[0].z,0}})
            expect(std::abs(edge.x*n.x+edge.y*n.y+edge.z*n.z)<.002f);
        expect(std::abs(n.x*n.x+n.y*n.y+n.z*n.z-1.f)<.01f && (l.loose?n.y<-.9f:n.y<0.f && n.x<0.f)); // towards the driver
        expect(std::abs(l.centre().x-(c[0].x+c[1].x+c[2].x+c[3].x)/4)<.001f &&
               std::abs(l.centre().z-(c[0].z+c[1].z+c[2].z+c[3].z)/4)<.001f);
    }
    md.tick(mdMe,true);expect(closed() && !mdMade);
    mdArrived=false;wantMdc(true);expect(mdcView()==MdcView::Opening);
    md.tick(mdMe,true);expect(mdMade==1 && mdcView()==MdcView::Opening && !mdSent); // leaning in
    mdArrived=true;md.tick(mdMe,true);
    expect(mdcView()==MdcView::Laptop && mdSent==1 && std::abs(mdQuad[0]-(.5f-.062442f))<.0001f && std::abs(mdQuad[5]-(1.f-.43722f))<.0001f);
    wantMdc(false);md.tick(mdMe,true);expect(closed() && mdCleared==1);
    // Every way out gives the camera back, and the tablet stays until the MDC is opened again.
    for(int why:{0,1,2,4,5}){
        wantMdc(true);md.tick(mdMe,true);expect(mdcView()==MdcView::Laptop);
        mdSpeed=why==0?3.f:0.f;mdSeated=why!=1;mdHealth=why==2?150:200;
        if(why==5){mdOnScreen=false;md.since=1;for(int i=0;i<30;++i){md.tick(mdMe,true);expect(md.cam!=0);}}
        md.tick(mdMe,why!=4);expect(closed());
        mdSpeed=0.f;mdSeated=mdOnScreen=true;mdHealth=200;
        if(why!=4){md.tick(mdMe,true);expect(closed());}
        wantMdc(false);md.tick(mdMe,true);
    }
    // Health that recovered while the MDC was open still counts when the next hit lands.
    mdHealth=150;wantMdc(true);md.tick(mdMe,true);expect(mdcView()==MdcView::Laptop);
    mdHealth=200;md.tick(mdMe,true);expect(mdcView()==MdcView::Laptop);
    mdHealth=170;md.tick(mdMe,true);expect(closed());
    mdHealth=200;wantMdc(false);md.tick(mdMe,true);
    // A script that will not restart closes the view itself.
    wantMdc(true);mdcScreen.tick(mdMe,true);expect(mdcScreen.cam && mdcView()==MdcView::Laptop);
    closeMdc();expect(!mdcScreen.cam && closed());
    wantMdc(false);mdcScreen.tick(mdMe,true);
    // The Hamlet Stanier has its own laptop position.
    mdModel=MdcScreen::layouts[1].model;mdInterior=0x6714c937u;wantMdc(true);md.tick(mdMe,true);
    expect(mdcView()==MdcView::Laptop && std::abs(mdQuad[0]-(.5f-.08612f))<.0001f);
    wantMdc(false);md.tick(mdMe,true);expect(closed());mdModel=MdcScreen::layouts[0].model;mdInterior=0xfd9bdb81u;
    // So have the other departments' cars.
    for(const auto& l:MdcScreen::layouts){
        if(l.loose)continue;
        mdModel=l.model;mdInterior=l.interiors[1];wantMdc(true);md.tick(mdMe,true);
        expect(mdcView()==MdcView::Laptop && std::abs(mdQuad[0]-(.5f+l.corners[0].x))<.0001f);
        wantMdc(false);md.tick(mdMe,true);expect(closed());
    }
    mdModel=MdcScreen::layouts[0].model;mdInterior=0xfd9bdb81u;
    // The Granger gets a loose laptop, facing the driver; the picture follows that laptop. Gone off duty.
    {
        const auto spawnBefore=vh::runtime.spawnObject;static int mdProps;mdProps=0;
        vh::runtime.spawnObject=[](uint64_t key,Vector3,Object* out)->BOOL{expect(key==MdcScreen::laptopModels[0]);++mdProps;*out=Object{985,1};return TRUE;};
        mdModel=MdcScreen::layouts[2].model;mdInterior=MdcScreen::layouts[2].interiors[0];mdLaptop=0;
        md.tick(mdMe,true);md.tick(mdMe,true);expect(mdProps==1 && md.loose.valid());
        const float turn=MdcScreen::mountTurn.z;expect(std::sin(turn)<-.4f && -std::cos(turn)<-.9f); // its -y, the screen, ends up left and back
        wantMdc(true);md.tick(mdMe,true);expect(mdcView()==MdcView::Laptop && std::abs(mdQuad[0]-(.5f-.184f))<.0001f);
        wantMdc(false);md.tick(mdMe,true);expect(closed());
        mdModel=MdcScreen::laptopModels[0];md.tick(mdMe,false);expect(!md.loose.valid());
        vh::runtime.spawnObject=spawnBefore;mdModel=MdcScreen::layouts[0].model;mdInterior=0xfd9bdb81u;mdLaptop=0x9ccd770eu;
        md.tick(mdMe,true);
    }
    // A printed ticket: once the MDC has given the picture back, the printer is put on the free seat and filmed until the paper is out.
    {
        const auto spawnBefore=vh::runtime.spawnObject;static int mdPrinters;mdPrinters=0;mdErased=0;
        vh::runtime.spawnObject=[](uint64_t key,Vector3,Object* out)->BOOL{expect(key==TicketPrinter::printerModel);++mdPrinters;*out=Object{986,1};return TRUE;};
        TicketPrinter tp;const auto at=GetTickCount64();const int sent=mdSent;
        wantMdc(true);tp.wanted=at;tp.tick(mdMe,true,at);expect(!mdPrinters && tp.wanted);wantMdc(false);
        mdReady=false;tp.tick(mdMe,true,at+20);expect(!mdPrinters && tp.wanted);mdReady=true; // the laptop camera is still handing over
        tp.tick(mdMe,true,at+50);expect(mdPrinters==1 && tp.cam && mdRenders==1);
        tp.tick(mdMe,true,GetTickCount64());expect(printerShown() && mdSent==sent+1 && std::abs(mdQuad[0]-.46f)<.0001f && std::abs(mdQuad[5]-(1.f-.095f))<.0001f);
        tp.tick(mdMe,true,tp.since+printMs);expect(tp.cam && !mdErased);
        tp.tick(mdMe,true,tp.since+TicketPrinter::showMs+1);expect(!tp.cam && !mdRenders && mdErased==1 && mdMade==mdDestroyed && !printerShown());
        for(int why:{0,1,2,3}){ // every way out gives the picture back and takes the printer away
            tp.wanted=at;tp.tick(mdMe,true,at);expect(tp.cam);
            mdSpeed=why==0?3.f:0.f;mdSeated=why!=1;mdHealth=why==2?150:200;
            tp.tick(mdMe,why!=3,at);expect(!tp.cam && !mdRenders && mdMade==mdDestroyed);mdSpeed=0.f;mdSeated=true;mdHealth=200;
        }
        expect(mdErased==5 && mdPrinters==5);
        mdPassenger=Ped{987,1};tp.wanted=at;tp.tick(mdMe,true,at);expect(!tp.cam && mdPrinters==5);mdPassenger={}; // someone sits there
        tp.wanted=at;tp.tick(mdMe,true,at+TicketPrinter::waitMs+1);expect(!tp.wanted && mdPrinters==5);
        expect(TicketPrinter::ready(mdMe,mdCar));
        {const auto mdWas=std::exchange(mdModel,::fleet::policeBike);expect(!TicketPrinter::ready(mdMe,mdCar));mdModel=mdWas;} // a motorcycle has no seat for it
        vh::runtime.spawnObject=spawnBefore;
    }
    // In reach only in the front of a police car: by class, or by its fitted police lights.
    expect(mdcInReach());
    mdSeated=false;md.tick(mdMe,true);expect(!mdcInReach());mdSeated=true;
    md.tick(mdMe,false);expect(!mdcInReach());
    mdClass=1;md.tick(mdMe,true);expect(!mdcInReach());
    mdPart=::fleet::marked[0].lights;md.tick(mdMe,true);expect(mdcInReach());
    mdClass=18;mdPart=0;
    // Off the motorcycle the tablet stays with its officer, near it; beside a parked car it does not.
    {
        const auto mdIssued=std::exchange(lastFleetCar,mdCar),mdDriven=std::exchange(lastDrivenCar,Vehicle{});const auto mdWas=mdModel;
        mdSeated=false;mdFoot=true;
        md.tick(mdMe,true);expect(!mdcInReach());
        mdModel=::fleet::policeBike;md.tick(mdMe,true);expect(mdcInReach());
        wantMdc(true);md.tick(mdMe,true);expect(closed());wantMdc(false);
        mdAway=41.f;md.tick(mdMe,true);expect(!mdcInReach());mdAway=0.f;
        md.tick(mdMe,false);expect(!mdcInReach());
        mdFoot=false;md.tick(mdMe,true);expect(!mdcInReach()); // a passenger elsewhere
        mdSeated=true;mdModel=mdWas;lastFleetCar=mdIssued;lastDrivenCar=mdDriven;
    }
    // Opened while another camera has the picture: the laptop follows once it is free.
    mdReady=false;wantMdc(true);md.tick(mdMe,true);expect(!md.cam);mdReady=true;md.tick(mdMe,true);expect(mdcView()==MdcView::Laptop);wantMdc(false);md.tick(mdMe,true);expect(closed());
    // Another car, a moving car, no laptop, an unknown interior, a cutscene or an older renderer: the tablet, and no camera.
    const int made=mdMade;
    for(int no=0;no<7;++no){
        mdModel=no==0?0x57a536c6ull:0xe72c86983fef4c16ull;mdSpeed=no==1?5.f:0.f;mdLaptop=no==2?0u:no==5?MdcScreen::laptopSlot:0x9ccd770eu;mdInterior=no==3?5u:0x7eb55dbau;
        mdReady=no!=4;
        if(no==6)configureScreen(nullptr);
        wantMdc(true);md.tick(mdMe,true);expect(closed() && mdMade==made);
        wantMdc(false);md.tick(mdMe,true);
    }
    // A stalled script never hides the MDC.
    mdcState=MdcView::Laptop;mdcStamp=GetTickCount64()-300;expect(mdcView()==MdcView::Tablet);
    mdcState=MdcView::Tablet;
    vh::runtime.call=mdCall;
    vh::runtime.exists=mdExists;
    puts("MDC laptop: opens in a parked Lowline, follows the screen, and always gives the camera back.");
}
