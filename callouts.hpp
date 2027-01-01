#pragma once
#include "gps.hpp"
#include "patrol/stolen-cars.hpp"
#include <string>
#include <algorithm>
#include <array>
#include <cmath>
#include <numeric>
#include <optional>
#include <random>
#include <string_view>

// In Key Lento every destination is a surveyed town point. Elsewhere calls are drawn from state-sites.hpp near the officer.
enum class Incident { Report, Shooting, Pursuit, StoreAlarm, Medical, Stabbing, Fight, Suspicious,
    Drugs, Domestic, Welfare, Crisis, Crash, Assist, Mugging, Count }; // 1.1.0. Appended: settings and tests use the order.
// Drawn on any street near the officer. The others have fixed places.
inline constexpr bool onStreet(Incident type){return type!=Incident::Report && type!=Incident::StoreAlarm && type!=Incident::Medical;}

namespace dispatchSites {
inline constexpr unsigned maxActors=15;
inline constexpr unsigned maxShooters=5;
static_assert(maxShooters<=maxActors);
struct Site { gps::Point point; float z,heading; };
// GPS takes XY. The script fiber also needs the surveyed elevation and heading in radians.
inline constexpr std::array<Site,17> sites{{
    {{-2111.026f,-5225.631f},4.916f,4.989085f},
    {{-2136.321f,-5542.804f},4.813f,4.385489f},
    {{-2131.570f,-5715.080f},4.743f,0.575941f},
    {{-2174.138f,-5674.635f},5.100f,2.310829f},
    {{-2272.939f,-5508.980f},2.956f,5.720423f},
    {{-2364.803f,-5588.896f},3.263f,2.139591f},
    {{-2430.594f,-5673.134f},2.902f,2.152655f},
    {{-2424.858f,-5867.774f},3.658f,6.280018f},
    {{-2532.410f,-5946.486f},4.926f,2.678886f},
    {{-2515.479f,-6012.058f},4.631f,1.133736f},
    {{-2477.405f,-6121.519f},2.483f,1.840799f},
    {{-2566.402f,-6238.235f},3.793f,4.203166f},
    {{-2655.993f,-6355.917f},2.959f,3.286197f},
    {{-2782.817f,-6199.292f},2.698f,0.990040f},
    {{-2957.352f,-6493.280f},4.300f,0.233442f},
    {{-3156.176f,-6572.124f},3.212f,3.460279f},
    {{-3201.471f,-6672.787f},2.844f,0.912050f},
}};
// Exterior getaway scenes use surveyed pavement, never an inferred shop interior.
// Arrow Gas medical forecourt and the roadside 18 m north of Flip Flop House.
inline constexpr Site forecourtEscape{{-2143.64f,-5226.41f},3.51f,0.f};
inline constexpr std::array<Site,2> shopExits{{forecourtEscape,sites[7]}};
} // namespace dispatchSites
#include "patrol/state-sites.hpp"
namespace dispatchSites {
inline bool same(gps::Point a,gps::Point b){return a.x==b.x && a.y==b.y;}
inline const Shop* stateShop(gps::Point where){
    for(const auto& shop:stateShops) if(same(shop.site.point,where)) return &shop;
    return nullptr;
}
inline const Site* exteriorShop(gps::Point where){
    for(const auto& exitSite:shopExits) if(same(exitSite.point,where)) return &exitSite;
    const auto* shop=stateShop(where);
    return shop?&shop->site:nullptr;
}
inline const Site* find(gps::Point point){
    for(const auto& site:sites) if(same(point,site.point)) return &site;
    for(const auto& road:stateRoads) if(same(point,road.site.point)) return &road.site;
    return nullptr;
}
inline float metres(gps::Point a,gps::Point b){return std::hypot(a.x-b.x,a.y-b.y);}
inline constexpr float callNear=200.f,callFar=1250.f,townRadius=800.f,callClose=100.f;
// Measured just before a call is drawn: how far each point is to drive, -1 where no road leads there. Radio thread only.
// Empty while the game can't measure it. Then the straight line has to do.
inline std::vector<std::pair<gps::Point,float>> drives;
inline constexpr float noRoad=1e9f;
inline float drive(gps::Point a,gps::Point here){
    if(drives.empty()) return metres(a,here);
    for(const auto& r:drives) if(same(r.first,a)) return r.second>=0.f?r.second:noRoad;
    return noRoad;
}
// Far enough away not to see the scene appear, and close enough to drive.
inline bool inRange(gps::Point a,gps::Point here){return metres(a,here)>=callNear && metres(a,here)<=callFar && drive(a,here)<=callFar;}
inline bool inTown(gps::Point here){
    return std::any_of(sites.begin(),sites.end(),[&](const Site& s){return metres(s.point,here)<townRadius;});
}
template<class T,size_t N> bool anyInRange(const T (&list)[N],gps::Point here){
    return std::any_of(list,list+N,[&](const T& t){return inRange(t.site.point,here);});
}
// Consecutive calls don't share a corner.
template<class T> bool fresh(const T& entry,const T* last){return !last || metres(entry.site.point,last->site.point)>=150.f;}
// A random entry 200 m away to 1.25 km by road, not within 150 m of the last one if there is a choice. With none in
// range, the closest beyond 200 m, so an offer always has a destination.
template<class T,size_t N,class Fits> const T& drawNear(const T (&list)[N],gps::Point here,const T*& last,std::mt19937& rng,Fits fits){
    std::array<const T*,N> pool{};
    size_t count=0;
    const T* closest=nullptr;
    for(const auto& entry:list){
        const auto& p=entry.site.point;
        if(metres(p,here)<callNear || !fits(entry)) continue;
        const auto by=[&](gps::Point q){return std::make_pair(drive(q,here),metres(q,here));};
        if(!closest || by(p)<by(closest->site.point)) closest=&entry;
        if(inRange(p,here) && fresh(entry,last)) pool[count++]=&entry;
    }
    last=count?pool[std::uniform_int_distribution<size_t>(0,count-1)(rng)]:closest;
    return *last;
}

struct Rotation {
    std::array<size_t,sites.size()> order{};
    size_t cursor=sites.size(),last=sites.size();
    size_t draw(std::mt19937& rng){
        if(cursor==order.size()){
            std::iota(order.begin(),order.end(),size_t{});
            do { std::shuffle(order.begin(),order.end(),rng); } while(order.front()==last);
            cursor=0;
        }
        return last=order[cursor++];
    }
};
} // namespace dispatchSites
struct TownCall {
    const char* id;
    const char* mapLabel;
    gps::Point destination;
    const wchar_t* location;
    const wchar_t* report;
    const wchar_t* approach;
    const wchar_t* finding;
    const wchar_t* radioAction;
    const wchar_t* outcome;
    const TownCall* followUp=nullptr;
    const wchar_t* localAction=nullptr;
    const wchar_t* localOutcome=nullptr;
    const wchar_t* interview=nullptr;
    Incident incident=Incident::Report;
    unsigned carIndex=0,actorCount=1;
};
namespace dispatchSites {
struct NearStreet { const wchar_t* text; const char* key; };
// Nearest named road to each surveyed dispatch point (local road-node survey).
// Many points are lots with no street of their own, so offers say "near".
// shortcut: surveyed points only (1 m match); add rows when sites are added.
inline const NearStreet* nearStreet(gps::Point point){
    static constexpr NearStreet roads[]{
        {L"Near Sunbelt Hwy","near-d3753add"},{L"Near Peach Palm Dr","near-02dd0428"},
        {L"Near Surfside Dr","near-38e7d17d"},{L"Near Sunset Dr","near-9dd95182"},
        {L"Near Ocean Sound Rd","near-cc3b5cd0"}};
    struct Survey { float x,y; unsigned road; };
    static constexpr Survey survey[]{
        {-2111.026f,-5225.631f,0},{-2136.321f,-5542.804f,0},{-2131.570f,-5715.080f,0},{-2174.138f,-5674.635f,0},
        {-2272.939f,-5508.980f,1},{-2364.803f,-5588.896f,1},{-2430.594f,-5673.134f,1},
        {-2424.858f,-5867.774f,0},{-2532.410f,-5946.486f,0},{-2515.479f,-6012.058f,0},
        {-2477.405f,-6121.519f,2},{-2566.402f,-6238.235f,2},{-2655.993f,-6355.917f,2},
        {-2782.817f,-6199.292f,3},
        {-2957.352f,-6493.280f,0},{-3156.176f,-6572.124f,0},{-3201.471f,-6672.787f,0},
        {-2143.64f,-5226.41f,0},  // Arrow Gas forecourt (medical).
        {-2003.62f,-5352.98f,4}}; // 24/7.
    for(const auto& s:survey)
        if(std::hypot(point.x-s.x,point.y-s.y)<1.f) return &roads[s.road];
    return nullptr;
}
// "Arrow Gas / Route 1" already names its road; don't announce a second one.
inline bool away(const TownCall& call){
    return stateShop(call.destination) || std::any_of(std::begin(stateRoads),std::end(stateRoads),
        [&](const Road& r){return same(r.site.point,call.destination);});
}
inline const NearStreet* offerStreet(const TownCall& call){
    return std::wstring_view(call.location)==L"Arrow Gas / Route 1"?nullptr:nearStreet(call.destination);
}
} // namespace dispatchSites
// Follow-up stops use the same surveyed town locations as the first response.
inline constexpr TownCall coolerReturn{"KL-COLD-2", "Dispatch - marina handoff", {-2538.6f,-5858.3f}, L"Brian's marina",
    L"The deckhand is waiting by the marina entrance.", L"Meet the deckhand at the marina entrance.",
    L"The deckhand reads the ferry sticker and describes the dent under the handle. Both match the clerk's receipt.",
    L"Confirm the cooler handoff", L"The deckhand confirmed collection. Dispatch closed the lost-property report.", nullptr, nullptr, nullptr, L"Speak to the deckhand"};
inline constexpr TownCall collisionWitness{"KL-SWIPE-2", "Dispatch - gas station witness", {-2151.5f,-5219.0f}, L"Arrow Gas / Route 1",
    L"The gas clerk saw the van after the collision.", L"Meet the second witness at Arrow Gas.",
    L"The clerk remembers a blue delivery van with a cracked mirror. The pump receipt fixes the time, but the plate is unreadable.",
    L"Broadcast the van description", L"Dispatch circulated the van description and linked both statements to the collision.", nullptr, nullptr, nullptr, L"Interview the gas clerk"};
inline constexpr TownCall keyDesk{"KL-KEYS-2", "Dispatch - property desk", {-2767.338f,-6233.175f}, L"Key Lento Police / front entrance",
    L"The property desk has a matching set of keys.", L"Meet the property clerk outside Key Lento Police.",
    L"The clerk checks the brass tag against the resident's description. Three keys and a faded pelican fob are on the ring.",
    L"Arrange verified collection", L"The desk held the matching keys for collection by the resident.", nullptr, nullptr, nullptr, L"Check with the property clerk"};

inline constexpr TownCall keyLentoCalls[]{
    {"KL-SHOTS","Dispatch - shots fired",dispatchSites::sites.front().point,L"Key Lento",
     L"Shots fired. Respond to the marked location.",L"Locate the marked suspects and check for injuries.",
     L"Account for all marked suspects.",L"Transmit disposition",L"Shots fired response concluded.",nullptr,nullptr,nullptr,nullptr,Incident::Shooting},
    {"KL-PURSUIT","Dispatch - stolen car",dispatchSites::sites.front().point,L"Key Lento",
     L"Stolen car reported.",L"Locate the stolen car. Keep visual contact if it flees.",
     L"Stop the fleeing driver.",L"Transmit disposition",L"Stolen car response concluded.",nullptr,nullptr,nullptr,nullptr,Incident::Pursuit},
    {"KL-ALARM","Dispatch - robbery in progress",{-2003.62f,-5352.98f},L"24/7 Supermarket",
     L"Armed robbery reported at the 24/7.",L"Approach the entrance on foot and check for a getaway car.",
     L"Account for all marked suspects.",L"Transmit disposition",L"Store alarm response concluded.",nullptr,nullptr,nullptr,nullptr,Incident::StoreAlarm},
    {"KL-FUEL", "Dispatch - fuel theft", {-2151.5f,-5219.0f}, L"Arrow Gas / Route 1", L"Fuel theft. The clerk reports a driver left without paying.",
     L"Meet the reporting clerk at the station entrance on Route 1.",
     L"The clerk has a receipt with the pump number, sale time and unpaid amount.",
     L"Log unpaid fuel sale", L"Dispatch logged the fuel theft for follow-up."},
    {"KL-SHOP", "Dispatch - shoplifting", {-2003.62f,-5352.98f}, L"24/7 Supermarket", L"Shoplifting report. A customer left with unpaid groceries.",
     L"Use the Key Lento 24/7 entrance. The manager is the reporting party.",
     L"The manager has an itemized list and confirms the customer has left.",
     L"File store loss report", L"Dispatch attached the store's list to the theft report."},
    {"KL-ATM", "Dispatch - wallet theft", {-2003.62f,-5352.98f}, L"ATM at the 24/7", L"Wallet theft. The caller saw a possible suspect near the store entrance.",
     L"Go to the 24/7 entrance. Approach the marked ATM subject on foot.",
     L"The caller identified a possible suspect. Request the store's ATM footage.",
     L"Request footage retention", L"Dispatch logged the witness account and the footage request."},
    {"KL-HOME", "Dispatch - porch theft", {-2351.5f,-5530.0f}, L"Homes near Jason's starter house", L"Package theft. A resident saw a parcel taken from their porch.",
     L"Go to the residential street by Jason's Key Lento house. Use the street-side approach.",
     L"The resident has the delivery time and a doorbell recording of the missing parcel.",
     L"Log resident's statement", L"Dispatch recorded the parcel description and the resident's statement."},
    {"KL-DOCK", "Dispatch - marina vandalism", {-2538.6f,-5858.3f}, L"Brian's marina", L"Vandalism. A boat owner found fresh damage at the dock.",
     L"Head to the land entrance to Brian's marina in Key Lento.",
     L"The owner found a broken rail this morning. The marina manager can confirm the last inspection.",
     L"File property damage report", L"Dispatch recorded the damage and the marina contact."},
    {"KL-TOW", "Dispatch - breakdown", {-2151.5f,-5219.0f}, L"Arrow Gas / forecourt exit", L"Disabled vehicle. A motorist reports a breakdown at the station exit.",
     L"Go to Arrow Gas on Route 1 in Key Lento. Approach the forecourt exit.",
     L"Check the marked vehicle on foot, or pass the driver's account to the tow desk if no vehicle is visible.",
     L"Request tow", L"Dispatch has relayed the tow request."},
    {"KL-COLD", "Dispatch - missing cooler", {-2003.62f,-5352.98f}, L"24/7 Supermarket", L"Lost medical cooler. A clerk found an insulated bag after the ferry crew left.",
     L"Meet the reporting clerk at the 24/7 entrance.", L"The sealed cooler has a ferry sticker. A deckhand called from the marina and offered to identify it.",
     L"Follow the marina lead", L"", &coolerReturn, L"Arrange pickup at the store",
     L"The clerk secured the cooler and dispatch gave the deckhand the store pickup details.", L"Speak to the store clerk"},
    {"KL-SWIPE", "Dispatch - parked car collision", {-2538.6f,-5858.3f}, L"Brian's marina", L"Hit-and-run at the marina. A parked car was sideswiped during unloading.",
     L"Meet the owner at the marina entrance.", L"The owner found blue paint on the door. A fuel receipt puts a possible witness at Arrow Gas.",
     L"Interview the gas clerk", L"", &collisionWitness, L"File the owner's statement",
     L"Dispatch filed the parked-car damage report. The gas-station witness remains a follow-up lead.", L"Take the owner's statement"},
    {"KL-KEYS", "Dispatch - missing keys", {-2351.5f,-5530.0f}, L"Starter house / residential street", L"Missing keys. A resident thinks someone took them from the porch.",
     L"Meet the resident on the street outside the starter house.", L"The resident describes a pelican fob. Dispatch has a found-property entry with the same description.",
     L"Check the property desk", L"", &keyDesk, L"Give the resident the case number",
     L"Dispatch linked both reports. The resident will contact the property desk directly.", L"Interview the resident"},
    {"KL-MED","Dispatch - medical assist",{-2143.64f,-5226.41f},L"Arrow Gas / forecourt",
     L"A motorist feels faint after waiting in the heat. The clerk has called for help.",
     L"Meet the patient on the Arrow Gas forecourt and request EMS from beside them.",
     L"Stay with the marked patient while the ambulance responds.",L"Transmit patient disposition",
     L"Medical assist concluded.",nullptr,nullptr,nullptr,nullptr,Incident::Medical},
    {"KL-STAB","Dispatch - stabbing",dispatchSites::sites.front().point,L"Key Lento",
     L"Caller reports a person attacking pedestrians with a knife.",L"Find the marked suspect and check on injured civilians.",
     L"Resolve the incident and request EMS for casualties.",L"Transmit disposition",L"Stabbing response concluded.",
     nullptr,nullptr,nullptr,nullptr,Incident::Stabbing},
    {"KL-FIGHT","Dispatch - fight",dispatchSites::sites.front().point,L"Key Lento",
     L"Caller reports a fight in the street. No weapons seen.",L"Find the marked person and stop the fight.",
     L"Freeze the attacker, check on the others and ask who saw it.",L"Transmit disposition",L"Fight call concluded.",
     nullptr,nullptr,nullptr,nullptr,Incident::Fight},
    {"KL-SUSP","Dispatch - suspicious person",dispatchSites::sites.front().point,L"Key Lento",
     L"Caller reports a person looking into parked cars.",L"Find the marked person and find out what they are doing.",
     L"Freeze them, then talk or search. Let them go if you find nothing.",L"Transmit disposition",L"Suspicious person call concluded.",
     nullptr,nullptr,nullptr,nullptr,Incident::Suspicious},
    // The stolen car scene with another report and charge.
    {"KL-HITRUN","Dispatch - hit and run",dispatchSites::sites.front().point,L"Key Lento",
     L"Hit and run reported.",L"Locate the reported car. Keep visual contact if it flees.",
     L"Stop the driver who left the crash.",L"Transmit disposition",L"Hit and run response concluded.",nullptr,nullptr,nullptr,nullptr,Incident::Pursuit},
    {"KL-OFFICER","Dispatch - officer down",dispatchSites::sites.front().point,L"Key Lento",
     L"Officer down. Shots fired at a patrol unit. All units respond.",L"Backup is on the way. Take cover and stop the shooters.",
     L"Account for all marked suspects and get EMS to the officer.",L"Transmit disposition",L"Officer down response concluded.",nullptr,nullptr,nullptr,nullptr,Incident::Shooting},
    {"KL-FLORIDA","Dispatch - man with a machine gun",dispatchSites::sites.front().point,L"Key Lento",
     L"Caller reports a man firing a machine gun at anyone he sees.",L"Take cover. He has a heavy weapon and body armor.",
     L"Stop the gunman and check on the injured.",L"Transmit disposition",L"Machine gun call concluded.",nullptr,nullptr,nullptr,nullptr,Incident::Shooting},
    {"KL-CHASE","Dispatch - assist on a pursuit",dispatchSites::sites.front().point,L"Key Lento",
     L"A unit is chasing a car and needs help.",L"Join the pursuit. Keep visual contact.",
     L"Stop the fleeing driver.",L"Transmit disposition",L"Pursuit assist concluded.",nullptr,nullptr,nullptr,nullptr,Incident::Pursuit},
    {"KL-RAGE","Dispatch - road rage",dispatchSites::sites.front().point,L"Key Lento",
     L"Two drivers crashed and are now fighting in the road.",L"Find the marked person and stop the fight.",
     L"Freeze the attacker, check on the other driver and clear the cars.",L"Transmit disposition",L"Road rage call concluded.",nullptr,nullptr,nullptr,nullptr,Incident::Fight},
    {"KL-DRUGS","Dispatch - drug deal",dispatchSites::sites.front().point,L"Key Lento",
     L"Caller saw two people trading something for cash on the street.",L"Approach quietly. They may run when they see you.",
     L"Freeze and search both people. Check the ground for anything they dropped.",L"Transmit disposition",L"Drug call concluded.",nullptr,nullptr,nullptr,nullptr,Incident::Drugs},
    {"KL-DOMESTIC","Dispatch - domestic disturbance",dispatchSites::sites.front().point,L"Key Lento",
     L"Neighbors hear shouting between two people. One may be hurt.",L"Talk to both people, look at the evidence, then decide.",
     L"Arrest the person who did it, or leave with no arrest.",L"Transmit disposition",L"Domestic call concluded.",nullptr,nullptr,nullptr,nullptr,Incident::Domestic},
    {"KL-WELFARE","Dispatch - welfare check",dispatchSites::sites.front().point,L"Key Lento",
     L"A relative has not heard from someone and asks for a check.",L"Find the marked person and see if they are okay.",
     L"Get them the help they need.",L"Transmit disposition",L"Welfare check concluded.",nullptr,nullptr,nullptr,nullptr,Incident::Welfare},
    {"KL-CRISIS","Dispatch - person in crisis",dispatchSites::sites.front().point,L"Key Lento",
     L"Caller is worried about a person who is alone and very upset.",L"Walk up slowly, keep your weapon away and give them space.",
     L"Talk with them until help arrives.",L"Transmit disposition",L"Crisis call concluded.",nullptr,nullptr,nullptr,nullptr,Incident::Crisis},
    {"KL-CRASH","Dispatch - crash with a trapped driver",dispatchSites::sites.front().point,L"Key Lento",
     L"Car crash. The driver is trapped inside.",L"Reach the car, check the driver and free the door.",
     L"Request EMS and stay with the driver.",L"Transmit disposition",L"Crash response concluded.",nullptr,nullptr,nullptr,nullptr,Incident::Crash},
    {"KL-ASSIST","Dispatch - assist on a traffic stop",dispatchSites::sites.front().point,L"Key Lento",
     L"An officer asks for a second unit on a traffic stop.",L"Park behind the patrol car and talk to the officer.",
     L"Back up the officer until the stop is over.",L"Transmit disposition",L"Traffic stop assist concluded.",nullptr,nullptr,nullptr,nullptr,Incident::Assist},
    {"KL-FELONY","Dispatch - assist on a felony stop",dispatchSites::sites.front().point,L"Key Lento",
     L"An officer stopped a wanted driver at gunpoint and needs help.",L"Take cover beside the patrol car and talk to the officer.",
     L"Order the driver out and take them into custody.",L"Transmit disposition",L"Felony stop concluded.",nullptr,nullptr,nullptr,nullptr,Incident::Assist},
    {"KL-MUG","Dispatch - street robbery",dispatchSites::sites.front().point,L"Key Lento",
     L"A person is being robbed at gunpoint on the street.",L"Approach carefully. The robber is armed.",
     L"Stop the robber and check on the victims.",L"Transmit disposition",L"Street robbery call concluded.",nullptr,nullptr,nullptr,nullptr,Incident::Mugging},
    {"KL-JACK","Dispatch - carjacking",dispatchSites::sites.front().point,L"Key Lento",
     L"A driver was forced out of their car. The suspect is driving away.",L"Keep visual contact with the stolen car.",
     L"Stop the carjacker.",L"Transmit disposition",L"Carjacking response concluded.",nullptr,nullptr,nullptr,nullptr,Incident::Pursuit}
};

inline constexpr bool isShopRobbery(std::string_view id){return id=="KL-ALARM";}
inline constexpr bool isHitAndRun(std::string_view id){return id=="KL-HITRUN";}
inline constexpr bool isPursuitAssist(std::string_view id){return id=="KL-CHASE";}
inline constexpr bool isOfficerDown(std::string_view id){return id=="KL-OFFICER";}
inline constexpr bool isFloridaMan(std::string_view id){return id=="KL-FLORIDA";}
inline constexpr bool isRoadRage(std::string_view id){return id=="KL-RAGE";}
inline constexpr bool isCarjacking(std::string_view id){return id=="KL-JACK";}
inline constexpr bool isFelonyStop(std::string_view id){return id=="KL-FELONY";}

// Every point a call could be drawn at from here, with its height.
inline std::vector<gps::Position> callPoints(gps::Point here) {
    std::vector<gps::Position> out;
    auto add=[&](gps::Point p,float z){const auto m=dispatchSites::metres(p,here);if(m>=90.f && m<=dispatchSites::callFar)out.push_back({p.x,p.y,z});};
    for(const auto& s:dispatchSites::sites) add(s.point,s.z);
    for(const auto& s:dispatchSites::shopExits) add(s.point,s.z);
    for(const auto& r:dispatchSites::stateRoads) add(r.site.point,r.site.z);
    for(const auto& s:dispatchSites::stateShops) add(s.site.point,s.site.z);
    for(const auto& call:keyLentoCalls) if(call.incident==Incident::StoreAlarm) add(call.destination,4.f); // Key Lento's 24/7, at street level
    return out;
}

inline const TownCall* townStopById(std::string_view id) {
    for(const auto& call:keyLentoCalls) {
        if(id==call.id) return &call;
        if(call.followUp && id==call.followUp->id) return call.followUp;
    }
    return nullptr;
}

class TownDispatch {
public:
    explicit TownDispatch(unsigned seed=std::random_device{}()):rng(seed){}
    // Random offers draw only enabled types. Callers check anyEnabled() first;
    // with none enabled this returns the unchanged active() call. Away from Key Lento, types with no
    // scene near the officer wait, unless they are the only ones enabled.
    const TownCall& offer(std::optional<gps::Point> here={}) {
        if(!anyEnabled()) return active();
        const bool away=here && !dispatchSites::inTown(*here);
        auto reachable=[&](Incident type){
            if(type==Incident::Medical) return !here || dispatchSites::inRange(townStopById("KL-MED")->destination,*here);
            return !away || type!=Incident::StoreAlarm || dispatchSites::anyInRange(dispatchSites::stateShops,*here);
        };
        const bool nearby=std::any_of(std::begin(keyLentoCalls),std::end(keyLentoCalls),
            [&](const TownCall& call){return enabled(call.incident) && reachable(call.incident);});
        auto allowed=[&](size_t index){
            const auto type=keyLentoCalls[index].incident;
            return enabled(type) && (!nearby || reachable(type));
        };
        // A deck shuffled out of town lacks the types that waited, and the other way around.
        if(std::exchange(deckAway,away)!=away) cursor=count;
        // Skip entries disabled after this deck was shuffled; rebuild when it runs out.
        while(cursor<count && !allowed(order[cursor])) ++cursor;
        if(cursor==count) {
            count=0;
            for(size_t i=0;i<std::size(keyLentoCalls);++i)
                if(keyLentoCalls[i].incident!=Incident::Report && allowed(i)) order[count++]=i;
            std::shuffle(order.begin(),order.begin()+count,rng);
            cursor=0;
        }
        if(order[cursor]==current)
            for(size_t next=cursor+1;next<count;++next)
                if(allowed(order[next])){std::swap(order[cursor],order[next]);break;}
        choose(order[cursor++],here);
        return active();
    }
    // Automatic and random offers only. An explicit choose() is never filtered.
    void setEnabled(Incident type,bool on){ if(type!=Incident::Report) enabledTypes[size_t(type)]=on; }
    bool enabled(Incident type) const { return type!=Incident::Report && enabledTypes[size_t(type)]; }
    bool anyEnabled() const {
        for(const auto& call:keyLentoCalls) if(enabled(call.incident)) return true;
        return false;
    }
    bool choose(size_t index,std::optional<gps::Point> here={}) {
        if(index>=std::size(keyLentoCalls) || keyLentoCalls[index].incident==Incident::Report) return false;
        current=index;
        chosen=keyLentoCalls[index];
        auto type=chosen.incident;
        const bool away=here && !dispatchSites::inTown(*here);
        // Key Lento's own three shop scenes come first. From the far end of town none may be in range.
        auto scenePoint=[&](size_t s){return s?dispatchSites::shopExits[s-1].point:keyLentoCalls[index].destination;};
        auto sceneInRange=[&](size_t s){return !here || dispatchSites::inRange(scenePoint(s),*here);};
        const bool otherShop=away || (!sceneInRange(0) && !sceneInRange(1) && !sceneInRange(2) &&
            dispatchSites::anyInRange(dispatchSites::stateShops,*here));
        // At the edge of town every town point can be a long way round.
        const bool streets=away || (here && std::none_of(dispatchSites::sites.begin(),dispatchSites::sites.end(),[&](const dispatchSites::Site& s){return dispatchSites::inRange(s.point,*here);}));
        if(streets && onStreet(type)){
            // People gather on busy streets. A car can be on any road.
            const bool busy=type!=Incident::Pursuit && type!=Incident::Crash && type!=Incident::Assist && std::any_of(std::begin(dispatchSites::stateRoads),std::end(dispatchSites::stateRoads),
                [&](const dispatchSites::Road& r){return r.busy && dispatchSites::inRange(r.site.point,*here) && dispatchSites::fresh(r,lastRoad);});
            const auto& road=dispatchSites::drawNear(dispatchSites::stateRoads,*here,lastRoad,rng,
                [busy](const dispatchSites::Road& r){return !busy || r.busy;});
            chosen.destination=road.site.point;
            chosen.location=dispatchSites::stateAreas[road.area];
        } else if(onStreet(type)){
            auto& rotation=rotations[size_t(type)];
            auto site=rotation.draw(rng);
            // Keep the rotation, skipping points out of range. With none in range, any will do.
            for(size_t skip=1;here && skip<2*dispatchSites::sites.size() && !dispatchSites::inRange(dispatchSites::sites[site].point,*here);++skip)
                site=rotation.draw(rng);
            chosen.destination=dispatchSites::sites[site].point;
            chosen.location=site==0?L"Arrow Gas / Route 1":L"Key Lento";
        }
        // Roll once per offer. Reopening the radio or retrying a spawn must never reroll it.
        if(type==Incident::Pursuit){
            chosen.carIndex=std::uniform_int_distribution<unsigned>(0,unsigned(stolen::cars.size()-1))(rng);
            auto name=[](const wchar_t* what){
                std::array<std::wstring,stolen::cars.size()> text;
                for(size_t i=0;i<text.size();++i)
                    text[i]=std::wstring(what)+L" reported. Look for the "+stolen::cars[i].name+L".";
                return text;
            };
            static const auto thefts=name(L"Stolen car"),crashes=name(L"Hit and run"),chases=name(L"Unit in pursuit"),jacked=name(L"Carjacking");
            chosen.report=(isHitAndRun(chosen.id)?crashes:isPursuitAssist(chosen.id)?chases:isCarjacking(chosen.id)?jacked:thefts)[chosen.carIndex].c_str();
        } else if(type==Incident::StoreAlarm && otherShop){
            const auto& shop=dispatchSites::drawNear(dispatchSites::stateShops,*here,lastShop,rng,[](const auto&){return true;});
            chosen.destination=shop.site.point;
            chosen.location=shop.name;
            chosen.report=shop.kind==dispatchSites::ShopKind::Gas?L"Armed robbery at a gas station. Suspects seen outside.":
                shop.kind==dispatchSites::ShopKind::Food?L"Armed robbery at a restaurant or bar. Suspects seen outside.":
                L"Armed robbery at a store. Suspects seen outside.";
            chosen.approach=L"Suspects are outside. Watch for a runner or an armed standoff.";
            chosen.actorCount=std::uniform_int_distribution<unsigned>(1,3)(rng);
        } else if(type==Incident::StoreAlarm){
            const auto scenes=dispatchSites::shopExits.size()+1;
            auto scene=nextShop;
            for(size_t skip=1;skip<scenes && !sceneInRange(scene);++skip) scene=(scene+1)%scenes;
            nextShop=(scene+1)%scenes;
            if(scene){
                chosen.destination=dispatchSites::shopExits[scene-1].point;
                // offerStreet() adds the surveyed road to both. Don't name a second one here.
                chosen.location=scene==1?L"Arrow Gas / forecourt":L"Flip Flop House";
                chosen.report=scene==1?L"Robbery at Arrow Gas. Suspects seen on the forecourt.":
                    L"Robbery at Flip Flop House. Suspects seen outside.";
                chosen.approach=L"Intercept the suspects outside. Watch for a runner on foot.";
            }
            chosen.actorCount=std::uniform_int_distribution<unsigned>(1,3)(rng);
        } else if(type==Incident::Shooting){
            chosen.actorCount=isFloridaMan(chosen.id)?1u:std::uniform_int_distribution<unsigned>(isOfficerDown(chosen.id)?2u:1u,isOfficerDown(chosen.id)?4u:dispatchSites::maxShooters)(rng);
        }
        return true;
    }
    // Something the officer comes across on patrol, not a dispatch offer: close by, but not in view yet.
    bool encounter(gps::Point here) {
        static constexpr std::string_view kinds[]{"KL-MUG","KL-JACK","KL-RAGE","KL-DRUGS","KL-FIGHT"};
        std::vector<size_t> on;
        for(size_t i=0;i<std::size(keyLentoCalls);++i)
            if(enabled(keyLentoCalls[i].incident) && std::find(std::begin(kinds),std::end(kinds),keyLentoCalls[i].id)!=std::end(kinds))on.push_back(i);
        if(on.empty()) return false;
        const size_t index=on[std::uniform_int_distribution<size_t>(0,on.size()-1)(rng)];
        std::vector<std::pair<gps::Point,const wchar_t*>> spots;
        auto add=[&](gps::Point p,const wchar_t* area){const auto m=dispatchSites::metres(p,here);if(m>=90.f && m<=320.f && dispatchSites::drive(p,here)<=640.f)spots.push_back({p,area});};
        if(dispatchSites::inTown(here))for(const auto& s:dispatchSites::sites)add(s.point,L"Key Lento");
        else for(const auto& r:dispatchSites::stateRoads)add(r.site.point,dispatchSites::stateAreas[r.area]);
        if(spots.empty() || !choose(index,here)) return false;
        const auto& spot=spots[std::uniform_int_distribution<size_t>(0,spots.size()-1)(rng)];
        chosen.destination=spot.first;chosen.location=spot.second;
        return true;
    }
    // The place was drawn when the call was offered. Answered later, the officer can already be standing on it, and
    // the scene would appear in front of them. The same call then moves to another street. Fixed places stay.
    bool moveAway(gps::Point here) {
        const auto type=chosen.incident;
        if(!onStreet(type)) return false;
        if(dispatchSites::metres(chosen.destination,here)>=dispatchSites::callClose) return false;
        const auto before=chosen;
        if(!choose(current,here)) return false;
        chosen.carIndex=before.carIndex;chosen.report=before.report;chosen.actorCount=before.actorCount;
        return !dispatchSites::same(chosen.destination,before.destination);
    }
    const TownCall& active() const { return chosen; }
private:
    std::array<size_t,std::size(keyLentoCalls)> order{};
    size_t count=0,cursor=0;
    bool deckAway=false;
    size_t current=std::size(keyLentoCalls);
    // Menu previews can ask for active() before the first offer.
    TownCall chosen=keyLentoCalls[0];
    std::array<dispatchSites::Rotation,size_t(Incident::Count)> rotations{};
    std::array<bool,size_t(Incident::Count)> enabledTypes=[]{std::array<bool,size_t(Incident::Count)> on;on.fill(true);return on;}();
    size_t nextShop=0;
    const dispatchSites::Road* lastRoad=nullptr;
    const dispatchSites::Shop* lastShop=nullptr;
    std::mt19937 rng;
};

