template<class Pick>
static void exerciseCatalog(const mdt::Text& owner,Pick pick) {
    using S=terminal::Screen;
    auto& records=terminal::db;
    changePage(Page::MDT); pick(L"Run a plate"); pick(L"AB12"); pick(L"View registered owner");
    pick(L"Issue a ticket");
    require(terminal::items.size()==std::size(violations::groups));
    pick(L"Parking");
    auto tap=[](UINT key){require(capture(key,true) && capture(key,false));tick();};
    for(size_t i=1;i<terminal::items.size();++i)tap(VK_DOWN);
    expectRow(L"Blocking traffic  $100");
    tap(VK_RETURN); pick(L"Print");
    require(records.query("SELECT plate,fine,evidence,verdict FROM cases WHERE person=? AND offense='Blocking traffic' ORDER BY id DESC LIMIT 1",{owner})
        ==mdt::Rows{{L"AB12",L"100",L"Citation KLPD-000002",L"Fine issued"}});
    require(terminal::back()); pick(L"File a criminal charge");
    require(terminal::items.size()==32);
    // Drive the controller's published D-pad bits through the normal menu handler.
    const auto saved=chords;
    chords[Down]=XINPUT_GAMEPAD_DPAD_DOWN; chords[Select]=XINPUT_GAMEPAD_DPAD_RIGHT;
    auto pad=[](LONG button){page->buttons=button;tick();page->buttons=0;tick();};
    for(size_t i=1;i<terminal::items.size();++i)pad(1L<<7);
    expectRow(L"Discharging a firearm in public"); pad(1L<<9);
    chords=saved;
    require(terminal::screen()==S::Confirm);

    // Submit all charges together, including the one past bit 31.
    terminal::booking={std::stoll(owner),0,5};
    terminal::pages={{S::Booking,{}}}; terminal::refresh();
    mdt::Rows expected;
    for(size_t i=0;i<std::size(mdt::offenses);++i) {
        const auto& entry=mdt::offenses[i];
        if(entry.fine) continue;
        pick((mdt::Text(L"[ ] ")+entry.label).c_str());
        expected.push_back({entry.label,mdt::Text(L"officer's report")+(i==4?L", officer saw it":L"")});
    }
    tap(VK_DOWN); expectRow(L"Continue to review"); tap(VK_RETURN);
    expectRow(L"Confirm jail booking");
    const auto& form=terminal::booking;
    require(form.charges==mdt::criminalCharges());
    records.fileBooking(owner,form.charges,1u<<4,1002,5);
    require(records.query("SELECT offense,evidence FROM cases WHERE person=? AND filed=1002 AND fine=0 ORDER BY id",{owner})==expected);
    bool rejected=false;
    try {records.fileBooking(owner,1u<<15,0,1003,5);} catch(const std::invalid_argument&){rejected=true;}
    require(rejected && records.query("SELECT id FROM cases WHERE filed=1003").empty());
    puts("MDT catalog, keyboard and D-pad scrolling, ticket filing and full jail intake passed.");
}
