#pragma once
#include "gps.hpp"
#include <algorithm>
#include <array>
#include <numeric>
#include <random>
#include <string_view>

// Every dispatch destination is relative to the starter town, independent of player position.
enum class Incident { Report, Shooting, Pursuit, StoreAlarm, Medical };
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
};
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
    {"KL-SHOTS","Dispatch - shots fired",{-2151.5f,-5219.f},L"Arrow Gas / Route 1",
     L"Shots fired. A caller reports a gunman on the forecourt.",L"Respond to Arrow Gas. Locate the marked gunman.",
     L"Resolve the armed encounter.",L"Transmit disposition",L"Shots fired response concluded.",nullptr,nullptr,nullptr,nullptr,Incident::Shooting},
    {"KL-PURSUIT","Dispatch - vehicle pursuit",{-2151.5f,-5219.f},L"Route 1 by Arrow Gas",
     L"A stolen Buffalo was last seen heading along Route 1 by Arrow Gas.",L"Locate the Buffalo on Route 1. Keep visual contact when it flees.",
     L"Stop the fleeing driver.",L"Transmit disposition",L"Vehicle pursuit concluded.",nullptr,nullptr,nullptr,nullptr,Incident::Pursuit},
    {"KL-ALARM","Dispatch - robbery in progress",{-2003.62f,-5352.98f},L"24/7 Supermarket",
     L"Store alarm. The clerk reports two robbers inside the 24/7.",L"Approach the entrance on foot and look inside for the robbers.",
     L"Account for both marked robbers.",L"Transmit disposition",L"Store alarm response concluded.",nullptr,nullptr,nullptr,nullptr,Incident::StoreAlarm},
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
    {"KL-ARROW","Dispatch - Arrow Gas robbery",{-2151.5f,-5219.f},L"Arrow Gas / Route 1",
     L"Robbery at Arrow Gas. The clerk reports two suspects outside by the pumps.",
     L"Approach the Arrow Gas forecourt on foot. Both suspects are outside.",
     L"Account for both marked robbers.",L"Transmit disposition",L"Arrow Gas robbery response concluded.",
     nullptr,nullptr,nullptr,nullptr,Incident::StoreAlarm}
};

inline constexpr bool isArrowRobbery(std::string_view id){return id=="KL-ARROW";}
inline constexpr bool isShopRobbery(std::string_view id){return id=="KL-ALARM" || isArrowRobbery(id);}

inline const TownCall* townStopById(std::string_view id) {
    for(const auto& call:keyLentoCalls) {
        if(id==call.id) return &call;
        if(call.followUp && id==call.followUp->id) return call.followUp;
    }
    return nullptr;
}

class TownDispatch {
public:
    const TownCall& offer() {
        if(cursor==count) {
            count=0;
            for(size_t i=0;i<std::size(keyLentoCalls);++i)
                if(keyLentoCalls[i].incident!=Incident::Report) order[count++]=i;
            std::shuffle(order.begin(),order.begin()+count,rng);
            cursor=0;
        }
        if(order[cursor]==current && cursor+1<count) std::swap(order[cursor],order[cursor+1]);
        current=order[cursor++];
        return active();
    }
    bool choose(size_t index) {
        if(index>=std::size(keyLentoCalls) || keyLentoCalls[index].incident==Incident::Report) return false;
        current=index;
        return true;
    }
    const TownCall& active() const { return keyLentoCalls[current]; }
private:
    std::array<size_t,std::size(keyLentoCalls)> order{};
    size_t count=0,cursor=0;
    size_t current=std::size(keyLentoCalls);
    std::mt19937 rng{std::random_device{}()};
};

