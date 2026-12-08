# 变更记录（CHANGELOG）

> 补丁条数以 bf1bot_patches.txt 中实际条目为准；分组统计见文件内注释。

## [Unreleased]

- 新增「人机姓名挂件.bat」直接入口，两队可自动识别实际兵种资源中的国家或手动选择英、德、法、美、意、奥匈、奥斯曼、俄国。内置 2,048 个拉丁字母姓名组合，随现有人数分配，国家池与自定义名单混用也去重；同局读回使用已分配身份，转队不主动更名，换图重新分配。仅创建时工作，未知资源回退并记录日志。配置需部署并重启后生效。

- 仓库以 v0.5.21 结项：整理首页、文档目录和问题反馈模板，更新镜像下载及历史索引中的版本指向。此项只更新仓库文档，不改变正式版安装包。

## [0.5.21] — 2026-12-07（正式版）

- 以公开版 `v0.5.2-beta.1` 重新构建并统一发行号；AI 逻辑、默认规则和配置格式不变。未合入 0.5.3 开发改动。
- 重写随包新手指南，区分首次安装、从 0.5.3 迁回和卸载；普通 AI 不需额外工具，精英兵需另备资源。
- 已知问题：回退基线在一台实机上能进主菜单，但法乌克斯要塞征服在部署前卡载入；同机原版 MSK 也可复现。未验证该图 10/10 重开后可正常部署。

## [0.5.2-beta.1] — 2026-12-06（公开测试版）

### 新功能

- 配置台首页新增六种场景（推荐全开、温和降强度、纯步兵清爽、高氛围烟雾混战、靶场训练、恢复原版）、五项快捷服规、瞄准误差滑杆（`0–400`）及 UTF-8/GBK 自定义人机名单（`bf1bot_names.txt`）。`config.txt` 只同步白名单内的玩法键，写前保留本地备份；恢复玩法不会覆盖账号或昵称。
- 新增人机阵营武器池（`off / loose / strict` 与 `team1_faction`）、四兵种权重（`0–100`）、反坦克与烟雾弹偏好，以及玩家输出、玩家承伤与人机互伤三个独立倍率；队友支援半径（`6–30 m`）与弹药触发阈值（`5–100`）支持 INI 调整。

### 修复与优化

- CPU `auto / soft` 模式改用 Windows CPU Sets 软优选大缓存簇/性能核，`force` 保留硬亲和，并新增可关闭的 1 ms 高精度计时请求；在繁忙的年轻步兵寻路请求上限制单次堆弹出数，守军增援不再持锁写盘，本地玩家受击查询增加线程缓存，新增 `ai_tick_interval` 与采样寻路耗时统计。见[IDA 依据与离线验收](批次1-IDA与性能验证.md)。
- 修正打包回归测试扫描 `.dll`/`.exe` 时的二进制解码误报，确保发行包扫描在严格路径与邮箱规则下准确验证编译产物。

### 兼容性

- 配置格式仍为 `config_schema=1`；0.x Public Beta 阶段的功能与配置兼容性仍可能调整。
- `v0.5.1-beta.1`、`v0.5.0-beta.1` 及更早公测用户可通过 `beta` 渠道升级；Stable 渠道仍推荐下载 [`v0.4.1`](https://github.com/moom1zzziii-glitch/bf1_bot-Optimize/releases/tag/v0.4.1)。

## [0.5.1-beta.1] — 2026-12-05（公开测试版）

v0.5.1-beta.1 已作为公开测试版（Pre-release）发布于[测试版发布页](https://github.com/moom1zzziii-glitch/bf1_bot-Optimize/releases/tag/v0.5.1-beta.1)，自愿试用时请使用该页提供的同版 `SHA256SUMS.txt` 核对对应 ZIP 的 SHA-256。

- 同步 `v0.5.1-beta.1` 公开测试版下载入口、镜像校验值与兼容性说明。
- 支持在载具内按 F1–F8 请求切到指定的友方人机座位，步行时靠近一门可达且可唯一确认的友方人机固定武器后按住游戏绑定的“进入/离开载具”（默认 E）请求炮手让位，已有真人座位不受影响。
- 已在地面载具内的人机乘客与炮手遇到驾驶员离开时，会先保留现有位置并给接替驾驶席留出时间，可由一名符合条件的人机申请接手，其他乘员继续留在原位。该改动仅适用于原有可接管的存活地面载具。若原生座位服务持续拒绝并超过接替窗口，将恢复游戏原有的离车策略。
- 行动模式守军选择部署点时，可利用同一出生区曾观察到的人机实际落点位置与当前防守目标的距离，同时保留原生合法性、拥挤、排队逻辑以及无有效样本时的原有选择。
- 人机步兵在同一处硬地形阻塞并尝试八个方向后，会轮换 1.8 米与 3 米侧移，并沿用游戏碰撞与战区检查。当旧返回目标被本队战区判定无效后，可按本帧搜索预算提前重选。
- 支援兵人机投放弹药箱并实际消耗一次后会恢复主武器，附近多名支援兵也不会争抢持续向同一目标丢箱。队友消耗更多弹药或离开后，仍可继续获得补给。
- 性能事件改为按处理器分别计数，行动模式守军增援读取士兵和受压据点时改用共享读取，只在刷新或调整借调时使用写锁，同时保留原有人数上限。
- 新增需手动开启的重生事件日志，仅用于辅助区分真人与人机的实际重生和可识别的死亡/救起，目前还未实现玩家与人机使用不同基础重生倒计时。
- 配置台新增迫击炮精度（`aim_accuracy_pct`，范围 `0–100`，默认 `65`，`100` 为上游原精度，`0` 为最大偏差且仍可开火）与定点武器使用频率（`use_frequency_pct`，范围 `0–200`，默认 `150`，`100` 为原频率，`0` 阻止新占用，调高时会优先考虑符合原有范围、可达性且空闲的炮位并可多派炮手）。原有迫击炮席位上限 `0–8`、禁止自动补弹与各项冷却仍可调节，定点武器总开关、重机枪独立开关、按车型人机占用比例、防空射击停火设置及玩家操作权限也继续生效。
- 车辆在不同的完整路线中反复撞到同一处静态障碍时，司机放弃旧路线后会尝试从侧面绕行。原生整车转向、地面支撑、水深和战区检查继续生效。
- 「步兵寻路分摊」按短路线实际展开的节点数计算负载。连续查询附近位置时，后续长路线能更早获得完整时间片。
- 在「支援与载具 → 人机占用载具」新增按 22 类载具调整人机驾驶/主操作位新机会比例的设置，重型坦克、陆行舰、轻型坦克与突击坦克默认 50%、其余默认 100%，设为 0% 留给玩家、100% 沿用原生机会，且不会重新开放禁用炮位、乘客位不占该比例。
- 在「对局设置 → 重生时间」新增两项可独立工作的设置，默认关闭的「自定义整局重生时间」需开启「允许同时修改人机重生时间」按 15 秒模式基准换算整局计时并经配置台或发布包「启动离线游戏.bat」启动传参，而「仅人机额外等待（秒）」可单独在已阵亡人机首次取得原生部署许可后再延后 0–86400 整秒，且不影响真人、首次出生与获救人机。
- 文档同步稳定版与公测版两渠道的下载入口，以及各版本 ZIP 与同页 `SHA256SUMS.txt` 的分别校验方法。
- 首次安装保留上游 DLL 备份，重装时识别一键安装器和配置台的旧备份，仅恢复 SHA-256 符合已知原版的 DLL。配置台会阻止覆盖游戏目录里仅存的原版。
- 两处补丁启动入口会防止同目录重复启动。直接从 EXE 启动而原版 DLL 无法载入时，代理会提示 Windows 错误码。
- 发布包中的 `一键打包日志.bat` 支持双击打开小窗口，可通过键盘或鼠标切换完整/精简模式，并核对或调整游戏目录与保存位置。工具默认完整收集各类可用运行与安装更新日志，在本地脱敏后将 ZIP 输出至与 `启动离线游戏.bat` 同级的补丁包根目录（不可写时回退系统临时目录）。

### 兼容性

- 配置格式仍为 `config_schema=1`；0.x Public Beta 阶段的功能与配置兼容性仍可能调整。
- `v0.5.0-beta.1` 及更早的公测用户可通过 beta 渠道升级；Stable 渠道仍推荐下载 [`v0.4.1`](https://github.com/moom1zzziii-glitch/bf1_bot-Optimize/releases/tag/v0.4.1)。

## [0.5.0-beta.1] — 2026-12-04（公开测试版）

### 新功能

- 配置台「启动选项」自动发现并校验第三方或自定义 Frosty `ModData/<方案名>`，显示启动命令和检测到的模组。支持没有 `Patch/mods.json` 但目录布局有效的 Frosty Editor 方案；所选方案缺失或无效时会提示原因并阻止启动，不会静默回退原版。
- 配置台和 `启动离线游戏.bat` 共用已保存的启动方案；切换人机精英兵开关或更新补丁包时保留自定义方案选择。

### 兼容性

- 配置格式仍为 `config_schema=1`；0.x Public Beta 阶段的功能与配置兼容性仍可能调整。
- `v0.4.2-beta.1` 和 `v0.4.1` 用户可通过 beta 渠道升级；Stable 渠道仍推荐下载 [`v0.4.1`](https://github.com/moom1zzziii-glitch/bf1_bot-Optimize/releases/tag/v0.4.1)。

## [0.4.2-beta.1] — 2026-12-04（公开测试版）

v0.4.2-beta.1 已作为公开测试版（Pre-release）发布于[测试版发布页](https://github.com/moom1zzziii-glitch/bf1_bot-Optimize/releases/tag/v0.4.2-beta.1)，自愿试用时请使用该页提供的同版 `SHA256SUMS.txt` 核对对应 ZIP 的 SHA-256。

### 修复与诊断

- 参数控制台支持断线后的同地址原页面「重试连接」，重连时保留未保存的修改并恢复部署校验，当前预览通过后即可再次保存或部署。
- 关闭定点武器时，现已拦住旧版漏掉的两个入口，阻止人机走向已选炮位和直接部署到炮位。队友仍可补位普通载具。
- 改进对局日志分析，能区分原生扣弹与同一高爆迫击炮对原目标确有爆炸掉血的记录，同时新增诊断，可识别已加载的炮弹以及普通爆炸、哑弹这两条效果引用。客户端最终是否播放爆炸仍需对局画面确认。
- 打包前及 ZIP 验证时均会检查安装和配置台启动脚本的编码与 Windows 换行，以防止中文脚本在 Windows PowerShell 5.1 无法解析的情况进入后续发行包。

### 兼容性

- 配置格式仍为 `config_schema=1`，但 0.x 测试阶段的功能与配置兼容性后续仍可能调整。

## [0.4.1] — 2026-12-04（正式版）

正式包已公开并设为 GitHub `Latest`，可直接从 [v0.4.1 正式发布页](https://github.com/moom1zzziii-glitch/bf1_bot-Optimize/releases/tag/v0.4.1) 下载完整 ZIP（`BF1BOT-AI-Patch-v0.4.1-win-x64.zip`）和同页校验文件 [`SHA256SUMS.txt`](https://github.com/moom1zzziii-glitch/bf1_bot-Optimize/releases/download/v0.4.1/SHA256SUMS.txt)。旧版 `v0.4.0` 自带更新器已通过 DryRun 验证可在线发现并校验该包（仅演练校验，未安装或修改游戏目录）。

### 变更

- 重新编排压缩包内的《新手请先看.txt》与《安装与回退说明.txt》，按新手、普通玩家和进阶用户分别梳理安装、常用入口、设置、卸载与回退指引。
- 更新 `README.md` 并新增 `docs/镜像下载与校验.md`，说明直连困难时的镜像取包方式以及对照官方 SHA-256 确认文件完整性的步骤。
- 同步修订仓库内的 `docs/发布约定.md` 与 `docs/版本管理与发行.md`。

### 兼容性

- 本版本为正式修订版，补丁规则与 AI 行为均无代码变化。
- 配置格式保持 `config_schema=1`，v0.4.0 用户的原有设置可直接沿用，无需额外操作。

## [0.4.0] — 2026-12-04（正式版）

本版在 `v0.4.0-beta.1` 基础上修复一键更新、配置台识别与精英方案处理的三处边界问题，并将行动模式防守方增援改为按兵力缺口增援。发布包与校验文件可在 [v0.4.0 发布页](https://github.com/moom1zzziii-glitch/bf1_bot-Optimize/releases/tag/v0.4.0) 直接下载。

### 修复

- 配置台改用 Python 检查已保存位置、包目录、Windows 注册表、Steam 库和固定盘常见路径，不再调用 PowerShell 递归搜索；初始化出错时页头直接显示失败状态。
- 缺少 Frosty `ModData` 时，开启人机精英兵不会改掉原有启动方案；启动被拦截时可直接选择「按原方式启动本次游戏」。
- 一键更新把核验通过的新包保存在旧包旁边（不可写时保存在用户数据目录），保留用户预设和启动方案，安装成功后列出新版入口。配置台检测到游戏已安装更高的 SemVer 版本时，允许部署配置，但禁止覆盖 `dinput8.dll`。
- 已在受压点附近的防守 AI 优先就地留守，不再重复计入在途增援。配置台能识别已应用但尚未启用的人机精英兵方案；旧包同级目录不可写且缺少 `LOCALAPPDATA` 时，更新器使用用户主目录下的 `AppData/Local`。

### 优化

- 行动模式防守方增援改为按兵力缺口分配：己方据点受压 1 秒后响应，最多同时调动 16 人，支援半径 500 米，源点至少留守 4 人（有 1 名敌人时留 7 人），点外游荡的防守 AI 也可响应；源点持续受威胁 2 秒或目标平静 5 秒后交还原版目标，战区切换与重生会释放旧调令。经 C 合成模拟验证，并完成 2026-12-04 行动模式实机测试。

### 变更

- 行动模式防守方增援默认开启；已显式设为关闭的配置继续关闭。

### 兼容性

- 配置格式保持 `config_schema=1`，与 `v0.4.0-beta.1` 一致；仍使用旧编号 `3.x` / `12.x` 的安装或首次迁移的用户，请手动下载本版完整 ZIP 与同页 `SHA256SUMS.txt`，核对后备份现有配置再安装。

## [0.4.0-beta.1] — 2026-12-04（Public Beta）

本版合入了 `v0.3.0-beta.1` 主线和原旁线末版 `v0.4.0-alpha.16` 的功能。发布包与校验文件可在 [v0.4.0-beta.1 发布页](https://github.com/moom1zzziii-glitch/bf1_bot-Optimize/releases/tag/v0.4.0-beta.1) 直接下载。

### 新增

- 整合装备目录、离线基础模组导入、可选规则与更新工具。

### 修复

- 确保同时保留 AI PostSpawn 与玩家重生菜单。
- 一键安装前校验包内代理及配置文件，写入目标后重新核对写入结果；遇到文件缺失、篡改或安装中断时明确提示具体文件，并在失败时回滚。

### 优化

- 优化桌面端搜索与 CPU 调度。
- 重写并精简全仓库用户与协作者文档（`README.md`、`AGENTS.md`、`CONTRIBUTING.md`、`docs/GUI使用说明.md`、`docs/实验功能说明.md` 及随包说明），消除重复与参数口径矛盾，并在 `CONTRIBUTING.md` 补充标准 Release 信息模板。

### 变更

- 启用附加规则的新包默认部署为 113 条基础规则 + 3 条走廊修正，共 116 条；载具目标防抖 3 条规则可按需另选（全部启用共 119 条）。若用户已有自定义规则表，按实际配置生效。
- `release/12.3-switch-fix` 分支已合入 `main`。其中配装身份识别，以及换边失败后的 AI 名册撤回与重试，此前已在主线生效。四个 Windows 组件已从合并提交 `d8d5650` 重新编译。本次构建的游戏内换边仍待实测。

### 兼容性

- 仍使用旧编号 `3.x` / `12.x` 的安装以及首次从 `v0.3.0-beta.1` 迁移的用户，应手动下载本版完整 ZIP 与同页 `SHA256SUMS.txt`，核对后备份现有配置再安装。配置格式保持 `config_schema=1`，常规版本遵循标准 SemVer 顺序。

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

- `v0.3.0-beta.1` 发布时的上一版为旧编号 `v3.5-r3`，现归档在规范版本 [v0.2.0-beta.3](https://github.com/moom1zzziii-glitch/bf1_bot-Optimize/releases/tag/v0.2.0-beta.3)。前往 [v0.3.0-beta.1 发布页](https://github.com/moom1zzziii-glitch/bf1_bot-Optimize/releases/tag/v0.3.0-beta.1) 可下载完整 ZIP，并按同页 `SHA256SUMS.txt` 校验文件完整性。
- 配置格式版本保持为 `1`，从旧 `3.x`（如 `v3.5-r3`）升级至新基线时可保留既有自定义 INI 配置；为稳妥起见，升级前仍建议先备份原有文件与配置。
- 完整解压后可通过发行包根目录的 `VERSION`、`manifest.json` 或本地 Web 配置台页头确认当前发行版本与构建标识。

## 历史版本（Legacy）

主线的旧开发编号体系使用至 `v3.5-r3`，后续版本已改用规范编号。原 `release/12.4` 旁线曾使用 `v12.4.0–v12.4.7`、`v3.5-r4–v3.5-r11` 与 `v3.6.0–v3.6.15` 三套编号。仓库已于 2026-12-04 完成历史版本归档迁移。GitHub 上的旧标签和旧发行页已经移除，历史版本请使用下表的规范版本查阅。

其中 `v3.6.0`–`v3.6.6` 与另外两套序列从起点起逐一对应同一提交；`v12.4.7` 与 `v3.5-r11` 指向同一提交，而 `v3.6.7` 为后续的重命名提交（三者提交 SHA 并非全部相同）；`v3.6.8`–`v3.6.15` 仅存在 `v3.6.x` 标签。

| 历史编号 | 规范编号 |
| --- | --- |
| `v3.4` | [v0.1.0-beta.1](https://github.com/moom1zzziii-glitch/bf1_bot-Optimize/releases/tag/v0.1.0-beta.1) |
| `v3.5-r2-preview2`、`v3.5-r2-preview1`（同指一笔提交，迁移以 preview2 为准） | [v0.2.0-beta.1](https://github.com/moom1zzziii-glitch/bf1_bot-Optimize/releases/tag/v0.2.0-beta.1) |
| `v3.5-r2-preview3` | [v0.2.0-beta.2](https://github.com/moom1zzziii-glitch/bf1_bot-Optimize/releases/tag/v0.2.0-beta.2) |
| `v3.5-r3` | [v0.2.0-beta.3](https://github.com/moom1zzziii-glitch/bf1_bot-Optimize/releases/tag/v0.2.0-beta.3) |
| `v3.6.0` 至 `v3.6.15` | [v0.4.0-alpha.1](https://github.com/moom1zzziii-glitch/bf1_bot-Optimize/releases/tag/v0.4.0-alpha.1) 至 [v0.4.0-alpha.16](https://github.com/moom1zzziii-glitch/bf1_bot-Optimize/releases/tag/v0.4.0-alpha.16)（按序对应） |

下方按原编号保留各版本当时的发布记录、现场反馈与验证。上述三套旁线编号的细节见 [历史旁线编号对照](发布约定.md)。

## 3.6.15 - 2026-12-04（修复"缺少 dinput8.dll"：安装器加包体检与写入校验）

**反馈**：有人安装/更新时报缺少 `dinput8.dll`。

**定位**：
- 发布包本身没问题：`files\dinput8.dll`（182,438 B）在包内，线上资产 SHA-256 与本地一致（`8CE4CB05…4BC4B`，12,610,230 B）；
- 真正原因在安装器：它一上来就 `Get-FileHash files\dinput8.dll`，**文件被杀毒软件删掉时只会抛一行 PowerShell 通用异常**，用户看不懂，只能来问"缺少 dinput8.dll"；
- 代理 DLL 被 360 / 腾讯管家 / Defender 误删是最常见情况；其次是解压不完整。

**改动**：
- 安装器新增 `Assert-PackageFiles` 体检：安装前检查 `files\dinput8.dll`（存在 + 大小 ≥150 KB）、补丁表、`bf1bot_spot.ini`、`bf1bot_tweaks.ini`；缺失时中文列出缺项、给出三种原因（解压不完整 / 杀毒误删 / 下载不完整）和处理步骤；
- 包内新增 `files\dinput8.dll.sha256`：体检时比对哈希，DLL 被改动/损坏会直接报"校验失败"；
- 写入游戏目录后再校验一次哈希：被杀毒拦截/删除时明确提示"把游戏目录加白名单后重装"，不再假装成功；
- 文档：`新手请先看.txt`、`安装与回退说明.txt` 增加「缺少 dinput8.dll」的排查步骤与 SHA-256 核对方法。

**验证**（见 3.6.15 发布记录）：正常安装通过；删掉 `files\dinput8.dll` 后提示正确并 exit 1；篡改 DLL 后报校验失败；真机安装后游戏目录哈希与包内一致。

## 3.6.14 - 2026-12-04（没有 VPN 也能一键更新：镜像回退 + 本地包更新）

**问题**：一键更新只连 `api.github.com` 下载只走 `browser_download_url`，国内无代理时直接失败，小白卡在「无法连接 GitHub 检查更新」。

**改动**：
- `check_update.ps1` 改为**多地址回退**：先直连，失败依次尝试镜像（默认 `gh-proxy.com` 拉 API、`ghfast.top` / `gh-proxy.com` 下载，实测可用）；每个地址独立超时，全部失败才报错；
- 新增 `scripts/update_mirrors.txt`：分 `[api]` / `[download]` 两段，每行一个 `前缀{url}`，可自行增删；`-NoMirror` 可完全禁用镜像；
- 下载后**强校验**压缩包：体积与 Release 一致、内含 `VERSION.txt`（版本号匹配）与 `一键安装.bat`，防镜像返回错误页；
- 全部失败时直接打印**镜像发布页**地址与手动步骤，不再只丢一句「请检查网络」；
- 新增 `一键更新-本地包.bat` + `update_local.ps1`：把别人下好的 zip 放包目录（或拖到 bat 上）即可离线更新，同样校验后再调用一键安装；
- 新增调试参数：`-DryRun`（只下载校验不安装）、`-ForceMirror`（跳过直连只走镜像）、`-Tag vX.Y.Z`（指定版本）；
- 文档：新手请先看、安装与回退说明、README 补充「没有 VPN 的更新方式」。

**验证**：
- 镜像链路实测：`-Tag v3.6.9 -DryRun -ForceMirror` 通过（API 走 gh-proxy.com、包走 ghfast.top，12,700,130 B 校验一致）；
- 本地包更新实测：真实包安装成功（exit 0）、假包正确报「缺少一键安装.bat」（exit 1）；
- 全镜像失效时手动指引输出正确（exit 3）。

**发布状态**：2026-12-04 由作者确认，`v3.6.14` 标记为**正式版**（`prerelease=false`），是「一键检查更新」唯一会拉取的版本。注意 3.6.8~3.6.13 自带的更新器是旧版（不走镜像），这些用户需要手动下载一次本包，之后才能无 VPN 自动更新。

## 3.6.13 - 2026-12-04（实验功能汇总：人机精英兵与防守方增援进控制台）

**需求**：人机精英兵既然跑通，两个实验开关要「能很快找到」——统一放进控制台一屏，不翻菜单。

**改动**：
- 控制台「对局设置 → 实验功能」新增卡片，一屏两个开关：**人机精英兵（AI 侧）**、**防守方增援**；
- 人机精英兵开关与「部署与备份 → 启动选项」里的勾选**双向同步**，勾选会自动把启动方案切到「人机精英兵」；
- `[operations] defender_reinforcements` 接入配置读写：`engine.update_tweaks()` / `_parse_config_from_files()` / schema，默认 0，写入 `bf1bot_tweaks.ini`；
- 新增 `docs/实验功能说明.md`：原理、三层实现（fbmod / ModData 方案 / 代理钩子）、RVA、ini 键、启用与回退、排障；
- README 与「docs/GUI使用说明.md」补充入口；包内附 `实验功能说明.txt`。

**验证**：
- 仓库测试 **57/57**（新增防守方增援读写用例、[operations] 部署字节断言）；
- 控制台冒烟：页面含两个开关、预览 valid、ini 写入 `[operations] defender_reinforcements=1`；
- 人机精英兵沿用 3.6.12 的实机证据（`primary_verified`）；**防守方增援仍未实机验证**。

## 3.6.12 - 2026-12-04（人机精英兵改用 PostSpawn 方案；新增开火/烟雾调节）

**主题**：上一版重新开放的人机精英兵仍会写前端 `NetworkRegistry`，实测把部署界面弄死。本版换成「服务端出生事件」路线，彻底不碰前端注册表；另加两项人机开火调节。

### 人机精英兵（重做）

- **导出器**（`tools/elite_deploy/BF1EliteDeploy.cs`）：
  - 不再克隆 `MPSoldier_GameplayPrefab`，不再注册私有事件 `BF1BotEliteApplyToSpawnOwner`；
  - 改为复用原版出生链：`OnSpawned` → gate → `BFCustomizeSoldierEntityData` → 配发精英主武器；
  - **彻底移除玩家菜单包导出**（`ExportPlayer` 删除，`BF1-Player-Elite-Menu.fbmod` 不再产出，包内也不再携带）。
- **fbmod 不再改前端**：新包与旧包字符串扫描对比——旧包含 2 条 `levels/frontend/soldierpresentationsublevel_networkregistry_win32`，新包 **0 条**；地图 NetworkRegistry 仍保留 32 条，精英蓝图名 `BF1Bot/EliteDeploy/*` 仍 20 条。
- **控制台**：`[elite_kits]` 移除 `player_enabled` 字段（每次部署恒写 0）；启动方案改名为 `ModData/BF1Bot-Elite-AI-PostSpawn` 与 `ModData/BF1Bot-Elite-AI-PostSpawn-Frontline`；勾选「人机精英兵」会自动切方案。
- **实机证据**（`bf1bot_patch.log`，pid=34912）：`elite_deployment team=1 bot=1 kit=Sentry stage=blueprint_selected` → 数秒后 `stage=unconfirmed life=1 body=... primary_entity=... primary_verified`。说明服务器确实按精英蓝图刷出了人机、主武器校验通过；`unconfirmed` 是套件字段读不到，不影响主武器配发。

### 人机开火与烟雾（新增，默认关闭）

- `[rules] shotgun_reaction_ms`（0–800，0=原版）：8 米内手持霰弹枪的人机发现玩家后，至少等这么久才开第一枪；
- `[rules] smoke_sight`：手雷烟雾遮挡时，人机近处间歇盲射、超过 6 米停火；
- 控制台「对局设置 → 人机开火与烟雾」提供两项参数与「应用推荐」（400 ms + 开烟雾），改完需重新部署并重启游戏。

### 其它

- 新增实验钩子 `defender_relief.inc`（`[operations] defender_reinforcements=1` 才启用，默认 0）：把部分防守方借调去受威胁的友方据点；
- 代理重新编译（导入表仍为 KERNEL32 + ucrtbase，6 项导出校验通过）；
- 仓库测试 **56/56**。

## 3.6.11 - 2026-12-04（人机精英兵重新开放为实验开关，补记）

- `_pin_elite()` 不再把 `[elite_kits] enabled` 钉成 0（此前每次部署强制写回，导致「资源明明在机器上却永远用不了」）；`player_enabled` 仍钉死 0。
- 启动方案从单个 Frontline 开关扩展为 `none / frontline / elite / elite-frontline`，启动游戏按方案拼 `-dataPath`，方案缺失时返回明确错误。
- 控制台「启动选项」改为方案下拉 + 「人机精英兵（实验性）」勾选。
- 发布：`v3.6.11`（Preview）。

## 3.6.10 - 2026-12-04（修复默认包误禁用迫击炮，补记）

- 根因：打包产物 `files/bf1bot_tweaks.ini` 的 `[rules]` 段残留测试值 `banned_gadgets=FlareGun,Mortar`，一键安装把它复制进游戏目录后，普通人机**根本不携带迫击炮**（逐项禁用是硬禁用，优先级高于每队上限）。
- 修复：清空包内默认值；一键安装新增升级自动修复（只匹配完全相同的 `FlareGun,Mortar` 组合，不动用户自填名单）；注意 PowerShell 正则替换必须用单引号 `'$1'`，否则整行被清空。
- 发布：`v3.6.10`（Preview）。

## v3.5-r11 - 2026-12-04（小白友好：一键安装器全面加固）

**背景**：使用者常见四个顾虑：没装 Python、游戏路径含特殊字符、持续更新难以正确安装、出问题难卸载。
对照参考项目（Director v0.1.0 只发布 180 KB 源码 zip，无运行时、无安装器、无卸载），本版把一键安装路径彻底补齐。

- **不需要 Python**：包内已内置 Python 3.14 运行时（`gui/runtime/`），控制台开箱即用；而**一键安装/卸载只用系统自带 PowerShell**，完全不依赖 Python。
- **非法字符路径**：安装/卸载全程使用 `-LiteralPath` 与 `[System.IO.File]` API；已在含空格、`&`、括号、`[]`、中文的目录实测通过。
- **持续更新不再难**：
  - 新增 `VERSION.txt`（包根）：安装器据此显示真实版本，不再写死 r3；
  - 安装后在游戏目录写 `bf1bot_patch_version.txt`；重复运行会识别 `[重装]` / `[升级] 已安装 vX -> 本次升级到 vY`；
  - **不再覆盖用户在控制台里的补丁表**：行数一致则保留，不一致会警告并给出恢复默认的方法；
  - 现有 `bf1bot_tweaks.ini` 若缺 `[aircraft]` 段，自动补上防空炮强度（默认 24），保证老用户升级也能受益；
  - 安装核验从“与包内哈希一致”改为“行数一致且不少于基线”，避免追加规则包后误报失败。
- **一键安装直接得到全部修复**：安装器读取 `files/extensions/*.json`，把可选规则包合并进补丁表 -> 默认部署 **119 行**（113 基线 + 走廊屋顶修正 3 + 载具目标防抖 3），不需要打开控制台。
- **卸载更安心**：卸载器显示当前安装版本、还原原版约 7.5 MB `dinput8.dll`、清掉补丁表/配置文件与版本标记，仅保留备份目录。
- **新增 `新手请先看.txt`**：三步走（装前置 -> 解压一键安装 -> 直接开游戏）、控制台说明、升级与卸载方法、常见问题。
- **验证**：仓库测试 53/53；在含特殊字符的模拟游戏目录完成「全新安装 -> 覆盖安装 -> 卸载还原」全流程实测（119 行、版本标记、还原原版 dll、清理干净）。

## v3.5-r10 - 2026-12-04（防空炮大幅削弱，代理上限放开到 31）

- **需求**：人机操作的定点防空炮对空火力太强，需要大幅调低。
- **机制**：代理侧 `fixed_aa_pause_ticks`（`[aircraft]` 段）控制"每 32 个模拟 tick 停火 N 个"，各炮位按人机编号错开；原代理把上限定死在 **16**（最多 50% 停火），超过 16 会被重置回 6。
- **改动**：
  - `proxy/proxy.c`：`if (aa_pause_ticks>16) aa_pause_ticks=6;` 改为 `>31`，上限放开到 **31/32**；
  - 控制台新增 `aircraft.fixed_aa_pause_ticks` 参数（`0-31`，**默认 24**），部署时写入 `bf1bot_tweaks.ini` 的 `[aircraft]` 段；
  - GUI「对局设置」页新增「防空炮强度」折叠区；`patches/bf1bot_tweaks.ini` 参考默认值同步为 24；
  - `dinput8.dll` 重新编译（173,312 B，依赖仅 KERNEL32 + ucrtbase）。
- **效果**：默认从 6/32（约 19% 停火）提升到 **24/32（75% 停火）**，持续火力约降到原版四分之一。
- **验证**：仓库测试 53/53（同步更新 `test_mortar_repo_deploy_rollback_preserve_bytes` 期望内容）；引擎生成的 tweaks 含 `[aircraft] fixed_aa_pause_ticks=24`。**DLL 与游戏内效果尚未实机验证**。

## v3.5-r9 - 2026-12-04（新增规则包：载具目标防抖） — 2026-12-04（新增规则包：载具目标防抖）

### 问题（苏瓦松行动，`runtime_8884`，MP_Fields/Breakthrough0，补丁基线 ok=113）

推进第二个据点时，坦克"原地不动或小范围蠕动"，随后乘员弃车，后方堆满满血空坦克（双方都有）。

实测证据：

| 项目 | 数据 |
|---|---|
| 目标翻转 | 全场 **33 次**目标切换；bot 17 平均 **13.5 秒**在据点 13/14 之间翻一次 |
| 路线重算 | `vehicle_route_search_queued` **207** 次，每次翻转都重新寻路并掉头 |
| 无目标停车 | `goal=-2` 出现在据点交接期（181–214 s）与后期，车辆完全停住 |
| 弃车 | `vehicle_native_exit_request` **74** 次、`vehicle_dismount_confirmed` **67** 次 |
| 蠕动车 | bot 35 净位移 **11.9 m**、路径 **159.5 m**（原地绕圈） |

### 根因

载具目标选择 `sub_18009CC80` 的评分为：

```c
score = 距离*1.35 - min(ordered,16)*4.0 - min(moving,16)*3.0 - min(enemies,12)*5.0
        + (敌方据点 ? -180 : 0) + min(该点已分配车辆,3)*52.0
        - 26.0（步兵当前目标） - (65.0 或 95.0)（**当前目标的迟滞奖励**）
```

迟滞奖励只有 65/95 分，而**距离项在两据点相距两三百米时能拉开 300 分以上**，迟滞形同虚设 → 目标在 13/14 间反复翻转 → 不断重算路线、掉头 → 最终 `-2` 停车、弃车。

### 修复（新规则包 `vehicle_goal_hysteresis`，3 行，默认不勾选）

不改共享浮点池，改两处 `movss` 的 disp32 指向 `.text` 尾部洞穴中的自有常量：

| RVA | 原字节 | 新字节 | 作用 |
|---|---|---|---|
| `0x9CDE9` | `F3 0F 10 3D BB 67 1D 00` | `F3 0F 10 3D EF B0 18 00` | 迟滞 A：65.0 → **350.0** |
| `0x9CE1E` | `F3 44 0F 10 15 B1 67 1D 00` | `F3 44 0F 10 15 BD B0 18 00` | 迟滞 B：95.0 → **380.0** |
| `0x227EE0` | 全 0 | `00 00 AF 43 00 00 BE 43` | 洞穴：350.0f, 380.0f |

效果：当前据点获得 −350/−380 的稳定奖励，等于约 260–280 米的距离优势，载具会锁定当前据点，直到该据点被占领、从候选列表消失才重新选点。

**验证状态**：字节编码自检通过；引擎编译 113+3+3=**119 行**；仓库测试 53/53。**尚未实机验证**。

## v3.5-r8 — 2026-12-04（防守方行为：暴露 DefenderCounterattack 开关）

- **「人机避战」的实测真相**　r6/r7 那局的防守方数据（`runtime_43140`，67 名防守 AI）显示：
  - 被观察为“在后面避战”的那批 AI，**实际就站在模组指定的防守点上**（`defender_pressure distance` 仅 2–17 米），但该处 `enemies=0`；
  - 同一时刻 **36 名防守 AI 堆在 `goal=10` 的空点**（无敌人），而交火发生在 `goal=11` 一侧；
  - 底层机制：`sub_1800D0CD0` 按 `progress` 与敌我数量把防守目标点插值到 `目标*v45 + 基点*(1-v45)`，`v45` 取 `1.0 / 0.55 / 0.35 / 0.18`（默认 1.0）。日志里 96.8% 的样本 `progress=100`，因此不是插值系数的问题，而是**防守目标点本身被指到了交火区之外**。
- **不修改行为，只暴露开关**　模组自带 `[Bots] DefenderCounterattack`（默认 1，代码里 `sub_18009E360("Bots","DefenderCounterattack",1,config.txt)`）。关掉后模组自带的防守站位系统整段停用，防守行为交回原生 AI。控制台的 `[Bots]` 子开关由 20 项扩展为 **21 项**，可直接勾选/取消用于 A/B 对比。
- **测试**　`test_bot_switch_list_matches_the_module_key_table` 期望值同步更新；仓库 53/53 通过。

## v3.5-r7 — 2026-12-04（规则包补强：走廊推进端点检查）

- **实测反馈**：r6 的 6 字节补丁把凡尔登卡住事件从 **2756 次降到 701 次**（同一据点热点 689 → 176），但碉堡区仍有人机滞留。
- **原因**：`sub_1801D10A0` 实为 `hypotf`（水平距离）。原判断是「水平距离 > 7 m **或** 高度差 > 3 m → 返回当前点，否则沿路径**向前推进最多 44 m** 并返回那个远端点」。r6 只拦住了「当前点」过高的情况；**被推进出来的 44 米外远端点**（碉堡屋顶）仍会作为 gate 下发，此时人机脚下这个路径点本身是正常的。
- **补强（同一规则包，合计 3 条补丁行）**：
  - 新增挂钩 `0xD09C7`（`48 8B 05 1A D2 AD 00` → `E9 E8 74 15 00 90 90`），跳转到 `.text` 尾部的 40 字节洞穴；
  - 洞穴逻辑：`point.y - bot.y > 3.0f` → 走函数已有的拒绝路径（清空目标并返回 0，交回原生导航）；否则恢复被覆盖的 `mov rax, cs:qword_180BADBE8` 并跳回 `0xD09CE`；
  - 用到的既有地址：3.0f @`0x229108`、ctx 全局 @`0xBADBE8`、拒绝路径 @`0xD0B1D`、返回点 @`0xD09CE`。
- **验证**：手写 x86-64 编码逐条解码校验（movss/subss/comiss/ja/mov/jmp 的目标地址全部一致）；引擎编译后补丁表 **116 行**（113 + 3）；仓库测试 53/53。**尚未实机验证**。

## v3.5-r6 — 2026-12-04（113 条基线不变，新增 1 条可选规则包）

- **新增可选规则包：走廊目标·屋顶不可达修正**（`files/extensions/corridor_roof_guard.json`，勾选后补丁表 113 → 114 行）
  - 现象：凡尔登行动中进攻方 30 名 AI 挤在约 `(-200,80,-224)` 的碉堡区，最久滞留 1838 秒；翻越报成功 3379 次却无位移。
  - 根因（IDA 逆向 + 进程内存取证）：走廊路径网格每格存 6 层高度（碉堡格 = `[85.23, 80.26, 0, 0, 0, 0]`，屋顶/堡内）；路径点直接引用某一层，gate 因此指向屋顶。`sub_1800B4EE0` 本有「目标点与人机高度差 > 3 米则不推进」的保护，但保护触发时**仍返回当前 cursor 那个不可达点**，于是人机被钉在原地反复翻越。
  - 修正：把该分支的返回目标改为函数已有的 `return -1` 路径（无目标），让该 tick 交回原生导航；时间超限分支保持不变。补丁为单条 6 字节跳转重定向（`0xB4FA9: 0F 87 01 01 00 00 → 0F 87 67 FF FF FF`）。
  - 适用与风险：面向存在多层建筑（屋顶被网格判为可走）的地图；属于启发式修正，未改变路径生成数据本身，**尚未实机验证**。回退只需取消勾选该规则包并重新部署。
- **研究工件**：`tools/scan_corridor_gate.py`（只读内存扫描器）与修正过 PE 节表的镜像 `bf1bot_fixed.bin` 支持后续继续分析；IDA 需把 `PointerToRawData` 改为 `VirtualAddress` 才能正确读取内存镜像。

## v3.5-r5 — 2026-12-03（补丁表不变，113 条）

- **新增：凡尔登行动末区出生点修正的启动选项**　「部署与备份 → 启动选项」新增一个开关，勾选后「启动游戏」会带上 `-dataPath "ModData/BF1Bot-Frontline"`，加载 `Frosty/Mods/BF1-Verdun-Frontline.fbmod`。
  - 该资源由上游分析交付：只移动**凡尔登行动第三战区的四个 `AlternateSpawnEntityData` 后场备用出生点**到实战日志中步兵真实走过的位置，不改通用寻路、速度与攻击性，也不影响其它地图。原始对局 `reports\runtime_47180.log` 中 44 号 AI 到第 44 次脱困仍停在约 `(180,110,-323)`、每次只移动约 1.3 米。
  - 启动入口改为显式开关而不是隐式判断：`engine.frontline_profile()` 校验 `ModData/BF1Bot-Frontline/Patch/{mods.json,layout.toc}` 且方案里含 `BF1 Verdun Frontline Spawns`；`engine.launch_args(game, frontline)` 未就绪时抛出带操作指引的错误，就绪时返回 `-dataPath`。开关状态保存在 `gui/.gui_state.json`（与记忆的游戏目录同一文件）。
  - 新增 `GET/POST /api/launch-options`；界面「启动选项」卡片显示「方案：已就绪 / 缺失」与缺失原因。
  - **验收口径**（未完成实机复打）：取新 PID 的 `reports\runtime_<pid>.log`，确认进的是凡尔登末区、后方出生点不再落在旧坐标，且同一存活步兵能持续靠近当前攻防点或开始有效交火；要区分「已死亡 / 撤退 / 支援 / 炮位 / 移动中卡住」。资源导出成功不等于全图行为已修复。
- **测试**　新增 `tests/test_launch_args.py`（方案缺失报错、方案不含修正项不选中、就绪返回 `-dataPath`、缺 `layout.toc` 不算就绪、精英兵入口恒空）；仓库套件 53/53 与三个随包脚本测试全部通过。

## v3.5-r4 / 12.4 优化版 — 2026-12-03（补丁表不变，113 条）

本版以 **v3.5-r3 发布包**为唯一基线重做，目标是「少改、可验证、界面不乱」。三项改进 + 一项致命功能的移除。

### 新增：完整中文装备目录（禁用清单重做）

- 随包新增数据文件 `gui/data/class_equipment.json`（33 KB）：**150 条主/副武器变体 + 38 种道具与手雷**，每条为 `{id, name_cn, short}`，覆盖四个兵种的 `primary`/`sidearms`/`gadgets` 与通用 `sidearms`/`grenades`。
- 新增接口 `GET /api/equipment`；前端「禁用清单」多出 **「变体（精确）」** 分组（148 项，中文名带兵种前缀），「禁用 AI 道具」由 9 项固定清单扩展为 突击/医疗/支援/侦察/手雷 五个目录分组，原有 9 个整类条目保留在「常用（整类）」。
- 写入格式不变：仍是 `[rules] banned_weapons` / `banned_gadgets` 逗号分隔的资源 ID，**代理侧零改动**；上限仍为 256 / 64。
- 数据来源：`siilm/battlefield-director`（MIT，其版权行标注本项目贡献者）与 `bili-22/BF1.ServerAdminTools` 的武器数据整理。
- 测试：`tests/test_equipment_catalog.py`（全部 ID 合法、原样写入、自由文本仍可填、上限仍生效）。

### 新增：原版离线模组导入 + 首次纯净备份

- `engine.import_offline_mod(zip, game_dir)` + `POST /api/game-dir/import-mod`：「部署与备份」页新增导入卡片，可选 `BF1BOT_3779779_Pre-Alpha_v0.3.zip` 直接安装。
- 校验：必须含 `BF1OFFLINE.exe`、`2042LSX.dll` 与 ≥1 MB 的 `dinput8.dll`；拒绝 `..` 路径穿越、非 zip、超大包；解压后把模组 `dinput8.dll` 改名为 `bf1bot.dll`。
- `ensure_vanilla_backup()`：首次写入前把 `dinput8.dll`/`bf1bot.dll`/补丁表/各 ini **快照到 `bf1bot_vanilla_backup\`**，只创建一次、不覆盖；刻意排除 `config.txt`（含账号密码）与 208 MB 的 `BF1OFFLINE.exe`。`GET /api/game-dir/vanilla` 供界面显示状态。
- 测试：`tests/test_deploy_import.py`（导入+改名、纯净备份早于导入、只建一次、缺标记包被拒、路径穿越被拒）。

### 新增：桌面窗口模式

- `server.py` 新增 `--app`：调用 Edge / Chrome 的 `--app=<url> --window-size=1380,880`，找不到浏览器时回退默认浏览器；`_open_app_window()` 按 `PROGRAMFILES(X86)`/`PROGRAMFILES` 探测。
- `参数控制台.bat`、`gui/launch_gui.bat`、`gui/launch_gui.ps1` 默认带 `--app`；删掉该参数即回到浏览器模式。

### 移除：精英兵部署（致命问题）

- **现象**：开启精英兵后人机局会在过场动画阶段被踢回主界面（`sparta_battle_started` 后 1.7–2.5 秒卸图、整局无 `native_round_phase`）；只开人机侧也会让部署界面停在「足够玩家就绪后开始回合」——回合在跑，但任何兵种都无法部署、聊天发不出去、换边点不动。
- **根因**：`BF1-Bot-Elite-Deploy.fbmod` 改写前端 `levels/frontend/soldierpresentationsublevel_networkregistry_win32`（部署界面的兵种注册表）；导出工具 `tools/elite_deploy/BF1EliteDeploy.cs` 正是批量修改 `NetworkRegistryAsset`。
- **处理**：schema 不再暴露 `elite_kits`；前端删除精英兵卡片、导航副标题、`elite_classes` 控件与相关样式；`_pin_elite()` 把 `enabled`/`player_enabled` 钉死为关闭；部署时强制写回 `enabled=0`/`player_enabled=0`；`elite_launch_args()` 恒返回空串（不再拼接 `-dataPath`）。
- **保留**：`Frosty/Mods/` 下的资源文件仅作留存，说明文档已标注「请勿手动启用」。

### 验证

- `python -m unittest discover -s tests` **53/53 通过**（含改写后的两条精英兵下线用例）；发布包内另有两个随包可跑的脚本测试；已实机确认正常开局与连续换边。

## v3.5-r3 — 2026-12-03（补丁表不变，113 条）

- **新增：控制台调行动模式兵力**　「对局设置 → 行动模式兵力」读写原模组 `config.txt` 的 `[Operations]`。据运行期解密镜像反汇编确认：键为 `InitialTickets`/`Battalion2..4Tickets`/`SectorMinimumTickets`/`RetreatKillTickets`，读取函数以 `-1` 为默认，只接受 `-1` 或 `1–65535`（后两项为 `-1` 或 `0–65535`），其余值回落 `-1`。控制台取值域与之一致。
- **实测确认**　设 `InitialTickets=800`、`Battalion2Tickets=500` 后启动游戏，模组日志 `reports\runtime_<pid>.log` 输出 `offline_operations_tickets initial=800 battalion2=500 battalion3=-1 …`。
- **修正：人机数量与对局模式的写入位置**　控制台原先写 `config.txt` 根级的 `bots=`/`mode=`，模组并不读取（日志实测：根级 `bots=63 mode=Breakthrough0` 时模组读到 `bots=0 mode=Conquest0`）。现改为：
  - 人机数量写 `[Bots] Count`（旧文件里的根级 `bots=` 只作为迁移提示读取）；
  - `[Bots]` 子开关由 5 项补齐为模组实际分发的 **20 项**（`Loadout`/`Spawn`/`Simulate`/`Navigate`/`Combat`/`Support`/`Grenades`/`Vehicles`/`VehicleDeploy`/`VehicleDrive`/`Aircraft`/`AircraftCombat`/`Cavalry`/`WaterTransport`/`Mortars`/`Behemoths`/`RandomClassRanks`/`GeometryProbe`/`VehicleProbe`/`BayonetCharge`）；
  - 对局模式改为写游戏目录的 `MapList.txt`（模组内不存在 `[Match]` 段；`MapList` 只出现在 `BF1OFFLINE.exe` 中），部署时逐行只替换模式字段并纳入备份/回滚。
- **AI 道具禁用改为逐项勾选**　按需求把「禁止 AI 携带其它道具」的总开关改为**逐项名单** `[rules] banned_gadgets`（最多 64 项），匹配规则与 `banned_weapons` 相同（型号目录名或变体资源名），但只作用于槽位 ≥2 的候选，与主/副武器名单互不影响。
  - 代理侧：两份名单共用 `path_in_list()`；`plan_is_bot` 由类选择钩子按 AI 身份号（`player+0x38`，前缀 `0x42463144`）判定，只用受保护的 `ReadProcessMemory`，玩家配装不受影响。
  - 控制台清单只收录**已从模组二进制核实**的名字：`Syringe`/`MedicBag`/`Bandages`/`AmmoBag`/`AmmoPouch`/`AmmoCrate`/`Mortar`/`FlareGun`/`TripWire`（依据槽位 2 分类串 `Syringe,AmmoBag,AmmoPouch,AmmoCrate,FlareGun`、槽位 5 分类串 `Bandages,MedicBag,AmmoCrate,TripWire`，以及迫击炮完整路径 `Gameplay/Gadgets/Support/Mortar/U_Mortar_HE`）；其余道具用「自定义道具 ID」填写。
- **兼容性**　`gui/logging_sys.py` 不再使用 3.11 才有的 `datetime.UTC`，改用 `datetime.timezone.utc`（输出格式不变），已在 **Python 3.10.11** 实测启动；`gui/server.py` 增加版本闸，低于 3.10 时打印一行中文提示后退出。
- **修正：换边失败后的名册撤回**　`finish_team_request()` 原先把两次 `assign_team_bot()` 的返回值丢弃，随后立刻把请求清零：一旦 setter 拒绝（bot 状态已变、索引漂移、服务器正在 tick），目标队会**永久多出一个 AI**，模块的逐 bot 队伍表 `p1_mod+0xbb23f0` 与实际背离，而且没有任何日志。日志里的 `p1_team admission=released … physical_remove=0` 正是这条撤回路径；`runtime_44108` 在换边被拒 6 秒后无 EOR 直接卸图，`runtime_23672` 同样失败却继续打了 49 秒，符合「偶发、不必然」的表现。
  现改为**逐项验收 + 独立重试单**：未被接受时不清零，由名册 tick 重试；原生命册路径停摆（`0x7ee01e`）时由每秒一次的诊断 tick 继续驱动；越过 4×`TEAM_TIMEOUT_MS` 后放弃，并用 `sync_bot_index()` 把逐 bot 队伍表同步成实际队伍；换图/离开时清空重试单。新增日志 `rollback_done`/`rollback_deferred`/`rollback_abandoned`/`rollback_busy`。
  合成测试覆盖两种情形：setter 拒绝一次后由后续 tick 恢复；setter 持续拒绝时到期放弃并同步队伍表。**反向验证**：把撤回改回旧写法（丢弃返回值），第一个用例断言失败，确认测试有效。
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
