// The body camera: off by default, over the normal view, marks what happens, and its video counts in court.
{
    wchar_t temp[MAX_PATH]{},file[MAX_PATH]{};
    require(GetTempPathW(MAX_PATH,temp) && GetTempFileNameW(temp,L"ffr",0,file));
    const auto path=settingsPath;settingsPath=file;
    const auto oldState=state;const auto oldMenu=menu;const bool wasOpen=opened;const auto loud=cuffAudio.volume;const auto who=unit;
    cuffAudio.volume=0;state=State::Available;unit=&patrolAudio::callsigns[0];
    const auto shows=[](std::wstring_view part){
        hud=&captureHud;drawn.clear();paintMenu(testForeground());hud=nullptr;
        return std::any_of(drawn.begin(),drawn.end(),[&](const auto& s){return s.find(part)!=std::wstring::npos;});
    };
    require(!bodyCam.on && !shows(L"AXON BODY"));
    opened=true;menu=Page::Scene;
    const auto& rows=choices(state);
    selected=rows.size()-1;require(std::wstring_view(rows[selected].label)==bodyCamLabel);
    activate();
    require(bodyCam.on && positionNote.find(L"Body camera on")==0 && GetPrivateProfileIntW(L"BodyCam",L"On",0,file)==1);
    opened=false;menu=Page::Radio;
    SYSTEMTIME today{};GetLocalTime(&today);
    require(shows(L"AXON BODY 4") && shows(std::to_wstring(today.wYear)+L"-") && !shows(L"EVENT MARKED"));
    markBodyCam(L"ARREST");opened=true;bodyCam.markedAt-=9000;shows(L"");opened=false; // waits while the radio covers it
    require(shows(L"EVENT MARKED:  ARREST"));
    bodyCam.markedAt-=5001;require(!shows(L"EVENT MARKED"));
    opened=true;shows(L"");opened=false;require(!shows(L"EVENT MARKED")); // shown once
    // On video counts like a photo, but a statement or legal item is not made evidence by it.
    terminal::db.open(L":memory:");
    const auto photoOf=[](const wchar_t* token){return terminal::db.query("SELECT photo FROM evidence WHERE token=?",{token}).at(0)[0];};
    terminal::receiveEvidence({L"bc-1",{},evidence::Gun,L"pistol",L"in the cabin",true});
    terminal::receiveEvidence({L"bc-2",{},0,L"Witness statement",L"at the scene",false,false,true,true});
    require(photoOf(L"bc-1")==L"1" && photoOf(L"bc-2")==L"0");
    // The radar's auto lock row: every press is the next limit, saved, and round to Off again.
    opened=true;menu=Page::Traffic;
    const auto limitRow=[]{const auto& list=choices(state);return size_t(std::find_if(list.begin(),list.end(),[](const Choice& c){return c.tool==Tool::RadarLimit;})-list.begin());};
    for(size_t i=1;i<=std::size(radarLimits);++i){
        selected=limitRow();activate();
        const auto step=i%std::size(radarLimits);
        require(GetPrivateProfileIntW(L"Radar",L"AutoLock",99,file)==UINT(step) && std::wstring_view(choices(state)[limitRow()].label)==radarLimitLabels[step] &&
            std::wstring_view(radarLimitLabels[step])==(step?L"Radar auto lock: over "+std::to_wstring(radarLimits[step])+L" mph":std::wstring(L"Radar auto lock: Off")));
    }
    opened=false;menu=Page::Radio;
    const RowBinding key{Page::Scene,bodyCamLabel};
    phoneRequested=true;require(!queueRowShortcut(key));phoneRequested=false;
    require(queueRowShortcut(key));activateShortcut();
    require(!bodyCam.on && !opened && !shows(L"AXON BODY") && GetPrivateProfileIntW(L"BodyCam",L"On",1,file)==0);
    terminal::receiveEvidence({L"bc-3",{},evidence::Gun,L"pistol",L"in the cabin",true});require(photoOf(L"bc-3")==L"0");
    terminal::db.query("DELETE FROM evidence WHERE token LIKE 'bc-%'");
    // The records desk counts what the officer filed.
    terminal::db.query("INSERT INTO people(name) VALUES('Career Test')");
    const auto person=terminal::db.query("SELECT id FROM people WHERE name='Career Test'").at(0)[0];
    const auto filed=[]{return std::stoi(terminal::db.query("SELECT COUNT(*) FROM cases WHERE fine=0").at(0)[0]);};
    const int before=filed();terminal::db.file(person,L"",4,0,1000,5);
    require(terminal::db.career().find(L"Your totals: "+std::to_wstring(before+1)+L" charges filed, ")==0);
    // A ticket from 0.8.1 is a fine without a citation. It counts as a ticket.
    const auto totals=terminal::db.career();
    const auto tickets=[](const std::wstring& text){const auto at=text.find(L" convictions, ");return std::stoi(text.substr(at+14));};
    terminal::db.query("INSERT INTO cases(person,offense,fine,evidence,filed,due,threshold) VALUES(?,'Speeding',150,'',1000,1000,85)",{person});
    require(tickets(terminal::db.career())==tickets(totals)+1);
    terminal::db.query("DELETE FROM cases WHERE person=?",{person});terminal::db.query("DELETE FROM people WHERE id=?",{person});
    // Going off duty hides it; the switch stays on for the next shift.
    toggleBodyCam();require(shows(L"AXON BODY"));
    const auto oldSign=signIn;opened=true;menu=Page::Radio;
    const auto& ready=choices(state);
    selected=size_t(std::find_if(ready.begin(),ready.end(),[](const Choice& c){return std::wstring_view(c.label)==L"Go off duty";})-ready.begin());
    activate();opened=false;
    require(state==State::Off && bodyCam.on && !shows(L"AXON BODY") && !queueRowShortcut(key));
    bodyCam={};signIn=oldSign;
    const auto beeps=patrolAudio::beepSamples(2,70);require(beeps.size()==6400 && *std::max_element(beeps.begin(),beeps.end())>1000 && !beeps[1700]);
    cuffAudio.volume=loud;state=oldState;menu=oldMenu;opened=wasOpen;unit=who;selected=0;positionNote.clear();
    settingsPath=path;DeleteFileW(file);
    puts("Body camera: overlay, marks, saved switch, shortcut with the radio closed, video as evidence.");
}
