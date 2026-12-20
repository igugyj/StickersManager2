#include "mainwindow.h"
#include "filedialoghelper.h"
#include <QMessageBox>
#include <QDebug>
#include <QApplication>
#include <QKeySequence>
#include <QCloseEvent>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QScrollBar>
#include <QTimer>
#include <QProcess>
#include <QComboBox>
#include <QToolButton>
#include <windows.h>
#include <psapi.h>
#include "tray.h"
#include "custommenu.h"
#include "i18n.h"

// 进程 private bytes / working set（[mem] 埋点：字节层是否真的回落）
static void processMemoryUsage(qint64 *privateBytes, qint64 *workingSet)
{
    PROCESS_MEMORY_COUNTERS_EX pmc{};
    if (GetProcessMemoryInfo(GetCurrentProcess(), reinterpret_cast<PROCESS_MEMORY_COUNTERS *>(&pmc), sizeof(pmc)))
    {
        *privateBytes = static_cast<qint64>(pmc.PrivateUsage);
        *workingSet = static_cast<qint64>(pmc.WorkingSetSize);
    }
    else
    {
        *privateBytes = 0;
        *workingSet = 0;
    }
}

static const QString kRecentCategoryName = "Recent";

MainWindow::MainWindow(ConfigManager *config, const LibraryConfig &libConfig, QWidget *parent)
    : QMainWindow(parent), m_config(config), m_library(nullptr), m_thumbnailCache(nullptr),
      m_searchTimer(new QTimer(this)), m_libConfig(libConfig), m_highlightManager(m_cellMap) {
    refreshEffectiveSettings();
    m_sort.key = stickerSortKeyFromString(config->getSortKey());
    m_sort.ascending = stickerSortAscendingFromString(config->getSortOrder());
    m_thumbnailCache = new ThumbnailCache(m_eff.thumbnailCacheSize, this);
    m_library = new StickerLibrary(this);

    connect(m_thumbnailCache, &ThumbnailCache::thumbnailReady,
            this, &MainWindow::onThumbnailLoaded);

    initUI();
    connect(m_config, &ConfigManager::sortPreferenceChanged,
            this, &MainWindow::onSortPreferenceChanged);
    m_recents.load(m_libConfig.path, QFileInfo(m_config->getConfigPath()).absolutePath());
    m_recents.setLimit(m_eff.recentLimit);
    loadLibrary();
    m_searchTimer->setSingleShot(true);
    connect(m_searchTimer, &QTimer::timeout, this, &MainWindow::delayedSearch);
}

MainWindow::~MainWindow() {
    delete m_thumbnailCache;
    delete m_library;
}

LibraryConfig MainWindow::getLibraryConfig() const {
    return m_libConfig;
}

void MainWindow::updateLibraryConfig(const LibraryConfig &lib) {
    m_libConfig = lib;
    refreshEffectiveSettings();
}

void MainWindow::refreshEffectiveSettings() {
    m_eff.windowSize = m_config->getEffectiveWindowSize(m_libConfig);
    m_eff.windowPos = m_config->getEffectiveWindowPosition(m_libConfig);
    m_eff.alwaysOnTop = m_config->getEffectiveAlwaysOnTop(m_libConfig);
    m_eff.categoryButtonSize = m_config->getEffectiveCategoryButtonSize(m_libConfig);
    m_eff.gridCellSize = m_config->getEffectiveGridCellSize(m_libConfig);
    m_eff.gridColumns = m_config->getEffectiveGridColumns(m_libConfig);
    m_eff.recentLimit = m_config->getEffectiveRecentLimit(m_libConfig);
    m_eff.recentEnabled = m_config->getEffectiveRecentEnabled(m_libConfig);
    m_eff.thumbnailCacheSize = m_config->getEffectiveThumbnailCacheSize(m_libConfig);
    m_eff.animateThumbnails = m_config->getEffectiveAnimateThumbnails(m_libConfig);
    m_eff.animatePreview = m_config->getEffectiveAnimatePreview(m_libConfig);
    m_eff.showFileTypeTag = m_config->getEffectiveShowFileTypeTag(m_libConfig);
    m_eff.showStickerName = m_config->getEffectiveShowStickerName(m_libConfig);
    m_eff.showStickerSize = m_config->getEffectiveShowStickerSize(m_libConfig);
    m_eff.showCategoryName = m_config->getEffectiveShowCategoryName(m_libConfig);
    m_eff.showCategoryCount = m_config->getEffectiveShowCategoryCount(m_libConfig);
    m_eff.highlightOnClick = m_config->getEffectiveHighlightOnClick(m_libConfig);
    m_eff.copyOnDoubleClick = m_config->getEffectiveCopyOnDoubleClick(m_libConfig);
    m_eff.keepOpenAfterCopy = m_config->getEffectiveKeepOpenAfterCopy(m_libConfig);
}

void MainWindow::applySettings() {
    refreshEffectiveSettings();
    m_sort.key = stickerSortKeyFromString(m_config->getSortKey());
    m_sort.ascending = stickerSortAscendingFromString(m_config->getSortOrder());
    QString savedSearch = m_searchInput->text();
    QString savedCatSearch = m_categorySearchInput->text();
    QString savedCat = m_currentCategory;

    m_thumbnailCache->setMaxSize(m_eff.thumbnailCacheSize);
    m_recents.setLimit(m_eff.recentLimit);

    populateCategories();
    recalculateGridColumns();

    if (!savedSearch.isEmpty()) {
        m_searchTimer->stop();
        m_searchInput->setText(savedSearch);
        m_searchTimer->stop();
        performSearch();
    } else if (!savedCat.isEmpty()) {
        showCategory(savedCat);
    }
    m_categorySearchInput->setText(savedCatSearch);
    m_sortDirty = false;
    syncSortControls();

    QTimer::singleShot(0, this, &MainWindow::updateCellVisibility);
}

void MainWindow::initUI() {
    QSize windowSize = m_eff.windowSize;
    QPoint windowPos = m_eff.windowPos;
    setGeometry(windowPos.x(), windowPos.y(), windowSize.width(), windowSize.height());
    Qt::WindowFlags flags = Qt::Window;
    if (m_eff.alwaysOnTop)
        flags |= Qt::WindowStaysOnTopHint;
    setWindowFlags(flags);
    // 标题跟随库路径，品牌名不翻译；语言切换时重新求值（路径本身不变）
    bindWindowTitle(this, [this] { return windowTitleText(); });

    QWidget *centralWidget = new QWidget(this);
    setCentralWidget(centralWidget);
    QHBoxLayout *mainLayout = new QHBoxLayout(centralWidget);
    mainLayout->setContentsMargins(5, 5, 5, 5);
    mainLayout->setSpacing(5);

    QWidget *leftPanel = createCategoryPanel();
    mainLayout->addWidget(leftPanel, 0);
    QWidget *rightPanel = createStickerPanel();
    mainLayout->addWidget(rightPanel, 1);

    QShortcut *escShortcut = new QShortcut(QKeySequence(Qt::Key_Escape), this);
    connect(escShortcut, &QShortcut::activated, this, &MainWindow::hide);
}

QString MainWindow::windowTitleText() const
{
    return QStringLiteral("Stickers Manager - ") + QFileInfo(m_libConfig.path).fileName();
}

QWidget *MainWindow::createCategoryPanel() {
    QWidget *panel = new QWidget();
    QVBoxLayout *layout = new QVBoxLayout(panel);
    layout->setContentsMargins(0, 0, 0, 0);
    int buttonSize = m_eff.categoryButtonSize;
    m_categoryPanel = panel;
    panel->setMaximumWidth(buttonSize + 20);
    panel->setMinimumWidth(buttonSize + 20);

    m_categorySearchInput = new QLineEdit();
    m_categorySearchInput->setObjectName("categorySearchInput");
    bindPlaceholder(m_categorySearchInput, [this] { return tr("Search..."); });
    m_categorySearchInput->setClearButtonEnabled(true);
    connect(m_categorySearchInput, &QLineEdit::textChanged, this, &MainWindow::onCategorySearchTextChanged);
    layout->addWidget(m_categorySearchInput);

    m_categoryScroll = new QScrollArea();
    m_categoryScroll->setWidgetResizable(true);
    m_categoryScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_categoryScroll->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    m_categoryContainer = new QWidget();
    m_categoryLayout = new QVBoxLayout(m_categoryContainer);
    m_categoryLayout->setAlignment(Qt::AlignTop);
    m_categoryLayout->setSpacing(8);
    m_categoryLayout->setContentsMargins(5, 5, 5, 5);
    m_categoryScroll->setWidget(m_categoryContainer);
    layout->addWidget(m_categoryScroll);
    return panel;
}

QWidget *MainWindow::createStickerPanel() {
    QWidget *panel = new QWidget();
    QVBoxLayout *layout = new QVBoxLayout(panel);
    layout->setContentsMargins(0, 0, 0, 0);

    m_searchInput = new QLineEdit();
    m_searchInput->setObjectName("stickerSearchInput");
    bindPlaceholder(m_searchInput, [this] { return tr("Search..."); });
    m_searchInput->setClearButtonEnabled(true);
    connect(m_searchInput, &QLineEdit::textChanged, this, &MainWindow::onSearchTextChanged);

    // 顶部工具栏：搜索框占满剩余宽度（即"压缩搜索框"），排序键 + 升降在右侧。
    auto *toolbar = new QHBoxLayout;
    toolbar->setContentsMargins(0, 0, 0, 0);
    toolbar->setSpacing(4);
    toolbar->addWidget(m_searchInput, 1);

    m_sortKeyCombo = new QComboBox();
    m_sortKeyCombo->setObjectName("sortKeyCombo");
    m_sortKeyCombo->addItem(QString(), "name");
    m_sortKeyCombo->addItem(QString(), "date");
    m_sortKeyCombo->addItem(QString(), "size");
    m_sortKeyCombo->setSizeAdjustPolicy(QComboBox::AdjustToContents);
    bindTranslation(m_sortKeyCombo, [this] {
        for (int i = 0; i < m_sortKeyCombo->count(); ++i) {
            const QString key = m_sortKeyCombo->itemData(i).toString();
            if (key == QLatin1String("name"))
                m_sortKeyCombo->setItemText(i, tr("Name"));
            else if (key == QLatin1String("date"))
                m_sortKeyCombo->setItemText(i, tr("Date"));
            else if (key == QLatin1String("size"))
                m_sortKeyCombo->setItemText(i, tr("Size"));
        }
    });
    connect(m_sortKeyCombo, &QComboBox::activated,
            this, &MainWindow::onSortKeyChanged);
    toolbar->addWidget(m_sortKeyCombo);

    m_sortOrderButton = new QToolButton();
    m_sortOrderButton->setObjectName("sortOrderButton");
    m_sortOrderButton->setAutoRaise(true);
    m_sortOrderButton->setArrowType(Qt::UpArrow);
    connect(m_sortOrderButton, &QToolButton::clicked,
            this, &MainWindow::onSortOrderToggled);
    toolbar->addWidget(m_sortOrderButton);

    layout->addLayout(toolbar);
    syncSortControls();

    m_stickerScroll = new QScrollArea();
    m_stickerScroll->setWidgetResizable(false);
    m_stickerScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_stickerScroll->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    m_stickerContainer = new QWidget();
    m_stickerScroll->setWidget(m_stickerContainer);
    connect(m_stickerScroll->verticalScrollBar(), &QScrollBar::valueChanged,
            this, &MainWindow::updateCellVisibility);
    layout->addWidget(m_stickerScroll);

    return panel;
}

void MainWindow::loadLibrary() {
    QString libraryPath = m_libConfig.path;
    if (libraryPath.isEmpty() || !QDir(libraryPath).exists()) {
        libraryPath = FileDialogHelper::pickDirectory(this, tr("Select Stickers Library"),
            QDir::homePath());
        if (libraryPath.isEmpty()) return;
        const QString oldPath = m_libConfig.path;
        m_libConfig.path = libraryPath;
        // addLibrary：同 id 条目 → 原地更新 path（失效路径替换，不追加死路径）；否则补 id 追加；
        // canonical 查重。返回 false = 挑中的文件夹已是现有库
        if (!m_config->addLibrary(m_libConfig)) {
            m_libConfig.path = oldPath; // 回退，避免本窗口与配置指向不同路径
            QMessageBox::warning(this, tr("Library Already Exists"),
                tr("\"%1\" is already one of your libraries.\nPick a different folder.")
                    .arg(QDir(libraryPath).dirName()));
            return;
        }
        m_config->saveConfig();
        m_recents.load(m_libConfig.path, QFileInfo(m_config->getConfigPath()).absolutePath());
        m_recents.setLimit(m_eff.recentLimit);
    }
    // loadLibrary 可能替换了失效路径（构造期标题用的是旧路径），以实际路径刷新
    setWindowTitle(windowTitleText());
    if (m_library->setLibraryPath(libraryPath)) {
        populateCategories();
    }
}

void MainWindow::populateCategories(bool activateDefaultView)
{
    QLayoutItem *child;
    while ((child = m_categoryLayout->takeAt(0)) != nullptr) {
        if (child->widget()) delete child->widget();
        delete child;
    }
    m_categoryButtons.clear();
    m_pendingCategoryButtons.clear();

    QMap<QString, QVector<QString> > categories = m_library->getCategories();
    int buttonSize = m_eff.categoryButtonSize;
    if (m_categoryPanel) {
        m_categoryPanel->setMaximumWidth(buttonSize + 20);
        m_categoryPanel->setMinimumWidth(buttonSize + 20);
    }

    auto addCategoryButton = [&](const QString &categoryName, const QString &firstSticker,
                                 int count, bool showClock = false,
                                 const QString &displayName = QString()) {
        CategoryButton *button = new CategoryButton(categoryName, buttonSize);
        if (!displayName.isEmpty() && displayName != categoryName)
            button->setDisplayName(displayName);
        button->setStickerCount(count);
        button->setShowName(m_eff.showCategoryName);
        button->setShowCount(m_eff.showCategoryCount);
        button->setShowClock(showClock);

        connect(button, &CategoryButton::clicked, this, &MainWindow::onCategoryClicked);
        connect(button, &CategoryButton::customContextMenuRequested,
                this, &MainWindow::onCategoryContextMenuRequested);
        m_categoryLayout->addWidget(button);
        m_categoryButtons[button] = categoryName;

        if (!firstSticker.isEmpty()) {
            QPixmap cached = m_thumbnailCache->get(firstSticker);
            if (!cached.isNull()) {
                button->setThumbnail(cached);
            } else {
                m_pendingCategoryButtons[firstSticker] = button;
                m_thumbnailCache->loadThumbnailAsync(firstSticker, QSize(buttonSize, buttonSize));
            }
        }
    };

    // Recent pseudo-category first — hidden entirely when there are no usage records
    // or when the Recent feature is disabled (default or per-library override)
    QVector<QString> recentPaths = m_recents.paths();
    if (m_eff.recentEnabled && !recentPaths.isEmpty()) {
        addCategoryButton(kRecentCategoryName, QString(), recentPaths.size(), true, tr("Recent"));
    }

    for (const QString &categoryName: categories.keys()) {
        QVector<QString> stickers = categories[categoryName];
        if (stickers.isEmpty()) continue;
        addCategoryButton(categoryName, stickers.first(), stickers.size());
    }
    m_categoryLayout->addStretch();

    if (!activateDefaultView)
        return;

    if (m_eff.recentEnabled && !recentPaths.isEmpty())
        showCategory(kRecentCategoryName);
    else if (!categories.isEmpty())
        showCategory(categories.keys().first());
}

void MainWindow::showCategory(const QString &categoryName) {
    if (categoryName == kRecentCategoryName && !m_eff.recentEnabled)
        return;
    m_currentCategory = categoryName;
    m_viewingRecent = (categoryName == kRecentCategoryName);
    m_searchInput->clear();
    m_categorySearchInput->clear();
    syncSortControls();

    if (categoryName == kRecentCategoryName)
        displayStickers(m_recents.paths(), false);
    else
        displayStickers(m_library->getCategories().value(categoryName));
    QTimer::singleShot(0, this, &MainWindow::updateCellVisibility);
}

void MainWindow::displayStickers(const QVector<QString> &stickers, bool applySort)
{
    clearStickerCells();
    m_currentStickers = applySort ? sortedStickerPaths(stickers, m_sort) : stickers;

    relayoutGrid();
    QTimer::singleShot(0, this, &MainWindow::updateCellVisibility);
}

// 排序偏好变化后的重排：保持当前类目/搜索词，不调用 showCategory（它会清空两个搜索框）。
void MainWindow::refreshStickerView()
{
    if (isHidden()) {
        m_sortDirty = true;
        return;
    }
    m_sortDirty = false;

    const QString keyword = m_searchInput->text().trimmed();
    if (!keyword.isEmpty())
        displayStickers(m_library->searchStickers(keyword));
    else if (m_viewingRecent)
        displayStickers(m_recents.paths(), false);
    else if (!m_currentCategory.isEmpty())
        displayStickers(m_library->getCategories().value(m_currentCategory));

    if (m_stickerScroll)
        m_stickerScroll->verticalScrollBar()->setValue(0);
    QTimer::singleShot(0, this, &MainWindow::updateCellVisibility);
}

void MainWindow::syncSortControls()
{
    if (!m_sortKeyCombo || !m_sortOrderButton)
        return;

    const QString key = stickerSortKeyToString(m_sort.key);
    for (int i = 0; i < m_sortKeyCombo->count(); ++i) {
        if (m_sortKeyCombo->itemData(i).toString() == key) {
            m_sortKeyCombo->setCurrentIndex(i);
            break;
        }
    }

    m_sortOrderButton->setArrowType(m_sort.ascending ? Qt::UpArrow : Qt::DownArrow);
    m_sortOrderButton->setToolTip(m_sort.ascending ? tr("Ascending") : tr("Descending"));

    const bool enabled = !m_viewingRecent;
    m_sortKeyCombo->setEnabled(enabled);
    m_sortOrderButton->setEnabled(enabled);
    if (enabled)
        m_sortKeyCombo->setToolTip(tr("Sort key"));
    else
        m_sortKeyCombo->setToolTip(tr("Recent is always ordered by usage time."));
}

void MainWindow::onSortKeyChanged(int index)
{
    if (index < 0)
        return;
    // setter 只在值变化时 emit sortPreferenceChanged → 本窗口与其他窗口统一由
    // onSortPreferenceChanged 同步控件并重排，这里只落盘。
    m_config->setSortKey(m_sortKeyCombo->itemData(index).toString());
    m_config->saveSettings();
}

void MainWindow::onSortOrderToggled()
{
    m_config->setSortOrder(stickerSortOrderToString(!m_sort.ascending));
    m_config->saveSettings();
}

void MainWindow::onSortPreferenceChanged()
{
    m_sort.key = stickerSortKeyFromString(m_config->getSortKey());
    m_sort.ascending = stickerSortAscendingFromString(m_config->getSortOrder());
    syncSortControls();
    refreshStickerView();
}

void MainWindow::clearStickerCells() {
    for (auto it = m_cellMap.begin(); it != m_cellMap.end(); ++it)
        delete it.value();
    m_cellMap.clear();
    m_currentCells.clear();
}

void MainWindow::relayoutGrid() {
    int cellSize = m_eff.gridCellSize;
    int step = cellSize + m_gridSpacing;
    int scrollWidth = m_stickerScroll->viewport()->width();

    int cols = scrollWidth / step;
    if (cols < 1)
        cols = 1;
    cols = qMax(m_eff.gridColumns, cols);
    m_gridColumns = cols;

    int count = m_currentStickers.size();
    int rows = (count + cols - 1) / cols;
    int contentW = qMax(scrollWidth, 10 + cols * cellSize + (cols - 1) * m_gridSpacing);
    int contentH = 10 + rows * cellSize + (rows > 0 ? (rows - 1) * m_gridSpacing : 0);
    m_stickerContainer->setFixedSize(contentW, contentH);

    // reposition existing cells for the new column layout
    for (int i = 0; i < count; ++i) {
        auto it = m_cellMap.constFind(m_currentStickers[i]);
        if (it == m_cellMap.constEnd())
            continue;
        StickerCell *cell = it.value();
        int row = i / cols, col = i % cols;
        cell->move(5 + col * step, 5 + row * step);
    }
}

void MainWindow::updateVisibleCells() {
    if (isBackgrounded())
        return;
    if (!m_stickerScroll || m_currentStickers.isEmpty())
        return;

    int cellSize = m_eff.gridCellSize;
    int step = cellSize + m_gridSpacing;
    int cols = m_gridColumns;

    int scrollVal = m_stickerScroll->verticalScrollBar()->value();
    int viewportH = m_stickerScroll->viewport()->height();
    const int margin = 1;

    int firstRow = qMax(0, scrollVal / step - margin);
    int lastRow = (scrollVal + viewportH) / step + margin;
    int firstIdx = qMax(0, firstRow * cols);
    int lastIdx = qMin(m_currentStickers.size() - 1, lastRow * cols + cols - 1);

    QSize targetSize(cellSize - 10, cellSize - 10);

    // create cells for the visible range
    for (int i = firstIdx; i <= lastIdx; ++i) {
        const QString &path = m_currentStickers[i];
        if (m_cellMap.contains(path))
            continue;

        StickerCell *cell = new StickerCell(path, cellSize, m_stickerContainer);
        cell->setAnimateEnabled(m_eff.animateThumbnails);
        cell->setShowTag(m_eff.showFileTypeTag);
        cell->setShowFileName(m_eff.showStickerName);
        cell->setShowFileSize(m_eff.showStickerSize);
        cell->setHighlightEnabled(m_eff.highlightOnClick);
        cell->setCopyOnDoubleClick(m_eff.copyOnDoubleClick);
        connect(cell, &StickerCell::clicked, this, &MainWindow::onStickerClicked);
        connect(cell, &StickerCell::doubleClicked, this, &MainWindow::onStickerDoubleClicked);
        connect(cell, &StickerCell::rightClicked, this, &MainWindow::onStickerRightClicked);
        connect(cell, &StickerCell::middleClicked, this, &MainWindow::onStickerMiddleClicked);
        cell->setToolTip(QFileInfo(path).fileName());

        int row = i / cols, col = i % cols;
        cell->move(5 + col * step, 5 + row * step);
        cell->show();

        m_currentCells.append(cell);
        m_cellMap[path] = cell;

        QPixmap cached = m_thumbnailCache->get(path);
        if (!cached.isNull() && cached.size() == targetSize) {
            cell->setThumbnail(cached);
        } else {
            m_thumbnailCache->loadThumbnailAsync(path, targetSize);
        }
    }

    // remove cells that scrolled far outside the visible range
    for (auto it = m_cellMap.begin(); it != m_cellMap.end();) {
        StickerCell *cell = it.value();
        int row = (cell->y() - 5) / step;
        if (row < firstRow || row > lastRow) {
            it = m_cellMap.erase(it);
            m_currentCells.removeAll(cell);
            delete cell;
        } else {
            ++it;
        }
    }
    m_highlightManager.refresh();
}

void MainWindow::onThumbnailLoaded(const QString &filePath, const QPixmap &pixmap)
{
    QMetaObject::invokeMethod(this, [this, filePath, pixmap]() {
        handleThumbnailLoaded(filePath, pixmap);
    }, Qt::QueuedConnection);
}

void MainWindow::handleThumbnailLoaded(const QString &filePath, const QPixmap &pixmap) {
    if (pixmap.isNull()) return;

    if (m_cellMap.contains(filePath)) {
        StickerCell *cell = m_cellMap[filePath];
        if (cell) {
            cell->setThumbnail(pixmap);
        }
    }

    if (m_pendingCategoryButtons.contains(filePath)) {
        CategoryButton *btn = m_pendingCategoryButtons[filePath];
        if (btn) {
            btn->setThumbnail(pixmap);
        }
        m_pendingCategoryButtons.remove(filePath);
    }
}

void MainWindow::applyWindowSettings() {
    setWindowFlag(Qt::WindowStaysOnTopHint, m_eff.alwaysOnTop);
    setGeometry(
        m_eff.windowPos.x(),
        m_eff.windowPos.y(),
        m_eff.windowSize.width(),
        m_eff.windowSize.height()
    );
}

void MainWindow::showWindow() {
    applyWindowSettings();
    if (isHidden()) {
        update();
        show();
        recalculateGridColumns();
    }
    raise();
    activateWindow();
}

void MainWindow::closeEvent(QCloseEvent *event) {
    hide();
    event->ignore();
}

void MainWindow::hideEvent(QHideEvent *event) {
    QMainWindow::hideEvent(event);
    // 预览是独立 top-level 窗口，不随父窗口一起隐藏 → 隐即关闭（不恢复，用户选定语义）
    closePreview();
    // 先记录释放前状态（movies 计数是 GIF 首屏播放的实证），再释放
    logMemoryState("hidden");
    // 隐藏即释放（量化见 docs/.ai/changelog [2026-10-25]）：GIF QMovie 是后台内存大头
    // （整文件字节 + 解码帧，实测 GIF 类目隐藏后 150MB 不回落），逐 cell 卸动画复用
    // scroll-out 路径；同时清空缩略图 LRU。cell 保留当前 pixmap → 重开零闪烁。
    suspendView();
    if (m_thumbnailCache)
        m_thumbnailCache->clear();
    logMemoryState("hidden-released");
    // decay 采样：判 private bytes 是"缓慢回落"（分配器滞留/碎片）还是"钉死"（真泄漏）
    for (int sec : {1, 5, 15, 60}) {
        QTimer::singleShot(sec * 1000, this, [this, sec]() {
            if (!isVisible())
                logMemoryState(qPrintable(QString("decay+%1s").arg(sec)));
        });
    }
}

void MainWindow::showEvent(QShowEvent *event) {
    QMainWindow::showEvent(event);
    // 隐藏期间收到的排序变更：显示时补一次重排
    if (m_sortDirty)
        refreshStickerView();
    // 恢复视口内 cell 的动画加载（hide 时被置为 out-of-viewport）
    updateCellVisibility();
    logMemoryState("shown");
}

void MainWindow::changeEvent(QEvent *event) {
    if (event->type() == QEvent::WindowStateChange) {
        // 最小化不会触发 hideEvent（Qt 只在显式隐藏/关闭时发）：同样挂起动画，
        // 否则后台最小化的窗口里的 GIF 仍会持续解码烧 CPU。
        if (isMinimized()) {
            suspendView();
        } else if (isVisible()) {
            QTimer::singleShot(0, this, &MainWindow::updateCellVisibility);
        }
    }
    if (event->type() == QEvent::LanguageChange) {
        // Recent 的内部 key 固定为 "Recent"，只刷新显示名；其余按钮的显示名就是类目名
        for (auto it = m_categoryButtons.begin(); it != m_categoryButtons.end(); ++it) {
            if (it.value() == kRecentCategoryName)
                it.key()->setDisplayName(tr("Recent"));
        }
        // 类目搜索按显示名匹配，语言切换后按当前筛选文本重新应用
        onCategorySearchTextChanged(m_categorySearchInput->text());
        // 排序控件 tooltip（升序/降序/Recent 说明）是状态型文案，需要重译
        syncSortControls();
    }
    QMainWindow::changeEvent(event);
}

// 内存量化埋点：hide/show 时输出本窗口驻留明细（缩略图缓存、单元格 pixmap、GIF movie）
void MainWindow::logMemoryState(const char *reason) {
    if (!m_thumbnailCache)
        return;
    const auto st = m_thumbnailCache->stats();
    qint64 cellBytes = 0;
    int movies = 0;
    for (auto *cell : std::as_const(m_cellMap)) {
        cellBytes += cell->pixmapBytes();
        if (cell->isAnimationLoaded())
            ++movies;
    }
    qint64 catBytes = 0;
    const auto catButtons = m_categoryButtons.keys();
    for (auto *btn : catButtons)
        catBytes += btn->pixmapBytes();
    qint64 priv = 0, ws = 0;
    processMemoryUsage(&priv, &ws);
    qInfo() << "[mem]" << reason
            << "lib=" << QFileInfo(m_libConfig.path).fileName()
            << "cells=" << m_cellMap.size()
            << "cellPixKB=" << cellBytes / 1024
            << "movies=" << movies
            << "catBtn=" << m_categoryButtons.size()
            << "catPixKB=" << catBytes / 1024
            << "cache=" << st.count << "/" << m_thumbnailCache->maxSize()
            << "cachePixKB=" << st.bytes / 1024
            << "mCreated=" << animationMoviesCreated()
            << "mDestroyed=" << animationMoviesDestroyed()
            << "privMB=" << priv / (1024 * 1024)
            << "wsMB=" << ws / (1024 * 1024);
}

void MainWindow::reloadLibrary() {
    qDebug() << "Reloading library...";
    if (m_library) {
        m_recents.load(m_libConfig.path, QFileInfo(m_config->getConfigPath()).absolutePath());
        m_recents.setLimit(m_eff.recentLimit);
        if (m_library->scanLibrary()) {
            populateCategories();
            recalculateGridColumns();
        }
    }
}

void MainWindow::performSearch() {
    QString keyword = m_searchInput->text().trimmed();
    if (keyword.isEmpty()) {
        if (!m_currentCategory.isEmpty()) showCategory(m_currentCategory);
        return;
    }
    // 搜索结果按当前排序显示；从 Recent 发起搜索也视为普通视图（排序控件恢复可用）
    m_viewingRecent = false;
    syncSortControls();
    displayStickers(m_library->searchStickers(keyword));
    QTimer::singleShot(0, this, &MainWindow::updateCellVisibility);
}

void MainWindow::onSearchTextChanged(const QString &text) {
    if (text.isEmpty()) {
        if (!m_currentCategory.isEmpty()) showCategory(m_currentCategory);
    } else {
        m_searchTimer->stop();
        m_searchTimer->start(m_config->getSearchDelayMs());
    }
}

void MainWindow::onCategorySearchTextChanged(const QString &text) {
    for (auto it = m_categoryButtons.begin(); it != m_categoryButtons.end(); ++it) {
        CategoryButton *button = it.key();
        const QString displayName = button->displayName();
        if (text.isEmpty() || displayName.contains(text, Qt::CaseInsensitive)) {
            button->show();
        } else {
            button->hide();
        }
    }
}

void MainWindow::onCategoryClicked() {
    CategoryButton *button = qobject_cast<CategoryButton *>(sender());
    if (button && m_categoryButtons.contains(button)) {
        showCategory(m_categoryButtons[button]);
    }
}

void MainWindow::onCategoryContextMenuRequested(const QPoint &pos) {
    auto *button = qobject_cast<CategoryButton *>(sender());
    if (!button || !m_categoryButtons.contains(button))
        return;
    if (m_categoryButtons[button] != kRecentCategoryName)
        return;

    CustomMenu menu(this);
    QAction *clearAct = menu.addAction(tr("Clear Recent Records"));
    if (menu.exec(button->mapToGlobal(pos)) == clearAct) {
        m_recents.clear();
        populateCategories();
    }
}

void MainWindow::onStickerClicked(const QString &filePath) {
    m_highlightManager.setHighlightedPath(m_eff.highlightOnClick ? filePath : QString());
    // 预览开着 → 内容跟随点击的 cell（点 cell → 预览切图）
    if (m_previewDlg)
        m_previewDlg->setCurrentFile(categorySiblings(filePath), filePath);
}

// 中键（受 SuzuEmojy 启发）：先关预览，再高亮 cell（与左/右键同一套 highlightOnClick 语义），
// 最后打开资源管理器到文件所在文件夹并选中该文件。
// 关预览必须在 setHighlightedPath **之前**：closePreview() → finished → onPreviewClosed() 会 clearHighlight()，
// 顺序反了高亮刚设就被清掉。
// Qt6 两参数形式 explorer.exe /select, "<path>" → 与手输 explorer /select,"<path>" 同构。
void MainWindow::onStickerMiddleClicked(const QString &filePath) {
    closePreview();
    m_highlightManager.setHighlightedPath(m_eff.highlightOnClick ? filePath : QString());

    const QFileInfo fi(filePath);
    if (!fi.exists()) {
        qWarning() << "[MiddleClick] file does not exist:" << filePath;
        TrayIcon::showMessage(tr("Warning"), tr("File not found: %1").arg(filePath));
        return;
    }
    const QString native = QDir::toNativeSeparators(fi.absoluteFilePath());
    if (!QProcess::startDetached("explorer.exe", QStringList() << "/select," << native))
        qWarning() << "[MiddleClick] failed to launch explorer for" << native;
}

// 关闭预览窗口：accept() 同步触发 finished → onPreviewClosed()（置空 m_previewDlg 并清高亮），
// 这里的再次置空是防御性的，保证 m_previewDlg 不悬空。
// 调用点三处：右键 toggle 关闭、hideEvent（窗口隐藏即关，不恢复）、中键打开资源管理器前。
void MainWindow::closePreview() {
    if (m_previewDlg) {
        m_previewDlg->accept();
        m_previewDlg = nullptr;
    }
}

// 文件所在类目的贴纸列表（右键开预览 / 预览跟随点击共用）。
// 与网格显示同一套排序，预览左右切换顺序才一致。
QVector<QString> MainWindow::categorySiblings(const QString &filePath) const {
    return sortedStickerPaths(
        m_library->getCategories().value(QFileInfo(filePath).dir().dirName()), m_sort);
}

void MainWindow::onStickerRightClicked(const QString &filePath) {
    m_highlightManager.setHighlightedPath(m_eff.highlightOnClick ? filePath : QString());
    if (m_previewDlg) {
        closePreview();
    } else {
        m_previewDlg = new ImagePreviewDialog(filePath, m_eff.animatePreview,
                                              categorySiblings(filePath), this);
        connect(m_previewDlg, &ImagePreviewDialog::finished,
                this, &MainWindow::onPreviewClosed);
        connect(m_previewDlg, &ImagePreviewDialog::currentFileChanged,
                this, &MainWindow::onPreviewFileChanged);
        m_previewDlg->show();
    }
}

void MainWindow::onPreviewFileChanged(const QString &filePath) {
    qDebug() << "[PREVIEW] onPreviewFileChanged:" << filePath << "highlightOnClick:" << m_eff.highlightOnClick;
    int idx = m_currentStickers.indexOf(filePath);
    if (idx >= 0) {
        int cols = m_gridColumns;
        int cellSize = m_eff.gridCellSize;
        int step = cellSize + m_gridSpacing;
        int row = idx / cols;
        int targetY = 5 + row * step;
        qDebug() << "[PREVIEW] scroll to row" << row << "targetY" << targetY;
        m_stickerScroll->verticalScrollBar()->setValue(targetY);
        updateVisibleCells();
    }
    m_highlightManager.setHighlightedPath(m_eff.highlightOnClick ? filePath : QString());
}

void MainWindow::onPreviewClosed() {
    m_previewDlg = nullptr;
    m_highlightManager.clearHighlight();
}

void MainWindow::onStickerDoubleClicked(const QString &filePath) {
    if (m_eff.recentEnabled) {
        m_recents.recordUse(filePath);
        if (!refreshRecentButton()) {
            // 首次使用：Recent 按钮还不存在，重建类目面板。
            // 保持打开时不能顺带切到 Recent（会打断连续复制），只刷新左侧按钮。
            populateCategories(!m_eff.keepOpenAfterCopy);
        } else if (m_currentCategory == kRecentCategoryName) {
            displayStickers(m_recents.paths(), false);
        }
    }
    if (!m_eff.keepOpenAfterCopy)
        hide();
}

bool MainWindow::refreshRecentButton() {
    CategoryButton *recentBtn = nullptr;
    for (auto it = m_categoryButtons.begin(); it != m_categoryButtons.end(); ++it) {
        if (it.value() == kRecentCategoryName) {
            recentBtn = it.key();
            break;
        }
    }
    if (!recentBtn)
        return false;

    recentBtn->setStickerCount(m_recents.paths().size());
    return true;
}

void MainWindow::delayedSearch() {
    performSearch();
}

bool MainWindow::isBackgrounded() const
{
    return !isVisible() || isMinimized();
}

void MainWindow::suspendView()
{
    for (auto *cell : std::as_const(m_cellMap))
        cell->setInViewport(false);
}

void MainWindow::updateCellVisibility() {
    if (!m_stickerScroll) return;
    if (isBackgrounded()) {
        suspendView();
        return;
    }
    updateVisibleCells();
    QRect viewportRect = m_stickerScroll->viewport()->rect();
    for (StickerCell *cell : m_currentCells) {
        QRect cellRect(cell->mapTo(m_stickerScroll->viewport(), QPoint(0, 0)), cell->size());
        cell->setInViewport(viewportRect.intersects(cellRect));
    }
}

void MainWindow::resizeEvent(QResizeEvent *event) {
    QMainWindow::resizeEvent(event);
    recalculateGridColumns();
    updateCellVisibility();
}

void MainWindow::recalculateGridColumns() {
    if (!m_stickerScroll || !m_stickerContainer)
        return;

    int cellSize = m_eff.gridCellSize;
    int step = cellSize + m_gridSpacing;
    int scrollWidth = m_stickerScroll->viewport()->width();

    int calculatedColumns = scrollWidth / step;
    if (calculatedColumns < 1)
        calculatedColumns = 1;
    int newColumns = qMax(m_eff.gridColumns, calculatedColumns);

    if (newColumns != m_gridColumns) {
        m_gridColumns = newColumns;
        relayoutGrid();
        updateCellVisibility();
    } else {
        relayoutGrid();
    }
}