#pragma once
// Plays the siren box recordings embedded in the DLL as endless loops.
#include "siren-box.hpp"
#include <xaudio2.h>
#include <atomic>
#include <cstring>
#include <mutex>
#pragma comment(lib,"xaudio2.lib")

class SirenAudio {
    // Every channel keeps a ready voice per recording, so switching never waits for the audio thread.
    std::array<std::array<IXAudio2SourceVoice*,sirenBox::clipCount>,sirenBox::channelCount> voices{};
    std::array<int,sirenBox::channelCount> playing{-1,-1,-1};
    std::mutex lock;
    std::atomic<bool> opened{false};
    struct Clip { WAVEFORMATEX format{};const BYTE* data=nullptr;UINT32 bytes=0; };
    static bool read(HMODULE module,int id,Clip& out){
        const auto found=FindResourceW(module,MAKEINTRESOURCEW(id),MAKEINTRESOURCEW(10)); // RT_RCDATA
        const auto loaded=found?LoadResource(module,found):nullptr;
        const auto* d=loaded?static_cast<const BYTE*>(LockResource(loaded)):nullptr;
        const DWORD size=d?SizeofResource(module,found):0;
        if(size<44 || std::memcmp(d,"RIFF",4) || std::memcmp(d+8,"WAVE",4))return false;
        for(DWORD at=12;at<=size-8;){
            DWORD n;std::memcpy(&n,d+at+4,4);
            if(n>size-at-8)return false;
            if(!std::memcmp(d+at,"fmt ",4) && n>=16)std::memcpy(&out.format,d+at+8,16);
            if(!std::memcmp(d+at,"data",4)){out.data=d+at+8;out.bytes=n;}
            at+=8+n+(n&1);
        }
        return out.data && out.bytes && out.format.wFormatTag==WAVE_FORMAT_PCM;
    }
public:
    static constexpr int firstResource=560;
    bool ready() const {return opened;}
    bool open(HMODULE module){
        std::array<Clip,sirenBox::clipCount> clips;
        for(int i=0;i<sirenBox::clipCount;++i)if(!read(module,firstResource+i,clips[size_t(i)]))return false;
        // The mastering voice needs COM. Same mode as the speech that later starts on this thread.
        const HRESULT com=CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
        if(FAILED(com) && com!=RPC_E_CHANGED_MODE)return false;
        IXAudio2* engine=nullptr;IXAudio2MasteringVoice* speakers=nullptr;
        // Both live until the game closes. shortcut: a sound device lost later stays silent until a restart.
        if(FAILED(XAudio2Create(&engine)) || FAILED(engine->CreateMasteringVoice(&speakers)))return false;
        for(auto& channel:voices)for(size_t i=0;i<clips.size();++i){
            XAUDIO2_BUFFER loop{};
            loop.pAudioData=clips[i].data;loop.AudioBytes=clips[i].bytes;loop.LoopCount=XAUDIO2_LOOP_INFINITE;
            if(FAILED(engine->CreateSourceVoice(&channel[i],&clips[i].format)) || FAILED(channel[i]->SubmitSourceBuffer(&loop)))return false;
        }
        opened=true;
        return true;
    }
    void set(unsigned channel,int clip,float volume){
        if(!opened)return;
        std::lock_guard<std::mutex> hold(lock);
        int& now=playing[channel];
        if(now!=clip && now>=0)voices[channel][size_t(now)]->Stop();
        if(clip>=0){
            voices[channel][size_t(clip)]->SetVolume(volume);
            if(now!=clip)voices[channel][size_t(clip)]->Start();
        }
        now=clip;
    }
    void silence(){for(unsigned i=0;i<sirenBox::channelCount;++i)set(i,sirenBox::None,0);}
};
