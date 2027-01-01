#include "patrol.hpp"
#include "patrol/wardrobe.hpp"
#include "patrol/menu-input.hpp"
#include "callouts.hpp"
#include "patrol/natives.hpp"
#include "patrol/casualty-query.hpp"
#include "patrol/fleet.hpp"
#include "mdt.hpp"
#include <algorithm>
#include <atomic>
#include <cfloat>
#include <cmath>
#include <cstring>
#include <cwchar>
#include <deque>
#include <mutex>
#include <optional>
#include <random>
#include <utility>
#include "patrol/store-alarm.hpp"
#include "violations.hpp"
#include "patrol/prompt-label.hpp"
#include "patrol/text-guard.hpp"
#include "patrol/task-confirmation.hpp"
#include "siren-box.hpp"
#ifndef FFR_SIREN_SOUND
#include "siren-audio.hpp"
#endif

namespace patrol {
using namespace api;
std::atomic<unsigned> badDriverLevel{2};
// road-survey.inc. The radio asks, the script fiber answers.
struct RoadAsk {gps::Position from{};std::vector<gps::Position> to;};
std::optional<RoadAsk> roadAsk;
std::optional<std::vector<float>> roadAnswer;
std::atomic<bool> roadsWork{false};
std::atomic<int> shownRouteMetres{-1};
std::atomic<const wchar_t*> scenePrompt{nullptr};
namespace {
struct Dispatch { bool duty=false; std::string incident; gps::Point point{}; bool accepted=false; unsigned assignment=0; bool onScene=false; unsigned carIndex=0,actorCount=1; };
struct Request { Action action; uint64_t key; unsigned shift; Ped target{}; bool aimed=false; Vehicle doorCar{}; BookingForm form{}; bool fromField=false; bool fromWorld=false; bool fromFocus=false; bool fromWheel=false;
    bool fromK9=false; Ped k9Dog{}; // sendK9 only: the pinned dog; key carries its serial
    std::optional<gps::Point> stopPin{}; };
HMODULE owner;
std::wstring path;
std::wstring recordsPath;
mdt::Database bookingDb;
struct Intake {
    BookingForm form{};
    bool filed=false;
    unsigned assignment=0;
};
Intake currentIntake;
Ped intakeSubject{};
// UI-side snapshot under gate. Never walk the fiber's prisoner list from the MDT.
std::vector<Ped> intakeCandidates;
struct IntakeNotice { unsigned shift,assignment; };
std::deque<IntakeNotice> intakes;
std::mutex gate;
std::optional<std::string> pursuitSample;
std::deque<std::string> fleetSamples;
Dispatch desired;
unsigned shift=0;
// One-shot transitions from the patrol fiber. UI notices can be overwritten
// by other services before the next radio tick, so keep these independent.
std::deque<UnitEvent> unitEvents;
void queueUnitEvent(UnitEvent event) {
    std::lock_guard<std::mutex> lock(gate);
    if(desired.duty)unitEvents.push_back(event);
}
// Test 13. Each successfully dispatched service unit, radio or shortcut,
// gets exactly one dispatcher reply. Refusals and later updates never queue.
std::deque<Action> serviceDispatches;
std::vector<std::pair<Ped,uint64_t>> observations;
// The printed ticket on its way to the script fiber, and what became of it. Under gate.
bool ticketOut=false;
unsigned ticketShift=0;
std::optional<TicketOrder> ticketOrder;
std::deque<TicketEvent> ticketEvents;
std::deque<EvidenceEvent> evidenceEvents; // under gate
std::optional<RideLine> rideLine; // under gate
std::atomic<bool> witnessGiven{false};    // the reporting party's statement was just taken
std::atomic<ULONGLONG> photoStamp{0},printerStamp{0};
BreathView breathView;                    // under gate
Entity offenderMark{};ULONGLONG offenderMarkUntil=0; // script fiber: the car just seen breaking a traffic rule
std::vector<Vector3> evidencePoints;      // script fiber: open evidence close enough for an icon
std::wstring searchPerson(Ped who);       // patrol/evidence.inc
std::wstring searchVehicle(Ped me,Vehicle car);
int bloodAlcohol(Ped who);                      // hundredths of a percent, the same all shift
std::wstring breathTestLocked(Ped who,int bac); // gate held, returns the reading
bool scenePlaced(unsigned assignment);          // its suspects are standing there
unsigned evidenceDraw(unsigned n);
bool caughtWith(Ped who);                       // something illegal was found on them or in their car
bool stolenRisk(Vehicle car);                   // one draw: the driver of a stolen car is likelier to run
void witnessed(Ped who,uint64_t mask){
    std::lock_guard<std::mutex> lock(gate);
    if(!desired.duty || !who.valid())return;
    for(auto& entry:observations)if(entry.first==who){entry.second|=mask;return;}
    observations.emplace_back(who,mask);
}
#include "patrol/station-sites.inc"
std::optional<Request> pending;
std::optional<Request> processing;
std::deque<Request> assistanceQueue;
Vehicle confirmedTowMark{};
bool busy=false,registered=false,online=false;
bool fieldInteractionsAllowed=false;
bool nativeTowEnabled=false;
bool talkKeyAllowed=false; // radio: physical H would talk now
FieldHint nativeTalk{};    // last native Talk completion, for takeNativeTalk
ULONGLONG nativeTalkAt=0;
FieldHint grantedTow{};
bool fieldHintTalkable=false; // gate: the current RequestEMS hint's person can talk (H).
std::wstring message;
bool isAssistance(Action action){
    switch(action){
        case Action::RequestGround: case Action::RequestAir: case Action::RequestEMS: case Action::RequestFire:
        case Action::Tow: case Action::Flatbed: case Action::Coroner: case Action::MarkTowVehicle:
        case Action::DismissResponders: case Action::CancelRecovery: case Action::Roadblock:return true;
        default:return false;
    }
}
void completeRequestLocked(){
    processing.reset();
    if(!assistanceQueue.empty()){
        pending=assistanceQueue.front();
        assistanceQueue.pop_front();
    }
    busy=pending.has_value();
}
// R25, log 23 Dec 15:38:56: fleetSample() locks gate, and the Talk press called it while holding gate. The second
// lock throws, ViceHook stopped the patrol script for the session, and every later request (36 tackles) met "busy".
// Lines written while gate is held go through this one. Where the patrol script is, for the watchdog and fault line.
void sampleLocked(const char* text){
    if(fleetSamples.size()>=1024)fleetSamples.pop_front();
    fleetSamples.emplace_back(text);
}
std::atomic<const char*> patrolStep{"not started"};
std::atomic<ULONGLONG> patrolBeat{0};
ULONGLONG nextBusyNote=0;
void noteBusyLocked(Action wanted){
    const auto now=GetTickCount64();
    if(now<nextBusyNote)return;
    nextBusyNote=now+1000;
    char line[176];
    sprintf_s(line,"Patrol / refused while busy / wanted %d / running %d / waiting %d / script last seen %llu ms ago at %s",
              int(wanted),processing?int(processing->action):-1,pending?int(pending->action):-1,
              patrolBeat.load()?now-patrolBeat.load():0ull,patrolStep.load());
    sampleLocked(line);
}
// True when the request was stored (run now or queued); refusals set message.
bool enqueueLocked(Request r){
    if((r.action==Action::Tow || r.action==Action::Flatbed) && !r.doorCar.valid()){
        r.doorCar=confirmedTowMark;
        auto applyMark=[&](const Request& earlier){
            if(earlier.shift==r.shift && earlier.action==Action::MarkTowVehicle)r.doorCar=earlier.doorCar;
        };
        if(processing)applyMark(*processing);
        if(pending)applyMark(*pending);
        for(const auto& earlier:assistanceQueue)applyMark(earlier);
    }
    if(!busy){pending=r;busy=true;return true;}
    // A repeated tackle key while the first press waits for its tick is the same press.
    if(r.action==Action::Tackle && ((pending && pending->action==r.action) || (processing && processing->action==r.action)))return true;
    if(!isAssistance(r.action)){noteBusyLocked(r.action);message=L"Finish the current patrol action first.";return false;}
    if(r.action==Action::RequestGround || r.action==Action::RequestAir || r.action==Action::RequestEMS || r.action==Action::RequestFire){
        assistanceQueue.push_back(r);
        message=L"Additional unit queued for dispatch.";
        return true;
    }
    auto same=[&](const Request& other){
        return other.shift==r.shift && other.action==r.action && other.target==r.target && other.doorCar==r.doorCar;
    };
    if((processing && same(*processing)) || (pending && same(*pending)) || std::any_of(assistanceQueue.begin(),assistanceQueue.end(),same)){
        message=L"This request is already pending.";return false;
    }
    if(assistanceQueue.size()>=8){message=L"Dispatch queue full. Wait for a unit acknowledgment.";return false;}
    assistanceQueue.push_back(r);
    message=L"Request queued for dispatch.";
    return true;
}
std::deque<std::wstring> sceneNotices;
std::vector<Entry> fleet,policeModels;
constexpr const wchar_t* siteNames[]{L"Jail",L"MotorPool",L"Armory",L"Locker",L"MotorPoolSpawn",L"Workshop",L"Duty"};
static_assert(std::size(siteNames)==SiteCount);
const std::vector<Entry> kit{{L"Service pistol - Klose K17",0x5875b5dc},{L"Shocker stun gun",0xf591e1d5},
    {L"Baton",0x304358ed},{L"Pump action shotgun",0xf238661c},{L"Flashlight",0xeba4bbde},{L"Carbine rifle",0x298d4e30}};
enum class Custody { None,Stopped,Fled,Arresting,Cuffed,Dragging,Seated };
Custody stage=Custody::None;
Ped suspect{},officer{};
Ped contact{},releasedWithCustody{};
// Written by the script fiber. The UI sees a reading only for its current stop.
std::string witnessIncident;
unsigned witnessShift=0;
std::optional<float> witnessMetres;
std::optional<TowInspection> towReading;
unsigned towShift=0;
Vehicle transport{}, lastFleetCar{}, lastDrivenCar{};
int prisonerSeat=-2;
ULONGLONG seatRetryDeadline=0;
ULONGLONG nextSeatAttempt=0;
bool seatIssued=false; // a seat write was sent in the open reclaim episode (taskRetry)
// Driver last seen beside the seated prisoner, and seat reclaims this seating.
Ped seatDriver{};
unsigned seatReclaims=0;
constexpr unsigned maxSeatReclaims=3;
// A prisoner getting out while their own seat still reads taken by them (watchSeatExit). Kept with the seat.
struct SeatExit {
    ULONGLONG since=0;   // first exit read of the open exit; 0 when none is open
    ULONGLONG nextAt=0;  // earliest next placement
    unsigned stops=0;    // placements sent since the driver last changed
    bool noted=false;    // logged once per exit: why no placement is sent
    bool claimed=false;  // claimed for this ride; let go if the seat is lost
};
SeatExit seatExit{};
constexpr unsigned maxExitStops=3;
constexpr ULONGLONG exitStopMs=500;
// IS_PED_EXITING_TRANSPORT(ped, transport) -> bool. Library Series X 1.0.2.1 Native-reference.csv and
// ViceHook native_table.inc:594.
constexpr uint64_t pedExitingTransport=0x9FEA8FB799F9C643ull;
constexpr uint64_t blockAmbientEvents=0x9268240B607556B2ull;
std::array<Ped,dispatchSites::maxActors> incidentPeds{};
// Civilians can be treated or collected. Keep them out of custody, backup targeting and suspect totals.
std::array<Ped,2> incidentCivilians{};
bool isSceneClerk(Ped p);
bool isIncidentCivilian(Ped p){
    return p.valid() && (std::find(incidentCivilians.begin(),incidentCivilians.end(),p)!=incidentCivilians.end() || isSceneClerk(p));
}
// 0.6.0 KL-STAB: scene victims EMS is still treating or has queued when the
// scene clears. Released by releaseEmsHeld once treatment ends.
// Civilians use the first slots. Suspects follow, with room for a full scene.
std::array<Ped,std::tuple_size<decltype(incidentCivilians)>::value+dispatchSites::maxActors> emsHeldVictims{};
bool heldForEms(Ped p){
    return p.valid() && std::find(emsHeldVictims.begin(),emsHeldVictims.end(),p)!=emsHeldVictims.end();
}
// The officer may order these again. Never the civilians in the first slots.
bool suspectHeldForEms(Ped p){
    return p.valid() && std::find(emsHeldVictims.begin()+incidentCivilians.size(),emsHeldVictims.end(),p)!=emsHeldVictims.end();
}
bool isIncidentPed(Ped p){
    return p.valid() && std::find(incidentPeds.begin(),incidentPeds.end(),p)!=incidentPeds.end();
}
template<typename... Extra> auto withIncidentPeds(Extra... extra){
    std::array<Ped,sizeof...(extra)+dispatchSites::maxActors> list{{extra...}};
    std::copy(incidentPeds.begin(),incidentPeds.end(),list.begin()+sizeof...(extra));
    return list;
}
template<typename... Extra> auto withScenePatients(Extra... extra){
    return withIncidentPeds(extra...,incidentCivilians[0],incidentCivilians[1]);
}
std::array<bool,dispatchSites::maxActors> releasedFromStop{};
Ped reportedPerson{}; // of a suspicious person call: more likely to carry something
// Broke out of a resisted arrest: the scene never re-orders a surrender itself.
std::array<bool,dispatchSites::maxActors> brokeFree{};
ULONGLONG deadline=0;
bool cuffApplied=false,cuffFlagSet=false;
ULONGLONG cuffAfter=0;
Ped highlighted{};
Ped idSubject{};
unsigned idShift=0;
unsigned aimOptions=0;
Vehicle highlightedCar{};
// Script fiber. highlighted falls back to a held prisoner when nobody is focused. choiceFocus is the person
// those choices were really read from; hintFocus is the entity focused at the last ID hint sample.
Ped choiceFocus{};
Entity hintFocus{};
Ped fledSubject{}; // gate: ran from an arrest or tackle and won't talk until frozen
Ped pickupSubject{},pickupPassenger{};

void report(std::wstring msg) { std::lock_guard<std::mutex> lock(gate); message=std::move(msg); }
void reportUnit(std::wstring msg) {
    std::lock_guard<std::mutex> lock(gate);
    if(!desired.duty) return;
    if(sceneNotices.size()>=48) sceneNotices.pop_front();
    sceneNotices.push_back(std::move(msg));
}
void reportShop(std::wstring msg) {
    std::lock_guard<std::mutex> lock(gate);
    sceneNotices.push_back(L"Robbery dispatch / "+msg);
}
bool exists(Entity e) { return e.valid() && DOES_ENTITY_EXIST(e); }
void fleetSample(const char* text);
#include "patrol/staged-siren.inc"
#include "patrol/officer-calm.inc"
struct DutyWanted {
    static constexpr uint64_t getLimit=0x1D4867B52FB3052Eull,setLimit=0x11DC91E6D75B42D3ull;
    static constexpr uint64_t clear=0x6D738559B1B46693ull,level=0xF6740262543ACD06ull;
    static constexpr uint64_t disabled=0x607BEC74A4846816ull,ignoreActions=0xC6E004E4798B2EC7ull;
    static constexpr uint64_t policeIgnore=0x3CDC5451252F7504ull;
    Ped protectedPed{};
    Ped lastPlayer{};
    ULONGLONG nextIgnore=0;
    OfficerCalm calm;
    StationCalm station;
    // MK: on or off duty, police never turn on the player.
    void update(ULONGLONG now) {
        const Ped me=PLAYER_PED_ID();
        if(protectedPed.valid() && protectedPed!=me) {
            if(exists(protectedPed)) {
                if(vh::runtime.exists(ignoreActions)) vh::invoke<void>(ignoreActions,protectedPed,FALSE);
                if(vh::runtime.exists(policeIgnore)) vh::invoke<void>(policeIgnore,protectedPed,FALSE);
                OfficerCalm::set(protectedPed,false);
            }
            station.release();
            protectedPed={};nextIgnore=0;
        }
        if(!exists(me)) {lastPlayer={};return;}
        if(me!=lastPlayer || !vh::runtime.exists(level) || vh::invoke<int>(level,me)>0)
            vh::invoke<void>(clear,me);
        lastPlayer=me;
        if(vh::invoke<int>(getLimit)!=0) vh::invoke<void>(setLimit,0);
        // Missions can switch these back, and they have no getter.
        if(now>=nextIgnore) {
            protectedPed=me;nextIgnore=now+1000;
            if(vh::runtime.exists(policeIgnore)) vh::invoke<void>(policeIgnore,me,TRUE);
            OfficerCalm::set(me,true);
            calm.watch(me);
        }
        station.tick(me,now);
        if(vh::runtime.exists(disabled) && vh::runtime.exists(ignoreActions) && !vh::invoke<bool>(disabled,me)) {
            vh::invoke<void>(ignoreActions,me,TRUE);
            protectedPed=me;
        }
    }
};
void drawAirSupport(bool duty,unsigned generation);
// Vanilla illumination: the script draws no light of its own. The stock N/controller cycle stays;
// patterns come only from the VIbrant FR companion (staged-siren.inc).
std::atomic<bool> issuedDriverActive{false};
// The radio thread reads this to give N to the game's horn/siren in any vehicle.
std::atomic<bool> playerOnFootGate{false};
// The radio thread reads this to take the ready-stance key only on FFR's duty outfit; Z goes to the game otherwise.
std::atomic<bool> dutyOutfitGate{false};
static bool readOnFoot(bool duty){
    if(!duty)return false;
    const Ped me=PLAYER_PED_ID();
    return exists(me) && !IS_PED_DEAD_OR_DYING(me,FALSE) && IS_PED_ON_FOOT(me) && !GET_VEHICLE_PED_IS_USING(me,FALSE).valid();
}
PatrolSiren dutySiren;
#include "patrol/siren-box.inc"
void updateDutySiren(bool duty,ULONGLONG now){dutySiren.update(duty,now);sirenControl.update(dutySiren,duty,now);}
void fleetSample(const char* text);
Ped persistentPed(unsigned record);
#include "patrol/duty-profile.inc"
// Controller diagnostics: a getPadState call over 100 ms is logged, at most once per 10 s. The tick is the
// poll's own, taken just before the read, for matching against stalls in ViceHook.log.
struct PadReadLog {
    ULONGLONG nextAt=0;
    void check(const menuInput::Adapter& pad,ULONGLONG now) {
        if(pad.readMs<=100 || now<nextAt) return;
        nextAt=now+10000;
        char line[112];
        sprintf_s(line,"Input / slow pad read / %llu ms / connected %d / tick %llu",pad.readMs,int(pad.readConnected),now);
        fleetSample(line);
    }
};
void runDutyWanted() {
    PadReadLog padReads;
    // Kept across a restart: the protected player and the game's own values to put back off duty.
    static DutyWanted wanted;
    static DutyProfile profile;
    const bool stagedSiren=dutySiren.supported();
    fleetSample("Runtime / duty script started");
    uint64_t lastMissing=0;
    ULONGLONG ownTick=0;bool silent=false;
    for(;;) {
        // Both scripts share one thread, so a loading screen or pause stops both. Log once when only the patrol one is quiet.
        if(const auto now=GetTickCount64(),beat=patrolBeat.load();beat){
            const bool quiet=ownTick && now-ownTick<500 && now>beat+5000;
            if(quiet && !silent){
                char line[144];
                sprintf_s(line,"Runtime / patrol script silent for %llu ms / at %s",now-beat,patrolStep.load());
                fleetSample(line);
            }
            silent=quiet;ownTick=now;
        }
        bool duty;unsigned generation;
        { std::lock_guard<std::mutex> lock(gate); duty=desired.duty;generation=shift; }
        try {
            const ULONGLONG padTick=GetTickCount64();
            // Every runner: our own page works when the runner has no trainer page. A trainer page is never written here.
            menuInput::adapter.poll(menuInput::local,padTick);
            padReads.check(menuInput::adapter,padTick);
            wanted.update(padTick);
            lastMissing=0;
        } catch(const vh::Missing& missing) {
            if(lastMissing!=missing.id) report(L"Wanted-level control unavailable on this build.");
            lastMissing=missing.id;
        }
        try { profile.update(duty,generation,GetTickCount64()); }
        catch(const vh::Missing&) { profile.unavailable(generation); }
        try { drawAirSupport(duty,generation); } catch(const vh::Missing&) {}
        // Independent of siren support: unknown means not on foot, so vehicle input passes through.
        try { playerOnFootGate.store(readOnFoot(duty)); } catch(const vh::Missing&) { playerOnFootGate.store(false); }
        if(stagedSiren) {
            updateDutySiren(duty,GetTickCount64());
            issuedDriverActive.store(duty && dutySiren.emergency && dutySiren.driverCar==lastFleetCar);
        }
        vh::runtime.wait(0);
    }
}
Vector3 position(Entity e) { return GET_ENTITY_COORDS(e,FALSE); }
float distance(Vector3 a,Vector3 b) {
    float x=a.x-b.x,y=a.y-b.y,z=a.z-b.z;
    return std::sqrt(x*x+y*y+z*z);
}
bool closeTo(Entity a,Entity b,float radius) { return exists(a) && exists(b) && distance(position(a),position(b))<=radius; }
void passengerEvents(Ped passenger,bool block) {
    if(exists(passenger) && vh::runtime.exists(blockAmbientEvents))
        vh::invoke<void>(blockAmbientEvents,passenger,block?TRUE:FALSE);
}
void forgetPrisonerSeat() { transport={}; prisonerSeat=-2; seatRetryDeadline=0; nextSeatAttempt=0; seatIssued=false; seatDriver={}; seatReclaims=0; seatExit={}; }
bool freezeOwnsTasks=false;
#include "patrol/resistance.inc"
#include "patrol/native-custody.inc"
#include "patrol/cuff-prop.inc"
#include "patrol/tackle.inc"
Escort& transportEscort();
// The ambient walk can resume once the last arrest or follow task blends
// out. Only monitor subjects for whom we actually issued a standing hold.
struct CuffedHold {
    ULONGLONG check=0,refresh=0;
    Vector3 anchor{};
    bool leavingSeat=false; // armed by a lost seat: wait out the vehicle exit before standing them
    bool fromFloor=false;   // armed by a completed prone cuff: wait until they are off the ground
} cuffedHold;
// A prisoner whose seat was lost is still cuffed and in custody. Losing the seat ends the passenger
// hold, so arm the standing one, as an ended escort does.
CuffedHold holdAfterSeat(Ped person,ULONGLONG now) {return {now+900,0,position(person),true};}
// The cuff toggle key pressed during this suspect's arrest; see toggleCustody.
Ped cuffKeyDuringArrest{};ULONGLONG cuffKeyAt=0;
// Keep a living actor EMS is treating or has queued; releasing them
// mid-treatment let the game despawn them (0.6.0 KL-STAB).
bool holdForEms(Ped person,bool sceneSuspect) {
    if(IS_ENTITY_DEAD(person) || !underTreatment(person))return false;
    const auto suspects=emsHeldVictims.begin()+incidentCivilians.size();
    const auto last=sceneSuspect?emsHeldVictims.end():suspects;
    const auto slot=std::find(sceneSuspect?suspects:emsHeldVictims.begin(),last,Ped{});
    if(slot==last)return false;
    *slot=person;
    fleetSample(sceneSuspect?"EMS / scene cleared / suspect kept for treatment":"EMS / scene cleared / victim kept for treatment");
    return true;
}
void reset() {
    cuffKeyDuringArrest={};cuffKeyAt=0;
    playerEscort.forget();
    cuffProp.clear(suspect);
    // Transport now owns and frees this passenger. An EMS hold left from a
    // closed scene would free them a second time.
    if(suspect.valid() && suspect==pickupPassenger)
        for(auto& held:emsHeldVictims)if(held==suspect)held={};
    // A scene may have closed while this was a secondary Freeze. Booking
    // and transport explicitly transfer ownership before calling reset().
    // A patient goes back to the EMS hold, which frees them after treatment.
    if(releasedWithCustody.valid() && releasedWithCustody==suspect) {
        if(exists(releasedWithCustody) && !holdForEms(releasedWithCustody,true))
            vh::invoke<void>(0xE9D4698BB68E2D07ull,&releasedWithCustody);
        releasedWithCustody={};
    }
    cuffedHold={};
    custodyCarry={};
    custodyClips.release();tackle.release();arrestRole.restore();resistance.clear();
    lowerHandsUntil=settleUntil=0;reportedSignals=0;compliance={};
    arrestObserved=false;retryArrestAt=0;freezeOwnsTasks=false;cuffFlagSet=false;
    suspect={};officer={};currentIntake={};forgetPrisonerSeat();stage=Custody::None;
}
bool retainedPrisoner(Ped p);
bool hasCustodyRestraint(Ped ped) {
    if(!exists(ped) || IS_ENTITY_DEAD(ped)) return false;
    // Once handcuffs were confirmed, a ped changing to a wounded/ragdoll task can lose the native cuff readback.
    return (ped==suspect && (stage==Custody::Cuffed || stage==Custody::Dragging || stage==Custody::Seated)) ||
        retainedPrisoner(ped) || IS_PED_CUFFED(ped);
}
bool subjectOnGround(Ped ped) {
    // Injured peds may report neither standing on foot nor occupying a vehicle.
    return exists(ped) && !IS_ENTITY_DEAD(ped) &&
        (IS_PED_ON_FOOT(ped) || !GET_VEHICLE_PED_IS_USING(ped,FALSE).valid());
}
bool seatedPrisoner(Ped p){
    return p.valid() && p==suspect && stage==Custody::Seated && exists(transport) &&
        (GET_PED_IN_VEHICLE_SEAT(transport,prisonerSeat)==p ||
         (exists(p) && GET_VEHICLE_PED_IS_USING(p,FALSE)==transport));
}
// A ped in a vehicle seat can read as attached or carry-busy. For our
// confirmed seated prisoner only a real carry, carrier or grip blocks.
bool movedByOther(Ped p){
    if(custodyCarry.owns(p))return true;
    return seatedPrisoner(p)?(grappled(p) || Escort::carrierOf(p).valid()):Escort::busy(p);
}
void release(bool arrestFailed=false) {
    cuffProp.clear(suspect);
    if(suspect.valid()) {
        for(size_t i=0;i<incidentPeds.size();++i) if(incidentPeds[i]==suspect) {
            releasedFromStop[i]=true;
            // An arrest that failed is not the officer letting a reported person go: that call stays open.
            if(suspect==reportedPerson && arrestFailed)brokeFree[i]=true;
        }
    }
    playerEscort.stop();
    if(transportEscort().person==suspect && suspect.valid())transportEscort().stop();
    if(stage==Custody::Seated) passengerEvents(suspect,false);
    if(exists(suspect)) {
        const bool dead=IS_ENTITY_DEAD(suspect);
        if(!dead && (foreignGrip(suspect,officer) || (stage!=Custody::Arresting && detained(suspect)))){
            passengerEvents(suspect,false);
            reset();return;
        }
        const bool wounded=!dead && Escort::downed(suspect);
        if(stage==Custody::Arresting && !lowerHandsUntil && !cuffApplied && exists(officer) && !detained(officer) && !grappled(officer)) CLEAR_PED_TASKS(officer,TRUE,FALSE);
        if(!dead && (stage==Custody::Cuffed || (stage==Custody::Stopped && freezeOwnsTasks)))Surrender::retain(suspect,false);
        if(!dead && hasCustodyRestraint(suspect)) UNCUFF_PED(suspect);
        if(cuffFlagSet) vh::invoke<void>(0x2A9ABD0520E5074Aull,suspect,FALSE,FALSE);
        // runningTackle() blocks events from the keypress; the tackle itself only undoes its own later block.
        if((freezeOwnsTasks || tackle.step!=Tackle::Step::None || stage==Custody::Cuffed || stage==Custody::Dragging) && !dead)
            passengerEvents(suspect,false);
        if(!dead && !wounded && stage!=Custody::Fled && !movedByOther(suspect)) {
            CLEAR_PED_TASKS(suspect,TRUE,FALSE);
            if(IS_PED_ON_FOOT(suspect)) TASK_WANDER_STANDARD(suspect,1.f,0);
            else if(stage==Custody::Seated && exists(transport) &&
                    GET_PED_IN_VEHICLE_SEAT(transport,prisonerSeat)==suspect && GET_ENTITY_SPEED(transport)<1.f)
                TASK_LEAVE_VEHICLE(suspect,transport,0,{},0,0);
        }
    }
    reset();
}
#include "patrol/frozen-subjects.inc"
bool retainedPrisoner(Ped p){return waitingFor(p)!=nullptr;}
bool underTreatment(Ped p);
enum class TargetUse { Freeze, FreezeCommand, NewFreeze, Cuff, Escort };
bool canStandForArrest(Ped p) {
    // Test 27 logged foot=0 for an entire walk with no vehicle or entry.
    return !Escort::downed(p) && Escort::outsideVehicle(p);
}
bool serviceCrew(Ped p);
// patrol/traffic-stop.inc: someone we ordered out of the stopped car and claimed; custody takes them over.
bool heldAtStop(Ped p);
void leaveStopHold(Ped p);
// patrol/k9.inc: the live FFR K9, and a passenger slot it holds (attached dogs leave the seat "free").
bool k9Dog(Ped p);
bool k9SeatReserved(Vehicle car,int seat);
// patrol/partner.inc: the AI partner, and whether the front seat is kept for them (the dog then rides in the back).
bool partnerPed(Ped p);
bool partnerFront();
std::atomic<bool> partnerOut{false};
bool k9Holding(Ped p); // a live K9 is holding this living person: flight retries wait
bool eligible(Ped me,Ped p,float range,TargetUse use=TargetUse::Freeze) {
    return p!=me && !serviceCrew(p) && exists(p) && IS_ENTITY_A_PED(p) && !IS_PED_A_PLAYER(p) && IS_PED_HUMAN(p) &&
        (use!=TargetUse::NewFreeze || !underOrder(p)) &&
        (p==contact || isIncidentPed(p) || underOrder(p) || suspectHeldForEms(p) || heldAtStop(p) || !IS_ENTITY_A_MISSION_ENTITY(p)) &&
        closeTo(me,p,range) && subjectOnGround(p) && !waitingFor(p) && !IS_PED_CUFFED(p) &&
        (use==TargetUse::Cuff || ((use==TargetUse::FreezeCommand || use==TargetUse::NewFreeze)?
            Surrender::available(p,false):canStandForArrest(p)));
}
// The social focus target is separate from weapon aim. All 32 Series X
// call sites of this query use the same two trailing false flags.
Entity socialFocus(int player){
    constexpr uint64_t query=0x3CD0DB1EC11E0857ull;
    alignas(16) Entity target{};
    if(vh::runtime.exists(query) && vh::invoke<bool>(query,player,&target,FALSE,FALSE) && exists(target))return target;
    return {};
}
Ped aimTarget(Ped me,float range,TargetUse use=TargetUse::Freeze) {
    constexpr uint64_t playerIndex=0x26A8372BB81C7A4Full, lockOn=0x6637598F5199C222ull, freeAim=0xF47CF152597E83EEull;
    if(!vh::runtime.exists(playerIndex)) return {};
    int player=vh::invoke<int>(playerIndex);
    for(auto query:{lockOn,freeAim}) {
        alignas(16) Ped target{};
        if(vh::runtime.exists(query) && vh::invoke<bool>(query,player,&target) && (eligible(me,target,range,use) ||
           (use==TargetUse::Escort && (target==suspect || waitingFor(target)) && closeTo(me,target,range)))) return target;
    }
    const Ped focus=socialFocus(player);
    if(focus.valid() && (eligible(me,focus,range,use) ||
       (use==TargetUse::Escort && (focus==suspect || waitingFor(focus)) && closeTo(me,focus,range))))return focus;
    return {};
}
bool nearbyRoster(Ped me,std::vector<Ped>& roster);
Ped nearby(Ped me,float range,TargetUse use=TargetUse::Freeze,bool explicitOrder=false) {
    // Skip occupied subjects during deliberate selection, including the
    // roster fallback. Passive proximity probes need no carry/ownership checks.
    if(explicitOrder && use==TargetUse::Freeze)use=TargetUse::FreezeCommand;
    Ped aimed=aimTarget(me,range,use);
    if(aimed.valid()) return aimed;
    if(use==TargetUse::FreezeCommand)use=TargetUse::NewFreeze;
    if(eligible(me,contact,range,use)) return contact;
    // Series X c8a2cac4:07981b. The centred search identified the same
    // subject in 9/9 in-range Test 26 samples. Always validate its result.
    const auto origin=position(me);
    alignas(16) Ped centered{};
    if(GET_CLOSEST_PED(origin,range,TRUE,FALSE,reinterpret_cast<Any>(&centered),FALSE,FALSE,TRUE,FALSE) &&
       eligible(me,centered,range,use)){
        if(explicitOrder)fleetSample("Custody / target / centered native");
        return centered;
    }
    Ped best{};
    float closest=range;
    // Deduplicate a full nearby list only for a deliberate custody command.
    // A service worker or seated driver can mask a valid pedestrian.
    if(explicitOrder){
        std::vector<Ped> roster;
        if(nearbyRoster(me,roster)){
            for(auto p:roster){
                if(!eligible(me,p,closest,use))continue;
                best=p;
                closest=distance(origin,position(p));
            }
            if(best.valid()){fleetSample("Custody / target / nearby list");return best;}
        }
    }
    const Vector3 offsets[]={{0,3,0,0},{-2,1,0,0},{2,1,0,0},{0,-2,0,0}};
    for(auto offset:offsets) {
        auto center=GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(me,offset);
        alignas(16) Ped candidate{};
        if(GET_CLOSEST_PED(center,range,TRUE,TRUE,reinterpret_cast<Any>(&candidate),FALSE,FALSE,FALSE,FALSE) &&
           eligible(me,candidate,closest,use)) {
            best=candidate;
            closest=distance(origin,position(candidate));
        }
    }
    if(explicitOrder)fleetSample(best.valid()?"Custody / target / offset fallback":"Custody / target / no eligible candidate");
    return best;
}
Vehicle reservedTransportCar();
bool nearSite(Site site,Vector3 player);
struct Door { Vehicle car{}; int seat=-2; };
void rememberDriver(Ped me) {
    const auto car=GET_VEHICLE_PED_IS_USING(me,FALSE);
    if(exists(car) && GET_PED_IN_VEHICLE_SEAT(car,-1)==me) lastDrivenCar=car;
}
// Placement only needs occupancy. Never ask the engine for a closest car handle.
bool vehicleAtPoint(Vector3 point,float radius){
    constexpr uint64_t occupied=0xBC7CEFEA7DA35C12ull;
    return !vh::runtime.exists(occupied) || vh::invoke<bool>(occupied,point,radius,FALSE,TRUE,FALSE,FALSE,FALSE,Entity{},FALSE);
}
bool readNearbyVehicles(Ped me,std::vector<Vehicle>& cars) {
    // ViceHook 0.3.2 GET_PED_NEARBY_VEHICLES. Kerosene 0.8.1 src/game.cpp documents the
    // title-managed list: 5 header cells, count in cell 2, then two-cell entity references.
    constexpr uint64_t nearVehicles=0x05DEF27D30079634ull,isVehicle=0xA03313B33C26950Bull;
    if(vh::runtime.exists(nearVehicles) && vh::runtime.exists(isVehicle)) {
        alignas(16) uintptr_t out[8]{};
        vh::invoke<void>(nearVehicles,me,reinterpret_cast<Any>(out));
        std::array<uint64_t,5> header{};
        SIZE_T copied=0;
        if(out[0] && out[0]<=UINTPTR_MAX-sizeof(header) &&
           ReadProcessMemory(GetCurrentProcess(),reinterpret_cast<void*>(out[0]),header.data(),sizeof(header),&copied) &&
           copied==sizeof(header) && header[2]<=512) {
            std::vector<Vehicle> nearby(static_cast<size_t>(header[2]));
            const size_t bytes=nearby.size()*sizeof(Vehicle);
            if(!bytes) return true;
            if(ReadProcessMemory(GetCurrentProcess(),reinterpret_cast<void*>(out[0]+sizeof(header)),nearby.data(),bytes,&copied) && copied==bytes) {
                for(auto car:nearby) if(exists(car) && vh::invoke<bool>(isVehicle,car)) cars.push_back(car);
                return true;
            }
        }
    }
    return false;
}
std::vector<Vehicle> transportCandidates(Ped me,Vector3 here,bool refresh=false) {
    // Only script references are retained. The title owns the returned array and may replace it on the next native call.
    static Ped scannedPlayer{};
    static Vehicle scannedFrom{};
    const Vehicle current=exists(me)?GET_VEHICLE_PED_IS_USING(me,FALSE):Vehicle{};
    static Vector3 scannedAt{};
    static ULONGLONG nextScan=0;
    static std::vector<Vehicle> scanned;
    const auto now=GetTickCount64();
    if(refresh || now>=nextScan || scannedPlayer!=me || scannedFrom!=current || distance(here,scannedAt)>2.f) {
        scanned.clear();
        if(exists(me))readNearbyVehicles(me,scanned);
        nextScan=now+250; scannedPlayer=me; scannedFrom=current; scannedAt=here;
    }
    std::vector<Vehicle> cars;
    cars.reserve(scanned.size()+3);
    auto add=[&](Vehicle car) {
        if(car.valid() && std::find(cars.begin(),cars.end(),car)==cars.end()) cars.push_back(car);
    };
    add(lastDrivenCar); add(lastFleetCar); add(GET_VEHICLE_PED_IS_USING(me,TRUE));
    for(auto car:scanned) add(car);
    return cars;
}
Door nearestDoor(Ped me,const std::vector<Vehicle>& candidates) {
    Door best;
    float nearest=2.f;
    auto here=position(me);
    for(auto car:candidates) {
        if(car==reservedTransportCar() || !closeTo(me,car,6.f)) continue;
        if(IS_ENTITY_DEAD(car) || GET_ENTITY_SPEED(car)>1.f) continue;
        const int passengers=GET_VEHICLE_MAX_NUMBER_OF_PASSENGERS(car);
        if(passengers<1 || passengers>64 || (passengers==1 && vh::invoke<uint64_t>(0x6DEF2C9A2589560Cull,car)==::fleet::policeBike)) continue;
        const auto local=GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(car,here);
        const auto open=[&](int seat){return IS_VEHICLE_SEAT_FREE(car,seat) && !k9SeatReserved(car,seat) && !heldPrisonerSeat(car,seat);};
        for(int seat=passengers==1?0:1;seat<=(std::min)(passengers-1,2);++seat) {
            // 0.8.1: at the door of the first prisoner's seat no Seat was offered. The other rear seat is, as on the radio.
            const int place=open(seat)?seat:seat>0 && passengers>2 && open(3-seat)?3-seat:-1;
            if((seat==1?local.x>=0:local.x<=0) || place<0) continue;
            const char* bone=seat==0?"door_pside_f":seat==1?"door_dside_r":"door_pside_r";
            int index=GET_ENTITY_BONE_INDEX_BY_NAME(car,static_cast<int>(style(bone)));
            Vector3 point=index>0?GET_WORLD_POSITION_OF_ENTITY_BONE(car,index):
                GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(car,{seat==1?-1.1f:1.1f,seat==0?0.8f:-0.8f,0,0});
            const auto range=distance(here,point);
            if(range<=nearest) {nearest=range; best={car,place};}
        }
    }
    return best;
}
struct Context { Ped target{}; unsigned mask=0; Door door{}; Ped focus{}; }; // focus: target may be a prisoner nobody looks at
// The exact person under a freeze order now: the stopped suspect or another frozen stop.
bool frozenNow(Ped p){return p.valid() && ((p==suspect && stage==Custody::Stopped) || frozenSubject(p));}
// The reach custody() enforces for Action::Book. Never offer a charge form it would refuse.
bool atJailIntake(Ped me,Ped p){
    if(!nearSite(Jail,position(me)) || !closeTo(me,p,10.f))return false;
    return distance(position(p),jailNear(position(me)))<=12.f;
}
bool canSelectStop();
// A prisoner set aside who can be booked right here. The one left cuffed elsewhere must not hide them.
Ped waitingAtIntake(Ped me){
    if(!nearSite(Jail,position(me)) || !canSelectStop())return {};
    for(const auto& prior:waitingPrisoners)
        if(prior.owner==me && !prior.carry.owns(prior.person) &&
           (prior.car.valid() || (!Escort::downed(prior.person) && !Escort::busy(prior.person))) && atJailIntake(me,prior.person))return prior.person;
    return {};
}
// At the prisoner's own door, not merely near the car: the officer walks past it to drive.
bool besideSeat(Ped me,Ped person,Vehicle car){
    if(!exists(car) || GET_ENTITY_SPEED(car)>1.f || !closeTo(me,person,2.2f))return false;
    const auto mine=GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(car,position(me)),theirs=GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(car,position(person));
    return mine.x*theirs.x>0 && std::abs(mine.y-theirs.y)<.8f;
}
// The seated prisoner the officer would take out: the one aimed at, else the one at this door. Never during an escort.
Ped prisonerAtDoor(Ped me,Ped aimed){
    if(stage==Custody::Dragging || !IS_PED_ON_FOOT(me))return {};
    const auto chosen=[&](Ped p,Vehicle car){return aimed.valid()?aimed==p && closeTo(me,p,2.5f):besideSeat(me,p,car);};
    if(stage==Custody::Seated && !seatRetryDeadline && chosen(suspect,transport))return suspect;
    if(canSelectFrozen(me))for(const auto& prior:waitingPrisoners)
        if(prior.owner==me && prior.car.valid() && !prior.deadlineAt && exists(prior.person) && chosen(prior.person,prior.car))return prior.person;
    return {};
}
Context contextFor(Ped me,std::optional<Entity> sampled={}) {
    Context c;
    if(!exists(me) || IS_PED_DEAD_OR_DYING(me,FALSE)) return c;
    const bool onFoot=IS_PED_ON_FOOT(me);
    const bool inCustody=stage==Custody::Seated || stage==Custody::Dragging || stage==Custody::Cuffed;
    const auto use=inCustody || !waitingPrisoners.empty()?TargetUse::Escort:TargetUse::Cuff;
    Ped aimed{};
    if(onFoot){
        if(!sampled)aimed=aimTarget(me,7.f,use);
        else if(sampled->valid() && ((inCustody && *sampled==suspect) ||
             (waitingFor(*sampled) && closeTo(me,*sampled,7.f)) || eligible(me,*sampled,7.f,use)))aimed=*sampled;
    }
    // No retained prisoner can be selected during an escort. Keep the escorted prisoner's own choices.
    if(stage==Custody::Dragging && waitingFor(aimed))aimed={};
    c.focus=aimed;
    // At a seated prisoner's own door: that one, with their own Book at the jail.
    if(const Ped atDoor=aimed.valid()?Ped{}:prisonerAtDoor(me,{});atDoor.valid() && atDoor!=suspect){
        c.target=atDoor;c.mask=TakeOutPrompt|(canSelectStop() && atJailIntake(me,atDoor)?BookPrompt:0u);return c;
    }
    if(!aimed.valid() && stage!=Custody::Dragging && !(inCustody && atJailIntake(me,suspect)))
        if(const Ped prior=waitingAtIntake(me);prior.valid()){c.target=prior;c.mask=BookPrompt;return c;}
    if(aimed.valid() && aimed!=suspect){
        const auto* order=frozenSubject(aimed);
        c.target=aimed;
        if(auto* prior=waitingFor(aimed)){
            if(canSelectFrozen(me) && prior->owner==me && closeTo(me,aimed,2.5f) && !prior->car.valid() &&
               !prior->carry.owns(aimed) && !Escort::downed(aimed) && !Escort::busy(aimed))
                c.mask|=EscortPrompt|SearchPrompt;
            // Booking selects this exact prisoner, seated or standing. A loose Fled target is never dropped for it.
            if(canSelectStop() && prior->owner==me && !prior->carry.owns(aimed) &&
               (prior->car.valid() || (!Escort::downed(aimed) && !Escort::busy(aimed))) && atJailIntake(me,aimed))
                c.mask|=BookPrompt;
            if(prisonerAtDoor(me,aimed)==aimed)c.mask|=TakeOutPrompt;
            return c;
        }
        if((!order || order->pose.reported) && Surrender::available(aimed,false))c.mask|=FreezePrompt;
        if((stage==Custody::None || (order && canSelectFrozen(me)) || (canSetAside() && otherStops.empty())) && closeTo(me,aimed,2.5f)){
            // CuffPrompt alone serves the explicit Cuff keys; the native focus list also needs
            // FrozenPrompt, so it never offers Cuff before this person's own freeze order.
            c.mask|=CuffPrompt;
            if(order)c.mask|=SearchPrompt|FrozenPrompt;
        }
        return c;
    }
    if(inCustody) {
        if(!hasCustodyRestraint(suspect) || custodyCarry.owns(suspect)) return c;
        if(stage!=Custody::Seated && (Escort::downed(suspect) || Escort::busy(suspect) ||
           Escort::heldBy(me)==suspect))return c;
        c.target=suspect;
        if(atJailIntake(me,suspect)) c.mask|=BookPrompt;
        if(prisonerAtDoor(me,aimed)==suspect)c.mask|=TakeOutPrompt;
        if(stage==Custody::Seated || !IS_PED_ON_FOOT(me) || transportEscort().person==suspect) return c;
        if(stage==Custody::Dragging && playerEscort.active(me,suspect)) {
            c.mask|=StopEscortPrompt;
            c.door=nearestDoor(me,transportCandidates(me,position(me)));
            if(c.door.car.valid()) c.mask|=c.door.seat==0?FrontPrompt:c.door.seat==1?RearLeftPrompt:RearRightPrompt;
        } else if(aimed==suspect && closeTo(me,suspect,2.5f)) {
            c.mask|=EscortPrompt|SearchPrompt;
        }
        return c;
    }
    if(!onFoot) return c;
    c.target=aimed;
    if(!c.target.valid()) return c;
    // An interrupted tackle or arrest holds no order. Native Cuff needs one first, so offer it.
    const bool retry=c.target==suspect && officer==me &&
        (stage==Custody::Fled || (stage==Custody::Stopped && freezeOwnsTasks && compliance.reported));
    if((stage==Custody::None || retry) && Surrender::available(c.target,false)) c.mask|=FreezePrompt;
    if((stage==Custody::None || (c.target==suspect && (stage==Custody::Stopped || stage==Custody::Fled))) &&
       closeTo(me,c.target,2.5f)) c.mask|=CuffPrompt;
    if(stage==Custody::Stopped && c.target==suspect && closeTo(me,suspect,2.5f)) c.mask|=SearchPrompt|FrozenPrompt;
    return c;
}
Entity fieldTarget();
// Action wheel only: the one standing cuffed prisoner in reach while nobody else is focused. contextFor keeps
// Search and Escort behind direct focus, so the native rows and keys never see this. Read for the published
// wheel and again when its request runs. Another person of ours in reach makes it ambiguous: aim to choose.
Ped wheelPrisoner(Ped me) {
    if(stage!=Custody::Cuffed || !suspect.valid() || officer!=me || !exists(me) || !IS_PED_ON_FOOT(me)) return {};
    const Entity focus=fieldTarget();
    if(focus.valid() && focus!=suspect) return {};
    if(contextFor(me,focus).target!=suspect || transportEscort().person==suspect ||
       !canStandForArrest(suspect) || !closeTo(me,suspect,2.5f)) return {};
    for(const auto& prior:waitingPrisoners) if(!prior.car.valid() && closeTo(me,prior.person,2.5f)) return {};
    for(const auto& order:otherStops) if(closeTo(me,order.person,2.5f)) return {};
    return suspect;
}
unsigned flagsFor(Action a) {
    switch(a) {
        case Action::Freeze:return FreezePrompt;
        case Action::Cuff:return CuffPrompt;
        case Action::Drag:return EscortPrompt|StopEscortPrompt;
        case Action::Search:return SearchPrompt;
        case Action::Seat:return RearLeftPrompt|RearRightPrompt|FrontPrompt|TakeOutPrompt;
        case Action::Book:return BookPrompt;
        // A frozen subject in reach shows Cuff/Search, a prisoner Escort/Search.
        case Action::ToggleFreeze:return FreezePrompt|CuffPrompt|SearchPrompt;
        case Action::ToggleCuff:return CuffPrompt|EscortPrompt|SearchPrompt;
        default:return 0;
    }
}
bool beginEscort(Ped me) {
    if(!IS_PED_ON_FOOT(me) || !subjectOnGround(suspect) || !closeTo(me,suspect,3.f)) return false;
    if(!playerEscort.begin(me,suspect,true))return false;
    cuffedHold={};
    stage=Custody::Dragging;
    return true;
}
void maintainCuffedHold(Ped person,CuffedHold& hold,const CustodyCarry& carry,ULONGLONG now) {
    constexpr uint64_t stand=0x126CE6A66E641EC1ull;
    const bool armed=hold.check!=0;
    if(armed && now<hold.check)return;
    if(hold.leavingSeat && exists(person) && !IS_ENTITY_DEAD(person) && GET_VEHICLE_PED_IS_USING(person,FALSE).valid()){
        hold.check=now+900;
        return;
    }
    hold.leavingSeat=false;
    // A prone cuff or a fallen escort ends with them on the ground. Issue nothing until they are up, but arm the hold:
    // dropping it here left a tackled prisoner free to walk off once standing. The same goes for a prisoner
    // knocked down while already held. refresh=0: a fall can end the stand task, so issue it again once up.
    if(hasCustodyRestraint(person) && Escort::downed(person) &&
       pickupPassenger!=person && !carry.owns(person) && !Escort::busy(person)){
        hold.check=now+900;hold.refresh=0;hold.anchor=position(person);
        return;
    }
    hold.fromFloor=false;
    if(!exists(person) || playerEscort.person==person || carry.owns(person) ||
       transportEscort().person==person || pickupPassenger==person || !IS_PED_CUFFED(person) ||
       !canStandForArrest(person) || GET_VEHICLE_PED_IS_USING(person,FALSE).valid() ||
       Escort::busy(person) || detained(person) || taskRunning(person,106) || !vh::runtime.exists(stand)){
        hold={};
        return;
    }
    const auto here=position(person);
    hold.check=now+900;
    const bool drifting=armed && distance(here,hold.anchor)>.65f;
    if(armed && !drifting && now<hold.refresh)return;
    // The scene control held a civilian for 90 seconds. Renew before it
    // expires. Clear resumed movement only on measured displacement.
    if(drifting)CLEAR_PED_TASKS(person,TRUE,FALSE);
    passengerEvents(person,true);
    vh::invoke<void>(stand,person,90000);
    Surrender::retain(person,true);
    hold.anchor=here;
    hold.refresh=now+60000;
    fleetSample(drifting?"Custody / cuffed subject hold recovered":"Custody / cuffed subject standing by");
}
void holdCuffedSubject(ULONGLONG now) {
    if(stage==Custody::Cuffed)maintainCuffedHold(suspect,cuffedHold,custodyCarry,now);
}
void endEscortOnFoot() {
    playerEscort.stop();
    stage=Custody::Cuffed;
    holdCuffedSubject(GetTickCount64());
}
bool sameShift(unsigned generation);
std::wstring bookAtIntake(Ped prisoner,Intake& intake,unsigned generation) {
    constexpr uint64_t claim=0xF7D1A79123E63D77ull,remove=0x066C9A3A33F10EBFull;
    if(!exists(prisoner) || IS_ENTITY_DEAD(prisoner)) return L"Intake cancelled. Subject unavailable.";
    if(IS_ENTITY_A_MISSION_ENTITY(prisoner) && !vh::invoke<bool>(0x341ECCCD9DD4E67Full,prisoner))
        return L"This subject is required by another script.";
    if(!vh::runtime.exists(claim) || !vh::runtime.exists(remove)) return L"Prisoner transfer unavailable on this build.";
    const auto& form=intake.form;
    if(!form.person || !form.charges) return L"Choose charges in the booking screen first.";
    // Persist every authorized charge before the subject can leave the game world.
    if(!intake.filed) {
        try {
            bookingDb.open(recordsPath);
            bookingDb.fileBooking(std::to_wstring(form.person),form.charges,observedCharges(prisoner),time(nullptr),form.hearingMinutes);
            intake.filed=true;
        } catch(const std::exception&) { return L"MDT could not file charges. Intake paused; subject retained."; }
    }
    vh::invoke<void>(claim,prisoner,TRUE,FALSE);
    if(prisoner==suspect)cuffProp.clear(prisoner);
    auto handle=prisoner;
    vh::invoke<void>(remove,&handle);
    if(exists(prisoner)) return L"Charges filed. Intake transfer unconfirmed; retry with the same charges.";
    { std::lock_guard<std::mutex> lock(gate); intakes.push_back({generation,intake.assignment}); }
    return L"Prisoner booked. Charges and hearing dates are in the MDT.";
}
// Why this person may not be tackled now, or nullptr. Protected: dead, players,
// non-humans, seated, cuffed or already under an order (except our own fleeing
// suspect), another script's mission actor, service crews, anyone behind.
const char* tackleRefusal(Ped me,Ped p){
    if(!eligible(me,p,Tackle::maxReach,TargetUse::Cuff))return "protected or out of reach";
    if(underOrder(p) && !(stage==Custody::Fled && p==suspect))return "already detained";
    if(arrestActive(me,p))return "arrest active";
    return Tackle::refusal(me,p);
}
// 0.7.0 Test #5 21:13:14 / 21:15:07: a failed tackle leaves its subject Fled, and a cuffed
// prisoner leaves stage Cuffed; both blocked tackling anyone else. Another person may be
// tackled whenever the current state can step aside safely: a fled subject is let go, a
// freeze order is kept as another stop, a cuffed or seated prisoner is retained on its own
// (setAside: release, booking and seat tracking unchanged). Never during an arrest, escort,
// carry, pickup or seat retry, and never the current prisoner.
bool tackleMakesWay(Ped p){
    if(p==suspect)return stage==Custody::Fled || stage==Custody::None;
    switch(stage){
    case Custody::None:case Custody::Fled:return true;
    case Custody::Stopped:return freezeOwnsTasks;
    case Custody::Cuffed:case Custody::Seated:return canSetAside();
    default:return false;
    }
}
void tackleStepAside(Ped p){
    if(stage==Custody::None || p==suspect)return;
    if(stage==Custody::Fled){release();fleetSample("Tackle / prior fled subject released");}
    else if(stage==Custody::Stopped){
        otherStops.push_back({suspect,officer,compliance,custodyClips,releasedWithCustody==suspect});
        releasedWithCustody={};custodyClips={};
        reset();
        fleetSample("Tackle / prior freeze kept as another stop");
    }else setAside();
}
// Running tackle (Action::Tackle only). Any ordinary upright person ahead: the
// valid focus first, our fleeing suspect, then the nearest one in front from the
// real nearby roster (plus our scene actors). Never falls back to cuffs.
std::optional<std::wstring> runningTackle(Ped me,Ped target,bool aimed){
    if(tackle.step!=Tackle::Step::None || stage==Custody::Arresting || !Tackle::moving(me))return std::nullopt;
    const Ped lockedOn=aimTarget(me,Tackle::maxReach,TargetUse::Cuff);
    if(aimed && target.valid() && lockedOn!=target)return std::nullopt; // The normal path reports the stale target.
    Ped p{};
    const char* source="none";
    if(lockedOn.valid() && !tackleRefusal(me,lockedOn)){p=lockedOn;source="focus";}
    if(!p.valid() && stage==Custody::Fled && officer==me && !tackleRefusal(me,suspect)){p=suspect;source="fleeing suspect";}
    char tally[200]{},nearestNote[128]{};
    if(!p.valid()){
        std::vector<Ped> pool;
        const bool listed=nearbyRoster(me,pool);
        for(auto actor:incidentPeds)if(actor.valid())pool.push_back(actor);
        // Rejections by reason, so a refusal says why nobody qualified.
        struct Count{const char* why;unsigned n;};
        std::vector<Count> counts;
        float best=1e9f;unsigned considered=0;
        const auto from=position(me);
        // Test 10: walking pedestrians nearby were refused only as "not upright". The nearest refusal
        // also names the failed read (Tackle::uprightWhy) and where that person was.
        float refusedAt=1e9f;
        for(auto other:pool){
            if(!other.valid() || other==me)continue;
            ++considered;
            if(const char* why=tackleRefusal(me,other)){
                auto hit=std::find_if(counts.begin(),counts.end(),[&](const Count& c){return !strcmp(c.why,why);});
                if(hit==counts.end())counts.push_back({why,1});else ++hit->n;
                if(!exists(other))continue; // a valid-looking stale handle: count it, read nothing
                const float d=distance(from,position(other));
                if(d<refusedAt){
                    refusedAt=d;
                    const char* failedRead=!strcmp(why,"subject not upright")?Tackle::uprightWhy(other):
                                           !strcmp(why,"officer not upright")?Tackle::uprightWhy(me):nullptr;
                    const auto at=GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(me,position(other));
                    sprintf_s(nearestNote," / nearest refused %.1f m at %.0f deg / %s%s%s",d,std::atan2(at.x,at.y)*57.2957795f,
                              why,failedRead?" / read ":"",failedRead?failedRead:"");
                }
                continue;
            }
            // Nearest, with a penalty for being off the officer's line.
            const auto local=GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(me,position(other));
            const float score=distance(from,position(other))+2.f*std::abs(std::atan2(local.x,local.y));
            if(score<best){best=score;p=other;}
        }
        int used=sprintf_s(tally,"listed %d / considered %u",int(listed),considered);
        for(const auto& c:counts)if(used>0 && used<int(sizeof(tally))-40)
            used+=sprintf_s(tally+used,sizeof(tally)-size_t(used)," / %s %u",c.why,c.n);
        if(p.valid())source="nearest ahead";
    }
    if(!p.valid() || !tackleMakesWay(p)){
        char line[400];
        _snprintf_s(line,sizeof(line),_TRUNCATE,"Tackle / no target / stage %d / focus %d / %s%s",int(stage),int(lockedOn.valid()),tally[0]?tally:"no search",nearestNote);
        fleetSample(line);
        return std::nullopt;
    }
    // Prior subjects step aside first (reset() also releases the tackle); they stay tracked
    // if the tackle then fails or never starts.
    if(!detained(me)){tackleStepAside(p);leaveStopHold(p);}
    if(detained(me) || !tackle.begin(me,p,GetTickCount64())){
        fleetSample("Tackle / not started / officer detained or tackle interfaces unavailable");
        return std::nullopt;
    }
    {
        char line[96];
        sprintf_s(line,"Tackle / target / %s",source);
        fleetSample(line);
    }
    suspect=p;officer=me;
    if(isIncidentPed(p)){
        std::lock_guard<std::mutex> lock(gate);
        if(desired.accepted)currentIntake.assignment=desired.assignment;
    }
    // No standing roll, native arrest or direct cuff on this attempt.
    custodyClips.release();resistance.clear();
    arrestObserved=false;retryArrestAt=0;lowerHandsUntil=settleUntil=0;
    cuffApplied=false;cuffFlagSet=false;freezeOwnsTasks=false;
    passengerEvents(p,true);
    stage=Custody::Arresting;deadline=GetTickCount64()+30000;
    return L"Running tackle. Stay on the subject.";
}
// The QuickTackle key. A refusal explains itself and changes nothing.
// IS_PED_RUNNING_MOBILE_PHONE_TASK (Native-reference.csv, 526 sites incl. 074c5c69:078fbd).
constexpr uint64_t phoneTask=0x7D0DA88AD501AD08ull;
std::wstring tackleCommand(Ped me,Ped target,bool aimed){
    // The radio clears a stale Up latch for N; only a real phone in use refuses. Unavailable never denies.
    if(vh::runtime.exists(phoneTask) && vh::invoke<bool>(phoneTask,me,FALSE)){
        fleetSample("Tackle / refused / phone in use");return L"Put the phone away to tackle.";
    }
    if(auto tackled=runningTackle(me,target,aimed))return *tackled;
    // 0.7.0 Test #2 had no Tackle lines at all: every refusal now says why.
    if(tackle.step!=Tackle::Step::None || stage==Custody::Arresting){fleetSample("Tackle / refused / arrest active");return L"Wait for the arrest to finish.";}
    if(!IS_PED_ON_FOOT(me)){fleetSample("Tackle / refused / not on foot");return L"Tackle on foot only.";}
    if(!Tackle::moving(me)){fleetSample("Tackle / refused / officer not running");return L"Run at the person to tackle.";}
    if(stage==Custody::Dragging || (stage==Custody::Stopped && !freezeOwnsTasks) ||
       ((stage==Custody::Cuffed || stage==Custody::Seated) && !canSetAside())){
        fleetSample("Tackle / refused / custody in progress");return L"Finish the current stop or handoff first.";
    }
    return L"No one to tackle ahead within reach. Run straight at the person.";
}
std::wstring takeOut(Ped me){
    if(!exists(me) || !IS_PED_ON_FOOT(me) || !closeTo(me,suspect,4.f))return L"Stand beside the car to take the prisoner out.";
    if(!exists(transport) || GET_ENTITY_SPEED(transport)>1.f)return L"Stop the car to take the prisoner out.";
    TASK_LEAVE_VEHICLE(suspect,transport,0,{},0,0);
    // The claim stays until custody ends (releasedWithCustody). The hold waits until they are out.
    forgetPrisonerSeat();stage=Custody::Cuffed;cuffedHold=holdAfterSeat(suspect,GetTickCount64());
    fleetSample("Custody / passenger ordered out by officer");
    return L"Prisoner stepping out.";
}
std::wstring custody(Action action,Ped me,Ped target={},bool aimed=false,Door selectedDoor={},std::optional<unsigned> generation={},unsigned surrenderMask=0,bool fromWheel=false) {
    if(aimed) {
        auto current=contextFor(me);
        // A Space press on a Cuff row kept through a focus blink: same person, still in reach.
        // With a prisoner held, the blink reads as that prisoner. The frozen person's press still stands.
        const bool blink=action==Action::Cuff && !current.focus.valid() && (!current.target.valid() || frozenNow(target)) &&
            target.valid() && closeTo(me,target,2.5f) &&
            (target==suspect || frozenSubject(target) || eligible(me,target,2.5f,TargetUse::Cuff));
        // A wheel Search or Escort without focus: still the same sole prisoner in reach right now.
        const bool beside=fromWheel && (action==Action::Search || action==Action::Drag) &&
            target.valid() && wheelPrisoner(me)==target;
        if(blink)fleetSample("Focus / cuff press kept through focus blink");
        else if(!beside && (!target.valid() || current.target!=target || !(current.mask&flagsFor(action)))) return L"Target changed or out of reach.";
        if(action==Action::Seat && !(current.mask&TakeOutPrompt) && (current.door.car!=selectedDoor.car || current.door.seat!=selectedDoor.seat)) return L"Passenger door changed. Try again.";
    }

    if(action==Action::Freeze) {
        if(!exists(me) || !IS_PED_ON_FOOT(me))return L"Step outside to order a civilian to freeze.";
        // Without a focus, our own loose suspect in reach comes before a bystander.
        const bool loose=stage==Custody::Fled && officer==me && eligible(me,suspect,7.f,TargetUse::FreezeCommand);
        Ped p=aimed?target:loose?aimTarget(me,7.f,TargetUse::FreezeCommand):nearby(me,7.f,TargetUse::Freeze,true);
        if(!p.valid() && (loose || (stage==Custody::Stopped && freezeOwnsTasks && compliance.reported &&
           eligible(me,suspect,7.f,TargetUse::FreezeCommand))))p=suspect;
        // "Repeat Freeze" without a focus: our own unconfirmed stop comes before a bystander who is farther away.
        if(!aimed && !loose && !aimTarget(me,7.f,TargetUse::FreezeCommand).valid()){
            float best=p.valid()?distance(position(me),position(p)):7.001f;
            const auto prefer=[&](Ped own){
                if(!eligible(me,own,7.f,TargetUse::FreezeCommand) || distance(position(me),position(own))>=best)return;
                p=own;best=distance(position(me),position(p));
            };
            if(stage==Custody::Stopped && freezeOwnsTasks && compliance.reported && officer==me)prefer(suspect);
            for(const auto& order:otherStops)if(order.owner==me && order.pose.reported)prefer(order.person);
        }
        if(!p.valid()) return L"No civilian within 7 m. Face or aim at a person on foot.";
        if(p==suspect && !loose){
            if(stage!=Custody::Stopped || !freezeOwnsTasks || !compliance.reported || officer!=me)
                return L"That subject is already under an order.";
            compliance.start(p,me,GetTickCount64(),true);
            return L"Freeze order repeated.";
        }
        if(auto* order=frozenSubject(p)){
            if(!order->pose.reported || order->owner!=me)return L"That subject is already under an order.";
            order->pose.start(p,me,GetTickCount64(),true,order->motion);
            return L"Freeze order repeated.";
        }
        leaveStopHold(p);
        // The scene bit records an order, never proof of an animation.
        // Reassert the officer's explicit request even if the scene tried first.
        bool repeat=false;
        for(size_t i=0;i<incidentPeds.size();++i)
            if(p==incidentPeds[i] && (surrenderMask&(1u<<i)) && !releasedFromStop[i])repeat=true;
        if(stage==Custody::None || p==suspect){
            compliance.start(p,me,GetTickCount64(),true);freezeOwnsTasks=true;
            suspect=p;officer=me;stage=Custody::Stopped;
        }else{
            auto& order=otherStops.emplace_back();
            order.person=p;order.owner=me;
            order.pose.start(p,me,GetTickCount64(),true,order.motion);
            fleetSample("Custody / additional freeze / prior subject retained");
        }
        return repeat?L"Freeze order repeated. Approach to cuff.":L"Freeze order issued.";
    }
    // The key without a prompt: whoever is seated at this door, also while another prisoner stands beside the car.
    const Ped atDoor=action==Action::Seat && !aimed && exists(me)?prisonerAtDoor(me,{}):Ped{};
    if(atDoor.valid() && atDoor!=suspect && !selectPrisoner(atDoor,me))return L"Move closer or finish the current handoff first.";
    if(!atDoor.valid() && !waitingPrisoners.empty() && (action==Action::Release || action==Action::Search || action==Action::Drag || action==Action::Seat)){
        const auto p=aimed?target:aimTarget(me,7.f,TargetUse::Escort);
        if(waitingFor(p)){
            if(!closeTo(me,p,action==Action::Release?7.f:2.5f) || !selectPrisoner(p,me))
                return L"Move closer or finish the current handoff first.";
            if(action==Action::Release){
                const bool restrained=hasCustodyRestraint(suspect);
                release();
                if(restrained)queueUnitEvent(UnitEvent::Uncuff);
                return L"Subject released.";
            }
        }
    }
    if(action==Action::Cuff && canSetAside() && otherStops.empty()){
        // A repeat press at the same prisoner must not cuff a bystander.
        auto p=aimed?target:aimTarget(me,2.5f,TargetUse::Escort);
        if(p.valid() && p!=suspect && eligible(me,p,2.5f,TargetUse::Cuff) &&
           IS_PED_ON_FOOT(me) && !arrestActive(me,p) && !detained(me)){
            setAside();leaveStopHold(p);suspect=p;officer=me;stage=Custody::Stopped;
        }
    }
    if(!otherStops.empty() && (action==Action::Release || action==Action::Cuff || action==Action::Search)){
        const auto p=aimed?target:aimTarget(me,action==Action::Release?7.f:2.5f,TargetUse::Cuff);
        auto* order=frozenSubject(p);
        if(p.valid() && p!=suspect && !order)return L"Target changed. Aim at the stopped person.";
        if(!order && !p.valid() && canSelectFrozen(me) && action!=Action::Release){
            // Hotkeys work at arm's reach even without an aim lock.
            float best=stage!=Custody::Fled && !canSetAside() && closeTo(me,suspect,2.5f)?distance(position(me),position(suspect)):2.501f;
            for(auto& candidate:otherStops)if(closeTo(me,candidate.person,2.5f)){
                const auto gap=distance(position(me),position(candidate.person));
                if(gap<best){order=&candidate;best=gap;}
            }
        }
        if(order){
            if(action==Action::Release){
                const auto index=order-otherStops.data();
                endFreeze(*order,true);
                otherStops.erase(otherStops.begin()+index);
                return L"Subject released.";
            }
            if(!canSelectFrozen(me))return L"Finish the current arrest or handoff first. Freeze remains active.";
            if(order->owner!=me || !eligible(me,order->person,2.5f,TargetUse::Cuff))return L"Target changed or out of reach.";
            selectFrozen(*order);
        }
    }
    if(action==Action::Cuff && stage==Custody::None) {
        auto p=aimed?target:nearby(me,2.5f,TargetUse::Cuff,true);
        if(!closeTo(me,p,2.5f) || !IS_PED_ON_FOOT(me) || !subjectOnGround(p)) return L"Stand beside a living subject outside a vehicle to cuff.";
        if(arrestActive(me,p) || detained(me))
            return L"An arrest is already in progress.";
        leaveStopHold(p);suspect=p; officer=me; stage=Custody::Stopped;
    }
    if(!exists(suspect)) { reset(); return L"No subject. Issue a freeze order first."; }
    if(action==Action::Release) {
        const bool restrained=hasCustodyRestraint(suspect);
        release();
        if(restrained)queueUnitEvent(UnitEvent::Uncuff);
        return L"Subject released.";
    }
    if(action==Action::Cuff) {
        if(stage!=Custody::Fled && stage!=Custody::Stopped) return L"Subject already in custody or arrest in progress.";
        // Selection above kept the current subject. Never arrest them for a press meant for someone else.
        const Ped wanted=aimed?target:aimTarget(me,2.5f,TargetUse::Cuff);
        if(wanted.valid() && wanted!=suspect)return L"Aim at the current subject, or order this person to freeze first.";
        if(!closeTo(me,suspect,2.5f) || !IS_PED_ON_FOOT(me) || !subjectOnGround(suspect)) return L"Stand beside a living subject outside a vehicle to cuff.";
        if(std::find(incidentPeds.begin(),incidentPeds.end(),suspect)!=incidentPeds.end()) {
            std::lock_guard<std::mutex> lock(gate);
            if(desired.accepted) currentIntake.assignment=desired.assignment;
        }
        const bool standing=canStandForArrest(suspect);
        if(detained(me) || arrestActive(me,suspect))return L"An arrest is already in progress.";
        // One roll per standing Cuff command. Never when injured, carried or in a vehicle.
        resistance.clear();
        if(standing && IS_PED_ON_FOOT(suspect) && !Escort::downReason(suspect) && !Escort::busy(suspect) &&
           resistance.roll(caughtWith(suspect)?20:0)){
            char line[80];
            sprintf_s(line,"Custody / subject resists / breakout v%u",resistance.variant);
            fleetSample(line);
        }
        const bool scriptedHands=CustodyClips::isHands(custodyClips.dict) &&
            custodyClips.subject==suspect && custodyClips.second!=0;
        custodyClips.release();
        arrestObserved=false;retryArrestAt=0;
        if(freezeOwnsTasks || surrenderMask){
            bool held=freezeOwnsTasks;
            for(size_t i=0;i<incidentPeds.size();++i)
                if(suspect==incidentPeds[i] && (surrenderMask&(1u<<i)))held=true;
            if(held)Surrender::retain(suspect,false);
        }
        if(!standing) {
            stage=Custody::Arresting; cuffAfter=GetTickCount64(); deadline=cuffAfter+9000;
            cuffApplied=true;
            vh::invoke<void>(0x69182E8B867EFC85ull,suspect);
            return L"Cuffing downed subject. Waiting for confirmation.";
        }
        // The paired arrest takes over from the current pose or foot chase.
        noteScenario(suspect,"before arrest");
        passengerEvents(suspect,true);
        freezeOwnsTasks=true;
        const auto now=GetTickCount64();
        stage=Custody::Arresting; cuffApplied=false;
        if(((!scriptedHands && compliance.confirmed) || taskRunning(suspect,97)) && vh::runtime.exists(Surrender::duration)){
            vh::invoke<void>(Surrender::duration,suspect,0);
            // Don't dispatch both the pose exit and paired entry on the same frame.
            lowerHandsUntil=now+350;
            fleetSample("Custody / waiting for hands-down transition");
        }else if(scriptedHands){
            // Let STOP_ANIM_TASK blend out before handing control to the arrest.
            // In the first Test 27 run the civilian resumed ambient walking
            // before the next check, dropping the foot bit at a 1.15 m gap.
            if(vh::runtime.exists(0x126CE6A66E641EC1ull) && Surrender::available(suspect,true))
                vh::invoke<void>(0x126CE6A66E641EC1ull,suspect,7000);
            lowerHandsUntil=now+125;
            fleetSample("Custody / waiting for scripted surrender exit");
        }else requestArrest(me,suspect,now);
        return L"Arrest task started. Waiting for cuffs.";
    }
    if(stage==Custody::Arresting)return L"Wait for the arrest to finish.";
    if(action==Action::Search) {
        if((stage!=Custody::Stopped && !hasCustodyRestraint(suspect)) || IS_ENTITY_DEAD(suspect))
            return L"Stop the subject or confirm handcuffs before searching.";
        if(!IS_PED_ON_FOOT(me) || !closeTo(me,suspect,2.5f)) return L"Stand beside the subject on foot to search.";
        return L"Search found: "+searchPerson(suspect);
    }
    if(!hasCustodyRestraint(suspect)) return L"Wait for the game to confirm handcuffs.";
    if(custodyCarry.owns(suspect) || Escort::heldBy(me)==suspect ||
       (stage==Custody::Cuffed && action!=Action::Drag && Escort::busy(suspect)))
        return L"Wait for the subject to be put down.";
    if(transportEscort().person==suspect && (action==Action::Seat || action==Action::Drag))
        return L"Transport assigned. Leave the prisoner for the collecting officer.";
    if(action==Action::Drag) {
        if(stage==Custody::Seated) return L"Subject assigned to a passenger seat.";
        if(stage==Custody::Dragging) {
            endEscortOnFoot();
            return L"Escort ended.";
        }
        if(!IS_PED_ON_FOOT(me) || !subjectOnGround(suspect) || !closeTo(me,suspect,3.f)) return L"Stand beside the cuffed subject outside the vehicle.";
        if(Escort::downed(suspect))return L"Use the game's Pick up prompt for an injured subject.";
        if(!beginEscort(me)){
            if(Escort::heldBy(me).valid())return L"Put down the item in your hands before escorting.";
            if(grappled(suspect) || Escort::occupiedElsewhere(suspect) || Escort::carrierOf(suspect).valid())
                return L"Subject is attached or held. Wait for release.";
            if(Escort::stateOf(suspect))return L"Carry task is busy. Wait and retry.";
            return L"Escort unavailable. Wait for the arrest to finish and try again.";
        }
        return L"Walking escort requested.";
    }
    if(action==Action::Seat) {
        if(stage==Custody::Seated) return seatRetryDeadline?L"Securing the passenger seat.":takeOut(me);
        const bool escorted=stage==Custody::Dragging && playerEscort.active(me,suspect);
        if(escorted && (Escort::busy(suspect) || Escort::downed(suspect)))return L"Wait for the subject to be put down before seating.";
        if(!escorted && !closeTo(me,suspect,4.f)) return L"Bring the subject within reach of the passenger door.";
        if(escorted && !closeTo(me,suspect,3.f))return L"Wait for the prisoner beside the door.";
        const auto anchor=escorted?me:suspect;
        std::vector<Vehicle> candidates;
        Door choice=selectedDoor;
        if(!aimed) {
            candidates=transportCandidates(me,position(anchor),true);
            choice=nearestDoor(me,candidates);
        }
        if(!choice.car.valid()) {
            float nearest=7.f;
            bool nearbyCar=false;
            for(auto candidate:candidates) {
                if(candidate==reservedTransportCar() || !closeTo(anchor,candidate,nearest) ||
                   IS_ENTITY_DEAD(candidate) || GET_ENTITY_SPEED(candidate)>1.f) continue;
                nearbyCar=true;
                if(vh::invoke<uint64_t>(0x6DEF2C9A2589560Cull,candidate)==::fleet::policeBike) continue; // never a prisoner on a motorcycle
                const int seat=transportSeat(GET_VEHICLE_MAX_NUMBER_OF_PASSENGERS(candidate),
                    [&](int i){return IS_VEHICLE_SEAT_FREE(candidate,i)!=0 && !k9SeatReserved(candidate,i) &&
                        !heldPrisonerSeat(candidate,i);});
                if(seat<0) continue;
                nearest=distance(position(anchor),position(candidate));
                choice={candidate,seat};
            }
            if(!choice.car.valid()) return nearbyCar?L"No eligible passenger seat is free.":L"No stopped vehicle within 7 m of the escort.";
        }
        const auto car=choice.car;
        const int seat=choice.seat;
        if(!closeTo(anchor,car,7.f)) return L"No vehicle within 7 m of the escort.";
        if(k9SeatReserved(car,seat)) return L"That seat is taken by the K9. Choose another door.";
        if(heldPrisonerSeat(car,seat)) return L"That seat is held for another prisoner. Choose another door.";
        auto canContinue=[&]{return (!generation || sameShift(*generation)) && PLAYER_PED_ID()==me &&
            exists(me) && !IS_PED_DEAD_OR_DYING(me,FALSE) && hasCustodyRestraint(suspect);};
        auto failedPlacement=[&]() -> std::wstring {
            if(escorted && canContinue() && beginEscort(me)) return L"Passenger seat unavailable. Escort resumed.";
            return L"Passenger placement unconfirmed. Check the subject.";
        };
        // Only arms the hold. Success or a resumed escort clears it; after a failure monitor() applies it.
        if(stage==Custody::Dragging) { playerEscort.stop(); stage=Custody::Cuffed; cuffedHold=holdAfterSeat(suspect,GetTickCount64()); }
        if(escorted) {
            vh::runtime.wait(0);
            if(exists(suspect) && Escort::busy(suspect))return L"Subject is still being moved.";
            if(!canContinue() || !closeTo(me,car,7.f) || IS_ENTITY_DEAD(car) ||
               GET_ENTITY_SPEED(car)>1.f || !IS_VEHICLE_SEAT_FREE(car,seat) || k9SeatReserved(car,seat) ||
               heldPrisonerSeat(car,seat)) return failedPlacement();
        }
        SET_PED_INTO_VEHICLE(suspect,car,seat);
        for(int frame=0;frame<30 && exists(car) && exists(suspect);++frame) {
            if(GET_PED_IN_VEHICLE_SEAT(car,seat)==suspect) break;
            vh::runtime.wait(0);
        }
        if(!exists(car) || GET_PED_IN_VEHICLE_SEAT(car,seat)!=suspect) return failedPlacement();
        cuffedHold={};
        stage=Custody::Seated; transport=car; prisonerSeat=seat; seatRetryDeadline=0; nextSeatAttempt=0; seatIssued=false;
        seatDriver=GET_PED_IN_VEHICLE_SEAT(car,-1); seatReclaims=0; seatExit={};
        // 0.8.12:31:58: a street prisoner left as the driver got in, whatever hold they had. Callout
        // suspects, claimed since they were created, stayed. Claim them too; reset() lets go with custody.
        seatExit.claimed=custodyRetain(suspect);
        if(seatExit.claimed)releasedWithCustody=suspect;
        fleetSample(IS_ENTITY_A_MISSION_ENTITY(suspect)?"Custody / passenger claimed for the ride":"Custody / passenger not claimed for the ride");
        passengerEvents(suspect,true);
        TASK_PAUSE(suspect,INT_MAX);
        return seat==0?L"Subject seated in front passenger seat.":L"Subject seated in rear passenger seat.";
    }
    if(!closeTo(me,suspect,10.f) || distance(position(suspect),jailNear(position(me)))>12.f)
        return L"Bring the subject to the jail intake.";
    if(stage==Custody::Dragging) endEscortOnFoot(); // a refused booking must leave them held
    if(movedByOther(suspect)){
        char why[192];
        sprintf_s(why,"Custody / booking refused / carry %d attached %d grip %d state %d carrier %d / seated %d stage %d",
                  custodyCarry.owns(suspect),Escort::occupiedElsewhere(suspect),grappled(suspect),Escort::stateOf(suspect),
                  Escort::carrierOf(suspect).valid(),seatedPrisoner(suspect),int(stage));
        fleetSample(why);
        return L"Wait for the subject to be put down before booking.";
    }
    auto receipt=bookAtIntake(suspect,currentIntake,generation.value_or(0));
    if(exists(suspect)) return receipt;
    if(releasedWithCustody==suspect) releasedWithCustody={};
    reset();
    return receipt;
}
// Called only while this prisoner still reads in their own seat. R10 16:50:51-58: exits were acted on only
// once the seat was empty, and each cost a reclaim until the limit. While the game confirms an exit, put them
// back in the same seat, spaced and bounded per driver change; the hold follows once the exit reads over.
// Otherwise nothing is written, and a seat that does empty is checkSeat's reclaim.
void watchSeatExit(Ped person,Vehicle car,int seat,SeatExit& watch,ULONGLONG now) {
    const bool leaving=vh::runtime.exists(pedExitingTransport) && vh::invoke<bool>(pedExitingTransport,person,car);
    if(!leaving && !watch.since)return;
    const bool gripped=grappled(person) || Escort::carrierOf(person).valid();
    char line[128];
    if(!leaving){
        sprintf_s(line,"Custody / passenger exit over / still in seat after %llu ms / %u of %u placements used",
                  now-watch.since,watch.stops,maxExitStops);
        fleetSample(line);
        watch.since=watch.nextAt=0;watch.noted=false;
        if(!gripped){
            passengerEvents(person,true);
            TASK_PAUSE(person,INT_MAX);
        }
        return;
    }
    if(!watch.since){
        watch.since=now;watch.noted=false;
        fleetSample("Custody / passenger exit started / still in seat");
    }
    if(now<watch.nextAt)return;
    if(const char* why=!hasCustodyRestraint(person)?"not restrained":gripped?"grip or carrier":
                       k9SeatReserved(car,seat)?"K9 holds the seat":watch.stops>=maxExitStops?"placement limit":nullptr){
        if(!watch.noted){
            sprintf_s(line,"Custody / passenger exit not stopped / %s",why);
            fleetSample(line);
        }
        watch.noted=true;
        return;
    }
    ++watch.stops;watch.nextAt=now+exitStopMs;
    sprintf_s(line,"Custody / passenger exit stop / placement %u of %u / %llu ms into exit",watch.stops,maxExitStops,now-watch.since);
    fleetSample(line);
    SET_PED_INTO_VEHICLE(person,car,seat);
}
// driver: who held the wheel at the last check. reclaims: seat reclaims this seating, charged on an
// episode's first actual seat write (never on a reserved seat the passenger returns to by itself).
// retryUntil/retryAt/issued: the open episode (taskRetry), kept with the prisoner across set-aside.
void checkSeat(Ped person,Vehicle& car,int& seat,ULONGLONG& retryUntil,ULONGLONG& retryAt,bool& issued,Ped& driver,unsigned& reclaims,SeatExit& watch) {
    const bool usable=exists(car) && !IS_ENTITY_DEAD(car);
    const Ped occupant=usable?GET_PED_IN_VEHICLE_SEAT(car,seat):Ped{};
    char line[120];
    if(occupant==person) {
        const Ped wheel=GET_PED_IN_VEHICLE_SEAT(car,-1);
        const bool renew=retryUntil || wheel!=driver;
        const auto now=GetTickCount64();
        if(wheel!=driver)watch.stops=0;
        if(retryUntil){
            watch.nextAt=now+exitStopMs; // the old exit may still read for a moment after the reclaim
            if(issued)sprintf_s(line,"Custody / passenger seat reclaimed / %u of %u",reclaims,maxSeatReclaims);
            else sprintf_s(line,"Custody / passenger back in seat / no write / %u of %u used",reclaims,maxSeatReclaims);
            fleetSample(line);
        }else if(wheel!=driver)
            fleetSample(wheel.valid()?"Custody / passenger hold renewed / driver entered":"Custody / passenger hold renewed / driver left");
        // Entering or leaving the driver seat can end the passenger's idle task.
        // Renew the hold once per change or return, before the stock exit reaction starts.
        if(renew){
            taskRetry::close(retryUntil,retryAt,issued);driver=wheel;
            passengerEvents(person,true);
            TASK_PAUSE(person,INT_MAX);
        }
        watchSeatExit(person,car,seat,watch,now);
        return;
    }
    // Log the exit that led to this loss once, then close it.
    auto noteExit=[&]{
        if(!watch.since)return false;
        sprintf_s(line,"Custody / seat loss after exit read / %llu ms / %u of %u placements used",
                  GetTickCount64()-watch.since,watch.stops,maxExitStops);
        fleetSample(line);
        watch.since=watch.nextAt=0;watch.noted=false;
        return true;
    };
    // Reclaim only their own free seat, a bounded number of times per seating.
    const char* lost="seat taken";
    if(!usable)lost="vehicle unavailable";
    else if(!occupant.valid()){
        const auto now=GetTickCount64();
        const auto currentCar=GET_VEHICLE_PED_IS_USING(person,FALSE);
        if(!closeTo(person,car,6.f))lost="out of reach";
        else if(!hasCustodyRestraint(person))lost="not restrained";
        else if(currentCar.valid() && currentCar!=car)lost="in another vehicle";
        else{
            // A K9 placed on the cushion leaves the seat natively free: never reclaim into it.
            const bool seatFree=IS_VEHICLE_SEAT_FREE(car,seat) && !k9SeatReserved(car,seat);
            if(taskRetry::open(retryUntil,retryAt,issued,now)){
                if(!noteExit())fleetSample(vh::runtime.exists(pedExitingTransport)?"Custody / seat loss without exit read":
                                                                                  "Custody / seat loss / exit read unavailable");
                sprintf_s(line,"Custody / passenger left seat / %s / %u of %u used",seatFree?"seat free":"seat reserved",
                          reclaims,maxSeatReclaims);
                fleetSample(line);
            }
            switch(taskRetry::step(now,retryUntil,retryAt,issued,seatFree,reclaims<maxSeatReclaims)){
                case taskRetry::Step::Wait:return;
                case taskRetry::Step::Write:
                    if(taskRetry::wrote(now,retryAt,issued)){
                        ++reclaims;
                        sprintf_s(line,"Custody / passenger seat write / reclaim %u of %u",reclaims,maxSeatReclaims);
                        fleetSample(line);
                    }
                    SET_PED_INTO_VEHICLE(person,car,seat);
                    return;
                case taskRetry::Step::Exhausted:lost="reclaim limit";break;
                case taskRetry::Step::Expired:lost=issued?"reclaim timed out":"reclaim timed out / seat stayed reserved";break;
            }
        }
    }
    noteExit();
    sprintf_s(line,"Custody / passenger seat lost / %s",lost);
    fleetSample(line);
    if(watch.claimed){
        (person==suspect?releasedWithCustody:waitingFor(person)->scene)={};
        custodyRelease(person,watch.claimed);
    }
    driver={};reclaims=0;watch={};
    passengerEvents(person,false);
    car={};seat=-2;taskRetry::close(retryUntil,retryAt,issued);
    CLEAR_PED_TASKS(person,TRUE,FALSE);
    report(L"Passenger seat lost. Check the subject before continuing transport.");
}
void monitorWaiting(Ped me,ULONGLONG now){
    for(auto i=waitingPrisoners.begin();i!=waitingPrisoners.end();){
        auto& prior=*i;
        const auto p=prior.person;
        if(!exists(p) || IS_ENTITY_DEAD(p)){
            prior.prop.clear(p);
            if(prior.scene.valid() && exists(prior.scene))vh::invoke<void>(0xE9D4698BB68E2D07ull,&prior.scene);
            i=waitingPrisoners.erase(i);
            continue;
        }
        prior.prop.update(p,now,prior.car.valid() && !IS_PED_ON_FOOT(p));
        if(prior.car.valid()){
            checkSeat(p,prior.car,prior.seat,prior.deadlineAt,prior.retryAt,prior.issued,prior.driver,prior.reclaims,prior.exit);
            if(!prior.car.valid())prior.hold=holdAfterSeat(p,now);
        }else{
            const bool medical=underTreatment(p);
            const auto result=prior.carry.update(me,p,now,prior.flag,!medical);
            if(result==CustodyCarry::Result::Wait)prior.hold={};
            else if(result==CustodyCarry::Result::Failed)report(L"Could not verify a prisoner's cuffs after put-down.");
            else if(!medical && (prior.hold.check || result==CustodyCarry::Result::Restored))
                maintainCuffedHold(p,prior.hold,prior.carry,now);
        }
        ++i;
    }
    if(stage==Custody::None && !waitingPrisoners.empty())selectPrisoner(waitingPrisoners.front().person,me);
}
void releaseAll(){
    monitorOtherStops({},GetTickCount64());
    if(stage!=Custody::None)release();
    while(!waitingPrisoners.empty()){
        if(selectPrisoner(waitingPrisoners.back().person,waitingPrisoners.back().owner))release();
        else {
            auto& prior=waitingPrisoners.back();
            prior.prop.clear(prior.person);
            if(prior.scene.valid() && exists(prior.scene))vh::invoke<void>(0xE9D4698BB68E2D07ull,&prior.scene);
            waitingPrisoners.pop_back();
        }
    }
}
// The breakout ended. Free our clips, input guard and claim, never cuff.
// Broke free (both roles played): end Freeze, hands up and holds, run, and let
// go so the officer can Freeze or cuff again. Otherwise stay targetable for Cuff.
// finished: false for a tackle breakout that broke free but whose pair ended early (Test 10 13:16:08
// logged "completed" with the officer's clip gone); the outcome (flight, no cuffs) is unchanged.
void endResistance(Ped me,bool finished=true){
    const bool escaped=resistance.escaped;
    const unsigned variant=resistance.variant;
    custodyClips.release();arrestRole.restore();resistance.clear();
    lowerHandsUntil=settleUntil=0;retryArrestAt=0;reportedSignals=0;
    freezeOwnsTasks=false;compliance={};cuffApplied=false;
    const Ped p=suspect;
    passengerEvents(p,false);
    // Our own scene actors run too. Another script's actor keeps its own AI.
    const bool ours=isIncidentPed(p);
    const bool foreign=exists(p) && IS_ENTITY_A_MISSION_ENTITY(p) && !ours;
    const bool able=exists(p) && !IS_ENTITY_DEAD(p) && !IS_PED_DEAD_OR_DYING(p,FALSE) &&
        Escort::outsideVehicle(p) && !Escort::busy(p);
    const bool flight=escaped && able && !foreign;
    if(escaped && able && !foreign){
        Surrender::retain(p,false);
        CLEAR_PED_TASKS(p,TRUE,FALSE); // Hands up, timed hold and any scenario.
        TASK_FLEE_PED(p,me,18,0);
    }
    if(escaped){
        // The scene must not order a new surrender on its own; the officer may.
        for(size_t i=0;i<incidentPeds.size();++i)if(incidentPeds[i]==p){releasedFromStop[i]=true;brokeFree[i]=true;}
    }
    char line[176];
    sprintf_s(line,"Custody / resistance ended / breakout v%u / %s / flight %s / scene actor %d / no cuffs",variant,
        escaped?(finished?"completed":"broke free, pair interrupted"):"interrupted or unavailable",flight?"ordered":escaped?"own AI":"none",int(ours));
    fleetSample(line);
    if(escaped)reset();
    else stage=Custody::Fled; // Cuff stays available within reach; resets beyond 120 m.
    report(escaped?L"Subject broke free. Pursue and cuff again.":L"Subject resisted. Arrest interrupted. Try again.");
}
// A tackle that ended without cuffs or an escape: free our hold, keep the
// subject targetable (no flight order, no restraint, no custody event).
void endTackle(){
    tackle.release();resistance.clear();
    lowerHandsUntil=settleUntil=0;retryArrestAt=0;cuffApplied=false;cuffFlagSet=false;freezeOwnsTasks=false;
    passengerEvents(suspect,false);
    stage=Custody::Fled;
    char line[96];
    sprintf_s(line,"Custody / running tackle ended / %s / no cuffs",tackle.reason);
    fleetSample(line);
    report(L"Tackle unavailable or interrupted. No cuffs applied.");
}
// The officer's controls wait for the arrest only beside the suspect; the retry needs the same 2.5 m.
bool arrestPreparing(Ped me) {
    return officer==me && !cuffApplied && !arrestObserved && (lowerHandsUntil || retryArrestAt) && closeTo(me,suspect,2.5f);
}
void monitor(Ped me) {
    if(!waitingPrisoners.empty()){
        if(me!=waitingPrisoners.front().owner || !exists(me) || IS_PED_DEAD_OR_DYING(me,FALSE)){releaseAll();return;}
        monitorWaiting(me,GetTickCount64());
    }
    if(!otherStops.empty())monitorOtherStops(me,GetTickCount64());
    if(stage==Custody::None) return;
    if(me!=officer || !exists(me) || IS_PED_DEAD_OR_DYING(me,FALSE) || !exists(suspect) || IS_ENTITY_DEAD(suspect)) {
        // Test 14 14:57:56: the subject vanished after placement and this release
        // was silent. Record it; never restore a missing person.
        if(stage==Custody::Arresting && me==officer && exists(me) && !exists(suspect)){
            char line[176];
            sprintf_s(line,"Custody / subject lost during arrest / pair %d placements %u playing %d retained %d",
                      int(custodyClips.dict==CustodyClips::pair),custodyClips.placementCount,
                      int(custodyClips.first!=0),int(custodyClips.retainedSubject));
            fleetSample(line);
        }
        release(); return;
    }
    cuffProp.update(suspect,GetTickCount64(),stage==Custody::Seated && !IS_PED_ON_FOOT(suspect));
    if(stage==Custody::Seated) {
        checkSeat(suspect,transport,prisonerSeat,seatRetryDeadline,nextSeatAttempt,seatIssued,seatDriver,seatReclaims,seatExit);
        if(!transport.valid()){stage=Custody::Cuffed;cuffedHold=holdAfterSeat(suspect,GetTickCount64());}
        return;
    }
    if(stage==Custody::Cuffed || stage==Custody::Dragging){
        const auto now=GetTickCount64();
        // Test 29B: dispatch can take 120 s, longer than the 90 s stand task.
        // Keep renewing it until the guard actually takes over locomotion.
        const bool available=stage==Custody::Cuffed && !underTreatment(suspect) &&
            transportEscort().person!=suspect;
        const auto carry=custodyCarry.update(me,suspect,now,cuffFlagSet,available && pickupSubject!=suspect);
        if(carry==CustodyCarry::Result::Wait){
            // The game has replaced the follow. Do not cancel or restart
            // any actor's tasks during native pickup or set-down.
            playerEscort.forget();cuffedHold={};stage=Custody::Cuffed;
            return;
        }
        if(carry==CustodyCarry::Result::Failed)
            report(L"Subject retained. Could not verify cuffs after put-down.");
        if(available && (cuffedHold.check || carry==CustodyCarry::Result::Restored))
            holdCuffedSubject(now);
    }
    if(stage==Custody::Stopped && freezeOwnsTasks){
        compliance.update(suspect,me,GetTickCount64());
        if(compliance.lostTarget){
            // Give up only our hold. release() would also clear ambient tasks
            // and potentially undo another officer's newly applied cuffs.
            Surrender::retain(suspect,false);
            passengerEvents(suspect,false);
            reset();
            report(L"Freeze ended. Subject unavailable.");
            return;
        }
    }
    if(stage==Custody::Arresting) {
        const auto now=GetTickCount64();
        const bool held=grappled(suspect);
        // Test 9 (02:11:36): this cancel ended a prone cuff with no reason logged. Same reads, same
        // order; the line names the one that fired, before reset() clears the tackle's trace.
        if(const char* guardWhy=detained(me)?"officer being arrested":grappled(me)?"officer grappled":
                                held && foreignGrip(suspect,me)?"subject held by another":nullptr){
            char tackleTrace[224],guardLine[400];
            tackleTrace[0]=0;
            if(tackle.step!=Tackle::Step::None)tackle.traceText(tackleTrace,sizeof(tackleTrace),now);
            _snprintf_s(guardLine,sizeof(guardLine),_TRUNCATE,"Custody / arrest guard / %s / tackle step %u / grappler %s / ems %d%s",
                        guardWhy,static_cast<unsigned>(tackle.step),Tackle::grappler(suspect,me),
                        int(exists(suspect) && underTreatment(suspect)),tackleTrace);
            fleetSample(guardLine);
            passengerEvents(suspect,false);
            reset();report(L"Arrest cancelled. Another interaction took priority.");return;
        }
        if(lowerHandsUntil){
            if(now<lowerHandsUntil)return;
            if(!closeTo(me,suspect,2.5f) || !IS_PED_ON_FOOT(me) || !Surrender::available(suspect,true) ||
               arrestActive(me,suspect) || IS_PED_CUFFED(suspect)){
                passengerEvents(suspect,false);
                reset();report(L"Arrest cancelled. Check the subject and try again.");return;
            }
            // In Test 23 the paired retry failed after hands up.
            // Yield one transition after clearing a lingering surrender,
            // without cancelling an arrest or a third party's grip.
            if(!settleUntil && taskRunning(suspect,97) && !Escort::busy(suspect)){
                CLEAR_PED_TASKS(suspect,TRUE,FALSE);
                lowerHandsUntil=settleUntil=now+450;
                fleetSample("Custody / clearing lingering surrender before arrest");
                return;
            }
            requestArrest(me,suspect,now);
            return;
        }
        // Running tackle and prone cuff own this attempt until they end.
        if(tackle.step!=Tackle::Step::None){
            switch(tackle.advance(me,suspect,now)){
            case Tackle::Result::Running:return;
            case Tackle::Result::Cuffed:
                // Once, after the full prone cuff: the same apply, flag and confirmation as the fallback.
                cuffApplied=true;cuffAfter=now;deadline=now+3000;
                vh::invoke<void>(0x69182E8B867EFC85ull,suspect);
                // The tackle just released its event block. Keep it, as a standing arrest does, until the
                // standing hold takes over; release() undoes it through freezeOwnsTasks.
                freezeOwnsTasks=true;passengerEvents(suspect,true);
                cuffedHold={now+900,0,position(suspect),false,true};
                fleetSample("Custody / running tackle cuff applied once");
                return;
            case Tackle::Result::Escaped:
                resistance.variant=4;resistance.escaped=true;endResistance(me,!strcmp(tackle.reason,"breakout completed"));return;
            case Tackle::Result::Failed:endTackle();return;
            }
        }
        // Resisting: only the breakout pair runs. No native arrest, retry or direct cuffs.
        if(resistance.variant){
            if(custodyClips.advanceArrest(me,suspect,now))return;
            endResistance(me);return;
        }
        const bool playing=!cuffApplied && observedArrest(me,suspect,held);
        if(playing && !arrestObserved){
            custodyClips.release();
            arrestObserved=true;
            // Long entries and their second part span up to 8.1 s in the library.
            // Protect brief task gaps without extending an entirely idle request.
            cuffAfter=(std::max)(cuffAfter,now+8300);
            if(now<deadline)deadline=(std::max)(deadline,cuffAfter+3000);
            fleetSample("Custody / native arrest activity detected");
        }
        // The cuff flag may arrive while the paired task is still positioning
        // the actors. Keep the escort/seat actions locked through the handoff.
        if(playing && now>=deadline){
            if(held){
                passengerEvents(suspect,false); reset();
                report(L"Native interaction still active. Handoff cancelled.");return;
            }
            if(IS_PED_CUFFED(suspect)){
                // Stop only the officer's stalled approach. Preserve confirmed cuffs.
                CLEAR_PED_TASKS(me,TRUE,FALSE);
                arrestRole.restore();
                stage=Custody::Cuffed;
                cuffProp.issue(suspect,now);
                fleetSample("Custody / stalled arrest ended with confirmed cuffs");
                queueUnitEvent(UnitEvent::Custody);
                report(L"Handcuffs confirmed.");return;
            }
            release(true);report(L"Arrest timed out. No handoff made.");return;
        }
        if(playing) {
            settleUntil=now+350;
            cuffAfter=(std::max)(cuffAfter,settleUntil);
            return;
        }
        if(!cuffApplied && now<settleUntil && now<deadline)return;
        if(IS_PED_CUFFED(suspect)) {
            custodyClips.release();
            arrestRole.restore();
            stage=Custody::Cuffed;
            holdCuffedSubject(now);
            cuffProp.issue(suspect,now);
            fleetSample(cuffApplied?"Custody / cuffs confirmed via fallback":
                arrestObserved?"Custody / cuffs confirmed after arrest task":"Custody / cuffs confirmed without observed arrest");
            queueUnitEvent(UnitEvent::Custody);
            report(L"Handcuffs confirmed.");
        }
        else if(now>=deadline) {
            release(true); report(L"Game did not confirm cuffs. Target the subject again to retry.");
        } else if(!cuffApplied && !arrestObserved && custodyClips.advanceArrest(me,suspect,now)){
            return;
        }
        else if(!cuffApplied && !arrestObserved && retryArrestAt && now>=retryArrestAt &&
                now<cuffAfter && closeTo(me,suspect,2.5f) && IS_PED_ON_FOOT(me) && canStandForArrest(suspect)){
            // 3401d520:02c6d5..02c7bf skips both commands for task 106
            // status 0/1. This guard alone is no evidence of an arrest.
            if(taskRunning(suspect,106)){
                // Preserve the one retry across a brief intimidation task,
                // without extending the scripted pair or cuffing deadline.
                retryArrestAt=now+200<cuffAfter?now+200:0;
                fleetSample("Custody / deferred arrest retry / target task 106 active");
                return;
            }
            if(!arrestAligned && vh::runtime.exists(0xEEACAC53A52DC2BFull)){
                // Reposition only after the first request was ignored. A late
                // native grip or arrest takes priority on the next monitor tick.
                arrestAligned=true;
                TASK_TURN_PED_TO_FACE_ENTITY(me,suspect,650,0.f,0.f,0.f);
                retryArrestAt=now+700;
                fleetSample("Custody / facing subject for arrest retry");
                return;
            }
            retryArrestAt=0;
            retryPairedArrest(me,suspect);
            fleetSample("Custody / paired arrest never started / retry once");
        }
        // A completed prone cuff already gave the officer their controls back: walking off, or into a car,
        // must not cancel its one confirmation retry.
        else if(now<cuffAfter || !subjectOnGround(suspect) ||
                (!(cuffApplied && cuffedHold.fromFloor) && (!closeTo(me,suspect,2.5f) || !IS_PED_ON_FOOT(me)))) return;
        else if(!cuffApplied) {
            if(taskRunning(suspect,106))return;
            custodyClips.release();
            arrestRole.restore();
            fleetSample("Custody / inactive arrest / direct cuff fallback");
            cuffApplied=true;
            cuffAfter=now;
            vh::invoke<void>(0x69182E8B867EFC85ull,suspect);
        } else if(!cuffFlagSet && now>=cuffAfter+500) {
            vh::invoke<void>(0x2A9ABD0520E5074Aull,suspect,TRUE,FALSE);
            cuffFlagSet=true;
        }
    } else if(stage==Custody::Fled && !closeTo(me,suspect,120.f)) { reset(); report(L"Subject escaped."); }
    else if(stage==Custody::Dragging && !playerEscort.tick(GetTickCount64())){
        endEscortOnFoot();
        report(L"Escort interrupted. Return to the cuffed subject.");
    }
}
#include "patrol/locker-visual.inc"
#include "patrol/gear-visual.inc"
std::wstring issue(Ped me,unsigned item) {
    // Before any grant or equip: a weapon put in hand now would break the cuff or tackle pair.
    if(playerClaimed(me)) return L"Finish the arrest or escort first, then request this item.";
    if(!IS_WEAPON_VALID(item)) return L"Equipment unavailable for this game build.";
    bool needsAmmo=item!=0x304358ed && item!=0xeba4bbde;
    uint64_t capacity=0;
    if(needsAmmo) GET_MAX_AMMO(me,reinterpret_cast<Any>(&capacity),item);
    unsigned initial=capacity<=INT_MAX?static_cast<unsigned>(capacity):0;
    auto owns=[&]{return HAS_PED_GOT_WEAPON(me,item,0,FALSE)!=0;};
    if(!owns()) {
        if(!gps::queueWeapon(me,item,initial)) return L"Inventory refused this item. Check carry capacity.";
        auto until=GetTickCount64()+3000;
        while(GetTickCount64()<until && PLAYER_PED_ID()==me && !owns()) vh::runtime.wait(0);
        if(PLAYER_PED_ID()!=me || !owns()) return L"Inventory did not confirm issue.";
    }
    vh::invoke<void>(0xAB6883F352096D4Dull,me,item,TRUE,0,FALSE,FALSE,0);
    lockerVisual.issued(me,item,GetTickCount64());
    if(needsAmmo) {
        auto ammo=GET_PED_AMMO_TYPE_FROM_WEAPON(me,item);
        capacity=0;
        GET_MAX_AMMO(me,reinterpret_cast<Any>(&capacity),item);
        if(!ammo || capacity==0 || capacity>INT_MAX) return L"Item issued. Ammo capacity unavailable.";
        int maxAmmo=static_cast<int>(capacity);
        SET_PED_AMMO_BY_TYPE(me,ammo,maxAmmo,0);
        if(GET_PED_AMMO_BY_TYPE(me,ammo)<maxAmmo) return L"Item issued. Ammo refill unconfirmed.";
    }
    return needsAmmo?L"Item issued. Reserve ammo full.":L"Item issued.";
}
// Locker models are separate, mod-owned peds. Keep the story ped available for return.
Ped storyPed{},uniformPed{};
unsigned storyRecord=0;
constexpr uint64_t readVisible=0x805BFB3500369134ull, collisionOff=0xF0BA562555D0522Cull,
    frozen=0xA848BFF0F7C2B682ull, setCollision=0xF6BAC47309907DF6ull, freezePosition=0x294E68AB82610485ull;
struct StoryState { bool visible,collision,frozen; };
std::optional<StoryState> parkedStory;
constexpr uint64_t changePed=0x0AB768C90340657Cull, visible=0x37B27ED0E86B4B03ull,
    removePed=0x066C9A3A33F10EBFull, modelOf=0x6DEF2C9A2589560Cull;
bool controlPed(Ped ped) {
    vh::invoke<void>(changePed,vh::invoke<int>(0x26A8372BB81C7A4Full),ped,TRUE,FALSE,FALSE);
    for(int i=0;i<30 && PLAYER_PED_ID()!=ped;++i) vh::runtime.wait(50);
    return PLAYER_PED_ID()==ped;
}
void applyStoryState(Ped ped,StoryState state) {
    vh::invoke<void>(visible,ped,state.visible);
    vh::invoke<void>(setCollision,ped,state.collision,state.collision,FALSE);
    vh::invoke<void>(freezePosition,ped,state.frozen);
}
void discardUniform(Ped ped) {
    if(exists(ped) && ped!=PLAYER_PED_ID() && ped!=storyPed) vh::invoke<void>(removePed,&ped);
}
Ped persistentPed(unsigned record) {
    auto handle=vh::invoke<Entity>(0x9A7C26AEB0891C98ull,record);
    return handle.valid()?vh::invoke<Ped>(0x9351E011CE38F58Eull,handle):Ped{};
}
std::wstring restoreStory();
#include "patrol/jason-locker.inc"
// The current player wears a locker uniform: Jason/Lucia dressed in place, or one of the police models
// (a different ped handle). Never the parked story ped, which is not the player while uniformed.
bool wearsLockerUniform(Ped me) {
    return me.valid() && ((jasonLocker.owner.valid() && jasonLocker.owner==me) || (uniformPed.valid() && uniformPed==me));
}
std::wstring restoreStory() {
    if(jasonLocker.owner.valid()) return restoreLocker(wardrobe);
    if(!uniformPed.valid()) return L"Already in your story character.";
    auto player=PLAYER_PED_ID();
    if(!exists(player)) return L"Waiting for the player to restore the uniform.";
    if(player==uniformPed) {
        if(!exists(storyPed) && storyRecord) storyPed=persistentPed(storyRecord);
        if(!exists(storyPed)) return L"Story character unavailable. Retry restoration.";
        Vector3 pos=position(player);
        auto car=GET_VEHICLE_PED_IS_USING(player,FALSE);
        int seat=-2;
        if(exists(car)) {
            int count=GET_VEHICLE_MAX_NUMBER_OF_PASSENGERS(car);
            for(int i=-1;i<count && i<32;++i) if(GET_PED_IN_VEHICLE_SEAT(car,i)==player){seat=i;break;}
        }
        // Restore physics BEFORE handing over input. Kerosene's restoreOriginalImpl
        // also wakes the parked story actor before CHANGE_PLAYER_PED.
        if(parkedStory)applyStoryState(storyPed,*parkedStory);
        if(!controlPed(storyPed)) {
            if(parkedStory && exists(storyPed) && PLAYER_PED_ID()==uniformPed)
                applyStoryState(storyPed,{false,false,true});
            return L"Story character switch unconfirmed. Retry.";
        }
        discardUniform(uniformPed);
        if(seat>=-1 && exists(car) && IS_VEHICLE_SEAT_FREE(car,seat)) SET_PED_INTO_VEHICLE(storyPed,car,seat);
        else vh::invoke<void>(0x53E25C7ADC65CCAEull,storyPed,pos,TRUE,TRUE,FALSE,0.f);
    } else discardUniform(uniformPed);
    if(parkedStory && exists(storyPed)){
        applyStoryState(storyPed,*parkedStory);
        if(PLAYER_PED_ID()==storyPed){
            vh::runtime.wait(0);
            if(exists(storyPed) && PLAYER_PED_ID()==storyPed){
                const bool stuck=!parkedStory->frozen && vh::invoke<bool>(frozen,storyPed);
                const bool ghost=parkedStory->collision && vh::invoke<bool>(collisionOff,storyPed);
                if(stuck || ghost)applyStoryState(storyPed,*parkedStory);
                fleetSample(stuck || ghost?"Locker / story physics drift / reapplied saved state":
                                           "Locker / story freeze and collision checked after switch");
            }
        }
    }
    parkedStory.reset();
    uniformPed={}; storyPed={}; storyRecord=0;
    return L"Story character restored.";
}
void addOptions(std::vector<Entry>& rows,unsigned dept){
    if(ridersOf(dept))rows.push_back({L"Motorcycle uniform",BikeUniform});
    rows.push_back({L"Change hat",HatOption});
    if(uniformExtras(dept,true).shirts.size()>1 || uniformExtras(dept,false).shirts.size()>1)rows.push_back({L"Change shirt",ShirtOption});
    if(uniformExtras(dept,true).vest)rows.push_back({L"Vest on / off",VestOption});
}
std::wstring wear(Ped me,uint64_t model) {
    if(!model) {
        // Leaving a police model changes the player ped, and monitor() then frees whoever the old one held.
        if(uniformPed.valid() && (!waitingPrisoners.empty() || (stage!=Custody::None && stage!=Custody::Fled)))
            return L"Finish the stop or arrest before restoring your character.";
        return restoreStory();
    }
    if(!IS_PED_ON_FOOT(me) || stage!=Custody::None) return L"Finish the stop and stand at the locker on foot.";
    for(auto id:{changePed,visible,removePed,modelOf,readVisible,collisionOff,frozen,setCollision,freezePosition,0x26A8372BB81C7A4Full,0x292E82253C0F6216ull,
                 0x9A7C26AEB0891C98ull,0x9351E011CE38F58Eull,0x53E25C7ADC65CCAEull})
        if(!vh::runtime.exists(id)) return L"Police model switching unavailable in this build.";
    if(model==jasonChoice)return dressJason(me,wardrobe);
    if(model==luciaChoice)return dressLucia(me,wardrobe);
    if(model==BikeUniform)return dressRider(me,wardrobe);
    if(model==HatOption || model==ShirtOption || model==VestOption)return fitOption(me,wardrobe,model);
    if(!vh::runtime.spawnPed || !vh::invoke<bool>(0x292E82253C0F6216ull,model)) return L"Police model unavailable in this build.";
    // The player changed character since the last police model. Release that one first, or its
    // parked actor would be kept as this player's story character.
    if(uniformPed.valid() && me!=uniformPed)restoreStory();
    if(PLAYER_PED_ID()!=me)return L"Character changed. Retry at the locker.";
    if(vh::invoke<uint64_t>(modelOf,me)==model) return L"Already wearing this police model.";
    unsigned record=storyRecord;
    if(!uniformPed.valid()) {
        for(unsigned id:{0x072b3ff4u,0xd058819fu}) if(persistentPed(id)==me){record=id;break;}
        if(!record) return L"Wait for Jason or Lucia in free roam before changing uniform.";
    }
    Ped next{};
    auto pos=GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(me,{0,1.f,0,0});
    if(!vh::runtime.spawnPed(model,pos,GET_ENTITY_HEADING(me),&next) || !exists(next)) return L"Police model could not load.";
    // A dressed story character keeps the uniform until there is a police model to switch to.
    if(jasonLocker.owner.valid() && !jasonLocker.restore(wardrobe)) {
        discardUniform(next);
        return L"Restore "+JasonLocker::label(jasonLocker.who)+L"'s outfit before switching.";
    }
    vh::invoke<void>(visible,next,TRUE);
    const bool first=!uniformPed.valid();
    StoryState before{};
    if(first) before={vh::invoke<bool>(readVisible,me)!=FALSE,vh::invoke<bool>(collisionOff,me)==FALSE,vh::invoke<bool>(frozen,me)!=FALSE};
    if(PLAYER_PED_ID()!=me || !controlPed(next)) {discardUniform(next);return L"Game declined the police model switch.";}
    if(first) {
        storyPed=me; storyRecord=record; parkedStory=before;
        if(exists(storyPed)) applyStoryState(storyPed,{false,false,true});
    }
    else discardUniform(uniformPed);
    uniformPed=next;
    return L"Police model equipped.";
}
unsigned style(const char* text) {
    unsigned hash=0;
    for(;*text;++text) { hash+=static_cast<unsigned char>(tolower(*text)); hash+=hash<<10; hash^=hash>>6; }
    hash+=hash<<3; hash^=hash>>11; return hash+(hash<<15);
}
// 0.8.0 map. Setting a sprite resets the colour override (VISE game_ui.luau), so each sprite icon is tinted
// with its palette colour and scaled after it. Both natives are optional: a missing or refused call leaves the
// parent style's own look, is not retried, and is noted once per native and cause.
constexpr Hash colorWhite=0x41DD2EAFu; // COLOR_WHITE
// Palette (k-blip-styles): color_friendly #5ECDFF, color_collectible #AA81DE, color_teal #22E8CD.
// The game refuses the tint, so the parent style's own colour is what shows: friendly (police blue) for the
// department, every station service and our own units, store (white) for the jail. The icon tells them apart.
// Never blip_style_location (default color_black #111111).
const Hash departmentStyle=style("blip_style_friendly");
constexpr Hash colorFriendly=0x318069ABu, colorTeal=0xE5F3941Eu;
constexpr float serviceScale=.8f, departmentScale=1.f;
bool blipColourNoted=false, blipScaleNoted=false; // native missing
bool blipColourRefusedNoted=false, blipScaleRefusedNoted=false; // native present, call returned false
void tintBlip(int id,Hash colour,float scale) {
    if(colour) {
        if(!vh::runtime.exists(MAP_BLIP_OVERRIDE_COLOUR_ID)) {
            if(!std::exchange(blipColourNoted,true)) fleetSample("Map / blip colour native missing; icons keep the style colour");
        } else if(!BLIP_OVERRIDE_COLOUR(id,TRUE,colour) && !std::exchange(blipColourRefusedNoted,true))
            fleetSample("Map / blip colour refused by game; icons keep the style colour");
    }
    if(scale>0) {
        if(!vh::runtime.exists(HUD_SET_BLIP_SCALE_ID)) {
            if(!std::exchange(blipScaleNoted,true)) fleetSample("Map / blip scale native missing; icons keep the style size");
        } else if(!SET_BLIP_SCALE(id,scale) && !std::exchange(blipScaleRefusedNoted,true))
            fleetSample("Map / blip scale refused by game; icons keep the style size");
    }
}
struct Marker {
    int id=0;
    std::string label;
    bool named=false;
    Vector3 markedAt{};
    // Sprite icons (services, vehicles): tinted (white unless given) and compact. Plain styles keep their colour.
    void update(const std::string& wanted,Vector3 p,const char* kind,bool ground=false,const char* sprite=nullptr,bool follow=false,
                Hash colour=colorWhite) {
        place(wanted,p,style(kind),sprite?style(sprite):0u,sprite?colour:0u,sprite?serviceScale:0.f,ground,follow);
    }
    void place(const std::string& wanted,Vector3 p,Hash kind,Hash sprite,Hash colour,float scale,bool ground=false,bool follow=false) {
        if(id && (!DOES_BLIP_EXIST(id) || wanted!=label || (follow && distance(markedAt,p)>4.f))) {
            if(DOES_BLIP_EXIST(id)) {
                uint64_t handle=static_cast<unsigned>(id);
                REMOVE_BLIP(reinterpret_cast<Any>(&handle));
                if(DOES_BLIP_EXIST(id)) return;
            }
            id=0;
        }
        if(!wanted.empty() && !id) {
            if(ground && gps::destinationHeight({p.x,p.y},p.z)!=gps::Result::Set) return;
            int made=BLIP_ADD_FOR_COORDS(kind,p);
            if(made && made!=-1 && DOES_BLIP_EXIST(made)) {
                id=made; label=wanted; named=false; markedAt=p;
                if(sprite) SET_BLIP_SPRITE(id,sprite,TRUE);
                if(colour || scale>0) tintBlip(id,colour,scale); // after the sprite, on every (re)creation
            }
        }
        if(id && !named && DOES_BLIP_EXIST(id)) named=gps::nameBlip(id,label.c_str());
    }
};
void updateStationMarker(Marker& marker,Site site,const char* label,const char* sprite=nullptr,Hash colour=colorWhite,
                         const char* kind="blip_style_mission") {
    const auto& location=sites[site];
    marker.update(location.set?label:"",{location.p.x,location.p.y,location.p.z,0},
        sprite?kind:"blip_style_location",false,sprite,true,colour); // follow: another department moves the point
}
// One blue law-shield department blip while away; the individual service icons once close. Sites within cluster
// metres of the anchor (motor pool, else locker, armory, workshop) group; relocated sites stay separate.
struct StationMap {
    static constexpr float cluster=60.f, reveal=90.f, regroup=110.f; // reveal/regroup: hysteresis
    static constexpr Vector3 keyLento{-2767.338f,-6233.175f,3.827f,0}; // shipped motor pool
    Marker department;
    bool close=false;
    static Vector3 at(int s) { const auto& p=sites[s].p; return {p.x,p.y,p.z,0}; }
    static float apart(Vector3 a,Vector3 b) { return std::hypot(a.x-b.x,a.y-b.y); }
    static int anchor() { for(int s:{MotorPool,Locker,Armory,Workshop}) if(sites[s].set) return s; return -1; }
    static bool grouped(int s,int a) { return a>=0 && sites[s].set && apart(at(s),at(a))<=cluster; }
    void update(bool located,Vector3 me,bool duty,bool prisoner,
                Marker& motorPool,Marker& workshop,Marker& locker,Marker& armory,Marker& jail,Marker& dutyPoint) {
        const int a=anchor();
        if(a>=0 && located) {
            const float d=apart(me,at(a));
            if(d<reveal) close=true; else if(d>regroup) close=false;
        }
        auto own=[&](int s){return close || !grouped(s,a);};
        // Duty, armory and locker can share one spot outside: one icon there, not a pile.
        const auto* spots=ownStation();
        const auto shared=[&](int s,int lead){return spots && sites[s].set && apart(at(s),at(lead))<1.f;};
        updateStationMarker(motorPool,MotorPool,own(MotorPool) && !shared(MotorPool,Armory)?"Police Motor Pool":"","blip_car",colorFriendly,"blip_style_friendly");
        updateStationMarker(workshop,Workshop,own(Workshop)?"Police Vehicle Workshop":"","blip_garage",colorFriendly,"blip_style_friendly");
        updateStationMarker(locker,Locker,own(Locker) && !shared(Locker,Armory)?"Police Locker":"","blip_ambient_wardrobe",colorFriendly,"blip_style_friendly");
        updateStationMarker(armory,Armory,own(Armory) && (duty || !shared(Armory,Duty))?shared(Locker,Armory)?"Police Armory and Locker":"Police Armory":"","blip_store_gun",colorFriendly,"blip_style_friendly");
        updateStationMarker(dutyPoint,Duty,!duty && own(Duty)?"Go on duty":"","blip_clock",colorFriendly,"blip_style_friendly");
        // On duty only. A prisoner in custody keeps the booking destination on the map; a separate jail shows anyway.
        // That is the closest one: another station's, or the state prison, which has a marker of its own.
        const auto intake=prisoner && located?jailNear(me):at(Jail);
        const bool ownJail=sites[Jail].set && apart(intake,at(Jail))<1.f;
        const bool jailShown=duty && (ownJail?prisoner || own(Jail):prisoner && located && apart(intake,statePrison)>=1.f);
        jail.place(jailShown?"Jail":"",intake,style("blip_style_store"),style("blip_lock"),colorWhite,serviceScale,false,true);
        // A clustered jail shown from afar would sit on the department icon: show just Jail until local.
        const bool jailStandsIn=jailShown && ownJail && !close && grouped(Jail,a);
        // A custom station elsewhere gets a neutral name.
        const auto& home=agency::current();
        const char* name=spots?surveyed(spots->blip)?home.station:"":
            a>=0 && apart(at(a),keyLento)<500.f?agency::list[agency::keyLento].station:"Police Department";
        department.place(a>=0 && !close && !jailStandsIn?name:"",a<0?Vector3{}:spots?spots->blip:at(a),departmentStyle,style("blip_law"),
                         colorFriendly,departmentScale,false,true);
    }
};
#include "patrol/gas-service.inc"
// The breakdown can use a parked ambient vehicle. Only its map marker belongs to the mod.
struct RoadsideSurvey {
    Marker blip;
    Vehicle tracked{};
    Vector3 previous{};
    bool eligibleCar(Vehicle car,Vehicle officerCar,Vector3 point) const {
        if(!exists(car) || car==officerCar || IS_ENTITY_A_MISSION_ENTITY(car)) return false;
        auto p=position(car);
        if(std::abs(p.z-point.z)>3.5f || distance(p,point)>22.f) return false;
        const int seats=GET_VEHICLE_MAX_NUMBER_OF_PASSENGERS(car);
        if(seats<0 || seats>64) return false;
        for(int seat=-1;seat<seats;++seat)
            if(!IS_VEHICLE_SEAT_FREE(car,seat)) return false;
        return true;
    }
    void update(const Dispatch& job,unsigned generation,Ped me) {
        const bool wanted=job.duty && job.accepted && job.incident=="KL-TOW";
        if(!wanted && !tracked.valid() && !blip.id) return;
        Vehicle candidate{};
        Vector3 here{},spot{};
        if(wanted && exists(me)) {
            here=position(me);
            const Vector3 forecourt{job.point.x,job.point.y,here.z,0};
            if(distance(here,forecourt)<=45.f) {
                const auto own=GET_VEHICLE_PED_IS_USING(me,TRUE);
                if(eligibleCar(tracked,own,forecourt)) candidate=tracked;
                else {
                    std::vector<Vehicle> vehicles;
                    readNearbyVehicles(me,vehicles);
                    float best=22.f;
                    for(auto other:vehicles)if(eligibleCar(other,own,forecourt)){
                        const float range=distance(position(other),forecourt);
                        if(range<best){best=range;candidate=other;}
                    }
                }
                if(candidate.valid()) spot=position(candidate);
            }
        }
        std::optional<TowInspection> reading;
        if(candidate.valid() && candidate==tracked && distance(spot,previous)<0.3f)
            reading=TowInspection{distance(here,spot),IS_PED_ON_FOOT(me)!=FALSE};
        tracked=candidate; previous=spot;
        blip.update(reading?"Possible breakdown":"",spot,"blip_style_objective",false,"blip_car",true);
        std::lock_guard<std::mutex> lock(gate);
        towShift=generation; towReading=reading;
    }
};
IncidentStatus activeStatus;
std::string statusId;
unsigned statusShift=0,statusAssignment=0;
constexpr float suspectSpawnRadius=100.f, sceneStreamingRadius=175.f;
Vector3 sceneAnchor(gps::Point xy,float fallbackZ) {
    float ground=0;
    return {xy.x,xy.y,gps::destinationHeight(xy,ground)==gps::Result::Set?ground:fallbackZ,0};
}
void requestSceneCollision(Vector3 at) {
    constexpr uint64_t request=0x9D5FCC36F5C8DF0Eull;
    if(vh::runtime.exists(request)) vh::invoke<void>(request,at);
}
void serviceTeleportGround() {
    auto requested=gps::landingStreamRequest();
    if(!requested) return;
    Vector3 probe{requested->x,requested->y,requested->z,0};
    requestSceneCollision(probe);
    constexpr uint64_t lookup=0x9CE61954D5D63565ull;
    if(!vh::runtime.exists(lookup)) return;
    // The title returns its ground and surface normal into aligned vector cells.
    alignas(16) float height[4]{},normal[4]{};
    probe.z=gps::landingProbeHeight(*requested);
    if(vh::invoke<bool>(lookup,probe,reinterpret_cast<Any>(height),reinterpret_cast<Any>(normal)))
        gps::confirmStreamFloor(*requested,height[0]);
}
struct CallScene {
    std::string incident;
    unsigned generation=0;
    bool placed=false;
    ULONGLONG nextAttempt=0,nextStream=0;
    std::wstring lastNotice;
    std::optional<Vector3> walked;
    Marker marker;
    void notice(const wchar_t* text) {
        if(lastNotice!=text) {lastNotice=text; report(text);}
    }
    void finish() {
        marker.update("",{},"blip_style_objective");
        if(contact.valid() && exists(contact)) {
            if(contact==pickupPassenger) { /* Transport owns the passenger. */ }
            else if(keepSceneSubject(contact)) { /* Release after the stop. */ }
            else {
                Ped departing=contact;
                vh::invoke<void>(0x066C9A3A33F10EBFull,&departing);
                if(exists(contact)) {
                    TASK_WANDER_STANDARD(contact,1.f,0);
                    vh::invoke<void>(0xE9D4698BB68E2D07ull,&contact);
                }
            }
        }
        { std::lock_guard<std::mutex> lock(gate); witnessMetres.reset(); witnessIncident.clear(); }
        contact={}; placed=false; walked.reset(); nextAttempt=0; nextStream=0; lastNotice.clear();
    }
    void update(const Dispatch& now,unsigned current,Ped me) {
        const auto* stop=townStopById(now.incident);
        const std::string wanted=now.duty && now.accepted && stop && stop->incident==Incident::Report ? now.incident : "";
        if(incident!=wanted || generation!=current) {
            finish(); incident=wanted; generation=current;
        }
        if(incident.empty() || !exists(me) || IS_PED_DEAD_OR_DYING(me,FALSE)) return;
        if(placed) {
            const bool present=exists(contact) && !IS_PED_DEAD_OR_DYING(contact,FALSE);
            std::optional<float> range;
            if(present) {
                const auto p=position(contact);
                range=distance(position(me),p);
                marker.update(incident=="KL-ATM"?"ATM subject":"Reporting party",p,"blip_style_objective",false,nullptr,true);
            } else marker.update("",{},"blip_style_objective");
            std::lock_guard<std::mutex> lock(gate);
            witnessIncident=incident; witnessShift=current; witnessMetres=range;
            return;
        }
        Vector3 here=position(me), anchor{now.point.x,now.point.y,here.z,0};
        const bool atm=incident=="KL-ATM";
        const auto range=distance(here,anchor);
        if(atm && range<=sceneStreamingRadius && GetTickCount64()>=nextStream) {
            requestSceneCollision(sceneAnchor(now.point,here.z));
            nextStream=GetTickCount64()+1000;
        }
        if(range>(atm?suspectSpawnRadius:40.f)) return;
        if(!vh::runtime.spawnPed) {notice(L"Scene contact unavailable: ViceHook has no ped spawner.");return;}
        if(GetTickCount64()<nextAttempt) return;
        nextAttempt=GetTickCount64()+1500;
        if(atm) anchor=sceneAnchor(now.point,here.z);
        alignas(16) Vector3 spot{};
        constexpr uint64_t safeCoord=0x75BE663549E37178ull;
        bool safe=vh::runtime.exists(safeCoord) && vh::invoke<bool>(safeCoord,anchor,TRUE,&spot,0) &&
            gps::validDestination({spot.x,spot.y,spot.z}) && distance(spot,anchor)<=16.f &&
            std::abs(spot.z-anchor.z)<=4.f && distance(spot,here)>=1.6f;
        if(!safe) {
            if(!IS_PED_ON_FOOT(me) || distance(here,anchor)>16.f) {
                notice(L"Approach the call marker on foot to meet the contact.");return;
            }
            if(!walked || distance(here,*walked)>10.f) walked=here;
            if(distance(here,*walked)<2.f) {notice(L"Walk a few steps near the marker to give the contact room.");return;}
            spot=*walked; // A position the officer just occupied on foot on this floor.
        }
        // Full model keys of three ambient tourist models in the Kerosene ped catalog.
        constexpr uint64_t models[]{0x7a6604249727b63full,0xfd8be3600d59cc8bull,0x70831d2253db2ca9ull};
        constexpr uint64_t show=0x37B27ED0E86B4B03ull, stand=0x126CE6A66E641EC1ull;
        for(auto required:{show,stand,0x066C9A3A33F10EBFull,0xE9D4698BB68E2D07ull})
            if(!vh::runtime.exists(required)) throw vh::Missing{required};
        for(auto model:models) {
            if(!vh::invoke<bool>(0x292E82253C0F6216ull,model)) continue;
            Ped created{};
            if(!vh::runtime.spawnPed(model,spot,GET_ENTITY_HEADING(me),&created) || !exists(created)) continue;
            contact=created;
            {
                std::lock_guard<std::mutex> lock(gate);
                if(!desired.accepted || desired.incident!=incident || shift!=generation) return;
            }
            vh::invoke<void>(show,contact,TRUE);
            vh::invoke<void>(stand,contact,-1);
            placed=true;
            {
                const float metres=distance(position(me),position(contact));
                std::lock_guard<std::mutex> lock(gate);
                witnessIncident=incident; witnessShift=current; witnessMetres=metres;
            }
            marker.update(atm?"ATM subject":"Reporting party",position(contact),"blip_style_objective");
            notice(atm?L"Possible ATM suspect on scene. Approach the subject marker.":L"Reporting party on scene. Approach the contact marker.");
            return;
        }
        nextAttempt=GetTickCount64()+10000;
        notice(L"Scene contact could not spawn. Dispatch will retry.");
    }
};
bool sameShift(unsigned generation) { std::lock_guard<std::mutex> lock(gate); return desired.duty && shift==generation; }
bool nearSite(Site site,Vector3 player) {
    if(site==Jail)return distance(player,jailNear(player))<=12.f;
    if(site==Workshop)return workshopRange(player)<=8.f;
    const auto& s=sites[site];
    return s.set && distance(player,{s.p.x,s.p.y,s.p.z,0})<=8.f;
}
struct FleetModel {
    uint64_t key;
    static constexpr uint64_t request=0x9DB903CF05D701C5ull,loaded=0x622A2E49ED7C4747ull,release=0xD742B065B5269106ull;
    explicit FleetModel(uint64_t model):key(model) {
        for(auto id:{request,loaded,release}) if(!vh::runtime.exists(id)) throw vh::Missing{id};
        vh::invoke<void>(request,key,FALSE);
    }
    ~FleetModel() { vh::invoke<void>(release,key); }
    bool wait(unsigned generation) const {
        for(int i=0;i<100;++i) {
            if(vh::invoke<bool>(loaded,key)) return true;
            if(!sameShift(generation)) return false;
            vh::runtime.wait(50);
        }
        return vh::invoke<bool>(loaded,key);
    }
};
constexpr uint64_t getPart=0x5F92584040AFFA8Bull, installPart=0xF8D9720AB9633C40ull;
bool fitSceneCar(Vehicle car,const ::fleet::Trim& trim,unsigned generation); // after responders.inc
const ::fleet::Trim& sceneUnit();
void sceneClue(const wchar_t* what,Vector3 at,Ped who); // evidence.inc
#include "patrol/priority-scenes.inc"
PriorityScene* activeScene=nullptr; // the patrol script's own scene, for orders that arrive through act()
#include "patrol/shop-doors.inc"
constexpr unsigned liverySlot=0x805d8f10, roofSlot=0x3b15e7e2;
constexpr uint64_t applyFactoryPreset=0x6641A3E95C5A9BCFull,possiblePresets=0xC16C62D9131B10A7ull;
constexpr uint64_t muteVehicleSirens=0xA8F21F3C1960BF50ull;
#include "patrol/fleet-service.inc"
std::vector<unsigned> currentKitPresets(Vehicle car) {
    // The title returns the managed list of preset IDs for the *current* kit. Copy it before another native call.
    alignas(16) uintptr_t out[8]{};
    vh::invoke<void>(possiblePresets,car,reinterpret_cast<Any>(out));
    std::array<uint64_t,5> header{};
    SIZE_T copied=0;
    if(!out[0] || out[0]>UINTPTR_MAX-sizeof(header) ||
       !ReadProcessMemory(GetCurrentProcess(),reinterpret_cast<void*>(out[0]),header.data(),sizeof(header),&copied) ||
       copied!=sizeof(header) || !header[2] || header[2]>1024) return {};
    std::vector<unsigned> presets(static_cast<size_t>(header[2]));
    const size_t bytes=sizeof(unsigned)*presets.size();
    if(!ReadProcessMemory(GetCurrentProcess(),reinterpret_cast<void*>(out[0]+sizeof(header)),presets.data(),bytes,&copied) ||
       copied!=bytes)return {};
    presets.erase(std::remove(presets.begin(),presets.end(),0u),presets.end());
    return presets;
}
bool currentKitIncludes(Vehicle car,unsigned preset) {
    const auto presets=currentKitPresets(car);
    return std::find(presets.begin(),presets.end(),preset)!=presets.end();
}
unsigned stationPreset=0,stationWhite=0;
// The possible-presets list describes compatible kits. Read the actual parts
// instead. In Vehicle-options.csv these two slots independently distinguish
// the two Key Lento Lowlines (model 57a536c6, factory configurations 2 and 5).
unsigned fittedLowlineKit(Vehicle car){
    if(!exists(car) || !vh::runtime.exists(getPart) ||
       vh::invoke<unsigned>(getPart,car,liverySlot)!=::fleet::marked[0].livery)return 0;
    const auto a=vh::invoke<unsigned>(getPart,car,0xee6777a4u);
    const auto b=vh::invoke<unsigned>(getPart,car,0x07be9004u);
    if(a==0x102e7e4eu && b==0xc1bac4f5u)return ::fleet::marked[0].preset;
    if(a==0x6a19498du && b==0xd68406e6u)return ::fleet::alternateLowline;
    return 0;
}
void observeStationLowline(Vehicle car){
    stationWhite=0;
    stationPreset=fittedLowlineKit(car);
    const bool identifiedByParts=stationPreset!=0;
    if(!stationPreset && vh::runtime.exists(possiblePresets)){
        const bool first=currentKitIncludes(car,::fleet::marked[0].preset);
        const bool second=currentKitIncludes(car,::fleet::alternateLowline);
        if(first!=second)stationPreset=first?::fleet::marked[0].preset : ::fleet::alternateLowline;
    }
    const unsigned paint=installedPaint(car);
    if(isPatrolWhite(paint))stationWhite=paint;
    char note[120];
    sprintf_s(note,"Fleet / station Lowline / preset %08X / matched parts %d / paint %08X / white %d",stationPreset,int(identifiedByParts),paint,int(stationWhite!=0));
    fleetSample(note);
}
unsigned montagnePart(Vehicle car,unsigned slot){
    const auto fitted=fittedSlot(car,slot);
    if(fitted && fitted!=slot)return fitted;
    const auto native=vh::invoke<unsigned>(getPart,car,slot);
    return native==slot?0:native;
}
bool fitMarkedTrim(Vehicle car,const ::fleet::Trim& trim,bool (*appearanceReady)(Vehicle),unsigned preferredPreset=0,
                   bool stationKit=false) {
    if(!vh::runtime.exists(applyFactoryPreset) || !vh::runtime.exists(muteVehicleSirens) ||
       !exists(car) || vh::invoke<uint64_t>(modelOf,car)!=trim.model) return false;
    // Keep the trainer delay for motor-pool spawns. Ground backup follows
    // TransportKit: apply on the first ready frame and settle afterwards.
    // Test 29B confirmed the Burrito retained both layers while dispatched
    // SUVs had neither. Check the base independently of the added trim.
    if(!stationKit)for(int i=0;i<3 && exists(car);++i)vh::runtime.wait(0);
    if(!exists(car) || vh::invoke<uint64_t>(modelOf,car)!=trim.model)
        return false;
    for(int frame=0;frame<30 && exists(car);++frame) {
        if(appearanceReady(car)) {
            auto sampleBase=[&](unsigned preset,const char* step){
                if(!stationKit || !vh::runtime.exists(getPart))return;
                char detail[160];
                sprintf_s(detail,"Backup / %s / preset %08X / primary %08X / specular %08X / decal %08X / rim %08X",
                    step,preset,installedPaint(car),fittedSlot(car,0xace68306u),fittedSlot(car,liverySlot),fittedSlot(car,rimSlot));
                fleetSample(detail);
            };
            auto selectKit=[&](unsigned preset){
                if(!exists(car) || vh::invoke<uint64_t>(modelOf,car)!=trim.model)return false;
                sampleBase(preset,"before base");
                vh::invoke<void>(applyFactoryPreset,car,uint64_t(preset));
                // A compatible preset can be listed before its parts have been installed.
                // Give the stock kit a chance to finish before any individual part repairs.
                for(int i=0;i<3 && exists(car);++i)vh::runtime.wait(0);
                if(!exists(car) || vh::invoke<uint64_t>(modelOf,car)!=trim.model)return false;
                bool sampled=false;
                for(int attempt=0;attempt<30 && exists(car);++attempt) {
                    if(appearanceReady(car)){
                        if(!sampled){sampleBase(preset,"after base");sampled=true;}
                        // Montagne B6213FB3 is a base kit. The police decal and
                        // bar may only become available after fitting them below.
                        if(trim.model==::fleet::montagne.model)return true;
                        // Actual installed Lowline identifiers outrank a stale list of compatible presets.
                        const auto active=trim.model==::fleet::marked[0].model?fittedLowlineKit(car):0;
                        if(active==preset)return true;
                        if(!active && vh::runtime.exists(possiblePresets) && currentKitIncludes(car,preset))return true;
                    }
                    vh::runtime.wait(0);
                }
                return false;
            };
            const bool lowline=trim.model==::fleet::marked[0].model;
            const bool alternateFirst=lowline && preferredPreset==::fleet::alternateLowline;
            const unsigned first=alternateFirst?::fleet::alternateLowline:trim.preset;
            const unsigned second=alternateFirst?trim.preset : ::fleet::alternateLowline;
            if(!selectKit(first) && !(lowline && selectKit(second)))return false;
            if(!exists(car) || vh::invoke<uint64_t>(modelOf,car)!=trim.model)return false;
            const bool suv=trim.model==::fleet::montagne.model;
            const auto observed=stationKit?trim.rim:observedFleetRim(trim);
            const auto catalogRim=::fleet::stockRim(trim);
            const auto expectedRim=observed?observed:catalogRim;
            const auto expectedDecal=stationKit?::fleet::stationDecal(trim):trim.livery;
            // 38332F67 is the Vice-Dale kit (95751F71 / 5603AC09), even when
            // the base model offers it. Keep the trainer's base paint instead.
            const auto read=[&](unsigned slot){
                return suv?montagnePart(car,slot):vh::invoke<unsigned>(getPart,car,slot);
            };
            const auto marked=[&](unsigned decal){
                return suv && !stationKit?::fleet::keyLentoMontagne(decal):decal==expectedDecal;
            };
            if(!marked(read(liverySlot)))vh::invoke<void>(installPart,car,expectedDecal,FALSE);
            if(trim.bar && read(roofSlot)!=trim.bar)vh::invoke<void>(installPart,car,trim.bar,FALSE);
            if(suv && read(::fleet::emergencySlot)!=::fleet::keyLentoLights)
                vh::invoke<void>(installPart,car,::fleet::keyLentoLights,FALSE);
            const auto fitted=fittedSlot(car,rimSlot);
            if(fitted!=expectedRim) {
                if(fitted && fitted!=rimSlot && vh::runtime.exists(removePart)) vh::invoke<void>(removePart,car,fitted);
                vh::invoke<void>(installPart,car,expectedRim,FALSE);
            }
            bool confirmed=false;
            for(int attempt=0;attempt<40 && exists(car);++attempt) {
                const unsigned decal=read(liverySlot);
                const bool ready=marked(decal) && (!trim.bar || read(roofSlot)==trim.bar) && fittedSlot(car,rimSlot)==expectedRim &&
                    (!suv || read(::fleet::emergencySlot)==::fleet::keyLentoLights);
                if(ready && (!suv || confirmed)) {
                    if(suv){
                        char note[120];
                        sprintf_s(note,"Fleet / Montagne / trainer base B6213FB3 / decal %08X / emergency %08X",decal,::fleet::keyLentoLights);
                        fleetSample(note);
                    }
                    vh::invoke<void>(muteVehicleSirens,car,FALSE);
                    return true;
                }
                confirmed=ready;
                vh::runtime.wait(ready?0:50);
            }
            if(suv && exists(car)){
                char note[140];
                sprintf_s(note,"Fleet / Montagne / rejected equipment / decal %08X / emergency %08X / bar %08X / rim %08X",
                    read(liverySlot),read(::fleet::emergencySlot),read(roofSlot),fittedSlot(car,rimSlot));
                fleetSample(note);
            }
            return false;
        }
        vh::runtime.wait(0);
    }
    return false;
}
// Ground backup uses either station model. Prisoner pickup uses the Lowline.
// Keep independent paint retries so one late kit cannot repaint another unit.
struct PatrolUnitPaint {
    ULONGLONG nextPaint=0;
    unsigned paintChecks=0;
    KeyDelivery paint{};
    std::array<unsigned,4> whiteItems{};
    void begin(Vehicle car){
        *this={};
        if(!vh::runtime.exists(installPart) || !vh::runtime.exists(getPart))return;
        if(fleetPalette[0].empty())readFleetPalette(true);
        if(fleetPalette[0].empty())readFleetPalette(false);
        if(!exists(car))return;
        paint.car=car;
        size_t count=0;
        // Both station models share this white. Do not cycle through unrelated
        // catalog colours before trying the actual station part after seating.
        const auto white=::fleet::stationPaint;
        const auto preferredWhite=vh::runtime.exists(itemSlot) && vh::invoke<unsigned>(itemSlot,white)==primaryPaintSlot &&
            isPatrolWhite(white)?white:stationWhite;
        if(preferredWhite)whiteItems[count++]=preferredWhite;
        for(const auto& choice:fleetPalette[0]){
            if(count==whiteItems.size())break;
            if(choice.item!=preferredWhite)whiteItems[count++]=choice.item;
        }
        check(GetTickCount64());
    }
    void check(ULONGLONG now){
        // Do not stall an active pursuit waiting for a paint readback.
        const bool paintPending=paint.checkAfter!=0;
        if(!paintPending)++paintChecks;
        const unsigned before=installedPaint(paint.car);
        if(isPatrolWhite(before)){
            paint.preferred=before;
            paint.checkAfter=0;
            fleetSample("Patrol unit / patrol white confirmed");
        }else{
            if(!paintPending && !paint.preferred)paint.preferred=whiteItems[0];
            verifyUnitPaint(paint,now,false);
            if(paintPending){
                const auto rejected=paint.preferred;
                for(auto& candidate:whiteItems)if(candidate==rejected)candidate=0;
                paint.preferred=0;
                for(auto candidate:whiteItems)if(candidate){paint.preferred=candidate;break;}
                char detail[125];
                sprintf_s(detail,"Patrol unit / rejected white %08X / observed %08X / next %08X",rejected,before,paint.preferred);
                fleetSample(detail);
                if(!paint.preferred){nextPaint=0;return;}
            }
        }
        nextPaint=paint.checkAfter?paint.checkAfter:(paintChecks<4?now+1800:0);
    }
    void update(ULONGLONG now){
        if(nextPaint && now>=nextPaint && exists(paint.car))check(now);
    }
};
#include "patrol/pickup.inc"
Escort& transportEscort(){return transportUnit.escort;}
Vehicle scannerCar{}, lastScannedCar{}, lastRearCar{};
std::optional<LidarReading> currentLidar;
std::optional<RadarLock> radarLock; // Under gate. Kept while the officer walks up to the car; ends with the scanner.
struct RadarEcho { Vehicle car{}; float distance=0; } radarEchoes[2]; // script only
std::atomic<int> radarLimit{0};
Vehicle radarHad[2]{}; // script only: the last car each antenna locked, so releasing it does not lock it again at once
ULONGLONG lidarUpdated=0;
Vehicle radarDriver{}; // Published under gate for keyboard routing only.
Vehicle radarCarFor(Ped me) {
    if(!exists(me))return {};
    const auto car=GET_VEHICLE_PED_IS_USING(me,FALSE);
    if(!exists(car) || GET_PED_IN_VEHICLE_SEAT(car,-1)!=me)return {};
    if(car==lastFleetCar || ::fleet::trim(vh::invoke<uint64_t>(modelOf,car)) ||
       (vh::runtime.exists(PatrolSiren::lawVehicle) && vh::invoke<bool>(PatrolSiren::lawVehicle,car)))return car;
    return {};
}
std::wstring workshop(Action action,Ped me,uint64_t choice,bool (*appearanceReady)(Vehicle)) {
    auto car=GET_VEHICLE_PED_IS_USING(me,FALSE);
    if(!exists(car) || GET_PED_IN_VEHICLE_SEAT(car,-1)!=me) return L"Drive a patrol car onto the workshop point.";
    auto trim=::fleet::trim(vh::invoke<uint64_t>(modelOf,car));
    if(!trim || !appearanceReady(car)) return L"No compatible patrol equipment for this vehicle.";
    if(action==Action::SaveWheels) return saveWheels(car,*trim);
    if(action==Action::CycleWheels) return cycleWheels(car,*trim);
    if(action==Action::Paint) {
        if(!installedPaint(car))return L"Factory finish. This kit exposes no editable primary paint.";
        for(auto& delivery:keyDeliveries)if(delivery.car==car)delivery.verifyWhite=false;
        return fitFleetPaint(car,choice)?L"Primary paint fitted and confirmed.":paintFailure;
    }
    unsigned bar=trim->bar;
    for(const auto& [slot,part]:trim->base)if(slot==roofSlot)bar=part; // the Granger's
    if(action==Action::LightBar && !bar)return L"This vehicle has no roof light bar.";
    const bool scanner=action==Action::Equipment;
    if(scanner && trim->bike())return L"A motorcycle has no place for the scanner.";
    if(scanner && choice) // the scanner is a shared part (Global-vehicle-parts.csv), so every patrol car can have it
        return L"No verified police scanner for this preset.";
    unsigned slot=scanner?0x8a28644c:action==Action::LightBar?roofSlot:liverySlot;
    unsigned part=scanner?0xbae6a806:action==Action::LightBar?bar:trim->livery;
    unsigned current=fittedSlot(car,slot);
    if(action==Action::NextLivery){
        const auto& options=::fleet::liveries(*trim);
        auto at=std::find(options.begin(),options.end(),current);
        part=at==options.end() || ++at==options.end()?options.front():*at;
        if(part==current) return L"This department has one livery for this car.";
    }
    if(slot==liverySlot && !part) return L"The game has no police livery for this car."; // Capri Coquette
    if(action==Action::Livery && current==part) return L"Patrol livery already fitted.";
    bool removing=(scanner || action==Action::LightBar) && current==part;
    if(current==slot) return L"This vehicle equipment slot is unavailable.";
    // The officer's choice outranks a pending delivery check, as with Paint.
    for(auto& delivery:keyDeliveries)if(delivery.car==car)
        for(auto& entry:delivery.kit)if(entry.slot==slot)entry.part=0;
    if(removing) vh::invoke<void>(removePart,car,part);
    else vh::invoke<void>(installPart,car,part,FALSE);
    for(int i=0;i<40 && exists(car);++i){
        const auto fitted=fittedSlot(car,slot);
        if(fitted!=slot && ((fitted==part)!=removing)) {
            if(scanner)return removing?L"Scanner hardware removed.":L"Scanner hardware fitted.";
            return removing?L"Equipment removed.":L"Equipment fitted.";
        }
        vh::runtime.wait(50);
    }
    return L"The game did not confirm the equipment change.";
}
bool activeTrafficPursuit=false;
bool activeTrafficStop=false;
bool prisonerInCar=false;
std::optional<std::wstring> trafficOutcome;
std::optional<PlateScan> scannedPlate;
#include "patrol/plate.hpp"
#include "patrol/vehicle-report.inc"
#include "patrol/driver-awareness.inc"
#include "patrol/traffic-stop.inc"
TrafficStop trafficStop;
bool heldAtStop(Ped p){return trafficStop.holds(p);}
void leaveStopHold(Ped p){trafficStop.handOver(p);}
void backupTransmission(unsigned generation,unsigned number,bool unavailable);
#include "patrol/scene-watch.inc"
#include "patrol/responders.inc"
bool nearbyRoster(Ped me,std::vector<Ped>& roster){return Responders::readNearbyPeds(me,roster);}
bool PickupUnit::locateApproach(Ped me,Vector3& curbPoint,Vector3& start,float& heading){
    return vh::runtime.exists(Responders::occupiedAt) && vh::runtime.exists(Responders::headingFromVector) &&
        Responders::roadApproach(me,curbPoint,start,heading,true);
}
bool PickupUnit::clearApproach(Vector3 point){return Responders::clearSpawn(point,6.f);}
// A lock can change as an injured actor falls. Resolve it once per field
// sample, then share that same result with towing, ID and medical prompts.
Entity fieldTarget(){
    if(!vh::runtime.exists(0x26A8372BB81C7A4Full))return {};
    const int player=vh::invoke<int>(0x26A8372BB81C7A4Full);
    for(auto id:{0x6637598F5199C222ull,0xF47CF152597E83EEull}){
        alignas(16) Entity target{};
        if(vh::runtime.exists(id) && vh::invoke<bool>(id,player,&target) && exists(target))return target;
    }
    return socialFocus(player);
}
#include "patrol/recovery.inc"
static bool custodyFloor(Vector3 point,float& height){
    // Reuse the recovery probe's world ray if the ground native has no normal.
    return RecoveryUnit::ground(point,height) && std::abs(point.z-height)<=1.5f;
}
static bool custodyWall(Vector3 from,Vector3 to){return RecoveryUnit::wallBetween(from,to);}
static bool custodyRetain(Ped p){return TrafficStop::retainRunner(p);}
static bool escortBlocked(Vector3 from,Vector3 to){return TrafficStop::solidBetween(from,to,TrafficStop::solidFlags|2,{},{});}
static void custodyRelease(Ped p,bool& retained){TrafficStop::releaseRunner(p,retained);}
RecoveryUnit recoveryUnit;
Vehicle towHintCar{};unsigned towHintShift=0;
void drawAirSupport(bool duty,unsigned generation){responders.drawSearchlight(duty,generation);}
// A VIbrant FR preset for the issued unit. Stored only once the companion has confirmed this
// car and listed the preset; the next script tick sends it. Never reported as applied.
// key 0: F2, the next confirmed preset after the current one.
std::wstring requestPattern(PatrolSiren& control,Ped me,Vehicle issued,uint64_t key){
    using C=PatrolSiren::Companion;
    if(key>lightPresetCount)return L"Unknown lighting preset.";
    if(!exists(issued) || issued!=control.driverCar || !control.emergency ||
       GET_VEHICLE_PED_IS_USING(me,FALSE)!=issued || GET_PED_IN_VEHICLE_SEAT(issued,-1)!=me)
        return L"Take the driver seat of your issued patrol vehicle.";
    switch(control.companion){
        case C::Ready:break;
        case C::Pending:return L"VIbrant FR is still checking this vehicle. Try again shortly.";
        case C::Unsupported:return L"VIbrant FR doesn't support this vehicle. Native lighting only.";
        case C::Fault:return L"VIbrant FR is unavailable. Native lighting only.";
        case C::Absent:return L"VIbrant FR isn't loaded. Native lighting only.";
        default:return L"VIbrant FR hasn't checked this vehicle yet. Try again shortly.";
    }
    unsigned next=static_cast<unsigned>(key);
    if(!next)
        for(unsigned step=1;step<=lightPresetCount;++step){
            const unsigned candidate=(control.preset-1+step)%lightPresetCount+1;
            if(control.allowed(candidate)){next=candidate;break;}
        }
    if(!control.allowed(next))
        return next?std::wstring(lightPresets[next-1])+L" isn't available on this vehicle.":L"No VIbrant FR presets on this vehicle.";
    control.preset=next;control.presetCar=issued;
    const bool lit=vh::runtime.exists(PatrolSiren::lights) && vh::invoke<bool>(PatrolSiren::lights,issued);
    char event[112];
    sprintf_s(event,"Lighting / VIbrant FR preset selected / %u %ls / lights %d",next,lightPresets[next-1],int(lit));
    fleetSample(event);
    return std::wstring(lightPresets[next-1])+(lit?L" selected.":L" selected. Turn on the emergency lights with N.");
}
bool serviceCrew(Ped p) {return p.valid() && (responders.crewMember(p) || p==recoveryUnit.driver || p==transportUnit.driver || k9Dog(p) || partnerPed(p));}
#include "patrol/k9.inc"
#include "patrol/partner.inc"
bool underTreatment(Ped p){return responders.treating(p);}
bool recoveryPending(Ped patient){return responders.awaitingRecovery(patient);}
// Release a held victim when EMS no longer treats or queues them, or off duty.
void releaseEmsHeld(bool duty){
    for(size_t i=0;i<emsHeldVictims.size();++i){
        auto& held=emsHeldVictims[i];
        if(!held.valid() || (duty && exists(held) && !IS_ENTITY_DEAD(held) && underTreatment(held)))continue;
        if(exists(held) && held!=pickupPassenger && !keepSceneSubject(held)){
            // A suspect can still have the closed scene's hands-up or combat task.
            if(i>=incidentCivilians.size() && !IS_PED_DEAD_OR_DYING(held,FALSE))CLEAR_PED_TASKS(held,TRUE,FALSE);
            vh::invoke<void>(0xE9D4698BB68E2D07ull,&held);
        }
        fleetSample("EMS / held scene victim released");
        held={};
    }
}
std::optional<PresentedSubject> presentedSubject;
uint64_t nextLicenseRequest=0;
PortraitCapture capturePortrait=nullptr;
bool atStopWindow(Ped ped,Ped me) {
    if(!trafficStop.canInspectVehicle(me,5.f))return false;
    const int seats=GET_VEHICLE_MAX_NUMBER_OF_PASSENGERS(trafficStop.vehicle);
    if(seats<0 || seats>64) return false;
    for(int i=-1;i<seats;++i) if(GET_PED_IN_VEHICLE_SEAT(trafficStop.vehicle,i)==ped) return true;
    return false;
}
// a man on his phone, focused, offered Freeze and no Request ID, so no Talk either.
// Freeze reaches 7 m and takes people whose on-foot read is false outside a car (Test 27). The ID read did neither. A
// person the officer focused or already chose now gets the same reach and the same read. A nearest-person pick stays 3.5 m.
constexpr float chosenReach=7.f,nearReach=3.5f;
bool idEligible(Ped me,Ped who,float reach=chosenReach) {
    if(!who.valid() || who==me || serviceCrew(who) || !exists(who) || !IS_ENTITY_A_PED(who) ||
       !IS_PED_HUMAN(who) || IS_PED_A_PLAYER(who) || !closeTo(me,who,reach)) return false;
    // The conscious patient can answer while the game classifies them as injured and off foot.
    if(who==medicalScene.patient)
        return medicalScene.targetFor(medicalScene.assignment,medicalScene.generation)==who &&
            HAS_ENTITY_CLEAR_LOS_TO_ENTITY(me,who,TRUE,FALSE);
    return !IS_PED_DEAD_OR_DYING(who,FALSE) &&
        (IS_PED_ON_FOOT(who) || atStopWindow(who,me) || (who==suspect && stage==Custody::Seated) || canStandForArrest(who));
}
std::optional<Vector3> subjectHead(Ped who) {
    const auto index=GET_ENTITY_BONE_INDEX_BY_NAME(who,static_cast<int>(style("SKEL_Head")));
    if(index<=0) return {};
    const auto point=GET_WORLD_POSITION_OF_ENTITY_BONE(who,index);
    const float separation=distance(point,position(who));
    if(!std::isfinite(separation) || separation<.12f || separation>2.2f) return {};
    return point;
}
Ped currentIDClerk();
Ped selectIDSubject(Ped me,Ped pinned,bool searchAmbient=true) {
    if(pinned.valid()) return idEligible(me,pinned)?pinned:Ped{};
    if(searchAmbient){
        const auto target=fieldTarget();
        if(target.valid() && IS_ENTITY_A_PED(target))return idEligible(me,target)?target:Ped{};
    }
    if(trafficStop.parked && exists(trafficStop.vehicle) && closeTo(me,trafficStop.vehicle,5.f)) {
        const int seats=GET_VEHICLE_MAX_NUMBER_OF_PASSENGERS(trafficStop.vehicle);
        if(seats<0 || seats>64) return {};
        Ped best{};
        float nearest=2.9f,second=100.f;
        const auto officerAt=position(me);
        for(int i=-1;i<seats;++i) {
            const auto who=GET_PED_IN_VEHICLE_SEAT(trafficStop.vehicle,i);
            if(!idEligible(me,who,nearReach)) continue;
            auto head=subjectHead(who);
            const auto seatPoint=head?*head:position(who);
            const float range=std::hypot(seatPoint.x-officerAt.x,seatPoint.y-officerAt.y);
            if(range<nearest) {second=best.valid()?nearest:second;best=who;nearest=range;}
            else second=(std::min)(second,range);
        }
        if(best.valid()) return second-nearest>.15f?best:Ped{};
    }
    if(idEligible(me,suspect,nearReach)) return suspect;
    if(idEligible(me,medicalScene.patient,nearReach)) return medicalScene.patient;
    const auto clerk=currentIDClerk();
    if(idEligible(me,clerk,nearReach) && HAS_ENTITY_CLEAR_LOS_TO_ENTITY(me,clerk,TRUE,FALSE)) return clerk;
    if(!searchAmbient)return idEligible(me,contact,nearReach)?contact:Ped{};
    auto candidate=nearby(me,3.5f);
    return idEligible(me,candidate,nearReach)?candidate:Ped{};
}
#include "patrol/field-actions.inc"
#include "patrol/world-interaction.inc"
#include "patrol/focus-actions.inc"
// The portrait is acquired from a short face camera. The render queue copies a
// cropped GPU texture and acknowledges its token without a CPU screenshot/readback.
bool photograph(Ped who,Ped me,unsigned generation,uint64_t token,PortraitCapture capture){
    if(!capture || !vh::runtime.exists(0xB7CB1BED799F158Eull) ||
       !vh::invoke<bool>(0xB7CB1BED799F158Eull))return false;
    for(auto id:{0xD81D29F467466460ull,0x2802AEBAB1981F49ull,0xE3C5BF3D6B74C6CBull,
        0x1B6BD1B0CCD7EE98ull,0x3AC92C60BBEA0759ull,0x8D59EC9B56DBFD7Dull,0xA44F6468DBED263Full,
        0x13D4BE90ACAD1FDAull,0xF206D80B2D261FB3ull})if(!vh::runtime.exists(id))return false;
    auto head=subjectHead(who);
    if(!head)return false;
    const auto front=vh::invoke<Vector3>(0xA44F6468DBED263Full,who);
    if(!std::isfinite(front.x) || !std::isfinite(front.y) || std::hypot(front.x,front.y)<.5f)return false;
    Vector3 lens{head->x+.39f*front.x,head->y+.39f*front.y,head->z+.04f,0};
    const int cam=vh::invoke<int>(0xD81D29F467466460ull,style("DEFAULT_SCRIPTED_CAMERA"),lens,Vector3{},64.f,TRUE,2);
    if(cam<=0)return false;
    struct Restore {
        int cam; PortraitCapture capture;
        ~Restore(){
            capture(0);
            if(vh::invoke<bool>(0x3AC92C60BBEA0759ull,cam))
                vh::invoke<void>(0x1B6BD1B0CCD7EE98ull,FALSE,FALSE,0,TRUE,FALSE,0);
            vh::invoke<void>(0x2802AEBAB1981F49ull,cam,FALSE);
        }
    } restore{cam,capture};
    vh::invoke<void>(0x8D59EC9B56DBFD7Dull,cam,.025f);
    auto center=*head;center.z-=.055f;
    vh::invoke<void>(0xE3C5BF3D6B74C6CBull,cam,center);
    vh::invoke<void>(0x1B6BD1B0CCD7EE98ull,TRUE,FALSE,0,TRUE,FALSE,0);
    const auto photoUntil=GetTickCount64()+700;
    unsigned steady=0;
    while(GetTickCount64()<photoUntil && sameShift(generation) && PLAYER_PED_ID()==me && exists(who)){
        vh::runtime.wait(0);
        if(!exists(who) || !sameShift(generation))break;
        if(!vh::invoke<bool>(0x3AC92C60BBEA0759ull,cam)){steady=0;continue;}
        auto current=subjectHead(who);
        if(!current || distance(*current,*head)>.35f)break; // Do not photograph a different pose mid-exit.
        if(distance(*current,*head)>.025f){
            if(!vh::runtime.exists(0x611B6219061182BEull))break;
            lens.x+=current->x-head->x;lens.y+=current->y-head->y;lens.z+=current->z-head->z;
            head=current;center=*head;center.z-=.055f;
            vh::invoke<void>(0x611B6219061182BEull,cam,lens,FALSE);
            vh::invoke<void>(0xE3C5BF3D6B74C6CBull,cam,center);
            steady=0;continue;
        }
        if(distance(lens,vh::invoke<Vector3>(0x13D4BE90ACAD1FDAull))>.04f){steady=0;continue;}
        vh::invoke<void>(0xF206D80B2D261FB3ull,lens,232,220,207,1.5f,1.f);
        if(++steady>=3 && capture(token)==token)return true;
    }
    return false;
}
#include "patrol/mdc-screen.inc"
MdcScreen mdcScreen; // outlives a script restart, so the camera is always given back
#include "patrol/station-doors.inc"
#include "patrol/station-icons.inc"
std::wstring askID(Ped me,Ped pinned,unsigned generation,bool fromWorld=false) {
    if(!IS_PED_ON_FOOT(me)) return L"Step outside and approach the person or their window.";
    const auto who=selectIDSubject(me,pinned);
    if(!who.valid()) return L"Stand beside the person or their window and face them. Aim to choose between people.";
    PresentedSubject card; card.ped=who; card.fromWorld=fromWorld;
    card.male=vh::invoke<bool>(0x8B7745B99260A055ull,who);
    PortraitCapture capture;
    {std::lock_guard<std::mutex> lock(gate);card.token=++nextLicenseRequest;capture=capturePortrait;}
    card.portrait=photograph(who,me,generation,card.token,capture);
    std::lock_guard<std::mutex> lock(gate);
    if(!desired.duty || generation!=shift) return L"ID request cancelled. Shift ended.";
    presentedSubject=card;
    return L"Subject presented identification.";
}
#include "patrol/patrol-intel.inc"
#include "patrol/bad-drivers.inc"
#include "patrol/road-survey.inc"
#include "patrol/game-events.inc"
#include "patrol/roadblock.inc"
#include "patrol/scene-props.inc"
#include "patrol/ticket.inc"
#include "patrol/evidence.inc"
#include "patrol/radial.inc"
void backupTransmission(unsigned generation,unsigned number,bool unavailable){
    std::lock_guard<std::mutex> lock(gate);
    if(!desired.duty || generation!=shift)return;
    if(unavailable){
        intelQueue.push_back({IntelReport::Kind::Backup,L"Dispatch. No patrol unit available. Try again shortly.",{"backup-unavailable"}});
        return;
    }
    IntelReport event{IntelReport::Kind::Backup,L"17A"+std::to_wstring(number)+L", on scene.",{"unit-alpha"}};
    for(char digit:std::to_string(number))event.clips.push_back(std::string("letter-")+digit);
    event.clips.push_back("unit-arrival");
    intelQueue.push_back(std::move(event));
}
void scanTraffic(Ped me,bool duty,unsigned generation,bool (*plateReader)(Vehicle,std::wstring&)=readPlate) {
    if(!duty || !exists(scannerCar)) scannerCar={};
    std::optional<LidarReading> sample;
    Vehicle front{},rear{};
    if(scannerCar.valid() && exists(me) && GET_VEHICLE_PED_IS_USING(me,FALSE)==scannerCar &&
       GET_PED_IN_VEHICLE_SEAT(scannerCar,-1)==me) {
        auto speed=[](Vehicle v)->std::optional<int>{
            const double mph=GET_ENTITY_SPEED(v)*2.2369362920544;
            if(!std::isfinite(mph) || mph<0 || mph>INT_MAX)return {};
            return static_cast<int>(std::lround(mph));
        };
        sample.emplace();
        sample->patrolMph=speed(scannerCar);
        // Scan once for both antennas. Keep stop eligibility separate and forward-only.
        constexpr float range=35.f*1.25f;
        float frontDistance=range,rearDistance=range;
        for(auto v:transportCandidates(me,position(me),true)){
            if(v==scannerCar || !exists(v) || IS_ENTITY_DEAD(v))continue;
            const auto local=GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(scannerCar,position(v));
            const float d=std::abs(local.y);
            float& best=local.y>0?frontDistance:rearDistance;
            if(!(d>1.f && d<=best && std::abs(local.x)<=3.5f && std::abs(local.z)<3.f))continue;
            if(!HAS_ENTITY_CLEAR_LOS_TO_ENTITY(scannerCar,v,TRUE,FALSE))continue;
            (local.y>0?front:rear)=v;
            best=d;
        }
        auto read=[&](Vehicle v,RadarTarget& r){
            if(!exists(v))return;
            r.hasTarget=true;
            if(!plateReader(v,r.plate))r.plate.clear();
            r.mph=speed(v);
        };
        read(front,sample->front);read(rear,sample->rear);
        auto approach=[](RadarEcho& last,Vehicle v,float d){
            const float moved=v.valid() && v==last.car?d-last.distance:0.f;
            last={v,d};
            return moved<-.05f?1:moved>.05f?-1:0;
        };
        sample->front.closing=approach(radarEchoes[0],front,frontDistance);
        sample->rear.closing=approach(radarEchoes[1],rear,rearDistance);
        patrolIntel.scan(generation,front,sample->front,rear,sample->rear);
    }
    int over=-1; // the faster antenna with a car above the limit; police cars are left out
    if(const int limit=radarLimit.load();limit && sample)for(int i=0;i<2;++i){
        const int mph=(i?sample->rear:sample->front).mph.value_or(0);
        const auto v=i?rear:front;
        if(mph<=limit || v==radarHad[0] || v==radarHad[1] || (over==0 && mph<=sample->front.mph.value_or(0)) || MdcScreen::policeCar(v))continue;
        over=i;
    }
    std::lock_guard<std::mutex> lock(gate);
    if(!scannerCar.valid())radarLock.reset();
    if(generation!=shift || !desired.duty || !sample) {
        currentLidar.reset();lastScannedCar={};lastRearCar={};return;
    }
    auto notice=[&](Vehicle v,Vehicle& previous,const RadarTarget& r,const wchar_t* prefix){
        if(!r.hasTarget || r.plate.empty()){previous={};return;}
        if(previous!=v)sceneNotices.push_back(prefix+r.plate);
        previous=v;
    };
    notice(front,lastScannedCar,sample->front,L"Plate scanner / ");
    notice(rear,lastRearCar,sample->rear,L"Rear plate scanner / ");
    if(over>=0 && !radarLock){
        const auto& r=over?sample->rear:sample->front;
        radarLock=RadarLock{over==1,r};radarHad[over]=over?rear:front;
        sceneNotices.push_back(L"Radar lock / "+std::to_wstring(*r.mph)+L" mph / "+(over?L"rear":L"front")+L" / "+(r.plate.empty()?L"plate unread":r.plate));
    }
    currentLidar=std::move(sample);
    lidarUpdated=GetTickCount64();
}
#include "patrol/dialogue.inc"
#include "patrol/ride-talk.inc"
// Identify an existing station SUV by its fitted equipment. Its authored
// decal may differ from the one selected for newly spawned patrol units.
bool stationKitMatches(Vehicle car,uint64_t model,const ::fleet::Trim& trim){
    if(trim.agency || trim.model!=::fleet::montagne.model)
        return model==trim.model && (!trim.livery || vh::invoke<unsigned>(getPart,car,liverySlot)==trim.livery) &&
            (!trim.bar || vh::invoke<unsigned>(getPart,car,roofSlot)==trim.bar);
    const bool alternate=model!=trim.model;
    if(!model || (alternate && ::fleet::trim(model)))return false;
    if(!::fleet::keyLentoMontagne(montagnePart(car,liverySlot)) || montagnePart(car,roofSlot)!=trim.bar)return false;
    const auto lights=montagnePart(car,::fleet::emergencySlot);
    if(lights)return lights==::fleet::keyLentoLights;
    // Some original equipment has no item readback. For an unmapped asset
    // require an additional wheel signature if the emergency slot is absent.
    if(!alternate)return true;
    const auto rim=montagnePart(car,rimSlot);
    return rim==::fleet::stockRim(trim) || (!rim && montagnePart(car,0x85be39beu)==0x56da48e9u);
}
// The police Coquette on show outside Capri's station has lettering that no file lists. If the game made it a vehicle, its markings can be read and fitted here.
void copyDisplay(Ped me,Vehicle car,const ::fleet::Trim& trim) {
    std::vector<Vehicle> nearby;
    readNearbyVehicles(me,nearby);
    for(const auto other:nearby){
        if(other==car || !exists(other) || vh::invoke<uint64_t>(modelOf,other)!=trim.model)continue;
        const unsigned found[]{fittedSlot(other,liverySlot),fittedSlot(other,::fleet::secondLivery)};
        const auto roof=fittedSlot(other,roofSlot),lights=fittedSlot(other,::fleet::emergencySlot);
        char note[200];
        sprintf_s(note,"Fleet / display / %.0f m / livery %08X / second %08X / roof %08X / lights %08X / rims %08X / paint %08X",
            distance(position(other),position(me)),found[0],found[1],roof,lights,fittedSlot(other,rimSlot),installedPaint(other));
        fleetSample(note);
        if(roof!=trim.bar && lights!=trim.lights)continue; // somebody's own Coquette
        bool copied=false;
        for(size_t at=0;at<2;++at){
            const auto slot=at?::fleet::secondLivery:liverySlot;
            if(found[at] && found[at]!=slot){vh::invoke<void>(installPart,car,found[at],FALSE);copied=true;}
        }
        if(!copied)continue;
        sprintf_s(note,"Fleet / display / copied / livery now %08X / second now %08X",fittedSlot(car,liverySlot),fittedSlot(car,::fleet::secondLivery));
        fleetSample(note);
        return;
    }
    char none[96];
    sprintf_s(none,"Fleet / display / no lettered car among %zu vehicles",nearby.size());
    fleetSample(none);
}
// Prefer the actual station car. Its authored paint and equipment need no
// catalog writes. Never requisition a civilian, occupied or scripted unit.
Vehicle stationVehicle(Ped me,Vector3 pad,const ::fleet::Trim& trim,bool (*appearanceReady)(Vehicle)=::fleet::hasAppearance) {
    std::vector<Vehicle> nearby;
    readNearbyVehicles(me,nearby);
    Vehicle best{};
    const bool montagne=trim.model==::fleet::montagne.model && !trim.agency;
    const auto point=sites[MotorPool].p;
    const Vector3 pickup{point.x,point.y,point.z,0};
    // A station's own cars stand around its bays; any of its decals on the model there is a station car.
    const auto* desk=ownStation();
    float range=desk?40.f:16.f;
    for(const auto car:nearby){
        if(!exists(car) || car==reservedTransportCar() || car==recoveryUnit.unit ||
           car==recoveryUnit.marked || car==trafficStop.vehicle || IS_ENTITY_DEAD(car) ||
           IS_ENTITY_A_MISSION_ENTITY(car) || GET_ENTITY_SPEED(car)>.25f)continue;
        const auto model=vh::invoke<uint64_t>(modelOf,car);
        if(!montagne && model!=trim.model)continue;
        const auto at=position(car);
        // The Key Lento desk is 18m from the spawn pad. Include the row
        // beside the desk, without widening the search away from the lot.
        float d=distance(at,pad);
        if(montagne && sites[MotorPool].set && distance(pickup,pad)<24.f)
            d=(std::min)(d,distance(at,pickup));
        if(desk)for(const auto& bay:desk->bays)if(surveyed(bay.p))d=(std::min)(d,distance(at,bay.p));
        if(desk && d<range){
            char note[224];
            sprintf_s(note,"Fleet / %s / parked %016llX / %.0f m / decal %08X / roof %08X / interior %08X / extras %08X / rims %08X / paint %08X",
                agency::current().station,model,d,fittedSlot(car,liverySlot),fittedSlot(car,roofSlot),fittedSlot(car,0x216993eau),fittedSlot(car,0x41842dc9u),
                fittedSlot(car,rimSlot),installedPaint(car));
            fleetSample(note);
        }
        if(fittedSlot(car,liverySlot)==0x3b6b781fu)continue; // the Lummox Granger's silver lettering; the others there have gold
        const auto& decals=::fleet::liveries(trim);
        if(!(d<range && std::abs(at.z-pad.z)<2.f) || !RecoveryUnit::emptyVehicle(car) ||
           !IS_VEHICLE_SEAT_FREE(car,-1) || (model!=trim.model && !appearanceReady(car)) ||
           !(desk && trim.livery?std::find(decals.begin(),decals.end(),fittedSlot(car,liverySlot))!=decals.end():stationKitMatches(car,model,trim)))continue;
        const auto paint=installedPaint(car);
        // Nobody but its department puts that decal on, so a station's own car is in its own colour already.
        if(paint && !desk && vh::runtime.exists(paintRgb)) {
            std::array<int,3> rgb{};
            if(readPaintRGB(paint,rgb)){
                if(paintError(rgb,0)>=80*80)continue;
            }else if(!montagne)continue;
            else fleetSample("Fleet / station Montagne / matched police equipment, RGB unavailable");
        }
        best=car;range=d;
    }
    return best;
}
// The nearest-vehicle query misses some parked cars. Check the footprint
// again after streaming, using the same heading that will be passed to spawn.
bool clearFleetPad(uint64_t model,Vector3 point,float heading) {
    if(!std::isfinite(heading))return false;
    if(!vh::runtime.exists(Responders::occupiedAt))return true;
    Vector3 lo{},hi{};
    const bool measured=vh::runtime.exists(RecoveryUnit::bounds) && RecoveryUnit::modelDimensions(model,lo,hi);
    const float width=measured?std::clamp((std::max)(-lo.x,hi.x),.65f,1.6f):1.05f;
    const float front=measured?std::clamp(hi.y,.8f,4.f):2.55f;
    const float rear=measured?std::clamp(-lo.y,.8f,4.f):2.55f;
    // GET_ENTITY_HEADING and the spawn helper both use radians.
    const float dx=-std::sin(heading),dy=std::cos(heading);
    for(float offset:{-rear+.35f,0.f,front-.35f}){
        auto probe=point;
        probe.x+=dx*offset;probe.y+=dy*offset;
        if(vh::invoke<bool>(Responders::occupiedAt,probe,width+.03f,FALSE,TRUE,TRUE,FALSE,FALSE,Entity{},FALSE))return false;
    }
    return true;
}
// Every success, including the three EMS staging variants, begins with
// "<service name> dispatched." No refusal or later update uses that form.
bool serviceDispatched(Action action,const std::wstring& reply){
    // PickupUnit::request's only success. Duplicates say "already assigned".
    if(action==Action::Pickup)return reply.rfind(L"Transport dispatched.",0)==0;
    // Roadblock::request's only success. Placement and outcome notices differ.
    if(action==Action::Roadblock)return reply.rfind(Roadblock::accepted,0)==0;
    for(const auto& type:Responders::types)
        if(type.action==action)return reply.rfind(std::wstring(type.name)+L" dispatched.",0)==0;
    return false;
}
void noteServiceDispatch(Action action,unsigned requestShift,const std::wstring& reply){
    if(!serviceDispatched(action,reply))return;
    std::lock_guard<std::mutex> lock(gate);
    if(desired.duty && shift==requestShift)serviceDispatches.push_back(action);
}
// Quick keys. Resolve the same person the prompt showed, then reuse the normal
// Freeze, Cuff and Release paths. Never mid-arrest, in escort or in transport,
// and never another owner's prisoner.
// 0.7.0 Test #5: repeated cuff presses kept toggling. Presses during the arrest are remembered
// for that suspect; once cuffed, uncuffing waits until the key has rested cuffKeyRestMs, and
// every refused press restarts that wait.
constexpr ULONGLONG cuffKeyRestMs=1500;
std::wstring toggleCustody(bool cuffToggle,Ped me,Ped target,bool aimed,std::optional<unsigned> generation,unsigned surrenderMask){
    const auto pressedAt=GetTickCount64();
    if(stage==Custody::Arresting || resistance.variant){
        if(cuffToggle){cuffKeyDuringArrest=suspect;cuffKeyAt=pressedAt;}
        return L"Wait for the arrest to finish.";
    }
    const Action plain=cuffToggle?Action::Cuff:Action::Freeze;
    const auto context=contextFor(me);
    if(aimed && context.target!=target)return L"Target changed or out of reach.";
    Ped p=aimed?target:context.target;
    // 0.8.1: with nobody in focus this is the held prisoner. Seated or out of reach, they blocked both keys
    // for the person the officer stood beside.
    if(!aimed && !context.focus.valid() && IS_PED_ON_FOOT(me) && (stage==Custody::Seated || !closeTo(me,p,cuffToggle?2.5f:7.f)))p={};
    if(!p.valid())return custody(plain,me,{},false,{},generation,surrenderMask);
    if(!IS_PED_ON_FOOT(me) || !closeTo(me,p,cuffToggle?2.5f:7.f))return L"Target changed or out of reach.";
    auto* waiting=waitingFor(p);
    const bool moving=p==pickupSubject || p==pickupPassenger || transportEscort().person==p ||
        (p==suspect && (stage==Custody::Dragging || stage==Custody::Seated || custodyCarry.owns(p))) ||
        (waiting && waiting->car.valid());
    if(moving)return L"Prisoner is in escort or transport.";
    if(cuffToggle){
        if(waiting){
            if(waiting->owner!=me || !selectPrisoner(p,me))return L"Finish the current arrest or handoff first.";
        }else if(!(p==suspect && stage==Custody::Cuffed && officer==me)){
            if(IS_PED_CUFFED(p) || hasCustodyRestraint(p))return L"That person is not in your custody.";
            return custody(Action::Cuff,me,p,aimed,{},generation,surrenderMask);
        }
        if(cuffKeyDuringArrest==suspect && pressedAt-cuffKeyAt<cuffKeyRestMs){
            cuffKeyAt=pressedAt;
            fleetSample("Custody / quick key repeat ignored / cuffs kept");
            return L"Cuffs kept. Pause, then press again to release.";
        }
        const bool restrained=hasCustodyRestraint(suspect);
        release();
        if(restrained)queueUnitEvent(UnitEvent::Uncuff);
        fleetSample("Custody / quick key uncuffed");
        return L"Subject released.";
    }
    if(p==suspect && stage==Custody::Stopped && freezeOwnsTasks && officer==me){
        release();
        fleetSample("Custody / quick key freeze released");
        return L"Freeze released.";
    }
    if(auto* order=frozenSubject(p)){
        if(order->owner!=me)return L"That subject is already under an order.";
        const auto index=order-otherStops.data();
        endFreeze(*order,true);
        otherStops.erase(otherStops.begin()+index);
        fleetSample("Custody / quick key freeze released");
        return L"Freeze released.";
    }
    if(waiting || (p==suspect && stage!=Custody::Fled))return L"Subject is in custody. Use the cuff key.";
    return custody(Action::Freeze,me,p,aimed,{},generation,surrenderMask);
}
std::wstring act(Request r,Ped me,bool (*appearanceReady)(Vehicle)=::fleet::hasAppearance,unsigned surrenderMask=0) {
    if(!sameShift(r.shift)) return L"Go on duty first.";
    if(!exists(me) || IS_PED_DEAD_OR_DYING(me,FALSE)) return L"Player unavailable. Retry in free roam.";
    if(const wchar_t* changed=wheelStale(r)) return changed;
    if(k9Action(r.action)) return k9.command(r,me,GetTickCount64());
    if(r.action==Action::Partner) return aiPartner.toggle(me,r.shift);
    // A native Cuff row, one kept through a blink, or its Space fallback acts only on the person
    // frozen right now. Explicit Cuff keys and tackle do not come through here (fromFocus).
    if(r.fromFocus && r.action==Action::Cuff && !frozenNow(r.target)){
        fleetSample("Focus / cuff refused / person not frozen");
        return L"Order this person to freeze first.";
    }
    if(r.action==Action::GasService)return arrowGas.perform(me,r.doorCar);
    if(r.action==Action::FlashPattern || r.action==Action::CyclePattern)
        return requestPattern(dutySiren,me,lastFleetCar,r.action==Action::CyclePattern?0:r.key?r.key:lightPresetCount+1);
    if(r.action==Action::ToggleRadar){
        const auto car=radarCarFor(me);
        if(!car.valid() || car!=r.doorCar)return L"Take the driver seat of a patrol vehicle.";
        std::lock_guard<std::mutex> lock(gate);
        if(!desired.duty || r.shift!=shift)return {};
        scannerCar=scannerCar==car?Vehicle{}:car;
        currentLidar.reset();radarLock.reset();radarHad[0]=radarHad[1]={};lastScannedCar={};lastRearCar={};
        return scannerCar.valid()?L"ALPR and lidar on.":L"ALPR and lidar off.";
    }
    if(r.action==Action::LockRadar){
        std::lock_guard<std::mutex> lock(gate);
        if(!desired.duty || r.shift!=shift)return {};
        if(radarLock){radarLock.reset();return L"Radar lock released.";}
        if(!currentLidar)return L"Turn on the radar in your patrol car first.";
        const auto &front=currentLidar->front,&rear=currentLidar->rear;
        const bool back=rear.mph.value_or(0)>front.mph.value_or(0);
        const auto& fastest=back?rear:front;
        if(fastest.mph.value_or(0)<=0)return L"No moving vehicle on the radar.";
        radarLock=RadarLock{back,fastest};radarHad[back]=radarEchoes[back].car;
        return L"Locked "+std::to_wstring(*fastest.mph)+L" mph / "+(back?L"rear":L"front")+L" / "+(fastest.plate.empty()?L"plate unread":fastest.plate);
    }
    if(r.fromWorld || (r.fromField && (r.action==Action::MarkTowVehicle || !isAssistance(r.action)))){
        bool nativeAtDoor=false;
        if(r.fromWorld || r.action==Action::MarkTowVehicle) {
            std::lock_guard<std::mutex> lock(gate);
            if(!fieldInteractionsAllowed)return {};
            nativeAtDoor=r.action==Action::MarkTowVehicle && nativeTowEnabled;
        }
        const bool needsCar=r.action==Action::SearchVehicle || r.action==Action::MarkTowVehicle;
        auto fresh=resolveField(me,r.shift,needsCar?recoveryUnit.markCandidate(me):Vehicle{});
        if(r.fromWorld && r.action==Action::AskID && r.target==trafficStop.driver &&
           r.doorCar==trafficStop.vehicle && trafficStop.canInspectVehicle(me) && idEligible(me,r.target,nearReach) &&
           besideDriverWindow(me,r.target,r.doorCar))
            fresh={Action::AskID,r.target,r.doorCar,L"Request driver's license",r.shift,true};
        const bool personChoice=r.target.valid() && !r.doorCar.valid() &&
            (r.action==Action::AskID || r.action==Action::RequestEMS || r.action==Action::Coroner);
        if(!fresh.label || fresh.action!=r.action || fresh.ped!=r.target || fresh.car!=r.doorCar ||
           (r.fromWorld && !fresh.native && !nativeAtDoor && !personChoice))
            return L"Field target changed. Face the person or vehicle and try again.";
    }
    switch(r.action) {
        case Action::RequestGround: case Action::RequestAir: case Action::RequestEMS: case Action::RequestFire: {
            auto reply=responders.request(r.action,me,r.shift,appearanceReady,r.target,Responders::rollMontagne,
                                          r.action==Action::RequestGround && r.key==MotorcycleBackup);
            noteServiceDispatch(r.action,r.shift,reply);
            if(r.action==Action::RequestGround && !serviceDispatched(r.action,reply) &&
               !(r.key==MotorcycleBackup && !ridersOf(agency::selected.load()))) // nothing to try again for
                backupTransmission(r.shift,0,true);
            return reply;
        }
        case Action::Roadblock: {
            auto reply=roadblock.request(r.shift,GetTickCount64(),appearanceReady);
            noteServiceDispatch(r.action,r.shift,reply);
            return reply;
        }
        case Action::DismissResponders:
            if(roadblock.car.valid())roadblock.release("dismissed");
            return responders.request(r.action,me,r.shift,appearanceReady,r.target);
        case Action::Tow: case Action::Flatbed: case Action::Coroner: return recoveryUnit.request(r.action,me,r.shift,r.target,r.doorCar);
        case Action::CancelRecovery: return recoveryUnit.cancel();
        case Action::MarkTowVehicle: {
            auto response=recoveryUnit.mark(me,r.shift,r.doorCar,r.aimed);
            std::lock_guard<std::mutex> lock(gate);
            if(shift==r.shift && recoveryUnit.markedShift==shift)confirmedTowMark=recoveryUnit.marked;
            return response;
        }
        case Action::TakeBags: return evidenceDesk.takeBags(me,GetTickCount64());
        case Action::CollectEvidence: return evidenceDesk.collect(me,GetTickCount64());
        case Action::Photograph: return evidenceDesk.photograph(me,GetTickCount64());
        case Action::BreathTest: return breathTest(me,r.target);
        case Action::SceneStep: return activeScene?activeScene->takeStep(me):L"No scene to work on.";
        case Action::PlaceCone: return sceneProps.place(me,SceneProps::cone,r.shift);
        case Action::PlaceBarrier: return sceneProps.place(me,SceneProps::barrier,r.shift);
        case Action::ClearSceneProps: return sceneProps.removeAll();
        case Action::ServeTicket: return ticketDesk.serve(me,r.shift,GetTickCount64());
        case Action::Talk: case Action::TalkChoice: return talkAction(r,me,appearanceReady);
        default: break;
    }
    if(r.action==Action::AskID) return askID(me,r.target,r.shift,r.fromWorld || r.fromWheel); // both start with the radio closed
    if(r.action==Action::TrafficStop){
        const bool already=trafficStop.driver.valid();
        auto answer=trafficStop.start(me,r.shift,TrafficStop::fleeRoll,r.doorCar,r.target);
        // A fleeing driver is a pursuit: the siren stays as the player set it.
        if(!already && trafficStop.driver.valid() && !trafficStop.pursuit)dutySiren.signalStop(GetTickCount64(),2);
        return answer;
    }
    if(r.action==Action::EndTrafficStop) return trafficStop.end();
    if(r.action==Action::FindNewSpot){
        // wheelStale matched the pinned stop above; the stop may still have changed state since it was shown.
        if(!r.fromWheel || !trafficStop.canFindNewSpot(me))return L"The stopped vehicle cannot be moved right now.";
        if(r.stopPin){
            const auto pin=gps::activePin();
            if(!pin || std::hypot(pin->x-r.stopPin->x,pin->y-r.stopPin->y)>.5f)
                return L"GPS pin changed. No vehicle was moved.";
            return trafficStop.designateSpot(me,{pin->x,pin->y,position(trafficStop.vehicle).z,0});
        }
        return trafficStop.findNewSpot(me);
    }
    if(r.action==Action::ReadPlate || r.action==Action::RadioPlate) {
        auto target=TrafficStop::aheadOf(me,false).car;
        const bool stopNear=trafficStop.parked && exists(trafficStop.vehicle) && closeTo(me,trafficStop.vehicle,6.f);
        if(!target.valid() && stopNear)target=trafficStop.vehicle;
        // A stop wheel read (wheelStale checked the stop) takes the stop car in the same reach, not a car ahead.
        if(r.fromWheel && r.target.valid() && stopNear)target=trafficStop.vehicle;
        if(!target.valid()) return L"No vehicle directly ahead or stopped alongside.";
        if(r.fromWheel && target!=r.doorCar) return L"The vehicle ahead changed. Open the wheel again.";
        std::wstring plate;
        if(!readPlate(target,plate) || plate.empty()) return L"Plate unreadable. Enter the visible plate in the MDT.";
        auto reading=describePlate(target,plate);
        reading.radioOnly=r.action==Action::RadioPlate;
        reading.reportedStolen=target==buffaloLocator.vehicle;
        reading.driver=driverIn(target);
        reading.bulletin=patrolIntel.matches(r.shift,target,reading.plate);
        {std::lock_guard<std::mutex> lock(gate);
            if(isHitAndRun(desired.incident))reading.reportedStolen=false; // same scene, but the car is the driver's own
            if(desired.duty && r.shift==shift)scannedPlate=std::move(reading);}
        return L"Plate read: "+plate;
    }
    if(r.action==Action::SearchVehicle){
        // Not towable(): it refuses the last car the officer used and every car the mod holds, also the one that fled a stop.
        auto searchable=[&](Vehicle v){
            return exists(v) && vh::invoke<bool>(RecoveryUnit::isVehicle,v) && !MdcScreen::policeCar(v) && v!=reservedTransportCar() &&
                (!IS_ENTITY_A_MISSION_ENTITY(v) || offenderHolds(v) || v==trafficStop.vehicle || v==evidenceDesk.stopCar || v==incidentVehicle) &&
                IS_PED_ON_FOOT(me) && closeTo(me,v,5.f) && GET_ENTITY_SPEED(v)<=1.f;
        };
        const auto aimed=fieldTarget();
        if(r.doorCar.valid() && aimed!=r.doorCar && exists(aimed) && vh::invoke<bool>(RecoveryUnit::isVehicle,aimed))
            return L"Vehicle changed. Aim at the one to search and try again.";
        auto car=r.doorCar.valid()?r.doorCar:aimed;
        if(!r.doorCar.valid() && !searchable(car))car=searchable(evidenceDesk.stopCar)?evidenceDesk.stopCar:recoveryUnit.markCandidate(me);
        if((!car.valid() || car==trafficStop.vehicle) && trafficStop.canInspectVehicle(me))
            return trafficStop.inspect(r.action,me);
        if(!searchable(car))return L"Stand beside a stationary civilian vehicle to search it.";
        return searchVehicle(me,car);
    }
    if(r.action==Action::SearchOccupants ||
       r.action==Action::DriverOut || r.action==Action::PassengersOut) return trafficStop.inspect(r.action,me);
    Site site=SiteCount;
    switch(r.action) {
        case Action::Book: site=Jail; break;
        case Action::Spawn: site=MotorPool; break;
        case Action::Issue: site=Armory; break;
        case Action::Wear: site=Locker; break;
        case Action::NextLivery: case Action::Livery: case Action::LightBar:
        case Action::Paint: case Action::Equipment: case Action::SaveWheels: case Action::CycleWheels: site=Workshop; break;
        default: break;
    }
    if(site!=SiteCount) {
        if(site!=Jail && !sites[site].set) return std::wstring(siteNames[site])+L" location is unset in Florinida FR-station.ini.";
        if(!nearSite(site,position(me))) return std::wstring(L"Go to the ")+siteNames[site]+L" point.";
    }
    if(r.action==Action::Pickup || r.action==Action::Book) {
        if(r.action==Action::Pickup && transportUnit.car.valid())
            return pickupPassenger.valid()?L"Transport is taking a prisoner to intake.":L"Transport already assigned. Meet the car at the curb.";
        if(!r.target.valid() || (r.target!=suspect && !selectPrisoner(r.target,me)) || !hasCustodyRestraint(suspect)) return L"Booking subject changed. Select the prisoner again.";
        if(r.form.person<=0 || !r.form.charges || (r.form.charges&~mdt::criminalCharges()) ||
           !r.form.hearingMinutes || r.form.hearingMinutes>10080)
            return L"Select at least one criminal charge.";
        if(currentIntake.filed && (currentIntake.form.person!=r.form.person || currentIntake.form.charges!=r.form.charges)) return L"Charges already filed. Retry the original booking.";
        if(!currentIntake.filed) currentIntake.form=r.form;
        if(r.action==Action::Pickup){
            auto reply=transportUnit.request(me,r.shift,appearanceReady);
            noteServiceDispatch(Action::Pickup,r.shift,reply);
            return reply;
        }
    }
    if(site==Workshop) return workshop(r.action,me,r.key,appearanceReady);
    if(r.action==Action::Issue) return issue(me,static_cast<unsigned>(r.key));
    if(r.action==Action::Wear) return wear(me,r.key);
    if(r.action==Action::Spawn) {
        if(!vh::runtime.spawn) return L"Vehicle spawning unavailable in this runtime.";
        if(!canIssueKeys()) return L"Fleet ignition or ownership interface unavailable on this build.";
        if(!sites[MotorPoolSpawn].set) return L"Set MotorPoolSpawn in Florinida FR-station.ini.";
        auto p=sites[MotorPoolSpawn].p;
        Vector3 pad{p.x,p.y,p.z,0};
        auto trim=::fleet::trim(r.key);
        // A station of its own hands out a parked car, or issues in its marked bays: no guessed stalls.
        const auto* marked=ownStation();
        float heading=GET_ENTITY_HEADING(me);
        const auto freeBay=[&]{
            for(const auto& bay:marked->bays)
                if(surveyed(bay.p) && !vehicleAtPoint(bay.p,1.2f) && clearFleetPad(r.key,bay.p,bay.heading)){pad=bay.p;heading=bay.heading;return true;}
            fleetSample("Fleet / station / every bay blocked");
            return false;
        };
        if(trim && vh::runtime.exists(getPart) && vh::runtime.exists(modelOf)){
            const auto parked=stationVehicle(me,pad,*trim,appearanceReady);
            if(parked.valid() && exists(parked) && sameShift(r.shift) && RecoveryUnit::emptyVehicle(parked)){
                applyFleetKeys(parked);
                SET_PED_INTO_VEHICLE(me,parked,-1);
                for(int frame=0;frame<30 && exists(parked);++frame){
                    if(GET_PED_IN_VEHICLE_SEAT(parked,-1)==me){
                        if(trim->model==::fleet::marked[0].model)observeStationLowline(parked);
                        if(trim->model==::fleet::montagne.model){
                            char note[160];
                            sprintf_s(note,"Fleet / station Montagne / asset %016llX / paint %08X / wheels %08X / decal %08X / emergency %08X",
                                vh::invoke<uint64_t>(modelOf,parked),installedPaint(parked),fittedSlot(parked,rimSlot),
                                montagnePart(parked,liverySlot),montagnePart(parked,::fleet::emergencySlot));
                            fleetSample(note);
                        }
                        lastFleetCar=parked;
                        keyDeliveries.push_back({parked,GetTickCount64(),0,r.shift,false});
                        fleetSample("Fleet / issued parked station unit / native kit retained");
                        return L"Station patrol vehicle ready. Original police kit retained.";
                    }
                    vh::runtime.wait(0);
                }
                return L"Station vehicle selected. Driver seat unconfirmed.";
            }
        }
        if(distance(position(me),pad)<2.f) return L"Step clear of the vehicle pad.";
        if(!marked && vehicleAtPoint(pad,1.2f)){
            std::vector<Vehicle> anchors;
            if(!stationPad(pad) || !readNearbyVehicles(me,anchors) || anchors.empty())return L"Vehicle pad occupied.";
        }
        FleetModel model(r.key);
        const bool loaded=model.wait(r.shift);
        if(!sameShift(r.shift) || PLAYER_PED_ID()!=me || !exists(me) || IS_PED_DEAD_OR_DYING(me,FALSE))
            return L"Vehicle request cancelled. Officer unavailable.";
        if(!loaded) return L"Fleet model did not load. Select another vehicle or retry.";
        if(!nearSite(MotorPool,position(me))) return L"Vehicle request cancelled. Return to the pickup.";
        if(distance(position(me),pad)<2.f)return L"Step clear of the vehicle pad.";
        Vehicle car{};
        if(trim) {
            for(auto native:{installPart,getPart,applyFactoryPreset,muteVehicleSirens,0x73B58F071DF56F62ull,0xF7D1A79123E63D77ull})
                if(!vh::runtime.exists(native)) return L"Marked vehicle equipment unavailable in this build.";
        }
        // Align with the closest parked car in this row, independent of the
        // direction the officer happens to face while using the handset.
        float nearest=9.f;
        std::vector<Vehicle> row;
        std::vector<FleetBay> parkedRow;
        if(marked){
            if(!freeBay())return L"Vehicle pad blocked. Move the cars outside the motor pool.";
        }else readNearbyVehicles(me,row);
        for(auto other:row){
            if(!exists(other) || GET_ENTITY_SPEED(other)>.15f)continue;
            const auto at=position(other);
            const auto d=distance(pad,at);
            if(d<21.f && std::abs(at.z-pad.z)<1.5f && parkedRow.size()<24 &&
               IS_VEHICLE_SEAT_FREE(other,-1) && !IS_ENTITY_DEAD(other)){
                const float yaw=GET_ENTITY_HEADING(other);
                if(std::isfinite(yaw))parkedRow.push_back({at,yaw});
            }
            if(d>=nearest)continue;
            const auto local=GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(other,pad);
            if(std::abs(local.y)>1.7f || std::abs(local.x)<2.f)continue;
            heading=GET_ENTITY_HEADING(other);nearest=d;
        }
        if(!marked && (vehicleAtPoint(pad,1.2f) || !clearFleetPad(r.key,pad,heading))){
            const auto choices=adjacentBays(pad,parkedRow);
            bool found=false;
            for(auto bay:choices){
                auto& spot=bay.point;
                if(distance(position(me),spot)<3.5f || vehicleAtPoint(spot,1.2f) ||
                   !RecoveryUnit::ground(spot,spot.z) || std::abs(spot.z-pad.z)>.75f ||
                   GET_INTERIOR_AT_COORDS(spot) || !clearFleetPad(r.key,spot,bay.heading))continue;
                bool level=true;
                const float x=std::cos(bay.heading),y=std::sin(bay.heading);
                for(float side:{-.8f,.8f})for(float along:{-1.9f,1.9f}){
                    const Vector3 wheel{spot.x+x*side-y*along,spot.y+y*side+x*along,spot.z,0};
                    float floor=0;
                    if(!RecoveryUnit::ground(wheel,floor) || std::abs(floor-spot.z)>.3f)level=false;
                }
                if(!level)continue;
                pad=spot;heading=bay.heading;found=true;break;
            }
            char note[160];
            sprintf_s(note,"Fleet / primary pad blocked / parked %zu / candidate bays %zu / %s",
                parkedRow.size(),choices.size(),found?"alternate bay clear":"none clear");
            fleetSample(note);
            if(!found)return L"Vehicle pad blocked. No clear parking space confirmed.";
        }
        if(!vh::runtime.spawn(r.key,pad,heading,&car) || !exists(car))
            return L"The game declined this vehicle model.";
        // Remove only our own fresh, empty unit. An occupied car is never deleted.
        auto discard=[&]{
            if(!exists(car))return;
            const int seats=GET_VEHICLE_MAX_NUMBER_OF_PASSENGERS(car);
            bool empty=seats>=0 && seats<=64;
            for(int seat=-1;empty && seat<seats;++seat)empty=IS_VEHICLE_SEAT_FREE(car,seat)!=0;
            if(!empty){fleetSample("Fleet / rejected unit occupied / left in place");return;}
            vh::invoke<void>(0xF7D1A79123E63D77ull,car,TRUE,TRUE);
            auto ownedCar=car;
            vh::invoke<void>(0x73B58F071DF56F62ull,&ownedCar);
        };
        const bool montagneUnit=trim==&::fleet::montagne;
        // 0.7.0 Test #11: 3 of 3 fresh Lowlines read primary 0 after the 25A217E7 kit (as Tests 33/35 backup),
        // all whites unconfirmed, and were issued black. Backup Lowlines kept 07446F7B / BE2AB100 via the station fit.
        const bool lowlineUnit=trim==&::fleet::marked[0];
        // 0.8.2 test 3: the Granger's F6263CCA kit did the same.
        const bool stationModel=montagneUnit || lowlineUnit || trim==&::fleet::hamlet[0] || trim==&::fleet::hamlet[1] || (trim && trim->agency);
        const auto fullName=stationModel?Responders::unitName(trim):std::string();
        const char* unitName=fullName.c_str();
        bool stationFit=false;
        if(stationModel){
            // 0.7.0 Test #3: the B6213FB3 trainer base left primary 0 (black) on 3 of 3 units.
            // Backup Montagnes kept their spawn paint and verified 07446F7B / FEC0D8CA / 82A28E34
            // via the station fit: paint swap plus individual parts, no whole-kit preset.
            char preNote[128];
            sprintf_s(preNote,"Fleet / %s / spawn primary %08X / before fit",unitName,installedPaint(car));
            fleetSample(preNote);
            stationFit=Responders::fitStationUnit(car,*trim,r.shift,appearanceReady);
            size_t baseFitted=0,odd=0;
            for(const auto& [slot,part]:trim->base){
                const auto now=fittedSlot(car,slot);
                if(now==part || (!part && now==slot)){++baseFitted;continue;}
                char wrong[160];
                sprintf_s(wrong,"Fleet / %s / slot %08X has %08X / wanted %08X",unitName,slot,now,part);
                if(++odd<=12)fleetSample(wrong);
            }
            char fitNote[200];
            sprintf_s(fitNote,"Fleet / %s / station fit %d / primary %08X / police base %d of %zu / roof %08X",unitName,int(stationFit),installedPaint(car),int(baseFitted),trim->base.size(),fittedSlot(car,roofSlot));
            fleetSample(fitNote);
            if(stationFit && !trim->livery && !trim->bike())copyDisplay(me,car,*trim);
            if(stationFit){
                // Saved wheel choice replaces the station rim only if it confirms.
                const auto savedRim=observedFleetRim(*trim);
                const auto stationRimFitted=fittedSlot(car,rimSlot);
                if(savedRim && stationRimFitted!=savedRim && stationRimFitted && stationRimFitted!=rimSlot && vh::runtime.exists(removePart)){
                    vh::invoke<void>(removePart,car,stationRimFitted);
                    vh::invoke<void>(installPart,car,savedRim,FALSE);
                    bool held=false;
                    for(int frame=0;frame<30 && exists(car) && !held;++frame){held=fittedSlot(car,rimSlot)==savedRim;if(!held)vh::runtime.wait(0);}
                    if(!held && exists(car)){
                        if(fittedSlot(car,rimSlot)==0 || fittedSlot(car,rimSlot)==rimSlot)vh::invoke<void>(installPart,car,stationRimFitted,FALSE);
                        char wheelNote[128];
                        sprintf_s(wheelNote,"Fleet / %s / saved wheels unconfirmed / station wheels kept",unitName);
                        fleetSample(wheelNote);
                    }
                }
            }
        }
        if(trim && !stationFit && (trim->agency || !fitMarkedTrim(car,*trim,appearanceReady,stationPreset))) {
            discard();
            return L"Game did not confirm the factory police kit, wheels, livery and light bar.";
        }
        // Remember what was just confirmed, for the checks after seating. Wheels
        // are left out: the officer's saved choice may replace the station rim.
        std::array<DeliveryPart,6> handover{};
        if(trim){
            handover[0]={liverySlot,stationFit?::fleet::stationDecal(*trim):montagneUnit?montagnePart(car,liverySlot):trim->livery};
            handover[1]={roofSlot,trim->bar};
            if(stationFit || montagnePart(car,::fleet::emergencySlot)==trim->lights)
                handover[2]={::fleet::emergencySlot,trim->lights};
            size_t entry=3;
            for(const auto& [slot,part]:Responders::stationExtras)
                if(entry<handover.size() && fittedSlot(car,slot)==part)handover[entry++]={slot,part};
        }
        vh::invoke<void>(0x37B27ED0E86B4B03ull,car,TRUE);
        // Players reported dead headlights: hand the lamps back to the game, switched on and on automatic.
        if(vh::runtime.exists(0xE2F865451423ED79ull))vh::invoke<void>(0xE2F865451423ED79ull,car,TRUE);
        if(vh::runtime.exists(0x6AD351829D60F5F1ull))vh::invoke<void>(0x6AD351829D60F5F1ull,car,0);
        {   // The game sells headlights as a car part. No recipe names one, so the log says what this car has.
            char lampNote[80];sprintf_s(lampNote,"Fleet / headlight part %08X",fittedSlot(car,0xDBA01671u));fleetSample(lampNote);
        }
        unsigned whiteItem=0;
        // A missing initial PAINT1 does not establish white. Fit a validated
        // white item to spawned units. Parked station cars bypass this path.
        if(trim==&::fleet::marked[0] && stationWhite && !isPatrolWhite(installedPaint(car)) &&
           vh::runtime.exists(removePart) && fitPrimaryPaintItem(car,stationWhite))whiteItem=stationWhite;
        // Both KL kits and the trainer base list the same primary item.
        // On Test 21 a slot-only read returned zero and we fitted two
        // unrelated whites before trying that item, all before driver entry.
        const bool montagne=trim==&::fleet::montagne;
        constexpr unsigned klWhite=::fleet::stationPaint;
        const bool factoryWhite=montagne && vh::runtime.exists(itemSlot) &&
            vh::invoke<unsigned>(itemSlot,klWhite)==primaryPaintSlot && isPatrolWhite(klWhite);
        if(factoryWhite){
            const auto current=installedPaint(car);
            const auto factory=::fleet::factoryColour(car);
            char detail[128];
            sprintf_s(detail,"Fleet / Montagne / primary %08X / equipped list %08X / expected %08X",current,factory,klWhite);
            fleetSample(detail);
            if(isPatrolWhite(current))whiteItem=current;
            else if(fleetPalette[0].empty())readFleetPalette(true);
        }
        const bool stockPaint=!trim || trim->finish!=&::fleet::white || whiteItem || (!factoryWhite && fitFleetPaint(car,0,&whiteItem));
        if(stationModel){
            // 0.7.0 Test #3 (Montagne) and Test #11 (Lowline): units handed out black (primary 0) and the deferred
            // white never confirmed. Never hand out either without patrol white, briefly bounded.
            const auto coloured=[&]{const auto item=installedPaint(car);return trim->finish==&::fleet::white?isPatrolWhite(item):item==trim->paint();};
            bool whiteRead=false;
            for(int frame=0;frame<30 && exists(car) && sameShift(r.shift) && !whiteRead;++frame){
                whiteRead=coloured();
                if(!whiteRead)vh::runtime.wait(0);
            }
            if(!whiteRead && trim->bike()){
                char colourNote[160];
                sprintf_s(colourNote,"Fleet / %s / paint unconfirmed / primary %08X / expected %08X",unitName,exists(car)?installedPaint(car):0u,trim->paint());
                fleetSample(colourNote); // its decal and lights are confirmed
            }else if(!whiteRead){
                char rejectNote[180];
                sprintf_s(rejectNote,"Fleet / %s / rejected / primary %08X / expected %08X / station fit %d",
                    unitName,exists(car)?installedPaint(car):0u,trim->paint(),int(stationFit));
                fleetSample(rejectNote);
                discard();
                return L"Game did not confirm patrol "+std::wstring(trim->finish->name)+L" on this "+(trim->agency?trim->label:montagneUnit?L"Montagne":lowlineUnit?L"Lowline":
                    trim==&::fleet::hamlet[0]?L"Stanier":L"Granger")+L". Request the vehicle again.";
            }
            if(whiteRead){
                char whiteNote[160];
                sprintf_s(whiteNote,"Fleet / %s / %ls confirmed / primary %08X / station fit %d",unitName,trim->finish->name,installedPaint(car),int(stationFit));
                fleetSample(whiteNote);
            }
        }
        if(!sameShift(r.shift) || PLAYER_PED_ID()!=me || !exists(me) || IS_PED_DEAD_OR_DYING(me,FALSE) || !exists(car))
            return L"Vehicle on pad. Officer unavailable for pickup.";
        constexpr int driver=-1;
        if(!IS_VEHICLE_SEAT_FREE(car,driver)) return L"Vehicle on pad. Driver seat occupied.";
        lastFleetCar=car;
        applyFleetKeys(car);
        keyDeliveries.push_back({car,GetTickCount64(),0,r.shift,trim && trim->finish==&::fleet::white,factoryWhite?klWhite:whiteItem,0,0,stationModel,handover});
        SET_PED_INTO_VEHICLE(me,car,driver);
        for(int frame=0;frame<30 && exists(car);++frame) {
            if(GET_PED_IN_VEHICLE_SEAT(car,driver)==me) return stockPaint?L"Vehicle ready. You are in the driver seat.":L"Vehicle issued. Rechecking patrol white.";
            vh::runtime.wait(0);
        }
        return L"Driver seat unconfirmed. Check the vehicle pad.";
    }
    if(r.action==Action::ToggleFreeze || r.action==Action::ToggleCuff)
        return toggleCustody(r.action==Action::ToggleCuff,me,r.target,r.aimed,r.shift,surrenderMask);
    if(r.action==Action::Tackle)return tackleCommand(me,r.target,r.aimed);
    // The next locker tick toggles it and logs why if refused; no HUD text.
    if(r.action==Action::ReadyStance){lockerVisual.readyRequest=true;return {};}
    return custody(r.action,me,r.target,r.aimed,{r.doorCar,static_cast<int>(r.key)},r.shift,surrenderMask,r.fromWheel);
}
// The custody choices the focus rows and presses read. 0.7.0 Test 8: these ran 60 ms apart and AFTER
// the focus poll, so a fresh ID hint met the previous (or a retained prisoner's) choices and the group
// was built with Request ID alone. Run right after each guard.sample with that sample's focus entity.
void refreshChoices(Ped me,std::optional<Entity> sampled,unsigned generation,bool duty){
    auto context=duty?contextFor(me,sampled):Context{};
    const bool riding=duty && ((stage==Custody::Seated && closeTo(me,suspect,15.f)) ||
        std::any_of(waitingPrisoners.begin(),waitingPrisoners.end(),[&](const auto& prior){
            return prior.owner==me && prior.car.valid() && closeTo(me,prior.person,15.f);}));
    std::lock_guard<std::mutex> lock(gate);
    prisonerInCar=riding;
    choiceFocus=context.focus;
    if(sampled || !duty)hintFocus=duty?*sampled:Entity{};
    fledSubject=duty && stage==Custody::Fled?suspect:Ped{};
    idSubject=(stage==Custody::Stopped || stage==Custody::Cuffed || stage==Custody::Dragging || stage==Custody::Seated)?suspect:trafficStop.contact;
    intakeSubject=(stage==Custody::Cuffed || stage==Custody::Dragging || stage==Custody::Seated)?suspect:Ped{};
    intakeCandidates.clear();
    if(duty && intakeSubject.valid())intakeCandidates.push_back(intakeSubject);
    if(duty && canSelectFrozen(me)){
        for(const auto& prior:waitingPrisoners)
            if(prior.owner==me)intakeCandidates.push_back(prior.person);
        if(waitingFor(context.target))intakeSubject=context.target;
        if(waitingFor(context.focus))idSubject=context.focus;
    }
    idShift=generation;
    highlighted=context.target; highlightedCar=context.door.car;
    aimOptions=desired.duty?context.mask:0;
}
// The shown row's person dropped out of focus and nobody else took it. Their rows stay for the group's short
// hold and keep naming them. A Cuff row needs their freeze to still stand; a casualty prompt never waits.
bool focusBlink(const FieldHint& hint,const FieldHint& shown){
    if(!shown.ped.valid() || stage==Custody::Arresting || tackle.step!=Tackle::Step::None ||
       hint.action==Action::RequestEMS || hint.action==Action::Coroner)return false;
    if(choiceFocus.valid() || (hintFocus.valid() && hintFocus!=shown.ped))return false;
    return shown.action!=Action::Cuff || frozenNow(shown.ped);
}
// The native Talk row, only where H would open a conversation now. A fled subject refuses to talk
// (willingToTalk), so the row is not offered until they are frozen.
bool talkOffered(const FieldHint& hint){
    std::lock_guard<std::mutex> lock(gate);
    return talkKeyAllowed && hint.action==Action::AskID && !hint.native && hint.ped.valid() &&
        !(stage==Custody::Fled && hint.ped==suspect) && stage!=Custody::Arresting &&
        tackle.step==Tackle::Step::None && !resistance.variant;
}
// Who a focus-group press may act on (nullptr: accept). 0.7.0 Test #9: a person shown with Request ID
// alone is usually absent from the custody choices, so "press ped != choices ped" dropped every ID/Talk
// key fallback. Request ID and Talk (native row or F/R key) need the live ID hint for that same person
// AND that person as the direct focus now. Freeze/Cuff keys need the person in the current choices
// (custody() re-checks). Keys never act mid-jump or while entering or in a vehicle (F also enters cars).
const char* focusPressRefusal(Ped me,const FieldHint& press,bool fromKey,const FieldHint& hint,const TargetPrompt& choices){
    // IS_PED_JUMPING, Series X Native-reference.csv:618 (corroborated); GET_VEHICLE_PED_IS_USING(...,FALSE)
    // as native-custody.inc outsideVehicle.
    constexpr uint64_t pedJumping=0xFF5F4068312543A6ull,usingVehicle=0xE5D157829F6B52FEull;
    if(press.action==Action::AskID || press.action==Action::Talk){
        if(hint.action!=Action::AskID || hint.native || hint.ped!=press.ped || hint.generation!=press.generation)
            return "not the live ID target";
        if(fieldTarget()!=press.ped)return "not the direct focus";
    }else if(fromKey && press.ped!=choices.ped){
        return choices.ped.valid()?"focus moved to another person":"focus lost or menu up";
    }
    if(!fromKey)return nullptr;
    if(!vh::runtime.exists(pedJumping) || vh::invoke<bool>(pedJumping,me))return "jumping";
    if(!vh::runtime.exists(usingVehicle) || GET_VEHICLE_PED_IS_USING(me,FALSE).valid())return "entering or in a vehicle";
    return nullptr;
}
#include "patrol/claims.inc"
#include "patrol/voice-facts.inc"
void run() {
    activeScene=nullptr;
    { std::lock_guard<std::mutex> lock(gate); online=true; }
    bool firstPlayer=true;
    Marker callMarker,prisonMarker,jailMarker,motorPoolMarker,lockerMarker,armoryMarker,workshopMarker,dutyMarker;
    StationMap stationMap;
    CallScene scene;
    PriorityScene priority; activeScene=&priority; scriptThread=GetCurrentThreadId();
    struct SceneScope{~SceneScope(){activeScene=nullptr;}} sceneScope; // a fault unwinds this script
    ShopDoors shopDoors;
    RoadsideSurvey roadside;
    WorldInteraction interaction; FocusActions focusActions;
    AutoRestore autoRestore;
    unsigned lastShift=0;
    ULONGLONG refresh=0,nextAim=0,nextPriority=0;
    uint64_t lastMissing=0;
    fleetSample(gps::guardWorldText()?"World text guard / on":"World text guard / unavailable in this build"); // before loading in beside the station
    unsigned guardSeen=0,guardLines=0;
    ULONGLONG guardNext=0;
    for(;;) {
        Dispatch now;
        std::optional<Request> job;
        unsigned generation;
        { std::lock_guard<std::mutex> lock(gate); now=desired; generation=shift; processing=job=std::exchange(pending,{}); }
        patrolBeat=GetTickCount64();patrolStep="shift and traffic stop";
        try {
            bool shiftChanged=lastShift!=generation;
            if(shiftChanged) {
                releaseAll();
                lastDrivenCar={};scannerCar={};lastShift=generation;
            }
            auto me=PLAYER_PED_ID();
            if(firstPlayer && me.valid()){
                fleetSample("Runtime / patrol script received player");
                firstPlayer=false;
            }
            trafficStop.update(me,now.duty,generation);
            autoRestore.update(wardrobe,me,now.duty,GetTickCount64(),refresh);
            if(now.duty && jasonLocker.owner.valid())jasonLocker.maintain(wardrobe,me,GetTickCount64());
            // Holster key, ride/exit belt restore: FFR's actual on-duty locker outfit only (station police ped, or
            // Jason/Lucia while dressed and not being restored), never with the radio or tablet up.
            const bool dutyOutfit=me.valid() && ((uniformPed.valid() && me==uniformPed) ||
                                    (jasonLocker.owner.valid() && me==jasonLocker.owner &&
                                     jasonLocker.dutyLook!=JasonLocker::none && !jasonLocker.restoring));
            dutyOutfitGate.store(now.duty && !shiftChanged && dutyOutfit);
            lockerVisual.update(me,now.duty && !shiftChanged,GetTickCount64(),wearsLockerUniform(me),dutyOutfit,
                                gearVisual.item!=GearVisual::None || gearVisual.tabletProp.valid());
            gearVisual.update(me,now.duty && !shiftChanged,GetTickCount64());
            patrolStep="custody";
            monitor(me);
            static ULONGLONG nextSides=0;
            if(now.duty && GetTickCount64()>=nextSides){
                nextSides=GetTickCount64()+1000;
                try{rememberSide(suspect,now);rememberSide(trafficStop.driver,now);}catch(const vh::Missing&){}
            }
            if(now.duty && stage==Custody::Arresting)custodyClips.guardMovement(me,GetTickCount64(),arrestPreparing(me));
            if(now.duty)tackle.guard(me);

            patrolStep="focus and prompts";
            static ULONGLONG nextTowHint=0;
            static CasualtyGuard guard;
            std::optional<Entity> sampledFocus;
            if(shiftChanged || !now.duty)guard={};
            if(GetTickCount64()>=nextTowHint){
                nextTowHint=GetTickCount64()+180;
                Vehicle found{},driverCar{};
                try{if(now.duty)driverCar=radarCarFor(me);}catch(const vh::Missing&){}
                FieldHint hint{};
                std::optional<Vehicle> plateAhead; // this sample only
                try{if(now.duty)hint=guard.sample(me,generation,found,priority.nearCasualty(me),GetTickCount64(),&sampledFocus,&plateAhead);}
                catch(const vh::Missing&){found={};}
                // H may open a conversation with the same conscious, injured person on foot.
                bool talkable=false;
                try{talkable=talkableCasualty(me,hint,now,generation);}
                catch(const vh::Missing&){talkable=false;}
                WheelState wheel{generation};
                try{if(now.duty)wheel=wheelSnapshot(me,generation,plateAhead);}catch(const vh::Missing&){wheel={generation};}
                std::lock_guard<std::mutex> lock(gate);towHintCar=found;towHintShift=generation;currentFieldHint=hint;
                fieldHintTalkable=talkable;wheelState=wheel;
                if(generation==shift)radarDriver=driverCar;
            }
            // Same focus entity as the ID hint on a sample tick; otherwise every 60 ms as before.
            if(sampledFocus || GetTickCount64()>=nextAim){
                nextAim=GetTickCount64()+60;
                refreshChoices(me,sampledFocus,generation,now.duty);
            }
            FieldHint worldTarget{};
            TargetPrompt choices{};
            {
                std::lock_guard<std::mutex> lock(gate);
                if(fieldInteractionsAllowed && !busy && desired.duty && generation==shift){
                    if(currentFieldHint.generation==shift)worldTarget=currentFieldHint;
                    if(idShift==shift)choices={aimOptions,highlighted,highlightedCar};
                }
                if(worldTarget.action==Action::MarkTowVehicle && nativeTowEnabled)worldTarget.native=true;
            }
            // 0.7.0 Test 7 (00:40:40, 00:40:55): B45525E9 registered and the stack gained Talk on R (no H;
            // Test 6's two-row stack had none). The row stays for the person H would talk to now (talkFocus
            // is this same hint), with or without Freeze; focus-actions puts it only beside that person's
            // Request ID row. R or its completion hands Talk to the H dialogue path; H stays the radio hook.
            const bool talkRow=talkOffered(worldTarget);
            const auto tick=GetTickCount64();
            auto pressed=interaction.poll(worldTarget,tick);
            focusActions.blink=focusBlink(worldTarget,focusActions.shown[0]);
            auto secondPress=focusActions.poll(worldTarget,choices,generation,tick,promptLabel::set,talkRow);
            // Every focus-group press is revalidated here; each drop names its reason.
            if(secondPress){
                const bool fromKey=focusActions.fromSpace;
                if(const char* why=focusPressRefusal(me,*secondPress,fromKey,worldTarget,choices)){
                    fleetSample((std::string(fromKey?"Focus / key fallback dropped / ":"Focus / native press dropped / ")+
                                 FocusActions::name(secondPress->action)+" / "+why).c_str());
                    secondPress.reset();
                }
            }
            if(!pressed)pressed=secondPress;
            {
                std::lock_guard<std::mutex> lock(gate);
                grantedTow=interaction.shown.action==Action::MarkTowVehicle?interaction.shown:FieldHint{};
                if(pressed && fieldInteractionsAllowed && !busy && desired.duty && pressed->generation==shift){
                    const auto action=pressed->action;
                    if(action==Action::Talk){
                        // The radio opens the same dialogue as physical H, once, after its own live check.
                        nativeTalk=*pressed;nativeTalkAt=tick;
                        sampleLocked("Focus / Talk / handed to dialogue");
                    }else if(flagsFor(action)){
                        // One press, one request. A row kept through a prompt blink may meet a
                        // momentary mask: custody() re-checks the live context itself. Only a
                        // different focused person drops the press, and says so.
                        if(pressed->ped==highlighted || !highlighted.valid() || focusBlink(worldTarget,*pressed))
                            enqueueLocked({action,0,shift,pressed->ped,true,{},{},false,false,true});
                        else sampleLocked("Focus / press dropped / focus moved to another person");
                    }else if(action!=Action::MarkTowVehicle || currentFieldHint.native || nativeTowEnabled)
                        enqueueLocked({action,0,shift,pressed->ped,true,pressed->car,{},true,true});
                }
            }
            const bool sameCall=now.accepted && priority.assignment==now.assignment && priority.generation==generation;
            patrolStep="conversation";
            monitorTalk(me,now,generation,sameCall?priority.clerk:Ped{},sameCall?priority.talkableShopMask():0,
                        sameCall && priority.bananaShop());
            if(job)patrolStep="player action";
            if(job) {auto answer=act(*job,me,::fleet::hasAppearance,sameCall?priority.surrenderMask:0);if(!answer.empty()){
                if(isAssistance(job->action))reportUnit(std::move(answer));else report(std::move(answer));
            }}
            patrolStep="station and calls";
            if(GetTickCount64()>=refresh) {
                serviceTeleportGround();
                finishFleetKeys(GetTickCount64());
                scanTraffic(me,now.duty,generation);
                refresh=GetTickCount64()+500;
                if(now.duty && exists(me)) rememberDriver(me);
                {
                    const bool located=exists(me);
                    const bool prisoner=now.duty && (!waitingPrisoners.empty() || (suspect.valid() &&
                        (stage==Custody::Cuffed || stage==Custody::Dragging || stage==Custody::Seated)));
                    stationMap.update(located,located?position(me):Vector3{},now.duty,prisoner,
                                      motorPoolMarker,workshopMarker,lockerMarker,armoryMarker,jailMarker,dutyMarker);
                    prisonMarker.place("Leonida State Prison",statePrison,style("blip_style_store"),style("blip_lock"),colorWhite,serviceScale);
                }
                arrowGas.update(me,now.duty,generation);
                scene.update(now,generation,me);
                transportUnit.update(me,now.duty,generation);
                roadside.update(now,generation,me);
                const auto* location=now.duty?townStopById(now.incident):nullptr;
                callMarker.update(location && !now.onScene?location->mapLabel:"",{now.point.x,now.point.y,0,0},"blip_style_objective",true);
            }
        } catch(const vh::Missing& missing) {
            wchar_t detail[120];
            swprintf_s(detail,L"Patrol interface %016llX unavailable.",missing.id);
            if(job || lastMissing!=missing.id) report(detail);
            lastMissing=missing.id;
        }
        if(job) { std::lock_guard<std::mutex> lock(gate);completeRequestLocked(); }
        patrolStep="K9 and roadblock";
        // K9: no natives without a dog except a 200 ms focus read on duty. A missing native ends the K9 only.
        try { k9.tick(PLAYER_PED_ID(),now.duty,generation,GetTickCount64()); }
        catch(const vh::Missing& missing) {
            k9.unavailable();
            if(lastMissing!=missing.id)reportUnit(L"K9 unavailable on this build.");
            lastMissing=missing.id;
        }
        try { aiPartner.tick(PLAYER_PED_ID(),now.duty,generation,GetTickCount64()); }
        catch(const vh::Missing& missing) {
            try{aiPartner.end("function missing");}catch(const vh::Missing&){}
            if(lastMissing!=missing.id)reportUnit(L"Partner unavailable on this build.");
            lastMissing=missing.id;
        }
        try{sceneOfficer.tick(PLAYER_PED_ID(),GetTickCount64());}catch(const vh::Missing&){}
        try{roadSurvey.tick(GetTickCount64());}catch(const vh::Missing&){} // tick() checked every native first
        if(roadblock.car.valid()){
            try { roadblock.tick(now.duty,generation,priority,GetTickCount64()); }
            catch(const vh::Missing& missing){
                if(lastMissing!=missing.id)reportUnit(L"Roadblock unavailable on this build.");
                lastMissing=missing.id;
                roadblock.clear();
            }
        }
        // Animate the winch independently of the 500 ms dispatch cadence.
        if(recoveryUnit.phase==RecoveryUnit::Phase::Winching && GetTickCount64()<nextPriority){
            try{recoveryUnit.update(PLAYER_PED_ID(),now.duty,generation);}
            catch(const vh::Missing& missing){
                if(lastMissing!=missing.id)reportUnit(L"Winch interface unavailable.");
                lastMissing=missing.id;
            }
        }
        try{responders.logShots(PLAYER_PED_ID(),now.duty,generation,GetTickCount64());}
        catch(const vh::Missing&){} // a log line only
        // Ground backup shot checks only. The responder loop keeps its 500 ms cadence below.
        if(now.duty && GetTickCount64()<nextPriority){
            try{responders.watchFire(PLAYER_PED_ID(),now.duty,generation,GetTickCount64());}
            catch(const vh::Missing& missing){
                if(lastMissing!=missing.id)fleetSample("Backup / fast shot watch unavailable");
                lastMissing=missing.id;
            }
        }
        patrolStep="units and scene";
        // A station blip, custody action, or optional service can lack a native
        // without preventing the dispatch actors from loading on approach.
        if(GetTickCount64()>=nextPriority) {
            nextPriority=GetTickCount64()+500;
            try { shopDoors.update(PLAYER_PED_ID(),now.duty,generation); }
            catch(const vh::Missing& missing) {
                if(!shopDoors.missing)ShopDoors::trace("native unavailable",missing.id);
                shopDoors.missing=true;
            }
            for(bool recovery:{false,true}) {
                try {
                    if(recovery) {
                        recoveryUnit.update(PLAYER_PED_ID(),now.duty,generation);
                        std::lock_guard<std::mutex> lock(gate);
                        if(shift==generation)confirmedTowMark=recoveryUnit.markedShift==shift?recoveryUnit.marked:Vehicle{};
                    }
                    else {responders.update(PLAYER_PED_ID(),now.duty,generation);releaseEmsHeld(now.duty);}
                } catch(const vh::Missing& missing) {
                    if(lastMissing!=missing.id) {report(L"A service interface is unavailable on this build.");lastMissing=missing.id;}
                }
            }
            try {
                { std::lock_guard<std::mutex> lock(gate); now=desired; generation=shift; }
                if(priority.call || (now.accepted && now.duty))
                    priority.update(now,generation,PLAYER_PED_ID());
            } catch(const vh::Missing& missing) {
                if(priority.call && priority.current())
                    priority.publish(L"Scene interface unavailable on this build. Request relief.");
                if(lastMissing!=missing.id) {
                    wchar_t detail[120];
                    swprintf_s(detail,L"Dispatch interface %016llX unavailable.",missing.id);
                    report(detail);
                    lastMissing=missing.id;
                }
            }
            try {
                patrolIntel.tick(PLAYER_PED_ID(),now.duty,generation,priority,GetTickCount64());
            } catch(const vh::Missing& missing) {
                if(lastMissing!=missing.id){fleetSample("Patrol intel / unavailable interface");lastMissing=missing.id;}
            }
            try {
                const bool freePatrol=!now.accepted && !priority.call && !trafficStop.driver.valid() && stage==Custody::None;
                if(now.duty)gameEvents.tick(GetTickCount64(),freePatrol);
                badDrivers.tick(PLAYER_PED_ID(),now.duty,generation,freePatrol,GetTickCount64());
            } catch(const vh::Missing&) {
                try{badDrivers.release("interface unavailable",false);}catch(const vh::Missing&){badDrivers.forget();}
                badDriverLevel=0;
            }
        }
        patrolStep="MDC laptop";
        try{mdcScreen.tick(PLAYER_PED_ID(),now.duty);}
        catch(const vh::Missing&){mdcScreen.cam=0;mdcState=MdcView::Tablet;mdcSeat=false;} // open() checked every native first
        patrolStep="station points and doors";
        if(const auto skips=textGuard::skipped.load();guardLines<5 && skips!=guardSeen && GetTickCount64()>=guardNext)try{
            guardSeen=skips;++guardLines;guardNext=GetTickCount64()+10000;
            const auto at=GET_ENTITY_COORDS(PLAYER_PED_ID(),FALSE);
            char line[128];
            sprintf_s(line,"World text guard / crash avoided / %u so far / at %.1f %.1f %.1f",skips,at.x,at.y,at.z);
            fleetSample(line);
        }catch(const vh::Missing&){}
        try{sceneProps.tick(PLAYER_PED_ID(),now.duty,generation,GetTickCount64());}catch(const vh::Missing&){}
        try{ticketDesk.tick(PLAYER_PED_ID(),now.duty,generation,GetTickCount64());}
        catch(const vh::Missing&){ticketDesk.drop();}
        try{ticketPrinter.tick(PLAYER_PED_ID(),now.duty,GetTickCount64());}
        catch(const vh::Missing&){ticketPrinter.stop("interface unavailable");}
        try{evidenceDesk.tick(PLAYER_PED_ID(),now.duty,generation,priority,now.assignment,GetTickCount64());}
        catch(const vh::Missing& missing){
            if(lastMissing!=missing.id)fleetSample("Evidence / interface unavailable");
            lastMissing=missing.id;evidencePoints.clear();
        }
        try{rideTalk.tick(PLAYER_PED_ID(),GetTickCount64());}catch(const vh::Missing&){}
        try{breathTests.tick(PLAYER_PED_ID(),now.duty,GetTickCount64());}catch(const vh::Missing&){breathTests.stop();}
        try{stationIcons.tick(PLAYER_PED_ID(),now.duty);stationDoors.tick(PLAYER_PED_ID(),GetTickCount64());}catch(const vh::Missing&){}
        patrolStep="waiting for the next frame";
        vh::runtime.wait(0);
    }
}
// R25: a fault ended the patrol script until the game was restarted, with nothing in our log. Name it, drop the request
// that was running, let go of custody through the normal shift change (run() starts with lastShift 0), and start again.
// At most three times in ten minutes. A stack overflow or a gate still held by the fault ends it, as before.
DWORD patrolFault=0;
uintptr_t patrolFaultAt=0;
int notePatrolFault(const EXCEPTION_POINTERS* e){
    patrolFault=e->ExceptionRecord->ExceptionCode;
    patrolFaultAt=reinterpret_cast<uintptr_t>(e->ExceptionRecord->ExceptionAddress);
    return EXCEPTION_EXECUTE_HANDLER;
}
// The duty script (wanted level, siren, controller) is guarded the same way. It holds no request or custody.
void (*patrolBody)()=run; // tests substitute these
void (*dutyBody)()=runDutyWanted;
std::string stoppedAt(bool patrol){
    return patrol?std::string("Runtime / patrol script stopped / at ")+patrolStep.load():"Runtime / duty script stopped";
}
void runNamed(bool patrol){
    char line[200];
    try{(patrol?patrolBody:dutyBody)();return;}
    catch(const vh::Missing& missing){sprintf_s(line,"native %016llX missing",missing.id);}
    catch(const std::exception& e){_snprintf_s(line,sizeof(line),_TRUNCATE,"exception / %s",e.what());}
    catch(...){sprintf_s(line,"unknown exception");}
    if(!gate.try_lock())return;
    sampleLocked((stoppedAt(patrol)+" / "+line).c_str());
    gate.unlock();
}
void runShielded(bool patrol){ // no C++ objects here (__try)
    __try{runNamed(patrol);}
    __except(notePatrolFault(GetExceptionInformation())){}
}
// The radio thread may hold the gate for a moment. One the fault left locked never frees.
bool gateFreed(){
    for(int i=0;i<60;++i){if(gate.try_lock())return true;vh::runtime.wait(0);}
    return false;
}
// The script will not tick again, so what it holds has to be given back here.
void closeMdcNamed(){
    mdcSeat=false;
    try{mdcScreen.release("script stopped");}catch(...){}
    try{mdcScreen.unmount();}catch(...){}
    try{ticketPrinter.stop("script stopped");}catch(...){}
    try{stationDoors.release();}catch(...){}
    try{aiPartner.end("script stopped");}catch(...){}
    padWanted=0;
    try{gearVisual.cleanup("script stopped");}catch(...){}
    try{evidenceDesk.clear();}catch(...){}
    try{breathTests.stop();}catch(...){}
    try{sceneProps.clear();}catch(...){}
}
void closeMdc(){ // no C++ objects here (__try)
    __try{closeMdcNamed();}
    __except(EXCEPTION_EXECUTE_HANDLER){}
}
void runGuarded(bool patrol){
    std::array<ULONGLONG,3> starts{};
    for(size_t round=0;;++round){
        runShielded(patrol);
        const auto fault=std::exchange(patrolFault,0); // the other script shares it
        const auto now=GetTickCount64();
        if(fault==EXCEPTION_STACK_OVERFLOW || !gateFreed())return;
        if(fault){
            char line[80];
            sprintf_s(line," / fault %08lX at module+%llX",fault,
                      static_cast<unsigned long long>(patrolFaultAt-reinterpret_cast<uintptr_t>(owner)));
            sampleLocked((stoppedAt(patrol)+line).c_str());
        }
        const bool again=!starts[round%3] || now-starts[round%3]>600000;
        starts[round%3]=now;
        if(!patrol){
            sampleLocked(again?"Runtime / duty script restarting":"Runtime / duty script not restarted / three stops in ten minutes");
            if(!again)message=L"Siren and wanted-level control stopped. Restart the game to continue.";
            gate.unlock();
            if(!again)return;
            vh::runtime.wait(500);
            continue;
        }
        const int dropped=processing?int(processing->action):-1;
        pending.reset();assistanceQueue.clear();completeRequestLocked();resetTalkLocked();
        char line[128];
        sprintf_s(line,again?"Runtime / patrol script restarting / dropped action %d":"Runtime / patrol script not restarted / three stops in ten minutes / action %d",dropped);
        sampleLocked(line);
        message=again?L"Patrol script restarted. Anyone in custody was released.":L"Patrol script stopped. Restart the game to continue.";
        if(!again)online=false;
        gate.unlock();
        if(!again){closeMdc();return;}
        speaking={};
        vh::runtime.wait(500);
    }
}
void runPatrol(){runGuarded(true);}
void runDuty(){runGuarded(false);}
void connect() {
    auto h=GetModuleHandleW(L"ViceHook.dll");
    if(!h || registered) return;
    auto& rt=vh::runtime;
    // Export signatures follow the ViceHook 0.3.2 SDK.
    auto bind=[&](auto& field,const char* name) {
        auto address=GetProcAddress(h,name);
        static_assert(sizeof(address)==sizeof(field));
        memcpy(&field,&address,sizeof(field));
    };
    bind(rt.registerScript,"scriptRegister"); bind(rt.wait,"scriptWait"); bind(rt.version,"getGameVersion");
    bind(rt.begin,"nativeInit"); bind(rt.push,"nativePush64"); bind(rt.call,"nativeCall");
    bind(rt.exists,"nativeExists"); bind(rt.spawn,"spawnVehicle"); bind(rt.spawnPed,"spawnPed"); bind(rt.spawnObject,"spawnObject");
    if(!rt.registerScript || !rt.wait || !rt.version || !rt.begin || !rt.push || !rt.call || !rt.exists) return;
    if(rt.version()!=0x6af783d4) return;
    // The host can load Florinida before ViceHook. Bind only after the hook is ready.
    // Both hosts: the radio wheel reads the full pad. Only VODKA feeds the local menu page from it.
    bind(menuInput::adapter.read,"getPadState");
    bind(menuInput::adapter.block,"blockGameInput");
    if(menuInput::isVodka()) {
        if(!menuInput::adapter.read || !menuInput::adapter.block) {
            menuInput::adapter={};
            fleetSample("Input / ViceHook controller functions missing / keyboard only");
        }
    } else if(!menuInput::adapter.read) fleetSample("Input / ViceHook getPadState missing / wheel stick unavailable");
    registered=true;
    fleetSample(GetProcAddress(h,"vise_compat_vicehook_init") ?
        "Runtime / script host VISE ViceHook bridge" : "Runtime / script host standalone ViceHook");
    rt.registerScript(owner,runDuty);
    rt.registerScript(owner,runPatrol);
}
void readCatalog(const wchar_t* section,std::vector<Entry>& out) {
    wchar_t keys[16384]{};
    GetPrivateProfileStringW(section,nullptr,L"",keys,static_cast<DWORD>(std::size(keys)),path.c_str());
    for(auto label=keys;*label;label+=wcslen(label)+1) {
        wchar_t value[64]{},*end=nullptr;
        GetPrivateProfileStringW(section,label,L"",value,64,path.c_str());
        auto key=wcstoull(value,&end,16);
        if(key && !*end) out.push_back({label,key});
    }
}
}
bool issuedDriver(){return issuedDriverActive.load();}
bool playerOnFoot(){return playerOnFootGate.load();}
bool readyStanceAvailable(){return playerOnFootGate.load() && dutyOutfitGate.load();}
void init(HMODULE module,const std::wstring& directory) {
    owner=module;
#ifdef FFR_SIREN_AUDIO
    if(!sirenAudio.open(module))fleetSample("Siren box / extra tones unavailable / the car's own siren only");
#endif
    path=directory+L"Florinida FR-station.ini";
    recordsPath=directory+L"Florinida FR-records.sqlite3";
    const auto config=directory+L"Florinida FR.ini";
    StoreAlarm::volume=(std::min)(100u,GetPrivateProfileIntW(L"Audio",L"StoreAlarmVolume",70,config.c_str()));
    resistance.percent=(std::min)(100u,GetPrivateProfileIntW(L"Custody",L"ResistancePercent",20,config.c_str()));
    LockerVisual::readyContact=GetPrivateProfileIntW(L"Holster",L"ReadyContact",0,config.c_str())==1;
    // Read optional user-supplied audio from the profile or the adjacent file.
    wchar_t sample[MAX_PATH]{};
    auto length=GetPrivateProfileStringW(L"Audio",L"BusinessAlarmWav",L"",sample,MAX_PATH,config.c_str());
    // the positioned alarm fell back to the plain tone when a new settings file dropped that line. The
    // recording may also lie beside the settings, where an update leaves it alone. It is not shipped with the mod.
    const auto beside=directory+L"Florinida FR-alarm.wav";
    if((length && length<MAX_PATH && BusinessAlarm::load(sample)) || BusinessAlarm::load(beside))
        fleetSample("Store / loaded local business alarm");
    else fleetSample("Store / no local business alarm / plain tone without direction");
    if(GetFileAttributesW(path.c_str())==INVALID_FILE_ATTRIBUTES) path=directory+L"TKFR-station.ini";
    for(unsigned i=0;i<SiteCount;++i) {
        wchar_t value[160]{},extra=0;
        // Older configs used the pickup itself as the spawn pad. An explicitly
        // empty or invalid new entry still disables vehicle spawning.
        GetPrivateProfileStringW(L"Locations",siteNames[i],L"(missing)",value,160,path.c_str());
        auto& s=sites[i];
        if(i==MotorPoolSpawn && wcscmp(value,L"(missing)")==0) {s=sites[MotorPool];continue;}
        s.set=swscanf_s(value,L" %f , %f , %f %lc",&s.p.x,&s.p.y,&s.p.z,&extra,1u)==3 && gps::validDestination(s.p);
    }
    readCatalog(L"Fleet",fleet);
    // Marked presets still apply to vehicles restored from the reserve list.
    for(auto& item:fleet) if(auto trim=::fleet::trim(item.key)) item.label=trim->label;
    readCatalog(L"PoliceModels",policeModels);
    policeModels.push_back({L"Cop Jason",jasonChoice});
    policeModels.push_back({L"Cop Lucia",luciaChoice});
    addOptions(policeModels,agency::keyLento);
    policeModels.push_back({L"Restore story character",0});
}
void sync(bool duty,const char* incident,gps::Point scene,bool accepted,bool onScene,unsigned carIndex,unsigned actorCount) {
    static ULONGLONG next=0;
    if(!registered && GetTickCount64()>=next) { next=GetTickCount64()+1000; connect(); }
    std::lock_guard<std::mutex> lock(gate);
    if(duty!=desired.duty) {++shift; observations.clear();for(auto& known:knownPeople)known.past.clear();radarDriver={};currentLidar.reset();scannedPlate.reset();presentedSubject.reset();resetTalkLocked();sceneNotices.clear();
        unitEvents.clear();serviceDispatches.clear();intelQueue.clear();arrowGas.eligible={};
        assistanceQueue.clear();pending.reset();busy=processing.has_value();confirmedTowMark={};
    }
    const char* id=incident?incident:"";
    const unsigned assignment=desired.assignment+(accepted && (!desired.accepted || desired.incident!=id));
    desired={duty,id,scene,accepted,assignment,onScene,carIndex,actorCount};
}
std::optional<IntelReport> takeIntel(){
    std::lock_guard<std::mutex> lock(gate);
    if(intelQueue.empty())return {};
    auto event=std::move(intelQueue.front());
    intelQueue.pop_front();
    return event;
}
std::optional<UnitEvent> takeUnitEvent() {
    std::lock_guard<std::mutex> lock(gate);
    if(unitEvents.empty())return {};
    const auto event=unitEvents.front();
    unitEvents.pop_front();
    return event;
}
// Declared in radio.cpp.
std::optional<Action> takeServiceDispatch() {
    std::lock_guard<std::mutex> lock(gate);
    if(serviceDispatches.empty())return {};
    const auto action=serviceDispatches.front();
    serviceDispatches.pop_front();
    return action;
}
bool trafficPursuit() { std::lock_guard<std::mutex> lock(gate); return activeTrafficPursuit; }
Conversation conversation() { std::lock_guard<std::mutex> lock(gate);return talkView; }
std::optional<std::string> takeInterviewStatement() {std::lock_guard<std::mutex> lock(gate);return takeTalkStatementLocked();}
void endConversation() { std::lock_guard<std::mutex> lock(gate);resetTalkLocked(); }
std::optional<std::wstring> takeDialogueSpeech() { std::lock_guard<std::mutex> lock(gate);return std::exchange(talkSpeech,{}); }
bool trafficStopActive() { std::lock_guard<std::mutex> lock(gate); return desired.duty && activeTrafficStop; }
bool surveyRoads(gps::Position from,std::vector<gps::Position> to){
    if(!roadsWork)return false;
    std::lock_guard<std::mutex> lock(gate);
    roadAnswer.reset();roadAsk=RoadAsk{from,std::move(to)};
    return true;
}
std::optional<std::vector<float>> takeRoads(){std::lock_guard<std::mutex> lock(gate);return std::exchange(roadAnswer,std::nullopt);}
int shownRoute(){return shownRouteMetres;}
bool prisonerRiding() { std::lock_guard<std::mutex> lock(gate); return desired.duty && prisonerInCar; }
std::optional<std::string> takeFleetSample(){
    std::lock_guard<std::mutex> lock(gate);
    if(fleetSamples.empty())return {};
    auto sample=std::move(fleetSamples.front());fleetSamples.pop_front();
    return sample;
}
std::optional<std::string> takePursuitSample(){std::lock_guard<std::mutex> lock(gate);return std::exchange(pursuitSample,{});}
std::optional<std::wstring> takeTrafficOutcome() { std::lock_guard<std::mutex> lock(gate); return std::exchange(trafficOutcome,{}); }
std::wstring printTicket(TicketOrder order) {
    std::lock_guard<std::mutex> lock(gate);
    if(!desired.duty || !online)return L"Go on duty first.";
    if(ticketOut)return L"Serve the printed ticket first.";
    if(!order.driver.valid())return L"The driver is gone.";
    ticketOut=true;ticketOrder=order;ticketShift=shift;
    return {};
}
std::optional<TicketEvent> takeTicketEvent() {
    std::lock_guard<std::mutex> lock(gate);
    if(ticketEvents.empty())return {};
    auto event=std::move(ticketEvents.front());ticketEvents.pop_front();
    return event;
}
std::optional<RideLine> takeRideLine() {
    std::lock_guard<std::mutex> lock(gate);
    return std::exchange(rideLine,{});
}
std::optional<EvidenceEvent> takeEvidence() {
    std::lock_guard<std::mutex> lock(gate);
    if(evidenceEvents.empty())return {};
    auto event=std::move(evidenceEvents.front());evidenceEvents.pop_front();
    return event;
}
uint64_t photoTaken(){return photoStamp.load();}
BreathView breathTester(){
    std::lock_guard<std::mutex> lock(gate);
    if(breathView.done && GetTickCount64()-breathView.done>breathReadMs)breathView={};
    return breathView;
}
std::optional<PlateScan> takePlate() { std::lock_guard<std::mutex> lock(gate); return std::exchange(scannedPlate,{}); }
bool canToggleRadar() {
    std::lock_guard<std::mutex> lock(gate);
    return online && desired.duty && radarDriver.valid();
}
std::optional<LidarReading> lidarReading() {
    std::lock_guard<std::mutex> lock(gate);
    auto reading=desired.duty && GetTickCount64()-lidarUpdated<1500?currentLidar:std::nullopt;
    if(reading){reading->lock=radarLock;reading->limit=radarLimit;}
    return reading;
}
void setRadarLimit(int mph){radarLimit=mph;}
void sirenKeys(unsigned held,bool blocked){
    boxKeys=held;boxBlocked=blocked;
#ifdef FFR_SIREN_AUDIO
    // A pause or loading screen stops the script: never leave a siren running over it.
    if(GetTickCount64()-boxBeat>400)sirenAudio.silence();
#endif
}
void setSirenVolume(unsigned percent){boxVolume=percent;}
unsigned sirenView(){return GetTickCount64()-boxBeat<250?boxShown.load():0u;}
void configureScreen(ScreenProjector projector){projectScreen=projector;}
void configurePoints(PointDrawer drawer){drawPoints=drawer;}
void wantMdc(bool open){
    if(mdcWanted.exchange(open)==open || !open || !projectScreen.load())return;
    // One script frame decides between the laptop and the tablet.
    mdcState=MdcView::Opening;mdcStamp=GetTickCount64();
}
bool mdcInReach(){return mdcSeat.load();}
bool printerShown(){return GetTickCount64()-printerStamp.load()<250;}
MdcView mdcView(){return GetTickCount64()-mdcStamp.load()<250?mdcState.load():MdcView::Tablet;}
void configurePortrait(PortraitCapture capture){std::lock_guard<std::mutex> lock(gate);capturePortrait=capture;}
int seenViolation(){return seenByOfficer;}
int personClaimed(uint64_t a,uint64_t b){
    try{return claimState({a,b});}catch(const vh::Missing&){return 1;}
}
mdt::Identity identityOf(Ped who){std::lock_guard<std::mutex> lock(gate);return personLocked(who).id;}
int personFacts(uint64_t a,uint64_t b,char* text,int size){return writeFacts(a,b,text,size);}
uint64_t observedCharges(Ped who){
    std::lock_guard<std::mutex> lock(gate);
    for(const auto& entry:observations)if(entry.first==who)return entry.second;
    return 0;
}
std::optional<PresentedSubject> takePresentedSubject() {
    std::lock_guard<std::mutex> lock(gate);
    return std::exchange(presentedSubject,{});
}
IncidentStatus incidentStatus(const char* id) {
    std::lock_guard<std::mutex> lock(gate);
    if(desired.accepted && desired.incident==id && statusId==id && statusShift==shift && statusAssignment==desired.assignment)
        return activeStatus;
    if(!online) return {L"Waiting for the compatible patrol runtime and story gameplay."};
    return {};
}
void send(Action action,uint64_t key,Ped expected) {
    std::lock_guard<std::mutex> lock(gate);
    if(!desired.duty) message=L"Go on duty first.";
    else if(!online) message=L"Patrol waiting for ViceHook and story gameplay.";
    else if(k9Action(action)) message=L"Use the K9 commands."; // only sendK9 pins the dog and target
    else if(action==Action::FindNewSpot) message=L"Use the traffic stop menu to move the vehicle."; // only sendWheel pins the stop
    else {
        Request r{action,key,shift,expected};
        if(action==Action::ToggleRadar)r.doorCar=radarDriver;
        if(action==Action::GasService)r.doorCar=arrowGas.eligible;
        if((action==Action::MarkTowVehicle || action==Action::SearchVehicle) && towHintShift==shift){r.doorCar=towHintCar;r.aimed=r.doorCar.valid();}
        if((action==Action::RequestEMS || action==Action::Coroner) && !r.target.valid() &&
           currentFieldHint.generation==shift && currentFieldHint.action==action)r.target=currentFieldHint.ped;
        enqueueLocked(r);
    }
}
std::optional<TowInspection> roadsideVehicle() {
    std::lock_guard<std::mutex> lock(gate);
    if(!desired.duty || !desired.accepted || desired.incident!="KL-TOW" || shift!=towShift) return {};
    return towReading;
}
std::optional<float> witnessDistance(const char* incident) {
    std::lock_guard<std::mutex> lock(gate);
    if(!desired.accepted || desired.incident!=incident || witnessIncident!=incident || witnessShift!=shift) return {};
    return witnessMetres;
}
Ped recordsSubject() {
    std::lock_guard<std::mutex> lock(gate);
    return desired.duty && shift==idShift?idSubject:Ped{};
}
Ped bookingSubject() {
    std::lock_guard<std::mutex> lock(gate);
    return desired.duty && idShift==shift?intakeSubject:Ped{};
}
std::wstring submitBooking(Action action,Ped subject,BookingForm form) {
    std::lock_guard<std::mutex> lock(gate);
    if(action!=Action::Book && action!=Action::Pickup) return L"Invalid intake action.";
    if(!desired.duty || !online || idShift!=shift || !subject.valid() ||
       (subject!=intakeSubject && std::find(intakeCandidates.begin(),intakeCandidates.end(),subject)==intakeCandidates.end())) return L"Booking subject changed. Select the prisoner again.";
    if(busy) return L"Finish the current patrol action first.";
    pending=Request{action,0,shift,subject,false,{},form}; busy=true;
    return {};
}
std::optional<bool> takeBooking() {
    std::lock_guard<std::mutex> lock(gate);
    while(!intakes.empty()) {
        const auto done=intakes.front(); intakes.pop_front();
        if(desired.duty && done.shift==shift) return done.assignment!=0 && done.assignment==desired.assignment;
    }
    return {};
}
TargetPrompt targetOptions() {
    std::lock_guard<std::mutex> lock(gate);
    return desired.duty?TargetPrompt{aimOptions,highlighted,highlightedCar}:TargetPrompt{};
}
FieldHint talkFocus(){std::lock_guard<std::mutex> lock(gate);return talkFocusLocked();}
namespace {
FieldHint talkFocusLocked(){
    // The normal field hotkey intentionally hides native driver prompts.
    // Talk shares their caption but pins the person, never the vehicle.
    if(!online || busy || !fieldInteractionsAllowed || !desired.duty || currentFieldHint.generation!=shift)return {};
    // An injured person's prompt is EMS, but a conscious one on foot can still be talked to.
    if(currentFieldHint.action!=Action::AskID &&
       !(currentFieldHint.action==Action::RequestEMS && fieldHintTalkable))return {};
    // They would refuse the conversation. Leave H to the game instead of opening an empty one.
    if(fledSubject.valid() && currentFieldHint.ped==fledSubject)return {};
    return currentFieldHint;
}
}
FieldHint fieldHint(){
    std::lock_guard<std::mutex> lock(gate);
    if(!online || !desired.duty || currentFieldHint.generation!=shift)return {};
    if(currentFieldHint.action==Action::MarkTowVehicle){
        if(!fieldInteractionsAllowed || busy)return {};
        auto hint=currentFieldHint;
        // Eligibility alone doesn't prove the engine accepted this prompt.
        hint.native=hint.native || nativeTowEnabled;
        hint.native=WorldInteraction::same(hint,grantedTow);
        return hint;
    }
    return currentFieldHint.native?FieldHint{}:currentFieldHint;
}
void allowFieldInteractions(bool allowed,bool nativeTow,bool talkKey) {
    std::lock_guard<std::mutex> lock(gate);
    fieldInteractionsAllowed=allowed;
    nativeTowEnabled=allowed && nativeTow;
    talkKeyAllowed=allowed && talkKey;
}
FieldHint takeNativeTalk(){
    std::lock_guard<std::mutex> lock(gate);
    const auto taken=std::exchange(nativeTalk,FieldHint{});
    if(!taken.ped.valid() || GetTickCount64()>nativeTalkAt+1000 || taken.generation!=shift)return {};
    return taken;
}
void setHandheld(unsigned wanted){handheldWanted.store(wanted<=GearVisual::Tablet?wanted:0u);}
void sendField(FieldHint shown){
    std::lock_guard<std::mutex> lock(gate);
    if(!online || !desired.duty || !shown.label)return;
    if(!currentFieldHint.label || shown.generation!=shift || currentFieldHint.generation!=shift ||
       shown.action!=currentFieldHint.action || shown.ped!=currentFieldHint.ped || shown.car!=currentFieldHint.car){
        message=L"Field target changed. Face the person or vehicle and try again.";return;
    }
    const bool tow=shown.action==Action::MarkTowVehicle;
    if(tow && (!fieldInteractionsAllowed || busy))return;
    enqueueLocked(Request{shown.action,0,shift,shown.ped,true,shown.car,{},true,false});
}
TargetPrompt towMarkOption(){
    std::lock_guard<std::mutex> lock(gate);
    return online && desired.duty && towHintShift==shift && towHintCar.valid()?TargetPrompt{MarkTowPrompt,{},towHintCar}:TargetPrompt{};
}
void sendTarget(Action action,TargetPrompt displayed) {
    std::lock_guard<std::mutex> lock(gate);
    if(action==Action::MarkTowVehicle){
        if(desired.duty && online && displayed.mask==MarkTowPrompt && towHintShift==shift && displayed.car.valid() && displayed.car==towHintCar){
            enqueueLocked(Request{action,0,shift,{},true,displayed.car});
        }
        return;
    }
    if(highlighted!=displayed.ped || highlightedCar!=displayed.car || aimOptions!=displayed.mask) return;
    if(desired.duty && online && !busy && (aimOptions&flagsFor(action))) {
        int seat=(aimOptions&FrontPrompt)?0:(aimOptions&RearLeftPrompt)?1:2;
        pending=Request{action,static_cast<uint64_t>(seat),shift,highlighted,true,highlightedCar}; busy=true;
    }else if(desired.duty && online && !busy && !choiceFocus.valid() && (action==Action::ToggleFreeze || action==Action::ToggleCuff)){
        // Only a held prisoner's own choice is up (Book at the jail, Stop escort). The key is not meant for them.
        pending=Request{action,0,shift}; busy=true;
    }
}
WheelContext wheelContext() { std::lock_guard<std::mutex> lock(gate); return wheelContextLocked(); }
K9Status k9Status() {
    std::lock_guard<std::mutex> lock(gate);
    return desired.duty && k9Published.generation==shift?k9Published:K9Status{};
}
bool sendK9(Action action,const K9Status& shown) {
    std::lock_guard<std::mutex> lock(gate);
    if(!k9Action(action))return false;
    if(!desired.duty){message=L"Go on duty first.";return false;}
    if(!online){message=L"Patrol waiting for ViceHook and story gameplay.";return false;}
    auto r=k9RequestLocked(action,shown);
    if(!r)return false;
    return enqueueLocked(*r);
}
static bool submitWheel(Action action,const WheelContext& displayed,std::optional<gps::Point> stopPin) {
    std::lock_guard<std::mutex> lock(gate);
    if(!desired.duty){message=L"Go on duty first.";return false;}
    if(!online){message=L"Patrol waiting for ViceHook and story gameplay.";return false;}
    auto r=wheelRequestLocked(action,displayed);
    if(!r){
        // An action that started while the wheel was open holds person and stop sectors; the target may be unchanged.
        const bool waiting=busy && displayed.generation==shift && displayed.can(action) && !isAssistance(action);
        message=waiting?L"Finish the current patrol action first.":
            action==Action::FindNewSpot?L"Traffic stop changed. No vehicle was moved.":L"Wheel target changed. Open the wheel again.";
        return false;
    }
    r->stopPin=stopPin;
    return enqueueLocked(*r);
}
bool sendWheel(Action action,const WheelContext& displayed) {
    return submitWheel(action,displayed,{});
}
bool sendStopPin(const WheelContext& displayed,gps::Point point) {
    return submitWheel(Action::FindNewSpot,displayed,point);
}
std::wstring result() {
    std::lock_guard<std::mutex> lock(gate);
    if(!message.empty() || sceneNotices.empty()) return std::exchange(message,{});
    auto next=std::move(sceneNotices.front());
    sceneNotices.pop_front();
    return next;
}
bool atMotorPool(gps::Position p) { return nearSite(MotorPool,{p.x,p.y,p.z,0}); }
bool gasServiceAvailable(){std::lock_guard<std::mutex> lock(gate);return desired.duty && online && arrowGas.eligible.valid();}
// Station travel: the duty point of an outdoor station, else the motor pool.
Location stationArrival() { return sites[ownStation() && !agency::current().desk?Duty:MotorPool]; }
bool ownPoints() { return ownStation()!=nullptr; }
std::optional<Site> deskPoint(gps::Position p,bool duty) {
    if(!ownPoints())return {};
    std::optional<Site> best;
    float range=2.5f; // the locker and duty points are 7.6 m apart, inside act()'s 8 m
    for(auto site:{MotorPool,Locker,Armory,Duty}) { // one spot for several: the last of them
        if((site==Duty)==duty)continue;
        const auto& s=sites[site];
        const float d=distance({p.x,p.y,p.z,0},{s.p.x,s.p.y,s.p.z,0});
        if(s.set && d<=range) {best=site;range=d;}
    }
    // A whole car stands on this one, clear of the others.
    if(!best && duty && workshopRange({p.x,p.y,p.z,0})<=4.f)best=Workshop;
    return best;
}
const std::vector<Entry>& vehicles(){
    static const auto own=[]{
        std::array<std::vector<Entry>,agency::readyCount> rows;
        for(const auto& car : ::fleet::hamlet)rows[agency::hamlet].push_back({car.label,car.model});
        for(const auto& car : ::fleet::statewide)rows[car.agency].push_back({car.label,car.model});
        return rows;
    }();
    const auto at=agency::selected.load();
    return at==agency::keyLento?fleet:own[at];
}
const std::vector<Entry>& weapons(){return kit;}
const std::vector<Entry>& uniforms(){
    static const auto own=[]{
        std::array<std::vector<Entry>,agency::readyCount> rows;
        for(unsigned i=0;i<agency::readyCount;++i){
            const std::wstring patrol_=agency::list[i].area+std::wstring(L" patrol ");
            rows[i]={{patrol_+L"(M)",agency::list[i].male},{patrol_+L"(F)",agency::list[i].female},
                {L"Cop Jason",jasonChoice},{L"Cop Lucia",luciaChoice}};
            addOptions(rows[i],i);
            rows[i].push_back({L"Restore story character",0});
        }
        return rows;
    }();
    const auto at=agency::selected.load();
    return at==agency::keyLento?policeModels:own[at];
}
}
