// 0.8.0 action wheel state and payload. Included by radio.cpp at file scope after gameFocused() and the
// key tables, before capture(). Radio thread only. The radio owns eligibility, cancellation keys,
// menuInput::wheelHold and opening the MDT; this layer only pins a snapshot, tracks the highlighted
// slot, paints it and sends the displayed action once on release.
#include <array>
#include <cwchar>
#include "radial-direction.hpp"

namespace actionWheel {
// Set by the radio from GetProcAddress(renderer,"FlorinidaRadial"). Null: the wheel never opens.
inline FlorinidaRadialFn draw=nullptr;
// Seams for tests; defaults are the live backend and direction helper.
inline patrol::WheelContext (*snapshot)()=patrol::wheelContext;
inline bool (*dispatch)(patrol::Action,const patrol::WheelContext&)=patrol::sendWheel;
inline void (*directionBegin)(HWND,bool)=radialDirection::begin;
inline void (*directionEnd)()=radialDirection::end;
inline int (*directionPoll)(const XINPUT_GAMEPAD&)=radialDirection::poll;
inline patrol::K9Status (*k9Snapshot)()=patrol::k9Status;
inline void (*sceneDispatch)(patrol::Action,uint64_t,Ped)=patrol::send;
inline bool (*k9Dispatch)(patrol::Action,const patrol::K9Status&)=patrol::sendK9;

enum class Kind : unsigned char { Empty, Command, Mdt, Booking, Talk };
struct Slot {
    Kind kind=Kind::Empty;
    patrol::Action action{};
    bool enabled=false;
    const wchar_t* label=L"";
    FlorinidaRadialIcon icon=FlorinidaIconNone;
    const wchar_t* target=L"";     // hub line while this slot is highlighted
};
using Slots=std::array<Slot,FlorinidaRadialSlots>;

// Fixed directions per mode, 0 north then clockwise. MDT stays at 5 and Backup at 6 everywhere.
inline Slots layout(const patrol::WheelContext& c) {
    using A=patrol::Action;
    auto command=[&](A a,const wchar_t* label,FlorinidaRadialIcon icon,const wchar_t* target) {
        return Slot{Kind::Command,a,c.can(a),label,icon,target};
    };
    const wchar_t* person=c.person.ped.valid()?L"Person in reach":L"Nobody in reach";
    // R26: Talk takes a direction that has nothing to do in that situation: Seat on foot without a prisoner, Tow while no
    // vehicle is marked, and a free one with a prisoner. The conversation is the one H opens.
    const Slot talk{Kind::Talk,A::Talk,c.can(A::Talk),L"Talk",FlorinidaIconTalk,c.can(A::Talk)?L"Person ahead":L"Face a person first"};
    Slots s{};
    if(c.mode==patrol::WheelMode::None) return s;
    s[5]=Slot{Kind::Mdt,A{},c.mdc,L"Open MDT",FlorinidaIconTablet,L"Records and reports"};
    // On foot the MDC is out of reach: its direction takes the step at hand.
    if(!c.mdc && c.job==A::SceneStep)s[5]=command(c.job,L"Next Step",FlorinidaIconTalk,L"At this scene");
    if(!c.mdc && c.job==A::ServeTicket)s[5]=command(c.job,L"Serve",FlorinidaIconTicket,L"Hand over the ticket");
    if(!c.mdc && c.job==A::Photograph)s[5]=command(c.job,L"Photo",FlorinidaIconCamera,L"Photograph the evidence");
    if(!c.mdc && c.job==A::CollectEvidence)s[5]=command(c.job,L"Collect",FlorinidaIconEvidence,L"Bag the evidence");
    if(!c.mdc && c.job==A::TakeBags)s[5]=command(c.job,L"Bags",FlorinidaIconEvidence,L"Store or take bags");
    if(!c.mdc && c.job==A::Partner)s[5]=c.partner?command(c.job,L"Dismiss Partner",FlorinidaIconPersonOut,L"Your partner leaves")
        :command(c.job,L"Call Partner",FlorinidaIconEscort,L"An officer joins you");
    s[6]=command(A::RequestGround,L"Backup",FlorinidaIconPatrolCar,L"Ground unit");
    switch(c.mode) {
        case patrol::WheelMode::Custody:
            if(c.person.mask&patrol::BookPrompt)
                s[0]={Kind::Booking,A::Book,c.can(A::Book),L"Book at Jail",FlorinidaIconCuffs,L"Review charges in MDT"};
            else if(c.can(A::AskID))s[0]=command(A::AskID,L"Request ID",FlorinidaIconIdCard,L"Prisoner");
            if(c.can(A::Talk))s[1]=talk;
            if(c.can(A::Search))s[2]=command(A::Search,L"Search",FlorinidaIconSearchPerson,L"Prisoner");
            if(c.can(A::Drag))s[3]=command(A::Drag,(c.person.mask&patrol::StopEscortPrompt)?L"Stop Escort":L"Escort",FlorinidaIconEscort,L"Prisoner");
            if(c.can(A::Seat))s[4]=command(A::Seat,(c.person.mask&patrol::TakeOutPrompt)?L"Take Out":L"Seat",FlorinidaIconSeat,L"Prisoner");
            if(c.can(A::RequestEMS))s[7]=command(A::RequestEMS,L"EMS",FlorinidaIconMedical,L"Injured person");
            break;
        case patrol::WheelMode::TrafficStop:
            s[0]=command(A::AskID,L"Request ID",FlorinidaIconIdCard,L"Driver");
            s[1]=command(A::DriverOut,L"Driver Out",FlorinidaIconPersonOut,L"Driver");
            // All eight directions are taken. Searching needs the officer on foot, so from the driver's seat its
            // direction offers the move while the stop allows one. On foot it is always Search Vehicle.
            s[2]=c.inCar && c.slot(A::FindNewSpot)>=0
                ?command(A::FindNewSpot,L"Find a new spot",FlorinidaIconNewSpot,L"Move the stopped vehicle")
                :command(A::SearchVehicle,L"Search Vehicle",FlorinidaIconSearchVehicle,L"Stopped vehicle");
            s[3]=c.tow.valid()?command(A::Tow,L"Tow Truck",FlorinidaIconTowHook,L"Marked vehicle"):talk;
            s[4]=command(A::EndTrafficStop,L"End Stop",FlorinidaIconEndStop,L"Release the driver");
            s[7]=command(A::RadioPlate,L"Run Plate",FlorinidaIconPlate,L"Vehicle plate");
            break;
        case patrol::WheelMode::OnFoot:
            s[0]=command(A::AskID,L"Request ID",FlorinidaIconIdCard,L"Person ahead");
            // Cuff replaces Freeze only when the backend says this person is frozen and cuffable.
            s[1]=c.can(A::Cuff)?command(A::Cuff,L"Cuff",FlorinidaIconCuffs,L"Frozen subject")
                               :command(A::Freeze,L"Freeze",FlorinidaIconFreeze,person);
            s[2]=command(A::Search,L"Search",FlorinidaIconSearchPerson,person);
            s[3]=command(A::Drag,(c.person.mask&patrol::StopEscortPrompt)?L"Stop Escort":L"Escort",FlorinidaIconEscort,person);
            s[4]=c.can(A::Seat)?command(A::Seat,L"Seat",FlorinidaIconSeat,person):talk;
            s[7]=command(A::RequestEMS,L"EMS",FlorinidaIconMedical,L"Injured person");
            break;
        case patrol::WheelMode::Driving:
            s[0]=command(A::TrafficStop,L"Pull Over",FlorinidaIconPullOver,L"Vehicle ahead");
            s[1]=command(A::ToggleRadar,L"Radar",FlorinidaIconRadar,L"Radar and plate reader");
            s[4]=command(A::LockRadar,L"Lock Speed",FlorinidaIconLock,L"Fastest car, or release");
            s[2]=command(A::RequestAir,L"Air Support",FlorinidaIconHelicopter,L"Air unit");
            s[7]=command(A::RadioPlate,L"Run Plate",FlorinidaIconPlate,L"Vehicle ahead");
            break;
        case patrol::WheelMode::Pursuit:
            s[0]=command(A::Roadblock,L"Roadblock",FlorinidaIconRoadblock,L"Suspect vehicle");
            s[2]=command(A::RequestAir,L"Air Support",FlorinidaIconHelicopter,L"Air unit");
            break;
        default: return Slots{};
    }
    return s;
}

inline const wchar_t* contextLabel(patrol::WheelMode m) {
    switch(m) {
        case patrol::WheelMode::TrafficStop: return L"Traffic stop";
        case patrol::WheelMode::OnFoot: return L"On foot";
        case patrol::WheelMode::Custody: return L"Custody";
        case patrol::WheelMode::Driving: return L"Patrol";
        case patrol::WheelMode::Pursuit: return L"Pursuit";
        default: return L"";
    }
}

inline FlorinidaRadialPayload compose(const patrol::WheelContext& c,const Slots& s,int highlight,bool pad) {
    FlorinidaRadialPayload p{};
    p.version=FlorinidaRadialVersion;
    p.size=static_cast<uint32_t>(sizeof(p));
    p.selected=highlight;
    p.flags=pad?FlorinidaRadialController:0u;
    wcsncpy_s(p.context,contextLabel(c.mode),_TRUNCATE);
    if(highlight<0) {
        wcsncpy_s(p.title,L"Choose an action",_TRUNCATE);
        const wchar_t* hub=c.mode==patrol::WheelMode::Custody?((c.person.mask&patrol::BookPrompt)?L"Jail intake":L"Prisoner"):
                           c.mode==patrol::WheelMode::TrafficStop?L"Stopped vehicle":
                           c.mode==patrol::WheelMode::Pursuit?L"Suspect vehicle":
                           c.mode==patrol::WheelMode::OnFoot && c.person.ped.valid()?L"Person in reach":L"";
        wcsncpy_s(p.target,hub,_TRUNCATE);
    } else { // empty title: the renderer shows the highlighted label
        const Slot& h=s[static_cast<size_t>(highlight)];
        wcsncpy_s(p.target,h.enabled?h.target:L"Not available now",_TRUNCATE);
    }
    for(size_t i=0;i<s.size();++i) {
        p.slots[i].icon=s[i].icon;
        p.slots[i].flags=s[i].enabled?FlorinidaRadialEnabled:0u;
        wcsncpy_s(p.slots[i].label,s[i].label,_TRUNCATE);
    }
    return p;
}

// K9 page: the same eight directions, north Spawn or Recall. Lethal Attack is radio-only, never here.
inline Slots k9Layout(const patrol::K9Status& k) {
    using A=patrol::Action;
    auto command=[](A a,bool ok,const wchar_t* label,FlorinidaRadialIcon icon,const wchar_t* target) {
        return Slot{Kind::Command,a,ok,label,icon,target};
    };
    const bool onShift=k.generation!=0, dog=onShift && k.dog.valid(), aim=dog && k.target.valid(), loose=dog && !k.riding;
    const wchar_t* suspect=aim?L"Aimed suspect":dog?L"Aim at a suspect first":L"No K9 deployed";
    const wchar_t* order=!dog?L"No K9 deployed":k.riding?L"K9 is in the car":L"K9 at your side";
    Slots s{};
    s[0]=dog?command(A::K9Recall,true,L"Recall K9",FlorinidaIconDog,L"Call the dog to heel")
            :command(A::K9Spawn,onShift && k.onFoot,L"Spawn K9",FlorinidaIconDog,k.onFoot?L"Flat ground nearby":L"Step out on foot first");
    s[1]=dog?command(A::K9Track,aim,L"Track",FlorinidaIconPaw,suspect)
            :command(A::K9Adopt,onShift && k.adopt.valid(),L"Adopt K9",FlorinidaIconDog,k.adopt.valid()?L"Dog in front of you":L"Aim at a police dog");
    s[2]=command(A::K9Tackle,aim,L"Tackle",FlorinidaIconDogLeap,suspect);
    s[3]=command(A::K9Contain,aim,L"Contain",FlorinidaIconFreeze,suspect);
    s[4]=k.riding?command(A::K9Exit,dog,L"Exit Car",FlorinidaIconPatrolCar,L"Stop before the dog exits")
                 :command(A::K9Enter,dog,L"Enter Car",FlorinidaIconPatrolCar,dog?L"Board the patrol car":order);
    s[5]=command(A::K9Lie,loose,L"Lie Down",FlorinidaIconDogLie,order);
    s[6]=command(A::K9Stay,loose,L"Stay",FlorinidaIconDogStay,order);
    s[7]=command(A::K9Sit,loose,L"Sit",FlorinidaIconDogSit,order);
    return s;
}
// Scene page: tools that need no aimed target. Each handler checks reach itself and says what is missing.
inline Slots sceneLayout(const patrol::WheelContext& c) {
    using A=patrol::Action;
    const bool out=c.mode!=patrol::WheelMode::Driving && !c.inCar;
    auto command=[&](A a,const wchar_t* label,FlorinidaRadialIcon icon,const wchar_t* target) {
        return Slot{Kind::Command,a,out,label,icon,out?target:L"Step out on foot first"};
    };
    return {command(A::PlaceCone,L"Place Cone",FlorinidaIconRoadblock,L"In front of you"),
        command(A::PlaceBarrier,L"Place Barrier",FlorinidaIconRoadblock,L"In front of you"),
        command(A::SearchVehicle,L"Search Vehicle",FlorinidaIconSearchVehicle,L"Cabin, or trunk from behind"),
        command(A::BreathTest,L"Breath Test",FlorinidaIconTalk,L"The driver you stopped"),
        command(A::ClearSceneProps,L"Remove Cones",FlorinidaIconEndStop,L"All cones and barriers"),
        command(A::TakeBags,L"Bags",FlorinidaIconEvidence,L"From your patrol car's trunk"),
        command(A::CollectEvidence,L"Collect",FlorinidaIconEvidence,L"Bag the evidence"),
        command(A::Photograph,L"Photo",FlorinidaIconCamera,L"Photograph the evidence")};
}
inline FlorinidaRadialPayload composeScene(const Slots& s,int highlight,bool pad) {
    auto p=compose({},s,highlight,pad);
    wcsncpy_s(p.context,L"Scene",_TRUNCATE);
    if(highlight<0)wcsncpy_s(p.target,L"Scene tools",_TRUNCATE);
    else wcsncpy_s(p.target,s[static_cast<size_t>(highlight)].target,_TRUNCATE);
    return p;
}
inline FlorinidaRadialPayload composeK9(const patrol::K9Status& k,const Slots& s,int highlight,bool pad) {
    FlorinidaRadialPayload p{};
    p.version=FlorinidaRadialVersion;
    p.size=static_cast<uint32_t>(sizeof(p));
    p.selected=highlight;
    p.flags=pad?FlorinidaRadialController:0u;
    wcsncpy_s(p.context,L"K9",_TRUNCATE);
    if(highlight<0) {
        wcsncpy_s(p.title,L"Choose a K9 command",_TRUNCATE);
        wcsncpy_s(p.target,!k.text.empty()?k.text.c_str():k.generation && k.dog.valid()?L"K9 ready":L"No K9 deployed",_TRUNCATE);
    } else {
        const Slot& h=s[static_cast<size_t>(highlight)];
        wcsncpy_s(p.target,h.enabled?h.target:h.target[0]?h.target:L"Not available now",_TRUNCATE);
    }
    for(size_t i=0;i<s.size();++i) {
        p.slots[i].icon=s[i].icon;
        p.slots[i].flags=s[i].enabled?FlorinidaRadialEnabled:0u;
        wcsncpy_s(p.slots[i].label,s[i].label,_TRUNCATE);
    }
    return p;
}
// The page switch: K (J when K opens the wheel) on the keyboard, A on the pad unless the opener uses it.
inline UINT k9Key(UINT opener) { return opener=='K'?'J':'K'; }
inline UINT k9Button(UINT opener) {
    for(UINT b:{UINT(XINPUT_GAMEPAD_A),UINT(XINPUT_GAMEPAD_Y),UINT(XINPUT_GAMEPAD_X)}) if(!(opener&b)) return b;
    return 0;
}
inline const wchar_t* k9KeyLabel(UINT vk) { return vk=='J'?L"J":L"K"; }
inline const wchar_t* k9ButtonLabel(UINT b) {
    return b==UINT(XINPUT_GAMEPAD_A)?L"A":b==UINT(XINPUT_GAMEPAD_Y)?L"Y":b==UINT(XINPUT_GAMEPAD_X)?L"X":nullptr;
}

// Open-wheel state, pinned from begin() until close.
enum class WheelPage : unsigned char { Main, K9, Scene };
inline bool isOpen=false, padMode=false, visible=false;
inline WheelPage wheelPage=WheelPage::Main;
inline patrol::WheelContext shown{};
inline patrol::K9Status k9Shown{};     // pinned at open, so the aim from before the wheel is kept
inline Slots slots{};
inline int selected=-1, painted=-1;   // painted: the highlight the player last saw
inline HWND window=nullptr;
inline const wchar_t* switchHint=nullptr; // set by the input layer before begin(); null: no K9 page

inline bool active() { return isOpen; }
inline const wchar_t* nextName() { return wheelPage==WheelPage::Main?L"K9":wheelPage==WheelPage::K9?L"SCENE":L"MAIN"; }
inline bool controller() { return isOpen && padMode; }
inline bool k9() { return isOpen && wheelPage==WheelPage::K9; }
inline void cancel() {
    if(isOpen) directionEnd();
    isOpen=padMode=visible=false; wheelPage=WheelPage::Main;
    shown={}; k9Shown={}; slots={}; selected=painted=-1; window=nullptr;
}
// False (nothing opened) without a renderer export or with nothing to show for this mode.
inline bool begin(HWND game,bool pad) {
    cancel();
    if(!draw) return false;
    const patrol::WheelContext c=snapshot();
    if(c.mode==patrol::WheelMode::None || !c.generation) return false;
    shown=c; k9Shown=k9Snapshot(); slots=layout(c); padMode=pad; isOpen=true; window=game;
    directionBegin(game,pad);
    return true;
}
// Context page, K9, Scene, and round again; the highlight and aim start over.
inline bool nextPage() {
    if(!isOpen || !switchHint) return false;
    wheelPage=wheelPage==WheelPage::Main?WheelPage::K9:wheelPage==WheelPage::K9?WheelPage::Scene:WheelPage::Main;
    slots=wheelPage==WheelPage::K9?k9Layout(k9Shown):wheelPage==WheelPage::Scene?sceneLayout(shown):layout(shown);
    selected=painted=-1;
    directionEnd(); directionBegin(window,padMode);
    return true;
}
inline void update(const XINPUT_GAMEPAD& pad) {
    if(!isOpen) return;
    const int d=directionPoll(pad);
    selected=d>=0 && d<static_cast<int>(slots.size()) && slots[static_cast<size_t>(d)].kind!=Kind::Empty?d:-1;
}
// Call between the HUD draw and publish. A missing or refusing renderer closes the wheel.
inline bool paint() {
    if(!isOpen) return false;
    FlorinidaRadialPayload p=wheelPage==WheelPage::K9?composeK9(k9Shown,slots,selected,padMode):
        wheelPage==WheelPage::Scene?composeScene(slots,selected,padMode):compose(shown,slots,selected,padMode);
    wchar_t footer[128];wcscpy_s(footer,p.footer); // translated names are longer than the payload's 48
    if(switchHint) _snwprintf_s(footer,_TRUNCATE,L"Release to select   %ls %ls   %ls to cancel",switchHint,
        wheelPage==WheelPage::Main?L"K9":language::tr(wheelPage==WheelPage::K9?L"Scene":L"Back").c_str(),padMode?L"B":L"Esc");
    wcsncpy_s(p.footer,footer,_TRUNCATE);
    auto local=[](auto& text,const wchar_t* from){
        auto t=language::tr(from);
        for(size_t gap;t.size()>=std::size(text) && (gap=t.find(L"   "))!=std::wstring::npos;)t.erase(gap,1);
        if(t.size()>=std::size(text))t=t.substr(0,std::size(text)-2)+L"\u2026"; // before the order changes, or Arabic loses its first words
        wcsncpy_s(text,language::visual(t).c_str(),_TRUNCATE);
    };
    if(language::selected){local(p.context,p.context);CharUpperW(p.context); // the renderer only knows A to Z
        local(p.title,p.title);local(p.target,p.target);local(p.footer,footer);for(auto& slot:p.slots)local(slot.label,slot.label);}
    if(!draw || !draw(&p)) { cancel(); return false; }
    visible=true; painted=selected;
    return true;
}
// Closes the wheel and acts on the highlight last painted. True only when the radio must open the MDT.
// refused: why an available pick was dropped here. A dispatched command's refusal is in patrol::result().
inline bool release(Ped* booking=nullptr,const wchar_t** refused=nullptr,patrol::FieldHint* talk=nullptr) {
    if(booking)*booking={};
    if(talk)*talk={};
    if(refused)*refused=nullptr;
    auto refuse=[&](const wchar_t* why) { if(refused)*refused=why; return false; };
    if(!isOpen) return false;
    const bool seen=visible;
    const Slot pick=painted>=0?slots[static_cast<size_t>(painted)]:Slot{};
    const patrol::WheelContext pinned=shown;
    const patrol::K9Status dog=k9Shown;
    const WheelPage from=wheelPage;
    cancel(); // closed before acting, so a re-entrant release cannot act twice
    if(!seen || !pick.enabled) return false;
    if(from==WheelPage::Scene) {sceneDispatch(pick.action,0,{});return false;}
    if(from==WheelPage::K9) {
        // Stale shift, serial or dog: nothing sent. sendK9 rechecks the pinned target or adoptee itself.
        if(pick.kind!=Kind::Command) return false;
        const patrol::K9Status live=k9Snapshot();
        if(live.generation!=dog.generation || live.serial!=dog.serial || live.dog!=dog.dog)
            return refuse(L"K9 changed. Check the K9 status and try again.");
        k9Dispatch(pick.action,dog);
        return false;
    }
    if(pick.kind==Kind::Booking) {
        const auto live=snapshot();
        if(live.generation!=pinned.generation || live.mode!=patrol::WheelMode::Custody ||
           live.person.ped!=pinned.person.ped || !(live.person.mask&patrol::BookPrompt))
            return refuse(L"Booking target changed. Select the prisoner and open the wheel again.");
        // Same prisoner, still at intake: only a running patrol action holds Book back.
        if(!live.can(patrol::Action::Book)) return refuse(L"Finish the current patrol action first.");
        if(booking) *booking=pinned.person.ped;
        return false;
    }
    if(pick.kind==Kind::Talk) {
        // The same person, still willing: the radio then opens the conversation as H does.
        const auto live=snapshot();
        if(live.generation!=pinned.generation || !live.can(patrol::Action::Talk) || live.talk.ped!=pinned.talk.ped)
            return refuse(L"That person moved away. Face them and open the wheel again.");
        if(talk) *talk=pinned.talk;
        return false;
    }
    if(pick.kind==Kind::Mdt) {
        const patrol::WheelContext live=snapshot();
        if(live.generation==pinned.generation && patrol::sameWheel(live,pinned)) return true;
        return refuse(L"Situation changed. Open the wheel again.");
    }
    if(pick.kind==Kind::Command) dispatch(pick.action,pinned); // refusal reason is in patrol::result()
    return false;
}
} // namespace actionWheel
