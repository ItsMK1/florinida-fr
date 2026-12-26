// The citation, laid out like the Florida form the ticket is modelled on (race left out). It fills in while it is
// written in the MDC, slides out of the printer, and is on screen again while the driver signs.
constexpr float ticketWidth=620.f,ticketHeight=1010.f;
constexpr uint32_t ticketInk=0x15181cff,ticketTyped=0x1b2f6bff;
// fedOut: how far down the form the paper is out of the printer.
static void paintTicket(const terminal::Paper& p,float left,float top,float dx,float dy,float fedOut=ticketHeight) {
    constexpr uint32_t ink=ticketInk,typed=ticketTyped;
    const auto& f=p.form;const auto& c=p.card;
    const uint32_t paperColor=f.warning?0xfbf1c4ff:0xfdfcf7ff;
    auto rect=[&](float x,float y,float w,float h,uint32_t color){
        if(fedOut<ticketHeight)h=(std::min)(h,fedOut-y);
        if(h>0)hud->rect(left+x*dx,top+y*dy,w*dx,h*dy,color);
    };
    auto text=[&](const std::wstring& value,float x,float y,float px,uint32_t color=ticketInk,int font=0,int align=0){
        if(fedOut<ticketHeight && y+px>fedOut)return;
        hud->text(value.c_str(),left+x*dx,top+y*dy,px*dy/.06f,color,align,font);
    };
    // Typed entries shrink to their space instead of being cut.
    auto entry=[&](const std::wstring& value,float x,float y,float w,float px=19.f){
        float units=0;
        for(const auto letter:value)units+=hudAdvance(letter,1.f);
        text(value,x,y,units>0?(std::min)(px,w/units):px,typed,1);
    };
    auto across=[&](float y,float x=10.f,float w=600.f){rect(x,y,w,2,ink);};
    auto cell=[&](const wchar_t* label,const std::wstring& value,float x,float y,float w,float h=32.f){
        if(x>10)rect(x,y,2,h,ink);
        text(label,x+6,y+3,11.5f);
        entry(value,x+6,y+12,w-12);
    };
    auto box=[&](const std::wstring& label,bool on,float x,float y){
        rect(x,y,14,14,ink);rect(x+2,y+2,10,10,paperColor);
        if(on)text(L"X",x+7,y-3,20,typed,1,1);
        text(label,x+18,y+1,12);
    };
    auto is=[&](std::initializer_list<const wchar_t*> codes){
        return std::any_of(codes.begin(),codes.end(),[&](const wchar_t* code){return f.code==code;});
    };
    auto when=[&](const wchar_t* format){
        wchar_t out[32]{};
        if(p.when.tm_year)wcsftime(out,std::size(out),format,&p.when);
        return std::wstring(out);
    };
    unsigned check=0;
    for(const auto letter:f.number)check+=letter;
    auto number=[&](float y){
        text(f.number,430,y,24,ink,1,1);
        text(L"CHECK",505,y,11.5f);text(L"DIGIT",505,y+10,11.5f);
        text(std::to_wstring(check%10),575,y,24,ink,1);
    };

    rect(6,6,ticketWidth,ticketHeight,0x00000066);
    rect(0,0,ticketWidth,ticketHeight,paperColor);
    text(f.warning?L"LEONIDA UNIFORM TRAFFIC WARNING":L"LEONIDA UNIFORM TRAFFIC CITATION",14,11,18,ink,1);
    number(9);
    rect(10,34,2,430,ink);rect(608,34,2,430,ink);across(34);
    // Issuing agency
    const auto group=agency::current().group;
    text(L"STATE OF",16,37,11.5f);entry(L"Leonida",80,40,200);
    across(62,10,280);
    text(L"CITY (IF APPLICABLE)",16,65,11.5f);if(group==agency::Group::Police)entry(agency::current().area,130,68,155);
    rect(290,34,2,56,ink);
    box(L"(1) L.H.P.",group==agency::Group::Highway,298,41);box(L"(2) P.D.",group==agency::Group::Police,380,41);
    box(L"(3) S.O.",group==agency::Group::Sheriff,455,41);box(L"(4) OTHER",false,530,41);
    text(f.agency,450,63,21,typed,1,1);
    across(90);
    text(L"IN THE COURT DESIGNATED BELOW THE UNDERSIGNED CERTIFIES THAT HE/SHE HAS",16,93,11.5f);
    text(L"JUST AND REASONABLE GROUNDS TO BELIEVE THAT ON",16,103,11.5f);
    text(L"COMPLAINT",540,93,11.5f,ink,0,1);text(L"(RETAINED BY COURT)",540,103,11.5f,ink,0,1);
    across(115);
    cell(L"DAY OF WEEK",when(L"%A"),10,115,120);cell(L"MONTH",when(L"%m"),130,115,95);cell(L"DAY",when(L"%d"),225,115,95);
    cell(L"YEAR",when(L"%Y"),320,115,120);cell(L"TIME",when(L"%I:%M"),440,115,100);
    box(L"A.M.",p.when.tm_year && p.when.tm_hour<12,548,117);box(L"P.M.",p.when.tm_hour>=12,548,132);
    // The driver
    across(147);
    cell(L"NAME (PRINT) FIRST",c.first,10,147,250);text(L"MIDDLE",276,150,11.5f);text(L"LAST",426,150,11.5f);entry(c.last,426,159,176);
    across(179);
    const auto comma=c.address.find(L", ");
    cell(L"STREET",c.address.substr(0,comma),10,179,590);
    across(211);
    cell(L"CITY",comma==std::wstring::npos?L"":c.address.substr(comma+2),10,211,340);
    cell(L"STATE",c.address.empty()?L"":L"LEONIDA",350,211,120);cell(L"ZIP CODE",L"",470,211,140);
    across(243);
    const bool born=c.dob.size()==10;
    cell(L"TELEPHONE NUMBER",L"",10,243,190);cell(L"DATE OF BIRTH  MO",born?c.dob.substr(5,2):L"",200,243,110);
    cell(L"DAY",born?c.dob.substr(8,2):L"",310,243,60);cell(L"YR.",born?c.dob.substr(0,4):L"",370,243,80);
    cell(L"SEX",c.sex,450,243,60);cell(L"HGT",c.height,510,243,100);
    across(275);
    text(L"DRIVER",60,284,11.5f,ink,0,1);text(L"LICENSE",60,295,11.5f,ink,0,1);text(L"NUMBER",60,306,11.5f,ink,0,1);
    rect(110,275,2,54,ink);entry(c.number,122,277,470,21);
    across(300,110,500);
    cell(L"STATE",c.number.empty()?L"":L"LEONIDA",110,300,95,29);cell(L"CLASS",c.licenseClass,205,300,65,29);
    text(L"CDL LICENSE",278,303,11.5f);rect(270,300,2,29,ink);box(L"YES",false,278,315);box(L"NO",!c.number.empty(),324,315);
    cell(L"YR. LICENSE EXP.",c.expires.substr(0,4),375,300,110,29);
    rect(485,300,2,29,ink);text(L"IF COMMERCIAL MTR",491,303,11.5f);text(L"VEH \"X\" HERE",491,314,11.5f);box(L"",false,588,312);
    // The vehicle
    across(329);
    cell(L"YR. VEHICLE",L"",10,329,110);cell(L"MAKE",p.make,120,329,120);cell(L"STYLE",p.model,240,329,120);cell(L"COLOR",p.color,360,329,120);
    rect(480,329,2,32,ink);text(L"IF PLACARDED HAZARDOUS",486,332,11.5f);text(L"MATERIAL \"X\" HERE",486,343,11.5f);box(L"",false,588,345);
    across(361);
    cell(L"VEHICLE LICENSE NO.",f.plate,10,361,155);cell(L"TRAILER TAG NO.",L"",165,361,120);
    cell(L"STATE",f.plate.empty()?L"":L"LEONIDA",285,361,85);cell(L"YEAR TAG EXPIRES",L"",370,361,110);
    rect(480,361,2,32,ink);text(L"IF COMPANION CITATION(S)",486,364,11.5f);text(L"\"X\" HERE",486,375,11.5f);box(L"",false,588,377);
    across(393);
    text(L"UPON A PUBLIC STREET OR HIGHWAY, OR OTHER LOCATION, NAMELY",16,396,11.5f);entry(f.street,16,405,580);
    across(425);
    text(L"FT.",16,431,11.5f);across(440,36,110);text(L"MILES",156,431,11.5f);across(440,192,130);
    const wchar_t* ways[]{L"N",L"S",L"E",L"W"};
    for(int i=0;i<4;++i)box(ways[i],false,350+44.f*i,428);
    across(446);
    text(L"DID UNLAWFULLY COMMIT THE FOLLOWING OFFENSE. CHECK ONLY ONE OFFENSE EACH CITATION.",310,448,12.5f,ink,1,1);
    across(462);
    // The offense
    box(L"UNLAWFUL SPEED",f.code.rfind(L"S-",0)==0,14,470);across(485,125,100);
    text(L"MPH    SPEED APPLICABLE",230,473,12);across(485,372,100);text(L"MPH",478,473,12);
    if(f.speed){entry(std::to_wstring(f.speed),160,466,60);entry(std::to_wstring(f.limit),407,466,60);}
    box(L"INTERSTATE",false,40,491);box(L"4-LANE HWY WITH 20 FT. MEDIAN OUTSIDE BUS. OR RES. DIST",false,160,491);
    const std::tuple<const wchar_t*,bool,bool> offenses[]{ // label, checked, indented
        {L"CARELESS DRIVING",is({L"M-203"}),false},{L"SAFETY BELT VIOLATION",is({L"F-501"}),false},{L"EXPIRED DRIVER LICENSE",is({L"P-403"}),false},
        {L"VIOLATION OF TRAFFIC CONTROL DEVICE",is({L"M-202"}),false},{L"IMPROPER OR UNSAFE EQUIPMENT",f.code.rfind(L"E-",0)==0,false},{L"(4) MONTHS OR LESS",false,true},
        {L"VIOLATION OF RIGHT-OF-WAY",is({L"M-204"}),false},{L"EXPIRED TAG",is({L"P-401"}),false},{L"MORE THAN (4) MONTHS",false,true},
        {L"IMPROPER LANE CHANGE OR COURSE",is({L"M-205"}),false},{L"SIX (6) MONTHS OR LESS",false,true},{L"NO VALID DRIVER LICENSE",is({L"P-404"}),false},
        {L"IMPROPER PASSING",is({L"M-206"}),false},{L"MORE THAN SIX (6) MONTHS",false,true},{L"LICENSE SUSPENDED OR REVOKED",is({L"P-405"}),false},
        {L"CHILD RESTRAINT",is({L"F-502"}),false},{L"NO PROOF OF INSURANCE",is({L"P-402"}),false},{L"FAILURE TO STOP AT SIGNAL",is({L"M-201"}),false}};
    constexpr float columns[]{14,240,430};
    for(size_t i=0;i<std::size(offenses);++i){
        const auto& [label,on,inner]=offenses[i];
        box(label,on,columns[i%3]+(inner?14.f:0.f),513+19.f*float(i/3));
    }
    box(L"DRIVING UNDER THE INFLUENCE OF ALCOHOLIC BEVERAGES, CHEMICAL OR CONTROLLED SUBSTANCES",is({L"M-212"}),14,629);
    across(650);
    text(L"OTHER VIOLATIONS OR COMMENTS PERTAINING TO THE OFFENSE",16,654,11.5f);
    entry(f.violation,16,664,580);across(684);
    entry(f.remarks==violations::remarks[0]?L"":f.remarks,16,690,580);across(708);
    box(L"AGGRESSIVE DRIVING",is({L"M-211"}),14,717);box(L"IN VIOLATION OF STATE STATUTE",!f.code.empty(),160,717);
    rect(350,708,2,28,ink);text(L"SECTION",358,711,11.5f);entry(f.code,358,718,90);
    text(L"CIVIL PENALTY",470,711,11.5f);entry(f.warning?L"WARNING, NO FINE":L"$"+std::to_wstring(f.fine),470,718,135);
    across(736);
    const std::pair<const wchar_t*,bool> crash[]{{L"CRASH",f.crash},{L"PROPERTY DAMAGE",f.crash},{L"INJURY TO ANOTHER",false},{L"SERIOUS INJURY",false},{L"FATAL",false}};
    for(int i=0;i<5;++i){
        const float x=14+120.f*i;
        text(crash[i].first,x,740,11.5f);box(L"YES",crash[i].second,x,752);box(L"NO",!crash[i].second,x+48,752);
    }
    across(772);
    // Court. The hearing itself is on the MDT docket once the ticket is served.
    const bool criminal=f.court && !f.speed,none=f.warning || !f.court;
    box(L"CRIMINAL VIOLATION. COURT APPEARANCE REQUIRED AS INDICATED BELOW",criminal,14,779);
    box(L"INFRACTION. COURT APPEARANCE REQUIRED AS INDICATED BELOW",f.court && !criminal,14,797);
    box(L"INFRACTION WHICH DOES NOT REQUIRE APPEARANCE IN COURT",none,14,815);
    number(803);
    text(L"COURT INFORMATION",16,843,11.5f);
    entry(none?L"NOT REQUIRED":L"SEE THE MDT DOCKET",135,834,440);across(853,130,480);text(L"DATE AND TIME",135,856,10.5f);
    entry(none?L"":L"LEONIDA COUNTY COURT",40,867,400);across(886,20,590);text(L"COURT",310,889,10.5f,ink,0,1);
    text(L"ARREST DELIVERED TO",16,905,11.5f);across(916,135,300);text(L"DATE",445,905,11.5f);across(916,475,135);
    text(L"I AGREE AND PROMISE TO COMPLY AND ANSWER TO THE CHARGES AND INSTRUCTIONS SPECIFIED IN THIS CITATION. I UNDERSTAND",16,922,10.5f);
    text(L"MY SIGNATURE IS NOT AN ADMISSION OF GUILT OR WAIVER OF RIGHTS.",16,932,10.5f);
    const bool refused=f.status==L"Refused to sign";
    if(!p.signature.empty())text(p.signature,40,refused?944.f:942.f,refused?22.f:26.f,refused?0xb3261eff:typed,refused?1:2);
    across(966);text(L"X  SIGNATURE OF VIOLATOR (SIGNATURE IS REQUIRED IF INFRACTION REQUIRES APPEARANCE IN COURT)",16,969,10.5f);
    text(L"Officer "+p.officer,30,979,18,typed,2);entry(p.officer,370,977,100);entry(agency::current().code,500,977,100);
    across(996);text(L"RANK - SIGNATURE OF OFFICER",16,999,10.5f);text(L"ID NO.",370,999,10.5f);text(L"TROOP UNIT",500,999,10.5f);
}
static_assert(patrol::printMs==patrolAudio::printLines*patrolAudio::printLineMs);
// Out of the printer beside the officer while the camera is on it, a line at a time with the sound. Then on the right.
static void paintTicket(float screenX,const terminal::Paper& p) {
    const float scale=(std::min)(1.f,.94f/(ticketWidth*screenX)),dx=screenX*scale,dy=scale/1080.f;
    const float left=1.f-(ticketWidth+36)*dx,high=ticketHeight*dy,rest=(1.f-high)/2;
    const auto fed=GetTickCount64()-p.printed;
    const float out=fed<patrol::printMs?float(fed/patrolAudio::printLineMs)/patrolAudio::printLines:1.f;
    if(screenItems && patrol::printerShown()){
        screenItems(left,rest,ticketWidth*dx,high);
        paintTicket(p,left,rest+(1.f-out)*high,dx,dy,out*ticketHeight);
        screenItems(0,0,0,0);
        return;
    }
    if(fed<600)return; // the camera may be on its way to the printer
    paintTicket(p,left,1.f-(1.f-rest)*out,dx,dy);
}
// The tester itself is in the officer's hand: this is what its little display says.
static void paintBreathReading(float screenX,const patrol::BreathView& b) {
    constexpr float wide=300.f,high=104.f;
    const float dy=1.f/1080.f,left=.5f-wide/2*screenX,top=1.f-300*dy;
    auto rect=[&](float x,float y,float w,float h,uint32_t color){hud->rect(left+x*screenX,top+y*dy,w*screenX,h*dy,color);};
    auto text=[&](const std::wstring& value,float x,float y,float px,uint32_t color,int font=0){hud->text(value.c_str(),left+x*screenX,top+y*dy,px*dy/.06f,color,1,font);};
    constexpr uint32_t white=0xf2f4f6ff,quiet=0xa9b1baff;
    rect(0,0,wide,high,0x0e1114d9);
    if(b.done){
        const bool over=b.bac>=8;
        wchar_t reading[16];swprintf_s(reading,L"0.%02d",b.bac);
        rect(0,0,4,high,over?0xe0524aff:0x4fb56bff);
        text(reading,wide/2,12,46,white,1);
        text(over?L"Over the 0.08 limit":b.bac?L"Under the 0.08 limit":L"No alcohol",wide/2,68,19,over?0xff9a90ff:quiet);
        return;
    }
    const float share=(std::min)(1.f,float(GetTickCount64()-b.since)/patrol::breathBlowMs);
    text(L"Breath test",wide/2,14,22,white,1);text(L"The driver is blowing",wide/2,43,18,quiet);
    rect(24,76,wide-48,6,0x3a4149ff);rect(24,76,(wide-48)*share,6,white);
}
// Being written: the form itself, and what is left to choose beside it.
static void paintTicketDesk(float screenX,const terminal::Paper& p) {
    constexpr float gap=18.f,side=350.f;
    const float scale=(std::min)(1.f,.96f/((ticketWidth+gap+side)*screenX)),dx=screenX*scale,dy=scale/1080.f;
    const float left=(1.f-(ticketWidth+gap+side)*dx)/2,top=(1.f-ticketHeight*dy)/2,desk=left+(ticketWidth+gap)*dx;
    paintTicket(p,left,top,dx,dy);
    auto rect=[&](float x,float y,float w,float h,uint32_t color){hud->rect(desk+x*dx,top+y*dy,w*dx,h*dy,color);};
    auto text=[&](const std::wstring& value,float x,float y,float px,uint32_t color,int font=0){
        hud->text(value.c_str(),desk+x*dx,top+y*dy,px*dy/.06f,color,0,font);
    };
    const auto& rows=choices(state);
    const auto note=wrapHud(positionNote,side-32,18,4);
    const float height=104+44.f*rows.size()+(note.empty()?0.f:14+21.f*note.size());
    rect(0,0,side,height,0x142a3af5);
    text(title(),16,12,27,0xffffffff,1);
    text(L"The driver's details are filled in for you.",16,44,17,0xc7d8dcff);
    float y=70;
    for(size_t i=0;i<rows.size();++i,y+=44){
        const bool active=i==selected;
        rect(10,y,side-20,40,active?0x006a70ff:0x203949ff);
        if(active)rect(10,y,4,40,0xd9ba79ff);
        text(fitLabel(rows[i].label,side-50,21),24,y+9,21,0xffffffff,active?1:0);
    }
    for(const auto& line:note){text(line,16,y+8,18,0xffd98aff);y+=21;}
    text(L"\u2191\u2193 Browse    Enter Change    \u2190 Back",16,height-27,17,0xc7d8dcff);
}
