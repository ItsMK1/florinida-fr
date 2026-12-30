// 0.6.0 dispatch settings page, background chatter, replay and the officer welfare check.
// Included by radio.cpp after offerCall and checkIncoming. Radio thread only.
enum class Chatter : unsigned { Off, Low, Medium, High };
static Chatter chatterLevel=Chatter::Low;
static constexpr const wchar_t* chatterNames[]{L"Off",L"Low",L"Medium",L"High"};
static constexpr const wchar_t* offenderNames[]{L"Off",L"Low",L"Normal",L"High"};
static constexpr unsigned offerSteps[]{0,60,90,120,180,300,600};
static constexpr unsigned holdSteps[]{0,30,60,90,120};
// Seconds after the status check before backup is sent. Zero turns the check off.
static unsigned welfareHoldSeconds=60;
// Minutes on a call without moving or using the radio before dispatch checks in.
static unsigned welfareIdleMinutes=5;
// One ground unit without asking, on arrival at shots fired or a robbery. Off unless switched on.
static bool autoBackup=false;
static constexpr const wchar_t* calloutLabels[]{L"Shots fired",L"Stolen car, hit and run",L"Store alarm",L"Medical assist",L"Stabbing",L"Street fight",L"Suspicious person",
    L"Drug deal",L"Domestic disturbance",L"Welfare check",L"Person in crisis",L"Crash, driver trapped",L"Assist an officer",L"Street robbery"};
static_assert(std::size(calloutLabels)==std::size(calloutKeys));
enum DispatchRow : int { ReplayRow, FrequencyRow, VolumeUpRow, VolumeDownRow, ChatterRow, HoldRow, AutoBackupRow, OffenderRow, EncounterRow, FirstCalloutRow };

static bool saveDispatchSetting(const wchar_t* section,const wchar_t* key,unsigned value,const char* what) {
    const auto text=std::to_wstring(value);
    const bool saved=!settingsPath.empty() && WritePrivateProfileStringW(section,key,text.c_str(),settingsPath.c_str());
    if(!saved)positionNote=L"Changed for this session. Could not save the setting.";
    char event[128];
    sprintf_s(event,"Dispatch settings / %s %u / %s",what,value,saved?"saved":"session only");
    record(event);
    return saved;
}
static std::vector<std::wstring> dispatchLabels;
static std::vector<Choice> dispatchRows;
static const std::vector<Choice>& dispatchSettingsRows() {
    const auto percent=std::to_wstring(radioAudio.dispatchVolume())+L"%";
    dispatchLabels.clear();
    dispatchLabels.reserve(FirstCalloutRow+std::size(calloutKeys));
    dispatchLabels.push_back(L"Replay last transmission");
    dispatchLabels.push_back(L"Offer frequency: "+(offerSeconds?std::to_wstring(offerSeconds)+L" s":std::wstring(L"Manual only")));
    dispatchLabels.push_back(L"Dispatch volume up ("+percent+L")");
    dispatchLabels.push_back(L"Dispatch volume down ("+percent+L")");
    dispatchLabels.push_back(std::wstring(L"Radio chatter: ")+chatterNames[unsigned(chatterLevel)]);
    dispatchLabels.push_back(L"Status check hold: "+(welfareHoldSeconds?std::to_wstring(welfareHoldSeconds)+L" s":std::wstring(L"Off")));
    dispatchLabels.push_back(std::wstring(L"Backup on serious calls: ")+(autoBackup?L"On":L"Off"));
    dispatchLabels.push_back(std::wstring(L"Traffic offenders: ")+offenderNames[(std::min)(patrol::badDriverLevel.load(),3u)]);
    dispatchLabels.push_back(std::wstring(L"Street encounters: ")+(encounters?L"On":L"Off"));
    for(size_t i=0;i<std::size(calloutKeys);++i)
        dispatchLabels.push_back(std::wstring(calloutLabels[i])+(dispatch().enabled(calloutKeys[i].first)?L": On":L": Off"));
    dispatchRows.clear();
    for(size_t i=0;i<dispatchLabels.size();++i)
        dispatchRows.push_back({dispatchLabels[i].c_str(),{},"",Tool::DispatchSetting,int(i)});
    return dispatchRows;
}
static const wchar_t* dispatchSettingsDetail(size_t row) {
    switch(row) {
        case ReplayRow: return L"Plays the last dispatcher message again. Audio only.";
        case FrequencyRow: return L"Time between automatic offers while available. Manual only keeps the board and Request dispatch.";
        case VolumeUpRow: case VolumeDownRow: return L"Dispatcher voice and tones only. Civilian speech and the store alarm keep their own levels.";
        case ChatterRow: return L"Other units' traffic. Plays only while available on free patrol.";
        case HoldRow: return L"Dispatch checks on you after a quiet spell on a call. Open the radio to answer before the hold ends.";
        case AutoBackupRow: return L"One patrol unit is sent when you arrive at shots fired or a robbery.";
        case OffenderRow: return L"Drivers who break traffic rules near you on free patrol. Pull them over or let them go.";
        case EncounterRow: return L"Crimes that happen near you on free patrol, without a dispatch call.";
        default: return L"Random and automatic offers only. The dispatch board can still assign any call.";
    }
}

// Background chatter: never during calls, offers, stops, pursuits or an open radio.
static ULONGLONG nextChatter=0;
static size_t lastChatter=std::size(patrolAudio::chatter);
static std::mt19937 chatterRng{std::random_device{}()};
static void scheduleChatter(ULONGLONG now) {
    static constexpr unsigned ranges[][2]{{0,0},{240,420},{120,240},{60,120}};
    if(chatterLevel==Chatter::Off) {nextChatter=0;return;}
    const auto& range=ranges[unsigned(chatterLevel)];
    nextChatter=now+1000ull*std::uniform_int_distribution<unsigned>(range[0],range[1])(chatterRng);
}
static bool chatterAllowed(bool inWorld) {
    return state==State::Available && unit && inWorld && !opened && !ownsHold && !phoneRequested &&
        !patrol::trafficStopActive() && !patrol::trafficPursuit() && gpsStatus!=gps::Result::Waiting && radioAudio.idle();
}
static void updateChatter(ULONGLONG now,bool inWorld) {
    if(chatterLevel==Chatter::Off || state!=State::Available) {nextChatter=0;return;}
    if(!nextChatter) {scheduleChatter(now);return;}
    if(now<nextChatter) return;
    if(!chatterAllowed(inWorld)) {nextChatter=now+5000;return;}
    size_t pick=std::uniform_int_distribution<size_t>(0,std::size(patrolAudio::chatter)-1)(chatterRng);
    const bool town=agency::selected==agency::keyLento;
    while(pick==lastChatter || !(town || patrolAudio::chatter[pick].anywhere)) pick=(pick+1)%std::size(patrolAudio::chatter);
    lastChatter=pick;
    const auto& line=patrolAudio::chatter[pick];
    radioAudio.offer(line.text,false,patrolAudio::chatterScript(line),false,patrolAudio::Traffic::Chatter);
    record((std::string("Chatter / ")+line.key).c_str());
    scheduleChatter(now);
}

// Officer welfare: one status check per quiet spell on a call, one backup request per hold.
struct WelfareCheck {
    ULONGLONG lastActivity=0,deadline=0,lastTick=0;
    gps::Position lastSeen{};
    bool seen=false,pending=false,wasOpen=false;
};
static WelfareCheck welfare;
// emergencyKey is declared in radio-hotkeys.inc so the Tackle rebind can refuse it.
static unsigned emergencyHoldMs=1200;
struct EmergencyHold {
    ULONGLONG start=0;
    bool armed=false;
};
static EmergencyHold emergency;
static void updateEmergency(ULONGLONG now,bool allowed,bool down) {
    if(!allowed || state==State::Off || !unit || !emergencyKey || !emergencyHoldMs) {emergency={};return;}
    if(!down) {emergency={0,true};return;}
    if(!emergency.armed) return;
    if(!emergency.start) emergency.start=now;
    if(now-emergency.start<emergencyHoldMs) return;
    emergency={};
    // A distress request supersedes an unanswered check. Never acknowledge it as Code 4.
    welfare={};
    patrol::send(patrol::Action::RequestGround);
    inform(L"Emergency assistance requested.");
    record("Emergency / hold / patrol backup requested");
}
static void acknowledgeWelfare(ULONGLONG now) {
    welfare.pending=false;welfare.lastActivity=now;
    transmitUnit(patrolAudio::statusConfirmed);
    record("Welfare / status check answered");
}
// Any radio selection counts as activity and answers a pending check.
static void noteRadioActivity(ULONGLONG now=GetTickCount64()) {
    if(welfare.pending) acknowledgeWelfare(now);
    else if(welfare.lastActivity) welfare.lastActivity=now;
}
static void updateWelfare(ULONGLONG now,bool inWorld,gps::Position here) {
    const bool onCall=state==State::EnRoute || state==State::Scene;
    if(!unit || !onCall || !welfareHoldSeconds) {welfare={};return;}
    // Pause both timers across gaps: unfocused game, loading or a stalled tick.
    if(welfare.lastTick && now-welfare.lastTick>1500) {
        const auto gap=now-welfare.lastTick;
        welfare.lastActivity+=gap;
        if(welfare.pending) welfare.deadline+=gap;
    }
    welfare.lastTick=now;
    if(!welfare.lastActivity) welfare.lastActivity=now;
    if(!inWorld) {if(!welfare.pending) welfare.lastActivity=now;return;}
    if(!welfare.pending) {
        if(!welfare.seen || std::hypot(here.x-welfare.lastSeen.x,here.y-welfare.lastSeen.y)>4.f) {
            welfare.lastActivity=now;welfare.lastSeen=here;welfare.seen=true;
        }
        if(now-welfare.lastActivity<1000ull*60*welfareIdleMinutes) return;
        welfare.pending=true;welfare.wasOpen=opened;
        welfare.deadline=now+1000ull*welfareHoldSeconds;
        transmitUnit(patrolAudio::statusCheck);
        notice=L"Dispatch | Status check. Open the radio to answer.";
        noticeUntil=now+9000;
        record("Welfare / status check sent");
        return;
    }
    if(opened && !welfare.wasOpen) {acknowledgeWelfare(now);return;}
    welfare.wasOpen=opened;
    if(now<welfare.deadline) return;
    // No answer: one ground backup through the normal request path, then a new quiet spell.
    welfare.pending=false;welfare.lastActivity=now;welfare.lastSeen=here;
    transmitUnit(patrolAudio::statusNoAnswer);
    patrol::send(patrol::Action::RequestGround);
    record("Welfare / no answer / patrol backup requested");
}
static void resetDispatchExtras() {
    emergency={};
    welfare={};nextChatter=0;lastChatter=std::size(patrolAudio::chatter);
    radioAudio.forgetReplay();
}

static void changeDispatchSetting(int row) {
    const auto now=GetTickCount64();
    switch(row) {
        case ReplayRow:
            if(radioAudio.replay()) {positionNote=L"Replaying the last dispatch transmission.";return;}
            positionNote=radioAudio.hasReplay()?L"Dispatch audio is muted. Raise the dispatch volume.":
                L"No dispatch transmission to replay yet.";
            return;
        case FrequencyRow: {
            unsigned next=0;
            for(auto step:offerSteps) if(step>offerSeconds) {next=step;break;}
            offerSeconds=next;
            saveDispatchSetting(L"Dispatch",L"OfferIntervalSeconds",offerSeconds,"offer interval");
            if(state==State::Available) scheduleOffer(now);
            return;
        }
        case VolumeUpRow: case VolumeDownRow: {
            const unsigned current=radioAudio.dispatchVolume();
            const unsigned next=row==VolumeUpRow?(std::min)(100u,current+10):current>=10?current-10:0;
            if(!radioAudio.setDispatchVolume(next)) positionNote=L"Windows speech unavailable. Tones and voice bank only.";
            saveDispatchSetting(L"Audio",L"DispatchVolume",radioAudio.dispatchVolume(),"dispatch volume");
            return;
        }
        case ChatterRow:
            chatterLevel=Chatter((unsigned(chatterLevel)+1)%4);
            saveDispatchSetting(L"Dispatch",L"RadioChatter",unsigned(chatterLevel),"radio chatter");
            scheduleChatter(now);
            return;
        case HoldRow: {
            unsigned next=0;
            for(auto step:holdSteps) if(step>welfareHoldSeconds) {next=step;break;}
            welfareHoldSeconds=next;
            saveDispatchSetting(L"Dispatch",L"WelfareHoldSeconds",welfareHoldSeconds,"status check hold");
            welfare={};
            return;
        }
        case AutoBackupRow:
            autoBackup=!autoBackup;
            saveDispatchSetting(L"Dispatch",L"AutoBackup",autoBackup?1u:0u,"backup on serious calls");
            break;
        case OffenderRow:
            patrol::badDriverLevel=(patrol::badDriverLevel+1)%4;
            saveDispatchSetting(L"Dispatch",L"TrafficOffenders",patrol::badDriverLevel,"traffic offenders");
            return;
        case EncounterRow:
            encounters=!encounters;
            saveDispatchSetting(L"Dispatch",L"StreetEncounters",encounters?1u:0u,"street encounters");
            return;
        default: {
            const auto index=size_t(row-FirstCalloutRow);
            if(row<FirstCalloutRow || index>=std::size(calloutKeys)) return;
            const auto& entry=calloutKeys[index];
            const bool on=!dispatch().enabled(entry.first);
            dispatch().setEnabled(entry.first,on);
            saveDispatchSetting(L"Callouts",entry.second,on?1u:0u,"callout");
            if(state==State::Available) scheduleOffer(now);
            return;
        }
    }
}
