#pragma once
// Svn.frame - minimal terminal. UTF-8 ANSI, lean, no heap per frame.
#include <string>

namespace svnframe {

enum class Key { Up, Down, Left, Right, Enter, Escape, Backspace, Char, Unknown };
struct KeyEvent { Key key = Key::Unknown; char ch = 0; };

namespace color {
    inline constexpr const char* reset = "\x1b[0m";
    inline constexpr const char* bold  = "\x1b[1m";
    inline constexpr const char* dim   = "\x1b[2m";
    // Svn.frame palette (256-color; cheap for the console)
    inline constexpr const char* accent = "\x1b[38;5;141m";  // violet
    inline constexpr const char* accent2 = "\x1b[38;5;81m";  // cyan
    inline constexpr const char* accentDim = "\x1b[38;5;97m";
    inline constexpr const char* ok     = "\x1b[38;5;114m";
    inline constexpr const char* warn   = "\x1b[38;5;221m";
    inline constexpr const char* err    = "\x1b[38;5;203m";
    inline constexpr const char* gray   = "\x1b[38;5;245m";
    inline constexpr const char* faint  = "\x1b[38;5;240m";
}

// Stack buffer output. present() writes once.
class Term {
public:
    Term();
    ~Term();
    int rows() const;
    void present(const std::string& frame);
    KeyEvent readKey();
    void clear();
    void title(const wchar_t* t);
private:
    void* out_ = nullptr;
    void* in_  = nullptr;
    unsigned long savedOut_ = 0, savedIn_ = 0;
    unsigned int  savedCp_ = 0;
    std::string buf_; // reused
};

}
