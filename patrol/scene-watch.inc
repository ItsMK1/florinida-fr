// 1.1.0: what an officer on foot does when nobody has to be chased. Shared by patrol backup (responders.inc) and the
// AI partner (partner.inc). Reads custody state only: it never gives a frozen or cuffed person an order.

// Someone the player froze or cuffed and left standing. Escorted, seated, carried and picked-up people are looked after.
bool leftStanding(Ped p){
    if(!p.valid() || p==pickupSubject || p==pickupPassenger)return false;
    const auto* prior=waitingFor(p);
    if(!frozenNow(p) && !(p==suspect && stage==Custody::Cuffed) && !(prior && !prior->car.valid()))return false;
    return exists(p) && !IS_PED_DEAD_OR_DYING(p,FALSE) && IS_PED_ON_FOOT(p) && !GET_VEHICLE_PED_IS_USING(p,FALSE).valid();
}
template<class Taken> Ped nearestLeft(Vector3 from,float range,Taken taken){
    std::vector<Ped> people{suspect};
    for(const auto& order:otherStops)people.push_back(order.person);
    for(const auto& prior:waitingPrisoners)people.push_back(prior.person);
    Ped best{};
    for(auto p:people){
        if(!leftStanding(p) || taken(p))continue;
        const auto at=position(p);
        const float gap=distance(at,from);
        if(gap<=range && std::abs(at.z-from.z)<=5.f){best=p;range=gap;}
    }
    return best;
}

bool (*standFloor)(gps::Position,float&)=gps::collisionFloor; // the tests put their own ground here

struct SceneWatch {
    static constexpr uint64_t goTo=0x14F2E77D95F8EDBAull; // TASK_GO_TO_ENTITY
    static constexpr uint64_t walkTo=0x8705C177A43BB734ull; // walks around walls (priority-scenes.inc)
    static constexpr float ring=7.f;
    Ped who{};
    ULONGLONG next=0;
    // The post by the scene.
    Vector3 post{},around{};
    bool chosen=false,placed=false;
    unsigned walks=0;

    void leavePost(){post=around={};chosen=placed=false;walks=0;}
    // Stand by them and look at them, out of arm's reach.
    void cover(Ped crew,Ped p,ULONGLONG now){
        if(p!=who){who=p;next=0;leavePost();}
        if(now<next)return;
        const float gap=distance(position(crew),position(p));
        if(gap>4.f){
            vh::invoke<void>(goTo,crew,p,4000,2.8f,gap>10.f?2.6f:1.3f);next=now+3000;
        }else{TASK_TURN_PED_TO_FACE_ENTITY(crew,p,2500,0.f,0.f,0.f);next=now+6000;}
    }
    // A clear spot on the scene's own ground, on the officer's side first. False: stay where they are.
    template<class Taken> bool choose(Ped crew,Vector3 scene,Taken taken){
        leavePost();chosen=true;around=scene;
        const auto at=position(crew);
        if(!vh::runtime.exists(walkTo) || distance(at,scene)>40.f)return false;
        const float side=std::hypot(at.x-scene.x,at.y-scene.y)>1.f?std::atan2(at.y-scene.y,at.x-scene.x):0.f;
        for(int i:{0,1,-1,2,-2,3,-3,4}){
            const float turn=side+i*.7853982f;
            Vector3 spot{scene.x+ring*std::cos(turn),scene.y+ring*std::sin(turn),scene.z,0};
            float ground=0;
            if(!standFloor({spot.x,spot.y,scene.z+1.5f},ground) || std::abs(ground-scene.z)>1.6f)continue;
            spot.z=ground;
            if(taken(spot) || vehicleAtPoint(spot,1.f))continue;
            post=spot;placed=true;return true;
        }
        return false;
    }
    // Walk out to the post. They arrive facing away from the scene. True while on the way.
    bool walkOut(Ped crew,ULONGLONG now){
        if(!placed)return false;
        const auto at=position(crew);
        if(std::hypot(at.x-post.x,at.y-post.y)<=1.8f)return false;
        if(now<next)return true;
        if(walks>=2){placed=false;return false;} // no way there: hold here
        ++walks;next=now+9000;
        vh::invoke<void>(walkTo,crew,post,1.f,Entity{},FALSE,0u,0.f);
        return true;
    }
};
