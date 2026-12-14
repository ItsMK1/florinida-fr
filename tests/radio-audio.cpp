#define NOMINMAX
#include "../patrol-audio.hpp"
#include <cstdio>
#include <stdexcept>

static void require(bool pass,const char* message) {
    if(!pass) throw std::runtime_error(message);
}

static unsigned read(const std::vector<unsigned char>& wav,size_t at,unsigned bytes) {
    unsigned result=0;
    for(unsigned i=0;i<bytes;++i) result|=unsigned(wav.at(at+i))<<(8*i);
    return result;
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
        require(patrolAudio::phoneticPlate(L"fg4 15Q")==L"Frank, George, four, one, five, Queen","plate alphabet");
        require(patrolAudio::phoneticPlate(L"0-X09")==L"zero, X-ray, zero, nine","plate digits");
        require(patrolAudio::phoneticPlate(L"X?").empty(),"partial plate read");
        const auto ems=patrolAudio::acknowledgement(L"EMS dispatched. Follow the unit marker.");
        require(ems && !patrolAudio::acknowledgement(L"EMS already assigned.") &&
            !patrolAudio::acknowledgement(L"EMS departed with both paramedics aboard."),"EMS acknowledgment");
        const int16_t samples[]={-30000,30000,-20000,20000};
        const auto silent=patrolAudio::radioWave(samples,4,0,true);
        require(std::all_of(silent.begin()+44,silent.end(),[](auto x){return x==0;}),"radio mute");
        const auto dry=patrolAudio::radioWave(samples,4,100,false);
        require(std::all_of(dry.begin()+44,dry.begin()+44+3200,[](auto x){return x==0;}),"tone disabled");
        if(argc==2 && !strcmp(argv[1],"--preview")){
            require(SUCCEEDED(CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED)),"COM startup");
            patrolAudio::DispatchRenderer renderer;
            require(renderer.start(),"Windows voice");
            const auto plate=L"Copy, stand by for plate check. "+patrolAudio::phoneticPlate(L"FG415Q")+L". Plate comes back clear. Registration and insurance are valid. No warrants on the registered owner.";
            for(const auto line:{plate.c_str(),ems}){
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
