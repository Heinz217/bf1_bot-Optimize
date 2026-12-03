# 变更记录（CHANGELOG）

> 补丁条数以 bf1bot_patches.txt 中实际条目为准；分组统计见文件内注释。

## [Unreleased]

### 新增

- 暂无。

### 修复

- 暂无。

### 优化

- 暂无。

### 变更

- 暂无。

### 兼容性

- 暂无。

## [0.3.0-beta.1] — 2026-12-03（Public Beta 构建）

> 本版本是 SemVer 2.0.0 规范下的首个 **Public Beta** 基线，对应标签 `v0.3.0-beta.1`，版本号以根目录 [`VERSION`](../VERSION)（无 `v` 前缀）为准。本次在规范版本与构建元数据之外，还纳入配装身份判定与换边失败后名册撤回两项 AI 修复，均仍待真实对局验证。

### 版本管理体系重置

- 启用 SemVer 2.0.0 版本体系，确立根目录 [`VERSION`](../VERSION) 为唯一发行版本源（无 `v` 前缀），与带 `v` 前缀的 Git Tag 明确对应。
- 版本号从历史内部开发编号（`v3.5` 系列）重置为 `0.3.0-beta.1` 仅用于规范发行与渠道管理，**并非功能回退**，完整保留此前 `v3.5` 补丁基线（113 条补丁）的全部开发成果。
- 明确区分独立概念：项目发行版本（SemVer 2.0.0）、历史补丁基线（`v3.5`）、上游模组版本（`BF1BOT_3779779 Pre-Alpha v0.3`）、补丁条数（`113` 条）与配置格式版本（`1`），详见 [版本管理与发行](版本管理与发行.md)。

### 新增

- 发行产物内置 `manifest.json`，记录 `version`、`git_commit`、`revision`、`dirty`、`channel` 等构建元数据，提升版本核对与问题排查可追溯性。
- 本地 Web 配置台页头与诊断导出展示当前发行 tag 及构建标识，便于用户确认实际运行版本。
- 规范 Windows 版本资源：文件版本（FileVersion）采用四段数字 `M.m.p.0`（本基线为 `0.3.0.0`），产品版本（ProductVersion）保留完整发行版本字符串。
- 同步更新配套文档与反馈模板为 Public Beta 口径，说明用 `VERSION` 与 `manifest.json` 查询版本和提交，并用 `SHA256SUMS.txt` 校验整包。

### 修复

- 修复 AI 配装中的身份判定逻辑，将类选择钩子中的 `plan_is_bot` 由原先依赖 `local_identity` 改为仅通过受保护的 `ReadProcessMemory` 读取对象偏移 `player+0x38` 处的 AI 身份号并校验前缀 `0x42463144`，以防范读取异常或身份误判引发偶发退出。仅当受保护读取成功且匹配该 AI 前缀时才判定为 AI，玩家身份不具备该前缀因此玩家配装不受影响，遇到未知身份或读取失败时亦保守按非 AI 处理而不会误改配装。该改动合并于上一次公开版本 `v3.5-r3` 之后，目前尚未在公开实机环境中完成验证。

- **修正：换边失败后的名册撤回**　`finish_team_request()` 原先把两次 `assign_team_bot()` 的返回值丢弃，随后立刻把请求清零：一旦 setter 拒绝（bot 状态已变、索引漂移、服务器正在 tick），目标队会**永久多出一个 AI**，模块的逐 bot 队伍表 `p1_mod+0xbb23f0` 与实际背离，而且没有任何日志。日志里的 `p1_team admission=released … physical_remove=0` 正是这条撤回路径；`runtime_44108` 在换边被拒 6 秒后无 EOR 直接卸图，`runtime_23672` 同样失败却继续打了 49 秒，符合「偶发、不必然」的表现。
  现改为**逐项验收 + 独立重试单**：未被接受时不清零，由名册 tick 重试；原生命册路径停摆（`0x7ee01e`）时由每秒一次的诊断 tick 继续驱动；越过 4×`TEAM_TIMEOUT_MS` 后放弃，并用 `sync_bot_index()` 把逐 bot 队伍表同步成实际队伍；换图/离开时清空重试单。新增日志 `rollback_done`/`rollback_deferred`/`rollback_abandoned`/`rollback_busy`。
  合成测试覆盖两种情形：setter 拒绝一次后由后续 tick 恢复；setter 持续拒绝时到期放弃并同步队伍表。**反向验证**：把撤回改回旧写法（丢弃返回值），第一个用例断言失败，确认测试有效。
  **实机验证（2026-12-03 22:00）**：`runtime_37668` 中凡尔登行动正常进入 `round_phase=0`，连续换边三十余次全部 `p1_team admission=accepted`（每次 `physical_remove=1`，两队人数稳定在 31/32 互换），打满 192 秒，全程未再退回主界面。

- 修复并完善 Frosty 资源识别逻辑，提升对 Frosty 相关资源的识别准确度。
- 统一 README、部署说明、发行说明与问题反馈模板中的版本标识表述，消除旧开发编号残留与多处手写版本值不一致的问题。

### 已知问题

- **开启精英兵会被踢出对局**：`[elite_kits] enabled` 或 `player_enabled` 打开后，进入行动模式会在过场动画阶段被踢回主界面。日志特征为 `sparta_battle_started` 之后 1.7–2.5 秒卸图、整局没有 `native_round_phase`、代理侧 `bot_loadout installed=4 mask=12`。关闭两项后同一张地图（凡尔登行动）可正常开局并打满整局。属未验收功能，发布包默认 `enabled=0`/`player_enabled=0`，请保持关闭。

- 换边、集中出生与精英部署仍需在《战地 1》完整客户端中完成实机验证。
- 本版本处于 Public Beta 阶段，功能与配置兼容性仍可能随后续迭代变化。

### 升级说明

- 当前标签对应的 GitHub 发行页为 [v0.3.0-beta.1](https://github.com/moom1zzziii-glitch/bf1_bot-Optimize/releases/tag/v0.3.0-beta.1)，获取压缩包后可通过配套 `SHA256SUMS.txt` 校验附件完整性。上一公开版本对应的 GitHub 发行页为 [v3.5-r3](https://github.com/moom1zzziii-glitch/bf1_bot-Optimize/releases/tag/v3.5-r3)。
- 配置格式版本保持为 `1`，从旧 `3.x`（如 `v3.5-r3`）升级至新基线时可保留既有自定义 INI 配置；为稳妥起见，升级前仍建议先备份原有文件与配置。
- 完整解压后可通过发行包根目录的 `VERSION`、`manifest.json` 或本地 Web 配置台页头确认当前发行版本与构建标识。

## 历史版本（Legacy）

## v3.5-r3 — 2026-12-03（补丁表不变，113 条）

- **新增：控制台调行动模式兵力**　「对局设置 → 行动模式兵力」读写原模组 `config.txt` 的 `[Operations]`。据运行期解密镜像反汇编确认：键为 `InitialTickets`/`Battalion2..4Tickets`/`SectorMinimumTickets`/`RetreatKillTickets`，读取函数以 `-1` 为默认，只接受 `-1` 或 `1–65535`（后两项为 `-1` 或 `0–65535`），其余值回落 `-1`。控制台取值域与之一致。
- **实测确认**　设 `InitialTickets=800`、`Battalion2Tickets=500` 后启动游戏，模组日志 `reports\runtime_<pid>.log` 输出 `offline_operations_tickets initial=800 battalion2=500 battalion3=-1 …`。
- **修正：人机数量与对局模式的写入位置**　控制台原先写 `config.txt` 根级的 `bots=`/`mode=`，模组并不读取（日志实测：根级 `bots=63 mode=Breakthrough0` 时模组读到 `bots=0 mode=Conquest0`）。现改为：
  - 人机数量写 `[Bots] Count`（旧文件里的根级 `bots=` 只作为迁移提示读取）；
  - `[Bots]` 子开关由 5 项补齐为模组实际分发的 **20 项**（`Loadout`/`Spawn`/`Simulate`/`Navigate`/`Combat`/`Support`/`Grenades`/`Vehicles`/`VehicleDeploy`/`VehicleDrive`/`Aircraft`/`AircraftCombat`/`Cavalry`/`WaterTransport`/`Mortars`/`Behemoths`/`RandomClassRanks`/`GeometryProbe`/`VehicleProbe`/`BayonetCharge`）；
  - 对局模式改为写游戏目录的 `MapList.txt`（模组内不存在 `[Match]` 段；`MapList` 只出现在 `BF1OFFLINE.exe` 中），部署时逐行只替换模式字段并纳入备份/回滚。
- **AI 道具禁用改为逐项勾选**　按需求把「禁止 AI 携带其它道具」的总开关改为**逐项名单** `[rules] banned_gadgets`（最多 64 项），匹配规则与 `banned_weapons` 相同（型号目录名或变体资源名），但只作用于槽位 ≥2 的候选，与主/副武器名单互不影响。
  - 代理侧：两份名单共用 `path_in_list()`；`plan_is_bot` 仍由类选择钩子按 `local_identity` 判定，玩家配装不受影响。
  - 控制台清单只收录**已从模组二进制核实**的名字：`Syringe`/`MedicBag`/`Bandages`/`AmmoBag`/`AmmoPouch`/`AmmoCrate`/`Mortar`/`FlareGun`/`TripWire`（依据槽位 2 分类串 `Syringe,AmmoBag,AmmoPouch,AmmoCrate,FlareGun`、槽位 5 分类串 `Bandages,MedicBag,AmmoCrate,TripWire`，以及迫击炮完整路径 `Gameplay/Gadgets/Support/Mortar/U_Mortar_HE`）；其余道具用「自定义道具 ID」填写。
- **兼容性**　`gui/logging_sys.py` 不再使用 3.11 才有的 `datetime.UTC`，改用 `datetime.timezone.utc`（输出格式不变），已在 **Python 3.10.11** 实测启动；`gui/server.py` 增加版本闸，低于 3.10 时打印一行中文提示后退出。
- **验证**　`python -m unittest discover -s tests` 53/53 通过；代理侧 12 个合成测试全通过。

## v3.5-r2 — 2026-12-01（113 条；新增「进点投掷节奏」4 条 +「弃车冷却」2 条）

- **补丁构成**：107 条（v3.4）→ **113 条** = 107 + 4 条「v3.5 进点投掷节奏」+ 2 条「v3.5-r2 弃车冷却」。
- **进点投掷节奏（4 条，可在 bf1bot_tweaks.ini 调）**：
  - 2 人以上聚集时的接触等待改为可配置（0x227E90 跳板 + 0x227EB0 常量 + 0x11D2DD 场景分支），默认 220 ms（原 400 ms）；
  - 投掷后基础冷却改按百分比缩放（0x11D6B3 add rax,450 → 按 base_cooldown_pct 计算），默认 55%（原 100%）；
  - 保留原生每 bot 抖动、弹量/视线/两次弹道检查与失败节流。
- **弃车冷却（2 条）**：司机无路线进展的失败路线 2700 → 300 tick（0x966F0）、对应日志口径 90 → 10 s（0x96733）；运输投送与成功路线不动。
- **代理层 v3.5 行为（不计入补丁条数）**：
  - 载具主动靠近补位：2 条 vehicle 钩子（enable_passenger_approach，默认 1）；
  - 司机接管 / 载具脱困 / 行动前线修复：6 条 v35 钩子（enable_driver_takeover、driver_takeover_delay_ms=2500、enable_vehicle_unstuck、enable_ops_frontline_fix）；
  - 每 30 秒输出 v35_stats（takeover / seat_promote / veh_unstuck / ops_spawn_override / ops_repush）。
- **新增配置**：patches/bf1bot_tweaks.ini（[grenades] base_cooldown_pct=55、dense_contact_ms=220；[vehicles] 4 项；[operations] 1 项），无文件时全部按默认生效。
- **新增发布脚本**：release/一键安装.bat、一键卸载还原.bat、scripts/install.ps1、scripts/uninstall.ps1（自动识别游戏目录、备份旧补丁、SHA-256 校验、保留用户 ini）。
- **验证**：宿主加载 patch summary ok=113 fail=0；watchdog 无 REVERTED；spot 3/3、vehicle 2/2、v35 6/6；IDA 复核 113 条 EXPECT 与 3 组钩子原指令。

## v3.4.2 — 2026-12-01（代理加载器跨机器兼容性修复，补丁表不变）

- **依赖收敛**：代理改为静态链接，仅依赖 Windows 原生 KERNEL32.dll 与 ucrtbase.dll，不再需要 MSYS2 或任何运行库；build.ps1 用 objdump 强制校验导入表与 6 个导出。
- **路径与目录**：全面改用宽字符路径，支持中文安装目录、任意快捷方式工作目录启动。
- **日志回退**：游戏目录只读时，自动把补丁日志写到 %TEMP%\BF1BOT-<PID>-patch.log。
- **安全回退**：缺失 bf1bot.dll 或误放"套娃"时，安全回退系统 DirectInput 并弹出清晰中文提示，不会让游戏直接打不开。
- **发布流程**：新增一键安装/卸载脚本（见 v3.5），安装时对代理与补丁表做 SHA-256 校验、旧补丁自动备份到 bf1bot_patch_backup_<时间>。

## v3.4 — 2026-12-01（107 条；新增「翻越阈值优化」10 条 + 本地 Web GUI 配置台）

- **低障碍翻越阈值优化（10 条）**：
  - **问题**：人机推进遇矮墙/沙袋/战壕边缘时，需等卡死计时器累计约 1.8 s 才回退绕路，翻越触发犹豫。
  - **改动**（全部原地立即数 / disp32 重定向 / 单条跳板，不改共享浮点）：
    - 低位移判定：采样阈值 0.020 m，复原即清零（0xF4D0C / 0xF4D2E / 0xF4D35）；
    - 动态压低探测线：常规前进路线连续低位移 >=0.33 s 时，以脚下 +0.42 m 探测并请求原生翻越（0xF5A49 → 跳板 0x227E20）；
    - 原生候选高度：下限 0.35 → 0.28 m（0x14777E），上限 3.05 → 2.85 m（0x14778B）；
    - 成功翻越冷却 27 → 39 tick（0xF5165）；探测重试 12–17 → 8–13 tick（0xF5AFD）；
    - 私有常量 5 个写入 0x227E7C；新增代码 112 B 写 0x227E20，均在 0x227E1C–0x228000 空档，不碰 0x227300–0x227E1B。
  - **保留**：失败节流、落点黑名单、45 tick 待执行窗口、每 tick 4 次原生请求预算、0x1230CC/0x1336EA 原生调用点、0x1501A6 → 0x143250 引擎入口。
  - **验证**：107 条 EXPECT 全匹配；IDA MCP 复核原版/v3.3/v3.4 三份 PE 的字节、指令、跳转与私有浮点；宿主 PID 43396：107/107 OK、watchdog 无还原、Spot 3/3；17 个合成 x64 情形通过。真实基线（v3.3，runtime_1148.log）：候选 510、原生接受 409、跨越成功 381/396、侧移 15；卡死日志→翻越接受均值 1.704 s（33 对），候选→接受中位 31 ms。
  - **开关**：补丁表末尾 `# [模块] 翻越阈值优化` 分块，10 条数据行整块注释即可关闭（跳板与常量必须一起开关）。
- **本地 Web GUI 配置台、`bf1bot_spot.ini` 热配与脱敏日志系统**（`gui/`、`launch_gui.ps1`、`launch_gui.bat`、[docs/GUI使用说明.md](GUI使用说明.md)、[LICENSE](../LICENSE)）：
  - 零第三方依赖，仅绑定 `127.0.0.1:18765`；升级至 **v3.4（107 条 / 11 个原子模块）**，同步 `patches/all.json` 与不可变快照 `gui/baseline_v34.json`（默认尾区 2,255 B 已用 / 1,237 B 空闲），新增 `vault_optimization`（7 项可调参数 + 高度上下限交叉校验 + 兼容读取旧版 97 条补丁表）与 v3.4 翻越响应延迟遥测 KPI；
  - 新增 `gui/logging_sys.py` 全链路脱敏诊断日志系统：自动落盘至程序目录 `bf1bot_logs/`（`bf1bot_gui.log` + `bf1bot_gui_events.jsonl`，5 MiB × 5 轮转，已加入 `.gitignore`），提供 `session_id`/`request_id` 追踪、根因分类、前端异常上报、界面筛选与一键脱敏报告导出，严控不收集用户隐私信息；
  - 扩展 `proxy/proxy.c` 与 `patches/bf1bot_spot.ini`，支持可选热配自动标记距离与冷却上限并补齐 `dumpwork/test_spot.c` 单测；
  - 新增项目根路径 **MIT 开源许可证**（[LICENSE](../LICENSE)）；
  - 全量单元测试 `python -m unittest discover -s tests -v` **35/35 全部通过**（含 v3.4 107 条逐字节复现、隐私红线、映射盘符/UNC 路径与并发轮转验证）。

## v3.3 — 2026-12-01（97 条补丁表不变 + 代理层新增原生自动标记）

- **新增特性**：友军人机在自身视线内自动触发**服务端原生 ActiveSpot**，由游戏原生组件渲染 3D 红标与小地图红点；
  距离上限：步兵 175 m、载具 425 m、占用中防空炮 500 m；每 bot 6 s、同目标 7.5 s；AA 独立名额。
- **新增配置**：patches/bf1bot_spot.ini（[bf1bot] enable_auto_spot=1）。无该文件或值不为 1 时自动标记关闭，97 条补丁照常生效。
- **代理实现**：v3.3 先在 3 处模组 CALL（`bf1bot.dll` RVA `0x0B9C01` / `0x058DAC` / `0x058E43`）核验完整 EXPECT，任一不符则不安装任何一条；
  安装 3 条独立 RX 中继（RIP 间接 JMP，不动 RSP/寄存器、不占用模组 .text 尾区），并纳入 watchdog（intact=3）。
- **新增文件**：tools/verify_spot_ida.py、dumpwork/test_spot.c、docs/逆向与验证-v3.3.md、docs/IDA-staged.txt、docs/IDA-stock.txt。
- **验证**：MSYS2 UCRT64 gcc 16.2.0 编译通过（52,961 B）；apply_patches 97/0；IDA 3 处 CALL 与 relay 逐项反汇编通过；
  普通宿主 97/97、启用 INI 的测试宿主 spot hooks intact=3；C 合成测试 172 m 成功 / 176 m 拒绝；
  **实机验收通过（2026-12-01）：友军轰炸机视角下同时出现 3D 红标与小地图红点**。

## v3.2 — 2026-12-01（97 条）

- 新增「前线推进修复」9 条：修正进攻小队把**已完全归己方**的旧目标当作有效目标、导致前线停滞的问题（原函数 E4190 一带，新增判定块 + 日志串 + 只读参数区）。
- 新增「卡死脱困 / 绕障」9 条：停滞采样 1.0→0.65 s、进展 0.35→0.25 m、累计触发 3.0→1.8 s；连续原地失败 >=2 次后按 ±90°/±135°/原生角度做 1.8 m 侧移，保留射线/地形/可达性校验与共享路径避让。
- 代码区布局：新增代码/日志串 0x227BF0–0x227DB4，脱困指令 0x227DB5–0x227DE2，只读参数 0x227DF0–0x227E1B，合计 543 B；严格避开 v2/v3/v3.1 与浮点常量池保留区。
- 验证：apply_patches.py 97/0；IDA 前后 PE 10 处全指令边界核验通过；宿主进程 watchdog 97/97 无 REVERTED；**实机验收待做**。

## v3.1 — 2026-12-01（79 条）

- 在 v3 基础上补充「定点武器」1 条，合计 79 条；实机 14:51 部署 79/79 通过（PID 43600）。
- 现场证据：圣康坦/凡尔登三处战区切换前后，目标切换中位 18.86/22.66/23.39 s（扣除原生阶段 5.2–5.4 s），确认前线滞留问题早于 v3。

## v3 — 2026-12-01（78 条）

- 新增：自动上车 10、削弱迫击炮 10、飞机反 AA 6、动态部署 10、定点武器 10。
- 保留 v2 基础 32 条不变。

## v2 — 2026-12-01（32 条）

- 相比 v1（25 条）做结构重整并升级至 32 条：
  - **手雷（8 条）**：回退 v1 中 4 条降低下限的补丁（G3/G4/G7/G8），保留原生 14 m 下限以防近距自雷，保留上限 40 m、接触时长 0.8/0.4 s、目标数 >=1 与 20 tick 冷却；
  - **医疗 / 弹药（9 条）**：在 v1 8 条基础上新增 `0x11EFED`，把 heal 评分偏置由 `-40.0` 改为 `0.0`，解决同帧内 heal 永远压过 ammo 的问题；
  - **载具补位（15 条）**：移除 v1 风险较高的 C3（`0x7D3A2`）与 C4（`0x96733`），改为 6 条 `.text` 尾部代码洞穴（`0x227300–0x2274B5`）+ 9 处原地补丁——经 native server roster（1..255）识别本地人类司机、校验驾驶位占用、在 `0x7D45E` 过滤空/截断模型名与原生战争巨兽、同步扩展座位循环重复上限（`0x7D565`/`0x7D568` → 8）、扩展 `vehicle_crew_plan` 日志记录 `driver_local` 与 `model`。
- 验证：宿主进程 ok=32/32，无 REVERTED。

## v1 — 2026-12-01（25 条）

- 第一个可用版本，针对三个原始问题：
  - 手雷：距离 8–40 m、接触时长 5.0/2.25 s → 0.8/0.4 s、目标数 >=2 → >=1、准备冷却 90 → 20 tick（共 12 条）；
  - 医疗/弹药：血量 85% → 95%、半径 9 → 15 m、竖直差 2.5 → 4.0、备弹 15 → 40、冷却 900 → 360 tick（共 8 条）；
  - 载具补位：去掉 MarkV/A7V 白名单、座位上限 3 → 8、跳过 AI 司机状态校验、driver_no_route_progress 冷却 90 → 20（共 5 条）。
- 关键技术：**不改共享浮点常量**，只改指令的 RIP 相对 disp32，把门限指到既有只读常量或 .text 尾部自建常量池（0x227800）。
- 验证：字节级 + 语义级（解码后读取目标 float）+ 宿主进程运行时 + 真机冒烟（模组所有 hook status=0）。
