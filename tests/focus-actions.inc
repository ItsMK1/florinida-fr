void exerciseFocusActions(){
    using F=patrol::FocusActions;
    using W=patrol::WorldInteraction;
    using A=patrol::Action;
    static bool live,despawned;
    static int presses,removed;
    static unsigned definition;
    static std::array<std::string,2> labels;
    static std::array<int,2> grants;
    const auto saved=vh::runtime.call;
    vh::runtime.call=[]()->uint64_t*{
        std::fill(std::begin(ret),std::end(ret),0);
        if(current==0xD1F0E9882BD42914ull)ret[0]=!despawned;
        else if(current==F::create){
            expect(!live && args.size()==12 && args[3]!=0 && args[7]==1);
            live=true;ret[0]=42;definition=unsigned(args[0]);labels={};grants={};
            expect(definition==0x61FC3952u || definition==0xA56AF926u);
        }else if(current==F::valid){expect(args[0]==42);ret[0]=live;}
        else if(current==F::remove){expect(live && args[0]==42);live=false;++removed;}
        else if(current==F::get){
            expect(live && args[0]==42);
            // Independent membership from playeractiongroups.zmt.
            if(args[1]==0xFA7CD27Fu)ret[0]=100;
            if(args[1]==0xB001E5EDu && definition==0xA56AF926u)ret[0]=101;
        }else if(current==W::valid)ret[0]=live && args[0]>=100 && args[0]<102;
        else if(current==W::grant){
            expect(live && !labels.at(args[0]-100).empty());
            ++grants.at(args[0]-100);
        }else if(current==W::completed)
            ret[0]=live && grants.at(args[0]-100) && int(args[0])==presses;
        else expect(current==F::distance || current==F::modifier || current==F::preset);
        return ret;
    };
    auto label=[](int child,const char* text){labels.at(child-100)=text;return true;};
    F focus;
    patrol::FieldHint patient{A::RequestEMS,civilian,{},L"EMS",5};
    expect(!focus.poll(patient,{},5,1000,label) && definition==0x61FC3952u && labels[0]=="Call EMS");
    expect(grants[0]==1 && !grants[1]);
    presses=100;
    auto press=focus.poll(patient,{},5,1050,label);
    expect(press && press->action==A::RequestEMS && press->ped==civilian && !focus.poll(patient,{},5,1100,label));
    const Ped other{22,1};
    patrol::TargetPrompt options{patrol::FreezePrompt|patrol::CuffPrompt,other,{}};
    patrol::FieldHint id{A::AskID,other,{},L"ID",5};
    presses=0;
    expect(!focus.poll(id,options,5,2000,label) && removed==1 && labels[0]=="Freeze" && labels[1]=="Request ID  |  [H] Talk");
    expect(grants[0]==1 && grants[1]==1);
    grants={};
    expect(!focus.poll(id,options,5,2520,label) && grants[0]==1 && grants[1]==1);
    presses=101;press=focus.poll(id,options,5,2600,label);
    expect(press && press->action==A::AskID && press->ped==other);
    presses=0;
    expect(!focus.poll(id,options,5,2750,label));
    presses=100;press=focus.poll(id,options,5,2820,label);
    expect(press && press->action==A::Freeze && press->ped==other);
    options.mask|=patrol::SearchPrompt;
    expect(!focus.poll(id,options,5,2900,label) && !live);
    presses=0;
    expect(!focus.poll(id,options,5,3400,label) && labels[0]=="Cuff" && labels[1]=="Search");
    presses=100;press=focus.poll(id,options,5,3450,label);
    expect(press && press->action==A::Cuff && press->ped==other);
    presses=0;options.mask=patrol::EscortPrompt|patrol::SearchPrompt;
    expect(!focus.poll({},options,5,4100,label) && labels[0]=="Escort" && labels[1]=="Search");
    options.mask=patrol::StopEscortPrompt;
    expect(!focus.poll({},options,5,4800,label) && labels[0]=="Stop escort" && labels[1].empty());
    expect(!focus.poll(id,{},6,4900,label) && !live);
    expect(!focus.poll(patient,{},5,5500,label) && live);
    despawned=true;
    expect(!focus.poll(patient,{},5,5600,label) && !live && removed==6);
    vh::runtime.call=saved;
    puts("Native action groups checked against distinct input slots, blocked until grant, re-granted, retargeted and removed.");
}
