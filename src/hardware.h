#pragma once
// 7e.motion - hardware scan + automatic performance configuration.
namespace sevene {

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
