// A small thing held in the right hand on foot: the phone. Never over the radio or a gun.
struct HandProp {
    Object item{};
    Ped holder{};
    uint64_t model=0;
    ULONGLONG retry=0;
    bool ours() const {
        return exists(item) && vh::invoke<bool>(CuffProp::objectType,item) && vh::invoke<uint64_t>(CuffProp::model,item)==model;
    }
    void clear(){
        if(item.valid() && ours())vh::invoke<void>(CuffProp::erase,&item);
        *this={};
    }
    static bool free(Ped me){return gearVisual.item==GearVisual::None && !gearVisual.tabletProp.valid() && GearVisual::eligible(me,true);}
    void hold(Ped me,uint64_t wanted,ULONGLONG now){
        if(item.valid() && (holder!=me || model!=wanted || !free(me) || !ours()))clear();
        if(item.valid() || now<retry || !vh::runtime.spawnObject || !free(me))return;
        retry=now+3000;
        int bone=GET_ENTITY_BONE_INDEX_BY_NAME(me,static_cast<int>(style("PH_R_Hand")));
        if(bone<=0 || bone>=1024)bone=GET_ENTITY_BONE_INDEX_BY_NAME(me,static_cast<int>(style("SKEL_R_Hand")));
        if(bone<=0 || bone>=1024 || !vh::invoke<bool>(CuffProp::objectCheck,wanted))return;
        holder=me;model=wanted;
        if(!vh::runtime.spawnObject(wanted,GET_WORLD_POSITION_OF_ENTITY_BONE(me,bone),&item) || !ours()){item={};return;}
        if(PLAYER_PED_ID()!=me || !free(me)){clear();return;} // the spawn can yield frames
        vh::invoke<void>(CuffProp::collision,item,FALSE,FALSE,FALSE);
        vh::invoke<void>(CuffProp::show,item,TRUE);
        ATTACH_ENTITY_TO_ENTITY(item,me,bone,{0,0,0,0},{0,0,0,0},FALSE,FALSE,FALSE,FALSE,2);
    }
};
std::wstring streetAt(Vector3 at){
    IntelReport line{};
    PatrolIntel::location(line,at,PatrolIntel::roadHash(at),PatrolIntel::streetFile());
    return line.text.rfind(L"on ",0)==0?line.text.substr(3):line.text;
}
// The printer on the passenger seat while a ticket comes out, on camera. Any reason not to, and the paper just slides in.
struct TicketPrinter {
    static constexpr uint64_t printerModel=0xcf36b943cbfe8976ull; // prop_am_receipt_printer_01a, its front on the -y side
    // The paper once it is all out, standing in the slot: top left, top right, bottom right, bottom left.
    static constexpr Vector3 paper[]{{-.04f,.024f,.211f,0},{.04f,.024f,.211f,0},{.04f,-.035f,.095f,0},{-.04f,-.035f,.095f,0}};
    static constexpr Vector3 lens{0,-.34f,.36f,0},aim{0,0,.12f,0};
    static constexpr ULONGLONG showMs=printMs+600,waitMs=500;
    Object prop{};
    Vehicle car{};
    int cam=0,harm=0;
    ULONGLONG wanted=0,since=0;
    void stop(const char* why){
        wanted=0;printerStamp=0;
        if(exists(prop) && vh::invoke<uint64_t>(CuffProp::model,prop)==printerModel)vh::invoke<void>(CuffProp::erase,&prop);
        prop={};car={};
        if(!cam)return;
        const int old=std::exchange(cam,0);
        if(!mdcScreen.cam){ // the laptop has the picture otherwise
            if(const auto project=projectScreen.load())project(nullptr);
            if(vh::invoke<bool>(MdcScreen::camActive,old))vh::invoke<void>(MdcScreen::renderCam,FALSE,FALSE,0,TRUE,FALSE,0);
        }
        vh::invoke<void>(MdcScreen::destroyCam,old,FALSE);
        fleetSample((std::string("Ticket / printer closed / ")+why).c_str());
    }
    static bool ready(Ped me,Vehicle v){ // driving seat, and nobody where the printer goes
        return exists(me) && !IS_PED_DEAD_OR_DYING(me,FALSE) && exists(v) && GET_PED_IN_VEHICLE_SEAT(v,-1)==me &&
            !GET_PED_IN_VEHICLE_SEAT(v,0).valid() && !k9SeatReserved(v,0) && GET_ENTITY_SPEED(v)<=.5f &&
            vh::invoke<uint64_t>(modelOf,v)!=::fleet::policeBike; // no seat to stand it on
    }
    void start(Ped me){ // tried again until waitMs: the game picture can take a frame to come back from the laptop
        if(!exists(me))return;
        const Vehicle v=GET_VEHICLE_PED_IS_USING(me,FALSE);
        if(!projectScreen.load() || !vh::runtime.spawnObject || !ready(me,v))return;
        for(const auto id:{MdcScreen::createCam,MdcScreen::destroyCam,MdcScreen::pointCam,MdcScreen::renderCam,MdcScreen::camActive,
                MdcScreen::nearClip,MdcScreen::toScreen,MdcScreen::screenReady,MdcScreen::health})if(!vh::runtime.exists(id))return;
        const int seat=GET_ENTITY_BONE_INDEX_BY_NAME(v,static_cast<int>(style("seat_pside_f")));
        if(seat<=0 || seat>=1024 || !vh::invoke<bool>(MdcScreen::screenReady) || !vh::invoke<bool>(CuffProp::objectCheck,printerModel))return;
        auto at=GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(v,GET_WORLD_POSITION_OF_ENTITY_BONE(v,seat));
        // From the seat point down to the cushion, measured on the Stanier and Granger, and on the Lowline.
        at.z-=vh::invoke<uint64_t>(modelOf,v)==MdcScreen::layouts[0].model?.04f:.11f;
        wanted=0;
        Object made{};
        if(!vh::runtime.spawnObject(printerModel,GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(v,at),&made) || !exists(made))return;
        prop=made;
        if(!ready(me,v) || mdcScreen.cam || mdcWanted.load()){stop("");return;} // the spawn can yield frames
        car=v;
        vh::invoke<void>(CuffProp::collision,prop,FALSE,FALSE,FALSE);
        vh::invoke<void>(CuffProp::show,prop,TRUE);
        ATTACH_ENTITY_TO_ENTITY(prop,car,-1,at,{0,0,-1.5708f,0},FALSE,FALSE,FALSE,FALSE,2); // front to the driver
        // From the car: the printer itself may not have moved into place before the next frame.
        const auto seen=[&](Vector3 p){return GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(car,{at.x+p.y,at.y-p.x,at.z+p.z,0});};
        cam=vh::invoke<int>(MdcScreen::createCam,style("DEFAULT_SCRIPTED_CAMERA"),seen(lens),Vector3{},40.f,TRUE,2);
        if(cam<=0){cam=0;stop("");return;}
        since=GetTickCount64();harm=MdcScreen::condition(me,car);
        vh::invoke<void>(MdcScreen::nearClip,cam,.025f);
        vh::invoke<void>(MdcScreen::pointCam,cam,seen(aim));
        vh::invoke<void>(MdcScreen::renderCam,TRUE,FALSE,0,TRUE,FALSE,0);
        fleetSample("Ticket / printer on camera");
    }
    void tick(Ped me,bool duty,ULONGLONG now){
        if(!cam){
            if(!wanted)return;
            if(!duty || now-wanted>waitMs){wanted=0;fleetSample("Ticket / printer not shown");return;}
            if(!mdcScreen.cam && !mdcWanted.load())start(me); // the laptop gives the picture back first
            return;
        }
        const char* why=!duty?"off duty":mdcScreen.cam || mdcWanted.load()?"MDC opened":!ready(me,car)?"left the seat or driving":
            !exists(prop)?"printer gone":MdcScreen::condition(me,car)<harm?"damage":now-since>showMs?"done":nullptr;
        if(why){stop(why);return;}
        if(!vh::invoke<bool>(MdcScreen::camActive,cam))return;
        if(MdcScreen::project(prop,paper))printerStamp=now;
    }
} ticketPrinter;
// The ticket printed in the MDC (ticketOrder, under gate): carried over, handed in at the window, signed or refused.
struct TicketDesk {
    static constexpr ULONGLONG signMs=3000;
    static constexpr float reach=2.5f,lost=80.f;
    static constexpr unsigned resisting=1u<<10; // mdt::offenses "Resisting arrest"
    TicketOrder order{};
    unsigned generation=0,refusals=0;
    ULONGLONG asked=0,movedAt=0;
    std::optional<unsigned> forced; // tests: the next draw
    std::mt19937 rng{std::random_device{}()};
    unsigned draw(){return forced?*std::exchange(forced,std::nullopt):rng()%100;}
    bool open() const {return order.id!=0;}
    void publish(TicketEvent::Step step,std::wstring street={},std::wstring plate={}){
        std::lock_guard<std::mutex> lock(gate);
        ticketEvents.push_back({step,order.id,std::move(street),std::move(plate)});
    }
    void close(){
        padWanted=0;padWalkOff=false;order={};refusals=0;asked=0;
        std::lock_guard<std::mutex> lock(gate);ticketOut=false;ticketOrder.reset();
    }
    void drop(){if(open())publish(TicketEvent::Step::Void);close();}
    bool within(Ped me) const {
        return open() && !asked && exists(me) && IS_PED_ON_FOOT(me) && exists(order.driver) &&
            !IS_ENTITY_DEAD(order.driver) && closeTo(me,order.driver,reach);
    }
    std::wstring serve(Ped me,unsigned shiftNow,ULONGLONG now){
        if(!open() || generation!=shiftNow)return L"No printed ticket. Write one in the MDC first.";
        if(asked)return L"Wait while the driver signs.";
        if(!within(me))return L"Stand beside the driver to hand over the ticket.";
        const auto car=GET_VEHICLE_PED_IS_USING(order.driver,FALSE);
        if(car.valid() && GET_ENTITY_SPEED(car)>1.f)return L"Wait for the vehicle to stop.";
        asked=now;
        publish(TicketEvent::Step::Asked);
        return order.warning?L"Here is your written warning. Please sign at the bottom.":L"Sign here, please. It is not an admission of guilt.";
    }
    void tick(Ped me,bool duty,unsigned shiftNow,ULONGLONG now){
        bool fresh=false;
        if(!open()){
            std::lock_guard<std::mutex> lock(gate);
            if(!ticketOrder)return;
            order=*std::exchange(ticketOrder,std::nullopt);generation=ticketShift;
            fresh=true;
        }
        if(!duty || shiftNow!=generation){drop();return;}
        const char* why=!exists(order.driver)?"driver gone":IS_ENTITY_DEAD(order.driver)?"driver dead":
            trafficStop.pursuit && trafficStop.driver==order.driver?"driver fled":
            exists(me) && distance(position(me),position(order.driver))>lost?"driver out of reach":nullptr;
        if(why){
            fleetSample((std::string("Ticket / void / ")+why).c_str());
            drop();reportUnit(L"Ticket void. The driver is gone.");
            return;
        }
        if(fresh){ // fills in the street and the car on the form
            const auto stopped=order.driver==trafficStop.driver?trafficStop.vehicle:GET_VEHICLE_PED_IS_USING(order.driver,FALSE);
            std::wstring plate;
            if(exists(stopped) && !readPlate(stopped,plate))plate.clear();
            movedAt=now;ticketPrinter.wanted=now;
            publish(TicketEvent::Step::Printed,exists(me)?streetAt(position(me)):std::wstring{},plate);
        }
        // On the pad from the printer until it is served; a drawn weapon puts it away (GearVisual::blocked).
        const bool walks=exists(me) && IS_PED_ON_FOOT(me);
        if(!walks || GET_ENTITY_SPEED(me)>.3f || playerMoveIntent())movedAt=now;
        padWanted=!walks?0u:now-movedAt>600?GearVisual::Pad:padWalkOff?0u:GearVisual::PadWalk;
        if(!asked)return;
        if(!exists(me) || !closeTo(me,order.driver,reach+1.5f)){asked=0;reportUnit(L"Stay with the driver while they sign.");return;}
        if(now-asked<signMs)return;
        asked=0;
        const bool refuses=!order.warning && draw()<(refusals?50u:10u);
        fleetSample(refuses?"Ticket / refused":"Ticket / signed");
        if(!refuses){publish(TicketEvent::Step::Signed);reportUnit(L"The driver signed.");close();return;}
        if(order.court && !refusals++){
            reportUnit(L"The driver refuses to sign, and this violation requires it. Serve it once more as a final warning.");
            return;
        }
        publish(TicketEvent::Step::Refused);
        if(order.court){
            witnessed(order.driver,resisting);
            reportUnit(L"Refused again. You can arrest the driver for resisting.");
        }else reportUnit(L"The driver refused to sign. It is noted on the ticket, and they may go.");
        close();
    }
} ticketDesk;
