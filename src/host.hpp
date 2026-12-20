#pragma once
#include "bindings.hpp"
#include "profile.hpp"
#include "nativecaller.h"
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
using vh::invoke;
inline bool live(Entity p) {
    return p.valid() && invoke<BOOL>(id::DOES_ENTITY_EXIST,p) && !invoke<BOOL>(id::IS_ENTITY_DEAD,p);
}
inline Ped lead(U hash) {
    const auto pc = invoke<Entity>(id::VI_GET_PERSISTENT_CHARACTER,hash);
    return pc.valid() ? invoke<Ped>(id::_GET_PERSCHAR_PED_INDEX,pc) : Ped{};
}
enum class Kind { Unknown, Road, Bike, Boat, Cycle, Rotor, Plane, Rail, Water };
template<size_t N> inline bool listed(Q key,const char* const (&names)[N]) {
    for (auto name:names) if (api->model_key(ctx(),name)==key) return true;
    return false;
}
inline Kind classKind(U category,Kind fallback) {
    switch (category) {
    case 0: case 2: return Kind::Road;
    case 1: return Kind::Plane;
    case 5: case 6: return Kind::Rotor;
    case 7: return Kind::Bike;
    case 8: return Kind::Cycle;
    case 9: case 10: case 11: return fallback==Kind::Boat?Kind::Boat:Kind::Water;
    case 12: case 13: case 14: return Kind::Rail;
    default: return fallback;
    }
}
// Same game model predicates as the one-shot catalog. These are labels.
// The active vehicle's factory classification is authoritative at dispatch.
inline Kind classify(Q key,Ped driver) {
    if (!key) return Kind::Unknown;
    auto test=[key](Q probe) { return nativeExists(probe) && invoke<BOOL>(probe,key)!=0; };
    if (test(id::MODEL_CYCLE)) return Kind::Cycle;
    if (test(id::MODEL_TWO_WHEEL)) return Kind::Bike;
    if (test(id::IS_THIS_MODEL_A_BOAT)) return listed(key,cars::otherWater)?Kind::Water:Kind::Boat;
    if (test(id::MODEL_CLASS5)) return Kind::Rotor;
    if (test(id::MODEL_CLASS1)) return Kind::Plane;
    if (test(id::IS_THIS_MODEL_A_TRAIN)) return Kind::Rail;
    if (test(id::MODEL_CLASS2) || test(id::MODEL_CLASS0)) return Kind::Road;
    if (driver.valid() && nativeExists(id::IS_PED_ON_ANY_BIKE) &&
        invoke<BOOL>(id::IS_PED_ON_ANY_BIKE,driver)) return Kind::Bike;
    return Kind::Unknown;
}
inline const char* kindName(Kind k) {
    switch (k) {
    case Kind::Road: return "陆地车辆";
    case Kind::Bike: return "摩托";
    case Kind::Boat: return "机动船";
    case Kind::Cycle: return "自行车";
    case Kind::Rotor: return "旋翼类";
    case Kind::Plane: return "固定翼";
    case Kind::Rail: return "轨道车辆";
    case Kind::Water: return "水上载具";
    default: return "其他载具";
    }
}
inline bool manual(bool ignoreGas=false) {
    for (const U k : {U('W'),U('A'),U('S'),U('D'),U(VK_SPACE),U(VK_LEFT),U(VK_RIGHT),U(VK_UP),U(VK_DOWN)}) {
        if (ignoreGas && (k==U('W') || k==VK_UP)) continue;
        if (k >= VK_LEFT && k <= VK_DOWN && (api->get_state(ctx()) & KEROSENE_STATE_MENU_OPEN)) continue;
        if (api->key_state(ctx(),k) & (KEROSENE_INPUT_DOWN|KEROSENE_INPUT_PRESSED)) return true;
    }
    KeroPadStateV1 pad{}; pad.size = sizeof pad;
    if (api->pad_state(ctx(),&pad) != KEROSENE_OK || !pad.connected) return false;
    return (!(api->get_state(ctx()) & KEROSENE_STATE_MENU_OPEN) && (std::abs(pad.left_x)>0.55f || std::abs(pad.left_y)>0.55f)) ||
           pad.left_trigger>0.21f || (!ignoreGas && pad.right_trigger>0.21f);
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
    Vector3 wp{},pos{};
    float left{},speed{};
    U leadId{};
    const char* name() const { return leadId==1?"杰森":leadId==2?"露西娅":"当前角色"; }
    bool atWheel() const { return me.valid() && driver==me; }
    bool deck{};
    bool pair() const {
        return other.valid() && other!=me && driver==other &&
            (deck || (passengers>0 && passengerSlot>=0));
    }
    // Observation only. Never use the other character's vehicle for driving.
    // No nearby search. Require a positive game query about the exact same vehicle.
    bool onDeck(Vehicle v) {
        if (!live(v) || !live(other) || other==me ||
            invoke<Ped>(id::GET_PED_IN_VEHICLE_SEAT,v,-1)!=other) return false;
        const bool on=nativeExists(id::IS_PED_ON_SPECIFIC_VEHICLE) &&
            invoke<BOOL>(id::IS_PED_ON_SPECIFIC_VEHICLE,me,v);
        const bool attached=nativeExists(id::IS_ENTITY_ATTACHED_TO_ENTITY) &&
            invoke<BOOL>(id::IS_ENTITY_ATTACHED_TO_ENTITY,me,v);
        const bool touching=nativeExists(id::IS_ENTITY_TOUCHING_ENTITY) &&
            invoke<BOOL>(id::IS_ENTITY_TOUCHING_ENTITY,me,v);
        const bool standing=nativeExists(id::IS_PED_ON_VEHICLE) &&
            invoke<BOOL>(id::IS_PED_ON_VEHICLE,me,FALSE);
        log("PD6 deck on=%d attached=%d touching=%d standing=%d",int(on),int(attached),int(touching),int(standing));
        return on || attached || (touching && standing);
    }
    const char* read(bool observing=false, bool running=false) {
        me = invoke<Ped>(id::PLAYER_PED_ID);
        if (!live(me) || invoke<BOOL>(id::IS_PED_DEAD_OR_DYING,me,TRUE)) return "主角不可用";
        if (!running) {
            const auto j = lead(0x072B3FF4u), l = lead(0xD058819Fu);
            if (j==me && l!=me) { leadId=1; other=l; }
            if (l==me && j!=me) { leadId=2; other=j; }
        }
        car = invoke<Vehicle>(id::GET_VEHICLE_PED_IS_USING,me,FALSE);
        if (!live(car)) {
            if (!observing || !live(other)) return "请先上车";
            auto candidate=invoke<Vehicle>(id::GET_VEHICLE_PED_IS_USING,other,FALSE);
            if (!live(candidate)) return "未识别到搭档所在的载具";
            if (!onDeck(candidate)) return "未确认你站在搭档驾驶的载具上";
            car=candidate;
            deck=true;
        }
        driver = invoke<Ped>(id::GET_PED_IN_VEHICLE_SEAT,car,-1);
        front = invoke<Ped>(id::GET_PED_IN_VEHICLE_SEAT,car,0);
        passengers = invoke<int>(id::GET_VEHICLE_NUMBER_OF_PASSENGERS,car);
        model = invoke<Q>(id::GET_ENTITY_MODEL,car);
        mission = invoke<U>(id::GET_ACTIVE_VEHICLE_MISSION_TYPE,car);
        // This build sometimes leaves seat zero empty even with the partner driving.
        // Identity labels and the observer never restrict the driver's passengers.
        if (!atWheel() && passengers>0 && driver.valid()) {
            const Ped expected = me;
            if (front==expected) passengerSlot=0;
            else if (live(driver)) {
                for (int seat=1;seat<=14;++seat) {
                    auto occupant=invoke<Ped>(id::GET_PED_IN_VEHICLE_SEAT,car,seat);
                    if (occupant==expected) { passengerSlot=seat; break; }
                }
            }
        }
        if (observing && !deck && !atWheel() && passengerSlot<0 && driver==other)
            deck=onDeck(car);
        if (deck && driver!=other) return "搭档已离开驾驶位";
        const auto index = invoke<int>(id::GET_PLAYER_INDEX);
        // This build's F674... handler resolves both cells of a ped reference.
        if (index < 0 || (!observing && !running && invoke<int>(id::GET_PLAYER_WANTED_LEVEL,me)!=0)) return "通缉或玩家状态不明";
        if (observing) {
            if (invoke<BOOL>(id::IS_WAYPOINT_ACTIVE)) {
                wp=invoke<Vector3>(id::_GET_WAYPOINT_COORDS);
                pos=invoke<Vector3>(id::GET_ENTITY_COORDS,car,FALSE);
                left=dist(wp,pos);
            }
            speed=invoke<float>(id::GET_ENTITY_SPEED,car);
            return nullptr;
        }
        if (!invoke<BOOL>(id::IS_WAYPOINT_ACTIVE)) return "请在地图上设置 GPS 路点";
        wp = invoke<Vector3>(id::_GET_WAYPOINT_COORDS);
        pos = invoke<Vector3>(id::GET_ENTITY_COORDS,car,FALSE);
        left = dist(wp,pos);
        speed = invoke<float>(id::GET_ENTITY_SPEED,car);
        if (!std::isfinite(left) || !std::isfinite(wp.z) || !std::isfinite(speed) || left < 20.f) return "已到达或路点无效";
        return nullptr;
    }
};
inline bool sameDriver(Ped p, Vehicle v) {
    return live(p) && live(v) && invoke<Ped>(id::PLAYER_PED_ID)==p &&
        invoke<Vehicle>(id::GET_VEHICLE_PED_IS_USING,p,FALSE)==v &&
        invoke<Ped>(id::GET_PED_IN_VEHICLE_SEAT,v,-1)==p;
}
// Actual script call, 7 cells (vehicle x2, mode, vector x2, target m/s, style).
// Driver stays in the driver's seat and receives no wander / weapon / input task.
inline void command(Vehicle car,Vector3 wp,Setting t) {
    const int mode=t.mode;
    invoke<void>(id::VEHICLE_482,car,mode,wp,t.speed,t.flags);
    log("PD5 send native=%016llX mode=%d speed=%.4f style=%08X",id::VEHICLE_482,mode,t.speed,t.flags);
}
inline void boatCommand(Ped driver,Vehicle boat,Vector3 wp,Setting t) {
    // 10 cells. The actual pilot and the actual boat each take two cells.
    invoke<void>(id::VESSEL_543,driver,boat,wp,t.speed,int(t.flags),boatP5,boatP6);
    log("PD6 send native=%016llX type=543 speed=%.4f style=%08X p5=%.4f flags=%d",
        id::VESSEL_543,t.speed,t.flags,boatP5,boatP6);
}
inline bool active482(Vehicle v) { return invoke<BOOL>(id::HAS_482,v)!=0; }
inline int state482(Vehicle v) { return invoke<int>(id::STATE_482,v); }
} // namespace pd
