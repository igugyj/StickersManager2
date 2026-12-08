# SettingsDialog 模块

## 职责

四标签页配置对话框（General / Libraries / Base / About），"Save & Reload" 应用全部页面并触发 `applied` 信号。QPointer 单例，托盘双点开合。

## 关键文件

| 文件路径 | 作用 |
|---|---|
| `src/ui/settingsdialog.h/.cpp` | 对话框容器、标签页组装（:33-36）、onSave（:60）、applied 信号 |
| `src/ui/generalsettingspage.h/.cpp` | General：窗口（位置/尺寸/置顶/**复制后保持窗口打开**）/网格/行为默认值 |
| `src/ui/librarysettingspage.h/.cpp` | Libraries：库管理、拖拽重排（重编号 id）、热键捕获、结构统计、库级覆盖（含 Window 的 `keepOpenAfterCopy`） |
| `src/ui/basesettingspage.h/.cpp` | Base：语言（跟随系统 / English / 简体中文）、**Appearance 主题下拉（`themeCombo`，动态枚举 Qt 样式）**、双击目标等 settings.json 项、Log Level、全局设置热键（Hotkey 分组：Enable 开关 + `HotkeyCaptureButton` 录制、冲突标红） |
| `src/ui/aboutpage.h/.cpp` | About：版本对比、更新检查 |
| `src/ui/settingswidgets.h` | 共享组件：`makeSpinBox`、`makeOverrideSpinBox`（0=General）、`makeBoolCombo`、`boolToCombo`、`makeInfoButton` |

## 数据流

```
托盘双点/菜单 → showSettings(toggle) → QPointer 检查 → new SettingsDialog(&config, true)
Save & Reload → 各页 apply → saveConfig() + saveSettings() → emit applied → applyChanges（appcontroller.cpp:217）
Base 页语言下拉 → 保存时写 settings.json language（系统默认则删键）→ applyChanges → LanguageManager::apply
Base 页 Appearance 主题下拉 → 保存时写 settings.json theme → applyChanges → ThemeManager::apply（无需重启）
General 窗口分组 / Libraries 覆盖组 → default.window.keepOpenAfterCopy / 库级 settings.window.keepOpenAfterCopy
Base 页 show → 刷新双击目标下拉 + 重算设置热键冲突；Libraries 页 show → 重算库热键冲突（settingsdialog.cpp:50-57，双向标红）
```

## 依赖关系

- 依赖：ConfigManager、四个设置页、settingswidgets.h
- 被依赖：AppController（appcontroller.cpp `showSettings`、首启模态 tmpDlg）

## 关键规则

- 共享组件**只**在 settingswidgets.h 定义，页面 include 绝不重声明
- "Save & Reload" 后对话框保持打开
- 首启模式：`SettingsDialog tmpDlg(&config, false, nullptr)` 模态，Accepted 后 loadSettings
- 语言切换**不在下拉变化时立即生效**，只在 Save & Reload 后应用；英文源串是 `zh_CN.ts` 的翻译键，不得为翻译便利改动（Qt 测试只断言未翻译文案）
- Bool 覆盖项显示文本随语言重译，但 item data 固定 `general`/`on`/`off`，持久化与比较一律用 `currentData()`
- **Appearance / Theme**：下拉项由 `ThemeManager::availableThemes()` 动态生成（当前 Qt 环境实际可用的 `QStyleFactory` 样式，不硬编码列表）；样式显示名属于产品名，不翻译；当前值经 `normalizeThemeKey` 回显（未知/不可用显示为 Fusion）；tooltip 提示 *Save & Reload* 后生效
- **Keep Window Open After Copy**：General 页 Window 分组复选框（`keepOpenAfterCopyCheck`，默认 false）；Libraries 覆盖组同名下拉（`keepOpenAfterCopyOverride`，General/On/Off）；两处都只在 Save & Reload 时落盘
- **消息框必须挂到设置对话框**：`makeInfoButton` 的 `QMessageBox` 以 `parent->window()` 为 owner（不能传 `nullptr`），否则 `Always on Top` 的 SettingsDialog 会盖住模态提示框并阻塞整个应用
- 新增用户可见文案用 `tr()` + `src/utils/i18n.h` 绑定（详见 [core-i18n.md](./core-i18n.md)）

## 变更记录索引

- 2026-12-08：修复信息弹窗被 Always-on-Top 设置窗口遮挡（`QMessageBox` 改为以对话框为 parent）
- 2026-12-08：Base 页新增 Appearance 主题下拉（Qt 原生样式动态枚举）；General/Libraries 新增"复制后保持窗口打开"（全局默认 + 库级覆盖）
- 2025-01-14：docs/.ai Init（首次记录）
- 2026-12-05：Base 页新增语言选择（系统默认 / English / 简体中文），Save & Reload 后热切换
