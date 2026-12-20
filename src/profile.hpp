// Offline story mode only. All persisted data is typed scalar values.
// No entity, position, native identifier, script pointer or code comes from disk.
#pragma once
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstddef>
#include <type_traits>
#include <algorithm>

namespace pd {
using U = uint32_t;
using Q = uint64_t;
constexpr U build = 1794606036u, hook = 0x001400u, kero = 0x000e00u;
constexpr U gps = 0x04000000u, route = 9u;
constexpr U maxOps = 12, maxSpan = 1200;
enum Kind : U { Wander = 1, Style, Cruise, MaxCruise };
struct Call {
    U op{}, value{}, flags{}, option{}, ms{};
    bool valid() const {
        if (ms > maxSpan || op < Wander || op > MaxCruise) return false;
        if (op != Wander && (flags || option)) return false;
        if (op == Style) return value != 0;
        float v = std::bit_cast<float>(value);
        if (!std::isfinite(v) || v <= 0 || v > 150.0f) return false;
        return op != Wander || (option <= 1 && (flags & gps));
    }
    bool same(const Call& b) const {
        return op == b.op && value == b.value && flags == b.flags && option == b.option;
    }
};
struct Seq {
    U n{};
    Call data[maxOps]{};
    bool append(Call c) {
        if (n >= maxOps || !c.valid() || (n && c.ms < data[n-1].ms) || (!n && c.ms)) return false;
        if (c.op == Wander && n) return false; // Do not discard calls issued before the task.
        data[n++] = c;
        return true;
    }
    bool task() const { return n && data[0].op == Wander; }
    bool valid(bool optional = false) const {
        if (n > maxOps || (!optional && !n)) return false;
        Seq test{};
        for (U i=0; i<n; ++i) if (!test.append(data[i])) return false;
        for (U i=n; i<maxOps; ++i) {
            const auto& c = data[i];
            if (c.op || c.value || c.flags || c.option || c.ms) return false;
        }
        return true;
    }
    U style() const {
        U style = 0;
        for (U i=0; i<n && i<maxOps; ++i) {
            if (data[i].op == Wander) style = data[i].flags;
            if (data[i].op == Style) style = data[i].value;
        }
        return style;
    }
    bool repeats(const Seq& b) const {
        if (!valid() || !b.valid() || n != b.n) return false;
        for (U i=0; i<n; ++i)
            if (!data[i].same(b.data[i]) || std::abs(int(data[i].ms) - int(b.data[i].ms)) > 180) return false;
        return true;
    }
};
struct Profile {
    U magic = 0x3144504b, schema = 1, game = build, vice = hook, menu = kero;
    U mission = route;
    Q car{};
    Seq start{}, edge[4]{};  // normal launch, then faster, slower, faster, slower
    U reserved{};
    const char* check() const {
        if (reserved) return "无效的记录字段";
        if (magic != 0x3144504b || schema != 1 || game != build || vice != hook || menu != kero)
            return "版本或记录格式不匹配";
        if (mission != route || !car) return "未验证车辆和 GPS 任务";
        if (!start.valid(true) || (start.n && (!start.task() || !(start.style() & gps))))
            return "普通驾驶起始任务不完整";
        for (const Seq& s : edge) if (!s.valid()) return "缺少有效的原版调用";
        if (!edge[0].repeats(edge[2]) || !edge[1].repeats(edge[3])) return "两轮原版调用不一致";
        const auto f = edge[0].style(), s = edge[1].style();
        if (!f || !s || f == s) return "没有可重复的驾驶风格切换，仅改变速度不采纳";
        if (!(f & gps) || !(s & gps)) return "未确认两档均保持 GPS 路线";
        if (!edge[0].task() && !edge[1].task() && !start.task()) return "缺少原版起步任务，请在切换到副驾前开始采样";
        if (start.task() && start.style() == f) return "起始任务和加速档相同，请从普通档开始";
        return nullptr;
    }
    // Only return an observed command sequence. A delta needs an observed full task before it.
    const Seq& first() const { return edge[0].task() ? edge[0] : (edge[1].task() ? edge[1] : start); }
    bool needsEdge() const { return !edge[0].task(); }
};
static_assert(std::is_trivially_copyable_v<Profile> && sizeof(Profile) == 1256);
struct Recording {
    Profile profile{};
    U check{};
    U tail = 0x31444e45;
    U checksum() const { // FNV-1a for accidental damage only; never a signature.
        U sum = 2166136261u;
        auto p = reinterpret_cast<const unsigned char*>(&profile);
        for (size_t i=0; i<sizeof(profile); ++i) sum = (sum ^ p[i]) * 16777619u;
        return sum;
    }
    bool intact() const { return tail == 0x31444e45 && check == checksum() && !profile.check(); }
};
static_assert(sizeof(Recording) == 1264);
} // namespace pd
