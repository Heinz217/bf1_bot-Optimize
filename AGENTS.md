# AGENTS.md

BF1BOT AI Patch 是面向 Windows x64 的 Public Beta 开源项目，适配上游 `BF1BOT_3779779 Pre-Alpha v0.3`。

根目录 `AGENTS.md` 是仓库**唯一** AI 代理工作指引，禁止另建 `agent.md` 或其他分身指引文件。所有操作以用户当次授权和明确任务范围为准。

---

## 1. 版本与发行红线

- **唯一发行号来源**：根目录 [`VERSION`](VERSION) 仅含一行无 `v` 前缀的 ASCII SemVer（例如 `0.4.2-beta.1`），是所有组件、GUI、日志、资源导出和打包的唯一项目发行号。
- **不擅自改号**：普通开发与修 bug 不修改 `VERSION`；版本推进严格按 [docs/版本管理与发行.md](docs/版本管理与发行.md) 与 [docs/CHANGELOG.md](docs/CHANGELOG.md) 执行（`0.x` 引入新功能递增 MINOR，同轮小修递增 `beta.N`）。
- **独立元数据边界**（严禁互相混用）：

| 维度 | 含义 / 当前口径 | 来源 |
| :--- | :--- | :--- |
| 项目发行号 | SemVer 2.0.0（无 `v`）；标签为 `v<VERSION>` | 根目录 `VERSION` |
| 上游模组 | `BF1BOT_3779779 Pre-Alpha v0.3`（闭源，不入库） | 外部前置 |
| 补丁基线 | `v3.5`（113 条基础热补丁） | `patches/bf1bot_patches.txt` |
| 扩展与默认条数 | 默认含走廊 3 条共 116 条，全选共 119 条 | `patches/extensions/*.json` |
| 配置格式 | `config_schema=1` | `gui/release_version.py` |
| 构建指纹 | Git Commit SHA + `dirty` 状态 | 构建时写入 `manifest.json` |

- **严格禁止**：
  - 禁止通过 `release/VERSION.txt`、`gui/VERSION` 或组件硬编码常量再次维护发行号。
  - 禁止从分支名、GitHub Latest 或历史 `3.x` / `12.x` 标签推断当前版本。
  - 禁止编写新脚本绕过正式打包器 `tools/pack_release.py`。
- **标签与远端授权**：
  - 保持根文件名 `VERSION`、打包器 `tools/pack_release.py` 和标签格式 `v<VERSION>`；正式发行包必须来自干净且对应标签的提交。
  - 历史标签、历史附件与历史 Release 原样保留，不得删除或覆盖。
  - **未经维护者针对远端的明确授权，禁止推送（`git push`）、新建/修改 Release 或变更既有 Release 的 Latest / Pre-release 状态。**

---

## 2. 工作区与验证规范

- **改动前必检**：先运行 `git branch --show-current` 与 `git status --short`，尊重已有未提交修改和协作者代码，不覆盖他人工作。
- **按范围验证**：
  - 常规改动：`py -3 -m unittest discover -s tests -q`
  - 涉及版本、配置、发布脚本或打包清单：`py -3 tools/pack_release.py --check`
  - 正式归档验收：按 [docs/版本管理与发行.md](docs/版本管理与发行.md) 运行 `--verify` 与 `tools/run_pack_tests.py`
- **诚实区分验证口径**：明确区分「编译 / 单元测试 / 离线模拟」与「《战地 1》完整客户端实机验证」。程序研究样本不含游戏地图，不得据此声称实机通过。

---

## 3. 仓库结构与文档分工

### 目录速览
- `proxy/`：C + 汇编代理加载器源码、构建脚本与原生夹具测试（`proxy/tests/`）
- `gui/`：零依赖本地 Web 配置台（后端、前端、预设、装备目录与脱敏日志）
- `patches/`：113 条基础热补丁表、默认 INI、附加规则包（`extensions/`）与逆向笔记
- `release/`：随发行包交付的一键安装、卸载、更新、启动脚本与纯文本说明
- `tools/`：正式打包器（`pack_release.py`）、打包回归测试、日志分析与 Frosty 插件源码
- `tests/`：Python 自动化测试套件

### 仓库卫生
- 仓库仅存放项目源码、规则配置与文档；**发行包（`.zip`）、二进制产物（`.dll`/`.exe`）、内存转储、个人日志和局部测试材料一律放在仓库外**。
- 随包交付文件（尤其是 `release/` 与 `patches/`）严禁出现本机路径（如 `C:\Users\...`、`C:\msys64\...`、`SteamLibrary`）或个人邮箱。

### 文档职责
- [README.md](README.md)：面向用户，提供项目定位、安装/更新、使用说明、编译步骤与代理钩子技术概览；开发排查与验收流水不堆进 README。
- [CONTRIBUTING.md](CONTRIBUTING.md)：面向贡献者与协作者，含提报规范、开发验证以及**标准 Release 说明格式**。
- [docs/版本管理与发行.md](docs/版本管理与发行.md)：版本规则与 Windows 本地手动发行的唯一操作手册。
- [docs/CHANGELOG.md](docs/CHANGELOG.md)：凡有用户可感知的改动，均须更新 `Unreleased` 小节。
- [docs/GUI使用说明.md](docs/GUI使用说明.md) / [docs/实验功能说明.md](docs/实验功能说明.md)：配置台操作与实验功能专题文档。
- [release/新手请先看.txt](release/新手请先看.txt) / [release/安装与回退说明.txt](release/安装与回退说明.txt)：随包交付的纯文本说明，**必须保持 UTF-8 BOM + CRLF**。
