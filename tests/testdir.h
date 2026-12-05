#ifndef TEST_DIR_H
#define TEST_DIR_H

#include <QDir>
#include <QTemporaryDir>

#include <memory>

// 所有测试的工作目录都落在 <build>/tests_tmp/<test>/（CMake 定义的 SM_TEST_SCRATCH_DIR），
// 不写系统 %TEMP%：目录随测试结束自动删除，整套测试完全在项目 build/ 内。
inline std::unique_ptr<QTemporaryDir> makeScratchDir()
{
    const QString root = QStringLiteral(SM_TEST_SCRATCH_DIR);
    QDir().mkpath(root);
    return std::make_unique<QTemporaryDir>(root + QStringLiteral("/work-XXXXXX"));
}

#endif // TEST_DIR_H
