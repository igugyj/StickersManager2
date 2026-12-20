# 图像与缩略图模块

## 职责

解码图像（主 stb_image、兜底 QImageReader），异步生成缩略图（QtConcurrent + QThreadPool），LRU 缓存，GIF 动画生命周期管理（worker 线程异步解码/缩放 + GUI 帧泵）。

## 关键文件

| 文件路径 | 作用 |
|---|---|
| `src/core/imageloader.h/.cpp` | 解码：stb_image 主、QImageReader 兜底 |
| `src/core/asyncthumbnailloader.h/.cpp` | AsyncThumbnailLoader：QtConcurrent 异步缩略图 |
| `src/core/thumbnailcache.h/.cpp` | ThumbnailCache：LRU QCache（默认 200）；`stats()` 返回条目数 + 估算字节（key→bytes 台账按 `size()` 剪除淘汰键，仅供诊断） |
| `src/core/animationmanager.h/.cpp` | AnimationManager（单例）：专用 `QThreadPool` worker 异步解码+缩放 GIF 帧，GUI 共享 16ms 帧泵，48MB 全局帧预算背压 |
| `src/ui/stickercell.cpp` | `setInViewport()`：滚入 `loadAnimation()`（`startAnimation`）/ 滚出 `unloadAnimation()`（`stopAnimation`）；单 widget `WA_OpaquePaintEvent` 自绘 + 预渲染角标 |
| `src/ui/imagepreviewdialog.cpp` | 全尺寸预览，保留 `QMovie+QBuffer+CacheNone`，`WA_DeleteOnClose` 释放 dialog+movie |

## 数据流

```
文件 → AsyncThumbnailLoader（worker 线程解码+缩放）→ ThumbnailCache（LRU）→ onThumbnailLoaded → StickerCell::setPixmap
GIF：滚入 → loadAnimation → AnimationManager::startAnimation(filePath, targetSize, onFrame) → worker 解码/缩放（Format_ARGB32_Premultiplied）入队 → GUI 16ms 泵 onFrame → StickerCell 更新 pixmap；滚出 → unloadAnimation → stopAnimation（取消 worker + 清空帧队列）
预览：右键 → ImagePreviewDialog（保留 QMovie + QBuffer + CacheNone，buffer 以 movie 为 parent）
```

## 依赖关系

- 依赖：QtConcurrent、QThreadPool、stb（thirdparty/stb）
- 被依赖：MainWindow、StickerCell、ImagePreviewDialog

## 关键规则

- GIF 判定：扩展名 `.gif`（始终按动画处理，缓存）或 `QImageReader::imageCount() > 1`
- **异步动画架构（2026-12-20）**：
  - `AnimationManager` 专用 `QThreadPool`：`qBound(2, QThread::idealThreadCount()/2, 4)` worker；`AnimationDecodeTask` 用 `QImageReader` 顺序解码最多 4 帧/批，在 worker 线程按目标尺寸缩放（`KeepAspectRatio` + `SmoothTransformation`）→ `Format_ARGB32_Premultiplied`
  - 单个共享 GUI `QTimer`（16ms，`CoarseTimer`），仅在存在未完成播放器或待交付帧时运行；每播放器每拍至多交付一帧，落后跳帧；`delayMs` 钳制 20..1000（0/未知 → 100）；多帧 GIF 循环重开 reader；仅一帧可解码的 `.gif` 首帧后置 `finished`
  - 背压：每播放器同时仅一个解码任务在途；高/低水位由 48MB 全局帧预算推导（`perPlayer / bytesPerFrame`，highWater 钳 2..12，lowWater = highWater/2），队列 ≤ lowWater 才派发新任务
  - **红线**：`SharedState.frames` 只在 GUI 线程出队/回调，worker 只解码入队；`stopAnimation(id)` 置 `cancelled` 并清空队列（worker 在各检查点退出、完成后仅未取消时唤醒泵）；`StickerCell` 析构必须 `unloadAnimation()`，回调用 `QPointer` 防悬空
- **量化结论**：异步化后后台内存大头是 GIF 帧队列与缩略图缓存（worker 解码/缩放后帧队列受 48MB 全局预算限制，隐藏即释放）；2026-10-25 旧版每 cell `QMovie`（整文件 QBuffer + 解码帧，实测单部 1.2–2.1MB）隐藏 105.7MB → 35.2MB；异步版本 70-GIF 重库隐藏后 private 152MB → `decay+1s` 23MB、播放器 `mCreated=63 == mDestroyed=63`
- 量化埋点（长期保留）：`ThumbnailCache::stats()`、`StickerCell::pixmapBytes()/isAnimationLoaded()`、`CategoryButton::pixmapBytes()`、`MainWindow::logMemoryState()`（`[mem]` Info 行，含 `mCreated/mDestroyed` 全局播放器原子计数 + `privMB/wsMB`，hide 后另有 `decay+1/5/15/60s` 采样）、`AnimationManager::activeAnimationCount()`（`stickercell.cpp` 沿用 `animationMoviesCreated()/Destroyed()` 计数名）
- 首屏 GIF 播放：`showEvent` → `updateCellVisibility()` → `setInViewport(true)`（要求 `isVisible()`）；隐藏/最小化/从未显示的窗口不启动动画（`MainWindow::isBackgrounded()` / `suspendView()`）
- `ImagePreviewDialog` 仍用 `QMovie + QBuffer + CacheNone`：QBuffer 以 movie 为 parent 保证 outlive；`delete m_movie` 断 parent 环；dialog `WA_DeleteOnClose` 释放 dialog+movie
- **StickerCell 自绘**：无子 `QLabel`/布局；`paintEvent` 绘制背景/高亮/当前 pixmap + 三枚角标；文件名、类型、大小角标按 DPR 预渲染到 `m_nameOverlay` / `m_tagOverlay` / `m_sizeOverlay`，动画帧只 blit 缓存贴图
- 动画开关：`animateThumbnails`（网格）/ `animatePreview`（预览）两个独立设置
- ImagePreviewDialog 双栏布局：顶部信息栏（文件名/格式/尺寸/大小/日期/类目）、中部图片+左右hover箭头
- 关闭规则：ESC + 右键；左键无效果（子控件自行处理）；Enter/Space 不再关闭；关闭时清除高亮；**中键贴纸**与**主窗口 `hide()`**（双击复制、托盘 Hide、退出等）也会关 —— 分别由 `onStickerMiddleClicked` 与 `MainWindow::hideEvent` 调 `closePreview()`
- 预览窗口标题 = 应用名 `Stickers Manager`（未 setWindowTitle 时 Qt 取应用显示名）
- 左右导航箭头默认隐藏，鼠标进入图片区左右10%区域时显示对应按钮（QApplication 级 eventFilter）
- **`setCurrentFile(siblings, filePath)`**（2026-10-26 新增）：预览开着时被网格左键调用 → 同类目命中 `m_siblings` 索引走 `showAt`；跨类目/不在列表则以该文件重建 `m_siblings`（兜底单元素）；`filePath == m_filePath` 时直接 return 避免重载
- GIF 播放状态由 animatePreview 设置控制，无手动切换按钮
- 预览切换上下张时高亮跟随由 HighlightManager 统一管理（currentFileChanged 信号）

## 变更记录索引

- 2026-12-20：GIF 动画改为 `AnimationManager` worker 线程异步解码/缩放 + GUI 16ms 帧泵（48MB 帧预算背压、单帧 GIF 停止、取消清队列）；`StickerCell` 迁移到自绘单 widget + DPR 预渲染角标；隐藏/最小化/从未显示窗口零动画（异步版 `mCreated == mDestroyed`）
- 2026-10-25（三）：修复 `~StickerCell()` 只 `stop()` 不 `delete` 的 QMovie 环泄漏（析构改走 `unloadAnimation()`）；新增 `mCreated/mDestroyed` 计数 + `privMB/wsMB` + decay 采样埋点（见 changelog）
- 2026-10-25（二）：GIF 首屏播放复核实证（非 bug）+ `check_version.ps1` 版本一致性校验（见 changelog）
- 2026-10-25：内存量化（stats/pixmapBytes 埋点）+ 隐藏时清缓存/卸 GIF 的释放策略
- 2025-01-14：docs/.ai Init（首次记录）
