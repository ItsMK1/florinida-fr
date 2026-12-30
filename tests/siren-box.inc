void exerciseSirenBox(){
    using namespace sirenBox;
    {
        Box b;ULONGLONG t=1000;
        const auto step=[&](unsigned held,ULONGLONG by,bool lit=true,bool sounding=false,float speed=0,bool blocked=false,bool mine=true){
            t+=by;return b.update(t,held,blocked,mine,lit,sounding,true,speed);
        };
        // A short tap switches the lights on release; a longer hold is the game's handbrake.
        expect(!step(Lights,10,false).lights && step(0,100,false).lights);
        step(Lights,10);expect(!step(0,300).lights);
        // The siren needs the lights.
        step(Siren,10,false);expect(!step(0,50,false).siren);
        step(Siren,10);expect(step(0,50).siren);
        // The tone key steps tones while the siren sounds and is a manual siren while it does not.
        step(Tone,10,true,true);step(0,50,true,true);expect(b.tone==1 && b.voices(true)[0]==WailClip && b.voices(false)[0]==None);
        step(Tone,10);expect(b.manual && b.voices(false)[2]==WailClip);
        step(Tone,10,true,true);step(0,10,true,true);expect(b.tone==2 && !b.manual); // held on into a sounding siren
        // The horn silences the main tone while held, and changes the manual siren.
        step(Horn,10,true,true);expect(b.voices(true)[0]==None && b.voices(true)[2]==HornClip);
        step(Horn|Tone,10);expect(b.voices(false)[2]==SweepClip);step(0,10);
        for(int i=0;i<3;++i){step(Tone,10,true,true);step(0,10,true,true);}
        expect(b.tone==0 && b.voices(true)[0]==None); // back to the car's own siren
        step(Second,10);step(0,10);expect(b.second && b.voices(false)[1]==WarningClip);
        step(0,10,false);expect(!b.second); // ends with the lights
        // Held while a menu opens, or Alt with Tab: letting go afterwards is no tap.
        step(Siren,10);step(Siren,10,true,false,0,true);expect(!step(0,10).siren);
        step(Siren,10);expect(!step(0,10,true,false,0,true).siren);
        // Turn signals toggle, replace each other and end after 3 s above walking pace. Hazards need a hold and stay.
        step(Left,10);expect(step(0,10).signal && b.signal==Signal::Left);
        step(Right,10);step(0,10);expect(b.signal==Signal::Right);
        step(0,5000);expect(b.signal==Signal::Right);
        step(0,2900,true,false,10.f);expect(b.signal==Signal::Right);
        expect(step(0,200,true,false,10.f).signal && b.signal==Signal::Off);
        step(Hazards,10);step(Hazards,500);expect(b.signal==Signal::Off);
        step(Hazards,300);expect(b.signal==Signal::Hazards);
        step(Hazards,900);step(0,10);expect(b.signal==Signal::Hazards); // one hold, one switch
        step(0,9000,true,false,20.f);expect(b.signal==Signal::Hazards);
        // Not a police car: signals only.
        b.highBeam=false;step(Horn|HighBeam|Left,10,false,false,0,false,false);step(0,10,false,false,0,false,false);
        expect(!b.horn && !b.highBeam && b.signal==Signal::Left);
    }
    // In the car, on the game's own switches.
    using S=patrol::PatrolSiren;
    using C=patrol::SirenControl;
    static Vehicle ride{910,45};
    static bool driving,police,lit,refuse,muted,startedAgain;static int late,lag;
    static int left,right,beam,lamp;static uint64_t lampReset;static unsigned blocks;
    const auto original=vh::runtime.call;
    vh::runtime.call=[]()->uint64_t* {
        std::fill(std::begin(ret),std::end(ret),0);
        switch(current){
            case 0xE5D157829F6B52FEull: if(driving)std::memcpy(ret,&ride,sizeof(ride)); break;
            case 0x8F49AC9944BF22DDull: if(driving)std::memcpy(ret,&player,sizeof(player)); break;
            case S::vehicleClass: ret[0]=police?18:1; break;
            case S::lawVehicle: break;
            case S::lights: ret[0]=late>0 && late--?!lit:lit; break;
            case S::mute: muted=args.at(2)!=0; break;
            case S::setLights: startedAgain=true;late=lag;if(!refuse)lit=args.at(2)!=0; break;
            case C::indicators: (args.at(2)?left:right)=int(args.at(3)); break;
            case C::fullBeam: beam=int(args.at(2)); break;
            case C::lampMode: if(!(lamp=int(args.at(2))))lampReset=args.at(0); break;
            case C::disableControl: ++blocks; break;
            default: return call();
        }
        return ret;
    };
    auto& siren=patrol::dutySiren;auto& control=patrol::sirenControl;
    const auto priorSiren=siren;const auto priorControl=control;
    siren={};control={};
    ULONGLONG t=50000;
    const auto run=[&](unsigned held,ULONGLONG by=20){t+=by;patrol::sirenKeys(held,false);patrol::updateDutySiren(true,t);};
    const auto tap=[&](unsigned key){run(key);run(0);run(0);};
    driving=police=true;run(0);
    expect(siren.emergency && (patrol::sirenView()&1) && !(patrol::sirenView()&2));
    tap(Lights);expect(lit && muted && siren.stage==S::Stage::Lights && blocks>0);
    for(int i=0;i<40;++i)run(0);
    expect(siren.stage==S::Stage::Lights && muted); // lights only never turns into a siren by itself
    tap(Siren);expect(siren.stage==S::Stage::Sound && !muted && sirenPlays[0]==None);
    tap(Tone);expect(muted && sirenPlays[0]==WailClip && siren.stage==S::Stage::Sound);
    run(Horn);expect(sirenPlays[0]==None && sirenPlays[2]==HornClip);run(0);expect(sirenPlays[0]==WailClip && sirenPlays[2]==None);
    // The car's own siren with the horn: quiet only while it is held.
    control.box.tone=0;run(0);expect(!muted && sirenPlays[0]==None);
    run(Horn);expect(muted);run(0);expect(!muted);
    // Stepping out with an extra tone on hands the siren back to the car and silences ours.
    tap(Tone);expect(muted && sirenPlays[0]==WailClip);
    tap(Left);expect(left==1 && right==0);
    driving=false;run(0);expect(!muted && lit && sirenPlays[0]==None && left==0 && !patrol::sirenView());
    driving=true;run(0);expect(siren.stage!=S::Stage::Off);
    // Lights off ends everything; a refused switch leaves the state as the game reads it.
    siren.stage=S::Stage::Sound;tap(Lights);expect(!lit && siren.stage==S::Stage::Off && sirenPlays[0]==None);
    refuse=true;tap(Lights);startedAgain=false;run(0,500);run(0);expect(siren.stage==S::Stage::Off && !startedAgain);refuse=false;
    // The game reports the lights a few frames late: still Code 2, never a siren start.
    lag=3;run(Lights);startedAgain=false;run(0);lag=0;const bool asked=startedAgain;startedAgain=false;
    for(int i=0;i<6;++i){run(0);expect(siren.stage==S::Stage::Lights);}
    expect(asked && !startedAgain && muted);
    // N into Code 3 with another tone selected: the car's own siren is never heard in between.
    control.box.tone=2;run(0);lit=false;run(0);expect(siren.stage==S::Stage::StartingSiren && muted);
    run(0);expect(siren.stage==S::Stage::Sound && muted && sirenPlays[0]==SweepClip);
    // The mute is repeated in case the game drops it. A minimised game is quiet.
    muted=false;run(0,1100);expect(muted);
    sirenShown=false;run(0);expect(sirenPlays[0]==None);sirenShown=true;run(0);expect(sirenPlays[0]==SweepClip);
    tap(Lights);expect(!lit);
    // The game's own key still works as before.
    control.box.tone=0;lit=true;run(0);expect(siren.stage==S::Stage::Lights && muted);
    lit=false;run(0);run(0);expect(siren.stage==S::Stage::Sound && lit && !muted);
    // Hazards stay on when the officer steps out, and the same hold ends them later.
    run(Hazards);run(Hazards,800);run(0);expect(left==1 && right==1);
    driving=false;run(0);expect(left==1);driving=true;run(0);
    run(Hazards);run(Hazards,800);run(0);expect(left==0 && right==0);
    run(HighBeam);run(0);expect(beam==1);
    driving=false;run(0);expect(beam==0);driving=true;run(0);
    // Headlights: one press on, the next off, on for as long as the car stands there, and back to the game off duty.
    lamp=-1;blocks=0;run(Headlights);expect(lamp==2 && blocks>=2);run(Headlights);run(0);expect(lamp==2);
    driving=false;run(0);driving=true;run(0);expect(lamp==2);run(Headlights);run(0);expect(lamp==1);
    // Switched off is not for ever: another car, or the end of the shift, gives the first one back to the game.
    driving=false;run(0);ride={913,45};driving=true;run(0);run(Headlights);run(0);expect(lamp==2 && lampReset==910);
    driving=false;run(0);ride={910,45};driving=true;run(0);run(Headlights);run(0);expect(lamp==2 && lampReset==913);run(Headlights);run(0);expect(lamp==1);
    driving=false;run(0);driving=true;run(0);run(Headlights);run(0);expect(lamp==2);run(Headlights);run(0);expect(lamp==1); // back in: still off, so a press is on
    // Without the recordings the extra tones and the horn stay with the game.
    sirenReady=false;const unsigned kept=control.box.tone;tap(Tone);run(Horn);expect(control.box.tone==kept && !control.box.horn);sirenReady=true;run(0);
    // Hazards left on in two cars: the first one stops.
    run(Hazards);run(Hazards,800);run(0);driving=false;run(0);
    ride={912,45};driving=true;run(0);run(Hazards);run(Hazards,800);run(0);left=right=1;
    const auto first=control.hazardCar;expect(first.a==910);
    driving=false;run(0);expect(left==0 && right==0 && control.hazardCar.a==912);control.hazardCar={};
    // A civilian car: turn signals only.
    driving=false;run(0);police=false;driving=true;ride={911,45};lit=false;run(0);
    tap(Lights);expect(!lit && !patrol::sirenView());tap(Right);expect(right==1);
    run(Hazards);run(Hazards,800);run(0);expect(left==1 && right==1);
    run(Headlights);run(0);expect(lamp==2);run(Headlights);run(0);expect(lamp==1);
    patrol::updateDutySiren(false,t+20);expect(lamp==0 && left==0 && right==0 && !patrol::sirenView());
    siren=priorSiren;control=priorControl;patrol::sirenKeys(0,true);patrol::boxShown=0;
    vh::runtime.call=original;
    puts("Siren box: taps, holds, tones, horn, hand-over, turn signals, high beams and civilian cars passed.");
}
