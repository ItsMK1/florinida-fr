// An icon floats over each point the pickup key opens. Sent every frame, so it stays put as the camera turns.
std::atomic<PointDrawer> drawPoints{nullptr};
struct StationIcons {
    static constexpr float range=12.f,lift=.9f; // above the surveyed point, about head height
    bool shown=false;
    void tick(Ped me,bool duty){
        const auto draw=drawPoints.load();
        if(!draw)return;
        FlorinidaPoint icons[8]{};
        int count=0;
        if(exists(me) && !mdcScreen.cam && vh::runtime.exists(MdcScreen::toScreen)){
            const auto here=position(me);
            const std::pair<Site,uint32_t> points[]{{Duty,FlorinidaPointClock},{Armory,FlorinidaPointPistol},{Locker,FlorinidaPointShirt},
                {MotorPool,FlorinidaPointCar},{Workshop,FlorinidaPointWrench}};
            std::vector<Vector3> used; // services sharing one spot stack their icons
            for(const auto& [site,icon]:points){
                // Off duty only the duty point works. Key Lento opens just its motor pool with the key.
                if(!sites[site].set || duty==(site==Duty) || (!ownStation() && site!=MotorPool))continue;
                const auto& p=sites[site].p;
                const float away=distance(here,{p.x,p.y,p.z,0});
                if(away>range || std::abs(here.z-p.z)>2.5f)continue; // not from the floor below
                const Vector3 spot{p.x,p.y,p.z,0};
                const float up=lift+.42f*float(std::count_if(used.begin(),used.end(),[&](const Vector3& u){return distance(u,spot)<1.f;}));
                used.push_back(spot);
                alignas(16) float x[4]{},y[4]{};
                if(!vh::invoke<bool>(MdcScreen::toScreen,Vector3{p.x,p.y,p.z+up,0},x,y) || !std::isfinite(x[0]) || !std::isfinite(y[0]))continue;
                const float nearness=1.f-away/range;
                icons[count++]={x[0],y[0],.032f+.028f*nearness,(std::min)(1.f,.25f+2.f*nearness),icon};
            }
            for(const auto& p:evidencePoints){
                alignas(16) float x[4]{},y[4]{};
                if(count>=int(std::size(icons)) || !vh::invoke<bool>(MdcScreen::toScreen,Vector3{p.x,p.y,p.z+.45f,0},x,y) ||
                   !std::isfinite(x[0]) || !std::isfinite(y[0]))continue;
                icons[count++]={x[0],y[0],.04f,.95f,FlorinidaPointEvidence};
            }
            if(GetTickCount64()<offenderMarkUntil && exists(offenderMark) && count<int(std::size(icons))){
                auto p=position(offenderMark);p.z+=2.3f; // clear of the roof
                alignas(16) float x[4]{},y[4]{};
                if(vh::invoke<bool>(MdcScreen::toScreen,p,x,y) && std::isfinite(x[0]) && std::isfinite(y[0]))
                    icons[count++]={x[0],y[0],.05f,1.f,FlorinidaPointAlert};
            }
        }
        if(count || shown)draw(icons,count);
        shown=count>0;
    }
} stationIcons;
