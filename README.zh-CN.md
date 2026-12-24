# TaskbarHush

[English](README.md)

鼠标滑到屏幕底部时，自动隐藏的任务栏保持收起。按 **Win** 打开开始菜单，或按 **Win + T** 聚焦任务栏。

## 使用

1. 打开 Windows 11 的「设置 → 个性化 → 任务栏 → 任务栏行为」，勾选「自动隐藏任务栏」。
2. 下载并运行 [TaskbarHush.exe](https://github.com/aidh1hsh/TaskbarHush/releases/latest/download/TaskbarHush.exe)，适用于 Windows 11 x64。
3. 点击托盘中的叶子图标，可以暂停拦截、开关自启或退出。

**默认只开启鼠标拦截。** 已使用 TranslucentTB 的用户请保持「任务栏透明」关闭。主动启用透明后，程序才会释放 ExplorerTAP 并加载到资源管理器。关闭后恢复背景，组件可能留在资源管理器中直至该进程退出。

## 适用范围

仅处理底部任务栏。任务栏收起时，透明窗口会覆盖底边露出的 1～8 行物理像素，因此可能拦截这些位置的点击。程序每 250 毫秒检查一次，快速切换时可能有短暂延迟。多显示器场景尚未充分验证。

配置保存在 `%LOCALAPPDATA%\TaskbarHush\TaskbarHush.ini`。卸载时请先取消开机自启，再退出并删除程序。可选组件解除占用后可删除配置目录。

## 构建与许可

使用包含 g++ 和 windres 的 x64 MinGW-w64，在仓库根目录用 PowerShell 执行 `.\src\build.ps1`。图标和透明组件已包含在仓库中，可离线构建。

TaskbarHush 采用 [GPL-3.0-only](LICENSE) 许可证。

## 第三方组件

TaskbarHush 包含未经修改的 [ExplorerTAP.dll](src/ExplorerTAP.dll)，来自 Charles Milette 及其他贡献者开发的 [TranslucentTB 2026.4](https://github.com/TranslucentTB/TranslucentTB/tree/2026.4)，采用 GPLv3 许可证。仅在启用任务栏透明功能时加载该组件。

[下载 ExplorerTAP.dll 对应版本的源码（ZIP）](https://github.com/TranslucentTB/TranslucentTB/archive/refs/tags/2026.4.zip)。压缩包包含 `ExplorerTAP` 工程和共用的构建文件。
