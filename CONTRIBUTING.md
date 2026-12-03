# 参与贡献

BF1BOT AI Patch 是面向 Windows x64 的补丁项目，适配上游 `BF1BOT_3779779 Pre-Alpha v0.3`，目前处于 Public Beta。项目用途、安装步骤、代理导出与钩子以及从源码编译说明见 [README.md](README.md)，本文件面向首次报问题或提交修复的贡献者，记录日常反馈与开发验证的基本约定。

## 反馈问题

反馈问题请先使用 [.github/ISSUE_TEMPLATE/bug_report.md](.github/ISSUE_TEMPLATE/bug_report.md)，尽量提供发行号、构建提交（可在配置台或 `manifest.json` 中查看）、地图与模式、当前设置、可复现步骤，以及预期和实际表现。

有条件时请一并附上同一局生成的 `bf1bot_patch.log` 和 `reports/runtime_<PID>.log`。分享前先检查并清理日志里的个人路径，也不要把测试材料提交到仓库。如果手头只有程序研究样本而没有地图，请在说明中注明只做过模拟或编译验证。

## 源码入口

按你的贡献内容定位相关路径即可，不需要一次通读整个仓库。

- `gui/engine.py`、`gui/server.py`、`gui/static/` 是配置台源码入口
- `proxy/` 是代理源码，`proxy/tests/` 是原生夹具
- `patches/bf1bot_patches.txt` 是实际补丁表，`gui/baseline_v35.json` 是历史补丁快照
- `tools/conquest/` 与 `tools/elite_deploy/` 是 Frosty 工具和测试
- `release/scripts/` 负责安装与回退

## 本地验证与编译

Python 源码支持 3.10+。在仓库根目录运行单元测试可直接执行下面这条 PowerShell 命令。

```powershell
py -3 -m unittest discover -s tests -q
```

需要编译 Windows 代理时，需准备 MSYS2 UCRT64 的 `gcc`、`windres` 与 `objdump`。建议把产物输出到仓库外，下面的示例会在系统临时目录生成输出文件。

```powershell
$dll = Join-Path $env:TEMP 'bf1bot-contrib-dinput8.dll'
powershell -NoProfile -ExecutionPolicy Bypass -File .\proxy\build.ps1 -Out $dll
```

涉及 Frosty 插件时，另需 Frosty Editor 1.0.6.3 SDK 与 .NET Framework 编译器。需要验证真实地图或资源表现时，则依赖完整的本地客户端。

## 提交改动

- 只提交本次相关的源码或文档，写清改动范围
- 不要上传游戏程序、商业游戏资源、从游戏导出的私有数据、大体积测试日志或个人机器上的构建产物
- 说明如何复现和验证改动，写清验证方式，并明确交代未实测的范围

## 版本号与变更记录

根目录 `VERSION` 是统一项目发行号的唯一来源，平常修 bug 不需要自行改号。避免把上游 `v0.3`、历史补丁基线 `v3.5`、配置 `schema=1`、补丁条数或提交 SHA 当作项目发行号，完整规则见 [docs/版本管理与发行.md](docs/版本管理与发行.md)。

有用户可感知改动时，请同步更新 [docs/CHANGELOG.md](docs/CHANGELOG.md) 的 `Unreleased` 小节，0.x 阶段的不兼容变化务必写清楚。
