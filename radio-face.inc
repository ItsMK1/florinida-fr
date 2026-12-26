// Menu coordinates inside the handset display, in design pixels.
static void paintRadioFace(float screenX) {
    // Twice the resource crop (186,18)..(414,582). The live LCD replaces the
    // photographed UI from (232,275) to (368,503) on the original 600px square.
    constexpr float bodyW=456, bodyH=1128;
    const float scale=(std::min)(.88f,.95f/(bodyW*screenX));
    const float dx=screenX*scale, dy=scale/1080.f;
    const float left=1.f-bodyW*dx-22.f*screenX, top=(1.f-bodyH*dy)*.5f;
    hud->handset(left,top,bodyW*dx,bodyH*dy);
    constexpr float faceX=92, faceY=514, w=272, h=456;
    auto rect=[&](float x,float y,float width,float height,uint32_t color){
        hud->rect(left+(faceX+x)*dx,top+(faceY+y)*dy,width*dx,height*dy,color);
    };
    auto text=[&](const std::wstring& value,float x,float y,float px,uint32_t color,int font=0,int align=0){
        hud->text(value.c_str(),left+(faceX+x)*dx,top+(faceY+y)*dy,px*dy/.06f,color,align,font);
    };
    constexpr uint32_t white=0xffffffff, ink=0x172332ff, quiet=0x455569ff, blue=0x0068aaff;
    rect(0,0,w,h,0xeff3f6ff);
    rect(0,0,w,34,0x282e35ff);
    text(L"FLORINIDA FR",11,7,16,white,1);
    text(unit?unit->label:signIn<=SignIn::Departments?L"RADIO":agency::current().code,w-38,8,14,white,1,2);
    for(int i=0;i<4;++i) rect(w-29+5.f*i,20-4.f*i,3,4.f*(i+1),white);
    rect(0,34,w,47,white);
    rect(0,81,w,2,0xb1bbc6ff);
    const auto& rows=choices(state);
    const std::wstring heading=title();
    if(fitLabel(heading,w-67,19)==heading) text(heading,11,46,19,ink,1);
    else {
        const auto header=wrapHud(heading,w-67,16,2);
        float lineY=header.size()==1?48.f:38.f;
        for(const auto& line:header) { text(line,11,lineY,16,ink,1); lineY+=19; }
    }
    text(std::to_wstring(selected+1)+L"/"+std::to_wstring(rows.size()),w-10,49,15,blue,1,2);
    float y=94;
    auto lines=[&](std::wstring message,bool strong,size_t maxLines){
        for(auto& line:wrapHud(std::move(message),w-24,16,maxLines)) {
            text(line,12,y,16,strong?ink:quiet,strong?1:0); y+=20;
        }
    };
    if(menu==Page::Radio && state>=State::Offer) {
        lines(stop().location,true,2);
        if(state==State::EnRoute && !routeDistance.empty()) lines(routeDistance,false,1);
    }
    lines(detail(),false,5);
    y+=10;
    // Every selected row has room for two lines, including long workshop and booking actions.
    const size_t capacity=static_cast<size_t>((std::max)(1,int((h-40-y)/45)));
    const size_t first=selected>=capacity?selected-capacity+1:0;
    for(size_t i=first;i<rows.size() && i<first+capacity;++i) {
        const bool active=i==selected;
        const bool soon=rows[i].tool==Tool::Soon;
        rect(0,y,w,45,active?(soon?quiet:blue):white);
        if(!active) rect(10,y+44,w-20,1,0xcbd4dcff);
        text(std::to_wstring(i+1),10,y+13,14,active?white:quiet,1);
        const float size=soon?16.f:18.f;
        const auto wrapped=wrapHud(menuRowLabel(rows[i],i),w-55,size,2);
        float lineY=y+(wrapped.size()>1?2.f:11.f);
        for(const auto& line:wrapped) {
            text(line,32,lineY,size,active?white:soon?quiet:ink,active); lineY+=20;
        }
        if(rows[i].tool==Tool::Navigate) text(L">",w-11,y+11,16,active?white:blue,1,2);
        y+=45;
    }
    rect(0,h-37,w,2,0x9eabb8ff);
    rect(0,h-35,w,35,white);
    text(L"Alt + row",10,h-26,14,quiet);
    text(L"Enter Select",w*.5f,h-26,14,blue,1,1);
    text(menu==Page::Lighting?L"F2 Cycle":L"F3 / Y Bind",w-10,h-26,14,quiet,0,2);
}

