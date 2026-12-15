{
    // A new collection can reuse the same index. Reject stale generations.
    BYTE pool[136]{};
    pool[4]=1;pool[128]=2;pool[131]=1;pool[84]=2;
    unsigned pairs[]={1,17,2,34};
    auto addr=pairs;memcpy(pool+88,&addr,sizeof(addr));
    lockerLook::Piece items[256]{};
    expect(!lockerLook::Engine::unpack(pool,65536,items));
    expect(lockerLook::Engine::unpack(pool,131072,items)==2 && items[1].variant==34);
    pool[85]=2;expect(!lockerLook::Engine::unpack(pool,131072,items));
    auto& f=lockerFixture;f={};
    f.before={{1,2,style("heads")},{2,3,style("hair")},{3,8,style("shirts")}};
    f.officer={{4,5,style("heads")},{5,6,style("shirts")},{6,7,style("pants")},{7,8,style("boots")}};
    f.worn=f.before;f.otherStory=true;
    expect(dressJason(player,f).find(L"Switch to Jason")!=std::wstring::npos && !f.removed);
    f.otherStory=false;
    f.officer[0].category=0;
    expect(dressJason(player,f).find(L"Cannot verify")!=std::wstring::npos && !f.wearCalls);
    f.officer[0].tags[1]=style("heads"); // slot unresolved, catalog tag identifies the head
    f.reject=true;
    expect(dressJason(player,f).find(L"Cannot preserve")!=std::wstring::npos && !f.wearCalls);
    f.reject=false;f.refused=true;
    expect(dressJason(player,f).find(L"could not load")!=std::wstring::npos && f.issued==f.released);
    f.refused=false;
    expect(dressJason(player,f)==L"Jason equipped the Key Lento uniform.");
    expect(f.worn.size()==5 && f.polls==3 && f.wearCalls==1 && f.issued==f.released+2);
    expect(JasonLocker::has(f.worn,f.before[0]) && JasonLocker::has(f.worn,f.before[1]));
    expect(!JasonLocker::has(f.worn,f.officer[0]) && JasonLocker::has(f.worn,f.officer[1]));
    expect(!strcmp(lockerRig(player),"Jason") && activePlayer==player && !uniformPed.valid());
    auto good=f.worn;
    f.worn.erase(std::find_if(f.worn.begin(),f.worn.end(),[](auto& item){return item.item==5;}));
    jasonLocker.maintain(f,player,1000);jasonLocker.maintain(f,player,2000);
    expect(f.wearCalls==1);
    f.worn=f.before;
    jasonLocker.maintain(f,player,3000);expect(f.wearCalls==1);
    f.refused=true; // Test #4, hat pickup replaced the uniform and a repeat request failed.
    jasonLocker.maintain(f,player,4000);
    f.refused=false;
    expect(f.wearCalls==2 && f.worn.size()==good.size() && JasonLocker::has(f.worn,f.officer[1]));
    jasonLocker.maintain(f,player,6000);
    expect(!jasonLocker.repairAttempts);
    for(auto now:{7000u,8000u,10000u,12000u,14000u}){
        f.worn=f.before;
        jasonLocker.maintain(f,player,now);
    }
    expect(f.wearCalls==4 && jasonLocker.inspectAt==42000);
    f.worn=good;
    f.mismatch=true;
    expect(!jasonLocker.restore(f) && jasonLocker.restoring && f.issued==f.released+2);
    f.mismatch=false;
    expect(jasonLocker.restore(f) && f.issued==f.released && f.worn.size()==3 && JasonLocker::has(f.worn,f.before[2]));
    f.mismatch=true;
    expect(dressJason(player,f).find(L"Original outfit restored")!=std::wstring::npos && f.issued==f.released);
    f.mismatch=false;f.interrupt=true;
    expect(dressJason(player,f).find(L"Retry Restore")!=std::wstring::npos && jasonLocker.restoring);
    expect(!jasonLocker.restore(f) && f.issued==f.released+1);
    f.interrupt=f.otherStory=false;
    expect(jasonLocker.restore(f) && f.issued==f.released && f.worn.size()==3);
    puts("Cop Jason simulated collection copy, identity, variant, delayed load, rejection, rollback and release passed.");
}
{
    static float score=-19.25f;
    static int condition=3,writes=0,tier=6;
    static bool ignored=false;
    const auto previousCall=vh::runtime.call;
    const auto available=vh::runtime.exists;
    vh::runtime.call=[]()->uint64_t*{
        if(current==DutyProfile::tierOf){expect(args[0]==0x257E5BACu);ret[0]=tier;return ret;}
        if(current!=DutyProfile::scoreOf && current!=DutyProfile::conditionOf &&
           current!=DutyProfile::setScore && current!=DutyProfile::setCondition)return call();
        expect(args[0]==0x257E5BACu);
        if(current==DutyProfile::scoreOf)memcpy(ret,&score,4);
        if(current==DutyProfile::conditionOf)memcpy(ret,&condition,4);
        if(current==DutyProfile::setCondition){
            expect(args.size()==2);++writes;condition=int(args[1]);score=0;
        }
        if(current==DutyProfile::setScore){
            expect(args.size()==2);++writes;if(!ignored)memcpy(&score,args.data()+1,4);
        }
        return ret;
    };
    DutyProfile lock;
    const auto beforeCalls=nativeCalls;
    lock.update(false,0,0);expect(nativeCalls==beforeCalls);
    activePlayer=civilian;lock.update(true,1,100);expect(!lock.owner.valid());
    activePlayer=player;lock.update(true,1,300);expect(!lock.owner.valid() && !writes);
    tier=5;lock.update(true,1,475);expect(lock.owner==player && !writes);
    score=-90;condition=1;
    lock.update(true,1,492);expect(score==-19.25f && condition==3 && writes==2);
    condition=0;lock.update(false,2,510);
    expect(score==-19.25f && condition==3 && writes==4 && !lock.owner.valid());
    score=4.75f;lock.update(false,2,800);expect(score==4.75f && writes==4);
    lock.update(true,3,900);score=3.f;activePlayer=civilian;lock.update(true,3,1100);
    expect(!lock.owner.valid() && score==4.75f && writes==5);
    activePlayer=player;score=std::numeric_limits<float>::quiet_NaN();
    lock.update(true,3,1300);expect(lock.disabled && !lock.owner.valid() && writes==5);
    score=-45;vh::runtime.exists=[](uint64_t id)->BOOL{return id!=DutyProfile::setCondition;};
    lock.update(true,5,1400);expect(lock.disabled && writes==5);
    vh::runtime.exists=available;
    lock.update(true,7,1500);score=-51;ignored=true;lock.update(true,7,1700);
    expect(lock.disabled && score==-51 && writes==6);
    lock.update(true,7,1900);expect(writes==6);
    vh::runtime.call=previousCall;
    puts("Jason duty profile simulation passed including condition changes, release, identity, rejected writes and invalid reads.");
}
