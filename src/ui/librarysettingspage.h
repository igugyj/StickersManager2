#ifndef LIBRARYSETTINGSPAGE_H
#define LIBRARYSETTINGSPAGE_H

#include <QWidget>
#include <QVector>
#include <QString>

class ConfigManager;
struct LibraryConfig;
class QVBoxLayout;
class QLineEdit;
class QCheckBox;
class QSpinBox;
class QComboBox;
class QPushButton;
class QLabel;
class QTableWidget;
template <typename T> class QFutureWatcher;
class HotkeyCaptureButton;

// 卡片结构检查结果（TODO ②：路径无效/无类目/无图片时卡片挂黄字提示）。
// 只保存枚举状态，提示文案在 UI 线程按当前语言渲染（语言切换可重绘）。
enum class StructureStatus {
    Ok,
    MissingFolder,
    NoCategories,
    NoImages,
};

struct StructureCheck {
    QString path;     // 检查时的路径（finished 里比对，防过期结果）
    StructureStatus status = StructureStatus::Ok; // Ok = 结构正常（不显示提示）
};

// 统计原始数据：在 UI 线程格式化，语言切换时用同一份数据重新渲染。
struct LibraryStatsItem {
    QString category;
    int count = 0;
    qint64 bytes = 0;
};

struct LibraryStats {
    bool valid = false;
    QString dirName;
    int categoryCount = 0;
    int stickerCount = 0;
    qint64 totalBytes = 0;
    QVector<LibraryStatsItem> categories;
};

struct LibraryEditWidgets {
    int libId = -1;
    QLineEdit *pathEdit;
    HotkeyCaptureButton *hotkeyBtn;
    QCheckBox *enabledCheck;
    // overrides
    QCheckBox *useCustomGeometry;
    QSpinBox *winPosX, *winPosY, *winW, *winH;
    QComboBox *alwaysOnTop;
    QSpinBox *gridCellSize;
    QSpinBox *categoryButtonSize;
    QSpinBox *recentLimit;
    QComboBox *recentEnabled;
    QComboBox *animateThumbnails;
    QComboBox *animatePreview;
    QComboBox *showFileTypeTag;
    QComboBox *showStickerName;
    QComboBox *showStickerSize;
    QComboBox *showCategoryName;
    QComboBox *showCategoryCount;
    QComboBox *copyOnDblClick;
    QComboBox *highlightOnClick;
    QWidget *overrideWidget;
    // structure stats
    QPushButton *statsToggle = nullptr;
    QWidget *statsWidget = nullptr;
    QLabel *statsLabel = nullptr;
    QTableWidget *statsTable = nullptr;
    QFutureWatcher<LibraryStats> *statsWatcher = nullptr;
    // structure hint (yellow label under the path row, TODO ②)
    QLabel *structHint = nullptr;
    QFutureWatcher<StructureCheck> *structWatcher = nullptr;
};

class LibrarySettingsPage : public QWidget {
    Q_OBJECT
public:
    explicit LibrarySettingsPage(ConfigManager *config, QWidget *parent = nullptr);
    bool collectToConfig();
    // 公开供 SettingsDialog 切页时调用（与设置热键的双向冲突刷新）
    void validateAllHotkeys();
private slots:
    void addLibrary();
    void removeLibrary(int index);
    void browseLibrary(int index);
private:
    ConfigManager *m_config;
    QVBoxLayout *m_listLayout;
    QVector<LibraryEditWidgets> m_libs;

    void buildFromConfig();
    void rebuildList();
    bool hotkeyInUse(int skipIdx, const QString &hk) const;
    void swapLibraries(int a, int b);
    void syncCardIndices();
    void startStructureCheck(int index);
    LibraryConfig collectOne(int index) const;
    void renderStats(const LibraryStats &stats, QLabel *label, QTableWidget *table);
};

#endif // LIBRARYSETTINGSPAGE_H
