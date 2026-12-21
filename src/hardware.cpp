#include "hardware.h"
#include "settings.h"

#include <windows.h>
#include <dxgi.h>
#include <dxgi1_2.h>

namespace svnframe {

const char* tierName(int tier) { return tier >= 2 ? "High" : tier == 1 ? "Medium" : "Low"; }

HwInfo scanHardware() {
    HwInfo h;

    SYSTEM_INFO si{}; GetSystemInfo(&si);
    h.cores = (int)si.dwNumberOfProcessors; if (h.cores < 1) h.cores = 1;

    MEMORYSTATUSEX mem{}; mem.dwLength = sizeof(mem);
    if (GlobalMemoryStatusEx(&mem)) h.ramGB = (int)((mem.ullTotalPhys + (1ULL << 29)) >> 30);

    // GPU via DXGI
    IDXGIFactory1* factory = nullptr;
    if (SUCCEEDED(CreateDXGIFactory1(IID_PPV_ARGS(&factory))) && factory) {
        IDXGIAdapter1* adapter = nullptr;
        if (factory->EnumAdapters1(0, &adapter) == S_OK && adapter) {
            DXGI_ADAPTER_DESC1 desc{};
            if (SUCCEEDED(adapter->GetDesc1(&desc))) {
                h.vramMB = (int)(desc.DedicatedVideoMemory >> 20);
                h.dedicatedGpu = desc.DedicatedVideoMemory > (256ULL << 20);
                // skip software adapter
                if (desc.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) { h.dedicatedGpu = false; h.vramMB = 0; }
            }
            adapter->Release();
        }
        factory->Release();
    }

    // tier
    int score = 0;
    if (h.cores >= 8) score += 2; else if (h.cores >= 4) score += 1;
    if (h.ramGB >= 16) score += 2; else if (h.ramGB >= 8) score += 1;
    if (h.vramMB >= 4096) score += 2; else if (h.vramMB >= 1024) score += 1; else if (h.dedicatedGpu) score += 1;
    h.tier = score >= 4 ? 2 : score >= 2 ? 1 : 0;
    return h;
}

void autoPerformance(Settings& s) {
    HwInfo hw = scanHardware();
    s.autoPerformance = true;
    s.detectedCores = hw.cores; s.detectedRamGB = hw.ramGB; s.detectedVramMB = hw.vramMB; s.detectedTier = hw.tier;

    if (hw.tier >= 2) {              // high-end
        s.quality = 3;               // High
        s.targetFps = 60;
        s.lowEndMode = false;
        s.sound = s.sound;           // keep user choice
    } else if (hw.tier == 1) {       // balanced
        s.quality = 2;               // Medium
        s.targetFps = 30;
        s.lowEndMode = false;
    } else {                         // low-end
        s.quality = 1;               // Low
        s.targetFps = 24;
        s.lowEndMode = true;         // low-end mode
        s.pauseFullscreen = true; s.pauseMaximized = true;
    }
    // lightweight always: cap CPU even on fast machines; auto-pause on
    if (s.targetFps > 60) s.targetFps = 60;
}

}
