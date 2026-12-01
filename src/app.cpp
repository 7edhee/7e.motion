#include "app.h"
#include "engine.h"

#include <windows.h>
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

App::App() { term_.title(L"7e.motion"); }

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

void App::applyWallpaper() {
    std::wstring media = pickFile(L"Choose a video/image file");
    if (media.empty()) return;
    if (GetFileAttributesW(media.c_str()) == INVALID_FILE_ATTRIBUTES) return;
    lastMedia_ = media;
    wchar_t exe[MAX_PATH] = {0}; GetModuleFileNameW(nullptr, exe, MAX_PATH);
    std::wstring params = L"--render \"" + media + L"\"";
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

void App::menu() {
    int sel = 0;
    const char* items[] = { "Apply wallpaper", "Stop wallpaper", "About", "Quit" };
    const int n = 4;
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
        else if (ev.key == Key::Enter) { if (sel == 0) applyWallpaper(); else if (sel == 1) stopWallpaper(); else if (sel == 2) about(); else return; }
        else if (ev.key == Key::Escape) return;
    }
}

int App::run() { menu(); return 0; }

}
