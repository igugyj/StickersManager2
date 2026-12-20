# MainWindow 模块

## 职责

每库一个窗口：分类面板 + 贴纸网格，滚动虚拟化渲染，搜索（贴纸/分类），排序工具栏（名称/日期/大小 + 升降），复制/预览交互，缓存有效设置（m_eff）。

## 关键文件

| 文件路径 | 作用 |
|---|---|
| `src/ui/mainwindow.h` | `EffectiveSettings` 结构（:23）、成员、槽/私有方法声明 |
| `src/ui/mainwindow.cpp` | initUI、populateCategories、updateVisibleCells、搜索、排序工具栏、事件 |
| `src/core/stickersort.h/.cpp` | `sortedStickerPaths()`：排序键（QCollator 名称 / 修改时间 / 大小）+ 方向 |
| `src/ui/stickercell.h/.cpp` | 贴纸单元格：自绘单 widget（缩略图/名称/大小/类型角标预渲染 pixmap）+ 异步 GIF 播放器（`setInViewport` 启停） |
| `src/ui/categorybutton.h/.cpp` | 分类按钮：名称/计数 + 可选时钟图标 |
| `src/core/highlighmanager.h` | HighlightManager：路径驱动高亮，单一状态源 |

## 数据流

```
m_config + LibraryConfig → 构造 → loadLibrary()（StickerLibrary 扫描）→ populateCategories()
显示分类 → displayStickers → relayoutGrid → updateVisibleCells（只建视口内 StickerCell；`isBackgrounded()` 时不创建）→ refresh()
滚动 → recalculateGridColumns → updateCellVisibility → setInViewport（GIF 启停；后台时不启动）
搜索 → onSearchTextChanged → delayedSearch（QTimer）→ performSearch → displayStickers
排序 → 工具栏 sortKeyCombo / sortOrderButton → ConfigManager::setSortKey/setSortOrder（值变化才发 sortPreferenceChanged）→ 所有 MainWindow onSortPreferenceChanged → syncSortControls + refreshStickerView → displayStickers(applySort=true) → 工具栏处理器 saveSettings()（立即落盘）
双击（左键）→ onStickerDoubleClicked → 复制 + RecentUsageStore::recordUse → 隐藏窗口（keepOpenAfterCopy=true 时不隐藏；hideEvent 里顺带关预览）
左键 → onStickerClicked → setHighlightedPath +（预览开着时）m_previewDlg->setCurrentFile(categorySiblings, path) → currentFileChanged → onPreviewFileChanged → 滚动到行 + 高亮
右键 → onStickerRightClicked → setHighlightedPath + 开/关 ImagePreviewDialog(filePath, animatePreview, siblings)
中键 → onStickerMiddleClicked → closePreview() + setHighlightedPath + `explorer.exe /select,<native路径>`（受 SuzuEmojy 启发；关预览**必须**在高亮之前）
预览切换 → currentFileChanged → onPreviewFileChanged → setHighlightedPath + 滚动到目标 cell
窗口 hide / 最小化 → closePreview()（隐即关闭，不恢复）+ 全 cell setInViewport(false)（`stopAnimation` 取消解码并清帧队列）+ ThumbnailCache::clear() → logMemoryState("hidden-released") → 1/5/15/60s `decay+Xs` 采样行
关闭预览 → onPreviewClosed → m_highlightManager.clearHighlight()
窗口 show / 最小化恢复 → 若 `m_sortDirty` 先 `refreshStickerView()` → updateCellVisibility()（恢复视口动画）→ logMemoryState("shown")
```

## 依赖关系

- 依赖：ConfigManager、StickerLibrary、ThumbnailCache、AsyncThumbnailLoader、StickerCell、CategoryButton、ImagePreviewDialog、RecentUsageStore
- 被依赖：AppController（appcontroller.cpp `createWindows`）、TrayIcon（showSubMenu）

## 关键规则

- **新设置三处**：`EffectiveSettings` 字段 + `refreshEffectiveSettings()` 填充 + 热路径读 `m_eff`（updateVisibleCells）
- **排序工具栏**（`initUI`，objectName `sortKeyCombo` / `sortOrderButton`）：布局 `[搜索框 stretch=1][sortKeyCombo][sortOrderButton]`，即搜索框占满剩余宽度、排序控件固定在右侧
  - 排序状态持久化在 `settings.json`（`sortKey` / `sortOrder`），是**全局**偏好：`onSortPreferenceChanged` 同步所有窗口的控件并重排，**点击立即 `saveSettings()`**（"配置无自动保存"的唯一例外）
  - 排序键：Name（`QCollator` 数字感知 + 大小写不敏感）、Date（`QFileInfo::lastModified()`）、Size（`QFileInfo::size()`）；升降由最右侧单箭头按钮切换（Up = 升序 / Down = 降序）；平局按名称升序
  - **Recent 伪类目不参与排序**：`showCategory("Recent")` 置 `m_viewingRecent=true`、`displayStickers(paths, false)`（保持使用时间顺序），并禁用两个排序控件；搜索/切回普通类目恢复可用
  - 隐藏窗口收到排序变更只置 `m_sortDirty`，`showEvent` 再补一次 `refreshStickerView()`（避免隐藏窗口白重建 cell）
  - 预览的类目兄弟列表走同一 `sortedStickerPaths()`，左右切换顺序与网格一致
  - `populateCategories(bool activateDefaultView = true)`：`false` 只重建左侧按钮、不切默认视图（供保持窗口打开时首次创建 Recent 使用）
- **复制后保持窗口打开**（`keepOpenAfterCopy`）：`EffectiveSettings.keepOpenAfterCopy` 在 `onStickerDoubleClicked` 里门控 `hide()`；默认 `false` = 原行为（复制后隐藏）。为 `true` 时首次创建 Recent 走 `populateCategories(false)`，不打断当前类目/搜索
- 语言切换时 `changeEvent` 除 Recent 显示名/类目搜索外还调 `syncSortControls()`，刷新升降箭头 tooltip 与 Recent 禁用提示
- 可见性由 showWindow()/hide() 控制；closeEvent 与 resizeEvent 回写窗口几何
- **后台/最小化零动画**（2026-12-20，异步播放器落地后）：
  - `isBackgrounded()` = 不可见或最小化：`updateVisibleCells()` / `updateCellVisibility()` 在后台时不创建 cell、不启动 GIF；从未显示过的窗口不加载缩略图/动画
  - 最小化（`changeEvent` `WindowStateChange`）走 `suspendView()` 卸动画（走 `hideEvent` 之外的路径）
  - `hideEvent`：对全部 cell `setInViewport(false)`（`AnimationManager::stopAnimation` 取消 worker 解码并清空帧队列）+ `m_thumbnailCache->clear()`，**不** `clearStickerCells()` —— cell 保留 `m_currentPixmap`，重开零闪烁；`showEvent` 调 `updateCellVisibility()` 恢复
  - 量化：70-GIF 重库隐藏后 5s CPU 0ms、播放器 `mCreated=63 == mDestroyed=63`、private 152MB → `decay+1s` 23MB；自绘后 102-GIF 库 10s CPU 16.8s、GUI ping 平均 2.3ms
  - `logMemoryState()` 在 hide/show 输出 `[mem]` 行（cells/cellPixKB/movies/catBtn/cache + `mCreated/mDestroyed` 全局播放器计数 + `privMB/wsMB`），Info 级别；hide 释放后另有 1/5/15/60s `decay+Xs` 采样行（判回落 vs 钉死）；`processMemoryUsage()` 助手用 `GetProcessMemoryInfo`（需 `<windows.h>` 在 `<psapi.h>` 之前）
- Recent 伪分类：空隐藏、首用现场创建、右键清空（见 core-recent）
- 窗口标题 `"Stickers Manager - <dirName>"` 由 `MainWindow::windowTitleText()` + `bindWindowTitle` 绑定（`mainwindow.cpp:154`），产品名前缀不翻译
- **高亮管理**：HighlightManager 路径驱动，单一状态源 `m_highlightedPath`
  - `setHighlightedPath(path)` 设置路径并 refresh 所有 cell
  - `clearHighlight()` 清空路径并 refresh
  - `refresh()` 遍历 `m_cellMap`，路径匹配 → `setHighlighted(true)`，否则 `setHighlighted(false)`
  - 调用时机：左键点击、右键打开预览、中键打开资源管理器、预览切换上下张、updateVisibleCells 新建 cell 后
  - `onPreviewFileChanged` 先按索引滚动到目标行，再设置高亮路径（解决虚拟滚动 cell 不在 map 的问题）
  - 关闭预览时调用 `clearHighlight()` → **顺序红线**：中键必须先 `closePreview()` 再 `setHighlightedPath`，否则高亮刚设就被清掉（验收日志 `setHighlightedPath: "..." old: ""` 即该顺序的实证）
- **高亮样式**：`StickerCell::setHighlighted` 用 `QApplication::palette().color(QPalette::Highlight)` 取色（非 palette()，避免不一致）
- **鼠标分发（cell 只发信号，动作在 MainWindow）**：`mousePressEvent` 三分支 → `rightClicked` / `middleClicked` / `clicked`；`mouseDoubleClickEvent` 仅**左键**做复制（中键/右键双击直接 return，避免中键双击既复制又开两次资源管理器）。左键在预览开着时还会 `ImagePreviewDialog::setCurrentFile()` 把预览**切到被点的 cell**（同类目命中索引，跨类目重建 siblings）
- **`MainWindow::closePreview()`**（幂等助手）**三处调用**：**右键 toggle 关闭**、**`hideEvent`（隐即关闭，不恢复）**、**中键打开资源管理器前** —— 预览是独立 top-level 窗口，不随父窗口 `hide()` 隐藏，必须显式关
- `mousePressEvent` 不做高亮，仅发射信号
- **i18n**：窗口标题 `"Stickers Manager - <dirName>"` 的产品名前缀不翻译（dirName 原样）；Recent 显示名、搜索占位、右键菜单、托盘提示等用 `tr()` + `src/utils/i18n.h` 绑定，状态型显示名在 `changeEvent` 刷新（详见 [core-i18n.md](./core-i18n.md)）

## 变更记录索引

- 2026-12-20：异步 GIF 动画接入（`AnimationManager` 播放器启停）；`isBackgrounded()` / 最小化 `suspendView()` 零动画守卫；隐藏释放播放器帧队列 + 缩略图缓存；`StickerCell` 自绘单 widget
- 2026-12-08：工具栏压缩搜索框 + 排序键/升降控件（settings.json 全局偏好、点击立即落盘、多窗口同步、Recent 禁用）；`displayStickers(applySort)` / `populateCategories(activateDefaultView)`；复制后保持窗口打开（`keepOpenAfterCopy`）
- 2026-12-05：多语言支持：标题/Recent 显示名/搜索/右键菜单接入 i18n 绑定，Recent 显示名在 LanguageChange 时刷新
- 2026-10-26：新增中键 `middleClicked` → `onStickerMiddleClicked`（关预览 → 高亮 → `explorer /select`）；双击限左键复制；预览残留修复：`hideEvent` 里 `closePreview()`（隐即关闭）；预览跟随点击（`onStickerClicked` → `setCurrentFile`）
- 2026-10-25：隐藏即释放（hideEvent 卸 GIF + 清缩略图缓存）+ `[mem]` 内存埋点（hideEvent/showEvent）
- 2025-01-14：docs/.ai Init（首次记录）
