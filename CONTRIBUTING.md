# 参与贡献（Contributing）

感谢关注 **BF1BOT AI Patch**！本项目是面向 Windows x64、适配上游 `BF1BOT_3779779 Pre-Alpha v0.3` 的 **Public Beta** 开源项目。

- 项目介绍、安装使用、代理钩子概览与编译入口见 [README.md](README.md)
- 版本治理与手动发行流程见 [docs/版本管理与发行.md](docs/版本管理与发行.md)
- AI 代理协作规范见 [AGENTS.md](AGENTS.md)

---

## 1. 反馈问题与提交建议

请使用问题模板 [.github/ISSUE_TEMPLATE/bug_report.md](.github/ISSUE_TEMPLATE/bug_report.md)，尽量提供以下信息以便快速复现：

1. **版本与构建指纹**：发行版本号与 `git_commit`（可在配置台页头、脱敏诊断导出或发行包根目录 `manifest.json` 中查看）。
2. **对局环境**：地图、游戏模式、人机数量（`!setbot N`）以及启用的配置/附加规则/实验开关。
3. **复现步骤**：按时间顺序描述操作、预期行为与实际表现，并说明复现频率。
4. **日志附件**　反馈故障时请优先使用 `一键打包日志.bat` 的默认完整模式，确保大日志保留全文便于排查（仅在需缩减体积时改选精简模式保留首尾），即便游戏从未成功启动也可收集现有资料。工具全程在本地脱敏压缩，完成后请手动将压缩包与故障时间一并提供给维护者。
   - 较早的补丁包可手动附上同一局的 `bf1bot_patch.log` 或 `%TEMP%\BF1BOT-<PID>-patch.log`，以及 `reports/runtime_<PID>.log`。
   - 分享前请清理日志中的个人路径与隐私信息，**不要将日志或测试包提交到仓库**。
   - 若仅使用无地图的程序研究样本测试，请在反馈或 PR 中明确写明「仅编译 / 模拟验证，未完整实机」。

---

## 2. 源码入口

按贡献方向定位对应目录即可，无需一次通读全部文件：

| 目录 / 文件 | 职责 |
| :--- | :--- |
| `gui/` | 本地 Web 配置台（`engine.py`、`server.py`、`logging_sys.py`、`static/`、`data/class_equipment.json`） |
| `proxy/` | 开源 `dinput8.dll` 代理加载器源码（C / 汇编 / `dinput8.def` / `build.ps1`）及原生夹具测试（`proxy/tests/`） |
| `patches/` | 113 条基础热补丁表（`bf1bot_patches.txt`）、默认 INI 与可选扩展规则包（`extensions/*.json`） |
| `tools/` | 正式打包器（`pack_release.py`）、打包回归测试（`run_pack_tests.py`）、日志分析与 Frosty 插件（`conquest/`、`elite_deploy/`） |
| `release/` | 随发行包交付的一键安装、卸载、更新、启动脚本及纯文本说明 |
| `tests/` | Python 自动化单元测试套件 |
| `docs/` | 用户手册、实验功能说明、版本管理手册、变更记录与历史逆向归档 |

---

## 3. 本地开发、编译与验证

### 3.1 Python 自动化测试（要求 Python 3.10+）

在仓库根目录执行：

```powershell
# 运行全量单元测试
py -3 -m unittest discover -s tests -q

# 校验 VERSION、补丁基线/扩展计数与工作区发行元数据
py -3 tools/pack_release.py --check
```

### 3.2 编译代理 DLL（Windows x64）

需要 MSYS2 UCRT64 工具链（`gcc`、`windres`、`objdump`）。建议将产物输出到仓库外目录（例如临时目录或仓库同级构建目录）：

```powershell
$dll = Join-Path $env:TEMP 'bf1bot-contrib-dinput8.dll'
powershell -NoProfile -ExecutionPolicy Bypass -File .\proxy\build.ps1 -Out $dll
```

### 3.3 编译 Frosty 插件（涉及征服胜分或精英兵导出时）

需准备 Frosty Editor 1.0.6.3 SDK 与 64 位 `.NET Framework` 编译器，输出同样放在仓库外：

```powershell
$outDir = Join-Path $env:TEMP 'bf1bot-frosty-build'
.\tools\conquest\build.ps1 -FrostyDirectory 'D:\FrostyEditor' -OutputDirectory $outDir
.\tools\elite_deploy\build.ps1 -FrostyDirectory 'D:\FrostyEditor' -OutputDirectory $outDir
```

---

## 4. 提交与 Pull Request 约定

- **保持改动聚焦**：一次提交 / PR 只解决一个明确问题，改动前先运行 `git branch --show-current` 与 `git status --short` 确认分支状态。
- **严禁入库文件**：不提交游戏本体、闭源原模组、编译产物（`.dll` / `.exe` / `.zip`）、商业游戏导出资源、转储文件或个人日志；随包文本中不得残留本机用户路径或邮箱。
- **文本编码与换行**：遵循 `.gitattributes`；`release/` 下的 `.bat` 须为 ASCII + CRLF，`.ps1`、`安装与回退说明.txt` 与 `新手请先看.txt` 须为 **UTF-8 BOM + CRLF**。
- **版本与变更记录**：
  - 日常提交**不要修改根目录 `VERSION`**，禁止新增 `release/VERSION.txt`、`gui/VERSION` 等重复版本源。
  - 有用户可感知的改动时，同步更新 [docs/CHANGELOG.md](docs/CHANGELOG.md) 的 `## [Unreleased]` 小节；`0.x` 阶段的破坏性或配置变更务必写清迁移方式。
- **交代验证口径**：在 PR 说明中列清执行的测试命令与结果，并明确区分「单元测试 / 模拟验证」与「完整客户端实机验证」，不夸大未实测范围。

---

## 5. 标准 Release 信息格式（协作者参考）

正式发行步骤（打标、打包、校验与上传）以 [docs/版本管理与发行.md](docs/版本管理与发行.md) 为准。编写 GitHub Release 页面说明时，请统一遵守以下格式规范，确保用户能够快速核对版本、校验文件、了解变更与风险边界。

### 5.1 元数据与发布设置规范

| 字段 | 规范要求 | 示例 |
| :--- | :--- | :--- |
| **Git Tag** | 格式为 `v<VERSION>`。标签须指向对应 `VERSION` 的干净提交。 | `v0.4.2-beta.1` |
| **Release 标题** | 正式标题使用 `BF1BOT AI Patch v<VERSION>`。可按需追加简短中文主题。 | `BF1BOT AI Patch v0.4.2-beta.1` |
| **Pre-release 勾选** | 含 `alpha`、`beta`、`rc` 预发布标识时勾选 `Pre-release`。无预发布标识如 `v0.4.1` 时取消勾选。 | 勾选（`v0.4.2-beta.1` 含 `beta` 标识） |
| **标准附件** | 仅上传 `tools/pack_release.py` 打包并通过 `--verify` 校验的正式 ZIP 与 `SHA256SUMS.txt`。 | `BF1BOT-AI-Patch-v0.4.2-beta.1-win-x64.zip`、`SHA256SUMS.txt` |

### 5.2 正文撰写红线

1. **区分元数据维度**：明确列出项目 SemVer、上游兼容基线（`BF1BOT_3779779 Pre-Alpha v0.3`）、补丁基线（`v3.5`，113 条）与默认部署条数（如 116 条），不要把上游版本、历史 `3.x`/`12.x` 标签或补丁基线当作本项目发行号。
2. **诚实标注验证状态**：区分「已完成完整客户端实机验证」与「仅完成编译 / 单元测试 / 模拟验证」的改动；实验功能与已知问题必须单独列出。
3. **写清校验与升级路径**：给出使用同页 `SHA256SUMS.txt` 校验整包的步骤，说明是否支持在线/本地包更新，以及旧版用户（如无更新器的旧包或历史旁线）如何迁移。
4. **保持边界声明**：注明发布包不含游戏本体及闭源原模组，仅限离线模式使用，并注明本项目含 AI 辅助开发。

### 5.3 标准 Release 说明模板（可直接复制）

````markdown
> [!WARNING]
> **当前版本为 `<正式版（Stable）/ 预发布版（alpha/beta/rc）>`，项目整体仍处于 `0.x` 公开测试阶段，功能与配置兼容仍可能调整，可能存在崩溃或行为异常。更新前请先备份现有配置，并核对同页 `SHA256SUMS.txt`。**

## 版本概览

一句话概括本版本的核心目标与定位（例如：合入 XX 功能、修复 XX 问题）。

| 项目 | 值 |
| :--- | :--- |
| 项目发行版本 | `v<VERSION>`（Public Beta / Stable） |
| 对应提交 | `<FULL_OR_SHORT_COMMIT_SHA>` |
| 适配上游模组 | `BF1BOT_3779779 Pre-Alpha v0.3`（需自行准备，本包不含） |
| 补丁基线 / 默认部署 | 基线 `v3.5`（113 条）；新安装默认 `116` 条（含走廊 3 条），全选 `119` 条 |
| 配置格式 | `config_schema=1` |
| 适用平台 | Windows x64（内置嵌入式 Python 运行时，无需预装 Python） |

---

## 主要变更（自上一版本 `v<PREV_VERSION>` 起）

### 新增
- **功能名**：简明说明用户可见效果、配置位置或开关默认值。

### 修复
- **问题名**：简明说明修复的根因与表现变化。

### 优化与变更
- **项名**：说明性能、交互、默认值或兼容性的具体变化（如涉及不兼容变更请加粗提示）。

---

## 验证状态与已知问题

### 验证口径
- **离线 / 自动化验证**：`py -3 -m unittest discover -s tests -q`、`py -3 tools/pack_release.py --verify`、`py -3 tools/run_pack_tests.py` 通过。
- **实机验证**：如实填写已实测的地图/模式与日期；若某项未完整实机，明确写「待完整客户端实机验证」。

### 已知问题与实验功能
- 列出已知未解决缺陷及默认关闭的实验功能（如人机/玩家精英兵、防守方增援等），避免误导用户。

---

## 下载与完整性校验

请从本页附件同时下载：
1. `BF1BOT-AI-Patch-v<VERSION>-win-x64.zip`
2. `SHA256SUMS.txt`

校验整包 SHA-256（PowerShell）：

```powershell
Get-FileHash .\BF1BOT-AI-Patch-v<VERSION>-win-x64.zip -Algorithm SHA256
Get-Content .\SHA256SUMS.txt
```

确认两行哈希完全一致后再完整解压（压缩包内另附 `manifest.json` 记录各文件校验与构建指纹）。

---

## 安装、升级与回退

- **首次安装**：完全退出游戏（含 `BF1OFFLINE.exe` 控制台）→ 完整解压 ZIP → 双击 `一键安装.bat`（若尚未安装原版模组，可先双击 `参数控制台.bat` 在「部署与备份」导入原版 ZIP）→ 双击 `启动离线游戏.bat`。
- **升级**：
  - 已含更新器的版本：双击 `一键检查更新.bat`，或将新包 ZIP 与同页 `SHA256SUMS.txt` 放同一目录后双击 `一键更新-本地包.bat`。
  - 旧版 / 历史旁线首次迁移：请手动下载本页完整 ZIP 与 `SHA256SUMS.txt`，核对哈希后解压运行 `一键安装.bat`（自动备份旧文件并保留自定义 INI）。
- **验证生效**：启动进局后检查游戏根目录 `bf1bot_patch.log`，确认 `patch summary: ok=116 fail=0 skipped=0`（自定义表按实际条数）、`spot_hooks installed=3`、`vehicle_hooks installed=2`、`v35_hooks installed=17`、`spot_engine ready native_active=0x153DC00`。
- **卸载与回退**：退出游戏后双击 `一键卸载还原.bat`，自动恢复原版 `dinput8.dll` 并清理补丁文件。

---

> 本发行包不含《战地 1》游戏本体及原版闭源模组（`BF1BOT_3779779 Pre-Alpha v0.3`），仅适用于离线模式研究与单机体验；本项目在 AI 辅助下编写与迭代，使用前请备份配置与存档。
````
