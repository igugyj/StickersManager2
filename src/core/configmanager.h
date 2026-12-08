#ifndef CONFIGMANAGER_H
#define CONFIGMANAGER_H

#include <QObject>
#include <QString>
#include <QSize>
#include <QPoint>
#include <QJsonObject>
#include <QJsonDocument>
#include <QFile>
#include <QDir>
#include <QStandardPaths>
#include <QJsonArray>
#include <QVector>

struct LibraryConfig
{
    int id = -1;
    QString path;
    QString hotkey;
    bool enabled;
    QJsonObject settings;

    LibraryConfig() : enabled(true) {}
    LibraryConfig(const QString &p, const QString &h, bool e = true)
        : path(p), hotkey(h), enabled(e) {}
    LibraryConfig(const QString &p, const QString &h, const QJsonObject &s, bool e = true)
        : path(p), hotkey(h), enabled(e), settings(s) {}
};

class ConfigManager : public QObject {
    Q_OBJECT

public:
    explicit ConfigManager(QObject *parent = nullptr);
    // 注入配置目录（空 = 现行为 <exe>/.stickersmanager）。测试用，避免读写真实用户配置。
    explicit ConfigManager(const QString &configDir, QObject *parent = nullptr);
    ~ConfigManager();

    bool loadConfig();
    bool saveConfig();

    QVector<LibraryConfig> getLibraries() const;
    void setLibraries(const QVector<LibraryConfig> &libs);
    // 追加库 / 按 id 原地更新：id >= 0 且同 id 条目已存在 → 更新其 path（失效路径替换语义，
    // 见实现内注释）；否则补 id + canonical path 查重后追加。返回 false = 该文件夹已是其它库。
    bool addLibrary(const LibraryConfig &lib);

    void setConfig(const QJsonObject &cfg);
    QJsonObject config() const;

    // settings.json
    bool loadSettings();
    bool saveSettings();
    QString getDoubleClickTarget() const;
    void setDoubleClickTarget(const QString &v);

    bool getCheckForUpdatesOnStartup() const;
    void setCheckForUpdatesOnStartup(bool v);

    bool getStartWithWindows() const;
    void setStartWithWindows(bool v);

    // General defaults
    QSize getWindowSize() const;
    QPoint getWindowPosition() const;
    int getCategoryButtonSize() const;
    int getGridCellSize() const;
    int getGridColumns() const;
    int getRecentLimit() const;
    bool recentEnabled() const;
    bool animateThumbnails() const;
    bool animatePreview() const;
    bool showFileTypeTag() const;
    bool showStickerName() const;
    bool showStickerSize() const;
    bool showCategoryName() const;
    bool showCategoryCount() const;
    bool copyOnDoubleClick() const;
    bool highlightOnClick() const;
    bool getDefaultAlwaysOnTop() const;
    bool getDefaultKeepOpenAfterCopy() const;

    // settings.json fields
    int getSearchDelayMs() const;
    void setSearchDelayMs(int v);
    int getThumbnailCacheSize() const;
    void setThumbnailCacheSize(int v);
    // 日志级别："" = 未设置（按构建类型推导），否则 "Debug"/"Info"/"Warning"/"Critical"/"Fatal"
    QString getLogLevel() const;
    void setLogLevel(const QString &v);
    // 界面语言："" = 跟随系统，否则 "en"/"zh_CN"（未知值由 LanguageManager 回退英文）
    QString getLanguage() const;
    void setLanguage(const QString &v);
    // 全局热键：打开/切换设置对话框（默认 Ctrl+I，录制模式改键，空串 = 未绑定）
    QString getOpenSettingsHotkey() const;
    void setOpenSettingsHotkey(const QString &v);
    bool getOpenSettingsHotkeyEnabled() const;
    void setOpenSettingsHotkeyEnabled(bool v);

    // 界面主题（QStyleFactory key，默认 "Fusion"；未知/不可用由 ThemeManager 回退）
    QString getTheme() const;
    void setTheme(const QString &v);

    // 贴纸列表排序（toolbar 点击立即落盘，是"配置无自动保存"的显式例外）
    QString getSortKey() const;   // "name" / "date" / "size"
    void setSortKey(const QString &v);
    QString getSortOrder() const; // "asc" / "desc"
    void setSortOrder(const QString &v);

    // Effective per-library
    QSize getEffectiveWindowSize(const LibraryConfig &lib) const;
    QPoint getEffectiveWindowPosition(const LibraryConfig &lib) const;
    int getEffectiveCategoryButtonSize(const LibraryConfig &lib) const;
    int getEffectiveGridCellSize(const LibraryConfig &lib) const;
    int getEffectiveGridColumns(const LibraryConfig &lib) const;
    int getEffectiveRecentLimit(const LibraryConfig &lib) const;
    bool getEffectiveRecentEnabled(const LibraryConfig &lib) const;
    int getEffectiveThumbnailCacheSize(const LibraryConfig &lib) const;
    bool getEffectiveAnimateThumbnails(const LibraryConfig &lib) const;
    bool getEffectiveAnimatePreview(const LibraryConfig &lib) const;
    bool getEffectiveShowFileTypeTag(const LibraryConfig &lib) const;
    bool getEffectiveShowStickerName(const LibraryConfig &lib) const;
    bool getEffectiveShowStickerSize(const LibraryConfig &lib) const;
    bool getEffectiveShowCategoryName(const LibraryConfig &lib) const;
    bool getEffectiveShowCategoryCount(const LibraryConfig &lib) const;
    bool getEffectiveHighlightOnClick(const LibraryConfig &lib) const;
    bool getEffectiveCopyOnDoubleClick(const LibraryConfig &lib) const;
    bool getEffectiveAlwaysOnTop(const LibraryConfig &lib) const;
    bool getEffectiveKeepOpenAfterCopy(const LibraryConfig &lib) const;

    QString getConfigPath() const;

    QJsonObject getDefaultConfig();

signals:
    // 排序偏好（settings.json 全局）变化：所有 MainWindow 同步工具栏/刷新列表
    void sortPreferenceChanged();

private:
    QJsonObject defaultBlock() const { return m_config["default"].toObject(); }
    QJsonValue defVal(const QString &cat, const QString &key) const;
    QJsonValue effVal(const LibraryConfig &lib, const QString &cat, const QString &key) const;

    QJsonObject m_config;
    QString m_configPath;

    QJsonObject m_settings;
    QString m_settingsPath;
};

#endif // CONFIGMANAGER_H
