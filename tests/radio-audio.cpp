#define NOMINMAX
#include "../patrol-audio.hpp"
#include "../patrol/cuff-audio.hpp"
#include <cstdio>
#include <fstream>
#include <stdexcept>
#include <string_view>

static void require(bool pass,const char* message) {
    if(!pass) throw std::runtime_error(message);
}

static unsigned read(const std::vector<unsigned char>& wav,size_t at,unsigned bytes) {
    unsigned result=0;
    for(unsigned i=0;i<bytes;++i) result|=unsigned(wav.at(at+i))<<(8*i);
    return result;
}

static void checkBank() {
    using namespace patrolAudio;
    const auto module=LoadLibraryExW(L"out\\Florinida FR.dll",nullptr,LOAD_LIBRARY_AS_DATAFILE|LOAD_LIBRARY_AS_IMAGE_RESOURCE);
    DispatchBank bank;
    std::vector<unsigned char> wav;
    require(module && bank.open(module),"voice resource missing or invalid");
    if(GetFileAttributesW(L"tests\\dialogue-coverage.txt")!=INVALID_FILE_ATTRIBUTES) {
        std::ifstream lines("tests/dialogue-coverage.txt");
        std::string line;
        unsigned count=0;
        while(std::getline(lines,line)) {
            const std::wstring reply(line.begin(),line.end());
            std::vector<unsigned char> variants[4];
            for(int i=0;i<4;++i) {
                const unsigned seed=i>=2?1u:0u;
                auto& out=variants[i];
                require(bank.civilianReply(reply,1+i%2,seed,70,out),"missing civilian reply");
                require(read(out,24,4)==16000 && read(out,40,4)==out.size()-44 && out.size()>8000,"bad civilian PCM");
                require(bank.civilianReply(reply,1+i%2,seed,70,wav) && wav==out,"inconsistent voice");
                for(int j=0;j<i;++j)require(out!=variants[j],"duplicate civilian voice");
            }
            ++count;
        }
        require(count>=155 && !bank.civilianReply(L"Unrecorded test line",1,0,70,wav) &&
                !bank.civilianReply(L"A lawyer, please. I'll wait.",2,1,0,wav),"civilian coverage, fallback or mute");
        printf("Rendered %u civilian answers with four distinct voices each.\n",count);
    }
    const auto lockEffect=patrolAudio::cuffSamples(module,false,100);
    const auto releaseEffect=patrolAudio::cuffSamples(module,true,100);
    const std::vector<short> silenceEffect(10400);
    require(lockEffect.size()==10400 && releaseEffect.size()==10400 &&
        lockEffect!=releaseEffect && lockEffect!=silenceEffect && releaseEffect!=silenceEffect &&
        patrolAudio::cuffSamples(module,false,0).empty(),"missing or silent cuff recording");
    auto render=[&](const Script& script,const char* name=nullptr) {
        require(bank.render(script,70,true,wav),"incomplete voice bank");
        require(wav.size()>8000 && read(wav,40,4)==wav.size()-44 && read(wav,24,4)==16000,"invalid dispatch WAV");
        if(name) {
            FILE* file=nullptr;
            require(!fopen_s(&file,name,"wb"),"open dispatcher preview");
            require(fwrite(wav.data(),1,wav.size(),file)==wav.size(),"write dispatcher preview");
            fclose(file);
        }
    };
    for(const auto& sign:callsigns) {
        auto check=[&](DispatchLine line){
            const auto file=std::string("out/patrol-test/")+sign.id+"-"+line.key+".wav";
            require(line.text(sign.spoken).find(sign.spoken)!=std::wstring::npos,"missing spoken unit");
            render(line.script(sign),file.c_str());
        };
        for(auto line:{welcome,pursuit,custody,clearCall,signOff})check(line);
        for(const auto& call:keyLentoCalls)if(call.incident!=Incident::Report)check(accepted(call.incident));
        // Test 13. The 15 service replies must all exist in the embedded bank.
        for(auto line:{backupResponse,airResponse,emsResponse,fireResponse,transportResponse,roadblockResponse})check(line);
        // 0.6.0: on-scene and traffic-stop acknowledgements.
        for(auto line:{onScene,onTrafficStop})check(line);
        // 0.6.0 Test 15: alternate wording and the status check.
        for(auto line:{onSceneAlt,onTrafficStopAlt,clearCallAlt,custodyAlt,statusCheck,statusConfirmed,statusNoAnswer})check(line);
    }
    for(const auto& line:chatter)render(chatterScript(line));
    // The repository root ships the table; an older private layout kept it one level up.
    const wchar_t* streets=GetFileAttributesW(L"Florinida FR-streets.ini")!=INVALID_FILE_ATTRIBUTES?L".\\Florinida FR-streets.ini":
        GetFileAttributesW(L"..\\Florinida FR-streets.ini")!=INVALID_FILE_ATTRIBUTES?L"..\\Florinida FR-streets.ini":nullptr;
    if(streets){
        wchar_t ids[32768]{};
        require(GetPrivateProfileStringW(L"Streets",nullptr,L"",ids,32768,streets)>0,"street table");
        unsigned roads=0;
        for(auto id=ids;*id;id+=wcslen(id)+1){
            char road[32]{};
            sprintf_s(road,"intel-st-%ls",id);
            render(Script{{{"intel-move",75},{"intel-n",75},{road}}},!wcscmp(id,L"72576a04")?"out/patrol-test/laguna.wav":nullptr);
            ++roads;
        }
        printf("Rendered %u street updates.\n",roads);
        // 0.7.0: every road-id alias must land on a recorded [Streets] label.
        wchar_t aliases[32768]{};
        unsigned linked=0;
        if(GetPrivateProfileStringW(L"RoadIds",nullptr,L"",aliases,32768,streets)>0)
            for(auto id=aliases;*id;id+=wcslen(id)+1){
                wchar_t label[16]{},name[96]{};
                require(GetPrivateProfileStringW(L"RoadIds",id,L"",label,16,streets)==8 &&
                        GetPrivateProfileStringW(L"Streets",label,L"",name,96,streets)>0,"road id alias without a street label");
                ++linked;
            }
        printf("Linked %u road ids to street labels.\n",linked);
    }
    for(const char* key:{"intel-brief","intel-bolo","intel-plate","intel-hit","intel-lost","intel-move","intel-hold","intel-vehicle","intel-n","intel-e","intel-s","intel-w","intel-gas","intel-store","intel-marina","intel-home","intel-station","intel-town","intel-unknown","backup-unavailable","unit-alpha","unit-arrival","intel-Black","intel-Gray","intel-Silver","intel-White","intel-Red","intel-Blue","intel-Navy","intel-Green","intel-Yellow","intel-Orange","intel-Brown","intel-Tan","intel-Purple","intel-Pink","intel-Teal"})
        render(Script{{{key}}});
    render(Script{{{"unit-alpha",75},{"letter-1",75},{"unit-arrival"}}},"out/patrol-test/arrival.wav");
    render(Script{{{"intel-move",75},{"intel-n",75},{"intel-gas",75},{"intel-Black"}}},"out/patrol-test/update.wav");
    puts("All three callsigns rendered welcome, five acceptances, pursuit, custody, Code 4, sign-off, five service replies, on scene, traffic stop, four alternates and three status lines; eight chatter lines rendered.");
    // Calls added since 0.8.2 have one line for every place, without a near-street clip.
    const auto laterCall=[](const TownCall& c){return c.incident>=Incident::Fight || isHitAndRun(c.id) || isOfficerDown(c.id) || isFloridaMan(c.id) || isPursuitAssist(c.id) || isCarjacking(c.id);};
    unsigned active=0;
    for(auto call:keyLentoCalls) {
        if(call.incident==Incident::Report || laterCall(call))continue; // the newer calls have no recorded line
        ++active;
        for(auto site:{L"Arrow Gas / Route 1",L"Key Lento"}) {
            call.location=site;
            if(call.incident==Incident::Pursuit) {
                for(unsigned i=0;i<stolen::cars.size();++i) {
                    call.carIndex=i;
                    render(callScript(call),i==0?"out/patrol-test/stolen.wav":nullptr);
                }
            } else render(callScript(call),call.incident==Incident::StoreAlarm?"out/patrol-test/store.wav":nullptr);
        }
    }
    require(active==5,"check coverage for new call types");
    // 0.8.2: the newer calls, and every call type in every area and at every shop outside Key Lento.
    unsigned awayOffers=0;
    for(auto call:keyLentoCalls) {
        if(call.incident==Incident::Report)continue;
        if(laterCall(call)){call.location=L"Key Lento";render(callScript(call));}
        if(call.incident==Incident::Medical)continue;
        if(call.incident==Incident::StoreAlarm)
            for(const auto& shop:dispatchSites::stateShops){call.destination=shop.site.point;call.location=shop.name;render(callScript(call));++awayOffers;}
        else for(const auto& road:dispatchSites::stateRoads){
            call.destination=road.site.point;call.location=dispatchSites::stateAreas[road.area];
            render(callScript(call),awayOffers==0?"out/patrol-test/away.wav":nullptr);++awayOffers;
        }
    }
    printf("Rendered %u offers outside Key Lento.\n",awayOffers);
    // 0.7.0: offers at every surveyed point end with the near-street clip; the gas site names its own road.
    unsigned nearOffers=0;
    for(auto call:keyLentoCalls) {
        if(call.incident==Incident::Report || laterCall(call))continue; // the newer calls have no recorded line
        call.location=L"Key Lento";
        for(const auto& site:dispatchSites::sites) {
            call.destination=site.point;
            const auto script=callScript(call);
            const auto* street=dispatchSites::offerStreet(call);
            require(street && script.back().back().key==street->key,"offer near-street clip");
            render(script,call.incident==Incident::Medical && &site==&dispatchSites::sites[13]?"out/patrol-test/near.wav":nullptr);
            ++nearOffers;
        }
        call.location=L"Arrow Gas / Route 1";call.destination=dispatchSites::sites.front().point;
        require(callScript(call).back().back().key.rfind("near-",0)!=0,"gas offer names Route 1 once");
    }
    for(auto call:keyLentoCalls)
        if(call.incident==Incident::Medical || call.incident==Incident::StoreAlarm)
            require(dispatchSites::offerStreet(call) && callScript(call).back().back().key==dispatchSites::offerStreet(call)->key,"surveyed scene street");
    printf("Rendered %u offers with surveyed near streets.\n",nearOffers);
    for(auto first:{L"Alex",L"Robin",L"Marisol",L"Casey",L"Drew",L"Jordan",L"Riley",L"Quinn",
                    L"Reese",L"Taylor",L"Avery",L"Jamie",L"Morgan",L"Sam",L"Noel",L"Blair"})
        for(auto last:{L"Mercer",L"Alvarez",L"Brooks",L"Vega",L"Navarro",L"Banks",L"Cruz",L"Delaney",
                       L"Reed",L"Ward",L"Tran",L"Velez",L"Park",L"Price",L"Rivera",L"Cole"})
            render(licenseScript(first,last,true,L"0"));
    render(licenseScript(L"Jamie",L"Brooks",false,L""));
    for(int n=0;n<=12;++n)render(licenseScript(L"Jamie",L"Brooks",true,std::to_wstring(n)),n==1?"out/patrol-test/id.wav":nullptr);
    require(licenseScript(L"Jamie",L"Brooks",true,L"13").empty(),"wrong warrant count");
    for(unsigned mask=0;mask<64;++mask) {
        for(auto status:{LicenseState::Valid,LicenseState::Unknown,LicenseState::Expired}) {
            PlateStatus flags{bool(mask&1),bool(mask&2),bool(mask&4),bool(mask&8),bool(mask&16),bool(mask&32),status};
            auto script=plateScript(L"fg-415 q",flags);
            const bool clean=mask==24 && status==LicenseState::Valid;
            require((script.at(1).back().key=="fullClear")==clean,"incorrect clear plate return");
            render(script,clean?"out/patrol-test/plate.wav":nullptr);
        }
    }
    for(auto plate:{L"ABCDEFGHIJKLM",L"NOPQRSTUVWXYZ",L"0123456789"})render(plateScript(plate,{}));
    require(plateScript(L"A?",{}).empty(),"unsupported characters");
    const Script ems{{{"ems"}}};
    render(ems,"out/patrol-test/ems.wav");
    const auto length=wav.size();
    require(bank.render(ems,70,false,wav) && wav.size()<length,"transmission effects toggle");
    require(!bank.render(ems,0,true,wav) && !bank.render({{{"missing"}}},70,true,wav),"mute or fallback failed");
    require(!bank.load(reinterpret_cast<const unsigned char*>("FFRVOX01x"),9) && !bank.render(ems,70,true,wav),"truncated bank");
    FreeLibrary(module);
    puts("Embedded dispatcher passed for 5 calls, 16 cars, 256 IDs, 192 plate states, 36 symbols, warrants, EMS and fallback.");
}

int main(int argc,char** argv) {
    try {
        const auto full=patrolAudio::dispatchTone(100);
        const auto half=patrolAudio::dispatchTone(50);
        const auto mute=patrolAudio::dispatchTone(0);
        require(full.size()>=44 && !memcmp(full.data(),"RIFF",4) && !memcmp(full.data()+8,"WAVEfmt ",8) &&
                !memcmp(full.data()+36,"data",4),"invalid WAV chunk identifiers");
        require(read(full,4,4)==full.size()-8 && read(full,16,4)==16 && read(full,40,4)==full.size()-44,"invalid WAV chunk lengths");
        const auto rate=read(full,24,4);
        require(read(full,20,2)==1 && read(full,22,2)==1 && rate==16000 && read(full,28,4)==rate*2 &&
                read(full,32,2)==2 && read(full,34,2)==16,"invalid PCM format");
        const unsigned count=read(full,40,4)/2;
        require(count==rate*36/100 && full==patrolAudio::dispatchTone(999),"duration or volume clamp");
        auto sample=[](const auto& wav,unsigned i) {
            const int raw=int(read(wav,44+2*i,2));
            return raw<32768?raw:raw-65536;
        };
        unsigned cycles[2]{};
        int peak=0,previous=0;
        for(unsigned i=0;i<count;++i) {
            const auto value=sample(full,i);
            peak=std::max(peak,std::abs(value));
            require(std::abs(value-2*sample(half,i))<=1 && sample(mute,i)==0,"PCM volume tracking");
            const bool first=i<rate*12/100,second=i>=rate*17/100 && i<rate*34/100;
            if(!first && !second) require(value==0,"tone leaked into silence");
            if(value>0 && previous<=0) ++cycles[second?1:0];
            previous=value;
        }
        require(peak>=11990 && peak<=12000 && cycles[0]>=90 && cycles[0]<=91 &&
                cycles[1]>=171 && cycles[1]<=173,"dispatch pitches or peak changed");
        patrolAudio::Radio radio;
        require(radio.start(0,true,true,true),"silent radio failed to start");
        radio.offer(L"Dispatch");radio.tick();radio.dialogue(L"Received");radio.silence();radio.stop();
        // Talking to someone keeps the dispatch messages that are still waiting. Leaving drops nothing either.
        require(radio.start(1,false,true,true),"quiet radio failed to start");
        radio.offer(L"One");radio.offer(L"Two");radio.dialogue(L"Hello");radio.endTalk();
        require(!radio.idle(),"conversation dropped dispatch");radio.silence();require(radio.idle(),"silence kept dispatch");radio.stop();
        require(patrolAudio::phoneticPlate(L"fg4 15Q")==L"Frank, George, four, one, five, Queen","plate alphabet");
        require(patrolAudio::phoneticPlate(L"0-X09")==L"zero, X-ray, zero, nine","plate digits");
        require(patrolAudio::phoneticPlate(L"X?").empty(),"partial plate read");
        // Test 13 service replies. Exact text, and one bank key per unit and service.
        {
            using patrolAudio::DispatchLine;
            const struct {DispatchLine line;const char* key;const wchar_t* text;} services[]{
                {patrolAudio::backupResponse,"backup",L"Copy, 17B3. One patrol unit en route."},
                {patrolAudio::airResponse,"air",L"Copy, 17B3. Air support is en route."},
                {patrolAudio::emsResponse,"ems",L"Copy, 17B3. E M S is en route."},
                {patrolAudio::fireResponse,"fire",L"Copy, 17B3. Fire crew en route."},
                {patrolAudio::transportResponse,"transport",L"Copy, 17B3. Prisoner transport is en route."},
                {patrolAudio::onScene,"scene",L"Copy, 17B3. Showing you on scene."},
                {patrolAudio::onTrafficStop,"traffic",L"Copy, 17B3. Showing you on a traffic stop."},
                {patrolAudio::roadblockResponse,"roadblock",L"Copy, 17B3, roadblock requested. Units are setting up ahead."}};
            unsigned keys=0;
            for(const auto& service:services){
                require(!strcmp(service.line.key,service.key) && service.line.text(L"17B3")==service.text,"service reply text");
                for(const auto& sign:patrolAudio::callsigns){
                    const auto script=service.line.script(sign);
                    require(script.size()==1 && script[0].size()==1 && !script[0][0].pauseMs &&
                            script[0][0].key==std::string(sign.id)+"-"+service.key,"service reply key");
                    require(service.line.text(sign.spoken).find(sign.spoken)!=std::wstring::npos,"service spoken unit");
                    ++keys;
                }
            }
            require(keys==24,"service reply coverage");
            require(patrolAudio::roadblockResponse.text(patrolAudio::callsigns[1].spoken)==
                    std::wstring(L"Copy, ")+patrolAudio::callsigns[1].spoken+L", roadblock requested. Units are setting up ahead.",
                    "roadblock spoken text");
            require(patrolAudio::transportResponse.text(patrolAudio::callsigns[2].spoken)==
                    L"Copy, Seventeen Sierra One. Prisoner transport is en route.","transport spoken text");
            require(strcmp(patrolAudio::transportResponse.key,patrolAudio::custody.key)!=0,"custody reply stays separate");
            // 0.6.0 Test 15 keys and exact text.
            const struct {DispatchLine line;const char* key;const wchar_t* text;} extras[]{
                {patrolAudio::onSceneAlt,"scene-alt",L"17B3, copy. Noted on scene."},
                {patrolAudio::onTrafficStopAlt,"traffic-alt",L"17B3, ten-four. Traffic stop noted."},
                {patrolAudio::clearCallAlt,"clear-alt",L"Ten-four, 17B3. Code four. Back in service."},
                {patrolAudio::custodyAlt,"custody-alt",L"17B3, ten-four. Noted, one in custody."},
                {patrolAudio::statusCheck,"status",L"17B3, dispatch. Status check. Are you code four?"},
                {patrolAudio::statusConfirmed,"status-ok",L"Copy, 17B3. Code four noted."},
                {patrolAudio::statusNoAnswer,"status-help",L"All units, 17B3 is not answering a status check. Requesting patrol backup."}};
            for(const auto& extra:extras){
                require(!strcmp(extra.line.key,extra.key) && extra.line.text(L"17B3")==extra.text,"0.6.0 reply text");
                for(const auto& sign:patrolAudio::callsigns)
                    require(extra.line.script(sign)[0][0].key==std::string(sign.id)+"-"+extra.key,"0.6.0 reply key");
            }
            require(std::size(patrolAudio::chatter)==8,"chatter count");
            for(size_t i=0;i<std::size(patrolAudio::chatter);++i){
                const auto& line=patrolAudio::chatter[i];
                require(line.key==std::string("chatter-")+std::to_string(i+1) &&
                        patrolAudio::chatterScript(line)[0][0].key==line.key,"chatter key");
                for(const auto& sign:patrolAudio::callsigns)
                    require(std::wstring_view(line.text).find(sign.spoken)==std::wstring_view::npos,"chatter names the player");
            }
        }
        {
            // Priority tone: three rising beeps, volume tracking, mute and clamp.
            const auto loud=patrolAudio::priorityTone(100),quiet=patrolAudio::priorityTone(0);
            const unsigned priorityRate=16000,step=priorityRate*16/100;
            require(read(loud,40,4)==step*3*2 && read(loud,4,4)==loud.size()-8 && loud==patrolAudio::priorityTone(999),"priority tone format");
            require(std::all_of(quiet.begin()+44,quiet.end(),[](auto x){return x==0;}),"priority tone mute");
            unsigned rises[3]{};
            int previousSample=0;
            for(unsigned i=0;i<step*3;++i){
                const int raw=int(read(loud,44+2*i,2)),value=raw<32768?raw:raw-65536;
                if(value>0 && previousSample<=0) ++rises[i/step];
                previousSample=value;
            }
            require(rises[0]<rises[1] && rises[1]<rises[2] && rises[0]>=95 && rises[2]<=174,"priority tone pitches");
            // Dispatch volume is separate from the civilian level and silences only dispatch.
            patrolAudio::Radio volumeRadio;
            require(volumeRadio.start(0,true,false,true,40) && volumeRadio.dispatchVolume()==40,"dispatch volume start");
            volumeRadio.setDispatchVolume(250);require(volumeRadio.dispatchVolume()==100,"dispatch volume clamp");
            volumeRadio.setDispatchVolume(0);
            volumeRadio.offer(L"Dispatch",false);
            require(volumeRadio.dispatchVolume()==0 && volumeRadio.idle() && !volumeRadio.hasReplay() && !volumeRadio.replay(),"dispatch mute and replay");
            volumeRadio.dialogue(L"Civilian");volumeRadio.stop();
        }
        const auto ems=patrolAudio::emsResponse.text(patrolAudio::callsigns[0].spoken);
        const int16_t samples[]={-30000,30000,-20000,20000};
        const auto silent=patrolAudio::radioWave(samples,4,0,true);
        require(std::all_of(silent.begin()+44,silent.end(),[](auto x){return x==0;}),"radio mute");
        const auto dry=patrolAudio::radioWave(samples,4,100,false);
        require(std::all_of(dry.begin()+44,dry.begin()+44+3200,[](auto x){return x==0;}),"tone disabled");
        if(argc==2 && !strcmp(argv[1],"--bank"))checkBank();
        if(argc==2 && !strcmp(argv[1],"--preview")){
            require(SUCCEEDED(CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED)),"COM startup");
            {
                patrolAudio::CivilianVoices civilians;
                civilians.load();
                for(int group:{1,2}){
                    const auto tokenCount=civilians.groups[group].size();
                    for(unsigned seed=0;seed<tokenCount;++seed){
                        require(civilians.select(group,seed),"could not select installed voice");
                        Microsoft::WRL::ComPtr<ISpObjectToken> actual;
                        require(SUCCEEDED(civilians.speaker->GetVoice(&actual)),"active voice");
                        BOOL matches=FALSE;
                        require(SUCCEEDED(actual->MatchesAttributes(group==1?L"Gender=Male":L"Gender=Female",&matches)) && matches,"wrong voice group");
                    }
                    printf("Checked %zu civilian voice tokens for group %d.\n",tokenCount,group);
                }
            }
            patrolAudio::DispatchRenderer renderer;
            require(renderer.start(),"Windows voice");
            const auto plate=L"Copy, stand by for plate check. "+patrolAudio::phoneticPlate(L"FG415Q")+L". Plate comes back clear. Registration and insurance are valid. No warrants on the registered owner.";
            for(const auto line:{plate.c_str(),ems.c_str()}){
                require(renderer.begin(line),"speech startup");
                auto until=GetTickCount64()+12000;
                std::vector<unsigned char> wav;
                while(!renderer.finish(wav,70,true)){
                    require(GetTickCount64()<until,"speech timeout");
                    Sleep(10);
                }
                require(wav.size()>16000 && read(wav,40,4)==wav.size()-44,"empty speech");
                FILE* f=nullptr;
                require(!fopen_s(&f,line==plate.c_str()?"out/plate-preview.wav":"out/ems-preview.wav","wb"),"open preview");
                require(fwrite(wav.data(),1,wav.size(),f)==wav.size(),"write preview");
                fclose(f);
            }
            renderer.stop();CoUninitialize();
        }
        puts("Dispatch WAV format, tone timing and frequency, volume scaling, mute and silent radio lifecycle passed.");
    } catch(const std::exception& problem) {
        std::fprintf(stderr,"%s\n",problem.what());return 1;
    }
}
