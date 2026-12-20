#pragma once
#include "task_read.hpp"
#include <atomic>

namespace pd {
// Only when the user enables observation. Vendor callbacks may run off-thread.
// Copy a filtered event in a try-lock. All script calls and logging stay on tick.
namespace pairedtrace {
constexpr Q secondary=0xF5A0B2E8145DF7E1ULL, pedClear=0xE9500D321E10C3EDULL;
constexpr Q cruise=0x82CE26F7A3647B42ULL, style=0x827750982531E41CULL;
struct Event { Q id{},a[10]{}; LARGE_INTEGER stamp{}; U frame{}; };
inline std::atomic_flag busy=ATOMIC_FLAG_INIT;
inline std::atomic<U> frame{};
inline Vehicle boat{};
inline Ped pilot{};
inline Event events[16]{};
inline int count{};
inline bool installed{};
inline void watch(Q value,const Q* args,int n,const Q*) {
    const bool route=value==id::VESSEL_543;
    const bool vessel=value==id::CLEAR_VEHICLE || value==secondary;
    const bool who=value==pedClear || value==cruise || value==style;
    const int cells=route?10:vessel?2:value==pedClear?4:3;
    if ((!route && !vessel && !who) || n!=cells || !args ||
        busy.test_and_set(std::memory_order_acquire)) return;
    const int offset=route?2:0;
    const auto ref=who?pilot:boat;
    if (ref.valid() && args[offset]==ref.a && args[offset+1]==ref.b && count<16) {
        auto& e=events[count++];
        QueryPerformanceCounter(&e.stamp);
        e.frame=frame.load(std::memory_order_relaxed); e.id=value;
        std::memcpy(e.a,args,sizeof(Q)*size_t(n));
    }
    busy.clear(std::memory_order_release);
}
inline void reset() {
    if (busy.test_and_set(std::memory_order_acquire)) return;
    boat={}; pilot={}; count=0;
    busy.clear(std::memory_order_release);
}
inline bool drain(const Scene& s) {
    if (!installed) {
        installed=true;
        for (Q nativeId:{id::VESSEL_543,id::CLEAR_VEHICLE,secondary,pedClear,cruise,style}) {
            const auto ok=nativeWatch(nativeId,watch);
            log("PD7 watch=%016llX ok=%d",nativeId,int(ok));
        }
    }
    Event copy[16]{};
    if (busy.test_and_set(std::memory_order_acquire)) return false;
    int n=boat==s.car && pilot==s.driver?count:0;
    for (int i=0;i<n;++i) copy[i]=events[i];
    count=0; boat=s.car; pilot=s.driver;
    busy.clear(std::memory_order_release);
    LARGE_INTEGER freq{};
    QueryPerformanceFrequency(&freq);
    for (int i=0;i<n;++i) {
        auto& e=copy[i]; const auto* a=e.a;
        double ms=double(e.stamp.QuadPart)/double(freq.QuadPart)*1000.;
        if (e.id!=id::VESSEL_543) {
            log("PD7 other native=%016llX frame=%u stamp=%.3f",e.id,e.frame,ms); continue;
        }
        Ped p{a[0],a[1]}; Vector3 targetPos{};
        std::memcpy(&targetPos,a+4,sizeof targetPos);
        log("PD7 original native=%016llX frame=%u stamp=%.3f driver=%d speed=%.4f style=%08X p5=%.4f flags=%u deltaWP=%.1f dz=%.3f",
            e.id,e.frame,ms,int(p==s.driver),std::bit_cast<float>(U(a[6])),
            U(a[7]),std::bit_cast<float>(U(a[8])),U(a[9]),s.left>0?dist(s.wp,targetPos):-1.f,targetPos.z-s.wp.z);
    }
    return n>0;
}
}
enum Mode { Idle, Coasting, Checking, Driving, Releasing };
// Heading and displacement are read through the public SDK only. The sign of
// travel is estimated over a short window; no forces or input events are sent.
struct BoatMotion {
    Vector3 startPos{}, bow{};
    U since{}, lastTurn{}, lastLog{};
    bool initialized{}, reversing{}, valid{};
    float along{}, headingError{}, turn{};
    void update(const Scene& s,U now) {
        if (initialized && now-since<650) return;
        auto f=invoke<Vector3>(id::GET_ENTITY_FORWARD_VECTOR,s.car);
        const auto len=std::hypot(f.x,f.y);
        if (!std::isfinite(len) || len<0.25f || len>1.1f) { initialized=valid=reversing=false; return; }
        f.x/=len; f.y/=len;
        if (initialized && now-since<=2000) {
            const auto dt=0.001f*float(now-since);
            const float dx=s.pos.x-startPos.x,dy=s.pos.y-startPos.y;
            const float moved=std::hypot(dx,dy);
            const float rate=moved/dt;
            turn=std::acos(std::clamp(bow.x*f.x+bow.y*f.y,-1.f,1.f))*57.29578f;
            headingError=std::acos(std::clamp(((s.wp.x-s.pos.x)*f.x+(s.wp.y-s.pos.y)*f.y)/s.left,-1.f,1.f))*57.29578f;
            const bool reverseBefore=reversing;
            valid=std::isfinite(rate) && std::isfinite(turn) && std::isfinite(headingError) && rate<105.f && turn<90.f;
            const auto mx=bow.x+f.x,my=bow.y+f.y;
            along=valid?(dx*mx+dy*my)/(dt*std::max(0.1f,std::hypot(mx,my))):0;
            reversing=valid && along<-.45f && along<-.4f*rate;
            if (valid && (reversing || turn>5.f)) lastTurn=now;
            if (now-lastLog>=3000 || reverseBefore!=reversing) {
                log("PD7 course valid=%d along=%.2f reverse=%d turn=%.1f angleToPin=%.1f speed=%.2f left=%.1f",
                    int(valid),along,int(reversing),turn,headingError,s.speed,s.left);
                lastLog=now;
            }
        } else valid=reversing=false;
        since=now; startPos=s.pos; bow=f; initialized=true;
    }
    bool maneuver(U now) const { return lastTurn && now-lastTurn<18000; }
};
struct Controller {
    Mode mode{};
    bool fast{}, watching{}, paired{}, padHeld{}, requested{}, fireQuery{}, driveByQuery{}, r1{}, shot{};
    U now{}, due{}, lastScene{}, lastPad{}, checks{}, verifyAt{}, actAt{}, testStep{}, lastLog{}, noProgress{}, releases{};
    Q model{};
    Kind kind=Kind::Unknown;
    U coastAt{};
    bool pendingFast{}, pendingTrial{}, movingSeen{};
    U lastShot{}, lastRecovery{}, recoveries{}, lastR1{}, stuckSince{};
    bool recoveryArmed{};
    Path path{Path::Road};
    BoatMotion motion{}; bool headingAvailable{};
    bool isCycle() const { return path==Path::Bicycle; }
    float bicycleLimit{}, previousPitch{};
    U lastStep{}, lastAttitude{}, lastPitchLog{};
    bool easing{};
    bool boatTask() const { return path==Path::Boat; }
    bool classRoute() const { return path==Path::ByClass; }
    U expectedType() const { return boatTask()?vesselType:taskType; }
    bool owns(const driveview::Snapshot& a) const {
        if (a.code || a.type()!=expectedType()) return false;
        if (!boatTask()) return true;
        // Do not cancel or retarget a different 543 that has taken over the boat.
        return a.boatMatches(issued,wp) || (mode==Checking && a.boatMatches(desired(false),wp));
    }
    bool stillOurs() const {
        if (!boatTask()) return active482(car);
        return owns(driveview::sample(driver,car)) && sameDriver(driver,car);
    }
    float closest{};
    bool custom{}, dirty{}, overridden{}, originalOnly{};
    int kmh[2]{126,288};
    Setting issued{};
    U editAt{};
    void edit() { dirty=true; editAt=now+350; if (!testStep) originalOnly=false; }
    float bicycleTarget(bool accelerated) const {
        // Class 8 was observed pitching over on a road-car command. Keep the
        // real driving interface and style with a reduced, staged target only.
        const float wanted=custom && !originalOnly ? float(kmh[accelerated?1:0])/3.6f : (accelerated?5.f:3.f);
        return std::min(6.f,wanted);
    }
    Setting desired(bool accelerated) const {
        Setting t=boatTask()?(accelerated?sailFast:sail):target(accelerated);
        if (classRoute()) t.mode=2;
        if (custom && !originalOnly) t.speed=float(kmh[accelerated?1:0])/3.6f;
        if (isCycle()) {
            t.speed=std::min(bicycleTarget(accelerated),bicycleLimit);
            // The class-8 normal request alone stayed in state 0. Use the
            // confirmed running branch for riding and vary only cruise speed.
            if (!accelerated) { t.flags=hurry.flags; t.mode=3; }
        }
        return t;
    }
    const char* player="";
    Ped driver{};
    Vehicle car{};
    Vector3 wp{};
    void tell(const char* msg) {
        api->notify(ctx(),msg); log("PD5 %s",msg);
    }
    void idle() {
        mode=Idle; easing=false; testStep=0; requested=false; driver={}; car={}; due=now+2000;
        padHeld=r1=shot=recoveryArmed=false; lastShot=lastRecovery=recoveries=lastR1=stuckSince=0;
    }
    void confirmRelease() {
        if (!sameDriver(driver,car)) { idle(); return; }
        auto a=driveview::sample(driver,car);
        const bool active=active482(car);
        log("PD5 releaseCheck code=%d type=%u has482=%d attempts=%u actual=%.2f",
            a.code,a.type(),int(active),releases,invoke<float>(id::GET_ENTITY_SPEED,car));
        if ((a.code==10 || (a.code==0 && a.type()!=expectedType())) && (boatTask() || !active)) {
            const bool manualNow=a.code==10 || a.playerControlled();
            idle(); return tell(manualNow?"搭档任务已解除，请自行制动":"车辆已有其他任务，停止干预");
        }
        if (releases<2 && (owns(a) || (!boatTask() && active)) && sameDriver(driver,car)) {
            invoke<void>(id::CLEAR_VEHICLE,car); ++releases; due=now+600; return;
        }
        due=now+2000;
        if (releases<3) { releases=3; tell("未确认解除，请按结束驾驶重试"); }
    }
    void stop(const char* why) {
        if (mode==Coasting) { idle(); if (why) tell("已取消交接"); return; }
        if (mode==Idle) { if (why) tell("当前没有本插件启动的任务"); return; }
        if (why) log("PD5 stop reason=%s",why);
        if (!sameDriver(driver,car)) {
            idle(); if (why) tell("已离开原驾驶位"); return;
        }
        // The real script called this with the vehicle in the character-switch trace.
        // A fresh type check is used when the script's 482 predicate is not available.
        bool active=boatTask()?stillOurs():active482(car);
        if (!active && !boatTask()) active=owns(driveview::sample(driver,car));
        if (!active && boatTask()) {
            const auto a=driveview::sample(driver,car);
            if (!a.code && a.type()==vesselType && !owns(a)) {
                idle(); if (why) tell("船只任务已被替换，停止干预");
                return;
            }
        }
        releases=0;
        if (active) {
            invoke<void>(id::CLEAR_VEHICLE,car); ++releases;
            log("PD5 release native=%016llX sameDriver=1",id::CLEAR_VEHICLE);
        }
        mode=Releasing; due=now+400; testStep=0; requested=false;
    }
    void send(bool route) {
        const auto t=desired(fast);
        // On a route change the game sends mode 2 at the new pin, then mode 3
        // in the same frame to retain hurry. A pure speed change is one call.
        if (boatTask()) {
            if (route && fast) boatCommand(driver,car,wp,desired(false));
            boatCommand(driver,car,wp,t);
        } else {
            if (route && isCycle()) command(car,wp,Setting{ordinary.flags,std::min(bicycleLimit,2.f),2});
            else if (route && fast && !classRoute()) command(car,wp,desired(false));
            command(car,wp,t);
        }
        issued=t; dirty=false; overridden=custom && !originalOnly;
        mode=Checking; verifyAt=now; due=now+350; checks=0; requested=false;
    }
    bool onWater() const { return boatTask() || kind==Kind::Boat || kind==Kind::Water; }
    bool inAirClass() const { return kind==Kind::Plane || kind==Kind::Rotor; }
    void start(bool accelerate=true,bool test=false) {
        if (mode==Releasing) return tell("正在交还控制");
        if (mode!=Idle) return stop("再次按下启动键");
        Scene s{};
        if (auto reason=s.read()) return tell(reason);
        path=Path::Road;
        kind=classify(s.model,s.driver);
        log("PD5 preflight model=%016llX driver=%d count=%d mission=%u vehicle=%s left=%.0f",
             s.model,int(s.me==s.driver),s.passengers,s.mission,kindName(kind),s.left);
        log("PD5 controlled=%s atWheel=%d passengers=%d",s.name(),int(s.atWheel()),s.passengers);
        if (!s.atWheel()) return tell("请让当前操控角色坐在驾驶位");
        if (!s.model) return tell("无法识别当前载具引用");
        if (s.left<100.f) return tell(onWater()?"请选择至少 100 米外的水面路点":"请选择至少 100 米外的路点");
        if (s.mission || manual(true)) return tell("请松开刹车和转向，先停用其他驾驶任务");
        if (manual()) {
            // Stay under human control until gas-up. Nothing is issued in this state.
            mode=Coasting; coastAt=now; driver=s.driver; car=s.car; wp=s.wp;
            pendingFast=accelerate; pendingTrial=test; return tell("松开油门交给搭档驾驶 · 刹车或转向取消");
        }
        if (!freeRoam()) return tell("未确认自由活动，请稍后重试");
        const auto a=driveview::sample(s.driver,s.car);
        driveview::report("before",s,a,now);
        if (!a.playerControlled() && !(a.code==10 && a.manual))
            return tell(a.code?"本车任务状态无法确认，未启动":"已有车辆任务，未接管");
        if (active482(s.car) || !sameDriver(s.driver,s.car) || manual()) return tell("驾驶状态变动，未启动");
        path=originalPath(a.category);
        kind=classKind(a.category,kind);
        if (isCycle()) {
            kind=Kind::Cycle;
            if (!nativeExists(id::GET_ENTITY_FORWARD_VECTOR)) return tell("缺少车头方向查询，无法试骑");
            const auto f=invoke<Vector3>(id::GET_ENTITY_FORWARD_VECTOR,s.car);
            if (!std::isfinite(f.z) || std::hypot(f.x,f.y)<.8f || std::abs(f.z)>.24f)
                return tell("请在较平缓的路段试骑");
            previousPitch=f.z; lastStep=lastAttitude=now;
            bicycleLimit=std::clamp(s.speed+.45f,1.7f,6.f); easing=false;
            log("PD8 cycle begin pitchZ=%.3f cap=%.2f actual=%.2f",f.z,bicycleLimit,s.speed);
        } else if (boatTask()) {
            if (!nativeExists(id::VESSEL_543)) return tell("此版本缺少船只搭档接口");
            if (kind!=Kind::Boat && kind!=Kind::Water) kind=Kind::Water;
        }
        log("PD5 routing class=%u variant=%s",a.category,isCycle()?"cycle-482":boatTask()?"boat-543":classRoute()?"vehicle-mode-2":"road-2-3");
        if (onWater() || inAirClass()) {
            const int wet=nativeExists(id::WATER_CONTACT)?invoke<BOOL>(id::WATER_CONTACT,s.car):-1;
            const bool engine=(kind==Kind::Boat || inAirClass()) && nativeExists(id::START_ENGINE);
            // As in the reference host for boats and aircraft. No speed/force write.
            if (engine) invoke<void>(id::START_ENGINE,s.car,TRUE,TRUE,FALSE);
            log("PD5 vehicleCheck kind=%s wet=%d requestEngine=%d",kindName(kind),wet,int(engine));
        }
        motion={}; headingAvailable=boatTask() && nativeExists(id::GET_ENTITY_FORWARD_VECTOR);
        pairedtrace::reset(); movingSeen=false;
        player=s.name(); driver=s.driver; car=s.car; wp=s.wp; model=s.model; fast=accelerate; paired=false;
        closest=s.left; noProgress=0; lastScene=lastLog=now;
        originalOnly=test; testStep=test?1u:0u; padHeld=r1=shot=false; lastPad=now;
        send(true);
        char message[160]{};
        snprintf(message,sizeof message,"%s主驾 · %s · 乘客 %d · %s",player,kindName(kind),s.passengers,test?"试驾将自动加速、普通、加速":"正在核对车辆任务");
        tell(message);
    }
    void change() {
        if (mode!=Driving) return tell("请先启动并等待任务核对");
        testStep=0; originalOnly=false; requested=true;
    }
    U snapshotAt{};
    const char* lastObserveError{};
    void observe() {
        if (!watching || now<due) return;
        due=now+2200;
        Scene s{};
        auto err=s.read(true);
        if (!err && (!s.pair() || !live(s.driver))) err="等待搭档驾驶";
        if (err) {
            if (!lastObserveError || std::strcmp(lastObserveError,err)) {
                log("PD6 observing %s",err);
                if (paired) tell("观察已暂停");
            }
            pairedtrace::reset(); lastObserveError=err; paired=false; return;
        }
        lastObserveError=nullptr;
        if (!paired) {
            log("PD3 pair passengerSlot=%d driver=other model=%016llX deck=%d",s.passengerSlot,s.model,int(s.deck));
            tell(s.deck?"已识别甲板 · 只读观察搭档":"已识别乘客 · 只读观察搭档");
        }
        if (!paired) { snapshotAt=0; motion={}; }
        paired=true; due=now+4300;
        if (s.deck || classify(s.model,s.driver)==Kind::Boat) {
            due=now+720;
            const bool event=pairedtrace::drain(s);
            if (s.left>20.f && nativeExists(id::GET_ENTITY_FORWARD_VECTOR)) motion.update(s,now);
            if (now<snapshotAt && !event) return;
            snapshotAt=now+4800;
        } else pairedtrace::reset();
        auto a=driveview::sample(s.driver,s.car);
        driveview::report("pair",s,a,now);
    }
    void pad() {
        KeroPadStateV1 s{}; s.size=sizeof s;
        if (api->pad_state(ctx(),&s)!=KEROSENE_OK || !s.connected) { padHeld=false; return; }
        const bool fire=((s.buttons|s.pressed)&KEROSENE_PAD_RB)!=0;
        if (fire && !r1) log("PD5 R1 held during mode=%d",int(mode));
        if (fire) lastR1=now;
        r1=fire;
        const bool held=(s.buttons&KEROSENE_PAD_RIGHT) && ((s.buttons|s.pressed)&KEROSENE_PAD_X);
        if (held && !padHeld && mode==Driving && now-lastPad>600 &&
            !(api->get_state(ctx())&KEROSENE_STATE_MENU_OPEN)) { lastPad=now; change(); }
        padHeld=held;
    }
    // A confirmed drive-by can end 482 several seconds after the shot.
    // Never resume after manual control, route deletion, substitution, or a different task.
    bool resumeAfterShot(const Scene& s) {
        if (!recoveryArmed || now-lastShot>10000 || s.mission!=0 || s.left<65.f ||
            s.driver!=driver || s.me!=driver || s.car!=car || dist(s.wp,wp)>3.f ||
            manual() || (api->get_state(ctx())&KEROSENE_STATE_CLEAN_MODE)) return false;
        auto cur=driveview::sample(driver,car);
        if (!cur.playerControlled() || !sameDriver(driver,car) || active482(car) || manual()) return false;
        if (now-lastRecovery>=20000) recoveries=0;
        if (recoveries>=2 || (lastRecovery && now-lastRecovery<1800)) return false;
        ++recoveries; lastRecovery=now; recoveryArmed=false;
        log("PD5 resumeAfterShot age=%u vehicle=%s previousType=%u retry=%u",now-lastShot,kindName(kind),cur.type(),recoveries);
        send(true); return true;
    }
    void tick(double dt) {
        if (!std::isfinite(dt) || dt<0) dt=0;
        now+=U(std::clamp(dt*1000.+.5,1.,1000.));
        if (mode==Idle) {
            if (watching) pairedtrace::frame.fetch_add(1,std::memory_order_relaxed);
            return observe();
        }
        if (mode==Coasting) {
            if (manual(true) || now-coastAt>5000 || !sameDriver(driver,car) ||
                !invoke<BOOL>(id::IS_WAYPOINT_ACTIVE) || dist(wp,invoke<Vector3>(id::_GET_WAYPOINT_COORDS))>3.f)
                return stop("取消交接");
            if (manual()) return;
            mode=Idle;
            return start(pendingFast,pendingTrial);
        }
        if (mode==Releasing) { if (now>=due) confirmRelease(); return; }
        if (manual()) return stop("驾驶键或手柄接管");
        if (isCycle()) {
            if (!sameDriver(driver,car)) return stop("离开骑行位");
            const auto f=invoke<Vector3>(id::GET_ENTITY_FORWARD_VECTOR,car);
            const float rise=f.z-previousPitch;
            const bool lift=!std::isfinite(f.z) || std::abs(f.z)>.29f || (f.z>.105f && rise>.065f);
            if (now-lastPitchLog>=700 || lift) {
                lastPitchLog=now;
                const float actual=invoke<float>(id::GET_ENTITY_SPEED,car);
                log("PD8 cycle z=%.3f rise=%.3f lift=%d actual=%.2f target=%.2f", f.z,rise,int(lift),actual,issued.speed);
            }
            if (now-lastAttitude>=240) { previousPitch=f.z; lastAttitude=now; }
            if (lift) {
                tell("车头抬起或坡度过大，请接管");
                return stop("自行车俯仰保护");
            }
        }
        pad();
        // Read-only input and shooting state. Never issue weapon or firing commands.
        if (fireQuery && invoke<Ped>(id::PLAYER_PED_ID)==driver && live(driver)) {
            bool firing=invoke<BOOL>(id::IS_PED_SHOOTING,driver)!=0;
            if (firing) { lastShot=now; recoveryArmed=true; }
            if (firing && !shot && sameDriver(driver,car)) {
                log("PD5 shooting=1 R1=%d driveby=%d has482=%d state=%d actual=%.2f sinceR1=%u",
                    int(r1),driveByQuery?invoke<BOOL>(id::IS_PED_DOING_DRIVEBY,driver):-1,int(active482(car)),
                    state482(car),invoke<float>(id::GET_ENTITY_SPEED,car),lastR1?now-lastR1:0u);
            }
            shot=firing;
        }
        const bool automatic=mode==Driving && testStep && now>=actAt;
        const bool update=mode==Driving && !originalOnly && dirty && now>=editAt;
        const bool ramp=isCycle() && mode==Driving && !requested && !automatic && !update &&
            now-lastStep>=1400 && issued.speed+.02f<bicycleTarget(fast);
        const bool changing=automatic || requested || update;
        if (now<due && now-lastScene<175 && !changing) return;
        Scene s{};
        if (const char* msg=s.read(false,true)) return stop(msg);
        if (s.me!=driver || s.driver!=driver || s.car!=car || s.model!=model)
            return stop("车辆或司机改变");
        const auto delta=std::min(now-lastScene,500u); lastScene=now;
        const auto moved=dist(s.wp,wp);
        if (s.left<closest-(boatTask()?8.f:15.f)) { closest=s.left; noProgress=0; }
        else if (boatTask() || isCycle() || s.speed>3.f) noProgress+=delta;
        if (moved>3.f) {
            if (!stillOurs()) return stop("原任务已离开，未改道");
            wp=s.wp; closest=s.left; noProgress=0; motion={}; stuckSince=0;
            log("PD5 reroute shift=%.1f remaining=%.1f fast=%d",moved,s.left,int(fast));
            send(true); return tell("已更新路点，正在核对");
        }
        if (headingAvailable) motion.update(s,now);
        if (s.speed>2.f && !movingSeen && mode==Driving) {
            movingSeen=true;
            log("PD5 motion kind=%s speed=%.2f remaining=%.1f baselineConfirmed=%d",kindName(kind),s.speed,s.left,int(boatTask() || active482(car)));
        }
        if (s.speed>=0.8f || (boatTask() && motion.maneuver(now))) stuckSince=0;
        else if (!stuckSince) stuckSince=now;
        else if (now-stuckSince>(onWater() || inAirClass()?12000u:kind==Kind::Road?90000u:45000u)) {
            tell("原版任务未推动载具，正在交还控制"); return stop("原版任务未推动载具");
        }
        const U maxWait=boatTask()?(motion.maneuver(now)?90000u:45000u):inAirClass()?20000u:60000u;
        if (noProgress>maxWait || (closest<50.f && s.left>closest+30.f))
            return stop("路线长时间无进展或已过终点");
        if (now<due && !changing && !ramp) return;
        driveview::Snapshot a{};
        if (boatTask() || mode==Checking) a=driveview::sample(driver,car);
        const auto has=boatTask()?owns(a):active482(car);
        const auto state=boatTask()?0:state482(car);
        if (mode==Checking) {
            driveview::report("verify",s,a,now);
            if (boatTask()) log("PD6 checked has543=%d type=%u",int(has),a.type());
            else log("PD5 checked has482=%d nativeState=%d",int(has),state);
            const bool matches=boatTask()?a.boatMatches(issued,wp):a.matches(issued);
            if (!matches || !has || state!=issued.mode) {
                due=now+500;
                if (now-verifyAt>=3000) { tell("未确认原版搭档任务，结束尝试"); return stop("本车任务与原版不匹配"); }
                return;
            }
            mode=Driving;
            if (!easing) actAt=now+6000;
            const bool silent=easing; easing=false;
            const bool complete=testStep==3;
            if (complete) { testStep=0; dirty=false; }
            log("PD5 match fast=%d custom=%d test=%u complete=%d type=%u actual=%.2f remaining=%.0f",int(fast),int(overridden),testStep,int(complete),a.type(),s.speed,s.left);
            char msg[200]{};
            snprintf(msg,sizeof msg,"%s%s档 · %s目标 %.0f km/h · 任务已核对",
                complete?"试驾完成，保持":testStep?"试驾中 · ":"",fast?(boatTask()?"船只加速":classRoute()?"模式 2 加速适配":"加速"):(boatTask()?"船只普通":"普通"),
                overridden?"自定义":"原版",issued.speed*3.6f);
            if (isCycle()) {
                snprintf(msg,sizeof msg,"自行车 · %s档 · 渐进目标 %.1f km/h",fast?"加速":"普通",bicycleTarget(fast)*3.6f);
            }
            if (!silent) tell(msg);
        } else if (!has || state!=issued.mode) {
            if (boatTask()) log("PD6 changed type=%u read=%d mission=%u",a.type(),a.code,s.mission);
            else log("PD5 changed has482=%d nativeState=%d mission=%u",int(has),state,s.mission);
            if (!has && resumeAfterShot(s)) return;
            if (++checks<3) { due=now+250; return; }
            return stop("原车辆任务改变");
        } else if (ramp && !changing) {
            lastStep=now;
            if (s.speed>=issued.speed*.65f && previousPitch<.095f) {
                bicycleLimit=std::min(bicycleTarget(fast),issued.speed+1.1f);
                easing=true; send(false); return;
            }
        } else if (changing) {
            if (automatic) ++testStep;
            if (automatic || requested) fast=!fast;
            if (isCycle()) {
                bicycleLimit=std::max(1.7f,std::min({bicycleTarget(fast),issued.speed+1.f,s.speed+.75f}));
                lastStep=now;
            }
            const auto x=desired(fast);
            if (x.flags!=issued.flags || x.bits()!=issued.bits()) { send(false); return; }
            if (automatic) {
                actAt=now+6000;
                if (testStep==3) testStep=0;
            }
            requested=dirty=false; overridden=custom && !originalOnly;
        }
        if (now-lastLog>=3500) {
            lastLog=now;
            if (boatTask()) log("PD6 driving type=%u actual=%.2f remaining=%.1f n=%d",a.type(),s.speed,s.left,s.passengers);
            else log("PD5 driving state=%d actual=%.2f remaining=%.1f waypoint=1 n=%d",state,s.speed,s.left,s.passengers);
        }
        checks=0; due=now+(boatTask()?3800u:recoveryArmed && now-lastShot<10000?180u:750u);
    }
};
} // namespace pd
