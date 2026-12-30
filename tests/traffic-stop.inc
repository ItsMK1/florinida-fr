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
    for(ULONGLONG i=1;i<=24;++i)tickTo(wide,clock0+i*250);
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
    tickTo(corner,clock1);
    expect(!corner.haltIssued && !corner.hasShoulder && !corner.parked && !parkingBrake && !takeUnitEvent());
    expect(stopLogged("Pull-over / stop rejected / cross-street node") && stopHaltsReleased==haltsBefore);
    padPosition.x=0;trafficSpeed=8.f;tickTo(corner,clock1+600); // back in its lane
    expect(corner.hasShoulder && corner.curb.y>junctionTo && !corner.haltIssued);
    corner.end();junctionFrom=junctionTo=0.f;
    // Real curb: brake on a close arrival, re-check, announce once, movement logged.
    padPosition={0,15.f,0,0};trafficSpeed=12.f;
    TrafficStop curbStop;
    curbStop.start(player,4,[]{return false;});
    padPosition=curbStop.curb;padPosition.y-=1.f;trafficSpeed=.3f;
    const auto clock2=curbStop.lastProgress+1000;
    tickTo(curbStop,clock2);
    expect(curbStop.haltIssued && parkingBrake && stopLogged("Pull-over / braking at roadside"));
    trafficSpeed=0.f;
    for(ULONGLONG i=1;i<=5;++i)tickTo(curbStop,clock2+i*250);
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
    tickTo(drifted,clock3);expect(drifted.haltIssued);
    // The road itself runs on 3 m further: a map answer alone no longer outweighs the ground (0.7 Test #2).
    curbEdgeOffset=3.f;worldRoadEdge=7.5f;trafficSpeed=0.f;
    const auto released=stopHaltsReleased;
    for(ULONGLONG i=1;i<=4;++i)tickTo(drifted,clock3+i*250);
    curbEdgeOffset=worldRoadEdge=0.f;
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
    tickTo(guarded,clock4);expect(guarded.haltIssued);
    curbEdgeOffset=3.f;worldRoadEdge=7.5f;trafficSpeed=0.f;
    for(ULONGLONG i=1;i<=5;++i)tickTo(guarded,clock4+i*250);
    curbEdgeOffset=worldRoadEdge=0.f;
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
        // R13: the driver signals for half a second before steering, then parks (R19).
        const auto clock5=fallback.lastProgress;
        for(ULONGLONG i=1;i<=3;++i)tickTo(fallback,clock5+i*250);
        expect(fallback.finalApproach && fallback.parking);
        padPosition={1.5f,23.f,0,0};trafficSpeed=.3f;
        for(ULONGLONG i=4;i<=18;++i)tickTo(fallback,clock5+i*250);
        expect(!fallback.haltIssued && !fallback.parked && !parkingBrake && !takeUnitEvent());
        expect(stopLogged("Pull-over / stop rejected / stranded short of the stop point"));
        // Back in lane further on: a new fallback shoulder ahead.
        // Searches run every 500 ms; leave a full second before the next one.
        padPosition={0,40.f,0,0};trafficSpeed=5.f;
        tickTo(fallback,clock5+6000);
        expect(fallback.hasShoulder && std::abs(fallback.curb.x-2.7f)<.01f && fallback.curb.y>50.f);
        // Sailing past it slowly under the park task: look again, never wait.
        padPosition={2.7f,fallback.curb.y+6.f,0,0};trafficSpeed=1.f;
        tickTo(fallback,clock5+6250);
        expect(!fallback.hasShoulder && !fallback.haltIssued && stopLogged("passed the stop point"));
        padPosition={0,padPosition.y+20.f,0,0};trafficSpeed=5.f;
        tickTo(fallback,clock5+6500);
        // R13 ended this command after two different failed spots. Since R18 the driver goes on to a
        // third place, up to ten within 90 s. Exercise a fresh arrival below.
        expect(fallback.driver==civilian && fallback.stopRejects==2 && fallback.hasShoulder && fallback.curb.y>padPosition.y+12.f &&
               !fallback.haltIssued && !parkingBrake && !takeUnitEvent());
        fallback.end();
        padPosition={0,15.f,0,0};trafficSpeed=0.f;
        fallback.start(player,4,[]{return false;});
        expect(fallback.hasShoulder && fallback.driver==civilian && !fallback.pursuit);
        const auto fallbackArrival=fallback.requestedAt+250;
        // A true close arrival with nothing drivable to the right: brake, then announce once.
        padPosition=fallback.curb;padPosition.y-=1.f;trafficSpeed=.3f;
        tickTo(fallback,fallbackArrival);
        expect(fallback.haltIssued && parkingBrake && !fallback.parked);
        trafficSpeed=0.f;
        for(ULONGLONG i=1;i<=5;++i)tickTo(fallback,fallbackArrival+i*250);
        expect(fallback.parked && takeUnitEvent()==UnitEvent::TrafficStop && !takeUnitEvent());
        fallback.end();
        // Close to the same point but still 1.2 m into the lane: road continues right.
        padPosition={0,15.f,0,0};trafficSpeed=0.f;
        TrafficStop inLane;
        inLane.start(player,4,[]{return false;});
        const auto clock6=inLane.lastProgress+750;
        tickTo(inLane,clock6);expect(inLane.finalApproach);
        padPosition={1.5f,30.f,0,0};trafficSpeed=.3f;
        // 0.7 Test #2: one slow final park onto the same curb first, never a halt in the lane.
        tickTo(inLane,clock6+250);
        expect(!inLane.haltIssued && !parkingBrake && stopLogged("final park / traffic lane to the right") && inLane.crept);
        // The car never gets there: refused once the park is spent, still no halt or prompt.
        for(ULONGLONG i=2;i<=24;++i)tickTo(inLane,clock6+i*250);
        expect(!inLane.haltIssued && !inLane.parked && !parkingBrake && !takeUnitEvent() && stopLogged("stop rejected / "));
        inLane.end();
        // Test5 video: a paved margin wider than a shoulder (lane plus bike lane, edge 6.1 m
        // right). The old 3.5 and 2.7 m samples both found road 2 m further right and gave up.
        worldRoadEdge=6.1f;padPosition={0,15.f,0,0};trafficSpeed=0.f;
        // A mapped point near the lane line should yield to the wider surveyed margin.
        hasCurb=true;roadSideLine=2.5f;
        TrafficStop wideMargin;
        wideMargin.start(player,4,[]{return false;});
        expect(wideMargin.hasShoulder && std::abs(wideMargin.curb.x-4.7f)<.01f);
        wideMargin.end();roadSideLine=0.f;hasCurb=false;
        TrafficStop margin;
        margin.start(player,4,[]{return false;});
        expect(margin.hasShoulder && std::abs(margin.curb.x-4.7f)<.01f && std::abs(margin.curb.y-31.f)<.01f);
        // Steering: a final approach along the road to the margin point, then brake and announce once.
        // R19: after half a second of signalling, PARK leaves the lane. There is no straight drive before it.
        const auto marginOrders=parkingOrders,marginParks=alignOrders;
        for(ULONGLONG i=1;i<=3;++i)tickTo(margin,margin.requestedAt+i*250);
        expect(margin.finalApproach && std::abs(margin.roadHeading)<.01f && margin.parking &&
               alignOrders==marginParks+1 && parkingOrders==marginOrders);
        padPosition=margin.curb;padPosition.y-=1.f;trafficSpeed=.3f;
        const auto clockM=margin.lastProgress+1000;
        tickTo(margin,clockM);
        expect(margin.haltIssued && parkingBrake);
        trafficSpeed=0.f;
        for(ULONGLONG i=1;i<=5;++i)tickTo(margin,clockM+i*250);
        expect(margin.parked && takeUnitEvent()==UnitEvent::TrafficStop && !takeUnitEvent());
        margin.end();
        // Blocked space: a car parked in that margin. Leave the full diagonal entry clear, never back into the lane.
        const auto marginNearby=nearbyList;const auto marginQueued=queuedAt;
        padPosition={0,15.f,0,0};trafficSpeed=0.f;
        queuedAt={4.7f,30.f,0,0};nearbyList={0,0,2,0,0,car.a,car.b,queuedCar.a,queuedCar.b};
        TrafficStop marginBlocked;
        marginBlocked.start(player,4,[]{return false;});
        expect(marginBlocked.hasShoulder && std::abs(marginBlocked.curb.x-4.7f)<.01f && std::abs(marginBlocked.curb.y-43.f)<.01f);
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
            // answer stays off the road even slid 2 m. Both refused as in Test5, with the measure logged.
            // R12: level open ground that takes the whole body is a place from the first search on: just
            // past the road, never the answer 9 m right and never half in the lane.
            kerbRise=0.f;
            TrafficStop forecourt;
            forecourt.start(player,4,[]{return false;});
            expect(forecourt.hasShoulder && forecourt.onStrip && std::abs(forecourt.curb.x-6.15f)<.01f && std::abs(forecourt.curb.y-31.f)<.01f &&
                   forecourt.curb.x-1.f>worldRoadEdge && stopLogged("Pull-over / stop point / open level margin beyond the graph edge / right 6.2 m"));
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
            tickTo(kerbed,clockK);
            expect(kerbed.haltIssued && parkingBrake);
            trafficSpeed=0.f;
            for(ULONGLONG i=1;i<=5;++i)tickTo(kerbed,clockK+i*250);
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
        tickTo(yieldAt,yieldClock+1500);
        junctionFrom=25.f;junctionTo=40.f;
        padPosition={3.f,31.f,0,0};trafficSpeed=0.f;
        tickTo(yieldAt,yieldClock+3000);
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
        tickTo(tsGray,clockG);
        expect(tsGray.haltIssued && parkingBrake && stopLogged("Pull-over / braking at roadside"));
        trafficSpeed=0.f;
        for(ULONGLONG i=1;i<=5;++i)tickTo(tsGray,clockG+i*250);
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
        tickTo(tsPickup,clockP);
        expect(tsPickup.haltIssued);
        trafficSpeed=0.f;
        for(ULONGLONG i=1;i<=5;++i)tickTo(tsPickup,clockP+i*250);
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
        // A parked car on the curb also blocks the first 6 m merge.
        queuedAt={9.5f,tsLead,0,0};
        TrafficStop tsBlocked;
        tsBlocked.start(player,4,[]{return false;});
        expect(tsBlocked.hasShoulder && std::abs(tsBlocked.curb.y-(tsLead+12.f))<.01f);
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
        static float tsBay=0; // drivable road up to here where the road-side answer has its gap: a lane opens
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
            if(tsBay>0.f && current==0x03AC94F6EDA40B54ull){
                const auto p=tsArg(0);
                if(p.y>=roadSideGapFrom && p.y<=roadSideGapTo){
                    std::fill(std::begin(ret),std::end(ret),0);ret[0]=p.x<tsBay;return ret;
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
                if(!hit){ // the street around the post
                    memcpy(stopRay,tsRay,sizeof(tsRay));args.at(0)=13;return ::call();
                }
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
        auto clockA=tsAngled.requestedAt+1000;
        tickTo(tsAngled,clockA);
        padPosition={2.2f,41.f,0,0};testHeading=.6f;trafficSpeed=3.f;
        tsAngled.rejectStop("Test5 replay",padPosition,clockA);
        tsAngled.curb={4.f,61.f,0,0};tsAngled.hasShoulder=true;tsAngled.placeSince=clockA;
        tsAngled.approachCurb(civilian,car);
        expect(tsAngled.finalApproach && std::abs(tsAngled.roadHeading)<.01f);
        // Straight in its lane again, it gets the one park (R17: never while it points across the lane).
        const auto tsAligns=alignOrders;
        padPosition={0,44.f,0,0};testHeading=0;
        for(int i=0;i<2;++i){clockA+=250;tickTo(tsAngled,clockA);}
        expect(tsAngled.parking && alignOrders==tsAligns+1);
        // fleetSamples keeps only the last 24 lines: older refusals can drop out while the
        // window runs, so every counted window starts from an empty log.
        fleetSamples.clear();
        const auto edgeRefusals=tsLines("right edge not continuous");
        padPosition={3.4f,60.f,0,0};testHeading=.6f;trafficSpeed=.3f;
        tickTo(tsAngled,clockA+250);
        expect(!tsAngled.haltIssued && tsAngled.parking && alignOrders==tsAligns+1);
        testHeading=.05f;
        tickTo(tsAngled,clockA+500);
        expect(tsAngled.haltIssued && stopLogged("Pull-over / braking at roadside"));
        trafficSpeed=0.f;
        for(ULONGLONG i=1;i<=5;++i)tickTo(tsAngled,clockA+500+i*250);
        expect(tsAngled.parked && takeUnitEvent()==UnitEvent::TrafficStop && !takeUnitEvent());
        expect(tsLines("right edge not continuous")==edgeRefusals);
        tsAngled.end();testHeading=0;
        // Sandking 21:19:12 "final / right 8.6 m / ahead 19.3 m": a crawling car is
        // never aimed sideways. The kerb 8.6 m right is taken 1 in 3.2 or shallower at road speed, and
        // since R19 1 in 2.4 at up to 6 m/s: PARK has done that four times in play.
        padPosition={0,15.f,0,0};trafficSpeed=3.f;roadSideLine=8.6f;worldRoadEdge=9.f;
        TrafficStop tsSteep;
        tsSteep.start(player,4,[]{return false;});
        expect(tsSteep.hasShoulder && std::abs(tsSteep.curb.x-8.6f)<.01f && tsSteep.curb.y-padPosition.y>=2.4f*8.6f);
        tsSteep.end();
        trafficSpeed=6.5f;
        tsSteep.start(player,4,[]{return false;});
        expect(tsSteep.hasShoulder && std::abs(tsSteep.curb.x-8.6f)<.01f && tsSteep.curb.y-padPosition.y>=3.2f*8.6f);
        tsSteep.end();
        // Montagne 21:21:49: the road-side answer lay in a shop forecourt beyond the
        // drivable road. Never a stop point there, even slid 2 m back. Test6: the drivable
        // edge at 4.5 m is used instead, on the road with its right side inside it. R13: 0.25 m nearer
        // the kerb than the least place, so a small miss still passes.
        roadSideLine=9.f;worldRoadEdge=4.5f;trafficSpeed=12.f;
        TrafficStop tsShop;
        tsShop.start(player,4,[]{return false;});
        expect(stopLogged("Pull-over / roadside rejected / stop point off the road"));
        expect(tsShop.hasShoulder && std::abs(tsShop.curb.x-3.2f)<.01f && tsShop.curb.x+1.f<worldRoadEdge);
        tsShop.end();
        // Pickup 00:20:45: a sign post 0.3 m past the first kerb point. Kerb beyond it is used instead of
        // stopping half in the lane. R19: PARK ends along the kerb, so the way in must clear the post too: 12 m on.
        roadSideLine=4.f;worldRoadEdge=4.5f;
        const float postY=15.f+TrafficStop::stoppingLead(12.f);
        tsPost={4.3f,postY,0,0};
        TrafficStop tsSign;
        tsSign.start(player,4,[]{return false;});
        expect(tsSign.hasShoulder && std::abs(tsSign.curb.x-4.f)<.01f && std::abs(tsSign.curb.y-(postY+12.f))<.01f);
        expect(stopLogged("Pull-over / roadside rejected / obstruction beside the stop point"));
        tsSign.end();tsPost={1e9f,1e9f,0,0};
        // Chavos 21:23:00: refusals carried a car 250 m. R10: they add no time at any distance. R18: 90 s in all.
        TrafficStop tsFar;
        tsFar.start(player,4,[]{return false;});
        const auto clockF=tsFar.lastProgress;
        padPosition={0,100.f,0,0};
        tsFar.rejectStop("Test5 replay",padPosition,clockF+8000);
        expect(tsFar.deadline==clockF+90000);
        padPosition={0,230.f,0,0};
        tsFar.rejectStop("Test5 replay",padPosition,clockF+11000);
        expect(tsFar.deadline==clockF+90000);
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
        tickTo(t6Edge,clockE);
        expect(t6Edge.haltIssued && parkingBrake && tsLines("Pull-over / braking at roadside")==t6Brakes+1);
        trafficSpeed=0.f;
        for(ULONGLONG i=1;i<=5;++i)tickTo(t6Edge,clockE+i*250);
        expect(t6Edge.parked && takeUnitEvent()==UnitEvent::TrafficStop && !takeUnitEvent());
        t6Edge.end();
        // Where the surface agrees (a lane opens on the right) the jump still refuses,
        // now with the measured jump in the log line.
        roadSideGapFrom=1e9f;roadSideGapTo=-1e9f;padPosition={0,15.f,0,0};trafficSpeed=12.f;
        TrafficStop t6Lane;
        t6Lane.start(player,4,[]{return false;});
        roadSideGapFrom=t6Lead-9.f;roadSideGapTo=t6Lead-6.f;tsBay=6.5f;
        padPosition={4.f,t6Lead-3.2f,0,0};trafficSpeed=.3f;
        fleetSamples.clear();
        const auto t6Jumps=tsLines("stop rejected / right edge not continuous / edge 4.0 m across");
        tickTo(t6Lane,t6Lane.lastProgress+1000);
        expect(!t6Lane.haltIssued && !t6Lane.hasShoulder && tsLines("stop rejected / right edge not continuous / edge 4.0 m across")==t6Jumps+1);
        t6Lane.end();tsBay=0;roadSideGapFrom=1e9f;roadSideGapTo=-1e9f;
        // Black Yosemite 22:46:31: 0.4 m left and 0.7 m short of its point but angled,
        // refused "stranded" after 3.5 s. One straightening park. Test9: the 18 degree limit
        // stays after it, so 23 degrees still waits; straightened to 4 degrees it parks.
        padPosition={0,15.f,0,0};trafficSpeed=12.f;
        TrafficStop t6Near;
        t6Near.start(player,4,[]{return false;});
        const auto nearAligns=alignOrders;const auto clockN=steerIn(t6Near)+250;
        expect(std::abs(t6Near.roadHeading)<.01f);
        padPosition={t6Near.curb.x-.4f,t6Near.curb.y-.7f,0,0};testHeading=.4f;trafficSpeed=.3f;
        tickTo(t6Near,clockN);
        expect(!t6Near.haltIssued && t6Near.parking && alignOrders==nearAligns+1);
        tickTo(t6Near,clockN+3750);
        expect(t6Near.hasShoulder && t6Near.realigned && !t6Near.haltIssued && alignOrders==nearAligns+2 &&
               stopLogged("Pull-over / final park / straighten at the stop point"));
        tickTo(t6Near,clockN+4000);
        expect(!t6Near.haltIssued);
        testHeading=.07f;
        tickTo(t6Near,clockN+4250);
        expect(t6Near.haltIssued);
        trafficSpeed=0.f;
        for(ULONGLONG i=1;i<=5;++i)tickTo(t6Near,clockN+4250+i*250);
        expect(t6Near.parked && takeUnitEvent()==UnitEvent::TrafficStop && !takeUnitEvent());
        t6Near.end();
        // Still 34 degrees after that park: refused as before, with the angle in the log.
        padPosition={0,15.f,0,0};trafficSpeed=12.f;testHeading=0;
        TrafficStop t6Skew;
        t6Skew.start(player,4,[]{return false;});
        const auto clockS=steerIn(t6Skew)+250;
        padPosition={t6Skew.curb.x-.4f,t6Skew.curb.y-.7f,0,0};testHeading=.6f;trafficSpeed=.3f;
        tickTo(t6Skew,clockS);
        tickTo(t6Skew,clockS+3750);
        expect(t6Skew.realigned && !t6Skew.haltIssued);
        auto skewRefusals=[]{
            return std::count_if(fleetSamples.begin(),fleetSamples.end(),[](const auto& line){
                return line.find("stop rejected / stranded short of the stop point")!=std::string::npos &&
                       line.find("/ angle 34 deg /")!=std::string::npos;});
        };
        fleetSamples.clear();
        const auto skewBefore=skewRefusals();
        tickTo(t6Skew,clockS+7500);
        expect(!t6Skew.haltIssued && !t6Skew.hasShoulder && skewRefusals()==skewBefore+1 && !takeUnitEvent());
        t6Skew.end();testHeading=0;
        {
            // R9: an officer walks up to that same 34 degree car. The halt was issued, but the angle
            // limit kept it from settling: after 15 s the stop ended and the driver left beside them.
            padPosition={0,15.f,0,0};trafficSpeed=12.f;
            TrafficStop r9Window;
            r9Window.start(player,4,[]{return false;});
            const auto r9At=steerIn(r9Window)+250;
            padPosition={r9Window.curb.x-.4f,r9Window.curb.y-.7f,0,0};testHeading=.6f;trafficSpeed=.3f;
            tickTo(r9Window,r9At);
            expect(r9Window.parking && !r9Window.haltIssued);
            officerPosition=padPosition;officerPosition.x-=2.f;trafficSpeed=0.f;
            tickTo(r9Window,r9At+250);
            expect(r9Window.haltIssued && !r9Window.curbHalt && parkingBrake && !r9Window.parked);
            for(ULONGLONG i=2;i<=6;++i)tickTo(r9Window,r9At+i*250);
            expect(r9Window.parked && takeUnitEvent()==UnitEvent::TrafficStop && !takeUnitEvent());
            tickTo(r9Window,r9At+16000);
            expect(r9Window.driver==civilian && r9Window.parked && parkingBrake && !takeUnitEvent());
            r9Window.end();officerPosition={};testHeading=0;
        }
        {
            // Kept: a roadside halt that ends up angled is never announced on its own. Only an
            // officer at the window settles it.
            padPosition={0,15.f,0,0};trafficSpeed=12.f;
            TrafficStop r9Turned;
            r9Turned.start(player,4,[]{return false;});
            const auto r9At=steerIn(r9Turned)+250;
            padPosition={r9Turned.curb.x-.4f,r9Turned.curb.y-.7f,0,0};testHeading=.05f;trafficSpeed=.3f;
            tickTo(r9Turned,r9At);
            expect(r9Turned.haltIssued && r9Turned.curbHalt);
            testHeading=.4f;trafficSpeed=0.f;
            for(ULONGLONG i=1;i<=6;++i)tickTo(r9Turned,r9At+i*250);
            expect(r9Turned.haltIssued && !r9Turned.parked && !takeUnitEvent());
            officerPosition=padPosition;officerPosition.x-=2.f;
            for(ULONGLONG i=7;i<=12;++i)tickTo(r9Turned,r9At+i*250);
            expect(r9Turned.parked && takeUnitEvent()==UnitEvent::TrafficStop && !takeUnitEvent());
            r9Turned.end();officerPosition={};testHeading=0;
        }
        {
            // R9: parking, then stalled 2 m left and 4 m short, with no other point in reach for the
            // one correction. The point was dropped, but its park order and parking state stayed.
            auto r9Stall=[&](TrafficStop& s9){
                hasCurb=true;worldRoadEdge=4.5f;officerPosition={};
                padPosition={0,15.f,0,0};trafficSpeed=12.f;
                s9.start(player,4,[]{return false;});
                expect(s9.hasShoulder);
                const auto s9At=steerIn(s9);
                padPosition={s9.curb.x-2.f,s9.curb.y-4.f,0,0};trafficSpeed=.3f;
                tickTo(s9,s9At+250);
                expect(s9.hasShoulder && s9.parking && !s9.correctedCurb);
                hasCurb=false;worldRoadEdge=1.f; // No road-side answer, no road at the car: no point.
                fleetSamples.clear();
                return s9At+3750;
            };
            {
                TrafficStop r9Lost;
                const auto r9At=r9Stall(r9Lost);
                const auto r9Drives=driveOrders,r9Aligns=alignOrders;
                tickTo(r9Lost,r9At);
                expect(!r9Lost.hasShoulder && !r9Lost.parking && !r9Lost.finalApproach && r9Lost.correctedCurb &&
                       r9Lost.stopRejects==1 && driveOrders==r9Drives+1 && alignOrders==r9Aligns &&
                       stopLogged("Pull-over / stop rejected / no clear point after the curb correction"));
                // The next point gets its own final park.
                hasCurb=true;worldRoadEdge=4.5f;
                padPosition={0,padPosition.y+4.f,0,0};trafficSpeed=5.f;
                tickTo(r9Lost,r9At+500);
                expect(r9Lost.hasShoulder && r9Lost.curb.y>padPosition.y+12.f);
                padPosition={r9Lost.curb.x-3.f,r9Lost.curb.y-12.f,0,0};
                tickTo(r9Lost,r9At+750);
                expect(r9Lost.parking && alignOrders==r9Aligns+1 && r9Lost.stopRejects==1);
                r9Lost.end();
            }
            {
                // The tenth failed place (R18) is the last: no time added, and the driver goes at the next check.
                TrafficStop r9Spent;
                const auto r9At=r9Stall(r9Spent);
                r9Spent.stopRejects=r9Spent.failedSpots=TrafficStop::planFailures-1;
                tickTo(r9Spent,r9At);
                expect(!r9Spent.hasShoulder && !r9Spent.parking && r9Spent.stopRejects==10 && r9Spent.failedSpots==10 &&
                       r9Spent.deadline==r9Spent.requestedAt+90000 && r9Spent.driver==civilian);
                tickTo(r9Spent,r9At+250);
                expect(!r9Spent.driver.valid() && r9Spent.timedOut.car==car && !parkingBrake && !takeUnitEvent() &&
                       stopLogged("Pull-over / search spent / 10 failed spots"));
                r9Spent.end();r9Spent.timedOut={};
            }
            {
                // An officer on foot 8 m away: no correction and no new order. At the window it stops.
                TrafficStop r9Near;
                const auto r9At=r9Stall(r9Near);
                const auto r9Drives=driveOrders,r9Aligns=alignOrders;
                officerPosition=padPosition;officerPosition.x-=8.f;
                tickTo(r9Near,r9At);
                expect(r9Near.hasShoulder && !r9Near.correctedCurb && r9Near.stopRejects==0 && !r9Near.haltIssued &&
                       driveOrders==r9Drives && alignOrders==r9Aligns);
                officerPosition.x+=6.f;trafficSpeed=0.f;
                for(ULONGLONG i=1;i<=6;++i)tickTo(r9Near,r9At+i*250);
                expect(r9Near.parked && driveOrders==r9Drives && takeUnitEvent()==UnitEvent::TrafficStop && !takeUnitEvent());
                r9Near.end();
            }
            hasCurb=true;worldRoadEdge=4.5f;officerPosition={};
            puts("Pull-over R9: angled car held for an officer at the window, failed curb correction released and re-parked passed.");
        }
        // Red Raiden 22:47:29-22:48:12: answers past an open bike lane, 4.4-7.6 m right, were
        // refused "stop point off the road" for 44 s. Drivable road ends at 4.2 m, the level bike lane at 6.4 m.
        // The answer at 5.6 m used to slide 0.5 m left. Test9: the whole car fits in the bike lane, off the road.
        padPosition={0,15.f,0,0};trafficSpeed=0.f;roadSideLine=5.6f;worldRoadEdge=4.2f;pavedTo=6.4f;
        TrafficStop t6Bike;
        t6Bike.start(player,4,[]{return false;});
        expect(t6Bike.hasShoulder && t6Bike.onStrip && std::abs(t6Bike.curb.x-5.4f)<.01f && std::abs(t6Bike.curb.y-31.f)<.01f);
        expect(stopLogged("Pull-over / stop point / margin strip beyond the graph edge 4.00 m, paved to 6.25 m / right 5.4 m / ahead 16.0 m"));
        padPosition={5.4f,30.f,0,0};trafficSpeed=.3f;
        const auto clockB=t6Bike.lastProgress+1000;
        tickTo(t6Bike,clockB);
        expect(t6Bike.haltIssued);
        trafficSpeed=0.f;
        for(ULONGLONG i=1;i<=5;++i)tickTo(t6Bike,clockB+i*250);
        expect(t6Bike.parked && takeUnitEvent()==UnitEvent::TrafficStop && !takeUnitEvent());
        t6Bike.end();pavedTo=-1e9f;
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
        // stop ended a second later. A chosen point brings the time it needs: R18, 22 s of its own from the choice.
        padPosition={0,15.f,0,0};trafficSpeed=5.f;worldRoadEdge=0.f;noRoad=true;
        TrafficStop t6Late;
        t6Late.start(player,4,[]{return false;});
        expect(!t6Late.hasShoulder);
        const auto clockL=t6Late.deadline-1000;
        expect(clockL==t6Late.requestedAt+89000);
        tickTo(t6Late,clockL-250);expect(t6Late.driver==civilian && !t6Late.hasShoulder && !t6Late.haltIssued);
        noRoad=false;worldRoadEdge=4.5f;
        tickTo(t6Late,clockL+250);
        expect(t6Late.hasShoulder && t6Late.placeSince==clockL+250 && t6Late.deadline==clockL+22250);
        // Bounded: asking again never extends it, and once that late place is lost there is no other.
        t6Late.grantApproach(padPosition,5.f,clockL+5000);
        expect(t6Late.deadline==clockL+22250);
        t6Late.rejectStop("Test6 replay",padPosition,clockL+5000);
        expect(!t6Late.hasShoulder && t6Late.deadline==t6Late.requestedAt+90000);
        tickTo(t6Late,clockL+500);tickTo(t6Late,clockL+1000);
        expect(!t6Late.driver.valid() && t6Late.timedOut.car==car && !parkingBrake && !takeUnitEvent());
        t6Late.timedOut={};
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
        tickTo(t7Bay,clock7);
        expect(t7Bay.haltIssued && parkingBrake);
        trafficSpeed=0.f;
        for(ULONGLONG i=1;i<=5;++i)tickTo(t7Bay,clock7+i*250);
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
        const char* turnWhy=TrafficStop::stopProblem({4.f,31.f,0,0},0.f,true); // the log keeps the last 24 lines only
        expect(turnWhy && std::string(turnWhy)=="junction ahead" &&
               std::string(TrafficStop::problemDetail).find(" / cross street 24 m ahead / node ")==0);
        expect(t7Turn.hasShoulder && std::abs(t7Turn.curb.x-4.f)<.01f && t7Turn.curb.y-10.f>junctionTo);
        t7Turn.end();
        // The same junction met on arrival: refused before braking, then a point beyond it.
        junctionFrom=junctionTo=0.f;
        TrafficStop t7Arrive;
        t7Arrive.start(player,4,[]{return false;});
        expect(t7Arrive.hasShoulder && std::abs(t7Arrive.curb.y-31.f)<.01f);
        junctionFrom=50.f;junctionTo=70.f;
        padPosition={4.f,30.f,0,0};trafficSpeed=.3f;
        const auto clock8=t7Arrive.lastProgress+1000;
        tickTo(t7Arrive,clock8);
        expect(!t7Arrive.haltIssued && !t7Arrive.hasShoulder && !parkingBrake && !takeUnitEvent() &&
               stopLogged("Pull-over / stop rejected / junction ahead / cross street 24 m ahead"));
        padPosition={0,30.f,0,0};trafficSpeed=8.f;tickTo(t7Arrive,clock8+600);
        expect(t7Arrive.hasShoulder && t7Arrive.curb.y-10.f>junctionTo && !t7Arrive.haltIssued);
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
        // R18: in the lane until the chosen line, 21 m before the point here. R19: then PARK, no straight drive.
        const auto suvOrders=parkingOrders,suvParks=alignOrders;
        const auto suvClock=steerIn(suv);
        expect(suv.plannedRun>20.f && suv.plannedRun<27.f && std::abs(suv.curb.x-7.8f)<.01f && std::abs(suv.curb.y-suvLead)<.01f &&
               parkingOrders==suvOrders && alignOrders==suvParks+1 && suv.tickAt==suvClock && suv.stopRejects==0);
        suv.end();
        // From 15 m the same 7.8 m point is a 1 in 1.9 merge (R18: 1 in 2.1 at most): re-sampled, nothing new,
        // dropped with the reason logged. The search then holds 8 m/s, not a 5 m/s crawl.
        TrafficStop suvSteep;
        suvStart(suvSteep);
        padPosition={0,suvLead-15.f,0,0};trafficSpeed=10.f;
        fleetSamples.clear();
        const auto clock9=suvSteep.lastProgress+1000;
        tickTo(suvSteep,clock9);
        expect(!suvSteep.hasShoulder && stopLogged("Pull-over / target lost / merge 7.8 m right in 15.0 m, no new point"));
        for(ULONGLONG i=1;i<=6;++i)tickTo(suvSteep,clock9+i*500);
        expect(!suvSteep.hasShoulder && std::abs(suvSteep.cruise-TrafficStop::searchCruise)<.01f);
        suvSteep.end();
        // Already in line 10 m short (no merge left): the failed re-sample keeps the point
        // while it is still free, and drops it once a car stands in it.
        TrafficStop suvLine;
        suvStart(suvLine);
        queuedAt={100.f,-100.f,0,0};padPosition={7.5f,suvLead-10.f,0,0};trafficSpeed=4.f;
        tickTo(suvLine,suvLine.lastProgress+1000);
        expect(suvLine.hasShoulder && suvLine.finalApproach && std::abs(suvLine.curb.y-suvLead)<.01f);
        suvLine.end();
        TrafficStop suvTaken;
        suvStart(suvTaken);
        queuedAt={7.8f,suvLead+1.f,0,0};padPosition={7.5f,suvLead-10.f,0,0};trafficSpeed=4.f;
        fleetSamples.clear();
        tickTo(suvTaken,suvTaken.lastProgress+1000);
        expect(!suvTaken.hasShoulder && stopLogged("Pull-over / target lost / merge 0.3 m right in 10.0 m, no new point"));
        suvTaken.end();
        nearbyList=nearby8;queuedAt=queued8;roadSideGapFrom=1e9f;roadSideGapTo=-1e9f;
        // Black pickup: road-side answer on the lane line 5.2 m right, drivable road to
        // 5.4 m, a level bike strip and a kerb at 7.0 m (1.8 m beyond). It stopped
        // at the answer and was announced in traffic. 20 cm here: more than R10 lets a car stand astride.
        static float t8Kerb;t8Kerb=.2f;
        const auto callBefore8=vh::runtime.call;
        vh::runtime.call=[]()->uint64_t*{
            static Vector3 ray[2]{};
            if(current==0x5CE1AA79C886F927ull){
                memcpy(&ray[0],&args.at(0),sizeof(Vector3));memcpy(&ray[1],&args.at(2),sizeof(Vector3));
                std::fill(std::begin(ret),std::end(ret),0);ret[0]=78;return ret;
            }
            if(current==0xAEF704E212175383ull && args.at(0)==78){
                *reinterpret_cast<uint64_t*>(args.at(1))=ray[1].z<ray[0].z;
                const Vector3 at{ray[0].x,ray[0].y,ray[0].x>=7.f?t8Kerb:0.f,0},up{0,0,1,0};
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
        // Kerb measured 1.75 m beyond the answer (last level sample 6.95 m): park 1.3 m inside. From rest R19
        // allows 1 in 2.4, so 16 m on, one station nearer than 1 in 3.2 did.
        expect(kerbStop.hasShoulder && std::abs(kerbStop.curb.x-5.65f)<.01f && std::abs(kerbStop.curb.y-31.f)<.01f);
        expect(stopLogged("Pull-over / stop point / road side, kerb 1.75 m beyond / right "));
        padPosition={5.65f,30.f,0,0};trafficSpeed=.3f;
        const auto clockU=kerbStop.lastProgress+1000;
        tickTo(kerbStop,clockU);
        expect(kerbStop.haltIssued && parkingBrake);
        trafficSpeed=0.f;
        for(ULONGLONG i=1;i<=5;++i)tickTo(kerbStop,clockU+i*250);
        expect(kerbStop.parked && takeUnitEvent()==UnitEvent::TrafficStop && !takeUnitEvent());
        kerbStop.end();
        // The 15 cm kerb of the log with level ground behind it: R10 stands there astride the kerb, off the road.
        t8Kerb=.15f;padPosition={0,15.f,0,0};
        kerbStop.start(player,4,[]{return false;});
        expect(kerbStop.hasShoulder && kerbStop.onStrip && std::abs(kerbStop.curb.x-6.6f)<.01f && std::abs(kerbStop.curb.y-31.f)<.01f &&
               kerbStop.curb.x-1.f>worldRoadEdge && stopLogged("Pull-over / stop point / margin past the graph edge 0.00 m right of the answer / right 6.6 m"));
        kerbStop.end();t8Kerb=.2f;
        // The Test8 target itself (the lane line): at it the kerb is 1.75 m right of the
        // car's centre. One final park, then refused; never braked or announced.
        padPosition={0,15.f,0,0};
        TrafficStop onLine;
        onLine.start(player,4,[]{return false;});
        const auto clockW=steerIn(onLine)+250;
        onLine.curb={5.2f,37.f,0,0};
        padPosition={5.2f,36.f,0,0};trafficSpeed=.3f;
        fleetSamples.clear();
        tickTo(onLine,clockW);
        expect(!onLine.haltIssued && onLine.crept && stopLogged("Pull-over / final park / not at the kerb / kerb 1.75 m right of centre"));
        tickTo(onLine,clockW+5250);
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
        // The wider survey sees the kerb at 7 m. Keep the original short-stop
        // regression below by restoring the old target after checking the improvement.
        expect(flatLane.hasShoulder && std::abs(flatLane.curb.x-5.70f)<.01f && std::abs(flatLane.curb.y-31.f)<.01f);
        const auto clockF=steerIn(flatLane)+250;
        flatLane.curb={4.f,31.f,0,0};
        padPosition={2.8f,30.f,0,0};trafficSpeed=.3f;
        fleetSamples.clear();
        tickTo(flatLane,clockF);
        expect(!flatLane.haltIssued && flatLane.crept &&
               stopLogged("Pull-over / final park / traffic lane to the right / level ground, road 2.6 m right over the car's length"));
        tickTo(flatLane,clockF+5250);
        expect(!flatLane.haltIssued && !flatLane.hasShoulder && !flatLane.parked && !takeUnitEvent() &&
               stopLogged("Pull-over / stop rejected / traffic lane to the right / level ground"));
        flatLane.end();
        // Same ground, car at the point: the road 2.6 m right is gone, but the whole body is on the
        // road (to 5.8 m) with level ground beside it. R11: that was announced in the lane. Refused at
        // once, as another park onto the same point cannot help.
        padPosition={0,15.f,0,0};trafficSpeed=0.f;
        TrafficStop flatCurb;
        flatCurb.start(player,4,[]{return false;});
        const auto clockC=steerIn(flatCurb)+250;
        flatCurb.curb={4.f,31.f,0,0};
        padPosition={4.f,30.f,0,0};trafficSpeed=.3f;
        fleetSamples.clear();
        tickTo(flatCurb,clockC);
        expect(!flatCurb.haltIssued && !flatCurb.crept && !flatCurb.hasShoulder && !flatCurb.parked && !parkingBrake && !takeUnitEvent() &&
               stopLogged("Pull-over / stop rejected / body in the lane / level ground to the right, no measured kerb"));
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
        static float t9Kerb=7.f,t9Rise=.15f;
        // Test11 additions: one pedestrian (handle 93) in the nearby roster at t12PedAt, a pole
        // at t12Pole that stops level rays within 0.3 m, and a 2.4 x 6.6 m body for every model.
        static bool t12PedOn=false,t12Wide=false;
        static Vector3 t12PedAt{},t12Pole{1e9f,1e9f,0,0};
        // 0.8 addition: no ground answers within 0.2 m of here.
        static Vector3 t9Hole{1e9f,1e9f,0,0};
        // 0.8 Test 1 addition: a cross-street node found only from t1NodeX and further right.
        static float t1NodeX=1e9f;
        // 0.8 Test 2 addition: north of t2Bend the graph edge and kerb curve left at 60 m radius.
        static float t2Bend=1e9f;
        // 0.8 Test 2 addition: speed of the second vehicle (queuedCar), heading north.
        static float t3Pace=0.f;
        // R10 addition: the ground right of x 4.5 falls by this much per metre. And the park's angle.
        static float t4Fall=0.f,t4ParkAngle=0.f;
        // R11 addition: a thin wall along x r11Wall between two y values. Level rays across it stop
        // there; the ground on both sides stays level.
        static float r11Wall=1e9f,r11WallFrom=-1e9f,r11WallTo=1e9f;
        // R12 additions: the ground falls by r12Fall per metre right (crossfall) and by r12Grade per
        // metre north of y 15; a bay on the road graph at x 8.0-8.6 between two y values; road nodes
        // under every point, heading r12Turn from y r12TurnFrom north and 0 before it.
        static float r12Fall=0.f,r12Grade=0.f,r12BayFrom=1e9f,r12BayTo=-1e9f,r12Turn=0.f,r12TurnFrom=30.f;
        static bool r12Nodes=false;
        const auto callBefore9=vh::runtime.call;
        vh::runtime.call=[]()->uint64_t*{
            static Vector3 ray[2]{};
            auto arg=[](size_t i){Vector3 v{};memcpy(&v,&args.at(i),sizeof(v));return v;};
            auto drift=[](float y){return y>t2Bend?(y-t2Bend)*(y-t2Bend)/120.f:0.f;};
            if(current==0x03AC94F6EDA40B54ull && r12BayFrom<=r12BayTo){
                const auto spot=arg(0);
                if(spot.x>=8.f && spot.x<=8.6f && spot.y>=r12BayFrom && spot.y<=r12BayTo){
                    std::fill(std::begin(ret),std::end(ret),0);ret[0]=1;return ret;
                }
            }
            if(current==0x03AC94F6EDA40B54ull && t2Bend<1e8f){
                const auto spot=arg(0);
                std::fill(std::begin(ret),std::end(ret),0);ret[0]=spot.x<worldRoadEdge-drift(spot.y);return ret;
            }
            if(current==TrafficStop::park)memcpy(&t4ParkAngle,&args.at(8),sizeof(t4ParkAngle)); // counted by the mock below
            if(current==0x5ACC207E04945AEFull && args.at(0)==queuedCar.a){
                std::fill(std::begin(ret),std::end(ret),0);memcpy(ret,&t3Pace,sizeof(t3Pace));return ret;
            }
            if(current==0x34DBCCABDC3002B3ull && arg(0).x>=t1NodeX){
                const auto node=arg(0);const float crossing=1.5707963f;
                memcpy(reinterpret_cast<void*>(args.at(2)),&node,sizeof(node));
                memcpy(reinterpret_cast<void*>(args.at(3)),&crossing,sizeof(crossing));
                std::fill(std::begin(ret),std::end(ret),0);ret[0]=1;return ret;
            }
            if(current==0x34DBCCABDC3002B3ull && r12Nodes){
                const auto node=arg(0);const float course=node.y>=r12TurnFrom?r12Turn:0.f;
                memcpy(reinterpret_cast<void*>(args.at(2)),&node,sizeof(node));
                memcpy(reinterpret_cast<void*>(args.at(3)),&course,sizeof(course));
                std::fill(std::begin(ret),std::end(ret),0);ret[0]=1;return ret;
            }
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
                const bool downward=ray[1].z<ray[0].z-1.f; // not a sweep that follows a slope
                bool hit=downward && std::hypot(ray[0].x-t9Hole.x,ray[0].y-t9Hole.y)>=.2f;
                Vector3 at{ray[0].x,ray[0].y,ray[0].x>=t9Kerb-drift(ray[0].y)?t9Rise:0.f,0},up{0,0,1,0};
                if(ray[0].x>worldRoadEdge+11.5f)at.z-=1.f; // open ground ends in a ditch, too near for a recessed pull-off
                at.z-=t4Fall*(std::max)(0.f,ray[0].x-4.5f)+r12Fall*ray[0].x+r12Grade*(ray[0].y-15.f);
                if(!downward && t12Pole.x<1e8f){
                    const float dx=ray[1].x-ray[0].x,dy=ray[1].y-ray[0].y,len=dx*dx+dy*dy;
                    const float t=len>0?std::clamp(((t12Pole.x-ray[0].x)*dx+(t12Pole.y-ray[0].y)*dy)/len,0.f,1.f):0.f;
                    at={ray[0].x+t*dx,ray[0].y+t*dy,ray[0].z+t*(ray[1].z-ray[0].z),0};up={-1,0,0,0};
                    hit=std::hypot(at.x-t12Pole.x,at.y-t12Pole.y)<.3f;
                }
                if(!downward && !hit && ray[0].x<r11Wall && ray[1].x>r11Wall){
                    const float t=(r11Wall-ray[0].x)/(ray[1].x-ray[0].x),y=ray[0].y+t*(ray[1].y-ray[0].y);
                    if(y>=r11WallFrom && y<=r11WallTo){
                        at={r11Wall,y,ray[0].z+t*(ray[1].z-ray[0].z),0};up={-1,0,0,0};hit=true;
                    }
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
        // R21: open ground is taken 1 m further out than the least placement, 4 m (R11) only with a junction in the
        // next 64 m, where the road graph can miss a turn lane. This puts a cross street 40 m past `y`.
        auto sideStreet=[&](float y){junctionFrom=y+40.f;junctionTo=y+50.f;};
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
        expect(t9Strip.hasShoulder && t9Strip.onStrip && std::abs(t9Strip.curb.x-5.65f)<.01f && std::abs(t9Strip.curb.y-31.f)<.01f);
        expect(stopLogged("Pull-over / stop point / roadside strip, answer 1.75 m past the graph / right ") && !stopLogged("road side slid"));
        const auto clockS9=steerIn(t9Strip)+250;
        padPosition={5.65f,30.f,0,0};trafficSpeed=.3f;
        tickTo(t9Strip,clockS9);
        expect(t9Strip.haltIssued && parkingBrake);
        trafficSpeed=0.f;
        for(ULONGLONG i=1;i<=5;++i)tickTo(t9Strip,clockS9+i*250);
        expect(t9Strip.parked && takeUnitEvent()==UnitEvent::TrafficStop && !takeUnitEvent());
        t9Strip.end();
        // Red Mesa 16 and Boxville 13 degrees, beside the point with nothing in the lane but
        // no measured kerb (level beyond): one final park, then refused, never announced. On open ground
        // with no junction near R21 stands 1 m further out than the least placement: 6.65 m.
        t9Kerb=20.f;
        for(const float angle:{.28f,.23f}){
            TrafficStop t9Angled;
            t9Start(t9Angled);
            expect(t9Angled.hasShoulder && std::abs(t9Angled.curb.x-6.65f)<.01f && std::abs(t9Angled.curb.y-31.f)<.01f);
            const auto clockA9=steerIn(t9Angled)+250;
            padPosition={6.7f,30.f,0,0};testHeading=angle;trafficSpeed=.3f;
            fleetSamples.clear();
            char reason[96];
            sprintf_s(reason,"angled at the stop point / angle %.0f deg, no measured kerb",angle*57.2958f);
            tickTo(t9Angled,clockA9);
            expect(!t9Angled.haltIssued && t9Angled.crept && stopLogged((std::string("Pull-over / final park / ")+reason).c_str()));
            // R19: all of it is off the road, so after that park it stays, instead of driving back into traffic.
            for(ULONGLONG i=1;i<=6;++i)tickTo(t9Angled,clockA9+i*250);
            expect(t9Angled.haltIssued && parkingBrake && !t9Angled.parked &&
                   stopLogged((std::string("Pull-over / off the road already, stopping here / ")+reason).c_str()));
            trafficSpeed=0.f;
            for(ULONGLONG i=1;i<=5;++i)tickTo(t9Angled,clockA9+1500+i*250);
            expect(t9Angled.parked && takeUnitEvent()==UnitEvent::TrafficStop && !takeUnitEvent());
            t9Angled.end();expect(!parkingBrake);
            // The same angle 0.8 m further left, a front corner in the lane as in Test9: never halted, never announced.
            t9Start(t9Angled);
            const auto clockR9=steerIn(t9Angled)+250;
            padPosition={5.9f,30.f,0,0};testHeading=angle;trafficSpeed=.3f;
            fleetSamples.clear();
            bool parkedAgain=false,refused9=false;
            for(ULONGLONG i=0;i<=21;++i){
                tickTo(t9Angled,clockR9+i*250);expect(!t9Angled.haltIssued && !t9Angled.parked && !parkingBrake);
                parkedAgain|=stopLogged("Pull-over / final park / body in the lane / left front corner on the road");
                refused9|=stopLogged("Pull-over / stop rejected / body in the lane / left front corner on the road");
            }
            expect(!t9Angled.hasShoulder && t9Angled.stopRejects==1 && !takeUnitEvent() && parkedAgain && refused9);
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
            // Parallel, 1.2 m left of the point. The body comes from the model bounds (the
            // custody mock: 2.0 x 5.2 m), so its left corners reach 4.47 m, on the lane; a
            // nominal 1.9 m body would have cleared it at 4.52 m. Refused.
            TrafficStop t9Lane;
            T9Trace trace{"t9Lane",&t9Lane};
            t9Start(t9Lane);
            const auto clockL9=steerIn(t9Lane)+250;
            padPosition={5.47f,30.f,0,0};trafficSpeed=.3f;
            fleetSamples.clear();
            tickTo(t9Lane,clockL9);
            expect(!t9Lane.haltIssued && t9Lane.crept &&
                   stopLogged("Pull-over / final park / body in the lane / left front corner on the road, body 2.0 x 5.2 m"));
            tickTo(t9Lane,clockL9+5250);
            // R13: that park aims 2 m further on, as nothing reaches 1.2 m sideways in 1 m. A car that never moves is stranded.
            expect(!t9Lane.haltIssued && !t9Lane.hasShoulder && !takeUnitEvent() && t9Lane.stopRejects==1 &&
                   stopLogged("Pull-over / correction moved 2.0 m on") && stopLogged("Pull-over / stop rejected / stranded short of the stop point"));
            t9Lane.end();
        }
        {
            // A 20 cm kerb 1.5 m past the graph edge interrupts the strip: refused with the step, and
            // never slid onto the lane edge.
            t9Kerb=6.f;t9Rise=.2f;
            fleetSamples.clear();
            TrafficStop t9Kerbed;
            T9Trace trace{"t9Kerbed",&t9Kerbed};
            t9Start(t9Kerbed);
            expect(stopLogged("Pull-over / roadside rejected / roadside strip not level / step 2.0 m past the graph edge at -4.5 m") &&
                   !stopLogged("road side slid") && !(t9Kerbed.hasShoulder && t9Kerbed.onStrip));
            t9Kerbed.end();
            // R10: up to 18 cm the car stands astride it, whole body off the lane.
            t9Rise=.15f;t9Start(t9Kerbed);
            expect(t9Kerbed.hasShoulder && t9Kerbed.onStrip && std::abs(t9Kerbed.curb.x-5.65f)<.01f && t9Kerbed.curb.x-1.f>worldRoadEdge &&
                   !stopLogged("road side slid"));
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
            expect(stopLogged("Pull-over / stop point / margin past the graph edge 0.25 m right of the answer / right "));
            padPosition={5.85f,t11Y-1.f,0,0};trafficSpeed=.3f;
            const auto clockH=t11Bike.lastProgress+1000;
            tickTo(t11Bike,clockH);
            expect(t11Bike.haltIssued && parkingBrake);
            trafficSpeed=0.f;
            for(ULONGLONG i=1;i<=5;++i)tickTo(t11Bike,clockH+i*250);
            expect(t11Bike.parked && takeUnitEvent()==UnitEvent::TrafficStop && !takeUnitEvent());
            t11Bike.end();
        }
        {
            // Pass the occupied strip before merging. Keep the mapped answer for a narrow edge
            // whose kerb is within reach, never beside an open level lot with no kerb (R12).
            nearbyList={0,0,2,0,0,car.a,car.b,queuedCar.a,queuedCar.b};queuedAt={7.f,t11Y,0,0};
            fleetSamples.clear();
            TrafficStop t11Taken;
            T9Trace trace{"t11Taken",&t11Taken};
            t11Start(t11Taken);
            expect(t11Taken.hasShoulder && t11Taken.onStrip && t11Taken.curb.y>=t11Y+6.f && std::abs(t11Taken.curb.x-5.85f)<.01f &&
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
            // R12: this expected the answer 4.2 m right, where the body straddles the lane line and the
            // arrival refuses it. No drive there: the open margin beside it, from the first search on, 1 m clear (R21).
            expect(t11Lot.hasShoulder && t11Lot.onStrip && std::abs(t11Lot.curb.x-6.65f)<.01f && std::abs(t11Lot.curb.y-t11Y)<.01f &&
                   !t11Lot.haltIssued && stopLogged("Pull-over / stop point / open level margin beyond the graph edge / right 6.7 m"));
            const auto lotPoint=t11Lot.curb;
            tickTo(t11Lot,t11Lot.requestedAt+3000);
            expect(t11Lot.hasShoulder && distance(t11Lot.curb,lotPoint)<.01f && t11Lot.stopRejects==0);
            t11Lot.end();
        }
        {
            t9Kerb=5.5f;t9Rise=.2f;
            fleetSamples.clear();
            TrafficStop t11Narrow;
            T9Trace trace{"t11Narrow",&t11Narrow};
            t11Start(t11Narrow);
            expect(t11Narrow.hasShoulder && !t11Narrow.onStrip && std::abs(t11Narrow.curb.x-4.2f)<.01f &&
                   stopLogged("Pull-over / stop point / road side / right ") && !stopLogged("road side kept"));
            t11Narrow.end();t9Rise=.15f;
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
            tickTo(t11Short,clockP);
            expect(t11Short.haltIssued && !stopLogged("stop rejected / cross-street node"));
            trafficSpeed=0.f;
            for(ULONGLONG i=1;i<=5;++i)tickTo(t11Short,clockP+i*250);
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
            tickTo(t11Cross,t11Cross.lastProgress+1000);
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
            expect(t11Settle.onStrip && std::abs(t11Settle.curb.x-6.65f)<.01f && std::abs(t11Settle.curb.y-31.f)<.01f);
            const auto clockM=steerIn(t11Settle)+250;
            padPosition={5.47f,30.f,0,0};trafficSpeed=.3f;
            fleetSamples.clear();
            tickTo(t11Settle,clockM);
            expect(t11Settle.crept && stopLogged("Pull-over / final park / body in the lane"));
            // Still correcting, body still over the lane line, 2.06 m/s: no verdict yet.
            padPosition={5.45f,30.2f,0,0};trafficSpeed=2.06f;
            tickTo(t11Settle,clockM+1000);
            expect(t11Settle.hasShoulder && !t11Settle.haltIssued && !stopLogged("stop rejected"));
            // Settled on the point inside the window: halted and announced.
            expect(std::abs(t11Settle.curb.y-33.f)<.1f); // R13: the correction aims 2 m further on
            padPosition={6.6f,32.6f,0,0};trafficSpeed=.2f;
            tickTo(t11Settle,clockM+2000);
            expect(t11Settle.haltIssued && !stopLogged("stop rejected"));
            trafficSpeed=0.f;
            for(ULONGLONG i=1;i<=5;++i)tickTo(t11Settle,clockM+2000+i*250);
            expect(t11Settle.parked && takeUnitEvent()==UnitEvent::TrafficStop && !takeUnitEvent());
            t11Settle.end();
            // Control: settled inside the window but still over the line: refused, as before.
            TrafficStop t11Over;
            T9Trace overTrace{"t11Over",&t11Over};
            t9Start(t11Over);
            const auto clockO=steerIn(t11Over)+250;
            padPosition={5.47f,30.f,0,0};trafficSpeed=.3f;
            tickTo(t11Over,clockO);
            padPosition={5.45f,32.6f,0,0};trafficSpeed=.2f; // R13: beside the corrected point, 2 m further on
            fleetSamples.clear();
            tickTo(t11Over,clockO+2000);
            expect(!t11Over.haltIssued && !t11Over.parked && !takeUnitEvent());
            if(t11Over.hasShoulder)tickTo(t11Over,clockO+5250);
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
            expect(t12Strip.hasShoulder && t12Strip.onStrip && std::abs(t12Strip.curb.x-6.15f)<.01f && std::abs(t12Strip.curb.y-t11Y)<.01f &&
                   stopLogged("Pull-over / stop point / paved apron beyond the graph edge, parked row 5.8 m out / right 6.2 m"));
            padPosition={5.85f,t11Y-1.f,0,0};trafficSpeed=.3f;
            const auto clockR=t12Strip.lastProgress+1000;
            tickTo(t12Strip,clockR);
            expect(t12Strip.haltIssued);
            trafficSpeed=0.f;
            for(ULONGLONG i=1;i<=5;++i)tickTo(t12Strip,clockR+i*250);
            expect(t12Strip.parked && takeUnitEvent()==UnitEvent::TrafficStop && !takeUnitEvent());
            t12Strip.end();
        }
        // Negatives: the row too close (near side 3.15 m, under 3.4 m), the row deep in a lot (centre
        // 10 m out): not the lane-line answer (R12), and no parking row. R21: the open ground 1 m clear of the
        // lane, past the near row's way in. Then a pedestrian on the way in and a pole beside the body: the next strip.
        for(const float rowX:{8.6f,14.5f}){
            t12Row(rowX);
            fleetSamples.clear();
            TrafficStop t12NoRow;
            T9Trace trace{"t12NoRow",&t12NoRow};
            t11Start(t12NoRow);
            expect(t12NoRow.hasShoulder && t12NoRow.onStrip && !t12NoRow.haltIssued && std::abs(t12NoRow.curb.x-6.65f)<.01f &&
                   std::abs(t12NoRow.curb.y-(rowX<9.f?t11Y+12.f:t11Y))<.01f && !stopLogged("parked row") &&
                   stopLogged("Pull-over / stop point / open level margin beyond the graph edge"));
            t12NoRow.end();
        }
        {
            t12Row(10.f);t12PedOn=true;t12PedAt={4.8f,t11Y-6.f,0,0};
            fleetSamples.clear();
            TrafficStop t12Ped;
            T9Trace trace{"t12Ped",&t12Ped};
            t11Start(t12Ped);
            expect(t12Ped.hasShoulder && t12Ped.onStrip && t12Ped.curb.y>=t11Y+6.f && std::abs(t12Ped.curb.x-6.15f)<.01f &&
                   stopLogged("Pull-over / road side kept / strip 0.25 m right: roadside strip entry occupied / pedestrian "));
            t12Ped.end();t12PedOn=false;
        }
        {
            t12Row(10.f);t12Pole={6.85f,t11Y,0,0};
            fleetSamples.clear();
            TrafficStop t12Pole9;
            T9Trace trace{"t12Pole",&t12Pole9};
            t11Start(t12Pole9);
            expect(t12Pole9.hasShoulder && t12Pole9.onStrip && t12Pole9.curb.y>=t11Y+6.f && std::abs(t12Pole9.curb.x-6.15f)<.01f &&
                   stopLogged("Pull-over / road side kept / strip 0.25 m right: roadside strip obstructed"));
            t12Pole9.end();t12Pole={1e9f,1e9f,0,0};
        }
        {
            // Revalidated before the final park: a pedestrian steps onto the chosen footprint. R18: a person
            // walks on, so the driver brakes and waits 3 s with the place kept, then takes another.
            t12Row(10.f);
            TrafficStop t12Late;
            T9Trace trace{"t12Late",&t12Late};
            t11Start(t12Late);
            expect(t12Late.onStrip && std::abs(t12Late.curb.x-6.15f)<.01f);
            padPosition={0,t11Y-20.f,0,0};trafficSpeed=8.f;
            const auto clockV=t12Late.lastProgress+1000;
            tickTo(t12Late,clockV);
            expect(t12Late.finalApproach && !t12Late.parking);
            t12PedOn=true;t12PedAt={5.85f,t11Y,0,0};
            padPosition={2.5f,t11Y-12.f,0,0};trafficSpeed=5.f;
            fleetSamples.clear();
            tickTo(t12Late,clockV+500);
            expect(t12Late.hasShoulder && t12Late.holdingPark && !t12Late.parking && !t12Late.haltIssued && t12Late.stopRejects==0 &&
                   stopLogged("Pull-over / obstacle on active path / yielding / pedestrian on the approach"));
            const auto lateHalts=stopHaltsReleased;trafficSpeed=0.f;
            const auto latePoint=t12Late.curb;
            for(int i=1;i<=13;++i)tickTo(t12Late,clockV+500+i*250);
            expect(!t12Late.holdingPark && !t12Late.parking && t12Late.stopRejects==1 && t12Late.nearRefused(latePoint) &&
                   !(t12Late.hasShoulder && distance(t12Late.curb,latePoint)<5.f) && stopHaltsReleased==lateHalts+1 &&
                   stopLogged("Pull-over / stop rejected / path stayed occupied"));
            t12Late.end();t12PedOn=false;
        }
        nearbyList=nearby9;queuedAt=queued9;
        {
            // A 2.4 x 6.6 m body on the Test9 strip (answer 6.0 m, graph to 4.5 m, kerb 7.0 m):
            // it needs level ground 3.0 m past the edge, so the strip is refused at choice
            // instead of being taken at 5.65 m and refused on arrival with a corner on the lane.
            roadSideLine=6.f;worldRoadEdge=4.5f;t9Kerb=7.f;t9Rise=.2f;t12Wide=true;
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
            padPosition={5.85f,t12Fits.curb.y-1.f,0,0};trafficSpeed=.3f;
            const auto clockW9=t12Fits.lastProgress+1000;
            tickTo(t12Fits,clockW9);
            expect(t12Fits.haltIssued);
            trafficSpeed=0.f;
            for(ULONGLONG i=1;i<=5;++i)tickTo(t12Fits,clockW9+i*250);
            expect(t12Fits.parked && takeUnitEvent()==UnitEvent::TrafficStop && !takeUnitEvent());
            t12Fits.end();t12Wide=false;t9Kerb=7.f;t9Rise=.15f;
        }
        nearbyList=nearby9;queuedAt=queued9;
        // ---- 0.8 Test 1 replays ----
        {
            // A 6.5 m walk put a car 5.2 m right with its left corners on the graph; it was announced.
            // No road-side answer; graph to 3.75 m, level paving to a 15 cm kerb at 6.5 m: 2.75 m
            // beyond the graph edge takes the 2.0 x 5.2 m body. It stands at 4.9 m as a strip (so the
            // arrival check holds its corners off the graph), and parks there.
            hasCurb=false;worldRoadEdge=3.75f;t9Kerb=6.5f;
            fleetSamples.clear();
            TrafficStop t1Walk;
            T9Trace trace{"t1Walk",&t1Walk};
            t9Start(t1Walk);
            expect(t1Walk.hasShoulder && t1Walk.onStrip && std::abs(t1Walk.curb.x-4.9f)<.01f && std::abs(t1Walk.curb.y-31.f)<.01f &&
                   stopLogged("Pull-over / stop point / margin strip beyond the graph edge 3.50 m, paved to 6.25 m / right 4.9 m"));
            padPosition={4.9f,30.f,0,0};trafficSpeed=.3f;
            const auto clockT1=t1Walk.lastProgress+1000;
            tickTo(t1Walk,clockT1);
            expect(t1Walk.haltIssued && parkingBrake);
            trafficSpeed=0.f;
            for(ULONGLONG i=1;i<=5;++i)tickTo(t1Walk,clockT1+i*250);
            expect(t1Walk.parked && takeUnitEvent()==UnitEvent::TrafficStop && !takeUnitEvent());
            t1Walk.end();
        }
        {
            // Mostly graph (parking or bike lane on the graph, 0.5 m paving beyond): the margin edge
            // placement stays eligible, not a strip, and parks as before. R13: 0.25 m nearer the kerb, so a small miss passes.
            hasCurb=false;worldRoadEdge=6.f;t9Kerb=6.5f;
            fleetSamples.clear();
            TrafficStop t1Lane;
            T9Trace trace{"t1Lane",&t1Lane};
            t9Start(t1Lane);
            expect(t1Lane.hasShoulder && !t1Lane.onStrip && std::abs(t1Lane.curb.x-5.2f)<.01f &&
                   stopLogged("Pull-over / stop point / margin edge 6.25 m / right ") && !stopLogged("margin strip"));
            padPosition={4.95f,30.f,0,0};trafficSpeed=.3f;
            const auto clockL1=t1Lane.lastProgress+1000;
            tickTo(t1Lane,clockL1);
            expect(t1Lane.haltIssued);
            trafficSpeed=0.f;
            for(ULONGLONG i=1;i<=5;++i)tickTo(t1Lane,clockL1+i*250);
            expect(t1Lane.parked && takeUnitEvent()==UnitEvent::TrafficStop && !takeUnitEvent());
            t1Lane.end();
        }
        {
            // The same 6.5 m walk with the graph to 4.3 m: 2.25 m of measured paving is under the
            // strip's 2.6 m reach but takes the 2.0 m body. The edge placement (5.2 m) left its left
            // side at 4.2 m, on the graph; it stands at 5.5 m, left side 0.2 m clear, and parks.
            hasCurb=false;worldRoadEdge=4.3f;t9Kerb=6.7f;t9Rise=.2f; // too high to stand astride (R10)
            fleetSamples.clear();
            TrafficStop t1Snug;
            T9Trace trace{"t1Snug",&t1Snug};
            t9Start(t1Snug);
            expect(t1Snug.hasShoulder && !t1Snug.onStrip && std::abs(t1Snug.curb.x-5.5f)<.01f && std::abs(t1Snug.curb.y-31.f)<.01f &&
                   stopLogged("Pull-over / stop point / margin edge 6.50 m / right 5.5 m"));
            padPosition={5.5f,30.f,0,0};trafficSpeed=.3f;
            const auto clockN1=t1Snug.lastProgress+1000;
            tickTo(t1Snug,clockN1);
            expect(t1Snug.haltIssued && parkingBrake);
            trafficSpeed=0.f;
            for(ULONGLONG i=1;i<=5;++i)tickTo(t1Snug,clockN1+i*250);
            expect(t1Snug.parked && takeUnitEvent()==UnitEvent::TrafficStop && !takeUnitEvent());
            t1Snug.end();
            // A pole where the right side would stand, clear of the edge placement and its way in: that one is kept.
            t12Pole={6.77f,29.f,0,0};
            TrafficStop t1Pole;
            T9Trace poleTrace{"t1Pole",&t1Pole};
            t9Start(t1Pole);
            expect(t1Pole.hasShoulder && !t1Pole.onStrip && std::abs(t1Pole.curb.x-5.2f)<.01f && std::abs(t1Pole.curb.y-31.f)<.01f);
            t1Pole.end();t12Pole={1e9f,1e9f,0,0};
            // Posts between the lane and the place: beside the rear left corner, and 0.05 m inside the right
            // side at mirror height. Both touch the edge placement (body 4.2 to 6.2 m) too. It was kept; since
            // 0.8 the driver's side and the swept body are measured: the next place past the post.
            for(const Vector3 post:{Vector3{4.5f,28.f,0,0},Vector3{6.15f,29.f,0,0}}){
                t12Pole=post;
                TrafficStop t1Post;
                T9Trace postTrace{"t1Post",&t1Post};
                t9Start(t1Post);
                expect(t1Post.hasShoulder && !t1Post.onStrip && std::abs(t1Post.curb.x-5.5f)<.01f && std::abs(t1Post.curb.y-(post.x<5.f?43.f:37.f))<.01f);
                t1Post.end();t12Pole={1e9f,1e9f,0,0};
            }
            // A cross-street node in reach of the shifted point only: the arrival check samples it
            // about the stop point and would refuse the car there. The edge placement halts.
            t1NodeX=5.4f;
            TrafficStop t1Node;
            T9Trace nodeTrace{"t1Node",&t1Node};
            t9Start(t1Node);
            expect(t1Node.hasShoulder && !t1Node.onStrip && std::abs(t1Node.curb.x-5.2f)<.01f && std::abs(t1Node.curb.y-31.f)<.01f);
            padPosition={5.2f,30.f,0,0};trafficSpeed=.3f;
            tickTo(t1Node,t1Node.lastProgress+1000);
            expect(t1Node.haltIssued);
            t1Node.end();t1NodeX=1e9f;
            // Already in line 10 m short, nothing new to sample: the shifted point is kept although
            // the graph (to 4.28 m) does not reach 1.2 m left of it. The walk measured the paving.
            worldRoadEdge=4.28f;
            TrafficStop t1Line;
            T9Trace lineTrace{"t1Line",&t1Line};
            t11Start(t1Line);
            expect(t1Line.hasShoulder && !t1Line.finalApproach && std::abs(t1Line.curb.x-5.5f)<.01f && std::abs(t1Line.curb.y-t11Y)<.01f);
            padPosition={5.3f,t11Y-10.f,0,0};trafficSpeed=4.f;
            tickTo(t1Line,t1Line.lastProgress+1000);
            expect(t1Line.hasShoulder && t1Line.finalApproach && t1Line.stopRejects==0 && std::abs(t1Line.curb.x-5.5f)<.01f);
            t1Line.end();t9Rise=.15f;
        }
        {
            // The same for a strip: graph to 3.6 m, the point at 4.9 m, so 1.2 m left of it (3.7 m)
            // is off the graph. In line 10 m short with nothing new to sample, it was dropped as
            // off the road although nothing had changed. It is kept, and the car halts there.
            hasCurb=false;worldRoadEdge=3.6f;t9Kerb=6.5f;
            TrafficStop t1Held;
            T9Trace heldTrace{"t1Held",&t1Held};
            t11Start(t1Held);
            expect(t1Held.hasShoulder && t1Held.onStrip && !t1Held.finalApproach && std::abs(t1Held.curb.x-5.15f)<.01f &&
                   std::abs(t1Held.curb.y-t11Y)<.01f);
            padPosition={4.7f,t11Y-10.f,0,0};trafficSpeed=4.f;
            fleetSamples.clear();
            const auto clockH1=t1Held.lastProgress+1000;
            tickTo(t1Held,clockH1);
            expect(t1Held.hasShoulder && t1Held.onStrip && t1Held.finalApproach && t1Held.stopRejects==0 &&
                   std::abs(t1Held.curb.x-5.15f)<.01f && !stopLogged("target lost"));
            padPosition={4.9f,t11Y-1.f,0,0};trafficSpeed=.3f;
            tickTo(t1Held,clockH1+1000);
            expect(t1Held.haltIssued && parkingBrake);
            t1Held.end();
            // Controls: the strip changed after the choice, so the held point is dropped, with the reason.
            auto t1Dropped=[&](const char* t1Name,const char* t1Why,auto t1Change){
                worldRoadEdge=3.6f;t9Kerb=6.5f;t9Rise=.2f;
                TrafficStop t1Gone;
                T9Trace goneTrace{t1Name,&t1Gone};
                t11Start(t1Gone);
                expect(t1Gone.onStrip && !t1Gone.finalApproach && std::abs(t1Gone.curb.x-5.15f)<.01f);
                t1Change();
                padPosition={4.7f,t11Y-10.f,0,0};trafficSpeed=4.f;
                fleetSamples.clear();
                tickTo(t1Gone,t1Gone.lastProgress+1000);
                // R18: refused for good, but no failed place yet: the driver never steered for it.
                expect(!t1Gone.hasShoulder && !t1Gone.haltIssued && t1Gone.stopRejects==0 && t1Gone.failedSpots==0 &&
                       t1Gone.nearRefused({5.15f,t11Y,0,0}) && stopLogged(t1Why) &&
                       stopLogged("Pull-over / target lost / merge 0.5 m right in 10.0 m, no new point"));
                t1Gone.end();
                t12Pole={1e9f,1e9f,0,0};t12PedOn=false;junctionFrom=junctionTo=0.f;t9Rise=.15f;
            };
            t1Dropped("t1Held paving","Pull-over / roadside rejected / roadside strip not level / step 2.6 m past the graph edge",
                      [&]{t9Kerb=6.f;});
            t1Dropped("t1Held road","Pull-over / roadside rejected / road beyond the roadside strip / road 1.4 m past the graph edge",
                      [&]{worldRoadEdge=6.2f;});
            t1Dropped("t1Held pole","Pull-over / roadside rejected / roadside strip obstructed",
                      [&]{t12Pole={5.9f,t11Y-1.f,0,0};});
            t1Dropped("t1Held pedestrian","Pull-over / roadside rejected / roadside strip entry occupied / pedestrian ",
                      [&]{t12PedOn=true;t12PedAt={4.8f,t11Y-6.f,0,0};});
            t1Dropped("t1Held junction","Pull-over / roadside rejected / cross-street node",
                      [&]{junctionFrom=t11Y-2.f;junctionTo=t11Y+2.f;});
        }
        {
            // A re-pick past 200 m was granted 16 s for 35 m. R18: a place has 22 s from its choice, and asking again
            // changes nothing. The command ends after ten failed places or 600 m, and a place lost in the lane is replaced.
            hasCurb=true;roadSideLine=6.f;worldRoadEdge=4.5f;t9Kerb=7.f;
            TrafficStop t1Grant;
            T9Trace trace{"t1Grant",&t1Grant};
            t9Start(t1Grant);
            const auto deadlineG=t1Grant.requestedAt+22000,clockG=deadlineG-1000;
            expect(t1Grant.hasShoulder && t1Grant.deadline==deadlineG);
            for(const auto& [y,rejects]:{std::pair{230.f,0u},{100.f,3u},{100.f,0u}}){
                t1Grant.stopRejects=rejects;t1Grant.grantApproach({0,y,0,0},5.f,clockG);
                expect(t1Grant.deadline==deadlineG);
            }
            expect(t1Grant.restartBudget({0,614.f,0,0}) && !t1Grant.restartBudget({0,616.f,0,0}));
            t1Grant.stopRejects=9;expect(t1Grant.restartBudget({0,100.f,0,0}));
            t1Grant.stopRejects=10;expect(!t1Grant.restartBudget({0,100.f,0,0}));
            t1Grant.end();
            TrafficStop t1Lost;
            T9Trace lostTrace{"t1Lost",&t1Lost};
            t9Start(t1Lost);
            expect(t1Lost.hasShoulder && t1Lost.stopRejects==0);
            const auto lostPoint=t1Lost.curb;
            padPosition={0,lostPoint.y+8.f,0,0};trafficSpeed=5.f;
            fleetSamples.clear();
            const auto lostAt=t1Lost.lastProgress+1000;
            tickTo(t1Lost,lostAt);tickTo(t1Lost,lostAt+500);
            expect(t1Lost.stopRejects==0 && t1Lost.nearRefused(lostPoint) && t1Lost.hasShoulder && !t1Lost.haltIssued &&
                   t1Lost.curb.y>=padPosition.y+2.4f*t1Lost.curb.x && stopLogged("Pull-over / target lost / passed the stop point"));
            t1Lost.end();
        }
        // ---- 0.8: the officer's side of the place, 0.45 m left of the car from 1 m behind it to 0.5 m ahead ----
        for(int side=0;side<4;++side){
            // World of t9Strip: 5.65 m right, 16 m ahead. 0: a pole by the front left corner, clear of the car and of its
            // way in. 1: no ground answers there. 2: the pole outside that strip, no matter. 3: it is met on the way in.
            hasCurb=true;roadSideLine=6.f;worldRoadEdge=4.5f;t9Kerb=7.f;t9Rise=.15f;fleetSamples.clear();
            const Vector3 s8Pole{4.f,34.2f,0,0};
            if(side==0)t12Pole=s8Pole;
            if(side==1)t9Hole={4.2f,34.1f,0,0};
            if(side==2)t12Pole={3.3f,34.2f,0,0};
            TrafficStop s8Side;
            T9Trace trace{"s8Side",&s8Side};
            t9Start(s8Side);
            const bool there=s8Side.hasShoulder && std::abs(s8Side.curb.x-5.65f)<.01f && std::abs(s8Side.curb.y-31.f)<.01f;
            expect(there==(side>=2) && (there || !s8Side.hasShoulder || s8Side.curb.y>=37.f) &&
                   stopLogged("Pull-over / roadside rejected / driver side obstructed")==(side==0) &&
                   stopLogged("Pull-over / roadside rejected / driver side ground unknown")==(side==1));
            if(side==3){
                const auto clockD=steerIn(s8Side)+250;
                t12Pole=s8Pole;padPosition={2.f,20.f,0,0};trafficSpeed=4.f;
                for(int i=0;i<4;++i){
                    tickTo(s8Side,clockD+i*250);
                    expect(!s8Side.haltIssued && !s8Side.parked && !parkingBrake && !takeUnitEvent());
                }
                expect(s8Side.nearRefused({5.65f,31.f,0,0}) && stopLogged("Pull-over / stop rejected / driver side obstructed"));
                // The next place is planned with a way in that starts beyond the pole. A straight line from the car meets it.
                expect(s8Side.hasShoulder && std::abs(s8Side.curb.y-48.f)<.01f);
            }
            s8Side.end();t12Pole=t9Hole={1e9f,1e9f,0,0};
        }
        // ---- 0.8 Test 2: stopped in the lane beside a wide pullout or bike lane ----
        auto t2World=[&](bool t2Answers,float t2Line,float t2Edge,float t2Kerb,float t2Rise=.15f){
            t9Rise=t2Rise;
            hasCurb=t2Answers;roadSideLine=t2Line;worldRoadEdge=t2Edge;t9Kerb=t2Kerb;testHeading=0;fleetSamples.clear();
        };
        auto t2Park=[&](TrafficStop& s2,float x,float y,float heading=0.f){
            const auto t2Clock=(s2.parking?s2.lastReal:steerIn(s2))+250;
            padPosition={x,y-1.f,0,0};trafficSpeed=.3f;testHeading=heading;
            tickTo(s2,t2Clock);
            expect(s2.haltIssued && parkingBrake);
            trafficSpeed=0.f;
            for(ULONGLONG i=1;i<=5;++i)tickTo(s2,t2Clock+i*250);
            expect(s2.parked && takeUnitEvent()==UnitEvent::TrafficStop && !takeUnitEvent());
        };
        {
            // Site choice, map answer on the lane edge (4.2 m, graph to 4.5 m). An empty pullout 6 m
            // deep was refused as an open lot and the car stopped on the answer, in the lane.
            t2World(true,4.2f,4.5f,10.5f);sideStreet(t11Y);
            TrafficStop t2Deep;
            T9Trace trace{"t2Deep",&t2Deep};
            t11Start(t2Deep);
            // The 0.25 m allowance puts the body about 0.4 m from the kerb.
            expect(t2Deep.hasShoulder && t2Deep.onStrip && std::abs(t2Deep.curb.x-9.10f)<.01f && std::abs(t2Deep.curb.y-t11Y)<.01f);
            t2Park(t2Deep,8.85f,t11Y);
            t2Deep.end();
            junctionFrom=junctionTo=0.f; // R21: with no junction near, beside the lane
            t11Start(t2Deep);
            expect(t2Deep.hasShoulder && t2Deep.onStrip && std::abs(t2Deep.curb.x-6.65f)<.01f && std::abs(t2Deep.curb.y-t11Y)<.01f);
            t2Deep.end();
            // Control: a kerb more than 9 m past the lane edge is a lot. R12: the lane-line answer beside it is
            // no stop point. R21: its open edge beside the lane is one.
            t2World(true,4.2f,4.5f,14.f);
            TrafficStop t2Lot;
            T9Trace lotTrace{"t2Lot",&t2Lot};
            t11Start(t2Lot);
            expect(t2Lot.hasShoulder && t2Lot.onStrip && std::abs(t2Lot.curb.x-6.65f)<.01f && std::abs(t2Lot.curb.y-t11Y)<.01f &&
                   !t2Lot.haltIssued && stopLogged("Pull-over / stop point / open level margin beyond the graph edge"));
            t2Lot.end();
        }
        {
            // The same pullout with no map answer: no stop point at all before.
            t2World(false,0.f,4.5f,10.5f);sideStreet(49.f);
            TrafficStop t2Bare;
            T9Trace trace{"t2Bare",&t2Bare};
            t9Start(t2Bare);
            // R11: 3.5 m further in than 5.65 m, at the first distance where 1 in 2.4 (from rest) reaches it.
            expect(t2Bare.hasShoulder && t2Bare.onStrip && std::abs(t2Bare.curb.x-9.15f)<.01f && std::abs(t2Bare.curb.y-37.f)<.01f);
            t2Park(t2Bare,9.15f,37.f);
            t2Bare.end();junctionFrom=junctionTo=0.f;
        }
        {
            // A bike lane mostly on the graph (to 6.0 m), kerb at 7.3 m: 3.1 m past the answer, out of
            // the 2.5 m kerb reach and of the 7 m walk, and too narrow for a strip. It stopped on the
            // answer; now 1.3 m inside the kerb, here 20 cm high.
            t2World(true,4.2f,6.f,7.3f,.2f);
            TrafficStop t2Bike;
            T9Trace trace{"t2Bike",&t2Bike};
            t11Start(t2Bike);
            expect(t2Bike.hasShoulder && !t2Bike.onStrip && std::abs(t2Bike.curb.x-5.9f)<.01f && std::abs(t2Bike.curb.y-t11Y)<.01f &&
                   stopLogged("Pull-over / stop point / road side, kerb 3.00 m beyond / right 5.9 m"));
            t2Park(t2Bike,5.9f,t11Y);
            t2Bike.end();
            // Without a map answer the walk refused it as wider than 6.75 m.
            t2World(false,0.f,6.f,7.3f,.2f);
            TrafficStop t2Walk;
            T9Trace walkTrace{"t2Walk",&t2Walk};
            t9Start(t2Walk);
            expect(t2Walk.hasShoulder && !t2Walk.onStrip && std::abs(t2Walk.curb.x-5.95f)<.01f && std::abs(t2Walk.curb.y-31.f)<.01f &&
                   stopLogged("Pull-over / stop point / margin edge 7.25 m, kerbed / right "));
            t2Park(t2Walk,5.95f,31.f);
            t2Walk.end();
            // R10: a 15 cm kerb there is mounted: off the graph, the left wheels still on the road side of the kerb.
            t2World(false,0.f,6.f,7.3f);
            t9Start(t2Walk);
            expect(t2Walk.hasShoulder && t2Walk.onStrip && t2Walk.curb.x-1.f>worldRoadEdge && t2Walk.curb.x-1.f<t9Kerb);
            t2Walk.end();
        }
        {
            // The road bends left from the stop point: at +9 m the lane is 0.68 m left of the
            // tangent, so the strip was refused for want of a lane and the answer was used.
            t2World(true,4.2f,4.5f,8.2f);t2Bend=t11Y;
            TrafficStop t2Curve;
            T9Trace trace{"t2Curve",&t2Curve};
            t11Start(t2Curve);
            expect(t2Curve.hasShoulder && t2Curve.onStrip && std::abs(t2Curve.curb.x-6.90f)<.01f && std::abs(t2Curve.curb.y-t11Y)<.01f);
            t2Curve.end();t2Bend=1e9f;
        }
        // R12: a held point with no measured kerb. It was the lane-line answer 4.2 m right; now the open margin,
        // deep because a side street follows (R21). Steers in and returns the time of the park order.
        auto r12Deep=[&](TrafficStop& s12){
            sideStreet(t11Y);
            t11Start(s12);
            expect(s12.hasShoulder && s12.onStrip && std::abs(s12.curb.x-9.65f)<.01f && std::abs(s12.curb.y-t11Y)<.01f);
            return steerIn(s12);
        };
        {
            // Driver outcome: 1.4 m left of a good point with nothing measured beside it. It was
            // announced there; now one final park, 2.5 m further on, then refused.
            t2World(true,4.2f,4.5f,20.f);
            TrafficStop t2Left;
            T9Trace trace{"t2Left",&t2Left};
            const auto clock2L=r12Deep(t2Left)+250;
            padPosition={8.25f,t11Y-1.f,0,0};trafficSpeed=.3f;
            tickTo(t2Left,clock2L);
            expect(!t2Left.haltIssued && t2Left.crept &&
                   stopLogged("Pull-over / final park / left of the stop point / 1.4 m left of it, no measured kerb"));
            expect(std::abs(t2Left.curb.y-t11Y-2.5f)<.01f);
            tickTo(t2Left,clock2L+2000);
            padPosition.y=t2Left.curb.y-1.f;
            tickTo(t2Left,clock2L+5250);
            expect(!t2Left.haltIssued && !t2Left.hasShoulder && !takeUnitEvent() && stopLogged("Pull-over / stop rejected / left of the stop point"));
            t2Left.end();junctionFrom=junctionTo=0.f;
        }
        for(const bool kerbside:{false,true}){
            // The park task was cut short while the car was still moving in at 3 m/s: 1.2 m left of
            // the point, or beside a kerb but at 16 degrees. It now finishes, then halts at the kerb.
            // R11: without one the finished car straddles the lane line on level ground: refused.
            // R12: such a point is no longer chosen, so the kerb goes after the choice.
            t2World(true,4.2f,4.5f,5.5f,.2f);
            TrafficStop t2Moving;
            T9Trace trace{kerbside?"t2Moving kerb":"t2Moving",&t2Moving};
            t11Start(t2Moving);
            expect(t2Moving.hasShoulder && !t2Moving.onStrip && std::abs(t2Moving.curb.x-4.2f)<.01f);
            if(!kerbside)t9Kerb=20.f;
            const auto clock2M=t2Moving.lastProgress+1000;
            padPosition={0,t11Y-20.f,0,0};trafficSpeed=8.f;
            tickTo(t2Moving,clock2M);
            padPosition={2.5f,t11Y-12.f,0,0};trafficSpeed=5.f;
            tickTo(t2Moving,clock2M+500);
            expect(t2Moving.finalApproach && t2Moving.parking && !t2Moving.haltIssued);
            const auto t2Aligns=alignOrders;
            padPosition={kerbside?4.f:3.f,t11Y-3.f,0,0};testHeading=kerbside?-.28f:0.f;trafficSpeed=3.f;
            tickTo(t2Moving,clock2M+1000);
            expect(!t2Moving.haltIssued && t2Moving.parking && !t2Moving.crept && alignOrders==t2Aligns);
            padPosition={4.1f,t11Y-.5f,0,0};testHeading=0;trafficSpeed=.2f;
            tickTo(t2Moving,clock2M+1500);
            expect(t2Moving.haltIssued==kerbside && t2Moving.hasShoulder==kerbside &&
                   stopLogged("Pull-over / stop rejected / body in the lane / level ground to the right")==!kerbside);
            t2Moving.end();
        }
        {
            // At rest beside the kerb but 16 degrees off: braked at once before. One straightening
            // park first; still angled after it, a kerbside stop is kept as before.
            t2World(true,4.2f,4.5f,5.5f,.2f);
            TrafficStop t2Angle;
            T9Trace trace{"t2Angle",&t2Angle};
            t11Start(t2Angle);
            const auto clock2A=steerIn(t2Angle)+250;
            const auto t2Aligns=alignOrders;
            padPosition={4.1f,t11Y-1.f,0,0};testHeading=.28f;trafficSpeed=.3f;
            tickTo(t2Angle,clock2A);
            expect(!t2Angle.haltIssued && t2Angle.crept && alignOrders==t2Aligns+1 &&
                   stopLogged("Pull-over / final park / angled at the stop point / angle 16 deg, beside the kerb"));
            tickTo(t2Angle,clock2A+1250);
            expect(t2Angle.haltIssued && !stopLogged("stop rejected"));
            t2Angle.end();testHeading=0;
        }
        {
            // A correction from rest was refused at the next 250 ms check, before the car could move.
            t2World(true,6.f,4.5f,7.f);
            TrafficStop t2Rest;
            T9Trace trace{"t2Rest",&t2Rest};
            t9Start(t2Rest);
            const auto clock2R=steerIn(t2Rest)+250;
            padPosition={5.47f,30.f,0,0};trafficSpeed=0.f;
            tickTo(t2Rest,clock2R);
            expect(t2Rest.crept);
            tickTo(t2Rest,clock2R+250);
            expect(t2Rest.hasShoulder && !t2Rest.haltIssued && !stopLogged("stop rejected"));
            padPosition={5.65f,30.4f,0,0};trafficSpeed=.2f;
            tickTo(t2Rest,clock2R+1250);
            expect(t2Rest.haltIssued);
            t2Rest.end();
        }
        {
            // Lights on: an ambient yield 3 m right, 0.6 m from a map answer on the lane line (graph to
            // 3.8 m), was accepted and announced with 4 m of level bike lane and shoulder beside it.
            // Since R18 only a driver who already stands at the edge when signalled is looked at this way.
            auto t2Yield=[&](TrafficStop& s2){
                signalLights=fieldDriving=true;padPosition={3.f,31.f,0,0};trafficSpeed=0.f;
                s2.start(player,4,[]{return false;});
                expect(s2.observeUntil && !reactionBlocked && !s2.hasShoulder);
                return s2.lastProgress+250;
            };
            t2World(true,3.6f,3.8f,7.f);
            TrafficStop t2Lights;
            T9Trace trace{"t2Lights",&t2Lights};
            auto t2At=t2Yield(t2Lights);
            tickTo(t2Lights,t2At);
            expect(!t2Lights.haltIssued && !t2Lights.observeUntil && t2Lights.hasShoulder && t2Lights.onStrip &&
                   std::abs(t2Lights.curb.x-5.6f)<.01f && std::abs(t2Lights.curb.y-47.f)<.01f && reactionBlocked);
            expect(stopLogged("Pull-over / roadside rejected / ambient yield, traffic lane to the right"));
            t2Park(t2Lights,5.6f,47.f);
            t2Lights.end();
            // Keep a kerb within reach or an officer already on foot. With no valid point ahead
            // (cross street), never accept a lane overlap as a successful yield.
            for(int t2Case=0;t2Case<4;++t2Case){
                t2World(true,3.6f,t2Case==3?8.f:3.8f,t2Case==0?4.5f:t2Case==3?20.f:7.f);
                TrafficStop t2Kept;
                T9Trace keptTrace{"t2Kept",&t2Kept};
                t2At=t2Yield(t2Kept);
                if(t2Case==1)fieldDriving=false;
                if(t2Case>=2){junctionFrom=44.f;junctionTo=200.f;}
                for(int i=0;i<10;++i){ // past the end of the watch, with what then follows
                    tickTo(t2Kept,t2At+i*250);
                    expect(t2Kept.haltIssued==(t2Case<2) && !t2Kept.hasShoulder);
                }
                expect((t2Kept.parked && takeUnitEvent()==UnitEvent::TrafficStop)==(t2Case<2) && !takeUnitEvent());
                t2Kept.end();junctionFrom=junctionTo=0.f;
            }
            signalLights=fieldDriving=false;
        }
        {
            // A moving rider in the bike lane was skipped by the last check before the park, which was
            // issued across it. World as t11Bike: graph to 4.5 m, point 5.85 m, kerb 7.6 m.
            auto t3Place=[&](float t3X,float t3Ahead,float t3Speed){queuedAt={t3X,t11Y+t3Ahead,0,0};t3Pace=t3Speed;};
            int t3Drives=0; // drive orders just before that check
            // Up to the check before the park: 3.35 m left of the point, 12 m short, 5 m/s. `held`: a rider beside
            // the car since the way in was first due, so the driver is still in the lane (R17).
            auto t3Commit=[&](TrafficStop& s3,float t3X,float t3Ahead,float t3Speed,float t3CarX=2.5f,bool held=false){
                t2World(true,4.2f,4.5f,7.6f);
                nearbyList={0,0,2,0,0,car.a,car.b,queuedCar.a,queuedCar.b};t3Place(5.85f,-100.f,5.f);
                t11Start(s3);
                expect(s3.onStrip && std::abs(s3.curb.x-5.85f)<.01f && std::abs(s3.curb.y-t11Y)<.01f);
                const auto t3Clock=s3.lastProgress+1000;
                padPosition={0,t11Y-(held?33.f:20.f),0,0};trafficSpeed=held?10.f:12.f;
                if(held)t3Place(5.85f,-33.f,8.f);
                tickTo(s3,t3Clock);
                expect(s3.finalApproach && !s3.parking && s3.laneHold==held);
                t3Place(t3X,t3Ahead,t3Speed);padPosition={t3CarX,t11Y-12.f,0,0};trafficSpeed=5.f;
                t3Drives=driveOrders;
                tickTo(s3,t3Clock+500);
                return t3Clock+500;
            };
            {
                // Closing from 8 m behind the car: it holds its lane with one order and keeps the
                // point. Once the rider is past, it parks there.
                const auto t3Aligns=alignOrders;
                TrafficStop t3Rider;
                T9Trace trace{"t3Rider",&t3Rider};
                const auto t3At=t3Commit(t3Rider,5.85f,-20.f,5.f,2.5f,true);
                const auto t3Held=driveOrders;
                expect(!t3Rider.parking && t3Rider.hasShoulder && t3Rider.stopRejects==0 && alignOrders==t3Aligns &&
                       t3Held==t3Drives+1 && stopLogged("Pull-over / yielding before the merge / 3.3 m right, -8.0 m ahead, 5.0 m/s"));
                t3Place(5.85f,-10.f,5.f);padPosition={2.5f,t11Y-11.5f,0,0};trafficSpeed=2.5f;
                tickTo(t3Rider,t3At+500);
                expect(!t3Rider.parking && t3Rider.hasShoulder && driveOrders==t3Held);
                t3Place(5.85f,8.f,5.f);padPosition={2.5f,t11Y-11.f,0,0};
                tickTo(t3Rider,t3At+1000);
                expect(t3Rider.parking && alignOrders==t3Aligns+1 && t3Rider.stopRejects==0 && std::abs(t3Rider.curb.y-t11Y)<.01f);
                // Someone walks out between the car and the place: braked for, although the driver had been held in the lane.
                t12PedOn=true;t12PedAt={4.2f,t11Y-5.f,0,0};
                tickTo(t3Rider,t3At+1500);
                expect(t3Rider.holdingPark && t3Rider.stopRejects==0);
                t12PedOn=false;
                tickTo(t3Rider,t3At+2000);
                expect(!t3Rider.holdingPark && t3Rider.parking && alignOrders==t3Aligns+2);
                t2Park(t3Rider,5.85f,t11Y);
                t3Rider.end();
            }
            {
                // The same rider, met only once the way in had been clear: one brake, no other order, the point
                // kept. Past, the brake is released, and the park follows at the next check.
                const auto t3Aligns=alignOrders;
                TrafficStop t3Late;
                T9Trace trace{"t3Late",&t3Late};
                const auto t3At=t3Commit(t3Late,5.85f,-20.f,5.f);
                const auto t3Released=stopHaltsReleased;
                expect(t3Late.holdingPark && !t3Late.parking && t3Late.hasShoulder && t3Late.stopRejects==0 && alignOrders==t3Aligns &&
                       driveOrders==t3Drives && stopLogged("Pull-over / obstacle on active path / yielding / vehicle on the approach"));
                t3Place(5.85f,8.f,5.f);trafficSpeed=2.5f;
                tickTo(t3Late,t3At+500);
                expect(!t3Late.holdingPark && !t3Late.parking && stopHaltsReleased==t3Released+1 && driveOrders==t3Drives+1);
                tickTo(t3Late,t3At+750);
                expect(t3Late.parking && alignOrders==t3Aligns+1 && t3Late.stopRejects==0 && std::abs(t3Late.curb.y-t11Y)<.01f);
                t2Park(t3Late,5.85f,t11Y);
                t3Late.end();
            }
            {
                // The rider clears with the point only 6 m ahead: the next point, not a steep park. Counted
                // since R18, as the driver had begun to steer for it.
                TrafficStop t3Steep;
                T9Trace trace{"t3Steep",&t3Steep};
                const auto t3Aligns=alignOrders;
                const auto t3At=t3Commit(t3Steep,5.85f,-14.f,5.f,0.f);
                expect(!t3Steep.parking && t3Steep.hasShoulder);
                t3Place(5.85f,8.f,5.f);padPosition={0,t11Y-6.f,0,0};trafficSpeed=2.5f;
                tickTo(t3Steep,t3At+500);
                expect(!t3Steep.parking && alignOrders==t3Aligns && t3Steep.stopRejects==1 && t3Steep.nearRefused({5.85f,t11Y,0,0}));
                t3Place(5.85f,40.f,5.f);tickTo(t3Steep,t3At+1000);
                expect(t3Steep.hasShoulder && t3Steep.onStrip && t3Steep.stopRejects==1 && t3Steep.curb.y>t11Y+6.f &&
                       t3Steep.curb.y-padPosition.y>=2.4f*t3Steep.curb.x);
                t3Steep.end();
            }
            // Not in the way: passing in the lane to the left, following in the car's own lane, a rider
            // too far back to arrive, a rider already past. The park is issued at once.
            for(const Vector3 t3Mover:{Vector3{-1.f,-20.f,12.f,0},Vector3{2.5f,-20.f,5.f,0},Vector3{5.85f,-45.f,5.f,0},Vector3{5.85f,8.f,5.f,0}}){
                TrafficStop t3Passing;
                T9Trace trace{"t3Passing",&t3Passing};
                t3Commit(t3Passing,t3Mover.x,t3Mover.y,t3Mover.z);
                expect(t3Passing.parking && t3Passing.stopRejects==0 && !stopLogged("yielding before the merge"));
                t3Passing.end();
            }
            {
                // Standing on the point: R18 waits 3 s for it to move, then the stop goes on to a point beyond it.
                const auto t3Aligns=alignOrders;
                TrafficStop t3Blocked;
                T9Trace trace{"t3Blocked",&t3Blocked};
                const auto t3At=t3Commit(t3Blocked,5.85f,0.f,0.f);
                trafficSpeed=0.f;
                tickTo(t3Blocked,t3At+2750);
                expect(!t3Blocked.parking && t3Blocked.holdingPark && t3Blocked.hasShoulder && t3Blocked.stopRejects==0 && alignOrders==t3Aligns);
                tickTo(t3Blocked,t3At+3000);
                expect(!t3Blocked.holdingPark && t3Blocked.stopRejects==1 && stopLogged("Pull-over / stop rejected / path stayed occupied"));
                tickTo(t3Blocked,t3At+3500);
                expect(t3Blocked.driver.valid() && t3Blocked.hasShoulder && t3Blocked.curb.y>t11Y+6.f);
                t3Blocked.end();
            }
            {
                // A strip that never clears: refused for good after 8 s, and the stop stays active. R18: never steered at,
                // so it is no failure of the driver's.
                TrafficStop t3Busy;
                T9Trace trace{"t3Busy",&t3Busy};
                const auto t3At=t3Commit(t3Busy,5.85f,-14.f,5.f,2.5f,true);
                trafficSpeed=2.5f;
                for(ULONGLONG i=1;i<16;++i)tickTo(t3Busy,t3At+i*500);
                expect(t3Busy.hasShoulder && !t3Busy.parking && t3Busy.stopRejects==0);
                tickTo(t3Busy,t3At+8000);
                expect(t3Busy.driver.valid() && !t3Busy.parking && t3Busy.stopRejects==0 && t3Busy.nearRefused({5.85f,t11Y,0,0}) &&
                       !(t3Busy.hasShoulder && std::abs(t3Busy.curb.y-t11Y)<6.f) &&
                       stopLogged("Pull-over / stop rejected / vehicle on the approach / 3.3 m right, -2.0 m ahead, 5.0 m/s"));
                t3Busy.end();
            }
            {
                // R10: 2.7 m right of the car, held at 2.5 m/s until 4.6 m ahead, where 7.36 m was
                // needed. It slows with the merge room left, then parks on the same point.
                const auto t4Aligns=alignOrders;
                TrafficStop t4Room;
                T9Trace trace{"t4Room",&t4Room};
                const auto t4At=t3Commit(t4Room,5.85f,-20.f,5.f,3.15f,true);
                const auto t4Held=driveOrders;
                expect(!t4Room.parking && t4Room.hasShoulder && std::abs(t4Room.cruise-2.5f)<.01f);
                t3Place(5.85f,-14.f,5.f);trafficSpeed=1.f;
                for(ULONGLONG i=1;i<=6;++i){
                    padPosition={3.15f,t11Y-12.f+.25f*static_cast<float>(i),0,0};
                    const float t4Cruise=t4Room.cruise;
                    tickTo(t4Room,t4At+i*250);
                    expect(t4Room.cruise>=t4Cruise-.51f); // eased off, never a halt
                }
                expect(t4Room.cruise<1.f && t4Room.cruise>=.5f && !t4Room.parking && !t4Room.haltIssued && driveOrders==t4Held);
                t3Place(5.85f,8.f,5.f);padPosition={3.55f,t11Y-10.f,0,0};
                tickTo(t4Room,t4At+1750);
                expect(t4Room.parking && alignOrders==t4Aligns+1 && t4Room.stopRejects==0 && std::abs(t4Room.curb.y-t11Y)<.01f &&
                       std::abs(t4ParkAngle-.174533f)<.0001f);
                t4Room.end();
            }
            {
                // R10: a rider closing while the car is held in the lane, before the park is due: eased off early, same drive order.
                t2World(true,4.2f,4.5f,7.6f);t3Place(5.85f,-100.f,5.f);
                TrafficStop t4Early;
                T9Trace trace{"t4Early",&t4Early};
                t11Start(t4Early);
                const auto t4Clock=t4Early.lastProgress+1000;
                padPosition={0,t11Y-33.f,0,0};trafficSpeed=10.f;t3Place(5.85f,-34.f,8.f);
                tickTo(t4Early,t4Clock);
                expect(t4Early.finalApproach && t4Early.laneHold && !t4Early.parking);
                const float t4Cruise=t4Early.cruise;const auto t4Orders=driveOrders;
                padPosition.y+=.5f;
                tickTo(t4Early,t4Clock+250);
                expect(t4Early.cruise<t4Cruise-.7f && t4Early.cruise>=4.f && !t4Early.parking && driveOrders==t4Orders);
                t4Early.end();
            }
            {
                // R10: no rider, but 3 m left of a point only 5 m ahead: the next point, never that park.
                const auto t4Aligns=alignOrders;
                TrafficStop t4Sharp;
                T9Trace trace{"t4Sharp",&t4Sharp};
                t2World(true,4.2f,4.5f,7.6f);t3Place(5.85f,-100.f,5.f);
                t11Start(t4Sharp);
                const auto t4Clock=t4Sharp.lastProgress+1000;
                padPosition={0,t11Y-20.f,0,0};trafficSpeed=12.f;
                tickTo(t4Sharp,t4Clock);
                padPosition={2.85f,t11Y-5.f,0,0};trafficSpeed=5.f;
                tickTo(t4Sharp,t4Clock+250);
                expect(!t4Sharp.parking && alignOrders==t4Aligns && t4Sharp.failedSpots==1 && t4Sharp.hasShoulder &&
                       t4Sharp.curb.y>t11Y+6.f && stopLogged("Pull-over / too close to merge, next point"));
                t4Sharp.end();
            }
            for(const bool t4Standing:{false,true}){
                // R10: the correction after a short arrival, 1.4 m left of the point, went out unchecked.
                // A rider beside it is let past first; a standing vehicle in the way refuses the point.
                t2World(true,4.2f,4.5f,20.f);t3Place(10.65f,-100.f,5.f);
                TrafficStop t4Creep;
                T9Trace trace{t4Standing?"t4Creep standing":"t4Creep",&t4Creep};
                const auto t4Clock=r12Deep(t4Creep)+250;const auto t4Aligns=alignOrders;
                padPosition={8.25f,t11Y-1.f,0,0};trafficSpeed=.3f;
                if(t4Standing)t3Place(10.65f,0.f,0.f);else t3Place(10.65f,-6.f,5.f);
                tickTo(t4Creep,t4Clock);
                expect(!t4Creep.crept && !t4Creep.haltIssued && alignOrders==t4Aligns && t4Creep.hasShoulder==!t4Standing);
                if(t4Standing)expect(stopLogged("Pull-over / stop rejected / roadside strip entry occupied / standing vehicle "));
                else{
                    expect(stopLogged("Pull-over / yielding before the correction / moving vehicle "));
                    t3Place(10.65f,30.f,5.f);
                    tickTo(t4Creep,t4Clock+500);
                    expect(t4Creep.crept && alignOrders==t4Aligns+1 && std::abs(t4ParkAngle-.174533f)<.0001f);
                }
                t4Creep.end();junctionFrom=junctionTo=0.f;
            }
            {
                // R10: the same for the straightening park at the point. R18: braked for the rider while parking, its park
                // given again once clear, and it never waits past 3 s.
                for(const bool t4Clears:{true,false}){
                    t2World(true,4.2f,4.5f,5.5f,.2f);t3Place(6.1f,-100.f,5.f);
                    TrafficStop t4Turn;
                    T9Trace trace{"t4Turn",&t4Turn};
                    t11Start(t4Turn);
                    const auto t4Clock=steerIn(t4Turn)+250;
                    padPosition={t4Turn.curb.x-.4f,t4Turn.curb.y-.7f,0,0};trafficSpeed=.3f;
                    testHeading=.4f;
                    const auto t4Aligns=alignOrders-1;
                    tickTo(t4Turn,t4Clock);
                    expect(t4Turn.parking && !t4Turn.haltIssued && alignOrders==t4Aligns+1);
                    t3Place(6.1f,-6.f,5.f);
                    tickTo(t4Turn,t4Clock+2500);
                    expect(t4Turn.holdingPark && t4Turn.hasShoulder && !t4Turn.realigned && alignOrders==t4Aligns+1);
                    if(t4Clears){
                        t3Place(6.1f,30.f,5.f);
                        tickTo(t4Turn,t4Clock+3000);
                        expect(!t4Turn.holdingPark && !t4Turn.realigned && alignOrders==t4Aligns+2);
                        tickTo(t4Turn,t4Clock+6750);
                        expect(t4Turn.realigned && alignOrders==t4Aligns+3 && t4Turn.stopRejects==0);
                    }else{
                        tickTo(t4Turn,t4Clock+3500);
                        expect(!t4Turn.holdingPark && !t4Turn.hasShoulder && !t4Turn.realigned && alignOrders==t4Aligns+1 && t4Turn.stopRejects==1 &&
                               stopLogged("Pull-over / stop rejected / path stayed occupied"));
                    }
                    t4Turn.end();testHeading=0;
                }
            }
            for(const bool t5Standing:{false,true}){
                // R10: the drive to the point was issued 34 m out across a rider beside the car, or toward a
                // vehicle standing on the point. The lane is kept with one order, and asked again. R19: once clear
                // the lane is still kept, up to the park.
                t2World(true,4.2f,4.5f,7.6f);t3Place(5.85f,-100.f,5.f);
                TrafficStop t5Hold;
                T9Trace trace{t5Standing?"t5Hold standing":"t5Hold",&t5Hold};
                t11Start(t5Hold);
                expect(t5Hold.hasShoulder && !t5Hold.finalApproach);
                const auto t5Clock=t5Hold.lastProgress+1000;
                const auto t5Drives=driveOrders,t5Steers=parkingOrders,t5Aligns=alignOrders;
                if(t5Standing)t3Place(5.85f,0.f,0.f);else t3Place(5.85f,-35.f,8.f);
                padPosition={0,t11Y-33.f,0,0};trafficSpeed=10.f;
                tickTo(t5Hold,t5Clock);
                expect(t5Hold.finalApproach && t5Hold.laneHold && t5Hold.hasShoulder && driveOrders==t5Drives+1 && parkingOrders==t5Steers &&
                       stopLogged(t5Standing?"Pull-over / holding the lane before the approach / roadside strip entry occupied / standing vehicle ":
                                             "Pull-over / holding the lane before the approach / strip not clear of moving traffic / moving vehicle "));
                if(!t5Standing)t3Place(5.85f,-33.f,8.f);
                padPosition={0,t11Y-32.f,0,0};
                tickTo(t5Hold,t5Clock+250);
                expect(t5Hold.laneHold && t5Hold.hasShoulder && driveOrders==t5Drives+1 && parkingOrders==t5Steers);
                if(!t5Standing){
                    // Past: the same point, now with the park to it.
                    t3Place(5.85f,20.f,8.f);padPosition={0,t11Y-28.f,0,0};trafficSpeed=9.f;
                    tickTo(t5Hold,t5Clock+750);
                    expect(t5Hold.parking && t5Hold.finalApproach && alignOrders==t5Aligns+1 && parkingOrders==t5Steers && driveOrders==t5Drives+1 &&
                           t5Hold.stopRejects==0 && std::abs(t5Hold.curb.y-t11Y)<.01f);
                }else{
                    // Still there when the park is due: 3 s more in the lane (R18), refused without any steering toward it,
                    // then a point beyond.
                    padPosition={0,t11Y-20.f,0,0};trafficSpeed=8.f;
                    tickTo(t5Hold,t5Clock+1500);
                    expect(t5Hold.yieldSince && t5Hold.hasShoulder && !t5Hold.parking && !t5Hold.stopRejects);
                    trafficSpeed=1.5f;
                    tickTo(t5Hold,t5Hold.yieldSince+3000);
                    expect(!t5Hold.parking && !t5Hold.stopRejects && !t5Hold.failedSpots && t5Hold.nearRefused({5.85f,t11Y,0,0}) && parkingOrders==t5Steers && alignOrders==t5Aligns &&
                           stopLogged("Pull-over / stop rejected / roadside strip entry occupied / standing vehicle "));
                    tickTo(t5Hold,t5Hold.lastReal+500);
                    expect(t5Hold.hasShoulder && t5Hold.curb.y>t11Y+6.f);
                }
                t5Hold.end();
            }
            nearbyList=nearby9;queuedAt=queued9;t3Pace=0.f;
            for(int t5Case=0;t5Case<3;++t5Case){
                // R10: lights on, then the first scripted search, for a moving driver with the request itself (R18). A low
                // kerb 1.5 m past the lane (not the lane-line answer) and a level verge are taken at once, not
                // after 6 s. A verge falling 13 cm a metre is still refused.
                if(t5Case==0)t2World(true,4.2f,4.5f,6.f);else t2World(false,0.f,4.5f,20.f);
                sideStreet(t11Y);
                t4Fall=t5Case==2?.13f:0.f;signalLights=fieldDriving=true;
                TrafficStop t5First;
                T9Trace trace{"t5First",&t5First};
                const auto t5Drives=driveOrders,t5Steers=parkingOrders;
                t11Start(t5First);
                expect(!t5First.observeUntil && t5First.hasShoulder==(t5Case!=2) && driveOrders==t5Drives+1 && parkingOrders==t5Steers);
                if(t5Case==2)for(int i=1;i<=8;++i){
                    padPosition.y+=3.f;tickTo(t5First,t5First.requestedAt+i*250);
                    expect(!t5First.hasShoulder && !t5First.haltIssued);
                }
                if(t5First.hasShoulder){
                    // R11: on the open verge 4 m further in than the least placement (5.65 m).
                    expect(t5First.onStrip && std::abs(t5First.curb.x-(t5Case==0?6.10f:9.65f))<.01f && t5First.curb.y<padPosition.y+50.f);
                    t2Park(t5First,t5Case==0?5.85f:9.65f,t5First.curb.y);
                    expect(stopLogged("Pull-over / stopped at roadside / ") && stopLogged(" m since request, +2500 ms"));
                }
                t5First.end();t4Fall=0.f;signalLights=fieldDriving=false;junctionFrom=junctionTo=0.f;
            }
            for(const bool t5Far:{false,true}){
                // R10: no usable point, and a refusal every 2 s. Each one used to add 30 s. R18: the search ends 90 s
                // after the request or after 600 m: never braked, never announced. A refusal before any steering
                // is not the driver's failure.
                t2World(false,0.f,1.f,1.2f);
                TrafficStop t5None;
                T9Trace trace{"t5None",&t5None};
                t11Start(t5None);
                const auto t5Clock=t5None.lastProgress;
                trafficSpeed=t5Far?12.f:4.f;
                const ULONGLONG t5Last=t5Far?200:360;
                for(ULONGLONG i=1;i<t5Last;++i){
                    padPosition.y+=trafficSpeed*.25f;
                    officerPosition=padPosition;officerPosition.y-=20.f; // following
                    tickTo(t5None,t5Clock+i*250);
                    expect(t5None.driver==civilian && !t5None.hasShoulder && !t5None.haltIssued && t5None.deadline==t5Clock+90000);
                    if(i%8==0)t5None.rejectStop("R10 replay",padPosition,t5Clock+i*250);
                }
                expect(t5None.stopRejects==0 && t5None.failedSpots==0);
                padPosition.y+=trafficSpeed*.25f;
                tickTo(t5None,t5Clock+t5Last*250);
                expect(!t5None.driver.valid() && !t5None.parked && !parkingBrake && !takeUnitEvent() && t5None.timedOut.car==car &&
                       stopLogged(t5Far?"Pull-over / timed out / +50000 ms / 0 restarts / ":"Pull-over / timed out / +90000 ms / 0 restarts / ") &&
                       stopLogged("Pull-over / search spent / 0 failed spots / 600 m driven")==t5Far);
                officerPosition={};
            }
            for(int t5Case=0;t5Case<3;++t5Case){
                // R18: a place has 22 s from its choice, which 12 s of search no longer cut. 0: never arrives, so that
                // place is dropped and the driver looks on. 1: refused at 16 s, another place with 22 s of its
                // own. 2: braked at 20.5 s, the stop is not cut off while it comes to rest.
                t2World(true,4.2f,4.5f,7.6f);
                TrafficStop t5Settle;
                T9Trace trace{"t5Settle",&t5Settle};
                t11Start(t5Settle);
                const auto t5Clock=t5Settle.lastProgress;
                auto t5Creep=[&](ULONGLONG until){ // on at 1.6 m/s
                    trafficSpeed=1.6f;
                    while(t5Settle.lastReal<t5Clock+until){
                        padPosition.y+=.4f;tickTo(t5Settle,(std::max)(t5Clock,t5Settle.lastReal)+250);
                    }
                };
                t5Creep(12000);
                expect(t5Settle.driver==civilian && t5Settle.hasShoulder && t5Settle.finalApproach && t5Settle.deadline==t5Clock+22000);
                if(t5Case==2){
                    t5Creep(20250);
                    padPosition={5.85f,t11Y-1.f,0,0};trafficSpeed=.3f;
                    tickTo(t5Settle,t5Clock+20500);
                    expect(t5Settle.haltIssued && parkingBrake && t5Settle.deadline==t5Clock+26500); // R19: 6 s to come to rest
                    trafficSpeed=0.f;
                    for(ULONGLONG i=1;i<=5;++i)tickTo(t5Settle,t5Clock+20500+i*250);
                    expect(t5Settle.parked && takeUnitEvent()==UnitEvent::TrafficStop && !takeUnitEvent());
                    t5Settle.end();
                    continue;
                }
                t5Creep(t5Case==1?16000:21750);
                expect(t5Settle.stopRejects==0 && std::abs(t5Settle.curb.y-t11Y)<.01f);
                if(t5Case==1)t5Settle.rejectStop("R10 replay",padPosition,t5Clock+16000);
                t5Creep(t5Case==1?16250:22000);
                expect(t5Settle.driver==civilian && t5Settle.stopRejects==1 && !t5Settle.haltIssued && !parkingBrake && !takeUnitEvent() &&
                       stopLogged(t5Case==1?"Pull-over / stop rejected / R10 replay":"Pull-over / stop rejected / this place took too long"));
                t5Creep(t5Case==1?17000:22750);
                expect(t5Settle.hasShoulder && t5Settle.curb.y>t11Y+6.f && t5Settle.placeSince>=t5Clock+(t5Case==1?16000:22000) &&
                       t5Settle.deadline==t5Settle.placeSince+22000);
                t5Settle.end();
            }
            puts("Pull-over R10 follow-up: lane held while the way in is blocked, low kerb and level verge on the first scripted search, 90 s and 600 m search and 22 s place bounds passed.");
            for(const bool t4Rear:{false,true}){
                // R10 long stop: a 2.4 m wide body, 4.3 degrees off, its centre 1.75 m from the kerb and all
                // of it off the lane, was refused and sent on. Graph to 4.0 m, kerb at 7.5 m. Control:
                // the same place with the actual rear left corner on the lane is still refused.
                t2World(true,6.f,4.f,7.5f);t12Wide=true;
                TrafficStop t4Wide;
                T9Trace trace{t4Rear?"t4Wide rear":"t4Wide",&t4Wide};
                t9Start(t4Wide);
                expect(t4Wide.hasShoulder && t4Wide.onStrip && std::abs(t4Wide.curb.x-6.05f)<.01f && std::abs(t4Wide.curb.y-31.f)<.01f);
                if(!t4Rear){
                    t2Park(t4Wide,5.7f,31.f,.075f);
                }else{
                    const auto t4Clock=steerIn(t4Wide)+250;
                    worldRoadEdge=4.2f;testHeading=-.16f;
                    padPosition={5.7f,30.f,0,0};trafficSpeed=.3f;
                    tickTo(t4Wide,t4Clock);
                    expect(!t4Wide.haltIssued && t4Wide.crept &&
                           stopLogged("Pull-over / final park / body in the lane / left rear corner on the road, body 2.4 x 6.6 m"));
                    tickTo(t4Wide,t4Clock+5250);
                    expect(!t4Wide.haltIssued && !t4Wide.hasShoulder && !takeUnitEvent() && stopLogged("Pull-over / stop rejected / body in the lane"));
                }
                t4Wide.end();t12Wide=false;testHeading=0;
            }
            for(const float t4Slope:{0.f,.13f}){
                // R10: a level verge with nothing beyond it was never used and the car drove on. Now it is, from the
                // first search, measured over the body and way in. Not with 13 cm of fall a metre.
                t2World(false,0.f,4.5f,20.f);t4Fall=t4Slope;
                TrafficStop t4Verge;
                T9Trace trace{"t4Verge",&t4Verge};
                t9Start(t4Verge);
                expect(t4Verge.hasShoulder==(t4Slope==0.f) && stopLogged("roadside strip not kerbed")==(t4Slope!=0.f));
                if(!t4Verge.hasShoulder){
                    const auto t4Clock=t4Verge.lastProgress;
                    trafficSpeed=5.f;
                    tickTo(t4Verge,t4Clock+6500);
                    expect(!t4Verge.hasShoulder && !t4Verge.haltIssued);
                }else{
                    // R21: 1 m further in than 5.65 m, no junction being near.
                    expect(t4Verge.onStrip && std::abs(t4Verge.curb.x-6.65f)<.01f && std::abs(t4Verge.curb.y-31.f)<.01f &&
                           stopLogged("Pull-over / stop point / open level margin beyond the graph edge / right "));
                    t2Park(t4Verge,6.65f,31.f);
                }
                t4Verge.end();t4Fall=0.f;
            }
            for(const float t4Kerb:{6.f,4.9f}){
                // R10: astride a 15 cm kerb 1.5 m past the lane, wholly off the lane, also after a refused stop.
                // A kerb at the lane edge would put the whole car on the pavement: not used.
                t2World(true,4.2f,4.5f,t4Kerb);
                TrafficStop t4Astride;
                T9Trace trace{"t4Astride",&t4Astride};
                t9Start(t4Astride);
                expect(t4Astride.hasShoulder && t4Astride.onStrip==(t4Kerb==6.f) && (!t4Astride.onStrip || std::abs(t4Astride.curb.x-6.10f)<.01f));
                trafficSpeed=5.f;
                const auto t4Clock=t4Astride.lastProgress+1000;
                t4Astride.rejectStop("R10 replay",padPosition,t4Clock);
                tickTo(t4Astride,t4Clock+250);
                expect(t4Astride.hasShoulder && t4Astride.onStrip==(t4Kerb==6.f));
                if(t4Astride.onStrip){
                    expect(std::abs(t4Astride.curb.x-6.10f)<.01f);
                    t2Park(t4Astride,5.85f,t4Astride.curb.y);
                }
                t4Astride.end();
            }
            {
                // The same kerb 1.25 m past the graph edge with level pavement behind it: astride too, never all of it on the
                // pavement. R21's metre further out had taken the left wheels over it as well.
                t2World(true,4.2f,4.5f,5.5f);
                TrafficStop t4Pavement;
                T9Trace trace{"t4Pavement",&t4Pavement};
                t11Start(t4Pavement);
                expect(t4Pavement.hasShoulder && t4Pavement.onStrip && std::abs(t4Pavement.curb.x-6.15f)<.01f && t4Pavement.curb.x-1.f<t9Kerb);
                t4Pavement.end();
            }
            // ---- R11: false roadside successes seen in R10 ----
            // The graph ends 1.25 m right of the car, inside its lane; the paving runs on level. The least
            // placement past the graph edge (read at 1.0 m) is 2.4 m right, in the next lane. Turn lanes come before a
            // junction (R21), so there is one within 64 m.
            auto r11Search=[&](TrafficStop& s11){
                sideStreet(49.f);fleetSamples.clear();
                t9Start(s11);
                expect(!s11.haltIssued && !s11.parked);
            };
            {
                // Gray Coquette: it stopped at that least placement, both left corners off the graph, and
                // was announced in a marked turn lane. Now 4 m further in, and it parks there.
                t2World(false,0.f,1.25f,20.f);
                TrafficStop r11Apron;
                T9Trace trace{"r11Apron",&r11Apron};
                r11Search(r11Apron);
                expect(r11Apron.hasShoulder && r11Apron.onStrip && std::abs(r11Apron.curb.x-6.4f)<.01f &&
                       r11Apron.curb.y>padPosition.y+2.4f*6.4f && r11Apron.curb.y<padPosition.y+30.f &&
                       stopLogged("Pull-over / stop point / open level margin beyond the graph edge / right 6.4 m"));
                // Measured again where it stands: kept, then dropped once its own ground has a step.
                expect(!r11Apron.stripProblem(car,r11Apron.curb,Vehicle{}));
                t9Kerb=7.f;t9Rise=.2f;
                expect(r11Apron.stripProblem(car,r11Apron.curb,Vehicle{})==TrafficStop::stripStep);
                t9Kerb=20.f;t9Rise=.15f;
                // A car moving in the lane to be crossed counts; one passing on the left does not.
                nearbyList={0,0,2,0,0,car.a,car.b,queuedCar.a,queuedCar.b};t3Pace=5.f;
                queuedAt={3.4f,padPosition.y,0,0};
                expect(r11Apron.crossingTraffic(car,r11Apron.curb,0.f,5.f,Vehicle{}));
                queuedAt={-3.f,padPosition.y,0,0};
                expect(!r11Apron.crossingTraffic(car,r11Apron.curb,0.f,5.f,Vehicle{}));
                nearbyList=nearby9;queuedAt=queued9;t3Pace=0.f;
                t2Park(r11Apron,6.4f,r11Apron.curb.y);
                r11Apron.end();
            }
            for(const Vector3 r11Person:{Vector3{7.f,32.46f,0,0},Vector3{1.4f,23.46f,0,0}}){
                // Blocked apron: someone on the deeper place, or on the way across to it. The next station,
                // at the same depth. Never the least placement beside them.
                t2World(false,0.f,1.25f,20.f);t12PedOn=true;t12PedAt=r11Person;
                TrafficStop r11Ped;
                T9Trace trace{"r11Ped",&r11Ped};
                r11Search(r11Ped);
                expect(r11Ped.hasShoulder && r11Ped.onStrip && std::abs(r11Ped.curb.x-6.4f)<.01f && r11Ped.curb.y>36.f &&
                       stopLogged("Pull-over / roadside rejected / roadside strip entry occupied / pedestrian "));
                r11Ped.end();t12PedOn=false;
            }
            {
                // A wall beside part of the car's length is no road edge: on to where the apron is open.
                t2World(false,0.f,1.25f,20.f);r11Wall=4.4f;r11WallFrom=30.f;r11WallTo=40.f;
                TrafficStop r11Part;
                T9Trace trace{"r11Part",&r11Part};
                r11Search(r11Part);
                expect(r11Part.hasShoulder && r11Part.onStrip && std::abs(r11Part.curb.x-6.4f)<.01f && r11Part.curb.y>42.6f &&
                       stopLogged("Pull-over / roadside rejected / open ground of uneven depth / "));
                r11Part.end();
                // Kept: the same wall along the whole road bounds a narrow shoulder. The car stands
                // between the graph edge and the wall, 0.5 m clear of it, and parks.
                t2World(false,0.f,1.25f,20.f);r11WallFrom=-1e9f;r11WallTo=1e9f;
                TrafficStop r11Walled;
                T9Trace walledTrace{"r11Walled",&r11Walled};
                r11Search(r11Walled);
                expect(r11Walled.hasShoulder && r11Walled.onStrip && std::abs(r11Walled.curb.x-2.9f)<.01f);
                t2Park(r11Walled,2.9f,r11Walled.curb.y);
                r11Walled.end();r11Wall=1e9f;junctionFrom=junctionTo=0.f;
            }
            {
                // Kept: a kerbed shoulder in the later search too, at the same place as in t1Walk.
                t2World(false,0.f,3.75f,6.5f);
                TrafficStop r11Kerbed;
                T9Trace trace{"r11Kerbed",&r11Kerbed};
                t9Start(r11Kerbed);
                trafficSpeed=5.f;
                const auto r11Clock=r11Kerbed.lastProgress+1000;
                r11Kerbed.rejectStop("R11 replay",padPosition,r11Clock);
                tickTo(r11Kerbed,r11Clock+250);
                expect(r11Kerbed.hasShoulder && r11Kerbed.onStrip && std::abs(r11Kerbed.curb.x-4.9f)<.01f);
                t2Park(r11Kerbed,4.9f,r11Kerbed.curb.y);
                r11Kerbed.end();
            }
            for(const bool r11Open:{true,false}){
                // Black Raiden: an answer at the lane line, not a strip, announced with the left corners
                // on the road. R12: not chosen in the first place, for the arrival's own reason: the open margin
                // is, or nothing where the ground falls away (13 cm a metre). Were it held, refused at the
                // arrival, never braked, and not taken again.
                t2World(true,4.2f,4.5f,20.f);t4Fall=r11Open?0.f:.13f;
                TrafficStop r11Lane;
                T9Trace trace{r11Open?"r11Lane open":"r11Lane falling",&r11Lane};
                t11Start(r11Lane);
                expect(r11Lane.hasShoulder==r11Open && (!r11Open || std::abs(r11Lane.curb.x-6.65f)<.01f) && !r11Lane.haltIssued);
                const char* r12Why=TrafficStop::standProblem(car,{4.2f,t11Y,0,0},false,0.f);
                expect(r12Why && std::string(r12Why)=="body in the lane");
                r11Lane.curb={4.2f,t11Y,0,0};r11Lane.onStrip=r11Lane.snug=false;r11Lane.selectedSpot={};r11Lane.hasShoulder=true;r11Lane.approachCurb(civilian,car);
                padPosition={4.2f,t11Y-1.f,0,0};trafficSpeed=.3f;fleetSamples.clear();
                const auto r11Clock=r11Lane.lastProgress+1000;
                tickTo(r11Lane,r11Clock);
                expect(!r11Lane.haltIssued && !r11Lane.crept && !parkingBrake && r11Lane.nearRefused({4.2f,t11Y,0,0}) &&
                       !(r11Lane.hasShoulder && r11Lane.curb.x<5.f) &&
                       stopLogged("Pull-over / stop rejected / body in the lane / level ground to the right, no measured kerb"));
                padPosition={0,t11Y,0,0};trafficSpeed=5.f;
                tickTo(r11Lane,r11Clock+500);
                expect(r11Lane.hasShoulder==r11Open && !r11Lane.haltIssued && !r11Lane.parked && !takeUnitEvent());
                if(r11Open)expect(r11Lane.onStrip && std::abs(r11Lane.curb.x-6.65f)<.01f);
                else{
                    // R18: with no valid place the stop ends 90 s after the request, never braked.
                    const auto r11End=r11Lane.requestedAt+90000;
                    tickTo(r11Lane,r11End-250);
                    expect(r11Lane.driver==civilian && !r11Lane.hasShoulder && !r11Lane.haltIssued && !parkingBrake);
                    tickTo(r11Lane,r11End);
                    expect(!r11Lane.driver.valid() && r11Lane.timedOut.car==car && !parkingBrake && !takeUnitEvent());
                }
                r11Lane.end();t4Fall=0.f;
            }
            // ---- R12: points and approaches seen failing in R11 ----
            struct R12Slope{float fall,grade,edge,kerb,x;};
            for(const R12Slope slope:{R12Slope{.015f,0.f,6.f,6.5f,5.2f},R12Slope{.015f,0.f,6.f,6.f,4.70f},R12Slope{0.f,.04f,6.f,6.5f,5.2f}}){
                // The margin walk held the height of the lane centre. With 1.5% of crossfall it ended at the
                // graph edge, 0.5 m short of the kerb; with the kerb at that edge it went on over it, up
                // on the pavement. With 4% of grade along the road the margin was refused as a step.
                t2World(false,0.f,slope.edge,slope.kerb);r12Fall=slope.fall;r12Grade=slope.grade;
                TrafficStop r12Margin;
                T9Trace trace{"r12Margin",&r12Margin};
                t9Start(r12Margin);
                expect(r12Margin.hasShoulder && !r12Margin.onStrip && std::abs(r12Margin.curb.x-slope.x)<.01f && std::abs(r12Margin.curb.y-31.f)<.01f);
                t2Park(r12Margin,slope.x,31.f);
                r12Margin.end();r12Fall=r12Grade=0.f;
            }
            {
                // Lowline: 2% of crossfall ended the walk at the graph edge (4.25 m) and 2.95 m right was
                // chosen, in the lane, with level ground beyond. Now the open margin.
                t2World(false,0.f,4.5f,20.f);r12Fall=.02f;
                TrafficStop r12Open;
                T9Trace trace{"r12Open",&r12Open};
                t9Start(r12Open);
                expect(r12Open.hasShoulder && r12Open.onStrip && std::abs(r12Open.curb.x-6.65f)<.01f && !r12Open.haltIssued);
                t2Park(r12Open,6.65f,r12Open.curb.y);
                r12Open.end();r12Fall=0.f;
            }
            {
                // GV3: a strip beside a parked row, with road 2.6 m right of its rear end that only the
                // arrival looked for. The next place along the row, and it parks there.
                t2World(false,0.f,4.5f,20.f);r12BayFrom=25.5f;r12BayTo=27.5f;
                nearbyList={0,0,2,0,0,car.a,car.b,queuedCar.a,queuedCar.b};queuedAt={10.f,34.f,0,0};
                TrafficStop r12Row;
                T9Trace trace{"r12Row",&r12Row};
                t9Start(r12Row);
                expect(r12Row.hasShoulder && r12Row.onStrip && std::abs(r12Row.curb.x-6.15f)<.01f && std::abs(r12Row.curb.y-37.f)<.01f &&
                       stopLogged("Pull-over / roadside rejected / traffic lane to the right / no edge, road 2.6 m right at -4.5 m"));
                // The choice does not replace the arrival check: a road opening there later still refuses.
                expect(!r12Row.arrivalProblem({5.65f,36.f,0,0}));
                r12BayFrom=31.f;r12BayTo=32.f;
                expect(r12Row.arrivalProblem({5.65f,36.f,0,0})!=nullptr);
                r12BayFrom=1e9f;r12BayTo=-1e9f;
                t2Park(r12Row,5.65f,37.f);
                r12Row.end();nearbyList=nearby9;queuedAt=queued9;
            }
            struct R12World{bool answers;float line,edge,kerb;};
            for(const R12World world:{R12World{true,6.f,4.5f,7.f},R12World{true,4.2f,4.5f,7.6f},R12World{true,4.2f,4.5f,5.5f},
                                      R12World{true,4.2f,6.f,7.3f},R12World{true,4.2f,4.5f,10.5f},R12World{true,4.2f,4.5f,20.f},
                                      R12World{false,0.f,4.5f,20.f},R12World{false,0.f,3.75f,6.5f},R12World{false,0.f,6.f,6.5f},
                                      R12World{false,0.f,1.25f,20.f}}){
                // Every way a point is chosen: a car standing on it, or 1 m short, passes the arrival check.
                t2World(world.answers,world.line,world.edge,world.kerb);
                TrafficStop r12Every;
                T9Trace trace{"r12Every",&r12Every};
                t9Start(r12Every);
                if(!r12Every.hasShoulder){
                    trafficSpeed=5.f;
                    tickTo(r12Every,r12Every.requestedAt+3000);
                }
                expect(r12Every.hasShoulder);
                const auto goal=r12Every.curb;
                expect(!r12Every.arrivalProblem(goal) && !r12Every.arrivalProblem({goal.x,goal.y-1.f,goal.z,0}));
                r12Every.end();
            }
            {
                // GV3 on a bend: 8.9 m right in the car's own frame, 14.4 m a second later. Measured across
                // the chord of the lane instead: further right on a left bend, nearer on a right one.
                t2World(false,0.f,1.f,1.2f);padPosition={0,15.f,0,0};
                const Vector3 point{8.95f,57.3f,0,0};
                expect(TrafficStop::mergeOk(TrafficStop::mergeLocal(car,point))); // no bend
                r12Nodes=true;r12Turn=.117f;
                const auto left=TrafficStop::mergeLocal(car,point);
                expect(std::abs(left.x-11.41f)<.02f && !TrafficStop::mergeOk(left));
                // R19: the lane's chord counts only where the road graph follows it, here 2.5 m to the right.
                r12Turn=-.117f;worldRoadEdge=4.f;
                expect(std::abs(TrafficStop::mergeLocal(car,point).x-6.46f)<.02f);
                // A car yawed in a straight lane: the road's frame, not its nose.
                worldRoadEdge=1.f;
                r12Turn=0.f;testHeading=-.15f;
                const auto yawed=TrafficStop::mergeLocal(car,{3.f,35.f,0,0});
                expect(std::abs(yawed.x-3.f)<.01f && std::abs(yawed.y-20.f)<.01f);
                testHeading=0.f;r12Turn=.2f;
                const auto lane=TrafficStop::laneAhead(car,40.f);
                expect(std::abs(lane.x+3.99f)<.05f && std::abs(lane.y-54.73f)<.1f);
                r12Nodes=false;r12Turn=0.f;
            }
            for(const bool r12Left:{true,false}){
                // The same at the second look, 28 m out, where up to 12.5 m right is still steered at (R13). On a left
                // bend a point 11.3 m right of the nose was, 12.9 m from the lane; on a right bend one 14 m right
                // of it and 12.3 m from the lane was dropped.
                t2World(false,0.f,1.f,1.2f);
                TrafficStop r12Bend;
                T9Trace trace{r12Left?"r12Bend left":"r12Bend right",&r12Bend};
                t11Start(r12Bend);
                expect(!r12Bend.hasShoulder);
                r12Nodes=true;r12Turn=r12Left?.117f:-.117f;
                if(!r12Left)worldRoadEdge=4.f; // the graph bends along
                r12Bend.curb={r12Left?11.3f:14.f,43.f,0,0};r12Bend.hasShoulder=true;
                tickTo(r12Bend,r12Bend.requestedAt+250);tickTo(r12Bend,r12Bend.requestedAt+1000); // signalled for 0.5 s first
                expect(r12Bend.hasShoulder!=r12Left && r12Bend.finalApproach!=r12Left && r12Bend.nearRefused({11.3f,43.f,0,0})==r12Left &&
                       stopLogged("Pull-over / target lost / merge 12.9 m right in 27.3 m, no new point")==r12Left);
                r12Bend.end();r12Nodes=false;r12Turn=0.f;
            }
            {
                // Schafter: 9.65 m to merge before a side street, so the park is due 37.5 m out. It was still too fast there and the
                // point was lost. Braking at 2.8 m/s2 behind the plan it parks with 3 m ahead per metre right.
                t2World(true,4.2f,4.5f,20.f);padPosition={0,15.f,0,0};trafficSpeed=17.f;
                TrafficStop r12Pace;
                T9Trace trace{"r12Pace",&r12Pace};
                sideStreet(89.2f);
                r12Pace.start(player,4,[]{return false;});
                auto r12Clock=r12Pace.requestedAt+3000;
                tickTo(r12Pace,r12Clock);
                expect(r12Pace.hasShoulder && r12Pace.onStrip && std::abs(r12Pace.curb.x-9.65f)<.01f && !r12Pace.finalApproach);
                for(int i=0;i<60 && !r12Pace.parking;++i){
                    padPosition.y+=trafficSpeed*.25f;
                    trafficSpeed=(std::max)(r12Pace.cruise,trafficSpeed-.7f);
                    r12Clock+=250;
                    tickTo(r12Pace,r12Clock);
                }
                expect(r12Pace.parking && r12Pace.stopRejects==0 && trafficSpeed<10.f && !r12Pace.haltIssued &&
                       r12Pace.curb.y-padPosition.y>=28.95f && stopLogged("Pull-over / park issued / ") && !stopLogged("park due / too fast"));
                r12Pace.end();junctionFrom=junctionTo=0.f;
            }
            {
                // Each order in the log: the drive, a park due but held at 12 m/s, the park at 9 m/s. Then
                // the officer goes off duty: no brake, no announcement, nothing left held.
                t2World(true,4.2f,4.5f,5.5f,.2f);
                TrafficStop r12Orders;
                T9Trace trace{"r12Orders",&r12Orders};
                t11Start(r12Orders);
                const auto r12Clock=r12Orders.requestedAt+1000;const auto r12Aligns=alignOrders;
                // R19: the park is due 2 m before the line chosen for it leaves the lane.
                const float r12Due=(std::max)(12.f,r12Orders.plannedRun+2.f);char r12Fast[96],r12Park[96];
                sprintf_s(r12Fast,"Pull-over / park due / too fast at 12.0 m/s, due at %.1f m",r12Due);
                sprintf_s(r12Park,"Pull-over / park issued / 9.0 m/s, due at %.1f m",r12Due);
                padPosition={0,t11Y-r12Due-1.5f,0,0};fleetSamples.clear();
                tickTo(r12Orders,r12Clock);
                expect(r12Orders.finalApproach && !r12Orders.parking && stopLogged("Pull-over / way in clear, park next / ") && stopLogged(" / task drive"));
                padPosition.y=t11Y-r12Due+1.f;
                tickTo(r12Orders,r12Clock+500);
                expect(!r12Orders.parking && alignOrders==r12Aligns && stopLogged(r12Fast));
                padPosition.y=t11Y-r12Due+3.f;trafficSpeed=9.f;
                tickTo(r12Orders,r12Clock+750);
                expect(r12Orders.parking && alignOrders==r12Aligns+1 && stopLogged(r12Park) && stopLogged(" / task park"));
                r12Orders.update(player,false,4,r12Clock+1000);
                expect(!r12Orders.driver.valid() && !r12Orders.hasShoulder && !r12Orders.parking && !parkingBrake && !takeUnitEvent());
            }
            puts("Pull-over R12: every choice passes the arrival check, lane-line and parked-row points refused before the drive, crossfall and grade walked, merges measured along bends, wide merge parked in time, orders logged passed.");
            puts("Pull-over R11: graph ending inside a lane, open, blocked and part-walled aprons, walled and kerbed shoulders kept, lane-line stop refused at arrival and not chosen again passed.");
            puts("Pull-over R10: merge room kept while yielding, early slow-down, steep and unchecked corrective parks held, wide body at the kerb, open verge and low kerb passed.");
            puts("Pull-over 0.8 Test 2: moving bike-lane rider yielded to before the merge, passing and following traffic ignored, blocked point replaced, busy strip bounded.");
        }
        puts("Pull-over 0.8 Test 2: empty pullout, wide kerbed bike lane and left bend chosen over the lane line, early halt, short and angled stops corrected, ambient yield beside open room moved on passed.");
        hasCurb=true;
        vh::runtime.call=callBefore9;
        roadSideLine=0.f;worldRoadEdge=0.f;padPosition={0,15.f,0,0};trafficSpeed=0.f;testHeading=0;
        puts("Pull-over Test9: parallel stop on the strip beside the lane, 13 and 16 degrees refused without a kerb, body on the lane refused, kerb-interrupted strip refused without a slide, occupied answer skipped.");
    }
    while(!result().empty()){}
    signalLights=lightsBefore;fieldDriving=fieldBefore;hasCurb=curbBefore;desired.duty=dutyOnStop;
    padPosition=padBefore;officerPosition=officerBefore;trafficSpeed=speedBefore;
    puts("Pull-over: wide junction, bridge-style fallback 8 m short, passed point, in-lane final park, junction yield, curb success and Test #2 short-arrival, driveway, three-lane and occupied-curb replays passed.");
}
