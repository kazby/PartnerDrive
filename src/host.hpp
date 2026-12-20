#pragma once
#include "observer.hpp"
#include "record_io.hpp"
#include "kerosene_addon.h"
#include <cstdio>
#include <cstdarg>
#include <cmath>

namespace pd {
inline const KeroseneApiV1* api{};
inline void* ctx() { return api->context; }
inline void log(const char* fmt, ...) {
    char buf[480]{};
    va_list a; va_start(a,fmt);
    vsnprintf(buf,sizeof buf,fmt,a); va_end(a);
    api->log(ctx(), KEROSENE_LOG_INFO, buf);
}
inline void trace(const Event& e, const char* phase, U stage) {
    log("PD1 %s %u t=%u %s cells=%u kind=%u value=%08X flags=%08X opt=%u",
        phase,stage,e.ms,id::observed[e.slot].name,e.cells,e.call.op,e.call.value,e.call.flags,e.call.option);
}
using vh::invoke;
inline bool live(Entity p) {
    return p.valid() && invoke<BOOL>(id::DOES_ENTITY_EXIST,p) && !invoke<BOOL>(id::IS_ENTITY_DEAD,p);
}
inline Ped lead(U hash) {
    const auto pc = invoke<Entity>(id::VI_GET_PERSISTENT_CHARACTER,hash);
    return pc.valid() ? invoke<Ped>(id::_GET_PERSCHAR_PED_INDEX,pc) : Ped{};
}
inline bool roadCar(Q key) {
    if (!key) return false;
    for (auto k: cars::special) if (k == key) return true;
    for (auto n: cars::names) if (api->model_key(ctx(), n) == key) return true;
    return false;
}
inline bool manual() {
    for (const U k : {U('W'),U('A'),U('S'),U('D'),U(VK_SPACE),U(VK_LEFT),U(VK_RIGHT),U(VK_UP),U(VK_DOWN)}) {
        if (k >= VK_LEFT && k <= VK_DOWN && (api->get_state(ctx()) & KEROSENE_STATE_MENU_OPEN)) continue;
        if (api->key_state(ctx(),k) & (KEROSENE_INPUT_DOWN|KEROSENE_INPUT_PRESSED)) return true;
    }
    KeroPadStateV1 pad{}; pad.size = sizeof pad;
    if (api->pad_state(ctx(),&pad) != KEROSENE_OK || !pad.connected) return false;
    return std::abs(pad.left_x) > 0.42f || pad.left_trigger > 0.18f || pad.right_trigger > 0.18f;
}
inline bool freeRoam() {
    VhFlow f{};
    return getFlowState(&f) && f.running && f.ticking && !f.busy;
}
inline float dist(Vector3 a, Vector3 b) { return std::hypot(a.x-b.x,a.y-b.y); }
struct Scene {
    Ped me{},driver{},front{},other{};
    Vehicle car{};
    Q model{};
    U mission{};
    int passengers{}, passengerSlot{-2};
    Vector3 wp{};
    float left{},speed{};
    bool solo() const { return driver==me && !front.valid() && passengers==0; }
    bool pair() const {
        return passengers==1 && other.valid() && other!=me &&
               ((driver==other && front==me) || (driver==me && front==other));
    }
    const char* read(bool observing=false) {
        me = invoke<Ped>(id::PLAYER_PED_ID);
        if (!live(me) || invoke<BOOL>(id::IS_PED_DEAD_OR_DYING,me,TRUE)) return "主角不可用";
        car = invoke<Vehicle>(id::GET_VEHICLE_PED_IS_USING,me,FALSE);
        if (!live(car)) return "请先上车";
        driver = invoke<Ped>(id::GET_PED_IN_VEHICLE_SEAT,car,-1);
        front = invoke<Ped>(id::GET_PED_IN_VEHICLE_SEAT,car,0);
        passengers = invoke<int>(id::GET_VEHICLE_NUMBER_OF_PASSENGERS,car);
        model = invoke<Q>(id::GET_ENTITY_MODEL,car);
        mission = invoke<U>(id::GET_ACTIVE_VEHICLE_MISSION_TYPE,car);
        const auto j = lead(0x072B3FF4u), l = lead(0xD058819Fu);
        if ((j==me) == (l==me)) return "无法确认故事主角身份";
        other = j==me ? l : j;
        // This build sometimes leaves seat zero empty even with the partner driving.
        // Never infer a human by the model. Verify both persistent leads, the driver's
        // seat, one passenger and the second vehicle reference. No ped is created.
        if (passengers==1 && other.valid() && other!=me && (driver==other || driver==me)) {
            const Ped expected = driver==me ? other : me;
            if (front==expected) passengerSlot=0;
            else if (live(other) && (driver==other || invoke<Vehicle>(id::GET_VEHICLE_PED_IS_USING,other,FALSE)==car)) {
                for (int seat=1;seat<=14;++seat) {
                    auto occupant=invoke<Ped>(id::GET_PED_IN_VEHICLE_SEAT,car,seat);
                    if (occupant==expected) { passengerSlot=seat; break; }
                }
                if (passengerSlot>=1) front=expected;
            }
        }
        const auto index = invoke<int>(id::GET_PLAYER_INDEX);
        // This build's F674... handler resolves both cells of a ped reference.
        if (index < 0 || invoke<int>(id::GET_PLAYER_WANTED_LEVEL,me)!=0) return "通缉或玩家状态不明";
        if (observing) {
            speed=invoke<float>(id::GET_ENTITY_SPEED,car);
            return nullptr;
        }
        if (!invoke<BOOL>(id::IS_WAYPOINT_ACTIVE)) return "请在地图上设置 GPS 路点";
        wp = invoke<Vector3>(id::_GET_WAYPOINT_COORDS);
        left = dist(wp,invoke<Vector3>(id::GET_ENTITY_COORDS,car,FALSE));
        speed = invoke<float>(id::GET_ENTITY_SPEED,car);
        if (!std::isfinite(left) || !std::isfinite(speed) || left < 20.f) return "已到达或路点无效";
        return nullptr;
    }
};
inline bool sameDriver(Ped p, Vehicle v) {
    return live(p) && live(v) && invoke<Ped>(id::PLAYER_PED_ID)==p &&
        invoke<Vehicle>(id::GET_VEHICLE_PED_IS_USING,p,FALSE)==v &&
        invoke<Ped>(id::GET_PED_IN_VEHICLE_SEAT,v,-1)==p;
}
// These are the only live task mutations. No arbitrary native replay.
inline void issue(const Call& c, Ped p, Vehicle v) {
    const auto speed = std::bit_cast<float>(c.value);
    switch (c.op) {
    case Wander: invoke<void>(id::TASK_VEHICLE_DRIVE_WANDER,p,v,speed,c.flags,BOOL(c.option)); break;
    case Style: invoke<void>(id::SET_DRIVE_TASK_DRIVING_STYLE,p,c.value); break;
    case Cruise: invoke<void>(id::SET_DRIVE_TASK_CRUISE_SPEED,p,speed); break;
    case MaxCruise: invoke<void>(id::SET_DRIVE_TASK_MAX_CRUISE_SPEED,p,speed); break;
    }
    log("PD1 solo kind=%u value=%08X flags=%08X opt=%u offset=%u", c.op,c.value,c.flags,c.option,c.ms);
}
inline void release(Ped p,Vehicle v, bool pending) {
    if (!sameDriver(p,v)) return;
    const auto m = invoke<U>(id::GET_ACTIVE_VEHICLE_MISSION_TYPE,v);
    if (m==route || (pending && (m==7 || m==0))) {
        invoke<void>(id::CLEAR_PED_TASKS,p,FALSE,FALSE);
        log("PD1 released same driver, mission=%u",m);
    }
}

// Persistence is opt-in. It never touches the runner, the game or a save folder.
inline constexpr wchar_t dir[] = L".\\PartnerDriveData";
inline bool profileIO(Profile& profile, Q model, bool save) {
    if (!recordIn(dir,profile,model,save)) return false;
    log("PD1 %s .\\PartnerDriveData\\%016llX.kpd",save?"saved":"loaded",model);
    return true;
}
} // namespace pd
