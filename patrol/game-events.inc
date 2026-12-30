// The game's own street events, written to the log only. Starting them from a mod is not known to be safe.
struct GameEvents {
    // Library Series X 1.0.2.1: the list of running scripts, read only.
    static constexpr uint64_t reset=0x232797B2C6C7D147ull,following=0x817C8283C31C04E9ull,nameHash=0xCA4D7C2F8DB34762ull;
    struct Event {uint32_t hash;const char* name;};
    static constexpr Event known[]{{0x9055121au,"ATM mugging"},{0x82159dafu,"player carjacking"},{0x7a8ee38du,"smash and grab"},
        {0x9513bb24u,"robbery"},{0xe94f3148u,"scooter mugging"},{0x72708a7du,"car crash"},{0xab797626u,"crash with a trapped driver"},
        {0xe29ed539u,"bridge jumpers"},{0x448db034u,"drunk tractor driver"}};
    ULONGLONG next=0;
    unsigned active=0;
    void tick(ULONGLONG now){
        if(now<next || !vh::runtime.exists(reset) || !vh::runtime.exists(following) || !vh::runtime.exists(nameHash))return;
        next=now+30000;
        unsigned found=0;
        vh::invoke<void>(reset);
        for(int i=0;i<512;++i){
            const auto id=vh::invoke<int>(following);
            if(!id)break;
            const auto hash=vh::invoke<uint32_t>(nameHash,id);
            for(unsigned k=0;k<std::size(known);++k)if(known[k].hash==hash)found|=1u<<k;
        }
        for(unsigned k=0;k<std::size(known);++k)if(found&~active&(1u<<k))fleetSample((std::string("Street event / game / ")+known[k].name).c_str());
        active=found;
    }
} gameEvents;
