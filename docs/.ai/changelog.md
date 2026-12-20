# 更新日志

本文件记录 StickersManager 的所有重要变更。**新条目加在顶部**。

---

## [2026-12-20]

### 性能：异步 GIF 动画 + 自绘 StickerCell + 后台/最小化零动画（v2.12.0）

- **异步动画**：新增 `src/core/animationmanager.h/.cpp`（单例，挂在 `QCoreApplication` 下）
  - 专用 `QThreadPool`（`qBound(2, QThread::idealThreadCount()/2, 4)` worker）执行 `AnimationDecodeTask`：`QImageReader` 批量顺序解码（每批最多 4 帧），在 worker 线程按目标尺寸缩放（`KeepAspectRatio` + `SmoothTransformation`）并转换为 `Format_ARGB32_Premultiplied`
  - GUI 线程只有共享 16ms `CoarseTimer` 泵（有未完成播放器或待交付帧时才运行）：每个播放器每拍至多交付一帧、落后跳帧；按 48MB 全局帧预算计算高/低水位（`perPlayer / bytesPerFrame`，highWater 钳制 2..12，lowWater = highWater/2），队列 ≤ lowWater 才派发新解码任务
  - `delayMs` 钳制 20..1000（0/未知 → 100）；多帧 GIF 循环续读；仅一帧可解码的 `.gif` 在首帧后置 `finished`（不再无限解码循环）；`reader` 在完成/取消时释放
  - `startAnimation(filePath, targetSize, onFrame)` 返回播放器 id；`stopAnimation(id)` 置 `cancelled` 并清空帧队列，worker 在解码/入队点检查 `cancelled`，完成仅在未取消时唤醒泵；`activeAnimationCount()` 供测试/诊断
- **StickerCell 自绘**：不再使用子 `QLabel`、布局或 `QMovie`，改为单个 `WA_OpaquePaintEvent` widget 在 `paintEvent` 绘制背景/高亮/当前 pixmap/三个角标；文件名、类型、大小角标按 DPR 各自预渲染到 `m_nameOverlay` / `m_tagOverlay` / `m_sizeOverlay` 缓存 pixmap，动画帧只 blit 缓存贴图
  - `setInViewport()` 滚入时 `loadAnimation()`（`AnimationManager::startAnimation`），滚出时 `unloadAnimation()`（`stopAnimation`）；`setAnimateEnabled(false)` 同样卸载；析构必须走 `unloadAnimation()`，回调用 `QPointer` 防悬空
- **后台/最小化零动画**：`MainWindow::isBackgrounded()`（不可见或最小化）守卫 `updateVisibleCells()` / `updateCellVisibility()`；从未显示过的后台窗口不创建 cell / 不加载缩略图 / 不启动 GIF；`changeEvent(WindowStateChange)` 最小化时 `suspendView()`；`hideEvent` 对全部 cell `setInViewport(false)` + `ThumbnailCache::clear()`（保留 `m_currentPixmap` 零闪烁）；`showEvent` 恢复；隐藏后播放器计数 `mCreated == mDestroyed`
- **`ImagePreviewDialog`**：保留 `QMovie + QBuffer` 路径（buffer 仍为 movie parent；`delete m_movie` 断环 + `WA_DeleteOnClose`）
- **测试**：新增 `asyncAnimationDeliversFramesOnGuiThreadAndStops`、`asyncAnimationStopBeforeFirstFrameCancelsTask`、`singleFrameGifStopsAfterFirstFrame`、`allVisibleGifCellsAnimateAndHideReleasesAll`、`minimizeSuspendsAnimationsAndRestoreResumes`；`sm_add_test()` 为 GUI 测试部署 Qt `imageformats` 插件（`qgif.dll` 等）；`ctest --output-on-failure` **9/9 通过**
- **文档与版本**：`AGENTS.md` 架构章节更新；`docs/.ai`（index、changelog、modules/core-image、modules/ui-mainwindow、core/architecture、best-practices/development）；`CHANGELOG.md` 顶部新增 `v2.11.1 → v2.12.0 (2026.12.20)`，`src/appinfo.h` 与 `pkg.iss` 同步为 `2.12.0`
- **实测（Release，70-GIF 重库）**：滚动 10s CPU ~35s、GUI ping 平均 7.2ms、隐藏 5s CPU 0ms、播放器 63 创建 / 63 销毁、private memory 隐藏后 152MB → `decay+1s` 23MB；自绘后 102-GIF 库 10s CPU 16.8s、平均 ping 2.3ms

## [2026-12-08]

### 功能：界面主题切换 + 贴纸列表排序 + 复制后保持窗口打开

- **主题（A）**：不引入第三方主题依赖，只列 Qt 原生样式
  - 新增 `src/core/thememanager.h/.cpp`：`availableThemes()` 运行时枚举 `QStyleFactory::keys()`（Fusion 第一、已知 Windows 样式随后、其余按字母序，大小写不敏感去重；本机可多出 FluentUI3 等插件，CI/发布环境只有 Qt 自带样式）；`normalizeThemeKey()` 未知/空 → `Fusion`；`apply()` 同 key no-op，创建失败回退 Fusion 并 `qWarning`
  - `settings.json` 新增 `theme`（默认 `"Fusion"`，`defaultSettings()` 单源）；未知/不可用 key **只告警不回写**
  - 应用点：`main.cpp` 在重复实例提示前（锁提示也套用主题）+ `AppController::applyTheme()` 于构造、首启模态后、`fullReload`、`applyChanges` → Save & Reload 无需重启
  - Base 页新增 **Appearance** 分组（Language 之后）：`themeCombo` 动态生成，样式名属于产品名不翻译，tooltip 提示 Save & Reload 生效
- **排序（B）**：全局偏好，两个控件
  - 现有搜索行改为工具栏：`[搜索框 stretch=1][sortKeyCombo][sortOrderButton]`，搜索框占满剩余宽度、排序控件固定最右；单箭头按钮切换升降（Up = 升序）
  - 新增 `src/core/stickersort.h/.cpp`：`name`（QCollator 数字感知 + 大小写不敏感）/ `date`（`lastModified()`）/ `size`（`size()`），平局按名称升序、缺失文件记 0；预览左右切换复用同一顺序
  - `settings.json` 新增 `sortKey`（默认 `name`）/ `sortOrder`（默认 `asc`）；`ConfigManager::setSortKey/setSortOrder` 仅在值变化时发 `sortPreferenceChanged`，所有窗口同步控件并重排；**工具栏点击立即 `saveSettings()`**，是"配置无自动保存"的显式例外（README/AGENTS 已注明）
  - **Recent 伪类目不排序**：按使用时间显示且两个排序控件禁用，离开 Recent/发起搜索后恢复；隐藏窗口收到排序变更只置 `m_sortDirty`，`showEvent` 再补重排；`displayStickers(stickers, applySort=true)` 让 Recent 调用点显式跳过排序
- **复制后保持窗口打开（C）**
  - `config.json` 新增 `default.window.keepOpenAfterCopy`（默认 `false` = 原行为：复制后隐藏）；`ConfigManager::getEffectiveKeepOpenAfterCopy()` 走标准三段覆盖链
  - General → Window 新增复选框（`keepOpenAfterCopyCheck`）；Libraries 覆盖组新增同名 General/On/Off 下拉（`keepOpenAfterCopyOverride`）
  - `MainWindow::onStickerDoubleClicked` 仅在 `!m_eff.keepOpenAfterCopy` 时 `hide()`；首次创建 Recent 时走 `populateCategories(false)`，不切换当前类目/搜索，便于连续复制
- **i18n**：`lupdate` 新增 11 条并全部翻译（Appearance / Theme / Keep Window Open After Copy / Name / Date / Size / Ascending / Descending / Sort key / Recent 排序说明 / 主题 tooltip），`zh_CN.ts` **179 finished / 0 unfinished**；工具提示随 `LanguageChange` 由 `syncSortControls()` 刷新
- **测试**：
  - 新增 `tests/unit/tst_sort.cpp`（字符串解析回退、自然数字序、名称/日期/大小升降、平局规则、缺失文件）并注册到 `tests/unit/CMakeLists.txt`
  - `tst_config`：theme/sort 默认值与 roundtrip、`sortPreferenceChanged` 只在变化时触发、`keepOpenAfterCopy` 默认 false + 库级覆盖
  - UI：主题下拉默认 Fusion + 动态枚举 + 落盘；keep-open 全局/库级落盘；保持打开时双击不隐藏且首次 Recent 不打断视图；排序重排 + 箭头 + 立即落盘 + 多窗口同步；Recent 禁用排序控件
  - `tests/README.md` 覆盖表/手工清单同步；`ctest --output-on-failure` **9/9 通过**
- **文档**：`AGENTS.md`（settings/config 键、Theme 章节、排序工具栏、测试数量、目录）、`docs/.ai`（index、changelog、core-config、ui-mainwindow、ui-settings、config/config-json、config/settings-json）、`README.md` / `docs/README.zh.md` 功能与配置清单同步

### 修复：设置页信息弹窗被置顶窗口遮挡

- `makeInfoButton`（`src/ui/settingswidgets.h`）不再用 `QMessageBox::information(nullptr, ...)`，改为以按钮所在顶层窗口为 parent（`parent->window()`）；设置对话框启用 **Always on Top** 时弹窗成为 owned window，显示在对话框之上且可交互，不再出现"应用假死"
- 其他设置页的 `QMessageBox` 调用本来就传 `this`，不受影响；这次修复只改共享 helper

## [2026-12-05]

### 测试：Qt Test + CTest 测试层（TODO ④）

- **替换 PowerShell E2E**：删除 `tests/test_structure_hint.ps1` / `test_addlib.ps1` / `test_reload_path.ps1` / `test_preview.ps1` 及 `seed.ps1` / `make_fixtures.ps1` / `tests/fixtures/`；测试层改为 **Qt Test + CTest**，不再引入任何 PowerShell/Pester/UIA 脚本（用户要求）
- **CMake**：
  - `cmake_minimum_required` 3.16 → **3.21**（`$<TARGET_RUNTIME_DLLS>`）
  - 新增 `SM_TESTS`（不传时 Debug = ON / Release = OFF，`message(STATUS)` 打印）；ON 时 `find_package(Qt6 COMPONENTS Test REQUIRED)` + `enable_testing()` + `add_subdirectory(tests)`
  - CI：Configure 加 `-DSM_TESTS=ON`，Build 后新增 `ctest --test-dir build --output-on-failure` 门禁（非零 → 后续 Assemble/7z/ISCC/tag 全不执行）；Assemble `$keep` 加 `tests` / `tests_tmp` / `Testing`，测试产物不进 7z/安装包
- **测试基建（`tests/`）**：
  - `sm_add_test()`：统一产物目录 `build/tests/`、`$<TARGET_RUNTIME_DLLS>` + MinGW 运行库（`libgcc_s_seh-1` / `libstdc++-6` / `libwinpthread-1`）+ `platforms/qoffscreen.dll` 部署、每测试独立 scratch `build/tests_tmp/<name>/`（`SM_TEST_SCRATCH_DIR`）、GUI 测试 `QT_QPA_PLATFORM=offscreen`
  - `tests/run_test.cmake`：Windows 下 QtTest 默认日志走控制台句柄，被 CTest 重定向后为空；改为 `-o <scratch>/<test>.log,txt` 落盘，成功静默、失败回显完整断言日志
  - `tst_ui` 一个 exe 编译全部 core+ui（排除 `main.cpp` / `appcontroller.cpp`），`main()` 依次跑 `TestSettingsPage`、`TestMainWindow`；`SM_TEST_CLASS` 让 CTest 按类拆分条目（日志分文件、失败可定位）
  - `tests/testdir.h` 的 `makeScratchDir()` 把 `QTemporaryDir` 根指向 `SM_TEST_SCRATCH_DIR`（`build/tests_tmp/<test>/`）：fixture / 配置全在项目内，不写系统 `%TEMP%`，测试结束自动删除
- **单元测试（6 个，各自只编译需要的生产源码）**：
  - `tst_config`：`hardDefaults` 默认值、`mergeDefaults` 缺键/类型损坏回填且不写盘、legacy id 补号 + 按 id 排序、`addLibrary`（maxId+1 / canonical 查重 / 同 id 原地替换 / 撞库拒绝 / 死路径追加）、`getEffectiveXxx` 三段链与显式 0、settings.json roundtrip 与清键
  - `tst_librarystructure`：MissingFolder / NoCategories / NoImages / Ok 四态、preview/非图片/深层图片排除、路径 trim
  - `tst_recentusage`：md5 文件名、置顶去重、显示截断 vs 落盘上限 100、load 排序/剔除已删文件、坏 JSON 容错、clear、空库路径
  - `tst_fsutil`：`forEachStickerFile` 非递归 + preview 排除 + 根目录文件不算类目、`formatBytes` 边界、`isPreviewFile`
  - `tst_util`：`compareVersions` 数字比较（2.10 > 2.9）/v 前缀/尾零/垃圾输入、`ShortcutCompare`、键码与修饰键映射
  - `tst_imageformat`：扩展名大小写、16 项支持列表无重复、GIF 判定、坏/缺失文件、PNG 解码与缩放兜底
- **UI 测试**：
  - `TestSettingsPage`：结构黄字三态 + 路径修复后消失、Add/Browse/Delete、Save 落盘 / Cancel 不落盘、重复路径拦截保存
  - `TestMainWindow`：类目加载与 Recent 初始隐藏、类目/贴纸搜索过滤、双击复制写 recent 并隐藏窗口、右键预览 + 左键切图 + 隐藏关预览、死路径选目录原地替换并落盘、重启不再弹框、选已有库被拒时配置不变
- **生产代码 seams（向后兼容）**：
  - `src/ui/filedialoghelper.{h,cpp}`：`setDirectoryPicker()` 注入目录选择，三个 `QFileDialog::getExistingDirectory` 调用点（Add / Browse / 死路径回退）收口
  - 控件 `objectName`：`addLibraryButton` / `browseLibraryButton` / `deleteLibraryButton` / `libraryPathEdit` / `structureHint` / `stickerSearchInput` / `categorySearchInput` / `saveButton` / `cancelButton`
  - `ConfigManager(const QString &configDir, QObject*)` 重载 + `RecentUsageStore::load(libraryPath, configDir)` 默认参数；`MainWindow` 的 recent 文件改从 `ConfigManager` 配置目录推导
  - `checkLibraryStructure` / `StructureCheck` / `StructureStatus` 拆到 `src/core/librarystructure.{h,cpp}`（`structureMessage` 留在 `librarysettingspage.cpp`，保留 `LibrarySettingsPage` 翻译上下文）；状态改为枚举 + 控件 `structureStatus` property
- **测试暴露并修复**：`ConfigManager::addLibrary()` 注释写「大小写归一」，实现却用 `canonicalPath()` 区分大小写；改为 `QString::compare(..., Qt::CaseInsensitive)`，与设置页 `collectToConfig()` 的 `toLower()` 查重一致
- **验证**：`ctest --output-on-failure` 8/8 通过（6 单元 + 2 UI 类）；Debug 全量构建通过；`-DSM_TESTS=OFF` 配置/构建不受影响
- **文档**：`tests/README.md` 重写（运行方式 + 覆盖表 + 手工验收清单）；`AGENTS.md` 更新 Build/Tests/目录；新增 `docs/.ai/best-practices/testing.md`；`docs/.ai/index.md` / `changelog.md` / `core-i18n.md` / `ui-settings.md` / `development.md` / `project-overview.md` 清除 PowerShell/E2E 表述；根 `TODO` 的 ④ 标记完成；根 `CHANGELOG.md` 的 v2.11.0 条目补全；`README.md` 保持英文主文档并新增 `docs/README.zh.md` 中文入口（CI 把它打包到 `release/docs/`）

## [2026-12-05]

### 功能：多语言支持（英文 / 简体中文，运行时切换）

- **需求与拍板**：默认跟随系统、用户设置优先、设置项放 Base、显示支持语言、目前仅英文/中文、英文兜底；源文件在根目录 `languages/`，构建输出 `<build>/language/`；切换在 Save & Reload 时生效（不随下拉立即变）；不引入 `QFileSystemWatcher`；产品名/配置键/热键串/日志/文件名/大小单位/内部 `Recent` 键不翻译
- **LanguageManager**（`src/core/languagemanager.h/.cpp`，单例）：
  - 解析：`""` → `QLocale::system().uiLanguages()`（任一 `zh*` → `zh_CN`，否则 `en`）；`"en"` / `"zh_CN"` 显式；未知值 → 英文
  - 加载：应用翻译器从 `<exe>/language`；Qt 翻译器先 `<exe>/translations` 再 `QLibraryInfo::TranslationsPath`，同时接受 `qtbase_<code>.qm`（Qt 安装包）与 `qt_<code>.qm`（windeployqt 部署的伞名，本次修复点）
  - 兜底：应用 `.qm` 缺失/无效 → 英文 + 警告日志
  - 热重载：`apply()` 仅在解析语言或 `.qm` mtime+size 戳变化时重装；`removeTranslator()` 后手动向顶层控件派发 `QEvent::LanguageChange`（Qt 不保证自动派发）；无文件监听
- **调用点**：`main.cpp` 在重复实例提示前应用（提示本身本地化）；`AppController` 构造、首启模态后、`fullReload`、`applyChanges`；托盘在 `languageChanged` 后 `retranslate()`
- **UI 接入**：新增 `src/utils/i18n.h`（`bindText/bindTitle/bindToolTip/bindPlaceholder/bindWindowTitle/bindTabText/makeBoundLabel`，回调立即执行 + LanguageChange 重跑，binding parent 到控件）；四个设置页、主窗口、类目/贴纸格、预览、热键录制、更新检查、启动锁提示全部接入；状态型文案用 `changeEvent`（MainWindow 的 Recent 显示名、ImagePreviewDialog 的 First/Last/加载态、HotkeyCaptureButton 录制态）；`CategoryButton` 内部分类键与显示名分离；`BoolCombo` 显示文本重译但 item data 固定 `general`/`on`/`off`
- **配置与 UI**：`settings.json` 新增 `language`（默认 `""`，Base 页选“系统默认”时清除键）；Base 页首组语言下拉（系统默认 / English / 简体中文，语言名不翻译），Save & Reload 后生效
- **构建**：`CMakeLists.txt` 引入 `LinguistTools`，新增 `translations` ALL 目标（`Qt6::lrelease` 把 `languages/zh_CN.ts` 编译到 `${CMAKE_BINARY_DIR}/language/zh_CN.qm`），exe 依赖该目标；`windeployqt --translations zh_CN` 部署 Qt 标准对话框翻译；翻译编辑是普通构建输入，无需重跑 cmake
- **翻译目录**：`languages/zh_CN.ts` 168 条全部完成（lupdate 生成；lrelease 168 finished / 0 unfinished）；英文为源语言，无 `en.qm`
- **测试与验收**：
  - `tests/seed.ps1` 固定 `language=en`，保证中文 Windows 上四个 E2E 的英文文案断言稳定；`tests/README.md` 同步
  - 手工 i18n 运行时验证 49/49：zh_CN 四设置页 / Recent 最近使用与右键菜单 / Qt 文件框与消息框（确定）；zh→en→zh 热切换；系统默认（en-US → 英文，保存后键被移除）；未知 `fr` → 英文；删除 `zh_CN.qm` → 英文 + 日志警告
  - 回归：`test_structure_hint` 31/31、`test_addlib` 29/29、`test_reload_path` 19/19、`test_preview` 14/14
- **文档**：`AGENTS.md` 新增 Internationalization 章节并同步构建/配置/目录/测试说明；TODO 首项标记完成；`docs/.ai` 同步（index、core-i18n、core-config、settings-json、ui-settings、ui-mainwindow、ui-tray、architecture、project-overview、development、quick-start、deployment）

## [2026-10-26]

### 功能：库结构不受支持 → 设置页卡片黄字提示（TODO #2）

- **判定口径（用户拍板，TODO 末行）**：`0 个直接子目录` 或 `直接子目录里没有支持格式图片`（图片埋在更深层同样命中——扫描只解析到直接子目录）；路径为空/不存在单独一档
- **实现（`librarysettingspage.h/.cpp`）**：
  - `struct StructureCheck { QString path; QString message; }` + 每卡 `LibraryEditWidgets` 加 `structHint`（QLabel）/`structWatcher`（`QFutureWatcher<StructureCheck>`）
  - `checkLibraryStructure(libPath)` 静态函数（QtConcurrent 异步跑，照 stats 模式不堵 UI）：类目枚举与 `StickerLibrary::scanLibrary` **完全一致**（`QDir::Dirs|NoDotAndDotDot`、跳 `.preview*`、`ImageLoader::isFormatSupported` 判图）
  - 三条全 ASCII 文案：`Folder not found` / `No category folders found - stickers must be in subfolders (only direct subfolders are scanned)` / `No images in the category folders - only direct subfolders are scanned, deeper folders are not read`
  - 黄字 QLabel（`#c47f00`、wordWrap、初始隐藏）插在每卡 path 行下方；`finished` 回调**比对 `result.path == pathEdit->text()`** 防过期结果
  - 三个触发点：建卡（`rebuildList`，覆盖开对话框/+Add/Save）/ `editingFinished`（**不用 textChanged**，避免逐键输入闪 `Folder not found`）/ `browseLibrary` 换目录
  - **坑**：`m_libs[i] = w` 之后局部 `w` 不再回写 → 新字段必须直接写 `m_libs[i].structHint/structWatcher`
- **验收（`tests/test_structure_hint.ps1`，31/31）**：A 基线两库无黄字 → B 清空路径→`Folder not found`、填回消失 → C 填不存在目录同上 → D 加 0 子目录库→M2 → E 加"图片只在深层"库→M3 → F Browse 好目录黄字消失/坏目录重现（并断言另一卡的 M2 不受影响）→ G Cancel 后 config.json 未动。回归 `test_addlib` 29/29、`test_reload_path` 19/19、`test_preview` 14/14
- **测试基建（四个脚本全部去本机私有路径，全新 clone 可跑）**：
- **测试素材不入库、一切在项目内（用户要求：测试/构建不使用任何私有仓库目录）**：`tests/fixtures/` 已 gitignore，**唯一生成入口是独立脚本 `tests/make_fixtures.ps1`**（System.Drawing 现场造 60 张 300x300 纯色 PNG + 结构变体，约 1s；可单独 `-File tests\make_fixtures.ps1` 运行，也被 `seed.ps1` dot-source 在每次测试前自动调用，幂等、缺啥补啥）：`lib_a`/`lib_b`（种子两库，各 1 类目 `general/` 30 张贴纸）、`lib_ok`（正常结构）、`lib_deep`（`general/sub/nested.png` → M3）、`lib_empty`（0 子目录 → M2）、`lib_nope` **故意不存在**（失效路径，生成时若存在则删掉）；死路径/stderr 等临时文件也从 `%TEMP%` 收进 **`build/tests_tmp/`**（随 `build/` gitignore），配置本就在 `build/.stickersmanager/` —— 四个 ps1 与 CMake 均已 grep 确认零 `D:/Users`、零 `Pictures`、零 `%TEMP%`
  - 新增 `tests/seed.ps1`（dot-source 共享）：备份 config/settings（不存在则记录）→ 写种子配置（lib_a id0 热键 `Ctrl+Shift+E`、lib_b id2 热键 `Shift+Ctrl+D`、`logLevel=Debug`、`checkForUpdatesOnStartup=false`、`openSettingsHotkey=Ctrl+I`）→ 清 fixture 键名的 `recent_<md5>.json`（否则启动进 Recent 类目、格子坐标全错）→ teardown `Restore-SmConfig` 还原或删除
  - 四脚本 `$emo/$ddemo`（`D:/Users/user/Pictures/...`）→ fixture 路径；`test_preview` 的 `exit 1` 早期退出改 `throw`（否则 finally 不还原配置）+ `try/finally` 包裹
  - **坑**：① powershell.exe 5.1 对**无 BOM 的 .ps1 按 ANSI(GBK) 解码** → 中文注释被误读成散引号、解析崩溃 → 所有 `tests/*.ps1` 一律带 **UTF-8 BOM**（每次 edit 后重跑转换）；② `AutomationElement.FromPoint` 偶发 "Access is denied" → try/catch 包住（`ClickXY` 的 pid 校验仍兜底）；③ 函数内裸字符串 print 会混进返回值数组、把 `if (-not (ClickEl ...))` 恒真 → 诊断输出一律 `Write-Host`；④ 设置对话框（QScrollArea）4 卡时高过屏幕（第 4 卡 Browse y=1037 > 屏 864）→ `Scroll-IntoView` 判据 = 窗口矩 ∩ 屏幕工作区 ∩ **`FromPoint` 命中同名元素**（Qt 矩形会伸出视口裁剪线，只按矩形判会点空）

### 修复：添加仓库时索引到已有仓库路径（TODO #3，三层修法）

- **根因**：`LibrarySettingsPage::addLibrary()` 用 `LibraryConfig(path, hk, true)` 建新库 → `id = -1` → `setLibraries()` 按 id 排序把新条目写到数组**首位** → 下次 `getLibraries()` 的 legacy 迁移给它赋 `id=0`（与已有库撞）→ `rebuildList():336` 的按位兜底 `libCfg = libs[i]` 取到旧库 → **新卡片显示成已有库路径** → 保存后两条 path 相同 → 两个窗口索引同一文件夹
- **修法（三层）**：
  1. `ConfigManager::addLibrary()` 改返回 `bool`：canonical path 查重（重复返回 false）+ `id < 0` 时补 id。id 取 **`maxId+1` 而非原方案的 `libs.size()`** —— `removeLibrary()` 不重编号，存量配置可能有 id 空洞（本机测试配置就是 0、2），`size()`=2 会撞已有 id，`std::sort` 非稳定下新条目仍可能不在数组末位，按位兜底照样取错
  2. `collectToConfig()` 存盘前加**重复路径校验**（canonical/cleanPath 归一 + toLower，照 829 行重复热键的写法）→ 拦掉 Browse 把卡片改成已有路径这条旁路；失败时 `onSave` 早退不落盘
  3. 重复时弹 `QMessageBox::information("Library Already Exists")`（原先静默 return「什么都没发生」）—— 设置页 `addLibrary()` 与 `MainWindow::loadLibrary()` 两个调用方都改接 bool，后者重复时回退 `m_libConfig.path` 并 warning
- **验收（powershell + UIA 自动化，29/29，脚本 `tests/test_addlib.ps1`）**：文件对话框用 `ValuePattern.SetValue` 直填完整路径绕开中文 IME（Qt 源码确认链路：lineEdit `returnPressed` → `accept()` → `typedFiles()` 原样取文本，且 `autoCompleteFileName` 会把输入的目录选进列表）；所有点击先 `WindowFromPoint` 校验 pid、`AutomationElement.FromPoint` 校验命中控件，防误点。断言：A 新增库后 3 张卡路径各自正确（bug 症状未复现）、落盘 `ids=[0,2,3]` 升序、新库在数组末位、路径唯一；B 再选同一路径弹 "Library Already Exists"、不加卡不落盘；C 把卡片改成已有路径 Save 弹 "Duplicate Library Path"、保存被拦。回归 `test_preview.ps1` **14/14**
- **相邻问题一并修复：失效路径是 append 而非 update**（用户拍板"修"）：`MainWindow::loadLibrary()` 选了新文件夹后，旧死路径条目残留在 config（还与新条目撞 id）→ 下次启动再弹一次选目录框。修法：`addLibrary()` 检测 **同 id 条目已存在** → 原地更新该条目的 path（查重排除自身，自己的旧路径就是那条失效路径）；否则走补 id + canonical 查重的追加分支。配套：`createWindows()` 的窗口键与标题改取 `window->getLibraryConfig().path`（实际路径，loadLibrary 可能在构造期间替换过路径），含同文件夹重复条目（仅旧版遗留配置）时 deleteLater 先建者保留
  - **专项验收（`tests/test_reload_path.ps1`，19/19）**：P1 死路径启动弹框→选回原文件夹 → config 仍 2 条 ids[0,2]、死路径被原地替换、Ctrl+Shift+E 开出 `Stickers Manager - emo`；P2 重启不再弹框、窗口正常；P3 再改死→选已有库 ddemo → 弹 `Library Already Exists`、config 未动。回归 `test_addlib.ps1` **29/29**、`test_preview.ps1` **14/14**

### 中键打开资源管理器并选中文件（TODO #1，受 SuzuEmojy v1.13.2 启发）+ 预览残留修复

- **功能**：`StickerCell` 新增信号 `middleClicked(filePath)`（`mousePressEvent` 改三分支：右键 / 中键 / 其余），动作在 `MainWindow::onStickerMiddleClicked`：`closePreview()` → `m_highlightManager.setHighlightedPath(...)`（沿用 `highlightOnClick` 语义，**先关预览 → 再高亮 → 最后执行**，用户明确要求"先高亮再执行动作"）→ `QProcess::startDetached("explorer.exe", {"/select,", QDir::toNativeSeparators(...)})`（Qt6 两参数重载，含空格路径安全；文件不存在 → `qWarning [MiddleClick]` + 托盘警告）
- **双击复制限左键**：`mouseDoubleClickEvent` 原本除右键外都复制 → 中键双击会"复制 + 连开两次资源管理器"，改为 `button() != Qt::LeftButton` 直接 return
- **预览残留 bug（用户发现）**：`ImagePreviewDialog` 是**独立 top-level 窗口**，双击复制时 `onStickerDoubleClicked` 只 `hide()` 主窗口，预览不随父窗口隐藏 → 双击后预览一直挂着
  - **最终设计（用户三轮拍板）**：挂在两处 —— `MainWindow::hideEvent` 开头 `closePreview()`（**随仓库窗口隐藏而隐藏，隐即关闭、再次显示不恢复**）+ **中键开头 `closePreview()`**（用户先定"中键不管"、后改口"中键也关"）；三处调用 = 右键 toggle / hideEvent / 中键
  - **顺序红线**：`closePreview()` → `finished` → `onPreviewClosed()` 会 `clearHighlight()`，所以中键里它必须排在 `setHighlightedPath` **之前**，否则高亮刚设就被清掉（验收日志 `setHighlightedPath: "<path>" old: ""` 正是该顺序的实证）
  - `closePreview()` 为幂等助手（`accept()` → 置空 `m_previewDlg` + 防御性再置空）
- **预览跟随点击（用户追加需求"点 cell → 预览切图"）**：此前左键只高亮、预览停在原图。新增 `ImagePreviewDialog::setCurrentFile(siblings, filePath)`（同类目命中 `m_siblings` 索引 → `showAt`；跨类目以该文件所在类目重建列表，兜底单元素；路径相同直接 return 不重载），由 `MainWindow::onStickerClicked` 在 `m_previewDlg` 非空时调用；抽出私有助手 `categorySiblings(filePath)`，与右键开预览共用同一段取 siblings 的逻辑
- **验收（pwsh 自动化 harness，14/14 通过，无残留进程/窗口）**：右键开预览 → **左键点另一个 cell → 预览切图**（`onPreviewFileChanged` 0→1，且其路径 == 点击 cell 的 `setHighlightedPath` 路径）且预览保持打开 → 中键（选在预览矩形外的 cell）→ **预览关闭** + 新增 explorer 窗口 + `setHighlightedPath` 非空路径 + 无 `[MiddleClick]` 告警 → 右键重新开预览 → 双击同 cell → **预览关闭（hideEvent 路径）** + 主窗口隐藏 + `Successfully copied file to clipboard`；热键恢复主窗口 → 左键不开 explorer、不开预览
- **harness 坑（复用注意）**：
  - `mouse_event` 中键标志是 **MIDDLEDOWN=0x0020 / MIDDLEUP=0x0040**（0x0010 是 RIGHTUP、0x0002/0x0004 才是左键）—— 记错就完全点不出事件，表现为"三项交互全失败但左键高亮正常"
  - 预览对话框**没有显式标题** → Windows 上标题取应用名 `Stickers Manager`（不是空串）；另有 1 个 0×0 尺寸的 Qt 助手窗口常驻，枚举时须按"尺寸 ≥50 且居中"过滤，否则误判
  - 预览居中覆盖主窗口大半，测"预览开着时点 cell"必须选**预览矩外**的 cell，否则点击落在预览上
  - 日志时间戳格式含 12/24 小时歧义 → 断言改用**匹配行计数前后差**，不用时间戳字符串比较

## [2026-10-25]

### 修复：切类目/滚动剪枝泄漏 QMovie（隐藏后 private bytes 不回落 784MB 根因）

- **现象**：窗口隐藏后 `hidden-released` 已执行（`movies=0`/`cache=0`），private bytes 仍钉死在 784.59MB 不回落
- **根因（H2 真泄漏，静态锁定 + 计数器实证）**：`StickerCell::~StickerCell()`（stickercell.cpp:71）只 `m_movie->stop()` 不 `delete`；而 `m_movie` 与 QBuffer **互为 parent（环）且不挂在 cell 下**（`new QMovie(buffer)` + `buffer->setParent(m_movie)`）→ cell 带播放中动画被删即整环泄漏（QMovie + 整个 GIF 文件 QBuffer ~2MB + 解码器）。两条高频删除路径：`clearStickerCells()`（mainwindow.cpp:271，切类目整批删）与滚动剪枝 `delete cell`（mainwindow.cpp:365，`margin=1`）
- **量化埋点（Build 1，Info 级，长期保留）**：
  - QMovie 创建/销毁全局原子计数 `animationMoviesCreated()/animationMoviesDestroyed()`（stickercell.cpp，`loadAnimation` 创建 +1 / `unloadAnimation` 删除 +1），`[mem]` 行输出 `mCreated/mDestroyed` —— **差值 > 0 即泄漏**
  - `MainWindow::logMemoryState()` 新增 `privMB/wsMB`（`GetProcessMemoryInfo` → `PrivateUsage`，mainwindow.cpp `processMemoryUsage()`，链 `psapi` + 需先 `<windows.h>`）
  - `hideEvent` 释放后 `QTimer::singleShot` 追加 1/5/15/60s 四条 `[mem] decay+Xs` 行 → 判"缓慢回落" vs "钉死"
- **实验 A（Build 1 未修）**：bilibili 深滚 → 切 DeepSeek → 回切 → 隐藏：`mCreated=63 ≠ mDestroyed=51`（**leaked=12**），priv 隐藏后 72MB 平线
- **实验 C（Build 1 未修，5 轮切类目+深滚对照基线）**：priv **线性 +60MB/轮**（23.8 → 341.7MB），隐藏后 **315.7 → 315.6 完全平线**，`mCreated=270 / mDestroyed=174` → **leaked=96**；每泄漏环 ≈3.3MB，与用户 784MB 现象同构（更长会话即到该量级）
- **修复**：`~StickerCell()` 改为调用 `unloadAnimation()`（其 `delete m_movie` 连带析构 child QBuffer 断环，该路径 hideEvent 现网已验证安全）
- **验收（实验 C 同脚本 A/B 对照）**：5 轮浏览 priv **64.7MB 平台期不再线性涨**（修复前 341.7）；隐藏后 **34.0 → 33.9 回落至近基线**（修复前 315 平线）；**`mCreated=270 == mDestroyed=270`，leaked=0**
- 排除项：`unloadAnimation()` 同步 delete 正确、`frameChanged` 只写缩放后 pixmap、`hideEvent` 遍历的 `m_cellMap` 覆盖全部活 cell；H1（分配器滞留）不成立 —— 修复后同强度浏览 priv 稳定在 ~64MB 平台
- 自动化 harness 两个坑（复用时注意）：`mouse_event` 的 LDOWN/LUP **忽略 dx/dy**（须先 `SetCursorPos`）；PowerShell 中 `Cat` 是 `Get-Content` 别名（勿用作函数名）

### CMake 现代化 + 日志系统重构 + Qt 路径去硬编码（参照 Pelr）

- CMake 配置现代化
  - `cmake_minimum_required` 3.5 → 3.16；`CMAKE_BUILD_TYPE` 未设置默认 Debug；新增配置期 `message(STATUS)` 日志（构建类型 / 编译器 ID / CONSOLE / Qt 查找来源）
  - `CONSOLE` 由硬编码 `set(CONSOLE OFF)` 改为按构建类型推导（Release=OFF、其它=ON），`-DCONSOLE=ON/OFF` 可覆盖
  - 编译器识别补全：GNU → `-finput-charset=UTF-8 -fexec-charset=UTF-8`（修 MinGW 中文），MSVC → `/utf-8`
  - `QT_PATH` 去硬编码（默认空 + `if (QT_PATH)` 守卫，避免清掉 configureArgs 传入的 `CMAKE_PREFIX_PATH`）；优先级 `-DQT_PATH`（CI）> `.vscode/settings.json` > 系统查找；新建 `.vscode/settings.json`（gitignored，CMake Tools 的 `cmake.configureArgs` 注入 Qt 路径，`cmake.buildDirectory` 平铺 `build/`）
- 锁文件区分发行/测试版
  - Debug 构建经 `$<$<CONFIG:Debug>:SM_TEST_BUILD>` 注入宏 → `%TEMP%/<user>_Stickers Manager_debug.lock`；Release 锁名不变，两版可同时运行（`main.cpp:20-33`）
- 日志系统重构（Pelr logger 模式）
  - `log.hpp` 拆为声明 + `log.cpp` 实现：`extern g_logLevel/g_logMutex` 单例 + 带锁 `set/getLogLevel()`，消除头文件 `static` 每 TU 副本隐患
  - 控制台中文乱码根治：`writeToConsole()` 用 `WriteConsoleW` 直写 UTF-16 绕开控制台代码页，输出被重定向时回退 UTF-8 字节写 `stderr`
  - `messageHandler` 始终安装：控制台构建 控制台+文件 双写，非控制台仅文件（此前控制台构建根本不写日志文件）；删除 `DEBUG_MODE` 宏与 `LOG_TO_CONSOLE` 宏
  - 分级日志：`defaultLogLevel()` 按构建类型（CONSOLE=Debug、否则 Warning）；`settings.json` 新增 `logLevel` 键（空=未设置→构建默认）；Base 页新增 Logging 分组 Log Level 下拉（Debug/Info/Warning/Critical/Fatal，显示实际生效级别，选中值等于构建默认时清除键不落盘）；`main.cpp` 在启动及 3 处 `loadSettings()` 后 `applyLogLevel()`；新增中文启动日志行
  - 验证：字节级确认 `log.log` 为合法 UTF-8；`logLevel=Warning` 时 0 条 Debug / 2 条 Warning
- 全局设置热键 Ctrl+I（打开/切换设置对话框）
  - `settings.json` 新增 `openSettingsHotkey`（默认 `"Ctrl+I"`，录制模式字符串，`""` = 未绑定）与 `openSettingsHotkeyEnabled`（默认 `true`），单源 `defaultSettings()`
  - Base 页新增 Hotkey 分组：`Enable` 复选框 + `Open Settings` `HotkeyCaptureButton`（与库热键同一套录制/检测系统），`applyToConfig()` 落盘
  - `main.cpp` 接线：`applySettingsHotkey()` 刷新状态并联动 `syncHotkeyListener()`（启动条件改为「库热键 map 非空 **或** 设置热键启用」），在启动（`createWindows` 后）及 3 处 `loadSettings()` 后调用；`keyReleased` 中设置热键**优先命中**再走窗口 map（toggle 语义）；首次启动模态对话框期间 no-op（`activeModalWidget()`）；Base 页录制期间 `SettingsDialog::isHotkeyRecording()` 抑制全局触发
  - 冲突**双向标红**：Base 页 `setConflictChecker` 比对启用库热键，`LibrarySettingsPage::hotkeyInUse()` 比对设置热键，切页时 `SettingsDialog` 重跑 `refreshHotkeyConflict()` / `validateAllHotkeys()`
  - 验证：默认 Ctrl+I 开/关（监听日志 `2 hotkeys`）；改键 `Ctrl+Shift+F9` 生效；`enabled=false` 回落 `1 hotkeys` 且按键失效
- 内存优化：窗口隐藏即释放（先量化再动手）
  - **量化埋点**（Info 级，长期保留）：`ThumbnailCache::stats()`（条目 + 估算字节，key→bytes 台账按 `size()` 剪除淘汰键）、`StickerCell::pixmapBytes()/isAnimationLoaded()`、`CategoryButton::pixmapBytes()`、`MainWindow::logMemoryState()` —— hide/show 输出 `[mem]` 行
  - **量化结论**（双库 emo 1207 张 / ddemo 688 张，`animateThumbnails=true`，自动化测：显示 → 滚动 → 隐藏）：启动隐藏 20.0MB；静态类目显示 23.9MB、隐藏 23.6MB（几乎不回落）；**GIF 类目（bilibili 343/344 GIF，均值 2MB/部）显示 105.7~149.9MB、隐藏后 150.2MB 完全不回落** —— 大头是 GIF `QMovie`（`loadAnimation` 整文件读入 QBuffer + 解码帧），**不是**缩略图缓存（实测仅 0.9~4.9MB）
  - **释放策略（温和，按数据选定）**：`MainWindow::hideEvent` 对全部 cell `setInViewport(false)`（复用 scroll-out 路径卸 QMovie）+ `m_thumbnailCache->clear()`；**不**做激进的 `clearStickerCells()`（只多回收 0.85MB，却要付重建代价）；cell 保留 `m_currentPixmap` → 重开零闪烁
  - 恢复：`showEvent` 调 `updateCellVisibility()` 重置视口状态，动画按既有懒加载路径恢复；托盘"隐藏"逐窗口 `hide()` 同样覆盖
  - **验收数据**：GIF 类目显示 105.7MB → 隐藏 **35.2MB（−70.5MB，−67%）**；重开 +6s 恢复 104.7MB（动画回来），`[mem]` 显示 `cache=0`、`cellPixKB=850` 前后不变（无占位闪烁）
- GIF 首屏播放复核（原"附带发现"已证伪）
  - 曾怀疑首屏 cell 因 `m_inViewport` 默认 `true` 导致 GIF 要"滚出再滚回"才播放 —— **实测为误判**：点进 GIF 类目（bilibili）**全程不滚动** 12s，`[mem] hidden` 行 `movies=9`，即走 `setThumbnail()` 既有路径（`m_animateEnabled && isAnimated && m_inViewport` → `loadAnimation()`，stickercell.cpp:93）正常播放
  - 之前 `movies=0` 的原因是该首屏类目（`13-10-40_*`）**0 个 GIF**（全 webp/png），属混淆变量；`AGENTS.md` 的 "Known quirk" 已改为 "verified working" 更正段
  - 代码不改；`hideEvent` 顺带新增**释放前** `logMemoryState("hidden")`，与释放后 `hidden-released` 对照，`movies` 计数即 GIF 播放实证
- 版本号一致性校验（`scripts/check_version.ps1`，新）
  - CHANGELOG.md 顶部**仍为版本单源**（B 方案），脚本解析后比对 `src/appinfo.h` `version()`（剥 `v` 前缀）与 `pkg.iss` `#define MyAppVersion`（剥 `v`），任一不一致即 `throw`
  - 输出：stdout 仅 `version=X.Y.Z` / `tag=vX.Y.Z` 两行供 `$GITHUB_OUTPUT` 管道；状态行走 **stderr**（`[Console]::Error.WriteLine`，避免污染 CI 输出）—— 修掉初版 `Write-Host` 被管道捕获的 bug
  - 接入两处：`scripts/make_release_notes.ps1` 开头 `$null = & check_version.ps1`；`.github/workflows/release.yml` 原 "Parse version from CHANGELOG" 步骤替换为 `.\scripts\check_version.ps1 | Out-File $env:GITHUB_OUTPUT -Append`（step id 仍为 `version`，后续 7z/ISCC/tag/release 四步零改动）
  - 验证：正向三处一致（2.8.0）通过；反向 T1 改 appinfo→2.9.0、T2 改 pkg.iss→2.7.0、T3 经 make_release_notes 调用，均按预期 throw 且文件还原（hash 一致）；管道输出确认仅 2 行；release.yml YAML 语法 `yaml.safe_load` 通过
  - 局限：CI 端无法本地跑 GitHub Actions，CI 步骤只是调用本地已验证的同一脚本
- **#3 精简 main.cpp：逻辑外移 → `AppController`**（TODO#3，阶段 1 机械搬移 + 阶段 2 接口整理）
  - 新建 `src/ui/appcontroller.h/.cpp`（QObject）：main() 的全部 lambda/闭包收编为成员 —— `createWindows`/`removeStaleWindows`/`rebuildHotkeyMapping`/`onGlobalKeyReleased`（原 keyReleased 连接）/`syncHotkeyListener`/`applySettingsHotkey`/`fullReload`/`applyChanges`/`showSettings`/`toggleSettings`/`setupTray`/`onShowMenuTriggered`/`onTrayActivated`；状态收编为成员 `m_config`(引用)/`m_windows`/`m_hotkeyToWindow`/`m_settingsDlg`/`m_listener`/`m_settingsHotkey*`
  - `main.cpp` 378 → **43 行**：initLogFile → messageHandler → QApplication → 锁 → Fusion → ConfigManager → `AppController controller(config)` → `startup()` → `exec()`
  - 顺带消除：`std::function toggleSettings` 前置声明技巧（类内成员互相可见，不再需要）、死代码 `firstWindow`（只写不读，grep 验证后删除）
  - `checkupdate.hpp` 补自包含 include（`appinfo.h` + `tray.h` —— 原来靠 main.cpp 先包含才编译过）
  - 顺序红线逐条保持：首启模态先于托盘/窗口、`applyLogLevel` 4 处、`applySettingsHotkey` 4 处（首启 :270 先于 :275 的原始顺序）、`fullReload`≠`applyChanges`、`keyReleased` 三段顺序、监听在 createWindows 后启动
  - 自动化验收 10/10：开/关窗（Ctrl+Shift+E / Shift+Ctrl+D）、Ctrl+I 开/关设置、启动日志行、`3 hotkeys`、首启模态（临时挪配置目录模拟，配置 hash 还原一致）
  - 文档同步：`AGENTS.md`（新增 Architecture 首条 + 8 处 `main.cpp:N` 行号 → `appcontroller.cpp`）+ `docs/.ai` 7 个文件的行号/结构引用

## [2025-01-16]

### 高亮管理重构 + 预览窗口精简

- 新增 HighlightManager（src/core/highlighmanager.h）：路径驱动高亮，统一状态源
  - m_highlightedPath 替代旧 StickerCell* m_highlightedCell，消除虚拟滚动野指针
  - refresh() 遍历 m_cellMap，按路径匹配设置/清除高亮
- MainWindow 高亮逻辑统一：左键、右键、预览切换三处均走 HighlightManager，受 highlightOnClick 配置控制
- onPreviewFileChanged 按索引计算滚动位置，先滚动创建 cell 再设置高亮路径
- StickerCell::mousePressEvent 移除自动高亮，仅发射信号
- StickerCell::setHighlighted 改用 QApplication::palette() 解决颜色不一致
- 预览窗口移除底部操作栏，仅保留顶部信息栏 + 中部图片区
- 预览窗口移除播放控制按钮，GIF 播放状态仅由 animatePreview 设置控制
- eventFilter 改为 QApplication::installEventFilter 全局捕获
- 关闭预览时清除高亮

## [2025-01-15]

### 增强图片预览窗口

- ImagePreviewDialog 三栏布局：顶部元数据栏（文件名/扩展名/容器格式/像素尺寸/磁盘大小/修改时间/类目）
- 复制功能：复制图像（pixmap→剪贴板）、复制路径（文本）、复制文件（QMimeData urls，可粘进资源管理器，镜像双击复制语义）
- 上一张/下一张导航：方向键 + 图片区左右10% hover箭头；兄弟列表来源为 StickerLibrary::getCategories()（规范数据，不重扫描）
- GIF 播放/暂停切换（默认遵循 animatePreview 设置）
- 关闭规则重写：ESC + 右键；左键忽略（子控件自行处理）；Enter/Space 不再关闭
- 调用点（mainwindow.cpp onStickerRightClicked）传递类目兄弟列表
- 预览切换上下张时主窗口网格高亮跟随（currentFileChanged 信号）
- 边界提示：hover 进入左右区域但无法导航时显示 "First" / "Last" 标签

## [2025-01-14]

### 初始记录

- 建立 docs/.ai 结构（Init 协议）
  - 扫描来源：README.md、AGENTS.md、CMakeLists.txt、src/main.cpp、src/appinfo.h、src/core/configmanager.h/.cpp、src/ui/mainwindow.h、.github/workflows/release.yml
  - 已建：index.md（红线+分层路由）、core/（project-overview / architecture / quick-start）、modules/（core-config / core-library / core-image / core-input / core-recent / ui-mainwindow / ui-settings / ui-tray）、config/（config-json / settings-json）、best-practices/（development / deployment）
  - 待验证项：
    - `default.window.position/size` 具体数值（configmanager.cpp:14-15，hardDefaults 实测）
    - settings.json 默认值（configmanager.cpp:58-66，defaultSettings 实测）
    - ~~版本 2.7.1 与 CHANGELOG.md 顶部是否同步~~（已解决：2026-10-25 起由 `scripts/check_version.ps1` 强制三处一致，当前 2.9.0）

<!--
格式：`- 功能/修复/重构标题` + 缩进子项（改了什么 + 为什么 + 关键细节）
示例：
- 导航栏自动隐藏
  - 桌面端 hover 顶部 100px 下拉显示
  - 移动端始终显示（userAgent 检测，非屏幕宽度）
  - 环境变量 NEXT_PUBLIC_HEADER_AUTO_HIDE_ENABLED 仅作用桌面端
-->
