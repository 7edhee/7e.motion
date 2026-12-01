#pragma once
#include "term.h"
#include "settings.h"
#include <string>
#include <windows.h>

namespace sevene {

class App {
public:
    App();
    int run();
private:
    void menu();
    void applyWallpaper();
    void stopWallpaper();
    void about();
    void settings();
    void applyWallpaperFrom(std::wstring media);
    void restartWallpaper();
    std::wstring pickFile(const std::wstring& prompt);

    Term term_;
    std::wstring lastMedia_;
    Settings m_settings;
};

}
