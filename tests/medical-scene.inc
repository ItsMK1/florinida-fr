namespace medical_test {
bool ignoreTreatment=false,shoulderOnly=false,flatShoulder=false,obstacle=false,useCrewPosition=false;
bool route1=false;
Vector3 crewAt{};float ambulanceSpeed=0;int brakeOrders=0,walkOrders=0;
uint64_t* invoke() {
    if((route1 || flatShoulder) && current==0x34DBCCABDC3002B3ull){
        std::fill(std::begin(ret),std::end(ret),0);
        if(route1){
            Vector3 p{};memcpy(&p,args.data(),sizeof(p));p.z=5.6f;
            *reinterpret_cast<Vector3*>(args[2])=p;
            *reinterpret_cast<float*>(args[3])=std::atan2(-.352f,-.936f);ret[0]=1;
        }
        return ret;
    }
    if(current==0x61CD95DFD9F4170Full){++brakeOrders;return ret;}
    if(current==0x5ACC207E04945AEFull && args[0]==car.a){memcpy(ret,&ambulanceSpeed,sizeof(ambulanceSpeed));return ret;}
    if(current==patrol::Responders::approach){++walkOrders;return ret;}
    if(flatShoulder && current==0x9CE61954D5D63565ull){
        *reinterpret_cast<float*>(args.at(2))=4.f;reinterpret_cast<float*>(args.at(3))[2]=1.f;ret[0]=1;return ret;
    }
    if((flatShoulder || shoulderOnly) && current==patrol::Responders::occupiedAt && args[6]){ret[0]=obstacle;return ret;}
    if(flatShoulder && current==patrol::Responders::onRoad){ret[0]=0;return ret;}
    if(shoulderOnly && (current==0x34DBCCABDC3002B3ull || current==0x9CE61954D5D63565ull ||
       current==patrol::Responders::onRoad || current==patrol::TrafficStop::roadSide)) {
        std::fill(std::begin(ret),std::end(ret),0);
        if(current==patrol::TrafficStop::roadSide) {
            // World-space shoulder of a simulated street past the side of the forecourt.
            Vector3 p{};memcpy(&p,args.data(),sizeof(p));
            const float street=patrol::PriorityScene::arrowForecourt.x+24.f;
            if(std::abs(p.x-street)<5.f) {
                p.x=street;p.z=3.4f;
                *reinterpret_cast<Vector3*>(args.at(3))=p;ret[0]=1;
            }
        }
        return ret;
    }
    if(current==patrol::MedicalScene::setHealth && ignoreTreatment && args[2]==100) {
        std::fill(std::begin(ret),std::end(ret),0);return ret;
    }
    if(current==0x6C660BB25792A0F9 && args[0]==unitDriver.a) {
        std::fill(std::begin(ret),std::end(ret),0);const auto& p=useCrewPosition?crewAt:officerPosition;memcpy(ret,&p,sizeof(p));return ret;
    }
    return responder_test::invoke();
}
}

static void exerciseMedicalScene() {
    using namespace patrol;
    const auto before=vh::runtime;
    vh::runtime.call=medical_test::invoke;
    priorityTest=true;unitTest=true;deadSubject=false;alive=true;officerDriving=false;unitRouteCount=0;
    ignoreSeatWrite=false;padOccupied=false;modelLoaded=true;occupied=-2;seated={};
    responder_test::aboard=false;responder_test::refuseSeat=false;
    vh::runtime.spawn=[](uint64_t key,Vector3 p,float,Vehicle* out)->BOOL {
        spawnedModel=key;responder_test::pairSpawned=false;responder_test::partnerSeat=-2;padPosition=p;*out=car;return TRUE;
    };
    vh::runtime.spawnPed=[](uint64_t key,Vector3 spot,float,Ped* out)->BOOL {
        if(key==Responders::types[2].crew) { responder_test::crewModel=key; *out=responder_test::pairSpawned?responder_test::partner:unitDriver;if(!responder_test::pairSpawned){medical_test::crewAt=spot;medical_test::useCrewPosition=true;}responder_test::pairSpawned=true; }
        else {actorSpots[0]=spot;*out=civilian;responder_test::patientHealth=100;}
        return TRUE;
    };
    const auto* event=townStopById("KL-MED");
    expect(event && event->incident==Incident::Medical);
    sync(true,event->id,event->destination,true);
    const auto assignment=desired.assignment;
    PriorityScene incident;Responders service;
    officerPosition=PriorityScene::arrowForecourt;officerPosition.y+=101;
    incident.update(desired,shift,player);
    expect(!incident.started && !medicalScene.patient.valid());
    expect(service.request(Action::RequestEMS,player,shift,appearanceReady).find(L"marked patient")!=std::wstring::npos);
    officerPosition.y-=1;incident.update(desired,shift,player);
    expect(incident.started && medicalScene.patient==civilian && !incidentPeds[0].valid());
    expect(responder_test::patientHealth==75 && incidentStatus("KL-MED").spawnMetres==100 &&
           !incidentStatus("KL-MED").finished && incident.markers[0].label=="Medical patient");
    officerPosition={-2138.640f,-5226.410f,4.1f};
    medicalScene.confirmTreatment(unitDriver,assignment,shift,0);
    medicalScene.confirmTreatment(civilian,assignment+1,shift,0);
    medicalScene.confirmTreatment(civilian,assignment,shift,75);
    incident.update(desired,shift,player);
    expect(!incidentStatus("KL-MED").finished);
    medical_test::route1=true;
    auto& ambulance=service.units[2];
    const int beforeRoad=unitRouteCount;const auto beforeSiren=responder_test::sirenOn;
    expect(service.request(Action::RequestEMS,player,shift,appearanceReady).find(L"approaching Arrow Gas on Route 1")!=std::wstring::npos);
    expect(ambulance.forecourtRoute && ambulance.phase==Responders::Phase::EnRoute && responder_test::aboard &&
           distance(ambulance.curb,padPosition)>=35.f && unitRouteCount==beforeRoad+1 && responder_test::sirenOn==beforeSiren+1);
    padPosition=Responders::roadOffset(ambulance.curb,{.352f,-.936f},-19.f);
    medical_test::ambulanceSpeed=13;const int beforeBrake=medical_test::brakeOrders;
    service.nextTick=0;service.update(player,true,shift);
    expect(ambulance.phase==Responders::Phase::Parking && medical_test::brakeOrders==beforeBrake+1 && responder_test::aboard);
    medical_test::ambulanceSpeed=0;service.nextTick=0;service.update(player,true,shift);
    expect(!responder_test::aboard && !ambulance.aided);
    // Patient streams out after the paramedic gets out. Keep both crew members
    // in the world, confirm boarding, then release the moving ambulance.
    service.nextTick=0;service.update(player,true,shift);
    expect(ambulance.phase==Responders::Phase::Working && service.treating(civilian));
    const auto removed=responder_test::crewRemovals,deleted=responder_test::carRemovals;
    const auto released=responder_test::carReleases,departed=responder_test::wanderOrders;
    alive=false;service.nextTick=0;service.update(player,true,shift);
    expect(ambulance.phase==Responders::Phase::Boarding && !ambulance.aided &&
           !service.treating(civilian) && ambulance.car==car && !ambulance.contactMarker.id);
    service.nextTick=0;service.update(player,true,shift);
    expect(ambulance.phase==Responders::Phase::Departing && responder_test::wanderOrders==departed);
    padPosition.x+=20.f;service.nextTick=0;service.update(player,true,shift);
    expect(!ambulance.car.valid() && responder_test::wanderOrders==departed+1 && responder_test::carReleases==released+1 &&
           responder_test::crewRemovals==removed && responder_test::carRemovals==deleted);
    alive=true;responder_test::aboard=false;responder_test::partnerSeat=-2;
    medical_test::route1=false;
    medical_test::shoulderOnly=true;
    expect(service.request(Action::RequestEMS,player,shift,appearanceReady).find(L"Route 1 approach unavailable")!=std::wstring::npos);
    medical_test::shoulderOnly=false;
    expect(std::abs(ambulance.curb.x-(PriorityScene::arrowForecourt.x+24.f))<.1f &&
           distance(ambulance.curb,padPosition)<.1f && !responder_test::aboard);
    expect(ambulance.phase==Responders::Phase::Working && ambulance.focus==civilian && ambulance.medicalAssignment==assignment);
    expect(medical_test::walkOrders>0 && responder_test::patientHealth==75 && !ambulance.aided);
    medical_test::crewAt=ambulance.scene;ambulance.nextTask=0;
    medical_test::ignoreTreatment=true;service.nextTick=0;service.update(player,true,shift);
    incident.update(desired,shift,player);expect(!ambulance.aided && !incidentStatus("KL-MED").finished);
    medical_test::ignoreTreatment=false;ambulance.nextTask=0;service.nextTick=0;service.update(player,true,shift);
    {
        // Full health after the medic's aid is not a recovery without EMS. The call reads the live units.
        const auto idle=responders.units[2];responders.units[2]=ambulance;
        incident.update(desired,shift,player);responders.units[2]=idle;
    }
    expect(!ambulance.aided && medicalScene.outcome==MedicalScene::Outcome::Waiting);
    secondLook(ambulance);ambulance.nextTask=0;service.nextTick=0;service.update(player,true,shift);
    incident.update(desired,shift,player);
    expect(ambulance.aided && responder_test::patientHealth==100 && medicalScene.outcome==MedicalScene::Outcome::Treated);
    expect(incidentStatus("KL-MED").finished && !incident.markers[0].id);
    sync(true,nullptr,{});incident.update(desired,shift,player);service.update(player,false,shift);
    expect(!medicalScene.patient.valid());
    sync(true,event->id,event->destination,true);officerPosition.y+=10;incident.update(desired,shift,player);
    expect(incident.started && desired.assignment!=assignment);
    medicalScene.confirmTreatment(civilian,assignment,shift,0);
    expect(medicalScene.outcome==MedicalScene::Outcome::Waiting);
    medical_test::flatShoulder=true;
    Vector3 parking{};float heading=0.f;
    medical_test::obstacle=true;
    expect(!Responders::ambulanceParking(player,actorSpots[0],parking,heading));
    const int blockedDrives=unitRouteCount;
    expect(service.request(Action::RequestEMS,player,shift,appearanceReady).find(L"staging blocked")!=std::wstring::npos && !service.units[2].car.valid() && unitRouteCount==blockedDrives);
    medical_test::obstacle=false;
    expect(Responders::ambulanceParking(player,actorSpots[0],parking,heading));
    const int drives=unitRouteCount;
    expect(service.request(Action::RequestEMS,player,shift,appearanceReady).find(L"dispatched")!=std::wstring::npos);
    expect(service.units[2].phase==Responders::Phase::Working && unitRouteCount==drives &&
           distance(service.units[2].curb,officerPosition)>=9.f && !responder_test::aboard);
    service.nextTick=0;service.update(player,true,shift);
    medical_test::useCrewPosition=true;
    service.nextTick=0;service.update(player,true,shift);
    expect(service.units[2].phase==Responders::Phase::Working && !service.units[2].aided);
    service.units[2].lastFootProgress=GetTickCount64()-41000;service.units[2].nextTask=0;
    service.nextTick=0;service.update(player,true,shift);
    // A blocked route leaves the call open and the crew must return, not vanish.
    expect(service.units[2].car.valid() && service.units[2].phase==Responders::Phase::Boarding &&
           !service.units[2].aided && !service.treating(civilian) && medicalScene.outcome==MedicalScene::Outcome::Waiting);
    Responders::finish(service.units[2]);
    // A health change between assessment and treatment is a natural recovery.
    // Stand down immediately even if the medic's next action is still pending.
    expect(service.request(Action::RequestEMS,player,shift,appearanceReady).find(L"dispatched")!=std::wstring::npos);
    medical_test::crewAt=ambulance.scene;ambulance.nextTask=0;service.nextTick=0;service.update(player,true,shift);
    expect(ambulance.beforeAid==75 && ambulance.assessment && !ambulance.aided);
    responder_test::patientHealth=100;incident.update(desired,shift,player);
    expect(medicalScene.outcome==MedicalScene::Outcome::Recovered);
    service.nextTick=0;service.update(player,true,shift);
    expect(ambulance.phase==Responders::Phase::Boarding && ambulance.car==car &&
           !ambulance.aided && !service.treating(civilian) && medicalScene.outcome==MedicalScene::Outcome::Recovered);
    Responders::finish(ambulance);
    sync(true,nullptr,{});incident.update(desired,shift,player);
    sync(true,event->id,event->destination,true);incident.update(desired,shift,player);
    expect(incident.started && medicalScene.outcome==MedicalScene::Outcome::Waiting);
    medical_test::useCrewPosition=false;medical_test::flatShoulder=false;
    deadSubject=true;incident.update(desired,shift,player);
    expect(incidentStatus("KL-MED").finished && medicalScene.outcome==MedicalScene::Outcome::Died);
    deadSubject=false;sync(false,nullptr,{});incident.update(desired,shift,player);
    vh::runtime=before;priorityTest=false;unitTest=false;
    puts("Medical assist: confirmed aid, missing patient departure, natural recovery during assessment and death disposition passed.");
}
