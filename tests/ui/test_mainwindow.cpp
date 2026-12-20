#include "test_mainwindow.h"

#include "testutils.h"
#include "testdir.h"

#include "animationmanager.h"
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
#include <QComboBox>
#include <QLineEdit>
#include <QPointer>
#include <QThread>
#include <QToolButton>
#include <QTest>

#include <algorithm>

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

// 默认配置里 animateThumbnails = false：GIF 动画用例需显式打开才走异步动画路径
void enableAnimatedThumbnails(ConfigManager &config)
{
    QJsonObject cfg = config.config();
    QJsonObject def = cfg.value("default").toObject();
    QJsonObject behavior = def.value("behavior").toObject();
    behavior["animateThumbnails"] = true;
    def["behavior"] = behavior;
    cfg["default"] = def;
    config.setConfig(cfg);
    config.saveConfig();
}

QStringList gridOrder(MainWindow &window)
{
    auto cells = window.findChildren<StickerCell *>();
    std::sort(cells.begin(), cells.end(), [](StickerCell *a, StickerCell *b) {
        if (a->y() != b->y())
            return a->y() < b->y();
        return a->x() < b->x();
    });
    QStringList names;
    for (StickerCell *cell : cells)
        names << QFileInfo(cell->getFilePath()).fileName();
    return names;
}

QString writeSizedSticker(const QString &libraryPath, const QString &category,
                          const QString &fileName, int extraBytes)
{
    return TestUtils::writeFile(QDir(libraryPath).filePath(category + '/' + fileName),
                                TestUtils::tinyPng() + QByteArray(extraBytes, '\0'));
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

void TestMainWindow::keepOpenAfterCopyKeepsWindowAndView()
{
    const QString lib = makeLibrary("lib_a");
    makeConfig({lib});

    // 打开 General → Window 的“复制后保持窗口打开”
    QJsonObject cfg = m_config->config();
    QJsonObject def = cfg.value("default").toObject();
    QJsonObject win = def.value("window").toObject();
    win["keepOpenAfterCopy"] = true;
    def["window"] = win;
    cfg["default"] = def;
    m_config->setConfig(cfg);
    m_config->saveConfig();

    MainWindow window(m_config.get(), m_config->getLibraries()[0]);
    window.show();
    QTRY_VERIFY(cellNamed(window, "a.png"));
    QCOMPARE(gridOrder(window), (QStringList{"a.png", "b.png"}));

    StickerCell *cell = cellNamed(window, "a.png");
    cell->doubleClicked(cell->getFilePath());

    // 不自动隐藏；首次创建 Recent 时不切换视图（仍是 cat1 的两张）
    QVERIFY(!window.isHidden());
    QTRY_VERIFY(hasRecentButton(window));
    QCOMPARE(gridOrder(window), (QStringList{"a.png", "b.png"}));

    // Recent 记录已写入
    const QJsonArray entries =
        readJson(recentFilePath(m_configDir, lib)).value("entries").toArray();
    QCOMPARE(entries.size(), 1);
}

void TestMainWindow::sortToolbarReordersGridAndPersists()
{
    const QString lib = TestUtils::makeDir(m_root->path(), "lib_sorted");
    // 文件大小：b < c < a；名称升序：a < b < c
    writeSizedSticker(lib, "cat", "a.png", 90);
    writeSizedSticker(lib, "cat", "b.png", 10);
    writeSizedSticker(lib, "cat", "c.png", 50);
    makeConfig({lib});

    MainWindow window(m_config.get(), m_config->getLibraries()[0]);
    window.show();
    QTRY_COMPARE(gridOrder(window), (QStringList{"a.png", "b.png", "c.png"}));

    auto *combo = window.findChild<QComboBox *>("sortKeyCombo");
    auto *orderBtn = window.findChild<QToolButton *>("sortOrderButton");
    QVERIFY(combo);
    QVERIFY(orderBtn);
    QVERIFY(combo->isEnabled());
    QVERIFY(orderBtn->isEnabled());
    QCOMPARE(orderBtn->arrowType(), Qt::UpArrow);

    // 选 Size（信号 activated 才是用户操作；programmatic setCurrentIndex 不触发）
    const int sizeIdx = combo->findData("size");
    QVERIFY(sizeIdx >= 0);
    combo->setCurrentIndex(sizeIdx);
    QMetaObject::invokeMethod(combo, "activated", Qt::DirectConnection,
                              Q_ARG(int, sizeIdx));
    QTRY_COMPARE(gridOrder(window), (QStringList{"b.png", "c.png", "a.png"}));

    // 升降按钮：最右，点击后降序
    orderBtn->click();
    QTRY_COMPARE(orderBtn->arrowType(), Qt::DownArrow);
    QTRY_COMPARE(gridOrder(window), (QStringList{"a.png", "c.png", "b.png"}));

    // 工具栏是“配置无自动保存”的显式例外：立即落盘
    const QJsonObject settings = readJson(QDir(m_configDir).filePath("settings.json"));
    QCOMPARE(settings.value("sortKey").toString(), QString("size"));
    QCOMPARE(settings.value("sortOrder").toString(), QString("desc"));

    // 多窗口同步：第二个窗口构造时读取同一偏好
    MainWindow other(m_config.get(), m_config->getLibraries()[0]);
    other.show();
    auto *otherCombo = other.findChild<QComboBox *>("sortKeyCombo");
    auto *otherBtn = other.findChild<QToolButton *>("sortOrderButton");
    QVERIFY(otherCombo);
    QVERIFY(otherBtn);
    QCOMPARE(otherCombo->currentData().toString(), QString("size"));
    QCOMPARE(otherBtn->arrowType(), Qt::DownArrow);
    QTRY_COMPARE(gridOrder(other), (QStringList{"a.png", "c.png", "b.png"}));
}

void TestMainWindow::recentViewDisablesSortControls()
{
    const QString lib = TestUtils::makeDir(m_root->path(), "lib_recent");
    const QString a = writeSizedSticker(lib, "cat", "a.png", 10);
    const QString b = writeSizedSticker(lib, "cat", "b.png", 20);
    makeConfig({lib});

    // 预置 Recent：最新在前 b → a
    QJsonArray entries;
    entries.append(QJsonObject{{"path", b}, {"time", 200}});
    entries.append(QJsonObject{{"path", a}, {"time", 100}});
    QJsonObject root;
    root["entries"] = entries;
    TestUtils::writeFile(recentFilePath(m_configDir, lib),
                         QJsonDocument(root).toJson());

    MainWindow window(m_config.get(), m_config->getLibraries()[0]);
    window.show();

    // 有 Recent 记录时默认显示 Recent，按使用时间而非名称排序
    QTRY_COMPARE(gridOrder(window), (QStringList{"b.png", "a.png"}));
    auto *combo = window.findChild<QComboBox *>("sortKeyCombo");
    auto *orderBtn = window.findChild<QToolButton *>("sortOrderButton");
    QVERIFY(combo);
    QVERIFY(orderBtn);
    QVERIFY(!combo->isEnabled());
    QVERIFY(!orderBtn->isEnabled());

    // 切到普通类目后控件恢复，Recent 仍不参与排序
    CategoryButton *catButton = nullptr;
    for (CategoryButton *button : window.findChildren<CategoryButton *>()) {
        if (button->getCategoryName() == QLatin1String("cat")) {
            catButton = button;
            break;
        }
    }
    QVERIFY(catButton);
    catButton->click();
    QTRY_VERIFY(combo->isEnabled());
    QVERIFY(orderBtn->isEnabled());
    QTRY_COMPARE(gridOrder(window), (QStringList{"a.png", "b.png"}));
}

void TestMainWindow::hiddenWindowDoesNotAnimateGif()
{
    const QString lib = TestUtils::makeDir(m_root->path(), "lib_gif_hidden");
    TestUtils::writeFile(QDir(lib).filePath("cat/anim.gif"), TestUtils::tinyGif());
    TestUtils::writeSticker(lib, "cat", "still.png");
    makeConfig({lib});
    enableAnimatedThumbnails(*m_config);

    const int liveBefore = animationMoviesCreated() - animationMoviesDestroyed();
    {
        MainWindow window(m_config.get(), m_config->getLibraries()[0]);

        // 未显示的窗口（托盘后台常驻）：不创建 cell、不启动任何 GIF 动画
        QTest::qWait(150);
        QCOMPARE(window.findChildren<StickerCell *>().size(), 0);
        QCOMPARE(animationMoviesCreated() - animationMoviesDestroyed(), liveBefore);

        // 首次显示仍正常播放首屏 GIF
        window.show();
        QTRY_VERIFY(cellNamed(window, "anim.gif"));
        StickerCell *animCell = cellNamed(window, "anim.gif");
        QTRY_VERIFY(animCell->isAnimationLoaded());

        // 隐藏（关闭/热键）释放动画
        window.hide();
        QTRY_VERIFY(!animCell->isAnimationLoaded());
        QCOMPARE(animationMoviesCreated() - animationMoviesDestroyed(), liveBefore);

        // 隐藏状态下重建（托盘 Rescan / 应用设置）也不能重新起动画
        window.reloadLibrary();
        QTest::qWait(150);
        QCOMPARE(window.findChildren<StickerCell *>().size(), 0);
        QCOMPARE(animationMoviesCreated() - animationMoviesDestroyed(), liveBefore);
    }
    QCOMPARE(animationMoviesCreated() - animationMoviesDestroyed(), liveBefore);
}

void TestMainWindow::minimizeSuspendsAnimationsAndRestoreResumes()
{
    const QString lib = TestUtils::makeDir(m_root->path(), "lib_gif_minimize");
    TestUtils::writeFile(QDir(lib).filePath("cat/anim.gif"), TestUtils::tinyGif());
    makeConfig({lib});
    enableAnimatedThumbnails(*m_config);

    MainWindow window(m_config.get(), m_config->getLibraries()[0]);
    window.show();
    QTRY_VERIFY(cellNamed(window, "anim.gif"));
    StickerCell *animCell = cellNamed(window, "anim.gif");
    QTRY_VERIFY(animCell->isAnimationLoaded());

    // 最小化不触发 hideEvent：仍需挂起动画，恢复后继续播放
    window.showMinimized();
    QTRY_VERIFY(window.isMinimized());
    QTRY_VERIFY(!animCell->isAnimationLoaded());

    window.showNormal();
    QTRY_VERIFY(!window.isMinimized());
    QTRY_VERIFY(animCell->isAnimationLoaded());
}

void TestMainWindow::asyncAnimationDeliversFramesOnGuiThreadAndStops()
{
    const QString path = TestUtils::writeFile(
        QDir(m_root->path()).filePath("async_anim.gif"), TestUtils::tinyGif());
    auto &manager = AnimationManager::instance();
    const int baseline = manager.activeAnimationCount();

    int frames = 0;
    bool wrongThread = false;
    const quint64 id = manager.startAnimation(
        path, QSize(64, 64), [&](const QPixmap &frame) {
            if (frame.isNull())
                return;
            ++frames;
            if (QThread::currentThread() != qApp->thread())
                wrongThread = true;
        });
    QVERIFY(id != 0);
    QCOMPARE(manager.activeAnimationCount(), baseline + 1);

    // 两帧 GIF 会循环解码，后台工作线程交付多帧到 GUI 线程
    QTRY_VERIFY_WITH_TIMEOUT(frames >= 3, 3000);
    QVERIFY(!wrongThread);

    manager.stopAnimation(id);
    QCOMPARE(manager.activeAnimationCount(), baseline);
    const int framesAtStop = frames;
    QTest::qWait(150);
    QCOMPARE(frames, framesAtStop);
}

void TestMainWindow::asyncAnimationStopBeforeFirstFrameCancelsTask()
{
    const QString path = TestUtils::writeFile(
        QDir(m_root->path()).filePath("cancel_anim.gif"), TestUtils::tinyGif());
    auto &manager = AnimationManager::instance();
    const int baseline = manager.activeAnimationCount();

    int frames = 0;
    const quint64 id = manager.startAnimation(
        path, QSize(64, 64), [&](const QPixmap &) { ++frames; });
    QVERIFY(id != 0);
    // 首帧尚未派发就注销：后台解码任务必须安全取消，不再回调
    manager.stopAnimation(id);
    QCOMPARE(manager.activeAnimationCount(), baseline);
    QTest::qWait(150);
    QCOMPARE(frames, 0);
}

void TestMainWindow::singleFrameGifStopsAfterFirstFrame()
{
    const QString path = TestUtils::writeFile(
        QDir(m_root->path()).filePath("single_anim.gif"), TestUtils::tinySingleFrameGif());
    auto &manager = AnimationManager::instance();
    const int baseline = manager.activeAnimationCount();

    int frames = 0;
    const quint64 id = manager.startAnimation(
        path, QSize(64, 64), [&](const QPixmap &) { ++frames; });
    QVERIFY(id != 0);
    QTRY_VERIFY_WITH_TIMEOUT(frames >= 1, 3000);
    // 单帧 GIF 只交付首帧后标记 finished，不会循环空转占 CPU
    QTest::qWait(350);
    QCOMPARE(frames, 1);

    manager.stopAnimation(id);
    QCOMPARE(manager.activeAnimationCount(), baseline);
}

void TestMainWindow::allVisibleGifCellsAnimateAndHideReleasesAll()
{
    const QString lib = TestUtils::makeDir(m_root->path(), "lib_gif_many");
    for (int i = 0; i < 8; ++i) {
        TestUtils::writeFile(
            QDir(lib).filePath(QString("cat/anim_%1.gif").arg(i)),
            TestUtils::tinyGif());
    }
    makeConfig({lib});
    enableAnimatedThumbnails(*m_config);

    auto &manager = AnimationManager::instance();
    const int baseline = manager.activeAnimationCount();
    {
        MainWindow window(m_config.get(), m_config->getLibraries()[0]);
        window.show();
        QTRY_COMPARE(window.findChildren<StickerCell *>().size(), 8);

        const auto cells = window.findChildren<StickerCell *>();
        for (StickerCell *cell : cells)
            QTRY_VERIFY_WITH_TIMEOUT(cell->isAnimationLoaded(), 3000);
        QTRY_COMPARE(manager.activeAnimationCount(), baseline + 8);

        // 隐藏立即注销全部播放器并取消后台解码
        window.hide();
        QTRY_COMPARE(manager.activeAnimationCount(), baseline);
        for (StickerCell *cell : cells)
            QVERIFY(!cell->isAnimationLoaded());
    }
    QCOMPARE(manager.activeAnimationCount(), baseline);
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
