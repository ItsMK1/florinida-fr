// 0.8.0 K9 operations: car rides and suspect hunts. A native C++ port of DutchxArms' K9 Patrol 0.8.20
// (k9_patrol.luau: board/transport/unlink, pursue/sprint/contact/strike/hunt/patrol), adapted for FFR with
// the author's permission. Credit: DutchxArms. No VISE. Included by patrol/k9.inc at file scope inside
// patrol.cpp's anonymous namespace, after k9PrisonerSeat() and k9TargetEligible(). K9Unit owns the dog's
// lifetime, orders, follow and idle poses; these two structs own only boarding, riding, exiting and hunts.
// Hashes: Series X Native-reference.csv (corroborated unless noted) and FFR call sites.
namespace k9op {
constexpr uint64_t modelOf=0x6DEF2C9A2589560Cull;      // GET_ENTITY_MODEL, full 64-bit key
constexpr uint64_t health=0x158C3F087DC97878ull;       // GET_ENTITY_HEALTH (verified-high)
constexpr uint64_t inAnyVehicle=0xE2DA35F466854298ull; // in or entering a vehicle (native-custody, Dutch)
constexpr uint64_t goTo=0x14F2E77D95F8EDBAull;         // TASK_GO_TO_ENTITY
constexpr uint64_t standStill=0x126CE6A66E641EC1ull;   // TASK_STAND_STILL
constexpr uint64_t warpIn=0xEE3A097B6582F6EBull;       // TASK_WARP_PED_INTO_VEHICLE
constexpr uint64_t enterVehicle=0xB92F63573DF1AF55ull; // TASK_ENTER_VEHICLE
constexpr uint64_t attach=0x54F86920946442C7ull;       // ATTACH_ENTITY_TO_ENTITY
constexpr uint64_t detach=0x4071352C9B321629ull;       // DETACH_ENTITY
constexpr uint64_t warpOut=0x44C88ED01F49E127ull;      // _WARP_PED_OUT_OF_VEHICLE: guide row; Dutch's working exit
constexpr uint64_t placeAt=0x53E25C7ADC65CCAEull;      // SET_ENTITY_COORDS_NO_OFFSET
constexpr uint64_t setHeading=0xBA3B9AE430D463F9ull;   // SET_ENTITY_HEADING
constexpr uint64_t bark=0xC94D0C0D7C403E07ull;         // TASK_BARK
constexpr uint64_t straight=0x1FBF2ED19E1C9F48ull;     // TASK_GO_STRAIGHT_TO_COORD_RELATIVE_TO_ENTITY
constexpr uint64_t moveBlend=0x8E96ED3AE167D537ull;    // SET_PED_DESIRED_MOVE_BLEND_RATIO
constexpr uint64_t damage=0x29C0E72B968EA831ull;       // APPLY_DAMAGE_TO_PED, K9Attack only
// Dutch's list: Kerosene vehicle database, motorcycles and bicycles, build 1.0.2.1.
constexpr uint64_t bikes[]{
    0x303FCE14BF767611ull,0x64C00B97DCD65192ull,0x94A0AD092C470C9Dull,0x70D54E4D43616BCBull,0x736D06980A834213ull,
    0x0664E3ECEF2012C2ull,0xC90B5928E300DA7Full,0x475005FA83394E3Eull,0xBBE573F0B7DA49A8ull,0x8EA8FC103C513F9Aull,
    0xC63881012176A9D4ull,0x80E3E11FE143AFD4ull,0x87B6C9B709DD0B2Full,0xC7F646CD87F9A2F4ull,0x3E6C5CF47EB6609Dull,
    0x51FE21298AB08763ull,0x502184DCCEADEC47ull,0x3CBD42C50F146E14ull,0xA31EFFE428B7274Cull,0xA4E829B7E368EF47ull,
    0x036FE6FD0A3959A0ull,0x5CC62112F58B4E42ull,0x10D323D555AC74DBull,0xB8A9409BD69C586Cull,0x074C429DDE950BC5ull,
    0x9E726DFFC8D22DECull,0xC6886898E7AAE4AFull,0x7F6580222551992Eull,0xABC6A0AF403D7B74ull};
inline bool has(uint64_t id){return vh::runtime.exists(id)!=FALSE;}
inline int hp(Ped p){return vh::invoke<int>(health,p);}
inline uint64_t model(Entity e){return vh::invoke<uint64_t>(modelOf,e);}
inline bool inVehicle(Ped p){return vh::invoke<bool>(inAnyVehicle,p,TRUE,FALSE,FALSE);}
inline bool bike(uint64_t key){for(const uint64_t b:bikes)if(b==key)return true;return false;}
inline float planar2(Vector3 a,Vector3 b){const float x=a.x-b.x,y=a.y-b.y;return x*x+y*y;}
// Headings are radians on this build, zero north and positive west (recovery.inc). Dutch's script used degrees.
inline Vector3 ahead(Ped p){const float h=GET_ENTITY_HEADING(p);return Vector3{-std::sin(h),std::cos(h),0.f};}
inline void hold(Ped p,int ms){if(has(standStill))vh::invoke<void>(standStill,p,ms);}
// The vehicle a ped actually occupies (a confirmed seat, not an approach), and that seat.
inline Vehicle seatOf(Ped p,int& seat){
    seat=-2;
    const Vehicle v=GET_VEHICLE_PED_IS_USING(p,FALSE);
    if(!exists(v))return {};
    const int lastSeat=(std::min)(31,GET_VEHICLE_MAX_NUMBER_OF_PASSENGERS(v));
    for(int i=-1;i<lastSeat;++i)if(GET_PED_IN_VEHICLE_SEAT(v,i)==p){seat=i;return v;}
    return {};
}
}

// Boarding, riding and exiting the officer's car. One logical seat is reserved from the boarding order until
// the dog is confirmed outside. Nothing is ever placed on an occupied, prisoner-held or bike seat.
struct K9Ride {
    enum class Phase { Idle,Approach,Boarding,Aboard,Exiting };
    // Dutch's seated pose on the cushion: his Sit dictionaries and clip.
    static constexpr unsigned sitDicts[2]{0xE7B778AFu,0x132A93E4u},sitClip=0x44E21C90u;
    Phase phase=Phase::Idle;
    Vehicle last{};   // the officer's latest confirmed vehicle
    Vehicle unit{};   // the vehicle the dog is approaching, boarding or riding
    int seat=-2;
    float side=1.f;   // +1 right-hand seat, -1 left
    bool attached=false,wasIn=false,manualOutside=false,forceEntry=false,wantsOut=false;
    unsigned attempts=0,exitTries=0;
    ULONGLONG deadline=0,retryAt=0,approachUntil=0;
    unsigned sitDict=0,sitIndex=0;
    ULONGLONG sitLimit=0,sitPlay=0;
    bool sitDone=false;
    std::wstring status;

    bool reserved(Vehicle v,int s) const {
        return (phase==Phase::Boarding || phase==Phase::Aboard || phase==Phase::Exiting) && s>=0 && s==seat && v==unit;
    }
    bool aboard() const { return phase==Phase::Aboard || phase==Phase::Exiting; }
    void say(const wchar_t* text){status=text;}
    void note(const char* what) const {
        char line[160];
        sprintf_s(line,"K9 / ride / %s / seat %d%s",what,seat,attached?" / attached":"");
        fleetSample(line);
    }
    bool inRide(Ped hound) const {
        if(!exists(hound) || !exists(unit))return false;
        if(attached)return IS_ENTITY_ATTACHED_TO_ENTITY(hound,unit)!=FALSE;
        return seat>=0 && GET_PED_IN_VEHICLE_SEAT(unit,seat)==hound;
    }
    void endSit(Ped hound){
        if(sitDict){
            if(sitPlay && exists(hound) && k9op::has(CustodyClips::stop))
                vh::invoke<void>(CustodyClips::stop,hound,sitDict,sitClip,-4.f);
            if(k9op::has(CustodyClips::drop))vh::invoke<void>(CustodyClips::drop,sitDict);
        }
        sitDict=0;sitPlay=0;sitLimit=0;
    }
    // Bounded: two dictionaries, 4 s to stream each, 1.25 s to confirm playback.
    void stepSit(Ped hound,ULONGLONG nowMs){
        if(sitDone || !attached)return;
        for(auto id:{CustodyClips::valid,CustodyClips::load,CustodyClips::ready,CustodyClips::play,
                     CustodyClips::playing,CustodyClips::stop,CustodyClips::drop})
            if(!k9op::has(id)){sitDone=true;return;}
        if(!sitDict){
            if(sitIndex>=2){sitDone=true;say(L"K9 on board | Sit unavailable");return;}
            const unsigned key=sitDicts[sitIndex++];
            if(!vh::invoke<bool>(CustodyClips::valid,key))return;
            vh::invoke<void>(CustodyClips::load,key);
            sitDict=key;sitLimit=nowMs+4000;sitPlay=0;
            return;
        }
        if(!sitPlay){
            if(nowMs>sitLimit){endSit(hound);return;}
            if(!vh::invoke<bool>(CustodyClips::ready,sitDict))return;
            CustodyClips::Params arg;
            arg.dict=sitDict;arg.clip=sitClip;arg.fadeIn=.3f;arg.fadeOut=.2f;arg.duration=-1;arg.flags=1;arg.secondary=1;
            vh::invoke<void>(CustodyClips::play,hound,&arg);
            sitPlay=nowMs;
            return;
        }
        if(vh::invoke<bool>(CustodyClips::playing,hound,sitDict,sitClip,1) ||
           vh::invoke<bool>(CustodyClips::playing,hound,sitDict,sitClip,3)){sitDone=true;say(L"K9 on board | Sitting");return;}
        if(nowMs>sitPlay+1250)endSit(hound); // the next dictionary on a later tick
    }
    // Detach and set the dog down beside its own door. Only the dog moves, and only beside a stopped car.
    bool unlink(Ped hound){
        endSit(hound);
        if(attached && exists(hound) && exists(unit) && IS_ENTITY_ATTACHED_TO_ENTITY(hound,unit)){
            if(!k9op::has(k9op::detach))return false;
            DETACH_ENTITY(hound,TRUE,TRUE);
            if(k9op::has(k9op::placeAt) && GET_ENTITY_SPEED(unit)<.4f){
                const Vector3 beside=GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(unit,Vector3{side*1.95f,-.65f,.15f});
                vh::invoke<void>(k9op::placeAt,hound,beside,TRUE,TRUE,TRUE,0.f);
            }
            if(IS_ENTITY_ATTACHED_TO_ENTITY(hound,unit))return false;
        }
        attached=false;
        return true;
    }
    void forget(){
        phase=Phase::Idle;unit={};seat=-2;attached=false;wantsOut=false;deadline=0;approachUntil=0;exitTries=0;
        sitDict=0;sitIndex=0;sitLimit=0;sitPlay=0;sitDone=false;
    }
    // False when the detach did not take: the dog is still on the seat, so it stays tracked aboard with the seat
    // reserved, and step() retries the exit. This counts as the first of the three attempts.
    bool cancelEntry(Ped hound,ULONGLONG nowMs){
        if(!attached)endSit(hound);
        else if(!unlink(hound)){
            wantsOut=true;exitTries=0;
            exitFailed(L"Exit failed | Try again",nowMs);
            return false;
        }
        // The in-vehicle flag is already set while the dog is still climbing in. Only a confirmed seat keeps its
        // tasks: otherwise the entry would finish after the reservation is gone.
        int held=-2;
        if(exists(hound) && !k9op::seatOf(hound,held).valid())CLEAR_PED_TASKS(hound,TRUE,FALSE);
        forget();
        return true;
    }
    // The dog sits in a native passenger seat this ride does not track (an entry confirmed late, or a seat change).
    // Track that seat, so it stays reserved and Exit works. Unload unless the officer still wants the dog in this car.
    bool resume(Ped hound,Vehicle officerCar,bool allowAuto){
        if(attached || phase==Phase::Approach || phase==Phase::Exiting || inRide(hound))return false;
        int s=-2;
        const Vehicle v=k9op::seatOf(hound,s);
        if(!v.valid() || s<0)return false;
        if(phase!=Phase::Aboard && !forceEntry && !(allowAuto && officerCar==v && !manualOutside))wantsOut=true;
        phase=Phase::Aboard;unit=v;seat=s;attempts=0;forceEntry=false;retryAt=0;exitTries=0;
        say(L"K9 on board");note("seat confirmed late");
        return true;
    }
    // Three failed exits per order or trigger, for detaching and the seat task alike. Then the dog stays tracked
    // aboard and nothing retries by itself: a new Exit or Recall starts over, a late exit is still noticed.
    static constexpr unsigned exitLimit=3;
    void exitFailed(const wchar_t* why,ULONGLONG nowMs){
        phase=Phase::Aboard;retryAt=nowMs+1000;
        // sitDone: an unfinished sit must not replace the retry prompt with its own status.
        if(++exitTries>=exitLimit){wantsOut=false;sitDone=true;say(L"Exit not confirmed | Select Exit to retry");}
        else say(why);
        note("exit not confirmed");
    }
    bool outside(Ped hound) const {
        return !k9op::inVehicle(hound) && !(exists(unit) && IS_ENTITY_ATTACHED_TO_ENTITY(hound,unit));
    }
    // One exit from the dog's own car, detaching or through the seat task. A moving car only delays it.
    void tryExit(Ped hound,ULONGLONG nowMs){
        if(GET_ENTITY_SPEED(unit)>=.4f){retryAt=nowMs+1000;say(L"Stop the car before exiting");return;}
        if(attached){
            if(!unlink(hound)){exitFailed(L"Exit failed | Try again",nowMs);return;}
        } else {
            if(!k9op::has(k9op::warpOut)){wantsOut=false;say(L"K9 exit unavailable");return;}
            endSit(hound);
            vh::invoke<void>(k9op::warpOut,hound);
        }
        phase=Phase::Exiting;deadline=nowMs+2000;
        note("exiting");say(L"K9 exiting");
    }
    // For a dog about to be released: true once it is confirmed outside, under the same exit limit. After the
    // last attempt its place is only read, so a late exit is still noticed.
    bool letGo(Ped hound,ULONGLONG nowMs){
        if(!attached){
            if((phase==Phase::Approach || phase==Phase::Boarding) && !inRide(hound))cancelEntry(hound,nowMs);
            resume(hound,{},false);
        }
        if(outside(hound))return true;
        if(phase==Phase::Exiting){
            if(nowMs>=deadline)exitFailed(L"Exit not confirmed",nowMs);
        } else if(phase!=Phase::Idle && exitTries<exitLimit && nowMs>=retryAt){
            tryExit(hound,nowMs);
            return outside(hound);
        }
        return false;
    }
    void giveUp(){
        manualOutside=true;forceEntry=false;attempts=0;
        say(L"K9 could not board | Select Enter to retry");
        fleetSample("K9 / ride / boarding abandoned after repeated failures");
    }
    void clear(Ped hound){
        if(attached)unlink(hound);else endSit(hound);
        forget();
        last={};wasIn=manualOutside=forceEntry=false;attempts=0;retryAt=0;
    }
    // Dutch's board(): stopped car, officer within 12 m, dog walks in from beyond 10 m, then a free seat.
    void board(Ped handlerPed,Ped hound,ULONGLONG nowMs){
        retryAt=nowMs+1250;
        const Vehicle v=last;
        if(!exists(v)){forceEntry=false;say(L"Enter your car first");return;}
        if(k9op::bike(k9op::model(v))){forceEntry=false;if(phase==Phase::Approach)cancelEntry(hound,nowMs);say(L"K9 cannot board a bike");return;}
        if(GET_ENTITY_SPEED(v)>=.4f){say(L"Stop to let K9 board");return;}
        if(!closeTo(handlerPed,v,12.f)){say(L"Move closer to the car");return;}
        if(k9op::inVehicle(hound) && !inRide(hound)){say(L"K9 is in another vehicle");return;}
        if(!closeTo(hound,v,10.f)){
            if(phase!=Phase::Approach || unit!=v){phase=Phase::Approach;unit=v;approachUntil=nowMs+20000;note("approach");}
            if(k9op::has(k9op::goTo))vh::invoke<void>(k9op::goTo,hound,v,2300,2.f,3.f);
            say(L"K9 approaching the car");
            return;
        }
        const int capacity=(std::min)(32,GET_VEHICLE_MAX_NUMBER_OF_PASSENGERS(v));
        int sequence[32]{},spare[32]{},n=0,m=0;
        for(const int i:{0,2,1})sequence[m++]=i;
        for(int j=3;j<capacity && m<32;++j)sequence[m++]=j;
        for(int k=0;k<m;++k){
            const int i=sequence[k];
            if(i==0 && partnerFront())continue; // kept for the AI partner
            if(i<capacity && IS_VEHICLE_SEAT_FREE(v,i) && !exists(GET_PED_IN_VEHICLE_SEAT(v,i)) && !k9PrisonerSeat(v,i))spare[n++]=i;
        }
        if(!n){
            if(phase==Phase::Approach)forget();
            if(status!=L"No free passenger seat"){
                char line[96];sprintf_s(line,"K9 / ride / no free passenger seat / capacity %d",capacity);fleetSample(line);
            }
            say(L"No free passenger seat");
            return;
        }
        // Dutch's rotation: cushion attachment first on a free front seat, seat tasks first in the rear.
        enum class How { Attach,Warp,Enter };
        static constexpr How frontWays[3]{How::Attach,How::Warp,How::Enter},rearWays[3]{How::Warp,How::Enter,How::Attach};
        const bool front=spare[0]==0;
        const How how=front?frontWays[attempts%3]:rearWays[attempts%3];
        const int s=how==How::Attach || front?spare[0]:spare[attempts%n];
        const uint64_t need=how==How::Warp?k9op::warpIn:how==How::Enter?k9op::enterVehicle:k9op::attach;
        ++attempts;
        if(!k9op::has(need)){say(L"Seat method unavailable");return;}
        CLEAR_PED_TASKS(hound,TRUE,FALSE);
        unit=v;seat=s;attached=false;sitIndex=0;sitDone=false;
        if(how==How::Attach){
            side=s%2==0?1.f:-1.f;
            ATTACH_ENTITY_TO_ENTITY(hound,v,-1,Vector3{side*.39f,s==0?.117f:-.62f,.30f},Vector3{},FALSE,FALSE,FALSE,TRUE,0);
            attached=true;deadline=nowMs+950;
        } else if(how==How::Warp){
            vh::invoke<void>(k9op::warpIn,hound,v,s);deadline=nowMs+950;
        } else {
            vh::invoke<void>(k9op::enterVehicle,hound,v,2300,s,2.f,1);deadline=nowMs+2600;
        }
        phase=Phase::Boarding;
        note(how==How::Attach?"boarding / attach":how==How::Warp?"boarding / warp":"boarding / enter");
        say(L"K9 boarding");
    }
    // Enter, or Recall from the dog's own car, replaces an exit that has not finished. If the officer's latest car
    // is another one, the exit still runs: the dog has to leave this car first. True when the dog is already on
    // its way out and boards again afterwards.
    bool cancelExit(){
        manualOutside=false;
        if(unit!=last)return false;
        const bool leaving=phase==Phase::Exiting;
        if(wantsOut)say(leaving?L"K9 boarding":L"K9 on board");
        wantsOut=false;exitTries=0;
        if(leaving)forceEntry=true;
        return leaving;
    }
    // Returns feedback when the ride handled the order; empty lets K9Unit carry on.
    std::wstring command(Action a,Ped handlerPed,Ped hound,ULONGLONG nowMs){
        int mine=-2;
        const Vehicle v=k9op::seatOf(handlerPed,mine);
        if(v.valid())last=v;
        switch(a){
            case Action::K9Enter:
                if(aboard())return cancelExit()?L"K9 boarding.":L"K9 already on board.";
                if(phase!=Phase::Idle)return L"K9 boarding.";
                manualOutside=false;forceEntry=true;attempts=0;retryAt=0;
                board(handlerPed,hound,nowMs);
                return status;
            case Action::K9Exit:
                // Explicit Exit also cancels automatic reboarding until the officer leaves this car.
                forceEntry=false;
                if(aboard()){wantsOut=true;retryAt=0;exitTries=0;manualOutside=v.valid();return L"K9 exiting.";}
                if(phase!=Phase::Idle){
                    manualOutside=true;
                    if(!cancelEntry(hound,nowMs))return L"K9 exiting.";
                    say(L"Boarding cancelled");return L"K9 boarding cancelled.";
                }
                if(v.valid()){manualOutside=true;return L"K9 stays outside.";}
                return L"K9 already outside.";
            case Action::K9Recall:
                if(aboard()){
                    if(v.valid() && v==unit)return cancelExit()?L"K9 boarding.":L"K9 on board.";
                    wantsOut=true;retryAt=0;exitTries=0;manualOutside=forceEntry=false;
                    return L"K9 exiting.";
                }
                if(v.valid()){manualOutside=false;forceEntry=true;attempts=0;retryAt=0;if(phase==Phase::Idle)board(handlerPed,hound,nowMs);return status;}
                forceEntry=manualOutside=false;
                if(phase!=Phase::Idle && !cancelEntry(hound,nowMs))return L"K9 exiting.";
                return L"";
            default:
                if(aboard())return L"Have the K9 exit first.";
                forceEntry=false;manualOutside=v.valid();
                if(phase!=Phase::Idle && !cancelEntry(hound,nowMs))return L"Have the K9 exit first.";
                return L"";
        }
    }
    // True while the ride owns the dog this tick (approaching, boarding, aboard or exiting).
    bool step(Ped handlerPed,Ped hound,ULONGLONG nowMs,bool allowAuto){
        if(!exists(hound)){clear(hound);return false;}
        int mine=-2;
        const Vehicle v=k9op::seatOf(handlerPed,mine);
        const bool leftCar=wasIn && !v.valid();
        if(v.valid()){
            if(v!=last || !wasIn){
                if(v!=last)manualOutside=false;
                attempts=0;retryAt=0;
                if(v==unit)exitTries=0; // back in the dog's car: the next unload is a new one
            }
            last=v;
        }
        if(leftCar){
            // Also while the dog is still on its way in: nothing else would unload it once it is seated.
            manualOutside=false;forceEntry=false;
            if(phase==Phase::Approach)cancelEntry(hound,nowMs);
            else if(allowAuto && phase!=Phase::Idle)wantsOut=true;
        }
        wasIn=v.valid();
        if(resume(hound,v,allowAuto))return true;
        switch(phase){
            case Phase::Approach:
                if(!exists(unit) || nowMs>=approachUntil){
                    cancelEntry(hound,nowMs);retryAt=nowMs+4000;say(L"K9 could not reach the car");note("approach timed out");
                    if(++attempts>=6)giveUp();
                    return false;
                }
                if(!allowAuto && !forceEntry){cancelEntry(hound,nowMs);return false;}
                if(nowMs>=retryAt)board(handlerPed,hound,nowMs);
                return phase!=Phase::Idle;
            case Phase::Boarding:{
                // Below, the attachment reads absent (or the car is gone), so cancelEntry() cannot fail to detach.
                if(!exists(unit)){cancelEntry(hound,nowMs);return false;}
                if(inRide(hound)){
                    phase=Phase::Aboard;attempts=0;forceEntry=false;retryAt=0;exitTries=0;
                    say(attached?(seat==0?L"K9 on board | Front placement":L"K9 on board | Rear placement"):L"K9 on board");
                    note("on board");
                    return true;
                }
                // Never displace anyone: a person or prisoner claim on our seat cancels the entry.
                const Ped holder=attached?Ped{}:GET_PED_IN_VEHICLE_SEAT(unit,seat);
                if((exists(holder) && holder!=hound) || k9PrisonerSeat(unit,seat)){
                    note("seat taken");cancelEntry(hound,nowMs);say(L"Seat taken");return false;
                }
                if(nowMs>=deadline){
                    note("entry not confirmed");cancelEntry(hound,nowMs);
                    retryAt=nowMs+(attempts>=3?4000:120);say(L"Entry not confirmed");
                    if(attempts>=6)giveUp();
                    return false;
                }
                return true;
            }
            case Phase::Aboard:
                if(!exists(unit)){if(attached && exists(hound))DETACH_ENTITY(hound,TRUE,TRUE);endSit(hound);forget();say(L"K9 vehicle lost");return false;}
                if(!inRide(hound)){endSit(hound);note("left the vehicle");forget();say(L"Following");return false;}
                if(allowAuto && v.valid() && v!=unit && exitTries<exitLimit)wantsOut=true;
                // An attached dog leaves its seat natively free, so the officer or anyone else can sit there. They keep it.
                if(attached && !wantsOut && exitTries<exitLimit){
                    const Ped holder=GET_PED_IN_VEHICLE_SEAT(unit,seat);
                    if(exists(holder) && holder!=hound){wantsOut=true;note("seat taken by a person");}
                }
                stepSit(hound,nowMs);
                if(wantsOut && nowMs>=retryAt)tryExit(hound,nowMs);
                return true;
            case Phase::Exiting:
                if(outside(hound)){
                    note("outside");forget();say(L"K9 outside");
                    return false;
                }
                if(nowMs>=deadline){
                    // Told to board again and it never left its seat: it simply stays.
                    if(forceEntry && inRide(hound)){phase=Phase::Aboard;forceEntry=false;say(L"K9 on board");note("exit replaced");}
                    else exitFailed(L"Exit not confirmed",nowMs);
                }
                return true;
            case Phase::Idle:break;
        }
        if(k9op::inVehicle(hound) || manualOutside)return false;
        if(!forceEntry && !(allowAuto && v.valid()))return false;
        if(nowMs>=retryAt)board(handlerPed,hound,nowMs);
        return phase!=Phase::Idle;
    }
};

// Track, Contain, Tackle (nonlethal) and the explicit lethal Attack, after Dutch's hunt()/patrol(). The target
// is rechecked every step; on cuffs, an arrest, custody or any loss the hunt ends before another write to them.
struct K9Hunt {
    enum class Mode { None,Track,Contain,Tackle,Hold,Lethal };
    enum class Run { None,Nav,Straight,Lead };
    static constexpr unsigned biteDict=0x1FC41464u,fallDict=0x645B0651u;
    static constexpr unsigned bites[4]{0x65AFECB0u,0x4E524CCCu,0x63F6F811u,0x52ECD5FDu};
    static constexpr ULONGLONG limitMs=150000;
    Ped target{};
    Mode mode=Mode::None;
    uint64_t targetModel=0;
    std::wstring status;
    ULONGLONG started=0,nextTask=0,barkAt=0,chargeEnd=0,stopAt=0,impact=0,animationWait=0,runnerHold=0;
    bool tackleArmed=false,biteRequested=false,fallRequested=false;
    // One playback check per strike.
    Ped striker{};
    ULONGLONG checkAt=0;
    unsigned checkBite=0,checkFall=0,cycle=0,notes=0;
    bool checkTackle=false,checkRetry=false;
    // Pursuit: navigation owns locomotion; no position or velocity writes.
    Run run=Run::None,candidate=Run::None;
    bool recovered=false,wasBlocked=false,straightMissing=false;
    ULONGLONG runStart=0,movingAt=0,inspectAt=0,candidateSince=0;
    Vector3 anchor{},recoverPoint{};

    void note(const char* what){
        if(notes>=48)return; // bounded per hunt
        ++notes;
        char line[176];
        sprintf_s(line,"K9 / hunt / %s",what);
        fleetSample(line);
    }
    bool loaded(unsigned dict){
        if(!k9op::has(CustodyClips::load) || !k9op::has(CustodyClips::ready))return false;
        bool& asked=dict==biteDict?biteRequested:fallRequested;
        if(!asked){vh::invoke<void>(CustodyClips::load,dict);asked=true;}
        return vh::invoke<bool>(CustodyClips::ready,dict);
    }
    void release(){
        if(k9op::has(CustodyClips::drop)){
            if(biteRequested)vh::invoke<void>(CustodyClips::drop,biteDict);
            if(fallRequested)vh::invoke<void>(CustodyClips::drop,fallDict);
        }
        biteRequested=fallRequested=false;
    }
    bool oneShot(Ped who,unsigned dict,unsigned clip,int ms){
        if(!loaded(dict) || !k9op::has(CustodyClips::play))return false;
        CustodyClips::Params arg;
        arg.dict=dict;arg.clip=clip;arg.fadeIn=.07f;arg.fadeOut=.14f;arg.duration=ms;arg.flags=0;arg.secondary=1;
        vh::invoke<void>(CustodyClips::play,who,&arg);
        return true;
    }
    const char* lostReason(Ped handlerPed,Ped hound,ULONGLONG nowMs) const {
        if(!exists(hound) || IS_ENTITY_DEAD(hound) || k9op::hp(hound)<=0)return "K9 down";
        if(!exists(target) || IS_ENTITY_DEAD(target))return "Target down or lost";
        if(k9op::model(target)!=targetModel)return "Target lost";
        if(k9op::hp(target)<=0)return "Target down";
        if(IS_PED_CUFFED(target))return "Suspect cuffed";
        if(IS_PED_BEING_ARRESTED(target)!=0)return "Arrest under way";
        if(!exists(handlerPed) || !closeTo(handlerPed,target,100.f))return "Target out of range";
        if(k9op::inVehicle(target))return "Target in a vehicle";
        if(!k9TargetEligible(handlerPed,target))return "Custody or protected";
        if(nowMs-started>=limitMs)return "Timed out";
        return nullptr;
    }
    // Leaves the target untouched. A finishing bite keeps the dog's clip playing and its dictionary loaded.
    void finish(Ped hound,const char* why,bool bitten){
        if(!bitten && exists(hound) && !k9op::inVehicle(hound))CLEAR_PED_TASKS(hound,TRUE,FALSE);
        char what[96];sprintf_s(what,"end / %s",why);note(what);
        status.assign(why,why+std::strlen(why));
        if(!bitten)release();
        target={};mode=Mode::None;targetModel=0;tackleArmed=false;striker={};
        impact=checkAt=chargeEnd=stopAt=nextTask=0;run=candidate=Run::None;recovered=wasBlocked=false;
    }
    void clear(Ped hound){
        if(target.valid())finish(hound,"Cleared",false);
        release();
    }
    bool start(Action a,Ped hound,Ped quarry,ULONGLONG nowMs){
        Mode next;
        switch(a){
            case Action::K9Track:next=Mode::Track;break;
            case Action::K9Contain:next=Mode::Contain;break;
            case Action::K9Tackle:next=Mode::Tackle;break;
            case Action::K9Attack:next=Mode::Lethal;break;
            default:return false;
        }
        const Ped handlerPed=PLAYER_PED_ID();
        if(!exists(hound) || IS_ENTITY_DEAD(hound) || k9op::inVehicle(hound)){status=L"K9 unavailable";return false;}
        if(!exists(quarry) || quarry==hound || quarry==handlerPed || !IS_PED_HUMAN(quarry) || IS_ENTITY_DEAD(quarry) ||
           k9op::hp(quarry)<=0 || k9op::inVehicle(quarry) || IS_PED_CUFFED(quarry) || IS_PED_BEING_ARRESTED(quarry)!=0 ||
           !k9TargetEligible(handlerPed,quarry) || !closeTo(handlerPed,quarry,100.f)){
            status=L"Invalid target | Aim at a person on foot within 100 m";
            return false;
        }
        // The takedown is still playing on this person: a repeated Tackle must not restart it, and Contain is
        // already what follows it. Attack and Track still take over.
        if(quarry==target && mode==Mode::Hold && checkTackle && nowMs<chargeEnd &&
           (next==Mode::Tackle || next==Mode::Contain))return true;
        // Re-ordering the same runner keeps the running pursuit task (Dutch: no clear on a retap).
        const bool same=quarry==target && run!=Run::None;
        if(target.valid() && quarry!=target)finish(hound,"Retargeted",false);
        if(!same){
            CLEAR_PED_TASKS(hound,TRUE,FALSE);
            started=nowMs;notes=0;barkAt=nowMs;nextTask=chargeEnd=stopAt=impact=checkAt=0;run=Run::None;
            target=quarry;targetModel=k9op::model(quarry);
        }
        mode=next;
        tackleArmed=next==Mode::Tackle;
        if(next==Mode::Tackle || next==Mode::Lethal){animationWait=nowMs+1600;(void)loaded(biteDict);}
        if(next==Mode::Tackle)(void)loaded(fallDict);
        status=next==Mode::Track?L"Tracking":next==Mode::Contain?L"Contain":next==Mode::Tackle?L"Tackle":L"Lethal attack | Recall K9";
        note(next==Mode::Track?"track":next==Mode::Contain?"contain":next==Mode::Tackle?"tackle":"lethal attack");
        return true;
    }
    bool closeEnough(Ped hound,float radius) const {
        return closeTo(hound,target,radius) && !k9op::inVehicle(target) &&
            HAS_ENTITY_CLEAR_LOS_TO_ENTITY(hound,target,TRUE,FALSE)!=FALSE;
    }
    // Stop a runner briefly only inside 3.2 m; bite range is 1.85 m.
    bool contactNow(Ped hound,ULONGLONG nowMs){
        if(!closeEnough(hound,3.2f))return false;
        if(GET_ENTITY_SPEED(target)>1.1f && nowMs>=runnerHold){runnerHold=nowMs+320;k9op::hold(target,750);}
        return closeTo(hound,target,1.85f);
    }
    bool barkNow(Ped hound,ULONGLONG nowMs){
        if(nowMs<barkAt || nowMs<chargeEnd || !k9op::has(k9op::bark))return false;
        vh::invoke<void>(k9op::bark,hound,target,FALSE);
        barkAt=nowMs+2600;nextTask=nowMs+550;run=Run::None;
        return true;
    }
    Run route(Ped hound,Vector3 at) const {
        const Vector3 goal=position(target);
        const float dx=goal.x-at.x,dy=goal.y-at.y,span=std::sqrt(dx*dx+dy*dy);
        if(std::fabs(goal.z-at.z)>1.1f+.12f*span || !HAS_ENTITY_CLEAR_LOS_TO_ENTITY(hound,target,TRUE,FALSE))return Run::Nav;
        if(GET_ENTITY_SPEED(target)>1.1f){
            const Vector3 fv=k9op::ahead(target);
            if(dx*fv.x+dy*fv.y>.65f*span)return Run::Lead;
        }
        return Run::Straight;
    }
    void sprint(Ped hound,Run want,const char* why,ULONGLONG nowMs){
        if(want!=Run::Nav && !straightMissing){
            if(!k9op::has(k9op::straight))straightMissing=true;
            else vh::invoke<void>(k9op::straight,hound,target,Vector3{0.f,want==Run::Lead?5.5f:0.f,0.f},3.f,3600000,0);
        }
        if(want==Run::Nav || straightMissing){
            want=Run::Nav;
            if(k9op::has(k9op::goTo))vh::invoke<void>(k9op::goTo,hound,target,-1,.25f,8.5f);
        }
        run=want;runStart=nowMs;candidate=Run::None;
        char what[64];
        sprintf_s(what,"pursuit %s %s",want==Run::Nav?"nav":want==Run::Lead?"lead":"straight",why);
        note(what);
    }
    void pursue(Ped hound,ULONGLONG nowMs){
        const Vector3 at=position(hound);
        const bool fresh=run==Run::None;
        if(fresh){anchor=at;movingAt=nowMs;recovered=wasBlocked=false;inspectAt=nowMs;runStart=nowMs;}
        if(nowMs>=inspectAt){
            inspectAt=nowMs+60;
            const Run want=straightMissing?Run::Nav:route(hound,at);
            if(fresh)sprint(hound,want,"start",nowMs);
            else if(recovered && wasBlocked && want!=Run::Nav && nowMs-runStart>500){wasBlocked=false;sprint(hound,want,"clear",nowMs);}
            else if(want==run || recovered)candidate=Run::None;
            else if(want!=candidate){candidate=want;candidateSince=nowMs;}
            else if(nowMs-candidateSince>=(want==Run::Nav?120u:240u) && nowMs-runStart>=350)sprint(hound,want,"route",nowMs);
        }
        if(k9op::has(k9op::moveBlend))vh::invoke<void>(k9op::moveBlend,hound,3.f);
        if(k9op::planar2(at,anchor)>.04f){
            anchor=at;movingAt=nowMs;
            if(recovered && k9op::planar2(at,recoverPoint)>2.25f)recovered=false;
        } else if(!recovered && nowMs-movingAt>=480 && nowMs-runStart>=650 && !closeEnough(hound,1.85f)){
            // One recovery per stall; never alternate tasks on a stationary dog.
            recovered=true;recoverPoint=at;wasBlocked=run==Run::Nav && !straightMissing;
            sprint(hound,Run::Nav,"blocked",nowMs);
        }
    }
    // Face the target once at contact, never against a playing clip.
    void face(Ped hound) const {
        if(!k9op::has(k9op::setHeading))return;
        const Vector3 from=position(hound),to=position(target);
        const float dx=to.x-from.x,dy=to.y-from.y,d2=dx*dx+dy*dy;
        if(d2<.25f || d2>7.03f)return;
        const float want=std::atan2(-dx,dy);
        const float delta=std::remainder(want-GET_ENTITY_HEADING(hound),6.283185307f);
        if(std::fabs(delta)>.034906585f)vh::invoke<void>(k9op::setHeading,hound,want); // 2 degrees
    }
    // Dutch's directional fall: side or front/back of the target, moving or standing.
    unsigned fallFor(Ped hound) const {
        const Vector3 tp=position(target),dp=position(hound),fv=k9op::ahead(target);
        const float fwd=fv.x*(dp.x-tp.x)+fv.y*(dp.y-tp.y),right=fv.y*(dp.x-tp.x)-fv.x*(dp.y-tp.y);
        const bool moving=GET_ENTITY_SPEED(target)>1.1f;
        if(std::fabs(right)>std::fabs(fwd))return right>0?(moving?0x238F302Cu:0x8EBBE11Cu):(moving?0xA579CDE0u:0x0E65FE3Du);
        if(fwd<0)return moving?0xF5684151u:0x8FC39A91u;
        return moving?0x7BA88324u:0xF799A192u;
    }
    bool strike(Ped hound,bool takeDown,ULONGLONG nowMs){
        CLEAR_PED_TASKS(hound,TRUE,FALSE);run=Run::None;
        face(hound);
        cycle=(cycle+1)%4;
        const unsigned clip=bites[cycle];
        const bool bit=oneShot(hound,biteDict,clip,1050);
        unsigned fall=0;
        if(takeDown){const unsigned c=fallFor(hound);if(oneShot(target,fallDict,c,1850))fall=c;}
        if(!takeDown && !bit)return false;
        striker=hound;checkAt=nowMs+120;checkBite=bit?clip:0;checkFall=fall;checkTackle=takeDown;checkRetry=false;
        char what[80];sprintf_s(what,"strike %08X sent %d tackle fall %08X",clip,bit?1:0,fall);note(what);
        return true;
    }
    int playingClip(Ped who,unsigned dict,unsigned clip) const {
        if(!clip)return -1;
        if(!k9op::has(CustodyClips::playing) || !exists(who))return 0;
        return vh::invoke<bool>(CustodyClips::playing,who,dict,clip,1) || vh::invoke<bool>(CustodyClips::playing,who,dict,clip,3)?1:0;
    }
    void playback(ULONGLONG nowMs){
        if(!checkAt || nowMs<checkAt)return;
        checkAt=0;
        const int bit=playingClip(striker,biteDict,checkBite);
        if(!checkTackle && bit!=1){
            if(!checkRetry && impact && nowMs<impact){checkRetry=true;checkAt=nowMs+90;return;}
            impact=0;chargeEnd=nowMs+600;nextTask=0;status=L"Bite not confirmed | Retrying";
        }
        char what[64];sprintf_s(what,"playback bite %d fall %d",bit,playingClip(target,fallDict,checkFall));note(what);
    }
    // K9Attack only: bite and damage at contact until the target is down.
    bool lethal(Ped hound,ULONGLONG nowMs){
        if(k9op::inVehicle(target)){
            impact=checkAt=0;
            if(nowMs>=nextTask){k9op::hold(hound,3000);nextTask=nowMs+2000;run=Run::None;}
            return true;
        }
        if(impact){
            if(!closeEnough(hound,2.2f)){impact=checkAt=nextTask=0;note("contact lost");pursue(hound,nowMs);return true;}
            if(checkAt || nowMs<impact)return true;
            impact=0;
            if(!k9op::has(k9op::damage)){finish(hound,"Bite unavailable",false);return false;}
            const int before=k9op::hp(target);
            vh::invoke<void>(k9op::damage,target,10000,0,hound,FALSE,0xF9FBAEBEu);
            const int after=exists(target)?k9op::hp(target):0;
            char what[48];sprintf_s(what,"bite HP %d -> %d",before,after);note(what);
            if(after<=0 || !exists(target) || IS_ENTITY_DEAD(target)){finish(hound,"Target down",true);return false;}
            status=L"Lethal attack | Recall K9";
            return true;
        }
        if(nowMs>=chargeEnd && !loaded(biteDict)){
            if(nowMs>=animationWait){animationWait=nowMs+1600;biteRequested=false;(void)loaded(biteDict);}
        } else if(nowMs>=chargeEnd && contactNow(hound,nowMs)){
            if(strike(hound,false,nowMs)){impact=nowMs+160;chargeEnd=nowMs+860;nextTask=0;return true;}
            biteRequested=false;chargeEnd=nowMs+250;nextTask=0;
        }
        if(!closeEnough(hound,1.85f))pursue(hound,nowMs);
        return true;
    }
    // True while the hunt owns the dog this tick; false once it ended (already cleared).
    bool step(Ped handlerPed,Ped hound,ULONGLONG nowMs){
        if(!target.valid())return false;
        if(const char* why=lostReason(handlerPed,hound,nowMs)){
            const bool bitten=mode==Mode::Lethal && exists(target) && k9op::hp(target)<=0;
            finish(hound,why,bitten);
            return false;
        }
        playback(nowMs);
        if(mode==Mode::Lethal)return lethal(hound,nowMs);
        if(k9op::inVehicle(target)){
            impact=checkAt=0;
            if(nowMs>=nextTask){k9op::hold(hound,3000);nextTask=nowMs+2000;run=Run::None;}
            return true;
        }
        const float apart=distance(position(hound),position(target));
        // Never re-arm a tackle from displacement during a fall or an escape.
        if(mode==Mode::Hold && nowMs>=chargeEnd && apart>2.65f){checkAt=0;mode=Mode::Contain;chargeEnd=nextTask=0;status=L"Contain";note("hold broken / intercept");}
        if(mode==Mode::Contain || mode==Mode::Tackle){
            const bool clipsReady=!tackleArmed || nowMs>=animationWait || (loaded(biteDict) && loaded(fallDict));
            if(!clipsReady){if(!closeEnough(hound,1.85f))pursue(hound,nowMs);return true;}
            if(!contactNow(hound,nowMs)){pursue(hound,nowMs);return true;}
            if(tackleArmed){tackleArmed=false;strike(hound,true,nowMs);chargeEnd=nowMs+1950;}
            mode=Mode::Hold;stopAt=(std::max)(nowMs,chargeEnd>100?chargeEnd-100:0);nextTask=chargeEnd;run=Run::None;
            status=L"Holding until cuffs | Recall to stop";
            note("holding");
        }
        if(mode==Mode::Hold)started=nowMs; // holding until cuffs has no time limit
        if(mode==Mode::Hold && nowMs>=stopAt){k9op::hold(target,900);stopAt=nowMs+600;}
        if(barkNow(hound,nowMs) || nowMs<nextTask || nowMs<chargeEnd)return true;
        if(mode==Mode::Hold || (mode==Mode::Track && apart<=2.4f)){k9op::hold(hound,3000);nextTask=nowMs+2000;run=Run::None;return true;}
        if(k9op::has(k9op::goTo))vh::invoke<void>(k9op::goTo,hound,target,2200,mode==Mode::Track?1.8f:.8f,3.f);
        nextTask=nowMs+1500;run=Run::None;
        return true;
    }
};
