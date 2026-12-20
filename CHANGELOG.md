# Changelog — v2.11.1 → v2.12.0 (2026.12.20)

### Changed

- **Smooth browsing in GIF-heavy libraries** — animated stickers are now decoded and resized in the background instead of on the UI thread, so a window full of GIFs stays responsive when maximized or scrolled
- Sticker cells are painted as a single widget with pre-rendered name, size and file-type badges, so each animation frame only updates the picture
- Hidden, minimized and never-shown windows no longer animate GIFs, bringing background CPU usage back to near zero

### Fixes

- Hiding or minimizing a window now stops every GIF animation immediately and releases its queued frames and thumbnail cache, instead of leaving background work and memory behind

### Under the hood

- New `AnimationManager` (`src/core/animationmanager.*`): shared worker pool decodes and scales GIF frames off the GUI thread; one GUI timer delivers frames with per-player backpressure and a 48 MB global frame budget; single-frame GIFs stop after the first frame
- `StickerCell` migrated from per-cell `QMovie` and child `QLabel`s to the async player and a single self-painted widget with cached overlay pixmaps (`ImagePreviewDialog` keeps its `QMovie` preview)
- Added tests for async frame delivery, cancellation, single-frame GIFs and visibility/minimize release; `tst_ui` now deploys Qt `imageformats` plugins; `ctest` 9/9 passing

# Changelog — v2.11.0 → v2.11.1 (2026.12.08)

### Fixes

- The **Animate Thumbnails** warning popup no longer opens behind the Settings window when **Always on Top** is enabled — it now appears above the dialog and stays interactive instead of leaving the app looking frozen

# Changelog — v2.10.1 → v2.11.0 (2026.12.08)

### Added

- **English / 简体中文 interface** — the app follows your system language by default, and you can pick **System default / English / 简体中文** in Settings → Base. The change takes effect on **Save & Reload** (no restart), with English as the fallback when a translation is missing or unsupported. The product name, config keys, hotkeys, log messages and file names stay untranslated
- Qt's own dialogs (folder picker, message boxes) are localized together with the app
- **Theme switching** — pick any Qt-native style available on your machine (default **Fusion**) in Settings → Base → Appearance; applied on **Save & Reload** without a restart, and remembered across launches. No third-party theme dependency; an unknown or unavailable style falls back to Fusion
- **Sticker sorting** — a compact toolbar above the grid sorts by **Name / Date / Size**, with a single arrow button to flip ascending/descending. The choice is global, shared by every open window, and remembered across restarts. The **Recent** view always keeps usage order and disables the sort controls
- **Keep window open after copying** — stop a window from hiding after a double-click copy (General → Window, with a per-library General/On/Off override) when you want to copy several stickers in a row

### Changed

- The search row is now a toolbar: the search box keeps the remaining width, while the sort-key selector and direction button sit at the right edge
- Changing the sort key or direction is saved immediately (the single exception to "configuration is written only on Save & Reload"), so every window follows along and the choice survives a restart
- Settings value fields keep a stable, comfortable width instead of stretching across the whole row

### Fixes

- Scrolling a Settings page no longer changes spin-box or dropdown values by accident — the mouse wheel adjusts a field only when it already has keyboard focus

### Under the hood

- Replaced the PowerShell UI-automation tests with a **Qt Test + CTest** suite (7 unit tests + 2 UI test classes, including the new sorting tests and theme/sort/keep-open coverage); CI runs `ctest` before packaging, and test binaries are excluded from the portable/installer payload
- New internal helpers `ThemeManager` (runtime `QStyleFactory` enumeration, normalization and application) and `stickersort` (name/date/size ordering); the translation catalog now holds 179 finished strings

### Acknowledgements

Thanks to [SuzuEmojy](https://suzuemojy-share.pages.dev/) for inspiration on some interaction and feature design, and for providing a space for community exchange.

# Changelog — v2.10.0 → v2.10.1 (2026.11.28)

### Fixes

- Double-clicking a sticker to copy it now writes a path with native Windows separators to the clipboard, so pasting into Explorer, a terminal, or a text field no longer yields a broken `/`-style path

# Changelog — v2.9.0 → v2.10.0 (2026.10.26)

### Added

- **Middle-click a sticker** to reveal it in Explorer (opens the containing folder with the file selected)
- While the preview is open, clicking another sticker switches the preview to it
- A library whose folder doesn't fit the expected layout now shows a short yellow note right on its card in Settings → Libraries — missing folder, no category subfolders, or pictures buried deeper than the first level

### Fixes

- The preview window no longer lingers on screen — it now closes when you middle-click a sticker or hide its window (e.g. after copying)
- Adding a library no longer ends up pointing at a folder you already use — the new entry keeps the folder you picked, and choosing one you already have tells you so
- When a library's folder goes missing and you pick a new one, the old folder is replaced instead of lingering — you won't be asked to pick a folder again on every launch

# Changelog — v2.8.0 → v2.9.0 (2026.10.25)

### Added

- Press **Ctrl+I** to open or close the Settings window at any time (change the shortcut or turn it off in Settings → Base)
- New **Log Level** option in Settings → Base to control how much detail is written to the log

### Changed

- Hiding a window now releases its memory right away — background usage drops back to normal instead of staying high
- The app now always writes a log file (`log/log.log`), which makes problems much easier to report
- The test build and the installed version can now run side by side without interfering

### Fixes

- **Fixed memory that kept growing**: browsing stickers — especially switching categories or scrolling through animated (GIF) folders — pushed memory up by tens of MB each time, and it never went back down after hiding the window (in heavy use it could reach several hundred MB)

# Changelog — v2.7.0 → v2.8.0 (2026-09-20)

### Added

- `HighlightManager` (path-driven highlight, replaces raw `StickerCell*` pointer)

### Changed

- ConfigManager boilerplate deduplicated; all defaults single-sourced in `hardDefaults()`
- Settings UI helpers consolidated into `src/ui/settingswidgets.h`
- Library scanning shares one walker `fsutil::forEachStickerFile`
- Thumbnail load failures show "Load Failed" placeholder instead of stuck loading
- MainWindow caches effective settings in `EffectiveSettings`
- Dead code removed; image-format/animation caches capped at 4096
- Highlight unified: left/right-click and preview nav all route through `HighlightManager`
- `StickerCell::mousePressEvent` only emits signals; MainWindow owns highlight state
- `StickerCell::setHighlighted` uses `QApplication::palette()` for consistent color
- Preview dialog simplified to two-zone layout
- Preview hover uses `QApplication` eventFilter; `onPreviewFileChanged` scrolls by index
- Recent picture refactor to my drawing, which looks suitable

# Changelog — v2.6.0 → v2.7.0 (2026.08.14)

### Added

- New setting **Enable Recent Usage** (`default.ui.recentEnabled`, default on, General tab checkbox + per-library General/On/Off override): when off, the Recent category is hidden (even with existing records) and usage recording stops; records are kept so re-enabling restores the category

### Changed

- Debug console is now a single CMake option `CONSOLE` (plain variable in `CMakeLists.txt:5`, source = switch, default OFF): enables the console window (`WIN32_EXECUTABLE FALSE`), live qDebug output (`DEBUG_MODE` follows `CONSOLE`), and the `LOG_TO_CONSOLE` macro; subsystem selection is no longer duplicated in `add_executable` and target properties

# Changelog — v2.5.0 → v2.6.0

### Added

- **Category tags**: each category button shows the name (bottom-left) and sticker count (bottom-right) as overlay labels; the "Recent" category uses a clock as its preview icon (only while usage records exist)
- **Sticker tags**: each sticker cell shows the file name without extension (top-left) and file size (bottom-right) as overlay labels; the existing file-type tag (bottom-left) is unchanged
- **Recently used stickers**: a "Recent" pseudo-category appears first in the category panel and is the default view while there are usage records (hidden entirely when empty, created live on first use); per-library (stored in `[EXE_DIR]/.stickersmanager/recent_<md5(path)>.json`), sorted by usage time, recorded on double-click copy, stale files pruned on load; the count label refreshes live after every copy
- New per-library overridable settings in `default.behavior` (General tab, default on): `showStickerName`, `showStickerSize`, `showCategoryName`, `showCategoryCount` — missing/empty keys fall back to the default, per the existing override system
- New display-cap setting `default.ui.recentLimit` (default 100, General tab + per-library override, 0 = General): caps how many recent stickers are shown; storage cap stays 100
- Right-clicking the "Recent" category shows a "Clear Recent Records" context menu item — clears the per-library records file and hides the category again

### Fixes

- Recent category no longer fails to appear when usage records already exist on startup (recents are now loaded before the category panel is built), and appears immediately after the very first copy

# Changelog — v2.3.0 → v2.5.0 (2026.08.14)

### Changed

- Category button tooltips show the sticker count: `categoryName (N)`, refreshed on rescan
- Library cards gain a **Show Structure** toggle (collapsed by default): a summary line
  (category count / total stickers / total size) followed by a full-width zebra-striped table of
  every category (sticker count + whole-folder size, center-aligned cells); scanned asynchronously,
  so large libraries never block the settings dialog
- Base tab gains "Start with Windows" (above the Update group): on save it creates a shortcut in
  the Windows Startup folder (`FOLDERID_Startup`, locale-safe) or removes it; each action is
  written to `log/log.log` via `qDebug`, and the global log level is raised to Debug
- Settings dialog gains a maximize button; its always-on-top state now follows the General
  "Always on Top" default and is re-applied live on every "Save & Reload"
- Duplicated helpers consolidated into `src/utils/fsutil.hpp` (`formatBytes`, `dirSize`,
  `isPreviewFile`); README documents the `.preview*` file filtering feature

### Fixes

- Settings dialog no longer forces itself to stay on top regardless of the Always-on-Top setting

# Changelog — v2.2.1 → v2.3.0 (2026.08.12)

### Changed

- Library config entries gain a numeric `id` as the authoritative **order marker** (0..n-1);
  `getLibraries()` sorts by id, legacy entries without one get their array position, `setLibraries()` persists ids
- **Drag-to-reorder** in the Libraries tab: drag handle (`:::`), live swap preview during drag,
  auto-scroll near the list edges, drop highlight flash; ids renumbered in the new visual order
- Double-click target stored as stable library **id** (was folder name); legacy dirName/path values
  still matched as fallback; the target combo refreshes whenever the Base tab is shown, so
  reordering never leaves a stale target
- The "Enabled" checkbox becomes "Enable Hotkey" — a pure **hotkey switch**: it only gates
  global-hotkey registration and hotkey-conflict calculation. Windows are created for every
  configured library regardless of the switch; the tray Show menu lists all libraries; About
  storage totals include all libraries; the first-launch check keys on configured paths only.
  An empty hotkey string remains a second way to disable a hotkey
- Hotkey conflicts are only considered between hotkey-enabled libraries (checkbox checked and
  non-empty hotkey); live re-validation when the checkbox is toggled; save-time duplicate check
  skips disabled libraries
- Legacy configs: libraries that were unchecked now reappear in window/tray with hotkey disabled

### Fixes

- Fixed tray double-click resolving to a null target when `doubleClickTarget` holds a stale/missing value

# Changelog — v2.1.2 → v2.2.1 (2026.08.03)

### Added

- Set hotkey by capture — press the desired key combination directly in the Hotkey field

### Fixed

- SettingsDialog no longer keeps the always-on-top hint after closing

**Full Changelog**: [v2.1.2...v2.2.1](https://github.com/igugyj/StickersManager2/compare/v2.1.2...v2.2.1)

# Changelog — v2.0.1 → v2.1.2 (2026.08.03)

### Added

- Check for updates on startup (default on) — tray notification only when a newer version exists
- Manual "Check for Updates" button on the Base tab with color-coded status (orange = update available, green = up to date, red = error)
- Per-library card **Reset** button — resets all overrides on the card to defaults
- "Use custom geometry" per library (off by default) with prefilled default values
- Clickable info button explaining the Animate Thumbnails performance warning
- Numeric version comparison (strips `v` prefix, compares `major.minor.patch`)

### Changed

- **Virtualized sticker grid** — cells are created only for visible rows; large categories render instantly and window resizing no longer rebuilds the whole grid
- **Thumbnail cache fixed** — LRU now actually stores entries (previously never inserted); size now means thumbnail count
- Thumbnails decoded downscaled via `QImageReader::setScaledSize`; double scaling on the UI thread removed; animated-file detection memoized
- Thumbnails loaded only for visible cells; scrolled-away cells are destroyed (off-screen GIFs use zero memory)
- Search uses a prebuilt lowercase filename index instead of per-keystroke `QFileInfo`
- Global hotkey listener synced on settings apply — hotkeys work immediately after being added; duplicate hooks prevented
- Config writes are atomic (`QSaveFile`); tray notifications from worker threads are marshalled to the GUI thread
- Per-window grid-column state and preview dialog are no longer shared across windows
- "Save & Reload" keeps the settings dialog open and applies changes live

**Full Changelog**: [v2.0.1...v2.1.2](https://github.com/igugyj/StickersManager2/compare/v2.0.1...v2.1.2)

# Changelog — v1.8.0 → v2.0.1 (2026.07.31)

### Config system (breaking)

- Config v2: flat structure → `{"default":{...},"libraries":[{...,"settings":{}}]}`
- `settings.json` split from `config.json`: stores `doubleClickTarget`, `searchDelayMs`, `thumbnailCacheSize`
- Per-library override system: `getEffectiveXxx(lib)` checks `lib.settings` → `default{}` → hardcoded fallback
- `QSpinBox::setSpecialValueText("General")` (0 = not overridden), boolean combo "General"/"On"/"Off"
- Atomic file write (`.tmp` + rename) for both config files (was direct write)

### Settings dialog (new)

- 4-tab `QTabWidget`: **General** (default values), **Libraries** (override per library), **Base** (app-level), **About**
- Singleton via `QPointer<SettingsDialog>` + `WA_DeleteOnClose`; double‑click tray toggles open/close
- "Save & Reload" calls `saveConfig()` + `saveSettings()` then `fullReload`

### About page (new)

- Displays name, version, author, license, repo/issue links (from `appinfo.h`)
- **Storage**: app directory size + all library files total size (separate)
- **Paths**: executable path (opens folder) + config folder path (opens folder) — clickable
- **Update check**: fetches `api.github.com/repos/.../releases/latest`, strips `v` prefix, compares `major.minor.patch`
- Disk usage computed via `QDirIterator` (recursive)

### Override system (new: 10 `getEffective*` methods)

- `window`: size, position, alwaysOnTop
- `ui`: categoryButtonSize, gridCellSize, gridColumns
- `behavior`: copyOnDoubleClick, highlightOnClick, animateThumbnails, animatePreview, showFileTypeTag

### Application info (new: `src/appinfo.h`)

- Inline namespace `AppInfo` — single source for `version()`, `author()`, `license()`, `repoUrl()`, `issuesUrl()`, `apiReleasesUrl()`
- `"2.0.1"`, `"igugyj"`, `"MIT"`

### First-launch flow (changed)

- Before: `QFileDialog::getExistingDirectory` → save to config
- After: modal `SettingsDialog` (4-tab) blocks before any window/tray

### Tray icon (changed)

- Removed `TrayIcon::Version` (moved to `appinfo.h`)
- Tooltip now `AppInfo::name() + " " + AppInfo::version()`
- Removed `action_openRepo` (was `"Open App Dir"` conditionally); now always shows "Open App Dir"
- Removed GitHub link from tray menu

### Double-click tray behavior (changed)

- Before: always toggles first library window
- After: checks `settings.json:doubleClickTarget` — `"settings"` toggles SettingsDialog, `"first-library"`/dirName toggles window

### Dark theme compatibility (changed)

- `StickerCell` background: hardcoded `#f5f5f5` → `QPalette::Base`
- `StickerCell` highlight: hardcoded → `palette().color(QPalette::Highlight)`
- `CategoryButton` QSS: injected via palette colors instead of `#ffffff` / `#e8f4f8` / `#409eff`
- All plain `QLabel` links: `color: palette(highlight)`

### Window always‑on‑top (changed)

- `WindowStaysOnTopHint` reapplied in `showWindow()` each time (was set once in constructor)
- `showWindow()` reapplies geometry (position + size) every show
- `getEffectiveAlwaysOnTop()` with per-library override

### Highlight & copy (changed)

- `StickerCell::setHighlightEnabled(bool)` / `setCopyOnDoubleClick(bool)` — driven by config
- Highlight on click and copy on double-click are per-library configurable

### Search & cache (changed)

- `searchDelayMs` moved from `config.json` to `settings.json`; read via `m_config->getSearchDelayMs()`
- `thumbnailCacheSize` moved from `config.json` to `settings.json`; per-library via `getEffectiveThumbnailCacheSize()`

### File structure (restructured)

- Source files moved into subdirectories: `src/core/`, `src/ui/`, `src/utils/`
- `CMakeLists.txt`: `GLOB_RECURSE`, linked `Qt6::Network`, `include_directories` for subdirs
- All dialog `QFileDialog::getExistingDirectory` calls: `QFileDialog::DontUseNativeDialog`
- Removed `docs/.ai/`, `GitHub/img.gif`, stale `thirdparty/QtTheme/`

### Code quality

- `reloadLibrary()` now calls `recalculateGridColumns()`
- `populateCategories()` updates category panel width when button size changes
- `onStickerClicked()` clears highlight on other cells
- Version comparison in update check strips `v` prefix, parses numeric (major.minor.patch)
- `QFile`: atomic write pattern for both config files
- `settings.json`: no auto-save (only on explicit `saveSettings()`)

**Full Changelog**: [v1.8.0...v2.0.1](https://github.com/igugyj/StickersManager2/compare/v1.8.0...v2.0.1)

---

> Old version changelog please check [CHANGELOG.v1](docs/CHANGELOG.v1.md)
