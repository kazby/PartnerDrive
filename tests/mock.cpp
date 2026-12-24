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
    if ((w.view==4 && !std::strcmp(n,"entity.ref")) ||
        (w.view==5 && !std::strcmp(n,"entity.handle"))) return nullptr;
    if (std::strcmp(n,"entity.ref")==0) return reinterpret_cast<void*>(resolvePed);
    if (std::strcmp(n,"entity.handle")==0) return reinterpret_cast<void*>(getHandle);
    return nullptr;
}
MOCK_API void* getGameImage(size_t* len) { *len=0xB06D000; return w.view?reinterpret_cast<void*>(img):nullptr; }
MOCK_API BOOL memRead(const void* address,void* out,size_t size) {
    const Q loc=reinterpret_cast<Q>(address);
    if (loc==trafficArray+8) {
        ++w.region.reads;
        if (size!=12) std::abort();
        if (w.region.unreadable) return 0;
        const U fields[]={w.region.count,w.region.capacity,w.region.stride};
        std::memcpy(out,fields,sizeof fields);
        return TRUE;
    }
    if (loc==trafficArray+0x28) {
        ++w.region.reads;
        if (!size || size!=w.region.count*sizeof(Entity) || size>sizeof w.region.nearby) std::abort();
        if (w.region.badList) return 0;
        std::memcpy(out,w.region.nearby,size);
        return TRUE;
    }
    ++w.reads;
    auto code=[&](std::initializer_list<unsigned char> b) {
        if (size!=b.size()) std::abort();
        std::memcpy(out,b.begin(),size); return w.view!=2;
    };
    auto scalar=[&](auto value) {
        if (size!=sizeof value) std::abort();
        std::memcpy(out,&value,size); return 1;
    };
    constexpr Q nav=0x320000000, step=0x2fb90;
    const Q addr=reinterpret_cast<Q>(address);
    if (addr==img+0x7bc7e88) { ++w.navReads; return scalar(Q(w.badGps?0:img+0x7457d40)); }
    if (addr==img+0x7457d40+0x30) return scalar(nav);
    if (addr>=nav+step && addr<nav+4*step) {
        const int i=int((addr-nav)/step)-1;
        auto& row=w.routes[i];
        switch ((addr-nav)%step) {
        case 0x2f990: {
            if (size!=32) std::abort();
            auto bytes=static_cast<unsigned char*>(out); std::memset(bytes,0,size);
            bytes[0]=row.valid?row.state:0; bytes[1]=row.valid?1:0;
            auto xyz=row.goal; ++w.headers[i];
            if (row.unstable && !(w.headers[i]%2)) xyz.x+=50.f;
            std::memcpy(bytes+16,&xyz,sizeof xyz); return 1;
        }
        case 0x2fa10: {
            if (size!=5) std::abort();
            auto b=static_cast<unsigned char*>(out); std::memset(b,0,size);
            b[0]=row.calculating?2:0; b[4]=row.dirty?1:0; return 1;
        }
        case 0x10:return scalar(row.count);
        case 0x2fa70: {
            if (size!=12) std::abort();
            const float meters[]={0,0,row.length}; std::memcpy(out,meters,size); return 1;
        }
        default: ++w.unexpected; return 0;
        }
    }
    switch (reinterpret_cast<Q>(address)) {
    case img+0x4a0186a: return code({0x0d,0x1f,2,0,0,0x89,0x86,0xd0,0,0,0});
    case img+0x3d67687: return code({0x8a,0x8e,0xfa,0,0,0,0xe8,0x5e,0x0d,0xc9,0});
    case img+0x49f83f7: return code({0x80,0xf9,0x0e,0x0f,0x87,0xab,3,0,0,0x0f,0xb6,0xc1});
    case img+0x49f8403: return code({0x48,0x8d,0x15,0xca,0x7a,0xd7,1,0x48,0x63,4,0x82,0x48,1,0xd0,0xff,0xe0});
    case vobj+0xfa: return scalar(uint8_t(w.category>=0?w.category:(w.bike || w.model==301?7:0)));
    case img+0x676fed4: return scalar(int32_t(-30898349));
    case img+0x676fed8: return scalar(int32_t(-30898086));
    case img+0x676fedc: return scalar(int32_t(-30898349));
    case img+0x676fee0: return scalar(int32_t(-30898216));
    case img+0x676fee4: return scalar(int32_t(0));
    case img+0x676fee8: return scalar(int32_t(-30898482));
    case img+0x676feec: return scalar(int32_t(-30898482));
    case img+0x676fef0: return scalar(int32_t(-30898615));
    case img+0x676fef4: return scalar(int32_t(-30898615));
    case img+0x676fef8: return scalar(int32_t(-30898881));
    case img+0x676fefc: return scalar(int32_t(-30898881));
    case img+0x676ff00: return scalar(int32_t(-30898881));
    case img+0x676ff04: return scalar(int32_t(-30898748));
    case img+0x676ff08: return scalar(int32_t(-30898748));
    case img+0x676ff0c: return scalar(int32_t(-30898748));
    case img+0x49f848e: return code({0xe8,221,5,0,0});
    case img+0x49f8aa9: return code({0x0d,38,2,0,0,0x89,0x86,0xd0,0,0,0});
    case img+0x49f8513: return code({0xe8,56,6,0,0});
    case img+0x49f8b89: return code({0x0d,41,2,0,0,0x89,0x86,0xd0,0,0,0});
    case img+0x49f8598: return code({0xe8,67,5,0,0});
    case img+0x49f8b0d: return code({0x0d,37,2,0,0,0x89,0x86,0xd0,0,0,0});
    case img+0x49f861d: return code({0xe8,222,3,0,0});
    case img+0x49f8a2d: return code({0x0d,40,2,0,0,0x89,0x86,0xd0,0,0,0});
    case img+0x49f86a2: return code({0xe8,25,1,0,0});
    case img+0x49f87f9: return code({0x0d,36,2,0,0,0x89,0x86,0xd0,0,0,0});
    case img+0x49f8727: return code({0xe8,4,1,0,0});
    case img+0x49f890b: return code({0x0d,42,2,0,0,0x89,0x86,0xd0,0,0,0});
    case img+0x49f87a1: return code({0xe8,202,1,0,0});
    case img+0x49f89bc: return code({0x0d,39,2,0,0,0x89,0x86,0xd0,0,0,0});
    case img+0x44c8f0e: return code({0xe8,0x7d,0x23,1,0});
    case img+0x44db482: return code({0xba,0xe2,1,0,0});
    case img+0x4a0baf1: return code({0x0d,0xe2,1,0,0});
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
    case tree+0x10: return scalar(int(w.view==4 || !w.taskKind?-1:2));
    case tree+0x30: return scalar(task);
    case task+0xd0: return scalar(w.taskKind);
    case task+0x15c: return scalar(15.f);
    case task+0x260: return scalar(uint8_t(4));
    case task+0x210: return scalar(w.destination);
    case task+0x140: return scalar(w.style);
    case task+0x250: return scalar(w.state);
    case task+0x254: return scalar(w.requestMode?w.requestMode:w.state);
    case task+0x1d4: return scalar(w.speed);
    default: ++w.unexpected; return 0;
    }
}
MOCK_API World* pd_test_world() { return &w; }
MOCK_API U getGameVersion() { return w.game; }
MOCK_API U getHookVersion() { return w.hookv; }
MOCK_API int getHookFeature(const char* name) {
    ++w.featureCalls;
    return w.unavailableFeature && !std::strcmp(name,w.unavailableFeature) ? w.featureStatus : 1;
}
MOCK_API bool gameStoryKnown() { return w.story; }
MOCK_API BOOL getFlowState(int* out) { ++w.flowCalls; out[0]=!w.stopped; out[1]=w.free; out[2]=w.busy; out[3]=1; return w.readFlow; }
MOCK_API BOOL nativeExists(Q i) { return i!=w.unavailable; }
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
    if (r.id==GET_PED_NEARBY_VEHICLES) {
        require(3);
        if (p!=w.me || !a[2] || (a[2]&15)) std::abort();
        ++w.region.scans;
        auto* out=reinterpret_cast<Q*>(a[2]);
        out[0]=w.region.noAddress?1:w.region.count?trafficArray:0;
        if (w.region.dismountDuringScan) w.unseated=true;
        return result(0);
    }
    if (p.valid() && p!=w.me && p!=w.car) for (auto& o:w.region.cars) {
        const bool car=p==o.car;
        if (!car && p!=o.driver) continue;
        ++w.region.calls;
        auto verifyNpcTask=[&]() {
            if (car || o.missing || o.dead || o.offseat || o.vacant || o.humanPlayer ||
                o.carType>=7 || o.driverType>=7 || o.driver==w.me || o.car==w.car ||
                o.car.a!=a[2] || o.car.b!=a[3]) std::abort();
        };
        switch (r.id) {
        case DOES_ENTITY_EXIST: require(2); return result(int(!o.missing));
        case IS_ENTITY_DEAD: require(2); return result(int(o.dead));
        case GET_ENTITY_POPULATION_TYPE: require(2); return result(car?o.carType:o.driverType);
        case IS_ENTITY_A_PED: require(2); return result(int(!car && !o.wrongKind));
        case IS_ENTITY_A_VEHICLE: require(2); return result(int(car && !o.wrongKind));
        case IS_PED_A_PLAYER: require(2); return result(int(o.humanPlayer));
        case GET_ENTITY_MODEL: require(2); return result(o.model);
        case GET_ENTITY_COORDS: require(3); return result(o.at);
        case GET_ENTITY_FORWARD_VECTOR: require(2); return result(o.heading);
        case GET_ENTITY_SPEED: require(2); return result(o.speed);
        case GET_VEHICLE_PED_IS_USING: require(3); return result(o.offseat?Vehicle{}:o.car);
        case GET_PED_IN_VEHICLE_SEAT:
            require(3); if (U(a[2])!=0xffffffffu) std::abort();
            ++o.checks;
            return result(o.vacant || (o.differentSeat && o.checks>1) ? Ped{} : o.driver);
        case TASK_VEHICLE_DRIVE_STRAIGHT_TO_POINT:
            require(10); verifyNpcTask();
            if (U(a[7])!=std::bit_cast<U>(2.f) || a[8] || a[9]) std::abort();
            std::memcpy(&o.target,a+4,sizeof o.target);
            o.desired=std::bit_cast<float>(U(a[6]));
            if (!(o.desired>0) || o.target._w!=0 || !std::isfinite(o.target.x) ||
                !std::isfinite(o.target.y) || !std::isfinite(o.target.z)) std::abort();
            ++o.moves; ++w.region.moves; return result(0);
        case TASK_VEHICLE_DRIVE_WANDER:
            require(7); verifyNpcTask();
            if (a[5]!=0x104083 || a[6]) std::abort();
            o.wanderSpeed=std::bit_cast<float>(U(a[4]));
            if (!(o.wanderSpeed>0.f) || !std::isfinite(o.wanderSpeed)) std::abort();
            ++o.returns; ++w.region.returns; return result(0);
        case TASK_VEHICLE_TEMP_ACTION:
            require(6); verifyNpcTask(); if (a[4]!=27 || a[5]!=8000) std::abort();
            o.holdTime=int(a[5]); ++o.halts; ++w.region.halts;
            return result(0);
        default: ++w.unexpected; std::abort();
        }
    }
    if (w.catalogMask && a[0]==w.model) {
        for (const auto probe : {MODEL_CLASS0,MODEL_CLASS1,MODEL_CLASS2,MODEL_CLASS5,
             MODEL_TWO_WHEEL,MODEL_CYCLE,IS_THIS_MODEL_A_BOAT,IS_THIS_MODEL_A_TRAIN}) {
            if (probe!=r.id) continue;
            const U mask=probe==MODEL_CLASS0?1:probe==MODEL_CLASS1?2:probe==MODEL_CLASS2?4:
                probe==MODEL_CLASS5?8:probe==MODEL_TWO_WHEEL?16:probe==MODEL_CYCLE?32:
                probe==IS_THIS_MODEL_A_BOAT?64:128;
            require(1); return result(int((mask&w.catalogMask)!=0));
        }
    }
    auto matchesGoal=[](Vector3 pos) {
        auto equal=[pos](Vector3 other){ return pos.x==other.x && pos.y==other.y && pos.z==other.z; };
        if (w.active) return equal(w.wp);
        for (const auto& route:w.routes) if (route.valid && equal(route.goal)) return true;
        return false;
    };
    switch (r.id) {
    case IS_SCREEN_FADED_OUT: require(0); return result(int(w.faded));
    case IS_PLAYER_SWITCH_IN_PROGRESS: require(0); return result(int(w.switching));
    case GET_GPS_BLIP_ROUTE_FOUND: require(0); return result(int(w.blip));
    case GET_GPS_BLIP_ROUTE_LENGTH: require(0); return result(w.length);
    case PLAYER_PED_ID: require(0); return result(w.me);
    case DOES_ENTITY_EXIST: require(2); return result(int(p.valid()));
    case IS_ENTITY_DEAD: require(2); return result(int(p==w.me && w.dead));
    case IS_PED_DEAD_OR_DYING: require(3); return result(int(w.dead));
    case GET_VEHICLE_PED_IS_USING: require(3); return result(w.unseated && p==w.me ? Vehicle{}:w.car);
    case GET_PED_IN_VEHICLE_SEAT: require(3); return result(U(a[2])==0xffffffffU?w.driver:
         U(a[2])==U(w.passengerSeat)?w.front:Ped{});
    case GET_VEHICLE_NUMBER_OF_PASSENGERS: require(2); return result(w.count);
    case GET_ENTITY_MODEL: require(2); return result(w.model);
    case VI_GET_PERSISTENT_CHARACTER: require(1); return result(a[0]==0x072B3FF4u?jp:lp);
    case _GET_PERSCHAR_PED_INDEX: require(2); return result(p==jp?j:l);
    case GET_PLAYER_INDEX: require(0); return result(0);
    case GET_PLAYER_WANTED_LEVEL: require(2); if (p!=w.me) std::abort(); return result(w.wanted);
    case GET_ENTITY_COORDS: require(3); return result(w.at);
    case GET_ENTITY_FORWARD_VECTOR: require(2); if(p!=w.car) std::abort(); return result(w.forward);
    case GET_ENTITY_SPEED: require(2); return result(w.actual);
    case IS_ENTITY_IN_AIR: require(2); if(p!=w.car) std::abort(); return result(int(w.airborne));
    case SET_DRIVE_TASK_CRUISE_SPEED: {
        require(3);
        if(p!=w.driver || w.driver!=w.me || (w.taskKind&2047)!=482 || w.mission ||
            std::bit_cast<float>(U(a[2]))<=0.f) std::abort();
        ++w.hints;
        if (!w.ignoreHint) w.speed=U(a[2]);
        return result(0);
    }
    case SET_VEHICLE_FORWARD_SPEED: {
        require(4); const float speed=std::bit_cast<float>(U(a[2]));
        if (p!=w.car || w.me!=w.driver || w.unseated || a[3] || !std::isfinite(speed) ||
            w.airborne || w.mission || w.switching || w.faded || std::abs(speed)>w.actual ||
            ((w.taskKind&2047)!=548 && (w.taskKind&2047)!=549 && (w.taskKind&2047)!=550 && w.taskKind)) std::abort();
        ++w.slows; w.lastSlow=speed;
        if (!w.ignoreSpeed) w.actual=std::abs(speed);
        break;
    }
    case IS_WAYPOINT_ACTIVE: require(0); return result(int(w.active));
    case _GET_WAYPOINT_COORDS: require(0); return result(w.wp);
    case GET_ACTIVE_VEHICLE_MISSION_TYPE: require(2); return result(w.mission);
    case ENGINE_RUNNING: {
        require(2);
        if (p!=w.car || r.id==w.unavailable) std::abort();
        ++w.engineReads;
        const bool current=w.engineOn;
        if (w.relightDuringRead) w.engineOn=true;
        if (w.dismountDuringRead) w.unseated=true;
        return result(int(current));
    }
    case START_ENGINE: require(5);
        if (p!=w.car || a[2]!=1 || a[3]!=1 || a[4] || w.driver!=w.me || w.unseated ||
            w.mission || w.faded || w.switching || r.id==w.unavailable) std::abort();
        if (!w.refuseIgnition) w.engineOn=true;
        if (w.restoreState && w.engineOn) w.state=w.requestMode;
        ++w.engines; return result(0);
    case MODEL_CLASS0: require(1); return result(int(a[0]<301 || a[0]>305));
    case MODEL_CLASS1: case MODEL_CLASS2: case MODEL_CLASS5: require(1); return result(0);
    case MODEL_TWO_WHEEL: require(1); return result(int(a[0]==301 || a[0]==304 || (w.bike && a[0]==w.model)));
    case MODEL_CYCLE: require(1); return result(int(a[0]==304));
    case IS_THIS_MODEL_A_TRAIN: require(1); return result(int(a[0]==305));
    case IS_THIS_MODEL_A_BOAT: require(1);
        return result(int(a[0]==302 || a[0]==303 || (w.boat && a[0]==w.model)));
    case IS_PED_ON_ANY_BIKE: require(2); if (p!=w.driver) std::abort(); return result(int(w.bike));
    case IS_PED_SHOOTING: require(2); if (p!=w.me) std::abort(); return result(int(w.firing));
    case HAS_482: require(2); if (p!=w.car) std::abort(); return result(int(!w.missedPredicate && (w.taskKind&2047)==482));
    case STATE_482: require(2); if (p!=w.car) std::abort(); return result(w.state);
    case VESSEL_543: {
        require(10); Vector3 wp{}; std::memcpy(&wp,a+4,sizeof wp); Entity boat{a[2],a[3]};
        if (p!=w.driver || p!=w.me || boat!=w.car || !matchesGoal(wp) || w.category<9 || w.category>11 ||
            a[7]!=0x00800000 ||
            U(a[8])!=std::bit_cast<U>(15.f) || a[9]!=4) std::abort();
        if (w.react) { w.taskKind=0x0018021f; w.style=U(a[7]); w.speed=U(a[6]); w.destination=wp; }
        break;
    }
    case VEHICLE_482: {
        require(7); Vector3 wp{}; std::memcpy(&wp,a+3,sizeof wp);
        if (p!=w.car || w.driver!=w.me || !matchesGoal(wp) ||
            (a[2]!=2 && a[2]!=3) || (a[6]!=0x04199003 && a[6]!=0x44180014) || (a[2]==3 && a[6]!=0x44180014)) std::abort();
        if (w.react) { w.taskKind=0x040c01e2; w.destination=wp; w.style=U(a[6]); w.speed=U(a[5]); w.state=U(a[2]); }
        break;
    }
    case CLEAR_PED_TASKS: {
        require(4);
        if (p!=w.driver || p!=w.me || a[2] || a[3] || w.unseated || w.mission ||
            w.switching || w.faded || w.category<9 || w.category>11 ||
            (w.taskKind && (w.taskKind&2047)!=543) || r.id==w.unavailable) std::abort();
        ++w.pilotClears;
        if (w.cutBoatPower) w.engineOn=false;
        if (!w.preventRelease && !(w.holdPilot && w.taskKind)) {
            w.taskKind=w.keepBoatEmpty || (w.leaveBoatEmpty && w.pilotClears==1)?0u:550u;
            w.style=w.speed=w.state=0;
        }
        break;
    }
    case CLEAR_VEHICLE: require(2);
        if (p!=w.car || w.driver!=w.me || ((w.taskKind&2047)!=482 && (w.taskKind&2047)!=543)) std::abort();
        ++w.hullClears;
        if (!w.preventRelease && (w.taskKind&2047)==543 && (w.leaveBoatEmpty || w.keepBoatEmpty)) {
            w.taskKind=w.style=w.speed=w.state=0; break;
        }
        if (!w.preventRelease) { constexpr U factory[]={548,551,548,554,0,552,552,549,549,550,550,550,553,553,553};
            w.taskKind=w.category>=0 && w.category<15 ? factory[w.category] : (w.bike || w.model==301)?549:548; w.mission=w.style=w.speed=w.state=0; } break;
    default: ++w.unexpected; std::abort();
    }
    if (w.n>=96) std::abort();
    w.written[w.n++]=r;
    return result(0);
}
