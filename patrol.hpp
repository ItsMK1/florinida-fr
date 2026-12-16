#pragma once
#include "gps.hpp"
#include <array>
#include <string>
#include <vector>

namespace patrol {
enum class Action { Freeze, Cuff, Drag, Seat, Release, Book, Spawn, Issue, Wear, Livery, LightBar, NextLivery, Search, Pickup, TrafficStop, EndTrafficStop, SearchVehicle, SearchOccupants, DriverOut, PassengersOut, ReadPlate,
    Paint, Equipment, SaveWheels, CycleWheels, AskID, RequestGround, RequestAir, RequestEMS, RequestFire,
    DismissResponders, Tow, Flatbed, Coroner, CancelRecovery, Talk, TalkChoice, MarkTowVehicle, RadioPlate, ToggleRadar, FlashPattern, CyclePattern, GasService,
    // Quick keys: freeze or free, cuff or uncuff the same targeted person.
    ToggleFreeze, ToggleCuff };
enum class Pattern : unsigned { Default=1, Scene=2, Cruise=3, Parked=4, Pursuit=5 };
bool issuedDriver();
enum Site { Jail, MotorPool, Armory, Locker, MotorPoolSpawn, Workshop, SiteCount };
struct Location { bool set=false; gps::Position p{}; };
struct Entry { std::wstring label; uint64_t key; };
struct Conversation { unsigned epoch=1; Ped subject{}; std::wstring heading,line; std::vector<Entry> options; int voiceGroup=0; };
Conversation conversation();
std::optional<std::string> takeInterviewStatement();
void endConversation();
std::optional<std::wstring> takeDialogueSpeech();
void init(HMODULE module,const std::wstring& directory);
unsigned emergencySpill();
bool emergencySpillActive();
void setEmergencySpill(unsigned level);
using BarProjection=void (*)(float,float,float,float,float,unsigned);
using LampReader=uint64_t (*)(unsigned char*,unsigned);
void configureBarProjection(BarProjection submit,LampReader read=nullptr);
void sync(bool onDuty,const char* incident,gps::Point scene,bool accepted=false,bool onScene=false,unsigned carIndex=0,unsigned actorCount=1);
void send(Action action,uint64_t key=0,Ped expected={});
std::wstring result();
bool atMotorPool(gps::Position p);
bool gasServiceAvailable();
Location motorPoolLocation();
const std::vector<Entry>& vehicles();
const std::vector<Entry>& weapons();
const std::vector<Entry>& uniforms();
enum Prompt : unsigned { FreezePrompt=1, CuffPrompt=2, EscortPrompt=4, StopEscortPrompt=8, SearchPrompt=16,
    RearLeftPrompt=32, RearRightPrompt=64, FrontPrompt=128, BookPrompt=256, MarkTowPrompt=512 };
struct TargetPrompt { unsigned mask=0; Ped ped{}; Vehicle car{}; };
TargetPrompt targetOptions();
TargetPrompt towMarkOption();
struct FieldHint { Action action=Action::Release; Ped ped{}; Vehicle car{}; const wchar_t* label=nullptr; unsigned generation=0; bool native=false; float anchorY=0.f,anchorZ=.75f; };
void allowFieldInteractions(bool allowed,bool nativeTow=false);
FieldHint fieldHint();
FieldHint talkFocus();
void sendField(FieldHint shown);
Ped recordsSubject();
struct BookingForm { long long person=0; unsigned charges=0,proof=0,hearingMinutes=5; bool individual=false; };
unsigned observedCharges(Ped subject);
Ped bookingSubject();
std::wstring submitBooking(Action action,Ped subject,BookingForm form);
// Present only on confirmed intake. True identifies the currently accepted assignment's prisoner.
std::optional<bool> takeBooking();
enum class UnitEvent { Pursuit, Custody, TrafficStop, Uncuff };
std::optional<UnitEvent> takeUnitEvent();
std::optional<Action> takeServiceDispatch();
bool trafficPursuit();
bool trafficStopActive();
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
struct PlateScan {std::wstring plate,make,model,color;bool radioOnly=false,reportedStolen=false,bulletin=false;};
struct RadarTarget { bool hasTarget=false; std::wstring plate; std::optional<int> mph; };
struct LidarReading { RadarTarget front,rear; std::optional<int> patrolMph; };
bool canToggleRadar();
std::optional<LidarReading> lidarReading();
std::optional<PlateScan> takePlate();
struct PresentedSubject {Ped ped{}; bool male=false; uint64_t token=0; bool fromWorld=false; bool portrait=false;};
using PortraitCapture=uint64_t (*)(uint64_t);
void configurePortrait(PortraitCapture capture);
std::optional<PresentedSubject> takePresentedSubject();
struct IncidentStatus { const wchar_t* detail=L"Approach the assigned location."; bool started=false,finished=false; unsigned detained=0,outstanding=0; int nearestMetres=-1,spawnMetres=-1; };
IncidentStatus incidentStatus(const char* id);
struct TowInspection { float metres; bool onFoot; };
std::optional<TowInspection> roadsideVehicle();
std::optional<float> witnessDistance(const char* incident);
void sendTarget(Action action,TargetPrompt displayed);
template<class Free> int transportSeat(int passengers,Free free) {
    if(passengers<1 || passengers>64) return -2;
    if(passengers==1) return free(0)?0:-2;
    for(int i=1;i<passengers;++i) if(free(i)) return i;
    return -2;
}
}
