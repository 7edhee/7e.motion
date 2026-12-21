#pragma once
// Svn.frame - tiny live-wallpaper engine.
// WorkerW desktop layer + native Media Foundation (no manual D3D11, no webview).
#include <string>
#include <windows.h>

namespace svnframe {

struct WallpaperCfg {
    std::wstring media;      // local file path
    bool muted = true;       // default muted (lowest resource use)
    bool pauseWhenCovered = true; // auto-pause when a window covers the screen
    int  targetFps = 24;     // low cap = low CPU
    // performance settings
    int    quality = 1;      // 0 Auto,1 Low,2 Medium,3 High
    int    renderScale = 750;// permille; 500=half,1000=full
    double speed = 1.0;      // playback speed
    bool   pauseFullscreen = true;
    bool   pauseMaximized  = true;
    bool   pauseFocused    = false;
    bool   pauseBattery    = false;
    bool   lowEndMode      = false;
};

class Engine {
public:
    explicit Engine(const WallpaperCfg& cfg) : cfg_(cfg) {}
    ~Engine();

    bool start();   // spawn attach + play
    void stop();
    bool paused() const { return paused_; }
    void setPaused(bool p);
    void renderFrame();
    bool running() const { return running_; }

private:
    WallpaperCfg cfg_;
    HWND host_ = nullptr;      // WorkerW
    HWND pane_ = nullptr;      // our child window
    bool paused_ = false;
    bool running_ = false;
    struct MF* mf_ = nullptr;  // pimpl - Media Foundation hidden from header
};

// headless engine mode used by `Svn.frame --render`
int runEngine(const WallpaperCfg& cfg);

}
