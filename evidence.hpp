#pragma once
#include <algorithm>
#include <cstdint>
#include <iterator>
#include <string>
#include <vector>

// What searches turn up, and how the court weighs a charge. No game calls here.
namespace evidence {
enum Kind : unsigned { None, Drugs, Gun, Knife, Stolen, Forged, Alcohol, Cash, Tools, Breath, KindCount };
inline constexpr const wchar_t* kindNames[]{L"",L"drugs",L"a gun",L"a knife",L"stolen goods",L"forged papers",L"open alcohol",
    L"bundled cash",L"burglary tools",L"a failed breath test"};
static_assert(std::size(kindNames)==KindCount);
constexpr unsigned bit(unsigned kind){return kind?1u<<kind:0u;}

enum Place : unsigned { Person=1, Cabin=2, Trunk=4 };
inline constexpr const wchar_t* placeName(unsigned place){return place==Person?L"on the person":place==Cabin?L"in the cabin":L"in the trunk";}
struct Item {
    const wchar_t* label;
    unsigned kind;       // None: legal
    unsigned places;
    uint64_t model=0;    // everything that can be in a trunk has one, so what is named is also there to see
};
inline constexpr Item items[]{
    {L"wallet with bank cards",None,Person},
    {L"house keys",None,Person|Cabin},
    {L"phone with a cracked screen",None,Person},
    {L"chewing gum",None,Person|Cabin},
    {L"pay slip and wages in an envelope",None,Person|Cabin},
    {L"prescription pills in their own name",None,Person|Cabin},
    {L"pack of cigarettes",None,Person|Cabin},
    {L"bus ticket",None,Person},
    {L"lottery tickets",None,Person|Cabin},
    {L"sunglasses",None,Person|Cabin},
    {L"earphones",None,Person},
    {L"registration papers",None,Cabin},
    {L"insurance card",None,Cabin},
    {L"fast food bag",None,Cabin},
    {L"phone charger",None,Cabin},
    {L"tire gauge",None,Cabin},
    {L"parking receipts",None,Cabin},
    {L"child seat",None,Cabin},
    {L"unopened beer",None,Trunk,0x48fc5a05416503f4ull},
    {L"backpack with school books",None,Trunk,0x73cf13e2cfb27510ull},
    {L"laptop bag",None,Trunk,0x5b9390bf5896ddb7ull},
    {L"locked pistol case with a permit",None,Trunk,0x1253c31c1605636aull},
    {L"groceries and a receipt",None,Trunk|Cabin,0x827a349806c19ef8ull},
    {L"folded beach towel",None,Trunk,0xc7c22c5547896942ull},
    {L"first aid kit",None,Trunk,0xb3d251bab367eb1bull},
    {L"toolbox",None,Trunk,0x8dfaab9cee48f691ull},
    {L"paint can",None,Trunk,0xd522cc8ed9c9b9a8ull},

    {L"small bag of white powder",Drugs,Person|Cabin},
    {L"bag of crystals",Drugs,Person|Cabin|Trunk,0xfb944fcd54e3723eull},
    {L"pills with no label",Drugs,Person|Cabin},
    {L"pills in someone else's name",Drugs,Person|Cabin},
    {L"wrapped block of crack",Drugs,Trunk,0x4e62bdd06053df86ull},
    {L"jar of cannabis",Drugs,Cabin|Trunk,0xdef3ce73c3797d54ull},
    {L"bottle of crystals",Drugs,Trunk,0x5851f11690fb670dull},
    {L"pistol with no serial number",Gun,Person|Cabin},
    {L"loaded pistol under a seat",Gun,Cabin},
    {L"open case with a stolen gun",Gun,Trunk,0x6b318b06fa040809ull},
    {L"switchblade",Knife,Person|Cabin},
    {L"three phones that are not theirs",Stolen,Person|Cabin},
    {L"wallet in someone else's name",Stolen,Person|Cabin,0xbaaa505d66034fd3ull},
    {L"jewelry with store tags",Stolen,Cabin},
    {L"backpack full of tagged goods",Stolen,Trunk,0xdd8ae069395a9438ull},
    {L"parcel addressed to someone else",Stolen,Trunk,0xcbb19ea87e1b8b5bull},
    {L"fake driver's license",Forged,Person},
    {L"stack of blank ID cards",Forged,Cabin},
    {L"counterfeit parking permit",Forged,Cabin},
    {L"open bottle of beer",Alcohol,Cabin},
    {L"half-empty bottle of rum",Alcohol,Cabin},
    {L"hip flask of whiskey",Alcohol,Person},
    {L"rolls of cash in rubber bands",Cash,Person|Cabin},
    {L"sealed bag of banded cash",Cash,Trunk,0xc5a418b61a19ee87ull},
    {L"digital scale with white residue",Cash,Cabin|Trunk,0x6298ba34f77fa735ull},
    {L"crowbar and ski mask",Tools,Cabin},
    {L"lock picks",Tools,Person|Cabin},
    {L"slim jim and spare plates",Tools,Cabin}
};
// Things the game itself leaves in trunks, by model.
struct Known { uint64_t model; const wchar_t* label; };
inline constexpr Known known[]{
    // Seen in a trunk in the test 11 log (Asset-list-names.csv).
    {0x65dc40ab1077b183ull,L"beach bucket"},
    {0x7b130a0ee9e6adb1ull,L"sunscreen"},
    {0xc856e7f5d80c3483ull,L"drink bottle"},
    {0xd0dcaaca3a99fb77ull,L"beach bag"},
    {0x5028f5b83e364d18ull,L"toolbox"},{0x1a1caf49822bbc99ull,L"toolbox"},{0xf48c6ef41f0ef573ull,L"toolbox"},{0x802392e397518c73ull,L"toolbox"},
    {0x7553e6c30e80f3b7ull,L"toolbox"},{0x971f7e0fd68f5404ull,L"toolbox"},{0x905af98c04c5668cull,L"toolbox"},
    {0x32ee466de8719cdcull,L"paint can"},{0x77272339d49fd869ull,L"paint can"},{0x57a7896e947738fcull,L"paint can"},
    {0xd67b2f88651b1458ull,L"paint can"},{0x041a2ad0717fa118ull,L"paint can"},{0xd1fb1b3d9054b373ull,L"paint can"},
    {0x551b82612392c67eull,L"fuel can"},{0x5d78aec35ae39b98ull,L"fuel can"},{0x6d53c3273c2938a3ull,L"car jack"},{0xa531c237497455f6ull,L"car jack"},
    {0x9cf160fc793c0153ull,L"cool box"},{0x4635f6b67064c9a9ull,L"cool box"},{0xea4bee3a1ce77fe8ull,L"gym bag"}
};
inline const wchar_t* nameOf(uint64_t model){
    for(const auto& k:known)if(k.model==model)return k.label;
    for(const auto& i:items)if(i.model==model && !i.kind)return i.label;
    return nullptr;
}
// One to three legal items, then possibly something illegal. draw(n) returns 0..n-1.
template<class Draw> std::vector<size_t> pack(Place place,unsigned illegalPercent,Draw draw){
    std::vector<size_t> legal,illegal,out;
    for(size_t i=0;i<std::size(items);++i)if(items[i].places&place)(items[i].kind?illegal:legal).push_back(i);
    auto take=[&](std::vector<size_t>& from){
        const auto at=from.begin()+static_cast<ptrdiff_t>(draw(static_cast<unsigned>(from.size())));
        out.push_back(*at);from.erase(at);
    };
    for(unsigned n=1+draw(3);n--;)take(legal);
    if(draw(100)<illegalPercent){take(illegal);if(draw(4)==0)take(illegal);}
    return out;
}

// Evidence that speaks to a charge, by mdt::offenses index. days: the usual sentence range.
struct Rule { size_t offense; unsigned items; bool needed; int low,high; };
inline constexpr Rule rules[]{
    {3,bit(Tools),false,180,1095},{4,0,false,90,730},{5,bit(Gun)|bit(Cash)|bit(Stolen),false,1460,5475},
    {6,bit(Knife),false,30,365},{7,bit(Gun)|bit(Knife),false,730,2920},{8,bit(Gun)|bit(Knife),false,3650,9125},
    {9,bit(Gun)|bit(Knife),false,7300,14600},{10,0,false,15,365},{11,0,false,180,1825},{12,bit(Tools)|bit(Stolen),false,365,1825},
    {13,bit(Stolen),false,15,365},{14,bit(Tools),false,10,180},
    {27,bit(Drugs),true,30,1095},{28,bit(Drugs)|bit(Cash),true,1095,5475},{29,bit(Gun),true,365,1825},
    {30,bit(Stolen),true,90,1095},{31,bit(Forged),true,90,1095},{32,bit(Breath)|bit(Alcohol),true,10,270},
    {33,0,false,30,365},{34,0,false,15,365},{35,bit(Gun)|bit(Knife),false,1825,7300},{36,bit(Gun)|bit(Knife)|bit(Stolen),false,1095,5475},
    {37,0,false,30,365},{38,bit(Gun)|bit(Knife),false,180,1825},{39,0,false,5,60},{40,bit(Gun)|bit(Knife),false,30,365},
    {41,bit(Tools),false,5,60},{42,bit(Alcohol),false,1,60},{43,bit(Drugs)|bit(Alcohol),false,90,1825},{44,0,false,10,180},
    {45,0,false,15,365},{46,bit(Gun),false,30,365}
};
inline const Rule* ruleFor(size_t offense){
    for(const auto& rule:rules)if(rule.offense==offense)return &rule;
    return nullptr;
}
struct Proof {
    unsigned bagged=0,left=0,barred=0; // item kinds in evidence, seen but never collected, found in an unlawful search
    unsigned photo=0;                  // item kinds photographed
    bool seen=false,witness=false;
    int priors=0;
};
struct Finding {
    int score=0;              // 0..100
    std::wstring basis,missing;
    const wchar_t* strength() const {return score>=70?L"Strong":score>=40?L"Fair":L"Weak";}
    // Strong is guilty, weak is not. Only a close case is left to chance.
    int threshold() const {return score>=70?100:score<=25?0:score;}
};
inline std::wstring kindList(unsigned mask){
    std::wstring out;
    for(unsigned k=1;k<KindCount;++k)if(mask&(1u<<k)){if(!out.empty())out+=L", ";out+=kindNames[k];}
    return out;
}
inline Finding weigh(size_t offense,const Proof& proof){
    const Rule* rule=ruleFor(offense);
    Finding f{20,L"officer's report",L""};
    auto have=[&](const std::wstring& what){f.basis+=L", "+what;};
    auto lack=[&](const std::wstring& what){if(!f.missing.empty())f.missing+=L", ";f.missing+=what;};
    if(!rule)return f;
    const unsigned match=proof.bagged&rule->items;
    if(proof.seen){f.score+=55;have(L"officer saw it");}
    if(match){
        f.score+=rule->needed?55:40;
        if(match&(match-1))f.score+=15;
        have(kindList(match));
    }
    if(proof.witness){f.score+=25;have(L"witness statement");}
    if(proof.photo&rule->items){f.score+=20;have(L"photo or video");}
    if(const unsigned left=proof.left&rule->items&~match){f.score-=20;lack(kindList(left)+L" seen but not collected");}
    if(const unsigned barred=proof.barred&rule->items&~match)lack(kindList(barred)+L" thrown out, the search was not lawful");
    // Cash alone proves no dealing, and an open bottle does not say who drank it.
    const unsigned core=offense==28?bit(Drugs):offense==32?bit(Breath):rule->items;
    if(rule->needed && !(match&core)){
        f.score=(std::min)(f.score,10);
        if(f.missing.empty())lack(kindList(core)+(offense==32?L"":L" in evidence"));
    }
    if(f.score<70 && f.missing.empty()){
        if(rule->items && !match)lack(kindList(rule->items));
        if(!proof.witness)lack(L"witness statement");
        if(rule->items && !(proof.photo&rule->items))lack(L"photo or video");
    }
    f.score=std::clamp(f.score,0,100);
    return f;
}
// roll: 0..99, where in the usual range this judge lands.
inline int sentenceDays(size_t offense,const Proof& proof,int roll){
    const Rule* rule=ruleFor(offense);
    if(!rule)return 0;
    const double base=rule->low+(rule->high-rule->low)*std::clamp(roll,0,99)/99.0;
    double days=base*(1.0+.25*(std::min)(proof.priors,4));
    if((rule->items&bit(Gun)) && !rule->needed && (proof.bagged&bit(Gun)))days+=365;
    return static_cast<int>(days);
}
inline std::wstring sentenceText(int days,int priors){
    if(days<=0)return L"no jail time";
    if(days<=60 && !priors)return L"6 months probation";
    auto count=[](int n,const wchar_t* unit){return std::to_wstring(n)+L" "+unit+(n==1?L"":L"s");};
    if(days<60)return count(days,L"day")+L" in jail";
    if(days<365)return count(days/30,L"month")+L" in jail";
    return count((days+182)/365,L"year")+L" in prison";
}
}
