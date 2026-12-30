#pragma once
#include "types.h"
#include "agency.hpp"
#include <algorithm>
#include <utility>
#include <vector>

namespace fleet {
inline constexpr uint64_t keyLentoOfficer=agency::list[agency::keyLento].male;
// s_f_x_kl_policedispatch_00, listed in both the ViceMenu and Kerosene ped
// catalogs. Ped model key, not a native. Female KLPD outfit source for Cop Lucia.
inline constexpr uint64_t keyLentoFemaleOfficer=agency::list[agency::keyLento].female;
// Xbox 1.0.2.1 carvariations, Stanier G2 configuration 6 and Buffalo 6 configuration 3.
// Only entries with matching mod definitions. The light bar and livery must both read back.
// Factory police versions from the GTA VI vehicleinfo preset catalog (Kerosene data/vehicles.txt).
inline constexpr unsigned emergencySlot=0x2964c66a,keyLentoLights=0x7e6c0562;
// Factory station units in Test 23/26 (Lowline) and Test 28 (Montagne).
// The trainer's SUV base has different wheels and no Key Lento decal.
inline constexpr unsigned stationPaint=0x07446f7b,stationSpecular=0xbe2ab100,stationRim=0x82a28e34;
// The black layers of paint preset 66467c5d (data.rpf@1c396010, the table that gives the white ones).
inline constexpr unsigned stationBlack=0xcd483452,blackSpecular=0xd063ced8;
// What a department's cars are painted: colour layer, specular layer (0: not checked) and the preset that installs both.
struct Finish { unsigned layer,specular,preset; const wchar_t* name; };
inline constexpr Finish white{stationPaint,stationSpecular,0xec172ba9,L"white"},black{stationBlack,blackSpecular,0x66467c5d,L"black"},
    // Belville. A parked one read another specular (3B29F9C1), so only the colour is checked.
    sage{0x05a3b9be,0,0xf057cf86,L"sage"},
    chalk{0x75c3687d,0x2748e9f1,0xc8265b41,L"chalk"},
    // Nearly every parked Lummox car (25 Dec). Leonard green is on the game's own Leonard Montagne and has white doors: leonardDoors.
    lummox{0x8c773885,0,0xa50ab1dc,L"sheriff black"},leonardGreen{0x13ac6127,0,0xaa7866e1,L"dark green"},
    // The two paints the municipal police motorcycles come in (FFR - Motorcycle units for Claude.md).
    riderA{0x8260e7e2,0x82c0cea7,0x47de35d4,L"motorcycle paint A"},riderB{0xe57d2029,0x3c8e18e3,0x44d5621d,L"motorcycle paint B"};
inline constexpr uint64_t policeBike=0x9e726dffc8d22decull; // Western Sovereign 107: no roof bar, own wheels, own siren, one passenger
struct Trim { uint64_t model; const wchar_t* label; unsigned preset; unsigned livery; std::vector<unsigned> parts; unsigned bar=0xb7ec0dd7;
    unsigned rim=stationRim,lights=keyLentoLights; // fitted on station units
    std::vector<std::pair<unsigned,unsigned>> base{}; // slot, part: a police base fitted part by part
    unsigned agency=0; const Finish* finish=&white; // set on the cars in fleet-agencies.hpp only
    unsigned paint()const{return finish->layer;}
    bool bike()const{return model==policeBike;}
    unsigned siren()const{return bike()?0xdf00dd2cu:0xe98f6ca0u;} };
inline const Trim marked[]{
    {0xe72c86983fef4c16ULL,L"Key Lento Police Lowline",0x25a217e7,0x4e51be6b,
        {0x964a9dd9,0xfd9bdb81,0xb980334c,0x84d34f89,0xabafccff,0x82a28e34,0x56544852,
         0xb4172a23,0x4e51be6b,0xa20f4fc3,0xbae6a806,0x454727a6,0x105dbed7,0xb7ec0dd7,0x6a19498d}},
    {0xbf0a70c52349c98fULL,L"Stanier G2 patrol",0x8bde041c,0x86cffc62,
        {0x8b99f1d5,0x9f2e474b,0x56544852,0xb7ec0dd7,0xcc3b7d09,0xabafccff,0x53090e84,0xae79a167,
         0x84d34f89,0x86008e67,0x86cffc62,0xe367c789,0x00d34c67,0x6714c937,0xa20f4fc3}},
    {0x006fb8715d528caeULL,L"Buffalo patrol",0x845c4327,0x888559ca,
        {0xb1044309,0xd50a2e64,0x00d34c67,0x9f2e474b,0x56544852,0xcc3b7d09,0x888559ca,0xa20f4fc3,
         0xbae6a806,0x454727a6,0xb7ec0dd7,0x6a19498d}}
};
// Series X Lowline variant 5 has the same Key Lento decal and light bar as
// variant 2 with a different factory parts set. Test 12 spawned variant 2 black.
inline constexpr unsigned alternateLowline=0xf8c7de61u;
inline constexpr unsigned roofBar=0xb7ec0dd7;
// Series X Livery-options.csv: only these Montagne decals share 279f0466f19bb39e,
// 4fbbf5eed3fff666 and f49cb5209a5bd220 with the station Lowline 4e51be6b.
// Model e1b7c320 part groups 16–19 pair them with the same emergency light
// module. The first decal is available in all four groups.
inline constexpr unsigned stationMontagneDecal=0xfec0d8ca;
inline constexpr unsigned montagneDecals[]{0x3d690294,stationMontagneDecal,0xab9c92fd,0x8e65deb6};
inline constexpr bool keyLentoMontagne(unsigned decal){
    for(auto part:montagneDecals)if(part==decal)return true;
    return false;
}
// Kerosene's spawnable Montagne base. None of the Series X default preset
// part lists contains a Key Lento Montagne decal.
inline const Trim montagne{0xab8a9425d879b1c4ULL,L"Police Montagne",0xb6213fb3,montagneDecals[0],
    {0x07a3f7c0,0x009a9996,0x7ce5ed10,0xfb34bc59,0x9b0d2c20,0xabafccff,0xad78e3e0,0x56da48e9,
     0xa2f413d8,0xeb30aafb,montagneDecals[0],keyLentoLights,0xa20f4fc3,0xbae6a806,0x454727a6,0x105dbed7,0xb7ec0dd7,0xecc1b775}};
inline constexpr unsigned secondLivery=0x46268fee; // stripes and other civilian designs, beside the main livery slot: the game picks one at random at every spawn
// Hamlet PD - motor pool.md: factory configuration 16 (Stanier) and 2 (Granger, livery and badge added).
// base: what those configurations and the Hamlet decal groups have and a fresh car of the model may not.
inline const Trim hamlet[]{
    {0xbf0a70c52349c98fULL,L"Hamlet Stanier G2",0x2ca274de,0xdec09781,
        {0xabafccff,0xb980334c,0xcc3b7d09,0x53090e84,0x84d34f89,0x86008e67,0x00d34c67,0x6714c937,0xa20f4fc3,
         0x56544852,0xdec09781,0xb7ec0dd7,0x9f2e474b},0xb7ec0dd7,0x9f2e474b,0xeceabcd5,
        // Ram bar, then the factory rim colours, paint types and speculars.
        {{0x7057084c,0xd59c6ac4},{0x8ac08784,0x9d6d6b4c},{0x5dea4cac,0xbbde1e93},{0x838441f1,0x9aead1e9},
         {0xb4e0aa5f,0x502b23b2},{0x815f9aad,0x5f4312f0},{0xdb0d6047,0xf805cc9d},{0x4fdcec19,0x617dbd98},
         {0xdd63a61f,0x5d8c1f93},{0x37f76518,0x7164e020},
         // The laptop needs both: an interior with its mount, and the police interior extras.
         {0x216993ea,0x6714c937},{0x41842dc9,0x9ccd770e},
         // The rest of the police build. A fresh spawn is a random civilian car, so every slot that varies is set;
         // 0: the police build has nothing there.
         {0xd418625e,0x86008e67},{0xe6190438,0x00d34c67},{0xee557cc2,0x53090e84},{0xc98dbea6,0x84d34f89},
         {0x08c08bc7,0xa20f4fc3},{0xde13880b,0xcc3b7d09},{0x814a6407,0xabafccff},{0xe2f7859b,0xb980334c},
         {0xbc96a7e5,0},{0x7029e21b,0},{0x8d48fd33,0},{0x659da09b,0},{0xf7df3bd4,0},{0x707a6c65,0},{0x6e5e9918,0},
         {0xa239ac32,0x403f7765},{0xa3f3538a,0},{0x74d5e091,0},{0xee6777a4,0},{0x8a28644c,0},{0x3932473b,0},{0x07be9004,0},
         {0x981b6345,0},{0x574ac2cd,0},{0xae6293fd,0},{0x0151fe4d,0},{0xe9e16d84,0},{0x6ae72f96,0},{secondLivery,0}}},
    {0x1226efafee3cce80ULL,L"Hamlet Granger",0xf6263cca,0xb9bb6f73,{0xb9bb6f73,0xf0e3409f,0x9f2e474b},0,0x9f2e474b,0xeceabcd5,
        {{0x3f7f3587,0xf0e3409f},{0x5fbd8e4d,0x9f2e474b},{0x216993ea,0xad3eaeb5},{0x41842dc9,0},{0xd628c6ad,0x76e54f28},
         {0xde13880b,0xa2f413d8},{0xa239ac32,0xf6f10845},{0xe6190438,0xfae7257c},
         {0x7057084c,0x1a567cae},{0x8ac08784,0x9d6d6b4c},{0x5dea4cac,0xbbde1e93},{0x838441f1,0x9aead1e9},
         // The police interior with the laptop stand. The laptop part itself faces the windscreen: mdc-screen.inc mounts one.
         // Its factory paint types belong to a black car and tinted the white one (Test 5).
         // No factory Granger has a roof bar. This one is shared by seven other police cars; the game may refuse it.
         {0x3b15e7e2,roofBar},
         // The rest of the police build, as on the Stanier.
         {0x07be9004,0x05ddec30},{0xddb76582,0x4ea635db},{0x85be39be,0x56544852},{0xd418625e,0x36146f66},
         {0x47f5fa25,0},{0x8d608ff1,0},{0x98b9b49a,0},{0xee557cc2,0},{0xc98dbea6,0},{0x814a6407,0},{0xe2f7859b,0},
         {0x6ae72f96,0},{secondLivery,0}}}
};
#include "fleet-agencies.hpp"
// The selected department's own cars, its backup car first. Key Lento has none here: marked[] and montagne.
inline std::vector<const Trim*> units(){
    const auto at=agency::selected.load();
    std::vector<const Trim*> cars;
    if(at==agency::hamlet)for(const auto& item:hamlet)cars.push_back(&item);
    else for(const auto& item:statewide)if(item.agency==at)cars.push_back(&item);
    return cars;
}
inline unsigned stationDecal(const Trim& kit){
    return kit.model==montagne.model && !kit.agency?stationMontagneDecal:kit.livery;
}
inline std::vector<unsigned> liveries(const Trim& car) {
    if(car.agency) {
        // The department's other markings on that model, after its patrol livery (Agencies - peds uniforms cars.json).
        static const std::vector<unsigned> sets[]{
            {0x92b1ce13,0x6f2526ce,0x6dfd4c93},             // Vice City Stanier: sergeant, lieutenant
            {0xb692b4df,0x87e79dd1},                        // Vice City Montagne: second livery
            {0x95751f71,0x02e0f0ad},                        // Vice-Dale Montagne: second livery
            {0x282835e9,0x2c2e888e},                        // Vice-Dale Landstalker: tactical response
            {0x6f1a2174,0xe0b8b562,0x71eb6445},             // Kelly Montagne: second livery, special response
            {0x6314f401,0xf2986de8,0xbb80d2f4},             // Leonard Montagne: the same
            {0x44acedda,0x7407a8a2,0x5204e8db},             // Mariana Granger: second livery, tactical response
            {0x68d83958,0x3b6b781f,0x806fda34,0x331dfacb},  // Lummox Granger: gold, silver, one more, special response
            {0x86cffc62,0x5d43f1b3}};                       // Lummox Stanier: second livery
        for(const auto& set:sets)if(set.front()==car.livery)return set;
        return {car.livery};
    }
    static const std::vector<unsigned> choices[]{
        {0x162ff782,0x4e51be6b,0x7f8bc244,0x4ae8bda5,0x7d06b144,0x28ceab33,0xd5ea6f54,0x508943c6},
        {0xdec09781,0x0a172919,0x86cffc62,0x5d43f1b3,0x5ea3a9cd,0xc75b90ff,0x92b1ce13,0x4ca7e552,0x6f2526ce,0x6dfd4c93,0x72d53508,0x9802b596,0x66dfaba4,0x15812d94,0x1783622f,0x5dcfe7a8,0x879f5e11,0x21690d0c,0xf4d6b6b1,0x85480e2f,0x7b14eee9,0x9962a01c,0x4341ecaf,0xc5eb98f0},
        {0xe94e2194,0x7ebe88d0,0x99b774ca,0x05945925,0x888559ca,0x2345c806,0xcf9815d3},
        {0x43d8da44,0x71eb6445,0x6f1a2174,0x9f9301ad,0x3d690294,0xfec0d8ca,0xab9c92fd,0x8e65deb6,0x6314f401,0x66413f71,0xb692b4df,0x87e79dd1,0x95751f71,0x02e0f0ad,0x85f2ab67,0xf8c22680}
    };
    static const std::vector<unsigned> granger{0xb9bb6f73,0xe360fb98}; // patrol, K-9 lettering
    if(car.model==hamlet[1].model) return granger;
    for(size_t i=0;i<3;++i) if(marked[i].model==car.model) return choices[i];
    return choices[3];
}
inline const Trim* trim(uint64_t model) {
    if(agency::selected.load()!=agency::keyLento) {
        for(const auto* item:units()) if(item->model==model) return item;
        return nullptr;
    }
    if(model==montagne.model) return &montagne;
    for(const auto& item:marked) if(item.model==model) return &item;
    return nullptr;
}
bool hasAppearance(Vehicle car);
unsigned factoryColour(Vehicle car);
bool restoreStationPaint(Vehicle car);
bool readSlot(Vehicle car,unsigned slot,unsigned& item);
std::vector<unsigned> paintCandidates(bool primaryOnly=false);
// "rims" slot in the vehicle catalog. The Lowline's captured list was its
// allowed parts; both configurations carrying its Key Lento livery specify 82a28e34.
inline unsigned stockRim(const Trim& car) {
    if(car.agency) return car.rim;
    if(car.model==marked[0].model) return 0x82a28e34;
    return car.model==montagne.model?0xad78e3e0:0x9f2e474b;
}
}
