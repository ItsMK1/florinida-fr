// 0.7.0 Test #1: closed-menu KLPD cards, checked through the real paintMenu.
// With FFR_CARD_PREVIEW set, every recorded draw command is also written to
// card-preview.tsv in the current folder for an offline design render.
struct CardCommand { const char* kind; float x,y,w,h,scale; uint32_t rgba; int align,font; std::wstring value; };
static std::vector<CardCommand> cardCommands;
static HudApi cardHud{
    [](float x,float y,float w,float h,uint32_t c){cardCommands.push_back({"rect",x,y,w,h,0,c,0,0,{}});},
    [](const wchar_t* v,float x,float y,float s,uint32_t c,int a,int f){cardCommands.push_back({"text",x,y,0,0,s,c,a,f,v});},
    []{},[]{},
    [](float x,float y,float w,float h){cardCommands.push_back({"handset",x,y,w,h,0,0,0,0,{}});},
    [](float x,float y,float w,float h){cardCommands.push_back({"badge",x,y,w,h,0,0,0,0,{}});},
    [](uint64_t,float x,float y,float w,float h,float,float,float,float){cardCommands.push_back({"portrait",x,y,w,h,0,0,0,0,{}});},
    [](float x,float y,float w,float h){cardCommands.push_back({"licensePaper",x,y,w,h,0,0,0,0,{}});}
};
static FILE* cardPreview=nullptr;
static std::string cardUtf8(const std::wstring& value){
    if(value.empty())return {};
    const int n=WideCharToMultiByte(CP_UTF8,0,value.c_str(),int(value.size()),nullptr,0,nullptr,nullptr);
    std::string out(size_t(n),'\0');
    WideCharToMultiByte(CP_UTF8,0,value.c_str(),int(value.size()),out.data(),n,nullptr,nullptr);
    for(auto& c:out) if(c=='\t'||c=='\n'||c=='\r')c=' ';
    return out;
}
static const std::vector<CardCommand>& paintCards(const char* scenario){
    cardCommands.clear();
    hud=&cardHud;paintMenu(testForeground());hud=nullptr;
    if(cardPreview)
        for(size_t i=0;i<cardCommands.size();++i){
            const auto& c=cardCommands[i];
            fprintf(cardPreview,"%s\t%ld\t%ld\t%zu\t%s\t%.6f\t%.6f\t%.6f\t%.6f\t%.6f\t%08X\t%d\t%d\t%s\n",scenario,
                testClient.right,testClient.bottom,i,c.kind,c.x,c.y,c.w,c.h,c.scale,c.rgba,c.align,c.font,cardUtf8(c.value).c_str());
        }
    return cardCommands;
}
static size_t cardTexts(const std::vector<CardCommand>& cmds,const std::wstring& value){
    return size_t(std::count_if(cmds.begin(),cmds.end(),[&](const CardCommand& c){return !strcmp(c.kind,"text") && c.value==value;}));
}
static bool cardTextContains(const std::vector<CardCommand>& cmds,const wchar_t* part){
    return std::any_of(cmds.begin(),cmds.end(),[&](const CardCommand& c){return !strcmp(c.kind,"text") && c.value.find(part)!=std::wstring::npos;});
}
static size_t cardRects(const std::vector<CardCommand>& cmds,uint32_t rgba){
    return size_t(std::count_if(cmds.begin(),cmds.end(),[&](const CardCommand& c){return !strcmp(c.kind,"rect") && c.rgba==rgba;}));
}
static const CardCommand* cardText(const std::vector<CardCommand>& cmds,const std::wstring& value){
    for(const auto& c:cmds) if(!strcmp(c.kind,"text") && c.value==value) return &c;
    return nullptr;
}
// Every card panel and its text stay on screen with the 32 px right safe margin.
static void requireCardBounds(const std::vector<CardCommand>& cmds){
    const float sx=float(testClient.bottom)/(1080.f*float(testClient.right));
    size_t panels=0;
    for(const auto& c:cmds){
        if(!strcmp(c.kind,"rect") && c.rgba==fieldCards::cardNavy){
            ++panels;
            require(c.x>=0 && c.y>=0 && c.y+c.h<=1.f && c.x+c.w<=1.f-31.f*sx);
        }
        if(!strcmp(c.kind,"text")) require(c.x>=0 && c.x<=1.f && c.y>=0 && c.y<=1.f && c.value.find(L"…")==std::wstring::npos);
    }
    require(panels>0);
}
static void exerciseFieldCards(){
    const bool preview=GetEnvironmentVariableW(L"FFR_CARD_PREVIEW",nullptr,0)>0;
    if(preview){
        require(fopen_s(&cardPreview,"card-preview.tsv","w")==0 && cardPreview);
        fputs("scenario\tclient_w\tclient_h\tseq\tkind\tx\ty\tw\th\tscale\trgba\talign\tfont\ttext\n",cardPreview);
    }
    const auto oldClient=testClient;const bool oldOpened=opened,oldHold=ownsHold,oldPhone=phoneRequested;
    const auto oldState=state;const auto* oldUnit=unit;const auto oldField=displayedField;const auto oldMask=targetMask;
    const auto oldNotice=notice;const auto oldUntil=noticeUntil;const auto oldKeys=keys,oldChords=chords;const auto oldShown=shown;
    const bool oldGas=nearGas,oldPickup=nearPickup;
    opened=false;ownsHold=false;phoneRequested=false;shown=Tool::None;nearGas=nearPickup=false;
    state=State::Available;unit=&patrolAudio::callsigns[0];targetMask=0;noticeUntil=0;notice.clear();
    keys[FieldAction]=VK_NUMPAD0;keys[Freeze]=keys[Cuff]=0;chords[FieldAction]=0;
    for(RECT screen:{RECT{0,0,1920,1080},RECT{0,0,1280,720},RECT{0,0,3440,1440}}){
        testClient=screen;
        // Traffic: one card, mint rule, seal, real key, no old pink stripe or purple rows.
        displayedField={patrol::Action::TrafficStop,{14,1},{31,1},L"Pull over vehicle ahead",1};
        {
            const auto& cmds=paintCards("traffic");
            require(cardTexts(cmds,L"KLPD  /  TRAFFIC  /  17B3")==1 && cardTexts(cmds,L"Pull over vehicle ahead")==1);
            require(cardTexts(cmds,L"Num 0")==1 && !cardTextContains(cmds,L"Num 0   "));
            require(cardRects(cmds,fieldCards::cardNavy)==1 && cardRects(cmds,fieldCards::accentTraffic)==1 && cardRects(cmds,fieldCards::cardIvory)==1);
            require(cardRects(cmds,0xff77baff)==0 && cardRects(cmds,0x211a2bf0)==0);
            require(std::count_if(cmds.begin(),cmds.end(),[](const CardCommand& c){return !strcmp(c.kind,"badge");})==1);
            const auto* title=cardText(cmds,L"Pull over vehicle ahead");
            require(title && std::abs(title->y-(650.f+31.f)/1080.f)<.002f && title->font==1);
            requireCardBounds(cmds);
        }
        // Tow with the transient reply underneath it, amber rule.
        displayedField={patrol::Action::Tow,{},{32,1},L"Dispatch tow for marked vehicle",1};
        notice=L"Tow truck en route.";noticeUntil=GetTickCount64()+60000;
        {
            const auto& cmds=paintCards("tow-reply");
            require(cardTexts(cmds,L"KLPD  /  TOW SERVICE  /  17B3")==1 && cardTexts(cmds,L"Request tow truck")==1);
            require(!cardTextContains(cmds,L"Dispatch tow") && displayedField.label==std::wstring_view(L"Dispatch tow for marked vehicle"));
            const auto* towTitle=cardText(cmds,L"Request tow truck");
            require(std::abs(towTitle->scale-18.5f/(1080.f*.06f))<1e-5f && std::abs(towTitle->y-(650.f+31.f)/1080.f)<.002f);
            require(cardTexts(cmds,L"Tow truck en route.")==1 && cardRects(cmds,fieldCards::accentTow)==2);
            require(cardText(cmds,L"Tow truck en route.")->y>cardText(cmds,L"Num 0")->y);
            requireCardBounds(cmds);
        }
        // Remapped field key, custody pair, no callsign: no stale key or placeholder unit.
        noticeUntil=0;unit=nullptr;keys[FieldAction]=VK_NUMPAD7;targetMask=patrol::BookPrompt;
        displayedField={patrol::Action::TrafficStop,{14,1},{31,1},L"Pull over vehicle ahead",1};
        {
            const auto& cmds=paintCards("remapped");
            require(cardTexts(cmds,L"Num 7")==1 && !cardTextContains(cmds,L"Num 0"));
            require(cardTexts(cmds,L"KLPD  /  TRAFFIC")==1 && cardTexts(cmds,L"KLPD  /  CUSTODY")==1);
            require(cardTexts(cmds,L"Book at jail intake")==1 && cardTexts(cmds,L"D-pad Left")==1);
            require(cardText(cmds,L"Book at jail intake")->y<cardText(cmds,L"Pull over vehicle ahead")->y);
            require(cardRects(cmds,fieldCards::cardNavy)==2);
            requireCardBounds(cmds);
        }
        keys[FieldAction]=0;
        {
            // Unbound field action: no invented key, no card.
            const auto& cmds=paintCards("unbound");
            require(!cardTextContains(cmds,L"Pull over vehicle ahead") && cardTexts(cmds,L"Book at jail intake")==1);
        }
        // Generic dispatch, top left: multiline text kept whole; "Arrow Gas | ..." moves to the header.
        keys[FieldAction]=VK_NUMPAD0;targetMask=0;displayedField={};unit=&patrolAudio::callsigns[1];
        notice=L"Backup requested. One patrol unit is en route to your position; hold the scene until they arrive.";
        noticeUntil=GetTickCount64()+60000;
        {
            const auto& cmds=paintCards("dispatch");
            require(cardTexts(cmds,L"KLPD  /  DISPATCH  /  17D2")==1 && cardRects(cmds,fieldCards::accentDispatch)==1);
            std::wstring joined;size_t lines=0;
            for(const auto& c:cmds) if(!strcmp(c.kind,"text") && c.font==0 && c.scale>0 && c.value!=L"KLPD  /  DISPATCH  /  17D2" &&
                std::abs(c.scale-1.3f*16.f/(1080.f*.06f))<1e-4f){joined+=(joined.empty()?L"":L" ")+c.value;++lines;}
            require(lines>=2 && joined==notice);
            // Above the status strip and minimap, on the left, growing upward.
            for(const auto& c:cmds) if(!strcmp(c.kind,"rect") && c.rgba==fieldCards::cardNavy)
                require(std::abs(c.x-.024f)<1e-4f && std::abs(c.y+c.h-673.f/1080.f)<1e-4f && c.h>1.3f*72.f/1080.f);
            requireCardBounds(cmds);
        }
        notice=L"Arrow Gas | Vehicle repaired and refueled.";
        {
            const auto& cmds=paintCards("dispatch-gas");
            require(cardTexts(cmds,L"KLPD  /  ARROW GAS  /  17D2")==1 && cardTexts(cmds,L"Vehicle repaired and refueled.")==1);
            require(!cardTextContains(cmds,L"Arrow Gas |"));
        }
        // Search results stay long enough to read, and a passive plate scan does not replace them.
        inform(L"Vehicle search: Cabin: Phone.");
        require(noticeUntil>=GetTickCount64()+5500);
        inform(L"Plate scanner / AB12CD");require(notice.find(L"Cabin: Phone")!=std::wstring::npos);
        noticeUntil=GetTickCount64()+60000;searchReadUntil=0;
        // Feedback during a call offer: the card still shows how to answer, and the feedback.
        state=State::Offer;notice=L"Dispatch | Y Accept / N Decline | Test";
        inform(L"Wheel target changed. Open the wheel again.");
        {
            const auto& cmds=paintCards("offer-reply");
            std::wstring joined;
            for(const auto& c:cmds) if(!strcmp(c.kind,"text")) joined+=c.value+L" ";
            require(joined.find(L"Y Accept / N Decline")!=std::wstring::npos);
            require(joined.find(L"Wheel target changed. Open the wheel again.")!=std::wstring::npos);
            requireCardBounds(cmds);
        }
        state=State::Available;offerSideUntil=0;
        unit=&patrolAudio::callsigns[0];noticeUntil=0;notice.clear();
    }
    testClient=oldClient;opened=oldOpened;ownsHold=oldHold;phoneRequested=oldPhone;state=oldState;unit=oldUnit;
    displayedField=oldField;targetMask=oldMask;notice=oldNotice;noticeUntil=oldUntil;keys=oldKeys;chords=oldChords;shown=oldShown;
    nearGas=oldGas;nearPickup=oldPickup;
    if(cardPreview){fclose(cardPreview);cardPreview=nullptr;puts("Card preview written to card-preview.tsv.");}
    puts("KLPD field cards: traffic, tow with reply, remapped and custody, unbound, dispatch and Arrow Gas notices at 1080p, 720p and ultrawide.");
}
