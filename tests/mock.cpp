// This is an offline test double only. Never install it or copy it to a runner.
#define PD_MOCK
#include "mock.hpp"
#include <cstring>
#include <cstdio>
using namespace mock;
static World w;
static Q ret[16];
MOCK_API World* pd_test_world() { return &w; }
MOCK_API U getGameVersion() { return w.game; }
MOCK_API U getHookVersion() { return w.hookv; }
MOCK_API bool gameStoryKnown() { return w.story; }
MOCK_API BOOL getFlowState(int* out) { out[0]=1; out[1]=w.free; out[2]=0; out[3]=1; return w.readFlow; }
MOCK_API BOOL nativeExists(Q i) { return i!=w.unavailable; }
MOCK_API BOOL nativeWatch(Q idValue, W cb) {
    if (w.badWatch==idValue) return 0;
    for (size_t i=0; i<std::size(id::observed); ++i) if (id::observed[i].value==idValue) {
        w.watchers[i]=cb; ++w.watches; return 1;
    }
    ++w.unexpected;
    return 0;
}
MOCK_API void nativeInit(Q i) { w.request={}; w.request.id=i; }
MOCK_API void nativePush64(Q a) {
    auto& r=w.request;
    if (r.n>=16) std::abort();
    r.arg[r.n++]=a;
}
template<class T> Q* result(T value) {
    std::memset(ret,0,sizeof ret); std::memcpy(ret,&value,sizeof value); return ret;
}
MOCK_API Q* nativeCall() {
    ++w.calls;
    const Request& r=w.request;
    const auto* a=r.arg;
    auto require=[&](int n) {
        if (r.n!=n) { std::fprintf(stderr,"cell mismatch %llX %d != %d\n",r.id,r.n,n); std::abort(); }
    };
    Entity p{a[0],a[1]};
    using namespace id;
    switch (r.id) {
    case PLAYER_PED_ID: require(0); return result(w.me);
    case DOES_ENTITY_EXIST: require(2); return result(int(p.valid()));
    case IS_ENTITY_DEAD: require(2); return result(int(p==w.me && w.dead));
    case IS_PED_DEAD_OR_DYING: require(3); return result(int(w.dead));
    case GET_VEHICLE_PED_IS_USING: require(3); return result(w.car);
    case GET_PED_IN_VEHICLE_SEAT: require(3); return result(U(a[2])==0xffffffffU?w.driver:w.front);
    case GET_VEHICLE_NUMBER_OF_PASSENGERS: require(2); return result(w.count);
    case GET_ENTITY_MODEL: require(2); return result(w.model);
    case VI_GET_PERSISTENT_CHARACTER: require(1); return result(a[0]==0x072B3FF4u?jp:lp);
    case _GET_PERSCHAR_PED_INDEX: require(2); return result(p==jp?j:l);
    case GET_PLAYER_INDEX: require(0); return result(0);
    case GET_PLAYER_WANTED_LEVEL: require(2); if (p!=w.me) std::abort(); return result(w.wanted);
    case GET_ENTITY_COORDS: require(3); return result(w.at);
    case GET_ENTITY_SPEED: require(2); return result(14.f);
    case IS_WAYPOINT_ACTIVE: require(0); return result(int(w.active));
    case _GET_WAYPOINT_COORDS: require(0); return result(w.wp);
    case GET_ACTIVE_VEHICLE_MISSION_TYPE: require(2); return result(w.mission);
    case TASK_VEHICLE_DRIVE_WANDER: require(7); if (w.react) w.mission=route; break;
    case SET_DRIVE_TASK_DRIVING_STYLE:
    case SET_DRIVE_TASK_MAX_CRUISE_SPEED:
    case SET_DRIVE_TASK_CRUISE_SPEED: require(3); break;
    case CLEAR_PED_TASKS: require(4); w.mission=0; break;
    default: ++w.unexpected; std::abort();
    }
    if (w.n>=96) std::abort();
    w.written[w.n++]=r;
    return result(0);
}
