# 测试（Qt Test / CTest）

## 原则

1. **只写 Qt Test**：不新增 PowerShell / Pester / UIA 脚本。进程级行为（真实 exe、托盘、全局热键、单实例、资源管理器中键选中）留在 `tests/README.md` 的手工清单。
2. **不碰真实配置**：每个测试用 `QTemporaryDir` 当配置目录，根目录由 `tests/testdir.h` 的 `makeScratchDir()` 指向 `SM_TEST_SCRATCH_DIR`（`build/tests_tmp/<test>/`，不写系统 `%TEMP%`）；经 `ConfigManager(configDir)` / `RecentUsageStore::load(path, dir)` 注入，fixture 库也建在同一临时目录，测试结束自动清理。
3. **不联网**：需要 `SettingsDialog`/Base 页的测试，配置里写 `checkForUpdatesOnStartup=false`（`BaseSettingsPage::updateCheckStatus()` 见 false 直接 Hidden）。
4. **不断言译文**：Qt 测试只断言未翻译内容——产品名窗口标题、内部 `Recent` 键、`StructureStatus` 枚举、控件 objectName/property。用户可见文案是 `zh_CN.ts` 的翻译键，改动需 `lupdate`。
5. **测试必须能并行/重复跑**：不依赖执行顺序、不写仓库内固定路径；scratch 一律 `SM_TEST_SCRATCH_DIR`（`build/tests_tmp/<test>/`）。

## 目录与构建

| 位置 | 用途 |
|---|---|
| `tests/CMakeLists.txt` | `sm_add_test()`：DLL 部署、scratch、CTest 注册、`CLASSES` 拆分 |
| `tests/run_test.cmake` | CTest 运行壳：`-o` 落盘 + 失败回显 |
| `tests/unit/` | 7 个单元测试，各自只编译需要的生产源码 |
| `tests/ui/` | `tst_ui` 编译全部 core+ui（排除 `main.cpp` / `appcontroller.cpp`），跑两个测试类 |

- `SM_TESTS`：Debug 默认 ON，Release 默认 OFF；`-DSM_TESTS=ON/OFF` 覆盖。
- 平台：Windows + MinGW + Qt 6.10.1；CMake ≥ 3.21（`$<TARGET_RUNTIME_DLLS>`）。
- UI 测试：`QT_QPA_PLATFORM=offscreen`；`qoffscreen.dll` 由 POST_BUILD 从 Qt SDK 拷到 `build/tests/platforms/`。

```powershell
cd build
cmake .. -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Debug -DQT_PATH=D:/Qt/6.10.1/mingw_64
cmake --build . -- -j8
ctest --output-on-failure            # 全部
ctest -R tst_config --output-on-failure
```

## 加一个测试

1. 在 `tests/unit/CMakeLists.txt` 或 `tests/ui/CMakeLists.txt` 调 `sm_add_test()`。
2. 单元测试只列它依赖的生产 `.cpp`（不要把整个 `src/` 拖进来）；UI 测试直接加进 `tst_ui` 的 `SOURCES`。
3. 测试类用 `QTEST_GUILESS_MAIN`（纯逻辑）或加进 `tests/ui/main.cpp`（需要 QApplication）。
4. 临时目录用 `QTemporaryDir`；需要固定 scratch 时读 `SM_TEST_SCRATCH_DIR`。
5. 非 `void` 辅助函数里**不能**用 `QVERIFY`（只能返回空值再由调用点断言）。
6. 新增需要测试选择的文件对话框：用 `FileDialogHelper::setDirectoryPicker()` 注入，不要真弹框。
7. 新控件需要被测试定位时加 `objectName`（现有：`addLibraryButton`、`browseLibraryButton`、`deleteLibraryButton`、`libraryPathEdit`、`structureHint`、`stickerSearchInput`、`categorySearchInput`、`sortKeyCombo`、`sortOrderButton`、`saveButton`、`cancelButton`、`themeCombo`、`keepOpenAfterCopyCheck`、`keepOpenAfterCopyOverride`）。

### UI 测试注意

- `SettingsDialog` 的 `Save & Reload` 会关闭对话框；测试中用 `saveButton` / `cancelButton` 的 objectName 点击断言。
- 会弹 `QMessageBox` 的路径先调用 `TestUtils::closeNextModal()`（轮询 `QApplication::activeModalWidget()`，超时自动放弃）。
- 双击贴纸的处理器可能删除 sender（切到 Recent 视图）：测试直接 `emit cell->doubleClicked(path)`，不要用 `QTest::mouseDClick`（后续 release 会打到悬空指针）。
- 异步 UI（结构检查、缩略图、扫描）用 `QTRY_COMPARE` / `QTRY_VERIFY`，不要 `qSleep` 固定等待。

## 为什么 CTest 不直接跑 exe

Windows 下 Qt Test 默认日志走控制台句柄，被 CTest 重定向后收不到任何输出（失败时只有 `***Failed`）。`sm_add_test()` 统一经 `tests/run_test.cmake`：

1. `tst_xxx.exe -o <scratch>/<test>.log,txt`
2. 成功静默返回；失败把退出码、stdout/stderr、QtTest 日志一并 `message()`，`FATAL_ERROR` 让 CTest 判失败。

`tst_ui` 含多个测试类时，`CLASSES TestSettingsPage TestMainWindow` 会为每个类注册一个 CTest 条目，`main()` 按 `SM_TEST_CLASS` 只跑指定类，日志分文件、失败能定位到类。

## 手工验收清单

见 [tests/README.md](../../tests/README.md)：启动/单实例、托盘、全局热键、贴纸交互（中键/Recent/GIF/隐藏释放内存）、语言与更新检查。

## 已知边界

- 无 linter、无覆盖率统计。
- UI 测试使用 offscreen 平台，字体缺失警告（`QFontDatabase: Cannot find font directory`）属正常，不影响断言。
