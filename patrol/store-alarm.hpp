#pragma once
#include <windows.h>
#include <mmsystem.h>
#include <array>
#include <cmath>
#pragma comment(lib,"winmm.lib")

// Play a short, original two-tone pulse. The script must refresh it while the unit
// is within earshot, so a suspended script cannot leave a looping alarm behind.
class StoreAlarm {
    bool ambulance=false;
    HWAVEOUT device{};
    WAVEHDR header{};
    static constexpr unsigned rate=8000;
    std::array<short,rate/2> samples{};
    ULONGLONG nextPulse=0;
public:
    inline static unsigned volume=70;
    explicit StoreAlarm(bool ambulanceTone=false):ambulance(ambulanceTone) {}
    StoreAlarm(const StoreAlarm&)=delete;
    ~StoreAlarm() { stop(); }
    void stop() {
        if(device) {
            waveOutReset(device);
            waveOutUnprepareHeader(device,&header,sizeof(header));
            waveOutClose(device);
            device={}; header={};
        }
        nextPulse=0;
    }
    void update(float metres,bool active) {
        DWORD windowProcess=0;
        GetWindowThreadProcessId(GetForegroundWindow(),&windowProcess);
        const float radius=ambulance?110.f:70.f;
        if(!volume || !active || !(metres<radius) || windowProcess!=GetCurrentProcessId()) { stop(); return; }
        const auto now=GetTickCount64();
        if(now<nextPulse) return;
        nextPulse=now+(ambulance?500:900);
        if(!device) {
            WAVEFORMATEX format{WAVE_FORMAT_PCM,1,rate,rate*2,2,16,0};
            if(waveOutOpen(&device,WAVE_MAPPER,&format,0,0,CALLBACK_NULL)!=MMSYSERR_NOERROR) {device={}; return;}
            header.lpData=reinterpret_cast<char*>(samples.data());
            header.dwBufferLength=sizeof(samples);
            if(waveOutPrepareHeader(device,&header,sizeof(header))!=MMSYSERR_NOERROR) { stop(); return; }
        }
        if(header.dwFlags&WHDR_INQUEUE) return;
        const double amplitude=60.0*volume*(1.0-metres/radius);
        double phase=0;
        for(unsigned i=0;i<samples.size();++i) {
            if(ambulance){
                const double f=double(i)/samples.size();
                phase+=6.283185307179586*(600.+510.*std::sin(3.14159265359*f))/rate;
                const auto edge=(std::min)(i,static_cast<unsigned>(samples.size()-1-i));
                samples[i]=static_cast<short>(amplitude*(std::min)(1.,edge/80.)*std::sin(phase));
                continue;
            }
            const unsigned within=i%(rate/4);
            const unsigned edge=(std::min)(within,rate/4-1-within);
            const double envelope=(std::min)(1.0,edge/60.0);
            const double freq=i<rate/4?880.0:680.0;
            samples[i]=static_cast<short>(amplitude*envelope*std::sin(6.283185307179586*freq*within/rate));
        }
        waveOutWrite(device,&header,sizeof(header));
    }
};
