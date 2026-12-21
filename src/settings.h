#pragma once
// Svn.frame - persisted wallpaper settings. Tiny key=value store. No external deps.
#include <string>

namespace svnframe {

// Performance / wallpaper settings.
struct Settings {
    // playback
    int    targetFps   = 24;     // 24/30/45/60/90/120
    int    quality     = 1;      // 0 Auto,1 Low,2 Medium,3 High
    double speed       = 1.0;    // playback speed
    bool   sound       = false;  // sound on/off (default muted = lightest)
    // auto-pause
    int    autoPauseMode = 0;    // 0 Maximized+Fullscreen,1 Fullscreen only,2 App focused,3 Never
    bool   pauseFullscreen = true;
    bool   pauseMaximized  = true;
    bool   pauseFocused    = false;
    bool   pauseBattery    = false;
    bool   lowEndMode      = false; // low-end: force Low quality + 24fps + muted
    bool   autoPerformance = true; // automatically configure quality/fps from hardware
    int    detectedCores = 0; int detectedRamGB = 0; int detectedVramMB = 0; int detectedTier = 0;
    // startup
    bool   autoStart       = false; // HKCU Run
    // persisted state
    std::wstring lastMedia;

    // derived helpers
    int effectiveFps() const;
    int renderScalePermille() const; // 1000 = full, 500 = half ...
    bool pausingFullscreen() const;
    bool pausingMaximized() const;
    bool pausingFocused() const;
    bool pausingBattery() const;
};

Settings loadSettings();
void saveSettings(const Settings& s);

// registry autostart
bool autoStartEnabled();
bool autoStartSet(bool on, const std::wstring& exePath, const std::wstring& args);

// presets for "Auto-pause mode"
void applyAutoPauseMode(Settings& s, int mode);

extern const char* kQualityNames[4];
extern const int   kFpsOptions[6];
extern const double kSpeedOptions[7];

}
