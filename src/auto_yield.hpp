// SirenYield mechanics adapted from Doffo-1/SirenMod v2.0.0 and nilszh/make-way v1.0.
// MIT (c) 2026 Doffo-1 and nilszh, see vendor/licenses and SOURCES.md.
// Only confirmed partner driving calls this code. No siren or light dependencies.
#pragma once
#include "task_read.hpp"
#include "yield_policy.hpp"
namespace pd::way {
constexpr U nearbyMax=32, perTick=8;
// The result belongs to the game's script heap. Copy the handles in this tick,
// before the next native call. Never retain or dereference the pointer directly.
struct Nearby {
    Vehicle vehicles[nearbyMax]{};
    U count{};
    bool read(Ped self) {
        count=0;
        alignas(16) Q out[8]{};
        invoke<void>(id::GET_PED_NEARBY_VEHICLES,self,reinterpret_cast<Q>(out));
        const Q addr=out[0];
        if (!addr) return true;
        struct Header { U count,capacity,stride; } h{};
        if (!driveview::address(addr) || (addr&7) || !driveview::read(addr+8,h) ||
            h.stride!=sizeof(Entity) || h.count>nearbyMax ||
            (h.capacity && h.count>h.capacity)) return false;
        if (!h.count) return true;
        if (!driveview::address(addr+0x28) ||
            !memRead(reinterpret_cast<const void*>(addr+0x28),vehicles,sizeof(Entity)*h.count)) return false;
        count=h.count;
        return true;
    }
};
// The generic mission boolean can also be true on ambient traffic. Compare
// population for BOTH the driver and vehicle. Exclude patrols, scripted actors,
// deliveries and unclassified entities (see Kerosene game.cpp and world.cpp).
inline bool street(Entity e) {
    const U pop=invoke<U>(id::GET_ENTITY_POPULATION_TYPE,e);
    return pop>=1 && pop<=6 && pop!=3;
}
inline bool validVehicle(Vehicle v) {
    return live(v) && invoke<BOOL>(id::IS_ENTITY_A_VEHICLE,v) && street(v);
}
inline bool ordinaryDriver(Ped p,Vehicle v,Ped self) {
    return p!=self && live(p) && invoke<BOOL>(id::IS_ENTITY_A_PED,p) &&
        !invoke<BOOL>(id::IS_PED_A_PLAYER,p) && street(p) &&
        invoke<Vehicle>(id::GET_VEHICLE_PED_IS_USING,p,FALSE)==v;
}
struct Actor {
    Vehicle car{};
    Ped driver{};
    Q model{};
    U started{},released{};
    int side{};
    float resumeSpeed{};
    bool active{},cross{};
    MovingGoal goal{};
    bool early{};
    bool cooling(U now) const {
        // Do not pull a car aside again just because it rejoined traffic
        // before being passed. Keep the original request's 10 second window.
        return now-released<cooldown || (early && now-started<passTimeout);
    }
    bool matches(Ped self,Vehicle mine) const {
        return car!=mine && driver!=self && validVehicle(car) &&
            invoke<Q>(id::GET_ENTITY_MODEL,car)==model &&
            invoke<Ped>(id::GET_PED_IN_VEHICLE_SEAT,car,-1)==driver &&
            ordinaryDriver(driver,car,self);
    }
    void resume(U now,Ped self,Vehicle mine) {
        if (!active) return;
        active=false; released=now; goal={};
        if (matches(self,mine)) {
            // As in SirenMod, ask the same driver to rejoin traffic. This is
            // a new ambient wander task, not a reconstruction of its old route.
            invoke<void>(id::TASK_VEHICLE_DRIVE_WANDER,driver,car,resumeSpeed,wanderFlags,FALSE);
        } else *this={};
    }
};
struct Yield {
    // Up to 32 new vehicles in one query. Keep active requests and recently
    // released sides separately from the transient script array. Bound memory
    // use even on a very long road trip. Never evict an active driver.
    static constexpr U slots=96;
    Actor records[slots]{};
    // The queue contains value handles only. An active driver keeps a local
    // reference line for the shift, never a pointer into the script heap.
    Nearby queue{};
    U next{}, advanceAt=slots;
    bool pending() const { return next<queue.count || advanceAt<slots; }
    void discard() { next=queue.count=0; advanceAt=slots; }
    // A model's class is constant. Cache positive classifications only, never
    // an NPC's eligibility. A hash collision is just a cache miss.
    Q models[64]{};
    bool roadModel(Q key) {
        if (!key) return false;
        auto& known=models[(key^(key>>32))&63u];
        if (known==key) return true;
        const Kind k=classify(key,Ped{});
        if (k!=Kind::Road && k!=Kind::Bike) return false;
        known=key;
        return true;
    }
    bool enabled=true, crossStop{}, available{}, canCross{}, scheduled{}, used{};
    U lastScan{};
    void init() {
        for (Q fn : {id::GET_PED_NEARBY_VEHICLES,id::GET_ENTITY_FORWARD_VECTOR,
                     id::GET_ENTITY_POPULATION_TYPE,id::IS_ENTITY_A_PED,id::IS_ENTITY_A_VEHICLE,
                     id::IS_PED_A_PLAYER,id::TASK_VEHICLE_DRIVE_STRAIGHT_TO_POINT,
                     id::TASK_VEHICLE_DRIVE_WANDER})
            if (!nativeExists(fn)) return;
        available=true;
        canCross=nativeExists(id::TASK_VEHICLE_TEMP_ACTION);
    }
    // A queue may roll and stop repeatedly. Release each pending command
    // once, but retain side and cooldown while the same drive continues.
    void release(U now,bool crossingOnly=false) {
        if (!crossingOnly) discard();
        if (!used) return;
        bool any=false;
        for (const auto& a:records) if (a.active && (!crossingOnly || a.cross)) { any=true; break; }
        if (!any) return;
        const bool ready=gameStoryKnown() && !transitioning();
        const Ped self=ready?invoke<Ped>(id::PLAYER_PED_ID):Ped{};
        const bool canResume=live(self);
        const Vehicle mine=canResume?invoke<Vehicle>(id::GET_VEHICLE_PED_IS_USING,self,FALSE):Vehicle{};
        for (auto& a:records) if (a.active && (!crossingOnly || a.cross)) {
            if (canResume) a.resume(now,self,mine);
            else a={};
        }
    }
    void reset(U now) {
        scheduled=false;
        discard();
        if (!used) return;
        release(now);
        for (auto& a:records) a={};
        used=false;
    }
    Actor* choose(Vehicle car,U now) {
        Actor* candidate=nullptr;
        Actor* oldest=nullptr;
        for (auto& a:records) {
            if (a.car==car)
                return (a.active || a.cooling(now))?nullptr:&a;
            if (a.active) continue;
            if (!a.car.valid()) candidate=&a;
            else if (!a.cooling(now) && (!oldest || now-a.started>now-oldest->started))
                oldest=&a;
        }
        return candidate?candidate:oldest;
    }
    U advance(const Road& road,const Scene& s,U now) {
        // Passing a queue or expiring several requests together should not
        // concentrate every resume check in one frame. Explicit takeover and
        // unloading still release all outstanding requests synchronously.
        U actions=0;
        while (advanceAt<slots && actions<perTick) {
            auto& a=records[advanceAt++];
            if (!a.active || now-a.started<=now-lastScan) continue;
            const bool rolling=a.goal.lead>0.f;
            // The ten-second limit includes both the shift and the pass.
            const U timeout=a.cross?crossTimeout:
                (rolling && !a.goal.shifted?shiftTimeout:passTimeout);
            if (now-a.started<timeout) {
                if (!live(a.car)) { a={}; continue; }
                const auto pos=invoke<Vector3>(id::GET_ENTITY_COORDS,a.car,TRUE);
                if (position(pos) && !road.passed(pos,a.cross)) {
                    if (!rolling) continue;
                    const auto step=a.goal.step(pos,road);
                    if (step==MovingGoal::Step::Hold) {
                        const auto v=invoke<float>(id::GET_ENTITY_SPEED,a.car);
                        if (std::isfinite(v) && v>.05f &&
                            (!a.goal.shifted || v>=a.resumeSpeed*.55f)) continue;
                        // A blocked car should resume its ordinary traffic AI
                        // rather than sitting on a point until the deadline.
                    }
                    if (step==MovingGoal::Step::Slide) {
                        const auto v=invoke<float>(id::GET_ENTITY_SPEED,a.car);
                        Axis h{};
                        if (std::isfinite(v) && v>=a.resumeSpeed*.55f &&
                            h.from(invoke<Vector3>(id::GET_ENTITY_FORWARD_VECTOR,a.car)) &&
                            a.goal.forward.forward(h.x,h.y)>.92f) {
                            ++actions;
                            if (!a.matches(s.me,s.car)) {
                                a.active=false; a.released=now; a.early=true; a.goal={};
                                continue;
                            }
                            invoke<void>(id::TASK_VEHICLE_DRIVE_STRAIGHT_TO_POINT,a.driver,a.car,
                                         a.goal.point(pos.z),a.resumeSpeed,2.f,0u,FALSE);
                            continue;
                        }
                    }
                    a.early=true;
                }
            } else if (rolling) a.early=true;
            a.resume(now,s.me,s.car);
            ++actions;
        }
        return actions;
    }
    void offer(Vehicle car,Actor* slot,const Scene& s,const Road& road,Vector3 p,U now) {
        if (!invoke<BOOL>(id::IS_ENTITY_A_VEHICLE,car) || !street(car)) return;
        Axis h{};
        if (!h.from(invoke<Vector3>(id::GET_ENTITY_FORWARD_VECTOR,car))) return;
        const Traffic k=road.classify(p,h,crossStop && canCross);
        if (k==Traffic::None) return;
        const auto driver=invoke<Ped>(id::GET_PED_IN_VEHICLE_SEAT,car,-1);
        if (!ordinaryDriver(driver,car,s.me)) return;
        const auto model=invoke<Q>(id::GET_ENTITY_MODEL,car);
        if (!roadModel(model)) return;
        const auto speed=invoke<float>(id::GET_ENTITY_SPEED,car);
        if (!std::isfinite(speed) || speed<0) return;
        // A stopped same-direction car may be waiting for a light. Do not give
        // it a zero-speed task or a launch speed. Check again on the next scan.
        if (k==Traffic::Same && speed==0.f) return;
        const bool cross=k==Traffic::Crossing;
        const bool kept=slot->car==car && slot->driver==driver && slot->model==model &&
            !slot->cross && now-slot->started<sideKeep;
        const int dir=kept?slot->side:selectSide(k,road.side(p));
        MovingGoal goal{};
        if (k==Traffic::Same) goal.begin(p,h,speed,dir);
        // Only use a confirmed driver, never SirenMod's seat-zero fallback.
        if (invoke<Ped>(id::GET_PED_IN_VEHICLE_SEAT,car,-1)!=driver) return;
        if (cross) {
            invoke<void>(id::TASK_VEHICLE_TEMP_ACTION,driver,car,brakeAction,int(crossTimeout));
        } else {
            const auto point=k==Traffic::Same?goal.point(p.z):target(p,h,speed,dir);
            invoke<void>(id::TASK_VEHICLE_DRIVE_STRAIGHT_TO_POINT,driver,car,point,pace(k,speed),2.f,0u,FALSE);
        }
        *slot={car,driver,model,now,0,dir,rejoinPace(k,speed),true,cross,goal,false};
        used=true;
    }
    void update(const Scene& s,U now,int expectedMode) {
        if (!available || !enabled) return;
        if (s.mission) return reset(now);
        if (s.speed<startSpeed || (api->get_state(ctx())&KEROSENE_STATE_MENU_OPEN)) {
            scheduled=false;
            return release(now);
        }
        const bool fresh=!scheduled || (!pending() && now-lastScan>=interval);
        if (!fresh && !pending()) return;
        if (!active482(s.car) || state482(s.car)!=expectedMode) return reset(now);
        Road road{};
        if (!road.begin(s.pos,invoke<Vector3>(id::GET_ENTITY_FORWARD_VECTOR,s.car),s.speed))
            return reset(now);
        if (fresh) {
            lastScan=now; scheduled=true;
            discard();
            if (!queue.read(s.me)) return release(now);
            if (!used && !queue.count) return;
            if (used) advanceAt=0;
        }
        // getFlowState walks the story heaps (ViceHook src/events.cpp:101).
        // It belongs only at driving handoff/recovery, never on traffic ticks.
        // Scene and the 482 tests above are fresh even for a follow-up batch.
        if (transitioning() || manual() || !sameDriver(s.me,s.car) ||
            invoke<U>(id::GET_ACTIVE_VEHICLE_MISSION_TYPE,s.car)) return reset(now);
        // New offers, moving targets and normal releases share one budget.
        U checked=advance(road,s,now);
        while (next<queue.count && checked<perTick) {
            const auto car=queue.vehicles[next++];
            if (!car.valid() || car==s.car) continue;
            auto* slot=choose(car,now);
            if (!slot || !live(car)) continue;
            const auto p=invoke<Vector3>(id::GET_ENTITY_COORDS,car,TRUE);
            if (!road.inRange(p,crossStop && canCross)) continue;
            ++checked;
            offer(car,slot,s,road,p,now);
        }
    }
};
} // namespace pd::way
