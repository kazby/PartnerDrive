// Exercise the loaded ASI and the actual two-cell handle/native packing.
Other& trafficCar(U index,float ahead,float side=0.f,float vx=1.f,float vy=0.f) {
    CHECK(index<32);
    auto& o=w.region.cars[index];
    o=Other{};
    // All cars share the first cell, all drivers share another one.
    o.car={0xa111,1000u+index}; o.driver={0xb222,2000u+index};
    o.at={w.at.x+ahead,w.at.y-side,w.at.z};
    o.heading={vx,vy,0};
    w.region.nearby[index]=o.car;
    w.region.count=std::max(w.region.count,index+1);
    return o;
}
// Compare unchanged callback inputs across versions. Counts are deterministic;
// mock durations are not measurements of the renderer or the real game's heap.
void trafficLoad(bool baseline) {
    for (int scene=0;scene<3;++scene) {
        startFast();
        w.actual=16;
        for (U i=0;i<32;++i)
            trafficCar(i,12.f+float(i),scene==0?0.f:scene==1?18.f:i<4?0.f:18.f);
        const int flow=w.flowCalls, initial=w.calls;
        int peak=0, peakFirst=0, orders=0, returns=0;
        for (int i=0;i<400;++i) {
            const int n=w.calls, moved=w.region.moves, back=w.region.returns;
            tick();
            peak=std::max(peak,w.calls-n);
            if (i<10) peakFirst=std::max(peakFirst,w.calls-n);
            orders=std::max(orders,w.region.moves-moved);
            returns=std::max(returns,w.region.returns-back);
        }
        const int count=scene==0?32:scene==1?0:4;
        std::printf("PERF scene=%d scans=%d flow=%d native=%d peakNew=%d peakAll=%d maxOrders=%d maxReturns=%d moves=%d returns=%d\n",
            scene,w.region.scans,w.flowCalls-flow,w.calls-initial,peakFirst,peak,orders,returns,w.region.moves,w.region.returns);
        CHECK(flow==1 && w.region.scans>=43 && w.region.scans<=45);
        CHECK(w.state==3 && w.n==2 && w.region.moves==count*2 && w.region.returns==count*(baseline?1:2));
        if (!baseline) {
            CHECK(w.flowCalls==flow && orders<=8 && returns<=8 && peakFirst<260 && peak<260);
            if (scene==1) CHECK(peak<160);
        }
        w.brake=.9f; tick();
        CHECK(w.taskKind==548 && w.region.returns==w.region.moves);
    }
    pass("20 s each of dense, off-path and mixed traffic, measuring workload on the loaded ASI");
}
void trafficTiming() {
    for (int fps : {10,15,24,30,45,60,90,120,144,240,0}) {
        auto step=[fps](int i) {
            constexpr double pattern[]={.011,.016,.019,.085,.043,.007,.055,.010,.103};
            onTick(nullptr,fps ? 1.0/fps : pattern[i%9]);
        };
        startFast(); w.actual=16;
        for (U i=0;i<32;++i) trafficCar(i,10.f+float(i));
        int first=-1,last=-1,peak=0,peakReturn=0;
        const int n=fps>0?fps*4:105;
        for(int i=0;i<n;++i){
            const int moves=w.region.moves;
            step(i);
            const int issued=w.region.moves-moves;
            if(issued>peak) peak=issued;
            if(w.region.moves && first==-1) first=i;
            if(w.region.moves==32 && last==-1) last=i;
        }
        CHECK(w.flowCalls==1 && peak==8 && first>=0 && last-first==3 && w.region.moves==32);
        CHECK(w.region.returns==0 && w.n==2 && w.state==3);
        w.at.x+=90;
        int firstReturn=-1,lastReturn=-1;
        for(int i=0;i<n;++i){
            const int returned=w.region.returns;
            step(i);
            peakReturn=std::max(peakReturn,w.region.returns-returned);
            if(w.region.returns && firstReturn==-1) firstReturn=i;
            if(w.region.returns==32 && lastReturn==-1) lastReturn=i;
        }
        CHECK(firstReturn>=0 && lastReturn-firstReturn==3 && peakReturn==8 && w.region.returns==32);
        CHECK(w.flowCalls==1 && w.state==3 && w.region.moves==32);
        for(int late=0;late<3;++late) {
            startFast(); w.actual=16;
            for (U i=0;i<32;++i) trafficCar(i,10.f+float(i));
            for(int i=0;i<n && !w.region.moves;++i) step(i);
            for(int i=0;i<late;++i) step(i);
            const int count=8*(1+late);
            CHECK(w.region.moves==count && w.flowCalls==1);
            w.brake=.75f;
            step(0);
            CHECK(w.taskKind==548 && w.region.returns==count && w.region.moves==count);
            w.brake=0;
            for(int i=0;i<n;++i) step(i);
            CHECK(w.taskKind==548 && w.region.returns==count && w.region.moves==count && w.flowCalls==1);
        }
        char message[128]{};
        if (fps) std::snprintf(message,sizeof message,"%d fps input, 32 vehicles in four batches and same-tick L2",fps);
        else std::snprintf(message,sizeof message,"variable frame input, 32 vehicles in four batches and same-tick L2");
        pass(message);
    }
}

void checkMovingGoal() {
    auto launch=[](int dir=1) {
        startFast(); w.actual=80.f/3.6f;
        auto& o=trafficCar(0,22,dir==1?0.f:-3.f);
        o.speed=w.actual;
        for (int f=0;f<10 && !o.moves;++f) tick();
        CHECK(o.moves==1 && !o.returns && !o.halts && bits(o.desired)==bits(w.actual));
    };
    for (int dir:{1,-1}) {
        launch(dir);
        auto& o=w.region.cars[0];
        const float y=o.at.y;
        const float lead=o.target.x-o.at.x;
        CHECK(lead>35.f && lead<36.f);
        // Stay 22 m back for the shift. Then gain 3 m per check, driving
        // alongside, exactly 8 m ahead and finally more than 8 m ahead.
        for (int i=1;i<=15;++i) {
            o.at.x+=10; w.at.x+=i<=4?10.f:13.f;
            if (i>4) w.actual=13.f/.45f;
            const float side=std::min(2.5f,.45f*float(i));
            o.at.y=y-side*float(dir);
            o.heading={1.f,i<6?-.1f*float(dir):0.f,0};
            tick(9);
            CHECK(bits(o.desired)==bits(o.speed) && !o.halts && w.flowCalls==1);
            if (i<15) {
                CHECK(!o.returns && o.moves==1+i);
                CHECK(std::abs((o.target.x-o.at.x)-lead)<.001f);
                CHECK(std::abs(o.target.y-(y-2.5f*float(dir)))<.001f);
            }
        }
        CHECK(o.returns==1 && bits(o.wanderSpeed)==bits(o.speed) && o.moves==15);
        tick(100);
        CHECK(o.moves==15 && o.returns==1 && !w.slows && !w.hints);
        pass(dir>0?"right shift at 80 km/h holds until the player is more than eight metres ahead":
                   "left shift at 80 km/h holds until the player is more than eight metres ahead");
    }
    // The holding phase must be bounded even if the player never passes.
    launch();
    {
        auto& o=w.region.cars[0];
        const float y=o.at.y;
        for (int i=1;i<=23;++i) {
            o.at.x+=10; w.at.x+=10;
            // Fluctuating around 1.7 m should not cancel a successful shift.
            o.at.y=y-(i%2?1.85f:1.6f);
            tick(9);
            CHECK(o.returns==(i==23?1:0) && !o.halts);
            CHECK(std::abs(o.target.y-(y-2.5f))<.001f && o.desired==o.speed);
        }
        CHECK(o.moves==23 && o.wanderSpeed==o.speed);
        tick(40); CHECK(o.moves==23 && o.returns==1);
    }
    pass("parallel hold tolerates steering jitter and ends once after ten seconds including the shift");
    for (int event=0;event<10;++event) {
        launch();
        auto& o=w.region.cars[0];
        o.at.x+=10; w.at.x+=32; o.at.y-=2.5f; tick(9);
        CHECK(o.at.x==w.at.x && o.moves==2 && !o.returns);
        o.at.x+=10; w.at.x+=10;
        if (event==0) w.brake=.8f;
        if (event==1) items.at("智驾自动让行")(nullptr,0);
        if (event==2) o.heading={0,1,0};
        if (event==3) w.forward={.8f,.6f,0};
        if (event==4) o.speed=3.f;
        if (event==5) { o.at.x-=10; w.at.x-=10; o.speed=1.f; }
        if (event==6) o.at.y-=2.f;
        if (event==7) o.driverType=7;
        if (event==8) o.driver.b+=333;
        if (event==9) o.offseat=true;
        tick(event==0?1:9);
        CHECK(o.moves==2 && !o.halts && o.returns==(event<7?1:0));
        if (event==0) CHECK(w.taskKind==548);
        if (event<7) CHECK(bits(o.wanderSpeed)==bits(80.f/3.6f));
        tick(20);
        CHECK(o.moves==2 && o.returns==(event<7?1:0));
    }
    pass("even when side by side, steering, braking, takeover and ownership changes end the hold");
    for (int issue=0;issue<7;++issue) {
        launch();
        auto& o=w.region.cars[0]; o.at.x+=10; w.at.x+=10;
        if (issue==0) o.heading={.4f,.9f,0};
        if (issue==1) o.at.y+=2.f;
        if (issue==2) o.at.z+=9.f;
        if (issue==3) o.speed=3.f;
        if (issue==4) { o.at.x-=10; o.speed=0; }
        if (issue==5) o.at.x+=23.f;
        if (issue==6) w.forward={0,1,0};
        tick(9);
        CHECK(o.returns==1 && o.moves==1 && !o.halts && w.state==3 && w.flowCalls==1);
    }
    pass("a turn, reverse drift, new elevation, braking, stopped car, stale target or player turn ends the shift");
    for (int changed=0;changed<6;++changed) {
        launch();
        auto& o=w.region.cars[0]; o.at.x+=10; w.at.x+=10;
        if (changed==0) o.driver.b+=333;
        if (changed==1) o.driverType=7;
        if (changed==2) o.humanPlayer=true;
        if (changed==3) o.offseat=true;
        if (changed==4) o.model=key;
        if (changed==5) o.vacant=true;
        tick(13); hit(3);
        CHECK(o.moves==1 && !o.returns && !o.halts);
    }
    pass("moving targets cannot follow a replacement driver, vehicle, player, mission or vacant seat");
    startFast(); w.actual=16.f;
    for (U i=0;i<32;++i) trafficCar(i,10.f+float(i)).speed=16.f;
    tick(8);
    CHECK(w.region.moves==32);
    int peak=0, peakCalls=0;
    for(int i=0;i<32;++i) {
        w.at.x+=.8f;
        for(auto& o:w.region.cars) o.at.x+=.8f;
        const auto n=w.calls, moves=w.region.moves;
        tick();
        peak=std::max(peak,w.region.moves-moves);
        peakCalls=std::max(peakCalls,w.calls-n);
        CHECK(!w.region.returns && !w.region.halts && w.flowCalls==1);
    }
    for (auto& o:w.region.cars) {
        CHECK(o.moves>=3 && o.desired==16.f && o.target.x>o.at.x+9.f);
        CHECK(std::abs(o.target.y-(o.at.y-2.5f))<.001f);
    }
    std::printf("ROLLING peakOrders=%d peakNative=%d total=%d\n",peak,peakCalls,w.region.moves);
    CHECK(peak==8 && peakCalls<270);
    w.brake=.8f; tick();
    CHECK(w.taskKind==548 && w.region.returns==32);
    pass("32 moving cars share a bounded refresh budget and release on the L2 frame");
    startFast(); w.actual=16.f;
    for (U i=0;i<32;++i) trafficCar(i,10.f+float(i)).speed=16.f;
    tick(8);
    CHECK(w.region.moves==32);
    peak=0; peakCalls=0;
    for (int i=1;i<=125;++i) {
        w.at.x+=.8f;
        for(auto& o:w.region.cars) {
            o.at.x+=.8f;
            o.at.y=w.at.y-std::min(2.5f,float(i)*.08f);
        }
        const int n=w.calls, orders=w.region.moves;
        tick();
        peak=std::max(peak,w.region.moves-orders);
        peakCalls=std::max(peakCalls,w.calls-n);
        CHECK(!w.region.returns && !w.region.halts && w.flowCalls==1);
    }
    for (const auto& o:w.region.cars) {
        CHECK(o.moves>=10 && o.desired==16.f && o.target.x>o.at.x+9.f);
        CHECK(std::abs(o.target.y-o.at.y)<.001f);
    }
    std::printf("PARALLEL peakOrders=%d peakNative=%d total=%d\n",peak,peakCalls,w.region.moves);
    CHECK(peak==8 && peakCalls<270);
    w.at.x+=60;
    for (int i=0;i<14;++i) {
        const int prior=w.region.returns;
        tick();
        CHECK(w.region.returns-prior<=8);
    }
    CHECK(w.region.returns==32 && w.flowCalls==1 && w.state==3);
    pass("32 shifted cars keep moving past the old duration and rejoin in batches after the pass");
    launch();
    auto& other=trafficCar(1,25,2,-1); other.speed=20.f;
    tick(9); CHECK(other.moves==1 && other.desired==6.f);
    other.at.x-=8.f;
    tick(9); CHECK(other.moves==1 && !other.returns && !other.halts);
    pass("oncoming cars retain the original fixed goal and reduced pace");
}
// Prescribed positions let both binaries see exactly the same overtake.
// This tests the timing of native requests, not the game's physical response.
void passingTrajectories(bool old) {
    KeroseneAddonInfoV1 about{}; CHECK(info(&about)==KEROSENE_OK);
    if (old) CHECK(!strcmp(about.version,"1.3.0-yield.4"));
    int cases=0,early=0;
    float minAt=999.f,maxAt=-999.f,minTime=999.f,maxTime=-999.f;
    for(int fps:{10,24,30,60,120,144,240,0})
    for(int kmh:{20,40,80,120,180})
    for(int dir:{-1,1})
    for(auto axis:{Vector3{1,0,0},Vector3{0,1,0},Vector3{.8f,.6f,0},Vector3{-1,0,0}}) {
        startFast(); const float v=kmh/3.6f; w.actual=v;
        auto& o=trafficCar(0,22);
        const auto b=w.at; w.forward=axis; o.heading=axis; o.speed=v;
        const float base=dir<0?-3.f:0.f;
        auto place=[&](float a,float d){return Vector3{b.x+a*axis.x+d*axis.y,b.y+a*axis.y-d*axis.x,b.z};};
        o.at=place(22.f,base);
        for(int n=0;n<12&&!o.moves;++n)tick();
        CHECK(o.moves==1&&!o.returns);
        double t=0;
        float gap=0;
        for(int n=0;t<8.1&&!o.returns;++n){
            constexpr double pattern[]={.011,.016,.019,.085,.043,.007,.055,.010,.103};
            const double dt=fps?1./fps:pattern[n%9]; t+=dt;
            const float time=float(t);
            const float closing=std::max(time-1.8f,0.f)*(3.f/.45f);
            w.actual=v+(time>=1.8f?3.f/.45f:0.f);
            w.at=place(v*time+closing,0.f);
            o.at=place(22.f+v*time,base+float(dir)*std::min(2.5f,time));
            onTick(nullptr,dt);
            gap=(w.at.x-o.at.x)*axis.x+(w.at.y-o.at.y)*axis.y;
            CHECK(w.flowCalls==1 && !o.halts && w.n==2 && w.state==3);
            CHECK(bits(o.desired)==bits(v));
            const float side=(o.target.x-b.x)*axis.y-(o.target.y-b.y)*axis.x;
            CHECK(std::abs(side-base-float(dir)*2.5f)<.001f);
        }
        CHECK(o.returns==1 && bits(o.wanderSpeed)==bits(v));
        ++cases;
        if (gap<7.999f) ++early;
        minAt=std::min(gap,minAt);maxAt=std::max(gap,maxAt);
        minTime=std::min(float(t),minTime);maxTime=std::max(float(t),maxTime);
        if(fps==30&&kmh==80&&axis.x==1&&dir==1)
            std::printf("Example %s 80 km/h, 30fps, release at t=%.3f playerLead=%.3f orders=%d\n",about.version,t,gap,o.moves);
    }
    std::printf("Matrix %s tests=%d early=%d playerLead=[%.3f,%.3f] releaseTime=[%.3f,%.3f]\n",
                about.version,cases,early,minAt,maxAt,minTime,maxTime);
    CHECK(cases==320 && early==(old?cases:0));
    CHECK(old ? maxAt< -20.f : maxAt<=12.f);
    pass(old?"yield.4 reproduces early rejoin on 320 trajectories":
             "320 trajectories with both sides, five speeds, four headings and eight frame patterns");
}
void checkYield() {
    auto sameFloat=[](float a,float b){return std::abs(a-b)<.001f;};
    auto moving=[](){startFast(); w.actual=16.f;};
    auto offered=[&](){
        moving(); trafficCar(0,20); tick(8);
        CHECK(w.region.moves==1 && !w.region.returns && !w.region.halts);
    };
    solo(); w.actual=16; trafficCar(0,25); tick(50);
    CHECK(!w.region.scans && !w.region.moves && !w.n);
    w.taskKind=548; trigger=.8f; hit(1); tick(15); CHECK(!w.region.scans && !w.n);
    trigger=0; tick(4); CHECK(!w.region.scans);
    tick(10); CHECK(w.region.moves==1 && w.state==3);
    pass("traffic is silent until throttle handoff and verified 482");
    CHECK(w.flowCalls==1);
    solo(); w.taskKind=548; trigger=.7f; hit(1); tick(12); CHECK(!w.flowCalls);
    w.brake=.6f; tick(6); CHECK(!w.flowCalls && !w.n);
    solo(); w.taskKind=548; trigger=.7f; hit(1); tick(5); w.busy=true; trigger=0; tick(15);
    CHECK(w.flowCalls==1 && !w.n);
    solo(); w.taskKind=548; trigger=.7f; w.free=false; w.active=false; w.routes[0].valid=true;
    hit(1); tick(10); CHECK(!w.flowCalls && !w.n);
    trigger=0; tick(20); CHECK(w.flowCalls==1 && w.n==2 && w.destination.x==w.routes[0].goal.x);
    pass("throttle preview avoids duplicate story lookups and validates actual handoff, including mission GPS");
    auto batch=[&] {
        moving();
        for (U i=0;i<32;++i) trafficCar(i,12.f+float(i));
        for (int i=0;i<10 && !w.region.moves;++i) tick();
        CHECK(w.region.moves==8 && w.region.scans==1);
    };
    batch(); w.brake=.9f; tick();
    CHECK(w.taskKind==548 && w.region.moves==8 && w.region.returns==8);
    w.brake=0; tick(20); CHECK(w.region.moves==8 && w.region.returns==8);
    batch(); items.at("智驾自动让行")(nullptr,0); tick(14);
    CHECK(w.region.moves==8 && w.region.returns==8 && w.state==3);
    batch(); menuState=KEROSENE_STATE_MENU_OPEN; tick(10);
    CHECK(w.region.moves==8 && w.region.returns==8);
    batch(); w.wp.x+=200; tick(); CHECK(w.region.moves==8 && w.region.returns==8 && w.n==4);
    batch(); w.mission=12; tick(5); CHECK(w.region.moves==8 && w.region.returns==8);
    batch(); w.state=0; w.taskKind=548; tick(5); CHECK(w.region.moves==8 && w.region.returns==8);
    pass("L2, menu, disabling yield, reroute, loss of 482 and scripted vehicle clear queued work");
    batch();
    auto& lanes=w.region.cars;
    lanes[8].missing=true; lanes[9].driverType=7; lanes[10].humanPlayer=true; lanes[11].at.z+=12;
    lanes[12].vacant=true; lanes[13].at.y+=15; lanes[14].driver=w.me; lanes[15].model=302;
    tick(3);
    CHECK(w.region.moves==24 && w.region.scans==1 && w.flowCalls==1);
    for (U i=8;i<16;++i) CHECK(!lanes[i].moves);
    pass("later batches validate current positions, populations, model, seat and driver from scratch");
    batch(); w.region.count=0; tick(3);
    CHECK(w.region.moves==32 && w.region.reads==2 && w.region.scans==1);
    tick(14); CHECK(w.flowCalls==1);
    pass("a script heap result is copied before any later native and is never re-read across frames");
    batch(); tick(4); w.at.x+=80;
    for (int i=0;i<12 && !w.region.returns;++i) tick();
    CHECK(w.region.returns==8 && w.region.moves==32);
    tick(); CHECK(w.region.returns==16);
    w.brake=.8f; tick(); CHECK(w.taskKind==548 && w.region.returns==32 && w.flowCalls==1);
    tick(20); CHECK(w.region.returns==32 && w.region.moves==32);
    pass("passed queues resume in batches but takeover releases the remainder on the same frame");
    moving();
    auto& middle=trafficCar(0,20);
    auto& left=trafficCar(1,32,-3);
    auto& right=trafficCar(2,43,3);
    auto& opposite=trafficCar(3,29,3,-1);
    auto& through=trafficCar(4,28,8,0,1);
    trafficCar(5,55); trafficCar(6,-10); trafficCar(7,17,9);
    w.region.nearby[8]=w.car; w.region.nearby[9]=middle.car; w.region.count=10;
    tick(8);
    CHECK(w.region.moves==4 && !w.region.halts && w.region.scans==1 && w.region.reads==2);
    CHECK(middle.moves==1 && sameFloat(middle.target.x,middle.at.x+24) && sameFloat(middle.target.y,middle.at.y-2.5f));
    CHECK(sameFloat(left.target.y,left.at.y+2.5f) && sameFloat(right.target.y,right.at.y-2.5f));
    CHECK(sameFloat(opposite.target.x,opposite.at.x-24) && sameFloat(opposite.target.y,opposite.at.y+2.5f));
    CHECK(middle.desired==middle.speed && left.desired==left.speed && right.desired==right.speed);
    CHECK(sameFloat(opposite.desired,4.5f) && !through.halts);
    CHECK(w.n==2 && !w.slows && !w.hints && w.state==3 && w.style==0x44180014);
    pass("a queue yields together, keeps side, oncoming traffic keeps its right, crossing defaults off");
    const auto initial=w.region.scans; tick(40);
    CHECK(w.region.moves==4 && !w.region.returns && w.region.scans-initial<=5 && w.region.scans-initial>=4);
    w.at.x+=29; tick(12);
    CHECK(middle.returns==1 && sameFloat(middle.wanderSpeed,15.f) && !left.returns);
    CHECK(w.region.moves==5 && w.region.cars[5].moves==1);
    w.brake=.7f; tick(); CHECK(w.region.returns==5 && w.taskKind==548);
    const auto done=w.region.scans; tick(60); CHECK(done==w.region.scans && w.region.returns==5);
    pass("no repeated steering orders, passed car resumes and L2 releases the rest immediately");
    solo(); w.taskKind=548; w.actual=10;
    auto& slow=trafficCar(0,18); slow.speed=2.5f;
    auto& fast=trafficCar(1,24); fast.speed=32;
    action("普通出发"); tick(20);
    CHECK(w.state==2 && w.n==1 && slow.moves && fast.moves);
    CHECK(sameFloat(slow.target.x,slow.at.x+15) && slow.desired==slow.speed && fast.desired==fast.speed &&
          sameFloat(fast.target.x,fast.at.x+51.2f));
    chord(KEROSENE_PAD_RB); w.firing=true; tick(12);
    CHECK(!w.region.returns && w.n==1 && w.state==2);
    hit(2); tick(24); CHECK(w.state==3 && w.region.moves==2 && !w.region.returns);
    hit(3); CHECK(w.region.returns==2 && slow.wanderSpeed==slow.speed && fast.wanderSpeed==fast.speed);
    pass("normal mode, creeping and fast drivers, R1 shooting and mode switch preserve active yield");
    moving();
    auto& stopped=trafficCar(0,14); stopped.speed=0.f;
    auto& stoppedBehind=trafficCar(1,23); stoppedBehind.speed=-0.f;
    tick(35); CHECK(w.region.scans>=3 && !w.region.moves && !w.region.halts && !w.region.returns);
    stopped.speed=1.125f; tick(10);
    CHECK(stopped.moves==1 && stopped.desired==1.125f && !stoppedBehind.moves && !w.region.halts);
    stopped.speed=.125f;
    w.at.x+=24; tick(10);
    CHECK(stopped.returns==1 && stopped.wanderSpeed==1.125f && !stoppedBehind.returns && w.flowCalls==1);
    pass("stopped traffic is left alone until it rolls and rejoins at the speed sampled on dispatch");
    moving();
    auto& opposingSlow=trafficCar(0,18,2,-1); opposingSlow.speed=2.f;
    auto& opposingFast=trafficCar(1,21,2,-1); opposingFast.speed=25.f;
    auto& crossing=trafficCar(2,22,12,0,1); crossing.speed=1.f;
    auto& forward=trafficCar(3,19); forward.speed=80.f/3.6f;
    items.at("横向来车让行")(nullptr,1); tick(10);
    CHECK(opposingSlow.desired==3.f && sameFloat(opposingFast.desired,7.5f));
    CHECK(crossing.halts==1 && crossing.holdTime==8000 && !crossing.moves && w.region.halts==1);
    CHECK(forward.desired==forward.speed && !forward.halts);
    hit(3);
    CHECK(opposingSlow.wanderSpeed==10.f && opposingFast.wanderSpeed==25.f && crossing.wanderSpeed==10.f);
    CHECK(forward.wanderSpeed==forward.speed && w.region.returns==4);
    pass("oncoming floors, 30 percent pace and optional crossing stop are isolated from same-direction pace");
    for (bool normal:{true,false}) {
        solo(); w.taskKind=548; w.actual=20.f;
        constexpr float speeds[]={.1f,1.f,3.33f,5.99f,6.f,6.01f,9.99f,10.f,
            10.01f,40.f/3.6f,60.f/3.6f,80.f/3.6f,100.f/3.6f,120.f/3.6f,50.f,72.f};
        for (U i=0;i<32;++i) trafficCar(i,10.f+float(i),i%2?3.f:-3.f).speed=speeds[i%16];
        if (normal) action("普通出发"); else hit(1);
        tick(20);
        CHECK(w.region.moves==32 && !w.region.halts && w.n==(normal?1:2) && w.flowCalls==1);
        for (auto& npc:w.region.cars) {
            CHECK(npc.moves==1 && bits(npc.desired)==bits(npc.speed));
            CHECK(sameFloat(std::abs(npc.target.y-npc.at.y),2.5f));
            npc.speed=.5f;
        }
        tick(18);
        CHECK(w.region.moves==32 && !w.region.halts && !w.region.returns && w.flowCalls==1);
        w.brake=.8f; tick();
        CHECK(w.taskKind==548 && w.region.returns==32 && !w.hints && !w.slows);
        for (const auto& npc:w.region.cars)
            CHECK(npc.returns==1 && bits(npc.wanderSpeed)==bits(npc.desired));
        pass(normal?"normal: 32 cars preserve individual approach speed, unchanged offset and immediate L2":
                    "hurry: 32 cars preserve individual approach speed, unchanged offset and immediate L2");
    }
    moving(); w.actual=3;
    trafficCar(0,25); trafficCar(1,25.1f); trafficCar(2,0,-7); trafficCar(3,20,-7.1f);
    tick(9); CHECK(w.region.moves==2);
    w.actual=40; trafficCar(4,55); trafficCar(5,55.1f); tick(12);
    CHECK(w.region.cars[1].moves && w.region.cars[4].moves && !w.region.cars[5].moves);
    w.actual=1.99f; tick(8); CHECK(w.region.returns==4);
    pass("original 25 to 55 metre range, 7 metre side corridor and 2 m/s movement threshold");
    moving();
    auto& side=trafficCar(0,25,11,0,1);
    auto& away=trafficCar(1,25,11,0,-1);
    auto& inside=trafficCar(2,25,2,0,1);
    auto& distant=trafficCar(3,25,40.1f,0,1);
    items.at("横向来车让行")(nullptr,1); tick(8);
    CHECK(side.halts==1 && side.holdTime==8000 && !away.halts && !inside.halts && !distant.halts);
    w.at.x+=29; tick(12); CHECK(side.returns==1 && w.region.returns==1);
    pass("opt-in crossing stops only approaching vehicles outside the junction and releases after passing");
    moving(); trafficCar(0,22,15,0,1);
    items.at("横向来车让行")(nullptr,1); tick(8);
    items.at("横向来车让行")(nullptr,0); tick(25);
    CHECK(w.region.halts==1 && w.region.returns==1);
    pass("turning off crossing releases a pending stop");
    offered(); items.at("智驾自动让行")(nullptr,0);
    const int scans=w.region.scans;
    CHECK(w.region.returns==1 && w.state==3);
    tick(50); CHECK(w.region.scans==scans && w.n==2);
    items.at("智驾自动让行")(nullptr,1); tick(9); CHECK(w.region.moves==2);
    pass("yield switch releases traffic without interrupting the original drive");
    offered(); w.region.count=0; tick(215);
    CHECK(w.region.moves==1 && w.region.returns==1);
    pass("a vanished nearby list cannot strand an active driver beyond its timeout");
    offered(); auto& kept=w.region.cars[0];
    w.at.x+=32; tick(10); CHECK(kept.returns==1);
    w.at.x-=32; kept.at.y=w.at.y+3; tick(56); CHECK(kept.moves==1);
    tick(38); CHECK(kept.moves==2 && sameFloat(kept.target.y,kept.at.y-2.5f));
    pass("four second cooldown and fifteen second side memory prevent left-right oscillation");
    offered(); w.actual=0; tick(5);
    CHECK(w.region.returns==1);
    w.region.cars[0].at.y+=3.f;
    for(int jolt=0;jolt<3;++jolt) { w.actual=3; tick(6); w.actual=1.9f; tick(6); }
    CHECK(w.region.moves==1 && w.region.returns==1);
    w.actual=16; tick(60);
    CHECK(w.region.moves==2 && sameFloat(w.region.cars[0].target.y,w.region.cars[0].at.y-2.5f));
    pass("stop and go retains the cooldown and the previous side on the same drive");
    moving();
    auto& running=trafficCar(0,23);
    auto& brake=trafficCar(1,17,14,0,1);
    items.at("横向来车让行")(nullptr,1); tick(9);
    CHECK(running.moves==1 && brake.halts==1);
    items.at("横向来车让行")(nullptr,0);
    CHECK(brake.returns==1 && !running.returns);
    hit(3); CHECK(running.returns==1 && brake.returns==1);
    pass("disabling cross traffic does not reset an ongoing same-direction request");
    moving(); w.forward={0,1,0};
    auto& rotated=trafficCar(0,0,-18,0,1); tick(8);
    CHECK(rotated.moves && sameFloat(rotated.target.x,rotated.at.x+2.5f) &&
          sameFloat(rotated.target.y,rotated.at.y+24.f) && sameFloat(rotated.target.z,rotated.at.z));
    pass("turning ninety degrees rotates the target with the NPC");
    moving();
    for (U i=0;i<24;++i) trafficCar(i,18.f+float(i));
    auto& cars=w.region.cars;
    cars[0].driverType=7; cars[1].carType=7; cars[2].driverType=8; cars[3].carType=8;
    cars[4].vacant=true; cars[5].offseat=true; cars[6].humanPlayer=true; cars[7].driver=w.me;
    cars[8].carType=3; cars[9].driverType=3; cars[10].carType=0; cars[11].dead=true;
    cars[12].missing=true; cars[13].differentSeat=true; cars[14].wrongKind=true;
    cars[15].model=302; cars[16].model=304; cars[17].model=305;
    cars[18].at.z+=7; cars[19].at.x=std::numeric_limits<float>::quiet_NaN();
    cars[20].heading={}; cars[21].speed=std::numeric_limits<float>::infinity();
    cars[22].driverType=5; cars[22].carType=5; cars[23].model=301;
    tick(8);
    CHECK(w.region.moves==2 && cars[22].moves && cars[23].moves && !w.region.halts);
    pass("protect story, delivery, patrol, occupants, the player, non-road and stacked roads, including driver races");
    for (int k=0;k<6;++k) {
        moving(); trafficCar(0,25);
        if (k==0) w.region.badList=true;
        if (k==1) w.region.count=33;
        if (k==2) w.region.stride=8;
        if (k==3) w.region.noAddress=true;
        if (k==4) w.region.unreadable=true;
        if (k==5) { w.region.capacity=1; w.region.count=2; }
        tick(20); CHECK(w.region.scans && !w.region.moves && !w.region.halts && w.n==2 && w.state==3);
    }
    pass("unreadable, invalid, over-capacity and malformed array headers cannot issue tasks");
    moving();
    for (U i=0;i<32;++i) trafficCar(i,12.f+float(i));
    tick(8); CHECK(w.region.moves==32 && w.region.reads==2);
    w.region.count=0; tick(45); CHECK(w.region.returns==0);
    onOff(nullptr,nullptr); CHECK(w.region.returns==32);
    pass("copy all 32 entries, including the second half, and release once on effects-off");
    for (int k=0;k<7;++k) {
        offered(); auto& o=w.region.cars[0];
        if (k==0) o.driver.b+=456;
        if (k==1) o.model=key;
        if (k==2) o.missing=true;
        if (k==3) o.carType=7;
        if (k==4) o.offseat=true;
        if (k==5) o.driverType=8;
        if (k==6) o.humanPlayer=true;
        hit(3); tick(12); CHECK(!w.region.returns && w.state==0);
    }
    pass("release rechecks both handle cells, vehicle, driver, seat, ownership and population");
    offered(); w.wp.x+=200; tick(5); CHECK(w.region.returns==1 && w.n==4);
    tick(15); CHECK(w.region.moves==2);
    w.active=false; tick(9); CHECK(w.region.returns==2);
    pass("a changed map pin clears old requests and cancelled GPS cannot keep issuing new ones");
    offered(); w.at=w.wp; tick(8); CHECK(w.region.returns==1);
    pass("arrival releases traffic before parking");
    offered(); w.state=0; w.taskKind=548; tick(11); CHECK(w.region.returns==1);
    pass("loss of the player task suppresses traffic even during a recovery delay");
    offered(); trigger=.8f; tick(); CHECK(w.region.returns==1 && w.taskKind==548);
    offered(); w.stickX=.8f; tick(); CHECK(w.region.returns==1 && w.taskKind==548);
    offered(); hit(1); CHECK(w.region.returns==1 && w.taskKind==548);
    offered(); shutdownAddon(); CHECK(w.region.returns==1 && w.taskKind==548);
    pass("R2, steering, toggle and plugin unload release outstanding drivers");
    moving(); trafficCar(0,20); w.region.dismountDuringScan=true;
    tick(10); CHECK(!w.region.moves);
    pass("loss of the driver seat between scan and dispatch cancels NPC requests");
    solo(); w.category=9; w.model=302; w.taskKind=550; w.actual=12;
    trafficCar(0,20); hit(1); tick(30); CHECK(w.taskKind==0x0018021f && !w.region.scans);
    solo(); w.category=1; w.model=8000; w.taskKind=551; w.actual=12;
    trafficCar(0,20); hit(1); tick(30); CHECK(!w.region.scans);
    pass("water and aircraft do not direct road traffic");
    solo(); w.category=7; w.model=301; w.taskKind=549; w.actual=10;
    trafficCar(0,20); hit(1); tick(16); CHECK(w.region.moves==1);
    solo(); w.category=8; w.model=304; w.taskKind=549; w.actual=4;
    trafficCar(0,20); hit(1); tick(16); CHECK(w.region.moves==1);
    pass("road motorcycles and bicycles can also use the automatic trigger");
    solo(); w.taskKind=548; w.free=false; w.active=false; w.routes[0].valid=true;
    w.actual=16; trafficCar(0,22); trafficCar(1,24).driverType=7;
    hit(1); tick(20); CHECK(w.region.moves==1 && w.state==3 && w.destination.x==w.routes[0].goal.x);
    pass("mission GPS permits ambient yield while protecting the mission driver");
    for (auto missing:{id::TASK_VEHICLE_DRIVE_WANDER,id::TASK_VEHICLE_DRIVE_STRAIGHT_TO_POINT,
                       id::GET_PED_NEARBY_VEHICLES,id::GET_ENTITY_POPULATION_TYPE,id::TASK_VEHICLE_TEMP_ACTION}) {
        solo(); shutdownAddon(); w.unavailable=missing;
        actions.clear(); items.clear(); keys.clear(); pageCount=shortcutRows=shortcutLinks=savedCount=0;
        CHECK(init(&host)==0);
        const bool hasYield=missing==id::TASK_VEHICLE_TEMP_ACTION;
        CHECK(items.contains("智驾自动让行")==hasYield && !items.contains("横向来车让行"));
        w.taskKind=548; w.actual=14; trafficCar(0,20); hit(1); tick(20);
        CHECK(w.state==3 && w.region.moves==int(hasYield));
    }
    pass("missing optional natives disable only the relevant feature, never the 482 task");
}
