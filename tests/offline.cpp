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
U pageCount{},shortcutRows{},shortcutLinks{},savedCount{},logCalls{},menuState{};
U pressed{};
struct TestHost {
    U major,minor,patch,hookVersion;
    const char* version;
    U abiMinor=3;
    bool synthetic=false;
};
constexpr TestHost combinations[]={
    {0,14,0,0x001400u,"0.14.0-alpha"}, {0,14,1,0x001b00u,"0.14.1-alpha"},
    {0,14,2,0x001c01u,"0.14.2-alpha"}, {0,14,5,0x001d02u,"0.14.5-alpha"},
    // Synthetic inputs, not release claims. Exercise updates independently.
    {0,14,6,0x001d02u,"0.14.6-test",3,true},
    {0,14,5,0x001e00u,"0.14.5-alpha",3,true},
    {0,15,0,0x001e01u,"0.15.0-test",4,true},
    {1,0,0,0x010000u,"1.0.0-test",4,true}
};
TestHost tested{};
float trigger{};
int countTests{};
#define CHECK(x) do { if (!(x)) { std::fprintf(stderr,"FAIL line %d: %s. last notice: %s\n",__LINE__,#x,note.c_str()); \
   std::exit(2); } } while(0)
void pass(const char* label) {
    CHECK(!w.unexpected && !logCalls); ++countTests;
    std::printf("PASS %02d %s\n",countTests,label);
}
void configure() {
    host={}; host.size=sizeof host; host.abi_major=1; host.abi_minor=tested.abiMinor;
    host.game_build=build; host.kerosene_major=tested.major;
    host.kerosene_minor=tested.minor; host.kerosene_patch=tested.patch;
    host.kerosene_version=tested.version;
    w.hookv=tested.hookVersion;
    host.menu_create=[](void*,const char* name)->U{
        CHECK(!strcmp(name,pageCount?"自定义按键":"搭档驾驶")); return ++pageCount;
    };
    host.add_link=[](void*,U page,const char* name,const char*,U target)->U{
        CHECK(page==1 && target==2 && !strcmp(name,"自定义按键")); return ++shortcutLinks;
    };
    host.item_set_saved=[](void*,U h,int save)->int{CHECK(h && save); ++savedCount; return 0;};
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
    host.log=[](void*,int,const char*){++logCalls;};
    host.notify=[](void*,const char* s){note=s;};
    host.get_state=[](void*)->U{return menuState;};
    host.key_state=[](void*,U k)->U{return (k==pressed)?1u:0u;};
    host.pad_state=[](void*,KeroPadStateV1* out)->int{out->connected=1; out->buttons=w.pad; out->left_x=w.stickX; out->left_y=w.stickY; out->left_trigger=w.brake; out->right_trigger=trigger;return 0;};
    host.model_key=[](void*,const char* n)->Q{
        if (!strcmp(n,"bmx")) return 304;
        if (!strcmp(n,"freight")) return 305;
        return !strcmp(n,"emerus")?key:(!strcmp(n,"furia")?altKey:(!strcmp(n,"sanchez")?301:(!strcmp(n,"dinghy")?302:(!strcmp(n,"kayak")?303:0))));};
    host.register_hotkey=[](void*,const KeroHotkeyDescV1* d)->U{
        CHECK(d && d->size==sizeof *d && d->callback && d->user && d->name && d->id);
        CHECK(d->flags==(KEROSENE_HOTKEY_KEEP_FROM_GAME|KEROSENE_HOTKEY_IN_VEHICLE));
        CHECK(!d->pad || std::popcount(d->pad)==2);
        CHECK(!keys.contains(d->key)); keys[d->key]=*d; return U(keys.size());
    };
    host.add_hotkey_row=[](void*,U page,U hk)->U{
        CHECK(page==2 && hk==shortcutRows+1 && hk<=keys.size()); return ++shortcutRows;
    };
}
void tick(int frames=1) { for(int i=0;i<frames;++i) onTick(nullptr,0.05); }
std::string status() { char s[256]{}; onText(nullptr,s,sizeof s); return s; }
void action(const char* label) { CHECK(actions.contains(label)); actions.at(label)(nullptr); }
void hit(U i,U event=KEROSENE_HOTKEY_DOWN) {
    constexpr U vk[]={0,'L',VK_NUMPAD9,VK_NUMPAD3};
    auto& k=keys.at(vk[i]); k.callback(k.user,1,event);
}
// Simulate dispatch of registered rows only. Kerosene owns input and timing.
void chord(U pad,bool fresh=true) {
    w.pad=pad;
    for (const auto& kv:keys) {
        const auto& k=kv.second;
        if (fresh && k.pad && k.pad==pad && !menuState) k.callback(k.user,1,KEROSENE_HOTKEY_DOWN);
    }
    tick(); w.pad=0; tick();
}
void keyPress(U vk,U mods=0) {
    pressed=vk;
    for (const auto& kv:keys) {
        const auto& k=kv.second;
        if (vk && vk==k.key && mods==k.mods && !menuState) k.callback(k.user,1,KEROSENE_HOTKEY_DOWN);
    }
    tick(); pressed=0; tick();
}
void reset(const KeroseneApiV1* table=&host) {
    shutdownAddon(); CHECK(!logCalls); w=World{}; w.hookv=tested.hookVersion; items.clear(); actions.clear(); keys.clear(); note.clear(); pressed=0; trigger=0;
    menuState=pageCount=shortcutRows=shortcutLinks=savedCount=0;
    CHECK(init(table)==0); CHECK(actions.size()==4 && items.size()==5 && keys.size()==4);
    CHECK(pageCount==2 && shortcutLinks==1 && shortcutRows==4 && savedCount==5);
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
#include "yield_cases.hpp"
#include "recovery_cases.hpp"
void verify() {
    constexpr U rbDown=KEROSENE_PAD_RB|KEROSENE_PAD_DOWN;
    KeroseneAddonInfoV1 about{}; CHECK(info(&about)==KEROSENE_OK);
    CHECK(init(nullptr)!=KEROSENE_OK);
    host.game_build++; CHECK(init(&host)!=0); host.game_build--;
    w.story=false; CHECK(init(&host)!=0); w.story=true;
    w.game++; CHECK(init(&host)!=0); w.game--;
    for (U version:{0u,0x0013ffu,0x020000u,0xffffffffu}) {
        w.hookv=version;
        CHECK(init(&host)==KEROSENE_UNSUPPORTED_ABI);
    }
    w.hookv=tested.hookVersion;
    pass("wrong game build from either side, unknown story layout or incompatible ViceHook API refused");
    for (const auto& binding:id::required) {
        w.unavailable=binding.value;
        CHECK(init(&host)==KEROSENE_ERROR);
    }
    w.unavailable=0;
    CHECK(!pageCount && !shortcutRows && !w.calls && !w.reads);
    pass("each required native is checked before UI registration");
    for (const char* fn:{"nativeInit","nativePush64","nativeCall","nativeExists",
             "getGameVersion","getHookVersion","gameStoryKnown","getFlowState",
             "getGameImage","gameFn","memRead"}) {
        w.unavailableFeature=fn;
        for (int code:{-1,0,2}) {
            w.featureStatus=code;
            CHECK(init(&host)==KEROSENE_UNSUPPORTED_ABI);
        }
    }
    w.unavailableFeature=nullptr;
    CHECK(!pageCount && !shortcutRows && !w.calls && !w.reads);
    pass("an unavailable, disabled or ambiguous ViceHook capability refuses initialization");
    const int featureCalls=w.featureCalls;
    for (U major:{0u,2u}) {
        host.abi_major=major;
        CHECK(init(&host)==KEROSENE_UNSUPPORTED_ABI);
    }
    host.abi_major=1;
    host.abi_minor=2; CHECK(init(&host)==KEROSENE_UNSUPPORTED_ABI); host.abi_minor=tested.abiMinor;
    constexpr U needed=offsetof(KeroseneApiV1,pad_state)+sizeof(host.pad_state);
    for (U size:{0u,4u,needed-1}) {
        host.size=size;
        CHECK(init(&host)==KEROSENE_UNSUPPORTED_ABI);
    }
    host.size=sizeof host;
    CHECK(!pageCount && w.featureCalls==featureCalls);
    pass("a different addon ABI major, ABI 1.2 or even one missing byte rejects the table before bridge calls");
    auto omit=[](auto member){
        auto copy=host;
        copy.*member=nullptr;
        CHECK(init(&copy)==KEROSENE_UNSUPPORTED_ABI);
    };
    omit(&KeroseneApiV1::menu_create); omit(&KeroseneApiV1::register_tick);
    omit(&KeroseneApiV1::add_action); omit(&KeroseneApiV1::add_toggle);
    omit(&KeroseneApiV1::add_int); omit(&KeroseneApiV1::add_link);
    omit(&KeroseneApiV1::add_info); omit(&KeroseneApiV1::notify);
    omit(&KeroseneApiV1::subscribe); omit(&KeroseneApiV1::get_state);
    omit(&KeroseneApiV1::item_set_saved); omit(&KeroseneApiV1::model_key);
    omit(&KeroseneApiV1::register_hotkey); omit(&KeroseneApiV1::add_hotkey_row);
    omit(&KeroseneApiV1::key_state); omit(&KeroseneApiV1::pad_state);
    CHECK(!pageCount && keys.empty() && !w.n && !w.calls && w.featureCalls==featureCalls);
    pass("every required Kerosene callback is checked before registering pages, keys or ticks");
    host.size=needed; host.kerosene_version=nullptr;
    solo(); CHECK(w.featureCalls==11); tick(400);
    CHECK(!w.n && !w.reads && !w.calls && w.featureCalls==11);
    host.kerosene_version=tested.version; host.size=sizeof host;
    pass("the exact table prefix suffices without a release label and idle never repeats the probes");
    {
        struct ExtendedHost {
            KeroseneApiV1 table;
            std::array<uint8_t,128> extension;
        } extended{host,{}};
        extended.table.size=sizeof extended;
        extended.table.abi_minor=host.abi_minor+1;
        extended.extension.fill(0x5a);
        const auto untouched=extended.extension;
        reset(&extended.table);
        w.taskKind=548; chord(rbDown); tick(30);
        CHECK(w.n==2 && w.state==3 && !w.region.halts);
        w.brake=.8f; tick(); CHECK(w.taskKind==548);
        tick(16); shutdownAddon();
        CHECK(w.featureCalls==11 && extended.extension==untouched);
    }
    pass("larger ABI 1.x table keeps the original drive and L2 without probing again or writing the new tail");
    for (int missing:{4,5}) {
        solo(); w.view=missing; hit(1); tick(20);
        CHECK(!w.n && !w.region.scans && w.featureCalls==11);
    }
    pass("missing either entity helper prevents dispatch before the vehicle task is changed");
    solo();
    CHECK(!strcmp(about.id,"local.partnerdrive") && !strcmp(about.version,"1.3.0-yield.8"));
    CHECK(actions.contains("加速出发") && actions.contains("普通出发") && actions.contains("切换普通和加速") && actions.contains("结束驾驶"));
    CHECK(items.contains("自定义巡航时速") && items.contains("加速档时速") && items.contains("普通档时速"));
    CHECK(w.calls==0 && !logCalls);
    pass("release UI has no observation or debug actions; idle is silent and does not call game natives");
    constexpr U rightSquare=KEROSENE_PAD_X|KEROSENE_PAD_RIGHT;
    constexpr U oldToggle=KEROSENE_PAD_R3|KEROSENE_PAD_RIGHT;
    CHECK(!strcmp(keys.at('L').id,"start") && !keys.at('L').mods && keys.at('L').pad==rbDown);
    CHECK(!strcmp(keys.at(0).id,"normal") && !keys.at(0).mods && !keys.at(0).pad);
    CHECK(!strcmp(keys.at(VK_NUMPAD9).id,"change") && keys.at(VK_NUMPAD9).mods==KEROSENE_MOD_CTRL && keys.at(VK_NUMPAD9).pad==rightSquare);
    CHECK(!strcmp(keys.at(VK_NUMPAD3).id,"stop") && keys.at(VK_NUMPAD3).mods==KEROSENE_MOD_CTRL && !keys.at(VK_NUMPAD3).pad);
    pass("four rebindable keyboard and gamepad rows, vehicle-only, speed values marked for persistence");
    solo(); chord(KEROSENE_PAD_RB); chord(KEROSENE_PAD_DOWN); chord(oldToggle); chord(rbDown,false);
    keyPress(VK_NUMPAD7,KEROSENE_MOD_CTRL); keyPress(VK_NUMPAD1,KEROSENE_MOD_CTRL); tick(30);
    CHECK(w.n==0); hit(1,KEROSENE_HOTKEY_REPEATED); hit(1,KEROSENE_HOTKEY_UP); CHECK(w.n==0);
    menuState=KEROSENE_STATE_MENU_OPEN; chord(rbDown); keyPress('L'); CHECK(!w.n); menuState=0;
    chord(rbDown); tick(20); CHECK(w.n==2 && w.state==3);
    chord(KEROSENE_PAD_RB); tick(20); CHECK(w.n==2);
    chord(rbDown); tick(20); CHECK(w.n==3 && w.taskKind==548);
    pass("RB+Down toggles, R1 alone and unpaired keys do nothing, repeat and release ignored");
    solo(); keyPress('L'); tick(21); CHECK(w.n==2 && w.state==3);
    keyPress('L'); tick(20); CHECK(w.n==3 && w.taskKind==548);
    pass("L without modifiers launches and returns to manual");
    solo();
    auto& toggle=keys.at('L'); toggle.key='J'; toggle.mods=KEROSENE_MOD_ALT; toggle.pad=oldToggle;
    keys.at(VK_NUMPAD9).pad=KEROSENE_PAD_LEFT|KEROSENE_PAD_X;
    keys.at(0).pad=KEROSENE_PAD_R3|KEROSENE_PAD_UP;
    keys.at(VK_NUMPAD3).pad=KEROSENE_PAD_L3|KEROSENE_PAD_RIGHT;
    keyPress('L'); chord(rbDown); tick(12); CHECK(!w.n);
    keyPress('J',KEROSENE_MOD_ALT); tick(20); CHECK(w.n==2 && w.state==3);
    chord(rightSquare); tick(25); CHECK(w.n==2 && w.state==3);
    chord(keys.at(VK_NUMPAD9).pad); tick(18); CHECK(w.n==3 && w.state==2);
    chord(keys.at(VK_NUMPAD3).pad); tick(20); CHECK(w.taskKind==548);
    chord(keys.at(0).pad); tick(20); CHECK(w.state==2);
    chord(oldToggle); tick(16); CHECK(w.taskKind==548);
    pass("host-rebound keys for all four actions replace old inputs without a hardwired fallback");
    solo(); keys.at('L').pad=keys.at('L').key=0;
    chord(rbDown); keyPress('L'); CHECK(!w.n); action("加速出发"); tick(20);
    CHECK(w.n==2 && w.state==3); action("结束驾驶"); tick(20); CHECK(w.taskKind==548);
    pass("clearing bindings keeps menu controls functional");
    for(int seat: {0,1,2,7}) {
        reset(); w.me=l; w.driver=j; w.passengerSeat=seat; w.taskKind=482; hit(1); tick(20);
        CHECK(!w.n && !w.reads);
    }
    solo(); w.unseated=true; w.driver=l; hit(1); tick(20); CHECK(!w.n && !w.reads);
    pass("passenger and deck attempts are rejected without borrowing another driver");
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
        case 2:w.busy=true; break;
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
    w.taskKind=548; hit(1); tick(330); CHECK(w.n==2 && w.style==hurry.flags && w.state==3);
    pass("stationary 548, no automatic switching in release mode");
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
    hit(1); tick(340); CHECK(w.speed==bits(120.f/3.6f)); pass("custom speed retained at startup");
    startFast(); pressed='S'; tick(); CHECK(w.taskKind==548); pass("keyboard takeover");
    startFast();
    CHECK(keys.at('L').pad==rbDown);
    w.stickY=.72f; tick(); CHECK(w.taskKind==548);
    startFast(); w.stickX=-.7f; tick(); CHECK(w.taskKind==548);
    startFast(); w.brake=.45f; tick(); CHECK(w.taskKind==548);
    pass("both axes and L2 take over");
    startFast(); trigger=.5f; tick(); CHECK(w.taskKind==548); pass("trigger takeover");
    startFast(); w.pad=rightSquare; hit(2); tick(25); hit(2,KEROSENE_HOTKEY_REPEATED); tick(30); CHECK(w.n==3 && w.style==ordinary.flags);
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
    solo(); w.category=9; w.model=302; w.actual=10; hit(1); tick(325);
    CHECK(w.n==2 && w.speed==bits(15.f)); w.active=false; tick(15); CHECK(w.taskKind==550);
    pass("boat holds current speed until waypoint removal");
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
    CHECK(w.n>=4 && w.n<=6); pass("immediate drops do not loop while the recovery timer is running");
    startFast(); w.firing=true; tick(3); w.firing=false; trigger=0.85f; tick(); trigger=0; tick(70);
    CHECK(w.n==3 && w.taskKind==548); pass("brake has priority over shot recovery");
    startFast(); w.firing=true; tick(3); w.firing=false; w.taskKind=485; tick(65);
    CHECK(w.n==2 && w.taskKind==485); pass("shot never replaces another driving task");
    startFast(); w.firing=true; tick(3); w.firing=false; tick(215); w.taskKind=548; tick(55);
    CHECK(w.n==4 && w.state==3); pass("recovery no longer requires a recent shot");
    solo(); w.free=false; w.taskKind=548; w.wanted=3; hit(1); tick(22);
    CHECK(w.n==2 && w.state==3 && w.flowCalls==1 && w.navReads==0);
    pass("playable mission permits a manual waypoint and story wanted stars");
    for (int i=0;i<5;++i) {
        solo(); w.free=false; w.taskKind=548;
        if (i==0) w.busy=true;
        if (i==1) w.stopped=true;
        if (i==2) w.readFlow=false;
        if (i==3) w.switching=true;
        if (i==4) w.faded=true;
        hit(1); tick(10); CHECK(!w.n);
    }
    pass("no launch during flow jump, missing flow, transition or character switch");
    auto mission=[] {
        solo(); w.free=false; w.taskKind=548; w.active=false; w.routes[0].valid=true;
    };
    mission(); hit(1); tick(22);
    CHECK(w.n==2 && w.destination.x==w.routes[0].goal.x && status().find("任务导航")!=std::string::npos);
    CHECK(w.navReads>=1 && w.navReads<=2 && w.flowCalls==1);
    pass("mission GPS without a manual pin, bounded metadata reads");
    w.routes[0].goal.y+=150; tick(35);
    CHECK(w.n==4 && w.destination.y==w.routes[0].goal.y && w.state==3);
    pass("mission stage reroute keeps hurry and the same driver");
    w.active=true; w.wp.x=2500; tick(20);
    CHECK(w.n==6 && w.destination.x==2500 && status().find("手动路点")!=std::string::npos);
    auto before=w.navReads; w.routes[0].goal.x=2250; tick(20);
    CHECK(w.navReads==before && w.n==6);
    w.active=false; tick(24); CHECK(w.n==8 && w.destination.x==2250);
    pass("manual pin wins immediately, no GPS slot reads until pin cleared, then return to mission");
    w.routes[0].calculating=true; tick(19); CHECK(w.n==8);
    w.routes[0].calculating=false; w.routes[0].goal.y+=200; tick(35);
    CHECK(w.n==10 && w.destination.y==w.routes[0].goal.y);
    pass("brief mission route recalculation does not cancel or issue stale commands");
    w.routes[0].valid=false; tick(80); CHECK(w.n==11 && w.taskKind==548);
    w.routes[0].valid=true; tick(120); CHECK(w.n==11);
    pass("end of navigation releases once and never restarts on its own");
    mission(); w.routes[0].goal={52,20,8}; hit(1); tick(18);
    CHECK(w.n==2 && w.speed==bits(40.f/3.6f)); w.at=w.routes[0].goal; tick(22); CHECK(w.taskKind==548);
    pass("short mission stage and arrival");
    for(int i=0;i<10;++i) {
        mission(); auto& r=w.routes[0];
        if(i==0) r.state=3;
        if(i==1) r.dirty=true;
        if(i==2) r.count=0xA00;
        if(i==3) r.count=1;
        if(i==4) r.calculating=true;
        if(i==5) r.unstable=true;
        if(i==6) r.goal.z=std::numeric_limits<float>::quiet_NaN();
        if(i==7) r.goal.x=64000.f;
        if(i==8) w.badGps=true;
        if(i==9) w.routes[1].valid=true;
        hit(1); tick(20); CHECK(!w.n);
    }
    pass("arrived, invalid, unstable, re-planning or ambiguous mission slots are refused");
    mission(); w.routes[1].valid=true; w.routes[1].goal.x=3500; w.routes[1].length=3850;
    w.blip=true; w.length=3848; hit(1); tick(25);
    CHECK(w.n==2 && w.destination.x==3500);
    pass("active route length resolves a unique auxiliary destination");
    mission(); w.routes[1].valid=true; w.routes[1].goal.x=3500; w.blip=true;
    hit(1); tick(25); CHECK(!w.n);
    pass("ambiguous lengths never guess");
    mission(); w.routes[0].valid=false; w.routes[2].valid=true;
    hit(1); tick(25); CHECK(!w.n);
    w.blip=true; hit(1); tick(25); CHECK(w.n==2);
    pass("auxiliary objectives require corroboration by active GPS");
    mission(); w.active=true; w.wp.x=std::numeric_limits<float>::quiet_NaN();
    hit(1); tick(20); CHECK(!w.n && !w.navReads);
    pass("invalid manual pin never silently falls through to mission");
    mission(); w.model=302; w.category=9; w.taskKind=550; trigger=.6f; hit(1); tick(16);
    CHECK(!w.n); trigger=0; tick(25); CHECK(w.n==2 && (w.taskKind&2047)==543);
    w.taskKind=550; tick(120); CHECK(w.n==4 && (w.taskKind&2047)==543);
    pass("boat mission navigation, throttle handoff and interrupted 543 recovery");
    mission(); w.model=301; w.category=7; w.taskKind=549; action("普通出发"); tick(22);
    w.state=0; w.taskKind=549; tick(45); CHECK(w.n==2 && w.state==2 && w.speed==bits(35.f));
    pass("motorcycle in a mission recovers the selected normal mode");
    mission(); w.category=8; w.taskKind=549; hit(1); tick(22);
    w.taskKind=549; w.state=0; tick(50); CHECK(w.n==4 && w.speed==bits(1.7f));
    pass("a dropped cycle task starts back at its staged speed");
    startFast(); w.taskKind=548; w.state=0; tick(44);
    CHECK(w.n==4 && w.state==3 && w.style==hurry.flags);
    pass("uncommanded road interruption recovers with no gunshot");
    for (int i=0;i<7;++i) {
        startFast(); w.taskKind=548; w.state=0; tick(4);
        if (i==0) w.brake=.6f;
        if (i==1) w.stickX=.9f;
        if (i==2) trigger=.7f;
        if (i==3) hit(1);
        if (i==4) action("结束驾驶");
        if (i==5) pressed='A';
        if (i==6) onOff(nullptr,nullptr);
        tick(3); pressed=0; trigger=w.brake=w.stickX=0; tick(100); CHECK(w.n==2);
    }
    pass("all explicit takeover and effects-off paths permanently cancel pending recovery");
    for (int i=0;i<10;++i) {
        startFast(); w.taskKind=548; w.state=0; tick(4);
        if (i==0) w.driver=l;
        if (i==1) w.unseated=true;
        if (i==2) w.switching=true;
        if (i==3) w.faded=true;
        if (i==4) w.mission=12;
        if (i==5) w.taskKind=462;
        if (i==6) w.active=false;
        if (i==7) w.model=altKey;
        if (i==8) w.busy=true;
        if (i==9) w.at=w.wp;
        tick(100); CHECK(w.n==2);
    }
    pass("do not reclaim the vehicle from another mission, player, seat or changed context");
    startFast(); w.taskKind=0; w.state=0; tick(15); CHECK(w.n==2);
    w.taskKind=548; tick(20); CHECK(w.n==4 && w.state==3);
    pass("a transient empty slot must become a verified manual task before recovery");
    startFast(); w.state=2; w.speed=bits(17.f); w.style=0x1234; tick(70);
    CHECK(w.n==2 && w.state==2); pass("an unrelated replacement 482 is preserved");
    startFast();
    for (int i=0;i<4;++i) { w.taskKind=548; w.state=0; tick(80); }
    CHECK(w.n==8 && w.state==0 && status().find("待命")!=std::string::npos);
    pass("at most three restorations within a 30 second window");
    startFast(); w.blip=true; w.actual=10;
    for(int i=0;i<90;++i) { w.length-=17; w.at.x-=1; tick(20); }
    CHECK(w.n==2 && w.state==3);
    pass("GPS progress prevents a false timeout on long detours");
    startFast(); w.actual=7; tick(1300);
    CHECK(w.n==4 && w.state==3); tick(1300); CHECK(w.taskKind==548);
    pass("one road replanning attempt precedes a hard no-progress release");
    startFast(); w.missedPredicate=true; tick(36); CHECK(w.n==2);
    w.missedPredicate=false; tick(22); w.brake=.8f; tick(14);
    CHECK(w.n==3 && w.taskKind==548 && note.find("手动接管")!=std::string::npos);
    pass("brief disagreement with the active-task query preserves takeover and the stop reason");
    startFast(); w.view=0; w.taskKind=548; w.state=0; tick(23);
    CHECK(w.n==2); w.view=1; tick(46); CHECK(w.state==3 && w.n==4);
    pass("brief task read failure does not discard an active recovery");
    auto placeAtDistance=[](float meters,float speed) {
        w.at={w.wp.x-meters,w.wp.y,w.wp.z}; w.actual=speed;
    };
    startFast(); placeAtDistance(72.f,18.f); tick(20);
    CHECK(w.state==3 && w.style==hurry.flags && w.speed==bits(40.f/3.6f) && !w.slows);
    CHECK(status().find("进站减速")!=std::string::npos);
    CHECK(w.hints==1 && w.n==2);
    placeAtDistance(8,10); tick(25); CHECK(w.n==2 && !w.slows);
    placeAtDistance(2,9); tick(66);
    CHECK(w.slows>2 && w.actual==0.f && w.taskKind==548 && note.find("已到达并停稳")!=std::string::npos);
    { auto n=w.n; tick(120); CHECK(w.n==n); }
    pass("approach reduces cruise, rolls to zero, confirms standstill and never restarts");
    startFast(); placeAtDistance(76,16); tick(20); w.wp.x+=1400; tick(30);
    CHECK(!w.slows && w.state==3 && w.speed==bits(80.f));
    pass("new waypoint cancels approach speed without braking");
    startFast(); placeAtDistance(20,7.f); tick(20); w.active=false; tick(70);
    CHECK(!w.slows && w.n==2 && w.state==3);
    placeAtDistance(1,6); tick(70);
    CHECK(w.slows && w.actual==0 && w.taskKind==548);
    pass("pin cleared at the gate keeps the original task until the actual destination");
    startFast(); w.active=false; tick(50); CHECK(!w.slows && w.taskKind==548);
    pass("removal far from the destination does not brake");
    mission(); hit(1); tick(25); w.at=w.routes[0].goal; w.at.x-=38.f; w.actual=12.f; tick(22);
    w.requestMode=3; w.state=0; tick(85);
    CHECK(w.n==2 && !w.slows && w.state==0);
    w.at.x=w.routes[0].goal.x-9.f; tick(24); CHECK(w.n==2 && !w.slows);
    w.at.x=w.routes[0].goal.x-1.f; tick(65);
    CHECK(w.taskKind==548 && w.slows && w.actual==0 && note.find("已到达并停稳")!=std::string::npos);
    pass("keep the original final turn at the mission gate, brake only inside");
    startFast(); placeAtDistance(33,12); w.state=0; w.taskKind=548; tick(85);
    CHECK((w.taskKind&2047)==482 && !w.slows && w.n==4 && w.state==3);
    placeAtDistance(1,6); tick(60); CHECK(w.taskKind==548 && w.slows && w.actual==0);
    pass("unintended release 33 m before destination recovers and continues to the pin");
    startFast(); w.requestMode=3; w.state=1; placeAtDistance(61,8);
    tick(140); CHECK(!w.slows && w.n==2 && !w.hints);
    placeAtDistance(11,6); tick(28); placeAtDistance(63,5); tick(40);
    CHECK(w.n==2 && w.state==1 && !w.slows);
    placeAtDistance(1,5); tick(65); CHECK(w.slows && w.taskKind==548);
    pass("manual destination behind a fence allows moving away and coming back through an entrance");
    startFast(); w.ignoreHint=true; placeAtDistance(68,15); tick(20);
    CHECK(w.speed==bits(80.f) && w.n==2 && w.hints==1);
    placeAtDistance(1,9); tick(60); CHECK(w.slows && w.taskKind==548);
    pass("optional speed hint ignored still permits stop without a replacement 482");
    startFast(); w.blip=true; w.length=480; placeAtDistance(1,8); tick(40);
    CHECK(!w.slows && w.n==2); w.length=3; tick(70); CHECK(w.slows && w.taskKind==548);
    pass("geometric proximity alone cannot end a longer GPS detour");
    startFast(); placeAtDistance(1,8); w.at.z+=18.f; tick(38);
    CHECK(!w.slows && w.n==2); w.at.z=w.wp.z; tick(60); CHECK(w.slows && w.taskKind==548);
    pass("an overpass is not the arrival floor");
    solo(); w.taskKind=548; w.wp.x=w.at.x+22; w.wp.y=w.at.y; hit(1); tick(18);
    CHECK(w.n==2 && w.state==3 && w.speed==bits(40.f/3.6f));
    pass("a short approach inside 100 m can be started without driving away first");
    startFast(); placeAtDistance(20,8); tick(20); w.active=false; tick(22);
    w.wp.x+=1200; w.active=true; tick(30);
    CHECK(w.n==4 && !w.slows && w.destination.x==w.wp.x && w.state==3);
    pass("new pin during final grace overrides the old target immediately");
    mission(); hit(1); tick(22); w.at=w.routes[0].goal; w.at.x-=25; tick(28);
    w.routes[0].valid=false; tick(68); CHECK(!w.slows && w.n==2);
    w.brake=.8f; tick(12); CHECK(w.taskKind==548 && !w.slows);
    pass("mission route disappearance at the gate keeps manual override available");
    startFast(); placeAtDistance(16,10); tick(15); w.active=false; tick(450);
    CHECK(!w.slows && w.taskKind==548 && w.n==3);
    pass("an expired destination is never resent during grace");
    startFast(); w.requestMode=3; w.state=0; tick(50);
    CHECK(w.state==3 && w.n==4 && !w.slows);
    pass("reapply a still-owned request with lost running mode on an open route");
    for(int i=0;i<10;++i) {
        startFast(); placeAtDistance(2,14); tick(5);
        CHECK(status().find("到站停车")!=std::string::npos);
        auto slow=w.slows;
        if(i==0) w.brake=.55f;
        if(i==1) trigger=.8f;
        if(i==2) w.stickX=.8f;
        if(i==3) hit(1);
        if(i==4) action("结束驾驶");
        if(i==5) w.driver=l;
        if(i==6) w.faded=true;
        if(i==7) w.taskKind=462;
        if(i==8) w.mission=12;
        if(i==9) w.airborne=true;
        tick(80); CHECK(w.slows==slow);
    }
    pass("all takeover inputs, new driver, cutscene, airborne and external tasks interrupt braking");
    for(int i=0;i<3;++i) {
        solo(); w.category=i==0?7:i==1?8:9; w.taskKind=i==2?550:549; w.model=i==2?302:301;
        w.actual=4.f; hit(1); tick(25); placeAtDistance(1,4); tick(65);
        CHECK(w.slows && w.actual==0 && w.taskKind==(i==2?550u:549u));
    }
    pass("same stop policy for motorcycles, bicycles and motor boats");
    for(int i: {1,5,12}) {
        solo(); w.category=i; w.taskKind=i==1?551:i==5?552:553;
        hit(1); tick(20); placeAtDistance(5,50); tick(60); CHECK(!w.slows && w.actual==50.f);
    }
    pass("aircraft and rail vehicles never get a forced forward-speed change");
    startFast(); placeAtDistance(2,8);
    for(int i=0;i<10 && status().find("到站停车")==std::string::npos;++i) tick();
    CHECK(status().find("到站停车")!=std::string::npos && !w.slows);
    w.at.x-=.8f; tick(2); CHECK(w.slows==1 && w.lastSlow<0);
    pass("slowing a reversing vehicle does not send it forward");
    startFast(); w.ignoreSpeed=true; placeAtDistance(2,14); tick(125);
    CHECK(w.actual==14 && note.find("未确认停稳")!=std::string::npos);
    pass("a vehicle that keeps moving is never reported as parked");
    startFast(); w.unavailable=id::SET_VEHICLE_FORWARD_SPEED; placeAtDistance(5,9); tick(28);
    CHECK(!w.slows && w.taskKind==548);
    pass("missing optional stop native leaves manual takeover intact");
    startFast(); w.preventRelease=true; placeAtDistance(2,12); tick(85);
    CHECK(!w.slows && w.state==3); w.preventRelease=false; hit(3); tick(30);
    CHECK(w.taskKind==548); pass("do not brake against a task that refused release");
    startFast(); w.actual=11; w.at.x=w.wp.x-400; w.at.y=w.wp.y; w.wp.x+=200;
    tick(70); CHECK(w.state==3 && !w.slows);
    pass("ordinary route changes stay in the original driving mode");
    startFast(); w.actual=8; tick(160); CHECK(w.reads>0); auto reads=w.reads; tick(400); CHECK(w.reads==reads);
    pass("no internal polling during stable driving");
}
} // namespace
int main(int argc,char** argv) {
    const bool reference=argc==2 && !strcmp(argv[1],"--reference-yield1");
    const bool reference4=argc==2 && !strcmp(argv[1],"--reference-yield4");
    CHECK(reference || reference4 || argc==1);
    const auto path=std::filesystem::absolute(L"..\\PartnerDrive.asi");
    const auto module=LoadLibraryExW(path.c_str(),nullptr,LOAD_LIBRARY_SEARCH_APPLICATION_DIR | LOAD_LIBRARY_SEARCH_SYSTEM32);
    CHECK(module);
    info=std::bit_cast<KeroseneAddonInfoFn>(GetProcAddress(module,"kerosene_addon_info"));
    init=std::bit_cast<KeroseneAddonInitFn>(GetProcAddress(module,"kerosene_addon_init"));
    shutdownAddon=std::bit_cast<KeroseneAddonShutdownFn>(GetProcAddress(module,"kerosene_addon_shutdown"));
    CHECK(info && init && shutdownAddon && GetProcAddress(module,"kerosene_addon_manifest"));
    std::puts("OFFLINE ONLY: actual ASI / simulated Kerosene host and mock ViceHook / synthetic events");
    for (const auto& pair:combinations) {
        if ((reference || reference4) && (pair.synthetic || pair.patch>2)) continue;
        tested=pair;
        w=World{}; items.clear(); keys.clear(); actions.clear(); note.clear();
        menuState=pageCount=shortcutRows=shortcutLinks=savedCount=0;
        pressed=0; trigger=0;
        configure();
        std::printf("Kerosene %s / ViceHook %06X / ABI 1.%u%s\n",host.kerosene_version,w.hookv,
                    host.abi_minor,pair.synthetic?" (synthetic)":"");
        if (reference) {
            KeroseneAddonInfoV1 about{};
            CHECK(info(&about)==KEROSENE_OK && !strcmp(about.version,"1.3.0-yield.1"));
        } else if (!reference4) {
            verify(); checkHandoff(); checkIgnition(); checkYield(); checkMovingGoal(); trafficTiming();
        }
        if (!reference) passingTrajectories(reference4);
        if (!reference4) trafficLoad(reference);
        shutdownAddon();
        CHECK(!logCalls && !w.unexpected);
    }
    FreeLibrary(module);
    std::printf("%d groups passed. No game process, no live evidence.\n",countTests);
}
