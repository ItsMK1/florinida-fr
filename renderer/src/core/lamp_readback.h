#pragma once

#include <cstdint>
#include <cstring>

namespace shvi::overlay {

// One direct queue signals these copies in order. Keep the last completed strip
// in CPU memory so a slow GPU never blocks the script or overwrites a live copy.
struct LampReadback {
    static constexpr unsigned capacity=4, bytes=16*4;
    struct Slot {
        std::uint64_t fence,projection,submitted;
    } slots[capacity]{};
    unsigned head=0,count=0;
    unsigned char pixels[bytes]{};
    std::uint64_t timestamp=0;

    void invalidate(){
        timestamp=0;
        // Pending offsets still belong to the GPU until their fences complete.
        for(auto& slot:slots)slot.projection=0;
    }
    unsigned reserve(std::uint64_t fence,std::uint64_t projection,std::uint64_t submitted){
        if(count==capacity)return capacity;
        const unsigned index=(head+count++)%capacity;
        slots[index]={fence,projection,submitted};
        return index;
    }
    template<class Observe>
    void poll(std::uint64_t done,const unsigned char* mapped,unsigned stride,Observe observe){
        if(done==UINT64_MAX){invalidate();return;} // device removed
        while(count && slots[head].fence<=done){
            const auto& slot=slots[head];
            if(slot.projection){
                // An all-zero strip is a completed dark frame, never a miss.
                std::memcpy(pixels,mapped+stride*head,bytes);
                timestamp=slot.projection;
                observe(slot,pixels);
            }
            head=(head+1)%capacity;
            --count;
        }
    }
};

} // namespace shvi::overlay
