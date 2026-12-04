# BF1BOT AI 参数控制台（本地 Web GUI）使用说明

本仓库内置一套**零第三方依赖**的本地 Web 参数控制台（Python 标准库后端 + 原生 HTML/CSS/JS 前端），仅绑定本机回环地址 `127.0.0.1`，用于可视化调整人机 AI 行为与装备权限、预览 `.text` 尾区占用、导入原版模组与安全备份部署、分析对局遥测日志及导出脱敏诊断报告。

> 核对运行版本时，可在控制台页头或诊断导出中查看当前项目发行版本（`tag`）与构建指纹，以区别于历史补丁基线（`v3.5`）。

---

## 1. 快速启动与界面导航

- **Windows x64 发行包**（自带嵌入式 Python 运行时）：完整解压后双击顶层 `参数控制台.bat`（或 `gui\launch_gui.bat`）。
- **源码环境**（需 Python 3.10+，无需 `pip install`）：

```powershell
# PowerShell 启动
powershell -ExecutionPolicy Bypass -File .\gui\launch_gui.ps1

# 指定端口、游戏目录或仓库外编译的 dinput8.dll
.\gui\launch_gui.bat --port 18765 --game-dir "<BF1_GAME_DIR>" --proxy-dll "D:\BF1Builds\dinput8.dll"
```

- **窗口与安全机制**：默认调用 Edge / Chrome `--app` 模式打开 `1380×880` 独立桌面窗口，监听 `127.0.0.1:18765`（端口占用时自动切换）；无对应浏览器时回退默认浏览器，也可传入 `--no-browser` 手动复制 URL。后端强制校验 `Host`、`Origin`、`Sec-Fetch-Site` 及路径防穿越，不对外网暴露。
- 打开「参数控制台.bat」后，请保持启动窗口持续运行。页面提示无法连接时，请查看启动窗口显示的本机地址。服务在相同地址恢复后，在原页面点击「重试连接」，未保存的修改会继续保留。当前预览通过后，可继续保存或部署。如果服务运行在新端口，请使用启动窗口显示的新地址打开页面。
- **游戏目录自动识别**：启动时按「已保存位置 → 包目录及其上一级 → Windows 注册表（EA / Origin 与卸载项）→ Steam 安装路径与库文件 → 固定盘常见路径」用 Python 探测，不再调用 PowerShell 递归搜索；未命中时在「部署与备份」手动输入并扫描。
- **全局搜索与页内跳转**：左侧导航顶部搜索框支持跨页签即时筛选（命中折叠区自动展开，无匹配页签变灰，按 `Esc` 清除）；每页顶部提供折叠区快捷跳转条与「展开全部 / 收起全部」。

---

## 2. 核心功能页签一览

### 2.1 武器与装备权限（默认首页）
- **武器权限总览与快捷操作**：一屏展示迫击炮、手雷、定点重机枪、防空炮/野战炮、医疗/弹药箱、载具补位与自动标记状态；顶部提供「一键禁迫击炮（0 席）」与「切换定点重机枪」快捷按钮。
- **可控补丁模块**：
  - **迫击炮限制 (`mortar_nerf`)**：每队上限 `0–8`（`0` 禁止部署）、禁止自动补弹（空弹离座）、离座/失败/轮询/开火冷却。
  - **手雷投掷 (`grenades`)**：上限距离 `36 / 38 / 40 / 50 m`（保留原 14 m 防自雷下限）、接触反应模式、目标数下限 `1–4`、投掷冷却 `10–120 tick` 以及进点聚集接触等待/基础冷却倍率。
  - **定点武器 (`fixed_weapons`)**　关闭总开关可阻止人机走过去登炮，也可阻止人机出生时直接补入定点炮位，目前已核对定点重机枪、防空炮、野战炮、法军堡垒炮塔和凡尔登 BL 9.2。打开总开关可单独控制定点重机枪，并可调整接近半径、待机半径和高度差，此外玩家仍可操作炮位，便携迫击炮有独立开关。
  - **飞机反 AA (`aircraft_anti_aa`)**：飞机炮手对占用中防空炮的索敌距离（`400–2000 m`）与优先评分加成。
- **完整中文装备目录与禁用清单**：随包读取 `gui/data/class_equipment.json`（`GET /api/equipment`），收录 **150 条主/副武器变体、38 种道具与手雷**（均带中文名）：
  - **禁用武器 (`banned_weapons`)**：按突击/医疗/支援/侦察/副武器/「变体（精确）」分组勾选，另可配置 4 个兵种开关（至少保留 1 个）与自定义型号目录名/资源名，上限 **256 项**。
  - **禁用 AI 道具 (`banned_gadgets`)**：分为「常用（整类）」（`Syringe` / `MedicBag` / `Bandages` / `AmmoBag` / `AmmoPouch` / `AmmoCrate` / `Mortar` / `FlareGun` / `TripWire`）与按兵种/手雷细分条目，另支持自定义 ID，上限 **64 项**。
  - 以上限制仅对普通 AI 步兵生效，不影响玩家与载具专用兵种。
- **附加规则包（`files/extensions/*.json` / 源码 `patches/extensions/`）**：页面底部直接可见，勾选后随「一键部署」合并进补丁表（113 条基线不被覆盖，取消勾选重部署即可回退）：
  - **走廊目标·屋顶不可达修正**（`corridor_roof_guard`，3 条，**默认启用**，使默认部署为 **116 条**）：高度差 > 3 m 时释放不可达目标、交回原生导航。
  - **载具目标防抖**（`vehicle_goal_hysteresis`，3 条，**默认关闭**，全选共 **119 条**）：实验尝试方向，尚未确认完全解决载具目标抖动。

### 2.2 支援、载具与行动推进
- **医疗与弹药支援 (`support`)**：血量门槛（`50–99%`）、搜索半径（`6–25 m`）、高度差（`1.5–10 m`）、备弹门槛（`10–100`）、冷却（`120–1200 tick`）、移除医疗 `-40` 偏置。
- **载具席位与自动上车 (`vehicle_crew` / `autoboard`)**：本地玩家司机载具补位开关、最大扫描席位（`2–8`）、步兵主动上车距离/高度差/队伍人数阈值。
- **动态部署与前线推进 (`dynamic_deploy` / `frontline_fix`)**：行动模式近优据点轮询比例、拥挤惩罚权重与上限；9 条前线推进修正作为原子块整体开关。
- **行动模式防守方增援 (`defender_reinforcements`，默认开启)**：己方据点受压 1 秒后按兵力缺口从 500 米内的富余据点或点外 AI 调集，最多同时调动 16 人、源点至少留 4 人；源点受威胁 2 秒或目标平静 5 秒后交还原版任务。关闭与排障见 [实验功能说明.md](实验功能说明.md)。
- **卡死脱困与低障碍翻越 (`stuck_recovery` / `vault_optimization`)**：停滞窗口、位移与侧向绕行开关；低障碍翻越 10 条补丁（低位移触发时长、低探测高度、障碍高度上下限自动校验下限 < 上限、翻越与探测冷却，向下兼容 97 条旧表）。

### 2.3 对局设置、自动标记与性能
- **原生自动标记 (`bf1bot_spot.ini`)**：
  | 键名 | 默认值 | 允许范围 | 说明 |
  | :--- | ---: | :--- | :--- |
  | `enable_auto_spot` | `1`（缺省 `0`） | `0 / 1` | 总开关 |
  | `spot_infantry_range_m` | `175` | `30..350` | 步兵标记距离上限（米） |
  | `spot_vehicle_range_m` | `425` | `50..800` | 载具标记距离上限（米） |
  | `spot_aa_range_m` | `500` | `50..1000` | 占用中防空炮标记距离上限（米） |
  | `spot_bot_cooldown_ms` | `6000` | `1000..30000` | 单个人机标记冷却（毫秒） |
  | `spot_target_cooldown_ms` | `7500` | `1000..30000` | 同一目标重复标记冷却（毫秒） |
- **人机开火与烟雾**：支持近距（8 m 内）霰弹枪 AI 首枪反应窗（`shotgun_reaction_ms`，推荐 `400 ms`，`0` 为原版）与手雷烟雾遮挡（`smoke_sight`，6 m 内盲射衰减、> 6 m 停火）；点击「应用推荐」可一键填入。两项默认关闭。
- **定点防空炮强度**：调整 `[aircraft] fixed_aa_pause_ticks`（每 32 tick 停火 tick 数，范围 `0–31`，**默认 `24`**，`0` 为原版节奏，各炮位按人机编号错开）。
- **离线规则、行动兵力与征服胜分**：
  - 士兵伤害倍率（`50%–200%`，默认 `100%`）、随机人机呼号（`random_bot_names`）、支援兵优先弹药箱（`prefer_ammo_crate`）。
  - 行动模式兵力直接增量写入 `config.txt` 的 `[Operations]`（各批次票数、新区补票与撤退返票，`-1` 沿用原版）。
  - 征服胜利条件保存基础目标分（`1–100000`），配合 Frosty 插件 `BF1ConquestScore.dll` 导出 `.fbmod`。
  - 原模组开关：`config.txt` 的 `[Bots] Count`（`0–255`）及 21 项原生 `[Bots]` 子开关（含 `DefenderCounterattack`），仅在勾选「同步更新 `config.txt`」时按需写入；对局模式按行只替换游戏目录 `MapList.txt` 的模式字段，保留关卡与重复次数。
- **实验功能**：一屏集中放置 **人机精英兵（AI 侧）**（`[elite_kits] enabled`）、**玩家精英职业栏**（`player_enabled`）与 **行动模式防守方增援**（`[operations] defender_reinforcements`）；前两者默认关闭，防守方增援默认开启。完整实现、回退与排障见 [实验功能说明.md](实验功能说明.md)。
- **性能与 CPU 调度**：
  | 参数 | 默认 | 说明 |
  | :--- | :--- | :--- |
  | `prefer_vcache_or_pcores` | `auto` | `auto` 交由 Windows 调度完整掩码（推荐）；`force` 钉最大缓存簇/性能核；`all` 单处理器组申请全核心；`off` 不碰亲和性 |
  | `spread_infantry_path_work` | 开 | 同帧多人寻路分摊时间片，降低瞬时卡顿 |
  | `sample_bot_motion_logs` | 开 | 每 120 AI tick（约 4 s）采样一次运动/武器日志；关则恢复 30 tick |
  | `boost_priority` | `0` | 进程优先级：`0` 不提升、`1` 高于正常、`2` 高 |
  | `disable_power_throttling` | 开 | 关闭 Windows 节能节流（EcoQoS） |

### 2.4 预设管理、代码洞穴与文件预览
- 内置 4 套校验通过的预设：`推荐全开（默认）`、`步兵清爽（禁迫击炮 / 禁自动补弹）`、`保守温和（贴近原版节奏）`、`高烈度混战`，并支持保存/删除自定义预设（位于 `gui/presets/user/`，已忽略入库）。
- 实时可视化 `.text` 尾区（`0x22725C–0x227FFF`）各模块字节占用、相对 113 条基线的 RVA 差异，以及 `bf1bot_patches.txt`、`bf1bot_spot.ini`、`bf1bot_tweaks.ini`、`config.txt` 与 `all.json` 全文预览。

### 2.5 游戏部署、原版模组导入与日志验收
- **扫描目录**：核验游戏根目录核心文件，解析最新同 PID 的 `bf1bot_patch.log`（补丁汇总、`watchdog`、`spot_hooks`、`spot_config`、`spot_stats`）。
- **代理版本保护**：检测到游戏目录已安装更高的 SemVer 代理版本时，允许继续部署配置，但禁止覆盖 `dinput8.dll`；请从新版补丁包目录打开「参数控制台.bat」更新代理。
- 首次启用代理请先运行 `一键安装.bat`，并核对安装成功提示的目标目录。配置台仍可单独部署配置。
- **原版离线模组导入**：支持直接选择 `BF1BOT_3779779_Pre-Alpha_v0.3.zip` 安装前置原模组（`POST /api/game-dir/import-mod`），校验必须含 `BF1OFFLINE.exe`、`2042LSX.dll` 与 ≥ 1 MB 的 `dinput8.dll`，拒绝 `..` 路径穿越与超大包，解压后自动将原版 `dinput8.dll` 改名为 `bf1bot.dll`。
- **首次纯净备份与安全回滚**：首次写入前将核心文件快照至 `<BF1_GAME_DIR>\bf1bot_vanilla_backup\`（只创建一次、不覆盖，不含 `config.txt` 与 208 MB `BF1OFFLINE.exe`，由 `GET /api/game-dir/vanilla` 显示状态）；每次部署另备份至 `<BF1_GAME_DIR>\.bf1bot_gui_backups\<时间戳>\` 并支持一键回滚，绝不修改 `BF1OFFLINE.exe`、`bf1bot.dll`、`2042LSX.dll` 与 `navigation.bf1pack`。
- **启动选项**：扫描游戏目录后，控制台会列出内置方案与自动发现的第三方 Frosty `ModData` 方案，并显示启动路径和检测到的模组。已保存的方案即使被移除也会保留在列表中，并显示缺失原因。
- **对局遥测验收**：调用 `tools/verify_runtime_log.py` 解析 `reports\runtime_<pid>.log`，以 KPI 卡片与完整报告展示行为频次、前线切换、卡死/翻越、攻城炮、空中突击部署与 `spot_stats`。

### 2.6 运行诊断与全链路追溯日志（`bf1bot_logs/`）
- 自动在程序根目录创建 `bf1bot_logs/`（已加入 `.gitignore`），维护两份 5 MiB × 5 份 UTF-8 轮转日志：`bf1bot_gui.log`（单行结构化文本）与 `bf1bot_gui_events.jsonl`（JSONL 事件流）。
- 每次启动分配唯一 `session_id`，每次请求分配 `request_id`（贯穿 `X-Request-Id` 与错误提示），记录 `stage`、根因分类、`duration_ms`、`root_cause` 与脱敏堆栈，并自动接收浏览器前端异常上报；界面支持按级别、分类、追踪号筛选并一键导出脱敏报告 `bf1bot_gui_diagnostics.txt`。
- 所有日志与导出均经集中脱敏：仓库/游戏/用户路径分别替换为 `<REPO_DIR>` / `<GAME_DIR>` / `C:\Users\<USER>`，自动擦除用户名、主机名、非回环 IP、SID、邮箱与凭据字段。

---

## 3. 精英兵与可选 Frosty 启动方案

精英兵与凡尔登出生点修正均为**可选实验功能**，控制台仅负责校验与匹配已应用的 Frosty `ModData` 方案，不替代 Frosty Mod Manager 生成 `ModData`。

- **第三方或混合方案**：在 Frosty Mod Manager 中应用方案，生成 `ModData/<方案名>`（如 `ModData/Default`），再扫描游戏目录。在「启动选项」选择并保存对应的自定义方案，控制台和 `启动离线游戏.bat` 都会使用它。Frosty Editor 生成的方案即使没有 `Patch/mods.json`，只要基础目录及补丁布局校验通过，也可启动；控制台此时不显示模组清单。
- **主线自动匹配**：选择「按已部署的人机和玩家开关匹配」时，控制台和 `启动离线游戏.bat` 会按游戏目录中已部署的精英兵开关匹配方案（`BF1Bot-Elite-AI` / `BF1Bot-Elite-Player` / `BF1Bot-Elite-Both`）。
- **专用方案**：
  - `BF1Bot-Elite-AI-PostSpawn`：仅人机 PostSpawn 专用；
  - `BF1Bot-Elite-AI-PostSpawn-Frontline`：人机 PostSpawn + 凡尔登末区出生点修正；
  - `BF1Bot-Frontline`：仅凡尔登末区出生点修正。
- **防混包与资源版本**：专用 PostSpawn 方案仅接受经校验的合规已应用方案，**严禁混入玩家菜单包**；历史 `Gameplay 1.0` 存在同名不同内容情况，校验失败时请用 `准备精英兵资源.bat`（Frosty Editor 1.0.6.3）重新导出类别为 `BF1BOT Elite Resources`、版本与发行 SemVer 一致的新包并在 Frosty 中重新应用。
- **人机精英兵与原方式启动**：选择自定义方案时，需通过人机精英兵资源校验才能勾选人机精英兵；切换开关不会更改所选方案。取消勾选后重新部署即可关闭人机精英兵。点「按原方式启动本次游戏」可临时跳过 `ModData`，保留已保存的方案。

---

## 4. 多人机局卡顿排查

1. CPU 调度优先保持 `auto`，不要单凭任务管理器总 CPU 占用率判断是否锁核；检查 `bf1bot_patch.log` 中 `allowed_lps == system_lps` 即可确认进程未被限制可用核心。
2. **镜头转动掉帧、GPU 接近满载**：在游戏「选项 → 影像 → 进阶」将帧率上限设为 `60 FPS`，用同一地图与相同人机数对比复测（不要同时改动画质）。
3. **画面帧率正常但全场角色同步卡顿**：查看同局 `reports\runtime_<pid>.log` 中的 `server_health measured_hz` 是否明显低于 `60`；两种瓶颈分别对应客户端渲染帧时间与本地服务端模拟 tick，请勿用强制绑核掩盖问题。
