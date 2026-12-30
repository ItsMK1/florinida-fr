#pragma once
// The departments after Hamlet. Generated from the game's vehicle configurations (vehicles.json, Vehicle-options.csv) and the
// weighted part groups that pair each decal with its ram bar and emergency lights. Included by fleet.hpp, inside namespace fleet.
using Parts=std::vector<std::pair<unsigned,unsigned>>;
// A police body in one department's markings. fitted replaces or adds single slots of the body.
inline Trim marks(unsigned agency,const wchar_t* label,uint64_t model,Parts body,unsigned livery,unsigned bar,unsigned rim,unsigned lights,
                  const Parts& fitted={},const Finish* finish=&white){
    for(const auto& item:fitted){
        const auto at=std::find_if(body.begin(),body.end(),[&](const auto& p){return p.first==item.first;});
        if(at==body.end())body.push_back(item);else at->second=item.second;
    }
    if(std::find(body.begin(),body.end(),Parts::value_type{secondLivery,0})==body.end())body.push_back({secondLivery,0}); // Hamlet's have it
    std::vector<unsigned> parts;
    for(const auto& [slot,part]:body)if(part)parts.push_back(part);
    return {model,label,0,livery,std::move(parts),bar,rim,lights,std::move(body),agency,finish};
}
// a239ac32 and e6190438 are the licence plate and its base. Several police versions leave them out, so a car without its own
// gets the pair another version of the same model carries.
// slot, part; 0: the police version has nothing there. 9ccd770e, the laptop, is added where a configuration lacks it, as on the Stanier.
// lowline configuration 7.
inline const Parts lowlineBody{{0xd418625e,0x964a9dd9},{0x85be39be,0x56544852},{0xc98dbea6,0x84d34f89},{0x814a6407,0xabafccff},
    {0xe2f7859b,0xb980334c},{0x07be9004,0xd68406e6},{0x08c08bc7,0xa20f4fc3},{0x216993ea,0xfd9bdb81},{0x3932473b,0},{0x3dafd9ee,0x105dbed7},
    {0x6ae72f96,0x4260a2ca},{0x7057084c,0xb4172a23},{0x8a28644c,0xbae6a806},{0xa239ac32,0x65bfe5e1},{0xa3f3538a,0x454727a6},{0xde13880b,0},{0xe6190438,0x00d34c67},
    {0xee6777a4,0x6a19498d},{0x8ac08784,0x9d6d6b4c},{0x5dea4cac,0xbbde1e93},{0x838441f1,0x9aead1e9},{0xb4e0aa5f,0x80dea2ce},{0x815f9aad,0x24d289d8},
    {0xdb0d6047,0x79bd3c46},{0x4fdcec19,0x1a13bcb2},{0xdd63a61f,0x70acd1f4},{0x37f76518,0xe494ebe3},{0x41842dc9,0x9ccd770e}};
// montagne configuration 13.
inline const Parts montagneBody{{0xd418625e,0x07a3f7c0},{0x07be9004,0},{0x216993ea,0x7d00ed42},{0x6ae72f96,0x4260a2ca},{0x814a6407,0},
    {0x85be39be,0x56544852},{0xa239ac32,0x8b99f1d5},{0xb341236f,0},{0xc98dbea6,0},{0xd628c6ad,0xae17f492},{0xde13880b,0xa2f413d8},{0xe2f7859b,0},
    {0xe6190438,0x00d34c67},{0xe9e16d84,0},{0xee557cc2,0},{0xff4fb4a6,0},{0x8ac08784,0x9d6d6b4c},{0x5dea4cac,0xbbde1e93},{0x838441f1,0x9aead1e9},
    {0xb4e0aa5f,0x71b8a62b},{0x815f9aad,0x138a13f1},{0xdb0d6047,0x7491b3a0},{0x4fdcec19,0x92f9b8a5},{0xdd63a61f,0x5d8c1f93},{0x37f76518,0x7164e020},
    {0x7057084c,0xeb30aafb},{0x41842dc9,0x9ccd770e}};
// buffalo6 configuration 3, without the paint types that belong to its own colour.
inline const Parts buffaloBody{{0xd418625e,0xb1044309},{0x07be9004,0},{0x08c08bc7,0xa20f4fc3},{0x1b69fd33,0},{0x216993ea,0xd50a2e64},{0x473ddc0c,0},
    {0x574ac2cd,0},{0x5a4394ab,0},{0x659da09b,0},{0x6ae72f96,0},{0x75705483,0},{0x80116e55,0},{0x814a6407,0},{0x85be39be,0x56544852},
    {0x8a28644c,0xbae6a806},{0x8cb81681,0},{0xa239ac32,0xf6f10845},{0xa3f3538a,0x454727a6},{0xa44b452a,0},{0xae6293fd,0},{0xb32aea33,0},{0xc98dbea6,0},
    {0xddb76582,0x098c3a4d},{0xde13880b,0xcc3b7d09},{0xe2f7859b,0},{0xe6190438,0x00d34c67},{0xe646752c,0},{0xee557cc2,0},{0xee6777a4,0x6a19498d},
    {0x8ac08784,0x9d6d6b4c},{0x7057084c,0x96959320},{0x41842dc9,0x9ccd770e}};
// landstalker2 configuration 4.
inline const Parts landstalkerBody{{0xd418625e,0x57cc418c},{0x814a6407,0xabafccff},{0xe2f7859b,0xfb34bc59},{0x07be9004,0},{0x08c08bc7,0xa20f4fc3},
    {0x1b69fd33,0xf9678be7},{0x216993ea,0x57b089af},{0x3932473b,0xe367c789},{0x3dafd9ee,0x105dbed7},{0x41842dc9,0x9ccd770e},{0x473ddc0c,0},
    {0x574ac2cd,0},{0x6ae72f96,0},{0x74d5e091,0},{0x85be39be,0x56544852},{0x8a28644c,0xbae6a806},{0xa239ac32,0x8b99f1d5},{0xae6293fd,0},
    {0xc98dbea6,0x84d34f89},{0xd628c6ad,0xd9610e9b},{0xe6190438,0x00d34c67},{0xe646752c,0},{0x8ac08784,0x9d6d6b4c},{0x5dea4cac,0xbbde1e93},
    {0x838441f1,0x9aead1e9},{0xb4e0aa5f,0x502b23b2},{0x815f9aad,0x5f4312f0},{0xdb0d6047,0xf805cc9d},{0x4fdcec19,0x617dbd98},{0xdd63a61f,0x5d8c1f93},
    {0x37f76518,0x7164e020},{0x7057084c,0x33a80df0}};
// gauntlet4 configuration 15, with the police interior that has a laptop mount.
inline const Parts gauntletBody{{0xd418625e,0x012960ae},{0x07be9004,0xc035559d},{0x08c08bc7,0xa20f4fc3},{0x11e06ead,0},{0x2012e970,0},
    {0x216993ea,0x7f85275c},{0x2d2f5cab,0},{0x3dafd9ee,0x105dbed7},{0x41842dc9,0x9ccd770e},{0x5bf3aa11,0},{0x6ae72f96,0x4260a2ca},
    {0x7057084c,0xf6d9884d},{0x74d5e091,0},{0x75705483,0},{0x80116e55,0},{0x814a6407,0xabafccff},{0x85be39be,0x56544852},{0x8a28644c,0xbae6a806},
    {0x8cb81681,0},{0x8d608ff1,0},{0xa239ac32,0x65bfe5e1},{0xa3f3538a,0x342a056c},{0xae6293fd,0},{0xb05e2751,0},{0xba5dedee,0},{0xc98dbea6,0x84d34f89},
    {0xcdad26d9,0},{0xda2aa669,0},{0xddb76582,0x978b6c9f},{0xde13880b,0},{0xe2f7859b,0xfb34bc59},{0xe6190438,0x00d34c67},{0x8ac08784,0x9d6d6b4c},
    {0x5dea4cac,0xbbde1e93},{0x838441f1,0x9aead1e9},{0xb4e0aa5f,0x71b8a62b},{0x815f9aad,0x138a13f1},{0xdb0d6047,0x7491b3a0},{0x4fdcec19,0x9a013c8b},
    {0xdd63a61f,0x8270757b},{0x37f76518,0xc9d4b663}};
// bison1800 configuration 21 (white), with the roof bar and mount of 31: the game may refuse it, as on the Granger.
inline const Parts bisonBody{{0xd418625e,0x16e9030a},{0x1c9dd6fe,0x09c55592},{0x050257b2,0},{0x07be9004,0xbbde5f93},{0x08c08bc7,0xa20f4fc3},
    {0x1b69fd33,0},{0x1e614435,0},{0x216993ea,0xde380193},{0x253270ab,0},{0x3dafd9ee,0x105dbed7},{0x3f7f3587,0x75564eb7},{0x4149e54f,0},
    {0x47f5fa25,0},{0x574ac2cd,0},{0x661831ad,0},{0x6ae72f96,0x4260a2ca},{0x7057084c,0x522493f8},{0x731d1927,0},{0x814a6407,0},
    {0x85be39be,0x14d06071},{0x86795afc,0},{0x8a28644c,0xbae6a806},{0x8d48fd33,0x77114498},{0x8d608ff1,0},{0xa239ac32,0xf6f10845},{0xa3f3538a,0x454727a6},
    {0xae6293fd,0},{0xb341236f,0},{0xc98dbea6,0},{0xcdad26d9,0},{0xddb76582,0x513c7155},{0xe2f7859b,0},{0xe6190438,0xfae7257c},{0xe7a4b1f5,0},
    {0xe9e16d84,0},{0xee557cc2,0},{0xee6777a4,0},{0xf1ea1f74,0},{0xf665aa7a,0},{0xff4fb4a6,0},{0x8ac08784,0x9d6d6b4c},{0x5dea4cac,0xbbde1e93},
    {0x838441f1,0x9aead1e9},{0xb4e0aa5f,0x71b8a62b},{0x815f9aad,0x138a13f1},{0xdb0d6047,0x7491b3a0},{0x4fdcec19,0x92f9b8a5},{0xdd63a61f,0x66c56d17},
    {0x37f76518,0x4e673f25},{0x41842dc9,0x9ccd770e},{0x3b15e7e2,0x60199928}};
// bison1800 configuration 31 (black).
inline const Parts bisonBlackBody{{0xd418625e,0x16e9030a},{0x1c9dd6fe,0x09c55592},{0x050257b2,0},{0x07be9004,0xbbde5f93},{0x08c08bc7,0xa20f4fc3},
    {0x1b69fd33,0xf9678be7},{0x1e614435,0},{0x216993ea,0xde380193},{0x253270ab,0},{0x3dafd9ee,0x105dbed7},{0x3f7f3587,0x75564eb7},{0x4149e54f,0},
    {0x47f5fa25,0xa5157bd8},{0x574ac2cd,0},{0x661831ad,0x355b16b0},{0x6ae72f96,0xe36f64ed},{0x7057084c,0},{0x731d1927,0x1b912bd9},{0x814a6407,0},
    {0x85be39be,0xa70104d4},{0x86795afc,0},{0x8a28644c,0},{0x8d48fd33,0x77114498},{0x8d608ff1,0},{0xa239ac32,0x8b99f1d5},{0xa3f3538a,0x454727a6},
    {0xae6293fd,0},{0xb341236f,0},{0xc98dbea6,0},{0xcdad26d9,0},{0xddb76582,0x513c7155},{0xe2f7859b,0},{0xe6190438,0xfae7257c},
    {0xe7a4b1f5,0xbe6c54b8},{0xe9e16d84,0},{0xee557cc2,0},{0xee6777a4,0},{0xf1ea1f74,0xe58b3699},{0xf665aa7a,0},{0xff4fb4a6,0},
    {0x8ac08784,0x1e3e70d2},{0x5dea4cac,0x1be8bba4},{0x838441f1,0x6f6a13c6},{0xb4e0aa5f,0x502b23b2},{0x815f9aad,0x5f4312f0},{0xdb0d6047,0xf805cc9d},
    {0x4fdcec19,0xc0f50a76},{0xdd63a61f,0x54541943},{0x37f76518,0x9dd45e63},{0x41842dc9,0x9ccd770e}};
// bison900 configuration 43: no police version of this truck exists, so a plain white one.
inline const Parts oldBisonBody{{0xd418625e,0x94b192d0},{0x1c9dd6fe,0x5a72592e},{0x814a6407,0xabafccff},{0x0151fe4d,0},{0x050257b2,0},
    {0x07be9004,0xb15693c8},{0x1e614435,0},{0x253270ab,0},{0x2b768e01,0},{0x4149e54f,0},{0x439fddac,0},{0x47f5fa25,0},{0x574ac2cd,0},{0x6ae72f96,0},
    {0x7057084c,0xb7c9455d},{0x731d1927,0},{0x74d5e091,0},{0x80116e55,0},{0x85be39be,0x33ab00cf},{0x86795afc,0},{0x8d48fd33,0x2687a934},
    {0x8d608ff1,0x11e5c366},{0xa239ac32,0xb237fa35},{0xae6293fd,0},{0xc98dbea6,0x84d34f89},{0xcd3c05e8,0},{0xddb76582,0x61d408e7},
    {0xe2f7859b,0xb980334c},{0xe6190438,0x00d34c67},{0xe7a4b1f5,0},{0xe9e16d84,0},{0xee557cc2,0},{0xee6777a4,0},{0xf55a8915,0},{0xf665aa7a,0},
    {0xff4fb4a6,0},{0x8ac08784,0x6da34d30},{0x5dea4cac,0x327609b4},{0x838441f1,0xec058df3},{0xb4e0aa5f,0x502b23b2},{0x815f9aad,0x5f4312f0},
    {0xdb0d6047,0xf805cc9d},{0x4fdcec19,0x24a4d1d4},{0xdd63a61f,0x65d2bc40},{0x37f76518,0xac16fae8}};
// coquette d10 configuration 1, with its body colours and finishes: a civilian one can come with a stripe livery and a metallic finish.
// No lettering for it is in the files: patrol::copyDisplay reads it off the one on show in Capri.
inline const Parts coquetteBody{{0xd418625e,0x093d1cff},{0xbc96a7e5,0xffa994a7},{0xe6190438,0x00d34c67},{0x814a6407,0x752077dc},
    {0xc98dbea6,0xd88509b0},{0xa239ac32,0x8b99f1d5},{0xee557cc2,0x53090e84},{0x85be39be,0x56544852},{0xe2f7859b,0xe60939ae},{0xddb76582,0x152cc695},
    {0x659da09b,0},{0xb32aea33,0},{0xe646752c,0},{0x80116e55,0},{0x75705483,0},{0x253270ab,0},{0xff4fb4a6,0},{0xa44b452a,0},{0x5a4394ab,0},
    {0x473ddc0c,0},{0x8cb81681,0},{0x8d608ff1,0},{0x2d2f5cab,0},{0x07be9004,0},{0x1ace9851,0},{0x6ae72f96,0},{0x8ac08784,0x9d6d6b4c},
    {0x5dea4cac,0xbbde1e93},{0x838441f1,0x9aead1e9},{0xb4e0aa5f,0x502b23b2},{0x815f9aad,0x5f4312f0},{0xdb0d6047,0xf805cc9d},{0x4fdcec19,0x842b1b08},
    {0xdd63a61f,0xe476e880},{0x37f76518,0x184dd2f3},{0x805d8f10,0},{0x45080836,0},{0xc22b0bd3,0xfb76ceb1},{0x96853611,0x5efdceed},
    {0x7f520968,0xc3a8a3fb},{0x1fd596cb,0x6fdfbf3f},{0x5a3d8325,0xf124d5aa},{0x05271c29,0x3fee5791},{0xdd9e4400,0xf33fd98e},{0xad04b881,0x8f6c99f0},
    {0x2d2757fb,0x8c8bc67f},{0x58236da8,0},{0x71101f81,0}};
// Colours are the factory ones where the game pairs them with the decal: Belville sage, chalk in Vice Beach and Capri, black in Lummox.
// Leonard's lettering is black: green cars carry it on white doors, and the game's own Leonard Stanier is chalk. Light lettering on black: Vice Beach's Buffalo and the troopers.
// Vice-Dale's Landstalker has a ghost livery on dark paint. Every other decal is drawn for a white car.
// Each department's first car is also its backup, roadblock and prisoner car, so it has four doors.
// The second body colour, white, and the part that paints all doors in it.
inline const Parts leonardDoors{{0x96853611,0x5efdceed},{0x7f520968,0xc3a8a3fb},{0xe68e11f7,0xaf1cb339}},
    leonardBison{{0x96853611,0x5efdceed},{0x7f520968,0xc3a8a3fb},{0xe68e11f7,0xaf1cb339},{0x3f7f3587,0}};
// The marked Sovereign 107. No factory police preset exists; these are the police parts of its catalog groups.
// 8d1271c0 is the body of all 32 factory bikes. With the police group's 30d87448 only wheels and handlebar were left (25 Dec).
inline const Parts bikeBody{{0xd418625e,0x8d1271c0},{0xc22b0bd3,0xfb76ceb1},{0x6bb95519,0xdf00dd2c},{0xf7df3bd4,0x5e8e6661},{0x6e24e5b7,0x4fd248b1},
    {0xf28477ce,0x8b98efea},{0x3f7f3587,0},{0x80116e55,0},{0x0b6be600,0},{0x278dd8a3,0},{0x5b2d3e8a,0},{0x170c3d78,0},{0xf8b27977,0},{0x487b1907,0},
    {0x983ba8fd,0},{0x7bd41e6f,0},{0xf9cd9857,0},{0x11480fe5,0},{0x06def7cd,0}};
inline Trim rider(unsigned agency,const wchar_t* label,unsigned livery,unsigned lights,const Finish& finish){
    return marks(agency,label,policeBike,bikeBody,livery,0,0,lights,{},&finish);
}
inline const Trim statewide[]{
    marks(agency::viceCity,L"Vice City Stanier",0xbf0a70c52349c98full,hamlet[0].base,0x92b1ce13,roofBar,0x9f2e474b,0xeceabcd5),
    marks(agency::viceCity,L"Vice City Lowline",0xe72c86983fef4c16ull,lowlineBody,0x7d06b144,roofBar,0xad78e3e0,0x5603ac09),
    marks(agency::viceCity,L"Vice City Montagne",0xab8a9425d879b1c4ull,montagneBody,0xb692b4df,roofBar,0x9f2e474b,0x5603ac09),
    marks(agency::viceBeach,L"Vice Beach Buffalo",0x006fb8715d528caeull,buffaloBody,0x05945925,roofBar,0x9f2e474b,0x5603ac09,{{0x0de015ea,0x8afb355a}},&black),
    marks(agency::viceBeach,L"Vice Beach Gauntlet",0x1e4c5b339626c217ull,gauntletBody,0x706cdacc,0x5d95d924,0x82a28e34,0xeceabcd5,{},&chalk),
    marks(agency::viceBeach,L"Vice Beach Bison",0x090032e09079f6feull,bisonBody,0x719e7cf6,0,0xabb1e036,0x5603ac09,{{0x3f7f3587,0}}),
    marks(agency::viceDale,L"Vice-Dale Buffalo",0x006fb8715d528caeull,buffaloBody,0x2345c806,roofBar,0x9f2e474b,0x5603ac09),
    marks(agency::viceDale,L"Vice-Dale Granger",0x1226efafee3cce80ull,hamlet[1].base,0x46ba2759,0,0x9f2e474b,0x5603ac09,{{0x3f7f3587,0}}),
    marks(agency::viceDale,L"Vice-Dale Montagne",0xab8a9425d879b1c4ull,montagneBody,0x95751f71,roofBar,0x9f2e474b,0x5603ac09),
    marks(agency::viceDale,L"Vice-Dale Landstalker",0x0969e976d376e60bull,landstalkerBody,0x282835e9,roofBar,0xfc58d111,0x5603ac09,{},&black),
    marks(agency::viceDale,L"Vice-Dale Bison",0x090032e09079f6feull,bisonBody,0x2ad7dea3,0,0xabb1e036,0x5603ac09,{{0x3f7f3587,0}}),
    marks(agency::portGellhorn,L"Port Gellhorn Stanier",0xbf0a70c52349c98full,hamlet[0].base,0x5ea3a9cd,roofBar,0x9f2e474b,0x82972784),
    marks(agency::portGellhorn,L"Port Gellhorn Bison",0x090032e09079f6feull,bisonBody,0xb2dae042,0,0xabb1e036,0x82972784,{{0x3f7f3587,0xbafb94a5}}),
    marks(agency::ambrosia,L"Ambrosia Lowline",0xe72c86983fef4c16ull,lowlineBody,0x162ff782,roofBar,0xad78e3e0,0x82972784),
    marks(agency::ambrosia,L"Ambrosia Bison",0x090032e09079f6feull,bisonBody,0x2cc247ed,0,0xabb1e036,0x82972784,{{0x3f7f3587,0}}),
    marks(agency::belville,L"Belville Buffalo",0x006fb8715d528caeull,buffaloBody,0xe94e2194,roofBar,0x9f2e474b,0x17d1d9dd,{},&sage),
    marks(agency::belville,L"Belville Landstalker",0x0969e976d376e60bull,landstalkerBody,0x16451492,roofBar,0xfc58d111,0x17d1d9dd,{},&sage),
    marks(agency::belville,L"Belville Gauntlet",0x1e4c5b339626c217ull,gauntletBody,0x5ebd43e5,0x5d95d924,0x82a28e34,0xeceabcd5,{},&sage),
    marks(agency::capri,L"Capri Landstalker",0x0969e976d376e60bull,landstalkerBody,0xc42f5333,roofBar,0xfc58d111,0x7e6c0562,{},&chalk),
    marks(agency::capri,L"Capri Buffalo",0x006fb8715d528caeull,buffaloBody,0x7ebe88d0,roofBar,0x9f2e474b,0x7e6c0562,{{0x0de015ea,0x58d40e66}}),
    marks(agency::capri,L"Capri Gauntlet",0x1e4c5b339626c217ull,gauntletBody,0x35829e27,0x5d95d924,0x82a28e34,0xeceabcd5,{},&chalk),
    marks(agency::capri,L"Capri Coquette",0x96f79e5e3405b7e9ull,coquetteBody,0,0x5d95d924,0xcf256108,0xeceabcd5),
    marks(agency::waningSands,L"Waning Sands Buffalo",0x006fb8715d528caeull,buffaloBody,0xcf9815d3,roofBar,0x9f2e474b,0x17d1d9dd,{{0x0de015ea,0x58d40e66}}),
    marks(agency::watsonBay,L"Watson Bay Bison 900",0x9f29df31fb88898full,oldBisonBody,0xab2794b9,0,0x2fd68cb3,0x7e6c0562),
    marks(agency::kelly,L"Kelly County Montagne",0xab8a9425d879b1c4ull,montagneBody,0x6f1a2174,roofBar,0x9f2e474b,0x82972784),
    marks(agency::kelly,L"Kelly County Bison",0x090032e09079f6feull,bisonBody,0x4384a639,0,0xabb1e036,0x82972784,{{0x3f7f3587,0}}),
    marks(agency::leonard,L"Leonard County Montagne",0xab8a9425d879b1c4ull,montagneBody,0x6314f401,roofBar,0x9f2e474b,0x17d1d9dd,leonardDoors,&leonardGreen),
    marks(agency::leonard,L"Leonard County Stanier",0xbf0a70c52349c98full,hamlet[0].base,0x0a172919,roofBar,0x9f2e474b,0x17d1d9dd,{},&chalk),
    marks(agency::leonard,L"Leonard County Lowline",0xe72c86983fef4c16ull,lowlineBody,0x7f8bc244,roofBar,0xad78e3e0,0x17d1d9dd,leonardDoors,&leonardGreen),
    marks(agency::leonard,L"Leonard County Bison",0x090032e09079f6feull,bisonBody,0xc20d23f7,0,0xabb1e036,0x17d1d9dd,leonardBison,&leonardGreen),
    marks(agency::mariana,L"Mariana County Lowline",0xe72c86983fef4c16ull,lowlineBody,0x4ae8bda5,roofBar,0xad78e3e0,0x7e6c0562),
    marks(agency::mariana,L"Mariana County Granger",0x1226efafee3cce80ull,hamlet[1].base,0x44acedda,0,0x9f2e474b,0x7e6c0562,{{0x3f7f3587,0}}),
    marks(agency::mariana,L"Mariana County Bison",0x090032e09079f6feull,bisonBody,0x548e323b,0,0xabb1e036,0x7e6c0562,{{0x3f7f3587,0}}),
    marks(agency::lummox,L"Lummox County Bison",0x090032e09079f6feull,bisonBlackBody,0x8d9fe77c,0x60199928,0x5eab9210,0xeceabcd5,{},&lummox),
    marks(agency::lummox,L"Lummox County Granger",0x1226efafee3cce80ull,hamlet[1].base,0x68d83958,0,0x9f2e474b,0x62b94dc3,{{0x2b768e01,0xd84c2ada}},&lummox),
    marks(agency::lummox,L"Lummox County Stanier",0xbf0a70c52349c98full,hamlet[0].base,0x86cffc62,roofBar,0x9f2e474b,0x62b94dc3,{},&lummox),
    marks(agency::highway,L"Highway Patrol Buffalo",0x006fb8715d528caeull,buffaloBody,0x99b774ca,roofBar,0x9f2e474b,0x870403ea,{{0x0de015ea,0x8afb355a}},&black),
    marks(agency::highway,L"Highway Patrol Montagne",0xab8a9425d879b1c4ull,montagneBody,0x43d8da44,roofBar,0x9f2e474b,0x870403ea,{},&black),
    // No car carries ranger lettering, only two quads, and the Blast has no siren slot. This is the state's wildlife law enforcement car.
    marks(agency::rangers,L"Wildlife Montagne",0xab8a9425d879b1c4ull,montagneBody,0xe6d704fd,roofBar,0x9f2e474b,0x82972784),
    // After every department's cars: its first unit is also its ordinary backup.
    rider(agency::viceCity,L"Vice City Motorcycle",0x24157728,0x5603ac09,riderA),
    rider(agency::viceBeach,L"Vice Beach Motorcycle",0x5fd4e5b7,0x5603ac09,riderA),
    rider(agency::viceDale,L"Vice-Dale Motorcycle",0x92e1643f,0x5603ac09,riderB),
    rider(agency::capri,L"Capri Motorcycle",0xead22d4e,0x7e6c0562,riderA),
    rider(agency::leonard,L"Leonard County Motorcycle",0x8d61f695,0x17d1d9dd,riderB),
    rider(agency::lummox,L"Lummox County Motorcycle",0x3404de72,0x62b94dc3,black),
    rider(agency::highway,L"Highway Patrol Motorcycle",0xf33b2997,0x870403ea,black)};
