#include "deck78.hpp"
// Only attach to an already active independent companion group. Never
// compete with the alternate Lowline carrier when it owns this same group.
struct Deck78 {
 const Bank78* bank=nullptr;up def=0,payload=0;unsigned slot=0;
 bool paused=false,dirty=false;u32 words[58]{};unsigned short rate=0;
 unsigned frames=0;
 bool live(){
  if(!bank||!trialCar.valid()||!game.exists(trialCar))return false;
  up c=lightingComponent(trialCar);
  if(!c||c!=trialComponent38||read<u32>((PTR)(c+0x6c))!=trialGroupCount52||read<up>((PTR)(c+0x70))!=trialGroupArray38||slot>=trialGroupCount52)return false;
  up a=trialGroupArray38+40ULL*slot;
  if(!readable(a,40)||read<up>((PTR)(a+8))!=def||!readable(def,160))return false;
  auto& b=*bank;
  if(read<u32>((PTR)(def+8))!=b.type||read<u32>((PTR)(def+16))!=alternateGroup74||read<u64>((PTR)(def+24))!=0x0268C00593B5FC21ULL||read<unsigned short>((PTR)(def+40))!=rate)return false;
  if(read<u32>((PTR)(def+144))!=b.count||read<u32>((PTR)(def+148))!=b.count)return false;
  up e=read<up>((PTR)(def+152));
  if(!readable(e,24ULL*b.count)||!rw55(payload,4*b.count))return false;
  for(unsigned i=0;i<b.count;i++){
   up q=e+24ULL*i;
   if(read<u64>((PTR)q)!=b.hash[i]||read<u64>((PTR)(q+8))!=0x100000001ULL||read<up>((PTR)(q+16))!=payload+4*i||read<u32>((PTR)(payload+4*i))!=words[i])return false;
  }
  return true;
 }
 bool flag(){return yes(call(17,3,trialCar.lo,trialCar.hi,alternateGroup74));}
 void start(){
  *this=Deck78{};
  if(!enableDeck78||layout55==alternateLow74||!same28()||!flag())return;
  unsigned hits=0;
  for(unsigned i=0;i<trialGroupCount52;i++){
   up d=read<up>((PTR)(trialGroupArray38+40ULL*i+8));if(!readable(d,160)||read<u32>((PTR)(d+16))!=alternateGroup74)continue;
   ++hits;slot=i;def=d;
  }
  if(hits!=1)return;
  u32 t=read<u32>((PTR)(def+8));lognum("RP78 companion type: ",t);
  for(auto& b:banks78)if(t==b.type){
   up e=read<up>((PTR)(def+152));if(!readable(e,24))return;
   payload=read<up>((PTR)(e+16));
   if(payload<trialPayload+112&&trialPayload<payload+4*b.count)return;
   rate=b.rate;for(unsigned i=0;i<b.count;i++)words[i]=b.stock[i];bank=&b;
   if(!live()){bank=nullptr;log("RP78 companion layout or stock mismatch; skipped");return;}
   lognum("RP78 sync attached, rows: ",b.count);return;
  }
  log("RP78 unknown companion; skipped");
 }
 bool apply(bool restore){
  if(!live())return false;
  auto& b=*bank;
  unsigned short next=restore?b.rate:rate44(preset36);
  if(rate!=next&&!rw55(def+40,2,2))return false;
  for(unsigned i=0;i<b.count;i++){
   if(!candidate78(b.stock[i]))continue;
   u32 v=restore?b.stock[i]:(optimize80?deckFrames80.values[bank==&banks78[0]?0:1][preset36][pulse36][i]:frame78(b,i,preset36,pulse36));
   if(v!=words[i]){*(volatile u32*)(payload+4*i)=v;words[i]=v;}
  }
  if(rate!=next){*(volatile unsigned short*)(def+40)=next;rate=next;}
  dirty=!restore;return live();
 }
 void stop(){
  if(!bank)return;
  bool ok=dirty?apply(true):live();
  if(ok&&game.lights(trialCar)&&actualPattern(trialCar)==1&&verify(natives[26])&&yes(call(17,3,trialCar.lo,trialCar.hi,factory_patterns[1]))){
   if(!paused&&flag())call(26,6,trialCar.lo,trialCar.hi,alternateGroup74,0,0,0);
   call(26,6,trialCar.lo,trialCar.hi,alternateGroup74,1,0,0);
  }
  log(ok?"RP78 companion stock verified":"RP78 companion changed or gone; restore unconfirmed, restart if needed");bank=nullptr;
 }
 void phase(bool on){
  if(!bank)return;
  if(!eligible28()||!verify(natives[26])||actualPattern(trialCar)!=1||((!optimize80||!on)&&!live())){stop();return;}
  if(!on){
   if(!flag()){stop();return;}
   call(26,6,trialCar.lo,trialCar.hi,alternateGroup74,0,0,0);paused=true;
   if(dirty&&!apply(true))stop();
  }else{
   if(!paused||flag()||!apply(false)){stop();return;}
   call(26,6,trialCar.lo,trialCar.hi,alternateGroup74,1,0,0);paused=false;++frames;
  }
 }
};
static Deck78 deck78;
