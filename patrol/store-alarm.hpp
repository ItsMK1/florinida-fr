#pragma once
#include <windows.h>
#include <mmsystem.h>
#include <array>
#include <cmath>
#include <cstring>
#include <algorithm>
#include <vector>
#include <string>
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

// Test profile only. Read the locally auditioned 0f4ca07f PCM reference in
// place. Queue short stereo buffers so changing direction and stopping are
// responsive, even when a fiber suspends. No game audio in the package.
class BusinessAlarm {
    static constexpr unsigned frames=2400,rate=48000;
    struct Chunk { WAVEHDR header{}; std::array<short,frames*2> data{}; };
    std::array<Chunk,4> queue{};
    HWAVEOUT device{};
    size_t cursor=0,slot=0;
    ULONGLONG retry=0;
    StoreAlarm fallback;
public:
    inline static std::vector<short> recording;
    struct Gain {float left,right;};
    static Gain mix(float metres,float side,unsigned volume){
        if(!std::isfinite(metres)||!std::isfinite(side)||metres>=90.f)return {};
        metres=(std::max)(0.f,metres);
        const float gain=std::clamp(volume*.01f,0.f,1.f)*(1.f-metres/90.f)/(1.f+metres*.055f);
        const float pan=.9f*std::clamp(side,-1.f,1.f);
        return {gain*std::sqrt(.5f-.5f*pan),gain*std::sqrt(.5f+.5f*pan)};
    }
    static bool load(const std::wstring& file){
        recording.clear();
        HANDLE h=CreateFileW(file.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
        if(h==INVALID_HANDLE_VALUE)return false;
        DWORD got=0;
        // Exact RIFF layout of the verified local reference. No general WAV parser.
        constexpr DWORD format[]{0x46464952,216036,0x45564157,0x20746d66,16,0x10001,rate,rate*2,0x100002,0x61746164,216000};
        DWORD header[11]{};
        bool ok=GetFileSize(h,nullptr)==216044 && ReadFile(h,header,sizeof(header),&got,nullptr) &&
            got==sizeof(header) && std::memcmp(header,format,sizeof(format))==0;
        if(ok){
            recording.resize(108000);
            ok=ReadFile(h,recording.data(),216000,&got,nullptr)&&got==216000;
            if(!ok)recording.clear();
        }
        CloseHandle(h);
        return ok;
    }
    BusinessAlarm()=default;
    BusinessAlarm(const BusinessAlarm&)=delete;
    ~BusinessAlarm(){stop();}
    // Render one interleaved block, including a loop boundary inside the block.
    static void render(short* output,size_t count,size_t& offset,Gain gain){
        if(recording.empty()){std::fill_n(output,count*2,short{});offset=0;return;}
        if(offset>=recording.size())offset=0;
        for(size_t i=0;i<count;++i){
            const float sample=static_cast<float>(recording[offset]);
            if(++offset==recording.size())offset=0;
            output[2*i]=static_cast<short>(sample*gain.left);
            output[2*i+1]=static_cast<short>(sample*gain.right);
        }
    }
    void stop(){
        fallback.stop();
        if(device){
            waveOutReset(device);
            for(auto& q:queue)if(q.header.dwFlags&WHDR_PREPARED)waveOutUnprepareHeader(device,&q.header,sizeof(q.header));
            waveOutClose(device);device=nullptr;
        }
        cursor=slot=0;
    }
    void update(float metres,float side,bool active){
        if(recording.empty()){fallback.update(metres,active);return;}
        DWORD windowProcess=0;
        GetWindowThreadProcessId(GetForegroundWindow(),&windowProcess);
        const auto gain=mix(metres,side,StoreAlarm::volume);
        if(!active || !(gain.left+gain.right>0.f) || windowProcess!=GetCurrentProcessId()){stop();return;}
        const auto now=GetTickCount64();
        if(now<retry)return;
        if(!device){
            WAVEFORMATEX format{WAVE_FORMAT_PCM,2,rate,rate*4,4,16,0};
            if(waveOutOpen(&device,WAVE_MAPPER,&format,0,0,CALLBACK_NULL)!=MMSYSERR_NOERROR){device=nullptr;retry=now+3000;return;}
            for(auto& q:queue){
                q.header={};q.header.lpData=reinterpret_cast<char*>(q.data.data());q.header.dwBufferLength=sizeof(q.data);
                if(waveOutPrepareHeader(device,&q.header,sizeof(q.header))!=MMSYSERR_NOERROR){stop();retry=now+3000;return;}
            }
        }
        for(size_t n=0;n<queue.size();++n){
            auto& q=queue[slot];
            if(q.header.dwFlags&WHDR_INQUEUE)break;
            render(q.data.data(),frames,cursor,gain);
            if(waveOutWrite(device,&q.header,sizeof(q.header))!=MMSYSERR_NOERROR){stop();retry=now+3000;return;}
            slot=(slot+1)%queue.size();
        }
    }
};
