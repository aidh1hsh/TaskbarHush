# TaskbarHush

Keep the Windows 11 taskbar hidden when your pointer hits the bottom edge. Press **Win** to open Start or **Win + T** to focus the taskbar.

**[Download TaskbarHush.exe](https://github.com/aidh1hsh/TaskbarHush/releases/latest/download/TaskbarHush.exe)** · Windows 11 x64 · [Simplified Chinese](README.zh-CN.md)

![Illustration comparing the same pointer movement. With TaskbarHush off, the taskbar covers the editor status bar. With it on, the status bar stays visible.](docs/taskbarhush.gif)

## Quick start

1. Open **Settings → Personalization → Taskbar → Taskbar behaviors** and enable **Automatically hide the taskbar**.
2. Run TaskbarHush.exe. Mouse blocking is on by default.
3. Click the leaf icon in the system tray to pause or resume blocking, toggle transparency, manage launch at sign-in, or exit. The leaf turns gray while blocking is paused.

Menus and notifications follow the Windows display language. Chinese locales use Simplified Chinese. All other locales use English.

Transparency and launch at sign-in are off by default. If you use TranslucentTB, leave transparency off.

**Limitations.** The guard covers the bottom 1–8 physical pixels and can intercept clicks there. It steps aside when the foreground app fills the monitor and Windows lowers the taskbar. Only bottom-aligned taskbars are supported. Multi-monitor support is experimental.

<details>
<summary>Build, settings, troubleshooting and removal</summary>

Run `.\src\build.ps1` in PowerShell with x64 MinGW-w64 (`g++` and `windres`) on PATH. The build works offline.

Local builds default to `0.0.0` (development). Use `-Version 1.2.3` to set a version. Pushing a `vX.Y.Z` tag builds an unsigned EXE in GitHub Actions and saves it as a workflow artifact.

Settings are stored in `%LOCALAPPDATA%\TaskbarHush`. Enabling transparency loads ExplorerTAP into Explorer. If transparency fails at sign-in, TaskbarHush retries automatically and records the time, stage and error code locally in `appearance.log` in the same folder.

To uninstall, disable launch at sign-in, exit and delete the executable. Remove the settings folder once Explorer releases the DLL.

</details>

## License

[GPL-3.0-only](LICENSE). The optional [ExplorerTAP.dll](src/ExplorerTAP.dll) comes unmodified from [TranslucentTB 2026.4](https://github.com/TranslucentTB/TranslucentTB/tree/2026.4) by Charles Milette and contributors (GPLv3). [Download the corresponding source (ZIP)](https://github.com/TranslucentTB/TranslucentTB/archive/refs/tags/2026.4.zip).
