// The radio's Jason and Lucia choices are wardrobe operations, never model
// hashes. Each is the character's persistent record (Kerosene notes).
constexpr uint64_t jasonChoice=0x072b3ff4u;
constexpr uint64_t luciaChoice=0xd058819fu;
unsigned style(const char* text);
// One story character at a time wears a merged locker outfit. Jason keeps the
// original name, Lucia uses the same flow with a female KLPD reference.
struct JasonLocker {
    using Piece=lockerLook::Piece;
    using Look=lockerLook::Look;
    static constexpr unsigned none=0xffffffffu;
    static constexpr uint64_t acquire=0xF3C87E2F9F2FF6B1ull,copy=0xB50C7619AE6B8700ull,
        drop=0x8D7FC24751107432ull,insert=0x702229C7017811F7ull,remove=0x015459341C6A1F83ull,
        appearance=0xAFA09F8BEEEE7FB7ull,loaded=0xFCB8DFE9665755DBull,putOn=0x33E80177B03DA5B6ull;
    // 1.0.2.1 Native-reference.csv (entity, int -> void), Kerosene
    // e185d444 metaped.cpp removePiece. Never remove by category.
    static constexpr uint64_t takeOffPiece=0xD91AA37E72B91618ull;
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
        bool reserve(){
            id=vh::invoke<unsigned>(acquire);
            return (id&65535u)!=65535u;
        }
        bool capture(Ped ped){return reserve() && vh::invoke<bool>(copy,ped,id);}
        ~Collection(){if((id&65535u)!=65535u)vh::invoke<void>(drop,id);}
    };
    Ped owner{};
    unsigned who=unsigned(jasonChoice); // Persistent record of the owner.
    unsigned saved=none;
    unsigned dutyLook=none;
    unsigned bareLook=none;   // Duty collection without the duty cap, when it has one.
    // Both can borrow dutyLook or bareLook. Lucia can also own a fresh request.
    unsigned repairLook=none;
    Look dutyPieces;
    Look verifiedLook; // Value copy, including Lucia's managed body and identity pieces.
    bool unreadable=false,insigniaAttempted=false;
    ULONGLONG inspectAt=0,loadUntil=0;
    unsigned lossChecks=0,repairAttempts=0;
    // Test 13: 35 reapplies in 16 min. Cap repairs per loss episode. An episode
    // only ends after the uniform has stayed intact for calmPeriod.
    static constexpr unsigned maxRepairs=6;
    static constexpr ULONGLONG calmPeriod=60000;
    unsigned episodeRepairs=0;
    ULONGLONG intactSince=0;
    bool halted=false;
    ULONGLONG retryAt=0;
    bool restoring=false;
    // Test 19: four KLPD pieces (shirt, pants, badge, patch) vanished within a
    // second of deleting the hidden reference officer, on Jason and Lucia alike.
    // Keep that officer hidden while the uniform is worn, release it on restore.
    // shortcut: hypothesis that the pieces need the source ped resident, check the
    // "KLPD reference" field on the next loss line.
    Ped source{};
    uint64_t sourceModel=0;
    // Model readback guards against deleting a reused handle.
    bool sourceHeld()const{
        return source.valid() && exists(source) && vh::invoke<uint64_t>(modelOf,source)==sourceModel;
    }
    void releaseSource(){
        if(sourceHeld())discardUniform(source);
        source={};sourceModel=0;
    }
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
    // MetaPed clothing slots, with their alt / proxy versions. VISE 0.6.0 also
    // tags pieces with the _full form (shirts_full).
    static std::vector<unsigned> slots(std::initializer_list<const char*> names){
        std::vector<unsigned> keys;
        for(auto name:names)for(auto prefix:{"","alt","proxy"})for(auto suffix:{"","_full"})
            keys.push_back(style((std::string(prefix)+name+suffix).c_str()));
        return keys;
    }
    static bool in(const std::vector<unsigned>& keys,unsigned slot){
        return std::find(keys.begin(),keys.end(),slot)!=keys.end();
    }
    // Named clothing and gear slots. Anything else is body or unknown. Kerosene
    // kParts: Lucia's skirts, dresses, swimsuits, lingerie and bras are clothing too.
    static bool gear(unsigned slot){
        static const auto clothing=slots({"hats","helmets","shades","goggles","masks","bandanas","fullbody","costume",
            "shirts","tshirts","tanktops","sweatshirts","hoodies","basetops","jackets","coats",
            "vests","gilets","pants","shorts","basebottoms","undies","boots","shoes","socks",
            "gloves","armortorso","armorleg","armorarm","neckwear","watches","bracelets","rings",
            "belts","belt","holsters","holster","badges","badge","radios","ties","patches","utilitybelts",
            "bras","swimsuit","lingerie","dress","skirts","cycling"});
        return in(clothing,slot);
    }
    // The cap the player can take off or put back on.
    static bool headwear(unsigned slot){
        static const auto caps=slots({"hats","helmets"});
        return in(caps,slot);
    }
    // The core of a uniform. 1 top, 2 bottom, 3 footwear, 0 anything else.
    static unsigned role(unsigned slot){
        static const auto top=slots({"shirts","tshirts","tanktops","sweatshirts","hoodies","basetops","jackets","coats"}),
            bottom=slots({"pants","shorts","basebottoms"}),footwear=slots({"boots","shoes"});
        return in(top,slot)?1u:in(bottom,slot)?2u:in(footwear,slot)?3u:0u;
    }
    // Female KLPD pieces by item key (Key Lento patrol (F) rows of Uniform-items.csv,
    // service-wardrobe ped_0xe4863df9 parts.json). Used only when slot and tags are unknown.
    // shortcut: assumes the library item column is the collection item key, check the Lucia log.
    static unsigned klpdFemale(unsigned item){
        static const std::pair<unsigned,const char*> pieces[]={{0xc6ce2dd2u,"shirts"},{0x93cb929bu,"pants"},
            {0xe5783f10u,"boots"},{0x0430cb46u,"hats"},{0x48fe568au,"badges"},{0x1cd3b40fu,"belts"},{0xe9bf656du,"patches"}};
        for(const auto& [code,named]:pieces)if(code==item)return style(named);
        return 0;
    }
    // Returns how many pieces were recognised only by KLPD item key.
    static unsigned classify(Look& look){
        auto known=[](unsigned slot){return body(slot) || gear(slot);};
        unsigned byKey=0;
        for(auto& piece:look)if(!known(piece.category)){
            for(auto tag:piece.tags)if(tag && known(tag)){piece.category=tag;break;}
            if(!known(piece.category))if(const auto slot=klpdFemale(piece.item)){piece.category=slot;++byKey;}
        }
        return byKey;
    }
    // The same piece in another variant. Not a loss.
    static bool wears(const Look& look,const Piece& item){
        return std::any_of(look.begin(),look.end(),[&](const Piece& p){return item.item==p.item;});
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
    static const char* name(unsigned record){return record==unsigned(luciaChoice)?"Lucia":"Jason";}
    // Uniform-items.csv, Key Lento patrol (M/F). These are the item variants
    // the game reports. A matching variant cannot establish texture quality.
    static void logKit(unsigned record,const char* event,const Look& look){
        const bool female=record==unsigned(luciaChoice);
        const unsigned codes[]={female?0xc6ce2dd2u:0x573649afu,female?0x93cb929bu:0x1a8eda4au,
                                female?0x48fe568au:0x8d2b1dc5u,female?0x1cd3b40fu:0x03b49e0fu};
        unsigned variants[]{none,none,none,none};
        for(const auto& piece:look)for(unsigned i=0;i<4;++i)if(piece.item==codes[i])variants[i]=piece.variant;
        char detail[208];
        sprintf_s(detail,"Locker / Cop %s / %s / %u items / KLPD shirt pants badge belt variants %08x %08x %08x %08x (ffffffff absent)",
                  name(record),event,unsigned(look.size()),variants[0],variants[1],variants[2],variants[3]);
        fleetSample(detail);
    }
    // 0.7.0 Test #7 diagnostic. Test 6 (01:31:01 local) verified Lucia's belt, then nothing: a
    // belt-only loss never repairs Lucia, so the log cannot tell a missing belt from another variant.
    // Read-only: one logKit line whenever the KLPD belt variant in the already captured worn look
    // differs from the last one seen, starting from the verified outfit. Reset with *this={}.
    unsigned beltSeen=none;
    bool beltTracked=false;
    static unsigned beltVariant(unsigned record,const Look& look){
        const unsigned code=record==unsigned(luciaChoice)?0x1cd3b40fu:0x03b49e0fu;
        for(const auto& piece:look)if(piece.item==code)return piece.variant;
        return none;
    }
    void noteBelt(const Look& worn){
        const unsigned variant=beltVariant(who,worn);
        if(!beltTracked || variant==beltSeen)return;
        logKit(who,variant==none?"belt missing":beltSeen==none?"belt back":"belt variant changed",worn);
        beltSeen=variant;
    }
    static std::wstring label(unsigned record){return record==unsigned(luciaChoice)?L"Lucia":L"Jason";}
    static bool isStory(Ped p,unsigned record){
        return exists(p) && persistentPed(record)==p;
    }
    static bool current(Ped p,bool undo,unsigned record=unsigned(jasonChoice)){
        return isStory(p,record) && !IS_PED_DEAD_OR_DYING(p,FALSE) &&
               (undo || (PLAYER_PED_ID()==p && IS_PED_ON_FOOT(p) && stage==Custody::None));
    }
    template<class Engine>
    static bool wear(Engine& engine,Ped p,unsigned id,bool undo,unsigned record){
        if(!current(p,undo,record) || !engine.load(id)){
            fleetSample("Locker / collection load refused");return false;
        }
        for(unsigned i=0;i<100;++i){
            vh::runtime.wait(50);
            if(!current(p,undo,record))return false;
            const auto req=vh::invoke<Entity>(appearance,id);
            if(!req.valid() || !vh::invoke<bool>(loaded,req))continue;
            if(vh::invoke<bool>(putOn,p,req,FALSE))return true;
            fleetSample("Locker / collection application refused");return false;
        }
        fleetSample("Locker / collection streaming timed out");return false;
    }
    template<class Engine>
    bool verify(Engine& engine,Ped p,const Look& expected,bool undo,unsigned record) const {
        bool sawBelt=false,requested=false;
        for(int pass=0;pass<5;++pass){
            vh::runtime.wait(120);
            if(!current(p,undo,record))break;
            Collection check;
            Look actual;
            if(!check.capture(p) || !engine.describe(check.id,actual) ||
               !std::all_of(expected.begin(),expected.end(),[&](const Piece& item){return has(actual,item);}))continue;
            if(!undo || p!=owner || record!=who)return true;
            // A successful story restore can include an extra belt. Only
            // remove this session's exact KLPD item after verifying the
            // entire saved look. A belt already owned in any variant stays.
            const unsigned belt=record==unsigned(luciaChoice)?0x1cd3b40fu:0x03b49e0fu;
            const auto issued=std::find_if(dutyPieces.begin(),dutyPieces.end(),[&](const Piece& item){return item.item==belt;});
            if(issued==dutyPieces.end() || wears(expected,*issued) || !has(actual,*issued))return true;
            if(!sawBelt){sawBelt=true;continue;} // Let an in-flight change finish.
            if(!requested && pass<4 && vh::runtime.exists(takeOffPiece)){
                fleetSample("Locker / verified original plus issued belt / removing belt and checking again");
                vh::invoke<void>(takeOffPiece,p,belt);
                requested=true;
            }
        }
        if(sawBelt)fleetSample("Locker / original outfit and removal of issued belt not confirmed");
        return false;
    }
    // Garments before the accessories pinned to them, body pieces first.
    static unsigned insertRank(unsigned slot){return !gear(slot)?0u:role(slot)?1u:2u;}
    // A fresh Lucia request is hers to drop. dutyLook and bareLook are only borrowed.
    void releaseRepair(){
        if(repairLook!=none && repairLook!=dutyLook && repairLook!=bareLook)vh::invoke<void>(drop,repairLook);
        repairLook=none;
    }
    template<class Engine>
    bool requestSavedDuty(Engine& engine,bool capOn,ULONGLONG now){
        releaseRepair();
        repairLook=!capOn && bareLook!=none?bareLook:dutyLook;
        // Requesting an already loaded collection again can fail before putOn.
        const auto cached=vh::invoke<Entity>(appearance,repairLook);
        if(cached.valid() && vh::invoke<bool>(loaded,cached)){
            fleetSample("Locker / reusing ready duty appearance");
        }else if(!engine.load(repairLook)){
            fleetSample("Locker / duty request refused / no ready appearance");
            inspectAt=now+5000;return false;
        }
        return true;
    }
    // Test 16 rebuilt from whatever was left on Lucia after the wardrobe reset, so
    // every verified item, managed components included, must come back. Test 18:
    // an empty collection refused snapshot badge 48fe568a when items were inserted
    // in snapshot order. Start from a copy of what she wears, as the locker does,
    // drop leftover clothing, and add only what is missing, garments first.
    template<class Engine>
    bool rebuildLucia(Engine& engine,Ped me,Look& worn,bool full){
        Collection work;
        if(verifiedLook.empty() || !work.capture(me))return false;
        classify(worn);
        Look desiredLook;
        for(const auto& item:verifiedLook)if(full || !headwear(item.category))desiredLook.push_back(item);
        if(!full)for(const auto& item:worn)if(headwear(item.category))desiredLook.push_back(item);
        for(const auto& item:worn)if(gear(item.category) && !wears(desiredLook,item))
            if(!vh::invoke<bool>(remove,work.id,item.item))return false;
        Look refused;
        for(unsigned rank=0;rank<3;++rank)for(const auto& item:desiredLook)
            if(insertRank(item.category)==rank && !has(worn,item) &&
               !vh::invoke<bool>(insert,work.id,(uint64_t(item.variant)<<32)|item.item))refused.push_back(item);
        // One more try once everything else is in place.
        for(const auto& item:refused)
            if(!vh::invoke<bool>(insert,work.id,(uint64_t(item.variant)<<32)|item.item)){
                char detail[108];
                sprintf_s(detail,"Locker / Cop Lucia / rejected snapshot item %08x variant %08x",item.item,item.variant);
                fleetSample(detail);return false;
            }
        Look merged;
        if(!engine.describe(work.id,merged))return false;
        for(const auto& item:desiredLook)if(!has(merged,item))return false;
        if(!engine.load(work.id))return false;
        releaseRepair();
        repairLook=work.id;work.id=none;
        return true;
    }
    // A hat event can rebuild the story wardrobe without changing the ped.
    // Keep the verified merged collection separate from the original. Never
    // force a cap back onto an otherwise intact uniform or stall the script.
    template<class Engine>
    void maintain(Engine& engine,Ped me,ULONGLONG now){
        if(dutyLook==none || restoring || me!=owner || now<inspectAt)return;
        const bool lucia=who==unsigned(luciaChoice);
        inspectAt=now+(lucia?350:750);
        if(!isStory(me,who) || IS_PED_DEAD_OR_DYING(me,FALSE) || !IS_PED_ON_FOOT(me) ||
           stage==Custody::Arresting || Escort::falling(me) || Escort::rising(me))return;
        Collection check;
        Look worn;
        if(!check.capture(me) || !engine.describe(check.id,worn)){
            if(!unreadable)fleetSample("Locker / current outfit unreadable / waiting for next sample");
            unreadable=true;return;
        }
        unreadable=false;
        noteBelt(worn);
        // The duty cap is the player's choice. Its absence is never a loss, and
        // neither is the same piece in another variant.
        unsigned missing=0,drift=0,first[3]{},roles[4]{};
        bool capOn=false,wrongInsignia=false;
        for(auto& item:dutyPieces){
            if(headwear(item.category)){capOn|=has(worn,item);continue;}
            if(has(worn,item))continue;
            if(!lucia && (item.item==0x573649afu || item.item==0x8d2b1dc5u))wrongInsignia=true;
            if(wears(worn,item)){++drift;continue;}
            if(missing<3)first[missing]=item.category;
            ++missing;roles[role(item.category)]=1;
        }
        // A missing shirt or trousers alone is enough for Lucia. Keep Jason's
        // earlier rule. Accessories alone never trigger a Lucia repair.
        const bool lost=lucia?(roles[1] || roles[2]):(roles[1]+roles[2]+roles[3]>=2 || missing>=3);
        // Only Jason's confirmed duty shirt and badge keys get a cosmetic
        // correction. Never enter a repair loop over a variant alone.
        if(!wrongInsignia)insigniaAttempted=false;
        if(!lost && wrongInsignia && insigniaAttempted && !loadUntil)return;
        if(!lost && !wrongInsignia){
            if(lossChecks>=2)fleetSample("Locker / duty clothing recovered");
            lossChecks=repairAttempts=0;loadUntil=0;
            if(!intactSince)intactSince=now;
            else if(now-intactSince>=calmPeriod){episodeRepairs=0;halted=false;}
            return;
        }
        intactSince=0;
        if(++lossChecks<2){if(lucia)inspectAt=now+100;return;}
        char detail[200];
        if(!loadUntil){
            logKit(who,"changed outfit",worn);
            // Separates reference lifetime from an engine reset.
            sprintf_s(detail,"Locker / Cop %s / KLPD reference %s",name(who),
                      !source.valid()?"not kept":sourceHeld()?"still present":"gone");
            fleetSample(detail);
        }
        if(lucia && !loadUntil){
            // A native queue acknowledgement does not prove the clothes stuck.
            // If both attempts disappear, schedule the existing verified story
            // restore on the next patrol tick, rather than halting undressed.
            if(repairAttempts>=2 || episodeRepairs>=maxRepairs){
                fleetSample("Locker / Cop Lucia / uniform did not hold / restoring original outfit");
                restoring=true;retryAt=0;return;
            }
            ++repairAttempts;++episodeRepairs;
            const bool full=repairAttempts==2;
            sprintf_s(detail,"Locker / Cop Lucia / %u missing, %u variant / first slots %08x %08x %08x / fresh %s / cap %u",
                missing,drift,first[0],first[1],first[2],full?"complete kit":"keep headwear",unsigned(capOn));
            fleetSample(detail);
            if(!rebuildLucia(engine,me,worn,full)){
                fleetSample("Locker / Cop Lucia / fresh build refused / using saved duty outfit");
                if(!requestSavedDuty(engine,capOn,now))return;
            }
            loadUntil=now+5000;
            // A just-requested collection can still resolve to the default
            // appearance this frame. Mirror the first successful equip.
            inspectAt=now+50;
            return;
        }else if(!loadUntil){
            if(!lost && wrongInsignia)insigniaAttempted=true;
            // Out of repairs. Watch without repairing until a stable minute
            // starts a new episode, so a later true loss can still be repaired.
            if(episodeRepairs>=maxRepairs){
                if(!halted){
                    sprintf_s(detail,"Locker / Cop %s / %u repairs without a stable uniform / paused until it holds",
                        name(who),episodeRepairs);
                    fleetSample(detail);
                }
                halted=true;lossChecks=0;inspectAt=now+5000;return;
            }
            // A story transition can keep replacing the collection. Back off
            // until the game has had a chance to finish rebuilding it.
            if(repairAttempts>=2){
                fleetSample("Locker / duty clothing still missing / retry in 30 seconds");
                repairAttempts=lossChecks=0;inspectAt=now+30000;return;
            }
            ++repairAttempts;++episodeRepairs;
            if(!requestSavedDuty(engine,capOn,now))return;
            sprintf_s(detail,"Locker / Cop %s / %u duty items missing, %u in another variant / first slots %08x %08x %08x / "
                "repair %u of %u%s",name(who),missing,drift,first[0],first[1],first[2],episodeRepairs,maxRepairs,
                repairLook==bareLook?" / cap stays off":"");
            fleetSample(detail);
            loadUntil=now+5000;
        }
        if(now>loadUntil){
            fleetSample("Locker / duty appearance load timed out");
            loadUntil=0;inspectAt=now+(lucia?350:5000);return;
        }
        const auto req=vh::invoke<Entity>(appearance,repairLook);
        if(!req.valid() || !vh::invoke<bool>(loaded,req)){inspectAt=now+150;return;}
        const bool ok=vh::invoke<bool>(putOn,me,req,FALSE);
        fleetSample(ok?"Locker / duty appearance submitted / awaiting worn check":"Locker / duty reapply refused");
        loadUntil=0;inspectAt=now+(lucia?750:ok?1500:5000);
    }
    template<class Engine>
    bool restore(Engine& engine){
        if(!owner.valid())return true;
        restoring=true;
        Look original;
        if(exists(owner) && (!engine.describe(saved,original) || !wear(engine,owner,saved,true,who) ||
                              !verify(engine,owner,original,true,who))){
            retryAt=GetTickCount64()+5000;
            return false;
        }
        vh::invoke<void>(drop,saved);
        if(dutyLook!=none)vh::invoke<void>(drop,dutyLook);
        if(bareLook!=none)vh::invoke<void>(drop,bareLook);
        releaseRepair(); // Drops only a Lucia-owned request, never a borrowed duty copy.
        releaseSource(); // Only after her own outfit is verified back on.
        const auto released=who;
        *this={};
        fleetSample(released==unsigned(luciaChoice)?"Locker / Lucia / original collection released":
                                                    "Locker / Jason / original collection released");
        return true;
    }
    template<class Engine>
    std::wstring dress(Engine& engine,Ped p,Ped officer,unsigned record=unsigned(jasonChoice)){
        const auto actor=label(record);
        Collection own,officerLook;
        Look original,uniform;
        if(!current(p,false,record) || !exists(officer) || !own.capture(p) || !officerLook.capture(officer) ||
           !engine.describe(own.id,original) || !engine.describe(officerLook.id,uniform)){
            fleetSample("Locker / outfit copy or catalog unavailable");
            return L"Cannot read both outfits. Clothes unchanged.";
        }
        // Work only on a disposable copy of the officer. Keep the factory
        // variants, badges and belt intact. Preserve the complete original
        // collection separately until restoration has succeeded.
        classify(original);
        const unsigned byKey=classify(uniform);
        logKit(record,"before locker",original);
        logKit(record,"reference",uniform);
        // Jason: the officer copy with Jason's identity moved in. Lucia (Test 13,
        // donor body and unknown slots stayed on her): a separate copy of Lucia
        // with only the named KLPD clothing and gear moved in.
        const bool lucia=record==unsigned(luciaChoice);
        Look dutyKit;
        unsigned parts=0,ownOther=0,donorOther=0,skipped[4]{},roles[4]{};
        bool ownHead=false,copHead=false;
        for(const auto& item:original){
            ownHead|=head(item.category);
            ownOther+=!body(item.category) && !gear(item.category);
        }
        for(const auto& item:uniform){
            copHead|=head(item.category);
            if(lucia?gear(item.category):item.category && !body(item.category)){
                dutyKit.push_back(item);roles[role(item.category)]=1;
            }else if(!body(item.category) && donorOther++<4)skipped[donorOther-1]=item.category;
        }
        const unsigned clothes=unsigned(dutyKit.size());
        char detail[200];
        sprintf_s(detail,"Locker / Cop %s / own %u officer %u / heads %u %u / clothing slots %u",name(record),
            unsigned(original.size()),unsigned(uniform.size()),unsigned(ownHead),unsigned(copHead),clothes);
        fleetSample(detail);
        if(lucia){
            sprintf_s(detail,"Locker / Cop Lucia / top %u bottom %u footwear %u / %u by KLPD item key / own unknown slots kept %u / "
                "donor unknown slots left out %u / first %08x %08x %08x %08x",roles[1],roles[2],roles[3],byKey,ownOther,
                donorOther,skipped[0],skipped[1],skipped[2],skipped[3]);
            fleetSample(detail);
        }
        if(!ownHead || !copHead || clothes<3)return L"Cannot verify the uniform or face. Clothes unchanged.";
        // Never take Lucia's clothes off for a uniform without a top, bottom and footwear.
        if(lucia && (!roles[1] || !roles[2] || !roles[3]))return L"Female Key Lento uniform is incomplete. Clothes unchanged.";
        Collection work; // Lucia's working copy. The saved original stays untouched.
        Collection& outfit=lucia?work:officerLook;
        if(lucia){
            if(!work.capture(p))return L"Cannot read both outfits. Clothes unchanged.";
            for(const auto& item:original)if(gear(item.category))
                if(!vh::invoke<bool>(remove,work.id,item.item))return L"Cannot prepare the uniform. Clothes unchanged.";
            for(unsigned rank=0;rank<3;++rank)for(const auto& item:dutyKit){
                if(insertRank(item.category)!=rank)continue;
                if(!vh::invoke<bool>(insert,work.id,(uint64_t(item.variant)<<32)|item.item))
                    return L"Cannot fit the uniform to Lucia. Clothes unchanged.";
                ++parts;
            }
        }else{
            for(const auto& item:uniform)if(body(item.category) && !has(original,item))
                if(!vh::invoke<bool>(remove,officerLook.id,item.item))return L"Cannot prepare the uniform. Clothes unchanged.";
            for(const auto& item:original)if(body(item.category) && !has(uniform,item)){
                if(!vh::invoke<bool>(insert,officerLook.id,(uint64_t(item.variant)<<32)|item.item))
                    return L"Cannot preserve "+actor+L"'s appearance. Clothes unchanged.";
                ++parts;
            }
        }
        Look merged;
        if(!engine.describe(outfit.id,merged))return L"Uniform check failed. Clothes unchanged.";
        for(auto& item:original)if((lucia?!gear(item.category):body(item.category)) && !has(merged,item))
            return L"Could not verify "+actor+L"'s appearance. Clothes unchanged.";
        for(auto& item:lucia?dutyKit:uniform)if(!body(item.category) && !has(merged,item))
            return L"Could not verify the uniform. Clothes unchanged.";
        sprintf_s(detail,lucia?"Locker / Cop %s / %u KLPD items fitted to her own outfit / requesting complete outfit":
                               "Locker / Cop %s / %u identity items transferred / requesting complete outfit",name(record),parts);
        fleetSample(detail);
        if(!wear(engine,p,outfit.id,false,record))return L"Uniform could not load. Clothes unchanged.";
        owner=p;who=record;saved=own.id;own.id=none;
        if(verify(engine,p,merged,false,record)){
            dutyLook=outfit.id;outfit.id=none;
            dutyPieces=dutyKit;
            if(lucia){classify(merged);verifiedLook=merged;}
            logKit(record,"verified outfit",merged);
            beltSeen=beltVariant(record,merged);beltTracked=true;
            // A capless copy, so a repair keeps a voluntarily removed cap off.
            if(std::any_of(dutyKit.begin(),dutyKit.end(),[](const Piece& item){return headwear(item.category);})){
                Collection bare;
                bool ok=bare.capture(p);
                for(const auto& item:dutyKit)if(ok && headwear(item.category))ok=vh::invoke<bool>(remove,bare.id,item.item);
                if(ok){bareLook=bare.id;bare.id=none;}
                else fleetSample("Locker / capless duty copy unavailable / repairs restore the cap");
            }
            sprintf_s(detail,"Locker / Cop %s / worn outfit and identity confirmed",name(record));
            fleetSample(detail);
            return actor+L" equipped the Key Lento uniform.";
        }
        sprintf_s(detail,"Locker / Cop %s / worn outfit mismatch / restoring original",name(record));
        fleetSample(detail);
        return restore(engine)?L"Uniform failed. Original outfit restored.":L"Uniform incomplete. Retry Restore story character.";
    }
} jasonLocker;
lockerLook::Engine wardrobe;

const char* lockerRig(Ped actor){
    if(actor.valid() && actor==jasonLocker.owner && !jasonLocker.restoring)return JasonLocker::name(jasonLocker.who);
    if(actor.valid() && actor==uniformPed)return "locker officer";
    return "other";
}

// The same story wardrobe flow for both characters. Only the active story
// actor can dress, and only from that character's own KLPD reference.
template<class Engine>
std::wstring dressStory(Ped me,Engine& engine,unsigned record){
    const auto actor=JasonLocker::label(record);
    if(jasonLocker.owner.valid())
        return jasonLocker.who==record?L"Use Restore story character before dressing "+actor+L" again.":
                                       std::wstring(L"Use Restore story character before changing uniform.");
    const auto story=persistentPed(record);
    if(!exists(story) || (uniformPed.valid()?storyRecord!=record || storyPed!=story || me!=uniformPed:me!=story))
        return L"Switch to "+actor+L" in free roam first.";
    if(!engine.ready() || !JasonLocker::supported())
        return actor+L"'s wardrobe is unavailable in this build.";
    if(uniformPed.valid()){
        auto result=restoreStory();
        if(uniformPed.valid() || PLAYER_PED_ID()!=story)return result;
    }
    if(!JasonLocker::current(story,false,record) || !vh::runtime.spawnPed)return L"Stand at the locker as "+actor+L".";
    // Read the actual outfit keys, including the pack and department colours,
    // from a temporary officer. Keep it hidden until all requests complete.
    struct Reference {
        Ped ped{};
        ~Reference(){if(ped.valid())discardUniform(ped);}
    } ref;
    const bool lucia=record==unsigned(luciaChoice);
    const uint64_t source=lucia ? ::fleet::keyLentoFemaleOfficer : ::fleet::keyLentoOfficer;
    auto pos=position(story);pos.z-=3.f;
    if(!vh::runtime.spawnPed(source,pos,GET_ENTITY_HEADING(story),&ref.ped) ||
       !exists(ref.ped) || ref.ped==story || vh::invoke<uint64_t>(modelOf,ref.ped)!=source){
        fleetSample(lucia?"Locker / Cop Lucia / female KLPD reference unavailable":"Locker / Cop Jason / KLPD reference unavailable");
        return lucia?L"Female Key Lento uniform could not load.":L"Key Lento uniform could not load.";
    }
    applyStoryState(ref.ped,{false,false,true});
    auto result=jasonLocker.dress(engine,story,ref.ped,record);
    // Verified uniform: the locker keeps the hidden reference until restore.
    // Any failure still removes it here.
    if(jasonLocker.dutyLook!=JasonLocker::none && jasonLocker.owner==story){
        jasonLocker.source=ref.ped;jasonLocker.sourceModel=source;ref.ped={};
        fleetSample(lucia?"Locker / Cop Lucia / KLPD reference kept hidden until restore":
                          "Locker / Cop Jason / KLPD reference kept hidden until restore");
    }
    return result;
}
template<class Engine>
std::wstring dressJason(Ped me,Engine& engine){return dressStory(me,engine,unsigned(jasonChoice));}
template<class Engine>
std::wstring dressLucia(Ped me,Engine& engine){return dressStory(me,engine,unsigned(luciaChoice));}
