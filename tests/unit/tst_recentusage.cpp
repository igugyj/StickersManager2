#include <QtTest>

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>

#include <memory>

#include "recentusage.h"
#include "testdir.h"

class TestRecentUsage : public QObject
{
    Q_OBJECT

private slots:
    void init();

    void recordWritesHashedFile();
    void recordMovesToFrontAndDedupes();
    void limitCapsDisplayedPaths();
    void limitIsAtLeastOne();
    void storageKeepsAtMost100Entries();
    void loadSortsByTimeDescending();
    void loadPrunesMissingFiles();
    void loadIgnoresMalformedFile();
    void clearRemovesFile();
    void emptyLibraryWritesNothing();
    void recordIgnoresMissingFile();

private:
    QString makeFile(const QString &relative);
    QString recentFile() const;
    QJsonArray storedEntries() const;

    std::unique_ptr<QTemporaryDir> m_config;
    std::unique_ptr<QTemporaryDir> m_lib;
};

void TestRecentUsage::init()
{
    m_config = makeScratchDir();
    m_lib = makeScratchDir();
    QVERIFY(m_config->isValid());
    QVERIFY(m_lib->isValid());
}

QString TestRecentUsage::makeFile(const QString &relative)
{
    const QString path = m_lib->filePath(relative);
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly))
        return {};
    f.write("x");
    f.close();
    return path;
}

QString TestRecentUsage::recentFile() const
{
    const QString hash = QCryptographicHash::hash(
        m_lib->path().toUtf8(), QCryptographicHash::Md5).toHex();
    return QDir(m_config->path()).filePath("recent_" + hash + ".json");
}

QJsonArray TestRecentUsage::storedEntries() const
{
    QFile f(recentFile());
    if (!f.open(QIODevice::ReadOnly))
        return {};
    return QJsonDocument::fromJson(f.readAll()).object().value("entries").toArray();
}

void TestRecentUsage::recordWritesHashedFile()
{
    RecentUsageStore store;
    store.load(m_lib->path(), m_config->path());

    const QString file = makeFile("cat/a.png");
    store.recordUse(file);

    QVERIFY(QFile::exists(recentFile()));
    QCOMPARE(store.paths().size(), 1);
    QCOMPARE(store.paths().first(), file);
}

void TestRecentUsage::recordMovesToFrontAndDedupes()
{
    RecentUsageStore store;
    store.load(m_lib->path(), m_config->path());

    const QString a = makeFile("cat/a.png");
    const QString b = makeFile("cat/b.png");
    const QString c = makeFile("cat/c.png");

    store.recordUse(a);
    QTest::qSleep(2);
    store.recordUse(b);
    QTest::qSleep(2);
    store.recordUse(c);

    auto paths = store.paths();
    QCOMPARE(paths.size(), 3);
    QCOMPARE(paths[0], c);
    QCOMPARE(paths[1], b);
    QCOMPARE(paths[2], a);

    // 再次使用 a：去重置顶，不产生重复条目
    QTest::qSleep(2);
    store.recordUse(a);
    paths = store.paths();
    QCOMPARE(paths.size(), 3);
    QCOMPARE(paths[0], a);
    QCOMPARE(paths[1], c);
    QCOMPARE(storedEntries().size(), 3);
}

void TestRecentUsage::limitCapsDisplayedPaths()
{
    RecentUsageStore store;
    store.load(m_lib->path(), m_config->path());
    store.setLimit(2);

    store.recordUse(makeFile("cat/a.png"));
    QTest::qSleep(2);
    store.recordUse(makeFile("cat/b.png"));
    QTest::qSleep(2);
    store.recordUse(makeFile("cat/c.png"));

    QCOMPARE(store.paths().size(), 2);
    QCOMPARE(storedEntries().size(), 3); // 截断只在显示层，落盘仍保留
}

void TestRecentUsage::limitIsAtLeastOne()
{
    RecentUsageStore store;
    store.load(m_lib->path(), m_config->path());
    store.setLimit(0); // qMax(1, limit)

    store.recordUse(makeFile("cat/a.png"));
    QTest::qSleep(2);
    store.recordUse(makeFile("cat/b.png"));

    QCOMPARE(store.paths().size(), 1);
}

void TestRecentUsage::storageKeepsAtMost100Entries()
{
    RecentUsageStore store;
    store.load(m_lib->path(), m_config->path());

    for (int i = 0; i < 105; ++i) {
        store.recordUse(makeFile(QString("cat/%1.png").arg(i, 3, 10, QChar('0'))));
        QTest::qSleep(1);
    }

    QCOMPARE(storedEntries().size(), 100);
    QCOMPARE(store.paths().size(), 100);

    // 新实例从磁盘读回也保持上限
    RecentUsageStore reloaded;
    reloaded.load(m_lib->path(), m_config->path());
    QCOMPARE(reloaded.paths().size(), 100);
}

void TestRecentUsage::loadSortsByTimeDescending()
{
    const QString older = makeFile("cat/old.png");
    const QString newest = makeFile("cat/new.png");
    const QString middle = makeFile("cat/mid.png");

    QJsonArray entries;
    entries.append(QJsonObject{{"path", older}, {"time", 10}});
    entries.append(QJsonObject{{"path", newest}, {"time", 30}});
    entries.append(QJsonObject{{"path", middle}, {"time", 20}});

    QDir().mkpath(m_config->path());
    QFile f(recentFile());
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write(QJsonDocument(QJsonObject{{"entries", entries}}).toJson());
    f.close();

    RecentUsageStore store;
    store.load(m_lib->path(), m_config->path());

    const auto paths = store.paths();
    QCOMPARE(paths.size(), 3);
    QCOMPARE(paths[0], newest);
    QCOMPARE(paths[1], middle);
    QCOMPARE(paths[2], older);
}

void TestRecentUsage::loadPrunesMissingFiles()
{
    const QString existing = makeFile("cat/a.png");
    const QString missing = QDir(m_lib->path()).filePath("cat/gone.png");

    QJsonArray entries;
    entries.append(QJsonObject{{"path", existing}, {"time", 2}});
    entries.append(QJsonObject{{"path", missing}, {"time", 1}});

    QDir().mkpath(m_config->path());
    QFile f(recentFile());
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write(QJsonDocument(QJsonObject{{"entries", entries}}).toJson());
    f.close();

    RecentUsageStore store;
    store.load(m_lib->path(), m_config->path());

    const auto paths = store.paths();
    QCOMPARE(paths.size(), 1);
    QCOMPARE(paths.first(), existing);
}

void TestRecentUsage::loadIgnoresMalformedFile()
{
    QDir().mkpath(m_config->path());
    QFile f(recentFile());
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write("{not json");
    f.close();

    RecentUsageStore store;
    store.load(m_lib->path(), m_config->path());

    QVERIFY(store.paths().isEmpty());
}

void TestRecentUsage::clearRemovesFile()
{
    RecentUsageStore store;
    store.load(m_lib->path(), m_config->path());
    store.recordUse(makeFile("cat/a.png"));
    QVERIFY(QFile::exists(recentFile()));

    store.clear();

    QVERIFY(!QFile::exists(recentFile()));
    QVERIFY(store.paths().isEmpty());
}

void TestRecentUsage::emptyLibraryWritesNothing()
{
    RecentUsageStore store;
    store.load(QString(), m_config->path());
    store.recordUse(makeFile("cat/a.png"));

    QVERIFY(QDir(m_config->path()).entryList({"recent_*.json"}, QDir::Files).isEmpty());
    QVERIFY(store.paths().isEmpty());
}

void TestRecentUsage::recordIgnoresMissingFile()
{
    RecentUsageStore store;
    store.load(m_lib->path(), m_config->path());
    store.recordUse(QDir(m_lib->path()).filePath("cat/missing.png"));

    QVERIFY(store.paths().isEmpty());
    QVERIFY(!QFile::exists(recentFile()));
}

QTEST_GUILESS_MAIN(TestRecentUsage)
#include "tst_recentusage.moc"
