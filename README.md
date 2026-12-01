# 7e.motion

**Tiny terminal live-wallpaper for Windows 10/11.** A from-scratch, lightweight C++17 app.
No Electron. No Chromium. No webview. No network. No tracking. No credits to other projects.

Runs entirely in your terminal. A tiny detached renderer paints a local video/image
behind your desktop icons using the `WorkerW` layer + **native Media Foundation**
(hardware video) + Direct3D 11. Extremely low RAM/CPU footprint; auto-pauses when
covered; muted by default; capped frame rate; `BELOW_NORMAL` priority.

## Use (terminal)

```cmd
7e.motion            REM interactive terminal menu
7e.motion --render <file.mp4>   REM headless engine
```

Menu keys: `↑/↓`, `W/S`, `K/J`, `Enter`, `Esc`. Apply a local video/image file.

## Build

Needs Visual Studio 2022 (C++) + CMake + Windows SDK.

```cmd
cmake -B build -S . -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

Output `7e.motion.exe`.

## Resource usage

- no background threads, no busy-spin (`Sleep(frameMs)`), no network
- `MFSTARTUP_LITE`, `MF_MEDIA_ENGINE_REAL_TIME_MODE`, hardware decode
- 24 fps cap, `Muted`, auto-`Pause` when occluded, `Sleep`
- `BELOW_NORMAL_PRIORITY_CLASS`, `SetProcessWorkingSetSize`, periodic memory trim
- no per-frame allocations in the TUI (reused buffer); single-write console output

## License

MIT. See [LICENSE](LICENSE). Independent implementation; not affiliated with any other project.
