#include <QApplication>
#include <QtTest>

#include "test_mainwindow.h"
#include "test_settingspage.h"

// 一个可执行文件跑两个测试类：core+ui 源码只编译一次。
// 平台插件由 CMake POST_BUILD 拷到 platforms/，CTest 里设 QT_QPA_PLATFORM=offscreen。
// SM_TEST_CLASS=TestSettingsPage / TestMainWindow 可只跑一个类（调试用）。
int main(int argc, char *argv[])
{
    qputenv("QT_QPA_PLATFORM", "offscreen");
    QApplication app(argc, argv);

    const QByteArray only = qgetenv("SM_TEST_CLASS");
    const auto wanted = [&only](const char *name) {
        return only.isEmpty() || only == name;
    };

    int status = 0;
    if (wanted("TestSettingsPage")) {
        TestSettingsPage test;
        status |= QTest::qExec(&test, argc, argv);
    }
    if (wanted("TestMainWindow")) {
        TestMainWindow test;
        status |= QTest::qExec(&test, argc, argv);
    }
    return status;
}
