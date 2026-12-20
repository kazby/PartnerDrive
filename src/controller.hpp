#pragma once
#include "task_read.hpp"

namespace pd {
enum Mode { Idle, Coasting, Checking, Driving, Releasing };
// Heading and displacement are read through the public SDK only. The sign of
// travel is estimated over a short window; no forces or input events are sent.
struct BoatMotion {
    Vector3 startPos{}, bow{};
    U since{}, lastTurn{};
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
            valid=std::isfinite(rate) && std::isfinite(turn) && std::isfinite(headingError) && rate<105.f && turn<90.f;
            const auto mx=bow.x+f.x,my=bow.y+f.y;
            along=valid?(dx*mx+dy*my)/(dt*std::max(0.1f,std::hypot(mx,my))):0;
            reversing=valid && along<-.45f && along<-.4f*rate;
            if (valid && (reversing || turn>5.f)) lastTurn=now;
        } else valid=reversing=false;
        since=now; startPos=s.pos; bow=f; initialized=true;
    }
    bool maneuver(U now) const { return lastTurn && now-lastTurn<18000; }
};
struct Controller {
    Mode mode{};
    bool fast{}, requested{}, fireQuery{};
    U now{}, due{}, lastScene{}, checks{}, verifyAt{}, noProgress{}, releases{};
    Q model{};
    Kind kind=Kind::Unknown;
    U coastAt{};
    bool pendingFast{};
    U lastShot{}, lastRecovery{}, recoveries{}, stuckSince{};
    bool recoveryArmed{};
    Path path{Path::Road};
    BoatMotion motion{}; bool headingAvailable{};
    bool isCycle() const { return path==Path::Bicycle; }
    float bicycleLimit{}, previousPitch{};
    U lastStep{}, lastAttitude{};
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
    bool custom{}, dirty{}, overridden{};
    int kmh[2]{126,288};
    Setting issued{};
    U editAt{};
    void edit() { dirty=true; editAt=now+350; }
    float bicycleTarget(bool accelerated) const {
        // Class 8 was observed pitching over on a road-car command. Keep the
        // real driving interface and style with a reduced, staged target only.
        const float wanted=custom ? float(kmh[accelerated?1:0])/3.6f : (accelerated?5.f:3.f);
        return std::min(6.f,wanted);
    }
    Setting desired(bool accelerated) const {
        Setting t=boatTask()?(accelerated?sailFast:sail):target(accelerated);
        if (classRoute()) t.mode=2;
        if (custom) t.speed=float(kmh[accelerated?1:0])/3.6f;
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
        api->notify(ctx(),msg);
    }
    void idle() {
        mode=Idle; easing=false; requested=false; driver={}; car={};
        recoveryArmed=false; lastShot=lastRecovery=recoveries=stuckSince=0;
    }
    void confirmRelease() {
        if (!sameDriver(driver,car)) { idle(); return; }
        auto a=driveview::sample(driver,car);
        const bool active=active482(car);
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
        }
        mode=Releasing; due=now+400; requested=false;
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
        issued=t; dirty=false; overridden=custom;
        mode=Checking; verifyAt=now; due=now+350; checks=0; requested=false;
    }
    bool onWater() const { return boatTask() || kind==Kind::Boat || kind==Kind::Water; }
    bool inAirClass() const { return kind==Kind::Plane || kind==Kind::Rotor; }
    void start(bool accelerate=true) {
        if (mode==Releasing) return tell("正在交还控制");
        if (mode!=Idle) return stop("再次按下启动键");
        Scene s{};
        if (auto reason=s.read()) return tell(reason);
        path=Path::Road;
        kind=classify(s.model,s.driver);
        if (!s.atWheel()) return tell("请让当前操控角色坐在驾驶位");
        if (!s.model) return tell("无法识别当前载具引用");
        if (s.left<100.f) return tell(onWater()?"请选择至少 100 米外的水面路点":"请选择至少 100 米外的路点");
        if (s.mission || manual(true)) return tell("请松开刹车和转向，先停用其他驾驶任务");
        if (manual()) {
            // Stay under human control until gas-up. Nothing is issued in this state.
            mode=Coasting; coastAt=now; driver=s.driver; car=s.car; wp=s.wp;
            pendingFast=accelerate; return tell("松开油门交给搭档驾驶 · 刹车或转向取消");
        }
        if (!freeRoam()) return tell("未确认自由活动，请稍后重试");
        const auto a=driveview::sample(s.driver,s.car);
        if (!a.playerControlled() && !(a.code==10 && a.manual))
            return tell(a.code?"本车任务状态无法确认，未启动":"已有车辆任务，未接管");
        if (active482(s.car) || !sameDriver(s.driver,s.car) || manual()) return tell("驾驶状态变动，未启动");
        path=originalPath(a.category);
        kind=classKind(a.category,kind);
        if (isCycle()) {
            kind=Kind::Cycle;
            if (!nativeExists(id::GET_ENTITY_FORWARD_VECTOR)) return tell("缺少车头方向查询，无法开始骑行");
            const auto f=invoke<Vector3>(id::GET_ENTITY_FORWARD_VECTOR,s.car);
            if (!std::isfinite(f.z) || std::hypot(f.x,f.y)<.8f || std::abs(f.z)>.24f)
                return tell("请选择较平缓的路段");
            previousPitch=f.z; lastStep=lastAttitude=now;
            bicycleLimit=std::clamp(s.speed+.45f,1.7f,6.f); easing=false;
        } else if (boatTask()) {
            if (!nativeExists(id::VESSEL_543)) return tell("此版本缺少船只搭档接口");
            if (kind!=Kind::Boat && kind!=Kind::Water) kind=Kind::Water;
        }
        if ((kind==Kind::Boat || inAirClass()) && nativeExists(id::START_ENGINE))
            invoke<void>(id::START_ENGINE,s.car,TRUE,TRUE,FALSE);
        motion={}; headingAvailable=boatTask() && nativeExists(id::GET_ENTITY_FORWARD_VECTOR);
        player=s.name(); driver=s.driver; car=s.car; wp=s.wp; model=s.model; fast=accelerate;
        closest=s.left; noProgress=0; lastScene=now;
        send(true);
        char message[160]{};
        snprintf(message,sizeof message,"%s主驾 · %s · 乘客 %d",player,kindName(kind),s.passengers);
        tell(message);
    }
    void change() {
        if (mode!=Driving) return tell("请先启动并等待任务核对");
        requested=true;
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
        send(true); return true;
    }
    void tick(double dt) {
        if (!std::isfinite(dt) || dt<0) dt=0;
        now+=U(std::clamp(dt*1000.+.5,1.,1000.));
        if (mode==Idle) return;
        if (mode==Coasting) {
            if (manual(true) || now-coastAt>5000 || !sameDriver(driver,car) ||
                !invoke<BOOL>(id::IS_WAYPOINT_ACTIVE) || dist(wp,invoke<Vector3>(id::_GET_WAYPOINT_COORDS))>3.f)
                return stop("取消交接");
            if (manual()) return;
            mode=Idle;
            return start(pendingFast);
        }
        if (mode==Releasing) { if (now>=due) confirmRelease(); return; }
        if (manual()) return stop("驾驶键或手柄接管");
        if (isCycle()) {
            if (!sameDriver(driver,car)) return stop("离开骑行位");
            const auto f=invoke<Vector3>(id::GET_ENTITY_FORWARD_VECTOR,car);
            const float rise=f.z-previousPitch;
            const bool lift=!std::isfinite(f.z) || std::abs(f.z)>.29f || (f.z>.105f && rise>.065f);
            if (now-lastAttitude>=240) { previousPitch=f.z; lastAttitude=now; }
            if (lift) {
                tell("车头抬起或坡度过大，请接管");
                return stop("自行车俯仰保护");
            }
        }
        // Preserve R1 for the game. Only actual shooting can arm recovery.
        if (fireQuery && invoke<Ped>(id::PLAYER_PED_ID)==driver && live(driver) &&
            invoke<BOOL>(id::IS_PED_SHOOTING,driver)) {
            lastShot=now; recoveryArmed=true;
        }
        const bool update=mode==Driving && dirty && now>=editAt;
        const bool ramp=isCycle() && mode==Driving && !requested && !update &&
            now-lastStep>=1400 && issued.speed+.02f<bicycleTarget(fast);
        const bool changing=requested || update;
        if (now<due && now-lastScene<175 && !changing) return;
        Scene s{};
        if (const char* msg=s.read(true)) return stop(msg);
        if (s.me!=driver || s.driver!=driver || s.car!=car || s.model!=model)
            return stop("车辆或司机改变");
        const auto delta=std::min(now-lastScene,500u); lastScene=now;
        const auto moved=dist(s.wp,wp);
        if (s.left<closest-(boatTask()?8.f:15.f)) { closest=s.left; noProgress=0; }
        else if (boatTask() || isCycle() || s.speed>3.f) noProgress+=delta;
        if (moved>3.f) {
            if (!stillOurs()) return stop("原任务已离开，未改道");
            wp=s.wp; closest=s.left; noProgress=0; motion={}; stuckSince=0;
            send(true); return tell("已更新路点，正在核对");
        }
        if (headingAvailable) motion.update(s,now);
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
            const bool matches=boatTask()?a.boatMatches(issued,wp):a.matches(issued);
            if (!matches || !has || state!=issued.mode) {
                due=now+500;
                if (now-verifyAt>=3000) { tell("未确认原版搭档任务，结束尝试"); return stop("本车任务与原版不匹配"); }
                return;
            }
            mode=Driving;
            const bool silent=easing; easing=false;
            char msg[160]{};
            snprintf(msg,sizeof msg,"%s档 · %s目标 %.1f km/h",fast?"加速":"普通",overridden?"自定义":"",issued.speed*3.6f);
            if (isCycle()) {
                snprintf(msg,sizeof msg,"自行车 · %s档 · 渐进目标 %.1f km/h",fast?"加速":"普通",bicycleTarget(fast)*3.6f);
            }
            if (!silent) tell(msg);
        } else if (!has || state!=issued.mode) {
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
            if (requested) fast=!fast;
            if (isCycle()) {
                bicycleLimit=std::max(1.7f,std::min({bicycleTarget(fast),issued.speed+1.f,s.speed+.75f}));
                lastStep=now;
            }
            const auto x=desired(fast);
            if (x.flags!=issued.flags || x.bits()!=issued.bits()) { send(false); return; }
            requested=dirty=false; overridden=custom;
        }
        checks=0; due=now+(boatTask()?3800u:recoveryArmed && now-lastShot<10000?180u:750u);
    }
};
} // namespace pd
