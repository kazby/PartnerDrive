#pragma once
#include "host.hpp"
#include "task_read.hpp"

namespace pd {
enum Mode { Idle, Observing, Auto, Waiting, Ready, Window, Starting, Driving };
struct Controller {
    Mode mode{};
    driveview::Reader reader{};
    bool armed=true, autoValid{}, pendingProof{}, collecting{};
    U autoCheck=1000, armUntil=120000, autoOrigin{}, autoCalls{}, autoPrinted{}, padMarks{}, lastPad{}, nextPrint{};
    bool padHeld{};
    Profile saved{}, candidate{};
    bool have{}, owns{}, queued{}, needFast{}, fast{}, watching{};
    U now{}, since{}, checked{}, deadline{}, firstAt{}, lastAt{}, phase{}, readyAt{}, launchAt{}, opIndex{}, opStart{};
    U lastProgress{}, nextStats{}, lastMission{}, seen{}, shown{}, reportAt{};
    U counts[std::size(id::observed)]{};
    float closest{};
    Ped driver{}, passenger{};
    Vehicle car{};
    Vector3 wp{};
    const Seq* seq{};
    char status[256]{};
    void tell(const char* why) {
        snprintf(status,sizeof status,"%s",why);
        api->notify(ctx(),status); log("PD1 %s",status);
    }
    bool learning() const { return mode==Waiting || mode==Ready || mode==Window; }
    bool moving() const { return mode==Starting || mode==Driving; }
    void stop(const char* why, bool relinquish=true) {
        if (mode==Observing) {
            log("PD1 observation-end driver_calls=%u marks=%u last_mission=%u",seen,phase,lastMission);
            for (U i=0; i<std::size(id::observed); ++i)
                if (counts[i]) log("PD1 count %s %u",id::observed[i].name,counts[i]);
        }
        if (mode==Auto)
            log("PD1 auto-end phases=%u calls=%u pad=%u eligible=%u",phase,autoCalls,padMarks,U(autoValid));
        armed=false;
        Batch pending{};
        const bool complete = observer.take(pending);
        observer.close();
        if (owns && relinquish && complete && !pending.n) release(driver,car,mode==Starting);
        owns=queued=needFast=fast=false; seq=nullptr;
        mode=Idle; car={}; driver={}; passenger={};
        if (why) tell(why);
    }
    bool watchAll(bool partial=false) {
        if (watching) return true;
        U ok=0;
        for (auto b: id::observed) {
            if (!nativeExists(b.value) || !nativeWatch(b.value,watch)) {
                log("PD1 unavailable watcher %s",b.name);
                if (!partial) { tell("监听不完整，已禁用复用，可尝试仅观察"); return false; }
            } else ++ok;
        }
        watching=ok==std::size(id::observed);
        if (!ok) tell("当前环境无法监听驾驶调用");
        else if (!watching) log("PD1 observer partial=%u",ok);
        return ok!=0;
    }
    bool begin(Scene& s) {
        if (mode!=Idle) { tell("请先停止当前操作"); return false; }
        if (const char* reason=s.read()) { tell(reason); return false; }
        if (!freeRoam()) { tell("未确认自由活动，请稍后重试"); return false; }
        if (!roadCar(s.model)) { tell("请用支持的普通公路汽车"); return false; }
        if (s.left<100.f) { tell("请设置较远的 GPS 路点"); return false; }
        return true;
    }
    void bind(const Scene& s) {
        armed=false;
        driver=s.driver; car=s.car; passenger=s.front; wp=s.wp;
        since=checked=lastAt=now;
        observer.open(driver,car);
    }
    void arm() {
        if (mode!=Idle) return tell("请先停止当前模式");
        armed=true; autoCheck=now; armUntil=now+120000;
        tell("等候双人副驾 · 从普通驾驶开始");
    }
    void tryAuto() {
        if (!armed || now<autoCheck) return;
        if (now>armUntil) { armed=false; return; }
        autoCheck=now+1500;
        Scene s;
        if (const char* reason=s.read(true)) {
            if (autoCheck<4000) log("PD1 auto-await %s",reason);
            return;
        }
        if (s.me!=s.front || !s.pair() || !live(s.driver)) {
            if (s.driver.valid() && s.me!=s.driver && !s.pair()) {
                log("PD1 auto waiting: otherDriver=%d n=%d mission=%u passengerSlot=%d",int(s.other==s.driver),s.passengers,s.mission,s.passengerSlot);
                autoCheck=now+5000;
            }
            return;
        }
        if (!freeRoam()) { log("PD1 auto waiting on free roam"); autoCheck=now+9000; return; }
        if (!watchAll(true)) { armed=false; return; }
        autoValid=watching && s.mission==route && roadCar(s.model) && invoke<BOOL>(id::IS_WAYPOINT_ACTIVE);
        if (invoke<BOOL>(id::IS_WAYPOINT_ACTIVE)) s.wp=invoke<Vector3>(id::_GET_WAYPOINT_COORDS);
        candidate=Profile{}; candidate.car=s.model;
        bind(s); mode=Auto; phase=0; collecting=pendingProof=padHeld=false;
        autoCalls=autoPrinted=padMarks=lastPad=0; nextPrint=nextStats=now;
        reader={};
        lastMission=s.mission;
        log("PD1 auto-seat driver=other passenger=me physical_index=%d count=%d",s.passengerSlot,s.passengers);
        log("PD1 auto-start seat=pair model=%016llX mission=%u wp=%d full=%u eligible=%u",
            s.model,s.mission,invoke<BOOL>(id::IS_WAYPOINT_ACTIVE),U(watching),U(autoValid));
        tell("自动记录中 · 原版加速、减速各两次 · 每次间隔 4 秒");
    }
    void confirm() {
        if (!pendingProof || mode!=Idle || candidate.check()) return tell("暂无完整的自动样本");
        saved=candidate; have=true; pendingProof=false;
        log("PD1 paired auto-confirmed fast=%08X normal=%08X model=%016llX",saved.edge[0].style(),saved.edge[1].style(),saved.car);
        tell("已确认两轮自动采样，单人试用已解锁");
    }
    void autoTick(const Scene& s,const Batch& b) {
        if (!s.pair() || s.driver!=driver || s.me!=passenger || s.car!=car || !live(driver))
            return stop("自动记录结束，座位或车辆变化");
        const bool point=invoke<BOOL>(id::IS_WAYPOINT_ACTIVE)!=0;
        if (!point || s.mission!=route || s.model!=candidate.car ||
            dist(wp,invoke<Vector3>(id::_GET_WAYPOINT_COORDS))>8.f) autoValid=false;
        KeroPadStateV1 pad{}; pad.size=sizeof pad;
        if (api->pad_state(ctx(),&pad)==KEROSENE_OK && pad.connected) {
            const bool combo=(pad.buttons & KEROSENE_PAD_RIGHT) && ((pad.buttons|pad.pressed)&KEROSENE_PAD_X);
            if (combo && !padHeld && (lastPad==0 || now-lastPad>700)) {
                ++padMarks; lastPad=now;
                log("PD1 auto-pad t=%u toggle=%u mission=%u calls=%u",now,padMarks,s.mission,autoCalls);
            }
            padHeld=combo;
        }
        reader.report(s,now,padMarks,lastPad==now);
        if (now>=nextPrint) { autoPrinted=0; nextPrint=now+10000; }
        if (now>=nextStats || lastMission!=s.mission) {
            if (autoPrinted<25) {
                log("PD1 auto-state t=%u mission=%u wp=%d speed_mps=%.2f calls=%u pad=%u eligible=%u",
                    now,s.mission,int(point),s.speed,autoCalls,padMarks,U(autoValid));
                ++autoPrinted;
            }
            nextStats=now+4000; lastMission=s.mission;
        }
        for (U i=0;i<b.n;++i) {
            auto e=b.data[i]; ++autoCalls;
            if (autoPrinted<25) { trace(e,"automatic",phase+1); ++autoPrinted; }
            if (!autoValid) continue;
            if (!collecting) {
                if (now-since<1000 || (phase && now-lastAt<2000)) { autoValid=false; continue; }
                autoOrigin=e.ms; collecting=true;
            }
            e.call.ms=e.ms-autoOrigin;
            if (!candidate.edge[phase].append(e.call)) autoValid=false;
            lastAt=now;
        }
        if (autoValid && collecting && now-lastAt>=1300) {
            auto& e=candidate.edge[phase];
            if (!e.style() || (phase>=2 && !candidate.edge[phase-2].repeats(e))) {
                autoValid=false;
                log("PD1 auto-diagnostic: missing style or different repeats");
            } else {
                collecting=false; ++phase;
                log("PD1 auto-edge %u count=%u style=%08X",phase,e.n,e.style());
                if (phase==4) {
                    if (const char* why=candidate.check()) return stop(why);
                    pendingProof=true;
                    return stop("两轮匹配 · 请确认刚才顺序为加、减、加、减");
                }
                tell(phase%2?"已记录一次变化，下一次原版减速":"已记录一次变化，下一次原版加速");
            }
        }
        if (now-since>300000) stop("自动记录结束，未形成完整证据");
    }
    void observe() {
        if (mode!=Idle) return tell("请先结束当前操作");
        Scene s;
        if (const char* why=s.read(true)) return tell(why);
        if (!s.solo() && !(s.pair() && live(s.other) && s.front==s.me))
            return tell("仅观察限主角坐副驾由搭档驾驶，或主角单独驾驶");
        if (!freeRoam()) return tell("未确认自由活动，请稍后重试");
        if (!watchAll(true)) return;
        bind(s); mode=Observing; phase=0; seen=shown=0;
        for (auto& n:counts) n=0;
        lastMission=s.mission; nextStats=reportAt=now;
        log("PD1 observation t=%u mission=%u model=%016llX full=%u seat=%s",now,s.mission,s.model,U(watching),s.solo()?"solo":"pair");
        tell(s.solo()?"单人对照观察 45 秒 · 不解锁驾驶":"仅观察 45 秒 · 指令前按标记 · 不解锁驾驶");
    }
    void observeTick(const Scene& s,const Batch& b) {
        const bool seat = passenger.valid() ? s.pair() && s.me==passenger : s.solo();
        if (!seat || s.driver!=driver || s.car!=car || !live(s.driver))
            return stop("观察结束，驾驶位或搭档已变化");
        if (now>=reportAt) { reportAt=now+10000; shown=0; }
        if (now>=nextStats || s.mission!=lastMission) {
            if (shown<24) {
                log("PD1 state t=%u mission=%u speed_mps=%.2f waypoint=%d calls=%u",
                    now,s.mission,s.speed,invoke<BOOL>(id::IS_WAYPOINT_ACTIVE),seen);
                ++shown;
            }
            nextStats=now+2000; lastMission=s.mission;
        }
        for (U i=0;i<b.n;++i) {
            const auto& e=b.data[i]; ++seen; ++counts[e.slot];
            if (shown<24) { trace(e,"observe",phase); ++shown; }
        }
        if (now-since>=45000) stop(seen?"仅观察结束，结果在 ViceHook.log 中":"未观察到所选调用，不能据此判断原版实现");
    }
    void prepare() {
        Scene s;
        if (!begin(s)) return;
        if (!s.pair() || !live(s.other)) return tell("采样需要两位真实主角坐在前排");
        if (!watchAll()) return;
        candidate=Profile{}; candidate.car=s.model; pendingProof=false;
        bind(s);
        mode=Waiting; phase=0; readyAt=0; firstAt=0;
        log("PD1 capture build=%u model=%016llX mission=%u",build,s.model,s.mission);
        tell(s.me==driver ? "现在用原版切到副驾，先保持普通驾驶" : "保持副驾普通驾驶，等待采样提示");
    }
    void mark() {
        if (mode==Observing) {
            ++phase;
            if (!passenger.valid()) {
                log("PD1 observation-mark %u t=%u expected=solo-control",phase,now);
                return tell("单人对照已标记，不会记录为搭档指令");
            }
            log("PD1 observation-mark %u t=%u expected=%s",phase,now,phase%2?"faster":"normal");
            return tell(phase%2?"已标记 · 现在选择原版加速":"已标记 · 现在选择原版减速");
        }
        if (mode!=Ready) return tell("先准备采样，等普通驾驶稳定或上一轮完成");
        if (now-lastAt < 1000) return tell("请等原版任务稳定后再标记");
        mode=Window; deadline=now+7500; firstAt=0; since=now;
        log("PD1 mark %u %s",phase+1,phase%2?"normal":"faster");
        tell(phase%2 ? "7 秒内用原版发一次「减速」" : "7 秒内用原版发一次「加速」");
    }
    void ready() {
        mode=Ready; deadline=now+45000;
        char msg[160]{};
        snprintf(msg,sizeof msg,"第 %u/4 次 · 先按标记，再选原版「%s」",phase+1,phase%2?"减速":"加速");
        tell(msg);
    }
    void sample(const Scene& s, const Batch& b) {
        if (!s.pair() || s.driver!=driver || s.front!=passenger || !live(driver) || !live(passenger))
            return stop("采样中止，前排身份或座位发生变化");
        if (mode==Waiting) {
            if (now-since>45000) return stop("未确认副驾、双方身份及 GPS 任务 9");
            if (s.me!=passenger) { readyAt=0; return; }
            for (U i=0; i<b.n; ++i) {
                auto e=b.data[i]; trace(e,"base",0); lastAt=now;
                if (e.call.op==Wander) {
                    if (candidate.start.n) return stop("起步任务重复，无法分离普通驾驶");
                    firstAt=e.ms;
                }
                if (candidate.start.n || e.call.op==Wander) {
                    e.call.ms=e.ms-firstAt;
                    if (!candidate.start.append(e.call)) return stop("原版起步调用超出支持范围");
                } else if (e.slot>=4) {
                    // Clear/setup before acquiring the GPS task must not be repurposed.
                    if (e.slot<20) return stop("捕获到额外驾驶任务或司机属性，不能完整复用");
                }
            }
            if (s.mission!=route) { readyAt=0; return; }
            if (!readyAt) readyAt=now;
            if (now-readyAt>=1400 && now-lastAt>=1200) {
                log("PD1 baseline mission=%u calls=%u",s.mission,candidate.start.n);
                ready();
            }
            return;
        }
        if (s.me!=passenger || s.mission!=route) return stop("主角已离开副驾或 GPS 任务已变化");
        if (mode==Ready) {
            if (b.n) { trace(b.data[0],"outside",phase+1); return stop("未标记时出现驾驶操作，已排除本轮样本"); }
            if (now>deadline) stop("等待标记超时");
            return;
        }
        Seq& edge=candidate.edge[phase];
        for (U i=0; i<b.n; ++i) {
            auto e=b.data[i]; trace(e,"edge",phase+1);
            if (!edge.n) {
                if (e.ms < since+150 || e.ms>deadline) return stop("调用发生在指令窗口外，请重新录制");
                firstAt=e.ms;
            }
            e.call.ms=e.ms-firstAt;
            if (!edge.append(e.call)) return stop("遇到未支持的调用、参数或时序，已停止");
            lastAt=now;
        }
        if (!edge.n) {
            if (now>deadline) stop("未捕获目标司机的指令，无法确认原版路径");
            return;
        }
        if (now-firstAt < maxSpan+250 || now-lastAt<1050) return;
        if (!edge.style()) return stop("缺少驾驶行为切换证据，仅有速度不足");
        if (phase>=2 && !candidate.edge[phase-2].repeats(edge)) return stop("同一指令两次结果不同，未采用");
        ++phase;
        if (phase<4) return ready();
        if (const char* reason=candidate.check()) return stop(reason);
        saved=candidate; have=true;
        log("PD1 paired 2x fast=%08X normal=%08X model=%016llX",saved.edge[0].style(),saved.edge[1].style(),saved.car);
        stop("两轮调用一致，单人试用已解锁，可手动保存");
    }
    void schedule(const Seq& s) {
        seq=&s; opIndex=0; opStart=now;
    }
    void runDue() {
        while (seq && opIndex<seq->n && now-opStart>=seq->data[opIndex].ms) {
            const auto& c=seq->data[opIndex++];
            if (c.op==Wander) { owns=true; launchAt=now; }
            issue(c,driver,car);
        }
        if (seq && opIndex==seq->n) seq=nullptr;
    }
    void start() {
        if (!have || saved.check()) return tell("尚无通过核对的搭档样本");
        Scene s;
        if (!begin(s)) return;
        if (!s.solo()) return tell("仅限主角独自坐在驾驶位");
        if (saved.car!=s.model) return tell("请使用采样时的同款车型");
        if (s.mission!=0 || manual()) return tell("先关闭其他自动驾驶，松开驾驶键");
        if (!watchAll()) return;
        bind(s); mode=Starting; owns=false; needFast=saved.needsEdge(); fast=!needFast;
        queued=false; closest=s.left; lastProgress=nextStats=now;
        schedule(saved.first());
        log("PD1 solo start model=%016llX mission=%u",s.model,s.mission);
        runDue();
        tell("已提交原版任务，正在核对 GPS 状态");
    }
    void change() {
        if (mode!=Driving || queued || seq) return tell("请先等待单人任务稳定");
        queued=true;  // revalidate seat, waypoint, game ownership and inputs in tick before any mutation
    }
    void drive(const Scene& s, const Batch& b) {
        if (b.n) { trace(b.data[0],"external",0); return stop("游戏脚本介入，已让出控制",false); }
        if (!s.solo() || s.me!=driver || s.driver!=driver) return stop("驾驶位或乘客发生变化，已停止");
        if (manual()) return stop("已手动接管");
        if (s.mission!=route) {
            if (mode==Starting && (s.mission==0 || s.mission==7)) {
                if (now-launchAt>2000) return stop("未进入 GPS 任务 9，已停止");
                runDue(); return;
            }
            return stop("车辆任务改变，已让出控制",false);
        }
        runDue();
        if (mode==Starting && !seq && now-launchAt>=300) {
            if (needFast) {
                needFast=false; fast=true;
                schedule(saved.edge[0]); runDue(); launchAt=now;
                return;
            }
            mode=Driving; tell(fast ? "单人加速指令已发出 · GPS 任务 9" : "单人普通指令已发出 · GPS 任务 9");
        }
        if (mode==Driving && queued && !seq) {
            queued=false; fast=!fast;
            schedule(saved.edge[fast?0:1]); mode=Starting; launchAt=now; runDue();
        }
        if (s.left<closest-15.f) { closest=s.left; lastProgress=now; }
        if (now-lastProgress>45000 || (closest<50.f && s.left>closest+30.f)) return stop("路线长时间无进展，已交还控制");
        if (now>=nextStats) {
            nextStats=now+2000;
            log("PD1 live mission=%u requested=%s speed_mps=%.2f remaining_m=%.0f",s.mission,fast?"fast":"normal",s.speed,s.left);
        }
    }
    void tick(double dt) {
        if (!std::isfinite(dt) || dt<0) dt=0;
        now+=U(std::clamp(dt*1000.+.5,1.,1000.));
        observer.clock.store(now);
        if (mode==Idle) { tryAuto(); return; }
        Batch b{};
        if (!observer.take(b)) return stop("监听丢帧，已停止本轮",false);
        if (moving() && b.n) { trace(b.data[0],"external",0); return stop("游戏脚本已介入，停止复用",false); }
        if (dt>1.0) return stop("游戏长时间暂停，已停止");
        // getFlowState is a heap scan (238-277 ms on the target). No periodic
        // heap walks during observation. During replay prioritize takeover and
        // ownership checks, then refresh the story guard infrequently.
        if (moving() && manual()) return stop("已手动接管");
        if (moving() && now-checked>=15000) {
            checked=now;
            if (!freeRoam()) return stop("已离开自由活动或剧情状态不可读");
        }
        Scene s;
        if (const char* why=s.read(mode==Observing || mode==Auto)) return stop(why);
        if (mode==Auto) return autoTick(s,b);
        if (mode==Observing) return observeTick(s,b);
        if (s.car!=car || s.model!=(learning()?candidate.car:saved.car) || dist(s.wp,wp)>8.f)
            return stop("车辆或目标已变更，已停止");
        if (learning()) sample(s,b); else drive(s,b);
    }
    void disk(bool save) {
        if (mode!=Idle) return tell("请先停止当前操作");
        if (save && !have) return tell("尚无合格的样本");
        Q model=saved.car;
        if (!save) {
            const auto p=invoke<Ped>(id::PLAYER_PED_ID);
            if (!live(p)) return tell("主角不可用");
            const auto v=invoke<Vehicle>(id::GET_VEHICLE_PED_IS_USING,p,FALSE);
            if (!live(v)) return tell("请先坐进采样时的同款车");
            model=invoke<Q>(id::GET_ENTITY_MODEL,v);
            if (!roadCar(model)) return tell("非支持车型");
        }
        if (!profileIO(saved,model,save)) return tell(save?"未保存，已有文件不会覆盖或目录不可写":"没有匹配车型的合格样本");
        have=true;
        tell(save?"样本已存入 .\\PartnerDriveData":"同车型的样本已读取，未启动驾驶");
    }
};
} // namespace pd
