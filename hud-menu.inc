static const HudApi* hud;
static void (*tabletFrame)(float,float,float,float)=nullptr;
static void (*screenItems)(float,float,float,float)=nullptr; // the following items go on the car's laptop; w 0 ends
static FlorinidaDashFn dashUnits=nullptr; // the radar and plate reader; null in an older renderer
static void (*cameraMark)(float,float,float,float)=nullptr;
static bool hudVisible;
// Every text the mod paints goes through here: translated, then shaped for the renderer.
static const HudApi* translatedHud(const HudApi* renderer){
    static const HudApi* real;
    static HudApi api;
    real=renderer;api=*renderer;
    api.text=[](const wchar_t* value,float x,float y,float scale,uint32_t color,int align,int font){
        real->text(language::drawn(value).c_str(),x,y,scale,color,align,font);
    };
    return &api;
}
// In 1080p pixels. Both units and the gaps under them take dashHeight above the status strip.
static float dashWidth(float sx){return (std::min)(400.f,.92f/sx);}
static float dashHeight(float sx){return dashWidth(sx)*(FlorinidaRadarAspect+FlorinidaReaderAspect)+12;}

static void clearHud() {
    if(hudVisible && hud) hud->clear();
    hudVisible=false;
}
// The siren box: bottom right, the same lamps and tones the keys act on.
static void paintSirenBox(float sx,unsigned view){
    constexpr float sy=1.f/1080.f,w=432,pad=8,gap=5,row=34,h=pad*2+row*2+gap;
    const float x0=1.f/sx-w-28,y0=1080-h-28;
    const auto box=[&](float x,float y,float bw,float bh,uint32_t color){hud->rect(x*sx,y*sy,bw*sx,bh*sy,color);};
    const auto lamp=[&](float x,float y,float bw,const wchar_t* label,bool on,uint32_t color){
        box(x,y,bw,row,on?color:0x22282dff);
        hud->text(label,(x+bw*.5f)*sx,(y+9)*sy,15*sy/.06f,on?0x0c1013ff:0xa9b2b8ff,1,1);
    };
    const bool flash=GetTickCount64()/170%2==0;
    const auto signal=sirenBox::Signal(view>>8&3u);
    constexpr uint32_t amber=0xffc747ff,green=0x59e666ff;
    box(x0,y0,w,h,0x0d1013e0);
    float x=x0+pad;const float y=y0+pad,arrow=30,wide=(w-pad*2-arrow*2-gap*6)/5;
    lamp(x,y,arrow,L"<",flash && (signal==sirenBox::Signal::Left || signal==sirenBox::Signal::Hazards),green);x+=arrow+gap;
    lamp(x,y,wide,L"LIGHTS",(view&2)!=0,flash?0xfa5c57ff:0x5c9effff);x+=wide+gap;
    lamp(x,y,wide,L"SIREN",(view&(4|64))!=0,amber);x+=wide+gap;
    lamp(x,y,wide,L"HORN",(view&8)!=0,amber);x+=wide+gap;
    lamp(x,y,wide,L"2ND",(view&16)!=0,amber);x+=wide+gap;
    lamp(x,y,wide,L"BEAM",(view&32)!=0,0xf2f7ffff);x+=wide+gap;
    lamp(x,y,arrow,L">",flash && (signal==sirenBox::Signal::Right || signal==sirenBox::Signal::Hazards),green);
    // Without the extra recordings only the car's own siren is offered.
    const unsigned tones=view&128?sirenBox::toneCount:1u,chosen=view>>10&7u;
    const float each=(w-pad*2-gap*float(tones-1))/float(tones);
    x=x0+pad;
    for(unsigned i=0;i<tones;++i,x+=each+gap)lamp(x,y+row+gap,each,sirenBox::tones[i],i==chosen && (view&4),amber);
}
// 0.8.0: an open wheel queues its snapshot between the HUD draw and publish (a refusing renderer closes it).
static void publishHud() {
    if(actionWheel::active()) {
        if(actionWheel::switchHint) { // above the wheel, whose radius is .32 of the height
            RECT client{};GetClientRect(actionWheel::window,&client);
            const float sx=client.right>0 && client.bottom>0?float(client.bottom)/(1080.f*client.right):1.f/1920.f;
            constexpr float sy=1.f/1080.f,top=132.f;
            hud->rect(.5f-150*sx,top*sy,300*sx,38*sy,0x142a3af0);hud->rect(.5f-150*sx,(top+36)*sy,300*sx,2*sy,0xd9ba79ff);
            hud->rect(.5f-138*sx,(top+6)*sy,30*sx,26*sy,0xf6f6f6ff);
            hud->text(actionWheel::switchHint,.5f-123*sx,(top+8)*sy,21*sy/.06f,0x142a3aff,1,1);
            hud->text((std::wstring(L"NEXT PAGE:  ")+actionWheel::nextName()).c_str(),.5f-94*sx,(top+8)*sy,21*sy/.06f,0xffffffff,0,1);
        }
        actionWheel::paint();
    }
    hud->publish();
}

static std::wstring menuRowLabel(const Choice& row,size_t i) {
    if(menu==Page::Radio && state==State::Scene && row.tool==Tool::None && i==0) return stop().radioAction;
    if(row.tool==shown && shown==Tool::Show) return L"Hide XYZ";
    if(row.tool==shown && shown==Tool::ShowH) return L"Hide XYZH";
    if(row.tool==Tool::Character) return dialCharacters[dialIndex]==L'<'?L"Backspace":std::wstring(L"Enter   ")+dialCharacters[dialIndex];
    return row.label;
}
// Conservative Segoe UI advances keep radio and terminal text inside each column.
static float hudAdvance(wchar_t c,float px) {
    if(c==L' ') return .31f*px;
    if(wcschr(L"ilI.,:!|'()",c)) return .35f*px;
    if(wcschr(L"MWmw@%&#",c)) return .92f*px;
    return (iswupper(c)?.74f:.61f)*px;
}
static std::wstring fitLabel(const std::wstring& source,float width,float px) {
    const auto label=language::tr(source);
    float used=0;
    size_t end=0;
    for(;end<label.size();++end) {
        used+=hudAdvance(label[end],px);
        if(used>width) break;
    }
    if(end==label.size()) return label;
    while(end && used+px>width) used-=hudAdvance(label[--end],px);
    return label.substr(0,end)+L"…";
}
static std::vector<std::wstring> wrapHud(std::wstring value,float width,float px,size_t maxLines) {
    value=language::tr(value);
    std::vector<std::wstring> lines;
    while(!value.empty() && lines.size()<maxLines) {
        float used=0;
        size_t end=0,space=0;
        for(;end<value.size() && value[end]!=L'\n';++end) {
            used+=hudAdvance(value[end],px);
            if(used>width) break;
            if(value[end]==L' ') space=end;
        }
        if(end<value.size() && value[end]!=L'\n' && space) end=space;
        if(end<value.size() && lines.size()+1==maxLines) {lines.push_back(fitLabel(value,width,px));break;}
        if(end==0 && value.front()!=L'\n') end=1;
        lines.push_back(value.substr(0,end));
        value.erase(0,end);
        value.erase(0,value.find_first_not_of(L" \n"));
    }
    return lines;
}
#include "radio-face.inc"

static std::wstring printedDate(const std::wstring& iso) {
    if(iso.size()!=10 || iso[4]!=L'-' || iso[7]!=L'-') return iso;
    return iso.substr(5,2)+L"/"+iso.substr(8,2)+L"/"+iso.substr(0,4);
}

static void paintLicense(float screenX,const terminal::HeldLicense& card) {
    constexpr float width=728.f,height=424.f;
    const float scale=(std::min)(1.f,.94f/(width*screenX));
    const float dx=screenX*scale,dy=scale/1080.f;
    const float left=(1.f-width*dx)/2,top=(1.f-(height+54)*dy)/2;
    auto rect=[&](float x,float y,float w,float h,uint32_t color){
        hud->rect(left+x*dx,top+y*dy,w*dx,h*dy,color);
    };
    auto text=[&](const std::wstring& value,float x,float y,float px,uint32_t color,int font=0){
        hud->text(value.c_str(),left+x*dx,top+y*dy,px*dy/.06f,color,0,font);
    };
    constexpr uint32_t green=0x12554cff, ink=0x152f32ff;
    auto field=[&](const wchar_t* label,const std::wstring& value,float x,float y,float maxWidth){
        text(label,x,y,13,green,1);
        float units=0;
        for(const auto c:value) units+=hudAdvance(c,1.f);
        const float size=units>0?(std::min)(20.f,maxWidth/units):20.f;
        text(value,x,y+16,size,ink,1);
    };
    hud->licensePaper(left,top,width*dx,height*dy);
    text(L"Leonida",23,9,49,green,2);
    text(L"DRIVER LICENSE",249,26,28,green,1);
    rect(22,68,width-44,2,0x286a6055);
    constexpr float photoX=24,photoY=91,photoW=168,photoH=224;
    rect(photoX-2,photoY-2,photoW+4,photoH+4,0x89aba3ff);
    rect(photoX,photoY,photoW,photoH,0xd5e4dcff);
    text(L"PHOTO",photoX+53,photoY+84,17,green,1);
    text(L"Unavailable",photoX+37,photoY+112,17,ink);
    if(card.subject.portrait)hud->portrait(card.subject.token,left+photoX*dx,top+photoY*dy,photoW*dx,photoH*dy,0,0,0,0);
    const auto& d=card.document;
    field(L"DLN",d.number,215,85,299);
    field(L"CLASS",d.licenseClass,565,85,135);
    text(fitLabel(d.last,475,33),214,133,33,ink,1);
    text(fitLabel(d.first,475,24),215,171,24,ink);
    field(L"ADDRESS",d.address,215,209,477);
    field(L"DATE OF BIRTH",printedDate(d.dob),215,261,184);
    field(L"SEX",d.sex,408,261,75);
    field(L"HEIGHT",d.height,528,261,163);
    rect(22,327,width-44,1,0x286a6077);
    field(L"ISSUED",printedDate(d.issued),24,340,173);
    field(L"EXPIRES",printedDate(d.expires),215,340,177);
    field(L"RESTRICTIONS",d.restrictions,402,340,155);
    field(L"ENDORSEMENTS",d.endorsements,566,340,143);
    text(L"STATE OF LEONIDA   /   MOTOR VEHICLE DIVISION",24,394,13,green,1);
    rect(10,height+7,width-20,40,0x152b36f2);
    text(patrol::mdcInReach()?L"Enter / Right   Verify in MDT":L"Enter / Right   Verify by radio",25,height+17,17,0xf3fcf9ff,1);
    text(L"Left   Back",width-114,height+17,17,0xd3e3dfff);
}

#include "ticket-form.inc"
#include "body-cam.inc"

static std::wstring unitStatus() {
    if(state==State::Off) return L"Off duty";
    if(patrol::trafficPursuit()) return L"In call  /  Pursuit";
    if(state==State::Busy) return L"Busy";
    if(state<State::EnRoute) return L"Available";
    return L"In call  /  "+subjectOf(stop());
}
// the choices stand beside the person as the game's own action list does. A thin line with a
// node per row, the key on the highlighted row, white capitals with a dark edge, rows further up or down faded. What the
// person says is a subtitle. Nothing is boxed and no radio is drawn.
static void paintConversation(float sx) {
    constexpr float sy=1.f/1080.f,row=42.f,size=25.f;
    constexpr size_t most=6;
    const float middle=.5f/sx;
    auto rect=[&](float x,float y,float w,float h,uint32_t color){hud->rect(x*sx,y*sy,w*sx,h*sy,color);};
    auto text=[&](const std::wstring& value,float x,float y,float px,uint32_t color,int align){
        const uint32_t edge=0x0a0a0c00u|((color&0xffu)*7u/8u);
        for(const auto& o:{std::pair<float,float>{-1.6f,0.f},{1.6f,0.f},{0.f,-1.6f},{0.f,1.6f},{1.3f,1.3f}})
            hud->text(value.c_str(),(x+o.first)*sx,(y+o.second)*sy,px*sy/.06f,edge,align,1);
        hud->text(value.c_str(),x*sx,y*sy,px*sy/.06f,color,align,1);
    };
    auto disc=[&](float x,float y,float r,uint32_t color){ // an octagon from three bars
        rect(x-r,y-r*.45f,2*r,r*.9f,color);rect(x-r*.45f,y-r,r*.9f,2*r,color);rect(x-r*.75f,y-r*.75f,r*1.5f,r*1.5f,color);
    };
    const auto& rows=choices(state);
    const size_t shownRows=(std::min)(rows.size(),most);
    const size_t first=rows.size()<=most || !selected?0:(std::min)(selected-1,rows.size()-most);
    const float x=(std::min)(middle+190.f,1.f/sx-430.f),top=392.f;
    // Allow dialogue to use the available width. hudAdvance() allows .74 of the
    // height per capital. The same shot measures about .50. Lines may use the room up to the screen edge, 620 at most,
    // and a longer one takes a second line instead of losing its end.
    constexpr float estimate=1.3f; // hudAdvance() width over drawn width, kept below the measured 1.4
    const float room=(std::min)(620.f,1.f/sx-x-34.f-24.f)*estimate;
    std::vector<std::vector<std::wstring>> labels;
    std::vector<float> at;
    float end=top;
    for(size_t k=0;k<shownRows;++k){
        std::wstring label=rows[first+k].label;
        for(auto& c:label)c=towupper(c);
        labels.push_back(wrapHud(label,room,size+4.f,2)); // measured as the larger, selected row: nothing jumps
        if(labels.back().empty())labels.back().push_back(L"");
        at.push_back(end);
        end+=row+(labels.back().size()>1?size+3.f:0.f);
    }
    if(shownRows>1){
        rect(x-2.2f,top,4.4f,at.back()-top,0x0a0a0c78);
        rect(x-1.f,top,2.f,at.back()-top,0xffffffb4);
    }
    for(size_t k=0;k<shownRows;++k){
        const size_t i=first+k;
        const float y=at[k];
        const bool active=i==selected,faded=!active && ((k==0 && first>0) || (k+1==shownRows && i+1<rows.size()));
        if(active){
            const auto key=keyLabel(keys[Select]);
            float units=0;for(const auto c:key)units+=hudAdvance(c,14.f);
            const float w=(std::max)(34.f,units+16.f);
            const float left=(std::min)(x-w*.5f,x+20.f-w); // a long key name grows away from the words
            rect(left-1.5f,y-15.f,w+3.f,30.f,0x0a0a0c8c);
            rect(left+2.f,y-17.f,w-4.f,34.f,0xffffffff);rect(left,y-15.f,w,30.f,0xffffffff);
            hud->text(key.c_str(),(left+w*.5f)*sx,(y-9.f)*sy,14.f*sy/.06f,0x15161aff,1,1);
        }else{
            disc(x,y,8.f,faded?0x0a0a0c50:0x0a0a0cb4);disc(x,y,6.2f,faded?0xffffff5a:0xffffffff);
        }
        const float px=active?size+4.f:size;
        for(size_t l=0;l<labels[k].size();++l)
            text(labels[k][l],x+34.f,y-px*.62f+(size+3.f)*float(l),px,active?0xffffffff:faded?0xffffff66:0xffffffe6,0);
    }
    const std::wstring said=detail();
    if(!said.empty() && said!=L"Choose a question."){
        const float wide=(std::min)(900.f,.8f/sx)*estimate;
        const auto lines=wrapHud(said,wide,24,3);
        float y=905.f-30.f*float(lines.size());
        std::wstring who=title();
        for(auto& c:who)c=towupper(c);
        text(who,middle,y-24.f,15,0xf2cf86ff,1);
        for(const auto& line:lines){text(line,middle,y,24,0xffffffff,1);y+=30.f;}
    }
}
#include "field-cards.inc"
static void paintMenu(HWND game) {
    if(!hud) return;
    RECT client{};
    GetClientRect(game,&client);
    // Layout in units of 1080p height. Preserve the proportions on ultrawide displays.
    float sx=client.right>0 && client.bottom>0 ? float(client.bottom)/(1080.f*client.right) : 1.f/1920.f;
    constexpr float sy=1.f/1080.f;
    constexpr float width=398, pad=15;
    float left=22;
    constexpr uint32_t paper=0xfff6ffff, ink=0x201829ff, muted=0xead9ebff, pink=0xff77baff;
    float y=36;
    auto rect=[&](float x,float top,float w,float h,uint32_t color){
        hud->rect((left+x)*sx,top*sy,w*sx,h*sy,color);
    };
    auto text=[&](const std::wstring& value,float x,float top,float pixels,uint32_t color,int font=0,int align=0){
        hud->text(value.c_str(),(left+x)*sx,top*sy,pixels/(1080.f*.06f),color,align,font);
    };
    auto note=[&](std::wstring value,uint32_t color){
        value=language::tr(value);
        while(!value.empty()){
            size_t n=(std::min)(value.size(),size_t(43));
            if(n<value.size()){
                auto space=value.rfind(L' ',n);
                if(space!=std::wstring::npos && space>0) n=space;
            }
            rect(0,y,width,23,0x211a2bf0);
            text(value.substr(0,n),pad,y+2,15,color);
            value.erase(0,n);
            value.erase(0,value.find_first_not_of(L' '));
            y+=23;
        }
    };
    if(state!=State::Off && (!opened || menu!=Page::MDT)) {
        const auto status=unitStatus();
        const uint32_t accent=status==L"Available"?0x75dab3ff:status==L"Busy"?0xf1ba65ff:0x77bdffff;
        const float x=0.024f/sx, top=681.f, w= (std::min)(342.f,.92f/sx);
        rect(x,top,w,32,0x12202de8);
        rect(x,top,4,32,accent);
        text(L"STATUS",x+12,top+8,13,accent,1);
        // A granted world interaction can still lose to the game's window
        // prompt. Keep the actual shortcut in the existing status strip.
        const bool towKey=!opened && displayedField.label && displayedField.action==patrol::Action::MarkTowVehicle &&
            keys[MarkTowKey] && keys[MarkTowKey]!='F';
        const auto towText=towKey?keyLabel(keys[MarkTowKey])+L"  Mark for tow":std::wstring{};
        const float keyWidth=towKey?173.f:0.f;
        text(fitLabel(status,w-86-keyWidth,towKey?14.f:18.f),x+74,top+(towKey?8.f:5.f),towKey?14.f:18.f,paper,1);
        if(towKey)text(fitLabel(towText,keyWidth,14),x+w-10,top+8,14,accent,1,2);
        if(const auto lidar=patrol::lidarReading()) {
            const auto plate=[](const std::wstring& value,bool seen,wchar_t (&out)[12]){
                std::wstring letters=!seen?L"":value.empty()?L"--------":value;
                for(auto& c:letters)c=towupper(c);
                wcsncpy_s(out,letters.c_str(),_TRUNCATE);
            };
            FlorinidaDashPayload dash{sizeof(dash),x*sx,0,dashWidth(sx)*sx,0};
            dash.y=(top-6)*sy-dash.w/sx*FlorinidaRadarAspect*sy;
            dash.readerY=dash.y-(6+dash.w/sx*FlorinidaReaderAspect)*sy;
            for(int i=0;i<2;++i){
                const auto& r=i?lidar->rear:lidar->front;
                dash.target[i]=r.mph.value_or(-1);dash.closing[i]=r.closing;plate(r.plate,r.hasTarget,dash.plate[i]);
            }
            dash.patrol=lidar->patrolMph.value_or(-1);
            dash.locked=-1;dash.limit=lidar->limit;
            if(const auto& lock=lidar->lock){
                dash.locked=lock->target.mph.value_or(-1);dash.lockedRow=lock->rear;dash.lockedClosing=lock->target.closing;
                plate(lock->target.plate,true,dash.lockedPlate);
            }
            if(dashUnits)dashUnits(&dash);
        }
    }
    paintBodyCam(sx); // first, so every card and page is over it
    if(const auto siren=opened || !sirenPanel?0u:patrol::sirenView())paintSirenBox(sx,siren);
    if(const auto blow=patrol::breathTester();blow.since)paintBreathReading(sx,blow);
    const bool showingLicense=opened && menu==Page::MDT && !terminal::pages.empty() &&
        terminal::screen()==terminal::Screen::PresentedLicense && terminal::heldLicense.has_value();
    if(showingLicense) {
        paintLicense(sx,*terminal::heldLicense);
    } else if(opened && menu==Page::MDT && !terminal::pages.empty() && terminal::screen()==terminal::Screen::TicketForm) {
        paintTicketDesk(sx,terminal::preview);
    } else if(const auto view=opened && menu==Page::MDT?patrol::mdcView():patrol::MdcView::Tablet;view==patrol::MdcView::Opening) {
        // The camera is still leaning in.
    } else if(opened && menu==Page::MDT) {
        const bool laptop=view==patrol::MdcView::Laptop;
        const float w=(std::min)(laptop?1152.f:1010.f,.96f/sx); // the laptop's 16:9 at 648 high
        const float side=w>=690.f?186.f:0.f, body=side+22.f, right=w-22.f;
        constexpr float top=207.f, bottom=855.f;
        constexpr uint32_t navy=0x142a3aff, white=0xfbfdfdff, charcoal=0x173344ff, teal=0x006a70ff;
        left=(1.f/sx-w)*.5f;
        if(laptop)screenItems(left*sx,top*sy,w*sx,(bottom-top)*sy);
        else if(!tabletFrame)rect(-6,top-6,w+12,bottom-top+12,0x11191efa);
        rect(0,top,w,bottom-top,0xecf1f2ff);
        rect(0,top,w,78,navy);
        const bool seal=agency::selected.load()==agency::keyLento;
        if(seal)hud->badge((left+11)*sx,(top+7)*sy,64*sx,64*sy);
        text(agency::current().mdc,seal?86.f:17.f,top+12,25,white,1);
        text(L"Mobile data terminal",seal?87.f:18.f,top+44,16,0xc7d8dcff);
        SYSTEMTIME time{}; GetLocalTime(&time);
        wchar_t clock[16]{}; swprintf_s(clock,L"%02u:%02u",unsigned(time.wHour),unsigned(time.wMinute));
        text(clock,right,top+25,20,white,1,2);
        rect(0,top+78,w,3,0xcda85eff);
        if(side) {
            rect(0,top+81,side,bottom-top-119,0x203949ff);
            text(L"RECORDS DESK",16,top+108,13,0xacc5ccff,1);
            const wchar_t* desks[]{L"Overview",L"Persons",L"Vehicle plates",L"Court docket"};
            for(unsigned i=0;i<4;++i) {
                const float row=top+142.f+41*i;
                const bool active=terminal::section()==i;
                if(active) {rect(0,row,side,38,0x355365ff);rect(0,row,4,38,0xe6c47dff);}
                text(desks[i],17,row+8,17,white,active);
            }
            rect(16,bottom-144,side-32,1,0x56717eff);
            text(L"UNIT STATUS",16,bottom-129,13,0xacc5ccff,1);
            float statusY=bottom-106;
            for(const auto& line:wrapHud(unitStatus(),side-30,16,2)) {
                text(line,16,statusY,16,white,1);statusY+=20;
            }
        }
        y=top+104;
        text(fitLabel(title(),right-body,27),body,y,27,charcoal,1);
        y+=46;
        const auto message=std::wstring(detail());
        for(const auto& line:wrapHud(message,right-body,17,4)) {
            text(line,body,y,17,0x415b66ff); y+=22;
        }
        y+=13;
        if(!terminal::plateDetails.empty()) {
            const float cellW=(right-body)/2;
            const float cellH=54;
            for(size_t i=0;i<terminal::plateDetails.size();++i) {
                const auto& field=terminal::plateDetails[i];
                float x=body+(i%2)*cellW, row=y+static_cast<float>(i/2)*cellH;
                rect(x,row,cellW-3,cellH-3,white);
                text(field.first,x+10,row+4,13,teal,1);
                text(fitLabel(field.second,cellW-22,17),x+10,row+22,17,charcoal,1);
            }
            y+=static_cast<float>((terminal::plateDetails.size()+1)/2)*cellH+10;
        }
        const auto& rows=choices(state);
        const size_t count=static_cast<size_t>((std::max)(1.f,(bottom-49-y)/38.f));
        const size_t first=selected>=count?selected-count+1:0;
        for(size_t i=first;i<rows.size() && i<first+count;++i) {
            const bool active=i==selected;
            rect(body,y,right-body,35,active?teal:white);
            if(active) rect(body,y,4,35,0xd9ba79ff);
            text(std::to_wstring(i+1),body+9,y+8,13,active?white:teal);
            text(fitLabel(rows[i].label,right-body-55,17),body+35,y+6,17,active?white:charcoal,active?1:0);
            y+=38;
        }
        rect(0,bottom-38,w,38,navy);
        const auto help=terminal::atSectionHome()?L"Tab  Desks     ↑↓  Browse     Enter  Select     ←  Back":L"↑↓  Browse     Enter  Select     ←  Back";
        text(fitLabel(help,w-132,14),15,bottom-27,14,white);
        text(std::to_wstring(rows.empty()?0:selected+1)+L" / "+std::to_wstring(rows.size()),right,bottom-27,14,white,1,2);
        // Enclose the existing display after drawing it, rounding only its corners.
        if(laptop)screenItems(0,0,0,0);
        else if(tabletFrame)tabletFrame(left*sx,top*sy,w*sx,(bottom-top)*sy);
    } else if(opened && menu==Page::Dialogue) {
        paintConversation(sx);
    } else if(opened && menu!=Page::Tools && menu!=Page::Coordinates && menu!=Page::Dial) {
        paintRadioFace(sx);
    } else if(!opened) {
        if(const auto shot=GetTickCount64()-patrol::photoTaken();shot<1500) { // the phone's viewfinder, then the flash
            constexpr uint32_t frame=0xffffffe0;
            const float frameX=.28f,frameY=.2f,wide=.44f,high=.6f,bx=.03f,t=.004f;
            for(const float cx:{frameX,frameX+wide-bx})for(const float cy:{frameY,frameY+high-t})hud->rect(cx,cy,bx,t,frame);
            for(const float cx:{frameX,frameX+wide-t*9/16})for(const float cy:{frameY,frameY+high-bx*16/9})hud->rect(cx,cy,t*9/16,bx*16/9,frame);
            if(shot>500 && shot<900)hud->rect(0,0,1,1,0xffffff00|uint32_t(200*(900-shot)/400));
            hud->text(L"EVIDENCE PHOTO",.5f,frameY+.02f,16.f/1080.f/.06f,frame,1,1);
        }
        if(terminal::paper && GetTickCount64()<terminal::paper->until)paintTicket(sx,*terminal::paper);
        // FR's own "H Talk" box sat apart from the native stack. FR never
        // draws Talk: the game draws its own Talk row (focus-actions.inc B45525E9 trial) and physical
        // H stays the shortcut (radio.cpp capture/talkPrompt).
        std::wstring hint;
        const bool tow=displayedField.label && displayedField.action==patrol::Action::MarkTowVehicle;
        // Person actions belong to the game's focus list. Keep keyboard
        // shortcuts active without also drawing a second FR prompt.
        const auto menuActions=targetMask&(patrol::BookPrompt|patrol::StopEscortPrompt|
            patrol::RearLeftPrompt|patrol::RearRightPrompt|patrol::FrontPrompt|patrol::TakeOutPrompt);
        const bool vehicleHint=displayedField.label && !tow && displayedField.car.valid();
        auto reply=closedNotice(); // a live call offer keeps its prompt when feedback joins it
        const bool replying=!reply.empty();
        if(menuActions || vehicleHint) {
            paintActionCards(sx,menuActions,vehicleHint?&displayedField:nullptr,replying?&reply:nullptr);
            publishHud();
            hudVisible=true;
            return;
        }
        // Bottom-left standalone cards, a third larger, above the status strip and minimap (above the lidar
        // panel while it shows). Same priority as before: reply, coordinates, gas, station point.
        const fieldCards::Painter cards{*hud,sx,1.3f,.024f/sx,patrol::lidarReading()?673.f-dashHeight(sx):673.f};
        constexpr float cardLeft=0, cardY=-fieldCards::cardHeight;
        if(replying){
            const auto [section,body]=splitNotice(reply);
            cards.notice(cardLeft,0,fieldCards::accentDispatch,cardHeader(section),body,true);
        }
        else if(shown!=Tool::None) hint=liveXYZ; // Developer coordinates keep their plain readout.
        else if(nearStep && pickupAvailable() && keys[FleetPickup])
            cards.action(cardLeft,cardY,fieldCards::accentDispatch,cardHeader(L"SCENE"),nearStep,keyLabel(keys[FleetPickup]));
        else if(nearGas && pickupAvailable() && keys[FleetPickup])
            cards.action(cardLeft,cardY,fieldCards::accentDispatch,cardHeader(L"ARROW GAS"),L"Repair and refuel",keyLabel(keys[FleetPickup]));
        else if(patrol::ownPoints()){
            if(nearPickup && pickupAvailable() && deskReady()){
                const auto [section,label]=*deskSite==patrol::Duty?std::pair{L"DUTY",L"Go on duty"}:
                    !agency::current().desk && (*deskSite==patrol::Armory || *deskSite==patrol::Locker)?std::pair{L"STATION",L"Armory, locker and vehicles"}:*deskSite==patrol::Armory?std::pair{L"ARMORY",L"Weapons"}:
                    *deskSite==patrol::Locker?std::pair{L"LOCKER",L"Uniforms"}:*deskSite==patrol::Workshop?std::pair{L"WORKSHOP",L"Vehicle upgrades"}:
                    std::pair{L"MOTOR POOL",L"Patrol vehicles"};
                cards.action(cardLeft,cardY,fieldCards::accentDispatch,cardHeader(section),
                    keys[FleetPickup]?label:L"Set Motor pool pickup in Hotkeys",keys[FleetPickup]?keyLabel(keys[FleetPickup]):std::wstring{});
            }
        }
        else if(nearPickup && pickupAvailable()){
            if(state==State::Off)cards.action(cardLeft,cardY,fieldCards::accentDispatch,cardHeader(L"MOTOR POOL"),L"Go on duty in the radio",{});
            else cards.action(cardLeft,cardY,fieldCards::accentDispatch,cardHeader(L"MOTOR POOL"),
                keys[FleetPickup]?L"Patrol vehicles":L"Station services",keys[FleetPickup]?keyLabel(keys[FleetPickup]):std::wstring{});
        }
        if(!hint.empty()) {rect(0,y-3,width,3,pink);note(hint,paper);}
    } else {
        for(int i=0;i<32;++i){
            unsigned r=168+2*i,g=42+i,b=113+i;
            rect(width*i/32,y,width/32+.1f,61,(r<<24)|(g<<16)|(b<<8)|255);
        }
        text(L"Florinida Coords",pad,y+8,39,paper,2);
        y+=61;
        const auto& rows=choices(state);
        rect(0,y,width,34,0x332336ff);
        text(title(),pad,y+7,16,pink,1);
        text(std::to_wstring(selected+1)+L" / "+std::to_wstring(rows.size()),width-pad,y+7,16,paper,1,2);
        y+=34;
        if(menu==Page::Radio && state>=State::Offer) {
            note(stop().location,pink);
            if(state==State::EnRoute && !routeDistance.empty()) note(routeDistance,muted);
        }
        if(menu==Page::Coordinates || menu==Page::Dial) note(coordText.empty()?L"X, Y, Z":coordText,pink);
        if(menu==Page::Tools && shown!=Tool::None) note(liveXYZ,pink);
        note(detail(),muted);
        const size_t first=selected<7?0:selected-6;
        for(size_t i=first;i<rows.size() && i<first+7;++i){
            const auto& row=rows[i];
            bool active=i==selected;
            auto label=menuRowLabel(row,i);
            rect(0,y,width,34,active?0xfff4fcff:0x191522ec);
            if(active) rect(0,y,4,34,pink);
            text(std::to_wstring(i+1),pad,y+8,13,active?ink:pink);
            text(label,pad+24,y+6,18,active?ink:paper,active?1:0);
            if(row.tool==Tool::Navigate) text(L">",width-pad,y+6,18,active?ink:pink,1,2);
            y+=34;
        }
        rect(0,y,width,29,0x82305cff);
        text(logFailed?L"Florinida FR.log write failed":L"Up/Down  Browse     Right/Enter/LMB  Select     Left  Back",pad,y+6,13,paper,1);
    }
    if(opened && (editingRow || editingControl || (enteringNumber && rowNumber))) {
        constexpr float promptWidth=510;
        const auto lines=wrapHud(positionNote,promptWidth-22,16,3);
        const float x=(1.f/sx-promptWidth)*.5f;
        const float height=14.f+21.f*lines.size();
        hud->rect(x*sx,.06f,promptWidth*sx,height/1080.f,0x10232ffa);
        for(size_t i=0;i<lines.size();++i)
            hud->text(lines[i].c_str(),(x+11)*sx,.06f+(7.f+21.f*i)/1080.f,16.f/1080.f/.06f,0xf5f9fbff,0,1);
    }
    publishHud();
    hudVisible=true;
}
