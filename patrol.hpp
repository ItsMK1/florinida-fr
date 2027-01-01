#pragma once
#include "renderer/api.h"
#include "gps.hpp"
#include "patrol/agency.hpp"
#include <array>
#include <string>
#include <vector>

namespace mdt {struct Identity;}
namespace patrol {
inline constexpr uint64_t MotorcycleBackup=1; // Request::key with RequestGround
enum class Action { Freeze, Cuff, Drag, Seat, Release, Book, Spawn, Issue, Wear, Livery, LightBar, NextLivery, Search, Pickup, TrafficStop, EndTrafficStop, SearchVehicle, SearchOccupants, DriverOut, PassengersOut, ReadPlate,
    Paint, Equipment, SaveWheels, CycleWheels, AskID, RequestGround, RequestAir, RequestEMS, RequestFire,
    DismissResponders, Tow, Flatbed, Coroner, CancelRecovery, Talk, TalkChoice, MarkTowVehicle, RadioPlate, ToggleRadar, FlashPattern, CyclePattern, GasService,
    // Quick keys: freeze or free, cuff or uncuff the same targeted person.
    ToggleFreeze, ToggleCuff,
    // 0.7.0: pursuit spike roadblock. Appended so earlier action IDs keep their values.
    Roadblock,
    // 0.7.0 Test #1: dedicated running tackle (QuickTackle). Appended likewise.
    Tackle,
    // 0.7.0: ready stance toggle (QuickReady). Appended likewise.
    ReadyStance,
    // 0.8.0 K9 (port of DutchxArms' K9 Patrol 0.8.20). Appended; send only through sendK9.
    K9Spawn,K9Adopt,K9Recall,K9Stay,K9Sit,K9Lie,K9Heal,K9Track,K9Contain,K9Tackle,K9Attack,
    K9Enter,K9Exit,K9Auto,K9Distance,K9Dismiss,
    // 0.8.0 R13: move the stopped driver to another roadside spot. Appended likewise; not a K9 action.
    // Send only through sendWheel, which pins the stop that was shown (wheel and radio menu alike).
    FindNewSpot,
    // 0.8.2: hand over the printed ticket. Appended likewise.
    ServeTicket,
    // 0.8.2: evidence. Bags come from the patrol car's trunk.
    TakeBags, CollectEvidence, Photograph,
    // 0.8.2: cones and barriers at a scene. Appended likewise.
    PlaceCone, PlaceBarrier, ClearSceneProps,
    // 0.8.2: breath test for the stopped driver, without going through Talk. Appended likewise.
    BreathTest,
    // 0.8.2: hold the fastest car on the radar, with its plate. Appended likewise.
    LockRadar,
    // 1.1.0: the next step of a call that is settled by talking or helping. Appended likewise.
    SceneStep,
    // 1.1.0: call or dismiss the AI partner. Appended likewise.
    Partner };
// 0.7.0 Test #5: VIbrant FR presets, key n = presets36[n-1] in vibrant/preset_pack.hpp.
inline constexpr const wchar_t* lightPresets[]{L"W Split",L"Crossfire",L"W Double",L"W SigAlert",L"W Comet",L"W Action",
    L"FS Double 80",L"FS Double120",L"FS Triple90",L"FS Quad75",L"FS Legend",L"Amber Sweep",L"DVI Sync",L"DVI Ultra 12",L"DVI Ultra"};
inline constexpr unsigned lightPresetCount=15;
bool issuedDriver();
enum Site { Jail, MotorPool, Armory, Locker, MotorPoolSpawn, Workshop, Duty, SiteCount };
struct Location { bool set=false; gps::Position p{}; };
struct Entry { std::wstring label; uint64_t key; };
struct Conversation { unsigned epoch=1; Ped subject{}; std::wstring heading,line; std::vector<Entry> options; int voiceGroup=0; };
Conversation conversation();
std::optional<std::string> takeInterviewStatement();
void endConversation();
std::optional<std::wstring> takeDialogueSpeech();
void init(HMODULE module,const std::wstring& directory);
// Published by the script tick: on duty, player valid, on foot and using no vehicle. False until known.
bool playerOnFoot();
// Published by the script tick: on foot and wearing FFR's duty outfit (station police ped, Jason/Lucia dressed).
bool readyStanceAvailable();
void sync(bool onDuty,const char* incident,gps::Point scene,bool accepted=false,bool onScene=false,unsigned carIndex=0,unsigned actorCount=1);
void send(Action action,uint64_t key=0,Ped expected={});
std::wstring result();
bool atMotorPool(gps::Position p);
// A department whose services are physical points: the one the player stands at (Duty, Armory, Locker, MotorPool, Workshop).
std::optional<Site> deskPoint(gps::Position p,bool duty);
bool ownPoints(); // the department has a station with its own points
bool gasServiceAvailable();
Location stationArrival();
const std::vector<Entry>& vehicles();
const std::vector<Entry>& weapons();
const std::vector<Entry>& uniforms();
enum Prompt : unsigned { FreezePrompt=1, CuffPrompt=2, EscortPrompt=4, StopEscortPrompt=8, SearchPrompt=16,
    RearLeftPrompt=32, RearRightPrompt=64, FrontPrompt=128, BookPrompt=256, MarkTowPrompt=512,
    // Set only with CuffPrompt, when this exact person is under a freeze order (or the stopped suspect).
    FrozenPrompt=1024, TakeOutPrompt=2048 };
struct TargetPrompt { unsigned mask=0; Ped ped{}; Vehicle car{}; };
TargetPrompt targetOptions();
TargetPrompt towMarkOption();
struct FieldHint { Action action=Action::Release; Ped ped{}; Vehicle car{}; const wchar_t* label=nullptr; unsigned generation=0; bool native=false; float anchorY=0.f,anchorZ=.75f; };
// talkKey: the radio would open a conversation on physical H now (no menu, phone or H rebinding).
void allowFieldInteractions(bool allowed,bool nativeTow=false,bool talkKey=false);
// A native Talk completion (focus group B45525E9 child F0D89AC9), taken once by the radio within
// one second. The radio re-checks the live talk focus before opening the dialogue.
FieldHint takeNativeTalk();
// Cosmetic prop while the menu is open: 0 none, 1 radio (walkie), 2 MDT (tablet).
void setHandheld(unsigned wanted);
FieldHint fieldHint();
FieldHint talkFocus();
void sendField(FieldHint shown);
Ped recordsSubject();
struct BookingForm { long long person=0; uint64_t charges=0; unsigned hearingMinutes=5; };
// A ticket printed in the MDC, then what happened when it was handed over.
struct TicketOrder { uint64_t id=0; Ped driver{}; bool warning=false,court=false; };
struct TicketEvent { enum class Step { Printed, Asked, Signed, Refused, Void } step=Step::Void; uint64_t id=0; std::wstring street,plate; };
std::wstring printTicket(TicketOrder order); // empty, or why not
std::optional<TicketEvent> takeTicketEvent();
// Something found, photographed or bagged. The same token again updates the record.
struct EvidenceEvent { std::wstring token; Ped person{}; unsigned kind=0; std::wstring what,place; bool collected=false,photo=false,lawful=true,witness=false; };
std::optional<EvidenceEvent> takeEvidence();
struct RideLine { Ped person; const wchar_t* text; int voiceGroup; };
std::optional<RideLine> takeRideLine(); // a prisoner speaking in the player's car
uint64_t photoTaken(); // tick of the last evidence photo
// The breath tester on screen: blowing since `since`, then the reading from `done` on.
struct BreathView { uint64_t since=0,done=0; int bac=0; };
inline constexpr unsigned breathRaiseMs=5000,breathBlowMs=5000,breathReadMs=4000,printMs=3000;
BreathView breathTester();
uint64_t observedCharges(Ped subject);
mdt::Identity identityOf(Ped who); // the same person on every screen and in the voice mod
int personFacts(uint64_t a,uint64_t b,char* text,int size); // patrol/voice-facts.inc
int personClaimed(uint64_t a,uint64_t b); // for other mods, see patrol/claims.inc
extern std::atomic<const wchar_t*> scenePrompt; // what SceneStep would do now, or null
extern std::atomic<unsigned> badDriverLevel; // 0 off to 3 high
int seenViolation(); // what the officer saw the stopped driver do, an index of violations::list, or -1
Ped bookingSubject();
std::wstring submitBooking(Action action,Ped subject,BookingForm form);
// Present only on confirmed intake. True identifies the currently accepted assignment's prisoner.
std::optional<bool> takeBooking();
enum class UnitEvent { Pursuit, Custody, TrafficStop, Uncuff };
std::optional<UnitEvent> takeUnitEvent();
std::optional<Action> takeServiceDispatch();
bool trafficPursuit();
bool trafficStopActive();
// Road metres from the officer to each point, from the game's own route planner. False: this build can't measure.
// The answers come once, in the same order. -1: no road was found in time.
bool surveyRoads(gps::Position from,std::vector<gps::Position> to);
std::optional<std::vector<float>> takeRoads();
int shownRoute(); // metres of the route on the minimap, or -1
bool prisonerRiding(); // seated and beside the officer: on the way to jail
std::optional<std::string> takePursuitSample();
std::optional<std::string> takeFleetSample();
  std::optional<std::wstring> takeTrafficOutcome();
struct IntelReport {
    enum class Kind { Bulletin, Hit, Pursuit, Lost, Backup };
    Kind kind;
    std::wstring text;
    std::vector<std::string> clips{};
};
std::optional<IntelReport> takeIntel();
struct PlateScan {std::wstring plate,make,model,color;bool radioOnly=false,reportedStolen=false,bulletin=false;Ped driver{};};
struct RadarTarget { bool hasTarget=false; std::wstring plate; std::optional<int> mph; int closing=0; }; // 1 coming closer, -1 leaving
struct RadarLock { bool rear=false; RadarTarget target; };
struct LidarReading { RadarTarget front,rear; std::optional<int> patrolMph; std::optional<RadarLock> lock; int limit=0; };
void setRadarLimit(int mph); // the first car above it is locked by itself; 0 is off
bool canToggleRadar();
// Siren box: the held keys as sirenBox::Key bits, every tick. blocked: a menu is open or the game is not in front.
void sirenKeys(unsigned held,bool blocked);
void setSirenVolume(unsigned percent);
// 0 while not driving a police car. Bits: 1 shown, 2 lights, 4 siren, 8 horn, 16 second siren, 32 high beams,
// 64 manual siren, 128 extra tones work, 8-9 turn signal, 10-12 tone.
unsigned sirenView();
std::optional<LidarReading> lidarReading();
std::optional<PlateScan> takePlate();
struct PresentedSubject {Ped ped{}; bool male=false; uint64_t token=0; bool fromWorld=false; bool portrait=false;};
using PortraitCapture=uint64_t (*)(uint64_t);
void configurePortrait(PortraitCapture capture);
// The MDC on a parked Lowline's laptop. Opening: the camera is on its way, draw nothing yet.
enum class MdcView { Tablet, Opening, Laptop };
using ScreenProjector=void (*)(const float*);
void configureScreen(ScreenProjector projector);
// Icons floating over the station points (renderer/api.h).
using PointDrawer=void (*)(const FlorinidaPoint*,int);
void configurePoints(PointDrawer drawer);
void wantMdc(bool open);
MdcView mdcView();
bool printerShown(); // the camera is on the ticket printer and its paper is projected
// In the front seat of a police car or near the officer's own motorcycle, on duty: the only places the MDC opens.
bool mdcInReach();
std::optional<PresentedSubject> takePresentedSubject();
struct IncidentStatus { const wchar_t* detail=L"Approach the assigned location."; bool started=false,finished=false; unsigned detained=0,outstanding=0; int nearestMetres=-1,spawnMetres=-1; bool escaped=false; };
IncidentStatus incidentStatus(const char* id);
struct TowInspection { float metres; bool onFoot; };
std::optional<TowInspection> roadsideVehicle();
std::optional<float> witnessDistance(const char* incident);
void sendTarget(Action action,TargetPrompt displayed);
// 0.8.0 radio wheel. A snapshot of state the patrol script published (field sample, custody choices,
// active stop, car ahead, pursuit), taken under one lock. Sectors follow this display order per mode:
//   OnFoot:      AskID Freeze Cuff Search Drag Seat RequestGround RequestEMS
//   Driving:     TrafficStop(pull over) RadioPlate RequestGround RequestAir
//   TrafficStop: AskID DriverOut SearchVehicle Tow EndTrafficStop RequestGround RadioPlate
//                and FindNewSpot last, present only while the stop can be moved
//   Pursuit:     Roadblock RequestGround RequestAir
enum class WheelMode : unsigned { None, OnFoot, Driving, TrafficStop, Pursuit, Custody };
struct WheelContext {
    WheelMode mode=WheelMode::None;
    unsigned generation=0;              // shift the snapshot belongs to
    std::array<Action,10> sectors{};    // only the first count are used
    unsigned count=0,enabled=0;         // enabled bit i: sectors[i] can be sent now
    FieldHint field{};                  // AskID, RequestEMS or pull-over target
    TargetPrompt person{};              // Freeze, Cuff, Search, Drag, Seat target
    Ped driver{}; Vehicle car{};        // active stop or pursued vehicle
    Vehicle plate{},tow{};              // RadioPlate target, marked tow vehicle
    FieldHint talk{};                   // Talk: the person H would talk to. The radio opens the conversation.
    bool mdc=true;                      // the MDC is in reach: front seat of a police car
    Action job=Action::Release;         // on foot, the paperwork or evidence step to take here; Release: none
    bool inCar=false;                   // TrafficStop: the officer is in a driver's seat
    bool partner=false;                 // the AI partner is on duty: job Partner dismisses them
    int slot(Action a) const { for(unsigned i=0;i<count && i<sectors.size();++i) if(sectors[i]==a) return int(i); return -1; }
    bool can(Action a) const { const int i=slot(a); return i>=0 && ((enabled>>i)&1u)!=0; }
};
// Custody follows live aim, so it can come or go while the wheel is steered. For sectors that do not act
// on the prisoner (Backup, EMS, Open MDT) that is still the same wheel.
inline bool sameWheel(const WheelContext& a,const WheelContext& b) {
    return a.mode==b.mode || (a.mode!=WheelMode::None && b.mode!=WheelMode::None &&
        (a.mode==WheelMode::Custody || b.mode==WheelMode::Custody));
}
WheelContext wheelContext();
// Sends one displayed sector with the targets that snapshot pinned. False (result() says why) if the
// shift, mode, eligibility or that action's target changed, or the queue refused it. Never retargets.
bool sendWheel(Action action,const WheelContext& displayed);
bool sendStopPin(const WheelContext& displayed,gps::Point point);
// 0.8.0 K9. A snapshot the patrol script published. serial changes whenever the dog changes.
// target: the eligible person in direct focus (Track/Contain/Tackle/Attack). adopt: the aimed male
// Malinois within 15 m while no K9 is on duty. onFoot: the living officer is on foot and uses no vehicle,
// sampled every 200 ms on duty with or without a dog (gates Spawn and Adopt). It says nothing about the
// dog; riding does. K9Attack is lethal: send it only from its named command.
struct K9Status {
    unsigned generation=0,serial=0;
    Ped dog{},target{},adopt{};
    bool onFoot=false,riding=false,autoRide=true,closeFollow=false;
    std::wstring text;
};
K9Status k9Status();
// Queues one K9 action pinned to the shown shift, serial, dog and, where relevant, target or adoptee.
// False (result() says why) if any changed or the action is not a K9 action. Track, Contain and Tackle keep the shown target if nobody is in focus now; Attack needs live focus. Never retargets.
bool sendK9(Action action,const K9Status& shown);
template<class Free> int transportSeat(int passengers,Free free) {
    if(passengers<1 || passengers>64) return -2;
    if(passengers==1) return free(0)?0:-2;
    for(int i=1;i<passengers;++i) if(free(i)) return i;
    return -2;
}
}
