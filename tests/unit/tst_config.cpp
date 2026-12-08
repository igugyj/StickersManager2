#include <QtTest>

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>

#include <memory>

#include "configmanager.h"
#include "testdir.h"

namespace {

void writeFile(const QString &path, const QByteArray &data)
{
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return;
    f.write(data);
}

QByteArray readFile(const QString &path)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        return {};
    return f.readAll();
}

QJsonObject uiOverride(const LibraryConfig &lib)
{
    return lib.settings.value("ui").toObject();
}

} // namespace

class TestConfig : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void defaultsWithNoFiles();
    void mergeDefaultsFillsMissingAndCorruptKeysInMemoryOnly();
    void librariesWithoutIdUseArrayPosition();
    void librariesSortedById();
    void addLibraryUsesMaxIdPlusOne();
    void addLibraryRejectsDuplicateCanonicalPath();
    void addLibraryReplacesSameIdInPlace();
    void addLibrarySameIdRejectsPathOfAnotherLibrary();
    void addLibraryWithoutExistingFolderIsAppended();
    void effectiveValuesUseLibraryThenDefault();
    void explicitZeroOverrideIsReturned();
    void effectiveThumbnailCacheSizeIsGlobal();
    void keepOpenAfterCopyDefaultsFalseAndOverridesPerLibrary();
    void sortSettersEmitOnlyOnChange();
    void settingsRoundTrip();
    void clearingLogLevelAndLanguageRemovesKeys();

private:
    QString configPath() const { return m_dir->filePath("config.json"); }
    QString settingsPath() const { return m_dir->filePath("settings.json"); }
    QString makeDir(const QString &name);
    LibraryConfig library(const QString &path, const QString &hotkey, int id) const;

    std::unique_ptr<QTemporaryDir> m_dir;
};

void TestConfig::init()
{
    m_dir = makeScratchDir();
    QVERIFY(m_dir->isValid());
}

QString TestConfig::makeDir(const QString &name)
{
    const QString path = m_dir->filePath(name);
    QDir().mkpath(path);
    return QDir(path).canonicalPath();
}

LibraryConfig TestConfig::library(const QString &path, const QString &hotkey, int id) const
{
    LibraryConfig lib(path, hotkey, true);
    lib.id = id;
    return lib;
}

void TestConfig::defaultsWithNoFiles()
{
    ConfigManager cfg(m_dir->path());

    // config.json 默认值（hardDefaults 单一来源）
    QCOMPARE(cfg.getWindowSize(), QSize(540, 430));
    QCOMPARE(cfg.getWindowPosition(), QPoint(900, 50));
    QVERIFY(cfg.getDefaultAlwaysOnTop());
    QCOMPARE(cfg.getCategoryButtonSize(), 90);
    QCOMPARE(cfg.getGridCellSize(), 120);
    QCOMPARE(cfg.getGridColumns(), 3);
    QCOMPARE(cfg.getRecentLimit(), 100);
    QVERIFY(cfg.recentEnabled());
    QVERIFY(cfg.copyOnDoubleClick());
    QVERIFY(cfg.highlightOnClick());
    QVERIFY(!cfg.animateThumbnails());
    QVERIFY(cfg.animatePreview());
    QVERIFY(cfg.showFileTypeTag());
    QVERIFY(cfg.showStickerName());
    QVERIFY(cfg.showStickerSize());
    QVERIFY(cfg.showCategoryName());
    QVERIFY(cfg.showCategoryCount());
    QCOMPARE(cfg.getLibraries().size(), 0);

    // settings.json 默认值
    QCOMPARE(cfg.getDoubleClickTarget(), QString("settings"));
    QCOMPARE(cfg.getSearchDelayMs(), 300);
    QCOMPARE(cfg.getThumbnailCacheSize(), 200);
    QVERIFY(cfg.getCheckForUpdatesOnStartup());
    QVERIFY(!cfg.getStartWithWindows());
    QCOMPARE(cfg.getLogLevel(), QString());
    QCOMPARE(cfg.getLanguage(), QString());
    QCOMPARE(cfg.getOpenSettingsHotkey(), QString("Ctrl+I"));
    QVERIFY(cfg.getOpenSettingsHotkeyEnabled());
    QCOMPARE(cfg.getTheme(), QString("Fusion"));
    QCOMPARE(cfg.getSortKey(), QString("name"));
    QCOMPARE(cfg.getSortOrder(), QString("asc"));
    QVERIFY(!cfg.getDefaultKeepOpenAfterCopy());
}

void TestConfig::mergeDefaultsFillsMissingAndCorruptKeysInMemoryOnly()
{
    const QByteArray original =
        R"({"default":{"ui":{"gridCellSize":"oops","gridColumns":4},)"
        R"("behavior":{"showStickerName":false}},"libraries":[]})";
    writeFile(configPath(), original);

    ConfigManager cfg(m_dir->path());

    QCOMPARE(cfg.getGridCellSize(), 120);   // 类型损坏 → hardDefaults
    QCOMPARE(cfg.getGridColumns(), 4);      // 合法用户值保留
    QVERIFY(!cfg.showStickerName());        // 合法用户值保留
    QVERIFY(cfg.showStickerSize());         // 缺失键 → hardDefaults

    const QJsonObject ui = cfg.config().value("default").toObject().value("ui").toObject();
    QVERIFY(ui.value("gridCellSize").isDouble());

    // 合并只发生在内存里，磁盘文件保持原样（不自动写回）
    QCOMPARE(readFile(configPath()), original);
}

void TestConfig::librariesWithoutIdUseArrayPosition()
{
    writeFile(configPath(),
              R"({"libraries":[{"path":"A","hotkey":"Ctrl+1"},{"path":"B","hotkey":"Ctrl+2"}]})");

    ConfigManager cfg(m_dir->path());
    const auto libs = cfg.getLibraries();

    QCOMPARE(libs.size(), 2);
    QCOMPARE(libs[0].id, 0);
    QCOMPARE(libs[0].path, QString("A"));
    QCOMPARE(libs[1].id, 1);
    QCOMPARE(libs[1].path, QString("B"));
}

void TestConfig::librariesSortedById()
{
    writeFile(configPath(),
              R"({"libraries":[{"id":2,"path":"B","hotkey":"Ctrl+2"},)"
              R"({"id":0,"path":"A","hotkey":"Ctrl+1"}]})");

    ConfigManager cfg(m_dir->path());
    const auto libs = cfg.getLibraries();

    QCOMPARE(libs.size(), 2);
    QCOMPARE(libs[0].id, 0);
    QCOMPARE(libs[0].path, QString("A"));
    QCOMPARE(libs[1].id, 2);
    QCOMPARE(libs[1].path, QString("B"));
}

void TestConfig::addLibraryUsesMaxIdPlusOne()
{
    const QString a = makeDir("LibA");
    const QString b = makeDir("LibB");
    const QString c = makeDir("LibC");

    ConfigManager cfg(m_dir->path());
    cfg.setLibraries({library(a, "Ctrl+1", 0), library(b, "Ctrl+2", 2)});

    QVERIFY(cfg.addLibrary(LibraryConfig(c, "Ctrl+3", true)));

    const auto libs = cfg.getLibraries();
    QCOMPARE(libs.size(), 3);
    QCOMPARE(libs.last().id, 3); // max(0,2)+1，而不是 count=2
    QCOMPARE(libs.last().path, c);
}

void TestConfig::addLibraryRejectsDuplicateCanonicalPath()
{
    const QString a = makeDir("LibA");
    const QString b = makeDir("LibB");

    ConfigManager cfg(m_dir->path());
    cfg.setLibraries({LibraryConfig(a, "Ctrl+1", true)});

    QVERIFY(cfg.addLibrary(LibraryConfig(b, "Ctrl+2", true)));
    QVERIFY(!cfg.addLibrary(LibraryConfig(a + "/", "Ctrl+3", true)));
    QVERIFY(!cfg.addLibrary(LibraryConfig(a.toUpper(), "Ctrl+4", true)));
    QCOMPARE(cfg.getLibraries().size(), 2);
}

void TestConfig::addLibraryReplacesSameIdInPlace()
{
    const QString a = makeDir("LibA");
    const QString b = makeDir("LibB");
    const QString c = makeDir("LibC");

    ConfigManager cfg(m_dir->path());
    cfg.setLibraries({library(a, "Ctrl+1", 0), library(b, "Ctrl+2", 1)});

    // 失效路径回退：同 id = 原地替换，不追加死路径
    QVERIFY(cfg.addLibrary(library(c, "Ctrl+1", 0)));

    const auto libs = cfg.getLibraries();
    QCOMPARE(libs.size(), 2);
    QCOMPARE(libs[0].id, 0);
    QCOMPARE(libs[0].path, c);
    QCOMPARE(libs[1].id, 1);
    QCOMPARE(libs[1].path, b);
}

void TestConfig::addLibrarySameIdRejectsPathOfAnotherLibrary()
{
    const QString a = makeDir("LibA");
    const QString b = makeDir("LibB");

    ConfigManager cfg(m_dir->path());
    cfg.setLibraries({library(a, "Ctrl+1", 0), library(b, "Ctrl+2", 1)});

    QVERIFY(!cfg.addLibrary(library(b, "Ctrl+9", 0)));

    const auto libs = cfg.getLibraries();
    QCOMPARE(libs.size(), 2);
    QCOMPARE(libs[0].path, a); // 原条目不变
}

void TestConfig::addLibraryWithoutExistingFolderIsAppended()
{
    ConfigManager cfg(m_dir->path());
    const QString dead = m_dir->filePath("no-such-folder");

    // canonicalPath 为空 → 跳过查重直接追加（addLibrary 注释里的行为）
    QVERIFY(cfg.addLibrary(LibraryConfig(dead, "Ctrl+1", true)));
    QCOMPARE(cfg.getLibraries().size(), 1);
    QCOMPARE(cfg.getLibraries()[0].path, dead);
}

void TestConfig::effectiveValuesUseLibraryThenDefault()
{
    ConfigManager cfg(m_dir->path());

    LibraryConfig lib;
    lib.settings = QJsonObject{
        {QStringLiteral("ui"),
         QJsonObject{{QStringLiteral("gridCellSize"), 200},
                     {QStringLiteral("recentLimit"), 5}}}};

    QCOMPARE(cfg.getEffectiveGridCellSize(lib), 200);
    QCOMPARE(cfg.getEffectiveRecentLimit(lib), 5);
    QCOMPARE(cfg.getEffectiveGridColumns(lib), 3); // 未覆盖 → default
}

void TestConfig::explicitZeroOverrideIsReturned()
{
    ConfigManager cfg(m_dir->path());

    LibraryConfig lib;
    lib.settings = QJsonObject{
        {QStringLiteral("ui"),
         QJsonObject{{QStringLiteral("gridCellSize"), 0}}}};

    // “0 = 未覆盖”是 UI 写回约定；getter 原样返回 lib.settings 里的显式 0
    QCOMPARE(cfg.getEffectiveGridCellSize(lib), 0);
    QCOMPARE(uiOverride(lib).value("gridCellSize").toInt(), 0);
}

void TestConfig::effectiveThumbnailCacheSizeIsGlobal()
{
    ConfigManager cfg(m_dir->path());
    cfg.setThumbnailCacheSize(321);

    LibraryConfig lib;
    lib.settings = QJsonObject{
        {QStringLiteral("performance"),
         QJsonObject{{QStringLiteral("thumbnailCacheSize"), 7}}}};

    QCOMPARE(cfg.getEffectiveThumbnailCacheSize(lib), 321);
    QCOMPARE(cfg.getThumbnailCacheSize(), 321);
}

void TestConfig::keepOpenAfterCopyDefaultsFalseAndOverridesPerLibrary()
{
    ConfigManager cfg(m_dir->path());

    LibraryConfig lib;
    QVERIFY(!cfg.getEffectiveKeepOpenAfterCopy(lib)); // 未覆盖 → 默认 false

    lib.settings = QJsonObject{
        {QStringLiteral("window"),
         QJsonObject{{QStringLiteral("keepOpenAfterCopy"), true}}}};
    QVERIFY(cfg.getEffectiveKeepOpenAfterCopy(lib));
}

void TestConfig::sortSettersEmitOnlyOnChange()
{
    ConfigManager cfg(m_dir->path());
    QSignalSpy spy(&cfg, &ConfigManager::sortPreferenceChanged);

    cfg.setSortKey("name"); // 与默认相同 → 不写、不发信号
    QCOMPARE(spy.count(), 0);

    cfg.setSortKey("size");
    QCOMPARE(spy.count(), 1);
    cfg.setSortKey("size");
    QCOMPARE(spy.count(), 1);

    cfg.setSortOrder("desc");
    QCOMPARE(spy.count(), 2);
    cfg.setSortOrder("desc");
    QCOMPARE(spy.count(), 2);
    QCOMPARE(cfg.getSortKey(), QString("size"));
    QCOMPARE(cfg.getSortOrder(), QString("desc"));
}

void TestConfig::settingsRoundTrip()
{
    {
        ConfigManager cfg(m_dir->path());
        cfg.setDoubleClickTarget("first-library");
        cfg.setSearchDelayMs(150);
        cfg.setThumbnailCacheSize(42);
        cfg.setCheckForUpdatesOnStartup(false);
        cfg.setStartWithWindows(true);
        cfg.setLogLevel("Info");
        cfg.setLanguage("zh_CN");
        cfg.setOpenSettingsHotkey("Ctrl+Shift+E");
        cfg.setOpenSettingsHotkeyEnabled(false);
        cfg.setTheme("windows11");
        cfg.setSortKey("size");
        cfg.setSortOrder("desc");
        QVERIFY(cfg.saveSettings());
    }

    ConfigManager reloaded(m_dir->path());
    QCOMPARE(reloaded.getDoubleClickTarget(), QString("first-library"));
    QCOMPARE(reloaded.getSearchDelayMs(), 150);
    QCOMPARE(reloaded.getThumbnailCacheSize(), 42);
    QVERIFY(!reloaded.getCheckForUpdatesOnStartup());
    QVERIFY(reloaded.getStartWithWindows());
    QCOMPARE(reloaded.getLogLevel(), QString("Info"));
    QCOMPARE(reloaded.getLanguage(), QString("zh_CN"));
    QCOMPARE(reloaded.getOpenSettingsHotkey(), QString("Ctrl+Shift+E"));
    QVERIFY(!reloaded.getOpenSettingsHotkeyEnabled());
    QCOMPARE(reloaded.getTheme(), QString("windows11"));
    QCOMPARE(reloaded.getSortKey(), QString("size"));
    QCOMPARE(reloaded.getSortOrder(), QString("desc"));
}

void TestConfig::clearingLogLevelAndLanguageRemovesKeys()
{
    ConfigManager cfg(m_dir->path());

    cfg.setLogLevel("Debug");
    cfg.setLanguage("en");
    QVERIFY(cfg.saveSettings());
    QJsonObject saved = QJsonDocument::fromJson(readFile(settingsPath())).object();
    QCOMPARE(saved.value("logLevel").toString(), QString("Debug"));
    QCOMPARE(saved.value("language").toString(), QString("en"));

    // “跟随系统/构建默认” = 清键，而不是写空串
    cfg.setLogLevel(QString());
    cfg.setLanguage(QString());
    QVERIFY(cfg.saveSettings());
    saved = QJsonDocument::fromJson(readFile(settingsPath())).object();
    QVERIFY(!saved.contains("logLevel"));
    QVERIFY(!saved.contains("language"));
}

QTEST_GUILESS_MAIN(TestConfig)
#include "tst_config.moc"
