# PartnerDrive · 搭档驾驶

在 GTA VI 故事模式里，坐在驾驶位就能调用原版搭档的普通或加速驾驶任务。可以单人出发，也可以带乘客。启动、切档和接管都由玩家控制。**进入终点时保留原版的最后一段转向。手动路点优先，未标点时尝试跟随任务导航。**

**[下载 1.2.2 安装包](https://github.com/kazby/PartnerDrive/raw/main/dist/PartnerDrive-1.2.2.zip)**　·　[使用说明](使用说明.md)　·　[实测与限制](核验记录.md)　·　[车型清单](载具任务清单.csv)　·　[版本历史](https://github.com/kazby/PartnerDrive/commits/main/)

**1.2.2 新增 Kerosene 0.14.2-alpha 与 ViceHook 0.28.1 的组合。** 驾驶逻辑、任务导航和手柄按键与 [1.2.1](https://github.com/kazby/PartnerDrive/tree/a05d4c0d29ea30a9f3f03d2f3f66aea86196c6fd) 相同。升级时只需替换 `PartnerDrive.asi`。两组旧版宿主仍可使用。

## 安装

1. 核对运行环境。测试使用 Windows、LarpCity 1.3.1、GTA VI 1.0.2.1（build 1794606036）。支持 **Kerosene 0.14.2-alpha + ViceHook 0.28.1**、**Kerosene 0.14.1-alpha + ViceHook 0.27.0** 和 **Kerosene 0.14.0-alpha + ViceHook 0.20.0** 三种组合。其他版本组合会拒绝加载。
2. 退出游戏，解压后只复制 `PartnerDrive.asi` 到 LARP 的 `mods` 目录，与 `Kerosene.asi`、`ViceHook.dll` 同级。升级前先结束驾驶。插件不修改 Kero 自带的快捷键设置。
3. 在 Kero 里腾出内置 Auto Drive 的 **L** 和 **RB + 下**，或者在 **F4 → 扩展 → 搭档驾驶 → 自定义按键** 中给本插件另选按键。不要同时启动两个自动驾驶。

## 驾驶

- **故事任务中**，等剧情把车交给你。地图有任务导航时直接启动。可以随时手动标点改道，删除标点后会再找任务导航。若目标只有图标、没有可读的路线，或出现多个无法区分的终点，请自己标点。
- **距离终点至少 10 米**就可以启动。院子或停车场的路点尽量设在可驶入的内部位置。选择入口外的人行道时，游戏可能只开到路边。
- **行驶中**也可启动，踩着油门时请在 5 秒内松开。关闭菜单后同时按组合键。单按 R1 留给游戏开火。

| 操作 | PlayStation | Xbox | 键盘 |
|---|---|---|---|
| 加速出发或接管 | R1 + 方向下 | RB + 方向下 | L |
| 切换普通与加速 | 方块 + 方向右 | X + 方向右 | Ctrl + 小键盘 9 |
| 手动接管 | L2、R2 或明显转向 | LT、RT 或明显转向 | WASD、方向键或空格 |
| 结束驾驶 | 可自定义 | 可自定义 | Ctrl + 小键盘 3 |

普通出发可从菜单选择或单独绑定按键。移动路点会重新规划路线。自定义巡航时速支持分档设置，实际车速由游戏决定。主动接管时车辆仍有惯性，请自行制动。

## 到站自动停车

公路上接近终点时，插件在当前任务上请求减速。原版开始转弯、绕行或驶入入口时，会保留原任务。游戏提前清掉导航线时，终点附近最多给原任务 20 秒继续驶入。接近实际标点才开始停车，两次确认低速后显示「已到达并停稳」。刹车、油门或转向仍可随时接管。

停车后不会锁手刹，坡道或水流仍可能让载具移动。它不会寻找停车位，也不能保证压中每个任务触发点。飞行和轨道载具不做强制减速。没有看到停稳提示时请手动制动。

## 意外中断

已确认的驾驶任务意外丢失后，插件会核对当前角色、主驾驶位、载具、目标和操控输入。车辆回到手动驾驶时可按原档位恢复。若原请求还在但运行模式异常，会先核对该请求是否仍属于插件。30 秒内最多恢复 3 次。手动接管、主动结束、换人换车、目标消失、到达或剧情接手都会阻止自动重启。请以实际控制权和屏幕提示为准。

## 适用范围

道路采用原版搭档的两档任务。船只使用单独的原版水上任务，反向改道可能倒船或打转。自行车使用限速渐进起步，仍有摔车风险。开发期间实测了 Lowline、Avarus、Torlan 和 BMX。327 个车型的分类不能代表逐辆试驾，飞行和轨道载具尚未验证。下载源码后可直接打开 `载具任务查询.html` 离线筛选。

插件会通过 ViceHook 下达游戏任务并只读核对任务状态。使用了与游戏版本相关的内部布局，启动时可能短暂停顿，版本不符存在闪退风险。只在故事模式中使用。不要在强制演出或脚本接管期间启动。退出驾驶后再重载插件。

## 构建与核验

在 Windows 上使用 Visual Studio 2022 的 C++ x64 工具，执行以下命令。第二条命令需要 Python 3。

```bat
build.cmd test
python -B tests\verify_catalog.py
```

构建默认写入 `build`。模拟测试不运行游戏。安装包中的插件 SHA-256 为 `17da290d4de27b85401729612e5526ccef34b0aac819c03acd4edaa116022c7a`。

[驾驶控制](src/controller.hpp) · [任务导航](src/navigation.hpp) · [任务分派](src/task_read.hpp) · [参数](src/profile.hpp) · [依赖与署名](SOURCES.md)

## 历史快照

[1.2.1](https://github.com/kazby/PartnerDrive/tree/a05d4c0d29ea30a9f3f03d2f3f66aea86196c6fd) · [1.2.0](https://github.com/kazby/PartnerDrive/tree/5f290daf649db70afb57697d53d11c7ac4cb48a2) · [1.1.0](https://github.com/kazby/PartnerDrive/tree/e46d2958fa4791ce7cfc6af0f7854a255d4d95cc) · [1.0.1](https://github.com/kazby/PartnerDrive/tree/184cbb4bb0b7a8b7aabe6f8171757141412a4b60) · [1.0.0](https://github.com/kazby/PartnerDrive/tree/e431cfb86f607c332cec47c1d8915216ca5e0220) · [0.12.0](https://github.com/kazby/PartnerDrive/tree/3f70d888b9f451fd765941c383d98a126cb7413b) · [0.3.0](https://github.com/kazby/PartnerDrive/tree/ab9f30cedfa41bf2264178e2fabfc9dbe9ea96c8) · [0.1.0](https://github.com/kazby/PartnerDrive/tree/d59995f9586dfbddfb428f25d508aba4491f82d6)

正式版可在对应提交下载 `PartnerDrive.asi`。开发版仅保留源码和模拟测试。请先核对旧版所需的宿主版本。

## English

PartnerDrive 1.2.2 adds support for Kerosene 0.14.2-alpha with ViceHook 0.28.1. It is a story-mode Kerosene add-on that uses the game's partner driving tasks while the player remains in the driver's seat. No additional character is spawned. Copy only `PartnerDrive.asi` into the LARP `mods` directory. Free the built-in Auto Drive bindings first. Press **L** or **RB + D-pad Down**. A manual pin overrides mission GPS. Clear the pin to follow a readable mission route. Start at least 10 m from the destination. The original driving task keeps its final turn when the route ends near the gate. A dropped drive can resume after a fresh control check. Explicit takeover cancels retries. The add-on slows down near arrival and checks for a standstill. No parking brake is latched. Brake, accelerate or steer to take over. **X + D-pad Right** switches modes. The menu is in Chinese.

This project is independent of Kerosene and ViceHook. The [dependency notes](SOURCES.md) list their licenses and the modified [ScriptHook VI NativeDB](https://github.com/modpapi/scripthook-vi) subset, used under [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/).
