#include <QtTest>

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QTemporaryDir>

#include <memory>

#include "librarystructure.h"
#include "testdir.h"

class TestLibraryStructure : public QObject
{
    Q_OBJECT

private slots:
    void init();

    void emptyPathIsMissingFolder();
    void nonexistentPathIsMissingFolder();
    void pathIsTrimmedBeforeChecking();
    void emptyFolderHasNoCategories();
    void categoryWithoutFilesHasNoImages();
    void previewFilesAreIgnored();
    void nonImageFilesAreIgnored();
    void nestedImagesAreIgnored();
    void rootLevelImageIsNotACategory();
    void directImageIsOk();

private:
    QString mkpath(const QString &relative);
    void touch(const QString &relative);

    std::unique_ptr<QTemporaryDir> m_dir;
};

void TestLibraryStructure::init()
{
    m_dir = makeScratchDir();
    QVERIFY(m_dir->isValid());
}

QString TestLibraryStructure::mkpath(const QString &relative)
{
    const QString path = m_dir->filePath(relative);
    QDir().mkpath(path);
    return path;
}

void TestLibraryStructure::touch(const QString &relative)
{
    const QString path = m_dir->filePath(relative);
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile f(path);
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write("x");
}

void TestLibraryStructure::emptyPathIsMissingFolder()
{
    const StructureCheck r = checkLibraryStructure(QString());
    QCOMPARE(int(r.status), int(StructureStatus::MissingFolder));
    QVERIFY(r.path.isEmpty());
}

void TestLibraryStructure::nonexistentPathIsMissingFolder()
{
    const StructureCheck r = checkLibraryStructure(m_dir->filePath("does-not-exist"));
    QCOMPARE(int(r.status), int(StructureStatus::MissingFolder));
}

void TestLibraryStructure::pathIsTrimmedBeforeChecking()
{
    mkpath("lib/cat");
    touch("lib/cat/a.png");

    const StructureCheck r = checkLibraryStructure("  " + m_dir->filePath("lib") + "  ");
    QCOMPARE(int(r.status), int(StructureStatus::Ok));
    QCOMPARE(r.path, m_dir->filePath("lib"));
}

void TestLibraryStructure::emptyFolderHasNoCategories()
{
    const StructureCheck r = checkLibraryStructure(mkpath("lib"));
    QCOMPARE(int(r.status), int(StructureStatus::NoCategories));
}

void TestLibraryStructure::categoryWithoutFilesHasNoImages()
{
    mkpath("lib/empty");
    const StructureCheck r = checkLibraryStructure(m_dir->filePath("lib"));
    QCOMPARE(int(r.status), int(StructureStatus::NoImages));
}

void TestLibraryStructure::previewFilesAreIgnored()
{
    mkpath("lib/cat");
    touch("lib/cat/.preview.png");
    touch("lib/cat/a.preview.png");

    const StructureCheck r = checkLibraryStructure(m_dir->filePath("lib"));
    QCOMPARE(int(r.status), int(StructureStatus::NoImages));
}

void TestLibraryStructure::nonImageFilesAreIgnored()
{
    mkpath("lib/cat");
    touch("lib/cat/readme.txt");

    const StructureCheck r = checkLibraryStructure(m_dir->filePath("lib"));
    QCOMPARE(int(r.status), int(StructureStatus::NoImages));
}

void TestLibraryStructure::nestedImagesAreIgnored()
{
    mkpath("lib/cat/sub");
    touch("lib/cat/sub/deep.png"); // 只解析直接子目录，深层图片不算

    const StructureCheck r = checkLibraryStructure(m_dir->filePath("lib"));
    QCOMPARE(int(r.status), int(StructureStatus::NoImages));
}

void TestLibraryStructure::rootLevelImageIsNotACategory()
{
    touch("lib/a.png"); // 根目录文件不是类目
    const StructureCheck r = checkLibraryStructure(m_dir->filePath("lib"));
    QCOMPARE(int(r.status), int(StructureStatus::NoCategories));
}

void TestLibraryStructure::directImageIsOk()
{
    mkpath("lib/cat");
    touch("lib/cat/a.PNG"); // 扩展名大小写不敏感

    const StructureCheck r = checkLibraryStructure(m_dir->filePath("lib"));
    QCOMPARE(int(r.status), int(StructureStatus::Ok));
    QVERIFY(r.path.endsWith("lib"));
}

QTEST_GUILESS_MAIN(TestLibraryStructure)
#include "tst_librarystructure.moc"
