// The game's own street events. It starts them itself, near the player. Dispatch tells an officer on free patrol, once per
// event and at most every four minutes. Starting them from a mod is not known to be safe.
struct GameEvents {
    // Library Series X 1.0.2.1: the list of running scripts, read only.
    static constexpr uint64_t reset=0x232797B2C6C7D147ull,following=0x817C8283C31C04E9ull,nameHash=0xCA4D7C2F8DB34762ull;
    struct Event {uint32_t hash;const char* name;const wchar_t* told;};
    static constexpr Event known[]{{0x9055121au,"ATM mugging",L"Possible mugging at a cash machine close to you. Look around."},{0x82159dafu,"player carjacking",nullptr},
        {0x7a8ee38du,"smash and grab",L"Possible smash and grab close to you. Look around."},{0x9513bb24u,"robbery",L"Possible robbery close to you. Look around."},{0xe94f3148u,"scooter mugging",L"Possible robbery by someone on a scooter close to you. Look around."},
        {0x72708a7du,"car crash",L"Possible car crash close to you. Look around."},{0xab797626u,"crash with a trapped driver",L"Possible crash with a trapped driver close to you. Look around."},
        {0xe29ed539u,"bridge jumpers",L"Possible bridge jumpers close to you. Look around."},{0x448db034u,"drunk tractor driver",L"Possible drunk driver on a tractor close to you. Look around."}};
    ULONGLONG next=0,quiet=0;
    unsigned active=0;
    void tick(ULONGLONG now,bool freePatrol){
        if(now<next || !vh::runtime.exists(reset) || !vh::runtime.exists(following) || !vh::runtime.exists(nameHash))return;
        next=now+10000;
        unsigned found=0;
        vh::invoke<void>(reset);
        for(int i=0;i<512;++i){
            const auto id=vh::invoke<int>(following);
            if(!id)break;
            const auto hash=vh::invoke<uint32_t>(nameHash,id);
            for(unsigned k=0;k<std::size(known);++k)if(known[k].hash==hash)found|=1u<<k;
        }
        for(unsigned k=0;k<std::size(known);++k)if(found&~active&(1u<<k)){
            const bool tell=freePatrol && known[k].told && now>=quiet;
            fleetSample((std::string("Street event / game / ")+known[k].name+(tell?" / officer told":"")).c_str());
            if(!tell)continue;
            quiet=now+240000;
            patrolIntel.submit({IntelReport::Kind::Hit,known[k].told,{}});
        }
        active=found;
    }
} gameEvents;
