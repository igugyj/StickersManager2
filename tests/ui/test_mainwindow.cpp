#include "test_mainwindow.h"

#include "testutils.h"
#include "testdir.h"

#include "categorybutton.h"
#include "configmanager.h"
#include "filedialoghelper.h"
#include "imagepreviewdialog.h"
#include "mainwindow.h"
#include "stickercell.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLineEdit>
#include <QPointer>
#include <QTest>

namespace {

QJsonObject readJson(const QString &path)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        return {};
    return QJsonDocument::fromJson(f.readAll()).object();
}

QString windowTitleFor(const QString &libraryPath)
{
    return QStringLiteral("Stickers Manager - ") + QFileInfo(libraryPath).fileName();
}

QString recentFilePath(const QString &configDir, const QString &libraryPath)
{
    const QString hash = QCryptographicHash::hash(
        libraryPath.toUtf8(), QCryptographicHash::Md5).toHex();
    return QDir(configDir).filePath("recent_" + hash + ".json");
}

} // namespace

void TestMainWindow::init()
{
    m_root = makeScratchDir();
    QVERIFY(m_root->isValid());
    m_configDir = m_root->filePath("config");
    QDir().mkpath(m_configDir);
}

void TestMainWindow::cleanup()
{
    FileDialogHelper::setDirectoryPicker({});
    m_config.reset();
    m_root.reset();
}

void TestMainWindow::makeConfig(const QStringList &paths)
{
    m_config = std::make_unique<ConfigManager>(m_configDir);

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

QString TestMainWindow::makeLibrary(const QString &name)
{
    const QString lib = TestUtils::makeDir(m_root->path(), name);
    TestUtils::writeSticker(lib, "cat1", "a.png");
    TestUtils::writeSticker(lib, "cat1", "b.png");
    TestUtils::writeSticker(lib, "cat2", "c.png");
    return lib;
}

StickerCell *TestMainWindow::cellNamed(MainWindow &window, const QString &fileName)
{
    const auto cells = window.findChildren<StickerCell *>();
    for (StickerCell *cell : cells) {
        if (QFileInfo(cell->getFilePath()).fileName() == fileName)
            return cell;
    }
    return nullptr;
}

bool TestMainWindow::hasRecentButton(MainWindow &window)
{
    const auto buttons = window.findChildren<CategoryButton *>();
    for (CategoryButton *button : buttons) {
        if (button->getCategoryName() == QLatin1String("Recent"))
            return true;
    }
    return false;
}

void TestMainWindow::categoriesLoadAndRecentIsHidden()
{
    const QString lib = makeLibrary("lib_a");
    makeConfig({lib});

    MainWindow window(m_config.get(), m_config->getLibraries()[0]);
    window.show();

    QTRY_COMPARE(window.findChildren<CategoryButton *>().size(), 2);
    QCOMPARE(window.windowTitle(), windowTitleFor(lib));

    // 没有使用记录时 Recent 整个隐藏
    QVERIFY(!hasRecentButton(window));
}

void TestMainWindow::categorySearchFiltersButtons()
{
    const QString lib = makeLibrary("lib_a");
    makeConfig({lib});

    MainWindow window(m_config.get(), m_config->getLibraries()[0]);
    window.show();
    QTRY_COMPARE(window.findChildren<CategoryButton *>().size(), 2);

    auto *input = window.findChild<QLineEdit *>("categorySearchInput");
    QVERIFY(input);

    input->setText("cat1");
    for (CategoryButton *button : window.findChildren<CategoryButton *>()) {
        if (button->getCategoryName() == QLatin1String("cat1"))
            QVERIFY(!button->isHidden());
        else
            QVERIFY(button->isHidden());
    }

    input->clear();
    for (CategoryButton *button : window.findChildren<CategoryButton *>())
        QVERIFY(!button->isHidden());
}

void TestMainWindow::stickerSearchFiltersCells()
{
    const QString lib = makeLibrary("lib_a");
    makeConfig({lib});

    MainWindow window(m_config.get(), m_config->getLibraries()[0]);
    window.show();

    // 默认显示第一个类目 cat1 的两张贴纸
    QTRY_COMPARE(window.findChildren<StickerCell *>().size(), 2);

    auto *search = window.findChild<QLineEdit *>("stickerSearchInput");
    QVERIFY(search);

    search->setText("b");
    window.performSearch();
    QTRY_COMPARE(window.findChildren<StickerCell *>().size(), 1);
    QCOMPARE(QFileInfo(window.findChildren<StickerCell *>().first()->getFilePath()).fileName(),
             QString("b.png"));

    search->clear();
    window.performSearch();
    QTRY_COMPARE(window.findChildren<StickerCell *>().size(), 2);
}

void TestMainWindow::doubleClickRecordsRecentAndHides()
{
    const QString lib = makeLibrary("lib_a");
    makeConfig({lib});

    MainWindow window(m_config.get(), m_config->getLibraries()[0]);
    window.show();
    QTRY_VERIFY(cellNamed(window, "a.png"));

    StickerCell *cell = cellNamed(window, "a.png");
    const QString filePath = cell->getFilePath();
    // 直接触发信号：真实鼠标双击会删掉 sender（切到 Recent 视图），
    // QTest 的后续 release 事件就会打到悬空指针上
    cell->doubleClicked(filePath);
    Q_UNUSED(cell);

    QVERIFY(window.isHidden());

    const QString recent = recentFilePath(m_configDir, lib);
    QVERIFY(QFile::exists(recent));
    const QJsonArray entries = readJson(recent).value("entries").toArray();
    QCOMPARE(entries.size(), 1);
    QCOMPARE(entries.first().toObject().value("path").toString(), filePath);

    // 第一次使用后 Recent 类目出现
    QTRY_VERIFY(hasRecentButton(window));
}

void TestMainWindow::rightClickOpensPreviewAndLeftClickSwitches()
{
    const QString lib = makeLibrary("lib_a");
    makeConfig({lib});

    MainWindow window(m_config.get(), m_config->getLibraries()[0]);
    window.show();
    QTRY_VERIFY(cellNamed(window, "a.png"));

    StickerCell *cellA = cellNamed(window, "a.png");
    StickerCell *cellB = cellNamed(window, "b.png");
    QVERIFY(cellA);
    QVERIFY(cellB);

    QTest::mouseClick(cellA, Qt::RightButton, Qt::NoModifier, cellA->rect().center());
    QPointer<ImagePreviewDialog> preview = window.findChild<ImagePreviewDialog *>();
    QTRY_VERIFY(!preview.isNull());
    QCOMPARE(preview->getCurrentFilePath(), cellA->getFilePath());

    // 左键点另一张：预览切图且保持打开
    QTest::mouseClick(cellB, Qt::LeftButton, Qt::NoModifier, cellB->rect().center());
    QCOMPARE(preview->getCurrentFilePath(), cellB->getFilePath());
    QVERIFY(!preview.isNull());

    // 窗口隐藏 = 关闭预览（hideEvent）
    window.hide();
    QTRY_VERIFY(preview.isNull());
}

void TestMainWindow::deadPathPromptsAndReplacesEntryInPlace()
{
    const QString dead = m_root->filePath("dead_lib");
    const QString lib = makeLibrary("lib_a");
    makeConfig({dead});

    FileDialogHelper::setDirectoryPicker(
        [lib](QWidget *, const QString &, const QString &) { return lib; });

    MainWindow window(m_config.get(), m_config->getLibraries()[0]);

    const auto libs = m_config->getLibraries();
    QCOMPARE(libs.size(), 1);
    QCOMPARE(libs[0].id, 0);
    QCOMPARE(libs[0].path, lib);

    QCOMPARE(window.windowTitle(), windowTitleFor(lib));

    // 同 id 原地替换后立即落盘
    const QJsonArray stored = readJson(m_config->getConfigPath()).value("libraries").toArray();
    QCOMPARE(stored.size(), 1);
    QCOMPARE(stored.first().toObject().value("path").toString(), lib);
}

void TestMainWindow::recoveredPathDoesNotPromptOnRestart()
{
    const QString dead = m_root->filePath("dead_lib");
    const QString lib = makeLibrary("lib_a");
    makeConfig({dead});

    FileDialogHelper::setDirectoryPicker(
        [lib](QWidget *, const QString &, const QString &) { return lib; });
    {
        MainWindow first(m_config.get(), m_config->getLibraries()[0]);
    }

    // 模拟重启：从磁盘重新加载配置
    m_config = std::make_unique<ConfigManager>(m_configDir);
    QCOMPARE(m_config->getLibraries().first().path, lib);

    bool pickerCalled = false;
    FileDialogHelper::setDirectoryPicker(
        [&pickerCalled](QWidget *, const QString &, const QString &) {
            pickerCalled = true;
            return QString();
        });

    MainWindow second(m_config.get(), m_config->getLibraries()[0]);
    QVERIFY(!pickerCalled);
    QCOMPARE(second.windowTitle(), windowTitleFor(lib));
}

void TestMainWindow::rejectingExistingLibraryKeepsConfig()
{
    const QString dead = m_root->filePath("dead_lib");
    const QString libB = makeLibrary("lib_b");
    makeConfig({dead, libB});

    FileDialogHelper::setDirectoryPicker(
        [libB](QWidget *, const QString &, const QString &) { return libB; });
    TestUtils::closeNextModal();

    MainWindow window(m_config.get(), m_config->getLibraries()[0]);

    const auto libs = m_config->getLibraries();
    QCOMPARE(libs.size(), 2);
    QCOMPARE(libs[0].path, dead);
    QCOMPARE(libs[1].path, libB);

    QCOMPARE(window.getLibraryConfig().path, dead);
    QCOMPARE(window.windowTitle(), windowTitleFor(dead));
}
