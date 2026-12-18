#pragma once
// WinMM waveOut: independent from RP80's PlaySound confirmation worker.
// No disk/audio work performed in the VISE tick. All buffers live for process.
#include "wav82.hpp"
struct WaveFormat81 {unsigned short format,channels;DWORD samples,bytes;unsigned short align,bits,extra;};
struct WaveHeader81 {char* data;DWORD length,recorded;u64 user;DWORD flags,loops;WaveHeader81* next;u64 reserved;};
static_assert(sizeof(WaveHeader81)==48 && __builtin_offsetof(WaveHeader81,flags)==24,"WAVEHDR x64");
using WaveOpen81=unsigned(__stdcall*)(PTR*,unsigned,const WaveFormat81*,u64,u64,DWORD);
using WaveHeaderFn81=unsigned(__stdcall*)(PTR,WaveHeader81*,unsigned);
using WaveSimple81=unsigned(__stdcall*)(PTR);
static WaveOpen81 waveOpen81=nullptr;
static WaveHeaderFn81 wavePrepare81=nullptr,waveWrite81=nullptr,waveUnprepare81=nullptr;
static WaveSimple81 waveReset81=nullptr,waveClose81=nullptr;
static PTR sirenEvent81=nullptr;
alignas(8) static volatile long long sirenRequest81=0;
static volatile long sirenPlaying81=0,sirenError81=0,sirenQuit81=0;
static volatile long sirenLoaded82=0,sirenReady82=0;
struct AudioSample82 {short* pcm;unsigned samples;};
static AudioSample82 sirenSamples82[audioCount83+1]{};
static unsigned char wavRaw82[maxWav82];
static void loadSamples82(){
 unsigned mask=0;
 for(unsigned i=1;i<=audioCount83;++i){
  wchar_t path[1024];if(!moduleSibling57(path,i==airhorn83?hornFiles85[hornTone85]:sirenFiles82[i]))continue;
  PTR f=CreateFileW(path,0x80000000,1,nullptr,3,0x80,nullptr);if(f==(PTR)-1)continue;
  DWORD hi=0,got=0,size=GetFileSize(f,&hi);
  bool ok=!hi&&size<=maxWav82&&size>=12&&ReadFile(f,wavRaw82,size,&got,nullptr)&&got==size;
  CloseHandle(f);if(!ok)continue;
  auto wav=parseWav82(wavRaw82,size);unsigned n=convertedSize82(wav);if(!n||n>maxSamples82)continue;
  short* dry=(short*)VirtualAlloc(nullptr,(u64)n*2,0x3000,4);if(!dry)continue;
  short* pcm=(short*)VirtualAlloc(nullptr,(u64)n*4,0x3000,4);
  bool rendered=pcm&&convertWav82(wav,dry,n,i==airhorn83?hornVolume83:sirenVolume81)&&stereoDepth84(dry,n,pcm,n*2,i==airhorn83?reverb84/2:reverb84);
  VirtualFree(dry,0,0x8000);
  if(!rendered){if(pcm)VirtualFree(pcm,0,0x8000);continue;}
  sirenSamples82[i]={pcm,n};mask|=1u<<i;
 }
 _InterlockedExchange(&sirenLoaded82,(long)mask);_InterlockedExchange(&sirenReady82,1);
}
static unsigned sirenSent81=0;
static void requestSiren81(unsigned tone,unsigned now){
 if(!sirenEvent81)return;
 _InterlockedExchange64(&sirenRequest81,(long long)(((u64)now<<32)|tone));
 if(tone!=sirenSent81||(tone&&!_InterlockedCompareExchange(&sirenPlaying81,0,0)&&!_InterlockedCompareExchange(&sirenError81,0,0))){sirenSent81=tone;SetEvent(sirenEvent81);}
}
static unsigned playingSiren81(){return (unsigned)_InterlockedCompareExchange(&sirenPlaying81,0,0);}
static DWORD __stdcall sirenWorker81(PTR event){
 PTR device=nullptr;static WaveHeader81 header{};unsigned playing=0;
 bool prepared=false;
 loadSamples82();
 while(!_InterlockedCompareExchange(&sirenQuit81,0,0)){
  WaitForSingleObject(event,playing?100:0xffffffffUL);
  if(_InterlockedCompareExchange(&sirenQuit81,0,0))break;
  u64 req=(u64)_InterlockedCompareExchange64(&sirenRequest81,0,0);
  unsigned tone=(unsigned)req;
  if(!sirenFresh81((unsigned)GetTickCount64(),(unsigned)(req>>32))||tone>audioCount83||(tone&&!sirenSamples82[tone].pcm))tone=0;
  if(tone==playing)continue;
  // Keep stock muted during an audio-to-audio transition. Failure clears
  // playing on worker exit; a stop request clears it immediately.
  if(!tone)_InterlockedExchange(&sirenPlaying81,0);playing=0;
  if(prepared){
   unsigned err=waveReset81(device);if(!err)err=waveUnprepare81(device,&header,sizeof(header));
   if(err){_InterlockedExchange(&sirenError81,(long)err);break;}
   prepared=false;
  }
  if(!tone)continue;
  if(!device){
   WaveFormat81 fmt{1,2,outputRate82,outputRate82*4,4,16,0};
   unsigned err=waveOpen81(&device,0xffffffffu,&fmt,0,0,0);
   if(err){_InterlockedExchange(&sirenError81,(long)err);break;}
  }
  auto sample=sirenSamples82[tone];
  header={};header.data=(char*)sample.pcm;header.length=sample.samples*4;
  unsigned err=wavePrepare81(device,&header,sizeof(header));
  if(!err){prepared=true;header.flags|=0x0c;header.loops=0xffffffffu;err=waveWrite81(device,&header,sizeof(header));}
  if(err){_InterlockedExchange(&sirenError81,(long)err);break;}
  playing=tone;_InterlockedExchange(&sirenPlaying81,(long)tone);
 }
 _InterlockedExchange(&sirenPlaying81,0);
 if(device){
  waveReset81(device);
  if(prepared)waveUnprepare81(device,&header,sizeof(header));
  waveClose81(device);
 }
 return 0;
}
static void initSiren81(){
 if(!sirenEnabled81||!stages)return;
 PTR m=LoadLibraryExW(L"winmm.dll",nullptr,0x800);
 if(!m){log("RP81 custom sirens unavailable; WinMM load failed");return;}
 waveOpen81=(WaveOpen81)GetProcAddress(m,"waveOutOpen");
 wavePrepare81=(WaveHeaderFn81)GetProcAddress(m,"waveOutPrepareHeader");
 waveWrite81=(WaveHeaderFn81)GetProcAddress(m,"waveOutWrite");
 waveUnprepare81=(WaveHeaderFn81)GetProcAddress(m,"waveOutUnprepareHeader");
 waveReset81=(WaveSimple81)GetProcAddress(m,"waveOutReset");
 waveClose81=(WaveSimple81)GetProcAddress(m,"waveOutClose");
 if(!waveOpen81||!wavePrepare81||!waveWrite81||!waveUnprepare81||!waveReset81||!waveClose81){FreeLibrary(m);log("RP81 waveOut exports unavailable; stock retained");return;}
 sirenEvent81=CreateEventW(nullptr,0,0,nullptr);
 if(!sirenEvent81){FreeLibrary(m);return;}
 PTR t=CreateThread(nullptr,0,&sirenWorker81,sirenEvent81,0,nullptr);
 if(!t){CloseHandle(sirenEvent81);sirenEvent81=nullptr;FreeLibrary(m);return;}
 CloseHandle(t);log("RP85 custom siren worker ready (3 tones + selectable airhorn)");
}
static void shutdownSiren81(){
 if(sirenEvent81){_InterlockedExchange(&sirenQuit81,1);SetEvent(sirenEvent81);}
}
