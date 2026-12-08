#include "basesettingspage.h"
#include "configmanager.h"
#include "updatechecker.h"
#include "appinfo.h"
#include "launcher.hpp"
#include "log.hpp"
#include "hotkeycapture.h"
#include "convertcodetostring.hpp"
#include "settingswidgets.h"
#include "languagemanager.h"
#include "thememanager.h"
#include "i18n.h"

#include <QComboBox>
#include <QFormLayout>
#include <QVBoxLayout>
#include <QScrollArea>
#include <QGroupBox>
#include <QFileInfo>
#include <QDir>
#include <QSpinBox>
#include <QCheckBox>
#include <QLabel>
#include <QPushButton>
#include <QMessageBox>
#include <QCoreApplication>
#include <QFile>
#include <QDebug>
#ifdef Q_OS_WIN
#include <windows.h>
#include <shlobj.h>
#endif

namespace {
QString windowsStartupFolder()
{
#ifdef Q_OS_WIN
    PWSTR path = nullptr;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Startup, KF_FLAG_DEFAULT, nullptr, &path))) {
        QString result = QString::fromWCharArray(path);
        CoTaskMemFree(path);
        return result;
    }
#endif
    return QString();
}

QString startupShortcutPath()
{
    QString dir = windowsStartupFolder();
    return dir.isEmpty() ? QString() : dir + "/StickersManager.lnk";
}

void applyStartWithWindows(bool enable)
{
    QString linkPath = startupShortcutPath();
    if (linkPath.isEmpty()) {
        qDebug() << "Startup: could not locate the Windows Startup folder";
        return;
    }
    if (enable) {
        if (QFile::exists(linkPath)) {
            qDebug() << "Startup: shortcut already exists:" << linkPath;
            return;
        }
        bool ok = QFile::link(QCoreApplication::applicationFilePath(), linkPath);
        if (ok)
            qDebug() << "Startup: shortcut created:" << linkPath;
        else
            qDebug() << "Startup: failed to create shortcut:" << linkPath
                     << "target:" << QCoreApplication::applicationFilePath();
    } else {
        if (!QFile::exists(linkPath)) {
            qDebug() << "Startup: shortcut not present, nothing to remove:" << linkPath;
            return;
        }
        bool ok = QFile::remove(linkPath);
        if (ok)
            qDebug() << "Startup: shortcut removed:" << linkPath;
        else
            qDebug() << "Startup: failed to remove shortcut:" << linkPath;
    }
}
}

BaseSettingsPage::BaseSettingsPage(ConfigManager *config, QWidget *parent)
    : QWidget(parent), m_config(config)
{
    auto *root = new QVBoxLayout(this);

    auto *scrollArea = new QScrollArea;
    scrollArea->setWidgetResizable(true);

    auto *content = new QWidget;
    auto *contentLayout = new QVBoxLayout(content);

    // --- Language ---
    auto *languageGroup = new QGroupBox;
    bindTitle(languageGroup, [this] { return tr("Language"); });
    auto *languageForm = new QFormLayout(languageGroup);
    m_language = new WheelSafe<QComboBox>(this);
    m_language->addItem(QString(), QString()); // System default (text translated below)
    for (const auto &info : LanguageManager::supportedLanguages())
        m_language->addItem(info.nativeName, info.code);
    retranslateLanguageCombo();
    int languageIndex = m_language->findData(config->getLanguage());
    if (languageIndex < 0)
        languageIndex = m_language->findData(LanguageManager::resolve(config->getLanguage()));
    m_language->setCurrentIndex(languageIndex < 0 ? 0 : languageIndex);
    m_language->setMinimumWidth(kSettingFieldMinWidth);
    bindTranslation(m_language, [this] { retranslateLanguageCombo(); });
    bindToolTip(m_language, [this] { return tr("Changes take effect after Save && Reload."); });
    languageForm->addRow(makeBoundLabel(this, [this] { return tr("Display language:"); }),
                         makeFieldRow(m_language, this));
    contentLayout->addWidget(languageGroup);

    // --- Appearance ---
    auto *appearanceGroup = new QGroupBox;
    bindTitle(appearanceGroup, [this] { return tr("Appearance"); });
    auto *appearanceForm = new QFormLayout(appearanceGroup);
    m_theme = new WheelSafe<QComboBox>(this);
    m_theme->setObjectName("themeCombo");
    for (const ThemeInfo &info : ThemeManager::availableThemes())
        m_theme->addItem(info.displayName, info.key);
    m_theme->setMinimumWidth(kSettingFieldMinWidth);
    const QString currentTheme = ThemeManager::normalizeThemeKey(config->getTheme());
    int themeIndex = m_theme->findData(currentTheme);
    m_theme->setCurrentIndex(themeIndex < 0 ? 0 : themeIndex);
    bindToolTip(m_theme, [this] { return tr("Changes take effect after Save && Reload."); });
    appearanceForm->addRow(makeBoundLabel(this, [this] { return tr("Theme:"); }),
                           makeFieldRow(m_theme, this));
    contentLayout->addWidget(appearanceGroup);

    auto *trayGroup = new QGroupBox;
    bindTitle(trayGroup, [this] { return tr("Tray"); });
    auto *trayForm = new QFormLayout(trayGroup);

    m_doubleClickTarget = new WheelSafe<QComboBox>(this);
    populateTargets();
    bindTranslation(m_doubleClickTarget, [this] { retranslateTargets(); });

    trayForm->addRow(makeBoundLabel(this, [this] { return tr("Double-click action:"); }),
                     m_doubleClickTarget);
    contentLayout->addWidget(trayGroup);

    // --- Performance ---
    auto *perfGroup = new QGroupBox;
    bindTitle(perfGroup, [this] { return tr("Performance"); });
    auto *perfForm = new QFormLayout(perfGroup);
    m_searchDelayMs = new WheelSafe<QSpinBox>(this);
    m_searchDelayMs->setRange(0, 5000);
    m_searchDelayMs->setSuffix(" ms");
    m_searchDelayMs->setValue(config->getSearchDelayMs());
    m_searchDelayMs->setMinimumWidth(kSettingFieldMinWidth);
    m_thumbnailCacheSize = new WheelSafe<QSpinBox>(this);
    m_thumbnailCacheSize->setRange(10, 5000);
    m_thumbnailCacheSize->setValue(config->getThumbnailCacheSize());
    m_thumbnailCacheSize->setMinimumWidth(kSettingFieldMinWidth);
    perfForm->addRow(makeBoundLabel(this, [this] { return tr("Search Delay:"); }),
                     makeFieldRow(m_searchDelayMs, this));
    perfForm->addRow(makeBoundLabel(this, [this] { return tr("Thumbnail Cache Size:"); }),
                     makeFieldRow(m_thumbnailCacheSize, this));
    contentLayout->addWidget(perfGroup);

    // --- Logging ---
    auto *logGroup = new QGroupBox;
    bindTitle(logGroup, [this] { return tr("Logging"); });
    auto *logForm = new QFormLayout(logGroup);
    m_logLevel = new WheelSafe<QComboBox>(this);
    m_logLevel->addItem("Debug", "Debug");
    m_logLevel->addItem("Info", "Info");
    m_logLevel->addItem("Warning", "Warning");
    m_logLevel->addItem("Critical", "Critical");
    m_logLevel->addItem("Fatal", "Fatal");
    m_logLevel->setMinimumWidth(kSettingFieldMinWidth);
    bindToolTip(m_logLevel, [this] {
        return tr("Default: Debug for Debug builds, Warning for Release builds.");
    });
    // 显示实际生效级别：settings.json 存了就用它，没存按构建类型推导
    const QString currentLevel = logLevelToString(
        logLevelFromString(config->getLogLevel(), defaultLogLevel()));
    for (int i = 0; i < m_logLevel->count(); ++i) {
        if (m_logLevel->itemData(i).toString() == currentLevel) {
            m_logLevel->setCurrentIndex(i);
            break;
        }
    }
    logForm->addRow(makeBoundLabel(this, [this] { return tr("Log Level:"); }),
                    makeFieldRow(m_logLevel, this));
    contentLayout->addWidget(logGroup);

    // --- Hotkey（全局热键：打开/切换设置对话框，与库热键同一套检测系统） ---
    auto *hotkeyGroup = new QGroupBox;
    bindTitle(hotkeyGroup, [this] { return tr("Hotkey"); });
    auto *hotkeyForm = new QFormLayout(hotkeyGroup);
    m_openSettingsEnabled = new QCheckBox(this);
    m_openSettingsEnabled->setChecked(config->getOpenSettingsHotkeyEnabled());
    bindToolTip(m_openSettingsEnabled, [this] {
        return tr("Show/hide the settings dialog with a global hotkey.");
    });
    m_openSettingsHotkey = new HotkeyCaptureButton(this);
    m_openSettingsHotkey->setHotkey(config->getOpenSettingsHotkey());
    // 双向冲突检测：本页与所有启用热键的库比较（库页侧同理会把设置热键算进去）
    m_openSettingsHotkey->setConflictChecker([this](const QString &hk) {
        if (hk.isEmpty() || !m_openSettingsEnabled->isChecked())
            return false;
        const auto libs = m_config->getLibraries();
        for (const auto &lib : libs)
            if (lib.enabled && !lib.hotkey.isEmpty() &&
                ShortcutCompare::compareShortcutKeys(hk, lib.hotkey))
                return true;
        return false;
    });
    connect(m_openSettingsEnabled, &QCheckBox::toggled, this,
            [this] { refreshHotkeyConflict(); });
    hotkeyForm->addRow(makeBoundLabel(this, [this] { return tr("Enable:"); }),
                       m_openSettingsEnabled);
    hotkeyForm->addRow(makeBoundLabel(this, [this] { return tr("Open Settings:"); }),
                       m_openSettingsHotkey);
    contentLayout->addWidget(hotkeyGroup);

    // --- Startup ---
    auto *startupGroup = new QGroupBox;
    bindTitle(startupGroup, [this] { return tr("Startup"); });
    auto *startupForm = new QFormLayout(startupGroup);
    m_startWithWindows = new QCheckBox(this);
    m_startWithWindows->setChecked(config->getStartWithWindows());
    bindToolTip(m_startWithWindows, [this] {
        return tr("Adds a shortcut to the Windows Startup folder.");
    });
    startupForm->addRow(makeBoundLabel(this, [this] { return tr("Start with Windows:"); }),
                        m_startWithWindows);
    contentLayout->addWidget(startupGroup);

    // --- Update ---
    auto *updateGroup = new QGroupBox;
    bindTitle(updateGroup, [this] { return tr("Update"); });
    auto *updateGroupLayout = new QVBoxLayout(updateGroup);
    auto *updateForm = new QFormLayout;
    updateGroupLayout->addLayout(updateForm);
    m_checkOnStartup = new QCheckBox(this);
    m_checkOnStartup->setChecked(config->getCheckForUpdatesOnStartup());
    updateForm->addRow(makeBoundLabel(this, [this] {
                           return tr("Check for updates on startup:");
                       }),
                       m_checkOnStartup);

    m_checkStatus = new QLabel(this);
    m_checkStatus->setWordWrap(true);
    m_checkStatus->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    m_checkStatus->hide();
    m_checkForUpdatesBtn = new QPushButton(this);
    bindText(m_checkForUpdatesBtn, [this] { return tr("Check for Updates"); });
    updateGroupLayout->addWidget(m_checkForUpdatesBtn);
    updateGroupLayout->addWidget(m_checkStatus);
    contentLayout->addWidget(updateGroup);

    connect(m_checkForUpdatesBtn, &QPushButton::clicked, this, &BaseSettingsPage::checkForUpdates);

    updateCheckStatus();
    // 状态标签/更新检查结果按当前语言重绘；不重新发起网络请求。
    bindTranslation(this, [this] { renderCheckStatus(); });

    contentLayout->addStretch();

    scrollArea->setWidget(content);
    root->addWidget(scrollArea);
}

void BaseSettingsPage::populateTargets() {
    m_doubleClickTarget->clear();
    m_doubleClickTarget->addItem(tr("Show first library"), "first-library");
    m_doubleClickTarget->addItem(tr("Show settings"), "settings");

    // add each library (data = stable library id)
    auto libs = m_config->getLibraries();
    for (const auto &lib : libs) {
        QString name = QFileInfo(lib.path).fileName();
        if (!name.isEmpty())
            m_doubleClickTarget->addItem(name, QString::number(lib.id));
    }

    // select current: stable id match first, then legacy dirName / full path
    QString current = m_config->getDoubleClickTarget();
    for (int i = 0; i < m_doubleClickTarget->count(); ++i) {
        if (m_doubleClickTarget->itemData(i).toString() == current ||
            QFileInfo(current).fileName() == m_doubleClickTarget->itemText(i)) {
            m_doubleClickTarget->setCurrentIndex(i);
            break;
        }
    }
}

void BaseSettingsPage::refreshTargets() {
    QString current = m_doubleClickTarget->currentData().toString();
    populateTargets();
    // keep the user's previous selection when it still exists
    for (int i = 0; i < m_doubleClickTarget->count(); ++i) {
        if (m_doubleClickTarget->itemData(i).toString() == current) {
            m_doubleClickTarget->setCurrentIndex(i);
            break;
        }
    }
}

void BaseSettingsPage::retranslateTargets() {
    // Text is rebuilt from the translations, but the user's unsaved selection
    // stays on the same stable data value.
    refreshTargets();
}

void BaseSettingsPage::retranslateLanguageCombo() {
    if (!m_language)
        return;
    const QString current = m_language->currentData().toString();
    m_language->setItemText(0, tr("System default"));
    // Native language names are intentionally never translated.
    for (int i = 1; i < m_language->count(); ++i) {
        const QString code = m_language->itemData(i).toString();
        m_language->setItemText(i, LanguageManager::nativeName(code));
    }
    const int idx = m_language->findData(current);
    if (idx >= 0)
        m_language->setCurrentIndex(idx);
}

void BaseSettingsPage::updateCheckStatus() {
    if (!m_config->getCheckForUpdatesOnStartup()) {
        m_checkState = CheckState::Hidden;
        renderCheckStatus();
        return;
    }

    const UpdateChecker::Result &r = UpdateChecker::lastResult;

    if (!r.success && r.error.isEmpty()) {
        // never checked yet (e.g. settings opened before the startup check finished)
        m_checkState = CheckState::Checking;
        renderCheckStatus();
        auto *checker = new UpdateChecker(this);
        connect(checker, &UpdateChecker::finished, this, [this, checker](bool, const QString &, const QString &) {
            checker->deleteLater();
            updateCheckStatus();
        });
        checker->check();
        return;
    }

    if (!r.success) {
        // silent on startup-check failure
        m_checkState = CheckState::Hidden;
        renderCheckStatus();
        return;
    }

    m_checkVersion = r.latestVersion;
    m_checkError.clear();
    m_checkState = UpdateChecker::compareVersions(r.latestVersion, AppInfo::version()) > 0
                       ? CheckState::UpdateAvailable
                       : CheckState::UpToDate;
    renderCheckStatus();
}

void BaseSettingsPage::renderCheckStatus() {
    switch (m_checkState) {
    case CheckState::Hidden:
        m_checkStatus->hide();
        return;
    case CheckState::Checking:
        m_checkStatus->setText(tr("Checking..."));
        m_checkStatus->setStyleSheet(QString());
        break;
    case CheckState::UpdateAvailable:
        m_checkStatus->setText(tr("Update available: %1").arg(m_checkVersion));
        m_checkStatus->setStyleSheet("color: orange;");
        break;
    case CheckState::UpToDate:
        m_checkStatus->setText(
            tr("You are running the latest version: %1").arg(AppInfo::version()));
        m_checkStatus->setStyleSheet("color: green;");
        break;
    case CheckState::Error:
        m_checkStatus->setText(tr("Error: %1").arg(m_checkError));
        m_checkStatus->setStyleSheet("color: red;");
        break;
    case CheckState::Unknown:
        m_checkStatus->hide();
        return;
    }
    m_checkStatus->show();
}

void BaseSettingsPage::checkForUpdates() {
    m_checkState = CheckState::Checking;
    renderCheckStatus();
    m_checkForUpdatesBtn->setEnabled(false);

    auto *checker = new UpdateChecker(this);
    connect(checker, &UpdateChecker::finished, this, [this, checker](bool success, const QString &latestVersion, const QString &error) {
        checker->deleteLater();
        m_checkForUpdatesBtn->setEnabled(true);

        if (!success) {
            m_checkState = CheckState::Error;
            m_checkError = error;
            renderCheckStatus();
            return;
        }

        int cmp = UpdateChecker::compareVersions(latestVersion, AppInfo::version());
        if (cmp <= 0) {
            QMessageBox::information(this, tr("Up to Date"),
                                     tr("You are running the latest version: %1")
                                         .arg(AppInfo::version()));
        } else {
            auto result = QMessageBox::question(this, tr("Update Available"),
                                                tr("Current version: %1\nLatest version: %2\n\n"
                                                   "Open release page?")
                                                    .arg(AppInfo::version(), latestVersion),
                                                QMessageBox::Yes | QMessageBox::No);
            if (result == QMessageBox::Yes)
                launch(AppInfo::repoUrl() + "/releases/tag/" + latestVersion);
        }
        updateCheckStatus();
    });
    checker->check();
}

void BaseSettingsPage::applyToConfig() {
    QString val = m_doubleClickTarget->currentData().toString();
    if (val.isEmpty())
        val = m_doubleClickTarget->currentText();
    m_config->setDoubleClickTarget(val);
    m_config->setLanguage(m_language->currentData().toString());
    m_config->setTheme(m_theme->currentData().toString());
    m_config->setSearchDelayMs(m_searchDelayMs->value());
    m_config->setThumbnailCacheSize(m_thumbnailCacheSize->value());
    // 与构建类型默认一致时不落盘，保持"默认跟随构建类型"的语义
    QString level = m_logLevel->currentData().toString();
    if (level == logLevelToString(defaultLogLevel()))
        level.clear();
    m_config->setLogLevel(level);
    m_config->setOpenSettingsHotkey(m_openSettingsHotkey->hotkey());
    m_config->setOpenSettingsHotkeyEnabled(m_openSettingsEnabled->isChecked());
    m_config->setCheckForUpdatesOnStartup(m_checkOnStartup->isChecked());
    bool nextStartup = m_startWithWindows->isChecked();
    if (nextStartup != m_config->getStartWithWindows())
        applyStartWithWindows(nextStartup);
    m_config->setStartWithWindows(nextStartup);
}

bool BaseSettingsPage::isHotkeyRecording() const {
    return m_openSettingsHotkey && m_openSettingsHotkey->isRecording();
}

void BaseSettingsPage::refreshHotkeyConflict() {
    // setHotkey 会重新执行 conflictChecker（值不变，仅刷新红标）
    m_openSettingsHotkey->setHotkey(m_openSettingsHotkey->hotkey());
}
