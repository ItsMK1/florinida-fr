template<class Pick>
static void exerciseCatalog(const mdt::Text& owner,Pick pick) {
    using S=terminal::Screen;
    auto& records=terminal::db;
    changePage(Page::MDT); pick(L"Run a plate"); pick(L"AB12"); pick(L"View registered owner");
    pick(L"Issue a ticket");
    require(terminal::items.size()==15);
    auto tap=[](UINT key){require(capture(key,true) && capture(key,false));tick();};
    for(size_t i=1;i<terminal::items.size();++i)tap(VK_DOWN);
    expectRow(L"Illegal parking  $65");
    tap(VK_RETURN); pick(L"Officer observation");
    require(terminal::summary.find(L"$65")!=mdt::Text::npos);
    pick(L"Confirm and schedule hearing");
    require(records.query("SELECT plate,fine,evidence,verdict FROM cases WHERE person=? AND offense='Illegal parking'",{owner})
        ==mdt::Rows{{L"AB12",L"65",L"Officer observation",L"Pending"}});
    require(terminal::back()); pick(L"File a criminal charge");
    require(terminal::items.size()==12);
    // Drive the controller's published D-pad bits through the normal menu handler.
    const auto saved=chords;
    chords[Down]=XINPUT_GAMEPAD_DPAD_DOWN; chords[Select]=XINPUT_GAMEPAD_DPAD_RIGHT;
    auto pad=[](LONG button){page->buttons=button;tick();page->buttons=0;tick();};
    for(size_t i=1;i<terminal::items.size();++i)pad(1L<<7);
    expectRow(L"Property damage"); pad(1L<<9);
    chords=saved;
    require(terminal::screen()==S::Proof && terminal::items.size()==3);

    // Submit all charges together, including the highest packed evidence field.
    terminal::booking={std::stoll(owner),0,0,5};
    terminal::pages={{S::Booking,{}}}; terminal::refresh();
    mdt::Rows expected;
    for(size_t i=0;i<std::size(mdt::offenses);++i) {
        const auto& entry=mdt::offenses[i];
        if(entry.fine) continue;
        pick((mdt::Text(L"[ ] ")+entry.label).c_str());
        expected.push_back({entry.label,mdt::evidence[i%3]});
    }
    tap(VK_DOWN); expectRow(L"Continue to evidence"); tap(VK_RETURN);
    for(const auto& row:expected) {
        require(terminal::screen()==S::BookingEvidence && terminal::items.size()==3);
        pick(row[1].c_str());
    }
    expectRow(L"Property damage"); expectRow(L"Confirm jail booking");
    const auto& form=terminal::booking;
    require(form.individual && form.charges==mdt::criminalCharges());
    records.fileBooking(owner,form.charges,form.proof,1002,5,true);
    require(records.query("SELECT offense,evidence FROM cases WHERE person=? AND filed=1002 AND fine=0 ORDER BY id",{owner})==expected);
    bool rejected=false;
    try {records.fileBooking(owner,1u<<15,0,1003,5,true);} catch(const std::invalid_argument&){rejected=true;}
    require(rejected && records.query("SELECT id FROM cases WHERE filed=1003").empty());
    puts("MDT catalog, keyboard and D-pad scrolling, ticket filing and full jail intake passed.");
}
