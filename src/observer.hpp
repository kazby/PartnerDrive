#pragma once
#include <atomic>
#include <array>
#include <cstring>
#include "bindings.hpp"
#include "profile.hpp"
#include "nativecaller.h"

namespace pd {
// Only a two-cell driver / vehicle identity fixed by the UI thread is eligible.
// The watch callback can run on several game workers. No game calls, allocation,
// file I/O, waits or pointer-argument dereferences there.
struct Event {
    U slot{}, cells{}, ms{};
    Call call{};
};
struct Batch {
    U n{};
    Event data[96]{};
};
class Observer {
    SRWLOCK lock = SRWLOCK_INIT;
    std::atomic<Q> generation{};
    std::atomic<Q> lost{}, whoA{}, whoB{};
    Q serial{};
    Ped who{};
    Vehicle what{};
    Batch batch{};
public:
    std::atomic<U> clock{};
    void close() {
        generation.store(0);
        AcquireSRWLockExclusive(&lock);
        batch.n = 0; who = {}; what = {};
        ReleaseSRWLockExclusive(&lock);
    }
    void open(Ped p, Vehicle v) {
        close();
        AcquireSRWLockExclusive(&lock);
        who = p; what = v;
        whoA.store(p.a); whoB.store(p.b);
        generation.store(++serial);
        ReleaseSRWLockExclusive(&lock);
    }
    bool take(Batch& b) {
        AcquireSRWLockExclusive(&lock);
        b.n = batch.n;
        if (b.n) std::memcpy(b.data, batch.data, sizeof(Event) * b.n);
        batch.n = 0;
        const bool ok = lost.load() != generation.load();
        ReleaseSRWLockExclusive(&lock);
        return ok;
    }
    void push(Q idValue, const Q* a, int n) {
        const auto g = generation.load();
        if (!g || !a || n < 2 || a[0]!=whoA.load() || a[1]!=whoB.load()) return;
        if (!TryAcquireSRWLockExclusive(&lock)) {
            // Never wait on a game worker. An incomplete sample cannot qualify.
            auto old = lost.load();
            if (old < g && !lost.compare_exchange_strong(old, g) && old < g)
                lost.compare_exchange_strong(old, g);
            return;
        }
        if (g == generation.load() && a[0] == who.a && a[1] == who.b) {
            U slot = 0;
            while (slot < std::size(id::observed) && id::observed[slot].value != idValue) ++slot;
            if (slot < std::size(id::observed)) {
                Event e{slot, U(n), clock.load(), {}};
                if (slot == 0 && n == 7 && a[2] == what.a && a[3] == what.b) {
                    e.call = {Wander, U(a[4]), U(a[5]), U(a[6]), 0};
                } else if (slot >= 1 && slot <= 3 && n == 3) {
                    e.call = {slot+1, U(a[2]), 0, 0, 0};
                } else if (slot>=4 && slot<=6 && n==3) {
                    e.call.value=U(a[2]); // Diagnostic only. op remains zero.
                }
                // Anything else for this driver stays an explicit unsupported event.
                if (batch.n < std::size(batch.data)) batch.data[batch.n++] = e;
                else lost.store(g);
            }
        }
        ReleaseSRWLockExclusive(&lock);
    }
};
inline Observer observer;
inline void watch(Q native, const Q* args, int argc, const Q*) {
    observer.push(native, args, argc);
}
} // namespace pd
