# BF1BOT AI Patch

《战地 1》离线人机模组（**BF1BOT_3779779 Pre-Alpha v0.3**）的运行期 AI 行为热补丁、开源 `dinput8.dll` 代理加载器与本地 Web 配置台。

本项目当前处于 **Public Beta（公开测试）** 阶段，尚未稳定，功能与配置兼容仍可能变化，更新前建议备份。自原开发编号 `v3.5-r3` 后，发行版本改用 SemVer 2.0.0 规范，完整保留原有功能，并非功能回退。当前版本号见根目录 [`VERSION`](VERSION)，更多说明详见 [docs/版本管理与发行.md](docs/版本管理与发行.md)。

[![Public Beta](https://img.shields.io/badge/channel-Public%20Beta-orange)](VERSION)
![Patches](https://img.shields.io/badge/patches-113-green)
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
- **定点防空炮**：人机对飞机持续射击时，默认每 32 个模拟 tick 停火 6 个，各炮位按人机编号错开。可在 `bf1bot_tweaks.ini` 的 `[aircraft]` 下调整 `fixed_aa_pause_ticks`（0–16，0 为原版节奏）。
- **载具驾驶**　远处目标寻路失败时，司机可沿短路段逐段推进。直线走不通，或同一辆车在同一处两次因障碍放弃路线时，司机会尝试从侧面绕行。候选路线须容得下车身转向，且两侧履带和车身中心均有地面支撑。反复打滑或顶墙时，司机会临时跳过刚才无效的方向。
- **BL 9.2 攻城炮**　凡尔登的 AI 可走到炮位、入座并使用游戏原生炮控。设 `[vehicles] enable_bl9_howitzer=0` 可关闭。
- **载具乘员与行动模式**　步兵会靠近慢速友军载具补位。遇到只能从乘员席进入的空车，AI 可先上车，等玩家优先时间结束后再接管空缺的驾驶席。坦克等待寻路或刚收到路线时，乘员和司机在原生弃车时限后各有最多 8 秒等待路线推进。行动模式另有前线推进修复。
- **玩家载具优先（P1 测试版）**：前台按 `F1–F8` 可接管 AI 座位，行动模式坦克或飞机刷新后默认给玩家 5 秒优先部署时间。
- **满员换队与行动归队**：两队默认可满编，标准 64 人局可容纳 1 名玩家和 63 名 AI。玩家加入或换到满员阵营时，目标队腾出一个 AI 席位。换边后，原队可补回 AI。行动模式会记住玩家所选阵营，换图后协助归队。自定义房间可用 `[teams] match_player_limit` 指定总人数上限。
- **AI 兵种与武器禁用**　在配置台的「武器与装备权限」中可禁用普通 AI 步兵兵种，至少保留一个。主、副武器可按兵种分类勾选，也可填型号目录名（如 `RemingtonM10`）或变体资源名，名单上限 **256** 项。若某兵种缺少合规装备，AI 会尝试其他允许的步兵兵种。玩家和载具专用兵种保留原配装。
- **AI 道具禁用**　「禁用 AI 道具」按类别逐项勾选（医疗兵：注射器 / 医疗箱 / 绷带；支援兵：弹药包 / 弹药袋 / 弹药箱 / 迫击炮；侦察兵：信号枪 / 绊索），命中名单的道具不会成为普通 AI 步兵的出生装备；未列出的道具可在「自定义道具 ID」里直接填型号目录名或资源名。玩家与载具专用兵种不受影响。
- **行动模式兵力**　「对局设置 → 行动模式兵力」直接改 `config.txt` 的 `[Operations]`：初始与第 2/3/4 批次票数（`-1` 或 `1–65535`）、进入新区最少补票与撤退击杀返票（`-1` 或 `0–65535`）。`-1` 沿用原版；填了非 `-1` 的项部署时自动落盘。
- **原模组开关与对局模式**　人机数量写 `config.txt` 的 `[Bots] Count`，并额外暴露 20 项原生 `[Bots]` 子开关（配装 / 出生 / 寻路 / 战斗 / 支援 / 手雷 / 载具 / 飞机 / 骑兵 / 迫击炮 / 巨兽 / 刺杀 等）。**对局模式不在 `config.txt` 里**——离线服务端只从游戏目录的 `MapList.txt` 读取，控制台按行只替换模式字段，关卡路径与重复次数保持不变。
- **AI 精英兵直接部署**　启用精英兵资源包后，可在配置台选择哨兵、喷火兵、坦克猎手、战壕奇兵和 Runner。每队默认 1 个名额，冷却 120 秒。专属出生蓝图调用游戏内的装备发放事件，地面精英装备箱留给玩家。
- **CPU 调度**　默认「自动」让 Windows 在可用的性能核和能效核上调度游戏。「强制优选」可在现有范围内选择性能核或大缓存核心。如果启动游戏时已经被限制到部分核心，「全部核心」可在单处理器组内重新申请所有逻辑 CPU。
- **离线规则与性能调优**　「离线对局设置」可将玩家与 AI 士兵受到的伤害调为 50%–200%，默认 100%。同时支持随机人机呼号、支援兵优先弹药箱、X3D / Intel 大小核 CPU 亲和度调度与电源节流关闭。

### 3. 本地 Web 配置台
- 基于 Python 3.10+ 标准库与原生前端实现，**零第三方依赖**，仅监听本机回环地址 `127.0.0.1`。
- 支持补丁模块与 INI 参数可视化调节、预设切换、`.text` 尾区占用预览、自动备份部署、一键回滚、对局日志分析及脱敏诊断日志导出。

---

## 快速开始

### 前置条件
1. 已安装原版 **BF1BOT_3779779 Pre-Alpha v0.3**，游戏根目录存在 `BF1OFFLINE.exe` 与原版 `dinput8.dll`（约 7.5 MB）。
2. 确认原版离线模式可正常运行。

### 方式一：一键安装（推荐）
1. 完全退出游戏（含 `BF1OFFLINE.exe` 及其控制台窗口）。
2. 下载发行压缩包并**完整解压**。当前可前往 [v3.5-r3（旧开发编号）](https://github.com/moom1zzziii-glitch/bf1_bot-Optimize/releases/tag/v3.5-r3) 下载，[v0.3.0-beta.1 公开测试版](https://github.com/moom1zzziii-glitch/bf1_bot-Optimize/releases/tag/v0.3.0-beta.1) 发布后亦可下载。
3. 双击 `一键安装.bat`：脚本会自动定位游戏目录、将原版 `dinput8.dll` 重命名为 `bf1bot.dll`、备份旧文件并校验复制结果（升级时保留已有 INI 配置）。
4. 双击解压目录里的 `启动离线游戏.bat`。它会读取游戏中已部署的设置，开启精英兵时会带上对应的 Frosty 方案。

### 方式二：使用本地 Web 配置台
完整解压 Windows x64 发布包，双击顶层的 `参数控制台.bat` 即可。发布包自带 Python 运行时。若浏览器未自动打开，可复制控制台显示的本机地址。

使用源码时需要 Python 3.10 或更高版本。也可以在仓库根目录运行以下命令。

```powershell
.\gui\launch_gui.bat --port 18765
```


源码启动时若提示 Python 版本过低，可按窗口中显示的解释器路径检查本机环境。

如需部署仓库外部编译好的 `dinput8.dll`，可传入路径：

```powershell
.\gui\launch_gui.bat --proxy-dll "D:\BF1Builds\dinput8.dll"
```

详细用法见 [docs/GUI使用说明.md](docs/GUI使用说明.md)。

#### 分别控制人机与玩家的精英兵部署

在配置台「对局设置 → 精英兵」勾选人机或玩家，再将配置部署到游戏目录。开启玩家选项后，在部署地图底部的职业栏选择「战壕奇兵」等精英职业，下方会显示该职业的整套装备。每队名额、职业名单和冷却仅对人机生效。

首次使用时，从发布包的 `Frosty/Mods` 取用精英兵资源。若包中只有导出工具，双击 `准备精英兵资源.bat`，选择 Frosty Editor 1.0.6.3 和完整游戏目录，即可生成两个资源包。也可在 Frosty Editor 的 Tools 菜单使用 `BF1EliteDeploy.dll` 导出。

在 Frosty Mod Manager 中复制平时使用的方案，保留原模组及顺序，按照下表加入资源并应用。新资源类别 `BF1BOT Elite Resources` 的版本与项目同步；仅对旧 `Gameplay` 或空类别资源包适用人机 **1.1.0 或更高版本**、玩家职业栏 **1.2.0 或更高版本** 的规则。两项同时启用时，两个包须同系列同版本。

| 配置台勾选项 | Frosty 方案名 | 追加的资源包 |
| --- | --- | --- |
| 仅人机 | `BF1Bot-Elite-AI` | `BF1-Bot-Elite-Deploy.fbmod` |
| 仅玩家 | `BF1Bot-Elite-Player` | `BF1-Player-Elite-Menu.fbmod` |
| 人机和玩家 | `BF1Bot-Elite-Both` | 上述两个包 |

从 12.3 优化版升级时，请在 Frosty 中替换旧的 1.0 资源包并重新应用方案。双击发布包的 `启动离线游戏.bat` 或在配置台点击「启动游戏」，均会加载该方案。自定义方案名也可识别。有多个匹配时可使用表中的名称指定要启动的那一份。

人机名额设为 0 或职业全未勾选时，按关闭人机处理。两项都关闭时，配置台直接启动 `BF1OFFLINE.exe`。需要暂时跳过精英兵资源方案时，可在部署页点击「按原方式启动本次游戏」。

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

环境要求：Windows x64 + [MSYS2](https://www.msys2.org/) UCRT64 工具链（`gcc`、`objdump` 与 `windres`，默认位于 `C:\msys64\ucrt64\bin`，可用 `-Gcc` 指定路径）+ [Python 3.10+](https://www.python.org/) + [Git](https://git-scm.com/)（正式构建需要 Git）。

在仓库根目录执行：

```powershell
$outDir = Join-Path (Split-Path -Parent $PWD.Path) 'bf1bot-build'
New-Item -ItemType Directory -Path $outDir -Force | Out-Null
$dll = Join-Path $outDir 'dinput8.dll'
powershell -NoProfile -ExecutionPolicy Bypass -File .\proxy\build.ps1 -Out $dll
```

构建脚本会静态链接生成仅依赖 `KERNEL32.dll` 与 `ucrtbase.dll` 的代理 DLL，并自动通过 `objdump` 校验导入表及 [proxy/dinput8.def](proxy/dinput8.def) 中的 6 个标准导出符号。

两个 Frosty 插件使用 Frosty Editor 1.0.6.3 随附的 SDK。精英兵插件还会读取编辑器自带的 MeshSetPlugin 和 AtlasTexturePlugin，用于解析装备依赖。以下命令分别生成 `BF1ConquestScore.dll` 和 `BF1EliteDeploy.dll`（精英兵插件同时生成 `BF1ElitePrepare.exe`）。

```powershell
.\tools\conquest\build.ps1 -FrostyDirectory 'D:\FrostyEditor' -OutputDirectory $outDir
.\tools\elite_deploy\build.ps1 -FrostyDirectory 'D:\FrostyEditor' -OutputDirectory $outDir
```

---

## 目录结构

```text
bf1_bot-Optimize/
├─ LICENSE                 # MIT 开源许可证
├─ gui/                    # Web 配置台（启动脚本、后端、前端、预设、日志模块）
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
- **致谢**：感谢 **Misaka_Mikoto_01** 开发的原版 **BF1BOT_3779779 Pre-Alpha v0.3** 离线人机模组。

## 许可证

本项目基于 [MIT License](LICENSE) 开源。
