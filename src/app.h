#pragma once
#include "term.h"
#include "settings.h"
#include <string>
#include <windows.h>

namespace svnframe {

class App {
public:
    App();
    int run();
private:
    void menu();
    void applyWallpaper();         // native file manager, video only
    void applyWallpaperFrom(std::wstring media);
    void restartWallpaper();
    void stopWallpaper();
    void myWallpapers();           // previous uploaded wallpapers
    void settings();
    void checkUpdates(bool announce);
    void about();
    void license();

    Term term_;
    std::wstring lastMedia_;
    Settings m_settings;
    std::string m_updateNotice;    // set when a newer version is available
    std::string m_latestVersion;
    std::string m_updateUrl;
};

}
