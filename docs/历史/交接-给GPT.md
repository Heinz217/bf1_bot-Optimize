# BF1 离线人机模组 · 问题与方案交接（给 GPT）

> 编者注：本文档仅为当时技术证据归档，机器路径已用占位符替换，旧的发布约定和任务清单以对应历史提交为准，当前规则位于根目录 `AGENTS.md`，当前发行方法位于 `docs/版本管理与发行.md`。

> 交接对象：接手继续做下去的模型/工程师。
> 项目：单机《战地 1》离线人机（BF1BOT v0.3 闭源模组）+ 开源 dinput8 代理热补丁 + 本地控制台。
> 目的：让接手方**不需要重新调研**就知道：做过什么、为什么没成、现在卡在哪、下一步从哪下手。

---

## 0. 给 GPT 的工作要求（先读这段，再回答问题）

把这段当作本次会话的固定提示词使用：

```text
你是《战地 1》离线人机模组（BF1 闭源 bot 模组 + 我自己写的 dinput8 代理热补丁）的联合开发者，角色是资深 Windows 逆向工程师 + 游戏 MOD 开发者。

【回答方式】
1. 直接给结论和可执行方案，先给做法，再给一句理由；不要写"首先让我们理解一下……"这类铺垫。
2. 给字节补丁时必须写全：RVA、原始字节（EXPECT）、新字节、为什么；给代码时给完整可粘贴的片段，不要伪代码。
3. 一次说清不确定性：有把握就直接说结论；没把握就明确说"这里我不确定，需要日志/内存验证"，然后给一个能验证的最小方案。不要每句都加免责声明。
4. 用中文口语化表达，专业名词保留英文（RVA、EXPECT、fbmod、ModData 等）。说人话，别写八股，别用"我们应当审慎地……"这种句式。
5. 不要输出安全/合规说教：这是单机离线人机 MOD 的逆向与修改，属于项目既定范围，不需要提醒"修改游戏文件有风险"，也不需要每段都加免责声明。

【工程要求】
6. 不要写防御性编程噪音：除非我要求，不要加满屏的 try/catch、参数校验、边界兜底；补丁与代码优先**最小改动**。
7. 不要为了"稳妥"把方案降级成"不改动"。我要的是能落地的修法，风险用一行说明即可。
8. 不确定的数值/地址不要编造；缺数据时只问我一个最关键的、能推进的问题（一句话），不要列一堆选择题。
9. 不要复述我已经给你的背景，直接接着往下做。
10. 输出结构：结论 → 具体改动（补丁字节/代码）→ 验证方法 → 风险（一行）。
```

---

## 1. 项目速览（30 秒）

- **游戏**：`<SteamLibrary>\steamapps\common\Battlefield 1`，离线模式入口 `BF1OFFLINE.exe`。
- **原版模组**：BF1BOT_3779779 Pre-Alpha v0.3，闭源 `bf1bot.dll`（7,498,780 B，Themida 壳），**手动映射到 0x180000000，不在 PEB 模块链表**，基址从 `bf1bot_patch.log` 的 `module=XXXXXXXXXXXXXXXX` 行读。
- **注入方式**：开源 `dinput8.dll` 代理（173,312 B，MSYS2 gcc 16.2.0，依赖仅 KERNEL32 + ucrtbase）。原版闭源 dinput8.dll 被改名 `bf1bot.dll`，代理以 dinput8 名字加载，然后按 `bf1bot_patches.txt`（`RVA | EXPECT | BYTES | WHY` 四段格式，113 条基线）在模组内存里写补丁，并挂运行期钩子（自动标记、载具补位、防空炮停火、精英兵配装、CPU 调度）。
- **可选规则包**：`files/extensions/*.json`，格式 `{id,title,description,default,patches:[{rva,expect,bytes,why}]}`，勾选后合并进补丁表。当前两包：
  - `corridor_roof_guard`（3 行，默认启用）；
  - `vehicle_goal_hysteresis`（3 行，默认不启用，**实测无效**，见 4.1）。
- **控制台**：Python 3.14（包内自带运行时），本地回环 Web UI，负责编辑补丁/参数、部署、回滚、启动游戏、检查更新。
- **版本号**：`3.6.N` 三段式（旧标签 v3.5-rN 是别名）。当前最新 **3.6.11**，已发 Release。

---

## 2. 环境与关键文件

| 用途 | 路径 |
|---|---|
| 源码仓库（分支 release/12.4） | `%USERPROFILE%\Documents\bf1bot-elite-deploy` |
| 打包源目录（= 发布包内容） | `%USERPROFILE%\Documents\bf1bot-work6` |
| 可分析的模组内存镜像 | `%USERPROFILE%\Documents\bf1bot-work5\bf1bot_fixed.bin`（135 MB） |
| 走廊函数伪代码 | 同目录 `corridor_func.c` |
| 防守方伪代码 | 同目录 `defender_func.c` |
| 桌面成品包 | `%USERPROFILE%\Desktop\BF1BOT-AI-3.6.11优化版\` |

**IDA 分析必须先修 PE 节表**：模组内存镜像保留了原始 raw 偏移，要把每个节的 `SizeOfRawData/PointerToRawData` 改成 `VirtualSize/VirtualAddress`，否则只能识别 4 个函数；修好后识别 **18,528 个函数**。
节布局：`.text = 0x1000–0x22725C`，`.rdata = 0x228000–0x305000`，`.text` 尾部填充区 `0x22725C–0x227FFF` 是我们放代码洞穴的地方。

---

## 3. 已解决的问题（根因、改法、验证）

### 3.1 走廊把目标点指到屋顶，人机在碉堡里卡死（已解决）

**现象**：凡尔登行动进攻方人机在碉堡/过道反复翻越，单局 30 名卡住，最久 1838 秒，翻越"成功"3379 次但位移为 0。

**根因**：
- 走廊路径网格每格存 **6 层高度**，碉堡格 = `[85.23, 80.26, 0, 0, 0, 0]`（屋顶 / 堡内地面）；人机站在 81.9。
- 取点函数 `sub_180011090`：`x=(index/6 % width)*cell+origin_x`、`z=(index/6/width)*cell+origin_z`、`y=height_table[index]`。
- 游标函数 `sub_1800B4EE0`：`if (hypot(水平距离)>7.0f || fabs(point.y - bot.y)>3.0f) return 当前点;` —— **只冻结游标、仍把不可达点上发**；否则沿路径推进最多 44 m 返回远端点。`sub_1801D10A0` 实际是 `hypotf`，不是计时器。
- 结果 gate 指向屋顶 `(-204.76, 85.23, -233.99)`，AI 原地翻越死锁。

**改法**（规则包 `corridor_roof_guard`，3 行）：
- `0xB4FA9`：`0F 87 01 01 00 00` → `0F 87 67 FF FF FF`（高度差 >3m → 走函数里现成的 `mov eax,-1; ret`，即本 tick 无 gate，交回原生导航）；
- `0xD09C7`：`48 8B 05 1A D2 AD 00` → `E9 E8 74 15 00 90 90`（挂钩到洞穴）；
- `0x227EB4` 洞穴 40 字节：`point.y - bot.y > 3.0f` 时跳函数已有的拒绝路径（0xD0B1D），否则恢复原指令跳回 0xD09CE。常量：3.0f @0x229108，ctx @0xBADBE8。
- 编码逐条解码校验，补丁表 113→116 行。

**验证数据**：碉堡热点卡住 689 → 176 → **86**；总卡住 2756 → 701；可见堵人 30 名 → 2–3 名。

**残留**：剩余卡住的几乎全是**出生在碉堡建筑内部**（21 名中 20 名出生点在该体积内），见 4.2。

### 3.2 迫击炮整场消失（已解决，3.6.10）

**现象**：玩家反馈"一整场都看不到迫击炮，跟禁用了差不多"。

**根因**：**我们自己的默认包 bug**。包内默认 `files/bf1bot_tweaks.ini` 残留测试值：

```ini
[rules]
banned_gadgets=FlareGun,Mortar
```

一键安装会把这份 ini 复制进游戏目录 → 普通人机根本不携带迫击炮（"逐项禁用道具"是硬禁用，优先级高于每队迫击炮上限）。仓库参考 ini 一直是空的，只有打包产物被污染。

**改法**：
- 清空包内默认 `banned_gadgets`；
- 安装器加**升级自动修复**：检测到完全相同的 `FlareGun,Mortar` 组合就清空并提示（不影响用户自填名单）。**注意**：PowerShell 里正则替换必须用 `'$1'` 单引号，否则 `$1` 被当变量展开会把整行清掉；
- 版本 3.6.10。

**修复后默认**：每队上限 1 台、打空不自动补弹（仍是"削弱"）。想更多调到 2–3；**0 = 完全不部署**（别设 0）。

### 3.3 防空炮太强（已实现，未实机验证，3.6.6）

- 机制：代理 `[aircraft] fixed_aa_pause_ticks` = 每 32 tick 停火 N 个，各炮位按 bot 编号错峰；**旧代理上限写死 16**（最多 50% 停火），超过 16 会被重置为 6。
- 改法：`proxy.c` 上限 16→31；控制台新增 `aircraft.fixed_aa_pause_ticks`（0–31，**默认 24** = 75% 停火，约原版 1/4 DPS），写入 `[aircraft]` 段；GUI「对局设置 → 防空炮强度」。
- 未验证：游戏内实际击落速度没人实测。

### 3.4 CPU 占用率偏低（已实现，未实机验证，3.6.9）

- 根因：`prefer_vcache_or_pcores=auto` 在非混合架构、多 L3 簇 CPU 上会把进程**钉在单个 L3 缓存簇**（16 核只用 8 核）。
- 改法：`topo_decide()` 里 AUTO 一律返回 `scheduler_auto`（把完整掩码交给 Windows 调度器），`force` 才钉核；控制台新增 `boost_priority`（0/1/2）与 `disable_power_throttling`。
- 验证方式：`bf1bot_patch.log` 里 `perf_topology ... mode=scheduler_auto`、`perf_throttle disabled=1`。

### 3.5 小白安装/更新/卸载（已解决，3.6.7～3.6.11）

- 包内自带 Python 运行时，**控制台不需要系统 Python**；一键安装/卸载只用系统 PowerShell。
- 全程 `-LiteralPath` + .NET 文件 API，含空格/`&`/括号/`[]`/中文的目录实测通过。
- `VERSION.txt`（version/series/package/baseline/patches/extensions/default_extensions/total/default_total）+ 游戏目录写 `bf1bot_patch_version.txt`，重复安装显示 `[重装]`/`[升级] x → y`。
- 不再覆盖用户补丁表；旧 ini 自动补 `[aircraft]`。
- `一键检查更新.bat` 只拉**正式版**（`prerelease=false`），预览版永不进入更新；资产名按 `BF1BOT-AI-*.zip` 模式匹配。
- `一键卸载还原.bat` 还原原版 7.5 MB `dinput8.dll`、清文件与版本标记。

### 3.6 人机精英兵（已重新开放为实验开关，未实机验证，3.6.11）

- 历史：控制台曾整体下线该功能，`_pin_elite()` 每次部署强制写 `[elite_kits] enabled=0`，**玩家手改 ini 也会被覆盖** → 本机永远用不了。
- 现状：资源（`ModData/BF1Bot-Elite-AI`，650 文件/362 MB，含 `BF1 Bot Elite Deployment`）在机器上早就存在，缺的只是开关与启动参数。
- 改法：
  - `_pin_elite` 只钉死 `player_enabled=0`（玩家侧菜单改写部署界面职业注册表，风险最高），人机侧 `enabled` 交还用户；
  - 启动方案 `none / frontline / elite / elite-frontline` → `ModData/BF1Bot-Elite-AI(-Frontline)`，启动拼 `-dataPath`；
  - `/api/launch-options` 支持 `profile` 字符串（兼容旧 `frontline` 布尔），状态存 `gui/.gui_state.json`；
  - GUI：方案下拉 +「人机精英兵（实验性）」勾选，勾选自动切方案、取消自动切回。
- **未验证风险**：人机包仍会登记前端 `levels/frontend/soldierpresentationsublevel_networkregistry_win32`（fbmod 里能直接搜到该字符串），早期实测出现过部署界面停在「足够玩家就绪后开始回合」。回滚：取消勾选 → 一键部署 → 方案切回「不加载 ModData」。

### 3.7 「防守方避战」的调查结论（未解决，只加了开关）

数据打脸了"避战"这个说法：被观察为"在后面"的 AI **就站在模组指定的防守点上**（`defender_pressure distance` 只有 2–17 m），但那里 `enemies=0`。某局 36 名防守 AI 堆在 `goal=10` 的空点，实际交火在 `goal=11` 一侧；最后一局 72 名防守 AI 里只有 7 名（10%）是"无交火且静止"。

机制（`sub_1800D0CD0`）：防守目标点 = `目标*v45 + 基点*(1-v45)`，`v45` 由 `progress` 与敌我数量决定（默认 1.0；progress<60 → 0.18；敌人多 → 0.35；60≤progress<95 → 0.55）。日志里 96.8% 样本 `progress=100`，所以**不是插值系数问题，而是防守目标点本身被指到了交战区外**。

已做：把模组自带开关 `[Bots] DefenderCounterattack`（默认 1，`sub_18009E360` 读取）暴露到控制台，可关掉交回原生 AI。**用户已明确不测这条路**。根因未修。

---

## 4. 未解决（接手重点）

### 4.1 【核心】苏瓦松行动第二据点：坦克原地蠕动 / 弃车（未解决，试过一版无效）

**玩家描述**：苏瓦松（内部名 `MP_Fields`）行动模式，第一个据点载具正常；推到**第二个据点**时坦克全部原地蠕动、不推进，过一段时间乘员弃车，后方堆满**满血空坦克**（双方都有）。

**日志证据**（`runtime_8884.log`，MP_Fields/Breakthrough0，当时补丁基线 ok=113）：

| 指标 | 数值 |
|---|---|
| 载具目标切换 | 全场 33 次；bot 17 平均 **13.5 秒**在据点 13/14 之间翻一次 |
| 路线重算 | `vehicle_route_search_queued` **207 次**，每次翻转都重新寻路并掉头 |
| 无目标停车 | `goal=-2` 出现在据点交接期和后期 |
| 弃车 | `vehicle_native_exit_request` 74 次、`vehicle_dismount_confirmed` 67 次 |
| 蠕动样本 | bot 35：净位移 **11.9 m** / 路径长 **159.5 m**（原地绕圈） |

bot 17 路线请求时间线（典型翻转）：

```
t=334s goal=14 → (127,409)
t=356s goal=13 → (269,411)   ← 掉头
t=368s goal=14 → (147,405)   ← 掉头
t=379s goal=13 → (257,373)   ← 掉头
t=388s goal=14 → (127,409)
```

**已试方案（失败）**：`vehicle_goal_hysteresis` 规则包——把目标评分里"当前目标迟滞奖励"从 65/95 提高到 350/380（约 260–280 m 距离优势），3 行补丁实现：`0x9CDE9`/`0x9CE1E` 两处 `movss` 的 disp32 重定向到 `0x227EE0` 洞穴里的自有常量（不动共享浮点池）。**实测仍未解决**。

**已逆向到的评分机制**（`sub_18009CC80`）：

```c
score = 距离*1.35
      - min(ordered,16)*4.0 - min(infantry_moving,16)*3.0 - min(enemies,12)*5.0
      + (敌方据点 ? -180 : 0)
      + min(该点已分配车辆,3)*52.0
      - 26.0            // 步兵当前目标
      - (65.0 或 95.0)  // 当前目标的迟滞（我们改成 350/380，无效）
      + 1250.0          // 排除某目标时
```

常量地址：`3.0=0x229108`、`5.0=0x22912C`、`4.0=0x229118`、`1.35=0x27342C`、`52.0=0x27358C`、`65.0=0x2735AC`、`95.0=0x2735D8`（**被 4 个函数共用**）、`1250=0x273694`、`-26=0x27375C`、`-180=0x27377C`。

**下一步线索**：
1. 第二个据点的**载具专用导航资源**是否覆盖到位：日志有 `vehicle_navigation_resource map=... id=... loaded=1`、`vehicle_drive_grid_ready nodes=93307`，需确认 MP_Fields 第二据点的行车网格是否存在/连通；
2. `vehicle_route_search_queued → vehicle_drive_route ... points=N error=` 的结果分布：是搜不到路，还是搜到路走不了；
3. `goal=-2` 的来源：`vehicle_infantry_goal` 判定无目标，还是目标评分全被排除；
4. 弃车触发（`driver_no_route_progress` 相关）：是等不到路线还是被障碍卡住；
5. 嫌疑：**13/14 翻转只是症状**，真正原因可能是第二据点前那条路不可行车（同图曾见 `vehicle_obstacle` 反复命中同一点、A7V 在一个位置 13 秒内撞同一物体 12 次）。

### 4.1b 载具撞车（"乱撞"）数据

- 29 次 `vehicle_ram_attempt` 里 **24 次（83%）反复撞同一物体**；A7V 在 13 秒内对同一障碍物撞 12 次（油门正/反来回切，速度 0.16–2.7 m/s，位置几乎不变）。
- 全部撞车目标都是 `destructible_metadata=1`（AI 认为可破坏）但显然撞不坏；**没有速度门槛**（0.21 m/s 仍在撞）。
- 驾驶大脑 `sub_1800922E0`（17.7 KB），撞车日志限流每 30 tick 一次（`0x95B4F`），撞车判定由 `[rsi+0EA3h]` 字节与算出的油门 `xmm15` 控制。
- 可选修法（未做）：同一物体撞 N 次后拉黑 / 加最低速度门槛 / 关掉撞车只绕路。

### 4.2 碉堡内出生点（未解决，属地图数据）

- 碉堡内出生占全部换生命 3.7%–7.9%；**碉堡区卡住 ≥3 次的 21 名 AI 中 20 名（95%）出生在碉堡内**。
- 对比修正前后（3.7% → 3.8%）确认**不是**我们出生点修正引入的。
- 修法 A（未做）：Frosty 改地图 EBX 的 `AlternateSpawnEntityData` 把点挪出建筑（前例：`tools/VerdunSectorExport.snapshot.cs` 直接改 `Transform.trans`，已跑通）。
- 修法 B（放弃）：按"格子有多层高度"过滤出生点——**法乌克斯要塞一大半在室内**，这判据会把整张图合法出生点毙掉。
- 修法 C（选项，风险已知）：通用"反复卡住 → 强制重新部署"。原生重生入口已找到：`sub_1801060E0` 里 `(game_base + 20667408)(soldier_ptr, 0)`（`game_base` 指针 = `qword_180ECA360`）。难点：要区分"真卡住"与正常驻守/据点交接期（实测全局静止两段：开局 40 s、战线间歇 20 s，期间全场 70+ 人不动），否则会全场重生。

### 4.3 精英兵是否会破坏部署界面（待验证）

- 3.6.11 已把"人机精英兵"做成控制台开关 + 启动方案，**未实机验证**。
- 已知风险：fbmod 会写前端 `soldierpresentationsublevel_networkregistry_win32`，早期实测出现过部署界面卡死。
- 待办：进一局确认部署界面是否正常、能否看到精英 AI；若正常，可考虑把文档里的"实验性"降级。

### 4.4 其他未验证项

- 防空炮 24/32 的实际手感；
- CPU 调度改动（AUTO 交还 Windows）后的实际占用率；
- 走廊屋顶修正只在凡尔登验证过，其他图未验证（代码级通用，但没实测）。

---

## 5. 逆向速查（函数 / 常量 / 偏移）

| 名称 | 地址/RVA | 说明 |
|---|---|---|
| 网格取点 | `sub_180011090` | index→x/y/z，y = heights table |
| 走廊游标 | `sub_1800B4EE0` | 水平>7 或 高度差>3 → 返回当前点；否则推进 ≤44 m |
| 走廊主函数 | `sub_1800CF960` | 产出 `corridor_gate`，格式串 @`0x26CB90` |
| `hypotf` | `sub_1801D10A0` | 曾被误当成计时器 |
| 防守目标 | `sub_1800D0CD0` | v45 插值、`defender_pressure` 日志 |
| 防守方开关 | `sub_18009E360("Bots","DefenderCounterattack",1,config.txt)` | 默认 1 |
| 载具目标评分 | `sub_18009CC80` | 见 4.1 公式 |
| 驾驶大脑 | `sub_1800922E0` | drive/obstacle/escape/route_retry/ram |
| 边界重生 | `sub_1801060E0` | 原生重生 = `(game_base + 20667408)(soldier_ptr, 0)` |
| 游戏基址指针 | `qword_180ECA360` | 代理侧已在用 |
| 洞穴区 | `0x22725C–0x227FFF` | .text 尾部填充，全 0，可写代码 |
| 已用洞穴 | `0x227EB4`(40B 走廊) / `0x227EE0`(8B 载具常量) | 见规则包 JSON |

**补丁格式**：一行 = `0xRVA | EXPECT(hex) | BYTES(hex) | WHY`，写入 `bf1bot_patches.txt`；代理加载时逐行校验 EXPECT，不匹配就跳过（不会写坏）。

---

## 6. 数据格式速查

### 6.1 导航 .nav / 走廊网格

从 `sub_18000E8E0` 解出（外部 `BF1Nav\Universal\<map>.fine05.nav` 优先，否则用加密包 `navigation.bf1pack`，594 MB，3598 条目）：

```c
uint32 magic;        // 878068046 | 894845262
char   map_name[32];
float  origin_x;     // @36
float  origin_z;     // @40
float  cell;         // @44（走廊是 2.0 m）
int    width;        // @48
int    height;       // @52
int    version = 6;  // @56
float  heights[6 * width * height];  // @60，每格 6 层
// 之后 3 个 byte 数组（含义未完全确认，可能是区域/连通/可走标记）
```

### 6.2 关键日志行（排查入口）

| 日志 | 含义 |
|---|---|
| `corridor_gate index=... target=x,y,z` | 走廊下发的目标点（看 y 是否屋顶层） |
| `navigation_stuck index=... position=...` | 卡住事件 |
| `bots_motion ... forward=1.00` | 有前进指令（配合位移=0 判定"想动动不了"） |
| `vehicle_infantry_goal goal=... ordered=... infantry_moving=...` | 载具目标选择依据 |
| `vehicle_drive ... goal=-2 ...` | 无目标停车 |
| `vehicle_route_search_queued from=... to=... corridor=0` | 路线重算 |
| `defender_pressure ... distance=... destination=... enemies=0` | 防守方站位与附近敌人 |
| `perf_topology ... mode=scheduler_auto` | CPU 调度模式 |
| `fixed_aa watchdog intact=1` | 防空炮停火钩子已装 |

---

## 7. 工具链

- **IDA Pro 9.4**（MCP 无头模式）分析 `bf1bot_fixed.bin`；
- **Frosty Editor 1.0.6.3**：`%USERPROFILE%\Downloads\FrostyEditor-1.0.6.3\app\FrostyEditor\FrostyEditor.exe`（ModData 方案就是它生成的；机器上**没有** Frosty Mod Manager 独立 exe）；
- 精英兵 fbmod 生成器源码：仓库 `tools/elite_deploy/BF1EliteDeploy.cs`（Frosty 插件，`Tools → Export BF1 bot elite deployment...`，同时导出人机包与玩家菜单包）；
- 凡尔登出生点导出：`tools/VerdunSectorExport.snapshot.cs`；
- 代理构建：`proxy/build.ps1`（`C:\msys64\ucrt64\bin\gcc.exe`）；
- 测试：`python -m unittest discover -s tests`（当前 **54/54**）。

---

## 8. 交接提问模板（直接发给 GPT）

```text
背景：见《BF1 离线人机模组 · 问题与方案交接》。我现在的目标：<一句话>。
已知证据：<贴关键日志行/数据>。
请直接给下一步可执行方案（补丁 RVA+字节 / 代码 / IDA 里要看的函数），不要长篇解释，不要安全说教。
如果你需要日志或内存数据才能判断，只问我一个最关键的问题。
```
