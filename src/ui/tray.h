#ifndef TRAY_H
#define TRAY_H

#include <QSystemTrayIcon>
#include <QMenu>
#include <QAction>
#include "configmanager.h"

class TrayIcon : public QSystemTrayIcon {
    Q_OBJECT

public:

    TrayIcon(const TrayIcon &) = delete;
    TrayIcon &operator=(const TrayIcon &) = delete;

    static TrayIcon *instance();

    static void showMessage(const QString &title, const QString &msg,
                            MessageIcon icon = QSystemTrayIcon::Information,
                            int timeout = 10000);

    QAction *action_settings;
    QAction *action_rescan;
    QAction *action_openPath;
    QAction *action_exit;

    QMenu *showSubMenu;

    // 语言切换后刷新托盘菜单（QSystemTrayIcon 不是 QWidget，收不到 LanguageChange）
    void retranslate();

    void updateShowMenu(const QVector<LibraryConfig> &libraries);

private:
    TrayIcon(QObject *parent = nullptr);
    ~TrayIcon();

    static TrayIcon *m_instance;

    QMenu *menu;
};

#endif // TRAY_H
