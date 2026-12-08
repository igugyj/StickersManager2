# StickersManager 测试

测试层全部基于 **Qt Test**，由 CTest 驱动，无 PowerShell/Pester 脚本。

| 目录 | 内容 |
|---|---|
| `tests/unit/` | 7 个纯单元测试（每个只编译它需要的生产源码） |
| `tests/ui/` | 1 个 `tst_ui` 可执行文件，编译全部 core+ui 源码（排除 `main.cpp` / `appcontroller.cpp`），含 `TestSettingsPage`、`TestMainWindow` 两个测试类 |
| `tests/CMakeLists.txt` | `sm_add_test()`：DLL 部署、scratch 目录、offscreen 插件、CTest 注册 |
| `tests/run_test.cmake` | CTest 运行壳：失败时回显 QtTest 日志（见文末「为什么不用 ctest 直跑 exe」） |

## 运行

```powershell
cd build
cmake .. -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Debug -DQT_PATH=D:/Qt/6.10.1/mingw_64
cmake --build . -- -j8
ctest --output-on-failure
```

- `SM_TESTS`：**Debug 默认 ON，Release 默认 OFF**；CI 用 `-DSM_TESTS=ON` 显式开启并在打包前跑 `ctest` 门禁。普通 Release 构建不受测试层影响。
- 只需重跑测试：`cmake --build . --target tst_ui tst_config -- -j8`（或直接 `cmake --build . -- -j8`）。
- 过滤：`ctest -N` 列条目；`ctest -R tst_config --output-on-failure` 只跑一个；`ctest -R tst_ui_ --output-on-failure` 跑两个 UI 类。
- 单独调试某个类：`$env:SM_TEST_CLASS='TestMainWindow'; .\tests\tst_ui.exe`（`main()` 按该环境变量跳过其它类；CTest 内部即这样拆分条目）。

### 测试环境隔离

- **不碰真实配置**：每个测试用 `QTemporaryDir` 当配置目录，根目录由 `tests/testdir.h` 的 `makeScratchDir()` 指向 `SM_TEST_SCRATCH_DIR`（`build/tests_tmp/<test>/`，不写系统 `%TEMP%`），经 `ConfigManager(configDir)` / `RecentUsageStore::load(path, configDir)` 注入；fixture 库目录也建在同一临时目录里，测试结束自动删除。
- **每个测试独立工作目录**：`build/tests_tmp/<test>/`（编进 `SM_TEST_SCRATCH_DIR`），随 `build/` 一起 gitignore。
- **无需显示器**：UI 测试以 `QT_QPA_PLATFORM=offscreen` 运行；`qoffscreen.dll` 由 CMake POST_BUILD 从 Qt SDK 拷到 `build/tests/platforms/`。
- **无需 windeployqt**：`$<TARGET_RUNTIME_DLLS>` + MinGW 运行库（`libgcc_s_seh-1` / `libstdc++-6` / `libwinpthread-1`）直接拷到 exe 旁。
- **不联网**：UI 测试创建配置时写入 `checkForUpdatesOnStartup=false`，设置页不会发起 HTTPS 请求。

## 覆盖范围

| 测试 | 覆盖 |
|---|---|
| `tst_config` | `hardDefaults` 默认值；`mergeDefaults`（缺键/类型损坏回填且不写盘）；无 id 条目按数组位置补号；按 id 排序；`addLibrary` 的 maxId+1 / canonical 查重（尾斜杠、大小写）/ 同 id 原地替换 / 撞其它库拒绝 / 死路径追加；`getEffectiveXxx` 三段链与显式 0；`keepOpenAfterCopy` 默认 false + 库级覆盖；排序 setter 仅在值变化时发 `sortPreferenceChanged`；settings.json roundtrip（含 `theme` / `sortKey` / `sortOrder`）与清键语义 |
| `tst_sort` | 排序键/方向字符串解析与未知值回退；名称自然数字顺序（a2 < a10）与大小写；名称/日期/大小升降序；主键平局按名称升序；缺失文件按 0 处理且不崩溃 |
| `tst_librarystructure` | `checkLibraryStructure`：空路径/不存在 → MissingFolder；0 类目 → NoCategories；preview/非图片/仅深层图片 → NoImages；直接图片 → Ok；路径 trim |
| `tst_recentusage` | md5 文件名；record 置顶去重；`setLimit` 显示截断、落盘上限 100；load 按时间排序并剔除已删文件；坏 JSON 容错；clear 删文件；空库路径不落盘 |
| `tst_fsutil` | `forEachStickerFile` 非递归 + preview 排除 + 根目录文件不算类目；`formatBytes` 边界；`isPreviewFile` 正反例 |
| `tst_util` | `compareVersions` 数字比较（2.10 > 2.9）、v 前缀/尾零、垃圾输入；`ShortcutCompare` 大小写/空格/顺序无关；键码与修饰键映射抽样 |
| `tst_imageformat` | 扩展名大小写；支持列表（16 项、无重复）；GIF 判定；坏文件/缺失文件；PNG 解码与缩放兜底 |
| `tst_ui` / `TestSettingsPage` | 结构黄字三态与路径修复后消失；Add/Browse/Delete；Save 落盘、Cancel 不落盘；重复路径拦截保存；主题下拉默认 Fusion 并动态枚举 + 落盘；`keepOpenAfterCopy` 全局勾选 + 库级覆盖落盘 |
| `tst_ui` / `TestMainWindow` | 类目加载与 Recent 初始隐藏；类目/贴纸搜索过滤；双击复制写 recent 并隐藏窗口；保持窗口打开时不隐藏且首次创建 Recent 不打断当前视图；排序工具栏按大小重排 + 升降切换 + 立即落盘 + 多窗口同步；Recent 视图禁用排序控件；右键预览 + 左键切图 + 隐藏关预览；死路径选目录原地替换并落盘；重启不再弹框；选已有库被拒时配置不变 |

UI 测试直接操作控件与信号，不依赖英文/中文文案（唯一固定字符串是产品名窗口标题与内部 `Recent` 键），因此不随界面语言变化。

## 手工验收清单（进程级，Qt Test 不覆盖）

以下行为依赖真实窗口句柄、全局键盘钩子、托盘或资源管理器，保留为发布前手工检查：

1. **启动/单实例**
   - 无库配置首次启动 → 先弹设置对话框（本地化生效），保存后才创建窗口/托盘。
   - 同一构建连开两次 → 第二个实例提示"已在运行"后退出；Debug 构建与已安装 Release 可同时运行（锁文件名不同）。
2. **托盘**
   - 双击托盘图标打开/关闭设置；菜单 Rescan 重建窗口并重扫库；Quit 退出。
   - 双击贴纸复制成功/文件缺失时托盘气泡出现。
   - 设置里更改双击托盘行为（设置 / 第一个库 / 指定库）后生效。
3. **全局热键**
   - 库热键开/关对应窗口；`Ctrl+I` 开/关设置；Save & Reload 后改键/禁用立即生效。
   - 录制热键期间按已注册热键不会触发窗口/对话框切换；冲突时两侧都标红。
   - 关闭"Enable Hotkey"只停用热键，不影响窗口/托盘/菜单。
4. **贴纸交互**
   - 中键贴纸 → 打开资源管理器并选中该文件（预览先关闭）。
   - Recent 有记录时显示为第一个类目；右键"Clear Recent Records"后消失；`recentEnabled` 关闭时不显示也不记录。
   - GIF 首屏自动播放；滚动离开释放、滚回恢复；窗口隐藏后内存回落（看 `[mem]` 日志）。
5. **排序/主题/保持打开**
   - 工具栏排序键（Name / Date / Size）与右侧箭头：切换后列表立即重排；重启后偏好保留；多窗口同步；进入 Recent 时两个排序控件禁用，切回普通类目恢复。
   - Base → Appearance 主题下拉列出本机可用 Qt 样式；选一个非 Fusion 样式 → Save & Reload 立即换肤（含设置对话框/托盘菜单）；重启后保持；不存在/不可用的 `theme` 值日志告警并回退 Fusion。
   - General → Window 勾选 "Keep Window Open After Copy" → 双击复制后窗口保持打开；Libraries 覆盖组选 Off/On 只影响该库；首次触发 Recent 创建时不切换当前类目/搜索。
   - `default.window.alwaysOnTop` 为 true（默认）时，点 General 页 Animate Thumbnails 旁的 ⓘ 按钮 → 提示框显示在设置窗口**之上**并可点确定（旧版会藏在置顶的 Settings 后面，看起来像应用假死）。
6. **语言/更新**
   - Base 页切换 System default / English / 简体中文 → Save & Reload 生效（含 Qt 标准对话框）；托盘菜单同步重译。
   - 启动更新检查、About 页手动检查（需要网络）。

## 为什么不用 ctest 直跑 exe

Windows 上 Qt Test 默认日志走控制台句柄，被 CTest 重定向后收不到任何输出，失败时只剩 `***Failed`。`sm_add_test()` 因此统一经 `tests/run_test.cmake` 运行：先 `-o <scratch>/<test>.log,txt` 落盘，成功静默、失败把日志回显给 `--output-on-failure`。
