// Test 15: standing arrest resistance. One roll per eligible standing Cuff
// command; internal retries in that attempt keep the result. A resisting
// subject plays the breakout VIC role and the officer ATT, from the same
// dictionary as stand_arrest_v1 (CustodyClips::breakouts). Never cuffs.
struct Resistance {
    // [Custody] ResistancePercent, loaded in init(). Zero until then, so
    // fixtures stay deterministic unless they set it.
    unsigned percent=0;
    unsigned variant=0;   // 2, 3 or 4 for the current command, 0 for a normal arrest
    bool escaped=false;   // Both breakout roles observed through to the end.
    unsigned rolls=0;
    std::optional<unsigned> forced; // Tests: the next roll's draw.
    std::mt19937 rng{std::random_device{}()};
    // 100 percent steps times 3 variants: exactly percent/100 resist, evenly split.
    static constexpr unsigned draws=300;
    static unsigned outcome(unsigned chance,unsigned draw){
        return draw<(std::min)(chance,100u)*3?2+draw%3:0;
    }
    // extra: more reason to fight. ResistancePercent 0 still means never.
    unsigned roll(unsigned extra=0){
        ++rolls;escaped=false;
        const unsigned draw=forced?*forced:std::uniform_int_distribution<unsigned>(0,draws-1)(rng);
        forced.reset();
        variant=outcome(percent?percent+extra:0,draw);
        return variant;
    }
    void clear(){variant=0;escaped=false;}
};
Resistance resistance;
