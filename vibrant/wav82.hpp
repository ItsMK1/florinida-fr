#pragma once
// Bounded RIFF PCM parser. No unaligned integer reads, no external codec.
constexpr unsigned maxWav82=1024*1024,outputRate82=48000,maxSamples82=outputRate82*12;
struct Wav82 {const unsigned char* pcm;unsigned samples,rate;};
inline unsigned u16wav82(const unsigned char* p){return p[0]|(unsigned(p[1])<<8);}
inline unsigned u32wav82(const unsigned char* p){return u16wav82(p)|(u16wav82(p+2)<<16);}
inline bool tag82(const unsigned char* p,const char* s){return p[0]==s[0]&&p[1]==s[1]&&p[2]==s[2]&&p[3]==s[3];}
inline Wav82 parseWav82(const unsigned char* p,unsigned n){
 if(!p||n<12||n>maxWav82||!tag82(p,"RIFF")||!tag82(p+8,"WAVE"))return {};
 unsigned riff=u32wav82(p+4);if(riff<4||riff>n-8)return {};n=riff+8;
 unsigned rate=0;const unsigned char* pcm=nullptr;unsigned samples=0;
 for(unsigned i=12;i+8<=n;){
  unsigned size=u32wav82(p+i+4);const unsigned char* q=p+i+8;
  if(size>n-i-8||((size&1)&&size==n-i-8))return {};
  if(tag82(p+i,"fmt ")){
   if(rate||size<16||u16wav82(q)!=1||u16wav82(q+2)!=1||u16wav82(q+12)!=2||u16wav82(q+14)!=16)return {};
   rate=u32wav82(q+4);if(rate<8000||rate>48000||u32wav82(q+8)!=rate*2)return {};
  }else if(tag82(p+i,"data")){
   if(pcm||!size||(size&1))return {};pcm=q;samples=size/2;
  }
  i+=8+size+(size&1);
 }
 if(!pcm||!rate||samples<2||samples>rate*12)return {};
 return {pcm,samples,rate};
}
inline int pcm82(const Wav82& w,unsigned i){unsigned u=u16wav82(w.pcm+2*i);return u>=32768?int(u)-65536:int(u);}
inline unsigned convertedSize82(const Wav82& w){return w.pcm&&w.rate?(unsigned)(((unsigned long long)w.samples*outputRate82+w.rate/2)/w.rate):0;}
inline bool convertWav82(const Wav82& w,short* out,unsigned capacity,unsigned volume){
 unsigned n=convertedSize82(w);if(!out||!n||n>capacity||n>maxSamples82||volume>100)return false;
 for(unsigned i=0;i<n;++i){
  unsigned long long pos=(unsigned long long)i*w.rate;
  unsigned a=(unsigned)(pos/outputRate82)%w.samples,b=(a+1)%w.samples,frac=(unsigned)(pos%outputRate82);
  long long v=(long long)pcm82(w,a)*(outputRate82-frac)+(long long)pcm82(w,b)*frac;
  out[i]=(short)(v*volume/(outputRate82*100));
 }
 return true;
}

// Offline stereo early reflections. Circular taps preserve the original loop
// duration; damped reflections are mixed with bounded gain. No tick-time DSP.
inline int reflect84(const short* dry,unsigned n,unsigned i,unsigned delay){
 unsigned j=(i+n-delay%n)%n;
 unsigned a=(j+n-1)%n,b=(j+n-(3%n))%n;
 return (int(dry[j])*2+int(dry[a])+int(dry[b]))/4;
}
inline bool stereoDepth84(const short* dry,unsigned n,short* out,unsigned capacity,unsigned mix){
 if(!dry||!out||n<2||n>maxSamples82||capacity<n*2||mix>100)return false;
 constexpr unsigned l[]={911,1733,2797,4271,5927,7589};
 constexpr unsigned r[]={1193,2089,3163,4637,6317,8111};
 constexpr unsigned gains[]={28,23,18,14,10,7};
 for(unsigned i=0;i<n;++i){
  int dl=dry[i],left=0,right=0;
  if(mix)for(unsigned j=0;j<6;++j){left+=reflect84(dry,n,i,l[j])*int(gains[j]);right+=reflect84(dry,n,i,r[j])*int(gains[j]);}
  out[i*2]=(short)((dl*int(100-mix)*100+left*int(mix))/10000);
  out[i*2+1]=(short)((dl*int(100-mix)*100+right*int(mix))/10000);
 }
 return true;
}
