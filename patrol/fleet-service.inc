// Kerosene vehcustom/nokey document these title APIs; all calls run on the story script fiber.
constexpr unsigned primaryPaintSlot=0xfdb508cb, rimSlot=0x5fbd8e4d;
constexpr uint64_t removePart=0xBAF45734DD937C4Eull, itemSlot=0xAC7E989CA0303B7Aull, paintRgb=0xCC9674C536710C5Cull;
constexpr uint64_t unlockDoor=0xF8A2AA2669087595ull, immobilizerA=0xE0EF4FFB6A7C23C7ull, immobilizerB=0xEF7185CF3B34C7C6ull;
constexpr uint64_t playerOwned=0x12C6863A44A5C057ull, stolenFlag=0x200DA36593CD037Eull;
bool canIssueKeys() {
    for(auto id:{unlockDoor,immobilizerA,immobilizerB,playerOwned,stolenFlag})
        if(!vh::runtime.exists(id)) return false;
    return true;
}
void applyFleetKeys(Vehicle car) {
    vh::invoke<void>(playerOwned,car,TRUE);
    vh::invoke<void>(stolenFlag,car,FALSE);
    vh::invoke<void>(unlockDoor,car,1);
    vh::invoke<void>(immobilizerA,car,FALSE);
    vh::invoke<void>(immobilizerB,car,FALSE);
}
constexpr std::array<std::array<int,3>,4> paintTargets{{{240,240,240},{12,12,14},{17,36,68},{165,170,178}}};
unsigned fittedSlot(Vehicle car,unsigned slot) {
    unsigned item=0;
    if(::fleet::readSlot(car,slot,item)) return item;
    return vh::invoke<unsigned>(getPart,car,slot);
}
// One slot of a full recipe; part 0: the police build has nothing there. Returns the part taken off, or 0.
unsigned fitBasePart(Vehicle car,unsigned slot,unsigned part) {
    const auto old=fittedSlot(car,slot);
    if(old==part)return 0;
    const bool take=old && old!=slot && vh::runtime.exists(removePart);
    if(take)vh::invoke<void>(removePart,car,old);
    if(part)vh::invoke<void>(installPart,car,part,FALSE);
    return take?old:0;
}
std::wstring wheelKey(const ::fleet::Trim& trim) {
    wchar_t value[24]{};
    swprintf_s(value,L"%016llX",static_cast<unsigned long long>(trim.model));
    if(trim.agency)return value+(L"-"+std::to_wstring(trim.agency)); // departments share models, not wheels
    return value;
}
unsigned observedFleetRim(const ::fleet::Trim& trim) {
    if(path.empty() || !vh::runtime.exists(itemSlot)) return 0;
    wchar_t value[24]{},*end=nullptr;
    GetPrivateProfileStringW(L"FleetWheels",wheelKey(trim).c_str(),L"",value,24,path.c_str());
    if(wcslen(value)!=8) return 0;
    auto rim=wcstoul(value,&end,16);
    return rim && !*end && vh::invoke<unsigned>(itemSlot,rim)==rimSlot?rim:0;
}
std::wstring saveWheels(Vehicle car,const ::fleet::Trim& trim) {
    if(trim.bike()) return L"This motorcycle has one set of wheels.";
    const auto rim=fittedSlot(car,rimSlot);
    if(!rim || rim==rimSlot || !vh::runtime.exists(itemSlot) || vh::invoke<unsigned>(itemSlot,rim)!=rimSlot)
        return L"Could not read the wheels on this vehicle.";
    wchar_t hex[12]{};
    swprintf_s(hex,L"%08X",rim);
    if(path.empty() || !WritePrivateProfileStringW(L"FleetWheels",wheelKey(trim).c_str(),hex,path.c_str()))
        return L"Could not save this wheel selection.";
    return std::wstring(L"Wheels saved for future ")+trim.label+L" units.";
}
std::wstring cycleWheels(Vehicle car,const ::fleet::Trim& trim) {
    if(trim.bike()) return L"This motorcycle has one set of wheels.";
    if(!vh::runtime.exists(removePart)) return L"Wheel changes unavailable on this build.";
    const auto current=fittedSlot(car,rimSlot);
    if(!current || current==rimSlot) return L"Current wheel item unreadable.";
    // Each alternative is a model in this chassis's catalog in the rims slot.
    const auto standard=::fleet::stockRim(trim);
    auto alternate=trim.model==::fleet::marked[0].model || trim.model==::fleet::marked[1].model?0xad78e3e0u:0xabb1e036u;
    if(alternate==standard)alternate=::fleet::stationRim;
    const auto next=current==standard?alternate:standard;
    vh::invoke<void>(removePart,car,current);
    vh::invoke<void>(installPart,car,next,FALSE);
    for(int tick=0;tick<30 && exists(car);++tick) {
        if(fittedSlot(car,rimSlot)==next) return saveWheels(car,trim);
        vh::runtime.wait(0);
    }
    if(exists(car)) vh::invoke<void>(installPart,car,current,FALSE);
    return L"Wheel change unconfirmed. Original wheels requested.";
}
// A paint may exist in the title catalog but be rejected by the current mod kit.
// Retain alternatives and verify the installed item after the kit has settled.
struct PaintChoice {unsigned item; int error;};
using Palette=std::array<std::vector<PaintChoice>,paintTargets.size()>;
Palette fleetPalette;
bool readPaintRGB(unsigned item,std::array<int,3>& rgb) {
    if(!item || item==primaryPaintSlot || !vh::runtime.exists(paintRgb))return false;
    alignas(16) uint64_t r=0,g=0,b=0;
    if(!vh::invoke<bool>(paintRgb,item,&r,&g,&b) || r>255 || g>255 || b>255)return false;
    rgb={int(r),int(g),int(b)};return true;
}
int paintError(const std::array<int,3>& rgb,size_t colour) {
    if(colour==0){
        const auto minmax=std::minmax_element(rgb.begin(),rgb.end());
        if(*minmax.first<208 || *minmax.second-*minmax.first>20)return INT_MAX;
    }
    int error=0;
    for(size_t n=0;n<3;++n) {const int d=rgb[n]-paintTargets[colour][n];error+=d*d;}
    return error;
}
Palette matchPaints(const std::vector<unsigned>& items) {
    Palette ranked;
    if(!vh::runtime.exists(itemSlot) || !vh::runtime.exists(paintRgb))return ranked;
    for(size_t i=0;i<items.size();++i) {
        if(i && i%128==0) vh::runtime.wait(0);
        const auto item=items[i];
        if(!item || vh::invoke<unsigned>(itemSlot,item)!=primaryPaintSlot)continue;
        std::array<int,3> rgb{};
        if(!readPaintRGB(item,rgb))continue;
        for(size_t c=0;c<ranked.size();++c) {
            const auto error=paintError(rgb,c);
            if(error<80*80)ranked[c].push_back({item,error});
        }
    }
    for(auto& entries:ranked){
        std::stable_sort(entries.begin(),entries.end(),[](auto a,auto b){return a.error<b.error;});
        entries.erase(std::unique(entries.begin(),entries.end(),[](auto a,auto b){return a.item==b.item;}),entries.end());
    }
    return ranked;
}
void fleetSample(const char* text) {
    std::lock_guard<std::mutex> lock(gate);
    constexpr size_t most=24;
    if(fleetSamples.size()>=most)fleetSamples.pop_front();
    fleetSamples.emplace_back(text);
}
// Infer empty stalls only BETWEEN measured ends of a row. The surveyed pad
// can be one end, but the pickup desk, player heading and road are not bays.
struct FleetBay {
    Vector3 point{};
    float heading=0;
};
bool stationPad(Vector3 pad){
    return distance(pad,{-2749.557f,-6235.724f,3.661f,0})<.5f;
}
std::vector<FleetBay> adjacentBays(Vector3 pad,const std::vector<FleetBay>& parked){
    std::vector<FleetBay> choices;
    if(!stationPad(pad))return choices;
    for(size_t i=0;i<parked.size();++i){
        const auto& a=parked[i];
        const float x=std::cos(a.heading),y=std::sin(a.heading);
        for(size_t j=i+1;j<=parked.size();++j){
            const auto b=j==parked.size()?FleetBay{pad,a.heading}:parked[j];
            if(std::abs(std::cos(a.heading-b.heading))<.9848f || std::abs(a.point.z-b.point.z)>.8f)continue;
            const float dx=b.point.x-a.point.x,dy=b.point.y-a.point.y;
            const float span=std::abs(x*dx+y*dy);
            // A gap of four empty 3 m stalls spans 15 m between the
            // parked cars. Use the extra span only with both ends observed,
            // never to extrapolate beyond a row or across a custom pad.
            const float limit=j<parked.size()?18.6f:13.2f;
            if(!std::isfinite(span) || span<5.4f || span>limit || std::abs(y*dx-x*dy)>1.1f)continue;
            const int count=static_cast<int>(std::round(span/3.f));
            if(span/count<2.7f || span/count>3.3f)continue;
            for(int bay=1;bay<count;++bay){
                const float t=float(bay)/count;
                const Vector3 at{a.point.x+t*dx,a.point.y+t*dy,pad.z,0};
                if(distance(at,pad)<2.6f || distance(at,pad)>19.f)continue;
                if(std::any_of(parked.begin(),parked.end(),[&](const auto& p){
                    // Compare footprint separation, independent of ride height.
                    return std::hypot(p.point.x-at.x,p.point.y-at.y)<2.6f;
                }))continue;
                if(std::none_of(choices.begin(),choices.end(),[&](const auto& p){return distance(p.point,at)<1.f;}))
                    choices.push_back({at,a.heading});
            }
        }
    }
    std::sort(choices.begin(),choices.end(),[&](const auto& a,const auto& b){
        return distance(a.point,pad)<distance(b.point,pad);
    });
    return choices;
}
void readFleetPalette(bool primaryOnly) {
    const auto items=::fleet::paintCandidates(primaryOnly);
    auto next=matchPaints(items);
    char detail[180];
    sprintf_s(detail,"Fleet / %s catalog / %zu candidates / white %zu black %zu navy %zu silver %zu",
        primaryOnly?"primary":"extended",items.size(),next[0].size(),next[1].size(),next[2].size(),next[3].size());
    fleetSample(detail);
    for(size_t i=0;i<next.size();++i)if(!next[i].empty())fleetPalette[i]=std::move(next[i]);
}
const wchar_t* paintFailure=L"Paint fitting unavailable on this build.";
unsigned installedPaint(Vehicle car) {
    const auto item=fittedSlot(car,primaryPaintSlot);
    if(item && item!=primaryPaintSlot)return item;
    // The appearance component can still be streaming while the native slot is readable.
    const auto native=vh::invoke<unsigned>(getPart,car,primaryPaintSlot);
    if(native && native!=primaryPaintSlot)return native;
    const auto factory=::fleet::factoryColour(car);
    return factory && vh::runtime.exists(itemSlot) && vh::invoke<unsigned>(itemSlot,factory)==primaryPaintSlot?factory:0;
}
bool isPatrolWhite(unsigned item){
    std::array<int,3> rgb{};
    return readPaintRGB(item,rgb) && paintError(rgb,0)<80*80;
}
// Series X 1.0.2.1 data.rpf@1c396010. A paint preset (6111a819) expands
// via feature f5e9d7df into two layers. Read the colour from fdb508cb,
// but submit the parent as ViceMenu addLook does. Test 28 tried all
// three layers on their own and read back zero for each.
constexpr unsigned patrolPaintPreset(unsigned layer){
    for(const auto* finish:{&::fleet::white,&::fleet::black,&::fleet::sage,&::fleet::chalk,&::fleet::lummox,&::fleet::leonardGreen,&::fleet::riderA,&::fleet::riderB})if(layer==finish->layer)return finish->preset;
    switch(layer){
        case 0x7607d92bu:return 0x5087a284u;
        case 0xbf536a49u:return 0xc2bd872eu;
        default:return 0;
    }
}
void applyPrimaryPaint(Vehicle car,unsigned layer,unsigned old=0){
    if(const auto preset=patrolPaintPreset(layer)){
        // A preset replaces its own layers. Do not strip the original first.
        vh::invoke<void>(installPart,car,preset);
        char note[96];
        sprintf_s(note,"Fleet / paint preset %08X / expected primary %08X",preset,layer);
        fleetSample(note);
        return;
    }
    if(old && old!=primaryPaintSlot){
        if(!vh::runtime.exists(removePart))return;
        vh::invoke<void>(removePart,car,old);
    }
    vh::invoke<void>(installPart,car,layer,FALSE);
}
bool fitPrimaryPaintItem(Vehicle car,unsigned part) {
    if(!part || part==primaryPaintSlot || !exists(car))return false;
    auto old=installedPaint(car);
    if(old==part)return true;
    applyPrimaryPaint(car,part,old);
    for(int tick=0;tick<10 && exists(car);++tick){
        vh::runtime.wait(50);
        if(!exists(car))return false;
        if(installedPaint(car)==part){
            vh::runtime.wait(50);
            if(exists(car) && installedPaint(car)==part)return true;
        }
    }
    if(exists(car) && old && !installedPaint(car))applyPrimaryPaint(car,old);
    paintFailure=L"The vehicle kit did not accept this paint item.";
    return false;
}
bool fitFleetPaint(Vehicle car,uint64_t colour,unsigned* confirmedItem=nullptr) {
    paintFailure=L"Paint fitting unavailable on this build.";
    if(colour>=paintTargets.size() || !exists(car) || !vh::runtime.exists(removePart) ||
       !vh::runtime.exists(paintRgb) || !vh::runtime.exists(itemSlot))return false;
    const auto index=static_cast<size_t>(colour);
    const auto old=installedPaint(car);
    if(index==0 && isPatrolWhite(old)){
        if(confirmedItem)*confirmedItem=old;
        return true;
    }
    auto& choices=fleetPalette[index];
    if(choices.empty())readFleetPalette(true);
    std::array<unsigned,4> attempted{};
    size_t tries=0;
    for(int pass=0;pass<2;++pass){
        if(pass==1)readFleetPalette(false);
        for(auto it=choices.begin();it!=choices.end() && tries<(pass?4u:2u);++it){
            if(!exists(car))return false;
            const unsigned part=it->item;
            if(std::find(attempted.begin(),attempted.end(),part)!=attempted.end())continue;
            attempted[tries++]=part;
            const bool confirmed=fitPrimaryPaintItem(car,part);
            char detail[170];
            sprintf_s(detail,"Fleet / paint %zu / original %08X / attempt %zu / item %08X / %s",
                index,old,tries,part,confirmed?"confirmed":"unconfirmed");
            fleetSample(detail);
            if(confirmed){
                if(confirmedItem)*confirmedItem=part;
                std::rotate(choices.begin(),it,it+1);
                return true;
            }
        }
    }
    if(!tries)paintFailure=L"No compatible primary paint found. Retry the workshop.";
    return false;
}

// Presets can finish streaming after seating. Recheck at the same two points
// as the key handoff. This path must never wait or rescan the catalog.
struct DeliveryPart {unsigned slot=0,part=0;}; // A zero part is left alone.
struct KeyDelivery {
    Vehicle car;
    ULONGLONG issued;
    unsigned keyPass;
    unsigned generation;
    bool verifyWhite;
    unsigned preferred=0;
    ULONGLONG checkAfter=0;
    unsigned original=0;
    bool driverRequired=false;
    std::array<DeliveryPart,6> kit{}; // Equipment confirmed before handover.
    ULONGLONG kitCheckAfter=0;
};
std::vector<KeyDelivery> keyDeliveries;
void verifyUnitPaint(KeyDelivery& delivery,ULONGLONG now,bool finalCheck){
    const auto car=delivery.car;
    const auto item=installedPaint(car);
    const bool white=isPatrolWhite(item);
    const bool checkingRepair=delivery.checkAfter!=0;
    delivery.checkAfter=0;
    if(white){
        fleetSample("Fleet / delivery / patrol white verified");
        return;
    }
    if(checkingRepair) {
        if(!item && delivery.original)applyPrimaryPaint(car,delivery.original);
        // Test 23 returned an empty PAINT1 after applying 07446F7B.
        // Reserve the final seated attempt for a different known white.
        // Never walk the item database or wait for a frame during delivery.
        if(delivery.driverRequired && !finalCheck){
            for(const auto& option:fleetPalette[0]){
                if(option.item==delivery.preferred || option.item==item || option.item==delivery.original)continue;
                char note[136];
                sprintf_s(note,"Fleet / deferred white %08X unconfirmed / slot %08X / alternate %08X",
                          delivery.preferred,item,option.item);
                fleetSample(note);
                delivery.preferred=option.item;
                break;
            }
        }
    }else if(delivery.preferred || !fleetPalette[0].empty()){
        const auto next=delivery.preferred?delivery.preferred:fleetPalette[0].front().item;
        delivery.original=item;
        applyPrimaryPaint(car,next,item);
        delivery.checkAfter=now+500;
        fleetSample("Fleet / delivery / requested patrol white again");
        return;
    }
    fleetSample("Fleet / delivery / white unconfirmed");
    if(finalCheck)report(L"Patrol white unconfirmed. Check the vehicle paint.");
}
void checkDeliveryPaint(KeyDelivery& delivery,ULONGLONG now,bool finalCheck){
    if(!delivery.verifyWhite || delivery.car!=lastFleetCar || !sameShift(delivery.generation)){
        delivery.checkAfter=0;
        return;
    }
    // A delivery can outlive the seating attempt. Do not repaint a car
    // the officer left or never entered. Always finish an in-flight check
    // so a rejected change can restore the original paint.
    if(delivery.driverRequired){
        const auto me=PLAYER_PED_ID();
        if(!me.valid() || GET_PED_IN_VEHICLE_SEAT(delivery.car,-1)!=me){
            delivery.verifyWhite=false;
            if(!delivery.checkAfter)return;
        }
    }
    verifyUnitPaint(delivery,now,finalCheck);
}
// The late preset that resets the paint can also replace the decal, bar, light
// module or extras, as on backup units. Request each lost part once per pass.
void checkDeliveryKit(KeyDelivery& delivery,ULONGLONG now,bool finalCheck){
    const auto car=delivery.car;
    const auto fittedNow=[&](const DeliveryPart& entry){
        return fittedSlot(car,entry.slot)==entry.part || vh::invoke<unsigned>(getPart,car,entry.slot)==entry.part;
    };
    const bool confirming=delivery.kitCheckAfter!=0;
    delivery.kitCheckAfter=0;
    unsigned changed=0,lost=0,lostSlot=0;
    for(const auto& entry:delivery.kit){
        if(!entry.part || fittedNow(entry))continue;
        ++changed;
        if(!confirming){
            vh::invoke<void>(installPart,car,entry.part,FALSE);
            if(fittedNow(entry))continue;
        }
        ++lost;lostSlot=entry.slot;
    }
    if(!changed && !confirming)return;
    char note[120];
    sprintf_s(note,"Fleet / delivery / equipment changed after handover / %u parts / unconfirmed %u / slot %08X",changed,lost,lostSlot);
    fleetSample(note);
    if(!lost)return;
    if(!confirming)delivery.kitCheckAfter=now+500;
    else if(finalCheck)reportUnit(L"Patrol equipment unconfirmed. Check the vehicle.");
}
void finishFleetKeys(ULONGLONG now) {
    for(auto it=keyDeliveries.begin();it!=keyDeliveries.end();) {
        if(it->car!=lastFleetCar || !sameShift(it->generation) || !exists(it->car)){
            it=keyDeliveries.erase(it);continue;
        }
        const auto elapsed=now-it->issued;
        const bool finalCheck=elapsed>=4000;
        const unsigned pass=finalCheck?2u:elapsed>=1000?1u:0u;
        const bool due=pass>it->keyPass;
        if(!due && it->keyPass && it->driverRequired && it->verifyWhite && !it->checkAfter){
            const auto me=PLAYER_PED_ID();
            if(!me.valid() || GET_PED_IN_VEHICLE_SEAT(it->car,-1)!=me)it->verifyWhite=false;
        }
        if(due){
            applyFleetKeys(it->car);
            it->keyPass=pass;
        }
        const bool watched=it->kitCheckAfter || std::any_of(it->kit.begin(),it->kit.end(),[](const auto& entry){return entry.part!=0;});
        if(it->keyPass && watched){
            // Once the officer steps out this car is no longer ours to refit.
            const auto me=PLAYER_PED_ID();
            if(!me.valid() || GET_PED_IN_VEHICLE_SEAT(it->car,-1)!=me){it->kit={};it->kitCheckAfter=0;}
            else if(it->kitCheckAfter?now>=it->kitCheckAfter:due)checkDeliveryKit(*it,now,finalCheck);
        }
        if(it->checkAfter){
            if(now<it->checkAfter){++it;continue;}
            checkDeliveryPaint(*it,now,finalCheck);
        }else if(due) {
            checkDeliveryPaint(*it,now,finalCheck);
        }
        if(finalCheck && !it->checkAfter && !it->kitCheckAfter)it=keyDeliveries.erase(it);
        else ++it;
    }
}
