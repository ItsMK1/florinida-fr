#include <windows.h>
#include "patrol/menu-input.hpp"
#include "patrol/game-image.hpp"
#include "radial-direction.hpp"
#include <array>
#include <deque>
#include <cstdio>
#include <share.h>
#include <string>
#include <vector>
#include <utility>
#include <cwctype>
#include <cstring>
#include <optional>
#include "callouts.hpp"
#include "patrol.hpp"
#include "siren-box.hpp"
#include "language.hpp"
#include "mdt.hpp"
#include "patrol-audio.hpp"
#include "patrol/cuff-audio.hpp"
#include "renderer/api.h"
#include "vibrant/light-settings.hpp"
#include <algorithm>

static TownDispatch& dispatch() {
    static TownDispatch pool;
    return pool;
}
// Optional reflected light (2026-12-18). Radio thread only: the saved levels, the last
// FfrVibrantLightV1 reply, and the export lookup. FfrVibrantV1 and the patrol bridge are
// untouched. An older VIbrantFR.asi without this export simply reports not supported.
using VibrantLightFn=int(*)(unsigned,unsigned);
static VibrantLightFn vibrantLightExport(){
    const HMODULE module=GetModuleHandleW(L"VIbrantFR.asi"); // already loaded by VISE; never LoadLibrary
    if(!module)return nullptr;
    const auto address=GetProcAddress(module,"FfrVibrantLightV1");
    VibrantLightFn fn=nullptr;
    static_assert(sizeof(address)==sizeof(fn));
    memcpy(&fn,&address,sizeof(fn));
    return fn;
}
static VibrantLightFn (*vibrantLightLookup)()=&vibrantLightExport; // replaceable in tests
static unsigned lightLevels=ffrlight::packLevels(0,ffrlight::defaultRange);
static int lightStatus=ffrlight::notLoaded;
// Settings row labels are string literals, so a Choice label never dangles. Each fits one
// 18 px radio row (217 px); "Reflected light: Medium" wrapped.
// 0.8.2 radar: the first car above the limit is locked by itself.
static constexpr int radarLimits[]{0,30,40,50,60,70,80,90,100};
static constexpr const wchar_t* radarLimitLabels[]{L"Radar auto lock: Off",L"Radar auto lock: over 30 mph",L"Radar auto lock: over 40 mph",
    L"Radar auto lock: over 50 mph",L"Radar auto lock: over 60 mph",L"Radar auto lock: over 70 mph",L"Radar auto lock: over 80 mph",
    L"Radar auto lock: over 90 mph",L"Radar auto lock: over 100 mph"};
static_assert(std::size(radarLimits)==std::size(radarLimitLabels));
static size_t radarLimitStep=0;
static constexpr unsigned sirenVolumes[]{25,50,75,100};
static constexpr const wchar_t* sirenVolumeLabels[]{L"Siren volume: 25%",L"Siren volume: 50%",L"Siren volume: 75%",L"Siren volume: 100%"};
static_assert(std::size(sirenVolumes)==std::size(sirenVolumeLabels));
static constexpr const wchar_t* sirenPanelLabels[]{L"Siren box: Hidden",L"Siren box: Shown"};
static unsigned sirenPanel=1,sirenVolumeStep=1;
static constexpr const wchar_t* reflectionLabels[]{L"Reflections: Off",L"Reflections: Low",L"Reflections: Medium",L"Reflections: High"};
static constexpr const wchar_t* reachLabels[]{L"Light reach: Short",L"Light reach: Medium",L"Light reach: Long"};
static_assert(std::size(reflectionLabels)==ffrlight::brightnessCount && std::size(reachLabels)==ffrlight::rangeCount);

enum class State { Off, Available, Busy, Offer, EnRoute, Scene, Reported };
enum class Page { Radio, Tools, Coordinates, Dial, Patrol, Fleet, Armory, Locker, Workshop, Notebook, Board, MDT, Traffic, Requests, Dialogue, Transmissions, Custody, StationServices, Occupants, Lighting, Hotkeys, Dispatch, K9, Scene };
enum class Tool { None, Show, ShowH, Copy, CopyH, Waypoint, Station, Coordinates, Paste, Submit, Log, Dial, Character, Navigate, PatrolAction, FollowLead, FileLocally, Interview, InspectVehicle, DriverReport, FileOffline, ReadEntry, PreviewCall, Disposition, StandDown, Empty, Terminal, DialogueChoice, ReadTransmission, EditBinding, Department, Soon, BeginShift, SelectUnit, DispatchSetting, LightSetting, K9Command, AgencyGroup, BodyCam, RadarLimit, ChangedKeys, Language };
// Until the unit is assigned, patrol and automatic calls remain off.
enum class SignIn { Groups, Departments, Station, Callsigns };
static SignIn signIn=SignIn::Groups;
static agency::Group agencyGroup=agency::Group::Police;
static const patrolAudio::Callsign* unit=nullptr;
static constexpr wchar_t dialCharacters[]=L"0123456789-.,<";
static size_t dialIndex;
static HMODULE ownModule;
static Page menu=Page::Radio;
static size_t selected;
struct Choice { const wchar_t* label; State next{}; const char* event=""; Tool tool=Tool::None; int arg=0; uint64_t key=0; };
namespace terminal {
static std::vector<Choice> rows;
static std::wstring heading;
static const wchar_t* detail();
static bool key(UINT);
static bool editing();
static void open();
static void cancelLicenseRequest();
}
static Choice link(const wchar_t* name,Page next) { return {name,{},"",Tool::Navigate,int(next)}; }
static Choice action(const wchar_t* name,patrol::Action cmd,uint64_t key=0) { return {name,{},"",Tool::PatrolAction,int(cmd),key}; }
#include "dialogue-menu.inc"
static Page requestsOrigin=Page::Radio,dialogueOrigin=Page::Patrol;
static patrolAudio::Radio radioAudio;
static patrolAudio::CuffAudio cuffAudio;
static struct { bool on; ULONGLONG markedAt; const wchar_t* mark; } bodyCam;
static constexpr wchar_t bodyCamLabel[]=L"Body camera on / off";
static void toggleBodyCam();
static std::deque<std::wstring> radioTraffic;
static std::vector<std::wstring> trafficSnapshot;
static std::vector<Choice> transmissionRows;
static void logTransmission(const std::wstring& line) {
    if(line.empty()) return;
    SYSTEMTIME t{};GetLocalTime(&t);
    wchar_t stamp[12]{};swprintf_s(stamp,L"%02u:%02u  ",t.wHour,t.wMinute);
    radioTraffic.push_front(stamp+line);
    if(radioTraffic.size()>24) radioTraffic.pop_back();
}
static void refreshTransmissions() {
    trafficSnapshot.assign(radioTraffic.begin(),radioTraffic.end());
    transmissionRows.clear();
    for(size_t i=0;i<trafficSnapshot.size();++i)
        transmissionRows.push_back({trafficSnapshot[i].c_str(),{},"",Tool::ReadTransmission,static_cast<int>(i)});
    if(transmissionRows.empty()) transmissionRows.push_back({L"No transmissions this shift",{},"",Tool::ReadTransmission,-1});
}
struct CaseEntry { std::wstring subject, outcome; };
static std::deque<CaseEntry> notebook;
static std::vector<Choice> notebookRows,boardRows;
static std::wstring subjectOf(const TownCall& call) {
    switch(call.incident) {
        case Incident::Shooting: return isOfficerDown(call.id)?L"Officer down":isFloridaMan(call.id)?L"Man with a machine gun":L"Shots fired";
        case Incident::Pursuit: return isHitAndRun(call.id)?L"Hit and run":isPursuitAssist(call.id)?L"Assist on a pursuit":isCarjacking(call.id)?L"Carjacking":L"Stolen car";
        case Incident::StoreAlarm: return L"Store alarm";
        case Incident::Stabbing: return L"Stabbing";
        case Incident::Fight: return isRoadRage(call.id)?L"Road rage":L"Street fight";
        case Incident::Suspicious: return L"Suspicious person";
        case Incident::Medical: return L"Medical assist";
        case Incident::Drugs: return L"Drug deal";
        case Incident::Domestic: return L"Domestic disturbance";
        case Incident::Welfare: return L"Welfare check";
        case Incident::Crisis: return L"Person in crisis";
        case Incident::Crash: return L"Crash, driver trapped";
        case Incident::Assist: return isFelonyStop(call.id)?L"Assist on a felony stop":L"Assist on a traffic stop";
        case Incident::Mugging: return L"Street robbery";
        case Incident::Report: case Incident::Count: break;
    }
    std::wstring report=call.report;
    return report.substr(0,report.find(L'.'));
}
static void refreshBoard() {
    static const auto labels=[]{
        std::array<std::wstring,std::size(keyLentoCalls)> result;
        for(size_t i=0;i<result.size();++i) result[i]=subjectOf(keyLentoCalls[i]);
        return result;
    }();
    boardRows.clear();
    for(size_t i=0;i<labels.size();++i)
        if(keyLentoCalls[i].incident!=Incident::Report)
            boardRows.push_back({labels[i].c_str(),{},"",Tool::PreviewCall,int(i)});
}
static const TownCall* followUpStop;
static const wchar_t* filedOutcome;
static bool interviewed;
static bool clearFailed;
static const TownCall& stop() { return followUpStop ? *followUpStop : dispatch().active(); }
static unsigned offerSeconds=90;
static ULONGLONG nextOffer;
static bool endingShift;
static unsigned shiftIDs=0,shiftCleared=0,shiftIntakes=0,shiftPursuits=0;
static ULONGLONG shiftStarted=0;
static std::wstring lastReport;
static std::optional<gps::Point> assignedWaypoint;
static std::wstring routeDistance;
static ULONGLONG routeSetAt=0; // the call's waypoint was placed: its route is not in the log yet
static bool clearingArrivalRoute;
static bool clearingBookedCall;
static bool spawnLogged;
static void refreshNotebook() {
    notebookRows.clear();
    for (size_t i=0;i<notebook.size();++i)
        notebookRows.push_back({notebook[i].subject.c_str(),{},"",Tool::ReadEntry,int(i)});
    if(notebookRows.empty()) notebookRows.push_back({L"No cleared calls yet",{},"",Tool::ReadEntry,-1});
}
using IncidentReader=patrol::IncidentStatus (*)(const char*);
static const std::vector<Choice>& hotkeyRows();
static const std::vector<Choice>& dispatchSettingsRows();
static const wchar_t* dispatchSettingsDetail(size_t row);
static constexpr wchar_t plateCheckLabel[]=L"Radio plate check";
// 0.8.0 R13. The Traffic stop page's last two rows, listed only while the running stop can be moved. newSpotShown is
// the stop that row was listed for: refreshNewSpot() keeps it, and selecting the row sends exactly that stop.
static constexpr wchar_t newSpotLabel[]=L"Find a new spot";
static constexpr wchar_t pinSpotLabel[]=L"Use GPS pin for stop";
static patrol::WheelContext newSpotShown{};
static bool newSpotListed() { return newSpotShown.slot(patrol::Action::FindNewSpot)>=0; }
// 0.8.0 K9 Patrol (DutchxArms' K9 Patrol 0.8.20, native port). Fixed labels and order, every command always
// listed: a saved shortcut keeps its meaning (Recall never spawns) and the backend explains a refusal.
// Lethal attack exists only as its own named row; nothing escalates from Tackle.
static const std::vector<Choice>& k9Choices() {
    using A=patrol::Action;
    auto row=[](const wchar_t* name,A cmd){return Choice{name,{},"",Tool::K9Command,int(cmd)};};
    static const std::vector<Choice> rows{row(L"Spawn K9",A::K9Spawn),row(L"Adopt focused dog",A::K9Adopt),
        row(L"Recall K9",A::K9Recall),row(L"Stay",A::K9Stay),row(L"Sit",A::K9Sit),row(L"Lie down",A::K9Lie),
        row(L"Heal K9",A::K9Heal),row(L"Track target",A::K9Track),row(L"Contain target",A::K9Contain),
        row(L"Tackle target",A::K9Tackle),row(L"Attack target (lethal)",A::K9Attack),row(L"Load K9 into vehicle",A::K9Enter),
        row(L"Unload K9",A::K9Exit),row(L"Toggle auto ride",A::K9Auto),row(L"Toggle follow distance",A::K9Distance),
        row(L"Dismiss K9",A::K9Dismiss)};
    return rows;
}
static const std::vector<Choice>& choices(State state,IncidentReader readIncident=patrol::incidentStatus) {
    if(menu==Page::Hotkeys) return hotkeyRows();
    if(menu==Page::Dispatch) return dispatchSettingsRows();
    if(menu==Page::K9) return k9Choices();
    if(menu==Page::MDT) return terminal::rows;
    if(menu==Page::Dialogue) return conversationMenu::choices();
    if(menu==Page::Transmissions) return transmissionRows;
    static const Choice mdtLink=link(L"Mobile data terminal",Page::MDT);
    static const Choice notes=link(L"Shift notebook",Page::Notebook);
    if(menu==Page::Notebook) return notebookRows;
    if(menu==Page::Board) return boardRows;
    static const Choice patrolLink=link(L"Police services",Page::Patrol);
    using A=patrol::Action;
    static const Choice units=link(L"Request assistance",Page::Requests);
    static const Choice talk=link(L"Talk to person",Page::Dialogue);
    static const std::vector<Choice> assistance{
        action(L"Patrol backup",A::RequestGround),action(L"Airship",A::RequestAir),
        action(L"EMS",A::RequestEMS),action(L"Fire department",A::RequestFire),
        action(L"Mark vehicle for tow",A::MarkTowVehicle),action(L"Tow truck (hook)",A::Tow),action(L"Load onto flatbed",A::Flatbed),action(L"Coroner",A::Coroner),
        link(L"Radio traffic",Page::Transmissions),action(L"Dismiss responding units",A::DismissResponders),
        action(L"Cancel recovery",A::CancelRecovery),action(L"Motorcycle backup",A::RequestGround,patrol::MotorcycleBackup),action(L"Roadblock with spikes",A::Roadblock),
        action(L"Partner, call or dismiss",A::Partner)};
    if(menu==Page::Requests) return assistance;
    static const Choice stopLink=link(L"Traffic stop",Page::Traffic);
    static const auto askID=action(L"Ask for ID",A::AskID);
    static const Choice custodyLink=link(L"Custody and transport",Page::Custody);
    static const Choice stationServices=link(L"Station services",Page::StationServices);
    static const Choice hotkeys=link(L"Hotkeys",Page::Hotkeys);
    static const Choice changedKeys{L"My changed keys",{},"",Tool::ChangedKeys};
    static std::vector<Choice> stopOptions{action(L"Pull over vehicle ahead",A::TrafficStop),askID,talk,
        link(L"Driver and vehicle",Page::Occupants),link(L"Scene and evidence",Page::Scene),units,mdtLink,action(L"End traffic stop",A::EndTrafficStop),
        action(plateCheckLabel,A::RadioPlate),action(L"Radar and plate reader on / off",A::ToggleRadar),
        action(L"Lock or release radar speed",A::LockRadar),{radarLimitLabels[0],{},"",Tool::RadarLimit},link(L"K9 Patrol",Page::K9)};
    static const std::vector<Choice> occupants{action(L"Order driver out",A::DriverOut),action(L"Order passengers out",A::PassengersOut),
        action(L"Search nearby vehicle",A::SearchVehicle),action(L"Search stopped occupants",A::SearchOccupants),action(L"Mark vehicle for tow",A::MarkTowVehicle),
        action(L"Breath test",A::BreathTest),action(L"Serve printed ticket",A::ServeTicket)};
    if(menu==Page::Occupants) return occupants;
    static const std::vector<Choice> sceneTools{action(L"Photograph evidence",A::Photograph),action(L"Collect evidence",A::CollectEvidence),
        action(L"Store or take evidence bags",A::TakeBags),action(L"Place cone",A::PlaceCone),action(L"Place barrier",A::PlaceBarrier),
        action(L"Remove cones and barriers",A::ClearSceneProps),{bodyCamLabel,{},"",Tool::BodyCam}};
    if(menu==Page::Scene) return sceneTools;
    static auto movableStop=[]{ // the same rows, then the contextual one: row numbers unchanged
        auto rows=stopOptions;
        rows.push_back(action(newSpotLabel,A::FindNewSpot));
        rows.push_back(action(pinSpotLabel,A::FindNewSpot));
        return rows;
    }();
    if(menu==Page::Traffic) {
        auto& rows=newSpotListed()?movableStop:stopOptions;
        for(auto& row:rows)if(row.tool==Tool::RadarLimit)row.label=radarLimitLabels[radarLimitStep];
        return rows;
    }
    static std::vector<Choice> police{askID,talk,action(L"Order to freeze",A::Freeze),custodyLink,link(L"Driver and vehicle",Page::Occupants),
        link(L"Scene and evidence",Page::Scene),link(L"K9 Patrol",Page::K9),link(L"Emergency lighting",Page::Lighting),mdtLink,
        stationServices,link(L"Dispatch settings",Page::Dispatch),hotkeys,changedKeys,{L"Language",{},"",Tool::Language}};
    police.back().label=language::list[language::selected].row;
    // 0.7.0 Test #5: the VIbrant FR presets by their real names; the companion decides availability.
    // Two settings rows follow the presets, so preset order and preset shortcuts are unchanged.
    if(menu==Page::Lighting){
        // Built once. A call only repoints the two settings labels at literals: no clear, no reallocation.
        static std::vector<Choice> lighting=[]{
            std::vector<Choice> rows;
            for(unsigned i=0;i<patrol::lightPresetCount;++i)rows.push_back(action(patrol::lightPresets[i],patrol::Action::FlashPattern,i+1));
            rows.push_back({reflectionLabels[0],{},"",Tool::LightSetting,0});
            rows.push_back({reachLabels[ffrlight::defaultRange],{},"",Tool::LightSetting,1});
            rows.push_back({sirenPanelLabels[1],{},"",Tool::LightSetting,2});
            rows.push_back({sirenVolumeLabels[1],{},"",Tool::LightSetting,3});
            return rows;
        }();
        lighting[patrol::lightPresetCount].label=reflectionLabels[ffrlight::packedBrightness(lightLevels)];
        lighting[patrol::lightPresetCount+1].label=reachLabels[ffrlight::packedRange(lightLevels)];
        lighting[patrol::lightPresetCount+2].label=sirenPanelLabels[sirenPanel];
        lighting[patrol::lightPresetCount+3].label=sirenVolumeLabels[sirenVolumeStep];
        return lighting;
    }
    static const std::vector<Choice> custody{action(L"Cuff subject",A::Cuff),action(L"Search stopped subject",A::Search),
        action(L"Walking escort",A::Drag),action(L"Put in or take out of car",A::Seat),action(L"Request prisoner pickup",A::Pickup),
        action(L"Book at jail intake",A::Book),action(L"Release subject",A::Release)};
    static const std::vector<Choice> facilities{link(L"Vehicle motor pool",Page::Fleet),link(L"Vehicle workshop",Page::Workshop),link(L"Armory",Page::Armory),link(L"Locker",Page::Locker)};
    if(menu==Page::Custody) return custody;
    if(menu==Page::StationServices) return facilities;
    // A department with physical points has no station services on the radio.
    static const auto deskPolice=[]{
        auto rows=police;
        rows.erase(std::find_if(rows.begin(),rows.end(),[](const Choice& c){return c.tool==Tool::Navigate && c.arg==int(Page::StationServices);}));
        return rows;
    }();
    if(menu==Page::Patrol) return agency::current().desk?deskPolice:police;
    static const std::vector<Choice> workshop{action(L"Next livery",A::NextLivery),action(L"Fit patrol livery",A::Livery),
        action(L"Paint: Patrol white",A::Paint,0),action(L"Paint: Midnight black",A::Paint,1),
        action(L"Paint: Navy",A::Paint,2),action(L"Paint: Silver",A::Paint,3),
        action(L"Toggle roof light bar",A::LightBar),action(L"Toggle scanner hardware",A::Equipment,0),
        action(L"Change patrol wheels",A::CycleWheels),action(L"Use this car's wheels for new units",A::SaveWheels)};
    if(menu==Page::Workshop) return workshop;
    if(menu==Page::Fleet || menu==Page::Armory || menu==Page::Locker) {
        static std::vector<Choice> catalog;
        static Page loaded=Page::Radio;
        static unsigned loadedFor=0;
        if(loaded!=menu || loadedFor!=agency::selected.load()) {
            loaded=menu; loadedFor=agency::selected.load(); catalog.clear();
            const auto& entries=menu==Page::Fleet?patrol::vehicles():menu==Page::Armory?patrol::weapons():patrol::uniforms();
            for(const auto& e:entries) catalog.push_back(action(e.label.c_str(),menu==Page::Fleet?A::Spawn:menu==Page::Armory?A::Issue:A::Wear,e.key));
            if(catalog.empty()) catalog.push_back({L"No verified items",{},"",Tool::Empty});
        }
        return catalog;
    }

    static const std::vector<Choice> tools{
        {L"Show XYZ",{},"",Tool::Show},{L"Show XYZH",{},"",Tool::ShowH},
        {L"Copy current XYZ",{},"",Tool::Copy},{L"Copy current XYZH",{},"",Tool::CopyH},
        {L"TP to waypoint",{},"",Tool::Waypoint},{L"TP to coords",{},"",Tool::Coordinates},
        {L"Log my XYZ",{},"",Tool::Log}};
    static const std::vector<Choice> entry{
        {L"Teleport",{},"",Tool::Submit},{L"Paste XYZ",{},"",Tool::Paste},{L"Type with D-pad",{},"",Tool::Dial}};
    static const std::vector<Choice> dial{{L"",{},"",Tool::Character}};
    if(menu==Page::Dial) return dial;
    if(menu==Page::Tools) return tools;
    if(menu==Page::Coordinates) return entry;
    static const Choice station{L"Teleport to Station",{},"",Tool::Station};
    static const Choice endShift{L"Go off duty",State::Off,"OFF DUTY"};
    static const std::vector<Choice> groups{{L"Police",{},"",Tool::AgencyGroup,int(agency::Group::Police)},
        {L"Sheriff",{},"",Tool::AgencyGroup,int(agency::Group::Sheriff)},{L"Highway",{},"",Tool::AgencyGroup,int(agency::Group::Highway)}};
    static const auto departments=[]{
        std::array<std::vector<Choice>,3> rows;
        for(size_t i=0;i<std::size(agency::list);++i) {
            const auto& a=agency::list[i];
            rows[size_t(a.group)].push_back({a.label,{},"",a.ready?Tool::Department:Tool::Soon,int(i)});
        }
        return rows;
    }();
    static const std::vector<Choice> off{{L"Go on duty",{},"",Tool::BeginShift},station,notes,hotkeys,changedKeys};
    static const std::vector<Choice> deskOff{station,notes,hotkeys,changedKeys}; // on duty at the station's own point
    static const auto signs=[]{
        std::vector<Choice> rows;
        for(const auto& sign:patrolAudio::callsigns)
            rows.push_back({sign.label,State::Available,"ON DUTY / available",Tool::SelectUnit});
        return rows;
    }();
    static const std::vector<Choice> ready{{L"Request dispatch",State::Offer,"offered"},
        {L"Set busy",State::Busy,"BUSY"},link(L"Dispatch board",Page::Board),stopLink,patrolLink,units,mdtLink,notes,station,endShift};
    static const std::vector<Choice> busy{{L"Set available",State::Available,"AVAILABLE"},stopLink,patrolLink,units,mdtLink,notes,station,endShift};
    static const std::vector<Choice> offer{{L"Accept call",State::EnRoute,"accepted"},
        {L"Decline call",State::Available,"declined / available"},patrolLink,station,endShift};
    static const Choice waypoint{L"Set call waypoint again",State::EnRoute};
    static const Choice disposition{L"File call outcome",{},"",Tool::Disposition};
    static const std::vector<Choice> route{waypoint,patrolLink,station,endShift};
    static const std::vector<Choice> priorityRoute{waypoint,patrolLink,units,
        {L"Request relief and stand down",{},"",Tool::StandDown},station,endShift};
    static const std::vector<Choice> finishedRoute{disposition,patrolLink,units,
        {L"Request relief and stand down",{},"",Tool::StandDown},station,endShift};
    static const std::vector<Choice> scene{{L"Radio report",State::Reported,"scene report transmitted"},patrolLink,station,endShift};
    static const std::vector<Choice> reported{{L"Clear scene",State::Available,"cleared / available"},patrolLink,station,endShift};
    switch(state) {
        case State::Available: return ready;
        case State::Busy: return busy;
        case State::Offer: return offer;
        case State::EnRoute:
            if(stop().incident==Incident::Report) return route;
            return readIncident(stop().id).finished?finishedRoute:priorityRoute;
        case State::Scene:
            if(stop().incident!=Incident::Report) {
                static std::vector<Choice> response{{L"Check suspect status",{},"",Tool::Disposition},patrolLink,units,{L"Request relief and stand down",{},"",Tool::StandDown},station,endShift};
                response.front().label=readIncident(stop().id).finished?disposition.label:
                    stop().incident==Incident::Medical?L"Check patient status":L"Check suspect status";
                return response;
            }
            if(std::string_view(stop().id)=="KL-TOW") {
                static const std::vector<Choice> tow{{L"Inspect marked vehicle",{},"",Tool::InspectVehicle},
                    {L"Request tow from driver report",{},"",Tool::DriverReport},patrolLink,station,endShift};
                return tow;
            }
            if(stop().interview && !interviewed) {
                static std::vector<Choice> interview{{L"",{},"",Tool::Interview},patrolLink,station,endShift};
                interview.front().label=stop().interview;
                return interview;
            }
            if(stop().followUp) {
                static std::vector<Choice> branches;
                static const TownCall* built=nullptr;
                if(built!=&stop()) {
                    built=&stop();
                    branches={{built->radioAction,{},"",Tool::FollowLead},{built->localAction,{},"",Tool::FileLocally},patrolLink,station,endShift};
                }
                return branches;
            }
            return scene;
        case State::Reported: {
            static const std::vector<Choice> retry{{L"Retry clearing waypoint",State::Available,"cleared / available"},
                {L"Close report (GPS unconfirmed)",{},"",Tool::FileOffline},patrolLink,station,endShift};
            return clearFailed?retry:reported;
        }
        default:
            return signIn==SignIn::Groups?groups:signIn==SignIn::Departments?departments[size_t(agencyGroup)]:
                   signIn==SignIn::Callsigns?signs:agency::current().desk?deskOff:off;
    }
}
static State state=State::Off;
static gps::Result gpsStatus=gps::Result::Idle;
static bool moving;
static Tool shown=Tool::None;
static std::wstring coordText,liveXYZ;
static ULONGLONG nextXYZ;
static const wchar_t* title() {
    if(menu==Page::Lighting) return L"EMERGENCY LIGHTING";
    if(menu==Page::Hotkeys) return L"HOTKEYS";
    if(menu==Page::Dispatch) return L"DISPATCH SETTINGS";
    if(menu==Page::Custody) return L"CUSTODY AND TRANSPORT";
    if(menu==Page::StationServices) return L"STATION SERVICES";
    if(menu==Page::Occupants) return L"DRIVER AND VEHICLE";
    if(menu==Page::Scene) return L"SCENE AND EVIDENCE";
    if(menu==Page::Requests) return L"ASSISTANCE";
    if(menu==Page::Dialogue) return conversationMenu::heading();
    if(menu==Page::Transmissions) return L"RADIO TRAFFIC";
    if(menu==Page::Traffic) return L"TRAFFIC STOP";
    if(menu==Page::K9) return L"K9 PATROL";
    if(menu==Page::MDT) return terminal::heading.c_str();
    if(menu==Page::Notebook) return L"SHIFT NOTEBOOK";
    if(menu==Page::Board) return L"DISPATCH BOARD";
    if(menu>=Page::Patrol) {
        constexpr const wchar_t* names[]{L"POLICE SERVICES",L"MOTOR POOL",L"ARMORY",L"LOCKER",L"VEHICLE WORKSHOP"};
        return names[int(menu)-int(Page::Patrol)];
    }
    if(menu==Page::Tools) return L"TOOLS";
    if(menu==Page::Coordinates || menu==Page::Dial) return L"TP TO COORDS";
    switch(state) {
        case State::Available: return L"AVAILABLE";
        case State::Busy: return L"BUSY";
        case State::Offer: return L"CALL OFFER";
        case State::EnRoute: return L"EN ROUTE";
        case State::Scene: return L"ON SCENE";
        case State::Reported: return L"REPORT FILED";
        default: return signIn==SignIn::Groups?L"SELECT AGENCY":signIn==SignIn::Departments?L"SELECT DEPARTMENT":
                        signIn==SignIn::Callsigns?L"SELECT CALLSIGN":L"OFF DUTY";
    }
}
static std::wstring positionNote;
static const wchar_t* detail() {
    if(menu==Page::Hotkeys && positionNote.empty()) return L"Choose a control to rebind by key or controller. F3 or Y binds any radio row. F2 cycles patterns in Emergency lighting.";
    if(menu==Page::Dialogue && (patrol::conversation().subject.valid() || positionNote.empty())) return conversationMenu::detail();
    if(!positionNote.empty()) return positionNote.c_str();
    if(menu==Page::K9) {
        static std::wstring k9Text; // the backend's live status line
        k9Text=patrol::k9Status().text;
        return k9Text.empty()?L"No K9 with you. Spawn one or adopt a dressed Malinois in focus.":k9Text.c_str();
    }
    if(menu==Page::Dispatch) return dispatchSettingsDetail(selected);
    if(menu==Page::Lighting){
        if(selected<patrol::lightPresetCount)return L"F2 cycles presets.\nN cycles siren stages.";
        if(selected>=patrol::lightPresetCount+2)return L"Lights, siren, tone, horn and turn signals have their own keys while you drive. See Hotkeys.";
        switch(lightStatus){
            case ffrlight::notLoaded: return L"Needs a VIbrant FR build with reflected light. Off keeps the light bar alone.";
            case ffrlight::unavailable: return L"Reflected light is unavailable. VIbrant FR could not verify the light functions or stopped them. The light bar is unaffected.";
            case ffrlight::invalid: return L"VIbrant FR refused this setting. Nothing is drawn.";
            case ffrlight::active: return L"Reflected light is following the confirmed red and blue flashes on your unit.";
            default: return ffrlight::packedBrightness(lightLevels)?
                L"Waiting for a confirmed VIbrant FR pattern on your unit. DVI Ultra presets and Amber Sweep add no reflected light.":
                L"Off by default. Adds red and blue light around your own unit, timed to confirmed VIbrant FR flashes.";
        }
    }
    if(menu==Page::Custody) return L"Manage the detained person.";
    if(menu==Page::StationServices) return L"Choose a station facility.";
    if(menu==Page::Occupants) return L"Approach the driver or the vehicle.";
    if(menu==Page::Scene) return L"Stand at the evidence, your trunk or a clear spot.";
    if(menu==Page::Requests) return L"Select a service for your scene.";
    if(menu==Page::Transmissions) return L"Select a transmission to read it in full.";
    if(menu==Page::MDT) return terminal::detail();
    if(menu==Page::Traffic) {
        const auto& rows=choices(state);
        if(selected<rows.size() && rows[selected].label==newSpotLabel) return L"Send the stopped driver on to another roadside spot.";
        if(selected<rows.size() && rows[selected].label==pinSpotLabel) return L"Mark a clear spot ahead on the right on your map, then select this row.";
        if(selected<rows.size() && rows[selected].tool==Tool::RadarLimit) return L"The radar locks the first car above this speed, with its plate. The row above releases it.";
        return L"Follow the vehicle to a stop, then approach the window.";
    }
    if(menu==Page::Board) return L"Choose a call to hear the briefing. Accept or decline on the radio.";
    if(menu==Page::Notebook) return L"Select a cleared call to read its disposition.";
    if(menu==Page::Patrol) return L"Face a civilian on foot for a stop. Cuff from arm's reach.";
    if(menu==Page::Fleet) return L"Highlight a vehicle and confirm to collect it on the pad.";
    if(menu>=Page::Fleet) return L"Use this service at its configured station location.";
    if(menu==Page::Dial) return L"Up/down picks a character. Right enters it. Left returns.";
    if(menu==Page::Coordinates) return L"Type X, Y, Z or paste a copied position.";
    if(menu==Page::Tools) return L"Position and travel";
    switch(state) {
        case State::Available: {
            static std::wstring line;
            line=agency::current().area+std::wstring(L" patrol. Dispatch is standing by.");
            return line.c_str();
        }
        case State::Busy: return L"Dispatch is holding calls.";
        case State::Offer: return gpsStatus==gps::Result::Idle ? dispatch().active().report : gps::description(gpsStatus);
        case State::EnRoute:
            if(stop().incident!=Incident::Report && (gpsStatus==gps::Result::Idle || gpsStatus==gps::Result::Set))
                return patrol::incidentStatus(stop().id).detail;
            return gpsStatus==gps::Result::Idle ? stop().approach : gps::description(gpsStatus);
        case State::Scene: if(stop().incident!=Incident::Report) {
                const auto status=patrol::incidentStatus(stop().id);
                static std::wstring brief;
                brief=status.detail;
                if(stop().incident!=Incident::Medical && status.started && !status.finished) brief+=L"  "+std::to_wstring(status.detained)+L" detained / "+
                    std::to_wstring(status.outstanding)+L" outstanding.";
                if(status.nearestMetres>=0) brief+=L"  Nearest marker: "+std::to_wstring(status.nearestMetres)+L" m.";
                return brief.c_str();
            }
            return stop().interview && !interviewed
            ? L"Approach the reporting party and take a statement. Dispatch can relay it if the contact is unavailable."
            : stop().finding;
        case State::Reported: return gpsStatus==gps::Result::Idle ? filedOutcome : gps::description(gpsStatus);
        default:
            if(signIn==SignIn::Groups)return L"Choose police, sheriff or highway patrol.";
            if(signIn==SignIn::Departments){
                const auto& rows=choices(state);
                return selected<rows.size() && rows[selected].tool==Tool::Soon?L"This department is coming soon.":L"Choose your department.";
            }
            if(signIn==SignIn::Callsigns)return selected<std::size(patrolAudio::callsigns)?
                patrolAudio::callsigns[selected].spoken:L"Choose your unit.";
            return agency::current().desk?L"Go on duty at the clock icon inside the station.":L"Start here or travel to the station.";
    }
}

enum Control { Toggle, Up, Down, Select, Back, Phone, PhoneBack, Freeze, Cuff, ToolsToggle, FleetPickup,
    QuickFreeze, QuickCuff, QuickDrag, QuickSeat, QuickMDT, QuickStop, FieldAction, MarkTowKey, QuickRadar, QuickTackle, QuickReady, QuickLock, Radial,
    SirenLights, SirenSound, SirenTone, SirenHorn, SirenSecond, SignalLeft, SignalRight, SignalHazards, HighBeams, Headlights, Count }; // the last ten in sirenBox::Key order
static constexpr const wchar_t* controlNames[]{L"Toggle",L"Up",L"Down",L"Select",L"Back",L"PhoneOpen",L"PhoneBack",L"Freeze",L"Cuff",L"ToolsToggle",L"FleetPickup",
    L"QuickFreeze",L"QuickCuff",L"QuickDrag",L"QuickSeat",L"QuickMDT",L"QuickStop",L"FieldAction",L"MarkTow",L"QuickRadar",L"QuickTackle",L"QuickReady",L"QuickLock",L"Radial",
    L"SirenLights",L"SirenSound",L"SirenTone",L"SirenHorn",L"SirenSecond",L"SignalLeft",L"SignalRight",L"SignalHazards",L"HighBeams",L"Headlights"};
static constexpr const wchar_t* controlLabels[]{L"Open radio",L"Browse up",L"Browse down",L"Select",L"Back",L"Phone open",L"Phone back",L"Context left",L"Context right",L"Coordinate tools",L"Motor pool pickup",
    L"Freeze",L"Cuff",L"Escort",L"Seat / take out",L"Mobile data terminal",L"Pull over",L"Suggested action",L"Mark empty car for tow",L"ALPR and lidar (driver)",L"Tackle",
    L"Ready stance (hand by holster)",L"Lock radar speed (driver)",L"Action wheel",
    L"Emergency lights (driver)",L"Siren on / off (driver)",L"Siren tone, hold: manual (driver)",L"Air horn, hold (driver)",L"Second siren (driver)",
    L"Left turn signal (driver)",L"Right turn signal (driver)",L"Hazard lights, hold (driver)",L"High beams (driver)",L"Headlights (driver)"};
static_assert(std::size(controlNames)==Count && std::size(controlLabels)==Count);
static std::array<UINT,Count> keys,chords,defaultKeys,defaultChords;
static_assert(Count-SirenLights==sirenBox::keyCount);
static bool sirenControl(int c){return c>=SirenLights && c<Count;}
// Siren box keys only act while driving with the radio closed, so a key used on foot, at a station or in the radio can double.
static bool mayShare(int a,int b){
    if(sirenControl(a)==sirenControl(b))return false;
    const int other=sirenControl(a)?b:a;
    for(int c:{Up,Down,Select,Back,PhoneBack,FleetPickup,QuickTackle,QuickReady})if(other==c)return true;
    return false;
}
static std::array<bool,Count> held;
static std::array<bool,256> captured;
static std::array<bool,256> responseHeld{};
static UINT dispatchReply;
static ULONGLONG replyExpiry;
static constexpr wchar_t dispatchPrompt[]=L"Dispatch | Y Accept / N Decline | ";
static UINT selectAlt,selectMouse;
static std::deque<Control> keyEvents;
static constexpr UINT inputReady=WM_APP+7;
static HHOOK keyboardHook,mouseHook;
static std::wstring directory,notice;
static std::wstring settingsPath;
static HWND panel;
static bool opened,logFailed,wasFocused,phoneRequested;
static bool nearPickup,nearGas;
static const wchar_t* nearStep=nullptr; // patrol::scenePrompt
static std::optional<patrol::Site> deskSite; // the station point the player stands at, for departments that use them
// Off duty only the duty point works. On duty the others do.
static bool deskReady() { return deskSite && (state==State::Off)==(*deskSite==patrol::Duty); }
static std::wstring pickupHint,freezeKey,cuffKey;
static unsigned targetMask;
static patrol::FieldHint displayedField;
static patrol::FieldHint pendingTalk;
struct ContextButton { patrol::Action action; const wchar_t* label; };
static ContextButton contextButton(unsigned mask,bool primary) {
    using namespace patrol;
    if(primary) {
        if(mask&BookPrompt) return {Action::Book,L"Book at jail intake"};
        if(mask&StopEscortPrompt) return {Action::Drag,L"Stop escort"};
        if(mask&EscortPrompt) return {Action::Drag,L"Escort subject"};
        if((mask&SearchPrompt) && (mask&CuffPrompt)) return {Action::Search,L"Search subject"};
        if(mask&FreezePrompt) return {Action::Freeze,L"Order to freeze"};
    } else {
        if(mask&TakeOutPrompt) return {Action::Seat,L"Take out of car"};
        if(mask&RearLeftPrompt) return {Action::Seat,L"Seat in rear left"};
        if(mask&RearRightPrompt) return {Action::Seat,L"Seat in rear right"};
        if(mask&FrontPrompt) return {Action::Seat,L"Seat in front passenger seat"};
        if(mask&CuffPrompt) return {Action::Cuff,L"Cuff subject"};
        if(mask&SearchPrompt) return {Action::Search,L"Search subject"};
    }
    return {Action::Release,nullptr};
}
static ULONGLONG noticeUntil;

// The v1 menu_share Page in LARP 33974a0. LARP owns the mapping for process lifetime.
using MenuPage=menuInput::Page;
static MenuPage* page;
static bool ownsHold;
static bool pickupAvailable() { return (nearPickup || nearGas || nearStep) && !opened && !ownsHold && !phoneRequested; }
static MenuPage* findPage() {
    if(menuInput::isVodka()) return &menuInput::local;
    auto p=reinterpret_cast<MenuPage*>(0x5A524F580000ull);
    MEMORY_BASIC_INFORMATION info{};
    if (!VirtualQuery(p,&info,sizeof(info))) return nullptr;
    // Frontier normally leaves the optional controller page unmapped. Keyboard
    // and mouse work independently. Never treat an unknown mapping as our own.
    if (info.State==MEM_FREE) return &menuInput::local;
    if (info.AllocationBase!=p ||
        info.State!=MEM_COMMIT || info.Protect!=PAGE_READWRITE || info.RegionSize<sizeof(*p)) return nullptr;
    if (InterlockedCompareExchange(&p->magic,0,0)!=0x5A524F58 ||
        InterlockedCompareExchange(&p->version,0,0)!=1) return nullptr;
    return p;
}
static void releaseHold() {
    if (ownsHold) InterlockedExchange(&page->open,0);
    ownsHold=false;
}
static bool appendRecord(const wchar_t* path,const char* event) {
    // A read-only live tail must not block all subsequent gameplay events.
    FILE* file = _wfsopen(path,L"a",_SH_DENYWR);
    if(!file)return false;
    SYSTEMTIME t;
    GetSystemTime(&t);
    int written = fprintf(file,"%04u-%02u-%02uT%02u:%02u:%02uZ  %s\n",
        t.wYear,t.wMonth,t.wDay,t.wHour,t.wMinute,t.wSecond,event);
    return fclose(file)==0 && written>=0;
}
static void record(const char* event) {
    logFailed=!appendRecord((directory + L"Florinida FR.log").c_str(),event);
}

static bool gameFocused(HWND w=GetForegroundWindow()) {
    DWORD pid=0;

    GetWindowThreadProcessId(w,&pid);
    return w && w!=panel && pid==GetCurrentProcessId() && !IsIconic(w);
}
static std::wstring formatXYZ(gps::Position p,std::optional<float> h={}) {
    wchar_t value[100];
    if(h) swprintf_s(value,L"%.3f, %.3f, %.3f, %.6f",p.x,p.y,p.z,*h);
    else swprintf_s(value,L"%.3f, %.3f, %.3f",p.x,p.y,p.z);
    return value;
}
static bool parseXYZ(const std::wstring& text,gps::Position& out) {
    const wchar_t* start=text.c_str();
    float values[3]{};
    for(int i=0;i<3;++i) {
        wchar_t* end=nullptr;
        values[i]=wcstof(start,&end);
        if(end==start) return false;
        start=end;
        while(iswspace(*start)) ++start;
        if(i<2) {
            if(*start==L',') ++start;
            else if(start==end) return false;
        }
    }
    out={values[0],values[1],values[2]};
    return !*start && gps::validDestination(out);
}
static bool copyXYZ(const std::wstring& text) {
    const size_t bytes=(text.size()+1)*sizeof(wchar_t);
    HGLOBAL mem=GlobalAlloc(GMEM_MOVEABLE,bytes);
    if(!mem) return false;
    void* ptr=GlobalLock(mem);
    if(!ptr) { GlobalFree(mem); return false; }
    std::memcpy(ptr,text.c_str(),bytes);
    GlobalUnlock(mem);
    bool ok=false;
    if(OpenClipboard(panel)) {
        ok=EmptyClipboard() && SetClipboardData(CF_UNICODETEXT,mem)!=nullptr;
        CloseClipboard();
    }
    if(!ok) GlobalFree(mem);
    return ok;
}
static void pasteXYZ() {
    positionNote=L"Clipboard needs three numbers: X, Y, Z.";
    if(!OpenClipboard(panel)) { positionNote=L"Clipboard busy. Try again."; return; }
    HANDLE mem=GetClipboardData(CF_UNICODETEXT);
    if(mem) {
        auto p=static_cast<const wchar_t*>(GlobalLock(mem));
        if(p) {
            size_t length=wcsnlen_s(p,(std::min)(size_t(129),GlobalSize(mem)/sizeof(wchar_t)));
            gps::Position value{};
            if(length && length<129 && length<GlobalSize(mem)/sizeof(wchar_t) &&
               parseXYZ(std::wstring(p,length),value)) {
                coordText.assign(p,length);
                positionNote.clear();
            }
            GlobalUnlock(mem);
        }
    }
    CloseClipboard();
}
static bool pasteRequested;
static std::array<bool,256> typingHeld;
static void activateShortcut();
static UINT binding(const wchar_t* section,const wchar_t* key,UINT fallback,UINT max);
#include "radio-radial.inc"
#include "radio-hotkeys.inc"
static int wheelCapture(UINT vk,bool down); // radial-input.inc: 1 swallow, 0 pass untouched, -1 not the wheel's
static bool editKey(UINT vk,bool down) {
    if(releasedKey(vk) || vk>=typingHeld.size()) return false;
    if(!down && typingHeld[vk]) { typingHeld[vk]=false; return true; }
    if(down && typingHeld[vk]) return true;
    // capture() owns a press it already took: the Select press that opens a binding editor keeps its
    // repeats and release there, so it is never offered as the new key or left stuck as captured.
    if(captured[vk]) return false;
    if(gameFocused() && handleBindingInput(vk,down)) {
        if(down && vk!=VK_MENU && vk!=VK_LMENU && vk!=VK_RMENU) typingHeld[vk]=true;
        return true;
    }
    if(down && vk!=keys[QuickMDT] && opened && menu==Page::MDT && gameFocused() && terminal::key(vk)) {typingHeld[vk]=true;return true;}
    if(!down || !opened || menu!=Page::Coordinates || !gameFocused() || moving) return false;
    wchar_t c=0;
    if(vk>='0' && vk<='9') c=static_cast<wchar_t>(vk);
    else if(vk>=VK_NUMPAD0 && vk<=VK_NUMPAD9) c=static_cast<wchar_t>(L'0'+vk-VK_NUMPAD0);
    else if(vk==VK_OEM_MINUS || vk==VK_SUBTRACT) c=L'-';
    else if(vk==VK_OEM_PERIOD || vk==VK_DECIMAL) c=L'.';
    else if(vk==VK_OEM_COMMA || vk==VK_SEPARATOR) c=L',';
    else if(vk==VK_SPACE) c=L' ';
    else if(vk=='V' && (GetAsyncKeyState(VK_CONTROL)&0x8000)) pasteRequested=true;
    else if(vk==VK_BACK) { if(!coordText.empty()) coordText.pop_back(); }
    else return false;
    if(c && coordText.size()<128) coordText+=c;
    typingHeld[vk]=true;
    positionNote.clear();
    
    return true;
}
static bool isRadioKey(UINT vk) {
    if(vk=='H')return true;
    // Back. Left to the game, its pause menu opens over the radio. Ctrl+Shift+Esc and Alt+Esc stay with Windows.
    if(vk==VK_ESCAPE && opened && !(GetAsyncKeyState(VK_CONTROL)&0x8000) && !(GetAsyncKeyState(VK_MENU)&0x8000))return true;
    if (!vk || releasedKey(vk)) return false;
    if (vk && (vk==selectAlt || vk==selectMouse)) return true;
    for (int i=0;i<SirenLights;++i) if (keys[i]==vk) return true; // siren box keys stay with the game
    return false;
}
static bool patrolShortcutsEnabled() {
    return state!=State::Off && !phoneRequested &&
        (opened ? menu==Page::Radio || menu==Page::Patrol || menu==Page::Traffic ||
                  menu==Page::Custody || menu==Page::Occupants || menu==Page::Scene : !ownsHold);
}
// H also talks on foot. A siren box key on H only acts while driving, so it does not take that away.
static bool hFree(){return std::find(keys.begin(),keys.begin()+SirenLights,UINT('H'))==keys.begin()+SirenLights;}
static bool talkPrompt(const patrol::FieldHint& field){
    // talkFocus only passes RequestEMS for a conscious, talkable injured person on foot.
    return (field.action==patrol::Action::AskID || field.action==patrol::Action::RequestEMS) && field.ped.valid() && field.label &&
        state!=State::Off && !opened && !phoneRequested && !ownsHold &&
        !rowBindings['H'] && hFree();
}
static const char* tackleDrop=nullptr;
static bool phoneCleared=false; // set in the hook, logged from tick()
// 0.7.0 Test 7 logged no "Dialogue / H" line: an H press that does not talk now says why, once per press.
static const char* talkMiss=nullptr; // set in the hook, logged from tick()
static constexpr UINT tackleDefault='N'; // 0.7.0 Test #4: N (0x4E), was Num 6
// Patrol shortcuts without the phone latch: the latch can be stale (Up opens it,
// only PhoneBack closes it) and Tackle is a deliberate, closed-menu key.
static bool tackleAllowed(){return state!=State::Off && !opened && !ownsHold && (keys[QuickTackle] || chords[QuickTackle]) && patrol::playerOnFoot();}
// Ready stance: Z by default. Taken only on foot on FFR's duty outfit with the menu closed; otherwise it is the game's.
static constexpr UINT readyDefault='Z';
// 0.8.0 action wheel: Y by default. X is LARP's shoot_key and VODKA's SwitchShoulder.
static constexpr UINT radialDefault='Y';
static bool readyAllowed(){return state!=State::Off && !opened && !ownsHold && (keys[QuickReady] || chords[QuickReady]) && patrol::readyStanceAvailable();}
// In a vehicle N is the game's horn/siren (Code 2 -> 3 -> 1). A fresh press there is never
// taken, menu open or not, unless the key also has another radio meaning.
static bool vehicleKeyPasses(UINT vk){
    if(vk!=keys[QuickTackle] || patrol::playerOnFoot() || captured[vk] || rowBindings[vk] || vk=='H')return false;
    for(int i=0;i<Count;++i)if(i!=QuickTackle && keys[i]==vk)return false;
    return true;
}
// Only consume configured buttons while the game is foreground and the menu is open.
// Keep the matching key-up paired with a swallowed key-down when the menu closes.
static bool offerLive(){
    return state==State::Offer && GetTickCount64()<noticeUntil && notice.rfind(dispatchPrompt,0)==0;
}
static bool offerVisible(){
    // The banner is drawn whatever the phone latch says (it can be stale), so the latch is not checked.
    // It is also drawn beside an open wheel (paintMenu), so a held wheel does not disable the answer.
    return offerLive() && !opened && !ownsHold &&
        !editingRow && !editingControl && !enteringNumber;
}
// Feedback that arrives during a live offer. It shares the card but never the offer's text or expiry,
// which are what make Y and N an answer.
static std::wstring offerSideNotice;
static ULONGLONG offerSideUntil;
// What the closed-menu card shows now; empty when there is nothing to show.
static std::wstring closedNotice(){
    const auto now=GetTickCount64();
    const bool side=now<offerSideUntil;
    if(now>=noticeUntil) return side?offerSideNotice:std::wstring{};
    if(!side || !offerLive()) return notice;
    const std::wstring prompt=dispatchPrompt;
    return prompt+offerSideNotice+L" | "+notice.substr(prompt.size());
}
// Y or N on the visible banner. Shift is sprint, not a chord. keyInput() asks this before the row
// shortcuts; a press another handler already owns is never an answer.
static bool offerReply(UINT vk,bool down) {
    if(vk!='Y' && vk!='N') return false;
    // Own repeats and key-up even if the response has closed the offer.
    if(responseHeld[vk]){responseHeld[vk]=down;return true;}
    if(!down || captured[vk] || typingHeld[vk] || !offerVisible() || !gameFocused() ||
       (GetAsyncKeyState(int(vk))&0x8000) || (GetAsyncKeyState(VK_MENU)&0x8000) ||
       (GetAsyncKeyState(VK_CONTROL)&0x8000)) return false;
    responseHeld[vk]=true;
    if(!dispatchReply){dispatchReply=vk;replyExpiry=noticeUntil;}
    if(panel)PostMessageW(panel,inputReady,0,0);
    return true;
}
static bool capture(UINT vk,bool down) {
    if(offerReply(vk,down)) return true;
    if (vk<captured.size()) {const int wheelKey=wheelCapture(vk,down); if(wheelKey>=0) return wheelKey!=0;}
    if (vk>=captured.size() || !isRadioKey(vk)) return false;
    // Uncaptured down, repeat and up all pass; a press captured on foot keeps its paired release.
    if (vehicleKeyPasses(vk)) return false;
    if (down && !opened && !ownsHold && !captured[vk] && gameFocused()) {
        if (vk==keys[Phone]) phoneRequested=true;
        else if (vk==keys[PhoneBack]) phoneRequested=false;
    }
    bool firstDown=down && !(GetAsyncKeyState((int)vk)&0x8000);
    if(vk=='H' && firstDown && !captured[vk] && gameFocused() && !opened &&
       !(GetAsyncKeyState(VK_MENU)&0x8000) && !(GetAsyncKeyState(VK_CONTROL)&0x8000)){
        const auto focus=patrol::talkFocus();
        if(talkPrompt(focus)){
            pendingTalk=focus;
            captured[vk]=true;
            if(panel)PostMessageW(panel,inputReady,0,0);
            return true;
        }
        if(patrol::playerOnFoot())talkMiss=!focus.ped.valid()?"Dialogue / H / not taken / no talkable person in focus":
            "Dialogue / H / not taken / off duty, phone, menu hold or H bound to another control";
    }
    bool menuKey=(vk==keys[ToolsToggle] || vk==keys[Toggle]) && gameFocused();
    std::optional<Control> shortcut;
    if(opened && menu==Page::MDT && vk==keys[QuickMDT] && gameFocused()) shortcut=QuickMDT;
    if(patrolShortcutsEnabled() && gameFocused()) {
        if(!opened && vk==keys[QuickRadar] && patrol::canToggleRadar())shortcut=QuickRadar;
        else if(!opened && vk==keys[QuickLock] && patrol::canToggleRadar())shortcut=QuickLock;
        else if(!opened && displayedField.label) {
            const auto control=displayedField.action==patrol::Action::MarkTowVehicle?MarkTowKey:FieldAction;
            if(vk==keys[control] && !(control==MarkTowKey && vk=='F'))shortcut=control;
        }
        for(Control c:{Freeze,Cuff,QuickFreeze,QuickCuff,QuickDrag,QuickSeat,QuickMDT,QuickStop})
            if(vk==keys[c]) {shortcut=c;break;}
    }
    // Tackle is a closed-menu, on-foot action only; an open menu never consumes it.
    // 0.7.0 Test #3: 15 of 15 presses were refused as "phone open" by a stale Up latch
    // (only PhoneBack clears it). An explicit Tackle press ends that latch instead.
    if(tackleAllowed() && gameFocused() && vk==keys[QuickTackle]) {
        shortcut=QuickTackle;
        if(firstDown && !captured[vk] && phoneRequested) {phoneRequested=false;phoneCleared=true;}
    }
    // One toggle per physical press: repeats stay captured with no new event, so holding Z never re-toggles.
    if(readyAllowed() && gameFocused() && vk==keys[QuickReady] && !shortcut) shortcut=QuickReady;
    // Why a Tackle press wasn't taken. Logged from tick(), never from the hook.
    if(vk==keys[QuickTackle] && firstDown && !captured[vk] && gameFocused() && shortcut!=QuickTackle)
        tackleDrop=opened?"menu open":state==State::Off?"off duty":phoneRequested?"phone open":
                   ownsHold?"another menu holds input":shortcut?"key bound to another control":"shortcuts unavailable";
    bool pickupKey=vk==keys[FleetPickup] && pickupAvailable() && (state!=State::Off || deskReady()) && gameFocused();
    bool consumed=captured[vk] || (firstDown && ((opened && gameFocused()) || shortcut || menuKey || pickupKey));
    if(consumed && down && !captured[vk]) {
        std::optional<Control> event;
        if(menuKey) event=vk==keys[Toggle]?Toggle:ToolsToggle;
        else if(pickupKey) event=FleetPickup;
        else if(shortcut) event=shortcut;
        else if(vk==keys[Select] || vk==selectAlt || vk==selectMouse) event=Select;
        else if(vk==VK_ESCAPE) event=Back;
        else for(Control c:{Up,Down,Back}) if(vk==keys[c]) {event=c;break;}
        if(event) {
            keyEvents.push_back(*event);
            if(panel) PostMessageW(panel,inputReady,0,0);
        }
    }
    captured[vk]=consumed && down;
    return consumed;
}
// 0.7.0 Test #3: with Shift held to sprint (NumLock on), or with NumLock off, keypad 6
// reaches the hook as a non-extended VK_RIGHT on scan 0x4D. The dedicated arrow key is
// extended and never mapped. Only for Tackle on Num 6, only with the menu closed and no
// binding being edited, and only while Right isn't bound itself. The release follows the
// press, whichever VK it arrives as.
static bool rightUsedClosed(){
    // Right is Select by default; menu navigation keys only act with the menu open.
    if(rowBindings[VK_RIGHT])return true;
    for(int i=0;i<Count;++i)
        if(keys[i]==VK_RIGHT && i!=Select && i!=Up && i!=Down && i!=Back)return true;
    return false;
}
static UINT physicalKey(UINT vk,DWORD scan,DWORD flags,bool down){
    if(vk!=VK_RIGHT || scan!=0x4D || (flags & LLKHF_EXTENDED) || keys[QuickTackle]!=VK_NUMPAD6)return vk;
    if(!down || captured[VK_NUMPAD6])return captured[VK_NUMPAD6]?VK_NUMPAD6:vk;
    if(opened || ownsHold || editingRow || editingControl || enteringNumber || captured[VK_RIGHT] || rightUsedClosed())return vk;
    return VK_NUMPAD6;
}
static LRESULT CALLBACK keyInput(int code,WPARAM msg,LPARAM data) {
    if (code==HC_ACTION) {
        auto k=reinterpret_cast<const KBDLLHOOKSTRUCT*>(data);
        bool down=msg==WM_KEYDOWN || msg==WM_SYSKEYDOWN;
        if (offerReply(k->vkCode,down) || editKey(k->vkCode,down) || capture(physicalKey(k->vkCode,k->scanCode,k->flags,down),down)) return 1;
    }
    return CallNextHookEx(nullptr,code,msg,data);
}
static LRESULT CALLBACK mouseInput(int code,WPARAM msg,LPARAM data) {
    if (code==HC_ACTION) {
        // The wheel reads pointer intent only; the move itself always passes to the game.
        if (msg==WM_MOUSEMOVE) radialDirection::move(reinterpret_cast<const MSLLHOOKSTRUCT*>(data)->pt);
        UINT vk=0;
        switch(msg) {
            case WM_LBUTTONDOWN: case WM_LBUTTONUP: vk=VK_LBUTTON; break;
            case WM_RBUTTONDOWN: case WM_RBUTTONUP: vk=VK_RBUTTON; break;
            case WM_MBUTTONDOWN: case WM_MBUTTONUP: vk=VK_MBUTTON; break;
            case WM_XBUTTONDOWN: case WM_XBUTTONUP:
                vk=HIWORD(reinterpret_cast<const MSLLHOOKSTRUCT*>(data)->mouseData)==XBUTTON1 ? VK_XBUTTON1 : VK_XBUTTON2;
                break;
        }
        bool down=msg==WM_LBUTTONDOWN || msg==WM_RBUTTONDOWN || msg==WM_MBUTTONDOWN || msg==WM_XBUTTONDOWN;
        if (vk && capture(vk,down)) return 1;
    }
    return CallNextHookEx(nullptr,code,msg,data);
}
static ULONGLONG searchReadUntil=0; // a search result stays readable this long
static void inform(const wchar_t* message) {
    const auto now=GetTickCount64();
    const bool found=wcsstr(message,L"ehicle search: ") || !wcsncmp(message,L"Search found:",13) || !wcsncmp(message,L"Searched ",9) ||
        !wcsncmp(message,L"Breath test ",12) || !wcsncmp(message,L"Traffic violation / ",20) || !wcsncmp(message,L"Prisoner: ",10);
    if(!found && now<searchReadUntil && wcsstr(message,L"late scanner / "))return; // passive scans stay in the MDT and log
    const auto until=now+(found?6000:2200);
    searchReadUntil=found?until:0;
    // A wheel refusal or service reply must not take a visible call offer, and Y/N, off the screen.
    if(offerLive()) {offerSideNotice=message;offerSideUntil=until;return;}
    notice=message;
    noticeUntil=until;
    offerSideUntil=0;
}
static bool conversationWorld=false; // opened at the person (H, native row, wheel), not from a radio page
static void closeRadio() {
    clearBindingInput();
    conversationWorld=false;
    if(menu==Page::Dialogue) {conversationMenu::leave();radioAudio.endTalk();}
    terminal::cancelLicenseRequest();
    positionNote.clear();
    opened=false;
    if(menu!=Page::Radio) selected=0;
    menu=Page::Radio;
    pasteRequested=false;
    noticeUntil=0;
    offerSideUntil=0;

}
// Opening the Traffic page (fresh) lists the row for the stop running now. After that the row stays with that
// stop: one that ended, was replaced or cannot be moved withdraws it. True when the highlighted row was
// withdrawn; the caller then drops this tick's Select, so it cannot land on another row.
static bool refreshNewSpot(bool fresh=false) {
    if(fresh) newSpotShown={};
    const bool listed=newSpotListed();
    const auto live=patrol::wheelContext();
    const bool same=live.generation==newSpotShown.generation && live.car==newSpotShown.car && live.driver==newSpotShown.driver;
    const size_t row=listed?choices(state).size()-2:0;
    newSpotShown=live.slot(patrol::Action::FindNewSpot)>=0 && (!listed || same)?live:patrol::WheelContext{};
    if(!listed || newSpotListed() || menu!=Page::Traffic || selected<row) return false;
    selected=row-1;
    if(positionNote.empty()) positionNote=L"The stopped vehicle cannot be moved now.";
    return true;
}
// One request for the shown stop. Why it was not sent, or null: later refusals arrive in patrol::result().
static const wchar_t* sendNewSpot(const patrol::WheelContext& stopShown,bool usePin=false) {
    if(stopShown.slot(patrol::Action::FindNewSpot)<0) return L"No stopped vehicle can be moved right now.";
    if(!stopShown.can(patrol::Action::FindNewSpot)) return L"Finish the current patrol action first.";
    if(usePin){
        const auto pin=gps::activePin();
        if(!pin)return L"Set a GPS pin on a clear roadside spot first.";
        if(assignedWaypoint && std::hypot(pin->x-assignedWaypoint->x,pin->y-assignedWaypoint->y)<1.f)
            return L"That pin is your dispatch route. Mark a roadside spot first.";
        if(patrol::sendStopPin(stopShown,*pin))record("Traffic stop / explicit GPS pin requested");
    } else if(patrol::sendWheel(patrol::Action::FindNewSpot,stopShown)) record("Traffic stop / new spot / requested from radio");
    return nullptr;
}
static void toggle(Page target) {
    bool inTools=menu==Page::Tools || menu==Page::Dial || menu==Page::Coordinates;
    if (opened && inTools==(target==Page::Tools)) { closeRadio(); return; }
    if (phoneRequested) { inform(L"Put the phone away before opening the menu."); return; }
    if (!page) { inform(L"LARP trainer input is unavailable or incompatible. Check the launcher build."); return; }
    if (!ownsHold && InterlockedCompareExchange(&page->open,1,0)!=0) {
        inform(L"Close the other trainer menu first."); return;
    }
    ownsHold=true;
    if(menu==Page::Dialogue && target!=menu) {conversationMenu::leave();radioAudio.endTalk();}
    InterlockedIncrement(&page->heartbeat);
    if(menu!=target) selected=0;
    menu=target;
    if(menu==Page::Traffic) refreshNewSpot(true);
    positionNote.clear();
    pasteRequested=false;

    opened=true;
    noticeUntil=0;
    offerSideUntil=0;

}
static void changePage(Page next);
static void leaveConversation() {
    if(conversationWorld) closeRadio(); // it was opened in the world: back to the world, not to a radio page
    else changePage(dialogueOrigin);
}
// H, the native Talk row and the wheel: one way into the conversation with this person.
static void openConversation(Ped who,const char* source) {
    dialogueOrigin=patrol::trafficStopActive()?Page::Traffic:Page::Patrol;
    toggle(Page::Dialogue);
    if(!opened || menu!=Page::Dialogue) return;
    selected=0;
    conversationWorld=true;
    conversationMenu::open(false,who);
    record(source);
}
static Page subpageOrigin=Page::Patrol; // Police services or a traffic stop
// Every K9 row and shortcut: one send with the status shown now; the backend rechecks shift, dog, serial
// and target. On duty only. k9Status().text is the dog's state, never a refusal reason: the backend's reason
// goes to patrol::result(), which tick() shows. Here only a generic note, which that reply replaces.
static bool sendK9Command(patrol::Action command) {
    if(state==State::Off) {positionNote=L"Go on duty to work with a K9.";return false;}
    const bool sent=patrol::sendK9(command,patrol::k9Status());
    if(sent) positionNote.clear();
    else positionNote=L"K9 command refused.";
    return sent;
}
static constexpr wchar_t mdcElsewhere[]=L"The MDC is in your patrol car. Sit in the front seat, or stay near your motorcycle.";
static void changePage(Page next) {
    if(next==Page::MDT && !patrol::mdcInReach()) {positionNote=mdcElsewhere;return;}
    clearBindingInput();
    conversationWorld=false;
    if(next==Page::Hotkeys) {hotkeysOrigin=menu;changedKeysOnly=false;}
    if((next==Page::K9 || next==Page::Occupants || next==Page::Scene) && menu!=next) subpageOrigin=menu;
    if(menu==Page::Dialogue && next!=menu) {conversationMenu::leave();radioAudio.endTalk();}
    if(next==Page::Requests && menu!=Page::Transmissions) requestsOrigin=menu;
    if(next==Page::Transmissions) refreshTransmissions();
    if(next==Page::Dialogue) dialogueOrigin=menu;
    terminal::cancelLicenseRequest();
    if(next==Page::Notebook) refreshNotebook();
    if(next==Page::Board) refreshBoard();
    if(next==Page::MDT) terminal::open();
    menu=next;
    selected=0;
    if(menu==Page::Traffic) refreshNewSpot(true);
    positionNote.clear();

}
#include "mdt-menu.inc"
static void travel(gps::Action action,gps::Position p={}) {
    gpsStatus=gps::request(GetForegroundWindow(),{p.x,p.y},action,p.z);
    moving=gpsStatus==gps::Result::Waiting;
    positionNote=moving?L"Teleporting...":gps::description(gpsStatus);
    if(!moving) gpsStatus=gps::Result::Idle;
}
// [Callouts] in Florinida FR.ini. Applies to automatic and random offers only.
static constexpr std::pair<Incident,const wchar_t*> calloutKeys[]{
    {Incident::Shooting,L"ShotsFired"},{Incident::Pursuit,L"StolenCar"},{Incident::StoreAlarm,L"RobberyInProgress"},
    {Incident::Medical,L"MedicalAssist"},{Incident::Stabbing,L"Stabbing"},{Incident::Fight,L"Fight"},{Incident::Suspicious,L"SuspiciousPerson"},
    {Incident::Drugs,L"DrugDeal"},{Incident::Domestic,L"Domestic"},{Incident::Welfare,L"WelfareCheck"},{Incident::Crisis,L"PersonInCrisis"},
    {Incident::Crash,L"Crash"},{Incident::Assist,L"AssistOfficer"},{Incident::Mugging,L"StreetRobbery"}};
static void scheduleOffer(ULONGLONG now) {
    // All types off is the same safe state as OfferIntervalSeconds=0: manual dispatch only.
    nextOffer=offerSeconds && dispatch().anyEnabled()?now+1000ull*offerSeconds:0;
}
// Where the officer was when the call was over. Leaving from there closes it.
static std::optional<gps::Position> finishedAt;
// A call is offered by how far it is to drive. The game's route planner needs a moment for that, so nothing is drawn before it answered.
static ULONGLONG roadsAt=0,roadsAsked=0,drivesAt=0; // drivesAt: when the table was last filled
static std::vector<gps::Position> roadPoints;
static std::optional<std::optional<size_t>> askedCall; // a call requested on the radio, waiting for it
static bool roadsKnown() {
    const auto now=GetTickCount64();
    auto& drives=dispatchSites::drives;
    gps::Position here{};
    // Nobody waited for this one any more: it was measured from somewhere else.
    if(roadsAsked && now-roadsAsked>=6000) {roadsAsked=roadsAt=0;patrol::takeRoads();}
    if(const auto answer=patrol::takeRoads();answer && roadsAsked && answer->size()==roadPoints.size()) {
        drives.clear();
        size_t found=0;
        const bool placed=gps::playerPosition(here);
        for(size_t i=0;i<roadPoints.size();++i) {
            const gps::Point p{roadPoints[i].x,roadPoints[i].y};
            // A route shorter than the straight line stopped somewhere on the way.
            const bool whole=(*answer)[i]>=0.f && (!placed || (*answer)[i]>=.8f*dispatchSites::metres(p,{here.x,here.y})-100.f);
            drives.push_back({p,whole?(*answer)[i]:-1.f});
            found+=whole;
        }
        if(!found) drives.clear();
        char line[96];sprintf_s(line,"Dispatch / roads measured / %zu of %zu / %llu ms",found,drives.size(),now-roadsAsked);record(line);
        roadsAt=drivesAt=now;roadsAsked=0;
        return true;
    }
    if(roadsAsked && now-roadsAsked<4000) return false;
    if(roadsAsked) {roadsAsked=0;drives.clear();roadsAt=now;record("Dispatch / roads not measured in time");return true;}
    if(roadsAt && now-roadsAt<6000) return true;
    if(now-drivesAt>10000) drives.clear(); // until then the last answer still serves somebody who accepts a call now
    roadsAt=now;
    if(!gps::playerPosition(here)) {drives.clear();return true;}
    roadPoints=callPoints({here.x,here.y});
    std::shuffle(roadPoints.begin(),roadPoints.end(),std::mt19937{std::random_device{}()}); // time may not be enough for all
    if(roadPoints.empty() || !patrol::surveyRoads(here,roadPoints)) {drives.clear();return true;}
    roadsAt=0;roadsAsked=now;
    return false;
}
static bool finishTold=false;
static void offerCall(bool automatic,std::optional<size_t> requested={}) {
    gps::Position officer{};
    std::optional<gps::Point> here;
    if(gps::playerPosition(officer)) here={officer.x,officer.y};
    if(patrol::trafficPursuit()) {if(!automatic) positionNote=L"Finish the traffic pursuit before requesting dispatch.";return;}
    if(!requested && !dispatch().anyEnabled()) {
        if(!automatic) positionNote=L"All random callout types are off. Choose a call from the board.";
        return;
    }
    if(!roadsKnown()) {askedCall=requested;positionNote=L"Looking for a call near you...";return;}
    if(requested) {
        if(!dispatch().choose(*requested,here)) {changePage(Page::Board);return;}
    } else dispatch().offer(here);
    const auto& call=dispatch().active();
    spawnLogged=false;
    changePage(Page::Radio);
    followUpStop=nullptr;
    interviewed=false;
    filedOutcome=nullptr;
    gpsStatus=gps::Result::Idle;
    state=State::Offer;
    finishedAt.reset();finishTold=false;
    if(call.incident!=Incident::Medical){
        char log[196];
        sprintf_s(log,"%s / dispatch XY %.3f %.3f / requested suspects %u / vehicle %ls",call.id,
                  call.destination.x,call.destination.y,call.actorCount,
                  call.incident==Incident::Pursuit?stolen::cars[call.carIndex].name:L"none");
        record(log);
        if(here) {
            sprintf_s(log,"%s / %.0f m to drive%s / %.0f m straight",call.id,dispatchSites::drive(call.destination,*here),
                      dispatchSites::drives.empty()?" (not measured)":"",dispatchSites::metres(call.destination,*here));
            record(log);
        }
    }
    auto briefing=subjectOf(call)+L". "+call.location+L". "+call.report;
    if(const auto* street=dispatchSites::offerStreet(call)) briefing+=std::wstring(L" ")+street->text+L".";
    logTransmission(briefing);
    // 0.6.0: urgent incidents get the three-tone priority alert instead of the chime.
    const bool urgent=call.incident==Incident::Shooting || call.incident==Incident::Stabbing || call.incident==Incident::StoreAlarm || call.incident==Incident::Mugging;
    radioAudio.offer(briefing,true,patrolAudio::callScript(call),urgent);
    selected=0;
    nextOffer=0;
    assignedWaypoint.reset();
    record((std::string(call.id)+(automatic?" / incoming dispatch":" / offered")).c_str());
    if(automatic) {
        notice=std::wstring(dispatchPrompt)+call.report;
        noticeUntil=GetTickCount64()+9000;
    }
}
static void checkIncoming(ULONGLONG now,bool inWorld) {
    if(state==State::Available && !askedCall && nextOffer && now>=nextOffer && inWorld &&
       !opened && !ownsHold && !phoneRequested && !patrol::trafficStopActive() && !patrol::prisonerRiding() &&
       gpsStatus!=gps::Result::Waiting && roadsKnown())
        offerCall(true);
}
// Something happening near the officer on free patrol. It starts at once: nobody has to answer the radio first.
static bool encounters=true;
static ULONGLONG nextEncounter=0;
static std::mt19937 encounterRng{std::random_device{}()};
static void route(gps::Action action);
static void updateEncounters(ULONGLONG now,bool inWorld,gps::Position p) {
    if(!encounters || state!=State::Available) {nextEncounter=0;return;}
    if(!nextEncounter) {nextEncounter=now+1000ull*std::uniform_int_distribution<unsigned>(240,480)(encounterRng);return;}
    if(now<nextEncounter || askedCall || !inWorld || opened || ownsHold || phoneRequested || patrol::trafficStopActive() || patrol::prisonerRiding() ||
       gpsStatus==gps::Result::Waiting || !roadsKnown()) return;
    nextEncounter=now+20000;
    if(!dispatch().encounter({p.x,p.y})) return;
    nextEncounter=0;
    followUpStop=nullptr;interviewed=false;filedOutcome=nullptr;spawnLogged=false;
    finishedAt.reset();finishTold=false;nextOffer=0;assignedWaypoint.reset();
    state=State::EnRoute;selected=0;
    const auto& call=dispatch().active();
    logTransmission(subjectOf(call)+L". "+call.report);
    record((std::string(call.id)+" / street encounter").c_str());
    route(gps::Action::Place);
    notice=L"Near you / "+subjectOf(call)+L". "+call.report;noticeUntil=now+9000;
}
static void transmitUnit(patrolAudio::DispatchLine line);
#include "dispatch-settings.inc"
// 0.6.0: alternate wording for routine replies. Tests turn this off for exact text.
static bool replyVariety=true;
static std::mt19937 replyRng{std::random_device{}()};
static patrolAudio::DispatchLine varied(patrolAudio::DispatchLine line) {
    namespace a=patrolAudio;
    static constexpr std::pair<const a::DispatchLine*,const a::DispatchLine*> pairs[]{
        {&a::onScene,&a::onSceneAlt},{&a::onTrafficStop,&a::onTrafficStopAlt},
        {&a::clearCall,&a::clearCallAlt},{&a::custody,&a::custodyAlt}};
    if(!replyVariety) return line;
    for(const auto& pair:pairs)
        if(std::string_view(line.key)==pair.first->key) return (replyRng()&1u)?*pair.second:line;
    return line;
}
static void transmitUnit(patrolAudio::DispatchLine line) {
    if(!unit)return;
    line=varied(line);
    logTransmission(line.text(unit->label));
    record((std::string("Dispatch / ")+unit->id+" / "+line.key).c_str());
    radioAudio.offer(line.text(language::selected?unit->label:unit->spoken),false,line.script(*unit));
}
static const patrolAudio::DispatchLine* serviceLine(patrol::Action action) {
    switch(action) {
        case patrol::Action::RequestGround:return &patrolAudio::backupResponse;
        case patrol::Action::RequestAir:return &patrolAudio::airResponse;
        case patrol::Action::RequestEMS:return &patrolAudio::emsResponse;
        case patrol::Action::RequestFire:return &patrolAudio::fireResponse;
        case patrol::Action::Pickup:return &patrolAudio::transportResponse;
        case patrol::Action::Roadblock:return &patrolAudio::roadblockResponse;
        default:return nullptr;
    }
}
// The service's own reply stays in the history. This adds the unit callsign.
static void announceService(patrol::Action action) {
    if(state==State::Off || !unit)return;
    if(const auto* line=serviceLine(action))transmitUnit(*line);
}
static void closeReport(bool gpsCleared) {
    finishedAt.reset();finishTold=false;
    const auto& call=dispatch().active();
    ++shiftCleared;
    notebook.push_front({subjectOf(call),filedOutcome});
    if(notebook.size()>8) notebook.pop_back();
    refreshNotebook();
    record((std::string(call.id)+" / "+stop().id+(gpsCleared?" / cleared / GPS cleared":" / filed / GPS cleanup unconfirmed")).c_str());
    state=State::Available;
    transmitUnit(patrolAudio::clearCall);
    // This can finish in the background: keep the row highlighted on pages it does not change.
    if(menu==Page::Radio || menu==Page::Notebook) selected=0;
    positionNote=gpsCleared?L"Scene cleared. Report added to the shift notebook.":L"Report filed. Check the remaining waypoint on the map.";
    followUpStop=nullptr;
    assignedWaypoint.reset();
    scheduleOffer(GetTickCount64());
    gpsStatus=gps::Result::Idle;
    clearFailed=false;
}
static void completeDispatchGps(gps::Result result,float z=0) {
    gpsStatus=result;
    if(clearingBookedCall) {
        clearingBookedCall=false;
        closeReport(result==gps::Result::Cleared);
        return;
    }
    if(clearingArrivalRoute) {
        clearingArrivalRoute=false;
        if(result==gps::Result::Cleared) assignedWaypoint.reset();
        record(result==gps::Result::Cleared?"Arrival / dispatch route released":"Arrival / dispatch route cleanup unconfirmed");
        gpsStatus=gps::Result::Idle;
        return;
    }
    if(endingShift) {
        endingShift=false;
        assignedWaypoint.reset();
        const bool cleared=result==gps::Result::Cleared;
        record(cleared?"OFF DUTY / call GPS released":"OFF DUTY / call GPS cleanup unconfirmed");
        positionNote=cleared?L"Shift ended. Dispatch route released.":L"Shift ended. Check the remaining waypoint on the map.";
        gpsStatus=gps::Result::Idle;
        return;
    }
    const auto& call=dispatch().active();
    if(result==gps::Result::Cleared && state==State::Reported) {
        closeReport(true);
    } else if(result==gps::Result::Set && state==State::EnRoute) {
        assignedWaypoint=stop().destination;routeSetAt=GetTickCount64();
        char event[180];
        sprintf_s(event,"%s / GPS XY confirmed (%.2f, %.2f), sampled ground %.2f",stop().id,stop().destination.x,stop().destination.y,z);
        record(event);
        gpsStatus=gps::Result::Idle;
    } else {
        if(state==State::Reported) clearFailed=true;
        char event[180];
        sprintf_s(event,"%s / GPS request / %ls",call.id,gps::description(result));
        record(event);
    }
}
static void route(gps::Action action) {
    if(action==gps::Action::Place) routeDistance.clear();
    const auto target=action==gps::Action::ClearIfAt?assignedWaypoint.value():stop().destination;
    gpsStatus=gps::request(GetForegroundWindow(),target,action);
    if(gpsStatus!=gps::Result::Waiting) completeDispatchGps(gpsStatus);
}
static void fileReport(const wchar_t* outcome) {
    clearFailed=false;
    filedOutcome=outcome;
    state=State::Reported;
    if(menu==Page::Radio) selected=0;
    char event[320];
    sprintf_s(event,"%s / %ls",stop().id,outcome);
    record(event);
}
// Everyone is accounted for: say so once, and close the call when the officer leaves. Otherwise it stays
// open, and holds back the next one, until it is filed and then cleared on the radio.
static void updateFinishedCall(gps::Position here,IncidentReader readIncident=patrol::incidentStatus) {
    const bool open=(state==State::EnRoute || state==State::Scene) && stop().incident!=Incident::Report;
    const auto status=open?readIncident(stop().id):patrol::IncidentStatus{};
    if(state!=State::Reported && !status.finished) {finishedAt.reset();finishTold=false;return;}
    // Closing releases the scene, so a suspect the officer is still driving after would be let go:
    // the distance only starts counting once nobody is on the run.
    if(!finishedAt || (open && status.escaped)) finishedAt=here;
    if(opened || phoneRequested || gpsStatus==gps::Result::Waiting) return;
    if(open && !finishTold) {
        finishTold=true;
        inform((std::wstring(status.detail)+(status.escaped?L" Keep looking, or use File call outcome on the radio.":L" Drive away to close the call.")).c_str());
        if(!offerLive()) noticeUntil=GetTickCount64()+6000;
        record((std::string(stop().id)+" / finished / "+(status.escaped?"open for the lookout":"closes when the officer leaves")).c_str());
        return;
    }
    if(std::hypot(here.x-finishedAt->x,here.y-finishedAt->y)<150.f) return;
    if(open) fileReport(status.detail);
    // Only the call's own waypoint is removed, never one the player set.
    if(assignedWaypoint) {clearingBookedCall=true;route(gps::Action::ClearIfAt);}
    else closeReport(true);
}
static void enterScene(bool automatic) {
    const bool arrived=state!=State::Scene;
    state=State::Scene;
    if(arrived)transmitUnit(patrolAudio::onScene); // One per call; transmitUnit skips without a unit.
    if(menu==Page::Radio) { selected=0; positionNote.clear(); }
    record((std::string(stop().id)+(automatic?" / arrival confirmed on approach":" / arrival confirmed by player")).c_str());
    if(assignedWaypoint) {
        clearingArrivalRoute=true;
        route(gps::Action::ClearIfAt);
    }
}
using PositionReader=bool (*)(gps::Position&,std::optional<float>*);
// A pursuit can leave the original dispatch point before the officer reaches it.
static float arrivalDistance(gps::Position here,const patrol::IncidentStatus& status) {
    if(stop().incident==Incident::Pursuit && status.started && status.nearestMetres>=0)
        return static_cast<float>(status.nearestMetres);
    return std::hypot(here.x-stop().destination.x,here.y-stop().destination.y);
}
static ULONGLONG moreUnits=0; // a second car for an officer down, once the first request was answered
static bool checkArrival(gps::Position here,const patrol::IncidentStatus& status) {
    if(state!=State::EnRoute || !status.started || status.finished || gpsStatus==gps::Result::Waiting) return false;
    const auto origin=std::hypot(here.x-stop().destination.x,here.y-stop().destination.y);
    if(!(origin<=40.f || arrivalDistance(here,status)<=40.f)) return false;
    enterScene(true);
    // An officer down brings every unit, and a pursuit assist already has one.
    const bool everyone=isOfficerDown(stop().id) || isPursuitAssist(stop().id);
    if(everyone || (autoBackup && (stop().incident==Incident::Shooting || stop().incident==Incident::StoreAlarm))) {
        patrol::send(patrol::Action::RequestGround);
        moreUnits=isOfficerDown(stop().id)?GetTickCount64()+12000:0;
        record("Dispatch / serious call / patrol backup requested");
    }
    return true;
}
static bool atScene(PositionReader readPosition,const patrol::IncidentStatus& status={}) {
    gps::Position here{};
    if(!readPosition(here,nullptr)) { positionNote=L"Waiting for a player position. Retry in free roam."; return false; }
    const float metres=arrivalDistance(here,status);
    if(std::isfinite(metres) && metres<=40.f) return true;
    wchar_t message[120];
    const auto target=stop().incident==Incident::Pursuit && status.nearestMetres>=0?L"last sighting":L"scene";
    swprintf_s(message,L"%.0f m to the %ls. Approach within 40 m.",metres,target);
    positionNote=message;
    return false;
}
// Each tick: the saved levels while on duty, otherwise off. VIbrant FR draws only while its own
// confirmed custom playback runs on the car FR's patrol bridge commands. If these calls stop for
// 1.5 s it stops by itself.
static void sendReflectedLight() {
    const VibrantLightFn fn=vibrantLightLookup();
    const auto r=state!=State::Off?ffrlight::toSend(lightLevels):ffrlight::Request{0,0};
    const int reply=fn?fn(r.brightness,r.range):int(ffrlight::notLoaded);
    if(reply==lightStatus)return;
    lightStatus=reply;
    char event[128];
    sprintf_s(event,"Lighting / reflected light / %s / brightness %u / range %u",ffrlight::statusName(reply),r.brightness,r.range);
    record(event);
}
static void changeLightSetting(int row) {
    if(row>=2){
        unsigned& value=row==2?sirenPanel:sirenVolumeStep;
        value=(value+1)%unsigned(row==2?std::size(sirenPanelLabels):std::size(sirenVolumes));
        patrol::setSirenVolume(sirenVolumes[sirenVolumeStep]);
        saveDispatchSetting(L"SirenBox",row==2?L"Show":L"Volume",value,row==2?"siren box panel":"siren volume");
        return;
    }
    unsigned brightness=ffrlight::packedBrightness(lightLevels),range=ffrlight::packedRange(lightLevels);
    if(row==0)brightness=(brightness+1)%ffrlight::brightnessCount;
    else range=(range+1)%ffrlight::rangeCount;
    lightLevels=ffrlight::packLevels(brightness,range);
    const unsigned value=row==0?brightness:range;
    const bool saved=!settingsPath.empty() &&
        WritePrivateProfileStringW(L"Lighting",row==0?L"ReflectedBrightness":L"ReflectedRange",std::to_wstring(value).c_str(),settingsPath.c_str());
    if(!saved)positionNote=L"Changed for this session. Could not save the setting.";
    char event[128];
    sprintf_s(event,"Lighting / reflected light setting / %s %u / %s",row==0?"brightness":"range",
        row==0?ffrlight::brightnessPercent[brightness]:ffrlight::rangeMeters[range],saved?"saved":"session only");
    record(event);
    // Apply now, not on the next tick (tick() sends before input is handled): Off stops the glow at once.
    sendReflectedLight();
}
static void activate(PositionReader readPosition=gps::playerPosition,IncidentReader readIncident=patrol::incidentStatus) {
    if(gpsStatus==gps::Result::Waiting) return;
    const auto& available=choices(state,readIncident);
    if(available.empty() || selected>=available.size()) {selected=0;return;}
    const auto item=available[selected];
    positionNote.clear();
    noteRadioActivity();
    switch(item.tool) {
        case Tool::DispatchSetting: changeDispatchSetting(item.arg); return;
        case Tool::Language: {
            language::select((language::selected+1)%std::size(language::list),ownModule);
            const auto& now=language::list[language::selected];
            const bool saved=!settingsPath.empty() && WritePrivateProfileStringW(L"General",L"Language",now.code,settingsPath.c_str());
            const bool heard=radioAudio.speakIn(now.code,language::tr);
            if(!saved)positionNote=L"Changed for this session. Could not save the setting.";
            else if(!heard)positionNote=L"Voices stay in English. For voices in this language, add it with speech in the Windows language settings and restart the game.";
            char line[48];sprintf_s(line,"Language / %ls / %s",now.code,saved?"saved":"session only");record(line);
            return;
        }
        case Tool::LightSetting: changeLightSetting(item.arg); return;
        case Tool::BodyCam: toggleBodyCam(); return;
        case Tool::RadarLimit:
            radarLimitStep=(radarLimitStep+1)%std::size(radarLimits);
            patrol::setRadarLimit(radarLimits[radarLimitStep]);
            saveDispatchSetting(L"Radar",L"AutoLock",unsigned(radarLimitStep),"radar auto lock");
            return;
        case Tool::Soon: positionNote=L"This department is coming soon.";return;
        case Tool::AgencyGroup: agencyGroup=agency::Group(item.arg);signIn=SignIn::Departments;changePage(Page::Radio);return;
        case Tool::Department:
            agency::selected=unsigned(item.arg);
            record((std::string("Department / ")+agency::current().station).c_str());
            signIn=SignIn::Station;changePage(Page::Radio);return;
        case Tool::BeginShift: signIn=SignIn::Callsigns;changePage(Page::Radio);return;
        case Tool::SelectUnit:
            // The list stays open in memory after the officer walks off.
            if(agency::current().desk && !deskReady()){signIn=SignIn::Station;changePage(Page::Radio);return;}
            unit=&patrolAudio::callsigns[selected];
            break;
        case Tool::ReadTransmission: if(item.arg>=0) positionNote=trafficSnapshot.at(item.arg);return;
        case Tool::DialogueChoice:
            selected=0;
            if(!conversationMenu::select(item.key)) leaveConversation();
            return;
        case Tool::Terminal: terminal::choose(); return;
        case Tool::EditBinding: startControlEdit(item.arg); return;
        case Tool::ChangedKeys: changePage(Page::Hotkeys);changedKeysOnly=true;return;
        case Tool::Disposition: {
            const auto reading=readIncident(stop().id);
            if(reading.finished) fileReport(reading.detail);
            return;
        }
        case Tool::StandDown: fileReport(L"Relief requested. Unit stood down."); return;
        case Tool::FileOffline: closeReport(false); return;
        case Tool::ReadEntry:
            positionNote=item.arg<0?L"Clear a scene to add the first report.":notebook.at(item.arg).outcome;
            return;
        case Tool::InspectVehicle: {
            if(!atScene(readPosition)) return;
            const auto car=patrol::roadsideVehicle();
            if(!car) {positionNote=L"No parked vehicle identified. Take the driver's report or check the forecourt again.";return;}
            if(!car->onFoot || car->metres>5.f) {
                wchar_t hint[100];
                swprintf_s(hint,L"Vehicle %.0f m away. Stand within 5 m on foot to inspect.",car->metres);
                positionNote=hint;
                return;
            }
            fileReport(L"Officer checked the parked vehicle and confirmed the pickup location for the tow desk.");
            return;
        }
        case Tool::DriverReport:
            if(atScene(readPosition)) fileReport(L"Dispatch sent the driver's reported location to the tow desk. Vehicle inspection pending.");
            return;
        case Tool::PreviewCall: offerCall(false,size_t(item.arg)); return;
        case Tool::Interview: {
            if(!atScene(readPosition)) return;
            const auto metres=patrol::witnessDistance(stop().id);
            if(metres && *metres>6.f) {
                wchar_t hint[100];
                swprintf_s(hint,L"Reporting party %.0f m away. Move within 6 m to speak.",*metres);
                positionNote=hint;
                return;
            }
            interviewed=true;
            selected=0;
            if(!metres) positionNote=std::wstring(L"Dispatch callback: ")+stop().finding;
            record((std::string(stop().id)+(metres?" / witness interviewed":" / statement relayed by dispatch")).c_str());
            return;
        }
        case Tool::FileLocally: fileReport(stop().localOutcome); return;
        case Tool::FollowLead:
            followUpStop=stop().followUp;
            interviewed=false;
            state=State::EnRoute;
            selected=0;
            record((std::string(followUpStop->id)+" / follow-up assigned").c_str());
            route(gps::Action::Place);
            return;
        case Tool::Navigate:
            changePage(Page(item.arg));
            if(menu==Page::Dialogue) conversationMenu::open(dialogueOrigin==Page::Traffic);
            return;
        case Tool::PatrolAction:
            if(patrol::Action(item.arg)==patrol::Action::AskID) {
                terminal::requestLicense();
                return;
            }
            if(patrol::Action(item.arg)==patrol::Action::Book || patrol::Action(item.arg)==patrol::Action::Pickup) {
                terminal::beginBooking(patrol::Action(item.arg)); return;
            }
            if(patrol::Action(item.arg)==patrol::Action::FindNewSpot) {
                if(const auto* refused=sendNewSpot(newSpotShown,item.label==pinSpotLabel)) positionNote=refused;
                return;
            }
            if(patrol::Action(item.arg)==patrol::Action::Spawn) {
                char event[160];
                sprintf_s(event,"Motor pool / requested %ls (%016llX)",item.label,item.key);
                record(event);
                positionNote=L"Requesting vehicle...";
            }
            patrol::send(patrol::Action(item.arg),item.key); return;
        case Tool::K9Command: sendK9Command(patrol::Action(item.arg)); return;
        case Tool::Empty: positionNote=L"No compatible item has been identified for this category."; return;

        case Tool::Coordinates: coordText.clear(); changePage(Page::Coordinates); return;
        case Tool::Dial: dialIndex=0; changePage(Page::Dial); return;
        case Tool::Character: {
            wchar_t c=dialCharacters[dialIndex];
            if(c==L'<') { if(!coordText.empty()) coordText.pop_back(); }
            else if(coordText.size()<128) coordText+=c;
            return;
        }
        case Tool::Paste: pasteXYZ(); selected=0; return;
        case Tool::Submit: {
            gps::Position p{};
            if(parseXYZ(coordText,p)) travel(gps::Action::ToCoords,p);
            else positionNote=L"Enter three valid numbers, for example -2143, -5226, 3.5.";
            return;
        }
        case Tool::Station: {
            const auto pickup=patrol::stationArrival();
            if(pickup.set) travel(gps::Action::ToCoords,pickup.p);
            else positionNote=L"Set MotorPool in Florinida FR-station.ini to use station travel.";
            return;
        }
        case Tool::Waypoint: travel(gps::Action::ToWaypoint); return;
        case Tool::Show: case Tool::ShowH: shown=shown==item.tool?Tool::None:item.tool; nextXYZ=0; return;
        default: break;
    }
    if(item.tool==Tool::Log || item.tool==Tool::Copy || item.tool==Tool::CopyH) {
        gps::Position p{};
        std::optional<float> h;
        if(gps::playerPosition(p,item.tool==Tool::CopyH?&h:nullptr)) {
            if(item.tool==Tool::Copy || item.tool==Tool::CopyH) {
                if(item.tool==Tool::CopyH && !h){positionNote=L"Heading unavailable. Use Copy current XYZ.";return;}
                auto text=formatXYZ(p,h);
                positionNote=copyXYZ(text)?L"Copied "+text:L"Clipboard busy. Try again.";
                return;
            }
            wchar_t coords[100];
            swprintf_s(coords,L"X %.2f   Y %.2f   Z %.2f",p.x,p.y,p.z);
            positionNote=coords;
            char event[160];
            bool onCall=state==State::Offer || state==State::EnRoute || state==State::Scene || state==State::Reported;
            sprintf_s(event,"%s / player XYZ (%.2f, %.2f, %.2f)",onCall?dispatch().active().id:"Patrol",p.x,p.y,p.z);
            record(event);
        } else positionNote=L"Player position unavailable. Retry in free roam.";
        
        return;
    }
    if(item.next==State::Offer) { offerCall(false); return; }
    if(state==State::Reported && item.next==State::Available) { route(gps::Action::Clear); return; }
    if(item.next==State::EnRoute) {
        gps::Position here{};
        std::wstring line;
        if(state==State::Offer) {
            if(GetTickCount64()-drivesAt>10000) dispatchSites::drives.clear(); // measured from somewhere else
            if(readPosition(here,nullptr) && dispatch().moveAway({here.x,here.y})) {
                const auto& moved=stop();
                char log[160];
                sprintf_s(log,"%s / moved before arrival, officer was at the scene / dispatch XY %.3f %.3f",moved.id,moved.destination.x,moved.destination.y);
                record(log);
                line=std::wstring(L"New location: ")+moved.location+L".";
                if(const auto* street=dispatchSites::offerStreet(moved)) line+=std::wstring(L" ")+street->text+L".";
                logTransmission(line);
            }
            record((std::string(stop().id)+" / accepted").c_str());
            transmitUnit(patrolAudio::accepted(isHitAndRun(stop().id) || isPursuitAssist(stop().id)?Incident::Report:stop().incident));
        }
        state=State::EnRoute;
        selected=0;
        route(gps::Action::Place);
        if(!line.empty()) {inform(line.c_str());noticeUntil=GetTickCount64()+6000;}
        return;
    }
    gpsStatus=gps::Result::Idle;
    if(item.next==State::Scene) {
        auto status=readIncident(stop().id);
        if(!atScene(readPosition,status)) return;
        if(stop().incident!=Incident::Report && !status.started) {
            // Keep showing live staging progress as the script retries.
            return;
        }
        enterScene(false);
        return;
    }
    if(item.next==State::Reported) { fileReport(stop().outcome); return; }
    const bool assigned=state>=State::Offer;
    if(assigned) record((std::string(stop().id)+" / "+(item.next==State::Off?"cancelled / shift ended":item.event)).c_str());
    if(!assigned || item.next==State::Off) record(item.event);
    if(state==State::Off && item.next==State::Available) {
        shiftStarted=GetTickCount64();shiftIDs=shiftCleared=shiftIntakes=shiftPursuits=0;
        terminal::knownContacts.clear();terminal::paper.reset();notebook.clear();refreshNotebook();radioTraffic.clear();
        radioAudio.silence();resetDispatchExtras();
        transmitUnit(patrolAudio::welcome);
    }
    if(item.next==State::Off && shiftStarted){
        lastReport=std::to_wstring((GetTickCount64()-shiftStarted)/60000)+L" min on duty | "+
            std::to_wstring(shiftCleared)+L" calls cleared | "+std::to_wstring(shiftPursuits)+L" traffic pursuits ended | "+
            std::to_wstring(shiftIDs)+L" ID checks | "+std::to_wstring(shiftIntakes)+L" prisoners booked";
        notebook.push_front({L"End-of-shift report",lastReport});refreshNotebook();
        char line[320];sprintf_s(line,"End-of-shift report / %ls",lastReport.c_str());record(line);
        positionNote=lastReport;shiftStarted=0;
    }
    endingShift=item.next==State::Off && assignedWaypoint.has_value();
    state=item.next;
    if(state==State::Off) {
        bodyCam={bodyCam.on}; // the next shift is a new recording
        terminal::clearLicense();
        radioAudio.silence();
        resetDispatchExtras();
        transmitUnit(patrolAudio::signOff);
        unit=nullptr;
        signIn=SignIn::Groups;
    }
    selected=0;
    if(state==State::Available) scheduleOffer(GetTickCount64()); else nextOffer=0;
    if(endingShift) route(gps::Action::ClearIfAt);
}
#include "hud-menu.inc"
#include "radial-input.inc"

static void activateShortcut() {
    auto press=std::exchange(pendingShortcut,{});
    if(!press || press->state!=state || press->fromMenu!=opened || (opened && menu!=press->page)) return;
    if(!opened) {
        if(phoneRequested || ownsHold || !isFieldPage(press->page) || (state==State::Off && press->page!=Page::Radio))return;
        if(agency::current().desk && (press->page==Page::StationServices || press->page==Page::Fleet || press->page==Page::Armory ||
           press->page==Page::Locker || press->page==Page::Workshop)) {
            inform(L"Use the icons inside the station for that.");return;
        }
        if(press->page==Page::Traffic && press->label==plateCheckLabel) {
            patrol::send(patrol::Action::RadioPlate);
            return;
        }
        // Likewise direct, for the stop running at the press. The reply shows with the radio closed.
        if(press->page==Page::Traffic && (press->label==newSpotLabel || press->label==pinSpotLabel)) {
            if(const auto* refused=sendNewSpot(patrol::wheelContext(),press->label==pinSpotLabel)) inform(refused);
            return;
        }
        if(press->page==Page::Scene && press->label==bodyCamLabel) {toggleBodyCam();return;}
        // K9 shortcuts command the dog directly with the radio closed; tick() shows the backend's reply.
        if(press->page==Page::K9) {
            const auto& rows=k9Choices();
            const auto row=std::find_if(rows.begin(),rows.end(),[&](const Choice& c){return c.label==press->label;});
            if(row!=rows.end()) {sendK9Command(patrol::Action(row->arg));positionNote.clear();}
            return;
        }
        if(press->page==Page::Radio) {
            const auto& available=choices(state);
            if(std::none_of(available.begin(),available.end(),[&](const Choice& row){return row.label==press->label;})) {
                inform(L"That radio action is unavailable here.");return;
            }
        }
        toggle(Page::Radio);
        if(!opened) return;
        changePage(press->page);
    }
    const auto& rows=choices(state);
    // Keep the selected instance if a menu contains two identical labels.
    if(selected>=rows.size() || rows[selected].label!=press->label) {
        auto row=std::find_if(rows.begin(),rows.end(),[&](const Choice& c){return c.label==press->label;});
        if(row==rows.end()){positionNote=L"That action is unavailable here.";return;}
        selected=static_cast<size_t>(row-rows.begin());
    }
    activate();
}

static void showServiceReply(const std::wstring& reply) {
    if(reply.rfind(L"Radar lock / ",0)==0)cuffAudio.beep(1);
    // Scans still go to the MDT, transmission history and log. Keep passive
    // traffic from replacing the live level or a settings error in this menu.
    if(opened && menu==Page::Lighting &&
       (reply.rfind(L"Plate scanner / ",0)==0 || reply.rfind(L"Rear plate scanner / ",0)==0))return;
    const bool liveDispatch=menu==Page::Radio && (state==State::EnRoute || state==State::Scene) && stop().incident!=Incident::Report;
    if(opened && !liveDispatch)positionNote=reply;
    else inform(reply.c_str());
}
static void drawHud(HWND game) {
    static ULONGLONG nextStatusPaint=0;
    const bool interactive=opened || actionWheel::active() || targetMask || displayedField.label || shown!=Tool::None || pickupAvailable() || GetTickCount64()<noticeUntil ||
        GetTickCount64()<offerSideUntil || patrol::breathTester().since;
    if (interactive) {
        nextStatusPaint=0;
        paintMenu(game);
    } else if(state!=State::Off) {
        const auto now=GetTickCount64();
        if(!hudVisible || now>=nextStatusPaint) {paintMenu(game);nextStatusPaint=now+250;}
    } else clearHud();
}
static void sendSirenKeys(){
    unsigned down=0;
    const UINT pad=lastPadButtons==padValid?0u:lastPadButtons; // every button at once means no fresh controller
    for(int i=SirenLights;i<Count;++i)
        if((keys[i] && (GetAsyncKeyState(int(keys[i]))&0x8000)) || (chords[i] && (pad&chords[i])==chords[i]))down|=1u<<(i-SirenLights);
    // Tab: Alt+Tab is not a siren tap.
    patrol::sirenKeys(down,opened || ownsHold || actionWheel::active() || editingControl || editingRow || !gameFocused() ||
        (page && InterlockedCompareExchange(&page->open,0,0)) || (GetAsyncKeyState(VK_TAB)&0x8000));
}
static void tick() {
    sendReflectedLight();
    sendSirenKeys();
    bool assigned=state==State::Offer || state==State::EnRoute || state==State::Scene || state==State::Reported;
    patrol::sync(state!=State::Off,assigned?stop().id:nullptr,assigned?stop().destination:gps::Point{},
        assigned && state!=State::Offer && (state!=State::Reported || stop().incident==Incident::Report),
        state==State::Scene || state==State::Reported,
        assigned?stop().carIndex:0,assigned?stop().actorCount:1);
    cuffAudio.finish();
    static ULONGLONG blowing=0;
    if(const auto since=patrol::breathTester().since;since!=blowing){
        if(since)cuffAudio.blow();
        else if(GetTickCount64()-blowing<patrol::breathBlowMs)cuffAudio.finish(true); // stopped early
        blowing=since;
    }
    while(auto event=patrol::takeUnitEvent()){
        if(*event==patrol::UnitEvent::Uncuff){cuffAudio.play(true);continue;}
        if(*event==patrol::UnitEvent::Custody)cuffAudio.play(false);
        markBodyCam(*event==patrol::UnitEvent::Pursuit?L"PURSUIT":*event==patrol::UnitEvent::TrafficStop?L"TRAFFIC STOP":L"ARREST");
        transmitUnit(*event==patrol::UnitEvent::Pursuit?patrolAudio::pursuit:
                     *event==patrol::UnitEvent::TrafficStop?patrolAudio::onTrafficStop:patrolAudio::custody);
    }
    while(auto service=patrol::takeServiceDispatch())announceService(*service);
    while(auto intel=patrol::takeIntel()){
        if(!unit || state==State::Off)continue;
        patrolAudio::Transmission words;
        for(const auto& key:intel->clips)words.push_back({key,75});
        logTransmission(intel->text);
        inform(intel->text.c_str());
        record(("Dispatch / "+std::string(unit->id)+" / "+(words.empty()?"intel":words.front().key)).c_str());
        radioAudio.offer(intel->text,intel->kind==patrol::IntelReport::Kind::Hit,{std::move(words)});
    }
    if(!spawnLogged && (state==State::EnRoute || state==State::Scene) && stop().incident!=Incident::Report) {
        const auto status=patrol::incidentStatus(stop().id);
        if(status.started && status.spawnMetres>=0) {
            char event[144];
            sprintf_s(event,"%s / %s placed and confirmed / officer %d m from scene",stop().id,
                stop().incident==Incident::Medical?"patient":"suspects",status.spawnMetres);
            record(event);
            spawnLogged=true;
        }
    }
    if(gpsStatus!=gps::Result::Waiting) {
        if(auto booked=patrol::takeBooking()) {
            ++shiftIntakes;
            if(state==State::Busy || state==State::Available) {
                state=State::Available; if(menu==Page::Radio) selected=0; scheduleOffer(GetTickCount64());
                record("AVAILABLE / jail intake confirmed");
            } else if(*booked && (state==State::Scene || state==State::EnRoute || state==State::Reported)) {
                const auto reading=patrol::incidentStatus(stop().id);
                if(state==State::Reported || (reading.finished && !reading.escaped)) {
                    if(state!=State::Reported) fileReport(reading.detail);
                    if(assignedWaypoint) {clearingBookedCall=true; route(gps::Action::ClearIfAt);}
                    else closeReport(true);
                }
            }
            inform(L"Jail intake confirmed. Charges and hearings are in the MDT.");
        }
    }
    auto reply=patrol::result();
    if(auto sample=patrol::takePursuitSample()) record(sample->c_str());
    if(auto sample=patrol::takeFleetSample())record(sample->c_str());
    if(auto outcome=patrol::takeTrafficOutcome()) {
        ++shiftPursuits;
        notebook.push_front({L"Traffic stop pursuit",*outcome});
        if(notebook.size()>8) notebook.pop_back();
        refreshNotebook();
        if(menu==Page::Notebook) selected=0;
        char event[320]; sprintf_s(event,"Traffic pursuit / %ls",outcome->c_str()); record(event);
        inform(outcome->c_str());
    }
    while(auto ticket=patrol::takeTicketEvent())terminal::receiveTicket(*ticket);
    while(auto found=patrol::takeEvidence())terminal::receiveEvidence(*found);
    if(auto plate=patrol::takePlate()) terminal::receivePlate(*plate);
    if(auto interview=patrol::takeInterviewStatement();interview && state==State::Scene && stop().interview && *interview==stop().id) {
        interviewed=true;logTransmission(L"Reporting party statement received.");if(menu==Page::Radio) selected=0;
    }
    if(auto subject=patrol::takePresentedSubject())terminal::receiveLicense(*subject);
    if(auto speech=patrol::takeDialogueSpeech();speech && menu==Page::Dialogue && opened){
        const auto speaker=patrol::conversation();
        if(speaker.subject.valid() && speaker.line==*speech) {
            const auto source=radioAudio.dialogue(*speech,speaker.voiceGroup,unsigned(speaker.subject.a^(speaker.subject.a>>32)^speaker.subject.b));
            record(("Talk / voice group "+std::to_string(speaker.voiceGroup)+" / "+source).c_str());
        }
    }
    // Never over dispatch or an open radio: the line is dropped, and the next one comes later.
    if(auto line=patrol::takeRideLine();line && !opened && radioAudio.idle()) {
        const auto source=radioAudio.dialogue(line->text,line->voiceGroup,unsigned(line->person.a^(line->person.a>>32)^line->person.b));
        inform((std::wstring(L"Prisoner: ")+line->text).c_str());
        record((std::string("Prisoner / spoke in the car / ")+source).c_str());
    }
    if(!reply.empty()) {
        // Spoken service replies come from takeServiceDispatch, once per unit.
        if(state!=State::Off) logTransmission(reply);
        // A search of a full car lists more than the line holds.
        char event[400]; _snprintf_s(event,_TRUNCATE,"Police services / %ls",reply.c_str()); record(event);
        showServiceReply(reply);
    }
    if(gpsStatus==gps::Result::Waiting) {
        float z=0;
        gpsStatus=gps::poll(&z);
        if(gpsStatus!=gps::Result::Waiting) {
            if(moving) {
                moving=false;
                char result[150];
                sprintf_s(result,"Tools / teleport / %ls",gps::description(gpsStatus));
                record(result);
                if(opened && menu==Page::Coordinates && gpsStatus==gps::Result::Moved) changePage(Page::Tools);
                if(opened) positionNote=gps::description(gpsStatus);
                gpsStatus=gps::Result::Idle;
            } else completeDispatchGps(gpsStatus,z);
        }
    }
    HWND game=GetForegroundWindow();
    static HWND lastGame=nullptr;
    if (!gameFocused(game)) {
        emergency={};
        patrol::allowFieldInteractions(false);
        keyEvents.clear();dispatchReply=0; // responseHeld stays: the held answer keeps its repeats and release
        clearBindingInput(); displayedField={};pendingTalk={};
        wheelAbort();
        wasFocused=false;
        // Another window in front: no input, but what is on screen and in the air carries on like the game itself.
        if(lastGame && !IsIconic(lastGame)) {
            if(ownsHold)InterlockedIncrement(&page->heartbeat);
            radioAudio.tick();
            drawHud(lastGame);
            return;
        }
        patrol::setHandheld(0);patrol::wantMdc(false);
        if(std::exchange(lastGame,nullptr)) { closeRadio(); releaseHold();radioAudio.silence(); }
        clearHud();
        return;
    }
    lastGame=game;
    // LARP can publish the controller page on its first input poll. Switch only
    // between menus so that the closing press releases the page we acquired.
    if (!page || (page==&menuInput::local && !menuInput::isVodka() && !opened && !ownsHold)) {
        auto next=findPage();
        if (next!=page && !menuInput::isVodka())
            record(!next ? "Input / LARP / incompatible trainer mapping" :
                next==&menuInput::local ? "Input / LARP / keyboard and mouse (no trainer page)" :
                "Input / LARP / trainer menu");
        page=next;
    }
    radioAudio.tick();
    static bool emergencyInWorld=false;
    if(!wasFocused) emergencyInWorld=false;
    static ULONGLONG nextPickup=0;
    if(GetTickCount64()>=nextPickup) {
        nextPickup=GetTickCount64()+250;
        gps::Position p{};
        bool inWorld=gps::playerPosition(p);
        emergencyInWorld=inWorld;
        deskSite=inWorld?patrol::deskPoint(p,state!=State::Off):std::nullopt;
        // The workshop bay is a place cars drive through: offer it only once stopped.
        static gps::Position last{};
        if(deskSite==patrol::Workshop && std::abs(p.x-last.x)+std::abs(p.y-last.y)>.2f)deskSite.reset();
        last=p;
        bool nearby=patrol::ownPoints()?deskReady():inWorld && patrol::atMotorPool(p);
        checkIncoming(GetTickCount64(),inWorld);
        if(askedCall && (state!=State::Available || roadsKnown())) {
            const auto which=*std::exchange(askedCall,std::nullopt);
            if(state==State::Available) offerCall(false,which);
        }
        // Accepted from here, the call would have to move: know the roads by then.
        if(state==State::Offer && inWorld && std::hypot(p.x-stop().destination.x,p.y-stop().destination.y)<2*dispatchSites::callClose) roadsKnown();
        updateChatter(GetTickCount64(),inWorld);
        updateWelfare(GetTickCount64(),inWorld,p);
        // Record changes only. Keep diagnostics out of the radio and voice queue.
        static std::wstring lastSceneState;
        if(inWorld && state==State::Scene && onStreet(stop().incident) && stop().incident!=Incident::Pursuit){
            const auto sceneState=patrol::incidentStatus(stop().id);
            if(sceneState.started && sceneState.detail!=lastSceneState){
                lastSceneState=sceneState.detail;
                char line[300];sprintf_s(line,"%s / scene / %ls",stop().id,lastSceneState.c_str());record(line);
            }
        }else lastSceneState.clear();
        if(state==State::EnRoute && inWorld) {
            const auto status=patrol::incidentStatus(stop().id);
            const bool sighting=stop().incident==Incident::Pursuit && status.nearestMetres>=0;
            float metres=arrivalDistance(p,status);
            // The way there, as the minimap shows it. Never less than the straight line: that would be another waypoint's.
            if(const auto road=float(patrol::shownRoute());assignedWaypoint && !sighting && road>metres) {
                if(routeSetAt && GetTickCount64()-routeSetAt>3000) {
                    char line[96];sprintf_s(line,"%s / %.0f m to drive on the map / %.0f m straight",stop().id,road,metres);record(line);
                    routeSetAt=0;
                }
                metres=road;
            }
            wchar_t distance[64];
            const auto target=sighting?L"last sighting":L"scene";
            if(metres>=1000.f) swprintf_s(distance,L"%.1f km to %ls",metres/1000.f,target);
            else swprintf_s(distance,L"%.0f m to %ls",metres,target);
            routeDistance=distance;
            if(checkArrival(p,status) && !opened && !phoneRequested) inform(
                stop().incident==Incident::Pursuit?(isHitAndRun(stop().id)?L"On scene. Keep the reported car in sight.":isPursuitAssist(stop().id)?L"On scene. Join the pursuit.":L"On scene. Keep the stolen car in sight."):
                stop().incident==Incident::Stabbing || stop().incident==Incident::Fight?L"On scene. Check for injured civilians.":
                stop().incident==Incident::Assist?L"On scene. Talk to the officer.":
                stop().incident==Incident::Crisis?L"On scene. Keep your weapon away and walk up slowly.":
                stop().incident==Incident::Suspicious || (stop().incident>=Incident::Drugs && stop().incident<Incident::Count)?L"On scene. Find the marked person.":
                stop().incident==Incident::StoreAlarm?(dispatchSites::exteriorShop(stop().destination)?L"On scene. Intercept the suspects outside.":L"On scene. Approach the 24/7 on foot."):L"On scene. Check the radio for your assignment.");
        } else routeDistance.clear();
        if(inWorld) updateFinishedCall(p);
        updateEncounters(GetTickCount64(),inWorld,p);
        if(moreUnits && GetTickCount64()>=moreUnits) {moreUnits=0;if(state==State::Scene && isOfficerDown(stop().id))patrol::send(patrol::Action::RequestGround);}
        if(nearPickup!=nearby) { nearPickup=nearby;  }
        nearStep=inWorld && (state==State::Scene || state==State::EnRoute)?patrol::scenePrompt.load():nullptr;
        nearGas=inWorld && state!=State::Off && patrol::gasServiceAvailable();
    }
    if(shown!=Tool::None && GetTickCount64()>=nextXYZ) {
        gps::Position p{};
        std::optional<float> h;
        bool withHeading=shown==Tool::ShowH;
        std::wstring text=L"Player position unavailable";
        if(gps::playerPosition(p,withHeading?&h:nullptr)) {
            text=(withHeading?L"XYZH   ":L"XYZ   ")+formatXYZ(p,h);
            if(withHeading) text+=h?L" rad":L"   H unavailable";
        }
        nextXYZ=GetTickCount64()+50;
        if(text!=liveXYZ) {liveXYZ=std::move(text);}
    }
    if(std::exchange(pasteRequested,false) && menu==Page::Coordinates) pasteXYZ();
    std::array<bool,Count> pressed{};
    // Convert the published GameInput button layout to the INI's XInput mask format.
    constexpr auto& masks=menuInput::buttons;
    LONG raw=page ? InterlockedCompareExchange(&page->buttons,0,0) : 0;
    UINT pad=0;
    for (size_t i=0;i<std::size(masks);++i) if (raw & (1L<<i)) pad|=masks[i];
    // One connected-pad reading per tick for binding capture, pad shortcuts and the wheel. Taken after
    // the published buttons, so a reconnect is never seen later than the buttons it brings back.
    const ULONGLONG inputNow=GetTickCount64();
    const auto padNow=padSample(inputNow);
    static bool padWasConnected=false;
    if(!pad) padDrain=false;
    // Buttons already down when the pad returns are not a fresh press, as for the wheel.
    if(!std::exchange(padWasConnected,padNow.connected) && padNow.connected && (padNow.pad.wButtons&padValid)) padDrain=true;
    if(padDrain) pad=0; // also after a controller capture: its late-published press must not act
    for(size_t i=0;i<Count;++i) {
        UINT k=keys[i];
        bool latched=i==Select || i==Toggle || i==ToolsToggle || i==Freeze || i==Cuff || i>=FleetPickup ||
            (opened && (i==Up || i==Down || i==Back));
        pressed[i]=(!latched && k && !responseHeld[k] && (captured[k] || (GetAsyncKeyState((int)k)&0x8000))) ||
            (chords[i] && (pad & chords[i])==chords[i]);
    }
    std::optional<Control> tap;
    if(!keyEvents.empty()) {tap=keyEvents.front();keyEvents.pop_front();}
    auto edge=[&](Control c){return tap==c || (wasFocused && pressed[c] && !held[c]);};
    bool tackleSent=false;
    // While the wheel is open, or on the tick it opens or closes, no other radio action runs.
    const bool wheelBusy=wheelTick(game,padNow,inputNow);
    if (!opened && !ownsHold && !wheelBusy) {
        if (edge(Phone)) phoneRequested=true;
        else if (edge(PhoneBack)) phoneRequested=false;
    }
    static patrol::TargetPrompt displayed;
    const auto lastShown=displayed;
    const auto lastField=displayedField;
    updateEmergency(GetTickCount64(),emergencyInWorld && !opened && !ownsHold && !phoneRequested && !actionWheel::active() &&
        !rowBindings[emergencyKey] && std::find(std::begin(keys),std::end(keys),emergencyKey)==std::end(keys) &&
        !(GetAsyncKeyState(VK_MENU)&0x8000) && !(GetAsyncKeyState(VK_CONTROL)&0x8000),
        emergencyKey && (GetAsyncKeyState(int(emergencyKey))&0x8000));
    displayedField=(!opened && !ownsHold && !phoneRequested && state!=State::Off)?patrol::fieldHint():patrol::FieldHint{};
    auto talkPress=std::exchange(pendingTalk,{});
    // 0.7.0 Test #7 native Talk row: its completion takes the H path below, once. Physical H wins
    // a tie; once the dialogue is open talkPrompt is false, so a late twin opens nothing.
    const char* talkSource="Dialogue / H / native focus target";
    if(const auto native=patrol::takeNativeTalk();native.ped.valid()){
        if(talkPress.ped.valid())record("Dialogue / native Talk ignored / H already pressed");
        else {talkPress=native;talkSource="Dialogue / native Talk row / focus target";}
    }
    const auto talkNow=talkPress.ped.valid()?patrol::talkFocus():patrol::FieldHint{};
    static int lastHint=0;
    int hint=0;
    if(displayedField.label){
        if(displayedField.action==patrol::Action::Coroner)hint=1;
        if(displayedField.action==patrol::Action::RequestEMS)hint=2;
        if(displayedField.action==patrol::Action::MarkTowVehicle)hint=displayedField.native?3:4;
    }
    if(hint!=lastHint){
        static constexpr const char* names[]{"Field / service hint cleared","Field / coroner eligible","Field / EMS eligible",
            "Field / native tow granted","Field / tow shortcut only"};
        record(names[hint]);lastHint=hint;
    }
    displayed=(!opened && !ownsHold && !phoneRequested && state!=State::Off)?patrol::targetOptions():patrol::TargetPrompt{};
    targetMask=displayed.mask;
    static UINT previousPad=0;
    UINT padEdge=wasFocused?(pad & ~previousPad):0;
    previousPad=pad;
    const auto primary=contextButton(targetMask,true),secondary=contextButton(targetMask,false);
    bool targetFreeze=primary.label && ((padEdge & XINPUT_GAMEPAD_DPAD_LEFT) || edge(Freeze));
    bool targetCuff=secondary.label && ((padEdge & XINPUT_GAMEPAD_DPAD_RIGHT) || edge(Cuff));
    const bool rowWithdrawn=opened && menu==Page::Traffic && refreshNewSpot();
    bool confirm=edge(Select) && !rowWithdrawn;
    // Y on the withdrawn row is dropped like Select, or it would start binding the row that took its place.
    const bool padBusy=padInput(padNow,inputNow,wasFocused && !wheelBusy && !rowWithdrawn);
    const UINT replyKey=std::exchange(dispatchReply,0u);
    // The one action allowed beside the wheel: the hook already took this key as the banner's answer.
    if(replyKey && replyExpiry==noticeUntil && offerVisible() && !padBusy && gpsStatus!=gps::Result::Waiting){
        menu=Page::Radio;selected=replyKey=='Y'?0u:1u;
        noticeUntil=0;
        activate();
        record(replyKey=='Y'?"Dispatch / Y accepted":"Dispatch / N declined");
    }else if(wheelBusy || padBusy || editingRow || editingControl || enteringNumber) {
        // Keep publishing the handset and consuming the controller hold during input.
    } else if(pendingShortcut) activateShortcut();
    else if(talkPress.ped.valid() && talkPrompt(talkNow) && talkPress.ped==talkNow.ped &&
            talkPress.generation==talkNow.generation) {
        openConversation(talkPress.ped,talkSource);
    }
    else if(edge(Toggle) || edge(ToolsToggle)) toggle(edge(Toggle)?(patrol::trafficStopActive()?Page::Traffic:Page::Radio):Page::Tools);
    else if(!opened && patrolShortcutsEnabled() && patrol::canToggleRadar() && edge(QuickRadar))patrol::send(patrol::Action::ToggleRadar);
    else if(!opened && patrolShortcutsEnabled() && patrol::canToggleRadar() && edge(QuickLock))patrol::send(patrol::Action::LockRadar);
    else if(!opened && lastField.label && edge(lastField.action==patrol::Action::MarkTowVehicle?MarkTowKey:FieldAction)) {
        if(lastField.action==patrol::Action::AskID) {
            toggle(Page::Patrol);
            if(opened) {
                terminal::licenseRequestPage=menu;
                positionNote=L"Requesting identification.";
                patrol::sendField(lastField);
            }
        } else patrol::sendField(lastField);
    }
    else if(opened && menu==Page::MDT && edge(QuickMDT)) closeRadio();
    else if(patrolShortcutsEnabled() && edge(QuickMDT)) {
        if(!opened && !patrol::mdcInReach()) inform(mdcElsewhere);
        else {
            if(!opened) toggle(Page::MDT);
            if(opened) changePage(Page::MDT);
        }
    }
    // Live aim and the running subject are resolved on the script thread; Num 2 stays cuff only.
    else if(readyAllowed() && edge(QuickReady)) patrol::send(patrol::Action::ReadyStance);
    else if(tackleAllowed() && edge(QuickTackle)) {
        if(phoneRequested){phoneRequested=false;phoneCleared=true;}
        patrol::send(patrol::Action::Tackle);tackleSent=true;
        record("Tackle / key / sent to patrol");
    }
    else if(patrolShortcutsEnabled() && (edge(QuickFreeze)||edge(QuickCuff)||edge(QuickDrag)||edge(QuickSeat)||edge(QuickStop))) {
        using A=patrol::Action;
        const A act=edge(QuickFreeze)?A::ToggleFreeze:edge(QuickCuff)?A::ToggleCuff:edge(QuickDrag)?A::Drag:edge(QuickSeat)?A::Seat:A::TrafficStop;
        if(act==A::TrafficStop && patrol::trafficStopActive()) {if(opened) changePage(Page::Traffic);else toggle(Page::Traffic);}
        else if(lastShown.mask && !opened && act!=A::TrafficStop) patrol::sendTarget(act,lastShown);
        else patrol::send(act);
    }
    else if(edge(FleetPickup) && pickupAvailable() && (state!=State::Off || deskReady())) {
        if(nearStep)patrol::send(patrol::Action::SceneStep);
        else if(nearGas)patrol::send(patrol::Action::GasService);
        else if(patrol::ownPoints()) {
            if(deskReady()) {
                const auto at=*deskSite;
                selected=0;
                // Outside, armory and locker are one spot: show all station services there.
                toggle((at==patrol::Armory || at==patrol::Locker) && !agency::current().desk?Page::StationServices:at==patrol::Armory?Page::Armory:at==patrol::Locker?Page::Locker:at==patrol::MotorPool?Page::Fleet:at==patrol::Workshop?Page::Workshop:Page::Radio);
                if(opened && at==patrol::Duty)signIn=SignIn::Callsigns;
            }
        }
        else {selected=0;toggle(Page::Fleet);}
    }
    else if(targetFreeze || targetCuff) {
        auto act=targetFreeze?primary.action:secondary.action;
        if(act==patrol::Action::Book) terminal::beginBooking(act,lastShown.ped);
        else patrol::sendTarget(act,lastShown);
    }
    else if(targetMask && (edge(Freeze)||edge(Cuff))) { /* Action unavailable for this target. */ }
    else if(opened && patrolShortcutsEnabled() && (edge(Freeze)||edge(Cuff)))
        patrol::send(edge(Freeze)?patrol::Action::Freeze:patrol::Action::Cuff);
    else if (opened) {
        auto count=choices(state).size();
        if(selected>=count) selected=0;
        if(edge(Up) || edge(Down)) positionNote.clear();
        if (edge(Back)) {
            if(menu==Page::Radio && state==State::Off && signIn!=SignIn::Groups) {
                signIn=SignIn(int(signIn)-1);
                changePage(Page::Radio);
            }
            else if(menu==Page::Dialogue) {if(!conversationMenu::back()) leaveConversation();else selected=0;}
            else if(menu==Page::Requests) changePage(requestsOrigin);
            else if(menu==Page::Transmissions) changePage(Page::Requests);
            else if(menu==Page::Hotkeys) changePage(hotkeysOrigin);
            else if(menu==Page::K9 || menu==Page::Occupants || menu==Page::Scene) changePage(subpageOrigin);
            else if(menu==Page::Custody || menu==Page::StationServices || menu==Page::Lighting || menu==Page::Dispatch) changePage(Page::Patrol);
            else if(menu==Page::MDT) {if(!terminal::back()) changePage(Page::Radio);}
            else if(menu==Page::Notebook || menu==Page::Board || menu==Page::Traffic) changePage(Page::Radio);
            else if(menu>=Page::Fleet && agency::current().desk) closeRadio();
            else if(menu>=Page::Fleet) changePage(Page::StationServices);
            else if(menu==Page::Patrol) changePage(Page::Radio);
            else if(menu==Page::Dial) changePage(Page::Coordinates);
            else if(menu==Page::Coordinates) changePage(Page::Tools);
            else closeRadio();
        }
        else if(menu==Page::Dial && (edge(Up) || edge(Down))) {
            constexpr size_t n=std::size(dialCharacters)-1;
            dialIndex=(dialIndex+(edge(Up)?n-1:1))%n;
        }
        else if (edge(Up)) selected=(selected+count-1)%count;
        else if (edge(Down)) selected=(selected+1)%count;
        else if (confirm) activate();

    }
    // A captured Tackle press must leave a trace: sent, or why it went nowhere.
    if(tap==QuickTackle && !tackleSent)
        record(opened || !patrolShortcutsEnabled()?"Tackle / key / refused at dispatch / menu open, off duty or phone":
                                                   "Tackle / key / dropped / other input handled this tick");
    if(std::exchange(phoneCleared,false))record("Tackle / key / stale phone latch cleared");
    if(const char* miss=std::exchange(talkMiss,nullptr))record(miss);
    // 0.8.1: Esc was reported not to cancel. Shows whether the editor closed, and how.
    static bool wasEditing=false;
    const bool editing=editingRow || editingControl;
    if(std::exchange(wasEditing,editing)!=editing)
        record(editing?"Hotkeys / key change started":positionNote==L"Binding cancelled."?"Hotkeys / key change cancelled":"Hotkeys / key change ended");
    if(const char* why=std::exchange(tackleDrop,nullptr)){
        char line[112];sprintf_s(line,"Tackle / key / not captured / %s",why);record(line);
    }
    if (ownsHold) {
        // Drain the closing D-pad/button press before resuming delivery to the game.
        if (opened || (raw & 0xffc)) InterlockedIncrement(&page->heartbeat);
        else releaseHold();
    }
    if(opened && menu==Page::MDT && !terminal::onFootScreen() && !patrol::mdcInReach()) {closeRadio();record("MDC / closed / left the car");}
    // The script tick decides on-foot eligibility. Here: only the real open state.
    // Our own toggle() holds page->open=1; only another menu owning it blocks the prop.
    patrol::setHandheld(opened && menu!=Page::Dialogue && !phoneRequested && state!=State::Off && // talking: no radio in the hand
        (!page || ownsHold || InterlockedCompareExchange(&page->open,0,0)==0)?(menu==Page::MDT?2u:1u):0u);
    patrol::wantMdc(opened && menu==Page::MDT && !phoneRequested && state!=State::Off);
    patrol::allowFieldInteractions(!opened && !ownsHold && !phoneRequested && state!=State::Off &&
        (!page || InterlockedCompareExchange(&page->open,0,0)==0),keys[MarkTowKey]=='F',
        !rowBindings['H'] && hFree());
    drawHud(game);
    held=pressed;
    wasFocused=true;
}
static UINT binding(const wchar_t* section,const wchar_t* key,UINT fallback,UINT max) {
    UINT v=GetPrivateProfileIntW(section,key,fallback,settingsPath.c_str());
    return v<=max ? v : fallback;
}
// 0.7.0 Test #4: Tackle defaults to N, which an older config may already use for a control,
// a radio row or emergency assist. Keep the older binding and leave Tackle unbound in memory.
static bool resolveKeyConflict(Control c,const char* name){
    const UINT k=keys[c];
    if(!k)return false;
    bool taken=rowBindings[k].has_value() || k==selectAlt || k==selectMouse || k==emergencyKey;
    for(int i=0;i<Count && !taken;++i) taken=i!=c && keys[i]==k && !mayShare(c,i);
    if(!taken)return false;
    keys[c]=0;
    record(("Hotkeys / "+std::string(name)+" unbound / "+std::to_string(k)+" already in use").c_str());
    return true;
}
static bool resolveTackleConflict(){return resolveKeyConflict(QuickTackle,"Tackle");}
// The ready stance's default Z gives way the same way to anything an older config already put on it.
static bool resolveReadyConflict(){return resolveKeyConflict(QuickReady,"Ready stance");}
// 0.8.0: a new controller default gives way the same way to a chord an older config already uses.
static bool resolvePadConflict(Control c,const char* name){
    if(!chords[c] || padConflict(chords[c],c,nullptr).empty())return false;
    record(("Hotkeys / "+std::string(name)+" controller unbound / mask "+std::to_string(chords[c])+" already in use").c_str());
    chords[c]=0;
    return true;
}
static void loadCallouts() {
    bool offered=false;
    for(size_t at=0;at<std::size(calloutKeys);++at){
        // Settings from 0.8.1 lack the last two. If all five they have are off, dispatch stays manual only.
        const auto* key=calloutKeys[at].second;
        const bool on=binding(L"Callouts",key,at<5 || offered?1:0,1)!=0;
        // Decide once. Guessing again at every start would undo the player's own choices for the other five.
        if(at>=5 && binding(L"Callouts",key,9,9)==9)WritePrivateProfileStringW(L"Callouts",key,on?L"1":L"0",settingsPath.c_str());
        offered|=on;
        dispatch().setEnabled(calloutKeys[at].first,on);
    }
}
static void loadLanguage() {
    wchar_t code[8]{};
    GetPrivateProfileStringW(L"General",L"Language",L"en",code,8,settingsPath.c_str());
    language::select(language::byCode(language::lower(code)),ownModule);
    char line[64];sprintf_s(line,"Language / %ls / %zu texts",language::list[language::selected].code,language::table.size());
    record(line);
}
static DWORD WINAPI run(void* module) {
    wchar_t path[32768];
    DWORD n=GetModuleFileNameW((HMODULE)module,path,32768);
    if (!n || n>=32768) return 1;
    ownModule=static_cast<HMODULE>(module);
    directory.assign(path,n);
    directory.resize(directory.find_last_of(L"\\/")+1);
    settingsPath=directory+L"Florinida FR.ini";
    if(GetFileAttributesW(settingsPath.c_str())==INVALID_FILE_ATTRIBUTES) settingsPath=directory+L"TKFR.ini";
    offerSeconds=binding(L"Dispatch",L"OfferIntervalSeconds",90,3600);
    loadCallouts();
    chatterLevel=Chatter(binding(L"Dispatch",L"RadioChatter",1,3));
    welfareHoldSeconds=binding(L"Dispatch",L"WelfareHoldSeconds",60,600);
    autoBackup=binding(L"Dispatch",L"AutoBackup",0,1)!=0;
    encounters=binding(L"Dispatch",L"StreetEncounters",1,1)!=0;
    patrol::badDriverLevel=binding(L"Dispatch",L"TrafficOffenders",2,3);
    bodyCam.on=binding(L"BodyCam",L"On",0,1)!=0;
    radarLimitStep=binding(L"Radar",L"AutoLock",0,UINT(std::size(radarLimits)-1));
    patrol::setRadarLimit(radarLimits[radarLimitStep]);
    sirenPanel=binding(L"SirenBox",L"Show",1,1);
    sirenVolumeStep=binding(L"SirenBox",L"Volume",1,UINT(std::size(sirenVolumes)-1));
    patrol::setSirenVolume(sirenVolumes[sirenVolumeStep]);
    // New keys only; the legacy brightness value is never read. Missing means Off.
    lightLevels=ffrlight::packLevels(binding(L"Lighting",L"ReflectedBrightness",0,ffrlight::brightnessCount-1),
        binding(L"Lighting",L"ReflectedRange",ffrlight::defaultRange,ffrlight::rangeCount-1));
    emergencyKey=keyboardBinding(L"EmergencyAssist",VK_END);
    emergencyHoldMs=binding(L"Dispatch",L"EmergencyHoldMs",1200,10000);
    welfareIdleMinutes=(std::max)(1u,binding(L"Dispatch",L"WelfareIdleMinutes",5,60));
    terminal::hearingMinutes=(std::max)(1u,binding(L"MDT",L"HearingDelayMinutes",5,10080));
    patrol::init((HMODULE)module,directory);
    const UINT defaults[]{'T',VK_UP,VK_DOWN,VK_RIGHT,VK_LEFT,VK_UP,VK_BACK,0,0,VK_OEM_PERIOD,'E',
        VK_NUMPAD1,VK_NUMPAD2,VK_NUMPAD3,VK_NUMPAD4,VK_NUMPAD5,VK_ADD,VK_NUMPAD0,'F',VK_NUMPAD9,tackleDefault,readyDefault,VK_NUMPAD7,radialDefault,
        'Q',VK_LMENU,'R','E',0,VK_OEM_MINUS,VK_OEM_PLUS,VK_BACK,VK_OEM_6,'H'};
    const UINT pads[Count]{0xc0,1,2,8,4,1,0x2000,0,0,0x0180,0,
        0,0,0,0,0,0,0,XINPUT_GAMEPAD_RIGHT_SHOULDER|XINPUT_GAMEPAD_RIGHT_THUMB,0,0,0,0,
        XINPUT_GAMEPAD_LEFT_SHOULDER|XINPUT_GAMEPAD_LEFT_THUMB}; // the siren box has no controller buttons by default
    static_assert(std::size(defaults)==Count);
    for (size_t i=0;i<Count;++i) {
        defaultKeys[i]=defaults[i];defaultChords[i]=pads[i];
        keys[i]=keyboardBinding(controlNames[i],defaults[i]);
        chords[i]=binding(L"Controller",controlNames[i],pads[i],65535);
    }
    // Saved radio pad shortcuts load first so the new Action wheel chord gives way to them.
    const UINT radialPad=std::exchange(chords[Radial],0u);
    loadRowBindings();
    chords[Radial]=radialPad;
    refreshControlLabels();
    selectAlt=keyboardBinding(L"SelectAlt",VK_RETURN);
    selectMouse=keyboardBinding(L"SelectMouse",VK_LBUTTON);
    resolveKeyConflict(Headlights,"Headlights"); // added last: a siren box key already saved on H keeps it
    for(int i=SirenLights;i<Count;++i)resolveKeyConflict(Control(i),"Siren box"); // first: these are the newest keys, so they give way
    resolveTackleConflict();
    resolveReadyConflict();
    resolveKeyConflict(QuickLock,"Radar lock");
    resolveKeyConflict(Radial,"Action wheel");
    resolvePadConflict(Radial,"Action wheel");
    {
        // Effective Tackle binding on load: a legacy profile has no QuickTackle line.
        const bool saved=GetPrivateProfileIntW(L"Keyboard",L"QuickTackle",-1,settingsPath.c_str())!=UINT(-1);
        char line[160]; // longest case 114 chars; _TRUNCATE never aborts
        _snprintf_s(line,_TRUNCATE,"Hotkeys / Tackle / key 0x%02X / %s%s",keys[QuickTackle]&0xFFu,saved?"saved":"default (no QuickTackle line)",
                  keys[QuickTackle]==VK_NUMPAD6?" / keypad 6 also accepted as Shift or NumLock-off Right":"");
        record(line);
    }
    WNDCLASSW cls{};
    cls.lpfnWndProc=DefWindowProcW;
    cls.hInstance=(HMODULE)module;
    cls.lpszClassName=L"FlorinidaFR.Input";
    if (!RegisterClassW(&cls)) { record("Radio registration failed"); return 1; }
    panel=CreateWindowExW(0,cls.lpszClassName,L"",0,0,0,0,0,HWND_MESSAGE,nullptr,cls.hInstance,nullptr);
    if (!panel) { record("Radio window failed"); return 1; }
    HMODULE renderer=LoadLibraryW((directory+L"FlorinidaHud.renderer").c_str());
    StartHud start=nullptr;
    if(renderer) { auto symbol=GetProcAddress(renderer,"StartFlorinidaHudV3"); memcpy(&start,&symbol,sizeof(start)); }
    if(start) hud=start((directory+L"Florinida FR-render.log").c_str());
    if(!hud) {record("D3D12 menu renderer unavailable; menu input disabled"); return 1;}
    hud=translatedHud(hud);
    loadLanguage();
    patrol::PortraitCapture capture=nullptr;
    auto photoExport=GetProcAddress(renderer,"FlorinidaPortrait");
    memcpy(&capture,&photoExport,sizeof(capture));patrol::configurePortrait(capture);
    auto tabletExport=GetProcAddress(renderer,"FlorinidaTablet");
    memcpy(&tabletFrame,&tabletExport,sizeof(tabletFrame));
    // Optional 0.8.2 pair for the MDC on the car's laptop. Without both, the tablet is used everywhere.
    patrol::ScreenProjector projector=nullptr;
    auto screenExport=GetProcAddress(renderer,"FlorinidaScreen"),itemsExport=GetProcAddress(renderer,"FlorinidaScreenItems");
    memcpy(&screenItems,&itemsExport,sizeof(screenItems));
    if(screenItems) memcpy(&projector,&screenExport,sizeof(projector));
    patrol::configureScreen(projector);
    patrol::PointDrawer points=nullptr;
    auto pointsExport=GetProcAddress(renderer,"FlorinidaPoints");
    memcpy(&points,&pointsExport,sizeof(points));
    patrol::configurePoints(points);
    auto dashExport=GetProcAddress(renderer,"FlorinidaDashUnits"),markExport=GetProcAddress(renderer,"FlorinidaCameraMark");
    memcpy(&dashUnits,&dashExport,sizeof(dashUnits));
    memcpy(&cameraMark,&markExport,sizeof(cameraMark));
    // Optional 0.8.0 export: an older renderer has none, and the wheel then never takes its key or chord.
    auto radialExport=GetProcAddress(renderer,"FlorinidaRadial");
    memcpy(&actionWheel::draw,&radialExport,sizeof(actionWheel::draw));
    const auto volume=binding(L"Audio",L"Volume",70,100);
    cuffAudio.volume=volume;
    cuffAudio.module=(HMODULE)module;
    // DispatchVolume defaults to Volume, so existing installs sound the same.
    if(!radioAudio.start(volume,binding(L"Audio",L"DispatchChime",1,1)!=0,binding(L"Audio",L"DispatchVoice",1,1)!=0,
                         binding(L"Audio",L"DialogueVoice",1,1)!=0,binding(L"Audio",L"DispatchVolume",volume,100))) record("Windows speech fallback unavailable");
    if(!radioAudio.speakIn(language::list[language::selected].code,language::tr))record("Dispatch / no Windows voice for this language / English recordings");
    if(binding(L"Audio",L"PocketDispatch",1,1) && radioAudio.loadVoice((HMODULE)module))
        record("Dispatch / Pocket TTS voice bank loaded");
    record("Florinida FR 1.1.0 test 9 / OFF DUTY / D3D12 menu");
    record(menuInput::isVodka() ? "Input / VODKA / local menu and ViceHook controller"
                                : "Input / LARP / checking optional controller input");
    if (!SetTimer(panel,1,16,nullptr)) { record("Input timer failed");radioAudio.stop(); return 1; }
    keyboardHook=SetWindowsHookExW(WH_KEYBOARD_LL,keyInput,(HMODULE)module,0);
    bool needsMouse=(selectAlt && selectAlt<=VK_XBUTTON2) || (selectMouse && selectMouse<=VK_XBUTTON2);
    for (UINT vk:keys) if (vk && vk<=VK_XBUTTON2) needsMouse=true;
    // The keyboard wheel reads LL mouse moves too; losing that hook only drops a fallback, not the radio.
    if (needsMouse || (keys[Radial] && actionWheel::draw)) mouseHook=SetWindowsHookExW(WH_MOUSE_LL,mouseInput,(HMODULE)module,0);
    if (!keyboardHook || (needsMouse && !mouseHook)) {
        record("Radio disabled / could not reserve configured menu inputs");
        if(keyboardHook) UnhookWindowsHookEx(keyboardHook);
        if(mouseHook) UnhookWindowsHookEx(mouseHook);
        radioAudio.stop();
        return 1;
    }
    MSG msg;
    while (GetMessageW(&msg,nullptr,0,0)>0) {
        if (msg.message==WM_TIMER || msg.message==inputReady) tick();
        else DispatchMessageW(&msg);
    }
    cuffAudio.finish(true);
    radioAudio.stop();
    return 0;
}
// Leonida Voices asks this before it orders anyone about. 1: that person or car is FFR's. 2: the player is on duty.
extern "C" __declspec(dllexport) int FfrPersonClaimedV1(uint64_t a,uint64_t b){return patrol::personClaimed(a,b);}
extern "C" __declspec(dllexport) int FfrPersonFactsV1(uint64_t a,uint64_t b,char* text,int size){return patrol::personFacts(a,b,text,size);}
BOOL WINAPI DllMain(HINSTANCE module,DWORD reason,LPVOID) {
    if (reason==DLL_PROCESS_ATTACH) {
        HANDLE worker=CreateThread(nullptr,0,run,module,0,nullptr);
        if (!worker) return FALSE;
        CloseHandle(worker);
    }
    return TRUE;
}











