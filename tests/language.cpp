#include "../language.hpp"
#include "../patrol/dispatch-voice.hpp"
#include <cstdio>
#include <fstream>
#include <iterator>
using namespace language;
static int bad=0;
static void eq(const std::wstring& a,const std::wstring& b,int line){if(a!=b){++bad;printf("line %d:",line);for(auto c:a)printf(" %04x",c);printf("\n   want");for(auto c:b)printf(" %04x",c);puts("");}}
#define EQ(a,b) eq(a,b,__LINE__)
int main(){
  load("Traffic stop\tContr\xc3\xb4le routier\nSpeed: \tVitesse : \nPlate\tPlaque\nmph\tmi/h\nblack\tnoir\nNo match\tAucun r\xc3\xa9sultat\n");
  EQ(tr(L"Traffic stop"),L"Contr\u00f4le routier");EQ(tr(L"TRAFFIC STOP"),L"CONTR\u00d4LE ROUTIER");
  EQ(tr(L"Speed: 56 mph"),L"Vitesse : 56 mph");EQ(tr(L"Traffic stop / AB12 / black"),L"Contr\u00f4le routier / AB12 / noir");
  EQ(tr(L"Mr Black agreed"),L"Mr Black agreed");EQ(tr(L"  Plate"),L"  Plaque");EQ(tr(L""),L"");
  EQ(visual(L"\u0633\u0644\u0627\u0645"),std::wstring(L"\uFEE1\uFEFC\uFEB3"));           // salam: seen initial, lam-alef final, meem isolated
  EQ(visual(L"\u0628\u0627\u0628"),std::wstring(L"\uFE8F\uFE8E\uFE91"));                 // bab
  EQ(visual(L"\u0628\u064a\u062a AB 12 (\u0628)"),std::wstring(L"(\uFE8F) AB 12 \uFE96\uFEF4\uFE91"));
  EQ(visual(L"\u0628 50% \u0628"),std::wstring(L"\uFE8F 50% \uFE8F"));
  EQ(visual(L"\u0628: $75"),std::wstring(L"$75 :\uFE8F"));
  EQ(visual(L"\u0628: black Sadler (AB12)"),std::wstring(L"black Sadler (AB12) :\uFE8F"));
  EQ(visual(L"\u0628 (AB12)"),std::wstring(L"(AB12) \uFE8F"));
  EQ(visual(L"\u0628   Q K9   Esc \u0628"),std::wstring(L"\uFE8F Esc   Q K9   \uFE8F")); // each key stays beside its own words
  EQ(visual(L"Plain"),L"Plain");
  // Every shipped file loads, and says something for a few texts the player always sees.
  for(auto code:{"fr","es","de","pt","ar"}){
    std::ifstream file(std::string("assets/languages/")+code+".txt",std::ios::binary);
    load(std::string{std::istreambuf_iterator<char>(file),{}});
    if(table.size()<2000){++bad;printf("%s: only %zu texts\n",code,table.size());}
    for(auto text:{L"Go on duty",L"Traffic stop",L"Dispatch settings"})if(tr(text)==text){++bad;printf("%s: %ls stays English\n",code,text);}
    // What dispatch says is spoken in this language too: nothing but the unit's own number may stay.
    using namespace patrolAudio;
    for(const auto* line:{&welcome,&pursuit,&custody,&clearCall,&signOff,&backupResponse,&airResponse,&emsResponse,&fireResponse,&onScene,&onTrafficStop,&onSceneAlt,
        &onTrafficStopAlt,&clearCallAlt,&custodyAlt,&statusCheck,&statusConfirmed,&statusNoAnswer,&transportResponse,&roadblockResponse}){
      const auto said=tr(line->text(L"2-ADAM-14"));
      for(auto word:{L"copy",L"units",L"ten-",L"showing",L"route.",L"code four"})
        if(lower(said).find(word)!=std::wstring::npos && !(std::string(code)=="fr" && !wcscmp(word,L"route."))){++bad;printf("%s: dispatch line %s keeps \"%ls\"\n",code,line->key,word);}
    }
  }
  printf(bad?"%d bad\n":"language engine ok\n",bad);return bad;
}
