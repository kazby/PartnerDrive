#pragma once
#include "navigation.hpp"
#include "auto_yield.hpp"
#include "recovery.hpp"

namespace pd {
enum Mode { Idle, Coasting, Checking, Driving, Recovering, Parking, Releasing };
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
    Ignition ignition{};
    Helm helm{};
    way::Yield traffic{};
    void offerWay(const Scene& s) {
        if (mode==Driving && confirmed && (kind==Kind::Road || kind==Kind::Bike || isCycle()))
            traffic.update(s,now,issued.mode);
    }
    bool fast{}, requested{}, fireQuery{};
    U now{}, due{}, lastScene{}, checks{}, verifyAt{}, noProgress{}, releases{};
    Q model{};
    Kind kind=Kind::Unknown;
    U coastAt{};
    bool pendingFast{};
    U lastShot{}, lastRecovery{}, recoveries{}, stuckSince{};
    bool recoveryArmed{}, confirmed{}, refreshed{}, approach{};
    U stoppingAt{}, lastBrake{}, stoppedCount{};
    Vector3 brakePos{};
    float slowTarget() const { return isCycle()?3.f:boatTask()?4.f:40.f/3.6f; }
    Vector3 previousPosition{};
    bool previousValid{}, cruiseHint{};
    U lastPosition{};
    // Crossing a street near the destination, leaving the GPS polyline and the
    // partner task changing state are not arrivals. Use the actual destination.
    bool reached(const Scene& s,bool routed) {
        const float radius=std::clamp(.5f+.32f*s.speed,1.8f,4.5f);
        float gap=s.left;
        if (previousValid && now-lastPosition<=550 && s.left<10.f) {
            const float x=s.pos.x-previousPosition.x, y=s.pos.y-previousPosition.y;
            const float span=x*x+y*y;
            if (span>.01f && span<18.f*18.f) {
                const float along=std::clamp(((s.wp.x-previousPosition.x)*x+(s.wp.y-previousPosition.y)*y)/span,0.f,1.f);
                gap=std::min(gap,std::hypot(previousPosition.x+along*x-s.wp.x,previousPosition.y+along*y-s.wp.y));
            }
        }
        previousPosition=s.pos; previousValid=true; lastPosition=now;
        if (gap>radius) return false;
        // A different deck of a bridge or the outside of a fenced compound
        // may be very close on the map and still require a substantial detour.
        if (routed && navigation::blipFound() && navigation::blipLength()>50) return false;
        if (s.wp.z!=0 && std::abs(s.wp.z)<600.f && std::isfinite(s.pos.z) &&
            std::abs(s.pos.z-s.wp.z)>12.f) return false;
        return true;
    }
    bool autoStopAvailable() const {
        return !classRoute() && !inAirClass() && kind!=Kind::Rail &&
            nativeExists(id::SET_VEHICLE_FORWARD_SPEED) && nativeExists(id::GET_ENTITY_FORWARD_VECTOR) &&
            nativeExists(id::IS_ENTITY_IN_AIR);
    }
    navigation::Navigator nav{};
    U channel{}, noTargetAt{}, routeAt{}, lostAt{}, budgetAt{};
    int bestLength{};
    const char* ending{};
    void reportEnd(const char* why) {
        char message[192]{};
        snprintf(message,sizeof message,"%s · %s，请自行制动",why?why:"结束驾驶",
                 boatTask()?"已恢复手动操船":"搭档任务已解除");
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
        if (cruiseHint && !boatTask() && a.same(prior) && a.request==U(prior.mode)) return true;
        if (awaitingSpeed && mode==Checking &&
            (boatTask()?a.boatMatches(prior,wp):a.same(prior) && a.request==U(prior.mode))) return true;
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
    void checkEngine(const Scene& s) {
        if (s.mission || s.left<5.f || !ignition.needsStart(car,now)) return;
        // A script can take the wheel between samples, including another 482.
        // Verify the full request only on a suspected stall. Never replace it.
        if (!stillOurs() || invoke<Q>(id::GET_ENTITY_MODEL,car)!=model ||
            invoke<U>(id::GET_ACTIVE_VEHICLE_MISSION_TYPE,car) || transitioning() ||
            (api->get_state(ctx())&KEROSENE_STATE_CLEAN_MODE) || manual() ||
            invoke<BOOL>(id::ENGINE_RUNNING,car)) {
            ignition.low=false;
            return;
        }
        ignition.start(car,now);
    }
    float closest{};
    bool custom{}, dirty{}, overridden{};
    int kmh[2]{126,288};
    Setting issued{}, prior{};
    bool awaitingSpeed{};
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
        if (approach) t.speed=std::min(t.speed,slowTarget());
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
        traffic.reset(now);
        mode=Idle; easing=false; requested=false; driver={}; car={};
        recoveryArmed=confirmed=refreshed=approach=awaitingSpeed=false;
        stoppingAt=lastBrake=stoppedCount=0; brakePos={}; previousValid=cruiseHint=false;
        lastShot=lastRecovery=recoveries=stuckSince=budgetAt=lostAt=noTargetAt=channel=routeAt=0;
        bestLength=0; nav={}; ending=nullptr;
        ignition={}; helm={};
    }
    // Called only from the release and parking paths. Both require actual
    // manual steering before reporting success or applying an arrival brake.
    bool handBackHelm(const driveview::Snapshot& a) {
        const bool ours=owns(a);
        const bool empty=a.code==10;
        const bool ready=a.playerControlled() && helm.matches(a);
        if ((!a.code && !ours && !ready) || (empty && !helm.matches(a)) ||
            !sameDriver(driver,car) || invoke<Q>(id::GET_ENTITY_MODEL,car)!=model ||
            transitioning() || invoke<U>(id::GET_ACTIVE_VEHICLE_MISSION_TYPE,car)) {
            idle(); tell("操船任务或驾驶位已改变，停止干预"); return false;
        }
        if (ready) {
            // Wait one more frame window. A transient 550 can disappear
            // when the game finishes retiring the pilot's old script task.
            if (!helm.steering) {
                helm.steering=true; due=now+120;
                if (helm.pilotSent && ignition.enabled && !helm.powerChecked && now-helm.began<2000 &&
                    !(api->get_state(ctx())&KEROSENE_STATE_CLEAN_MODE)) {
                    helm.powerChecked=true;
                    if (!invoke<BOOL>(id::ENGINE_RUNNING,car) && sameDriver(driver,car)) {
                        ignition.start(car,now); helm.verifyIgnition=true; due=now+250;
                    }
                }
                return false;
            }
            if (helm.verifyIgnition) {
                helm.verifyIgnition=false;
                if (!invoke<BOOL>(id::ENGINE_RUNNING,car)) {
                    idle(); tell("已读到手动操舵任务，发动机仍未启动"); return false;
                }
            }
            return true;
        }
        helm.steering=false;
        if (now-helm.began>=2200) {
            mode=Releasing; due=now+2000;
            if (!helm.warned) {
                helm.warned=true;
                tell("未确认手动操船，请再按启动键或结束驾驶重试");
            }
            return false;
        }
        due=now+200;
        if (ours && helm.matches(a) && !helm.pilotSent) {
            // Same non-immediate, seated release as Kerosene Auto Drive.
            invoke<void>(id::CLEAR_PED_TASKS,driver,FALSE,FALSE);
            helm.pilotSent=true; helm.last=now;
        } else if (ours && helm.matches(a) && !helm.hullSent && now-helm.last>=450) {
            // The driver's exit can complete on a later frame. Only clear
            // the hull if our exact destination/style/target still remains.
            invoke<void>(id::CLEAR_VEHICLE,car);
            helm.hullSent=true; helm.last=now;
        } else if (empty && (helm.pilotSent || confirmed) && !helm.emptyRetried && now-helm.last>=450) {
            // Empty is not manual. Allow one delayed seated reset only for
            // the same pilot, hull and known trip, never for a foreign task.
            invoke<void>(id::CLEAR_PED_TASKS,driver,FALSE,FALSE);
            helm.pilotSent=helm.emptyRetried=true; helm.last=now;
        }
        return false;
    }
    void confirmRelease() {
        if (!sameDriver(driver,car)) { idle(); return; }
        auto a=driveview::sample(driver,car);
        if (boatTask() ? handBackHelm(a) : (a.code==10 || a.playerControlled())) {
            const auto why=ending; idle(); return reportEnd(why);
        }
        if (boatTask()) return;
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
        if (boatTask()) {
            // Preserve the Checking state until ownership has been checked
            // against the pre-change speed as well as the new request.
            if (!helm.pending || helm.warned) helm.begin(now);
            requested=recoveryArmed=false; traffic.reset(now);
            if (handBackHelm(a)) { idle(); return reportEnd(why); }
            if (mode!=Idle) mode=Releasing;
            return;
        }
        if (owns(a) && sameDriver(driver,car)) {
            invoke<void>(id::CLEAR_VEHICLE,car); ++releases;
        }
        mode=Releasing; due=now+400; requested=false;
        traffic.reset(now);
    }
    void send(bool route) {
        if (route) traffic.reset(now);
        else traffic.discard();
        const auto t=desired(fast);
        awaitingSpeed=!route && mode==Driving; prior=issued; cruiseHint=false;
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
    void start(bool accelerate=true,bool afterCoast=false) {
        if (mode==Releasing && boatTask() && helm.warned) return stop("重试交还驾驶权");
        if (mode==Releasing) return tell("正在交还控制");
        if (mode!=Idle) return stop("再次按下启动键");
        Scene s{};
        if (auto reason=s.read()) return tell(reason);
        path=Path::Road; approach=false;
        kind=classify(s.model,s.driver);
        if (!s.atWheel()) return tell("请让当前操控角色坐在驾驶位");
        if (!s.model) return tell("无法识别当前载具引用");
        if (s.mission || manual(true)) return tell("请松开刹车和转向，先停用其他驾驶任务");
        if (api->get_state(ctx())&KEROSENE_STATE_CLEAN_MODE) return tell("清洁模式下未启动");
        nav={};
        // While waiting for throttle release, preview only the destination.
        // Coasting runs start() again before dispatch and validates story state
        // once then. A cancelled handoff needs no expensive story-heap scan.
        const bool coasting=manual();
        if (!coasting) {
            if (!storyReady(nav.inMission)) return tell("故事流程尚未就绪，请稍后重试");
            if (s.wanted && !nav.inMission) return tell("自由活动被通缉时请先摆脱追捕");
        }
        const auto fix=nav.locate(s,now,true,coasting);
        if (fix!=navigation::Fix::Ready) return tell(navigation::reason(fix));
        if (afterCoast && (nav.cached.slot!=channel || dist(s.wp,wp)>3.f))
            return tell("导航目标已改变，取消交接");
        channel=nav.cached.slot;
        if (s.left<10.f) return tell("目标不足 10 米，请选择更远的终点");
        if (coasting || manual()) {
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
            if (!nativeExists(id::VESSEL_543) || !nativeExists(id::CLEAR_PED_TASKS))
                return tell("此版本缺少船只驾驶或交还接口");
            helm={}; helm.expected=a.manual;
            if (kind!=Kind::Boat && kind!=Kind::Water) kind=Kind::Water;
        }
        ignition.arm(kind,now);
        if ((kind==Kind::Boat || inAirClass()) && nativeExists(id::START_ENGINE))
            invoke<void>(id::START_ENGINE,s.car,TRUE,TRUE,FALSE);
        motion={}; headingAvailable=boatTask() && nativeExists(id::GET_ENTITY_FORWARD_VECTOR);
        player=s.name(); driver=s.driver; car=s.car; wp=s.wp; model=s.model; fast=accelerate;
        closest=s.left; noProgress=0; lastScene=now; bestLength=0; refreshed=confirmed=false;
        noTargetAt=lostAt=0; ending=nullptr;
        previousPosition=s.pos; previousValid=true; lastPosition=now;
        approach=autoStopAvailable() && s.left<(isCycle()?22.f:boatTask()?48.f:80.f);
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
        traffic.reset(now);
        if (confirmed && s.left<5.f && !s.mission && !manual() &&
            (!navigation::blipFound() || navigation::blipLength()<=50)) return arrive(s);
        if (!confirmed || s.mission || s.left<5.f || manual() ||
            (api->get_state(ctx())&KEROSENE_STATE_CLEAN_MODE)) return stop("驾驶条件已改变");
        const auto cur=driveview::sample(driver,car);
        if (owns(cur)) {
            // The lightweight native predicate may lag behind the confirmed task.
            // Keep watching it without dropping manual takeover or resending.
            if (mode==Checking && now-verifyAt>=3000) {
                if (s.left<=140.f) { mode=Driving; awaitingSpeed=false; }
                else return stop("任务状态未同步");
            }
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
        if (manual() || s.mission || s.left<5.f || (api->get_state(ctx())&KEROSENE_STATE_CLEAN_MODE))
            return stop("已取消自动恢复");
        if (now<due) return;
        const auto cur=driveview::sample(driver,car);
        if (owns(cur)) {
            mode=Driving; checks=0; due=now; lostAt=0; return;
        }
        if (!cur.playerControlled()) {
            if (cur.code && now-lostAt<3600) { due=now+350; return; }
            if (cur.code && cur.code!=10) return stop("无法核对驾驶任务");
            if (boatTask() && cur.code==10) return stop("操船任务中断");
            idle(); return tell("未确认手动驾驶权，已取消恢复");
        }
        if (now-budgetAt>=30000 || !budgetAt) { budgetAt=now; recoveries=0; }
        if (recoveries>=3) { idle(); return tell("驾驶连续中断，请手动接管"); }
        bool story{};
        if (!storyReady(story) || story!=nav.inMission || !sameDriver(driver,car) ||
            manual() || active482(car) || invoke<U>(id::GET_ACTIVE_VEHICLE_MISSION_TYPE,car) ||
            nav.locate(s,now,true)!=navigation::Fix::Ready || s.left<5.f)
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
        if (channel!=nav.cached.slot || dist(wp,s.wp)>8.f) { approach=false; previousValid=false; }
        if (s.left<45.f && autoStopAvailable()) approach=true;
        channel=nav.cached.slot; wp=s.wp; closest=s.left; noProgress=stuckSince=0; motion={};
        bestLength=0; easing=false;
        send(true); tell("驾驶意外中断，正在恢复");
    }
    // Arrival and explicit takeover are separate. No persistent handbrake
    // and no stop command on manual input. A boat also releases its pilot.
    void arrive(const Scene& s) {
        if (!confirmed || !autoStopAvailable() || !s.atWheel() || s.car!=car || s.me!=driver ||
            manual() || transitioning() || invoke<BOOL>(id::IS_ENTITY_IN_AIR,car))
            return stop("已到目标附近");
        const auto a=driveview::sample(driver,car);
        const bool ours=owns(a);
        if (!ours && !(a.playerControlled() || (a.code==10 && a.manual))) return stop("目标附近车辆任务改变");
        if (!sameDriver(driver,car) || manual()) return stop("手动接管");
        releases=0;
        if (boatTask()) {
            helm.begin(now);
            handBackHelm(a);
            if (mode==Idle) return;
        }
        else if (ours) { invoke<void>(id::CLEAR_VEHICLE,car); ++releases; }
        else if (s.mission) { idle(); return tell("剧情已接管，停止干预"); }
        mode=Parking; requested=recoveryArmed=false; stoppedCount=0;
        traffic.reset(now);
        stoppingAt=lastBrake=now; brakePos=s.pos; due=now+100;
        tell("到达目标附近，正在停车");
    }
    void park() {
        if (now<due) return;
        Scene s{};
        if (s.read(true) || !s.atWheel() || s.me!=driver || s.car!=car || s.model!=model)
            return stop("驾驶状态变化，停止停车");
        if (now-stoppingAt>4500) return stop("未确认停稳");
        if (invoke<BOOL>(id::IS_ENTITY_IN_AIR,car)) return stop("载具已离地");
        const auto cur=driveview::sample(driver,car);
        if (boatTask()) {
            if (!handBackHelm(cur)) return;
        } else if (owns(cur)) {
            if (now-stoppingAt>1400) return stop("车辆任务仍在运行");
            if (releases<2 && now-stoppingAt>=450 && sameDriver(driver,car)) {
                invoke<void>(id::CLEAR_VEHICLE,car); ++releases;
            }
            due=now+150; return;
        }
        if (s.mission || (!cur.playerControlled() && !(cur.code==10 && cur.manual))) {
            if (cur.code && cur.code!=10 && now-stoppingAt<700) { due=now+150; return; }
            idle(); return tell("未确认驾驶权，已停止自动停车");
        }
        if (!sameDriver(driver,car) || manual() || transitioning()) return stop("手动接管");
        const U elapsed=std::clamp(now-lastBrake,50u,250u);
        due=now+100; lastBrake=now;
        if (s.speed<.18f) {
            if (++stoppedCount>=2) { idle(); return tell("已到达并停稳，驾驶权已交还"); }
            if (s.speed<.01f) return;
        } else stoppedCount=0;
        // Match the release's rolling-stop tempo, compensating for frame time.
        // Use displacement to preserve reverse travel instead of accelerating forward.
        const auto nose=invoke<Vector3>(id::GET_ENTITY_FORWARD_VECTOR,car);
        const float along=(s.pos.x-brakePos.x)*nose.x+(s.pos.y-brakePos.y)*nose.y;
        const float moved=dist(s.pos,brakePos);
        brakePos=s.pos;
        if (!std::isfinite(along) || !std::isfinite(s.speed) || s.speed<0 ||
            std::abs(nose.z)>.65f || std::hypot(nose.x,nose.y)<.5f)
            return stop("车身姿态不适合停车");
        if (s.speed>=1.f && moved>.15f && std::abs(along)<.4f*moved)
            return stop("车辆横滑，请接管");
        const float lower=s.speed<1.f?0.f:s.speed*std::pow(.75f,float(elapsed)*.01f);
        if (manual()) return stop("手动接管");
        invoke<void>(id::SET_VEHICLE_FORWARD_SPEED,car,along<-.02f?-lower:lower,FALSE);
    }
    void tick(double dt) {
        if (!std::isfinite(dt) || dt<0) dt=0;
        now+=U(std::clamp(dt*1000.+.5,1.,1000.));
        if (mode==Idle) return;
        if (mode==Coasting) {
            if (manual(true) || now-coastAt>5000 || !sameDriver(driver,car) || transitioning())
                return stop("取消交接");
            Scene pending{};
            if (nav.locate(pending,now,false,true)!=navigation::Fix::Ready || nav.cached.slot!=channel ||
                dist(wp,pending.wp)>3.f) return stop("取消交接");
            if (manual()) return;
            mode=Idle;
            return start(pendingFast,true);
        }
        if (mode==Releasing) { if (now>=due) confirmRelease(); return; }
        if (manual()) return stop("手动接管");
        if (api->get_state(ctx())&KEROSENE_STATE_CLEAN_MODE) return stop("已停用扩展效果");
        if (mode==Parking) return park();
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
        const bool ramp=isCycle() && !approach && mode==Driving && !requested && !update &&
            now-lastStep>=1400 && issued.speed+.02f<bicycleTarget(fast);
        const bool changing=requested || update;
        const U cadence=approach || closest<100.f ? 85u:175u;
        const bool scan=mode==Driving && traffic.scheduled &&
            (traffic.pending() || now-traffic.lastScan>=way::interval);
        if (now<due && now-lastScene<cadence && !changing && !scan) return;
        Scene s{};
        if (const char* msg=s.read(true)) return stop(msg);
        if (s.me!=driver || s.driver!=driver || s.car!=car || s.model!=model)
            return stop("车辆或司机改变");
        const auto delta=std::min(now-lastScene,500u); lastScene=now;
        const auto fix=nav.locate(s,now);
        if (fix!=navigation::Fix::Ready) {
            traffic.reset(now);
            if (!noTargetAt) noTargetAt=now;
            // A pin or mission route often vanishes at the entrance. Let the
            // already-issued native finish. Never reissue a stale destination.
            s.wp=wp; s.left=dist(s.pos,wp);
            const bool finishing=confirmed && mode!=Recovering && s.left<95.f &&
                (fix==navigation::Fix::Missing || fix==navigation::Fix::Changing);
            if (finishing && reached(s,false)) return arrive(s);
            const U wait=finishing?20000u:(channel || nav.inMission)?1800u:300u;
            if (now-noTargetAt<wait) { due=now+150; return; }
            return stop(fix==navigation::Fix::Missing?"导航已结束":navigation::reason(fix));
        }
        noTargetAt=0;
        const auto moved=dist(s.wp,wp);
        const bool sourceChanged=channel!=nav.cached.slot;
        const bool retarget=sourceChanged || (channel?(moved>8.f && now-routeAt>=1000):moved>3.f);
        if (retarget) previousValid=false;
        if (!retarget && reached(s,true)) return arrive(s);
        if (!retarget && s.left<20.f && !autoStopAvailable()) return stop("已到达目标附近");
        if (mode==Recovering) return recover(s);
        if (s.left<closest-(boatTask()?8.f:15.f)) { closest=s.left; noProgress=0; refreshed=false; }
        else if (boatTask() || isCycle() || s.speed>3.f) noProgress+=delta;
        if (retarget) {
            if (!stillOurs()) return lost(s);
            channel=nav.cached.slot;
            wp=s.wp; closest=s.left; noProgress=0; motion={}; stuckSince=0;
            bestLength=0; refreshed=false;
            approach=autoStopAvailable() && s.left<(isCycle()?22.f:boatTask()?48.f:80.f);
            send(true); return tell(channel?"已跟随任务导航":"已跟随手动路点");
        }
        if (mode==Driving && autoStopAvailable() && !s.mission) {
            const float slowAt=isCycle()?22.f:boatTask()?48.f:std::clamp(22.f+s.speed*s.speed/9.f,80.f,240.f);
            const bool begin=!approach && s.left<=slowAt && issued.speed>slowTarget()+.05f;
            const bool leave=approach && s.left>(isCycle()?38.f:boatTask()?78.f:270.f);
            if (begin || leave) {
                if (!boatTask() && active482(car) && state482(car)!=issued.mode) {
                    // The original final turn is in progress. Do not replace it.
                    approach=begin;
                } else if (!stillOurs()) {
                    return lost(s);
                } else if (boatTask()) {
                    approach=begin; easing=true; send(false); return;
                } else {
                    approach=begin;
                    // Change cruise speed in-place. Re-issuing 482 here would reset
                    // the game's final manoeuvre, including an off-street turn.
                    if (nativeExists(id::SET_DRIVE_TASK_CRUISE_SPEED) && !manual()) {
                        prior=issued;
                        issued.speed=desired(fast).speed;
                        cruiseHint=true;
                        invoke<void>(id::SET_DRIVE_TASK_CRUISE_SPEED,driver,issued.speed);
                        if (begin) tell("接近目标，保留原版进场路线");
                    }
                }
            }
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
        if (noProgress>maxWait) {
            if (path==Path::Road && !refreshed && mode==Driving && !s.mission && stillOurs()) {
                refreshed=true; noProgress=0; bestLength=0; send(true);
                return tell("路线长时间无进展，已重新规划");
            }
            return stop("路线长时间无进展");
        }
        checkEngine(s);
        if (now<due && !changing && !ramp) return offerWay(s);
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
            const bool finishing=!boatTask() && s.left<140.f && has && owns(a);
            if (!finishing && (!matches || !has || state!=issued.mode)) {
                due=now+500;
                if (now-verifyAt>=3000) {
                    if (confirmed && !has) return lost(s);
                    return stop("未确认原版搭档任务");
                }
                return;
            }
            mode=Driving; confirmed=true; awaitingSpeed=false;
            const bool silent=easing; easing=false;
            char msg[160]{};
            snprintf(msg,sizeof msg,"%s档 · %s目标 %.1f km/h",fast?"加速":"普通",overridden?"自定义":"",issued.speed*3.6f);
            if (isCycle()) {
                snprintf(msg,sizeof msg,"自行车 · %s档 · 渐进目标 %.1f km/h",fast?"加速":"普通",bicycleTarget(fast)*3.6f);
            }
            if (!silent) tell(msg);
        } else if (!has || state!=issued.mode) {
            traffic.reset(now);
            if (!has) return lost(s);
            if (!s.mission && ignition.settling(now)) { due=now+250; return; }
            if (s.left<140.f || (closest<85.f && s.left<190.f)) {
                // An active 482 can change its running state at a gate or turn.
                // Let it complete the manoeuvre without clearing or restarting.
                if (requested) { requested=false; tell("原版正在进场，稍后再切档"); }
                if (dirty) editAt=now+500;
                checks=0; due=now+400; return;
            }
            if (++checks<3) { due=now+250; return; }
            // An intact request can temporarily lose its running mode. Reapply
            // only our own command, away from a checkpoint and within the same budget.
            if (!s.mission && confirmed && !manual() && stillOurs()) {
                if (now-budgetAt>=30000 || !budgetAt) { budgetAt=now; recoveries=0; }
                if (recoveries<3 && (!lastRecovery || now-lastRecovery>=2500)) {
                    ++recoveries; lastRecovery=now; send(true);
                    return tell("搭档驾驶状态中断，正在重新接入");
                }
            }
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
        offerWay(s);
        checks=0; due=now+(boatTask()?3800u:recoveryArmed && now-lastShot<10000?180u:750u);
    }
};
} // namespace pd
