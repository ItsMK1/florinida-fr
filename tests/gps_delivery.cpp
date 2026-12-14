#include "../gps.cpp"
#include <cstdio>
#include <thread>
#include <stdexcept>
// Load a local copy of LARP's cached game PE as an uninitialized image. This
// checks the actual runtime layout and request delivery without executing title code.
int wmain(int argc, wchar_t** argv) {
    if(argc!=2 && argc!=3) return 2;
    {
        BYTE component[0x310]{},a[0x28]{},b[0x28]{},meta[0x10]{};
        const BYTE* items[]{a,b};
        auto put=[](BYTE* dest,auto value){std::memcpy(dest,&value,sizeof(value));};
        put(component+0x308,items);put(component+0x304,1u);
        put(a+0x10,meta);put(a+0x20,0x07446f7bu);a[0x19]=1;
        put(meta+0xc,0xfdb508cbu);
        auto read=[&]{return fittedFactoryItem(component,0xfdb508cbu);};
        if(read()!=0x07446f7bu || fittedFactoryItem(component,0x96853611u))return 71;
        a[0x19]=0; // Installed child of the paint preset is not a standalone record.
        if(read()!=0x07446f7bu)return 74;
        std::memcpy(b,a,sizeof(b));put(b+0x20,0x7607d92bu);put(component+0x304,2u);
        if(read())return 72;
        put(component+0x304,1025u);
        if(read())return 73;
        puts("Factory paint list read, mismatched slots, pending changes and bad counts passed.");
    }
    const auto pad=gps::stationLanding({-2767.3f,-6233.2f,580.f});
    if(!pad || std::abs(pad->z-3.661f)>.001f || gps::stationLanding({-2700.f,-6233.f,3.f})) return 19;
    gps::streamPosition=gps::Position{1,2,3.6f};
    gps::confirmStreamFloor({1,3,3.6f},3.5f);
    gps::confirmStreamFloor({1,2,3.6f},500.f);
    if(gps::streamedFloor) return 20;
    gps::confirmStreamFloor({1,2,3.6f},3.5f);
    if(gps::streamedFloor!=3.5f) return 21;
    gps::streamPosition.reset(); gps::streamedFloor.reset();
    float landing=0;
    const gps::Position medicalPin{-2143.64f,-5226.41f,9.35f};
    if(!gps::landingFloor(medicalPin,9.35f,landing,[](gps::Position p,float& floor){
        floor=p.z>9.f?9.35f:3.51f;return true;
    }) || landing!=3.51f || gps::surveyedFloor({medicalPin.x+2.f,medicalPin.y}) ||
       gps::landingProbeHeight(medicalPin)>5.1f) return 22;
    gps::streamPosition=gps::Position{medicalPin.x,medicalPin.y,3.51f};
    gps::confirmStreamFloor(*gps::streamPosition,9.35f);
    if(gps::streamedFloor) return 23;
    gps::confirmStreamFloor(*gps::streamPosition,3.54f);
    if(gps::streamedFloor!=3.54f) return 24;
    gps::streamPosition.reset();gps::streamedFloor.reset();
    // The map UI can return a high pin over a flat road. Do not land at the pin
    // or a coarse terrain height until collision reports a plausible surface.
    if(!gps::landingFloor({1,2,800},3.6f,landing,[](gps::Position at,float& hit){
        hit=3.7f; return at.z<7.f;}) || landing!=3.7f) return 16;
    if(gps::landingFloor({1,2,800},3.6f,landing,[](gps::Position,float&){return false;}) ||
       gps::landingFloor({1,2,3},3.6f,landing,[](gps::Position,float& hit){hit=120;return true;})) return 17;
    BYTE slot[0x30]{};
    float mapPoint[]{-2003.62f,-5352.98f,0.f};
    memcpy(slot+0x14,mapPoint,sizeof(mapPoint));
    gps::Point wanted{mapPoint[0],mapPoint[1]};
    if(gps::routedTo(slot,wanted)) return 11;
    slot[0x2e]=1;
    if(!gps::routedTo(slot,wanted) || gps::routedTo(slot,{wanted.x+5.f,wanted.y})) return 12;
    HMODULE image=LoadLibraryExW(argv[1],nullptr,DONT_RESOLVE_DLL_REFERENCES);
    if(!image) return 3;
    if(gps::retailImage()!=reinterpret_cast<BYTE*>(image)) return 4;
    if(gps::load<void*>(reinterpret_cast<BYTE*>(image)+gps::managerRva)!=nullptr) return 5;

    auto base=reinterpret_cast<BYTE*>(image);
    // The catalog can contain empty and non-pointer metadata as well as valid paints.
    alignas(16) BYTE catalog[64]{},items[512]{},meta[32]{};
    unsigned itemOffsets[]{0,64,240,376};
    auto store=[](BYTE* dst,auto value){memcpy(dst,&value,sizeof(value));};
    store(base+0x0ab83eb8,catalog); store(base+0x0ab83ec0,items);
    store(catalog+0x14,3u); store(catalog+0x18,itemOffsets);
    items[64+0x19]=1; store(items+64+0x10,uintptr_t{0x10001}); // inaccessible metadata must not discard later paints
    items[240+0x19]=1; store(items+240+0x10,meta);
    store(meta+0x0c,0xfdb508cbu); store(items+240+0x20,0x11223344u);
    if(fleet::paintCandidates()!=std::vector<unsigned>{0x11223344u}) return 18;
    alignas(16) unsigned traits[]{0,3};
    store(catalog+0x14,4u);
    items[376+0x19]=1;store(items+376+0x20,0x55667788u);
    store(items+376+0x50,traits);store(items+376+0x2c,2u);
    if(fleet::paintCandidates(true)!=std::vector<unsigned>{0x11223344u} ||
       fleet::paintCandidates()!=std::vector<unsigned>{0x11223344u,0x55667788u}) return 19;
    {
        // Check actual title signatures but submit only to a recording stub.
        if(!policePaintLayout(base))return 75;
        BYTE comp[0x310]{},spec[0x10]{},entry[0x28]{},other[0x10]{},queue[16]{};
        const BYTE* fitted[]{entry};
        store(comp+0x304,1u);store(comp+0x308,fitted);
        store(entry+0x10,other);store(other+0xc,0x805d8f10u);
        store(items+240+0x20,0x07446f7bu);
        store(items+376+0x20,0xbe2ab100u);
        store(items+376+0x10,spec);store(spec+0xc,0xace68306u);
        items[376+0x19]=0;
        static unsigned queued[3]{},calls=0;
        const auto record=[](BYTE*,const BYTE* item,unsigned flags,BYTE expand){
            if(flags || expand!=item[0x19] || calls>=2){calls=3;return;}
            queued[calls++]=gps::load<unsigned>(item+0x20);
        };
        store(catalog+0x14,3u); // missing specular, no partial repair
        if(restorePaintPair(base,comp,record) || calls)return 76;
        store(catalog+0x14,4u);store(spec+0xc,0xfdb508cbu);
        if(restorePaintPair(base,comp,record) || calls)return 77;
        store(spec+0xc,0xace68306u);store(other+0xc,0xfdb508cbu);
        if(restorePaintPair(base,comp,record) || calls)return 78;
        store(other+0xc,0x805d8f10u);store(comp+0x288,queue);store(queue+0xc,1u);
        if(restorePaintPair(base,comp,record) || calls)return 79;
        store(queue+0xc,0u);
        const auto invalid=reinterpret_cast<const BYTE*>(uintptr_t{1});
        fitted[0]=invalid;
        if(restorePaintPair(base,comp,record) || calls)return 81;
        fitted[0]=entry;store(entry+0x10,invalid);
        if(restorePaintPair(base,comp,record) || calls)return 82;
        store(entry+0x10,other);store(items+376+0x10,invalid);
        if(restorePaintPair(base,comp,record) || calls)return 83;
        store(items+376+0x10,spec);itemOffsets[3]=0xffffffffu;
        if(restorePaintPair(base,comp,record) || calls)return 84;
        itemOffsets[3]=376;
        if(!restorePaintPair(base,comp,record) || calls!=2 ||
           queued[0]!=0x07446f7bu || queued[1]!=0xbe2ab100u || items[376+0x19])return 80;
        puts("Station paint engine signature, paired layers, pointer, offset, pending kit and occupied-slot guards passed.");
    }
    store(base+0x0ab83eb8,uintptr_t{});store(base+0x0ab83ec0,uintptr_t{});
    auto managerSlot=reinterpret_cast<BYTE**>(base+gps::managerRva);
    *managerSlot=slot;
    float sampledHeight=0;
    if(gps::update(gps::Action::ClearIfAt,{wanted.x+100,wanted.y,0},sampledHeight)!=gps::Result::Cleared ||
       !gps::routedTo(slot,wanted)) return 15;
    *managerSlot=nullptr;
    if(!gps::matches(base,gps::clearRva,gps::clearBytes) ||
       !gps::matches(base,gps::terrainRva,gps::terrainBytes) ||
       !gps::matches(base,gps::groundRva,gps::groundBytes) ||
       !gps::matches(base,0x004b0330,gps::pedGetter)) return 7;
    gps::Position position{};
    if(gps::playerPosition(position)) return 8; // no instantiated player
    if(!gps::teleportLayout(base) || !gps::matches(base,gps::carMove,gps::carMoveBytes) ||
       !gps::matches(base,gps::vehicleLookup,gps::vehicleLookupBytes)) return 9;
    gps::Position p{}; std::optional<float> heading;
    alignas(16) BYTE ped[0xa0]{};
    float identity=1.f,translation[]{0.5f,-1.25f,3.75f};
    int16_t sectors[]{-67,89};
    for(int i=0;i<3;++i) memcpy(ped+0x40+20*i,&identity,4);
    memcpy(ped+0x70,translation,sizeof(translation));
    memcpy(ped+0x7c,sectors,sizeof(sectors));
    auto playerSlot=reinterpret_cast<BYTE**>(base+0x0ab56e38);
    *playerSlot=ped;
    if(!gps::playerPosition(p,&heading) || p.x!=-2143.5f || p.y!=2846.75f || p.z!=3.75f) return 6;
    struct Direction {float rightY,forwardY,radians;};
    for(auto dir:{Direction{0,1,0},Direction{1,0,1.5707963f},Direction{0,-1,3.1415927f},Direction{-1,0,4.712389f}}) {
        float right[]{dir.forwardY,dir.rightY,0},forward[]{-dir.rightY,dir.forwardY,0};
        memcpy(ped+0x40,right,sizeof(right));memcpy(ped+0x50,forward,sizeof(forward));
        if(!gps::playerPosition(p,&heading) || !heading || std::abs(*heading-dir.radians)>0.000001) return 10;
    }
    // A banked basis distinguishes the native right.y input from -forward.x.
    float banked[][4]={{0,0.6f,0.8f,0},{-1,0,0,0},{0,-0.8f,0.6f,0}};
    // Rotate this basis about world Z so both atan2 arguments are nonzero.
    for(auto& row:banked) {
        const float x=row[0],y=row[1];
        row[0]=0.8f*x-0.6f*y; row[1]=0.6f*x+0.8f*y;
    }
    memcpy(ped+0x40,banked,sizeof(banked));
    if(!gps::playerPosition(p,&heading) || !heading || std::abs(*heading-2.4668517)>0.00001) return 12;
    alignas(16) BYTE parent[0x60]{},component[0x8a0]{},pools[0x480]{};
    uint16_t indices[0x48]{};
    auto put=[](BYTE* dst,auto value){memcpy(dst,&value,sizeof(value));};
    ped[0x30]=3; put(ped+0x9c,uint32_t{0x60000});
    put(base+0xabbeed8,indices);put(base+0xabbeee8,pools);put(pools+0x470,component);
    component[0x10]=0x20; put(component+0x898,parent);
    put(parent+0x44,1.f); put(parent+0x54,0.f);
    if(!gps::playerPosition(p,&heading) || !heading || std::abs(*heading-1.5707963)>0.000001 || p.x!=-2143.5f) return 13;
    put(component+0x898,uintptr_t{1});
    if(!gps::playerPosition(p,&heading) || heading) return 14;
    memset(ped+0x40,0,16);
    if(gps::playerPosition(p,&heading)) return 7;
    *playerSlot=nullptr;
    if(gps::playerPosition(p,&heading)) return 8;
    puts("Passed cardinal, tilted and seated XYZH readings and unavailable heading.");
    HANDLE ready=CreateEventW(nullptr,TRUE,FALSE,nullptr);
    HANDLE filtering=CreateEventW(nullptr,TRUE,FALSE,nullptr),resumePump=CreateEventW(nullptr,TRUE,FALSE,nullptr);
    HWND window=nullptr,legacy=nullptr,other=nullptr,child=nullptr;
    std::thread owner([&] {
        WNDCLASSW cls{};
        cls.lpfnWndProc=DefWindowProcW;
        cls.hInstance=GetModuleHandleW(nullptr);
        cls.lpszClassName=L"FlorinidaGpsDeliveryTest";
        const ATOM registered=RegisterClassW(&cls);
        auto make=[&](const wchar_t* caption,HWND parent=nullptr) {
            return registered?CreateWindowExW(WS_EX_NOACTIVATE,cls.lpszClassName,caption,
                (parent?WS_CHILD:WS_POPUP)|WS_VISIBLE,-30000,-30000,1,1,parent,nullptr,cls.hInstance,nullptr):nullptr;
        };
        window=make(argc==3?argv[2]:L"Americas | LarpCity v1.2.4 40 fps 25.0 ms/frame 1234 draws/frame");
        other=make(L"Settings");
        child=make(L"Americas",window);
        legacy=make(L"Legacy title");
        if(legacy) SetPropW(legacy,L"larp.wndproc",reinterpret_cast<HANDLE>(1));
        SetEvent(ready);
        if(window) {
            MSG m;
            while(GetMessageW(&m,nullptr,0,0)>0) {
                if(m.message==WM_APP+18) {
                    SetEvent(filtering);
                    while(WaitForSingleObject(resumePump,5)==WAIT_TIMEOUT) {
                        MSG timer{};
                        if(PeekMessageW(&timer,window,WM_TIMER,WM_TIMER,PM_REMOVE)) DispatchMessageW(&timer);
                    }
                } else DispatchMessageW(&m);
            }
            DestroyWindow(window);
        }
        if(other) DestroyWindow(other);
        if(legacy) {RemovePropW(legacy,L"larp.wndproc"); DestroyWindow(legacy);}
        if(registered) UnregisterClassW(cls.lpszClassName,cls.hInstance);
    });
    WaitForSingleObject(ready,5000);
    bool delivered=window && other && child && legacy && !GetPropW(window,L"larp.wndproc") &&
        gps::titleWindow(legacy) && !gps::titleWindow(child) &&
        gps::request(other,wanted,gps::Action::ToCoords)==gps::Result::NotReady;
    for(auto action: {gps::Action::Place,gps::Action::Clear,gps::Action::ClearIfAt,gps::Action::ToCoords,gps::Action::ToWaypoint}) {
        auto result=gps::request(window,{-2003.62f,-5352.98f},action);
        delivered &= result==gps::Result::Waiting;
        for(int i=0;i<400 && result==gps::Result::Waiting;++i) {
            Sleep(10);
            result=gps::poll();
        }
        delivered &= result==gps::Result::NotReady;
    }
    // Match the observed narrow-pump case. A pending registered message alone
    // cannot execute here. A normal title message delivers exactly on its owner thread.
    if(window) {
        const auto thread=GetWindowThreadProcessId(window,nullptr);
        PostThreadMessageW(thread,WM_APP+18,0,0);
        delivered &= WaitForSingleObject(filtering,3000)==WAIT_OBJECT_0;
        gps::lastConfirmedRoute=gps::Position{medicalPin.x,medicalPin.y,3.51f};
        auto result=gps::request(window,{},gps::Action::ToWaypoint);
        auto preloaded=gps::landingStreamRequest();
        delivered &= result==gps::Result::Waiting && preloaded && preloaded->x==medicalPin.x && preloaded->z==3.51f;
        Sleep(250);PostMessageW(window,WM_TIMER,42,0);
        for(int i=0;i<100 && result==gps::Result::Waiting;++i) {Sleep(10);result=gps::poll();}
        delivered &= result==gps::Result::NotReady && !gps::landingStreamRequest(); // live manager still mandatory
        result=gps::request(window,{},gps::Action::ToWaypoint);
        delivered &= result==gps::Result::Waiting;
        {
            std::lock_guard<std::mutex> lock(gps::gate);
            gps::waitingForGround=true;gps::retryAt=0;gps::deadline=GetTickCount64();
        }
        delivered &= gps::poll()==gps::Result::NoHeight && !gps::landingStreamRequest();
    }
    SetEvent(resumePump);
    if(window) {
        // Clearing the map manually after dispatch wins over the cached streaming hint.
        slot[0x2e]=0;*managerSlot=slot;
        auto result=gps::request(window,{},gps::Action::ToWaypoint);
        for(int i=0;i<100 && result==gps::Result::Waiting;++i) {Sleep(10);result=gps::poll();}
        delivered &= result==gps::Result::NoWaypoint && !gps::lastConfirmedRoute;
        *managerSlot=nullptr;
    }
    if(window) PostThreadMessageW(GetWindowThreadProcessId(window,nullptr),WM_QUIT,0,0);
    owner.join();
    CloseHandle(ready);CloseHandle(filtering);CloseHandle(resumePump);
    if(!delivered) return 6;
    puts("Verified all five requests, filtered title-window delivery, grounded medical waypoint, collision timeout and manually cleared waypoint.");
    return 0;
}

