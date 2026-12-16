#pragma once
#include "types.h"
#include <vector>

namespace fleet {
inline constexpr uint64_t keyLentoOfficer=0x48fa43a3052a9f80ull;
// s_f_x_kl_policedispatch_00, listed in both the ViceMenu and Kerosene ped
// catalogs. Ped model key, not a native. Female KLPD outfit source for Cop Lucia.
inline constexpr uint64_t keyLentoFemaleOfficer=0x36cb5213a45139f9ull;
// Xbox 1.0.2.1 carvariations, Stanier G2 configuration 6 and Buffalo 6 configuration 3.
// Only entries with matching mod definitions. The light bar and livery must both read back.
// Factory police versions from the GTA VI vehicleinfo preset catalog (Kerosene data/vehicles.txt).
struct Trim { uint64_t model; const wchar_t* label; unsigned preset; unsigned livery; std::vector<unsigned> parts; unsigned bar=0xb7ec0dd7; };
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
inline constexpr unsigned emergencySlot=0x2964c66a,keyLentoLights=0x7e6c0562;
// Factory station units in Test 23/26 (Lowline) and Test 28 (Montagne).
// The trainer's SUV base has different wheels and no Key Lento decal.
inline constexpr unsigned stationPaint=0x07446f7b,stationSpecular=0xbe2ab100,stationRim=0x82a28e34;
inline constexpr bool keyLentoMontagne(unsigned decal){
    for(auto part:montagneDecals)if(part==decal)return true;
    return false;
}
// Kerosene's spawnable Montagne base. None of the Series X default preset
// part lists contains a Key Lento Montagne decal.
inline const Trim montagne{0xab8a9425d879b1c4ULL,L"Police Montagne",0xb6213fb3,montagneDecals[0],
    {0x07a3f7c0,0x009a9996,0x7ce5ed10,0xfb34bc59,0x9b0d2c20,0xabafccff,0xad78e3e0,0x56da48e9,
     0xa2f413d8,0xeb30aafb,montagneDecals[0],keyLentoLights,0xa20f4fc3,0xbae6a806,0x454727a6,0x105dbed7,0xb7ec0dd7,0xecc1b775}};
inline unsigned stationDecal(const Trim& kit){
    return kit.model==montagne.model?stationMontagneDecal:kit.livery;
}
inline const std::vector<unsigned>& liveries(const Trim& car) {
    static const std::vector<unsigned> choices[]{
        {0x162ff782,0x4e51be6b,0x7f8bc244,0x4ae8bda5,0x7d06b144,0x28ceab33,0xd5ea6f54,0x508943c6},
        {0xdec09781,0x0a172919,0x86cffc62,0x5d43f1b3,0x5ea3a9cd,0xc75b90ff,0x92b1ce13,0x4ca7e552,0x6f2526ce,0x6dfd4c93,0x72d53508,0x9802b596,0x66dfaba4,0x15812d94,0x1783622f,0x5dcfe7a8,0x879f5e11,0x21690d0c,0xf4d6b6b1,0x85480e2f,0x7b14eee9,0x9962a01c,0x4341ecaf,0xc5eb98f0},
        {0xe94e2194,0x7ebe88d0,0x99b774ca,0x05945925,0x888559ca,0x2345c806,0xcf9815d3},
        {0x43d8da44,0x71eb6445,0x6f1a2174,0x9f9301ad,0x3d690294,0xfec0d8ca,0xab9c92fd,0x8e65deb6,0x6314f401,0x66413f71,0xb692b4df,0x87e79dd1,0x95751f71,0x02e0f0ad,0x85f2ab67,0xf8c22680}
    };
    for(size_t i=0;i<3;++i) if(marked[i].model==car.model) return choices[i];
    return choices[3];
}
inline const Trim* trim(uint64_t model) {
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
    if(car.model==marked[0].model) return 0x82a28e34;
    return car.model==montagne.model?0xad78e3e0:0x9f2e474b;
}
}
