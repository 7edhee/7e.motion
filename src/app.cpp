#include "app.h"
#include "engine.h"
#include "settings.h"
#include "library.h"
#include "update.h"
#include "hardware.h"

#include <windows.h>
#include <shellapi.h>
#include <commdlg.h>

#include <cstdio>
#include <string>
#include <vector>

#ifndef SEVEN_VERSION
#define SEVEN_VERSION "1.0.0"
#endif

namespace sevene {

namespace {

// ASCII logo, bold + fill: solid block 7e.motion.
const char* kLogo[] = {
    "███████╗███████╗   ███╗   ███╗ ██████╗ ████████╗██╗ ██████╗ ███╗   ██╗",
    "╚════██║██╔════╝   ████╗ ████║██╔═══██╗╚══██╔══╝██║██╔═══██╗████╗  ██║",
    "    ██╔╝█████╗     ██╔████╔██║██║   ██║   ██║   ██║██║   ██║██╔██╗ ██║",
    "   ██╔╝ ██╔══╝     ██║╚██╔╝██║██║   ██║   ██║   ██║██║   ██║██║╚██╗██║",
    "   ██║  ███████╗██╗██║ ╚═╝ ██║╚██████╔╝   ██║   ██║╚██████╔╝██║ ╚████║",
    "   ╚═╝  ╚══════╝╚═╝╚═╝     ╚═╝ ╚═════╝    ╚═╝   ╚═╝ ╚═════╝ ╚═╝  ╚═══╝",
};

std::string header(const std::string& updateNotice = "") {
    std::string f = color::reset; f += "\x1b[H";
    f += "\n"; f += color::accent; f += color::bold;
    for (const char* l : kLogo) { f += "  "; f += l; f += "\n"; }
    f += color::reset;
    f += color::gray; f += "  terminal live wallpaper · v"; f += SEVEN_VERSION; f += color::accentDim;
    f += color::reset; f += color::accent; f += " by 7edhee"; f += color::reset; f += "\n";
    if (!updateNotice.empty()) { f += color::warn; f += "  "; f += updateNotice; f += color::reset; f += "\n"; }
    f += "\n";
    return f;
}

std::string wtoa(const std::wstring& w) {
    int len = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), -1, nullptr, 0, nullptr, nullptr);
    std::string s(len ? len - 1 : 0, 0); if (len > 1) WideCharToMultiByte(CP_UTF8, 0, w.c_str(), -1, &s[0], len, nullptr, nullptr); return s;
}

std::wstring exePath() { wchar_t b[MAX_PATH] = {0}; GetModuleFileNameW(nullptr, b, MAX_PATH); return b; }

// native Windows file picker; VIDEO FILES ONLY; nothing listed in terminal.
std::wstring pickNativeVideoFile() {
    wchar_t buf[MAX_PATH] = {0};
    OPENFILENAMEW ofn{};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = GetConsoleWindow();
    ofn.lpstrFilter =
        L"Video files\0*.mp4;*.mkv;*.mov;*.webm;*.avi;*.m4v;*.wmv\0";  // video only
    ofn.lpstrFile = buf;
    ofn.nMaxFile = MAX_PATH;
    ofn.lpstrTitle = L"Choose a video wallpaper";
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_EXPLORER | OFN_NOCHANGEDIR;
    return GetOpenFileNameW(&ofn) ? std::wstring(buf) : std::wstring();
}

} // namespace

App::App() {
    term_.title(L"7e.motion");
    m_settings = loadSettings();
    lastMedia_ = m_settings.lastMedia;
    // automatic performance configuration from detected hardware
    if (m_settings.autoPerformance) { autoPerformance(m_settings); saveSettings(m_settings); }
}

void App::applyWallpaper() {
    std::wstring media = pickNativeVideoFile();   // file manager; no terminal listing; video only
    applyWallpaperFrom(media);
}

void App::applyWallpaperFrom(std::wstring media) {
    if (media.empty()) return;
    if (GetFileAttributesW(media.c_str()) == INVALID_FILE_ATTRIBUTES) return;
    lastMedia_ = media;
    m_settings.lastMedia = media;
    addToLibrary(media);                          // remember previously uploaded wallpapers
    saveSettings(m_settings);
    restartWallpaper();
}

void App::restartWallpaper() {
    if (lastMedia_.empty()) return;
    // verify file still exists
    if (GetFileAttributesW(lastMedia_.c_str()) == INVALID_FILE_ATTRIBUTES) return;
    // stop any current engine, let it release, then relaunch detached hidden
    stopWallpaper();
    Sleep(150);
    std::wstring exe = exePath();
    std::wstring params = L"--render \"" + lastMedia_ + L"\"";
    SHELLEXECUTEINFOW sei{}; sei.cbSize = sizeof(sei); sei.fMask = SEE_MASK_NOCLOSEPROCESS;
    sei.lpVerb = L"open"; sei.lpFile = exe.c_str(); sei.lpParameters = params.c_str();
    sei.nShow = SW_HIDE;
    if (ShellExecuteExW(&sei)) { if (sei.hProcess) CloseHandle(sei.hProcess); }
}

void App::stopWallpaper() {
    if (HANDLE ev = OpenEventW(EVENT_MODIFY_STATE, FALSE, L"Local\\7eMotionStop")) { SetEvent(ev); CloseHandle(ev); }
}

void App::myWallpapers() {
    int sel = 0;
    while (true) {
        std::vector<SavedWallpaper> saved = loadLibrary();
        int N = (int)saved.size();
        int total = N + 1; // + back
        std::string f = header(m_updateNotice);
        f += color::accent; f += color::bold; f += "  My Wallpapers"; f += color::reset; f += "\n";
        f += color::faint; f += "  previously uploaded · enter re-apply · x remove"; f += color::reset; f += "\n\n";
        if (N == 0) { f += color::gray; f += "  (none yet - upload a video)\n"; f += color::reset; }
        for (int i = 0; i < N; ++i) {
            if (i == sel) { f += color::accent; f += "  > "; f += color::bold; f += wtoa(saved[i].name); f += color::reset; }
            else { f += color::faint; f += "    "; f += color::reset; f += color::gray; f += wtoa(saved[i].name); f += color::reset; }
            f += color::faint; f += "  "; f += wtoa(saved[i].path); f += color::reset; f += "\n";
        }
        // back
        int backIdx = N;
        if (backIdx == sel) { f += color::accent; f += "  > "; f += color::bold; f += "Back"; f += color::reset; }
        else { f += color::faint; f += "    "; f += color::reset; f += color::gray; f += "Back"; f += color::reset; }
        f += "\n\n"; f += color::faint; f += "  up/down · enter apply · x remove · esc back"; f += color::reset;
        term_.present(f);

        KeyEvent ev = term_.readKey(); char c = (char)(ev.ch | 0x20);
        if (ev.key == Key::Up || c == 'k' || c == 'w') sel = (sel - 1 + total) % total;
        else if (ev.key == Key::Down || c == 'j' || c == 's') sel = (sel + 1) % total;
        else if (ev.key == Key::Escape) return;
        else if (ev.key == Key::Enter) {
            if (sel == backIdx) return;
            if (sel < N) applyWallpaperFrom(saved[sel].path);
        }
        else if ((c == 'x' || c == 'd') && sel < N) { removeFromLibrary(saved[sel].path); if (sel >= N - 1) sel = N - 1; if (sel < 0) sel = 0; }
    }
}

void App::checkUpdates(bool announce) {
    std::string err;
    UpdateInfo info = checkUpdate("7edhee/7e.motion", SEVEN_VERSION, err);
    if (info.available) {
        m_updateNotice = "Update available: v" + info.latest + " (you have v" + SEVEN_VERSION + ")";
        m_latestVersion = info.latest; m_updateUrl = info.downloadUrl;
    } else { m_updateNotice.clear(); }
    if (!announce) return;

    std::string f = header();
    f += color::accent; f += color::bold; f += "  Update"; f += color::reset; f += "\n\n";
    if (info.available) {
        f += color::warn; f += "  Update available: v" + info.latest + "\n"; f += color::reset;
        f += color::gray; f += "  you have v" + std::string(SEVEN_VERSION) + "\n\n"; f += color::reset;
        if (!info.changelog.empty()) { f += color::gray; f += info.changelog + "\n\n"; f += color::reset; }
        f += color::faint; f += "  press enter to download & restart · esc cancel"; f += color::reset;
        term_.present(f);
        KeyEvent ev = term_.readKey();
        if (ev.key == Key::Enter) {
            // download + restart
            std::string e;
            std::wstring dest = exePath() + L".update";
            term_.present(header() + std::string(color::gray) + "  Downloading v" + info.latest + "...\n" + color::reset);
            if (downloadFile(info.downloadUrl, dest, e) && applyUpdateAndRestart(dest, e)) { ExitProcess(0); }
            term_.present(header() + std::string(color::err) + "  Update failed: " + e + "\n" + color::reset + color::faint + "  any key" + color::reset);
            term_.readKey();
        }
    } else {
        f += color::ok; f += "  You're on the latest version (v" + std::string(SEVEN_VERSION) + ").\n"; f += color::reset;
        if (!err.empty()) { f += color::gray; f += "  (" + err + ")\n"; f += color::reset; }
        f += "\n"; f += color::faint; f += "  any key"; f += color::reset;
        term_.present(f); term_.readKey();
    }
}

void App::about() {
    std::string f = header();
    f += color::gray;
    f += "  7e.motion v" + std::string(SEVEN_VERSION) + " - tiny terminal live-wallpaper for Windows.\n";
    f += "  by "; f += color::accent; f += "7edhee"; f += color::gray; f += ".\n\n";
    f += "  Hardware video via Media Foundation + Direct3D 11. No Electron. No Chromium.\n";
    f += "  Auto-performance configures quality/FPS from your CPU/RAM/GPU.\n";
    f += "  Minimized RAM/CPU; pauses when covered.\n";
    f += "  Self-update checks your GitHub releases.\n\n";
    f += color::reset; f += color::faint; f += "  any key back"; f += color::reset;
    term_.present(f); term_.readKey();
}

void App::license() {
    std::string text;
    { wchar_t exe[MAX_PATH]={0}; GetModuleFileNameW(nullptr,exe,MAX_PATH); std::wstring p=exe; size_t s=p.find_last_of(L"\\/"); if(s!=std::wstring::npos)p.resize(s); std::string path=wtoa(p)+"\\LICENSE";
      std::string buf; FILE* f=nullptr; fopen_s(&f,path.c_str(),"rb"); if(f){ char tmp[4096]; size_t n; while((n=fread(tmp,1,sizeof tmp,f))>0) buf.append(tmp,n); fclose(f);} text=buf; }
    if (text.empty()) text = "7e.motion - Proprietary License\n\nCopyright (c) 2026 7edhee. All rights reserved.\n\nThis software is NOT open source. No permission to copy, modify, distribute, sublicense, or sell.\n\nTHE SOFTWARE IS PROVIDED \"AS IS\", WITHOUT WARRANTY OF ANY KIND.";
    std::string f = header();
    f += color::accent; f += color::bold; f += "  License"; f += color::reset; f += "\n\n";
    // simple wrap
    std::string line;
    for (char ch : text) { if (ch=='\n'){ f += color::gray; f += "  " + line + "\n"; f += color::reset; line.clear(); } else if (ch!='\r') line += ch; if (line.size()>90){ f+=color::gray+std::string("  ")+line+"\n"+color::reset; line.clear(); } }
    if (!line.empty()) { f += color::gray; f += "  " + line + "\n"; f += color::reset; }
    f += "\n"; f += color::faint; f += "  any key back"; f += color::reset;
    term_.present(f); term_.readKey();
}

void App::settings() {
    int sel = 0;
    const char* kAutoPause[] = { "Maximized + Fullscreen", "Fullscreen only", "App focused", "Never" };

    struct Row { bool header; std::string text; std::string value; int action; };
<<<<<<< HEAD
    enum { A_PERF=0, A_PAUSEMODE, A_PFS, A_PMAX, A_PFOCUS, A_PBATT, A_QUALITY, A_FPS, A_LOWEND, A_SPEED, A_SOUND, A_AUTOSTART };

    // actions for selectable rows only; selection index maps to selectable[sel]
    struct Selectable { int rowIndex; int action; };
=======
    // action ids
    enum {
        A_PERF=0, A_PAUSEMODE, A_PFS, A_PMAX, A_PFOCUS, A_PBATT,
        A_QUALITY, A_FPS, A_LOWEND, A_SPEED, A_SOUND, A_AUTOSTART
    };
>>>>>>> origin/main

    while (true) {
        Settings& s = m_settings;
        std::vector<Row> rows;
        auto headerRow = [&](const char* t){ rows.push_back({ true, t, "", -1 }); };
        auto item = [&](const std::string& label, const std::string& val, int act){ rows.push_back({ false, label, val, act }); };
        char speedBuf[32]; std::snprintf(speedBuf, sizeof(speedBuf), "%.2gx", s.speed);
<<<<<<< HEAD
=======

        // ---- PERFORMANCE ----
        headerRow("PERFORMANCE");
        item("Auto performance", s.autoPerformance ? "on" : "off", A_PERF);
        item("Quality", kQualityNames[s.lowEndMode ? 1 : s.quality], A_QUALITY);
        item("Target FPS", std::to_string(s.effectiveFps()), A_FPS);
        item("Low-end mode", s.lowEndMode ? "on" : "off", A_LOWEND);

        // ---- PLAYBACK ----
        headerRow("PLAYBACK");
        item("Playback speed", speedBuf, A_SPEED);
        item("Sound", s.sound ? "on" : "off", A_SOUND);

        // ---- AUTO-PAUSE ----
        headerRow("AUTO-PAUSE");
        item("Auto-pause mode", kAutoPause[s.autoPauseMode], A_PAUSEMODE);
        item("Pause when fullscreen", s.pausingFullscreen() ? "on" : "off", A_PFS);
        item("Pause when maximized", s.pausingMaximized() ? "on" : "off", A_PMAX);
        item("Pause when app focused", s.pausingFocused() ? "on" : "off", A_PFOCUS);
        item("Pause on battery", s.pausingBattery() ? "on" : "off", A_PBATT);

        // ---- STARTUP ----
        headerRow("STARTUP");
        item("Auto start (tray only)", s.autoStart ? "on" : "off", A_AUTOSTART);

        // count selectable
        int total = 0; for (auto& r : rows) if (!r.header) ++total;
        if (sel >= total) sel = total - 1; if (sel < 0) sel = 0;
>>>>>>> origin/main

        headerRow("PERFORMANCE");
        item("Auto performance", s.autoPerformance ? "on" : "off", A_PERF);
        item("Quality", kQualityNames[s.lowEndMode ? 1 : s.quality], A_QUALITY);
        item("Target FPS", std::to_string(s.effectiveFps()), A_FPS);
        item("Low-end mode", s.lowEndMode ? "on" : "off", A_LOWEND);

        headerRow("PLAYBACK");
        item("Playback speed", speedBuf, A_SPEED);
        item("Sound", s.sound ? "on" : "off", A_SOUND);

        headerRow("AUTO-PAUSE");
        item("Auto-pause mode", kAutoPause[s.autoPauseMode], A_PAUSEMODE);
        item("Pause when fullscreen", s.pausingFullscreen() ? "on" : "off", A_PFS);
        item("Pause when maximized", s.pausingMaximized() ? "on" : "off", A_PMAX);
        item("Pause when app focused", s.pausingFocused() ? "on" : "off", A_PFOCUS);
        item("Pause on battery", s.pausingBattery() ? "on" : "off", A_PBATT);

        headerRow("STARTUP");
        item("Auto start (tray only)", s.autoStart ? "on" : "off", A_AUTOSTART);

        // selectable list
        std::vector<Selectable> selRows;
        for (int i = 0; i < (int)rows.size(); ++i) if (!rows[i].header) selRows.push_back({ i, rows[i].action });
        int total = (int)selRows.size();
        if (sel >= total) sel = total - 1; if (sel < 0) sel = 0;

        // chosen physical row
        int chosenRow = selRows[sel].rowIndex;

        // ---- header ----
        std::string f = header(m_updateNotice);
        f += color::accent; f += color::bold; f += "  Settings"; f += color::reset; f += "\n";
        { char info[160]; std::snprintf(info, sizeof(info), "  this PC: %s · %d cores · %d GB · %d MB VRAM",
                tierName(s.detectedTier), s.detectedCores, s.detectedRamGB, s.detectedVramMB);
          f += color::faint; f += info; f += color::reset; f += "\n"; }
<<<<<<< HEAD
        f += color::faint; f += "  grouped · saved automatically"; f += color::reset; f += "\n\n";

        // ---- scrollable window ----
        int headerLines = 3; // app header inside header()
        int topUsed = (int)(f.size()); // not byte count of screen lines; recompute simply
        int screenRows = term_.rows(); if (screenRows < 8) screenRows = 8;
        // count lines currently in f
        int linesNow = 0; for (char ch : f) if (ch=='\n') ++linesNow;
        int budget = screenRows - linesNow - 3; if (budget < 4) budget = 4;

        // pick a window of PHYSICAL rows so `chosenRow` is visible; include headers within window
        int first = 0; int last = (int)rows.size();
        if ((int)rows.size() > budget) {
            // scroll by physical index, keep selected visible
            first = chosenRow - budget / 2; if (first < 0) first = 0;
            if (first > (int)rows.size() - budget) first = (int)rows.size() - budget; if (first < 0) first = 0;
            last = first + budget; if (last > (int)rows.size()) last = (int)rows.size();
        }
        (void)headerLines; (void)topUsed;

        if (first > 0) { f += color::faint; f += "  ▲ more\n"; f += color::reset; }

        int idx = -1; // selectable index
        for (int i = first; i < last; ++i) {
            const Row& r = rows[i];
            if (r.header) { f += "\n"; f += color::accent; f += color::bold; f += "  "; f += r.text; f += color::reset; f += "\n"; continue; }
            ++idx;
            bool s2 = (i == chosenRow);
            if (s2) { f += color::accent; f += "  > "; f += color::bold; f += r.text; f += color::reset; }
            else { f += color::faint; f += "    "; f += color::reset; f += color::gray; f += r.text; f += color::reset; }
            f += color::accentDim; f += "  "; f += r.value; f += color::reset; f += "\n";
        }
        if (last < (int)rows.size()) { f += color::faint; f += "  ▼ more\n"; f += color::reset; }

        f += "\n"; f += color::faint; f += "  up/down · enter · esc back"; f += color::reset;
        term_.present(f); // flicker-free synchronized render
=======
        f += color::faint; f += "  grouped · wallpaper + performance · saved automatically"; f += color::reset; f += "\n";

        int idx = -1;
        for (auto& r : rows) {
            if (r.header) { f += "\n"; f += color::accent; f += color::bold; f += "  "; f += r.text; f += color::reset; f += "\n"; continue; }
            ++idx;
            if (idx == sel) { f += color::accent; f += "  > "; f += color::bold; f += r.text; f += color::reset; }
            else { f += color::faint; f += "    "; f += color::reset; f += color::gray; f += r.text; f += color::reset; }
            // align values in a column
            f += color::accentDim; f += "  "; f += r.value; f += color::reset; f += "\n";
        }
        f += "\n"; f += color::faint; f += "  up/down · enter toggle/change · esc back"; f += color::reset;
        term_.clear(); term_.present(f);
>>>>>>> origin/main

        KeyEvent ev = term_.readKey(); char c = (char)(ev.ch | 0x20);
        if (ev.key == Key::Up || c == 'k' || c == 'w') sel = (sel - 1 + total) % total;
        else if (ev.key == Key::Down || c == 'j' || c == 's') sel = (sel + 1) % total;
        else if (ev.key == Key::Escape) return;
        else if (ev.key == Key::Enter) {
<<<<<<< HEAD
            int a = selRows[sel].action;
=======
            // find selected action
            int a = -1; int k = -1;
            for (auto& r : rows) { if (r.header) continue; ++k; if (k == sel) { a = r.action; break; } }
>>>>>>> origin/main
            switch (a) {
                case A_PERF: s.autoPerformance = !s.autoPerformance; if (s.autoPerformance) autoPerformance(s); break;
                case A_PAUSEMODE: { int m = (s.autoPauseMode + 1) % 4; applyAutoPauseMode(s, m); break; }
                case A_PFS: s.pauseFullscreen = !s.pauseFullscreen; break;
                case A_PMAX: s.pauseMaximized = !s.pauseMaximized; break;
                case A_PFOCUS: s.pauseFocused = !s.pauseFocused; break;
                case A_PBATT: s.pauseBattery = !s.pauseBattery; break;
                case A_QUALITY: s.quality = (s.quality + 1) % 4; s.autoPerformance = false; break;
                case A_FPS: { int idx=0; for(int i=0;i<6;++i) if(kFpsOptions[i]==s.targetFps){idx=i;break;} s.targetFps=kFpsOptions[(idx+1)%6]; s.autoPerformance=false; break; }
                case A_LOWEND: s.lowEndMode = !s.lowEndMode; break;
                case A_SPEED: { int idx=0; for(int i=0;i<7;++i) if(kSpeedOptions[i]==s.speed){idx=i;break;} s.speed=kSpeedOptions[(idx+1)%7]; break; }
                case A_SOUND: s.sound = !s.sound; break;
                case A_AUTOSTART: { s.autoStart = !s.autoStart; autoStartSet(s.autoStart, exePath(), s.lastMedia.empty()?L"--startup":L"--startup \""+s.lastMedia+L"\""); break; }
            }
            saveSettings(s);
<<<<<<< HEAD
            // do NOT spawn/restart per keypress; changes persist + apply on next apply/launch. Apply live without respawning here.
            if (!s.lastMedia.empty()) { /* engine reads 7e.motion.cfg on reload; no per-key flicker */ }
=======
            if (!s.lastMedia.empty()) restartWallpaper();
>>>>>>> origin/main
        }
    }
}

void App::menu() {
    int sel = 0;
    while (true) {
        const char* base[] = { "Apply wallpaper", "My Wallpapers", "Settings", "Stop wallpaper", "About", "License", "Quit" };
        int baseN = 7;
        bool upd = !m_updateNotice.empty();
        int N = upd ? baseN + 1 : baseN;
        std::string f = header(m_updateNotice);
        if (upd) {
            if (sel == 0) { f += color::warn; f += "  > "; f += color::bold; f += "Update available (v" + m_latestVersion + ")"; f += color::reset; }
            else { f += color::warn; f += "    Update available (v" + m_latestVersion + ")"; f += color::reset; }
            f += "\n";
        }
        for (int i = 0; i < baseN; ++i) {
            int idx = upd ? i + 1 : i;
            if (idx == sel) { f += color::accent; f += "  > "; f += color::bold; f += base[i]; f += color::reset; }
            else { f += color::faint; f += "    "; f += color::reset; f += color::gray; f += base[i]; f += color::reset; }
            f += "\n";
        }
        f += "\n"; f += color::faint; f += "  up/down · enter · esc quit"; f += color::reset;
<<<<<<< HEAD
        term_.present(f); // flicker-free; clears line+to-end; no overlap with previous page
=======
        term_.clear(); term_.present(f); // full redraw; no overlap with previous page
>>>>>>> origin/main

        KeyEvent ev = term_.readKey(); char c = (char)(ev.ch | 0x20);
        if (ev.key == Key::Up || c == 'k' || c == 'w') sel = (sel - 1 + N) % N;
        else if (ev.key == Key::Down || c == 'j' || c == 's') sel = (sel + 1) % N;
        else if (ev.key == Key::Escape) return;
        else if (ev.key == Key::Enter) {
            if (upd && sel == 0) { checkUpdates(true); }
            else {
                int b = upd ? sel - 1 : sel;
                if (b == 0) applyWallpaper();
                else if (b == 1) myWallpapers();
                else if (b == 2) settings();
                else if (b == 3) stopWallpaper();
                else if (b == 4) about();
                else if (b == 5) license();
                else if (b == 6) return;
            }
        }
    }
}

int App::run() {
    checkUpdates(false);   // update check on launch; "Update available" in app
    menu();
    return 0;
}

}
