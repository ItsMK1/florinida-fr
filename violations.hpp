#pragma once
#include <iterator>

// What a ticket or written warning can be written for. Records keep the label, so entries may move.
namespace violations {
enum class Group { Speed, Moving, Equipment, Papers, Safety, Parking };
inline constexpr const wchar_t* groups[]{L"Speeding",L"Moving violations",L"Equipment",L"Papers",L"Safety",L"Parking"};
struct Violation {
    Group group;
    const wchar_t* code;
    const wchar_t* label;
    int fine;
    bool warn=true;    // minor enough for a written warning
    bool court=false;  // the driver must appear: a hearing is scheduled
    int over=0;        // speeding: lowest mph over the limit
    int span=0;        //           and how many steps of 1 mph the entry covers
};
inline constexpr Violation list[]{
    {Group::Speed,L"S-101",L"Speeding 1-9 mph over",75,true,false,1,9},
    {Group::Speed,L"S-102",L"Speeding 10-19 mph over",150,true,false,10,10},
    {Group::Speed,L"S-103",L"Speeding 20-29 mph over",250,false,false,20,10},
    {Group::Speed,L"S-104",L"Speeding 30 mph or more over",450,false,true,30,41},
    {Group::Speed,L"S-105",L"Speeding in a school zone",300,false,false,5,36},
    {Group::Speed,L"S-106",L"Too fast for conditions",125},
    {Group::Moving,L"M-201",L"Running a red light",175,false},
    {Group::Moving,L"M-202",L"Running a stop sign",125},
    {Group::Moving,L"M-203",L"Careless driving",165},
    {Group::Moving,L"M-204",L"Failure to yield right of way",125},
    {Group::Moving,L"M-205",L"Unsafe lane change",120},
    {Group::Moving,L"M-206",L"Improper passing",150},
    {Group::Moving,L"M-207",L"Improper turn",100},
    {Group::Moving,L"M-208",L"Following too closely",120},
    {Group::Moving,L"M-209",L"Wrong-way driving",225,false},
    {Group::Moving,L"M-210",L"Phone in hand while driving",100},
    {Group::Moving,L"M-211",L"Reckless driving",500,false,true},
    {Group::Moving,L"M-212",L"Driving under the influence",1000,false,true},
    {Group::Equipment,L"E-301",L"Driving without lights",90},
    {Group::Equipment,L"E-302",L"Broken tail light",75},
    {Group::Equipment,L"E-303",L"Illegal window tint",85},
    {Group::Equipment,L"E-304",L"Loud exhaust",85},
    {Group::Equipment,L"E-305",L"Unsafe tires",90},
    {Group::Equipment,L"E-306",L"Obscured license plate",80},
    {Group::Papers,L"P-401",L"Expired tags",85},
    {Group::Papers,L"P-402",L"No proof of insurance",175},
    {Group::Papers,L"P-403",L"Expired license",120,false},
    {Group::Papers,L"P-404",L"No valid license",300,false,true},
    {Group::Papers,L"P-405",L"Driving on a suspended license",500,false,true},
    {Group::Papers,L"P-406",L"Suspended registration",200,false},
    {Group::Safety,L"F-501",L"No seat belt",60},
    {Group::Safety,L"F-502",L"Child not restrained",150,false},
    {Group::Safety,L"F-503",L"No motorcycle helmet",75},
    {Group::Safety,L"F-504",L"Unsecured load",110},
    {Group::Parking,L"K-601",L"Blocking a driveway",75},
    {Group::Parking,L"K-602",L"Parked by a fire hydrant",90},
    {Group::Parking,L"K-603",L"No parking zone",65},
    {Group::Parking,L"K-604",L"Disabled space without a permit",250,false},
    {Group::Parking,L"K-605",L"Blocking traffic",100}
};
inline constexpr int limits[]{35,45,55,65,70,15,25,30};
inline constexpr const wchar_t* remarks[]{L"None",L"Driver was cooperative",L"Driver was argumentative",L"Heavy traffic",
    L"Rain, wet road",L"Pedestrians nearby",L"Driver admitted it"};
}
