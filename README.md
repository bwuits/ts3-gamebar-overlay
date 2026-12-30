# TS3 Game Bar Overlay

[![Build Windows Plugin](https://github.com/bwuits/ts3-gamebar-overlay/actions/workflows/build.yml/badge.svg)](https://github.com/bwuits/ts3-gamebar-overlay/actions/workflows/build.yml)
[![License: MIT](https://img.shields.io/badge/License-MIT-blue.svg)](LICENSE)

A lightweight **open-source C++ / Windows API** overlay plugin for **TeamSpeak 3** designed to work seamlessly alongside **Windows Game Bar (`Win+G`)**. It displays active speakers and color-coded **whisper notifications** on a minimal, click-through, always-on-top panel without stealing game focus.

> **Status — Open Source / Untested:** This repository currently provides the **open-source C++ plugin source code** under the MIT License. It has **not yet been runtime-tested** on a live Windows machine with TeamSpeak 3 Client. Known limitation: until the official TeamSpeak 3 SDK `getClientVariableAsString` callback is wired up, speakers may initially appear as `Client #<id>` until a display-name change event fires. Pre-built artifacts (when CI succeeds) can be downloaded from the **Actions** tab.

---

## Features

- **Active Speaker Tracking** — Shows who is currently speaking in your TeamSpeak 3 channel with clean status indicators.
- **Color-Coded Whisper Alerts** — Incoming whispers are pinned to the top of the overlay, highlighted in amber, and tagged with a `WHISPER` badge.
- **Windows Game Bar (`Win+G`) Friendly** — Rendered as a `WS_EX_LAYERED | WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE` window with DWM transitions disabled for crisp compositing.
- **Click-Through & Non-Intrusive** — Optional `WS_EX_TRANSPARENT` mode lets mouse input pass directly to your game. Automatically hides when nobody is talking.
- **Zero External Dependencies** — Pure C++17 and Win32 API (`user32`, `gdi32`, `dwmapi`). No Electron, Qt, or web runtime overhead.
- **INI Configuration** — Customize position, width, opacity, whisper badge visibility, and auto-hide behavior without recompiling.

---

## Project Structure

```text
ts3-gamebar-overlay/
├── config/
│   └── ts3_gamebar_overlay.ini   # Sample runtime configuration
├── src/
│   ├── config.h                  # Shared speaker state & overlay config types
│   ├── plugin.h                  # TeamSpeak 3 Plugin SDK export declarations
│   ├── plugin.cpp                # Plugin lifecycle, talk/whisper callbacks, INI loader
│   ├── overlay_win.h             # OverlayWindow interface
│   └── overlay_win.cpp           # Win32 layered window, message loop, and GDI renderer
├── .clang-format
├── .gitignore
├── CMakeLists.txt
├── LICENSE
└── README.md
```

---

## Preview

```text
┌────────────────────────────────────┐
│ ●  SquadLead             [WHISPER] │  ← Amber dot + badge (pinned on top)
│ ●  Alex                            │  ← Green dot (channel voice)
│ ●  Kaya                            │  ← Green dot (channel voice)
└────────────────────────────────────┘
```

> **Tip:** Replace this section with a short GIF recorded via `Win+G` or OBS once you build and load the plugin on Windows.

---

## Building on Windows

### Prerequisites

- Windows 10 or 11 (x64)
- Visual Studio 2022 (with **Desktop development with C++**)
- CMake 3.16+
- TeamSpeak 3 Client (Plugin API v26)

### Build Steps

```powershell
git clone https://github.com/bwuits/ts3-gamebar-overlay.git
cd ts3-gamebar-overlay

cmake -B build -A x64
cmake --build build --config Release
```

The compiled plugin DLL will be located at:

```text
build/Release/ts3_gamebar_overlay_win64.dll
```

---

## Installation

1. Copy `ts3_gamebar_overlay_win64.dll` into your TeamSpeak 3 plugins directory:
   ```text
   %APPDATA%\TS3Client\plugins\
   ```
2. *(Optional)* Copy `config/ts3_gamebar_overlay.ini` into the same directory to customize layout and behavior.
3. Restart TeamSpeak 3 and enable **TS3 Game Bar Overlay** under:
   ```text
   Tools → Options → Addons → Plugins
   ```

---

## Configuration

Edit `ts3_gamebar_overlay.ini` next to the DLL:

| Section | Key | Default | Description |
| --- | --- | --- | --- |
| `Window` | `PosX` / `PosY` | `24` / `24` | Screen coordinates (top-left corner) |
| `Window` | `Width` | `260` | Overlay panel width in pixels |
| `Window` | `RowHeight` | `32` | Height per speaker row |
| `Window` | `MaxVisibleSpeakers` | `8` | Maximum rows shown at once |
| `Appearance` | `Opacity` | `230` | Window opacity (`32`–`255`) |
| `Behavior` | `ShowWhisperBadge` | `1` | Show `WHISPER` pill on whisper speakers |
| `Behavior` | `ClickThrough` | `1` | Pass mouse clicks through the overlay |
| `Behavior` | `ShowWhenEmpty` | `0` | Keep visible when nobody is speaking |
| `Behavior` | `AutoHideInactive` | `1` | Clear inactive speaker entries automatically |
| `Behavior` | `InactiveTimeoutMs` | `1500` | Timeout before clearing inactive entries |

---

## Roadmap

- [ ] Direct2D / DirectWrite renderer option for per-pixel alpha anti-aliasing
- [ ] Optional TeamSpeak 3 `getClientVariableAsString` lookup for instant nickname resolution
- [ ] Drag-to-reposition mode toggled from the TeamSpeak 3 plugin settings dialog
- [ ] Multi-monitor DPI awareness (`Per-Monitor v2`)

---

## License

This project is licensed under the MIT License — see [LICENSE](LICENSE) for details.