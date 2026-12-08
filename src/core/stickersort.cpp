#include "stickersort.h"

#include <QCollator>
#include <QDateTime>
#include <QFileInfo>
#include <algorithm>

namespace
{
struct SortEntry
{
    QString path;
    QString fileName;
    qint64 modified = 0;
    qint64 size = 0;
};

int pathCompare(const SortEntry &a, const SortEntry &b)
{
    int cmp = a.path.compare(b.path, Qt::CaseInsensitive);
    if (cmp == 0)
        cmp = a.path.compare(b.path, Qt::CaseSensitive);
    return cmp;
}

int nameCompare(QCollator &collator, const SortEntry &a, const SortEntry &b)
{
    const int cmp = collator.compare(a.fileName, b.fileName);
    return cmp != 0 ? cmp : pathCompare(a, b);
}
} // namespace

StickerSortKey stickerSortKeyFromString(const QString &value)
{
    const QString key = value.trimmed().toLower();
    if (key == QLatin1String("date"))
        return StickerSortKey::Date;
    if (key == QLatin1String("size"))
        return StickerSortKey::Size;
    return StickerSortKey::Name;
}

QString stickerSortKeyToString(StickerSortKey key)
{
    switch (key) {
    case StickerSortKey::Date:
        return QStringLiteral("date");
    case StickerSortKey::Size:
        return QStringLiteral("size");
    case StickerSortKey::Name:
        break;
    }
    return QStringLiteral("name");
}

bool stickerSortAscendingFromString(const QString &value)
{
    return value.trimmed().compare(QLatin1String("desc"), Qt::CaseInsensitive) != 0;
}

QString stickerSortOrderToString(bool ascending)
{
    return ascending ? QStringLiteral("asc") : QStringLiteral("desc");
}

QVector<QString> sortedStickerPaths(const QVector<QString> &paths,
                                    const StickerSortOptions &options)
{
    QVector<SortEntry> entries;
    entries.reserve(paths.size());
    for (const QString &path : paths) {
        const QFileInfo fi(path);
        SortEntry entry;
        entry.path = path;
        entry.fileName = fi.fileName();
        entry.modified = fi.lastModified().isValid()
                             ? fi.lastModified().toMSecsSinceEpoch()
                             : 0;
        entry.size = fi.exists() ? fi.size() : 0;
        entries.append(entry);
    }

    QCollator collator;
    collator.setNumericMode(true);
    collator.setCaseSensitivity(Qt::CaseInsensitive);

    std::stable_sort(entries.begin(), entries.end(),
                     [&](const SortEntry &a, const SortEntry &b) {
        int primary = 0;
        switch (options.key) {
        case StickerSortKey::Date:
            primary = a.modified < b.modified ? -1 : (a.modified > b.modified ? 1 : 0);
            break;
        case StickerSortKey::Size:
            primary = a.size < b.size ? -1 : (a.size > b.size ? 1 : 0);
            break;
        case StickerSortKey::Name:
            primary = collator.compare(a.fileName, b.fileName);
            break;
        }

        if (primary != 0)
            return options.ascending ? primary < 0 : primary > 0;

        // 平局（含 Name 的大小写/路径等价）永远按名称升序，保证确定性。
        return nameCompare(collator, a, b) < 0;
    });

    QVector<QString> result;
    result.reserve(entries.size());
    for (const SortEntry &entry : entries)
        result.append(entry.path);
    return result;
}
