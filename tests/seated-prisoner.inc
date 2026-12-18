{
    // 0.7.0 Test #1: hold renewal on driver changes, bounded seat reclaim, and
    // booking from the seat when the game reads the seated ped as attached.
    alive=true;booked=false;cuffs=true;foreignAttach=false;liftState=0;
    occupied=-2;seated={};suspect=civilian;officer=player;stage=Custody::Cuffed;officerDriving=false;
    custody(Action::Seat,player);
    expect(stage==Custody::Seated && !seatReclaims && !seatDriver.valid());
    const auto spHolds=passengerHolds;
    monitor(player); expect(passengerHolds==spHolds);
    officerDriving=true; monitor(player); expect(passengerHolds==spHolds+1 && seatDriver==player);
    monitor(player); expect(passengerHolds==spHolds+1); // once per change, not every tick
    officerDriving=false; monitor(player); expect(passengerHolds==spHolds+2 && !seatDriver.valid());
    // Each exit is reclaimed and confirmed, but only three times per seating.
    const auto spWrites=seatWrites;
    for(unsigned spN=1;spN<=3;++spN){
        seated={};occupied=-2;nextSeatAttempt=0;
        monitor(player);
        expect(stage==Custody::Seated && seatReclaims==spN && seatWrites==spWrites+static_cast<decltype(spWrites)>(spN) && seatRetryDeadline);
        monitor(player);
        expect(!seatRetryDeadline && seated==civilian && reactionBlocked);
    }
    seated={};occupied=-2;
    monitor(player);
    expect(stage==Custody::Cuffed && seatWrites==spWrites+3 && !reactionBlocked);
    expect(std::any_of(fleetSamples.begin(),fleetSamples.end(),[](const auto& line){
        return line.find("Custody / passenger seat lost / reclaim limit")==0;
    }));
    {
        // A set-aside passenger shares the renewal and the bound.
        Vehicle spCar=car;int spSeat=2;ULONGLONG spUntil=0,spAt=0;Ped spDriver{};unsigned spReclaims=maxSeatReclaims;
        seated=civilian;occupied=2;officerDriving=true;
        const auto spWaitHolds=passengerHolds;
        checkSeat(civilian,spCar,spSeat,spUntil,spAt,spDriver,spReclaims);
        expect(passengerHolds==spWaitHolds+1 && spDriver==player && spCar==car);
        seated={};occupied=-2;
        checkSeat(civilian,spCar,spSeat,spUntil,spAt,spDriver,spReclaims);
        expect(!spCar.valid() && spSeat==-2 && !spReclaims && !spUntil);
        officerDriving=false;result();
    }
    occupied=-2;seated={};
    custody(Action::Seat,player); expect(stage==Custody::Seated && !seatReclaims);
    // The seated prisoner reads attached and carry-busy. A real carrier or grip still blocks.
    foreignAttach=true;liftState=2;
    const auto spCases=bookingDb.query("SELECT id FROM cases").size();
    const auto spCarrier=otherCarrier;otherCarrier=Ped{31,1};
    expect(act(bookRequest,player)==L"Wait for the subject to be put down before booking." && !booked && stage==Custody::Seated);
    expect(std::any_of(fleetSamples.begin(),fleetSamples.end(),[](const auto& line){
        return line.find("Custody / booking refused / ")==0 && line.find("carrier 1 / seated 1")!=std::string::npos;
    }));
    otherCarrier=spCarrier;
    subjectHeld=true;
    expect(act(bookRequest,player)==L"Wait for the subject to be put down before booking." && !booked);
    subjectHeld=false;
    expect(bookingDb.query("SELECT id FROM cases").size()==spCases);
    expect(act(bookRequest,player)==L"Prisoner booked. Charges and hearing dates are in the MDT.");
    expect(booked && !alive && stage==Custody::None && !suspect.valid() && !transport.valid());
    expect(takeBooking().has_value() && !takeBooking());
    expect(bookingDb.query("SELECT id FROM cases").size()==spCases+2);
    // No duplicate: nothing left to book.
    booked=false;
    expect(act(bookRequest,player)!=L"Prisoner booked. Charges and hearing dates are in the MDT." && !booked && !takeBooking());
    expect(bookingDb.query("SELECT id FROM cases").size()==spCases+2);
    foreignAttach=false;liftState=0;
    puts("Seated prisoner: hold renewed per driver change, three reclaims then release, booked from the seat while reading attached; carrier and grip still refused.");
}
