#include <QtTest>

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QMap>
#include <QStringList>
#include <QTemporaryDir>

#include <memory>

#include "fsutil.hpp"
#include "testdir.h"

class TestFsutil : public QObject
{
    Q_OBJECT

private slots:
    void init();

    void formatBytesBoundaries();
    void formatFileTypeFallsBackToSuffix();
    void isPreviewFilePatterns();
    void forEachStickerFileIsNonRecursiveAndSkipsPreviews();
    void dirSizeCountsRecursively();

private:
    QString writeFile(const QString &relative, int bytes);

    std::unique_ptr<QTemporaryDir> m_dir;
};

void TestFsutil::init()
{
    m_dir = makeScratchDir();
    QVERIFY(m_dir->isValid());
}

QString TestFsutil::writeFile(const QString &relative, int bytes)
{
    const QString path = m_dir->filePath(relative);
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly))
        return {};
    f.write(QByteArray(bytes, 'x'));
    f.close();
    return path;
}

void TestFsutil::formatBytesBoundaries()
{
    QCOMPARE(formatBytes(0), QString("0 B"));
    QCOMPARE(formatBytes(1), QString("1 B"));
    QCOMPARE(formatBytes(1023), QString("1023 B"));
    QCOMPARE(formatBytes(1024), QString("1.0 KB"));
    QCOMPARE(formatBytes(1536), QString("1.5 KB"));
    QCOMPARE(formatBytes(1024 * 1024), QString("1.0 MB"));
    QCOMPARE(formatBytes(qint64(1024) * 1024 * 1024), QString("1.00 GB"));
}

void TestFsutil::formatFileTypeFallsBackToSuffix()
{
    // 内容不是有效图片 → QImageReader::format() 为空 → 扩展名大写兜底
    const QString path = writeFile("cat/note.webp", 4);
    QCOMPARE(formatFileType(path), QString("WEBP"));
    QCOMPARE(formatFileType(m_dir->filePath("cat/missing.PNG")), QString("PNG"));
}

void TestFsutil::isPreviewFilePatterns()
{
    QVERIFY(isPreviewFile(".preview.png"));
    QVERIFY(isPreviewFile("a.preview.png"));
    QVERIFY(isPreviewFile(".preview"));
    QVERIFY(!isPreviewFile("preview.png"));
    QVERIFY(!isPreviewFile("a.preview"));
    QVERIFY(!isPreviewFile("a.png"));
}

void TestFsutil::forEachStickerFileIsNonRecursiveAndSkipsPreviews()
{
    writeFile("root.png", 3);
    writeFile("cat1/a.png", 3);
    writeFile("cat1/note.txt", 4);
    writeFile("cat1/.preview.png", 5);
    writeFile("cat1/b.preview.png", 5);
    writeFile("cat1/sub/deep.png", 6);
    writeFile("cat2/c.gif", 7);

    QMap<QString, QStringList> seen;
    forEachStickerFile(m_dir->path(), [&seen](const QString &category, const QFileInfo &fi) {
        seen[category] << fi.fileName();
    });

    QCOMPARE(seen.keys().size(), 2);
    QVERIFY(seen.contains("cat1"));
    QVERIFY(seen.contains("cat2"));

    const QStringList cat1 = seen.value("cat1");
    QCOMPARE(cat1.size(), 2);
    QVERIFY(cat1.contains("a.png"));
    QVERIFY(cat1.contains("note.txt"));
    QVERIFY(!cat1.contains(".preview.png"));
    QVERIFY(!cat1.contains("b.preview.png"));
    QVERIFY(!cat1.contains("deep.png"));

    // 根目录文件不属于任何类目
    QVERIFY(!seen.contains(""));
    QCOMPARE(seen.value("cat2"), QStringList{"c.gif"});
}

void TestFsutil::dirSizeCountsRecursively()
{
    writeFile("root.png", 3);
    writeFile("cat/a.png", 3);
    writeFile("cat/sub/deep.png", 5);

    QCOMPARE(dirSize(m_dir->path()), qint64(11));
}

QTEST_GUILESS_MAIN(TestFsutil)
#include "tst_fsutil.moc"
