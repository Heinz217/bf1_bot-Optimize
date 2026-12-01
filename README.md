# BF1BOT 人机 AI 行为补丁工程（v3.4 / 107 条热补丁 + 原生自动标记）

> 针对《战地 1》离线人机模组 **BF1BOT_3779779 Pre-Alpha v0.3**（作者 Misaka_Mikoto_01，闭源）的**运行期热补丁**工程。
> 本仓库只包含：补丁定义、补丁注入代理源码、分析脚本与文档。
> **不包含**游戏本体、模组闭源 DLL、内存镜像、IDA 数据库或任何编译产物；使用者需自备正版游戏与模组。

---

## 1. 原理（一分钟版）

模组的 dinput8.dll 是 Themida 加壳的原生 C++（人机 AI 全在里面），加载时会在自身模块内解密出可读的 x64 代码（RVA 0x1000–0x228000）。
本工程用一个**同名代理 DLL** 顶替它：

1. 把原模组 DLL 改名为 bf1bot.dll；
2. 自写 dinput8.dll 在 DllMain 里 LoadLibrary 它（完成脱壳）；
3. 按 bf1bot_patches.txt 在 **模块基址 + RVA** 处做**等长字节写**（不新增节、不改函数长度、不动栈布局）；
4. **v3.3 起额外**：校验模组 3 处 CALL（`bf1bot.dll` RVA `0x0B9C01` / `0x058DAC` / `0x058E43`）的原始字节后，安装 3 条进程内 RX 中继（RIP 间接 JMP，不动 RSP/寄存器），实现友军人机的**原生自动标记**；
5. 起 watchdog 复查 15 秒，检测 107 条热补丁与 3 条标记钩子是否被还原并记入日志（发现还原时仅记录告警，不强改运行中代码）；
6. 导出原始 6 个 dinput8 导出并转发到 System32\dinput8.dll。

因此：**不修改游戏与模组的任何原始文件**，补丁可按模块开关、可整包回退；自动标记通过 `bf1bot_spot.ini` 独立开关。

---

## 2. 当前进度（v3.4）

### 2.1 107 条热补丁（补丁表，v3.4）

| 区块 | 条数 | 作用 |
|---|---:|---|
| v2 基础 | 32 | 手雷频率（8 条：上限 40 m、保留原 14 m 下限防自雷、接触时长 0.8/0.4 s、目标数 >=1、冷却 20 tick）、医疗/弹药主动投放（9 条：血量 <95%、半径 15 m、竖直差 4 m、备弹 <=40、冷却 6 s、去除 heal -40 评分偏置）、载具补位（15 条：去 MarkV/A7V 白名单并排除巨兽/空模型名、座位上限 8、经原生玩家表校验本地人类司机与驾驶位占用、扩展日志） |
| 自动上车 | 10 | 存活人机就近补位、上车流程与占用确认 |
| 削弱迫击炮 | 10 | 迫击炮部署/补弹节流与队伍上限 |
| 飞机反 AA | 6 | 非驾驶席对地面 AA 的索敌与射击倾向 |
| 动态部署 | 10 | 进攻/防守部署点选择与前线距离约束 |
| 定点武器 | 11 | 固定机枪/AA/野战炮的接近与上座 |
| 主动标记 | 0 | 预留（补丁表内不启用，改由 v3.3 代理层实现，见 2.2） |
| 前线推进修复 | 9 | 进攻小队把"已完全归己方"的旧目标当作有效目标（原函数 E4190 一带） |
| 卡死脱困 / 绕障 | 9 | 停滞判定加速、侧移脱困、翻越/绕行 |
| 翻越阈值优化 | 10 | **v3.4 新增**：动态压低探测线（低位移 0.33 s 即探测 0.42 m 高度）、候选高度窗口 0.35/3.05 → **0.28/2.85 m**、成功翻越冷却 27 → **39 tick**、探测重试 12–17 → **8–13 tick**、低位移判定阈值 0.020 m |
| **合计** | **107** | |

### 2.2 v3.3 新增：人机原生自动标记（代理层，独立于补丁表）

- **行为**：友军人机在自身原生视线（LOS）内发现敌人时，调用**服务端原生** ActiveSpot(ServerSpottingTargetComponent*, ServerPlayer*)，
  由游戏自己的 ClientSpottingTargetComponent 渲染出**3D 红标 + 小地图红点**（代理不画图、不改 HUD 设置、不模拟网络消息）。
- **距离上限**：步兵 **175 m**、载具 **425 m**、占用中的防空炮 **500 m**；不扩大原生 80 m 候选门，沿用原生射界与遮挡。
- **节流**：每 bot 6 s、同目标 7.5 s；AA 有独立名额。
- **开关与热配**：bf1bot_spot.ini（除 `enable_auto_spot` 外，新版 `proxy.c` 还支持可选热配距离与冷却上限；使用自定义距离/冷却时需重新编译 `dinput8.dll`）

      [bf1bot]
      enable_auto_spot=1
      ; 以下均为可选覆盖项，省略则沿用 v3.3 默认值：
      ; spot_infantry_range_m=175    ; 30..350
      ; spot_vehicle_range_m=425     ; 50..800
      ; spot_aa_range_m=500          ; 50..1000
      ; spot_bot_cooldown_ms=6000    ; 1000..30000
      ; spot_target_cooldown_ms=7500 ; 1000..30000

  没有该文件、或 `enable_auto_spot` 不为 1 → 自动标记关闭（107 条补丁仍全部生效）。
- **实现**：3 条可选 CALL（模组 `bf1bot.dll` RVA `0x0B9C01` / `0x058DAC` / `0x058E43`）的 EXPECT 任一不符就**不装任何一条**；中继只做 RIP 间接 JMP。

### 2.3 v3.4 新增：低障碍翻越阈值优化（10 条，独立模块开关）

- **问题**：人机推进遇矮墙/沙袋/战壕边缘时，要等卡死计时器累计约 1.8 s 才回退到"绕路"，翻越触发明显犹豫。
- **做法（全部为原地立即数 / disp32 重定向 / 单条跳板，不改共享浮点）**：
  - 常规前进路线（正向输入 >=0.20）上，连续低位移 >=0.33 s 即**动态压低探测线**：以脚下 +0.42 m 的高度探测，命中低障碍就请求原生翻越，不再等卡死计时；
  - 原生候选窗口放宽：下限 0.35 → **0.28 m**，上限 3.05 → **2.85 m**（覆盖战壕边缘/沙袋，同时挡住 3 m 级整面墙）；
  - 成功翻越冷却 27 → **39 tick**，保证动作完整执行、不被卡死侧移抢断；探测重试 12–17 → **8–13 tick**；
  - 低位移采样阈值 0.020 m、复原即清零计时（避免原地抽搐误判）；失败节流、落点黑名单、45 tick 待执行窗口、每 tick 4 次请求预算**全部保留**。
- **尾区占用**：新增代码 0x227E20（112 B）+ 私有常量 0x227E7C（20 B），位于 0x227E1C–0x228000 空档内，不碰 0x227300–0x227E1B。
- **开关**：补丁表末尾 `# [模块] 翻越阈值优化` 分块，10 条数据行整块加 `#` 即可关闭（跳板与常量必须一起开关）。

**验证状态**

| 项目 | 结果 |
|---|---|
| apply_patches.py（107 条） | applied 107, failed 0 |
| IDA 前后 PE 核验 | 10 处原地全指令边界、5 个跳板、93 条尾区指令通过 |
| 宿主进程 watchdog | v3.3/v3.4：ok=107 fail=0，无 REVERTED；启用 INI 后 spot hooks intact=3 total=3 |
| v3.4 翻越模块 | 107/107 EXPECT 全匹配；IDA 复核原版/v3.3/v3.4 三份 PE 的字节、指令、跳转与私有浮点；17 个合成 x64 情形核对探测分支、连续低位移、几何边界与寄存器状态 |
| C 合成测试 | 172 m 可见敌兵标记成功、176 m 拒绝；敌我/死亡/跨图/节流/统计归零均通过 |
| **实机验收** | **v3.3 已通过**（2026-12-01 实测：友军轰炸机视角下，视线内敌兵/载具/占用 AA 同时出现 3D 红标与小地图红点，不按 Q、不用信号弹） |
| 证据文件 | [docs/逆向与验证-v3.3.md](docs/逆向与验证-v3.3.md)、[docs/IDA-staged.txt](docs/IDA-staged.txt)、[docs/IDA-stock.txt](docs/IDA-stock.txt)、[docs/日志-根因-验证.md](docs/日志-根因-验证.md) |

---

## 3. 目录结构

    bf1bot-ai-patch/
    ├─ LICENSE                MIT 开源许可证
    ├─ launch_gui.ps1 / .bat  ★ 一键启动本地 Web GUI 配置台（零第三方依赖）
    ├─ gui/                   可视化配置台（Python 标准库后端 + 纯 HTML/CSS/JS 前端）
    │  ├─ server.py           本机回环 HTTP + JSON API 服务（127.0.0.1:18765）
    │  ├─ engine.py           107 条补丁（11 模块）编译、校验、部署/备份回滚与日志解析引擎
    │  ├─ logging_sys.py      脱敏全链路诊断日志系统（落盘至程序目录 bf1bot_logs/，不入库）
    │  ├─ baseline_v34.json   不可变 v3.4 标准基线快照（保障 107 条逐字节还原）
    │  ├─ presets/            4 套内置战术预设（自定义预设存于 presets/user/，不入库）
    │  └─ static/             暗色战地风前端（index.html / styles.css / app.js）
    ├─ proxy/                 补丁注入代理（C 源码）
    │  ├─ proxy.c             加载 bf1bot.dll + 补丁表 + v3.3 自动标记钩子与 INI 热配 + watchdog + 导出转发
    │  ├─ dinput8.def         导出表（6 个标准 dinput8 导出）
    │  └─ build.ps1           MSYS2 gcc 编译脚本
    ├─ patches/               补丁定义、配置与分析报告
    │  ├─ bf1bot_patches.txt  ★ v3.4 全量 107 条（RVA | EXPECT | BYTES | WHY）
    │  ├─ bf1bot_spot.ini     ★ v3.3 自动标记开关与可选距离/冷却热配
    │  ├─ all.json            同上的 JSON 版本（107 条，供 apply_patches.py 使用）
    │  ├─ v32.s               v3.2 新增代码/跳板的汇编清单
    │  ├─ grenades.md         手雷子系统分析
    │  ├─ support.md          医疗/弹药子系统分析
    │  └─ crew.md             载具补位子系统分析
    ├─ tools/
    │  ├─ apply_patches.py    应用补丁到解密镜像并重建 IDA 可读 PE
    │  ├─ verify_runtime_log.py  解析游戏遥测日志、对比基线、输出验收指标（含 v3.4 翻越响应）
    │  ├─ verify_ida.py       在 IDA 中核验补丁后的指令边界
    │  ├─ verify_spot_ida.py  v3.3：核验 3 处 CALL 与 RX 中继
    │  ├─ build.py            从模块化定义生成 bf1bot_patches.txt
    │  └─ test_paths.py       Unicorn 模拟下的路径/状态自测
    ├─ tests/
    │  ├─ test_gui_backend.py 后端 107 条补丁编译、往返解析、部署回滚与 HTTP API 单元测试
    │  └─ test_logging_sys.py 脱敏日志轮转、追踪号串联、根因归类与隐私红线单元测试
    ├─ dumpwork/              脱壳与内存取证工具（仅 .c 源码）
    │  ├─ host.c              宿主进程：只 LoadLibrary 模组 DLL
    │  ├─ host3.c             测试宿主：加载代理并 dump .text 校验
    │  ├─ test_spot.c         v3.3：自动标记与 INI 配置的合成测试宿主
    │  ├─ probe.c             验证"解密时机/稳定性"
    │  └─ dumpmem.c           外部内存扫描 dumper（枚举模块 + 搜标记串）
    └─ docs/
       ├─ GUI使用说明.md      ★ Web GUI 配置台完整用法与参数表
       ├─ 实施流程.md         从零到可运行补丁的完整方法论复盘
       ├─ 部署说明.md         安装/验收/回退步骤（v3.3）
       ├─ 逆向与验证-v3.3.md  v3.3 逆向证据与验证记录
       ├─ 日志-根因-验证.md   v3.2 现场证据、根因分析、验收数据
       ├─ IDA-original.txt    原始指令边界（IDA 导出）
       ├─ IDA-patched.txt     补丁后指令边界（IDA 导出）
       ├─ IDA-v3.4-baseline.txt / IDA-v3.4-patched.txt / IDA-v3.4-stock.txt  v3.4 翻越模块指令边界
       ├─ host-v3.4.txt       v3.4 宿主验证输出
       ├─ IDA-staged.txt      v3.3 中继/暂存区导出
       ├─ IDA-stock.txt       v3.3 原始 CALL 字节导出
       └─ CHANGELOG.md        版本变更记录

---

## 3.5 可视化配置台（本地 Web GUI，推荐）

不想手动编辑十六进制补丁表或 INI？可直接启动内置的本地 Web GUI（零第三方依赖，仅监听 `127.0.0.1`）：

    # 双击 launch_gui.bat，或在终端执行：
    python gui\server.py

支持 11 个原子模块（107 条补丁）整体开关、武器/装备权限面板（一键禁迫击炮、定点重机枪开关、手雷/支援/载具/脱困/v3.4 翻越阈值优化/自动标记参数实时调优）、4 套内置预设与自定义预设、`.text` 代码洞穴占用可视化、一键安全部署/自动备份回滚、对局遥测验收，以及落盘至 `bf1bot_logs/` 的全链路脱敏诊断日志面板。详见 [docs/GUI使用说明.md](docs/GUI使用说明.md)。

---

## 4. 编译 proxy/dinput8.dll

依赖：Windows x64 + MSYS2（ucrt64 工具链，本地实测 gcc 16.2.0 / x86_64-w64-mingw32）。

在 proxy/ 目录下执行**一行命令**：

    & "C:\msys64\ucrt64\bin\gcc.exe" -O2 -shared -o dinput8.dll proxy.c dinput8.def -static-libgcc -lole32

或直接跑脚本：

    powershell -ExecutionPolicy Bypass -File .\build.ps1

> v3.3 源码按上述命令编译产物为 **52,961 B**（与发布包同尺寸；因编译器/链接器差异不保证逐字节一致）。
> 仓库**不包含** DLL，编译产物已被 .gitignore 忽略。

---

## 5. 安装（v3.4）

### 5.1 从 GitHub Releases 下载安装（推荐）

1. 先按官方流程装好原版 BF1BOT v0.3（进入游戏根目录，原模组自带 7.5 MB 的 dinput8.dll）。
2. 下载 Release 附件 BF1BOT-AI-Patch-v3.4.zip，解压得到 4 个文件：dinput8.dll、bf1bot_patches.txt、bf1bot_spot.ini、安装与回退说明.txt。
3. 把游戏根目录**原版 7.5 MB 的 dinput8.dll 改名**为 bf1bot.dll（这是模组本体，不能删）。
4. 把压缩包里的 dinput8.dll、bf1bot_patches.txt、bf1bot_spot.ini 复制进游戏根目录，直接运行 BF1OFFLINE.exe。
5. 看游戏根目录 bf1bot_patch.log：`patch summary: ok=107 fail=0`、`spot_hooks installed=3`、`spot_engine ready`。

### 5.2 手工部署（自定义编译 / 只换补丁表）

1. 完全退出 BF1OFFLINE。
2. 备份游戏根目录（默认 <BF1_GAME_DIR>）的 dinput8.dll 与 bf1bot_patches.txt。
3. 把**三个文件**复制到游戏根目录：
   - dinput8.dll（本仓库 proxy/ 编译产物，代理）
   - bf1bot_patches.txt（patches/ 下 v3.4 全量 107 条）
   - bf1bot_spot.ini（patches/ 下，默认 enable_auto_spot=1）
   > **从 v3.3 升到 v3.4：若未启用新增的自定义标记距离/冷却项，代理 DLL 未变，只需替换 bf1bot_patches.txt（97 → 107 条）**；全新安装或需自定义自动标记距离/冷却时请使用最新编译的三件套。
4. 原模组 bf1bot.dll、2042LSX.dll、游戏 EXE、导航资源**都不动**。
5. 正常启动（BF1OFFLINE.exe），检查游戏目录 bf1bot_patch.log：
   - proxy attach ... build 3 / v3.3
   - patch summary: ok=107 fail=0、watchdog end: applied=107 failed=0 total=107
   - spot_engine ready、spot_hooks watchdog intact=3 total=3
   - 不应出现 MISMATCH / REVERTED / spot_hooks disabled
6. 关闭自动标记：把 bf1bot_spot.ini 的 enable_auto_spot=1 改成 0（或删除该文件），重启游戏；107 条补丁不受影响。

**回退**：恢复原 `dinput8.dll` 与 `bf1bot_patches.txt`，删除 `bf1bot_spot.ini` 即可完全回到官方模组行为；如需关闭补丁表内某项功能，请按分组注释**整块**加 `#` 或删除（切勿只关闭跳板入口或代码洞穴的一部分，否则会跳入全 0 区域导致崩溃；仅相互独立的单点数值补丁可单行关闭）。

---

## 6. 验收脚本用法

    # 方式 A：环境变量指定日志目录
    set BF1_REPORTS_DIR=<BF1_GAME_DIR>\reports
    python tools\verify_runtime_log.py

    # 方式 B：直接指定某一份日志
    python tools\verify_runtime_log.py <BF1_GAME_DIR>\reports\runtime_12345.log

自动标记的验收看 bf1bot_patch.log（同一 PID）：

    $p='<BF1_GAME_DIR>\bf1bot_patch.log'
    $m=Select-String -LiteralPath $p -Pattern 'pid=(\d+)\].*build 3 / v3\.3' | Select-Object -Last 1
    if($m){ Select-String -LiteralPath $p -Pattern ('pid='+$m.Matches[0].Groups[1].Value+'\].*(spot_hooks|spot_engine|spot_stats)') | ForEach-Object Line }

spot_stats ... total>0 表示服务器组件真的进入/刷新了 Active 状态（不只是调用了函数）；同时看 infantry / vehicle / aa 分项。
注意：HUD 不可见但服务器有计数时，请核对该局原生的 Enable3dSpotting / EnableMinimapSpotting —— 补丁不改这两个设置。

tools/apply_patches.py（开发者用）需要本地自行准备两份**不入库**的文件：

- bin/dinput8_unpacked.bin：用 dumpwork/ 工具自行从内存 dump 的解密镜像；
- bin/dinput8_code.pe：由该镜像重建的 IDA 可读 PE。

    python tools\apply_patches.py patches\all.json --out-prefix v34

---

## 7. 本地路径与隐私说明

- 文档中出现的 <BF1_GAME_DIR>、<WORKDIR>、<REPO_DIR>、<USER> 均为**占位符**，请替换为你自己的实际路径。
- 所有脚本**不再硬编码**本机路径：verify_runtime_log.py 支持 BF1_REPORTS_DIR 或命令行参数；apply_patches.py 支持 BF1BOT_IMAGE / BF1BOT_TEMPLATE_PE / BF1BOT_OUT_DIR 或 --image/--template/--out-dir；build.py / verify_ida.py / verify_spot_ida.py / test_paths.py 均以仓库根目录为基准并支持命令行参数与对应环境变量覆盖。
- 仓库内**不含**任何账号、密钥、Cookie 或 API Key；提交前可用
  git grep -nIE "api[_-]?key|secret|token|password|@qq|C:\\Users" 自查。

---

## 8. 无需运行游戏即可参与的周边任务

1. **补丁表 CI 校验**：把 `tests/test_gui_backend.py` 校验、等长/RVA 重叠检测与 MinGW 编译代理接入 GitHub Actions，自动打包发布产物（zip 不入库，仅 CI artifact）。
2. **多局对比与趋势图增强**：在 `verify_runtime_log.py` 与 GUI 验收页增加多局/跨版本对比、时间序列图与异常告警。
3. **跨平台分析工具**：把 `dumpwork/` 的 Windows API 取证逻辑抽象成 Python（`ReadProcessMemory` → ptrace/lldb 适配）。
4. **文档英文化 / 教程**：把 [docs/实施流程.md](docs/实施流程.md) 与 [docs/GUI使用说明.md](docs/GUI使用说明.md) 翻成英文，或做成图文教程。
5. **武器规则扩展包**：完成闭源模组单兵主/副武器筛选路径逆向后，可按 `patches/extensions/*.json` 格式直接接入 GUI 预留扩展槽位。

---

## 9. 开源许可、合规与免责

- **开源协议**：本仓库原创源码、补丁定义、Web GUI、诊断日志系统、分析脚本与文档采用 **[MIT License](LICENSE)** 开源（仅涵盖本仓库原创内容，不涉及游戏本体或第三方闭源模组的版权）。
- 本工程仅用于**单机/离线**人机模组的行为调优研究，不涉及联机、绕过反作弊或商业内容分发。
- 不提供、不分发游戏本体或模组闭源文件；请自行通过合法途径获取游戏与模组。
- 使用本补丁可能导致存档异常、游戏崩溃或账号风险，请自行评估并先备份。
