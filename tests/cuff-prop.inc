namespace cuffProbe {
using namespace patrol;
const Object object{599,1};
const Ped other{26,1};
const Object otherObject{600,1};
const Vector3 hand{11,8,4,0};
Vector3 left{11,8,4.128f,0};
bool shownFlag=false,solid=true,nativeCuffs=false,match=true;
bool secondIssue=false,reverseOrder=false,ignoreTurn=false;
unsigned created=0,removed=0;
int bone=9,leftBone=10;
struct Pin {
    bool attached=false;
    unsigned count=0;
    Vector3 shift{},turn{};
    Vector3 at(float along) const {
        // The hand is rotated 90 degrees about world Z. Only the object's
        // X axis is required for the pivot and both ring centres.
        const float sx=std::sin(turn.x),cx=std::cos(turn.x);
        const float sy=std::sin(turn.y),cy=std::cos(turn.y);
        const float sz=std::sin(turn.z),cz=std::cos(turn.z);
        const Vector3 axis=reverseOrder?Vector3{cy*cz,sz,-sy*cz,0}:
            Vector3{cy*cz,cx*sz+sx*sy*cz,sx*sz-cx*sy*cz,0};
        return {hand.x-shift.y-along*axis.y,hand.y+shift.x+along*axis.x,hand.z+shift.z+along*axis.z,0};
    }
} firstPin,secondPin;
uint64_t* respond(){
    std::fill(std::begin(ret),std::end(ret),0);
    auto& pin=args.size() && args[0]==otherObject.a?secondPin:firstPin;
    switch(current){
        case CuffProp::objectCheck:ret[0]=args[0]==CuffProp::cuffsModel;break;
        case CuffProp::objectType:ret[0]=args[0]==object.a || args[0]==otherObject.a;break;
        case CuffProp::model:ret[0]=match?CuffProp::cuffsModel:17;break;
        case 0x436EF97A8B1AA64Cull:ret[0]=nativeCuffs;break;
        case 0x4C80A64DFE011982ull:ret[0]=1;break;
        case 0x3893EDB145357016ull:
            expect(args[0]==civilian.a || args[0]==other.a);
            if(args[2]==style("skel_r_hand"))ret[0]=bone;
            else {expect(args[2]==style("skel_l_hand"));ret[0]=leftBone;}
            break;
        case 0xCB97E35A7D305AF1ull:{
            expect((args[0]==civilian.a || args[0]==other.a) && (args[2]==9 || args[2]==10));
            const auto p=args[2]==9?hand:left;
            std::memcpy(ret,&p,sizeof(p));break;
        }
        case 0x6C660BB25792A0F9ull:{
            auto p=hand;
            if(args[0]==object.a || args[0]==otherObject.a)p=pin.at(0);
            std::memcpy(ret,&p,sizeof(p));break;
        }
        case 0x4F1ED7B7E7660CD7ull:{
            Vector3 point{};std::memcpy(&point,args.data()+2,sizeof(point));
            expect(args.size()==4 && std::abs(std::abs(point.x)-.064f)<.001f && !point.y && !point.z);
            const auto p=pin.at(point.x);
            std::memcpy(ret,&p,sizeof(p));break;
        }
        case 0xD3651963B68394E5ull:{
            expect(args.size()==4 && !pin.turn.x && !pin.turn.z && std::abs(pin.turn.y-1.5708f)<.001f);
            Vector3 point{};std::memcpy(&point,args.data()+2,sizeof(point));
            const auto origin=pin.at(0);
            const Vector3 p{origin.z-point.z,origin.x-point.x,point.y-origin.y,0};
            std::memcpy(ret,&p,sizeof(p));break;
        }
        case CuffProp::collision:solid=args[2]!=0;break;
        case CuffProp::show:shownFlag=args[2]!=0;break;
        case CuffProp::visible:ret[0]=shownFlag;break;
        case 0x54F86920946442C7ull:{
            expect(args.size()==14 && args[0]==(secondIssue?otherObject:object).a &&
                   args[2]==(secondIssue?other:civilian).a && args[4]==9);
            Vector3 offset{},rotation{};
            std::memcpy(&offset,args.data()+5,sizeof(offset));std::memcpy(&rotation,args.data()+7,sizeof(rotation));
            if(!pin.attached){
                expect(!offset.x && !offset.y && std::abs(offset.z-.064f)<.001f);
                expect(!rotation.x && !rotation.z && std::abs(rotation.y-1.5708f)<.001f);
            }
            expect(!solid && shownFlag && args[13]==2);
            pin.shift=offset;
            pin.turn=ignoreTurn?Vector3{0,1.5707963f,0,0}:rotation;
            pin.attached=true;++pin.count;break;
        }
        case 0x6B68FAC1EAB5C3ADull:ret[0]=pin.attached;break;
        case 0x4071352C9B321629ull:{
            expect(pin.attached);pin.attached=false;break;
        }
        case CuffProp::erase:{
            const auto erased=*reinterpret_cast<Object*>(args[0]);
            expect((!firstPin.attached && erased==object) || (!secondPin.attached && erased==otherObject));++removed;break;
        }
        default:return ::call();
    }
    return ret;
}
void run(){
    auto saved=vh::runtime;
    vh::runtime.call=respond;
    vh::runtime.spawnObject=[](uint64_t key,Vector3 at,Object* out)->BOOL{
        expect(key==CuffProp::cuffsModel && distance(at,hand)<.001f);
        ++created;*out=secondIssue?otherObject:object;return TRUE;
    };
    cuffProp.issue(civilian,10);expect(!created);
    nativeCuffs=true;bone=0;cuffProp.issue(civilian,20);expect(!created);
    officer=player;suspect=civilian;stage=Custody::Cuffed;
    bone=9;cuffProp.issue(civilian,30);cuffProp.issue(civilian,40);
    expect(created==1 && firstPin.attached && !cuffProp.verified);
    cuffProp.update(civilian,180);expect(cuffProp.verified);
    const auto initialLeft=left;left.x+=.5f;
    cuffProp.update(civilian,680,true);expect(!shownFlag && nativeCuffs && firstPin.attached);
    left=initialLeft;
    cuffProp.update(civilian,1180,false);expect(shownFlag && nativeCuffs && firstPin.attached);
    cuffProp.checkAt=0;
    setAside();expect(!cuffProp.item.valid() && firstPin.attached && !removed);
    officer=player;suspect=other;stage=Custody::Cuffed;secondIssue=true;
    // A single right-ring success must not count as a two-wrist fit.
    left={11.6f,8,4,0};
    cuffProp.issue(other,190);cuffProp.update(other,340);
    expect(!cuffProp.verified && firstPin.attached && secondPin.attached && created==2);
    left={11.11f,8.024f,4.055f,0};
    cuffProp.update(other,840);
    left.x=10.89f;
    cuffProp.update(other,1340);expect(secondPin.count==1);
    cuffProp.update(other,1840);expect(secondPin.count==2 && !cuffProp.verified);
    cuffProp.update(other,1990);
    expect(cuffProp.verified && distance(secondPin.at(.064f),hand)<.005f && distance(secondPin.at(-.064f),left)<.005f);
    expect(firstPin.count==1 && created==2);
    expect(selectPrisoner(civilian,player) && cuffProp.item==object);
    expect(waitingFor(other) && waitingFor(other)->prop.item==otherObject);
    reset();expect(!firstPin.attached && secondPin.attached && removed==1);
    expect(selectPrisoner(other,player) && cuffProp.item==otherObject);
    expect(cuffProp.verified);
    reset();expect(!secondPin.attached && removed==2);secondIssue=false;
    cuffProp.issue(civilian,200);firstPin.attached=false;
    cuffProp.update(civilian,400);expect(!cuffProp.item.valid() && removed==3);
    leftBone=0;
    cuffProp.issue(civilian,410);cuffProp.update(civilian,560);
    expect(!cuffProp.verified && firstPin.attached && distance(firstPin.at(.064f),hand)<.001f);
    cuffProp.clear(civilian);leftBone=10;
    for(bool ignored:{false,true}){
        reverseOrder=true;ignoreTurn=ignored;
        const auto before=firstPin.count;
        cuffProp.issue(civilian,600);
        for(auto tick:{750,1250,1400,1550,1700,2200})cuffProp.update(civilian,tick);
        expect(firstPin.count==before+(ignored?4u:3u) && cuffProp.verified==!ignored);
        expect(firstPin.attached && distance(firstPin.at(.064f),hand)<.005f);
        cuffProp.clear(civilian);
    }
    expect(created==6 && removed==6);
    // Test #3 measured 169 mm between hands and 22/19 mm ring gaps.
    // Simulate the small pivot error as well as the span limits.
    reverseOrder=false;ignoreTurn=false;
    for(const float width:{.169f,.227f,.229f}){
        const auto before=firstPin.count;
        left={hand.x+width,hand.y,hand.z,0};
        cuffProp.issue(civilian,2300);
        cuffProp.update(civilian,2450);
        cuffProp.update(civilian,2950);
        if(width==.169f)firstPin.shift.y-=.0015f;
        cuffProp.update(civilian,3100);
        cuffProp.update(civilian,3600);
        if(width<.228f){
            expect(firstPin.count==before+2 && cuffProp.verified && cuffProp.fit==CuffProp::Fit::Settled);
            const float error=width==.169f?.0015f:0.f;
            expect(std::abs(distance(firstPin.at(.064f),hand)-((width-.128f)*.5f+error))<.0001f);
            expect(std::abs(distance(firstPin.at(-.064f),left)-((width-.128f)*.5f-error))<.0001f);
        }else{
            expect(firstPin.count==before+1 && !cuffProp.verified && distance(firstPin.at(.064f),hand)<.001f);
        }
        cuffProp.clear(civilian);
    }
    expect(created==9 && removed==9);
    cuffProp.issue(civilian,410);match=false;
    cuffProp.clear(civilian);expect(removed==9); // handle now points to another model
    // Test 13. Settle at 169 mm, then hold a new plausible span. With the prop
    // fixed at 215 mm, widths of 150-195 mm leave it off centre.
    match=true;secondIssue=false;reverseOrder=false;ignoreTurn=false;
    officer=player;suspect=civilian;stage=Custody::Cuffed;
    const auto widthAt=[](float w){left={hand.x+w,hand.y,hand.z,0};};
    const auto centred=[](const Pin& pin,float w){
        const float share=std::abs(w-.128f)*.5f;
        return std::abs(distance(pin.at(.064f),hand)-share)<.001f && std::abs(distance(pin.at(-.064f),left)-share)<.001f;
    };
    // Test 10: why a settled fit that no longer fits is kept, once per gate per settled fit.
    const auto heldLines=[](const char* why){
        unsigned n=0;
        for(const auto& s:fleetSamples)if(s.find("settled fit off / ")!=std::string::npos && s.find(why)!=std::string::npos)++n;
        return n;
    };
    const auto before=firstPin.count;
    widthAt(.169f);
    cuffProp.issue(civilian,5000);
    for(ULONGLONG t:{5150,5650,5800})cuffProp.update(civilian,t);
    expect(cuffProp.fit==CuffProp::Fit::Settled && cuffProp.verified && firstPin.count==before+2 && centred(firstPin,.169f));
    expect(!heldLines("refit cooldown / hands 0.215")); // a fit that holds explains nothing
    // Within the cooldown a changed pose is only logged (the cooldown named once, not every tick).
    widthAt(.215f);
    for(ULONGLONG t=6300;t<9800;t+=500)cuffProp.update(civilian,t);
    expect(!cuffProp.verified && firstPin.count==before+2 && !cuffProp.refits);
    expect(heldLines("refit cooldown / hands 0.215")==1);
    // The same width for refitSettle starts one bounded remeasurement.
    cuffProp.update(civilian,9800);cuffProp.update(civilian,10300);
    expect(firstPin.count==before+2 && !cuffProp.refits);
    cuffProp.update(civilian,10800);
    expect(cuffProp.refits==1 && cuffProp.fit==CuffProp::Fit::Measure && firstPin.count==before+3);
    for(ULONGLONG t:{10950,11450,11600})cuffProp.update(civilian,t);
    expect(cuffProp.fit==CuffProp::Fit::Settled && cuffProp.verified && firstPin.count==before+4 && centred(firstPin,.215f));
    // Transient hands beyond the 10 cm mismatch, then alternating walking
    // widths. Both are off centre, neither holds long enough to refit.
    widthAt(.398f);
    for(ULONGLONG t=16100;t<=18100;t+=500)cuffProp.update(civilian,t);
    for(unsigned i=0;i<8;++i){widthAt(i%2?.190f:.160f);cuffProp.update(civilian,18600+500ull*i);}
    expect(!cuffProp.verified && cuffProp.refits==1 && firstPin.count==before+4 && cuffProp.fit==CuffProp::Fit::Settled);
    expect(heldLines("span implausible / hands 0.398")==1 && heldLines("pose not stable")==1);
    // The per-prop budget stops further refits.
    cuffProp.refits=CuffProp::maxRefits;
    widthAt(.170f);
    for(ULONGLONG t=22600;t<=25100;t+=500)cuffProp.update(civilian,t);
    expect(firstPin.count==before+4 && cuffProp.refits==CuffProp::maxRefits);
    expect(heldLines("refit budget used")==1);
    cuffProp.refits=1;
    // A refit whose pose becomes unusable restores the previous centred fit.
    for(ULONGLONG t:{25600,26100,26600})cuffProp.update(civilian,t);
    expect(cuffProp.refits==2 && cuffProp.fit==CuffProp::Fit::Measure && firstPin.count==before+5);
    widthAt(.398f);
    for(ULONGLONG t=26750;t<=29750;t+=500)cuffProp.update(civilian,t);
    expect(cuffProp.fit==CuffProp::Fit::Settled && firstPin.count==before+6 && cuffProp.refits==2);
    widthAt(.215f);cuffProp.update(civilian,30250);
    expect(cuffProp.verified && centred(firstPin,.215f));
    // Two holders. Refitting the active prisoner leaves the waiting one alone.
    setAside();
    expect(!cuffProp.item.valid() && waitingFor(civilian) && waitingFor(civilian)->prop.refits==2);
    const auto firstBefore=firstPin.count,secondBefore=secondPin.count;
    officer=player;suspect=other;stage=Custody::Cuffed;secondIssue=true;
    cuffProp.issue(other,31000);
    for(ULONGLONG t:{31150,31650,31800})cuffProp.update(other,t);
    expect(cuffProp.item==otherObject && cuffProp.verified && secondPin.count==secondBefore+2 && centred(secondPin,.215f));
    widthAt(.170f);
    for(ULONGLONG t=35800;t<=36800;t+=500)cuffProp.update(other,t);
    for(ULONGLONG t:{36950,37450,37600})cuffProp.update(other,t);
    expect(cuffProp.refits==1 && cuffProp.verified && secondPin.count==secondBefore+4 && centred(secondPin,.170f));
    expect(firstPin.attached && firstPin.count==firstBefore && waitingFor(civilian)->prop.refits==2);
    expect(selectPrisoner(civilian,player) && cuffProp.item==object && cuffProp.refits==2);
    expect(waitingFor(other) && waitingFor(other)->prop.item==otherObject && waitingFor(other)->prop.refits==1);
    reset();expect(!firstPin.attached && secondPin.attached);
    expect(selectPrisoner(other,player) && cuffProp.item==otherObject && cuffProp.refits==1);
    // Test 12 logged stable 234-236 mm spans after an earlier confirmed fit.
    widthAt(.236f);
    for(ULONGLONG t:{41600,42100,42600,42750,43250,43400})cuffProp.update(other,t);
    expect(cuffProp.refits==2 && cuffProp.verified && centred(secondPin,.236f));
    widthAt(.291f);
    for(ULONGLONG t=47500;t<=49500;t+=500)cuffProp.update(other,t);
    expect(!cuffProp.verified && cuffProp.refits==2 && secondPin.count==secondBefore+6);
    reset();expect(!secondPin.attached);secondIssue=false;
    // Test 10 follow-up: 2 s after a good fit, plausible hands (.054 m) left the left ring ~.14 m off.
    // Within the cooldown: a transient implausible span is still ignored; a stable far-off ring refits.
    cuffProp.clear(civilian);
    officer=player;suspect=civilian;stage=Custody::Cuffed;
    const auto farBefore=firstPin.count;
    widthAt(.169f);
    cuffProp.issue(civilian,60000);
    for(ULONGLONG t:{60150,60650,60800})cuffProp.update(civilian,t);
    expect(cuffProp.fit==CuffProp::Fit::Settled && cuffProp.verified && !cuffProp.refits && firstPin.count==farBefore+2);
    widthAt(.398f);
    for(ULONGLONG t:{61300,61800})cuffProp.update(civilian,t);
    expect(!cuffProp.refits && firstPin.count==farBefore+2);
    widthAt(.040f); // left ring .1485 -> .040: .109 m off, mismatch .088
    for(ULONGLONG t:{62300,62800})cuffProp.update(civilian,t);
    expect(!cuffProp.refits && firstPin.count==farBefore+2); // waits refitSettle for a stable width
    cuffProp.update(civilian,63300); // before settledAt + refitCooldown (64800)
    expect(cuffProp.refits==1 && cuffProp.fit==CuffProp::Fit::Measure && firstPin.count==farBefore+3);
    for(ULONGLONG t:{63450,63950,64100})cuffProp.update(civilian,t);
    expect(cuffProp.fit==CuffProp::Fit::Settled && cuffProp.verified && firstPin.count==farBefore+4 && centred(firstPin,.040f));
    // A near-off ring (.059 m) inside the cooldown still waits for it.
    widthAt(.100f);
    for(ULONGLONG t=64600;t<=67600;t+=500)cuffProp.update(civilian,t);
    expect(cuffProp.refits==1 && !cuffProp.verified && firstPin.count==farBefore+4);
    // Same cleanup as the earlier cases: custody reset, ring removed, no officer/suspect/Cuffed left for later tests.
    reset();
    expect(!firstPin.attached && !cuffProp.item.valid() && stage==Custody::None && !officer.valid() && !suspect.valid());
    // Hidden in the seat after a centred fit, then on foot at another plausible width. The prop still
    // holds the two-ring attachment, so it must refit from there, not wait as an unmeasured right pin.
    officer=player;suspect=civilian;stage=Custody::Cuffed;
    const auto seatBefore=firstPin.count;
    widthAt(.215f);
    cuffProp.issue(civilian,70000);
    for(ULONGLONG t:{70150,70650,70800})cuffProp.update(civilian,t);
    expect(cuffProp.fit==CuffProp::Fit::Settled && cuffProp.verified && firstPin.count==seatBefore+2);
    widthAt(.398f);
    cuffProp.update(civilian,71300,true);expect(!shownFlag && !cuffProp.verified);
    widthAt(.170f);
    for(ULONGLONG t=71800;t<=75800;t+=500)cuffProp.update(civilian,t);
    expect(shownFlag && cuffProp.refits==1 && firstPin.count==seatBefore+3);
    for(ULONGLONG t:{75950,76450,76600})cuffProp.update(civilian,t);
    expect(cuffProp.fit==CuffProp::Fit::Settled && cuffProp.verified && firstPin.count==seatBefore+4 && centred(firstPin,.170f));
    reset();expect(!firstPin.attached && stage==Custody::None);
    vh::runtime=saved;
    puts("PASS. Both cuff rings, 169 mm replay, spacing limits, stable pose, rotation readback, right-hand fallback, two prisoners and cleanup.");
    puts("PASS. Test 13 refit after a stable pose change, cooldown, transient and walking poses, refit budget, restore on failed refit and two independent holders.");
    puts("PASS. Test 10 settled-fit diagnostics: cooldown, implausible span, unstable pose and spent budget each named once.");
    puts("PASS. Test 10 follow-up: a stable ring >10 cm off refits inside the cooldown; transient spans and near-off rings still wait.");
}
}
