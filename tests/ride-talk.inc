// The prisoner speaks on the ride: after 20 s, once a line, only with both in the car. Local native mock.
{
    static const Ped rtMe{981,1},rtHim{982,1};static const Vehicle rtCar{983,1};
    static bool rtInside=true;
    const auto rtCall=vh::runtime.call;const auto rtExists=vh::runtime.exists;
    const auto rtStage=stage;const auto rtSuspect=suspect;const auto rtTransport=transport;const bool rtDuty=desired.duty;
    vh::runtime.exists=[](uint64_t)->BOOL{return TRUE;};
    vh::runtime.call=[]()->uint64_t*{
        std::fill(std::begin(ret),std::end(ret),0);
        if(current==0xD1F0E9882BD42914ull || current==RideTalk::isMale)ret[0]=1;
        else if(current==0xE5D157829F6B52FEull){if(rtInside || args.at(0)==rtHim.a)std::memcpy(ret,&rtCar,sizeof rtCar);}
        return ret;
    };
    stage=Custody::Seated;suspect=rtHim;transport=rtCar;desired.duty=true;takeRideLine();
    RideTalk ride;std::set<std::wstring> said;ULONGLONG rtNow=1000;
    const auto run=[&](ULONGLONG ms){for(const auto end=rtNow+ms;rtNow<end;)ride.tick(rtMe,rtNow+=500);};
    run(19000);expect(!takeRideLine());
    run(2000);auto line=takeRideLine();expect(line && line->person==rtHim && line->voiceGroup==1);if(line)said.insert(line->text);
    run(60000);expect(!takeRideLine());
    int spoken=1;
    for(int i=0;i<8;++i){run(70000);if((line=takeRideLine())){++spoken;said.insert(line->text);}}
    expect(said.size()==std::size(RideTalk::lines) && spoken==int(said.size()) && !takeRideLine()); // every line once, then quiet
    rtInside=false;run(1000);rtInside=true;run(19000);expect(!takeRideLine());run(2000);expect(takeRideLine().has_value()); // a new ride
    stage=Custody::Cuffed;run(200000);expect(!takeRideLine());
    stage=rtStage;suspect=rtSuspect;transport=rtTransport;desired.duty=rtDuty;
    vh::runtime.call=rtCall;vh::runtime.exists=rtExists;
    puts("Prisoner on the ride: first line after 20 s, each once, only in the officer's car.");
}
