# 部署与发布最佳实践

## 构建产物位置

- 本地 Debug/Release：`build/StickersManager.exe`（MinGW Makefiles 单配置，**无** build/Release 层）
- windeployqt 自动部署：POST_BUILD 跑，Qt DLL/插件进 build/，`--translations zh_CN` 同时部署 `translations/qt_zh_CN.qm`
- 应用翻译：`translations` 目标把 `languages/zh_CN.ts` 编译到 `build/language/zh_CN.qm`（exe 构建依赖该目标）

## 本地手工打包（Inno Setup）

```powershell
# 1. 组装 release/（含 README.md + LICENSE 副本）
# 2. 清构建残留
python scripts/clean_release.py
# 3. 编译安装包（版本以 CHANGELOG.md 顶部为单源，check_version.ps1 会校验 pkg.iss/appinfo.h 一致）
"D:\Program Files\Inno Setup 7\ISCC.exe" /DMyAppVersion=2.12.0 pkg.iss
```

- pkg.iss 内路径**相对脚本目录**：LICENSE、README.md、assets/st.ico，OutputDir=.
- 产物：`StickersManager_<ver>.exe`（仓库根，gitignored）
- 开始菜单快捷方式总是创建；桌面图标默认不勾选（Task）

## CI 发布（.github/workflows/release.yml）

- 手动 `workflow_dispatch` 触发
- Qt 6.10.1 win64_mingw（jurplel/install-qt-action@v4），**Qt-bundled 工具链** `tools_mingw1310,qt.tools.win64_mingw1310`（MinGW 13.1.0，ABI 必须匹配 Qt 包）
- 关键点：
  - Qt 根 env 变量是 `QT_ROOT_DIR`（v4.3.1 不再设 `Qt6_DIR`）
  - 配置传 `-DQT_PATH=${{ env.Qt6_DIR }}`（workflow 内映射）
  - Configure/Build 步骤 PATH 前置 `$env:QT_ROOT_DIR\bin` + mingw bin（windeployqt 需要 objdump）
  - "Assemble Release directory" 步骤：滤掉 CMakeCache/cmake_install/Makefile/CMakeFiles，其余移入 `build/Release/`（上传路径保持 build/Release）；`language/` 与 `translations/` 随目录整体带走，pkg.iss 的 `release\*` 递归打包
  - "Clean release payload" 步骤：紧接组装调用 `python scripts/clean_release.py --dir build/Release`，与本地共用同一套规则（清 `*autogen` / `*tmp` / `.qt` / `CTestTestfile.cmake` 等残留；删除失败或清理后仍有命中项即非零退出，阻断上传/打包）
  - 7z portable + Inno 安装包 + release notes
- 版本单源：`CHANGELOG.md` 顶部 `# Changelog — vA → vB`；`scripts/check_version.ps1` 校验 `src/appinfo.h` 与 `pkg.iss` 与之一致（不一致即 throw）并输出 `version=`/`tag=`；CI "Check & parse version" 步骤与 `make_release_notes.ps1` 都调用它；`scripts/make_release_notes.ps1` 据 CHANGELOG 生成 release_notes.md
- 安装包：CI 用 `choco install innosetup`，ISCC.exe 动态定位（PATH → Program Files (x86)/Inno Setup 6 → Program Files/Inno Setup 6 → Program Files/Inno Setup 7）
- 自动打 tag `vX.Y.Z`，传 GitHub Release

## 版本流程

1. `CHANGELOG.md` 顶部改版本段 `# Changelog — vA → vB (yyyy-mm-dd)`（**单源**）
2. 同步 `src/appinfo.h:7`（`"vX.Y.Z"` 带 v）与 `pkg.iss` `MyAppVersion`（不带 v）—— 不同步会被 `scripts/check_version.ps1` 拦下
3. 跑 `scripts/make_release_notes.ps1`（内含校验）→ CI dispatch 或本地 iscc 打包
4. 产物 gitignored，不提交

## 违例与后果

- 上传路径假设 build/Release 存在 → MinGW 单配置无此层，必须走组装步骤
- MinGW 版本与 Qt 不匹配 → 链接/运行 ABI 错误；CI 用 Qt-bundled 工具链规避
