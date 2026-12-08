#include <QtTest>

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QTemporaryDir>

#include "stickersort.h"
#include "testdir.h"

namespace
{
QString writeFile(const QString &dirPath, const QString &name, int size,
                  const QDateTime &modified)
{
    const QString path = QDir(dirPath).filePath(name);
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return {};
    f.write(QByteArray(size, 'x'));
    f.close();
    if (modified.isValid()) {
        QFile timeFile(path);
        if (timeFile.open(QIODevice::ReadWrite))
            timeFile.setFileTime(modified, QFileDevice::FileModificationTime);
    }
    return path;
}

QStringList fileNames(const QVector<QString> &paths)
{
    QStringList names;
    for (const QString &path : paths)
        names << QFileInfo(path).fileName();
    return names;
}
} // namespace

class TestSort : public QObject
{
    Q_OBJECT

private slots:
    void init();

    void parsesKeysAndOrderWithFallback();
    void nameUsesNaturalNumericOrder();
    void nameAscendingAndDescending();
    void dateSortsByModificationTime();
    void sizeSortsByFileSize();
    void tiesBreakByNameRegardlessOfDirection();
    void missingFilesDoNotCrash();

private:
    std::unique_ptr<QTemporaryDir> m_dir;
};

void TestSort::init()
{
    m_dir = makeScratchDir();
    QVERIFY(m_dir->isValid());
}

void TestSort::parsesKeysAndOrderWithFallback()
{
    QCOMPARE(stickerSortKeyFromString("name"), StickerSortKey::Name);
    QCOMPARE(stickerSortKeyFromString("DATE"), StickerSortKey::Date);
    QCOMPARE(stickerSortKeyFromString(" size "), StickerSortKey::Size);
    QCOMPARE(stickerSortKeyFromString("unknown"), StickerSortKey::Name);
    QCOMPARE(stickerSortKeyFromString(QString()), StickerSortKey::Name);

    QCOMPARE(stickerSortKeyToString(StickerSortKey::Name), QString("name"));
    QCOMPARE(stickerSortKeyToString(StickerSortKey::Date), QString("date"));
    QCOMPARE(stickerSortKeyToString(StickerSortKey::Size), QString("size"));

    QVERIFY(stickerSortAscendingFromString("asc"));
    QVERIFY(stickerSortAscendingFromString("anything"));
    QVERIFY(!stickerSortAscendingFromString("desc"));
    QVERIFY(!stickerSortAscendingFromString("DESC"));
    QCOMPARE(stickerSortOrderToString(true), QString("asc"));
    QCOMPARE(stickerSortOrderToString(false), QString("desc"));
}

void TestSort::nameUsesNaturalNumericOrder()
{
    const QString dir = m_dir->path();
    const QString a2 = writeFile(dir, "a2.png", 1, {});
    const QString a10 = writeFile(dir, "a10.png", 1, {});
    const QString a1 = writeFile(dir, "a1.png", 1, {});

    StickerSortOptions options;
    options.key = StickerSortKey::Name;
    options.ascending = true;
    QCOMPARE(fileNames(sortedStickerPaths({a10, a2, a1}, options)),
             (QStringList{"a1.png", "a2.png", "a10.png"}));
}

void TestSort::nameAscendingAndDescending()
{
    const QString dir = m_dir->path();
    const QString b = writeFile(dir, "b.png", 1, {});
    const QString a = writeFile(dir, "a.png", 1, {});
    const QString c = writeFile(dir, "c.png", 1, {});

    StickerSortOptions options;
    options.key = StickerSortKey::Name;
    options.ascending = true;
    QCOMPARE(fileNames(sortedStickerPaths({b, c, a}, options)),
             (QStringList{"a.png", "b.png", "c.png"}));

    options.ascending = false;
    QCOMPARE(fileNames(sortedStickerPaths({b, c, a}, options)),
             (QStringList{"c.png", "b.png", "a.png"}));
}

void TestSort::dateSortsByModificationTime()
{
    const QString dir = m_dir->path();
    const QDateTime base(QDate(2024, 1, 1), QTime(12, 0));
    const QString oldFile = writeFile(dir, "old.png", 1, base);
    const QString newFile = writeFile(dir, "new.png", 1, base.addDays(2));
    const QString midFile = writeFile(dir, "mid.png", 1, base.addDays(1));

    StickerSortOptions options;
    options.key = StickerSortKey::Date;
    options.ascending = true;
    QCOMPARE(fileNames(sortedStickerPaths({newFile, oldFile, midFile}, options)),
             (QStringList{"old.png", "mid.png", "new.png"}));

    options.ascending = false;
    QCOMPARE(fileNames(sortedStickerPaths({newFile, oldFile, midFile}, options)),
             (QStringList{"new.png", "mid.png", "old.png"}));
}

void TestSort::sizeSortsByFileSize()
{
    const QString dir = m_dir->path();
    const QString small = writeFile(dir, "small.png", 3, {});
    const QString large = writeFile(dir, "large.png", 30, {});
    const QString medium = writeFile(dir, "medium.png", 10, {});

    StickerSortOptions options;
    options.key = StickerSortKey::Size;
    options.ascending = true;
    QCOMPARE(fileNames(sortedStickerPaths({large, small, medium}, options)),
             (QStringList{"small.png", "medium.png", "large.png"}));

    options.ascending = false;
    QCOMPARE(fileNames(sortedStickerPaths({large, small, medium}, options)),
             (QStringList{"large.png", "medium.png", "small.png"}));
}

void TestSort::tiesBreakByNameRegardlessOfDirection()
{
    const QString dir = m_dir->path();
    // 相同大小/时间，只有名字不同
    const QString b = writeFile(dir, "b.png", 5, QDateTime(QDate(2024, 1, 1), QTime(0, 0)));
    const QString a = writeFile(dir, "a.png", 5, QDateTime(QDate(2024, 1, 1), QTime(0, 0)));

    StickerSortOptions options;
    options.key = StickerSortKey::Size;
    options.ascending = false; // 主键降序，平局仍按名称升序
    QCOMPARE(fileNames(sortedStickerPaths({b, a}, options)),
             (QStringList{"a.png", "b.png"}));

    options.key = StickerSortKey::Date;
    options.ascending = false;
    QCOMPARE(fileNames(sortedStickerPaths({b, a}, options)),
             (QStringList{"a.png", "b.png"}));
}

void TestSort::missingFilesDoNotCrash()
{
    const QString dir = m_dir->path();
    const QString existing = writeFile(dir, "exists.png", 10, {});
    const QString missing = QDir(dir).filePath("missing.png");

    StickerSortOptions options;
    options.key = StickerSortKey::Size;
    options.ascending = true;
    // 缺失文件大小记 0，排在存在的文件前；不得崩溃/丢项
    QCOMPARE(sortedStickerPaths({existing, missing}, options),
             (QVector<QString>{missing, existing}));
}

QTEST_GUILESS_MAIN(TestSort)
#include "tst_sort.moc"
