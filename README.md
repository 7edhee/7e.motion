# 7e.motion

**Tiny terminal live-wallpaper for Windows 10/11.** A from-scratch, lightweight C++17 app.
No Electron. No Chromium. No webview. No tracking. No credits to other projects. No open source.
**by 7edhee.**

Runs entirely in your terminal. A tiny detached renderer paints a local video
behind your desktop icons using the `WorkerW` layer + **native Media Foundation**
(hardware video) + Direct3D 11. Extremely low RAM/CPU footprint; auto-pauses when
covered; muted by default; capped frame rate; `BELOW_NORMAL` priority.

## Use (terminal)

```cmd
7e.motion                       REM interactive terminal menu
7e.motion --render <file.mp4>   REM headless engine
7e.motion --startup             REM autostart: engine + system tray only, no console
```

Menu keys: `↑/↓`, `W/S`, `K/J`, `Enter`, `Esc`. Apply a local **video** file via file manager.

Main menu: **Apply wallpaper · My Wallpapers · Settings · Stop wallpaper · About · License · Quit**
(+ **Update available** when a newer release exists).

## Features

- **Terminal-first** TUI; no GUI window; tiny ~50 KB exe.
- **Wallpaper from file manager** (video only); no in-terminal file listing.
- **My Wallpapers**: history of previously uploaded videos; re-apply / remove.
- **System tray**; auto-start (`HKCU\...\Run`) launches tray-only engine.
- **Auto performance**: scans CPU/RAM/GPU -> Quality + FPS + Low-end.
- **Settings**: Quality (Auto/Low/Medium/High), Target FPS 24/30/45/60/90/120,
  Playback speed, Sound on/off, Auto start, Low-end, and **auto-pause**
  (Auto-pause mode; pause when fullscreen / maximized / app focused / on battery).
- **Self-update**: checks `7edhee/7e.motion` GitHub releases; in-app update + restart.
- **About + License**.

## Build

Needs Visual Studio 2022 (C++) + CMake + Windows SDK.

```cmd
cmake -B build -S . -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

Output `7e.motion.exe`.

## Resource usage

- no background threads, no busy-spin (`Sleep(frameMs)`)
- `MFSTARTUP_LITE`, hardware decode, D3D11
- FPS cap + quality render scaling, `Muted`, auto-`Pause`, low-end
- `BELOW_NORMAL_PRIORITY_CLASS`, `SetProcessWorkingSetSize`, periodic memory trim
- no per-frame allocations in the TUI (reused buffer); single-write console output
- self-update is the only network use; no tracking

## License

**Proprietary. This is not an open-source project.** All rights reserved.
Copyright (c) 2026 7edhee. No permission to copy, modify, distribute, sublicense, or sell.
See [LICENSE](LICENSE).
