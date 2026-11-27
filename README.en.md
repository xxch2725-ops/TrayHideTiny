# TrayHideTiny

[中文说明](README.md) · [Download](https://github.com/xxch2725-ops/TrayHideTiny/releases/latest) · [MIT](LICENSE)

A tiny native Windows 11 tray hider. Hide the notification area and clock, double-click their original location to reveal them, then hide again **10 seconds after the last click inside the tray rectangle**.

Moving the mouse, scrolling, typing, and clicking elsewhere do not reset the timer. Clicks in popup panels outside the tray rectangle do not count. The executable is 13.5 KiB (13,824 bytes) in v1.4.0 with the development machine's MSVC toolchain; memory usage is separate from executable size.

## Use

1. Download `TrayHide.exe` from [Releases](https://github.com/xxch2725-ops/TrayHideTiny/releases/latest), and keep it in a permanent location.
2. Run it to hide the tray silently. Normal launches and login startup do not open settings.
3. Double-click the hidden tray area with the left mouse button to reveal it.
4. Click inside the revealed tray to restart the 10-second timer.
5. **Double-right-click the tray area to open settings**, including when hidden, revealed, or paused.

The current settings window uses Chinese labels:

| Control | Meaning |
| --- | --- |
| 恢复显示 | Restore the tray and pause automatic mode |
| 开机自启动并隐藏托盘 | Enable or disable startup for the current user |
| 恢复并退出程序 | Restore the tray and exit completely |
| Window close button | Close settings and keep running in the background, including while paused |

Double-right-click the tray area to reopen settings, or use `TrayHide.exe /settings`. Running the EXE again without arguments does not open settings or change an existing instance’s mode. If startup is enabled, do not move or rename the executable without disabling and re-enabling startup. Exiting does not remove the startup preference.

No installation, administrator privileges, Windhawk, .NET, or Windows service is needed. Double-click detection does require one background process.

## Compatibility

Intended for the default Windows 11 x64 taskbar. Interactive verification was performed on Windows 11 build 26100 with one 2560 × 1440 display. Explorer window class names are implementation details and can change after Windows updates. Third-party taskbar modifications may conflict.

Multi-monitor setups, taskbar auto-hide, full-screen games, and an actual reboot/login cycle have not been validated. The implementation includes taskbar enumeration and layout recovery, but these are not a compatibility guarantee. The release executable is unsigned.

For recovery, select Restore or run `TrayHide.exe /show`. Restarting Windows Explorer or signing out clears leftover clipping if the process was forcibly terminated.

## Build

Install Visual Studio 2022 or later, or its Build Tools, with Desktop development with C++, MSVC x64 tools, and the Windows SDK. No third-party libraries are required.

```bat
build.cmd
build.cmd ui-test
build.cmd probe
```

The script discovers Visual Studio with `vswhere.exe`, or reuses an initialized x64 developer prompt. Outputs are `dist\TrayHide.exe`, `build\TrayHideTest.exe`, and `build\probe.exe`. Close an executable before rebuilding over it.

The UI test build intentionally exposes its transparent receiver to automation and keeps it present while the tray is shown. Use the release build for normal operation. See [testing details](docs/TESTING.md).

GitHub Actions builds all three targets and uploads a portable artifact. It checks compilation, not interactive desktop behavior.

## Command line

| Argument | Behavior |
| --- | --- |
| None | Start silently and hide; leave an existing instance unchanged |
| `/settings` | Explicitly open settings |
| `/hide` | Start automatic mode silently |
| `/startup` | Start silently; retry every second for 30 attempts, then every 5 seconds without opening settings |
| `/show` | Restore and disable automatic mode; exit a background-only instance on success |

All silent start modes share the same background retry policy.

## Design

`SetWindowRgn` clips the tray portion of the taskbar's XAML host. A transparent, nonactivating tool window receives double-clicks only while hidden. While revealed, native tray controls receive normal clicks. Raw Input mouse button events update the deadline only for clicks hitting the tray rectangle, and detect double-right-clicks while the tray is revealed or paused. No global mouse hook, Explorer injection, keyboard-idle tracking, networking, telemetry, or input logging is used.

The timer checks deadlines every 250 ms and taskbar layout every second. Startup only changes the `TrayHideTiny` value under the current user's `Software\Microsoft\Windows\CurrentVersion\Run` key.

The feature was inspired by Windhawk's [Taskbar tray show on hover](https://github.com/ramensoftware/windhawk-mods/blob/main/mods/taskbar-tray-show-on-hover.wh.cpp). This is an independent Win32 implementation and does not copy that module's code.

Licensed under [MIT](LICENSE). Bug reports and contributions are welcome; include your Windows build, display layout, and reproduction steps.
