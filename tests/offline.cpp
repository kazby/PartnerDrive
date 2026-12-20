#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "mock.hpp"
#include "record_io.hpp"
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
    host.add_info=[](void*,U,const char*,const char*,KeroTextFn fn,void*)->U{onText=fn;return 1;};
    host.register_tick=[](void*,KeroTickFn cb,void*)->int{onTick=cb;return 0;};
    host.subscribe=[](void*,U kind,KeroEventFn cb,void*)->int{
        CHECK(kind==KEROSENE_EVENT_EFFECTS_OFF); onOff=cb; return 1;
    };
    host.log=[](void*,int,const char* msg){messages.emplace_back(msg);};
    host.notify=[](void*,const char* s){note=s;};
    host.get_state=[](void*)->U{return 0;};
    host.key_state=[](void*,U k)->U{return (k==pressed)?1u:0u;};
    host.pad_state=[](void*,KeroPadStateV1* out)->int{out->connected=1; out->right_trigger=trigger;return 0;};
    host.model_key=[](void*,const char* n)->Q{return !strcmp(n,"emerus")?key:(!strcmp(n,"furia")?altKey:0);};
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
    shutdownAddon(); w=World{}; actions.clear(); keys.clear(); note.clear(); messages.clear(); pressed=0; trigger=0;
    CHECK(init(&host)==0); CHECK(actions.size()==12 && keys.size()==4);
    tick();
}
U bits(float f) { return std::bit_cast<U>(f); }
void wander(U style=normal,float speed=12.0f,Ped p=j, Vehicle v=vehicle) {
    w.send(id::TASK_VEHICLE_DRIVE_WANDER,{p.a,p.b,v.a,v.b,bits(speed),style,1});
}
void style(U flags,Ped p=j) { w.send(id::SET_DRIVE_TASK_DRIVING_STYLE,{p.a,p.b,flags}); }
void setupPair(bool base=true) {
    action("准备原版采样"); CHECK(w.watches>0); w.me=l; w.mission=route;
    if (base) wander();
    tick(36);
    CHECK(status()=="请标记加速"); CHECK(w.n==0);
}
void signal(bool fast, bool task=false) {
    hit(0); tick(6);
    if (task) wander(fast?faster:normal,fast?26.f:12.f);
    else style(fast?faster:normal);
    tick(2);
    w.send(id::SET_DRIVE_TASK_MAX_CRUISE_SPEED,{j.a,j.b,bits(fast?35.f:14.f)});
    w.send(id::SET_DRIVE_TASK_CRUISE_SPEED,{j.a,j.b,bits(fast?26.f:12.f)});
    tick(34);
}
void learn(bool base=true,bool task=false) {
    setupPair(base);
    for (int i=0;i<4;++i) signal(i%2==0,task);
    CHECK(status()=="已载入样本" && w.n==0);
}
void solo(Ped p=l) { w.me=w.driver=p; w.front={}; w.count=0; w.mission=0; w.n=0; }
void start() { hit(1); tick(20); }
void verify(U i,Q expected,U value) {
    const auto& r=w.written[i];
    CHECK(r.id==expected && r.arg[0]==w.me.a && r.arg[1]==w.me.b && r.arg[2]==value);
}
void apiTests() {
    KeroseneAddonInfoV1 out{}; out.size=sizeof out;
    CHECK(info(&out)==0 && std::string(out.id)=="local.partnerdrive" && out.abi_minor==3);
    CHECK(init(nullptr)!=0);
    auto h=host; h.abi_minor=2; CHECK(init(&h)!=0);
    h=host; h.size=48; CHECK(init(&h)!=0);
    h=host; h.kerosene_minor=13; CHECK(init(&h)!=0);
    h=host; h.game_build++; CHECK(init(&h)!=0);
    w.hookv=0x1300; CHECK(init(&host)!=0);
    w=World{}; w.game++; CHECK(init(&host)!=0);
    w=World{}; w.story=false; CHECK(init(&host)!=0);
    w=World{}; w.unavailable=id::GET_ACTIVE_VEHICLE_MISSION_TYPE; CHECK(init(&host)!=0);
    pass("exact SDK, missing required native and version gates");
    reset(); tick(120); CHECK(w.n==0 && !w.watches);
    CHECK(!w.flowCalls && w.calls<150);
    start(); CHECK(w.n==0 && !w.watches);
    pass("no watchers while waiting without the paired passenger, empty profile cannot drive");
    action("检查当前座位与任务"); CHECK(note.find("双人主驾")!=std::string::npos && !w.n && !w.watches);
    w.me=l; action("检查当前座位与任务"); CHECK(note.find("双人副驾")!=std::string::npos && !w.n && !w.watches);
    solo(); action("检查当前座位与任务"); CHECK(note.find("单人驾驶位")!=std::string::npos && !w.n && !w.watches);
    CHECK(w.flowCalls==0);
    pass("independent read-only driver and mission preflight, no heap walk");
    reset(); w.badWatch=id::SET_DRIVE_TASK_DRIVING_STYLE;
    action("准备原版采样"); CHECK(status()=="待采样" && w.n==0);
    pass("incomplete watcher registration fails closed");
}
void viewTests() {
    for (int i=1;i<=4;++i) {
        reset(); w.view=i; w.me=l; w.passengerSeat=1; action("检查当前座位与任务");
        CHECK(w.reads>0 && !w.n && !w.unexpected);
        std::string want=i==1?"style=00804040 cruiseBits=41BA0000 cruise=23.250":
            i==2?"read_status=2":i==3?"read_status=7":"read_status=10";
        bool ok=false;
        for(auto& line:messages) if (line.find(want)!=std::string::npos) ok=true;
        CHECK(ok);
    }
    pass("read-only task fields, mismatched build bytes, wrong car and empty task slot");
}
void autoTests() {
    for (int seat:{1,2,4}) {
        reset(); w.me=l; w.passengerSeat=seat; w.mission=0;
        tick(60); CHECK(status()=="自动观察" && w.watches>0);
        style(faster); tick(20); action("检查当前座位与任务");
        CHECK(note.find("后排")!=std::string::npos && !w.n);
        hit(3);
    }
    pass("real lead in a non-front passenger seat, task zero remains diagnostic");
    reset(); w.me=l; w.passengerSeat=2; w.front=extra; tick(60);
    CHECK(!w.watches && !w.n);
    pass("mismatched rear seat occupant is not treated as the passenger lead");
    reset(); w.me=l; w.mission=9; tick(60); CHECK(status()=="自动采样");
    for (int k=0;k<4;++k) {
        wander(k%2?normal:faster,k%2?12.f:26.f);
        tick(82);
    }
    CHECK(status()=="等待确认顺序" && w.n==0);
    solo(); start(); CHECK(w.n==0);
    action("确认加减加减顺序"); CHECK(status()=="已载入样本" && w.n==0);
    start(); CHECK(w.n==1 && w.written[0].arg[5]==faster);
    hit(3);
    pass("no extra marking, four groups plus one semantic confirmation, no self-start");
    reset(); w.me=l; w.mission=7; tick(60); CHECK(status()=="自动观察");
    for (int k=0;k<4;++k) {wander(k%2?normal:faster); tick(82);}
    hit(3); action("确认加减加减顺序"); CHECK(!w.n && status()=="待采样");
    pass("unproven route is recorded for diagnosis only");
    reset(); w.me=l; w.mission=9; tick(60); style(faster); tick(82); style(normal); tick(82);
    style(normal); tick(82); CHECK(status()=="自动观察"); hit(3); CHECK(!w.n);
    pass("non-repeating automatic pattern disqualified");
    reset(); solo(); tick(2500); CHECK(!w.n && !w.watches); w.me=l; w.driver=j; w.front=l; w.count=1;
    tick(100); CHECK(!w.watches); action("自动采样"); tick(); CHECK(w.watches>0 && !w.n);
    pass("automatic observation times out and can be rearmed manually");
}
void observeTests() {
    reset(); solo(); action("仅观察原版调用"); hit(0); tick(5);
    wander(); w.mission=9; tick(910); CHECK(w.n==0 && status()=="待采样" && w.flowCalls==1);
    pass("solo control observation never qualifies as partner evidence, no periodic heap scans");
    reset(); w.me=l; w.mission=7; w.active=false; action("仅观察原版调用");
    CHECK(status()=="仅观察");
    hit(0); tick(7); style(normal,extra); style(faster);
    w.send(id::TASK_VEHICLE_DRIVE_TO_COORD,{j.a,j.b,vehicle.a,vehicle.b,0,0,0,0,0,0,0,0});
    w.mission=4; tick(10); hit(0); tick(7); style(normal);
    tick(910);
    auto logged=[](std::string part) { for (auto& s:messages) if (s.find(part)!=std::string::npos) return true; return false; };
    CHECK(w.n==0 && status()=="待采样" && logged("driver_calls=3 marks=2") && logged("mission=4") &&
          logged("TASK_VEHICLE_DRIVE_TO_COORD cells=12") && logged("PD1 count SET_DRIVE_TASK_DRIVING_STYLE 2"));
    pass("passive observation works outside GPS mission 9, never authorizes driving");
    reset(); w.me=l; w.badWatch=id::TASK_VEHICLE_CHASE;
    action("仅观察原版调用"); CHECK(status()=="仅观察" && logged("observer partial="));
    hit(3); action("准备原版采样"); CHECK(status()=="待采样" && !w.n);
    pass("partial observation cannot be promoted to capture");
    reset(); w.me=l; action("仅观察原版调用"); tick(3); w.driver=extra; tick();
    CHECK(!w.n && status()=="待采样");
    pass("passive observation ends on driver substitution");
}
void evidenceTests() {
    reset(); w.front=extra; action("准备原版采样"); CHECK(!w.watches);
    w.front=l; w.wanted=1; action("准备原版采样"); CHECK(!w.watches);
    w.wanted=0; w.free=false; action("准备原版采样"); CHECK(!w.watches);
    w.free=true; w.model=111; action("准备原版采样"); CHECK(!w.watches);
    pass("NPC, wanted, story and non-road contexts rejected");
    reset(); setupPair(); hit(0); tick(6); style(faster,extra); tick(160); CHECK(status()=="待采样" && !w.n);
    pass("other ped with same low cell ignored, no-event timeout");
    reset(); setupPair(); hit(0); tick(6);
    w.send(id::SET_DRIVE_TASK_DRIVING_STYLE,{j.a,j.b}); tick(); CHECK(status()=="待采样");
    pass("truncated arguments rejected");
    reset(); setupPair(); hit(0); tick(6);
    wander(faster,26.f,j,{vehicle.a,vehicle.b+1}); tick(); CHECK(status()=="待采样");
    pass("wrong second vehicle cell rejected");
    reset(); setupPair(); hit(0); tick(6);
    w.send(id::SET_DRIVE_TASK_CRUISE_SPEED,{j.a,j.b,bits(25.f)}); tick(35);
    CHECK(status()=="待采样" && !w.n);
    pass("speed-only sample rejected");
    reset(); setupPair(); signal(true); signal(false); signal(false);
    CHECK(status()=="待采样" && !w.n);
    pass("mismatching repeated edge rejected");
    reset(); setupPair(false); signal(true); signal(false); signal(true); signal(false);
    CHECK(status()=="待采样" && !w.n);
    pass("no native launch task means no invented launch");
    reset(); setupPair(); hit(0); tick(6); w.send(id::SET_DRIVER_AGGRESSIVENESS,{j.a,j.b,bits(1.f)}); tick();
    CHECK(status()=="待采样" && !w.n);
    pass("additional driver trait cannot be silently dropped");
    reset(); setupPair(); style(faster); tick(); CHECK(status()=="待采样" && !w.n);
    pass("unmarked driver changes invalidate the experiment");
    reset(); setupPair(); hit(0); tick(6);
    std::vector<std::thread> workers;
    for (int t=0;t<6;t++) workers.emplace_back([]{for(int i=0;i<5000;i++) style(faster);});
    for(auto& t:workers) t.join();
    tick(); CHECK(status()=="待采样" && !w.n);
    pass("concurrent observer storm is bounded and disqualified");
    reset(); setupPair(); hit(0); tick(6);
    w.me=j; w.front=l; w.driver=j; style(faster); tick(); CHECK(status()=="待采样" && !w.n);
    pass("a change of front-seat ownership invalidates the sample");
    reset(); setupPair(); hit(0); tick(6); w.wp.x+=100; style(faster); tick(); CHECK(status()=="待采样" && !w.n);
    pass("GPS retarget during sampling disqualifies it");
}
void driveTests() {
    reset(); learn(); CHECK(w.n==0); start(); CHECK(w.n==0);
    pass("two paired rounds qualify without mutation, passenger cannot start");
    solo(); w.count=1; start(); CHECK(!w.n); w.count=0;
    w.model=altKey; start(); CHECK(!w.n); w.model=key;
    w.mission=route; start(); CHECK(!w.n); w.mission=0;
    w.me=extra; w.driver=extra; start(); CHECK(!w.n);
    pass("rear passenger, different car model, occupied task or non-lead rejected");
    solo(); start(); CHECK(w.n==4 && status()=="单人加速");
    auto r=w.written[0];
    CHECK(r.id==id::TASK_VEHICLE_DRIVE_WANDER && r.n==7 && r.arg[0]==l.a && r.arg[1]==l.b &&
          r.arg[2]==w.car.a && r.arg[3]==w.car.b && r.arg[4]==bits(12.f) && r.arg[5]==normal && r.arg[6]==1);
    verify(1,id::SET_DRIVE_TASK_DRIVING_STYLE,faster);
    verify(2,id::SET_DRIVE_TASK_MAX_CRUISE_SPEED,bits(35.f));
    verify(3,id::SET_DRIVE_TASK_CRUISE_SPEED,bits(26.f));
    tick(100); CHECK(w.n==4);
    pass("seven-cell launch and ordered deltas rebound to the lone other lead; no forcing each frame");
    hit(2); tick(16); CHECK(status()=="单人普通" && w.n==7);
    verify(4,id::SET_DRIVE_TASK_DRIVING_STYLE,normal);
    verify(6,id::SET_DRIVE_TASK_CRUISE_SPEED,bits(12.f));
    hit(2); tick(16); CHECK(status()=="单人加速" && w.n==10);
    verify(7,id::SET_DRIVE_TASK_DRIVING_STYLE,faster);
    hit(3); tick(3); CHECK(w.n==11 && w.written[10].id==id::CLEAR_PED_TASKS);
    CHECK(!w.written[10].arg[2] && !w.written[10].arg[3]);
    pass("both transitions and a single non-immediate stop");
    solo(j); start(); pressed='W'; tick(); CHECK(w.n==5 && !w.mission); pressed=0;
    solo(); start(); trigger=.8f; tick(); CHECK(w.n==5 && !w.mission); trigger=0;
    pass("keyboard and controller take over on the next tick");
    solo(); start(); w.active=false; tick(); CHECK(w.n==5 && !w.mission); w.active=true;
    solo(); start(); w.at=w.wp; tick(); CHECK(w.n==5 && !w.mission); w.at={10,20,8};
    solo(); start(); w.wanted=1; tick(); CHECK(w.n==5 && !w.mission); w.wanted=0;
    pass("GPS loss, arrival and wanted changes stop replay");
    solo(); start(); w.driver=extra; tick(); CHECK(w.n==4 && status()=="已载入样本");
    solo(); start(); w.car={vehicle.a,999}; tick(); CHECK(w.n==4); w.car=vehicle;
    solo(); start(); w.dead=true; tick(); CHECK(w.n==4); w.dead=false;
    pass("seat, vehicle or protagonist loss does not clear a replacement ped");
    solo(); start(); w.mission=4; tick(); CHECK(w.n==4 && w.mission==4);
    solo(); start(); style(normal,l); tick(); CHECK(w.n==4 && status()=="已载入样本");
    pass("foreign mission or game-script takeover is not cleared");
    solo(); start(); onOff(nullptr,nullptr); CHECK(w.n==5 && !w.mission);
    solo(); start(); shutdownAddon(); CHECK(w.n==5 && !w.mission);
    style(faster,l); CHECK(w.n==5);
    pass("all effects off and addon shutdown release ownership, late callbacks stay inert");
    reset(); learn(); solo(); w.react=false; start(); tick(26);
    CHECK(w.n==2 && w.written[1].id==id::CLEAR_PED_TASKS);
    pass("unconfirmed initial task never receives a faster delta");
    solo(); w.react=true; start(); tick(910); CHECK(w.n==5 && !w.mission);
    pass("no GPS progress stops, no coordinate or forced-speed fallback");
    solo(); start(); const auto previous=w.flowCalls; tick(265); CHECK(w.flowCalls==previous);
    w.free=false; tick(22); CHECK(w.n==5 && !w.mission && w.flowCalls==previous+1);
    pass("periodic story guard throttled, closes on changed flow");
    reset(); learn(false,true); solo(); start(); CHECK(w.n==3 && w.written[0].arg[5]==faster);
    verify(1,id::SET_DRIVE_TASK_MAX_CRUISE_SPEED,bits(35.f));
    action("切换普通和加速"); tick(15); CHECK(w.n==6 && w.written[3].arg[5]==normal);
    pass("full observed task on each edge requires no invented baseline");
}
void formatTests() {
    Recording r;
    r.profile.car=key;
    for (int i=0;i<4;i++) CHECK(r.profile.edge[i].append({Wander,bits(20.f),i%2?normal:faster,1,0}));
    r.check=r.checksum(); CHECK(r.intact());
    alignas(Recording) unsigned char raw[sizeof r]{};
    std::memcpy(raw,&r,sizeof r); Recording copy{};
    std::memcpy(&copy,raw,sizeof r); CHECK(copy.intact());
    for (size_t i=0;i<sizeof raw;i++) {
        raw[i]^=1; std::memcpy(&copy,raw,sizeof copy); CHECK(!copy.intact()); raw[i]^=1;
    }
    pass("exact recording round trip and every one-byte corruption rejected");
    const auto dir=std::filesystem::current_path()/("io-"+std::to_string(GetCurrentProcessId())+"-"+std::to_string(GetTickCount64()));
    CHECK(!std::filesystem::exists(dir));
    Profile fromDisk{};
    CHECK(!recordIn(dir.c_str(),fromDisk,key,false) && !std::filesystem::exists(dir));
    CHECK(!recordIn(dir.c_str(),fromDisk,key,true));
    CHECK(recordIn(dir.c_str(),r.profile,key,true));
    CHECK(!recordIn(dir.c_str(),r.profile,key,true));
    CHECK(!recordIn(dir.c_str(),fromDisk,altKey,false));
    CHECK(recordIn(dir.c_str(),fromDisk,key,false) && !fromDisk.check());
    CHECK(fromDisk.car==key && fromDisk.edge[0].style()==faster);
    CHECK(std::filesystem::file_size(dir/L"1122334455667788.kpd")==sizeof(Recording));
    pass("isolated file read and write, create-new only and wrong model refused");
    auto bad=[&](Profile p) { Recording b{}; b.profile=p; b.check=b.checksum(); CHECK(!b.intact()); };
    auto p=r.profile; p.edge[0].n=0xffffffffu; bad(p);
    p=r.profile; p.edge[0].data[0].op=31; bad(p);
    p=r.profile; p.game++; bad(p);
    p=r.profile; p.edge[0].data[0].value=bits(std::numeric_limits<float>::quiet_NaN()); bad(p);
    p=r.profile; p.edge[0].data[0].value=bits(999.f); bad(p);
    p=r.profile; p.edge[0].data[0].flags=0; bad(p);
    p=r.profile; p.edge[0]=p.edge[1]; p.edge[2]=p.edge[3]; bad(p);
    p=r.profile; p.edge[0].data[0].option=3; bad(p);
    pass("even with recomputed checksum, illegal native kinds, speeds, flags and counts fail");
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
    configure(); apiTests(); viewTests(); autoTests(); observeTests(); evidenceTests(); driveTests(); formatTests();
    shutdownAddon(); FreeLibrary(module);
    std::printf("%d groups passed. No game process, no live evidence.\n",countTests);
}
