#include "librarystructure.h"

#include "fsutil.hpp"
#include "imageloader.h"

#include <QDir>
#include <QFileInfo>

StructureCheck checkLibraryStructure(const QString &libPath)
{
    StructureCheck r;
    r.path = libPath.trimmed();
    const QDir root(r.path);
    if (r.path.isEmpty() || !root.exists()) {
        r.status = StructureStatus::MissingFolder;
        return r;
    }
    // 与 StickerLibrary::scanLibrary 完全一致的类目枚举：只取直接子目录（不含隐藏）
    const QStringList categoryDirs = root.entryList(QDir::Dirs | QDir::NoDotAndDotDot);
    if (categoryDirs.isEmpty()) {
        r.status = StructureStatus::NoCategories;
        return r;
    }
    bool hasImage = false;
    for (const QString &name : categoryDirs) {
        const auto files = QDir(r.path + '/' + name).entryInfoList(QDir::Files);
        for (const QFileInfo &fi : files) {
            if (isPreviewFile(fi.fileName()))
                continue;
            if (ImageLoader::isFormatSupported(fi.absoluteFilePath())) {
                hasImage = true;
                break;
            }
        }
        if (hasImage)
            break;
    }
    if (!hasImage) {
        r.status = StructureStatus::NoImages;
        return r;
    }
    return r; // Ok = 结构正常
}
