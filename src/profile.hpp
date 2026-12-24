// Measured on GTA VI 1.0.2.1, 2026-12-20. See the accompanying verification notes.
// Defaults measured from native commands. Optional custom speeds keep both modes and styles.
#pragma once
#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <initializer_list>
#include <type_traits>
namespace pd {
using U = uint32_t;
using Q = uint64_t;
constexpr U build = 1794606036u;
// ViceHook encodes versions as 0xMMmmpp. gameFn arrived in 0.20.0.
// Upstream STABILITY.md covers the public exports through 1.x only.
// The game build and the task layout are checked independently.
constexpr bool supportedHookApi(U version) {
    return version>=0x001400u && version<0x020000u;
}
static_assert(!supportedHookApi(0x0013ffu) && supportedHookApi(0x001400u) &&
              supportedHookApi(0x010000u) && !supportedHookApi(0x020000u));
constexpr U taskType = 482u, vesselType=543u;
enum class Path { Road, Boat, ByClass, Bicycle };
inline Path originalPath(U cls) {
    if (cls==8) return Path::Bicycle;
    if (cls>=9 && cls<=11) return Path::Boat;
    if (cls==1 || (cls>=5 && cls<=6) || (cls>=12 && cls<=14)) return Path::ByClass;
    return Path::Road;
}
struct Setting {
    U flags;
    float speed;
    int mode;
    constexpr U bits() const { return std::bit_cast<U>(speed); }
};
constexpr Setting ordinary{0x04199003u,35.f,2}, hurry{0x44180014u,80.f,3};
// Measured from the partner on the deck. There is no mode argument for 543.
constexpr Setting sail{0x00800000u,4.f,0}, sailFast{0x00800000u,15.f,0};
constexpr float boatP5=15.f;
constexpr int boatP6=4;
constexpr Setting target(bool fast) { return fast?hurry:ordinary; }
static_assert(ordinary.bits()==0x420c0000u && hurry.bits()==0x42a00000u);
static_assert((ordinary.flags & hurry.flags & 0x04000000u)!=0);
} // namespace pd
