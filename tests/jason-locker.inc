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
