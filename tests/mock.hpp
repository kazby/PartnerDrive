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
struct Gps {
    bool valid{},dirty{},calculating{},unstable{};
    int count{72};
    Vector3 goal{1580,220,6};
    float length{1850};
    uint8_t state{1};
};
constexpr Q trafficArray=0x355500000ULL;
struct Other {
    Vehicle car{};
    Ped driver{};
    Vector3 at{},heading{1,0,0},target{};
    Q model=altKey;
    U carType=6,driverType=6;
    bool missing{},dead{},vacant{},offseat{},humanPlayer{},wrongKind{},differentSeat{};
    float speed=15.f,desired{},wanderSpeed{};
    int checks{},moves{},returns{},halts{},holdTime{};
};
struct Surroundings {
    Other cars[32]{};
    Entity nearby[32]{};
    U count{},capacity=32,stride=16;
    int scans{},calls{},reads{},moves{},halts{},returns{};
    bool unreadable{},badList{},noAddress{},dismountDuringScan{};
};
struct World {
    Surroundings region{};
    U game=build, hookv=0x001400u;
    const char* unavailableFeature{};
    int featureStatus{}, featureCalls{};
    bool story=true, free=true, readFlow=true, active=true, dead=false, react=true;
    int wanted{}, count=1, passengerSeat=0;
    bool missedPredicate{}, busy{}, faded{}, switching{}, stopped{}, badGps{}, blip{};
    int length{1850},navReads{},headers[3]{};
    Gps routes[3]{};
    int category=-1, engines{};
    bool engineOn=true, refuseIgnition{}, relightDuringRead{}, dismountDuringRead{}, restoreState{};
    int engineReads{}, pilotClears{}, hullClears{};
    bool leaveBoatEmpty{}, holdPilot{}, cutBoatPower{}, keepBoatEmpty{};
    U catalogMask{};
    bool unseated{};
    U mission=0;
    float actual=0.f;
    int slows{}, hints{};
    bool ignoreHint{};
    float lastSlow{};
    bool airborne{}, ignoreSpeed{};
    U state{}, requestMode{};
    bool firing{}, preventRelease{}, boat{}, bike{};
    int view=1, reads{};
    U taskKind{}, style{}, speed{}, pad{};
    Q model=key, unavailable{};
    Ped me=j, driver=j, front=l;
    Vehicle car=vehicle;
    Vector3 destination{}, forward{1,0,0};
    float stickY{}, stickX{}, brake{};
    Vector3 wp{1800,200,7}, at{10,20,8};
    Request request{}, written[96]{};
    int n{},calls{},unexpected{},flowCalls{};

};
} // namespace mock
#ifdef PD_MOCK
#define MOCK_API extern "C" __declspec(dllexport)
#else
#define MOCK_API extern "C" __declspec(dllimport)
#endif
MOCK_API mock::World* pd_test_world();
