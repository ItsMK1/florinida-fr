// 0.8.2: a prisoner in the player's own car says something now and then. Only lines already recorded in all four
// civilian voices (dialogue.inc). Each line once a ride; the radio thread drops one that would cut off dispatch.
struct RideTalk {
    static constexpr const wchar_t* lines[]{
        L"Could you tell me what happens next?",
        L"I'd like to talk to a lawyer first.",
        L"I'd rather not answer questions right now.",
        L"A lawyer, please. I'll wait.",
        L"I don't have anything to add to that.",
        L"Am I going to jail? Please, just tell me.",
        L"It's not what it looks like. I swear.",
        L"I've got nothing to say to you."};
    static constexpr uint64_t isMale=0x8B7745B99260A055ull;
    static constexpr ULONGLONG first=20000,gap=70000;
    Ped rider{};
    ULONGLONG next=0,due=0;
    size_t said=0;
    void tick(Ped me,ULONGLONG now){
        if(now<next)return;
        next=now+500;
        if(stage!=Custody::Seated || !exists(suspect) || !exists(transport) || !exists(me) ||
           GET_VEHICLE_PED_IS_USING(me,FALSE)!=transport || GET_VEHICLE_PED_IS_USING(suspect,FALSE)!=transport ||
           IS_PED_DEAD_OR_DYING(suspect,FALSE)){rider={};return;}
        if(rider!=suspect){rider=suspect;said=0;due=now+first;}
        if(now<due || said>=std::size(lines))return;
        due=now+gap;
        const auto* text=lines[(size_t(rider.a>>4)+said++)%std::size(lines)];
        const int voice=vh::runtime.exists(isMale)?(vh::invoke<bool>(isMale,rider)?1:2):0;
        std::lock_guard<std::mutex> lock(gate);
        if(desired.duty)rideLine=RideLine{rider,text,voice};
    }
} rideTalk;
