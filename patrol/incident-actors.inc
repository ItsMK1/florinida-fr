// Included in PriorityScene. Only suspects take part in incident accounting.
static constexpr size_t actorLimit=std::tuple_size<decltype(incidentPeds)>::value;
static_assert(actorLimit>=15 && actorLimit<=32);
Ped actorTarget{};
unsigned placementPass=0,combatIssued=0;

// Series X 1.0.2.1, Weapon-definitions.csv + ViceHook-records.csv. Use the
// inventory keys shared with the armory, with a separate roll per actor.
static constexpr unsigned shotPresets[]{0x5875b5dcu,0x298d4e30u,0x3b209582u,0x63900e61u};
static constexpr unsigned knifePreset=0x4969611cu;
struct ActorInventory {
    unsigned item=0;
    ULONGLONG deadline=0;
    bool selected=false,fallback=false;
};
std::array<ActorInventory,actorLimit> actorInventory{};
struct EncounterCheck {
    ULONGLONG next=0; // Zero also retires a subject the officer has released.
    unsigned retries=0;
};
std::array<EncounterCheck,actorLimit> encounterChecks{};

void resetActors() {
    for(auto& person:incidentCivilians) {
        if(exists(person) && person!=pickupPassenger && !keepSceneSubject(person)){
            // Keep a living victim EMS is treating or has queued; releasing
            // them mid-treatment let the game despawn them (0.6.0 KL-STAB).
            const auto slot=std::find(emsHeldVictims.begin(),emsHeldVictims.end(),Ped{});
            if(slot!=emsHeldVictims.end() && !IS_ENTITY_DEAD(person) && underTreatment(person)){
                *slot=person;fleetSample("EMS / scene cleared / victim kept for treatment");
            }else vh::invoke<void>(0xE9D4698BB68E2D07ull,&person);
        }
        person={};
    }
    actorTarget={}; placementPass=combatIssued=0; actorInventory={}; encounterChecks={};
}

void actorSetup(Ped me,Vector3 here,Vector3 anchor) {
    const bool stabbing=call->incident==Incident::Stabbing;
    const size_t total=stabbing?1+incidentCivilians.size():actorCount;
    if(std::hypot(anchor.x-arrowForecourt.x,anchor.y-arrowForecourt.y)<25.f)
        anchor=arrowForecourt;
    // A snapped floor can be many metres from the sample. Check the result
    // against every confirmed landing, including survivors of a partial pass.
    std::array<Vector3,actorLimit> placed{};
    size_t filled=0;
    auto clearSpot=[&](Vector3 point) {
        if(distance(here,point)<3.f) return false;
        for(size_t j=0;j<filled;++j) if(distance(placed[j],point)<2.f) return false;
        return !vehicleAtPoint(point,2.5f);
    };
    unsigned probes=0;
    const unsigned limit=total==1?5:64;
    const float heading=GET_ENTITY_HEADING(me);
    ++placementPass;
    for(size_t i=0;i<total;++i) {
        auto& person=i<actorCount?incidentPeds[i]:incidentCivilians[i-actorCount];
        if(exists(person)) {placed[filled++]=position(person);continue;}
        Vector3 spot{};
        bool found=false;
        if(!i && anchor.x==arrowForecourt.x && anchor.y==arrowForecourt.y && clearSpot(anchor)) {
            spot=anchor; found=true;
        }
        // One shared probe budget per pass, varying the search on retries.
        while(!found && probes<limit) {
            const unsigned n=probes++;
            const float radius=total==1?(n?7.f:0.f):2.6f*std::sqrt(float(n));
            const float angle=total==1?1.57079633f*float(n):2.39996323f*float(n)+.61f*float(placementPass-1);
            const Vector3 sample{anchor.x+radius*std::cos(angle),anchor.y+radius*std::sin(angle),anchor.z,0};
            found=safeFloor(sample,spot,0) && clearSpot(spot);
        }
        if(!found && !i) {
            float roadHeading=0;
            found=clearRoad(anchor,here,spot,roadHeading) && !GET_INTERIOR_AT_COORDS(spot) && clearSpot(spot);
        }
        if(!found && distance(here,anchor)<=20.f && IS_PED_ON_FOOT(me) &&
           !GET_INTERIOR_FROM_ENTITY(me) && gps::validDestination({here.x,here.y,here.z})) {
            if(!walked || distance(*walked,here)>16.f || std::abs(walked->z-here.z)>2.f) walked=here;
            spot=*walked; found=clearSpot(spot);
            if(!found && distance(here,spot)>=3.f) walked=here;
        }
        if(!found) {
            // Never advertise missing actors or start a stabbing without a civilian.
            // Distant collision can expose only one landing. Do not shrink the
            // requested group before reaching the encounter radius.
            const bool nearby=stabbing || std::hypot(here.x-anchor.x,here.y-anchor.y)<=shotsContactRadius;
            if(nearby && placementPass>=5 && filled>=(stabbing?2u:1u)) {
                char note[100];
                sprintf_s(note,"Incident / limited floor space / placed %u of %u characters",unsigned(filled),unsigned(total));
                fleetSample(note);
                if(!stabbing) actorCount=filled;
                break;
            }
            instruction=filled?L"Finding clear pedestrian space near the scene.":L"Walk a few metres near the marker, clear of parked cars.";
            return;
        }
        if(!spawn(i,spot,heading))return;
        // Reuse the verified model streaming and landing checks, then move
        // civilian handles out of the suspect list before publishing anything.
        if(i>=actorCount) {person=incidentPeds[i];incidentPeds[i]={};}
        const auto landed=position(person);
        for(size_t j=0;j<filled;++j) if(distance(placed[j],landed)<1.5f) {
            vh::invoke<void>(0x066C9A3A33F10EBFull,&person);person={};
            instruction=L"Rechecking pedestrian spacing.";return;
        }
        placed[filled++]=landed;
        if(i<actorCount && vh::runtime.exists(blockAmbientEvents)) vh::invoke<void>(blockAmbientEvents,person,TRUE);
    }
    started=true;
    instruction=stabbing?L"Knife incident located. Protect the civilians.":
        actorCount>1?L"Multiple suspects located. Account for each suspect.":L"Shots fired suspect located.";
    report(instruction);
}

void actorTick(size_t i,Ped me,Ped ped) {
    const bool stabbing=call->incident==Incident::Stabbing;
    if(!stabbing && call->incident!=Incident::Shooting)return;
    const unsigned bit=1u<<i;
    if(surrenderMask&bit)return;
    const auto now=GetTickCount64();
    if(!stabbing && (combatIssued&bit)) {
        // A submitted task can be displaced by native flight. Only recover a
        // confirmed interruption. Moving or taking cover can be normal AI.
        auto& check=encounterChecks[i];
        if(!check.next || now<check.next || ped==pickupPassenger)return;
        check.next=now+1500;
        constexpr uint64_t inCombat=0x9959D871B7A60E03ull;
        if(!vh::runtime.exists(FootFlight::fleeing) || !vh::runtime.exists(inCombat) ||
           !vh::invoke<bool>(FootFlight::fleeing,ped) || vh::invoke<bool>(inCombat,ped,me) ||
           !IS_PED_ON_FOOT(ped) || !IS_PED_ARMED(ped,4))return;
        TASK_COMBAT_PED(ped,me,0,0,0,0);
        ++check.retries;
        check.next=check.retries<2?now+3500:0;
        char note[112];
        sprintf_s(note,"KL-SHOTS / actor %u fleeing, encounter inactive / task retry %u",unsigned(i+1),check.retries);
        fleetSample(note);
        return;
    }
    auto standDown=[&] {
        if(stabbing)actorTarget={};
        if(combatIssued&bit)CLEAR_PED_TASKS(ped,TRUE,FALSE);
        sceneCompliance[i].start(ped,me,now);
        surrenderMask|=bit;
        instruction=L"Suspect surrendering. Approach to cuff.";
    };
    Ped target=me;
    if(stabbing) {
        // Never direct a task at an unrelated ambient NPC, the officer or a
        // prisoner. Stop once the scene's own civilians are no longer available.
        target={};
        for(auto person:incidentCivilians) if(exists(person) && person!=me && person!=ped &&
            person!=pickupPassenger && !underOrder(person) && !IS_ENTITY_DEAD(person) &&
            !IS_PED_DEAD_OR_DYING(person,FALSE) && !hasCustodyRestraint(person) && closeTo(ped,person,40.f)) {
            target=person;break;
        }
        if(!target.valid()){standDown();return;}
        if(target==actorTarget)return;
    }
    auto& inventory=actorInventory[i];
    auto owns=[&](unsigned item){return item && HAS_PED_GOT_WEAPON(ped,item,0,FALSE)!=0;};
    if(!inventory.deadline) {
        static std::mt19937 rng(std::random_device{}());
        inventory.item=stabbing?knifePreset:shotPresets[std::uniform_int_distribution<size_t>(0,std::size(shotPresets)-1)(rng)];
        inventory.deadline=now+3000;
        if(!IS_WEAPON_VALID(inventory.item)) inventory.item=0;
        if(!inventory.item || (!owns(inventory.item) &&
           !gps::queueWeapon(ped,inventory.item,stabbing?0u:24u))) inventory.deadline=now;
    }
    if(!owns(inventory.item) && !stabbing && !inventory.fallback && now>=inventory.deadline) {
        // Preserve the working collection path for installations where the
        // guarded armory transaction isn't supported.
        _GIVE_WEAPON_COLLECTION_TO_PED(ped,style("LOADOUT_CHEAT_BASIC_WEAPONS"),style("loadout"));
        inventory.fallback=true;inventory.deadline=now+4000;
    }
    if(!inventory.selected) {
        if(inventory.fallback && !owns(inventory.item))
            for(auto item:shotPresets)if(IS_WEAPON_VALID(item) && owns(item)){inventory.item=item;break;}
        if(owns(inventory.item) && vh::runtime.exists(0xAB6883F352096D4Dull)) {
            vh::invoke<void>(0xAB6883F352096D4Dull,ped,inventory.item,TRUE,0,FALSE,FALSE,0);
            inventory.selected=true;
        }
    }
    if(!inventory.selected || (stabbing?IS_PED_ARMED(ped,4)!=0:IS_PED_ARMED(ped,4)==0)) {
        if(now>=inventory.deadline)standDown();
        return;
    }
    TASK_COMBAT_PED(ped,target,0,0,0,0);
    if(stabbing)actorTarget=target;
    else encounterChecks[i].next=now+1500;
    if(!combatIssued) {
        instruction=stabbing?L"Knife attack in progress. Protect the civilians.":L"Shots fired. Resolve the encounter.";
        report(instruction);
    }
    combatIssued|=bit;
}
