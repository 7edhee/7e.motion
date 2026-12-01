#include "app.h"
#include "engine.h"

#include <windows.h>
#include <commdlg.h>
#include <shellapi.h>

#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>

namespace sevene {

namespace {

// ASCII logo (figlet "doom").
const char* kLogo[] = {
    " ______                    _   _",
    "|___  /                   | | (_)",
    "   / /__   _ __ ___   ___ | |_ _  ___  _ __",
    "  / / _ \\ | '_ ` _ \\ / _ \\| __| |/ _ \\| '_ \\",
    "./ /  __/_| | | | | | (_) | |_| | (_) | | | |",
    "\\_/ \\___(_)_| |_| |_|\\___/ \\__|_|\\___/|_| |_|",
};

std::string header() {
    std::string f = color::reset; f += "\x1b[H";
    f += "\n"; f += color::accent; f += color::bold;
    for (const char* l : kLogo) { f += "  "; f += l; f += "\n"; }
    f += color::reset; f += color::gray; f += "  terminal live wallpaper · v"; f += SEVEN_VERSION; f += color::reset; f += "\n\n";
    return f;
}

bool isMediaFile(const std::wstring& name) {
    size_t dot = name.find_last_of(L'.'); if (dot == std::wstring::npos) return false;
    std::wstring e = name.substr(dot); for (auto& c : e) c = (wchar_t)towlower(c);
    static const wchar_t* exts[] = { L".mp4",L".mkv",L".mov",L".webm",L".avi",L".m4v",L".wmv",L".gif",L".png",L".jpg",L".jpeg",L".bmp" };
    for (auto x : exts) if (e == x) return true; return false;
}

std::string wtoa(const std::wstring& w) {
    int len = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), -1, nullptr, 0, nullptr, nullptr);
    std::string s(len ? len - 1 : 0, 0); if (len > 1) WideCharToMultiByte(CP_UTF8, 0, w.c_str(), -1, &s[0], len, nullptr, nullptr); return s;
}

// ---- TUI file browser (no typing) ------------------------------------------
struct Entry { std::wstring name; bool isDir; };

std::vector<Entry> listDir(const std::wstring& dir, bool& ok) {
    std::vector<Entry> out; ok = false;
    std::wstring pattern = dir;
    if (!pattern.empty() && pattern.back() != L'\\' && pattern.back() != L'/') pattern += L'\\';
    pattern += L'*';
    WIN32_FIND_DATAW fd{}; HANDLE h = FindFirstFileW(pattern.c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return out;
    ok = true;
    do {
        std::wstring n = fd.cFileName;
        if (n == L"." ) continue;
        bool isDir = (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
        if (isDir) {
            if (n == L"..") { out.insert(out.begin(), { L"..", true }); continue; }
            if (!n.empty() && n.front() == L'.') continue; // hide dot-dirs
            out.push_back({ n, true });
        } else if (isMediaFile(n)) {
            out.push_back({ n, false });
        }
    } while (FindNextFileW(h, &fd));
    FindClose(h);
    // dirs first (keep ".." at top), then files; alphabetical
    auto begin = (!out.empty() && out.front().name == L"..") ? out.begin() + 1 : out.begin();
    std::sort(begin, out.end(), [](const Entry& a, const Entry& b) {
        if (a.isDir != b.isDir) return a.isDir > b.isDir;
        std::wstring x = a.name, y = b.name; for (auto& c : x) c = (wchar_t)towlower(c); for (auto& c : y) c = (wchar_t)towlower(c);
        return x < y;
    });
    return out;
}

std::wstring joinPath(const std::wstring& dir, const std::wstring& name) {
    if (name == L"..") {
        // go up one
        std::wstring d = dir;
        while (!d.empty() && (d.back() == L'\\' || d.back() == L'/')) d.pop_back();
        size_t slash = d.find_last_of(L"\\/"); if (slash == std::wstring::npos) return d;
        return d.substr(0, slash);
    }
    std::wstring d = dir; if (!d.empty() && d.back() != L'\\' && d.back() != L'/') d += L'\\'; return d + name;
}

std::wstring startDir() {
    wchar_t buf[MAX_PATH] = {0};
    if (GetCurrentDirectoryW(MAX_PATH, buf)) return buf;
    return L"C:\\";
}

} // namespace

App::App() { term_.title(L"7e.motion"); m_settings = loadSettings(); lastMedia_ = m_settings.lastMedia; }

std::wstring App::pickFile(const std::wstring& prompt) {
    std::wstring dir = startDir();
    int sel = 0;
    while (true) {
        bool ok = false; std::vector<Entry> entries = listDir(dir, ok);
        if (entries.empty()) entries.push_back({ L"..", true });
        if (sel >= (int)entries.size()) sel = (int)entries.size() - 1;
        if (sel < 0) sel = 0;

        std::string f = header();
        f += color::accent; f += color::bold; f += "  "; f += wtoa(prompt); f += color::reset; f += "\n";
        f += color::faint; f += "  "; f += wtoa(dir); f += color::reset; f += "\n\n";

        // windowed list
        int rows = term_.rows(); int budget = rows - 12; if (budget < 4) budget = 4;
        int first = 0; if ((int)entries.size() > budget) { first = sel - budget / 2; if (first < 0) first = 0; if (first > (int)entries.size() - budget) first = (int)entries.size() - budget; }
        int last = std::min((int)entries.size(), first + budget);

        for (int i = first; i < last; ++i) {
            const Entry& e = entries[i]; bool s = (i == sel);
            if (s) { f += color::accent; f += color::bold; f += "  > "; f += color::reset; f += color::accent; }
            else { f += color::faint; f += "    "; f += color::reset; f += color::gray; }
            if (e.isDir) { f += "["; f += wtoa(e.name); f += "]"; }
            else { f += wtoa(e.name); }
            f += color::reset; f += "\n";
        }
        f += "\n"; f += color::faint; f += "  up/down  enter open/select  backspace up  esc cancel"; f += color::reset;
        term_.present(f);

        KeyEvent ev = term_.readKey(); char c = (char)(ev.ch | 0x20);
        if (ev.key == Key::Up || c == 'k' || c == 'w') sel = (sel - 1 + (int)entries.size()) % (int)entries.size();
        else if (ev.key == Key::Down || c == 'j' || c == 's') sel = (sel + 1) % (int)entries.size();
        else if (ev.key == Key::Backspace || ev.key == Key::Left) { dir = joinPath(dir, L".."); sel = 0; }
        else if (ev.key == Key::Escape) return L"";
        else if (ev.key == Key::Enter) {
            const Entry& e = entries[sel];
            if (e.isDir) { dir = joinPath(dir, e.name); sel = 0; }
            else return joinPath(dir, e.name); // select file - no typing
        }
    }
}

std::wstring pickNativeFile();

void App::applyWallpaper() {
    // choose how to add wallpaper
    std::wstring media;
    {
        // method menu
        int sel = 0; const char* opts[] = { "Upload from file manager", "Browse files in terminal" }; const int n = 2;
        while (true) {
            std::string f = header();
            f += color::accent; f += color::bold; f += "  Add wallpaper"; f += color::reset; f += "\n\n";
            for (int i = 0; i < n; ++i) {
                if (i == sel) { f += color::accent; f += "  > "; f += color::bold; f += opts[i]; f += color::reset; }
                else { f += color::faint; f += "    "; f += color::reset; f += color::gray; f += opts[i]; f += color::reset; }
                f += "\n";
            }
            f += "\n"; f += color::faint; f += "  up/down · enter · esc"; f += color::reset;
            term_.present(f);
            KeyEvent ev = term_.readKey(); char c = (char)(ev.ch | 0x20);
            if (ev.key == Key::Up || c == 'k' || c == 'w') sel = (sel - 1 + n) % n;
            else if (ev.key == Key::Down || c == 'j' || c == 's') sel = (sel + 1) % n;
            else if (ev.key == Key::Escape) return;
            else if (ev.key == Key::Enter) {
                if (sel == 0) media = pickNativeFile();   // native file manager; nothing listed in terminal
                else media = pickFile(L"Choose a video/image file"); // terminal file browser
                break;
            }
        }
    }
    applyWallpaperFrom(media);
}

// native Windows file picker; no file listing shown in the terminal
std::wstring pickNativeFile() {
    wchar_t buf[MAX_PATH] = {0};
    OPENFILENAMEW ofn{};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = GetConsoleWindow();
    ofn.lpstrFilter =
        L"Media files\0*.mp4;*.mkv;*.mov;*.webm;*.avi;*.m4v;*.wmv;*.gif;*.png;*.jpg;*.jpeg;*.bmp\0All files\0*.*\0";
    ofn.lpstrFile = buf;
    ofn.nMaxFile = MAX_PATH;
    ofn.lpstrTitle = L"Choose a wallpaper";
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_EXPLORER | OFN_NOCHANGEDIR;
    return GetOpenFileNameW(&ofn) ? std::wstring(buf) : std::wstring();
}

void App::applyWallpaperFrom(std::wstring media) {
    if (media.empty()) return;
    if (GetFileAttributesW(media.c_str()) == INVALID_FILE_ATTRIBUTES) return;
    lastMedia_ = media;
    m_settings.lastMedia = media;
    saveSettings(m_settings); // engine reads 7e.motion.cfg
    restartWallpaper();
}

void App::restartWallpaper() {
    // stop existing then start
    stopWallpaper();
    wchar_t exe[MAX_PATH] = {0}; GetModuleFileNameW(nullptr, exe, MAX_PATH);
    std::wstring params = L"--render \"" + lastMedia_ + L"\"";
    ShellExecuteW(nullptr, L"open", exe, params.c_str(), nullptr, SW_HIDE);
}
void App::stopWallpaper() {
    if (HANDLE ev = OpenEventW(EVENT_MODIFY_STATE, FALSE, L"Local\\7eMotionStop")) { SetEvent(ev); CloseHandle(ev); }
}

void App::about() {
    std::string f = header();
    f += color::gray;
    f += "  A tiny, from-scratch terminal live-wallpaper app for Windows.\n";
    f += "  Hardware video via Media Foundation. No Electron. No Chromium.\n";
    f += "  No network. No tracking. No credits to other projects.\n";
    f += "  Background footprint minimized; pauses when covered.\n\n";
    f += color::reset; f += color::faint; f += "  any key to go back"; f += color::reset;
    term_.present(f); term_.readKey();
}

void App::settings() {
    int sel = 0; const int N = 11;
    const char* kAutoPause[] = { "Maximized + Fullscreen", "Fullscreen only", "App focused", "Never" };
    while (true) {
        Settings& s = m_settings;
        std::string rows[N];
        rows[0]  = std::string("Auto-pause mode") + "    " + kAutoPause[s.autoPauseMode];
        rows[1]  = std::string("Pause when fullscreen") + "    " + (s.pausingFullscreen() ? "on" : "off");
        rows[2]  = std::string("Pause when maximized") + "    " + (s.pausingMaximized() ? "on" : "off");
        rows[3]  = std::string("Pause when app focused") + "    " + (s.pausingFocused() ? "on" : "off");
        rows[4]  = std::string("Pause on battery") + "    " + (s.pausingBattery() ? "on" : "off");
        rows[5]  = std::string("Quality") + "    " + kQualityNames[s.lowEndMode ? 1 : s.quality];
        rows[6]  = std::string("Target FPS") + "    " + std::to_string(s.effectiveFps());
        rows[7]  = std::string("Low-end mode") + "    " + (s.lowEndMode ? "on" : "off");
        { char b[32]; std::snprintf(b, sizeof(b), "%.2gx", s.speed); rows[8] = std::string("Playback speed") + "    " + b; }
        rows[9]  = std::string("Sound") + "    " + (s.sound ? "on" : "off");
        rows[10] = std::string("Auto start") + "    " + (s.autoStart ? "on" : "off");

        std::string f = header();
        f += color::accent; f += color::bold; f += "  Settings"; f += color::reset; f += "\n";
        f += color::faint; f += "  wallpaper + performance · saved automatically"; f += color::reset; f += "\n\n";
        for (int i = 0; i < N; ++i) {
            if (i == sel) { f += color::accent; f += "  > "; f += color::bold; f += rows[i]; f += color::reset; }
            else { f += color::faint; f += "    "; f += color::reset; f += color::gray; f += rows[i]; f += color::reset; }
            f += "\n";
        }
        f += "\n"; f += color::faint; f += "  up/down · enter toggle/change · esc back"; f += color::reset;
        term_.present(f);

        KeyEvent ev = term_.readKey(); char c = (char)(ev.ch | 0x20);
        if (ev.key == Key::Up || c == 'k' || c == 'w') sel = (sel - 1 + N) % N;
        else if (ev.key == Key::Down || c == 'j' || c == 's') sel = (sel + 1) % N;
        else if (ev.key == Key::Escape) return;
        else if (ev.key == Key::Enter) {
            switch (sel) {
                case 0: { int m = (s.autoPauseMode + 1) % 4; applyAutoPauseMode(s, m); break; }
                case 1: s.pauseFullscreen = !s.pauseFullscreen; break;
                case 2: s.pauseMaximized = !s.pauseMaximized; break;
                case 3: s.pauseFocused = !s.pauseFocused; break;
                case 4: s.pauseBattery = !s.pauseBattery; break;
                case 5: s.quality = (s.quality + 1) % 4; break; // Auto/Low/Medium/High
                case 6: { // cycle 24/30/45/60/90/120
                    int idx = 0; for (int i = 0; i < 6; ++i) if (kFpsOptions[i] == s.targetFps) { idx = i; break; }
                    s.targetFps = kFpsOptions[(idx + 1) % 6]; break; }
                case 7: s.lowEndMode = !s.lowEndMode; break;
                case 8: { // cycle playback speed
                    int idx = 0; for (int i = 0; i < 7; ++i) if (kSpeedOptions[i] == s.speed) { idx = i; break; }
                    s.speed = kSpeedOptions[(idx + 1) % 7]; break; }
                case 9: s.sound = !s.sound; break;
                case 10: { s.autoStart = !s.autoStart;
                    wchar_t exe[MAX_PATH] = {0}; GetModuleFileNameW(nullptr, exe, MAX_PATH);
                    autoStartSet(s.autoStart, exe, s.lastMedia.empty() ? L"--startup" : L"--startup \"" + s.lastMedia + L"\""); break; }
            }
            // keep individual toggles consistent with auto-pause mode
            if (sel == 0) { /* presets applied */ }
            saveSettings(s);
            // apply live to a running wallpaper
            if (!s.lastMedia.empty()) { /* restart applies on next launch */ }
        }
    }
}
void App::menu() {
    int sel = 0;
    const char* items[] = { "Apply wallpaper", "Settings", "Stop wallpaper", "About", "Quit" };
    const int n = 5;
    while (true) {
        std::string f = header();
        for (int i = 0; i < n; ++i) {
            if (i == sel) { f += color::accent; f += "  > "; f += color::bold; f += items[i]; f += color::reset; }
            else { f += color::faint; f += "    "; f += color::reset; f += color::gray; f += items[i]; f += color::reset; }
            f += "\n";
        }
        f += "\n"; f += color::faint; f += "  up/down · enter · esc quit"; f += color::reset;
        term_.present(f);

        KeyEvent ev = term_.readKey(); char c = (char)(ev.ch | 0x20);
        if (ev.key == Key::Up || c == 'w' || c == 'k') sel = (sel - 1 + n) % n;
        else if (ev.key == Key::Down || c == 's' || c == 'j') sel = (sel + 1) % n;
        else if (ev.key == Key::Enter) { if (sel == 0) applyWallpaper(); else if (sel == 1) settings(); else if (sel == 2) stopWallpaper(); else if (sel == 3) about(); else return; }
        else if (ev.key == Key::Escape) return;
    }
}

int App::run() { menu(); return 0; }

}
