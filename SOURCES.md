# PartnerDrive 依赖与来源

本项目的 `src` 实现独立 Kerosene 扩展，`tests` 提供离线模拟宿主。安装时只需复制 `PartnerDrive.asi`。公开仓库不含游戏文件、存档、宿主程序、个人设置或实机日志。

## 构建和参考文件

- 1.2.2 增加对 [Kerosene v0.14.2-alpha](https://github.com/ACDevkit/Kerosene/releases/tag/v0.14.2-alpha) 与 [ViceHook v0.28.1](https://github.com/0x000NULL/vicehook/releases/tag/v0.28.1) 的支持。保留原有 SDK 和许可，新增版本组合见 [profile.hpp](src/profile.hpp)，配对测试见 [offline.cpp](tests/offline.cpp)。
- [Kerosene v0.14.1-alpha](https://github.com/ACDevkit/Kerosene/tree/v0.14.1-alpha) 的[扩展接口](https://github.com/ACDevkit/Kerosene/blob/v0.14.1-alpha/include/kerosene_addon.h)按 [MIT 许可](vendor/LICENSE)使用。该接口文件与 v0.14.0-alpha 相同。
- [参考目录](reference/Kerosene-v0.14.0-alpha) 保留了 Kerosene v0.14.0-alpha 的[车型表](https://github.com/ACDevkit/Kerosene/blob/v0.14.0-alpha/data/vehicles.txt)、[Auto Drive 源码](https://github.com/ACDevkit/Kerosene/blob/v0.14.0-alpha/src/autodrive.cpp)与简体中文车型名称节选。中文名取自该版 LARP 发行包的 `mods/Kerosene/locales/zh-CN.ini`，感谢 xuanwoa。参考文件按[原项目许可](vendor/LICENSE)保留，未链接到插件。两版 Auto Drive 文件的 Git 对象均为 `d8cc5999946976a5478c78eb35e26ac49a849667`。
- [ViceHook 0.27.0](https://github.com/ACDevkit/vicehook/tree/kerosene-vicehook-0.27.0) 的头文件和导出表来自 [Kerosene v0.14.1-alpha 附带的 SDK](https://github.com/ACDevkit/Kerosene/tree/v0.14.1-alpha/sdk/vicehook)，保留了 [MIT 许可](vendor/sdk/vicehook/LICENSE)和[第三方声明](vendor/sdk/vicehook/NOTICE.md)。历史快照使用旧的 [0.20.0 SDK](https://github.com/ACDevkit/Kerosene/tree/v0.14.0-alpha/sdk/vicehook)。
- [ScriptHook VI NativeDB](https://github.com/modpapi/scripthook-vi) 采用 [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/)。[接口常量表](src/bindings.hpp)从 [SDK 的 natives.h](https://github.com/ACDevkit/Kerosene/blob/v0.14.0-alpha/sdk/vicehook/inc/natives.h) 选取名称和 64 位标识并重排，已在新 SDK 中核对。实体按 [types.h](https://github.com/ACDevkit/Kerosene/blob/v0.14.1-alpha/sdk/vicehook/inc/types.h) 以两个单元传递。

## 驾驶逻辑与测试

- 参考了 Kero [原有驾驶入口](https://github.com/ACDevkit/Kerosene/blob/v0.14.1-alpha/src/autodrive.cpp#L216-L253)、[接管](https://github.com/ACDevkit/Kerosene/blob/v0.14.1-alpha/src/autodrive.cpp#L306-L334)、[改道](https://github.com/ACDevkit/Kerosene/blob/v0.14.1-alpha/src/autodrive.cpp#L476-L492)及 [GPS 改动 #229](https://github.com/ACDevkit/Kerosene/pull/229)。
- [ViceHook 驾驶研究](https://github.com/0x000NULL/vicehook/blob/main/docs/DRIVING.md)、[脚本接口观察实现](https://github.com/ACDevkit/vicehook/blob/kerosene-vicehook-0.20.0/src/trace.cpp)及[原型索引](https://projects.ethanaldrich.net/vicehook/natives.html)为参数核对提供了参考。项目用 `VEHICLE_482`、`VESSEL_543` 等简称标注尚无公开名称的接口。
- 驾驶模式、目标速度、风格和车型分派依据故事模式实测。见[核验记录](核验记录.md)及[车辆表](载具任务清单.csv)。车型数据来自 Kero 名单与游戏返回的类别和座位数，车型分组和实测状态为本项目整理。

## 任务导航

- [ViceHook 0.27.0 的事件实现](https://github.com/ACDevkit/vicehook/blob/kerosene-vicehook-0.27.0/src/events.cpp)和 [VhFlow 声明](vendor/sdk/vicehook/inc/main.h)解释了任务期间故事流程暂停推进、玩家仍能驾驶的情形。1.1.0 在玩家请求出发和准备恢复时确认流程状态。
- [moooohung/pqpnavi 的 GPS 布局记录](https://github.com/moooohung/pqpnavi/blob/main/gtaVI/docs/gta6-evidence.md)第 1、7.1 和 7.2 节提供了当前游戏构建的 GPS 槽位和距离字段说明。另参考了 [Kerosene #181](https://github.com/ACDevkit/Kerosene/pull/181) 中对手动路点的研究。本项目单独实现了任务导航候选的读取与筛选，只检查目标和状态，不复制整条路线。

## 到站减速

参考了 [Kerosene 的到站和减速处理](https://github.com/ACDevkit/Kerosene/blob/v0.14.1-alpha/src/autodrive.cpp#L396-L450)。PartnerDrive 保留自身的驾驶任务核对和接管判断，公路进场时使用 `SET_DRIVE_TASK_CRUISE_SPEED` 请求在原任务内减速，到站后使用 `SET_VEHICLE_FORWARD_SPEED` 对已交还的车辆短时制动。独立处理了倒车方向、横滑、车辆离地、确认停稳和超时。不会清除角色的全部任务。
