# PartnerDrive 依赖与来源

本项目的 `src` 实现独立 Kerosene 扩展，`tests` 提供离线模拟宿主。安装时只需复制 `PartnerDrive.asi`。公开仓库不含游戏文件、存档、宿主程序、个人设置或实机日志。

## 构建和参考文件

- yield.8 的船只交接参考 [Kerosene 0.14.5-alpha 结束驾驶](https://github.com/ACDevkit/Kerosene/blob/v0.14.5-alpha/src/autodrive.cpp#L306-L314)的普通驾驶员任务清理方式。采用 [ViceHook SDK](https://github.com/ACDevkit/Kerosene/blob/v0.14.5-alpha/sdk/vicehook/inc/natives.h#L6182) 的 `CLEAR_PED_TASKS` 和 [SET_VEHICLE_ENGINE_ON](https://github.com/ACDevkit/Kerosene/blob/v0.14.5-alpha/sdk/vicehook/inc/natives.h#L7336)。发动机运行标志对应 SDK [未命名的单车布尔查询](https://github.com/ACDevkit/Kerosene/blob/v0.14.5-alpha/sdk/vicehook/inc/natives.h#L12900)，用途对照 [VISE 对游戏 1.0.2.1 的车辆研究](https://github.com/letilav0/VISE/blob/76e5dab6a5d1f429a4323a86f4b5f10b5ce341d9/docs/re-deep/vehicle-physics-controls-1.0.2.1.md#L161-L162)。本插件使用原生接口，不读写动力系统内部字段。

- yield.7 依据 [Kerosene 扩展接口](https://github.com/ACDevkit/Kerosene/blob/v0.14.5-alpha/include/kerosene_addon.h) 的表长度和主版本约定检查实际回调。ViceHook 的 [稳定性说明](https://github.com/0x000NULL/vicehook/blob/v0.29.2/STABILITY.md) 和 [导出清单](https://github.com/0x000NULL/vicehook/blob/v0.29.2/sdk/abi/exports.txt)说明了兼容范围和 gameFn 的起始版本。插件按 [getHookFeature 的定义](https://github.com/0x000NULL/vicehook/blob/v0.29.2/src/core.cpp#L2216) 在加载时核对所需功能。

- yield.6 核对了 [Kerosene 0.14.5-alpha 的扩展接口](https://github.com/ACDevkit/Kerosene/blob/v0.14.5-alpha/include/kerosene_addon.h)和同标签下的 [ViceHook 0.29.2 SDK](https://github.com/ACDevkit/Kerosene/tree/v0.14.5-alpha/sdk/vicehook)。项目仍使用随仓库提供的头文件和导入表。

- [ViceHook 0.28.1 的事件实现](https://github.com/0x000NULL/vicehook/blob/v0.28.1/src/events.cpp#L101-L106)说明查询剧情状态会遍历脚本堆。[getFlowState 的实现](https://github.com/0x000NULL/vicehook/blob/v0.28.1/src/flow.cpp#L1151-L1164)要求在脚本线程上调用。yield.2 只在接入和尝试重新接入时核对，日常让行使用当帧的驾驶任务、司机、车辆和转场状态。
- [Kerosene 0.14.2-alpha 的耗时统计](https://github.com/ACDevkit/Kerosene/blob/v0.14.2-alpha/src/addons.cpp#L422-L429)限制同一插件每 10 秒最多写一条慢回调记录。实际回调频率由游戏和插件决定。

- 1.2.2 增加对 [Kerosene v0.14.2-alpha](https://github.com/ACDevkit/Kerosene/releases/tag/v0.14.2-alpha) 与 [ViceHook v0.28.1](https://github.com/0x000NULL/vicehook/releases/tag/v0.28.1) 的支持。保留原有 SDK 和许可，新增版本组合见 [profile.hpp](src/profile.hpp)，配对测试见 [offline.cpp](tests/offline.cpp)。
- [Kerosene v0.14.1-alpha](https://github.com/ACDevkit/Kerosene/tree/v0.14.1-alpha) 的[扩展接口](https://github.com/ACDevkit/Kerosene/blob/v0.14.1-alpha/include/kerosene_addon.h)按 [MIT 许可](vendor/LICENSE)使用。该接口文件与 v0.14.0-alpha 相同。
- [参考目录](reference/Kerosene-v0.14.0-alpha) 保留了 Kerosene v0.14.0-alpha 的[车型表](https://github.com/ACDevkit/Kerosene/blob/v0.14.0-alpha/data/vehicles.txt)、[Auto Drive 源码](https://github.com/ACDevkit/Kerosene/blob/v0.14.0-alpha/src/autodrive.cpp)与简体中文车型名称节选。中文名取自该版 LARP 发行包的 `mods/Kerosene/locales/zh-CN.ini`，感谢 xuanwoa。参考文件按[原项目许可](vendor/LICENSE)保留，未链接到插件。两版 Auto Drive 文件的 Git 对象均为 `d8cc5999946976a5478c78eb35e26ac49a849667`。
- [ViceHook 0.27.0](https://github.com/ACDevkit/vicehook/tree/kerosene-vicehook-0.27.0) 的头文件和导出表来自 [Kerosene v0.14.1-alpha 附带的 SDK](https://github.com/ACDevkit/Kerosene/tree/v0.14.1-alpha/sdk/vicehook)，保留了 [MIT 许可](vendor/sdk/vicehook/LICENSE)和[第三方声明](vendor/sdk/vicehook/NOTICE.md)。历史快照使用旧的 [0.20.0 SDK](https://github.com/ACDevkit/Kerosene/tree/v0.14.0-alpha/sdk/vicehook)。
- [ScriptHook VI NativeDB](https://github.com/modpapi/scripthook-vi) 采用 [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/)。[接口常量表](src/bindings.hpp)从 [SDK 的 natives.h](https://github.com/ACDevkit/Kerosene/blob/v0.14.0-alpha/sdk/vicehook/inc/natives.h) 选取名称和 64 位标识并重排，已在新 SDK 中核对。实体按 [types.h](https://github.com/ACDevkit/Kerosene/blob/v0.14.1-alpha/sdk/vicehook/inc/types.h) 以两个单元传递。

## 自动让行的移植与许可

- [VISE 1.0.2.1 驾驶任务记录](https://github.com/letilav0/VISE/blob/5f08670876891d680828b344b8e0f765ee5199f9/docs/re-deep/vehicles-driving-traffic-1.0.2.1.md#L64-L75)记录过通过多次更新前向目标让司机跟随移动目标的实测。该实测的目标轨迹和更新频率与本插件不同。yield.4 自行实现固定横向参考线、原速请求和分帧更新。yield.5 将横向让开与玩家超过前车分开判断，延后恢复巡航。SirenMod 的固定点和减速比例继续用于对向车。

- [SirenMod 2.0.0 的 SirenYield](https://github.com/Doffo-1/SirenMod/blob/945fe8091ef452d3b31d13ef4993e0ff5eb2bcc4/siren_yield.cpp) 和[默认参数](https://github.com/Doffo-1/SirenMod/blob/945fe8091ef452d3b31d13ef4993e0ff5eb2bcc4/config.h#L84-L118)为本版让行逻辑的直接来源。版权归 Doffo-1，2026 年，[MIT 许可与署名](vendor/licenses/SirenMod.txt)。
- 上游为 nilszh 的 [Make Way 1.0](https://github.com/nilszh/make-way/blob/e8dff168ad911aface1ec9c72e2892616513a2ec/scripts/siren-yield.luau)，2026 年，[MIT 许可](vendor/licenses/MakeWay.txt)。两个许可均作为资源嵌入 ASI，也随安装包提供。
- [几何判断](src/yield_policy.hpp)保留同向、对向、横向分类、靠边目标与通过判断。[自动让行](src/auto_yield.hpp)改用已确认的智驾状态触发，通过 ViceHook 调用原版临时驾驶任务。使用有界列表、同帧复制、座位与归属复查。未集成警笛、灯具、车辆改装、警察行为、独立菜单、输入拦截、日志和独立配置文件。
- [VISE 同版实体记录](https://github.com/letilav0/VISE/blob/main/docs/re-deep/entity-lifecycle-1.0.2.1.md#L150)和 [Make Way 的附近列表](https://github.com/nilszh/make-way/blob/e8dff168ad911aface1ec9c72e2892616513a2ec/scripts/siren-yield.luau#L185-L213)均指出数量和元素长度分开存放。使用第一个字段核对数量，第二个字段核对 16 字节引用长度。每次最多复制 32 项。
- [Kerosene 对任务标记的说明](https://github.com/ACDevkit/Kerosene/blob/v0.14.2-alpha/src/world.cpp#L125-L144)指出普通司机也可能带任务标记。结合其[街头实体筛选](https://github.com/ACDevkit/Kerosene/blob/v0.14.2-alpha/src/game.cpp#L1295-L1303)与 VISE 的类别 6 记录，分别检查车辆和司机的来源类别。只接受 1 至 6 中非巡逻的类别，排除任务、交付、未知类别和玩家。实际类别仍可能因游戏情境不同而变化。
- 新增的 8 个接口标识与 [Kero 0.14.2-alpha 所带 SDK](https://github.com/ACDevkit/Kerosene/blob/v0.14.2-alpha/sdk/vicehook/inc/natives.h) 和 [ViceHook 0.28.1 SDK](https://github.com/0x000NULL/vicehook/blob/v0.28.1/sdk/inc/natives.h) 核对过。新功能缺少必要接口时，保留原来的搭档驾驶。

## 驾驶逻辑与测试

- 参考了 Kero [原有驾驶入口](https://github.com/ACDevkit/Kerosene/blob/v0.14.1-alpha/src/autodrive.cpp#L216-L253)、[接管](https://github.com/ACDevkit/Kerosene/blob/v0.14.1-alpha/src/autodrive.cpp#L306-L334)、[改道](https://github.com/ACDevkit/Kerosene/blob/v0.14.1-alpha/src/autodrive.cpp#L476-L492)及 [GPS 改动 #229](https://github.com/ACDevkit/Kerosene/pull/229)。
- [ViceHook 驾驶研究](https://github.com/0x000NULL/vicehook/blob/main/docs/DRIVING.md)、[脚本接口观察实现](https://github.com/ACDevkit/vicehook/blob/kerosene-vicehook-0.20.0/src/trace.cpp)及[原型索引](https://projects.ethanaldrich.net/vicehook/natives.html)为参数核对提供了参考。项目用 `VEHICLE_482`、`VESSEL_543` 等简称标注尚无公开名称的接口。
- 驾驶模式、目标速度、风格和车型分派依据故事模式实测。见[核验记录](核验记录.md)及[车辆表](载具任务清单.csv)。车型数据来自 Kero 名单与游戏返回的类别和座位数，车型分组和实测状态为本项目整理。

## 任务导航

- [ViceHook 0.27.0 的事件实现](https://github.com/ACDevkit/vicehook/blob/kerosene-vicehook-0.27.0/src/events.cpp)和 [VhFlow 声明](vendor/sdk/vicehook/inc/main.h)解释了任务期间故事流程暂停推进、玩家仍能驾驶的情形。1.1.0 在玩家请求出发和准备恢复时确认流程状态。
- [moooohung/pqpnavi 的 GPS 布局记录](https://github.com/moooohung/pqpnavi/blob/main/gtaVI/docs/gta6-evidence.md)第 1、7.1 和 7.2 节提供了当前游戏构建的 GPS 槽位和距离字段说明。另参考了 [Kerosene #181](https://github.com/ACDevkit/Kerosene/pull/181) 中对手动路点的研究。本项目单独实现了任务导航候选的读取与筛选，只检查目标和状态，不复制整条路线。

## 到站减速

参考了 [Kerosene 的到站和减速处理](https://github.com/ACDevkit/Kerosene/blob/v0.14.1-alpha/src/autodrive.cpp#L396-L450)。PartnerDrive 保留自身的驾驶任务核对和接管判断，公路进场时使用 `SET_DRIVE_TASK_CRUISE_SPEED` 请求在原任务内减速，到站后使用 `SET_VEHICLE_FORWARD_SPEED` 对已交还的车辆短时制动。独立处理了倒车方向、横滑、车辆离地、确认停稳和超时。不会清除角色的全部任务。
