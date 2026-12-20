# 开发最佳实践

## 新增设置项流程（五步，缺一不可）

1. `hardDefaults()`（configmanager.cpp:10）或 `defaultSettings()`（:58）加默认值 —— 单源
2. ConfigManager 加 getter（无 fallback 参数）
3. `EffectiveSettings`（mainwindow.h:23）加字段 + `refreshEffectiveSettings()` 填充 —— 否则滚动热路径读不到
4. 设置页（General 或 Libraries）加控件，用 `settingswidgets.h` 共享组件
5. 库级可覆盖项：加 `getEffectiveXxx(lib)` 走 `effVal()`

## 用户可见文案（i18n）

- 新文案一律 `tr()` + `src/utils/i18n.h` 绑定（`bindText/bindTitle/bindToolTip/bindPlaceholder/bindWindowTitle/bindTabText/makeBoundLabel`）：C++ 构造的文案不会自动重译
- 动态/状态型文案在 `changeEvent(QEvent::LanguageChange)` 中刷新（参考 MainWindow / ImagePreviewDialog / HotkeyCaptureButton）
- 英文源串是 `zh_CN.ts` 的翻译键，保持精确；改动需重跑 `lupdate`（Qt 测试只断言未翻译文案）
- 流程：改文案 → `lupdate src -ts languages/zh_CN.ts -locations none` → 补翻译 → 构建（`translations` 目标自动 lrelease）
- 不翻译：产品名、配置键、热键串、日志、文件名/扩展名/大小单位、内部 `Recent` 键
- 详见 [modules/core-i18n.md](../modules/core-i18n.md)

## 源文件管理

- 新 `.cpp/.h/.hpp` 加进 `src/` 后**必须重跑 `cmake ..`**（FILE(GLOB_RECURSE) 只在新配置时纳入）
- 头文件搜索路径：`./ src/ src/core/ src/ui/ src/utils/ thirdparty/stb`（CMakeLists.txt:41-48）
- 新 Qt 模块：`find_package(Qt6 COMPONENTS ...)` + `target_link_libraries` 两处都要加（CMakeLists.txt:29,60）

## 热路径纪律

- `updateVisibleCells` / `updateCellVisibility` 是滚动热路径：**只读 `m_eff`**，禁止 QJsonObject 查找
- 缩略图/图像解码绝不走 UI 线程（AsyncThumbnailLoader）；GIF 解码/缩放在 `AnimationManager` worker 线程，GUI 只做 16ms 帧泵与贴图
- 离屏 GIF 必须卸载（setInViewport 对称调用）；隐藏/最小化/从未显示的窗口零动画（`isBackgrounded()` / `suspendView()`）

## 线程与信号

- worker 线程 → GUI：`notifyTray()`（QueuedConnection），禁止直接碰托盘
- `AnimationManager`：worker 只解码/缩放入队，`SharedState.frames` 只在 GUI 线程出队/回调；`stopAnimation(id)` 必须置 `cancelled` 并清空帧队列，回调用 `QPointer` 防悬空
- QBuffer 必须 outlive QMovie：仅存的 `ImagePreviewDialog` 路径把 buffer 设为 movie 的 parent（网格 GIF 已改由 `AnimationManager` 管理，见 [modules/core-image.md](../modules/core-image.md)）
- QPointer 管对话框生命周期（settingsDlg、m_previewDlg），配 WA_DeleteOnClose

## 命名与结构

- header-only 工具用 `static` 函数（log.hpp/launcher.hpp/fsutil.hpp），每 TU 一份
- `EffectiveSettings` 命名 `m_eff`；库配置 `m_libConfig`；配置指针 `m_config`
- 分类/贴纸相关 UI 组件在 `src/ui/`，纯逻辑在 `src/core/`

## 违例与后果

- 曾在别处写死默认值 → 与 hardDefaults 分叉；现强制单源 + getter 无 fallback
- 新设置漏加 `EffectiveSettings` → 滚动时表现不一致（m_eff 缺字段）；已列入五步流程
