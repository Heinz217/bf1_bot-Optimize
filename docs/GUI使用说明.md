# BF1BOT AI 战术配置台（本地 Web GUI）使用说明

本仓库内置一套**零第三方依赖**的本地 Web GUI（Python 标准库后端 + 纯 HTML/CSS/JS 前端），用于可视化配置和调整人机 AI 参数、管理武器与装备使用权限、查看代码洞穴占用、安全部署/回滚到游戏目录以及分析对局遥测日志。如需核对当前运行版本，可在配置台页头或诊断导出中查看当前发行版本（tag）与构建指纹，以将其与历史补丁基线（如 `v3.5`）区分开来。

---

## 1. 快速启动

Windows x64 发布包自带运行时。完整解压后双击 `参数控制台.bat`，也可使用 `gui\launch_gui.bat`。源码版可使用本机 Python 3.10 或更高版本。

```powershell
# 从 PowerShell 启动
powershell -ExecutionPolicy Bypass -File .\gui\launch_gui.ps1

# 指定端口和游戏目录
.\gui\launch_gui.bat --port 18765 --game-dir "<BF1_GAME_DIR>"
```

默认以 1380×880 的独立 Edge/Chrome 窗口启动，使用本地回环端口 18765（不可用时自动切换至备用端口）；如需使用常规浏览器，请运行 `gui/launch_gui.bat --no-browser` 并粘贴输出的 URL。
- 后端强制校验 `Host`、`Origin`、`Sec-Fetch-Site` 及静态路径防穿越，不对外网暴露。

---

## 2. 功能与“人机武器/装备控制”一览

### 2.1 武器与装备权限（默认首页）
- **武器权限总览矩阵**：一屏展示迫击炮、手雷、定点重机枪、防空炮/野战炮、医疗/弹药箱、载具补位与原生自动标记的当前状态，点击卡片可快速跳转。
- **快捷操作**：顶部提供「一键禁迫击炮（0 席）」与「切换定点重机枪」快捷按钮。
- **可控武器/装备模块**：
  - **迫击炮限制 (`mortar_nerf`)**：每队上限 `0–8`（设为 `0` 即禁止人机通过该路径部署迫击炮；原版上限为 `8`）、禁止自动补弹（空弹离座）、离座/失败/轮询/开火冷却（自动换算 `tick → 秒`）。
  - **手雷投掷 (`grenades`)**：上限距离 `36 / 38 / 40 / 50 m`（保留原 14 m 下限防贴脸自雷）、接触反应模式（`0.8/0.4 s` 快速 vs `5.0/2.25 s` 原版）、目标数下限 `1–4`、冷却 `10–120 tick`。
  - **定点武器 (`fixed_weapons`)**：独立开关 **定点重机枪（Heavy MG）**（关闭时仍保留防空炮 AA 与野战炮），以及无目标接近半径、待机半径和高度差上限。
  - **飞机反 AA (`aircraft_anti_aa`)**：飞机非驾驶席对有人占用的防空炮的索敌距离（`400–2000 m`）与优先评分加成。
- **禁用清单（武器页首屏）**　先选兵种分类（突击兵 / 医疗兵 / 支援兵 / 侦察兵 / 副武器 / **变体（精确）**），再逐把勾选不允许 AI 使用的主/副武器，计数上限 256 项。折叠区「兵种禁用与自定义武器 ID」里另有自定义名单与四个兵种开关（至少保留一个兵种）。
- **完整中文装备目录**　配置台随包读取 `gui/data/class_equipment.json`（`GET /api/equipment`）：**150 条主/副武器变体、38 种道具与手雷**，全部带中文名。「变体（精确）」分组可按具体型号变体精确禁用（如「突击兵 Model 10-A（霰弹块）」→ `U_RemingtonM10_Wep_Slug`）；目录只用于界面展示与选择，写入配置的仍是同样的资源 ID。
- **禁用 AI 道具**　同一套交互：先选类别，再逐项勾选不允许普通 AI 步兵携带的道具。分两组：

  | 分组 | 内容 |
  |---|---|
  | **常用（整类）** | 按模组自身的槽位分类与资源路径核实过的整类条目：`Syringe` / `MedicBag` / `Bandages`（医疗兵）、`AmmoBag` / `AmmoPouch` / `AmmoCrate` / `Mortar`（支援兵）、`FlareGun` / `TripWire`（侦察兵） |
  | **突击兵 / 医疗兵 / 支援兵 / 侦察兵 / 手雷** | 取自装备目录的 38 个具体道具与 10 种手雷，中文名直接显示（如「炸药」「反坦克手榴弹」「破片手榴弹」）；勾选后写入对应的资源 ID |

  名单写入 `[rules] banned_gadgets`，与 `banned_weapons` 相互独立，最多 64 项；未列出的道具可在「自定义道具 ID」里直接填型号目录名或变体资源名。玩家与载具专用兵种不受影响，规则随配置部署，下一次 AI 配装时生效。
- **附加规则包**　从 `files/extensions/*.json`（源码仓库为 `patches/extensions/`）读取，卡片位于「武器与装备权限」页底部。勾选后随「一键部署」合并进补丁表，113 条基线行不受影响；补丁日志的 `patch summary` 会显示实际生效条数。新包启用附加规则的 GUI 默认部署为 **116** 条（113 条基线 + 走廊目标修正 3 条），另选载具防抖（3 条）后共 **119** 条；已有自定义补丁表则按实际条数统计。当前提供：
  - **走廊目标·屋顶不可达修正**（`corridor_roof_guard`，3 条，默认启用）：当走廊目标点与人机高度差 > 3 米时返回“无目标”交回原生导航，避免 AI 被钉在上层/屋顶点原地翻越。
  - **载具防抖**（3 条，默认不勾选，可按需另选）：可选的载具防抖附加规则包。

  取消勾选并重新执行「一键部署」即可回退。

### 2.2 支援与载具补位
- **医疗与弹药支援 (`support`)**：血量门槛（`50–99%`）、搜索半径（`6–25 m`）、高度差（`1.5–10 m`）、备弹门槛（`10–100`）、冷却（`120–1200 tick`）、移除医疗 `-40` 评分偏置。
- **载具席位补充 (`vehicle_crew`)**：本地人类司机载具补位开关、最大扫描席位数（`2–8`）。
- **存活人机自动上车 (`autoboard`)**：水平距离上限、高度差上限、队伍载具人数阈值。

### 2.3 前线部署、卡死脱困与低障碍翻越
- **动态部署 (`dynamic_deploy`)**：行动模式近优据点轮询比例、局部拥挤惩罚权重与上限。
- **前线推进修正 (`frontline_fix`)**：9 条补丁作为原子块整体开关，避免半开关跳入未初始化尾区。
- **卡死脱困 (`stuck_recovery`)**：停滞采样窗口、最小有效位移、累计触发时间、障碍重试与翻越失败重寻路延迟、优先 ±90°/±135° 侧向绕行开关。
- **翻越阈值优化 (`vault_optimization`，v3.4 新增 10 条)**：低位移触发低探测时长（`0.15–1.20 s`，默认 `0.33 s`）、动态低探测线高度（`0.25–0.65 m`，默认 `0.42 m`）、低位移采样阈值（`0.005–0.10 m`，默认 `0.020 m`）、候选障碍高度下限/上限（默认 `0.28 / 2.85 m`，自动校验下限 < 上限）、成功翻越冷却（`15–90 tick`，默认 `39`）、探测重试冷却基数（`4–30 tick`，默认 `8`）。向下兼容旧版 97 条补丁表（导入时自动识别为该模块关闭）。

### 2.4 v3.3 原生自动标记与原模组开关
- **原生自动标记 (`patches/bf1bot_spot.ini`)**：
  | 键名 | 默认值 | 允许范围 | 说明 |
  |---|---:|---|---|
  | `enable_auto_spot` | `1`（缺省为 `0`） | `0 / 1` | 总开关 |
  | `spot_infantry_range_m` | `175` | `30..350` | 步兵标记距离上限（米） |
  | `spot_vehicle_range_m` | `425` | `50..800` | 普通载具标记距离上限（米） |
  | `spot_aa_range_m` | `500` | `50..1000` | 占用中防空炮标记距离上限（米） |
  | `spot_bot_cooldown_ms` | `6000` | `1000..30000` | 单个人机标记冷却（毫秒） |
  | `spot_target_cooldown_ms` | `7500` | `1000..30000` | 同一目标重复标记冷却（毫秒） |
  > 提示：如果修改了除 `enable_auto_spot` 之外的距离/冷却参数，请使用 MSYS2 ucrt64 重新运行 `proxy\build.ps1` 编译新版 `proxy\dinput8.dll` 并部署到游戏目录，旧版 DLL 只读取 `enable_auto_spot`。
- **人机开火与烟雾**：打开「对局设置」，点「应用推荐 → 一键部署」，再重启游戏。推荐首枪反应窗为 **400 ms**：只影响 8 米内手持霰弹枪、刚发现你的步兵人机，设为 0 恢复原版。烟雾遮挡独立开关：步兵人机视线穿过手雷烟雾时，6 米内间歇盲射，超过 6 米停火。烟区按手雷落点估算。两项默认关闭，基于 [Battlefield Director v0.1.0](https://github.com/siilm/battlefield-director/tree/v0.1.0) 的原生开火与烟雾观测思路改写。
- **原模组配置（`config.txt` / `[Bots]`）**：初始人机数量写 `[Bots] Count`（`0–255`），另有 **21 项原生 `[Bots]` 子开关**（含 `DefenderCounterattack`）（`Loadout` / `Spawn` / `Simulate` / `Navigate` / `Combat` / `Support` / `Grenades` / `Vehicles` / `VehicleDeploy` / `VehicleDrive` / `Aircraft` / `AircraftCombat` / `Cavalry` / `WaterTransport` / `Mortars` / `Behemoths` / `RandomClassRanks` / `GeometryProbe` / `VehicleProbe` / `BayonetCharge`），各项默认「保留原值」。仅在部署页勾选“同步更新 `config.txt`”时按需增量更新，原有注释与未知字段全部保留。
- **防空炮强度（`bf1bot_tweaks.ini` / `[aircraft]`）**：人机操作定点防空炮对空射击时，每 32 个模拟 tick 停火的 tick 数（各炮位按人机编号错开）。**默认 24**（约削减 75% 持续火力），可调 `0-31`，`0` 为原版节奏。控制台「对局设置」页的「防空炮强度」折叠区可直接调整，部署时写入。
- **对局模式（`MapList.txt`）**：模组**不读** `config.txt` 里的模式，离线服务端只从游戏目录的 `MapList.txt` 取模式（每行格式 `关卡路径;模式;重复次数`）。控制台选好模式后，部署时只替换每行第二段，关卡路径与重复次数原样保留；选「保留」时完全不碰该文件，回滚会一并还原。

> 注：AI 模块的启动日志会打印 `offline_config_loaded … bots=N mode=…` 与 `offline_operations_tickets …`，可直接用来核对配置是否被真实读取。

### 2.4.1 快速找到设置：搜索与页内跳转

- 左侧导航栏顶部有**搜索框**：输入关键词即时过滤所有页签，命中项自动展开，无匹配的页签会变灰；按 `Esc` 或点 × 清除。
- 每个页签顶部有**页内快捷跳转条**：列出本页所有折叠区标题，点击跳转；右侧「展开全部 / 收起全部」。
- 「武器与装备」页的**附加规则包**卡片已从折叠区移出，直接可见。

### 2.4.2 性能设置（CPU 调度）

| 参数 | 默认 | 说明 |
|---|---|---|
| `prefer_vcache_or_pcores` | `auto` | auto 把完整 CPU 掩码交给 Windows（推荐）；force 钉缓存簇/性能核；all 占全部逻辑 CPU；off 不碰亲和性 |
| `spread_infantry_path_work` | 开 | 多人寻路分摊多个 tick，降低瞬时占用；关闭更吃 CPU |
| `boost_priority` | 0 | 进程优先级：0 不提升、1 高于正常、2 高 |
| `disable_power_throttling` | 开 | 关闭 Windows 节能节流（EcoQoS） |
### 2.5 预设管理、代码洞穴与文件预览
- 内置 4 套校验通过的预设：`v3.4 推荐全开（默认）`、`步兵清爽（禁迫击炮 / 禁自动补弹）`、`保守温和（贴近原版节奏）`、`高烈度混战`。
- 支持保存与删除自定义预设（存放在 `gui/presets/user/`，已加入 `.gitignore`）。
- 实时渲染 `.text` 尾区（`0x22725C–0x227FFF`，默认 107 条占 2,255 B / 剩余 1,237 B）各模块占用条、相对 107 条基线的 RVA 差异芯片，以及 `bf1bot_patches.txt` / `bf1bot_spot.ini` / `config.txt` / `all.json` 全文预览。

### 2.6 游戏部署、自动备份与日志验收
- **扫描目录**：检查游戏根目录核心文件，并解析最新同 PID 的 `bf1bot_patch.log`（补丁汇总、`watchdog`、`spot_hooks`、`spot_config`、`spot_stats`）。
- **原版离线模组导入**：还没装原版模组时，填入 `BF1BOT_3779779_Pre-Alpha_v0.3.zip` 的完整路径后点「导入原版模组」。会校验包内必须含 `BF1OFFLINE.exe`、`2042LSX.dll` 与 ≥1 MB 的 `dinput8.dll`，拒绝 `..` 路径穿越与超大包；解压后把模组 `dinput8.dll` 改名为 `bf1bot.dll`，随后照常「一键部署」（`POST /api/game-dir/import-mod`）。
- **启动选项（凡尔登末区出生点修正）**：卡片内勾选后，启动游戏会带上 `-dataPath "ModData/BF1Bot-Frontline"`，加载 `Frosty/Mods/BF1-Verdun-Frontline.fbmod`——只移动凡尔登行动第三战区的四个后场备用出生点。控制台通过 `GET/POST /api/launch-options` 读写该开关（保存在 `gui/.gui_state.json`），并用 `engine.frontline_profile()` 校验 `ModData/BF1Bot-Frontline/Patch/{mods.json,layout.toc}` 与方案内的 `BF1 Verdun Frontline Spawns` 条目；缺失时标签显示「方案：缺失」并给出原因，启动会被拒绝而不是静默使用原版资源。
- **首次纯净备份**：首次写入前把 `dinput8.dll`、`bf1bot.dll`、补丁表与各 ini 快照到 `<BF1_GAME_DIR>\bf1bot_vanilla_backup\`，**只创建一次、之后不覆盖**，刻意不含 `config.txt`（含账号密码）与 208 MB 的 `BF1OFFLINE.exe`。卡片右上角「纯净备份」标签显示状态（`GET /api/game-dir/vanilla`）。
- **安全部署与回滚**：每次写入前自动备份至 `<BF1_GAME_DIR>\.bf1bot_gui_backups\<时间戳>\`，支持一键回滚；程序从不修改 `BF1OFFLINE.exe`、`bf1bot.dll`、`2042LSX.dll` 与 `navigation.bf1pack`。
- **对局遥测验收**：直接调用 `tools/verify_runtime_log.py` 解析 `reports\runtime_<pid>.log`，以 KPI 卡片 + 完整文本报告展示各项行为频次、前线切换耗时、卡死统计、v3.4 翻越接受/绕路比例与延迟，以及 `spot_stats`。

### 2.7 运行诊断与全链路追溯日志（`bf1bot_logs/`）
- **日志位置与轮转**：启动 GUI 服务时自动在程序根目录下创建 `bf1bot_logs/`（已加入 `.gitignore`，不会入库），同时维护两份 UTF-8 轮转日志（单文件 5 MiB × 5 份备份）：
  - `bf1bot_logs/bf1bot_gui.log`：面向人工排查的单行结构化文本日志；
  - `bf1bot_logs/bf1bot_gui_events.jsonl`：面向检索与界面展示的 JSONL 结构化事件流。
- **可追溯与根因定位**：
  - 每次启动分配唯一 `session_id`，每次 HTTP 请求与后端操作分配唯一 `request_id`（通过 `X-Request-Id` 响应头及错误提示中的 `[追踪号 req_...]` 贯穿前后端）；
  - 每条异常事件均记录操作阶段（`stage`）、根因分类（`validation_error` / `config_parse_error` / `io_error` / `security_guard` / `subprocess_error` / `client_error` / `internal_error`）、耗时（`duration_ms`）、`root_cause` 与脱敏堆栈帧；浏览器端未捕获异常也会自动上报归档；
  - 在「运行诊断日志」页签中可按级别、根因分类、`request_id`（点击任意事件上的追踪号即可一键聚合整条请求链路）和关键词过滤，并一键复制或下载脱敏诊断报告（`bf1bot_gui_diagnostics.txt`）。
- **严格隐私保护（不收集用户敏感信息）**：
  - 所有落盘日志、查询接口与导出报告统一经过集中脱敏器：仓库路径替换为 `<REPO_DIR>`、游戏路径替换为 `<GAME_DIR>`，用户目录与 UNC 主机名匿名化为 `C:\Users\<USER>` / `\\<HOST>`；
  - 自动擦除系统用户名、主机名、非回环 IP、Windows SID、邮箱、Bearer/API Token/密码/密钥字段，绝不记录 `Cookie` / `Authorization` 请求头、环境变量或完整用户私有文件内容。

---

## 3. 精英兵对局设置与启动方案

精英兵资源为可选项，由 Frosty 1.0.6.3 导出 AI 与玩家配套包（类别均为 `BF1BOT Elite Resources`，版本号与发行 SemVer 一致）。**玩家精英兵与人机精英兵出生均为实验性功能**，当前不保证在所有实机环境下完全稳定。

### 主线自动匹配（人机 / 玩家 / 双选）

在对局设置中可按需选择**仅人机**、**仅玩家**或**人机与玩家同时开启**，点击「一键部署」并启动游戏后，控制台会自动匹配兼容的已应用方案：

- **仅人机**：仅启用 AI 侧精英兵配装，玩家保持原版兵种部署。
- **仅玩家**：玩家可在出生职业栏选择战壕奇兵等精英兵种，不影响 AI 侧。
- **人机 + 玩家（双选）**：同时启用 AI 侧与玩家侧，自动匹配包含双方配套资源的兼容方案。

### 保留的专用方案与区别

| 方案名 | 对应目录 / 启动方式 | 用途 |
| --- | --- | --- |
| `BF1Bot-Elite-AI-PostSpawn` | `ModData/BF1Bot-Elite-AI-PostSpawn` | 仅人机 PostSpawn 专用 |
| `BF1Bot-Elite-AI-PostSpawn-Frontline` | `ModData/BF1Bot-Elite-AI-PostSpawn-Frontline` | 人机 PostSpawn + 凡尔登末区出生点修正专用 |
| `BF1Bot-Frontline` | `ModData/BF1Bot-Frontline` | 仅凡尔登末区出生点修正 |
| 原方式启动 | 不加载 ModData | 不挂载精英资源与凡尔登方案 |

**与主线自动方案的区别**：主线对局设置按人机、玩家或双选自动匹配兼容方案；而专用 PostSpawn 方案（`BF1Bot-Elite-AI-PostSpawn`、`BF1Bot-Elite-AI-PostSpawn-Frontline`）只面向 AI 侧（及可选凡尔登修正），只接受经校验符合资源要求的已应用方案，**绝不混入玩家精英包**。由于历史 `Gameplay 1.0` 存在同名不同内容的旧包，遇到方案缺失或无法通过资源校验时，请使用新版导出器（Frosty 1.0.6.3，类别 `BF1BOT Elite Resources`）重新生成配套包，并在 Frosty Manager 中重新应用后再启动。

### 关闭方式

取消勾选对应的人机或玩家精英兵选项并重新「一键部署」即可关闭。人机侧、玩家侧与凡尔登出生点修正（`BF1Bot-Frontline`）相互独立：关闭人机或玩家精英兵时，凡尔登出生点修正会保留；若两者均关闭且无需凡尔登修正，切回原方式启动（不加载 ModData）即可。

## 4. 多人机局卡顿

CPU 调度先保持「自动」，别用总占用率判断是否锁核。日志里 `allowed_lps` 等于 `system_lps`，说明进程的亲和性没限制它可用的逻辑核心。

如果镜头转动掉帧、GPU 经常接近满载，先在游戏「选项 → 影像 → 进阶」把帧率限制设为 60 FPS，用同一地图、同一人机数量重试；不要同时改画质。如果画面帧率正常但全场角色一起顿住，看对应 `reports/runtime_*.log` 的 `server_health measured_hz` 是否明显低于 60。两种情况分别看客户端帧时间和本地服务器 tick，别用强制绑核处理。

## 5. 行动模式防守补位（试验）

用支持该功能的代理时，在游戏目录的 `bf1bot_tweaks.ini` 中设置 `[operations]` 的 `defender_reinforcements=1`，重启游戏。原点平静、附近另一处己方据点持续受压 2 秒后，最多调 4 名步兵，并按派出时统计给原点保留至少 4 人。原点重新承压或增援点压力消退后，交还原版任务。

验收时先在 `bf1bot_patch.log` 找 `defender_relief action=lend` 和 `action=release`，再按 bot 编号在运行日志对照 `defender_pressure`、`navigation_plan` 和实际位移。改回 `0` 并重启可关闭。

### 实验功能

「对局设置 → 实验功能」一屏放两个默认关闭的开关：

- **人机精英兵（AI 侧，实验性）**：勾选后部署时写入 `[elite_kits] enabled=1`，可在对局设置中自动匹配兼容方案，或使用专用 PostSpawn 方案（`ModData/BF1Bot-Elite-AI-PostSpawn`；同时开启凡尔登末区出生点修正时为 `ModData/BF1Bot-Elite-AI-PostSpawn-Frontline`，专用方案只接受符合资源校验的已应用方案且不混入玩家包）。**玩家侧精英兵职业菜单（同样为实验性）可独立打开**，也可与人机侧同时勾选——开启后玩家可在出生职业栏选择战壕奇兵等精英兵种，启动时自动匹配兼容方案。方案区别、配套资源导出与关闭方式见上文精英兵对局设置与启动方案说明。
- **防守方增援**：勾选后写 `[operations] defender_reinforcements=1`，让防守方在被压制时互相支援。

两项都要点「一键部署」并重启游戏才生效；取消勾选再部署即可回退。完整实现与排障见 [实验功能说明.md](实验功能说明.md)。
