// 0.8.2: the officer's body camera, an overlay on the normal view. The game's camera is never touched. Radio thread only.
static void markBodyCam(const wchar_t* what) {
    if(!bodyCam.on)return;
    bodyCam.mark=what;bodyCam.markedAt=GetTickCount64();
    char line[96];sprintf_s(line,"Body camera / marked / %ls",what);record(line);
}
static void toggleBodyCam() {
    bodyCam={!bodyCam.on};
    const bool saved=saveDispatchSetting(L"BodyCam",L"On",bodyCam.on?1u:0u,"body camera");
    cuffAudio.beep(bodyCam.on?2:1);
    const wchar_t* note=bodyCam.on?L"Body camera on. What you find is on video for the court.":L"Body camera off.";
    if(!opened)inform(note);
    else if(saved)positionNote=note;
}
static void paintBodyCam(float screenX) {
    if(!bodyCam.on || state==State::Off)return;
    const auto now=GetTickCount64();
    // The two lines and the yellow mark that this kind of camera burns into its video, sized and placed as on MK's reference
    // (a 1000 x 563 still): both lines start at the same edge, the mark is as high as the two.
    constexpr float dy=1.f/1080.f,left=679.f;
    const float right=1.f-36.f*screenX;
    auto text=[&](const std::wstring& value,float x,float y,float px,uint32_t color,int font){
        hud->text(value.c_str(),right-x*screenX,y*dy,px*dy/.06f,color,0,font);
    };
    auto burned=[&](const std::wstring& value,float y){
        for(const auto [u,v]:{std::pair{-2.f,0.f},{2.f,0.f},{0.f,-2.f},{0.f,2.f}})text(value,left+u,y+v,41,0x000000e0,3);
        text(value,left,y,41,0xffffffff,3);
    };
    if(opened)bodyCam.markedAt=now; // the handset covers this corner, so a mark waits for it to close
    else if(now-bodyCam.markedAt>=5000)bodyCam.mark=nullptr;
    const bool marked=bodyCam.mark!=nullptr;
    SYSTEMTIME t{};GetLocalTime(&t);
    TIME_ZONE_INFORMATION zone{};
    const DWORD season=GetTimeZoneInformation(&zone);
    const long ahead=-(zone.Bias+(season==TIME_ZONE_ID_DAYLIGHT?zone.DaylightBias:season==TIME_ZONE_ID_STANDARD?zone.StandardBias:0));
    wchar_t stamp[64];
    swprintf_s(stamp,L"%04u-%02u-%02u %02u:%02u:%02u %c%02ld%02ld",t.wYear,t.wMonth,t.wDay,t.wHour,t.wMinute,t.wSecond,
        ahead<0?L'-':L'+',std::abs(ahead)/60,std::abs(ahead)%60);
    burned(stamp,27);
    burned(L"AXON BODY 4 X60A17082",65);
    if(cameraMark)cameraMark(right-117*screenX,12*dy,117*screenX,105*dy);
    if(marked){
        hud->rect(right-left*screenX,130*dy,left*screenX,40*dy,0xe5382fff);
        text(std::wstring(L"EVENT MARKED:  ")+bodyCam.mark,left-14,135,26,0xf4f6f8ff,1);
    }
}
