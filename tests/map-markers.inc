// 0.8.0 map markers: one department blip from afar, distinct tinted service icons up close, colour and scale
// only after a sprite, hysteresis, relocated and blank sites, jail rules and guarded optional natives.
// Own blip table on the custody mock's cells; no game. Included by tests/custody.cpp at file scope.
namespace map_test {
struct Blip { bool live=false; unsigned style=0,sprite=0,colour=0; float scale=0; Vector3 at{}; };
std::array<Blip,512> blips; // every test creation gets a fresh slot from 40
size_t nextBlip=40;
std::string log;
bool refuseColour=false, refuseScale=false; // refused: the call is logged, returns false and changes nothing
Blip& blip(uint64_t id) { expect(id<blips.size() && blips[id].live); return blips[id]; }
uint64_t* call() {
    std::fill(std::begin(ret),std::end(ret),0);
    switch(current) {
        case 0x09692FFDAAB262ACull: {
            expect(nextBlip<blips.size());
            Blip& b=blips[nextBlip]; b=Blip{}; b.live=true; b.style=unsigned(args.at(0));
            std::memcpy(&b.at,args.data()+1,sizeof(b.at)); ret[0]=nextBlip++; log+='A'; break;
        }
        case 0xBF7F4C4E327D05E8ull: ret[0]=args.at(0)<blips.size() && blips[args[0]].live; break;
        case 0xF812ADA38B08B2CDull: expect(args.size()==3 && args[2]==1); blip(args[0]).sprite=unsigned(args[1]); log+='S'; break;
        case 0xB8122E322D15FD34ull: {
            expect(args.size()==3 && args[1]==1); Blip& b=blip(args[0]); log+='C';
            if(!refuseColour) { b.colour=unsigned(args[2]); ret[0]=1; }
            break;
        }
        case 0x84D05DA82C78BBE9ull: {
            expect(args.size()==2); Blip& b=blip(args[0]); log+='Z';
            if(!refuseScale) { std::memcpy(&b.scale,&args[1],sizeof(b.scale)); ret[0]=1; }
            break;
        }
        case 0xB8555AB50D3C3625ull: blip(*reinterpret_cast<const uint64_t*>(args.at(0))).live=false; log+='R'; break;
        default: expect(false); break;
    }
    return ret;
}
unsigned live() { unsigned n=0; for(const auto& b:blips) if(b.live) ++n; return n; }
const Blip* find(unsigned sprite,unsigned style) {
    for(const auto& b:blips) if(b.live && b.sprite==sprite && b.style==style) return &b;
    return nullptr;
}
}

static void exerciseMapMarkers() {
    using namespace patrol;
    const auto originalCall=vh::runtime.call; const auto originalExists=vh::runtime.exists;
    const auto savedSites=sites; const auto savedSamples=fleetSamples;
    const bool colourNoted=blipColourNoted, scaleNoted=blipScaleNoted;
    const bool colourRefusedNoted=blipColourRefusedNoted, scaleRefusedNoted=blipScaleRefusedNoted;
    vh::runtime.call=map_test::call; vh::runtime.exists=[](uint64_t)->BOOL{return TRUE;};
    const auto resetNotes=[]{
        blipColourNoted=blipScaleNoted=blipColourRefusedNoted=blipScaleRefusedNoted=false; fleetSamples.clear();
    };
    resetNotes();
    // The stock sprite names hash to the 1.0.2.1 sprite dump values.
    expect(style("blip_car")==0x682549AAu && style("blip_garage")==0x79B23F08u && style("blip_store_gun")==0x66DB6F9Du &&
           style("blip_ambient_wardrobe")==0x0985827Fu && style("blip_store_gas_station")==0x6A226E4Eu &&
           style("blip_law")==0x11229E72u && style("blip_lock")==0x13184D2Bu);
    const unsigned friendlyStyle=style("blip_style_friendly"), storeStyle=style("blip_style_store");
    constexpr unsigned law=0x11229E72u, lock=0x13184D2Bu, white=0x41DD2EAFu, friendly=0x318069ABu;
    const auto shipped=[]{
        sites[Jail]={true,{-2785.168f,-6253.023f,3.162f}};
        sites[MotorPool]={true,{-2767.338f,-6233.175f,3.827f}};
        sites[Armory]={true,{-2762.336f,-6227.222f,3.827f}};
        sites[Locker]={true,{-2770.943f,-6237.186f,3.827f}};
        sites[Workshop]={true,{-2755.483f,-6266.500f,4.684f}};
    };
    const Vector3 pool{-2767.338f,-6233.175f,3.827f,0}, lockerAt{-2770.943f,-6237.186f,3.827f,0},
                  jailAt{-2785.168f,-6253.023f,3.162f,0};
    const auto from=[&](float metres){return Vector3{pool.x+metres,pool.y,pool.z,0};};
    const auto notes=[](const char* text){
        unsigned n=0; for(const auto& s:fleetSamples) if(s.find(text)!=std::string::npos) ++n; return n;
    };
    shipped();
    Marker motorPool,workshop,locker,armory,jail,dutyPoint;
    StationMap station;
    const auto tickAt=[&](Vector3 me,bool duty,bool prisoner,bool located){
        station.update(located,me,duty,prisoner,motorPool,workshop,locker,armory,jail,dutyPoint);
    };
    const auto service=[&](unsigned sprite,unsigned kind,unsigned colour){
        const auto* b=map_test::find(sprite,kind);
        return b && b->colour==colour && b->scale==.8f;
    };
    // Sprite and native parent style only: neither the tint nor the scale took effect.
    const auto plain=[&](unsigned sprite,unsigned kind){
        const auto* b=map_test::find(sprite,kind);
        return b && b->colour==0 && b->scale==0;
    };
    const auto plainServices=[&]{
        return map_test::live()==5 && plain(style("blip_car"),friendlyStyle) && plain(style("blip_garage"),friendlyStyle) &&
               plain(style("blip_ambient_wardrobe"),friendlyStyle) && plain(style("blip_store_gun"),friendlyStyle) &&
               plain(style("blip_lock"),storeStyle);
    };

    // Far, on duty: one "Key Lento Police Department" law blip at normal scale; jail grouped into it.
    tickAt(from(1000),true,false,true);
    const auto* d=map_test::find(law,friendlyStyle);
    expect(map_test::live()==1 && map_test::log=="ASCZ" && d && d->colour==friendly && d->scale==1.f && distance(d->at,pool)<.001f);
    expect(station.department.label=="Key Lento Police Department" && !motorPool.id && !jail.id && !locker.id);
    // Hysteresis: 95 m keeps the group.
    map_test::log.clear(); tickAt(from(95),true,false,true); expect(map_test::log.empty() && map_test::live()==1);
    // Close: the department gives way to four distinct tinted compact service icons and the jail.
    tickAt(from(80),true,false,true);
    expect(map_test::log=="ASCZASCZASCZASCZASCZR" && map_test::live()==5 && !station.department.id);
    expect(service(0x682549AAu,friendlyStyle,friendly) && service(0x79B23F08u,friendlyStyle,friendly) &&
           service(0x0985827Fu,friendlyStyle,friendly) && service(0x66DB6F9Du,friendlyStyle,friendly));
    const auto* j=map_test::find(lock,storeStyle);
    expect(j && j->colour==white && j->scale==.8f && distance(j->at,jailAt)<.001f && jail.label=="Jail");
    expect(motorPool.label=="Police Motor Pool" && workshop.label=="Police Vehicle Workshop" &&
           locker.label=="Police Locker" && armory.label=="Police Armory");
    // 100 m: still close; an unknown player position keeps the last state.
    map_test::log.clear(); tickAt(from(100),true,false,true); tickAt({},true,false,false);
    expect(map_test::log.empty() && map_test::live()==5);
    // Beyond 110 m: grouped again.
    tickAt(from(120),true,false,true); expect(map_test::live()==1 && station.department.id && !motorPool.id && !jail.id);
    // A prisoner keeps the booking destination: the clustered jail stands in for the department from afar.
    tickAt(from(1000),true,true,true); expect(map_test::live()==1 && jail.id && !station.department.id);
    j=map_test::find(lock,storeStyle);
    expect(j && j->colour==white && j->scale==.8f && distance(j->at,jailAt)<.001f && !map_test::find(law,friendlyStyle));
    // Off duty the jail goes and the station stays as before.
    tickAt(from(1000),false,false,true); expect(map_test::live()==1 && !jail.id && station.department.id);
    tickAt(from(10),false,false,true); expect(map_test::live()==4 && !jail.id && motorPool.id && !station.department.id);
    // A relocated workshop stays separate; a blank locker never shows.
    sites[Workshop]={true,{pool.x+400.f,pool.y,pool.z}}; sites[Locker].set=false;
    tickAt(from(1000),true,false,true);
    expect(map_test::live()==2 && station.department.id && workshop.id && service(0x79B23F08u,friendlyStyle,friendly) && !locker.id);
    tickAt(from(10),true,false,true); expect(map_test::live()==4 && motorPool.id && armory.id && jail.id && !locker.id);
    // A custom jail far from the station is its own marker from afar, with or without a prisoner.
    shipped(); tickAt(from(1000),false,false,true); expect(!jail.id); // off duty: the old jail marker goes
    const Vector3 farJail{pool.x,pool.y+400.f,pool.z,0};
    sites[Jail]={true,{farJail.x,farJail.y,farJail.z}};
    tickAt(from(1000),true,false,true);
    j=map_test::find(lock,storeStyle);
    expect(map_test::live()==2 && station.department.id && j && distance(j->at,farJail)<.001f);
    tickAt(from(1000),true,true,true);
    expect(map_test::live()==2 && station.department.id && jail.id && map_test::find(law,friendlyStyle));
    // No motor pool: the department sits at the locker.
    shipped(); sites[MotorPool].set=false;
    tickAt(from(1000),true,false,true);
    d=map_test::find(law,friendlyStyle); expect(d && distance(d->at,lockerAt)<.001f && !motorPool.id && map_test::live()==1);
    // A custom station far from Key Lento gets a neutral name.
    shipped();
    for(auto& s:sites) s.p.x+=3000.f;
    tickAt(from(5000),true,false,true);
    expect(station.department.label=="Police Department" && map_test::live()==1);
    const auto clearMap=[&]{
        for(auto& s:sites) s.set=false;
        tickAt(from(10),true,false,true); expect(map_test::live()==0);
        shipped(); map_test::log.clear();
    };
    expect(notes("Map / blip")==0); // everything worked so far
    // Optional natives: a missing colour native is skipped and noted once; scale still applies; never throws.
    clearMap();
    vh::runtime.exists=[](uint64_t id)->BOOL{return id!=0xB8122E322D15FD34ull;};
    tickAt(from(10),true,false,true);
    expect(map_test::log=="ASZASZASZASZASZ" && notes("Map / blip colour native missing")==1 && notes("Map / blip")==1);
    // Colour then refused: a separate cause with its own single note.
    clearMap();
    vh::runtime.exists=[](uint64_t)->BOOL{return TRUE;}; map_test::refuseColour=true;
    tickAt(from(10),true,false,true);
    expect(map_test::log=="ASCZASCZASCZASCZASCZ" && notes("Map / blip colour refused")==1 && notes("Map / blip")==2);
    map_test::refuseColour=false;
    clearMap();
    vh::runtime.exists=[](uint64_t id)->BOOL{return id!=0x84D05DA82C78BBE9ull;};
    tickAt(from(10),true,false,true);
    expect(map_test::log=="ASCASCASCASCASC" && notes("Map / blip scale native missing")==1 && notes("Map / blip")==3);
    tickAt(from(1000),true,false,true); expect(notes("Map / blip")==3); // department: still once
    // Test 1 regression: both refused. Sprites keep fitting parent styles; one try per blip, one note per native.
    clearMap(); resetNotes();
    vh::runtime.exists=[](uint64_t)->BOOL{return TRUE;}; map_test::refuseColour=map_test::refuseScale=true;
    tickAt(from(10),true,false,true);
    expect(map_test::log=="ASCZASCZASCZASCZASCZ" && plainServices());
    map_test::log.clear(); tickAt(from(10),true,false,true); expect(map_test::log.empty()); // no retries
    tickAt(from(1000),true,false,true);
    expect(map_test::live()==1 && plain(style("blip_law"),friendlyStyle));
    expect(notes("Map / blip colour refused")==1 && notes("Map / blip scale refused")==1 && notes("Map / blip")==2);
    map_test::refuseColour=map_test::refuseScale=false;
    // Both missing: same look, neither native called, noted as missing.
    clearMap(); resetNotes();
    vh::runtime.exists=[](uint64_t id)->BOOL{return id!=0xB8122E322D15FD34ull && id!=0x84D05DA82C78BBE9ull;};
    tickAt(from(10),true,false,true);
    expect(map_test::log=="ASASASASAS" && plainServices());
    tickAt(from(1000),true,false,true);
    expect(map_test::live()==1 && plain(style("blip_law"),friendlyStyle));
    expect(notes("Map / blip colour native missing")==1 && notes("Map / blip scale native missing")==1 && notes("Map / blip")==2);

    // Hamlet: the station blip at the front door, five services inside, and the clock only while off duty.
    clearMap(); vh::runtime.exists=[](uint64_t)->BOOL{return TRUE;};
    tickAt(from(10),false,false,true); expect(map_test::live()==4 && motorPool.id && !dutyPoint.id);
    const auto hamletSites=savedSites.rows[agency::hamlet];
    agency::selected=agency::hamlet; sites=savedSites;
    const Vector3 hamletPool{-2663.267f,-3549.382f,8.896f,0};
    tickAt({hamletPool.x+500.f,hamletPool.y,hamletPool.z,0},false,false,true);
    d=map_test::find(law,friendlyStyle);
    expect(map_test::live()==1 && d && distance(d->at,spotsOf(agency::hamlet)->blip)<.001f && station.department.label=="Hamlet Police Station");
    tickAt(hamletPool,false,false,true);
    expect(map_test::live()==5 && motorPool.id && locker.id && armory.id && dutyPoint.id && workshop.id && !jail.id);
    d=map_test::find(style("blip_clock"),friendlyStyle);
    expect(d && distance(d->at,{-2655.045f,-3529.495f,10.362f,0})<.001f && dutyPoint.label=="Go on duty");
    d=map_test::find(0x682549AAu,friendlyStyle); expect(d && distance(d->at,hamletPool)<.001f);
    tickAt(hamletPool,true,false,true); expect(map_test::live()==5 && jail.id && !dutyPoint.id);
    // Back to Key Lento while its icons are out: they move, none is left behind.
    agency::selected=agency::keyLento; shipped();
    tickAt(pool,true,false,true); tickAt(pool,true,false,true);
    d=map_test::find(0x682549AAu,friendlyStyle); expect(map_test::live()==5 && d && distance(d->at,pool)<.001f);
    // Station points: nearest within 2.5 m, only for a department that uses them.
    expect(!deskPoint({pool.x,pool.y,pool.z},true));
    agency::selected=agency::hamlet;
    expect(deskPoint({-2655.f,-3529.5f,10.36f},false)==Duty && deskPoint({-2651.5f,-3536.2f,10.36f},true)==Locker &&
           deskPoint({-2646.2f,-3522.6f,14.7f},true)==Armory && deskPoint({hamletPool.x,hamletPool.y,hamletPool.z},true)==MotorPool &&
           deskPoint({-2677.4f,-3547.8f,8.9f},true)==Workshop); // a car's length around the bay
    expect(!deskPoint({-2646.2f,-3522.6f,10.36f},true) && !deskPoint({-2653.3f,-3532.85f,10.36f},true)); // floor below, between two points
    // Every station MK sent: one blip at its map icon, no pile on the shared spot, travel to the duty point, a jail in reach.
    for(const auto& s:stationSpots){
        if(s.agency==agency::hamlet)continue;
        agency::selected=s.agency;
        const auto& home=agency::current();
        expect(ownPoints() && !home.desk && &sites.row()==&sites.rows[s.agency] && sites[Duty].set && sites[Armory].set && sites[Locker].set && sites[MotorPoolSpawn].set);
        const Vector3 away{s.pool.x+500.f,s.pool.y,s.pool.z,0};
        tickAt(away,false,false,true);tickAt(away,false,false,true);
        d=map_test::find(law,friendlyStyle);
        if(surveyed(s.blip))expect(map_test::live()==1 && d && distance(d->at,s.blip)<.001f && station.department.label==home.station);
        else expect(map_test::live()==0); // Kelly and the Highway Patrol: the prison marks it
        tickAt(s.pool,false,false,true);
        const bool apartPool=distance(s.pool,s.duty)>=1.f;
        expect(dutyPoint.id && !armory.id && !locker.id && (motorPool.id!=0)==apartPool && workshop.id && !jail.id && !station.department.id);
        tickAt(s.pool,true,false,true);
        expect(!dutyPoint.id && armory.id && armory.label=="Police Armory and Locker" && !locker.id && (jail.id!=0)==surveyed(s.jail));
        const gps::Position at{s.duty.x,s.duty.y,s.duty.z};
        expect(deskPoint(at,false)==Duty && deskPoint(at,true)==Armory && !deskPoint({s.duty.x+200.f,s.duty.y,s.duty.z},true));
        for(const auto& p:{s.armory,s.locker,s.pool})if(surveyed(p) && distance(p,s.duty)>3.f)expect(!deskPoint({p.x,p.y,p.z},false).has_value()); // off duty
        expect(nearSite(Armory,s.duty) && nearSite(Locker,s.duty) && nearSite(MotorPool,s.pool));
        for(const auto& bay:s.bays)if(surveyed(bay.p))expect(nearSite(Workshop,bay.p)==(!surveyed(s.workshop) || distance(bay.p,s.workshop)<=8.f) && distance(bay.p,s.pool)<70.f);
        if(!surveyed(s.workshop))expect(deskPoint({s.bays[1].p.x,s.bays[1].p.y,s.bays[1].p.z},true).has_value());
        const auto go=stationArrival();expect(go.set && go.p.x==s.duty.x && go.p.y==s.duty.y);
        expect(distance(jailNear(s.pool),surveyed(s.jail)?s.jail:statePrison)<.001f && nearSite(Jail,jailNear(s.pool)));
    }
    agency::selected=agency::keyLento;expect(!ownPoints() && &sites.row()==&sites.rows[agency::keyLento]);
    // The state prison books for everyone, wherever the department is.
    for(unsigned a:{agency::keyLento,agency::hamlet,agency::viceCity,agency::viceBeach}){agency::selected=a;expect(nearSite(Jail,statePrison));}
    // A prisoner driven to the officer's own station can be booked there, at every station.
    for(const auto& s:stationSpots){agency::selected=s.agency;expect(distance(jailNear(s.pool),s.pool)<90.f);}
    // Any station's jail takes the prisoner, and with one in custody the map shows the closest one.
    agency::selected=agency::portGellhorn;
    const Vector3 otherJail=spotsOf(agency::hamlet)->jail;
    expect(nearSite(Jail,otherJail) && distance(jailNear(hamletPool),otherJail)<.001f);
    tickAt(hamletPool,true,false,true);expect(!jail.id);
    tickAt(hamletPool,true,true,true);expect(jail.id && distance(map_test::find(style("blip_lock"),style("blip_style_store"))->at,otherJail)<.001f);
    tickAt({statePrison.x+300.f,statePrison.y,statePrison.z,0},true,true,true);expect(!jail.id); // the prison has a marker of its own
    agency::selected=agency::hamlet;expect(stationArrival().p.x==hamletPool.x);
    agency::selected=agency::keyLento;shipped();tickAt(from(10),true,false,true);tickAt(from(10),true,false,true);
    expect(hamletSites[Duty].set && hamletSites[Workshop].set && !sites[Duty].set);

    clearMap();
    sites=savedSites; fleetSamples=savedSamples; blipColourNoted=colourNoted; blipScaleNoted=scaleNoted;
    blipColourRefusedNoted=colourRefusedNoted; blipScaleRefusedNoted=scaleRefusedNoted;
    vh::runtime.call=originalCall; vh::runtime.exists=originalExists;
    puts("Map markers: department blip from afar, distinct tinted service icons nearby, hysteresis, jail, relocation, guarded natives.");
}
