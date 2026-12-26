// Numpad 5 in a parked patrol car shows the live MDC on the car's own laptop. The script holds a camera on the
// screen and sends its four corners to the renderer every frame. Anything unexpected gives the view back at
// once and the radio draws the usual tablet.
std::atomic<ScreenProjector> projectScreen{nullptr};
std::atomic<bool> mdcWanted{false};
std::atomic<MdcView> mdcState{MdcView::Tablet};
std::atomic<ULONGLONG> mdcStamp{0};
std::atomic<bool> mdcSeat{false}; // the officer sits in the front of a police car, or has the tablet of their motorcycle
struct MdcScreen {
    static constexpr uint64_t createCam=0xD81D29F467466460ull,destroyCam=0x2802AEBAB1981F49ull,pointCam=0xE3C5BF3D6B74C6CBull,
        renderCam=0x1B6BD1B0CCD7EE98ull,camActive=0x3AC92C60BBEA0759ull,nearClip=0x8D59EC9B56DBFD7Dull,
        lensAt=0x13D4BE90ACAD1FDAull,toScreen=0x3374F13934AF2850ull,health=0x158C3F087DC97878ull;
    static constexpr uint64_t screenReady=0xB7CB1BED799F158Eull; // the game's own camera is showing: false once ours does
    static constexpr unsigned interiorSlot=0x216993eau,laptopSlot=0x41842dc9u;
    // Library MDT-cruiser-20261225.csv: top left, top right, bottom right, bottom left. The Granger's own
    // laptop faces the windscreen, so a loose one goes on its stand; its corners are in the laptop's space.
    struct Layout {
        uint64_t model; unsigned interiors[2]; Vector3 corners[4]; bool loose=false;
        Vector3 centre() const {
            Vector3 c{};
            for(const auto& p:corners){c.x+=p.x/4;c.y+=p.y/4;c.z+=p.z/4;}
            return c;
        }
        Vector3 normal() const { // out of the glass
            const auto &o=corners[0],&r=corners[1],&d=corners[3];
            const Vector3 a{d.x-o.x,d.y-o.y,d.z-o.z,0},b{r.x-o.x,r.y-o.y,r.z-o.z,0};
            Vector3 n{a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x,0};
            const float size=std::sqrt(n.x*n.x+n.y*n.y+n.z*n.z);
            n.x/=size;n.y/=size;n.z/=size;
            return n;
        }
        Vector3 lens() const {
            const auto c=centre(),n=normal();
            return {c.x+lensDistance*n.x,c.y+lensDistance*n.y,c.z+lensDistance*n.z,0};
        }
    };
    static constexpr Layout layouts[]{
        {0xe72c86983fef4c16ull,{0xfd9bdb81u,0x7eb55dbau},{{-.062442f,.517441f,.596903f},{.184234f,.363008f,.597386f},
                                                        {.202418f,.39156f,.43722f},{-.044257f,.545987f,.436736f}}},
        {0xbf0a70c52349c98full,{0x6714c937u,0x6714c937u},{{-.08612f,.45691f,.41182f},{.10810f,.23381f,.41172f}, // measured on the Test 9 screenshot
                                                        {.11081f,.23590f,.24325f},{-.08341f,.45901f,.24325f}}},
        {0x1226efafee3cce80ull,{0xad3eaeb5u,0xad3eaeb5u},{{-.184f,.08f,.235f},{.184f,.08f,.235f},
                                                        {.184f,.03f,.045f},{-.184f,.03f,.045f}},true},
        // Bison 1800, Buffalo, Gauntlet, Landstalker, Montagne: from the CSV, not checked against a screenshot yet.
        {0x090032e09079f6feull,{0xde380193u,0xde380193u},{{.06889f,.995338f,.731727f},{.28748f,.8032f,.731726f},{.285658f,.801133f,.568046f},{.067068f,.993264f,.568045f}}},
        {0x006fb8715d528caeull,{0xd50a2e64u,0xd50a2e64u},{{.05036f,.38351f,.561173f},{.256149f,.177719f,.561173f},{.255977f,.177553f,.397469f},{.050189f,.383337f,.397469f}}},
        {0x1e4c5b339626c217ull,{0x7f85275cu,0x7f85275cu},{{.05198f,.244412f,.639165f},{.222376f,.00848f,.639164f},{.233571f,.01657f,.476044f},{.063175f,.252497f,.476043f}}},
        {0x0969e976d376e60bull,{0x57b089afu,0x57b089afu},{{.108003f,.780953f,.587464f},{.345951f,.613383f,.587463f},{.372573f,.651192f,.430426f},{.134626f,.818757f,.430424f}}},
        {0xab8a9425d879b1c4ull,{0x7d00ed42u,0x7ce5ed10u},{{-.08137f,.437453f,.563753f},{.151925f,.263464f,.563753f},{.16016f,.274512f,.40063f},{-.073134f,.448495f,.400629f}}}};
    // prop_am_ld_laptop_cal_01a (black), else prop_am_laptop_01a. Both face their own -y with the lid at +y.
    // Flat on the table of granger_int_pol_laptop_mount_1, which slopes towards the driver.
    static constexpr uint64_t laptopModels[]{0x9648926e4c3c5868ull,0x5541c19936a3746bull};
    static constexpr Vector3 mountAt{.078f,.829f,.514f,0},mountTurn{.4456f,0,-.4285f,0};
    Object loose{};
    Vehicle looseCar{};
    ULONGLONG looseRetry=0;
    void unmount(){
        if(exists(loose)){
            const auto model=vh::invoke<uint64_t>(CuffProp::model,loose);
            if(model==laptopModels[0] || model==laptopModels[1])vh::invoke<void>(CuffProp::erase,&loose);
        }
        loose={};looseCar={};
    }
    void mount(Vehicle v,ULONGLONG now){
        if(looseCar==v && exists(loose))return;
        if(loose.valid())unmount();
        const auto& l=layouts[2];
        if(now<looseRetry || vh::invoke<uint64_t>(modelOf,v)!=l.model || fittedSlot(v,interiorSlot)!=l.interiors[0] ||
           !vh::runtime.spawnObject)return;
        looseRetry=now+3000;
        const auto model=laptopModels[vh::invoke<bool>(CuffProp::objectCheck,laptopModels[0])?0:1];
        if(!vh::invoke<bool>(CuffProp::objectCheck,model))return;
        Object made{};
        if(!vh::runtime.spawnObject(model,GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(v,mountAt),&made) || !exists(made))return;
        loose=made;looseCar=v;
        if(!exists(v)){unmount();return;} // the spawn can yield frames
        vh::invoke<void>(CuffProp::collision,loose,FALSE,FALSE,FALSE);
        vh::invoke<void>(CuffProp::show,loose,TRUE);
        ATTACH_ENTITY_TO_ENTITY(loose,v,-1,mountAt,mountTurn,FALSE,FALSE,FALSE,FALSE,2);
        fleetSample("MDC / laptop mounted in the Granger");
    }
    Entity glass() const {if(layout->loose)return loose;return car;} // what the corners are measured from
    const Layout* layout=nullptr;
    static constexpr float lensDistance=.33f;
    int cam=0;
    bool tried=false; // one attempt each time the MDC opens
    Vehicle car{};
    int harm=0;
    unsigned missed=0;
    Vector3 lens{};
    ULONGLONG since=0;
    static int condition(Ped me,Vehicle v){return vh::invoke<int>(health,me)+vh::invoke<int>(health,v);}
    static bool frontSeat(Ped me,Vehicle v){return GET_PED_IN_VEHICLE_SEAT(v,-1)==me || GET_PED_IN_VEHICLE_SEAT(v,0)==me;}
    static bool policeSeat(Ped me){
        if(!exists(me) || IS_PED_DEAD_OR_DYING(me,FALSE))return false;
        const Vehicle v=GET_VEHICLE_PED_IS_USING(me,FALSE);
        return exists(v) && frontSeat(me,v) && policeCar(v);
    }
    // A motorcycle has no laptop: its officer carries the tablet, also on foot as far as a stopped car.
    static bool byBike(Ped me){
        if(!exists(me) || IS_PED_DEAD_OR_DYING(me,FALSE) || !IS_PED_ON_FOOT(me))return false;
        for(const auto v:{lastFleetCar,lastDrivenCar})
            if(v.valid() && exists(v) && vh::invoke<uint64_t>(modelOf,v)==::fleet::policeBike && distance(position(me),position(v))<=40.f && policeCar(v))return true;
        return false;
    }
    static constexpr uint64_t hasRadio=0x0045375EEF69681Dull; // DOES_PLAYER_VEH_HAVE_RADIO
    Vehicle radioRead{};
    ULONGLONG radioAt=0;
    // Once per car, after the game has settled the officer in: did the police radio part (serviceTrim) work?
    void noteRadio(Vehicle v,ULONGLONG now){
        if(radioRead!=v){radioRead=v;radioAt=now+2000;}
        if(!radioAt || now<radioAt || !vh::runtime.exists(hasRadio) || !vh::runtime.exists(getPart))return;
        radioAt=0;
        char line[96];
        sprintf_s(line,"Fleet / music radio %s / part %08X",vh::invoke<bool>(hasRadio)?"yes":"no",fittedSlot(v,Responders::radioSlot));
        fleetSample(line);
    }
    static bool policeCar(Vehicle v){
        if(v==lastFleetCar || vh::invoke<int>(PatrolSiren::vehicleClass,v)==18 || vh::invoke<bool>(PatrolSiren::lawVehicle,v))return true;
        const auto* unit=::fleet::trim(vh::invoke<uint64_t>(modelOf,v)); // the Stanier reads as a civilian car
        return unit && fittedSlot(v,::fleet::emergencySlot)==unit->lights;
    }
    void release(const char* why){
        mdcState=MdcView::Tablet;
        if(!cam)return;
        if(const auto project=projectScreen.load())project(nullptr);
        const int old=std::exchange(cam,0);
        car={};
        if(vh::invoke<bool>(camActive,old))vh::invoke<void>(renderCam,FALSE,FALSE,0,TRUE,FALSE,0);
        vh::invoke<void>(destroyCam,old,FALSE);
        fleetSample((std::string("MDC / laptop view closed / ")+why).c_str());
    }
    void open(Ped me){
        if(!exists(me) || IS_PED_DEAD_OR_DYING(me,FALSE))return;
        const Vehicle v=GET_VEHICLE_PED_IS_USING(me,FALSE);
        if(!exists(v) || !frontSeat(me,v))return;
        const auto model=vh::invoke<uint64_t>(modelOf,v);
        const auto* found=std::find_if(std::begin(layouts),std::end(layouts),[&](const Layout& l){return l.model==model;});
        if(found==std::end(layouts))return;
        layout=found;
        for(auto id:{createCam,destroyCam,pointCam,renderCam,camActive,nearClip,lensAt,toScreen,screenReady,health,getPart})
            if(!vh::runtime.exists(id)){fleetSample("MDC / laptop view unavailable on this build");return;}
        const auto interior=vh::invoke<unsigned>(getPart,v,interiorSlot),
            laptop=!layout->loose?vh::invoke<unsigned>(getPart,v,laptopSlot):looseCar==v && exists(loose)?1u:0u;
        const float speed=GET_ENTITY_SPEED(v);
        const bool bare=!laptop || laptop==laptopSlot; // an empty slot can read back as the slot itself
        const bool known=interior==layout->interiors[0] || interior==layout->interiors[1];
        char line[160];
        sprintf_s(line,"MDC / car %016llX / interior %08X / laptop %08X / %.1f m/s / %s",model,interior,laptop,speed,
            !known?"unknown interior, tablet":bare?"no laptop fitted, tablet":speed>.3f?"moving, tablet":"opening laptop view");
        fleetSample(line);
        if(!known || bare || speed>.3f || !vh::invoke<bool>(screenReady))return;
        car=v;
        lens=GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(glass(),layout->lens());
        const auto target=GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(glass(),layout->centre());
        cam=vh::invoke<int>(createCam,style("DEFAULT_SCRIPTED_CAMERA"),lens,Vector3{},40.f,TRUE,2);
        if(cam<=0){cam=0;car={};fleetSample("MDC / laptop camera not created, tablet");return;}
        harm=condition(me,v);missed=0;since=GetTickCount64();
        vh::invoke<void>(nearClip,cam,.025f);
        vh::invoke<void>(pointCam,cam,target);
        vh::invoke<void>(renderCam,TRUE,TRUE,450,TRUE,FALSE,0); // lean in
    }
    const char* ended(Ped me){
        if(!exists(me) || IS_PED_DEAD_OR_DYING(me,FALSE))return "officer down";
        if(!exists(car) || IS_ENTITY_DEAD(car) || !frontSeat(me,car))return "left the seat";
        if(layout->loose && !exists(loose))return "laptop gone";
        if(GET_ENTITY_SPEED(car)>.5f)return "driving";
        const int now=condition(me,car);
        if(now<harm)return "damage";
        harm=now; // health may have recovered since
        return nullptr;
    }
    static bool project(Entity from,const Vector3* corners){
        float quad[8];
        for(int i=0;i<4;++i){
            alignas(16) float x[4]{},y[4]{}; // the native writes past one float on some builds
            if(!vh::invoke<bool>(toScreen,GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(from,corners[i]),x,y) ||
               !std::isfinite(x[0]) || !std::isfinite(y[0]))return false;
            quad[2*i]=x[0];quad[2*i+1]=y[0];
        }
        projectScreen.load()(quad);
        return true;
    }
    void tick(Ped me,bool duty){
        const bool seated=duty && policeSeat(me);
        mdcSeat=seated || (duty && byBike(me));
        if(seated){
            const Vehicle v=GET_VEHICLE_PED_IS_USING(me,FALSE);
            noteRadio(v,GetTickCount64());
            mount(v,GetTickCount64());
        }else if(loose.valid() && (!duty || !exists(looseCar)))unmount();
        if(!mdcWanted.load() || !duty || !projectScreen.load()){release(duty?"MDC closed":"off duty");tried=false;return;}
        if(!cam){
            if(seated && !tried && !(vh::runtime.exists(screenReady) && !vh::invoke<bool>(screenReady))){tried=true;open(me);} // the ticket printer may still have the picture
            if(!cam){mdcState=MdcView::Tablet;return;}
        }
        if(const char* why=ended(me)){release(why);return;}
        const auto now=GetTickCount64();
        // Until the lens arrives the car body can be in the way, so nothing is drawn yet.
        const bool arrived=vh::invoke<bool>(camActive,cam) && distance(lens,vh::invoke<Vector3>(lensAt))<.08f;
        if(arrived && project(glass(),layout->corners)){
            if(mdcState.exchange(MdcView::Laptop)!=MdcView::Laptop)fleetSample("MDC / shown on the laptop");
            missed=0;
        }else if(now-since>1500 && ++missed>30){release(arrived?"screen corners lost":"camera did not arrive");return;}
        mdcStamp=now;
    }
};
