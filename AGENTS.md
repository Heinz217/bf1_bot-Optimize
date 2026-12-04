# AGENTS.md

BF1BOT AI Patch 为 Windows x64 Public Beta。根目录 `AGENTS.md` 是唯一 AI 代理指引，不另建 `agent.md` 或分身文件。工作以用户当次授权和任务范围为准，开发者执行授权的本地操作。

## 版本与发行

- 根目录 `VERSION` 仅含一行无 `v` 的 SemVer，是所有组件、GUI、日志和打包的唯一项目发行号。
- 普通修改不自行改发行号，版本管理按 [docs/版本管理与发行.md](docs/版本管理与发行.md) 和 [docs/CHANGELOG.md](docs/CHANGELOG.md) 执行，`0.x` 大功能增 MINOR，同一轮小修递增 `beta.N`。
- 区分项目发行号、上游 `BF1BOT_3779779 Pre-Alpha v0.3`、补丁基线、扩展实际条数、配置格式和 Git SHA/dirty。
- 禁止用 `release/VERSION.txt`、`gui/VERSION` 或组件常量再维护发行号，不从分支名、GitHub Latest 或历史 `3.x`/`12.x` 标签推断版本，不得通过新脚本绕过正式打包器。
- 保持根文件名 `VERSION`、发行脚本 `tools/pack_release.py` 和标签 `v<VERSION>`，正式包须来自干净且对应标签的提交，历史标签、历史附件和历史 Release 原样保留。
- 没有维护者针对远端的明确授权，不推送、不新建 Release，也不修改既有 Release 状态或设置。

## 工作区与验证

- 改动前运行 `git branch --show-current` 与 `git status --short` 检查分支和工作区，尊重已有未提交修改和协作者功能。
- 按实际范围运行 `py -3 -m unittest discover -s tests -q`，涉及发行时再运行 `py -3 tools/pack_release.py --check` 并按发行手册验证正式归档。
- 区分编译/模拟验证与完整游戏实机，程序样本没有地图，不能据此声称实机成功。

## 仓库与文档

- 仓库只放项目源码与相关文档，发行包、转储、个人日志和局部测试材料放仓库外。
- README 面向用户，保留安装、编译和钩子技术信息，开发测试/验收材料放专门文档。
- 有用户影响的改动更新 [docs/CHANGELOG.md](docs/CHANGELOG.md)，贡献指南见 [CONTRIBUTING.md](CONTRIBUTING.md)。
