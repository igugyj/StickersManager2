<h1 align="center">
StickersManager
</h1>
<p align="center">
    <img src="https://img.shields.io/badge/language-C%2B%2B20-blue?logo=c%2B%2B" alt="Language">
    <img src="https://img.shields.io/badge/framework-Qt%206.10.1-brightgreen?logo=qt" alt="Qt">
    <img src="https://img.shields.io/badge/platform-Windows-blue?logo=windows" alt="Windows">
    <img src="https://img.shields.io/badge/license-MIT-lightgrey" alt="License">
</p>
<p align="center">
    <a href="../README.md">English</a> · <b>简体中文</b>
</p>

## 概览

StickersManager 是一个使用 C++20 与 Qt 6.10.1 构建的 Windows 贴纸管理工具，以本地文件夹作为贴纸库。界面支持 **English** 与 **简体中文**。

![演示](../screenshots/image.png)

## 功能

- **贴纸库与分类** — 每个贴纸库是一个本地文件夹，其直接子文件夹自动成为分类；支持按文件名搜索，并为每个库维护独立的「最近使用」列表
- **多窗口与热键** — 每个库一个窗口，用全局热键开/关（冲突会标红）；按 **Ctrl+I** 可在任意位置打开设置
- **贴纸操作** — 双击复制，中键在资源管理器中定位文件，右键全尺寸预览；单元格可选显示名称 / 大小 / 文件类型标签
- **GIF 动画** — 可见时播放，滚出视野即卸载；隐藏窗口立即释放内存
- **高度可配置** — 库级覆盖全局默认值、拖动调整库顺序、托盘双击行为、开机启动
- **排序与主题** — 按名称 / 修改时间 / 大小排序，一键切换升序/降序；可在 Qt 原生样式中切换（默认 Fusion）；可选复制后保持窗口打开
- **双语界面** — English / 简体中文，默认跟随系统语言；在 设置 → Base 切换（点 *Save & Reload* 后生效）
- **热重载** — 托盘 *Rescan* 无需重启即可读取配置与贴纸库变更
- **更新检查** — 启动时或手动检查 GitHub 最新版本

## 安装

从 [Releases 页面](https://github.com/igugyj/StickersManager2/releases) 下载最新版本：

- `StickersManager_<version>.exe` — 安装程序
- `StickersManager_<version>.7z` — 便携版（解压到任意位置，配置保存在 exe 同目录）

## 项目结构

```
StickersManager/
├── CMakeLists.txt
├── resources.qrc
├── pkg.iss                # Inno Setup 安装脚本
├── assets/                # 图标、样式表、icon.rc
├── languages/             # zh_CN.ts → build/language/zh_CN.qm
├── src/
│   ├── main.cpp           # 启动骨架 → AppController
│   ├── appinfo.h          # 版本、作者、许可证、链接
│   ├── core/              # 配置、贴纸库、图片加载、缓存、输入、i18n、更新检查
│   ├── ui/                # appcontroller、mainwindow、托盘、对话框、单元格、设置页
│   └── utils/             # 日志、launcher、fsutil、i18n 绑定、键码映射
├── tests/                 # Qt Test 测试层（单元 + UI），由 CTest 驱动
├── scripts/               # 发布打包与版本校验脚本
├── docs/                  # 设计文档、中文 README（docs/README.zh.md）
└── thirdparty/
    └── stb/               # stb_image、stb_image_resize2
```

## 贴纸库结构

每个贴纸库是一个本地文件夹，**每个直接子目录就是一个分类**：

```
Stickers/
├── Cat/
│   ├── sticker1.png
│   └── sticker2.gif
├── Meme/
│   └── ...
```

- 支持的图片格式：`png, jpg, jpeg, gif, bmp, tiff, tif, webp, psd, hdr, tga, ico, svg, heic, heif, avif`
- 以 `.preview` 开头或文件名包含 `.preview.` 的文件不参与扫描、搜索与统计

## 配置

应用配置保存在 exe 同目录（相对 `[EXE_DIR]`）：

```
[EXE_DIR]/.stickersmanager/
├── config.json          # defaults{} + libraries[]（id、path、hotkey、enabled、settings{}）
├── settings.json        # doubleClickTarget、searchDelayMs、thumbnailCacheSize、
│                        # checkForUpdatesOnStartup、startWithWindows、logLevel、
│                        # openSettingsHotkey、openSettingsHotkeyEnabled、language、
│                        # theme、sortKey、sortOrder
└── recent_<md5>.json    # 每个库的最近使用记录
```

只有在设置对话框中点击「Save & Reload」时才会写入配置。唯一例外是主窗口排序工具栏：切换排序键或方向会立即保存，让偏好被所有窗口共享并在重启后保留。

## 日志

诊断日志写入**相对于工作目录**的 `log/log.log`（每次启动清空重建）。详细程度可在 设置 → Base → Logging 调整；Debug 构建同时输出到控制台。

## 构建

```bash
cd build && cmake .. -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Debug -DQT_PATH=<path-to-Qt6> && cmake --build . -- -j8
```

需要 Qt 6.10 与 C++20 工具链（MinGW 13.1 或 MSVC）。

## 测试

Debug 构建默认包含 Qt Test 测试层（`SM_TESTS`：Debug 默认 `ON`，Release 默认 `OFF`，可用 `-DSM_TESTS=ON/OFF` 覆盖）：

```bash
cd build && ctest --output-on-failure
```

覆盖配置/扫描/最近使用/图片格式/排序等逻辑，以及设置页与主窗口 UI（含主题、排序、复制后保持打开）。进程级行为（托盘、全局热键、单实例、实时换肤、资源管理器中键定位）保留在 [tests/README.md](../tests/README.md) 的手工清单中。

## 第三方库

- [Qt 6.10.1](https://www.qt.io/)
- [stb_image](https://github.com/nothings/stb)

## 致谢

- [Android.EweSticker](https://github.com/FredHappyface/Android.EweSticker) — 贴纸库组织方式的数据结构参考
- [SuzuEmojy](https://suzuemojy-share.pages.dev/) - 部分交互/功能设计的灵感来源，同时作为社区交流入口
- [MemeManager](https://github.com/shuiping233/MemeManager) — 低内存设计（滚出视野卸载动画、隐藏释放内存）与快捷键支持的灵感来源
- [Sticker Collection](https://github.com/igugyj/sticker-collection) - 精选的贴纸包合集，适合作为贴纸管理应用的贴纸来源

## 许可证

[MIT](../LICENSE)

---

> 如果这个工具对你有帮助，欢迎点个 Star！⭐
