#pragma once
#include "../patrol-audio.hpp"

namespace patrolAudio {
// Erdie 22414 handcuff. Two trimmed mono 16 kHz signed PCM samples.
// These play independently of dispatch and dialogue.
inline std::vector<short> cuffSamples(HMODULE module,bool opening,unsigned level) {
    if(!module || !level)return {};
    const auto info=FindResourceW(module,MAKEINTRESOURCEW(opening?556:555),RT_RCDATA);
    if(!info)return {};
    const auto size=SizeofResource(module,info);
    const auto handle=LoadResource(module,info);
    const auto data=handle?LockResource(handle):nullptr;
    if(!data || size<2 || size%2 || size>32000*5)return {};
    std::vector<short> samples(size/2);
    std::memcpy(samples.data(),data,size);
    for(auto& sample:samples)sample=short(sample*int((std::min)(100u,level))/100);
    return samples;
}
struct CuffAudio {
    HMODULE module{};
    HWAVEOUT device{};
    WAVEHDR header{};
    std::vector<short> samples;
    unsigned volume=70;
    void finish(bool force=false){
        if(!device)return;
        if(force)waveOutReset(device);
        if(header.dwFlags&WHDR_PREPARED){
            if(!(header.dwFlags&WHDR_DONE) && !force)return;
            if(waveOutUnprepareHeader(device,&header,sizeof header)!=MMSYSERR_NOERROR)return;
        }
        waveOutClose(device);device={};header={};
    }
    void play(bool opening){
        finish(true);
        if(device || !volume)return;
        samples=cuffSamples(module,opening,volume);
        if(samples.empty())return;
        WAVEFORMATEX format{WAVE_FORMAT_PCM,1,16000,32000,2,16,0};
        if(waveOutOpen(&device,WAVE_MAPPER,&format,0,0,CALLBACK_NULL)!=MMSYSERR_NOERROR){device={};return;}
        header.lpData=reinterpret_cast<LPSTR>(samples.data());
        header.dwBufferLength=DWORD(samples.size()*sizeof(short));
        if(waveOutPrepareHeader(device,&header,sizeof header)!=MMSYSERR_NOERROR ||
           waveOutWrite(device,&header,sizeof header)!=MMSYSERR_NOERROR)finish(true);
    }
};
}

