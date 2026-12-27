# TaskbarHush

鼠标滑到屏幕底部时，让自动隐藏的任务栏保持收起。按 **Win** 打开开始菜单，或按 **Win + T** 聚焦任务栏。

**[下载 TaskbarHush.exe](https://github.com/aidh1hsh/TaskbarHush/releases/latest/download/TaskbarHush.exe)** · Windows 11 x64 · [English](README.md)

![效果示意。鼠标同时移到底边，左侧关闭 TaskbarHush，任务栏弹出并遮住编辑器状态栏。右侧开启后，状态栏保持可见。](docs/taskbarhush.gif)

## 快速开始

1. 打开 **设置 → 个性化 → 任务栏 → 任务栏行为**，勾选「自动隐藏任务栏」。
2. 运行 TaskbarHush.exe，鼠标防误触默认开启。
3. 点击系统托盘中的叶子图标，可以暂停或恢复拦截、切换任务栏透明、设置开机自启或退出。暂停拦截时，叶子图标会变灰。

菜单和通知跟随 Windows 显示语言。中文系统使用简体中文，其他语言的系统使用英文。

任务栏透明和开机自启默认关闭。如果你在使用 TranslucentTB，请保持透明功能关闭。

**适用范围**　仅支持底部任务栏。拦截区域占用屏幕底部 1～8 行物理像素，可能影响这里的点击。当前台应用全屏覆盖显示器且任务栏不再置顶时，自动让出该屏幕底边。多显示器支持仍在测试中。

<details>
<summary>构建、配置、故障排查与卸载</summary>

将 x64 MinGW-w64 的 `g++` 和 `windres` 加入 PATH，然后在项目根目录用 PowerShell 运行 `.\src\build.ps1`，即可离线构建。

本地构建默认为开发版 `0.0.0`，可用 `-Version 1.2.3` 指定版本。推送 `vX.Y.Z` 标签后，GitHub Actions 会自动构建未签名的 EXE，保存在该次工作流的构建产物中。

配置保存在 `%LOCALAPPDATA%\TaskbarHush`。开启透明功能后，资源管理器会加载 ExplorerTAP。如果登录时未能应用透明效果，程序会自动重试，并在同一目录的 `appearance.log` 中记录失败时间、阶段和错误码。

卸载时先关闭开机自启，再退出并删除程序。等资源管理器释放 DLL 后，即可删除配置目录。

</details>

## 许可证

项目采用 [GPL-3.0-only](LICENSE)。可选组件 [ExplorerTAP.dll](src/ExplorerTAP.dll) 来自 Charles Milette 及其他贡献者开发的 [TranslucentTB 2026.4](https://github.com/TranslucentTB/TranslucentTB/tree/2026.4)，采用 GPLv3 许可证，未经修改。[下载组件对应源码（ZIP）](https://github.com/TranslucentTB/TranslucentTB/archive/refs/tags/2026.4.zip)。
