# StickersManager AI 上下文文档索引

## ⚠️ 必须遵守的原则（红线）

1. 默认值单源：所有默认值只在 `hardDefaults()`（configmanager.cpp:10）与 `defaultSettings()`（configmanager.cpp:58），改默认只改这两处
2. 配置无自动保存：只在显式 `saveConfig()`/`saveSettings()` 时写盘（Settings "Save & Reload"、窗口空路径兜底保存 mainwindow.cpp:266）；**唯一例外**是主窗口排序工具栏（`sortKey` / `sortOrder`）点击立即保存并向所有窗口广播 `sortPreferenceChanged`
3. `MainWindow::m_eff` 缓存有效设置：新设置必须同时加进 `EffectiveSettings` 和 `refreshEffectiveSettings()`，滚动热路径（updateVisibleCells）只读 `m_eff`
4. 两条运行时重载路径不可混淆：`fullReload`（托盘 Rescan，重建窗口+重扫库） vs `applyChanges`（设置 applied 信号，只更新配置不重扫）
5. 任务完成后必须：清冗余 + 更新对应文档 + 写 changelog
6. UI 文案必须走 `tr()` + `src/utils/i18n.h` 绑定：英文源串是 `languages/zh_CN.ts` 的翻译键，不得随意改动（Qt 测试只断言未翻译文案）；新增/修改文案后跑 `lupdate` 更新 `languages/zh_CN.ts`
7. 测试只写 Qt Test（`tests/unit` / `tests/ui`）；提交前至少跑 `ctest --output-on-failure`

## 最新变更（2026-12-20）：异步 GIF 动画 + 后台零动画（v2.12.0）

> 详细条目见 [changelog.md](./changelog.md) 顶部

- **异步动画**：新增 `AnimationManager`（`src/core/animationmanager.*`，单例）——工作线程池（`qBound(2, idealThreadCount()/2, 4)` 线程）用 `QImageReader` 批量解码并缩放到目标尺寸（`Format_ARGB32_Premultiplied`）；GUI 仅共享 16ms `QTimer` 泵，每播放器每拍至多交付一帧、落后跳帧、按 48MB 全局帧预算做高/低水位背压；单帧 GIF 首帧后 `finished`；隐藏/滚出视口立即 `stopAnimation` 取消解码并释放帧队列
- **StickerCell 自绘**：不再使用子 `QLabel`/布局/`QMovie`，改为单 widget `WA_OpaquePaintEvent` 自绘背景/高亮/图像/角标；文件名、类型、大小角标按 DPR 预渲染为 `m_nameOverlay` / `m_tagOverlay` / `m_sizeOverlay` 缓存 pixmap，动画帧只做贴图
- **后台/最小化零动画**：`MainWindow::isBackgrounded()`（不可见或最小化）守卫 `updateVisibleCells()` / `updateCellVisibility()`，最小化（`WindowStateChange`）走 `suspendView()`；从未显示的窗口不创建 cell；隐藏释放全部播放器、帧队列与缩略图缓存（`mCreated == mDestroyed`）
- **测试**：新增异步交付/取消、单帧停止、全部可见播放器、隐藏释放与最小化恢复用例；`tst_ui` 部署 Qt `imageformats` 插件；`ctest` **9/9 通过**

## 上一变更（2026-12-08）：主题切换 + 列表排序 + 复制后保持窗口打开

> 详细条目见 [changelog.md](./changelog.md) 顶部

- **主题**：`ThemeManager`（`src/core/thememanager.*`）仅枚举/应用 Qt 原生 `QStyleFactory` 样式（不引入第三方依赖），`settings.json` 新增 `theme`（默认 `Fusion`，未知值告警回退且不回写）；`main.cpp` 在锁提示前应用，`AppController` 在首启/`fullReload`/`applyChanges` 后应用 → Base 页 Appearance 分组 Save & Reload 即时换肤
- **排序**：主窗口工具栏 `[搜索框 stretch=1][sortKeyCombo][sortOrderButton]`；`src/core/stickersort.*` 支持名称（QCollator）/ 修改日期 / 大小 + 升降；`settings.json` `sortKey`/`sortOrder` 为全局偏好，点击**立即保存**（无自动保存的唯一例外）并经 `sortPreferenceChanged` 同步所有窗口；Recent 不参与排序且控件禁用；隐藏窗口延迟到 `showEvent` 重排；预览兄弟列表同序
- **复制后保持打开**：`config.json` `default.window.keepOpenAfterCopy`（默认 `false`）+ 库级覆盖，General/Libraries 均有 UI；开启后双击复制不隐藏，首次创建 Recent 不打断当前视图
- **测试**：新增 `tst_sort`（7 个单元测试），`tst_config` 与两个 UI 类补充 theme/sort/keep-open 用例；`ctest` **9/9 通过**；`zh_CN.ts` 179 条全部完成

## 更早变更（2026-12-05）：Qt Test 测试层（TODO ④）

> 详细条目见 [changelog.md](./changelog.md) 顶部；用法与手工清单见 [best-practices/testing.md](./best-practices/testing.md)

- **替换 PowerShell E2E**：删除四个 `tests/*.ps1` + `seed.ps1` / `make_fixtures.ps1` / `tests/fixtures`，测试层改为 **Qt Test + CTest**（8 个条目：6 个纯单元测试 + `tst_ui` 的 SettingsPage / MainWindow 两个类）
- **CMake**：`cmake_minimum_required(3.21)`；`SM_TESTS` Debug 默认 ON / Release 默认 OFF；ON 时 `find_package(Qt6 Test)` + `enable_testing()` + `add_subdirectory(tests)`；CI `-DSM_TESTS=ON` + 打包前 `ctest` 门禁，Assemble 过滤 `tests/tests_tmp/Testing`
- **测试隔离**：每个测试注入临时配置目录（`ConfigManager(configDir)` / `RecentUsageStore::load(path, dir)`），fixture 用 `QTemporaryDir`；UI 测试以 `QT_QPA_PLATFORM=offscreen` 运行，Qt DLL / MinGW 运行库 / `qoffscreen.dll` 由 `sm_add_test()` 部署；`tests/run_test.cmake` 解决 Windows 下 QtTest 日志被 CTest 重定向后为空的问题
- **生产 seams**：`FileDialogHelper::setDirectoryPicker()`（测试注入目录选择）、控件 `objectName`、`checkLibraryStructure` 拆到 `src/core/librarystructure.*`（`structureMessage` 留在 UI 保留翻译上下文）
- **顺带修复**：`ConfigManager::addLibrary()` 的 canonical 查重改为大小写不敏感（与设置页 `toLower()` 校验一致；测试发现注释与实现不符）
- **保留手工验收**：真实 exe 启动 / 托盘 / 全局热键 / 单实例 / 资源管理器中键选中 → `tests/README.md` 清单

## 更早变更（2026-12-05）：多语言支持（英文 / 简体中文）

> 详细条目见 [changelog.md](./changelog.md) 顶部；模块细节见 [modules/core-i18n.md](./modules/core-i18n.md)

- **运行时热切换**：`LanguageManager`（`src/core/languagemanager.*`）管理应用翻译器 + Qt 标准对话框翻译器；Save & Reload 生效，无需重启；无 `QFileSystemWatcher`
- **语言选择**：`settings.json` 新增 `language`（`""` = 跟随系统、`"en"`、`"zh_CN"`；未知值/缺失 `.qm` → 英文兜底并记日志）；Base 页首组下拉（系统默认 / English / 简体中文），选系统默认时清除键
- **英文为源语言**：无 `en.qm`；`languages/zh_CN.ts`（168 条）经 `translations` 目标 lrelease 到 `<build>/language/zh_CN.qm`；`windeployqt --translations zh_CN` 同步 Qt 标准对话框翻译
- **UI 文案机制**：`src/utils/i18n.h` 绑定（立即执行 + `LanguageChange` 重译，parent 到控件）；状态型文案走 `changeEvent`（MainWindow / ImagePreviewDialog / HotkeyCaptureButton）；托盘在 `languageChanged` 后手动重译
- **不翻译**：产品名、配置键、热键串、日志、文件名/扩展名/大小单位、内部 `Recent` 键（显示名为 最近使用）
- **测试**：当时用 seed 固定 `language=en` 保证 E2E 英文断言（该层已于同日被 Qt Test 替换，见上）；手工 i18n 验证 49/49，四套 E2E 31/29/19/14 全过

## 历史变更快照（2026-10-25，六次会话任务）

> 详细条目见 [changelog.md](./changelog.md)；待办规划见根目录 `TODO`

1. **CMake 配置现代化 + 锁文件区分**（参照 Pelr）
   - `cmake_minimum_required` 3.5→3.16；`CMAKE_BUILD_TYPE` 未设默认 Debug；配置期 `message(STATUS)` 日志（构建类型/编译器/CONSOLE）
   - `CONSOLE` 改为按构建类型推导（Release=OFF、其它=ON，`-DCONSOLE=ON/OFF` 可覆盖），不再硬编码 `set(CONSOLE OFF)`
   - 编译器识别补全：GNU → `-finput-charset=UTF-8 -fexec-charset=UTF-8`，MSVC → `/utf-8`
   - 锁文件区分构建：Release 保持 `%TEMP%/<user>_Stickers Manager.lock`；Debug 注入 `SM_TEST_BUILD`（`$<$<CONFIG:Debug>:...>`）→ `<user>_Stickers Manager_debug.lock`，可与正式版并行运行
2. **日志系统重构**（参照 Pelr logger）
   - `log.hpp` 拆为声明 + `log.cpp` 实现：`extern` 单例 + 锁（消除 per-TU `static` 副本隐患）
   - 控制台中文乱码根治：`WriteConsoleW` 直写 UTF-16（绕开代码页），重定向时回退 UTF-8 → `stderr`
   - `messageHandler` **始终安装**（控制台+文件双写）；删除 `DEBUG_MODE` 宏
   - 分级日志：`defaultLogLevel()` 按构建类型（Debug 构建=Debug、Release=Warning）；`settings.json` 新增 `logLevel`；Base 页新增 Logging/Log Level 下拉（显示实际生效级别，无 Auto 项，等于构建默认时不落盘）；`applyLogLevel()` 4 处（#3 重构后位于 `appcontroller.cpp`）；新增中文启动日志行
   - **`settings.json` 结构变了**：多了可选键 `logLevel`（`config/settings-json.md` 已同步）
3. **Qt 路径去硬编码 → `.vscode`**（参照 Pelr）
   - `CMakeLists.txt:37-44`：`QT_PATH` 默认空 + `if (QT_PATH)` 守卫 + `Qt lookup:` 日志；优先级 `-DQT_PATH`（CI）> `.vscode/settings.json` configureArgs > 系统查找
   - 新建 `.vscode/settings.json`（**gitignored 本地文件**）：`cmake.buildDirectory` 平铺 `build/`、`cmake.configureArgs` 注入 `-DCMAKE_PREFIX_PATH`；需 VSCode **CMake Tools** 扩展（本机尚未安装）
4. **全局设置热键 Ctrl+I**
   - `settings.json` 新增 `openSettingsHotkey`（默认 `"Ctrl+I"`）/ `openSettingsHotkeyEnabled`（默认 `true`），单源 `defaultSettings()`
   - Base 页 Hotkey 分组（Enable 开关 + `HotkeyCaptureButton` 录制），与库热键同一套 `WH_KEYBOARD_LL` 检测系统
   - `AppController`（#3 重构后位于 `appcontroller.cpp`）：`applySettingsHotkey()` 联动监听启停（启动条件含「设置热键启用」），`keyReleased` 设置热键优先命中 + toggle；录制期/首启模态期抑制；冲突双向标红（切页重算）
   - 运行验证通过（开/关、改键、禁用回落）
5. **内存优化：窗口隐藏即释放**（先量化）
   - 量化埋点：`ThumbnailCache::stats()`、`pixmapBytes()/isAnimationLoaded()`、`[mem]` Info 日志（hide/show）
   - 数据：大头是 GIF `QMovie`（整文件 QBuffer + 解码帧，单部 1.2~2.1MB），非缩略图缓存；GIF 类目显示 105.7MB → 旧版隐藏 150.2MB 不回落
   - 实施（温和策略）：`hideEvent` → 全 cell `setInViewport(false)` 卸 GIF + `ThumbnailCache::clear()`；`showEvent` → `updateCellVisibility()` 恢复；cell 保留 pixmap 零闪烁
   - 验收：105.7 → **35.2MB（−67%）**，重开 +6s 恢复 104.7MB；激进 `clearStickerCells()` 经数据否决（仅多 0.85MB）
6. **#2 GIF 首屏复核 + #4 版本号一致性校验**
   - GIF 首屏：**实测为非 bug**（点进 GIF 类目不滚动 12s → `movies=9`，走 `stickercell.cpp:93` 既有路径）；上轮"首屏不播"是类目无 GIF 的混淆变量，`AGENTS.md`/changelog 已更正；`hideEvent` 新增释放前 `logMemoryState("hidden")` 对照日志
   - 新增 `scripts/check_version.ps1`：CHANGELOG 顶部**仍为单源**（B 方案），比对 `appinfo.h`（剥 v）与 `pkg.iss`（剥 v），不一致即 throw；stdout 仅 `version=`/`tag=` 两行，状态行走 stderr（防污染 `$GITHUB_OUTPUT`）
   - 接入 `make_release_notes.ps1`（开头调用）与 `release.yml`（原 Parse 步骤替换，step id 不变 → 后续 7z/ISCC/tag/release 零改动）
   - 验证：正向三处 2.8.0 通过；反向 3 个篡改场景均按预期报错且文件还原；管道输出仅 2 行；YAML 语法通过（CI 端无法本地跑 Actions，属已知局限）
7. **#3 精简 main.cpp → AppController（重构）**
   - 新建 `src/ui/appcontroller.h/.cpp`：main() 全部 lambda/闭包收编为成员函数（窗口管理、全局热键、设置对话框、托盘接线、两条重载路径）；`main.cpp` 378 → **43 行**启动骨架
   - 顺带消除 `std::function toggleSettings` 前置声明技巧与死代码 `firstWindow`（只写不读）；`checkupdate.hpp` 补自包含 include（appinfo.h/tray.h）
   - 顺序红线逐条保持：首启模态先于托盘/窗口、`applyLogLevel` 4 处、`applySettingsHotkey` 4 处、`fullReload`≠`applyChanges`、`keyReleased` 三段顺序
   - 自动化验收 10/10（热键开/关窗、Ctrl+I 开/关、启动日志行、`3 hotkeys`、首启模态模拟且配置 hash 还原一致）；`AGENTS.md` + `docs/.ai` 15+ 处 `main.cpp:N` 行号引用迁至 `appcontroller.cpp`
8. **修复隐藏后 private bytes 不回落 784MB（QMovie 环泄漏）**
   - 根因：`~StickerCell()` 只 `m_movie->stop()` 不 `delete`，而 m_movie↔QBuffer 互为 parent（环）且不挂 cell → 切类目 `clearStickerCells()`/滚动剪枝 `delete cell` 整环泄漏
   - 先量化：`mCreated/mDestroyed` 原子计数 + `privMB/wsMB` + hide 后 decay 采样；实验 C 5 轮 = priv 线性 +60MB/轮（→341.7）、隐藏 315 平线、**leaked=96**
   - 修复：析构改走 `unloadAnimation()`；验收 **leaked=0、浏览稳定 ~64MB、隐藏回落 34MB**（同脚本 A/B 对照）

## 项目类型

Windows 桌面贴纸管理器，C++20 + Qt 6.10.1（Widgets），MinGW 构建，单实例托盘应用，本地文件夹即贴纸库；内置英文 / 简体中文界面（默认跟随系统，英文兜底）。

## 文档结构（按优先级从高到低）

### 核心文档（必读）

| 文档路径 | 优先级 | 内容描述 |
|---|---|---|
| [core/project-overview.md](./core/project-overview.md) | 1 | 项目概述、技术栈、目录结构、关键功能 |
| [core/architecture.md](./core/architecture.md) | 2 | 架构设计、数据流、模块划分、性能 |
| [core/quick-start.md](./core/quick-start.md) | 3 | 构建命令、开发流程、调试手段 |

### 变更台账（每次会话开头读）

| 文档路径 | 优先级 | 内容描述 |
|---|---|---|
| [changelog.md](./changelog.md) | 0 | 最新变更记录，了解项目现状 |

### 模块文档（按任务点读）

| 文档路径 | 优先级 | 内容描述 |
|---|---|---|
| [modules/core-config.md](./modules/core-config.md) | 4 | ConfigManager、LibraryConfig、override 体系 |
| [modules/core-library.md](./modules/core-library.md) | 4 | StickerLibrary 扫描、分类、preview 过滤 |
| [modules/core-image.md](./modules/core-image.md) | 4 | 图片加载（stb/QImageReader）、缩略图缓存、GIF 动画 |
| [modules/core-input.md](./modules/core-input.md) | 4 | 全局热键（Win32 hook）、键码映射 |
| [modules/core-recent.md](./modules/core-recent.md) | 4 | 最近使用记录（Recent 分类） |
| [modules/core-i18n.md](./modules/core-i18n.md) | 4 | LanguageManager、i18n 绑定、翻译构建与语言切换 |
| [modules/ui-mainwindow.md](./modules/ui-mainwindow.md) | 4 | MainWindow 布局、滚动虚拟化、搜索、单元格 |
| [modules/ui-settings.md](./modules/ui-settings.md) | 4 | SettingsDialog 四标签页、设置页组件 |
| [modules/ui-tray.md](./modules/ui-tray.md) | 4 | 托盘图标、菜单、通知 |

### 配置文档（按需参考）

| 文档路径 | 优先级 | 内容描述 |
|---|---|---|
| [config/config-json.md](./config/config-json.md) | 按需 | config.json（default + libraries）详解 |
| [config/settings-json.md](./config/settings-json.md) | 按需 | settings.json 详解 |

### 最佳实践（参考级）

| 文档路径 | 优先级 | 内容描述 |
|---|---|---|
| [best-practices/development.md](./best-practices/development.md) | 参考 | 开发规范与踩坑（CMake/默认值/热路径） |
| [best-practices/testing.md](./best-practices/testing.md) | 参考 | Qt Test / CTest：如何加测试、隔离规则、手工验收清单 |
| [best-practices/deployment.md](./best-practices/deployment.md) | 参考 | 构建发布与 CI/CD（Inno Setup、release.yml） |

## 读取建议

1. changelog 顶部最新条目 → 项目现状
2. core/ 三篇 → 理解底座
3. 按任务点读 modules/、config/（改 UI 文案先看 modules/core-i18n.md）
4. 规范类 best-practices/ 按需查

## 文档更新规则

- 结构变化 → project-overview.md
- 架构变化 → architecture.md
- 模块增改 → 对应 modules/*.md
- 配置变化 → 对应 config/*.md
- 多语言/用户可见文案变化 → modules/core-i18n.md（并跑 lupdate 更新 languages/zh_CN.ts）
- **每次任务完成后必须更新 changelog.md，记录本次变更**

## 关键路径

- 根目录：`D:\programing\Cpp\StickersManager`
- 源码：`src/`（main.cpp、appinfo.h、core/、ui/、utils/）
- 构建：`build/`（MinGW Makefiles）
- 发布：`pkg.iss`（Inno Setup）、`release/`、`scripts/clean_release.py`
- 文档：`README.md`（英文主文档）↔ `docs/README.zh.md`（中文），`docs/.ai/` 为 AI 上下文文档
- 资源：`assets/`（st.ico、st.png、menu.qss、icon.rc）
- 翻译：`languages/zh_CN.ts`（lupdate 源）→ `build/language/zh_CN.qm`（lrelease 目标）；运行时从 `<exe>/language` 加载
- 第三方：`thirdparty/stb/`（stb_image.h、stb_image_resize2.h）
- 版本：`src/appinfo.h:7`（当前 `v2.12.0`，带 `v` 前缀；与 `CHANGELOG.md` 顶部、`pkg.iss` 三处须一致，`scripts/check_version.ps1` 强制校验）
- 运行时配置：`[EXE_DIR]/.stickersmanager/`（config.json、settings.json、recent_*.json）
- 日志：`log/log.log`（相对工作目录）
