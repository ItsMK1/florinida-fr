namespace terminal { static void requestLicense(Ped pinned); }
namespace conversationMenu {
static patrol::Conversation view;
static std::vector<Choice> rows;
static bool trafficOnly=false;
static Ped originalTarget{};
// The card and follow-up conversation stay on the same person and question.
static constexpr unsigned dispatchID=UINT_MAX-1;
static ULONGLONG idDue=0;
static std::wstring idReadout;
static void refresh() {
    auto next=patrol::conversation();
    if(next.epoch==view.epoch && next.subject==view.subject && next.line==view.line && !rows.empty()) return;
    idDue=0;
    idReadout.clear();
    view=std::move(next);
    rows.clear();
    for(const auto& option:view.options)
        rows.push_back({option.label.c_str(),{},"",Tool::DialogueChoice,0,(uint64_t(view.epoch)<<32)|option.key});
    if(!view.subject.valid())
        rows.push_back({L"Try speaking again",{},"",Tool::DialogueChoice,0,(uint64_t(view.epoch)<<32)|UINT_MAX});
    // A live subject with no questions is a closing page (the EMS handoff): result and End only.
    else if(!view.options.empty())rows.push_back({L"Run ID by radio",{},"",Tool::DialogueChoice,0,(uint64_t(view.epoch)<<32)|dispatchID});
    rows.push_back({L"End conversation",{},"",Tool::DialogueChoice});
}
static const std::vector<Choice>& choices(){refresh();return rows;}
static const wchar_t* heading(){refresh();return view.subject.valid()?view.heading.c_str():L"Conversation";}
static const wchar_t* detail(){
    refresh();
    if(idDue && GetTickCount64()>=idDue){idDue=0;idReadout=L"No ID returned. Check your distance and try again.";}
    if(!idReadout.empty())return idReadout.c_str();
    return view.line.empty()?L"Making contact...":view.line.c_str();
}
static bool acceptID(Ped who) {
    refresh();
    return view.subject==who && GetTickCount64()<idDue;
}
static void open(bool traffic,Ped target={}) {
    trafficOnly=traffic; originalTarget=target;
    patrol::endConversation();
    refresh();
    patrol::send(patrol::Action::Talk,(uint64_t(view.epoch)<<32)|(traffic?1:0),target);
}
static void leave(){patrol::endConversation();}
static bool select(uint64_t key) {
    if(!key) {leave();return false;}
    refresh();
    if(unsigned(key>>32)!=view.epoch) return true;
    if(unsigned(key)==UINT_MAX) {open(trafficOnly,originalTarget);return true;}
    if(unsigned(key)==dispatchID) {
        const auto now=GetTickCount64();
        if(view.subject.valid() && now>=idDue){
            idDue=now+5000;
            idReadout=L"Dispatch is checking the ID.";
            terminal::requestLicense(view.subject);
        }
        return true;
    }
    patrol::send(patrol::Action::TalkChoice,key,view.subject);
    return true;
}
static bool back() {
    refresh();
    for(const auto& row:view.options) if(row.key==1) { // Topic::Main, present on follow-up pages
        patrol::send(patrol::Action::TalkChoice,(uint64_t(view.epoch)<<32)|row.key,view.subject);
        return true;
    }
    return false;
}
}
