static void exerciseLicenseDatabase() {
    wchar_t temp[MAX_PATH]{},path[MAX_PATH]{};
    require(GetTempPathW(MAX_PATH,temp) && GetTempFileNameW(temp,L"frl",0,path));
    mdt::Text holder,other;
    mdt::License genuine,fake;
    {
        mdt::Database legacy;
        legacy.open(path);
        legacy.query("DROP TABLE license_cards"); legacy.query("DROP TABLE license_registry");
        holder=legacy.identify(L"existing driver",false);
        legacy.query("UPDATE people SET name='Taylor de la Cruz' WHERE id=?",{holder});
        legacy.query("INSERT INTO cases(person,offense,fine,evidence,filed,due,threshold) VALUES(?,'Speeding',150,'Officer observation',1000,1600,65)",{holder});
    }
    {
        mdt::Database first,second; first.open(path); second.open(path);
        genuine=first.presentLicense(holder,false,0);
        require(genuine.first==L"Taylor" && genuine.last==L"de la Cruz" && genuine.sex==L"F");
        require(!genuine.address.empty() && genuine.dob<genuine.issued && genuine.issued<genuine.expires);
        require(first.verifyLicense(holder,genuine));
        other=second.identify(L"other driver",false);
        fake=second.presentLicense(other,true,100);
        require(!second.verifyLicense(other,fake) && !second.verifyLicense(other,genuine));
        require(fake.number!=genuine.number && !fake.first.empty() && !fake.last.empty());
        auto altered=genuine; altered.number=fake.number; require(!first.verifyLicense(holder,altered));
        altered=genuine; altered.endorsements+=L"X"; require(!first.verifyLicense(holder,altered));
        const auto again=second.presentLicense(holder,true,100);
        require(second.verifyLicense(holder,again) && again.number==genuine.number);
        const auto result=first.query("SELECT COUNT(*) FROM license_registry WHERE expires=date(issued,'+8 years')");
        require(result.at(0).at(0)==L"2");
    }
    {
        mdt::Database reopened; reopened.open(path);
        const auto again=reopened.presentLicense(other,false,0);
        require(again.number==fake.number && again.dob==fake.dob && again.sex==L"M" && !reopened.verifyLicense(other,again));
        require(reopened.verifyLicense(holder,genuine));
        require(reopened.query("SELECT person FROM cases")==mdt::Rows{{holder}});
        require(reopened.query("SELECT id FROM people").size()==2 &&
                reopened.query("SELECT person FROM license_registry").size()==2 &&
                reopened.query("SELECT person FROM license_cards").size()==2);
        // A registry correction cannot silently rewrite the physical card.
        reopened.query("UPDATE license_registry SET address=address||' Unit B' WHERE person=?",{holder});
        require(!reopened.verifyLicense(holder,reopened.presentLicense(holder,false)));
        const auto caseId=reopened.file(holder,L"",4,0,2000,10);
        require(!reopened.issueWarrant(other,caseId,2050) && reopened.issueWarrant(holder,caseId,2050));
        require(!reopened.issueWarrant(holder,caseId,2060));
        require(reopened.historyCounts(holder)==mdt::Row{L"0",L"1",L"1",L"1"});
        require(reopened.historyCounts(other)==mdt::Row{L"0",L"0",L"0",L"0"});
        reopened.fileBooking(other,1u<<5,0,2070,10);
        require(reopened.historyCounts(holder).back()==L"1");
    }
    {
        mdt::Database now;now.open(path);
        require(now.historyCounts(holder).back()==L"1");
        now.fileBooking(holder,1u<<6,1,2100,10);
        require(now.query("SELECT status FROM person_warrants WHERE person=?",{holder})==mdt::Rows{{L"Served"}});
        const auto filed=now.file(holder,L"",4,0,2101,10);
        require(now.issueWarrant(holder,filed,2150));
        now.query("UPDATE cases SET threshold=CASE WHEN offense='Evading arrest' THEN 100 ELSE 0 END");
        now.resolve(9999);
        require(now.historyCounts(holder)==mdt::Row{L"2",L"0",L"1",L"0"});
        require(now.query("SELECT status FROM person_warrants WHERE case_id=?",{filed})==mdt::Rows{{L"Closed"}});
        require(!now.issueWarrant(holder,filed,10000));
    }
    require(DeleteFileW(path));
    changePage(Page::MDT);opened=true;state=State::Available;gpsStatus=gps::Result::Idle;
    const auto key=terminal::db.identify(L"warrant workflow fixture",false);
    const auto caseId=terminal::db.file(key,L"",4,0,time(nullptr),15);
    terminal::go(terminal::Screen::Case,caseId);terminal::refresh();
    auto chooseLabel=[](const wchar_t* label){
        const auto& opts=choices(state);
        auto it=std::find_if(opts.begin(),opts.end(),[&](const auto& o){return std::wstring_view(o.label)==label;});
        require(it!=opts.end());selected=size_t(it-opts.begin());activate();
    };
    chooseLabel(L"Request arrest warrant");chooseLabel(L"Confirm warrant request");
    require(terminal::screen()==terminal::Screen::Case && terminal::summary.find(L"Warrant Active")!=std::wstring::npos);
    terminal::go(terminal::Screen::Person,key);terminal::refresh();
    require(terminal::plateDetails.front().second==L"1");
    chooseLabel(L"Warrant history");require(terminal::items.front().value==caseId);
    require(terminal::back());chooseLabel(L"Prior convictions");require(terminal::summary==L"No criminal convictions on file.");
    {
        // R9: a radio plate or license check closes a hearing that is due before it counts warrants, as the
        // person page does. One not yet due stays active, and a verdict is never rolled again.
        const mdt::Text duePlate=L"DUE123";
        const auto dueOwner=terminal::db.identify(duePlate,true);
        auto fileWarrant=[&]{
            const auto id=terminal::db.file(dueOwner,L"",4,0,time(nullptr),15);
            require(terminal::db.issueWarrant(dueOwner,id,time(nullptr)));
            return id;
        };
        auto passHearing=[&](const mdt::Text& id){terminal::db.query("UPDATE cases SET due=1,threshold=100 WHERE id=?",{id});};
        auto verdict=[&](const mdt::Text& id){return terminal::db.query("SELECT verdict FROM cases WHERE id=?",{id}).at(0).at(0);};
        auto heard=[](const wchar_t* text){return radioTraffic.front().find(text)!=std::wstring::npos;};

        const auto plateCase=fileWarrant();
        terminal::checkPlate(duePlate);
        require(heard(L"Registered owner has an active warrant.") && verdict(plateCase)==L"Pending");
        passHearing(plateCase);
        const auto previousLine=radioTraffic.front();
        terminal::checkPlate(duePlate);
        require(heard(L"No warrants on the registered owner.") && verdict(plateCase)==L"Guilty");
        require(radioTraffic.at(1)==previousLine); // one transmission per lookup
        terminal::db.query("UPDATE cases SET threshold=0 WHERE id=?",{plateCase});
        terminal::checkPlate(duePlate);require(verdict(plateCase)==L"Guilty");

        const auto savedChecks=shiftIDs;
        const auto dueCard=terminal::db.presentLicense(dueOwner,true,0);
        terminal::heldLicense=terminal::HeldLicense{patrol::PresentedSubject{Ped{95,4},true,61u},dueOwner,dueCard};
        const auto licenseCase=fileWarrant();
        terminal::runLicense(true);
        require(heard(L"One active warrant on file.") && verdict(licenseCase)==L"Pending");
        passHearing(licenseCase);
        terminal::runLicense(true);
        require(heard(L"No active warrants.") && verdict(licenseCase)==L"Guilty" && shiftIDs==savedChecks+2);
        shiftIDs=savedChecks;conversationMenu::idReadout.clear();terminal::clearLicense();
        puts("Radio plate and license checks resolve due hearings before counting warrants.");
    }
    puts("Persistent MDT identity, license verification, court priors, warrant issue/booking/closure and person pages passed.");
}
