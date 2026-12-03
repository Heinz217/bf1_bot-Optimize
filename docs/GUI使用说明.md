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

- 默认地址为 **`127.0.0.1:18765`**。端口被占用时会自动选择可用端口。若浏览器未自动打开，可复制控制台显示的实际地址。传入 `--no-browser` 可手动打开页面。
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
- **禁用清单（武器页首屏）**　先选兵种分类（突击兵 / 医疗兵 / 支援兵 / 侦察兵 / 副武器），再逐把勾选不允许 AI 使用的主/副武器，计数上限 256 项。折叠区「兵种禁用与自定义武器 ID」里另有自定义名单与四个兵种开关（至少保留一个兵种）。
- **禁用 AI 道具**　同一套交互：先选类别（医疗兵 / 支援兵 / 侦察兵），再逐项勾选不允许普通 AI 步兵携带的道具。清单里的名字均取自模组自身的槽位分类与资源路径：

  | 类别 | 可勾选道具（型号目录名） |
  |---|---|
  | 医疗兵 | 注射器 `Syringe`、医疗箱 `MedicBag`、绷带 `Bandages` |
  | 支援兵 | 弹药包 `AmmoBag`、弹药袋 `AmmoPouch`、弹药箱 `AmmoCrate`、迫击炮 `Mortar` |
  | 侦察兵 | 信号枪 `FlareGun`、绊索 `TripWire` |

  名单写入 `[rules] banned_gadgets`，与 `banned_weapons` 相互独立，最多 64 项；未列出的道具可在「自定义道具 ID」里直接填型号目录名或变体资源名。玩家与载具专用兵种不受影响，规则随配置部署，下一次 AI 配装时生效。
- **附加规则包**　另行安装的枪械与投掷物扩展从 `patches/extensions/*.json` 读取。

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
- **原模组配置（`config.txt` / `[Bots]`）**：初始人机数量写 `[Bots] Count`（`0–255`），另有 **20 项原生 `[Bots]` 子开关**（`Loadout` / `Spawn` / `Simulate` / `Navigate` / `Combat` / `Support` / `Grenades` / `Vehicles` / `VehicleDeploy` / `VehicleDrive` / `Aircraft` / `AircraftCombat` / `Cavalry` / `WaterTransport` / `Mortars` / `Behemoths` / `RandomClassRanks` / `GeometryProbe` / `VehicleProbe` / `BayonetCharge`），各项默认「保留原值」。仅在部署页勾选“同步更新 `config.txt`”时按需增量更新，原有注释与未知字段全部保留。
- **对局模式（`MapList.txt`）**：模组**不读** `config.txt` 里的模式，离线服务端只从游戏目录的 `MapList.txt` 取模式（每行格式 `关卡路径;模式;重复次数`）。控制台选好模式后，部署时只替换每行第二段，关卡路径与重复次数原样保留；选「保留」时完全不碰该文件，回滚会一并还原。

> 注：AI 模块的启动日志会打印 `offline_config_loaded … bots=N mode=…` 与 `offline_operations_tickets …`，可直接用来核对配置是否被真实读取。

### 2.5 预设管理、代码洞穴与文件预览
- 内置 4 套校验通过的预设：`v3.4 推荐全开（默认）`、`步兵清爽（禁迫击炮 / 禁自动补弹）`、`保守温和（贴近原版节奏）`、`高烈度混战`。
- 支持保存与删除自定义预设（存放在 `gui/presets/user/`，已加入 `.gitignore`）。
- 实时渲染 `.text` 尾区（`0x22725C–0x227FFF`，默认 107 条占 2,255 B / 剩余 1,237 B）各模块占用条、相对 107 条基线的 RVA 差异芯片，以及 `bf1bot_patches.txt` / `bf1bot_spot.ini` / `config.txt` / `all.json` 全文预览。

### 2.6 游戏部署、自动备份与日志验收
- **扫描目录**：检查游戏根目录核心文件，并解析最新同 PID 的 `bf1bot_patch.log`（补丁汇总、`watchdog`、`spot_hooks`、`spot_config`、`spot_stats`）。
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
