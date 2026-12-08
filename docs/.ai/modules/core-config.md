# ConfigManager 模块

## 职责

读写 config.json + settings.json，提供全项目设置默认值（单源）与每库 effective 覆盖解析。不负责 UI，不自动保存。

## 关键文件

| 文件路径 | 作用 |
|---|---|
| `src/core/configmanager.h` | `LibraryConfig` 结构、getter 声明、`defaultBlock`/`defVal`/`effVal` 私有辅助 |
| `src/core/configmanager.cpp` | `hardDefaults()`（configmanager.cpp:10）、`defaultSettings()`（:59）、`mergeDefaults`（:45）、读写实现 |
| `src/core/thememanager.h/.cpp` | `ThemeManager`：`QStyleFactory` 样式枚举（`availableThemes`）、key 规范化（未知 → `Fusion`）、`apply()`（去重 no-op + 失败回退） |
| `src/core/stickersort.h/.cpp` | 贴纸排序纯逻辑：字符串 ↔ 枚举、`sortedStickerPaths()`（名称 QCollator / 修改时间 / 大小） |

## 数据流

```
config.json → loadConfig() → mergeDefaults(default{} ← hardDefaults()) → getLibraries()（按 id 排序）
getEffectiveXxx(lib) → effVal(lib,cat,key) → lib.settings[cat][key] → default[cat][key] → hardDefaults()
settings.json → loadSettings() → getDoubleClickTarget()/getLanguage()/getTheme()/getSortKey()/getSortOrder() 等
显式 saveConfig()/saveSettings()（QSaveFile）→ 写盘
language → LanguageManager::apply() 解析并装载翻译器（ConfigManager 不做 locale 决策）
theme → ThemeManager::apply() 枚举/回退/应用 QStyle（ConfigManager 只存 key）
setSortKey/setSortOrder → 值变化时 emit sortPreferenceChanged() → 各 MainWindow 同步控件 + 重排 → 工具栏处理器 saveSettings()
`theme` 默认 `Fusion`，`sortKey` 默认 `name`，`sortOrder` 默认 `asc`；均只存在 `defaultSettings()` 一处
```

## 依赖关系

- 依赖：Qt Core（QJson/QFile/QSaveFile/QStandardPaths）
- 被依赖：AppController（appcontroller.cpp）、MainWindow、SettingsDialog 各页、TrayIcon

## 关键规则

- 默认值**只**在 `hardDefaults()` / `defaultSettings()`，getter 无 fallback 参数
- `id` = 顺序标记（0..n-1 连续）：`getLibraries()` 按 id 排序，缺失 id（legacy）取数组位置，拖拽重排重编号
- `enabled` = 热键开关**仅**：只影响热键注册与冲突计算，不影响窗口/托盘/双击目标/统计
- 配置路径：`[EXE_DIR]/.stickersmanager/`（applicationDirPath 相对，非可移植配置）
- `settings.json` 的 `language` 仅存储；解析、系统检测、未知值兜底、翻译器装载都在 `LanguageManager`（见 [core-i18n.md](./core-i18n.md)）
- `settings.json` 的 `theme` 仅存储；枚举/规范化/回退/应用都在 `ThemeManager`，未知 key 不写回配置
- **排序立即保存例外**：`setSortKey()` / `setSortOrder()` 只在值变化时写内存并发 `sortPreferenceChanged`，落盘由 `MainWindow` 工具栏处理器调用 `saveSettings()`（这是"配置无自动保存"的唯一显式例外）
- `getEffectiveKeepOpenAfterCopy(lib)` 走标准三段链（库 `settings.window.keepOpenAfterCopy` → `default.window.keepOpenAfterCopy` → `false`）

## 变更记录索引

- 2026-12-08：新增 settings.json `theme` / `sortKey` / `sortOrder`；`sortPreferenceChanged` 信号；`keepOpenAfterCopy` 默认值与 effective 解析
- 2025-01-14：docs/.ai Init（首次记录）
- 2026-12-05：新增 settings.json `language` 键（默认 `""` 跟随系统）
