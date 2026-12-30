#pragma once
#include <winsqlite/winsqlite3.h>
#include "evidence.hpp"
#include "violations.hpp"
#include <array>
#include <ctime>
#include <memory>
#include <random>
#include <stdexcept>
#include <string>
#include <vector>
#pragma comment(lib,"winsqlite3.lib")

namespace mdt {
using Text = std::wstring;
using Row = std::vector<Text>;
using Rows = std::vector<Row>;
struct License {
    Text number,first,last,address,dob,expires,issued,sex,height,licenseClass,restrictions,endorsements;
};
// Drawn once per person, so the ID, the MDT and the voice mod agree.
struct Identity {
    Text first,last,birth,address; // birth: YYYY-MM-DD
    int age=0;
};
inline Identity drawIdentity(time_t now) {
    static constexpr const wchar_t* first[]{L"Alex",L"Robin",L"Marisol",L"Casey",L"Drew",L"Jordan",
        L"Riley",L"Quinn",L"Reese",L"Taylor",L"Avery",L"Jamie",L"Morgan",L"Sam",L"Noel",L"Blair"};
    static constexpr const wchar_t* last[]{L"Mercer",L"Alvarez",L"Brooks",L"Vega",L"Navarro",L"Banks",
        L"Cruz",L"Delaney",L"Reed",L"Ward",L"Tran",L"Velez",L"Park",L"Price",L"Rivera",L"Cole"};
    static constexpr const wchar_t* streets[]{L"Marina Lane",L"Bay Road",L"Causeway Drive",L"Pelican Street"};
    static thread_local std::mt19937 random(std::random_device{}());
    tm today{};localtime_s(&today,&now);
    const int age=25+int(random()%42),month=1+int(random()%12),day=1+int(random()%28);
    const bool later=month>today.tm_mon+1 || (month==today.tm_mon+1 && day>today.tm_mday); // birthday still to come this year
    wchar_t birth[24];swprintf_s(birth,L"%04d-%02d-%02d",today.tm_year+1900-age-int(later),month,day);
    return {first[random()%std::size(first)],last[random()%std::size(last)],birth,
        std::to_wstring(10+random()%990)+L" "+streets[random()%std::size(streets)]+L", Key Lento",age};
}
struct Offense {
    const wchar_t* label;
    int fine;
    const wchar_t* observation=L"";
};
// Indexes are charge and observation bits. Append only.
inline constexpr Offense offenses[]{
    {L"Speeding",150},
    {L"Failure to yield",125,L"Driver fled the signaled traffic stop"},
    {L"Unsafe operation",200},
    {L"Vehicle theft",0,L"Identified at the wheel of the reported stolen car"},
    {L"Evading arrest",0,L"Fled from the officer"},
    {L"Armed robbery",0,L"Armed suspect engaged the officer inside the alarmed store"},
    {L"Assault",0,L"Witnessed the suspect attack another person"},
    {L"Aggravated assault",0},
    {L"Attempted murder",0},
    {L"Homicide",0},
    {L"Resisting arrest",0},
    {L"Hit and run",0,L"Identified at the wheel of the car reported in a hit and run"},
    {L"Burglary",0},
    {L"Theft",0},
    {L"Property damage",0},
    {L"Running a red light",175},
    {L"Failure to stop",125},
    {L"Unsafe lane change",120},
    {L"Improper turn",100},
    {L"Following too closely",120},
    {L"Wrong-way driving",225},
    {L"Driving without lights",90},
    {L"Expired tags",85},
    {L"Suspended registration",200},
    {L"Lapsed insurance",175},
    {L"Blocking a driveway",75},
    {L"Illegal parking",65},
    {L"Drug possession",0},
    {L"Drug dealing",0},
    {L"Illegal gun possession",0},
    {L"Possession of stolen property",0},
    {L"Forged documents",0},
    {L"Driving under the influence",0},
    {L"Street racing",0,L"Saw the driver race"},
    {L"Reckless driving",0,L"Saw the driver endanger others"},
    {L"Carjacking",0,L"Saw the driver taken from the car"},
    {L"Street robbery",0,L"Saw the robbery"},
    {L"Domestic battery",0},
    {L"Assault on an officer",0,L"Attacked an officer"},
    {L"Disorderly conduct",0,L"Saw the disturbance"},
    {L"Criminal threats",0},
    {L"Trespassing",0},
    {L"Public intoxication",0},
    {L"Child endangerment",0},
    {L"Driving on a suspended license",0},
    {L"Obstructing an officer",0},
    {L"Discharging a firearm in public",0,L"Saw the shots fired"}
};
inline constexpr uint64_t criminalCharges() {
    static_assert(std::size(offenses)<=64);
    uint64_t mask=0;
    for(size_t i=0;i<std::size(offenses);++i) if(!offenses[i].fine) mask|=1ull<<i;
    return mask;
}
struct Citation {
    Text number,person,plate,violation,code,street,agency,remarks,status;
    bool warning=false,court=false,crash=false;
    int fine=0,speed=0,limit=0;
};
struct EvidenceEntry {
    Text token,person; // person empty: nobody is linked to it yet
    unsigned kind=0;
    Text what,place,agency;
    bool collected=false,photo=false,lawful=true,witness=false;
};

class Database {
    sqlite3* db=nullptr;
public:
    Database()=default;
    Database(const Database&)=delete;
    Database& operator=(const Database&)=delete;
    ~Database(){ if(db) sqlite3_close(db); }

    Rows query(const char* sql,const Row& args={}) {
        sqlite3_stmt* raw=nullptr;
        if(!db || sqlite3_prepare_v2(db,sql,-1,&raw,nullptr)!=SQLITE_OK)
            throw std::runtime_error("MDT statement unavailable");
        std::unique_ptr<sqlite3_stmt,decltype(&sqlite3_finalize)> stmt(raw,sqlite3_finalize);
        int i=0;
        for(const auto& value:args)
            if(sqlite3_bind_text16(raw,++i,value.c_str(),-1,SQLITE_TRANSIENT)!=SQLITE_OK)
                throw std::runtime_error("MDT parameter failed");
        Rows rows;
        int rc;
        while((rc=sqlite3_step(raw))==SQLITE_ROW) {
            Row row;
            for(int col=0;col<sqlite3_column_count(raw);++col) {
                auto s=static_cast<const wchar_t*>(sqlite3_column_text16(raw,col));
                row.emplace_back(s?s:L"");
            }
            rows.push_back(std::move(row));
        }
        if(rc!=SQLITE_DONE) throw std::runtime_error("MDT read or write failed");
        return rows;
    }
    void open(const Text& path) {
        if(db) return;
        try {
            if(sqlite3_open16(path.c_str(),&db)!=SQLITE_OK) throw std::runtime_error("MDT open failed");
            sqlite3_busy_timeout(db,400);
            query("PRAGMA foreign_keys=ON");
            query("CREATE TABLE IF NOT EXISTS people(id INTEGER PRIMARY KEY,name TEXT NOT NULL COLLATE NOCASE,contact TEXT UNIQUE)");
            query("CREATE TABLE IF NOT EXISTS plates(plate TEXT PRIMARY KEY,owner INTEGER NOT NULL REFERENCES people(id))");
            query("CREATE TABLE IF NOT EXISTS registrations(plate TEXT PRIMARY KEY REFERENCES plates(plate),"
                  "insurance TEXT NOT NULL,status TEXT NOT NULL,tags TEXT NOT NULL,bolo TEXT NOT NULL,"
                  "make TEXT NOT NULL,model TEXT NOT NULL,color TEXT NOT NULL)");
            query("CREATE TABLE IF NOT EXISTS cases(id INTEGER PRIMARY KEY,person INTEGER NOT NULL REFERENCES people(id),"
                  "plate TEXT REFERENCES plates(plate),offense TEXT NOT NULL,fine INTEGER NOT NULL,evidence TEXT NOT NULL,"
                  "filed INTEGER NOT NULL,due INTEGER NOT NULL,verdict TEXT NOT NULL DEFAULT 'Pending',threshold INTEGER NOT NULL)");
            query("CREATE INDEX IF NOT EXISTS person_cases ON cases(person,id)");
            query("CREATE TABLE IF NOT EXISTS case_warrants(case_id INTEGER PRIMARY KEY REFERENCES cases(id) ON DELETE CASCADE,"
                  "issued INTEGER NOT NULL,served INTEGER)");
            query("CREATE VIEW IF NOT EXISTS person_warrants AS SELECT c.person,w.case_id,c.offense,w.issued,w.served,"
                  "CASE WHEN w.served IS NOT NULL THEN 'Served' WHEN c.verdict='Pending' THEN 'Active' ELSE 'Closed' END AS status "
                  "FROM case_warrants w JOIN cases c ON c.id=w.case_id");
            const std::string licenseColumns="(person INTEGER PRIMARY KEY REFERENCES people(id) ON DELETE CASCADE,"
                "number TEXT NOT NULL,first TEXT NOT NULL,last TEXT NOT NULL,address TEXT NOT NULL,dob TEXT NOT NULL,"
                "expires TEXT NOT NULL,issued TEXT NOT NULL,sex TEXT NOT NULL,height TEXT NOT NULL,"
                "class TEXT NOT NULL,restrictions TEXT NOT NULL,endorsements TEXT NOT NULL)";
            query(("CREATE TABLE IF NOT EXISTS license_registry"+licenseColumns).c_str());
            query("CREATE UNIQUE INDEX IF NOT EXISTS license_number ON license_registry(number)");
            query(("CREATE TABLE IF NOT EXISTS license_cards"+licenseColumns).c_str());
            query("CREATE TABLE IF NOT EXISTS citations(id INTEGER PRIMARY KEY,number TEXT NOT NULL UNIQUE,"
                  "case_id INTEGER REFERENCES cases(id) ON DELETE SET NULL,person INTEGER NOT NULL REFERENCES people(id),plate TEXT,"
                  "warning INTEGER NOT NULL,violation TEXT NOT NULL,code TEXT NOT NULL,fine INTEGER NOT NULL,speed INTEGER NOT NULL,"
                  "posted INTEGER NOT NULL,crash INTEGER NOT NULL,remarks TEXT NOT NULL,street TEXT NOT NULL,agency TEXT NOT NULL,"
                  "filed INTEGER NOT NULL,status TEXT NOT NULL)");
            query("CREATE TABLE IF NOT EXISTS evidence(token TEXT PRIMARY KEY,person INTEGER REFERENCES people(id),kind INTEGER NOT NULL,"
                  "what TEXT NOT NULL,place TEXT NOT NULL,agency TEXT NOT NULL,at INTEGER NOT NULL,collected INTEGER NOT NULL,"
                  "photo INTEGER NOT NULL,lawful INTEGER NOT NULL,witness INTEGER NOT NULL,used INTEGER)");
            query("CREATE TABLE IF NOT EXISTS case_details(case_id INTEGER PRIMARY KEY REFERENCES cases(id) ON DELETE CASCADE,"
                  "score INTEGER NOT NULL,missing TEXT NOT NULL,sentence TEXT NOT NULL)");
        } catch(...) {
            if(db) sqlite3_close(db);
            db=nullptr;
            throw;
        }
    }
    // A plate and its simulated registered owner are created together, even across two clients.
    Text identify(const Text& key,bool plate,Text name={}) {
        query("BEGIN IMMEDIATE");
        try {
            Rows rows=plate?query("SELECT owner FROM plates WHERE plate=?",{key})
                           :query("SELECT id FROM people WHERE contact=?",{key});
            Text id;
            if(rows.empty()) {
                if(name.empty()) {const auto drawn=drawIdentity(time(nullptr));name=drawn.first+L" "+drawn.last;}
                query("INSERT INTO people(name,contact) VALUES(?,nullif(?,''))",{name,plate?L"":key});
                id=std::to_wstring(sqlite3_last_insert_rowid(db));
                if(plate) query("INSERT INTO plates VALUES(?,?)",{key,id});
            } else id=rows.front().front();
            query("COMMIT");
            return id;
        } catch(...) { sqlite3_exec(db,"ROLLBACK",nullptr,nullptr,nullptr); throw; }
    }
    License presentLicense(const Text& person,bool male,unsigned fakePercent=10,const Identity& known=drawIdentity(time(nullptr))) {
        if(fakePercent>100) throw std::invalid_argument("Invalid license probability");
        query("BEGIN IMMEDIATE");
        try {
            constexpr char readCard[]="SELECT number,first,last,address,dob,expires,issued,sex,height,class,restrictions,endorsements "
                                      "FROM license_cards WHERE person=?";
            auto cards=query(readCard,{person});
            if(cards.empty()) {
                const auto names=query("SELECT name FROM people WHERE id=?",{person});
                if(names.empty()) throw std::invalid_argument("Unknown license holder");
                const auto& name=names.front().front();
                const auto space=name.find(L' ');
                const auto first=name.substr(0,space);
                const auto last=space==Text::npos?Text{}:name.substr(space+1);
                // Dates and all optional fields are drawn once. Keep the document snapshot
                // independent of the registry so later corrections can be detected.
                query("WITH dates AS (SELECT ? AS birth,"
                      "date('now',printf('-%d days',30+abs(random()%2150))) AS issue) "
                      "INSERT INTO license_registry SELECT ?, 'FR-'||upper(hex(randomblob(5))), ?, ?, "
                      "?,birth,date(issue,'+8 years'),issue,?,printf('%d cm',151+abs(random()%47)),"
                      "'D',CASE WHEN abs(random()%5)=0 THEN 'Corrective lenses' ELSE 'None' END,"
                      "CASE WHEN abs(random()%6)=0 THEN 'Motorcycle' ELSE 'None' END FROM dates "
                      "WHERE NOT EXISTS (SELECT 1 FROM license_registry WHERE person=?)",
                      {known.birth,person,first,last,known.address,male?L"M":L"F",person});
                query("INSERT INTO license_cards SELECT person,number,first,last,address,"
                      "CASE WHEN abs(random()%100)<CAST(? AS INTEGER) THEN date(dob,'-1 year') ELSE dob END,"
                      "expires,issued,sex,height,class,restrictions,endorsements FROM license_registry WHERE person=?",
                      {std::to_wstring(fakePercent),person});
                cards=query(readCard,{person});
            }
            const auto& r=cards.at(0);
            License presented{r[0],r[1],r[2],r[3],r[4],r[5],r[6],r[7],r[8],r[9],r[10],r[11]};
            query("COMMIT");
            return presented;
        } catch(...) { sqlite3_exec(db,"ROLLBACK",nullptr,nullptr,nullptr); throw; }
    }
    bool verifyLicense(const Text& person,const License& shown) {
        return !query("SELECT 1 FROM license_registry WHERE person=? AND number=? AND first=? AND last=? "
                      "AND address=? AND dob=? AND expires=? AND issued=? AND sex=? AND height=? "
                      "AND class=? AND restrictions=? AND endorsements=?",
                      {person,shown.number,shown.first,shown.last,shown.address,shown.dob,shown.expires,
                       shown.issued,shown.sex,shown.height,shown.licenseClass,shown.restrictions,shown.endorsements}).empty();
    }
    // Everything not yet used in an earlier arrest of this person. seen: observation bits, by offense index.
    evidence::Proof proofFor(const Text& person,size_t offense,uint64_t seen) {
        evidence::Proof proof;
        for(const auto& r:query("SELECT kind,collected,photo,lawful,witness FROM evidence WHERE person=? AND used IS NULL",{person})) {
            const auto kind=evidence::bit(static_cast<unsigned>(std::stoul(r[0])));
            const bool lawful=r[3]==L"1";
            (!lawful?proof.barred:r[1]==L"1"?proof.bagged:proof.left)|=kind;
            if(lawful && r[2]==L"1")proof.photo|=kind;
            proof.witness|=r[4]==L"1";
        }
        proof.seen=offense<64 && (seen&(1ull<<offense));
        proof.priors=std::stoi(historyCounts(person)[0]);
        return proof;
    }
    evidence::Finding weigh(const Text& person,size_t offense,uint64_t seen) {
        return evidence::weigh(offense,proofFor(person,offense,seen));
    }
    // One criminal charge. The strength, and the sentence if guilty, are settled when it is filed.
    Text file(const Text& person,const Text& plate,size_t offense,uint64_t seen,time_t now,unsigned minutes) {
        if(offense>=std::size(offenses) || offenses[offense].fine)throw std::invalid_argument("Unknown criminal charge");
        const auto proof=proofFor(person,offense,seen);
        const auto finding=evidence::weigh(offense,proof);
        // An observed plate identifies a registered owner, never an inferred driver.
        query("INSERT INTO cases(person,plate,offense,fine,evidence,filed,due,threshold) VALUES(?,nullif(?,''),?,0,?,?,?,?)",
            {person,plate,offenses[offense].label,finding.basis,std::to_wstring(now),
             std::to_wstring(now+60LL*minutes),std::to_wstring(finding.threshold())});
        const auto id=std::to_wstring(sqlite3_last_insert_rowid(db));
        const int roll=std::stoi(query("SELECT abs(random()%100)").at(0)[0]);
        query("INSERT INTO case_details VALUES(?,?,?,?)",{id,std::to_wstring(finding.score),finding.missing,
            evidence::sentenceText(evidence::sentenceDays(offense,proof,roll),proof.priors)});
        return id;
    }
    // Everything this officer ever filed: only the player writes cases and citations.
    Text career() {
        const auto r=query("SELECT (SELECT COUNT(*) FROM cases WHERE fine=0),(SELECT COUNT(*) FROM cases WHERE fine=0 AND verdict='Guilty'),"
                           // 0.8.1 filed a ticket as a case only.
                           "(SELECT COUNT(*) FROM citations WHERE warning=0)+(SELECT COUNT(*) FROM cases WHERE fine>0 AND "
                           "NOT EXISTS(SELECT 1 FROM citations WHERE case_id=cases.id)),(SELECT COUNT(*) FROM citations WHERE warning=1)").at(0);
        return L"Your totals: "+r[0]+L" charges filed, "+r[1]+L" convictions, "+r[2]+L" tickets, "+r[3]+L" warnings.";
    }
    void addEvidence(const EvidenceEntry& e,time_t now) {
        auto flag=[](bool on){return Text(on?L"1":L"0");};
        query("INSERT INTO evidence(token,person,kind,what,place,agency,at,collected,photo,lawful,witness) "
              "VALUES(?,nullif(?,''),?,?,?,?,?,?,?,?,?) ON CONFLICT(token) DO UPDATE SET person=coalesce(excluded.person,person),"
              "collected=max(collected,excluded.collected),photo=max(photo,excluded.photo)",
              {e.token,e.person,std::to_wstring(e.kind),e.what,e.place,e.agency,std::to_wstring(now),
               flag(e.collected),flag(e.photo),flag(e.lawful),flag(e.witness)});
    }
    // Saved once the ticket was served. A fine also goes on the person's record; only a court violation gets a hearing.
    Text fileCitation(const Citation& c,time_t now,unsigned minutes) {
        query("BEGIN IMMEDIATE");
        try {
            Text id;
            if(!c.warning) {
                query("INSERT INTO cases(person,plate,offense,fine,evidence,filed,due,verdict,threshold) "
                      "VALUES(?,(SELECT plate FROM plates WHERE plate=?),?,?,'Citation '||?,?,?,?,85)",
                      {c.person,c.plate,c.violation,std::to_wstring(c.fine),c.number,std::to_wstring(now),
                       std::to_wstring(now+60LL*minutes),c.court?L"Pending":L"Fine issued"});
                id=std::to_wstring(sqlite3_last_insert_rowid(db));
            }
            auto flag=[](bool on){return Text(on?L"1":L"0");};
            query("INSERT INTO citations(number,case_id,person,plate,warning,violation,code,fine,speed,posted,crash,remarks,street,agency,filed,status) "
                  "VALUES(?,nullif(?,''),?,?,?,?,?,?,?,?,?,?,?,?,?,?)",
                  {c.number,id,c.person,c.plate,flag(c.warning),c.violation,c.code,std::to_wstring(c.warning?0:c.fine),
                   std::to_wstring(c.speed),std::to_wstring(c.limit),flag(c.crash),c.remarks,c.street,c.agency,std::to_wstring(now),c.status});
            query("COMMIT");
            return id;
        } catch(...) { sqlite3_exec(db,"ROLLBACK",nullptr,nullptr,nullptr); throw; }
    }
    Row registration(const Text& number,const Text& make={},const Text& model={},const Text& color={}) {
        // Fictional records are drawn once. Later scans may fill in the physical description.
        query("INSERT INTO registrations VALUES(?,"
              "CASE WHEN abs(random()%100)<90 THEN 'Insured' ELSE 'Coverage lapsed' END,"
              "CASE WHEN abs(random()%100)<93 THEN 'Active' ELSE 'Suspended' END,"
              "CASE WHEN abs(random()%100)<91 THEN 'Current' ELSE 'Expired' END,"
              "CASE WHEN abs(random()%100)<6 THEN 'Active bulletin' ELSE 'No active bulletin' END,?,?,?) "
              "ON CONFLICT(plate) DO UPDATE SET make=coalesce(nullif(excluded.make,''),make),"
              "model=coalesce(nullif(excluded.model,''),model),color=coalesce(nullif(excluded.color,''),color)"
              " WHERE excluded.make<>'' OR excluded.model<>'' OR excluded.color<>''",{number,make,model,color});
        return query("SELECT insurance,status,tags,bolo,make,model,color FROM registrations WHERE plate=?",{number}).at(0);
    }
    void resolve(time_t now) {
        query("UPDATE cases SET verdict=CASE WHEN ((random() % 100 + 100) % 100)<threshold THEN 'Guilty' ELSE 'Not guilty' END "
              "WHERE verdict='Pending' AND due<=?",{std::to_wstring(now)});
    }
    Row historyCounts(const Text& person) {
        return query("SELECT COUNT(CASE WHEN fine=0 AND verdict='Guilty' THEN 1 END),"
                     "COUNT(CASE WHEN fine=0 AND verdict='Pending' THEN 1 END),COUNT(CASE WHEN fine>0 THEN 1 END),"
                     "(SELECT count(*) FROM person_warrants WHERE person=? AND status='Active') FROM cases WHERE person=?",
                     {person,person}).at(0);
    }
    bool issueWarrant(const Text& person,const Text& caseId,time_t now) {
        query("INSERT OR IGNORE INTO case_warrants(case_id,issued) SELECT id,? FROM cases "
              "WHERE person=? AND id=? AND fine=0 AND verdict='Pending' AND due>?",
              {std::to_wstring(now),person,caseId,std::to_wstring(now)});
        return sqlite3_changes(db)==1;
    }
    void fileBooking(const Text& person,uint64_t charges,uint64_t seen,time_t now,unsigned minutes) {
        if(!charges || (charges&~criminalCharges())) throw std::invalid_argument("Invalid booking charges");
        query("BEGIN IMMEDIATE");
        try {
            query("UPDATE case_warrants SET served=? WHERE served IS NULL AND case_id IN "
                  "(SELECT id FROM cases WHERE person=? AND verdict='Pending' AND due>?)",
                  {std::to_wstring(now),person,std::to_wstring(now)});
            for(size_t i=0;i<std::size(offenses);++i)
                if(charges&(1ull<<i)) file(person,L"",i,seen,now,minutes);
            // Handed in with this arrest: a later one needs its own evidence.
            query("UPDATE evidence SET used=? WHERE person=? AND used IS NULL",{std::to_wstring(now),person});
            query("COMMIT");
        } catch(...) { sqlite3_exec(db,"ROLLBACK",nullptr,nullptr,nullptr); throw; }
    }
};
}
