#pragma once
// Regression scenarios use the loaded DLL and mock SDK. Commands are checked
// at the ABI boundary, including both cells of the pilot and vehicle.
void testVessel(int cls=9,bool story=false) {
    solo(); w.model=302; w.category=cls; w.taskKind=550; w.actual=9.f;
    if (story) {
        w.free=w.active=false; w.routes[0].valid=true;
        w.count=2; w.me=w.driver=l;
    }
    hit(1); tick(18);
    CHECK((w.taskKind&2047)==543 && w.n==2 && w.engines==1);
}
void checkHandoff() {
    for (int input=0;input<6;++input) {
        testVessel(9+input%3,true);
        if (input==0) w.brake=.9f;
        if (input==1) trigger=.8f;
        if (input==2) w.stickX=-.8f;
        if (input==3) pressed='W';
        if (input==4) hit(1);
        if (input==5) action("结束驾驶");
        tick();
        CHECK(w.n==3 && w.written[2].id==id::CLEAR_PED_TASKS && w.pilotClears==1 && !w.hullClears);
        CHECK(w.taskKind==550 && !w.slows);
        w.stickX=trigger=w.brake=0; pressed=0; tick(75);
        CHECK(w.n==3 && status().find("待命")!=std::string::npos && note.find("已恢复手动操船")!=std::string::npos);
    }
    pass("boat 9-11, mission GPS, two passengers, controller/keyboard/toggle/menu stop releases pilot and stays manual");

    testVessel(); w.leaveBoatEmpty=true; w.brake=.6f; tick(9);
    CHECK(!w.taskKind && w.pilotClears==1 && status()=="正在交还驾驶权" && !w.slows);
    CHECK(note.find("已恢复")==std::string::npos && note.find("已解除")==std::string::npos);
    w.brake=0; tick(30);
    CHECK(w.taskKind==550 && w.pilotClears==2 && !w.hullClears && !w.slows);
    CHECK(note.find("已恢复手动操船")!=std::string::npos);
    pass("empty boat slot after takeover never signals success, one delayed seated reset resolves it");

    testVessel(); w.holdPilot=w.leaveBoatEmpty=true; hit(3); tick(8);
    CHECK(w.pilotClears==1 && !w.hullClears && (w.taskKind&2047)==543);
    tick(11); CHECK(w.hullClears==1 && w.pilotClears==1 && !w.taskKind);
    tick(26); CHECK(w.n==5 && w.taskKind==550 && w.pilotClears==2 && !w.slows);
    CHECK(w.written[3].id==id::CLEAR_VEHICLE && w.written[4].id==id::CLEAR_PED_TASKS);
    pass("pilot exit delayed, owned hull fallback followed by an empty slot and real steering task");

    testVessel(); w.keepBoatEmpty=true; hit(3); tick(60);
    CHECK(note.find("未确认手动操船")!=std::string::npos && !w.taskKind && !w.slows);
    const int n=w.n; tick(140); CHECK(w.n==n && w.pilotClears==2);
    w.keepBoatEmpty=false; action("结束驾驶"); tick(28);
    CHECK(w.taskKind==550 && w.pilotClears==3 && status().find("待命")!=std::string::npos);
    pass("empty forever is a visible failure with bounded writes and explicit retry");

    testVessel(); w.keepBoatEmpty=true; hit(1); tick(48); w.keepBoatEmpty=false;
    chord(KEROSENE_PAD_RB|KEROSENE_PAD_DOWN); tick(38);
    CHECK(w.taskKind==550 && w.n==5 && w.pilotClears==3 && status().find("待命")!=std::string::npos);
    pass("controller toggle retries a timed-out helm release without starting another drive");

    testVessel(); w.leaveBoatEmpty=true; hit(3); tick(5); w.taskKind=550; tick(30);
    CHECK(w.pilotClears==1 && !w.hullClears && w.n==3 && status().find("待命")!=std::string::npos);
    pass("natural return to manual steering cancels pending fallback");

    for (int branch=0;branch<10;++branch) {
        testVessel(); w.holdPilot=true; hit(3); tick(3);
        if (branch==0) w.taskKind=462;
        if (branch==1) w.destination.y+=150;
        if (branch==2) w.driver=extra;
        if (branch==3) w.unseated=true;
        if (branch==4) w.me=l;
        if (branch==5) w.mission=4;
        if (branch==6) w.switching=true;
        if (branch==7) w.faded=true;
        if (branch==8) w.model=key;
        if (branch==9) w.speed=bits(22.f);
        tick(70); CHECK(w.pilotClears==1 && w.n==3 && !w.hullClears && !w.slows);
    }
    pass("no delayed clear after story takeover, new driver/boat, changed speed or destination");

    testVessel(); w.keepBoatEmpty=true; w.at=w.wp; tick(40);
    CHECK(!w.slows && !w.taskKind && w.pilotClears==2);
    w.taskKind=550; tick(60); CHECK(w.slows && !w.actual && note.find("停稳")!=std::string::npos);
    testVessel(); w.leaveBoatEmpty=true; w.at=w.wp; tick(7); w.brake=.7f; tick(40);
    CHECK(!w.slows && w.taskKind==550 && w.pilotClears==2);
    pass("boat arrival waits for steering before braking and gives priority to a new manual input");

    testVessel(); w.cutBoatPower=true; w.brake=.8f; tick(18);
    CHECK(w.taskKind==550 && w.engines==2 && w.engineOn && status().find("待命")!=std::string::npos);
    w.engineOn=false; tick(65); CHECK(w.engines==2 && !w.engineOn);
    pass("one powered-boat restart if release cut ignition, no action after handoff");

    testVessel(); w.cutBoatPower=w.refuseIgnition=true; hit(3); tick(60);
    CHECK(w.taskKind==550 && !w.engineOn && w.engines==2 && note.find("发动机仍未启动")!=std::string::npos);
    testVessel(); hit(3); tick(4); w.taskKind=0; tick(2);
    CHECK(status()=="正在交还驾驶权" && !w.slows);
    tick(26); CHECK(w.taskKind==550 && w.pilotClears==2 && note.find("已恢复手动操船")!=std::string::npos);
    pass("no false success for rejected boat ignition or for a transient manual task");

    testVessel(); w.taskKind=0; tick(200);
    CHECK(w.taskKind==550 && w.pilotClears==1 && !w.hullClears && w.n==3 && !w.slows);
    pass("a lost vessel task that stays empty exits through helm recovery");

    testVessel(); w.cutBoatPower=true; menuState=KEROSENE_STATE_CLEAN_MODE; tick(35);
    CHECK(w.taskKind==550 && w.pilotClears==1 && w.engines==1 && !w.engineOn);
    testVessel(); w.unseated=true; hit(1); tick(45); CHECK(w.n==2 && !w.pilotClears);
    testVessel(); w.taskKind=0; w.mission=5; hit(1); tick(45); CHECK(w.n==2 && !w.pilotClears);
    pass("clean mode disables any restart and dismount or a foreign AI mission prevents pilot reset");

    solo(); w.category=9; w.taskKind=550; w.model=302; w.unavailable=id::CLEAR_PED_TASKS;
    hit(1); tick(30); CHECK(w.taskKind==550 && !w.engines && !w.n);
    solo(); w.unavailable=id::CLEAR_PED_TASKS; w.taskKind=548; hit(1); tick(22); hit(3); tick(20);
    CHECK(w.taskKind==548 && !w.pilotClears && w.hullClears==1);
    pass("absent pilot release only disables boat dispatch, road release still uses the vehicle");
}

void checkIgnition() {
    for (int scenario=0;scenario<4;++scenario) {
        solo(); w.actual=scenario?14.f:0.f;
        const bool bike=scenario%2!=0;
        if (bike) { w.category=7; w.model=301; w.taskKind=549; } else w.taskKind=548;
        if (scenario>=2) { w.free=w.active=false; w.routes[0].valid=true; }
        if (scenario==3) { items.at("普通档时速")(nullptr,91); items.at("自定义巡航时速")(nullptr,1); }
        if (bike) action("普通出发"); else hit(1);
        tick(36);
        const int n=w.n; const U speed=w.speed,style=w.style;
        const auto dest=w.destination;
        CHECK(!w.engines && w.flowCalls==1);
        w.engineOn=false; tick(24);
        CHECK(w.engineOn && w.engines==1 && w.n==n && w.state==(bike?2u:3u));
        CHECK(w.speed==speed && w.style==style && w.destination.x==dest.x && w.destination.y==dest.y);
        tick(40); w.engineOn=false; tick(24);
        CHECK(w.engineOn && w.engines==2 && w.n==n && !w.slows && w.flowCalls==1);
    }
    pass("two independent stalls on car/motorcycle in both GPS modes preserve the route, style and custom speed");

    startFast(); const int reads=w.reads;
    tick(400); CHECK(w.engineReads>=24 && w.engineReads<=43 && w.engines==0 && w.n==2);
    CHECK(w.reads==reads && w.flowCalls==1);
    w.engineOn=false; w.relightDuringRead=true; tick(40); CHECK(w.engineOn && !w.engines);
    pass("standing at lights does not ignite or walk the task tree, transient low is ignored");

    startFast(); w.engineOn=false; w.refuseIgnition=true; tick(240);
    CHECK(!w.engineOn && w.engines>=3 && w.engines<=4 && w.flowCalls==1 && w.n==2);
    w.refuseIgnition=false; tick(180); CHECK(w.engineOn && w.engines<=5 && w.n==2);
    pass("ignored ignition backs off to a low rate without forcing speed, repairs or a new drive");

    for (int branch=0;branch<12;++branch) {
        startFast(); w.engineOn=false;
        const int prev=w.engineReads;
        for (int jx=0;jx<18 && w.engineReads==prev;++jx) tick();
        CHECK(w.engineReads==prev+1 && !w.engines);
        if (branch==0) w.brake=.6f;
        if (branch==1) trigger=.6f;
        if (branch==2) w.stickX=-.95f;
        if (branch==3) w.mission=2;
        if (branch==4) w.style=77;
        if (branch==5) w.driver=l;
        if (branch==6) w.taskKind=462;
        if (branch==7) w.faded=true;
        if (branch==8) w.me=extra;
        if (branch==9) w.unseated=true;
        if (branch==10) w.dismountDuringRead=true;
        if (branch==11) menuState=KEROSENE_STATE_CLEAN_MODE;
        tick(40); CHECK(!w.engines);
    }
    pass("manual takeover, replaced task, transition, dismount during probe and clean mode defeat ignition");

    startFast(); w.at=w.wp; w.engineOn=false; tick(40);
    CHECK(!w.engines && w.taskKind==548);
    startFast(); w.active=false; w.engineOn=false; tick(30);
    CHECK(!w.engines && w.taskKind==548);
    solo(); w.engineOn=false; trigger=.8f; hit(1); tick(60); CHECK(!w.n && !w.engineReads && !w.engines);
    pass("no restarting while parking, after route cancellation or before handoff");

    for (const auto missing:{id::START_ENGINE,id::ENGINE_RUNNING}) {
        solo(); w.unavailable=missing; w.engineOn=false; hit(1); tick(70);
        CHECK(w.n==2 && !w.engines && !w.engineReads);
    }
    for (int k:{8,10,12}) {
        solo(); w.category=k; w.model=k==8?304:k==10?303:305;
        w.taskKind=k==8?549:k==10?550:553; w.engineOn=false; hit(1); tick(75); hit(3); tick(25);
        CHECK(!w.engines && !w.engineReads && w.n>1);
    }
    pass("missing ignition capability is optional, no engine operations on bicycle, kayak or rail");

    testVessel(); w.engineOn=false; tick(24);
    CHECK(w.engines==2 && w.engineOn && w.n==2);
    startFast(); w.engineOn=false; w.taskKind=548; w.state=0; tick(70);
    CHECK(w.engineOn && w.engines==1 && w.n==4 && w.state==3);
    pass("powered boat mid-route stall and road stall concurrent with an actual lost task both recover");

    for (int fps:{15,24,30,60,90,144}) {
        for (int phase=0;phase<9;++phase) {
            startFast(); w.actual=12.f;
            for (int i=0;i<phase*fps/10;++i) onTick(nullptr,1./fps);
            w.requestMode=3; w.state=0; w.engineOn=false; w.restoreState=true;
            int frames=0;
            while (!w.engineOn && frames<fps*2) { onTick(nullptr,1./fps); ++frames; }
            CHECK(w.engineOn && w.engines==1 && w.n==2 && w.state==3 && frames*10<=fps*13);
            tick(25); CHECK(w.n==2 && w.flowCalls==1);
        }
    }
    pass("54 stall offsets at 15-144 FPS restore an intact request without redispatching a transient drive mode");

    startFast(); w.engineOn=false; tick(25); w.engineOn=false; w.brake=.6f; tick(60);
    CHECK(w.engines==1 && w.taskKind==548 && !w.engineOn);
    w.brake=0; hit(1); tick(28); CHECK(w.engineOn && w.engines==2 && w.state==3 && w.n==5);
    pass("user takeover stops retries and a fresh trip does not inherit the old cooldown");
}
