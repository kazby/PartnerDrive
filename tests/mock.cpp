// This is an offline test double only. Never install it or copy it to a runner.
#define PD_MOCK
#include "mock.hpp"
#include <cstring>
#include <cstdio>
using namespace mock;
static World w;
static Q ret[16];
// Isolated values: no process or game memory is used. The mock maps only known requests.
static constexpr Q img=0x100000000ULL,pobj=0x200000000ULL,vobj=0x200100000ULL;
static constexpr Q pt=0x210000000ULL,vt=0x220000000ULL,pdsc=0x230000000ULL,vdsc=0x240000000ULL;
static constexpr Q pc=0x250000000ULL,vc=0x260000000ULL,tree=0x270000000ULL,task=0x280000000ULL;
static void* resolvePed(const Entity* in) { return *in==w.driver ? reinterpret_cast<void*>(pobj) : nullptr; }
static void getHandle(void* entity,Entity* output,int mode) {
    if (mode!=2 || reinterpret_cast<Q>(entity)!=vobj) std::abort();
    *output=w.view==3?Vehicle{}:w.car;
}
MOCK_API void* gameFn(const char* n) {
    if (std::strcmp(n,"entity.ref")==0) return reinterpret_cast<void*>(resolvePed);
    if (std::strcmp(n,"entity.handle")==0) return reinterpret_cast<void*>(getHandle);
    return nullptr;
}
MOCK_API void* getGameImage(size_t* len) { *len=0xB06D000; return w.view?reinterpret_cast<void*>(img):nullptr; }
MOCK_API BOOL memRead(const void* address,void* out,size_t size) {
    ++w.reads;
    auto code=[&](std::initializer_list<unsigned char> b) {
        if (size!=b.size()) std::abort();
        std::memcpy(out,b.begin(),size); return w.view!=2;
    };
    auto scalar=[&](auto value) {
        if (size!=sizeof value) std::abort();
        std::memcpy(out,&value,size); return 1;
    };
    switch (reinterpret_cast<Q>(address)) {
    case img+0x4dd7540: return code({0x89,0xc8,0x25,0,0,0x3e,0,0x3d,0,0,6,0});
    case img+0x4dd7562: return code({0x83,0xc1,0x47,0x0f,0xb7,0x04,0x48});
    case img+0x44eef8e: return code({0x48,0x8b,0x80,0x98,0x08,0,0});
    case img+0x4fe39f0: return code({0x89,0xc8,0x25,0,0,0x3e,0,0x3d,0,0,4,0});
    case img+0x4fe3a12: return code({0x83,0xc1,0x2c,0x0f,0xb7,0x04,0x48});
    case img+0x44f6609: return code({0x48,0x8b,0x48,0x78});
    case img+0x51a56d0: return code({0x48,0x63,0x41,0x10,0x48,0x85,0xc0,0x78,6,0x48,0x8b,0x44,0xc1,0x20,0xc3});
    case img+0x3d674ae: return code({0x8b,0x80,0xd0,0,0,0});
    case img+0x20f43d7: return code({0x89,0xb0,0x40,1,0,0});
    case img+0x53e5ef0: return code({0x48,0x81,0xc1,0,1,0,0});
    case img+0x53e5f08: return code({0xc5,0xfa,0x11,0x81,0xd4,0,0,0});
    case pobj+0x9c: return scalar(U(0x60003));
    case vobj+0x9c: return scalar(U(0x40002));
    case img+0xABBEECC: case img+0xABBDFE4: return scalar(U(128));
    case img+0xABBEED8: return scalar(pt);
    case img+0xABBEEE8: return scalar(pdsc);
    case img+0xABBDFF0: return scalar(vt);
    case img+0xABBE000: return scalar(vdsc);
    case pt+2*(3*128+0x47): case vt+2*(2*128+0x2c): return scalar(uint16_t(1));
    case pdsc+0x470: return scalar(pc-4096);
    case vdsc+0x2c0: return scalar(vc-4096);
    case pdsc+0x478: case vdsc+0x2c8: return scalar(Q(4096));
    case pc+0x10: return scalar(uint8_t(32));
    case pc+0x898: return scalar(vobj);
    case vc+0x78: return scalar(tree);
    case tree+0x10: return scalar(int(w.view==4?-1:2));
    case tree+0x30: return scalar(task);
    case task+0xd0: return scalar(U(0x1234));
    case task+0x140: return scalar(U(0x804040));
    case task+0x1d4: return scalar(23.25f);
    default: ++w.unexpected; return 0;
    }
}
MOCK_API World* pd_test_world() { return &w; }
MOCK_API U getGameVersion() { return w.game; }
MOCK_API U getHookVersion() { return w.hookv; }
MOCK_API bool gameStoryKnown() { return w.story; }
MOCK_API BOOL getFlowState(int* out) { ++w.flowCalls; out[0]=1; out[1]=w.free; out[2]=0; out[3]=1; return w.readFlow; }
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
    case GET_PED_IN_VEHICLE_SEAT: require(3); return result(U(a[2])==0xffffffffU?w.driver:
         U(a[2])==U(w.passengerSeat)?w.front:Ped{});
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
