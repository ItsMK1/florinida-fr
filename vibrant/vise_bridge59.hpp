#pragma once
// VISE 0.6.0 public ABI 1.7 prefix, independently declared from sdk/include/vise.h.
// Source: https://github.com/letilav0/VISE/blob/v0.6.0/sdk/include/vise.h
// VISE MIT license included in Extras. Windows x64 only.
namespace v59 {
struct View { const char* data; unsigned long long len; };
struct Token { unsigned id,generation; };
struct Native { unsigned size,arg_count,return_count,flags; unsigned long long args[32],returns[4]; };
struct Image { unsigned size,coff_timestamp; unsigned long long base_address,image_size; View build; };
using Tick=void(*)(void*,double); using UI=void(*)(void*);
struct Host {
 unsigned size; unsigned short major,minor; void* ctx;
 void(*log)(void*,int,View);
 int(*register_tick)(void*,Tick,void*,Token*);
 int(*unregister_tick)(void*,Token);
 int(*query_capability)(void*,View,int*);
 int(*register_ui)(void*,View,UI,void*,Token*);
 int(*unregister_ui)(void*,Token);
 int(*invoke_native)(void*,unsigned long long,Native*);
 int(*invoke_interface)(void*,unsigned,unsigned,Native*);
 int(*resolve_native_name)(void*,View,unsigned long long*);
 int(*is_menu_open)(void*,int*);
 int(*target_image)(void*,Image*);
};
struct Info { unsigned size; unsigned short major,minor; View name,version,author; };
static_assert(sizeof(View)==16 && sizeof(Token)==8 && sizeof(Native)==304 && sizeof(Image)==40 && sizeof(Host)==104 && sizeof(Info)==56,"VISE x64 ABI prefix");
static_assert(__builtin_offsetof(Host,invoke_native)==64 && __builtin_offsetof(Host,target_image)==96 && __builtin_offsetof(Native,returns)==272,"VISE ABI offsets");
template<unsigned long long N> constexpr View view(const char(&s)[N]) { return {s,N-1}; }
// The SDK defines Info as an output parameter; the loader may zero-initialize it.
inline bool fill_plugin_info(Info* info){if(!info)return false;*info={sizeof(Info),1,7,view("VIbrant"),view("0.15.5-rp86"),view("Proper")};return true;}
inline bool compatible(const Host* h){return h&&h->size>=sizeof(Host)&&h->major==1&&h->minor>=7&&h->register_tick&&h->unregister_tick&&h->query_capability&&h->invoke_native&&h->target_image;}
inline bool capability(const Host* h,View name){int present=0;return h->query_capability(h->ctx,name,&present)==0&&present==1;}
inline int invoke(const Host* h,unsigned long long hash,Native& n){n.size=sizeof(Native);return h->invoke_native(h->ctx,hash,&n);}
}
