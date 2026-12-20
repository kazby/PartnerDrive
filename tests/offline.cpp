#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "mock.hpp"
#include "catalog_cases.hpp"
#include "kerosene_addon.h"
#include <cassert>
#include <cstddef>
#include <cstdio>
#include <cstring>
#include <string>
#include <map>
#include <vector>
#include <thread>
#include <limits>
#include <filesystem>

namespace {
using namespace mock;
World& w=*pd_test_world();
KeroseneApiV1 host{};
KeroseneAddonInfoFn info;
KeroseneAddonInitFn init;
KeroseneAddonShutdownFn shutdownAddon;
KeroTickFn onTick{};
KeroEventFn onOff{};
KeroTextFn onText{};
std::map<std::string,KeroActionFn> actions;
std::map<U,KeroHotkeyDescV1> keys;
std::string note;
std::map<std::string,KeroIntFn> items;
std::vector<std::string> messages;
U pressed{};
float trigger{};
int countTests{};
#define CHECK(x) do { if (!(x)) { std::fprintf(stderr,"FAIL line %d: %s. last notice: %s\n",__LINE__,#x,note.c_str()); \
   for(auto& msg:messages) std::fprintf(stderr,"%s\n",msg.c_str()); std::exit(2); } } while(0)
void pass(const char* label) {
    CHECK(!w.unexpected); ++countTests;
    std::printf("PASS %02d %s\n",countTests,label);
}
void configure() {
    host={}; host.size=sizeof host; host.abi_major=1; host.abi_minor=3;
    host.game_build=build; host.kerosene_minor=14; host.kerosene_version="0.14.0-alpha";
    host.menu_create=[](void*,const char*)->U{return 1;};
    host.add_action=[](void*,U,const char* title,const char*,KeroActionFn fn,void*)->U{actions[title]=fn;return 1;};
    host.add_toggle=[](void*,U,const char* title,const char*,int,KeroToggleFn fn,void*)->U{items[title]=fn;return 1;};
    host.add_int=[](void*,U,const char* title,const char*,int,int lo,int hi,int step,const char*,KeroIntFn fn,void*)->U{
        CHECK(lo==10 && hi==360 && step==1); items[title]=fn; return 1;
    };
    host.add_info=[](void*,U,const char*,const char*,KeroTextFn fn,void*)->U{onText=fn;return 1;};
    host.register_tick=[](void*,KeroTickFn cb,void*)->int{onTick=cb;return 0;};
    host.subscribe=[](void*,U kind,KeroEventFn cb,void*)->int{
        CHECK(kind==KEROSENE_EVENT_EFFECTS_OFF); onOff=cb; return 1;
    };
    host.log=[](void*,int,const char* msg){messages.emplace_back(msg);};
    host.notify=[](void*,const char* s){note=s;};
    host.get_state=[](void*)->U{return 0;};
    host.key_state=[](void*,U k)->U{return (k==pressed)?1u:0u;};
    host.pad_state=[](void*,KeroPadStateV1* out)->int{out->connected=1; out->buttons=w.pad; out->left_x=w.stickX; out->left_y=w.stickY; out->left_trigger=w.brake; out->right_trigger=trigger;return 0;};
    host.model_key=[](void*,const char* n)->Q{
        if (!strcmp(n,"bmx")) return 304;
        if (!strcmp(n,"freight")) return 305;
        return !strcmp(n,"emerus")?key:(!strcmp(n,"furia")?altKey:(!strcmp(n,"sanchez")?301:(!strcmp(n,"dinghy")?302:(!strcmp(n,"kayak")?303:0))));};
    host.register_hotkey=[](void*,const KeroHotkeyDescV1* d)->U{
        CHECK(d->mods==KEROSENE_MOD_CTRL); keys[d->key]=*d; return U(keys.size());
    };
    host.add_hotkey_row=[](void*,U,U)->U{return 1;};
}
void tick(int frames=1) { for(int i=0;i<frames;++i) onTick(nullptr,0.05); }
std::string status() { char s[256]{}; onText(nullptr,s,sizeof s); return s; }
void action(const char* label) { CHECK(actions.contains(label)); actions.at(label)(nullptr); }
void hit(U i) {
    constexpr U vk[]={VK_NUMPAD7,VK_NUMPAD1,VK_NUMPAD9,VK_NUMPAD3};
    auto& k=keys.at(vk[i]); k.callback(k.user,1,KEROSENE_HOTKEY_DOWN);
}
void reset() {
    shutdownAddon(); w=World{}; items.clear(); actions.clear(); keys.clear(); note.clear(); messages.clear(); pressed=0; trigger=0;
    CHECK(init(&host)==0); CHECK(actions.size()==7 && items.size()==4 && keys.size()==4);
    tick();
}
U bits(float f) { return std::bit_cast<U>(f); }
void solo() {
    reset(); w.count=0; w.front={};
}
void startFast() {
    solo(); w.taskKind=548; hit(1); tick(20);
    CHECK(w.n==2 && status().find("原版加速")!=std::string::npos);
    CHECK(w.written[0].id==id::VEHICLE_482 && w.written[0].arg[2]==2 && w.written[0].arg[5]==bits(35.f));
    CHECK(w.written[1].id==id::VEHICLE_482 && w.written[1].arg[2]==3 && w.written[1].arg[5]==bits(80.f));
    CHECK(w.written[0].arg[6]==0x04199003 && w.written[1].arg[6]==0x44180014);
}
void verify() {
    KeroseneAddonInfoV1 about{}; CHECK(info(&about)==KEROSENE_OK);
    CHECK(init(nullptr)!=KEROSENE_OK);
    host.game_build++; CHECK(init(&host)!=0); host.game_build--;
    w.story=false; CHECK(init(&host)!=0); w.story=true;
    w.hookv++; CHECK(init(&host)!=0); w.hookv--;
    w.unavailable=id::VEHICLE_482; CHECK(init(&host)!=0); w.unavailable=0;
    pass("wrong game, host, hook, story or missing native refused");
    solo(); tick(400); CHECK(!w.n && !w.reads); pass("no automatic driving or task reads on idle solo load");
    action("一次检查全部车型"); tick(5);
    CHECK(note.find("只读核对")!=std::string::npos); tick(90);
    CHECK(!w.n && !w.reads && note.find("已核对 327")!=std::string::npos);
    int scanned=0,blocks=0; std::string body;
    for(const auto& line:messages) {
        if(line.find("PD9 block first=")!=0) continue;
        CHECK(line.size()<=400);
        int offset=0,n=0; CHECK(sscanf_s(line.c_str(),"PD9 block first=%d n=%d",&offset,&n)==2);
        CHECK(offset==scanned && n>0 && n<=16);
        auto payload=line.substr(line.find("data=")+5); CHECK(payload.size()==22u*size_t(n));
        body+=payload; scanned+=n; ++blocks;
    }
    CHECK(scanned==327 && blocks==21);
    CHECK(body.find("0000000000000130330002")!=std::string::npos);
    CHECK(body.find("0000000000000131380002")!=std::string::npos);
    pass("catalog fits 21 blocks under the host log budget, preserving 327 records");
    pass("one-shot vehicle catalog scans 327 distinct names, no spawn, task or memory queries");
    reset(); w.me=l; w.passengerSeat=1; w.taskKind=482; w.speed=bits(35.f); w.style=ordinary.flags;
    items.at("自动观察搭档")(nullptr,1); tick(50); CHECK(w.reads && !w.n); action("检查当前座位与任务");
    CHECK(note.find("后排")!=std::string::npos && note.find("04199003")!=std::string::npos);
    hit(1); CHECK(!w.n); pass("automatic observation from the rear seat is read-only");
    for (int test=0;test<5;++test) {
        solo(); w.me=j; w.driver=l; w.unseated=true; w.model=302; w.taskKind=482;
        w.state=2; w.speed=bits(35.f); w.style=ordinary.flags;
        w.onDeck=test==0; w.attached=test==1; w.touching=test==2 || test==3; w.standing=test==2 || test==4;
        items.at("自动观察搭档")(nullptr,1); tick(20);
        CHECK(!w.n && (bool(w.reads)==(test<3)));
        if (test<3) {
            CHECK(status().find("只读")!=std::string::npos); action("检查当前座位与任务");
            CHECK(note.find("甲板")!=std::string::npos);
            w.onDeck=w.attached=w.touching=w.standing=false;
            int reads=w.reads; tick(120); CHECK(w.reads==reads && status().find("只读")==std::string::npos);
        }
        hit(1); tick(20); CHECK(!w.n && !w.engines);
    }
    pass("deck-only observation with exact boat contact, detached and shore cases, no commands");
    solo(); w.me=l; w.driver=j; w.model=302; w.category=9; w.onDeck=w.unseated=true; w.taskKind=543;
    w.destination=w.wp; w.speed=bits(15.f); w.style=0x00800000;
    items.at("自动观察搭档")(nullptr,1); tick(5); test_vessel_event(false); test_vessel_event(true); tick(20);
    int seen=0;
    for (const auto& message: messages) {
        if (message.find("PD7 original native=")!=std::string::npos) {
            CHECK(message.find("driver=1 speed=15.0000 style=00800000 p5=15.0000 flags=4 deltaWP=0.0 dz=0.000")!=std::string::npos);
            ++seen;
        }
    }
    CHECK(seen==1 && !w.n);
    pass("original partner timing capture filters by exact boat and pilot");
    solo(); w.driver=extra; w.unseated=w.onDeck=true;
    items.at("自动观察搭档")(nullptr,1); tick(80); CHECK(!w.n && !w.reads);
    pass("deck observation cannot borrow a different driver's vehicle");
    reset(); w.driver=l; w.me=j; w.front=j; hit(0); CHECK(!w.n); pass("player in passenger seat cannot take over");
    reset(); w.count=3; w.front=extra; w.me=w.driver=l; hit(1); tick(24);
    CHECK(w.n==2 && status().find("露西娅")!=std::string::npos); w.count=1; tick(30);
    CHECK(w.n==2); pass("Lucia driving with varying passengers");
    reset(); w.count=4; w.front=j; w.me=w.driver=extra; hit(1); tick(24);
    CHECK(w.n==2 && status().find("当前角色")!=std::string::npos); pass("other controlled driver can start with passengers");
    reset(); hit(1); tick(22); CHECK(w.n==2 && status().find("杰森")!=std::string::npos);
    pass("Jason controls vehicle with Lucia aboard");
    for (int i=0;i<12;++i) {
        solo();
        switch (i) {
        case 0:w.wanted=1; break;
        case 1:w.dead=true; break;
        case 2:w.free=false; break;
        case 3:w.active=false; break;
        case 4:w.wp=w.at; break;
        case 5:w.model=0; break;
        case 6:w.view=2; break;
        case 7:w.view=3; break;
        case 8:w.taskKind=482; break;
        case 9:w.mission=9; break;
        case 10:pressed='W'; break;
        case 11:w.wp.x=std::numeric_limits<float>::quiet_NaN(); break;
        }
        hit(1); CHECK(!w.n);
    }
    pass("12 start guards including wrong image, vehicle, task, controls and route");
    solo(); w.taskKind=548; w.actual=22; hit(1); tick(16); CHECK(w.n==2 && w.state==3);
    hit(1); tick(15); CHECK(w.n==3 && w.taskKind==548); pass("rolling enable; same hotkey returns control");
    solo(); w.taskKind=548; w.actual=24; trigger=0.7f; hit(1); tick(12); CHECK(w.n==0 && status()=="松油门交接");
    trigger=0; tick(14); CHECK(w.n==2 && w.state==3); pass("held accelerator releases into driving without a stop");
    solo(); w.taskKind=548; w.actual=19; trigger=0.5f; hit(1); pressed='A'; tick(2);
    pressed=0; trigger=0; tick(22); CHECK(w.n==0); pass("steering cancels pending activation");
    solo(); trigger=0.8f; hit(1); tick(105); trigger=0; tick(); CHECK(w.n==0); pass("no delayed start after throttle handoff expired");
    solo(); w.taskKind=0x40000224; hit(1); CHECK(!w.n);
    w.taskKind=548; hit(0); tick(330); CHECK(w.n==4 && w.style==hurry.flags && w.state==3);
    CHECK(w.written[2].arg[2]==2 && w.written[3].arg[2]==3);
    pass("stationary 548, automatic trial 3-2-3 using only the measured native");
    startFast(); CHECK(w.mission==0); pass("two-cell vehicle, mode, packed vector, target, style, confirmed 482");
    hit(2); tick(23); CHECK(w.n==3 && w.style==0x04199003 && w.speed==bits(35.f));
    hit(2); tick(21); CHECK(w.n==4 && w.style==0x44180014 && w.speed==bits(80.f));
    pass("in-place normal and fast, one command per toggle");
    hit(3); tick(12); CHECK(w.n==5 && w.written[4].id==id::CLEAR_VEHICLE && w.taskKind==548);
    CHECK(note.find("已解除")!=std::string::npos); pass("release verified by readback");
    startFast(); items.at("加速档时速")(nullptr,154); tick(20); CHECK(w.n==2);
    items.at("自定义巡航时速")(nullptr,1); tick(30); CHECK(w.speed==bits(154.f/3.6f) && w.style==hurry.flags);
    items.at("普通档时速")(nullptr,85); hit(2); tick(20); CHECK(w.speed==bits(85.f/3.6f) && w.style==ordinary.flags);
    items.at("自定义巡航时速")(nullptr,0); tick(30); CHECK(w.speed==bits(35.f)); pass("per-mode custom targets and restore");
    solo(); items.at("自定义巡航时速")(nullptr,1); items.at("加速档时速")(nullptr,120);
    hit(0); tick(340); CHECK(w.speed==bits(80.f)); pass("trial bypasses custom speed");
    startFast(); pressed='S'; tick(); CHECK(w.taskKind==548); pass("keyboard takeover");
    startFast();
    CHECK(keys.at(VK_NUMPAD1).pad==(KEROSENE_PAD_RIGHT|KEROSENE_PAD_R3));
    w.stickY=.72f; tick(); CHECK(w.taskKind==548);
    startFast(); w.stickX=-.7f; tick(); CHECK(w.taskKind==548);
    startFast(); w.brake=.45f; tick(); CHECK(w.taskKind==548);
    pass("gamepad toggle is registered without R1, both axes and L2 take over");
    startFast(); trigger=.5f; tick(); CHECK(w.taskKind==548); pass("trigger takeover");
    startFast(); w.pad=KEROSENE_PAD_RIGHT|KEROSENE_PAD_X; tick(55); CHECK(w.n==3 && w.style==ordinary.flags);
    pass("held pad combo changes once");
    startFast(); w.driver=l; tick(10); CHECK(w.n==2); pass("lost seat never clears another driver");
    startFast(); w.taskKind=485; tick(60); CHECK(w.n==2); pass("unrelated task never cleared");
    startFast(); w.wp.x+=500; onTick(nullptr,12.0); tick(35);
    CHECK(w.n==4 && w.written[2].arg[2]==2 && w.written[3].arg[2]==3 && w.style==hurry.flags);
    pass("changed GPS, after map pause, repeats the original two calls in order");
    startFast(); w.at=w.wp; tick(18); CHECK(w.taskKind==548); pass("arrival");
    startFast(); onOff(nullptr,nullptr); CHECK(w.taskKind==548); pass("effects off");
    startFast(); shutdownAddon(); CHECK(w.taskKind==548); pass("unload");
    solo(); w.react=false; hit(1); tick(90); CHECK(w.n==2 && status().find("待命")!=std::string::npos);
    pass("non-response times out without claiming match");
    solo(); action("普通出发"); tick(20); CHECK(w.style==ordinary.flags && w.speed==bits(35.f));
    w.wp.y+=80; tick(25); CHECK(w.n==2 && w.state==2); pass("normal direct start and GPS change");
    startFast(); w.pad=KEROSENE_PAD_RB; w.firing=true; w.wanted=1; tick(55);
    CHECK(w.n==2 && w.state==3 && status().find("原版加速")!=std::string::npos);
    pass("R1, simulated fire and in-trip wanted change do not cancel driving");
    startFast(); w.active=false; tick(20); CHECK(w.taskKind==548); pass("waypoint deletion");
    startFast(); w.preventRelease=true; hit(3); tick(35); CHECK(note.find("未确认")!=std::string::npos);
    w.preventRelease=false; hit(3); tick(14); CHECK(w.taskKind==548);
    pass("unconfirmed release is retried and reported");
    startFast(); items.at("自定义巡航时速")(nullptr,1); items.at("加速档时速")(nullptr,197);
    tick(30); w.wp.y+=201; tick(30); CHECK(w.speed==bits(197.f/3.6f) && w.state==3);
    pass("custom target retained across waypoint change");
    for (int i=0;i<4;++i) {
        solo(); w.model=301+i; if (i>=2) { w.model=500; w.boat=i==3; w.bike=i==2; }
        w.category=(i%2)?9:7; w.taskKind=(i%2)?550:549; w.actual=3;
        hit(1); tick(21);
        CHECK(w.n==2 && status().find(i%2?"机动船":"摩托")!=std::string::npos);
        CHECK(w.engines==i%2);
        w.actual=15; tick(40);
        if (i%2) CHECK((w.taskKind&2047)==543 && w.speed==bits(15.f));
        else CHECK(w.state==3 && w.speed==bits(80.f));
        hit(3); tick(22); CHECK(w.taskKind==U(i%2?550:549));
    }
    solo(); w.taskKind=549; hit(1); CHECK(!w.n);
    solo(); w.model=301; w.taskKind=548; hit(1); CHECK(!w.n);
    pass("manual bike task 549 cannot be confused with car task 548");
    pass("same action routes a two-wheeler to 482 and a boat to 543");
    constexpr U family[]={548,551,548,554,0,552,552,549,549,550,550,550,553,553,553};
    for (int k=0;k<=15;++k) {
        solo(); w.model=10100+k; w.category=k; w.taskKind=k<15?family[k]:0; hit(1); tick(25);
        if (k==4 || k==15) { CHECK(!w.n); continue; }
        if (k>=9 && k<=11) CHECK(w.n==2 && w.written[1].id==id::VESSEL_543);
        else if (k==1 || (k>=5 && k<=6) || k>=12) CHECK(w.state==2 && w.n==1 && w.style==hurry.flags);
        else CHECK(w.state==3 && w.n==2);
        hit(3); tick(21); CHECK(w.taskKind==family[k]);
    }
    pass("all class dispatch cases, unknown model names and two unsupported branches");
    static_assert(std::size(examples)==327);
    for (const auto& rec: examples) {
        solo(); w.model=rec.key; w.category=rec.category; w.catalogMask=rec.hits;
        w.taskKind=family[w.category]; w.actual=w.category==8?0.f:5.f;
        hit(1); tick(21);
        CHECK(w.n>0);
        if (rec.hits==64) {
            CHECK(w.n==2 && w.written[0].id==id::VESSEL_543 && w.speed==bits(15.f));
        } else if (rec.hits==128 || rec.hits==8 || rec.hits==2) {
            CHECK(w.n==1 && w.written[0].id==id::VEHICLE_482 && w.state==2);
        } else if (rec.hits==48) {
            CHECK(w.state==3 && w.n==2 && w.speed==bits(1.7f) && status().find("自行车")!=std::string::npos);
        } else {
            CHECK(w.state==3 && w.n==2 && w.speed==bits(80.f));
            if (rec.hits==16) CHECK(status().find("摩托")!=std::string::npos);
        }
        w.brake=.65f; tick(12); CHECK(w.taskKind==family[w.category]);
    }
    pass("327 captured model keys and category masks replayed with synthetic seats and task state");
    solo(); w.category=8; w.taskKind=549; w.model=8000; hit(1); tick(21);
    CHECK(w.n==2 && w.speed==bits(1.7f) && w.state==3 && status().find("骑行适配")!=std::string::npos);
    CHECK(w.written[0].arg[5]==bits(1.7f));
    for(int step=0;step<5;++step) { w.actual=std::bit_cast<float>(w.speed); tick(33); }
    CHECK(w.speed==bits(5.f) && w.state==3 && w.style==hurry.flags);
    for(int i=0;i<w.n;++i) CHECK(std::bit_cast<float>(U(w.written[i].arg[5]))<=5.f);
    w.wp.x+=40; tick(20); CHECK(w.speed==bits(5.f));
    hit(2); tick(20); CHECK(w.speed==bits(3.f) && w.state==3);
    hit(3); tick(21); CHECK(w.taskKind==549);
    pass("class 8 rolling targets start at 1.7 m/s and preserve 482 through switching and rerouting");
    solo(); w.category=8; w.taskKind=549; hit(1); tick(6); w.forward.z=0.14f; tick();
    CHECK(w.taskKind==549 && w.n==3); tick(23);
    pass("early nose rise during startup immediately releases the bicycle");
    solo(); w.category=8; w.taskKind=549; w.forward.z=.34f; hit(1); tick(25); CHECK(!w.n);
    w.forward.z=0; w.unavailable=id::GET_ENTITY_FORWARD_VECTOR; hit(1); CHECK(!w.n);
    pass("no bicycle drive on a steep slope or without pitch feedback");
    solo(); w.category=8; w.taskKind=549; w.actual=8; items.at("自定义巡航时速")(nullptr,1);
    items.at("加速档时速")(nullptr,360); hit(1); tick(60); CHECK(w.speed==bits(6.f));
    w.forward.z=.31f; tick(2); CHECK(w.taskKind==549);
    pass("custom bicycle speed cap and absolute pitch guard");
    solo(); w.category=8; w.taskKind=549; action("普通出发"); tick(26); CHECK(w.speed==bits(1.7f));
    w.actual=3; tick(80); CHECK(w.state==3 && w.speed==bits(3.f));
    pass("class 8 low-speed profile uses the verified running mode");
    solo(); w.model=303; w.category=10; w.boat=true; hit(1); tick(25);
    CHECK(w.n==2 && !w.engines && w.written[0].arg[6]==bits(4.f) && w.written[1].arg[6]==bits(15.f));
    pass("class 10 selects both recorded 543 calls with no engine forcing on a paddle craft");
    solo(); w.model=302; w.category=9; w.taskKind=550; w.actual=8; hit(1); tick(15);
    CHECK(w.n==2 && (w.taskKind&2047)==543 && w.speed==bits(15.f) && w.style==0x00800000);
    w.actual=9; hit(2); tick(17); CHECK(w.n==3 && w.speed==bits(4.f));
    items.at("加速档时速")(nullptr,99); items.at("自定义巡航时速")(nullptr,1);
    hit(2); tick(18); w.wp.x+=515; tick(20);
    CHECK(w.n==6 && w.speed==bits(99.f/3.6f) && w.style==sailFast.flags && w.destination.x==w.wp.x);
    CHECK(w.written[4].arg[6]==bits(126.f/3.6f) && w.written[5].arg[6]==bits(99.f/3.6f));
    trigger=0.9f; tick(); CHECK(w.taskKind==550); trigger=0; tick(15);
    CHECK(w.taskKind==550 && !w.state);
    pass("class 9 rolling, two speeds, waypoint update, takeover and release to 550");
    solo(); w.model=302; w.category=9; hit(1); tick(280); CHECK(w.taskKind==550); pass("unmoving water task timeout");
    solo(); w.model=302; w.category=11; w.unavailable=id::VESSEL_543; hit(1); tick(25);
    CHECK(!w.n && !w.engines); pass("missing 543 never falls through to road tasks");
    solo(); w.category=9; w.model=302; w.actual=10; hit(1); tick(30); w.taskKind=482; hit(3); tick(25);
    CHECK(w.n==2 && w.taskKind==482); pass("boat stop never clears a replacement 482");
    solo(); w.category=9; w.model=302; w.actual=10; hit(1); tick(30); w.destination.y+=500; hit(3); tick(25);
    CHECK(w.n==2 && (w.taskKind&2047)==543); pass("different 543 destination cannot be cleared by takeover");
    solo(); w.category=9; w.model=302; w.actual=10; hit(0); tick(325);
    CHECK(w.n==4 && w.speed==bits(15.f)); w.active=false; tick(15); CHECK(w.taskKind==550);
    pass("automatic boat trial 15 to 4 to 15, waypoint removal verified");
    solo(); w.category=9; w.model=302; w.actual=2; hit(1);
    for (int frame=0;frame<1080;++frame) { w.at.x-=0.1f; tick(); }
    CHECK((w.taskKind&2047)==543 && status().find("倒船中")!=std::string::npos && w.n==2);
    w.brake=.42f; tick(); CHECK(w.taskKind==550);
    pass("sustained reverse gives 543 more time without restarting, L2 still takes over");
    solo(); w.category=9; w.model=302; w.actual=3.2f; hit(1);
    for(int frame=0;frame<1920;++frame) { w.at.x-=0.16f; tick(); }
    CHECK(w.taskKind==550 && w.n==3);
    pass("an endless reverse cannot bypass the hard lack-of-progress timeout");
    solo(); w.category=9; w.model=302; w.actual=3.2f; hit(1);
    for(int frame=0;frame<1000;++frame) { w.at.y+=0.03f; tick(); }
    CHECK(w.taskKind==550);
    pass("without a turn, extended inactivity releases a vessel");
    solo(); w.category=9; w.model=302; w.actual=3.2f; hit(1);
    for(int frame=0;frame<1030;++frame) {
        const float a=float(frame)*0.009f; w.forward.x=std::cos(a); w.forward.y=std::sin(a);
        tick();
    }
    CHECK((w.taskKind&2047)==543 && w.n==2);
    w.stickX=0.85f; tick(); CHECK(w.taskKind==550);
    pass("turning grace period never blocks steering takeover");
    startFast(); w.pad=KEROSENE_PAD_RB; w.firing=true; tick(3); w.firing=false; w.pad=0; tick(77);
    w.taskKind=548; w.state=0; tick(19);
    CHECK(w.n==4 && w.state==3 && w.style==0x44180014);
    pass("a verified shot followed by 548 recovers 482 with active target");
    w.taskKind=548; w.state=0; tick(55);
    CHECK(w.n==4 && w.state==0); pass("same shot cannot restart repeatedly");
    startFast(); w.firing=true; tick(3); w.firing=false; trigger=0.85f; tick(); trigger=0; tick(70);
    CHECK(w.n==3 && w.taskKind==548); pass("brake has priority over shot recovery");
    startFast(); w.firing=true; tick(3); w.firing=false; w.taskKind=485; tick(65);
    CHECK(w.n==2 && w.taskKind==485); pass("shot never replaces another driving task");
    startFast(); w.firing=true; tick(3); w.firing=false; tick(215); w.taskKind=548; tick(55);
    CHECK(w.n==2); pass("recovery window expires");
    startFast(); w.actual=8; tick(160); CHECK(w.reads>0); auto reads=w.reads; tick(400); CHECK(w.reads==reads);
    pass("no internal polling during stable driving");
}
} // namespace
int main() {
    const auto path=std::filesystem::absolute(L"..\\PartnerDrive.asi");
    const auto module=LoadLibraryExW(path.c_str(),nullptr,LOAD_LIBRARY_SEARCH_APPLICATION_DIR | LOAD_LIBRARY_SEARCH_SYSTEM32);
    CHECK(module);
    info=std::bit_cast<KeroseneAddonInfoFn>(GetProcAddress(module,"kerosene_addon_info"));
    init=std::bit_cast<KeroseneAddonInitFn>(GetProcAddress(module,"kerosene_addon_init"));
    shutdownAddon=std::bit_cast<KeroseneAddonShutdownFn>(GetProcAddress(module,"kerosene_addon_shutdown"));
    CHECK(info && init && shutdownAddon && GetProcAddress(module,"kerosene_addon_manifest"));
    std::puts("OFFLINE ONLY: actual ASI / simulated Kerosene host and mock ViceHook / synthetic events");
    configure(); verify();
    shutdownAddon(); FreeLibrary(module);
    std::printf("%d groups passed. No game process, no live evidence.\n",countTests);
}
