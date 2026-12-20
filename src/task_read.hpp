// Only for the active vehicle, on build 1794606036. Read through ViceHook.
// Source of the layout: GET_ACTIVE_VEHICLE_MISSION_TYPE, SET_DRIVE_TASK_DRIVING_STYLE
// and SET_DRIVE_TASK_CRUISE_SPEED. Only the two public, named script-reference helpers
// are invoked. No call into a calculated game address and no writable memory API.
#pragma once
#include "host.hpp"
namespace pd {
namespace driveview {
struct Snapshot {
    U raw{}, style{}, speedBits{};
    int code{};
    U state{}, request{}, category=255u, manual{}, boatArg{};
    uint8_t boatFlag{};
    Vector3 boatTarget{};
    bool playerControlled() const { return !code && manual && raw==manual; }
    U type() const { return raw & 0x7ffu; }
    bool same(Setting a) const {
        return code==0 && type()==taskType && style==a.flags && speedBits==a.bits();
    }
    bool boatMatches(Setting a,Vector3 wp) const {
        return !code && type()==vesselType && style==a.flags && speedBits==a.bits() &&
            boatArg==std::bit_cast<U>(boatP5) && boatFlag==boatP6 && dist(wp,boatTarget)<=3.f;
    }
    bool matches(Setting a) const {
        const U wanted=U(a.mode);
        return same(a) && request==wanted && state==wanted;
    }
};
inline bool address(Q a) { return a>=0x10000 && a<0x00007FFFFFF00000ULL; }
template<class T> inline bool read(Q a, T& value) {
    static_assert(std::is_trivially_copyable_v<T>);
    return address(a) && memRead(reinterpret_cast<const void*>(a),&value,sizeof value);
}
inline bool bytes(Q at,std::initializer_list<unsigned char> expected) {
    unsigned char buf[24]{};
    return expected.size()<=sizeof buf && address(at) &&
           memRead(reinterpret_cast<const void*>(at),buf,expected.size()) &&
           !std::memcmp(buf,expected.begin(),expected.size());
}
inline bool verified(Q b) {
    return bytes(b+0x3d67687,{0x8a,0x8e,0xfa,0,0,0,0xe8,0x5e,0x0d,0xc9,0}) &&
           bytes(b+0x49f83f7,{0x80,0xf9,0x0e,0x0f,0x87,0xab,3,0,0,0x0f,0xb6,0xc1}) &&
           bytes(b+0x49f8403,{0x48,0x8d,0x15,0xca,0x7a,0xd7,1,0x48,0x63,4,0x82,0x48,1,0xd0,0xff,0xe0}) &&
           bytes(b+0x44c8f0e,{0xe8,0x7d,0x23,1,0}) &&
           bytes(b+0x44db482,{0xba,0xe2,1,0,0}) &&
           bytes(b+0x4a0baf1,{0x0d,0xe2,1,0,0}) &&
           bytes(b+0x4dd7540,{0x89,0xc8,0x25,0,0,0x3e,0,0x3d,0,0,6,0}) &&
           bytes(b+0x4dd7562,{0x83,0xc1,0x47,0x0f,0xb7,0x04,0x48}) &&
           bytes(b+0x44eef8e,{0x48,0x8b,0x80,0x98,0x08,0,0}) &&
           bytes(b+0x4fe39f0,{0x89,0xc8,0x25,0,0,0x3e,0,0x3d,0,0,4,0}) &&
           bytes(b+0x4fe3a12,{0x83,0xc1,0x2c,0x0f,0xb7,0x04,0x48}) &&
           bytes(b+0x44f6609,{0x48,0x8b,0x48,0x78}) &&
           bytes(b+0x51a56d0,{0x48,0x63,0x41,0x10,0x48,0x85,0xc0,0x78,6,0x48,0x8b,0x44,0xc1,0x20,0xc3}) &&
           bytes(b+0x3d674ae,{0x8b,0x80,0xd0,0,0,0}) &&
           bytes(b+0x20f43d7,{0x89,0xb0,0x40,1,0,0}) &&
           bytes(b+0x53e5ef0,{0x48,0x81,0xc1,0,1,0,0}) &&
           bytes(b+0x53e5f08,{0xc5,0xfa,0x11,0x81,0xd4,0,0,0});
}
// Follow exactly one component index, never iterate the world or dump a block.
inline Q component(Q image, Q obj, bool ped) {
    U handle{},stride{}; Q table{},desc{},data{},size{}; uint16_t slot{};
    const U field=ped?0x47u:0x2cu;
    const Q origin=image+(ped?0xABBEECCu:0xABBDFE4u);
    if (!address(obj) || !read(obj+0x9c,handle) ||
        (handle&0x3e0000u)!=(ped?0x60000u:0x40000u)) return 0;
    if (!read(origin,stride) || stride<=field || stride>4096u ||
        !read(origin+12,table) || !address(table) ||
        !read(origin+28,desc) || !address(desc) ||
        !read(table+2*(Q(handle&0x1ffffu)*stride+field),slot) || slot==0xffff) return 0;
    if (!read(desc+field*16,data) || !address(data) || !read(desc+field*16+8,size) ||
        !size || size>0x100000) return 0;
    Q item=data+size*slot;
    return address(item)?item:0;
}
using Ref = void* (*)(const Entity*);
using Handle = void (*)(void*,Entity*,int);
struct Symbols { Q base{}; Ref resolve{}; Handle handle{}; };
inline Symbols symbols{};
// Player control factory on 1.0.2.1. Its input is the current vehicle's class byte.
// Only read the selected dispatch entry; never execute any code at these addresses.
// Each row names a case, the factory call, the constructor and the task-type immediate.
// Derive the identity from the game, not from a spawn name or input file.
struct ControlCase { U entry, call, ctor, immediate; };
constexpr ControlCase controls[] = {
    {0x49f8413,0x49f848e,0x49f8a70,0x49f8aaa},
    {0x49f8498,0x49f8513,0x49f8b50,0x49f8b8a},
    {0x49f851d,0x49f8598,0x49f8ae0,0x49f8b0e},
    {0x49f85a2,0x49f861d,0x49f8a00,0x49f8a2e},
    {0x49f8627,0x49f86a2,0x49f87c0,0x49f87fa},
    {0x49f86ac,0x49f8727,0x49f8830,0x49f890c},
    {0x49f872e,0x49f87a1,0x49f8970,0x49f89bd}
};
inline U manualType(Q image,Q vehicle,U& category) {
    uint8_t cls{}; int32_t branch{};
    constexpr U table=0x676fed4;
    if (!read(vehicle+0xfa,cls) || cls>14) return 0;
    category=cls;
    if (!read(image+table+4*Q(cls),branch)) return 0;
    for (auto it:controls) if (int64_t(table)+branch==it.entry) {
        unsigned char call[5]{}, set[11]{};
        int32_t rel{}; U kind{};
        if (!read(image+it.call,call) || call[0]!=0xe8 ||
            !read(image+it.immediate-1,set) || set[0]!=0x0d ||
            set[5]!=0x89 || set[6]!=0x86 || set[7]!=0xd0 || set[8] || set[9] || set[10]) return 0;
        std::memcpy(&rel,call+1,4); std::memcpy(&kind,set+1,4);
        if (int64_t(it.call)+5+rel!=it.ctor || kind<548 || kind>554) return 0;
        return kind;
    }
    return 0;
}
inline int snapshot(Ped driver, Vehicle car, Snapshot& s) {
    s={};
    if (getGameVersion()!=build || !driver.valid() || !car.valid()) return 1;
    size_t len{}; const Q image=reinterpret_cast<Q>(getGameImage(&len));
    if (!address(image) || len<0xABBF000) return 2;
    // Cache verified image code and SDK entry points, never entity or task pointers.
    if (symbols.base!=image) {
        if (!verified(image)) return 2;
        const auto r=reinterpret_cast<Ref>(gameFn("entity.ref"));
        const auto h=reinterpret_cast<Handle>(gameFn("entity.handle"));
        if (!r || !h) return 3;
        symbols={image,r,h};
    }
    const auto resolve=symbols.resolve;
    const auto handle=symbols.handle;
    alignas(16) Entity d=driver, check{};
    Q ped{};
    __try { ped=reinterpret_cast<Q>(resolve(&d)); }
    __except(EXCEPTION_EXECUTE_HANDLER) { return 4; }
    if (!address(ped)) return 4;
    const Q pc=component(image,ped,true);
    if (!pc) return 5;
    Q vehicle{}; unsigned char inCar{};
    if (!read(pc+0x10,inCar) || !(inCar&0x20) || !read(pc+0x898,vehicle) || !address(vehicle)) return 6;
    __try { handle(reinterpret_cast<void*>(vehicle),&check,2); } // mode 2 = read existing reference only
    __except(EXCEPTION_EXECUTE_HANDLER) { return 7; }
    if (check!=car) return 7;
    const Q ai=component(image,vehicle,false);
    if (!ai) return 8;
    Q tree{},task{},again{}; int slot{},slot2{};
    if (!read(ai+0x78,tree) || !address(tree) || !read(tree+0x10,slot)) return 9;
    if (slot==-1) { s.manual=manualType(image,vehicle,s.category); return 10; } // no active task
    if (slot<0 || slot>31 || !read(tree+0x20+8*Q(slot),task) || !address(task)) return 13;
    if (!read(task+0xd0,s.raw)) return 11;
    if ((s.type()==taskType || s.type()==vesselType) && (!read(task+0x140,s.style) || !read(task+0x1d4,s.speedBits))) return 11;
    if (s.type()==taskType && (!read(task+0x250,s.state) || !read(task+0x254,s.request))) return 11;
    if (s.type()!=taskType) s.manual=manualType(image,vehicle,s.category);
    if (s.type()==vesselType && (s.category<9 || s.category>11 ||
        !bytes(image+0x4a0186a,{0x0d,0x1f,2,0,0,0x89,0x86,0xd0,0,0,0}) ||
        !read(task+0x15c,s.boatArg) || !read(task+0x260,s.boatFlag) ||
        !read(task+0x210,s.boatTarget))) return 14;
    if (!read(tree+0x10,slot2) || slot!=slot2 || !read(tree+0x20+8*Q(slot),again) ||
        task!=again || !read(pc+0x898,again) || vehicle!=again) return 12;
    return 0;
}
inline Snapshot sample(Ped d,Vehicle v) {
    Snapshot cur{}; cur.code=snapshot(d,v,cur); return cur;
}
inline void report(const char* phase,const Scene& s,const Snapshot& cur,U now) {
    if (cur.code) log("PD3 %s t=%u mission=%u read_status=%d actual=%.2f",phase,now,s.mission,cur.code,s.speed);
    else {
        const float v=std::bit_cast<float>(cur.speedBits);
        if (cur.type()==vesselType) {
            log("PD6 vessel phase=%s style=%08X speed=%.4f p5=%.4f flags=%u deltaWP=%.1f actual=%.2f",
                phase,cur.style,v,std::bit_cast<float>(cur.boatArg),U(cur.boatFlag),
                s.left>0 ? dist(cur.boatTarget,s.wp) : -1.f,s.speed);
        }
        log("PD3 %s t=%u mission=%u raw=%08X type=%u style=%08X cruiseBits=%08X cruise=%.3f actual=%.2f left=%.0f state=%u request=%u class=%u baseline=%u",
            phase,now,s.mission,cur.raw,cur.type(),cur.style,cur.speedBits,
            std::isfinite(v)&&std::abs(v)<10000.f?v:-999.f,s.speed,s.left,cur.state,cur.request,cur.category,cur.manual);
    }
}
} // namespace driveview
} // namespace pd
