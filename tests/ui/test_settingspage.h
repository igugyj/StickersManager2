#ifndef TEST_SETTINGSPAGE_H
#define TEST_SETTINGSPAGE_H

#include <QObject>
#include <QStringList>
#include <QTemporaryDir>

#include <memory>

#include "configmanager.h"

class QLabel;
class QLineEdit;

class TestSettingsPage : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    void structureHintReportsMissingFolder();
    void structureHintReportsNoCategories();
    void structureHintReportsNoImages();
    void structureHintClearsWhenPathBecomesValid();
    void addLibraryAppendsCardAndConfigEntry();
    void addLibraryRejectsDuplicateFolder();
    void browseUpdatesPathWithoutSaving();
    void removeLibraryDropsConfigEntry();
    void savePersistsChanges();
    void cancelDoesNotPersist();
    void duplicatePathsBlockSave();
    void themeComboDefaultsToFusionAndPersists();
    void keepOpenAfterCopyPersistsGeneralAndLibraryOverride();

private:
    void makeConfig(const QStringList &paths);
    QString makeLibrary(const QString &name, bool withImage = true);
    QList<QLineEdit *> pathEdits(QWidget *root) const;
    QList<QLabel *> structureHints(QWidget *root) const;

    std::unique_ptr<QTemporaryDir> m_root;
    std::unique_ptr<ConfigManager> m_config;
    QString m_configDir;
};

#endif // TEST_SETTINGSPAGE_H
