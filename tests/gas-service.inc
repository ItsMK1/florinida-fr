void exerciseGasService(){
    using Point=patrol::ArrowGas;
    const auto originalCall=vh::runtime.call;
    const auto originalExists=vh::runtime.exists;
    const bool wasOnDuty=patrol::desired.duty,wasOnline=patrol::online;
    const auto originalSamples=patrol::fleetSamples;
    auto& point=patrol::arrowGas;
    static Vector3 atPump=Point::forecourt;
    static float velocity=0,litres=25.4f,capacity=50.f,health=345.f;
    static bool atWheel=true,blipLive=false,acceptFill=true,acceptRepair=true;
    static int fixes=0,fills=0,healthWrites=0;
    static std::string gasBlip;
    // What the pin ends up with. A refused call is logged, returns false and changes nothing.
    static bool refuseColour=false,refuseScale=false;
    static unsigned gasParent=0,gasSprite=0,gasColour=0;
    static float gasScale=0;
    vh::runtime.call=[]()->uint64_t*{
        std::fill(std::begin(ret),std::end(ret),0);
        switch(current){
            case 0xD1F0E9882BD42914ull:ret[0]=1;break;
            case 0x18AFB44582A4E077ull:case 0x7736AFC7CCE82124ull:break;
            case 0x09692FFDAAB262ACull:
                expect(!blipLive && args.at(0)==patrol::style("blip_style_safehouse"));blipLive=true;gasBlip+='A';ret[0]=67;
                gasParent=unsigned(args[0]);gasSprite=gasColour=0;gasScale=0;break;
            case 0xBF7F4C4E327D05E8ull:ret[0]=blipLive;break;
            case 0xF812ADA38B08B2CDull:
                expect(blipLive && args.size()==3 && args[0]==67 && args[1]==0x6A226E4Eu && args[2]==1);gasBlip+='S';
                gasSprite=unsigned(args[1]);break;
            // Teal after the gas-station sprite (a sprite resets the colour), then the compact 0.8 scale.
            case 0xB8122E322D15FD34ull:
                expect(blipLive && args.size()==3 && args[0]==67 && args[1]==1 && args[2]==0xE5F3941Eu);gasBlip+='C';
                if(!refuseColour){gasColour=unsigned(args[2]);ret[0]=1;}
                break;
            case 0x84D05DA82C78BBE9ull:
                expect(blipLive && args.size()==2 && args[0]==67 && args[1]==0x3F4CCCCDu);gasBlip+='Z';
                if(!refuseScale){std::memcpy(&gasScale,&args[1],sizeof(gasScale));ret[0]=1;}
                break;
            case 0xB8555AB50D3C3625ull:expect(blipLive);blipLive=false;break;
            case 0xE5D157829F6B52FEull:std::memcpy(ret,&car,sizeof(car));break;
            case 0x8F49AC9944BF22DDull:
                expect(int(args.at(2))==-1);
                if(atWheel)std::memcpy(ret,&player,sizeof(player));
                break;
            case 0x6C660BB25792A0F9ull:std::memcpy(ret,&atPump,sizeof(atPump));break;
            case 0x5ACC207E04945AEFull:std::memcpy(ret,&velocity,sizeof(velocity));break;
            case Point::readFuel:{
                expect(args.size()==4 && args.at(0)==car.a && args.at(1)==car.b);
                expect(args[2]%16==0 && args[3]%16==0);
                *reinterpret_cast<float*>(args[2])=capacity;
                *reinterpret_cast<float*>(args[3])=litres;
                break;
            }
            case Point::fillFuel:
                expect(args.size()==3 && args[0]==car.a && args[1]==car.b && args[2]==0x3F800000u);
                ++fills;
                if(acceptFill)litres=capacity;
                break;
            case Point::fixVehicle:expect(args.size()==2 && args[0]==car.a && args[1]==car.b);++fixes;break;
            case Point::setTank:case Point::setBody:case Point::setEngine:
                expect(args.size()==3 && args[0]==car.a && args[1]==car.b && args[2]==0x447A0000u);
                ++healthWrites;
                if(acceptRepair)health=1000.f;
                break;
            case Point::getTank:case Point::getBody:case Point::getEngine:
                std::memcpy(ret,&health,sizeof(health));break;
            default:expect(false);break;
        }
        return ret;
    };
    patrol::desired.duty=true;patrol::online=true;
    point.update(player,true,patrol::shift);
    expect(blipLive && point.pin.label.find("Arrow Gas")==0 && patrol::gasServiceAvailable() && gasBlip=="ASCZ");
    expect(!patrol::busy && !patrol::pending);
    patrol::send(patrol::Action::GasService);
    expect(patrol::pending && patrol::pending->doorCar==car);
    const auto queued=*patrol::pending;
    patrol::pending.reset();patrol::completeRequestLocked();
    // A valid prompt does not authorize work on a changed or moving vehicle.
    velocity=1.f;
    expect(patrol::act(queued,player).find(L"Stop")!=std::wstring::npos && !fixes && !fills);
    velocity=0;atWheel=false;
    expect(!Point::stoppedDriver(player).valid());
    atWheel=true;atPump.z+=5.f;
    expect(!Point::stoppedDriver(player).valid());
    atPump=Point::forecourt;atPump.y+=13.f;
    expect(!Point::stoppedDriver(player).valid());
    atPump=Point::forecourt;
    Point::perform(player,Vehicle{car.a,car.b+1});
    expect(!fixes && !fills);
    expect(patrol::act(queued,player).find(L"repaired and refueled")!=std::wstring::npos);
    expect(fixes==1 && healthWrites==3 && fills==1 && litres==50.f);
    litres=42.f;point.update(player,true,patrol::shift);
    expect(fills==1 && litres==42.f);
    acceptFill=false;
    expect(Point::perform(player,car).find(L"Fuel level unconfirmed")!=std::wstring::npos && fills==2);
    acceptFill=true;health=500;acceptRepair=false;
    expect(Point::perform(player,car).find(L"Repair unconfirmed")!=std::wstring::npos && fills==3);
    acceptRepair=true;capacity=0;
    expect(Point::perform(player,car).find(L"Fuel level unconfirmed")!=std::wstring::npos && fills==3);
    capacity=50;
    vh::runtime.exists=[](uint64_t id)->BOOL{return id!=Point::readFuel;};
    expect(Point::perform(player,car).find(L"Fuel level unconfirmed")!=std::wstring::npos && fills==3);
    vh::runtime.exists=originalExists;
    patrol::desired.duty=false;point.update(player,false,patrol::shift);
    expect(!blipLive && !point.eligible.valid() && !patrol::gasServiceAvailable());
    expect(patrol::act(queued,player).find(L"duty")!=std::wstring::npos && fills==3);
    // Colour, scale, then both refused: the pin keeps its parent style and sprite, one try per blip, one note per
    // refused native, and the service stays available.
    const bool colourNoted=patrol::blipColourRefusedNoted,scaleNoted=patrol::blipScaleRefusedNoted;
    const auto noted=[](const char* text){
        return std::count_if(patrol::fleetSamples.begin(),patrol::fleetSamples.end(),
            [text](const std::string& s){return s.find(text)!=std::string::npos;});
    };
    for(const int refusal:{1,2,3}){
        refuseColour=(refusal&1)!=0;refuseScale=(refusal&2)!=0;
        patrol::blipColourRefusedNoted=patrol::blipScaleRefusedNoted=false;patrol::fleetSamples.clear();gasBlip.clear();
        patrol::desired.duty=true;
        point.update(player,true,patrol::shift);point.update(player,true,patrol::shift);
        expect(blipLive && gasBlip=="ASCZ" && patrol::gasServiceAvailable());
        expect(gasParent==patrol::style("blip_style_safehouse") && gasSprite==patrol::style("blip_store_gas_station"));
        expect(gasColour==(refuseColour?0u:0xE5F3941Eu) && gasScale==(refuseScale?0.f:.8f));
        expect(noted("Map / blip colour refused")==int(refuseColour) && noted("Map / blip scale refused")==int(refuseScale) &&
               noted("Map / blip")==int(refuseColour)+int(refuseScale));
        patrol::desired.duty=false;point.update(player,false,patrol::shift);
        expect(!blipLive && !patrol::gasServiceAvailable());
    }
    refuseColour=refuseScale=false;
    patrol::blipColourRefusedNoted=colourNoted;patrol::blipScaleRefusedNoted=scaleNoted;
    point={};patrol::fleetSamples=originalSamples;
    patrol::desired.duty=wasOnDuty;patrol::online=wasOnline;
    vh::runtime.call=originalCall;
    puts("Arrow Gas checked driver, stop, forecourt, one fill, separate repair and fuel readbacks, stale key and blip cleanup.");
}
