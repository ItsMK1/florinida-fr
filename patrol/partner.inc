// 1.1.0: the AI partner. One officer of the player's department who follows on foot, rides in the front passenger seat,
// stands by people the player froze or cuffed, and shoots back under the same rule as patrol backup (Responders::engage).
// Runs on the patrol fiber: act() calls or dismisses, run() ticks. No invulnerability, no extra health.
struct Partner {
    static constexpr uint64_t enterCar=0xB92F63573DF1AF55ull,stand=0x126CE6A66E641EC1ull;
    static constexpr float leftBehind=60.f;
    enum class Doing { Following,Covering,Boarding,Riding,Leaving,Waiting,Fighting };
    Responders::Unit self{}; // crew is the officer: engage() and holdTimers() work on it
    SceneWatch watch{};
    Ped handler{};
    unsigned generation=0;
    Doing doing=Doing::Following;
    Vehicle refused{}; // the car whose front seat they were told is not free
    Vector3 lastAt{};
    ULONGLONG lastTick=0,nextFire=0,nextCheck=0,nextOrder=0,boardSince=0,movingAt=0,movedAt=0;
    bool toldBehind=false;

    bool out() const {return self.crew.valid();}
    void publish(){partnerOut=out();}
    void become(Doing next,const char* text){
        if(doing==next)return;
        doing=next;fleetSample(text);
    }
    static void release(Ped p){
        if(!exists(p))return;
        const bool dead=IS_PED_DEAD_OR_DYING(p,FALSE)!=0;
        if(!dead && GET_VEHICLE_PED_IS_USING(p,FALSE).valid()){ // never leave them in the player's car
            vh::invoke<void>(removePed,&p);
            if(!exists(p))return;
        }
        passengerEvents(p,false);
        if(!dead && IS_PED_ON_FOOT(p)){CLEAR_PED_TASKS(p,TRUE,FALSE);TASK_WANDER_STANDARD(p,1.f,0);}
        if(vh::runtime.exists(TrafficStop::releaseTraffic))vh::invoke<void>(TrafficStop::releaseTraffic,&p);
    }
    // Forget first, so nothing that fails below can leave a stale handle in use.
    void end(const char* why){
        if(!out())return;
        const Ped p=self.crew;
        auto marker=self.marker;
        self={};watch={};handler={};refused={};lastAt={};doing=Doing::Following;
        nextFire=nextCheck=nextOrder=boardSince=movingAt=movedAt=0;toldBehind=false;
        publish();
        char line[96];sprintf_s(line,"Partner / ended / %s",why);fleetSample(line);
        marker.update("",{},"blip_style_friendly");
        release(p);
    }
    std::wstring call(Ped me,unsigned gen){
        for(auto id:{enterCar,stand,Responders::approach,removePed})
            if(!vh::runtime.exists(id))return L"Partner unavailable on this build.";
        if(!vh::runtime.spawnPed)return L"Partner unavailable on this build.";
        if(!K9Unit::onFootNow(me))return L"Step out of the car first.";
        const uint64_t key=agency::current().male;
        FleetModel officerModel(key);
        if(!officerModel.wait(gen))return L"Partner not ready. Try again.";
        if(!sameShift(gen) || PLAYER_PED_ID()!=me || !K9Unit::onFootNow(me))return L"Partner request cancelled.";
        const auto here=position(me);
        for(const Vector3 side:{Vector3{1.6f,-1.6f,0,0},Vector3{-1.6f,-1.6f,0,0},Vector3{0,-2.6f,0,0},Vector3{2.6f,0,0,0},Vector3{-2.6f,0,0,0}}){
            auto spot=GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(me,side);
            float ground=0;
            if(!Responders::clearSpawn(spot,.6f) || !standFloor({spot.x,spot.y,here.z+.5f},ground) || std::abs(ground+1.f-here.z)>1.f)continue;
            spot.z=ground+.1f;
            Ped made{};
            if(!vh::runtime.spawnPed(key,spot,GET_ENTITY_HEADING(me),&made) || !exists(made) || made==me)return L"Partner could not join you. Try again.";
            if(vh::invoke<uint64_t>(modelOf,made)!=key || !Responders::showCrew(made) || !sameShift(gen) || PLAYER_PED_ID()!=me ||
               !exists(me) || !closeTo(me,made,15.f)){
                vh::invoke<void>(removePed,&made);
                return L"Partner could not join you. Try again.";
            }
            passengerEvents(made,true);
            self={};watch={};self.crew=made;self.shiftId=gen;handler=me;generation=gen;
            doing=Doing::Following;lastAt=position(made);movingAt=lastTick=GetTickCount64();
            publish();
            fleetSample("Partner / on duty");
            return L"Your partner is with you.";
        }
        return L"No clear spot beside you. Move and try again.";
    }
    std::wstring toggle(Ped me,unsigned gen){
        if(!out())return call(me,gen);
        if(GET_VEHICLE_PED_IS_USING(self.crew,FALSE).valid())return L"Let your partner out of the car first.";
        end("dismissed");
        return L"Partner dismissed.";
    }
    // Stuck or left behind, and nobody can see it: set down once on clear ground near the player, then walk the rest.
    bool catchUp(Ped me,ULONGLONG now){
        const Ped p=self.crew;
        const auto at=position(p),here=position(me);
        const float gap=distance(at,here);
        if(distance(at,lastAt)>2.f || gap<10.f){lastAt=at;movingAt=now;}
        if(gap<15.f){movedAt=0;toldBehind=false;return false;}
        if(movedAt && now-movedAt<60000)return false;
        if((gap<=leftBehind && now-movingAt<8000) || !Responders::canMoveUp(p,me))return false;
        const auto car=GET_VEHICLE_PED_IS_USING(me,FALSE);
        if(car.valid() && GET_ENTITY_SPEED(car)>1.f)return false;
        for(const Vector3 side:{Vector3{0,-12.f,0,0},Vector3{6.f,-10.f,0,0},Vector3{-6.f,-10.f,0,0},Vector3{0,-18.f,0,0},Vector3{12.f,-3.f,0,0},Vector3{-12.f,-3.f,0,0}}){
            auto spot=GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(me,side);
            float ground=0;
            if(!standFloor({spot.x,spot.y,here.z+1.5f},ground) || std::abs(ground-here.z)>2.5f)continue;
            spot.z=ground;
            if(!Responders::clearSpawn(spot,.8f) || vh::invoke<bool>(Responders::sphereVisible,spot,2.f))continue;
            CLEAR_PED_TASKS(p,TRUE,FALSE);
            Responders::setDown(p,spot,GET_ENTITY_HEADING(me));
            movedAt=now;nextOrder=boardSince=0;lastAt=spot;movingAt=now;
            char line[96];sprintf_s(line,"Partner / moved up once / was %.0f m behind",gap);fleetSample(line);
            return true;
        }
        return false;
    }
    const wchar_t* seatRefused(Vehicle car) const {
        if(k9op::bike(k9op::model(car)) || k9op::model(car)==::fleet::policeBike)return L"Your partner can't ride on a motorcycle.";
        if(GET_VEHICLE_MAX_NUMBER_OF_PASSENGERS(car)<1)return L"This vehicle has no seat for your partner.";
        if(!IS_VEHICLE_SEAT_FREE(car,0) || k9SeatReserved(car,0) || k9PrisonerSeat(car,0))return L"The front seat is taken. Your partner waits here.";
        return nullptr;
    }
    void cancelBoarding(){
        if(!boardSince)return;
        CLEAR_PED_TASKS(self.crew,TRUE,FALSE);boardSince=0;nextOrder=0;
    }
    void hold(ULONGLONG now){
        movingAt=now; // standing still on purpose is not stuck
        if(now<nextOrder)return;
        vh::invoke<void>(stand,self.crew,3000);nextOrder=now+2000;
    }
    void board(Ped me,Vehicle car,ULONGLONG now){
        const Ped p=self.crew;
        // Their own entry can already make the seat read as taken.
        if(GET_VEHICLE_PED_IS_USING(p,FALSE)!=car)if(const wchar_t* why=seatRefused(car)){
            cancelBoarding();become(Doing::Waiting,"Partner / waiting / front seat not available");
            if(refused!=car){refused=car;reportUnit(why);}
            hold(now);return;
        }
        refused={};
        const float gap=distance(position(p),position(car));
        if(GET_ENTITY_SPEED(car)>2.f){ // driving off without them
            cancelBoarding();become(Doing::Waiting,"Partner / waiting / car is moving");
            if(gap>leftBehind && !toldBehind){toldBehind=true;reportUnit(L"Your partner is behind you. Stop to let them catch up.");}
            hold(now);return;
        }
        if(catchUp(me,now))return;
        if(!boardSince){boardSince=now;nextOrder=0;become(Doing::Boarding,"Partner / getting in");}
        if(now-boardSince>=12000 && gap<=4.5f){
            SET_PED_INTO_VEHICLE(p,car,0);boardSince=now;nextOrder=now+4000;
            fleetSample("Partner / door blocked / seated directly");
        }else if(now>=nextOrder){
            vh::invoke<void>(enterCar,p,car,10000,0,2.f,1);nextOrder=now+10500;
        }
    }
    void onFoot(Ped me,ULONGLONG now){
        const Ped p=self.crew;
        cancelBoarding();refused={};
        if(catchUp(me,now))return;
        const auto here=position(me);
        if(stage==Custody::Arresting && closeTo(me,suspect,6.f)){hold(now);return;} // stay out of the arrest
        const Ped left=nearestLeft(here,25.f,[](Ped){return false;});
        if(left.valid()){
            if(doing!=Doing::Covering || watch.who!=left){doing=Doing::Following;become(Doing::Covering,"Partner / covering a held suspect");}
            watch.cover(p,left,now);nextOrder=0;movingAt=now;return;
        }
        watch={};
        become(Doing::Following,"Partner / following");
        if(now<nextOrder)return;
        const float gap=distance(position(p),here);
        if(gap<=3.f){hold(now);return;}
        vh::invoke<void>(Responders::approach,p,me,2500,2.4f,gap>7.f?3.f:1.5f);nextOrder=now+1500;
    }
    void tick(Ped me,bool duty,unsigned gen,ULONGLONG now){
        if(!out())return;
        // The pause menu stops the script, not the clock.
        const auto gap=now-std::exchange(lastTick,now);
        if(gap>2000 && gap<now){
            Responders::holdTimers(self,gap,now);
            for(auto* at:{&boardSince,&movingAt,&movedAt})if(*at)*at=(std::min)(*at+gap,now);
        }
        if(!duty || gen!=generation){end(duty?"shift changed":"off duty");return;}
        if(!me.valid() || !exists(me))return; // briefly missing while the game loads: keep them
        if(me!=handler){end("character changed");return;}
        if(IS_PED_DEAD_OR_DYING(me,FALSE)){end("player down");return;}
        const Ped p=self.crew;
        bool look=now>=nextFire;
        if(!look)for(auto one:withIncidentPeds(trafficStop.driver,suspect)) // a shot can show for a single frame
            if(exists(one) && vh::invoke<bool>(Responders::pedShooting,one)){look=true;break;}
        if(look){
            nextFire=now+50;
            if(!exists(p)){end("lost");reportUnit(L"Your partner is gone. Call them again.");return;}
            if(IS_PED_DEAD_OR_DYING(p,FALSE)){end("officer down");reportUnit(L"Your partner is down.");return;}
            if(IS_PED_ON_FOOT(p) && Responders::engage(self,me,now)){
                boardSince=0;become(Doing::Fighting,"Partner / shooting back");return;
            }
            if(doing==Doing::Fighting){nextOrder=0;movingAt=now;watch={};become(Doing::Following,"Partner / shooting over");}
        }
        if(doing==Doing::Fighting || now<nextCheck)return;
        nextCheck=now+200;
        const auto mine=GET_VEHICLE_PED_IS_USING(p,FALSE),car=GET_VEHICLE_PED_IS_USING(me,FALSE);
        const bool seated=exists(mine) && GET_PED_IN_VEHICLE_SEAT(mine,0)==p;
        self.marker.update(seated?"":"Partner",position(p),"blip_style_friendly",false,"blip_law",true,colorFriendly);
        if(seated){
            boardSince=0;watch={};
            if(car==mine){nextOrder=0;lastAt=position(p);movingAt=now;become(Doing::Riding,"Partner / riding in front");return;}
            if(GET_ENTITY_SPEED(mine)<1.f && (doing!=Doing::Leaving || now>=nextOrder)){
                TASK_LEAVE_VEHICLE(p,mine,0,{},0,0);nextOrder=now+4000;
            }
            become(Doing::Leaving,"Partner / getting out");
            return;
        }
        if(doing==Doing::Leaving || doing==Doing::Riding){nextOrder=0;lastAt=position(p);movingAt=now;become(Doing::Following,"Partner / out of the car");}
        if(exists(car) && GET_PED_IN_VEHICLE_SEAT(car,-1)==me)board(me,car,now);
        else onFoot(me,now);
    }
};
Partner aiPartner;
// The officer the player assists at a stop shoots back under the same rule.
struct SceneOfficer {
    Responders::Unit self{};
    ULONGLONG lastTick=0;
    void tick(Ped me,ULONGLONG now){
        const auto gap=now-std::exchange(lastTick,now);
        if(gap>2000 && gap<now)Responders::holdTimers(self,gap,now); // the pause menu
        const auto* scene=activeScene;
        const Ped cop=scene && scene->call && scene->call->incident==Incident::Assist?incidentCivilians[0]:Ped{};
        if(!(cop==self.crew)){Responders::stopCombat(self,"scene over",now);self={};self.crew=cop;}
        if(!exists(cop) || Escort::downed(cop))return;
        if(underTreatment(cop))Responders::stopCombat(self,"officer in care",now); // from the EMS call on, so nobody shoots at a driver who gave up since
        else Responders::engage(self,me,now);
    }
} sceneOfficer;
bool partnerPed(Ped p){return p.valid() && p==aiPartner.self.crew;}
bool partnerFront(){return aiPartner.out();}
