// Whoever is at the wheel and could have a record.
static Ped driverIn(Vehicle car) {
    const auto p=GET_PED_IN_VEHICLE_SEAT(car,-1);
    return exists(p) && !IS_PED_A_PLAYER(p) && IS_PED_HUMAN(p) && !IS_PED_DEAD_OR_DYING(p,FALSE)?p:Ped{};
}
static PlateScan describePlate(Vehicle car,const std::wstring& plateText) {
    PlateScan result{plateText,{},{},{}};
    struct Chassis {uint64_t key; const wchar_t* make; const wchar_t* model;};
    static constexpr Chassis models[]{
#include "vehicle-names.inc"
    };
    if(vh::runtime.exists(modelOf)) {
        const auto key=vh::invoke<uint64_t>(modelOf,car);
        const auto found=std::lower_bound(std::begin(models),std::end(models),key,[](const Chassis& a,uint64_t b){return a.key<b;});
        if(found!=std::end(models) && found->key==key) {result.make=found->make; result.model=found->model;}
    }
    if(!vh::runtime.exists(getPart) || !vh::runtime.exists(paintRgb)) return result;
    const auto item=fittedSlot(car,primaryPaintSlot);
    uint64_t rgb[3]{};
    if(!item || !vh::invoke<bool>(paintRgb,item,&rgb[0],&rgb[1],&rgb[2]) || rgb[0]>255 || rgb[1]>255 || rgb[2]>255) return result;
    struct Paint {int r,g,b;const wchar_t* name;};
    static constexpr Paint palette[]{{16,16,16,L"Black"},{128,128,128,L"Gray"},{190,190,190,L"Silver"},{238,238,238,L"White"},
        {160,25,27,L"Red"},{34,69,146,L"Blue"},{21,41,73,L"Navy"},{44,100,47,L"Green"},{213,175,35,L"Yellow"},
        {221,115,42,L"Orange"},{113,76,53,L"Brown"},{183,156,118,L"Tan"},{113,64,136,L"Purple"},{213,121,157,L"Pink"},{40,142,143,L"Teal"}};
    unsigned best=UINT_MAX;
    for(const auto& paint:palette) {
        const int r=int(rgb[0])-paint.r,g=int(rgb[1])-paint.g,b=int(rgb[2])-paint.b;
        const unsigned score=r*r+g*g+b*b;
        if(score<best) {best=score;result.color=paint.name;}
    }
    return result;
}
