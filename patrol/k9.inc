// 0.8.0 K9: a native port of DutchxArms' K9 Patrol 0.8.20 (k9_patrol.luau) for the FFR script fiber.
// Inside patrol.cpp's anonymous namespace after serviceCrew. No VISE, listeners or second owner: radio and
// wheel send through sendK9, act() runs the command here, and run() calls K9Unit::tick once per loop.
// Ride and hunt internals live in k9-ops.inc; this file owns lifetime, orders and status.
Ped k9Handle{}; // the live dog, for exclusions read before K9Unit
bool k9Dog(Ped p){return p.valid() && p==k9Handle;}
bool k9Action(Action a){return a>=Action::K9Spawn && a<=Action::K9Dismiss;}

// A slot FFR custody holds or is about to use: the seated or reclaiming prisoner, every retained
// prisoner's seat, and every queued or running Seat order (an undoored one may take any seat of any car).
bool k9PrisonerSeat(Vehicle car,int seat){
    if(!car.valid())return false;
    if(suspect.valid() && transport==car && prisonerSeat==seat)return true;
    for(const auto& prior:waitingPrisoners)if(prior.car==car && prior.seat==seat)return true;
    std::lock_guard<std::mutex> lock(gate);
    auto seating=[&](const Request& r){
        return r.action==Action::Seat && (!r.doorCar.valid() || (r.doorCar==car && static_cast<int>(r.key)==seat));
    };
    return (processing && seating(*processing)) || (pending && seating(*pending)) ||
        std::any_of(assistanceQueue.begin(),assistanceQueue.end(),seating);
}

// Who the K9 may be sent at or keep working: a living human on foot within 100 m, never the officer, the
// dog, a service crew, a scene victim, anyone held by FFR (order, arrest, cuffs, escort, carry, pickup or
// retention) or another script's mission actor. A suspect who fled FFR custody stays a target, also after
// their scene closed and only custody still keeps them. Once an arrest or hold begins they stop qualifying,
// so the K9 yields to the officer. A downed patient EMS is treating is left to the medics.
bool k9TargetEligible(Ped me,Ped p){
    if(!p.valid() || p==me || k9Dog(p) || !exists(p) || !IS_ENTITY_A_PED(p) || IS_ENTITY_DEAD(p) ||
       IS_PED_DEAD_OR_DYING(p,FALSE) || IS_PED_A_PLAYER(p) || !IS_PED_HUMAN(p))return false;
    const bool fled=p==suspect && stage==Custody::Fled;
    if((!fled && underOrder(p)) || serviceCrew(p) || isIncidentCivilian(p) || heldForEms(p) ||
       hasCustodyRestraint(p) || IS_PED_CUFFED(p) || p==pickupSubject || p==pickupPassenger ||
       transportEscort().person==p || playerEscort.person==p || custodyCarry.owns(p))return false;
    if(IS_ENTITY_A_MISSION_ENTITY(p) && !isIncidentPed(p) && p!=trafficStop.driver && !heldAtStop(p) &&
       !(fled && p==releasedWithCustody))return false;
    if(GET_VEHICLE_PED_IS_USING(p,FALSE).valid() || !closeTo(me,p,100.f))return false;
    if(underTreatment(p) && Escort::downed(p))return false;
    return vh::invoke<int>(Responders::health,p)>0;
}

#include "k9-ops.inc"

K9Status k9Published; // under gate

struct K9Unit {
    static constexpr uint64_t model=0x9358E3A84ADD3C63ull; // crm_dog_malinoisbelgian_m_00 (Asset-list-names.csv)
    static constexpr uint64_t modelValid=0x292E82253C0F6216ull,stand=0x126CE6A66E641EC1ull,
        removePed=0x066C9A3A33F10EBFull,setHealth=0x742054EA53D89812ull;
    // Dutch's pose clip and dictionaries, in his fallback order.
    static constexpr unsigned poseClip=0x44E21C90u;
    static constexpr unsigned sitDicts[2]{0xE7B778AFu,0x132A93E4u},lieDicts[2]{0x9D59A1CEu,0xF47D36EDu};
    enum class Mode { Follow,Stay,Sit,Lie };
    struct Pose { unsigned dict=0; ULONGLONG limit=0,played=0,poll=0; bool confirmed=false; };
    Ped dog{},handler{},target{},adopt{};
    unsigned generation=0,serial=0,poseIndex=0;
    bool adopted=false,retained=false,autoRide=true,closeFollow=false,dogOnFoot=false;
    bool handlerOnFoot=false; // the living officer on foot, sampled every 200 ms on duty, with or without a dog
    Mode mode=Mode::Follow;
    Action order=Action::K9Recall; // the running hunt order, for status text
    ULONGLONG nextTask=0,nextCheck=0,quietUntil=0;
    Pose pose{};
    K9Ride ride{};
    K9Hunt hunt{};
    std::wstring text=L"Spawn K9 ready";

    void say(const wchar_t* line){text=line;}
    std::wstring huntSeen; // the last hunt status shown, or the one the order's own text stands for
    std::wstring rideSeen; // the last ride status shown
    bool rideOwned=false;  // the ride owned the previous tick
    // Show a new ride status, else the given fallback. Returns whether the ride status changed.
    bool rideText(const std::wstring& fallback=L""){
        if(ride.status!=rideSeen){rideSeen=ride.status;if(!rideSeen.empty()){say(rideSeen.c_str());return true;}}
        if(!fallback.empty())say(fallback.c_str());
        return false;
    }
    void publish(unsigned gen){
        K9Status s;
        s.generation=gen;s.serial=serial;s.dog=dog;s.target=dog.valid()?target:Ped{};s.adopt=dog.valid()?Ped{}:adopt;
        s.onFoot=handlerOnFoot;s.riding=dog.valid() && ride.aboard();
        s.autoRide=autoRide;s.closeFollow=closeFollow;
        const auto& o=shown; // the last published copy: lock only on a change
        if(o.generation==s.generation && o.serial==s.serial && o.dog==s.dog && o.target==s.target && o.adopt==s.adopt &&
           o.onFoot==s.onFoot && o.riding==s.riding && o.autoRide==s.autoRide && o.closeFollow==s.closeFollow && o.text==text)return;
        s.text=text;
        shown=s;
        std::lock_guard<std::mutex> lock(gate);
        k9Published=std::move(s);
    }
    K9Status shown{};
    static bool onFootNow(Ped me){
        return me.valid() && exists(me) && !IS_PED_DEAD_OR_DYING(me,FALSE) && IS_PED_ON_FOOT(me) &&
            !GET_VEHICLE_PED_IS_USING(me,FALSE).valid();
    }
    // A handle is a K9 only while it still names a non-player, non-human ped of the Malinois model.
    static bool dogIdentity(Ped d){
        return d.valid() && exists(d) && IS_ENTITY_A_PED(d) && d!=PLAYER_PED_ID() && !IS_PED_A_PLAYER(d) &&
            !IS_PED_HUMAN(d) && vh::invoke<uint64_t>(modelOf,d)==model;
    }
    // Every native write to the dog goes through this: the handle may have been reused or swapped.
    bool sameDog() const {return dog!=handler && dogIdentity(dog);}
    // ours: the clip runs on our verified dog. Otherwise only the dictionary request is dropped.
    void endPose(bool ours=true){
        using C=CustodyClips;
        if(pose.dict){
            if(ours && pose.played && vh::runtime.exists(C::stop))vh::invoke<void>(C::stop,dog,pose.dict,poseClip,-4.f);
            if(vh::runtime.exists(C::drop))vh::invoke<void>(C::drop,pose.dict);
        }
        pose={};
    }
    // 1.0.2.1 ped_models.json, Malinois outfit_13_police. Never dress an adopted dog.
    // the dog came without its vest. The table pairs 5508d054 with 4ce91941 (the hash of "outfit_13_police").
    // The second is the outfit's ID: K9 Patrol 0.8.19 logged "Model accepted look 4CE91941 / Applied", and the shepherd
    // lists the same ID with another first value. The first is what we asked for, so the game never found it.
    static constexpr unsigned policeOutfit=0x4ce91941u,policeOutfitIndex=0x5508d054u;
    static bool dressed(unsigned worn){return worn==policeOutfit || worn==policeOutfitIndex;}
    static constexpr uint64_t releaseLook=0x73D9CF64D8561193ull,wearing=0xC876053467457493ull;
    Entity lookJob{};
    ULONGLONG lookUntil=0;
    bool lookApplied=false,lookHeld=false; // lookHeld: a ride or an order kept this request from being applied
    // One deferred retry per dog, only when the ride or an order used up the window before the outfit could be applied.
    enum class LookRetry { Ready,Waiting,Used };
    LookRetry lookRetry=LookRetry::Ready;
    static Entity streamLook(){return wardrobe.modelLook(model,policeOutfit);}
    Entity (*makeLook)()=&K9Unit::streamLook; // replaced only by the host tests
    // Enter or Recall starts boarding before the tick sets rideOwned, so the ride's own phase counts too.
    bool lookRiding() const {return rideOwned || !dogOnFoot || ride.phase!=K9Ride::Phase::Idle;}
    // On foot, following, and not owned by a hunt or the ride.
    bool lookSafe() const {return !lookRiding() && mode==Mode::Follow && !hunt.target.valid();}
    void endLook(){
        lookUntil=0;lookApplied=lookHeld=false;
        if(lookJob.valid())vh::invoke<void>(releaseLook,std::exchange(lookJob,Entity{}));
    }
    void requestLook(ULONGLONG now){
        if(adopted || !sameDog() || lookJob.valid())return;
        for(auto id:{releaseLook,wearing,JasonLocker::loaded,JasonLocker::putOn})
            if(!vh::runtime.exists(id)){fleetSample("K9 / police outfit native unavailable");return;}
        lookJob=makeLook();
        if(lookJob.valid())lookUntil=now+6000;
        else fleetSample("K9 / police outfit unavailable on this image / stock dog retained");
    }
    void checkLook(ULONGLONG now){
        if(!lookJob.valid()){
            // The officer on foot too, or the dog may be about to board again.
            if(lookRetry==LookRetry::Waiting && handlerOnFoot && lookSafe()){lookRetry=LookRetry::Used;requestLook(now);}
            return;
        }
        if(adopted || !sameDog()){endLook();return;}
        if(dressed(vh::invoke<unsigned>(wearing,dog))){
            fleetSample("K9 / police outfit confirmed 4ce91941");endLook();return;
        }
        if(!lookApplied && !lookSafe())lookHeld=true;
        if(now>=lookUntil){
            // Never hold the stream through a ride or an order: release it and ask once more afterwards, also when
            // the order ended just before the timeout.
            if(!lookApplied && lookRetry==LookRetry::Ready && lookHeld){
                lookRetry=LookRetry::Waiting;
                fleetSample(lookRiding()?"K9 / police outfit deferred / riding":"K9 / police outfit deferred / order active");
            }else{
                char line[96];
                sprintf_s(line,"K9 / police outfit unconfirmed / timeout / put on %d / worn %08X",int(lookApplied),
                    vh::invoke<unsigned>(wearing,dog));
                fleetSample(line);
            }
            endLook();return;
        }
        if(lookApplied || !lookSafe() || !vh::invoke<bool>(JasonLocker::loaded,lookJob))return;
        lookApplied=vh::invoke<bool>(JasonLocker::putOn,dog,lookJob,FALSE);
        if(!lookApplied){fleetSample("K9 / police outfit declined");endLook();}
    }
    // Release the request only, never write to a stale dog handle.
    void forget(const wchar_t* why){
        endLook();lookRetry=LookRetry::Ready;leaving=nullptr;
        dog={};k9Handle={};handler={};target={};adopted=retained=dogOnFoot=false;
        mode=Mode::Follow;pose={};poseIndex=0;nextTask=nextCheck=0;
        ride=K9Ride{};hunt=K9Hunt{};rideSeen.clear();rideOwned=false;
        ++serial;say(why);
    }
    // Delete a dog FFR spawned. If the game keeps it, hand it back rather than leak a mission ped.
    static void discard(Ped d){
        Ped handle=d;
        if(vh::runtime.exists(removePed))vh::invoke<void>(removePed,&handle);
        if(exists(d) && vh::runtime.exists(TrafficStop::releaseTraffic)){Ped left=d;vh::invoke<void>(TrafficStop::releaseTraffic,&left);}
    }
    // End duty for this dog. FFR deletes the dog it spawned; an adopted dog is released as found, never
    // deleted. A handle that no longer identifies our dog (gone, reused, another model, a player) is
    // forgotten without any native write; ride and hunt get an empty handle to reset their state only.
    // A living adopted dog still in or on a car is not released yet: it stays tracked with its seat reserved,
    // and tick() comes back here until it is confirmed outside. A dead one on a native seat gets one try, unconfirmed.
    const wchar_t* leaving=nullptr; // why the dog is waiting to be released
    void startRelease(const wchar_t* why){leaving=why;ride.exitTries=0;ride.retryAt=0;}
    void clear(const wchar_t* why,ULONGLONG now=GetTickCount64()){
        const Ped d=dog;
        const bool ours=sameDog();
        hunt.clear(ours?d:Ped{});
        if(ours && adopted && (ride.attached || !IS_ENTITY_DEAD(d))){
            if(!leaving)startRelease(why);
            if(!ride.letGo(d,now)){endPose();target={};say(ride.status.c_str());return;}
        }
        ride.clear(ours?d:Ped{});endPose(ours);
        if(ours){
            if(adopted){
                // Never leave a released dog in a parked car's seat: it would block the next prisoner.
                int held=-2;
                const Vehicle car=k9op::seatOf(d,held);
                if(car.valid()){
                    if(GET_ENTITY_SPEED(car)<.4f && k9op::has(k9op::warpOut))vh::invoke<void>(k9op::warpOut,d);
                }else if(!IS_ENTITY_DEAD(d) && !GET_VEHICLE_PED_IS_USING(d,FALSE).valid())CLEAR_PED_TASKS(d,TRUE,FALSE);
                passengerEvents(d,false);
                TrafficStop::releaseRunner(d,retained);
            }else discard(d);
        }
        forget(why);
    }
    void unavailable(){
        quietUntil=GetTickCount64()+5000;
        try{clear(L"K9 unavailable on this build");}
        catch(const vh::Missing&){forget(L"K9 unavailable on this build");}
    }
    void assign(Ped d,Ped me,unsigned gen,bool found){
        dog=d;k9Handle=d;handler=me;generation=gen;adopted=found;retained=false;
        target={};adopt={};mode=Mode::Follow;pose={};poseIndex=0;nextTask=nextCheck=0;dogOnFoot=true;
        ride=K9Ride{};hunt=K9Hunt{};rideSeen.clear();rideOwned=false;lookRetry=LookRetry::Ready;
        ++serial;
    }
    void hold(ULONGLONG now){
        vh::invoke<void>(stand,dog,3000); // short stand tasks expire by themselves
        nextTask=now+2000;
    }
    void follow(Ped me,ULONGLONG now){
        const float nearBy=closeFollow?1.4f:2.2f;
        const float metres=distance(position(me),position(dog));
        if(metres<=nearBy){hold(now);return;}
        vh::invoke<void>(Responders::approach,dog,me,2500,nearBy-.6f,metres>7.f?3.f:1.5f);
        nextTask=now+1500;
    }
    // Dutch's pose(): each dictionary in turn, confirmed playback, else back to Follow.
    void stepPose(ULONGLONG now){
        using C=CustodyClips;
        const bool sit=mode==Mode::Sit;
        for(auto id:{C::load,C::ready,C::drop,C::play,C::playing,C::stop})
            if(!vh::runtime.exists(id)){mode=Mode::Follow;nextTask=0;say(L"Pose unavailable | Following");return;}
        if(!pose.dict){
            if(poseIndex>=2){mode=Mode::Follow;nextTask=0;say(sit?L"Sit failed | Following":L"Lie down failed | Following");return;}
            const unsigned d=(sit?sitDicts:lieDicts)[poseIndex++];
            if(vh::runtime.exists(C::valid) && !vh::invoke<bool>(C::valid,d))return;
            vh::invoke<void>(C::load,d);
            pose.dict=d;pose.limit=now+4000;
            return;
        }
        if(pose.played){
            if(now<pose.poll)return;
            if(vh::invoke<bool>(C::playing,dog,pose.dict,poseClip,1) || vh::invoke<bool>(C::playing,dog,pose.dict,poseClip,3)){
                if(!pose.confirmed)say(sit?L"Sit":L"Lie down");
                pose.confirmed=true;pose.poll=now+600;
            }else if(now>pose.played+1250)endPose();
            return;
        }
        if(now>pose.limit){endPose();return;}
        if(!vh::invoke<bool>(C::ready,pose.dict))return;
        C::Params arg;
        arg.dict=pose.dict;arg.clip=poseClip;arg.fadeIn=.3f;arg.fadeOut=.2f;arg.duration=-1;arg.flags=1;arg.secondary=1;
        vh::invoke<void>(C::play,dog,&arg);
        pose.played=now;pose.poll=now+350;
    }
    // The aimed male Malinois within 15 m, on foot and ambient: any mission animal, ours included, is refused.
    static bool adoptable(Ped me,Ped p){
        return p.valid() && p!=me && dogIdentity(p) && !IS_ENTITY_A_MISSION_ENTITY(p) && !IS_ENTITY_DEAD(p) &&
            !GET_VEHICLE_PED_IS_USING(p,FALSE).valid() && closeTo(me,p,15.f) && !serviceCrew(p);
    }
    void tick(Ped me,bool duty,unsigned gen,ULONGLONG now){
        if(!dog.valid()){
            if(!duty){adopt={};handlerOnFoot=false;publish(gen);return;}
            if(now>=nextCheck && now>=quietUntil){
                nextCheck=now+200;
                handlerOnFoot=onFootNow(me);
                Ped seen{};
                if(handlerOnFoot){
                    const Entity focus=fieldTarget();
                    if(focus.valid() && adoptable(me,focus))seen=focus;
                }
                adopt=seen;
            }
            publish(gen);
            return;
        }
        // Waiting for the dog to get out: look every 200 ms, not every script tick. A new shift is handled at once.
        if(leaving && gen==generation && now<nextCheck){publish(gen);return;}
        if(leaving || !duty || gen!=generation || me!=handler || !exists(me) || IS_PED_DEAD_OR_DYING(me,FALSE)){
            const wchar_t* why=!duty?L"Off duty":gen!=generation?L"Shift changed":leaving?leaving:L"Player unavailable or changed";
            if(leaving && gen!=generation)startRelease(why); // a new shift tries again
            generation=gen;
            clear(why,now);
            if(leaving)nextCheck=now+200;
            handlerOnFoot=duty && onFootNow(me);
            publish(gen);
            return;
        }
        if(now>=nextCheck){
            nextCheck=now+200;
            handlerOnFoot=onFootNow(me);
            // clear() writes nothing to a handle that is not our dog, but still drops the clips we streamed.
            if(!sameDog()){clear(exists(dog)?L"K9 unavailable":L"K9 down or lost | Spawn K9 ready");publish(gen);return;}
            if(IS_ENTITY_DEAD(dog) || vh::invoke<int>(Responders::health,dog)<=0){
                clear(L"K9 down or lost | Spawn K9 ready",now);publish(gen);return;
            }
            dogOnFoot=IS_PED_ON_FOOT(dog) && !GET_VEHICLE_PED_IS_USING(dog,FALSE).valid();
            checkLook(now);
            Ped seen{};
            if(dogOnFoot){
                const Entity focus=fieldTarget();
                if(focus.valid() && k9TargetEligible(me,focus))seen=focus;
            }
            target=seen;
            // Abort a stale order: the person left, was taken into custody or an arrest began.
            if(hunt.target.valid() && !k9TargetEligible(me,hunt.target)){
                const char* why=hunt.lostReason(me,dog,now);
                const std::wstring told=why?std::wstring(why,why+std::strlen(why)):L"Target ended";
                hunt.clear(dog);mode=Mode::Follow;nextTask=0;say((told+L" | Following").c_str());
            }
        }
        if(hunt.target.valid()){
            if(hunt.step(me,dog,now)){
                if(hunt.status!=huntSeen){huntSeen=hunt.status;say(huntSeen.c_str());}
                publish(gen);return;
            }
            mode=Mode::Follow;nextTask=0;say((hunt.status+L" | Following").c_str());
        }
        const bool owned=ride.step(me,dog,now,autoRide && mode==Mode::Follow);
        const bool fresh=rideText();
        if(owned){rideOwned=true;publish(gen);return;}
        if(rideOwned){rideOwned=false;if(!fresh)say(mode==Mode::Stay?L"Stay":L"Following");}
        if(mode==Mode::Sit || mode==Mode::Lie)stepPose(now);
        else if(now>=nextTask){
            // A fresh identity check before each task write (every 1.5-2 s), not only every 200 ms.
            if(!sameDog()){clear(L"K9 unavailable");publish(gen);return;}
            if(mode==Mode::Stay)hold(now);
            else follow(me,now);
        }
        publish(gen);
    }
    std::wstring spawn(Ped me,unsigned gen){
        if(!vh::runtime.spawnPed || !vh::runtime.exists(modelValid) || !vh::invoke<bool>(modelValid,model))
            return L"K9 unavailable on this build.";
        if(!IS_PED_ON_FOOT(me) || GET_VEHICLE_PED_IS_USING(me,FALSE).valid())return L"Exit the vehicle first.";
        const auto at=GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(me,{0,2.7f,0,0});
        Ped made{};
        if(!vh::runtime.spawnPed(model,at,GET_ENTITY_HEADING(me),&made) || !exists(made) || made==me)
            return L"K9 spawn failed. Retry on open ground.";
        // Never touch a handle that is not the new dog; streaming may have yielded, so recheck the request.
        if(!dogIdentity(made))return L"K9 spawn failed. Retry on open ground.";
        if(!sameShift(gen) || PLAYER_PED_ID()!=me || !exists(me) || !closeTo(me,made,12.f)){
            discard(made);
            return L"Stay still on open ground and retry.";
        }
        assign(made,me,gen,false);
        passengerEvents(made,true);
        requestLook(GetTickCount64());
        say(L"Belgian Malinois on duty");
        fleetSample("K9 / spawned");
        return L"K9 on duty.";
    }
    std::wstring adoptDog(Ped me,Ped p,unsigned gen){
        if(!p.valid() || fieldTarget()!=p || !adoptable(me,p))return L"Aim at a male Belgian Malinois within 15 m.";
        assign(p,me,gen,true);
        retained=TrafficStop::retainRunner(p);
        CLEAR_PED_TASKS(p,TRUE,FALSE);
        passengerEvents(p,true);
        say(L"Existing K9 on duty | gear unchanged");
        fleetSample(retained?"K9 / adopted / retained":"K9 / adopted");
        return L"Existing K9 on duty.";
    }
    std::wstring heal(){
        for(auto id:{Responders::health,Responders::maxHealth,setHealth})
            if(!vh::runtime.exists(id))return L"K9 healing unavailable on this build.";
        const int full=vh::invoke<int>(Responders::maxHealth,dog,FALSE);
        const int hp=vh::invoke<int>(Responders::health,dog);
        if(hp<=0 || IS_PED_DEAD_OR_DYING(dog,FALSE))return L"The K9 cannot be revived.";
        if(full<=0)return L"K9 maximum health unavailable.";
        if(hp>=full)return L"K9 already at full health.";
        vh::invoke<void>(setHealth,dog,full,Entity{},FALSE,FALSE);
        return vh::invoke<int>(Responders::health,dog)>=full?L"K9 healed.":L"K9 heal not confirmed.";
    }
    // Script fiber, from act(). The request was pinned by sendK9; recheck it against the live dog.
    std::wstring command(const Request& r,Ped me,ULONGLONG now){
        const Action a=r.action;
        if(!r.fromK9)return L"Use the K9 commands.";
        if(r.k9Dog!=dog || r.key!=serial)return L"K9 changed. Check the K9 status and try again.";
        if(a==Action::K9Spawn)return dog.valid()?L"K9 already on duty.":spawn(me,r.shift);
        if(a==Action::K9Adopt)return dog.valid()?L"K9 already on duty.":adoptDog(me,r.target,r.shift);
        if(!dog.valid())return L"Spawn K9 first.";
        if(leaving){
            if(a!=Action::K9Exit && a!=Action::K9Dismiss)return L"Have the K9 exit first.";
            startRelease(leaving);nextCheck=0;
            return L"K9 exiting.";
        }
        if(me!=handler)return L"K9 handler changed.";
        // No order reaches a handle that stopped being our dog: forget it without writing to it.
        if(!sameDog()){clear(L"K9 unavailable | Spawn K9 ready");return L"K9 unavailable. Spawn or adopt again.";}
        if(IS_ENTITY_DEAD(dog))return L"K9 down or lost.";
        switch(a){
            case Action::K9Heal:return heal();
            case Action::K9Auto:autoRide=!autoRide;return autoRide?L"K9 auto ride on.":L"K9 auto ride off.";
            case Action::K9Distance:closeFollow=!closeFollow;nextTask=0;
                return closeFollow?L"K9 follows close.":L"K9 follows at normal distance.";
            case Action::K9Dismiss:
                if(ride.aboard() || GET_VEHICLE_PED_IS_USING(dog,FALSE).valid())return L"Have the K9 exit first.";
                // An adopted dog is released, not deleted: first take it off a seat it was only just attached to.
                if(adopted && ride.attached){
                    ride.command(Action::K9Exit,me,dog,now);
                    if(ride.aboard())return L"Have the K9 exit first.";
                }
                clear(L"K9 dismissed | Spawn K9 ready");
                return L"K9 dismissed.";
            default:break;
        }
        // The ride sees every order first: Enter, Exit and Recall aboard or from a car are its own; any other
        // order refuses while aboard and cancels a pending entry (only once a hunt order is known to be valid).
        if(a==Action::K9Enter || a==Action::K9Exit || a==Action::K9Recall){
            hunt.clear(dog);endPose();mode=Mode::Follow;nextTask=0;
            const std::wstring said=ride.command(a,me,dog,now);
            if(a!=Action::K9Recall || !said.empty() || ride.phase!=K9Ride::Phase::Idle){rideText(said);return said;}
        }
        if(ride.aboard())return L"Have the K9 exit first.";
        const bool hunting=a==Action::K9Track || a==Action::K9Contain || a==Action::K9Tackle || a==Action::K9Attack;
        if(hunting && !k9TargetEligible(me,r.target))return L"K9 target changed or not eligible.";
        if(a!=Action::K9Recall){
            const std::wstring said=ride.command(a,me,dog,now);
            if(!said.empty())return said;
        }
        if(a==Action::K9Recall || a==Action::K9Stay || a==Action::K9Sit || a==Action::K9Lie){
            hunt.clear(dog);endPose();
            if(!GET_VEHICLE_PED_IS_USING(dog,FALSE).valid())CLEAR_PED_TASKS(dog,TRUE,FALSE);
            nextTask=0;poseIndex=0;
            switch(a){
                case Action::K9Stay:mode=Mode::Stay;hold(now);say(L"Stay");return L"K9 stays.";
                case Action::K9Sit:mode=Mode::Sit;say(L"Sit");return L"K9 sits.";
                case Action::K9Lie:mode=Mode::Lie;say(L"Lie down");return L"K9 lies down.";
                default:mode=Mode::Follow;say(L"Following");return L"K9 recalled.";
            }
        }
        // Track, Contain, Tackle, Attack: the pinned person only, still eligible. Lethal only by K9Attack.
        if(!IS_PED_ON_FOOT(dog) || GET_VEHICLE_PED_IS_USING(dog,FALSE).valid())return L"Have the K9 exit first.";
        endPose();mode=Mode::Follow;
        if(!hunt.start(a,dog,r.target,now))return L"The K9 could not take that order.";
        order=a;huntSeen=hunt.status;
        // start() kept a hold whose takedown is still playing.
        if(hunt.mode==K9Hunt::Mode::Hold){say(huntSeen.c_str());return L"K9 already holding the subject.";}
        switch(a){
            case Action::K9Track:say(L"Tracking");return L"K9 tracking.";
            case Action::K9Contain:say(L"Contain");return L"K9 containing the subject.";
            case Action::K9Attack:say(L"Lethal attack | Recall K9");fleetSample("K9 / lethal attack ordered");return L"K9 lethal attack.";
            default:say(L"Tackle");return L"K9 tackle.";
        }
    }
};
K9Unit k9;
bool k9SeatReserved(Vehicle car,int seat){return k9.dog.valid() && car.valid() && k9.ride.reserved(car,seat);}
bool k9Holding(Ped p){
    return p.valid() && k9.hunt.mode==K9Hunt::Mode::Hold && k9.hunt.target==p && exists(p) && !IS_ENTITY_DEAD(p) &&
        exists(k9.dog) && !IS_ENTITY_DEAD(k9.dog);
}

// sendK9 under gate: the shown shift, serial and dog, plus the adoptee or target where the action uses one.
std::optional<Request> k9RequestLocked(Action a,const K9Status& shown){
    const K9Status& live=k9Published;
    auto refuse=[&](const wchar_t* why)->std::optional<Request>{message=why;return std::nullopt;};
    if(shown.generation!=shift || live.generation!=shift || shown.serial!=live.serial || shown.dog!=live.dog)
        return refuse(L"K9 changed. Check the K9 status and try again.");
    Request r{a,live.serial,shift};
    r.fromK9=true;r.k9Dog=live.dog;
    switch(a){
        case Action::K9Spawn:
            if(live.dog.valid())return refuse(L"K9 already on duty.");
            break;
        case Action::K9Adopt:
            if(live.dog.valid())return refuse(L"K9 already on duty.");
            if(!live.adopt.valid() || shown.adopt!=live.adopt)return refuse(L"Aim at a male Belgian Malinois within 15 m.");
            r.target=live.adopt;
            break;
        case Action::K9Track: case Action::K9Contain: case Action::K9Tackle: case Action::K9Attack:{
            if(!live.dog.valid())return refuse(L"Spawn K9 first.");
            // Choosing a wheel slot can turn the camera off the person. With nobody else in focus the shown
            // person stays the target; command() rechecks them. Lethal Attack always needs live focus.
            const Ped person=live.target.valid() || a==Action::K9Attack?live.target:shown.target;
            if(!person.valid() || shown.target!=person)return refuse(L"K9 target changed. Aim at the person again.");
            r.target=person;r.aimed=true;
            break;
        }
        default:
            if(!live.dog.valid())return refuse(L"Spawn K9 first.");
            break;
    }
    return r;
}
