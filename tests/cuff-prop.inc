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
    cuffProp.issue(civilian,410);match=false;
    cuffProp.clear(civilian);expect(removed==6); // handle now points to another model
    vh::runtime=saved;
    puts("PASS. Both cuff rings, stable pose, rotation readback, right-hand fallback, two prisoners and cleanup.");
}
}
