# PartnerDrive 0.1.0 依赖与来源

本目录的 `src` 实现独立 Kerosene 扩展。`tests` 提供离线模拟宿主。运行实际插件只需要 `PartnerDrive.asi` 和已有的 Kerosene、ViceHook。

- [Kerosene v0.14.0-alpha](https://github.com/ACDevkit/Kerosene/tree/v0.14.0-alpha) 的 [扩展接口](https://github.com/ACDevkit/Kerosene/blob/v0.14.0-alpha/include/kerosene_addon.h)、[车型表](https://github.com/ACDevkit/Kerosene/blob/v0.14.0-alpha/data/vehicles.txt) 和 [Auto Drive 源码](https://github.com/ACDevkit/Kerosene/blob/v0.14.0-alpha/src/autodrive.cpp) 按 [MIT 许可](vendor/LICENSE) 使用。车型表只保留了部分公路车名称和对应特殊键。参考代码单独放在 `reference`，不参与插件构建。其 Git blob 为 `d8cc5999946976a5478c78eb35e26ac49a849667`。
- [同一版本附带的 ViceHook SDK](https://github.com/ACDevkit/Kerosene/tree/v0.14.0-alpha/sdk/vicehook) 位于 [vendor/sdk/vicehook](vendor/sdk/vicehook)。随附 [MIT 许可](vendor/sdk/vicehook/LICENSE) 及 [第三方说明](vendor/sdk/vicehook/NOTICE.md)。对应 [ViceHook 分支标签](https://github.com/ACDevkit/vicehook/tree/kerosene-vicehook-0.20.0)。
- [ScriptHook VI NativeDB](https://github.com/modpapi/scripthook-vi) 采用 [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/)。`src/bindings.hpp` 从 [SDK 的 natives.h](https://github.com/ACDevkit/Kerosene/blob/v0.14.0-alpha/sdk/vicehook/inc/natives.h) 提取所需的名称及 64 位标识，并改为常量表。实体按 [SDK 的 types.h](https://github.com/ACDevkit/Kerosene/blob/v0.14.0-alpha/sdk/vicehook/inc/types.h) 以两个单元传递。
- [ViceHook 的驾驶研究](https://github.com/0x000NULL/vicehook/blob/main/docs/DRIVING.md)、[nativeWatch 实现](https://github.com/ACDevkit/vicehook/blob/kerosene-vicehook-0.20.0/src/trace.cpp) 及 [Kero 的 GPS 改动 #229](https://github.com/ACDevkit/Kerosene/pull/229) 是核对路线、脚本监听与参数的参考资料。
