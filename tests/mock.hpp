#pragma once
#include "types.h"
#include "bindings.hpp"
#include "profile.hpp"
#include <array>
#include <bit>
#include <cstdlib>

namespace mock {
using namespace pd;
using W = void (*)(Q,const Q*,int,const Q*);
inline constexpr Q key = 0x1122334455667788ULL;
inline constexpr Q altKey = 0x1100220033004400ULL;
inline const Ped j{0x1111222233334444,101}, l{0x1111222233334444,102}, extra{0x1111222233334444,103};
inline const Vehicle vehicle{0x5555666677778888,201};
inline const Entity jp{1,11}, lp{1,12};
inline constexpr U normal = gps | 0x401U, faster = gps | 0x602U; // SYNTHETIC test values only
struct Request {
    Q id{},arg[16]{};
    int n{};
};
struct World {
    U game=build, hookv=hook;
    bool story=true, free=true, readFlow=true, active=true, dead=false, react=true;
    int wanted{}, count=1, passengerSeat=0;
    U mission=0;
    int view{}, reads{};
    Q model=key, unavailable{}, badWatch{};
    Ped me=j, driver=j, front=l;
    Vehicle car=vehicle;
    Vector3 wp{1800,200,7}, at{10,20,8};
    W watchers[std::size(id::observed)]{};
    Request request{}, written[96]{};
    int n{},calls{},watches{},unexpected{},flowCalls{};
    void send(Q native, std::initializer_list<Q> a) const {
        for (size_t i=0; i<std::size(id::observed); ++i) if (id::observed[i].value==native && watchers[i]) {
            watchers[i](native,a.begin(),int(a.size()),nullptr); return;
        }
        std::abort();
    }
};
} // namespace mock
#ifdef PD_MOCK
#define MOCK_API extern "C" __declspec(dllexport)
#else
#define MOCK_API extern "C" __declspec(dllimport)
#endif
MOCK_API mock::World* pd_test_world();
