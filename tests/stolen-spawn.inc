        {
            // Short obstructions should preserve the exact surveyed location.
            // Also simulate a streaming failure after the lane clears.
            const auto previousSpawn=vh::runtime.spawn;
            const auto previousCall=vh::runtime.call;
            const auto previousPosition=officerPosition,previousPad=padPosition;
            const auto previousModel=spawnedModel;
            const auto previousSeat=occupied;
            const auto previousDriver=seated;
            static unsigned attempts;
            static uint64_t selectedModel;
            static bool requested,released,diversion,upperDeck;
            static unsigned laneReads;
            static unsigned alarmState,alarmStarts,alarmLookups;
            static float spawnHeading,laneOffset;
            static Vector3 parkedAhead;
            static bool jammed;
            parkedAhead={};jammed=false;
            static Vector3 streamedAt;
            vh::runtime.call=[]()->uint64_t* {
                if(current==getPart && args[2]==PriorityScene::alarmSlot){
                    expect(args[0]==car.a && seated==civilian && occupied==-1);
                    ++alarmLookups;ret[0]=alarmState?0x1a0723f2u:0;return ret;
                }
                if(current==PriorityScene::alarmActive){ret[0]=alarmState==2 || alarmStarts;return ret;}
                if(current==PriorityScene::startAlarm){
                    expect(args.size()==2 && args[0]==car.a && args[1]==car.b && alarmState==1);
                    ++alarmStarts;return ret;
                }
                if(current==FleetModel::request && args[0]==selectedModel) requested=true;
                if(current==FleetModel::release && args[0]==selectedModel) released=true;
                if(current==0xBC7CEFEA7DA35C12ull && (jammed || parkedAhead.z)){
                    Vector3 where{};float range=0;memcpy(&where,args.data(),12);memcpy(&range,&args[2],4);
                    if(jammed && range<3.f){ret[0]=1;return ret;}
                    if(parkedAhead.z && std::hypot(where.x-parkedAhead.x,where.y-parkedAhead.y)<range+1.f){ret[0]=1;return ret;}
                }
                if(current==0x9D5FCC36F5C8DF0Eull) memcpy(&streamedAt,args.data(),sizeof(streamedAt));
                if(diversion && current==0x34DBCCABDC3002B3ull){
                    auto result=call();
                    ++laneReads;
                    if(result[0]) {
                        auto& probe=*reinterpret_cast<Vector3*>(args.at(2));
                        if(upperDeck) probe.z+=8.f;
                        if(laneOffset>0.f) probe={padBlocker.x,padBlocker.y+laneOffset,padBlocker.z,0};
                        *reinterpret_cast<float*>(args.at(3))=1.75f;
                    }
                    return result;
                }
                return call();
            };
            vh::runtime.spawn=[](uint64_t model,Vector3 point,float heading,Vehicle* out)->BOOL {
                spawnedModel=model; padPosition=point; spawnHeading=heading;
                if(++attempts==1 && !diversion) return FALSE;
                *out=car; return TRUE;
            };
            pursuitRoad=true;
            for(const auto& site:dispatchSites::sites) for(unsigned carIndex=0;carIndex<stolen::cars.size();++carIndex) {
                const Vector3 surveyed{site.point.x,site.point.y,site.z,0};
                selectedModel=stolen::cars[carIndex].model;
                attempts=0; requested=released=false; streamedAt={};
                alarmLookups=alarmStarts=0;alarmState=carIndex%3;
                createdActors.clear(); occupied=-2; seated={};
                officerPosition={site.point.x+226.f,site.point.y,site.z+6.f,0};
                sync(true,"KL-PURSUIT",site.point,true,false,carIndex,1);
                incident.update(desired,shift,player);
                expect(!requested && !attempts);
                officerPosition.x=site.point.x+225.f;
                incident.update(desired,shift,player);
                expect(requested && !released && distance(streamedAt,surveyed)<.001f && attempts==0);
                officerPosition.x=site.point.x+151.f;
                incident.update(desired,shift,player);
                expect(!attempts && !incident.started);
                officerPosition.x=site.point.x+150.f;
                padBlocker=surveyed; // Only this spot is blocked. Nearby road probes still succeed.
                for(int retry=0;retry<2;++retry) {
                    incident.retry=0; incident.update(desired,shift,player);
                    expect(!incident.started && attempts==0 && createdActors.empty());
                }
                padBlocker={};
                for(unsigned attempt=1;attempt<=2;++attempt) {
                    incident.retry=0; incident.update(desired,shift,player);
                    expect(attempts==attempt && spawnedModel==selectedModel);
                    expect(distance(padPosition,surveyed)<.001f && spawnHeading==site.heading);
                    if(attempt==1) expect(!incident.started && createdActors.empty());
                }
                expect(incident.started && incident.driverWaiting && createdActors.size()==1 && released);
                expect(alarmLookups==1 && alarmStarts==unsigned(alarmState==1));
                incident.alarmCheck=1;
                incident.update(desired,shift,player);
                expect(alarmLookups==1 && alarmStarts==unsigned(alarmState==1) && !incident.alarmCheck);
                expect(occupied==-1 && seated==civilian && incidentStatus("KL-PURSUIT").spawnMetres==150);
                if(carIndex==1 && &site==&dispatchSites::sites.front()){
                    // A driver seat lost for ten seconds forces a full teardown and placement retry.
                    officerPosition.x=site.point.x+20.f;occupied=0;
                    incident.seatMissingSince=GetTickCount64()-11000;
                    incident.update(desired,shift,player);
                    expect(!incident.started && !incident.vehicle.valid());
                    incident.retry=0;createdActors.clear();occupied=-2;seated={};
                    officerPosition.x=site.point.x+150.f;
                    incident.update(desired,shift,player);
                    expect(incident.started && attempts==3 && spawnedModel==selectedModel);
                    expect(distance(padPosition,surveyed)<.001f && spawnHeading==site.heading);
                }
                officerPosition=incident.lastSeen;
                officerPosition.x+=81.f;
                incident.update(desired,shift,player);
                expect(incident.driverWaiting && !incident.driveIssued);
                officerPosition.x-=1.f;
                incident.update(desired,shift,player);
                expect(!incident.driverWaiting && incident.driveIssued && keepingCivilian);
                // Clearing the call mid-chase must not leave the driver keeping
                // the escape task. A driver the officer froze stays with custody.
                const bool custodyHolds=carIndex==2;
                if(custodyHolds){suspect=civilian;officer=player;stage=Custody::Stopped;freezeOwnsTasks=true;}
                sync(false,nullptr,{}); incident.update(desired,shift,player);
                expect(keepingCivilian==custodyHolds);
                if(custodyHolds){release();expect(!keepingCivilian && !suspect.valid());}
            }
            // Include both Test 37 reports (Futo at -2655.993, Bison at -2566.402)
            // in every site/model combination. At 2 m the officer is on the marker.
            // At 95 m only the parked car is blocking the site.
            diversion=true;
            for(const auto& site:dispatchSites::sites) for(unsigned carIndex=0;carIndex<stolen::cars.size();++carIndex)
            for(float approach:{2.f,95.f}){
                const Vector3 surveyed{site.point.x,site.point.y,site.z,0};
                selectedModel=stolen::cars[carIndex].model;
                laneOffset=0.f;
                attempts=laneReads=0; requested=released=false;
                createdActors.clear(); occupied=-2; seated={};
                officerPosition=surveyed; officerPosition.x+=approach;
                padBlocker=surveyed;
                sync(true,"KL-PURSUIT",site.point,true,false,carIndex,1);
                auto tick=[&]{incident.retry=0;incident.update(desired,shift,player);};
                tick();tick();
                expect(!incident.started && !attempts && !laneReads);
                if(approach>80.f){
                    noRoad=true;tick();noRoad=false;
                    expect(laneReads && !attempts);
                    upperDeck=true;tick();upperDeck=false;
                    expect(!attempts);
                    padOccupied=true;tick();padOccupied=false;
                    expect(!attempts && createdActors.empty());
                    // The fourth search still has a 40 m limit. From the fifth
                    // search onward a 75 m lane qualifies, but a 76 m one never does.
                    laneOffset=41.f;tick();
                    expect(incident.buffaloAttempts==4 && !attempts);
                    if(carIndex==0){
                        laneOffset=76.f;tick();
                        expect(!attempts && createdActors.empty());
                    }
                    laneOffset=75.f;
                }
                tick();
                expect(laneReads && incident.started && attempts==1 && spawnedModel==selectedModel && released);
                const auto offset=distance(surveyed,padPosition);
                if(approach>80.f)expect(std::abs(offset-75.f)<.001f);
                else expect(offset>3.5f && offset<=40.f);
                expect(distance(officerPosition,padPosition)>=8.f && spawnHeading==1.75f);
                expect(createdActors.size()==1 && occupied==-1 && seated==civilian);
                expect(incidentStatus("KL-PURSUIT").spawnMetres==std::lround(distance(officerPosition,padPosition)));
                expect(distance(incident.lastSeen,padPosition)<3.f && incident.driveIssued==(distance(officerPosition,padPosition)<=80.f));
                sync(false,nullptr,{});incident.update(desired,shift,player);
                expect(!incident.blockedSiteChecks && !incident.buffaloAttempts);
                padBlocker={};
            }
            // A parked car in front would pin the driver at the start: that lane is passed over. A full street still gets a car.
            for(bool full:{false,true}){
                const auto& site=dispatchSites::sites[3];
                const Vector3 surveyed{site.point.x,site.point.y,site.z,0};
                selectedModel=stolen::cars[1].model;laneOffset=0.f;attempts=laneReads=0;requested=released=false;
                createdActors.clear();occupied=-2;seated={};
                officerPosition=surveyed;officerPosition.x+=95.f;padBlocker=surveyed;
                const Vector3 firstLane{surveyed.x+12.f,surveyed.y,surveyed.z,0};
                parkedAhead={firstLane.x-8.f*std::sin(1.75f),firstLane.y+8.f*std::cos(1.75f),surveyed.z,0};
                jammed=full;
                sync(true,"KL-PURSUIT",site.point,true,false,1,1);
                for(int pass=0;pass<(full?12:3);++pass){incident.retry=0;incident.update(desired,shift,player);}
                expect(incident.started && attempts==1);
                if(!full)expect(distance(padPosition,firstLane)>5.f);
                sync(false,nullptr,{});incident.update(desired,shift,player);
                parkedAhead={};jammed=false;padBlocker={};
            }
            diversion=false;
            puts("Stolen car thresholds passed at 225 m streaming, 150 m placement and 80 m pursuit.");
            puts("Stolen car alarm simulation passed for absent, already active and fitted alarms with a single vehicle-only start.");
            puts("Stolen car: 16 models at 17 blocked sites, near and widened lane searches, elevation and traffic checks passed.");
            vh::runtime.spawn=previousSpawn; vh::runtime.call=previousCall;
            pursuitRoad=false; officerPosition=previousPosition; padPosition=previousPad;
            spawnedModel=previousModel; occupied=previousSeat; seated=previousDriver;
            createdActors.clear();
            puts("Stolen car: all 16 models at all 17 sites preserved model, XYZ and heading through blocked and failed spawns.");
        }
