# BF1BOT AI Patch

《战地 1》离线人机模组（**BF1BOT_3779779 Pre-Alpha v0.3** / MSK 原版）的开源运行期 AI 行为热补丁、`dinput8.dll` 代理加载器与本地中文参数控制台。

[![Release](https://img.shields.io/badge/release-v0.5.21-blue)](https://github.com/moom1zzziii-glitch/bf1_bot-Optimize/releases/tag/v0.5.21)
[![Maintenance](https://img.shields.io/badge/maintenance-%E7%BC%93%E6%85%A2%E7%BB%B4%E6%8A%A4-orange)](#维护状态与说明)
[![Platform](https://img.shields.io/badge/platform-Windows%20x64-lightgrey)](https://github.com/moom1zzziii-glitch/bf1_bot-Optimize/releases/tag/v0.5.21)
[![License](https://img.shields.io/badge/license-MIT-green)](LICENSE)
[![AI-Assisted](https://img.shields.io/badge/developed%20with-AI%20assistance-purple)](#维护状态与说明)

**[下载 v0.5.21 正式版（Windows x64）](https://github.com/moom1zzziii-glitch/bf1_bot-Optimize/releases/download/v0.5.21/BF1BOT-AI-Patch-v0.5.21-win-x64.zip)** · [发布页与校验文件](https://github.com/moom1zzziii-glitch/bf1_bot-Optimize/releases/tag/v0.5.21) · [镜像下载与校验](docs/镜像下载与校验.md) · [文档目录](docs/README.md) · [反馈问题](https://github.com/moom1zzziii-glitch/bf1_bot-Optimize/issues/new?template=bug_report.md)

---

## 维护状态与说明

> [!IMPORTANT]
> - **缓慢维护状态**：本项目的主要开发工作已经完成，现已进入**缓慢维护状态（非必须不更新）**。当前正式版为 **[v0.5.21](https://github.com/moom1zzziii-glitch/bf1_bot-Optimize/releases/tag/v0.5.21)**（沿用 `v0.5.2-beta.1` 的玩法基线，不包含 `0.5.3` 测试改动），后续不再主动规划新功能，仅在必要时酌情修复关键问题。
> - **AI 辅助编写声明**：本项目为 **AI 辅助编写**——由维护者负责需求规划、架构决策与实机测试，核心代码实现、逆向整理、构建与测试脚本及项目文档均在 AI 辅助下编写与迭代。
> - **前置与使用边界**：本仓库与发行包**不包含**《战地 1》游戏本体或原版闭源 MSK 模组（`BF1BOT_3779779 Pre-Alpha v0.3`），且仅面向单机 / 离线人机模式研究与游玩，**不适用于任何官方联机对局**。

---

## 核心特性

| 维度 | 相对原版 MSK 的主要优化 |
| :--- | :--- |
| **步兵进攻与感官** | 放弃部分不可达的上层/屋顶目标，卡住时自动侧移或提前翻越矮墙；优化进点扔雷时机，支持调节近距离霰弹枪首枪反应窗与手雷烟雾视线遮挡。 |
| **队友支援与标记** | 玩家缺血或低弹药时，附近医疗兵与支援兵会优先靠近投包；友军人机在自身视线内发现敌人可触发服务端原生 `ActiveSpot`（3D 与小地图红标，不改 HUD）。 |
| **载具与定点武器** | 步兵主动给慢速友军载具补位并接替空缺驾驶位，载具反复受阻时尝试侧路绕行；玩家可在车内按 `F1–F8` 请求换座、步行靠近友方固定炮位按住交互键（默认 `E`）请求让位；支持迫击炮上限/精度、定点武器频率、防空炮停火强度、按 22 类载具控制 AI 占用比例及凡尔登 BL 9.2 攻城炮。 |
| **自定义对局与控制台** | 内置零依赖本地中文参数控制台（发行包自带嵌入式 Python 运行时，无需预装 Python）：提供 6 套开局场景预设、中文装备目录（150 武器变体 + 38 道具/手雷）禁用、阵营武器池、四兵种权重、瞄准误差、玩家/AI 独立伤害倍率、自定义呼号、重生时间调节、行动模式兵力、满编换边腾位及第三方 Frosty `ModData` 方案自动发现。 |
| **性能与排障工具** | 通过 Windows CPU Sets 软优选大缓存簇 / 性能核（不强改硬亲和性），支持步兵寻路时间片分摊与运动日志采样；随包提供 `一键打包日志.bat`，可本地脱敏并一键归档对局与安装日志。 |

默认配置开箱即玩；需要自定义玩法时双击发行包中的 **`参数控制台.bat`**，调整后点击「一键部署」并重启游戏即可生效。详见 [配置台使用说明](docs/GUI使用说明.md)。

---

## 快速开始

### 前置条件
1. 已安装《战地 1》及原版 MSK 离线模组（`BF1BOT_3779779 Pre-Alpha v0.3`）。
2. 先使用原版进一张地图确认可正常选点部署，然后完全退出游戏（含黑色控制台窗口）。
3. 普通玩法**无需**另行安装 Python 或 Frosty。

### 安装与启动（3 步）
1. 下载 **[BF1BOT-AI-Patch-v0.5.21-win-x64.zip](https://github.com/moom1zzziii-glitch/bf1_bot-Optimize/releases/download/v0.5.21/BF1BOT-AI-Patch-v0.5.21-win-x64.zip)**，右键选择「全部解压」（注意：GitHub 自动生成的 `Source code` 是源码，不是安装包）。下载慢或无法直连请见 [镜像下载与校验](docs/镜像下载与校验.md)。
2. 在解压目录中双击 **`一键安装.bat`**。若提示手动选择目录，请指向原版启动器 `BF1OFFLINE.exe` 所在的游戏根目录；脚本会自动将原版约 7.5 MB 的 `dinput8.dll` 安全改名为 `bf1bot.dll` 并备份旧配置。
3. 看到「安装成功」后，双击 **`启动离线游戏.bat`** 游玩（之后直接双击它启动，无需重复安装）。

### 升级、迁移与回退
- **曾安装过 `0.5.3` 测试包**：先退出游戏；如需保留自定义参数，先备份游戏目录下的 `bf1bot_tweaks.ini` 与 `bf1bot_spot.ini`，再用**旧包**的 `一键卸载还原.bat` 还原至原版后重新安装 `v0.5.21`（切勿拷回旧 DLL 或补丁表）。
- **从带更新器的 `0.4.x` / `0.5.x` 公开版升级**：双击包内 `一键检查更新.bat`；早期 `3.x` / `12.x` 用户请手动下载完整包覆盖安装。
- **卸载还原**：退出游戏后运行本包的 **`一键卸载还原.bat`**，自动恢复原版 `dinput8.dll` 并清理补丁文件。
- **问题记录**：遇到异常请记下地图、模式与大致时间，运行 **`一键打包日志.bat`** 并前往 [Issue 模板](https://github.com/moom1zzziii-glitch/bf1_bot-Optimize/issues/new?template=bug_report.md) 留档。完整步骤见 [安装与回退说明](release/安装与回退说明.txt)。

---

## 已知限制与实验功能

- **精英兵非随包开箱可用**：人机精英兵与玩家精英职业栏均属实验实现，需借助 Frosty Editor 1.0.6.3 另行导出并应用配套资源；仅装原版 MSK 时无法仅靠勾选启用。行动模式守军增援已通过模拟校验，实战效果仍待验证。详见 [实验功能说明](docs/实验功能说明.md)。
- **地图导航局限**：补丁仅优化目标选择与脱困策略，未重做原版地图导航网格，部分碉堡、狭窄走廊及复杂载具路线仍可能出现偶发卡路。
- **法乌克斯要塞征服已知故障**：测试环境中原版 MSK 与回退基线均曾复现部署前卡载入，以及 10/10 后重开闪退；本补丁未修复这两个上游问题。

---

## 技术概览与从源码编译

### 运行机制与代理钩子
- **无损内存热补丁**：代理加载器 `dinput8.dll` 仅转发 [proxy/dinput8.def](proxy/dinput8.def) 的 6 个标准导出，静态链接仅依赖 Windows 原生 `KERNEL32.dll` 与 `ucrtbase.dll`（无需额外运行库）。加载原版 `bf1bot.dll` 时，逐条校验 `EXPECT` 原始字节后执行等长内存写入，不改动磁盘原模组文件，并由后台 `watchdog` 持续巡检完整性。
- **补丁与扩展口径**：基础热补丁 `v3.5` 基线共 **113 条**（[`patches/bf1bot_patches.txt`](patches/bf1bot_patches.txt)），新安装默认启用走廊屋顶修正（+3 条）共 **116 条**，另可选载具防抖规则（+3 条，全选 **119 条**）。
- **主要代理钩子组**（[`proxy/proxy.c`](proxy/proxy.c) + [`proxy/repair.S`](proxy/repair.S)）：
  - `spot_hooks`（3 处，原生自动标记）、`vehicle_hooks`（2 处，载具靠近补位）、`v35_hooks`（17 处，司机接管 / 脱困 / 侧路推进 / 弃车宽限 / 行动前线修复）、`p1_hooks`（按开关最多 12 处，玩家换座 / 刷新保护 / 满员换队）、`bl9_howitzer`（3 处，凡尔登攻城炮）、`player_supply`（2 处，玩家优先补给），以及按 INI 开关按需挂载的 `fixed_aa`、`infantry_path_budget`、`bot_loadout`、`combat_sight`、`defender_relief`、`soldier_damage`、`ammo_crate`、`player_elite_menu`、`bot_names`。
  - 完整规则清单、INI 配置项、Frosty 方案映射与日志核验方式见 [docs/技术参考.md](docs/技术参考.md)。

### 从源码编译（Windows x64）
环境要求：[MSYS2](https://www.msys2.org/) UCRT64 工具链（`gcc`、`objdump`、`windres`）、[Python 3.10+](https://www.python.org/) 与 [Git](https://git-scm.com/)。建议将编译产物输出至仓库外部目录：

```powershell
# 1. 编译代理 DLL（自动校验仅导入 KERNEL32.dll / ucrtbase.dll 及 6 个标准导出）
.\proxy\build.ps1 -Out (Join-Path $env:TEMP 'bf1bot-dinput8.dll')

# 2. 运行 Python 自动化单元测试与发行元数据预检
py -3 -m unittest discover -s tests -q
py -3 tools/pack_release.py --check
```

如需编译可选 Frosty 插件（`BF1ConquestScore.dll`、`BF1EliteDeploy.dll`）或执行正式打包，请参阅 [CONTRIBUTING.md](CONTRIBUTING.md) 与 [docs/版本管理与发行.md](docs/版本管理与发行.md)。

---

## 仓库结构与文档导航

```text
bf1_bot-Optimize/
├─ VERSION                 # 唯一项目发行版本号（裸单行 SemVer）
├─ LICENSE                 # MIT 开源许可证
├─ AGENTS.md               # AI 代理协作规范
├─ CONTRIBUTING.md         # 贡献指南、开发验证与标准 Release 模板
├─ proxy/                  # 代理加载器源码（C / 汇编 / 构建脚本 / 原生测试）
├─ patches/                # 113 条基础热补丁、默认 INI 与附加规则包（extensions/）
├─ gui/                    # 本地中文 Web 配置台、6 套预设与中文装备目录（data/）
├─ release/                # 一键安装、卸载、更新、日志打包与启动脚本及随包说明
├─ tools/                  # 正式打包器、回归测试、日志分析与 Frosty 插件源码
├─ tests/                  # Python 自动化测试套件
└─ docs/                   # 完整文档索引、技术参考、变更记录与历史研究归档
```

- **玩家文档**：[文档总目录](docs/README.md) · [新手请先看](release/新手请先看.txt) · [安装与回退说明](release/安装与回退说明.txt) · [配置台使用说明](docs/GUI使用说明.md) · [实验功能说明](docs/实验功能说明.md) · [镜像下载与校验](docs/镜像下载与校验.md)
- **技术与协作**：[技术参考（规则/钩子/配置）](docs/技术参考.md) · [参与贡献与 Release 格式](CONTRIBUTING.md) · [版本管理与手动发行](docs/版本管理与发行.md) · [变更记录（CHANGELOG）](docs/CHANGELOG.md)

---

## 安全与免责声明

- **离线限定**：本项目仅用于《战地 1》单机 / 离线人机行为研究与体验，不支持、也不应尝试用于任何官方联机服务器或商业用途；使用前请自行备份存档与配置文件，因使用本项目产生的任何风险均由使用者自行承担。
- **质量边界**：本项目由 AI 辅助开发并在有限环境下进行过实机与自动化测试，当前已进入缓慢维护状态，**不承诺零缺陷或持续适配所有地图与环境**。

---

## 致谢（Acknowledgements）

> [!NOTE]
> 本项目的完成离不开上游离线模组作者、开源社区前辈以及每一位参与测试与反馈的玩家朋友。在此向以下个人、项目与社区致以诚挚感谢：

- **Misaka_Mikoto_01** — 原版 **`BF1BOT_3779779 Pre-Alpha v0.3`（MSK）** 离线人机模组作者。提供了全部离线对局与人机运行基础，本补丁的所有优化均建立在其工作之上（本仓库与发行包不含任何闭源原模组文件）。

- **[siilm](https://github.com/siilm)**（**[Battlefield-Director v0.1.0](https://github.com/siilm/battlefield-director/releases/tag/v0.1.0)** 作者，`MIT`）— **特别致谢**。人机发现目标后的首枪反应延迟机制、手雷烟雾对人机视线的遮挡设计，以及参数控制台的交互优化思路均借鉴自其项目；项目中的装备资料亦为本补丁提供了重要参考。

- **[Faolanation](https://github.com/Faolanation)** — 提供了重生时间相关机制的实机测试与验证数据。

- **[bili-22/BF1.ServerAdminTools](https://github.com/bili-22/BF1.ServerAdminTools)** — 提供了《战地 1》中文武器与装备目录的数据来源参考（`Features/Data/WeaponData.cs`）。

- **[Battlefield 1 Wiki](https://battlefield1-archive.fandom.com/wiki/Weapons)** — 提供了全兵种及 DLC 武器资料的核对参考。

- **Frosty Toolsuite（Frosty Editor 1.0.6.3 / Frosty Mod Manager）** — 提供了模组 SDK 与加载生态，支撑征服胜分、精英兵与地图出生点等可选资源扩展。

- **所有社区贡献者与测试玩家** — 感谢每一位参与逆向分析、代码协作、提交地图/复现步骤与回传实机日志的朋友。

---

## 许可证

本项目源码基于 [MIT License](LICENSE) 开源。本仓库与发行包不包含《战地 1》游戏本体或闭源 MSK 模组，亦不授予分发上述第三方资源的权利。
