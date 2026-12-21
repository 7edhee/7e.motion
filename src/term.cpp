#include "term.h"
#include <windows.h>
#include <conio.h>
#include <cstdio>

namespace svnframe {

Term::Term() {
    out_ = GetStdHandle(STD_OUTPUT_HANDLE);
    in_  = GetStdHandle(STD_INPUT_HANDLE);
    GetConsoleMode((HANDLE)out_, &savedOut_);
    GetConsoleMode((HANDLE)in_, &savedIn_);
    savedCp_ = GetConsoleOutputCP();
    SetConsoleMode((HANDLE)out_, savedOut_ | ENABLE_VIRTUAL_TERMINAL_PROCESSING);
    SetConsoleOutputCP(CP_UTF8);
    // a bit bigger text for clear reading
    CONSOLE_FONT_INFOEX cf{};
    cf.cbSize = sizeof(cf);
    cf.dwFontSize.X = 0;
    cf.dwFontSize.Y = 20;
    cf.FontWeight = FW_NORMAL;
    wcscpy_s(cf.FaceName, L"Consolas");
    SetCurrentConsoleFontEx((HANDLE)out_, FALSE, &cf);
    buf_.reserve(8192);
    const char* init = "\x1b[?1049h\x1b[?25l\x1b[2J\x1b[3J\x1b[H";
    DWORD w = 0; WriteFile((HANDLE)out_, init, (DWORD)std::char_traits<char>::length(init), &w, nullptr);
}

Term::~Term() {
    const char* done = "\x1b[0m\x1b[?25h\x1b[?1049l";
    DWORD w = 0; WriteFile((HANDLE)out_, done, (DWORD)std::char_traits<char>::length(done), &w, nullptr);
    if (out_) SetConsoleMode((HANDLE)out_, savedOut_);
    if (in_)  SetConsoleMode((HANDLE)in_, savedIn_);
    if (savedCp_) SetConsoleOutputCP(savedCp_);
}

int Term::rows() const {
    CONSOLE_SCREEN_BUFFER_INFO csbi{};
    if (GetConsoleScreenBufferInfo((HANDLE)out_, &csbi)) return csbi.srWindow.Bottom - csbi.srWindow.Top + 1;
    return 24;
}

void Term::present(const std::string& frame) {
    // flicker-free single frame: synchronized update + home + clear-line + clear-to-end.
    // No full-screen clear (that causes flicker); per-line clearing removes stale remnants.
    // inject per-line clear-to-end-of-line so shorter lines never leave remnants (no duplicate/messy text)
    std::string cleaned; cleaned.reserve(frame.size() + 64);
    for (size_t i = 0; i < frame.size();) {
        size_t nl = frame.find('\n', i);
        if (nl == std::string::npos) { cleaned.append(frame, i, std::string::npos); break; }
        size_t len = nl - i;
        if (len > 0 && frame[i + len - 1] == '\r') --len; // trim trailing CR
        cleaned.append(frame, i, len).append("\x1b[K").append(1, '\n');
        i = nl + 1;
    }
    buf_.clear();
    buf_.append("\x1b[?2026h")            // begin synchronized update (atomic, no tearing/flicker)
        .append("\x1b[?25l\x1b[H")        // hide cursor + home
        .append(cleaned)
        .append("\x1b[0J\x1b[K")          // clear to end of screen + line
        .append("\x1b[?2026l");           // end synchronized update -> single repaint
    DWORD w = 0; WriteFile((HANDLE)out_, buf_.data(), (DWORD)buf_.size(), &w, nullptr);
}

void Term::clear() { const char* s = "\x1b[2J\x1b[3J\x1b[H"; DWORD w=0; WriteFile((HANDLE)out_, s, (DWORD)std::char_traits<char>::length(s), &w, nullptr); }
void Term::title(const wchar_t* t) { SetConsoleTitleW(t); }

KeyEvent Term::readKey() {
    KeyEvent ev; int c = _getch();
    if (c == 0x00 || c == 0xE0) {
        int c2 = _getch();
        switch (c2) { case 72: ev.key=Key::Up; break; case 80: ev.key=Key::Down; break; case 75: ev.key=Key::Left; break; case 77: ev.key=Key::Right; break; }
        return ev;
    }
    if (c == '\r' || c == '\n') ev.key = Key::Enter;
    else if (c == 27) ev.key = Key::Escape;
    else if (c == '\b' || c == 127) ev.key = Key::Backspace;
    else { ev.key = Key::Char; ev.ch = (char)c; }
    return ev;
}

}
