#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QCloseEvent>
#include <QShortcut>
#include <QScrollArea>
#include <QLineEdit>
#include <QTimer>
#include <QMap>
#include <QPointer>

#include "configmanager.h"
#include "stickerlibrary.h"
#include "thumbnailcache.h"
#include "stickercell.h"
#include "categorybutton.h"
#include "imagepreviewdialog.h"
#include "recentusage.h"
#include "highlighmanager.h"
#include "stickersort.h"

class QComboBox;
class QToolButton;

// Per-library effective settings, cached once per (config, lib) change so scroll
// hot paths don't re-resolve QJsonObject lookups for every cell.
struct EffectiveSettings {
    QSize windowSize;
    QPoint windowPos;
    bool alwaysOnTop = false;
    int categoryButtonSize = 90;
    int gridCellSize = 120;
    int gridColumns = 3;
    int recentLimit = 100;
    bool recentEnabled = true;
    int thumbnailCacheSize = 200;
    bool animateThumbnails = false;
    bool animatePreview = true;
    bool showFileTypeTag = true;
    bool showStickerName = true;
    bool showStickerSize = true;
    bool showCategoryName = true;
    bool showCategoryCount = true;
    bool highlightOnClick = true;
    bool copyOnDoubleClick = true;
    bool keepOpenAfterCopy = false;
};

class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    explicit MainWindow(ConfigManager *config, const LibraryConfig &libConfig, QWidget *parent = nullptr);
    ~MainWindow();

    void showWindow();
    void applyWindowSettings();

    LibraryConfig getLibraryConfig() const;
    void updateLibraryConfig(const LibraryConfig &lib);
    void applySettings();

public slots:
    void reloadLibrary();
    void performSearch();

protected:
    void closeEvent(QCloseEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;
    void hideEvent(QHideEvent *event) override;
    void showEvent(QShowEvent *event) override;
    void changeEvent(QEvent *event) override;

private slots:
    void onSearchTextChanged(const QString &text);
    void onCategorySearchTextChanged(const QString &text);
    void onCategoryClicked();
    void onCategoryContextMenuRequested(const QPoint &pos);
    void onStickerClicked(const QString &filePath);
    void onStickerDoubleClicked(const QString &filePath);
    void onStickerRightClicked(const QString &filePath);
    void onStickerMiddleClicked(const QString &filePath);
    void delayedSearch();
    void onThumbnailLoaded(const QString &filePath, const QPixmap &pixmap);
    void handleThumbnailLoaded(const QString &filePath, const QPixmap &pixmap);
    void onPreviewFileChanged(const QString &filePath);
    void onPreviewClosed();
    void onSortKeyChanged(int index);
    void onSortOrderToggled();
    void onSortPreferenceChanged();

private:
    void initUI();
    QString windowTitleText() const; // 品牌名不翻译，库目录名来自当前路径
    void logMemoryState(const char *reason); // 内存量化埋点（hide/show 时输出驻留明细）
    void refreshEffectiveSettings();
    bool isBackgrounded() const;
    void suspendView();
    QWidget *createCategoryPanel();
    QWidget *createStickerPanel();
    void loadLibrary();
    void populateCategories(bool activateDefaultView = true);
    void showCategory(const QString &categoryName);
    void displayStickers(const QVector<QString> &stickers, bool applySort = true);
    void refreshStickerView();
    void syncSortControls();
    void clearStickerCells();
    void relayoutGrid();
    void updateVisibleCells();
    void recalculateGridColumns();
    void updateCellVisibility();
    bool refreshRecentButton();
    void closePreview(); // 关闭预览窗口（幂等：m_previewDlg 已空则无操作）
    QVector<QString> categorySiblings(const QString &filePath) const; // 文件所在类目的贴纸列表

    ConfigManager *m_config;
    StickerLibrary *m_library;
    ThumbnailCache *m_thumbnailCache;
    RecentUsageStore m_recents;
    LibraryConfig m_libConfig;
    EffectiveSettings m_eff;

    QWidget *m_categoryPanel = nullptr;
    QScrollArea *m_categoryScroll;
    QWidget *m_categoryContainer;
    QVBoxLayout *m_categoryLayout;
    QScrollArea *m_stickerScroll;
    QWidget *m_stickerContainer;
    QLineEdit *m_searchInput;
    QLineEdit *m_categorySearchInput;
    QComboBox *m_sortKeyCombo = nullptr;
    QToolButton *m_sortOrderButton = nullptr;
    StickerSortOptions m_sort;
    bool m_sortDirty = false;    // 隐藏窗口收到排序变更：显示时再重排
    bool m_viewingRecent = false; // Recent 按使用时间，不参与排序（控件禁用）

    QTimer *m_searchTimer;
    QString m_currentCategory;
    QVector<QString> m_currentStickers;
    QVector<StickerCell *> m_currentCells;
    int m_gridColumns = 1;
    int m_gridSpacing = 8;

    QMap<CategoryButton *, QString> m_categoryButtons;
    QMap<QString, CategoryButton *> m_pendingCategoryButtons;
    QMap<QString, StickerCell *> m_cellMap;
    QPointer<ImagePreviewDialog> m_previewDlg;
    HighlightManager m_highlightManager;
};

#endif // MAINWINDOW_H
