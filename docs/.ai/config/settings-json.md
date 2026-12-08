# settings.json 配置

## 配置位置

`[EXE_DIR]/.stickersmanager/settings.json`（与 config.json 同目录）

## 关键配置项

| 配置项 | 默认值 | 作用/后果 |
|---|---|---|
| `doubleClickTarget` | `"settings"` | 托盘双点目标：`"settings"` / `"first-library"` / 库 id 字符串 / 旧版 dirName |
| `searchDelayMs` | `300` | 搜索防抖毫秒数 |
| `thumbnailCacheSize` | `200` | 缩略图 LRU 缓存上限 |
| `checkForUpdatesOnStartup` | `true` | 启动查 GitHub 更新 |
| `startWithWindows` | `false` | 开机自启 |
| `logLevel` | `""`（未设置） | 日志级别；空 = 按构建类型推导（控制台构建 Debug，否则 Warning）；值为 `Debug`/`Info`/`Warning`/`Critical`/`Fatal`，等于构建默认时不落盘 |
| `language` | `""`（跟随系统） | 界面语言：`""` 跟随系统（任一 `zh*` → `zh_CN`，否则 `en`）；`"en"` / `"zh_CN"` 显式；未知值回退英文；Base 页选“系统默认”时**清除该键**；Save & Reload 后生效 |
| `openSettingsHotkey` | `"Ctrl+I"` | 全局热键：打开/切换设置对话框（录制模式字符串如 `"Ctrl+Shift+E"`；`""` = 未绑定） |
| `openSettingsHotkeyEnabled` | `true` | 上述热键的启用开关（Base 页 "Enable" 复选框） |
| `theme` | `"Fusion"` | 界面主题 = `QStyleFactory` key（Qt 原生样式，无第三方依赖）；Base 页 Appearance 分组**动态枚举**可选样式；未知/不可用回退 `Fusion`（只记 `qWarning`，不回写配置）；Save & Reload 后生效 |
| `sortKey` | `"name"` | 贴纸列表排序键：`"name"` / `"date"`（修改时间）/ `"size"`；主窗口工具栏选择，**点击立即落盘** |
| `sortOrder` | `"asc"` | 排序方向：`"asc"` / `"desc"`；主窗口工具栏最右侧箭头按钮切换，**点击立即落盘**；Recent 伪类目不参与排序 |

## 修改注意

- 默认值单源：`defaultSettings()`（configmanager.cpp:58），getter 无 fallback 参数
- `doubleClickTarget` 匹配顺序（appcontroller.cpp `onTrayActivated`，:311-370）：`"settings"` → `"first-library"`/空 → 库 id → 旧版目录名（QFileInfo::fileName）
- 读走 `loadSettings()`（AppController 两条重载路径都先 loadSettings，appcontroller.cpp）
- 无自动保存：Settings "Save & Reload" 才写盘。**唯一例外**：主窗口排序工具栏（`sortKey` / `sortOrder`）点击立即 `saveSettings()`，并由 `ConfigManager::sortPreferenceChanged` 同步所有窗口（详见 [modules/core-config.md](../modules/core-config.md)、[modules/ui-mainwindow.md](../modules/ui-mainwindow.md)）
- `theme` 由 `ThemeManager` 解析/应用（`src/core/thememanager.*`）：`main.cpp` 在重复实例提示前应用，`AppController` 在首启、`fullReload`、`applyChanges` 后再应用（无需重启）；相同 key 重复 `apply()` 为 no-op
- `language` 由 `LanguageManager::apply()` 解析；应用 `.qm` 从 `<exe>/language` 加载，缺失时回退英文（详见 [modules/core-i18n.md](../modules/core-i18n.md)）

## 环境变量

无（纯配置文件）
