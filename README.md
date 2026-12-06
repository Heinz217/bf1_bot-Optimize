# BF1BOT AI Patch

《战地 1》离线人机模组（**BF1BOT_3779779 Pre-Alpha v0.3**）的运行期 AI 行为热补丁、开源 `dinput8.dll` 代理加载器与本地 Web 参数控制台。

[![源码渠道 Public Beta](https://img.shields.io/badge/Channel-Public_Beta-orange)](VERSION)
![Platform](https://img.shields.io/badge/platform-Windows%20x64-lightgrey)
![License](https://img.shields.io/badge/license-MIT-yellow)
![AI-Assisted](https://img.shields.io/badge/developed%20with-AI%20assistance-purple)

> **重要说明**
> - 当前源码 `VERSION` 为 `0.5.2-beta.1` 公开测试版。0.x 阶段功能与配置仍可能调整，升级前请先做好备份。
> - **不含游戏本体与闭源模组**：本仓库与发行包**不包含**《战地 1》任何游戏文件、原版闭源模组（`BF1BOT_3779779 Pre-Alpha v0.3`，作者 `Misaka_Mikoto_01`）或预编译二进制。
> - **AI 辅助编写声明**：本项目由维护者负责需求规划、架构决策与实机验证，代码实现、逆向整理、自动化脚本及文档均在 **AI 辅助下编写与迭代**。

---

## 核心特性

### 1. 运行期热补丁（基线 113 条 / 默认 116 条 / 全选 119 条）
进程启动时按模块将等长机器码写入内存，不修改磁盘上的原版模组文件；每条补丁均强制核验 `EXPECT` 原始字节，版本不符时自动拒绝写入。

| 模块 / 规则包 | 条数 | 默认 | 说明 |
| :--- | ---: | :---: | :--- |
| 基础行为（v2） | 32 | 开启 | 手雷距离/接触/冷却、医疗与弹药补给阈值、载具补位扩容与玩家驾驶位识别 |
| 自动上车 & 弃车冷却 | 12 | 开启 | 就近补位与上座流程；缩短无路线进展后的司机重试冷却 |
| 削弱迫击炮 | 10 | 开启 | 迫击炮部署与补弹节流，限制每队上限 |
| 飞机反 AA | 6 | 开启 | 飞机炮手优先索敌并压制地面防空炮 |
| 动态部署 & 定点武器 | 21 | 开启 | 进攻/防守部署点距离约束；固定机枪 / AA / 野战炮接近与上座 |
| 前线推进 & 脱困翻越 | 28 | 开启 | 修复旧目标导致的进攻停滞；优化卡死侧移脱困与矮墙翻越判定 |
| 进点投掷节奏（v3.5） | 4 | 开启 | 可调聚集目标接触等待与投掷后冷却倍率 |
| 附加规则：`corridor_roof_guard` | 3 | 开启 | 走廊目标高度差 > 3 m 时释放不可达屋顶目标、交回原生导航 |
| 附加规则：`vehicle_goal_hysteresis` | 3 | 关闭 | 载具目标防抖尝试方向（苏瓦松等图载具目标抖动**尚未确认解决**，默认关闭） |

### 2. 代理层扩展（`dinput8.dll`）
- **原生自动标记与战斗感官**：友军人机在视线（LOS）内触发服务端原生 `ActiveSpot`（无自绘 HUD，带距离、冷却与全局频控）；支持近距霰弹枪首枪反应窗（`shotgun_reaction_ms`，推荐 `400 ms`）与手雷烟雾视线遮挡（`smoke_sight`）。
- **补给与防空火力调优**：玩家受伤或低弹药时，附近医疗/弹药兵在 2 倍半径（默认 `30 m`）内优先靠近投包；定点防空炮对空持续开火时每 32 tick 错峰停火 `fixed_aa_pause_ticks`（`0–31`，**默认 `24`**，`0` 为原版节奏）。
- **载具驾驶、脱困与攻城炮**：远程寻路失败时沿校验通过的短路段与可通行侧路推进；脱困依据车体位移与角速度判定，等待寻路/新路线后乘员与司机各有最多 8 秒弃车宽限；支持步兵靠近慢速载具补位、空缺驾驶位接管，以及凡尔登 **BL 9.2 攻城炮**（`enable_bl9_howitzer=1`）。
- **玩家优先与满员换队**：在载具内按 `F1–F8` 请求切到指定的友方人机座位，步行时靠近一门可达且可唯一确认的友方人机固定武器后按住游戏绑定的“进入/离开载具”（默认 `E`）请求炮手让位，已有真人座位不受影响。行动模式坦克/飞机刷新后默认预留 `5 s` 玩家优先窗口；默认允许满编对局（64 人局 `1 玩家 + 63 AI`），玩家加入或切边到满员阵营时按需腾出 1 个 AI 席位并记忆行动阵营（自定义人数可配 `match_player_limit`）。
- **中文装备目录与对局规则**：内置 `gui/data/class_equipment.json`（**150 条主/副武器变体 + 38 种道具与手雷**），支持禁用普通 AI 兵种、主/副武器（上限 256 项）与道具（上限 64 项）；支持士兵伤害倍率（`50%–200%`）、随机人机呼号、支援兵优先弹药箱、行动模式兵力（`config.txt [Operations]`）、21 项原生 `[Bots]` 子开关及 `MapList.txt` 模式写入。
- **性能与 CPU 调度**：默认 `prefer_vcache_or_pcores=auto` 在非对称 L3 或大小核处理器上通过 Windows CPU Sets 优选大缓存簇/性能核，不改硬亲和性；同构 CPU 保持原核心选择。可关闭 1 ms 计时请求或切换 `force` 硬绑核。步兵寻路分摊、日志采样和 EcoQoS 设置见[配置台说明](docs/GUI使用说明.md)。
- **开局设置**：从六种场景选一套，用服规卡单独禁止绊雷、迫击炮、防空炮或飞机，也可开纯步兵局。配置台可调人机瞄准误差、导入自定义呼号，并分别设置本地玩家输出、承伤与人机互伤。
- **可选实验功能（默认关闭）**：支持 AI / 玩家精英兵、行动模式防守方增援、凡尔登行动末区出生点修正与征服胜利分数导出，详见 [docs/实验功能说明.md](docs/实验功能说明.md) 与下文「可选 Frosty 资源方案」。

### 3. 本地 Web 参数控制台
- 基于 Python 3.10+ 标准库与原生前端实现，**零第三方依赖**，仅监听本机回环地址 `127.0.0.1`；Windows x64 发布包内置嵌入式 Python 运行时（`3.14.10`），解压即用。
- 默认以独立桌面窗口启动（Edge / Chrome `--app`，1380×880），提供全局关键词搜索、页内折叠跳转条、原版模组 ZIP 导入与首次纯净备份、自动备份部署、一键回滚、对局遥测日志分析及脱敏诊断日志导出。

---

## 快速开始

### 前置条件
1. 安装《战地 1》离线模式并确认根目录包含 `BF1OFFLINE.exe`。
2. 准备原版 **BF1BOT_3779779 Pre-Alpha v0.3**（约 7.5 MB 的原版 `dinput8.dll`）：可预先按原版教程装好，也可在 `0.4.0-beta.1` 及之后的新包中通过控制台「部署与备份 → 原版离线模组导入」直接导入原版 ZIP（自动改名为 `bf1bot.dll` 并在首次写入前创建纯净备份 `bf1bot_vanilla_backup\`）。

### 方式一：一键安装与启动（推荐）

| 渠道 | 发布页 | Windows x64 安装包 |
| --- | --- | --- |
| 默认稳定版（GitHub Latest） | [v0.4.1](https://github.com/moom1zzziii-glitch/bf1_bot-Optimize/releases/tag/v0.4.1) | `BF1BOT-AI-Patch-v0.4.1-win-x64.zip` |
| 可选公测版（Pre-release） | [v0.5.1-beta.1](https://github.com/moom1zzziii-glitch/bf1_bot-Optimize/releases/tag/v0.5.1-beta.1) | `BF1BOT-AI-Patch-v0.5.1-beta.1-win-x64.zip` |

1. 完全退出游戏（含 `BF1OFFLINE.exe` 及控制台窗口）。
2. 从上表选择一个渠道，下载完整 ZIP 和同页的 `SHA256SUMS.txt`，核对整包 SHA-256 后完整解压到本地文件夹。请勿直接从压缩包预览窗口启动。
3. 双击 `一键安装.bat`：自动定位游戏目录、将原版 `dinput8.dll` 安全改名为 `bf1bot.dll`、备份旧配置、复制核心文件并执行 SHA-256 复核（升级时保留自定义补丁表与 INI）。
4. 双击解压目录中的 `启动离线游戏.bat`，使用配置台保存的方案启动游戏。

已在 Frosty 应用第三方方案时，可在配置台「启动选项」选择自动发现的 `ModData` 方案；`启动离线游戏.bat` 会沿用所选方案。

遇到故障时，如包内含有 `一键打包日志.bat`，可双击它在本地收集并脱敏现有日志，即使游戏从未成功启动也能正常打包。完成后按结果提示的位置找到生成的 ZIP，连同故障发生时间手动发给维护者即可。

### 更新与历史版本迁移
> 从旧版迁移时，`v0.4.0` 和规范版 `v0.4.0-beta.1`（包内含 `一键检查更新.bat` 和 `一键更新-本地包.bat`）均支持在线更新和本地包更新。稳定渠道只选稳定版，beta 渠道也可选版本更高的稳定版。规范版 `v0.4.0-alpha.9` 至 `v0.4.0-alpha.14` 支持在线更新，`v0.4.0-alpha.15` 和 `v0.4.0-alpha.16` 另支持本地包更新。`v0.3.0-beta.1` 或使用历史 3.x/12.x 旧编号的用户，推荐手动下载规范完整 ZIP 与同页 `SHA256SUMS.txt`，核对后完成首次迁移，之后即可一键更新。

- 已安装 v0.4.1 的用户默认留在稳定渠道。如需自愿试用 v0.5.1-beta.1，请按[切换步骤](docs/版本管理与发行.md#稳定渠道试用测试版)选择 `beta`。
- **在线检查更新（新包）**：双击 `一键检查更新.bat`。优先直连 GitHub，失败时可按 `scripts/update_mirrors.txt` 的 `[api]` / `[download]` 回退至 HTTPS 镜像；镜像仅用于发现或传输，安装前强制核对官方 GitHub API 哈希或官方 `SHA256SUMS.txt`。支持 `-NoMirror`（仅直连）与 `-CheckOnly`（仅检查）。
- **更新成功后的入口**：更新器把校验通过的新包解压到旧补丁包旁边；该位置不可写时改存到 `%LOCALAPPDATA%\BF1BOT-AI-Patch\packages\`，并保留原有预设与启动方案。安装成功后按提示使用新版「参数控制台.bat」「启动离线游戏.bat」「一键检查更新.bat」。
- **本地包离线更新（新包）**：将官方完整 ZIP 与同页 `SHA256SUMS.txt` 放入同一目录，双击 `一键更新-本地包.bat`（或直接将 ZIP 拖到脚本上），校验通过后自动备份并安装。
- **没有 VPN / 无法直连 GitHub**：使用镜像直链下载完整包，下载后按文档核对 SHA-256，详见 [docs/镜像下载与校验.md](docs/镜像下载与校验.md)。

### 方式二：使用参数控制台（GUI）
- **发行包用户**：双击解压目录顶层的 `参数控制台.bat`（内置运行时，无需安装 Python）。
- **源码用户**（需 Python 3.10+）：在仓库根目录执行：

```powershell
.\gui\launch_gui.bat --port 18765
# 如需部署仓库外自行编译的 dinput8.dll：
.\gui\launch_gui.bat --proxy-dll "D:\BF1Builds\dinput8.dll"
```

详细功能说明见 [docs/GUI使用说明.md](docs/GUI使用说明.md)。

### 方式三：手动安装与一键回退
- **手动安装**：退出游戏 → 将原版约 7.5 MB 的 `dinput8.dll` 改名为 `bf1bot.dll` → 复制 `files\` 下 `dinput8.dll`、`bf1bot_patches.txt`、`bf1bot_spot.ini`、`bf1bot_tweaks.ini` 至游戏根目录 → 运行 `启动离线游戏.bat` 或 `BF1OFFLINE.exe`。
- **一键回退**：退出游戏后双击 `一键卸载还原.bat`，自动恢复原版 `dinput8.dll` 并清理补丁文件与版本标记。完整细节见 [release/安装与回退说明.txt](release/安装与回退说明.txt)。

---

## 可选 Frosty 资源方案（实验性，默认关闭）

以下扩展均依赖 **Frosty Editor 1.0.6.3** 与 Frosty Mod Manager，发行包不保证附带现成 `.fbmod` 文件，且资源导出成功不等于全图实机已彻底稳定：

- **精英兵资源导出**：双击发行包 `准备精英兵资源.bat`（或在 Frosty Editor 使用 `BF1EliteDeploy.dll`），导出 AI 包（`BF1-Bot-Elite-Deploy.fbmod`）与玩家包（`BF1-Player-Elite-Menu.fbmod`，类别 `BF1BOT Elite Resources`，版本号与发行 SemVer 一致）。历史同名 `Gameplay 1.0` 无法可靠校验时，请用新版导出器重新生成并在 Frosty 中替换后重新应用。
- **征服胜利分数**：将 `BF1ConquestScore.dll` 放入 Frosty Editor 1.0.6.3 的 `Plugins` 目录，在配置台「对局设置 → 征服胜利条件」保存基础目标分（`1–100000`），再于空白工程执行 **Tools → Export BF1 conquest score...** 导出 `.fbmod` 并启用。

在 Frosty Mod Manager 复制现有方案并按需追加资源包后应用生成 `ModData`，控制台/启动器会自动匹配兼容方案：

| 场景 | 推荐 Frosty 方案名 | 追加的资源包 | 注意事项 |
| :--- | :--- | :--- | :--- |
| 仅人机（常规） | `BF1Bot-Elite-AI` | `BF1-Bot-Elite-Deploy.fbmod` | 常规人机精英配置 |
| 仅玩家 | `BF1Bot-Elite-Player` | `BF1-Player-Elite-Menu.fbmod` | 出生职业栏可选战壕奇兵等 |
| 人机 + 玩家 | `BF1Bot-Elite-Both` | 上述两个配套包 | 两包须同系列、同版本 |
| 仅人机（PostSpawn） | `BF1Bot-Elite-AI-PostSpawn` | `BF1-Bot-Elite-Deploy.fbmod` | 仅接受合规已应用方案，**严禁混入玩家包** |
| PostSpawn + 凡尔登 | `BF1Bot-Elite-AI-PostSpawn-Frontline` | 上述 AI 包 + `BF1-Verdun-Frontline.fbmod` | 同上，**严禁混入玩家包** |
| 仅凡尔登末区出生点 | `BF1Bot-Frontline` | `BF1-Verdun-Frontline.fbmod` | 仅调整凡尔登末区 4 个备用出生点 |

详细架构、回退与排障见 [docs/实验功能说明.md](docs/实验功能说明.md)。

---

## 配置说明

所有配置文件均含详细注释，修改后**重启游戏**生效：

| 配置文件 | 作用 |
| :--- | :--- |
| [patches/bf1bot_spot.ini](patches/bf1bot_spot.ini) | 原生自动标记总开关、步兵/载具/AA 探测距离、冷却与全局频控 |
| [patches/bf1bot_tweaks.ini](patches/bf1bot_tweaks.ini) | 投掷节奏、载具/脱困/攻城炮、防空炮停火强度、CPU 调度与日志采样、行动模式与增援、玩家优先与换队、兵种/武器/道具禁用、开火/烟雾、伤害倍率、精英兵与迫击炮开关 |
| [patches/bf1bot_patches.txt](patches/bf1bot_patches.txt) | 113 条基础热补丁表（按模块分块）。手动关闭某模块须注释该块**全部** `0x` 行，切勿只注释跳板入口或代码洞穴的一半 |
| `patches/extensions/*.json` | 可选附加规则包，在配置台「武器与装备权限」勾选后随部署合并进补丁表 |

---

## 代理技术与钩子概览

- **导出与依赖**：`dinput8.dll` 仅转发 [proxy/dinput8.def](proxy/dinput8.def) 中的 6 个标准 DirectInput8 导出，采用静态链接，运行期仅依赖 Windows 原生 `KERNEL32.dll` 与 `ucrtbase.dll`（无需额外运行库）；全面支持宽字符路径，游戏目录只读时自动回退日志至 `%TEMP%\BF1BOT-<PID>-patch.log`。
- **字节安全与巡检**：加载 `bf1bot.dll` 后，每条热补丁与每组钩子安装前均强制核对 `EXPECT` 原始字节（任一不符则拒绝写入该组）；后台 `watchdog` 持续核验补丁与钩子完整性并将状态写入 `bf1bot_patch.log`。
- **钩子分组一览**（`proxy/proxy.c` + `proxy/repair.S`）：

| 钩子组（日志标识） | 处数 | 启用条件 / 职责 |
| :--- | ---: | :--- |
| `spot_hooks` | 3 | `enable_auto_spot=1`：视线检测与服务端原生 `ActiveSpot` 调用 |
| `vehicle_hooks` | 2 | `enable_passenger_approach=1`：步兵主动靠近慢速友军载具补位 |
| `v35_hooks` | 17 | 默认启用：司机接管、载具脱困、短程/侧路推进、弃车宽限与行动前线修复 |
| `p1_hooks` | 最多 12 | 按 `enable_player_seat_priority` / `vehicle_spawn_grace_ms` / `enable_player_team_priority` 启用 |
| `bl9_howitzer` | 3 | `enable_bl9_howitzer=1`：凡尔登 BL 9.2 攻城炮识别、射界与原生炮控输入 |
| `player_supply` | 2 | 默认启用：低血量/低弹药玩家优先补给 |
| `fixed_aa` | 1 | `fixed_aa_pause_ticks > 0`：定点防空炮对空错峰停火 |
| `infantry_path_budget` | 1 | `spread_infantry_path_work=1`：同帧多步兵寻路时间片分摊 |
| `bot_loadout` | 最多 5 | 按兵种/武器/道具禁用及 AI 精英兵开关启用 |
| `combat_sight` | 最多 4 | 按 `shotgun_reaction_ms` 与 `smoke_sight` 启用 |
| `defender_relief` / `soldier_damage` / `ammo_crate` / `player_elite_menu` / `bot_names` | 1–2 / 组 | 按对应 INI 开关按需安装，未启用时不写入目标指令 |

- **验证生效**：启动游戏进入对局后检查 `bf1bot_patch.log`，正常应包含 `patch summary: ok=116 fail=0 skipped=0`（自定义表按实际条数）、`spot_hooks installed=3`、`vehicle_hooks installed=2`、`v35_hooks installed=17` 及 `spot_engine ready native_active=0x153DC00`。

---

## 从源码编译

环境要求：Windows x64 + [MSYS2](https://www.msys2.org/) UCRT64 工具链（`gcc`、`objdump`、`windres`，默认位于 `C:\msys64\ucrt64\bin`，可用 `-Gcc` 指定）+ [Python 3.10+](https://www.python.org/) + [Git](https://git-scm.com/)。建议将所有产物输出到仓库外目录：

```powershell
$outDir = Join-Path (Split-Path -Parent $PWD.Path) 'bf1bot-build'
New-Item -ItemType Directory -Path $outDir -Force | Out-Null

# 1. 编译代理 DLL（自动校验仅导入 KERNEL32.dll / ucrtbase.dll 及 6 个导出）
$dll = Join-Path $outDir 'dinput8.dll'
powershell -NoProfile -ExecutionPolicy Bypass -File .\proxy\build.ps1 -Out $dll

# 2. 可选：编译两个 Frosty 插件（需 Frosty Editor 1.0.6.3 SDK 与 64 位 .NET Framework 编译器）
.\tools\conquest\build.ps1 -FrostyDirectory 'D:\FrostyEditor' -OutputDirectory $outDir
.\tools\elite_deploy\build.ps1 -FrostyDirectory 'D:\FrostyEditor' -OutputDirectory $outDir
```

正式版本打包与发行流程请严格按 [docs/版本管理与发行.md](docs/版本管理与发行.md) 执行。

---

## 目录结构与文档导航

```text
bf1_bot-Optimize/
├─ VERSION                 # 唯一项目发行版本号（裸单行 SemVer）
├─ LICENSE                 # MIT 开源许可证
├─ AGENTS.md               # AI 代理协作指引
├─ CONTRIBUTING.md         # 贡献指南与标准 Release 信息模板
├─ gui/                    # 本地 Web 参数控制台与中文装备目录（data/）
├─ proxy/                  # 代理加载器源码（C / 汇编 / 构建脚本 / 原生测试）
├─ patches/                # 113 条基础补丁、默认 INI、附加规则包（extensions/）
├─ release/                # 一键安装、卸载、更新、启动脚本与随包说明
├─ tools/                  # 正式打包器、回归测试、日志分析与 Frosty 插件源码
├─ tests/                  # Python 自动化单元测试
├─ dumpwork/               # 内存取证与分析脚本
└─ docs/                   # 专题指南、发行手册、变更记录与历史归档
```

### 用户文档
- [本地配置台使用说明](docs/GUI使用说明.md)
- [实验功能说明（精英兵 / 防守方增援）](docs/实验功能说明.md)
- [随包安装与回退说明](release/安装与回退说明.txt) · [新手三步走](release/新手请先看.txt)
- [变更记录（CHANGELOG）](docs/CHANGELOG.md)

### 协作者与发行文档
- [参与贡献与标准 Release 格式](CONTRIBUTING.md)
- [版本管理与手动发行手册](docs/版本管理与发行.md)
- [AI 代理指引](AGENTS.md)

### 专题研究与历史归档
- [人机卡住与重新部署方案](docs/人机卡住与重新部署-方案.md)
- [历史发布标签索引（release/12.4 旁线对照）](docs/发布约定.md)
- [逆向与验证记录（v3.3）](docs/逆向与验证-v3.3.md) · [部署说明（v3.4 历史归档）](docs/部署说明.md)

> **版本编号说明**：原主线旧开发编号止于 `v3.5-r3`，之后切换为 SemVer 2.0.0 Public Beta（`v0.3.0-beta.1` 起），完整保留全部功能而非回退；平行旁线 `release/12.4` 使用旧编号（`v12.4.0–7`、`v3.5-r4–11`、`v3.6.0–15`）的 Release 已归档并从公开发布列表中移除，其中原 `v3.6.0–15` 对应规范 `v0.4.0-alpha.1` 至 `v0.4.0-alpha.16`，详见 [docs/版本管理与发行.md](docs/版本管理与发行.md) 与 [docs/发布约定.md](docs/发布约定.md)。

---

## 常见问题

- **启动闪退或补丁未生效**：查看游戏目录 `bf1bot_patch.log`（只读目录回退至 `%TEMP%\BF1BOT-<PID>-patch.log`）。`MISMATCH` 表示模组版本不匹配，`REVERTED` 表示补丁被覆盖；同时确认 `bf1bot.dll` 为原版约 7.5 MB 的模组文件。
- **提示缺少 `files\dinput8.dll` 或安全软件拦截**：先用同页 `SHA256SUMS.txt` 核对压缩包完整性，确认完整解压到新目录并检查杀毒软件隔离记录，勿直接停用系统防护。
- **无法直连 GitHub 更新**：浏览器打开官方发布页同时下载完整 ZIP 与同页 `SHA256SUMS.txt` 放到同一目录，再使用「本地包离线更新」方式安装。
- **中文路径兼容性**：代理已全面支持宽字符路径，但《战地 1》本体对中文或特殊符号路径仍可能异常，建议优先使用纯英文目录。
- **人机不自动标记**：确认 `bf1bot_spot.ini` 中 `enable_auto_spot=1`，查看日志中 `spot_stats` 是否增长，并核对当前对局原生 `Enable3dSpotting` / `EnableMinimapSpotting` 设置。

---

## 安全与免责声明

- **离线限定与免责**：本项目仅面向《战地 1》离线人机模式（`BF1OFFLINE.exe`）研究与单机体验，不支持也不应用于任何官方联机对局或商业分发；使用前请备份配置与存档，相关风险由使用者自行承担。
- **AI 辅助与质量边界**：本项目大量借助 AI 辅助编程与文档整理，关键改动均结合单元测试与实机日志复核，但处于 Public Beta 阶段**不承诺无缺陷**，欢迎按 [CONTRIBUTING.md](CONTRIBUTING.md) 反馈问题。

---

## 致谢

> [!NOTE]
> 本项目的实现离不开上游离线模组作者、开源社区项目与每一位实机测试玩家的支持，在此向以下项目与贡献者致以诚挚感谢：

- **Misaka_Mikoto_01** — 原版 **`BF1BOT_3779779 Pre-Alpha v0.3`** 离线人机模组作者，为本项目提供了全部离线人机运行基础（本仓库与发行包不含其闭源二进制）。

- **[Faolanation](https://github.com/Faolanation)** — 提供了离线重生时间参数换算与实测记录。

- **[siilm/battlefield-director](https://github.com/siilm/battlefield-director)**（`MIT`）— 提供了人机近距开火反应窗与手雷烟雾视线遮挡的原生观测思路，以及部分装备数据参考。

- **[bili-22/BF1.ServerAdminTools](https://github.com/bili-22/BF1.ServerAdminTools)** — 提供了《战地 1》完整中文武器与装备目录的数据来源参考（`Features/Data/WeaponData.cs`）。

- **[Battlefield 1 Wiki](https://battlefield1-archive.fandom.com/wiki/Weapons)** — 提供了全兵种及 DLC 武器资料的核对参考。

- **Frosty Toolsuite（Frosty Editor 1.0.6.3 / Frosty Mod Manager）** — 提供了模组编辑 SDK 与加载框架，支撑征服胜分、精英兵与地图出生点等可选资源插件。

- **所有社区贡献者与测试玩家** — 感谢每一位参与逆向分析、代码协作、实机日志回传、问题排查与体验反馈的朋友。

---

## 许可证

本项目基于 [MIT License](LICENSE) 开源。
