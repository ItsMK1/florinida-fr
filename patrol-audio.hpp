#pragma once
#include <windows.h>
#include <mmsystem.h>
#include <sapi.h>
#include <wrl/client.h>
#include <deque>
#include <utility>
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
inline const wchar_t* acknowledgement(const std::wstring& response) {
    return response.rfind(L"EMS dispatched.",0)==0?L"Copy, E M S requested.":nullptr;
}
inline std::wstring phoneticPlate(const std::wstring& plate) {
    static constexpr const wchar_t* letters[]={L"Adam",L"Boy",L"Charles",L"David",L"Edward",L"Frank",L"George",
        L"Henry",L"Ida",L"John",L"King",L"Lincoln",L"Mary",L"Nora",L"Ocean",L"Paul",L"Queen",L"Robert",
        L"Sam",L"Tom",L"Union",L"Victor",L"William",L"X-ray",L"Young",L"Zebra"};
    static constexpr const wchar_t* digits[]={L"zero",L"one",L"two",L"three",L"four",L"five",L"six",L"seven",L"eight",L"nine"};
    std::wstring spoken;
    for(auto c:plate) {
        if(c>=L'a' && c<=L'z')c-=L'a'-L'A';
        if(c==L' ' || c==L'-')continue;
        if(!spoken.empty())spoken+=L", ";
        if(c>=L'A' && c<=L'Z')spoken+=letters[c-L'A'];
        else if(c>=L'0' && c<=L'9')spoken+=digits[c-L'0'];
        else return {};
    }
    return spoken;
}
// Mono, 16-bit, 16 kHz PCM for live playback and offline previews.
inline std::vector<unsigned char> wave(unsigned count) {
    constexpr unsigned rate=16000;
    const unsigned data=count*2;
    std::vector<unsigned char> wav(44+data);
    auto put=[&](unsigned offset,uint32_t value,unsigned bytes) {
        for(unsigned i=0;i<bytes;++i) wav[offset+i]=static_cast<unsigned char>(value>>(8*i));
    };
    memcpy(wav.data(),"RIFF",4);put(4,36+data,4);memcpy(wav.data()+8,"WAVEfmt ",8);
    put(16,16,4);put(20,1,2);put(22,1,2);put(24,rate,4);put(28,rate*2,4);put(32,2,2);put(34,16,2);
    memcpy(wav.data()+36,"data",4);put(40,data,4);
    return wav;
}
inline std::vector<unsigned char> dispatchTone(unsigned volume) {
    constexpr unsigned rate=16000, count=rate*36/100;
    auto wav=wave(count);
    for(unsigned i=0;i<count;++i) {
        const bool second=i>=rate*17/100;
        const unsigned t=second?i-rate*17/100:i, duration=second?rate*17/100:rate*12/100;
        if(t>=duration) continue;
        const double envelope=(std::min)(1.,(std::min)(t,duration-1-t)/128.);
        const double phase=6.283185307179586*(second?1012.:754.)*t/rate;
        const auto value=static_cast<int16_t>(120.*(std::min)(volume,100u)*envelope*std::sin(phase));
        memcpy(wav.data()+44+i*2,&value,2);
    }
    return wav;
}

// Narrow-band voice, soft limiting and a short squelch tail. Only the
// dispatcher goes through this channel. Civilian speech stays untouched.
inline std::vector<unsigned char> radioWave(const int16_t* pcm,unsigned count,unsigned volume,bool tones) {
    constexpr unsigned lead=1600,tail=1120;
    auto wav=wave(lead+count+tail);
    const double gain=(std::min)(volume,100u)/100.;
    double low=0,band=0;
    uint32_t seed=7123;
    for(unsigned i=0;i<lead+count+tail;++i) {
        seed=1664525u*seed+1013904223u;
        const double noise=double(seed>>16)/32768.-1.;
        double value=0;
        if(i<lead) {
            if(tones && i<960)value=5200.*std::sin(6.28318530718*1080.*i/16000.)*(std::min)(1.,(std::min)(i,959-i)/80.);
        } else if(i<lead+count) {
            const double raw=pcm[i-lead];
            low+=.105*(raw-low);
            band+=.68*(raw-low-band);
            value=21000.*std::tanh(band/8600.)+noise*115.;
        } else if(tones)value=noise*2850.*(lead+count+tail-i)/tail;
        const auto sample=static_cast<int16_t>(value*gain);
        memcpy(wav.data()+44+2*i,&sample,2);
    }
    return wav;
}

// SAPI writes asynchronously to a private PCM stream. Poll it from the radio
// timer so a long plate return never waits on the game or input thread.
class DispatchRenderer {
    Microsoft::WRL::ComPtr<ISpVoice> speaker;
    Microsoft::WRL::ComPtr<IStream> memory;
public:
    bool start() {
        if(FAILED(CoCreateInstance(CLSID_SpVoice,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&speaker))))return false;
        Microsoft::WRL::ComPtr<ISpObjectTokenCategory> voices;
        Microsoft::WRL::ComPtr<IEnumSpObjectTokens> choices;
        Microsoft::WRL::ComPtr<ISpObjectToken> token;
        if(SUCCEEDED(CoCreateInstance(CLSID_SpObjectTokenCategory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&voices))) &&
           SUCCEEDED(voices->SetId(SPCAT_VOICES,FALSE)) &&
           SUCCEEDED(voices->EnumTokens(L"Language=409",L"Gender=Female",&choices)) &&
           choices->Next(1,&token,nullptr)==S_OK) speaker->SetVoice(token.Get());
        speaker->SetRate(1);
        return true;
    }
    bool begin(const std::wstring& line) {
        if(!speaker || line.empty())return false;
        Microsoft::WRL::ComPtr<ISpStream> stream;
        WAVEFORMATEX format{WAVE_FORMAT_PCM,1,16000,32000,2,16,0};
        return SUCCEEDED(CreateStreamOnHGlobal(nullptr,TRUE,&memory)) &&
            SUCCEEDED(CoCreateInstance(CLSID_SpStream,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&stream))) &&
            SUCCEEDED(stream->SetBaseStream(memory.Get(),SPDFID_WaveFormatEx,&format)) &&
            SUCCEEDED(speaker->SetOutput(stream.Get(),FALSE)) &&
            SUCCEEDED(speaker->Speak(line.c_str(),SPF_ASYNC|SPF_IS_NOT_XML,nullptr));
    }
    bool finish(std::vector<unsigned char>& wav,unsigned volume,bool tones) {
        if(speaker && speaker->WaitUntilDone(0)==S_FALSE)return false;
        wav.clear();
        STATSTG stat{};
        if(memory && SUCCEEDED(memory->Stat(&stat,STATFLAG_NONAME)) && stat.cbSize.QuadPart>=2 &&
           stat.cbSize.QuadPart<=32000*60 && SUCCEEDED(memory->Seek({},STREAM_SEEK_SET,nullptr))) {
            const auto bytes=stat.cbSize.LowPart;
            std::vector<int16_t> pcm(bytes/2);
            ULONG got=0;
            if(!(bytes%2) && SUCCEEDED(memory->Read(pcm.data(),bytes,&got)) && got==bytes)
                wav=radioWave(pcm.data(),bytes/2,volume,tones);
        }
        memory.Reset();
        return true;
    }
    void cancel() {
        if(speaker && memory)speaker->Speak(nullptr,SPF_ASYNC|SPF_PURGEBEFORESPEAK,nullptr);
        memory.Reset();
    }
    void stop(){cancel();speaker.Reset();}
};

class Radio {
    ISpVoice* voice=nullptr;
    bool com=false, dispatchVoice=false, dialogueVoice=false;
    DispatchRenderer renderer;
    struct Message {std::wstring text;bool alert;};
    std::deque<Message> messages;
    std::vector<unsigned char> chime,buffer;
    unsigned level=0;
    bool rendering=false,playing=false;
    ULONGLONG due=0,renderDeadline=0;
    HWAVEOUT device{};
    WAVEHDR header{};
    void speak(const std::wstring& line) {
        if(voice && !line.empty())voice->Speak(line.c_str(),SPF_ASYNC|SPF_PURGEBEFORESPEAK|SPF_IS_NOT_XML,nullptr);
    }
    void endPlayback() {
        if(!device)return;
        if(playing)waveOutReset(device);
        if(header.dwFlags&WHDR_PREPARED)waveOutUnprepareHeader(device,&header,sizeof(header));
        waveOutClose(device);device={};playing=false;header={};
    }
    bool play() {
        WAVEFORMATEX format{WAVE_FORMAT_PCM,1,16000,32000,2,16,0};
        if(buffer.size()<=44 || waveOutOpen(&device,WAVE_MAPPER,&format,0,0,CALLBACK_NULL)!=MMSYSERR_NOERROR)return false;
        header.lpData=reinterpret_cast<LPSTR>(buffer.data()+44);
        header.dwBufferLength=static_cast<DWORD>(buffer.size()-44);
        playing=waveOutPrepareHeader(device,&header,sizeof(header))==MMSYSERR_NOERROR &&
            waveOutWrite(device,&header,sizeof(header))==MMSYSERR_NOERROR;
        if(!playing)endPlayback();
        return playing;
    }
public:
    bool start(unsigned volume,bool tones,bool dispatch,bool dialogue) {
        level=(std::min)(volume,100u);
        if(level && tones)chime=dispatchTone(level);
        dispatchVoice=dispatch && level;dialogueVoice=dialogue && level;
        if(!dispatchVoice && !dialogueVoice)return true;
        const auto init=CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
        com=SUCCEEDED(init);
        if(FAILED(init) && init!=RPC_E_CHANGED_MODE)return false;
        if(FAILED(CoCreateInstance(CLSID_SpVoice,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&voice))))return false;
        voice->SetVolume(static_cast<USHORT>(level));
        if(dispatchVoice)renderer.start();
        return true;
    }
    void offer(const std::wstring& line,bool alert=true) {
        if(line.empty() || (!dispatchVoice && (!alert || chime.empty())))return;
        if(!messages.empty() && messages.back().text==line)return;
        if(messages.size()>=5)messages.pop_back();
        messages.push_back({line,alert});
    }
    void tick() {
        const auto now=GetTickCount64();
        if(playing) {
            if(!(header.dwFlags&WHDR_DONE))return;
            endPlayback();due=now+180;
        }
        if(messages.empty() || now<due)return;
        auto& next=messages.front();
        if(next.alert && !chime.empty()) {
            next.alert=false;
            buffer=chime;
            if(play())return;
        }
        if(dispatchVoice && voice) {
            if(!rendering) {
                if(voice->WaitUntilDone(0)==S_FALSE)return;
                rendering=renderer.begin(next.text);
                renderDeadline=now+8000;
            }
            if(rendering && now>=renderDeadline){renderer.cancel();rendering=false;}
            if(rendering && !renderer.finish(buffer,level,!chime.empty()))return;
            if(!rendering || !play())speak(next.text);
            rendering=false;
        }
        messages.pop_front();
    }
    void dialogue(const std::wstring& line) {if(dialogueVoice){silence();speak(line);}}
    void silence() {
        messages.clear();renderer.cancel();rendering=false;due=0;
        endPlayback();
        if(voice)voice->Speak(nullptr,SPF_ASYNC|SPF_PURGEBEFORESPEAK,nullptr);
    }
    void stop() {
        silence();renderer.stop();chime.clear();
        if(voice){voice->Release();voice=nullptr;}
        if(com){CoUninitialize();com=false;}
    }
};
}
