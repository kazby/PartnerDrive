// Adapted from SirenMod v2.0.0 (c) 2026 Doffo-1 and Make Way (c) 2026 nilszh.
// Both MIT. See vendor/licenses/SirenMod.txt and vendor/licenses/MakeWay.txt.
// PartnerDrive replaces the trigger and manages the lifetime of these requests.
#pragma once
#include "profile.hpp"
#include "types.h"
namespace pd::way {
constexpr U interval = 450, sideKeep = 15000, cooldown = 4000;
constexpr U passTimeout = 10000, crossTimeout = 8000, wanderFlags = 0x104083u;
constexpr U shiftTimeout = 4500;
constexpr int brakeAction = 27;
constexpr float startSpeed = 2.f;
enum class Traffic { None, Same, Oncoming, Crossing };
struct Axis {
    float x{},y{};
    bool from(Vector3 v) {
        const float n=std::hypot(v.x,v.y);
        if (!std::isfinite(n) || n<.1f || !std::isfinite(v.z)) return false;
        x=v.x/n; y=v.y/n;
        return true;
    }
    float forward(float dx,float dy) const { return dx*x+dy*y; }
    float right(float dx,float dy) const { return dx*y-dy*x; }
};
inline bool position(Vector3 v) {
    return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z);
}
inline float reach(float speed) { return std::clamp(speed*3.f,25.f,55.f); }
struct Road {
    Vector3 origin{};
    Axis axis{};
    float range{};
    bool begin(Vector3 at,Vector3 heading,float speed) {
        origin=at;
        if (!position(at) || !std::isfinite(speed) || speed<startSpeed || !axis.from(heading)) return false;
        range=reach(speed);
        return true;
    }
    float along(Vector3 p) const { return axis.forward(p.x-origin.x,p.y-origin.y); }
    float side(Vector3 p) const { return axis.right(p.x-origin.x,p.y-origin.y); }
    bool passed(Vector3 p,bool crossing) const { return along(p)<-(crossing?3.f:8.f); }
    // Cheap position-only rejection before asking for heading, driver or model.
    // A crossing vehicle can approach from outside the normal 7 m corridor.
    bool inRange(Vector3 p,bool crossStop) const {
        if (!position(p) || std::abs(p.z-origin.z)>5.f) return false;
        const float a=along(p), sideDistance=std::abs(side(p));
        return a>=-6.f && a<=range &&
            (sideDistance<=7.f || (crossStop && a>=0.f && sideDistance<=40.f));
    }
    Traffic classify(Vector3 p,Axis other,bool crossStop) const {
        // Ignore stacked roads, which can be indistinguishable in a 2-D projection.
        if (!position(p) || std::abs(p.z-origin.z)>5.f) return Traffic::None;
        const float a=along(p), s=side(p);
        if (a>range || a< -6.f) return Traffic::None;
        const float dot=axis.forward(other.x,other.y);
        if (std::abs(s)<=7.f) {
            if (dot>=.30f) return Traffic::Same;
            if (a>=0 && dot<=-.30f) return Traffic::Oncoming;
        }
        const float lateral=axis.right(other.x,other.y);
        if (crossStop && a>=0 && std::abs(lateral)>=.50f && std::abs(s)>=4.f &&
            std::abs(s)<=40.f && s*lateral<0.f) return Traffic::Crossing;
        return Traffic::None;
    }
};
inline int selectSide(Traffic kind,float side) {
    return kind==Traffic::Oncoming || side> -1.5f ? 1 : -1;
}
inline Vector3 target(Vector3 p,Axis h,float speed,int dir) {
    const float ahead=std::clamp(speed*1.6f,15.f,30.f);
    const float offset=2.5f*float(dir);
    return {p.x+h.x*ahead+h.y*offset,p.y+h.y*ahead-h.x*offset,p.z,0.f};
}
inline float pace(Traffic k,float speed) {
    // Preserve the same driver's measured m/s, without a multiplier or a floor.
    // This is a task target. The game still handles braking and obstacles.
    return k==Traffic::Oncoming?std::max(speed*.30f,3.f):speed;
}
inline float rejoinPace(Traffic k,float speed) {
    return k==Traffic::Same?speed:std::max(speed,10.f);
}
// A fixed point can become a stopping place long before the player passes.
// Slide the point down one parallel line. The lateral offset is always relative
// to the original heading and origin, not added to the car again at each step.
struct MovingGoal {
    Vector3 origin{};
    Axis forward{};
    float lead{},offset{},last{};
    bool shifted{};
    enum class Step { Hold, Slide, Done };
    void begin(Vector3 at,Axis heading,float speed,int side) {
        origin=at; forward=heading;
        last=0.f; shifted=false;
        lead=std::clamp(speed*1.6f,15.f,90.f);
        offset=2.5f*float(side);
    }
    Vector3 point(float z) const {
        return {origin.x+forward.x*(last+lead)+forward.y*offset,
                origin.y+forward.y*(last+lead)-forward.x*offset,z,0.f};
    }
    Step step(Vector3 p,const Road& road) {
        const float x=p.x-origin.x,y=p.y-origin.y;
        const float along=forward.forward(x,y);
        const float lateral=forward.right(x,y)*(offset<0?-1.f:1.f);
        // Opening a gap and passing the driver are separate events. Once a
        // car moves aside, keep the SAME parallel target until Road::passed.
        // A little steering jitter must not restart the initial shift timer.
        if (lateral>=1.7f) shifted=true;
        // Only the initial shift has a short travel budget. An established
        // line is valid only on a straight, nearby stretch of the same road.
        if (!std::isfinite(along) || !std::isfinite(lateral) ||
            lateral>3.75f || lateral< -1.25f || along<last-1.f ||
            std::abs(p.z-road.origin.z)>5.f || road.along(p)>road.range+6.f ||
            road.axis.forward(forward.x,forward.y)<(shifted?.94f:.70f) ||
            (shifted && std::abs(road.side(p))>10.5f) ||
            (!shifted && along>=lead*1.8f) ||
            along-last>=lead*.85f) return Step::Done;
        if (along-last<lead*.125f) return Step::Hold;
        last=along;
        return Step::Slide;
    }
};
} // namespace pd::way
