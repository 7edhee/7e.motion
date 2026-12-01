#pragma once
// 7e.motion - tiny live-wallpaper engine.
// WorkerW desktop layer + native Media Foundation (no manual D3D11, no webview).
#include <string>
#include <windows.h>

namespace sevene {

struct WallpaperCfg {
    std::wstring media;      // local file path
    bool muted = true;       // default muted (lowest resource use)
    bool pauseWhenCovered = true; // auto-pause when a window covers the screen
    int  targetFps = 24;     // low cap = low CPU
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

// headless engine mode used by `7e.motion --render`
int runEngine(const WallpaperCfg& cfg);

}
