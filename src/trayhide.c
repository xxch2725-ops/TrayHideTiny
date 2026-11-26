// SPDX-License-Identifier: MIT
#if !defined(_M_X64)
#error TrayHideTiny must be compiled for Windows x64.
#endif
#define UNICODE
#define _UNICODE
#include <windows.h>

/* Independent Win32 implementation. No injection, hook or resident service. */
static const WCHAR marker[] = L"TrayHideTiny.RegionOwner.v1";
static const WCHAR windowClass[] = L"TrayHideTiny.Settings.v2";
static const WCHAR runKey[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
static const WCHAR runValue[] = L"TrayHideTiny";
static HWND statusLabel, startupCheck;
static HFONT font;
static int dpi, targets, failures, hiddenCount;
static BOOL showMode;
static WCHAR executable[MAX_PATH], startupCommand[MAX_PATH + 32];
static const WCHAR hotspotClass[] = L"TrayHideTiny.Hotspot.v1";
static HWND mainWindow;
static BOOL autoActive, temporaryShown;
static DWORD lastTrayClick, lastLayoutCheck;
static BOOL mouseRegistered;
static int startupRetries;
typedef struct { HWND taskbar, window; RECT rect; BOOL seen; } HOTSPOT;
static HOTSPOT hotspots[8];
static void refresh(void);
static void stopAuto(void);
static BOOL startAuto(void);
#define TRAY_COMMAND (WM_APP + 10)
#ifdef TRAYHIDE_UI_TEST
#define HOTSPOT_STYLE (WS_EX_APPWINDOW | WS_EX_LAYERED | WS_EX_TOPMOST)
#else
#define HOTSPOT_STYLE (WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE | WS_EX_LAYERED | WS_EX_TOPMOST)
#endif

static HWND bridgeFor(HWND taskbar)
{
    return FindWindowExW(taskbar, NULL,
        L"Windows.UI.Composition.DesktopWindowContentBridge", NULL);
}

static HRGN desiredRegion(HWND taskbar, HWND bridge)
{
    HWND tray = FindWindowExW(taskbar, NULL, L"TrayNotifyWnd", NULL);
    RECT outer, trayRect, cut;
    HRGN region, hole;
    int result;
    if (!tray || (GetWindowLongPtrW(bridge, GWL_EXSTYLE) & WS_EX_LAYOUTRTL) ||
        !GetWindowRect(bridge, &outer) || !GetWindowRect(tray, &trayRect) ||
        !IntersectRect(&cut, &outer, &trayRect)) return NULL;
    if (outer.right <= outer.left || outer.bottom <= outer.top ||
        cut.right - cut.left >= outer.right - outer.left) return NULL;
    region = CreateRectRgn(0, 0, outer.right - outer.left, outer.bottom - outer.top);
    hole = CreateRectRgn(cut.left - outer.left, cut.top - outer.top,
                         cut.right - outer.left, cut.bottom - outer.top);
    if (!region || !hole) {
        if (region) DeleteObject(region);
        if (hole) DeleteObject(hole);
        return NULL;
    }
    result = CombineRgn(region, region, hole, RGN_DIFF);
    DeleteObject(hole);
    if (result == ERROR || result == NULLREGION) { DeleteObject(region); return NULL; }
    return region;
}

/* Read geometry as well as the marker, including regions made by version 1.0. */
static int regionState(HWND taskbar, HWND bridge)
{
    HRGN actual = CreateRectRgn(0, 0, 0, 0), expected;
    int result;
    if (!actual) return -1;
    result = GetWindowRgn(bridge, actual);
    if (result == ERROR) { DeleteObject(actual); return 0; }
    expected = desiredRegion(taskbar, bridge);
    result = (expected && EqualRgn(actual, expected)) || GetPropW(bridge, marker) ? 1 : -1;
    if (expected) DeleteObject(expected);
    DeleteObject(actual);
    return result;
}

static BOOL isTaskbar(HWND window)
{
    WCHAR cls[64];
    if (!GetClassNameW(window, cls, 64)) return FALSE;
    return !lstrcmpW(cls, L"Shell_TrayWnd") || !lstrcmpW(cls, L"Shell_SecondaryTrayWnd");
}

static BOOL CALLBACK inspect(HWND window, LPARAM unused)
{
    HWND bridge;
    (void)unused;
    if (!isTaskbar(window)) return TRUE;
    bridge = bridgeFor(window);
    if (bridge && regionState(window, bridge) == 1) ++hiddenCount;
    return TRUE;
}

static BOOL change(HWND taskbar, HWND bridge)
{
    HRGN region;
    int state = regionState(taskbar, bridge);
    if (showMode) {
        if (state == -1) return FALSE;
        if (state == 1 && !SetWindowRgn(bridge, NULL, TRUE)) return FALSE;
        RemovePropW(bridge, marker);
        RedrawWindow(taskbar, NULL, NULL, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN | RDW_UPDATENOW);
        return regionState(taskbar, bridge) == 0;
    }
    if (state == -1) return FALSE;
    region = desiredRegion(taskbar, bridge);
    if (!region) return FALSE;
    if (!SetPropW(bridge, marker, (HANDLE)(ULONG_PTR)1)) { DeleteObject(region); return FALSE; }
    if (!SetWindowRgn(bridge, region, TRUE)) {
        if (state != 1) RemovePropW(bridge, marker);
        DeleteObject(region); return FALSE;
    }
    return regionState(taskbar, bridge) == 1;
}

static BOOL CALLBACK apply(HWND window, LPARAM unused)
{
    HWND bridge;
    (void)unused;
    if (!isTaskbar(window)) return TRUE;
    bridge = bridgeFor(window);
    if (!bridge || (!FindWindowExW(window, NULL, L"TrayNotifyWnd", NULL) &&
        !GetPropW(bridge, marker))) return TRUE;
    ++targets;
    if (!change(window, bridge)) ++failures;
    return TRUE;
}

static BOOL setTray(BOOL show)
{
    HANDLE lock = CreateMutexW(NULL, FALSE, L"Local\\TrayHideTiny.Toggle.v1");
    DWORD wait;
    if (!lock) return FALSE;
    wait = WaitForSingleObject(lock, 3000);
    if (wait != WAIT_OBJECT_0 && wait != WAIT_ABANDONED) { CloseHandle(lock); return FALSE; }
    showMode = show; failures = targets = 0;
    EnumWindows(apply, 0);
    ReleaseMutex(lock); CloseHandle(lock);
    return targets > 0 && failures == 0;
}

static void clearHotspots(void)
{
    int i;
    for (i = 0; i < 8; ++i) {
        if (hotspots[i].window) DestroyWindow(hotspots[i].window);
        hotspots[i].window = hotspots[i].taskbar = NULL;
    }
}

static BOOL coveredByFullscreen(HWND taskbar)
{
    HWND foreground = GetForegroundWindow();
    MONITORINFO info;
    RECT r;
    WCHAR cls[64];
    if (!foreground || foreground == taskbar || foreground == mainWindow ||
        !GetWindowRect(foreground, &r)) return FALSE;
    GetClassNameW(foreground, cls, 64);
    if (!lstrcmpW(cls, L"Progman") || !lstrcmpW(cls, L"WorkerW")) return FALSE;
    info.cbSize = sizeof(info);
    if (!GetMonitorInfoW(MonitorFromWindow(taskbar, MONITOR_DEFAULTTONEAREST), &info)) return FALSE;
    return r.left <= info.rcMonitor.left && r.top <= info.rcMonitor.top &&
        r.right >= info.rcMonitor.right && r.bottom >= info.rcMonitor.bottom;
}

static BOOL CALLBACK updateHotspot(HWND taskbar, LPARAM unused)
{
    HWND tray, bridge;
    RECT r, barRect;
    int i, empty = -1;
    HOTSPOT* slot;
    BOOL moved, hideReceiver;
    (void)unused;
    if (!isTaskbar(taskbar)) return TRUE;
    bridge = bridgeFor(taskbar);
    tray = FindWindowExW(taskbar, NULL, L"TrayNotifyWnd", NULL);
    if (!bridge || !tray || !GetWindowRect(tray, &r) || !GetWindowRect(taskbar, &barRect) ||
        !IntersectRect(&r, &r, &barRect)) return TRUE;
    for (i = 0; i < 8; ++i) {
        if (hotspots[i].taskbar == taskbar) break;
        if (!hotspots[i].taskbar) empty = i;
    }
    if (i == 8) { if (empty < 0) return TRUE; i = empty; }
    slot = &hotspots[i];
    moved = !slot->taskbar || !EqualRect(&slot->rect, &r);
    slot->taskbar = taskbar; slot->rect = r; slot->seen = TRUE;
    if (!slot->window) {
        slot->window = CreateWindowExW(HOTSPOT_STYLE,
            hotspotClass, L"双击显示托盘", WS_POPUP, r.left, r.top, r.right-r.left, r.bottom-r.top,
            NULL, NULL, GetModuleHandleW(NULL), NULL);
        if (slot->window) SetLayeredWindowAttributes(slot->window, 0, 1, LWA_ALPHA);
    }
    /* Retry clipping after Explorer restarts or changes its layout. */
    if (!temporaryShown && (moved || regionState(taskbar, bridge) == 0)) {
        showMode = FALSE;
        if (!change(taskbar, bridge)) {
            if (slot->window) ShowWindow(slot->window, SW_HIDE);
            return TRUE;
        }
    }
    if (slot->window) {
        hideReceiver = temporaryShown || regionState(taskbar, bridge) != 1;
#ifdef TRAYHIDE_UI_TEST
        /* Keep an automation target over this rectangle while testing raw clicks. */
        hideReceiver = FALSE;
#endif
        if (hideReceiver || !IsWindowVisible(taskbar) || coveredByFullscreen(taskbar))
            ShowWindow(slot->window, SW_HIDE);
        else SetWindowPos(slot->window, HWND_TOPMOST, r.left, r.top,
            r.right-r.left, r.bottom-r.top, SWP_NOACTIVATE | SWP_SHOWWINDOW);
    }
    return TRUE;
}

static void syncHotspots(void)
{
    int i;
    for (i = 0; i < 8; ++i) hotspots[i].seen = FALSE;
    EnumWindows(updateHotspot, 0);
    for (i = 0; i < 8; ++i) {
        if (hotspots[i].taskbar && !hotspots[i].seen) {
            if (hotspots[i].window) DestroyWindow(hotspots[i].window);
            hotspots[i].window = hotspots[i].taskbar = NULL;
        }
    }
}

static LRESULT CALLBACK hotspotProc(HWND window, UINT msg, WPARAM wp, LPARAM lp)
{
    if (msg == WM_MOUSEACTIVATE) return MA_NOACTIVATE;
    if (msg == WM_LBUTTONDBLCLK && autoActive && !temporaryShown) {
        if (setTray(TRUE)) {
            temporaryShown = TRUE; lastTrayClick = GetTickCount();
            syncHotspots(); refresh();
        }
        return 0;
    }
    if (msg == WM_LBUTTONDOWN || msg == WM_LBUTTONUP) return 0;
    return DefWindowProcW(window, msg, wp, lp);
}

static void stopAuto(void)
{
    if (mouseRegistered) {
        RAWINPUTDEVICE device;
        device.usUsagePage = 1; device.usUsage = 2;
        device.dwFlags = RIDEV_REMOVE; device.hwndTarget = NULL;
        RegisterRawInputDevices(&device, 1, sizeof(device));
        mouseRegistered = FALSE;
    }
    autoActive = temporaryShown = FALSE;
    KillTimer(mainWindow, 1); clearHotspots();
}

static BOOL startAuto(void)
{
    RAWINPUTDEVICE device;
    if (!setTray(FALSE)) return FALSE;
    if (!SetTimer(mainWindow, 1, 250, NULL)) { setTray(TRUE); return FALSE; }
    device.usUsagePage = 1; device.usUsage = 2;
    device.dwFlags = RIDEV_INPUTSINK; device.hwndTarget = mainWindow;
    if (!RegisterRawInputDevices(&device, 1, sizeof(device))) {
        KillTimer(mainWindow, 1); setTray(TRUE); return FALSE;
    }
    mouseRegistered = TRUE;
    autoActive = TRUE; temporaryShown = FALSE; startupRetries = 0;
    syncHotspots(); lastLayoutCheck = GetTickCount();
    return TRUE;
}

static BOOL startupEnabled(void)
{
    WCHAR value[MAX_PATH + 32];
    DWORD bytes = sizeof(value);
    return RegGetValueW(HKEY_CURRENT_USER, runKey, runValue, RRF_RT_REG_SZ,
        NULL, value, &bytes) == ERROR_SUCCESS && !lstrcmpiW(value, startupCommand);
}

static BOOL setStartup(BOOL enable)
{
    HKEY key;
    LSTATUS result;
    if (!executable[0]) return FALSE;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, runKey, 0, NULL, 0, KEY_SET_VALUE,
        NULL, &key, NULL) != ERROR_SUCCESS) return FALSE;
    if (enable) result = RegSetValueExW(key, runValue, 0, REG_SZ,
        (const BYTE*)startupCommand, (DWORD)((lstrlenW(startupCommand) + 1) * sizeof(WCHAR)));
    else result = RegDeleteValueW(key, runValue);
    RegCloseKey(key);
    return result == ERROR_SUCCESS || (!enable && result == ERROR_FILE_NOT_FOUND);
}

static int px(int n) { return MulDiv(n, dpi, 96); }

static HWND control(HWND parent, const WCHAR* cls, const WCHAR* text,
                    DWORD style, int x, int y, int w, int h, int id)
{
    HWND child = CreateWindowExW(0, cls, text, WS_CHILD | WS_VISIBLE | style,
        px(x), px(y), px(w), px(h), parent, (HMENU)(INT_PTR)id, GetModuleHandleW(NULL), NULL);
    SendMessageW(child, WM_SETFONT, (WPARAM)font, TRUE);
    return child;
}

static void refresh(void)
{
    hiddenCount = 0; EnumWindows(inspect, 0);
    SetWindowTextW(statusLabel, temporaryShown ? L"临时显示：10 秒未点击右下角后隐藏" :
        (hiddenCount ? L"当前状态：已隐藏（双击右下角显示）" : L"当前状态：已显示（自动隐藏已暂停）"));
    SendMessageW(startupCheck, BM_SETCHECK, startupEnabled() ? BST_CHECKED : BST_UNCHECKED, 0);
}

static LRESULT CALLBACK windowProc(HWND window, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_CREATE:
        mainWindow = window;
        statusLabel = control(window, L"STATIC", L"", 0, 22, 18, 410, 26, 0);
        control(window, L"BUTTON", L"隐藏并启用双击唤出", WS_TABSTOP, 22, 58, 195, 38, 101);
        control(window, L"BUTTON", L"恢复显示", WS_TABSTOP, 231, 58, 195, 38, 102);
        startupCheck = control(window, L"BUTTON", L"开机自启动并隐藏托盘", BS_AUTOCHECKBOX | WS_TABSTOP,
            22, 114, 404, 28, 103);
        control(window, L"STATIC", L"双击隐藏区域显示；10 秒未点击右下角区域后隐藏。\n其他区域点击、移动鼠标和按键不会延长显示。", 0,
            22, 154, 404, 46, 0);
        control(window, L"BUTTON", L"恢复并退出程序", WS_TABSTOP, 22, 214, 404, 32, 104);
        refresh(); return 0;
    case WM_COMMAND:
        if (HIWORD(wp) != BN_CLICKED) break;
        if (LOWORD(wp) == 101 || LOWORD(wp) == 102) {
            BOOL ok;
            if (LOWORD(wp) == 102) { stopAuto(); ok = setTray(TRUE); }
            else ok = startAuto();
            refresh();
            if (!ok) SetWindowTextW(statusLabel, L"操作未完成：任务栏不兼容或有其他裁剪设置");
        } else if (LOWORD(wp) == 104) {
            stopAuto();
            if (setTray(TRUE)) DestroyWindow(window);
            else SetWindowTextW(statusLabel, L"恢复失败，请先点击恢复显示后再退出");
        } else if (LOWORD(wp) == 103) {
            BOOL enabled = SendMessageW(startupCheck, BM_GETCHECK, 0, 0) == BST_CHECKED;
            BOOL ok = setStartup(enabled);
            refresh();
            if (!ok) SetWindowTextW(statusLabel, L"自启动设置保存失败，请检查文件路径和权限");
        }
        return 0;
    case WM_INPUT:
        if (autoActive && temporaryShown) {
            RAWINPUT input;
            UINT size = sizeof(input);
            if (GetRawInputData((HRAWINPUT)lp, RID_INPUT, &input, &size,
                sizeof(RAWINPUTHEADER)) != (UINT)-1 && input.header.dwType == RIM_TYPEMOUSE &&
                (input.data.mouse.usButtonFlags & (RI_MOUSE_LEFT_BUTTON_DOWN | RI_MOUSE_RIGHT_BUTTON_DOWN |
                    RI_MOUSE_MIDDLE_BUTTON_DOWN | RI_MOUSE_BUTTON_4_DOWN | RI_MOUSE_BUTTON_5_DOWN))) {
                POINT point;
                int i;
                if (GetCursorPos(&point)) {
                    for (i = 0; i < 8; ++i) {
                        if (hotspots[i].taskbar && IsWindowVisible(hotspots[i].taskbar) &&
                            PtInRect(&hotspots[i].rect, point) && !coveredByFullscreen(hotspots[i].taskbar)) {
                            lastTrayClick = GetTickCount(); break;
                        }
                    }
                }
            }
        }
        /* DefWindowProc performs the required foreground raw-input cleanup. */
        return DefWindowProcW(window, msg, wp, lp);
    case WM_TIMER:
        if (wp == 1) {
            DWORD now = GetTickCount();
            if (startupRetries) {
                if (startAuto()) refresh();
                else if (--startupRetries == 0) {
                    KillTimer(window, 1); ShowWindow(window, SW_SHOWNORMAL);
                    SetWindowTextW(statusLabel, L"启动隐藏失败，请手动点击隐藏重试");
                }
                return 0;
            }
            if (autoActive && temporaryShown) {
                if ((DWORD)(now - lastTrayClick) >= 10000 && setTray(FALSE)) {
                    temporaryShown = FALSE; syncHotspots(); refresh();
                }
            }
            if (autoActive && (DWORD)(now-lastLayoutCheck) >= 1000) {
                syncHotspots(); lastLayoutCheck = now;
            }
        }
        return 0;
    case TRAY_COMMAND:
        {
            BOOL ok;
            if (wp == 1) { stopAuto(); ok = setTray(TRUE); }
            else ok = startAuto();
            refresh();
            if (wp == 1 && ok && !IsWindowVisible(window)) DestroyWindow(window);
            return ok;
        }
    case WM_ACTIVATE:
        if (LOWORD(wp) != WA_INACTIVE && statusLabel) refresh();
        return 0;
    case WM_CLOSE:
        if (autoActive) ShowWindow(window, SW_HIDE);
        else DestroyWindow(window);
        return 0;
    case WM_DESTROY: stopAuto(); PostQuitMessage(0); return 0;
    }
    return DefWindowProcW(window, msg, wp, lp);
}

void entry(void)
{
    static WNDCLASSW wc, hotspotWc;
    HWND window;
    MSG msg;
    RECT rect;
    WCHAR* args = GetCommandLineW();
    DWORD length;
    BOOL startup;
    SetThreadDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    length = GetModuleFileNameW(NULL, executable, MAX_PATH);
    if (!length || length >= MAX_PATH) executable[0] = 0;
    lstrcpyW(startupCommand, L"\""); lstrcatW(startupCommand, executable);
    lstrcatW(startupCommand, L"\" /startup");
    if (*args == L'"') { ++args; while (*args && *args != L'"') ++args; if (*args) ++args; }
    else { while (*args && *args != L' ') ++args; }
    while (*args == L' ' || *args == L'\t') ++args;
    window = FindWindowW(windowClass, NULL);
    if (!lstrcmpiW(args, L"/show")) {
        BOOL ok = window ? (BOOL)SendMessageW(window, TRAY_COMMAND, 1, 0) : setTray(TRUE);
        ExitProcess(ok ? 0 : 1);
    }
    if (!lstrcmpiW(args, L"/hide") && window)
        ExitProcess(SendMessageW(window, TRAY_COMMAND, 0, 0) ? 0 : 1);
    startup = !lstrcmpiW(args, L"/startup") || !lstrcmpiW(args, L"/hide");
    if (startup && window) {
        ExitProcess(SendMessageW(window, TRAY_COMMAND, 0, 0) ? 0 : 1);
    }
    if (window) { ShowWindow(window, SW_RESTORE); SetForegroundWindow(window); ExitProcess(0); }
    dpi = (int)GetDpiForSystem();
    font = CreateFontW(-MulDiv(10, dpi, 72), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
        DEFAULT_PITCH, L"Microsoft YaHei UI");
    wc.lpfnWndProc = windowProc; wc.hInstance = GetModuleHandleW(NULL);
    wc.hCursor = LoadCursorW(NULL, IDC_ARROW); wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    wc.lpszClassName = windowClass;
    if (!RegisterClassW(&wc)) ExitProcess(2);
    hotspotWc.lpfnWndProc = hotspotProc; hotspotWc.hInstance = wc.hInstance;
    hotspotWc.lpszClassName = hotspotClass; hotspotWc.style = CS_DBLCLKS;
    hotspotWc.hCursor = wc.hCursor; hotspotWc.hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH);
    if (!RegisterClassW(&hotspotWc)) ExitProcess(2);
    rect.left = rect.top = 0; rect.right = px(448); rect.bottom = px(266);
    AdjustWindowRectEx(&rect, WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX, FALSE, 0);
    window = CreateWindowExW(0, windowClass, L"托盘隐藏 · 轻量版 1.3",
        WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX,
        CW_USEDEFAULT, CW_USEDEFAULT, rect.right - rect.left, rect.bottom - rect.top,
        NULL, NULL, wc.hInstance, NULL);
    if (!window) ExitProcess(2);
    if (startup) {
        if (!startAuto()) { startupRetries = 30; SetTimer(window, 1, 1000, NULL); }
    } else ShowWindow(window, SW_SHOWNORMAL);
    while (GetMessageW(&msg, NULL, 0, 0) > 0) {
        if (!IsDialogMessageW(window, &msg)) { TranslateMessage(&msg); DispatchMessageW(&msg); }
    }
    if (font) DeleteObject(font);
    ExitProcess(0);
}
