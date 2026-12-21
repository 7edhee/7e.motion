#include "library.h"

#include <fstream>
#include <sstream>

namespace svnframe {

static std::wstring libPath() {
    wchar_t exe[MAX_PATH] = {0}; GetModuleFileNameW(nullptr, exe, MAX_PATH);
    std::wstring p = exe; size_t slash = p.find_last_of(L"\\/");
    if (slash != std::wstring::npos) p.resize(slash);
    if (!p.empty() && p.back() != L'\\') p += L'\\';
    return p + L"Svn.frame.library";
}

static std::string wtoa(const std::wstring& w) {
    int len = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), -1, nullptr, 0, nullptr, nullptr);
    std::string s(len ? len - 1 : 0, 0); if (len > 1) WideCharToMultiByte(CP_UTF8, 0, w.c_str(), -1, &s[0], len, nullptr, nullptr); return s;
}
static std::wstring awto(const std::string& s) {
    int len = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, nullptr, 0);
    std::wstring w(len ? len - 1 : 0, 0); if (len > 1) MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, &w[0], len); return w;
}

static std::wstring baseName(const std::wstring& p) {
    size_t slash = p.find_last_of(L"\\/"); return slash == std::wstring::npos ? p : p.substr(slash + 1);
}

std::vector<SavedWallpaper> loadLibrary() {
    std::vector<SavedWallpaper> out;
    std::ifstream in(libPath().c_str(), std::ios::binary);
    std::string line;
    while (std::getline(in, line)) {
        while (!line.empty() && (line.back()=='\r'||line.back()=='\n')) line.pop_back();
        if (line.empty()) continue;
        std::wstring p = awto(line);
        // keep only existing files
        if (GetFileAttributesW(p.c_str()) == INVALID_FILE_ATTRIBUTES) continue;
        out.push_back({ p, baseName(p) });
    }
    return out;
}

static void save(const std::vector<SavedWallpaper>& v) {
    std::ofstream out(libPath().c_str(), std::ios::binary | std::ios::trunc);
    for (auto& e : v) out << wtoa(e.path) << "\n";
}

void addToLibrary(const std::wstring& path) {
    if (path.empty()) return;
    std::vector<SavedWallpaper> v = loadLibrary();
    // remove existing duplicate
    for (size_t i = 0; i < v.size();) { if (v[i].path == path) v.erase(v.begin() + i); else ++i; }
    // most-recent first
    v.insert(v.begin(), { path, baseName(path) });
    if (v.size() > 100) v.resize(100);
    save(v);
}

void removeFromLibrary(const std::wstring& path) {
    std::vector<SavedWallpaper> v = loadLibrary();
    for (size_t i = 0; i < v.size();) { if (v[i].path == path) v.erase(v.begin() + i); else ++i; }
    save(v);
}

}
