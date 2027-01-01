// Runs on the radio thread. The patrol fiber publishes only the current custody subject.
namespace terminal {
enum class Screen { Home, Name, Matches, Plate, Registration, Person, Tickets, Violations, TicketForm, Charges, Confirm, EvidenceList, History, Docket, Case, Keyboard, Letters, Booking, BookingReview, PresentedLicense, LicenseCheck, Priors, Warrants, ConfirmWarrant };
enum class Command { ScreenLink, Contact, Find, RunPlate, OpenPerson, OwnedVehicle, Driver, Offense, File, NewTicket, Violation, TicketLimit, TicketSpeed, TicketCrash, TicketRemark, PrintTicket, OpenCase, Back, Group, Append, Erase, Done,
    ToggleCharge, BookingNext, SubmitBooking, ReadAhead, VerifyLicense, RequestWarrant, IssueWarrant, Stay };
using mdt::Text;
struct Item { Text label; Command cmd; Text value; };
struct View { Screen screen; Text value; bool bulletin=false; };
static mdt::Database db;
static std::vector<View> pages;
static std::vector<Item> items;
static Text input, summary, person, plate;
static std::vector<std::pair<Text,Text>> plateDetails;
static bool plateRequested;
struct HeldLicense {
    patrol::PresentedSubject subject;
    Text holder;
    mdt::License document;
};
static std::optional<HeldLicense> heldLicense;
static std::optional<Page> licenseRequestPage;
static void cancelLicenseRequest() {licenseRequestPage.reset();}
static Page licenseReturnPage=Page::Radio;
static void clearLicense() {heldLicense.reset(); licenseRequestPage.reset();}
static void requestLicense(Ped pinned={}) {
    licenseRequestPage=menu;
    patrol::send(patrol::Action::AskID,0,pinned);
    positionNote=L"Requesting identification.";
}
static constexpr const wchar_t* groups[]{L"ABCDEF",L"GHIJKL",L"MNOPQR",L"STUVWX",L"YZ0123",L"456789",L" -"};
static size_t offense;
// The ticket being written, then the printed one until it is served.
struct Draft { size_t violation=0; bool warning=false,crash=false; int limit=0,over=0,remark=0; };
static Draft draft;
struct Paper {
    mdt::Citation form;
    mdt::License card;
    Text make,model,color,officer,signature;
    std::tm when{};
    uint64_t id=0;
    bool filed=false;
    ULONGLONG printed=0,until=0; // slides out from printed on; drawn on screen until then
};
static std::optional<Paper> paper;
static Paper preview; // the form on the desk
static unsigned hearingMinutes=5;
static std::vector<std::pair<Ped,Text>> knownContacts;
static Ped bookingTarget{};
static patrol::BookingForm booking;
static patrol::Action bookingAction=patrol::Action::Book;
static Text bookingName;
static Screen screen(){return pages.back().screen;}
static constexpr Screen desks[]{Screen::Home,Screen::Name,Screen::Plate,Screen::Docket};
static bool atSectionHome(){return !pages.empty() && std::find(std::begin(desks),std::end(desks),screen())!=std::end(desks);}
static unsigned section() {
    for(auto v=pages.rbegin();v!=pages.rend();++v) {
        if(v->screen==Screen::LicenseCheck || v->screen==Screen::PresentedLicense) return 1;
        if(v->screen==Screen::Person || v->screen==Screen::Matches || v->screen==Screen::Name) return 1;
        if(v->screen==Screen::Plate || v->screen==Screen::Registration) return 2;
        if(v->screen==Screen::Case || v->screen==Screen::Docket) return 3;
    }
    return 0;
}
// Shown on foot too: a handed-over license, its check by radio, and the booking desk. The rest is in the car.
static bool onFootScreen() {
    if(pages.empty()) return false;
    switch(screen()) {
        case Screen::PresentedLicense: case Screen::LicenseCheck:
        case Screen::Booking: case Screen::BookingReview: return true;
        default: return false;
    }
}
static bool editing(){return !pages.empty() && (screen()==Screen::Name || screen()==Screen::Plate);}
static void add(Text label,Command cmd,Text value={}){items.push_back({std::move(label),cmd,std::move(value)});}
static void go(Screen next,Text value={}){pages.push_back({next,std::move(value)});}
static uint64_t observedFor(const Text& holder){
    for(const auto& contact:knownContacts)if(contact.second==holder)return patrol::observedCharges(contact.first);
    return 0;
}
static Text strengthOf(const Text& holder,size_t index,uint64_t seen) {
    const auto finding=db.weigh(holder,index,seen);
    return finding.strength()+(finding.missing.empty() || finding.score>=70?Text{}:L". Missing: "+finding.missing);
}
static const violations::Violation& ticketed(){return violations::list[draft.violation];}
static int ticketSpeed(){return ticketed().over?violations::limits[draft.limit]+ticketed().over+draft.over:0;}
static void describeCar(Paper& p) {
    const auto car=db.query("SELECT make,model,color FROM registrations WHERE plate=?",{p.form.plate});
    if(!car.empty()) {p.make=car[0][0];p.model=car[0][1];p.color=car[0][2];}
}
static Paper composeTicket() {
    const auto& v=ticketed();
    Paper p;
    const auto row=db.query("SELECT name,(SELECT coalesce(max(id),0)+1 FROM citations) FROM people WHERE id=?",{person}).at(0);
    const auto now=time(nullptr);
    localtime_s(&p.when,&now);
    p.id=GetTickCount64();
    if(unit)p.officer=unit->label;
    p.form={agency::current().code+(L"-"+Text(6-(std::min)(size_t(6),row[1].size()),L'0'))+row[1],person,plate,v.label,v.code,{},
        agency::current().mdc,violations::remarks[draft.remark],{},draft.warning,v.court && !draft.warning,draft.crash,
        draft.warning?0:v.fine,ticketSpeed(),v.over?violations::limits[draft.limit]:0};
    const auto space=row[0].find(L' ');
    p.card.first=row[0].substr(0,space);
    if(space!=Text::npos)p.card.last=row[0].substr(space+1);
    if(const auto card=db.query("SELECT number,address,dob,expires,sex,height,class FROM license_registry WHERE person=?",{person});!card.empty()) {
        const auto& r=card[0];
        p.card.number=r[0];p.card.address=r[1];p.card.dob=r[2];p.card.expires=r[3];p.card.sex=r[4];p.card.height=r[5];p.card.licenseClass=r[6];
    }
    describeCar(p);
    return p;
}
static void build() {
    items.clear();
    summary.clear();
    plateDetails.clear();
    auto linkTo=[](Text label,Screen next){add(std::move(label),Command::ScreenLink,std::to_wstring(int(next)));};
    switch(screen()) {
        case Screen::PresentedLicense:
            heading=L"DRIVER LICENSE";
            if(heldLicense) add(patrol::mdcInReach()?L"Verify in MDT":L"Verify by radio",Command::VerifyLicense);
            break;
        case Screen::LicenseCheck: {
            heading=L"LICENSE VERIFICATION";
            if(!heldLicense) {summary=L"No ID has been presented this shift.";break;}
            const auto& document=heldLicense->document;
            const bool matches=db.verifyLicense(heldLicense->holder,document);
            summary=matches?L"TRUE  /  Presented ID matches the licensing record.":L"FALSE  /  Presented ID does not match the licensing record.";
            plateDetails={{L"Presented name",document.first+L" "+document.last},{L"License number",document.number},
                {L"Date of birth",document.dob},{L"Expiration",document.expires}};
            if(matches && patrol::mdcInReach()) add(L"Open matched person record",Command::OpenPerson,heldLicense->holder);
            break;
        }
        case Screen::Booking:
            heading=L"JAIL INTAKE / CHARGES";
            summary=bookingName+L" | Select all applicable charges.";
            for(size_t i=0;i<std::size(mdt::offenses);++i)
                if(!mdt::offenses[i].fine) add(Text(booking.charges&(1ull<<i)?L"[x] ":L"[ ] ")+mdt::offenses[i].label,
                    Command::ToggleCharge,std::to_wstring(i));
            add(L"Continue to review",Command::BookingNext);
            break;
        case Screen::BookingReview:
            heading=L"REVIEW BOOKING";
            summary=bookingName+L" | How strong each charge is, from the evidence on file.";
            for(size_t i=0;i<std::size(mdt::offenses);++i)
                if(booking.charges&(1ull<<i)) plateDetails.push_back({mdt::offenses[i].label,
                    strengthOf(std::to_wstring(booking.person),i,patrol::observedCharges(bookingTarget))});
            add(bookingAction==patrol::Action::Book?L"Confirm jail booking":L"Confirm prisoner pickup",Command::SubmitBooking);
            break;
        case Screen::Home:
            heading=L"MOBILE DATA TERMINAL";
            db.resolve(time(nullptr));
            summary=agency::current().area+std::wstring(L" records desk\n")+db.career();
            add(L"Run stopped subject ID",Command::Contact);
            if(heldLicense) add(L"Verify last presented ID",Command::VerifyLicense);
            linkTo(L"Search names",Screen::Name);
            linkTo(L"Run a plate",Screen::Plate);
            linkTo(L"Court docket",Screen::Docket);
            break;
        case Screen::Name: case Screen::Plate:
            heading=screen()==Screen::Name?L"PERSON SEARCH":L"PLATE LOOKUP";
            if(screen()==Screen::Name) {
                add(L"Search by name or ID",Command::Find);
                add(L"Look up driver of vehicle ahead",Command::ReadAhead);
                linkTo(L"On-screen keyboard",Screen::Keyboard);
                add(L"Browse all people",Command::ScreenLink,std::to_wstring(int(Screen::Matches)));
            } else {
                add(L"Run entered plate",Command::RunPlate);
                add(L"Run plate of vehicle ahead",Command::ReadAhead);
                linkTo(L"On-screen keyboard",Screen::Keyboard);
                for(const auto& r:db.query("SELECT plate FROM plates ORDER BY plate"))
                    add(r[0],Command::RunPlate,r[0]);
            }
            break;
        case Screen::Keyboard:
            heading=L"ON-SCREEN KEYBOARD"; summary=input+L"_";
            add(L"Done",Command::Done); add(L"Backspace",Command::Erase);
            for(auto group:groups) add(group==Text(L" -")?L"Space or hyphen":group,Command::Group,group);
            break;
        case Screen::Letters:
            heading=L"CHOOSE CHARACTER"; summary=input+L"_";
            for(wchar_t c:pages.back().value) add(c==L' '?L"Space":Text(1,c),Command::Append,Text(1,c));
            break;
        case Screen::Matches: {
            heading=L"NAME RESULTS";
            auto people=db.query("SELECT id,name FROM people WHERE instr(lower(name),lower(?))>0 OR cast(id as text)=? ORDER BY name,id",{pages.back().value,pages.back().value});
            summary=std::to_wstring(people.size())+L" matching records.";
            for(const auto& r:people) add(r[1]+L"  #"+r[0],Command::OpenPerson,r[0]);
            break;
        }
        case Screen::Registration: {
            heading=L"VEHICLE REGISTRATION";
            if(!pages.back().value.empty())plate=pages.back().value;
            auto r=db.query("SELECT p.id,p.name FROM people p JOIN plates v ON v.owner=p.id WHERE v.plate=?",{plate}).at(0);
            summary=L"Plate "+plate+L" | Registered to "+r[1]+L" #"+r[0];
            const auto report=db.registration(plate);
            const auto observed=[](const Text& value){return value.empty()?Text(L"Unconfirmed"):value;};
            // A live bulletin belongs to this scan, never the permanent registration.
            plateDetails={{L"Insurance",report[0]},{L"Registration",report[1]},{L"Tags",report[2]},{L"BOLO",pages.back().bulletin?L"Active bulletin":report[3]},
                {L"Make",observed(report[4])},{L"Model",observed(report[5])},{L"Color",observed(report[6])},{L"Registered owner",r[1]}};
            add(L"View registered owner",Command::OpenPerson,r[0]);
            add(L"Identify stopped driver",Command::Driver);
            break;
        }
        case Screen::Person: {
            person=pages.back().value;
            db.resolve(time(nullptr));
            auto r=db.query("SELECT name,(SELECT count(*) FROM cases WHERE person=people.id) FROM people WHERE id=?",{person}).at(0);
            const auto counts=db.historyCounts(person);
            heading=L"PERSON RECORD";
            summary=r[0]+L" #"+person+L" | "+r[1]+L" filings";
            if(!plate.empty()) summary+=L" | Plate "+plate;
            plateDetails={{L"Active warrants",counts[3]},{L"Prior convictions",counts[0]},
                          {L"Pending criminal charges",counts[1]},{L"Traffic citations",counts[2]}};
            plateDetails.push_back({L"Written warnings",db.query("SELECT count(*) FROM citations WHERE person=? AND warning=1",{person}).at(0)[0]});
            add(L"Issue a ticket",Command::NewTicket);
            add(L"Give a written warning",Command::NewTicket,L"1");
            linkTo(L"File a criminal charge",Screen::Charges);
            linkTo(L"View case history",Screen::History);
            linkTo(L"Evidence on file",Screen::EvidenceList);
            linkTo(L"Prior convictions",Screen::Priors);
            linkTo(L"Warrant history",Screen::Warrants);
            const auto cars=db.query("SELECT p.plate,trim(coalesce(r.color,'')||' '||coalesce(r.make,'')||' '||coalesce(r.model,'')) "
                "FROM plates p LEFT JOIN registrations r ON r.plate=p.plate WHERE p.owner=? ORDER BY p.plate",{person});
            plateDetails.push_back({L"Registered vehicles",std::to_wstring(cars.size())});
            for(const auto& car:cars)add(L"Owned  "+car[0]+(car[1].empty()?L"":L"  "+car[1]),Command::OwnedVehicle,car[0]);
            break;
        }
        case Screen::Priors: {
            heading=L"PRIOR CONVICTIONS";db.resolve(time(nullptr));
            auto prior=db.query("SELECT id,offense,date(due,'unixepoch','localtime') FROM cases "
                                "WHERE person=? AND fine=0 AND verdict='Guilty' ORDER BY due DESC,id DESC",{person});
            summary=prior.empty()?L"No criminal convictions on file.":L"Select a conviction for the court record.";
            for(const auto& item:prior) add(item[2]+L"  "+item[1]+L"  #"+item[0],Command::OpenCase,item[0]);
            break;
        }
        case Screen::Warrants: {
            heading=L"WARRANT HISTORY";db.resolve(time(nullptr));
            auto list=db.query("SELECT case_id,offense,status FROM person_warrants WHERE person=? "
                               "ORDER BY (status='Active') DESC,issued DESC,case_id DESC",{person});
            summary=list.empty()?L"No warrants on file.":L"Select a warrant to view its criminal case.";
            for(const auto& w:list) add(w[2]+L"  /  "+w[1]+L"  #"+w[0],Command::OpenCase,w[0]);
            break;
        }
        case Screen::ConfirmWarrant:
            heading=L"REQUEST ARREST WARRANT";
            summary=L"Record a court warrant for criminal case #"+pages.back().value+L"?";
            add(L"Confirm warrant request",Command::IssueWarrant,pages.back().value);
            add(L"Back",Command::Back);
            break;
        case Screen::Tickets:
            heading=draft.warning?L"WRITTEN WARNING":L"TRAFFIC CITATION";
            summary=draft.warning?L"Minor violations only. No fine and no court.":L"Choose the kind of violation.";
            if(const int seen=patrol::seenViolation();seen>=0 && (violations::list[seen].warn || !draft.warning))
                add(Text(L"You saw: ")+violations::list[seen].label+(draft.warning?Text{}:L"  $"+std::to_wstring(violations::list[seen].fine)),
                    Command::Violation,std::to_wstring(seen));
            for(size_t g=0;g<std::size(violations::groups);++g)add(violations::groups[g],Command::ScreenLink,
                std::to_wstring(int(Screen::Violations))+L" "+std::to_wstring(g));
            break;
        case Screen::Violations: {
            const auto group=violations::Group(std::stoi(pages.back().value));
            heading=violations::groups[size_t(group)];
            for(size_t i=0;i<std::size(violations::list);++i) {
                const auto& v=violations::list[i];
                if(v.group==group && (v.warn || !draft.warning))
                    add(Text(v.label)+(draft.warning?Text{}:L"  $"+std::to_wstring(v.fine)+(v.court?L"  Court":L"")),Command::Violation,std::to_wstring(i));
            }
            break;
        }
        case Screen::TicketForm: {
            const auto& v=ticketed();
            heading=draft.warning?L"WRITTEN WARNING":L"TRAFFIC CITATION";
            preview={}; // never another driver's form if the records fail
            preview=composeTicket();
            add(L"Print",Command::PrintTicket);
            if(v.over) {
                add(L"Posted limit: "+std::to_wstring(violations::limits[draft.limit])+L" mph",Command::TicketLimit);
                add(L"Speed: "+std::to_wstring(ticketSpeed())+L" mph",Command::TicketSpeed);
            }
            add(draft.crash?L"Crash: Yes":L"Crash: No",Command::TicketCrash);
            add(Text(L"Comments: ")+violations::remarks[draft.remark],Command::TicketRemark);
            break;
        }
        case Screen::Charges:
            heading=L"CRIMINAL CHARGE";
            for(size_t i=0;i<std::size(mdt::offenses);++i)
                if(!mdt::offenses[i].fine) add(mdt::offenses[i].label,Command::Offense,std::to_wstring(i));
            break;
        case Screen::EvidenceList: {
            heading=L"EVIDENCE ON FILE";
            const auto list=db.query("SELECT what,place,collected,photo,lawful,witness,used IS NOT NULL,kind FROM evidence WHERE person=? ORDER BY at DESC",{person});
            summary=list.empty()?L"No evidence for this person.":L"What the court will see. Used evidence belongs to an earlier arrest.";
            for(const auto& e:list) {
                Text status=e[5]==L"1"?L"Statement":e[4]!=L"1"?L"Thrown out":e[2]==L"1"?L"Collected":L"Not collected";
                if(e[3]==L"1")status+=L", on camera";
                if(e[6]==L"1")status+=L", used";
                add(e[0]+L" "+e[1]+L"  /  "+status,Command::Stay);
            }
            break;
        }
        case Screen::Confirm: {
            heading=L"REVIEW FILING";
            auto name=db.query("SELECT name FROM people WHERE id=?",{person}).at(0)[0];
            summary=name+L" #"+person+L" | "+mdt::offenses[offense].label+L" | "+strengthOf(person,offense,observedFor(person));
            if(!plate.empty()) summary+=L" | "+plate;
            add(L"Confirm and schedule hearing",Command::File);
            break;
        }
        case Screen::History: case Screen::Docket: {
            heading=screen()==Screen::History?L"PERSON CASE HISTORY":L"COURT DOCKET";
            db.resolve(time(nullptr));
            const bool all=screen()==Screen::Docket;
            auto cases=db.query("SELECT id,offense,verdict FROM cases WHERE ?='' OR person=? ORDER BY id DESC",
                {all?L"":person,person});
            summary=cases.empty()?L"No cases on file.":L"Select a case for its hearing and result.";
            for(auto& r:cases) add(L"#"+r[0]+L"  "+r[1]+L" / "+r[2],Command::OpenCase,r[0]);
            break;
        }
        case Screen::Case: {
            const Text& id=pages.back().value;
            db.resolve(time(nullptr));
            auto r=db.query("SELECT name,person,plate,offense,fine,evidence,strftime('%Y-%m-%d %H:%M',due,'unixepoch','localtime'),verdict "
                "FROM cases JOIN people ON people.id=cases.person WHERE cases.id=?",{id}).at(0);
            heading=L"COURT CASE #"+id;
            summary=r[0]+L" #"+r[1]+L" | "+r[3]+L" | "+r[5]+L" | Hearing "+r[6]+L" | "+r[7];
            if(r[4]!=L"0") summary+=L" | "+(r[7]==L"Not guilty"?Text(L"Fine waived"):L"$"+r[4]+(r[7]==L"Guilty"?L" assessed":r[7]==L"Pending"?L" proposed":L""));
            if(const auto more=db.query("SELECT score,missing,sentence FROM case_details WHERE case_id=?",{id});!more.empty()) {
                const auto& d=more[0];
                if(r[7]==L"Guilty")summary+=L" | Sentence: "+d[2];
                else if(r[7]==L"Not guilty")summary+=L" | Why: "+(d[1].empty()?Text(L"the jury had doubts"):L"missing "+d[1]);
                else summary+=L" | Case strength "+d[0]+L" of 100";
            }
            if(!r[2].empty()) summary+=L" | Plate "+r[2];
            auto warrants=db.query("SELECT status FROM person_warrants WHERE case_id=?",{id});
            if(!warrants.empty()) summary+=L" | Warrant "+warrants[0][0];
            linkTo(L"Refresh case status",Screen::Case);
            if(warrants.empty() && r[4]==L"0" && r[7]==L"Pending") add(L"Request arrest warrant",Command::RequestWarrant,id);
            break;
        }
    }
    if(items.empty()) add(L"Back",Command::Back);
}
static void refresh() {
    cancelLicenseRequest();
    rows.clear();
    selected=0;
    positionNote.clear();
    try {
        db.open(directory+L"Florinida FR-records.sqlite3");
        build();
    } catch(const std::exception&) {
        items.clear();
        heading=L"MOBILE DATA TERMINAL";
        summary=L"Records unavailable. Check that the mods folder is writable, then reopen the MDT.";
        add(L"Back",Command::Back);
    }
    for(const auto& i:items) rows.push_back({i.label.c_str(),{}, "",Tool::Terminal});
}
static void open() {
    plateRequested=false;
    pages={{Screen::Home,{}}};
    plate.clear(); person.clear(); input.clear();
    refresh();
}
static bool back() {
    plateRequested=false;
    if(pages.size()==1 && screen()==Screen::PresentedLicense) {
        if(heldLicense && heldLicense->subject.fromWorld) {closeRadio();return true;}
        changePage(licenseReturnPage); return true;
    }
    if(pages.size()<=1) return false;
    const bool leavingRegistration=screen()==Screen::Registration;
    pages.pop_back();
    if(leavingRegistration){
        plate.clear();
        for(auto it=pages.rbegin();it!=pages.rend();++it)
            if(it->screen==Screen::Registration){plate=it->value;break;}
    }
    if(screen()==Screen::Home) {plate.clear();person.clear();}
    refresh();
    return true;
}
static Text identifyContact(Ped ped) {
    if(!ped.valid()) return {};
    for(const auto& contact:knownContacts) if(contact.first==ped) return contact.second;
    auto token=db.query("SELECT hex(randomblob(16))").at(0)[0];
    const auto known=patrol::identityOf(ped);
    auto id=db.identify(token,false,known.first+L" "+known.last);
    knownContacts.emplace_back(ped,id);
    return id;
}
static void runLicense(bool byRadio=false);
static void receiveLicense(const patrol::PresentedSubject& subject) {
    if(subject.fromWorld) {
        if(opened || ownsHold || phoneRequested || state==State::Off || !gameFocused() || !subject.ped.valid() || !subject.token)return;
        toggle(Page::Patrol);
        if(!opened)return;
        licenseRequestPage=menu;
    }
    auto from=std::exchange(licenseRequestPage,std::nullopt);
    if(!from || !opened || *from!=menu || state==State::Off || !subject.ped.valid() || !subject.token) return;
    const bool byRadio=menu==Page::Dialogue;
    if(byRadio){
        if(!conversationMenu::acceptID(subject.ped))return;
        conversationMenu::idDue=0;
    }
    try {
        db.open(directory+L"Florinida FR-records.sqlite3");
        auto holder=identifyContact(subject.ped);
        auto document=db.presentLicense(holder,subject.male,10,patrol::identityOf(subject.ped));
        heldLicense=HeldLicense{subject,std::move(holder),std::move(document)};
        record(subject.portrait?"MDT / license presented / portrait acquired":"MDT / license presented / portrait unavailable");
        if(byRadio){runLicense(true);return;}
        if(menu!=Page::MDT) {
            licenseReturnPage=menu;
            menu=Page::MDT;
            pages.clear(); plate.clear(); person.clear(); plateRequested=false;
        }
        if(pages.empty() || screen()!=Screen::PresentedLicense) go(Screen::PresentedLicense);
        refresh();
    } catch(const std::exception&) {
        positionNote=L"Could not retrieve the presented license. Try again.";
        if(byRadio)conversationMenu::idReadout=positionNote;
    }
}
static void beginBooking(patrol::Action action,Ped displayed={}) {
    const auto ped=patrol::bookingSubject();
    auto fail=[](const wchar_t* text){ if(opened) positionNote=text; else inform(text); };
    if(!ped.valid() || (displayed.valid() && ped!=displayed)) {fail(L"Select a cuffed prisoner before booking.");return;}
    try {
        db.open(directory+L"Florinida FR-records.sqlite3");
        auto id=identifyContact(ped);
        auto name=db.query("SELECT name FROM people WHERE id=?",{id}).at(0)[0];
        if(!opened) {toggle(Page::MDT); if(!opened) return;}
        menu=Page::MDT; bookingTarget=ped; bookingAction=action;
        booking={std::stoll(id),0,hearingMinutes}; bookingName=name+L" #"+id;
        pages={{Screen::Booking,{}}};
        refresh();
    } catch(const std::exception&) {fail(L"Booking records unavailable. Check the MDT database and retry.");}
}
static void runLicense(bool byRadio){
    if(!heldLicense)return;
    const auto& card=*heldLicense;
    const auto name=card.document.first+L" "+card.document.last;
    const auto matched=db.verifyLicense(card.holder,card.document);
    Text line=L"Dispatch to patrol. "+name+L". ";
    Text count;
    if(matched){
        line+=L"License confirmed. ";
        db.resolve(time(nullptr)); // a hearing already due closes its warrant, as on the person page
        count=db.historyCounts(card.holder).back();
        line+=count==L"0"?L"No active warrants.":(count==L"1"?L"One active warrant on file.":count+L" active warrants on file.");
    }else line+=L"The presented ID does not match the licensing record.";
    logTransmission(line);
    radioAudio.offer(line,true,patrolAudio::licenseScript(card.document.first,card.document.last,matched,count));
    ++shiftIDs;
    if(byRadio)conversationMenu::idReadout=std::move(line);
    else go(Screen::LicenseCheck);
}
// Run once per explicit lookup. Opening an existing record, repainting the
// MDT and the continuous ALPR feed must never generate radio chatter.
static void checkPlate(const Text& key,const patrol::PlateScan& scan={}) {
    const auto owner=db.identify(key,true);
    const auto record=db.registration(key,scan.make,scan.model,scan.color);
    db.resolve(time(nullptr)); // a hearing already due closes its warrant, as on the person page
    const auto warrants=db.historyCounts(owner).back();
    const auto license=db.query("SELECT date(expires)>=date('now') FROM license_registry WHERE person=?",{owner});
    Text reply;
    if(scan.reportedStolen)reply=L"Vehicle reported stolen. ";
    const bool bulletin=scan.bulletin || record[3]==L"Active bulletin";
    if(bulletin)reply+=L"Active bulletin on this plate. ";
    if(record[2]==L"Expired")reply+=L"Tags expired. ";
    if(record[1]==L"Active" && record[0]==L"Insured") {
        if(reply.empty())reply=L"Plate comes back clear. ";
        reply+=L"Registration and insurance are valid. ";
    } else {
        reply+=record[1]==L"Active"?L"Registration active. ":L"Registration suspended. ";
        reply+=record[0]==L"Insured"?L"Insurance valid. ":L"Insurance lapsed. ";
    }
    reply+=warrants==L"0"?L"No warrants on the registered owner.":L"Registered owner has an active warrant.";
    if(!license.empty())reply+=license.front().front()==L"1"?L" License valid.":L" License expired.";
    logTransmission(L"Plate "+key+L". "+reply);
    auto spoken=patrolAudio::phoneticPlate(key);
    if(!spoken.empty() && language::selected){ // "Adam, Boy" is English: letter by letter in other languages
        spoken.clear();
        for(auto c:key)if(iswalnum(c))spoken+=(spoken.empty()?L"":L", ")+std::wstring(1,c);
    }
    if(!spoken.empty()) {
        using patrolAudio::LicenseState;
        const auto status=license.empty()?LicenseState::Unknown:
            license.front().front()==L"1"?LicenseState::Valid:LicenseState::Expired;
        radioAudio.offer(L"Copy, stand by for plate check. "+spoken+L". "+reply,false,
            patrolAudio::plateScript(key,{scan.reportedStolen,bulletin,record[2]==L"Expired",
                record[1]==L"Active",record[0]==L"Insured",warrants!=L"0",status}));
    }
}
// The form fills itself in. With a driver it is carried over and signed; a parked car gets it at once.
static void writeTicket() {
    const auto& v=ticketed();
    Ped driver{};
    for(const auto& contact:knownContacts)if(contact.second==person)driver=contact.first;
    const bool leave=!driver.valid() && v.group==violations::Group::Parking;
    if(leave && paper && !paper->filed) {positionNote=L"Serve the ticket you printed first. Both would get the same number.";return;}
    if(leave && plate.empty()) {positionNote=L"Run the parked car's plate first.";return;}
    if(!driver.valid() && !leave) {positionNote=L"This is not the person you stopped. Ask the driver for ID, then write it from their record.";return;}
    Paper p=composeTicket();
    if(leave) {
        p.form.status=L"Left on the vehicle";
        const auto id=db.fileCitation(p.form,time(nullptr),hearingMinutes);
        record("Ticket / left on the vehicle");
        while(screen()!=Screen::Person)pages.pop_back();
        if(!id.empty())go(Screen::Case,id);
        refresh(); positionNote=L"Ticket left on the vehicle.";
        return;
    }
    const auto refused=patrol::printTicket({p.id,driver,draft.warning,p.form.court});
    if(!refused.empty()) {positionNote=refused;return;}
    p.printed=GetTickCount64();p.until=p.printed+patrolAudio::printLines*patrolAudio::printLineMs+2500;
    paper=std::move(p);
    cuffAudio.print();
    record(draft.warning?"Ticket / warning printed":"Ticket / citation printed");
    closeRadio();
    inform(draft.warning?L"Warning printed. Take it to the driver, then choose Serve on the wheel.":
                         L"Ticket printed. Take it to the driver, then choose Serve on the wheel.");
}
static void receiveEvidence(const patrol::EvidenceEvent& e) {
    const bool filmed=e.photo || (bodyCam.on && e.kind); // the body camera saw it too
    try {
        db.open(directory+L"Florinida FR-records.sqlite3");
        db.addEvidence({e.token,identifyContact(e.person),e.kind,e.what,e.place,agency::current().code,e.collected,filmed,e.lawful,e.witness},time(nullptr));
        char line[200];sprintf_s(line,"Evidence / %.80ls %.40ls%s%s%s",e.what.c_str(),e.place.c_str(),e.collected?" / bagged":"",filmed?" / on camera":"",e.lawful?"":" / unlawful search");
        record(line);
    } catch(const std::exception&) {inform(L"The evidence could not be saved. Check the MDT database.");}
}
// What happened at the window. A ticket counts only once it was served.
static void receiveTicket(const patrol::TicketEvent& event) {
    if(!paper || paper->id!=event.id || paper->filed)return;
    using Step=patrol::TicketEvent::Step;
    auto& p=*paper;
    if(event.step==Step::Void) {record("Ticket / void");paper.reset();return;}
    try {
        db.open(directory+L"Florinida FR-records.sqlite3");
        if(event.step==Step::Printed) { // where the stop is, and the car the script reads the plate of
            p.form.street=event.street;
            if(p.form.plate.empty()) {
                p.form.plate=event.plate;
                p.form.plate.erase(std::remove(p.form.plate.begin(),p.form.plate.end(),L' '),p.form.plate.end());
                describeCar(p);
            }
            return;
        }
        p.until=GetTickCount64()+8000;
        if(event.step==Step::Asked)return;
        p.signature=event.step==Step::Refused?Text(L"REFUSED TO SIGN"):p.card.first+L" "+p.card.last;
        p.form.status=event.step==Step::Refused?L"Refused to sign":L"Signed";
        db.fileCitation(p.form,time(nullptr),hearingMinutes);
        p.filed=true;
        record(event.step==Step::Refused?"Ticket / served, refused to sign":"Ticket / served and signed");
    } catch(const std::exception&) {inform(L"The ticket could not be saved. Check the MDT database.");paper.reset();}
}
static void choose() {
    auto item=items.at(selected);
    try {
        switch(item.cmd) {
            case Command::ToggleCharge: {
                booking.charges^=1ull<<std::stoul(item.value);
                auto row=selected; refresh(); selected=(std::min)(row,items.size()-1); return;
            }
            case Command::BookingNext:
                if(!booking.charges) {positionNote=L"Select at least one charge.";return;}
                go(Screen::BookingReview);
                break;
            case Command::SubmitBooking: {
                auto failure=patrol::submitBooking(bookingAction,bookingTarget,booking);
                if(!failure.empty()) {positionNote=std::move(failure);return;}
                changePage(Page::Patrol); positionNote=L"Request sent. Awaiting intake confirmation.";return;
            }
            case Command::ScreenLink: {
                auto next=Screen(std::stoi(item.value));
                if(next==Screen::Name || next==Screen::Plate) {input.clear();plate.clear();}
                if(next!=Screen::Case) go(next,item.value.find(L' ')==Text::npos?Text{}:item.value.substr(item.value.find(L' ')+1));
                break;
            }
            case Command::Contact: case Command::Driver: {
                const auto current=patrol::recordsSubject();
                if(!current.valid()){positionNote=L"Stop or cuff a subject first, or use Ask for ID beside a civilian.";return;}
                if(!heldLicense || heldLicense->subject.ped!=current) {requestLicense(current);return;}
                runLicense(); break;
            }
            case Command::VerifyLicense: if(heldLicense) runLicense(); break;
            case Command::RequestWarrant: go(Screen::ConfirmWarrant,item.value);break;
            case Command::IssueWarrant: {
                const auto holder=db.query("SELECT person FROM cases WHERE id=?",{item.value});
                if(!holder.empty()) db.issueWarrant(holder.front().front(),item.value,time(nullptr));
                pages.pop_back();break;
            }
            case Command::Find: go(Screen::Matches,input); break;
            case Command::ReadAhead:
                plateRequested=true;
                patrol::send(patrol::Action::ReadPlate);
                positionNote=L"Reading the vehicle ahead.";
                return;
            case Command::RunPlate: {
                Text key=item.value.empty()?input:item.value;
                key.erase(std::remove(key.begin(),key.end(),L' '),key.end());
                if(key.empty() || key.size()>12){positionNote=L"Enter 1 to 12 plate characters.";return;}
                checkPlate(key); plate=key;
                go(Screen::Registration,plate); break;
            }
            case Command::OwnedVehicle: go(Screen::Registration,item.value);break;
            case Command::OpenPerson: go(Screen::Person,item.value); break;
            case Command::Offense: offense=std::stoul(item.value); go(Screen::Confirm);break;
            case Command::Stay: return;
            case Command::NewTicket: draft={}; draft.warning=!item.value.empty(); go(Screen::Tickets);break;
            case Command::Violation: draft.violation=std::stoul(item.value); draft.over=0; go(Screen::TicketForm);break;
            case Command::TicketLimit: case Command::TicketSpeed: case Command::TicketCrash: case Command::TicketRemark: {
                if(item.cmd==Command::TicketLimit)draft.limit=(draft.limit+1)%int(std::size(violations::limits));
                else if(item.cmd==Command::TicketSpeed)draft.over=(draft.over+(ticketed().span>10?5:1))%ticketed().span;
                else if(item.cmd==Command::TicketCrash)draft.crash=!draft.crash;
                else draft.remark=(draft.remark+1)%int(std::size(violations::remarks));
                const auto row=selected; refresh(); selected=row; return;
            }
            case Command::PrintTicket: writeTicket(); return;
            case Command::File: {
                auto id=db.file(person,plate,offense,observedFor(person),time(nullptr),hearingMinutes);
                while(screen()!=Screen::Person) pages.pop_back();
                go(Screen::Case,id);
                break;
            }
            case Command::Group: go(Screen::Letters,item.value);break;
            case Command::Append: if(input.size()<48) input+=item.value;pages.pop_back();break;
            case Command::Erase: if(!input.empty()) input.pop_back();break;
            case Command::Done: pages.pop_back();break;
            case Command::OpenCase: go(Screen::Case,item.value);break;
            case Command::Back: if(!back()) changePage(Page::Radio);return;
        }
        refresh();
    } catch(const std::exception&) {positionNote=L"Records request failed. Check storage and retry.";}
}
static void receivePlate(const patrol::PlateScan& scan) {
    if(state==State::Off)return;
    if(!scan.radioOnly && (!std::exchange(plateRequested,false) || !opened || menu!=Page::MDT || (screen()!=Screen::Plate && screen()!=Screen::Name)))return;
    try {
        Text key=scan.plate;
        key.erase(std::remove(key.begin(),key.end(),L' '),key.end());
        if(key.empty()) {positionNote=L"No readable plate. Enter the visible plate manually.";return;}
        db.open(directory+L"Florinida FR-records.sqlite3");
        if(!scan.radioOnly && screen()==Screen::Name) { // the driver's own record, the one their ID will show
            if(!scan.driver.valid()) {positionNote=L"Nobody is driving the vehicle ahead.";return;}
            go(Screen::Person,identifyContact(scan.driver));
            refresh();
            return;
        }
        checkPlate(key,scan);
        if(scan.radioOnly)return;
        plate=key;
        go(Screen::Registration,plate);
        pages.back().bulletin=scan.bulletin;
        refresh();
    } catch(const std::exception&) {
        if(scan.radioOnly)inform(L"Dispatch could not check the registration.");
        else positionNote=L"Could not open the vehicle registration.";
    }
}
static const wchar_t* detail() {
    if(editing() && items.size() && items.front().cmd!=Command::Back) {
        static Text entry;
        entry=(screen()==Screen::Name?L"Name or record number: ":L"Type the plate you can see: ")+input+L"_";
        return entry.c_str();
    }
    return summary.c_str();
}
static bool key(UINT vk) {
    if(vk==VK_TAB && atSectionHome()) {
        auto next=desks[(section()+1)%std::size(desks)];
        open();
        if(next!=Screen::Home) {go(next);refresh();}
        return true;
    }
    if(!editing()) return false;
    if(vk==VK_BACK) {if(!input.empty()) input.pop_back();}
    else {
        wchar_t c=0;
        if((vk>='A' && vk<='Z') || (vk>='0' && vk<='9')) c=static_cast<wchar_t>(vk);
        else if(vk>=VK_NUMPAD0 && vk<=VK_NUMPAD9) c=static_cast<wchar_t>(L'0'+vk-VK_NUMPAD0);
        else if(vk==VK_SPACE) c=L' ';
        else if(vk==VK_OEM_MINUS) c=L'-';
        else return false;
        if(input.size()<48) input+=c;
    }
    positionNote.clear(); selected=0; return true;
}
}
