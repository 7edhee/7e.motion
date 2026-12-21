// Svn.frame - entry. Terminal UI + detached headless engine. No GUI, no webview.
#include "app.h"
#include "engine.h"
#include "settings.h"

#include <windows.h>
#include <shellapi.h>
#include <string>

#ifndef SEVEN_VERSION
#define SEVEN_VERSION "1.0.0"
#endif

int APIENTRY wWinMain(HINSTANCE, HINSTANCE, LPWSTR, int) {
    int argc = 0; LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);

    bool isEngine = false;
    std::wstring media;
    for (int i = 1; i < argc; ++i) {
        std::wstring a = argv[i];
        if (a == L"--render" || a == L"--startup") {
            isEngine = true;
            if (i + 1 < argc) { media = argv[i + 1]; }
        } else if (!a.empty() && a[0] != L'-' && media.empty()) {
            media = a;
        }
    }
    if (argv) LocalFree(argv);

    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    // lightest possible background footprint
    SetProcessWorkingSetSize(GetCurrentProcess(), (SIZE_T)-1, (SIZE_T)-1);

    if (isEngine) {
        // detached headless engine
        svnframe::Settings st = svnframe::loadSettings();
        if (media.empty()) media = st.lastMedia; // e.g. --startup with no explicit file
        svnframe::WallpaperCfg cfg;
        cfg.media = media;
        cfg.muted = !st.sound;                 // sound on/off
        cfg.pauseWhenCovered = true;
        cfg.targetFps = st.effectiveFps();     // 24/30/45/60/90/120 + low-end
        cfg.quality = st.quality;              // Auto/Low/Medium/High
        cfg.renderScale = st.lowEndMode ? 500 : st.renderScalePermille(); // Quality
        cfg.speed = st.speed;                  // playback speed
        cfg.pauseFullscreen = st.pausingFullscreen();
        cfg.pauseMaximized  = st.pausingMaximized();
        cfg.pauseFocused    = st.pausingFocused();
        cfg.pauseBattery    = st.pausingBattery(); // pause on battery
        cfg.lowEndMode      = st.lowEndMode;   // low-end mode
        return svnframe::runEngine(cfg);
    }

    // interactive terminal UI
    if (!AttachConsole(ATTACH_PARENT_PROCESS)) AllocConsole();
    FILE* dummy = nullptr;
    freopen_s(&dummy, "CONOUT$", "w", stdout);
    freopen_s(&dummy, "CONOUT$", "w", stderr);
    freopen_s(&dummy, "CONIN$", "r", stdin);

    int ret;
    { svnframe::App app; ret = app.run(); }

    FreeConsole();
    SetProcessWorkingSetSize(GetCurrentProcess(), (SIZE_T)-1, (SIZE_T)-1);
    return ret;
}
