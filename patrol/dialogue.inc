enum class TalkRole { Pedestrian,Driver,Passenger,Witness,Clerk,StoreSuspect,Patient,Detained };
enum class Topic : unsigned { Main=1, Destination,TripTime,Stop,Vehicle,PassengerView,
    Local,Saw,Detail,Statement,OtherWitness,Alarm,Description,Injuries,Needs,Account,Clarify,StoreAccount,StorePartner,
    Symptoms,Onset,FeelingNow,Ambulance,
    // 0.6.0 civilian welfare check. Appended so existing keys keep their values.
    Welfare,WelfareHelp,WelfareCause,WelfareSafe,WelfareInjury,WelfareEMS,
    TripDetail,PassengerDetail,DriverPapers,AlarmDetail,StoreAlone,NeedsHelp,PatientAfter,
    // 0.7.0: officer action after the hurt person agrees to EMS. No spoken reply.
    WelfareRequestEMS };
// Read once when the conversation starts, so every answer stays consistent.
enum class WelfareState { Fine,Shaken,Hurt };
enum class WelfareCause { None,TrafficStop,Arrest };
struct TalkSession {
    TalkRole role=TalkRole::Pedestrian;
    WelfareState welfare=WelfareState::Fine;
    WelfareCause cause=WelfareCause::None;
    bool banana=false;
    bool marinaTrip=false;
    unsigned insideCrew=0;
    Ped person{};
    unsigned generation=0,assignment=0;
    Vehicle stoppedCar{};
    std::string call;
    unsigned variant=0;
    bool quietAmbient=false;
    ULONGLONG nextPause=0;
    ULONGLONG nextCheck=0;
};
// Gameplay state is fiber-owned, while talkView and talkSpeech belong to gate.
TalkSession speaking;
Ped dialogueClerk{}; // refreshed every tick from the live scene
bool isSceneClerk(Ped p){return p.valid() && p==dialogueClerk;}
bool dialogueBanana=false;
unsigned clerkAssignment=0,clerkShift=0;
Ped currentIDClerk() {
    if(!dialogueClerk.valid()) return {};
    std::lock_guard<std::mutex> lock(gate);
    return desired.duty && desired.accepted && isShopRobbery(desired.incident) &&
        desired.assignment==clerkAssignment && shift==clerkShift?dialogueClerk:Ped{};
}
unsigned dialogueSurrenderMask=0;
bool surrenderedShopSubject(Ped who) {
    for(unsigned i=0;i<incidentPeds.size();++i)
        if((dialogueSurrenderMask&(1u<<i)) && who==incidentPeds[i]) return true;
    return false;
}
Conversation talkView;
std::optional<std::wstring> talkSpeech;
struct TalkStatement {unsigned shift,assignment;std::string call;};
std::optional<TalkStatement> talkStatement;
std::optional<std::pair<unsigned,unsigned>> lastStatement;
std::optional<std::string> takeTalkStatementLocked() {
    auto statement=std::exchange(talkStatement,{});
    if(statement && desired.duty && desired.accepted && desired.onScene && shift==statement->shift &&
       desired.assignment==statement->assignment && desired.incident==statement->call) return statement->call;
    return {};
}
unsigned nextTalkEpoch(unsigned epoch) { return epoch==UINT_MAX?1:epoch+1; }
void resetTalkLocked() {
    unsigned epoch=nextTalkEpoch(talkView.epoch);
    talkView={}; talkView.epoch=epoch; talkSpeech.reset();
}
const wchar_t* speakerName(TalkRole role) {
    switch(role) {
        case TalkRole::Driver:return L"Driver";
        case TalkRole::Passenger:return L"Passenger";
        case TalkRole::Witness:return L"Reporting party";
        case TalkRole::Clerk:return L"24/7 clerk";
        case TalkRole::StoreSuspect:return L"Store suspect";
        case TalkRole::Patient:return L"Medical patient";
        case TalkRole::Detained:return L"Detained subject";
        default:return L"Pedestrian";
    }
}
struct WitnessAccount {std::string_view call; const wchar_t *statement,*detail;};
constexpr WitnessAccount witnessAccounts[]{
    {"KL-FUEL",L"They drove off before I could settle the pump.",L"I kept the pump receipt. It has the sale time and the amount."},
    {"KL-SHOP",L"I saw them leave the store with groceries they hadn't paid for.",L"I've written down each item that was missing."},
    {"KL-ATM",L"I used the ATM. I don't know where the wallet went.",L"The machine has a camera. You can check when I was here."},
    {"KL-HOME",L"My parcel was on the porch when the delivery notice came through.",L"I can show you the timestamp on the doorbell recording."},
    {"KL-DOCK",L"I found the boat rail broken this morning.",L"The marina manager knows when it was last checked."},
    {"KL-TOW",L"The vehicle stopped pulling as I reached the forecourt exit.",L"It won't move under its own power. I could use a tow."},
    {"KL-COLD",L"I found a sealed cooler after the ferry crew left.",L"There's a ferry sticker on it. I haven't opened it."},
    {"KL-COLD-2",L"I left my cooler at the supermarket after my shift.",L"Check under the handle. There's a dent beside the ferry sticker."},
    {"KL-SWIPE",L"Someone scraped my car while we were unloading.",L"There's blue paint on the door. The gas clerk may have seen the van."},
    {"KL-SWIPE-2",L"A blue delivery van went past with its mirror cracked.",L"The pump receipt gives you the time. I couldn't read the plate."},
    {"KL-KEYS",L"My keys were on the porch. They were gone when I came back.",L"There's a faded pelican on the fob."},
    {"KL-KEYS-2",L"Someone turned a set of keys in at the desk.",L"Three keys, a brass tag and a faded pelican fob."}
};
std::wstring talkReply(const TalkSession& s,Topic topic) {
    if(s.banana && s.role==TalkRole::Clerk) {
        if(topic==Topic::Alarm)return L"He told me to empty the register. Then the price sticker fell off his banana.";
        if(topic==Topic::Description)return L"Two of them. One held the banana. The other kept telling him to put it back.";
        if(topic==Topic::Injuries)return L"I'm okay. I hit the alarm before I saw what he was holding.";
    }
    if(s.banana && s.role==TalkRole::StoreSuspect) {
        if(topic==Topic::StoreAccount)return L"We came in for breakfast. This got out of hand.";
        if(topic==Topic::StorePartner)return L"Ask my friend whose idea the banana was.";
    }
    if(topic==Topic::Statement || topic==Topic::Detail) {
        for(const auto& account:witnessAccounts) if(account.call==s.call)
            return topic==Topic::Statement?account.statement:account.detail;
    }
    const bool first=s.variant==0;
    const bool stopNearby=s.cause==WelfareCause::TrafficStop;
    switch(topic) {
        case Topic::Welfare:
            if(s.welfare==WelfareState::Hurt)return L"Not really. I took a knock and it hurts, but I can stand.";
            if(s.welfare==WelfareState::Shaken)return L"I'm okay. Just a bit rattled by what's going on over there.";
            return first?L"I'm fine, thanks for checking. Just heading home.":L"I'm doing alright, officer. Just passing through.";
        case Topic::WelfareHelp:return first?L"No, I'm only a couple of streets from home. Thank you.":L"I think I know the way. I'll be on my way shortly.";
        case Topic::WelfareCause:return stopNearby?L"The traffic stop. Seeing the lights up close made me nervous.":
                                                   L"The arrest. I didn't expect to see that on my way past.";
        case Topic::WelfareSafe:return first?L"Yes, I'll head home. It's only a few minutes from here.":L"I'll wait with a friend down the road until I've calmed down.";
        case Topic::WelfareInjury:return L"Mostly my side. I can move my arms and walk, it's just sore.";
        // The player decides; nothing is requested from this answer.
        case Topic::WelfareEMS:return L"If you think it's needed, yes. I'll stay here until they come.";
        case Topic::Symptoms:return L"I felt faint waiting here. For a moment my vision went blurry.";
        case Topic::Onset:return L"A few minutes ago. I was standing by the pumps in the heat.";
        case Topic::FeelingNow:
            if(medicalScene.outcome==MedicalScene::Outcome::Treated) return L"I'm feeling better since the medic saw me. Thank you for staying.";
            if(medicalScene.outcome==MedicalScene::Outcome::Recovered) return L"My head feels clearer now. The dizziness has eased.";
            return L"I can hear you. I still feel a little light-headed.";
        case Topic::Ambulance: {
            if(medicalScene.outcome==MedicalScene::Outcome::Treated) return L"The medic's checked on me. I told them what happened.";
            for(size_t i=0;i<responders.units.size();++i) {
                const auto& u=responders.units[i];
                if(Responders::types[u.kind].action!=Action::RequestEMS || !u.crew.valid() || u.focus!=s.person ||
                   u.medicalAssignment!=s.assignment || u.shiftId!=s.generation) continue;
                if(u.phase==Responders::Phase::Working) return L"I'll tell the medic about the dizziness.";
                return L"Thanks for calling them. Could you wait here with me?";
            }
            if(medicalScene.outcome==MedicalScene::Outcome::Recovered) return L"I feel steadier. Please let dispatch know how I'm doing.";
            return L"Could you ask an ambulance to come and check on me?";
        }
        case Topic::PatientAfter:return L"I'm going to sit in the shade and call someone to pick me up.";
        case Topic::Destination:
            if(s.role==TalkRole::Passenger)return s.marinaTrip?L"We're picking a friend up at the marina.":L"We just got off work. I'm getting a ride home.";
            return s.marinaTrip?L"I'm headed to the marina to pick someone up.":L"I'm on my way home from work.";
        case Topic::TripTime:return s.marinaTrip?L"They called a few minutes ago. They're waiting by the dock.":L"We finished a few minutes ago. I usually take this road.";
        case Topic::TripDetail:
            if(s.marinaTrip)return first?L"An old friend. His shift at the docks just ended.":L"A friend of ours. We said we'd meet him by the ramp.";
            return first?L"I stock shelves at a shop in town. I was on the early shift.":L"I work in a kitchen. We finished cleaning up and left.";
        case Topic::Stop:return first?L"I saw your lights and pulled over. What happened?":L"I'm not sure why you stopped me, officer.";
        case Topic::Vehicle:return first?L"I've been driving this car today. You can run the plate.":L"I have the paperwork here if you need to check it.";
        case Topic::DriverPapers:return first?L"Since I left the house. Nobody else has driven it today.":L"It's in the glove box. Should I get it out?";
        case Topic::PassengerView:return first?L"I was looking out my window when we pulled over.":L"I was checking my phone. I didn't see much of the road.";
        case Topic::PassengerDetail:return first?L"I saw the lights reflected in the window. That's when I looked back.":L"Just a message. I looked up when the car slowed down.";
        case Topic::Local:return first?L"I live a couple of streets from here.":L"I'm just passing through town.";
        case Topic::Saw:return first?L"I heard traffic, but I didn't see anything I could identify.":L"I've only just got here. I didn't see what happened.";
        case Topic::OtherWitness:return L"I don't know who else got a good look. You'd have to ask them.";
        case Topic::Alarm:return L"I hit the alarm behind the counter when the robbery started.";
        case Topic::Description:
            if(s.insideCrew==1)return L"I only saw one person inside, carrying a duffel bag.";
            if(s.insideCrew==2)return L"Two came in. One of them had a duffel bag.";
            return L"Three came in together. Only one was carrying a bag.";
        case Topic::AlarmDetail:return s.insideCrew==1?L"I couldn't see the lot from the counter. Someone could have been outside.":
            L"The one with the bag was closest. I lost sight of the rest behind the shelves.";
        case Topic::Injuries:return L"I can talk. I haven't checked on everyone else.";
        case Topic::StoreAccount:return first?L"I was here when the alarm went off. I'll keep my hands up.":L"I hear you. I'll stay here, but I don't want to answer questions.";
        case Topic::StorePartner:return first?L"I can only tell you what I did. Ask them yourself.":L"I'd like to talk to a lawyer first.";
        case Topic::StoreAlone:return L"I walked in on my own. That's all I'm saying.";
        case Topic::Needs:return first?L"Could you tell me what happens next?":L"I'd like to speak with someone before answering more questions.";
        case Topic::NeedsHelp:return first?L"Yes, please let me call my family. They'll be wondering where I am.":L"A lawyer, please. I'll wait.";
        case Topic::Account:return first?L"I'll give you my side, but I can't speak for anyone else.":L"I'd rather not answer questions right now.";
        case Topic::Clarify:return first?L"That's what I remember. I don't want to guess about the rest.":L"I don't have anything to add to that.";
        default:return L"I'm listening.";
    }
}
const wchar_t* accountFollowUp(std::string_view call) {
    if(call=="KL-FUEL")return L"Do you have a receipt?";
    if(call=="KL-SHOP")return L"Have you listed the missing items?";
    if(call=="KL-ATM")return L"Is there a camera at the ATM?";
    if(call=="KL-HOME")return L"Did you get that on video?";
    if(call=="KL-DOCK")return L"Who knows when the rail was last checked?";
    if(call=="KL-TOW")return L"Can you move the vehicle?";
    if(call=="KL-COLD")return L"Anything distinctive on the cooler?";
    if(call=="KL-COLD-2")return L"How could I identify your cooler?";
    if(call=="KL-SWIPE")return L"Did the other vehicle leave a mark?";
    if(call=="KL-SWIPE-2")return L"Can you narrow down when the van passed?";
    if(call=="KL-KEYS" || call=="KL-KEYS-2")return L"Can you describe the key ring?";
    return L"What specific detail do you remember?";
}
std::vector<Entry> talkTopics(const TalkSession& session,Topic last) {
    const auto role=session.role;
    const auto welfare=session.welfare;
    std::vector<Entry> out;
    auto add=[&](const wchar_t* label,Topic topic){out.push_back({label,unsigned(topic)});};
    // Welfare branches on the state read at the start of the conversation.
    if(last==Topic::WelfareEMS && welfare==WelfareState::Hurt && role==TalkRole::Pedestrian)
        add(L"Request EMS for this person",Topic::WelfareRequestEMS);
    if(last==Topic::Welfare){
        if(welfare==WelfareState::Hurt){add(L"Where does it hurt?",Topic::WelfareInjury);add(L"Do you want me to get EMS to check you?",Topic::WelfareEMS);}
        else if(welfare==WelfareState::Shaken){add(L"What rattled you?",Topic::WelfareCause);add(L"Do you have somewhere safe to go?",Topic::WelfareSafe);}
        else add(L"Do you need help with anything?",Topic::WelfareHelp);
    }
    if(last==Topic::WelfareInjury)add(L"Do you want me to get EMS to check you?",Topic::WelfareEMS);
    if(last==Topic::WelfareCause)add(L"Do you have somewhere safe to go?",Topic::WelfareSafe);
    if(last==Topic::Main) {
        switch(role) {
            case TalkRole::Driver: add(L"Where are you headed?",Topic::Destination);add(L"Do you know why I stopped you?",Topic::Stop);break;
            case TalkRole::Passenger: add(L"What did you see from your seat?",Topic::PassengerView);add(L"Where were you going?",Topic::Destination);break;
            case TalkRole::Witness: add(L"Tell me what happened",Topic::Statement);add(accountFollowUp(session.call),Topic::Detail);break;
            case TalkRole::Clerk: add(L"Who called in the alarm?",Topic::Alarm);add(L"Is anyone hurt?",Topic::Injuries);break;
            case TalkRole::StoreSuspect:add(L"What happened in the store?",Topic::StoreAccount);add(L"Do you need anything?",Topic::Needs);break;
            case TalkRole::Patient:add(L"Tell me how you felt",Topic::Symptoms);add(L"How do you feel now?",Topic::FeelingNow);break;
            case TalkRole::Detained:add(L"Do you need anything?",Topic::Needs);add(L"Do you want to give an account?",Topic::Account);break;
            case TalkRole::Pedestrian:add(L"Are you from around here?",Topic::Local);add(L"Are you doing okay?",Topic::Welfare);break;
        }
    } else {
        if(last==Topic::Local || last==Topic::Welfare)add(L"Did you see what happened?",Topic::Saw);
        if(last==Topic::Destination){
            add(session.marinaTrip?L"When are they expecting you?":L"When did your shift end?",Topic::TripTime);
            add(session.marinaTrip?L"Who are you picking up?":L"What do you do for work?",Topic::TripDetail);
        }
        if(last==Topic::PassengerView)add(session.variant?L"What were you checking on your phone?":L"What caught your attention?",Topic::PassengerDetail);
        if(last==Topic::Stop) add(L"Can you identify the vehicle?",Topic::Vehicle);
        if(last==Topic::Vehicle)add(session.variant?L"Where are those papers?":L"How long have you had the car today?",Topic::DriverPapers);
        if(last==Topic::Statement) add(accountFollowUp(session.call),Topic::Detail);
        if(last==Topic::Saw || last==Topic::Detail || last==Topic::PassengerView) add(L"Who else might have seen it?",Topic::OtherWitness);
        if(last==Topic::Alarm) add(L"How many came inside?",Topic::Description);
        if(last==Topic::Description){
            if(!session.banana)add(session.insideCrew==1?L"Could you see anyone outside?":L"Who was closest to you?",Topic::AlarmDetail);
            add(L"Was anyone hurt?",Topic::Injuries);
        }
        if(last==Topic::StoreAccount){
            if(session.insideCrew>1 || session.banana)add(L"Do you know the other person?",Topic::StorePartner);
            else if(!session.variant)add(L"Did you come in alone?",Topic::StoreAlone);
        }
        if(last==Topic::Needs || (last==Topic::Account && session.variant))
            add(session.variant?L"Who would you like to speak to?":L"Is anyone expecting you?",Topic::NeedsHelp);
        if(last==Topic::Symptoms) add(L"When did it start?",Topic::Onset);
        if(last==Topic::Onset || last==Topic::Ambulance) add(L"How do you feel now?",Topic::FeelingNow);
        if(last==Topic::FeelingNow || last==Topic::Symptoms) {
            if(medicalScene.outcome==MedicalScene::Outcome::Treated || medicalScene.outcome==MedicalScene::Outcome::Recovered)
                add(L"How will you get home?",Topic::PatientAfter);
            else add(L"Talk about the ambulance",Topic::Ambulance);
        }
        const bool declined=session.variant && (last==Topic::Needs || last==Topic::Account ||
            last==Topic::NeedsHelp || ((last==Topic::StoreAccount || last==Topic::StorePartner) && !session.banana));
        if(!declined && last!=Topic::Clarify) add(L"Anything else you want to add?",Topic::Clarify);
        add(L"Repeat your answer",last);
        add(L"Other questions",Topic::Main);
    }
    return out;
}
bool trafficParticipant(Ped who,Ped me) {
    return trafficStop.parked && !trafficStop.pursuit && (who==trafficStop.driver || atStopWindow(who,me) ||
        std::find(trafficStop.orderedOut.begin(),trafficStop.orderedOut.end(),who)!=trafficStop.orderedOut.end());
}
bool medicalTalkTarget(const Dispatch& state,unsigned generation,Ped who) {
    return who.valid() && who==medicalScene.patient && state.duty && state.accepted && state.incident=="KL-MED" &&
        state.assignment==medicalScene.assignment && generation==medicalScene.generation &&
        medicalScene.outcome!=MedicalScene::Outcome::Died && medicalScene.outcome!=MedicalScene::Outcome::Missing;
}
bool willingToTalk(Ped me,Ped who,const Dispatch& state,unsigned generation) {
    if(!exists(me) || IS_PED_DEAD_OR_DYING(me,FALSE) || !IS_PED_ON_FOOT(me)) return false;
    // The injured call actor can be conscious while the game suppresses the on-foot or healthy-ped flags.
    if(who.valid() && who==medicalScene.patient)
        return medicalTalkTarget(state,generation,who) && exists(who) && !IS_ENTITY_DEAD(who) &&
            closeTo(me,who,3.5f) && HAS_ENTITY_CLEAR_LOS_TO_ENTITY(me,who,TRUE,FALSE);
    return idEligible(me,who) &&
        ((!IS_PED_ON_FOOT(who) && !canStandForArrest(who)) || HAS_ENTITY_CLEAR_LOS_TO_ENTITY(me,who,TRUE,FALSE)) &&
        !(who==suspect && stage==Custody::Fled) &&
        !vh::invoke<bool>(0xC7E07B7D44331FF4ull,who) && !vh::invoke<bool>(0x9959D871B7A60E03ull,who,me) &&
        (!vh::runtime.exists(0xE152AEA6B1DF64D3ull) || !vh::invoke<bool>(0xE152AEA6B1DF64D3ull,who));
}
Ped talkTarget(Ped me,Ped pinned,const Dispatch& state,unsigned generation,bool trafficOnly) {
    const auto patient=medicalScene.patient;
    if(!trafficOnly && medicalTalkTarget(state,generation,patient)) {
        if(pinned.valid()) return pinned==patient?patient:selectIDSubject(me,pinned);
        // A deliberate aim wins in a crowd. Without aim the marked patient takes priority in speaking range.
        if(willingToTalk(me,patient,state,generation)) {
            const int player=vh::invoke<int>(0x26A8372BB81C7A4Full);
            for(auto id:{0x6637598F5199C222ull,0xF47CF152597E83EEull}) {
                alignas(16) Entity aimedAt{};
                if(vh::runtime.exists(id) && vh::invoke<bool>(id,player,&aimedAt) && exists(aimedAt) && IS_ENTITY_A_PED(aimedAt))
                    return aimedAt==patient?patient:selectIDSubject(me,aimedAt);
            }
            return patient;
        }
    }
    return selectIDSubject(me,pinned);
}
// Only a free pedestrian may receive our turn/stand task. A second frozen
// subject or a parked prisoner is no longer the current suspect.
bool ordinarySpeaker(Ped who){
    return !underOrder(who) && !isIncidentPed(who) && who!=medicalScene.patient &&
        who!=trafficStop.driver && who!=pickupPassenger && !IS_ENTITY_A_MISSION_ENTITY(who);
}
// Called on the script fiber, never in the radio's endConversation() or under gate.
void releaseTalkHold(){
    const auto who=speaking.person;
    if(speaking.quietAmbient && exists(who)){
        // If custody or another scene just took over, leave its own block intact.
        if(!underOrder(who) && !isIncidentPed(who) && who!=trafficStop.driver &&
           who!=pickupPassenger && who!=medicalScene.patient)passengerEvents(who,false);
    }
    speaking={};
}
bool stillTalking(Ped me,const Dispatch& state,unsigned generation) {
    if(!state.duty || speaking.generation!=generation || !willingToTalk(me,speaking.person,state,generation)) return false;
    if(speaking.role==TalkRole::Pedestrian && !ordinarySpeaker(speaking.person))return false;
    if(speaking.role==TalkRole::Patient && !medicalTalkTarget(state,generation,speaking.person)) return false;
    if(speaking.stoppedCar.valid() && (trafficStop.vehicle!=speaking.stoppedCar || !trafficParticipant(speaking.person,me))) return false;
    if(!speaking.call.empty() && (!state.accepted || state.assignment!=speaking.assignment || state.incident!=speaking.call)) return false;
    if(speaking.role==TalkRole::StoreSuspect && !surrenderedShopSubject(speaking.person)) return false;
    return true;
}
void monitorTalk(Ped me,const Dispatch& state,unsigned generation,Ped clerk,unsigned surrenderMask=0,bool banana=false) {
    dialogueClerk=clerk;
    dialogueBanana=banana && state.accepted && isShopRobbery(state.incident);
    clerkAssignment=state.assignment;clerkShift=generation;
    dialogueSurrenderMask=surrenderMask;
    if(!speaking.person.valid()) return;
    bool closed=false;
    {
        std::lock_guard<std::mutex> lock(gate);
        closed=speaking.person!=talkView.subject;
    }
    if(closed){releaseTalkHold();return;}
    const auto now=GetTickCount64();
    if(speaking.generation==generation && state.duty && now<speaking.nextCheck) return;
    speaking.nextCheck=now+250;
    if(stillTalking(me,state,generation)) {
        // Use a short, expiring task only on ambient pedestrians. Seated
        // drivers, scene actors and prisoners keep their existing tasks.
        if(speaking.role==TalkRole::Pedestrian && now>=speaking.nextPause) {
            if(!speaking.nextPause && vh::runtime.exists(0xEEACAC53A52DC2BFull)) {
                TASK_TURN_PED_TO_FACE_ENTITY(speaking.person,me,650,0.f,0.f,0.f);
                speaking.nextPause=now+650;
            } else if(vh::runtime.exists(0x126CE6A66E641EC1ull)) {
                vh::invoke<void>(0x126CE6A66E641EC1ull,speaking.person,1800);
                speaking.nextPause=now+1200;
            }
        }
        return;
    }
    {
        std::lock_guard<std::mutex> lock(gate);
        if(talkView.subject==speaking.person) {resetTalkLocked();talkView.line=L"Conversation ended. The person is no longer available.";}
    }
    if(speaking.quietAmbient)fleetSample("Dialogue / pedestrian no longer available / releasing conversation");
    releaseTalkHold();
}
// The EMS field prompt's person may still be talked to with H: an ordinary, conscious
// pedestrian on foot who would answer a normal conversation. Script fiber only.
bool talkableCasualty(Ped me,const FieldHint& hint,const Dispatch& state,unsigned generation){
    return hint.action==Action::RequestEMS && hint.ped.valid() && IS_PED_ON_FOOT(hint.ped) &&
        ordinarySpeaker(hint.ped) && willingToTalk(me,hint.ped,state,generation);
}
bool serviceDispatched(Action action,const std::wstring& reply);
void noteServiceDispatch(Action action,unsigned requestShift,const std::wstring& reply);
// The pinned EMS request. Only the offline test build may substitute it, at compile time.
#ifndef FFR_WELFARE_EMS_REQUEST
#define FFR_WELFARE_EMS_REQUEST(me,generation,ready,pinned) responders.request(Action::RequestEMS,me,generation,ready,pinned)
#endif
// The officer's explicit choice after the hurt person agreed. Runs on the script fiber with
// gate released; responders.request revalidates the same pinned person, range and medical call.
std::wstring welfareEMS(const Request& request,Ped me,unsigned epoch,bool (*appearanceReady)(Vehicle)){
    const Ped who=speaking.person;
    std::wstring line;
    bool sent=false,retry=false;
    if(speaking.role!=TalkRole::Pedestrian || speaking.welfare!=WelfareState::Hurt)
        line=L"EMS not requested. This person isn't waiting for EMS.";
    else if(responders.treating(who))line=L"EMS not requested. A paramedic is already with this person.";
    else if(!responders.needsCare(who))line=L"EMS not requested. This person no longer needs treatment.";
    else {
        const std::wstring reply=FFR_WELFARE_EMS_REQUEST(me,request.shift,appearanceReady,who);
        sent=serviceDispatched(Action::RequestEMS,reply);
        noteServiceDispatch(Action::RequestEMS,request.shift,reply); // Once, like a normal EMS request.
        line=sent?reply:L"EMS not requested. "+reply;
        retry=!sent; // Dispatch refusals (no road, staging) may clear; healed or treated never offer again.
    }
    fleetSample(sent?"Dialogue / welfare EMS requested / conversation hold released":"Dialogue / welfare EMS not requested");
    // Hand the person to EMS: no further turn or stand tasks, ambient events restored.
    if(sent)releaseTalkHold();
    std::lock_guard<std::mutex> lock(gate);
    if(talkView.epoch!=epoch)return {};
    talkView.epoch=nextTalkEpoch(epoch);
    talkView.line=line;
    // A dispatch leaves only End conversation; only a dispatch refusal keeps the option.
    talkView.options=sent?std::vector<Entry>{}:talkTopics(speaking,Topic::WelfareEMS);
    auto& opts=talkView.options;
    if(!retry)opts.erase(std::remove_if(opts.begin(),opts.end(),
        [](const Entry& e){return e.key==unsigned(Topic::WelfareRequestEMS);}),opts.end());
    return {};
}
std::wstring talkAction(const Request& request,Ped me,bool (*appearanceReady)(Vehicle)) {
    const auto epoch=unsigned(request.key>>32),choice=unsigned(request.key);
    Dispatch state;
    {
        std::lock_guard<std::mutex> lock(gate);
        if(talkView.epoch!=epoch || !desired.duty || shift!=request.shift) return {};
        state=desired;
        if(request.action==Action::TalkChoice &&
           (!speaking.person.valid() || request.target!=speaking.person || request.target!=talkView.subject ||
            std::none_of(talkView.options.begin(),talkView.options.end(),[&](const Entry& item){return item.key==choice;}))) return {};
    }
    if(request.action==Action::Talk) {
        if(speaking.person.valid())releaseTalkHold();
        const bool trafficOnly=choice==1;
        Ped who=talkTarget(me,request.target,state,request.shift,trafficOnly);
        if(!willingToTalk(me,who,state,request.shift) || (trafficOnly && !trafficParticipant(who,me))) {
            const wchar_t* reason=trafficOnly?L"Approach the stopped driver or a passenger at their window.":L"Approach a person on foot and face them. Aim to choose someone in a crowd.";
            std::lock_guard<std::mutex> lock(gate);
            if(talkView.epoch==epoch) talkView.line=reason;
            return {};
        }
        TalkSession next;
        next.person=who; next.generation=request.shift;
        next.variant=unsigned((who.a^(who.a>>32)^who.b^(who.b>>32))%2);
        next.banana=dialogueBanana && clerkAssignment==state.assignment && clerkShift==request.shift;
        if(medicalTalkTarget(state,request.shift,who)) next.role=TalkRole::Patient;
        else if(state.accepted && isShopRobbery(state.incident) && who==dialogueClerk) next.role=TalkRole::Clerk;
        else if(state.accepted && who==contact) next.role=TalkRole::Witness;
        else if((who==suspect && stage!=Custody::None) || frozenSubject(who) || waitingFor(who)) next.role=TalkRole::Detained;
        else if(state.accepted && isShopRobbery(state.incident) && surrenderedShopSubject(who)) next.role=TalkRole::StoreSuspect;
        else if(trafficParticipant(who,me)) {
            next.role=who==trafficStop.driver?TalkRole::Driver:TalkRole::Passenger;
            next.stoppedCar=trafficStop.vehicle;
            // Occupants agree about the trip, but each has their own recollection.
            next.marinaTrip=((next.stoppedCar.a^next.stoppedCar.b)&1u)!=0;
        }
        if(next.role==TalkRole::Clerk || next.role==TalkRole::Witness || next.role==TalkRole::StoreSuspect || next.role==TalkRole::Patient) {
            next.call=state.incident;next.assignment=state.assignment;
            // This count excludes the getaway driver waiting outside.
            next.insideCrew=PriorityScene::atMarket({state.point.x,state.point.y,0,0})?std::clamp(state.actorCount,1u,3u):2u;
        }
        if(next.role==TalkRole::Pedestrian && !ordinarySpeaker(who)) {
            std::lock_guard<std::mutex> lock(gate);
            if(talkView.epoch==epoch) talkView.line=L"This person is occupied. Try a different contact.";
            return {};
        }
        if(next.role==TalkRole::Pedestrian){
            // Actual conditions around this person: injury, then police activity close by.
            if(responders.needsCare(who))next.welfare=WelfareState::Hurt;
            else if(trafficStop.driver.valid() && trafficStop.driver!=who && exists(trafficStop.vehicle) && closeTo(who,trafficStop.vehicle,30.f)){
                next.welfare=WelfareState::Shaken;next.cause=WelfareCause::TrafficStop;
            }else if(stage!=Custody::None && suspect.valid() && suspect!=who && exists(suspect) && closeTo(who,suspect,30.f)){
                next.welfare=WelfareState::Shaken;next.cause=WelfareCause::Arrest;
            }
        }
        constexpr uint64_t isMale=0x8B7745B99260A055ull;
        const int voiceGroup=vh::runtime.exists(isMale)?(vh::invoke<bool>(isMale,who)?1:2):0;
        {
            std::lock_guard<std::mutex> lock(gate);
            if(talkView.epoch!=epoch || !desired.duty || shift!=request.shift) return {};
            speaking=std::move(next);
            talkView.epoch=nextTalkEpoch(epoch); talkView.subject=who;
            talkView.heading=speakerName(speaking.role);talkView.options=talkTopics(speaking,Topic::Main);
            talkView.voiceGroup=voiceGroup;
            talkView.line=L"Choose a question.";
        }
        // Use the same scoped event block as roadside interviews before
        // the next tick's turn task. No task clearing or relationship edits.
        if(speaking.role==TalkRole::Pedestrian && vh::runtime.exists(blockAmbientEvents)){
            passengerEvents(who,true);
            speaking.quietAmbient=true;
            fleetSample("Dialogue / pedestrian conversation / ambient events paused");
        }
        return {};
    }
    if(!stillTalking(me,state,request.shift)) {
        speaking.nextCheck=0; monitorTalk(me,state,request.shift,dialogueClerk,dialogueSurrenderMask,dialogueBanana);return {};
    }
    const auto topic=Topic(choice);
    if(topic==Topic::WelfareRequestEMS)return welfareEMS(request,me,epoch,appearanceReady);
    std::lock_guard<std::mutex> lock(gate);
    if(talkView.epoch!=epoch || !desired.duty || shift!=request.shift) return {};
    talkView.options=talkTopics(speaking,topic);talkView.epoch=nextTalkEpoch(epoch);
    if(topic==Topic::Main) {talkView.line=L"Choose a question.";return {};}
    talkView.line=talkReply(speaking,topic);talkSpeech=talkView.line;
    if(topic==Topic::Statement && speaking.role==TalkRole::Witness && desired.accepted && desired.onScene &&
       speaking.assignment==desired.assignment && speaking.call==desired.incident) {
        const auto call=townStopById(speaking.call);
        const auto key=std::make_pair(shift,desired.assignment);
        if(call && call->interview && lastStatement!=key) {
            talkStatement=TalkStatement{shift,desired.assignment,desired.incident};
            lastStatement=key;
        }
    }
    return {};
}
