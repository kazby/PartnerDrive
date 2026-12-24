#pragma once
#include "task_read.hpp"

namespace pd {
// Sample the running flag, never infer a stall from road speed. A normal
// drive costs one BOOL query per half second, with no extra task-tree walk.
struct Ignition {
    bool enabled{}, low{};
    U sampled{}, attempted{}, cooldown{};
    void arm(Kind kind,U now) {
        *this={};
        enabled=(kind==Kind::Road || kind==Kind::Bike || kind==Kind::Boat) &&
            nativeExists(id::ENGINE_RUNNING) && nativeExists(id::START_ENGINE);
        sampled=now;
    }
    bool needsStart(Vehicle car,U now) {
        if (!enabled || now-sampled<(low && !cooldown?220u:500u)) return false;
        sampled=now;
        if (invoke<BOOL>(id::ENGINE_RUNNING,car)) {
            low=false; cooldown=0;
            return false;
        }
        if (!low) { low=true; return false; }
        return now-attempted>=cooldown;
    }
    void start(Vehicle car,U now) {
        invoke<void>(id::START_ENGINE,car,TRUE,TRUE,FALSE);
        attempted=now;
        cooldown=cooldown?std::min(8000u,cooldown*2):1500u;
    }
    bool settling(U now) const {
        return low && (!cooldown || now-attempted<800);
    }
};

// The 543 command includes a pilot. Clearing only the vehicle can leave
// that pilot in a script task with no active helm. Keep the handoff local
// to this trip and use the class-derived manual task from before dispatch.
struct Helm {
    U expected{}, began{}, last{};
    bool pending{}, pilotSent{}, hullSent{}, emptyRetried{}, warned{};
    bool steering{}, powerChecked{}, verifyIgnition{};
    bool matches(const driveview::Snapshot& a) const {
        return expected && a.manual==expected && originalPath(a.category)==Path::Boat;
    }
    void begin(U now) {
        const U manual=expected;
        *this={};
        expected=manual; began=last=now; pending=true;
    }
};
} // namespace pd
