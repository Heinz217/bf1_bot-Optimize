# BF1BOT AI Patch — 战地 1 离线人机行为优化（v3.5-r2 / 113 条热补丁）

![version](https://img.shields.io/badge/version-v3.5--r2-blue) ![patches](https://img.shields.io/badge/patches-113-green) ![platform](https://img.shields.io/badge/platform-Windows%20x64-lightgrey)

> **本项目不打包原版 Misaka 模组，仅提供热补丁与开源代理源码。**
> 使用前请自行安装原版 **BF1BOT_3779779 Pre-Alpha v0.3**（作者 Misaka_Mikoto_01）。
> 仓库内**不含**游戏本体、原版约 7.5 MB 的闭源 dinput8.dll、任何 DLL/EXE/ZIP 或 IDA 数据库。

---

## 1. 这是什么

给《战地 1》离线人机模组打的一套**运行期 AI 行为热补丁 + 代理加载器**：

- **113 条热补丁**：只改模组内存里的机器码（等长字节写），不修改任何原始文件；
- v3.5-r2 的代理包含 3 组钩子：原生自动标记 3 处、载具补位 2 处、v3.5 行为 6 处。当前源码另有一组玩家优先钩子，三项功能全开时共 9 处。每组安装前都会核对启用位置的原始字节。
- **可整块开关**：补丁表按模块分块，配置走 ini，随时可回退到原版行为；
- **本地 Web 配置台**：不想手工改文件的话，双击 `launch_gui.bat` 用网页界面调参与部署。

适合：想让人机更像真人（会标记、会补位、会翻墙、投掷更果断）的单机/离线玩家。

---

## 2. 核心优化一览

### 2.1 AI 行为热补丁（113 条，按模块）

| 模块 | 条数 | 效果 |
|---|---:|---|
| v2 基础 | 32 | 手雷（8）：上限 40 m、保留原生 14 m 下限防自雷、接触 0.8/0.4 s、目标 ≥1、冷却 20 tick；医疗/弹药（9）：血量 <95%、半径 15 m、上下层容差 4 m、备弹 ≤40、冷却 6 s、修正 heal/ammo 同帧竞争；载具补位（15）：去 MarkV/A7V 白名单、排除巨兽/空模型名、座位上限 8、识别"你本人是司机"并校验驾驶位 |
| 自动上车 | 10 | 存活人机就近补位、上车流程与占用确认 |
| 削弱迫击炮 | 10 | 迫击炮部署/补弹节流、每队上限 1 门、失败与无弹重试加长 |
| 飞机反 AA | 6 | 非驾驶席（炮手）优先索敌地面防空炮并开火 |
| 动态部署 | 10 | 进攻/防守部署点选择、前线距离约束 |
| 定点武器 | 11 | 固定机枪 / AA / 野战炮的接近与上座 |
| 前线推进修复 | 9 | 修正进攻小队把"已完全归己方"的旧目标当有效目标导致的前线停滞 |
| 卡死脱困 / 绕障 | 9 | 停滞判定加速（1.0→0.65 s）、±90°/±135° 侧移脱困、翻越/绕行 |
| 翻越阈值优化 | 10 | 遇矮墙不再傻蹭 1.8 s：低位移 0.33 s 即压低探测线（0.42 m）、候选高度 0.28–2.85 m、翻越冷却 27→39 tick 防动作被打断 |
| **v3.5 进点投掷节奏** | 4 | 进点时**更早**投掷：2 人以上聚集的接触等待默认 220 ms（原 400）、投掷后冷却默认 55%（原 100%），可用 bf1bot_tweaks.ini 调 |
| **v3.5-r2 弃车冷却** | 2 | 补丁表将无路线进展后的重试冷却从 2700 改为 300 tick（90→10 秒）。当前代理还会读取 `[vehicles] driver_retry_ticks`，随附配置为 600 tick（20 秒） |

> 合计 32+10+10+6+10+11+9+9+10+4+2 = **113 条**（与 patches/bf1bot_patches.txt 逐行一致）。

### 2.2 代理层特性（不计入补丁条数）

| 特性 | 说明 | 开关 |
|---|---|---|
| **人机原生自动标记**（v3.3） | 友军人机在自身视线（LOS）内发现敌人时，调用**服务端原生 ActiveSpot**，由游戏自己渲染 3D 红标 + 小地图红点。上限：步兵 **175 m**、载具 **425 m**、占用中的防空炮 **500 m**；每 bot 6 s、同目标 7.5 s，不刷屏。代理不画图、不改 HUD 设置 | bf1bot_spot.ini 的 enable_auto_spot |
| **载具主动靠近 + 补位**（v3.5） | 人机主动走向缓慢移动的友军载具，补上空余乘客位；2 条 vehicle 钩子 | [vehicles] enable_passenger_approach |
| **司机接管 / 载具脱困 / 前线修复**（v3.5） | 司机位空缺时接管、卡住载具脱困、行动模式前线重推，6 条 v35 钩子 | [vehicles] enable_driver_takeover / enable_vehicle_unstuck、[operations] enable_ops_frontline_fix |

### 2.3 玩家优先功能与钩子（P1 测试版）

这三项功能由带有 P1 支持的 `dinput8.dll` 提供。它们共用一处服务端玩家名册更新钩子，按配置启用所需入口。坦克和飞机部署另用三处入口，换队与退出行动另用五处入口。

| 功能 | 对局行为与实现 |
|---|---|
| 车内换位 | 在游戏前台按默认 **F1** 接管驾驶位，**F2–F8** 选择其他座位。代理核对目标座位上的友军 AI，优先把它移到空乘客位。满车时请求 AI 下车，等座位空出后调用原生换座。其他真人的座位会保留。 |
| 行动模式载具刷新 | 己方坦克或飞机的部署点每次恢复可用，都会开启默认 **5 秒**的玩家优先窗口。代理在 AI 挑选部署点和提交预订时检查窗口，到期后放行。 |
| 满员换队与行动换图 | 人机补员时预留两个席位。原生换队请求受阻时，可与目标队一名待部署 AI 交换阵营。代理记住玩家成功选定的阵营，行动换图后在部署阶段尝试恢复，返回主菜单时清除记忆。 |

---

### 支援兵自动弹药箱

「离线对局设置」中的弹药箱开关对应 `[rules] prefer_ammo_crate=1`。支援兵配装时会先在装备槽 2 和 5 尝试地图允许的 `AmmoCrate`，没有可用弹药箱时沿用原有配装选择。人机仍按补给距离、队友备弹量和冷却条件投放。默认关闭。

### 随机人机名

在配置台的「离线对局设置」打开「随机人机名」，或在 `bf1bot_tweaks.ini` 的 `[rules]` 段设置 `random_bot_names=1`。重启离线游戏后，新建人机会获得呼号。同一名册位置在本次运行中沿用同一呼号，255 个位置各自对应不同名字。默认关闭，使用原版 `BF1Bot_01` 等名称。

配套 `dinput8.dll` 在 BF1BOT v0.3 的人机注册流程中替换显示名格式化调用（RVA `0x149A18`），玩家和人机的内部 ID 仍由原模组生成。下方编译步骤可生成该版本。

## 3. 安装（推荐一键，2 分钟）

### 3.1 前置

1. 已按官方教程装好原版 **BF1BOT v0.3**，游戏目录里能看到 BF1OFFLINE.exe 和原版**约 7.5 MB** 的 dinput8.dll。
2. 进游戏确认原版能正常运行（聊天框输入 !setbot N 能刷出人机）。

### 3.2 一键安装（推荐）

1. 完全退出游戏（包括 BF1OFFLINE.exe 和它带出来的黑色控制台窗口）。
2. 到本仓库 **[Releases](https://github.com/moom1zzziii-glitch/bf1_bot-Optimize/releases)** 下载最新压缩包，**完整解压**到任意文件夹（不要在压缩包预览窗口里直接双击）。
3. 双击 **一键安装.bat**：
   - 自动识别游戏目录（找不到会弹窗让你选 BF1OFFLINE.exe）；
   - 自动把原版 7.5 MB 的 dinput8.dll 安全改名为 bf1bot.dll，并把旧补丁备份到 bf1bot_patch_backup_<时间>；
   - 复制 4 个核心文件并做 SHA-256 校验；
   - 升级时保留你改过的 bf1bot_spot.ini / bf1bot_tweaks.ini。
4. 启动 BF1OFFLINE.exe 即可。

### 3.3 手动安装（高级玩家 / 自定义编译）

1. 退出游戏，进入游戏根目录（示例：<战地1游戏根目录>）。
2. 把原版约 7.5 MB 的 dinput8.dll **改名**为 bf1bot.dll。升级时应保留已有的原版 `bf1bot.dll`。
3. 把 4 个文件复制进游戏根目录：
   - dinput8.dll（补丁包提供的代理）
   - bf1bot_patches.txt（113 条补丁表）
   - bf1bot_spot.ini（自动标记开关）
   - bf1bot_tweaks.ini（投掷节奏 / 载具接近等设置）
4. 启动游戏。

[安装与回退说明](release/安装与回退说明.txt)

---

## 4. 本地 Web 配置台（GUI，推荐先试）

仓库内置一套**零第三方依赖**的本地网页配置台（Python 标准库后端 + 纯 HTML/CSS/JS 前端），只监听本机回环地址，不对外网开放。

需要 Python 3.10 或更高版本。双击仓库根目录的 `launch_gui.bat`，或在终端执行：

    cd <仓库目录>
    python gui\server.py --port 18765

启动后自动打开浏览器（默认 http://127.0.0.1:18765）。

**能做什么**：补丁模块的表单化开关与参数调优（手雷距离/接触反应、支援阈值、载具补位、迫击炮上限、飞机反 AA、前线推进、卡死脱困、翻越阈值、自动标记距离与冷却等）、4 套预设、`.text` 尾区占用可视化、安全部署（自动备份 `<游戏目录>\.bf1bot_gui_backups\<时间>`）与一键回滚、对局日志分析、以及脱敏诊断日志面板。完整说明见 [docs/GUI使用说明.md](docs/GUI使用说明.md)。

若把编译产物放在仓库外，可用 `launch_gui.bat --proxy-dll "D:\BF1Builds\dinput8.dll"` 指定部署来源。配置台会显示所选文件的路径，部署时勾选「同步复制已编译的 dinput8.dll」即可。

当前配置台以 v3.5 的 113 条补丁为基线。选好游戏目录并点击「扫描目录」后，可以预览启用的模块，再将配置部署到游戏目录。

---

## 5. 配置调参

### 5.1 bf1bot_spot.ini — 人机自动标记

| 键 | 默认 | 取值 | 说明 |
|---|---:|---|---|
| [bf1bot] enable_auto_spot | 1 | 0 / 1 | 1 = 开启原生自动标记；0 或删除文件 = 关闭（113 条补丁仍生效） |

### 5.2 bf1bot_tweaks.ini — 玩法节奏 / 载具

| 分节 | 键 | 默认 | 范围 | 说明 |
|---|---|---:|---|---|
| [grenades] | base_cooldown_pct | 55 | 25–200 | 投掷后基础冷却 = 原版 450 tick 的百分比；100 等于 v3.4.2 原节奏，调高更保守 |
| [grenades] | dense_contact_ms | 220 | 100–1500 | 目标 ≥2 人聚集时的最小接触等待（毫秒）；400 为原值 |
| [vehicles] | enable_passenger_approach | 1 | 0 / 1 | 1 = 人机主动靠近慢速友军载具补乘客位；0 = 只保留原生 5 m 登车 |
| [vehicles] | enable_driver_takeover | 1 | 0 / 1 | 1 = 驾驶位空缺时人机接管 |
| [vehicles] | driver_takeover_delay_ms | 1500 | 1500–7000 | 司机位空出多久后接管 |
| [vehicles] | enable_vehicle_unstuck | 1 | 0 / 1 | 1 = 载具卡住时执行脱困 |
| [operations] | enable_ops_frontline_fix | 1 | 0 / 1 | 1 = 行动模式前线推进修复 |

**玩家优先测试版**还支持以下设置。沿用旧 INI 时，缺少的设置项会使用默认值。

| 想调整的行为 | 分节 | 设置项 | 默认值 |
|---|---|---|---|
| 用 F1–F8 接管 AI 的座位 | `[vehicles]` | `enable_player_seat_priority` | `1` |
| 行动载具刷新后为玩家预留多久 | `[operations]` | `vehicle_spawn_grace_ms` | `5000` 毫秒，可填 0–30000，填 0 关闭 |
| 换队预留席位和行动阵营记忆 | `[teams]` | `enable_player_team_priority` | `1` |
| 按多少人的对局预留席位 | `[teams]` | `match_player_limit` | `0` 表示跟随游戏容量，也可填 4–255 |

例如，想按 **64 人局**预留两席，在 `[teams]` 下填 `match_player_limit=64`，并保持 `enable_player_team_priority=1`。64 包括真人和 AI。开 128 人局时可填 `128`。

修改 INI 后重启游戏生效。

### 5.3 关闭补丁表里的某个模块

bf1bot_patches.txt 是纯文本，按 "# ---- 名称 (N) ----" 或 "# [模块] 名称" 分块：

- 关闭整块：把该分块下**所有**以 0x 开头的行行首加 #，重启游戏；
- **切勿只注释跳板入口或代码洞穴的一半**——会跳进全 0 内存直接崩溃；只有相互独立的单点数值行才可单独注释。

---

## 6. 卸载与回退

- **一键卸载**：退出游戏后双击 **一键卸载还原.bat**，它会清理补丁文件并把 bf1bot.dll 改回原版 dinput8.dll。
- **手动回退**：退出游戏，确认原版模组已保存为 `bf1bot.dll` 后，删除代理 dinput8.dll、bf1bot_patches.txt、两个 ini 与 bf1bot_patch.log，再把 bf1bot.dll 改回 dinput8.dll。
- 只想去掉某一项功能：见第 5 节，不用重装。

---

## 7. 常见问题（FAQ）

**Q1：双击游戏没反应 / 闪退。**
先看 bf1bot_patch.log：MISMATCH 说明补丁表与模组版本不匹配；REVERTED 说明补丁被覆盖。确认游戏目录里的 bf1bot.dll 是原版模组改名而来（约 7.5 MB）；缺失时代理会弹中文提示并回退系统 DirectInput，游戏仍能进但没有人机补丁。

**Q2：Windows 安全中心 / 杀毒报毒。**
本补丁是"代理注入 + 内存字节修改"，启发式扫描容易误报。请核对下载来源和安全软件报告的文件名。安装脚本可直接查看。[安装脚本](release/scripts/install.ps1)

**Q3：游戏目录含中文或特殊符号。**
v3.4.2 起代理全面使用宽字符路径，支持中文目录；但《战地 1》本体对中文路径仍可能挑剔，**建议尽量用纯英文路径**（例如 D:\Games\Battlefield 1）。

**Q4：忘了改原版 dinput8.dll 名字。**
一键安装会自动识别"bf1bot.dll 是轻量代理而 dinput8.dll 是原版模组"并自动修正；手动安装请务必先改名，否则代理会覆盖原模组、人机直接失效。

**Q5：日志在哪？**
优先游戏根目录 bf1bot_patch.log；游戏目录只读时自动写到 %TEMP%\BF1BOT-<PID>-patch.log。

**Q6：人机不给我打红标。**
确认 bf1bot_spot.ini 的 enable_auto_spot=1；看日志 spot_stats total=… 是否 >0；再核对该局原生的 Enable3dSpotting / EnableMinimapSpotting（补丁**不改** HUD 设置）。

**Q7：人机不上我的载具。**
确认你与他们在同一队、载具还有空位、且不是战争巨兽。距离过远或你高速行驶时，人机不会追。

**Q8：GUI 里显示 107 条，是什么原因？**
旧版配置台使用 v3.4 的 107 条基线。需要 v3.5-r2 的投掷节奏与弃车冷却调整时，请使用随当前项目提供的配置台，它的完整基线是 113 条。

---

## 8. 仓库结构

    bf1bot-ai-patch/
    ├─ LICENSE                MIT 开源许可证
    ├─ launch_gui.bat / .ps1  ★ 一键启动本地 Web 配置台
    ├─ gui/                   本地 Web 配置台（server.py / engine.py / logging_sys.py / static / presets）
    ├─ proxy/                 代理加载器（C + 汇编）
    │  ├─ proxy.c             加载 bf1bot.dll、打补丁、安装代理钩子、watchdog、导出转发
    │  ├─ repair.S            v3.5 和玩家优先钩子的汇编跳板
    │  ├─ player_priority.inc  玩家换座、部署窗口、换队与阵营记忆
    │  ├─ dinput8.def         6 个标准 dinput8 导出
    │  └─ build.ps1           MSYS2 UCRT64 编译 + 导入/导出校验
    ├─ patches/               补丁与配置
    │  ├─ bf1bot_patches.txt  ★ 113 条（RVA | EXPECT | BYTES | WHY）
    │  ├─ bf1bot_spot.ini     自动标记开关
    │  ├─ bf1bot_tweaks.ini   投掷节奏 / 载具设置
    │  ├─ all.json            补丁表 JSON（给脚本用）
    │  └─ *.md                各子系统逆向分析
    ├─ release/               发布包内容与一键脚本
    │  ├─ 一键安装.bat / 一键卸载还原.bat
    │  ├─ scripts/install.ps1 / uninstall.ps1
    │  └─ 安装与回退说明.txt
    ├─ tools/                 校验与打包脚本（Python）
    ├─ dumpwork/              脱壳与内存取证工具
    ├─ docs/                  变更记录、逆向证据、部署说明
    └─ .github/               Issue 模板

---

## 9. 自行编译代理 DLL

编译环境为 Windows x64 和 MSYS2 UCRT64 的 GCC、GNU Binutils。`build.ps1` 默认使用 `C:\msys64\ucrt64\bin\gcc.exe` 和同目录下的 `objdump.exe`。如果工具链装在其他位置，可用 `-Gcc` 指定编译器路径。[MSYS2](https://www.msys2.org/)

在仓库根目录打开 PowerShell。以下命令把 DLL 输出到仓库旁的 `bf1bot-build` 文件夹。

```powershell
$outDir = Join-Path (Split-Path -Parent $PWD.Path) 'bf1bot-build'
New-Item -ItemType Directory -Path $outDir -Force | Out-Null
$dll = Join-Path $outDir 'dinput8.dll'
powershell -NoProfile -ExecutionPolicy Bypass -File .\proxy\build.ps1 -Out $dll
```

脚本用 `-O2 -shared -static -static-libgcc -mcrtdll=ucrtbase` 编译 `proxy.c`、`repair.S` 和 `dinput8.def`。`objdump` 会检查生成的 DLL 是否只导入 `KERNEL32.dll` 与 `ucrtbase.dll`，以及 6 个导出函数的名称和序号是否与定义文件一致。自行编译的 `dinput8.dll` 可按 3.3 节手动安装。[构建脚本](proxy/build.ps1) · [导出定义](proxy/dinput8.def)

---

## 10. 隐私与安全

- 仓库只含源码 / 配置 / 文档：无 DLL、EXE、ZIP、镜像、日志，无账号、邮箱、密钥或本机绝对路径（文档统一用 <战地1游戏根目录> 之类占位符）。
- 补丁表每条都有 EXPECT 原始字节，版本不符时会拒绝写入而不是盲目修改。
- 代理启动时会校验 bf1bot.dll 与各组已启用钩子的原始字节。启动后的 watchdog 会检查补丁是否被覆盖，并将异常记入日志。

---

## 11. 致谢与免责

- 原版模组：**BF1BOT_3779779 Pre-Alpha v0.3** by **Misaka_Mikoto_01**（本项目不含其任何文件）。
- 本项目仅用于单机/离线人机行为研究，不涉及联机、反作弊绕过或商业分发。
- 使用前请备份存档；因使用本补丁导致的存档异常、崩溃或账号风险由使用者自行承担。
