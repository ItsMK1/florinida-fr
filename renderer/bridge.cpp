#include <windows.h>
#include "api.h"
#include "core/log.h"
#include "core/overlay_d3d12.h"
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
static void text(const wchar_t* value,float x,float y,float scale,uint32_t color,int align,int font) {
    if (!value || !*value) return;
    int count=WideCharToMultiByte(CP_UTF8,0,value,-1,nullptr,0,nullptr,nullptr);
    if (count<=1) return;
    std::string utf8(count,'\0');
    WideCharToMultiByte(CP_UTF8,0,value,-1,utf8.data(),count,nullptr,nullptr);
    draw::List().AddText({utf8.data(),utf8.size()-1},x,y,scale,color,align,font);
}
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
