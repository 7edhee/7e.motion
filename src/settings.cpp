#include "settings.h"

#include <windows.h>
#include <shlwapi.h>

#include <cstdio>
#include <fstream>
#include <sstream>

namespace svnframe {

const char* kQualityNames[4] = { "Auto", "Low", "Medium", "High" };
const int   kFpsOptions[6]   = { 24, 30, 45, 60, 90, 120 };
const double kSpeedOptions[7]= { 0.25, 0.5, 0.75, 1.0, 1.25, 1.5, 2.0 };

static const wchar_t* kRunKey = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
static const wchar_t* kValueName = L"Svn.frame";

static std::wstring cfgPath() {
    wchar_t exe[MAX_PATH] = {0}; GetModuleFileNameW(nullptr, exe, MAX_PATH);
    std::wstring p = exe; size_t slash = p.find_last_of(L"\\/");
    if (slash != std::wstring::npos) p.resize(slash);
    if (!p.empty() && p.back() != L'\\') p += L'\\';
    return p + L"Svn.frame.cfg";
}

int Settings::effectiveFps() const {
    if (lowEndMode) return 24;
    int f = targetFps;
    // "Auto"-ish performance trims FPS on low-end
    if (lowEndMode) f = 24;
    return f;
}

int Settings::renderScalePermille() const {
    int q = lowEndMode ? 1 : quality;
    switch (q) {
        case 1: return 500;   // Low
        case 2: return 750;   // Medium
        case 3: return 1000;  // High
        default: return 750;  // Auto -> balanced
    }
}

bool Settings::pausingFullscreen() const {
    if (autoPauseMode == 3) return false; // Never
    if (autoPauseMode == 1) return true;  // Fullscreen only
    if (autoPauseMode == 2) return true;  // app focused implies
    return pauseFullscreen;
}
bool Settings::pausingMaximized() const {
    if (autoPauseMode == 3) return false;
    if (autoPauseMode == 1) return false; // fullscreen only
    if (autoPauseMode == 2) return true;
    return pauseMaximized;
}
bool Settings::pausingFocused() const {
    if (autoPauseMode == 3) return false;
    if (autoPauseMode == 2) return true;  // Foreground focused
    return pauseFocused;
}
bool Settings::pausingBattery() const { return pauseBattery; }

void applyAutoPauseMode(Settings& s, int mode) {
    s.autoPauseMode = mode;
    switch (mode) {
        case 0: s.pauseFullscreen=true;  s.pauseMaximized=true;  s.pauseFocused=false; break; // Maximized + Fullscreen
        case 1: s.pauseFullscreen=true;  s.pauseMaximized=false; s.pauseFocused=false; break; // Fullscreen only
        case 2: s.pauseFullscreen=true;  s.pauseMaximized=true;  s.pauseFocused=true;  break; // Foreground focused
        case 3: s.pauseFullscreen=false; s.pauseMaximized=false; s.pauseFocused=false; break; // Never pause
    }
}

Settings loadSettings() {
    Settings s;
    std::ifstream in(cfgPath().c_str(), std::ios::binary);
    if (!in) return s;
    std::string line;
    while (std::getline(in, line)) {
        size_t eq = line.find('='); if (eq == std::string::npos) continue;
        std::string k = line.substr(0, eq), v = line.substr(eq + 1);
        while (!v.empty() && (v.back()=='\r'||v.back()=='\n')) v.pop_back();
        auto on = [&](bool& b){ b = (v=="1"||v=="on"||v=="true"); };
        if (k=="targetFps") s.targetFps = atoi(v.c_str());
        else if (k=="quality") s.quality = atoi(v.c_str());
        else if (k=="speed") s.speed = atof(v.c_str());
        else if (k=="sound") on(s.sound);
        else if (k=="autoPauseMode") s.autoPauseMode = atoi(v.c_str());
        else if (k=="pauseFullscreen") on(s.pauseFullscreen);
        else if (k=="pauseMaximized") on(s.pauseMaximized);
        else if (k=="pauseFocused") on(s.pauseFocused);
        else if (k=="pauseBattery") on(s.pauseBattery);
        else if (k=="lowEndMode") on(s.lowEndMode);
        else if (k=="autoStart") on(s.autoStart);
        else if (k=="lastMedia") {
            int len = MultiByteToWideChar(CP_UTF8,0,v.c_str(),-1,nullptr,0);
            s.lastMedia.assign(len?len-1:0,0); if (len>1) MultiByteToWideChar(CP_UTF8,0,v.c_str(),-1,&s.lastMedia[0],len);
        }
    }
    return s;
}

void saveSettings(const Settings& s) {
    std::ofstream out(cfgPath().c_str(), std::ios::binary|std::ios::trunc);
    if (!out) return;
    out << "targetFps=" << s.targetFps << "\n";
    out << "quality=" << s.quality << "\n";
    out << "speed=" << s.speed << "\n";
    out << "sound=" << (s.sound?1:0) << "\n";
    out << "autoPauseMode=" << s.autoPauseMode << "\n";
    out << "pauseFullscreen=" << (s.pauseFullscreen?1:0) << "\n";
    out << "pauseMaximized=" << (s.pauseMaximized?1:0) << "\n";
    out << "pauseFocused=" << (s.pauseFocused?1:0) << "\n";
    out << "pauseBattery=" << (s.pauseBattery?1:0) << "\n";
    out << "lowEndMode=" << (s.lowEndMode?1:0) << "\n";
    out << "autoStart=" << (s.autoStart?1:0) << "\n";
    int len = WideCharToMultiByte(CP_UTF8,0,s.lastMedia.c_str(),-1,nullptr,0,nullptr,nullptr);
    std::string m(len?len-1:0,0); if (len>1) WideCharToMultiByte(CP_UTF8,0,s.lastMedia.c_str(),-1,&m[0],len,nullptr,nullptr);
    out << "lastMedia=" << m << "\n";
}

bool autoStartEnabled() {
    HKEY key; if (RegOpenKeyExW(HKEY_CURRENT_USER, kRunKey, 0, KEY_QUERY_VALUE, &key) != ERROR_SUCCESS) return false;
    DWORD type=0,size=0; LONG r = RegQueryValueExW(key, kValueName, nullptr, &type, nullptr, &size);
    RegCloseKey(key); return r == ERROR_SUCCESS;
}

bool autoStartSet(bool on, const std::wstring& exePath, const std::wstring& args) {
    HKEY key; if (RegCreateKeyExW(HKEY_CURRENT_USER, kRunKey, 0, nullptr, 0, KEY_SET_VALUE, nullptr, &key, nullptr) != ERROR_SUCCESS) return false;
    bool ok;
    if (on) {
        std::wstring cmd = L"\"" + exePath + L"\"" + (args.empty()?L"":L" " + args);
        ok = RegSetValueExW(key, kValueName, 0, REG_SZ, (const BYTE*)cmd.c_str(), (DWORD)((cmd.size()+1)*sizeof(wchar_t))) == ERROR_SUCCESS;
    } else {
        LONG r = RegDeleteValueW(key, kValueName); ok = (r == ERROR_SUCCESS || r == ERROR_FILE_NOT_FOUND);
    }
    RegCloseKey(key); return ok;
}

}
