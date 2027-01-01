// Included in PriorityScene. 1.1.0 calls that are settled by talking, looking and helping, not only by an arrest.
// The next step shows as a prompt near the person or the car (Action::SceneStep). What really happened is rolled once.
enum class Step { None, TalkFirst, TalkSecond, NoArrest, TalkWelfare, TalkCrisis, CheckDriver, FreeDoor, TalkOfficer, OrderOut };
static constexpr uint64_t openDoor=0x5B98DBEDAAF31C6Dull,wearDown=0x74B9AB107423A466ull,windowOut=0xEA0D220E8BA0EA5Dull,invincible=MedicalScene::invincible,
    noEngineFire=0xD4F946A12EB911A0ull,noTankFire=0xE64FB50048F67954ull,
    sitScenario=0xEDD6EAB0ADB4ABC9ull,writeVital=0xC3357AF4A6E5DEC9ull;
static constexpr unsigned curbScenario=0x88755249u; // sits on the ground, crying
static constexpr unsigned heavyGun=0xF2FB85F4u;     // Goodwin LMG 6, Weapon-definitions.csv

unsigned truth=0,calm=0,told=0;       // told: bit per person who gave their account
ULONGLONG storyAt=0,storyNote=0;
bool storyArmed=false,storyRunning=false,patientPhase=false,leavingCar=false;
const wchar_t* storyEnd=nullptr;
// The game's own "trapped in fire" scene, Story-motion-clips.csv dictionary 7434bfd5: straining at the driver's door, 6.5 s.
struct DoorPull {
    static constexpr ULONGLONG loadMs=2500;
    Ped owner{};
    unsigned dict=0,clip=0;
    ULONGLONG from=0;
    bool playing=false;
    void clear(){
        if(playing && exists(owner) && !IS_ENTITY_DEAD(owner))vh::invoke<void>(CustodyClips::stop,owner,dict,clip,.25f);
        if(dict)vh::invoke<void>(CustodyClips::drop,dict);
        *this={};
    }
    void start(Ped me,ULONGLONG at){
        clear();
        const unsigned wanted=style("scripted@interactive_events@ie_trapf@ie_trapf_ig1_trapped_in_fire");
        for(auto id:{CustodyClips::valid,CustodyClips::load,CustodyClips::ready,CustodyClips::play,CustodyClips::stop,CustodyClips::drop})
            if(!vh::runtime.exists(id))return;
        if(!vh::invoke<bool>(CustodyClips::valid,wanted)){fleetSample("Trapped driver / door animation unavailable");return;}
        vh::invoke<void>(CustodyClips::load,wanted);
        owner=me;dict=wanted;from=at;
        clip=style(vh::invoke<bool>(0x8B7745B99260A055ull,me)?"struggle_high_player":"struggle_high_lucia");
    }
    void tick(Ped me,ULONGLONG now){
        if(!dict || playing || now<from)return;
        if(me!=owner || now>from+loadMs){fleetSample("Trapped driver / door animation not loaded in time");clear();return;}
        if(!vh::invoke<bool>(CustodyClips::ready,dict))return;
        CustodyClips::Params params;
        params.dict=dict;params.clip=clip;params.flags=1u; // loops until the door gives
        params.fadeIn=params.fadeOut=.25f;
        vh::invoke<void>(CustodyClips::play,owner,&params);
        playing=true;fleetSample("Trapped driver / pulling the door");
    }
} doorPull;
std::array<Vehicle,2> sceneCars{};
std::array<FootFlight,2> storyFlights{};

bool storyCall()const{return call->incident>=Incident::Drugs;}
// Two bystanders share these scenes: victims of the attacker, or people in the gunman's way.
bool withBystanders()const{return attack() || call->incident==Incident::Mugging || isFloridaMan(call->id);}
// Letting this person go settles their part of the call.
bool freeToLetGo()const{return call->incident==Incident::Suspicious || (storyCall() && call->incident!=Incident::Mugging);}
// People who stay where they are for the officer, unless this story made them run or one broke free.
bool waitsForOfficer()const{
    return !storyRunning && std::find(brokeFree.begin(),brokeFree.end(),true)==brokeFree.end() && (call->incident==Incident::Domestic || call->incident==Incident::Welfare || call->incident==Incident::Crisis ||
        call->incident==Incident::Crash || call->incident==Incident::Assist);
}
const char* storyMarker(size_t i)const{
    switch(call->incident){
        case Incident::Drugs: return i?"Possible drug deal 2":"Possible drug deal 1";
        case Incident::Domestic: return i?"Domestic call / person 2":"Domestic call / person 1";
        case Incident::Welfare: return "Welfare check";
        case Incident::Crisis: return "Person in crisis";
        case Incident::Crash: return "Trapped driver";
        case Incident::Mugging: return "Robbery suspect";
        default: return "Stopped driver";
    }
}
void storyReset(){
    scenePrompt=nullptr;doorPull.clear();
    if(call && storyCall() && exists(vehicle) && vh::runtime.exists(handbrake))vh::invoke<void>(handbrake,vehicle,FALSE);
    if(call && call->incident==Incident::Crash)unbreakable(incidentPeds[0],false);
    for(auto& c:sceneCars){if(exists(c))SET_VEHICLE_AS_NO_LONGER_NEEDED(reinterpret_cast<Any>(&c));c={};}
    truth=calm=told=0;storyAt=storyNote=0;
    storyArmed=storyRunning=patientPhase=leavingCar=false;storyEnd=nullptr;storyFlights={};
}
// One person or car beside the four-model spawner above. False while a model still loads; setup tries again.
Ped scenePerson(uint64_t model,Vector3 spot,float heading)const{
    Ped made{};
    if(!vh::runtime.spawnPed || !vh::runtime.spawnPed(model,spot,heading,&made) || !exists(made))return {};
    vh::invoke<void>(0x37B27ED0E86B4B03ull,made,TRUE);
    if(vh::runtime.exists(blockAmbientEvents))vh::invoke<void>(blockAmbientEvents,made,TRUE);
    return made;
}
Vehicle sceneCar(uint64_t model,Vector3 spot,float heading)const{
    Vehicle made{};
    if(!vh::runtime.spawn || !vh::runtime.spawn(model,spot,heading,&made) || !exists(made))return {};
    vh::invoke<void>(0x37B27ED0E86B4B03ull,made,TRUE);
    return made;
}
static Vector3 beside(Vector3 p,float heading,float right,float ahead){
    return {p.x+right*std::cos(heading)-ahead*std::sin(heading),p.y+right*std::sin(heading)+ahead*std::cos(heading),p.z,0};
}
static void unbreakable(Ped p,bool on){
    if(exists(p) && vh::runtime.exists(invincible))vh::invoke<void>(invincible,p,BOOL(on));
}
// Test 7: both crash drivers were dead 3 s after they appeared, in a burning car. The game's own switches keep a worn engine from catching fire.
static void wearEngine(Vehicle c,float health){
    for(const auto off:{noEngineFire,noTankFire})if(vh::runtime.exists(off))vh::invoke<void>(off,c,TRUE);
    if(vh::runtime.exists(wearDown) && vh::runtime.exists(noEngineFire))vh::invoke<void>(wearDown,c,health);
}
void wreck(Vehicle c,float health)const{
    wearEngine(c,health);
    if(vh::runtime.exists(windowOut))vh::invoke<void>(windowOut,c,1);
}
// Crash and assist: a car with its driver, and for an assist the patrol car and officer behind it.
void roadsideSetup(Ped me,Vector3 here,Vector3 anchor){
    const bool crash=call->incident==Incident::Crash;
    auto& stopped=vehicle;
    if(!exists(stopped)){
        alignas(16) Vector3 road{};alignas(16) float heading=0;
        const bool lane=clearRoad(anchor,here,road,heading,true);
        if(!lane){
            // On a farm track the game gave no usable lane in 181 searches (30 Dec). The call's own point was driven on: use that.
            if(site){road={site->point.x,site->point.y,site->z,0};heading=site->heading;}
            if(!site || distance(here,road)<(crash?8.f:14.f) || !clearForBuffalo(road,3.5f)){instruction=L"No clear lane yet. Searching nearby roads.";return;}
        }
        // At the right edge of the lane, a wreck across it.
        auto spot=beside(road,heading,crash?.8f:2.2f,0.f);
        if(!lane){
            // No road data vouches for this ground: it has to be there, level with the recording. Else the point itself, without the offset.
            float ground=-999.f;
            const auto level=[&](Vector3 p){return standFloor({p.x,p.y,p.z+2.f},ground) && std::abs(ground-p.z)<=2.f;};
            const bool found=level(spot) || level(spot=road);
            if(found || buffaloAttempts%10==1){
                char line[144];
                sprintf_s(line,"Story call / no usable lane / recorded point %s / height %.2f / ground %.2f",found?"used":"has no ground yet",road.z,ground);
                fleetSample(line);
            }
            if(!found){instruction=L"No clear lane yet. Searching nearby roads.";return;}
            spot.z=ground;
        }
        stopped=sceneCar(stolen::cars[carIndex].model,spot,crash?heading+.7f:heading);
        if(!exists(stopped)){instruction=L"Vehicle still loading. Dispatch will retry.";return;}
        incidentVehicle=stopped;
        if(vh::runtime.exists(handbrake))vh::invoke<void>(handbrake,stopped,TRUE);
        if(crash)wreck(stopped,.5f);
    }
    if(!current())return;
    if(!exists(incidentPeds[0])){
        if(!spawn(0,GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(stopped,{-2.f,0,0,0}),GET_ENTITY_HEADING(stopped)))return;
        if(!exists(stopped) || !exists(incidentPeds[0]))return;
        if(vh::runtime.exists(blockAmbientEvents))vh::invoke<void>(blockAmbientEvents,incidentPeds[0],TRUE);
    }
    if(GET_PED_IN_VEHICLE_SEAT(stopped,-1)!=incidentPeds[0]){
        SET_PED_INTO_VEHICLE(incidentPeds[0],stopped,-1);
        if(GET_PED_IN_VEHICLE_SEAT(stopped,-1)!=incidentPeds[0]){instruction=L"Waiting for the driver to take the seat.";return;}
    }
    if(crash)unbreakable(incidentPeds[0],true); // until a medic takes over
    if(!crash){
        const auto& unit=sceneUnit();
        const float heading=GET_ENTITY_HEADING(stopped);
        if(!exists(sceneCars[0])){
            sceneCars[0]=sceneCar(unit.model,GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(stopped,{.3f,-9.f,0,0}),heading);
            if(!exists(sceneCars[0])){instruction=L"Patrol car still loading. Dispatch will retry.";return;}
            fitSceneCar(sceneCars[0],unit,generation);
            if(!current() || !exists(sceneCars[0]))return;
            if(vh::runtime.exists(PatrolSiren::setLights))vh::invoke<void>(PatrolSiren::setLights,sceneCars[0],TRUE);
        }
        if(!exists(incidentCivilians[0])){
            // Beside the driver's window, or behind his own door when the stop is a dangerous one.
            const bool felony=isFelonyStop(call->id);
            incidentCivilians[0]=scenePerson(agency::current().male,felony?GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(sceneCars[0],{-1.9f,.6f,0,0}):
                GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(stopped,{-1.9f,-.6f,0,0}),heading);
            if(!exists(incidentCivilians[0])){instruction=L"Officer still loading. Dispatch will retry.";return;}
        }
        TASK_TURN_PED_TO_FACE_ENTITY(incidentCivilians[0],incidentPeds[0],-1,0.f,0.f,0.f);
        const unsigned roll=evidenceDraw(100);
        truth=isFelonyStop(call->id)?(roll<60?2u:roll<82?1u:3u):roll<45?0u:roll<70?1u:roll<88?2u:3u; // calm, runs, gives up, armed
    }
    started=true;
    instruction=crash?L"Crash located. Check the driver.":L"Officer located. Park behind the patrol car and talk to them.";
    report(instruction);
    (void)me;
}
// After the people stand there: who they are and what the scene looks like.
void storyStarted(Ped me){
    const auto one=incidentPeds[0],two=incidentPeds[1];
    switch(call->incident){
        case Incident::Domestic:
            truth=evidenceDraw(100)<30?2u:evidenceDraw(2);
            TASK_TURN_PED_TO_FACE_ENTITY(one,two,-1,0.f,0.f,0.f);TASK_TURN_PED_TO_FACE_ENTITY(two,one,-1,0.f,0.f,0.f);
            if(truth<2)sceneClue(L"broken phone",position(incidentPeds[1-truth]),incidentPeds[truth]);
            instruction=L"Two people are arguing. Talk to both of them.";break;
        case Incident::Drugs:
            TASK_TURN_PED_TO_FACE_ENTITY(one,two,-1,0.f,0.f,0.f);TASK_TURN_PED_TO_FACE_ENTITY(two,one,-1,0.f,0.f,0.f);
            instruction=L"Two people are trading something. Get closer.";break;
        case Incident::Welfare: truth=evidenceDraw(3);instruction=L"Person located. Walk up and talk to them.";break; // fine, ill, hiding something
        case Incident::Crisis:
            if(vh::runtime.exists(sitScenario))vh::invoke<void>(sitScenario,one,curbScenario,0,FALSE,0u,-1.f,FALSE);
            instruction=L"They are sitting alone. Keep your weapon away and walk up slowly.";break;
        case Incident::Mugging:
            for(auto victim:incidentCivilians)if(exists(victim))TASK_HANDS_UP(victim,-1,one,-1,0);
            if(exists(incidentCivilians[0]))TASK_TURN_PED_TO_FACE_ENTITY(one,incidentCivilians[0],-1,0.f,0.f,0.f);
            if(!IS_PED_ARMED(one,4))gps::queueWeapon(one,shotPresets[0],24);
            truth=evidenceDraw(100);instruction=L"A hold-up. The robber has a gun.";break;
        default: break;
    }
    // The hurt officer and the crashed cars dress the scene. The call goes on without them.
    float heading=0;Vector3 spot{};
    if(isOfficerDown(call->id)){
        if(safeFloor(GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(one,{0,9.f,0,0}),spot,0))
            incidentCivilians[0]=scenePerson(agency::current().male,spot,GET_ENTITY_HEADING(one));
        if(exists(incidentCivilians[0]))vh::invoke<void>(MedicalScene::setHealth,incidentCivilians[0],0,Entity{},FALSE,FALSE);
    }else if(isRoadRage(call->id) && clearRoad(position(one),position(me),spot,heading)){
        for(size_t i=0;i<sceneCars.size();++i){
            sceneCars[i]=sceneCar(stolen::cars[(carIndex+i*3+1)%stolen::cars.size()].model,beside(spot,heading,0.f,i?5.6f:0.f),heading+(i?.35f:0.f));
            if(exists(sceneCars[i])){wreck(sceneCars[i],.5f);if(vh::runtime.exists(handbrake))vh::invoke<void>(handbrake,sceneCars[i],TRUE);}
        }
    }else if(isFloridaMan(call->id) && vh::runtime.exists(writeVital))vh::invoke<void>(writeVital,one,100.f,1);
}
static bool loose(Ped p){return exists(p) && !IS_PED_DEAD_OR_DYING(p,FALSE) && !underOrder(p) && !hasCustodyRestraint(p);}
void settle(size_t i,const wchar_t* end=nullptr){
    if(results[i]==Result::Pending)results[i]=Result::Cleared;
    if(end)storyEnd=end;
}
void say(const wchar_t* text){instruction=text;report(text);}
// They need a medic: from here the medical call's own rules decide when it is over.
void handToMedics(const wchar_t* text){
    unbreakable(incidentPeds[0],false);
    medicalScene.patient=std::exchange(incidentPeds[0],Ped{});
    results[0]=Result::Cleared;
    // 1 Jan: the crash driver bled out 27 s after the door was open, before any medic could come.
    if(medicalScene.prepare(assignment,generation)){unbreakable(medicalScene.patient,true);patientPhase=true;say(text);}
    else storyEnd=L"The person is safe. No medic is needed.";
}
bool atDriverDoor(Ped me)const{
    const auto at=GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(vehicle,position(me)),seat=GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(vehicle,position(incidentPeds[0]));
    return at.x<seat.x && std::abs(at.y-seat.y)<1.3f;
}
// The step the officer can take from where they stand.
Step stepHere(Ped me)const{
    if(!IS_PED_ON_FOOT(me) || patientPhase || storyEnd)return Step::None;
    const auto one=incidentPeds[0],two=incidentPeds[1];
    const auto beside_=[&](Ped p,float reach){return loose(p) && closeTo(me,p,reach);};
    const auto now=GetTickCount64();
    switch(call->incident){
        case Incident::Domestic:
            if(!(told&1) && beside_(one,2.6f) && (!beside_(two,2.6f) || (told&2) || distance(position(me),position(one))<=distance(position(me),position(two))))return Step::TalkFirst;
            if(!(told&2) && beside_(two,2.6f))return Step::TalkSecond;
            return told==3 && (beside_(one,3.f) || beside_(two,3.f))?Step::NoArrest:Step::None;
        case Incident::Welfare: return !beside_(one,2.8f)?Step::None:!told?Step::TalkWelfare:truth==2 && !storyRunning?Step::NoArrest:Step::None;
        case Incident::Crisis: return beside_(one,5.f) && now>=storyAt?Step::TalkCrisis:Step::None;
        case Incident::Crash:
            if(!exists(vehicle) || !exists(one) || IS_PED_DEAD_OR_DYING(one,FALSE) || !closeTo(me,one,3.2f) || storyAt || leavingCar)return Step::None;
            return !told?Step::CheckDriver:atDriverDoor(me)?Step::FreeDoor:Step::None;
        case Incident::Assist:
            if(!told)return exists(incidentCivilians[0]) && closeTo(me,incidentCivilians[0],3.f)?Step::TalkOfficer:Step::None;
            return told==1 && isFelonyStop(call->id) && beside_(one,16.f)?Step::OrderOut:Step::None;
        default: return Step::None;
    }
}
static const wchar_t* promptOf(Step s){
    switch(s){
        case Step::TalkFirst: case Step::TalkSecond: return L"Ask what happened";
        case Step::NoArrest: return L"Leave with no arrest";
        case Step::TalkWelfare: return L"Ask if they are okay";
        case Step::TalkCrisis: return L"Talk calmly";
        case Step::CheckDriver: return L"Check the driver";
        case Step::FreeDoor: return L"Pull the door open";
        case Step::TalkOfficer: return L"Talk to the officer";
        case Step::OrderOut: return L"Order the driver out";
        default: return nullptr;
    }
}
void driverOut(){
    leavingCar=true;
    // The officer on the stop draws before the driver steps out. SceneOfficer (partner.inc) shoots back with it.
    if(const auto cop=incidentCivilians[0];call->incident==Incident::Assist && exists(cop) && !IS_PED_ARMED(cop,4))gps::queueWeapon(cop,0x5875b5dcu,24);
    if(vh::runtime.exists(handbrake))vh::invoke<void>(handbrake,vehicle,TRUE);
    TASK_LEAVE_VEHICLE(incidentPeds[0],vehicle,0,{},0,0);
    storyAt=GetTickCount64()+4000;
}
std::wstring takeStep(Ped me){
    if(!call || !started || !current())return L"No scene to work on.";
    const auto step=stepHere(me);
    const auto now=GetTickCount64();
    const auto one=incidentPeds[0];
    const auto turn=[&](Ped p){TASK_TURN_PED_TO_FACE_ENTITY(me,p,1200,0.f,0.f,0.f);};
    // The person who did it plays it down. The other one says what happened.
    const auto account=[&](unsigned who)->const wchar_t*{
        if(truth==2)return who?L"It got loud, but nobody touched me. I'm fine.":L"We argued about money. That's all it was.";
        return truth==who?L"Nothing happened. We just talked. Can you leave now?":L"They hit me and smashed my phone. It's still on the ground.";
    };
    const wchar_t* text=nullptr;
    switch(step){
        case Step::TalkFirst: case Step::TalkSecond:{
            const unsigned who=step==Step::TalkSecond;
            turn(incidentPeds[who]);told|=1u<<who;
            text=account(who);
            instruction=told==3?L"Both people talked. Look at the evidence, then arrest someone or leave with no arrest.":L"Now talk to the other person.";
            break;}
        case Step::NoArrest:
            if(call->incident==Incident::Domestic){
                settle(1);settle(0,truth==2?L"Domestic call closed. It was only an argument.":L"Domestic call closed with no arrest. One person was hurt and got no help.");
            }else settle(0,L"Welfare check closed. You let them go.");
            text=L"No arrest made.";break;
        case Step::TalkWelfare:
            turn(one);told=1;
            if(!truth){text=L"I'm fine. My phone died, that's all. Thank you for checking.";settle(0,L"Welfare check closed. They are okay.");}
            else if(truth==1){text=L"I feel dizzy. I don't know how long I've been here.";handToMedics(L"They need a medic. Request EMS and stay with them.");}
            else{
                reportedPerson=one;
                text=L"Who called you? I have to go.";
                storyRunning=evidenceDraw(2)==0;
                if(storyRunning)storyFlights[0].begin(one,me,now);
                instruction=storyRunning?L"They are running. Follow on foot.":L"They are hiding something. Freeze and search them, or let them go.";
            }
            break;
        case Step::TalkCrisis:{
            turn(one);
            static constexpr const wchar_t* lines[]{L"I don't want to talk. Please just leave me alone.",
                L"Everything went wrong this year. I'm so tired.",L"Okay. Maybe talking to someone would help."};
            text=lines[(std::min)(calm,2u)];storyAt=now+7000;
            if(++calm>=std::size(lines)){
                CLEAR_PED_TASKS(one,TRUE,FALSE);TASK_TURN_PED_TO_FACE_ENTITY(one,me,-1,0.f,0.f,0.f);
                settle(0,L"They agreed to get help. A counselor is on the way to meet them.");
            }else instruction=L"They are listening. Give them a moment, then keep talking.";
            break;}
        case Step::CheckDriver: turn(one);told=1;text=L"The driver is awake and breathing. The door is jammed.";instruction=L"Stand at the driver's door and pull it open.";break;
        case Step::FreeDoor:{
            turn(one);
            doorPull.start(me,now+1200);
            storyAt=now+7700; // the turn, then one full pull
            text=L"Pulling the door open. Stay beside the car.";instruction=text;break;}
        case Step::TalkOfficer:
            turn(incidentCivilians[0]);
            if(isFelonyStop(call->id)){told=1;text=L"Officer: The driver has a warrant for armed robbery. Order them out, I'll cover you.";instruction=L"Stay behind cover and order the driver out.";}
            else{
                told=2;
                if(!truth){text=L"Officer: Just a ticket. Watch the car while I finish.";storyAt=now+15000;instruction=L"Stand by until the officer is done.";}
                else{text=truth==1?L"Officer: They gave me a fake name. Watch them.":L"Officer: There's an arrest warrant. I'm getting them out now.";instruction=text;driverOut();}
            }
            break;
        case Step::OrderOut: told=2;text=L"You: Driver, step out of the car with your hands up!";instruction=L"The driver is getting out. Watch their hands.";driverOut();break;
        default: return L"Walk up to the marked person first.";
    }
    char line[96];sprintf_s(line,"%s / step %u / story %u",call->id,unsigned(step),truth);fleetSample(line);
    scenePrompt=nullptr;
    return text;
}
// Once a tick while the scene runs. True when it published the state itself.
bool storyTick(Ped me){
    const auto now=GetTickCount64();
    const auto one=incidentPeds[0];
    if(patientPhase){
        scenePrompt=nullptr;
        instruction=medicalScene.assess();
        const bool done=medicalScene.outcome!=MedicalScene::Outcome::Waiting;
        nearestMetres=-1;
        if(done)markers[0].update("",{},"blip_style_objective");
        else{
            const auto p=position(medicalScene.patient);
            nearestMetres=static_cast<int>(std::lround((std::min)(distance(position(me),p),99999.f)));
            markers[0].update("Medical patient",p,"blip_style_objective",false,"blip_plus",true);
        }
        publish(instruction,done);
        return true;
    }
    scenePrompt=promptOf(stepHere(me));
    switch(call->incident){
        case Incident::Domestic:
            for(unsigned i=0;i<2;++i)if(results[i]==Result::Pending && underOrder(incidentPeds[i]) && hasCustodyRestraint(incidentPeds[i])){
                results[i]=Result::Cuffed;settle(1-i);
                if(truth==i)witnessed(incidentPeds[i],1ull<<37);
                storyEnd=truth==i?L"Domestic call closed. The right person is in custody.":truth==2?L"Domestic call closed. Nobody was hurt, so this arrest is weak in court.":
                    L"Domestic call closed. The evidence points to the other person.";
            }
            break;
        case Incident::Drugs:
            if(!approached && (closeTo(me,one,14.f) || closeTo(me,incidentPeds[1],14.f))){
                approached=true;unsigned running=0;
                for(size_t i=0;i<2;++i)if(loose(incidentPeds[i])){
                    if(evidenceDraw(100)<45){storyFlights[i].begin(incidentPeds[i],me,now);witnessed(incidentPeds[i],1u<<4);++running;}
                    else TASK_TURN_PED_TO_FACE_ENTITY(incidentPeds[i],me,4000,0.f,0.f,0.f);
                }
                say(running==2?L"Both are running. Follow on foot.":running?L"One is running. The other one stopped.":L"They stopped for you. Freeze and search them both.");
            }
            for(size_t i=0;i<2;++i)if(results[i]==Result::Pending)storyFlights[i].update(incidentPeds[i],me,now);
            break;
        case Incident::Welfare: if(results[0]==Result::Pending)storyFlights[0].update(one,me,now);break;
        case Incident::Crisis:
            if(loose(one) && results[0]==Result::Pending && closeTo(me,one,12.f) && now>=storyNote &&
               (IS_PED_ARMED(me,4) || (IS_PED_ON_FOOT(me) && GET_ENTITY_SPEED(me)>3.5f))){
                storyNote=now+6000;storyAt=now+5000;if(calm)--calm;
                say(IS_PED_ARMED(me,4)?L"Your weapon scares them. Put it away.":L"Slow down. Give them space.");
            }
            break;
        case Incident::Crash:
            if(storyAt && !leavingCar)doorPull.tick(me,now);
            if(storyAt && !leavingCar && (!closeTo(me,one,4.f) || (doorPull.dict && doorPull.owner!=me) || (doorPull.playing && playerMoveIntent()))){storyAt=0;doorPull.clear();say(L"You let go of the door. Go back and pull it open.");}
            else if(storyAt && !leavingCar && now>=storyAt){
                doorPull.clear();
                if(vh::runtime.exists(openDoor))vh::invoke<void>(openDoor,vehicle,0,FALSE,TRUE);
                driverOut();say(L"The door is open. Help the driver out.");
            }else if(leavingCar && exists(one)){
                if(IS_PED_ON_FOOT(one))handToMedics(L"The driver is out of the car. Request EMS and stay with them.");
                else if(now>=storyAt)driverOut();
            }
            break;
        case Incident::Assist:
            if(told==2 && !truth && now>=storyAt)settle(0,L"The officer finished the stop. Thanks for the help.");
            else if(leavingCar && !storyRunning && loose(one)){
                if(!IS_PED_ON_FOOT(one)){if(now>=storyAt)driverOut();break;}
                storyRunning=true;
                if(truth==1){storyFlights[0].begin(one,me,now);witnessed(one,1u<<4);say(L"The driver is running. Follow on foot.");}
                else if(truth==2){sceneCompliance[0].start(one,me,now);surrenderMask|=1u;say(L"The driver gave up. Approach to cuff.");}
                else{storyArmed=true;say(L"The driver has a gun! Take cover.");}
            }
            if(storyRunning && truth==1 && results[0]==Result::Pending)storyFlights[0].update(one,me,now);
            break;
        case Incident::Mugging:
            if(!approached && closeTo(me,one,25.f) && loose(one)){
                approached=true;witnessed(one,1ull<<36);
                for(auto victim:incidentCivilians)if(exists(victim))CLEAR_PED_TASKS(victim,TRUE,FALSE);
                if(truth<45){storyFlights[0].begin(one,me,now);say(L"The robber is running. Follow on foot.");}
                else if(truth<75){sceneCompliance[0].start(one,me,now);surrenderMask|=1u;say(L"The robber gave up. Approach to cuff.");}
                else{storyArmed=true;say(L"The robber is shooting! Take cover.");}
            }
            if(approached && truth<45 && results[0]==Result::Pending)storyFlights[0].update(one,me,now);
            break;
        default: break;
    }
    return false;
}
