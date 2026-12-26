#pragma once
#include <atomic>
#include <cstdint>
#include <iterator>

// The department the player works for. The radio changes it while off duty only.
namespace agency {
enum class Group { Police, Sheriff, Highway };
struct Agency {
    const wchar_t* label;
    Group group;
    bool ready=false;
    const wchar_t* area=L"";         // "Hamlet patrol", "Hamlet uniform"
    const wchar_t* code=L"";         // card header
    const wchar_t* mdc=L"";          // MDC title
    const char* station="";          // map name
    uint64_t male=0,female=0;        // duty officer models: backup crew and uniform source
    bool desk=false;                 // services only at their own points inside the station, not on the radio
};
inline constexpr Agency list[]{
    {L"Key Lento Police Dept",Group::Police,true,L"Key Lento",L"KLPD",L"KEY LENTO POLICE","Key Lento Police Department",
        0x48fa43a3052a9f80ull,0x36cb5213a45139f9ull},
    // s_m_x_ha_policedispatch_00, s_f_x_ha_policedispatch_00
    {L"Hamlet City Police Dept",Group::Police,true,L"Hamlet",L"HPD",L"HAMLET POLICE","Hamlet Police Station",
        0x14d45c85ef35f23eull,0xcd6de0990eee91c2ull,true},
    // The others: s_m_x_*_policedispatch_00 / s_f_x_*_policedispatch_00 and the sheriffs' own (Agencies - peds uniforms cars.md).
    {L"Vice City Police Dept",Group::Police,true,L"Vice City",L"VCPD",L"VICE CITY POLICE","Vice City Police",
        0x905a787467808668ull,0xd7514b926f90f07dull},
    {L"Vice Beach Police Dept",Group::Police,true,L"Vice Beach",L"VBPD",L"VICE BEACH POLICE","Vice Beach Police",
        0x94158a5f6b0c450aull,0x1a9f44711fcc6bceull},
    {L"Vice-Dale Police Dept",Group::Police,true,L"Vice-Dale",L"VDPD",L"VICE-DALE POLICE","Vice-Dale Police",
        0x201899b2a249f0fcull,0x1dbef8dde258d670ull},
    {L"Port Gellhorn Police Dept",Group::Police,true,L"Port Gellhorn",L"PGPD",L"PORT GELLHORN POLICE","Port Gellhorn Police",
        0xabf1e9208e7f21eaull,0x21ada89b44b3b02cull},
    {L"Ambrosia Police Dept",Group::Police,true,L"Ambrosia",L"AMPD",L"AMBROSIA POLICE","Ambrosia Police",
        0xfb38739e1536b27full,0xe0d227a44387b3e9ull},
    {L"Belville Police Dept",Group::Police,true,L"Belville",L"BVPD",L"BELVILLE POLICE","Belville Police",
        0xd958ff6a147a4dfcull,0x6b3726ae056e0a24ull},
    {L"Capri Police Dept",Group::Police,true,L"Capri",L"CAPD",L"CAPRI POLICE","Capri Police",
        0x350eec4e368cd615ull,0x9fe46b49f4d9a5eaull},
    {L"Waning Sands Police Dept",Group::Police,true,L"Waning Sands",L"WSPD",L"WANING SANDS POLICE","Waning Sands Police",
        0xbc5f27fd146c4dc7ull,0x1d37423fbf83f041ull},
    {L"Watson Bay Police Dept",Group::Police,true,L"Watson Bay",L"WBPD",L"WATSON BAY POLICE","Watson Bay Police",
        0xe91a0b195db4537full,0x72ead83e260c5aceull},
    {L"Kelly County Sheriff",Group::Sheriff,true,L"Kelly County",L"KCSO",L"KELLY SHERIFF","Kelly County Sheriff",
        0x291d791ac94a7815ull,0xcd43f95909c75ebeull},
    {L"Leonard County Sheriff",Group::Sheriff,true,L"Leonard County",L"LCSO",L"LEONARD SHERIFF","Leonard County Sheriff",
        0xb626fc185e068812ull,0x51e85dcde2e476a1ull},
    {L"Mariana County Sheriff",Group::Sheriff,true,L"Mariana County",L"MCSO",L"MARIANA SHERIFF","Mariana County Sheriff",
        0x16073856c0bac7f1ull,0x027e03fe868f7130ull},
    {L"Lummox County Sheriff",Group::Sheriff,true,L"Lummox County",L"LMSO",L"LUMMOX SHERIFF","Lummox County Sheriff",
        0x19bb042a267e2a4full,0x8b7c3775d51ad4d4ull},
    // s_m_x_highwaypatroldispatch_00, s_f_x_highwaypatroldispatch_00 (Highway Patrol.md).
    {L"Leonida Highway Patrol",Group::Highway,true,L"Highway",L"LHP",L"HIGHWAY PATROL","Leonida Highway Patrol",
        0xca1803977eebcb17ull,0xb647837703bbc0bbull},
    // s_m_x_aa_parkranger_00, s_f_x_aa_parkranger_00
    {L"Leonida Park Rangers",Group::Police,true,L"Park Ranger",L"LCPR",L"PARK RANGERS","Park Ranger Station",
        0xa5624d7f943bf2d0ull,0x9b6f23983acbef8aull}};
inline constexpr unsigned keyLento=0,hamlet=1,viceCity=2,viceBeach=3,viceDale=4,portGellhorn=5,ambrosia=6,belville=7,capri=8,
    waningSands=9,watsonBay=10,kelly=11,leonard=12,mariana=13,lummox=14,highway=15,rangers=16,readyCount=17;
static_assert(list[readyCount-1].ready && std::size(list)==readyCount);
inline std::atomic<unsigned> selected{keyLento};
inline const Agency& current(){return list[selected.load()];}
}
