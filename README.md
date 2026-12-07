# BF1BOT AI Patch

《战地 1》**MSK 离线人机模组**的非官方补丁。原版提供离线对局和人机；这个补丁改的是人机怎么推进、怎么开车，以及你受伤或缺弹时，队友会不会过来帮忙。

**[下载 v0.5.21 安装包（Windows 64 位）](https://github.com/moom1zzziii-glitch/bf1_bot-Optimize/releases/download/v0.5.21/BF1BOT-AI-Patch-v0.5.21-win-x64.zip)** · [发布说明与校验文件](https://github.com/moom1zzziii-glitch/bf1_bot-Optimize/releases/tag/v0.5.21) · [文档目录](docs/)

项目在 **v0.5.21** 结项。这是最终正式版，沿用 v0.5.2-beta.1 的玩法，不包含 0.5.3 测试改动。

## 第一次安装

你需要先有《战地 1》和原版 MSK（`BF1BOT_3779779 Pre-Alpha v0.3`）。先用原版进一张地图，确认能选出生点并部署，再退出游戏。普通人机补丁不需要另装 Python 或 Frosty。

1. 下载上面的 **win-x64.zip**，右键选「全部解压」。GitHub 上的 `Source code` 是源码，不是安装包。
2. 在解压出的文件夹里双击 **`一键安装.bat`**。如果要你选目录，就选原来启动 MSK 用的 `BF1OFFLINE.exe` 所在文件夹。
3. 看到「安装成功」后，双击 **`启动离线游戏.bat`**。以后玩就点它，不用重复安装。

**装过 0.5.3 测试包？** 先退出游戏；要保留自己调过的参数，就把游戏目录里的 `bf1bot_tweaks.ini`、`bf1bot_spot.ini` 复制到别处。用**旧包**的 `一键卸载还原.bat` 还原成功后，再安装最终版。不要把旧 DLL 或补丁表拷回来。

从带更新器的 0.4.x 或 0.5.x 公开版升级，可双击 `一键检查更新.bat`；早期 3.x、12.x 用户请手动下载完整包。下载慢可用[镜像和校验说明](docs/镜像下载与校验.md)。完整的升级、卸载步骤见[安装与回退说明](release/安装与回退说明.txt)。

## 和原版打一局，有什么不同？

| 场景 | 补丁改了什么 |
| --- | --- |
| 步兵进攻 | 人机会放弃部分够不到的目标，卡住时尝试侧移或翻越；调整了进点扔雷的时机、烟雾遮挡和近距离霰弹枪的首枪反应。 |
| 队友支援 | 医疗兵、支援兵会优先靠近缺血、缺弹的玩家；友军看到敌人时可以触发游戏原生标记。 |
| 载具和炮位 | 人机会给慢车补位、接替空缺司机，反复撞障碍时尝试绕行。玩家可让友方人机让出座位或固定炮位；迫击炮数量和补弹也受到限制。 |
| 自定义对局 | 可选纯步兵等六套场景，调准度、伤害和行动模式兵力，禁用指定兵种、武器或载具。满编时，玩家加入或换边可由人机腾位。 |

默认配置可以直接玩。想改玩法，双击 **`参数控制台.bat`**，选好设置后点「一键部署」，重启游戏生效。见[中文配置台使用说明](docs/GUI使用说明.md)。

## 哪些事最终版还做不到？

- **精英兵不是随包装好的。** 玩家精英职业栏、人机精英兵都有实验实现，但要另行准备并应用配套 Frosty 资源。只有原版 MSK 的玩家，不能只勾一个框就让双方都用上。行动模式守军增援已通过模拟，实战效果仍待验证。见[实验功能与验证记录](docs/实验功能说明.md)。
- **人机仍可能卡路。** 补丁修的是目标选择和脱困动作，没有重做地图导航；部分碉堡、走廊和车辆路线仍会出问题。
- **法乌克斯要塞征服仍有已知故障。** 在一台测试机上，原版 MSK 和回退基线都卡在部署前；人数达到 10/10 后重开闪退，也未确认修复。请勿把最终版当成这两个问题的修复包。

遇到问题，先记下地图、模式和大致时间，再运行 **`一键打包日志.bat`**。[问题反馈](https://github.com/moom1zzziii-glitch/bf1_bot-Optimize/issues/new?template=bug_report.md)仍可用于记录复现情况。要恢复原版，退出游戏后运行本包的 **`一键卸载还原.bat`**。

## 源码与项目记录

补丁在游戏运行时核对并调整原版行为，不改写原版模组文件的内容。[`proxy/`](proxy/) 是代理加载器，[`patches/`](patches/) 是规则与默认配置，[`gui/`](gui/) 是本地配置台。基础规则 113 条，新安装默认 116 条，全选 119 条。

在 Windows x64 安装 MSYS2 UCRT64 工具链后，可在仓库根目录用 PowerShell 构建代理：

```powershell
.\proxy\build.ps1 -Out (Join-Path $env:TEMP 'bf1bot-dinput8.dll')
```

[运行机制与规则清单](docs/技术参考.md) · [开发与测试](CONTRIBUTING.md) · [历次更新](docs/CHANGELOG.md)

## 致谢与许可

离线对局的基础来自 **Misaka_Mikoto_01** 制作的 MSK 原版模组。

特别感谢 [siilm](https://github.com/siilm)，[Battlefield-Director v0.1.0](https://github.com/siilm/battlefield-director/releases/tag/v0.1.0) 的作者。人机发现目标后多久开第一枪、烟雾怎样遮挡人机视线，以及如何优化参数控制台，这三方面的设计都借鉴了他的思路。项目里的装备资料也为本补丁提供了参考。

感谢 [Faolanation](https://github.com/Faolanation) 提供重生时间实测，[BF1.ServerAdminTools](https://github.com/bili-22/BF1.ServerAdminTools) 和 [Battlefield 1 Wiki](https://battlefield1-archive.fandom.com/wiki/Weapons) 提供装备资料。可选资源工具基于 Frosty Toolsuite。也谢谢把地图名、复现步骤和日志带回来的玩家。

本补丁使用 AI 辅助开发，源码采用 [MIT 许可证](LICENSE)。安装包不含游戏或闭源 MSK 模组，也不授予分发这些资源的权利。补丁仅用于离线游玩，不适用于官方联机。
