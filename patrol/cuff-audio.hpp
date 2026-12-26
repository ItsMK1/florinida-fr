#pragma once
#include "../patrol-audio.hpp"
#include "../patrol.hpp"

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
// The ticket printer, made here: a motor in line-sized steps with paper hiss over it, then the tear.
inline constexpr unsigned printLines=40,printLineMs=75;
inline std::vector<short> printerSamples(unsigned level) {
    constexpr size_t line=16*printLineMs,feed=line*printLines,tear=4000;
    std::vector<short> samples(feed+tear);
    std::minstd_rand random{7};
    float low=0;
    for(size_t i=0;i<samples.size();++i) {
        const float noise=float(random()%2001)/1000.f-1.f,turn=6.2831853f*float(i%16000)/16000.f;
        low+=.35f*(noise-low);
        const float value=i<feed?(std::sin(920*turn)*.18f+std::sin(1840*turn)*.08f+(noise-low)*.28f)*(i%line<line*7/10?1.f:.15f):
            (noise-low)*.8f*(1.f-float(i-feed)/tear);
        samples[i]=short(value*9000.f*float((std::min)(100u,level))/100.f);
    }
    return samples;
}
// The breath tester: breath over a steady tone while blowing, then two beeps with the reading.
inline std::vector<short> blowSamples(unsigned level) {
    constexpr size_t breath=16*patrol::breathBlowMs,beep=1600;
    std::vector<short> samples(breath+3*beep);
    std::minstd_rand random{11};
    float low=0,lower=0;
    for(size_t i=0;i<samples.size();++i) {
        const float noise=float(random()%2001)/1000.f-1.f,turn=6.2831853f*float(i%16000)/16000.f;
        low+=.45f*(noise-low);lower+=.06f*(low-lower);
        const float edge=(std::min)(1.f,(std::min)(float(i),float(breath-(std::min)(i,breath)))/4800.f);
        const float value=i<breath?(low-lower)*.55f*edge+std::sin(1000*turn)*.10f*(edge>=1.f):
            (i-breath)/beep==1?0.f:std::sin(2400*turn)*.5f;
        samples[i]=short(value*9000.f*float((std::min)(100u,level))/100.f);
    }
    return samples;
}
// The body camera: two short beeps when it starts, one when it stops.
inline std::vector<short> beepSamples(unsigned count,unsigned level) {
    constexpr size_t beep=1600;
    std::vector<short> samples(2*beep*count);
    for(size_t i=0;i<samples.size();++i)
        if(i/beep%2==0)samples[i]=short(std::sin(6.2831853f*2000.f*float(i%beep)/16000.f)*4500.f*float((std::min)(100u,level))/100.f);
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
    void play(bool opening){start(cuffSamples(module,opening,volume));}
    void print(){start(printerSamples(volume));}
    void blow(){start(blowSamples(volume));}
    void beep(unsigned count){start(beepSamples(count,volume));}
    void start(std::vector<short> next){
        finish(true);
        if(device || !volume)return;
        samples=std::move(next);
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

