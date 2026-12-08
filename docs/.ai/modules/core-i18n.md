# 国际化（i18n）模块

## 职责

运行时英文 / 简体中文界面切换：默认跟随系统语言，`settings.json` 用户设置优先，英文为源语言与最终兜底；翻译目录在仓库根 `languages/`，构建时由 lrelease 输出到 `<build>/language/`，运行时从 `<exe>/language` 加载。切换在 Settings 的 **Save & Reload** 时生效，无需重启。

## 关键文件

| 文件路径 | 作用 |
|---|---|
| `src/core/languagemanager.h/.cpp` | 单例 `LanguageManager`：语言解析、系统语言检测、应用/Qt 翻译器装载与卸载、`languageChanged` 信号、`LanguageChange` 手动派发、`.qm` mtime+size 戳 |
| `src/utils/i18n.h` | `LanguageChangeBinding` + `bindText/bindTitle/bindToolTip/bindPlaceholder/bindWindowTitle/bindTabText/makeBoundLabel` |
| `languages/zh_CN.ts` | 唯一翻译目录（lupdate 维护，179 条；英文无 `.qm`） |
| `CMakeLists.txt` | `LinguistTools`、`translations` ALL 目标（`Qt6::lrelease` → `build/language/zh_CN.qm`）、`windeployqt --translations zh_CN` |
| `src/ui/basesettingspage.*` | Base 页语言下拉（系统默认 / English / 简体中文）与持久化 |
| `src/ui/settingswidgets.h` | `BoolCombo` 等共享控件：显示文本随语言重译，item data 固定 `general`/`on`/`off` |

## 语言解析规则

`settings.json` 的 `language`：

| 值 | 结果 |
|---|---|
| `""`（默认） | 跟随系统：`QLocale::system().uiLanguages()` 中任一 `zh*` → `zh_CN`，否则 `en` |
| `"en"` | 英文（源字符串，不加载 `.qm`） |
| `"zh_CN"` | 简体中文 |
| 其它/未知 | 英文 |

- 匹配大小写不敏感；`"zh-CN"` 及其它 `zh*` 值也归一为 `zh_CN`（与系统检测规则一致），其余未知值回退英文
- 选“系统默认”保存时**清除** `language` 键，不写空串
- 应用 `.qm` 缺失或无效时回退英文，并写警告日志 `Language file not found or invalid`
- Qt 标准对话框翻译器查找顺序：`<exe>/translations` → `QLibraryInfo::TranslationsPath`；每个目录同时尝试 `qtbase_<code>.qm`（Qt 安装包名）与 `qt_<code>.qm`（windeployqt 部署的伞名）

## 运行时机制

```
main.cpp（重复实例提示前）→ LanguageManager::apply(settings.language)
AppController 构造 / 首启模态后 / fullReload / applyChanges（Save & Reload）→ applyLanguage()
apply() → resolve + .qm mtime/size 判重 → removeTranslator() → 装新翻译器
       → 手动向顶层控件派发 QEvent::LanguageChange → i18n.h 绑定重译 + changeEvent
LanguageManager::languageChanged → TrayIcon::retranslate()（QSystemTrayIcon 不是 QWidget）
```

- **无 `QFileSystemWatcher`**：只有 Save & Reload 触发 `apply()`；判重键 = 解析后的语言代码 + 应用 `.qm` 的 mtime+size，翻译重编译后能被拾取，未变化时不做无谓重译
- `removeTranslator()` 不保证自动派发 `LanguageChange`，故 `LanguageManager` 显式分发给所有顶层控件
- 托盘不是 QWidget，收不到 `LanguageChange`，靠 `languageChanged` 手动重译
- 首启模态期间/热键录制期间的行为见 `AppController`（语言应用早于窗口与托盘创建）

## 写 UI 文案的规则

1. **所有用户可见字符串用 `tr()` + i18n 绑定**，不要只写 `tr()` 字面量：本项目 UI 在 C++ 构造函数中创建，Qt 不会自动重译。
   ```cpp
   auto *label = makeBoundLabel(this, [this] { return tr("Language:"); });
   bindText(button, [this] { return tr("Save && Reload"); });
   ```
   回调立即执行一次，之后每次 `LanguageChange` 再执行；绑定 parent 到目标控件，随控件销毁。
2. **状态型/动态拼接文案**在控件 `changeEvent(QEvent::LanguageChange)` 中刷新。现有实现：`MainWindow`（Recent 显示名、排序箭头 tooltip / Recent 禁用说明）、`ImagePreviewDialog`（First/Last/加载状态）、`HotkeyCaptureButton`（录制提示）。
3. **分类键与显示名分离**：`CategoryButton` 内部键保持 `Recent`，显示名走翻译（最近使用）；分类搜索匹配显示名。
4. **布尔下拉用 item data 判断**（`general`/`on`/`off`），`currentText()` 会随语言变化，不能用于持久化或比较。
5. **不翻译**：产品名 `Stickers Manager`、配置键、热键字符串、日志消息、文件名/扩展名/大小单位（KB/MB）、内部 `Recent` 键。
6. 英文源串是 `languages/zh_CN.ts` 的翻译键，必须保持精确；改动后重跑 `lupdate`。Qt 测试只断言未翻译文案（产品名窗口标题、内部 `Recent` 键、枚举状态），因此不随语言变化。

## 翻译维护

```powershell
# 1. 重新扫描源码，更新/新增条目
& 'D:\Qt\6.10.1\mingw_64\bin\lupdate.exe' src -ts languages\zh_CN.ts -locations none

# 2. 翻译 languages/zh_CN.ts 中的新条目

# 3. 正常构建即触发 translations 目标（也可单独构建）
cd build
cmake --build . --target translations -- -j8
# 产物：build/language/zh_CN.qm
```

- 翻译编辑是普通构建输入，**无需重跑 `cmake ..`**
- `lrelease` 输出应保持 `179 finished / 0 unfinished`（条目数随新增文案增长）
- 发布包：`windeployqt` 会把 Qt 翻译放到 `<exe>/translations/qt_zh_CN.qm`；`pkg.iss` 递归打包 `release\*` 会带上 `language/` 与 `translations/`

## 测试

- 测试层是 Qt Test + CTest（`tests/`），不读真实配置：UI 测试用英文源串环境（不加载翻译器），断言只碰未翻译文案/枚举/属性。
- 手工 i18n 验证（2026-12-05，49/49）：zh_CN 四设置页 / Recent 最近使用与右键菜单 / Qt 文件框与消息框；zh→en→zh 热切换；系统默认；未知 `fr`；删除 `zh_CN.qm` 回退英文 + 日志警告。
- 历史回归（PowerShell E2E，已于 2026-12-05 被 Qt Test 层替换）：`test_structure_hint` 31/31、`test_addlib` 29/29、`test_reload_path` 19/19、`test_preview` 14/14。

## 已知边界

- 只支持 `en` / `zh_CN`；新增语言需在 `LanguageManager::supportedLanguages()` 注册（Base 页下拉自动生成）→ `resolve()` 接受该 code → 新增 `languages/<code>.ts` 并加入 `CMakeLists.txt` 的 `TS_FILES` → 补翻译；Qt 标准对话框翻译按需提供 `qtbase_`/`qt_<code>.qm`
- 系统语言变化不会在运行中自动跟随；需重启或重新 Save & Reload
- 英文模式不加载应用 `.qm`，因此英文文案改动不需要翻译文件

## 变更记录索引

- 2026-12-08：新增 11 条文案（主题 / 排序 / 复制后保持打开），目录 179 条全部完成；MainWindow 排序 tooltip 随 LanguageChange 刷新
- 2026-12-05：多语言支持首次落地（LanguageManager、i18n 绑定、zh_CN 目录、Base 页语言选择、Qt 翻译部署）
