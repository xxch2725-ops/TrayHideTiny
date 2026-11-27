// SPDX-License-Identifier: MIT
#define UNICODE
#define _UNICODE
#include <windows.h>
#include <stdio.h>
static BOOL CALLBACK child(HWND w, LPARAM p) {
    wchar_t cls[200]; RECT r; DWORD pid=0;
    (void)p; GetClassNameW(w,cls,200); GetWindowRect(w,&r); GetWindowThreadProcessId(w,&pid);
    wprintf(L"%p parent=%p visible=%d pid=%lu %ls rect=%ld,%ld,%ld,%ld\n",w,GetParent(w),IsWindowVisible(w),pid,cls,r.left,r.top,r.right,r.bottom);
    return TRUE;
}
static void capture(HWND t, const wchar_t* path) {
    RECT r; GetWindowRect(t,&r);
    int width=r.right-r.left, height=r.bottom-r.top;
    HDC screen=GetDC(NULL), mem=CreateCompatibleDC(screen);
    BITMAPINFO bi={0}; bi.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth=width; bi.bmiHeader.biHeight=-height;
    bi.bmiHeader.biPlanes=1; bi.bmiHeader.biBitCount=32; bi.bmiHeader.biCompression=BI_RGB;
    void* pixels=NULL; HBITMAP bitmap=CreateDIBSection(screen,&bi,DIB_RGB_COLORS,&pixels,NULL,0);
    HGDIOBJ prev=SelectObject(mem,bitmap);
    BitBlt(mem,0,0,width,height,screen,r.left,r.top,SRCCOPY|CAPTUREBLT);
    BITMAPFILEHEADER file={0}; file.bfType=0x4d42; file.bfOffBits=sizeof(file)+sizeof(BITMAPINFOHEADER);
    DWORD bytes=(DWORD)(width*height*4), written=0; file.bfSize=file.bfOffBits+bytes;
    HANDLE out=CreateFileW(path,GENERIC_WRITE,0,NULL,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,NULL);
    WriteFile(out,&file,sizeof(file),&written,NULL); WriteFile(out,&bi.bmiHeader,sizeof(BITMAPINFOHEADER),&written,NULL);
    WriteFile(out,pixels,bytes,&written,NULL); CloseHandle(out);
    SelectObject(mem,prev); DeleteObject(bitmap); DeleteDC(mem); ReleaseDC(NULL,screen);
}
int wmain(int argc,wchar_t** argv) {
    HWND settings=FindWindowW(L"TrayHideTiny.Settings.v2",NULL);
    wchar_t title[128]={0}; DWORD controllerPid=0;
    if(settings) { GetWindowTextW(settings,title,128); GetWindowThreadProcessId(settings,&controllerPid); }
    wprintf(L"Controller=%p visible=%d pid=%lu title=%ls\n",settings,settings?IsWindowVisible(settings):0,controllerPid,title);
    HWND t=FindWindowW(L"Shell_TrayWnd",NULL);
    child(t,0); EnumChildWindows(t,child,0);
    HWND bridgeNow=FindWindowExW(t,NULL,L"Windows.UI.Composition.DesktopWindowContentBridge",NULL);
    HRGN check=CreateRectRgn(0,0,0,0); RECT box={0};
    int rt=GetWindowRgn(bridgeNow,check); GetRgnBox(check,&box);
    wprintf(L"Marker=%p Region=%d box=%ld,%ld,%ld,%ld\n",GetPropW(bridgeNow,L"TrayHideTiny.RegionOwner.v1"),rt,box.left,box.top,box.right,box.bottom);
    DeleteObject(check);
    HWND trayHit=FindWindowExW(t,NULL,L"TrayNotifyWnd",NULL); RECT hitRect;
    if(GetWindowRect(trayHit,&hitRect)) {
        POINT pt={(hitRect.left+hitRect.right)/2,(hitRect.top+hitRect.bottom)/2};
        HWND hit=WindowFromPoint(pt); wchar_t hitClass[200];
        GetClassNameW(hit,hitClass,200);
        wprintf(L"Tray center hit window=%p class=%ls\n",hit,hitClass);
    }
    if(argc>2 && lstrcmpW(argv[1],L"--capture")==0 && t) capture(t,argv[2]);
    if(argc>1 && lstrcmpW(argv[1],L"--test")==0 && t) {
        HWND tray=FindWindowExW(t,NULL,L"TrayNotifyWnd",NULL);
        BOOL visible=IsWindowVisible(tray);
        capture(t,L"build\\before.bmp");
        HWND bridge=FindWindowExW(t,NULL,L"Windows.UI.Composition.DesktopWindowContentBridge",NULL);
        RECT b,r; GetWindowRect(bridge,&b); GetWindowRect(tray,&r);
        HRGN region=CreateRectRgn(0,0,r.left-b.left,b.bottom-b.top);
        wprintf(L"Set region result=%d\n",SetWindowRgn(bridge,region,TRUE)); Sleep(600);
        capture(t,L"build\\hidden.bmp");
        wprintf(L"Hidden visible=%d\n",IsWindowVisible(tray));
        SetWindowRgn(bridge,NULL,TRUE);
        if(visible) ShowWindow(tray,SW_SHOWNA);
        Sleep(300); capture(t,L"build\\restored.bmp");
    }
    return t?0:1;
}
