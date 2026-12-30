// What the voice mod may know about a person (FfrPersonFactsV1): the name on their ID, and their own side of what happened.
// Plain English for the AI, never shown to the player. Script thread, except personLocked.
struct KnownPerson {Ped who{}; mdt::Identity id; std::wstring past;};
std::deque<KnownPerson> knownPeople; // under gate; only people somebody asked about, kept so the ID never changes
KnownPerson& personLocked(Ped who){
    for(auto& known:knownPeople)if(known.who==who)return known;
    knownPeople.push_back({who,mdt::drawIdentity(time(nullptr)),{}});
    return knownPeople.back();
}

// The same truth the scene rolled, so the answers fit the evidence.
std::wstring suspectSide(const PriorityScene& scene,size_t i){
    const auto id=scene.call->id;const auto truth=scene.truth;
    const std::wstring plan=truth==1?L" You want to run.":truth==3?L" You have a gun hidden and might use it.":L" You are ready to give up.";
    switch(scene.call->incident){
        case Incident::Shooting:
            return isOfficerDown(id)?L"You and your friends shot a police officer here.":isFloridaMan(id)?L"You fired a machine gun at people in the street. You feel unstoppable.":
                L"You were shooting at people here.";
        case Incident::Pursuit:
            return isHitAndRun(id)?L"You hit another car, left the crash and fled from the police.":isCarjacking(id)?L"You forced a driver out, took their car and fled from the police.":
                isPursuitAssist(id)?L"You fled from the police in a car.":L"The car you drove is stolen and the police are looking for it.";
        case Incident::StoreAlarm: return scene.bananaShop()?L"You tried to rob a store here with a banana instead of a gun.":L"You took part in the armed robbery of a store here.";
        case Incident::Stabbing: return L"You attacked people here with a knife.";
        case Incident::Fight: return isRoadRage(id)?L"You and another driver crashed. You got angry and started hitting them.":L"You started a fist fight here.";
        case Incident::Suspicious: return L"You were looking into parked cars and somebody called the police. You do not want to explain it.";
        case Incident::Drugs: return i?L"You were buying drugs from the person next to you.":L"You were selling drugs to the person next to you.";
        case Incident::Domestic:
            return truth==2?L"You argued loudly with your partner about money. Nobody was hurt.":truth==i?
                L"You hit your partner and smashed their phone in an argument. You say nothing happened and want the police to leave.":
                L"Your partner hit you and smashed your phone. The phone is still on the ground. You are shaken.";
        case Incident::Welfare:
            return std::wstring(L"A relative could not reach you and asked the police to check on you. ")+(!truth?L"Your phone died. You are fine.":
                truth==1?L"You feel dizzy and do not know how long you have been here.":L"You are hiding something illegal and want to leave.");
        case Incident::Crisis: return L"Everything went wrong for you this year. You sit alone, sad and very tired. At first you want to be left alone. "
            L"If the officer is calm and kind you slowly agree to get help. Never talk about ways to hurt yourself.";
        case Incident::Crash: return L"You crashed your car. The door is jammed and you are trapped inside, awake and scared.";
        case Incident::Assist:
            return isFelonyStop(id)?L"You are wanted for armed robbery and an officer stopped your car at gunpoint."+plan:
                !truth?L"An officer stopped your car for a small traffic violation. You wait for the ticket.":
                truth==1?L"An officer stopped your car. You gave them a fake name."+plan:L"An officer stopped your car. There is a warrant for your arrest."+plan;
        case Incident::Mugging: return L"You were robbing people here at gunpoint.";
        default: return {};
    }
}
std::wstring civilianSide(const PriorityScene& scene,bool first){
    if(scene.call->incident==Incident::Assist)return L"You are the police officer who made this traffic stop. The player is a colleague who came to help you.";
    if(isOfficerDown(scene.call->id))return L"You are a police officer. Somebody shot you and you are badly hurt. The player is a colleague who came to help you.";
    switch(scene.call->incident){
        case Incident::Mugging: return L"A robber pointed a gun at you and wanted your money.";
        case Incident::Stabbing: return L"Somebody with a knife attacked people here and came at you.";
        case Incident::Fight: return isRoadRage(scene.call->id)?first?L"You crashed with another driver, who then started hitting you.":L"You saw two drivers crash. Then one of them started hitting people.":L"Somebody started hitting you for no reason.";
        case Incident::Shooting: return L"A man fired a machine gun at people here, you among them.";
        default: return {};
    }
}
// Who this person is in what the officer is working on. Empty: nobody special.
// asked: somebody talks to them. Otherwise the breath test must not be rolled yet: a bottle found later changes the odds.
std::wstring sideOf(Ped p,const Dispatch& now,bool asked){
    if(partnerPed(p))return L"You are a police officer and the player's partner. You ride and work together.";
    if(serviceCrew(p))return L"You came to help the player with this scene. You are on the same side.";
    const auto* stop=now.accepted?townStopById(now.incident):nullptr;
    if(p==medicalScene.patient)return std::wstring(L"You are hurt or unwell and need a medic. ")+(stop?stop->report:L"");
    if(isSceneClerk(p))return dialogueBanana?L"You are the clerk of the store here. Somebody tried to rob it with a banana.":L"You are the clerk of the store here. Armed robbers just robbed it.";
    if(activeScene && activeScene->call && activeScene->started){ // before that the truth is not rolled
        const auto at=std::find(incidentPeds.begin(),incidentPeds.end(),p);
        if(at!=incidentPeds.end())return suspectSide(*activeScene,size_t(at-incidentPeds.begin()));
        if(isIncidentCivilian(p))return civilianSide(*activeScene,p==incidentCivilians[0]);
    }
    if(p==trafficStop.driver){
        const auto car=trafficStop.vehicle;
        const int rule=badDrivers.seenDoing(p);
        const bool rolled=std::any_of(evidenceDesk.breaths.begin(),evidenceDesk.breaths.end(),[&](const auto& b){return b.who==p;});
        std::wstring text=L"You were driving and the player pulled you over. ";
        text+=rule>=0?std::wstring(L"You know why: ")+violations::list[rule].label+L".":L"You are not sure why.";
        if(const int bac=asked || rolled?bloodAlcohol(p):-1;bac>=0)text+=bac>=8?L" You drank too much to drive and hope nobody notices.":bac?L" You had one drink earlier.":L" You have not been drinking.";
        if(exists(car) && EvidenceDesk::stolen(car))text+=L" The car is stolen.";
        if(const auto* load=evidenceDesk.before(car,evidence::Trunk)?nullptr:evidenceDesk.loadOf(car)){ // once searched, the result speaks
            std::wstring bad;
            for(const auto i:load->items)if(evidence::items[i].kind)bad+=(bad.empty()?L"":L", ")+std::wstring(evidence::items[i].label);
            text+=bad.empty()?L" There is nothing illegal in the trunk.":L" Hidden in the trunk: "+bad+L". You do not want it found.";
        }
        return text;
    }
    if(heldAtStop(p))return L"You are a passenger in a car the player pulled over. You were not driving.";
    if(stop && p==contact){
        std::wstring text=std::wstring(L"You called the police. The report: ")+stop->report;
        for(const auto& account:witnessAccounts)if(account.call==stop->id)text+=std::wstring(L" What you know: ")+account.statement+L" "+account.detail;
        return text;
    }
    return {};
}
// Kept for later: a prisoner still knows why once the call or the stop is over.
std::wstring rememberSide(Ped p,const Dispatch& now,bool asked=false){
    if(!p.valid() || !exists(p))return {};
    auto side=sideOf(p,now,asked);
    std::lock_guard<std::mutex> lock(gate);
    auto& past=personLocked(p).past;
    if(!side.empty())return past=std::move(side);
    return past.empty()?past:L"Earlier, and over now: "+past;
}
std::wstring caseOf(Ped p,const Dispatch& now){
    std::wstring text=std::wstring(L"The player is a police officer on duty, ")+agency::current().label+L".";
    const auto add=[&](const std::wstring& more){if(!more.empty())text+=L" "+more;};
    add(rememberSide(p,now,true));
    uint64_t seen=0;
    {std::lock_guard<std::mutex> lock(gate);for(const auto& entry:observations)if(entry.first==p)seen=entry.second;}
    if(serviceCrew(p) || isIncidentCivilian(p))return text;
    std::wstring crimes;
    for(size_t i=0;i<std::size(mdt::offenses);++i)if(seen>>i&1)crimes+=(crimes.empty()?L"":L", ")+std::wstring(mdt::offenses[i].label);
    if(!crimes.empty())add(L"The player suspects you of: "+crimes+L".");
    for(const auto& search:evidenceDesk.searched){
        const bool person=search.who==p;
        if(person || (p==trafficStop.driver && search.who==trafficStop.vehicle) || (p==evidenceDesk.stopDriver && search.who==evidenceDesk.stopCar))
            add((person?L"The player searched you and found: ":L"The player searched your car and found: ")+(search.text.empty()?std::wstring(L"nothing."):search.text));
    }
    if(hasCustodyRestraint(p))add(GET_VEHICLE_PED_IS_USING(p,FALSE).valid()?L"You are under arrest, handcuffed, sitting in a police vehicle.":L"You are under arrest and handcuffed.");
    else if(p==suspect && stage==Custody::Fled)add(L"You are running away from the player.");
    else if(underOrder(p))add(L"The player ordered you to stop and stay where you are.");
    else if(const auto* scene=sceneNear(p,now);scene && !isIncidentPed(p))
        add(std::wstring(L"Something happened close to you just now. The report: ")+scene->report+(talkVariant(p)?L" You did not see it.":L" You saw it happen."));
    return text;
}
// Three lines of UTF-8: first name, who they are, what is going on (empty off duty). 0: nothing to tell.
int writeFacts(uint64_t a,uint64_t b,char* out,int size){
    const Ped p{a,b};
    if(!out || size<=0 || !p.valid() || (scriptThread && scriptThread!=GetCurrentThreadId()))return 0;
    std::wstring text;
    try{
        Dispatch now;
        mdt::Identity id;
        {std::lock_guard<std::mutex> lock(gate);now=desired;id=personLocked(p).id;}
        text=id.first+L"\nYour full name is "+id.first+L" "+id.last+L". You are "+std::to_wstring(id.age)+L" years old, born "+id.birth+L", and live at "+id.address+L".\n";
        if(now.duty)text+=caseOf(p,now);
    }catch(const vh::Missing&){if(text.empty())return 0;}
    catch(...){return 0;} // never into the other mod
    while(!text.empty()){
        const int need=WideCharToMultiByte(CP_UTF8,0,text.data(),int(text.size()),nullptr,0,nullptr,nullptr);
        if(need<size){const int n=WideCharToMultiByte(CP_UTF8,0,text.data(),int(text.size()),out,size-1,nullptr,nullptr);out[n]=0;return n;}
        text.resize(text.size()-(std::min)(text.size(),size_t(need-size+1)));
    }
    return 0;
}
