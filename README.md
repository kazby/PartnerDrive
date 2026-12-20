# PartnerDrive · 搭档驾驶

在 GTA VI 故事模式里，坐在驾驶位就能调用原版搭档的普通或加速驾驶任务。可以单人出发，也可以带乘客。启动、切档和接管都由玩家控制。**1.1.0 支持故事任务中的可驾驶路段，手动路点优先，未标点时尝试跟随任务导航。**

**[下载 1.1.0 安装包](https://github.com/kazby/PartnerDrive/raw/main/dist/PartnerDrive-1.1.0.zip)**　·　[使用说明](使用说明.md)　·　[实测与限制](核验记录.md)　·　[车型清单](载具任务清单.csv)　·　[版本历史](https://github.com/kazby/PartnerDrive/commits/main/)

## 安装

1. 核对运行环境。测试使用 Windows、LarpCity 1.3.1、GTA VI 1.0.2.1（build 1794606036）。支持 **Kerosene 0.14.1-alpha + ViceHook 0.27.0** 和 **Kerosene 0.14.0-alpha + ViceHook 0.20.0** 两种组合。其他版本组合会拒绝加载。
2. 退出游戏，解压后只复制 `PartnerDrive.asi` 到 LARP 的 `mods` 目录，与 `Kerosene.asi`、`ViceHook.dll` 同级。升级前先结束驾驶。插件不修改 Kero 自带的快捷键设置。
3. 在 Kero 里腾出内置 Auto Drive 的 **L** 和 **RB + 下**，或者在 **F4 → 扩展 → 搭档驾驶 → 自定义按键** 中给本插件另选按键。不要同时启动两个自动驾驶。

## 驾驶

- **故事任务中**，等剧情把车交给你。地图有任务导航时直接启动。可以随时手动标点改道，删除标点后会再找任务导航。若目标只有图标、没有可读的路线，或出现多个无法区分的终点，请自己标点。
- **自由活动时**，通常要设置至少 100 米外的地图路点。故事任务或已识别的任务路线允许从 30 米外启动。导航目标消失且没有新目标时会结束驾驶。
- **行驶中**也可启动，踩着油门时请在 5 秒内松开。关闭菜单后同时按组合键。单按 R1 留给游戏开火。

| 操作 | PlayStation | Xbox | 键盘 |
|---|---|---|---|
| 加速出发或接管 | R1 + 方向下 | RB + 方向下 | L |
| 切换普通与加速 | 方块 + 方向右 | X + 方向右 | Ctrl + 小键盘 9 |
| 手动接管 | L2、R2 或明显转向 | LT、RT 或明显转向 | WASD、方向键或空格 |
| 结束驾驶 | 可自定义 | 可自定义 | Ctrl + 小键盘 3 |

普通出发可从菜单选择或单独绑定按键。移动路点会重新规划路线。自定义巡航时速支持分档设置，实际车速由游戏决定。解除驾驶后车辆仍有惯性，请自行制动。

## 意外中断

已确认的驾驶任务意外丢失后，插件会核对当前角色、主驾驶位、载具、目标和操控输入。只有游戏已回到该车的手动驾驶任务，才会按原档位重试。30 秒内最多恢复 3 次。手动接管、主动结束、换人换车、目标消失、到达或剧情接手都会阻止自动重启。请以实际控制权和屏幕提示为准。

## 适用范围

道路采用原版搭档的两档任务。船只使用单独的原版水上任务，反向改道可能倒船或打转。自行车使用限速渐进起步，仍有摔车风险。开发期间实测了 Lowline、Avarus、Torlan 和 BMX。327 个车型的分类不能代表逐辆试驾，飞行和轨道载具尚未验证。下载源码后可直接打开 `载具任务查询.html` 离线筛选。

插件会通过 ViceHook 下达游戏任务并只读核对任务状态。使用了与游戏版本相关的内部布局，启动时可能短暂停顿，版本不符存在闪退风险。只在故事模式中使用。不要在强制演出或脚本接管期间启动。退出驾驶后再重载插件。

## 构建与核验

在 Windows 上使用 Visual Studio 2022 的 C++ x64 工具，执行以下命令。第二条命令需要 Python 3。

```bat
build.cmd test
python -B tests\verify_catalog.py
```

构建默认写入 `build`。模拟测试不运行游戏。安装包中的插件 SHA-256 为 `b02c9a7b158746fe4376c57c06e8f27d31563c56d4999734a4d67b9cfa592b34`。

[驾驶控制](src/controller.hpp) · [任务导航](src/navigation.hpp) · [任务分派](src/task_read.hpp) · [参数](src/profile.hpp) · [依赖与署名](SOURCES.md)

## English

PartnerDrive is a story-mode Kerosene add-on that uses the game's partner driving tasks while the player remains in the driver's seat. No additional character is spawned. Copy only `PartnerDrive.asi` into the LARP `mods` directory. Free the built-in Auto Drive bindings first. Press **L** or **RB + D-pad Down**. A manual pin overrides mission GPS. Clear the pin to follow a readable mission route. In free roam, set a waypoint at least 100 m away. A dropped drive can resume after a fresh control check. Explicit takeover cancels retries. Brake, accelerate or steer to take over. **X + D-pad Right** switches modes. The menu is in Chinese.

This project is independent of Kerosene and ViceHook. The [dependency notes](SOURCES.md) list their licenses and the modified [ScriptHook VI NativeDB](https://github.com/modpapi/scripthook-vi) subset, used under [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/).
