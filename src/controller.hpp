#pragma once
#include "navigation.hpp"

namespace pd {
enum Mode { Idle, Coasting, Checking, Driving, Recovering, Releasing };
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
    bool recoveryArmed{}, confirmed{}, refreshed{};
    navigation::Navigator nav{};
    U channel{}, noTargetAt{}, routeAt{}, lostAt{}, budgetAt{};
    int bestLength{};
    const char* ending{};
    void reportEnd(const char* why) {
        char message[192]{};
        snprintf(message,sizeof message,"%s · 搭档任务已解除，请自行制动",why?why:"结束驾驶");
        tell(message);
    }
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
        if (boatTask()) return a.boatMatches(issued,wp) ||
            (mode==Checking && a.boatMatches(desired(false),wp));
        // Never clear another script's 482 merely because the type matches.
        if (a.same(issued) && a.request==U(issued.mode)) return true;
        if (mode!=Checking || !fast || classRoute()) return false;
        const auto normal=isCycle()?Setting{ordinary.flags,std::min(bicycleLimit,2.f),2}:desired(false);
        return a.same(normal) && a.request==U(normal.mode);
    }
    bool stillOurs() const {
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
        recoveryArmed=confirmed=refreshed=false;
        lastShot=lastRecovery=recoveries=stuckSince=budgetAt=lostAt=noTargetAt=channel=routeAt=0;
        bestLength=0; nav={}; ending=nullptr;
    }
    void confirmRelease() {
        if (!sameDriver(driver,car)) { idle(); return; }
        auto a=driveview::sample(driver,car);
        if (a.code==10 || a.playerControlled()) {
            const auto why=ending; idle(); return reportEnd(why);
        }
        if (!a.code && !owns(a)) {
            idle(); return tell("车辆已有其他任务，停止干预");
        }
        if (releases<2 && owns(a) && sameDriver(driver,car)) {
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
        const auto a=driveview::sample(driver,car);
        if (!a.code && !owns(a) && !a.playerControlled()) {
            idle(); if (why) tell("车辆任务已被替换，停止干预"); return;
        }
        ending=why;
        releases=0;
        if (owns(a) && sameDriver(driver,car)) {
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
        if (route) routeAt=now;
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
        if (s.mission || manual(true)) return tell("请松开刹车和转向，先停用其他驾驶任务");
        if (api->get_state(ctx())&KEROSENE_STATE_CLEAN_MODE) return tell("清洁模式下未启动");
        nav={};
        if (!storyReady(nav.inMission)) return tell("故事流程尚未就绪，请稍后重试");
        if (s.wanted && !nav.inMission) return tell("自由活动被通缉时请先摆脱追捕");
        const auto fix=nav.locate(s,now,true);
        if (fix!=navigation::Fix::Ready) return tell(navigation::reason(fix));
        channel=nav.cached.slot;
        if (s.left<(channel || nav.inMission?30.f:100.f))
            return tell(channel || nav.inMission?"目标不足 30 米":"请选择至少 100 米外的路点");
        if (manual()) {
            // Stay under human control until gas-up. Nothing is issued in this state.
            mode=Coasting; coastAt=now; driver=s.driver; car=s.car; wp=s.wp;
            pendingFast=accelerate; return tell("松开油门交给搭档驾驶 · 刹车或转向取消");
        }
        const auto a=driveview::sample(s.driver,s.car);
        if (!a.playerControlled() && !(a.code==10 && a.manual))
            return tell(a.code?"本车任务状态无法确认，未启动":"已有车辆任务，未接管");
        if (active482(s.car) || !sameDriver(s.driver,s.car) || manual() || transitioning() ||
            invoke<U>(id::GET_ACTIVE_VEHICLE_MISSION_TYPE,s.car)) return tell("驾驶状态变动，未启动");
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
        closest=s.left; noProgress=0; lastScene=now; bestLength=0; refreshed=confirmed=false;
        noTargetAt=lostAt=0; ending=nullptr;
        send(true);
        char message[160]{};
        snprintf(message,sizeof message,"%s主驾 · %s · 乘客 %d · %s",player,kindName(kind),s.passengers,channel?"任务导航":"手动路点");
        tell(message);
    }
    void change() {
        if (mode!=Driving) return tell("请先启动并等待任务核对");
        requested=true;
    }
    // A dropped command never grants permission to take over from another script.
    // Manual input is checked on every frame, including the delay and final preflight.
    void lost(const Scene& s) {
        if (!confirmed || s.mission || s.left<30.f || manual() ||
            (api->get_state(ctx())&KEROSENE_STATE_CLEAN_MODE)) return stop("驾驶条件已改变");
        const auto cur=driveview::sample(driver,car);
        if (owns(cur)) {
            // The lightweight native predicate may lag behind the confirmed task.
            // Keep watching it without dropping manual takeover or resending.
            if (mode==Checking && now-verifyAt>=3000) return stop("任务状态未同步");
            due=now+350; return;
        }
        if (!cur.code && !cur.playerControlled()) {
            idle(); return tell("剧情或其他驾驶任务已接管");
        }
        mode=Recovering; lostAt=now;
        const bool shot=recoveryArmed && now-lastShot<10000;
        due=now+(shot?160u:400u);
        if (lastRecovery && now-lastRecovery<2500) due=std::max(due,lastRecovery+2500);
        requested=false;
    }
    void recover(Scene& s) {
        if (manual() || s.mission || s.left<30.f || (api->get_state(ctx())&KEROSENE_STATE_CLEAN_MODE))
            return stop("已取消自动恢复");
        if (now<due) return;
        const auto cur=driveview::sample(driver,car);
        if (owns(cur)) {
            mode=Driving; checks=0; due=now; lostAt=0; return;
        }
        if (!cur.playerControlled()) {
            if (cur.code && now-lostAt<3600) { due=now+350; return; }
            if (cur.code && cur.code!=10) return stop("无法核对驾驶任务");
            idle(); return tell("未确认手动驾驶权，已取消恢复");
        }
        if (now-budgetAt>=30000 || !budgetAt) { budgetAt=now; recoveries=0; }
        if (recoveries>=3) { idle(); return tell("驾驶连续中断，请手动接管"); }
        bool story{};
        if (!storyReady(story) || story!=nav.inMission || !sameDriver(driver,car) ||
            manual() || active482(car) || invoke<U>(id::GET_ACTIVE_VEHICLE_MISSION_TYPE,car) ||
            nav.locate(s,now,true)!=navigation::Fix::Ready || s.left<30.f)
            return stop("驾驶条件已改变");
        // A story-flow lookup may span frames. Check the seat, controls and task again.
        const auto last=driveview::sample(driver,car);
        if (!last.playerControlled() || originalPath(last.category)!=path || !sameDriver(driver,car) ||
            manual() || transitioning() || invoke<Q>(id::GET_ENTITY_MODEL,car)!=model)
            return stop("未确认控制权");
        if (isCycle()) {
            if (std::abs(previousPitch)>.095f) return stop("自行车坡度保护");
            bicycleLimit=std::clamp(s.speed+.45f,1.7f,6.f);
            lastStep=now;
        }
        ++recoveries; lastRecovery=now; recoveryArmed=false; lostAt=0;
        channel=nav.cached.slot; wp=s.wp; closest=s.left; noProgress=stuckSince=0; motion={};
        bestLength=0; easing=false;
        send(true); tell("驾驶意外中断，正在恢复");
    }
    void tick(double dt) {
        if (!std::isfinite(dt) || dt<0) dt=0;
        now+=U(std::clamp(dt*1000.+.5,1.,1000.));
        if (mode==Idle) return;
        if (mode==Coasting) {
            if (manual(true) || now-coastAt>5000 || !sameDriver(driver,car) || transitioning())
                return stop("取消交接");
            Scene pending{};
            if (nav.locate(pending,now)!=navigation::Fix::Ready || nav.cached.slot!=channel ||
                dist(wp,pending.wp)>3.f) return stop("取消交接");
            if (manual()) return;
            mode=Idle;
            return start(pendingFast);
        }
        if (mode==Releasing) { if (now>=due) confirmRelease(); return; }
        if (manual()) return stop("手动接管");
        if (api->get_state(ctx())&KEROSENE_STATE_CLEAN_MODE) return stop("已停用扩展效果");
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
        const auto fix=nav.locate(s,now);
        if (fix!=navigation::Fix::Ready) {
            // A route can disappear briefly while the map or mission recalculates.
            // Never issue a new command using a stale destination.
            if (!noTargetAt) noTargetAt=now;
            const U wait=(channel || nav.inMission)?1800u:300u;
            if (now-noTargetAt<wait) { due=now+150; return; }
            return stop(fix==navigation::Fix::Missing?"导航已结束":navigation::reason(fix));
        }
        noTargetAt=0;
        if (s.left<20.f) return stop("已到达目标附近");
        if (mode==Recovering) return recover(s);
        const auto moved=dist(s.wp,wp);
        if (s.left<closest-(boatTask()?8.f:15.f)) { closest=s.left; noProgress=0; refreshed=false; }
        else if (boatTask() || isCycle() || s.speed>3.f) noProgress+=delta;
        const bool sourceChanged=channel!=nav.cached.slot;
        if (sourceChanged || (channel?(moved>8.f && now-routeAt>=1000):moved>3.f)) {
            if (!stillOurs()) return lost(s);
            channel=nav.cached.slot;
            wp=s.wp; closest=s.left; noProgress=0; motion={}; stuckSince=0;
            bestLength=0; refreshed=false;
            send(true); return tell(channel?"已跟随任务导航":"已跟随手动路点");
        }
        if (headingAvailable) motion.update(s,now);
        if (s.speed>=0.8f || (boatTask() && motion.maneuver(now))) stuckSince=0;
        else if (!stuckSince) stuckSince=now;
        else if (now-stuckSince>(onWater() || inAirClass()?12000u:kind==Kind::Road?90000u:45000u)) {
            if (path==Path::Road && !refreshed && mode==Driving && !s.mission && stillOurs()) {
                refreshed=true; stuckSince=now; send(true);
                return tell("车辆长时间静止，已重试一次");
            }
            return stop("原版任务未推动载具");
        }
        const U maxWait=boatTask()?(motion.maneuver(now)?90000u:45000u):inAirClass()?20000u:60000u;
        if (closest<50.f && s.left>closest+30.f) return stop("已驶过目标");
        if (noProgress>maxWait) {
            if (path==Path::Road && !refreshed && mode==Driving && !s.mission && stillOurs()) {
                refreshed=true; noProgress=0; bestLength=0; send(true);
                return tell("路线长时间无进展，已重新规划");
            }
            return stop("路线长时间无进展");
        }
        if (now<due && !changing && !ramp) return;
        // A highway bend can take us away from the destination in a straight
        // line. The active GPS length is a second, independent progress signal.
        if (mode==Driving && path==Path::Road && navigation::blipFound()) {
            const int remaining=navigation::blipLength();
            if (remaining>0 && (!bestLength || remaining<bestLength-15)) {
                bestLength=remaining; noProgress=0; refreshed=false;
            }
        }
        driveview::Snapshot a{};
        if (boatTask() || mode==Checking) a=driveview::sample(driver,car);
        const auto has=boatTask()?owns(a):active482(car);
        const auto state=boatTask()?0:state482(car);
        if (mode==Checking) {
            const bool matches=boatTask()?a.boatMatches(issued,wp):a.matches(issued);
            if (!matches || !has || state!=issued.mode) {
                due=now+500;
                if (now-verifyAt>=3000) {
                    if (confirmed && !has) return lost(s);
                    return stop("未确认原版搭档任务");
                }
                return;
            }
            mode=Driving; confirmed=true;
            const bool silent=easing; easing=false;
            char msg[160]{};
            snprintf(msg,sizeof msg,"%s档 · %s目标 %.1f km/h",fast?"加速":"普通",overridden?"自定义":"",issued.speed*3.6f);
            if (isCycle()) {
                snprintf(msg,sizeof msg,"自行车 · %s档 · 渐进目标 %.1f km/h",fast?"加速":"普通",bicycleTarget(fast)*3.6f);
            }
            if (!silent) tell(msg);
        } else if (!has || state!=issued.mode) {
            if (!has) return lost(s);
            if (++checks<3) { due=now+250; return; }
            return stop("原车辆任务改变");
        } else if (ramp && !changing) {
            lastStep=now;
            if (s.speed>=issued.speed*.65f && previousPitch<.095f) {
                bicycleLimit=std::min(bicycleTarget(fast),issued.speed+1.1f);
                easing=true; send(false); return;
            }
        } else if (changing) {
            if (!stillOurs()) return lost(s);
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
