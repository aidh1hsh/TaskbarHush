# TaskbarHush

[Simplified Chinese](README.zh-CN.md)

Keep the Windows 11 taskbar hidden when your pointer touches the bottom edge. Press **Win** to open Start or **Win + T** to focus the taskbar.

## Quick start

1. In Windows, open **Settings → Personalization → Taskbar → Taskbar behaviors** and enable **Automatically hide the taskbar**.
2. Download [TaskbarHush.exe](https://github.com/aidh1hsh/TaskbarHush/releases/latest/download/TaskbarHush.exe) for Windows 11 x64 and run it.
3. Click the leaf icon in the notification area. The tray menu is in Chinese. From top to bottom, the options are pause or resume mouse blocking, toggle taskbar transparency, launch at sign-in, and exit.

Mouse blocking is enabled by default. Taskbar transparency and launch at sign-in are off by default. Leave transparency off if you use TranslucentTB. Turning it on extracts ExplorerTAP and loads it into Explorer. Turning it off restores the background, though the DLL can remain loaded until Explorer exits.

## How it works

A nearly invisible, non-activating window covers the exposed bottom edge of a hidden taskbar. Its height follows the exposed strip (1–8 physical pixels). Clicks in that strip may be intercepted. The guard checks the taskbar every 250 ms, so rapid transitions can briefly miss a change. Only bottom-aligned taskbars are targeted. Multi-monitor behavior is still experimental.

Preferences live in `%LOCALAPPDATA%\TaskbarHush\TaskbarHush.ini`. To uninstall, disable sign-in launch, exit, and delete the executable. Remove the preferences folder after the optional DLL is no longer in use.

## Build

From a Windows PowerShell terminal with x64 MinGW-w64 (g++ and windres) on PATH, run `.\src\build.ps1`. The output is TaskbarHush.exe. The icon and component are included for offline builds.

## License

TaskbarHush is licensed under the [GNU GPL version 3 only](LICENSE).

## Third-party component

TaskbarHush includes the unmodified [ExplorerTAP.dll](src/ExplorerTAP.dll) from [TranslucentTB 2026.4](https://github.com/TranslucentTB/TranslucentTB/tree/2026.4) by Charles Milette and contributors (GPLv3). It loads only when you enable taskbar transparency.

[Download the corresponding source code for ExplorerTAP.dll (ZIP)](https://github.com/TranslucentTB/TranslucentTB/archive/refs/tags/2026.4.zip). The archive includes the `ExplorerTAP` project and shared build files.
