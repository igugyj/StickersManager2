#pragma once
#include "updatechecker.h"
#include "appinfo.h" // AppInfo::version()
#include "tray.h"    // TrayIcon::showMessage

static void checkupdate(bool flag)
{
    if (!flag)
        return;
    auto *checker = new UpdateChecker();
    QObject::connect(checker, &UpdateChecker::finished, [checker](bool success, const QString &latestVersion, const QString &)
                     {
            if (success && UpdateChecker::compareVersions(latestVersion, AppInfo::version()) > 0) {
                TrayIcon::showMessage(QObject::tr("Update Available"),
                                      QObject::tr("Stickers Manager %1 is now available.")
                                          .arg(latestVersion));
            }
            checker->deleteLater(); });
    checker->check();
}