#include <windows.h>
#include "api.h"
#include "core/log.h"
#include "core/overlay_d3d12.h"
#include <cwchar>
#include <iterator>
#include <string>
#include <type_traits>
#include <utility>
using namespace shvi;
extern "C" __declspec(dllexport) uint64_t FlorinidaPortrait(uint64_t token){
    return overlay::RequestPortrait(token);
}
extern "C" __declspec(dllexport) void FlorinidaBar(float x1,float y1,float x2,float y2,float radius,unsigned level){
    overlay::ProjectBar(x1,y1,x2,y2,radius,level);
}
extern "C" __declspec(dllexport) uint64_t FlorinidaLampMask(unsigned char* pixels,unsigned size){
    return overlay::ReadLampMask(pixels,size);
}
extern "C" __declspec(dllexport) void FlorinidaTablet(float x,float y,float w,float h){
    draw::List().AddArt(draw::Item::Kind::Tablet,x,y,w,h);
}
// 0.8.2: the MDC on a car's laptop. FlorinidaScreen is called by the script with fresh corners each frame (null: none).
extern "C" __declspec(dllexport) void FlorinidaScreen(const float* corners){
    overlay::ProjectScreen(corners);
}
// On the HudApi thread around the items that belong on that screen; w 0 ends the group.
extern "C" __declspec(dllexport) void FlorinidaScreenItems(float x,float y,float w,float h){
    draw::List().AddArt(w>0 && h>0?draw::Item::Kind::ScreenBegin:draw::Item::Kind::ScreenEnd,x,y,w,h);
}
// Icons over places in the world, called by the script each frame with the whole list.
extern "C" __declspec(dllexport) void FlorinidaPoints(const FlorinidaPoint* points,int count){
    overlay::ProjectPoints(points,count);
}
static void text(const wchar_t* value,float x,float y,float scale,uint32_t color,int align,int font) {
    if (!value || !*value) return;
    int count=WideCharToMultiByte(CP_UTF8,0,value,-1,nullptr,0,nullptr,nullptr);
    if (count<=1) return;
    std::string utf8(count,'\0');
    WideCharToMultiByte(CP_UTF8,0,value,-1,utf8.data(),count,nullptr,nullptr);
    draw::List().AddText({utf8.data(),utf8.size()-1},x,y,scale,color,align,font);
}
// Bounded: never reads past the fixed array, even without a terminator.
static std::string utf8(const wchar_t* value,size_t capacity) {
    const size_t n=wcsnlen(value,capacity);
    if(!n) return {};
    const int count=WideCharToMultiByte(CP_UTF8,0,value,int(n),nullptr,0,nullptr,nullptr);
    if(count<=0) return {};
    std::string out(size_t(count),'\0');
    WideCharToMultiByte(CP_UTF8,0,value,int(n),out.data(),count,nullptr,nullptr);
    return out;
}
// 0.8.0 radial wheel (api.h). Copies the payload into an immutable snapshot on the draw list.
extern "C" __declspec(dllexport) int FlorinidaRadial(const FlorinidaRadialPayload* p) {
    if(!p || p->version!=FlorinidaRadialVersion || p->size<sizeof(FlorinidaRadialPayload)) return 0;
    draw::Radial wheel;
    wheel.selected=p->selected>=0 && p->selected<draw::Radial::kSlots?p->selected:-1;
    wheel.controller=(p->flags&FlorinidaRadialController)!=0;
    wheel.context=utf8(p->context,std::size(p->context));
    wheel.title=utf8(p->title,std::size(p->title));
    wheel.target=utf8(p->target,std::size(p->target));
    wheel.footer=utf8(p->footer,std::size(p->footer));
    for(int i=0;i<draw::Radial::kSlots;++i) {
        const auto& in=p->slots[i];
        auto& out=wheel.slots[i];
        out.icon=in.icon<FlorinidaIconCount?in.icon:FlorinidaIconNone;
        out.enabled=(in.flags&FlorinidaRadialEnabled)!=0;
        out.label=utf8(in.label,std::size(in.label));
    }
    draw::List().AddRadial(std::move(wheel));
    return 1;
}
// The radar and plate reader on the dash (api.h).
extern "C" __declspec(dllexport) int FlorinidaDashUnits(const FlorinidaDashPayload* p) {
    if(!p || p->size<sizeof(FlorinidaDashPayload)) return 0;
    draw::Units u;
    u.x=p->x;u.y=p->y;u.w=p->w;u.readerY=p->readerY;
    for(int i=0;i<2;++i){u.target[i]=p->target[i];u.closing[i]=p->closing[i];u.plate[i]=utf8(p->plate[i],std::size(p->plate[i]));}
    u.patrol=p->patrol;u.locked=p->locked;u.lockedRow=p->lockedRow;u.lockedClosing=p->lockedClosing;u.limit=p->limit;
    u.lockedPlate=utf8(p->lockedPlate,std::size(p->lockedPlate));
    draw::List().AddUnits(std::move(u));
    return 1;
}
static_assert(std::is_same<decltype(&FlorinidaDashUnits),FlorinidaDashFn>::value,"GetProcAddress type");
// The yellow mark beside the body camera's text.
extern "C" __declspec(dllexport) void FlorinidaCameraMark(float x,float y,float w,float h){
    draw::List().AddArt(draw::Item::Kind::CameraMark,x,y,w,h);
}
static_assert(std::is_same<decltype(&FlorinidaRadial),FlorinidaRadialFn>::value,"GetProcAddress type");
extern "C" __declspec(dllexport) const HudApi* StartFlorinidaHudV3(const wchar_t* path) {
    log::Init(path);
    if(!overlay::Install(&draw::List())) return nullptr;
    static const HudApi api{
        [](float x,float y,float w,float h,uint32_t c){draw::List().AddRect(x,y,w,h,c);},
        text, []{draw::List().Publish();}, []{draw::List().Clear();},
        [](float x,float y,float w,float h){draw::List().AddArt(draw::Item::Kind::Handset,x,y,w,h);},
        [](float x,float y,float w,float h){draw::List().AddArt(draw::Item::Kind::Badge,x,y,w,h);},
        [](uint64_t token,float x,float y,float w,float h,float cx,float cy,float cw,float ch){
            draw::List().AddPortrait(token,x,y,w,h,cx,cy,cw,ch);
        },
        [](float x,float y,float w,float h){draw::List().AddArt(draw::Item::Kind::LicensePaper,x,y,w,h);}
    };
    return &api;
}
extern "C" __declspec(dllexport) const HudApi* StartFlorinidaHudV2(const wchar_t* path) {
    return StartFlorinidaHudV3(path);
}
