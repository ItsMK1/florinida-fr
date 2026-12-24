// Florinida FR 0.7.0 Test #5: hermetic tests for the VIbrant 0.15.5 companion.
// Built by build.ps1 -Test as a console program (zig c++, x86_64-windows-gnu). It includes
// only the copied upstream headers in this folder, never standalone.cpp, calls no game
// native, loads no DLL and writes no settings. The companion's exports are read from the
// ASI file as bytes (argv[1]); the ASI is never loaded, so DllMain never runs.
// Checks are adapted from upstream Extras/source test_preset_pack, test_vehicle_layout55,
// test_pattern_guard, test_restore_check, test_memory_guard80 and test_vise_bridge59.
// Exit code: 0 all passed, 1 a check failed, 2 the ASI could not be read or parsed.
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <iterator>
#include <string>
#include <vector>
#include "state.hpp"
#include "preset_pack.hpp"
#include "vehicle_profile.hpp"
#include "vehicle_layout55.hpp"
#include "pattern_guard.hpp"
#include "restore_check.hpp"
#include "memory_guard80.hpp"
#include "vise_bridge59.hpp"
#include "lighting.hpp"
#include "release_sync.hpp"
#include "light-settings.hpp"
#include "timing58.hpp"

static int checks=0,failures=0;
#define CHECK(x) do{++checks;if(!(x)){++failures;std::printf("FAIL %s:%d: %s\n",__FILE__,__LINE__,#x);}}while(0)

// Preset pack: the shipped 15 presets, word mapping and timing (test_preset_pack.cpp).
static_assert(scaledHold41(140,125,80)==112);
static_assert(scaledHold41(100,150,80)==80);
static_assert(deadline42(100,190,100,30)==220);
static_assert(presetCount36==15);
static_assert(rate44(0)==0x3c00&&rate44(12)==0x3c00&&rate44(13)==0x3500&&rate44(14)==0x3600);
constexpr unsigned bits(unsigned n){return n?(n&1u)+bits(n>>1):0;}
static_assert(bits(curveMask45(13))==12&&bits(curveMask45(14))==16&&bits(curveMask45(13)&left36)==6);
static_assert(!curve42(12)&&curve42(13)&&curve42(14));
static_assert(presets36[12].count==2&&(presets36[12].pulses[0].mask&presets36[12].pulses[1].mask)==0);
static_assert((presets36[12].pulses[0].mask|presets36[12].pulses[1].mask)==allRB36);
static_assert(onHold49(12,0,150,400)==400&&offHold49(12,0,150)==100&&alternateHold49(1001)==400);

static void presetPack(){
    uint32_t stock[28],out[28];
    for(unsigned i=0;i<28;++i)stock[i]=i+50;
    for(unsigned p=0;p<presetCount36;++p){
        const auto& preset=presets36[p];
        unsigned total=0,aux=0,white=0,amber=0;
        CHECK(preset.count>=2&&preset.count<=8);
        for(unsigned n=0;n<preset.count;++n){
            const auto s=preset.pulses[n];
            CHECK(s.on>=100&&s.off>=(p==12?40u:80u));
            CHECK((s.mask&~(0xffffu|white36|amber36))==0);
            makePulse36(stock,out,s.mask);
            for(unsigned i=0;i<16;++i)CHECK(out[i]==((s.mask&bit36(i))?((left36&bit36(i))?0x20000u:0x30000u):0));
            CHECK(out[16]==((s.mask&whiteL36)?0x10000u:0)&&out[17]==((s.mask&whiteR36)?0x10000u:0));
            for(unsigned i=18;i<26;++i)CHECK(out[i]==stock[i]); // Words the pack never owns stay stock.
            CHECK(out[26]==((s.mask&amberR36)?0x40000u:0)&&out[27]==((s.mask&amberL36)?0x40000u:0));
            total+=s.on+s.off;aux|=s.mask&(white36|amber36);white+=!!(s.mask&white36);amber+=!!(s.mask&amber36);
        }
        if(p==0||p==1||p==6||p==7||p==12||curve42(p))CHECK(aux==0);
        else if(p==4||p==9||p==11)CHECK(aux==amber36&&amber&&!white);
        else CHECK(aux==(white36|amber36)&&white&&amber);
        if(curve42(p)){
            makeCurve42(stock,out,p);
            for(unsigned i=0;i<16;++i)CHECK(out[i]==((curveMask45(p)&bit36(i))?(((left36&bit36(i))?5u:6u)<<16):0));
            CHECK(out[16]==0&&out[17]==0&&out[26]==0&&out[27]==0);
            for(unsigned i=18;i<26;++i)CHECK(out[i]==stock[i]);
        }
        std::printf("  preset %2u %s: %u pulses, %u ms cycle\n",p,preset.name,preset.count,total);
    }
}

// Layout filter: model -> layout, every logical word lands on one physical word inside the
// layout, writes restore exactly, nothing past the layout is touched (test_vehicle_layout55.cpp).
static void layoutFilter(){
    CHECK(layoutIndex55(0x96F79E5E3405B7E9ULL)==1&&layoutIndex55(0xBF0A70C52349C98FULL)==2);
    CHECK(layoutIndex55(buffalo52)==0&&layoutIndex55(0x1234ULL)==0);
    CHECK(layoutIndex55(capturedLow66)==3&&layouts55[3].stockRate==0x3b31&&layouts55[3].type==0xC34DECBA);
    CHECK(std::size(layouts55)>montagneB76);
    for(unsigned p=0;p<std::size(layouts55);++p){
        if(p==alternateLow74)continue;
        bool seen[30]{};unsigned total=0;
        for(unsigned j=0;j<layouts55[p].rows;++j){
            const auto r=rows28[rowLogical55(p,j)];
            CHECK(wordPhysical55(p,r.offset/4)==total);
            for(unsigned k=0;k<r.count;++k){
                const auto q=wordPhysical55(p,r.offset/4+k);
                CHECK(q==total+k&&q<layouts55[p].words&&q<30&&!seen[q<30?q:0]);
                if(q<30)seen[q]=true;
            }
            total+=r.count;
        }
        CHECK(total==layouts55[p].words&&total<=30);
        if(total>30)continue;
        u32 stock[28]{},out[28]{},physical[30]{};
        for(unsigned j=0;j<28;++j)stock[j]=layouts55[p].stock[j];
        for(unsigned k=0;k<presetCount36;++k)for(unsigned n=0;n<presets36[k].count;++n){
            for(unsigned j=0;j<30;++j)physical[j]=0xdeadbeef;
            for(unsigned j=0;j<28;++j){const auto q=wordPhysical55(p,j);if(q<total)physical[q]=stock[j];}
            if(curve42(k))makeCurve42(stock,out,k);else makePulse36(stock,out,presets36[k].pulses[n].mask);
            for(unsigned j:indices28){const auto q=wordPhysical55(p,j);if(q<total)physical[q]=out[j];}
            for(unsigned j=0;j<28;++j){const auto q=wordPhysical55(p,j);if(q<total)CHECK(physical[q]==out[j]);}
            for(unsigned j:indices28){const auto q=wordPhysical55(p,j);if(q<total)physical[q]=stock[j];}
            for(unsigned j=0;j<28;++j){const auto q=wordPhysical55(p,j);if(q<total)CHECK(physical[q]==stock[j]);}
            for(unsigned j=total;j<30;++j)CHECK(physical[j]==0xdeadbeef);
        }
    }
    CHECK(wordPhysical55(1,26)==28&&wordPhysical55(1,27)==28);
    CHECK(wordPhysical55(2,26)==18&&wordPhysical55(2,27)==19&&wordPhysical55(2,18)==20);
    // Presets a layout cannot show are skipped both ways.
    CHECK(nextPreset55(1,10,true,15)==12&&nextPreset55(1,12,false,15)==10);
    CHECK(nextPreset55(2,10,true,15)==11&&nextPreset55(0,12,false,15)==11);

    // Profile 6, Police Montagne: descriptor 0x99F3E778 with 24 rows / 28 words. The values are
    // stated here independently of the header's own montagne*76 helpers.
    const auto& mt=layouts55[montagneB76];
    CHECK(mt.model==montagneModel76&&mt.type==0x99F3E778u&&mt.rows==24&&mt.words==28&&mt.stockRate==0x3c00);
    // Physical row j -> rows28 index: rows 0-13, then 22-23, then 14-21.
    const unsigned rowOrder[24]{0,1,2,3,4,5,6,7,8,9,10,11,12,13,22,23,14,15,16,17,18,19,20,21};
    bool rowSeen[24]{};
    for(unsigned j=0;j<24;++j){
        const unsigned l=rowLogical55(montagneB76,j);
        CHECK(l==rowOrder[j]&&l<24&&!rowSeen[l<24?l:0]&&rows28[l].hash==rows28[rowOrder[j]].hash);
        if(l<24)rowSeen[l]=true;
    }
    // Captured stock words in physical order (Test #5 evidence, 1c396010 pursuit descriptor).
    const u32 captured[28]{0x34cc,0x90000,0x90000,0x90000,0xc0000,0xc0000,0xc3c00,0xc3c00,0x3599,0xa0000,0xa0000,0xa0000,
                           0xa3263,0x63800,0x50000,0x93263,0xc0000,0xc3547,0xc0000,0xc34cc,0,0,0,0,0,0,0,0};
    u32 physical[28];bool wordSeen[28]{};
    for(auto& w:physical)w=0xdeadbeef;
    for(unsigned i=0;i<28;++i){
        const unsigned q=wordPhysical55(montagneB76,i);
        CHECK(q<28&&!wordSeen[q<28?q:0]);
        if(q<28){wordSeen[q]=true;physical[q]=mt.stock[i];}
    }
    for(unsigned q=0;q<28;++q)CHECK(physical[q]==captured[q]);
    // Model-exact and gated: only the exact model, only with extra profiles enabled.
    CHECK(layoutIndex55(montagneModel76)==montagneB76&&mappedModel68(montagneModel76));
    CHECK(customModel68(montagneModel76,true)&&!customModel68(montagneModel76,false));
    for(unsigned bit=0;bit<64;++bit){
        const u64 altered=montagneModel76^(1ULL<<bit);
        CHECK(layoutIndex55(altered)!=montagneB76&&!customModel68(altered,true)&&!customModel68(altered,false));
    }
}

// FR status and the Montagne census budget (vehicle_profile.hpp).
static void profileStatus(){
    // on, checked, refused, locked, supported, retried, mask
    CHECK(replyFR(true,false,false,false,false,false,0x7fff)==0);    // not checked yet
    CHECK(replyFR(true,true,false,false,false,false,0)==0);          // waiting for the settled retry
    CHECK(replyFR(true,true,true,false,false,true,0)==-1);           // refused after the retry
    CHECK(replyFR(false,false,true,false,false,false,0)==-1);        // switched off: R11 read pending here
    CHECK(replyFR(true,false,false,false,false,false,0)==0);         // on again: refusal dropped, checking afresh
    CHECK(replyFR(true,true,false,false,true,false,0x7fff)==0x7fff); // and it can now be accepted
    CHECK(replyFR(true,true,true,true,true,false,0x7fff)==-1);       // refused at acquisition
    CHECK(replyFR(false,true,true,false,true,false,0x7fff)==-1);     // switched off: never read as confirmed
    CHECK(replyFR(true,true,false,true,true,false,0x7fff)==-2);      // recovery exhausted is not a refusal
    CHECK(replyFR(false,true,false,false,true,false,0x5)==0x5);      // a supported car keeps its mask while off
    CHECK(replyFR(false,true,false,false,false,false,0)==0);         // off before any verdict: still unknown

    // The settled retry: a stage that ends early never reports, each stage waits its own 750 ms.
    Handle a{1,2},b{3,4};
    ProfileRetry53 r;r.begin(a,1,1000);
    CHECK(!r.ready(a,1,1749)&&!r.ready(a,2,1750)&&!r.retried&&!r.ready(a,2,2499)&&r.ready(a,2,2500)&&r.retried);
    CHECK(!r.ready(a,2,9000));
    r.reset();CHECK(!r.retried&&!r.ready(a,2,9000)&&!r.ready(a,2,9749)&&r.ready(a,2,9750));

    CensusOnceFR c;
    CHECK(!c.take({},1)&&!c.take(a,0)&&!c.take(a,3));
    CHECK(c.take(a,1)&&!c.take(a,1)&&c.take(a,2)&&!c.take(a,2)&&!c.take(a,1));
    CHECK(c.take(b,2)&&!c.take(b,2)&&c.take(b,1));
}

// Guards and restore (test_pattern_guard.cpp, test_restore_check.cpp, test_memory_guard80.cpp).
static void guardsAndRestore(){
    Handle a{1,2},b{3,4};
    CHECK(protect_pattern(a,a,1,1,2,true,false)&&protect_pattern(a,a,2,2,4,true,false));
    CHECK(!protect_pattern(a,a,1,1,1,true,false)&&!protect_pattern(a,a,2,1,3,true,false));
    CHECK(!protect_pattern(a,b,1,1,3,true,false)&&!protect_pattern(a,a,1,1,3,false,false));
    CHECK(!protect_pattern(a,a,1,1,3,true,true)&&!protect_pattern({},a,1,1,3,true,false));
    CHECK(expected_branch(0x5f75,false)&&!expected_branch(0x9066,false)&&expected_branch(0x9066,true));
    CHECK(prev_factory(1)==4&&prev_factory(4)==3&&prev_factory(0)==4);

    RestoreCheck c;c.arm(a,1,3,100);
    CHECK(c.same(a,1,3,true,false)&&!c.same(a,2,1,true,false)&&!c.same(b,1,3,true,false)&&!c.same(a,1,3,true,true));
    CHECK(!c.due(349)&&c.observe(350,1)==RestoreAction::Retry);
    CHECK(c.observe(850,3)==RestoreAction::Match&&c.observe(1600,3)==RestoreAction::Match&&!c.due(5000));
    c.arm(a,1,2,0);
    CHECK(c.observe(250,0xffffffffu)==RestoreAction::Unconfirmed&&c.retries==0);
    CHECK(c.observe(750,4)==RestoreAction::Retry&&c.observe(1500,4)==RestoreAction::Unconfirmed);
    c.reset();CHECK(!c.due(10000));

    using U=unsigned long long;
    struct Region{U base,size;unsigned state,protect,type;};
    const Region m{0x10000,0x1000,0x1000,4,0x20000};
    CHECK(writableRegion80(U(0x10000),4,m)&&writableRegion80(U(0x10ffc),4,m));
    CHECK(!writableRegion80(U(0x10ffc),8,m)&&!writableRegion80(U(0xffff),4,m)&&!writableRegion80(~U(0)-1,4,m));
    auto r=m;r.protect=0x104;CHECK(!writableRegion80(U(0x10000),4,r));
    r=m;r.protect=2;CHECK(!writableRegion80(U(0x10000),4,r));
    r=m;r.type=0x40000;CHECK(!writableRegion80(U(0x10000),4,r));
    r=m;r.state=0x2000;CHECK(!writableRegion80(U(0x10000),4,r));
}

// Native host ABI: VISE 1.7 prefix against a fake in-process host (test_vise_bridge59.cpp).
static int nativeCalls=0;
static int fakeNative(void*,unsigned long long hash,v59::Native* n){
    ++nativeCalls;
    if(hash!=123||n->size!=304||n->arg_count!=2||n->args[0]!=11||n->args[1]!=22)return 1;
    n->return_count=2;n->returns[0]=33;n->returns[1]=44;return 0;
}
static int fakeRegister(void*,v59::Tick,void*,v59::Token*){return 0;}
static int fakeUnregister(void*,v59::Token){return 0;}
static int fakeCapability(void*,v59::View,int* present){*present=1;return 0;}
static int fakeImage(void*,v59::Image*){return 0;}
static void hostAbi(){
    struct{v59::Info info;unsigned long long canary;}out{{},0x123456789abcdef0ULL};
    CHECK(v59::fill_plugin_info(&out.info)&&out.canary==0x123456789abcdef0ULL);
    CHECK(out.info.size==56&&out.info.major==1&&out.info.minor==7);
    CHECK(out.info.name.len==7&&std::memcmp(out.info.name.data,"VIbrant",7)==0);
    CHECK(out.info.version.len==11&&std::memcmp(out.info.version.data,"0.15.5-rp86",11)==0);
    CHECK(!v59::fill_plugin_info(nullptr));
    v59::Host h{};h.size=sizeof(h);h.major=1;h.minor=7;
    h.register_tick=fakeRegister;h.unregister_tick=fakeUnregister;h.query_capability=fakeCapability;
    h.invoke_native=fakeNative;h.target_image=fakeImage;
    CHECK(v59::compatible(&h)&&v59::capability(&h,v59::view("natives")));
    h.minor=6;CHECK(!v59::compatible(&h));
    h.minor=7;h.size=96;CHECK(!v59::compatible(&h));
    h.size=sizeof(h);h.invoke_native=nullptr;CHECK(!v59::compatible(&h));
    h.invoke_native=fakeNative;CHECK(!v59::compatible(nullptr));
    v59::Native n{};n.arg_count=2;n.args[0]=11;n.args[1]=22;
    CHECK(v59::invoke(&h,123,n)==0&&nativeCalls==1&&n.returns[0]==33&&n.returns[1]==44);
}

// Optional reflected light (2026-12-18): bounded levels, Off by default, the companion's gate
// order, and upstream's confirmed synchronized wash with the estimate off.
static_assert(ffrlight::brightnessPercent[0]==0&&ffrlight::toSend(ffrlight::packLevels(0,ffrlight::defaultRange)).brightness==0);
static_assert(ffrlight::toSend(ffrlight::packLevels(0,2)).range==0);          // Off sends 0, 0
static_assert(ffrlight::maxBrightness<=1200&&ffrlight::minRange>=1&&ffrlight::maxRange<=60); // upstream limits
static_assert(ffrlight::brightnessLevel(7)==0&&ffrlight::rangeLevel(9)==ffrlight::defaultRange);
static void reflectedLight(){
    for(unsigned b=0;b<ffrlight::brightnessCount;++b)for(unsigned r=0;r<ffrlight::rangeCount;++r){
        const auto q=ffrlight::toSend(ffrlight::packLevels(b,r));
        CHECK(ffrlight::valid(q.brightness,q.range));
        CHECK(q.brightness==ffrlight::brightnessPercent[b]&&(b?q.range==ffrlight::rangeMeters[r]:q.range==0));
    }
    CHECK(!ffrlight::valid(801,25)&&!ffrlight::valid(400,11)&&!ffrlight::valid(400,39)&&!ffrlight::valid(400,0)&&ffrlight::valid(0,99));
    // Gate: invalid, off, unavailable, stale, no playback, then active. Only active draws.
    using ffrlight::gate;
    CHECK(gate(900,25,0,true,true)==3&&gate(0,0,0,true,true)==1&&gate(0,0,0,false,false)==1);
    CHECK(gate(400,25,0,false,true)==4&&gate(400,25,1501,true,true)==2&&gate(400,25,~0ULL,true,true)==2);
    CHECK(gate(400,25,1500,true,false)==5&&gate(400,25,1500,true,true)==0);
    CHECK(ffrlight::status(0)==1&&ffrlight::status(3)==-1&&ffrlight::status(4)==-2);
    for(unsigned g:{1u,2u,5u})CHECK(ffrlight::status(g)==0);
    // Wash (release_sync.hpp): nothing unless on and confirmed; never for the native-curve DVI
    // Ultra presets without the estimate; nothing for white/amber-only pulses; total <= 1000.
    for(unsigned p=0;p<presetCount36;++p)for(unsigned n=0;n<presets36[p].count;++n){
        const Wash51 off=customWash51(p,n,false,true,false,0,1200,0),unconfirmed=customWash51(p,n,true,false,false,0,1200,0);
        CHECK(!off.first&&!off.second&&!unconfirmed.first&&!unconfirmed.second);
        const Wash51 w=customWash51(p,n,true,true,false,0,1200,0);
        CHECK(w.first+w.second<=1000);
        if(curve42(p)||!(presets36[p].pulses[n].mask&allRB36))CHECK(!w.first&&!w.second);
        else CHECK(w.first||w.second);
    }
    CHECK(customWash51(0,0,true,true,false,0,1200,0).first==1000&&!customWash51(0,0,true,true,false,0,1200,0).second); // W Split left
    CHECK(!customWash51(0,1,true,true,false,0,1200,0).first&&customWash51(0,1,true,true,false,0,1200,0).second==1000);
    for(unsigned n=0;n<presets36[11].count;++n){const auto w=customWash51(11,n,true,true,false,0,1200,0);CHECK(!w.first&&!w.second);} // Amber Sweep
    CHECK(!customWash51(presetCount36,0,true,true,false,0,1200,0).first);
    // Intensity stays within upstream's 1200 cap at High for both colors.
    CHECK(phase_intensity(ffrlight::maxBrightness,true,1,104)==800&&phase_intensity(ffrlight::maxBrightness,false,1,104)==832);
}

// Stall diagnostics (timing58.hpp): callback duration told apart from the start gap, per window.
static void wallTime(){
    constexpr long long f=10000000,ms=f/1000; // 10 MHz QPC
    WallTime59 w;
    CHECK(w.mean()==0&&w.sum()==0);
    CHECK(w.add(0,ms,0)==0&&w.add(0,ms,-1)==0&&w.add(ms,0,f)==0&&w.count==0); // no frequency, clock went back
    CHECK(w.add(5,5,f)==0&&w.count==1);
    CHECK(w.add(100,100+3*ms,f)==3000&&w.add(0,ms,f)==1000);
    CHECK(w.count==3&&w.peak==3000&&w.mean()==1333&&w.sum()==4000);
    CHECK(w.add(0,1,3)==333333&&w.add(0,7000000000LL,3500000000LL)==2000000);
    CHECK(w.add(0,INT64_MAX,f)==4000000000u&&w.add(0,INT64_MAX,1)==4000000000u&&w.peak==4000000000u&&w.sum()==0xffffffffu);

    // A 2.1 s gap after a 2 ms callback was spent outside the callback.
    CallbackTime59 c;long long t=50*ms;
    const auto call=[&](long long run,long long rest){c.begin(t,f);c.end(t+run*ms,f);t+=(run+rest)*ms;};
    call(1,15);CHECK(c.gap.count==0&&c.run.count==1); // the first callback has no gap
    call(2,2098);call(1,15);call(3,13);
    CHECK(c.run.count==4&&c.run.peak==3000&&c.gap.count==3&&c.gap.peak==2100000&&c.beforeGap==2000);
    // The report runs inside a callback: that callback's duration belongs to the next window.
    c.begin(t,f);CHECK(c.gap.count==4);c.window();
    CHECK(!c.run.count&&!c.run.peak&&!c.gap.count&&!c.gap.peak&&!c.beforeGap);
    c.end(t+2050*ms,f);t+=2060*ms;call(1,15);
    // A stall inside the callback shows in its duration as well as in the gap it caused.
    CHECK(c.run.count==2&&c.run.peak==2050000&&c.gap.count==1&&c.gap.peak==2060000&&c.beforeGap==2050000);
    // A callback that never returned normally does not lend its predecessor's duration to the gap.
    CallbackTime59 lost;
    lost.begin(ms,f);lost.end(2*ms,f);lost.begin(17*ms,f);lost.begin(517*ms,f);
    CHECK(lost.gap.peak==500000&&lost.beforeGap==0&&lost.run.count==1);
}

// Export names of a PE32+ x64 DLL, read as bytes only. False if the file is not one.
static bool exportNames(const char* path,std::vector<std::string>& names){
    std::FILE* f=std::fopen(path,"rb");
    if(!f)return false;
    std::vector<unsigned char> d;
    unsigned char buf[65536];
    for(size_t got;(got=std::fread(buf,1,sizeof(buf),f))>0;)d.insert(d.end(),buf,buf+got);
    std::fclose(f);
    bool ok=true;
    auto u16=[&](size_t o)->uint32_t{if(o+2>d.size()){ok=false;return 0;}return d[o]|d[o+1]<<8;};
    auto u32v=[&](size_t o)->uint32_t{if(o+4>d.size()){ok=false;return 0;}return d[o]|d[o+1]<<8|d[o+2]<<16|uint32_t(d[o+3])<<24;};
    if(u16(0)!=0x5a4d)return false;
    const size_t pe=u32v(0x3c);
    if(!ok||u32v(pe)!=0x4550||u16(pe+4)!=0x8664||!(u16(pe+22)&0x2000))return false; // PE, AMD64, DLL
    const size_t opt=pe+24,sections=opt+u16(pe+20);
    const unsigned count=u16(pe+6);
    if(!ok||u16(opt)!=0x20b)return false; // PE32+
    auto file=[&](uint32_t rva)->size_t{
        for(unsigned i=0;i<count;++i){
            const size_t s=sections+40*i;
            const uint32_t va=u32v(s+12),size=(std::max)(u32v(s+8),u32v(s+16));
            if(rva>=va&&rva<va+size)return u32v(s+20)+(rva-va);
        }
        ok=false;return 0;
    };
    const uint32_t dir=u32v(opt+112);
    if(!ok||!dir)return ok;
    const size_t e=file(dir);
    const uint32_t n=u32v(e+24),table=u32v(e+32);
    if(!ok||n>4096)return false;
    const size_t at=n?file(table):0;
    for(uint32_t i=0;i<n&&ok;++i){
        size_t s=file(u32v(at+4*i));
        std::string name;
        while(ok&&s<d.size()&&d[s]&&name.size()<256)name+=char(d[s++]);
        if(s>=d.size())ok=false;
        names.push_back(name);
    }
    return ok;
}

int main(int argc,char** argv){
    std::puts("VIbrant FR hermetic tests (no game, no natives, no settings)");
    presetPack();
    layoutFilter();
    profileStatus();
    guardsAndRestore();
    hostAbi();
    reflectedLight();
    wallTime();
    int status=failures?1:0;
    if(argc<2){std::puts("FAIL exports: no companion ASI path given");status=status?status:2;}
    else{
        std::vector<std::string> names;
        if(!exportNames(argv[1],names)){std::printf("FAIL exports: %s is not a readable x64 PE DLL\n",argv[1]);status=status?status:2;}
        else for(const char* want:{"vise_plugin_init","FfrVibrantV1","FfrVibrantLightV1"}){
            bool found=false;
            for(const auto& s:names)found=found||s==want;
            ++checks;
            if(!found){++failures;status=status?status:1;}
            std::printf("  export %s: %s\n",want,found?"present":"MISSING");
        }
    }
    std::printf("%s: %d checks, %d failed\n",status?"FAIL":"PASS",checks,failures);
    return status;
}
