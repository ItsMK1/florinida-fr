void exerciseWorldInteraction() {
    using W=patrol::WorldInteraction;
    static bool live,buttonDown,granted,despawned;
    static int sequence,removed;
    static Entity anchor;
    static std::string caption;
    const auto original=vh::runtime.call;
    vh::runtime.call=[]()->uint64_t* {
        std::fill(std::begin(ret),std::end(ret),0);
        if(current==0xD1F0E9882BD42914ull){ret[0]=!despawned;return ret;}
        if(current==W::create) {
            expect(!live && args.size()==11 && args[0]==0x86466347u && !args[1] && !args[2]);
            anchor={args[3],args[4]}; live=true; granted=false; caption.clear();ret[0]=++sequence;
        } else {
            expect(int(args[0])==sequence);
            if(current==W::valid)ret[0]=live;
            else if(current==W::completed){expect(granted);ret[0]=buttonDown;}
            else if(current==W::grant){expect(live && !caption.empty());granted=true;}
            else if(current==W::remove){expect(live);live=false;++removed;}
            else expect(false);
        }
        return ret;
    };
    auto label=[](int id,const char* text){expect(id==sequence && live && !granted);caption=text;return true;};
    const patrol::FieldHint driver{patrol::Action::AskID,civilian,car,L"Driver",7,true};
    const patrol::FieldHint tow{patrol::Action::MarkTowVehicle,{},car,L"Tow",7,true};
    W prompt;
    expect(!prompt.poll(driver,1000,label) && anchor==civilian && caption=="Request ID" && caption.find('|')==std::string::npos);
    buttonDown=true;
    auto pressed=prompt.poll(driver,1010,label);
    expect(pressed && W::same(*pressed,driver) && !prompt.poll(driver,1020,label));
    buttonDown=false;
    expect(!prompt.poll(tow,1700,label) && removed==1 && live && anchor==car && caption=="Mark for tow");
    buttonDown=true;
    pressed=prompt.poll(tow,1710,label);
    expect(pressed && W::same(*pressed,tow) && !prompt.poll(tow,1715,label));
    expect(!prompt.poll({},1720,label) && removed==2 && !live);
    buttonDown=false;
    prompt.poll(driver,2400,label);live=false; // a save reload invalidated the script-owned interaction
    prompt.poll(driver,2450,label);expect(!live && sequence==3);
    prompt.poll(driver,2900,label);expect(sequence==4 && live && removed==2);
    prompt.clear();
    prompt.poll(driver,3600,[](int,const char*){return false;});
    expect(!live && !prompt.id && !granted);
    prompt.poll(driver,9000,label);
    expect(live);
    buttonDown=true;despawned=true;
    expect(!prompt.poll(driver,9010,label) && !live);
    expect(!prompt.poll(tow,11000,label) && !live);
    buttonDown=despawned=false;
    // F held through the driver's Request ID never marks a car when the prompt moves to it.
    {
        static bool fKey;
        W carry;carry.fDown=[]()->bool{return fKey;};
        fKey=false;
        expect(!carry.poll(driver,20000,label) && live);
        fKey=buttonDown=true;pressed=carry.poll(driver,20100,label);
        expect(pressed && W::same(*pressed,driver));
        expect(!carry.poll(tow,20200,label) && !live && !carry.poll(tow,20600,label) && live && caption=="Mark for tow");
        expect(!carry.poll(tow,20650,label) && !carry.poll(tow,21200,label));                  // was: marked at 20650
        fKey=buttonDown=false;expect(!carry.poll(tow,21300,label));
        fKey=buttonDown=true;pressed=carry.poll(tow,21350,label);
        expect(pressed && W::same(*pressed,tow));
        carry.clear();fKey=buttonDown=false;
    }
    // The same with a controller button: F is up the whole time.
    {
        static menuInput::PadSample padNow;
        const auto holdPad=[&](unsigned buttons){padNow.connected=true;padNow.pad.wButtons=WORD(buttons);};
        W stick;stick.fDown=[]()->bool{return false;};
        stick.pad.read=[]()->menuInput::PadSample{return padNow;};
        holdPad(0);
        expect(!stick.poll(driver,22000,label) && live);
        holdPad(XINPUT_GAMEPAD_X);buttonDown=true;pressed=stick.poll(driver,22100,label);
        expect(pressed && W::same(*pressed,driver));
        expect(!stick.poll(tow,22200,label) && !live && !stick.poll(tow,22600,label) && live && caption=="Mark for tow");
        expect(!stick.poll(tow,22650,label) && !stick.poll(tow,23200,label));                  // was: marked at 22650
        holdPad(0);buttonDown=false;expect(!stick.poll(tow,23300,label));
        holdPad(XINPUT_GAMEPAD_X);buttonDown=true;pressed=stick.poll(tow,23350,label);
        expect(pressed && W::same(*pressed,tow));
        stick.clear();padNow={};buttonDown=false;
    }
    vh::runtime.call=original;
    puts("Native driver and tow interactions: entity, caption, press edge, retarget, invalidation and cleanup passed.");
}
