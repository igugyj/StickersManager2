<h1 align="center">
StickersManager
</h1>
<p align="center">
    <img src="https://img.shields.io/badge/language-C%2B%2B20-blue?logo=c%2B%2B" alt="Language">
    <img src="https://img.shields.io/badge/framework-Qt%206.10.1-brightgreen?logo=qt" alt="Qt">
    <img src="https://img.shields.io/badge/platform-Windows-blue?logo=windows" alt="Windows">
    <img src="https://img.shields.io/badge/license-MIT-lightgrey" alt="License">
</p>
<p align="center">
    <b>English</b> · <a href="docs/README.zh.md">简体中文</a>
</p>

## Overview

StickersManager is a Windows sticker management tool built with C++20 and Qt 6.10.1. It manages sticker packs from local folders. The interface is available in **English** and **简体中文**.

![Demo](screenshots/image.png)

## Features

- **Libraries & categories** — each library is a local folder, every subfolder becomes a category; search stickers by filename and keep a per-library "Recently Used" list
- **Multi-window & hotkeys** — one window per library, toggled by global hotkeys (record conflicts highlighted); press **Ctrl+I** to open Settings from anywhere
- **Stickers** — double-click to copy, middle-click to reveal in Explorer, right-click for full-size preview, optional tags (name / size / file type) on every cell
- **Animated GIFs** — play while visible, unload off-screen; hiding a window releases its memory immediately
- **Configurable** — per-library overrides on top of global defaults, drag-to-reorder libraries, tray double-click target, Start with Windows
- **Sorting & themes** — sort the grid by name, modification date or size, one click to flip ascending/descending; switch between Qt-native themes (default Fusion); optionally keep a window open after copying
- **Bilingual UI** — English and 简体中文, following the system language by default; switch in Settings → Base (applies on *Save & Reload*)
- **Hot reload** — tray *Rescan* picks up config and library changes without restarting
- **Update check** — on startup and on demand, against the latest GitHub release

## Installation

Download the latest version from the [Releases page](https://github.com/igugyj/StickersManager2/releases):

- `StickersManager_<version>.exe` — installer
- `StickersManager_<version>.7z` — portable (extract anywhere; configuration lives next to the executable)

## Project Structure

```
StickersManager/
├── CMakeLists.txt
├── resources.qrc
├── pkg.iss                # Inno Setup installer script
├── assets/                # icons, stylesheet, icon.rc
├── languages/             # zh_CN.ts → build/language/zh_CN.qm
├── src/
│   ├── main.cpp           # startup skeleton → AppController
│   ├── appinfo.h          # version, author, license, URLs
│   ├── core/              # config, library, image loading, cache, input, i18n, update check
│   ├── ui/                # appcontroller, mainwindow, tray, dialogs, cells, settings pages
│   └── utils/             # log, launcher, fsutil, i18n bindings, keycode maps
├── tests/                 # Qt Test suite (unit + UI), driven by CTest
├── scripts/               # release packaging & version-check helpers
├── docs/                  # design docs, Chinese README (docs/README.zh.md)
└── thirdparty/
    └── stb/               # stb_image, stb_image_resize2
```

## Sticker Library Structure

Each library is a local folder; every **immediate subdirectory becomes a category**:

```
Stickers/
├── Cat/
│   ├── sticker1.png
│   └── sticker2.gif
├── Meme/
│   └── ...
```

- Supported image formats: `png, jpg, jpeg, gif, bmp, tiff, tif, webp, psd, hdr, tga, ico, svg, heic, heif, avif`
- Files named `.preview*` (or containing `.preview.`) are excluded from scanning, search, and statistics

## Configuration

App-level settings live next to the executable (relative to `[EXE_DIR]`):

```
[EXE_DIR]/.stickersmanager/
├── config.json          # defaults{} + libraries[] (id, path, hotkey, enabled, settings{})
├── settings.json        # doubleClickTarget, searchDelayMs, thumbnailCacheSize,
│                        # checkForUpdatesOnStartup, startWithWindows, logLevel,
│                        # openSettingsHotkey, openSettingsHotkeyEnabled, language,
│                        # theme, sortKey, sortOrder
└── recent_<md5>.json    # per-library recently-used records
```

Configuration is written only on "Save & Reload" in the Settings dialog. The sort toolbar is the one exception: changing the sort key or direction saves immediately so the preference is shared by all windows and survives a restart.

## Logs

Diagnostics are written to `log/log.log` **relative to the working directory** (created/truncated on each start). The detail level is configurable in Settings → Base → Logging; debug builds also print to the console.

## Build

```bash
cd build && cmake .. -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Debug -DQT_PATH=<path-to-Qt6> && cmake --build . -- -j8
```

Requires Qt 6.10 and a C++20 toolchain (MinGW 13.1 or MSVC).

## Tests

Debug builds include a Qt Test suite (`SM_TESTS` defaults to `ON` for Debug, `OFF` for Release; override with `-DSM_TESTS=ON/OFF`):

```bash
cd build && ctest --output-on-failure
```

The suite covers config/scanning/recent-usage/image-format/sorting logic plus the Settings and main-window UI (including theme, sort and keep-open behavior). Process-level behavior (tray, global hotkeys, single instance, live theme switching, middle-click in Explorer) is covered by the manual checklist in [tests/README.md](tests/README.md).

## Third-Party Libraries

- [Qt 6.10.1](https://www.qt.io/)
- [stb_image](https://github.com/nothings/stb)

## Acknowledgements

- [Android.EweSticker](https://github.com/FredHappyface/Android.EweSticker) — data structure reference for organizing sticker libraries
- [SuzuEmojy](https://suzuemojy-share.pages.dev/) - inspiration for some interaction/feature design, and also a community-exchange entry point
- [MemeManager](https://github.com/shuiping233/MemeManager) — inspired the low-memory design (unload off-screen animations, release memory on hide) and keyboard shortcut support
- [Sticker Collection](https://github.com/igugyj/sticker-collection) - A curated collection of sticker packs, suitable as a sticker source for sticker management apps

## License

[MIT](LICENSE)

---

> If you find this tool useful, a star would be appreciated! ⭐
