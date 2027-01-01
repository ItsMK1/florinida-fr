#pragma once
#include <windows.h>
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <map>
#include <string>
#include <utility>
#include <vector>
#include "../callouts.hpp"

namespace patrolAudio {
inline std::vector<unsigned char> wave(unsigned count);
// Each group is a transmission. Pauses belong to the preceding clip.
struct Cue { std::string key; unsigned pauseMs=0; };
using Transmission=std::vector<Cue>;
using Script=std::vector<Transmission>;

struct Callsign { const char* id; const wchar_t* label; const wchar_t* spoken; };
inline constexpr Callsign callsigns[]{
    {"17B3",L"17B3",L"Seventeen Bravo Three"},
    {"17D2",L"17D2",L"Seventeen Delta Two"},
    {"17S1",L"17S1",L"Seventeen Sierra One"}
};
struct DispatchLine {
    const char* key;
    const wchar_t* prefix;
    const wchar_t* suffix;
    std::wstring text(const wchar_t* unit) const {return std::wstring(prefix)+unit+suffix;}
    Script script(const Callsign& unit) const {return {{{std::string(unit.id)+"-"+key}}};}
};
inline constexpr DispatchLine welcome{"welcome",L"",L", ten-eight. Showing you in service. Have a safe shift."};
inline constexpr DispatchLine pursuit{"pursuit",L"All units, ",L" is in a vehicle pursuit."};
inline constexpr DispatchLine custody{"custody",L"",L", copy. One in custody."};
inline constexpr DispatchLine clearCall{"clear",L"Copy, ",L". Code four. Showing you available."};
inline constexpr DispatchLine signOff{"off",L"",L", ten-seven. Have a good evening."};
// Test 13. One reply per successfully dispatched service unit.
inline constexpr DispatchLine backupResponse{"backup",L"Copy, ",L". One patrol unit en route."};
inline constexpr DispatchLine airResponse{"air",L"Copy, ",L". Air support is en route."};
inline constexpr DispatchLine emsResponse{"ems",L"Copy, ",L". E M S is en route."};
inline constexpr DispatchLine fireResponse{"fire",L"Copy, ",L". Fire crew en route."};
// 0.6.0. Arrival on an assigned call, and a traffic stop whose vehicle has stopped.
inline constexpr DispatchLine onScene{"scene",L"Copy, ",L". Showing you on scene."};
inline constexpr DispatchLine onTrafficStop{"traffic",L"Copy, ",L". Showing you on a traffic stop."};
// 0.6.0 alternate wording. transmitUnit picks one of each pair at random.
inline constexpr DispatchLine onSceneAlt{"scene-alt",L"",L", copy. Noted on scene."};
inline constexpr DispatchLine onTrafficStopAlt{"traffic-alt",L"",L", ten-four. Traffic stop noted."};
inline constexpr DispatchLine clearCallAlt{"clear-alt",L"Ten-four, ",L". Code four. Back in service."};
inline constexpr DispatchLine custodyAlt{"custody-alt",L"",L", ten-four. Noted, one in custody."};
// 0.6.0 officer welfare check during a call.
inline constexpr DispatchLine statusCheck{"status",L"",L", dispatch. Status check. Are you code four?"};
inline constexpr DispatchLine statusConfirmed{"status-ok",L"Copy, ",L". Code four noted."};
inline constexpr DispatchLine statusNoAnswer{"status-help",L"All units, ",L" is not answering a status check. Requesting patrol backup."};
// 0.6.0 background chatter: other fictional Key Lento units, never the player's callsigns.
struct ChatterLine { const char* key; const wchar_t* text; bool anywhere=false; }; // anywhere: names no Key Lento place
inline constexpr ChatterLine chatter[]{
    {"chatter-1",L"Seventeen Adam Four, ten-four. Showing you back in service.",true},
    {"chatter-2",L"Seventeen Charlie One, copy your traffic stop on Route 1."},
    {"chatter-3",L"Key Lento units, be advised. Road work near the marina entrance until further notice."},
    {"chatter-4",L"Seventeen Echo Five, copy. Showing you at the station for a report.",true},
    {"chatter-5",L"Seventeen Adam Four, check the ferry dock for a loose dog. Caller is on scene."},
    {"chatter-6",L"Seventeen Charlie One, your last call is code four. Clear when ready.",true},
    {"chatter-7",L"All units, the Arrow Gas forecourt cameras are back online."},
    {"chatter-8",L"Seventeen Echo Five, ten-four. Showing you on a meal break.",true}
};
inline Script chatterScript(const ChatterLine& line) {return {{{line.key}}};}
inline constexpr DispatchLine transportResponse{"transport",L"Copy, ",L". Prisoner transport is en route."};
inline constexpr DispatchLine roadblockResponse{"roadblock",L"Copy, ",L", roadblock requested. Units are setting up ahead."};
inline DispatchLine accepted(Incident incident) {
    switch(incident) {
    case Incident::Medical:return {"medical",L"Copy, ",L". Showing you en route to the medical assist."};
    case Incident::StoreAlarm:return {"store",L"Copy, ",L". Showing you en route to the robbery in progress."};
    case Incident::Shooting:return {"shots",L"Copy, ",L". Showing you en route to shots fired."};
    case Incident::Stabbing:return {"stab",L"Ten-four, ",L". Showing you responding to the stabbing."};
    case Incident::Pursuit:return {"stolen",L"Ten-four, ",L". Showing you responding to the stolen vehicle."};
    default:return {"responding",L"Copy, ",L". Showing you en route."};
    }
}

// "In Hamlet." etc. Shops are named "Store / Area"; the clip key is the area's hash, like the civilian lines.
inline std::string areaKey(std::wstring_view location) {
    const auto slash=location.rfind(L" / ");
    if(slash!=location.npos)location.remove_prefix(slash+3);
    uint32_t hash=2166136261u;
    for(wchar_t c:location)hash=(hash^uint32_t(c))*16777619u;
    return "area-"+std::to_string(hash);
}
inline Script incidentScript(const TownCall& call) {
    const auto car="car-"+std::to_string(call.carIndex);
    if(isHitAndRun(call.id))return {{{"hitrun",185},{car}}};
    // 1.1.0 calls. The two chases name the car after the line.
    static constexpr std::pair<std::string_view,const char*> newer[]{{"KL-OFFICER","officer"},{"KL-FLORIDA","florida"},{"KL-RAGE","rage"},
        {"KL-DRUGS","drugs"},{"KL-DOMESTIC","domestic"},{"KL-WELFARE","welfare"},{"KL-CRISIS","crisis"},{"KL-CRASH","crash"},
        {"KL-ASSIST","assist"},{"KL-FELONY","felony"},{"KL-MUG","mug"}};
    for(const auto& [id,clip]:newer)if(id==call.id)return {{{clip}}};
    if(isPursuitAssist(call.id) || isCarjacking(call.id))return {{{isPursuitAssist(call.id)?"chase":"jack",185},{car}}};
    if(call.incident==Incident::Fight)return {{{"fight"}}};
    if(call.incident==Incident::Suspicious)return {{{"susp"}}};
    // The older lines name Key Lento places. These name none.
    if(dispatchSites::away(call))switch(call.incident) {
    case Incident::StoreAlarm:return {{{"away-store"}}};
    case Incident::Shooting:return {{{"away-shots"}}};
    case Incident::Stabbing:return {{{"away-stab"}}};
    case Incident::Pursuit:return {{{"away-stolen",185},{car}}};
    default:return {};
    }
    const bool gas=std::wstring_view(call.location)==L"Arrow Gas / Route 1";
    switch(call.incident) {
    case Incident::Medical:return {{{"medical"}}};
    case Incident::StoreAlarm:return {{{"alarm"}}};
    case Incident::Shooting:return {{{gas?"shotsGas":"shots"}}};
    case Incident::Stabbing:return {{{gas?"stabGas":"stab"}}};
    case Incident::Pursuit:return {{{gas?"stolenGas":"stolen",185},{car}}};
    default:return {};
    }
}
// Same order as the offer text: incident clips, then the area or the surveyed near-street.
inline Script callScript(const TownCall& call) {
    auto script=incidentScript(call);
    if(dispatchSites::away(call) && !script.empty()) {
        script.back().back().pauseMs=185;
        script.back().push_back({areaKey(call.location)});
        return script;
    }
    const auto* street=dispatchSites::offerStreet(call);
    if(street && !script.empty() && !script.back().empty()) {
        script.back().back().pauseMs=185;
        script.back().push_back({street->key});
    }
    return script;
}
inline Script licenseScript(const std::wstring& first,const std::wstring& last,bool matched,const std::wstring& warrants){
    auto key=[](const std::wstring& s){
        std::string name="name-";
        for(auto c:s) {
            if(c>127)return std::string{};
            name+=static_cast<char>(c);
        }
        return name;
    };
    std::string result="mismatch";
    if(matched) {
        if(warrants==L"0")result="valid";
        else if(warrants==L"1")result="one";
        else if(warrants.size()<=2 && !warrants.empty() && warrants.front()!=L'0' && warrants.find_first_not_of(L"0123456789")==std::wstring::npos
                && std::stoi(warrants)<=12)result="warrant-"+std::to_string(std::stoi(warrants));
        else return {}; // Preserve the exact count via the original spoken line.
    }
    return {{{key(first),45},{key(last),200},{result}}};
}
enum class LicenseState { Unknown, Valid, Expired };
struct PlateStatus {
    bool stolen,bulletin,expiredTags,registered,insured,wanted;
    LicenseState license;
};
inline Script plateScript(const std::wstring& plate,const PlateStatus& s) {
    Transmission reply;
    for(auto c:plate) {
        if(c==L'-'||c==L' ')continue;
        if(c>=L'a' && c<=L'z')c=static_cast<wchar_t>(c-L'a'+L'A');
        if(!((c>=L'A' && c<=L'Z')||(c>=L'0' && c<=L'9')) || reply.size()>=16)return {};
        reply.push_back({std::string("letter-")+static_cast<char>(c),reply.size()==1?155u:75u});
    }
    if(reply.empty())return {};
    reply.back().pauseMs=380;
    const bool clean=!s.stolen && !s.bulletin && !s.expiredTags && s.registered && s.insured;
    if(clean && !s.wanted && s.license==LicenseState::Valid)reply.push_back({"fullClear"});
    else {
        if(s.stolen)reply.push_back({"hot",130});
        if(s.bulletin)reply.push_back({"bolo",130});
        if(s.expiredTags)reply.push_back({"tags",130});
        reply.push_back({clean?"clear":s.registered?(s.insured?"current":"lapsed"):(s.insured?"suspended":"both"),180});
        if(s.license==LicenseState::Unknown)reply.push_back({s.wanted?"wanted":"negative"});
        else if(s.license==LicenseState::Expired)reply.push_back({s.wanted?"wantedExpired":"expired"});
        else reply.push_back({s.wanted?"wantedGood":"good"});
    }
    return {{{"ack"}},std::move(reply)};
}

// Resource 554 is an optional table of prefiltered mono 16 kHz signed PCM.
// It stays mapped in the plugin. No model or additional DLL runs in the game.
class DispatchBank {
    struct Clip {const unsigned char* data; unsigned count;};
    std::map<std::string,Clip> clips;
public:
    bool load(const unsigned char* src,size_t size) {
        clips.clear();
        if(!src || size<8 || std::memcmp(src,"FFRVOX01",8))return false;
        decltype(clips) index;
        for(size_t i=8;i<size;) {
            if(size-i<36 || !src[i] || src[i+31])return false;
            const std::string key(reinterpret_cast<const char*>(src+i));
            uint32_t bytes=0;
            std::memcpy(&bytes,src+i+32,4);
            i+=36;
            if(!bytes || bytes%2 || bytes>size-i || bytes>32000*15 ||
                !index.emplace(key,Clip{src+i,bytes/2}).second)return false;
            i+=bytes;
        }
        if(!index.count("noise") || !index.count("push") || !index.count("release"))return false;
        clips.swap(index);
        return true;
    }
    bool open(HMODULE module) {
        auto info=FindResourceW(module,MAKEINTRESOURCEW(554),MAKEINTRESOURCEW(10));
        auto handle=info?LoadResource(module,info):nullptr;
        return handle && load(static_cast<const unsigned char*>(LockResource(handle)),SizeofResource(module,info));
    }
    // In-person replies are dry PCM. Never mix in dispatch tones or static.
    bool civilianReply(const std::wstring& text,int group,unsigned seed,unsigned volume,
                       std::vector<unsigned char>& wav) const {
        if(!volume || clips.empty() || text.empty() || group<0 || group>2)return false;
        uint32_t hash=2166136261u;
        for(wchar_t c:text)hash=(hash^uint32_t(c))*16777619u;
        // Mix the handle before choosing a voice, since low bits may be aligned.
        seed^=seed>>16;seed*=0x7feb352du;seed^=seed>>15;
        const unsigned base=group?unsigned(group):1+(seed&1u);
        const auto key=[&](unsigned n){return "npc"+std::to_string(n)+"_"+std::to_string(hash);};
        auto it=clips.find(key(base+(seed&2u)));
        if(it==clips.end() && (seed&2u))it=clips.find(key(base));
        if(it==clips.end())return false;
        const Clip& clip=it->second;
        wav=wave(clip.count);
        const int gain=int((std::min)(100u,volume));
        for(unsigned i=0;i<clip.count;++i) {
            int16_t sample;
            std::memcpy(&sample,clip.data+2*i,2);
            sample=static_cast<int16_t>(sample*gain/100);
            std::memcpy(wav.data()+44+2*i,&sample,2);
        }
        return true;
    }
    bool render(const Script& script,unsigned volume,bool tones,std::vector<unsigned char>& wav) const {
        if(!volume || clips.empty() || script.empty())return false;
        const auto& noise=clips.at("noise");
        const auto& push=clips.at("push");
        const auto& release=clips.at("release");
        unsigned length=0;
        for(const auto& group:script) {
            if(group.empty())return false;
            if(length)length+=14400; // 900 ms between acknowledgement and return.
            length+=576+824+(tones?push.count+release.count:0);
            for(const auto& cue:group) {
                auto it=clips.find(cue.key);
                if(it==clips.end() || cue.pauseMs>2000)return false;
                length+=it->second.count+16*cue.pauseMs;
                if(length>16000*60)return false;
            }
        }
        wav=wave(length);
        unsigned cursor=0;
        const int level=static_cast<int>((std::min)(100u,volume));
        auto sample=[](const Clip& clip,unsigned i) {
            int16_t value;
            std::memcpy(&value,clip.data+2*i,2);
            return int(value);
        };
        auto put=[&](int raw) {
            const auto value=static_cast<int16_t>(std::clamp(raw,-32768,32767)*level/100);
            std::memcpy(wav.data()+44+2*cursor++,&value,2);
        };
        auto effect=[&](const Clip& clip){if(tones)for(unsigned i=0;i<clip.count;++i)put(sample(clip,i));};
        auto pause=[&](unsigned count){while(count--)put(sample(noise,cursor%noise.count));};
        for(const auto& group:script) {
            if(cursor)cursor+=14400;
            effect(push);
            pause(576);
            for(const auto& cue:group) {
                const auto& clip=clips.at(cue.key);
                for(unsigned i=0;i<clip.count;++i)put(sample(clip,i)+sample(noise,cursor%noise.count));
                pause(16*cue.pauseMs);
            }
            pause(824);
            effect(release);
        }
        return true;
    }
};
}
