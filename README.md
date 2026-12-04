# BF1BOT AI Patch

《战地 1》离线人机模组（**BF1BOT_3779779 Pre-Alpha v0.3**）的运行期 AI 行为热补丁、开源 `dinput8.dll` 代理加载器与本地 Web 配置台。

![Version](https://img.shields.io/badge/version-3.6.9-blue)
![Patches](https://img.shields.io/badge/patches-113%20%2B%203-green)
![Platform](https://img.shields.io/badge/platform-Windows%20x64-lightgrey)
![License](https://img.shields.io/badge/license-MIT-yellow)
![AI-Assisted](https://img.shields.io/badge/developed%20with-AI%20assistance-purple)

> **重要说明**
> - 本仓库仅包含开源补丁表、代理源码、配置台与工具脚本，**不包含**游戏本体、原版闭源模组（`dinput8.dll`，约 7.5 MB，作者 `Misaka_Mikoto_01`）或任何预编译二进制（`.dll` / `.exe` / `.zip`）。使用前请自行安装原版 **BF1BOT v0.3**。
> - **AI 辅助编写声明**：本项目由维护者负责需求设计、架构决策与实机测试，代码实现、逆向分析整理、自动化脚本及文档均在 **AI 辅助下编写与迭代**。

---

## 核心特性

### 1. 运行期 AI 行为热补丁（113 条）
所有补丁均在进程启动时按模块写入内存，不修改磁盘上的原版模组文件；每条补丁均携带 `EXPECT` 原始字节校验，版本不匹配时自动拒绝写入。

| 模块 | 条数 | 主要优化 |
| :--- | ---: | :--- |
| 基础行为（v2） | 32 | 手雷投掷距离/接触时间/冷却、医疗与弹药补给阈值、载具补位扩容与玩家驾驶位识别 |
| 自动上车 & 弃车冷却 | 12 | 就近补位与上座流程；缩短无路线进展后的司机重试冷却 |
| 削弱迫击炮 | 10 | 迫击炮部署与补弹节流，限制每队上限 |
| 飞机反 AA | 6 | 飞机炮手优先索敌并压制地面防空炮 |
| 动态部署 & 定点武器 | 21 | 进攻/防守部署点距离约束；固定机枪 / AA / 野战炮接近与上座 |
| 前线推进 & 脱困翻越 | 28 | 修复旧目标导致的进攻停滞；优化卡死侧移脱困与矮墙翻越判定 |
| 进点投掷节奏（v3.5） | 4 | 可调聚集目标接触等待与投掷后冷却倍率 |

### 2. 代理层扩展（`dinput8.dll`）
- **原生自动标记**：友军人机在视线（LOS）内发现目标后调用服务端原生 `ActiveSpot`，由游戏原生渲染 3D / 小地图标记，不修改 HUD，支持距离、冷却与全局频控。
- **玩家医疗与弹药支援**：玩家受伤或备弹不足时，相应兵种会在两倍支援搜索半径内优先走近投包（默认 30 米）。医疗、弹药可各由一名人机响应。
- **定点防空炮**：人机对飞机持续射击时，默认每 32 个模拟 tick 停火 6 个，各炮位按人机编号错开。可在 `bf1bot_tweaks.ini` 的 `[aircraft]` 下调整 `fixed_aa_pause_ticks`（0–31，0 为原版节奏，默认 24）。
- **载具驾驶**　远处目标寻路失败时，司机可沿短路段逐段推进。直线走不通，或同一辆车在同一处两次因障碍放弃路线时，司机会尝试从侧面绕行。候选路线须容得下车身转向，且两侧履带和车身中心均有地面支撑。反复打滑或顶墙时，司机会临时跳过刚才无效的方向。
- **BL 9.2 攻城炮**　凡尔登的 AI 可走到炮位、入座并使用游戏原生炮控。设 `[vehicles] enable_bl9_howitzer=0` 可关闭。
- **载具乘员与行动模式**　步兵会靠近慢速友军载具补位。遇到只能从乘员席进入的空车，AI 可先上车，等玩家优先时间结束后再接管空缺的驾驶席。坦克等待寻路或刚收到路线时，乘员和司机在原生弃车时限后各有最多 8 秒等待路线推进。行动模式另有前线推进修复。
- **玩家载具优先（P1 测试版）**：前台按 `F1–F8` 可接管 AI 座位，行动模式坦克或飞机刷新后默认给玩家 5 秒优先部署时间。
- **满员换队与行动归队**：两队默认可满编，标准 64 人局可容纳 1 名玩家和 63 名 AI。玩家加入或换到满员阵营时，目标队腾出一个 AI 席位。换边后，原队可补回 AI。行动模式会记住玩家所选阵营，换图后协助归队。自定义房间可用 `[teams] match_player_limit` 指定总人数上限。
- **AI 兵种与武器禁用**　在配置台的「武器与装备权限」中可禁用普通 AI 步兵兵种，至少保留一个。主、副武器可按兵种分类勾选，也可填型号目录名（如 `RemingtonM10`）或变体资源名，名单上限 **256** 项。若某兵种缺少合规装备，AI 会尝试其他允许的步兵兵种。玩家和载具专用兵种保留原配装。
- **完整中文装备目录**　配置台内置随包数据 `gui/data/class_equipment.json`：**150 条主/副武器变体、38 种道具与手雷**，全部带中文名。「禁用清单」的「变体（精确）」分组可按具体型号变体精确禁用；「禁用 AI 道具」按突击/医疗/支援/侦察/手雷分组逐项勾选。未收录的装备仍可在「自定义 ID」里填型号目录名或资源名。玩家与载具专用兵种不受影响。
- **行动模式兵力**　「对局设置 → 行动模式兵力」直接改 `config.txt` 的 `[Operations]`：初始与第 2/3/4 批次票数（`-1` 或 `1–65535`）、进入新区最少补票与撤退击杀返票（`-1` 或 `0–65535`）。`-1` 沿用原版；填了非 `-1` 的项部署时自动落盘。
- **原模组开关与对局模式**　人机数量写 `config.txt` 的 `[Bots] Count`，并额外暴露 21 项原生 `[Bots]` 子开关（含 `DefenderCounterattack` 防守方反击）（配装 / 出生 / 寻路 / 战斗 / 支援 / 手雷 / 载具 / 飞机 / 骑兵 / 迫击炮 / 巨兽 / 刺杀 等）。**对局模式不在 `config.txt` 里**——离线服务端只从游戏目录的 `MapList.txt` 读取，控制台按行只替换模式字段，关卡路径与重复次数保持不变。
- **精英兵部署（已下线）**　⚠️ 该功能已从控制台移除：其 Frosty 资源会改写前端 `NetworkRegistry`，实测开启后部署界面会停在「足够玩家就绪后开始回合」——回合计时其实在跑，但任何兵种都无法部署、聊天发不出去、换边点不动。因此控制台不再提供任何入口，配置文件里的 `[elite_kits]` 每次部署都会被强制写回 `enabled=0` / `player_enabled=0`，启动游戏也不再拼接 `-dataPath`。资源文件仍留在 `Frosty/` 中仅作留存，**请勿手动启用**。
- **附加规则包（可选）**　`files/extensions/` 下的规则包在「武器与装备权限 → 附加规则包」勾选后随部署合并进补丁表（113 条基线不被覆盖）。当前提供一项：**走廊目标·屋顶不可达修正** —— 走廊把目标点选在屋顶/上层时，原逻辑只冻结路径进度却继续下发那个不可达点，导致 AI 原地反复翻越（凡尔登碉堡区 30 名进攻方滞留最久 1838 秒）；勾选后高度差 > 3 米即释放目标、交回原生导航。
- **已知问题：载具目标抖动**　苏瓦松等地图推进到第二个据点时，坦克可能原地蠕动或乘员弃车。**该问题尚未解决**；载具目标防抖规则包为尝试方向、未验证有效，默认不启用（默认部署 116 行）。
- **凡尔登行动末区出生点修正**　「部署与备份 → 启动选项」勾选后，「启动游戏」会带上 `-dataPath "ModData/BF1Bot-Frontline"`，加载 `Frosty/Mods/BF1-Verdun-Frontline.fbmod`：只把**凡尔登行动第三战区的四个后场备用出生点**移到实战日志里步兵走过的位置，不改寻路、速度、攻击性与其它地图。方案未构建时开关照常可点但启动会给出明确报错；卡片上的「方案」标签显示**已就绪 / 缺失**。
- **原版模组导入与纯净备份**　「部署与备份」新增导入卡片：直接选择 `BF1BOT_3779779_Pre-Alpha_v0.3.zip` 即可安装原版离线模组（包内 `dinput8.dll` 自动改名为 `bf1bot.dll`），校验包含 `BF1OFFLINE.exe` / `2042LSX.dll` / 约 7.5 MB 的模组 DLL，拒绝路径穿越与超大压缩包。首次写入前会把游戏原文件快照到 `bf1bot_vanilla_backup\`（只创建一次、不覆盖、不含 `config.txt` 与 208 MB 本体）。
- **桌面窗口模式**　控制台默认以独立桌面窗口启动（调用 Edge / Chrome 的 `--app` 模式，窗口 1380×880），系统没有这两个浏览器时自动回退默认浏览器；`参数控制台.bat` 去掉 `--app` 即回到浏览器模式。
- **CPU 调度**　默认「自动」把**完整 CPU 掩码交给 Windows 调度器**（多 CCD / 多 L3 的机器不再被钉在单个缓存簇上，避免出现“CPU 占用率偏低”）。「强制优选」才会把进程钉在最大缓存簇 / 性能核上；「全部核心」在单处理器组内重新申请所有逻辑 CPU；「关闭」完全不碰亲和性。另可调进程优先级与 Windows 节能节流开关。
- **离线规则与性能调优**　「离线对局设置」可将玩家与 AI 士兵受到的伤害调为 50%–200%，默认 100%。同时支持随机人机呼号、支援兵优先弹药箱、X3D / Intel 大小核 CPU 亲和度调度与电源节流关闭。

### 3. 本地 Web 配置台
- 基于 Python 3.10+ 标准库与原生前端实现，**零第三方依赖**，仅监听本机回环地址 `127.0.0.1`。
- **全局搜索**：左侧搜索框输入关键词即可过滤所有页签，命中项自动展开，无匹配页签变灰。
- **页内快捷跳转**：每个页签顶部自动生成折叠区快捷条，支持「展开全部 / 收起全部」。
- 支持补丁模块与 INI 参数可视化调节、预设切换、`.text` 尾区占用预览、自动备份部署、一键回滚、对局日志分析及脱敏诊断日志导出。

---

## 快速开始

### 前置条件
1. 已安装原版 **BF1BOT_3779779 Pre-Alpha v0.3**，游戏根目录存在 `BF1OFFLINE.exe` 与原版 `dinput8.dll`（约 7.5 MB）。
2. 确认原版离线模式可正常运行。

### 方式一：一键安装（推荐）
1. 完全退出游戏（含 `BF1OFFLINE.exe` 及其控制台窗口）。
2. 前往 [Releases](https://github.com/moom1zzziii-glitch/bf1_bot-Optimize/releases) 下载最新压缩包并**完整解压**。
3. 双击 `一键安装.bat`：脚本会自动定位游戏目录、将原版 `dinput8.dll` 重命名为 `bf1bot.dll`、备份旧文件并校验复制结果（升级时保留已有 INI 配置）。
4. 启动 `BF1OFFLINE.exe`。

### 方式二：使用本地 Web 配置台
需要 **Python 3.10 或更高版本**（3.10 起即可，不需要 `pip` 任何第三方包）。双击 `gui/launch_gui.bat`，或运行：

```powershell
python gui/server.py --port 18765
```


> 解释器低于 3.10 时，配置台会直接打印一行中文提示（含当前版本与解释器路径）后退出，不再抛出 ImportError 堆栈。发布包自带 Python 运行时，双击「参数控制台.bat」即可，无需自备 Python。

如需部署仓库外部编译好的 `dinput8.dll`，可传入路径：

```powershell
.\gui\launch_gui.bat --proxy-dll "D:\BF1Builds\dinput8.dll"
```

详细用法见 [docs/GUI使用说明.md](docs/GUI使用说明.md)。

#### 人机精英兵（实验性，默认关闭）

人机侧精英兵重新开放为一个**实验开关**，但资源仍然需要你自己用 Frosty 生成：

1. **资源层**：`Frosty/Mods/BF1-Bot-Elite-Deploy.fbmod` 为五种精英职业（Sentry / Flamethrower / AntiTank / Raider / Runner）生成人机专用士兵蓝图，并注册到地图网络表；
2. **Frosty 方案**：在 Frosty 里把它应用成名为 `ModData/BF1Bot-Elite-AI` 的方案（再加 `BF1-Verdun-Frontline.fbmod` 可生成 `BF1Bot-Elite-AI-Frontline`）；
3. **控制台**：「部署与备份 → 启动选项」勾选 **人机精英兵（实验性）**，启动方案会自动切到「人机精英兵」；然后「一键部署」（写入 `[elite_kits] enabled=1`）→「启动游戏」（自动带 `-dataPath "ModData/BF1Bot-Elite-AI"`）。

**已知风险（务必知道）**：人机包仍需把新士兵蓝图登记进前端 `soldierpresentationsublevel_networkregistry_win32`，早期实测出现过部署界面停在「足够玩家就绪后开始回合」、普通兵种也选不了。若遇到：

- 取消勾选「人机精英兵」→ 一键部署（写回 `enabled=0`）→ 启动方案切回「不加载 ModData」→ 重启游戏即可恢复；
- 玩家侧精英菜单（`BF1-Player-Elite-Menu.fbmod`）**仍然禁用**：`player_enabled` 永远被钉成 0，因为它改写的是部署界面的职业注册表，风险更高。

**离线也要一致**：精英兵开关、ini 与启动方案三者必须一起生效——直接用 `BF1OFFLINE.exe` 启动（不带 `-dataPath`）时，人机也会按 ini 尝试发放精英装备，但游戏里没有对应蓝图，请统一用控制台「启动游戏」。

#### 凡尔登行动末区出生点修正（启动选项）

针对「末区后场出生的防守 AI 只在原地挪动、不向据点推进」的问题，上游分析把凡尔登行动第三战区的四个 `AlternateSpawnEntityData` 后场备用出生点移到了实战日志中步兵真实走过的位置（原始日志里 44 号 AI 第 44 次脱困仍停在约 `(180,110,-323)`，每次只移动约 1.3 米）。资源为 `Frosty/Mods/BF1-Verdun-Frontline.fbmod`。

**启用步骤**：Frosty Mod Manager 新建方案 → 命名 `BF1Bot-Frontline` → 追加该 fbmod → 应用生成 ModData → 控制台「部署与备份 → 启动选项」勾选开关 → 「启动游戏」。控制台只负责选择方案，不负责生成。

**验收口径**（尚未完成实机复打）：取新 PID 的 `reports\runtime_<pid>.log`，确认进入的是凡尔登末区、后方出生点不再落在旧坐标，以及同一名存活步兵能持续靠近当前攻防点或开始有效交火；观察时要区分「已死亡 / 撤退 / 支援 / 炮位 / 移动中卡住」。**资源导出成功不等于全图行为已修复。**

#### 从原版离线模组压缩包导入

还没装原版模组时，「部署与备份 → 原版离线模组导入」可以直接选 `BF1BOT_3779779_Pre-Alpha_v0.3.zip`：

- 校验压缩包必须含 `BF1OFFLINE.exe`、`2042LSX.dll` 与 ≥1 MB 的 `dinput8.dll`，拒绝 `..` 路径穿越与超大包；
- 解压后把模组的 `dinput8.dll` 改名为 `bf1bot.dll`；
- 导入前把游戏原文件快照到 `bf1bot_vanilla_backup\`（只创建一次；不含 `config.txt` 与 208 MB 的 `BF1OFFLINE.exe`）；
- 导入完成后照常点「一键部署」写入 113 条热补丁与代理 DLL。

「随机人机名」在同一页的离线规则中开启。部署并重启游戏后，新建 AI 会显示本局的呼号。同一名册位置的呼号在本次游戏进程中固定。

#### 调整征服胜利分数

1. 将 `BF1ConquestScore.dll` 放入 Frosty Editor 1.0.6.3 的 `Plugins` 目录，启动编辑器并打开完整的《战地 1》安装目录。
2. 在配置台「对局设置与自动标记 → 征服胜利条件」保存基础目标分数（1–100000，首次预填 1000）。
3. 在空白 Frosty 工程里选择 **Tools → Export BF1 conquest score...**，确认分数并导出 `.fbmod`。在 Frosty Mod Manager 中导入并启用该包。更改分数后需重新导出并启用新版。

插件调整普通征服与小型征服布局的基础胜分，两队计分器和回合结算沿用游戏原有的分数倍率。

### 方式三：手动安装与回退
- **手动安装**：退出游戏 → 将原版 `dinput8.dll` 改名为 `bf1bot.dll` → 复制 `dinput8.dll`（代理）、`bf1bot_patches.txt`、`bf1bot_spot.ini`、`bf1bot_tweaks.ini` 至游戏根目录。
- **一键回退**：退出游戏后双击 `一键卸载还原.bat`（或删除上述 4 个文件与 `bf1bot_patch.log`，并将 `bf1bot.dll` 改回 `dinput8.dll`）。
- 完整步骤见 [release/安装与回退说明.txt](release/安装与回退说明.txt)。

---

## 配置说明

所有配置文件均带有详细注释，修改后**重启游戏**生效：

| 配置文件 | 作用 |
| :--- | :--- |
| [patches/bf1bot_spot.ini](patches/bf1bot_spot.ini) | 控制原生自动标记开关、步兵/载具/AA 探测距离、冷却与全局频控 |
| [patches/bf1bot_tweaks.ini](patches/bf1bot_tweaks.ini) | 控制投掷节奏、载具补位/接管/脱困、飞机反 AA、CPU 拓扑调度、行动模式、玩家优先及离线规则（`random_bot_names`、`prefer_ammo_crate` 等） |
| [patches/bf1bot_patches.txt](patches/bf1bot_patches.txt) | 113 条热补丁定义（按模块分块）。如需关闭某模块，请注释该模块下**全部** `0x` 开头行，切勿只注释跳板入口或代码洞穴的一部分 |

`bf1bot_tweaks.ini` 的 `[performance]` 默认在多名步兵同时寻路时缩短每次搜索的时间片，后续更新从原进度继续。设 `spread_infantry_path_work=0` 可恢复原版时间片。默认每 120 个 AI tick（约 4 秒）记录一次各人机的 `bots_motion` 和 `bots_weapon`。需要逐秒记录时可设 `sample_bot_motion_logs=0`。修改后重启游戏。

---

## 从源码编译代理 DLL

环境要求：Windows x64 + [MSYS2](https://www.msys2.org/) UCRT64 工具链（`gcc` 与 `objdump`，默认位于 `C:\msys64\ucrt64\bin`，可用 `-Gcc` 指定路径）。

在仓库根目录执行：

```powershell
$outDir = Join-Path (Split-Path -Parent $PWD.Path) 'bf1bot-build'
New-Item -ItemType Directory -Path $outDir -Force | Out-Null
$dll = Join-Path $outDir 'dinput8.dll'
powershell -NoProfile -ExecutionPolicy Bypass -File .\proxy\build.ps1 -Out $dll
```

构建脚本会静态链接生成仅依赖 `KERNEL32.dll` 与 `ucrtbase.dll` 的代理 DLL，并自动通过 `objdump` 校验导入表及 [proxy/dinput8.def](proxy/dinput8.def) 中的 6 个标准导出符号。

征服分数插件单独编译，使用 Frosty Editor 1.0.6.3 目录内的 SDK。以下命令生成 `BF1ConquestScore.dll`：

```powershell
.\tools\conquest\build.ps1 -FrostyDirectory 'D:\FrostyEditor' -OutputDirectory $outDir
```

---

## 目录结构

```text
bf1_bot-Optimize/
├─ LICENSE                 # MIT 开源许可证
├─ gui/                    # Web 配置台（启动脚本、后端、前端、预设、日志模块）
│  └─ data/                # 装备目录数据（class_equipment.json，中文名 + 资源 ID）
├─ proxy/                  # 代理加载器源码（C / 汇编 / 构建脚本 / 测试）
├─ patches/                # 113 条补丁表、默认 INI 配置与逆向笔记
├─ release/                # 一键安装与卸载脚本
├─ tools/                  # 校验与打包辅助脚本
├─ tests/                  # 配置台与日志系统单元测试
├─ dumpwork/               # 内存取证与分析脚本
└─ docs/                   # 变更记录、GUI 说明与验证文档
```

---

## 文档导航

- [GUI 使用说明](docs/GUI使用说明.md)
- [变更记录（CHANGELOG）](docs/CHANGELOG.md)
- [部署与打包说明](docs/部署说明.md)
- [安装与回退说明](release/安装与回退说明.txt)
- [人机卡住与重新部署-方案](docs/人机卡住与重新部署-方案.md)
- [发布约定（Pre-release / 命名 / 正文要求）](docs/发布约定.md)
- [本版说明与声明（发布页）](../../releases/latest)
- [逆向与验证记录（v3.3）](docs/逆向与验证-v3.3.md)

---

## 常见问题

- **启动闪退或补丁未生效**：检查游戏目录下的 `bf1bot_patch.log`（目录只读时自动回退至 `%TEMP%\BF1BOT-<PID>-patch.log`）。`MISMATCH` 表示模组版本不匹配，`REVERTED` 表示补丁被覆盖；同时确认 `bf1bot.dll` 为原版约 7.5 MB 的模组文件。
- **杀毒软件误报**：代理 DLL 涉及运行期内存字节修改，容易触发启发式拦截。请仅从官方 Release 获取或自行从源码编译核验。
- **路径兼容性**：代理已全面使用宽字符路径，但《战地 1》本体对含中文/特殊字符的路径仍可能异常，建议优先使用纯英文目录。
- **人机不自动标记**：确认 `bf1bot_spot.ini` 中 `enable_auto_spot=1`，查看日志中 `spot_stats` 是否增长，并核对当前对局原生 `Enable3dSpotting` / `EnableMinimapSpotting` 设置。

---

## 安全、免责与致谢

- **安全与隐私**：本仓库不包含任何可执行二进制、账号凭据或本机隐私路径；补丁写入前强制校验 `EXPECT` 字节，运行期由 watchdog 持续监控补丁完整性。
- **AI 辅助开发**：本项目在开发、逆向整理与文档撰写过程中广泛采用了 AI 辅助编程工具，所有关键改动均结合离线校验与实机测试进行复核，但仍可能存在边界缺陷，欢迎通过 Issue 反馈。
- **免责声明**：本项目仅用于单机 / 离线人机行为研究与学习，不涉及联机、反作弊绕过或任何商业分发。使用前请备份存档，使用本工具产生的一切风险由使用者自行承担。
- **不含游戏本体与闭源模组**：仓库与发布包**不包含**《战地 1》任何游戏文件，也不包含原版离线模组 `BF1BOT_3779779 Pre-Alpha v0.3` 的二进制；玩家需自行准备 `BF1BOT_3779779_Pre-Alpha_v0.3.zip`，再通过配置台的「原版离线模组导入」安装。该模组的著作权归其作者所有。
- **联机不可用**：本项目面向离线人机模式（`BF1OFFLINE.exe`），不支持、也不应尝试用于官方联机对局；上游原版模组说明书中亦写明「此版本暂时不支持联机」。
- **实验性功能（人机精英兵）**：默认关闭，需要 Frosty 生成 `ModData/BF1Bot-Elite-AI` 后在控制台开启；若部署界面异常，取消勾选并重新部署即可回滚（玩家侧精英菜单永久禁用）。
- **AI 辅助与责任边界**：本项目在需求设计、架构决策与实机测试由维护者负责，代码实现、逆向整理、自动化脚本与文档大量借助 AI 辅助完成；关键改动均配合离线校验与实机验证复核，但**不承诺无缺陷**，请在理解风险后使用。
- **致谢**：感谢 **Misaka_Mikoto_01** 开发的原版 **BF1BOT_3779779 Pre-Alpha v0.3** 离线人机模组；装备目录数据参考 **siilm/battlefield-director**（MIT）与 **bili-22/BF1.ServerAdminTools** 的武器数据整理；换边/满员逻辑与代理补丁源自上游 **BF1BOT AI Patch** 社区贡献。

## 许可证

本项目基于 [MIT License](LICENSE) 开源。
