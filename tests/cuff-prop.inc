namespace cuffProbe {
using namespace patrol;
const Object object{599,1};
const Ped other{26,1};
const Object otherObject{600,1};
const Vector3 hand{11,8,4,0};
bool bound=false,shownFlag=false,solid=true,nativeCuffs=false,match=true;
bool otherBound=false,secondIssue=false;
unsigned created=0,removed=0;
int bone=9;
uint64_t* respond(){
    std::fill(std::begin(ret),std::end(ret),0);
    switch(current){
        case CuffProp::objectCheck:ret[0]=args[0]==CuffProp::cuffsModel;break;
        case CuffProp::objectType:ret[0]=args[0]==object.a || args[0]==otherObject.a;break;
        case CuffProp::model:ret[0]=match?CuffProp::cuffsModel:17;break;
        case 0x436EF97A8B1AA64Cull:ret[0]=nativeCuffs;break;
        case 0x3893EDB145357016ull:
            expect((args[0]==civilian.a || args[0]==other.a) && args[2]==style("skel_r_hand"));ret[0]=bone;break;
        case 0xCB97E35A7D305AF1ull:expect((args[0]==civilian.a || args[0]==other.a) && args[2]==9);[[fallthrough]];
        case 0x6C660BB25792A0F9ull:{
            auto p=hand;
            if(args[0]==object.a || args[0]==otherObject.a)p.z+=.064f;
            std::memcpy(ret,&p,sizeof(p));break;
        }
        case 0x4F1ED7B7E7660CD7ull:{
            Vector3 point{};std::memcpy(&point,args.data()+2,sizeof(point));
            expect(args.size()==4 && std::abs(point.x-.064f)<.001f && !point.y && !point.z);
            std::memcpy(ret,&hand,sizeof(hand));break;
        }
        case CuffProp::collision:solid=args[2]!=0;break;
        case CuffProp::show:shownFlag=args[2]!=0;break;
        case CuffProp::visible:ret[0]=shownFlag;break;
        case 0x54F86920946442C7ull:{
            expect(args.size()==14 && args[0]==(secondIssue?otherObject:object).a &&
                   args[2]==(secondIssue?other:civilian).a && args[4]==9);
            Vector3 offset{},rotation{};
            std::memcpy(&offset,args.data()+5,sizeof(offset));std::memcpy(&rotation,args.data()+7,sizeof(rotation));
            // A ring must surround the wrist. The chain pivot sits outside it.
            expect(!offset.x && !offset.y && std::abs(offset.z-.064f)<.001f);
            expect(!rotation.x && !rotation.z && std::abs(rotation.y-1.5708f)<.001f && args[13]==2);
            auto& attachedProp=secondIssue?otherBound:bound;
            expect(!solid && shownFlag && !attachedProp);attachedProp=true;break;
        }
        case 0x6B68FAC1EAB5C3ADull:ret[0]=args[0]==object.a?bound:otherBound;break;
        case 0x4071352C9B321629ull:{
            auto& attachedProp=args[0]==object.a?bound:otherBound;
            expect(attachedProp);attachedProp=false;break;
        }
        case CuffProp::erase:{
            const auto erased=*reinterpret_cast<Object*>(args[0]);
            expect((!bound && erased==object) || (!otherBound && erased==otherObject));++removed;break;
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
    expect(created==1 && bound && !cuffProp.verified);
    cuffProp.update(civilian,180);expect(cuffProp.verified);
    setAside();expect(!cuffProp.item.valid() && bound && !removed);
    officer=player;suspect=other;stage=Custody::Cuffed;secondIssue=true;
    cuffProp.issue(other,190);cuffProp.update(other,340);
    expect(cuffProp.verified && bound && otherBound && created==2);
    expect(selectPrisoner(civilian,player) && cuffProp.item==object);
    expect(waitingFor(other) && waitingFor(other)->prop.item==otherObject);
    reset();expect(!bound && otherBound && removed==1);
    expect(selectPrisoner(other,player) && cuffProp.item==otherObject);
    reset();expect(!otherBound && removed==2);secondIssue=false;
    cuffProp.issue(civilian,200);bound=false;
    cuffProp.update(civilian,400);expect(!cuffProp.item.valid() && removed==3);
    cuffProp.issue(civilian,410);match=false;
    cuffProp.clear(civilian);expect(removed==3); // handle now points to another model
    vh::runtime=saved;
    puts("PASS. Cuff ring offset, two independent prisoners, attachment, retention, cleanup and stale handle safety.");
}
}
