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
    bool operator==(const Snapshot&) const = default;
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
    return bytes(b+0x4dd7540,{0x89,0xc8,0x25,0,0,0x3e,0,0x3d,0,0,6,0}) &&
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
inline int snapshot(Ped driver, Vehicle car, Snapshot& s) {
    if (getGameVersion()!=build || !driver.valid() || !car.valid()) return 1;
    size_t len{}; const Q image=reinterpret_cast<Q>(getGameImage(&len));
    if (!address(image) || len<0xABBF000 || !verified(image)) return 2;
    auto resolve=reinterpret_cast<Ref>(gameFn("entity.ref"));
    auto handle=reinterpret_cast<Handle>(gameFn("entity.handle"));
    if (!resolve || !handle) return 3;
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
    if (slot<0 || slot>31 || !read(tree+0x20+8*Q(slot),task) || !address(task)) return 10;
    if (!read(task+0xd0,s.raw) || !read(task+0x140,s.style) || !read(task+0x1d4,s.speedBits)) return 11;
    if (!read(tree+0x10,slot2) || slot!=slot2 || !read(tree+0x20+8*Q(slot),again) ||
        task!=again || !read(pc+0x898,again) || vehicle!=again) return 12;
    return 0;
}
struct Reader {
    Snapshot last{};
    U due{}, nextState{}, budgetAt{}, lines{};
    bool active{};
    void report(const Scene& s,U now,U marks,bool force=false) {
        if (!force && now<due) return;
        due=now+150;
        Snapshot cur{}; cur.code=snapshot(s.driver,s.car,cur);
        if (now>=budgetAt) { budgetAt=now+10000; lines=0; }
        if (!force && active && now<nextState && last==cur) return;
        if (!force && lines>=16) return;
        ++lines; active=true; nextState=now+4000; last=cur;
        if (cur.code) log("PD2 t=%u marks=%u mission=%u read_status=%d",now,marks,s.mission,cur.code);
        else {
            float v=std::bit_cast<float>(cur.speedBits);
            log("PD2 t=%u marks=%u mission=%u raw=%08X type=%u style=%08X cruiseBits=%08X cruise=%.3f actual=%.2f",
                now,marks,s.mission,cur.raw,cur.raw&0x7ffu,cur.style,cur.speedBits,
                std::isfinite(v)&&std::abs(v)<10000.f?v:-999.f,s.speed);
        }
    }
};
} // namespace driveview
} // namespace pd
