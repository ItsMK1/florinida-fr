// The radio's Jason choice is a wardrobe operation, never a model hash.
constexpr uint64_t jasonChoice=0x072b3ff4u;
unsigned style(const char* text);
struct JasonLocker {
    using Piece=lockerLook::Piece;
    using Look=lockerLook::Look;
    static constexpr unsigned none=0xffffffffu;
    static constexpr uint64_t acquire=0xF3C87E2F9F2FF6B1ull,copy=0xB50C7619AE6B8700ull,
        drop=0x8D7FC24751107432ull,insert=0x702229C7017811F7ull,remove=0x015459341C6A1F83ull,
        appearance=0xAFA09F8BEEEE7FB7ull,loaded=0xFCB8DFE9665755DBull,putOn=0x33E80177B03DA5B6ull;
    static bool supported(){
        for(auto id:{acquire,copy,drop,insert,remove,appearance,loaded,putOn})
            if(!vh::runtime.exists(id))return false;
        return true;
    }
    struct Collection {
        unsigned id=none;
        Collection()=default;
        Collection(const Collection&)=delete;
        Collection& operator=(const Collection&)=delete;
        bool capture(Ped ped){
            id=vh::invoke<unsigned>(acquire);
            return (id&65535u)!=65535u && vh::invoke<bool>(copy,ped,id);
        }
        ~Collection(){if((id&65535u)!=65535u)vh::invoke<void>(drop,id);}
    };
    Ped owner{};
    unsigned saved=none;
    unsigned dutyLook=none;
    Look dutyPieces;
    ULONGLONG inspectAt=0,loadUntil=0;
    unsigned lossChecks=0,repairAttempts=0;
    ULONGLONG retryAt=0;
    bool restoring=false;
    static bool body(unsigned slot){
        static const auto categories=[]{
            std::vector<unsigned> keys;
            for(auto name:{"heads","head","hair","beard","beards","mustache","mustaches","facialhair",
                 "facial_hair","eyebrows","brows","eyes","eyelashes","lashes","teeth","grills","body",
                 "bodies","hands","feet","nails","tattoos","makeup","chesthair","piercings","earrings",
                 "skin","haircolor","hair_color","beardcolor","browcolor","scars","freckles","stubble",
                 "goatees","sideburns"})
                for(auto prefix:{"","alt","proxy"})keys.push_back(style((std::string(prefix)+name).c_str()));
            return keys;
        }();
        return std::find(categories.begin(),categories.end(),slot)!=categories.end();
    }
    static void classify(Look& look){
        static const auto clothing=[]{
            std::vector<unsigned> keys;
            for(auto name:{"hats","helmets","shades","goggles","masks","bandanas","fullbody","costume",
                "shirts","tshirts","tanktops","sweatshirts","hoodies","basetops","jackets","coats",
                "vests","gilets","pants","shorts","basebottoms","undies","boots","shoes","socks",
                "gloves","armortorso","armorleg","armorarm","neckwear","watches","bracelets","rings",
                "belts","belt","holsters","holster","badges","badge","radios","ties","patches","utilitybelts"})
                for(auto prefix:{"","alt","proxy"})keys.push_back(style((std::string(prefix)+name).c_str()));
            return keys;
        }();
        auto known=[](unsigned slot){
            return body(slot) || std::find(clothing.begin(),clothing.end(),slot)!=clothing.end();
        };
        for(auto& piece:look)if(!known(piece.category))
            for(auto tag:piece.tags)if(tag && known(tag)){piece.category=tag;break;}
    }
    static bool has(const Look& look,const Piece& item){
        return std::any_of(look.begin(),look.end(),[&](const Piece& p){
            return item.item==p.item && item.variant==p.variant;
        });
    }
    static bool head(unsigned slot){
        return slot==style("heads") || slot==style("head") || slot==style("altheads") ||
               slot==style("althead") || slot==style("proxyheads") || slot==style("proxyhead");
    }
    static bool isJason(Ped p){
        return exists(p) && persistentPed(unsigned(jasonChoice))==p;
    }
    static bool current(Ped p,bool undo){
        return isJason(p) && !IS_PED_DEAD_OR_DYING(p,FALSE) &&
               (undo || (PLAYER_PED_ID()==p && IS_PED_ON_FOOT(p) && stage==Custody::None));
    }
    template<class Engine>
    static bool wear(Engine& engine,Ped p,unsigned id,bool undo){
        if(!current(p,undo) || !engine.load(id)){
            fleetSample("Locker / collection load refused");return false;
        }
        for(unsigned i=0;i<100;++i){
            vh::runtime.wait(50);
            if(!current(p,undo))return false;
            const auto req=vh::invoke<Entity>(appearance,id);
            if(!req.valid() || !vh::invoke<bool>(loaded,req))continue;
            if(vh::invoke<bool>(putOn,p,req,FALSE))return true;
            fleetSample("Locker / collection application refused");return false;
        }
        fleetSample("Locker / collection streaming timed out");return false;
    }
    template<class Engine>
    static bool verify(Engine& engine,Ped p,const Look& expected,bool undo){
        for(int pass=0;pass<5;++pass){
            vh::runtime.wait(120);
            if(!current(p,undo))break;
            Collection check;
            Look actual;
            if(check.capture(p) && engine.describe(check.id,actual) &&
               std::all_of(expected.begin(),expected.end(),[&](const Piece& item){return has(actual,item);}))
                return true;
        }
        return false;
    }
    // A hat event can rebuild the story wardrobe without changing the ped.
    // Keep the verified merged collection separate from the original. Never
    // force a cap back onto an otherwise intact uniform or stall the script.
    template<class Engine>
    void maintain(Engine& engine,Ped me,ULONGLONG now){
        if(dutyLook==none || restoring || me!=owner || now<inspectAt)return;
        inspectAt=now+750;
        if(!isJason(me) || IS_PED_DEAD_OR_DYING(me,FALSE) || !IS_PED_ON_FOOT(me) ||
           stage==Custody::Arresting || Escort::falling(me) || Escort::rising(me))return;
        Collection check;
        Look worn;
        if(!check.capture(me) || !engine.describe(check.id,worn))return;
        unsigned missing=0;
        for(auto& item:dutyPieces)if(!has(worn,item))++missing;
        if(missing<3){
            if(lossChecks>=2)fleetSample("Locker / duty clothing recovered");
            lossChecks=repairAttempts=0;loadUntil=0;return;
        }
        if(++lossChecks<2)return;
        if(!loadUntil){
            // A story transition can keep replacing the collection. Back off
            // until the game has had a chance to finish rebuilding it.
            if(repairAttempts>=2){
                fleetSample("Locker / duty clothing still missing / retry in 30 seconds");
                repairAttempts=lossChecks=0;inspectAt=now+30000;return;
            }
            ++repairAttempts;
            fleetSample("Locker / multiple uniform items missing / reloading duty collection");
            // A collection retained from the locker can already have a ready
            // appearance. Requesting it again can fail before putOn is reached.
            const auto cached=vh::invoke<Entity>(appearance,dutyLook);
            if(cached.valid() && vh::invoke<bool>(loaded,cached)){
                fleetSample("Locker / reusing ready duty appearance");
            }else if(!engine.load(dutyLook)){
                fleetSample("Locker / duty request refused / no ready appearance");
                inspectAt=now+5000;return;
            }
            loadUntil=now+5000;
        }
        if(now>loadUntil){
            fleetSample("Locker / duty appearance load timed out");
            loadUntil=0;inspectAt=now+5000;return;
        }
        const auto req=vh::invoke<Entity>(appearance,dutyLook);
        if(!req.valid() || !vh::invoke<bool>(loaded,req)){inspectAt=now+150;return;}
        const bool ok=vh::invoke<bool>(putOn,me,req,FALSE);
        fleetSample(ok?"Locker / duty clothing reapplied":"Locker / duty reapply refused");
        loadUntil=0;inspectAt=now+(ok?1500:5000);
    }
    template<class Engine>
    bool restore(Engine& engine){
        if(!owner.valid())return true;
        restoring=true;
        Look original;
        if(exists(owner) && (!engine.describe(saved,original) || !wear(engine,owner,saved,true) ||
                              !verify(engine,owner,original,true))){
            retryAt=GetTickCount64()+5000;
            return false;
        }
        vh::invoke<void>(drop,saved);
        if(dutyLook!=none)vh::invoke<void>(drop,dutyLook);
        *this={};
        fleetSample("Locker / Jason / original collection released");
        return true;
    }
    template<class Engine>
    std::wstring dress(Engine& engine,Ped p,Ped officer){
        Collection own,officerLook;
        Look original,uniform;
        if(!current(p,false) || !exists(officer) || !own.capture(p) || !officerLook.capture(officer) ||
           !engine.describe(own.id,original) || !engine.describe(officerLook.id,uniform)){
            fleetSample("Locker / outfit copy or catalog unavailable");
            return L"Cannot read both outfits. Clothes unchanged.";
        }
        // Work only on a disposable copy of the officer. Keep the factory
        // variants, badges and belt intact. Preserve the complete original
        // collection separately until restoration has succeeded.
        classify(original);classify(uniform);
        unsigned parts=0,clothes=0;
        bool ownHead=false,copHead=false;
        for(const auto& item:original)ownHead|=head(item.category);
        for(const auto& item:uniform){
            copHead|=head(item.category);
            if(item.category && !body(item.category))++clothes;
        }
        char detail[160];
        sprintf_s(detail,"Locker / Cop Jason / own %u officer %u / heads %u %u / clothing slots %u",
            unsigned(original.size()),unsigned(uniform.size()),unsigned(ownHead),unsigned(copHead),clothes);
        fleetSample(detail);
        if(!ownHead || !copHead || clothes<3)return L"Cannot verify the uniform or face. Clothes unchanged.";
        for(const auto& item:uniform)if(body(item.category) && !has(original,item))
            if(!vh::invoke<bool>(remove,officerLook.id,item.item))return L"Cannot prepare the uniform. Clothes unchanged.";
        for(const auto& item:original)if(body(item.category) && !has(uniform,item)){
            if(!vh::invoke<bool>(insert,officerLook.id,(uint64_t(item.variant)<<32)|item.item))
                return L"Cannot preserve Jason's appearance. Clothes unchanged.";
            ++parts;
        }
        Look merged;
        if(!engine.describe(officerLook.id,merged))return L"Uniform check failed. Clothes unchanged.";
        for(auto& item:original)if(body(item.category) && !has(merged,item))
            return L"Could not verify Jason's appearance. Clothes unchanged.";
        for(auto& item:uniform)if(!body(item.category) && !has(merged,item))
            return L"Could not verify the uniform. Clothes unchanged.";
        sprintf_s(detail,"Locker / Cop Jason / %u identity items transferred / requesting complete outfit",parts);
        fleetSample(detail);
        if(!wear(engine,p,officerLook.id,false))return L"Uniform could not load. Clothes unchanged.";
        owner=p;saved=own.id;own.id=none;
        if(verify(engine,p,merged,false)){
            dutyLook=officerLook.id;officerLook.id=none;
            for(const auto& item:uniform)if(item.category && !body(item.category))dutyPieces.push_back(item);
            fleetSample("Locker / Cop Jason / worn outfit and identity confirmed");
            return L"Jason equipped the Key Lento uniform.";
        }
        fleetSample("Locker / Cop Jason / worn outfit mismatch / restoring original");
        return restore(engine)?L"Uniform failed. Original outfit restored.":L"Uniform incomplete. Retry Restore story character.";
    }
} jasonLocker;
lockerLook::Engine wardrobe;

const char* lockerRig(Ped actor){
    if(actor.valid() && actor==jasonLocker.owner && !jasonLocker.restoring)return "Jason";
    if(actor.valid() && actor==uniformPed)return "locker officer";
    return "other";
}

template<class Engine>
std::wstring dressJason(Ped me,Engine& engine){
    if(jasonLocker.owner.valid())return L"Use Restore story character before dressing Jason again.";
    const auto jason=persistentPed(unsigned(jasonChoice));
    if(!exists(jason) || (uniformPed.valid()?storyRecord!=jasonChoice || storyPed!=jason || me!=uniformPed:me!=jason))
        return L"Switch to Jason in free roam first.";
    if(!engine.ready() || !JasonLocker::supported())
        return L"Jason's wardrobe is unavailable in this build.";
    if(uniformPed.valid()){
        auto result=restoreStory();
        if(uniformPed.valid() || PLAYER_PED_ID()!=jason)return result;
    }
    if(!JasonLocker::current(jason,false) || !vh::runtime.spawnPed)return L"Stand at the locker as Jason.";
    // Read the actual outfit keys, including the pack and department colours,
    // from a temporary officer. Keep it hidden until all requests complete.
    struct Reference {
        Ped ped{};
        ~Reference(){if(ped.valid())discardUniform(ped);}
    } ref;
    auto pos=position(jason);pos.z-=3.f;
    if(!vh::runtime.spawnPed(::fleet::keyLentoOfficer,pos,GET_ENTITY_HEADING(jason),&ref.ped) ||
       !exists(ref.ped) || ref.ped==jason || vh::invoke<uint64_t>(modelOf,ref.ped)!=::fleet::keyLentoOfficer)
        return L"Key Lento uniform could not load.";
    applyStoryState(ref.ped,{false,false,true});
    return jasonLocker.dress(engine,jason,ref.ped);
}
