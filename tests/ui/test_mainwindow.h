#ifndef TEST_MAINWINDOW_H
#define TEST_MAINWINDOW_H

#include <QObject>
#include <QStringList>
#include <QTemporaryDir>

#include <memory>

#include "configmanager.h"

class MainWindow;
class StickerCell;

class TestMainWindow : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    void categoriesLoadAndRecentIsHidden();
    void categorySearchFiltersButtons();
    void stickerSearchFiltersCells();
    void doubleClickRecordsRecentAndHides();
    void keepOpenAfterCopyKeepsWindowAndView();
    void sortToolbarReordersGridAndPersists();
    void recentViewDisablesSortControls();
    void hiddenWindowDoesNotAnimateGif();
    void minimizeSuspendsAnimationsAndRestoreResumes();
    void asyncAnimationDeliversFramesOnGuiThreadAndStops();
    void asyncAnimationStopBeforeFirstFrameCancelsTask();
    void singleFrameGifStopsAfterFirstFrame();
    void allVisibleGifCellsAnimateAndHideReleasesAll();
    void rightClickOpensPreviewAndLeftClickSwitches();
    void deadPathPromptsAndReplacesEntryInPlace();
    void recoveredPathDoesNotPromptOnRestart();
    void rejectingExistingLibraryKeepsConfig();

private:
    void makeConfig(const QStringList &paths);
    QString makeLibrary(const QString &name);
    static StickerCell *cellNamed(MainWindow &window, const QString &fileName);
    static bool hasRecentButton(MainWindow &window);

    std::unique_ptr<QTemporaryDir> m_root;
    std::unique_ptr<ConfigManager> m_config;
    QString m_configDir;
};

#endif // TEST_MAINWINDOW_H
