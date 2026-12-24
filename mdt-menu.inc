// Runs on the radio thread. The patrol fiber publishes only the current custody subject.
namespace terminal {
enum class Screen { Home, Name, Matches, Plate, Registration, Person, Tickets, Charges, Proof, Confirm, History, Docket, Case, Keyboard, Letters, Booking, BookingEvidence, BookingReview, PresentedLicense, LicenseCheck, Priors, Warrants, ConfirmWarrant };
enum class Command { ScreenLink, Contact, Find, RunPlate, OpenPerson, OwnedVehicle, Driver, Offense, Proof, File, OpenCase, Back, Group, Append, Erase, Done,
    ToggleCharge, BookingNext, BookingProof, SubmitBooking, ReadAhead, VerifyLicense, RequestWarrant, IssueWarrant };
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
static size_t offense, proof;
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
static bool editing(){return !pages.empty() && (screen()==Screen::Name || screen()==Screen::Plate);}
static void add(Text label,Command cmd,Text value={}){items.push_back({std::move(label),cmd,std::move(value)});}
static void go(Screen next,Text value={}){pages.push_back({next,std::move(value)});}
static unsigned observedFor(const Text& holder){
    for(const auto& contact:knownContacts)if(contact.second==holder)return patrol::observedCharges(contact.first);
    return 0;
}
static void build() {
    items.clear();
    summary.clear();
    plateDetails.clear();
    auto linkTo=[](Text label,Screen next){add(std::move(label),Command::ScreenLink,std::to_wstring(int(next)));};
    switch(screen()) {
        case Screen::PresentedLicense:
            heading=L"DRIVER LICENSE";
            if(heldLicense) add(L"Verify in MDT",Command::VerifyLicense);
            break;
        case Screen::LicenseCheck: {
            heading=L"LICENSE VERIFICATION";
            if(!heldLicense) {summary=L"No ID has been presented this shift.";break;}
            const auto& document=heldLicense->document;
            const bool matches=db.verifyLicense(heldLicense->holder,document);
            summary=matches?L"TRUE  /  Presented ID matches the licensing record.":L"FALSE  /  Presented ID does not match the licensing record.";
            plateDetails={{L"Presented name",document.first+L" "+document.last},{L"License number",document.number},
                {L"Date of birth",document.dob},{L"Expiration",document.expires}};
            if(matches) add(L"Open matched person record",Command::OpenPerson,heldLicense->holder);
            break;
        }
        case Screen::Booking:
            heading=L"JAIL INTAKE / CHARGES";
            summary=bookingName+L" | Select all applicable charges.";
            for(size_t i=0;i<std::size(mdt::offenses);++i)
                if(!mdt::offenses[i].fine) add(Text(booking.charges&(1u<<i)?L"[x] ":L"[ ] ")+mdt::offenses[i].label,
                    Command::ToggleCharge,std::to_wstring(i));
            add(L"Continue to evidence",Command::BookingNext);
            break;
        case Screen::BookingEvidence: {
            const auto index=std::stoul(pages.back().value);
            heading=L"JAIL INTAKE / EVIDENCE";
            summary=Text(mdt::offenses[index].label)+L" | Select the evidence for this charge.";
            if(*mdt::offenses[index].observation && (patrol::observedCharges(bookingTarget)&(1u<<index)))
                add(mdt::offenses[index].observation,Command::BookingProof,L"3");
            for(size_t i=0;i<std::size(mdt::evidence);++i) add(mdt::evidence[i],Command::BookingProof,std::to_wstring(i));
            break;
        }
        case Screen::BookingReview:
            heading=L"REVIEW BOOKING";
            summary=bookingName;
            for(size_t i=0;i<std::size(mdt::offenses);++i)
                if(booking.charges&(1u<<i)) plateDetails.push_back({mdt::offenses[i].label,mdt::basis(i,(booking.proof>>(2*i))&3u)});
            add(bookingAction==patrol::Action::Book?L"Confirm jail booking":L"Confirm prisoner pickup",Command::SubmitBooking);
            break;
        case Screen::Home:
            heading=L"MOBILE DATA TERMINAL";
            summary=L"Key Lento records desk";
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
            linkTo(L"Issue a ticket",Screen::Tickets);
            linkTo(L"File a criminal charge",Screen::Charges);
            linkTo(L"View case history",Screen::History);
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
        case Screen::Tickets: case Screen::Charges:
            heading=screen()==Screen::Tickets?L"CITATION":L"CRIMINAL CHARGE";
            for(size_t i=0;i<std::size(mdt::offenses);++i) {
                auto& o=mdt::offenses[i];
                if((o.fine>0)==(screen()==Screen::Tickets))
                    add(Text(o.label)+(o.fine?L"  $"+std::to_wstring(o.fine):L""),Command::Offense,std::to_wstring(i));
            }
            break;
        case Screen::Proof:
            heading=L"EVIDENCE";
            summary=Text(mdt::offenses[offense].label)+L" | Select evidence.";
            if(*mdt::offenses[offense].observation && (observedFor(person)&(1u<<offense)))
                add(mdt::offenses[offense].observation,Command::Proof,L"3");
            for(size_t i=0;i<std::size(mdt::evidence);++i) add(mdt::evidence[i],Command::Proof,std::to_wstring(i));
            break;
        case Screen::Confirm: {
            heading=L"REVIEW FILING";
            auto name=db.query("SELECT name FROM people WHERE id=?",{person}).at(0)[0];
            summary=name+L" #"+person+L" | "+mdt::offenses[offense].label+L" | "+mdt::basis(offense,proof);
            if(mdt::offenses[offense].fine) summary+=L" | $"+std::to_wstring(mdt::offenses[offense].fine);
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
            if(r[4]!=L"0") summary+=L" | "+(r[7]==L"Not guilty"?Text(L"Fine waived"):L"$"+r[4]+(r[7]==L"Guilty"?L" assessed":L" proposed"));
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
    auto id=db.identify(token,false);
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
        auto document=db.presentLicense(holder,subject.male);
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
        booking={std::stoll(id),0,0,hearingMinutes}; bookingName=name+L" #"+id;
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
    const auto spoken=patrolAudio::phoneticPlate(key);
    if(!spoken.empty()) {
        using patrolAudio::LicenseState;
        const auto status=license.empty()?LicenseState::Unknown:
            license.front().front()==L"1"?LicenseState::Valid:LicenseState::Expired;
        radioAudio.offer(L"Copy, stand by for plate check. "+spoken+L". "+reply,false,
            patrolAudio::plateScript(key,{scan.reportedStolen,bulletin,record[2]==L"Expired",
                record[1]==L"Active",record[0]==L"Insured",warrants!=L"0",status}));
    }
}
static void choose() {
    auto item=items.at(selected);
    try {
        switch(item.cmd) {
            case Command::ToggleCharge: {
                booking.charges^=1u<<std::stoul(item.value);
                auto row=selected; refresh(); selected=(std::min)(row,items.size()-1); return;
            }
            case Command::BookingNext:
                if(!booking.charges) {positionNote=L"Select at least one charge.";return;}
                booking.individual=true; booking.proof=0;
                for(size_t i=0;i<std::size(mdt::offenses);++i)if(booking.charges&(1u<<i)){go(Screen::BookingEvidence,std::to_wstring(i));break;}
                break;
            case Command::BookingProof: {
                auto index=std::stoul(pages.back().value);
                booking.proof=(booking.proof&~(3u<<(2*index)))|(std::stoul(item.value)<<(2*index));
                while(++index<std::size(mdt::offenses) && !(booking.charges&(1u<<index))){}
                if(index<std::size(mdt::offenses))go(Screen::BookingEvidence,std::to_wstring(index));else go(Screen::BookingReview);
                break;
            }
            case Command::SubmitBooking: {
                auto failure=patrol::submitBooking(bookingAction,bookingTarget,booking);
                if(!failure.empty()) {positionNote=std::move(failure);return;}
                changePage(Page::Patrol); positionNote=L"Request sent. Awaiting intake confirmation.";return;
            }
            case Command::ScreenLink: {
                auto next=Screen(std::stoi(item.value));
                if(next==Screen::Name || next==Screen::Plate) {input.clear();plate.clear();}
                if(next!=Screen::Case) go(next);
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
            case Command::Offense: offense=std::stoul(item.value); go(Screen::Proof);break;
            case Command::Proof: proof=std::stoul(item.value); go(Screen::Confirm);break;
            case Command::File: {
                auto id=db.file(person,plate,offense,proof,time(nullptr),hearingMinutes);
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
    if(!scan.radioOnly && (!std::exchange(plateRequested,false) || !opened || menu!=Page::MDT || screen()!=Screen::Plate))return;
    try {
        Text key=scan.plate;
        key.erase(std::remove(key.begin(),key.end(),L' '),key.end());
        if(key.empty()) {positionNote=L"No readable plate. Enter the visible plate manually.";return;}
        db.open(directory+L"Florinida FR-records.sqlite3");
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
