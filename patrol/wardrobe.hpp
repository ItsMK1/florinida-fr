#pragma once
#include "types.h"
#include <windows.h>
#include <cstring>
#include <vector>

// Series X 1.0.2.1. VISE 0.6.0 outfit collection layout and request ABI.
// Only copy values while on the game's script thread. No engine pointers
// into an outfit survive a script yield. See CREDITS.md and NOTICE.md.
namespace lockerLook {
struct Piece { unsigned item=0,variant=0,category=0,tags[8]{}; };
using Look=std::vector<Piece>;
struct Engine {
    const BYTE* image=nullptr;
    bool failed=false;
    bool modelFailed=false; // the K9's model outfit only: its fault never blocks restoring a story outfit
    static constexpr unsigned request=0x27993d0;
    static bool compatible(const BYTE* base){
        if(!base)return false;
        __try {
            auto pe=reinterpret_cast<const IMAGE_NT_HEADERS64*>(base+reinterpret_cast<const IMAGE_DOS_HEADER*>(base)->e_lfanew);
            constexpr BYTE loader[]={0x41,0x56,0x56,0x57,0x53,0x48,0x81,0xec,0x98,0,0,0,
                0x89,0xce,0x48,0x8d,0x0d,0xd3,0xc6,0x0f,0x05,0x4d,0x89,0xce,0x4c,0x89,0xc7,0x89,0xd3};
            return pe->Signature==IMAGE_NT_SIGNATURE && pe->FileHeader.TimeDateStamp==0x6af783d4 &&
                   pe->OptionalHeader.SizeOfImage==0xb06d000 && !memcmp(base+request,loader,sizeof(loader));
        } __except(EXCEPTION_EXECUTE_HANDLER){return false;}
    }
    bool ready(){
        if(failed)return false;
        if(!image){
            auto base=reinterpret_cast<const BYTE*>(GetModuleHandleW(L"larp-image-b99f876b74d4a77f.dll"));
            if(!compatible(base))return false;
            image=base;
        }
        return true;
    }
    template<class T> static T read(const BYTE* addr){
        T v{};memcpy(&v,addr,sizeof(v));return v;
    }
    // Model outfits use a 12-byte request, distinct from a saved collection.
    // VISE v0.6.0 profiles/1.0.2.1.json model_outfits and core/src/model_outfits.cpp.
    // tests/patrol_runtime.cpp checks these three entries on the same cached image as compatible().
    static constexpr unsigned modelList=0xfb4c70,modelMake=0x27946f0,modelAsk=0x7a0e80;
    // Signatures only, calls nothing. Check compatible() first. A read fault is left to the caller (modelLook records it).
    static bool modelCompatible(const BYTE* base){
        if(!base)return false;
        constexpr BYTE listSig[]={0x56,0x57,0x53,0x48,0x83,0xec,0x20,0x48,0x8b,0x3d,0xc2,0x49,0x8f,0x06};
        constexpr BYTE idSig[]={0x56,0x48,0x83,0xec,0x20,0x48,0x89,0xce,0x48,0xb8,0,0,0,0,0,0,3,0xff};
        constexpr BYTE askSig[]={0x56,0x57,0x48,0x83,0xec,0x78,0x4c,0x89,0xc8,0x4c,0x8b,0x8c,0x24,0xb8,0,0,0};
        return !memcmp(base+modelList,listSig,sizeof listSig) && !memcmp(base+modelMake,idSig,sizeof idSig) &&
               !memcmp(base+modelAsk,askSig,sizeof askSig);
    }
    Entity modelLook(uint64_t model,unsigned outfit){
        if(modelFailed || !ready())return {};
        __try {
            if(!modelCompatible(image))return {};
            const BYTE* list=image+modelList;
            const BYTE* make=image+modelMake;
            const BYTE* ask=image+modelAsk;
            using Lookup=const BYTE*(*)(uint64_t);
            const BYTE* set=reinterpret_cast<Lookup>(list)(model);
            if(!set)return {};
            const auto count=read<unsigned>(set+4);
            const auto entries=read<const BYTE*>(set+8);
            if(!entries || !count || count>4096)return {};
            for(unsigned i=0;i<count;++i)if(read<unsigned>(entries+i*32)==outfit){
                alignas(32) BYTE id[32]{},out[32]{},context[32]{},loaded[32]{},declined[32]{};
                using Make=void*(*)(void*,uint64_t,unsigned);
                using Ask=void(*)(void*,const void*,BYTE,const void*,const void*,const void*);
                reinterpret_cast<Make>(make)(id,model,outfit);
                if(read<unsigned>(id)!=outfit)return {};
                reinterpret_cast<Ask>(ask)(out,id,6,context,loaded,declined);
                if(memcmp(id,out,12))return {};
                return {read<uint64_t>(out),read<unsigned>(out+8)};
            }
        } __except(EXCEPTION_EXECUTE_HANDLER){modelFailed=true;}
        return {};
    }
    static unsigned unpack(const BYTE* pool,unsigned id,Piece* result){
        const auto index=id&65535u,count=read<unsigned>(pool+4);
        if(index>=count || count>4096)return 0;
        const auto row=pool+8+128*index;
        const auto n=read<unsigned>(row+76);
        const auto pairs=read<const BYTE*>(row+80);
        if(!pairs || !n || n>256 || read<unsigned short>(row+120)!=(id>>16) || row[123]!=1)return 0;
        unsigned used=0;
        for(unsigned i=0;i<n;++i){
            const auto item=read<unsigned>(pairs+8*i);
            if(item)result[used++]={item,read<unsigned>(pairs+8*i+4),0};
        }
        return used;
    }
    // The outfit catalog names the slot of each (item, variant) pair.
    // Read only the requested slots, including player identity categories.
    unsigned inspect(unsigned id,Piece* out){
        __try {
            const auto n=unpack(image+0x78a34d0,id,out);
            const auto catalogs=read<const BYTE*>(image+0xab566c0);
            const auto total=read<unsigned>(image+0xab566bc);
            if(!n || !catalogs || total>4)return 0;
            unsigned left=n;
            for(unsigned c=0;c<total && left;++c){
                const auto cat=catalogs+48*c;
                const auto groups=read<const BYTE*>(cat+32),entries=read<const BYTE*>(cat+16);
                const auto blocks=read<unsigned>(cat+24),size=read<unsigned>(cat+12);
                if(cat[40]!=1 || !groups || !entries || blocks>65536 || size>1048576)continue;
                for(unsigned b=0;b<blocks && left;++b){
                    const auto block=groups+208*b;
                    for(unsigned i=0;i<16;++i){
                        if(block[i]>=128)continue;
                        const auto item=read<unsigned>(block+16+12*i),index=read<unsigned>(block+20+12*i);
                        if(index>=size)continue;
                        for(unsigned k=0;k<n;++k)if(!out[k].category && out[k].item==item){
                            const auto entry=entries+88*index;
                            out[k].category=read<unsigned>(entry+24);
                            auto tags=read<const BYTE*>(entry+48);
                            auto count=read<unsigned short>(entry+56);
                            for(unsigned j=0;tags && j<count && j<8;++j)
                                out[k].tags[j]=read<unsigned>(tags+24*j);
                            if(out[k].category)--left;
                        }
                    }
                }
            }
            return n;
        } __except(EXCEPTION_EXECUTE_HANDLER){failed=true;return 0;}
    }
    bool describe(unsigned id,Look& out){
        Piece items[256]{};
        const auto n=ready()?inspect(id,items):0;
        out.assign(items,items+n);
        return n!=0;
    }
    bool load(unsigned id){
        if(!ready())return false;
        __try {
            alignas(32) BYTE callbacks[2][32]{};
            using Request=bool(*)(unsigned,BYTE,const void*,const void*);
            return reinterpret_cast<Request>(image+request)(id,6,callbacks[0],callbacks[1]);
        } __except(EXCEPTION_EXECUTE_HANDLER){failed=true;return false;}
    }
};
}
