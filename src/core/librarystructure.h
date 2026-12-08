#ifndef LIBRARYSTRUCTURE_H
#define LIBRARYSTRUCTURE_H

#include <QString>

// 卡片结构检查结果：路径无效/无类目/无图片时卡片挂黄字提示。
// 只保存枚举状态，提示文案在 UI 线程按当前语言渲染（语言切换可重绘）。
enum class StructureStatus {
    Ok,
    MissingFolder,
    NoCategories,
    NoImages,
};

struct StructureCheck {
    QString path;     // 检查时的路径（finished 里比对，防过期结果）
    StructureStatus status = StructureStatus::Ok; // Ok = 结构正常（不显示提示）
};

// 结构检查：库路径能否被 scanLibrary 解析出内容。
// 判定口径：0 个直接子目录，或直接子目录里没有支持格式的图片
// （图片埋在更深层目录 = 直接子目录里没有，同样命中；扫描只解析到直接子目录）。
StructureCheck checkLibraryStructure(const QString &libPath);

#endif // LIBRARYSTRUCTURE_H
