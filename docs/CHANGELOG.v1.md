# Changelog — 1.7.0 → v1.8.0 (2026.05.29)

### Added

- File type labels (GIF, PNG, etc.) on stickers in the list
- Setting to show/hide file type labels

### Changed

- Removed unused version configuration for a cleaner project structure
- Updated documentation with a lovely caption
- Unified GitHub contributor username

**Full Changelog**: [1.7.0...v1.8.0](https://github.com/igugyj/StickersManager2/compare/1.7.0...v1.8.0)

# Changelog — ver20260517.8 → 1.7.0 (2026.05.18)

### Added

- Animated sticker support (GIF)

### Changed

- Perf: lazy load/unload animated stickers by scroll viewport
- Async loading for image preview dialog
- Simplified CMake flags
- Updated docs

**Full Changelog**: [ver20260517.8...1.7.0](https://github.com/igugyj/StickersManager2/compare/ver20260517.8...1.7.0)

# Changelog — ver20260501.7 → ver20260517.8 (2026-05-17)

> I learned the rule of version number, this release should be `1.6.0`

### Added

- Category search input on left sidebar — filter category buttons by name, click to jump to the matching category
- Rescan button now hot-reloads config: creates windows for new libraries, rebuilds hotkey map and tray menu without restart

### Changed

- Simplified config JSON format: removed legacy fields (`libraryPath`, `shortcuts`, flat `windowPosition`/`windowSize`, unused `lazyLoadEnabled`); window settings grouped under `window.position`/`window.size`
- Cleaned up ~400 lines of dead code (unused mouse hook, stale methods, duplicate includes)
- Updated all markdown docs to match current codebase
- Refactored the single-instance implementation, no longer occupying the port
- Style restructured to Fusion, consistent across platforms

Note: old config files are still read correctly via backward-compatible fallbacks.

**Full Changelog**: [ver20260501.7...ver20260517.8](https://github.com/igugyj/StickersManager2/compare/ver20260501.7...ver20260517.8)

# Changelog — ver20260416.6 → ver20260501.7 (2026-05-01)

### Fixes

- Fixed an issue where the configuration file would be **cleared or reset to default** when the program exits unexpectedly (e.g., crash, forced termination)
- Fixed a bug that caused the program to crash when double‑clicking the system tray icon

Note: new configuration still requires a restart of the software to take effect.

**Full Changelog**: [ver20260416.6...ver20260501.7](https://github.com/igugyj/StickersManager2/compare/ver20260416.6...ver20260501.7)

# Changelog — ver20260116.5 → ver20260416.6 (2026-04-16)

### Added

- **多贴纸库支持**：现在可以管理多个独立的贴纸库，方便分类与切换
- **响应式布局**：界面可根据窗口大小自动调整，适配不同屏幕尺寸

### Changed

- 更新 `README.md`，完善项目介绍与使用说明
- 新增配置示例，帮助用户快速自定义设置

**Full Changelog**: [ver20260116.5...ver20260416.6](https://github.com/igugyj/StickersManager2/compare/ver20260116.5...ver20260416.6)

# Changelog — ver20260106.4 → ver20260116.5 (2026-01-17)

### Fixes

- 修复复制表情可能失效的问题（不一定有效）
- 修复窗口顶置

**Full Changelog**: [ver20260106.4...ver20260116.5](https://github.com/igugyj/StickersManager2/compare/ver20260106.4...ver20260116.5)

# Changelog — initial release: ver20260106.4 (2026-01-06)

- First release
- Python version: <https://github.com/csy214-beep/StickersManager>
