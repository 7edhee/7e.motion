#pragma once
// Svn.frame - hardware scan + automatic performance configuration.
namespace svnframe {

struct HwInfo {
    int cores = 1;
    int ramGB = 0;
    int vramMB = 0;
    bool dedicatedGpu = false;
    int tier = 1; // 0 low,1 medium,2 high
};

HwInfo scanHardware();

// Automatically configure Quality / FPS / Low-end from detected hardware.
struct Settings;
void autoPerformance(Settings& s);

const char* tierName(int tier);

}
