首个开源版本，适用于 Windows 11 x64 默认任务栏。

### 使用

下载 `TrayHide.exe`，打开后点击“隐藏并启用双击唤出”。左键双击原来的右下角托盘区域显示图标和时钟。只有点击该区域才会重置 10 秒；移动鼠标、键盘输入、滚轮和点击其他区域都不会延长显示。

设置窗口提供恢复显示、自启动开关、恢复并退出。自动模式开启时关闭窗口会继续在后台运行。开启自启动后请保留 EXE 的原位置。

### 下载内容

- `TrayHide.exe`：便携程序，无需安装、管理员权限、Windhawk 或 .NET。
- `TrayHideTiny-v1.3.0-windows-x64.zip`：程序、中英文说明和 MIT 许可证。
- `SHA256SUMS.txt`：EXE 和 ZIP 的 SHA-256 校验值。
- GitHub 自动生成的 Source code：源码、构建脚本和开发文档。

本机已验证双击唤出、区域点击重置计时、按键不延时、到时隐藏及恢复退出。验证环境为 Windows 11 build 26100、单显示器；多屏、自动隐藏任务栏、全屏游戏和实际重启登录尚未验证。EXE 未签名。

English: Native Windows 11 x64 tray hider. Double-click the hidden tray area to reveal it; hide again 10 seconds after the last click inside that rectangle. Mouse movement, scrolling, keyboard input and outside clicks do not reset the timer. Portable, MIT licensed, no Windhawk or .NET required. See README.en.md for instructions and compatibility limits.
