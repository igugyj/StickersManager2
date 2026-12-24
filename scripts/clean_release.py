#!/usr/bin/env python3
"""
Clean build artifacts from release/ directory (or the directory given by --dir).
Edit the CONFIG section below to customize rules.
Used by local manual packaging and by CI (build job, --dir build/Release).
"""

import argparse
import shutil
import sys
from pathlib import Path

# ============================================================
# CONFIG — 编辑此处自定义清理规则
# ============================================================

RELEASE_DIR = Path(__file__).resolve().parent.parent / "release"

# False = 仅预览（dry-run），True = 执行删除
RUN = True

# 要删除的目录（glob 模式）
DIRS = [
    ".cmake",
    "*autogen",
    ".qt",
    "CMakeFiles",
    "log",
    ".stickersmanager",
    ".lupdate",
    "v1",
    "*tmp",
]

# 要删除的文件（glob 模式）
FILES = [
    "*.json",
    "*.a",
    "cmake_install.cmake",
    "CMakeCache.txt",
    "compile_commands.json",
    "Makefile",
    "CTestTestfile.cmake",
    "qrc_Resource.cpp",
    "Resource.qrc.depends",
    "*.qm",
    "*.h",
]

# 用户自定义规则（追加到此列表即可）
EXTRA_DIRS = []
EXTRA_FILES = []

# ============================================================
# 清理逻辑
# ============================================================


def fmt_size(size: int) -> str:
    if size < 1024:
        return f"{size} B"
    elif size < 1024 * 1024:
        return f"{size / 1024:.1f} KB"
    else:
        return f"{size / 1024 / 1024:.1f} MB"


def calc_dir_size(path: Path) -> int:
    total = 0
    for f in path.rglob("*"):
        if f.is_file():
            total += f.stat().st_size
    return total


def parse_args(argv=None):
    parser = argparse.ArgumentParser(description="删除发布目录中的构建残留")
    parser.add_argument(
        "--dir",
        dest="target",
        type=Path,
        default=None,
        metavar="PATH",
        help=f"待清理目录（默认：{RELEASE_DIR}）",
    )
    parser.add_argument("--dry-run", action="store_true", help="仅预览，不实际删除")
    return parser.parse_args(argv)


def has_matches(target: Path, dir_patterns, file_patterns):
    for pattern in dir_patterns:
        if any(e.is_dir() for e in target.glob(pattern)):
            return True
    for pattern in file_patterns:
        if any(e.is_file() for e in target.glob(pattern)):
            return True
    return False


def main(argv=None) -> int:
    args = parse_args(argv)
    target = (args.target or RELEASE_DIR).resolve()
    run = RUN and not args.dry_run

    if not target.is_dir():
        print(f"[ERROR] directory not found: {target}")
        return 1

    mode = "DELETE" if run else "DRY-RUN"
    print(f"[{mode}] Cleaning: {target}")
    print()

    all_dirs = DIRS + EXTRA_DIRS
    all_files = FILES + EXTRA_FILES

    total_saved = 0
    total_items = 0
    errors = []

    # 清理目录
    for pattern in all_dirs:
        for entry in sorted(target.glob(pattern)):
            if not entry.is_dir():
                continue
            size = calc_dir_size(entry)
            if run:
                try:
                    shutil.rmtree(entry)
                except OSError as exc:
                    errors.append(f"failed to remove directory {entry}: {exc}")
                    continue
            total_saved += size
            total_items += 1
            print(f"  [dir]  {entry.name}  ({fmt_size(size)})")

    # 清理文件
    for pattern in all_files:
        for entry in sorted(target.glob(pattern)):
            if not entry.is_file():
                continue
            size = entry.stat().st_size
            if run:
                try:
                    entry.unlink(missing_ok=True)
                except OSError as exc:
                    errors.append(f"failed to remove file {entry}: {exc}")
                    continue
            total_saved += size
            total_items += 1
            print(f"  [file] {entry.name}  ({fmt_size(size)})")

    print()

    # 删除后复查：不应再有命中规则的残留（失败则非零退出，CI 据此阻断）
    if run and has_matches(target, all_dirs, all_files):
        for pattern in all_dirs:
            for entry in sorted(target.glob(pattern)):
                if entry.is_dir():
                    errors.append(f"leftover directory: {entry}")
                    print(f"  [LEFTOVER] {entry.name}")
        for pattern in all_files:
            for entry in sorted(target.glob(pattern)):
                if entry.is_file():
                    errors.append(f"leftover file: {entry}")
                    print(f"  [LEFTOVER] {entry.name}")
        print()

    if total_items == 0:
        print("Nothing to clean.")
    else:
        verb = "Deleted" if run else "Would delete"
        print(f"{verb} {total_items} items, freed {fmt_size(total_saved)}.")

    if errors:
        print()
        for msg in errors:
            print(f"[ERROR] {msg}")
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
