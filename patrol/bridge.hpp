#pragma once
#include <windows.h>
#include "types.h"
#include <cstring>
#include <type_traits>

namespace vh {
struct Missing { uint64_t id; };
struct Runtime {
    void (*registerScript)(HMODULE,void (*)());
    void (*wait)(DWORD);
    BOOL (*exists)(uint64_t);
    void (*begin)(uint64_t);
    void (*push)(uint64_t);
    uint64_t* (*call)();
    BOOL (*spawn)(uint64_t,Vector3,float,Vehicle*);
    BOOL (*spawnPed)(uint64_t,Vector3,float,Ped*);
    BOOL (*spawnObject)(uint64_t,Vector3,Object*);
    uint32_t (*version)();
};
inline Runtime runtime{};
template<class T> void argument(const T& value) {
    static_assert(sizeof(T)<=16);
    uint64_t cells[2]{};
    std::memcpy(cells,&value,sizeof(T));
    runtime.push(cells[0]);
    if constexpr(sizeof(T)>8) runtime.push(cells[1]);
}
template<class R,class... Args> R invoke(uint64_t id,Args... args) {
    if(!runtime.exists(id)) throw Missing{id};
    runtime.begin(id);
    (argument(args),...);
    auto data=runtime.call();
    if constexpr(!std::is_void_v<R>) {
        R result{};
        if constexpr(std::is_same_v<R,bool>) result=data && (data[0]&255)!=0;
        else if(data) std::memcpy(&result,data,sizeof(result));
        return result;
    }
}
}
