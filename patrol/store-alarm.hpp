#pragma once
#include <windows.h>
#include <mmsystem.h>
#include <xaudio2.h>
#include <objbase.h>
#pragma comment(lib,"ole32.lib")
#pragma comment(lib,"xaudio2.lib")
#include <array>
#include <atomic>
#include <cmath>
#include <cstring>
#include <algorithm>
#include <vector>
#include <string>
#pragma comment(lib,"winmm.lib")

// The game sounds on while another window is in front; only a minimised one is quiet.
inline bool gameShown(){
    static std::atomic<HWND> game{nullptr};
    DWORD process=0;const HWND front=GetForegroundWindow();
    GetWindowThreadProcessId(front,&process);
    if(process==GetCurrentProcessId())game=front;
    return game.load() && !IsIconic(game);
}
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
        const float radius=ambulance?110.f:70.f;
        if(!volume || !active || !(metres<radius) || !gameShown()) { stop(); return; }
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
// place. Submit one entire mono recording. XAudio2 owns the loop clock,
// so a paused script fiber cannot starve or restart the sound.
class BusinessAlarm {
    static constexpr unsigned rate=48000;
    IXAudio2* engine=nullptr;
    IXAudio2MasteringVoice* output=nullptr;
    IXAudio2SourceVoice* voice=nullptr;
    bool paused=false;
    DWORD comOwner=0;
public:
    HRESULT result=S_OK;
private:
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
    static XAUDIO2_BUFFER loopBuffer(){
        XAUDIO2_BUFFER buffer{};
        buffer.pAudioData=reinterpret_cast<const BYTE*>(recording.data());
        buffer.AudioBytes=static_cast<UINT32>(recording.size()*sizeof(short));
        buffer.PlayLength=buffer.LoopLength=static_cast<UINT32>(recording.size());
        buffer.LoopCount=XAUDIO2_LOOP_INFINITE;
        return buffer;
    }
    void stop(){
        fallback.stop();
        if(voice){voice->DestroyVoice();voice=nullptr;}
        if(output){output->DestroyVoice();output=nullptr;}
        if(engine){engine->Release();engine=nullptr;}
        if(comOwner==GetCurrentThreadId())CoUninitialize();
        comOwner=0;
        paused=false;
    }
    bool play(Gain gain){
        const float matrix[]{gain.left,gain.right};
        if(!voice){
            WAVEFORMATEX format{WAVE_FORMAT_PCM,1,rate,rate*2,2,16,0};
            const auto buffer=loopBuffer();
            if(SUCCEEDED(CoInitializeEx(nullptr,COINIT_MULTITHREADED)))comOwner=GetCurrentThreadId();
            if(recording.empty() || FAILED(result=XAudio2Create(&engine)) ||
               FAILED(result=engine->CreateMasteringVoice(&output,2,rate)) ||
               FAILED(result=engine->CreateSourceVoice(&voice,&format)) ||
               FAILED(result=voice->SubmitSourceBuffer(&buffer))){stop();return false;}
            paused=true;
        }
        if(FAILED(result=voice->SetOutputMatrix(output,1,2,matrix)) || (paused && FAILED(result=voice->Start()))){
            stop();return false;
        }
        paused=false;
        return true;
    }
    UINT64 played()const{
        XAUDIO2_VOICE_STATE state{};
        if(voice)voice->GetState(&state);
        return state.SamplesPlayed;
    }
    void update(float metres,float side,bool active){
        if(recording.empty()){fallback.update(metres,active);return;}
        if(!active){stop();return;}
        const auto gain=mix(metres,side,StoreAlarm::volume);
        if(!(gain.left+gain.right>0.f) || !gameShown()){
            if(voice && !paused){voice->Stop();paused=true;}
            return;
        }
        const auto now=GetTickCount64();
        if(now>=retry && !play(gain))retry=now+3000;
    }
};
