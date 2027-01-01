#include <windows.h>
#include <cstdio>
#include <stdexcept>
#include <utility>
#include <vector>
#include "../patrol.hpp"

// Capture the script-fiber boundary for radio-routing checks. All other input
// tests continue through the normal patrol sender and conversation reader.
namespace patrol {
struct SentRadioAction {Action action;uint64_t key;Ped target;};
static std::optional<SentRadioAction> capturedAction;
static std::optional<Conversation> simulatedReply;
static bool captureActions=false;
static FieldHint focusForTest;
static FieldHint mockTalkFocus(){return focusForTest;}
static FieldHint nativeTalkForTest; // one native Talk row completion, taken like the script's hand-off
static FieldHint mockTakeNativeTalk(){return std::exchange(nativeTalkForTest,FieldHint{});}
// K9 seam: with k9Capture the radio sees k9ForTest and every sendK9 is recorded instead of queued.
static bool k9Capture=false,k9Accept=true;
static K9Status k9ForTest;
static std::vector<std::pair<Action,K9Status>> k9Sent;
static K9Status mockK9Status(){return k9Capture?k9ForTest:k9Status();}
static bool mockSendK9(Action action,const K9Status& shown){
    if(!k9Capture) return sendK9(action,shown);
    k9Sent.emplace_back(action,shown);
    return k9Accept;
}
static bool radarSeat=false;
static bool testRadarSeat(){return radarSeat;}
static bool simulatedDriver=false;
static bool testIssuedDriver(){return simulatedDriver;}
static bool roadsWorkForTest=false; // the route planner: what it was asked, and its answer
static std::vector<gps::Position> askedRoads;
static std::optional<std::vector<float>> roadsForTest;
static int routeForTest=-1;
static bool testSurveyRoads(gps::Position,std::vector<gps::Position> to){if(roadsWorkForTest)askedRoads=std::move(to);return roadsWorkForTest;}
static std::optional<std::vector<float>> testTakeRoads(){return std::exchange(roadsForTest,std::nullopt);}
static int testShownRoute(){return routeForTest;}
static bool simulatedRide=false; // a prisoner in the car beside the officer
static bool testPrisonerRiding(){return simulatedRide;}
static bool simulatedOnFoot=true; // the script tick's on-foot gate
static bool testPlayerOnFoot(){return simulatedOnFoot;}
static bool simulatedReady=false; // the script tick's on-foot duty-outfit gate for the ready stance
static bool testReadyStance(){return simulatedReady;}
static void sendFromRadio(Action action,uint64_t key=0,Ped target={}) {
    if(captureActions) capturedAction=SentRadioAction{action,key,target};
    else send(action,key,target);
}
static Conversation readRadioConversation() {
    return simulatedReply?*simulatedReply:conversation();
}
static std::optional<bool> bookingForTest; // one confirmed intake, taken like the script's hand-off
static std::optional<bool> mockTakeBooking(){
    return bookingForTest?std::exchange(bookingForTest,std::nullopt):takeBooking();
}
static std::optional<IncidentStatus> statusForTest;
static IncidentStatus testIncidentStatus(const char* id){return statusForTest?*statusForTest:incidentStatus(id);}
static unsigned lastHandheld=99;
static void captureHandheld(unsigned wanted){lastHandheld=wanted;setHandheld(wanted);}
static bool lastMdc=false;
static bool simulatedMdcSeat=true;
static bool testMdcInReach(){return simulatedMdcSeat;}
static std::optional<TicketOrder> printedOrder;
static std::wstring mockPrintTicket(TicketOrder order){printedOrder=order;return {};}
static void captureMdc(bool open){lastMdc=open;wantMdc(open);}
static unsigned lastSirenKeys=0;static bool lastSirenBlocked=false;
static void captureSirenKeys(unsigned held,bool blocked){lastSirenKeys=held;lastSirenBlocked=blocked;sirenKeys(held,blocked);}
}

// Drive the radio callbacks with foreground focus and physical keys initially up.
// No desktop input, game session or controller is needed for this regression check.
static HWND testForeground() { return reinterpret_cast<HWND>(1); }
static bool testElsewhere=false; // another program's window is in front
static DWORD testWindowPid(HWND,DWORD* pid) { *pid=testElsewhere?0:GetCurrentProcessId(); return 1; }
static bool testMinimized=false; // the game loses focus while set
static BOOL testIconic(HWND) { return testMinimized?TRUE:FALSE; }
static int heldPhysical=0; // a key physically held for polling tests
static SHORT testPhysicalKey(int key) { return key && key==heldPhysical?SHORT(-32768):SHORT(0); }
static RECT testClient{0,0,2560,1440};
static BOOL testClientRect(HWND,RECT* rect){*rect=testClient;return TRUE;}
namespace gps {
static std::optional<Position> stationRequest;
static std::optional<Position> positionForTest;
static bool testPlayerPosition(Position& out,std::optional<float>* heading=nullptr) {
    if(!positionForTest) return playerPosition(out,heading);
    out=*positionForTest;return true;
}
static Result requestFromRadio(HWND window,Point destination,Action action,float z=0) {
    if(action==Action::ToCoords) stationRequest=Position{destination.x,destination.y,z};
    return request(window,destination,action,z);
}
}
#define GetClientRect testClientRect
#define GetForegroundWindow testForeground
#define GetWindowThreadProcessId testWindowPid
#define IsIconic testIconic
#define GetAsyncKeyState testPhysicalKey
#define send sendFromRadio
#define conversation readRadioConversation
#define request requestFromRadio
#define playerPosition testPlayerPosition
#define canToggleRadar testRadarSeat
#define issuedDriver testIssuedDriver
#define prisonerRiding testPrisonerRiding
#define surveyRoads testSurveyRoads
#define takeRoads testTakeRoads
#define shownRoute testShownRoute
#define playerOnFoot testPlayerOnFoot
#define readyStanceAvailable testReadyStance
#define talkFocus mockTalkFocus
#define takeNativeTalk mockTakeNativeTalk
#define setHandheld captureHandheld
#define wantMdc captureMdc
#define sirenKeys captureSirenKeys
#define mdcInReach testMdcInReach
#define printTicket mockPrintTicket
#define k9Status mockK9Status
#define sendK9 mockSendK9
#define takeBooking mockTakeBooking
#define incidentStatus testIncidentStatus
#include "../radio.cpp"
#undef takeBooking
#undef incidentStatus
#undef setHandheld
#undef wantMdc
#undef sirenKeys
#undef mdcInReach
#undef printTicket
#undef sendK9
#undef k9Status
#undef takeNativeTalk
#undef talkFocus
#undef canToggleRadar
#undef issuedDriver
#undef prisonerRiding
#undef playerOnFoot
#undef readyStanceAvailable
#undef request
#undef conversation
#undef send

static void requireAt(bool ok,int line) {
    if (!ok) throw std::runtime_error("unexpected radio input disposition at line "+std::to_string(line));
}
#define require(...) requireAt((__VA_ARGS__),__LINE__)
static void selectStationTeleport() {
    const auto& rows=choices(state);
    auto row=std::find_if(rows.begin(),rows.end(),[](const Choice& c){return c.tool==Tool::Station;});
    require(row!=rows.end() && std::wstring_view(row->label)==L"Teleport to Station");
    selected=static_cast<size_t>(row-rows.begin());
    activate();
}
#include "license.inc"

static std::vector<std::wstring> drawn;
static float minX,minY,maxX,maxY;
static unsigned photoRequests=0;
static void captureBounds(float x,float y,float w,float h) {
    minX=(std::min)(minX,x); minY=(std::min)(minY,y);
    maxX=(std::max)(maxX,x+w); maxY=(std::max)(maxY,y+h);
}
static HudApi captureHud{
    [](float x,float y,float w,float h,uint32_t){
        captureBounds(x,y,w,h);
    },
    [](const wchar_t* value,float,float,float,uint32_t,int,int){drawn.emplace_back(value);},
    []{},[]{},captureBounds,captureBounds,
    [](uint64_t,float x,float y,float w,float h,float,float,float,float){++photoRequests;captureBounds(x,y,w,h);},
    captureBounds
};
static void expectRow(const wchar_t* label) {
    hud=&captureHud;
    drawn.clear();
    paintMenu(testForeground());
    hud=nullptr;
    if(std::find(drawn.begin(),drawn.end(),label)!=drawn.end())return;
    // Name the missing label and show everything drawn (rows, detail, footer); non-ASCII as '?'.
    auto narrow=[](const std::wstring& s){std::string out;for(wchar_t c:s)out+=c>0&&c<128?char(c):'?';return out;};
    std::string message="expectRow: label not drawn: ["+narrow(label)+"] menu "+std::to_string(int(menu))+
        " selected "+std::to_string(selected)+" of "+std::to_string(choices(state).size())+"; drawn:";
    for(const auto& text:drawn)message+=" ["+narrow(text)+"]";
    throw std::runtime_error(message);
}
#include "radio-requests.inc"
#include "lighting-menu.inc"
#include "dispatch-settings.inc"
#include "radio-hotkeys.inc"
#include "controller-bindings.inc"
#include "radial-direction.inc"
#include "radio-radial.inc"
#include "k9-wheel.inc"
#include "radial-input.inc"
#include "k9-radio.inc"
#include "field-cards.inc"
#include "street-radio.inc"
#include "mdt-catalog.inc"
static void exerciseHandheld() {
    // The radio publishes only its real open state; the script tick owns props.
    const auto savedMenu=menu;const auto savedState=state;const bool savedOpen=opened;
    state=State::Available;phoneRequested=false;
    opened=false;tick();require(patrol::lastHandheld==0);
    opened=true;menu=Page::Radio;tick();require(patrol::lastHandheld==1);
    menu=Page::Lighting;tick();require(patrol::lastHandheld==1);
    menu=Page::MDT;tick();require(patrol::lastHandheld==2);
    menu=Page::Radio;tick();require(patrol::lastHandheld==1);
    phoneRequested=true;tick();require(patrol::lastHandheld==0);phoneRequested=false;
    state=State::Off;tick();require(patrol::lastHandheld==0);state=State::Available;
    closeRadio();releaseHold();tick();require(patrol::lastHandheld==0);
    // Real open path: toggle() acquires page->open=1 and ownsHold (live 0.7 Test #1 had no gear).
    require(page!=nullptr && !ownsHold && InterlockedCompareExchange(&page->open,0,0)==0);
    toggle(Page::Radio);require(opened && ownsHold && InterlockedCompareExchange(&page->open,0,0)==1);
    tick();require(patrol::lastHandheld==1);
    changePage(Page::MDT);tick();require(patrol::lastHandheld==2 && patrol::lastMdc);
    testMinimized=true;tick();require(!patrol::lastMdc && !opened); // alt-tab gives the camera back
    testMinimized=false;tick();toggle(Page::MDT);tick();require(patrol::lastHandheld==2 && patrol::lastMdc);
    closeRadio();tick();tick();require(patrol::lastHandheld==0 && !ownsHold && InterlockedCompareExchange(&page->open,0,0)==0);
    toggle(Page::MDT);tick();require(ownsHold && patrol::lastHandheld==2);
    // Out of the car: the records close, the page and its key refuse, and a handed-over license stays.
    changePage(Page::MDT);patrol::simulatedMdcSeat=false;tick();require(!opened);
    toggle(Page::Radio);changePage(Page::MDT);require(menu==Page::Radio && positionNote==mdcElsewhere);
    menu=Page::MDT;terminal::pages={{terminal::Screen::PresentedLicense,{}}};tick();require(opened && menu==Page::MDT);
    patrol::simulatedMdcSeat=true;menu=Page::Radio;changePage(Page::MDT);
    closeRadio();tick();tick();require(patrol::lastHandheld==0 && !ownsHold);
    // Another trainer menu owning the page: our toggle is refused and no prop is requested.
    InterlockedExchange(&page->open,1);toggle(Page::Radio);require(!opened && !ownsHold);
    tick();require(patrol::lastHandheld==0);
    opened=true;menu=Page::Radio;tick();require(patrol::lastHandheld==0); // stale flag without our hold
    opened=false;InterlockedExchange(&page->open,0);tick();
    menu=savedMenu;state=savedState;opened=savedOpen;
    puts("Handheld prop request follows the real radio and MDT open state, phone and off-duty.");
}
static void exerciseTerminal() {
    // Use the shipped radio/input paths against an isolated in-memory database.
    terminal::db.open(L":memory:");
    menu=Page::Radio; state=State::Available; opened=true; gpsStatus=gps::Result::Idle;
    auto pick=[](const wchar_t* label) {
        const auto& options=choices(state);
        auto it=std::find_if(options.begin(),options.end(),[&](const Choice& c){return std::wstring_view(c.label)==label;});
        require(it!=options.end()); selected=static_cast<size_t>(it-options.begin()); activate();
    };
    pick(L"Mobile data terminal");
    expectRow(L"KEY LENTO POLICE");
    require(terminal::key(VK_TAB) && terminal::screen()==terminal::Screen::Name);
    require(terminal::key(VK_TAB) && terminal::screen()==terminal::Screen::Plate);
    pick(L"Run plate of vehicle ahead"); terminal::receivePlate({L"KLP 123",L"Vapid",L"Lowline",L"White"});
    require(radioTraffic.front().find(L"Plate KLP123.")!=std::wstring::npos);
    const auto transmission=radioTraffic.front();
    const auto firstPlate=terminal::plateDetails;
    for(const auto& field:firstPlate) expectRow(field.first.c_str());
    require(firstPlate.size()==8 && firstPlate[5].second==L"Lowline" && firstPlate[6].second==L"White" && !firstPlate.back().second.empty());
    pick(L"View registered owner");pick(L"Owned  KLP123  White Vapid Lowline");
    require(terminal::plateDetails==firstPlate && terminal::back() && terminal::back() && terminal::plateDetails==firstPlate);
    require(radioTraffic.front()==transmission);
    terminal::db.query("UPDATE registrations SET status='Suspended',insurance='Coverage lapsed',tags='Expired',bolo='Active bulletin'");
    terminal::receivePlate({L"KLP123",L"",L"",L"",true,true});
    const auto warning=radioTraffic.front();
    for(auto text:{L"reported stolen",L"Active bulletin",L"Tags expired",L"Registration suspended",L"Insurance lapsed"})
        require(warning.find(text)!=std::wstring::npos);
    require(warning.find(L"clear")==std::wstring::npos);
    terminal::db.query("UPDATE registrations SET status='Active',insurance='Insured',tags='Current',bolo='No active bulletin'");
    terminal::receivePlate({L"KLP123",L"",L"",L"",true});
    require(radioTraffic.front().find(L"Plate comes back clear.")!=std::wstring::npos);
    require(terminal::screen()==terminal::Screen::Registration && terminal::plate==L"KLP123");
    terminal::db.query("DELETE FROM registrations"); terminal::db.query("DELETE FROM plates"); terminal::db.query("DELETE FROM people");
    changePage(Page::MDT);
    pick(L"Run stopped subject ID"); require(positionNote.find(L"Stop or cuff")!=positionNote.npos);
    pick(L"Run a plate"); pick(L"Run entered plate"); require(positionNote.find(L"1 to 12")!=positionNote.npos);
    pick(L"On-screen keyboard"); pick(L"ABCDEF"); pick(L"A"); pick(L"Done");
    for(UINT k:{UINT('B'),UINT(VK_SPACE),UINT('1'),UINT('2')}) {require(editKey(k,true));require(editKey(k,false));}
    pick(L"Run entered plate"); require(terminal::plate==L"AB12");
    require(radioTraffic.front().find(L"Plate AB12.")!=std::wstring::npos);
    pick(L"View registered owner"); auto owner=terminal::person;
    // A registered owner is not the stopped driver: only a parked car's ticket can be written from here.
    pick(L"Issue a ticket"); pick(L"Speeding"); pick(L"Speeding 10-19 mph over  $150"); pick(L"Print");
    require(positionNote.find(L"not the person you stopped")!=positionNote.npos);
    require(terminal::back() && terminal::back()); pick(L"Parking"); pick(L"Blocking traffic  $100"); pick(L"Print");
    expectRow(L"Refresh case status");
    require(terminal::summary.find(L"Fine issued")!=std::wstring::npos);
    require(terminal::back()); require(terminal::screen()==terminal::Screen::Person);
    terminal::db.query("UPDATE cases SET verdict='Pending'");
    pick(L"File a criminal charge"); pick(L"Vehicle theft"); pick(L"Confirm and schedule hearing");
    auto cases=terminal::db.query("SELECT due,plate FROM cases ORDER BY id");
    require(cases.size()==2 && cases[0][1]==L"AB12");
    terminal::db.query("UPDATE cases SET threshold=CASE id WHEN 1 THEN 100 ELSE 0 END");
    terminal::db.resolve(std::stoll(cases[0][0])-1);
    require(terminal::db.query("SELECT id FROM cases WHERE verdict='Pending'").size()==2);
    terminal::db.resolve(std::stoll(cases[1][0]));
    terminal::db.query("UPDATE cases SET threshold=0"); terminal::db.resolve(std::stoll(cases[1][0])+86400);
    auto results=terminal::db.query("SELECT verdict FROM cases ORDER BY id");
    require(results[0][0]==L"Guilty" && results[1][0]==L"Not guilty");
    changePage(Page::MDT); pick(L"Search names"); terminal::input=owner; pick(L"Search by name or ID");
    require(terminal::items.size()==1); activate(); pick(L"View case history");
    require(terminal::items.size()==2); activate(); require(terminal::summary.find(L"Not guilty")!=std::wstring::npos);
    changePage(Page::MDT); pick(L"Run a plate"); pick(L"AB12"); pick(L"View registered owner");
    require(terminal::person==owner && terminal::db.query("SELECT id FROM people").size()==1);
    changePage(Page::MDT); pick(L"Court docket"); require(terminal::items.size()==2);
    terminal::booking={std::stoll(owner),0,5};
    terminal::bookingName=L"Selected subject #"+owner;
    terminal::bookingTarget={};
    terminal::pages={{terminal::Screen::Booking,{}}}; terminal::refresh();
    require(!terminal::atSectionHome());
    pick(L"Continue to review"); require(positionNote==L"Select at least one charge.");
    pick(L"[ ] Assault"); pick(L"[x] Assault"); pick(L"[ ] Armed robbery"); pick(L"[ ] Assault");
    terminal::db.addEvidence({L"t-gun",owner,evidence::Gun,L"pistol",L"on the person",L"KLPD",true},900);
    pick(L"Continue to review");
    require(terminal::plateDetails.size()==2 && terminal::plateDetails[0].second.find(L"Fair")==0 && terminal::plateDetails[1].second.find(L"Weak")==0);
    pick(L"Confirm jail booking"); require(!positionNote.empty() && terminal::screen()==terminal::Screen::BookingReview);
    require(terminal::back() && !terminal::back());
    require(terminal::db.query("SELECT id FROM cases").size()==2);
    terminal::db.query("CREATE TEMP TRIGGER reject_assault BEFORE INSERT ON cases WHEN NEW.offense='Assault' BEGIN SELECT RAISE(ABORT,'test failure'); END");
    bool rolledBack=false;
    try {terminal::db.fileBooking(owner,terminal::booking.charges,1u<<6,1000,5);}
    catch(const std::exception&) {rolledBack=true;}
    require(rolledBack && terminal::db.query("SELECT id FROM cases").size()==2);
    terminal::db.query("DROP TRIGGER reject_assault");
    terminal::db.query("DROP TRIGGER IF EXISTS reject_assault");
    terminal::db.fileBooking(owner,terminal::booking.charges,1u<<6,1001,5);
    const auto attached=terminal::db.query("SELECT offense,evidence FROM cases WHERE filed=1001 ORDER BY id");
    require(attached==mdt::Rows{{L"Armed robbery",L"officer's report, a gun"},{L"Assault",L"officer's report, officer saw it"}});
    // That gun belongs to this arrest. The next one needs its own.
    require(terminal::db.proofFor(owner,5,0).bagged==0);
    // Nothing from an unlawful search counts, its photo included.
    terminal::db.addEvidence({L"t-drugs",owner,evidence::Drugs,L"bag",L"in the cabin",L"KLPD",true,true,false},1100);
    const auto tainted=terminal::db.proofFor(owner,27,0);
    require(!tainted.bagged && !tainted.photo && tainted.barred==evidence::bit(evidence::Drugs));
    terminal::db.query("DELETE FROM evidence WHERE token='t-drugs'");
    exerciseCatalog(owner,pick);
    menu=Page::Radio; opened=false;

    wchar_t temp[MAX_PATH],path[MAX_PATH];
    require(GetTempPathW(MAX_PATH,temp) && GetTempFileNameW(temp,L"frt",0,path));
    {
        mdt::Database first,second; first.open(path); second.open(path);
        auto person=first.identify(L"test encounter",false);
        require(second.identify(L"test encounter",false)==person);
        auto plateOwner=second.identify(L"KL123",true); require(plateOwner!=person);
        auto card=second.registration(L"KL123",L"Vapid",L"Lowline",L"White");
        require(first.registration(L"KL123")==card);
        mdt::Citation ticket{L"KLPD-000001",person,L"KL123",L"Reckless driving",L"M-211",L"Palm Street",L"KEY LENTO POLICE",L"None",L"Signed",false,true};
        ticket.fine=500;
        first.fileCitation(ticket,1000,5);
        ticket.number=L"KLPD-000002";ticket.violation=L"Expired tags";ticket.court=false;ticket.fine=85;
        first.fileCitation(ticket,1000,5);
        ticket.number=L"KLPD-000003";ticket.warning=true;
        require(first.fileCitation(ticket,1000,5).empty()); // a warning is no court case
        first.fileBooking(person,1u<<14,0,1000,5);
    }
    {
        mdt::Database reopened; reopened.open(path);
        const auto previous=reopened.registration(L"KL123");
        require(previous[4]==L"Vapid" && previous[5]==L"Lowline" && previous[6]==L"White");
        auto repainted=reopened.registration(L"KL123",{},{},L"Navy");
        require(std::equal(previous.begin(),previous.end()-1,repainted.begin()) && repainted[6]==L"Navy");
        auto saved=reopened.query("SELECT due,plate,verdict FROM cases WHERE offense='Reckless driving'").at(0);
        require(saved==mdt::Row{L"1300",L"KL123",L"Pending"});
        require(reopened.query("SELECT offense,fine,evidence FROM cases WHERE id>1 ORDER BY id")==mdt::Rows{
            {L"Expired tags",L"85",L"Citation KLPD-000002"},{L"Property damage",L"0",L"officer's report"}});
        require(reopened.query("SELECT warning,fine,status FROM citations ORDER BY id")==mdt::Rows{{L"0",L"500",L"Signed"},{L"0",L"85",L"Signed"},{L"1",L"0",L"Signed"}});
        require(reopened.query("SELECT verdict FROM cases WHERE offense='Expired tags'")==mdt::Rows{{L"Fine issued"}});
        reopened.resolve(1300);
        require(reopened.query("SELECT id FROM cases WHERE verdict='Pending'").empty());
    }
    require(DeleteFileW(path));
    puts("MDT lookup, controller entry, tickets, charges, hearings, finality and database reopen passed.");
}
// The court: clear proof convicts, no proof does not, and an unlawful search is worth nothing.
static void exerciseCourt() {
    using namespace evidence;
    Proof none,seen,gun,left,barred,cash;
    seen.seen=true;gun.bagged=bit(Gun);left.left=bit(Drugs);barred.barred=bit(Drugs);cash.bagged=bit(Cash);
    require(weigh(4,none).threshold()==0 && weigh(4,seen).threshold()==100);
    require(weigh(29,gun).threshold()==100 && weigh(5,gun).threshold()==60);
    require(weigh(27,left).threshold()==0 && weigh(27,left).missing.find(L"not collected")!=std::wstring::npos);
    require(weigh(27,barred).threshold()==0 && weigh(27,barred).missing.find(L"thrown out")!=std::wstring::npos);
    Proof shot=seen;shot.seen=false;shot.photo=bit(Drugs);
    require(weigh(4,shot).score==weigh(4,none).score && weigh(5,shot).score==weigh(5,none).score); // a photo of drugs proves no assault
    Proof bottle,breath;bottle.bagged=bit(Alcohol);breath.bagged=bit(Breath);
    require(weigh(32,bottle).threshold()==0 && weigh(32,breath).threshold()==100);
    require(weigh(28,cash).threshold()==0); // cash without drugs
    for(size_t i=0;i<std::size(mdt::offenses);++i)require((ruleFor(i)!=nullptr)==(mdt::offenses[i].fine==0));
    Proof old=seen;old.priors=2;
    require(sentenceDays(12,old,50)>sentenceDays(12,seen,50) && sentenceDays(5,gun,50)>sentenceDays(5,seen,50));
    require(sentenceText(20,0)==L"6 months probation" && sentenceText(20,1)==L"20 days in jail" &&
            sentenceText(90,0)==L"3 months in jail" && sentenceText(1825,0)==L"5 years in prison");
    for(const auto place:{Person,Cabin,Trunk}) {
        unsigned n=0;
        auto draw=[&](unsigned size){return (n+=7)%size;};
        for(int i=0;i<50;++i) {
            const auto found=pack(place,i%2?100:0,draw);
            unsigned bad=0;
            for(auto item:found){require(items[item].places&place);bad+=items[item].kind!=None;}
            require(!found.empty() && found.size()<=5 && (i%2?bad>0:bad==0));
        }
    }
    puts("Court strength, sentences and search contents passed.");
}
// Print from the driver's own record, serve, and only then does the ticket count.
static void exerciseTicket() {
    using S=terminal::Screen;using Step=patrol::TicketEvent::Step;
    terminal::db.open(L":memory:"); // still the earlier exercises' database
    terminal::db.query("DELETE FROM citations");terminal::db.query("DELETE FROM cases");
    terminal::knownContacts.clear();terminal::paper.reset();
    state=State::Available;opened=true;cuffAudio.volume=0;
    const auto roll=patrolAudio::printerSamples(70),breath=patrolAudio::blowSamples(70);
    require(breath.size()==16*patrol::breathBlowMs+4800 && *std::max_element(breath.begin(),breath.end())>1000);
    require(roll.size()==16*patrolAudio::printLines*patrolAudio::printLineMs+4000 && *std::max_element(roll.begin(),roll.end())>1000);
    const auto holder=terminal::identifyContact(Ped{77,1});
    auto write=[&](bool warning){
        changePage(Page::MDT);terminal::go(S::Person,holder);terminal::refresh();
        auto pick=[](const wchar_t* label){
            const auto& options=choices(state);
            auto it=std::find_if(options.begin(),options.end(),[&](const Choice& c){return std::wstring_view(c.label)==label;});
            require(it!=options.end());selected=size_t(it-options.begin());activate();
        };
        pick(warning?L"Give a written warning":L"Issue a ticket");
        pick(L"Speeding");
        if(warning)for(const auto& row:terminal::items)require(row.label.find(L"30 mph")==mdt::Text::npos); // too serious for a warning
        pick(warning?L"Speeding 10-19 mph over":L"Speeding 10-19 mph over  $150");
        expectRow(L"Speed: 45 mph");pick(L"Posted limit: 35 mph");expectRow(L"Speed: 55 mph");
        pick(L"Speed: 55 mph");pick(L"Crash: No");
        // The form beside the choices already shows them, the driver and today's date.
        require(terminal::preview.when.tm_year>120 && !terminal::preview.card.last.empty());
        minX=minY=1;maxX=maxY=0;
        expectRow(warning?L"LEONIDA UNIFORM TRAFFIC WARNING":L"LEONIDA UNIFORM TRAFFIC CITATION");
        for(const auto* typed:{L"56",L"45",L"S-102",L"KEY LENTO POLICE"})require(std::find(drawn.begin(),drawn.end(),typed)!=drawn.end());
        require(minX>=0 && maxX<=1 && minY>=0 && maxY<=1);
        pick(L"Print");
        require(patrol::printedOrder && patrol::printedOrder->driver==Ped{77,1} && patrol::printedOrder->warning==warning);
        require(terminal::paper && !opened);opened=true;
    };
    const auto saved=[&]{return terminal::db.query("SELECT id FROM citations").size();};
    write(false);
    terminal::receiveTicket({Step::Printed,terminal::paper->id,L"Palm Street",L"AB 12"});
    terminal::receiveTicket({Step::Asked,terminal::paper->id});
    require(terminal::paper->form.plate==L"AB12" && terminal::paper->until && !saved());
    // A second ticket would take the same number and cost the first one its record.
    {const auto servedTo=terminal::person;const auto kept=terminal::draft;
    terminal::person=terminal::db.identify(L"parked owner",false);terminal::plate=L"ZZ99";terminal::draft={};
    while(terminal::ticketed().group!=violations::Group::Parking)++terminal::draft.violation;
    terminal::writeTicket();require(positionNote.find(L"Serve the ticket")==0 && !saved());
    terminal::person=servedTo;terminal::plate.clear();terminal::draft=kept;}
    terminal::receiveTicket({Step::Signed,terminal::paper->id+1});require(!saved()); // another ticket's answer
    terminal::receiveTicket({Step::Refused,terminal::paper->id});
    terminal::receiveTicket({Step::Refused,terminal::paper->id});
    require(terminal::db.query("SELECT status,speed,posted,crash,street,plate FROM citations")==
            mdt::Rows{{L"Refused to sign",L"56",L"45",L"1",L"Palm Street",L"AB12"}});
    require(terminal::db.query("SELECT fine,verdict FROM cases")==mdt::Rows{{L"150",L"Fine issued"}});
    write(true);
    terminal::receiveTicket({Step::Void,terminal::paper->id});require(!terminal::paper && saved()==1);
    write(true);
    terminal::receiveTicket({Step::Signed,terminal::paper->id});
    require(saved()==2 && terminal::db.query("SELECT id FROM cases").size()==1);
    terminal::knownContacts.clear();terminal::paper.reset();opened=false;menu=Page::Radio;state=State::Off;
    puts("Tickets and warnings print, serve and count only once served.");
}
static void exerciseLicenseWorkflow() {
    using S=terminal::Screen;
    state=State::Available;opened=true;
    for(bool fake:{false,true}) {
        const Page source=fake?Page::Traffic:Page::Patrol;
        changePage(source);
        const auto& options=choices(state);
        auto request=std::find_if(options.begin(),options.end(),[](const Choice& c){return std::wstring_view(c.label)==L"Ask for ID";});
        require(request!=options.end());
        selected=static_cast<size_t>(request-options.begin()); activate();
        patrol::PresentedSubject subject{Ped{fake?92u:91u,4},!fake,fake?22u:21u};
        const auto holder=terminal::identifyContact(subject.ped);
        // The ID shows the name, birth date and address the voice mod is told.
        const auto known=patrol::identityOf(subject.ped);
        auto issued=terminal::db.presentLicense(holder,subject.male,fake?100:0,known);
        require(issued.first==known.first && issued.last==known.last && issued.address==known.address && (issued.dob==known.birth)!=fake);
        subject.portrait=!fake;const auto previousPhotos=photoRequests;
        terminal::receiveLicense(subject);
        require(menu==Page::MDT && terminal::screen()==S::PresentedLicense);
        expectRow(issued.number.c_str()); expectRow(issued.first.c_str());
        expectRow(L"Unavailable");
        require((subject.portrait?photoRequests>previousPhotos:photoRequests==previousPhotos) && terminal::heldLicense->subject.token==subject.token && terminal::heldLicense->holder==holder);
        for(const auto& line:drawn) require(line.find(L"FALSE")==line.npos && line.find(L"TRUE")==line.npos);
        const auto checksBefore=shiftIDs;
        activate();
        require(shiftIDs==checksBefore+1 && radioTraffic.front().find(fake?L"does not match":L"No active warrants")!=std::wstring::npos);
        terminal::refresh();require(shiftIDs==checksBefore+1);
        require(terminal::screen()==S::LicenseCheck && terminal::summary.find(fake?L"FALSE":L"TRUE")==0);
        require(choices(state).front().label==std::wstring_view(fake?L"Back":L"Open matched person record"));
        require(terminal::back() && terminal::screen()==S::PresentedLicense);
        require(terminal::back() && menu==source);
        changePage(Page::MDT);
        auto& rows=choices(state);
        auto last=std::find_if(rows.begin(),rows.end(),[](const Choice& c){return std::wstring_view(c.label)==L"Verify last presented ID";});
        require(last!=rows.end());selected=last-rows.begin();activate();
        require(terminal::summary.find(fake?L"FALSE":L"TRUE")==0);
    }
#include "dialogue-id.inc"
    closeRadio();releaseHold();
    const patrol::PresentedSubject fromWindow{Ped{91,4},true,25,true};
    InterlockedExchange(&page->open,1); // another trainer owns input
    terminal::receiveLicense(fromWindow);require(!opened);
    InterlockedExchange(&page->open,0);
    terminal::receiveLicense(fromWindow);
    require(opened && menu==Page::MDT && terminal::screen()==S::PresentedLicense);
    require(terminal::heldLicense->subject.token==25 && terminal::heldLicense->subject.ped==fromWindow.ped);
    activate();
    require(terminal::screen()==S::LicenseCheck && terminal::back());
    require(terminal::back() && !opened);
    releaseHold();terminal::clearLicense();changePage(Page::Radio);
    puts("On-foot and traffic ID cards, captured and missing portrait paths, spoken response text, explicit checks and return navigation passed.");
}
static void exerciseRadioLayout() {
    opened=true; state=State::Available; menu=Page::Patrol;
    positionNote=L""; selected=choices(state).size()-1;
    for(const RECT bounds:{RECT{0,0,2560,1440},RECT{0,0,3440,1440},RECT{0,0,1280,960}}) {
        testClient=bounds; minX=minY=1; maxX=maxY=0;
        expectRow(choices(state)[selected].label);
        require(minX>=0.f && maxX<1.f && std::abs(minY+maxY-1.f)<.01f);
        require(std::find(drawn.begin(),drawn.end(),L"Available")!=drawn.end());
        require(std::find(drawn.begin(),drawn.end(),L"FLORINIDA FR")!=drawn.end());
    }
    menu=Page::Tools; selected=0; minX=minY=1; maxX=maxY=0;
    expectRow(L"Show XYZ");
    require(maxX<.5f && minY<.1f);
    for(auto toolPage:{Page::Tools,Page::Coordinates,Page::Dial}) {
        menu=toolPage;
        expectRow(L"Florinida Coords");
    }
    menu=Page::Radio; opened=false;
}
static gps::Position officerLocation;
static bool survey(gps::Position& here,std::optional<float>*) {here=officerLocation;return true;}
static void arriveAtStop() {
    officerLocation={stop().destination.x,stop().destination.y,3.8f};
    activate(survey);
    require(state==State::Scene);
}

static void exerciseCalls() {
    require(!townStopById("KL-ARROW") && isShopRobbery("KL-ALARM"));
    TownDispatch shops(128);
    unsigned seenSizes=0;
    for(int n=0;n<64;++n){
        require(shops.choose(size_t(townStopById("KL-ALARM")-keyLentoCalls)));
        const auto size=shops.active().actorCount;
        const auto* outside=dispatchSites::exteriorShop(shops.active().destination);
        require(outside==(n%3?&dispatchSites::shopExits[size_t(n%3)-1]:nullptr));
        if(outside){
            require(std::wstring_view(shops.active().report).find(L"24/7")==std::wstring_view::npos);
            // The offer appends the surveyed road and its voice clip. The call text must not name another.
            require(dispatchSites::offerStreet(shops.active()));
            for(const wchar_t* line:{shops.active().location,shops.active().report})
                require(std::wstring_view(line).find(L"Route 1")==std::wstring_view::npos);
        }
        require(size>=1 && size<=3);
        seenSizes|=1u<<size;
    }
    require(seenSizes==14);
    TownDispatch rotation(37);
    std::array<unsigned,16> cars{};
    std::array<unsigned,5> counts{};
    for(size_t index:{1u,0u,13u}){
        const dispatchSites::Site* previous=nullptr;
        std::array<bool,17> visited{};
        for(unsigned roll=0;roll<160000;++roll){
            if(roll%visited.size()==0)visited={};
            require(rotation.choose(index));
            const auto& chosen=rotation.active();
            const auto* site=dispatchSites::find(chosen.destination);
            require(site && site!=previous);
            const auto position=size_t(site-dispatchSites::sites.data());
            require(!visited[position]);
            visited[position]=true;previous=site;
            require(chosen.carIndex<cars.size() && chosen.actorCount>=1 && chosen.actorCount<=counts.size());
            if(index==1){
                ++cars[chosen.carIndex];
                require(std::wstring_view(chosen.report).find(stolen::cars[chosen.carIndex].name)!=std::wstring_view::npos);
            }
            if(index==0)++counts[chosen.actorCount-1];
            else require(chosen.actorCount==1);
        }
    }
    // Seeded smoke check for weighting mistakes. Every model expects 10,000 draws.
    for(auto n:cars)require(n>=9400 && n<=10600);
    for(auto n:counts)require(n>=30500 && n<=33500);
    printf("Dispatch simulation, 160000 draws per call. Car counts %u to %u, group counts %u to %u. All 17 locations rotated.\n",
        *std::min_element(cars.begin(),cars.end()),*std::max_element(cars.begin(),cars.end()),
        *std::min_element(counts.begin(),counts.end()),*std::max_element(counts.begin(),counts.end()));
    for(int round=0; round<8; ++round) {
        // One draw of each active call per dispatch rotation.
        std::array<bool,std::size(keyLentoCalls)> seen{};
        const auto active=std::count_if(std::begin(keyLentoCalls),std::end(keyLentoCalls),[](const TownCall& c){return c.incident!=Incident::Report;});
        require(active==21);
        for(int offer=0; offer<active; ++offer) {
            const auto& next=rotation.offer();
            const auto* definition=townStopById(next.id);
            require(definition);
            const auto index=size_t(definition-keyLentoCalls);
            require(next.incident!=Incident::Report && !seen[index]);
            seen[index]=true;
        }
    }
    {
        // 0.6.0 callout preferences: random offers skip disabled types, a full rotation
        // still visits every enabled type once, board choices are never filtered, and
        // all-off is a safe manual-only state.
        TownDispatch prefs(7);
        for(size_t type=1;type<size_t(Incident::Count);++type)prefs.setEnabled(Incident(type),type==size_t(Incident::Shooting) || type==size_t(Incident::StoreAlarm) || type==size_t(Incident::Stabbing));
        for(int round=0;round<6;++round){
            std::array<bool,std::size(keyLentoCalls)> seen{};
            for(int offer=0;offer<5;++offer){ // three kinds of shooting, a stabbing and a robbery
                const auto& next=prefs.offer();
                require(next.incident!=Incident::Pursuit && next.incident!=Incident::Medical && next.incident!=Incident::Report);
                const auto index=size_t(townStopById(next.id)-keyLentoCalls);
                require(!seen[index]);seen[index]=true;
            }
        }
        // Disabled mid-deck: the remaining shuffled entries of that type are skipped.
        prefs.setEnabled(Incident::Stabbing,false);
        for(int offer=0;offer<9;++offer){
            const auto type=prefs.offer().incident;
            require(type==Incident::Shooting || type==Incident::StoreAlarm);
        }
        // An explicit board choice is still available for a disabled type.
        require(prefs.choose(1) && prefs.active().incident==Incident::Pursuit);
        for(auto type:{Incident::Shooting,Incident::StoreAlarm})prefs.setEnabled(type,false);
        require(!prefs.anyEnabled());
        const auto preservedCallId=std::string(prefs.active().id);
        prefs.offer();require(prefs.active().id==preservedCallId); // No draw while everything is off.
        prefs.setEnabled(Incident::Report,true);require(!prefs.anyEnabled()); // Board-only reports never become random.
        // Radio side: all-off schedules nothing and a random request explains the board.
        dispatch()=prefs;state=State::Available;
        const auto interval=offerSeconds;offerSeconds=90;
        scheduleOffer(1000);require(!nextOffer);
        offerCall(false);require(state==State::Available && positionNote.find(L"board")!=std::wstring::npos);
        offerCall(false,1);
        require(state==State::Offer && dispatch().active().incident==Incident::Pursuit && !dispatch().anyEnabled());
        {
            // 0.7.0: the offer text carries the surveyed near street once, matching the voice clip.
            const auto* nearRoad=dispatchSites::offerStreet(dispatch().active());
            const auto& offerLine=radioTraffic.front();
            require(nearRoad || std::wstring_view(dispatch().active().location)==L"Arrow Gas / Route 1");
            const auto nearAt=offerLine.find(L"Near ");
            require(nearRoad?offerLine.find(std::wstring(L" ")+nearRoad->text+L".")!=std::wstring::npos &&
                             offerLine.find(L"Near ",nearAt+1)==std::wstring::npos:nearAt==std::wstring::npos);
            require(!nearRoad || patrolAudio::callScript(dispatch().active()).back().back().key==nearRoad->key);
        }
        state=State::Available;
        dispatch().setEnabled(Incident::Medical,true);
        scheduleOffer(1000);require(nextOffer==1000+90000ull);
        offerSeconds=0;scheduleOffer(1000);require(!nextOffer); // Existing manual-only setting.
        offerSeconds=interval;nextOffer=0;positionNote.clear();
        puts("Callout preferences filter random offers, keep the shuffle and board choices, and all-off is manual only.");
    }
    {
        // 0.8.2: away from Key Lento every offer is a statewide point 200 m to 1.25 km from the officer.
        namespace ds=dispatchSites;
        const gps::Point hamlet{-2568.2f,-3616.9f},beach{1723.6f,-148.7f},sea{20000.f,20000.f};
        require(!ds::inTown(hamlet) && !ds::inTown(beach) && ds::inTown(ds::sites[3].point) && ds::inTown(ds::shopExits[0].point));
        TownDispatch wide(11);
        const size_t shop=size_t(townStopById("KL-ALARM")-keyLentoCalls);
        for(auto here:{hamlet,beach})for(size_t index:{size_t(0),size_t(1),size_t(13),shop}){
            gps::Point last{};
            for(int roll=0;roll<2000;++roll){
                require(wide.choose(index,here));
                const auto& call=wide.active();
                const float m=ds::metres(call.destination,here);
                require(m>=200.f && m<=1250.f && ds::metres(call.destination,last)>=150.f && *call.location);
                if(index!=shop && index!=1) require(std::any_of(std::begin(ds::stateRoads),std::end(ds::stateRoads),
                    [&](const ds::Road& r){return r.busy && ds::same(r.site.point,call.destination);})); // people calls: busy streets
                const auto script=patrolAudio::callScript(call); // a recorded line that names the area, never Key Lento
                require(script.size()==1 && script[0].size()>=2 && script[0].back().key==patrolAudio::areaKey(call.location) && !ds::offerStreet(call));
                last=call.destination;
                if(index==shop) require(ds::stateShop(last) && ds::exteriorShop(last) && !ds::find(last) &&
                    std::wstring_view(call.report).find(L"24/7")==std::wstring_view::npos && call.actorCount>=1 && call.actorCount<=3);
                else require(ds::find(last) && !ds::exteriorShop(last));
            }
        }
        // Recorded from the air: over the sea and a mountain, where the game places nobody, and on two towers and two roofs.
        for(gps::Point high:{gps::Point{2452.518f,-587.944f},{-6765.878f,9944.188f},{1955.475f,-311.183f},{9.548f,-921.709f},
            {-7495.459f,3260.263f},{-4231.870f,-92.988f}}) require(!ds::find(high));
        {
            // The only busy street in range was just used: the next people call goes to another road.
            const gps::Point spot{-6218.f,6705.f},lone{-5761.984f,6636.701f};
            require(wide.choose(0,sea) && wide.choose(0,spot) && ds::same(wide.active().destination,lone));
            require(wide.choose(0,spot) && !ds::same(wide.active().destination,lone));
        }
        // In town the surveyed points and scenes in range come first; from the far end, another Key Lento shop.
        for(const auto& at:ds::sites)for(size_t index:{size_t(0),size_t(1),size_t(13),shop})for(int roll=0;roll<60;++roll){
            require(wide.choose(index,at.point) && ds::inRange(wide.active().destination,at.point));
            require(index==shop || !ds::away(wide.active()));
        }
        require(ds::inTown({-3400.f,-7000.f}) && wide.choose(shop,gps::Point{-3400.f,-7000.f}) && ds::away(wide.active()) && ds::exteriorShop(wide.active().destination));
        // A spot with nothing in range still gets the closest destination.
        for(size_t index:{size_t(0),shop}){
            require(wide.choose(index,ds::sites[3].point) && !ds::away(wide.active()));
            require(wide.choose(index,sea) && ds::away(wide.active()));
        }
        // The medical scene exists only in Key Lento: it waits while anything else is enabled.
        for(int n=0;n<40;++n) require(wide.offer(hamlet).incident!=Incident::Medical && ds::away(wide.active()));
        for(int n=0;n<40;++n) require(wide.offer(sea).incident!=Incident::StoreAlarm);
        // Nor is it offered from the forecourt itself, or from the far end of town.
        for(auto at:{ds::shopExits[0].point,ds::sites.back().point})
            for(int n=0;n<40;++n) require(wide.offer(at).incident!=Incident::Medical && ds::inRange(wide.active().destination,at));
        // Back in town the next full rotation includes the types that waited, whatever was left of the old deck.
        for(int n=0;n<40;++n){
            wide.offer(hamlet);
            bool medical=false;
            for(int i=0;i<21;++i) medical|=wide.offer(ds::sites[3].point).incident==Incident::Medical;
            require(medical);
        }
        // Answered late, with the officer now at the scene: the same call moves to another street. A fixed place stays.
        for(auto here:{hamlet,ds::sites[3].point})for(size_t index:{size_t(0),size_t(1),size_t(13)}){
            require(wide.choose(index,here));
            const auto before=wide.active();
            require(!wide.moveAway(here) && ds::same(wide.active().destination,before.destination));
            const gps::Point close{before.destination.x+27.f,before.destination.y};
            require(wide.moveAway(close) && wide.active().id==before.id && ds::metres(wide.active().destination,close)>=200.f);
            require(wide.active().carIndex==before.carIndex && wide.active().report==before.report && wide.active().actorCount==before.actorCount);
        }
        require(wide.choose(shop,hamlet) && !wide.moveAway(wide.active().destination));
        // By road: a point close by on the map can be a long way round. Only what was measured short enough is drawn.
        {
            std::vector<gps::Point> in;
            for(const auto& r:ds::stateRoads)if(r.busy && ds::inRange(r.site.point,hamlet))in.push_back(r.site.point);
            require(in.size()>4 && callPoints(hamlet).size()>in.size());
            for(const auto& q:callPoints(hamlet))ds::drives.push_back({{q.x,q.y},5460.f});
            const auto set=[&](gps::Point q,float m){for(auto& d:ds::drives)if(ds::same(d.first,q))d.second=m;};
            set(in[0],900.f);set(in[1],1250.f);set(in[2],1251.f);set(in[3],-1.f);
            bool first=false,second=false;
            for(int i=0;i<300;++i){
                require(wide.choose(0,hamlet));
                first|=ds::same(wide.active().destination,in[0]);second|=ds::same(wide.active().destination,in[1]);
                require(ds::same(wide.active().destination,in[0]) || ds::same(wide.active().destination,in[1]));
            }
            require(first && second);
            set(in[0],3000.f);set(in[1],2000.f);set(in[2],4000.f);
            require(wide.choose(0,hamlet) && ds::same(wide.active().destination,in[1])); // nothing short enough: the shortest drive there is
            for(int i=0;i<50;++i)require(!wide.encounter(hamlet)); // met on the street means close by road too
            require(wide.offer(hamlet).incident!=Incident::StoreAlarm); // no shop within reach
            ds::drives.clear();
            // In town with every town point a long way round: another street instead.
            const auto town=ds::sites[3].point;
            for(const auto& q:callPoints(town))ds::drives.push_back({{q.x,q.y},600.f});
            for(const auto& s:ds::sites)set(s.point,4000.f);
            for(int i=0;i<50;++i)require(wide.choose(0,town) && ds::away(wide.active()) && ds::drive(wide.active().destination,town)<=1250.f);
            ds::drives.clear();
        }
        // Street encounters are near, but never on top of the officer, and name their area.
        int met=0;
        for(int i=0;i<200;++i)if(wide.encounter(hamlet)){
            ++met;
            const auto m=ds::metres(wide.active().destination,hamlet);
            require(m>=90.f && m<=320.f && onStreet(wide.active().incident) && wide.active().location && *wide.active().location);
        }
        require(met>0 && !wide.encounter({90000.f,90000.f}));
        for(size_t type=1;type<size_t(Incident::Count);++type)wide.setEnabled(Incident(type),Incident(type)==Incident::Medical);
        require(wide.offer(hamlet).incident==Incident::Medical && !wide.encounter(hamlet)); // a call type switched off is not met on the street either
        wide.setEnabled(Incident::Drugs,true);for(int i=0;i<20;++i)if(wide.encounter(hamlet))require(wide.active().incident==Incident::Drugs);
        printf("Statewide calls: %zu road points and %zu businesses, all offers within 200 m to 1.25 km.\n",std::size(ds::stateRoads),std::size(ds::stateShops));
    }
    dispatch()=TownDispatch{};
    state=State::Available; menu=Page::Radio; selected=0;
    {
        // Test 13. Each dispatched service gets one reply with the current
        // callsign and its own bank key. Patrol queues only successes.
        using patrol::Action;
        const std::pair<Action,const char*> services[]{{Action::RequestGround,"backup"},{Action::RequestAir,"air"},
            {Action::RequestEMS,"ems"},{Action::RequestFire,"fire"},{Action::Pickup,"transport"},{Action::Roadblock,"roadblock"}};
        for(const auto& sign:patrolAudio::callsigns){
            unit=&sign;
            for(const auto& [kind,clip]:services){
                const auto* voiced=serviceLine(kind);
                require(voiced && !strcmp(voiced->key,clip));
                const auto before=radioTraffic;
                announceService(kind);
                require(radioTraffic.front().find(voiced->text(sign.label))!=std::wstring::npos && radioTraffic!=before);
                require(voiced->script(sign).front().front().key==std::string(sign.id)+"-"+clip);
            }
        }
        require(radioTraffic.front().find(L"Copy, 17S1, roadblock requested. Units are setting up ahead.")!=std::wstring::npos);
        require(radioTraffic[1].find(L"Copy, 17S1. Prisoner transport is en route.")!=std::wstring::npos);
        require(radioTraffic[2].find(L"Copy, 17S1. Fire crew en route.")!=std::wstring::npos);
        require(radioTraffic[4].find(L"Copy, 17S1. Air support is en route.")!=std::wstring::npos);
        require(std::count_if(radioTraffic.begin(),radioTraffic.end(),[](const std::wstring& line){
            return line.find(L"roadblock requested. Units are setting up ahead.")!=std::wstring::npos;})==3);
        const auto logged=radioTraffic;
        announceService(Action::DismissResponders);announceService(Action::Tow);announceService(Action::Coroner);
        state=State::Off;announceService(Action::RequestGround);announceService(Action::Roadblock);
        state=State::Available;unit=nullptr;announceService(Action::RequestEMS);announceService(Action::Roadblock);
        require(radioTraffic==logged && !serviceLine(Action::Flatbed));
        state=State::Available;
        puts("Service replies for backup, air, EMS, fire, prisoner transport and roadblock on all three callsigns, with no reply off duty, unassigned or for other actions.");
    }
    {
        // 0.7.0 Test #1: the spike roadblock is back as the last assistance row,
        // after every earlier row in its original order, and routes Action::Roadblock.
        unit=&patrolAudio::callsigns[0];
        menu=Page::Requests;
        const auto& assistRows=choices(state);
        const wchar_t* assistLabels[]{L"Patrol backup",L"Airship",L"EMS",L"Fire department",L"Mark vehicle for tow",
            L"Tow truck (hook)",L"Load onto flatbed",L"Coroner",L"Radio traffic",L"Dismiss responding units",L"Cancel recovery",
            L"Motorcycle backup",L"Roadblock with spikes",L"Partner, call or dismiss"};
        require(assistRows.size()==std::size(assistLabels));
        for(size_t rbIndex=0;rbIndex<std::size(assistLabels);++rbIndex)
            require(std::wstring_view(assistRows[rbIndex].label)==assistLabels[rbIndex]);
        // A saved Requests hotkey for the restored row loads again and is listed.
        wchar_t rbTemp[MAX_PATH]{},rbFile[MAX_PATH]{};
        require(GetTempPathW(MAX_PATH,rbTemp) && GetTempFileNameW(rbTemp,L"ffr",0,rbFile));
        const auto rbPath=settingsPath;const auto rbBindings=rowBindings;
        settingsPath=rbFile;
        const auto rbSaved=std::to_wstring(int(Page::Requests))+L"|Roadblock with spikes";
        require(WritePrivateProfileStringW(L"RadioActions",std::to_wstring(VK_F9).c_str(),rbSaved.c_str(),rbFile));
        // Shortcuts saved before 0.8.2 follow their rows to the new pages.
        const auto movedSearch=std::to_wstring(int(Page::Patrol))+L"|Search nearby vehicle",movedCone=std::to_wstring(int(Page::Requests))+L"|Place cone";
        require(WritePrivateProfileStringW(L"RadioActions",std::to_wstring(VK_F10).c_str(),movedSearch.c_str(),rbFile));
        require(WritePrivateProfileStringW(L"RadioActions",std::to_wstring(VK_F11).c_str(),movedCone.c_str(),rbFile));
        loadRowBindings();
        const auto renamed=parseRow((std::to_wstring(int(Page::Traffic))+L"|Occupants and searches").c_str());
        require(renamed && renamed->page==Page::Traffic && renamed->label==L"Driver and vehicle");
        for(const auto& [moved,to]:{std::pair{VK_F10,Page::Occupants},std::pair{VK_F11,Page::Scene}}){
            menu=to;const auto& now=choices(state);
            require(rowBindings[moved] && rowBindings[moved]->page==to && isFieldPage(to) &&
                    std::any_of(now.begin(),now.end(),[&](const Choice& c){return c.label==rowBindings[moved]->label;}));
        }
        require(rowBindings[VK_F9] && rowBindings[VK_F9]->page==Page::Requests &&
                rowBindings[VK_F9]->label==L"Roadblock with spikes");
        menu=Page::Hotkeys;
        const auto& hotkeyList=choices(state);
        require(std::any_of(hotkeyList.begin(),hotkeyList.end(),[](const Choice& c){
            return std::wstring_view(c.label).find(L"Roadblock with spikes")!=std::wstring_view::npos;}));
        wchar_t rbKept[384]{};
        GetPrivateProfileStringW(L"RadioActions",std::to_wstring(VK_F9).c_str(),L"",rbKept,384,rbFile);
        require(rbSaved==rbKept); // Loading never rewrites the settings file.
        settingsPath=rbPath;rowBindings=rbBindings;
        require(DeleteFileW(rbFile)!=0);
        menu=Page::Radio;selected=0;
        puts("Roadblock restored: last assistance row, other services in order, saved hotkey reloads.");
    }
#include "body-cam.inc"
    {
        // 0.7.0 Test #4: Tackle hotkey defaults to N, rebinds, persists, clears, and
        // gives way to an older binding that already uses its key.
        static_assert(tackleDefault==0x4E);
        const auto tkKeys=keys;const auto tkPath=settingsPath;const auto tkRows=rowBindings;
        const UINT tkEmergency=emergencyKey,tkAlt=selectAlt,tkMouse=selectMouse;
        wchar_t tkTemp[MAX_PATH]{},tkFile[MAX_PATH]{};
        require(GetTempPathW(MAX_PATH,tkTemp) && GetTempFileNameW(tkTemp,L"ffr",0,tkFile));
        settingsPath=tkFile;rowBindings={};
        keys={};keys[Toggle]='T';keys[QuickCuff]=VK_NUMPAD2;selectAlt=VK_RETURN;selectMouse=VK_LBUTTON;emergencyKey=VK_END;
        // Older config (the real legacy profile): no QuickTackle key at all.
        keys[QuickTackle]=keyboardBinding(controlNames[QuickTackle],tackleDefault);
        require(keys[QuickTackle]=='N' && !resolveTackleConflict() && keys[QuickTackle]=='N');
        require(!wcscmp(controlNames[QuickTackle],L"QuickTackle") && !wcscmp(controlLabels[QuickTackle],L"Tackle"));
        menu=Page::Hotkeys;
        const auto& tkList=choices(state);
        const std::wstring tkLabel=L"Tackle  /  "+keyLabel('N');
        require(std::count_if(tkList.begin(),tkList.end(),[&](const Choice& c){return std::wstring_view(c.label)==tkLabel;})==1);
        // Rebind: an in-use key is refused, a free key saves and reloads.
        editingControl=QuickTackle;
        require(!saveEditedKey(VK_NUMPAD2) && keys[QuickTackle]=='N');
        // The emergency key, default or custom, is refused with the usual message and stays free.
        for(UINT tkEm:{UINT(VK_END),UINT(VK_NUMPAD9)}){
            emergencyKey=tkEm;
            require(!saveEditedKey(tkEm) && keys[QuickTackle]=='N' && editingControl==QuickTackle);
            require(positionNote==L"That key is already bound. Choose another." && emergencyKey==tkEm);
            require(std::find(keys.begin(),keys.end(),tkEm)==keys.end());
        }
        emergencyKey=VK_END;
        // A custom Num 6 still works for players who want it.
        require(saveEditedKey(VK_NUMPAD6) && keys[QuickTackle]==VK_NUMPAD6 && !editingControl);
        require(keyboardBinding(controlNames[QuickTackle],tackleDefault)==VK_NUMPAD6);
        editingControl=QuickTackle;
        require(saveEditedKey(VK_NUMPAD8) && keys[QuickTackle]==VK_NUMPAD8 && !editingControl);
        require(keyboardBinding(controlNames[QuickTackle],tackleDefault)==VK_NUMPAD8);
        // Clear persists as unbound rather than falling back to N.
        editingControl=QuickTackle;
        require(saveEditedKey(VK_DELETE) && keys[QuickTackle]==0);
        require(keyboardBinding(controlNames[QuickTackle],tackleDefault)==0 && !resolveTackleConflict());
        // A saved radio row on N keeps its key; Tackle is unbound in memory only.
        require(WritePrivateProfileStringW(L"Keyboard",controlNames[QuickTackle],nullptr,tkFile));
        const auto tkRow=std::to_wstring(int(Page::Requests))+L"|Patrol backup";
        require(WritePrivateProfileStringW(L"RadioActions",std::to_wstring(UINT('N')).c_str(),tkRow.c_str(),tkFile));
        loadRowBindings();
        keys[QuickTackle]=keyboardBinding(controlNames[QuickTackle],tackleDefault);
        require(keys[QuickTackle]=='N' && resolveTackleConflict() && keys[QuickTackle]==0 && rowBindings['N']);
        wchar_t tkKept[64]{};
        require(!GetPrivateProfileStringW(L"Keyboard",controlNames[QuickTackle],L"",tkKept,64,tkFile));
        rowBindings={};
        // A control or emergency assist already on N also wins.
        keys[QuickTackle]='N';keys[QuickSeat]='N';
        require(resolveTackleConflict() && keys[QuickTackle]==0 && keys[QuickSeat]=='N');
        keys[QuickSeat]=0;keys[QuickTackle]='N';emergencyKey='N';
        require(resolveTackleConflict() && keys[QuickTackle]==0);
        keys=tkKeys;settingsPath=tkPath;rowBindings=tkRows;emergencyKey=tkEmergency;selectAlt=tkAlt;selectMouse=tkMouse;
        clearBindingInput();positionNote.clear();
        require(DeleteFileW(tkFile)!=0);
        menu=Page::Radio;selected=0;
        puts("Tackle hotkey: N default for old configs, custom Num 6, rebind, persist, clear, and older N bindings keep priority.");
    }
    unit=&patrolAudio::callsigns[0];
    opened=false; ownsHold=false; phoneRequested=false; gpsStatus=gps::Result::Idle;
    scheduleOffer(1);
    checkIncoming(nextOffer-1,true); require(state==State::Available);
    checkIncoming(nextOffer,false); require(state==State::Available);
    opened=true; checkIncoming(nextOffer,true); require(state==State::Available);
    opened=false; phoneRequested=true; checkIncoming(nextOffer,true); require(state==State::Available);
    phoneRequested=false; state=State::Busy; checkIncoming(nextOffer,true); require(state==State::Busy);
    state=State::Available; patrol::simulatedRide=true; checkIncoming(nextOffer,true); require(state==State::Available);
    patrol::simulatedRide=false; checkIncoming(nextOffer,true); require(state==State::Offer && !opened);
    selected=1; activate(); require(state==State::Available && nextOffer);
    offerSeconds=0; scheduleOffer(1); checkIncoming(999999,true); require(state==State::Available);
    offerSeconds=90;
    dispatch()=TownDispatch{};
    opened=true;
    for(int round=0;round<3;++round) {
        for(size_t index=0;index<std::size(keyLentoCalls);++index) {
            changePage(Page::Board);
            auto row=std::find_if(boardRows.begin(),boardRows.end(),[&](const Choice& c){return size_t(c.arg)==index;});
            require(boardRows.size()==21);
            if(keyLentoCalls[index].incident==Incident::Report) {
                require(row==boardRows.end() && !dispatch().choose(index));
                continue;
            }
            require(row!=boardRows.end());
            if(index==2)require(std::wstring_view(row->label)==L"Store alarm");
            if(index==13)require(std::wstring_view(row->label)==L"Stabbing");
            if(index==1)require(std::wstring_view(row->label)==L"Stolen car");
            if(index==16)require(std::wstring_view(row->label)==L"Hit and run");
            selected=size_t(row-boardRows.begin()); activate();
            require(state==State::Offer && townStopById(stop().id)==&keyLentoCalls[index] && menu==Page::Radio);
            activate(); require(state==State::EnRoute);
            const auto acceptedLine=radioTraffic.front();
            if(index==16)require(acceptedLine.find(L"stolen")==std::wstring::npos && patrolAudio::callScript(stop()).at(0).at(0).key=="hitrun");
            else if(isPursuitAssist(stop().id))require(acceptedLine.find(L"stolen")==std::wstring::npos && patrolAudio::callScript(stop()).at(0).at(0).key=="chase");
            else require(acceptedLine.find(patrolAudio::accepted(stop().incident).text(unit->label))!=std::wstring::npos);
            completeDispatchGps(gps::Result::Set);
            const auto logBefore=radioTraffic;
            activate();completeDispatchGps(gps::Result::Set);
            require(radioTraffic==logBefore);
            officerLocation={stop().destination.x+45,stop().destination.y,3.8f};
            require(std::none_of(choices(state).begin(),choices(state).end(),[](const Choice& c){return c.next==State::Scene;}));
            const auto& first=keyLentoCalls[index];
            const wchar_t* outcome=first.outcome;
            if(first.incident!=Incident::Report) {
                auto placed=[](const char*) {return patrol::IncidentStatus{L"Suspect confirmed.",true};};
                require(!checkArrival(officerLocation,placed(first.id)));
                officerLocation.x=stop().destination.x;
                require(!checkArrival(officerLocation,{}));
                if(round==1 && first.incident==Incident::Pursuit) {
                    auto ended=[](const char*) {return patrol::IncidentStatus{L"Suspect escaped. Dispatch issued a lookout.",true,true};};
                    officerLocation.x+=320;
                    require(choices(state,ended).front().tool==Tool::Disposition);
                    outcome=ended(first.id).detail;
                    activate(survey,ended);
                } else if(round==1) {
                    selected=3; require(choices(state)[selected].tool==Tool::StandDown);
                } else {
                    const auto beforeArrival=radioTraffic;
                    if(first.incident==Incident::Pursuit) {
                        officerLocation.x+=150;
                        require(checkArrival(officerLocation,{L"Driver moving.",true,false,0,1,24}));
                    } else {
                        require(checkArrival(officerLocation,placed(first.id)));
                        require(!checkArrival(officerLocation,placed(first.id)));
                    }
                    require(state==State::Scene);
                    // 0.6.0: exactly one on-scene acknowledgement, newest entry, current callsign.
                    require(radioTraffic.front().find(patrolAudio::onScene.text(unit->label))!=std::wstring::npos);
                    require(radioTraffic.size()>=2 && radioTraffic[1]==beforeArrival.front());
                    activate(survey); require(state==State::Scene);
                    selected=3;
                }
                if(state!=State::Reported) {
                    activate(survey); outcome=L"Relief requested. Unit stood down.";
                }
            } else {
                arriveAtStop();
            }
            if(first.incident==Incident::Report && first.followUp) {
                require(choices(state)[0].tool==Tool::Interview);
                expectRow(first.interview);
                activate(survey); require(interviewed && choices(state)[1].tool==Tool::FileLocally);
                expectRow(first.localAction);
                if(round==0) {
                    selected=1; activate(); outcome=first.localOutcome;
                } else {
                    activate(); require(state==State::EnRoute && &stop()==first.followUp && !interviewed);
                    activate(survey); require(state==State::EnRoute); // Still standing by first witness.
                    arriveAtStop(); expectRow(first.followUp->interview);
                    activate(survey); require(interviewed); expectRow(first.followUp->radioAction);
                    activate(survey); outcome=first.followUp->outcome;
                }
            } else if(std::string_view(first.id)=="KL-TOW") {
                activate(survey); require(state==State::Scene && !positionNote.empty());
                selected=1; activate(survey); outcome=L"Dispatch sent the driver's reported location to the tow desk. Vehicle inspection pending.";
            } else if(first.incident==Incident::Report) activate(survey);
            require(state==State::Reported && std::wstring_view(filedOutcome)==outcome);
            auto before=notebook.size();
            activate(); // Inert test title cannot confirm that it cleared the waypoint.
            require(state==State::Reported && notebook.size()==before);
            require(choices(state)[1].tool==Tool::FileOffline);
            if(round==1 && !index) { selected=1; activate(); require(positionNote.find(L"remaining waypoint")!=positionNote.npos); }
            else completeDispatchGps(gps::Result::Cleared);
            require(state==State::Available && notebook.size()==(std::min)(size_t(8),before+1));
            changePage(Page::Notebook); activate();
            require(positionNote==outcome && choices(state).front().label==subjectOf(first));
            changePage(Page::Radio);
        }
    }
    shiftStarted=GetTickCount64()-60000;shiftIDs=3;
    offerCall(false); activate(); completeDispatchGps(gps::Result::Set);
    selected=choices(state).size()-1; activate();
    require(state==State::Off && !assignedWaypoint && notebook.front().subject==L"End-of-shift report" && notebook.front().outcome.find(L"3 ID checks")!=std::wstring::npos);
    require(!unit && signIn==SignIn::Groups && radioTraffic.front().find(L"17B3, ten-seven")!=std::wstring::npos);
    selected=0;activate();activate();activate();selected=2;activate();
    require(state==State::Available && notebook.empty() && unit==&patrolAudio::callsigns[2]);
    offerCall(false); activate(); completeDispatchGps(gps::Result::Set);
    fileReport(L"Subjects booked."); clearingBookedCall=true;
    completeDispatchGps(gps::Result::Unconfirmed);
    require(state==State::Available && notebook.size()==1 && !assignedWaypoint && !clearingBookedCall);
    require(radioTraffic.front().find(L"17S1. Code four.")!=std::wstring::npos);
    {
        // Accepting while already at the scene: the call moves and dispatch says where to.
        const size_t hitrun=size_t(townStopById("KL-HITRUN")-keyLentoCalls);
        opened=false;menu=Page::Radio;state=State::Available;
        require(dispatch().choose(hitrun));state=State::Offer;selected=0;
        const auto offered=stop().destination;
        officerLocation={offered.x+27.f,offered.y,3.8f};
        activate(survey);
        require(state==State::EnRoute && std::hypot(stop().destination.x-officerLocation.x,stop().destination.y-officerLocation.y)>=200.f);
        require(std::any_of(radioTraffic.begin(),radioTraffic.end(),[](const std::wstring& line){return line.find(L"New location")!=line.npos;}));
        require(closedNotice().rfind(L"New location: ",0)==0 && noticeUntil>GetTickCount64()+4000);
        // A finished call says so once and closes when the officer leaves, without the radio.
        for(bool filed:{false,true}){
            require(dispatch().choose(0));state=State::Scene;gpsStatus=gps::Result::Idle;assignedWaypoint.reset();
            notice.clear();noticeUntil=0;finishedAt.reset();finishTold=false;
            const auto before=notebook.size();const auto cleared=shiftCleared;
            auto running=[](const char*){return patrol::IncidentStatus{L"Shots fired. Resolve the encounter.",true,false,0,1,12};};
            auto done=[](const char*){return patrol::IncidentStatus{L"Suspect down. Dispatch notified.",true,true};};
            updateFinishedCall({900.f,0,0},running);
            require(state==State::Scene && notice.empty());
            updateFinishedCall({0,0,0},done);
            require(notice.find(L"Suspect down. Dispatch notified.")==0 && notice.find(L"Drive away")!=notice.npos);
            notice.clear();
            updateFinishedCall({0,0,0},done);require(notice.empty() && state==State::Scene);
            if(filed){fileReport(L"Suspect down. Dispatch notified.");require(state==State::Reported);}
            updateFinishedCall({140.f,0,0},done);require(state==(filed?State::Reported:State::Scene));
            opened=true;updateFinishedCall({160.f,0,0},done);require(state==(filed?State::Reported:State::Scene));
            opened=false;updateFinishedCall({160.f,0,0},done);
            require(state==State::Available && shiftCleared==cleared+1 && notebook.size()==(std::min)(size_t(8),before+1));
            require(notebook.front().outcome==L"Suspect down. Dispatch notified.");
        }
        // Someone got away: the call stays open however far the search goes, until it is filed.
        auto lookout=[](const char*){return patrol::IncidentStatus{L"Suspect escaped. Dispatch issued a lookout.",true,true,0,0,-1,-1,true};};
        require(dispatch().choose(0));state=State::Scene;finishedAt.reset();finishTold=false;notice.clear();
        updateFinishedCall({0,0,0},lookout);
        require(notice.find(L"File call outcome")!=notice.npos && notice.find(L"Drive away")==notice.npos);
        updateFinishedCall({900.f,0,0},lookout);require(state==State::Scene);
        // Caught far from where it ended: the distance starts again from here.
        updateFinishedCall({1000.f,0,0},[](const char*){return patrol::IncidentStatus{L"Suspect in custody.",true,true};});require(state==State::Scene);
        fileReport(L"Suspect escaped. Dispatch issued a lookout.");updateFinishedCall({1200.f,0,0},lookout);require(state==State::Available);
        notice.clear();noticeUntil=0;
    }
    puts("Five active calls, suspended investigations, distance gating, dispatch timing and shift notebook passed.");
}

#include "menu-host.inc"

int main(int argc,char** argv) {
    try {
        {
            wchar_t tmp[MAX_PATH],path[MAX_PATH];
            require(GetTempPathW(MAX_PATH,tmp) && GetTempFileNameW(tmp,L"frl",0,path));
            HANDLE reader=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,
                nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
            require(reader!=INVALID_HANDLE_VALUE);
            require(appendRecord(path,"start") && appendRecord(path,"after watch"));
            char contents[256]={};
            DWORD used=0;
            require(ReadFile(reader,contents,sizeof(contents)-1,&used,nullptr));
            require(CloseHandle(reader) && DeleteFileW(path));
            require(strstr(contents,"start") && strstr(contents,"after watch"));
            puts("Live log reader received both events.");
        }
        terminal::db.open(L":memory:");
        padSample=[](ULONGLONG){return menuInput::PadSample{};}; // no live controller: keeps every run deterministic
        keys[Select]=VK_RIGHT;
        selectAlt=VK_RETURN;
        selectMouse=VK_LBUTTON;
        gps::Position sample{-2143.64f,-5226.41f,3.51f},value{};
        require(parseXYZ(formatXYZ(sample),value) && sample.x==value.x && sample.y==value.y && sample.z==value.z);
        require(parseXYZ(L" -7  0  +3.25 ",value) && value.x==-7 && value.z==3.25f);
        for(auto invalid:{L"",L"1,2",L"1,,2,3",L"1,2,3,4",L"nan,0,0",L"0 inf 0",L"1 2 3junk",L"1e38 0 0"})
            require(!parseXYZ(invalid,value));
        wasFocused=true;
        replyVariety=false; // Exact reply texts below; dispatch-settings.inc covers the alternates.
        keys[ToolsToggle]=VK_OEM_PERIOD;
        keys[Toggle]=GetPrivateProfileIntW(L"Keyboard",L"Toggle",0,L".\\Florinida FR.ini");
        keys[Down]=VK_DOWN;
        keys[Up]=VK_UP;
        keys[Back]=VK_LEFT;
        if(argc==2) {
            require(!strcmp(argv[1],"larp") || !strcmp(argv[1],"vodka"));
            checkHostMenu(!strcmp(argv[1],"vodka")); return 0;
        }
        MenuPage input{};
        page=&input;
        auto tap=[](UINT key){require(capture(key,true) && capture(key,false)); tick();};
        tap(VK_OEM_PERIOD);
        require(menu==Page::Tools && state==State::Off);
        tap(VK_DOWN); require(selected==1);
        require(capture(VK_DOWN,true) && capture(VK_DOWN,false));
        require(capture(VK_DOWN,true) && capture(VK_DOWN,false));
        tick();tick();require(selected==3);
        tap(VK_UP);tap(VK_UP);
        tap(VK_UP); require(selected==0);
        tap(VK_RETURN);
        require(shown==Tool::Show);
        tap(VK_RETURN);
        require(shown==Tool::None);
        tap(VK_DOWN); tap(VK_RETURN); require(shown==Tool::ShowH);
        tap(VK_UP); tap(VK_RETURN); require(shown==Tool::Show);
        tap(VK_RETURN); require(shown==Tool::None);
        require(choices(state).at(2).tool==Tool::Copy && choices(state).at(3).tool==Tool::CopyH);
        require(formatXYZ({-1,2,3},1.5707963f)==L"-1.000, 2.000, 3.000, 1.570796");
        selected=5;
        activate();
        require(menu==Page::Coordinates);
        require(editKey(VK_OEM_PERIOD,true) && editKey(VK_OEM_PERIOD,false));
        tick();
        require(opened && menu==Page::Coordinates && coordText==L".");
        coordText.clear();
        require(editKey(VK_OEM_MINUS,true) && editKey('2',true) && coordText==L"-2");
        require(editKey('2',false) && editKey(VK_BACK,true) && coordText==L"-");
        require(editKey(VK_BACK,false) && editKey(VK_OEM_MINUS,false) && coordText==L"-");
        activate();
        require(!positionNote.empty() && !moving);
        tap(VK_LEFT); require(menu==Page::Tools);
        require(keys[Toggle]=='T' && !capture(VK_F6,true) && !capture(VK_F6,false));
        tap('T'); require(opened && menu==Page::Radio && state==State::Off);
        tap('T'); require(!opened && state==State::Off);
        tap('T'); require(opened && menu==Page::Radio && state==State::Off);
        tap(VK_OEM_PERIOD); require(opened && menu==Page::Tools);
        tap(VK_OEM_PERIOD); require(!opened && state==State::Off);
        keys[ToolsToggle]=VK_F10;
        require(!capture(VK_OEM_PERIOD,true));
        tap(VK_F10); require(opened && menu==Page::Tools);
        tap(VK_LEFT); require(!opened);
        for(UINT key : {UINT(VK_RETURN),UINT(VK_LBUTTON),UINT(VK_RIGHT)}) {
            opened=false;
            require(!capture(key,true) && !capture(key,false) && keyEvents.empty());
            opened=true;
            require(capture(key,true) && capture(key,false));
            require(keyEvents.size()==1 && keyEvents.front()==Select);keyEvents.clear();
            require(capture(key,true) && keyEvents.size()==1);keyEvents.clear();
            require(capture(key,true) && keyEvents.empty()); // held-key repeat
            require(capture(key,false) && keyEvents.empty());
        }
        keys[Freeze]=VK_F7; keys[Cuff]=VK_F8;
        keys[QuickFreeze]=VK_NUMPAD1; keys[QuickCuff]=VK_NUMPAD2; keys[QuickDrag]=VK_NUMPAD3;
        keys[QuickSeat]=VK_NUMPAD4; keys[QuickMDT]=VK_NUMPAD5; keys[QuickStop]=VK_ADD;
        state=State::Available;
        opened=false;ownsHold=false;phoneRequested=false;
        keys[QuickRadar]=keys[MarkTowKey]=VK_NUMPAD9;keys[FieldAction]=VK_NUMPAD0;
        patrol::focusForTest={patrol::Action::AskID,{14,1},{},L"Request ID",1};
        require(capture('H',true) && capture('H',false) && pendingTalk.ped==patrol::focusForTest.ped);
        patrol::focusForTest.ped={15,1};
        tick();require(!opened);
        patrol::focusForTest.native=true;
        patrol::captureActions=true;patrol::capturedAction.reset();
        require(capture('H',true) && capture('H',false));tick();
        require(opened && menu==Page::Dialogue && patrol::capturedAction &&
                patrol::capturedAction->action==patrol::Action::Talk && patrol::capturedAction->target==patrol::focusForTest.ped);
        closeRadio();releaseHold();
        patrol::captureActions=false;patrol::capturedAction.reset();
        phoneRequested=true;
        require(!capture('H',true) && !capture('H',false) && !pendingTalk.ped.valid());
        phoneRequested=false;
        {
            // 0.7.0: an injured person whose prompt is EMS can still be talked to with H,
            // pinned to that same person; a changed focus opens nothing.
            patrol::focusForTest={patrol::Action::RequestEMS,{16,1},{},L"Call EMS for this person",1};
            patrol::captureActions=true;patrol::capturedAction.reset();
            require(capture('H',true) && capture('H',false) && pendingTalk.ped==patrol::focusForTest.ped);tick();
            require(opened && menu==Page::Dialogue && patrol::capturedAction &&
                    patrol::capturedAction->action==patrol::Action::Talk && patrol::capturedAction->target==decltype(patrol::focusForTest.ped){16,1});
            closeRadio();releaseHold();patrol::capturedAction.reset();
            require(capture('H',true) && capture('H',false));
            patrol::focusForTest.ped={17,1};tick();
            require(!opened && !patrol::capturedAction);
            patrol::focusForTest={patrol::Action::Coroner,{16,1},{},L"Request coroner for this person",1};
            require(!capture('H',true) && !capture('H',false) && !pendingTalk.ped.valid());
            patrol::captureActions=false;
            puts("H talks to the same injured person on an EMS prompt; stale focus and other prompts open nothing.");
        }
        {
            // 0.7.0: after the welfare EMS handoff the page shows the result and End conversation only.
            const decltype(patrol::focusForTest.ped) hurt{16,1};
            patrol::simulatedReply=patrol::Conversation{4101,hurt,L"Pedestrian",L"EMS dispatched. Ambulance en route.",{},0};
            const auto& closing=conversationMenu::choices();
            require(closing.size()==1 && std::wstring_view(closing[0].label)==L"End conversation");
            require(std::wstring_view(conversationMenu::detail())==L"EMS dispatched. Ambulance en route.");
            // A normal page keeps its questions and Run ID by radio.
            patrol::simulatedReply=patrol::Conversation{4102,hurt,L"Pedestrian",L"I'm fine.",{{L"Other questions",1}},0};
            const auto& normal=conversationMenu::choices();
            require(normal.size()==3 && std::wstring_view(normal[0].label)==L"Other questions" &&
                    std::wstring_view(normal[1].label)==L"Run ID by radio" && std::wstring_view(normal[2].label)==L"End conversation");
            patrol::simulatedReply.reset();
            puts("Welfare EMS closing page: dispatch result and End conversation, no ID or second request.");
        }
        {
            // FR's own "H Talk" box sat apart from the native stack. FR now
            // never draws Talk, an H key or a merged ~n~ caption, whatever the rows, while physical H
            // still talks. Test #7: the native Talk row's completion opens that same dialogue, once.
            const auto noTalkCue=[]{
                hud=&captureHud;drawn.clear();paintMenu(testForeground());hud=nullptr;
                return std::none_of(drawn.begin(),drawn.end(),[](const std::wstring& s){
                    return s==L"H" || s==L"Talk" || s.find(L"~n~")!=std::wstring::npos;});
            };
            const auto mask=targetMask;
            patrol::focusForTest={patrol::Action::AskID,{14,1},{},L"Request ID",1};
            for(const unsigned m:{0u,unsigned(patrol::FreezePrompt|patrol::CuffPrompt),
                                  unsigned(patrol::CuffPrompt|patrol::SearchPrompt|patrol::FrozenPrompt),
                                  unsigned(patrol::CuffPrompt|patrol::SearchPrompt|patrol::BookPrompt)}){
                targetMask=m;require(talkPrompt(patrol::focusForTest) && noTalkCue());
            }
            targetMask=mask;
            require(capture('H',true) && capture('H',false) && pendingTalk.ped==patrol::focusForTest.ped);
            pendingTalk={};
            const patrol::FieldHint nativeTalk{patrol::Action::Talk,{14,1},{},nullptr,1};
            patrol::captureActions=true;patrol::capturedAction.reset();
            patrol::nativeTalkForTest=nativeTalk;tick();
            require(opened && menu==Page::Dialogue && patrol::capturedAction &&
                    patrol::capturedAction->action==patrol::Action::Talk && patrol::capturedAction->target==patrol::focusForTest.ped);
            // A late twin while the dialogue is open opens and sends nothing.
            patrol::capturedAction.reset();patrol::nativeTalkForTest=nativeTalk;tick();
            require(opened && menu==Page::Dialogue && !patrol::capturedAction);
            closeRadio();releaseHold();patrol::capturedAction.reset();
            // Another person, a stale generation, the phone, or H rebound: nothing opens.
            patrol::nativeTalkForTest={patrol::Action::Talk,{15,1},{},nullptr,1};tick();
            require(!opened && !patrol::capturedAction);
            patrol::nativeTalkForTest={patrol::Action::Talk,{14,1},{},nullptr,2};tick();
            require(!opened && !patrol::capturedAction);
            phoneRequested=true;patrol::nativeTalkForTest=nativeTalk;tick();
            require(!opened && !patrol::capturedAction);phoneRequested=false;
            keys[FieldAction]='H';patrol::nativeTalkForTest=nativeTalk;tick();
            require(!opened && !patrol::capturedAction);keys[FieldAction]=VK_NUMPAD0;
            // Physical H and the native row in the same tick: one dialogue, one request.
            require(capture('H',true) && capture('H',false));
            patrol::nativeTalkForTest=nativeTalk;tick();
            require(opened && menu==Page::Dialogue && patrol::capturedAction && patrol::capturedAction->action==patrol::Action::Talk);
            patrol::capturedAction.reset();tick();
            require(opened && menu==Page::Dialogue && !patrol::capturedAction && !patrol::nativeTalkForTest.ped.valid());
            closeRadio();releaseHold();patrol::capturedAction.reset();patrol::captureActions=false;
            patrol::focusForTest={};targetMask=mask;
            puts("No FR Talk cue at all; physical H and the native Talk row each open the same dialogue once, never stale.");
        }
        patrol::focusForTest={};
        displayedField={patrol::Action::MarkTowVehicle,{},{30,1},L"Mark for tow",1,true,.5f,.5f};
        require(!capture('H',true) && !capture('H',false));
        hud=&captureHud;drawn.clear();paintMenu(testForeground());hud=nullptr;
        require(std::count(drawn.begin(),drawn.end(),L"Num 9  Mark for tow")==1);
        displayedField.native=false;
        hud=&captureHud;drawn.clear();paintMenu(testForeground());hud=nullptr;
        require(std::count(drawn.begin(),drawn.end(),L"STATUS")==1);
        require(std::count(drawn.begin(),drawn.end(),L"Num 9  Mark for tow")==1);
        keys[MarkTowKey]=VK_NUMPAD7;
        hud=&captureHud;drawn.clear();paintMenu(testForeground());hud=nullptr;
        require(std::count(drawn.begin(),drawn.end(),L"Num 7  Mark for tow")==1);
        keys[MarkTowKey]=VK_NUMPAD9;
        require(!capture('F',true) && !capture(VK_NUMPAD0,true));
        require(capture(VK_NUMPAD9,true) && capture(VK_NUMPAD9,false) && keyEvents.front()==MarkTowKey);
        keyEvents.clear();keys[MarkTowKey]='F';
        for(bool granted:{false,true}){
            displayedField.native=granted;
            require(!capture('F',true) && !capture('F',false) && keyEvents.empty());
            require(!capture(VK_NUMPAD9,true) && !capture(VK_NUMPAD9,false) && keyEvents.empty());
            hud=&captureHud;drawn.clear();paintMenu(testForeground());hud=nullptr;
            require(std::none_of(drawn.begin(),drawn.end(),[](const auto& s){
                return s.find(L"Mark for tow")!=std::wstring::npos || s.find(L"MARK FOR TOW")!=std::wstring::npos;
            }));
        }
        displayedField={};
        {   // Alt-tab: the radio stays on screen and open but takes no keys. Minimised, it closes.
            const bool was=opened;const auto wasPage=menu;
            changePage(Page::Radio);opened=true;tick();
            hud=&captureHud;testElsewhere=true;drawn.clear();tick();
            require(opened && !drawn.empty() && !capture(keys[Down],true) && keyEvents.empty());
            drawn.clear();testMinimized=true;tick();
            require(!opened && drawn.empty());
            testMinimized=testElsewhere=false;hud=nullptr;menu=wasPage;opened=was;tick();
        }
        require(!capture(VK_NUMPAD9,true));
        patrol::radarSeat=true;patrol::captureActions=true;patrol::capturedAction.reset();
        require(capture(VK_NUMPAD9,true) && capture(VK_NUMPAD9,true) && keyEvents.size()==1 && keyEvents.front()==QuickRadar);
        require(capture(VK_NUMPAD9,false));tick();
        require(patrol::capturedAction && patrol::capturedAction->action==patrol::Action::ToggleRadar && !opened);
        patrol::captureActions=false;patrol::capturedAction.reset();
        phoneRequested=true;require(!capture(VK_NUMPAD9,true));phoneRequested=false;
        state=State::Off;require(!capture(VK_NUMPAD9,true));state=State::Available;
        patrol::radarSeat=false;
        keys[MarkTowKey]=VK_NUMPAD9;
        for(bool visible:{false,true}) {
            opened=visible; ownsHold=visible; menu=Page::Radio;
            require(!capture(VK_F7,true) && !capture(VK_F7,false) && keyEvents.empty());
            require(!capture(VK_F8,true) && !capture(VK_F8,false) && keyEvents.empty());
            for(Control c:{QuickFreeze,QuickCuff,QuickDrag,QuickSeat,QuickMDT,QuickStop}) {
                require(capture(keys[c],true) && capture(keys[c],false) && keyEvents.front()==c);keyEvents.clear();
            }
        }
        {
            // 0.7.0 Test #1: Num 6 tackle sends Action::Tackle with no prompt target, closed menu only.
            keys[QuickTackle]=VK_NUMPAD6;
            opened=false;ownsHold=false;menu=Page::Radio;
            patrol::captureActions=true;patrol::capturedAction.reset();
            require(capture(VK_NUMPAD6,true) && capture(VK_NUMPAD6,false) && keyEvents.size()==1 && keyEvents.front()==QuickTackle);
            tick();
            require(patrol::capturedAction && patrol::capturedAction->action==patrol::Action::Tackle &&
                    !patrol::capturedAction->target.valid() && !opened);
            patrol::capturedAction.reset();
            // Num 2 is still the cuff toggle, never a tackle.
            require(capture(VK_NUMPAD2,true) && capture(VK_NUMPAD2,false) && keyEvents.size()==1 && keyEvents.front()==QuickCuff);
            keyEvents.clear();
            // Open radio page: the key is swallowed by the menu but queues no tackle.
            opened=true;ownsHold=true;
            require(capture(VK_NUMPAD6,true) && capture(VK_NUMPAD6,false) && keyEvents.empty());
            opened=false;ownsHold=false;
            // 0.7.0 Test #4: a phone latch no longer swallows Tackle; the press ends the latch.
            phoneRequested=true;
            require(capture(VK_NUMPAD6,true) && capture(VK_NUMPAD6,false) && !phoneRequested && keyEvents.size()==1 && keyEvents.front()==QuickTackle);
            keyEvents.clear();
            state=State::Off;require(!capture(VK_NUMPAD6,true) && keyEvents.empty());state=State::Available;
            ownsHold=true;require(!capture(VK_NUMPAD6,true) && keyEvents.empty());ownsHold=false;
            keys[QuickTackle]=0;require(!capture(VK_NUMPAD6,true) && keyEvents.empty());
            tick();require(!patrol::capturedAction);
            {
                // 0.7.0 Test #3: legacy profile (Tackle on its Num 6 default, Select on Right).
                // Sprinting holds Shift, so keypad 6 reaches the real hook as non-extended
                // VK_RIGHT on scan 0x4D; NumLock off does the same.
                const UINT savedSelect=keys[Select];
                keys[Select]=VK_RIGHT;keys[QuickTackle]=VK_NUMPAD6;
                auto hook=[](UINT vk,bool extended,bool down){
                    KBDLLHOOKSTRUCT k{};k.vkCode=vk;k.scanCode=0x4D;k.flags=extended?LLKHF_EXTENDED:0;
                    return keyInput(HC_ACTION,down?WM_KEYDOWN:WM_KEYUP,reinterpret_cast<LPARAM>(&k))==1;
                };
                opened=false;ownsHold=false;keyEvents.clear();patrol::capturedAction.reset();
                // Press, auto-repeat and release, all as Right: one tackle, paired release.
                require(hook(VK_RIGHT,false,true) && hook(VK_RIGHT,false,true) && keyEvents.size()==1 && keyEvents.front()==QuickTackle);
                require(hook(VK_RIGHT,false,false) && !captured[VK_NUMPAD6] && !captured[VK_RIGHT]);
                tick();
                require(patrol::capturedAction && patrol::capturedAction->action==patrol::Action::Tackle && !opened);
                patrol::capturedAction.reset();
                // Shift released or pressed mid-press: the VK changes, the pair still closes.
                require(hook(VK_RIGHT,false,true) && hook(VK_NUMPAD6,false,false) && !captured[VK_NUMPAD6] && keyEvents.size()==1);
                keyEvents.clear();
                require(hook(VK_NUMPAD6,false,true) && hook(VK_RIGHT,false,false) && !captured[VK_NUMPAD6] && keyEvents.size()==1);
                keyEvents.clear();
                // The dedicated, extended Right arrow is never a tackle and isn't swallowed closed.
                require(!hook(VK_RIGHT,true,true) && !hook(VK_RIGHT,true,false) && keyEvents.empty());
                // Menu open: keypad Right stays menu input (Select), never a tackle.
                opened=true;ownsHold=true;
                hook(VK_RIGHT,false,true);hook(VK_RIGHT,false,false);
                require(std::find(keyEvents.begin(),keyEvents.end(),QuickTackle)==keyEvents.end() && !captured[VK_NUMPAD6]);
                keyEvents.clear();opened=false;ownsHold=false;
                // Editing a binding, Right bound to a closed-menu action, or Tackle moved: no mapping.
                editingControl=QuickTackle;require(physicalKey(VK_RIGHT,0x4D,0,true)==VK_RIGHT);editingControl.reset();
                const UINT savedSeat=keys[QuickSeat];
                keys[QuickSeat]=VK_RIGHT;require(physicalKey(VK_RIGHT,0x4D,0,true)==VK_RIGHT);keys[QuickSeat]=savedSeat;
                keys[QuickTackle]=VK_NUMPAD8;require(physicalKey(VK_RIGHT,0x4D,0,true)==VK_RIGHT);keys[QuickTackle]=VK_NUMPAD6;
                require(physicalKey(VK_RIGHT,0x4B,0,true)==VK_RIGHT && physicalKey(VK_RIGHT,0x4D,0,true)==VK_NUMPAD6);
                // Stale phone latch: the Shift+keypad 6 press is still a tackle and ends the latch.
                phoneRequested=true;
                require(hook(VK_RIGHT,false,true) && !phoneRequested && !tackleDrop);
                require(hook(VK_RIGHT,false,false) && !captured[VK_NUMPAD6] && keyEvents.size()==1 && keyEvents.front()==QuickTackle);
                tick();require(!tackleDrop && patrol::capturedAction && patrol::capturedAction->action==patrol::Action::Tackle);
                patrol::capturedAction.reset();
                keys[Select]=savedSelect;
            }
            {
                // 0.7.0 Test #3 live: Up latched the phone, never closed by PhoneBack; then 15 tackle
                // presses were refused. Default N: Up, stale latch, N -> one tackle, latch gone.
                const UINT savedPhone=keys[Phone],savedSelect=keys[Select];
                keys[Phone]=VK_UP;keys[Select]=VK_RIGHT;keys[QuickTackle]=tackleDefault;
                opened=false;ownsHold=false;state=State::Available;phoneRequested=false;
                keyEvents.clear();patrol::capturedAction.reset();
                require(!capture(VK_UP,true) && !capture(VK_UP,false) && phoneRequested && keyEvents.empty());
                tick();require(phoneRequested && !patrol::capturedAction); // still latched on its own
                require(capture('N',true) && capture('N',false) && !phoneRequested && keyEvents.size()==1 && keyEvents.front()==QuickTackle);
                tick();
                require(patrol::capturedAction && patrol::capturedAction->action==patrol::Action::Tackle &&
                        !patrol::capturedAction->target.valid() && !opened && !phoneCleared);
                patrol::capturedAction.reset();
                // Other shortcuts work again once the latch is gone.
                require(capture(VK_NUMPAD2,true) && capture(VK_NUMPAD2,false) && keyEvents.size()==1 && keyEvents.front()==QuickCuff);
                keyEvents.clear();
                // Num 6 no longer tackles by default, nor does Shift+keypad 6 as Right.
                require(!capture(VK_NUMPAD6,true) && !capture(VK_NUMPAD6,false) && keyEvents.empty());
                require(physicalKey(VK_RIGHT,0x4D,0,true)==VK_RIGHT);
                // Menu open: N is menu input only, never a tackle, and the phone latch is untouched.
                opened=true;ownsHold=true;phoneRequested=false;
                capture('N',true);capture('N',false);
                require(std::find(keyEvents.begin(),keyEvents.end(),QuickTackle)==keyEvents.end() && !captured['N']);
                keyEvents.clear();opened=false;ownsHold=false;
                // Off duty or another menu holding input: still refused, even with the latch set.
                phoneRequested=true;state=State::Off;
                require(!capture('N',true) && !capture('N',false) && keyEvents.empty() && phoneRequested);
                state=State::Available;ownsHold=true;
                require(!capture('N',true) && !capture('N',false) && keyEvents.empty() && phoneRequested);
                ownsHold=false;phoneRequested=false;tackleDrop=nullptr;tick();
                // 0.7.0 Test #4: in a vehicle N is the game's horn/siren (Code 2 -> 3 -> 1). Never taken.
                patrol::simulatedOnFoot=false;keyEvents.clear();patrol::capturedAction.reset();
                require(!capture('N',true) && !capture('N',true) && !capture('N',false) && keyEvents.empty() && !captured['N'] && !tackleDrop);
                opened=true;ownsHold=true;menu=Page::Radio; // radio open: N still reaches the game
                require(!capture('N',true) && !capture('N',false) && keyEvents.empty() && !captured['N']);
                opened=false;ownsHold=false;
                heldPhysical='N';tick();heldPhysical=0;tick(); // polling: no tackle from a held N
                require(!patrol::capturedAction && !tackleDrop);
                // Held from the seat onto foot: no edge, so no tackle until a fresh press.
                heldPhysical='N';tick();patrol::simulatedOnFoot=true;tick();
                require(!patrol::capturedAction);
                heldPhysical=0;tick();
                // Pressed on foot, seated before release: repeats stay swallowed, the release stays paired,
                // and the queued press is not sent from the vehicle.
                require(capture('N',true) && captured['N']);
                patrol::simulatedOnFoot=false;
                require(capture('N',true) && capture('N',false) && !captured['N'] && keyEvents.size()==1);
                tick();require(!patrol::capturedAction);
                // Back on foot: one fresh N is exactly one tackle.
                patrol::simulatedOnFoot=true;keyEvents.clear();
                require(capture('N',true) && capture('N',false) && keyEvents.size()==1);
                tick();require(patrol::capturedAction && patrol::capturedAction->action==patrol::Action::Tackle);
                patrol::capturedAction.reset();tick();require(!patrol::capturedAction);
                keys[Phone]=savedPhone;keys[Select]=savedSelect;
            }
            {
                // 0.7.0 ready stance (CopHolster 0.7.5 behaviour): Z by default, one toggle per fresh press, taken
                // only on foot on FFR's duty outfit with the menu closed; anywhere else Z is the game's.
                static_assert(readyDefault=='Z');
                require(!wcscmp(controlNames[QuickReady],L"QuickReady"));
                const UINT savedSeat=keys[QuickSeat];
                keys[QuickReady]=readyDefault;
                opened=false;ownsHold=false;state=State::Available;phoneRequested=false;
                keyEvents.clear();patrol::capturedAction.reset();patrol::simulatedReady=true;
                // Press, two auto-repeats, release: one event, one toggle request.
                require(capture('Z',true) && capture('Z',true) && capture('Z',true) && capture('Z',false) &&
                        keyEvents.size()==1 && keyEvents.front()==QuickReady && !captured['Z']);
                tick();require(patrol::capturedAction && patrol::capturedAction->action==patrol::Action::ReadyStance);
                patrol::capturedAction.reset();tick();require(!patrol::capturedAction);
                // Release, then a fresh press: the second toggle.
                require(capture('Z',true) && capture('Z',false) && keyEvents.size()==1);
                tick();require(patrol::capturedAction && patrol::capturedAction->action==patrol::Action::ReadyStance);
                patrol::capturedAction.reset();
                // A key held across polled ticks never toggles.
                heldPhysical='Z';tick();tick();heldPhysical=0;tick();require(!patrol::capturedAction);
                // Off the duty outfit or in a vehicle (gate false): Z passes to the game, nothing queued.
                patrol::simulatedReady=false;
                require(!capture('Z',true) && !capture('Z',true) && !capture('Z',false) && keyEvents.empty() && !captured['Z']);
                // Menu open or off duty: never a toggle.
                patrol::simulatedReady=true;opened=true;ownsHold=true;menu=Page::Radio;
                capture('Z',true);capture('Z',false);
                require(std::find(keyEvents.begin(),keyEvents.end(),QuickReady)==keyEvents.end());
                keyEvents.clear();opened=false;ownsHold=false;
                state=State::Off;
                require(!capture('Z',true) && !capture('Z',false) && keyEvents.empty());
                state=State::Available;
                // Pressed on foot, seated before release: the release stays paired, the queued press is not sent.
                require(capture('Z',true) && captured['Z']);
                patrol::simulatedReady=false;
                require(capture('Z',false) && !captured['Z'] && keyEvents.size()==1);
                tick();require(!patrol::capturedAction);
                // Zero disables; an older config's use of Z wins over the new default at startup.
                patrol::simulatedReady=true;keys[QuickReady]=0;
                require(!capture('Z',true) && !capture('Z',false) && keyEvents.empty() && !resolveReadyConflict());
                keys[QuickReady]=readyDefault;keys[QuickSeat]='Z';
                require(resolveReadyConflict() && keys[QuickReady]==0 && keys[QuickSeat]=='Z');
                keys[QuickSeat]=savedSeat;patrol::simulatedReady=false;keyEvents.clear();patrol::capturedAction.reset();
            }
            patrol::captureActions=false;
            puts("Tackle (N default, custom Num 6) queues on foot with the menu closed and ends a stale phone latch; Num 2 stays cuff; off duty, held radio and unbound are ignored.");
        }
        opened=true; ownsHold=true; menu=Page::Radio;
        tap(VK_NUMPAD5); require(opened && menu==Page::MDT);
        terminal::key(VK_TAB); require(terminal::editing());
        require(!editKey(VK_NUMPAD5,true));
        tap(VK_NUMPAD5); require(!opened && menu==Page::Radio);
        tick();
        opened=false; ownsHold=false; phoneRequested=false;
        keys[FleetPickup]='E'; nearPickup=false;
        require(!capture('E',true));
        nearPickup=true; phoneRequested=true; require(!capture('E',true));
        phoneRequested=false; state=State::Off; require(!capture('E',true));
        changePage(Page::Radio); activate(); activate(); require(signIn==SignIn::Station);
        gps::stationRequest.reset();
        selectStationTeleport();
        require(!gps::stationRequest && state==State::Off && positionNote.find(L"Set MotorPool")!=positionNote.npos);
        patrol::init(nullptr,L".\\");
        {
            menu=Page::Locker;
            const auto& options=choices(State::Available);
            require(options.size()>=4 && !wcscmp(options.front().label,L"Key Lento patrol (M)"));
            const auto& jason=options[options.size()-5];
            require(!wcscmp(jason.label,L"Cop Jason") && jason.tool==Tool::PatrolAction &&
                    jason.arg==int(patrol::Action::Wear) && jason.key==0x072b3ff4u);
            const auto& lucia=options[options.size()-4];
            require(!wcscmp(lucia.label,L"Cop Lucia") && lucia.tool==Tool::PatrolAction &&
                    lucia.arg==int(patrol::Action::Wear) && lucia.key==0xd058819fu);
            require(!wcscmp(options[options.size()-3].label,L"Change hat") && !wcscmp(options[options.size()-2].label,L"Vest on / off")); // one shirt, no motorcycles
            require(!wcscmp(options.back().label,L"Restore story character") && !options.back().key);
            menu=Page::Radio;
            puts("Radio locker retained the configured patrol entries and added Jason and Lucia before Restore story character.");
        }
        auto station=patrol::stationArrival();
        require(station.set && patrol::atMotorPool(station.p));
        for(auto status:{State::Off,State::Available,State::Busy,State::Offer,State::EnRoute,State::Scene,State::Reported}) {
            state=status;
            gps::stationRequest.reset();
            selectStationTeleport();
            const auto dest=gps::stationRequest;
            require(dest && dest->x==station.p.x && dest->y==station.p.y && dest->z==station.p.z);
            require(state==status && menu==Page::Radio);
        }
        selected=0;
        puts("Station travel is available in every radio state and handles an unset motor pool.");
        state=State::Available; tap('E'); require(opened && menu==Page::Fleet);
        const auto& fleet=choices(state);
        require(fleet.size()>=2 && fleet[0].tool==Tool::PatrolAction);
        auto firstKey=fleet[0].key;
        tap(VK_DOWN); require(selected==1 && fleet[selected].key && fleet[selected].key!=firstKey);
        menu=Page::Radio;
        state=State::Offer; dispatch().offer(); selected=0;
        activate(); require(state==State::EnRoute); // Even if the test window has no game GPS manager.
        require(contextButton(patrol::EscortPrompt|patrol::SearchPrompt,true).action==patrol::Action::Drag);
        require(contextButton(patrol::EscortPrompt|patrol::SearchPrompt,false).action==patrol::Action::Search);
        require(contextButton(patrol::StopEscortPrompt|patrol::RearRightPrompt,false).action==patrol::Action::Seat);
        require(contextButton(patrol::BookPrompt,true).action==patrol::Action::Book);
        exerciseRadioLayout();
        exerciseRadioRequests();
        exerciseLightingMenu();
        exerciseDispatchSettings();
        exerciseCalls();
        exerciseTerminal();
        exerciseHandheld(); // after the terminal database is open, so the MDT page can paint

        exerciseLicenseDatabase();
        exerciseLicenseWorkflow();
        exerciseCourt();
        exerciseTicket();
        exerciseRadioHotkeys();
        exerciseControllerBindings();
        exerciseRadialDirection();
        exerciseRadioRadial();
        exerciseK9Wheel();
        exerciseK9Radio();
        exerciseRadialInput();
        exerciseFieldCards();
        exerciseStreetRadio();
        puts("Passed Tools navigation, coordinate entry, confirmation, F7/F8 pass-through and acceptance with no GPS manager.");
    } catch (const std::exception& e) {puts(e.what());return 1;}
}
