# TrayHideTiny · 托盘隐藏

[English](README.en.md) · [下载 EXE](https://github.com/xxch2725-ops/TrayHideTiny/releases/latest) · [MIT 许可证](LICENSE)

一个极小的 Windows 11 托盘隐藏工具：隐藏任务栏右下角图标和时钟，左键双击原位置显示，**连续 10 秒未点击右下角托盘区域后再次隐藏**。

原生 C / Win32，单个 EXE，无需安装、管理员权限、Windhawk 或 .NET。v1.4.0 的本机 x64 构建为 **13.5 KiB（13,824 字节）**；不同编译器版本可能产生不同大小。

## 使用

1. 在 [Releases](https://github.com/xxch2725-ops/TrayHideTiny/releases/latest) 下载 `TrayHide.exe`，放到准备长期保留的位置。
2. 双击 EXE 即在后台隐藏托盘，不弹出设置窗口。开机自启动同样静默。
3. 在原来的右下角托盘区域左键双击，临时显示图标和时钟。
4. 显示后，每次点击该区域都会重新计算 10 秒；10 秒未点击就再次隐藏。
5. **右键双击右下角托盘区域打开设置**，可切换自启动、恢复显示或退出。隐藏、临时显示和暂停模式均可打开。

**移动鼠标、滚轮、键盘输入，以及点击其他区域均不会延长显示时间。** 倒计时只认托盘矩形区域内的鼠标按钮按下，包括左键和右键。展开的托盘菜单或设置面板超出该区域的部分不计入。

| 控件 | 行为 |
| --- | --- |
| 隐藏并启用双击唤出 | 隐藏托盘并开启后台监听 |
| 恢复显示 | 恢复托盘，暂停左键唤出和自动隐藏；右键双击仍可打开设置 |
| 开机自启动并隐藏托盘 | 立即保存或取消当前用户的登录启动项 |
| 关闭窗口（×） | 关闭设置并继续后台运行；右键双击右下角重新打开 |
| 恢复并退出程序 | 恢复托盘并彻底结束进程 |

开启自启动后请勿移动、重命名或删除 EXE；如需移动，先取消自启动，在新位置重新开启。退出程序不会自动取消下次登录时的自启动。

## 环境与限制

- 面向 **Windows 11 x64 的默认任务栏**；本机验证环境为 Windows 11 build 26100、单显示器 2560 × 1440。
- 使用 Explorer 窗口类名定位托盘，Windows 更新或其他任务栏美化软件可能影响兼容性。
- 实现包含多任务栏枚举、布局检查和全屏遮挡判断，但多显示器、自动隐藏任务栏、全屏游戏及重启登录尚未完成实机验证。不承诺所有 Windows 11 版本可用。
- 双击模式需要一个后台进程；小 EXE 不代表零内存占用。没有 Windows 服务或额外托盘图标。
- 隐藏的是任务栏区域，不会关闭网络、音量、输入法或 Windows 通知功能。
- 程序未进行代码签名。可从源码自行编译并与发布包的 SHA-256 文件核对下载完整性。

出现显示异常时，可先点击“恢复显示”或运行 `TrayHide.exe /show`。如果进程被强制结束、窗口裁剪仍残留，重启 Windows 资源管理器或注销后可恢复。

## 从源码构建

安装 Visual Studio 2022 或更新版本，或对应的 Build Tools，选择 **使用 C++ 的桌面开发**，包含 MSVC x64 工具和 Windows SDK。无需第三方库。

在命令提示符中：

```bat
build.cmd
```

脚本通过 Visual Studio 自带的 `vswhere.exe` 自动定位编译器，或复用已初始化的 x64 Developer Command Prompt。产物：`dist\TrayHide.exe`。

```bat
build.cmd ui-test
build.cmd probe
```

另外生成用于开发的 `build\TrayHideTest.exe` 和 `build\probe.exe`。测试版不适合日常使用；它的透明接收窗口行为与发布版有意不同。详情见 [测试说明](docs/TESTING.md)。构建前请退出正在运行的同路径 EXE，避免链接器报文件占用。

[GitHub Actions](https://github.com/xxch2725-ops/TrayHideTiny/actions) 会编译发布版和开发工具，并生成包含 EXE、许可证、说明及校验值的构建包。CI 只验证编译，不在云端模拟交互式桌面。

## 命令行

```bat
TrayHide.exe /hide
TrayHide.exe /startup
TrayHide.exe /show
TrayHide.exe /settings
```

- 无参数：静默启动并隐藏托盘；已有实例时不弹窗，也不改变当前模式。
- `/settings`：显式打开设置（也可用于故障排查）。
- `/hide`：静默开启隐藏、双击唤出和后台监听。
- `/startup`：静默启动；任务栏未就绪时前 30 次每秒重试，随后每 5 秒继续重试，失败也不自动弹窗。无参数和 `/hide` 使用相同重试策略。
- `/show`：恢复显示并停止自动模式。原实例只在后台且恢复成功时退出；若设置窗口可见则保持打开。

## 实现概览

- `SetWindowRgn` 裁剪任务栏 XAML 承载窗口中的托盘部分，保留中间任务栏图标。
- 隐藏期间以透明、不激活的工具窗口接收区域双击；显示时移除接收窗口的遮挡，让原生托盘正常接收点击。
- Windows Raw Input 读取鼠标按钮事件，确认点击命中托盘后更新时间，并在显示或暂停状态识别右键双击；不使用键盘空闲时间，也不安装全局鼠标钩子。
- 250 ms 定时器检查 10 秒超时，每秒检查任务栏位置。只在用户勾选自启动时修改 `HKCU\Software\Microsoft\Windows\CurrentVersion\Run` 下的 `TrayHideTiny` 项。
- 不注入 Explorer，不修改系统文件。程序没有联网、遥测或输入事件记录功能。

项目结构：

```text
src/trayhide.c           主程序
src/trayhide.manifest    x64、普通用户权限、DPI 配置
src/probe.c              本地任务栏诊断与截图工具
tools/msvc-env.cmd       自动查找 x64 编译环境
build.cmd               发布版 / UI 测试版 / 诊断工具构建
docs/TESTING.md          验证记录、复现步骤与测试限制
.github/workflows/      Windows 构建工作流
```

## 参考与许可证

功能灵感来自 Windhawk 的 [Taskbar tray show on hover](https://github.com/ramensoftware/windhawk-mods/blob/main/mods/taskbar-tray-show-on-hover.wh.cpp)。本项目独立使用 Win32 窗口裁剪和透明接收窗口实现，没有复制该模块代码，也不依赖 Windhawk。

本项目按 [MIT](LICENSE) 开源。欢迎通过 [Issues](https://github.com/xxch2725-ops/TrayHideTiny/issues) 提交 Windows 版本、显示器布局、复现步骤和预期行为；提交截图前请隐藏个人信息。
