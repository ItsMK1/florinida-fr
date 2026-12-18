// Included in custody.cpp after the lights block. 0.6.0 VODKA Series X: a pickup
// stopped at the stop line of a wide signalised junction got a curb 2.7 m right,
// 16 m ahead, braked in the live lane and was announced as stopped.
// Uses only fields that predate the fix, so it also runs against older source.
{
    const bool lightsBefore=signalLights,fieldBefore=fieldDriving,curbBefore=hasCurb,dutyOnStop=desired.duty;
    const auto padBefore=padPosition;const auto officerBefore=officerPosition;const float speedBefore=trafficSpeed;
    signalLights=fieldDriving=false;hasCurb=true;noRoad=false;officerPosition={};
    desired.duty=true;while(takeUnitEvent()){}
    auto stopLogged=[](const char* text){
        for(const auto& line:fleetSamples)if(line.find(text)!=std::string::npos)return true;
        return false;
    };
    // Stationary at the stop line; cross-street nodes from 25 m to 60 m.
    padPosition={0,15.f,0,0};trafficSpeed=0.f;junctionFrom=25.f;junctionTo=60.f;
    TrafficStop wide;
    wide.start(player,4,[]{return false;});
    expect(wide.driver==civilian && wide.hasShoulder && !wide.finalApproach && wide.curb.y>junctionTo+8.f);
    expect(stopLogged("Pull-over / roadside rejected / cross-street node"));
    const auto clock0=wide.lastProgress;
    // The pickup never moves: no brake, no prompt and no dispatch, whatever the wait.
    for(ULONGLONG i=1;i<=24;++i)wide.update(player,true,4,clock0+i*250);
    expect(!wide.haltIssued && !wide.parked && !takeUnitEvent() && wide.curb.y>junctionTo+8.f);
    wide.end();
    // A curb accepted earlier is re-checked on arrival. Inside a junction it is
    // refused before braking, and the driver is sent on to a point beyond it.
    junctionFrom=junctionTo=0.f;padPosition={0,15.f,0,0};trafficSpeed=12.f;
    TrafficStop corner;
    corner.start(player,4,[]{return false;});
    expect(corner.hasShoulder);
    const auto firstCurb=corner.curb;
    junctionFrom=firstCurb.y-10.f;junctionTo=firstCurb.y+10.f;
    padPosition=firstCurb;padPosition.y-=2.f;trafficSpeed=.5f;
    const auto haltsBefore=stopHaltsReleased;
    const auto clock1=corner.lastProgress+1000;
    corner.update(player,true,4,clock1);
    expect(!corner.haltIssued && !corner.hasShoulder && !corner.parked && !parkingBrake && !takeUnitEvent());
    expect(stopLogged("Pull-over / stop rejected / cross-street node") && stopHaltsReleased==haltsBefore);
    trafficSpeed=8.f;corner.update(player,true,4,clock1+600);
    expect(corner.hasShoulder && corner.curb.y>junctionTo && !corner.haltIssued);
    corner.end();junctionFrom=junctionTo=0.f;
    // Real curb: brake on a close arrival, re-check, announce once, movement logged.
    padPosition={0,15.f,0,0};trafficSpeed=12.f;
    TrafficStop curbStop;
    curbStop.start(player,4,[]{return false;});
    padPosition=curbStop.curb;padPosition.y-=1.f;trafficSpeed=.3f;
    const auto clock2=curbStop.lastProgress+1000;
    curbStop.update(player,true,4,clock2);
    expect(curbStop.haltIssued && parkingBrake && stopLogged("Pull-over / braking at roadside"));
    trafficSpeed=0.f;
    for(ULONGLONG i=1;i<=5;++i)curbStop.update(player,true,4,clock2+i*250);
    expect(curbStop.parked && takeUnitEvent()==UnitEvent::TrafficStop && !takeUnitEvent());
    expect(stopLogged("Pull-over / stopped at roadside"));
    curbStop.end();
    // Halted, but the car is not beside the road edge when it settles: no prompt,
    // no dispatch, brakes released and the driver keeps going.
    padPosition={0,15.f,0,0};trafficSpeed=12.f;
    TrafficStop drifted;
    drifted.start(player,4,[]{return false;});
    padPosition=drifted.curb;padPosition.y-=1.f;trafficSpeed=.3f;
    const auto clock3=drifted.lastProgress+1000;
    drifted.update(player,true,4,clock3);expect(drifted.haltIssued);
    curbEdgeOffset=3.f;trafficSpeed=0.f;
    const auto released=stopHaltsReleased;
    for(ULONGLONG i=1;i<=4;++i)drifted.update(player,true,4,clock3+i*250);
    curbEdgeOffset=0.f;
    expect(!drifted.parked && !drifted.haltIssued && !parkingBrake && stopHaltsReleased==released+1 && !takeUnitEvent());
    expect(stopLogged("Pull-over / stop rejected / not beside the road edge"));
    drifted.end();
    // An officer on foot within 10 m (but not at the window) keeps the halt.
    padPosition={0,15.f,0,0};trafficSpeed=12.f;
    TrafficStop guarded;
    guarded.start(player,4,[]{return false;});
    padPosition=guarded.curb;padPosition.y-=1.f;trafficSpeed=.3f;
    officerPosition=padPosition;officerPosition.y-=8.f;
    const auto clock4=guarded.lastProgress+1000;
    guarded.update(player,true,4,clock4);expect(guarded.haltIssued);
    curbEdgeOffset=3.f;trafficSpeed=0.f;
    for(ULONGLONG i=1;i<=5;++i)guarded.update(player,true,4,clock4+i*250);
    curbEdgeOffset=0.f;
    expect(guarded.parked && takeUnitEvent()==UnitEvent::TrafficStop && !takeUnitEvent());
    guarded.end();officerPosition={};
    {
        // Field geometry on the bridge-style fallback: no road-side answer, no
        // cross-street heading answer, road ending at a fixed world X of 4.2 m.
        hasCurb=false;worldRoadEdge=4.2f;
        padPosition={0,15.f,0,0};trafficSpeed=0.f;
        TrafficStop fallback;
        fallback.start(player,4,[]{return false;});
        expect(fallback.hasShoulder && std::abs(fallback.curb.x-2.7f)<.01f && std::abs(fallback.curb.y-31.f)<.01f);
        // Pickup sits 8 m short, 1.2 m left of the point: in the lane. No brake,
        // no prompt, no dispatch; once stalled it looks again rather than waiting.
        padPosition={1.5f,23.f,0,0};trafficSpeed=.3f;
        const auto clock5=fallback.lastProgress;
        for(ULONGLONG i=1;i<=18;++i)fallback.update(player,true,4,clock5+i*250);
        expect(!fallback.haltIssued && !fallback.parked && !parkingBrake && !takeUnitEvent());
        expect(stopLogged("Pull-over / stop rejected / stranded short of the stop point"));
        // Back in lane further on: a new fallback shoulder ahead.
        // Searches run every 500 ms; leave a full second before the next one.
        padPosition={0,40.f,0,0};trafficSpeed=5.f;
        fallback.update(player,true,4,clock5+6000);
        expect(fallback.hasShoulder && std::abs(fallback.curb.x-2.7f)<.01f && fallback.curb.y>50.f);
        // Sailing past it slowly under the park task: look again, never wait.
        padPosition={2.7f,fallback.curb.y+6.f,0,0};trafficSpeed=1.f;
        fallback.update(player,true,4,clock5+6250);
        expect(!fallback.hasShoulder && !fallback.haltIssued && stopLogged("passed the stop point"));
        padPosition={0,padPosition.y+20.f,0,0};trafficSpeed=5.f;
        fallback.update(player,true,4,clock5+6500);
        expect(fallback.hasShoulder);
        // A true close arrival with nothing drivable to the right: brake, then announce once.
        padPosition=fallback.curb;padPosition.y-=1.f;trafficSpeed=.3f;
        fallback.update(player,true,4,clock5+6750);
        expect(fallback.haltIssued && parkingBrake && !fallback.parked);
        trafficSpeed=0.f;
        for(ULONGLONG i=1;i<=5;++i)fallback.update(player,true,4,clock5+6750+i*250);
        expect(fallback.parked && takeUnitEvent()==UnitEvent::TrafficStop && !takeUnitEvent());
        fallback.end();
        // Close to the same point but still 1.2 m into the lane: road continues right.
        padPosition={0,15.f,0,0};trafficSpeed=0.f;
        TrafficStop inLane;
        inLane.start(player,4,[]{return false;});
        padPosition={1.5f,30.f,0,0};trafficSpeed=.3f;
        const auto clock6=inLane.lastProgress;
        // 0.7 Test #2: one slow final park onto the same curb first, never a halt in the lane.
        inLane.update(player,true,4,clock6+250);
        expect(!inLane.haltIssued && !parkingBrake && stopLogged("final park / traffic lane to the right") && inLane.crept);
        // The car never gets there: refused once the park is spent, still no halt or prompt.
        for(ULONGLONG i=2;i<=24;++i)inLane.update(player,true,4,clock6+i*250);
        expect(!inLane.haltIssued && !inLane.parked && !parkingBrake && !takeUnitEvent() && stopLogged("stop rejected / "));
        inLane.end();
        // Test5 video: a paved margin wider than a shoulder (lane plus bike lane, edge 6.1 m
        // right). The old 3.5 and 2.7 m samples both found road 2 m further right and gave up.
        worldRoadEdge=6.1f;padPosition={0,15.f,0,0};trafficSpeed=0.f;
        TrafficStop margin;
        margin.start(player,4,[]{return false;});
        expect(margin.hasShoulder && std::abs(margin.curb.x-4.7f)<.01f && std::abs(margin.curb.y-31.f)<.01f);
        // Steering: a final approach along the road to the margin point, then brake and announce once.
        const auto marginOrders=parkingOrders;
        margin.approachCurb(civilian,car);
        expect(margin.finalApproach && std::abs(margin.roadHeading)<.01f && parkingOrders==marginOrders+1);
        padPosition=margin.curb;padPosition.y-=1.f;trafficSpeed=.3f;
        const auto clockM=margin.lastProgress+1000;
        margin.update(player,true,4,clockM);
        expect(margin.haltIssued && parkingBrake);
        trafficSpeed=0.f;
        for(ULONGLONG i=1;i<=5;++i)margin.update(player,true,4,clockM+i*250);
        expect(margin.parked && takeUnitEvent()==UnitEvent::TrafficStop && !takeUnitEvent());
        margin.end();
        // Blocked space: a car parked in that margin. The next car length on, never back into the lane.
        const auto marginNearby=nearbyList;const auto marginQueued=queuedAt;
        padPosition={0,15.f,0,0};trafficSpeed=0.f;
        queuedAt={4.7f,30.f,0,0};nearbyList={0,0,2,0,0,car.a,car.b,queuedCar.a,queuedCar.b};
        TrafficStop marginBlocked;
        marginBlocked.start(player,4,[]{return false;});
        expect(marginBlocked.hasShoulder && std::abs(marginBlocked.curb.x-4.7f)<.01f && std::abs(marginBlocked.curb.y-37.f)<.01f);
        marginBlocked.end();
        nearbyList=marginNearby;queuedAt=marginQueued;
        {
            // A poor road-side answer 9 m right (shop forecourt) beyond a lane edge at 4.6 m.
            // Downward rays meet the road at z 0 and anything from x 4.6 at kerbRise.
            static float kerbRise=0;
            const auto callBeforeKerb=vh::runtime.call;
            vh::runtime.call=[]()->uint64_t*{
                static Vector3 ray[2]{};
                if(current==0x5CE1AA79C886F927ull){
                    memcpy(&ray[0],&args.at(0),sizeof(Vector3));memcpy(&ray[1],&args.at(2),sizeof(Vector3));
                    std::fill(std::begin(ret),std::end(ret),0);ret[0]=79;return ret;
                }
                if(current==0xAEF704E212175383ull && args.at(0)==79){
                    *reinterpret_cast<uint64_t*>(args.at(1))=ray[1].z<ray[0].z;
                    const Vector3 at{ray[0].x,ray[0].y,ray[0].x>=4.6f?kerbRise:0.f,0},up{0,0,1,0};
                    memcpy(reinterpret_cast<void*>(args.at(2)),&at,sizeof(at));
                    memcpy(reinterpret_cast<void*>(args.at(3)),&up,sizeof(up));
                    std::fill(std::begin(ret),std::end(ret),0);ret[0]=2;return ret;
                }
                return ::call();
            };
            hasCurb=true;roadSideLine=9.f;worldRoadEdge=4.6f;padPosition={0,15.f,0,0};trafficSpeed=0.f;
            // Forecourt level with the road: the walk finds no edge within 6.75 m, and the
            // answer stays off the road even slid 2 m. Refused as in Test5, with the measure logged.
            kerbRise=0.f;
            TrafficStop forecourt;
            forecourt.start(player,4,[]{return false;});
            expect(!forecourt.hasShoulder && stopLogged("Pull-over / roadside rejected / no paved margin edge / paved to 7.00 m"));
            forecourt.end();
            // A 15 cm kerb at 4.6 m ends the walk: park 1.3 m inside it. The far answer is a
            // road-side jump the surface contradicts (nothing drivable beyond, wheel track on
            // road), so neither the choice nor the arrival re-check refuses it.
            kerbRise=.15f;
            TrafficStop kerbed;
            kerbed.start(player,4,[]{return false;});
            expect(kerbed.hasShoulder && std::abs(kerbed.curb.x-3.2f)<.01f && std::abs(kerbed.curb.y-31.f)<.01f);
            expect(stopLogged("Pull-over / stop point / margin edge 4.50 m / right 3.2 m"));
            padPosition=kerbed.curb;padPosition.y-=1.f;trafficSpeed=.3f;
            const auto clockK=kerbed.lastProgress+1000;
            kerbed.update(player,true,4,clockK);
            expect(kerbed.haltIssued && parkingBrake);
            trafficSpeed=0.f;
            for(ULONGLONG i=1;i<=5;++i)kerbed.update(player,true,4,clockK+i*250);
            expect(kerbed.parked && takeUnitEvent()==UnitEvent::TrafficStop && !takeUnitEvent());
            kerbed.end();
            vh::runtime.call=callBeforeKerb;roadSideLine=0.f;kerbRise=0.f;padPosition={0,15.f,0,0};
        }
        puts("Pull-over margin scan: lane-plus-bike-lane margin both old offsets missed, steering and park, blocked space, level forecourt refused and kerb-backed margin passed.");
        hasCurb=true;worldRoadEdge=0.f;
    }
    {
        // An ambient right-side yield inside a junction is not accepted.
        signalLights=fieldDriving=true;trafficSpeed=13.f;padPosition={0,15.f,0,0};
        TrafficStop yieldAt;
        yieldAt.start(player,4,[]{return false;});
        const auto yieldClock=yieldAt.lastProgress;
        padPosition={1.f,25.f,0,0};trafficSpeed=8.f;
        yieldAt.update(player,true,4,yieldClock+1500);
        junctionFrom=25.f;junctionTo=40.f;
        padPosition={3.f,31.f,0,0};trafficSpeed=0.f;
        yieldAt.update(player,true,4,yieldClock+3000);
        expect(!yieldAt.haltIssued && !yieldAt.parked);
        yieldAt.end();junctionFrom=junctionTo=0.f;signalLights=fieldDriving=false;
    }
    {
        // 0.7 Test #2 replays on a world-fixed right edge at x 4.0 with off-road beyond 4.5.
        const auto nearbyBefore=nearbyList;const auto queuedBefore=queuedAt;
        worldRoadEdge=4.5f;roadSideLine=4.f;
        // Gray car: the road-side query from inside the lane snaps to the far side, so the
        // old check refused "not beside the road edge" 0.8 m right, 2.9 m short of the curb.
        roadSideSnapBelow=3.5f;padPosition={1.f,15.f,0,0};trafficSpeed=12.f;
        TrafficStop tsGray;
        tsGray.start(player,4,[]{return false;});
        expect(tsGray.hasShoulder && std::abs(tsGray.curb.x-4.f)<.01f);
        padPosition={tsGray.curb.x-.8f,tsGray.curb.y-2.9f,0,0};trafficSpeed=.3f;
        const auto clockG=tsGray.lastProgress+1000;
        tsGray.update(player,true,4,clockG);
        expect(tsGray.haltIssued && parkingBrake && stopLogged("Pull-over / braking at roadside"));
        trafficSpeed=0.f;
        for(ULONGLONG i=1;i<=5;++i)tsGray.update(player,true,4,clockG+i*250);
        expect(tsGray.parked && takeUnitEvent()==UnitEvent::TrafficStop && !takeUnitEvent());
        tsGray.end();roadSideSnapBelow=-1e9f;
        // Silver pickup: a driveway mouth 6-13 m beyond the curb; stopped 3.1 m short, lateral 0.
        padPosition={0,15.f,0,0};trafficSpeed=12.f;
        const float tsLead=15.f+TrafficStop::stoppingLead(12.f);
        roadSideGapFrom=tsLead+6.f;roadSideGapTo=tsLead+13.f;
        TrafficStop tsPickup;
        tsPickup.start(player,4,[]{return false;});
        expect(tsPickup.hasShoulder && std::abs(tsPickup.curb.y-tsLead)<.01f);
        padPosition={tsPickup.curb.x,tsPickup.curb.y-3.1f,0,0};trafficSpeed=.3f;
        const auto clockP=tsPickup.lastProgress+1000;
        tsPickup.update(player,true,4,clockP);
        expect(tsPickup.haltIssued);
        trafficSpeed=0.f;
        for(ULONGLONG i=1;i<=5;++i)tsPickup.update(player,true,4,clockP+i*250);
        expect(tsPickup.parked && takeUnitEvent()==UnitEvent::TrafficStop && !takeUnitEvent());
        tsPickup.end();roadSideGapFrom=1e9f;roadSideGapTo=-1e9f;
        // Three lanes: the right edge 9.5 m from the car is usable (the old limit was 7.5 m).
        roadSideLine=9.5f;worldRoadEdge=10.f;padPosition={0,15.f,0,0};trafficSpeed=12.f;
        // Traffic in the next lane (3.5 m in) doesn't block the curb.
        queuedAt={6.f,tsLead,0,0};nearbyList={0,0,2,0,0,car.a,car.b,queuedCar.a,queuedCar.b};
        TrafficStop tsBroad;
        tsBroad.start(player,4,[]{return false;});
        expect(tsBroad.hasShoulder && std::abs(tsBroad.curb.x-9.5f)<.01f && std::abs(tsBroad.curb.y-tsLead)<.01f);
        tsBroad.end();
        // A car parked on that curb does: the next vehicle-sized space 6 m on.
        queuedAt={9.5f,tsLead,0,0};
        TrafficStop tsBlocked;
        tsBlocked.start(player,4,[]{return false;});
        expect(tsBlocked.hasShoulder && std::abs(tsBlocked.curb.y-(tsLead+6.f))<.01f);
        tsBlocked.end();
        // Strict junctions stay: a cross street over the near curbs moves the stop beyond it.
        nearbyList=nearbyBefore;queuedAt=queuedBefore;
        junctionFrom=tsLead-2.f;junctionTo=tsLead+20.f;
        TrafficStop tsJunction;
        tsJunction.start(player,4,[]{return false;});
        expect(tsJunction.hasShoulder && tsJunction.curb.y-8.f>junctionTo);
        tsJunction.end();junctionFrom=junctionTo=0.f;
        roadSideLine=0.f;worldRoadEdge=0.f;padPosition={0,15.f,0,0};
    }
    {
        // 0.7 Test5 replays. Here the car's own frame turns with its heading, road
        // nodes run north, and one solid post (sign, tree, shop front) can stand.
        static bool tsNodes=false;
        static Vector3 tsPost{1e9f,1e9f,0,0},tsRay[2]{};
        // Test6 bridge: from world x tsUnderX the closest node is a road running east-west,
        // tsUnderDrop metres below the probe (0: a real cross street on the same level).
        static float tsUnderX=1e9f,tsUnderDrop=8.f;
        const auto callBefore=vh::runtime.call;
        vh::runtime.call=[]()->uint64_t*{
            auto tsArg=[](size_t i){Vector3 v{};memcpy(&v,&args.at(i),sizeof(v));return v;};
            if((current==0xD3651963B68394E5ull || current==0x4F1ED7B7E7660CD7ull) && args.at(0)==car.a){
                const auto v=tsArg(2);const float c=std::cos(testHeading),s=std::sin(testHeading);
                Vector3 out{};
                if(current==0xD3651963B68394E5ull){
                    const float x=v.x-padPosition.x,y=v.y-padPosition.y;
                    out={c*x+s*y,-s*x+c*y,v.z-padPosition.z,0};
                }else out={padPosition.x+c*v.x-s*v.y,padPosition.y+s*v.x+c*v.y,padPosition.z+v.z,0};
                std::fill(std::begin(ret),std::end(ret),0);memcpy(ret,&out,sizeof(out));return ret;
            }
            if(current==0x34DBCCABDC3002B3ull && tsNodes){
                const auto p=tsArg(0);
                if(!(junctionTo>junctionFrom && p.y>=junctionFrom && p.y<=junctionTo)){
                    const bool under=p.x>=tsUnderX;
                    const float north=under?1.5707963f:0.f;
                    Vector3 node=p;if(under)node.z-=tsUnderDrop;
                    std::fill(std::begin(ret),std::end(ret),0);
                    memcpy(reinterpret_cast<void*>(args.at(2)),&node,sizeof(node));
                    memcpy(reinterpret_cast<void*>(args.at(3)),&north,sizeof(north));
                    ret[0]=1;return ret;
                }
            }
            if(tsPost.x<1e8f && current==0x5CE1AA79C886F927ull){
                tsRay[0]=tsArg(0);tsRay[1]=tsArg(2);
                std::fill(std::begin(ret),std::end(ret),0);ret[0]=77;return ret;
            }
            if(tsPost.x<1e8f && current==0xAEF704E212175383ull && args.at(0)==77){
                const float dx=tsRay[1].x-tsRay[0].x,dy=tsRay[1].y-tsRay[0].y,len=dx*dx+dy*dy;
                const float t=len>0?std::clamp(((tsPost.x-tsRay[0].x)*dx+(tsPost.y-tsRay[0].y)*dy)/len,0.f,1.f):0.f;
                const Vector3 closest{tsRay[0].x+t*dx,tsRay[0].y+t*dy,tsRay[0].z+t*(tsRay[1].z-tsRay[0].z),0};
                const bool hit=std::hypot(closest.x-tsPost.x,closest.y-tsPost.y)<.5f;
                const Vector3 normal{0,0,1,0};
                *reinterpret_cast<uint64_t*>(args.at(1))=hit;
                memcpy(reinterpret_cast<void*>(args.at(2)),&closest,sizeof(closest));
                memcpy(reinterpret_cast<void*>(args.at(3)),&normal,sizeof(normal));
                std::fill(std::begin(ret),std::end(ret),0);ret[0]=2;return ret;
            }
            return ::call();
        };
        auto tsLines=[](const char* text){
            return std::count_if(fleetSamples.begin(),fleetSamples.end(),[&](const auto& line){return line.find(text)!=std::string::npos;});
        };
        tsNodes=true;worldRoadEdge=4.5f;roadSideLine=4.f;testHeading=0;
        // Sandking 21:19:12: crawling 34 degrees off the road beside a straight kerb.
        // In the car's own frame the kerb is "not continuous"; along the road it is.
        padPosition={3.4f,60.f,0,0};testHeading=.6f;
        expect(TrafficStop::stopProblem({4.f,60.f,0,0},testHeading,false)!=nullptr);
        expect(!TrafficStop::stopProblem({4.f,60.f,0,0},0.f,false));
        expect(std::abs(TrafficStop::roadCourse(car,{4.f,61.f,0,0},1.f))<.01f);
        // After a refusal the next stop point keeps the road heading, not the car's nose,
        // so an angled car is parked along the kerb and never refused for its angle.
        padPosition={0,15.f,0,0};testHeading=0;trafficSpeed=12.f;
        TrafficStop tsAngled;
        tsAngled.start(player,4,[]{return false;});
        expect(tsAngled.hasShoulder && std::abs(tsAngled.curb.x-4.f)<.01f);
        const auto clockA=tsAngled.lastProgress+1000;
        padPosition={2.2f,41.f,0,0};testHeading=.6f;trafficSpeed=3.f;
        tsAngled.rejectStop("Test5 replay",padPosition,clockA);
        tsAngled.curb={4.f,61.f,0,0};tsAngled.hasShoulder=true;
        tsAngled.approachCurb(civilian,car);
        expect(tsAngled.finalApproach && std::abs(tsAngled.roadHeading)<.01f);
        // fleetSamples keeps only the last 24 lines: older refusals can drop out while the
        // window runs, so every counted window starts from an empty log.
        fleetSamples.clear();
        const auto edgeRefusals=tsLines("right edge not continuous");
        const auto tsAligns=alignOrders;
        padPosition={3.4f,60.f,0,0};trafficSpeed=.3f;
        tsAngled.update(player,true,4,clockA+250);
        expect(!tsAngled.haltIssued && tsAngled.parking && alignOrders==tsAligns+1);
        testHeading=.05f;
        tsAngled.update(player,true,4,clockA+500);
        expect(tsAngled.haltIssued && stopLogged("Pull-over / braking at roadside"));
        trafficSpeed=0.f;
        for(ULONGLONG i=1;i<=5;++i)tsAngled.update(player,true,4,clockA+500+i*250);
        expect(tsAngled.parked && takeUnitEvent()==UnitEvent::TrafficStop && !takeUnitEvent());
        expect(tsLines("right edge not continuous")==edgeRefusals);
        tsAngled.end();testHeading=0;
        // Sandking 21:19:12 "final / right 8.6 m / ahead 19.3 m": a crawling car is
        // never aimed sideways. The kerb 8.6 m right is taken 1 in 3.2 or shallower.
        padPosition={0,15.f,0,0};trafficSpeed=3.f;roadSideLine=8.6f;worldRoadEdge=9.f;
        TrafficStop tsSteep;
        tsSteep.start(player,4,[]{return false;});
        expect(tsSteep.hasShoulder && std::abs(tsSteep.curb.x-8.6f)<.01f && tsSteep.curb.y-padPosition.y>=3.2f*8.6f);
        tsSteep.end();
        // Montagne 21:21:49: the road-side answer lay in a shop forecourt beyond the
        // drivable road. Never a stop point there, even slid 2 m back. Test6: the drivable
        // edge at 4.5 m is used instead, on the road with its right side 0.55 m inside it.
        roadSideLine=9.f;worldRoadEdge=4.5f;trafficSpeed=12.f;
        TrafficStop tsShop;
        tsShop.start(player,4,[]{return false;});
        expect(stopLogged("Pull-over / roadside rejected / stop point off the road"));
        expect(tsShop.hasShoulder && std::abs(tsShop.curb.x-2.95f)<.01f && tsShop.curb.x+1.f<worldRoadEdge);
        tsShop.end();
        // Pickup 00:20:45: a sign post 0.3 m past the first kerb point. The next
        // car-length of kerb is used instead of stopping half in the lane.
        roadSideLine=4.f;worldRoadEdge=4.5f;
        const float postY=15.f+TrafficStop::stoppingLead(12.f);
        tsPost={4.3f,postY,0,0};
        TrafficStop tsSign;
        tsSign.start(player,4,[]{return false;});
        expect(tsSign.hasShoulder && std::abs(tsSign.curb.y-(postY+6.f))<.01f);
        expect(stopLogged("Pull-over / roadside rejected / obstruction beside the stop point"));
        tsSign.end();tsPost={1e9f,1e9f,0,0};
        // Chavos 21:23:00: refusals add time only within 200 m of the request.
        TrafficStop tsFar;
        tsFar.start(player,4,[]{return false;});
        const auto clockF=tsFar.lastProgress;
        padPosition={0,100.f,0,0};
        tsFar.rejectStop("Test5 replay",padPosition,clockF+20000);
        expect(tsFar.deadline==clockF+50000);
        padPosition={0,230.f,0,0};
        tsFar.rejectStop("Test5 replay",padPosition,clockF+40000);
        expect(tsFar.deadline==clockF+50000);
        tsFar.end();
        puts("Pull-over Test5: angled kerb arrival, stable road heading, steep merge, shop forecourt, sign post and 200 m restart bound passed.");
        // ---- 0.7 Test6 replays (Florinida FR.log, UTC 22:46-22:49) ----
        padPosition={0,15.f,0,0};trafficSpeed=12.f;testHeading=0;roadSideLine=4.f;worldRoadEdge=4.5f;
        const float t6Lead=15.f+TrafficStop::stoppingLead(12.f);
        // Navy Yosemite 22:48:32 (0.3 m right, 0.9 m short) and black Yosemite 22:46:38
        // (3.2 m short): at the curb, refused "right edge not continuous". Here the road-side
        // answer jumps 4 m out 6-9 m behind the point (a node link change) on continuous paving.
        TrafficStop t6Edge;
        t6Edge.start(player,4,[]{return false;});
        expect(t6Edge.hasShoulder && std::abs(t6Edge.curb.x-4.f)<.01f && std::abs(t6Edge.curb.y-t6Lead)<.01f);
        roadSideGapFrom=t6Lead-9.f;roadSideGapTo=t6Lead-6.f;
        padPosition={4.f,t6Lead-3.2f,0,0};trafficSpeed=.3f;
        fleetSamples.clear();
        const auto t6Brakes=tsLines("Pull-over / braking at roadside");
        const auto clockE=t6Edge.lastProgress+1000;
        t6Edge.update(player,true,4,clockE);
        expect(t6Edge.haltIssued && parkingBrake && tsLines("Pull-over / braking at roadside")==t6Brakes+1);
        trafficSpeed=0.f;
        for(ULONGLONG i=1;i<=5;++i)t6Edge.update(player,true,4,clockE+i*250);
        expect(t6Edge.parked && takeUnitEvent()==UnitEvent::TrafficStop && !takeUnitEvent());
        t6Edge.end();
        // Where the surface agrees (a lane opens on the right) the jump still refuses,
        // now with the measured jump in the log line.
        roadSideGapFrom=1e9f;roadSideGapTo=-1e9f;padPosition={0,15.f,0,0};trafficSpeed=12.f;
        TrafficStop t6Lane;
        t6Lane.start(player,4,[]{return false;});
        roadSideGapFrom=t6Lead-9.f;roadSideGapTo=t6Lead-6.f;worldRoadEdge=6.5f;
        padPosition={4.f,t6Lead-3.2f,0,0};trafficSpeed=.3f;
        fleetSamples.clear();
        const auto t6Jumps=tsLines("stop rejected / right edge not continuous / edge 4.0 m across");
        t6Lane.update(player,true,4,t6Lane.lastProgress+1000);
        expect(!t6Lane.haltIssued && !t6Lane.hasShoulder && tsLines("stop rejected / right edge not continuous / edge 4.0 m across")==t6Jumps+1);
        t6Lane.end();worldRoadEdge=4.5f;roadSideGapFrom=1e9f;roadSideGapTo=-1e9f;
        // Black Yosemite 22:46:31: 0.4 m left and 0.7 m short of its point but angled,
        // refused "stranded" after 3.5 s. One straightening park. Test9: the 18 degree limit
        // stays after it, so 23 degrees still waits; straightened to 4 degrees it parks.
        padPosition={0,15.f,0,0};trafficSpeed=12.f;
        TrafficStop t6Near;
        t6Near.start(player,4,[]{return false;});
        padPosition={t6Near.curb.x-.4f,t6Near.curb.y-.7f,0,0};testHeading=.4f;trafficSpeed=.3f;
        t6Near.approachCurb(civilian,car);
        expect(t6Near.finalApproach && std::abs(t6Near.roadHeading)<.01f);
        const auto nearAligns=alignOrders;const auto clockN=t6Near.lastProgress+1000;
        t6Near.update(player,true,4,clockN);
        expect(!t6Near.haltIssued && t6Near.parking && alignOrders==nearAligns+1);
        t6Near.update(player,true,4,clockN+3750);
        expect(t6Near.hasShoulder && t6Near.realigned && !t6Near.haltIssued && alignOrders==nearAligns+2 &&
               stopLogged("Pull-over / final park / straighten at the stop point"));
        t6Near.update(player,true,4,clockN+4000);
        expect(!t6Near.haltIssued);
        testHeading=.07f;
        t6Near.update(player,true,4,clockN+4250);
        expect(t6Near.haltIssued);
        trafficSpeed=0.f;
        for(ULONGLONG i=1;i<=5;++i)t6Near.update(player,true,4,clockN+4250+i*250);
        expect(t6Near.parked && takeUnitEvent()==UnitEvent::TrafficStop && !takeUnitEvent());
        t6Near.end();
        // Still 34 degrees after that park: refused as before, with the angle in the log.
        padPosition={0,15.f,0,0};trafficSpeed=12.f;testHeading=0;
        TrafficStop t6Skew;
        t6Skew.start(player,4,[]{return false;});
        padPosition={t6Skew.curb.x-.4f,t6Skew.curb.y-.7f,0,0};testHeading=.6f;trafficSpeed=.3f;
        t6Skew.approachCurb(civilian,car);
        const auto clockS=t6Skew.lastProgress+1000;
        t6Skew.update(player,true,4,clockS);
        t6Skew.update(player,true,4,clockS+3750);
        expect(t6Skew.realigned && !t6Skew.haltIssued);
        auto skewRefusals=[]{
            return std::count_if(fleetSamples.begin(),fleetSamples.end(),[](const auto& line){
                return line.find("stop rejected / stranded short of the stop point")!=std::string::npos &&
                       line.find("/ angle 34 deg /")!=std::string::npos;});
        };
        fleetSamples.clear();
        const auto skewBefore=skewRefusals();
        t6Skew.update(player,true,4,clockS+7500);
        expect(!t6Skew.haltIssued && !t6Skew.hasShoulder && skewRefusals()==skewBefore+1 && !takeUnitEvent());
        t6Skew.end();testHeading=0;
        // Red Raiden 22:47:29-22:48:12: answers past an open bike lane, 4.4-7.6 m right, were
        // refused "stop point off the road" for 44 s. Drivable road ends at 4.2 m; the answer
        // at 5.6 m slides 0.5 m left to where the lane reaches, then parks there.
        padPosition={0,15.f,0,0};trafficSpeed=0.f;roadSideLine=5.6f;worldRoadEdge=4.2f;
        TrafficStop t6Bike;
        t6Bike.start(player,4,[]{return false;});
        expect(t6Bike.hasShoulder && std::abs(t6Bike.curb.x-5.1f)<.01f && std::abs(t6Bike.curb.y-37.f)<.01f);
        expect(stopLogged("Pull-over / stop point / road side slid 0.5 m left / right 5.1 m / ahead 22.0 m"));
        padPosition={5.1f,36.f,0,0};trafficSpeed=.3f;
        const auto clockB=t6Bike.lastProgress+1000;
        t6Bike.update(player,true,4,clockB);
        expect(t6Bike.haltIssued);
        trafficSpeed=0.f;
        for(ULONGLONG i=1;i<=5;++i)t6Bike.update(player,true,4,clockB+i*250);
        expect(t6Bike.parked && takeUnitEvent()==UnitEvent::TrafficStop && !takeUnitEvent());
        t6Bike.end();
        // Navy Yosemite 22:48:33-22:49:01: "cross-street node" about 5 m right for 20 s on a
        // bridge. A node 8 m below (the road underneath) is another level, not a junction.
        // The same node on the deck's level still refuses, with its angle and level logged.
        padPosition={0,15.f,0,0};trafficSpeed=12.f;roadSideLine=4.f;worldRoadEdge=4.5f;tsUnderX=3.f;tsUnderDrop=8.f;
        TrafficStop t6Bridge;
        t6Bridge.start(player,4,[]{return false;});
        expect(t6Bridge.hasShoulder && std::abs(t6Bridge.curb.x-4.f)<.01f && std::abs(t6Bridge.curb.y-t6Lead)<.01f);
        t6Bridge.end();
        tsUnderDrop=0.f;
        fleetSamples.clear();
        const auto crossBefore=tsLines("deg, 0.0 m level");
        TrafficStop t6Cross;
        t6Cross.start(player,4,[]{return false;});
        expect(tsLines("Pull-over / roadside rejected / cross-street node / node ") && tsLines("deg, 0.0 m level")>crossBefore);
        t6Cross.end();tsUnderX=1e9f;tsUnderDrop=8.f;
        // Red Raiden 22:48:11: the first usable point came 44 s into the 45 s budget and the
        // stop ended a second later. A chosen point now brings the approach time it needs.
        padPosition={0,15.f,0,0};trafficSpeed=5.f;worldRoadEdge=0.f;noRoad=true;
        TrafficStop t6Late;
        t6Late.start(player,4,[]{return false;});
        expect(!t6Late.hasShoulder);
        const auto clockL=t6Late.deadline-1000;
        noRoad=false;worldRoadEdge=4.5f;
        t6Late.update(player,true,4,clockL);
        expect(t6Late.hasShoulder && t6Late.approachGrants==1 && t6Late.deadline>clockL+8000 && t6Late.deadline<=clockL+20000);
        expect(stopLogged("Pull-over / approach time / "));
        // Bounded: two grants per stop. Wandering without a point never extends it.
        t6Late.grantApproach(padPosition,5.f,clockL+5000);
        const auto secondDeadline=t6Late.deadline;
        t6Late.grantApproach(padPosition,5.f,clockL+9000);
        expect(t6Late.approachGrants==2 && t6Late.deadline==secondDeadline && secondDeadline>clockL+9000);
        t6Late.end();
        tsNodes=false;roadSideLine=0.f;worldRoadEdge=0.f;padPosition={0,15.f,0,0};trafficSpeed=0.f;testHeading=0;
        vh::runtime.call=callBefore;
        puts("Pull-over Test6: node-jump arrival kept and lane-backed jump refused, near-point straighten (23 deg waits, 4 deg kept, 34 deg refused), bike-lane slide, bridge node level, approach time bound passed.");
    }
    {
        // ---- 0.7 Test7 replays (Florinida FR.log, UTC 00:42-00:44) ----
        // A right-turn bay: between y t7BayFrom and t7BayTo drivable road reaches 9.6 m.
        static float t7BayFrom=1e9f,t7BayTo=-1e9f;
        const auto callBefore7=vh::runtime.call;
        vh::runtime.call=[]()->uint64_t*{
            if(current==0x03AC94F6EDA40B54ull && worldRoadEdge>0.f){
                Vector3 p{};memcpy(&p,args.data(),sizeof(p));
                std::fill(std::begin(ret),std::end(ret),0);
                ret[0]=p.x<(p.y>=t7BayFrom && p.y<=t7BayTo?9.6f:worldRoadEdge);return ret;
            }
            return ::call();
        };
        // Bobcat 00:42:49-57: "margin edge 5.50 m" chosen, then "not beside the road edge" on
        // arrival as a turn lane opened beside it. The bay 3-17 m past the first margin
        // point now refuses it at the choice; the margin past the bay is chosen and parks.
        hasCurb=true;roadSideLine=0.f;worldRoadEdge=6.1f;padPosition={0,15.f,0,0};trafficSpeed=0.f;testHeading=0;
        t7BayFrom=34.f;t7BayTo=48.f;
        fleetSamples.clear();
        TrafficStop t7Bay;
        t7Bay.start(player,4,[]{return false;});
        expect(stopLogged("Pull-over / roadside rejected / paved lane widens to the right / road 7.3 m right at +4.5 m / right 4.7 m / ahead 16.0 m"));
        expect(t7Bay.hasShoulder && std::abs(t7Bay.curb.x-4.7f)<.01f && std::abs(t7Bay.curb.y-55.f)<.01f);
        expect(stopLogged("Pull-over / stop point / margin edge 6.00 m / right 4.7 m / ahead 40.0 m"));
        // The arrival re-check agrees: at the refused point, with the edge answer 3 m out as
        // in the log, it finds the bay and says where.
        const float edgeOffsetBefore=curbEdgeOffset;curbEdgeOffset=3.f;
        const char* bayWhy=t7Bay.arrivalProblem({4.7f,31.f,0,0});
        expect(bayWhy && std::string(bayWhy)=="not beside the road edge" &&
               std::string(TrafficStop::problemDetail)==" / edge 3.0 m away, road 2.6 m right at +4.5 m");
        curbEdgeOffset=edgeOffsetBefore;
        padPosition={4.7f,54.f,0,0};trafficSpeed=.3f;
        const auto clock7=t7Bay.lastProgress+1000;
        t7Bay.update(player,true,4,clock7);
        expect(t7Bay.haltIssued && parkingBrake);
        trafficSpeed=0.f;
        for(ULONGLONG i=1;i<=5;++i)t7Bay.update(player,true,4,clock7+i*250);
        expect(t7Bay.parked && takeUnitEvent()==UnitEvent::TrafficStop && !takeUnitEvent());
        t7Bay.end();t7BayFrom=1e9f;t7BayTo=-1e9f;
        // Hellion 00:43:50-59: a road-side point in a right-turn lane, cross street beyond
        // the 8 m check; it stopped there blocking the lane. A cross street 16-24 m ahead
        // now refuses the point, and the stop goes beyond the junction.
        roadSideLine=4.f;worldRoadEdge=4.5f;padPosition={0,15.f,0,0};trafficSpeed=0.f;
        junctionFrom=50.f;junctionTo=70.f;
        fleetSamples.clear();
        TrafficStop t7Turn;
        t7Turn.start(player,4,[]{return false;});
        expect(stopLogged("Pull-over / roadside rejected / junction ahead / cross street 24 m ahead / node "));
        expect(t7Turn.hasShoulder && std::abs(t7Turn.curb.x-4.f)<.01f && t7Turn.curb.y-8.f>junctionTo);
        t7Turn.end();
        // The same junction met on arrival: refused before braking, then a point beyond it.
        junctionFrom=junctionTo=0.f;
        TrafficStop t7Arrive;
        t7Arrive.start(player,4,[]{return false;});
        expect(t7Arrive.hasShoulder && std::abs(t7Arrive.curb.y-31.f)<.01f);
        junctionFrom=50.f;junctionTo=70.f;
        padPosition={4.f,30.f,0,0};trafficSpeed=.3f;
        const auto clock8=t7Arrive.lastProgress+1000;
        t7Arrive.update(player,true,4,clock8);
        expect(!t7Arrive.haltIssued && !t7Arrive.hasShoulder && !parkingBrake && !takeUnitEvent() &&
               stopLogged("Pull-over / stop rejected / junction ahead / cross street 24 m ahead"));
        padPosition={0,30.f,0,0};trafficSpeed=8.f;t7Arrive.update(player,true,4,clock8+600);
        expect(t7Arrive.hasShoulder && t7Arrive.curb.y-8.f>junctionTo && !t7Arrive.haltIssued);
        t7Arrive.end();
        junctionFrom=junctionTo=0.f;roadSideLine=0.f;worldRoadEdge=0.f;padPosition={0,15.f,0,0};trafficSpeed=0.f;
        vh::runtime.call=callBefore7;
        puts("Pull-over Test7: turn-bay margin refused at choice and arrival with probe logged, margin past the bay parked, junction-ahead turn lane refused at choice and on arrival passed.");
    }
    {
        // ---- 0.7 Test8 replays ----
        // Black SUV: a road-side point 7.8 m right, valid when chosen (limit 11 m), was
        // re-sampled at 36 m by the old 7.5 m limit. A car parked 10 m short of it and
        // answers beyond it 11.8 m out made the re-sample fail: no point, no final, crawl.
        const auto nearby8=nearbyList;const auto queued8=queuedAt;
        hasCurb=true;roadSideLine=7.8f;worldRoadEdge=8.3f;testHeading=0;
        roadSideGapFrom=62.5f;roadSideGapTo=1000.f;
        const float suvLead=15.f+TrafficStop::stoppingLead(12.5f);
        auto suvStart=[&](TrafficStop& s8){
            padPosition={0,15.f,0,0};trafficSpeed=12.5f;
            queuedAt={7.8f,suvLead-9.9f,0,0};nearbyList={0,0,2,0,0,car.a,car.b,queuedCar.a,queuedCar.b};
            s8.start(player,4,[]{return false;});
            expect(s8.hasShoulder && !s8.finalApproach && std::abs(s8.curb.x-7.8f)<.01f && std::abs(s8.curb.y-suvLead)<.01f);
        };
        TrafficStop suv;
        suvStart(suv);
        padPosition={0,suvLead-34.f,0,0};trafficSpeed=10.f;
        const auto suvOrders=parkingOrders;
        suv.update(player,true,4,suv.lastProgress+1000);
        expect(suv.hasShoulder && suv.finalApproach && std::abs(suv.curb.y-suvLead)<.01f && parkingOrders==suvOrders+1);
        suv.end();
        // From 20 m the same 7.8 m point is a 1 in 2.6 merge: re-sampled, nothing new,
        // dropped with the reason logged. The search then holds 8 m/s, not a 5 m/s crawl.
        TrafficStop suvSteep;
        suvStart(suvSteep);
        padPosition={0,suvLead-20.f,0,0};trafficSpeed=10.f;
        fleetSamples.clear();
        const auto clock9=suvSteep.lastProgress+1000;
        suvSteep.update(player,true,4,clock9);
        expect(!suvSteep.hasShoulder && stopLogged("Pull-over / target lost / merge 7.8 m right in 20.0 m, no new point"));
        for(ULONGLONG i=1;i<=6;++i)suvSteep.update(player,true,4,clock9+i*500);
        expect(!suvSteep.hasShoulder && std::abs(suvSteep.cruise-TrafficStop::searchCruise)<.01f);
        suvSteep.end();
        // Already in line 10 m short (no merge left): the failed re-sample keeps the point
        // while it is still free, and drops it once a car stands in it.
        TrafficStop suvLine;
        suvStart(suvLine);
        queuedAt={100.f,-100.f,0,0};padPosition={7.5f,suvLead-10.f,0,0};trafficSpeed=4.f;
        suvLine.update(player,true,4,suvLine.lastProgress+1000);
        expect(suvLine.hasShoulder && suvLine.finalApproach && std::abs(suvLine.curb.y-suvLead)<.01f);
        suvLine.end();
        TrafficStop suvTaken;
        suvStart(suvTaken);
        queuedAt={7.8f,suvLead+1.f,0,0};padPosition={7.5f,suvLead-10.f,0,0};trafficSpeed=4.f;
        fleetSamples.clear();
        suvTaken.update(player,true,4,suvTaken.lastProgress+1000);
        expect(!suvTaken.hasShoulder && stopLogged("Pull-over / target lost / merge 0.3 m right in 10.0 m, no new point"));
        suvTaken.end();
        nearbyList=nearby8;queuedAt=queued8;roadSideGapFrom=1e9f;roadSideGapTo=-1e9f;
        // Black pickup: road-side answer on the lane line 5.2 m right, drivable road to
        // 5.4 m, a level bike strip and a 15 cm kerb at 7.0 m (1.8 m beyond). It stopped
        // at the answer and was announced in traffic.
        const auto callBefore8=vh::runtime.call;
        vh::runtime.call=[]()->uint64_t*{
            static Vector3 ray[2]{};
            if(current==0x5CE1AA79C886F927ull){
                memcpy(&ray[0],&args.at(0),sizeof(Vector3));memcpy(&ray[1],&args.at(2),sizeof(Vector3));
                std::fill(std::begin(ret),std::end(ret),0);ret[0]=78;return ret;
            }
            if(current==0xAEF704E212175383ull && args.at(0)==78){
                *reinterpret_cast<uint64_t*>(args.at(1))=ray[1].z<ray[0].z;
                const Vector3 at{ray[0].x,ray[0].y,ray[0].x>=7.f?.15f:0.f,0},up{0,0,1,0};
                memcpy(reinterpret_cast<void*>(args.at(2)),&at,sizeof(at));
                memcpy(reinterpret_cast<void*>(args.at(3)),&up,sizeof(up));
                std::fill(std::begin(ret),std::end(ret),0);ret[0]=2;return ret;
            }
            return ::call();
        };
        roadSideLine=5.2f;worldRoadEdge=5.4f;padPosition={0,15.f,0,0};trafficSpeed=0.f;
        fleetSamples.clear();
        TrafficStop kerbStop;
        kerbStop.start(player,4,[]{return false;});
        // Kerb measured 1.75 m beyond the answer (last level sample 6.95 m): park 1.3 m inside.
        expect(kerbStop.hasShoulder && std::abs(kerbStop.curb.x-5.65f)<.01f && std::abs(kerbStop.curb.y-37.f)<.01f);
        expect(stopLogged("Pull-over / stop point / road side, kerb 1.75 m beyond / right "));
        padPosition={5.65f,36.f,0,0};trafficSpeed=.3f;
        const auto clockU=kerbStop.lastProgress+1000;
        kerbStop.update(player,true,4,clockU);
        expect(kerbStop.haltIssued && parkingBrake);
        trafficSpeed=0.f;
        for(ULONGLONG i=1;i<=5;++i)kerbStop.update(player,true,4,clockU+i*250);
        expect(kerbStop.parked && takeUnitEvent()==UnitEvent::TrafficStop && !takeUnitEvent());
        kerbStop.end();
        // The Test8 target itself (the lane line): at it the kerb is 1.75 m right of the
        // car's centre. One final park, then refused; never braked or announced.
        padPosition={0,15.f,0,0};
        TrafficStop onLine;
        onLine.start(player,4,[]{return false;});
        onLine.curb={5.2f,37.f,0,0};
        padPosition={5.2f,36.f,0,0};trafficSpeed=.3f;
        fleetSamples.clear();
        const auto clockW=onLine.lastProgress+1000;
        onLine.update(player,true,4,clockW);
        expect(!onLine.haltIssued && onLine.crept && stopLogged("Pull-over / final park / not at the kerb / kerb 1.75 m right of centre"));
        onLine.update(player,true,4,clockW+5250);
        expect(!onLine.haltIssued && !onLine.hasShoulder && !onLine.parked && !takeUnitEvent() &&
               stopLogged("Pull-over / stop rejected / not at the kerb / kerb 1.75 m right of centre"));
        onLine.end();
        // A cyclist (any vehicle) on the strip: the answer is refused, not used half in lane.
        nearbyList={0,0,2,0,0,car.a,car.b,queuedCar.a,queuedCar.b};queuedAt={7.9f,37.f,0,0};
        padPosition={0,15.f,0,0};fleetSamples.clear();
        TrafficStop cyclist;
        cyclist.start(player,4,[]{return false;});
        expect(stopLogged("Pull-over / roadside rejected / kerb strip occupied / kerb 1.75 m beyond the road side") &&
               !(cyclist.hasShoulder && std::abs(cyclist.curb.y-37.f)<1.f));
        cyclist.end();
        nearbyList=nearby8;queuedAt=queued8;
        // Test9: road-side answer 4.0 m right, drivable road to 5.8 m, level ground (kerb
        // beyond reach). Stopped 1.2 m short of the point, the near edge answer used to
        // skip the road probes: announced inside the lane. Now one final park, then refused.
        roadSideLine=4.f;worldRoadEdge=5.8f;padPosition={0,15.f,0,0};trafficSpeed=0.f;
        TrafficStop flatLane;
        flatLane.start(player,4,[]{return false;});
        expect(flatLane.hasShoulder && std::abs(flatLane.curb.x-4.f)<.01f && std::abs(flatLane.curb.y-31.f)<.01f);
        padPosition={2.8f,30.f,0,0};trafficSpeed=.3f;
        fleetSamples.clear();
        const auto clockF=flatLane.lastProgress+1000;
        flatLane.update(player,true,4,clockF);
        expect(!flatLane.haltIssued && flatLane.crept &&
               stopLogged("Pull-over / final park / traffic lane to the right / level ground, road 2.6 m right over the car's length"));
        flatLane.update(player,true,4,clockF+5250);
        expect(!flatLane.haltIssued && !flatLane.hasShoulder && !flatLane.parked && !takeUnitEvent() &&
               stopLogged("Pull-over / stop rejected / traffic lane to the right / level ground"));
        flatLane.end();
        // Same ground, car at the point: the road 2.6 m right is gone, so it parks.
        padPosition={0,15.f,0,0};trafficSpeed=0.f;
        TrafficStop flatCurb;
        flatCurb.start(player,4,[]{return false;});
        padPosition={4.f,30.f,0,0};trafficSpeed=.3f;
        const auto clockC=flatCurb.lastProgress+1000;
        flatCurb.update(player,true,4,clockC);
        expect(flatCurb.haltIssued && parkingBrake);
        trafficSpeed=0.f;
        for(ULONGLONG i=1;i<=5;++i)flatCurb.update(player,true,4,clockC+i*250);
        expect(flatCurb.parked && takeUnitEvent()==UnitEvent::TrafficStop && !takeUnitEvent());
        flatCurb.end();
        vh::runtime.call=callBefore8;
        roadSideLine=0.f;worldRoadEdge=0.f;padPosition={0,15.f,0,0};trafficSpeed=0.f;
        puts("Pull-over Test8: 7.8 m point kept into the final approach, steep merge dropped with reason and 8 m/s search, in-line keep only while free, pickup parked at the measured kerb over the bike strip, lane-line arrival refused, occupied strip refused.");
    }
    {
        // ---- 0.7 Test9 replays ----
        // World-fixed: drivable graph to 4.5 m, the map answer 6.0 m right on a level paved
        // strip beside it (off the graph), ground level up to a 15 cm kerb at t9Kerb.
        // The car's frame turns with its heading. The old code slid the answer 0.5 m left
        // onto the lane edge; Test9 cars stopped there angled 13-16 degrees, rear in traffic.
        static float t9Kerb=7.f;
        // Test11 additions: one pedestrian (handle 93) in the nearby roster at t12PedAt, a pole
        // at t12Pole that stops level rays within 0.3 m, and a 2.4 x 6.6 m body for every model.
        static bool t12PedOn=false,t12Wide=false;
        static Vector3 t12PedAt{},t12Pole{1e9f,1e9f,0,0};
        const auto callBefore9=vh::runtime.call;
        vh::runtime.call=[]()->uint64_t*{
            static Vector3 ray[2]{};
            auto arg=[](size_t i){Vector3 v{};memcpy(&v,&args.at(i),sizeof(v));return v;};
            if(current==0x8173B594DC070A03ull && t12PedOn){
                static std::array<uint64_t,7> roster{0,0,1,0,0,93,1};
                *reinterpret_cast<uintptr_t*>(args.at(2))=reinterpret_cast<uintptr_t>(roster.data());
                std::fill(std::begin(ret),std::end(ret),0);return ret;
            }
            if(current==0x6C660BB25792A0F9ull && args.at(0)==93){
                std::fill(std::begin(ret),std::end(ret),0);memcpy(ret,&t12PedAt,sizeof(t12PedAt));return ret;
            }
            if(current==0x2FAB58182347222Aull && t12Wide){
                float* lo=reinterpret_cast<float*>(args.at(1));float* hi=reinterpret_cast<float*>(args.at(2));
                lo[0]=-1.2f;lo[1]=-3.3f;lo[2]=-.5f;hi[0]=1.2f;hi[1]=3.3f;hi[2]=1.6f;
                std::fill(std::begin(ret),std::end(ret),0);return ret;
            }
            if((current==0xD3651963B68394E5ull || current==0x4F1ED7B7E7660CD7ull) && args.at(0)==car.a){
                const auto v=arg(2);const float c=std::cos(testHeading),s=std::sin(testHeading);
                Vector3 out{};
                if(current==0xD3651963B68394E5ull){
                    const float x=v.x-padPosition.x,y=v.y-padPosition.y;
                    out={c*x+s*y,-s*x+c*y,v.z-padPosition.z,0};
                }else out={padPosition.x+c*v.x-s*v.y,padPosition.y+s*v.x+c*v.y,padPosition.z+v.z,0};
                std::fill(std::begin(ret),std::end(ret),0);memcpy(ret,&out,sizeof(out));return ret;
            }
            if(current==0x5CE1AA79C886F927ull){
                ray[0]=arg(0);ray[1]=arg(2);
                std::fill(std::begin(ret),std::end(ret),0);ret[0]=76;return ret;
            }
            if(current==0xAEF704E212175383ull && args.at(0)==76){
                const bool downward=ray[1].z<ray[0].z;
                bool hit=downward;
                Vector3 at{ray[0].x,ray[0].y,ray[0].x>=t9Kerb?.15f:0.f,0},up{0,0,1,0};
                if(!downward && t12Pole.x<1e8f){
                    const float dx=ray[1].x-ray[0].x,dy=ray[1].y-ray[0].y,len=dx*dx+dy*dy;
                    const float t=len>0?std::clamp(((t12Pole.x-ray[0].x)*dx+(t12Pole.y-ray[0].y)*dy)/len,0.f,1.f):0.f;
                    at={ray[0].x+t*dx,ray[0].y+t*dy,ray[0].z+t*(ray[1].z-ray[0].z),0};up={-1,0,0,0};
                    hit=std::hypot(at.x-t12Pole.x,at.y-t12Pole.y)<.3f;
                }
                *reinterpret_cast<uint64_t*>(args.at(1))=hit;
                memcpy(reinterpret_cast<void*>(args.at(2)),&at,sizeof(at));
                memcpy(reinterpret_cast<void*>(args.at(3)),&up,sizeof(up));
                std::fill(std::begin(ret),std::end(ret),0);ret[0]=2;return ret;
            }
            return ::call();
        };
        const auto nearby9=nearbyList;const auto queued9=queuedAt;
        hasCurb=true;roadSideLine=6.f;worldRoadEdge=4.5f;testHeading=0;
        auto t9Start=[&](TrafficStop& s9){
            padPosition={0,15.f,0,0};trafficSpeed=0.f;testHeading=0;
            s9.start(player,4,[]{return false;});
        };
        // Parallel on the strip: graph edge read at 4.25 m (1.75 m left of the answer),
        // level to 6.85 m, so the car stands at 5.65 m with its left side 0.2 m clear of the
        // graph, kerb 1.25 m right of centre. It parks; the old code chose 5.5 m.
        fleetSamples.clear();
        TrafficStop t9Strip;
        t9Start(t9Strip);
        expect(t9Strip.hasShoulder && t9Strip.onStrip && std::abs(t9Strip.curb.x-5.65f)<.01f && std::abs(t9Strip.curb.y-37.f)<.01f);
        expect(stopLogged("Pull-over / stop point / roadside strip, answer 1.75 m past the graph / right ") && !stopLogged("road side slid"));
        padPosition={5.65f,36.f,0,0};trafficSpeed=.3f;
        const auto clockS9=t9Strip.lastProgress+1000;
        t9Strip.update(player,true,4,clockS9);
        expect(t9Strip.haltIssued && parkingBrake);
        trafficSpeed=0.f;
        for(ULONGLONG i=1;i<=5;++i)t9Strip.update(player,true,4,clockS9+i*250);
        expect(t9Strip.parked && takeUnitEvent()==UnitEvent::TrafficStop && !takeUnitEvent());
        t9Strip.end();
        // Red Mesa 16 and Boxville 13 degrees, beside the point with nothing in the lane but
        // no measured kerb (level beyond): one final park, then refused, never announced.
        t9Kerb=20.f;
        for(const float angle:{.28f,.23f}){
            TrafficStop t9Angled;
            t9Start(t9Angled);
            expect(t9Angled.hasShoulder && std::abs(t9Angled.curb.x-5.65f)<.01f);
            padPosition={6.2f,36.f,0,0};testHeading=angle;trafficSpeed=.3f;
            fleetSamples.clear();
            char reason[96];
            sprintf_s(reason,"angled at the stop point / angle %.0f deg, no measured kerb",angle*57.2958f);
            const auto clockA9=t9Angled.lastProgress+1000;
            t9Angled.update(player,true,4,clockA9);
            expect(!t9Angled.haltIssued && t9Angled.crept && stopLogged((std::string("Pull-over / final park / ")+reason).c_str()));
            t9Angled.update(player,true,4,clockA9+5250);
            expect(!t9Angled.haltIssued && !t9Angled.hasShoulder && !t9Angled.parked && !takeUnitEvent() &&
                   stopLogged((std::string("Pull-over / stop rejected / ")+reason).c_str()));
            t9Angled.end();
        }
        // On a failed check in the cases below: the stop's flags and every captured log line.
        struct T9Trace {
            const char* name;
            const TrafficStop* stop;
            int armed=std::uncaught_exceptions();
            ~T9Trace(){
                if(std::uncaught_exceptions()<=armed)return;
                fprintf(stderr,"tests/traffic-stop.inc: FAILED in %s / shoulder %d strip %d crept %d halt %d parked %d / curb %.2f %.2f / car %.2f %.2f at %.2f rad / road edge %.2f / %zu log lines:\n",
                        name,int(stop->hasShoulder),int(stop->onStrip),int(stop->crept),int(stop->haltIssued),int(stop->parked),
                        stop->curb.x,stop->curb.y,padPosition.x,padPosition.y,testHeading,worldRoadEdge,fleetSamples.size());
                for(const auto& line:fleetSamples)fprintf(stderr,"  %s\n",line.c_str());
                fflush(stderr);
            }
        };
        {
            // Parallel, 0.18 m left of the point. The body comes from the model bounds (the
            // custody mock: 2.0 x 5.2 m), so its left corners reach 4.47 m, on the lane; a
            // nominal 1.9 m body would have cleared it at 4.52 m. Refused.
            TrafficStop t9Lane;
            T9Trace trace{"t9Lane",&t9Lane};
            t9Start(t9Lane);
            padPosition={5.47f,36.f,0,0};trafficSpeed=.3f;
            fleetSamples.clear();
            const auto clockL9=t9Lane.lastProgress+1000;
            t9Lane.update(player,true,4,clockL9);
            expect(!t9Lane.haltIssued && t9Lane.crept &&
                   stopLogged("Pull-over / final park / body in the lane / left front corner on the road, body 2.0 x 5.2 m"));
            t9Lane.update(player,true,4,clockL9+5250);
            expect(!t9Lane.haltIssued && !t9Lane.hasShoulder && !takeUnitEvent() && stopLogged("Pull-over / stop rejected / body in the lane"));
            t9Lane.end();
        }
        {
            // A kerb 1.5 m past the graph edge interrupts the strip: refused with the step, and
            // never slid onto the lane edge.
            t9Kerb=6.f;
            fleetSamples.clear();
            TrafficStop t9Kerbed;
            T9Trace trace{"t9Kerbed",&t9Kerbed};
            t9Start(t9Kerbed);
            expect(stopLogged("Pull-over / roadside rejected / roadside strip not level / step 2.0 m past the graph edge at -4.5 m") &&
                   !stopLogged("road side slid") && !(t9Kerbed.hasShoulder && t9Kerbed.onStrip));
            t9Kerbed.end();
        }
        {
            // A car on the strip at the first answer: that point is skipped, not slid around.
            t9Kerb=7.f;
            nearbyList={0,0,2,0,0,car.a,car.b,queuedCar.a,queuedCar.b};queuedAt={6.f,37.f,0,0};
            fleetSamples.clear();
            TrafficStop t9Taken;
            T9Trace trace{"t9Taken",&t9Taken};
            t9Start(t9Taken);
            // Test11: the next answer (43 m) is free itself but its way in passes 1.8 m from that
            // car, under body plus clearance: refused at choice. The one after (49 m) is used.
            expect(t9Taken.hasShoulder && t9Taken.onStrip && t9Taken.curb.y>48.9f && !stopLogged("road side slid") &&
                   stopLogged("Pull-over / roadside rejected / roadside strip entry occupied / standing vehicle "));
            t9Taken.end();
        }
        nearbyList=nearby9;queuedAt=queued9;
        // ---- 0.7 Test10 replays (fixes for Test11) ----
        // Hellion 13:21:47: the map answer 4.2 m right is on the graph (to 4.5 m); a hatched
        // buffer and bike lane run level to a kerb at 7.6 m. It stopped on the answer, in the
        // lane. Now the strip past the graph edge (read at 4.45 m) takes the body at 5.85 m.
        roadSideLine=4.2f;worldRoadEdge=4.5f;t9Kerb=7.6f;
        auto t11Start=[&](TrafficStop& s11){
            padPosition={0,15.f,0,0};trafficSpeed=12.f;testHeading=0;
            s11.start(player,4,[]{return false;});
        };
        const float t11Y=15.f+TrafficStop::stoppingLead(12.f);
        {
            fleetSamples.clear();
            TrafficStop t11Bike;
            T9Trace trace{"t11Bike",&t11Bike};
            t11Start(t11Bike);
            expect(t11Bike.hasShoulder && t11Bike.onStrip && std::abs(t11Bike.curb.x-5.85f)<.01f && std::abs(t11Bike.curb.y-t11Y)<.01f);
            expect(stopLogged("Pull-over / stop point / strip beyond the graph edge 0.25 m right of the answer / right "));
            padPosition={5.85f,t11Y-1.f,0,0};trafficSpeed=.3f;
            const auto clockH=t11Bike.lastProgress+1000;
            t11Bike.update(player,true,4,clockH);
            expect(t11Bike.haltIssued && parkingBrake);
            trafficSpeed=0.f;
            for(ULONGLONG i=1;i<=5;++i)t11Bike.update(player,true,4,clockH+i*250);
            expect(t11Bike.parked && takeUnitEvent()==UnitEvent::TrafficStop && !takeUnitEvent());
            t11Bike.end();
        }
        {
            // Controls, the answer kept (never a false downgrade): a cyclist on the strip, an
            // open level lot with no kerb, and a narrow edge whose kerb is within reach.
            nearbyList={0,0,2,0,0,car.a,car.b,queuedCar.a,queuedCar.b};queuedAt={7.f,t11Y,0,0};
            fleetSamples.clear();
            TrafficStop t11Taken;
            T9Trace trace{"t11Taken",&t11Taken};
            t11Start(t11Taken);
            expect(t11Taken.hasShoulder && !t11Taken.onStrip && std::abs(t11Taken.curb.x-4.2f)<.01f &&
                   stopLogged("Pull-over / road side kept / strip 0.25 m right: roadside strip occupied"));
            t11Taken.end();
            nearbyList=nearby9;queuedAt=queued9;
        }
        {
            t9Kerb=20.f;
            fleetSamples.clear();
            TrafficStop t11Lot;
            T9Trace trace{"t11Lot",&t11Lot};
            t11Start(t11Lot);
            expect(t11Lot.hasShoulder && !t11Lot.onStrip && std::abs(t11Lot.curb.x-4.2f)<.01f &&
                   stopLogged("Pull-over / road side kept / strip 0.25 m right: roadside strip not kerbed / no measured kerb or parked row beyond"));
            t11Lot.end();
        }
        {
            t9Kerb=5.5f;
            fleetSamples.clear();
            TrafficStop t11Narrow;
            T9Trace trace{"t11Narrow",&t11Narrow};
            t11Start(t11Narrow);
            expect(t11Narrow.hasShoulder && !t11Narrow.onStrip && std::abs(t11Narrow.curb.x-4.2f)<.01f &&
                   stopLogged("Pull-over / stop point / road side / right ") && !stopLogged("road side kept"));
            t11Narrow.end();
        }
        {
            // Pickup 13:19:03: refused "cross-street node" 3.57 m short of a validated point, for
            // a cross street 11.6 m behind the point that the choice (8 m) never sampled. The
            // arrival samples junctions about the point: it halts and is announced.
            roadSideLine=4.f;t9Kerb=5.f;padPosition={0,15.f,0,0};trafficSpeed=0.f;
            TrafficStop t11Short;
            T9Trace trace{"t11Short",&t11Short};
            t11Short.start(player,4,[]{return false;});
            expect(t11Short.hasShoulder && std::abs(t11Short.curb.x-4.f)<.01f && std::abs(t11Short.curb.y-31.f)<.01f);
            junctionFrom=19.f;junctionTo=20.f;
            padPosition={4.f,31.f-3.57f,0,0};trafficSpeed=.3f;
            fleetSamples.clear();
            const auto clockP=t11Short.lastProgress+1000;
            t11Short.update(player,true,4,clockP);
            expect(t11Short.haltIssued && !stopLogged("stop rejected / cross-street node"));
            trafficSpeed=0.f;
            for(ULONGLONG i=1;i<=5;++i)t11Short.update(player,true,4,clockP+i*250);
            expect(t11Short.parked && takeUnitEvent()==UnitEvent::TrafficStop && !takeUnitEvent());
            t11Short.end();
            // Control: a cross street over the point itself still refuses at the same spot.
            padPosition={0,15.f,0,0};trafficSpeed=0.f;junctionFrom=junctionTo=0.f;
            TrafficStop t11Cross;
            T9Trace crossTrace{"t11Cross",&t11Cross};
            t11Cross.start(player,4,[]{return false;});
            junctionFrom=28.f;junctionTo=34.f;
            padPosition={4.f,31.f-3.57f,0,0};trafficSpeed=.3f;
            fleetSamples.clear();
            t11Cross.update(player,true,4,t11Cross.lastProgress+1000);
            expect(!t11Cross.haltIssued && !t11Cross.hasShoulder && stopLogged("Pull-over / stop rejected / cross-street node"));
            t11Cross.end();junctionFrom=junctionTo=0.f;
        }
        {
            // Animus 13:20:47: the corrective park was refused 1.1 m short while still moving at
            // 4.6 mph. Strip world as above (answer 6.0 m, graph to 4.5 m, open level beyond).
            roadSideLine=6.f;worldRoadEdge=4.5f;t9Kerb=20.f;
            TrafficStop t11Settle;
            T9Trace trace{"t11Settle",&t11Settle};
            t9Start(t11Settle);
            expect(t11Settle.onStrip && std::abs(t11Settle.curb.x-5.65f)<.01f && std::abs(t11Settle.curb.y-37.f)<.01f);
            padPosition={5.47f,36.f,0,0};trafficSpeed=.3f;
            fleetSamples.clear();
            const auto clockM=t11Settle.lastProgress+1000;
            t11Settle.update(player,true,4,clockM);
            expect(t11Settle.crept && stopLogged("Pull-over / final park / body in the lane"));
            // Still correcting, body still over the lane line, 2.06 m/s: no verdict yet.
            padPosition={5.45f,36.2f,0,0};trafficSpeed=2.06f;
            t11Settle.update(player,true,4,clockM+1000);
            expect(t11Settle.hasShoulder && !t11Settle.haltIssued && !stopLogged("stop rejected"));
            // Settled on the point inside the window: halted and announced.
            padPosition={5.65f,36.6f,0,0};trafficSpeed=.2f;
            t11Settle.update(player,true,4,clockM+2000);
            expect(t11Settle.haltIssued && !stopLogged("stop rejected"));
            trafficSpeed=0.f;
            for(ULONGLONG i=1;i<=5;++i)t11Settle.update(player,true,4,clockM+2000+i*250);
            expect(t11Settle.parked && takeUnitEvent()==UnitEvent::TrafficStop && !takeUnitEvent());
            t11Settle.end();
            // Control: settled inside the window but still over the line: refused, as before.
            TrafficStop t11Over;
            T9Trace overTrace{"t11Over",&t11Over};
            t9Start(t11Over);
            padPosition={5.47f,36.f,0,0};trafficSpeed=.3f;
            const auto clockO=t11Over.lastProgress+1000;
            t11Over.update(player,true,4,clockO);
            padPosition={5.45f,36.2f,0,0};trafficSpeed=.2f;
            fleetSamples.clear();
            t11Over.update(player,true,4,clockO+2000);
            expect(!t11Over.haltIssued && !t11Over.hasShoulder && !takeUnitEvent() && stopLogged("Pull-over / stop rejected / body in the lane"));
            t11Over.end();
        }
        // ---- Test11: unkerbed roadside strips with a parked row (Test10 Hellion photo, Animus apron) ----
        // On-graph answer 4.2 m right, graph to 4.5 m, level beyond with no kerb. A parked
        // vehicle (2.0 x 5.2 m) stands at x 10, 3 m along: its near side 4.55 m past the graph
        // edge, beyond the parked body (to 2.85 m) plus 1 m.
        roadSideLine=4.2f;worldRoadEdge=4.5f;t9Kerb=20.f;
        auto t12Row=[&](float x){nearbyList={0,0,2,0,0,car.a,car.b,queuedCar.a,queuedCar.b};queuedAt={x,t11Y+3.f,0,0};};
        {
            t12Row(10.f);
            fleetSamples.clear();
            TrafficStop t12Strip;
            T9Trace trace{"t12Strip",&t12Strip};
            t11Start(t12Strip);
            expect(t12Strip.hasShoulder && t12Strip.onStrip && std::abs(t12Strip.curb.x-5.85f)<.01f &&
                   stopLogged("Pull-over / stop point / strip beyond the graph edge 0.25 m right of the answer, parked row "));
            padPosition={5.85f,t11Y-1.f,0,0};trafficSpeed=.3f;
            const auto clockR=t12Strip.lastProgress+1000;
            t12Strip.update(player,true,4,clockR);
            expect(t12Strip.haltIssued);
            trafficSpeed=0.f;
            for(ULONGLONG i=1;i<=5;++i)t12Strip.update(player,true,4,clockR+i*250);
            expect(t12Strip.parked && takeUnitEvent()==UnitEvent::TrafficStop && !takeUnitEvent());
            t12Strip.end();
        }
        // Negatives, the answer kept: the row too close (near side 3.15 m, under 3.4 m), the row
        // deep in a lot (centre 10 m out), a pedestrian on the way in, a pole beside the body.
        for(const float rowX:{8.6f,14.5f}){
            t12Row(rowX);
            fleetSamples.clear();
            TrafficStop t12NoRow;
            T9Trace trace{"t12NoRow",&t12NoRow};
            t11Start(t12NoRow);
            expect(t12NoRow.hasShoulder && !t12NoRow.onStrip && std::abs(t12NoRow.curb.x-4.2f)<.01f &&
                   stopLogged("Pull-over / road side kept / strip 0.25 m right: roadside strip not kerbed / no measured kerb or parked row beyond"));
            t12NoRow.end();
        }
        {
            t12Row(10.f);t12PedOn=true;t12PedAt={4.8f,t11Y-6.f,0,0};
            fleetSamples.clear();
            TrafficStop t12Ped;
            T9Trace trace{"t12Ped",&t12Ped};
            t11Start(t12Ped);
            expect(t12Ped.hasShoulder && !t12Ped.onStrip && std::abs(t12Ped.curb.x-4.2f)<.01f &&
                   stopLogged("Pull-over / road side kept / strip 0.25 m right: roadside strip entry occupied / pedestrian "));
            t12Ped.end();t12PedOn=false;
        }
        {
            t12Row(10.f);t12Pole={6.85f,t11Y,0,0};
            fleetSamples.clear();
            TrafficStop t12Pole9;
            T9Trace trace{"t12Pole",&t12Pole9};
            t11Start(t12Pole9);
            expect(t12Pole9.hasShoulder && !t12Pole9.onStrip && std::abs(t12Pole9.curb.x-4.2f)<.01f &&
                   stopLogged("Pull-over / road side kept / strip 0.25 m right: roadside strip obstructed"));
            t12Pole9.end();t12Pole={1e9f,1e9f,0,0};
        }
        {
            // Revalidated before the final park: a pedestrian steps onto the chosen footprint.
            t12Row(10.f);
            TrafficStop t12Late;
            T9Trace trace{"t12Late",&t12Late};
            t11Start(t12Late);
            expect(t12Late.onStrip && std::abs(t12Late.curb.x-5.85f)<.01f);
            padPosition={0,t11Y-20.f,0,0};trafficSpeed=8.f;
            const auto clockV=t12Late.lastProgress+1000;
            t12Late.update(player,true,4,clockV);
            expect(t12Late.finalApproach && !t12Late.parking);
            t12PedOn=true;t12PedAt={5.85f,t11Y,0,0};
            padPosition={2.5f,t11Y-12.f,0,0};trafficSpeed=5.f;
            fleetSamples.clear();
            t12Late.update(player,true,4,clockV+500);
            expect(!t12Late.hasShoulder && !t12Late.parking && stopLogged("Pull-over / stop rejected / roadside strip entry occupied / pedestrian "));
            t12Late.end();t12PedOn=false;
        }
        nearbyList=nearby9;queuedAt=queued9;
        {
            // A 2.4 x 6.6 m body on the Test9 strip (answer 6.0 m, graph to 4.5 m, kerb 7.0 m):
            // it needs level ground 3.0 m past the edge, so the strip is refused at choice
            // instead of being taken at 5.65 m and refused on arrival with a corner on the lane.
            roadSideLine=6.f;worldRoadEdge=4.5f;t9Kerb=7.f;t12Wide=true;
            fleetSamples.clear();
            TrafficStop t12Wide9;
            T9Trace trace{"t12Wide",&t12Wide9};
            t9Start(t12Wide9);
            expect(stopLogged("Pull-over / roadside rejected / roadside strip not level / step 3.0 m past the graph edge at -4.5 m") &&
                   !(t12Wide9.hasShoulder && t12Wide9.onStrip) && !stopLogged("road side slid"));
            t12Wide9.end();
            // With the kerb at 7.5 m it fits: inset 1.6 m (half width plus 0.4), parked at 5.85 m.
            t9Kerb=7.5f;
            TrafficStop t12Fits;
            T9Trace fitsTrace{"t12Fits",&t12Fits};
            t9Start(t12Fits);
            expect(t12Fits.hasShoulder && t12Fits.onStrip && std::abs(t12Fits.curb.x-5.85f)<.01f);
            padPosition={5.85f,36.f,0,0};trafficSpeed=.3f;
            const auto clockW9=t12Fits.lastProgress+1000;
            t12Fits.update(player,true,4,clockW9);
            expect(t12Fits.haltIssued);
            trafficSpeed=0.f;
            for(ULONGLONG i=1;i<=5;++i)t12Fits.update(player,true,4,clockW9+i*250);
            expect(t12Fits.parked && takeUnitEvent()==UnitEvent::TrafficStop && !takeUnitEvent());
            t12Fits.end();t12Wide=false;t9Kerb=7.f;
        }
        nearbyList=nearby9;queuedAt=queued9;
        vh::runtime.call=callBefore9;
        roadSideLine=0.f;worldRoadEdge=0.f;padPosition={0,15.f,0,0};trafficSpeed=0.f;testHeading=0;
        puts("Pull-over Test9: parallel stop on the strip beside the lane, 13 and 16 degrees refused without a kerb, body on the lane refused, kerb-interrupted strip refused without a slide, occupied answer skipped.");
    }
    while(!result().empty()){}
    signalLights=lightsBefore;fieldDriving=fieldBefore;hasCurb=curbBefore;desired.duty=dutyOnStop;
    padPosition=padBefore;officerPosition=officerBefore;trafficSpeed=speedBefore;
    puts("Pull-over: wide junction, bridge-style fallback 8 m short, passed point, in-lane final park, junction yield, curb success and Test #2 short-arrival, driveway, three-lane and occupied-curb replays passed.");
}
