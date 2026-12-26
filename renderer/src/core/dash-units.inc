// 0.8.2 dash units (api.h FlorinidaDashUnits): a STALKER DSR 2X style radar and, above it, a plate reader in the
// same case. Radar geometry is in the units of the reference photo (650 x 200), so parts sit where the photo has them.
namespace dash {
const ImU32 kAmber=IM_COL32(255,150,38,255),kRed=IM_COL32(255,48,44,255),kGreen=IM_COL32(74,226,72,255),kInk=IM_COL32(236,238,240,255);
constexpr float kLeft=18,kTop=8,kWide=620,kRadarHigh=185,kReaderHigh=132;
struct Face {
    ImDrawList* dl; ImFont* font; float x,y,s; // screen position of the case's corner, pixels per unit
    ImVec2 at(float u,float v) const { return {x+(u-kLeft)*s,y+(v-kTop)*s}; }
    void box(float l,float t,float r,float b,ImU32 c,float round=0) const { dl->AddRectFilled(at(l,t),at(r,b),c,round*s); }
    static ImU32 dim(ImU32 c) { return (c&0x00FFFFFFu)|0x06000000u; }
    void bar(ImVec2 a,ImVec2 b,float width,ImU32 c) const { // a segment with pointed ends
        const float dx=b.x-a.x,dy=b.y-a.y,len=sqrtf(dx*dx+dy*dy),h=width*.5f;
        if(!(len>0))return;
        const float ux=dx/len*h,uy=dy/len*h;
        const ImVec2 p[]{a,{a.x+ux-uy,a.y+uy+ux},{b.x-ux-uy,b.y-uy+ux},b,{b.x-ux+uy,b.y-uy-ux},{a.x+ux+uy,a.y+uy-ux}};
        dl->AddConvexPolyFilled(p,6,c);
    }
    // Three seven-segment digits in a box; no value leaves only the unlit segments.
    void number(float l,float t,float high,int value,ImU32 c) const {
        constexpr unsigned masks[]{63,6,91,79,102,109,125,7,127,111};
        constexpr float ends[7][4]{{0,0,1,0},{1,0,1,.5f},{1,.5f,1,1},{0,1,1,1},{0,.5f,0,1},{0,0,0,.5f},{0,.5f,1,.5f}};
        const float w=high*.42f,step=w+high*.17f,lean=high*.09f;
        int n=std::clamp(value,0,999);
        for(int i=2;i>=0;--i,n/=10) {
            const unsigned lit=value<0||(i<2&&!n)?0u:masks[n%10];
            for(int k=0;k<7;++k) {
                const auto* e=ends[k];
                auto p=[&](float u,float v){return at(l+i*step+u*w+(1-v)*lean,t+v*high);};
                bar(p(e[0],e[1]),p(e[2],e[3]),high*.135f*s,lit>>k&1?c:dim(c));
            }
        }
    }
    // Starburst letters, as on the unit's display.
    void word(const char* text,float l,float t,float high,ImU32 c,float pitch=0) const {
        constexpr unsigned short letters[]{0x0F7,0x128F,0x039,0x120F,0x0F9,0x071,0x0BD,0x0F6,0x1209,0x01E,0x2470,0x038,0x536,0x2136,
            0x03F,0x0F3,0x203F,0x20F3,0x0ED,0x1201,0x03E,0xC30,0x2836,0x2D00,0x1500,0xC09};
        constexpr unsigned short digits[]{0x03F,0x006,0x0DB,0x08F,0x0E6,0x0ED,0x0FD,0x007,0x0FF,0x0EF};
        constexpr float ends[14][4]{{0,0,1,0},{1,0,1,.5f},{1,.5f,1,1},{0,1,1,1},{0,.5f,0,1},{0,0,0,.5f},{0,.5f,.5f,.5f},{.5f,.5f,1,.5f},
            {.08f,.08f,.45f,.45f},{.5f,0,.5f,.5f},{.92f,.08f,.55f,.45f},{.08f,.92f,.45f,.55f},{.5f,.5f,.5f,1},{.92f,.92f,.55f,.55f}};
        const float w=high*.5f;
        if(!(pitch>0))pitch=high*.76f;
        for(;*text;++text,l+=pitch) {
            const char ch=*text;
            const unsigned lit=ch>='A'&&ch<='Z'?letters[ch-'A']:ch>='0'&&ch<='9'?digits[ch-'0']:ch=='-'?0xC0u:0u;
            for(int k=0;k<14;++k)if(lit>>k&1)
                bar(at(l+ends[k][0]*w,t+ends[k][1]*high),at(l+ends[k][2]*w,t+ends[k][3]*high),(std::max)(1.2f,high*.12f*s),c);
        }
    }
    void print(const char* text,float l,float t,float size,ImU32 c,float lean=0) const {
        const int first=dl->VtxBuffer.Size;
        const auto p=at(l,t);
        dl->AddText(font,size*s,p,c,text);
        for(int i=first;lean>0&&i<dl->VtxBuffer.Size;++i)dl->VtxBuffer[i].pos.x+=(p.y+size*s-dl->VtxBuffer[i].pos.y)*lean;
    }
    void arrow(float u,float v,bool up,ImU32 c) const {
        const float d=up?-5.f:5.f;
        if(up)dl->AddTriangleFilled(at(u-5,v-d),at(u,v+d),at(u+5,v-d),c);
        else dl->AddTriangleFilled(at(u-5,v-d),at(u+5,v-d),at(u,v+d),c);
    }
    // Ribbed housing, screws of the bezel and the black window.
    void housing(float high) const {
        const float b=kTop+high;
        for(float v=kTop+14;v<b-20;v+=24) { // grips on both ends
            box(kLeft,v,kLeft+12,v+14,IM_COL32(58,60,70,255),4);box(kLeft+kWide-12,v,kLeft+kWide,v+14,IM_COL32(58,60,70,255),4);
        }
        box(kLeft+4,kTop,kLeft+kWide-4,b,IM_COL32(38,39,47,255),15);
        dl->AddRect(at(kLeft+5,kTop+1),at(kLeft+kWide-5,b-1),IM_COL32(92,95,108,255),14*s,(std::max)(1.f,1.6f*s));
        for(float u=kLeft+40;u<kLeft+kWide-60;u+=62)box(u,b-6,u+44,b-2,IM_COL32(20,21,26,255),2);
        box(kLeft+15,kTop+8,kLeft+kWide-15,b-11,IM_COL32(4,4,6,255),8);
        dl->AddRect(at(kLeft+15,kTop+8),at(kLeft+kWide-15,b-11),IM_COL32(70,72,82,255),8*s,1.f);
    }
    void sensor(float t,float b) const { // the red window of the remote control's receiver
        box(63,t,88,b,IM_COL32(150,14,16,255),2);box(65,t+2,86,t+(b-t)*.45f,IM_COL32(196,26,26,255),2);
        dl->AddCircleFilled(at(72,b-8),4*s,IM_COL32(38,4,6,255));
    }
};
void Draw(ImDrawList* dl,ImFont* font,const draw::Units& u,float W,float H) {
    const float s=u.w*W/kWide;
    if(!(s>0))return;
    const Face radar{dl,font,u.x*W,u.y*H,s};
    radar.housing(kRadarHigh);radar.sensor(71,129);
    radar.print("STALKER",455,31,19,kInk,.22f);radar.print("DSR 2X",546,33,16,kInk);
    for(int i=0;i<2;++i) {
        const float t=i?113.f:47.f;
        const bool seen=u.target[i]>=0,held=u.locked>=0&&u.lockedRow==i;
        const auto wave=seen?kRed:Face::dim(kRed);
        for(int k=0;k<3;++k)dl->AddCircle(radar.at(140,t+12),(2.5f+k*2.7f)*s,wave,0,(std::max)(1.f,1.4f*s));
        radar.word(i?"REAR":"FRONT",i?112.f:103.f,t+25,14,kInk);
        radar.number(168,t+2,44,u.target[i],kAmber);
        radar.arrow(255,t+10,true,u.closing[i]>0?kAmber:Face::dim(kAmber));radar.arrow(255,t+34,false,u.closing[i]<0?kAmber:Face::dim(kAmber));
        radar.print("LOCK",279,t,16,held?kRed:Face::dim(kRed));
        radar.word(i?"REAR":"FRONT",i?272.f:266.f,t+25,14,held?kInk:Face::dim(kInk));
        radar.number(326,t+2,44,held?u.locked:-1,kRed);
        radar.arrow(413,t+10,true,held&&u.lockedClosing>0?kRed:Face::dim(kRed));radar.arrow(413,t+34,false,held&&u.lockedClosing<0?kRed:Face::dim(kRed));
    }
    radar.word("TARGET",188,97,12,kInk);radar.word("FORK",272,97,12,Face::dim(kInk));radar.word("FAST",336,97,12,kInk);
    if(u.limit>0)radar.word(("LIMIT "+std::to_string(u.limit)).c_str(),440,59,13,kRed);
    radar.number(442,81,44,u.patrol,kGreen);
    dl->AddCircle(radar.at(433,137),3.5f*s,kInk,0,(std::max)(1.f,1.5f*s));radar.word("PATROL",449,132,13,kInk);
    dl->AddCircleFilled(radar.at(571,101),17*s,IM_COL32(52,176,66,255));dl->AddCircle(radar.at(571,101),17*s,IM_COL32(160,240,160,255),0,1.5f*s);
    dl->PathArcTo(radar.at(571,102),8*s,-1.0f,4.14f);dl->PathStroke(kInk,2.2f*s);dl->AddLine(radar.at(571,91),radar.at(571,101),kInk,2.2f*s);

    const Face reader{dl,font,u.x*W,u.readerY*H,s};
    reader.housing(kReaderHigh);reader.sensor(38,102);
    reader.print("STALKER",455,24,19,kInk,.22f);reader.print("ALPR",546,26,16,kInk);
    for(int i=0;i<2;++i) {
        const float t=i?80.f:32.f;
        reader.word(i?"REAR":"FRONT",i?112.f:103.f,t+9,14,kInk);
        reader.word(u.plate[i].c_str(),170,t,30,kAmber,24.5f);
    }
    const bool held=u.locked>=0;
    reader.print("LOCK",392,57,16,held?kRed:Face::dim(kRed));
    reader.word(held?u.lockedPlate.c_str():"",392,80,30,kRed,24.5f);
}
}  // namespace dash
