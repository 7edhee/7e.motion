#pragma once
// Svn.frame - system tray icon + menu. No GUI window for the app itself.
#include <windows.h>

namespace svnframe {

// create a message-only window + tray icon. engine stop event name `Local\SvnFrameStop`.
HWND trayCreate(HINSTANCE inst, HICON icon);
void trayRemove(HWND trayHwnd);
void traySetTip(HWND trayHwnd, const wchar_t* tip);

}
