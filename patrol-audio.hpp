#pragma once
#include <windows.h>
#include <mmsystem.h>
#include <sapi.h>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>
#pragma comment(lib,"sapi.lib")
#pragma comment(lib,"ole32.lib")
#pragma comment(lib,"winmm.lib")

namespace patrolAudio {
// A self-contained dispatch chime. The async sound API retains a pointer to the
// image, so the radio thread keeps this buffer alive for the entire session.
inline std::vector<unsigned char> dispatchTone(unsigned volume) {
    constexpr unsigned rate=16000, count=rate*36/100, data=count*2;
    std::vector<unsigned char> wav(44+data);
    auto put=[&](unsigned offset,uint32_t value,unsigned bytes) {
        for(unsigned i=0;i<bytes;++i) wav[offset+i]=static_cast<unsigned char>(value>>(8*i));
    };
    memcpy(wav.data(),"RIFF",4);put(4,36+data,4);memcpy(wav.data()+8,"WAVEfmt ",8);
    put(16,16,4);put(20,1,2);put(22,1,2);put(24,rate,4);put(28,rate*2,4);put(32,2,2);put(34,16,2);
    memcpy(wav.data()+36,"data",4);put(40,data,4);
    for(unsigned i=0;i<count;++i) {
        const bool second=i>=rate*17/100;
        const unsigned t=second?i-rate*17/100:i, duration=second?rate*17/100:rate*12/100;
        if(t>=duration) continue;
        const double envelope=(std::min)(1.,(std::min)(t,duration-1-t)/128.);
        const double phase=6.283185307179586*(second?1012.:754.)*t/rate;
        const auto value=static_cast<int16_t>(120.*(std::min)(volume,100u)*envelope*std::sin(phase));
        put(44+i*2,static_cast<uint16_t>(value),2);
    }
    return wav;
}

class Radio {
    ISpVoice* voice=nullptr;
    bool com=false, dispatchVoice=false, dialogueVoice=false;
    ULONGLONG chimeUntil=0;
    std::vector<unsigned char> chime;
    std::wstring pending;
    ULONGLONG due=0;
    void speak(const std::wstring& line) {
        if(voice && !line.empty()) voice->Speak(line.c_str(),SPF_ASYNC|SPF_PURGEBEFORESPEAK|SPF_IS_NOT_XML,nullptr);
    }
public:
    bool start(unsigned volume,bool tones,bool dispatch,bool dialogue) {
        if(volume && tones) chime=dispatchTone(volume);
        dispatchVoice=dispatch && volume;dialogueVoice=dialogue && volume;
        if(!dispatchVoice && !dialogueVoice) return true;
        const auto init=CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
        com=SUCCEEDED(init);
        if(FAILED(init) && init!=RPC_E_CHANGED_MODE) return false;
        if(FAILED(CoCreateInstance(CLSID_SpVoice,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&voice)))) return false;
        voice->SetVolume(static_cast<USHORT>((std::min)(volume,100u)));
        return true;
    }
    void offer(const std::wstring& line) {
        if(!chime.empty() && PlaySoundW(reinterpret_cast<LPCWSTR>(chime.data()),nullptr,SND_ASYNC|SND_MEMORY|SND_NODEFAULT))
            chimeUntil=GetTickCount64()+400;
        if(dispatchVoice) {pending=line;due=GetTickCount64()+(chime.empty()?0:380);}
    }
    void tick() {
        if(!pending.empty() && GetTickCount64()>=due) {speak(pending);pending.clear();}
    }
    void dialogue(const std::wstring& line) {if(dialogueVoice) {pending.clear();speak(line);}}
    void silence() {
        pending.clear();
        if(voice) voice->Speak(nullptr,SPF_ASYNC|SPF_PURGEBEFORESPEAK,nullptr);
    }
    void stop() {
        silence();
        if(GetTickCount64()<chimeUntil) PlaySoundW(nullptr,nullptr,0);
        if(voice) {voice->Release();voice=nullptr;}
        if(com) {CoUninitialize();com=false;}
    }
};
}
