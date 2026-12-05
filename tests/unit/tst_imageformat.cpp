#include <QtTest>

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QTemporaryDir>

#include <memory>

#include "imageloader.h"
#include "testdir.h"

namespace {

// 1x1 透明 PNG（内嵌字节，避免依赖 imageformats 插件）
QByteArray tinyPng()
{
    return QByteArray::fromBase64(
        "iVBORw0KGgoAAAANSUhEUgAAAAEAAAABCAYAAAAfFcSJAAAADUlEQVR42mP8z8BQDwAEhQGAhKmMIQAAAABJRU5ErkJggg==");
}

} // namespace

class TestImageFormat : public QObject
{
    Q_OBJECT

private slots:
    void init();

    void supportedExtensionsAreCaseInsensitive();
    void unsupportedExtensionsAreRejected();
    void supportedExtensionListMatchesDetection();
    void gifIsAlwaysAnimated();
    void invalidStaticFileIsNotAnimated();
    void loadMissingFileReturnsNull();
    void loadPngBytesSucceeds();
    void loadImageScaledFallsBackForEmptyTarget();

private:
    QString writeFile(const QString &relative, const QByteArray &data);

    std::unique_ptr<QTemporaryDir> m_dir;
};

void TestImageFormat::init()
{
    m_dir = makeScratchDir();
    QVERIFY(m_dir->isValid());
}

QString TestImageFormat::writeFile(const QString &relative, const QByteArray &data)
{
    const QString path = m_dir->filePath(relative);
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly))
        return {};
    f.write(data);
    f.close();
    return path;
}

void TestImageFormat::supportedExtensionsAreCaseInsensitive()
{
    for (const QString &ext : ImageLoader::getSupportedExtensions()) {
        QVERIFY2(ImageLoader::isFormatSupported("sticker." + ext),
                 qPrintable("lowercase rejected: " + ext));
        QVERIFY2(ImageLoader::isFormatSupported("sticker." + ext.toUpper()),
                 qPrintable("uppercase rejected: " + ext));
    }
}

void TestImageFormat::unsupportedExtensionsAreRejected()
{
    QVERIFY(!ImageLoader::isFormatSupported("notes.txt"));
    QVERIFY(!ImageLoader::isFormatSupported("README"));
    QVERIFY(!ImageLoader::isFormatSupported("archive.png.exe"));
    QVERIFY(!ImageLoader::isFormatSupported(QString()));
}

void TestImageFormat::supportedExtensionListMatchesDetection()
{
    const QStringList exts = ImageLoader::getSupportedExtensions();
    QCOMPARE(exts.size(), 16);
    QSet<QString> unique;
    for (const QString &ext : exts)
        unique.insert(ext);
    QCOMPARE(unique.size(), exts.size()); // 无重复

    const QStringList expected = {"png", "jpg", "jpeg", "gif", "bmp", "tiff",
                                  "tif", "webp", "psd", "hdr", "tga", "ico",
                                  "svg", "heic", "heif", "avif"};
    for (const QString &ext : expected)
        QVERIFY2(exts.contains(ext), qPrintable("missing extension: " + ext));
}

void TestImageFormat::gifIsAlwaysAnimated()
{
    // GIF 按扩展名直接判定，不读内容
    const QString path = writeFile("cat/anim.gif", "not a real gif");
    QVERIFY(ImageLoader::isAnimated(path));
    QVERIFY(ImageLoader::isAnimated(path)); // 缓存命中路径
}

void TestImageFormat::invalidStaticFileIsNotAnimated()
{
    const QString path = writeFile("cat/broken.png", "not a real png");
    QVERIFY(!ImageLoader::isAnimated(path));
    QVERIFY(!ImageLoader::isAnimated(path));
}

void TestImageFormat::loadMissingFileReturnsNull()
{
    QVERIFY(ImageLoader::loadImage(m_dir->filePath("missing.png")).isNull());
}

void TestImageFormat::loadPngBytesSucceeds()
{
    const QString path = writeFile("cat/ok.png", tinyPng());
    const QImage image = ImageLoader::loadImage(path);
    QVERIFY(!image.isNull());
    QCOMPARE(image.size(), QSize(1, 1));
}

void TestImageFormat::loadImageScaledFallsBackForEmptyTarget()
{
    const QString path = writeFile("cat/ok.png", tinyPng());
    const QImage image = ImageLoader::loadImageScaled(path, QSize());
    QVERIFY(!image.isNull());
    QCOMPARE(image.size(), QSize(1, 1));
}

QTEST_GUILESS_MAIN(TestImageFormat)
#include "tst_imageformat.moc"
