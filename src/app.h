#pragma once
#include "term.h"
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
    std::wstring askPath(const std::string& prompt);
    std::string readLine(const std::string& initial = "");

    Term term_;
    std::wstring lastMedia_;
};

}
