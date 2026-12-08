#include "test_settingspage.h"

#include "testutils.h"
#include "testdir.h"

#include "configmanager.h"
#include "filedialoghelper.h"
#include "librarysettingspage.h"
#include "settingsdialog.h"

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QCheckBox>
#include <QComboBox>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QTest>

namespace {

QJsonObject readJson(const QString &path)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        return {};
    return QJsonDocument::fromJson(f.readAll()).object();
}

QStringList storedLibraryPaths(const QString &configPath)
{
    QStringList paths;
    const QJsonArray libs = readJson(configPath).value("libraries").toArray();
    for (const QJsonValue &val : libs)
        paths << val.toObject().value("path").toString();
    return paths;
}

} // namespace

void TestSettingsPage::init()
{
    m_root = makeScratchDir();
    QVERIFY(m_root->isValid());
    m_configDir = m_root->filePath("config");
    QDir().mkpath(m_configDir);
}

void TestSettingsPage::cleanup()
{
    FileDialogHelper::setDirectoryPicker({});
    m_config.reset();
    m_root.reset();
}

void TestSettingsPage::makeConfig(const QStringList &paths)
{
    m_config = std::make_unique<ConfigManager>(m_configDir);
    // 测试不联网：关掉启动更新检查，避免 Base 页构造时发起 HTTPS 请求（无 TLS 后端会刷警告）
    m_config->setCheckForUpdatesOnStartup(false);
    m_config->saveSettings();

    QVector<LibraryConfig> libs;
    int id = 0;
    for (const QString &path : paths) {
        LibraryConfig lib(path, QStringLiteral("Ctrl+Shift+%1").arg(QChar('A' + id)), true);
        lib.id = id++;
        libs.append(lib);
    }
    m_config->setLibraries(libs);
    m_config->saveConfig();
}

QString TestSettingsPage::makeLibrary(const QString &name, bool withImage)
{
    const QString lib = TestUtils::makeDir(m_root->path(), name);
    if (withImage)
        TestUtils::writeSticker(lib, "cat", name + ".png");
    return lib;
}

QList<QLineEdit *> TestSettingsPage::pathEdits(QWidget *root) const
{
    return root->findChildren<QLineEdit *>("libraryPathEdit");
}

QList<QLabel *> TestSettingsPage::structureHints(QWidget *root) const
{
    return root->findChildren<QLabel *>("structureHint");
}

void TestSettingsPage::structureHintReportsMissingFolder()
{
    makeConfig({m_root->filePath("missing")});

    LibrarySettingsPage page(m_config.get());
    page.show();

    const auto hints = structureHints(&page);
    QCOMPARE(hints.size(), 1);
    QTRY_COMPARE(hints[0]->property("structureStatus").toInt(),
                 int(StructureStatus::MissingFolder));
    QVERIFY(!hints[0]->text().isEmpty());
    QVERIFY(!hints[0]->isHidden());
}

void TestSettingsPage::structureHintReportsNoCategories()
{
    const QString lib = makeLibrary("lib_flat", false); // 有目录但没有类目子目录
    makeConfig({lib});

    LibrarySettingsPage page(m_config.get());
    page.show();

    const auto hints = structureHints(&page);
    QCOMPARE(hints.size(), 1);
    QTRY_COMPARE(hints[0]->property("structureStatus").toInt(),
                 int(StructureStatus::NoCategories));
    QVERIFY(!hints[0]->text().isEmpty());
}

void TestSettingsPage::structureHintReportsNoImages()
{
    const QString lib = TestUtils::makeDir(m_root->path(), "lib_no_images");
    TestUtils::writeFile(QDir(lib).filePath("cat/readme.txt"), "not an image");
    makeConfig({lib});

    LibrarySettingsPage page(m_config.get());
    page.show();

    const auto hints = structureHints(&page);
    QCOMPARE(hints.size(), 1);
    QTRY_COMPARE(hints[0]->property("structureStatus").toInt(),
                 int(StructureStatus::NoImages));
    QVERIFY(!hints[0]->text().isEmpty());
}

void TestSettingsPage::structureHintClearsWhenPathBecomesValid()
{
    makeConfig({m_root->filePath("missing")});

    LibrarySettingsPage page(m_config.get());
    page.show();

    const auto hints = structureHints(&page);
    const auto edits = pathEdits(&page);
    QCOMPARE(hints.size(), 1);
    QCOMPARE(edits.size(), 1);
    QTRY_COMPARE(hints[0]->property("structureStatus").toInt(),
                 int(StructureStatus::MissingFolder));

    const QString lib = makeLibrary("lib_ok");
    // 前后空格在结构检查里 trim；检查完成后提示清空并隐藏
    edits[0]->setText("  " + lib + "  ");
    QMetaObject::invokeMethod(edits[0], "editingFinished");

    QTRY_COMPARE(hints[0]->property("structureStatus").toInt(), int(StructureStatus::Ok));
    QVERIFY(hints[0]->text().isEmpty());
    QVERIFY(hints[0]->isHidden());
}

void TestSettingsPage::addLibraryAppendsCardAndConfigEntry()
{
    const QString libA = makeLibrary("lib_a");
    const QString libB = makeLibrary("lib_b");
    makeConfig({libA});

    LibrarySettingsPage page(m_config.get());
    page.show();

    auto *add = page.findChild<QPushButton *>("addLibraryButton");
    QVERIFY(add);

    FileDialogHelper::setDirectoryPicker(
        [libB](QWidget *, const QString &, const QString &) { return libB; });
    add->click();

    const auto libs = m_config->getLibraries();
    QCOMPARE(libs.size(), 2);
    QCOMPARE(libs[1].id, 1); // maxId+1，不是 count
    QCOMPARE(libs[1].path, libB);
    QTRY_COMPARE(pathEdits(&page).size(), 2);
}

void TestSettingsPage::addLibraryRejectsDuplicateFolder()
{
    const QString libA = makeLibrary("lib_a");
    makeConfig({libA});

    LibrarySettingsPage page(m_config.get());
    page.show();

    auto *add = page.findChild<QPushButton *>("addLibraryButton");
    QVERIFY(add);

    FileDialogHelper::setDirectoryPicker(
        [libA](QWidget *, const QString &, const QString &) { return libA; });
    TestUtils::closeNextModal();
    add->click();

    QCOMPARE(m_config->getLibraries().size(), 1);
}

void TestSettingsPage::browseUpdatesPathWithoutSaving()
{
    const QString libA = makeLibrary("lib_a");
    const QString libB = makeLibrary("lib_b");
    makeConfig({libA});

    LibrarySettingsPage page(m_config.get());
    page.show();

    auto edits = pathEdits(&page);
    QCOMPARE(edits.size(), 1);
    QCOMPARE(edits[0]->text(), libA);

    const auto browse = page.findChildren<QPushButton *>("browseLibraryButton");
    QCOMPARE(browse.size(), 1);

    FileDialogHelper::setDirectoryPicker(
        [libB](QWidget *, const QString &, const QString &) { return libB; });
    browse[0]->click();

    QCOMPARE(edits[0]->text(), libB);
    // 只改控件，未点 Save：配置不变
    QCOMPARE(m_config->getLibraries()[0].path, libA);

    QVERIFY(page.collectToConfig());
    QCOMPARE(m_config->getLibraries()[0].path, libB);
}

void TestSettingsPage::removeLibraryDropsConfigEntry()
{
    const QString libA = makeLibrary("lib_a");
    const QString libB = makeLibrary("lib_b");
    makeConfig({libA, libB});

    LibrarySettingsPage page(m_config.get());
    page.show();

    const auto deletes = page.findChildren<QPushButton *>("deleteLibraryButton");
    QCOMPARE(deletes.size(), 2);
    deletes[0]->click();

    const auto libs = m_config->getLibraries();
    QCOMPARE(libs.size(), 1);
    QCOMPARE(libs[0].path, libB);
}

void TestSettingsPage::savePersistsChanges()
{
    const QString libA = makeLibrary("lib_a");
    const QString libB = makeLibrary("lib_b");
    makeConfig({libA});

    SettingsDialog dlg(m_config.get());
    dlg.show();

    auto edits = pathEdits(&dlg);
    QCOMPARE(edits.size(), 1);
    edits[0]->setText(libB);

    auto *save = dlg.findChild<QPushButton *>("saveButton");
    QVERIFY(save);
    save->click();

    QVERIFY(!dlg.isVisible());
    QCOMPARE(storedLibraryPaths(m_config->getConfigPath()), QStringList{libB});
}

void TestSettingsPage::cancelDoesNotPersist()
{
    const QString libA = makeLibrary("lib_a");
    const QString libB = makeLibrary("lib_b");
    makeConfig({libA});

    SettingsDialog dlg(m_config.get());
    dlg.show();

    pathEdits(&dlg)[0]->setText(libB);

    auto *cancel = dlg.findChild<QPushButton *>("cancelButton");
    QVERIFY(cancel);
    cancel->click();

    QVERIFY(!dlg.isVisible());
    QCOMPARE(storedLibraryPaths(m_config->getConfigPath()), QStringList{libA});
}

void TestSettingsPage::duplicatePathsBlockSave()
{
    const QString libA = makeLibrary("lib_a");
    const QString libB = makeLibrary("lib_b");
    makeConfig({libA, libB});

    SettingsDialog dlg(m_config.get());
    dlg.show();

    auto edits = pathEdits(&dlg);
    QCOMPARE(edits.size(), 2);
    edits[1]->setText(libA); // 与第一张卡指向同一文件夹

    TestUtils::closeNextModal();
    auto *save = dlg.findChild<QPushButton *>("saveButton");
    QVERIFY(save);
    save->click();

    // collectToConfig 拦截 → 对话框保持打开、配置不落盘
    QVERIFY(dlg.isVisible());
    QCOMPARE(m_config->getLibraries()[1].path, libB);
    QCOMPARE(storedLibraryPaths(m_config->getConfigPath()), (QStringList{libA, libB}));
}

void TestSettingsPage::themeComboDefaultsToFusionAndPersists()
{
    makeConfig({makeLibrary("lib_a")});

    SettingsDialog dlg(m_config.get());
    dlg.show();

    auto *combo = dlg.findChild<QComboBox *>("themeCombo");
    QVERIFY(combo);
    QVERIFY(combo->findData("Fusion") >= 0);
    QCOMPARE(combo->currentData().toString(), QString("Fusion"));

    // 动态枚举：选列表最后一项（本机可能有第三方插件，不假设具体 key）
    const int target = combo->count() > 1 ? combo->count() - 1 : 0;
    const QString expected = combo->itemData(target).toString();
    combo->setCurrentIndex(target);

    auto *save = dlg.findChild<QPushButton *>("saveButton");
    QVERIFY(save);
    save->click();

    const QJsonObject settings = readJson(QDir(m_configDir).filePath("settings.json"));
    QCOMPARE(settings.value("theme").toString(), expected);
}

void TestSettingsPage::keepOpenAfterCopyPersistsGeneralAndLibraryOverride()
{
    const QString libA = makeLibrary("lib_a");
    makeConfig({libA});

    SettingsDialog dlg(m_config.get());
    dlg.show();

    auto *check = dlg.findChild<QCheckBox *>("keepOpenAfterCopyCheck");
    QVERIFY(check);
    QVERIFY(!check->isChecked()); // 默认 false = 维持复制后自动隐藏
    check->setChecked(true);

    auto *override = dlg.findChild<QComboBox *>("keepOpenAfterCopyOverride");
    QVERIFY(override);
    override->setCurrentIndex(override->findData("on"));
    QCOMPARE(override->currentData().toString(), QString("on"));

    auto *save = dlg.findChild<QPushButton *>("saveButton");
    QVERIFY(save);
    save->click();

    const QJsonObject config = readJson(m_config->getConfigPath());
    QVERIFY(config.value("default").toObject().value("window").toObject()
                .value("keepOpenAfterCopy").toBool());
    const QJsonArray libs = config.value("libraries").toArray();
    QCOMPARE(libs.size(), 1);
    QVERIFY(libs.first().toObject().value("settings").toObject().value("window").toObject()
                .value("keepOpenAfterCopy").toBool());
}
