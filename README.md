# PartnerDrive · 搭档驾驶

在 GTA VI 故事模式里，坐在驾驶位就能调用原版搭档的普通或加速驾驶任务。可以单人出发，也可以带乘客。启动、切档和接管都由玩家控制。**进入终点时保留原版的最后一段转向。手动路点优先，未标点时尝试跟随任务导航。**

**[1.3.0-yield.8 试用包](dist/PartnerDrive-1.3.0-yield.8.zip)**　·　[1.2.2 稳定版下载](https://github.com/kazby/PartnerDrive/raw/2a14747771b48a83504dfc2227358b69381b4e42/dist/PartnerDrive-1.2.2.zip)　·　[使用说明](使用说明.md)　·　[实测与限制](核验记录.md)　·　[车型清单](载具任务清单.csv)　·　[版本历史](https://github.com/kazby/PartnerDrive/commits/main/)

## 船只接管和熄火恢复

**1.3.0-yield.8** 改进了船只交接。按 L2、给油、转向或再次按启动键，插件会先让驾驶员结束操船任务，再连续两次核对手动操舵任务。若显示「未确认手动操船」，再按启动键可重试交还。

行驶中的汽车、摩托和机动船在连续检测到熄火后会自动尝试点火，保留当前档位和路线。等红灯时只要发动机还在运行，就不会发出点火请求。游戏拒绝点火时会延长重试间隔。实测与模拟的范围见[核验记录](核验记录.md)。

## 自适应兼容

从 **1.3.0-yield.7** 开始，更新 Kero 后照常启动游戏。PartnerDrive 加载时检查 Kero 扩展接口、ViceHook 能力、游戏构建和必需的游戏调用。接口仍然兼容时，无需为每一个 Kero 版本重新编译。原有驾驶、让行、按键和设置不变。

## 智驾自动让行

**yield.5 等你超车后再回并**　同向前车按让行开始时的实速靠边。直路上，前车横向让开约 1.7 米后会沿旁边继续走，通常等你领先超过 8 米才恢复普通巡航。一次让行从开始算起最多约 10 秒。转弯、明显减速、偏离道路或手动接管会提前结束。已停住的车等它自然起步，游戏仍可因路况刹车。

**yield.2 性能修复**　让行循环已移除耗时的剧情查询。保留原有探测范围和扫描频率，密集车流分帧处理。首次接入或中断后重新接入时仍须核对剧情状态，可能短暂停顿。

**启动智驾后自动工作，普通档和加速档都适用。** 原版搭档任务确认后，汽车、摩托和自行车在移动中会请求附近普通车让行。无需鸣笛、闪灯或加装 SirenMod。默认快捷键仍为 **R1 + 方向下** 或 **L**。单按 R1 保留开火，L2 随时接管。

在 **F4 → 扩展 → 搭档驾驶** 里，「智驾自动让行」默认开启。「横向来车让行」默认关闭，打开后才会请求即将横穿的车辆短暂停车。这两个设置不会给手动驾驶增加功能。

本版从 [PartnerDrive 1.2.2](https://github.com/kazby/PartnerDrive/tree/2a14747771b48a83504dfc2227358b69381b4e42) 出发，采用 [SirenMod 2.0.0](https://github.com/Doffo-1/SirenMod/tree/v2.0.0) 的让行算法。普通车辆会收到临时靠边请求，之后尝试回到普通车流。原司机可能改变路线，路窄或拥堵时仍可能发生剐蹭。不要同时运行其他控制同一批司机的让行插件。详见[使用说明](使用说明.md)和[许可](SOURCES.md)。

## 安装

1. 核对运行环境。GTA VI 1.0.2.1（build 1794606036），Kerosene 扩展接口 1.3 或更新的 1.x，ViceHook 0.20.0 起的 0.x 或 1.x。所有必需接口均须可用。测试环境为 Windows、LarpCity 1.3.1。游戏本体升级仍需核对。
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

构建默认写入 `build`。模拟测试不运行游戏。请用 [SHA256SUMS.txt](SHA256SUMS.txt) 核对安装包和解压出的插件。此版 `PartnerDrive.asi` 的 SHA-256 为 `6b1e64850fc839e3f6502867f73ea9971d3da2d7a6092099219913a669988bec`。

[驾驶控制](src/controller.hpp) · [操舵与点火](src/recovery.hpp) · [让行策略](src/yield_policy.hpp) · [车流控制](src/auto_yield.hpp) · [任务导航](src/navigation.hpp) · [任务分派](src/task_read.hpp) · [参数](src/profile.hpp) · [依赖与署名](SOURCES.md)

## 历史快照

[1.3.0-yield.7](https://github.com/kazby/PartnerDrive/tree/6981f6a353e1ae965d7211c274977ed3e28f75da) · [1.3.0-yield.2](https://github.com/kazby/PartnerDrive/tree/2118e2b4c735bd1b466c3fccf48530d417859f58) · [1.2.2](https://github.com/kazby/PartnerDrive/tree/2a14747771b48a83504dfc2227358b69381b4e42) · [1.2.1](https://github.com/kazby/PartnerDrive/tree/a05d4c0d29ea30a9f3f03d2f3f66aea86196c6fd) · [1.2.0](https://github.com/kazby/PartnerDrive/tree/5f290daf649db70afb57697d53d11c7ac4cb48a2) · [1.1.0](https://github.com/kazby/PartnerDrive/tree/e46d2958fa4791ce7cfc6af0f7854a255d4d95cc) · [1.0.1](https://github.com/kazby/PartnerDrive/tree/184cbb4bb0b7a8b7aabe6f8171757141412a4b60) · [1.0.0](https://github.com/kazby/PartnerDrive/tree/e431cfb86f607c332cec47c1d8915216ca5e0220) · [0.12.0](https://github.com/kazby/PartnerDrive/tree/3f70d888b9f451fd765941c383d98a126cb7413b) · [0.3.0](https://github.com/kazby/PartnerDrive/tree/ab9f30cedfa41bf2264178e2fabfc9dbe9ea96c8) · [0.1.0](https://github.com/kazby/PartnerDrive/tree/d59995f9586dfbddfb428f25d508aba4491f82d6)

旧版可在对应提交中查找插件或源码。回退前请核对该版本支持的 Kerosene 和 ViceHook 组合。

## English

PartnerDrive 1.3.0-yield.8 verifies manual steering after boat takeover and retries ignition after a confirmed stall in a car, motorcycle or powered boat. It checks the host API and available features at load time. It uses the original story-mode partner driving tasks on build 1794606036. After either road mode is confirmed, nearby drivers can move aside automatically. Same-direction drivers get a moving target at their own measured speed and normally stay aside until the player is more than eight metres ahead. Turns, slowdowns, takeover or a ten-second limit can end the request earlier. The game may still brake. The traffic loop distributes work across frames and skips the expensive story lookup. Starting or recovering a drive can still cause a short pause. No siren, flashing lights or extra installation is required. The optional crossing stop is off by default. A released driver may take a different route.

Install only `PartnerDrive.asi` in the LARP `mods` directory. Free the built-in Auto Drive bindings first. Press **L** or **RB + D-pad Down**. A manual pin overrides mission GPS. Brake or steer to take over. Take over before reloading the plugin.

This project is independent of Kerosene and ViceHook. The [dependency notes](SOURCES.md) list their licenses and the modified [ScriptHook VI NativeDB](https://github.com/modpapi/scripthook-vi) subset, used under [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/).
