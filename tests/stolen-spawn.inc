        {
            // An available road beside an occupied surveyed space must never
            // move the reported car. Simulate one streaming failure after it clears.
            const auto previousSpawn=vh::runtime.spawn;
            const auto previousCall=vh::runtime.call;
            const auto previousPosition=officerPosition,previousPad=padPosition;
            const auto previousModel=spawnedModel;
            const auto previousSeat=occupied;
            const auto previousDriver=seated;
            static unsigned attempts;
            static uint64_t selectedModel;
            static bool requested,released;
            static float spawnHeading;
            static Vector3 streamedAt;
            vh::runtime.call=[]()->uint64_t* {
                if(current==FleetModel::request && args[0]==selectedModel) requested=true;
                if(current==FleetModel::release && args[0]==selectedModel) released=true;
                if(current==0x9D5FCC36F5C8DF0Eull) memcpy(&streamedAt,args.data(),sizeof(streamedAt));
                return call();
            };
            vh::runtime.spawn=[](uint64_t model,Vector3 point,float heading,Vehicle* out)->BOOL {
                spawnedModel=model; padPosition=point; spawnHeading=heading;
                if(++attempts==1) return FALSE;
                *out=car; return TRUE;
            };
            pursuitRoad=true;
            for(const auto& site:dispatchSites::sites) for(unsigned carIndex=0;carIndex<stolen::cars.size();++carIndex) {
                const Vector3 surveyed{site.point.x,site.point.y,site.z,0};
                selectedModel=stolen::cars[carIndex].model;
                attempts=0; requested=released=false; streamedAt={};
                createdActors.clear(); occupied=-2; seated={};
                officerPosition={site.point.x+120.f,site.point.y,site.z+6.f,0};
                sync(true,"KL-PURSUIT",site.point,true,false,carIndex,1);
                incident.update(desired,shift,player);
                expect(requested && !released && distance(streamedAt,surveyed)<.001f && attempts==0);
                officerPosition.x=site.point.x+72.f;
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
                expect(occupied==-1 && seated==civilian && incidentStatus("KL-PURSUIT").spawnMetres==72);
                if(carIndex==1 && &site==&dispatchSites::sites.front()){
                    // A driver seat lost for ten seconds forces a full teardown and placement retry.
                    officerPosition.x=site.point.x+20.f;occupied=0;
                    incident.seatMissingSince=GetTickCount64()-11000;
                    incident.update(desired,shift,player);
                    expect(!incident.started && !incident.vehicle.valid());
                    incident.retry=0;createdActors.clear();occupied=-2;seated={};
                    officerPosition.x=site.point.x+72.f;
                    incident.update(desired,shift,player);
                    expect(incident.started && attempts==3 && spawnedModel==selectedModel);
                    expect(distance(padPosition,surveyed)<.001f && spawnHeading==site.heading);
                }
                sync(false,nullptr,{}); incident.update(desired,shift,player);
            }
            vh::runtime.spawn=previousSpawn; vh::runtime.call=previousCall;
            pursuitRoad=false; officerPosition=previousPosition; padPosition=previousPad;
            spawnedModel=previousModel; occupied=previousSeat; seated=previousDriver;
            createdActors.clear();
            puts("Stolen car: all 16 models at all 17 sites preserved model, XYZ and heading through blocked and failed spawns.");
        }
