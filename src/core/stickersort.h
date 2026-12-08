#pragma once

#include <QString>
#include <QVector>

// 贴纸列表排序（纯逻辑，不依赖 UI/ConfigManager，便于单测）。
enum class StickerSortKey
{
    Name,
    Date,
    Size,
};

struct StickerSortOptions
{
    StickerSortKey key = StickerSortKey::Name;
    bool ascending = true;
};

// settings.json 字符串 ↔ 枚举：未知值分别回退 name / asc。
StickerSortKey stickerSortKeyFromString(const QString &value);
QString stickerSortKeyToString(StickerSortKey key);
bool stickerSortAscendingFromString(const QString &value);
QString stickerSortOrderToString(bool ascending);

// 返回排序后的新列表（不修改入参）。规则：
// - Name: QCollator（数字感知 + 大小写不敏感），平局按完整路径升序
// - Date: QFileInfo::lastModified()，缺失/无效记 0
// - Size: QFileInfo::size()，缺失记 0
// Date/Size 的平局永远按名称升序（不随升降翻转），保证结果确定。
QVector<QString> sortedStickerPaths(const QVector<QString> &paths,
                                    const StickerSortOptions &options);
