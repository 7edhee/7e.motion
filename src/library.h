#pragma once
// Svn.frame - history of previously uploaded/applied wallpapers.
#include <string>
#include <vector>
#include <windows.h>

namespace svnframe {

struct SavedWallpaper { std::wstring path; std::wstring name; };

std::vector<SavedWallpaper> loadLibrary();
void addToLibrary(const std::wstring& path);
void removeFromLibrary(const std::wstring& path);

}
