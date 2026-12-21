#include "tray.h"
#include <shellapi.h>

namespace svnframe {

namespace {
const wchar_t* kTrayClass = L"SvnFrameTray";
const UINT WM_TRAY = WM_USER + 1;
const UINT ID_TRAY = 1;

enum { IDM_OPEN=1001, IDM_STOP=1002, IDM_SOUND=1003, IDM_QUIT=1004 };

HANDLE stopEvent() { return CreateEventW(nullptr, TRUE, FALSE, L"Local\\SvnFrameStop"); }

LRESULT CALLBACK trayProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_TRAY) {
        if (lp == WM_RBUTTONUP || lp == WM_CONTEXTMENU) {
            POINT pt; GetCursorPos(&pt);
            HMENU m = CreatePopupMenu();
            InsertMenuW(m, -1, MF_BYPOSITION | MF_STRING | MF_DISABLED | MF_GRAYED, 0, L"Svn.frame");
            InsertMenuW(m, -1, MF_BYPOSITION | MF_SEPARATOR, 0, nullptr);
            wchar_t exe[MAX_PATH] = {0};
            InsertMenuW(m, -1, MF_BYPOSITION | MF_STRING, IDM_OPEN, L"Open Svn.frame");
            InsertMenuW(m, -1, MF_BYPOSITION | MF_STRING, IDM_STOP, L"Stop wallpaper");
            InsertMenuW(m, -1, MF_BYPOSITION | MF_STRING, IDM_QUIT, L"Quit");
            SetForegroundWindow(hwnd);
            int cmd = TrackPopupMenu(m, TPM_RETURNCMD | TPM_NONOTIFY, pt.x, pt.y, 0, hwnd, nullptr);
            DestroyMenu(m);
            if (cmd == IDM_OPEN) {
                GetModuleFileNameW(nullptr, exe, MAX_PATH);
                ShellExecuteW(nullptr, L"open", exe, nullptr, nullptr, SW_SHOWNORMAL);
            } else if (cmd == IDM_STOP || cmd == IDM_QUIT) {
                if (HANDLE ev = stopEvent()) { SetEvent(ev); CloseHandle(ev); }
                if (cmd == IDM_QUIT) { /* engine loop exits */ }
            }
            return 0;
        }
        if (lp == WM_LBUTTONDBLCLK) {
            wchar_t exe[MAX_PATH] = {0}; GetModuleFileNameW(nullptr, exe, MAX_PATH);
            ShellExecuteW(nullptr, L"open", exe, nullptr, nullptr, SW_SHOWNORMAL); return 0;
        }
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}
}

HWND trayCreate(HINSTANCE inst, HICON icon) {
    WNDCLASSW wc{}; wc.lpfnWndProc = trayProc; wc.hInstance = inst; wc.lpszClassName = kTrayClass;
    RegisterClassW(&wc);
    HWND hwnd = CreateWindowExW(0, kTrayClass, L"Svn.frame", 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr, inst, nullptr);
    NOTIFYICONDATAW nid{}; nid.cbSize = sizeof(nid); nid.hWnd = hwnd; nid.uID = ID_TRAY;
    nid.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP; nid.uCallbackMessage = WM_TRAY;
    nid.hIcon = icon ? icon : LoadIconW(nullptr, IDI_APPLICATION);
    wcscpy_s(nid.szTip, L"Svn.frame · live wallpaper");
    Shell_NotifyIconW(NIM_ADD, &nid);
    return hwnd;
}

void trayRemove(HWND trayHwnd) {
    NOTIFYICONDATAW nid{}; nid.cbSize = sizeof(nid); nid.hWnd = trayHwnd; nid.uID = ID_TRAY;
    Shell_NotifyIconW(NIM_DELETE, &nid);
    if (trayHwnd) DestroyWindow(trayHwnd);
}

void traySetTip(HWND trayHwnd, const wchar_t* tip) {
    NOTIFYICONDATAW nid{}; nid.cbSize = sizeof(nid); nid.hWnd = trayHwnd; nid.uID = ID_TRAY; nid.uFlags = NIF_TIP;
    wcscpy_s(nid.szTip, tip); Shell_NotifyIconW(NIM_MODIFY, &nid);
}

}
