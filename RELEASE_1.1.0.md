# 7e.motion 1.1.0

**Separate release** (own tag `1.1.0`, own assets, own description). Not open source. Copyright (c) 2026 7edhee. All rights reserved. No `Motion CLI`.

## Summary
Rebuilt `7e.motion` 1.1.0 — tiny terminal live-wallpaper for Windows. Settings rearranged, flicker fixed, separate releases.

## New features
- **Grouped Settings** into sections: **PERFORMANCE / PLAYBACK / AUTO-PAUSE / STARTUP**, aligned value column.
- (carried) **Auto performance** (CPU/RAM/GPU scan -> Quality/FPS/low-end), **My Wallpapers** history, **system tray**, **auto-start (tray only)**, **self-update**, **video-only file-manager upload**, **License + About**, `7edhee`.

## Changes
- Settings order/labels rearranged; `Auto start (tray only)`.
- Flicker-free rendering: **synchronized output** `ESC[?2026h/l`, single atomic write, no full-screen clear, `ESC[K`+`ESC[0J`.
- No `onf` / stale remnant on return to landing page; full redraw; no overlap.
- Release notes now detailed; `version.json` `notes`.
- Proprietary **not open source**; `LICENSE`.
- `1.1.0` separate release; `test` branch.

## Removed
- Full-screen `\x1b[2J` clear (caused flicker).
- Stale `on`+`off` remnants.
- Re-uploading assets onto an existing release tag.
- No `Motion CLI` credit. (none in prior 1.0.0 either.)

## Fixed
- Terminal **flicker** when moving through functions.
- `onf` overlap on returning to main page.
- `on`/`off` rendering spacing.

## Breaking changes
None.

## Performance / resource usage
~50 KB; no threads/busy-spin; `MFSTARTUP_LITE`+hardware+D3D11; FPS cap+quality scaling; muted; auto-pause; `BELOW_NORMAL`; memory trim; `no network` except self-update.
