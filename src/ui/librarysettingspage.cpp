#include "librarysettingspage.h"
#include "configmanager.h"
#include "hotkeycapture.h"
#include "convertcodetostring.hpp"
#include "settingswidgets.h"
#include "i18n.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLineEdit>
#include <QCheckBox>
#include <QPushButton>
#include <QSpinBox>
#include <QComboBox>
#include <QGroupBox>
#include <QFormLayout>
#include <QFileDialog>
#include <QJsonArray>
#include <QJsonObject>
#include <QDir>
#include <QFileInfo>
#include <QLabel>
#include <QScrollArea>
#include <QScrollBar>
#include <QStyle>
#include <QMessageBox>
#include <QSize>
#include <QDrag>
#include <QMimeData>
#include <QDragEnterEvent>
#include <QDragMoveEvent>
#include <QDropEvent>
#include <QMouseEvent>
#include <QApplication>
#include <QTimer>
#include <QFontDatabase>
#include <QTableWidget>
#include <QHeaderView>
#include <QFutureWatcher>
#include <QtConcurrent>
#include <functional>

#include "imageloader.h"
#include "fsutil.hpp"

static LibraryStats computeLibraryStats(const QString &libPath)
{
    struct CatInfo
    {
        int count = 0;
        qint64 bytes = 0;
    };
    LibraryStats stats;
    QDir rootDir(libPath);
    if (!rootDir.exists())
        return stats;

    QHash<QString, CatInfo> info;
    QStringList order;
    forEachStickerFile(libPath, [&](const QString &categoryName, const QFileInfo &fi) {
        if (!info.contains(categoryName)) {
            info[categoryName] = CatInfo{};
            order.append(categoryName);
        }
        info[categoryName].bytes += fi.size();
        if (ImageLoader::isFormatSupported(fi.absoluteFilePath()))
            ++info[categoryName].count;
    });

    stats.valid = true;
    stats.dirName = rootDir.dirName();
    stats.categoryCount = order.size();
    for (const QString &categoryName : order) {
        const CatInfo &cat = info[categoryName];
        stats.categories.append({categoryName, cat.count, cat.bytes});
        stats.totalBytes += cat.bytes;
        stats.stickerCount += cat.count;
    }
    return stats;
}

// 结构提示文案：英文为源语言（E2E 脚本依赖这些原文），其余语言查 .qm。
static QString structureMessage(StructureStatus status)
{
    switch (status) {
    case StructureStatus::Ok:
        return QString();
    case StructureStatus::MissingFolder:
        return QCoreApplication::translate("LibrarySettingsPage", "Folder not found");
    case StructureStatus::NoCategories:
        return QCoreApplication::translate(
            "LibrarySettingsPage",
            "No category folders found - stickers must be in subfolders "
            "(only direct subfolders are scanned)");
    case StructureStatus::NoImages:
        return QCoreApplication::translate(
            "LibrarySettingsPage",
            "No images in the category folders - only direct subfolders "
            "are scanned, deeper folders are not read");
    }
    return QString();
}

// 结构检查（TODO ②）：库路径能否被 scanLibrary 解析出内容。
// 判定口径：0 个直接子目录，或直接子目录里没有支持格式的图片
// （图片埋在更深层目录 = 直接子目录里没有，同样命中；扫描只解析到直接子目录）。
static StructureCheck checkLibraryStructure(const QString &libPath)
{
    StructureCheck r;
    r.path = libPath.trimmed();
    const QDir root(r.path);
    if (r.path.isEmpty() || !root.exists()) {
        r.status = StructureStatus::MissingFolder;
        return r;
    }
    // 与 StickerLibrary::scanLibrary 完全一致的类目枚举：只取直接子目录（不含隐藏）
    const QStringList categoryDirs = root.entryList(QDir::Dirs | QDir::NoDotAndDotDot);
    if (categoryDirs.isEmpty()) {
        r.status = StructureStatus::NoCategories;
        return r;
    }
    bool hasImage = false;
    for (const QString &name : categoryDirs) {
        const auto files = QDir(r.path + '/' + name).entryInfoList(QDir::Files);
        for (const QFileInfo &fi : files) {
            if (isPreviewFile(fi.fileName()))
                continue;
            if (ImageLoader::isFormatSupported(fi.absoluteFilePath())) {
                hasImage = true;
                break;
            }
        }
        if (hasImage)
            break;
    }
    if (!hasImage) {
        r.status = StructureStatus::NoImages;
        return r;
    }
    return r; // Ok = 结构正常
}

static const char *kLibraryDragMime = "application/x-stickersmanager-library";
static const char *kCardDragStyle = "QGroupBox { border: 2px dashed #3a7bd5; background: rgba(58, 123, 213, 0.08); }";
static const char *kCardFlashStyle = "QGroupBox { border: 2px solid #3a7bd5; background: rgba(58, 123, 213, 0.10); }";

class DraggableLibraryCard : public QGroupBox
{
public:
    explicit DraggableLibraryCard(QWidget *parent = nullptr) : QGroupBox(parent) {}

    int m_listIndex = -1;
    std::function<void(int, int)> reorderCallback;

    void setDragging(bool dragging)
    {
        m_dragging = dragging;
        if (dragging)
            setStyleSheet(QLatin1String(kCardDragStyle));
        else
            setStyleSheet(m_flash ? QLatin1String(kCardFlashStyle) : QString());
    }

    void flashDrop()
    {
        m_flash = true;
        setStyleSheet(QLatin1String(kCardFlashStyle));
        QTimer::singleShot(450, this, [this]()
                           {
            m_flash = false;
            if (!m_dragging)
                setStyleSheet(QString()); });
    }

protected:
    bool eventFilter(QObject *watched, QEvent *event) override
    {
        if (event->type() == QEvent::MouseButtonPress ||
            event->type() == QEvent::MouseMove ||
            event->type() == QEvent::MouseButtonRelease)
        {
            handleMouseEvent(static_cast<QMouseEvent *>(event));
        }
        return QGroupBox::eventFilter(watched, event);
    }

    void mousePressEvent(QMouseEvent *event) override
    {
        handleMouseEvent(event);
        QGroupBox::mousePressEvent(event);
    }

    void mouseMoveEvent(QMouseEvent *event) override
    {
        handleMouseEvent(event);
        QGroupBox::mouseMoveEvent(event);
    }

private:
    void handleMouseEvent(QMouseEvent *event)
    {
        if (event->type() == QEvent::MouseButtonPress && event->button() == Qt::LeftButton)
        {
            m_pressPos = event->globalPosition();
        }
        else if (event->type() == QEvent::MouseMove &&
                 (event->buttons() & Qt::LeftButton) &&
                 (event->globalPosition() - m_pressPos).manhattanLength() >= QApplication::startDragDistance())
        {
            auto *mime = new QMimeData;
            mime->setData(QLatin1String(kLibraryDragMime), QByteArray::number(m_listIndex));
            auto *drag = new QDrag(this);
            drag->setMimeData(mime);
            int origIndex = m_listIndex;
            setDragging(true);
            Qt::DropAction action = drag->exec(Qt::MoveAction);
            setDragging(false);
            if (action == Qt::IgnoreAction && m_listIndex != origIndex && reorderCallback)
                reorderCallback(m_listIndex, origIndex);
            if (action == Qt::MoveAction)
                flashDrop();
        }
    }

    QPointF m_pressPos;
    bool m_dragging = false;
    bool m_flash = false;
};

class LibraryListContainer : public QWidget
{
public:
    explicit LibraryListContainer(QWidget *parent = nullptr) : QWidget(parent)
    {
        setAcceptDrops(true);
        m_autoScrollTimer = new QTimer(this);
        m_autoScrollTimer->setInterval(40);
        connect(m_autoScrollTimer, &QTimer::timeout, this, &LibraryListContainer::autoScroll);
    }

    std::function<void(int, int)> reorderCallback;

protected:
    void dragEnterEvent(QDragEnterEvent *event) override
    {
        if (event->mimeData()->hasFormat(QLatin1String(kLibraryDragMime)))
            event->acceptProposedAction();
    }

    void dragMoveEvent(QDragMoveEvent *event) override
    {
        if (!event->mimeData()->hasFormat(QLatin1String(kLibraryDragMime)))
            return;
        auto *card = dynamic_cast<DraggableLibraryCard *>(event->source());
        if (!card)
            return;
        int target = cardUnder(event->position().toPoint());
        if (target >= 0 && target != card->m_listIndex && reorderCallback)
            reorderCallback(card->m_listIndex, target);

        m_lastPos = event->position().toPoint();
        updateAutoScroll();
    }

    void dragLeaveEvent(QDragLeaveEvent *event) override
    {
        m_autoScrollTimer->stop();
        QWidget::dragLeaveEvent(event);
    }

    void dropEvent(QDropEvent *event) override
    {
        m_autoScrollTimer->stop();
        event->acceptProposedAction();
    }

private:
    void updateAutoScroll()
    {
        auto *sa = qobject_cast<QScrollArea *>(parentWidget() ? parentWidget()->parentWidget() : nullptr);
        auto *vbar = sa ? sa->verticalScrollBar() : nullptr;
        if (!sa || !vbar) {
            m_autoScrollTimer->stop();
            return;
        }
        const QPoint vp = mapTo(sa->viewport(), m_lastPos);
        const int edge = 40;
        if (vp.y() <= edge) {
            m_scrollDir = -1;
            m_autoScrollTimer->start();
        } else if (vp.y() >= sa->viewport()->height() - edge) {
            m_scrollDir = 1;
            m_autoScrollTimer->start();
        } else {
            m_autoScrollTimer->stop();
        }
    }

    void autoScroll()
    {
        auto *sa = qobject_cast<QScrollArea *>(parentWidget() ? parentWidget()->parentWidget() : nullptr);
        auto *vbar = sa ? sa->verticalScrollBar() : nullptr;
        if (!sa || !vbar) {
            m_autoScrollTimer->stop();
            return;
        }
        updateAutoScroll();
        if (m_autoScrollTimer->isActive())
            vbar->setValue(vbar->value() + m_scrollDir * 20);
    }

    int cardUnder(const QPoint &pos)
    {
        QWidget *w = childAt(pos);
        while (w)
        {
            if (auto *card = dynamic_cast<DraggableLibraryCard *>(w))
                return card->m_listIndex;
            w = w->parentWidget();
        }
        return -1;
    }

    QTimer *m_autoScrollTimer = nullptr;
    QPoint m_lastPos;
    int m_scrollDir = 0;
};

LibrarySettingsPage::LibrarySettingsPage(ConfigManager *config, QWidget *parent)
    : QWidget(parent), m_config(config)
{
    auto *root = new QVBoxLayout(this);

    auto *addBtn = new QPushButton;
    bindText(addBtn, [this] { return tr("+ Add Library"); });
    addBtn->setFixedWidth(200);
    auto *topLayout = new QHBoxLayout;
    topLayout->addStretch();
    topLayout->addWidget(addBtn);
    topLayout->addStretch();
    root->addLayout(topLayout);

    auto *scrollArea = new QScrollArea;
    scrollArea->setWidgetResizable(true);

    auto *content = new LibraryListContainer;
    content->reorderCallback = [this](int a, int b)
    { swapLibraries(a, b); };
    auto *contentLayout = new QVBoxLayout(content);
    m_listLayout = new QVBoxLayout;
    contentLayout->addLayout(m_listLayout);
    contentLayout->addStretch();

    scrollArea->setWidget(content);
    root->addWidget(scrollArea);

    connect(addBtn, &QPushButton::clicked, this, &LibrarySettingsPage::addLibrary);

    buildFromConfig();
}

void LibrarySettingsPage::buildFromConfig() {
    m_libs.clear();
    auto libs = m_config->getLibraries();
    for (const auto &lib : libs)
        m_libs.append(LibraryEditWidgets{});
    rebuildList();
}

void LibrarySettingsPage::rebuildList() {
    while (auto *item = m_listLayout->takeAt(0)) {
        if (item->widget()) item->widget()->deleteLater();
        delete item;
    }

    auto libs = m_config->getLibraries();
    for (int i = 0; i < m_libs.size(); ++i) {
        // match config entry by path so unsaved reorders survive rebuilds
        LibraryConfig libCfg;
        QString path = m_libs[i].pathEdit ? m_libs[i].pathEdit->text() : QString();
        if (!path.isEmpty())
        {
            for (const auto &lib : libs)
            {
                if (lib.path == path)
                {
                    libCfg = lib;
                    break;
                }
            }
        }
        if (libCfg.path.isEmpty() && i < libs.size())
            libCfg = libs[i]; // first build: align with config order

        auto *card = new DraggableLibraryCard;
        card->m_listIndex = i;
        card->reorderCallback = [this](int a, int b)
        { swapLibraries(a, b); };
        auto *cardLayout = new QVBoxLayout(card);

        // drag handle
        auto *handle = new QLabel(":::");
        handle->setAlignment(Qt::AlignCenter);
        handle->setFixedHeight(18);
        handle->setCursor(Qt::SizeAllCursor);
        bindToolTip(handle, [this] { return tr("Drag to reorder"); });
        handle->setStyleSheet("QLabel { color: #999999; }");
        handle->installEventFilter(card);
        auto *handleRow = new QHBoxLayout;
        handleRow->addStretch();
        handleRow->addWidget(handle);
        handleRow->addStretch();
        cardLayout->addLayout(handleRow);

        // Row 1: path + browse
        auto *pathRow = new QHBoxLayout;
        auto *pathEdit = new QLineEdit(libCfg.path);
        bindPlaceholder(pathEdit, [this] { return tr("Path to sticker library..."); });
        pathEdit->setMinimumWidth(300);
        auto *browseBtn = new QPushButton;
        bindText(browseBtn, [this] { return tr("Browse"); });
        pathRow->addWidget(pathEdit);
        pathRow->addWidget(browseBtn);

        // 结构提示（黄字，TODO ②）：路径无效 / 无类目 / 直接子目录里没有图片时挂在 path 行下方。
        // 状态存成动态属性，语言切换时由绑定按当前语言重绘。
        auto *structHint = new QLabel(card);
        structHint->setWordWrap(true);
        structHint->setStyleSheet("QLabel { color: #c47f00; }");
        bindTranslation(structHint, [structHint] {
            const auto status = static_cast<StructureStatus>(
                structHint->property("structureStatus").toInt());
            const QString message = structureMessage(status);
            structHint->setText(message);
            structHint->setVisible(!message.isEmpty());
        });

        // Row 2: hotkey + enabled
        int idx = i;
        auto *hkRow = new QHBoxLayout;
        auto *hotkeyBtn = new HotkeyCaptureButton;
        hotkeyBtn->setConflictChecker([this, idx](const QString &hk) {
            return hotkeyInUse(idx, hk);
        });
        hotkeyBtn->setHotkey(libCfg.hotkey);
        auto *enabledCheck = new QCheckBox;
        bindText(enabledCheck, [this] { return tr("Enable Hotkey"); });
        enabledCheck->setChecked(libCfg.enabled);
        auto *delBtn = new QPushButton;
        bindText(delBtn, [this] { return tr("Delete"); });
        hkRow->addWidget(makeBoundLabel(this, [this] { return tr("Hotkey:"); }));
        hkRow->addWidget(hotkeyBtn, 1);
        hkRow->addWidget(enabledCheck);
        hkRow->addWidget(delBtn);

        // Overrides toggle
        auto *overrideToggle = new QPushButton(card);
        overrideToggle->setCheckable(true);
        overrideToggle->setChecked(false);
        bindText(overrideToggle, [this, overrideToggle] {
            return overrideToggle->isChecked() ? tr("Hide Overrides") : tr("Show Overrides");
        });

        // Override content
        auto *overrideWidget = new QWidget;
        auto *ovLayout = new QVBoxLayout(overrideWidget);
        ovLayout->setContentsMargins(0, 0, 0, 0);

        // -- Window overrides --
        auto *winOv = new QGroupBox;
        bindTitle(winOv, [this] { return tr("Window"); });
        auto *winOvForm = new QFormLayout(winOv);
        QJsonObject winSettings = libCfg.settings["window"].toObject();
        QPoint pos = winSettings["position"].toArray().size() == 2
                         ? QPoint(winSettings["position"].toArray()[0].toInt(),
                                  winSettings["position"].toArray()[1].toInt())
                         : m_config->getWindowPosition();
        QSize sz = winSettings["size"].toArray().size() == 2
                       ? QSize(winSettings["size"].toArray()[0].toInt(),
                               winSettings["size"].toArray()[1].toInt())
                       : m_config->getWindowSize();
        bool useCustom = winSettings.contains("customGeometry")
                             ? winSettings["customGeometry"].toBool()
                             : false;
        auto *useCustomGeometry = new QCheckBox(this);
        bindText(useCustomGeometry, [this] { return tr("Use custom geometry"); });
        useCustomGeometry->setChecked(useCustom);
        auto *winPosX = makeSpinBox(-9999, 9999, pos.x(), this);
        auto *winPosY = makeSpinBox(-9999, 9999, pos.y(), this);
        auto *winW = makeSpinBox(0, 9999, sz.width(), this);
        auto *winH = makeSpinBox(0, 9999, sz.height(), this);
        for (QSpinBox *sb : {winPosX, winPosY, winW, winH})
            sb->setEnabled(useCustom);
        connect(useCustomGeometry, &QCheckBox::toggled, this, [winPosX, winPosY, winW, winH](bool checked) {
            for (QSpinBox *sb : {winPosX, winPosY, winW, winH})
                sb->setEnabled(checked);
        });
        auto *alwaysOnTop = makeBoolCombo(
            winSettings.contains("alwaysOnTop")
                ? boolToCombo(winSettings["alwaysOnTop"].toBool())
                : "general", this);

        auto *posRow = new QHBoxLayout;
        posRow->addWidget(makeBoundLabel(this, [this] { return tr("X:"); }));
        posRow->addWidget(winPosX);
        posRow->addWidget(makeBoundLabel(this, [this] { return tr("Y:"); }));
        posRow->addWidget(winPosY);
        posRow->addStretch();
        auto *sizeRow = new QHBoxLayout;
        sizeRow->addWidget(makeBoundLabel(this, [this] { return tr("W:"); }));
        sizeRow->addWidget(winW);
        sizeRow->addWidget(makeBoundLabel(this, [this] { return tr("H:"); }));
        sizeRow->addWidget(winH);
        sizeRow->addStretch();

        winOvForm->addRow(useCustomGeometry);
        winOvForm->addRow(makeBoundLabel(this, [this] { return tr("Position:"); }), posRow);
        winOvForm->addRow(makeBoundLabel(this, [this] { return tr("Size:"); }), sizeRow);
        winOvForm->addRow(makeBoundLabel(this, [this] { return tr("Always on Top:"); }),
                          makeFieldRow(alwaysOnTop, this));
        ovLayout->addWidget(winOv);

        // -- UI overrides --
        auto *uiOv = new QGroupBox;
        bindTitle(uiOv, [this] { return tr("UI"); });
        auto *uiOvForm = new QFormLayout(uiOv);
        auto *ovGridCellSize = makeOverrideSpinBox(0, 400, libCfg.settings["ui"].toObject()["gridCellSize"].toInt(0), this);
        auto *ovCategoryBtnSize = makeOverrideSpinBox(0, 300, libCfg.settings["ui"].toObject()["categoryButtonSize"].toInt(0), this);
        auto *ovRecentLimit = makeOverrideSpinBox(0, 1000, libCfg.settings["ui"].toObject()["recentLimit"].toInt(0), this);
        auto *ovRecentEnabled = makeBoolCombo(
            libCfg.settings["ui"].toObject().contains("recentEnabled")
                ? boolToCombo(libCfg.settings["ui"].toObject()["recentEnabled"].toBool())
                : "general", this);
        uiOvForm->addRow(makeBoundLabel(this, [this] { return tr("Grid Cell Size:"); }),
                         makeFieldRow(ovGridCellSize, this));
        uiOvForm->addRow(makeBoundLabel(this, [this] { return tr("Category Button Size:"); }),
                         makeFieldRow(ovCategoryBtnSize, this));
        uiOvForm->addRow(makeBoundLabel(this, [this] { return tr("Recent Limit:"); }),
                         makeFieldRow(ovRecentLimit, this));
        uiOvForm->addRow(makeBoundLabel(this, [this] { return tr("Enable Recent Usage:"); }),
                         makeFieldRow(ovRecentEnabled, this));
        ovLayout->addWidget(uiOv);

        // -- Behavior overrides --
        auto *bhvOv = new QGroupBox;
        bindTitle(bhvOv, [this] { return tr("Behavior"); });
        auto *bhvOvForm = new QFormLayout(bhvOv);
        auto *ovCopyDbl = makeBoolCombo(
            libCfg.settings["behavior"].toObject().contains("copyOnDoubleClick")
                ? boolToCombo(libCfg.settings["behavior"].toObject()["copyOnDoubleClick"].toBool())
                : "general", this);
        auto *ovHighlight = makeBoolCombo(
            libCfg.settings["behavior"].toObject().contains("highlightOnClick")
                ? boolToCombo(libCfg.settings["behavior"].toObject()["highlightOnClick"].toBool())
                : "general", this);
        auto *ovAnimThumb = makeBoolCombo(
            libCfg.settings["behavior"].toObject().contains("animateThumbnails")
                ? boolToCombo(libCfg.settings["behavior"].toObject()["animateThumbnails"].toBool())
                : "general", this);
        auto *animThumbRow = new QWidget(this);
        auto *animThumbLayout = new QHBoxLayout(animThumbRow);
        animThumbLayout->setContentsMargins(0, 0, 0, 0);
        auto *animThumbInfoBtn = makeInfoButton(
            QT_TRANSLATE_NOOP("App", "Animate Thumbnails"),
            QT_TRANSLATE_NOOP("App",
                              "Enabling this may cause lag or stutter when the library contains "
                              "many animated files. It is not recommended to enable it when there "
                              "are too many animated files."),
            animThumbRow);
        animThumbLayout->addWidget(ovAnimThumb);
        animThumbLayout->addWidget(animThumbInfoBtn, 0, Qt::AlignLeft);
        animThumbLayout->addStretch();
        auto *ovAnimPrev = makeBoolCombo(
            libCfg.settings["behavior"].toObject().contains("animatePreview")
                ? boolToCombo(libCfg.settings["behavior"].toObject()["animatePreview"].toBool())
                : "general", this);
        auto *ovTag = makeBoolCombo(
            libCfg.settings["behavior"].toObject().contains("showFileTypeTag")
                ? boolToCombo(libCfg.settings["behavior"].toObject()["showFileTypeTag"].toBool())
                : "general", this);
        auto *ovStickerName = makeBoolCombo(
            libCfg.settings["behavior"].toObject().contains("showStickerName")
                ? boolToCombo(libCfg.settings["behavior"].toObject()["showStickerName"].toBool())
                : "general", this);
        auto *ovStickerSize = makeBoolCombo(
            libCfg.settings["behavior"].toObject().contains("showStickerSize")
                ? boolToCombo(libCfg.settings["behavior"].toObject()["showStickerSize"].toBool())
                : "general", this);
        auto *ovCategoryName = makeBoolCombo(
            libCfg.settings["behavior"].toObject().contains("showCategoryName")
                ? boolToCombo(libCfg.settings["behavior"].toObject()["showCategoryName"].toBool())
                : "general", this);
        auto *ovCategoryCount = makeBoolCombo(
            libCfg.settings["behavior"].toObject().contains("showCategoryCount")
                ? boolToCombo(libCfg.settings["behavior"].toObject()["showCategoryCount"].toBool())
                : "general", this);
        bhvOvForm->addRow(makeBoundLabel(this, [this] { return tr("Copy on Double-Click:"); }),
                          makeFieldRow(ovCopyDbl, this));
        bhvOvForm->addRow(makeBoundLabel(this, [this] { return tr("Highlight on Click:"); }),
                          makeFieldRow(ovHighlight, this));
        bhvOvForm->addRow(makeBoundLabel(this, [this] { return tr("Animate Thumbnails:"); }),
                          animThumbRow);
        bhvOvForm->addRow(makeBoundLabel(this, [this] { return tr("Animate Preview:"); }),
                          makeFieldRow(ovAnimPrev, this));
        bhvOvForm->addRow(makeBoundLabel(this, [this] { return tr("Show File Type Tag:"); }),
                          makeFieldRow(ovTag, this));
        bhvOvForm->addRow(makeBoundLabel(this, [this] { return tr("Show Sticker Name:"); }),
                          makeFieldRow(ovStickerName, this));
        bhvOvForm->addRow(makeBoundLabel(this, [this] { return tr("Show Sticker Size:"); }),
                          makeFieldRow(ovStickerSize, this));
        bhvOvForm->addRow(makeBoundLabel(this, [this] { return tr("Show Category Name:"); }),
                          makeFieldRow(ovCategoryName, this));
        bhvOvForm->addRow(makeBoundLabel(this, [this] { return tr("Show Category Count:"); }),
                          makeFieldRow(ovCategoryCount, this));
        ovLayout->addWidget(bhvOv);

        auto *resetBtn = new QPushButton(this);
        bindText(resetBtn, [this] { return tr("Reset"); });
        connect(resetBtn, &QPushButton::clicked, this, [this, useCustomGeometry, winPosX, winPosY, winW, winH,
                                                        alwaysOnTop, ovGridCellSize, ovCategoryBtnSize, ovRecentLimit,
                                                        ovRecentEnabled, ovCopyDbl, ovHighlight, ovAnimThumb, ovAnimPrev, ovTag,
                                                        ovStickerName, ovStickerSize, ovCategoryName, ovCategoryCount]() {
            useCustomGeometry->setChecked(false);
            QPoint defPos = m_config->getWindowPosition();
            QSize defSize = m_config->getWindowSize();
            winPosX->setValue(defPos.x());
            winPosY->setValue(defPos.y());
            winW->setValue(defSize.width());
            winH->setValue(defSize.height());
            alwaysOnTop->setCurrentIndex(0);
            ovGridCellSize->setValue(0);
            ovCategoryBtnSize->setValue(0);
            ovRecentLimit->setValue(0);
            ovRecentEnabled->setCurrentIndex(0);
            for (QComboBox *cb : {ovCopyDbl, ovHighlight, ovAnimThumb, ovAnimPrev, ovTag,
                                  ovStickerName, ovStickerSize, ovCategoryName, ovCategoryCount})
                cb->setCurrentIndex(0);
        });
        ovLayout->addWidget(resetBtn);

        overrideWidget->setVisible(false);

        LibraryEditWidgets w;
        w.pathEdit = pathEdit;
        w.hotkeyBtn = hotkeyBtn;
        w.enabledCheck = enabledCheck;
        w.useCustomGeometry = useCustomGeometry;
        w.winPosX = winPosX; w.winPosY = winPosY;
        w.winW = winW; w.winH = winH;
        w.alwaysOnTop = alwaysOnTop;
        w.gridCellSize = ovGridCellSize;
        w.categoryButtonSize = ovCategoryBtnSize;
        w.recentLimit = ovRecentLimit;
        w.recentEnabled = ovRecentEnabled;
        w.copyOnDblClick = ovCopyDbl;
        w.highlightOnClick = ovHighlight;
        w.animateThumbnails = ovAnimThumb;
        w.animatePreview = ovAnimPrev;
        w.showFileTypeTag = ovTag;
        w.showStickerName = ovStickerName;
        w.showStickerSize = ovStickerSize;
        w.showCategoryName = ovCategoryName;
        w.showCategoryCount = ovCategoryCount;
        w.overrideWidget = overrideWidget;
        w.libId = libCfg.id;
        m_libs[i] = w;

        cardLayout->addLayout(pathRow);
        cardLayout->addWidget(structHint);
        cardLayout->addLayout(hkRow);
        cardLayout->addWidget(overrideToggle);
        cardLayout->addWidget(overrideWidget);

        // Statistic stats toggle
        auto *statsToggle = new QPushButton(card);
        statsToggle->setCheckable(true);
        statsToggle->setChecked(false);
        bindText(statsToggle, [this, statsToggle] {
            return statsToggle->isChecked() ? tr("Hide Statistic") : tr("Show Statistic");
        });
        auto *statsWidget = new QWidget(card);
        statsWidget->setVisible(false);
        auto *statsLayout = new QVBoxLayout(statsWidget);
        statsLayout->setContentsMargins(0, 0, 0, 0);
        auto *statsLabel = new QLabel(statsWidget);
        statsLabel->setWordWrap(true);
        statsLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
        statsLabel->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
        statsLayout->addWidget(statsLabel);
        auto *statsTable = new QTableWidget(statsWidget);
        statsTable->setColumnCount(3);
        bindTranslation(statsTable, [this, statsTable] {
            statsTable->setHorizontalHeaderLabels({tr("Category"), tr("Stickers"), tr("Size")});
        });
        statsTable->horizontalHeader()->setDefaultAlignment(Qt::AlignCenter);
        statsTable->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
        statsTable->verticalHeader()->setVisible(false);
        statsTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
        statsTable->setSelectionMode(QAbstractItemView::NoSelection);
        statsTable->setAlternatingRowColors(true);
        statsTable->setVisible(false);
        statsLayout->addWidget(statsTable);
        auto *statsWatcher = new QFutureWatcher<LibraryStats>(card);
        connect(statsWatcher, &QFutureWatcher<LibraryStats>::finished, statsToggle,
                [this, statsToggle, statsLabel, statsTable, statsWatcher]()
                {
            if (!statsToggle->isChecked())
                return;
            renderStats(statsWatcher->result(), statsLabel, statsTable);
        });
        // 语言切换：用缓存的统计结果重绘（不重新扫描）
        bindTranslation(statsLabel, [this, statsToggle, statsLabel, statsTable, statsWatcher] {
            if (!statsToggle->isChecked() || !statsWatcher->isFinished())
                return;
            renderStats(statsWatcher->result(), statsLabel, statsTable);
        });
        connect(statsToggle, &QPushButton::toggled, this, [this, pathEdit, statsWidget, statsToggle, statsWatcher](bool checked)
                {
            statsToggle->setText(checked ? tr("Hide Statistic") : tr("Show Statistic"));
            statsWidget->setVisible(checked);
            if (!checked || statsWatcher->isRunning())
                return;
            QString path = pathEdit->text().trimmed();
            if (path.isEmpty() || !QDir(path).exists()) {
                QMessageBox::warning(this, tr("Library Structure"),
                    tr("Please set a valid library path first."));
                statsToggle->setChecked(false);
                return;
            }
            statsWatcher->setFuture(QtConcurrent::run([path]() { return computeLibraryStats(path); })); });
        cardLayout->addWidget(statsToggle);
        cardLayout->addWidget(statsWidget);

        w.statsToggle = statsToggle;
        w.statsWidget = statsWidget;
        w.statsLabel = statsLabel;
        w.statsTable = statsTable;
        w.statsWatcher = statsWatcher;

        // 结构检查（TODO ②）：每卡一个 watcher + QtConcurrent（照 stats 模式，不堵 UI）。
        // 注意字段直接写 m_libs[i] —— 上面 m_libs[i] = w 之后局部 w 不再回写
        auto *structWatcher = new QFutureWatcher<StructureCheck>(card);
        connect(structWatcher, &QFutureWatcher<StructureCheck>::finished, structHint,
                [pathEdit, structHint, structWatcher]() {
                    const StructureCheck r = structWatcher->result();
                    if (pathEdit->text().trimmed() != r.path)
                        return; // 检查期间路径已被改，等下一次触发覆盖
                    // 状态存属性，语言切换时由 structHint 的绑定重绘文案
                    structHint->setProperty("structureStatus", static_cast<int>(r.status));
                    const QString message = structureMessage(r.status);
                    structHint->setText(message);
                    structHint->setVisible(!message.isEmpty());
                });
        m_libs[i].structHint = structHint;
        m_libs[i].structWatcher = structWatcher;
        // 触发点 2/3：手动编辑路径（失焦 / Enter）。不用 textChanged —— 逐键输入会闪 Folder not found
        connect(pathEdit, &QLineEdit::editingFinished, structHint,
                [this, idx]() { startStructureCheck(idx); });
        // 触发点 1/3：建卡（打开对话框 / + Add Library / Save 后的 rebuildList 都走这里）
        startStructureCheck(i);

        connect(hotkeyBtn, &HotkeyCaptureButton::hotkeyChanged, this, &LibrarySettingsPage::validateAllHotkeys);
        connect(enabledCheck, &QCheckBox::toggled, this, &LibrarySettingsPage::validateAllHotkeys);
        connect(browseBtn, &QPushButton::clicked, this, [this, idx]() { browseLibrary(idx); });
        connect(delBtn, &QPushButton::clicked, this, [this, idx]() { removeLibrary(idx); });
        connect(overrideToggle, &QPushButton::toggled, this, [this, idx, overrideToggle](bool checked) {
            if (idx < m_libs.size() && m_libs[idx].overrideWidget)
                m_libs[idx].overrideWidget->setVisible(checked);
            overrideToggle->setText(checked ? tr("Hide Overrides") : tr("Show Overrides"));
        });

        m_listLayout->addWidget(card);
    }
    syncCardIndices();
    validateAllHotkeys();
}

void LibrarySettingsPage::renderStats(const LibraryStats &stats, QLabel *label,
                                      QTableWidget *table)
{
    if (!stats.valid || stats.categories.isEmpty()) {
        label->setText(tr("No categories found"));
        table->setVisible(false);
        table->setRowCount(0);
        return;
    }

    label->setText(tr("%1 (%2 categories)\nTotal: %3 stickers, %4")
                       .arg(stats.dirName)
                       .arg(stats.categoryCount)
                       .arg(stats.stickerCount)
                       .arg(formatBytes(stats.totalBytes)));
    table->setVisible(true);
    table->setRowCount(stats.categories.size());
    for (int r = 0; r < stats.categories.size(); ++r) {
        const LibraryStatsItem &entry = stats.categories[r];
        const QString cells[3] = {entry.category, QString::number(entry.count),
                                  formatBytes(entry.bytes)};
        for (int c = 0; c < 3; ++c) {
            auto *item = new QTableWidgetItem(cells[c]);
            item->setTextAlignment(Qt::AlignCenter);
            table->setItem(r, c, item);
        }
    }
}

void LibrarySettingsPage::swapLibraries(int a, int b)
{
    if (a < 0 || b < 0 || a >= m_libs.size() || b >= m_libs.size() || a == b)
        return;

    QLayoutItem *item = m_listLayout->takeAt(a);
    m_listLayout->insertItem(b, item);
    m_libs.swapItemsAt(a, b);

    // id is the order marker: renumber 0..n-1 in the new visual order
    for (int i = 0; i < m_libs.size(); ++i)
        m_libs[i].libId = i;

    syncCardIndices();
    validateAllHotkeys();
}

void LibrarySettingsPage::syncCardIndices()
{
    for (int i = 0; i < m_listLayout->count(); ++i)
    {
        if (auto *card = dynamic_cast<DraggableLibraryCard *>(m_listLayout->itemAt(i)->widget()))
            card->m_listIndex = i;
    }
}

// 结构检查触发点：对 index 卡的当前 path 异步跑 checkLibraryStructure（TODO ②）
void LibrarySettingsPage::startStructureCheck(int index)
{
    if (index < 0 || index >= m_libs.size())
        return;
    auto &w = m_libs[index];
    if (!w.structWatcher || !w.pathEdit)
        return;
    const QString path = w.pathEdit->text().trimmed();
    w.structWatcher->setFuture(QtConcurrent::run([path]() { return checkLibraryStructure(path); }));
}

void LibrarySettingsPage::addLibrary() {
    QString path = QFileDialog::getExistingDirectory(this, tr("Select Sticker Library Folder"),
        QString(), QFileDialog::ShowDirsOnly | QFileDialog::DontUseNativeDialog);
    if (path.isEmpty()) return;

    auto libs = m_config->getLibraries();
    QChar letter = QChar(static_cast<char>('E' + qMin(static_cast<int>(libs.size()), 25)));
    QString hk = QString("Ctrl+Shift+%1").arg(letter);
    LibraryConfig lib(path, hk, true);

    // 走 ConfigManager::addLibrary：它负责补 id（否则 id=-1 被排到数组首位 → 新卡片按
    // rebuildList 的 libs[i] 兜底取到旧库，显示成已有路径）+ canonical path 查重
    if (!m_config->addLibrary(lib)) {
        QMessageBox::information(this, tr("Library Already Exists"),
            tr("\"%1\" is already one of your libraries.").arg(QDir(path).dirName()));
        return;
    }

    LibraryEditWidgets w = {};
    m_libs.append(w);
    rebuildList();
}

void LibrarySettingsPage::removeLibrary(int index) {
    if (index < 0 || index >= m_libs.size()) return;
    QString path = m_libs[index].pathEdit ? m_libs[index].pathEdit->text() : QString();
    auto libs = m_config->getLibraries();
    if (!path.isEmpty())
    {
        for (int i = 0; i < libs.size(); ++i)
        {
            if (libs[i].path == path)
            {
                libs.remove(i);
                break;
            }
        }
    }
    m_config->setLibraries(libs);
    m_libs.remove(index);
    rebuildList();
}

void LibrarySettingsPage::browseLibrary(int index) {
    if (index < 0 || index >= m_libs.size()) return;
    QString path = QFileDialog::getExistingDirectory(this, tr("Select Sticker Library Folder"),
                                                     m_libs[index].pathEdit->text(),
        QFileDialog::ShowDirsOnly | QFileDialog::DontUseNativeDialog);
    if (!path.isEmpty()) {
        m_libs[index].pathEdit->setText(path);
        // 触发点 3/3：Browse 换了目录 → 重查结构
        startStructureCheck(index);
    }
}

LibraryConfig LibrarySettingsPage::collectOne(int index) const {
    if (index < 0 || index >= m_libs.size()) return {};

    const auto &w = m_libs[index];
    LibraryConfig lib;
    lib.id = w.libId;
    lib.path = w.pathEdit->text();
    lib.hotkey = w.hotkeyBtn->hotkey();
    lib.enabled = w.enabledCheck->isChecked();

    QJsonObject settings;

    // Window
    QJsonObject win;
    win["customGeometry"] = w.useCustomGeometry->isChecked();
    if (w.useCustomGeometry->isChecked()) {
        QJsonArray pos = {w.winPosX->value(), w.winPosY->value()};
        QJsonArray sz = {w.winW->value(), w.winH->value()};
        win["position"] = pos;
        win["size"] = sz;
    }
    if (w.alwaysOnTop->currentData().toString() != "general")
        win["alwaysOnTop"] = (w.alwaysOnTop->currentData().toString() == "on");
    if (!win.isEmpty()) settings["window"] = win;

    // UI
    QJsonObject ui;
    if (w.gridCellSize->value() != 0) ui["gridCellSize"] = w.gridCellSize->value();
    if (w.categoryButtonSize->value() != 0) ui["categoryButtonSize"] = w.categoryButtonSize->value();
    if (w.recentLimit->value() != 0) ui["recentLimit"] = w.recentLimit->value();
    if (w.recentEnabled->currentData().toString() != "general")
        ui["recentEnabled"] = (w.recentEnabled->currentData().toString() == "on");
    if (!ui.isEmpty()) settings["ui"] = ui;

    // Behavior
    QJsonObject bhv;
    auto setBool = [&](QComboBox *cb, const QString &key) {
        if (cb->currentData().toString() != "general")
            bhv[key] = (cb->currentData().toString() == "on");
    };
    setBool(w.copyOnDblClick, "copyOnDoubleClick");
    setBool(w.highlightOnClick, "highlightOnClick");
    setBool(w.animateThumbnails, "animateThumbnails");
    setBool(w.animatePreview, "animatePreview");
    setBool(w.showFileTypeTag, "showFileTypeTag");
    setBool(w.showStickerName, "showStickerName");
    setBool(w.showStickerSize, "showStickerSize");
    setBool(w.showCategoryName, "showCategoryName");
    setBool(w.showCategoryCount, "showCategoryCount");
    if (!bhv.isEmpty()) settings["behavior"] = bhv;

    lib.settings = settings;
    return lib;
}

void LibrarySettingsPage::validateAllHotkeys() {
    for (int i = 0; i < m_libs.size(); ++i) {
        bool conflict = false;
        if (m_libs[i].hotkeyBtn && m_libs[i].enabledCheck && m_libs[i].enabledCheck->isChecked())
            conflict = hotkeyInUse(i, m_libs[i].hotkeyBtn->hotkey());
        if (m_libs[i].hotkeyBtn)
            m_libs[i].hotkeyBtn->setConflict(conflict);
    }
}

bool LibrarySettingsPage::hotkeyInUse(int skipIdx, const QString &hk) const {
    if (hk.isEmpty()) return false;
    // 设置热键（启用时）也算占用：与 Base 页的检测双向对称
    if (m_config->getOpenSettingsHotkeyEnabled() &&
        !m_config->getOpenSettingsHotkey().isEmpty() &&
        ShortcutCompare::compareShortcutKeys(hk, m_config->getOpenSettingsHotkey()))
        return true;
    for (int j = 0; j < m_libs.size(); ++j) {
        if (j == skipIdx || !m_libs[j].hotkeyBtn || !m_libs[j].enabledCheck ||
            !m_libs[j].enabledCheck->isChecked())
            continue;
        if (ShortcutCompare::compareShortcutKeys(hk, m_libs[j].hotkeyBtn->hotkey()))
            return true;
    }
    return false;
}

bool LibrarySettingsPage::collectToConfig() {
    QVector<LibraryConfig> libs;
    libs.reserve(m_libs.size());
    for (int i = 0; i < m_libs.size(); ++i)
        libs.append(collectOne(i));

    // 重复路径校验：Browse 把某张卡片改成别的库的文件夹这条旁路也拦掉。
    // canonical 归一（大小写/分隔符/尾斜杠），目录不存在时退化为 cleanPath 便于比较
    auto pathKey = [](const QString &p) {
        const QString c = QDir(p).canonicalPath();
        return (c.isEmpty() ? QDir::cleanPath(p) : c).toLower();
    };
    for (int i = 0; i < libs.size(); ++i) {
        if (libs[i].path.isEmpty()) continue;
        const QString keyI = pathKey(libs[i].path);
        for (int j = i + 1; j < libs.size(); ++j) {
            if (libs[j].path.isEmpty()) continue;
            if (pathKey(libs[j].path) != keyI) continue;
            QMessageBox::warning(this, tr("Duplicate Library Path"),
                tr("Libraries \"%1\" and \"%2\" point to the same folder:\n%3\n"
                   "Change one of them before saving.")
                    .arg(QFileInfo(libs[i].path).fileName(),
                         QFileInfo(libs[j].path).fileName(),
                         libs[i].path));
            return false;
        }
    }

    for (int i = 0; i < libs.size(); ++i) {
        if (libs[i].hotkey.isEmpty() || !libs[i].enabled) continue;
        for (int j = i + 1; j < libs.size(); ++j) {
            if (libs[j].hotkey.isEmpty() || !libs[j].enabled) continue;
            if (ShortcutCompare::compareShortcutKeys(libs[i].hotkey, libs[j].hotkey)) {
                QMessageBox::warning(this, tr("Duplicate Hotkey"),
                    tr("Libraries \"%1\" and \"%2\" share the same hotkey: %3\n"
                       "Change one of them before saving.")
                        .arg(QFileInfo(libs[i].path).fileName(),
                             QFileInfo(libs[j].path).fileName(),
                             libs[i].hotkey));
                return false;
            }
        }
    }

    m_config->setLibraries(libs);
    return true;
}
