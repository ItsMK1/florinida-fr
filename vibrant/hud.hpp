#pragma once
// Original VIbrant status panel. No game rendering calls or borrowed UI assets.
// Included after the Win32 imports and atomic intrinsics in standalone.cpp.
struct HudRect{long left,top,right,bottom;};
struct HudPoint{long x,y;};
using HudProc=long long(__stdcall*)(PTR,unsigned,u64,long long);
struct HudClass{unsigned style;HudProc proc;int clsExtra,winExtra;PTR instance,icon,cursor,background;const char* menu;const char* name;};
struct HudMessage{PTR hwnd;unsigned message;u64 wp;long long lp;DWORD time;HudPoint pt;DWORD priv;};
struct HudPaint{PTR dc;BOOL erase;HudRect rect;BOOL restore,inc;byte reserved[32];};
static_assert(sizeof(HudClass)==72&&sizeof(HudMessage)==48&&sizeof(HudPaint)==72,"Win64 UI ABI");
IMP unsigned short __stdcall RegisterClassA(const HudClass*);
IMP PTR __stdcall CreateWindowExA(DWORD,const char*,const char*,DWORD,int,int,int,int,PTR,PTR,PTR,PTR);
IMP long long __stdcall DefWindowProcA(PTR,unsigned,u64,long long);
IMP BOOL __stdcall SetLayeredWindowAttributes(PTR,DWORD,byte,DWORD);
IMP BOOL __stdcall ShowWindow(PTR,int);
IMP BOOL __stdcall IsWindowVisible(PTR);
IMP BOOL __stdcall SetWindowPos(PTR,PTR,int,int,int,int,unsigned);
IMP BOOL __stdcall GetClientRect(PTR,HudRect*);
IMP BOOL __stdcall ClientToScreen(PTR,HudPoint*);
IMP BOOL __stdcall PeekMessageA(HudMessage*,PTR,unsigned,unsigned,unsigned);
IMP BOOL __stdcall TranslateMessage(const HudMessage*);
IMP long long __stdcall DispatchMessageA(const HudMessage*);
IMP BOOL __stdcall InvalidateRect(PTR,const HudRect*,BOOL);
IMP PTR __stdcall BeginPaint(PTR,HudPaint*);
IMP BOOL __stdcall EndPaint(PTR,const HudPaint*);
IMP int __stdcall FillRect(PTR,const HudRect*,PTR);
IMP int __stdcall DrawTextA(PTR,const char*,int,HudRect*,unsigned);
IMP PTR __stdcall CreateSolidBrush(DWORD);
IMP BOOL __stdcall DeleteObject(PTR);
IMP PTR __stdcall GetStockObject(int);
IMP PTR __stdcall SelectObject(PTR,PTR);
IMP DWORD __stdcall SetTextColor(PTR,DWORD);
IMP int __stdcall SetBkMode(PTR,int);
IMP BOOL __stdcall RoundRect(PTR,int,int,int,int,int,int);
IMP BOOL __stdcall Ellipse(PTR,int,int,int,int);
IMP PTR __stdcall CreateFontA(int,int,int,int,int,DWORD,DWORD,DWORD,DWORD,DWORD,DWORD,DWORD,DWORD,const char*);
IMP PTR __stdcall CreateCompatibleDC(PTR);
IMP PTR __stdcall CreateCompatibleBitmap(PTR,int,int);
IMP BOOL __stdcall DeleteDC(PTR);
IMP BOOL __stdcall BitBlt(PTR,int,int,int,int,PTR,int,int,DWORD);
#include "hud_visibility.hpp"
#include "hud_position77.hpp"
#include "hud_buttons86.hpp"
extern "C" long long _InterlockedCompareExchange64(volatile long long*,long long,long long);
extern "C" long long _InterlockedExchange64(volatile long long*,long long);
#pragma intrinsic(_InterlockedCompareExchange64,_InterlockedExchange64)
alignas(8) static volatile long long hudSnapshot=0;
static unsigned hudDisplayed=0;
static constexpr int hudW=hudWidth86,hudH=hudHeight86;
static constexpr DWORD hudRgb(unsigned r,unsigned g,unsigned b){return r|(g<<8)|(b<<16);}
static void hudFill(PTR dc,int x,int y,int w,int h,DWORD color){HudRect r{(long)x,(long)y,(long)(x+w),(long)(y+h)};PTR b=CreateSolidBrush(color);if(b){FillRect(dc,&r,b);DeleteObject(b);}}
static void hudText(PTR dc,const char* s,int x,int y,int w,int h,DWORD color,bool center=false){HudRect r{(long)x,(long)y,(long)(x+w),(long)(y+h)};SetTextColor(dc,color);DrawTextA(dc,s,-1,&r,0x20|0x04|0x800|(center?1:0));}
// Paint an original physical-style molded enclosure with recessed switch track,
// tactile rubber keycaps and status LEDs. All drawing stays on the HUD thread.
static void hudShape(PTR dc,int x,int y,int w,int h,DWORD c,int radius,bool circle=false){
 PTR brush=CreateSolidBrush(c);if(!brush)return;PTR oldBrush=SelectObject(dc,brush),oldPen=SelectObject(dc,GetStockObject(8));
 if(circle)Ellipse(dc,x,y,x+w,y+h);else RoundRect(dc,x,y,x+w,y+h,radius,radius);
 if(oldPen)SelectObject(dc,oldPen);if(oldBrush)SelectObject(dc,oldBrush);DeleteObject(brush);
}
static void hudLed(PTR dc,int x,int y,bool on,DWORD c){
 hudShape(dc,x-5,y-5,11,11,hudRgb(7,9,11),0,true);
 hudShape(dc,x-4,y-4,9,9,on?hudRgb(88,92,88):hudRgb(44,49,52),0,true);
 hudShape(dc,x-3,y-3,7,7,on?c:hudRgb(75,81,82),0,true);
 hudShape(dc,x-2,y-2,3,3,on?hudRgb(244,250,242):hudRgb(101,106,106),0,true);
}
static void hudScrew(PTR dc,int x,int y){
 hudShape(dc,x-4,y-4,9,9,hudRgb(9,10,11),0,true);hudShape(dc,x-3,y-3,7,7,hudRgb(77,81,83),0,true);
 hudFill(dc,x-2,y,5,1,hudRgb(20,22,24));hudFill(dc,x,y-2,1,5,hudRgb(20,22,24));
}
static void hudKey(PTR dc,int x,int y,int w,const char* label,bool enabled){
 const auto legend=enabled?hudRgb(183,215,223):hudRgb(91,100,103);
 hudShape(dc,x,y,w,28,hudRgb(7,9,10),6);
 hudShape(dc,x+1,y+1,w-2,25,enabled?hudRgb(99,114,120):hudRgb(53,58,60),5);
 hudShape(dc,x+3,y+3,w-6,21,hudRgb(19,25,28),4);
 hudFill(dc,x+7,y+4,w-14,1,hudRgb(54,62,65));
 hudText(dc,label,x+3,y+3,w-6,21,legend,true);
}
// Original red angular VI emblem and equipment-style wordmark; no third-party logo.
static void hudBrand(PTR dc){
 const auto red=hudRgb(218,43,49);
 // Two inward slopes forming a V, with a separate vertical I.
 for(int y=0;y<13;++y){
  int slant=y/3;
  hudFill(dc,25+slant,7+y,4,1,red);
  hudFill(dc,37-slant,7+y,4,1,red);
 }
 hudFill(dc,43,7,4,13,red);
}
// Distinct VIbrant key design: inset graphite keycaps and illuminated lenses.
// These are read-only indicators for the existing keyboard/controller actions.
static void hudSirenKey86(PTR dc,int x,int y,int w,const char* label,bool on,bool horn){
 const DWORD light=horn?hudRgb(255,190,84):hudRgb(125,239,205);
 const DWORD rim=horn?hudRgb(160,108,43):hudRgb(54,137,117);
 const DWORD text=on?hudRgb(13,38,33):hudRgb(156,176,180);
 hudShape(dc,x,y,w,39,hudRgb(7,10,12),7);
 hudShape(dc,x+1,y+1,w-2,37,on?rim:hudRgb(69,77,80),6);
 hudShape(dc,x+3,y+3,w-6,33,on?light:hudRgb(33,42,46),5);
 hudFill(dc,x+8,y+4,w-16,1,on?hudRgb(225,251,242):hudRgb(95,106,109));
 hudFill(dc,x+8,y+33,w-16,1,on?rim:hudRgb(17,23,25));
 // Narrow light pipe reinforces the active state without adding a second label.
 hudShape(dc,x+(w-26)/2,y+8,26,3,on?hudRgb(249,255,249):hudRgb(72,83,85),3);
 hudText(dc,label,x+4,y+13,w-8,20,text,true);
}
static PTR small=nullptr,medium=nullptr,buttonFont86=nullptr;
static void hudDraw(PTR dc){
 const auto muted=hudRgb(130,141,144),white=hudRgb(206,224,225),green=hudRgb(111,232,169),amber=hudRgb(255,188,70),red=hudRgb(255,85,75);
 unsigned mode=hudDisplayed&3,pattern=((hudDisplayed>>2)&7)|((hudDisplayed&4096u)?8u:0u);bool available=(hudDisplayed&32)!=0,prev=(hudDisplayed&64)!=0,next=(hudDisplayed&128)!=0,pending=(hudDisplayed&256)!=0;
 if(mode>2)mode=0;
 if(!small)small=CreateFontA(-12,0,0,0,600,0,0,0,1,0,0,4,0,"Segoe UI");
 if(!medium)medium=CreateFontA(-15,0,0,0,800,0,0,0,1,0,0,4,0,"Arial");
 if(!buttonFont86)buttonFont86=CreateFontA(-13,0,0,0,700,0,0,0,1,0,0,4,0,"Segoe UI");
 PTR old=SelectObject(dc,small?small:GetStockObject(17));SetBkMode(dc,1);
 hudFill(dc,0,0,hudW,hudH,hudRgb(3,4,5));
 hudShape(dc,0,0,hudW,hudH,hudRgb(90,93,95),15);hudShape(dc,1,1,hudW-2,hudH-2,hudRgb(15,17,19),14);
 hudShape(dc,3,3,hudW-6,hudH-6,hudRgb(49,53,55),12);hudShape(dc,5,5,hudW-10,hudH-10,hudRgb(23,27,29),10);
 for(int y=8;y<hudH-7;y+=3)hudFill(dc,10,y,hudW-20,1,hudRgb(25+(y%2),29+(y%2),31+(y%2)));
 hudScrew(dc,12,12);hudScrew(dc,hudW-13,12);hudScrew(dc,12,hudH-13);hudScrew(dc,hudW-13,hudH-13);
 hudBrand(dc);if(medium)SelectObject(dc,medium);hudText(dc,"VIBRANT",53,4,110,20,hudRgb(235,238,239));if(small)SelectObject(dc,small);
 unsigned siren=hudLitKey86(hudDisplayed);
 hudText(dc,"RB + LEFT / L3",210,5,165,18,muted,true);
 hudFill(dc,21,25,hudW-42,1,hudRgb(8,10,11));hudFill(dc,21,26,hudW-42,1,hudRgb(63,68,70));
 if(buttonFont86)SelectObject(dc,buttonFont86);
 const char* keys[]={"WAIL","SWEEP","ALT SWEEP","HORN"};
 for(unsigned i=0;i<4;++i)hudSirenKey86(dc,22+int(i)*91,31,83,keys[i],siren==i+1,i==3);
 if(small)SelectObject(dc,small);
 const char* modes[]={"0  OFF","1  LIGHTS","2  PURSUIT"};int centers[]={70,200,330};DWORD activeColors[]={green,amber,red};
 for(unsigned i=0;i<3;i++){int x=centers[i];hudLed(dc,x,81,i==mode,activeColors[i]);hudText(dc,modes[i],x-52,88,104,16,i==mode?white:muted,true);}
 // Original three-detent slider, widened to match the new key row.
 hudShape(dc,37,105,326,26,hudRgb(71,75,77),7);hudShape(dc,38,105,324,24,hudRgb(6,8,10),6);
 hudFill(dc,49,114,302,6,hudRgb(36,42,45));hudFill(dc,49,114,302,1,hudRgb(89,94,97));hudFill(dc,49,119,302,1,hudRgb(12,14,15));
 for(unsigned i=0;i<3;i++){hudFill(dc,centers[i]-1,109,2,5,hudRgb(104,109,110));hudFill(dc,centers[i]-1,121,2,5,hudRgb(104,109,110));}
 int k=centers[mode];hudShape(dc,k-20,104,40,27,hudRgb(5,6,7),5);hudShape(dc,k-19,103,38,25,hudRgb(98,101,103),5);
 hudShape(dc,k-17,105,34,21,hudRgb(37,41,43),4);hudFill(dc,k-13,106,26,1,hudRgb(86,90,92));
 for(int i=-12;i<=12;i+=4){hudFill(dc,k+i,109,2,13,hudRgb(10,12,13));hudFill(dc,k+i+2,109,1,13,hudRgb(89,93,94));}
 hudFill(dc,k-13,124,26,1,hudRgb(12,14,15));
 bool selectable=available&&(mode==1||(mode==2&&(hudDisplayed&2048u)))&&!pending;
 hudKey(dc,24,138,94,"<  PG DN",selectable&&prev);hudKey(dc,282,138,94,"END  >",selectable&&next);
 hudShape(dc,124,138,152,28,hudRgb(7,10,10),5);hudShape(dc,125,139,150,26,hudRgb(44,54,51),4);hudShape(dc,127,141,146,22,hudRgb(9,22,19),3);
 const char* label=pending?"SWITCHING":mode==2?"PURSUIT":!available?"UNAVAILABLE":mode==0?"STANDBY":"FACTORY";
 char p[]="PATTERN 0";p[8]=(char)('0'+pattern);if(selectable&&pattern&&pattern<10)label=p;
 const char* customNames[]={"","W SPLIT","CROSSFIRE","W DOUBLE","W SIGALERT","W COMET","W ACTION","FS DOUBLE 80","FS DOUBLE120","FS TRIPLE90","FS QUAD75","FS LEGEND","AMBER SWEEP","DVI SYNC","DVI ULTRA 12","DVI ULTRA"};
 if(available&&(hudDisplayed&2048u)&&pattern<sizeof(customNames)/sizeof(customNames[0])&&pattern)label=customNames[pattern];
 hudText(dc,label,127,141,146,22,selectable?green:muted,true);
 if(old)SelectObject(dc,old);
}
struct Monitor77 {DWORD size;HudRect full,work;DWORD flags;};
IMP PTR __stdcall MonitorFromWindow(PTR,DWORD);
IMP BOOL __stdcall GetMonitorInfoA(PTR,Monitor77*);
IMP BOOL __stdcall UpdateWindow(PTR);
static unsigned paints77=0,blitErrors77=0;
alignas(8) static volatile long long pos77=0,draw77=0;
static long long __stdcall hudProc(PTR w,unsigned msg,u64 wp,long long lp){
 if(msg==0x84)return -1; // HTTRANSPARENT
 if(msg==0x21)return 3; // MA_NOACTIVATE
 if(msg==0x14)return 1;
 if(msg==0x0f){HudPaint ps{};PTR dc=BeginPaint(w,&ps);if(dc){
  PTR mem=CreateCompatibleDC(dc);PTR bmp=mem?CreateCompatibleBitmap(dc,hudW,hudH):nullptr;
  if(mem&&bmp){PTR old=SelectObject(mem,bmp);if(old){hudDraw(mem);if(!BitBlt(dc,0,0,hudW,hudH,mem,0,0,0x00cc0020)){++blitErrors77;hudDraw(dc);}SelectObject(mem,old);}else hudDraw(dc);}else hudDraw(dc);
  if(bmp)DeleteObject(bmp);if(mem)DeleteDC(mem);
 ++paints77;}EndPaint(w,&ps);return 0;}
 return DefWindowProcA(w,msg,wp,lp);
}
IMP BOOL __stdcall IsWindow(PTR);
IMP BOOL __stdcall DestroyWindow(PTR);
static volatile long long panel76=0,stats76=0;
static void reportHud76(){
 u64 pos=_InterlockedCompareExchange64(&pos77,0,0),draw=_InterlockedCompareExchange64(&draw77,0,0);
 lognum("RP77 HUD paint calls: ",(unsigned)draw);
 lognum("RP77 HUD blit failures: ",(unsigned)(draw>>32));
 lognum("RP77 HUD X signed offset +65536: ",(unsigned)pos);
 lognum("RP77 HUD Y signed offset +65536: ",(unsigned)(pos>>32));
 u64 s=_InterlockedCompareExchange64(&panel76,0,0), n=_InterlockedCompareExchange64(&stats76,0,0);
 lognum("RP77 HUD worker tick low32: ",(unsigned)(s>>32));
 lognum("RP77 HUD flags (1 driver 2 focus 4 eligible 8 visible 16 valid 32 test): ",(unsigned)s);
 lognum("RP77 HUD windows created: ",(unsigned)n&65535);
 lognum("RP77 HUD manual refreshes: ",(unsigned)(n>>16)&65535);
 lognum("RP77 HUD last Win32 error: ",(unsigned)(n>>32));
}
static DWORD __stdcall hudWorker(PTR){
 const char* cls="VIbrantSirenPanelRP86";HudClass wc{};wc.proc=hudProc;wc.instance=self;wc.name=cls;
 if(!RegisterClassA(&wc)){log("HUD window class registration failed");return 0;}
 PTR w=CreateWindowExA(0x080800a8,cls,"VIbrant Siren Control",0x80000000,0,0,hudW,hudH,nullptr,nullptr,self,nullptr);
 if(w&&!SetLayeredWindowAttributes(w,0,245,2)){DestroyWindow(w);w=nullptr;}
 u64 testUntil=0;
 HudRecovery76 recovery;unsigned created=w?1:0,error=0;u64 retry=0,refresh=0;
 bool shown=false;unsigned last=0;u64 changed=0,nextRaise=0;int lastX=0,lastY=0;PTR lastForeground=nullptr;HudVisibility visibility;
 for(;;){HudMessage m{};while(PeekMessageA(&m,nullptr,0,0,1)){TranslateMessage(&m);DispatchMessageA(&m);}
  const auto snapshot=(u64)_InterlockedCompareExchange64(&hudSnapshot,0,0);
  u64 now=GetTickCount64();unsigned status=visibility.update((unsigned)snapshot,(unsigned)(snapshot>>32),(unsigned)now);
  PTR fg=GetForegroundWindow();DWORD pid=0;if(fg)GetWindowThreadProcessId(fg,&pid);HudRect r{};HudPoint pt{};
  bool changedStatus=status!=last,changedForeground=fg!=lastForeground;
  if(changedStatus||changedForeground){changed=now;last=status;lastForeground=fg;}
  bool gameFocus=fg&&pid==processId&&fg!=w;
  bool focused=gameFocus&&GetClientRect(fg,&r)&&r.right>=640&&r.bottom>=360&&ClientToScreen(fg,&pt);
  Monitor77 mon{};mon.size=sizeof(mon);
  bool monitor=gameFocus&&GetMonitorInfoA(MonitorFromWindow(fg,2),&mon);
  unsigned prevManual=recovery.manual;
  recovery.observe(gameFocus,gameFocus&&(GetAsyncKeyState(0x11)&0x8000)&&(GetAsyncKeyState(0x77)&0x8000));
  if(prevManual!=recovery.manual){changed=now;testUntil=now+10000;retry=0;}
  bool preview=now<testUntil&&gameFocus&&(focused||monitor);
  if(preview&&!(status&hudActiveBit))status=hudActiveBit;
  bool visible=preview||((status&hudActiveBit)&&focused&&(!hudSeconds||now-changed<(u64)hudSeconds*1000));
  if(w&&!IsWindow(w)){w=nullptr;shown=false;}
  if(visible&&now>=retry){
   if(recovery.take(true)&&w&&prevManual!=recovery.manual){
    if(DestroyWindow(w)){w=nullptr;shown=false;}
    else{error=GetLastError();refresh=nextRaise=0;}
   }
   if(!w){
    w=CreateWindowExA(0x080800a8,cls,"VIbrant Siren Control",0x80000000,0,0,hudW,hudH,nullptr,nullptr,self,nullptr);
    if(!w||!SetLayeredWindowAttributes(w,0,245,2)){
     error=GetLastError();if(w)DestroyWindow(w);w=nullptr;retry=now+1000;
    }else{++created;shown=false;nextRaise=refresh=0;}
   }
   if(w){
    Area77 client{int(pt.x),int(pt.y),int(pt.x+r.right),int(pt.y+r.bottom)};
    Area77 screen=monitor?Area77{int(mon.full.left),int(mon.full.top),int(mon.full.right),int(mon.full.bottom)}:client;
    auto pos=place77(focused?client:screen,screen,hudMargin,preview);
    int x=pos.x,y=pos.y;
    _InterlockedExchange64(&pos77,hud_snapshot(unsigned(x+65536),unsigned(y+65536)));
    bool needsShow=!shown||!IsWindowVisible(w);
    bool repaint=needsShow||hudDisplayed!=status||changedForeground||now>=refresh;
    if(needsShow||x!=lastX||y!=lastY||changedStatus||changedForeground||now>=nextRaise){
     if(SetWindowPos(w,(PTR)-1,x,y,hudW,hudH,0x50)){
      shown=IsWindowVisible(w)!=0;lastX=x;lastY=y;nextRaise=now+500;
     }else{error=GetLastError();shown=false;}
     if(!shown){recovery.pending=true;retry=now+500;}
    }
    if(repaint){hudDisplayed=status;InvalidateRect(w,nullptr,0);UpdateWindow(w);refresh=now+1000;}
   }
  }else if(!visible&&w&&(shown||IsWindowVisible(w))){ShowWindow(w,0);shown=false;}
  _InterlockedExchange64(&draw77,hud_snapshot(paints77,blitErrors77));
  unsigned flags=(preview?32u:0u)|(((unsigned)snapshot&hudActiveBit)?1u:0u)|(focused?2u:0u)|(visible?4u:0u)|(shown?8u:0u)|(w?16u:0u);
  _InterlockedExchange64(&panel76,hud_snapshot(flags,(unsigned)now));
  _InterlockedExchange64(&stats76,((u64)error<<32)|((recovery.manual&65535u)<<16)|(created&65535u));
  Sleep(visible?16:40);
 }
}
static void hudPublish(bool active,unsigned mode,unsigned pattern,bool available,bool prev,bool next,bool pending,bool fault,bool custom=false,unsigned siren=0){
 if(!hudEnabled)return;unsigned s=active?hudActiveBit|(mode&3)|((pattern&7)<<2)|(available?32:0)|(prev?64:0)|(next?128:0)|(pending?256:0):0;
 if(active&&custom)s|=2048u|((pattern&8u)?4096u:0u);
 if(active&&siren<=audioCount83&&(mode==2||siren==airhorn83))s|=siren<<13;
 if(fault)s=hudFaultBit;
 _InterlockedExchange64(&hudSnapshot,(long long)hud_snapshot(s,(unsigned)GetTickCount64()));
}
static void initHud(){lognum("RP77 HUD enabled: ",hudEnabled);lognum("RP77 HUD stages: ",stages);lognum("RP77 HUD auto hide seconds: ",hudSeconds);if(!hudEnabled||!stages)return;PTR t=CreateThread(nullptr,0,&hudWorker,nullptr,0,nullptr);if(t)CloseHandle(t);else log("HUD worker creation failed");}
