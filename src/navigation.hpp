#pragma once
#include "task_read.hpp"

// Public layout notes for build 1794606036: moooohung/pqpnavi,
// gtaVI/docs/gta6-evidence.md, sections 1 and 7.2. Only route metadata
// is copied. No writes, no world search, no pointers retained between ticks.
namespace pd::navigation {
enum class Fix { Ready, Missing, Changing, Ambiguous, Invalid };
struct Goal { Vector3 position{}; U slot{}; }; // zero is always a manual pin
inline bool valid(Vector3 p) {
    return std::abs(p.x)<64000.f && std::abs(p.y)<64000.f && std::abs(p.z)<64000.f;
}
inline const char* reason(Fix f) {
    switch(f) {
    case Fix::Changing: return "任务导航正在重算，请稍后重试";
    case Fix::Ambiguous: return "有多个导航目标，请在地图上标点";
    case Fix::Invalid: return "导航数据无法确认，请手动标点";
    default: return "没有可用的任务导航，请在地图上标点";
    }
}
inline bool blipFound() {
    return nativeExists(id::GET_GPS_BLIP_ROUTE_FOUND) && invoke<BOOL>(id::GET_GPS_BLIP_ROUTE_FOUND);
}
inline int blipLength() {
    if (!nativeExists(id::GET_GPS_BLIP_ROUTE_LENGTH)) return 0;
    const int meters=invoke<int>(id::GET_GPS_BLIP_ROUTE_LENGTH);
    return meters>0 && meters<250000?meters:0;
}
constexpr Q stride=0x2fb90, managerCell=0x7bc7e88, managerInstance=0x7457d40;
struct Header {
    uint8_t state{},active{},reserved[14]{};
    Vector3 target{};
};
struct Flags { uint8_t calculating{},reserved[3]{},dirty{}; };
struct Distance { float offRoute{},lastGap{},remaining{}; };
static_assert(sizeof(Header)==32 && sizeof(Flags)==5 && sizeof(Distance)==12);
struct Candidate { Goal goal{}; float meters{}; };
inline Fix route(Q base,U slot,Candidate& out) {
    using driveview::read;
    Header first{},second{};
    Flags flags{};
    int n{};
    const Q at=base+slot*stride;
    if (!read(at+0x2f990,first)) return Fix::Invalid;
    if (!first.state || !first.active || first.state==3) return Fix::Missing;
    if (!read(at+0x2fa10,flags) || !read(at+0x10,n)) return Fix::Invalid;
    if (flags.calculating==2 || flags.dirty || n<2) return Fix::Changing;
    if (n>0x9ff || !valid(first.target) || first.active!=1) return Fix::Invalid;
    Distance d{};
    if (read(at+0x2fa70,d) && d.remaining>0 && d.offRoute>=0 && d.lastGap>=0) {
        const float len=d.offRoute+d.lastGap+d.remaining;
        if (len<250000.f) out.meters=len;
    }
    Flags end{};
    if (!read(at+0x2f990,second) || !read(at+0x2fa10,end) ||
        first.state!=second.state || first.active!=second.active || end.calculating==2 || end.dirty ||
        !(dist(first.target,second.target)<.5f) || !(std::abs(first.target.z-second.target.z)<.5f))
        return Fix::Changing;
    out.goal={Vector3{first.target.x,first.target.y,first.target.z},slot};
    return Fix::Ready;
}
inline Fix objective(Goal& goal,bool story) {
    using namespace driveview;
    const bool blip=blipFound();
    if (!story && !blip) return Fix::Missing;
    size_t len{};
    const Q image=reinterpret_cast<Q>(getGameImage(&len));
    Q manager{},base{},check{};
    if (getGameVersion()!=build || !address(image) || len<managerCell+sizeof(Q) ||
        !read(image+managerCell,manager) || manager!=image+managerInstance ||
        !read(manager+0x30,base) || !address(base) || !address(base+4*stride-1)) return Fix::Invalid;
    Candidate candidates[3]{};
    int count=0;
    Fix missing=Fix::Missing;
    for (U slot=1;slot<=3;++slot) {
        Candidate candidate{};
        auto f=route(base,slot,candidate);
        if (f==Fix::Ready) candidates[count++]=candidate;
        else if (f==Fix::Changing || f==Fix::Invalid) missing=f;
    }
    if (!read(manager+0x30,check) || check!=base || invoke<BOOL>(id::IS_WAYPOINT_ACTIVE)) return Fix::Changing;
    if (!count) return missing;
    // Slot 1 is the documented story route. Auxiliary slots and conflicts
    // require a unique match to the game's current blip route length.
    if (count==1 && candidates[0].goal.slot==1 && story) {
        goal=candidates[0].goal; return Fix::Ready;
    }
    const float current=blip?float(blipLength()):0.f;
    int match=-1;
    if (current>0) for (int i=0;i<count;++i) {
        if (candidates[i].meters<=0 || std::abs(candidates[i].meters-current)>std::clamp(current*.025f,12.f,65.f)) continue;
        if (match!=-1) return Fix::Ambiguous;
        match=i;
    }
    if (match<0) return count>1?Fix::Ambiguous:Fix::Missing;
    goal=candidates[match].goal;
    return Fix::Ready;
}
struct Navigator {
    bool inMission{}, haveCache{};
    Goal cached{};
    U lastRead{}, interval{450};
    Fix result{Fix::Missing};
    Fix locate(Scene& s, U now, bool fresh=false, bool preview=false) {
        // Always ask for the player's pin first, including during cache grace.
        if (invoke<BOOL>(id::IS_WAYPOINT_ACTIVE)) {
            haveCache=false;
            cached={invoke<Vector3>(id::_GET_WAYPOINT_COORDS),0};
            result=valid(cached.position)?Fix::Ready:Fix::Invalid;
        } else if (fresh || !haveCache || now-lastRead>=interval) {
            cached={}; lastRead=now; haveCache=true;
            // A throttle-held preview can see a possible story goal. It never
            // authorizes driving. Actual dispatch always re-reads after flow validation.
            result=objective(cached,inMission || preview);
            // A pin still wins on every scene check. Poll stable, distant
            // objectives less often, and refresh quickly near the destination.
            const float left=dist(s.pos,cached.position);
            interval=result!=Fix::Ready?300u:left>200.f?1200u:500u;
        }
        if (result==Fix::Ready) {
            s.wp=cached.position;
            s.left=dist(s.pos,s.wp);
            if (!std::isfinite(s.left)) return Fix::Invalid;
        }
        return result;
    }
};
} // namespace pd::navigation
