#pragma once
#include <windows.h>
#include <mmsystem.h>
#include <sapi.h>
#include <wrl/client.h>
#include <deque>
#include <optional>
#include <utility>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>
#include "patrol/dispatch-voice.hpp"
#pragma comment(lib,"sapi.lib")
#pragma comment(lib,"ole32.lib")
#pragma comment(lib,"winmm.lib")
#pragma comment(lib,"advapi32.lib")

namespace patrolAudio {
// Enumerate installed desktop and OneCore tokens of one language without copying
// registry entries. Keep civilian playback separate from dispatch fallback.
struct CivilianVoices {
    using Token=Microsoft::WRL::ComPtr<ISpObjectToken>;
    std::vector<Token> groups[3];
    Microsoft::WRL::ComPtr<ISpVoice> speaker;
    bool scanned=false;
    WORD wanted=LANG_ENGLISH;
    void use(WORD primary){if(primary!=wanted){silence();*this={};wanted=primary;}}
    // Any voice of the language, a woman's first: some languages come with only one.
    ISpObjectToken* first(){
        load();
        for(int group:{2,1,0})if(!groups[group].empty())return groups[group].front().Get();
        return nullptr;
    }
    void load(){
        if(scanned)return;
        scanned=true;
        if(FAILED(CoCreateInstance(CLSID_SpVoice,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&speaker))))return;
        for(auto path:{L"SOFTWARE\\Microsoft\\Speech\\Voices\\Tokens",L"SOFTWARE\\Microsoft\\Speech_OneCore\\Voices\\Tokens"}){
            HKEY category=nullptr;
            if(RegOpenKeyExW(HKEY_LOCAL_MACHINE,path,0,KEY_ENUMERATE_SUB_KEYS,&category)!=ERROR_SUCCESS)continue;
            for(DWORD i=0;i<256;++i){
                wchar_t key[256]{}; DWORD length=256;
                const auto result=RegEnumKeyExW(category,i,key,&length,nullptr,nullptr,nullptr,nullptr);
                if(result==ERROR_NO_MORE_ITEMS)break;
                if(result!=ERROR_SUCCESS)continue;
                const auto id=std::wstring(L"HKEY_LOCAL_MACHINE\\")+path+L"\\"+key;
                Token token;
                if(FAILED(CoCreateInstance(CLSID_SpObjectToken,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&token))) ||
                    FAILED(token->SetId(nullptr,id.c_str(),FALSE)))continue;
                Microsoft::WRL::ComPtr<ISpDataKey> attrs;
                if(FAILED(token->OpenKey(L"Attributes",&attrs)))continue;
                wchar_t *language=nullptr,*gender=nullptr;
                attrs->GetStringValue(L"Language",&language);
                attrs->GetStringValue(L"Gender",&gender);
                const bool ours=language && (wcstoul(language,nullptr,16)&1023u)==wanted;
                const int group=gender && !_wcsicmp(gender,L"Male")?1:gender && !_wcsicmp(gender,L"Female")?2:0;
                CoTaskMemFree(language);CoTaskMemFree(gender);
                if(ours)groups[group].push_back(token);
            }
            RegCloseKey(category);
        }
    }
    bool select(int group,unsigned seed){
        load();
        if(!speaker || group<1 || group>2)return false;
        if(wanted!=LANG_ENGLISH && groups[group].empty())group=!groups[3-group].empty()?3-group:0;
        auto& pool=groups[group];
        for(size_t i=0;i<pool.size();++i){
            if(SUCCEEDED(speaker->SetVoice(pool[(seed+i)%pool.size()].Get()))){
                speaker->SetRate(int((seed/7)%3)-1);
                return true;
            }
        }
        return false;
    }
    void silence(){if(speaker)speaker->Speak(nullptr,SPF_ASYNC|SPF_PURGEBEFORESPEAK,nullptr);}
};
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

// 0.6.0 priority alert for urgent calls: three rising tones, clearly unlike the two-tone chime.
inline std::vector<unsigned char> priorityTone(unsigned volume) {
    constexpr unsigned rate=16000,beep=rate*11/100,step=rate*16/100,count=step*3;
    constexpr double pitches[]{880.,1175.,1568.};
    auto wav=wave(count);
    for(unsigned i=0;i<count;++i) {
        const unsigned t=i%step;
        if(t>=beep) continue;
        const double envelope=(std::min)(1.,(std::min)(t,beep-1-t)/96.);
        const double phase=6.283185307179586*pitches[i/step]*t/rate;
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
    bool start(ISpObjectToken* local=nullptr) { // local: a voice for the player's language
        if(FAILED(CoCreateInstance(CLSID_SpVoice,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&speaker))))return false;
        if(local && SUCCEEDED(speaker->SetVoice(local)))return true;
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

// Dispatch traffic for this unit, other units' background chatter, or an audio-only repeat.
enum class Traffic { Dispatch, Chatter, Replay };
class Radio {
    ISpVoice* voice=nullptr;
    CivilianVoices civilian;
    WORD primary=LANG_ENGLISH;
    std::wstring (*translate)(const std::wstring&)=nullptr;
    bool looked=false,local=false; // local: a Windows voice speaks the player's language. Without one everything stays recorded English.
    std::wstring spoken(const std::wstring& line)const{return local && translate?translate(line):line;}
    bool com=false, dispatchVoice=false, dialogueVoice=false, dispatchEnabled=false, tones=false;
    DispatchRenderer renderer;
    DispatchBank bank;
    struct Message {std::wstring text;bool alert;Script script;bool priority=false;Traffic kind=Traffic::Dispatch;};
    std::deque<Message> messages;
    std::optional<Message> lastDispatch;
    std::vector<unsigned char> chime,urgent,buffer;
    // level: civilian speech. dispatchLevel: dispatcher voice, chime and priority tone only.
    unsigned level=0,dispatchLevel=0;
    bool rendering=false,playing=false,rendererReady=false,talking=false;
    void remember(const Message& sent) {
        talking=false; // the last sound is dispatch again
        if(sent.kind==Traffic::Dispatch)lastDispatch=Message{sent.text,false,sent.script,false,Traffic::Replay};
    }
    void tune() {
        chime=tones && dispatchLevel?dispatchTone(dispatchLevel):std::vector<unsigned char>{};
        urgent=tones && dispatchLevel?priorityTone(dispatchLevel):std::vector<unsigned char>{};
        dispatchVoice=dispatchEnabled && dispatchLevel;
    }
    bool ensureSpeech() {
        if(!voice) {
            if(!com) {
                const auto init=CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
                com=SUCCEEDED(init);
                if(FAILED(init) && init!=RPC_E_CHANGED_MODE)return false;
            }
            if(FAILED(CoCreateInstance(CLSID_SpVoice,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&voice))))return false;
            voice->SetVolume(static_cast<USHORT>(level));
        }
        if(!looked){
            looked=true;
            civilian.use(primary);
            local=primary!=LANG_ENGLISH && civilian.first();
            if(!local)civilian.use(LANG_ENGLISH);
            voice->SetVoice(local?civilian.first():nullptr); // the fallback speaks the same language
        }
        if(dispatchVoice && !rendererReady)rendererReady=renderer.start(local?civilian.first():nullptr);
        return true;
    }
    // One SAPI voice serves both channels. Set the channel's level before each line.
    void speakAt(const std::wstring& line,unsigned volume) {
        if(voice)voice->SetVolume(static_cast<USHORT>(volume));
        speak(line);
    }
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
    bool loadVoice(HMODULE module) {return (dispatchEnabled || dialogueVoice) && bank.open(module);}
    // dispatchVolume defaults to volume, the pre-0.6.0 shared level.
    bool start(unsigned volume,bool chimeTones,bool dispatch,bool dialogue,std::optional<unsigned> dispatcherVolume={}) {
        level=(std::min)(volume,100u);
        dispatchLevel=(std::min)(dispatcherVolume.value_or(volume),100u);
        tones=chimeTones;dispatchEnabled=dispatch;
        tune();
        dialogueVoice=dialogue && level;
        if(!dispatchVoice && !dialogueVoice)return true;
        return ensureSpeech();
    }
    // The language of the mod's own text. False when Windows has no voice for it.
    bool speakIn(const wchar_t* code,std::wstring (*translator)(const std::wstring&)) {
        primary=PRIMARYLANGID(LANGIDFROMLCID(LocaleNameToLCID(code,0)));translate=translator;
        renderer.stop();rendering=rendererReady=looked=local=false;
        if(dispatchVoice || dialogueVoice)ensureSpeech();
        return local || primary==LANG_ENGLISH || !(dispatchVoice || dialogueVoice);
    }
    unsigned dispatchVolume() const {return dispatchLevel;}
    // Live change from the settings page. Civilian speech keeps its own level.
    bool setDispatchVolume(unsigned volume) {
        dispatchLevel=(std::min)(volume,100u);
        tune();
        if(!dispatchLevel){messages.clear();renderer.cancel();rendering=false;}
        return !dispatchVoice || ensureSpeech();
    }
    void offer(const std::wstring& line,bool alert=true,Script script={},bool priority=false,Traffic kind=Traffic::Dispatch) {
        if(line.empty() || (!dispatchVoice && (!alert || chime.empty())))return;
        if(!messages.empty() && messages.back().text==line)return;
        if(messages.size()>=5)messages.pop_back();
        messages.push_back({line,alert,std::move(script),priority,kind});
    }
    // Nothing queued, rendering or playing. Background chatter waits for this.
    bool idle() const {return messages.empty() && !rendering && !playing;}
    bool hasReplay() const {return lastDispatch.has_value();}
    // Audio only: queues the last dispatcher message again without a chime or a new log entry.
    bool replay() {
        if(!lastDispatch || !dispatchVoice)return false;
        if(messages.size()>=5)messages.pop_back();
        messages.push_back(*lastDispatch);
        return true;
    }
    void forgetReplay() {lastDispatch.reset();}
    void tick() {
        const auto now=GetTickCount64();
        if(playing) {
            if(!(header.dwFlags&WHDR_DONE))return;
            endPlayback();due=now+180;
        }
        if(messages.empty() || now<due)return;
        if(civilian.speaker && civilian.speaker->WaitUntilDone(0)==S_FALSE)return; // let them finish
        auto& next=messages.front();
        if(next.alert) {
            const auto& tone=next.priority && !urgent.empty()?urgent:chime;
            next.alert=false;
            if(!tone.empty()) {
                buffer=tone;
                if(play())return;
            }
        }
        if(dispatchVoice && !local && !rendering && (!voice || voice->WaitUntilDone(0)!=S_FALSE)
            && bank.render(next.script,dispatchLevel,!chime.empty(),buffer) && play()) {
            remember(next);
            messages.pop_front();
            return;
        }
        if(dispatchVoice && voice) {
            if(!rendering) {
                if(voice->WaitUntilDone(0)==S_FALSE)return;
                rendering=renderer.begin(spoken(next.text));
                renderDeadline=now+8000;
            }
            if(rendering && now>=renderDeadline){renderer.cancel();rendering=false;}
            if(rendering && !renderer.finish(buffer,dispatchLevel,!chime.empty()))return;
            if(!rendering || !play())speakAt(spoken(next.text),dispatchLevel);
            rendering=false;
            remember(next);
        }
        messages.pop_front();
    }
    const char* dialogue(const std::wstring& line,int group=0,unsigned seed=0) {
        if(!dialogueVoice || line.empty())return "muted";
        hush();talking=true;
        if(!local && bank.civilianReply(line,group,seed,level,buffer) && play())return "local recording";
        if(group && civilian.select(group,seed)){
            civilian.speaker->SetVolume(USHORT(level));
            if(SUCCEEDED(civilian.speaker->Speak(spoken(line).c_str(),SPF_ASYNC|SPF_IS_NOT_XML,nullptr)))return local?"Windows voice":"Windows fallback";
        }
        speakAt(spoken(line),level);
        return voice?"default fallback":"unavailable";
    }
    // Stops what is heard now. Queued dispatch messages still follow.
    void hush() {
        civilian.silence();
        renderer.cancel();rendering=talking=false;due=0;
        endPlayback();
        if(voice)voice->Speak(nullptr,SPF_ASYNC|SPF_PURGEBEFORESPEAK,nullptr);
    }
    void endTalk() {if(talking)hush();else civilian.silence();}
    void silence() {messages.clear();hush();}
    void stop() {
        civilian=CivilianVoices{};
        silence();renderer.stop();rendererReady=false;chime.clear();urgent.clear();lastDispatch.reset();
        if(voice){voice->Release();voice=nullptr;}
        if(com){CoUninitialize();com=false;}
    }
};
}
