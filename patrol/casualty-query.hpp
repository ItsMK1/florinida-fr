#pragma once
#include "bridge.hpp"
#include <array>
#include <cmath>

namespace casualty_query {
inline constexpr uint64_t capsule=0x7075537FD7A862E4ull, result=0xAEF704E212175383ull;
struct Samples {unsigned launched=0,completed=0,hits=0,entities=0;};

// Some builds omit dead actors from nearby-ped lists. Sweep the ground in strips only on request.
template<class Visitor> Samples scan(Ped officer,Vector3 center,Visitor visit) {
    Samples stats;
    if(!vh::runtime.exists(capsule) || !vh::runtime.exists(result))return stats;
    for(float direction:{1.f,-1.f}){
        std::array<int,9> pending{};
        for(int i=0;i<9;++i){
            const float dx=float(i-4)*2.15f;
            const float extent=std::sqrt(100.f-dx*dx);
            auto from=center,to=center;
            from.x+=dx;to.x+=dx;
            from.y+=direction*extent;to.y-=direction*extent;
            from.z-=.55f;to.z-=.55f;
            // Pedestrian and ragdoll collision layers. The officer is ignored.
            pending[i]=vh::invoke<int>(capsule,from,to,1.18f,12,officer,7);
            if(pending[i])++stats.launched;
        }
        bool accepted=false;
        for(int frame=0;frame<6;++frame){
            bool waiting=false;
            for(auto& handle:pending){
                if(!handle)continue;
                alignas(16) uint64_t hit=0;
                alignas(16) std::array<float,8> point{},normal{};
                alignas(16) Entity object{};
                const auto state=vh::invoke<unsigned>(result,handle,&hit,point.data(),normal.data(),&object,FALSE);
                if(state==1){waiting=true;continue;}
                handle=0;
                if(state!=2)continue;
                ++stats.completed;
                if(!hit)continue;
                ++stats.hits;
                if(object.valid()){++stats.entities;accepted|=visit(object);}
            }
            if(!waiting)break;
            if(frame<5)vh::runtime.wait(0);
        }
        if(accepted)break;
    }
    return stats;
}
}
