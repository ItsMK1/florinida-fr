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
    expect(dressJason(player,f).find(L"Cannot fit")!=std::wstring::npos && !f.wearCalls);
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
    f.before.push_back({91,92,0x7272}); // player-only unclassified neck piece
    f.officer.push_back({93,94,0x7373}); // unclassified donor geometry must never transfer
    f.worn=f.before;
    expect(dressJason(player,f)==L"Jason equipped the Key Lento uniform.");
    expect(JasonLocker::has(f.worn,f.before.back()) && !JasonLocker::wears(f.worn,f.officer.back()));
    expect(jasonLocker.restore(f) && f.issued==f.released);
    puts("Cop Jason simulated collection copy, identity, variant, delayed load, rejection, rollback and release passed.");
}
{
    auto& f=lockerFixture;f={};
    f.before={{1,1,style("heads")},{2,1,style("shirts")}};
    f.officer={{3,1,style("heads")},{0x573649afu,7,style("shirts")},{4,1,style("pants")},
               {5,1,style("boots")},{0x8d2b1dc5u,8,style("badges")}};
    f.worn=f.before;
    expect(dressJason(player,f)==L"Jason equipped the Key Lento uniform.");
    auto exact=f.worn;
    // The same badge in another variant used to be ignored. Reapply it once.
    for(auto& item:f.worn)if(item.item==0x8d2b1dc5u)item.variant=42;
    jasonLocker.maintain(f,player,1000);jasonLocker.maintain(f,player,2000);
    expect(f.wearCalls==2 && JasonLocker::has(f.worn,f.officer[4]));
    jasonLocker.maintain(f,player,4000);
    // A shirt variant permanently forced by the game never causes a repair loop.
    for(auto& item:f.worn)if(item.item==0x573649afu)item.variant=55;
    f.mismatch=true;
    for(auto now:{5000u,6000u,8000u,10000u,15000u})jasonLocker.maintain(f,player,now);
    expect(f.wearCalls==3 && !jasonLocker.restoring);
    f.mismatch=false;f.worn=exact;
    expect(jasonLocker.restore(f) && f.issued==f.released);
    puts("Cop Jason verified shirt and badge variants corrected once per loss.");
}
{
    static unsigned beltRemovals=0;
    static bool ignoreTakeOff=false;
    const auto invokeBeforeBelt=vh::runtime.call;
    vh::runtime.call=[]()->uint64_t*{
        if(current!=JasonLocker::takeOffPiece)return call();
        const unsigned id=lockerFixture.story==unsigned(luciaChoice)?0x1cd3b40fu:0x03b49e0fu;
        expect(args.size()==3 && args[0]==player.a && args[1]==player.b && args[2]==id);
        ++beltRemovals;
        auto& items=lockerFixture.worn;
        if(!ignoreTakeOff)items.erase(std::remove_if(items.begin(),items.end(),[&](const auto& item){return item.item==id;}),items.end());
        return ret;
    };
    for(auto record:{unsigned(jasonChoice),unsigned(luciaChoice)})for(bool owned:{false,true}){
        auto& f=lockerFixture;f={};f.story=record;
        const unsigned id=record==unsigned(luciaChoice)?0x1cd3b40fu:0x03b49e0fu;
        f.officer={{1,1,style("heads")},{2,1,style("shirts")},{3,1,style("pants")},{4,1,style("boots")},{id,9,style("belts")}};
        f.before={{8,2,style("heads")},{9,7,style("shirts")}};
        if(owned)f.before.push_back(f.officer.back());
        f.worn=f.before;beltRemovals=0;
        expect(dressStory(player,f,record).find(L"equipped")!=std::wstring::npos && !beltRemovals);
        // Simulate an accepted restore that leaves only the issued belt next to
        // the original clothes. Until the original shirt is back, do nothing.
        f.mismatch=true;
        expect(!jasonLocker.restore(f) && !beltRemovals);
        f.worn=f.before;
        if(!owned){
            f.worn.push_back(f.officer.back());ignoreTakeOff=true;
            expect(!jasonLocker.restore(f) && beltRemovals==1 && jasonLocker.restoring);
            ignoreTakeOff=false;
        }
        expect(jasonLocker.restore(f) && beltRemovals==(owned?0u:2u) && f.issued==f.released);
        expect(f.worn.size()==f.before.size() && JasonLocker::has(f.worn,f.officer.back())==owned);
    }
    vh::runtime.call=invokeBeforeBelt;
    puts("Locker verified complete original before removing an issued belt, retried a failed removal and preserved pre-existing belts.");
}
{
    // R10 live, 16:46:04. The male reference carried duty belt 03b49e0f variant 44e21c90, six other clothing pieces were
    // copied, and Jason was "equipped" with his plain trouser belt gone and no duty belt. Its slot or tags were not a
    // clothing slot. Each raw form must now give the exact belt, keep his body, and hold through repair and restore.
    static constexpr unsigned kbBelt=0x03b49e0fu,kbVariant=0x44e21c90u;
    // R11: the slot the game's wardrobe metadata gives 03b49e0f, as raw data and not through style().
    static constexpr unsigned kbReal=0xcb9390d3u;
    static bool kbLoseInsert=false,kbLoseWorn=false,kbExtraWorn=false;
    static unsigned kbTaken=0;
    const auto kbCall=vh::runtime.call;
    vh::runtime.call=[]()->uint64_t*{
        auto& kbWorn=lockerFixture.worn;
        auto kbErase=[&]{kbWorn.erase(std::remove_if(kbWorn.begin(),kbWorn.end(),[](const auto& piece){return piece.item==kbBelt;}),kbWorn.end());};
        if(kbLoseInsert && current==JasonLocker::insert && unsigned(args[1])==kbBelt){ // accepted, never added
            std::fill(std::begin(ret),std::end(ret),0);ret[0]=1;return ret;
        }
        if(current==JasonLocker::takeOffPiece){
            expect(args.size()==3 && args[0]==player.a && args[2]==kbBelt);
            ++kbTaken;kbErase();return ret;
        }
        auto* kbResult=call();
        if(kbLoseWorn && current==JasonLocker::putOn)kbErase(); // accepted, never worn
        if(kbExtraWorn && current==JasonLocker::putOn)kbWorn.push_back({77,1,style("skin")}); // on the ped only
        return kbResult;
    };
    auto& f=lockerFixture;
    // One log line of this dressing that starts with the event and contains the text.
    auto kbLogged=[](const std::string& kbEvent,const std::string& kbText){
        return std::any_of(fleetSamples.begin(),fleetSamples.end(),[&](const auto& line){
            return line.find("Locker / Cop Jason / "+kbEvent)==0 && line.find(kbText)!=std::string::npos;
        });
    };
    const std::string kbAll="44e21c90 44e21c90 44e21c90 44e21c90 (",kbNoBelt="44e21c90 44e21c90 44e21c90 ffffffff (";
    // kbPouch: other pieces in the belt's real slot whose item keys FFR does not know, one on each side.
    auto kbDress=[&](unsigned kbSlot,unsigned kbTag,bool kbPouch=false){
        f={};kbTaken=0;fleetSamples.clear();
        f.before={{1,1,style("heads")},{2,1,style("hair")},{3,2,style("skin")},{4,1,style("shirts")},{5,1,style("pants")},
                  {6,1,style("belts")}}; // 6: his own plain trouser belt
        lockerLook::Piece kbPiece{kbBelt,kbVariant,kbSlot};kbPiece.tags[0]=kbTag;
        f.officer={{11,1,style("heads")},{0x573649afu,kbVariant,style("shirts")},{0x1a8eda4au,kbVariant,style("pants")},
                   {12,1,style("boots")},{0x8d2b1dc5u,kbVariant,style("badges")},{13,1,style("hats")},
                   {0xe9bf656du,kbVariant,style("patches")},kbPiece,{14,1,0x7373u}};
        if(kbPouch){f.before.push_back({7,1,kbReal});f.officer.push_back({15,kbVariant,kbReal});}
        f.worn=f.before;
        return dressJason(player,f);
    };
    struct KbRaw {unsigned category,tag;};
    for(const auto& kbForm:{KbRaw{kbReal,0u},KbRaw{0x7171u,0u},KbRaw{0u,style("skin")},KbRaw{style("bodies"),0u},KbRaw{style("hats"),0u},
                            KbRaw{style("belts"),0u}}){
        expect(kbDress(kbForm.category,kbForm.tag)==L"Jason equipped the Key Lento uniform." && f.wearCalls==1);
        const auto good=f.worn;const auto kbDuty=f.officer[7],kbHat=f.officer[5];
        expect(std::count_if(good.begin(),good.end(),[](const auto& piece){return piece.item==kbBelt;})==1 && JasonLocker::has(good,kbDuty));
        // Face, hair and skin stay his; his plain belt is replaced; no donor head or unknown piece.
        for(size_t i:{0u,1u,2u})expect(JasonLocker::has(good,f.before[i]));
        expect(!JasonLocker::wears(good,f.before[5]) && !JasonLocker::wears(good,f.officer[0]) && !JasonLocker::wears(good,f.officer[8]));
        // Both collections a repair can use hold it, also when the raw slot says cap.
        expect(jasonLocker.bareLook!=JasonLocker::none && JasonLocker::has(f.collections[jasonLocker.dutyLook],kbDuty) &&
               JasonLocker::has(f.collections[jasonLocker.bareLook],kbDuty) && !JasonLocker::has(f.collections[jasonLocker.bareLook],kbHat));
        // Belt alone lost, cap off by choice: one repair brings it back, the cap stays off.
        auto noBelt=good;
        noBelt.erase(std::remove_if(noBelt.begin(),noBelt.end(),[](const auto& piece){return piece.item==kbBelt || piece.item==13;}),noBelt.end());
        f.worn=noBelt;
        jasonLocker.maintain(f,player,1000);jasonLocker.maintain(f,player,2000);
        expect(f.wearCalls==2 && JasonLocker::has(f.worn,kbDuty) && !JasonLocker::has(f.worn,kbHat));
        jasonLocker.maintain(f,player,4000);
        expect(!jasonLocker.lossChecks && !jasonLocker.insigniaAttempted);
        // The game keeps removing it: one attempt for that loss, never a loop.
        f.mismatch=true;f.worn=noBelt;
        for(auto now:{5000u,6000u,8000u,10000u,15000u,60000u})jasonLocker.maintain(f,player,now);
        expect(f.wearCalls==3 && !jasonLocker.restoring);
        // Off duty: the original comes back, an issued belt left behind is taken off, and everything is released.
        f.worn=f.before;f.worn.push_back(kbDuty);
        expect(jasonLocker.restore(f) && kbTaken==1 && f.issued==f.released && f.worn.size()==f.before.size());
        for(const auto& item:f.before)expect(JasonLocker::has(f.worn,item));
        expect(!jasonLocker.owner.valid());
    }
    {
        // R11: the slot itself is recognised, not only the belt's item key. The key fallback alone fails here: it
        // rewrites the slot, counts the belt as known by key and leaves out piece 15, which has no known key.
        lockerLook::Look kbSame{{kbBelt,kbVariant,kbReal},{15,kbVariant,kbReal}};
        expect(!JasonLocker::classify(kbSame) && kbSame[0].category==kbReal && kbSame[1].category==kbReal);
        expect(style("beltattachments")==kbReal && JasonLocker::gear(kbReal) && !JasonLocker::body(kbReal) &&
               !JasonLocker::headwear(kbReal) && !JasonLocker::role(kbReal));
        kbExtraWorn=true;
        expect(kbDress(kbReal,0u,true)==L"Jason equipped the Key Lento uniform.");
        kbExtraWorn=false;
        expect(JasonLocker::has(f.worn,f.officer[7]) && JasonLocker::has(f.worn,f.officer[9]) && !JasonLocker::wears(f.worn,f.before[6]));
        for(size_t i:{0u,1u,2u})expect(JasonLocker::has(f.worn,f.before[i]));
        expect(!JasonLocker::wears(f.worn,f.officer[0]) && !JasonLocker::wears(f.worn,f.officer[8]));
        expect(kbLogged("top 1","footwear 1 / 0 by KLPD item key") && kbLogged("top 1","left out 1 / first 00007373 "));
        // The merged line is the prepared collection, the verified line what the ped wears (one piece more here).
        const auto kbMerged=f.collections[jasonLocker.dutyLook].size();
        expect(f.worn.size()==kbMerged+1);
        expect(kbLogged("merged outfit, not worn yet / "+std::to_string(kbMerged)+" items",kbAll) &&
               kbLogged("verified worn outfit / "+std::to_string(kbMerged+1)+" items",kbAll) &&
               kbLogged("worn outfit and identity confirmed","/ duty belt worn"));
        // His own piece in that slot comes back, both issued ones are gone.
        expect(jasonLocker.restore(f) && f.issued==f.released && f.worn.size()==f.before.size());
        for(const auto& item:f.before)expect(JasonLocker::has(f.worn,item));
    }
    // Lost between the reference and the merged outfit: refused before anything is worn.
    kbLoseInsert=true;
    expect(kbDress(kbReal,0u)==L"Could not fit the duty belt. Clothes unchanged." && !f.wearCalls && !jasonLocker.owner.valid());
    expect(kbLogged("reference / ",kbAll) && kbLogged("merged outfit, not worn yet / ",kbNoBelt) &&
           !kbLogged("verified worn outfit","") && !kbLogged("worn outfit and identity confirmed",""));
    expect(kbDress(0x7171u,0u).find(L"Clothes unchanged")!=std::wstring::npos && !f.wearCalls && !jasonLocker.owner.valid() &&
           f.issued==f.released && f.removed==1);
    kbLoseInsert=false;
    // Merged but never on the ped: rolled back to the original, not reported as equipped.
    kbLoseWorn=true;
    expect(kbDress(kbReal,0u)==L"Uniform failed. Original outfit restored." && f.worn.size()==f.before.size());
    expect(kbLogged("merged outfit, not worn yet / ",kbAll) && kbLogged("unconfirmed worn outfit / ",kbNoBelt) &&
           !kbLogged("verified worn outfit","") && !kbLogged("worn outfit and identity confirmed",""));
    expect(kbDress(0x7171u,0u)==L"Uniform failed. Original outfit restored." && f.wearCalls==2 && !jasonLocker.owner.valid() &&
           f.issued==f.released && f.worn.size()==f.before.size());
    for(const auto& item:f.before)expect(JasonLocker::has(f.worn,item));
    kbLoseWorn=false;
    {
        // Keys: the exact duty belts beat a body or unknown slot. The male shirt has no key fallback.
        lockerLook::Look kbKeys{{kbBelt,1,style("skin")},{0x1cd3b40fu,1,style("skin")},{kbBelt,1,0x7171u},{0x573649afu,1,0x7171u}};
        expect(JasonLocker::classify(kbKeys)==3 && kbKeys[0].category==style("belts") && kbKeys[1].category==style("belts") &&
               kbKeys[2].category==style("belts") && kbKeys[3].category==0x7171u);
    }
    vh::runtime.call=kbCall;
    puts("Cop Jason R11: duty belt copied by its real beltattachments slot, key fallback kept, merged and worn kits logged apart, repaired once per loss, removed off duty, never a success without it.");
}
{
    // Cop Lucia. The same story wardrobe flow with the female KLPD reference.
    auto& f=lockerFixture;f={};
    f.before={{21,2,style("heads")},{22,3,style("hair")},{23,8,style("shirts")}};
    f.officer={{24,5,style("heads")},{25,6,style("shirts")},{26,7,style("pants")},{27,8,style("boots")}};
    f.worn=f.before;f.spawned=0;
    // Wrong actor. Jason can't take Lucia's choice, through either path.
    f.story=unsigned(jasonChoice);
    expect(dressLucia(player,f)==L"Switch to Lucia in free roam first." && !f.spawned && !f.wearCalls);
    expect(wear(player,luciaChoice)==L"Switch to Lucia in free roam first." && !f.spawned);
    // And Lucia can't take Jason's.
    f.story=unsigned(luciaChoice);
    expect(dressJason(player,f)==L"Switch to Jason in free roam first." && !f.spawned && !f.wearCalls);
    expect(dressLucia(player,f)==L"Lucia equipped the Key Lento uniform.");
    // Test 19: the verified reference stays hidden until restore.
    expect(f.spawned==::fleet::keyLentoFemaleOfficer && !f.removed && f.wearCalls==1 && f.issued==f.released+2);
    expect(jasonLocker.source==civilian && jasonLocker.sourceModel==::fleet::keyLentoFemaleOfficer);
    // Her face and hair stay, the female uniform's clothing is merged in.
    expect(f.worn.size()==5 && JasonLocker::has(f.worn,f.before[0]) && JasonLocker::has(f.worn,f.before[1]));
    expect(!JasonLocker::has(f.worn,f.before[2]) && !JasonLocker::has(f.worn,f.officer[0]));
    for(size_t i=1;i<f.officer.size();++i)expect(JasonLocker::has(f.worn,f.officer[i]));
    expect(jasonLocker.owner==player && jasonLocker.who==unsigned(luciaChoice));
    expect(!strcmp(lockerRig(player),"Lucia") && activePlayer==player && !uniformPed.valid());
    expect(dressLucia(player,f).find(L"before dressing Lucia again")!=std::wstring::npos);
    expect(dressJason(player,f)==L"Use Restore story character before changing uniform." && f.wearCalls==1);
    // Maintenance reapplies her duty collection, never for another actor.
    const auto good=f.worn;
    f.worn=f.before;f.story=unsigned(jasonChoice);
    jasonLocker.maintain(f,player,1000);jasonLocker.maintain(f,player,2000);
    jasonLocker.maintain(f,civilian,3000);
    expect(f.wearCalls==1 && !jasonLocker.lossChecks);
    f.story=unsigned(luciaChoice);
    jasonLocker.maintain(f,player,4000);jasonLocker.maintain(f,player,5000);
    expect(f.wearCalls==1 && jasonLocker.loadUntil);
    jasonLocker.maintain(f,player,5050);
    expect(f.wearCalls==2 && f.worn.size()==good.size() && JasonLocker::has(f.worn,f.officer[1]));
    // Restoration puts Lucia's own outfit back and clears the owner.
    expect(jasonLocker.restore(f) && f.issued==f.released && f.worn.size()==3 && JasonLocker::has(f.worn,f.before[2]));
    expect(!jasonLocker.owner.valid() && jasonLocker.who==unsigned(jasonChoice) && !strcmp(lockerRig(player),"other"));
    expect(f.removed==1 && !jasonLocker.source.valid());
    // A failed uniform check restores Lucia, not Jason.
    f.mismatch=true;
    expect(dressLucia(player,f)==L"Uniform failed. Original outfit restored." && f.issued==f.released);
    expect(!jasonLocker.owner.valid() && f.removed==2);
    f.mismatch=false;
    // A wrong reference model is rejected and the temporary ped removed.
    lockerFixture.story=unsigned(luciaChoice);
    {
        const auto savedReferenceSpawn=vh::runtime.spawnPed;
        vh::runtime.spawnPed=[](uint64_t,Vector3,float,Ped* result)->BOOL{
            lockerFixture.spawned=::fleet::keyLentoOfficer;*result=civilian;return TRUE;
        };
        expect(dressLucia(player,f)==L"Female Key Lento uniform could not load." && f.removed==3 && !jasonLocker.owner.valid());
        vh::runtime.spawnPed=savedReferenceSpawn;
    }
    f.story=unsigned(jasonChoice);
    puts("Cop Lucia simulated wrong actor rejection, female reference, outfit merge, maintenance, restoration and failure rollback passed.");
}
{
    // Test 13, Cop Lucia. Her own copy keeps her skin, body and tattoos. Only the
    // named KLPD clothing and gear come from the reference, never its body or
    // unknown slots. The cap is the player's choice and repairs are bounded.
    auto& f=lockerFixture;f={};
    f.story=unsigned(luciaChoice);
    const auto uppr=style("uppr"),lowr=style("lowr"); // Slots the classifier doesn't know.
    f.before={{31,1,style("heads")},{32,1,style("hair")},{33,4,style("skin")},{34,2,uppr},
              {35,1,style("tattoos")},{36,1,style("shirts")},{37,1,style("hats")}};
    const lockerLook::Look klpd={{41,5,style("heads")},{42,6,style("skin")},{43,1,lowr},{44,2,uppr},
        {45,1,style("shirts")},{46,1,style("pants")},{47,1,style("boots")},{48,1,style("belts")},
        {37,3,style("hats")},{49,1,style("badges")}};
    f.worn=f.before;
    // A reference with only body and unknown slots is refused, clothes unchanged.
    f.officer={klpd[0],klpd[2],klpd[3],klpd[6]};
    expect(dressLucia(player,f).find(L"Cannot verify")!=std::wstring::npos && !f.wearCalls && !jasonLocker.owner.valid());
    f.officer=klpd;
    expect(dressLucia(player,f)==L"Lucia equipped the Key Lento uniform.");
    expect(f.wearCalls==1 && f.issued==f.released+3); // Original, full and capless duty copies.
    const auto good=f.worn;
    // Her face, hair, skin, unknown torso and tattoos stay. No donor head, skin or body.
    for(size_t i:{0u,1u,2u,3u,4u})expect(JasonLocker::has(good,f.before[i]));
    for(size_t i:{0u,1u,2u,3u})expect(!JasonLocker::has(good,klpd[i]));
    for(size_t i=4;i<klpd.size();++i)expect(JasonLocker::has(good,klpd[i]));
    expect(good.size()==11 && !JasonLocker::has(good,f.before[5]) && !JasonLocker::has(good,f.before[6]));
    // Mixed variants. Her hat item appears once, in the KLPD variant.
    expect(std::count_if(good.begin(),good.end(),[](const auto& piece){return piece.item==37;})==1);
    // The saved original stays pristine.
    const auto& pristine=f.collections[jasonLocker.saved];
    expect(pristine.size()==f.before.size());
    for(auto& item:f.before)expect(JasonLocker::has(pristine,item));
    // Cap off, belt and badge gone, shirt in another variant. None is a loss.
    auto capless=good;
    capless.erase(std::find_if(capless.begin(),capless.end(),[](const auto& piece){return piece.item==37;}));
    f.worn=capless;
    f.worn.erase(std::remove_if(f.worn.begin(),f.worn.end(),[](const auto& piece){return piece.item==48 || piece.item==49;}),
                 f.worn.end());
    std::find_if(f.worn.begin(),f.worn.end(),[](const auto& piece){return piece.item==45;})->variant=9;
    for(auto now:{1000u,2000u,3000u})jasonLocker.maintain(f,player,now);
    expect(f.wearCalls==1 && !jasonLocker.lossChecks);
    // Actual loss with the cap off. The repair keeps the cap off.
    // A damaged live collection no longer contains her managed skin or tattoo.
    // Both must come back from the verified locker copy, with no donor body.
    lockerLook::Look lost={f.before[0],f.before[1],klpd[6]};
    f.worn=lost;
    jasonLocker.maintain(f,player,4000);jasonLocker.maintain(f,player,5000);
    expect(f.wearCalls==1 && jasonLocker.loadUntil);
    jasonLocker.maintain(f,player,5050);
    expect(f.wearCalls==2 && f.worn.size()==capless.size() && !JasonLocker::has(f.worn,klpd[8]));
    for(auto& item:capless)expect(JasonLocker::has(f.worn,item));
    jasonLocker.maintain(f,player,7000);
    // Test 13, uniform gone except boots and cap. The repair keeps the cap on.
    lost.push_back(klpd[8]);f.worn=lost;
    jasonLocker.maintain(f,player,8000);jasonLocker.maintain(f,player,9000);
    jasonLocker.maintain(f,player,9050);
    expect(f.wearCalls==3 && f.worn.size()==good.size() && JasonLocker::has(f.worn,klpd[8]));
    // A minute intact ends the loss episode.
    jasonLocker.maintain(f,player,11000);jasonLocker.maintain(f,player,71000);
    expect(!jasonLocker.episodeRepairs && !jasonLocker.halted);
    // Test 15. The native accepts a request, but a subsequent read shows no
    // change. Each repair must use a fresh load, never a cached "success".
    lost.pop_back();f.worn=lost;f.mismatch=true;
    jasonLocker.maintain(f,player,72000);jasonLocker.maintain(f,player,72100);
    jasonLocker.maintain(f,player,72150);
    const unsigned caplessRequest=jasonLocker.repairLook;
    expect(f.wearCalls==4 && !jasonLocker.restoring && caplessRequest!=jasonLocker.dutyLook &&
        !JasonLocker::has(f.collections[caplessRequest],klpd[8]));
    jasonLocker.maintain(f,player,73000);
    jasonLocker.maintain(f,player,73050);
    expect(f.wearCalls==5 && jasonLocker.repairLook!=caplessRequest && f.collections[caplessRequest].empty() &&
        JasonLocker::has(f.collections[jasonLocker.repairLook],klpd[8]) && !jasonLocker.restoring);
    jasonLocker.maintain(f,player,74000);
    expect(f.wearCalls==5 && jasonLocker.restoring && !jasonLocker.halted && !jasonLocker.retryAt);
    // The patrol loop restores the saved story clothes on its next tick.
    f.mismatch=false;
    // Restore puts her own outfit back and releases all three collections.
    expect(jasonLocker.restore(f) && f.issued==f.released && f.worn.size()==f.before.size());
    for(auto& item:f.before)expect(JasonLocker::has(f.worn,item));
    expect(!jasonLocker.owner.valid() && !jasonLocker.halted && jasonLocker.bareLook==JasonLocker::none);
    f.story=unsigned(jasonChoice);
    puts("Cop Lucia keeps her body and cap choice. Test 15 repeated false success led to a verified original outfit.");
}
{
    // QA, minimal kit. Only shirt, pants, boots and cap are recognised. Losing
    // shirt and pants with boots and cap kept is a loss. No top or no pants is refused.
    auto& f=lockerFixture;f={};
    f.story=unsigned(luciaChoice);
    const auto unknown=style("lowr");
    // VISE _full tags and the female KLPD item keys name a slot the classifier lacks.
    lockerLook::Look tagged{{68,1,unknown},{0xc6ce2dd2u,1,unknown},{0x93cb929bu,1,style("skin")}};
    tagged[0].tags[3]=style("shirts_full");
    expect(JasonLocker::classify(tagged)==1 && JasonLocker::role(tagged[0].category)==1 &&
           JasonLocker::role(tagged[1].category)==1 && tagged[2].category==style("skin"));
    // Lucia in a skirt, bra and dress. Those come off, her skin and tattoos stay.
    f.before={{51,1,style("heads")},{52,1,style("hair")},{53,2,style("skin")},{54,1,style("tattoos")},
              {55,1,style("skirts")},{56,1,style("bras")},{57,1,style("dress")}};
    lockerLook::Piece pants{64,1,unknown};pants.tags[2]=style("pants");
    const lockerLook::Look minimal={{61,5,style("heads")},{62,6,style("skin")},{63,1,unknown},
        {0xc6ce2dd2u,3,0},pants,{65,1,style("boots")},{66,1,style("hats")},{67,1,style("uppr")}};
    f.worn=f.before;
    // No top, then no pants. Her clothes stay on.
    for(auto gone:{0xc6ce2dd2u,64u}){
        f.officer.clear();
        for(auto& piece:minimal)if(piece.item!=gone)f.officer.push_back(piece);
        expect(dressLucia(player,f)==L"Female Key Lento uniform is incomplete. Clothes unchanged.");
        expect(!f.wearCalls && !jasonLocker.owner.valid() && f.issued==f.released && f.worn.size()==f.before.size());
    }
    f.officer=minimal;
    expect(dressLucia(player,f)==L"Lucia equipped the Key Lento uniform." && f.issued==f.released+3);
    const auto good=f.worn;
    for(size_t i:{0u,1u,2u,3u})expect(JasonLocker::has(good,f.before[i]));
    for(size_t i:{4u,5u,6u})expect(!JasonLocker::has(good,f.before[i]));
    for(size_t i:{3u,4u,5u,6u})expect(JasonLocker::has(good,minimal[i]));
    for(size_t i:{0u,1u,2u,7u})expect(!JasonLocker::has(good,minimal[i]));
    expect(good.size()==8);
    // Shirt and pants gone, boots and cap kept, as in the QA probe. Repaired with the cap.
    lockerLook::Look lost={f.before[0],f.before[1],f.before[2],f.before[3],minimal[5],minimal[6]};
    f.worn=lost;
    jasonLocker.maintain(f,player,1000);jasonLocker.maintain(f,player,2000);
    jasonLocker.maintain(f,player,2050);
    expect(f.wearCalls==2 && f.worn.size()==good.size() && JasonLocker::has(f.worn,minimal[3]) &&
           JasonLocker::has(f.worn,minimal[4]) && JasonLocker::has(f.worn,minimal[6]));
    jasonLocker.maintain(f,player,4000);
    // Again with the cap off. Repaired without it.
    lost.pop_back();f.worn=lost;
    jasonLocker.maintain(f,player,5000);jasonLocker.maintain(f,player,6000);
    jasonLocker.maintain(f,player,6050);
    expect(f.wearCalls==3 && f.worn.size()==good.size()-1 && JasonLocker::has(f.worn,minimal[3]) &&
           !JasonLocker::has(f.worn,minimal[6]));
    jasonLocker.maintain(f,player,7000);
    // A single missing core garment is enough. A transient loss that resolves on its own is ignored.
    f.worn=good;
    f.worn.erase(std::find_if(f.worn.begin(),f.worn.end(),[](const auto& piece){return piece.item==0xc6ce2dd2u;}));
    jasonLocker.maintain(f,player,8000);jasonLocker.maintain(f,player,8100);
    jasonLocker.maintain(f,player,8150);
    expect(f.wearCalls==4 && JasonLocker::has(f.worn,minimal[3]));
    jasonLocker.maintain(f,player,9000);
    f.worn=lost;jasonLocker.maintain(f,player,9500);f.worn=good;jasonLocker.maintain(f,player,9600);
    expect(f.wearCalls==4 && !jasonLocker.lossChecks && !jasonLocker.repairAttempts);
    // The title accepted the capless request but left the missing garments off.
    // The second request restores the complete, initially verified duty kit.
    f.mismatch=true;f.worn=lost;
    jasonLocker.maintain(f,player,10000);jasonLocker.maintain(f,player,10100);
    jasonLocker.maintain(f,player,10150);
    expect(f.wearCalls==5 && !JasonLocker::has(f.worn,minimal[3]));
    f.mismatch=false;
    jasonLocker.maintain(f,player,10900);jasonLocker.maintain(f,player,10950);jasonLocker.maintain(f,player,11700);
    expect(f.wearCalls==6 && !jasonLocker.restoring && !jasonLocker.repairAttempts);
    for(const auto& item:good)expect(JasonLocker::has(f.worn,item));
    // Restore brings back her own skirt, bra and dress.
    expect(jasonLocker.restore(f) && f.issued==f.released && f.worn.size()==f.before.size());
    for(auto& item:f.before)expect(JasonLocker::has(f.worn,item));
    f.story=unsigned(jasonChoice);
    puts("Cop Lucia QA minimal kit, KLPD item keys, overlapping garments, incomplete outfit refusal, core loss and restore passed.");
}
{
    // Test 18, 19:18:13. Shirt, pants, badge and belt gone, cap off. Both fresh
    // builds inserted the snapshot into an empty collection in snapshot order and
    // the badge 48fe568a was refused. Model: the badge only goes into a collection
    // that already holds a top. badgeBlocked: the badge cannot be inserted at all.
    auto& f=lockerFixture;f={};
    f.story=unsigned(luciaChoice);
    static bool badgeBlocked,noAppearance;badgeBlocked=noAppearance=false;
    const auto previousCall=vh::runtime.call;
    vh::runtime.call=[]()->uint64_t*{
        if(noAppearance && current==JasonLocker::appearance){ret[0]=ret[1]=0;return ret;}
        if(current==JasonLocker::insert && (args[1]&0xffffffffu)==0x48fe568au){
            const auto& v=lockerFixture.collections[args[0]];
            const bool top=std::any_of(v.begin(),v.end(),[](const auto& piece){return JasonLocker::role(piece.category)==1;});
            if(badgeBlocked || !top){ret[0]=0;return ret;}
        }
        return call();
    };
    f.before={{81,1,style("heads")},{82,1,style("hair")},{83,2,style("skin")},{84,1,style("tattoos")},{85,1,style("skirts")}};
    // Model the badge and belt appearing ahead of the shirt.
    const lockerLook::Look klpd={{91,5,style("heads")},{0x48fe568au,0x44e21c90u,style("badges")},
        {0x1cd3b40fu,0x44e21c90u,style("belts")},{0xc6ce2dd2u,0x44e21c90u,style("shirts")},
        {0x93cb929bu,0x44e21c90u,style("pants")},{0xe5783f10u,1,style("boots")},{0x0430cb46u,1,style("hats")}};
    {
        // The Test 18 refusal: a fresh, empty collection does not take the badge.
        JasonLocker::Collection empty;
        expect(empty.reserve() && !vh::invoke<bool>(JasonLocker::insert,empty.id,(uint64_t(0x44e21c90u)<<32)|0x48fe568au));
    }
    f.worn=f.before;f.officer=klpd;
    expect(dressLucia(player,f)==L"Lucia equipped the Key Lento uniform.");
    const auto good=f.worn;
    expect(good.size()==10 && JasonLocker::has(good,klpd[1]) && JasonLocker::has(good,klpd[6]) && !JasonLocker::has(good,klpd[0]));
    // 5 missing, 0 variant, cap 0. The repair starts from her worn copy, puts the
    // garments in before the badge, and keeps the cap off.
    const lockerLook::Look lost={f.before[0],f.before[1],f.before[2],f.before[3],klpd[5]};
    f.worn=lost;
    jasonLocker.maintain(f,player,1000);jasonLocker.maintain(f,player,1100);
    jasonLocker.maintain(f,player,1150);
    expect(f.wearCalls==2 && f.worn.size()==good.size()-1 && !JasonLocker::has(f.worn,klpd[6]) && !jasonLocker.restoring);
    for(size_t i:{1u,2u,3u,4u,5u})expect(JasonLocker::has(f.worn,klpd[i]));
    for(size_t i:{0u,1u,2u,3u})expect(JasonLocker::has(f.worn,f.before[i]));
    // The uniform holds: no further requests.
    jasonLocker.maintain(f,player,2000);jasonLocker.maintain(f,player,3000);
    expect(f.wearCalls==2 && !jasonLocker.lossChecks);
    // As with Jason, new requests can be refused while the saved capless
    // appearance is still usable. Neither the cap nor story clothes should return.
    badgeBlocked=true;f.refused=true;f.worn=lost;
    jasonLocker.maintain(f,player,4000);jasonLocker.maintain(f,player,4100);
    expect(jasonLocker.repairLook==jasonLocker.bareLook && jasonLocker.bareLook!=JasonLocker::none && jasonLocker.loadUntil);
    jasonLocker.maintain(f,player,4150);
    expect(f.wearCalls==3 && f.worn.size()==good.size()-1 && !jasonLocker.restoring);
    for(const auto& item:good)expect(JasonLocker::has(f.worn,item)==(item.item!=klpd[6].item));
    jasonLocker.maintain(f,player,5000);
    expect(f.wearCalls==3 && !jasonLocker.lossChecks);
    // Safe failure: no badge and no duty request either. No partial outfit is
    // worn; after both attempts the original story outfit is scheduled.
    noAppearance=true;f.worn=lost;
    jasonLocker.maintain(f,player,6000);jasonLocker.maintain(f,player,6100);
    jasonLocker.maintain(f,player,11100);
    expect(f.wearCalls==3 && !jasonLocker.restoring && jasonLocker.repairAttempts==2);
    jasonLocker.maintain(f,player,16100);
    expect(f.wearCalls==3 && jasonLocker.restoring);
    f.refused=noAppearance=false;
    expect(jasonLocker.restore(f) && f.issued==f.released && f.worn.size()==f.before.size());
    for(auto& item:f.before)expect(JasonLocker::has(f.worn,item));
    vh::runtime.call=previousCall;
    f.story=unsigned(jasonChoice);
    puts("Cop Lucia Test 18: badge refused by an empty build, garments-first repair held, verified reload and safe restore passed.");
}
{
    // 0.7.0 Test #7 diagnostic. Test 6 verified Lucia's belt 1cd3b40f at 01:31:01, then logged nothing:
    // a belt-only loss never repairs her. Now each change of that belt in the worn sample is one
    // logKit line, first against the verified outfit. Stable samples log nothing; nothing is reapplied.
    auto& f=lockerFixture;f={};
    f.story=unsigned(luciaChoice);
    f.before={{81,1,style("heads")},{82,1,style("hair")},{83,2,style("skin")},{84,1,style("tattoos")},{85,1,style("skirts")}};
    const lockerLook::Look klpd={{91,5,style("heads")},{0x48fe568au,0x44e21c90u,style("badges")},
        {0x1cd3b40fu,0x44e21c90u,style("belts")},{0xc6ce2dd2u,0x44e21c90u,style("shirts")},
        {0x93cb929bu,0x44e21c90u,style("pants")},{0xe5783f10u,1,style("boots")},{0x0430cb46u,1,style("hats")}};
    f.worn=f.before;f.officer=klpd;fleetSamples.clear();
    expect(dressLucia(player,f)==L"Lucia equipped the Key Lento uniform.");
    const auto good=f.worn;
    const auto belt=std::find_if(good.begin(),good.end(),[](const auto& piece){return piece.item==0x1cd3b40fu;});
    expect(belt!=good.end() && belt->variant==0x44e21c90u && jasonLocker.beltTracked && jasonLocker.beltSeen==0x44e21c90u);
    const auto beltLines=[]{
        return std::count_if(fleetSamples.begin(),fleetSamples.end(),[](const auto& line){return line.find("Locker / Cop Lucia / belt ")==0;});
    };
    const auto lastBelt=[](const char* event,const char* variants){
        for(auto line=fleetSamples.rbegin();line!=fleetSamples.rend();++line)if(line->find("Locker / Cop Lucia / belt ")==0)
            return line->find(std::string("Locker / Cop Lucia / ")+event+" / ")==0 && line->find(variants)!=std::string::npos;
        return false;
    };
    const auto calls=f.wearCalls;
    for(auto now:{1000u,2000u,3000u})jasonLocker.maintain(f,player,now);                     // stable
    expect(!beltLines() && f.wearCalls==calls);
    auto noBelt=good;noBelt.erase(noBelt.begin()+(belt-good.begin()));
    f.worn=noBelt;                                                                          // belt alone gone
    for(auto now:{4000u,5000u,6000u})jasonLocker.maintain(f,player,now);
    expect(beltLines()==1 && lastBelt("belt missing","44e21c90 44e21c90 44e21c90 ffffffff (ffffffff absent)"));
    expect(f.wearCalls==calls && !jasonLocker.lossChecks && !jasonLocker.loadUntil && !jasonLocker.restoring &&
           f.worn.size()==noBelt.size() && !JasonLocker::wears(f.worn,*belt));
    f.worn=good;                                                                            // back by itself
    for(auto now:{7000u,8000u})jasonLocker.maintain(f,player,now);
    expect(beltLines()==2 && lastBelt("belt back","44e21c90 44e21c90 44e21c90 44e21c90 (") && f.wearCalls==calls);
    auto other=good;other[size_t(belt-good.begin())].variant=0x0badbe17u;                 // same belt, other variant
    f.worn=other;
    for(auto now:{9000u,10000u})jasonLocker.maintain(f,player,now);
    expect(beltLines()==3 && lastBelt("belt variant changed","44e21c90 0badbe17 (") && f.wearCalls==calls &&
           !jasonLocker.lossChecks && !JasonLocker::has(f.worn,*belt));
    expect(jasonLocker.restore(f) && !jasonLocker.beltTracked && jasonLocker.beltSeen==JasonLocker::none);
    f.story=unsigned(jasonChoice);
    puts("Cop Lucia belt diagnostic: stable silent, belt-only loss, return and variant each logged once, never reapplied, reset on restore.");
}
{
    // Test 19: on Jason and Lucia, shirt, pants, badge and patch vanished within a
    // second of the hidden reference officer being deleted; the belt stayed. Model
    // that dependency: deleting the reference strips those four pieces.
    static bool referenceGone=false;
    static std::vector<unsigned> dependent;
    const auto previousCall=vh::runtime.call;
    vh::runtime.call=[]()->uint64_t*{
        if(current==patrol::removePed){
            referenceGone=true;
            auto& items=lockerFixture.worn;
            items.erase(std::remove_if(items.begin(),items.end(),[](const auto& item){
                return std::find(dependent.begin(),dependent.end(),item.item)!=dependent.end();
            }),items.end());
        }
        return call();
    };
    auto logged=[](const char* text){
        return std::any_of(fleetSamples.begin(),fleetSamples.end(),[&](const auto& line){return line.find(text)==0;});
    };
    auto wearing=[](unsigned id){
        const auto& items=lockerFixture.worn;
        return std::any_of(items.begin(),items.end(),[&](const auto& item){return item.item==id;});
    };
    for(auto record:{unsigned(jasonChoice),unsigned(luciaChoice)})for(bool reused:{false,true}){
        auto& f=lockerFixture;f={};f.story=record;referenceGone=false;fleetSamples.clear();
        const bool lucia=record==unsigned(luciaChoice);
        // KLPD shirt, pants, badge, patch, then the belt that stayed.
        const unsigned kitIds[5]={lucia?0xc6ce2dd2u:0x573649afu,lucia?0x93cb929bu:0x1a8eda4au,
            lucia?0x48fe568au:0x8d2b1dc5u,0xe9bf656du,lucia?0x1cd3b40fu:0x03b49e0fu};
        dependent={kitIds[0],kitIds[1],kitIds[2],kitIds[3]};
        f.officer={{1,1,style("heads")},{kitIds[0],0x44e21c90u,style("shirts")},{kitIds[1],0x44e21c90u,style("pants")},
                   {7,1,style("boots")},{kitIds[2],0x44e21c90u,style("badges")},{kitIds[3],0x44e21c90u,style("patches")},
                   {kitIds[4],0x44e21c90u,style("belts")}};
        f.before={{8,2,style("heads")},{9,7,style("shirts")},{10,1,style("pants")}};
        f.worn=f.before;
        expect(dressStory(player,f,record).find(L"equipped")!=std::wstring::npos);
        // After dressStory returns the reference is kept, so nothing was stripped.
        expect(!referenceGone && !f.removed && jasonLocker.source==civilian && jasonLocker.sourceHeld());
        expect(logged(lucia?"Locker / Cop Lucia / KLPD reference kept hidden until restore":
                            "Locker / Cop Jason / KLPD reference kept hidden until restore"));
        for(auto id:kitIds)expect(wearing(id));
        // The uniform holds: no repair requests.
        for(auto now:{1000u,2000u,3000u})jasonLocker.maintain(f,player,now);
        expect(f.wearCalls==1 && !jasonLocker.lossChecks);
        for(auto id:kitIds)expect(wearing(id));
        // A later engine reset: the loss line says whether the reference was still
        // there. `reused` models its handle now belonging to another model.
        if(reused)f.spawned=::fleet::marked[0].model;
        f.worn=f.before;
        for(auto now:{4000u,4100u,4150u,5000u})jasonLocker.maintain(f,player,now);
        expect(logged(reused?(lucia?"Locker / Cop Lucia / KLPD reference gone":"Locker / Cop Jason / KLPD reference gone"):
                             (lucia?"Locker / Cop Lucia / KLPD reference still present":"Locker / Cop Jason / KLPD reference still present")));
        expect(f.wearCalls==2 && !referenceGone);
        for(auto id:kitIds)expect(wearing(id));
        // Restore: her own outfit is verified first, then the reference is removed
        // exactly once. A reused handle is never deleted.
        expect(jasonLocker.restore(f) && f.issued==f.released && !jasonLocker.owner.valid() && !jasonLocker.source.valid());
        expect(f.removed==(reused?0u:1u) && referenceGone==!reused);
        for(const auto& item:f.before)expect(JasonLocker::has(f.worn,item));
        // A failed uniform check removes the reference at once, never keeps it.
        f.spawned=lucia ? ::fleet::keyLentoFemaleOfficer : ::fleet::keyLentoOfficer;
        f.mismatch=true;f.worn=f.before;
        const auto removedBefore=f.removed;
        expect(dressStory(player,f,record).find(L"Original outfit restored")!=std::wstring::npos);
        expect(f.removed==removedBefore+1 && !jasonLocker.source.valid() && !jasonLocker.owner.valid() && f.issued==f.released);
    }
    vh::runtime.call=previousCall;
    lockerFixture.story=unsigned(jasonChoice);
    puts("Locker Test 19: KLPD reference kept while the uniform is worn, loss line reports it, removed once on restore, reused handle spared.");
}
{
    // A failed uniform check rolls back to the original. The issued belt can stay
    // behind there too, exactly as on a normal restore, and must come off.
    static unsigned takenOff=0;
    static bool leaveBelt=false;
    const auto previousCall=vh::runtime.call;
    vh::runtime.call=[]()->uint64_t*{
        auto& f=lockerFixture;
        if(current==JasonLocker::takeOffPiece){
            const auto id=args[2];++takenOff;
            f.worn.erase(std::remove_if(f.worn.begin(),f.worn.end(),[&](const auto& item){return item.item==id;}),f.worn.end());
            return ret;
        }
        if(current!=JasonLocker::putOn)return call();
        auto* result=call();
        if(f.wearCalls==1) // Accepted, but the trousers never arrive.
            f.worn.erase(std::remove_if(f.worn.begin(),f.worn.end(),[](const auto& item){return item.item==3;}),f.worn.end());
        else if(leaveBelt)f.worn.push_back(f.officer.back());
        return result;
    };
    for(auto record:{unsigned(jasonChoice),unsigned(luciaChoice)})for(bool owned:{false,true}){
        auto& f=lockerFixture;f={};f.story=record;takenOff=0;leaveBelt=!owned;
        const unsigned id=record==unsigned(luciaChoice)?0x1cd3b40fu:0x03b49e0fu;
        f.officer={{1,1,style("heads")},{2,1,style("shirts")},{3,1,style("pants")},{4,1,style("boots")},{id,9,style("belts")}};
        f.before={{8,2,style("heads")},{9,7,style("shirts")}};
        if(owned)f.before.push_back({id,3,style("belts")});
        f.worn=f.before;
        expect(dressStory(player,f,record)==L"Uniform failed. Original outfit restored.");
        expect(f.wearCalls==2 && takenOff==(owned?0u:1u) && f.worn.size()==f.before.size());
        for(const auto& item:f.before)expect(JasonLocker::has(f.worn,item));
        expect(!jasonLocker.owner.valid() && f.issued==f.released && f.removed==1);
    }
    vh::runtime.call=previousCall;
    lockerFixture.story=unsigned(jasonChoice);
    puts("Locker rollback after a failed uniform check removed the issued belt and kept a belt already owned.");
}
{
    // The story record now names a new ped handle (respawn or character change).
    // The old handle may linger as a body or be gone. Either way the saved clothes
    // go back on the new ped only if it still wears the issued uniform.
    static const Ped former{77,1};
    static bool formerGone=false;
    const auto previousCall=vh::runtime.call;
    vh::runtime.call=[]()->uint64_t*{
        if(formerGone && current==0xD1F0E9882BD42914ull && args[0]==former.a){ret[0]=0;return ret;}
        return call();
    };
    for(auto record:{unsigned(jasonChoice),unsigned(luciaChoice)})for(bool gone:{false,true})for(bool stillWorn:{false,true}){
        auto& f=lockerFixture;f={};f.story=record;formerGone=gone;
        f.before={{1,1,style("heads")},{2,1,style("shirts")}};
        f.officer={{3,1,style("heads")},{4,1,style("shirts")},{5,1,style("pants")},{6,1,style("boots")}};
        f.worn=f.before;
        expect(dressStory(player,f,record).find(L"equipped")!=std::wstring::npos);
        const auto uniform=f.worn;
        jasonLocker.owner=former;
        f.worn.clear(); // Not readable yet: keep the saved original and try again.
        expect(!jasonLocker.restore(f) && jasonLocker.restoring && f.wearCalls==1 && !f.collections[jasonLocker.saved].empty());
        f.worn=stillWorn?uniform:f.before;
        if(gone){ // No body at all during the change: the saved clothes must outlive it.
            f.story=0; // the record resolves to nobody
            expect(!jasonLocker.restore(f) && jasonLocker.owner==former && jasonLocker.retryAt &&
                   !f.collections[jasonLocker.saved].empty());
            expect(restoreLocker(f)==L"Switch to "+JasonLocker::label(record)+L" to restore the original outfit.");
            f.story=record;
        }
        expect(jasonLocker.restore(f) && f.wearCalls==(stillWorn?2u:1u));
        expect(f.worn.size()==f.before.size() && !jasonLocker.owner.valid() && f.issued==f.released);
        for(const auto& item:f.before)expect(JasonLocker::has(f.worn,item));
    }
    vh::runtime.call=previousCall;
    lockerFixture.story=unsigned(jasonChoice);
    puts("Locker restored the original outfit on a replaced story ped, and left one already out of uniform alone.");
}
{
    // Changing uniform when the next ped cannot be created. What is worn now stays.
    auto& f=lockerFixture;f={};
    f.before={{1,1,style("heads")},{2,1,style("shirts")}};
    f.officer={{3,1,style("heads")},{4,1,style("shirts")},{5,1,style("pants")},{6,1,style("boots")}};
    f.worn=f.before;
    const auto workingSpawn=vh::runtime.spawnPed;
    const auto noSpawn=[](uint64_t,Vector3,float,Ped*)->BOOL{return FALSE;};
    expect(dressJason(player,f)==L"Jason equipped the Key Lento uniform.");
    const auto uniform=f.worn;
    vh::runtime.spawnPed=noSpawn;
    expect(wear(player,123)==L"Police model could not load.");
    expect(!jasonLocker.restoring && jasonLocker.owner==player && activePlayer==player && !uniformPed.valid());
    for(const auto& item:uniform)expect(JasonLocker::has(f.worn,item));
    // The model loads but the original outfit cannot be confirmed: no switch, spare ped removed.
    vh::runtime.spawnPed=workingSpawn;
    const auto removedBefore=f.removed;
    expect(wear(player,123)==L"Restore Jason's outfit before switching.");
    expect(f.removed==removedBefore+1 && activePlayer==player && !uniformPed.valid());
    expect(jasonLocker.restore(f) && f.issued==f.released);
    // Police model to Cop Jason, without a uniform reference.
    f.worn=f.before;const auto calls=f.wearCalls;
    expect(wear(player,123)==L"Police model equipped." && activePlayer==civilian);
    vh::runtime.spawnPed=noSpawn;
    expect(dressJason(activePlayer,f)==L"Key Lento uniform could not load.");
    expect(activePlayer==civilian && uniformPed==civilian && storyPed==player && f.wearCalls==calls);
    vh::runtime.spawnPed=workingSpawn;
    expect(dressJason(activePlayer,f)==L"Jason equipped the Key Lento uniform.");
    expect(activePlayer==player && !uniformPed.valid() && jasonLocker.owner==player);
    expect(jasonLocker.restore(f) && f.issued==f.released);
    puts("Failed police model or uniform reference spawn left the current uniform and player in place.");
    // Every officer's name tag is part of the uniform, police (1f3f0430, e9bf656d) and sheriff (509d38fd, 43544cfc).
    for(unsigned tag:{0x1f3f0430u,0xe9bf656du,0x509d38fdu,0x43544cfcu}){
        JasonLocker::Look look(1);look[0].item=tag;look[0].category=0xf964bfb7u;
        JasonLocker::classify(look);
        expect(JasonLocker::gear(look[0].category) && !JasonLocker::body(look[0].category) && !JasonLocker::headwear(look[0].category));
    }
    // Fitted when the game takes it; refused, the rest of the uniform still goes on.
    {
        const auto fullOfficer=f.officer;
        f.officer.push_back({0x1f3f0430u,1,JasonLocker::nameTag});
        for(const bool tagOff:{false,true}){
            f.rejectTag=tagOff;f.worn=f.before;
            expect(dressStory(player,f,f.story).find(L"equipped the")!=std::wstring::npos);
            expect(JasonLocker::has(f.worn,f.officer.back())==!tagOff && JasonLocker::has(f.worn,f.officer[1]));
            expect(jasonLocker.restore(f) && f.issued==f.released);
        }
        f.rejectTag=false;f.officer=fullOfficer;
    }
    // Two hats listed for one slot, as on the male trooper: the first is worn, the other is never asked for.
    {
        const auto fullOfficer=f.officer;
        f.officer.erase(std::remove_if(f.officer.begin(),f.officer.end(),[](const auto& p){return JasonLocker::headwear(p.category);}),f.officer.end());
        const JasonLocker::Piece first{0x37afc76eu,0x44e21c90u,style("hats")},second{0x85ff9757u,0x44e21c90u,style("hats")};
        f.officer.push_back(first);f.officer.push_back(second);f.worn=f.before;
        expect(dressStory(player,f,f.story).find(L"equipped the")!=std::wstring::npos);
        expect(JasonLocker::has(f.worn,first) && !JasonLocker::has(f.worn,second));
        expect(jasonLocker.restore(f) && f.issued==f.released);
        f.officer=fullOfficer;f.worn=f.before;
    }
    // Hat, shirt and vest options: only that department's pieces, kept through a repair, off again before his own clothes return.
    {
        const auto fullOfficer=f.officer;const auto fullShop=f.shop;
        const auto hats=style("hats"),shirts=style("shirts"),vest=JasonLocker::vestSlot;
        agency::selected=agency::viceBeach;f.story=unsigned(jasonChoice);f.worn=f.before;
        expect(fitOption(player,f,VestOption)==L"Put on Cop Jason or Cop Lucia first.");
        for(auto& item:f.officer)if(JasonLocker::role(item.category)==1){item.item=0xc5242555u;item.variant=0x2b21d9ebu;}
        f.shop={{0x61a0f160u,plainVariant,hats},{0x0a994352u,plainVariant,hats},{0x994e63efu,plainVariant,shirts},{sharedVest,plainVariant,vest}};
        expect(dressStory(player,f,f.story).find(L"equipped the")!=std::wstring::npos);
        const auto wearing=[&](unsigned item){return std::any_of(f.worn.begin(),f.worn.end(),[&](const auto& p){return p.item==item;});};
        const auto hatsOn=[&]{return std::count_if(f.worn.begin(),f.worn.end(),[](const auto& p){return JasonLocker::headwear(p.category);});};
        for(int guard=0;hatsOn() && guard<8;++guard)fitOption(player,f,HatOption);
        expect(!hatsOn());
        expect(fitOption(player,f,HatOption)==L"Hat changed." && wearing(0x61a0f160u) && hatsOn()==1 && jasonLocker.bareLook!=JasonLocker::none);
        // cdf30e8a is refused by the game here: the next one is tried.
        expect(fitOption(player,f,HatOption)==L"Hat changed." && wearing(0x0a994352u) && hatsOn()==1);
        expect(fitOption(player,f,HatOption)==L"Hat off." && !hatsOn());
        expect(fitOption(player,f,ShirtOption)==L"Shirt changed." && wearing(0x994e63efu) && !wearing(0xc5242555u));
        expect(fitOption(player,f,ShirtOption)==L"Shirt changed." && wearing(0xc5242555u) && !wearing(0x994e63efu));
        // The new shirt falls off after the change: the old one is really put back.
        f.dropShop=true;
        expect(fitOption(player,f,ShirtOption)==L"That piece did not hold. Previous look restored." && wearing(0xc5242555u) && !wearing(0x994e63efu));
        f.dropShop=false;
        expect(fitOption(player,f,VestOption)==L"Vest on." && wearing(sharedVest));
        const auto dressed=f.worn;
        f.worn=f.before; // the game rebuilt his clothes
        jasonLocker.inspectAt=0;
        for(ULONGLONG now=100000;now<106000 && !wearing(sharedVest);now+=800)jasonLocker.maintain(f,player,now);
        expect(wearing(sharedVest) && f.worn.size()==dressed.size());
        // One that does not hold: the look from before is asked back and nothing is recorded.
        f.mismatch=true;const auto issuedLook=jasonLocker.dutyLook;
        expect(fitOption(player,f,ShirtOption)==L"That piece did not hold. Previous look restored." && jasonLocker.dutyLook==issuedLook && wearing(sharedVest));
        f.mismatch=false;
        // The game leaves the vest on under the new look: it is taken off by itself.
        f.clings=true;
        expect(fitOption(player,f,VestOption)==L"Vest off." && !wearing(sharedVest));
        f.clings=false;
        // Nothing could be put on: the uniform he wears is left alone.
        f.refused=true;const auto kept=f.worn.size();
        expect(fitOption(player,f,VestOption)==L"That piece did not hold. Previous look restored." && f.worn.size()==kept && jasonLocker.owner==player && !jasonLocker.restoring);
        f.refused=false;
        // Neither the new shirt nor the old look goes on: never left half dressed under a "restored" message.
        f.dropShop=true;f.stuckAfter=f.wearCalls+1;
        expect(fitOption(player,f,ShirtOption)==L"The uniform did not hold. Your own clothes were requested back." && !wearing(0xc5242555u));
        f.dropShop=false;f.stuckAfter=0;
        expect(jasonLocker.restore(f) && f.issued==f.released && f.worn.size()==f.before.size());
        // A department without a rider, then one that puts a helmet on its patrol officer, for both characters.
        agency::selected=agency::hamlet;
        expect(dressRider(player,f)==L"Hamlet has no motorcycle unit." && !jasonLocker.owner.valid());
        agency::selected=agency::leonard;
        for(const unsigned record:{unsigned(jasonChoice),unsigned(luciaChoice)}){
            const auto helmet=riderHelmet(record==unsigned(luciaChoice));
            f.story=record;f.worn=f.before;f.shop.clear();
            expect(dressRider(player,f).find(L"helmet did not fit")!=std::wstring::npos && !jasonLocker.owner.valid() && f.issued==f.released);
            f.shop={{helmet,plainVariant,style("helmets")}};f.worn=f.before;
            expect(dressRider(player,f)==JasonLocker::label(record)+L" equipped the Leonard County motorcycle uniform.");
            expect(wearing(helmet) && hatsOn()==1 && jasonLocker.bike && jasonLocker.bareLook==JasonLocker::none);
            // From uniform to uniform: his own clothes stay the saved ones.
            expect(dressRider(player,f).find(L"motorcycle uniform")!=std::wstring::npos && wearing(helmet));
            expect(jasonLocker.restore(f) && f.issued==f.released && f.worn.size()==f.before.size() && !jasonLocker.bike);
        }
        // The game takes only the version its own rider wears: that one is asked for, and the rider stays until the uniform is off.
        f.story=unsigned(jasonChoice);f.worn=f.before;
        f.rider=f.shop={{riderHelmet(false),0x1234u,style("helmets")}};
        expect(dressRider(player,f).find(L"motorcycle uniform")!=std::wstring::npos && wearing(riderHelmet(false)) && jasonLocker.helmetRider==civilian);
        {const auto gone=f.removed;expect(jasonLocker.restore(f) && f.removed==gone+1 && !jasonLocker.helmetRider.valid());}
        f.rider.clear();
        // The backup officer's helmet: refused, their look stays; fitted, it takes the cap's place.
        f.shop.clear();f.worn=f.officer;const auto crewLook=f.worn.size();
        Ped lender{};
        expect(!fitRiderHelmet(f,player,false,lender) && lender==civilian && f.worn.size()==crewLook && f.issued==f.released);
        f.shop={{riderHelmet(false),plainVariant,style("helmets")}};
        expect(fitRiderHelmet(f,player,false,lender) && lender==civilian && wearing(riderHelmet(false)) && hatsOn()==1 && f.issued==f.released);
        f.officer=fullOfficer;f.shop=fullShop;f.worn=f.before;agency::selected=agency::keyLento;f.story=unsigned(jasonChoice);
        for(unsigned at=0;at<agency::readyCount;++at)for(bool female:{false,true}){
            const auto& extras=uniformExtras(at,female);
            const bool sheriff=at==11 || at==12 || at==13 || at==14;
            expect(extras.vest==(at==15?0u:sheriff?(female?0xc6c3585du:0x0ee1c578u):female?0x9e268724u:0x95abba1eu));
            expect(extras.shirts.size()!=1);
            if(!extras.shirts.empty())expect(extras.shirts.front()==JasonLocker::uniformItems[at][female?0:3]);
        }
        // Highway Patrol has no vest: not offered, and nothing changes if it is asked for. Then a sheriff's own one.
        for(const bool female:{false,true}){
            agency::selected=agency::highway;f.story=unsigned(female?luciaChoice:jasonChoice);f.worn=f.before;f.shop.clear();
            expect(dressStory(player,f,f.story).find(L"equipped the")!=std::wstring::npos);
            const auto plain=f.worn.size();
            expect(fitOption(player,f,VestOption)==L"This department has no vest." && f.worn.size()==plain);
            expect(jasonLocker.restore(f) && f.issued==f.released);
            agency::selected=agency::mariana;const unsigned next=female?0xc6c3585du:0x0ee1c578u;f.shop={{next,plainVariant,vest}};
            expect(dressStory(player,f,f.story).find(L"equipped the")!=std::wstring::npos);
            expect(fitOption(player,f,VestOption)==L"Vest on." && wearing(next));
            expect(fitOption(player,f,VestOption)==L"Vest off." && !wearing(next));
            expect(jasonLocker.restore(f) && f.worn.size()==f.before.size());
        }
        for(unsigned at=0;at<agency::readyCount;++at){
            std::vector<Entry> rows;addOptions(rows,at);
            expect(std::any_of(rows.begin(),rows.end(),[](const Entry& row){return row.key==VestOption;})==(at!=agency::highway));
        }
        f.shop=fullShop;f.worn=f.before;agency::selected=agency::keyLento;f.story=unsigned(jasonChoice);
        puts("Uniform options: hats, shirts and vest cycle, survive a repair and come off; the motorcycle uniform needs its helmet.");
    }
    // The uniform, backup crew and roadblock cars follow the chosen department.
    for(const unsigned at:{agency::rangers,agency::highway,agency::lummox,agency::viceCity,agency::hamlet})for(const unsigned record:{unsigned(jasonChoice),unsigned(luciaChoice)}){
        agency::selected=at;
        f.story=record;f.worn=f.before;f.spawned=0;
        expect(dressStory(player,f,record)==JasonLocker::label(record)+L" equipped the "+agency::list[at].area+L" uniform.");
        expect(f.spawned==(record==unsigned(luciaChoice)?agency::list[at].female:agency::list[at].male));
        expect(jasonLocker.restore(f));
    }
    f.story=unsigned(jasonChoice);
    expect(Responders::crewOf(Responders::types[0])==0x14d45c85ef35f23eull && Responders::crewOf(Responders::types[1])==Responders::types[1].crew);
    expect(Roadblock::unitModel()==::fleet::hamlet[0].model);
    agency::selected=agency::keyLento;
    expect(Responders::crewOf(Responders::types[0])==::fleet::keyLentoOfficer && Roadblock::unitModel()==::fleet::marked[0].model);
}
{
    // The game moves the player from a police model to Lucia, who then picks a
    // police model before the periodic release has run. Jason must not become hers.
    static const Ped other{79,1};
    auto& f=lockerFixture;f={};
    expect(wear(player,123)==L"Police model equipped." && storyPed==player);
    const auto previousCall=vh::runtime.call;
    vh::runtime.call=[]()->uint64_t*{
        if(current==0x9A7C26AEB0891C98ull){ret[0]=args[0];ret[1]=1;return ret;}
        if(current==0x9351E011CE38F58Eull){
            const Ped actor=args[0]==luciaChoice?other:player;
            memcpy(ret,&actor,sizeof(actor));return ret;
        }
        if((current==patrol::setCollision || current==patrol::freezePosition) && args[0]==other.a)return ret;
        return call();
    };
    activePlayer=other;
    expect(wear(other,123)==L"Police model equipped." && activePlayer==civilian);
    expect(storyPed==other && storyRecord==unsigned(luciaChoice));
    expect(storyFlags.visible && storyFlags.collision && !storyFlags.frozen); // Jason is released, not left parked.
    expect(restoreStory()==L"Story character restored." && activePlayer==other && !uniformPed.valid());
    vh::runtime.call=previousCall;
    activePlayer=player;
    puts("Police model after a character change returned the player to the current story character.");
}
{
    // R9: the patrol loop's own restores (AutoRestore, called by run()). A retry loads clothing for up to
    // 5.6 s on the script fiber, so it waits for the officer's own arrest or tackle. A failure is told once.
    static const Ped other{79,1};
    static bool storyGone=false,switchRefused=false;
    const auto previousCall=vh::runtime.call;
    const Ped priorDown=down,priorOfficer=officer;
    vh::runtime.call=[]()->uint64_t*{
        if(storyGone && current==0xD1F0E9882BD42914ull && args[0]==player.a){ret[0]=0;return ret;}
        if(switchRefused && current==patrol::changePed)return ret;
        return call();
    };
    auto& f=lockerFixture;
    auto dressed=[&](unsigned record){
        f={};f.story=record;
        f.before={{1,1,style("heads")},{2,1,style("shirts")}};
        f.officer={{3,1,style("heads")},{4,1,style("shirts")},{5,1,style("pants")},{6,1,style("boots")}};
        f.worn=f.before;
        expect(dressStory(player,f,record).find(L"equipped")!=std::wstring::npos);
        message.clear();
    };
    // One patrol tick, always past the 5 s retry time. Returns what it reported.
    auto pass=[&](AutoRestore& automatic,bool duty,ULONGLONG uniformAt=0){
        Ped who=activePlayer;
        automatic.update(f,who,duty,GetTickCount64()+6000,uniformAt);
        expect(who==activePlayer);
        return std::exchange(message,{});
    };
    for(auto record:{unsigned(jasonChoice),unsigned(luciaChoice)}){
        const auto restored=JasonLocker::label(record)+L"'s original outfit restored.";
        const auto waiting=L"Waiting to restore "+JasonLocker::label(record)+L"'s original outfit.";
        // A pending retry waits through an arrest, then a tackle, and runs once the officer is free.
        for(const bool tackling:{false,true}){
            dressed(record);AutoRestore automatic;
            const auto calls=f.wearCalls;
            jasonLocker.restoring=true;jasonLocker.retryAt=0;
            if(tackling)tackle.step=Tackle::Step::Cuffing;
            else {stage=Custody::Arresting;officer=player;}
            expect(playerClaimed(player));
            for(int i=0;i<3;++i)
                expect(pass(automatic,true).empty() && f.wearCalls==calls && !jasonLocker.retryAt && jasonLocker.owner==player);
            tackle.step=Tackle::Step::None;stage=Custody::None;
            expect(pass(automatic,true)==restored && f.wearCalls==calls+1 && !jasonLocker.owner.valid() && f.issued==f.released);
        }
        // Off duty and a character change never wait, even while the player is claimed.
        for(const bool changed:{false,true}){
            dressed(record);AutoRestore automatic;
            if(changed)activePlayer=other;
            stage=Custody::Arresting;officer=activePlayer;
            expect(playerClaimed(activePlayer));
            expect(pass(automatic,changed)==restored && !jasonLocker.owner.valid() && f.issued==f.released);
            stage=Custody::None;activePlayer=player;
        }
        // Death: tried at once and on every retry, reported once. A later death is a new episode.
        AutoRestore automatic;
        for(int episode=0;episode<2;++episode){
            dressed(record);
            stage=Custody::Arresting;officer=player;down=player;
            expect(pass(automatic,true)==waiting && jasonLocker.restoring);
            for(int i=0;i<2;++i){
                jasonLocker.retryAt=0;
                expect(pass(automatic,true).empty() && jasonLocker.retryAt);
            }
            stage=Custody::None;down={};
            expect(pass(automatic,true)==restored && !jasonLocker.owner.valid() && f.issued==f.released);
        }
    }
    {
        // The player's own locker request answers every time and leaves the automatic report alone.
        dressed(unsigned(jasonChoice));AutoRestore automatic;
        for(int i=0;i<2;++i)expect(wear(player,0)==L"Waiting to restore Jason's original outfit." && message.empty());
        expect(pass(automatic,true)==L"Jason's original outfit restored." && f.issued==f.released);
    }
    {
        // Police model: tried on the 500 ms refresh, each different failure told once.
        f={};AutoRestore automatic;
        const std::wstring unavailable=L"Story character unavailable. Retry restoration.",refused=L"Story character switch unconfirmed. Retry.";
        expect(wear(player,123)==L"Police model equipped.");message.clear();
        expect(pass(automatic,true).empty() && uniformPed==civilian);
        storyGone=true;
        expect(pass(automatic,false,~0ull).empty() && automatic.told.empty()); // before the refresh: not tried
        expect(pass(automatic,false)==unavailable);
        for(int i=0;i<3;++i)expect(pass(automatic,false).empty() && uniformPed==civilian);
        storyGone=false;switchRefused=true;
        expect(pass(automatic,false)==refused && pass(automatic,false).empty());
        // Back on duty in the same uniform, nothing is owed. Going off duty again is a new episode.
        expect(pass(automatic,true).empty() && pass(automatic,false)==refused);
        switchRefused=false;
        expect(pass(automatic,false)==L"Story character restored." && activePlayer==player && !uniformPed.valid());
        expect(storyFlags.visible && storyFlags.collision && !storyFlags.frozen);
        expect(pass(automatic,false).empty());
    }
    vh::runtime.call=previousCall;
    down=priorDown;officer=priorOfficer;f.story=unsigned(jasonChoice);
    puts("Automatic uniform restore waited for the officer's arrest and tackle, never for death, duty end or a character change, and told each failure once.");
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
