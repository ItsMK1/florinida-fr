// Included in PriorityScene. Only suspects take part in incident accounting.
static constexpr size_t actorLimit=std::tuple_size<decltype(incidentPeds)>::value;
static_assert(actorLimit>=15 && actorLimit<=32);
Ped actorTarget{};
unsigned placementPass=0,nearbyPasses=0,combatIssued=0;
// Shop exteriors only. Counts confirmed landing failures with the officer on
// scene. Model streaming and distant collision gaps never count against the site.
unsigned blockedLandings=0;
static constexpr float exteriorCheckRadius=40.f; // The radio's arrival radius.
// A model that never loads can't hold the call open. Only time on scene counts,
// and each robber placed starts a new wait for the next.
static constexpr ULONGLONG exteriorModelWait=60000;
ULONGLONG modelDeadline=0;
bool modelsMissing=false;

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
    ULONGLONG next=0;
    unsigned retries=0;
    Ped officer{};      // Who the last combat order was against.
    bool released=false; // The officer let this person go. Never order them again.
};
std::array<EncounterCheck,actorLimit> encounterChecks{};

// Shots Fired suspects sometimes fled after one shot. Repeating the combat order never changed why they ran: it is
// the person's own profile. eCombatAttributes of this build (VISE-world-systems.json, not the GTA V numbers):
// DisableFleeFromCombat 43, AlwaysFight 7. Same write and read-back as ArrestRole. Only what was off is turned on,
// and only that is turned off again, before anyone else gives this person an order.
struct FightRole {
    static constexpr int attributes[]{43,7};
    Ped who{};
    unsigned changed=0;
    void take(Ped p,size_t actor){
        if(who==p)return;
        restore();who=p;
        if(!vh::runtime.exists(ArrestRole::read) || !vh::runtime.exists(ArrestRole::write)){
            fleetSample("KL-SHOTS / combat attributes unavailable");return;
        }
        for(unsigned i=0;i<std::size(attributes);++i)if(!vh::invoke<bool>(ArrestRole::read,p,attributes[i])){
            vh::invoke<void>(ArrestRole::write,p,attributes[i],TRUE);changed|=1u<<i;
        }
        char line[112];
        sprintf_s(line,"KL-SHOTS / actor %u stands and fights / no-flee %d / always-fight %d / changed %u",unsigned(actor+1),
            int(vh::invoke<bool>(ArrestRole::read,p,attributes[0])),int(vh::invoke<bool>(ArrestRole::read,p,attributes[1])),changed);
        fleetSample(line);
    }
    void restore(){
        if(changed && exists(who))for(unsigned i=0;i<std::size(attributes);++i)
            if(changed&(1u<<i))vh::invoke<void>(ArrestRole::write,who,attributes[i],FALSE);
        who={};changed=0;
    }
};
std::array<FightRole,actorLimit> fightRoles{};

void resetActors() {
    for(auto& role:fightRoles)role.restore();
    for(auto& person:incidentCivilians) {
        if(exists(person) && person!=pickupPassenger && !keepSceneSubject(person) && !holdForEms(person,false))
            vh::invoke<void>(0xE9D4698BB68E2D07ull,&person);
        person={};
    }
    actorTarget={}; placementPass=nearbyPasses=combatIssued=blockedLandings=0; actorInventory={}; encounterChecks={};
    modelDeadline=0; modelsMissing=false;
}

void actorSetup(Ped me,Vector3 here,Vector3 anchor) {
    const bool stabbing=withBystanders();
    const size_t total=stabbing?1+incidentCivilians.size():actorCount;
    if(std::hypot(anchor.x-arrowForecourt.x,anchor.y-arrowForecourt.y)<25.f)
        anchor=arrowForecourt;
    // A snapped floor can be many metres from the sample. Check the result
    // against every confirmed landing, including survivors of a partial pass.
    std::array<Vector3,actorLimit> placed{};
    size_t filled=0;
    auto actorAt=[&](size_t slot)->Ped& {
        return slot<actorCount?incidentPeds[slot]:incidentCivilians[slot-actorCount];
    };
    // An earlier actor can be lost between passes while later ones survive.
    auto nearSurvivor=[&](size_t from,Vector3 point,float gap) {
        for(size_t j=from;j<total;++j)
            if(exists(actorAt(j)) && distance(position(actorAt(j)),point)<gap) return true;
        return false;
    };
    auto clearSpot=[&](Vector3 point) {
        if(distance(here,point)<3.f) return false;
        for(size_t j=0;j<filled;++j) if(distance(placed[j],point)<2.f) return false;
        return !nearSurvivor(filled,point,2.f) && !vehicleAtPoint(point,2.5f);
    };
    unsigned probes=0;
    const unsigned limit=total==1 && !standoffOutside()?5:64;
    const float heading=GET_ENTITY_HEADING(me);
    ++placementPass;
    // Distant collision can expose only one landing. Passes made before the
    // encounter radius must not count toward shrinking the requested group.
    const bool nearby=stabbing || std::hypot(here.x-anchor.x,here.y-anchor.y)<=shotsContactRadius;
    if(nearby)++nearbyPasses;
    const bool onScene=exteriorEscape && std::hypot(here.x-anchor.x,here.y-anchor.y)<=exteriorCheckRadius;
    if(!onScene)modelDeadline=0;
    // Settle for the actors already standing when slot can't be filled.
    auto startWithPlaced=[&](size_t slot,const char* why) {
        // Never advertise missing actors or start a stabbing without a civilian.
        size_t standing=filled;
        if(!stabbing) for(size_t j=slot+1;j<total;++j) if(exists(incidentPeds[j])) ++standing;
        const bool pair=stabbing || call->incident==Incident::Drugs || call->incident==Incident::Domestic; // both have a part
        if(standing<(pair?2u:1u)) return false;
        char note[100];
        sprintf_s(note,"Incident / %s / placed %u of %u characters",why,unsigned(standing),unsigned(total));
        fleetSample(note);
        if(!stabbing) {
            // Close the gap left by a lost actor. A survivor beyond the
            // final count would stand here unmarked and unaccounted for.
            for(size_t j=slot+1;j<total;++j) {
                const auto survivor=std::exchange(incidentPeds[j],Ped{});
                if(exists(survivor)) incidentPeds[filled++]=survivor;
            }
            actorCount=filled;
        }
        return true;
    };
    for(size_t i=0;i<total;++i) {
        auto& person=actorAt(i);
        if(exists(person)) {placed[filled++]=position(person);continue;}
        Vector3 spot{};
        bool found=false;
        if(!exteriorEscape && !i && anchor.x==arrowForecourt.x && anchor.y==arrowForecourt.y && clearSpot(anchor)) {
            spot=anchor; found=true;
        }
        // One shared probe budget per pass, varying the search on retries.
        while(!found && probes<limit) {
            const unsigned n=probes++;
            // A standoff crew spreads out around the store.
            const float radius=standoffOutside()?5.f+1.25f*std::sqrt(float(n)):total==1?(n?7.f:0.f):2.6f*std::sqrt(float(n));
            const float angle=total==1 && !standoffOutside()?1.57079633f*float(n):2.39996323f*float(n)+.61f*float(placementPass-1);
            const Vector3 sample{anchor.x+radius*std::cos(angle),anchor.y+radius*std::sin(angle),anchor.z,0};
            found=safeFloor(sample,spot,0) && clearSpot(spot);
            if(found && exteriorEscape)
                found=distance(spot,anchor)<=(standoffOutside()?16.f:10.f) && std::abs(spot.z-anchor.z)<1.5f && !GET_INTERIOR_AT_COORDS(spot);
        }
        if(!found && !i && !exteriorEscape) {
            float roadHeading=0;
            found=clearRoad(anchor,here,spot,roadHeading) && !GET_INTERIOR_AT_COORDS(spot) && clearSpot(spot);
        }
        if(!found && !exteriorEscape && distance(here,anchor)<=20.f && IS_PED_ON_FOOT(me) &&
           !GET_INTERIOR_FROM_ENTITY(me) && gps::validDestination({here.x,here.y,here.z})) {
            if(!walked || distance(*walked,here)>16.f || std::abs(walked->z-here.z)>2.f) walked=here;
            spot=*walked; found=clearSpot(spot);
            if(!found && distance(here,spot)>=3.f) walked=here;
        }
        // The map can offer a single landing. Stand the others beside someone already there: spawn() checks the ground.
        // Without this a fight or stabbing waited forever for its second person, and the call looked empty. Shots fired
        // began with one suspect of three. It stops trying after 6 s and starts with the people it has.
        const bool besideOthers=stabbing || (nearby && !exteriorEscape && nearbyPasses<=12);
        for(unsigned n=0;!found && besideOthers && filled && n<8;++n) {
            const auto& beside=placed[n%filled];
            const float angle=.7853982f*float(n)+.39f*float(placementPass-1);
            spot={beside.x+2.3f*std::cos(angle),beside.y+2.3f*std::sin(angle),beside.z,0};
            found=!GET_INTERIOR_AT_COORDS(spot) && clearSpot(spot);
        }
        if(!found) {
            if(onScene)++blockedLandings;
            if(placementPass==5) {
                char note[96];
                sprintf_s(note,"Incident / %s / no room for person %u of %u",call->id,unsigned(i+1),unsigned(total));
                fleetSample(note);
            }
            const bool settled=exteriorEscape?blockedLandings>=5:nearby && nearbyPasses>=5;
            if(settled && startWithPlaced(i,"limited floor space"))break;
            instruction=filled?L"Finding clear pedestrian space near the scene.":L"Walk a few metres near the marker, clear of parked cars.";
            return;
        }
        if(!spawn(i,spot,heading)) {
            if(onScene && !modelPending)++blockedLandings;
            // Spawning can yield. Don't settle a call that was dismissed meanwhile.
            if(onScene && modelPending && current()) {
                const auto now=GetTickCount64();
                if(!modelDeadline)modelDeadline=now+exteriorModelWait;
                else if(now>=modelDeadline) {
                    if(startWithPlaced(i,"suspect model never loaded"))break;
                    modelsMissing=true;
                }
            }
            return;
        }
        modelDeadline=0;
        // Reuse the verified model streaming and landing checks, then move
        // civilian handles out of the suspect list before publishing anything.
        if(i>=actorCount) {person=incidentPeds[i];incidentPeds[i]={};}
        const auto landed=position(person);
        bool crowded=nearSurvivor(i+1,landed,1.5f);
        for(size_t j=0;j<filled;++j) crowded=crowded || distance(placed[j],landed)<1.5f;
        if(crowded) {
            vh::invoke<void>(0x066C9A3A33F10EBFull,&person);person={};
            if(onScene)++blockedLandings;
            instruction=L"Rechecking pedestrian spacing.";return;
        }
        placed[filled++]=landed;
        if(i<actorCount && vh::runtime.exists(blockAmbientEvents)) vh::invoke<void>(blockAmbientEvents,person,TRUE);
    }
    started=true;
    if(call->incident==Incident::Suspicious)reportedPerson=incidentPeds[0];
    if(exteriorEscape)return; // Exterior roles use the robbery reaction and custody path.
    storyStarted(me);
    if(storyCall()){report(instruction);return;}
    instruction=call->incident==Incident::Suspicious?L"Reported person located.":call->incident==Incident::Fight?L"Fight located. Stop the attacker.":stabbing?L"Knife incident located. Protect the civilians.":
        actorCount>1?L"Multiple suspects located. Account for each suspect.":L"Shots fired suspect located.";
    report(instruction);
}

void actorTick(size_t i,Ped me,Ped ped) {
    const bool stabbing=attack(),fists=call->incident==Incident::Fight;
    if(!stabbing && call->incident!=Incident::Shooting && !storyArmed)return;
    const unsigned bit=1u<<i;
    if((surrenderMask&bit) || ped==pickupPassenger || !exists(ped) || IS_PED_DEAD_OR_DYING(ped,FALSE) ||
       hasCustodyRestraint(ped) || underOrder(ped)){fightRoles[i].restore();return;}
    const auto now=GetTickCount64();
    // Holds even when the release came before this person was armed.
    if(encounterChecks[i].released){fightRoles[i].restore();return;}
    if(!stabbing && (combatIssued&bit)) {
        // A submitted task can be displaced by native flight. Only recover a
        // confirmed interruption. Moving or taking cover can be normal AI.
        auto& check=encounterChecks[i];
        if(!check.next || now<check.next || ped==pickupPassenger)return;
        check.next=now+1500;
        constexpr uint64_t inCombat=0x9959D871B7A60E03ull;
        if(!vh::runtime.exists(inCombat) || !IS_PED_ON_FOOT(ped) || !IS_PED_ARMED(ped,4))return;
        if(vh::invoke<bool>(inCombat,ped,me)){check.officer=me;return;}
        // The player's character changed. The old order targets someone else,
        // so reissue it once against the current officer.
        const bool newOfficer=check.officer!=me && !(isFloridaMan(call->id) && exists(check.officer) && !IS_PED_DEAD_OR_DYING(check.officer,FALSE) && !closeTo(me,ped,30.f));
        if(!newOfficer && check.officer!=me)return; // still busy with a bystander
        if(!newOfficer && (!vh::runtime.exists(FootFlight::fleeing) || !vh::invoke<bool>(FootFlight::fleeing,ped)))return;
        // The flight flag can outlast a surrender, a native arrest or a fall.
        if(taskRunning(ped,97) || taskRunning(ped,106) || detained(ped) || Escort::downed(ped))return;
        TASK_COMBAT_PED(ped,me,0,0,0,0);
        check.officer=me;
        if(newOfficer){
            check.next=now+3500;
            fleetSample("KL-SHOTS / officer changed / encounter reissued");
            return;
        }
        ++check.retries;
        // A later interruption is independent of an earlier one. Back off
        // persistent flight but keep observing until the scene releases this actor.
        check.next=now+(check.retries<2?3500:10000);
        char note[112];
        sprintf_s(note,"KL-SHOTS / actor %u fleeing, encounter inactive / task retry %u",unsigned(i+1),check.retries);
        fleetSample(note);
        return;
    }
    auto standDown=[&] {
        if(stabbing)actorTarget={};
        fightRoles[i].restore();
        if(combatIssued&bit)CLEAR_PED_TASKS(ped,TRUE,FALSE);
        sceneCompliance[i].start(ped,me,now);
        surrenderMask|=bit;
        instruction=L"Suspect surrendering. Approach to cuff.";
    };
    Ped target=me;
    // The machine gunner fires at bystanders until the officer is close or nobody is left.
    if(isFloridaMan(call->id) && !closeTo(me,ped,30.f))
        for(auto person:incidentCivilians)if(exists(person) && !IS_PED_DEAD_OR_DYING(person,FALSE) && closeTo(ped,person,40.f)){target=person;break;}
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
    if(fists) {
        TASK_COMBAT_PED(ped,target,0,0,0,0);
        actorTarget=target;
        if(!combatIssued) {instruction=L"Fight in progress. Stop the attacker.";report(instruction);}
        combatIssued|=bit;
        return;
    }
    auto& inventory=actorInventory[i];
    auto owns=[&](unsigned item){return item && HAS_PED_GOT_WEAPON(ped,item,0,FALSE)!=0;};
    if(!inventory.deadline) {
        static std::mt19937 rng(std::random_device{}());
        inventory.item=stabbing?knifePreset:shotPresets[std::uniform_int_distribution<size_t>(0,std::size(shotPresets)-1)(rng)];
        if(isFloridaMan(call->id) || (isOfficerDown(call->id) && !i && rng()%3==0))inventory.item=heavyGun;
        inventory.deadline=now+3000;
        if(!IS_WEAPON_VALID(inventory.item)) inventory.item=0;
        if(!inventory.item || (!owns(inventory.item) &&
           !gps::queueWeapon(ped,inventory.item,stabbing?0u:inventory.item==heavyGun?200u:24u))) inventory.deadline=now;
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
    if(!stabbing)fightRoles[i].take(ped,i);
    TASK_COMBAT_PED(ped,target,0,0,0,0);
    if(stabbing)actorTarget=target;
    else {encounterChecks[i].next=now+1500;encounterChecks[i].officer=target;}
    if(!combatIssued) {
        instruction=stabbing?L"Knife attack in progress. Protect the civilians.":L"Shots fired. Resolve the encounter.";
        report(instruction);
    }
    combatIssued|=bit;
}
