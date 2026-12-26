// Hat, shirt, vest and motorcycle uniform for Cop Jason and Cop Lucia. Only pieces the game lists for that department and fit
// (Agencies - peds uniforms cars.json, Uniform-items.csv, Motorcycle uniform vests.md). Not saved: a fresh uniform starts plain.
struct UniformExtras { std::vector<unsigned> hats,shirts; unsigned vest; };
// Light vests by lettering, for him and for her (FFR - Agency vests for Claude.md): POLICE and SHERIFF (hers on the front only).
// The game has no STATE TROOPER or RANGER one: Highway Patrol has none, Park Rangers wear POLICE.
constexpr unsigned plainVariant=0x44e21c90u,sharedVest=0x95abba1eu,lucyVest=0x9e268724u,sheriffVest=0x0ee1c578u,lucySheriffVest=0xc6c3585du;
constexpr bool lockerVest(unsigned item){return item==sharedVest || item==lucyVest || item==sheriffVest || item==lucySheriffVest;}
enum UniformOption : uint64_t { BikeUniform=1, HatOption, ShirtOption, VestOption }; // locker rows, never a model key
// Female, then male, in agency::list order.
const UniformExtras& uniformExtras(unsigned dept,bool female){
    static const UniformExtras rows[agency::readyCount][2]={
        {{{0x0430cb46},{},lucyVest},{{0xac6b0b9b},{},sharedVest}}, // Key Lento
        {{{},{},lucyVest},{{0xc602fea6},{},sharedVest}}, // Hamlet
        {{{0x2bc4ec7d,0x1afc5ee0,0x6c8377b5,0x37fe8eac},{},lucyVest},
         {{0x33a3f100,0x2070f3a5,0xf632f977,0x2e8fea30,0xfb838434,0xf71f7dc8,0xa88c609f},{0x128f4032,0x05253b9f},sharedVest}}, // Vice City
        {{{0x5193a3ec,0x295ffb9b},{},lucyVest},
         {{0x61a0f160,0xcdf30e8a,0x0a994352,0x473f34e5},{0xc5242555,0x994e63ef},sharedVest}}, // Vice Beach
        {{{0xd11617b2},{},lucyVest},
         {{0xfc82e958,0x22a02f86,0x44007856,0xa5f1847f},{0x68164645,0x2c6c5b9e},sharedVest}}, // Vice-Dale
        {{{0x7bcd98e4,0x1b0d5ef6},{},lucyVest},{{0x04e13c86},{},sharedVest}}, // Port Gellhorn
        {{{0x1b0d5ef6},{},lucyVest},{{},{},sharedVest}}, // Ambrosia
        {{{0x55f76ed6},{},lucyVest},{{0x0eb25028,0x20a0eead},{},sharedVest}}, // Belville
        {{{0x1ad4265c},{},lucyVest},{{0x1e3bce88},{},sharedVest}}, // Capri
        {{{0xa7f9a1af},{},lucyVest},{{0x60ec8169,0xf80a9cc7},{},sharedVest}}, // Waning Sands
        {{{0xba74b7cf},{},lucyVest},{{0xf33b993b},{},sharedVest}}, // Watson Bay
        {{{0x79d7b620},{},lucySheriffVest},{{0xc9dc5d14,0x5a98c47d},{},sheriffVest}}, // Kelly County
        {{{0x449a4ba6,0x6a075b20,0xaeade46c},{},lucySheriffVest},{{0xd846f9e9},{},sheriffVest}}, // Leonard County
        {{{0x79d7b620,0xb27f68b0},{},lucySheriffVest},{{0x5e82065d,0x495852dd},{},sheriffVest}}, // Mariana County
        {{{0x8813244d,0x4cff4427},{},lucySheriffVest},{{0x2b4e840e,0x8324b3bd,0x985cde39,0xfba66efb},{},sheriffVest}}, // Lummox County
        {{{0x0cb79a3f},{},0},{{0x37afc76e,0x85ff9757},{},0}}, // Highway Patrol
        {{{0x206dfdc1},{0xbe70fc2b,0x0eec1833,0xf6c75b84},lucyVest},{{0x79ceb105,0xe63a40b3,0x79b7ed01},{},sharedVest}}}; // Park Rangers: her long sleeves
    return rows[dept][female?0:1];
}
constexpr unsigned riderHelmet(bool female){return female?0xe39700c6u:0xba32983eu;}
// The officer each motorcycle uniform is read from. Capri, Leonard and Lummox have no rider: their patrol officer plus the helmet.
struct Riders { unsigned agency; uint64_t male,female; };
constexpr Riders riderModels[]{
    {agency::viceCity,0xb16cfc6294dbbbdcull,0xdff477347fac5072ull},{agency::viceBeach,0x7b01df1013d9f4d7ull,0xef6b3ffb9c2fc569ull},
    {agency::viceDale,0x72c8f87830f72363ull,0x83d0a21e7ffbcd25ull},{agency::highway,0xa91b05ecad039f4cull,0xcd467d8b83531447ull},
    {agency::capri,agency::list[agency::capri].male,agency::list[agency::capri].female},
    {agency::leonard,agency::list[agency::leonard].male,agency::list[agency::leonard].female},
    {agency::lummox,agency::list[agency::lummox].male,agency::list[agency::lummox].female}};
const Riders* ridersOf(unsigned dept){
    for(const auto& row:riderModels)if(row.agency==dept)return &row;
    return nullptr;
}
