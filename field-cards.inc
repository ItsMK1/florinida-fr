// Closed-menu KLPD field cards (0.7.0 Test #1). Included by hud-menu.inc.
// Layout in 1080p units: y is 1/1080 of the height and x is scaled by sx, so
// 720p, 1080p and ultrawide keep the same proportions and right safe margin.
namespace fieldCards {
constexpr uint32_t cardNavy=0x081d2bed, cardShadow=0x0000005a, cardTitle=0xffffffff, cardBody=0xe6eef3ff,
    cardIvory=0xf4eedcff, cardKeyInk=0x0b1a26ff,
    accentTraffic=0x3ee6c1ff, accentTow=0xf2a93bff, accentDispatch=0x4da3ffff;
constexpr float cardWidth=420, cardHeight=72, cardMargin=32, cardGap=8, cardTop=650;

struct Painter {
    const HudApi& api;
    float sx;
    // Larger cards draw around their own origin: k scales every position and size.
    float k=1,ox=0,oy=0;
    // The seal is Key Lento's own.
    bool sealed() const {return api.badge && agency::selected.load()==agency::keyLento;}
    void rect(float x,float y,float w,float h,uint32_t color) const {api.rect((ox+x*k)*sx,(oy+y*k)/1080.f,w*k*sx,h*k/1080.f,color);}
    void text(const std::wstring& value,float x,float y,float pixels,uint32_t color,int font,int align=0) const {
        api.text(value.c_str(),(ox+x*k)*sx,(oy+y*k)/1080.f,pixels*k/(1080.f*.06f),color,align,font);
    }
    // Shadow, navy panel and accent rule. Returns the text inset after the optional seal.
    float frame(float x,float y,float h,uint32_t accent,bool seal) const {
        rect(x+3,y+4,cardWidth,h,cardShadow);
        rect(x,y,cardWidth,h,cardNavy);
        rect(x,y,3,h,accent);
        if(seal && sealed()){api.badge((ox+(x+14)*k)*sx,(oy+(y+16)*k)/1080.f,40*k*sx,40*k/1080.f);return x+66;}
        return x+16;
    }
    // One action: accent header, white title, ivory keycap with the real binding.
    float action(float x,float y,uint32_t accent,const std::wstring& header,const std::wstring& title,const std::wstring& key) const {
        const float inset=frame(x,y,cardHeight,accent,true);
        float right=x+cardWidth-16;
        if(!key.empty()){
            float keyWidth=22;
            for(const auto c:key) keyWidth+=hudAdvance(c,15)*1.05f;
            keyWidth=std::clamp(keyWidth,56.f,170.f);
            const float keyX=right-keyWidth;
            rect(keyX,y+20,keyWidth,32,cardIvory);
            text(fitLabel(key,keyWidth-12,15),keyX+keyWidth*.5f,y+27,15,cardKeyInk,1,1);
            right=keyX-12;
        }
        text(fitLabel(header,right-inset,12),inset,y+13,12,accent,1);
        // Long labels step down to 14 px before any ellipsis.
        float units=0;
        for(const auto c:title) units+=hudAdvance(c,1.f);
        const float titlePx=units>0?std::clamp((right-inset)/units*.98f,14.f,18.5f):18.5f;
        text(fitLabel(title,right-inset,titlePx),inset,y+31+(18.5f-titlePx)*.5f,titlePx,cardTitle,1);
        return y+cardHeight+cardGap;
    }
    // Multiline notice. With a header it carries the seal; without, it sits under an action card.
    // upward: y is the bottom edge, so longer text grows away from the minimap.
    float notice(float x,float y,uint32_t accent,const std::wstring& header,const std::wstring& body,bool upward=false) const {
        const bool titled=!header.empty();
        const float inset=titled && sealed()?x+66:x+16;
        const auto lines=wrapHud(body,x+cardWidth-16-inset,16,4);
        const float lead=titled?32.f:11.f,h=(std::max)(titled?cardHeight:0.f,lead+22.f*lines.size()+9);
        if(upward)y-=h;
        const float first=y+lead;
        frame(x,y,h,accent,titled);
        if(titled)text(fitLabel(header,x+cardWidth-16-inset,12),inset,y+13,12,accent,1);
        for(size_t i=0;i<lines.size();++i)text(lines[i],inset,first+22.f*i,16,cardBody,0);
        return y+h+cardGap;
    }
};
}
// "KLPD  /  TRAFFIC  /  17B3": the unit code only when a callsign is actually assigned.
static std::wstring cardHeader(const std::wstring& section){
    std::wstring header=agency::current().code+std::wstring(L"  /  ")+section;
    if(unit && state!=State::Off)header+=L"  /  "+std::wstring(unit->label);
    return header;
}
static std::pair<std::wstring,uint32_t> fieldSection(patrol::Action action){
    using A=patrol::Action;
    if(action==A::TrafficStop || action==A::SearchVehicle || action==A::AskID)return {L"TRAFFIC",fieldCards::accentTraffic};
    if(action==A::Tow || action==A::Flatbed || action==A::MarkTowVehicle)return {L"TOW SERVICE",fieldCards::accentTow};
    return {L"DISPATCH",fieldCards::accentDispatch};
}
// "Arrow Gas | Vehicle repaired." becomes header ARROW GAS and the body, so nothing repeats.
static std::pair<std::wstring,std::wstring> splitNotice(const std::wstring& value){
    const auto bar=value.find(L" | ");
    if(bar==std::wstring::npos || bar==0 || bar>24)return {L"DISPATCH",value};
    std::wstring section=value.substr(0,bar);
    for(auto& c:section)c=towupper(c);
    return {section,value.substr(bar+3)};
}
// Bottom-right action stack: up to two context actions, the field action, then the transient reply.
static void paintActionCards(float sx,unsigned actionMask,const patrol::FieldHint* field,const std::wstring* reply){
    const fieldCards::Painter cards{*hud,sx};
    const float x=1.f/sx-fieldCards::cardWidth-fieldCards::cardMargin;
    float top=fieldCards::cardTop;
    uint32_t accent=fieldCards::accentDispatch;
    for(bool primary:{true,false}){
        const auto button=contextButton(actionMask,primary);
        if(!button.label)continue;
        const UINT key=keys[primary?Freeze:Cuff];
        top=cards.action(x,top,accent,cardHeader(L"CUSTODY"),button.label,
            key?keyLabel(key):std::wstring(primary?L"D-pad Left":L"D-pad Right"));
    }
    if(field){
        const auto binding=fieldHotkeyLabel();
        if(!binding.empty()){
            const auto [section,colour]=fieldSection(field->action);
            accent=colour;
            // HUD wording only; the gameplay label stays "Dispatch tow for marked vehicle".
            const std::wstring towOrLabel=field->action==patrol::Action::Tow?L"Request tow truck":field->label;
            top=cards.action(x,top,accent,cardHeader(section),towOrLabel,binding);
        }
    }
    if(reply)cards.notice(x,top,accent,{},*reply);
}
