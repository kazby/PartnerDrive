#pragma once
#include "types.h"
#include "bindings.hpp"
#include "profile.hpp"
#include <array>
#include <bit>
#include <cstdlib>

namespace mock {
using namespace pd;
inline constexpr Q key = 0x1122334455667788ULL;
inline constexpr Q altKey = 0x1100220033004400ULL;
inline const Ped j{0x1111222233334444,101}, l{0x1111222233334444,102}, extra{0x1111222233334444,103};
inline const Vehicle vehicle{0x5555666677778888,201};
inline const Entity jp{1,11}, lp{1,12};
struct Request {
    Q id{},arg[16]{};
    int n{};
};
struct World {
    U game=build, hookv=hook;
    bool story=true, free=true, readFlow=true, active=true, dead=false, react=true;
    int wanted{}, count=1, passengerSeat=0;
    int category=-1, engines{};
    U catalogMask{};
    bool unseated{},onDeck{},attached{},touching{},standing{};
    U mission=0;
    float actual=0.f;
    U state{};
    bool firing{}, preventRelease{}, boat{}, bike{};
    int view=1, reads{};
    U taskKind{}, style{}, speed{}, pad{};
    Q model=key, unavailable{}, badWatch{};
    Ped me=j, driver=j, front=l;
    Vehicle car=vehicle;
    Vector3 destination{}, forward{1,0,0};
    float stickY{}, stickX{}, brake{};
    Vector3 wp{1800,200,7}, at{10,20,8};
    Request request{}, written[96]{};
    int n{},calls{},watches{},unexpected{},flowCalls{};

};
} // namespace mock
#ifdef PD_MOCK
#define MOCK_API extern "C" __declspec(dllexport)
#else
#define MOCK_API extern "C" __declspec(dllimport)
#endif
MOCK_API mock::World* pd_test_world();
MOCK_API void test_vessel_event(bool same);
