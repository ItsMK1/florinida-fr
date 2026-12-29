// Where each department works: MK's coordinates, 25 Dec 2026. Headings in radians, as Copy current XYZH gives them.
struct SpawnBay { Vector3 p; float heading; };
struct StationSpots {
    unsigned agency;
    Vector3 blip;                              // zero: the state prison next door marks it
    Vector3 duty,armory,locker,pool;
    SpawnBay bays[6];                          // tried in this order; the unused ones stay zero
    Vector3 workshop,jail;                     // zero: the bays are the workshop, no jail of its own
};
inline bool surveyed(const Vector3& p){return p.x!=0.f || p.y!=0.f;}
constexpr StationSpots stationSpots[]{
    {agency::hamlet,{-2616.767f,-3546.816f,9.082f,0},{-2655.045f,-3529.495f,10.362f,0},{-2646.153f,-3522.574f,14.695f,0},
        {-2651.537f,-3536.237f,10.360f,0},{-2663.267f,-3549.382f,8.896f,0},
        {{{-2674.401f,-3547.808f,8.935f,0},3.028789f},{{-2684.660f,-3545.032f,8.787f,0},3.675466f}},
        {-2674.401f,-3547.808f,8.935f,0},{-2617.080f,-3545.542f,9.163f,0}},
    {agency::watsonBay,{-4986.577f,-3373.169f,9.894f,0},{-4981.514f,-3367.406f,4.101f,0},{-4981.514f,-3367.406f,4.101f,0},
        {-4981.514f,-3367.406f,4.101f,0},{-4978.122f,-3364.654f,3.661f,0},
        {{{-4970.724f,-3362.396f,3.426f,0},3.907327f},{{-4973.570f,-3379.271f,3.431f,0},2.231116f}},
        {},{-5001.664f,-3384.448f,3.277f,0}},
    // The jail MK sent is the spare bay itself.
    {agency::mariana,{-3980.843f,-2438.985f,30.729f,0},{-3983.439f,-2447.775f,26.498f,0},{-3983.439f,-2447.775f,26.498f,0},
        {-3983.439f,-2447.775f,26.498f,0},{-3988.708f,-2448.463f,25.795f,0},
        {{{-3978.420f,-2452.925f,25.062f,0},2.733733f},{{-3974.942f,-2454.607f,25.062f,0},2.670933f}},
        {},{-3974.942f,-2454.607f,25.062f,0}},
    // No motor pool point sent: the duty spot serves. No jail point sent either: the spare bay takes prisoners, as in Mariana.
    {agency::capri,{-7035.754f,191.585f,22.278f,0},{-7018.016f,198.511f,9.432f,0},{-7018.016f,198.511f,9.432f,0},
        {-7018.016f,198.511f,9.432f,0},{-7018.016f,198.511f,9.432f,0},
        {{{-7022.106f,221.572f,8.987f,0},4.293291f},{{-7015.386f,210.472f,8.740f,0},3.502915f}},
        {-7014.207f,220.851f,9.196f,0},{-7015.386f,210.472f,8.740f,0}},
    // No jail point sent: the spare bay takes prisoners.
    {agency::portGellhorn,{-6230.786f,3120.962f,11.871f,0},{-6227.148f,3121.321f,6.244f,0},{-6227.148f,3121.321f,6.244f,0},
        {-6227.148f,3121.321f,6.244f,0},{-6224.304f,3135.997f,6.207f,0},
        {{{-6243.389f,3143.890f,5.340f,0},3.193001f},{{-6246.659f,3143.461f,5.292f,0},3.149137f}},
        {},{-6246.659f,3143.461f,5.292f,0}},
    {agency::kelly,{},{-4969.575f,1742.822f,26.931f,0},{-4969.575f,1742.822f,26.931f,0},
        {-4969.575f,1742.822f,26.931f,0},{-4961.928f,1736.563f,26.225f,0},
        {{{-4952.316f,1729.272f,25.513f,0},6.087673f},{{-4950.260f,1737.595f,25.698f,0},6.002821f}},
        {},{}},
    {agency::ambrosia,{-2847.951f,4276.669f,33.222f,0},{-2830.089f,4281.048f,23.833f,0},{-2830.089f,4281.048f,23.833f,0},
        {-2830.089f,4281.048f,23.833f,0},{-2827.655f,4276.582f,23.838f,0},
        {{{-2810.658f,4272.919f,22.962f,0},2.025862f},{{-2817.469f,4251.275f,23.081f,0},2.633217f}},
        {},{-2831.500f,4267.479f,23.222f,0}},
    {agency::belville,{-1457.852f,2861.486f,17.837f,0},{-1484.229f,2856.087f,10.992f,0},{-1484.229f,2856.087f,10.992f,0},
        {-1484.229f,2856.087f,10.992f,0},{-1484.780f,2852.256f,10.976f,0},
        {{{-1497.699f,2860.825f,10.546f,0},3.313340f},{{-1496.010f,2851.351f,10.396f,0},3.314647f}},
        {},{-1446.728f,2873.571f,10.302f,0}},
    {agency::leonard,{-18.284f,4264.281f,5.466f,0},{-30.570f,4251.501f,4.392f,0},{-30.570f,4251.501f,4.392f,0},
        {-30.570f,4251.501f,4.392f,0},{-32.081f,4244.174f,3.847f,0},
        {{{-60.928f,4246.616f,4.018f,0},3.033023f},{{-59.713f,4234.371f,4.074f,0},3.288105f}},
        {},{-68.031f,4228.302f,4.064f,0}},
    // No motor pool point sent: the duty spot serves.
    {agency::waningSands,{137.588f,4122.413f,8.889f,0},{144.055f,4118.853f,4.773f,0},{144.055f,4118.853f,4.773f,0},
        {144.055f,4118.853f,4.773f,0},{144.055f,4118.853f,4.773f,0},
        {{{142.690f,4112.678f,4.040f,0},3.449509f},{{146.196f,4112.929f,4.040f,0},3.458473f}},
        {},{133.038f,4108.766f,4.577f,0}},
    {agency::viceBeach,{1484.646f,409.492f,31.555f,0},{1522.743f,409.229f,5.122f,0},{1522.743f,409.229f,5.122f,0},
        {1522.743f,409.229f,5.122f,0},{1525.790f,404.568f,5.154f,0},
        {{{1467.966f,401.069f,1.975f,0},1.737530f},{{1467.581f,403.935f,1.976f,0},1.754193f},
         {{1554.840f,415.732f,3.614f,0},2.812096f},{{1553.011f,409.783f,3.802f,0},2.849117f},
         {{1515.593f,360.397f,4.327f,0},1.696378f},{{1504.001f,358.924f,4.169f,0},1.692027f}},
        {},{1479.936f,404.443f,4.018f,0}},
    {agency::viceDale,{-781.432f,775.943f,28.899f,0},{-793.191f,804.267f,5.727f,0},{-793.191f,804.267f,5.727f,0},
        {-793.191f,804.267f,5.727f,0},{-789.260f,812.488f,5.727f,0},
        {{{-777.292f,828.467f,3.228f,0},5.369914f},{{-769.762f,826.476f,3.112f,0},4.810382f}},
        {},{-818.901f,827.325f,2.753f,0}},
    {agency::viceCity,{-1256.455f,-1398.819f,27.248f,0},{-1255.669f,-1414.877f,5.771f,0},{-1255.669f,-1414.877f,5.771f,0},
        {-1255.669f,-1414.877f,5.771f,0},{-1262.023f,-1413.301f,5.771f,0},
        {{{-1277.123f,-1433.920f,3.287f,0},2.625413f},{{-1273.404f,-1436.216f,3.384f,0},2.682259f}},
        {},{-1257.915f,-1445.024f,3.671f,0}},
    // One building in Moreau for both.
    {agency::lummox,{-2524.054f,7939.831f,31.750f,0},{-2529.245f,7933.446f,25.199f,0},{-2529.245f,7933.446f,25.199f,0},
        {-2529.245f,7933.446f,25.199f,0},{-2516.497f,7929.810f,25.102f,0},
        {{{-2519.446f,7916.010f,25.168f,0},5.827228f},{{-2495.855f,7915.189f,24.679f,0},0.647456f}},
        {},{-2503.770f,7932.214f,25.280f,0}},
    {agency::highway,{-2524.054f,7939.831f,31.750f,0},{-2529.245f,7933.446f,25.199f,0},{-2529.245f,7933.446f,25.199f,0},
        {-2529.245f,7933.446f,25.199f,0},{-2516.497f,7929.810f,25.102f,0},
        {{{-2519.446f,7916.010f,25.168f,0},5.827228f},{{-2495.855f,7915.189f,24.679f,0},0.647456f}},
        {},{-2503.770f,7932.214f,25.280f,0}},
    {agency::rangers,{-2796.453f,8017.893f,12.560f,0},{-2794.839f,8020.740f,6.768f,0},{-2794.839f,8020.740f,6.768f,0},
        {-2794.839f,8020.740f,6.768f,0},{-2799.396f,8023.200f,6.756f,0},
        {{{-2798.244f,8041.556f,5.314f,0},3.190273f},{{-2785.580f,8004.689f,6.807f,0},4.747237f}},
        {},{-2790.487f,8039.378f,5.634f,0}},
};
// Leonida State Prison takes every department's prisoners, and stands in where a station has no jail.
constexpr Vector3 statePrison{-4957.205f,1736.510f,25.415f,0};
inline const StationSpots* spotsOf(unsigned at){
    for(const auto& s:stationSpots)if(s.agency==at)return &s;
    return nullptr;
}
// The selected department's own station; none for Key Lento.
inline const StationSpots* ownStation(){return spotsOf(agency::selected.load());}
// Key Lento's row comes from Florinida FR-station.ini.
struct StationSites {
    using Row=std::array<Location,SiteCount>;
    std::array<Row,agency::readyCount> rows=[]{
        std::array<Row,agency::readyCount> all{};
        for(const auto& s:stationSpots){
            const auto put=[&](Site site,const Vector3& p){all[s.agency][site]={surveyed(p),{p.x,p.y,p.z}};};
            put(Jail,s.jail);put(MotorPool,s.pool);put(Armory,s.armory);put(Locker,s.locker);put(Duty,s.duty);
            put(MotorPoolSpawn,s.bays[0].p);put(Workshop,surveyed(s.workshop)?s.workshop:s.bays[0].p);
        }
        return all;
    }();
    static unsigned at(){return ownStation()?agency::selected.load():agency::keyLento;}
    Row& row(){return rows[at()];}
    const Row& row()const{return rows[at()];}
    Location& operator[](size_t i){return row()[i];}
    const Location& operator[](size_t i)const{return row()[i];}
    auto begin(){return row().begin();}
    auto end(){return row().end();}
} sites;
// The closest place that books prisoners: any station's jail or the state prison.
inline Vector3 jailNear(Vector3 from){
    const auto gap=[&](const Vector3& at){return std::hypot(at.x-from.x,at.y-from.y);};
    Vector3 best=statePrison;
    for(const auto& row:sites.rows){
        const auto& own=row[Jail];
        const Vector3 p{own.p.x,own.p.y,own.p.z,0};
        if(own.set && gap(p)<=gap(best))best=p;
    }
    return best;
}
// Metres to the workshop. Without a point of its own, every bay of the station is one.
inline float workshopRange(Vector3 from){
    const auto gap=[&](const Vector3& at){return std::hypot(at.x-from.x,at.y-from.y,at.z-from.z);};
    const auto& own=sites[Workshop];
    float best=own.set?gap({own.p.x,own.p.y,own.p.z,0}):FLT_MAX;
    if(const auto* s=ownStation();s && !surveyed(s->workshop))
        for(const auto& bay:s->bays)if(surveyed(bay.p))best=(std::min)(best,gap(bay.p));
    return best;
}
