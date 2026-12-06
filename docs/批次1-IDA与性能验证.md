# 批次 1：IDA 依据与离线性能验证

本轮保持上游 `BF1BOT_3779779 Pre-Alpha v0.3` 与 v3.5 基础表不变。12 条同时计算的 1024 格测试路线中，单个模拟 tick 的节点展开峰值为：**原版 3456 → 原有时间片补丁 2016 → 本轮 1824**。三者完成同一批路线并得到相同的父节点链；这是求路工作量，不是客户端帧时间。

## 反汇编依据

使用 `ida_pro_mcp.idb_open` 的 `force_headless` 打开 `bf1bot_vanilla_backup/bf1bot.dll`。磁盘版受壳保护，例如 `0x6AA47` 是密文，`0x11F00B` 的磁盘槽为零。解包分析使用已有的原版运行时 `.text` 捕获，其源 DLL 与指定备份逐字节相同；在临时 PE 中按原 RVA 装载该段，并用已有 IDB 核对调用关系。下表是**解包后的 RVA**；部署时仍须对实际已加载代码做 EXPECT 检查。

| 位置 | 观察与实现决定 |
| --- | --- |
| `0x11F01E`、`0x227804`、`0x11F00B` | 原版 `F3 0F 10 0D 02 45 15 00` 读取 `0x273528` 的 `9.0f`。P2 把读取重定向至独立的 4 字节槽 `0x227804`；P4 原字节为 `83 F8 0F`，基线改为 `83 F8 28`。INI 只改已选择补丁行的替换值；禁用支援模块不会单独写入指令。 |
| `0xF63C0`、`0xF64D4`、`0x7C710` | 上游按 `person+0x1C34` 取得队伍 1/2，从当前世界的队伍表选择配装。职业表在 `kits+0x28`，表长度在行数组前 4 字节。原生规划器接收 `(bot>>1)&3`，也可返回非普通步兵职业；后者保持原判。未发现可由该队伍数字可靠推出国家阵营的常量。 |
| `0xF6A33`、`0xF6AC8`、`0xF6BD3`、`0xF7162` | 复用原有候选过滤、弹药箱优先轮次和装备回读。主/副武器对应槽 0/1，道具对应槽 2/5，投掷物位于槽 6（`0xA4010` 的读取）。偏好找不到候选时回到原生轮次；严格阵营和显式禁用同时检查已装备武器，防止上一套装备残留。 |
| `0x149A18`、`0x149A76` | 人机创建时格式化呼号，注册后读回身份。身份包含 8 字节 ID 与 24 字节名字缓冲区，最多 23 个 UTF-8 字节加终止符。名单只在启动时载入；注册、比较及真人改名仍走原有边界。 |
| `0x6A6A0` → `0x6AA47` | 原始调用点 `48 8B 05 32 5C 83 00 4D 8B C4`。命中记录使用 `0xD0` 字节栈区，原函数拷贝 `0xC6` 字节；`+0x88` 是伤害，`+0xA4` 是标志，`+0xB0` 的来源句柄解析攻击者，`+0xB8` 是记分归属而非受害玩家。调用点相对原 RSP 的 `+0xC0/+0x98` 是攻/受人机索引，`+0xC8/+0xE0` 是已解析攻击玩家/受击士兵。索引 `-1` 不等于真人：攻击方核验本地身份，受击方核对名册身份和 `player+0x1D18` 士兵指针。 |

旧 `soldier_damage_percent` 先作用于士兵伤害，随后按身份乘玩家输出、玩家承伤或人机互伤倍率。无法归属的来源不冒充本地玩家。该回调只围绕原始伤害应用读取当前 HP，没有权威最大 HP 的初始化、复制或重生同步点；因此提供承伤倍率，不写玩家最大生命。

阵营是这份游戏装备表的筛选规则：优先采用一战主要使用方，多方使用或难以归属的型号放入共用池，不把生产国自动等同于作战方。例如墨西哥设计的蒙德拉贡步枪按德国航空部队的使用归入同盟国。[历史来源](https://www.americanrifleman.org/content/the-mysterious-mondragon-mexico-s-unique-self-loading-military-rifle/)；更新目录后运行 `py -3 tools/export_weapon_factions.py` 重建紧凑表，表的一致性校验见 `tests/test_batch1.py`。

## 卡顿审计与核心选择

- **模拟线程**：`0x148BD0` 推进 `mod+0xCB08F8` 的 tick，`0x148DE0` 是名册更新点。`0x66E60` 扫描/筛选候选，`0x80780` 是几何射线查询，`0xE6E0F` 调用 `0x120E0` 执行寻路。没有证据支持把主回调视为独立的固定 60 Hz 线程，因此不降低它的优先级，也不跳过视线、射线或目标检查。
- **寻路**：原调用的节点预算是 2048；原生搜索每 32 次弹出节点才看时钟，堆留到下一次更新，300 tick 过期。时间预算已缩短且负载达到八个满块时，对年龄不足 150 tick 的请求再限制为每轮最多 64 次弹出。孤立路线仍用原额度，临近过期不再限额。1024 格长路线单独计算或排在 12 条相邻短路线之后均用 4 个模拟 tick，排在 96 条之后用 8 个。
- **日志与锁**：上游 `0xC57E0` 在调用线程格式化消息，随后持锁写约 4 MiB 环形缓冲；`0x14BCF0` 的后台线程分块取出并在锁外刷盘。没有再给原生记录路径加锁。代理原先在守军增援写锁内打开日志；现只入队，后台取出后才写文件。夹具连续提交 130 条事件，前台写盘为零，后台保留 128 条并报告 2 条溢出。
- **线程**：原版间接调用 `CreateThread`（IAT `0x228148`）；识别出日志写线程 `0x14BCF0`、本地存档写线程 `0x149DC0`、可选诊断线程 `0x11BC60` 和启动任务 `0x1E6C0`。启动快照仅调整本进程中入口地址和字节均匹配的在运行写线程，以及代理自己的 watchdog；不接管后续短生命周期线程。
- **核心**：`auto/soft` 动态查询 Windows CPU Sets，用 L3 大小差或核心能效等级选择集合；同构、已限核、多处理器组、不完整映射或 API 不可用时不改进程核心选择。`force` 才对选定核心设置硬亲和性。进程默认 CPU Sets 是 Windows 调度机制，不保证每个溢出线程都会迁移；`off` 不改核心选择。计时精度和节能节流是独立开关。[Microsoft：CPU Sets](https://learn.microsoft.com/en-us/windows/win32/procthread/cpu-sets)

同地图、模式、人数下，比较 `bf1bot_patch.log` 的 `perf_topology`（实际选择）、`ai_tick_interval`（样本数、均值、最大值、超过 50 ms 的次数）和 `perf_stats`（每 16 次原生寻路调用计时 1 次，输出 `path_samples/path_mean_us`）。约每 30 秒由后台输出；跳过同 tick、地图切换和不连续 tick。渲染帧时间须用完整客户端另测。

## 改动文件索引

- 配置台：`gui/engine.py`、`gui/server.py`、`gui/static/{index.html,app.js,styles.css}`、`gui/presets/*.json`、`gui/data/{class_equipment.json,multiplayer_names.txt}`。日志采集白名单在 `release/scripts/diagnostics_context.py`，随包资源清单在 `tools/pack_release.py`。
- 原生代理：`patches/bf1bot_tweaks.ini`、`proxy/{proxy.c,repair.S,loadout_rules.inc,faction_families.inc,player_priority.inc,respawn_observer.inc,defender_relief.inc}`。装备数据导出入口为 `tools/export_weapon_factions.py`。
- 测试：`proxy/tests/{bot_names.c,soldier_damage.c,gameplay_frames.c,core_scheduling.c,infantry_path_budget.c,run_native.py}`；`dumpwork/test_topology.c` 保留原入口。控制台及隐私测试在 `tests/{test_batch1.py,test_gui_backend.py,test_gui_config_source.py,test_diagnostics_context.py,gui_connection.cjs}`。
- 使用说明：`README.md`、`docs/GUI使用说明.md`、`docs/实验功能说明.md`、`docs/CHANGELOG.md` 与本文。

## 离线复现

在仓库根目录运行；`BF1_TEST_RVA` 指向按 RVA 排列、保留原版指令和常量的解包 **模组镜像**，`BF1_TEST_OFFLINE_PE` 指向解包的 **离线引擎 PE**。这两个本地研究输入不入库。`gcc` 使用构建代理的 MinGW-w64 工具链，测试可执行文件自动写入并清理临时目录。

```powershell
powershell -ExecutionPolicy Bypass -File proxy/build.ps1
py -3 proxy/tests/run_native.py "$env:BF1_TEST_RVA" "$env:BF1_TEST_OFFLINE_PE"
py -3 -m unittest discover -s tests -q
node --test tests/gui_connection.cjs
py -3 tools/pack_release.py --check
```

原生夹具覆盖真实命中调用、配装候选/回读、姓名注册/回读、支援参数、CPU Sets 本进程回读、计时请求释放、AI 间隔统计和求路完成条件。GUI 的部署、回滚、编码与隐私测试均使用临时游戏目录。此轮没有启动《战地 1》客户端，也没有实机 FPS 或帧时间结论。
