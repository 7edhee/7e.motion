#include "app.h"
#include "engine.h"

#include <windows.h>
#include <shellapi.h>

#include <cstdio>
#include <string>

namespace sevene {

namespace { const char* kBanner = "7e.motion"; }

App::App() {
    term_.title(L"7e.motion");
}

std::string App::readLine(const std::string& initial) {
    std::string buf = initial;
    // raw echo line
    DWORD w=0; HANDLE out=GetStdHandle(STD_OUTPUT_HANDLE);
    WriteFile(out, "\x1b[?25h", 6, &w, nullptr);
    if (!buf.empty()) WriteFile(out, buf.data(), (DWORD)buf.size(), &w, nullptr);
    // reuse key reader
    while (true) {
        KeyEvent ev = term_.readKey();
        if (ev.key == Key::Enter) break;
        if (ev.key == Key::Escape) { buf.clear(); break; }
        if (ev.key == Key::Backspace) { if (!buf.empty()) { buf.pop_back(); WriteFile(out, "\b \b", 3, &w, nullptr); } }
        else if (ev.key == Key::Char && (unsigned char)ev.ch >= 0x20) { buf.push_back(ev.ch); WriteFile(out, &ev.ch, 1, &w, nullptr); }
    }
    WriteFile(out, "\x1b[?25l", 6, &w, nullptr);
    return buf;
}

std::wstring App::askPath(const std::string& prompt) {
    std::string p = readLine("");
    (void)prompt;
    // trim quotes/spaces
    while (!p.empty() && (p.back()==' '||p.back()=='"')) p.pop_back();
    size_t s = p.find_first_not_of(" \t\""); if (s==std::string::npos) return L"";
    p = p.substr(s);
    int len = MultiByteToWideChar(CP_UTF8, 0, p.c_str(), -1, nullptr, 0);
    std::wstring w(len ? len-1 : 0, 0);
    if (len>1) MultiByteToWideChar(CP_UTF8, 0, p.c_str(), -1, &w[0], len);
    return w;
}

void App::applyWallpaper() {
    // screen: ask for a local video/image
    {
        std::string f;
        f += color::reset; f += "\x1b[2J\x1b[H";
        f += color::accent; f += color::bold; f += "  7e.motion\n"; f += color::reset;
        f += color::faint; f += "  ------------------------------------\n"; f += color::reset;
        f += "\n  "; f += color::gray; f += "Path to a local video/image file\n"; f += color::reset;
        f += color::faint; f += "  (mp4 / mkv / mov / webm / gif / png / jpg)\n\n  "; f += color::reset;
        f += color::accent2; f += "> "; f += color::reset;
        term_.present(f);
    }
    std::wstring media = askPath("");
    if (media.empty()) return;
    DWORD attr = GetFileAttributesW(media.c_str());
    if (attr == INVALID_FILE_ATTRIBUTES) {
        term_.present(std::string(color::err) + "  file not found\n" + color::reset + color::faint + "  any key..." + color::reset);
        term_.readKey(); return;
    }
    lastMedia_ = media;

    wchar_t exe[MAX_PATH] = {0}; GetModuleFileNameW(nullptr, exe, MAX_PATH);
    std::wstring params = L"--render \"" + media + L"\"";
    ShellExecuteW(nullptr, L"open", exe, params.c_str(), nullptr, SW_HIDE);
}

void App::stopWallpaper() {
    if (HANDLE ev = OpenEventW(EVENT_MODIFY_STATE, FALSE, L"Local\\7eMotionStop")) { SetEvent(ev); CloseHandle(ev); }
}

void App::about() {
    std::string f = color::reset; f += "\x1b[2J\x1b[H";
    f += color::accent; f += color::bold; f += "  7e.motion "; f += color::reset; f += color::gray;
    f += "v"; f += SEVEN_VERSION; f += "\n"; f += color::reset;
    f += color::faint; f += "  ------------------------------------\n\n"; f += color::reset;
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
        std::string f = color::reset;
        f += "\x1b[H";
        // header
        f += color::accent; f += color::bold; f += "\n  7e.motion"; f += color::reset;
        f += color::gray; f += "  v"; f += SEVEN_VERSION; f += color::reset; f += "\n";
        f += color::faint; f += "  terminal live wallpaper · tiny · no network\n\n"; f += color::reset;
        for (int i = 0; i < n; ++i) {
            if (i == sel) { f += color::accent; f += "  > "; f += color::bold; f += items[i]; f += color::reset; }
            else { f += color::faint; f += "    "; f += color::reset; f += color::gray; f += items[i]; f += color::reset; }
            f += "\n";
        }
        f += "\n"; f += color::faint; f += "  up/down · enter · esc quit"; f += color::reset;
        term_.present(f);

        KeyEvent ev = term_.readKey();
        char c = (char)(ev.ch | 0x20);
        if (ev.key == Key::Up || c == 'w' || c == 'k') sel = (sel - 1 + n) % n;
        else if (ev.key == Key::Down || c == 's' || c == 'j') sel = (sel + 1) % n;
        else if (ev.key == Key::Enter) {
            if (sel == 0) applyWallpaper();
            else if (sel == 1) stopWallpaper();
            else if (sel == 2) about();
            else if (sel == 3) return;
        }
        else if (ev.key == Key::Escape) return;
    }
}

int App::run() { menu(); return 0; }

}
