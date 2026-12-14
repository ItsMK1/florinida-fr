// Run the same offline radio harness under each stock host filename. It never
// starts either launcher. Only the LARP fixture supplies a trainer mapping.
static void checkHostMenu(bool vodka) {
    require(menuInput::isVodka()==vodka);
    require(keys[Toggle]=='T');
    auto tap=[](UINT key) {require(capture(key,true) && capture(key,false)); tick();};
    require(!page && (findPage()!=nullptr)==vodka);
    if(!vodka) {
        tap('T');
        require(!opened && !ownsHold && state==State::Off && notice.find(L"LARP_TRAINER")!=notice.npos);
        auto requested=reinterpret_cast<MenuPage*>(0x5A524F580000ull);
        auto trainer=static_cast<MenuPage*>(VirtualAlloc(requested,sizeof(MenuPage),
            MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE));
        require(trainer==requested && !findPage());
        trainer->magic=0x5A524F58;
        trainer->version=2;
        require(!findPage());
        trainer->version=1;
        trainer->open=1;
        tap('T');
        require(page==trainer && !opened && !ownsHold && trainer->open==1);
        trainer->open=0;
    }
    tap('T');
    require(page && (page==&menuInput::local)==vodka && opened && ownsHold && page->open==1);
    require(menu==Page::Radio && state==State::Off && selected==0);
    require(std::wstring_view(choices(state)[0].label)==L"Go on duty");
    tap(VK_RETURN);
    require(state==State::Available);
    if(opened)tap('T');
    require(!opened && !ownsHold && !page->open);
    tap('T');require(opened && state==State::Available);
    tap('T');require(!opened && !page->open);
    if(vodka) {
        static WORD pad=0;
        static unsigned blocked=0;
        menuInput::Adapter bridge{};
        bridge.read=[](XINPUT_GAMEPAD* output)->BOOL{output->wButtons=pad;return pad!=0;};
        bridge.block=[](uint32_t mask){require(mask==2);++blocked;};
        chords[Toggle]=XINPUT_GAMEPAD_LEFT_THUMB|XINPUT_GAMEPAD_RIGHT_THUMB;
        pad=WORD(chords[Toggle]);bridge.poll(*page,1000);tick();
        require(opened && ownsHold && !blocked);
        bridge.poll(*page,1010);tick();
        require(opened && blocked==1);
        pad=0;bridge.poll(*page,1020);tick();
        require(blocked==2 && !page->buttons);
        bridge.poll(*page,1040);
        bridge.poll(*page,1600);
        require(blocked==3); // no navigation block after a stalled menu
        tap('T');bridge.poll(*page,1610);
        require(!opened && !page->open && blocked==3);
        menuInput::Adapter missing{};
        page->buttons=1; missing.poll(*page,1620);
        require(!page->buttons);
        puts("VODKA: T > Go on duty > Available without LARP, reopen, controller edge, release and timeout passed.");
    } else {
        require(VirtualFree(page,0,MEM_RELEASE)!=FALSE);
        page=nullptr;
        puts("LARP: late trainer, invalid version, other owner, T > Go on duty > Available and reopen passed.");
    }
}
